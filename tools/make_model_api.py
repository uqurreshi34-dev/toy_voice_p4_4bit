"""Write the glue for one femtoml.com build of the ear: a name prefix, and an entry table with a stopwatch.

    python tools/make_model_api.py front
    python tools/make_model_api.py body

Both builds name their code the same way (run_model, tu0, ...), so one firmware cannot link both as they
are. main/<part>_names.h is forced into each part's sources and gives its global names a <part>_ prefix.
main/<part>_api.c holds the part's EarModel (ear_model.h). No generated file is edited.
"""
import re
import sys
from pathlib import Path

MAIN = Path(__file__).resolve().parents[1] / "main"

FUNCTION = re.compile(r"^(?!static\b)[A-Za-z_][\w \*]*?\b([A-Za-z_]\w*)\s*\([^;{]*\)\s*\{", re.M)
VARIABLE = re.compile(
    r"^(?!static\b)(?:const\s+)?(?:union\s+\w+|[A-Za-z_]\w*)\s*(?:__attribute__\(\([^)]*\)\)\)\s*)?"
    r"(?:\(\s*\*\s*([A-Za-z_]\w*)\s*\)|\*?\s*([A-Za-z_]\w*))\s*(?:\[[^\n;]*\]\s*)?(?:WEIGHTS_FLASH\s*)?"
    r"(?:__attribute__\(\([^)]*\)\)\)\s*)?[=;]", re.M)
NOT_NAMES = {"if", "for", "while", "return", "switch", "sizeof"}

# Each step's kind, from the comment femtoml.com writes above it and the step's name; first match wins.
KINDS = [
    ("folded steps", r"_fold_"),
    ("int8 conv (P4 vector code)", r"_quant$"),
    ("depthwise conv (float)", r"depthwise"),
    ("matmul, attention (float)", r"MatMul"),
    ("softmax", r"Softmax"),
    ("layer norm", r"LayerNormalization"),
    ("quantise / dequantise", r"QuantizeLinear"),
    ("sigmoid", r"Sigmoid"),
    ("fused add / mul / relu", r"_ew$"),
    ("add / mul", r"_Add|_Mul"),
    ("moving data (pad, slice, transpose...)", r"."),
]


def global_names(*files):
    names = set()
    for file in files:
        text = (MAIN / file).read_text(encoding="utf-8")
        names |= {m.group(1) for m in FUNCTION.finditer(text)}
        names |= {m.group(1) or m.group(2) for m in VARIABLE.finditer(text)}
    return sorted(n for n in names if n and n not in NOT_NAMES)


def main():
    if len(sys.argv) != 2 or not (MAIN / sys.argv[1] / "model.c").is_file():
        sys.exit(__doc__)
    part = sys.argv[1]
    names = global_names(f"{part}/model.c", f"{part}/activations.c", f"{part}_fast.c",
                         *(f"{part}/{w.name}" for w in sorted((MAIN / part).glob("weights_*.c"))))
    (MAIN / f"{part}_names.h").write_text(
        f"// Made by tools/make_model_api.py. Forced into the {part}'s sources: its names get a prefix.\n#pragma once\n"
        + "".join(f"#define {n} {part}_{n}\n" for n in names), encoding="ascii")

    header = (MAIN / part / "activations.h").read_text(encoding="utf-8")
    ports = re.findall(r"^extern float \(\*(\w+)_p\)((?:\[\d+\])+);", header, re.M)
    if len(ports) != 2:
        sys.exit(f"expected one input and one output, found {[p for p, _ in ports]}")
    (input_name, _), (output_name, _) = ports

    source = (MAIN / f"{part}_fast.c").read_text(encoding="utf-8")
    start = source.index("void run_model(void){")
    body = source[source.index("{", start) + 1:source.index("\n}", start)]
    steps = [line.strip() for line in body.splitlines() if line.strip().startswith(("op_", "memcpy("))]
    folds = "".join(f"{m};\n" for m in re.findall(r"^(void op_fold_\w+\([^)]*\)) \{", source, re.M))
    step_names = [s.split("(", 1)[0] for s in steps]
    kinds = [next(i for i, (_, pattern) in enumerate(KINDS) if re.search(pattern, n)) for n in step_names]
    timed = "\n".join(f"    t = esp_cpu_get_cycle_count(); {s} cycles[{i}] = esp_cpu_get_cycle_count() - t;"
                      for i, s in enumerate(steps))
    (MAIN / f"{part}_api.c").write_text(f"""// Made by tools/make_model_api.py from {part}_fast.c. Do not edit.
#include "model.h"
#include "ear_model.h"
#include "esp_cpu.h"

void run_model(void);
{folds}
static float *input(void) {{ return (float *){input_name}; }}
static const float *output(void) {{ return (const float *){output_name}; }}

static void run_profiled(uint32_t *cycles)
{{
    uint32_t t;
{timed}
}}

static const char *const step_names[] = {{{", ".join(f'"{n}"' for n in step_names)}}};
static const unsigned char step_kinds[] = {{{", ".join(map(str, kinds))}}};
static const char *const kind_names[] = {{{", ".join(f'"{k}"' for k, _ in KINDS)}}};

const EarModel ear_{part} = {{
    .name = "{part}", .init = activations_init, .run = run_model, .run_profiled = run_profiled,
    .input = input, .output = output, .input_size = sizeof({input_name}) / sizeof(float),
    .output_size = sizeof({output_name}) / sizeof(float), .steps = {len(steps)}, .kinds = {len(KINDS)},
    .step_names = step_names, .step_kinds = step_kinds, .kind_names = kind_names,
}};
""", encoding="ascii")
    print(f"{part}: {len(names)} names, {len(steps)} steps, input {input_name}, output {output_name}")


if __name__ == "__main__":
    main()
