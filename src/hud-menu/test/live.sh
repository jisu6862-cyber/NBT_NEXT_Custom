# hud264 as built for the car (qnx-emu) follows menu.cfg while it runs, and shows the sample only when it may. /h = hud264, /s = sim-1223
N=0; BAD=0; ok() { N=$((N+1)); if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; BAD=$((BAD+1)); fi; }
mkdir -p /dev/shmem /fs/ram3 /tmp/m; cd /tmp; umask 0; cp /o/payload/hud264/cameras.bin /o/payload/hud264/sections.bin m/; L=/tmp/h.log; M=/tmp/m/menu.cfg; S=/fs/ram3/nbt-hud-sample
export HUD264_CAMS=/tmp/m/cameras.bin HUD264_SECTIONS=/tmp/m/sections.bin HUD264_ROADS=/c/roads.bin
qnx-emu /o/payload/hud264/hud264 --env /nonexistent --feed /fs/ram3/nbt-aa-hudfeed > $L 2>&1 & p=$!; sleep 3
ok "runs, no setting read without the file" 'kill -0 $p && ! grep -q "\[menu\]" $L'
echo "outline=0
colour=2" > $M; sleep 1.5; ok "outline off, colour 2" 'grep -q "\[menu\] outline 0, colour 2" $L'
printf 'outline=1\ncolour=3\n' > $M; sleep 1.5; ok "outline on, colour 3" 'grep -q "\[menu\] outline 1, colour 3" $L'
n=$(grep -c '\[menu\]' $L); printf 'rubbish\n\0\1\2colour=99\noutline=\n' > $M; sleep 1.5; tail -2 $L; ok "a damaged file: no crash" 'kill -0 $p'
: > $M; sleep 1.5; rm $M; sleep 1.5; ok "an empty file, no file: no crash" 'kill -0 $p'; grep '\[menu\]' $L | tail -3
printf 'outline=0\ncolour=2\n' > $M; echo camera > $S; sleep 2.5; cat /fs/ram3/nbt-aa-hudfeed | tr '\n' ' '; echo; ok "parked: the sample, its colour for the 6WB" 'grep -q "sample on the HUD" $L && grep -q "^colour=2" /fs/ram3/nbt-aa-hudfeed'
sleep 9; cat /fs/ram3/nbt-aa-hudfeed 2>/dev/null | tr '\n' ' '; echo; ok "gone after 8 s" '! grep -q "camlimit=60\|limit=60" /fs/ram3/nbt-aa-hudfeed 2>/dev/null'
n=$(grep -c 'sample on' $L); echo '{"speedActual":42}' > /fs/ram3/nbt-aa-trip; sleep 1; echo '{"speedActual":42}' > /fs/ram3/nbt-aa-trip; echo arrow > $S; sleep 2.5; ok "at 42 km/h: no sample" '[ $(grep -c "sample on" $L) = $n ]'
kill $p; sleep 1; grep -iE 'signal|fault|abort|assert' $L | head -3; tail -4 $L | cut -c1-160
echo "$N checks, $BAD failed"