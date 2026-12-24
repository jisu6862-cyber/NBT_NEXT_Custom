// SPDX-License-Identifier: GPL-3.0-only
// the G-Force plugin: the Sport page with the G-Force screen and its files
#include "apps/g-force/page/force.hpp"
#include "apps/g-force/ram_files.h"

#define G_FORCE_HOME "/var/opt/hmi/data/rw/Plugins/GForce"

const sport_page::Files sport_page::files = SPORT_PAGE_FILES(G_FORCE_HOME, "libGForce.so", RAM3_G_FORCE_WANT,
    RAM3_G_FORCE_DID, RAM3_G_FORCE_LOADED, RAM3_G_FORCE_PAGE_LOG, RAM3_G_FORCE_READER_LOG, "G_FORCE");

extern "C" {
__attribute__((visibility("default"))) sport_page::Descriptor pluginAppInfo =
    {1, 1, "GForce", "NBT-Project", sport_page::create<sport_page::Force>, sport_page::destroy};
}
