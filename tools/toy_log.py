"""Shows what the toy hears and answers, and keeps a log of it. Use it instead of 'idf.py monitor':

    python tools/toy_log.py COM9
    python tools/toy_log.py COM9 --hours 8     the long test: silent, by itself, until it is done
    python tools/toy_log.py COM9 --voice       the voice test: is her sound the same each time? Silent, about 15 minutes

It restarts the board once at the start. The screen shows only the talk; every detail is in the log (--all shows it
on the screen too).
The logs go to the logs folder beside tools (--to for another). One file a day. Every time the wake word is heard is written down in full; quiet waiting becomes one line every ten
minutes. Only words are kept, never sound. If the board is unplugged it waits for it to come back. Ctrl+C to stop.
"""
import argparse
import re
import sys
import time
from datetime import datetime
from pathlib import Path

import serial

LOGS = Path(__file__).resolve().parent.parent / "logs"
BAUD = 115200
SUMMARY_SECONDS = 600
RETRY_SECONDS = 3
WAITING = re.compile(r"\[waiting\] sound level: average (\d+), loudest (\d+) of \d+; closest to the wake word (\d+)%")


# What the screen shows for a line from the board: (pattern, words). Everything else goes to the log alone.
SCREEN = (
    (re.compile(r"^\[(?:update|words)\] (.*)"), r"[update] \1"),
    (re.compile(r"READY\. (.+?, then ask something)"), r"\n=== Ready. \1. Ctrl+C stops. ==="),
    (re.compile(r"\[(?!an answer)(.+?)\] I'm listening"), r"\n(\1: listening...)"),
    (re.compile(r"^\[voice\] (she cannot speak.*)"), r"*** \1"),
    (re.compile(r"^she speaks: first sound ([\d.]+) s"), r"(her first sound came \1 s after you stopped talking)"),
    (re.compile(r"^heard: (.*)"), r"You:   \1"),
    (re.compile(r"^(\w+): (.+)"), None),  # the toy's own line, once her name is known
    (re.compile(r"she asked something: (\d+) s"), r"(your turn: \1 seconds, just speak)"),
    (re.compile(r"^\[no answer\] back to waiting for \"(.+?)\""), r'(time is up: say "\1")'),
    (re.compile(r"too quiet to be the child|not an answer to her question"), r"(background noise: ignored)"),
    (re.compile(r"^\[nothing said\]"), r"(nothing said)"),
    (re.compile(r"(could not start.*|\*\*\*.*|\[microphone\].*|Guru Meditation.*|BRAIN CHECK: .* same as on the PC)"), r"\1"),
)
NOT_HER = {"heard", "brain", "loudness", "ms", "THE", "BRAIN"}


def on_screen(line):
    """The words for the screen, or None."""
    for pattern, words in SCREEN:
        match = pattern.search(line)
        if not match:
            continue
        if words is None:
            if match[1] in NOT_HER or not match[1].istitle():
                continue
            return f"{match[1]}: {match[2]}"
        return match.expand(words)
    return None


class LongTest:
    """Hours of the same recording through the whole toy, with the speaker off (long_test in main/live_main.c)."""
    ROUND = re.compile(r"\[long test\] round (\d+) after (\d+) min: (\w+), (\d+) wrong so far; free PSRAM (\d+) KB \(never under (\d+)\), fast memory (\d+) KB")

    def __init__(self, hours):
        self.end = time.monotonic() + hours * 3600
        self.hours, self.starts, self.rounds, self.wrong, self.memory, self.over = hours, 0, 0, 0, [], False

    def take(self, line, port):
        if "READY. Press" in line and not self.over:
            self.starts += 1
            if self.starts > 1:
                print(f"\n*** THE BOARD RESTARTED BY ITSELF (time {self.starts - 1}) ***", flush=True)
            port.write(b"l")
        match = self.ROUND.search(line)
        if match:
            self.rounds += 1
            self.wrong += match[3] != "right"
            self.memory.append((int(match[5]), int(match[7])))
            print(f"\rLong test: {self.rounds} rounds, {self.wrong} wrong, {max(0, self.end - time.monotonic()) / 3600:.1f} hours to go, "
                  f"{match[5]} KB free   ", end="", flush=True)
            if time.monotonic() >= self.end and not self.over:
                self.over = True
                port.write(b"q")
        if self.over and "[long test] ended" in line:
            print("\n" + self.result(), flush=True)

    def result(self):
        """The memory of the first full rounds against the last ones: it settles in the first two."""
        early, late = self.memory[2:3] or self.memory[:1], self.memory[-1:]
        kept = f"free memory {early[0][0]} KB at the start, {late[0][0]} KB at the end" if early else "no round was finished"
        return f"LONG TEST: {self.rounds} rounds, {self.wrong} wrong, restarted by itself {max(0, self.starts - 1)} times, {kept}"


