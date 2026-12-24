# SPDX-License-Identifier: GPL-3.0-only
# the Boost images and their model positions
from pathlib import Path

import bars
from art import background, split_background, NM_STEPS, RPM_LIMITS, scale_labels
from sport_panel import Panel as SportPanel


class Panel(SportPanel):
    def __init__(self):
        super().__init__(Path(__file__).resolve().parents[1] / "page/template.xml")

    def generate(self, target):
        self.add(55000, [background()])
        self.place(31, 55000, 0, 0)
        self.number(32, 55001, 18, 114, 56, 118, (49, "RPM"))
        self.number(36, 55017, 548, 117, 30, 64)
        self.number(39, 55029, 18, 280, 36, 76, (50, "NM"))
        self.number(43, 55045, 917, 73, 28, 60)
        for i in range(3):
            self.place(46+i, 55055 if i == 0 else 55056, 973-i*28, 203)
        self.add(55100, bars.rpm())
        self.add(55300, bars.torque())
        self.add(55200, bars.temperatures())
        self.place(51, 55100, 14, 136)
        self.place(52, 55300, 15, 302)
        self.place(53, 55200, 763, 90)
        self.place(54, 55200, 763, 276)
        self.add(55160, (scale_labels(limit, True) for limit in RPM_LIMITS))
        self.add(55164, (scale_labels(limit, False) for limit in NM_STEPS))
        self.place(55, 55162, 18, 177)
        self.place(56, 55165, 18, 331)
        self.beside_split_screen()
        return self.save(target)

    def beside_split_screen(self):
        self.split = True
        self.add(55400, [split_background()])
        self.place(61, 55400, 0, 0)
        self.move([*range(32, 36), 49], 0, 0)
        self.move(range(36, 39), -26, -3)
        self.move([*range(39, 43), 50], 0, -40)
        self.move(range(43, 46), -749, 247)
        self.move(range(46, 49), -362, 61)
        self.move([53], -745, 242)
        self.move([54], -358, 56)
        self.add(55401, bars.rpm(648, 30))
        self.add(55442, bars.torque(452, 24))
        self.add(55473, (scale_labels(limit, True, 643, 1) for limit in RPM_LIMITS))
        self.add(55477, (scale_labels(limit, False, 447, 1) for limit in NM_STEPS))
        self.place(57, 55401, 14, 124)
        self.place(58, 55442, 210, 214)
        self.place(59, 55475, 18, 156)
        self.place(60, 55478, 214, 241)
