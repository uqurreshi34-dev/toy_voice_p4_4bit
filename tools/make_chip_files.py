"""Turn the listening model (sherpa-onnx NeMo Conformer-CTC, full precision) into 8-bit files for femtoml.com.

    python make_chip_files.py --model model.onnx --clips folder_of_wavs --out chip_files front:64 body:100,200,300,500,700,1000

Each part is NAME:FRAMES. NAME is front, layer0, layer1 ..., head, body (every layer and the head) or whole; FRAMES is the window in 10 ms steps
(500 = 5 s of sound). Several FRAMES make one file that is right for speech of any length up to the longest: the
steps and weights do not depend on the length, only the 8-bit ranges do, and those are measured at every length
given, on sound that really is that long. Sizes, layer names, boundaries and number ranges are all read from the model and the
clips; nothing about one particular model is typed in here.

Steps: 1 fix the window length   2 rewrite steps femtoml cannot build, same maths
       3 cut out the part        4 spell out every setting and size
       5 round convolutions to 8 bits with onnxruntime's own quantiser   6 check, then write
A step that does not recognise something stops with a message; it never guesses.
"""
import argparse
import collections
import hashlib
import json
import re
import sys
import tempfile
from pathlib import Path

import numpy as np
import onnx
import onnxruntime as ort
from onnx import helper, numpy_helper, shape_inference
from onnxruntime.quantization import CalibrationDataReader, CalibrationMethod, QuantFormat, QuantType, create_calibrator, quantize_static
from onnxruntime.quantization.calibrate import TensorData, TensorsData
from onnxruntime.quantization.calibrate import save_tensors_data
from onnxsim import simplify

import ear_sound

OPSET, IR_VERSION = 17, 8          # what femtoml.com accepts
SAMPLE_RATE = ear_sound.SPEC["sample_rate"]
SAME_MATHS = 1e-3                  # largest relative difference allowed after a rewrite (float rounding only)
SHAPE_ONLY = {"Transpose", "Unsqueeze", "Squeeze", "Reshape"}


class Unsupported(Exception):
    """The model holds something this tool does not know how to convert."""


def need(ok, message):
    if not ok:
        raise Unsupported(message)


def attributes(node):
    return {a.name: helper.get_attribute_value(a) for a in node.attribute}


class Graph:
    """An ONNX model opened for editing: nodes in order, constants as arrays, sizes of every tensor."""

    def __init__(self, model):
        model = shape_inference.infer_shapes(model, data_prop=True)
        g = model.graph
        self.inputs, self.outputs = list(g.input), list(g.output)
        self.constants = {t.name: numpy_helper.to_array(t) for t in g.initializer}
        self.nodes = []
        for n in g.node:
            if n.op_type == "Constant":
                self.constants[n.output[0]] = numpy_helper.to_array(n.attribute[0].t)
            else:
                self.nodes.append(n)
        self.shapes = {k: list(v.shape) for k, v in self.constants.items()}
        for v in [*g.value_info, *g.input, *g.output]:
            self.shapes[v.name] = [d.dim_value for d in v.type.tensor_type.shape.dim]
        self.count = 0
        self.index()

    def index(self):
        self.maker = {o: n for n in self.nodes for o in n.output}
        self.users = collections.defaultdict(list)
        for n in self.nodes:
            for i in dict.fromkeys(n.input):
                self.users[i].append(n)

    def constant(self, value, near):
        self.count += 1
        name = f"{near}/chip_c{self.count}"
        self.constants[name] = np.asarray(value)
        return name

    def step(self, into, op, inputs, near, output=None, **attrs):
        """Add a node to the list `into`. New names start with `near`, so they stay with their layer."""
        self.count += 1
        output = output or f"{near}/chip_t{self.count}"
        into.append(helper.make_node(op, inputs, [output], name=f"{near}/chip_{op}{self.count}", **attrs))
        return output

    def only_user(self, tensor):
        used = self.users[tensor]
        return used[0] if len(used) == 1 and tensor not in {o.name for o in self.outputs} else None

    def rename_input(self, old, new):
        for n in self.nodes:
            for j, i in enumerate(n.input):
                if i == old:
                    n.input[j] = new

    def model(self):
        used = {i for n in self.nodes for i in n.input}
        tensors = [numpy_helper.from_array(np.ascontiguousarray(v) if v.ndim else v, k) for k, v in self.constants.items() if k in used]
        graph = helper.make_graph(self.nodes, "ear", self.inputs, self.outputs, tensors)
        m = helper.make_model(graph, opset_imports=[helper.make_opsetid("", OPSET)], ir_version=IR_VERSION)
        onnx.checker.check_model(m)
        return m


