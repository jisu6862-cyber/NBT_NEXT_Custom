#!/bin/sh
# The iDrive plugin libNbtAndroidAutoMain.so with our GCC (12-23), in image qnx65-x86-mynbt with myNBT's stand-in SDP.
#   /w = valinet-build, /b = mynbt-build (ro), /libs = the firmware's libraries (ro)
# Result: /w/plugin/ with the plugin, its XML and the two resource zips
sh /b/sdp.sh || exit 1
export PYTHONDONTWRITEBYTECODE=1
L=/sdp/target/qnx6/x86/lib; X=/sdp/host/linux/x86/usr/bin; B=/opt/qnxgcc/i386-pc-nto-qnx6.5.0/bin
[ -x $B/objcopy ] || B=/usr/bin
for l in libAppFramework.A libCoreFramework.A; do
  so=$(python3 /b/stub.py /libs/$l.so /tmp/$l.c) || exit 1
  gcc -m32 -w -fPIC -shared -nostdlib -Wl,-soname,$so -Wl,--hash-style=sysv -o $L/$l.so /tmp/$l.c || exit 1
done
rm -rf /tmp/p; cp -r /w/src/src/idrive /tmp/p; cd /tmp/p; mkdir -p /w/plugin
$X/ntox86-g++ -O2 -Wall -Wextra -fPIC -fno-exceptions -fno-rtti -c aa_entry_plugin.cpp -o a.o > log 2>&1 || { grep error log | head -30; exit 1; }
$X/ntox86-gcc -O2 -Wall -fPIC -c /w/plugin_init.c -o i.o || exit 1
$B/readelf -SW a.o | grep -E 'ctors|_array' | sed 's/^/  constructor section: /'
$B/objcopy --rename-section .ctors=nbt_ctors --rename-section .init_array=nbt_ctors a.o || exit 1
$X/ntox86-g++ -shared -nostdlib -Wl,-s,-z,defs -Wl,-soname,libNbtAndroidAutoMain.so -Wl,--hash-style=sysv -Wl,-init=nbt_plugin_init -Wl,-fini=nbt_plugin_fini \
  a.o i.o -o out.so -L$L -lAppFramework.A -lCoreFramework.A $L/libcpp-ne.so.4 $L/libc.so.3 -lgcc > log2 2>&1 || { head -20 log2; exit 1; }
cp out.so /w/plugin/libNbtAndroidAutoMain.so; cp NbtAndroidAuto.xml /w/plugin/
echo "== dynamic section"; $B/readelf -dW out.so | grep -vE 'STR|SYM|REL|PLT|NULL'
syms() { $B/readelf --dyn-syms -W $1 | awk '$7=="UND"&&$8{print $8}' | sed 's/@.*//' | sort -u; }
syms out.so > ours; syms /w/pub/libNbtAndroidAutoMain.so > theirs
echo "== imports only in ours:"; comm -23 ours theirs | tr '\n' ' '; echo; echo "== only in the published 12.13.37:"; comm -13 ours theirs | tr '\n' ' '; echo
ls -l out.so
