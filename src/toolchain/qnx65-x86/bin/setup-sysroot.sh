#!/bin/sh
# image build step: link stubs (names and sizes only) for the car's libraries, start code, tool names
set -e
S=/opt/qnx65; T=i386-pc-nto-qnx6.5.0
mkdir -p $S/lib
stub() { # <syms> <soname> <plain name>
  awk '$1=="FUNC" || $1=="NOTYPE" { printf "void f%d(void) __asm__(\"%s\"); void f%d(void){}\n", NR, $2, NR }
       $1=="OBJECT" { n=$3; if (n<1) n=4; printf "char o%d[%d] __asm__(\"%s\");\n", NR, n, $2 }' $S/syms/$1 > /tmp/stub.c
  gcc -m32 -w -fPIC -shared -nostdlib -fno-builtin -Wl,-soname,$2 -Wl,--hash-style=sysv -o $S/lib/$2 /tmp/stub.c
  ln -sf $2 $S/lib/$3; }
stub libc.syms libc.so.3 libc.so
stub libm.syms libm.so.2 libm.so
stub libusbdi.syms libusbdi.so.2 libusbdi.so
stub libsocket.syms libsocket.so.3 libsocket.so
# -lc: the car's libc.so.3, then what it lacks (popen)
gcc -m32 -c $S/rt/crt_qnx.S -o $S/lib/crt_qnx.o
gcc -m32 -O2 -fPIC -fno-builtin -fno-stack-protector -fcf-protection=none -fno-asynchronous-unwind-tables -nostdinc -isystem $(gcc -print-file-name=include) -isystem $S/include -c $S/rt/qnxextra.c -o $S/lib/qnxextra.o
ar rcs $S/lib/libqnxextra.a $S/lib/qnxextra.o
rm -f $S/lib/libc.so; echo "GROUP ( libc.so.3 libqnxextra.a )" > $S/lib/libc.so
chmod 755 $S/bin/*
$S/bin/qnx-lite-g++ -std=gnu++11 -c $S/rt/cxxrt.cpp -o $S/lib/cxxrt.o
$S/bin/qnx-lite-g++ -std=gnu++11 -fPIC -c $S/rt/cxxrt.cpp -o $S/lib/cxxrtS.o
gcc -m32 -O2 -fPIC -ffreestanding -fno-stack-protector -fcf-protection=none -fno-asynchronous-unwind-tables -c $S/rt/soinit.c -o $S/lib/soinit.o
ld -m elf_i386 -shared -z noseparate-code -z norelro --verbose | awk '/^=====/{n++; next} n==1' | \
  awk '/^  \.init_array/ {print "  .qnx_ctors :"; print "  {"; print "    PROVIDE_HIDDEN (__qnx_ctors_start = .);"; sec=1; getline; next}
       sec && /^  }/ {print "    PROVIDE_HIDDEN (__qnx_ctors_end = .);"; sec=0} {print}' > $S/lib/qnx-so.ld
grep -A8 qnx_ctors $S/lib/qnx-so.ld
# std::map/set/list/unordered_*: the few pure-computation objects of GCC's own libstdc++ (no C library state, no TLS)
A=$(g++ -m32 -print-file-name=libstdc++.a); mkdir -p /tmp/lite && cd /tmp/lite
for o in $(ar t $A | grep -xE '(tree|list|list-aux|list-aux-2|list_associated|list_associated-2|hashtable_c\+\+0x|hash_bytes|hash_c\+\+0x)\.o'); do
  ar x $A $o
  if readelf -SW $o | grep -qE '\.(tdata|tbss)'; then echo "skip $o (TLS)"; else ar qc $S/lib/libcxxlite.a $o; fi
done
ranlib $S/lib/libcxxlite.a; echo "cxxlite: $(ar t $S/lib/libcxxlite.a | tr '\n' ' ')"; cd /
for t in ar nm ranlib strip readelf objdump objcopy as ld; do ln -sf /usr/bin/$t $S/bin/$T-$t; done
