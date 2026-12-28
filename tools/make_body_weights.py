"""Pack the int8 body (made by make_chip_files.py, body:...) for main/ear_body.c.

    python tools/make_body_weights.py path/to/ear_body_1000.int8.onnx

Writes knowledge/ear_weights.bin (every table, 16-byte aligned) and main/ear_weights.h (sizes, scales, where each table
is). Everything is read from the model; a model with a different layout stops with a message.
"""
import collections
import sys
from pathlib import Path

import numpy as np
import onnx
from onnx import numpy_helper

from ear_sound import fingerprint

MAIN = Path(__file__).resolve().parents[1] / "main"


def need(ok, message):
    if not ok:
        sys.exit(f"STOPPED: {message}")


class Model:
    def __init__(self, path):
        g = onnx.load(path).graph
        self.nodes = list(g.node)
        self.values = {t.name: numpy_helper.to_array(t) for t in g.initializer}
        self.maker = {o: n for n in g.node for o in n.output}
        self.users = collections.defaultdict(list)
        for n in g.node:
            for i in n.input:
                self.users[i].append(n)
        self.steps = g.input[0].type.tensor_type.shape.dim[1].dim_value

    def kind(self, op):
        return [n for n in self.nodes if n.op_type == op]

    def number(self, name):
        return self.values[name].reshape(()).item()


class Blob:
    def __init__(self):
        self.data = bytearray()

    def add(self, array, kind):
        self.data += bytes(-len(self.data) % 16)
        at = len(self.data)
        self.data += np.ascontiguousarray(array).tobytes()
        return f"(const {kind} *)(ear_weights_bin + {at})"


def real(x):
    return float(np.float32(x)).hex() + "f"


def scale_of(scale, zero):
    return f"{{{real(scale)}, {int(zero)}}}"


class Dense:
    """One QLinearConv with kernel 1."""

    def __init__(self, m, node):
        v = [m.values.get(i) for i in node.input[1:]]
        self.in_scale, self.in_zero, w, self.w_scale, w_zero, self.out_scale, self.out_zero = v[:7]
        need(w.ndim == 3 and w.shape[2] == 1 and not np.any(w_zero), f"{node.name} is not a plain int8 layer")
        self.w = w[:, :, 0]
        self.outputs, self.inputs = self.w.shape
        self.bias = v[7] if len(v) > 7 else np.zeros(self.outputs, np.int32)
        self.name, self.node = node.name, node

    def write(self, blob, lut=None):
        row_bytes = (self.inputs + 15) & ~15
        rows = np.zeros((self.outputs, row_bytes), np.int8)
        rows[:, :self.inputs] = self.w
        offset = self.bias.astype(np.int64) - int(self.in_zero) * self.w.astype(np.int64).sum(1)
        room = np.iinfo(np.int32).max - 128 * 128 * self.inputs
        need(np.abs(offset).max() <= room, f"{self.name}: a sum could pass 32 bits")
        # In double, rounded once at the end: as FEMTO-ML does.
        scale = float(self.in_scale) * self.w_scale.astype(np.float64) / float(self.out_scale)
        scale = np.broadcast_to(scale, (self.outputs,)).astype(np.float32)
        table = blob.add(lut, "int8_t") if lut is not None else "0"
        return (f"{{{blob.add(rows, 'int8_t')}, {blob.add(offset.astype(np.int32), 'int32_t')}, {blob.add(scale, 'float')}, {table}, "
                f"{self.inputs}, {self.outputs}, {row_bytes}, {int(self.out_zero)}}}")


def swish_table(up, down):
    q = np.arange(-128, 128)
    x = np.float32(up.out_scale) * (q - int(up.out_zero)).astype(np.float32)
    with np.errstate(over="ignore"):                            # far below zero the gate is simply shut
        y = (x * (np.float32(1) / (np.float32(1) + np.exp(-x)))) / np.float32(down.in_scale)
    away = np.sign(y) * np.floor(np.abs(y) + 0.5)                # the same rounding as C's lroundf
    return np.clip(away + int(down.in_zero), -128, 127).astype(np.int8)