def run(model, feed):
    return ort.InferenceSession(model.SerializeToString(), providers=["CPUExecutionProvider"]).run(None, feed)


# ---- 1. a fixed window ---------------------------------------------------------------------------------------------

def model_inputs(model):
    """(features input, number of mel bands, length input), told apart by type and size."""
    const = {t.name for t in model.graph.initializer}
    found = {}
    for v in model.graph.input:
        if v.name in const:
            continue
        t = v.type.tensor_type
        found["length" if t.elem_type == onnx.TensorProto.INT64 else "features"] = v
    need(set(found) == {"features", "length"}, "expected one features input and one length input")
    bands = found["features"].type.tensor_type.shape.dim[1].dim_value
    bands = bands or int({p.key: p.value for p in model.metadata_props}.get("feat_dim", 0)) or 80
    return found["features"].name, bands, found["length"].name


def fix_window(model, frames):
    features, bands, length = model_inputs(model)
    m, ok = simplify(model, overwrite_input_shapes={features: [1, bands, frames], length: [1]})
    need(ok, "the simplified model does not match the original")
    m.graph.input.remove(next(v for v in m.graph.input if v.name == length))
    m.graph.initializer.append(numpy_helper.from_array(np.array([frames], np.int64), length))
    m, ok = simplify(m)
    need(ok, "the fixed-window model does not match the original")
    return m


# ---- 2. rewrites: same maths, in steps femtoml builds ---------------------------------------------------------------

def join_layer_norms(g):
    """The nine small steps of a layer norm -> one LayerNormalization."""
    drop, swap = set(), {}
    for div in [n for n in g.nodes if n.op_type == "Div"]:
        root = g.maker.get(div.input[1])
        if root is None or root.op_type != "Sqrt":
            continue
        sub, plus = g.maker[div.input[0]], g.maker[root.input[0]]
        mean_sq = g.maker[plus.input[0]]
        power, mean = g.maker[mean_sq.input[0]], g.maker[sub.input[1]]
        mul = g.only_user(div.output[0])
        add = g.only_user(mul.output[0]) if mul is not None else None
        kinds = [n.op_type if n is not None else None for n in (sub, plus, mean_sq, power, mean, mul, add)]
        need(kinds == ["Sub", "Add", "ReduceMean", "Pow", "ReduceMean", "Mul", "Add"], f"unknown layer norm at {div.name}: {kinds}")
        weight = lambda n: next(i for i in n.input if i in g.constants)
        swap[id(add)] = helper.make_node("LayerNormalization", [sub.input[0], weight(mul), weight(add)], list(add.output),
                                         name=add.name, axis=-1, epsilon=float(g.constants[plus.input[1]]))
        drop |= {id(n) for n in (div, root, sub, plus, mean_sq, power, mean, mul)}
    g.nodes = [swap.get(id(n), n) for n in g.nodes if id(n) not in drop]
    g.index()
    return len(swap)


