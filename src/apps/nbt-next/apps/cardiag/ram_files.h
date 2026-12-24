// SPDX-License-Identifier: GPL-3.0-only
// cardiag (2026-12-18): the RAM files of the DPF and Fault codes pages and their programs (reader/cardiag.c uses the same)
#ifndef APPS_CARDIAG_RAM_FILES_H
#define APPS_CARDIAG_RAM_FILES_H
#define DPF_HOME "/var/opt/hmi/data/rw/Plugins/DpfStatus"
#define DPF_PROGRAM DPF_HOME "/nbt_dpf"
#define RAM3_DPF_WANT "/fs/ram3/cardiag-dpf-want"
#define RAM3_DPF_RECORD "/fs/ram3/cardiag-dpf"
#define RAM3_DPF_ALIVE "/fs/ram3/cardiag-dpf-alive"
#define RAM3_DPF_DID "/fs/ram3/cardiag-dpf-unused"
#define RAM3_DPF_LOADED "/fs/ram3/cardiag-dpf-loaded"
#define RAM3_DPF_PAGE_LOG "/fs/ram3/cardiag-dpf-page.log"
#define RAM3_DPF_READER_LOG "/fs/ram3/cardiag-dpf-reader.log"

#define CODES_HOME "/var/opt/hmi/data/rw/Plugins/FaultCodes"
#define CODES_PROGRAM CODES_HOME "/nbt_codes"
#define RAM3_CODES_WANT "/fs/ram3/cardiag-codes-want"
#define RAM3_CODES_RECORD "/fs/ram3/cardiag-codes"
#define RAM3_CODES_ALIVE "/fs/ram3/cardiag-codes-alive"
#define RAM3_CODES_DID "/fs/ram3/cardiag-codes-unused"
#define RAM3_CODES_LOADED "/fs/ram3/cardiag-codes-loaded"
#define RAM3_CODES_PAGE_LOG "/fs/ram3/cardiag-codes-page.log"
#define RAM3_CODES_READER_LOG "/fs/ram3/cardiag-codes-reader.log"

#define GAUGES_HOME "/var/opt/hmi/data/rw/Plugins/NfGauges"
#define GAUGES_PROGRAM GAUGES_HOME "/nbt_gauges"
#define RAM3_GAUGES_WANT "/fs/ram3/cardiag-gauges-want"
#define RAM3_GAUGES_RECORD "/fs/ram3/cardiag-gauges"
#define RAM3_GAUGES_ALIVE "/fs/ram3/cardiag-gauges-alive"
#define RAM3_GAUGES_DID "/fs/ram3/cardiag-gauges-unused"
#define RAM3_GAUGES_LOADED "/fs/ram3/cardiag-gauges-loaded"
#define RAM3_GAUGES_PAGE_LOG "/fs/ram3/cardiag-gauges-page.log"
#define RAM3_GAUGES_READER_LOG "/fs/ram3/cardiag-gauges-reader.log"
#endif
