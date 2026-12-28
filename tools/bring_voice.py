r"""Brings a voice from her own project (jenny_b_p4) into the toy: main/voice/ and knowledge/voice.bin.

    python tools/bring_voice.py <her own project, e.g. ..\jenny_b_p4>

The files are copied as they are, except for where they keep things: her work space is the toy's shared room
(main/room.h), her tables lie in PSRAM (tools/make_voice_tables.py). None of her sums is touched.
"""
import re
import shutil
import sys
from pathlib import Path

import make_voice_tables

VOICE = Path(__file__).resolve().parents[1] / "main" / "voice"
GRAPHS = {"graph_a": "graph_a_fast.c", "model": "model_fast.c"}
COPIED = ["graph_a_api.c", "graph_b_api.c", "graph_a_names.h", "jenny_graphs.h", "jenny_rng.c", "jenny_rng.h", "jenny_ziggurat.h",
          "jenny_settings.h", "jenny_respell.h", "comb_notch.c", "comb_notch.h", "jenny_text.h", "jenny_phonemize.c",
          "jenny_phonemize.h", "fast_int8.h"]
SCRATCH = ("p4_scr_a", "p4_scr_b", "p4_scr_acc")


def swap(text, old, new, times=1):
    if text.count(old) != times:
        sys.exit(f"expected {times} of: {old[:80]}")
    return text.replace(old, new)


def main(project):
    source = Path(project) / "main"
    for name in COPIED:
        shutil.copy(source / name, VOICE / name)
    for folder, fast in GRAPHS.items():
        (VOICE / folder).mkdir(exist_ok=True)
        for name in ("activations.c", "activations.h", "model.h", "weights.h"):
            shutil.copy(source / folder / name, VOICE / folder / name)
        text = (source / fast).read_text(encoding="utf-8")
        for name in SCRATCH:
            text = swap(text, f"uint8_t {name}[P4_SCRATCH_BYTES] __attribute__((aligned(16)));\n", "")
        shared = "".join(f"#define {name} (*(uint8_t (*)[ROOM_SCRATCH_BYTES])room_scratch({part}))\n" for part, name in enumerate(SCRATCH))
        first = '#include "model.h"\n'
        text = swap(text, first, first + '#include "room.h"  // the scratch space is shared\n' + shared)
        (VOICE / fast).write_text(text, encoding="utf-8")

    # The second core's scratch space too.
    text = (source / "fast_int8.c").read_text(encoding="utf-8")
    for part, name in enumerate(("core1_a", "core1_b", "core1_acc"), start=len(SCRATCH)):
        text = swap(text, f"static uint8_t {name}[SCRATCH_BYTES] __attribute__((aligned(16)));\n", "")
        text = re.sub(rf"sizeof {name}\b", "SCRATCH_BYTES", text)
        text = re.sub(rf"\b{name}\b", f"room_scratch({part})", text)
    text = swap(text, "#define SCRATCH_BYTES 4096", '#include "room.h"\n#define SCRATCH_BYTES ROOM_SCRATCH_BYTES')
    (VOICE / "fast_int8.c").write_text(text, encoding="utf-8")

    # The judge's word list: one text, and where each word starts.
    text = (source / "jenny_text.c").read_text(encoding="utf-8")
    text = swap(text, "    const int i = find_string(het_lexicon_word, HET_N_LEXICON, x);\n    if (i >= 0) return het_lexicon_type[i];\n",
                "    for (int lo = 0, hi = HET_N_LEXICON - 1; lo <= hi;) {\n        const int mid = (lo + hi) / 2;\n"
                "        const int c = strcmp(het_lexicon_text + het_lexicon_at[mid], x);\n        if (c == 0) return het_lexicon_type[mid];\n"
                "        if (c < 0) lo = mid + 1; else hi = mid - 1;\n    }\n")
    (VOICE / "jenny_text.c").write_text(text, encoding="utf-8")
    make_voice_tables.main(project)


if __name__ == "__main__":
    main(*sys.argv[1:])