def drop_idle_steps(g):
    """Masks that never hide anything in a full window, and the last LogSoftmax (the biggest score stays the biggest)."""
    kept, dropped = [], 0
    ends = {o.name for o in g.outputs}
    for n in g.nodes:
        same = None
        if n.op_type == "Where" and n.input[0] in g.constants and not g.constants[n.input[0]].any():
            same = n.input[2]
        elif n.op_type == "LogSoftmax" and n.output[0] in ends:
            same = n.input[0]
        if same is None:
            kept.append(n)
            continue
        dropped += 1
        if n.output[0] in ends:
            g.maker[same].output[list(g.maker[same].output).index(same)] = n.output[0]
        else:
            g.rename_input(n.output[0], same)
    g.nodes = kept
    g.index()
    return dropped


def gemm_to_conv(g, n, into):
    a, near = attributes(n), n.output[0]
    need(a.get("alpha", 1) == 1 and a.get("beta", 1) == 1 and not a.get("transA") and n.input[1] in g.constants, f"unknown Gemm {n.name}")
    w = g.constants[n.input[1]]
    w = w if a.get("transB") else w.T
    zero = g.constant(np.array([0], np.int64), near)
    x = g.step(into, "Transpose", [g.step(into, "Unsqueeze", [n.input[0], zero], near)], near, perm=[0, 2, 1])
    y = g.step(into, "Conv", [x, g.constant(w[:, :, None], near), *n.input[2:]], near, kernel_shape=[1])
    g.step(into, "Squeeze", [g.step(into, "Transpose", [y], near, perm=[0, 2, 1]), zero], near, output=n.output[0])


def matmul_to_conv(g, n, into):
    """x @ W with W fixed -> a 1-wide convolution. A bias added next joins it."""
    near, w = n.output[0], g.constants[n.input[1]]
    rank = len(g.shapes[n.input[0]])
    need(rank == 3, f"unknown MatMul {n.name}")
    add, bias = g.only_user(near), None
    if add is not None and add.op_type == "Add":
        bias = next((i for i in add.input if i in g.constants and g.constants[i].shape == (w.shape[1],)), None)
    out = add.output[0] if bias else near
    x = g.step(into, "Transpose", [n.input[0]], near, perm=[0, 2, 1])
    y = g.step(into, "Conv", [x, g.constant(w.T[:, :, None], near), *([bias] if bias else [])], near, kernel_shape=[1])
    g.step(into, "Transpose", [y], near, output=out, perm=[0, 2, 1])
    return add if bias else None


def conv2d_to_conv1d(g, n, into):
    """A 2-D convolution over [1, channels, time, bands] -> one 1-D convolution over time, the output bands as a batch."""
    a, near, w = attributes(n), n.output[0], g.constants[n.input[1]]
    size = g.shapes[n.input[0]]
    need(size[0] == 1 and a.get("group", 1) == 1 and set(a.get("dilations", [1])) == {1} and a.get("auto_pad", b"NOTSET") == b"NOTSET", f"unknown 2-D Conv {n.name}")
    strides, pads = a.get("strides", [1, 1]), a.get("pads", [0] * 4)
    kernel, bands = w.shape[3], (size[3] + pads[1] + pads[3] - w.shape[3]) // strides[1] + 1
    ints = lambda *v: g.constant(np.array(v, np.int64), near)
    x = g.step(into, "Pad", [n.input[0], ints(0, 0, 0, pads[1], 0, 0, 0, pads[3]), g.constant(np.float32(0), near)], near)
    looks = [g.step(into, "Slice", [x, ints(j), ints(j + (bands - 1) * strides[1] + 1), ints(3), ints(strides[1])], near) for j in range(kernel)]
    x = g.step(into, "Squeeze", [g.step(into, "Concat", looks, near, axis=1), ints(0)], near)
    x = g.step(into, "Transpose", [x], near, perm=[2, 0, 1])
    flat = np.concatenate([w[:, :, :, j] for j in range(kernel)], 1)
    y = g.step(into, "Conv", [x, g.constant(flat, near), *n.input[2:]], near, kernel_shape=[w.shape[2]], strides=[strides[0]], pads=[pads[0], pads[2]])
    g.step(into, "Unsqueeze", [g.step(into, "Transpose", [y], near, perm=[1, 2, 0]), ints(0)], near, output=n.output[0])


