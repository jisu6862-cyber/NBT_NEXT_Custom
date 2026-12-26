#!/bin/sh
# 12-23: the regeneration request against the fake engine. docker ... qnx65-x86 sh /d/test/regen.sh <case>
# case: good | gates1 | gates2 | answers | reopen | check
cd /d
gcc -O1 -Wall -Wextra -x c++ -o /tmp/cardiag reader/cardiag.c -x c test/fake_tunnel.c 2> /tmp/w.log || { cat /tmp/w.log; exit 1; }
[ "$1" = check ] && echo "warnings: $(grep -c warning /tmp/w.log)" && grep warning /tmp/w.log | head -5
ln -sf /tmp/cardiag /tmp/nbt_dpf; mkdir -p /fs/ram3 /tmp/home
export CARDIAG_DPF_HOME=/tmp/home CARDIAG_GEAR=/tmp/gear CARDIAG_LOCK=/tmp/lock FAKE_FAST=1
export FAKE_BB=0 FAKE_COOL=88 FAKE_RPM=780
W=/fs/ram3/cardiag-dpf-want; R=/fs/ram3/cardiag-dpf
now() { awk '{printf "%d", $1*1000}' /proc/uptime; }
want() { echo "$(now) $1 $2" > $W.t; mv $W.t $W; }
fresh() { rm -f /fs/ram3/cardiag-* /tmp/writes /tmp/home/*; }
r() { grep '^R' $R; }
start() { want read 0; ( /tmp/nbt_dpf > /tmp/dpf.log 2>&1 & ); for i in 1 2; do sleep 1; want read 0; done; }
stop() { rm -f $W; sleep 2; }
press() { want regen $1; sleep 1; want regen $1; sleep 1; want read $1; }   # the page goes back to "read"
sent() { if [ -f /tmp/writes ]; then tr '\n' ';' < /tmp/writes; else echo "nothing sent"; fi; echo; }
gate() { echo "-- $1"; shift; fresh; ( [ -z "$1" ] || export "$@"; start; press 1; r; stop; ); sent; }
case "$1" in
good) echo "== accepted, asked for, running, done"; fresh; start; press 1; old=
  for i in $(seq 1 14); do x="$(r) | $(head -1 $R)"; [ "$(r)" = "$old" ] || echo "$x"; old=$(r); sleep 1; want read 1; done
  stop; sent; cat /tmp/home/regen-log.txt; grep -v F303 /tmp/dpf.log | tail -12 ;;
gates1) gate "engine off (5)" FAKE_RPM=0; gate "driving at 90: goes" FAKE_KMH=90; gate "cold (4)" FAKE_COOL=70; gate "locked (3)" FAKE_LOCK=1
  gate "requested already, 6 (1)" FAKE_BB=6 ;;
gates2) gate "running already is asked first as requested, 4 (1)" FAKE_BB=4; gate "a number nobody knows, 9 (9)" FAKE_BB=9
  gate "code 245700 (7)" FAKE_DTC=57; gate "block refused (9)" FAKE_BLOCK=refuse; gate "block of another layout (9)" FAKE_BLOCK=other
  gate "no lock number (9)" FAKE_REFUSE=44C2 ;;
again) echo "== pressed again while the first one goes on: refused (8) for 12 s, then the first one's state is back"; fresh; start; press 1; press 2; r
  for i in 1 2 3 4 5 6 7 8 9 10 11 12 13; do sleep 1; want read 2; done; r; stop; sent ;;
answers) gate "the filter wants one, 44BB 1: goes" FAKE_BB=1; gate "engine refuses: phase 4, 22 hex" FAKE_WRITE=refuse; gate "no answer: phase 5" FAKE_WRITE=silent
  gate "467E stuck at 1 is no proof; request goes" FAKE_STUCK=1 ;;
reopen) echo "== pressed twice, page closed and opened, pressed again: one write"; fresh; start; press 1; press 2; r; stop
  start; echo "opened again: $(r)"; press 3; r; stop; sent
  echo "== started by the press itself"; fresh; want regen 7; ( /tmp/nbt_dpf > /tmp/dpf.log 2>&1 & ); sleep 1; want regen 7; sleep 1; want read 7; sleep 1; r; stop; sent ;;
hold) q() { head -1 $R | cut -d' ' -f2; }; up() { pidof nbt_dpf cardiag > /dev/null 2>&1 && echo runs || { grep -q 'reader ends' /tmp/dpf.log && echo ended || echo runs; }; }
  echo "== window open 9 s, then Yes: the same program goes on"; fresh; start; want hold 0; a=$(q); sleep 9; echo "readings $a -> $(q), $(up)"; press 1; r; stop; echo "page left: $(up)"; sent; grep -c 'nbt_dpf starts' /tmp/dpf.log
  echo "== window open, fault-code page opened: gives way"; fresh; start; want hold 0; sleep 1; echo "$(now) read 0" > /fs/ram3/cardiag-codes-want; sleep 2; up; rm -f /fs/ram3/cardiag-codes-want
  echo "== window left open: ends after 30 s"; fresh; start; want hold 0; sleep 26; up; sleep 7; up ;;
check) echo "== --check"; fresh; /tmp/nbt_dpf --check; sent; echo "== --check, engine off"; FAKE_RPM=0 /tmp/nbt_dpf --check | tail -4; sent
  echo "== raw cannot send it"; /tmp/cardiag raw 12 2E5FB4 ; sent ;;
esac
