// SPDX-License-Identifier: GPL-3.0-only
// the Boost screen: engine speed, road speed, torque and both temperatures on installed scales
#ifndef APPS_BOOST_SPORT_PAGE_BOOST_HPP
#define APPS_BOOST_SPORT_PAGE_BOOST_HPP
#include "apps/boost-sport/page/models.hpp"
#include "apps/boost-sport/page/scales.hpp"
#include "platform/sport-page/sport-page.hpp"

#ifndef SPORT_HOME
#define SPORT_HOME "/var/opt/hmi/data/rw/Plugins/BoostSport"
#endif

namespace sport_page {
class Boost : public Screen {
public:
    Boost() { scales_.select(8000, 600); }
    unsigned first() const { return Models::start; }
    unsigned count() const { return sizeof(Models().ids) / sizeof(unsigned); }
    void select(const SportData& data, unsigned* ids) {
        Models target;
        target.select(data, scales_);
        copy(target, ids);
    }
    void blank(unsigned* ids) { select(SportData(), ids); }
    void enter() { configure(); }

private:
    void configure() {
        const int fd = open(SPORT_HOME "/scales.cfg", O_RDONLY | O_NONBLOCK);
        unsigned rpm = 0, nm = 0;
        if (fd >= 0) {
            char text[33];
            struct stat st;
            const ssize_t n = fstat(fd, &st) == 0 && S_ISREG(st.st_mode) ? read(fd, text, sizeof text) : -1;
            close(fd);
            if (n > 0 && n == st.st_size && sport_config::parse(text, size_t(n), rpm, nm) && scales_.select(rpm, nm))
                return;
        }
        note("invalid or absent scales.cfg, using 8000 rpm 600 Nm");
        scales_.select(8000, 600);
    }
    Scales scales_;
};
}
#endif