def linear_steps_to_conv1d(g):
    into, joined, done = [], set(), collections.Counter()
    for n in g.nodes:
        if id(n) in joined:
            continue
        if n.op_type == "Gemm":
            gemm_to_conv(g, n, into)
        elif n.op_type == "MatMul" and n.input[1] in g.constants and g.constants[n.input[1]].ndim == 2:
            joined.add(id(matmul_to_conv(g, n, into)))
        elif n.op_type == "Conv" and g.constants[n.input[1]].ndim == 4:
            conv2d_to_conv1d(g, n, into)
        else:
            into.append(n)
            continue
        done[n.op_type] += 1
    g.nodes = into
    return dict(done)


def relu_beside_conv(g):
    """Conv -> reshuffles -> Relu becomes Conv -> Relu -> reshuffles (a Relu treats every number alone, so the order
    does not matter). Side by side, the quantiser gives the 8 bits only to numbers that survive the Relu."""
    moved = 0
    for relu in [n for n in g.nodes if n.op_type == "Relu"]:
        chain, x = [], relu.input[0]
        while x in g.maker and g.maker[x].op_type in SHAPE_ONLY and g.only_user(x) is not None:
            chain.append(g.maker[x])
            x = g.maker[x].input[0]
        conv = g.maker.get(x)
        if not chain or conv is None or conv.op_type != "Conv" or g.only_user(x) is None:
            continue
        g.nodes.remove(relu)
        chain[0].output[0] = relu.output[0]
        relu.input[0], relu.output[0] = x, f"{x}/chip_relu"
        chain[-1].input[0] = relu.output[0]
        g.nodes.insert(next(k for k, n in enumerate(g.nodes) if n is conv) + 1, relu)
        g.index()
        moved += 1
    return moved


def swish_beside_conv(g):
    """x * sigmoid(x) between reshuffles that undo each other: drop the reshuffles."""
    done = 0
    for mul in [n for n in g.nodes if n.op_type == "Mul"]:
        gate = next((g.maker[i] for i in mul.input if i in g.maker and g.maker[i].op_type == "Sigmoid"), None)
        if gate is None or gate.input[0] not in mul.input:
            continue
        first, x = [], gate.input[0]
        old = x
        while x in g.maker and g.maker[x].op_type in SHAPE_ONLY:
            first.append(g.maker[x])
            x = g.maker[x].input[0]
        last, y = [], mul.output[0]
        while g.only_user(y) is not None and g.only_user(y).op_type in SHAPE_ONLY and len(last) < len(first):
            last.append(g.only_user(y))
            y = last[-1].output[0]
        undone = len(first) == len(last) > 0 and all(undoes(g, a, b) for a, b in zip(first, last))
        if not undone or len(g.users[old]) != 2 or any(g.only_user(n.output[0]) is None for n in first[1:]):
            continue
        for n in (gate, mul):
            for j, i in enumerate(n.input):
                if i == old:
                    n.input[j] = x
        g.rename_input(y, mul.output[0])
        gone = {id(n) for n in first + last}
        g.nodes = [n for n in g.nodes if id(n) not in gone]
        g.index()
        done += 1
    return done


