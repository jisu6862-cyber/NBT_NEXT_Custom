// SPDX-License-Identifier: GPL-3.0-only
// engine.torque from CDS: subscription after start, sample kept for the torque dial
#include "apps/boost-and-torque/page/page.hpp"
#include "apps/boost-and-torque/page/page_runtime.hpp"

namespace boost_and_torque {
namespace {
const char torque_name[] = "engine.torque";
#ifndef BOOST_SUBSCRIBE_MS
#define BOOST_SUBSCRIBE_MS 3000
#endif
const unsigned torque_delay_ms = BOOST_SUBSCRIBE_MS;
const unsigned torque_interval_ms = 100;
// CDS sends no change event while the torque stays the same, so after this long the page asks for it
const unsigned torque_quiet_ms = 1000;

void logRaw(const char* label, const unsigned short* text) {
    char raw[128];
    unsigned size = 0;
    while (text && size < sizeof raw - 1 && text[size]) {
        raw[size] = text[size] < 0x80 ? static_cast<char>(text[size]) : '?';
        ++size;
    }
    raw[size] = '\0';
    char message[159];
    snprintf(message, sizeof message, "CDS engine.torque %s='%s'", label, raw);
    page_runtime::log(message);
}
}

void Page::startTimers() {
    if (!page_runtime::proven()) notice_.start();
    if (proof_timer_.arm(torque_delay_ms, 0)) return;
    post(&torque_subscription_, torque_delay_ms);
    postProof();
}

void Page::subscribeTorque() {
    // Serialize registration and removal without holding the callback lock.
    pthread_mutex_lock(&subscription_lock_);
    pthread_mutex_lock(&lock_);
    const bool subscribe = !closing_ && !torque_subscribed_;
    pthread_mutex_unlock(&lock_);
    if (subscribe) {
        bmw::BasicString<char> name(torque_name);
        bmw::CdsDelegate handler = {this, onTorque};
        cdsAddPropertyChangedEventHandler(name, torque_interval_ms, handler);
        torque_subscribed_ = true;
    }
    pthread_mutex_unlock(&subscription_lock_);
}

// a GET with the subscription's own delegate: the framework keeps one delegate per property and only overwrites it,
// so the subscription keeps working
void Page::askTorque(uint64_t now_ms) {
    pthread_mutex_lock(&subscription_lock_);
    const uint64_t sample_ms = torque_sample_.stamp();
    const uint64_t latest = sample_ms > torque_asked_ms_ ? sample_ms : torque_asked_ms_;
    if (torque_subscribed_ && now_ms && now_ms >= latest && now_ms - latest >= torque_quiet_ms) {
        torque_asked_ms_ = now_ms;
        bmw::BasicString<char> name(torque_name);
        bmw::CdsDelegate handler = {this, onTorque};
        cdsGetPropertyAsync(name, handler);
    }
    pthread_mutex_unlock(&subscription_lock_);
}

void Page::unsubscribeTorque() {
    if (torque_subscribed_) {
        bmw::BasicString<char> name(torque_name);
        cdsRemovePropertyChangedEventHandler(name);
        torque_subscribed_ = false;
    }
}

bool Page::onTorque(void* object, const bmw::BasicString<unsigned short>& value) {
    Page& page = *static_cast<Page*>(object);
    const uint64_t sample_ms = page_runtime::now_ms();
    pthread_mutex_lock(&page.lock_);
    if (!page.closing_) {
        const unsigned short* text = value.data();
        int nm;
        const unsigned long long seq = page.torque_sample_.accept(text, sample_ms, nm);
        if (seq == 1) {
            logRaw("raw", text);
        } else if (seq >= 2 && seq <= 41) {
            char message[48];
            snprintf(message, sizeof message, "CDS engine.torque %d", nm);
            page_runtime::log(message);
        } else if (!seq && page.torque_rejected_ < 3) {
            ++page.torque_rejected_;
            logRaw("rejected", text);
        }
    }
    pthread_mutex_unlock(&page.lock_);
    return true;
}
}
