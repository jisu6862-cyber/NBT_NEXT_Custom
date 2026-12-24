# cphud with the new environment, next to the one the old script built: same code?
set -e
W=/w; T=i386-pc-nto-qnx6.5.0; mkdir -p /tmp/c; cd /tmp/c
O=""
for s in $W/cphud/cphud.cpp $W/nbtc/ref/dsi_client.cpp $W/nbtc/ref/most/client.cpp; do
  o=$(basename $s .cpp).o
  qnx-lite-g++ -std=gnu++11 -O2 -g0 -DNDEBUG -DNBTC_F07 -I$W/nbtc/ref -I$W/cphud -I$W/cphud/st1ng -c $s -o $o; O="$O $o"
done
qnx-lite-g++ -s -o cphud $O
qnx-check cphud $W/out/cphud || true
ls -l cphud $W/out/cphud
for f in cphud $W/out/cphud; do echo "$f"; readelf -lW $f | grep -E 'LOAD|interp' ; readelf -SW $f | grep -E ' \.(text|rodata|data|bss) ' ; done
for o in $O; do cmp $o $W/out/obj/cphud/$o && echo "same object: $o"; done