def tables_to_conv(g):
    """Attention scores against a fixed table (each head has its own): x [1, heads, time, k] @ table [1, heads, k, n]
    -> one 1-wide convolution per head. Same maths, but now the tables are weights: they are stored in int8 like the
    rest and run on the P4's vector kernel. (femtoml drops a fixed table that is not a weight: tracker #32.)"""
    into, done = [], 0
    for n in g.nodes:
        table = g.constants.get(n.input[1]) if n.op_type == "MatMul" else None
        if table is None or table.ndim != 4:
            into.append(n)
            continue
        near, (one, heads, time, k), columns = n.output[0], g.shapes[n.input[0]], table.shape[3]
        need(one == 1 and table.shape[:3] == (1, heads, k), f"unknown table at {n.name}")
        ints = lambda *v: g.constant(np.array(v, np.int64), near)
        x = g.step(into, "Transpose", [n.input[0]], near, perm=[0, 1, 3, 2])
        x = g.step(into, "Reshape", [x, ints(1, heads * k, time)], near)
        parts = [f"{near}/chip_head{h}" for h in range(heads)]
        into.append(helper.make_node("Split", [x, ints(*[k] * heads)], parts, name=f"{near}/chip_Split", axis=1))
        scores = [g.step(into, "Conv", [p, g.constant(table[0, h].T[:, :, None], near)], near, kernel_shape=[1]) for h, p in enumerate(parts)]
        y = g.step(into, "Reshape", [g.step(into, "Concat", scores, near, axis=1), ints(1, heads, columns, time)], near)
        g.step(into, "Transpose", [y], near, output=near, perm=[0, 1, 3, 2])
        done += 1
    g.nodes = into
    g.index()
    return done


def undoes(g, a, b):
    if {a.op_type, b.op_type} == {"Squeeze", "Unsqueeze"}:
        return np.array_equal(g.constants.get(a.input[1]), g.constants.get(b.input[1]))
    if a.op_type == b.op_type == "Transpose":
        p, q = attributes(a)["perm"], attributes(b)["perm"]
        return [p[i] for i in q] == list(range(len(p)))
    return False


def rewrite(model):
    g, done = Graph(model), {}
    done["layer norms joined"] = join_layer_norms(g)
    done["idle steps dropped"] = drop_idle_steps(g)
    done["linear steps now Conv1D"] = linear_steps_to_conv1d(g)
    m, ok = simplify(g.model())
    need(ok, "the simplified rewrite does not match")
    g = Graph(m)
    done["relu moved beside its conv"] = relu_beside_conv(g)
    done["swish moved beside its conv"] = swish_beside_conv(g)
    done["fixed tables now Conv1D"] = tables_to_conv(g)
    return g.model(), done


# ---- 3. cut out one part --------------------------------------------------------------------------------------------

def layer_of(tensor):
    hit = re.match(r"/?layers\.(\d+)/", tensor)
    return int(hit.group(1)) if hit else None


def bottlenecks(g):
    """Tensors everything passes through, in order: at that point nothing else is waiting to be used. Read from the
    wiring, because simplifying the model renames many steps in between."""
    last = {i: k for k, n in enumerate(g.nodes) for i in n.input if i not in g.constants}
    live, found = {v.name for v in g.inputs}, []
    for k, n in enumerate(g.nodes):
        live = {t for t in live | set(n.output) if last.get(t, -1) > k or t in {o.name for o in g.outputs}}
        if len(live) == 1 and live <= set(n.output):
            found.append((k, next(iter(live))))
    return found


def boundaries(model):
    """[the tensor entering layer 0, ... layer 1, ..., leaving the last layer]"""
    g = Graph(model)
    points = bottlenecks(g)
    first = next((k for k, n in enumerate(g.nodes) if layer_of(n.output[0]) == 0), None)
    need(first is not None, "no layers found in the model")
    before = [t for k, t in points if k < first]
    ends = {layer_of(t): t for _, t in points if layer_of(t) is not None}      # the last one of each layer
    count = 1 + max(layer_of(o) for n in g.nodes for o in n.output if layer_of(o) is not None)
    need(before and sorted(ends) == list(range(count)), f"could not find where each of the {count} layers ends")
    return [before[-1], *(ends[k] for k in range(count))]


def part_ends(model, part):
    cuts = boundaries(model)
    if part == "front":
        return model.graph.input[0].name, cuts[0]
    if part == "whole":
        return model.graph.input[0].name, model.graph.output[0].name
    if part == "body":
        return cuts[0], model.graph.output[0].name
    if part == "head":
        return cuts[-1], model.graph.output[0].name
    hit = re.fullmatch(r"layer(\d+)", part)
    need(hit and int(hit.group(1)) < len(cuts) - 1, f"no part '{part}': use front, layer0 to layer{len(cuts) - 2}, head, body or whole")
    return cuts[int(hit.group(1))], cuts[int(hit.group(1)) + 1]


