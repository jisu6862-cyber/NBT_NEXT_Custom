# SPDX-License-Identifier: GPL-3.0-only
# decode and check the C renderer's PNGs in a standard-library host
import struct
import zlib

WIDTH, HEIGHT = 1024, 374


def decode(name):
    with open(name + ".png", "rb") as source:
        png = source.read()
    assert len(png) < 128 * 1024 and png[:8] == b"\x89PNG\r\n\x1a\n"
    chunks = []
    offset = 8
    while offset < len(png):
        length, kind = struct.unpack_from(">I4s", png, offset)
        end = offset + 8 + length
        data = png[offset + 8:end]
        assert zlib.crc32(kind + data) == struct.unpack_from(">I", png, end)[0]
        chunks.append((kind, data))
        offset = end + 4
    assert [kind for kind, _ in chunks] == [b"IHDR", b"IDAT", b"IEND"]
    assert struct.unpack(">IIBBBBB", chunks[0][1]) == (WIDTH, HEIGHT, 8, 6, 0, 0, 0)
    stride = WIDTH * 4 + 1
    scan = zlib.decompress(chunks[1][1])
    assert len(scan) == stride * HEIGHT and not any(scan[::stride])
    pixels = [scan[row + 1:row + stride] for row in range(0, len(scan), stride)]
    for row in (pixels[0], pixels[-1]):
        assert not any(row)
    assert all(not any(row[:4] + row[-4:]) for row in pixels)
    assert sum(row[3::4].count(0) for row in pixels) > WIDTH * HEIGHT * 0.85
    return pixels


def box(image, x0, y0, x1, y1):
    return b"".join(row[x0 * 4:x1 * 4] for row in image[y0:y1])


def main():
    empty, load, idle, unavailable, maxed, _ = [
        decode(name) for name in ("empty", "load", "idle", "unavailable", "max", "stress")
    ]
    boost = (24, 45, 205, 105)
    rail_target = (603, 128, 670, 153)
    charge_air = (822, 207, 910, 244)
    max_mark = (167, 128, 208, 153)
    dash = box(empty, 24, 45, 66, 105)
    assert any(dash) and dash == box(empty, 66, 45, 108, 105)
    assert box(unavailable, *boost) == box(empty, *boost)
    assert box(load, *boost) != box(idle, *boost)
    assert box(unavailable, *rail_target) != box(empty, *rail_target)
    assert box(unavailable, *rail_target) != box(load, *rail_target)
    assert box(unavailable, *charge_air) != box(empty, *charge_air)
    assert not any(box(load, *max_mark))
    assert any(box(maxed, *max_mark))
    for x, y in ((254, 71), (766, 71), (254, 261)):
        assert box(load, x, y, x + 228, y + 18) != box(idle, x, y, x + 228, y + 18)
    print("Health drawing: RGBA pixels, transparent margins, tile states and PNG bounds passed")


if __name__ == "__main__":
    main()
