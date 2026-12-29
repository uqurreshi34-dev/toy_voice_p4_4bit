"""The pronunciation list: does it do what it says, and has every hyphenated word been listened to?  python tests/test_say_as.py"""
import ctypes
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LIST = ROOT / "knowledge" / "say_as.txt"
BRAIN = ROOT / "knowledge" / "jenny.brain"
HYPHENATED = re.compile(r"[A-Za-z0-9']+(?:-[A-Za-z0-9']+)+")


def build(folder):
    out = Path(folder) / "say_as.so"
    subprocess.run(["gcc", "-O2", "-Wall", "-Werror", "-shared", "-fPIC", ROOT / "main/voice/say_as.c", "-o", out], check=True)
    code = ctypes.CDLL(str(out)).say_as
    code.argtypes, code.restype = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_size_t], ctypes.c_size_t

    def say(words, text):
        words, text = words.encode(), text.encode()
        need = code(words, text, None, 0)
        room = ctypes.create_string_buffer(need + 1)
        assert code(words, text, room, need + 1) == need == len(room.value)
        short = ctypes.create_string_buffer(b"\xff" * 8, 8)
        code(words, text, short, 4)  # too little room: cut off, and nothing written behind it
        assert short.value == room.value[:3] and short.raw[4:] == b"\xff" * 4
        return room.value.decode()

    return say


def rules(say):
    words = "# cat = dog\ncat = kitty\n  Two-Tone=two, tone  \r\ntone = tune\nlast = end"
    for text, want in {
        "": "",
        "The cat, a CAT!": "The kitty, a kitty!",
        "concat cats cat's": "concat cats cat's",  # only whole words
        "wild-cat cat-flap": "wild-kitty kitty-flap",
        "two-tone, Two-tone": "two, tone, two, tone",  # the whole word goes before its parts
        "- a-- cat-": "- a-- kitty-",
        "caf\u00e9 cat \u2019last\u2019": "caf\u00e9 kitty \u2019end\u2019",
    }.items():
        assert say(words, text) == want, (text, say(words, text))


def entries():
    found = {}
    for number, line in enumerate(LIST.read_text(encoding="ascii").splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        written, equals, said = (part.strip() for part in line.partition("="))
        assert equals and written and said, f"say_as.txt, line {number}: expected 'written = said'"
        assert re.fullmatch(r"[A-Za-z0-9'-]+", written), f"say_as.txt, line {number}: one word on the left"
        assert written.lower() not in found, f"say_as.txt, line {number}: {written} is in it twice"
        found[written.lower()] = said
    return found


def main():
    with tempfile.TemporaryDirectory() as scratch:
        say = build(scratch)
        rules(say)
        known = entries()
        for written, said in known.items():
            assert say(LIST.read_text(encoding="ascii"), f"A {written}!") == f"A {said}!", written
    pack = BRAIN.read_bytes()
    at, size = struct.unpack_from("<II", pack, 16)  # the first part of the pack is all of its text (main/brain.c)
    used = {w.lower() for w in HYPHENATED.findall(pack[at : at + size].decode("utf-8"))}
    new = sorted(w for w in used if w not in known and not any(part in known for part in w.split("-")))
    if new:
        sys.exit("STOPPED: nobody has listened to these words yet. Put them in knowledge/say_as.txt: " + ", ".join(new))
    print(f"ALL OK ({len(known)} words in the list, {len(used)} hyphenated words in the brain pack)")


if __name__ == "__main__":
    main()