def cut(model, start, end):
    model = shape_inference.infer_shapes(model, data_prop=True)
    return onnx.utils.Extractor(model).extract_model([start], [end])


# ---- 4. nothing left unsaid -----------------------------------------------------------------------------------------

def spell_out(model):
    """Write every optional setting down: femtoml reads what is written and does not assume the usual default."""
    g = Graph(model)
    for n in g.nodes:
        a, near = attributes(n), n.output[0]
        if n.op_type == "Split" and len(n.input) < 2:
            n.input.append(g.constant(np.array([g.shapes[o][a.get("axis", 0)] for o in n.output], np.int64), near))
        elif n.op_type == "Pad":
            value = g.constants[n.input[2]] if len(n.input) > 2 and n.input[2] else np.float32(0)
            n.input[:] = [n.input[0], n.input[1], g.constant(np.asarray(value, np.float32).reshape(()), near)]
        elif n.op_type == "Reshape":
            n.input[1] = g.constant(np.array(g.shapes[near], np.int64), near)
            del n.attribute[:]
        elif n.op_type == "Slice":
            size = [g.shapes[n.input[0]][int(x)] for x in g.constants[n.input[3]]]
            n.input[2] = g.constant(np.minimum(g.constants[n.input[2]], size).astype(np.int64), near)
        elif n.op_type == "Conv":
            rank = len(g.shapes[n.input[1]]) - 2
            full = {"dilations": [1] * rank, "group": 1, "strides": [1] * rank, "pads": [0] * 2 * rank, **a}
            del n.attribute[:]
            n.attribute.extend(helper.make_attribute(k, v) for k, v in full.items())
    return g.model()


def label_sizes(model):
    """Every tensor's size written in the file (femtoml stops with IndexError without them)."""
    m = shape_inference.infer_shapes(model, strict_mode=True, data_prop=True)
    g = m.graph
    known = {v.name for v in [*g.value_info, *g.input, *g.output]
             if v.type.tensor_type.HasField("shape") and all(d.HasField("dim_value") for d in v.type.tensor_type.shape.dim)}
    missing = [o for n in g.node for o in n.output if o not in known]
    need(not missing, f"no size known for {missing[:5]}")
    onnx.checker.check_model(m, full_check=True)
    return m


# ---- 5. 8 bits ------------------------------------------------------------------------------------------------------

class Windows(CalibrationDataReader):
    def __init__(self, name, windows):
        self.feed = iter([{name: w} for w in windows])

    def get_next(self):
        return next(self.feed, None)


QUANTISED = ["Conv", "Relu"]


def measure(model, windows, work):
    """The lowest and highest value of every tensor over `windows`."""
    src = Path(work) / "measure.onnx"
    onnx.save(model, src)
    calibrator = create_calibrator(src, QUANTISED, augmented_model_path=str(Path(work) / "measuring.onnx"),
                                   calibrate_method=CalibrationMethod.MinMax, extra_options={"symmetric": False})
    calibrator.collect_data(Windows(model.graph.input[0].name, windows))
    return calibrator.compute_data()


def widest(ranges):
    """One set of ranges that covers them all."""
    names = [set(r.keys()) for r in ranges]
    need(all(n == names[0] for n in names), "the model's steps differ between lengths")
    low = lambda t: min(np.min(r[t].range_value[0]) for r in ranges)
    high = lambda t: max(np.max(r[t].range_value[1]) for r in ranges)
    return TensorsData(CalibrationMethod.MinMax, {t: TensorData(lowest=np.float32(low(t)), highest=np.float32(high(t))) for t in names[0]})


