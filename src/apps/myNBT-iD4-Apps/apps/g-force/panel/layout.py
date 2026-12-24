# SPDX-License-Identifier: GPL-3.0-only
# the meter backdrop, segments and glyph positions for G-Force
from pathlib import Path

from PIL import Image, ImageDraw

from draw import frame, font, glyphs, label, split_frame, track, WHITE, SCALE, LIGHT, RED, OFF
from sport_panel import Panel as SportPanel


def circle(image, dx=0, dy=0):
    rings = Image.new("RGBA", (1200, 1200))
    draw = ImageDraw.Draw(rings)
    for radius, color in [(148, "#ffffff1a"), (125, "#e7222e8c"), (66, "#ffffff33")]:
        r = 4*radius
        draw.ellipse((600-r, 600-r, 599+r, 599+r), outline=color, width=4)
    draw.ellipse((580, 580, 619, 619), fill=LIGHT)
    image.alpha_composite(rings.resize((300, 300), Image.Resampling.LANCZOS), (70+dx, 36+dy))
    for text, x, y in (("BRAKE", 196, 32), ("ACCEL", 196, 355), ("L", 56, 192), ("R", 376, 192)):
        label(image, text, x+dx, y+dy, 15, 2, SCALE)
    label(image, "0.5", 272+dx, 137+dy, 15, 0, SCALE)
    label(image, "1.0", 326+dx, 93+dy, 15, 0, RED)


def peaks(image, columns, y):
    label(image, "PEAK THIS DRIVE", columns[0], y, 18, 3)
    for i, text in enumerate(("LEFT", "RIGHT", "ACCEL", "BRAKE")):
        label(image, text, columns[i % 2], y+45+44*(i//2), 15, 2, SCALE)


def backdrop():
    image = frame()
    circle(image)
    peaks(image, (420, 568), 241)
    for text, y in (("LATERAL", 69), ("LONGITUDINAL", 167)):
        label(image, text, 420, y, 18, 3)
        label(image, "G", 681, y, 20)
    for text, y in (("THROTTLE", 73), ("STEERING", 189), ("BRAKE", 277)):
        label(image, text, 763, y, 18, 3)
    label(image, "%", 1005, 73, 20)
    ImageDraw.Draw(image).text((946, 189), "\u00b0", WHITE, font=font(60, "Bold"), anchor="ls")
    return image


def split_backdrop():
    image = split_frame()
    circle(image, -46, 5)
    peaks(image, (380, 530), 267)
    for text, y in (("LATERAL", 98), ("LONGITUDINAL", 202)):
        label(image, text, 380, y-58, 18, 3)
        label(image, "G", 491, y, 20)
    return image


def decimals(width, size, color):
    for char in "0123456789\u2212 .":
        image = Image.new("RGBA", (width if char != "." else width//2, size))
        ImageDraw.Draw(image).text((image.width//2, size-4), char, color, font=font(size, "Bold"), anchor="ms")
        yield image


def place_decimal(panel, model, base, x, y, width, size):
    for i, offset in enumerate((0, width, width*3//2, width*5//2)):
        panel.place(model+i, base+(10 if i == 3 else 11), x+offset, y-size+4)


def sides(texts, width, size, spacing):
    for text in texts:
        image = Image.new("RGBA", (width, 26))
        x = width-font(size).getlength(text)-spacing*max(0, len(text)-1)
        label(image, text, x, 21, size, spacing, LIGHT)
        yield image


def brake():
    for text, color in (("\u2212", WHITE), ("OFF", WHITE), ("ON", RED)):
        image = Image.new("RGBA", (90, 48))
        ImageDraw.Draw(image).text((0, 43), text, color, font=font(44, "Bold"), anchor="ls")
        yield image


def steering():
    for level in range(-15, 16):
        image = Image.new("RGBA", (257, 16))
        draw = ImageDraw.Draw(image)
        for i in range(-15, 16):
            on = min(0, level) <= i <= max(0, level)
            x = round((i+15)*260/31)
            end = round((i+16)*260/31)-4
            draw.rectangle((x, 0, end, 15), LIGHT if not i else WHITE if on else OFF)
        yield image


class Panel(SportPanel):
    def __init__(self):
        super().__init__(Path(__file__).resolve().parents[1] / "page/template.xml")

    def generate(self, target):
        self.add(55000, [backdrop()])
        self.place(200, 55000, 0, 0)
        arms = list(track([WHITE]*16+[RED]*4, 138, 18, 0, 2, 16))
        for i, (x, y, angle) in enumerate(((73, 177, 180), (229, 177, 0), (211, 195, 270), (211, 39, 90))):
            self.add(55001+21*i, (im.rotate(angle, expand=True) for im in arms))
            self.place(201+i, 55001+21*i, x, y)
        self.add(55085, track([WHITE]*30, 257, 16, 4, 3))
        self.place(205, 55085, 763, 89)
        self.add(55116, steering())
        self.place(206, 55131, 763, 205)
        self.add(55147, glyphs(29, 60))
        self.add(55159, decimals(30, 64, WHITE))
        self.add(55172, decimals(16, 34, WHITE))
        self.add(55185, decimals(16, 34, RED))
        self.add(55198, sides(["", "LEFT", "RIGHT", "STRAIGHT", "", "BRAKING", "ACCELERATING", "STEADY"], 160, 17, 2))
        for i in range(2):
            place_decimal(self, 207+5*i, 55159, 570, 69+98*i, 30, 64)
            self.place(211+5*i, 55198+4*i, 532, 76+98*i)
        for i in range(4):
            place_decimal(self, 217+4*i, 55172, 488+148*(i%2), 286+44*(i//2), 16, 34)
        for i in range(3):
            self.place(233+i, 55158 if i else 55157, 970-29*i, 17)
            self.place(236+i, 55158 if i else 55157, 916-29*i, 133)
        self.add(55206, sides(["", "LEFT", "RIGHT"], 52, 20, 0))
        self.place(239, 55206, 968, 168)
        self.add(55209, brake())
        self.place(240, 55209, 763, 283)
        self.beside_split_screen()
        return self.save(target)

    # throttle, steering and brake have no room there
    def beside_split_screen(self):
        self.split = True
        self.add(55212, [split_backdrop()])
        self.place(241, 55212, 0, 0)
        self.move(range(201, 205), -46, 5)
        for i, dy in enumerate((29, 35)):
            self.move(range(207+5*i, 211+5*i), -190, dy)
            self.move([211+5*i], -30, dy-28)
        for i in range(4):
            self.move(range(217+4*i, 221+4*i), -30 if i % 2 else -40, 26)
