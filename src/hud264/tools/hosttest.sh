#!/bin/sh
# PC checks: NBT-AAD's own tests without HUD264 (nothing broken for upstream), then the recorded drive before/after
A=/w/aad
SRC="$A/src/cluster/nav_core.cpp $A/src/cluster/j29_client.cpp $A/src/cluster/j29_display.cpp $A/src/cluster/hud6wa_display.cpp $A/src/cluster/hud_terminal.cpp $A/src/most/client.cpp $A/tests/fake_dsi_client.cpp"
cd $A/tests && rm -f build/test_hud6wa build/test_hud_terminal
make build/test_hud6wa build/test_hud_terminal LDLIBS='-lpthread -lm' >/tmp/mk.log 2>&1 || { grep -E 'error|rror:' /tmp/mk.log | head; tail -5 /tmp/mk.log; }
./build/test_hud6wa 2>&1 | tail -1
./build/test_hud_terminal 2>&1 | tail -1
I="-I$A/tests -I$A/src -I$A/include -I/w/main"
g++ -std=gnu++11 -O1 -w $I -o /tmp/replay_old /w/main/replay.cpp $SRC -lpthread -lm 2>&1 | grep error | head
g++ -std=gnu++11 -O1 -w -DHUD264 $I -o /tmp/replay_new /w/main/replay.cpp $SRC -lpthread -lm 2>&1 | grep error | head
echo "== before"; NO_TRACK=1 /tmp/replay_old /d/navlog.txt 99 99
echo "== after";  /tmp/replay_new /d/navlog.txt 99 99
echo '== 12-08 U-turn (no camera)'; /tmp/replay_new /d/navlog.txt 11:12:03 11:12:14 | grep in:
echo '== 12-09 cameras'; /tmp/replay_new /w/main/cam-1209.txt 00 99 | grep -e in: -e samples
echo '== named, motorway'; KMH=108 /tmp/replay_new /w/main/cam-named.txt 00 99 | grep -e in: -e samples
echo '== notice, camera at the turn'; /tmp/replay_new /w/main/cam-notice.txt 00 99 | grep -e in: -e samples
echo '== 12-10 motorway, real cameras'; KMH=106 /tmp/replay_new /w/main/cam-1210.txt 09:33:58 09:34:33 | grep in:
KMH=106 /tmp/replay_new /w/main/cam-1210.txt 09:35:10 09:35:40 | grep in:
for k in -1 59 60 100; do echo "near view at $k km/h: farthest $(KMH=$k /tmp/replay_new /d/navlog.txt 00 99 | grep -a NEAR | sed 's/.* s, \([0-9]*\) m.*/\1/' | sort -n | tail -1) m"; done
echo '== 12-10 drive'; KMH=104 /tmp/replay_new /w/main/drive-1210.txt 00 99 > /w/out/drive-1210.out; tail -1 /w/out/drive-1210.out
NO_TRACK=1 /tmp/replay_old /w/main/drive-1210.txt 99 99
