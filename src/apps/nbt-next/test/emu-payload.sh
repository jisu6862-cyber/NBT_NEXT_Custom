#!/bin/sh
# cardiag emulator payloads (2026-12-18): the built pages with their program built against the fake tunnel (this car's
# answers), because the emulator has no MOST. In qnx65-x86-mynbt after build.sh: /d = mynbt-diag, /b = mynbt-build
sh /b/sdp.sh > /dev/null
Q=/sdp/host/linux/x86/usr/bin/qcc
$Q -V4.4.2,gcc_ntox86_cpp -lang-c++ -O1 -Wall -D_QNX_SOURCE -DFAKE_DEMO /d/reader/cardiag.c /d/test/fake_tunnel.c -o /tmp/cardiag \
  > /d/out/fake.log 2>&1 || { cat /d/out/fake.log; exit 1; }
for a in dpf-status:nbt_dpf fault-codes:nbt_codes nf-gauges:nbt_gauges; do
  app=${a%%:*}; prog=${a##*:}
  rm -rf /d/out/emu/$app; mkdir -p /d/out/emu/$app
  cp /d/out/$app/payload/* /d/out/emu/$app/; rm -f /d/out/emu/$app/symbols.txt
  cp /tmp/cardiag /d/out/emu/$app/$prog
done
ls -l /d/out/emu/*
