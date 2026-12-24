#!/bin/sh
# 12-18 evening: the slower DPF reader with the fake tunnel. docker ... qnx65-x86 sh /d/test/dpf-slow.sh
set -e
cd /d
gcc -O1 -Wall -Wextra -x c++ -o /tmp/cardiag reader/cardiag.c -x c test/fake_tunnel.c 2> /tmp/w.log || { cat /tmp/w.log; exit 1; }
echo "warnings: $(grep -c warning /tmp/w.log || true)"; grep warning /tmp/w.log | head -5 || true
ln -sf /tmp/cardiag /tmp/nbt_dpf
mkdir -p /fs/ram3
export CARDIAG_GEAR=/tmp/gear CARDIAG_LOCK=/tmp/lock FAKE_FAST=1
once() {
echo "== --once, engine knows everything"; /tmp/nbt_dpf --once
echo "== --once, engine refuses 44BB (tier 2)"; FAKE_REFUSE=44BB /tmp/nbt_dpf --once
echo "== --once, engine refuses 44B7 too (tier 1)"; FAKE_REFUSE=44BB,44B7 /tmp/nbt_dpf --once
echo "== --once, engine refuses 44BC too (tier 0)"; FAKE_REFUSE=44BB,44B7,44BC /tmp/nbt_dpf --once
}
now() { awk '{printf "%d", $1*1000}' /proc/uptime; }
want() { echo "$(now) read 0" > /fs/ram3/cardiag-dpf-want; }
run() {   # $1 seconds with the page open
  want; ( /tmp/nbt_dpf > /tmp/dpf.log 2>&1 & )
  i=0; while [ $i -lt $1 ]; do sleep 1; want; i=$((i+1)); done
  head -1 /fs/ram3/cardiag-dpf; rm -f /fs/ram3/cardiag-dpf-want; sleep 7; cat /tmp/dpf.log
}
# one part per container, so they can run side by side: once | open | steal (no argument: all)
case "$1" in
once) once ;;
open) echo "== page open 25 s"; run 25 ;;
steal) echo "== another tester takes F303 at the 3rd read, page open 25 s"; FAKE_STEAL=3 run 25 ;;
*) once; echo "== page open 25 s"; run 25; echo "== steal"; FAKE_STEAL=3 run 25 ;;
esac
