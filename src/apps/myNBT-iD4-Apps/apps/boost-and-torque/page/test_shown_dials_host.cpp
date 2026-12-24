// SPDX-License-Identifier: GPL-3.0-only
// exercise shown values, update retries and reader starts
#include "apps/boost-and-torque/page/reader_start_policy.hpp"
#include "apps/boost-and-torque/page/display_guard.hpp"
#include <stdlib.h>
#include "apps/boost-and-torque/page/shown_dials.hpp"
#include "apps/boost-and-torque/page/test_record_helpers.hpp"

namespace {
using namespace page_test;

void changes() {
    const Display before = display(boost_sample, torque_sample);
    const Display after = display("2 50000 19712 50000 25600\n", "3 50000 387\n");
    expect(after.dials[boost], 55011, "0.54");
    Shown shown;
    Changes changed = shown.compare(before);
    assert(changed.images[boost] && changed.texts[boost]);
    assert(changed.images[torque] && changed.texts[torque]);
    shown.accept(before, changed);
    changed = shown.compare(after);
    assert(!changed.images[boost] && changed.texts[boost]);
    assert(!changed.images[torque] && !changed.texts[torque]);
    const Display stale = display(boost_sample, "2 47999 387\n");
    expect(stale.dials[torque], 55000, "--");
    changed = shown.compare(stale);
    assert(!changed.images[boost] && !changed.texts[boost]);
    assert(changed.images[torque] && changed.texts[torque]);
    changed.texts[torque] = false;
    shown.accept(stale, changed);
    assert(strcmp(shown.text(torque), "387") == 0);
    changed = shown.compare(stale);
    assert(!changed.images[torque] && changed.texts[torque]);
    shown.accept(stale, changed);
    assert(strcmp(shown.text(torque), "--") == 0);
    changed = shown.compare(stale);
    assert(!changed.images[torque] && !changed.texts[torque]);
    changed = shown.compare(before);
    assert(!changed.images[boost] && !changed.texts[boost]);
    assert(changed.images[torque] && changed.texts[torque]);
    const Display boost_stale = display("1 47999 19584 50000 25600\n", torque_sample);
    shown.accept(before, changed);
    changed = shown.compare(boost_stale);
    assert(changed.images[boost] && changed.texts[boost]);
    assert(!changed.images[torque] && !changed.texts[torque]);
}

void retries() {
    const Display live = display(boost_sample, torque_sample);
    const Display stale = display("1 47999 19584 50000 25600\n", torque_sample);
    Retries retries;
    Shown shown;
    shown.accept(live, shown.compare(live));
    Changes delivered = Changes();
    unsigned unconfirmed = 0;
    for (unsigned tick = 0; tick < 9; ++tick) {
        const Changes due = retries.due(stale, shown.compare(stale));
        assert(due.images[boost] && due.texts[boost]);
        retries.record(due, delivered, unconfirmed);
        shown.accept(stale, delivered);
    }
    assert(unconfirmed == 2 && strcmp(shown.text(boost), "--") != 0);
    for (unsigned tick = 0; tick < 8; ++tick) {
        const Changes due = retries.due(stale, shown.compare(stale));
        assert(!due.images[boost] && !due.texts[boost]);
        retries.record(due, delivered, unconfirmed);
    }
    Changes due = retries.due(stale, shown.compare(stale));
    assert(due.images[boost] && due.texts[boost]);
    delivered.texts[boost] = true;
    retries.record(due, delivered, unconfirmed);
    shown.accept(stale, delivered);
    assert(strcmp(shown.text(boost), "--") == 0 && unconfirmed == 3);
    assert(!retries.due(stale, shown.compare(stale)).images[boost]);
    const Display other = display("2 50000 23040 50000 25600\n", torque_sample);
    due = retries.due(other, shown.compare(other));
    assert(due.images[boost] && due.texts[boost]);
}

void first_display() {
    char scratch[] = "/tmp/boost-draw-XXXXXX";
    const int cwd = open(".", O_RDONLY);
    assert(cwd >= 0 && mkdtemp(scratch) && chdir(scratch) == 0);
    const page_runtime::DisplayPaths paths = {".", "active", "active.tmp", "displayed"};
    page_runtime::DisplayGuard trial(paths);
    assert(trial.begin());
    trial.leave();
    assert(!page_guard::absent(paths.drawing));
    trial.finish(false, true, 1);
    assert(page_guard::absent(paths.drawing));
    assert(trial.begin());
    trial.finish(true, false, 100);
    assert(trial.begin());
    trial.finish(true, true, 30000);
    assert(trial.begin());
    trial.finish(true, true, 49999);
    assert(page_guard::absent(paths.displayed));
    assert(trial.begin());
    trial.finish(true, true, 50000);
    assert(!page_guard::absent(paths.displayed));
    page_runtime::DisplayGuard proven(paths);
    assert(proven.begin() && page_guard::absent(paths.drawing));
    assert(unlink(paths.displayed) == 0);
    assert(fchdir(cwd) == 0 && close(cwd) == 0 && rmdir(scratch) == 0);
}

void reader_start() {
    ReaderStart reader;
    assert(reader.due(false, 1000) && !reader.due(false, 5999) && reader.due(false, 6000));
    assert(!reader.due(false, 15999) && reader.due(false, 16000));
    // a value resets the pause; the reader is started again five seconds after the value went away
    assert(!reader.due(true, 20000) && !reader.due(false, 24999) && reader.due(false, 25000));
    assert(!reader.due(false, 29999) && reader.due(false, 30000));
    // the pause stops growing at 80 seconds
    uint64_t now = 30000;
    unsigned starts = 0;
    for (; now < 30000 + 600000; now += 250) starts += reader.due(false, now);
    assert(starts == 9);
    reader.focus();
    assert(reader.due(false, now));
}
}

int main() {
    first_display();
    reader_start();
    retries();
    changes();
    puts("ALL OK");
}
