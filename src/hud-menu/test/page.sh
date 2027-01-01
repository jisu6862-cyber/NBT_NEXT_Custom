# the page in a pretend iDrive with the real nbt_hudmenu behind it
N=0; BAD=0; X=/o/payload/app; E=/tmp/qnxemu; T=/tmp/t; mkdir -p $T; D=/var/opt/hmi/data/rw/Plugins/HudMenu; P=/var/opt/hmi/data/rw/NbtAndroidAutoRT; H=$P/hud264; R=/fs/ram3
ok() { N=$((N+1)); if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; BAD=$((BAD+1)); fi; }
qnx-emu $X/nbt_hudmenu >/dev/null 2>&1
for l in App Core; do [ $l = Core ] && echo > /tmp/empty.cpp && S=/tmp/empty.cpp || S=/o/test/fakehmi.cpp
  qnx-lite-g++ -std=gnu++11 -O1 -fPIC -shared -DLIB -Wl,-soname,lib${l}Framework.A.so -o $E/lib${l}Framework.A.so $S || exit 1; done
qnx-lite-g++ -std=gnu++11 -O1 -o /tmp/hmi /o/test/fakehmi.cpp $E/libAppFramework.A.so || exit 1
fresh() { rm -rf $D $P $R /fs/usb0; mkdir -p $D $H $R/hud264 /fs/usb0; echo 1 > $D/armed; cp $X/* $D/; printf '#!/bin/sh\nunset LD_LIBRARY_PATH\nexport HUDMENU_BASE=/o/payload/app/cam-base.bin PATH=$PATH:%s\nexec qnx-emu /o/payload/app/nbt_hudmenu "$@"\n' "$PATH" > $D/nbt_hudmenu; chmod 755 $D/nbt_hudmenu
  export HUDMENU_BASE=$X/cam-base.bin; touch $P/cluster-off $H/hud264; cp /c/cameras-evo.bin $H/cameras.bin; cp /c/sections.bin $H/sections.bin; : > $R/run; : > $R/ctl
  printf '#!/bin/sh\nR=/fs/ram3/run\ncase $1 in start) echo 1 >$R; echo start >>/fs/ram3/ctl;; stop) : >$R; echo stop >>/fs/ram3/ctl;; status) test -s $R && echo hud264 running || echo hud264 not running;; esac\n' > $R/hud264/hud264-ctl.sh; }
hmi() { timeout 120 qnx-emu /tmp/hmi $D/libHudMenu.so "$@" > $T/out 2>&1; RC=$?; cat $T/out; }
has() { grep -qF -- "$1" $T/out; }
fresh; hmi open 310 show; ok "the settings as they are without any choice" '[ $RC = 0 ] && has "| 길안내 화살표 테두리: 있음" && has "| 과속카메라 색상: 색상1" && has "| 계기판 종류: 6WA" && [ ! -e $H/menu.cfg ]'
ok "first start leaves the mark" '[ -e $D/attempt ] && [ ! -e $D/proven ]'
hmi; ok "a start that did not survive: left out, for good" 'has "HMI no app" && [ -e $D/disabled ]'
fresh; hmi later; ok "2 minutes: proven" '[ -e $D/proven ] && [ ! -e $D/attempt ]'; hmi open 310; ok "then no mark" '! has "no app" && [ ! -e $D/attempt ]'
printf 'sign3=9\n' > $H/menu.cfg
hmi open 310 press 3201 wait 1500 show press 3202 press 3202 wait 1500 show; cat $H/menu.cfg
ok "outline off, colour 3, the tuning line kept" 'has "테두리: 없음" && has "색상3" && grep -q "^outline=0$" $H/menu.cfg && grep -q "^colour=3$" $H/menu.cfg && grep -q "^sign3=9$" $H/menu.cfg'
ok "a sample asked for, the HUD program started for it once" '[ "$(cat $R/nbt-hud-sample)" = camera ] && [ "$(cat $R/ctl)" = start ]'
hmi open 310 press 3201 press 3202 show; ok "round again" 'has "테두리: 있음" && has "색상1"'
hmi open 312 show press 3206 open 310 wait 4000 show; ok "6WB without its program: stays 6WA" 'has "지금은 6WA로" && has "계기판 종류: 6WA" && [ ! -e $P/hud-6wb ]'
touch $H/nbt_cluster-6wb; hmi open 312 press 3206 leave 312 open 310 wait 4000 show; cat /fs/ram3/nbt-hudmenu/log; ls -l $P $H; ok "to 6WB" 'has "계기판 종류: 6WB" && [ -e $P/hud-6wb ]'
hmi open 312 show press 3205 leave 312 open 310 wait 4000 show; ok "back to 6WA" 'has "지금은 6WB로" && has "계기판 종류: 6WA" && [ ! -e $P/hud-6wb ]'
hmi open 311 show; ok "the update page opened by itself starts nothing" 'has "눌러 시작해요" && cmp -s $H/cameras.bin /c/cameras-evo.bin'
hmi press 3204 open 311 show wait 4000 show; ok "update without a file" 'has "| speedcam.zip" || has "USB를 찾지 못했어요"'
cp /z/speedcam.zip /fs/usb0/; hmi press 3204 open 311 wait 8000 show leave 311 open 310 show; ok "update" 'has "| 업데이트가 끝났어요" && has "| 카메라: 2027.1.1, 39,700곳" && cmp -s $H/cameras.bin /o/test/cam-base.bin.cameras'
hmi open 310 quit; ok "ends in order" 'has "app again after quit"'
rm $D/armed; hmi; ok "not armed" 'has "HMI no app"'
echo == log; cat /fs/ram3/nbt-hudmenu/log; echo; echo "$N checks, $BAD failed"; [ $BAD = 0 ]