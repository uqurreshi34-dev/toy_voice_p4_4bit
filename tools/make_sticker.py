"""Gives a toy its own name and secret, and makes the sticker with the square code for the phone app.

    python tools/make_sticker.py COM9          once for each toy. Run again later, it shows the same sticker again
    python tools/make_sticker.py COM9 --new    a new name and secret: the old sticker stops working

It reads and writes only the toy's label (partitions.csv, update/main/label.h) and opens the sticker on this screen.
Every secret is picked at random by this computer and follows from nothing, so nobody can work out one from another. It is on
the sticker and in the stickers folder here, which never goes into git. The toy itself keeps only what it needs to check
that a phone knows the secret (SRP, RFC 5054), so it cannot be read out of a toy, and is never sent through the air.
Whoever has the sticker can talk to this toy while a grown-up has switched that on, and nothing more: the toy still
takes only packs signed by us.
"""
import argparse
import csv
import hashlib
import html
import io
import json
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
MAGIC, MAGIC_1 = 0x324C554A, 0x314C554A             # as in update/main/label.h. The first toy was made with the one before
SALT, VERIFIER = 16, 384
BODY, BODY_1 = struct.Struct(f"<I32s{SALT}s{VERIFIER}s"), struct.Struct("<I32s64s")
SIZE = BODY.size + 4
LETTERS = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"       # none that look alike, for a grown-up who has to type it
NAME, NAME_LETTERS, SECRET_LETTERS = "Jenny-", 6, 16  # the secret has 80 random bits: it stays the same for ever
USER = "jenny"                                     # every toy's. ToySecret.kt in the app
# The group of RFC 5054 with 3072 bits, which Espressif's security 2 uses
PRIME = int("FFFFFFFFFFFFFFFFC90FDAA22168C234C4C6628B80DC1CD129024E088A67CC74020BBEA63B139B22514A08798E3404DD"
            "EF9519B3CD3A431B302B0A6DF25F14374FE1356D6D51C245E485B576625E7EC6F44C42E9A637ED6B0BFF5CB6F406B7ED"
            "EE386BFB5A899FA5AE9F24117C4B1FE649286651ECE45B3DC2007CB8A163BF0598DA48361C55D39A69163FA8FD24CF5F"
            "83655D23DCA3AD961C62F356208552BB9ED529077096966D670C354E4ABC9804F1746C08CA18217C32905E462E36CE3B"
            "E39E772C180E86039B2783A2EC07A28FB5C55DF06F4C52C9DE2BCBF6955817183995497CEA956AE515D2261898FA0510"
            "15728E5A8AAAC42DAD33170D04507A33A85521ABDF1CBA64ECFB850458DBEF0A8AEA71575D060C7DB3970F85A6E1E4C7"
            "ABF5AE8CDB0933D71E8C94E04A25619DCEE3D2261AD2EE6BF12FFA06D98A0864D87602733EC86A64521F2B18177B200C"
            "BBE117577A615D6C770988C0BAD946E208E24FA074E5AB3143DB5BFCE0FD108E4B82D120A93AD2CAFFFFFFFFFFFFFFFF", 16)
PAGE = """<!DOCTYPE html>
<html lang="en"><meta charset="utf-8"><title>{name}</title>
<style>body{{margin:0;min-height:100vh;display:grid;place-content:center;justify-items:center;gap:8px;font:20px/1.4 system-ui,sans-serif;background:#fff;color:#111}}
svg{{width:min(70vmin,420px);height:auto}}b{{font-size:28px}}code{{font-size:20px}}</style>
<body>{code}<b>{name}</b><code>{secret}</code></body></html>
"""


def new_label():
    def some(count):
        return "".join(secrets.choice(LETTERS) for _ in range(count))
    return NAME + some(NAME_LETTERS), some(SECRET_LETTERS)


def new_salt():
    return bytes([secrets.randbelow(255) + 1]) + secrets.token_bytes(SALT - 1)  # Espressif's own tools cannot take a 0 in front


def verifier(salt, secret):
    """What the toy needs to check that a phone knows the secret, and from which nobody can work out the secret"""
    def digest(data):
        return hashlib.sha512(data).digest()
    private = int.from_bytes(digest(salt + digest(f"{USER}:{secret}".encode())), "big")
    return pow(5, private, PRIME).to_bytes(VERIFIER, "big")


def with_crc(body):
    return body + struct.pack("<I", zlib.crc32(body))


