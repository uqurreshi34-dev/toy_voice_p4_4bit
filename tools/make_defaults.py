"""Puts Jenny's own jokes, stories and facts (topics/jenny.txt) into her brain pack.   python tools/make_defaults.py [--check]

Only those lists change: what she understands, what she says to a sad child, and everything that was trained stay as they are.
--check: changes nothing, and stops when the brain pack and the text file do not say the same.
"""
import struct
import sys
from pathlib import Path

import topics
from change_words import TEXT, read, write

BRAIN = topics.ROOT / "knowledge" / "jenny.brain"


def numbers(part):
    return list(struct.unpack(f"<{len(part) // 4}I", part))


def text_at(parts, at):
    return parts["STR"][at:parts["STR"].index(b"\0", at)].decode()


def names(parts):
    """The intents: the first sets of lines belong to them, in this order"""
    route = numbers(parts["ROUTE"])
    return [text_at(parts, route[i + 1]) for i in range(0, len(route), 4)]


def lines(parts, which):
    sets, line = numbers(parts["SET"]), numbers(parts["LINE"])
    return [text_at(parts, at) for at in line[sets[2 * which]:sets[2 * which] + sets[2 * which + 1]]]


def put_together(parts, sets):
    """The pack with these sets of lines. Every text is written down once, and what nobody uses any more is gone."""
    numbered = {name: numbers(parts[name]) for name in TEXT}
    pool, where = bytearray(), {}

    def at(text):
        if text not in where:
            where[text] = len(pool)
            pool.extend(text.encode() + b"\0")
        return where[text]
    for name, (width, texts, _) in TEXT.items():
        if name == "LINE":
            continue
        for entry in range(0, len(numbered[name]), width):
            for field in texts:
                numbered[name][entry + field] = at(text_at(parts, numbered[name][entry + field]))
    table, numbered["LINE"] = [], []
    for said in sets:
        table += [len(numbered["LINE"]), len(said)]
        numbered["LINE"] += [at(text) for text in said]
    parts = dict(parts, STR=bytes(pool), SET=struct.pack(f"<{len(table)}I", *table))
    parts.update({name: struct.pack(f"<{len(n)}I", *n) for name, n in numbered.items()})
    return write(parts)


def main():
    if sys.argv[1:] not in ([], ["--check"]):
        raise SystemExit(__doc__)
    _, mine = topics.everything()[topics.OWN]
    parts = read(BRAIN.read_bytes())
    called = names(parts)
    sets = [lines(parts, which) for which in range(len(parts["SET"]) // 8)]
    for name, texts in mine.items():
        sets[called.index(name)] = texts
    brain = put_together(parts, sets)
    if "--check" in sys.argv:
        if brain != BRAIN.read_bytes():
            raise SystemExit("knowledge/jenny.brain is not up to date: python tools/make_defaults.py")
    else:
        BRAIN.write_bytes(brain)
    print("her own things: " + ", ".join(f"{len(texts)} {name}" for name, texts in mine.items()))


if __name__ == "__main__":
    main()
