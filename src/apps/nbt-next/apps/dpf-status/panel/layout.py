# SPDX-License-Identifier: GPL-3.0-only
# cardiag DPF page (2026-12-18): image database and Classic component positions, in the look of myNBT's Trip and Fuel
# (Based on myNBT-iD4-Apps by Kamil Bugla (Kammelleon), https://github.com/Kammelleon)
from pathlib import Path

from PIL import Image, ImageDraw

from draw import frame, split_frame, font, glyphs, label, spread, track, WHITE, GRAY, LIGHT, RED
from sport_panel import Panel as SportPanel

ORANGE = "#ff9a1f"
# the order the page's code uses (page/dpf.hpp)
REGEN = [("", GRAY), ("NOT NEEDED", GRAY), ("NEEDED", ORANGE), ("ACTIVE", RED), ("UNKNOWN", GRAY), ("LOCKED", RED)]
MESSAGES = [("", GRAY), ("CONNECTING", GRAY), ("NO MOST LINK", ORANGE), ("NO DIAGNOSTIC TUNNEL", ORANGE),
            ("ENGINE NOT ANSWERING", ORANGE), ("NOT A KNOWN DIESEL ECU", ORANGE), ("READER STOPPED", RED),
            # the regeneration request (page/dpf.hpp request_message)
            ("NOT SENT - TRY AGAIN", ORANGE), ("CHECKING ENGINE", GRAY), ("SENDING REQUEST", GRAY),
            ("REQUEST ACCEPTED", WHITE), ("REQUESTED - NOW DRIVE", ORANGE), ("REGENERATION ACTIVE", RED),
            ("REFUSED BY ENGINE", RED), ("NO CONFIRMATION", ORANGE),
            ("ALREADY REQUESTED", ORANGE), ("ALREADY ACTIVE", RED), ("REGENERATION LOCKED", RED),
            ("COOLANT BELOW 75 °C", ORANGE), ("START THE ENGINE", ORANGE), ("STOP THE CAR FIRST", ORANGE),
            ("FILTER FAULT STORED", RED), ("WAIT 10 MINUTES", ORANGE), ("ENGINE DATA UNVERIFIED", RED),
            ("REGENERATION DONE", WHITE)]


def left_labels(image):
    label(image, "PARTICULATE FILTER", 146, 16, 20, 3)
    label(image, "SOOT", 18, 78, 20, 3)
    label(image, "G", 627, 78, 20)
    label(image, "REGENERATION", 18, 187, 20, 3)
    label(image, "EXHAUST", 446, 187, 20, 3)
    label(image, "°C", 646, 187, 20)
    for x, name, unit, offset in [(18, "SINCE REGEN", "KM", 106), (264, "AVG INTERVAL", "KM", 106), (508, "ASH", "G", 76)]:
        label(image, name, x, 292, 18, 3)
        label(image, unit, x+offset, 346, 20)


def backdrop():
    image = frame()
    left_labels(image)
    spread(image, ["0", "10", "20", "30 G"], 18, 701, 133, 15, 1, False)
    spread(image, ["0", "200", "400", "600", "800 °C"], 18, 701, 242, 15, 1, False)
    for y, name, unit in [(78, "DIFF PRESS", "HPA"), (194, "COOLANT", "°C"), (310, "FUEL SINCE", "L")]:
        label(image, name, 763, y, 18, 3)
        label(image, unit, 1003, y, 20 if unit in ("°C", "L") else 14)   # HPA at 20 ran past the screen's edge
    return image


def split_backdrop():
    image = split_frame()
    left_labels(image)
    return image


def digits(width, size, color):
    for image in glyphs(width, size):
        tint = Image.new("RGBA", image.size, color)
        tint.putalpha(image.getchannel("A"))
        yield tint
    for char in "0123456789 ":
        image = Image.new("RGBA", (width+size//4, size))
        if char != " ":
            ImageDraw.Draw(image).text((0, size-4), "."+char, color, font=font(size, "Bold"), anchor="ls")
        yield image


def captions(width, items, size=20, spacing=2, baseline=21):
    for text, color in items:
        image = Image.new("RGBA", (width, 25))
        label(image, text, 0, baseline, size, spacing, color)
        yield image


def regen_icon():
    """the toolbar's Regeneration button: a flame, drawn at 4x and scaled down like the Fault codes icons"""
    image = Image.new("RGBA", (192, 192))
    draw = ImageDraw.Draw(image)
    outer = [(96, 18), (126, 64), (150, 104), (150, 134), (128, 166), (96, 176), (64, 166), (42, 134), (44, 100),
             (64, 72), (74, 98), (86, 62)]
    draw.polygon(outer, WHITE)
    inner = [(98, 92), (116, 122), (118, 146), (96, 162), (76, 146), (80, 120)]
    draw.polygon(inner, (0, 0, 0, 0))
    return image.resize((48, 48), Image.Resampling.LANCZOS)


class Panel(SportPanel):
    def __init__(self):
        super().__init__(Path(__file__).resolve().parents[1] / "page/template.xml")

    def cells(self, model, base, count, right, baseline, fraction=False):
        width, size = self.images[base].size
        y = baseline-size+4
        if fraction:
            right -= self.images[base+22].width
            self.place(model+count, base+22, right, y)
        for i in range(count):
            right -= width
            self.place(model+i, base+(11 if i else 10), right, y)

    def generate(self, target):
        self.add(57000, [backdrop()])
        self.place(31, 57000, 0, 0)
        self.add(57001, digits(30, 64, WHITE))          # 23 images: big numbers
        self.add(57024, digits(23, 48, WHITE))          # small numbers
        self.add(57047, digits(27, 56, WHITE))          # right column
        self.add(57070, track([WHITE]*27 + [ORANGE]*13, 682, 20, 5, 3))       # 41: soot 0..30 g
        self.add(57111, track([WHITE]*23 + [ORANGE]*12 + [RED]*5, 682, 20, 5, 3))   # 41: exhaust 0..800 °C
        self.add(57152, captions(260, REGEN, 22))
        self.add(57160, captions(290, MESSAGES, 20, 2, 17))   # 57160-57184 (57152-57157: the 6 REGEN captions)
        self.add(57190, [regen_icon()])                 # the toolbar button
        self.cells(32, 57001, 3, 621, 78, True)         # soot 32-35
        self.place(36, 57070, 18, 93)                   # soot bar
        self.place(37, 57152, 200, 166)                 # regeneration
        self.cells(38, 57001, 3, 640, 187)              # exhaust 38-40
        self.place(41, 57111, 18, 202)                  # exhaust bar
        self.cells(42, 57024, 4, 118, 346)              # since regen 42-45
        self.cells(46, 57024, 4, 364, 346)              # interval 46-49
        self.cells(50, 57024, 2, 578, 346, True)        # ash 50-52
        self.cells(53, 57047, 3, 997, 78)               # diff pressure 53-55
        self.cells(56, 57047, 3, 997, 194)              # coolant 56-58
        self.cells(59, 57047, 3, 997, 310, True)        # fuel since regen 59-62 (l, one decimal)
        self.place(63, 57160, 400, 0)                   # message
        self.split = True
        self.add(57200, [split_backdrop()])
        self.place(64, 57200, 0, 0)
        self.move(list(range(32, 36)) + [37] + list(range(38, 41)) + list(range(42, 53)) + [63], 0, 0)
        return self.save(target)
