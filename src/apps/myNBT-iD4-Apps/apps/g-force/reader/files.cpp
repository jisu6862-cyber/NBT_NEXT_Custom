// SPDX-License-Identifier: GPL-3.0-only
// the RAM files the G-Force reader shares with its page; the lock is the one every reader takes
#include "apps/g-force/ram_files.h"
#include "platform/sport-reader/sport-reader.h"

const sport::Files sport::files = {RAM3_G_FORCE_LOCK, RAM3_G_FORCE_WANT, RAM3_G_FORCE_DID, RAM3_G_FORCE_DID ".new"};
