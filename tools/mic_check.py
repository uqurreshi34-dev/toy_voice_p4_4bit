"""Records the board's microphone on the PC. Run it after flashing mic_check:

    python tools/mic_check.py COM9

Restarts the board, shows what it says, and saves the recordings and the log in mic_check/recordings.
"""
import argparse
import base64
import sys
import time
import wave
from pathlib import Path

import serial

FOLDER = Path(__file__).resolve().parent.parent / "mic_check" / "recordings"
QUIET_SECONDS = 60  # give up when the board says nothing for this long


def save(name, rate, size, data):
    path = FOLDER / f"{name}.wav"
    with wave.open(str(path), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(rate)
        f.writeframes(data)
    return f"saved {path}" + ("" if len(data) == size else f" (only {len(data)} of {size} bytes arrived)")


def restart(port):
    port.dtr = False
    port.rts = True  # holds the chip in reset
    time.sleep(0.2)
    port.reset_input_buffer()
    port.rts = False


def listen(port, log):
    def say(text):
        print(text, flush=True)
        log.write(text + "\n")

    sound, about, last = None, None, time.monotonic()
    while time.monotonic() - last < QUIET_SECONDS:
        line = port.readline().decode("utf-8", "replace").strip()
        if not line:
            continue
        last = time.monotonic()
        if line.startswith("@SOUND "):
            _, name, rate, size = line.split()
            sound, about = bytearray(), (name, int(rate), int(size))
        elif line == "@END" and about:
            say(save(*about, bytes(sound)))
            sound, about = None, None
        elif line == "@DONE":
            say("ALL DONE")
            return 0
        elif line.startswith("@") and sound is not None:
            try:
                sound += base64.b64decode(line[1:], validate=True)
            except ValueError:
                say("a damaged line was skipped")
        else:
            say(line)
    say("the board went quiet")
    return 1


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("port")
    args = parser.parse_args()
    FOLDER.mkdir(parents=True, exist_ok=True)
    with serial.Serial(args.port, 115200, timeout=1) as port, open(FOLDER / "log.txt", "w", encoding="utf-8") as log:
        restart(port)
        return listen(port, log)


if __name__ == "__main__":
    sys.exit(main())