def quantise(model, ranges, work):
    """int8 convolutions with one weight scale per output channel and the given ranges. Depthwise ones stay float:
    femtoml has no 8-bit version for the P4 (tracker #31)."""
    depthwise = [n.name for n in model.graph.node if n.op_type == "Conv" and attributes(n)["group"] > 1]
    src, dst, cache = (Path(work) / f for f in ("float.onnx", "int8.onnx", "ranges.json"))
    onnx.save(model, src)
    save_tensors_data(ranges, cache)
    quantize_static(str(src), str(dst), None, quant_format=QuantFormat.QOperator, calibration_cache_path=cache,
                    op_types_to_quantize=QUANTISED, nodes_to_exclude=depthwise, per_channel=True,
                    activation_type=QuantType.QInt8, weight_type=QuantType.QInt8, calibrate_method=CalibrationMethod.MinMax,
                    extra_options={"WeightSymmetric": True, "ActivationSymmetric": False})
    m = onnx.load(dst)
    m.ir_version = IR_VERSION
    kinds = collections.Counter(n.op_type for n in m.graph.node)
    need(kinds["Conv"] == len(depthwise), f"{kinds['Conv'] - len(depthwise)} convolutions were left in float")
    del m.opset_import[:]
    m.opset_import.append(helper.make_opsetid("", OPSET))
    return m


# ---- sound ----------------------------------------------------------------------------------------------------------

def features(audio, bands):
    """What the model hears, as it was taught to (ear_sound.py)."""
    need(ear_sound.SPEC["bands"] == bands, f"the model reads {bands} bands, ear_sound.py makes {ear_sound.SPEC['bands']}")
    return ear_sound.features(audio)


def sound_windows(folder, bands, frames, most, whole=False):
    """`most` pieces of sound of `frames` frames, spread evenly over the folder; clips too short are followed by the
    next ones, so no silence or repeat is made up. whole: the piece is all the ear hears, so it is scaled on its own
    (a body). Otherwise it is a window on a longer clip, scaled with that clip (a front)."""
    import soundfile
    clips = sorted(Path(folder).rglob("*.wav"), key=lambda p: str(p).lower())
    need(len(clips) >= 8, f"{folder} holds {len(clips)} .wav clips, need at least 8")
    windows, samples = [], frames * SAMPLE_RATE // 100
    for i in range(min(most, len(clips))):
        k, audio = i * len(clips) // min(most, len(clips)), []
        while sum(map(len, audio)) < samples + SAMPLE_RATE // 100:
            piece, rate = soundfile.read(clips[k % len(clips)], dtype="float32")
            need(rate == SAMPLE_RATE and piece.ndim == 1 and len(piece), f"{clips[k % len(clips)].name} is not {SAMPLE_RATE} Hz mono sound")
            audio.append(piece)
            k += 1
        audio = np.concatenate(audio)
        x = features(audio[:samples] if whole else audio, bands)
        start = (x.shape[2] - frames) // 2
        windows.append(np.ascontiguousarray(x[:, :, start:start + frames]))
    return windows


def snr(want, got):
    return 10 * np.log10(float((want ** 2).sum()) / max(float(((want - got) ** 2).sum()), 1e-30))


# ---- the whole job --------------------------------------------------------------------------------------------------

def float_part(source, part, frames, sound, say):
    """(the part in float at one length, its inputs for `sound`, how far the rewrites moved the model's answer)"""
    ready, done = rewrite(fix_window(source, frames))
    say(f"{part} at {frames} frames: {done}")
    name, length = ready.graph.input[0].name, model_inputs(source)[2]
    a = run(source, {name: sound[0], length: np.array([frames], np.int64)})[0]
    b = run(ready, {name: sound[0]})[0]
    b = b - np.log(np.exp(b - b.max(-1, keepdims=True)).sum(-1, keepdims=True)) - b.max(-1, keepdims=True)
    drift = float(np.abs(np.exp(a) - np.exp(b)).max())
    need(drift < SAME_MATHS, f"the rewrite changed the answer (probability moved by {drift:.2g})")

    start, end = part_ends(ready, part)
    if start != name:
        tap = onnx.ModelProto()
        tap.CopyFrom(ready)
        del tap.graph.output[:]
        tap.graph.output.append(helper.make_tensor_value_info(start, onnx.TensorProto.FLOAT, None))
        session = ort.InferenceSession(tap.SerializeToString(), providers=["CPUExecutionProvider"])
        sound = [session.run(None, {name: w})[0] for w in sound]
    return spell_out(cut(ready, start, end)), sound, drift


