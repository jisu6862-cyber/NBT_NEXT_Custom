// SPDX-License-Identifier: GPL-3.0-only
// the torque sample from CDS, as the record line the dial values expect
#ifndef APPS_BOOST_AND_TORQUE_PAGE_TORQUE_SAMPLE_HPP
#define APPS_BOOST_AND_TORQUE_PAGE_TORQUE_SAMPLE_HPP

#include "apps/boost-and-torque/page/record_fields.hpp"
#include "apps/boost-and-torque/page/torque_parser.hpp"
#include <pthread.h>
#include <stdio.h>

namespace page_torque {
class Sample {
public:
    Sample() : seq_(0), sample_ms_(0), nm_(0) { pthread_mutex_init(&lock_, 0); }
    ~Sample() { pthread_mutex_destroy(&lock_); }

    template<class Char>
    unsigned long long accept(const Char* text, uint64_t sample_ms, int& nm) {
        if (!parseTorque(text, nm)) return 0;
        pthread_mutex_lock(&lock_);
        const unsigned long long seq = ++seq_;
        sample_ms_ = sample_ms;
        nm_ = nm;
        pthread_mutex_unlock(&lock_);
        return seq;
    }

    void line(page_values::Line& record) {
        pthread_mutex_lock(&lock_);
        record.size = 0;
        if (seq_) {
            const int length = snprintf(record.bytes, sizeof record.bytes, "%llu %llu %d\n",
                                        seq_, static_cast<unsigned long long>(sample_ms_), nm_);
            if (length > 0 && unsigned(length) < sizeof record.bytes) record.size = unsigned(length);
        }
        pthread_mutex_unlock(&lock_);
    }

    uint64_t stamp() {
        pthread_mutex_lock(&lock_);
        const uint64_t sample_ms = sample_ms_;
        pthread_mutex_unlock(&lock_);
        return sample_ms;
    }

    void clear() {
        pthread_mutex_lock(&lock_);
        seq_ = 0;
        sample_ms_ = 0;
        nm_ = 0;
        pthread_mutex_unlock(&lock_);
    }

private:
    Sample(const Sample&);
    Sample& operator=(const Sample&);
    pthread_mutex_t lock_;
    unsigned long long seq_;
    uint64_t sample_ms_;
    int nm_;
};
}
#endif
