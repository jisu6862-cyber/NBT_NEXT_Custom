#!/bin/sh
# cardiag host test (2026-12-18): the reader with the fake tunnel, on Linux. docker ... qnx65-x86 sh /d/test/host.sh
set -e
cd /d
gcc -O1 -Wall -Wextra -x c++ -o /tmp/cardiag reader/cardiag.c -x c test/fake_tunnel.c 2> /tmp/w.log || { cat /tmp/w.log; exit 1; }
echo "warnings: $(grep -c warning /tmp/w.log || true)"; grep warning /tmp/w.log | head -5 || true
ln -sf /tmp/cardiag /tmp/nbt_dpf; ln -sf /tmp/cardiag /tmp/nbt_codes
mkdir -p /fs/ram3 /tmp/home
export CARDIAG_HOME=/tmp/home CARDIAG_GEAR=/tmp/gear CARDIAG_LOCK=/tmp/lock FAKE_FAST=1
echo '{"gear":3}' > /tmp/gear
echo "== nbt_dpf --once"; /tmp/nbt_dpf --once | grep -v '^[0-9]*\.[0-9]* '
echo "== nbt_codes --once"; /tmp/nbt_codes --once | tail -8
echo "== no MOST link"; FAKE_NO_LINK=1 /tmp/nbt_codes --once > /dev/null || true; cat /fs/ram3/cardiag-codes
echo "== codes with the page: read, then clear (in D: refused), then clear in P"
now() { awk '{printf "%d", $1*1000}' /proc/uptime; }
want() { echo "$(now) $1 $2" > /fs/ram3/cardiag-codes-want; }
want read 0
( /tmp/nbt_codes > /tmp/codes.log 2>&1 & )
for i in 1 2 3 4 5 6; do sleep 1; want read 0; done
head -1 /fs/ram3/cardiag-codes
echo '{"gear":1}' > /tmp/gear; want clear 1
for i in 1 2 3; do sleep 1; want clear 1; done
echo "in D: $(head -1 /fs/ram3/cardiag-codes)"
echo '{"gear":3}' > /tmp/gear; want clear 2
for i in 1 2 3 4 5 6 7 8; do sleep 1; want clear 2; done
echo "in P:"; cat /fs/ram3/cardiag-codes
ls /tmp/home/history; cat /tmp/home/history/*
rm -f /fs/ram3/cardiag-codes-want; sleep 1
grep -c . /tmp/codes.log; tail -3 /tmp/codes.log