class VoiceTest:
    """She says the same things again and again, with the speaker off, and the sound gets a fingerprint (voice_test in main/live_main.c)."""
    SAID = re.compile(r"\[voice test\] round (\d+) of (\d+), text (\d+): (.*)")
    ENDED = re.compile(r"\[voice test\] ended: (.*)")

    def __init__(self):
        self.asked, self.answer = False, None

    def take(self, line, port):
        if "READY. Press" in line:
            if self.asked and not self.answer:
                print("\n*** THE BOARD RESTARTED BY ITSELF ***", flush=True)
            self.asked = True
            port.write(b"v")
        said, ended = self.SAID.search(line), self.ENDED.search(line)
        if said:
            print(f"\rVoice test: round {said[1]} of {said[2]}, text {said[3]}   ", end="", flush=True)
            if "DIFFERENT" in said[4]:
                print(f"\n  {said[4]}", flush=True)
        if ended:
            self.answer = ended[1]
            print("\n" + self.result(), flush=True)
            raise KeyboardInterrupt

    def result(self):
        return f"VOICE TEST: {self.answer or 'not finished'}"


class Log:
    def __init__(self, folder):
        self.folder = folder
        self.lines, self.wakes, self.loudest, self.closest = 0, 0, 0, 0
        self.just_woken = False
        self.connected = None  # not known yet
        self.since = time.monotonic()

    def write(self, text):
        now = datetime.now()
        try:
            with open(self.folder / f"toy_log_{now:%Y-%m-%d}.txt", "a", encoding="utf-8") as f:
                f.write(f"{now:%H:%M:%S} {text}\n")
        except OSError as error:  # a synced folder can be locked for a moment: the listening goes on
            print(f"(could not write to the log: {error})", flush=True)

    def summary(self):
        minutes = (time.monotonic() - self.since) / 60
        if self.lines or self.wakes:
            self.write(f"SUMMARY {minutes:.0f} min: woken {self.wakes} times, loudest {self.loudest}, "
                       f"closest without waking {self.closest}%")
        self.lines = self.wakes = self.loudest = self.closest = 0
        self.since = time.monotonic()

    def take(self, line):
        match = WAITING.search(line)
        if match:
            self.lines += 1
            self.loudest = max(self.loudest, int(match[2]))
            # Right after a wake the board still shows that wake's own score.
            if not self.just_woken:
                self.closest = max(self.closest, int(match[3]))
            self.just_woken = False
        elif line:
            if "I'm listening" in line:
                self.wakes += 1
                self.just_woken = True
            self.write(line)
        if time.monotonic() - self.since >= SUMMARY_SECONDS:
            self.summary()


def listen(port_name, log, restart, everything, long):
    port = serial.Serial(baudrate=BAUD, timeout=1)
    port.port = port_name
    port.dtr = port.rts = False  # opening it must not hold the board in reset
    with port:
        if restart:  # the board's reset button, by cable
            port.rts = True
            time.sleep(0.1)
            port.rts = False
        log.connected = True
        log.write(f"CONNECTED to {port_name}")
        while True:
            line = port.readline().decode("utf-8", "replace").strip()
            log.take(line)
            if long:
                long.take(line, port)
            shown = line if everything else None if long else on_screen(line)
            if shown:
                print(shown, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("port")
    parser.add_argument("--to", type=Path, default=LOGS, help="the folder for the logs")
    parser.add_argument("--all", action="store_true", help="show every line from the board")
    parser.add_argument("--hours", type=float, help="run the long test for this long, with the speaker off")
    parser.add_argument("--voice", action="store_true", help="run the voice test, with the speaker off")
    args = parser.parse_args()
    long = LongTest(args.hours) if args.hours else VoiceTest() if args.voice else None
    args.to.mkdir(parents=True, exist_ok=True)
    log = Log(args.to)
    print(f"Starting the board (it takes about half a minute to check itself). Every detail is kept in {args.to}.", flush=True)
    try:
        while True:
            try:
                listen(args.port, log, restart=log.connected is None, everything=args.all, long=long)
            except serial.SerialException as error:
                if log.connected is not False:
                    print(f"The board is not there ({error}). Waiting for it...", flush=True)
                    log.write("NO BOARD")
                log.connected = False
                time.sleep(RETRY_SECONDS)
    except KeyboardInterrupt:
        if long:
            log.write(long.result())
            if not getattr(long, "answer", None):
                print("\n" + long.result())
        log.summary()
        log.write("STOPPED")
        return 0


if __name__ == "__main__":
    sys.exit(main())
