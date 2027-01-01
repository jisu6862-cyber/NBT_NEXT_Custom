# power cuts at many moments of an update, a full store, and a pair of lists from two different days. In qnx65-x86
N=0; BAD=0; C=/tmp/car; H=$C/var/opt/hmi/data/rw/NbtAndroidAutoRT/hud264; U=$C/fs/usb0; X=/o/payload/app; export HUDMENU_ROOT=$C HUDMENU_BASE=$X/cam-base.bin
ok() { N=$((N+1)); if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; BAD=$((BAD+1)); fi; }
mkdir -p $H $U $C/fs/ram3; cp /z/speedcam.zip $U/; qnx-emu $X/nbt_hudmenu >/dev/null 2>&1
put() { rm -rf $H/* $C/fs/ram3/*; cp /c/cameras-evo.bin $H/cameras.bin; cp /c/sections.bin $H/sections.bin; }
old=0; new=0; mixed=0; broken=0; i=0
while [ $i -lt 120 ]; do i=$((i+1)); put
  setsid qnx-emu $X/nbt_hudmenu update >/dev/null 2>&1 & p=$!; sleep $(awk -v i=$i 'BEGIN{printf "%.3f", 0.10 + i*0.004}'); kill -9 -$p 2>/dev/null; wait $p 2>/dev/null
  a=x; b=x
  cmp -s $H/cameras.bin /c/cameras-evo.bin && a=old; cmp -s $H/cameras.bin /o/test/cam-base.bin.cameras && a=new
  cmp -s $H/sections.bin /c/sections.bin && b=old; cmp -s $H/sections.bin /o/test/cam-base.bin.sections && b=new
  case $a$b in oldold) old=$((old+1)) ;; newnew) new=$((new+1)) ;; newold) mixed=$((mixed+1)) ;; *) broken=$((broken+1)); echo "  cut $i: $a $b" ;; esac
done
echo "120 cuts: old pair $old, new pair $new, new cameras with old sections $mixed, broken $broken"
ok "after every cut both lists are whole" '[ $broken = 0 ] && [ $old -gt 0 ] && [ $new -gt 0 ]'
qnx-emu $X/nbt_hudmenu update >/dev/null 2>&1; ok "the next try after a cut works, its leftovers gone" 'cmp -s $H/cameras.bin /o/test/cam-base.bin.cameras && [ ! -e $H/cameras.bin.new ] && [ ! -e $H/sections.bin.new ]'
# a store too small for the new lists
F=/small; rm -rf $H; ln -s $F $H; cp /c/cameras-evo.bin $F/cameras.bin; cp /c/sections.bin $F/sections.bin; df -k $F | tail -1
qnx-emu $X/nbt_hudmenu update >/tmp/out 2>&1; r=$?; cat $C/fs/ram3/nbt-hudmenu/update.txt
ok "no room: says so, the old lists stay" '[ $r = 1 ] && cmp -s $F/cameras.bin /c/cameras-evo.bin && cmp -s $F/sections.bin /c/sections.bin && [ ! -e $F/cameras.bin.new ] && grep -q "공간이 모자랄" $C/fs/ram3/nbt-hudmenu/update.txt'
# hud264 itself with the new cameras and the sections of before
mkdir -p /dev/shmem /fs/ram3 /tmp/m; cp /o/test/cam-base.bin.cameras /tmp/m/cameras.bin; cp /c/sections.bin /tmp/m/sections.bin
HUD264_CAMS=/tmp/m/cameras.bin HUD264_SECTIONS=/tmp/m/sections.bin HUD264_ROADS=/c/roads.bin timeout 6 qnx-emu /o/payload/hud264/hud264 --env /nonexistent > /tmp/h.log 2>&1; r=$?
grep -e 'cameras from' -e 'ections' /tmp/h.log | head -4
ok "a mixed pair: the HUD program keeps running" '[ $r = 124 ] && grep -q "cameras from" /tmp/h.log'
echo "$N checks, $BAD failed"