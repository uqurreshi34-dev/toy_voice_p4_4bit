"""Can packs from a phone do any harm?   python tests/test_shelf.py MBEDTLS_FOLDER

Makes packs with a key of its own, and gives them to the toy's own code (tests/test_shelf.c).
MBEDTLS_FOLDER: the source of Mbed TLS 3.6, built (make lib); ESP-IDF has it in components/mbedtls/mbedtls.
"""
import csv
import subprocess
import sys
import tempfile
from pathlib import Path

from cryptography.hazmat.primitives.asymmetric import ec

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import make_key  # noqa: E402
import make_topic  # noqa: E402
import topics  # noqa: E402

CODE = ("tests/test_shelf.c", "main/topic.c", "main/packs.c", "main/brain.c")
FOLDERS = ("tests/update", "main", "update/main")
PLACES, BLOCK = 24, 4096
LONGEST_NAME = "abcdefghijklmn"


def other(lists, word):
    return {name: [f"{line[:-1]}, {word}!" for line in lines] for name, lines in lists.items()}


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    rows = {row[0].strip(): row for row in csv.reader(line for line in (ROOT / "partitions.csv").read_text().splitlines() if line.strip() and not line.startswith("#"))}
    assert int(rows["shelf"][4], 0) == PLACES * BLOCK, "the shelf in partitions.csv"
    tls = Path(sys.argv[1]).resolve()
    ours, stranger = (ec.generate_private_key(ec.SECP256R1()) for _ in range(2))
    files = topics.everything()
    (dinos, dino_lists), (cats, cat_lists) = files[topics.TOPICS / "dinosaurs_1.txt"], files[topics.TOPICS / "cats_1.txt"]
    dinos, cats = dict(dinos, revision="1"), dict(cats, revision="1")  # whatever the real ones are at by now
    second = dict(dinos, number="2")
    packs = [make_topic.sign(dinos, dino_lists, ours), make_topic.sign(second, other(dino_lists, "two"), ours),
             make_topic.sign(dict(second, revision="2"), other(dino_lists, "again"), ours), make_topic.sign(cats, cat_lists, ours),
             make_topic.sign(dinos, dino_lists, stranger)]
    good, make_topic.text = make_topic.text, lambda about, lists: b"@says cat\0no list\0"
    packs.append(make_topic.sign(dict(cats, topic="odd"), cat_lists, ours))
    make_topic.text = good
    for i in range(PLACES):
        letter = chr(ord("a") + i)
        packs.append(make_topic.sign({"topic": LONGEST_NAME + letter, "number": "65535", "revision": "65535", "says": f"thing {letter}", "about": f"things {letter}"}, {"joke": [f"Why, {letter}? Because {letter}!"]}, ours))
    with tempfile.TemporaryDirectory() as scratch:
        scratch = Path(scratch)
        names = [scratch / f"{i}.pack" for i in range(len(packs))]
        for name, data in zip(names, packs):
            name.write_bytes(data)
        # as the build puts them into the toy
        key = ",".join(map(str, make_key.public_half(ours)))
        (scratch / "key.c").write_text(f"const struct {{ unsigned char key[65], end[1]; }} both asm(\"_binary_update_key_bin_start\") = {{{{{key}}}, {{0}}}};\n"
                                       "asm(\".globl _binary_update_key_bin_end\\n.set _binary_update_key_bin_end, _binary_update_key_bin_start + 65\");\n")

        def build(name, *more):
            subprocess.run(["gcc", "-O2", "-Wall", "-Wno-format-truncation", "-Wno-sign-compare", *more, *(f"-I{ROOT / folder}" for folder in FOLDERS), f"-I{tls / 'include'}",
                            *(ROOT / file for file in CODE), scratch / "key.c", tls / "library" / "libmbedcrypto.a", "-lz", "-lm", "-o", scratch / name], check=True)
            return scratch / name

        # twice: once to find a single byte read or written outside its place
        subprocess.run([build("strict", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined")], check=True)
        subprocess.run([build("test"), ROOT / "knowledge/jenny.brain", *names], check=True)


if __name__ == "__main__":
    main()
