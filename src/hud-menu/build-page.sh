# the page's library in qnx65-x86: /o = hudmenu-2701, /d = idrive-diag (the car's two framework libraries in carlib). $1 = emu: the emulator's paths
set -e; T=i386-pc-nto-qnx6.5.0; mkdir -p /tmp/l; O=/o/payload/app; D=
if [ "$1" = emu ]; then O=/o/out-emu; mkdir -p $O; D='-DAA="/var/tmp/hudmenu/" -DRAM="/var/tmp/"'; fi
stub() { l=$1; shift; i=0; : > /tmp/l/s.c; for n in "$@"; do i=$((i+1)); echo "void f$i(void) __asm__(\"$n\"); void f$i(void){}" >> /tmp/l/s.c; done
  gcc -m32 -w -fPIC -shared -nostdlib -Wl,-soname,$l -Wl,--hash-style=sysv -o /tmp/l/$l /tmp/l/s.c; }
stub libCoreFramework.A.so _ZN3bmw11BasicStringIcEC1EPKc _ZN3bmw11BasicStringIcED1Ev _ZN3bmw11BasicStringItEC1EPKt _ZN3bmw11BasicStringItED1Ev _ZN3bmw6ParcelC1Eb _ZNK3bmw6Parcel8readBoolERb
A=_ZN3bmw9PluginApp
stub libAppFramework.A.so ${A}10addHandlerEjRKNS_8DelegateIbRKNS_6ParcelEvvvEE ${A}10addHandlerEjjRKNS_8DelegateIbRKNS_6ParcelEvvvEE \
  ${A}11setPropertyEjjRKNS_6ParcelE ${A}11updateModelEjRKNS_11BasicStringItEE ${A}4postEPNS_8RunnableEj ${A}4stopEv ${A}5startEv \
  ${A}C1ERNS_11IDispatcherENS_11BasicStringIcEERKNS_6BundleES7_ ${A}D1Ev
echo '{ global: pluginAppInfo; local: *; };' > /tmp/l/v
eval qnx-lite-g++ -std=gnu++11 -O2 -fPIC -Wall -Wextra -shared -fvisibility=hidden -Wl,-z,defs -Wl,--version-script=/tmp/l/v -Wl,-u,pluginAppInfo "$(echo "$D" | sed "s/-D[A-Z]*=\"[^\"]*\"/'&'/g")" \
  -o $O/libHudMenu.so /o/src/hud_menu_plugin.cpp /tmp/l/libAppFramework.A.so /tmp/l/libCoreFramework.A.so
$T-strip $O/libHudMenu.so
python3 -I /o/src/make_page.py $O
for l in App Core; do readelf -W --dyn-syms /d/carlib/lib${l}Framework.A.so | awk '$7!="UND"{print $8}'; done | sort -u > /tmp/l/car
m=$(readelf -W --dyn-syms $O/libHudMenu.so | awk '$7=="UND" && $8 ~ /^_ZN/{print $8}' | sort -u | comm -23 - /tmp/l/car); [ -z "$m" ] && echo "OK   the car's framework has every name" || { echo "FAIL: the car lacks $m"; exit 1; }
readelf -dW $O/libHudMenu.so | grep -E 'NEEDED'; readelf -W --dyn-syms $O/libHudMenu.so | awk 'NR>3{print $7,$8}' | sort | tr '\n' ';'; echo
readelf -dW $O/libHudMenu.so | grep -q TEXTREL && { echo 'FAIL: text relocations'; exit 1; }
ls -l $O