def pack(name, secret, salt=None):
    salt = salt or new_salt()
    return with_crc(BODY.pack(MAGIC, name.encode(), salt, verifier(salt, secret)))


def unpack(data):
    """(name, secret) from the first toy's label, (name, None) from any other, or None when there is no label"""
    for magic, body in ((MAGIC, BODY), (MAGIC_1, BODY_1)):
        size = body.size
        if len(data) < size + 4 or data[:size + 4] != with_crc(data[:size]):
            continue
        found, name, *rest = body.unpack_from(data)
        if found == magic:
            return name.split(b"\0")[0].decode(), rest[0].split(b"\0")[0].decode() if magic == MAGIC_1 else None
    return None


def knows(data, secret):
    """Is this the secret of the toy with this label?"""
    _, _, salt, right = BODY.unpack_from(data)
    return secrets.compare_digest(verifier(salt, secret), right)


def page_of(name):
    assert re.fullmatch(r"[\w-]+", name)
    return STICKERS / f"{name}.html"


def keep(name, secret):
    STICKERS.mkdir(exist_ok=True)
    page_of(name).write_text(sticker(name, secret), encoding="utf-8")


def kept_secret(name):
    """From this computer's stickers folder: the toy cannot tell it"""
    page = page_of(name)
    found = re.search(rf"<code>([{LETTERS}]{{{SECRET_LETTERS}}})</code>", page.read_text(encoding="utf-8")) if page.is_file() else None
    return found and found[1]


def place():
    """Where the label is in the flash"""
    lines = [line for line in (ROOT / "partitions.csv").read_text().splitlines() if line.strip() and not line.startswith("#")]
    return next(row[3].strip() for row in csv.reader(lines) if row[0].strip() == "label")


def in_code(name, secret):
    """Espressif's own words for it, so that other tools understand it too. The app reads it in src/lib/toy.ts"""
    return json.dumps({"ver": "v1", "name": name, "username": USER, "pop": secret, "transport": "ble"}, separators=(",", ":"))


def sticker(name, secret):
    import segno
    drawing = io.BytesIO()
    segno.make(in_code(name, secret), error="m", micro=False).save(drawing, kind="svg", xmldecl=False, omitsize=True)
    return PAGE.format(name=html.escape(name), secret=html.escape(secret), code=drawing.getvalue().decode())


def esptool(port, *what):
    done = subprocess.run([sys.executable, "-m", "esptool", "--chip", CHIP, "-p", port, *map(str, what)], capture_output=True, text=True, errors="replace")
    if done.returncode:
        raise SystemExit(f"{done.stdout}{done.stderr}\nThe board did not answer on {port}. Close anything that is using it, such as toy_log.py, and try again.")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("port")
    parser.add_argument("--new", action="store_true", help="a new name and secret")
    args = parser.parse_args()
    if not find_spec("esptool"):
        raise SystemExit("This is not ESP-IDF's Python, so it cannot talk to the board. Run ESP-IDF's export.ps1 in this window first.")
    if not find_spec("segno"):
        raise SystemExit("segno draws the code and is missing: python -m pip install segno")
    with tempfile.TemporaryDirectory() as scratch:
        file = Path(scratch) / "label.bin"
        esptool(args.port, "read_flash", place(), SIZE, file)
        data = file.read_bytes()
        label = None if args.new else unpack(data)
        made = label and label[1] is None
        if made:
            label = (label[0], kept_secret(label[0]))
            if not label[1] or not knows(data, label[1]):
                raise SystemExit(f"this toy is {label[0]}, and its sticker is not in {STICKERS}. The toy cannot tell its secret: that is what keeps "
                                 "it safe. Use the sticker that is on the toy, or give it a new one with --new.")
            keep(*label)
            print(f"this toy has its sticker already: {label[0]}")
        else:
            label = label or new_label()
            keep(*label)  # before the toy has it: nobody else knows the secret
            wanted = pack(*label)
            file.write_bytes(wanted)
            esptool(args.port, "write_flash", place(), file)
            esptool(args.port, "read_flash", place(), SIZE, file)
            if file.read_bytes() != wanted:
                raise SystemExit("the toy did not keep its label. Please try again.")
            print(f"this toy is now {label[0]}")
    print(f"its sticker: {page_of(label[0])}")
    webbrowser.open(page_of(label[0]).as_uri())


if __name__ == "__main__":
    main()
