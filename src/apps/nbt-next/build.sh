#!/bin/sh
# Builds everything that goes into iDrive together (user 2026-12-18): myNBT's own 5 apps, unchanged, and our DPF and
# Fault codes pages, in qnx65-x86-mynbt with the stand-in SDP. Results: /d/out/<app>/payload, one folder per app with
# every file the car gets (car\mynbt.ps1 install takes them from there).
#   /m = myNBT repository (read only), /d = this folder, /b = nbt_aa\mynbt-build, /libs = the firmware's libraries
#   sh /d/build.sh                     all 7
#   sh /d/build.sh dpf-status g-force  only these
MYNBT="acceleration-timer boost-sport g-force trip-and-fuel boost-and-torque"
OURS="dpf-status fault-codes nf-gauges"
sh /b/sdp.sh
export NBT_QNX650=/sdp QNX_CONFIGURATION=/sdp PYTHONDONTWRITEBYTECODE=1 PYTHONPATH=/b/pyshim
# FreeType cannot read the fonts through the Windows folder mount: build in a copy inside the container
rm -rf /w; mkdir /w; cp -r /m/. /w/; rm -rf /w/build
# this car's changes to myNBT's files (n47/, 12-18): Boost and Torque reads boost under F303 (N47 DDE7); Trip and Fuel
# follows iDrive's consumption unit and has a 50 L tank; TANK=70 before the command makes it 70 L
cp -r /d/n47/apps/. /w/apps/; cp -r /d/n47/platform/. /w/platform/   # the MOST interface version of older head units
export TANK=${TANK:-50}
sed -i "s/tank_litres = 50 /tank_litres = $TANK /" /w/apps/trip-and-fuel/page/models.hpp
cd /w
apps=${@:-$MYNBT $OURS}
for app in $apps; do rm -rf /d/out/$app; done
mkdir -p /d/out
show() {
  echo "== $1 exit $2"
  grep -E 'error|Error|undefined|Traceback' /d/out/$1.log | sort -u | head -8
}
# myNBT's apps first, from the untouched copy, each by its own build.py (as nbt_aa\mynbt-build\build.sh does)
for app in $apps; do
  case " $MYNBT " in *" $app "*) ;; *) continue ;; esac
  if [ $app = boost-and-torque ]; then
    { python3 apps/$app/page/build.py --fw /libs --out build/$app/page && python3 -B apps/$app/reader/build.py; } \
      > /d/out/$app.log 2>&1
  else
    python3 apps/$app/build.py --fw /libs > /d/out/$app.log 2>&1
  fi
  show $app $?
  mkdir -p /d/out/$app/payload && cp build/$app/page/payload/* /d/out/$app/payload/
  # Boost and torque's reader and the engine values it reads go in its folder too. N47 DDE7 (FreZZZeR nbtevo-diag
  # signals.py, Apache-2.0; 4841 and 4CF0 matched service 01 in this car 12-15): charge-air pressure 4841 x 0.091554 hPa,
  # ambient 4CF0 x 0.030518 hPa, both under F303. myNBT's N55 line was "12 4205 0.078125 4201 0.0390625".
  if [ $app = boost-and-torque ]; then
    cp build/$app/reader/nbt_boost /d/out/$app/payload/
    echo "12 4841 0.091554 4CF0 0.030518 F303" > /d/out/$app/payload/dids
  fi
  # Performance page: N47 scales (redline ~5000 rpm, 380 Nm at most): the smallest the page has
  if [ $app = boost-sport ]; then printf 'rpm=6000\nnm=500\n' > /d/out/$app/payload/scales.cfg; fi
done
# then ours: our 3 page files (second toolbar button), our apps and the reader
cp -r /d/overlay/. /w/; cp -r /d/apps/. /w/apps/; mkdir -p /w/reader; cp /d/reader/* /w/reader/
for app in $apps; do
  case " $OURS " in *" $app "*) ;; *) continue ;; esac
  python3 -B apps/cardiag/build.py $app --fw /libs > /d/out/$app.log 2>&1
  show $app $?
  cp -r build/$app /d/out/
done
rm -f /d/out/*/payload/symbols.txt
for app in $apps; do echo "-- $app: `ls /d/out/$app/payload 2>/dev/null | tr '\n' ' '`"; done
