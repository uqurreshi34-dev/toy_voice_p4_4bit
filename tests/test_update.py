"""Can new words from a phone do any harm?   python tests/test_update.py MBEDTLS_FOLDER

Makes updates with a key of its own, checks what they change, and gives them to the toy's own code (tests/test_update.c).
MBEDTLS_FOLDER: the source of Mbed TLS 3.6, built (make lib); ESP-IDF has it in components/mbedtls/mbedtls.
"""
import csv
import subprocess
import sys
import tempfile
from pathlib import Path

from cryptography.hazmat.primitives.asymmetric import ec

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import make_key  # noqa: E402
import make_packs  # noqa: E402
import make_update as mu  # noqa: E402

FILES = {"ear": "ear_weights.bin", "brain": "jenny.brain", "voice": "voice.bin", "espeak": "espeak.img"}
CODE = ("tests/test_update.c", "main/words.c", "main/packs.c", "main/brain.c")
FOLDERS = ("tests/update", "main", "update/main")


def places():
    lines = [line for line in (ROOT / "partitions.csv").read_text().splitlines() if line.strip() and not line.startswith("#")]
    rows = {row[0].strip(): (row[3].strip(), row[4].strip()) for row in csv.reader(lines)}
    return [value for name in ("packs", "words_a", "words_b") for value in rows[name]]


def said(brain):
    """Everything she can say, list by list; and every other part as it is"""
    parts = mu.read(brain)
    sets, lines = mu.numbers(parts["SET"]), mu.numbers(parts["LINE"])
    lists = [[mu.text_at(parts, at) for at in lines[sets[i]:sets[i] + sets[i + 1]]] for i in range(0, len(sets), 2)]
    return lists, {name: part for name, part in parts.items() if name not in ("STR", "INFO", "SET", "LINE")}, parts["STR"]


def with_texts(brain, *texts):
    parts = mu.read(brain)
    before = {name: count for name, (_, count) in mu.lists(parts).items()}
    for name, text in texts:
        mu.add(parts, name, text)
    mu.set_info(parts, "fresh", ", ".join(dict.fromkeys(f"{name} {before[name]}" for name, _ in texts)))
    return mu.write(parts)


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    tls = Path(sys.argv[1]).resolve()
    made = mu.MADE.read_bytes()
    ours, stranger = (ec.generate_private_key(ec.SECP256R1()) for _ in range(2))

    # A text in every list: only that text is new, and everything else is exactly as it was
    names = list(mu.lists(mu.read(made)))
    full = with_texts(made, *((name, f"A new text for {name}.") for name in names))
    (old, rest, text), (new, new_rest, new_text) = said(made), said(full)
    assert rest == new_rest and new_text.startswith(text)
    added = [now[len(was):] for was, now in zip(old, new) if now != was]
    assert all(now[:len(was)] == was for was, now in zip(old, new)) and added == [[f"A new text for {name}."] for name in names]
    print(f"a new text in each of {len(names)} lists: nothing else changed")

    first = with_texts(made, ("joke", "What is the first new joke? This one!"))
    second = with_texts(first, ("story", "Once upon a time there was a test. The end."))
    third = with_texts(second, ("joke", "What is the second new joke? That one!"))
    parts = mu.read(third)
    parts["WEIGHT"] = parts["WEIGHT"][:-1] + bytes([parts["WEIGHT"][-1] ^ 1])
    updates = [mu.sign(first, 1, ours), mu.sign(second, 2, ours), mu.sign(third, 3, ours), mu.sign(third, 9, stranger), mu.sign(mu.write(parts), 9, ours)]
    with tempfile.TemporaryDirectory() as scratch:
        scratch = Path(scratch)
        packs = scratch / "packs.bin"
        make_packs.main(packs, *(f"{name}={ROOT / 'knowledge' / file}" for name, file in FILES.items()))
        files = [scratch / f"{i}.update" for i in range(len(updates))]
        for file, data in zip(files, updates):
            file.write_bytes(data)
        # as the build puts them into the toy
        key = ",".join(map(str, make_key.public_half(ours)))
        (scratch / "key.c").write_text(f"const struct {{ unsigned char key[65], end[1]; }} both asm(\"_binary_update_key_bin_start\") = {{{{{key}}}, {{0}}}};\n"
                                       "asm(\".globl _binary_update_key_bin_end\\n.set _binary_update_key_bin_end, _binary_update_key_bin_start + 65\");\n"
                                       "const char page[] asm(\"_binary_page_html_start\") = \"\";\n")
        subprocess.run(["gcc", "-O2", "-Wall", "-Wno-format-truncation", *(f"-I{ROOT / folder}" for folder in FOLDERS), f"-I{tls / 'include'}",
                        *(ROOT / file for file in CODE), scratch / "key.c", tls / "library" / "libmbedcrypto.a", "-lz", "-lm", "-o", scratch / "test"], check=True)
        subprocess.run([scratch / "test", packs, *places(), *files], check=True)


if __name__ == "__main__":
    main()
