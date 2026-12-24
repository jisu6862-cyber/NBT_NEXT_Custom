#!/bin/sh
# 12-24: fault-code page closed after 3 s, DPF page opened: seconds until the DPF page has values. switch.sh old|new|full
cd /d
S=reader/cardiag.c; [ "$1" = old ] && S=/tmp/cardiag-old.c && cp reader/cardiag.c.before-lockfix $S
gcc -O1 -Wall -Wextra -Ireader -x c++ -o /tmp/cardiag $S -x c test/fake_tunnel.c 2> /tmp/w.log || { cat /tmp/w.log; exit 1; }
echo "$1: warnings $(grep -c warning /tmp/w.log)"
ln -sf /tmp/cardiag /tmp/nbt_dpf; ln -sf /tmp/cardiag /tmp/nbt_codes; mkdir -p /fs/ram3 /tmp/home
export CARDIAG_HOME=/tmp/home CARDIAG_DPF_HOME=/tmp/home CARDIAG_GEAR=/tmp/gear CARDIAG_LOCK=/tmp/lock FAKE_SLOW=1 FAKE_BB=0 FAKE_COOL=88 FAKE_RPM=780
now() { awk '{printf "%d", $1*1000}' /proc/uptime; }
want() { echo "$(now) read 0" > /fs/ram3/w.t; mv /fs/ram3/w.t /fs/ram3/cardiag-$1-want; }
want codes; ( /tmp/nbt_codes > /tmp/codes.log 2>&1 & )
if [ "$1" = full ]; then n=0; while [ $n -lt 80 ] && ! grep -q '^C1 [0-9]* 2 ' /fs/ram3/cardiag-codes 2>/dev/null; do want codes; sleep 1; n=$((n+1)); done
  echo "page kept open: whole scan done after $n s: $(head -1 /fs/ram3/cardiag-codes)"; rm -f /fs/ram3/cardiag-codes-want; sleep 1; tail -1 /tmp/codes.log; exit 0; fi
for i in 1 2 3; do sleep 1; want codes; done; rm -f /fs/ram3/cardiag-codes-want
want dpf; ( /tmp/nbt_dpf > /tmp/dpf.log 2>&1 & ); n=0
while [ $n -lt 70 ] && ! grep -q '^P1 [0-9]* 1 ' /fs/ram3/cardiag-dpf 2>/dev/null; do want dpf; sleep 1; n=$((n+1)); done
echo "DPF values after $n s: $(head -1 /fs/ram3/cardiag-dpf 2>/dev/null)"; grep -v F303 /tmp/dpf.log | tail -3; tail -2 /tmp/codes.log
echo "programs with the page open: $(ps ax 2>/dev/null | grep -c '[/]tmp/nbt_')"; rm -f /fs/ram3/cardiag-dpf-want; sleep 3; echo "after closing: $(ps ax 2>/dev/null | grep -c '[/]tmp/nbt_')"