r"""Packs everything the voice reads but never changes (her weights, the heteronym judge's tables) into one file,
knowledge/voice.bin, and writes main/voice/tables.S, which gives each table its place in PSRAM.

    python tools/make_voice_tables.py <her own project, e.g. ..\jenny_b_p4>

The tables are compiled with a PC compiler (gcc: the same byte order and sizes as the ESP32-P4) and read back
from the object files, so no number is ever typed out or parsed. Needs gcc and pyelftools.
"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

from elftools.elf.elffile import ELFFile

ROOT = Path(__file__).resolve().parents[1]
ALIGN = 16      # what the vector loads need
START = 128     # a cache line


def compile_tables(source, folder, *flags):
    out = Path(folder) / (re.sub(r"\W", "_", str(source))[-60:] + ".o")
    subprocess.run(["gcc", "-c", "-w", "-O0", "-fno-common", *flags, str(source), "-o", str(out)], check=True)
    with open(out, "rb") as f:
        elf = ELFFile(f)
        relocated = {elf.get_section(s["sh_info"]).name for s in elf.iter_sections() if s["sh_type"] in ("SHT_RELA", "SHT_REL")}
        tables = []
        for symbol in elf.get_section_by_name(".symtab").iter_symbols():
            if symbol["st_info"]["type"] != "STT_OBJECT" or symbol["st_info"]["bind"] != "STB_GLOBAL":
                continue
            section = elf.get_section(symbol["st_shndx"])
            assert section.name not in relocated, f"{symbol.name} holds addresses: it cannot be packed"
            at = symbol["st_value"]
            tables.append((symbol.name, section.data()[at:at + symbol["st_size"]]))
        return tables


def heteronym_tables(header, folder):
    """The judge's big tables as plain numbers: its 40,000 words as one text and where each word starts."""
    text = header.read_text(encoding="utf-8")
    source = Path(folder) / "het.c"
    source.write_text('#include <stdio.h>\n#include <string.h>\n' + text.replace("#pragma once", "") + r'''
int main(void) {
    unsigned at = 0;
    printf("#include <stdint.h>\nconst uint32_t het_lexicon_at[%d] = {", HET_N_LEXICON);
    for (int i = 0; i < HET_N_LEXICON; ++i) { printf("%u,", at); at += strlen(het_lexicon_word[i]) + 1; }
    printf("};\nconst char het_lexicon_text[%u] = {", at);
    for (int i = 0; i < HET_N_LEXICON; ++i) { for (const char *p = het_lexicon_word[i]; *p; ++p) printf("%d,", *p); printf("0,"); }
    printf("};\nconst char het_lexicon_type[%d] = {", HET_N_LEXICON);
    for (int i = 0; i < HET_N_LEXICON; ++i) printf("%d,", het_lexicon_type[i]);
    printf("};\nconst uint64_t het_feature_hash[%d] = {", HET_N_FEATURES);
    for (int i = 0; i < HET_N_FEATURES; ++i) printf("0x%llxULL,", (unsigned long long)het_feature_hash[i]);
    printf("};\nconst int8_t het_feature_weight[%d][5] = {", HET_N_FEATURES);
    for (int i = 0; i < HET_N_FEATURES; ++i) { printf("{"); for (int c = 0; c < 5; ++c) printf("%d,", het_feature_weight[i][c]); printf("},"); }
    printf("};\n");
}
''', encoding="utf-8")
    program = Path(folder) / "het"
    subprocess.run(["gcc", "-w", "-fsigned-char", str(source), "-o", str(program)], check=True)
    out = Path(folder) / "het_tables.c"
    out.write_bytes(subprocess.run([str(program)], check=True, capture_output=True).stdout)
    return compile_tables(out, folder)


def small_header(header):
    """The rest of the judge's header stays in the program: the short lists it reads as text."""
    big = ("het_feature_hash", "het_feature_weight", "het_lexicon_word", "het_lexicon_type")
    lines = [line for line in header.read_text(encoding="utf-8").splitlines() if not any(f" {b}[" in line or f"const {b}[" in line for b in big)]
    lines.insert(3, "// The big tables lie in PSRAM (voice.bin, tables.S): made by tools/make_voice_tables.py.")
    return "\n".join(lines) + '''
extern const uint32_t het_lexicon_at[HET_N_LEXICON];   // where each word starts in het_lexicon_text
extern const char het_lexicon_text[];
extern const char het_lexicon_type[HET_N_LEXICON];
extern const uint64_t het_feature_hash[HET_N_FEATURES];
extern const int8_t het_feature_weight[HET_N_FEATURES][5];
'''


def main(project):
    source = Path(project) / "main"
    with tempfile.TemporaryDirectory() as folder:
        tables = [("ga_" + name, data) for name, data in compile_tables(source / "graph_a" / "weights_0.c", folder, f"-I{source / 'graph_a'}")]
        tables += compile_tables(source / "model" / "weights_0.c", folder, f"-I{source / 'model'}")
        tables += heteronym_tables(source / "jenny_heteronyms.h", folder)
    assert len({name for name, _ in tables}) == len(tables), "two tables share a name"
    blob, places = b"", []
    for name, data in tables:
        blob += b"\0" * (-len(blob) % ALIGN)
        places.append((name, len(blob), len(data)))
        blob += data
    asm = ["// Made by tools/make_voice_tables.py. Do not edit. Where each of the voice's tables lies: the same order and gaps as",
           "// in knowledge/voice.bin, which is unpacked over all of this when the toy starts.",
           '    .section .ext_ram.bss.voice_tables, "aw", @nobits', f"    .balign {START}", "    .globl voice_tables", "voice_tables:"]
    for name, at, size in places:
        asm += [f"    .balign {ALIGN}", f"    .globl {name}", f"{name}:", f"    .skip {size}"]
    asm += ["    .globl voice_tables_end", "voice_tables_end:", ""]
    (ROOT / "main" / "voice" / "tables.S").write_text("\n".join(asm), encoding="ascii")
    (ROOT / "main" / "voice" / "jenny_heteronyms.h").write_text(small_header(source / "jenny_heteronyms.h"), encoding="utf-8")
    (ROOT / "knowledge" / "voice.bin").write_bytes(blob)
    print(f"{len(tables)} tables, {len(blob) / 1e6:.2f} MB")


if __name__ == "__main__":
    main(*sys.argv[1:])
