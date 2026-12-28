"""Put a trained ear on the toy: from the model to every file the program is built from.

    pip install -r tools/requirements.txt
    python tools/make_ear.py model.onnx --clips folder_of_wavs

model.onnx: the ear in full precision, as the training writes it. The clips only set the 8-bit ranges: 16 kHz mono speech,
not from the exam. Writes main/ear_sound.h, main/ear_weights.h, main/front, main/front_fast.c, main/front_api.c and
knowledge/ear_weights.bin. A step that does not recognise something stops, and the ear before it stays (git has it)."""
import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
FRONT_FRAMES = 64                                            # what femtoml.com built the front for
BODY_FRAMES = "100,200,300,500,700,1000"                      # the ranges must be right for speech of any length up to the longest


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("model", type=Path)
    p.add_argument("--clips", required=True, type=Path)
    p.add_argument("--keep", type=Path, help="keep the 8-bit models here")
    a = p.parse_args()
    with tempfile.TemporaryDirectory() as scratch:
        chip = a.keep or Path(scratch)
        for tool, *args in (
            ("make_chip_files.py", "--model", a.model, "--clips", a.clips, "--out", chip, f"front:{FRONT_FRAMES}", f"body:{BODY_FRAMES}"),
            ("ear_sound.py",),
            ("make_front.py", chip / f"ear_front_{FRONT_FRAMES}.int8.onnx"),
            ("make_fast.py", TOOLS.parent / "main/front/model.c", TOOLS.parent / "main/front_fast.c", "--scratch-in-psram"),
            ("make_model_api.py", "front"),
            ("make_body_weights.py", chip / f"ear_body_{BODY_FRAMES.split(',')[-1]}.int8.onnx"),
        ):
            print(f"--- {tool}", flush=True)
            if subprocess.run([sys.executable, TOOLS / tool, *map(str, args)]).returncode:
                sys.exit(f"STOPPED at {tool}: see above")
    print("The ear is in place. Next: python tests/test_ear.py, then idf.py build")


if __name__ == "__main__":
    main()
