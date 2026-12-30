"""Changes the wording of anything the toy says, in its brain pack.

    python tools/change_words.py 'old words' 'new words' [knowledge/jenny.brain]

Looks through every reply, fact, riddle, riddle answer and animal sound, changes the old words wherever they are said,
and shows each sentence before and after. What the brain listens for, and its trained weights, stay exactly as they are.
"""
import struct
import sys
import zlib
from pathlib import Path

# The pack's parts, in the order of main/brain.c
PARTS = "STR INFO SAME RWORD RPROG RULE ROUTE SET LINE QUEST QID QWORD ANIMAL RIDDLE RIGHT OWN OWNER VOCAB MODEL WEIGHT".split()
# Where a part points at text: how many numbers one entry has, which of them are text, and which of those she says aloud
TEXT = {"INFO": (2, (0, 1), ()), "SAME": (2, (0, 1), ()), "RWORD": (1, (0,), ()), "ROUTE": (4, (1, 2), ()), "LINE": (1, (0,), (0,)),
        "QUEST": (3, (2,), (2,)), "QWORD": (3, (0,), ()), "ANIMAL": (2, (0, 1), (1,)), "RIDDLE": (3, (0,), (0,)),
        "RIGHT": (2, (0, 1), (1,)), "OWN": (1, (0,), ()), "VOCAB": (1, (0,), ())}
LONGEST = 824  # letters in one reply: BRAIN_REPLY in main/brain.h less the room for what is filled in


def read(data):
    magic, size, crc, count = struct.unpack_from("<4s3I", data)
    if magic != b"BRN1" or size != len(data) or count != len(PARTS) or zlib.crc32(data[12:]) != crc:
        raise SystemExit("this is not a whole brain pack")
    where = [struct.unpack_from("<II", data, 16 + 8 * i) for i in range(count)]
    return {name: data[at:at + length] for name, (at, length) in zip(PARTS, where)}


def write(parts):
    body, table, head = b"", b"", 16 + 8 * len(PARTS)
    for name in PARTS:
        table += struct.pack("<II", head + len(body), len(parts[name]))
        body += parts[name] + b"\0" * (-len(parts[name]) % 4)
    rest = struct.pack("<I", len(PARTS)) + table + body
    return b"BRN1" + struct.pack("<II", 12 + len(rest), zlib.crc32(rest)) + rest


def pointers(parts):
    """(part, position, said aloud) of every number that points at text"""
    for name, (width, texts, said) in TEXT.items():
        for entry in range(0, len(parts[name]) // 4, width):
            for field in texts:
                yield name, entry + field, field in said


def change(data, old, new):
    parts = read(data)
    numbers = {name: list(struct.unpack(f"<{len(parts[name]) // 4}I", parts[name])) for name in TEXT}
    texts, at = {}, 0
    for text in parts["STR"][:-1].split(b"\0"):
        texts[at] = text
        at += len(text) + 1
    loud, silent = set(), set()
    for name, i, said in pointers(parts):
        (loud if said else silent).add(numbers[name][i])
    if (loud | silent) - set(texts):
        raise SystemExit("the pack points into the middle of a text: this tool does not know this kind of pack")
    changed = {k: texts[k].replace(old.encode(), new.encode()) for k in sorted(loud) if old.encode() in texts[k]}
    for k, text in changed.items():
        if not text or b"\0" in text or len(text) > LONGEST:
            raise SystemExit(f"too long or empty: {text.decode()}")
    # A text that is also listened for keeps its old wording there: the new one goes at the end
    pool, moved, spoken = bytearray(), {}, {}
    for k, text in texts.items():
        moved[k] = len(pool)
        pool += (changed[k] if k in changed and k not in silent else text) + b"\0"
    for k in changed:
        spoken[k] = moved[k]
        if k in silent:
            spoken[k] = len(pool)
            pool += changed[k] + b"\0"
    for name, i, said in pointers(parts):
        k = numbers[name][i]
        numbers[name][i] = spoken.get(k, moved[k]) if said else moved[k]
    parts.update({name: struct.pack(f"<{len(n)}I", *n) for name, n in numbers.items()}, STR=bytes(pool))
    return write(parts), [(texts[k].decode(), changed[k].decode()) for k in changed]


def main():
    if len(sys.argv) not in (3, 4) or not sys.argv[1]:
        raise SystemExit(__doc__)
    old, new = sys.argv[1:3]
    path = Path(sys.argv[3]) if len(sys.argv) == 4 else Path(__file__).resolve().parents[1] / "knowledge" / "jenny.brain"
    data, changes = change(path.read_bytes(), old, new)
    if not changes:
        raise SystemExit(f"she never says: {old}")
    path.write_bytes(data)
    for before, after in changes:
        print(f"before: {before}\nafter:  {after}")


if __name__ == "__main__":
    main()
