// SPDX-License-Identifier: GPL-3.0-only
// exercise glyph positions, missing data, scale selection and saturated bars
#include "apps/boost-sport/page/models.hpp"
#include <assert.h>

int main() {
    sport_page::Models m;
    sport_page::Scales scales;
    const unsigned limits[] = {500, 600, 640, 700, 750, 800, 900, 1000};
    for (unsigned r = 0; r < 4; ++r) {
        for (unsigned t = 0; t < 8; ++t) {
            assert(scales.select(6000+r*1000, limits[t]));
            m.select(SportData(), scales);
            assert(m.at(55) == 55160+r && m.at(56) == 55164+t);
            assert(m.at(59) == 55473+r && m.at(60) == 55477+t);
            assert(m.at(32) == 55011 && m.at(33) == 55012 && m.at(43) == 55055);
            assert(m.at(53) == 55200 && m.at(54) == 55200);
        }
    }
    assert(scales.select(8000, 600) && !scales.select(9000, 650) && scales.rpm == 8000);
    SportData d = {4500, 120, 520, 95, 105, SPORT_ALL};
    m.select(d, scales);
    assert(m.at(51) == 55123 && m.at(52) == 55326 && m.at(57) == 55424 && m.at(58) == 55468);
    assert(m.at(53) == 55248 && m.at(54) == 55250);
    assert(m.at(49) == 55016 && m.at(50) == 55043);
    d.rpm = 7600;
    d.nm = 610;
    d.coolant = 117;
    d.oil = 150;
    m.select(d, scales);
    assert(m.at(51) == 55138 && m.at(52) == 55330 && m.at(41) == 55029);
    assert(m.at(53) == 55287 && m.at(54) == 55295);
    d.nm = -999;
    d.coolant = -5;
    d.oil = 200;
    m.select(d, scales);
    assert(m.at(39) == 55039 && m.at(42) == 55038 && m.at(52) == 55300);
    assert(m.at(44) == 55055 && m.at(43) == 55050 && m.at(45) == 55056);
    assert(m.at(53) == 55200 && m.at(54) == 55298);
    assert(m.temperature(79, true, 117) == 55210 && m.temperature(80, true, 117) == 55244);
    assert(m.temperature(149, true, 150) == 55262);
}
