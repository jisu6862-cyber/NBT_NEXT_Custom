// SPDX-License-Identifier: GPL-3.0-only
// page runtime paths and logging
#ifndef APPS_BOOST_AND_TORQUE_PAGE_PAGE_RUNTIME_HPP
#define APPS_BOOST_AND_TORQUE_PAGE_PAGE_RUNTIME_HPP

#include "apps/boost-and-torque/ram_files.h"
#include "platform/idrive/page_runtime.hpp"
#include "apps/boost-and-torque/page/display_guard.hpp"

namespace page_runtime {
#ifndef BOOST_AND_TORQUE_DIR
#define BOOST_AND_TORQUE_DIR "/var/opt/hmi/data/rw/Plugins/BoostAndTorque"
#endif
const page_guard::Paths guard_paths = {
    BOOST_AND_TORQUE_DIR, BOOST_AND_TORQUE_DIR "/armed", BOOST_AND_TORQUE_DIR "/attempt",
    BOOST_AND_TORQUE_DIR "/attempt.tmp", BOOST_AND_TORQUE_DIR "/disabled", BOOST_AND_TORQUE_DIR "/disabled.tmp",
    RAM3_BOOST_PAGE_LOADED, "/fs/usb0/disable_aacp.txt", "/fs/usb1/disable_aacp.txt"
};
const char proven_path[] = BOOST_AND_TORQUE_DIR "/proven";
const char proven_tmp[] = BOOST_AND_TORQUE_DIR "/proven.tmp";
const char speed_path[] = BOOST_AND_TORQUE_DIR "/speed";
const char reader_path[] = BOOST_AND_TORQUE_DIR "/nbt_boost";
const DisplayPaths display_paths = {
    BOOST_AND_TORQUE_DIR, BOOST_AND_TORQUE_DIR "/drawing", BOOST_AND_TORQUE_DIR "/drawing.tmp",
    BOOST_AND_TORQUE_DIR "/displayed"
};
#undef BOOST_AND_TORQUE_DIR
inline bool stopped() { return !page_guard::absent(RAM3_BOOST_STOP); }
const char log_path[] = RAM3_BOOST_PAGE_LOG;
inline void log(const char* message) { log(log_path, message); }

inline bool proven() { return access(proven_path, F_OK) == 0; }

// An installation proves its start once, so a later short drive leaves no attempt behind.
inline bool allow() {
    const char* decision;
    const bool allowed = proven() ? page_guard::allow_proven(guard_paths, decision) :
                                    page_guard::allow(guard_paths, decision);
    log(decision);
    if (!allowed) return false;
    if (display_paths.allow(guard_paths)) return true;
    log("skip: first display interrupted");
    return false;
}

inline void prove() {
    // the proof comes before its attempt goes, so a power cut between the two leaves the proof
    if (!page_guard::mark(guard_paths.directory, proven_path, proven_tmp)) log("proof: mark write failed");
    log(page_guard::prove(guard_paths) ? "proof: attempt removed" : "proof: unlink failed");
}
}
#endif