def make_part(source, part, sounds, work, say=print):
    """({frames: the chip file as a model}, report) for one part. sounds: {frames: features [1, bands, frames]}; one
    in five is held back to test on and never sets the ranges. Every length gets the same weights and ranges."""
    pieces = {frames: float_part(source, part, frames, sound, say) for frames, sound in sorted(sounds.items())}
    ranges = widest([measure(piece, [w for k, w in enumerate(sound) if k % 5], work) for piece, sound, _ in pieces.values()])
    chips, quality = {}, {}
    for frames, (piece, sound, _) in pieces.items():
        chip = chips[frames] = label_sizes(quantise(piece, ranges, work))
        start = piece.graph.input[0].name
        full, small = (ort.InferenceSession(m.SerializeToString(), providers=["CPUExecutionProvider"]) for m in (piece, chip))
        scores = [snr(full.run(None, {start: w})[0], small.run(None, {start: w})[0]) for w in sound[::5]]
        quality[frames] = [round(float(np.mean(scores)), 1), round(float(min(scores)), 1)]
    kinds = collections.Counter(n.op_type for n in chips[max(chips)].graph.node)
    return chips, {"part": part, "frames": sorted(chips), "probability drift after rewrite": max(p[2] for p in pieces.values()),
                   "8-bit vs float, dB (mean, worst) at each length": quality,
                   "clips to set ranges": sum(len([k for k in range(len(s)) if k % 5]) for _, s, _ in pieces.values()),
                   "int8 convs": kinds["QLinearConv"], "float depthwise convs": kinds["Conv"], "steps": dict(kinds)}


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--model", required=True, type=Path)
    p.add_argument("--clips", required=True, type=Path, help="folder of 16 kHz mono .wav clips; must not be exam clips")
    p.add_argument("--out", required=True, type=Path)
    p.add_argument("--most-clips", type=int, default=120)
    p.add_argument("parts", nargs="+", metavar="NAME:FRAMES[,FRAMES...]")
    a = p.parse_args(argv)
    wanted = []
    for spec in a.parts:
        hit = re.fullmatch(r"(\w+):([1-9]\d*(?:,[1-9]\d*)*)", spec)
        if not hit:
            p.error(f"'{spec}' should look like layer0:500 or body:100,300,1000")
        wanted.append((hit.group(1), sorted({int(f) for f in hit.group(2).split(",")})))
    source = onnx.load(a.model)
    bands = model_inputs(source)[1]
    a.out.mkdir(parents=True, exist_ok=True)
    report = []
    try:
        for part, lengths in wanted:
            each = max(8, a.most_clips // len(lengths))
            sounds = {f: sound_windows(a.clips, bands, f, each, whole=len(lengths) > 1) for f in lengths}
            with tempfile.TemporaryDirectory() as work:
                chips, facts = make_part(source, part, sounds, work)
            path = a.out / f"ear_{part}_{lengths[-1]}.int8.onnx"
            onnx.save(chips[lengths[-1]], path)
            facts.update(file=path.name, bytes=path.stat().st_size, md5=hashlib.md5(path.read_bytes()).hexdigest())
            report.append(facts)
            print(json.dumps(facts, indent=1), flush=True)
    except Unsupported as e:
        sys.exit(f"STOPPED: {e}")
    (a.out / "report.json").write_text(json.dumps(report, indent=1))


if __name__ == "__main__":
    main()
