"""Write main/ear_vocab.h from the model's tokens.txt.   python tools/make_vocab.py path/to/tokens.txt"""
import sys
from pathlib import Path

tokens = {}
for line in Path(sys.argv[1]).read_text(encoding="utf-8").splitlines():
    if line.strip():
        token, number = line.rsplit(maxsplit=1)
        tokens[int(number)] = token
if sorted(tokens) != list(range(len(tokens))):
    sys.exit("the token numbers have gaps")
blank = next(n for n, t in tokens.items() if t in ("<blk>", "<blank>", "<eps>"))


def literal(text):
    return '"' + "".join(chr(b) if 32 <= b < 127 and chr(b) not in '"\\?' else f"\\{b:03o}" for b in text.encode()) + '"'


rows = "\n".join("    " + literal(tokens[n].replace("\u2581", " ")) + "," for n in range(len(tokens)))
out = Path(__file__).resolve().parents[1] / "main" / "ear_vocab.h"
out.write_text(f"""// Made by tools/make_vocab.py: the text of each token (a leading space starts a new word). Do not edit.
#pragma once
#define EAR_VOCAB_SIZE {len(tokens)}
#define EAR_VOCAB_BLANK {blank}
static const char *const ear_vocab[EAR_VOCAB_SIZE] = {{
{rows}
}};
""", encoding="ascii")
print(len(tokens), "tokens, blank", blank)
