"""Does the toy read the name and password that its sticker shows?   python tests/test_label.py

tools/make_sticker.py writes labels, and the toy's own code (update/main/label.c) reads them, good ones and damaged ones.
"""
import re
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import make_sticker as ms  # noqa: E402

APP_TAKES = re.compile(r"WIFI:T:WPA;S:Jenny-[A-Z0-9]{6};P:[A-Za-z0-9]{12,63};;")  # src/lib/toy.ts in the app


def signed(magic, name, password):
    body = ms.BODY.pack(magic, name, password)
    return body + struct.pack("<I", zlib.crc32(body))


def main():
    with tempfile.TemporaryDirectory() as scratch:
        test, file = Path(scratch) / "test", Path(scratch) / "label.bin"
        subprocess.run(["gcc", "-O2", "-Wall", "-Wextra", "-Werror", f"-I{ROOT / 'tests/update'}", f"-I{ROOT / 'update/main'}",
                        ROOT / "tests/test_label.c", ROOT / "update/main/label.c", "-lz", "-o", test], check=True)

        def toy_reads(data):
            file.write_bytes(data)
            return subprocess.run([test, file], check=True, capture_output=True, text=True).stdout

        labels = [ms.new_label() for _ in range(200)]
        assert len(set(labels)) == len(labels)
        for name, password in labels:
            data = ms.pack(name, password)
            assert len(data) == ms.SIZE and ms.unpack(data) == (name, password)
            assert APP_TAKES.fullmatch(ms.in_code(name, password))
        assert all(toy_reads(ms.pack(*label)) == " ".join(label) for label in labels[:20])
        print(f"{len(labels)} labels: the tool, the toy and the app agree")

        good = ms.pack(*labels[0])
        damaged = [good[:at] + bytes([good[at] ^ 1]) + good[at + 1:] for at in range(len(good))]
        damaged += [b"", good[:50], bytes(ms.SIZE), b"\xff" * ms.SIZE]
        damaged += [signed(ms.MAGIC + 1, b"Jenny-ABC234", b"ABCDEFGH23456789"), signed(ms.MAGIC, b"", b"ABCDEFGH23456789"),
                    signed(ms.MAGIC, b"Jenny-ABC234", b"short"), signed(ms.MAGIC, b"J" * 32, b"ABCDEFGH23456789"),
                    signed(ms.MAGIC, b"Jenny-ABC234", b"P" * 64)]
        assert all(toy_reads(data) == "no label" for data in damaged)
        print(f"{len(damaged)} damaged or strange labels: the toy takes none of them")

    at, size = int(ms.place(), 16), 0x1000
    assert at % size == 0 and ms.SIZE <= size
    page = ms.sticker(*labels[0])
    assert "<svg" in page and labels[0][0] in page and labels[0][1] in page
    print("the sticker shows the code, the name and the password")


if __name__ == "__main__":
    main()
