"""Makes the packs which the app brings to the toy, from the texts in the topics folder (topics/README.md).

    python tools/make_topic.py                       every pack
    python tools/make_topic.py dinosaurs_1           only this one
    python tools/make_topic.py --app FOLDER          and puts them into the app (the folder of jenny-app), with a list of them

Writes packs/NAME.pack, signed with our key. Stops when a text is in two packs, or is one of her own. The bytes are described in
main/shelf.h and main/topic.h.
"""
import argparse
import hashlib
import re
import shutil
import struct
import zlib
from pathlib import Path

from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.asymmetric.utils import decode_dss_signature
from cryptography.hazmat.primitives.serialization import load_pem_private_key

import make_key
import make_packs
import topics

PACKS = topics.ROOT / "packs"
HEAD = struct.Struct("<I16sHHIII32s")     # Pack in main/shelf.h, without the signature
MAGIC, PACKED_MOST, SIZE_MOST = 0x314B504A, 4096 - 256, 64 * 1024
NAME = re.compile(r"[a-z]{2,15}")
WORDS = re.compile(r"[a-z' ]+(, [a-z' ]+)*")


def text(about, lists):
    """The pack before it is squeezed (main/topic.h)"""
    pieces = [f"@{key} {about[key]}" for key in ("says", "about", "heard") if key in about]
    for name, lines in lists.items():
        pieces += [f"@list {name}", *lines]
    return b"".join(piece.encode() + b"\0" for piece in pieces)


def sign(about, lists, key):
    """The file for one pack"""
    missing = [key for key in topics.KEYS if key not in about and key != "heard"]
    if missing or not NAME.fullmatch(about["topic"]) or not all(WORDS.fullmatch(about[key]) for key in ("says", "about", "heard") if key in about):
        raise SystemExit(f"{about.get('topic')}: small letters only, and it needs {', '.join(missing) or 'a topic of 2 to 15 letters'}")
    if not any(lists.values()):
        raise SystemExit(f"{about['topic']}: there is nothing in it")
    data = text(about, lists)
    packed = make_packs.pack(data)
    if len(packed) > PACKED_MOST or len(data) > SIZE_MOST:
        raise SystemExit(f"{about['topic']} {about['number']} is too big: {len(packed)} bytes squeezed, and a pack has room for {PACKED_MOST}")
    head = HEAD.pack(MAGIC, about["topic"].encode(), int(about["number"]), int(about["revision"]), len(packed), len(data), zlib.crc32(data), hashlib.sha256(packed).digest())
    r, s = decode_dss_signature(key.sign(head, ec.ECDSA(hashes.SHA256())))
    return head + r.to_bytes(32, "big") + s.to_bytes(32, "big") + packed


def our_key(folder):
    secret = folder / make_key.SECRET
    if not secret.exists():
        raise SystemExit(f"there is no key at {secret}. Make one: python tools/make_key.py")
    key = load_pem_private_key(secret.read_bytes(), None)
    if make_key.public_half(key) != make_key.PUBLIC.read_bytes():
        raise SystemExit("this secret key does not belong to the toy (knowledge/update_key.bin)")
    return key


def app_list(packs, own):
    """assets/packs/index.ts in the app: what there is to choose from. Written as the app's own tools would (prettier)."""
    def holds(lists):
        return "{ " + ", ".join(f"{name}: {len(lines)}" for name, lines in lists.items() if lines) + " }"
    out = ["// Made by tools/make_topic.py in the toy's project. Do not edit it by hand.", ""]
    out += [f"import {topic}{number} from './{topic}_{number}.pack';" for topic, number, _ in packs]
    out += ["", "export type Kind = '" + "' | '".join(topics.LISTS) + "';", "", "/** How many of each there are. */", "export type Contents = Partial<Record<Kind, number>>;",
            "", "export type Pack = {", "  topic: string;", "  title: string;", "  number: number;", "  revision: number;", "  contents: Contents;", "  file: number;", "};",
            "", "/** What every toy has for ever, without any pack. */", f"export const OWN: Contents = {holds(own)};",
            "", "export const PACKS: readonly Pack[] = ["]
    for topic, number, (about, lists) in packs:
        out += ["  {", f"    topic: '{topic}',", f"    title: '{about['about'].capitalize()}',", f"    number: {number},", f"    revision: {int(about['revision'])},",
                f"    contents: {holds(lists)},", f"    file: {topic}{number},", "  },"]
    return "\n".join(out + ["];", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("names", nargs="*")
    parser.add_argument("--app", type=Path, help="the folder of the app, to put them there too")
    parser.add_argument("--key", type=Path, default=make_key.FOLDER, help="the folder of the secret key")
    args = parser.parse_args()
    files = {path.stem: made for path, made in topics.everything().items()}
    _, own = files.pop(topics.OWN.stem)
    unknown = [name for name in args.names if name not in files]
    if unknown:
        raise SystemExit(f"there is no topics/{unknown[0]}.txt")
    wrong = [name for name, (about, _) in files.items() if name != f"{about.get('topic')}_{about.get('number')}"]
    if wrong:
        raise SystemExit(f"topics/{wrong[0]}.txt must be called after its topic and number")
    if args.app and not (args.app / "assets").is_dir():
        raise SystemExit(f"{args.app} is not the folder of the app")
    key = our_key(args.key)
    PACKS.mkdir(exist_ok=True)
    for name in args.names or files:
        about, lists = files[name]
        out = PACKS / f"{name}.pack"
        out.write_bytes(sign(about, lists, key))
        counts = ", ".join(f"{len(lines)} {kind}" for kind, lines in lists.items())
        print(f"{out.name}: {counts}; {out.stat().st_size} bytes of {PACKED_MOST + HEAD.size + 64}")
    if args.app:
        to = args.app / "assets" / "packs"
        to.mkdir(exist_ok=True)
        for name in args.names or files:
            shutil.copy(PACKS / f"{name}.pack", to)
        there = sorted((about["topic"], int(about["number"]), (about, lists)) for name, (about, lists) in files.items() if (to / f"{name}.pack").exists())
        (to / "index.ts").write_text(app_list(there, own), encoding="utf-8", newline="\n")
        print(f"The app has {len(there)} packs now")
    print(f"They are in {to if args.app else PACKS}")


if __name__ == "__main__":
    main()
