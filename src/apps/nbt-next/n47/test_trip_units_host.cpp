// PC test of the Trip and Fuel changes (iDrive's consumption unit, 50 L tank), built with myNBT + n47/ overlay in /w:
// g++ -std=c++03 -I/w -pthread test_trip_units_host.cpp
#include "apps/trip-and-fuel/page/trip.hpp"
#include <assert.h>
#include <stdio.h>

using namespace trip;

static unsigned model(const Values& v, const SportData& d, unsigned m) {
    Models x(v, d);
    return x.at(m);
}

int main() {
    SportData d = SportData();
    d.kmh = 90;
    d.valid = SPORT_KMH;
    Values v = Values();
    // 9.4 L/100 km at 90 km/h (myNBT's own sample counts)
    v.deliver(consumption, "{\"consumption\":65535}", 1000);
    v.deliver(consumption, "{\"consumption\":2349}", 2000);
    v.deliver(consumption, "{\"consumption\":4699}", 3000);

    // before any average: L/100 km, as before
    assert(shownUnit() == per100km);
    assert(v.counter.tenths(d, shownUnit()) == 94);
    assert(model(v, d, 31) == 55000 && model(v, d, 71) == 56000 && model(v, d, 36) == 55093);

    // iDrive set to km/L: average accepted in km/L, the rate converted, km/L backdrop and caption
    v.deliver(average, "{\"averageConsumption\":{\"averageConsumption1\":4093.0,\"averageConsumption2\":14.2,\"unit\":4}}", 3000);
    assert(shownUnit() == kmPerLitre && v.consumption10.stamp && v.consumption10.value == 142);
    const int kml = v.counter.tenths(d, shownUnit());
    printf("9.4 L/100 km -> %d.%d km/L\n", kml / 10, kml % 10);
    assert(kml == 106);   // 100 / 9.4 = 10.6
    assert(model(v, d, 31) == 56114 && model(v, d, 71) == 56124 && model(v, d, 36) == 56104);
    // bar: 10.6 of 40 km/L = 11 of 40 segments; the 14.2 average is longer, so all lit ones are blue
    assert(model(v, d, 69) == 56001 + 11);

    // mpg (UK) and (US)
    v.deliver(average, "{\"averageConsumption\":{\"averageConsumption2\":30.1,\"unit\":2}}", 3000);
    assert(shownUnit() == mpgUk && v.counter.tenths(d, mpgUk) == 301);   // 282.481 / 9.4 = 30.05
    assert(model(v, d, 31) == 56112 && model(v, d, 36) == 56102);
    v.deliver(average, "{\"averageConsumption\":{\"averageConsumption2\":25.0,\"unit\":3}}", 3000);
    assert(shownUnit() == mpgUs && v.counter.tenths(d, mpgUs) == 250);   // 235.215 / 9.4 = 25.02
    assert(model(v, d, 31) == 56113 && model(v, d, 71) == 56123);
    // an unknown code is refused and changes nothing
    v.deliver(average, "{\"averageConsumption\":{\"averageConsumption2\":8.0,\"unit\":5}}", 3000);
    assert(shownUnit() == mpgUs && !v.consumption10.stamp);

    // standing: L/h whatever the unit
    d.kmh = 4;
    assert(v.counter.tenths(d, kmPerLitre) == 85 && model(v, d, 36) == 55094);
    d.kmh = 90;

    // coasting (nothing burnt) in km/L: the top value, not a dash
    Counter c = Counter();
    c.push("{\"consumption\":100}", 1000);
    c.push("{\"consumption\":100}", 2000);
    c.push("{\"consumption\":100}", 3000);
    assert(c.tenths(d, kmPerLitre) == 999 && c.tenths(d, per100km) == 0);

    // back to L/100 km
    v.deliver(average, "{\"averageConsumption\":{\"averageConsumption2\":7.5,\"unit\":1}}", 3000);
    assert(shownUnit() == per100km && v.counter.tenths(d, per100km) == 94 && model(v, d, 31) == 55000);

    // tank: 50 L is full (40 segments), 25 L half, 46 L of 50 = 37
    v.deliver(fuel, "{\"fuel\":{\"range\":833,\"tanklevel\":50,\"reserve\":0}}", 3000);
    assert(model(v, d, 45) == 55097 + 40 && model(v, d, 70) == 56042 + 40);
    v.deliver(fuel, "{\"fuel\":{\"range\":400,\"tanklevel\":25,\"reserve\":0}}", 3000);
    assert(model(v, d, 45) == 55097 + 20);
    v.deliver(fuel, "{\"fuel\":{\"range\":800,\"tanklevel\":46,\"reserve\":0}}", 3000);
    assert(model(v, d, 45) == 55097 + 37);

    // the page updates 41 models from 31 on, within its 60
    sport_page::Trip screen;
    assert(screen.first() == 31 && screen.count() == 41 && screen.count() <= sport_page::max_images);
    puts("Trip and Fuel unit/tank test: all passed");
    return 0;
}
