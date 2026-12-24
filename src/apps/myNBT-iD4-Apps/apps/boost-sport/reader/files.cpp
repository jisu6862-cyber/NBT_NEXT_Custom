// SPDX-License-Identifier: GPL-3.0-only
// the RAM files the Performance reader shares with its page
#include "apps/boost-sport/ram_files.h"
#include "platform/sport-reader/sport-reader.h"

const sport::Files sport::files = {RAM3_SPORT_LOCK, RAM3_SPORT_WANT, RAM3_SPORT_DID, RAM3_SPORT_DID ".new"};