def main():
    need(len(sys.argv) == 2, __doc__)
    m, blob = Model(sys.argv[1]), Blob()
    dense = [Dense(m, n) for n in m.kind("QLinearConv")]
    norms, depthwise = m.kind("LayerNormalization"), m.kind("Conv")
    layers = len(depthwise)
    width, steps = dense[0].inputs, m.steps
    heads = sum(d.outputs == 2 * steps - 1 for d in dense) // layers
    each = 10 + heads
    need(len(dense) == layers * each + 1 and len(norms) == 5 * layers, "unknown number of steps in a layer")
    # Adds of a fixed bias to the queries, two in each layer: for the keys, then for the position tables.
    biases = [n for n in m.kind("Add") if any(i in m.values for i in n.input)]
    need(len(biases) == 2 * layers, f"expected {2 * layers} query biases, found {len(biases)}")

    def norm(n):
        return f"{{{blob.add(m.values[n.input[1]], 'float')}, {blob.add(m.values[n.input[2]], 'float')}}}"

    def feed(n, up, down):
        return (f"{{{norm(n)}, {scale_of(up.in_scale, up.in_zero)}, {scale_of(down.out_scale, down.out_zero)}, "
                f"{up.write(blob, swish_table(up, down))}, {down.write(blob)}, {int(down.in_zero)}}}")

    into = lambda d: scale_of(d.in_scale, d.in_zero)
    out = lambda d: scale_of(d.out_scale, d.out_zero)
    many = lambda items: "{" + ", ".join(items) + "}"
    rows = []
    for k in range(layers):
        up1, down1, q, key, value, *position, join, widen, joined, up2, down2 = dense[k * each:(k + 1) * each]
        shapes = [(d.inputs, d.outputs) for d in (down1, q, key, value, join, joined, down2)]
        inner = up1.outputs
        need(shapes == [(inner, width)] + [(width, width)] * 5 + [(inner, width)] and widen.outputs == 2 * width
             and all((d.inputs, d.outputs) == (width // heads, 2 * steps - 1) for d in position), f"layer {k} is laid out differently")
        need(q.in_scale == key.in_scale == value.in_scale and q.in_zero == key.in_zero == value.in_zero, f"layer {k}: query, key and value inputs differ")
        w = depthwise[k]
        gate = m.users[widen.node.output[0]][0]
        need(gate.op_type == "DequantizeLinear", f"layer {k}: the gate does not follow its layer")
        u, v = (m.values[next(i for i in n.input if i in m.values)].reshape(-1) for n in biases[2 * k:2 * k + 2])
        # Which bias goes to the position tables is read from the wiring, not from the order.
        reaches = lambda n: any("chip_head" in o for s in follow(m, n.output[0]) for o in s.output)
        first, second = reaches(biases[2 * k]), reaches(biases[2 * k + 1])
        need(first != second, f"layer {k}: could not tell the two query biases apart")
        query_bias, position_bias = (v, u) if first else (u, v)
        need(u.size == v.size == width and list(m.values[w.input[1]].shape[:2]) == [width, 1], f"layer {k}: unknown sizes")
        ns = norms[5 * k:5 * k + 5]
        rows.append("    {" + ",\n     ".join([
            feed(ns[0], up1, down1), feed(ns[3], up2, down2),
            "{" + ", ".join([norm(ns[1]), into(q), out(q), out(key), out(value), into(join), out(join), blob.add(query_bias, "float"),
                             blob.add(position_bias, "float"), many(into(d) for d in position), many(out(d) for d in position),
                             q.write(blob), key.write(blob), value.write(blob), many(d.write(blob) for d in position), join.write(blob)]) + "}",
            "{" + ", ".join([norm(ns[2]), into(widen), out(widen), into(joined), out(joined), widen.write(blob), joined.write(blob),
                             blob.add(m.values[w.input[1]], "float"), blob.add(m.values[w.input[2]], "float")]) + "}",
            norm(ns[4])]) + "}")
    last = dense[-1]
    need(last.inputs == width, "unknown last step")
    divide = m.kind("Div")
    attention_scale = {m.number(n.input[1]) for n in divide}
    eps = {a.f for n in norms for a in n.attribute if a.name == "epsilon"}
    need(len(attention_scale) == 1 and len(eps) == 1, "the layers use different constants")
    text = f"""// Made by tools/make_body_weights.py from {Path(sys.argv[1]).name}. Do not edit.
#pragma once
#define EAR_LAYERS {layers}
#define EAR_WIDTH {width}
#define EAR_HEADS {heads}
#define EAR_WIDEN {inner}
#define EAR_KERNEL {m.values[depthwise[0].input[1]].shape[2]}
#define EAR_TOKENS {last.outputs}
#define EAR_BODY_MAX_STEPS {steps}
#define EAR_NORM_EPS {real(eps.pop())}
#define EAR_ATTENTION_SCALE {real(attention_scale.pop())}

#define EAR_TAUGHT_WITH 0x{fingerprint():08x}u  // ear_sound.h must say the same: ear_features.c checks it

#include "ear_body.h"

extern const unsigned char ear_weights_bin[] asm("ear_weights_bin");  // ear_tables.c

#ifdef EAR_WEIGHTS_TABLES
static const EarLayer ear_layers[EAR_LAYERS] = {{
""" + ",\n".join(rows) + f"""
}};
static const EarScale ear_last_in = {into(last)};
static const EarDense ear_last = {last.write(blob)};
#endif
"""
    (MAIN / "ear_weights.h").write_text(text, encoding="ascii")
    (MAIN.parent / "knowledge" / "ear_weights.bin").write_bytes(blob.data)
    print(f"{layers} layers, width {width}, {heads} heads, up to {steps} steps: {len(blob.data) / 1e6:.2f} MB")


def follow(m, tensor):
    """The steps that a tensor flows into, up to and including the first int8 ones."""
    seen, todo = [], [tensor]
    while todo:
        for n in m.users[todo.pop()]:
            if n not in seen and n.op_type not in ("MatMul", "QuantizeLinear"):
                seen.append(n)
                todo += n.output
    return seen


if __name__ == "__main__":
    main()
