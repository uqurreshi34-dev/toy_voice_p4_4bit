"""Reads the texts in the topics folder, and makes sure that they are fit for her and that nothing is there twice."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOPICS = ROOT / "topics"
OWN = TOPICS / "jenny.txt"                # her own things: every toy has them
LISTS = ("joke", "story", "fun_fact", "rhyme", "song")  # the brain takes nothing else from a pack ("about" in its pack)
KEYS = ("topic", "number", "revision", "says", "about", "heard")
ALLOWED = re.compile(r"[ -z|~]+")         # what her voice knows how to say. { } are filled in by the brain
LONGEST = 824                             # letters in one reply: BRAIN_REPLY in main/brain.h less the room for what is filled in
COMMON = re.compile(r"^(did you know( that)?|once upon a time) ")


def same(text):
    """Texts that sound alike are the same: capitals, commas and how a fact begins do not count. Of a joke the question counts."""
    words = " ".join(re.findall(r"[a-z0-9']+", text.lower()))
    asked = re.match(r"[^?]+\?(?=.*\w)", text)
    return COMMON.sub("", " ".join(re.findall(r"[a-z0-9']+", asked[0].lower())) if asked else words)


def read(path):
    """({key: value}, {list: [texts]})"""
    about, lists, now = {}, {}, None
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line, where = line.strip(), f"{path.name}, line {number}"
        if not line or line.startswith("#"):
            continue
        if re.fullmatch(r"\[\w+\]", line):
            now = line[1:-1]
            if now not in LISTS or now in lists:
                raise SystemExit(f"{where}: [{now}] is not one of {', '.join(LISTS)}, or is there twice")
            lists[now] = []
        elif now is None:
            key, _, value = (part.strip() for part in line.partition(":"))
            if key not in KEYS or not value or key in about:
                raise SystemExit(f"{where}: expected one of {', '.join(KEYS)}, each once")
            about[key] = value
        else:
            if not ALLOWED.fullmatch(line) or re.search(r"[0-9@_|~<>^`\\\[\]]", line):
                raise SystemExit(f"{where}: plain letters and punctuation only, and numbers as words: {line}")
            if len(line) > LONGEST:
                raise SystemExit(f"{where}: too long, {len(line)} letters of at most {LONGEST}")
            lists[now].append(line)
    return about, lists


def everything():
    """path -> (about, lists) of every file. Stops when a text is there twice."""
    seen, files = {}, {path: read(path) for path in sorted(TOPICS.glob("*.txt"))}
    for path, (_, lists) in files.items():
        for name, texts in lists.items():
            for text in texts:
                key = name, same(text)
                if key in seen:
                    raise SystemExit(f"this is there twice:\n  {seen[key][0]}: {seen[key][1]}\n  {path.name}: {text}")
                seen[key] = path.name, text
    return files
