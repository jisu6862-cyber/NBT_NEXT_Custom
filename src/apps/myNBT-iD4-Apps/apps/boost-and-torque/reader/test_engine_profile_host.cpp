// SPDX-License-Identifier: GPL-3.0-only
// the DID profile file and pressure arithmetic with the default and another control unit
#include "apps/boost-and-torque/reader/boost_diagnostics.hpp"
#include "apps/boost-and-torque/reader/test_check_helpers.hpp"

using namespace boost;
using reader_test::check;

int main() {
    const Profile n55;
    check(n55.ecu == 0x12 && n55.live == 0x4205 && n55.ambient == 0x4201, "defaults are the N55");
    check(n55.live_scale == 781250 && n55.ambient_scale == 390625, "default scales");
    Profile p;
    check(parseProfile("12 4205 0.078125 4201 0.0390625\n", p) && p.live_scale == n55.live_scale &&
          p.ambient_scale == n55.ambient_scale && p.ecu == 0x12, "the installer's default line");
    check(parseProfile("1a 5000 1 5001 0.5", p) && p.ecu == 0x1A && p.live == 0x5000 && p.live_scale == kHpaUnit &&
          p.ambient_scale == kHpaUnit / 2, "another control unit");
    const char* bad[] = {"", "12 4205 0.078125 4201", "12 4205 0.078125 4201 0.0390625 9", "12 4205 0 4201 0.1",
                         "12 4205 0.12345678 4201 0.1", "12 4205 101 4201 0.1", "12 4205 0.1 4205 0.1",
                         "0 4205 0.1 4201 0.1", "112 4205 0.1 4201 0.1", "12 x205 0.1 4201 0.1", "12 4205 -1 4201 0.1",
                         "12 4205 1. 4201 0.1", "12 0x42 0.1 4201 0.1", 0};
    for (unsigned i = 0; bad[i]; ++i) {
        Profile untouched;
        check(!parseProfile(bad[i], untouched) && untouched.live == kLive, bad[i]);
    }
    check(loadProfile("/nonexistent/dids") && profile().live == kLive, "no file keeps the defaults");
    check(millibar(0x5A00, 0x6400) == 800 && millibar(0x2300, 0x6400) == -300, "default arithmetic");
    check(recordUnits(kLive, 0x5A00) == 0x5A00 && recordUnits(kAmbient, 0x6400) == 0x6400,
          "N55 record keeps raw values");
    check(parseProfile("1a 5000 1 5001 0.5", profile()), "switch to another profile");
    check(millibar(2000, 1800) == 1100 && plausible(0x5001, 1800) && !plausible(0x5001, 2300),
          "scales and ranges follow the profile");
    check(request(profile().ecu, profile().live) == request(0x1A, 0x5000), "requests use the profile");
    const int page_mbar = ((2 * (int)recordUnits(0x5000, 2000) - (int)recordUnits(0x5001, 1800)) * 10) / 256;
    check(recordUnits(0x5000, 2000) == 25600 && recordUnits(0x5001, 1800) == 23040 && page_mbar == 1100,
          "the page's N55 formula gives the same boost from the record");
    return reader_test::finish();
}
