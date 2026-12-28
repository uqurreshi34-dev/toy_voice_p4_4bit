"""Write a sped-up copy of FEMTO-ML's model.c, without changing a single output.

    python tools/make_fast.py main/front/model.c main/front_fast.c
    python tools/make_fast.py main/layer/model.c main/layer_fast.c

Copied from Jenny's bench (jenny_p4_bench) and extended for the ear: depthwise convs, FEMTO's fused
steps, int8 convs with a lookup table or a batch, and runs of steps done as one (fold_steps.py).

femtoml.com's model.c is not changed. In the copy:
  - every function headed '// Conv1D(float)' keeps its name and arguments, but its body becomes one
    call to conv1d_f32_ncl() (fast_conv.c) with the same sizes: the same results, faster;
  - every function headed '// ConvTranspose1D' becomes one call to conv_transpose1d_f32_ncl()
    (fast_conv.c): the same order of additions, on both cores;
  - every function headed '// MatMul' becomes one call to matmul_f32() (fast_matmul.c): each output
    still adds its products in the same order, on both cores;
  - every call to the int8 kernel conv1d_ncl_s8_fscale_simd() becomes
    conv1d_ncl_s8_fscale_simd_2core() (fast_int8.c): the same arguments and output, on both cores;
  - every step whose whole body is one loop 'for(int i=0;i<N;++i)' that works each element on its
    own (y[i] from x[i]: tanh, sigmoid, quantise, add...) runs half its elements on each core;
  - Softmax and LayerNormalization work their rows on both cores (each row is worked on its own);
  - a constant-zero Pad of the last axis only becomes row copies (memset / memcpy): the same values;
  - a Transpose works in 16 x 16 tiles on both cores: the same values, fewer cache misses.
Everything else is copied as it is.
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from fold_steps import fold  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
MODEL = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else ROOT / "main" / "model" / "model.c"
OUT = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else ROOT / "main" / "model_fast.c"

HEADER = re.compile(r"^// Conv1D\(float\) .*\n(void (op_\w+)\((const float\* x, const float\* w, (const float\* bias, )?float\* y)\) \{\n)", re.M)
SIZES = re.compile(r"const int Cin=(\d+),L_in=(\d+),K_out=(\d+),Kw_=(\d+),Lo=(\d+),stride=(\d+),dil=(\d+),pad=(\d+);")
BATCH = re.compile(r"for\(int n=0;n<(\d+);n\+\+\)")
# The loop FEMTO writes, with the sizes taken out: only bodies that match it exactly are replaced.
EXPECTED = re.compile(
    r"^  const int Cin=\d+,L_in=\d+,K_out=\d+,Kw_=\d+,Lo=\d+,stride=\d+,dil=\d+,pad=\d+;\n"
    r"  for\(int n=0;n<\d+;n\+\+\)\n"
    r"    for\(int k=0;k<K_out;k\+\+\)\n"
    r"      for\(int lo=0;lo<Lo;lo\+\+\)\{\n"
    r"        float acc=(bias\[k\]|0\.0f);\n"
    r"        for\(int c=0;c<Cin;c\+\+\)\n"
    r"          for\(int fw=0;fw<Kw_;fw\+\+\)\{\n"
    r"            int il=lo\*stride\+fw\*dil-pad;\n"
    r"            if\(il>=0&&il<L_in\) acc\+=x\[n\*Cin\*L_in\+c\*L_in\+il\]\*w\[k\*Cin\*Kw_\+c\*Kw_\+fw\];\n"
    r"          \}\n"
    r"        y\[n\*K_out\*Lo\+k\*Lo\+lo\]=acc;\n"
    r"      \}\n$")


CONVT_HEADER = re.compile(r"^// ConvTranspose1D .*\n(void (op_\w+)\(const float\* x, const float\* w, float\* y\) \{\n)", re.M)
CONVT_SIZES = re.compile(r"const int Cin=(\d+),Cout=(\d+),Lin=(\d+),Lout=(\d+),Kw_=(\d+),stride=(\d+),dil=(\d+),pad=(\d+);")
CONVT_EXPECTED = re.compile(
    r"^  const int Cin=\d+,Cout=\d+,Lin=\d+,Lout=\d+,Kw_=\d+,stride=\d+,dil=\d+,pad=\d+;\n"
    r"  for\(int i=0;i<(\d+);\+\+i\) y\[i\]=0\.0f;\n"
    r"  for\(int n=0;n<(\d+);n\+\+\)\n"
    r"  for\(int cin=0;cin<Cin;cin\+\+\)\{\n"
    r"    for\(int li=0;li<Lin;li\+\+\)\{\n"
    r"      float xv=x\[n\*Cin\*Lin\+cin\*Lin\+li\];\n"
    r"      for\(int co=0;co<Cout;co\+\+\)\n"
    r"        for\(int fw=0;fw<Kw_;fw\+\+\)\{\n"
    r"          int lo=li\*stride\+fw\*dil-pad;\n"
    r"          if\(lo>=0&&lo<Lout\) y\[n\*Cout\*Lout\+co\*Lout\+lo\]\+=xv\*w\[cin\*Cout\*Kw_\+co\*Kw_\+fw\];\n"
    r"        \}\n"
    r"    \}\n"
    r"  \}\n$")

MATMUL_HEADER = re.compile(r"^// MatMul .*\n(void (op_\w+)\(const float\* A, const float\* B, float\* Y\) \{\n)", re.M)
MATMUL_EXPECTED = re.compile(
    r"^  int BATCH=(\d+), M=(\d+), K=(\d+), N=(\d+);\n"
    r"  for\(int bt=0;bt<BATCH;\+\+bt\)\n"
    r"   for\(int i=0;i<M;\+\+i\) for\(int j=0;j<N;\+\+j\)\{\n"
    r"     float acc=0\.f;\n"
    r"     for\(int p=0;p<K;\+\+p\) acc\+=A\[\(\(bt\)\*M\+i\)\*K\+p\]\*B\[\(\((bt|0)\)\*K\+p\)\*N\+j\];\n"
    r"     Y\[\(bt\*M\+i\)\*N\+j\]=acc; \}\n$")


# A step whose body is constants then one loop over i that writes element i from element i only.
ANY_FUNCTION = re.compile(r"^void (op_\w+)\(([^)]*)\) \{\n(.*?)\n\}\n", re.M | re.S)
ONE_LOOP = re.compile(r"^((?:  (?:static )?const [^\n]*;\n)*)  for\(int i=0;i<(\d+);\+\+i\)(.*)$", re.S)
# Anything that could make element i depend on another element, or on the order of the loop.
NOT_ELEMENTWISE = re.compile(r"\[i\s*[-+]|i-1|i\+1|\+=|-=|\*=|/=|\bfor\(.*\bfor\(|static [^c]|\bi\s*[<>]|\bi\s*%|\bi\s*/")
# Below this many elements, handing half to core 1 costs more than it saves.
TWO_CORE_MIN_ELEMENTS = 2048


def split_elementwise(name, args, body):
    """The step rewritten to run half its elements on each core, or None if it does not qualify."""
    match = ONE_LOOP.match(body)
    if not match or body.count("for(") != 1:
        return None

    consts, count, loop = match.group(1), int(match.group(2)), match.group(3)
    # A repeating constant, k[i%N], is only read: any element may use it.
    if "static const float k[" in consts:
        checked = re.sub(r"\bk\[i%\d+\]", "k", loop)
    else:
        checked = loop
    if count < TWO_CORE_MIN_ELEMENTS or NOT_ELEMENTWISE.search(checked):
        return None

    params = [a.strip() for a in args.split(",")]
    if len(params) > 4 or not all(re.fullmatch(r"(const )?(float|int8_t|uint8_t|int32_t)\* \w+", a) for a in params):
        return None

    unpack = "".join(f"  {a.rsplit(' ', 1)[0]} {a.rsplit(' ', 1)[1]}=({a.rsplit(' ', 1)[0]})p->a[{k}];\n"
                     for k, a in enumerate(params))
    names = ", ".join(f"(void*){a.rsplit(' ', 1)[1]}" for a in params)
    half = (f"static void {name}_half(void* arg, int part) {{\n"
            f"  const Ptrs* p=(const Ptrs*)arg;\n{unpack}"
            f"  const int i0=part?{count // 2}:0, i1=part?{count}:{count // 2};\n"
            f"{consts}  for(int i=i0;i<i1;++i){loop}\n}}\n")
    whole = f"void {name}({args}) {{\n  Ptrs p={{{{{names}}}}};\n  two_cores_run({name}_half, &p);\n}}\n"
    return half + whole


# ---- Softmax / LayerNormalization rows on both cores ---------------------------------------------
ROWS_HEADER = re.compile(r"^// (Softmax|LayerNormalization) .*\nvoid (op_\w+)\(const float\* x, float\* y\) \{\n", re.M)
ROW_LOOP = re.compile(r"for\(int o=0;o<(outer|OUTER);\+\+o\)")
ROW_COUNT = re.compile(r"\b(?:outer|OUTER)=(\d+)")


def split_rows(text):
    out, cursor, names = [], 0, []
    for match in ROWS_HEADER.finditer(text):
        name = match.group(2)
        body_start = match.end()
        body_end = text.index("\n}\n", body_start) + 1
        body = text[body_start:body_end]
        loops = ROW_LOOP.findall(body)
        rows = ROW_COUNT.search(body)
        if len(loops) != 1 or not rows or "inner=1" not in body and loops[0] == "outer":
            continue                                   # not the one-row-at-a-time form: leave it
        n = int(rows.group(1))
        if n < 2:
            continue
        var = loops[0]
        body = ROW_LOOP.sub(f"for(int o=part?{var}/2:0;o<(part?{var}:{var}/2);++o)", body)
        half = (f"static void {name}_half(void* arg, int part) {{\n"
                f"  const Ptrs* p=(const Ptrs*)arg;\n"
                f"  const float* x=(const float*)p->a[0];\n  float* y=(float*)p->a[1];\n"
                f"{body}}}\n")
        whole = (f"void {name}(const float* x, float* y) {{\n  Ptrs p={{{{(void*)x, (void*)y}}}};\n"
                 f"  two_cores_run({name}_half, &p);\n}}\n")
        out.append(text[cursor:match.start()])
        out.append(text[match.start():match.start() + match.group(0).index("\n") + 1])  # the comment
        out.append(half + whole)
        cursor = body_end + 2
        names.append(name)
    out.append(text[cursor:])
    return "".join(out), names


# ---- Pad (constant 0, last axis only) as row copies ----------------------------------------------
PAD_HEADER = re.compile(r"^// Pad (\S+)  pads=\[([-\d, ]+)\]  mode=constant  val=0\.0  in=\[([\d, ]+)\] out=\[([\d, ]+)\].*\n"
                        r"void (op_\w+)\(const float\* x, float\* y\) \{\n", re.M)


def fast_pads(text):
    out, cursor, names = [], 0, []
    for match in PAD_HEADER.finditer(text):
        pads = [int(v) for v in match.group(2).split(",")]
        shape_in = [int(v) for v in match.group(3).split(",")]
        shape_out = [int(v) for v in match.group(4).split(",")]
        rank = len(shape_in)
        begin, end = pads[:rank], pads[rank:]
        if (len(pads) != 2 * rank or any(begin[:-1]) or any(end[:-1]) or begin[-1] < 0 or end[-1] < 0
                or shape_out[:-1] != shape_in[:-1] or shape_out[-1] != shape_in[-1] + begin[-1] + end[-1]):
            continue
        rows = 1
        for v in shape_in[:-1]:
            rows *= v
        b, e, n_in, n_out = begin[-1], end[-1], shape_in[-1], shape_out[-1]
        body_start = match.end()
        body_end = text.index("\n}\n", body_start) + 1
        lines = [f"  for(int r=0;r<{rows};++r){{\n",
                 f"    float* yr=y+(long)r*{n_out}; const float* xr=x+(long)r*{n_in};\n"]
        if b:
            lines.append(f"    memset(yr,0,{b}*sizeof(float));\n")
        lines.append(f"    memcpy(yr+{b},xr,{n_in}*sizeof(float));\n")
        if e:
            lines.append(f"    memset(yr+{b + n_in},0,{e}*sizeof(float));\n")
        lines.append("  }\n")
        out.append(text[cursor:body_start])
        out.append("".join(lines))
        cursor = body_end
        names.append(match.group(5))
    out.append(text[cursor:])
    return "".join(out), names


# ---- Transpose in tiles, on both cores -----------------------------------------------------------
TRANSPOSE_HEADER = re.compile(r"^// Transpose .*\nvoid (op_\w+)\(const (float|int8_t)\* x, (?:float|int8_t)\* y\) \{\n", re.M)
LOOP = re.compile(r"for\(int (i\d)=0;\1<(\d+);\+\+\1\)")
TILE = 16


def fast_transposes(text):
    out, cursor, names = [], 0, []
    for match in TRANSPOSE_HEADER.finditer(text):
        name, kind = match.groups()
        body_start = match.end()
        body_end = text.index("\n}\n", body_start) + 1
        body = " ".join(text[body_start:body_end].split())
        loops = LOOP.findall(body)
        stmt = LOOP.sub("", body).strip()
        if not loops or not re.fullmatch(r"y\[[^\]]+\]=x\[[^\]]+\];", stmt) or len(loops) < 2:
            continue
        counts = [int(c) for _, c in loops]
        if counts[-1] * counts[-2] * (1 if len(counts) < 3 else 1) < 1024:
            continue
        # Split the first loop with 2 or more turns between the cores; tile the last two loops.
        split_at = next((k for k, c in enumerate(counts) if c >= 2), None)
        if split_at is None or split_at >= len(loops) - 2:
            split_at = None
        code = []
        for k, (var, count) in enumerate(loops[:-2]):
            if k == split_at:
                code.append(f"for(int {var}=part?{counts[k] // 2}:0;{var}<(part?{counts[k]}:{counts[k] // 2});++{var})")
            else:
                code.append(f"for(int {var}=0;{var}<{count};++{var})")
        (va, na), (vb, nb) = loops[-2], loops[-1]
        na, nb = int(na), int(nb)
        tiles = (f"for(int {va}t=0;{va}t<{na};{va}t+={TILE}) for(int {vb}t=0;{vb}t<{nb};{vb}t+={TILE}) "
                 f"for(int {va}={va}t;{va}<({va}t+{TILE}<{na}?{va}t+{TILE}:{na});++{va}) "
                 f"for(int {vb}={vb}t;{vb}<({vb}t+{TILE}<{nb}?{vb}t+{TILE}:{nb});++{vb}) {stmt}")
        if split_at is None:
            # Nothing to split before the tiles: split the first tiled loop instead.
            half_a = (na + 1) // 2
            tiles = tiles.replace(f"for(int {va}t=0;{va}t<{na};{va}t+={TILE})",
                                  f"for(int {va}t=part?{(half_a + TILE - 1) // TILE * TILE}:0;"
                                  f"{va}t<(part?{na}:{(half_a + TILE - 1) // TILE * TILE});{va}t+={TILE})")
        ctype = "float" if kind == "float" else "int8_t"
        half = (f"static void {name}_half(void* arg, int part) {{\n"
                f"  const Ptrs* p=(const Ptrs*)arg;\n"
                f"  const {ctype}* x=(const {ctype}*)p->a[0];\n  {ctype}* y=({ctype}*)p->a[1];\n"
                f"  {' '.join(code)} {tiles}\n}}\n")
        whole = (f"void {name}(const {ctype}* x, {ctype}* y) {{\n  Ptrs p={{{{(void*)x, (void*)y}}}};\n"
                 f"  two_cores_run({name}_half, &p);\n}}\n")
        out.append(text[cursor:match.start()])
        out.append(text[match.start():match.start() + match.group(0).index("\n") + 1])
        out.append(half + whole)
        cursor = body_end + 2
        names.append(name)
    out.append(text[cursor:])
    return "".join(out), names


# ---- Depthwise float Conv1D (one filter per channel) ----------------------------------------------
DEPTHWISE = re.compile(
    r"^void (op_\w+)\(const float\* x, const float\* w, const float\* bias, float\* y\) \{\n"
    r"  const int Cin=1,L_in=(\d+),K_out=(\d+),Kw_=(\d+),Lo=(\d+),stride=1,dil=1,pad=(\d+);\n"
    r"  for\(int n=0;n<1;n\+\+\)\n.*?\n\}\n", re.M | re.S)


def fast_depthwise(text):
    names = []

    def call(match):
        name, l_in, channels, kw, lo, pad = match.groups()
        names.append(name)
        return (f"void {name}(const float* x, const float* w, const float* bias, float* y) {{\n"
                f"  depthwise1d_f32_ncl(x, w, bias, y, {channels}, {l_in}, {kw}, {lo}, {pad});\n}}\n")

    return DEPTHWISE.sub(call, text), names


# ---- FEMTO's fused element-by-element steps, half on each core -----------------------------------
FUSED = re.compile(r"^// EWFused [^\n]*\nvoid (op_\w+)\(([^)]*)\) \{\n  const int N=(\d+);\n  const int K0=0, K1=N;\n(.*?)\n\}\n", re.M | re.S)


def split_fused(text):
    names = []

    def halves(match):
        name, args, count, body = match.groups()
        params = [a.strip() for a in args.split(",")]
        if int(count) < TWO_CORE_MIN_ELEMENTS or len(params) > 4 or "+=" in body:
            return match.group(0)
        names.append(name)
        unpack = "".join(f"  {a.rsplit(' ', 1)[0]} {a.rsplit(' ', 1)[1]}=({a.rsplit(' ', 1)[0]})p->a[{k}];\n" for k, a in enumerate(params))
        pack = ", ".join(f"(void*){a.rsplit(' ', 1)[1]}" for a in params)
        head = match.group(0).split("\n", 1)[0]
        return (f"{head}\nstatic void {name}_half(void* arg, int part) {{\n  const Ptrs* p=(const Ptrs*)arg;\n{unpack}"
                f"  const int N={count};\n  const int K0=part?N/2:0, K1=part?N:N/2;\n{body}\n}}\n"
                f"void {name}({args}) {{\n  Ptrs p={{{{{pack}}}}};\n  two_cores_run({name}_half, &p);\n}}\n")

    return FUSED.sub(halves, text), names


# ---- Plain copies that reorder: y[...] = x[...] inside nested loops, half of the outermost real loop on each core ----
REORDER = re.compile(r"^void (op_\w+)\(const (\w+)\* x, (\w+)\* y\) \{\n((?: +for\(int \w+=0;\w+<\d+;\+\+\w+\)\n)+) +(y\[[^\]]*\]=x\[[^\]]*\];)\n\}\n", re.M)
LOOP = re.compile(r"for\(int (\w+)=0;\w+<(\d+);\+\+\w+\)")


def split_reorders(text):
    names = []

    def halves(match):
        name, kind, kind_out, loops, copy = match.groups()
        sizes = [(v, int(n)) for v, n in LOOP.findall(loops)]
        count = 1
        for _, n in sizes:
            count *= n
        shared = next((k for k, (_, n) in enumerate(sizes) if n > 1), None)
        if kind != kind_out or shared is None or count < TWO_CORE_MIN_ELEMENTS:
            return match.group(0)
        names.append(name)
        lines = [f"for(int {v}=part?{n}/2:0;{v}<(part?{n}:{n}/2);++{v})" if k == shared else f"for(int {v}=0;{v}<{n};++{v})" for k, (v, n) in enumerate(sizes)]
        return (f"static void {name}_half(void* arg, int part) {{\n  const Ptrs* p=(const Ptrs*)arg;\n  const {kind}* x=(const {kind}*)p->a[0];\n"
                f"  {kind}* y=({kind}*)p->a[1];\n  " + "\n  ".join(lines) + f"\n    {copy}\n}}\n"
                f"void {name}(const {kind}* x, {kind}* y) {{\n  Ptrs p={{{{(void*)x, (void*)y}}}};\n  two_cores_run({name}_half, &p);\n}}\n")

    return REORDER.sub(halves, text), names


def drop_missing_bias(text):
    """femtoml.com defines a convolution without a bias as f(x, w, y) but calls f(x, w, 0, y) (tracker #33)."""
    sizes = {m.group(1): m.group(2).count(",") + 1 for m in re.finditer(r"^void (op_\w+)\(([^)]*)\) \{", text, re.M)}
    fixed = []

    def call(match):
        name, args = match.group(1), match.group(2).split(", ")
        if name in sizes and len(args) == sizes[name] + 1 and args[2] == "0":
            fixed.append(name)
            del args[2]
        return f"  {name}({', '.join(args)});"

    return re.sub(r"^  (op_\w+)\((.*)\);$", call, text, flags=re.M), fixed


def main():
    source, unbiased = drop_missing_bias(MODEL.read_text(encoding="utf-8"))
    source, folded, skipped = fold(source,
                          (MODEL.parent / "activations.h").read_text(encoding="utf-8"))
    out, cursor, replaced = [], 0, []

    for match in HEADER.finditer(source):
        if " g=1 " not in match.group(0).split("\n", 1)[0]:
            continue                                   # depthwise: fast_depthwise() below
        body_start = match.end()
        body_end = source.index("\n}\n", body_start) + 1
        body = source[body_start:body_end]

        if not EXPECTED.match(body):
            sys.exit(f"{match.group(2)}: its loop is not the one this tool knows; model.c changed?")

        cin, l_in, k_out, kw, lo, stride, dil, pad = SIZES.search(body).groups()
        batch = BATCH.search(body).group(1)
        bias = "bias" if match.group(4) else "NULL"
        call = (f"  conv1d_f32_ncl(x, w, {bias}, y, {batch}, {cin}, {l_in}, {k_out}, {kw}, {lo}, "
                f"{stride}, {dil}, {pad});\n")
        out.append(source[cursor:body_start])
        out.append(call)
        cursor = body_end
        replaced.append(match.group(2))

    out.append(source[cursor:])
    text = "".join(out)

    convt = []
    out, cursor = [], 0
    for match in CONVT_HEADER.finditer(text):
        body_start = match.end()
        body_end = text.index("\n}\n", body_start) + 1
        body = text[body_start:body_end]
        expected = CONVT_EXPECTED.match(body)

        if not expected:
            sys.exit(f"{match.group(2)}: its loop is not the one this tool knows; model.c changed?")

        cin, cout, l_in, l_out, kw, stride, dil, pad = CONVT_SIZES.search(body).groups()
        batch = expected.group(2)
        if int(expected.group(1)) != int(batch) * int(cout) * int(l_out):
            sys.exit(f"{match.group(2)}: it zeroes a different size than it writes")

        out.append(text[cursor:body_start])
        out.append(f"  conv_transpose1d_f32_ncl(x, w, y, {batch}, {cin}, {cout}, {l_in}, {l_out}, {kw}, "
                   f"{stride}, {dil}, {pad});\n")
        cursor = body_end
        convt.append(match.group(2))

    out.append(text[cursor:])
    text = "".join(out)

    matmuls = []
    out, cursor = [], 0
    for match in MATMUL_HEADER.finditer(text):
        body_start = match.end()
        body_end = text.index("\n}\n", body_start) + 1
        expected = MATMUL_EXPECTED.match(text[body_start:body_end])

        if not expected:
            sys.exit(f"{match.group(2)}: its loop is not the one this tool knows; model.c changed?")

        batch, m, k, n, b_index = expected.groups()
        out.append(text[cursor:body_start])
        out.append(f"  matmul_f32(A, B, Y, {batch}, {m}, {k}, {n}, {1 if b_index == 'bt' else 0});\n")
        cursor = body_end
        matmuls.append(match.group(2))

    out.append(text[cursor:])
    text = "".join(out)

    split = []
    out, cursor = [], 0
    for match in ANY_FUNCTION.finditer(text):
        name, args, body = match.groups()
        rewritten = split_elementwise(name, args, body)

        if rewritten:
            out.append(text[cursor:match.start()])
            out.append(rewritten)
            cursor = match.end()
            split.append(name)

    out.append(text[cursor:])
    text = "".join(out)
    text, row_steps = split_rows(text)
    text, pads = fast_pads(text)
    text, transposes = fast_transposes(text)
    text, depthwise = fast_depthwise(text)
    text, fused = split_fused(text)
    text, reorders = split_reorders(text)
    int8_calls = text.count("conv1d_ncl_s8_fscale_simd(") + text.count("conv1d_ncl_s8_flut_simd(")
    text = text.replace("conv1d_ncl_s8_fscale_simd(", "ear_conv_s8_fscale(").replace("conv1d_ncl_s8_flut_simd(", "ear_conv_s8_flut(")
    text = text.replace('#include "model.h"\n',
                        '#include "model.h"\n#include "fast_conv.h"\n#include "ear_int8.h"\n#include "ear_folds.h"\n#include "ear_depthwise.h"\n'
                        '#include "fast_matmul.h"\n#include "two_cores.h"\n#include <string.h>\n'
                        f'// Made by tools/make_fast.py from {MODEL.relative_to(ROOT).as_posix()}: float Conv1D,\n'
                        '// ConvTranspose1D and MatMul call fast_conv.c / fast_matmul.c, int8 Conv1D calls go\n'
                        '// through ear_int8.c, element-by-element steps run half on each core. The same\n'
                        '// outputs as model.c. Do not edit.\n'
                        'typedef struct { void* a[4]; } Ptrs;\n', 1)
    if "--scratch-in-psram" in sys.argv:      # for a part whose layers all go through ear_int8.c: the kernels' own scratch lies idle
        text = text.replace('#include "model.h"\n', '#include "model.h"\n#include "esp_attr.h"  // the scratch space is used only by layers ear_int8.c does not take: none of the front\'s\n', 1)
        text = re.sub(r"^(uint8_t p4_scr_\w+\[P4_SCRATCH_BYTES\])", r"EXT_RAM_BSS_ATTR \1", text, flags=re.M)
    OUT.write_text(text, encoding="utf-8")
    print(f"{len(unbiased)} calls without a bias repaired; {sum(n for _, n in folded)} steps folded into {len(folded)}; {len(replaced)} float Conv1D, {len(convt)} ConvTranspose1D, {len(matmuls)} MatMul replaced; "
          f"{int8_calls} int8 Conv1D "
          f"calls and {len(split)} element-by-element steps on both cores; "
          f"{len(depthwise)} depthwise, {len(fused)} fused steps, {len(row_steps)} softmax/layer-norm, {len(pads)} pads, {len(transposes)} transposes and {len(reorders)} reorders sped up -> {OUT}")
    for rule in sorted({n for n, _ in folded}):
        print(f"  {rule}: {sum(n == rule for n, _ in folded)} times")
    if skipped:
        print(f"  WARNING, not folded for lack of a spare buffer: {sorted(set(skipped))}")


if __name__ == "__main__":
    main()
