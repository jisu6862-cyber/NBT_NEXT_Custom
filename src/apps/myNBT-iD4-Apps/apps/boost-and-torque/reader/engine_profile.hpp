// SPDX-License-Identifier: GPL-3.0-only
// which control unit and DIDs give boost and their hPa per raw unit; the defaults are the N55's MEVD17.2
#ifndef APPS_BOOST_AND_TORQUE_READER_ENGINE_PROFILE_HPP
#define APPS_BOOST_AND_TORQUE_READER_ENGINE_PROFILE_HPP

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace boost {

enum { kAmbient = 0x4201, kLive = 0x4205, kEngine = 0x12 };

// a line "ECU LIVE_DID LIVE_SCALE AMBIENT_DID AMBIENT_SCALE", hex IDs and hPa per raw unit, written by the installer
const char kProfilePath[] = "/var/opt/hmi/data/rw/Plugins/BoostAndTorque/dids";

// pressures are kept in hPa times 10^7, so a scale has at most seven decimals
const long long kHpaUnit = 10000000LL;

struct Profile {
    unsigned ecu, live, ambient;
    long long live_scale, ambient_scale;

    Profile() : ecu(kEngine), live(kLive), ambient(kAmbient), live_scale(781250), ambient_scale(390625) {}
};

inline Profile& profile() {
    static Profile current;
    return current;
}

inline bool hexId(const char* text, unsigned max, unsigned& out) {
    if (!text || !*text || strlen(text) > 4) return false;
    for (const char* c = text; *c; ++c) {
        if (!strchr("0123456789abcdefABCDEF", *c)) return false;
    }
    out = (unsigned)strtoul(text, NULL, 16);
    return out && out <= max;
}

// "0.078125" becomes 781250; above zero and at most 100 hPa per raw unit
inline bool scale(const char* text, long long& out) {
    long long whole = 0, fraction = 0;
    int digits = -1;
    for (const char* c = text; c && *c; ++c) {
        if (*c == '.' && digits < 0) { digits = 0; continue; }
        if (*c < '0' || *c > '9' || digits == 7 || whole > 100) return false;
        if (digits < 0) whole = whole * 10 + (*c - '0');
        else { fraction = fraction * 10 + (*c - '0'); ++digits; }
    }
    if (!text || !*text || digits == 0) return false;
    for (int i = digits < 0 ? 0 : digits; i < 7; ++i) fraction *= 10;
    out = whole * kHpaUnit + fraction;
    return out > 0 && out <= 100 * kHpaUnit;
}

inline bool parseProfile(const char* line, Profile& out) {
    char copy[96], *fields[6];
    if (strlen(line) >= sizeof copy) return false;
    strcpy(copy, line);
    unsigned count = 0;
    for (char* field = strtok(copy, " \t\r\n"); field; field = strtok(NULL, " \t\r\n")) {
        if (count == 5) return false;
        fields[count++] = field;
    }
    Profile parsed;
    return count == 5 && hexId(fields[0], 0xFF, parsed.ecu) && hexId(fields[1], 0xFFFF, parsed.live) &&
           scale(fields[2], parsed.live_scale) && hexId(fields[3], 0xFFFF, parsed.ambient) &&
           scale(fields[4], parsed.ambient_scale) && parsed.live != parsed.ambient && (out = parsed, true);
}

// no file keeps the defaults; a file that does not parse stops the reader rather than show wrong boost
inline bool loadProfile(const char* path) {
    FILE* file = fopen(path, "r");
    if (!file) return errno == ENOENT;
    char line[96] = "";
    const bool read = fgets(line, sizeof line, file) != NULL;
    fclose(file);
    return read && parseProfile(line, profile());
}

inline long long pressure(unsigned did, unsigned raw) {
    return raw * (did == profile().live ? profile().live_scale : profile().ambient_scale);
}

// the page computes boost with the N55 scales, so the RAM record carries each pressure in those units
inline unsigned recordUnits(unsigned did, unsigned raw) {
    const long long n55 = did == profile().live ? Profile().live_scale : Profile().ambient_scale;
    const long long units = (pressure(did, raw) + n55 / 2) / n55;
    return units > 0xFFFF ? 0xFFFF : (unsigned)units;
}

}

#endif
