"""Packs the toy's knowledge small, for the flash's packs partition (read by main/packs.c).

    python make_packs.py OUT name=file [name=file ...] [--room BYTES]

Everything is ordinary deflate, but each piece of a pack is squeezed in the way that suits it best: repeats help with
text and programs, and only get in the way with an ear's rounded weights. The board unpacks all of them alike.
--room: how much the partition holds. Too much for it stops the build.
"""
import struct
import sys
import zlib
from pathlib import Path

MOST, HEAD = 16, 12 + 16 * 32
MAGIC = 0x314B4350
WINDOW = 32768                                               # how far back deflate can look
PIECES = (4096, 16384, 65536)                                # sizes tried for each pack
WAYS = (zlib.Z_DEFAULT_STRATEGY, zlib.Z_FILTERED, zlib.Z_HUFFMAN_ONLY)


def squeeze(data, piece):
    """One deflate stream of data, the best way for every piece of it."""
    out = []
    for at in range(0, max(len(data), 1), piece):
        part, before = data[at:at + piece], data[max(0, at - WINDOW):at]
        end = zlib.Z_FINISH if at + piece >= len(data) else zlib.Z_SYNC_FLUSH
        tries = []
        for way in WAYS:
            packer = zlib.compressobj(9, zlib.DEFLATED, -15, 9, way, *([before] if before else []))
            tries.append(packer.compress(part) + packer.flush(end))
        out.append(min(tries, key=len))
    return b"".join(out)


def pack(data):
    small = min((squeeze(data, piece) for piece in PIECES), key=len)
    assert zlib.decompress(small, -15) == data
    return small


def read(path):
    """What a file made here holds: name -> the unpacked pack, each checked."""
    data = Path(path).read_bytes()
    magic, count, crc = struct.unpack_from("<3I", data)
    if magic != MAGIC or count > MOST or zlib.crc32(data[12:HEAD]) != crc:
        raise ValueError(f"{path} is not a file of packs")
    packs = {}
    for i in range(count):
        name, at, packed, size, crc = struct.unpack_from("<16s4I", data, 12 + i * 32)
        name = name.rstrip(b"\0").decode()
        packs[name] = zlib.decompress(data[at:at + packed], -15)
        if len(packs[name]) != size or zlib.crc32(packs[name]) != crc:
            raise ValueError(f"{path}: {name} is damaged")
    return packs


def main(out, *args):
    room = None
    if "--room" in args:
        i = args.index("--room")
        room, args = int(args[i + 1], 0), args[:i] + args[i + 2:]
    assert len(args) <= MOST, "too many packs"
    entries, body = b"", b""
    for item in args:
        name, path = item.split("=", 1)
        data = Path(path).read_bytes()
        assert len(name) < 16, name
        small = pack(data)
        entries += struct.pack("<16s4I", name.encode(), HEAD + len(body), len(small), len(data), zlib.crc32(data))
        body += small + b"\0" * (-len(small) % 4)
        print(f"{name}: {len(data) / 1e6:.2f} MB, packed {len(small) / 1e6:.2f} MB")
    entries = entries.ljust(MOST * 32, b"\0")
    whole = struct.pack("<3I", MAGIC, len(args), zlib.crc32(entries)) + entries + body
    if room is not None:
        if len(whole) > room:
            sys.exit(f"STOPPED: the packs take {len(whole)} bytes and the packs partition holds {room} (partitions.csv)")
        print(f"all packs: {len(whole) / 1e6:.2f} MB of {room / 1e6:.2f} MB, {(room - len(whole)) / 1e6:.2f} MB free")
    Path(out).write_bytes(whole)


if __name__ == "__main__":
    main(*sys.argv[1:])
