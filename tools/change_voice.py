"""Put another Jenny's numbers into the voice that femtoml.com built.

    python tools/change_voice.py <folder of the voice that is in now> <folder of the new voice>

Each folder holds graph_a.int8_v4.onnx and graph_b.int8_v4.onnx. A Jenny trained further has the same steps and sizes
as the one femtoml.com built: only her weights, scales and zero points differ. They are written where femtoml.com wrote
them (main/voice/graph_a_fast.c, main/voice/model_fast.c, knowledge/voice.bin) and nothing else changes there.

Every number in those files is first worked out again from the voice that is in now. If a single one does not come out
exactly as it stands there, or the new voice has other steps or sizes, this stops and no file is touched."""
import math
import re
import sys
from collections import defaultdict
from pathlib import Path

import numpy as np
import onnx
from onnx import numpy_helper

ROOT = Path(__file__).resolve().parents[1]
VOICE = ROOT / "main" / "voice"
BLOB = ROOT / "knowledge" / "voice.bin"
GRAPHS = {"a": ("graph_a_fast.c", "ga_w_"), "b": ("model_fast.c", "w_")}
NUMBER = r"-?\d+(?:\.\d+)?(?:e[-+]?\d+)?"


def need(ok, message):
    if not ok:
        sys.exit(f"STOPPED, nothing changed: {message}")


def real(x):
    return f"{float(x)!r}f"


def clean(name):
    return re.sub(r"\W", "_", name)


class Graph:
    """Both voices' graphs side by side: each of today's tables with the new one that does the same job."""

    def __init__(self, old, new):
        graphs = [onnx.load(p).graph for p in (old, new)]
        self.old, new_tables = ({t.name: numpy_helper.to_array(t) for t in g.initializer} for g in graphs)
        steps = [[(n.op_type, sorted(a.SerializeToString() for a in n.attribute)) for n in g.node] for g in graphs]
        need(steps[0] == steps[1], f"{Path(new).name} has other steps")
        same = {}                                            # paired by the job they do: their names can differ
        for a, b in zip(graphs[0].node, graphs[1].node):
            need(len(a.input) == len(b.input), f"{a.name} takes other inputs")
            for x, y in zip(a.input, b.input):
                need((x in self.old) == (y in new_tables), f"{a.name} takes other inputs")
                need(same.setdefault(x, y) == y, f"{x} does two jobs")
        self.new = {x: new_tables[y] for x, y in same.items() if x in self.old}
        for name, table in self.new.items():
            need((table.shape == self.old[name].shape or table.size == self.old[name].size == 1) and table.dtype == self.old[name].dtype, f"{name} has another size")
        self.convs = {clean(n.name): n.input for n in graphs[0].node if n.op_type == "QLinearConv"}
        for inputs in self.convs.values():
            need(not self.new[inputs[5]].any(), f"{inputs[5]}: weights with a zero point")
        self.pairs = {(n.input[1], n.input[2]) for n in graphs[0].node if n.op_type in ("QuantizeLinear", "DequantizeLinear")}
        self.pairs |= {(i[a], i[a + 1]) for i in self.convs.values() for a in (1, 6)}
        self.by_value = defaultdict(set)                     # a scale and its zero point, as they stand in the C code
        for s, z in self.pairs:
            self.by_value[self.old[s].item(), self.old[z].item()].add((self.new[s].item(), self.new[z].item()))
        self.numbers = defaultdict(set)                      # the other single numbers (0.1, 3.0, 1e-5 ...)
        for name, table in self.new.items():
            if table.dtype == np.float32 and table.size == 1 and not name.endswith("_scale"):
                self.numbers[self.old[name].item()].add(table.item())

    def pair(self, scale, zero):
        found = self.by_value.get((float(scale), int(zero)), set())
        need(len(found) == 1, f"the scale {scale} ({zero}) has {len(found)} meanings")
        return next(iter(found))

    def conv_scales(self, name, tables):
        i = self.convs[name]
        s = float(tables[i[1]]) * tables[i[4]].astype(np.float64) / float(tables[i[6]])   # in double, as FEMTO-ML does
        return [float(x) for x in np.atleast_1d(s)]


