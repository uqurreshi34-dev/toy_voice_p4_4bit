"""Is the ear in this project the one it should be? On a PC, with the toy's own C files.  python tests/test_ear.py

  - ear_sound.h is what tools/ear_sound.py makes, and the weights were taught with the same rules;
  - the C code reads the same bands from a sound as tools/ear_sound.py;
  - the whole C ear hears the self-test's recording."""
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
MAIN, HOST = ROOT / "main", ROOT / "tests" / "host"
sys.path.insert(0, str(ROOT / "tools"))
import ear_sound  # noqa: E402

SAME = 2e-3                                                  # largest difference between two bands, which spread by 1
EAR = ["ear_listen", "ear_features", "ear_body", "ear_int8", "ear_folds", "ear_depthwise", "fast_conv", "fast_matmul"]
FRONT = ["front_fast", "front_api", "front/activations", "front/weights_0"]


def build(out):
    tables = ROOT / "knowledge" / "ear_weights.bin"
    flags = ["gcc", "-O3", "-ffp-contract=off", "-fno-math-errno", "-w", "-std=gnu11", f"-I{HOST}", f"-I{MAIN}", f"-I{MAIN}/kernels",
             f"-DEAR_TABLES_SIZE={tables.stat().st_size}", f'-DEAR_TABLES_FILE="{tables.as_posix()}"']
    made = []
    for name in FRONT + EAR + ["host"]:
        extra = [f"-I{MAIN}/front", "-include", str(MAIN / "front_names.h")] if name in FRONT else []
        extra += ["-include", str(MAIN / "room_front.h")] if name == "front/activations" else []
        made.append(out / (name.replace("/", "_") + ".o"))
        subprocess.run([*flags, *extra, "-c", (HOST if name == "host" else MAIN) / f"{name}.c", "-o", made[-1]], check=True)
    subprocess.run(["gcc", *made, "-lm", "-o", out / "ear"], check=True)
    return out / "ear"


def main():
    assert (MAIN / "ear_sound.h").read_text() == ear_sound.header(), "ear_sound.h is out of date: python tools/ear_sound.py"
    assert f"EAR_TAUGHT_WITH 0x{ear_sound.fingerprint():08x}u" in (MAIN / "ear_weights.h").read_text(), "the ear was taught with other sound rules"
    print("one set of sound rules: ok")
    with tempfile.TemporaryDirectory() as scratch:
        scratch = Path(scratch)
        ear, rng = build(scratch), np.random.default_rng(1)
        speech = np.fromfile(MAIN / "selftest.raw", np.int16)
        noise = (rng.normal(0, 3000, 40001) * np.linspace(0, 1, 40001)).astype(np.int16)
        for name, sound in (("speech", speech), ("quiet speech", speech // 50), ("noise", noise)):
            sound.tofile(scratch / "in.raw")
            subprocess.run([ear, "bands", scratch / "in.raw", scratch / "out.bin"], check=True)
            want = ear_sound.features(sound / 32768.0)[0]
            apart = float(np.abs(np.fromfile(scratch / "out.bin", np.float32).reshape(want.shape) - want).max())
            assert apart < SAME, f"{name}: the toy reads other bands than the ear was taught with ({apart:.4f} apart)"
            print(f"bands of {name}: ok, at most {apart:.5f} apart")
        heard = subprocess.run([ear, "words", MAIN / "selftest.raw"], check=True, stdout=subprocess.PIPE, text=True).stdout.strip()
        said = (MAIN / "selftest.txt").read_text().lower().replace(",", "").replace(".", "").split()
        right = sum(w in heard.split() for w in said)
        print(f"self-test: heard \"{heard}\"")
        assert right >= len(said) * 2 // 3, f"only {right} of {len(said)} words"
    print("ALL OK")


if __name__ == "__main__":
    main()
