"""Makes the key that signs updates for the toy, once.   python tools/make_key.py [folder]

The secret half goes to a folder outside the project (by default update_key, beside the projects), and never into git: whoever has
it can teach every toy anything. The other half goes to knowledge/update_key.bin and into the toy, which can only check with
it. A toy takes updates from its own key alone, so keep a copy of the secret half in a safe place.
"""
import os
import sys
from pathlib import Path

from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.serialization import Encoding, NoEncryption, PrivateFormat, PublicFormat

ROOT = Path(__file__).resolve().parents[1]
SECRET = "update_key.pem"
FOLDER = ROOT.parents[1] / "update_key"
PUBLIC = ROOT / "knowledge" / "update_key.bin"


def public_half(key):
    return key.public_key().public_bytes(Encoding.X962, PublicFormat.UncompressedPoint)


def main():
    if len(sys.argv) > 2:
        raise SystemExit(__doc__)
    folder = Path(sys.argv[1]).resolve() if len(sys.argv) == 2 else FOLDER
    if folder == ROOT or ROOT in folder.parents:
        raise SystemExit("the secret key must not be inside the project: choose another folder")
    path = folder / SECRET
    if path.exists():
        raise SystemExit(f"there is a key already, and toys may depend on it: {path}")
    folder.mkdir(parents=True, exist_ok=True)
    key = ec.generate_private_key(ec.SECP256R1())
    with os.fdopen(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "wb") as file:
        file.write(key.private_bytes(Encoding.PEM, PrivateFormat.PKCS8, NoEncryption()))
    PUBLIC.write_bytes(public_half(key))
    print(f"secret key: {path}\n  Keep a copy in a safe place. Never send it to anyone, never put it in git.\nthe toy's half: {PUBLIC}")


if __name__ == "__main__":
    main()
