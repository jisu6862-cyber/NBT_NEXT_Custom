// PC test of the N47 (F303) change to Boost and Torque's reader: g++ -I/d/n47 test_n47_host.cpp && ./a.out
#include "apps/boost-and-torque/reader/boost_diagnostics.hpp"
#include <assert.h>
#include <stdio.h>

using namespace boost;

static std::vector<uint8_t> frame(const uint8_t* uds, unsigned n) {
    const uint8_t head[] = {0xF0, 0x63, 0x71, 0x01, 0x0F, 0x0B, 0x12, 0, (uint8_t)n};
    std::vector<uint8_t> f(head, head + 9);
    f.insert(f.end(), uds, uds + n);
    return f;
}

static Reply answer(unsigned did, const uint8_t* uds, unsigned n) {
    const std::vector<uint8_t> f = frame(uds, n);
    return decode(0xC, 0x0100, 0x0100, &f[0], f.size(), 0x12, did);
}

static bool same(const std::vector<uint8_t>& got, const uint8_t* want, unsigned n) {
    if (got.size() != 9 + n || got[6] != 0x12 || got[7] != 0 || got[8] != n) return false;
    for (unsigned i = 0; i < n; ++i) if (got[9 + i] != want[i]) return false;
    return true;
}

int main() {
    // myNBT's N55 line still works as before
    assert(parseProfile("12 4205 0.078125 4201 0.0390625\n", profile()));
    assert(!profile().dynamic);
    const uint8_t n55[] = {0x22, 0x42, 0x05};
    assert(same(request(0x12, 0x4205), n55, 3));
    const uint8_t r55[] = {0x62, 0x42, 0x05, 0x6E, 0x00};
    assert(answer(0x4205, r55, 5).status == kValue && answer(0x4205, r55, 5).raw == 0x6E00);

    // bad lines
    assert(!parseProfile("12 4841 0.091554 4CF0 0.030518 F304\n", profile()));
    assert(!parseProfile("12 4841 0.091554 4CF0 0.030518 F303 x\n", profile()));

    // the N47 line
    assert(parseProfile("12 4841 0.091554 4CF0 0.030518 F303\n", profile()));
    assert(profile().dynamic && profile().live == 0x4841 && profile().ambient == 0x4CF0);
    const uint8_t clear[] = {0x2C, 0x03, 0xF3, 0x03};
    const uint8_t define[] = {0x2C, 0x01, 0xF3, 0x03, 0x48, 0x41, 0x01, 0x02, 0x4C, 0xF0, 0x01, 0x02};
    const uint8_t read[] = {0x22, 0xF3, 0x03};
    assert(same(request(0x12, kDynClear), clear, 4));
    assert(same(request(0x12, kDynDefine), define, 12));
    assert(same(request(0x12, 0x4841), read, 3));
    assert(same(request(0x12, 0x4CF0), read, 3));

    // define steps
    const uint8_t ok1[] = {0x6C, 0x01, 0xF3, 0x03}, ok3[] = {0x6C, 0x03, 0xF3, 0x03};
    const uint8_t no2c[] = {0x7F, 0x2C, 0x31}, wait2c[] = {0x7F, 0x2C, 0x78}, no22[] = {0x7F, 0x22, 0x31};
    assert(answer(kDynClear, ok3, 4).status == kValue);
    assert(answer(kDynClear, no2c, 3).status == kValue);      // nothing was there to clear
    assert(answer(kDynDefine, ok1, 4).status == kValue);
    assert(answer(kDynDefine, ok3, 4).status == kWaiting);    // not this step's answer
    assert(answer(kDynDefine, no2c, 3).status == kNegative && answer(kDynDefine, no2c, 3).reason == 0x31);
    assert(answer(kDynDefine, wait2c, 3).status == kPending);

    // reads: 2200 hPa charge air (raw 24029 = 5DDD), 1013 hPa outside (raw 33194 = 81AA)
    const uint8_t r47[] = {0x62, 0xF3, 0x03, 0x5D, 0xDD, 0x81, 0xAA};
    const Reply live = answer(0x4841, r47, 7), ambient = answer(0x4CF0, r47, 7);
    assert(live.status == kValue && live.raw == 0x5DDD);
    assert(ambient.status == kValue && ambient.raw == 0x81AA);
    const int mbar = millibar(live.raw, ambient.raw);
    printf("boost %d mbar, record units %u / %u\n", mbar, recordUnits(0x4841, live.raw), recordUnits(0x4CF0, ambient.raw));
    assert(mbar >= 1185 && mbar <= 1188);
    // the page computes with the N55 scales: its record must give the same boost
    const long long page = (long long)recordUnits(0x4841, live.raw) * 781250 - (long long)recordUnits(0x4CF0, ambient.raw) * 390625;
    assert(page / kHpaUnit >= 1185 && page / kHpaUnit <= 1188);
    assert(answer(0x4841, no22, 3).status == kNegative);      // F303 forgotten: the reader stops, the page restarts it
    const uint8_t wrong[] = {0x62, 0x48, 0x41, 0x5D, 0xDD};
    assert(answer(0x4841, wrong, 5).status == kWaiting);
    const uint8_t silly[] = {0x62, 0xF3, 0x03, 0x00, 0x10, 0x81, 0xAA};  // 1.5 hPa charge air: implausible
    assert(answer(0x4841, silly, 7).status == kImplausible);
    puts("N47 reader test: all passed");
    return 0;
}
