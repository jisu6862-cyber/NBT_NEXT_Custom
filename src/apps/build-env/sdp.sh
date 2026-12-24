#!/bin/sh
# A stand-in for the QNX SDP 6.5.0 folder layout myNBT's build scripts expect (user 2026-12-18: no SDP here), made of
# our own GCC 8.5 QNX cross compiler. Runtime libraries: the firmware's own, from the emulator image (/libs).
set -e
S=/sdp; X=/opt/qnxgcc/bin/i386-pc-nto-qnx6.5.0; B=/opt/qnxgcc/i386-pc-nto-qnx6.5.0/bin
mkdir -p $S/target/qnx6/x86/lib $S/target/qnx6/usr/include
# the boot image keeps no section headers in its libraries, which the linker needs: stubs of their exported names
for l in libc.so.3 libcpp-ne.so.4 libm.so.2 libsocket.so.3; do
  so=$(python3 /b/stub.py /libs/$l /tmp/$l.c)
  gcc -m32 -w -fPIC -shared -nostdlib -Wl,-soname,$so -Wl,--hash-style=sysv -o $S/target/qnx6/x86/lib/$l /tmp/$l.c
done
tool() { for f in $2 $2.exe; do printf '#!/bin/sh\nexec %s "$@"\n' "$3" > $1/$f; chmod 755 $1/$f; done; }
nmtool=$( [ -x $B/nm ] && echo $B/nm || echo nm ); retool=$( [ -x $B/readelf ] && echo $B/readelf || echo readelf )
for h in win32 linux; do
  d=$S/host/$h/x86/usr/bin; mkdir -p $d
  tool $d ntox86-g++ "$X-g++ -Wno-error -fno-sized-deallocation -include /b/qnx65-extra.h -idirafter /b/inc"
  tool $d ntox86-gcc "$X-gcc -Wno-error -include /b/qnx65-extra.h -idirafter /b/inc"
  tool $d ntox86-nm "$nmtool"
  tool $d ntox86-readelf "$retool"
  tool $d ntox86-strip "$( [ -x $B/strip ] && echo $B/strip || echo strip )"
  for f in qcc qcc.exe; do cp /b/qcc.py $d/$f; chmod 755 $d/$f; done
done
echo "stand-in SDP ready"
