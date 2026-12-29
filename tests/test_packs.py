"""Does everything the toy knows fit in the flash, and does it come out as it went in?  python tests/test_packs.py"""
import csv
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import make_packs  # noqa: E402
import test_say_as  # noqa: E402

PACKS = {"ear": "ear_weights.bin", "brain": "jenny.brain", "voice": "voice.bin", "espeak": "espeak.img"}


def room():
    lines = [line for line in (ROOT / "partitions.csv").read_text().splitlines() if line.strip() and not line.startswith("#")]
    return next(row[4].strip() for row in csv.reader(lines) if row[0].strip() == "packs")


def main():
    files = {name: ROOT / "knowledge" / file for name, file in PACKS.items()}
    with tempfile.TemporaryDirectory() as scratch:
        out = Path(scratch) / "packs.bin"
        command = [sys.executable, ROOT / "tools" / "make_packs.py", out, *(f"{n}={f}" for n, f in files.items())]
        subprocess.run([*command, "--room", room()], check=True)
        packs = make_packs.read(out)
        assert packs == {n: f.read_bytes() for n, f in files.items()}, "a pack came out differently"
        small = subprocess.run([*command, "--room", "1000"], capture_output=True, text=True)
        assert small.returncode and "STOPPED" in small.stderr, "too much for the flash was not noticed"
    print("ALL OK")
    test_say_as.main()  # the words in the brain pack, as she says them


if __name__ == "__main__":
    main()
