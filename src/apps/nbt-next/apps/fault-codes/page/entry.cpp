// SPDX-License-Identifier: GPL-3.0-only
// cardiag Fault codes page (2026-12-18): the Sport page with the Fault codes screen and its files
#include "apps/fault-codes/page/codes.hpp"

const sport_page::Files sport_page::files = SPORT_PAGE_FILES(CODES_HOME, "libFaultCodes.so", RAM3_CODES_WANT,
    RAM3_CODES_DID, RAM3_CODES_LOADED, RAM3_CODES_PAGE_LOG, RAM3_CODES_READER_LOG, "FAULT_CODES");

extern "C" {
__attribute__((visibility("default"))) sport_page::Descriptor pluginAppInfo =
    {1, 1, "FaultCodes", "NBT-Project", sport_page::create<sport_page::Codes>, sport_page::destroy};
}
