# SPDX-License-Identifier: GPL-3.0-only
# cardiag Fault codes page (2026-12-18): image database and Classic component positions, in the look of myNBT's pages
# (Based on myNBT-iD4-Apps by Kamil Bugla (Kammelleon), https://github.com/Kammelleon)
import math
from pathlib import Path

from PIL import Image, ImageDraw

from draw import frame, split_frame, font, glyphs, label, track, WHITE, GRAY, LIGHT, RED
from sport_panel import Panel as SportPanel

ORANGE = "#ff9a1f"
# the units nbt_codes asks, in its order (reader/cardiag.c kUnits); the page shows the name of the one in the record
UNITS = [(0x12, "DDE ENGINE"), (0x18, "EGS GEARBOX"), (0x19, "VTG XDRIVE"), (0x1C, "ICM CHASSIS"), (0x29, "DSC BRAKES"),
         (0x2A, "EMF PARK BRAKE"), (0x30, "EPS STEERING"), (0x38, "EHC AIR SUSP."), (0x39, "VDM DAMPERS"),
         (0x01, "ACSM AIRBAGS"), (0x40, "CAS ACCESS"), (0x72, "FRM FOOTWELL"), (0x78, "IHKA CLIMATE"),
         (0x60, "KOMBI CLUSTER"), (0x63, "NBT HEAD UNIT"), (0x10, "ZGM GATEWAY"), (0x56, "FZD ROOF"),
         (0x5D, "KAFAS CAMERA"), (0x67, "ZBE CONTROLLER"), (0x6B, "HKL TAILGATE"), (0x6D, "SEAT DRIVER"),
         (0x6E, "SEAT PASSENGER"), (0x71, "AHM TOWBAR"), (0x36, "TCB TELEMATICS"), (0x37, "AMP AMPLIFIER")]
for address in (0x0D, 0x16, 0x17, 0x20, 0x21, 0x22, 0x2B, 0x2C, 0x35, 0x3D, 0x41, 0x44, 0x50, 0x54, 0x57, 0x61, 0x64,
                0x68, 0x73):
    UNITS.append((address, "UNIT %02X" % address))
STATUS = [("", GRAY), ("ACTIVE", RED), ("STORED", ORANGE), ("PENDING", LIGHT)]
# the order the page's code uses (page/codes.hpp)
MESSAGES = [("", GRAY), ("CONNECTING", GRAY), ("READING CODES", LIGHT), ("NO MOST LINK", ORANGE),
            ("NO DIAGNOSTIC TUNNEL", ORANGE), ("NO UNIT ANSWERED", ORANGE), ("NO FAULTS", LIGHT),
            ("CLEAR ASKED", ORANGE), ("CLEARING", ORANGE), ("CLEARED", LIGHT), ("ENGINE STATE UNKNOWN", ORANGE),
            ("CAR IS MOVING", RED), ("TURN THE ENGINE OFF", ORANGE), ("SHIFT TO P", ORANGE), ("CODES NOT SAVED", RED),
            ("READER STOPPED", RED), ("SOME UNITS NOT CLEARED", RED)]
ROWS, ROW_TOP, ROW_PITCH = 7, 68, 40


def headings(image):
    label(image, "FAULT CODES", 146, 16, 20, 3)
    label(image, "UNIT", 18, 58, 16, 3)
    label(image, "CODE", 300, 58, 16, 3)
    label(image, "STATUS", 470, 58, 16, 3)


def backdrop():
    image = frame()
    headings(image)
    for y, name in [(78, "FAULTS"), (194, "UNITS ANSWERED"), (300, "PROGRESS")]:
        label(image, name, 763, y, 18, 3)
    return image


def split_backdrop():
    image = split_frame()
    headings(image)
    return image


def text_images(width, items, size, baseline, height=30, spacing=2):
    for text, color in items:
        image = Image.new("RGBA", (width, height))
        label(image, text, 0, baseline, size, spacing, color)
        yield image


def bytes_():
    face = font(28, "Bold")
    for value in range(256):
        image = Image.new("RGBA", (38, 30))
        ImageDraw.Draw(image).text((19, 26), "%02X" % value, WHITE, font=face, anchor="ms")
        yield image


def digits(width, size, color):
    for image in glyphs(width, size):
        tint = Image.new("RGBA", image.size, color)
        tint.putalpha(image.getchannel("A"))
        yield tint


def refresh_icon():
    image = Image.new("RGBA", (192, 192))
    draw = ImageDraw.Draw(image)
    draw.arc((36, 36, 156, 156), 40, 330, WHITE, 16)
    tip = (96 + 60 * math.cos(math.radians(330)), 96 + 60 * math.sin(math.radians(330)))
    draw.polygon([(tip[0] - 26, tip[1] - 6), (tip[0] + 22, tip[1] - 6), (tip[0] - 2, tip[1] + 30)], WHITE)
    return image.resize((48, 48), Image.Resampling.LANCZOS)


def clear_icon():
    image = Image.new("RGBA", (192, 192))
    draw = ImageDraw.Draw(image)
    draw.rectangle((52, 60, 140, 160), outline=WHITE, width=12)
    draw.rectangle((40, 40, 152, 52), fill=WHITE)
    draw.rectangle((80, 24, 112, 40), fill=WHITE)
    for x in (78, 96, 114):
        draw.line((x, 80, x, 140), WHITE, 10)
    return image.resize((48, 48), Image.Resampling.LANCZOS)


class Panel(SportPanel):
    def __init__(self):
        super().__init__(Path(__file__).resolve().parents[1] / "page/template.xml")

    def generate(self, target):
        self.add(58900, [refresh_icon(), clear_icon()])   # toolbar: read again, clear codes (its page asks first)
        self.add(57000, [backdrop()])
        self.place(31, 57000, 0, 0)
        self.add(58000, list(bytes_()) + [Image.new("RGBA", (38, 30))])         # 256: 00 .. FF, then blank
        self.add(58300, text_images(270, [(n, WHITE) for _, n in UNITS] + [("", WHITE)], 22, 25))   # 45
        self.add(58350, text_images(200, STATUS, 22, 25))                     # 4
        self.add(58360, text_images(200, [("", GRAY)] + [("+%d MORE" % n, GRAY) for n in range(1, 21)], 18, 21, 25))
        self.add(58400, text_images(290, MESSAGES, 20, 17, 25))              # 17
        self.add(58500, digits(27, 56, WHITE))                                # 12
        self.add(58600, track([LIGHT]*20, 230, 20, 5, 3))                     # 21
        for k in range(ROWS):
            y, model = ROW_TOP + ROW_PITCH * k, 32 + 5 * k
            self.place(model, 58344, 18, y)
            for i in range(3):
                self.place(model + 1 + i, 58256, 300 + 31 * i, y)   # tight, so the three bytes read as one code
            self.place(model + 4, 58350, 470, y)
        self.place(67, 58360, 18, ROW_TOP + ROW_PITCH * ROWS)
        self.place(68, 58400, 400, 0)
        for model, baseline in ((69, 78), (71, 194)):
            width, size = self.images[58500].size
            for i in range(2):
                self.place(model + i, 58511, 997 - width * (i + 1), baseline - size + 4)
        self.place(73, 58600, 763, 318)
        self.split = True
        self.add(57200, [split_backdrop()])
        self.place(74, 57200, 0, 0)
        self.move(range(32, 69), 0, 0)
        return self.save(target)
