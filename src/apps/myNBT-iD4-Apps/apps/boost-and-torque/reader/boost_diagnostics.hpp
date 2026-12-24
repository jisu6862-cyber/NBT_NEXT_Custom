// SPDX-License-Identifier: GPL-3.0-only
// diagnostic request, reply decoding and pressure arithmetic
#ifndef APPS_BOOST_AND_TORQUE_READER_BOOST_DIAGNOSTICS_HPP
#define APPS_BOOST_AND_TORQUE_READER_BOOST_DIAGNOSTICS_HPP

#include "apps/boost-and-torque/reader/engine_profile.hpp"
#include <stddef.h>
#include <stdint.h>
#include <vector>

namespace boost {

enum Status { kWaiting, kValue, kPending, kNegative, kHeadUnit, kImplausible, kTimeout, kLink, kNoWant, kSendBlocked };

struct Reply {
    Status status;
    unsigned sender, target, op, ecu, raw, reason, dst, tag;
    unsigned char header[2], uds[5];
    long long at_ms, took_ms;

    explicit Reply(Status status = kWaiting)
        : status(status), sender(0), target(0), op(0), ecu(0), raw(0), reason(0), dst(0), tag(0),
          header(), uds(), at_ms(0), took_ms(0) {}
};

inline std::vector<uint8_t> request(uint8_t ecu, uint16_t did) {
    const uint8_t bytes[] = {0x63, 0xF0, 0x31, 0x01, 0x0F, 0x0B, ecu, 0, 3,
                             0x22, (uint8_t)(did >> 8), (uint8_t)did};
    return std::vector<uint8_t>(bytes, bytes + sizeof(bytes));
}

inline unsigned be16(const uint8_t* p) { return (p[0] << 8) | p[1]; }

inline bool plausible(unsigned did, unsigned raw) {
    const long long hpa = pressure(did, raw);
    if (did == profile().ambient) return hpa >= 500 * kHpaUnit && hpa <= 1100 * kHpaUnit;
    if (did == profile().live) return hpa >= 200 * kHpaUnit && hpa <= 3500 * kHpaUnit;
    return true;
}

inline int millibar(unsigned live, unsigned ambient) {
    return (int)((pressure(profile().live, live) - pressure(profile().ambient, ambient)) / kHpaUnit);
}

inline Reply decode(unsigned op, unsigned sender, unsigned target, const uint8_t* p, size_t len,
                    unsigned ecu, unsigned did) {
    if (!target || sender != target || op != 0xC || !p || len < 5 || be16(p) != 0xF063) return Reply();
    Reply reply;
    reply.sender = sender;
    reply.target = target;
    reply.op = op;
    reply.header[0] = p[0];
    reply.header[1] = p[1];
    if (p[2] == 0x7F && p[3] == 0x31) {
        reply.status = p[4] == 0x78 ? kPending : kHeadUnit;
        reply.reason = p[4];
        return reply;
    }
    if (len < 9 || p[2] != 0x71 || p[3] != 1 || be16(p + 4) != 0x0F0B || p[6] != ecu) return Reply();
    const unsigned n = be16(p + 7);
    if (len - 9 != n) return Reply();
    const uint8_t* uds = p + 9;
    reply.ecu = p[6];
    if (n == 3 && uds[0] == 0x7F && uds[1] == 0x22) {
        reply.status = uds[2] == 0x78 ? kPending : kNegative;
        reply.reason = uds[2];
        return reply;
    }
    if (n != 5 || uds[0] != 0x62 || be16(uds + 1) != did) return Reply();
    reply.raw = be16(uds + 3);
    for (unsigned i = 0; i < n; ++i) reply.uds[i] = uds[i];
    reply.status = plausible(did, reply.raw) ? kValue : kImplausible;
    return reply;
}

}

#endif

