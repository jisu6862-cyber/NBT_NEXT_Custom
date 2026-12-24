#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build and run every app's host tests with the system g++ (Linux, or the qnx-open-host container).
# usage: tools/test/run_host_tests.sh   (from anywhere in the repository)
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cd "$WORK"
mkdir -p out
F="-Wall -Wextra -Werror -I$ROOT"
P="$ROOT/apps/boost-and-torque"

run() { echo "== $1"; "./$1"; }

for t in test_dial_values_host test_shown_dials_host test_startup_guard_host test_torque_host; do
    g++ -std=c++03 $F -pthread "$P/page/$t.cpp" -o "$t"
    run "$t"
done
for t in test_pending_request_host test_read_schedule_host test_engine_profile_host; do
    g++ -std=c++11 $F "$P/reader/$t.cpp" -o "$t"
    run "$t"
done
g++ -std=c++11 $F -I"$ROOT/platform/most-dsi" -pthread -Wl,--wrap=clock_gettime "$P/reader/test_most_transport_host.cpp" \
    "$P/reader/most_transport.cpp" "$P/reader/most_transport_events.cpp" -o test_most_transport_host
run test_most_transport_host
g++ -std=c++03 $F -pthread "$ROOT/platform/idrive/test_notice_host.cpp" -o test_notice_host
run test_notice_host
SPORT="$ROOT/apps/boost-sport"
for t in test_reader_host test_masks_host; do
    g++ -std=c++11 $F -I"$ROOT/platform/most-dsi" "$ROOT/platform/sport-reader/$t.cpp" -o "$t"
    run "$t"
done
for t in test_values_host test_poll_host test_value_host test_feeds_host test_mixed_host; do
    g++ -std=c++11 $F -pthread "$ROOT/platform/sport-page/$t.cpp" -o "$t"
    run "$t"
done
for t in page/test_scales_host page/test_lifecycle_host page/test_faults_host \
         page/test_session_host page/test_display_host; do
    g++ -std=c++11 $F -pthread -I"$ROOT/platform/most-dsi" "$SPORT/$t.cpp" -o sport_test
    echo "$t"
    run sport_test
done
TIMER="$ROOT/apps/acceleration-timer"
gcc -std=c99 $F -c "$TIMER/acceleration/acceleration.c" "$TIMER/acceleration/view.c"
gcc -std=c99 $F "$TIMER/acceleration/test_logic.c" acceleration.o -o test_acceleration
run test_acceleration </dev/null
for t in page/test_timer_host page/test_page_host; do
    g++ -std=c++11 $F -pthread "$TIMER/$t.cpp" acceleration.o view.o -o timer_test
    echo "$t"
    run timer_test
done
g++ -std=c++11 $F -pthread "$ROOT/apps/trip-and-fuel/page/test_trip_host.cpp" -o trip_test
run trip_test
g++ -std=c++11 $F "$ROOT/apps/trip-and-fuel/page/test_distance_host.cpp" -o distance_test
run distance_test
g++ -std=c++11 $F -pthread "$ROOT/apps/trip-and-fuel/page/test_window_host.cpp" -o window_test
run window_test
g++ -std=c++11 $F -pthread "$ROOT/apps/g-force/page/test_force_host.cpp" -o test_force_host
run test_force_host
echo "all host tests passed"
