// SPDX-License-Identifier: GPL-3.0-only
// guarded lifecycle of the boost and torque page
#include "apps/boost-and-torque/page/page.hpp"
#include "apps/boost-and-torque/page/ram_records.hpp"
#include "apps/boost-and-torque/page/page_runtime.hpp"
#include <stdio.h>

namespace boost_and_torque {
namespace {
#ifndef BOOST_PROOF_MS
#define BOOST_PROOF_MS 120000
#endif
const unsigned proof_delay_ms = BOOST_PROOF_MS;

void say(const char* message) {
    page_runtime::log(message);
    printf("BOOST_AND_TORQUE %s\n", message);
    fflush(stdout);
}
}

Page::Page(bmw::IDispatcher& dispatcher, const char* name, const bmw::Bundle& params, const bmw::Bundle& cfg)
    : PluginApp(dispatcher, bmw::BasicString<char>(name), params, cfg), tick_(*this), proof_(*this),
      torque_subscription_(*this), timer_(wakeTick, this), proof_timer_(wakeProof, this), notice_(*this, say),
      drawing_(page_runtime::display_paths), generation_(0), created_ms_(page_runtime::now_ms()),
      visible_(false), pending_(false), closing_(false), refresh_(true),
      torque_subscribed_(false), torque_rejected_(0), torque_asked_ms_(0),
      period_ms_(page_values::normal_period_ms), rate_start_ms_(0), last_tick_ms_(0), rate_(), shown_(),
      retries_(), reader_() {
    pthread_mutex_init(&lock_, 0);
    pthread_mutex_init(&want_lock_, 0);
    pthread_mutex_init(&subscription_lock_, 0);
    bmw::FocusHandler handler = {this, focus};
    addHandler(10, 1, handler);
}

Page::~Page() {
    pthread_mutex_destroy(&subscription_lock_);
    pthread_mutex_destroy(&want_lock_);
    pthread_mutex_destroy(&lock_);
}

void Page::close() {
    pthread_mutex_lock(&subscription_lock_);
    pthread_mutex_lock(&want_lock_);
    pthread_mutex_lock(&lock_);
    closing_ = true;
    if (!page_runtime::stopped()) drawing_.leave();
    torque_sample_.clear();
    pthread_mutex_unlock(&lock_);
    page_files::clear_want();
    pthread_mutex_unlock(&want_lock_);
    unsubscribeTorque();
    pthread_mutex_unlock(&subscription_lock_);
    timer_.close();
    proof_timer_.close();
    notice_.close();
    stop();
}

bool Page::focus(void* object, const bmw::Parcel& parcel) {
    bool visible = false;
    if (!parcel.readBool(visible)) return false;
    static_cast<Page*>(object)->setVisible(visible);
    return true;
}

void Page::wakeTick(void* context, unsigned token) {
    Page& page = *static_cast<Page*>(context);
    pthread_mutex_lock(&page.lock_);
    const bool due = !page.closing_ && page.visible_ && token == page.generation_ && !page.pending_;
    if (due) page.pending_ = true;
    pthread_mutex_unlock(&page.lock_);
    if (due) page.post(&page.tick_, 0);
}

void Page::wakeProof(void* context, unsigned token) {
    Page& page = *static_cast<Page*>(context);
    if (!token) {
        page.post(&page.torque_subscription_, 0);
        page.postProof();
    } else page.post(&page.proof_, 0);
}

void Page::postProof() {
    const uint64_t elapsed = page_runtime::now_ms() - created_ms_;
    const unsigned delay_ms = elapsed < proof_delay_ms ? proof_delay_ms - unsigned(elapsed) : 0;
    if (!proof_timer_.arm(delay_ms, 1)) post(&proof_, delay_ms);
}

void Page::proveWhenDue() {
    if (page_runtime::stopped() || page_runtime::proven()) return;
    if (page_runtime::now_ms() - created_ms_ < proof_delay_ms) postProof();
    else page_runtime::prove();
}
}

namespace {
using boost_and_torque::Page;

bmw::PluginApp* create(bmw::IDispatcher& dispatcher, const char* name,
                       const bmw::Bundle& params, const bmw::Bundle& cfg) {
    const bool resume = page_runtime::stopped();
    if (!page_runtime::allow()) return 0;
    Page* page = new Page(dispatcher, name, params, cfg);
    if (!page->start()) {
        // kept, not deleted: after a refused start the dispatcher may still reach the object
        page_runtime::log("start failed");
        return 0;
    }
    if (resume && rmdir(RAM3_BOOST_STOP) != 0) {
        page->close();
        return 0;
    }
    printf("BOOST_AND_TORQUE ready\n");
    fflush(stdout);
    page->startTimers();
    return page;
}

void destroy(bmw::PluginApp* app) {
    // kept, not deleted: an interrupted stop may still let a tick reach the object after this
    static_cast<Page*>(app)->close();
}

struct Descriptor {
    unsigned short major, minor;
    const char* name;
    const char* vendor;
    bmw::PluginApp* (*create)(bmw::IDispatcher&, const char*, const bmw::Bundle&, const bmw::Bundle&);
    void (*destroy)(bmw::PluginApp*);
};
}

extern "C" {
__attribute__((visibility("default"))) Descriptor pluginAppInfo =
    {1, 1, "BoostAndTorque", "NBT-Project", create, destroy};
}
