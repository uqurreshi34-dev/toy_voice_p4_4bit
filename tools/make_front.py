"""Put another ear's numbers into the front that femtoml.com built.

    python tools/make_front.py path/to/ear_front_64.int8.onnx

An ear trained further has the same steps and sizes as the one femtoml.com built: only its weights and scales differ.
They are written where femtoml.com wrote them, in main/front/weights_0.c and main/front/model.c, and nothing else changes
there. An ear with other steps or sizes stops with a message: that one needs a new build. Afterwards run make_fast.py
and make_model_api.py. Given the ear femtoml.com built, it writes the very same files (tests/test_ear.py)."""
import re
import sys
from pathlib import Path

import numpy as np
import onnx
from onnx import numpy_helper

FRONT = Path(__file__).resolve().parents[1] / "main" / "front"


def need(ok, message):
    if not ok:
        sys.exit(f"STOPPED: {message}")


def real(x):
    return f"{float(np.float32(x))!r}f"


class Front:
    def __init__(self, path):
        g = onnx.load(path).graph
        v = {t.name: numpy_helper.to_array(t) for t in g.initializer}
        self.kinds = [n.op_type for n in g.node]
        pair = lambda n: (v[n.input[1]].item(), v[n.input[2]].item())
        self.quantise = [pair(n) for n in g.node if n.op_type == "QuantizeLinear"]
        self.restore = [pair(n) for n in g.node if n.op_type == "DequantizeLinear"]
        self.convs = [[v[i] for i in n.input[1:]] for n in g.node if n.op_type == "QLinearConv"]
        self.last = [v[i].item() for n in g.node if n.op_type == "Mul" for i in n.input if i in v]
        need((len(self.quantise), len(self.restore), len(self.convs), len(self.last)) == (3, 3, 3, 1), "not the front that femtoml.com built")
        need(not any(c[4].any() for c in self.convs), "weights with a zero point")


def weights(text, front):
    tables = [t for c in front.convs for t in (c[2], c[7])]
    found = list(re.finditer(r"(WEIGHTS_FLASH const (int8_t|int32_t) \S+ \w+((?:\[\d+\])+) = \{\n)(.*?)(\n\};)", text, re.S))
    need(len(found) == len(tables), "weights_0.c holds another number of tables")
    out, at = [], 0
    for m, t in zip(found, tables):
        sizes = [int(s) for s in re.findall(r"\d+", m[3])]
        need(sizes == list(t.shape) and m[2] == t.dtype.name + "_t", f"a table of {t.shape}, but the build has {sizes}")
        flat = [str(x) for x in t.reshape(-1)]
        rows = "\n".join("  " + ",".join(flat[i:i + 16]) + "," for i in range(0, len(flat), 16))
        out += [text[at:m.end(1)], rows]
        at = m.start(5)
    return "".join(out) + text[at:]


def model(text, front):
    def swap(pattern, values, text):
        """Every place `pattern` matches gets the next of `values`."""
        left = iter(values)
        text, n = re.subn(pattern, lambda m: next(left), text)
        need(n == len(values), f"model.c has {n} places like {pattern!r}, not {len(values)}")
        return text

    q, d, convs = front.quantise, front.restore, front.convs
    places = [q[0], d[0], q[1]]
    text = swap(r"const float s=[^;]+; const int z=-?\d+;", [f"const float s={real(s)}; const int z={z};" for s, z in places], text)
    text = swap(r"X_ZP=-?\d+,W_ZP=0,Y_ZP=-?\d+;", [f"X_ZP={c[1].item()},W_ZP=0,Y_ZP={c[6].item()};" for c in convs], text)
    scales = []
    for c in convs:                                             # in double, as FEMTO-ML does: the compiler rounds it, once
        s = float(c[0]) * c[3].astype(np.float64) / float(c[5])
        scales.append(f"static const float scale[{len(s)}]={{{','.join(f'{float(x)!r}f' for x in s)}}}")
    text = swap(r"static const float scale\[\d+\]=\{[^}]*\}", scales, text)
    text = swap(r"const float t0=[^*;]+\*\(float\)\(\(int\)in0\[k\]-\([^)]*\)\);", [f"const float t0={real(s)}*(float)((int)in0[k]-({z}));" for s, z in d[1:]], text)
    text = swap(r"int t1=\(int\)lroundf\(t0/[^)]+\)\+\([^)]*\);", [f"int t1=(int)lroundf(t0/{real(q[2][0])})+({q[2][1]});"], text)
    return swap(r"const float t1=t0\*[^;]+;", [f"const float t1=t0*{real(front.last[0])};"], text)


def main():
    need(len(sys.argv) == 2, __doc__)
    front = Front(sys.argv[1])
    made = {"weights_0.c": weights, "model.c": model}
    made = {name: change((FRONT / name).read_text(encoding="utf-8"), front) for name, change in made.items()}
    for name, text in made.items():
        (FRONT / name).write_bytes(text.encode())
    print(f"{Path(sys.argv[1]).name}: {sum(c[2].size for c in front.convs) / 1e6:.2f} million weights in main/front")


if __name__ == "__main__":
    main()
