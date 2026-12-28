"""Makes main/hearing_models.h/.c: the wake word and "is anyone speaking?" models as C arrays.

Both are microWakeWord models (Kevin Ahrendt, esphome/micro-wake-word-models, Apache 2.0), each a .tflite file with
its settings in a .json file beside it. The wake word's needs one more, "said_ms": from the start of the wake word
until it is noticed (for "Hey Jarvis": 1000, the best of 200 to 1600 on 484 sentences in many voices). A new wake word needs only its own two files:

    python tools/make_hearing_models.py --wake models/hey_jarvis --speech models/vad
"""
import argparse
import hashlib
import json
from pathlib import Path

MAIN = Path(__file__).resolve().parent.parent / "main"


def model(symbol, path):
    data, settings = path.with_suffix(".tflite").read_bytes(), json.loads(path.with_suffix(".json").read_text("utf-8"))
    micro = settings["micro"]
    if settings.get("version") != 2 or settings.get("type") != "micro" or data[4:8] != b"TFL3":
        raise SystemExit(f"{path}: not a version 2 microWakeWord model")
    rows = ",\n    ".join(", ".join(f"0x{b:02x}" for b in data[i:i + 24]) for i in range(0, len(data), 24))
    # A little more arena than the model asks for: this TensorFlow Lite Micro is newer than the one it was measured on.
    arena = (micro["tensor_arena_size"] * 5 // 4 + 15) // 16 * 16
    said = int(settings.get("said_ms", 0))
    text = (f"// {settings['wake_word']} by {settings['author']}, sha256 {hashlib.sha256(data).hexdigest()}\n"
            f"static const uint8_t {symbol}_data[] __attribute__((aligned(16))) = {{\n    {rows}\n}};\n"
            f"const HearingModel {symbol} = {{{json.dumps(settings['wake_word'])}, {symbol}_data, "
            f"{float(micro['probability_cutoff'])}f, {int(micro['sliding_window_size'])}, {arena}, {said}}};\n")
    return text, micro["feature_step_size"]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--wake", type=Path, required=True)
    parser.add_argument("--speech", type=Path, required=True)
    args = parser.parse_args()
    wake, step = model("hearing_wake", args.wake)
    speech, other = model("hearing_speech", args.speech)
    if ", 0};" in wake:
        raise SystemExit(f"{args.wake}.json needs said_ms: how long the wake word takes, up to when it is noticed")
    if step != other:
        raise SystemExit("the two models read sound at different steps")
    (MAIN / "hearing_models.h").write_text(f"""// Made by tools/make_hearing_models.py. Do not edit.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {{
#endif
#define HEARING_SLICE_MS {step}
typedef struct {{
    const char *name;
    const uint8_t *data;
    float cutoff;  // sure when the average of the last `window` answers is over this
    int window, arena;
    int said_ms;   // from the start of the wake word until it is noticed; 0 for the speech model
}} HearingModel;
extern const HearingModel hearing_wake, hearing_speech;
#ifdef __cplusplus
}}
#endif
""", encoding="utf-8")
    (MAIN / "hearing_models.c").write_text(
        '// Made by tools/make_hearing_models.py. Do not edit. Models: Apache 2.0, see NOTICE.txt.\n'
        '#include "hearing_models.h"\n\n' + wake + "\n" + speech, encoding="utf-8")


if __name__ == "__main__":
    main()
