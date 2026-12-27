#!/usr/bin/env python3
"""PNG pictures without row filters: the same pixels, faster to load.

Open MainUI loads the theme's pictures at every start, also after a game.
Rows without a filter take less than half the time to unpack (robcodedev),
and flat drawings get smaller too. The colour type stays, and the chunks a
picture does not need go. Palette pictures, 1 to 4 bits and interlaced ones
are left alone, and so is one that would grow by more than half and 4 KB.

    tools/artwork/plain_png.py FILE...          writes them again
    tools/artwork/plain_png.py --check FILE...  lists those with filters
"""
import os
import struct
import sys
import zlib

SIGNATURE = b"\x89PNG\r\n\x1a\n"
CHANNELS = {2: 3, 6: 4}


def read(data):
    """(width, height, colour type, rows with their filters), None: left alone"""
    if data[:8] != SIGNATURE:
        return None
    at, idat, head = 8, b"", None
    while at + 8 <= len(data):
        size, name = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + size]
        if name == b"IHDR":
            head = struct.unpack(">IIBBBBB", body)
        elif name == b"tRNS":
            return None
        elif name == b"IDAT":
            idat += body
        at += 12 + size
    if head is None or head[2] != 8 or head[3] not in CHANNELS or head[6] != 0:
        return None
    return head[0], head[1], head[3], zlib.decompress(idat)


def filtered(width, height, colour, raw):
    row = width * CHANNELS[colour] + 1
    return any(raw[y * row] for y in range(height))


def unfilter(width, height, colour, raw):
    bpp = CHANNELS[colour]
    row = width * bpp
    out, up = [], bytearray(row)
    for y in range(height):
        start = y * (row + 1)
        kind, line = raw[start], bytearray(raw[start + 1:start + 1 + row])
        for x in range(row):
            a = line[x - bpp] if x >= bpp else 0
            b = up[x]
            if kind == 1:
                add = a
            elif kind == 2:
                add = b
            elif kind == 3:
                add = (a + b) >> 1
            elif kind == 4:
                c = up[x - bpp] if x >= bpp else 0
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                add = a if pa <= pb and pa <= pc else b if pb <= pc else c
            else:
                break
            line[x] = (line[x] + add) & 255
        out.append(b"\0" + bytes(line))
        up = line
    return b"".join(out)


def chunk(name, body):
    return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))


def plain(data):
    """The picture without filters; None when it stays as it is"""
    picture = read(data)
    if picture is None or not filtered(*picture):
        return None
    width, height, colour, _ = picture
    made = (SIGNATURE + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, colour, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(unfilter(*picture), 9)) + chunk(b"IEND", b""))
    return made if len(made) <= len(data) * 1.5 + 4096 else None


def main(args):
    check = args[:1] == ["--check"]
    found = 0
    for path in args[check:]:
        with open(path, "rb") as f:
            made = plain(f.read())
        if made is None:
            continue
        found += 1
        if check:
            print(path)
            continue
        with open(path + ".tmp", "wb") as f:
            f.write(made)
        os.replace(path + ".tmp", path)
    if not check:
        print("%d written again" % found)
    return 1 if check and found else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
