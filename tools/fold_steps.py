"""Folds runs of FEMTO-ML's generated steps into one step each, with the same results. Used by make_fast.py.

Every run is recognised by its steps' kinds and sizes (from the comments femtoml.com writes), and every
number used below is read from the generated code. A run that differs in any way is left as it is.
"""
import re

CALL = re.compile(r"^  (op_\w+)\((.*)\);$", re.M)
HEAD = re.compile(r"^// ([^\n]*)\n(?:static [^\n]*\n)?void (op_\w+)\(", re.M)
QUANT = re.compile(r"const float s=([-\de.]+f); const int z=(-?\d+);")


class Model:
    def __init__(self, text):
        self.text = text
        self.notes = {name: note for note, name in HEAD.findall(text)}
        start = text.index("void run_model(void){")
        self.body = text[start:text.index("\n}", start)]
        self.steps = [(m.group(1), [a.strip() for a in m.group(2).split(", ")], m.group(0))
                      for m in CALL.finditer(self.body)]

    def code(self, name):
        start = self.text.index(f"void {name}(")
        return self.text[start:self.text.index("\n}\n", start)]

    def kinds(self, at, count):
        return [self.notes.get(name, "").split(" ")[0] for name, _, _ in self.steps[at:at + count]]


class Memory:
    """Which of FEMTO's shared memory blocks (unions) each tensor lives in, and its size in bytes."""

    def __init__(self, header):
        self.block = dict(re.findall(r"^#define (tensor_\w+) \((tu\d+)->\1\)", header, re.M))
        self.bytes = {}
        for kind, name, dims in re.findall(r"^    (\w+) (tensor_\w+)((?:\[\d+\])+);", header, re.M):
            size = {"float": 4, "int32_t": 4, "int8_t": 1, "uint8_t": 1}[kind]
            for d in re.findall(r"\d+", dims):
                size *= int(d)
            self.bytes[name] = size

    def overlap(self, a, b):
        return a == b or (a in self.block and self.block[a] == self.block.get(b))

    def room(self, argument):
        """Bytes to set aside for a call argument: its size, up to a whole float."""
        return (self.bytes[tensor(argument)] + 3) & ~3

    def spare(self, size, busy, candidates):
        """One of the folded steps' own buffers with room for `size` bytes, clear of every buffer in `busy`."""
        return next((c for c in candidates if self.bytes.get(c, 0) >= size and not any(self.overlap(c, b) for b in busy)), None)


def tensor(argument):
    return argument.rsplit(")", 1)[-1]


def ints(pattern, note):
    m = re.search(pattern, note)
    return [int(v) for v in m.group(1).split(",")] if m else None


NUMBER = r"([-\de.]+f)"


def requantize_numbers(model, names):
    """(scale in, zero in, scale out, zero out) when these steps do no more than take int8 back to float, drop
    negatives, and make it int8 again; None otherwise. femtoml.com writes that in three forms: a fused
    dequantise + relu then a quantise, a plain dequantise (the relu already in the conv) then a quantise,
    or a fused dequantise + quantise."""
    code = [model.code(n) for n in names]
    if len(names) == 2:
        fused = re.search(rf"const float t0={NUMBER}\*\(float\)\(\(int\)in0\[k\]-\((-?\d+)\)\);\n\s*const float t1=\(t0>0\?t0:0\.0f\);\n\s*out0\[k\]=t1;", code[0])
        plain = QUANT.search(code[0]) if re.search(r"y\[i\]=s\*\(float\)\(\(int\)x\[i\]-z\);", code[0]) else None
        first, second = fused or plain, QUANT.search(code[1])
        return first and second and (*first.groups(), *second.groups())
    fused = re.search(rf"const float t0={NUMBER}\*\(float\)\(\(int\)in0\[k\]-\((-?\d+)\)\);\n\s*(?:int|const int) (\w+)=\(int\)lroundf\(t0/{NUMBER}\)\+\((-?\d+)\);", code[0])
    return fused and (fused.group(1), fused.group(2), fused.group(4), fused.group(5))


