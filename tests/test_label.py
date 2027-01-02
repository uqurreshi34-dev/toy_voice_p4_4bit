"""Does the toy know the phone that has its sticker?   python tests/test_label.py

tools/make_sticker.py writes labels, and the toy's own code (update/main/label.c) reads them, good ones and damaged ones.
"""
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import make_sticker as ms  # noqa: E402

APP_TAKES = {"ver": "v1", "name": r"Jenny-[A-Z0-9]{6}", "username": "jenny", "pop": r"[A-Z2-9]{16}", "transport": "ble"}  # src/lib/toy.ts in the app


def labelled(magic, name):
    return ms.with_crc(ms.BODY.pack(magic, name, b"s" * ms.SALT, b"v" * ms.VERIFIER))


def main():
    with tempfile.TemporaryDirectory() as scratch:
        test, file = Path(scratch) / "test", Path(scratch) / "label.bin"
        subprocess.run(["gcc", "-O2", "-Wall", "-Wextra", "-Werror", f"-I{ROOT / 'tests/update'}", f"-I{ROOT / 'update/main'}",
                        ROOT / "tests/test_label.c", ROOT / "update/main/label.c", "-lz", "-o", test], check=True)

        def toy_reads(data):
            file.write_bytes(data)
            return subprocess.run([test, file], check=True, capture_output=True, text=True).stdout

        labels = [ms.new_label() for _ in range(200)]
        assert len({name for name, _ in labels}) == len({secret for _, secret in labels}) == len(labels)
        for name, secret in labels:
            code = json.loads(ms.in_code(name, secret))
            assert code.keys() == APP_TAKES.keys() and all(re.fullmatch(APP_TAKES[key], code[key]) for key in code)
        for name, secret in labels[:10]:
            data = ms.pack(name, secret)
            assert len(data) == ms.SIZE and ms.unpack(data) == (name, None) and secret.encode() not in data
            assert ms.knows(data, secret) and not ms.knows(data, labels[-1][1])
            salt = ms.BODY.unpack_from(data)[2]
            assert toy_reads(data) == f"{name} {salt.hex()} {ms.verifier(salt, secret).hex()}"
        print(f"{len(labels)} labels: the tool, the toy and the app agree, and the secret is not in the toy")

        name, secret = labels[0]
        first = ms.with_crc(ms.BODY_1.pack(ms.MAGIC_1, name.encode(), secret.encode()))
        assert ms.unpack(first + b"\xff" * 400) == (name, secret) and toy_reads(first) == "no label"
        print("the first toy, labelled before Bluetooth, keeps its name and secret with a new label")

        good = ms.pack(name, secret)
        damaged = [good[:at] + bytes([good[at] ^ 1]) + good[at + 1:] for at in range(len(good))]
        damaged += [b"", good[:50], bytes(ms.SIZE), b"\xff" * ms.SIZE]
        damaged += [labelled(ms.MAGIC + 1, b"Jenny-ABC234"), labelled(ms.MAGIC, b""), labelled(ms.MAGIC, b"J" * 30), labelled(ms.MAGIC, b"J" * 32)]
        assert all(toy_reads(data) == "no label" for data in damaged)
        print(f"{len(damaged)} damaged or strange labels: the toy takes none of them")

        ms.STICKERS = Path(scratch) / "stickers"
        assert ms.kept_secret(name) is None
        ms.keep(name, secret)
        assert ms.kept_secret(name) == secret

    at, size = int(ms.place(), 16), 0x1000
    assert at % size == 0 and ms.SIZE <= size
    page = ms.sticker(*labels[0])
    assert "<svg" in page and labels[0][0] in page and labels[0][1] in page
    print("the sticker shows the code, the name and the secret, and the tool finds it again")


if __name__ == "__main__":
    main()
