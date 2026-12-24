// SPDX-License-Identifier: GPL-3.0-only
// cardiag (2026-12-18): what a page shares with its program (reader/cardiag.c): the want file the page rewrites every
// second while it is shown, the record the program writes, and the program's sign of life. Based on myNBT-iD4-Apps by
// Kamil Bugla (Kammelleon), https://github.com/Kammelleon
#ifndef APPS_CARDIAG_LINK_HPP
#define APPS_CARDIAG_LINK_HPP
#include "platform/sport-page/launch.hpp"
#include "platform/idrive/page_runtime.hpp"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

namespace cardiag {
class Link {
public:
    Link(const char* want, const char* record, const char* alive, const char* program)
        : want_(want), record_(record), alive_(alive), program_(program), number_(0), held_(0) { enter(0); }

    // the number goes on across visits: a program still running from the last visit sees every new ask as new
    void enter(uint64_t now) {
        strcpy(command_, "read");
        written_ = 0;
        entered_ = launched_ = now;
        launches_ = 0;
        read_ = 0;
        have_ = false;
        text_[0] = 0;
    }
    // a press: "read" or "clear"; the program acts on a new number. start_anyway: also when its sign of life is
    // recent, for a press while the page is not in front (the program stops within a second once the page is left,
    // emulator 12-18); one that still runs takes the number itself, the new one waits for the shared lock
    void ask(const char* command, uint64_t now, bool start_anyway = false) {
        snprintf(command_, sizeof command_, "%s", command);
        ++number_;
        written_ = 0;
        if (start_anyway || !running(now)) start(now);
    }
    // the press was taken (or is too old): the want file says "read" again, so a program started later repeats nothing
    void settle() { strcpy(command_, "read"); }
    unsigned number() const { return number_; }
    // the page's own window comes in front of it: the program goes on for up to 30 s (reader/cardiag.c want)
    void hold(uint64_t now) {
        strcpy(command_, "hold");
        write(now);
        held_ = now;
    }
    // back from that window: does the program of before still run? asked once per return
    bool resumed(uint64_t now) {
        const bool yes = held_ && now - held_ < 27000 && running(now);
        held_ = 0;
        return yes;
    }
    // every page tick: keeps the want file fresh, reads the record now and then; true when the record changed
    bool tick(uint64_t now) {
        if (!written_ || now - written_ >= 1000) write(now);
        if (read_ && now - read_ < 300) return false;
        read_ = now;
        // the page starts the program once per visit; when it has gone quiet, start it again a few times. Before the
        // record is looked at (12-24): a record that stays the same is just what a program that is gone leaves
        if (!running(now) && now - entered_ > 15000 && now - launched_ > 15000 && launches_ < 4) start(now);
        char buffer[sizeof text_];
        const int fd = open(record_, O_RDONLY);
        int n = fd < 0 ? -1 : (int)::read(fd, buffer, sizeof buffer - 1);
        if (fd >= 0) close(fd);
        if (n < 0) n = 0;
        buffer[n] = 0;
        if (have_ && !strcmp(buffer, text_)) return false;
        memcpy(text_, buffer, (size_t)n + 1);
        have_ = n > 0;
        return true;
    }
    // the program wrote nothing for a while and was started as often as it may be
    bool stopped(uint64_t now) { return !running(now) && launches_ >= 4 && now - launched_ > 20000; }
    const char* text() const { return text_; }
    bool have() const { return have_; }

private:
    void write(uint64_t now) {
        char line[64], temp[96];
        const int n = snprintf(line, sizeof line, "%llu %s %u\n", (unsigned long long)now, command_, number_);
        snprintf(temp, sizeof temp, "%s.tmp", want_);
        const int fd = open(temp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) return;
        const bool ok = ::write(fd, line, n) == n;
        close(fd);
        if (ok && rename(temp, want_) == 0) written_ = now;
    }
    bool running(uint64_t now) {
        char b[32];
        const int fd = open(alive_, O_RDONLY);
        int n = fd < 0 ? -1 : (int)::read(fd, b, sizeof b - 1);
        if (fd >= 0) close(fd);
        if (n <= 0) return now - launched_ < 15000;
        b[n] = 0;
        unsigned long long at = 0;
        sscanf(b, "%llu", &at);
        return at <= now + 1000 && now - at < 15000;
    }
    void start(uint64_t now) {
        launched_ = now;
        ++launches_;
        sport_page::launch(program_);
    }

    const char *want_, *record_, *alive_, *program_;
    char command_[8];
    unsigned number_, launches_;
    uint64_t written_, entered_, launched_, read_, held_;
    bool have_;
    char text_[4096];   // 12-22: the nf-gauges record is about 2.5 KB
};
}
#endif
