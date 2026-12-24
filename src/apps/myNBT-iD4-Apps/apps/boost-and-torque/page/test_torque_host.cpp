// SPDX-License-Identifier: GPL-3.0-only
// torque parser, in-memory sample and its record line for the torque dial
#include "apps/boost-and-torque/page/test_record_helpers.hpp"
#include "apps/boost-and-torque/page/torque_sample.hpp"

namespace {
void checkParser() {
    const struct { const char* text; int nm; } valid[] = {
        {"{\"torque\":387}", 387},
        {"{\"torque\":-12}", -12},
        {" \t{ \"torque\" \r:\n -12 }\t", -12},
        {"{\"torque\":0}", 0},
        {"{\"torque\":-0}", 0},
        {"{\"torque\":2147483647}", INT_MAX},
        {"{\"torque\":-2147483648}", INT_MIN},
    };
    for (size_t i = 0; i < sizeof valid / sizeof valid[0]; ++i) {
        int nm = 1;
        assert(page_torque::parseTorque(valid[i].text, nm) && nm == valid[i].nm);
        unsigned short utf16[64];
        const size_t length = strlen(valid[i].text);
        for (size_t j = 0; j <= length; ++j) utf16[j] = valid[i].text[j];
        nm = 1;
        assert(page_torque::parseTorque(utf16, nm) && nm == valid[i].nm);
    }

    const char* const invalid[] = {
        0, "", "{}", "{\"other\":12}", "{\"torque\":}", "{\"torque\":-}", "{\"torque\":\"12\"}",
        "{\"torque\":+12}", "{\"torque\":012}", "{\"torque\":12.5}", "{\"torque\":1e2}",
        "{\"torque\":2147483648}", "{\"torque\":-2147483649}", "{\"torque\":9999999999999999999999999999}",
        "{\"torque\":12", "{\"torque\":12}junk", "{\"torque\":12,\"extra\":1}", "{\"torque\":12,\"torque\":13}",
    };
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        int nm = 42;
        assert(!page_torque::parseTorque(invalid[i], nm) && nm == 42);
    }
    const unsigned short non_ascii[] = {'{', '"', 't', 'o', 'r', 'q', 'u', 'e', '"', ':', 0xff11, '}', 0};
    int nm = 42;
    assert(!page_torque::parseTorque(non_ascii, nm) && nm == 42);
}

void checkSample() {
    using namespace page_test;
    page_torque::Sample sample;
    const Line boost_line = line(boost_sample);
    Line torque_line;

    sample.line(torque_line);
    assert(torque_line.size == 0);
    expect(select(boost_line, torque_line, now_ms).dials[torque], 55000, "--");

    int nm;
    assert(sample.accept("{\"torque\":387}", now_ms, nm) == 1 && nm == 387);
    sample.line(torque_line);
    assert(torque_line.size == strlen("1 50000 387\n"));
    assert(strcmp(torque_line.bytes, "1 50000 387\n") == 0);
    expect(select(boost_line, torque_line, now_ms).dials[torque], 55024, "387");

    assert(sample.accept("{\"torque\":387.0}", now_ms + 100, nm) == 0 && nm == 387);
    sample.line(torque_line);
    assert(strcmp(torque_line.bytes, "1 50000 387\n") == 0);
    expect(select(boost_line, torque_line, now_ms + 2000).dials[torque], 55024, "387");
    expect(select(boost_line, torque_line, now_ms + 2001).dials[torque], 55000, "--");

    const uint64_t max_ms = ~uint64_t(0);
    assert(sample.accept("{\"torque\":-2147483648}", max_ms, nm) == 2 && nm == INT_MIN);
    sample.line(torque_line);
    assert(strcmp(torque_line.bytes, "2 18446744073709551615 -2147483648\n") == 0);
    expect(select(boost_line, torque_line, max_ms).dials[torque], 55000, "-2147483648");

    sample.clear();
    sample.line(torque_line);
    assert(torque_line.size == 0);
    expect(select(boost_line, torque_line, max_ms).dials[torque], 55000, "--");
}
}

int main() {
    checkParser();
    checkSample();
    puts("ALL OK");
    return 0;
}
