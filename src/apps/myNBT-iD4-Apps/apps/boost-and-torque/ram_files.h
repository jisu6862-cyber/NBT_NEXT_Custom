/* SPDX-License-Identifier: GPL-3.0-only
 * Files in /fs/ram3 shared by the boost and torque page and its boost reader. */
#ifndef APPS_BOOST_AND_TORQUE_RAM_FILES_H
#define APPS_BOOST_AND_TORQUE_RAM_FILES_H

/* <ms> <period_ms> while the page is open; the reader asks the engine only while it is fresh. */
#define RAM3_BOOST_WANT "/fs/ram3/boost-and-torque-want"
/* <seq> <live_ms> <raw4205> <ambient_ms> <raw4201> from the reader. */
#define RAM3_BOOST_RECORD "/fs/ram3/boost-and-torque-boost"
#define RAM3_BOOST_STOP "/fs/ram3/boost-and-torque-stop"
/* The reader's process lock: one reader at a time. */
#define RAM3_BOOST_LOCK "/fs/ram3/boost-and-torque-reader.lock"
/* The reader's copy in RAM and its log, written by the page's start command. */
#define RAM3_BOOST_READER "/fs/ram3/nbt_boost"
#define RAM3_BOOST_LOG "/fs/ram3/boost-and-torque-reader.log"
/* The page's log, and its mark that iDrive loaded it in this head unit boot. */
#define RAM3_BOOST_PAGE_LOG "/fs/ram3/boost-and-torque-page.log"
#define RAM3_BOOST_PAGE_LOADED "/fs/ram3/boost-and-torque-loaded"

#endif
