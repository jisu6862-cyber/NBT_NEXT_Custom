# SPDX-License-Identifier: GPL-3.0-only
# generate transparent health artwork and glyphs using Sport panel art
from pathlib import Path
import sys
import zlib

from PIL import Image, ImageDraw

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from screen_art import GRAY, WHITE, digit, header, label, font


WIDTH, HEIGHT = 1024, 374
SMALL = "0123456789-.+/na"
SIZES = {"big": (42, 60), "temp": (28, 37), "small": (14, 25), "na": (72, 60)}
PLOTS = ((24, 0, "BOOST", "bar", ("-1", "1", "3")),
         (536, 0, "RAIL PRESSURE", "bar", ("0", "165", "330")),
         (24, 190, "LAMBDA", "", ("0.6", "1.0", "1.4")))
TRACK_X, TRACK_Y, TRACK_WIDTH = 230, 71, 224
TEMP_Y = (225, 276, 327)


def background():
    image = Image.new("RGBA", (WIDTH, HEIGHT))
    draw = ImageDraw.Draw(image)
    draw.line((503, 13, 503, 359), fill=(145, 157, 174, 113))
    draw.line((24, 183, 984, 183), fill=(145, 157, 174, 113))
    for x, y, name, unit, scales in PLOTS:
        label(image, name, x, y + 22, 21, GRAY)
        if unit:
            label(image, unit, x + 191, y + 88, 18)
        label(image, "target", x, y + 140, 18, GRAY)
        label(image, "diff.", x + 252, y + 140, 18, GRAY)
        for i, text in enumerate(scales):
            tick_x = x + TRACK_X + i * TRACK_WIDTH // 2
            draw.line((tick_x, y + 87, tick_x, y + 91), fill=(145, 157, 174, 140))
            label(image, text, tick_x, y + 104, 15, GRAY, .5)
    for y, name in zip(TEMP_Y, ("CHARGE AIR", "OIL", "COOLANT")):
        label(image, name, 536, y, 21, GRAY)
        label(image, "°C", 929, y, 21)
    for y in (251, 302):
        draw.line((536, y, 984, y), fill=(145, 157, 174, 67))
    return image


def dot(size):
    w, h = size
    image = Image.new("RGBA", (w * 4, h * 4))
    ImageDraw.Draw(image).polygon([(8, h * 4 - 9), (33, h * 4 - 9),
                                   (41, h * 4 - 32), (16, h * 4 - 32)], fill=WHITE)
    return image.resize(size, Image.Resampling.BOX)


def glyphs():
    for key in ("big", "temp"):
        size = SIZES[key]
        for i in range(11):
            yield digit(i, size)
        yield dot(size)


def small_glyphs():
    w, h = SIZES["small"]
    face = font(21)
    _, top, _, bottom = face.getbbox("0")
    baseline = h / 2 - (top + bottom) / 2
    for ch in SMALL:
        image = Image.new("RGBA", (w, h))
        _, top, _, bottom = face.getbbox(ch)
        label(image, ch, w // 2, baseline + (top + bottom) / 2, 21, WHITE, .5)
        left, _, right, _ = image.getchannel("A").getbbox()
        tile = Image.new("RGBA", (w, h))
        tile.paste(image.crop((left, 0, right, h)), (0, 0))
        yield tile, right - left


def marks():
    for text, key, color, size in (("n/a", "na", GRAY, 36), ("max", "small", GRAY, 16)):
        w, h = SIZES[key]
        image = Image.new("RGBA", (3 * w if text == "max" else w, h))
        label(image, text, 1, h // 2, size, color)
        yield image


def generate(folder):
    row_bytes = WIDTH * 4
    rgba = background().tobytes()
    frame = b"".join(b"\0" + rgba[i:i + row_bytes] for i in range(0, len(rgba), row_bytes))
    small = list(small_glyphs())
    tiles = [*glyphs(), *(image for image, _ in small), *marks()]
    pixels = b"".join((frame, *(image.tobytes() for image in tiles)))
    packed = zlib.compress(pixels, 9)
    (folder / "art.bin").write_bytes(packed)
    lines = ["// SPDX-License-Identifier: GPL-3.0-only", "// generated health artwork and drawing geometry"]
    values = {"IMAGE_BYTES": len(frame), "PIXEL_BYTES": len(pixels), "ART_BYTES": len(packed),
              "ROW_BYTES": row_bytes + 1, "TRACK_X": TRACK_X, "TRACK_Y": TRACK_Y, "TRACK_WIDTH": TRACK_WIDTH}
    for key, (w, h) in SIZES.items():
        values.update({f"{key.upper()}_W": w, f"{key.upper()}_H": h})
    lines.extend(f"#define {key} {value}" for key, value in values.items())
    widths = ", ".join(str(w) for _, w in small)
    lines.extend([
        f"static const unsigned char small_widths[] = {{{widths}}};",
        "extern const unsigned char health_art[ART_BYTES];",
        "static const unsigned char png_header[33] = {",
        "    " + ", ".join(str(byte) for byte in header(WIDTH, HEIGHT)[:16]) + ",",
        "    " + ", ".join(str(byte) for byte in header(WIDTH, HEIGHT)[16:]) + ",",
        "};",
    ])
    target = folder / "apps/boost-sport/screens/health"
    target.mkdir(parents=True, exist_ok=True)
    (target / "artwork.h").write_text("\n".join(lines) + "\n", encoding="ascii")
