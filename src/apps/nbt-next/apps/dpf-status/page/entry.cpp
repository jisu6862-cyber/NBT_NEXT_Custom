// SPDX-License-Identifier: GPL-3.0-only
// cardiag DPF page (2026-12-18): the Sport page with the DPF screen and its files
#include "apps/dpf-status/page/dpf.hpp"

const sport_page::Files sport_page::files = SPORT_PAGE_FILES(DPF_HOME, "libDpfStatus.so", RAM3_DPF_WANT,
    RAM3_DPF_DID, RAM3_DPF_LOADED, RAM3_DPF_PAGE_LOG, RAM3_DPF_READER_LOG, "DPF_STATUS");

extern "C" {
__attribute__((visibility("default"))) sport_page::Descriptor pluginAppInfo =
    {1, 1, "DpfStatus", "NBT-Project", sport_page::create<sport_page::Dpf>, sport_page::destroy};
}
