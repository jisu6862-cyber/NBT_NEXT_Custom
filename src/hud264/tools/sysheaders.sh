#!/bin/sh
# system headers pulled in by the target sources (host g++ -E), one per line
cd /w/aad
for f in src/cluster/j29_client.cpp src/cluster/j29_display.cpp src/cluster/nav_core.cpp src/cluster/hud6wa_display.cpp \
         src/cluster/hud_terminal.cpp src/most/client.cpp src/dsi_client.cpp; do
  g++ -m32 -std=gnu++0x -Iinclude -Isrc -E "$f" 2>/dev/null | sed -n 's/^# [0-9]* "\([^"]*\)".*/\1/p'
done | grep '^/usr' | sort -u
