# the update from a USB stick in a pretend car: the QNX program itself (qnx-emu). /o = hudmenu-2701, /z/speedcam.zip = the user's file
N=0; BAD=0; T=/tmp/t; C=$T/car; H=$C/var/opt/hmi/data/rw/NbtAndroidAutoRT/hud264; R=$C/fs/ram3; U=$C/fs/usb0; X=/o/payload/app; export HUDMENU_ROOT=$C HUDMENU_BASE=$X/cam-base.bin
ok() { N=$((N+1)); if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; BAD=$((BAD+1)); fi; }
mkdir -p $T/f; python3 -I /o/test/made.py $T/f /z/speedcam.zip
fresh() { rm -rf $C; mkdir -p $H $R/hud264 $U; cp /c/cameras-evo.bin $H/cameras.bin; cp /c/sections.bin $H/sections.bin; : > $C/run
  printf '#!/bin/sh\nR=%s/run\ncase $1 in start) echo 1 >$R; echo start >>%s/ctl;; stop) : >$R; echo stop >>%s/ctl;; status) test -s $R && echo hud264 running || echo hud264 not running;; esac\n' $C $C $C > $R/hud264/hud264-ctl.sh; : > $C/ctl; }
go() { qnx-emu $X/nbt_hudmenu "$@" > $T/out 2>&1; RC=$?; }
page() { cat $R/nbt-hudmenu/update.txt; }
same() { cmp -s $H/cameras.bin /c/cameras-evo.bin && cmp -s $H/sections.bin /c/sections.bin && [ ! -e $H/cameras.bin.new ] && [ ! -e $H/cam-info.txt ]; }
made() { cmp -s $H/cameras.bin /o/test/cam-base.bin.cameras && cmp -s $H/sections.bin /o/test/cam-base.bin.sections; }
qnx-emu $X/nbt_hudmenu > /dev/null 2>&1
fresh; echo 1 > $C/run; cp /z/speedcam.zip $U/; S=$(date +%s%N); go update; echo "$(( ($(date +%s%N)-S)/1000000 )) ms in the emulator"; page
ok "the user's own file: both lists byte for byte as made on the PC" '[ $RC = 0 ] && made'
ok "HUD program restarted, nothing left over, lock gone" '[ "$(tr "\n" " " < $C/ctl)" = "stop start " ] && [ "$(ls $H | tr "\n" " ")" = "cam-info.txt cameras.bin sections.bin " ] && [ ! -e $R/nbt-hudmenu/lock ]'
ok "the page says it" 'page | grep -q "자료 날짜: 2027년 1월 1일" && page | grep -q "과속카메라 39,700곳" && page | grep -q "구간 522곳"'
cat $H/cam-info.txt
go update; ok "the same again (HUD program runs)" '[ $RC = 0 ] && made'
fresh; cp /z/speedcam.zip $U/; go update; ok "HUD program not running: not started, says when it counts" '[ $RC = 0 ] && made && [ ! -s $C/ctl ] && page | grep -q "다음에 폰을 연결하면"'
for v in speedcam_k.bin stored.zip fast.zip folder.zip; do fresh; n=$v; case $v in *.zip) n="SpeedCam ($v).ZIP";; esac; cp $T/f/$v "$U/$n"; go update; ok "as $v" '[ $RC = 0 ] && made'; done
fresh; mkdir $U/finevu; cp /z/speedcam.zip $U/finevu/; go update; ok "in a folder of the stick" '[ $RC = 0 ] && made'
fresh; rmdir $U; mkdir -p $C/fs/usb1; cp /z/speedcam.zip $C/fs/usb1/; go update; ok "the other USB socket" '[ $RC = 0 ] && made'
fresh; cp /z/speedcam.zip $U/; touch -d '2026-12-01' $U/speedcam.zip; cp $T/f/new.zip $U/speedcam-2.zip; go update; page
ok "two files: the newer one" '[ $RC = 0 ] && grep -q date=20270201 $H/cam-info.txt'
python3 -I /o/test/lists.py /o/test/cam-base.bin.cameras $H/cameras.bin /o/test/cam-base.bin.sections $H/sections.bin
for v in broken short other garbage small text; do fresh; echo 1 > $C/run; cp $T/f/$v.zip $U/speedcam.zip; go update; echo "-- $v: $(page | tail -3 | tr '\n' '/') $(tail -1 $T/out)"; ok "$v.zip: refused, nothing changed" '[ $RC = 1 ] && same && [ ! -s $C/ctl ]'; done
fresh; go update; page; ok "an empty stick" '[ $RC = 1 ] && same'
fresh; echo x > $U/photo.jpg; go update; page; ok "a stick without the file" '[ $RC = 1 ] && same && page | grep -q "speedcam.zip이 없어요"'
fresh; cp /z/speedcam.zip $U/; mkdir -p $R/nbt-hudmenu; sleep 30 & echo $! > $R/nbt-hudmenu/lock; go update; ok "a second one meanwhile: refused" '[ $RC = 3 ] && same'; kill %1 2>/dev/null
echo 999999 > $R/nbt-hudmenu/lock; go update; ok "a dead one's lock counts for nothing" '[ $RC = 0 ] && made'
fresh; cp /z/speedcam.zip $U/; HUDMENU_BASE=/none go update; HUDMENU_BASE=$X/cam-base.bin; ok "without the road store: still a list" '[ $RC = 0 ]'; python3 -I /o/test/own.py /z/speedcam.zip $H/cameras.bin
echo "== cluster"; P=$C/var/opt/hmi/data/rw/NbtAndroidAutoRT
fresh; touch $P/cluster-off; echo 1 > $C/run; go cluster 6wb; ok "6WB without its program: nothing changed" '[ $RC = 1 ] && [ ! -e $P/hud-6wb ] && [ ! -s $C/ctl ]'
touch $H/nbt_cluster-6wb; go cluster 6wb; ok "to 6WB" '[ $RC = 0 ] && [ -e $P/hud-6wb ] && [ -e $P/cluster-off ] && [ "$(tr "\n" " " < $C/ctl)" = "stop start " ]'
go cluster 6wa; ok "back to 6WA" '[ $RC = 0 ] && [ ! -e $P/hud-6wb ] && [ -e $P/cluster-off ]'
fresh; touch $P/hud-6wb $P/cluster-6wb; go cluster 6wa; ok "our installer's 6WB car to 6WA" '[ $RC = 0 ] && [ ! -e $P/hud-6wb ] && [ -e $P/cluster-off ] && [ "$(cat $C/ctl)" = stop ]'
go cluster 7; ok "nonsense" '[ $RC = 2 ]'
echo; echo "$N checks, $BAD failed"; [ $BAD = 0 ]