def lookup(kind, scale, zero):
    turn = math.tanh if kind == "tanh" else lambda x: 1.0 / (1.0 + math.exp(-x))
    return [turn(float(scale) * (q - zero)) for q in range(-128, 128)]


def leaky(into, out, slope):
    x = np.float32(into[0]) * (np.arange(-128, 128) - into[1]).astype(np.float32)
    y = np.where(x >= 0, x, np.float32(slope) * x).astype(np.float32) / np.float32(out[0])
    return np.clip(np.rint(y) + out[1], -128, 127).astype(int)


def rewrite(text, g):
    """The C code with the new voice's numbers, and with today's worked out again: that one must equal `text`."""
    out = []
    for block in re.split(r"(?m)^(?=// |static void op_|void op_)", text):
        was, now = block, block
        conv = re.match(r"void op_(\w+)\(", block)
        conv = conv[1] if conv and conv[1] in g.convs else None

        def swap(pattern, work):
            """`work` gives the text for today's voice and for the new one, for each place that matches."""
            nonlocal was, now
            made = [work(m) for m in re.finditer(pattern, block)]
            a, b = iter(made), iter(made)
            need(len(re.findall(pattern, now)) == len(made), "two rules want the same number")
            was, now = re.sub(pattern, lambda m: next(a)[0], was), re.sub(pattern, lambda m: next(b)[1], now)

        def paired(shape, scale=1, zero=2, write=real):
            def work(m):
                s, z = g.pair(m[scale], m[zero])
                return shape.format(s=write(float(m[scale])), z=int(m[zero])), shape.format(s=write(s), z=z)
            return work

        swap(rf"const float s=({NUMBER})f; const int z=(-?\d+);", paired("const float s={s}; const int z={z};"))
        swap(rf"(?<=\=)({NUMBER})f\*\(float\)\(\(int\)(in\d\[[^]]+\])-\((-?\d+)\)\)",
             lambda m: paired("{s}*(float)((int)" + m[2].replace("{", "{{") + "-({z}))", 1, 3)(m))
        swap(rf"(?<=/)({NUMBER})f\)\+\((-?\d+)\);", paired("{s})+({z});"))
        if conv:
            i = g.convs[conv]
            voices = (g.old, g.new)
            epilogue = re.search(rf"in=\(({NUMBER}),(-?\d+)\) out=\(({NUMBER}),(-?\d+)\)", block)
            swap(r"X_ZP=-?\d+,W_ZP=0,Y_ZP=-?\d+;", lambda m: [f"X_ZP={v[i[2]].item()},W_ZP=0,Y_ZP={v[i[7]].item()};" for v in voices])
            swap(r"static const float scale\[\d+\]=\{[^}]*\}",
                 lambda m: [f"static const float scale[{len(s)}]={{{','.join(map(real, s))}}}" for s in (g.conv_scales(conv, v) for v in voices)])
            if epilogue:                                     # LeakyRelu as a table: the step after this conv
                after = [(s, z) for s, z in g.pairs if f"{float(g.old[s]):.6g}" == f"{float(epilogue[3]):.6g}" and g.old[z].item() == int(epilogue[4])]
                need(len(after) == 1, f"{conv}: no single step after it")
                into = [(float(v[i[6]]), v[i[7]].item()) for v in voices]
                to = [(float(v[after[0][0]]), v[after[0][1]].item()) for v in voices]
                swap(r"in=\([^)]*\) out=\([^)]*\)", lambda m: [f"in=({a[0]:.6g},{a[1]}) out=({b[0]:.6g},{b[1]})" for a, b in zip(into, to)])
                swap(r"static const int8_t lut\[256\]=\{[^}]*\}",
                     lambda m: [f"static const int8_t lut[256]={{{', '.join(map(str, leaky(a, b, g.slope)))}}}" for a, b in zip(into, to)])

        def table(m):                                        # tanh and sigmoid as tables
            have = [float(x) for x in re.findall(rf"({NUMBER})f", m[2])]
            for kind in ("tanh", "sigmoid"):
                for (s, z), new in g.by_value.items():
                    if np.allclose(lookup(kind, s, z), have, rtol=1e-9, atol=0):
                        need(len(new) == 1, f"the scale {s} has {len(new)} meanings")
                        return [f"{m[1]}{', '.join(map(real, lookup(kind, *p)))}}}" for p in ((s, z), next(iter(new)))]
            need(False, "a table that is neither tanh nor sigmoid")
        swap(r"(static const float lut\d\[256\]=\{)([^}]*)\}", table)

        def learned(m):                                      # LayerNorm's own numbers
            have = np.array([float(x) for x in re.findall(rf"({NUMBER})f", m[2])], np.float32)
            names = [n for n, t in g.old.items() if t.dtype == np.float32 and t.size == have.size and np.array_equal(t.reshape(-1), have)]
            new = {g.new[n].tobytes() for n in names}
            need(len(new) == 1, f"{m[1]} has {len(new)} meanings")
            return [f"{m[1]}{','.join(real(x) for x in t)}}}" for t in (have, np.frombuffer(next(iter(new)), np.float32))]
        swap(r"(static const float (?:sc|bi)\[\d+\] = \{)([^}]*)\}", learned)

        # Whatever is left must be a number that is the same in both voices.
        left = re.sub(r"(?m)^\s*//.*$|\{[^{}]*\}", "", block)
        left = re.sub(rf"const float s={NUMBER}f|=({NUMBER})f\*\(float\)\(\(int\)in|/{NUMBER}f\)\+\(", "", left)
        for x in re.findall(rf"(?<![\w.])({NUMBER})f\b", left):
            need(g.numbers.get(float(x), {float(x)}) == {float(x)}, f"{x} differs in the new voice")
        out.append((was, now))
    return "".join(a for a, _ in out), "".join(b for _, b in out)


