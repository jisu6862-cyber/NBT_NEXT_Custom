// SPDX-License-Identifier: GPL-3.0-only
// exercise the page with a dispatcher that accepts immediate work only
#ifndef APPS_BOOST_AND_TORQUE_PAGE_TEST_REFRESH_HPP
#define APPS_BOOST_AND_TORQUE_PAGE_TEST_REFRESH_HPP
#include <assert.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <deque>
#define APPS_BOOST_AND_TORQUE_RAM_FILES_H
#define RAM3_BOOST_WANT "want"
#define RAM3_BOOST_RECORD "record"
#define RAM3_BOOST_STOP "stop"
#define RAM3_BOOST_PAGE_LOG "page.log"
#define RAM3_BOOST_PAGE_LOADED "loaded"
#define BOOST_AND_TORQUE_DIR "."
#define BOOST_PROOF_MS 80
#define RAM3_APPS_NOTICE "missing/notice"
#define BOOST_SUBSCRIBE_MS 10
#define APPS_BOOST_AND_TORQUE_PAGE_READER_PROCESS_HPP
namespace page_reader {
unsigned starts;
bool start() { ++starts; return true; }
}
#include "apps/boost-and-torque/page/page.cpp"
#include "apps/boost-and-torque/page/torque_subscription.cpp"
#include "apps/boost-and-torque/page/dial_refresh.cpp"

namespace bmw {
class IDispatcher {};
class Bundle {};
static FocusHandler handler;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static std::deque<Runnable*> queue;
static unsigned updates, subscriptions;

template<class T> BasicString<T>::BasicString(const T* text) : characters_(const_cast<T*>(text)) {}
template<class T> BasicString<T>::~BasicString() {}
Parcel::Parcel(bool value) : storage_() { storage_[0] = value; }
bool Parcel::readBool(bool& state) const { state = storage_[0] != 0; return true; }
ImageID::ImageID(unsigned) {}
PluginApp::PluginApp(IDispatcher&, BasicString<char>, const Bundle&, const Bundle&) {}
PluginApp::~PluginApp() {}
bool PluginApp::start() { return true; }
void PluginApp::stop() {}
void PluginApp::addHandler(unsigned state, unsigned, const FocusHandler& h) { if (state == 10) handler = h; }
void PluginApp::addHandler(unsigned, const FocusHandler&) {}
void PluginApp::triggerEvent(unsigned) {}
void PluginApp::triggerEvent(unsigned, const Parcel&) {}
void PluginApp::post(Runnable* task, unsigned delay_ms) {
    assert(!delay_ms);
    pthread_mutex_lock(&mutex);
    queue.push_back(task);
    pthread_mutex_unlock(&mutex);
}
bool PluginApp::updateModel(unsigned, const ImageID&) {
    assert(!page_guard::absent("drawing"));
    ++updates;
    return true;
}
bool PluginApp::updateModel(unsigned, const char*) { ++updates; return true; }
void PluginApp::cdsGetPropertyAsync(BasicString<char>&, const CdsDelegate&) {}
void PluginApp::cdsAddPropertyChangedEventHandler(BasicString<char>&, unsigned, const CdsDelegate&) {
    ++subscriptions;
}
void PluginApp::cdsRemovePropertyChangedEventHandler(BasicString<char>&) {}

static void focusPage(bool on) { assert(handler.function(handler.object, Parcel(on))); }
static Runnable* nextTask() {
    pthread_mutex_lock(&mutex);
    Runnable* task = queue.empty() ? 0 : queue.front();
    if (task) queue.pop_front();
    pthread_mutex_unlock(&mutex);
    return task;
}
static void dispatch() {
    for (unsigned i = 0; i < 200; ++i) {
        Runnable* task = nextTask();
        if (task) return task->run();
        usleep(10000);
    }
    assert(false);
}
static void testRefresh() {
    char scratch[] = "/tmp/boost-refresh-XXXXXX";
    const int cwd = open(".", O_RDONLY);
    assert(cwd >= 0 && mkdtemp(scratch) && chdir(scratch) == 0);
    IDispatcher dispatcher;
    Bundle params;
    assert(mkdir("stop", 0700) == 0);
    assert(page_guard::mark(".", "armed", "armed.tmp"));
    PluginApp* page = pluginAppInfo.create(dispatcher, "Boost", params, params);
    assert(page && page_guard::absent("stop"));
    dispatch();
    dispatch();
    assert(subscriptions == 1 && page_guard::absent("attempt") && !page_guard::absent("proven"));
    focusPage(true);
    dispatch();
    assert(updates == 6 && page_reader::starts == 1);
    assert(unlink("want") == 0);
    dispatch();
    assert(!page_guard::absent("want"));
    focusPage(false);
    assert(page_guard::absent("drawing") && page_guard::absent("want"));
    usleep(250000);
    assert(!nextTask());
    focusPage(true);
    dispatch();
    assert(updates == 12);
    assert(mkdir("stop", 0700) == 0);
    dispatch();
    assert(page_guard::absent("want"));
    focusPage(false);
    focusPage(true);
    assert(!nextTask() && page_reader::starts == 2);
    pluginAppInfo.destroy(page);
    // a proven page leaves no attempt that a short drive could strand
    assert(unlink("loaded") == 0 && rename("drawing", "kept") == 0);
    PluginApp* later = pluginAppInfo.create(dispatcher, "Boost", params, params);
    assert(later && page_guard::absent("attempt"));
    pluginAppInfo.destroy(later);
    assert(unlink("loaded") == 0 && rename("kept", "drawing") == 0);
    assert(!pluginAppInfo.create(dispatcher, "Boost", params, params));
    assert(!page_guard::absent("disabled"));
    const char* files[] = {"drawing", "armed", "loaded", "proven", "disabled", "page.log"};
    for (unsigned i = 0; i < sizeof files / sizeof files[0]; ++i) assert(unlink(files[i]) == 0);
    assert(fchdir(cwd) == 0 && close(cwd) == 0 && rmdir(scratch) == 0);
}
}
#endif
