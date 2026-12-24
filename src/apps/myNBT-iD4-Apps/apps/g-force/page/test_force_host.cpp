// SPDX-License-Identifier: GPL-3.0-only
// simulated CDS callbacks, directional memory and display boundaries
#define SPORT_DME_FALLBACK 1
#include "platform/sport-page/test_hmi_host.hpp"
#include "apps/g-force/page/force.hpp"
namespace page_runtime {
static uint64_t simulated_ms = 1000;
static uint64_t testTime() { return simulated_ms; }
}
#define now_ms testTime
#include "platform/sport-page/page.cpp"
#include "platform/sport-page/visit.cpp"
#include "platform/sport-page/subscriptions.cpp"
#include "platform/sport-page/tick.cpp"
#undef now_ms

TEST_SPORT_FILES("force.so", "G_FORCE");
using namespace sport_page;
using page_runtime::simulated_ms;

static Meter shown(Force& screen, uint64_t ms = 100) {
    Meter view;
    screen.expire(ms);
    screen.select(SportData(), view.ids);
    return view;
}

static void axes() {
    Force screen;
    Meter blank;
    screen.blank(blank.ids);
    Meter view = shown(screen);
    assert(!memcmp(view.ids, blank.ids, sizeof view.ids));
    assert(view.at(210) == 55169 && view.at(215) == 55169 && view.at(220) == 55182);
    screen.deliver(0, "{\"acceleration\":{\"lateral\":4.12,\"longitudinal\":-1.77}}", 100);
    view = shown(screen, 1600);
    assert(view.at(201) == 55001 && view.at(202) == 55029 && view.at(203) == 55043 && view.at(204) == 55067);
    assert(view.at(207) == 55159 && view.at(208) == 55171 && view.at(209) == 55163 && view.at(210) == 55161);
    assert(view.at(211) == 55200 && view.at(216) == 55203 && view.at(224) == 55174 && view.at(232) == 55180);
    view = shown(screen, 1601);
    assert(view.at(210) == 55169 && view.at(215) == 55169 && view.at(202) == 55022 && view.at(204) == 55064);
    screen.deliver(0, "{\"acceleration\":{\"lateral\":-19.614,\"longitudinal\":9.807}}", 100);
    view = shown(screen);
    assert(view.at(201) == 55021 && view.at(203) == 55060 && view.at(211) == 55199 && view.at(216) == 55204);
    assert(view.at(217) == 55187 && view.at(225) == 55186);
    screen.deliver(0, "{\"acceleration\":{\"lateral\":19.615,\"longitudinal\":-19.615}}", 100);
    view = shown(screen);
    assert(view.at(210) == 55169 && view.at(215) == 55169 && view.at(224) == 55174 && view.at(232) == 55180);
    screen.deliver(0, "{\"acceleration\":{\"lateral\":0.19,\"longitudinal\":0}}", 100);
    assert(shown(screen).at(211) == 55201 && shown(screen).at(216) == 55205);
    screen.deliver(0, "{\"acceleration\":{\"lateral\":null,\"longitudinal\":1}}", 100);
    assert(shown(screen).at(210) == 55169 && shown(screen).at(215) == 55159);
    screen.enter();
    view = shown(screen);
    assert(view.at(215) == 55169 && view.at(217) == 55187 && view.at(225) == 55186);
    assert(view.at(224) == 55174 && view.at(232) == 55180);
}

