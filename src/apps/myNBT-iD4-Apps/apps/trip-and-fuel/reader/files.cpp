// SPDX-License-Identifier: GPL-3.0-only
// the RAM files the Trip and Fuel reader shares with its page; the lock is the one every reader takes
#include "apps/trip-and-fuel/ram_files.h"
#include "platform/sport-reader/sport-reader.h"

const sport::Files sport::files = {RAM3_TRIP_LOCK, RAM3_TRIP_WANT, RAM3_TRIP_DID, RAM3_TRIP_DID ".new"};