def relu_table(model, *names):
    """C lines for the table q -> quantize(relu(dequantize(q))), from the steps' own numbers."""
    numbers = requantize_numbers(model, names)
    if not numbers:
        return None
    scale_in, zero_in, scale_out, zero_out = numbers
    # Without a relu step of its own, dropping negatives here is only right if there are none.
    if "t0>0" not in model.code(names[0]) and int(zero_in) != -128:
        return None
    return (f"  static int8_t table[256]; static int8_t pad; static int ready;\n"
            f"  if(!ready){{\n"
            f"    const float s={scale_out}; const int z={zero_out};\n"
            f"    for(int i=-128;i<=128;++i){{\n"
            f"      const float t0=i<128?{scale_in}*(float)(i-({zero_in})):0.0f;\n"
            f"      int r=(int)lroundf((t0>0?t0:0.0f)/s)+z; if(r<-128)r=-128; if(r>127)r=127;\n"
            f"      if(i<128) table[i+128]=(int8_t)r; else pad=(int8_t)r;\n"
            f"    }}\n    ready=1;\n  }}\n")


def freq_windows(model, at):
    kinds = model.kinds(at, 9)
    if len(kinds) != 9 or kinds[1] not in ("EWFused", "DequantizeLinear") or kinds[:1] + kinds[2:] != [
            "Move", "Pad", "Slice", "Slice", "Slice", "Concat", "Move", "QuantizeLinear"]:
        return None
    names = [s[0] for s in model.steps[at:at + 9]]
    notes = [model.notes[n] for n in names]
    _, channels, frames, freqs = ints(r"out=\[([\d, ]+)\]", notes[0])
    slices = [re.search(r"axis=3 \[(\d+):\d+:2\] of dim (\d+)", n) for n in notes[3:6]]
    out = ints(r"out=\[([\d, ]+)\]", notes[7])
    if (notes[0].split("strides=")[1].split("]")[0] != f"[0, {frames}, 1, {channels * frames}"
            or "pads=[0, 0, 0, 1, 0, 0, 0, 1]" not in notes[2]
            or not all(slices) or [int(s.group(1)) for s in slices] != [0, 1, 2]
            or any(int(s.group(2)) != freqs + 2 for s in slices) or "axis=1 of 3" not in notes[6]
            or out != [freqs // 2, 3 * channels, frames]):
        return None
    table = relu_table(model, names[1], names[8])
    if not table:
        return None
    return 9, "op_fold_freq_windows", (f"{table}  fold_freq_windows(x, y, table, pad, {freqs}, {freqs // 2}, 3, {channels * frames});\n")


def flatten(model, at):
    want = ["Move", "EWFused", "Transpose", "Reshape", "Transpose", "QuantizeLinear"]
    if model.kinds(at, 6) != want:
        return None
    names = [s[0] for s in model.steps[at:at + 6]]
    notes = [model.notes[n] for n in names]
    _, channels, frames, freqs = ints(r"out=\[([\d, ]+)\]", notes[0])
    if (notes[0].split("strides=")[1].split("]")[0] != f"[0, {frames}, 1, {channels * frames}"
            or "[DequantizeLinear+Relu]" not in notes[1] or "perm=[0, 2, 1, 3]" not in notes[2]
            or "perm=[0, 2, 1]" not in notes[4]):
        return None
    table = relu_table(model, names[1], names[5])
    if not table:
        return None
    return 6, "op_fold_flatten", f"{table}  (void)pad; fold_flatten(x, y, table, {freqs}, {channels}, {frames});\n"


def flatten_moves(model, at):
    """The same flattening, written as two moves and one int8 -> int8 step."""
    if model.kinds(at, 3) != ["Move", "Move", "EWFused"]:
        return None
    names = [s[0] for s in model.steps[at:at + 3]]
    notes = [model.notes[n] for n in names]
    _, frames, channels, freqs = (ints(r"out=\[([\d, ]+)\]", notes[0]) + [0] * 4)[:4]
    size = channels * freqs
    if (not freqs or notes[0].split("strides=")[1].split("]")[0] != f"[0, 1, {frames}, {channels * frames}"
            or ints(r"out=\[([\d, ]+)\]", notes[1]) != [1, size, frames]
            or notes[1].split("strides=")[1].split("]")[0] != f"[{size * frames}, 1, {size}"
            or "[DequantizeLinear+QuantizeLinear]" not in notes[2]):
        return None
    table = relu_table(model, names[2])
    if not table:
        return None
    return 3, "op_fold_flatten", f"{table}  (void)pad; fold_flatten(x, y, table, {freqs}, {channels}, {frames});\n"


def gate(model, at):
    if model.kinds(at, 4) != ["DequantizeLinear", "Split", "Sigmoid", "Mul"]:
        return None
    steps = model.steps[at:at + 4]
    sizes = ints(r"axis=1 sizes=\[([\d, ]+)\]", model.notes[steps[1][0]])
    first, second = steps[1][1][1:]
    q = QUANT.search(model.code(steps[0][0]))
    count = re.search(r"i(?:<|=part\?\d+:0, i1=part\?)(\d+)", model.code(steps[3][0] if steps[3][0] + "_half" not in model.text else steps[3][0] + "_half"))
    if (not sizes or len(sizes) != 2 or sizes[0] != sizes[1] or not q or not count
            or steps[2][1][0] != second or steps[3][1][:2] != [first, steps[2][1][1]]):
        return None
    return 4, "op_fold_gate", f"  fold_gate(x, y, {count.group(1)}, {q.group(1)}, {q.group(2)});\n"


def relative(model, at):
    if model.kinds(at, 3) != ["MatMul", "Pad", "Move"]:
        return None
    steps = model.steps[at:at + 3]
    notes = [model.notes[s[0]] for s in steps]
    heads, m, k, n = map(int, re.search(r"batch=(\d+) M=(\d+) K=(\d+) N=(\d+)", notes[0]).groups())
    if (n != 2 * m - 1 or "pads=[0, 0, 0, 1, 0, 0, 0, 0]" not in notes[1] or "[Reshape+Slice+Reshape+Slice]" not in notes[2]
            or f"strides=[0, {m * 2 * m}, {n}, 1] off={m} " not in notes[2]):
        return None
    return 3, "op_fold_relative_matmul", f"  fold_relative_matmul(a, b, y, {heads}, {m}, {k});\n"


def table_scores(model, at):
    """Attention scores against a fixed table, made one head at a time in int8 (one convolution a head), then turned
    back into float, stacked, reordered, padded and shifted: straight from the int8 scores to the ones kept."""
    kinds = model.kinds(at, 64)
    heads = next((k for k, kind in enumerate(kinds) if kind != "DequantizeLinear"), 0)
    count = heads + 4
    if heads < 2 or kinds[heads:count] != ["Concat", "Move", "Pad", "Move"]:
        return None
    steps = model.steps[at:at + count]
    notes = [model.notes[s[0]] for s in steps]
    one, h, m, n = ints(r"out=\[([\d, ]+)\]", notes[heads + 1])
    numbers = [QUANT.search(model.code(s[0])) for s in steps[:heads]]
    if (one != 1 or h != heads or n != 2 * m - 1 or not all(numbers) or f"axis=1 of {heads}" not in notes[heads]
            or [s[1][-1] for s in steps[:heads]] != steps[heads][1][:-1]
            or notes[heads + 1].split("strides=")[1].split("]")[0] != f"[{heads * n * m}, {n * m}, 1, {m}"
            or "pads=[0, 0, 0, 1, 0, 0, 0, 0]" not in notes[heads + 2] or "[Reshape+Slice+Reshape+Slice]" not in notes[heads + 3]
            or f"strides=[0, {m * 2 * m}, {n}, 1] off={m} " not in notes[heads + 3]):
        return None
    scales = ", ".join(q.group(1) for q in numbers)
    zeros = ", ".join(q.group(2) for q in numbers)
    names = ", ".join(f"x{k}" for k in range(heads))
    return count, "op_fold_table_scores", (f"  const int8_t* const x[]={{{names}}};\n  static const float s[]={{{scales}}}; static const int z[]={{{zeros}}};\n"
                                           f"  fold_table_scores(x, y, s, z, {heads}, {m});\n"), [s[1][0] for s in steps[:heads]], [steps[-1][1][-1]]


def heads_to_int8(model, at):
    """[time, heads * k] floats -> one [k, time] int8 block per head: transpose, split and quantise in one go."""
    kinds = model.kinds(at, 64)
    heads = next((k for k, kind in enumerate(kinds[2:]) if kind != "QuantizeLinear"), 0)
    if kinds[:2] != ["Move", "Split"] or heads < 2:
        return None
    steps = model.steps[at:at + 2 + heads]
    note = model.notes[steps[0][0]]
    one, channels, m = (ints(r"out=\[([\d, ]+)\]", note) + [0, 0])[:3]
    sizes = ints(r"axis=1 sizes=\[([\d, ]+)\]", model.notes[steps[1][0]])
    numbers = [QUANT.search(model.code(s[0])) for s in steps[2:]]
    if (one != 1 or not m or f"strides=[0, 1, {channels}] off=0 " not in note or sizes != [channels // heads] * heads or not all(numbers)
            or steps[1][1][0] != steps[0][1][1] or [s[1][0] for s in steps[2:]] != steps[1][1][1:]):
        return None
    scales = ", ".join(q.group(1) for q in numbers)
    zeros = ", ".join(q.group(2) for q in numbers)
    names = ", ".join(f"y{k}" for k in range(heads))
    return 2 + heads, "op_fold_heads_to_int8", (f"  int8_t* const y[]={{{names}}};\n  static const float s[]={{{scales}}}; static const int z[]={{{zeros}}};\n"
                                                f"  fold_heads_to_int8(x, y, s, z, {heads}, {channels // heads}, {m});\n"), [steps[0][1][0]], [s[1][-1] for s in steps[2:]]


RULES = (freq_windows, flatten, flatten_moves, gate, relative, table_scores, heads_to_int8)


def parameters(arguments, names):
    """C parameters for call arguments like (int8_t*)tensor_x, read-only when they are inputs."""
    return [f"{a[1:a.index(')')]} {n}" for a, n in zip(arguments, names)]


def numbered(name, count):
    return [name] if count == 1 else [f"{name}{k}" for k in range(count)]


def fold(text, header):
    """(the text with every known run of steps folded, [(rule, steps folded)], [runs left alone for lack of memory])"""
    memory = Memory(header)
    model, out, code, done, skipped, at = Model(text), [], [], [], [], 0
    while at < len(model.steps):
        found = next((r for r in (rule(model, at) for rule in RULES) if r), None)
        if found:
            count, name, body, *ports = found
            first, last = model.steps[at], model.steps[at + count - 1]
            pair = "relative" in name
            inputs, outputs = ports or (first[1][:2] if pair else first[1][:1], [last[1][-1]])
            busy = [tensor(a) for a in inputs + outputs]
            # Where the folded step would write over what it is still reading, whichever side is smaller goes through
            # a spare buffer: the inputs concerned are copied there first, or the outputs are made there.
            own = [tensor(s[1][-1]) for s in model.steps[at:at + count - 1]]
            shared = [i for i in inputs if any(memory.overlap(tensor(i), tensor(o)) for o in outputs)]
            moved, spare = [], None
            if shared:
                for side in sorted((shared, outputs), key=lambda side: sum(map(memory.room, side))):
                    spare = memory.spare(sum(map(memory.room, side)), busy, own)
                    if spare:
                        moved = side
                        break
                else:
                    skipped.append(name)
                    found = None
        if not found:
            out.append(model.steps[at][2])
            at += 1
            continue
        offset, before, after, place = 0, [], [], {}
        for a in moved:
            size = memory.bytes[tensor(a)]
            place[a] = f"{a[:a.index(')') + 1]}((char*){spare}+{offset})"
            if moved is shared:
                before.append(f"  memcpy((char*){spare}+{offset}, {tensor(a)}, {size});")
            else:
                after.append(f"  memcpy({tensor(a)}, (char*){spare}+{offset}, {size});")
            offset += memory.room(a)
        inputs, outputs = [[place.get(a, a) for a in side] for side in (inputs, outputs)]
        full = f"{name}_{len(done)}"
        signature = ", ".join([f"const {a}" for a in parameters([i.replace("const ", "") for i in inputs], ["a", "b"] if pair else numbered("x", len(inputs)))]
                              + parameters(outputs, numbered("y", len(outputs))))
        code.append(f"// Fold: {count} steps as one ({first[0]} .. {last[0]})\nvoid {full}({signature}) {{\n{body}}}\n\n")
        out += [*before, f"  {full}({', '.join(inputs + outputs)});", *after]
        done.append((name, count))
        at += count
    body = "void run_model(void){\n" + "\n".join(out)
    return text.replace(model.body, "".join(code) + body, 1), done, skipped
