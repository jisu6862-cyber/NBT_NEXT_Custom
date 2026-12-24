// SPDX-License-Identifier: GPL-3.0-only
// what the page shows and how often a failed update is retried
#ifndef APPS_BOOST_AND_TORQUE_PAGE_SHOWN_DIALS_HPP
#define APPS_BOOST_AND_TORQUE_PAGE_SHOWN_DIALS_HPP

#include "apps/boost-and-torque/page/dial_values.hpp"
#include <string.h>

namespace page_values {
class Retries {
    struct Model {
        unsigned failures, skip;
        bool due(bool same) {
            if (!same) failures = skip = 0;
            if (!skip) return true;
            --skip;
            return false;
        }
        void record(bool attempted, bool delivered, unsigned& unconfirmed) {
            if (delivered) failures = 0;
            else if (attempted && ++failures > 8) {
                failures = skip = 8;
                ++unconfirmed;
            }
        }
    };
public:
    Retries() : images_(), texts_(), wanted_() {}

    Changes due(const Display& wanted, Changes changed) {
        for (unsigned i = 0; i < dial_count; ++i) {
            const Dial& d = wanted.dials[i];
            if (!images_[i].due(d.image == wanted_.dials[i].image)) changed.images[i] = false;
            if (!texts_[i].due(strcmp(d.text, wanted_.dials[i].text) == 0)) changed.texts[i] = false;
        }
        wanted_ = wanted;
        return changed;
    }

    void record(const Changes& changed, const Changes& delivered, unsigned& unconfirmed) {
        for (unsigned i = 0; i < dial_count; ++i) {
            images_[i].record(changed.images[i], delivered.images[i], unconfirmed);
            texts_[i].record(changed.texts[i], delivered.texts[i], unconfirmed);
        }
    }
private:
    Model images_[dial_count], texts_[dial_count];
    Display wanted_;
};

class Shown {
public:
    Shown() : display_(), valid_() {}

    Changes compare(const Display& current) const {
        Changes changed;
        for (unsigned i = 0; i < dial_count; ++i) {
            changed.images[i] = !valid_.images[i] || current.dials[i].image != display_.dials[i].image;
            changed.texts[i] = !valid_.texts[i] || strcmp(current.dials[i].text, display_.dials[i].text) != 0;
        }
        return changed;
    }

    bool complete(const Display& current) const {
        const Changes missing = compare(current);
        for (unsigned i = 0; i < dial_count; ++i)
            if (missing.images[i] || missing.texts[i]) return false;
        return true;
    }

    void accept(const Display& current, const Changes& delivered) {
        for (unsigned i = 0; i < dial_count; ++i) {
            if (delivered.images[i]) {
                display_.dials[i].image = current.dials[i].image;
                valid_.images[i] = true;
            }
            if (delivered.texts[i]) {
                memcpy(display_.dials[i].text, current.dials[i].text, sizeof display_.dials[i].text);
                valid_.texts[i] = true;
            }
        }
    }

    const char* text(DialId dial) const { return valid_.texts[dial] ? display_.dials[dial].text : "?"; }

private:
    Display display_;
    Changes valid_;
};

}
#endif
