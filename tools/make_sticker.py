"""Gives a toy its own Wi-Fi name and password, and makes the sticker with the square code for the phone app.

    python tools/make_sticker.py COM9          once for each toy. Run again later, it shows the same sticker again
    python tools/make_sticker.py COM9 --new    a new name and password: the old sticker stops working

It reads and writes only the toy's label (partitions.csv, update/main/label.h) and opens the sticker on this screen.
Whoever has the sticker can join this toy's Wi-Fi while a grown-up has switched it on, and nothing more: the toy still
takes only updates signed by us. The stickers folder never goes into git.
"""
import argparse
import csv
import html
import io
import re
import secrets
import struct
import subprocess
import sys
import tempfile
import webbrowser
import zlib
from importlib.util import find_spec
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
STICKERS = ROOT / "stickers"
CHIP = "esp32p4"
MAGIC = 0x314C554A                                 # as in update/main/label.h
BODY = struct.Struct("<I32s64s")
SIZE = BODY.size + 4
LETTERS = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"       # none that look alike, for a grown-up who has to type it
NAME, NAME_LETTERS, PASSWORD_LETTERS = "Jenny-", 6, 16  # the password has 80 random bits: it stays the same for ever
PAGE = """<!DOCTYPE html>
<html lang="en"><meta charset="utf-8"><title>{name}</title>
<style>body{{margin:0;min-height:100vh;display:grid;place-content:center;justify-items:center;gap:8px;font:20px/1.4 system-ui,sans-serif;background:#fff;color:#111}}
svg{{width:min(70vmin,420px);height:auto}}b{{font-size:28px}}code{{font-size:20px}}</style>
<body>{code}<b>{name}</b><code>{password}</code></body></html>
"""


def new_label():
    def some(count):
        return "".join(secrets.choice(LETTERS) for _ in range(count))
    return NAME + some(NAME_LETTERS), some(PASSWORD_LETTERS)


def pack(name, password):
    body = BODY.pack(MAGIC, name.encode(), password.encode())
    return body + struct.pack("<I", zlib.crc32(body))


def unpack(data):
    """(name, password), or None when there is no label"""
    if len(data) < SIZE or struct.unpack_from("<I", data, BODY.size)[0] != zlib.crc32(data[:BODY.size]):
        return None
    magic, name, password = BODY.unpack_from(data)
    return (name.split(b"\0")[0].decode(), password.split(b"\0")[0].decode()) if magic == MAGIC else None


def place():
    """Where the label is in the flash"""
    lines = [line for line in (ROOT / "partitions.csv").read_text().splitlines() if line.strip() and not line.startswith("#")]
    return next(row[3].strip() for row in csv.reader(lines) if row[0].strip() == "label")


def in_code(name, password):
    """The usual code for a Wi-Fi, so that any phone's camera can join it too. The app reads it in src/lib/toy.ts"""
    return f"WIFI:T:WPA;S:{name};P:{password};;"


def sticker(name, password):
    import segno
    drawing = io.BytesIO()
    segno.make(in_code(name, password), error="m", micro=False).save(drawing, kind="svg", xmldecl=False, omitsize=True)
    return PAGE.format(name=html.escape(name), password=html.escape(password), code=drawing.getvalue().decode())


def esptool(port, *what):
    done = subprocess.run([sys.executable, "-m", "esptool", "--chip", CHIP, "-p", port, *map(str, what)], capture_output=True, text=True, errors="replace")
    if done.returncode:
        raise SystemExit(f"{done.stdout}{done.stderr}\nThe board did not answer on {port}. Close anything that is using it, such as toy_log.py, and try again.")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("port")
    parser.add_argument("--new", action="store_true", help="a new name and password")
    args = parser.parse_args()
    if not find_spec("esptool"):
        raise SystemExit("This is not ESP-IDF's Python, so it cannot talk to the board. Run ESP-IDF's export.ps1 in this window first.")
    if not find_spec("segno"):
        raise SystemExit("segno draws the code and is missing: python -m pip install segno")
    with tempfile.TemporaryDirectory() as scratch:
        file = Path(scratch) / "label.bin"
        esptool(args.port, "read_flash", place(), SIZE, file)
        label = None if args.new else unpack(file.read_bytes())
        if label:
            print(f"this toy has its sticker already: {label[0]}")
        else:
            label = new_label()
            file.write_bytes(pack(*label))
            esptool(args.port, "write_flash", place(), file)
            esptool(args.port, "read_flash", place(), SIZE, file)
            if unpack(file.read_bytes()) != label:
                raise SystemExit("the toy did not keep its label. Please try again.")
            print(f"this toy is now {label[0]}")
    STICKERS.mkdir(exist_ok=True)
    assert re.fullmatch(r"[\w-]+", label[0])
    page = STICKERS / f"{label[0]}.html"
    page.write_text(sticker(*label), encoding="utf-8")
    print(f"its sticker: {page}")
    webbrowser.open(page.as_uri())


if __name__ == "__main__":
    main()