static void controls() {
    Force screen;
    screen.deliver(1, "{\"acceleratorPedal\":{\"position\":100,\"ecoPosition\":3}}", 100);
    screen.deliver(2, "{\"steeringWheel\":{\"angle\":-35.5,\"speed\":7,\"error\":0}}", 100);
    screen.deliver(3, "{\"brakeContact\":-2}", 100);
    Meter view = shown(screen, 1600);
    assert(view.at(233) == 55147 && view.at(234) == 55147 && view.at(235) == 55148 && view.at(205) == 55115);
    assert(view.at(236) == 55153 && view.at(237) == 55150 && view.at(238) == 55158);
    // the car counts degrees to the left
    assert(view.at(239) == 55208 && view.at(206) == 55134 && view.at(240) == 55211);
    view = shown(screen, 1601);
    assert(view.at(233) == 55157 && view.at(236) == 55157 && view.at(240) == 55209);
    assert(view.at(205) == 55085 && view.at(206) == 55131 && view.at(239) == 55206);
    screen.deliver(2, "{\"steeringWheel\":{\"angle\":999,\"error\":0}}", 100);
    assert(shown(screen).at(206) == 55116 && shown(screen).at(239) == 55207);
    screen.deliver(1, "{\"acceleratorPedal\":{\"position\":45}}", 100);
    screen.deliver(3, "{\"brakeContact\":0}", 100);
    assert(shown(screen).at(205) == 55099 && shown(screen).at(240) == 55210);
    const char* wheel[] = {"{\"steeringWheel\":{\"angle\":1,\"error\":1}}", "{\"steeringWheel\":{\"angle\":1}}",
                           "{\"steeringWheel\":{\"angle\":-1000,\"error\":0}}", 0};
    for (unsigned i = 0; i < 4; ++i) {
        screen.deliver(2, wheel[i], 100);
        assert(shown(screen).at(236) == 55157 && shown(screen).at(206) == 55131);
    }
    const char* bad[] = {"-1", "101", "1.5", "null"};
    for (unsigned i = 0; i < 4; ++i) {
        char text[80];
        snprintf(text, sizeof text, "{\"acceleratorPedal\":{\"position\":%s}}", bad[i]);
        screen.deliver(1, text, 100);
        assert(shown(screen).at(233) == 55157);
    }
    screen.deliver(3, "{\"brakeContact\":2147483648}", 100);
    assert(shown(screen).at(240) == 55209);
    screen.deliver(3, "{\"brakeContact\":0.5}", 100);
    assert(shown(screen).at(240) == 55209);
}

static unsigned logged() {
    FILE* f = fopen(files.page_log, "r");
    unsigned lines = 0;
    for (int c; f && (c = fgetc(f)) != EOF;) lines += c == '\n';
    if (f) fclose(f);
    return lines;
}

static void evidence() {
    Force screen;
    const unsigned before = logged();
    screen.deliver(0, "{\"acceleration\":{\"lateral\":0.2,\"longitudinal\":0}}", 100);
    assert(logged() == before);
    screen.deliver(0, "{\"acceleration\":{\"lateral\":4.12,\"longitudinal\":0}}", 200);
    screen.deliver(0, "{\"acceleration\":{\"lateral\":4.2,\"longitudinal\":0}}", 300);
    assert(logged() == before + 1);
    screen.deliver(1, "{\"acceleratorPedal\":{\"position\":100}}", 400);
    screen.deliver(3, "{\"brakeContact\":1}", 500);
    screen.deliver(3, "{\"brakeContact\":1}", 600);
    assert(logged() == before + 3);
    for (unsigned i = 0; i < 14; ++i) screen.deliver(1, "{\"acceleratorPedal\":{\"position\":101}}", 700 + i);
    assert(logged() == before + 13);
}

static void lifecycle() {
    Force screen;
    bmw::IDispatcher dispatcher;
    bmw::Bundle bundle;
    library("force");
    Page page(dispatcher, "test", bundle, bundle, screen);
    simulated_ms += 3100;
    bmw::setFocus(true);
    bmw::dispatch();
    assert(!screen.readings() && !screen.feed(4) && bmw::subscriptions == 4);
    for (unsigned i = 0; i < 4; ++i) {
        assert(bmw::properties[i].interval_ms == 100 && screen.feed(i)->quiet_ms == 500 && screen.feed(i)->log_text);
        assert(!strcmp(bmw::properties[i].name, screen.feed(i)->property));
    }
    simulated_ms += 2500;
    bmw::dispatch();
    assert(!readers && !bmw::calls && !present(files.want));
    page.close();
}

int main() {
    char dir[] = "force-XXXXXX";
    assert(mkdtemp(dir) && !chdir(dir));
    axes();
    controls();
    evidence();
    lifecycle();
    puts("G-Force feeds, peaks, models, log evidence and reader isolation passed");
}