def main():
    need(len(sys.argv) == 3, __doc__)
    files, blob = {}, bytearray(BLOB.read_bytes())
    places, at = [], 0
    for line in (VOICE / "tables.S").read_text(encoding="ascii").splitlines():
        if m := re.match(r"\s+\.balign (\d+)", line):
            at += -at % int(m[1])
        elif (m := re.match(r"(\w+):$", line)) and not m[1].startswith("voice_tables"):
            places.append([m[1], at, 0])
        elif m := re.match(r"\s+\.skip (\d+)", line):
            places[-1][2] = int(m[1])
            at += int(m[1])
    need(at == len(blob), "voice.bin and tables.S do not belong together")

    swapped = 0
    for letter, (source, front) in GRAPHS.items():
        g = Graph(*(Path(folder) / f"graph_{letter}.int8_v4.onnx" for folder in sys.argv[1:]))
        g.slope = np.float32(0.1)
        text = (VOICE / source).read_text(encoding="utf-8")
        again, files[source] = rewrite(text, g)
        for a, b in zip(text.splitlines(), again.splitlines()):
            need(a == b, f"{source}: today's voice does not come out the same\n  {a[:200]}\n  {b[:200]}")
        need(text == again, f"{source}: today's voice does not come out the same")
        named = {front + clean(n): n for n in g.old}
        for name, start, size in places:
            if name.startswith("het_") or name.startswith("ga_") != front.startswith("ga_"):
                continue
            need(name in named, f"{name} is in no graph")
            old, new = g.old[named[name]].tobytes(), g.new[named[name]].tobytes()
            need(bytes(blob[start:start + size]) == old, f"{name}: today's table is another one")
            blob[start:start + size] = new
            swapped += old != new
    for name, text in files.items():
        (VOICE / name).write_bytes(text.encode())
    BLOB.write_bytes(blob)
    print(f"Changed: {swapped} tables, and every scale in {len(files)} files. Today's voice came out exactly the same first.")


if __name__ == "__main__":
    main()
