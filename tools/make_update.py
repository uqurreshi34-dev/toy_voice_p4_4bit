"""Makes a signed update with new words for the toy, which the app sends to her.

    python tools/make_update.py --add joke 'Why ...? Because ...!' [--add story '...'] [--key folder]

Adds each text to what she can say when a child asks for that, on top of the last update, and writes updates/jenny_N.update.
New texts are told first. Names of the lists: python tools/make_update.py --lists
What was trained stays as it is: an update holds only words. Its bytes are described in main/words.h.
"""
import argparse
import hashlib
import re
import struct
import sys
import zlib
from pathlib import Path

from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.asymmetric.utils import decode_dss_signature
from cryptography.hazmat.primitives.serialization import load_pem_private_key

import make_key
import make_packs
from change_words import LONGEST, PARTS, read, write

ROOT = Path(__file__).resolve().parents[1]
MADE = ROOT / "knowledge" / "jenny.brain"      # what the toy was made with
UPDATES = ROOT / "updates"
MAGIC, HEAD, FIRST = 0x3150554A, 120, 256    # as in main/words.h
LINES_MOST = 32                                # in one list: lines() in main/brain.c
TRAINED = "VOCAB"                              # from this part on the pack is trained, and the toy keeps its own
ALLOWED = re.compile(r"[ -~]+")                # what her voice knows how to say; { } are filled in by the brain
DO_SAY = 0


def numbers(part):
    return list(struct.unpack(f"<{len(part) // 4}I", part))


def text_at(parts, at):
    return parts["STR"][at:parts["STR"].index(b"\0", at)].decode()


def new_text(parts, text):
    at = len(parts["STR"])
    parts["STR"] += text.encode() + b"\0"
    return at


def lists(parts):
    """name -> (its number, how many texts it has): what she says when asked for something"""
    route, sets = numbers(parts["ROUTE"]), numbers(parts["SET"])
    return {text_at(parts, route[i + 1]): (i // 4, sets[i // 4 * 2 + 1])
            for i in range(0, len(route), 4) if route[i] == DO_SAY and sets[i // 4 * 2 + 1]}


def add(parts, name, text):
    """Puts text at the end of a list. Every list after it moves up by one."""
    known = lists(parts)
    if name not in known:
        raise SystemExit(f"there is no list called {name}. There are: {', '.join(known)}")
    if not ALLOWED.fullmatch(text) or "{" in text or "}" in text:
        raise SystemExit(f"use plain letters, digits and punctuation only: {text}")
    if len(text) > LONGEST:
        raise SystemExit(f"too long ({len(text)} letters, at most {LONGEST}): {text[:60]}...")
    which, count = known[name]
    if count == LINES_MOST:
        raise SystemExit(f"{name} is full: it has {count} texts")
    sets, lines = numbers(parts["SET"]), numbers(parts["LINE"])
    if any(text_at(parts, lines[sets[2 * which] + i]) == text for i in range(count)):
        raise SystemExit(f"she knows this one already: {text}")
    at = sets[2 * which] + count
    lines.insert(at, new_text(parts, text))
    for i in range(0, len(sets), 2):
        if i // 2 != which and sets[i] >= at:
            sets[i] += 1
    sets[2 * which + 1] += 1
    parts["SET"], parts["LINE"] = struct.pack(f"<{len(sets)}I", *sets), struct.pack(f"<{len(lines)}I", *lines)


def set_info(parts, key, value):
    info = numbers(parts["INFO"])
    at = next((i for i in range(0, len(info), 2) if text_at(parts, info[i]) == key), None)
    if at is None:
        info += [new_text(parts, key), 0]
        at = len(info) - 2
    info[at + 1] = new_text(parts, value)
    parts["INFO"] = struct.pack(f"<{len(info)}I", *info)


def halves(brain):
    """The words of a brain pack, and what was trained"""
    at, = struct.unpack_from("<I", brain, 16 + 8 * PARTS.index(TRAINED))
    return brain[:at], brain[at:]


def sign(brain, number, key):
    """The update file for a whole brain pack."""
    words, trained = halves(brain)
    packed = make_packs.pack(words)
    head = struct.pack("<6I", MAGIC, number, len(packed), len(words), zlib.crc32(words), zlib.crc32(trained)) + hashlib.sha256(packed).digest()
    r, s = decode_dss_signature(key.sign(head, ec.ECDSA(hashes.SHA256())))
    return head + r.to_bytes(32, "big") + s.to_bytes(32, "big") + packed


def room():
    """The most squeezed words a toy has place for (partitions.csv, main/words.h)"""
    size = re.search(r"^words_a,.*,\s*(0x[0-9A-Fa-f]+)\s*$", (ROOT / "partitions.csv").read_text(), re.M)
    return int(size[1], 16) - FIRST


def last_update():
    """(its number, its brain): 0 and the toy's own when there is none yet"""
    found = {int(m[1]): p for p in UPDATES.glob("jenny_*.brain") if (m := re.fullmatch(r"jenny_(\d+)\.brain", p.name))}
    return (max(found), found[max(found)]) if found else (0, MADE)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--add", nargs=2, action="append", metavar=("LIST", "TEXT"))
    parser.add_argument("--key", type=Path, default=make_key.FOLDER, help="the folder of the secret key")
    parser.add_argument("--lists", action="store_true", help="show the lists and how full they are")
    args = parser.parse_args()
    number, path = last_update()
    parts = read(path.read_bytes())
    if args.lists or not args.add:
        for name, (_, count) in lists(parts).items():
            print(f"{name}: {count} of {LINES_MOST}")
        return
    secret = args.key / make_key.SECRET
    if not secret.exists():
        raise SystemExit(f"there is no key at {secret}. Make one: python tools/make_key.py")
    key = load_pem_private_key(secret.read_bytes(), None)
    if make_key.public_half(key) != make_key.PUBLIC.read_bytes():
        raise SystemExit("this secret key does not belong to the toy (knowledge/update_key.bin)")

    if halves(MADE.read_bytes())[1] != halves(path.read_bytes())[1]:
        raise SystemExit(f"{path.name} belongs to an older brain: move the updates folder away to begin again")
    before = {name: count for name, (_, count) in lists(parts).items()}
    for name, text in args.add:
        add(parts, name, text)
    fresh = [f"{name} {before[name]}" for name, (_, count) in lists(parts).items() if count > before[name]]
    set_info(parts, "fresh", ", ".join(fresh))
    number += 1
    brain = write(parts)
    file = sign(brain, number, key)
    if len(file) - HEAD > room():
        raise SystemExit(f"too much for the toy: {len(file) - HEAD} bytes, and it has room for {room()}")
    UPDATES.mkdir(exist_ok=True)
    (UPDATES / f"jenny_{number}.brain").write_bytes(brain)
    out = UPDATES / f"jenny_{number}.update"
    out.write_bytes(file)
    for name, text in args.add:
        print(f"{name}: {text}")
    print(f"\nupdate {number}: {out} ({len(file) / 1000:.0f} KB of {(room() + HEAD) / 1000:.0f} KB)\nNext: copy this file into the app's folder, as assets/updates/jenny.update. The app sends it to the toy.")


if __name__ == "__main__":
    sys.exit(main())
