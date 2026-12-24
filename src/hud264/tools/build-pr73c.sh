#!/bin/sh
# build-pr73c.sh (12-18: PR 73 nbt_cluster + F07 fit; copy of build-nbtc.sh) <program> <source>... : C++ for QNX 6.5 x86 (the NBT) with the stock i386 GCC 12 and our QNX headers.
# Objects go to /w/out/obj/<program>/, the program to /w/out/<program>.
set -e
W=/w
P=$1; shift
GI=$(gcc -print-file-name=include)
INC="-nostdinc -nostdinc++ -isystem $W/cxxcfg -isystem /usr/include/c++/12 -isystem /usr/include/i386-linux-gnu/c++/12
     -isystem /usr/include/c++/12/backward -isystem $W/qnxinc -isystem $GI
     -I$W/pr73c/ref -I$W/pr73c"
FL="-m32 -march=i686 -O2 -g0 -Wall -Wno-unused-function -Wno-maybe-uninitialized -fno-exceptions -fno-rtti
    -fno-threadsafe-statics -fno-stack-protector -fno-pie -fno-pic -fcf-protection=none -fno-asynchronous-unwind-tables
    -fno-unwind-tables -ffunction-sections -fdata-sections -fno-math-errno -fno-builtin-sin -fno-builtin-cos -fno-builtin-sincos
    -U__linux__ -U__linux -Ulinux -U__gnu_linux__ -U__unix__ -U__unix -Uunix -D__QNXNTO__ -D__QNX__ -D_QNX_SOURCE
    -D__LITTLEENDIAN__ -DNDEBUG -DNBTC_F07"
O=$W/out/obj/$P
mkdir -p $O $W/out/lib
[ -f $W/out/lib/libc.so.3 ] || sh $W/tools/mkstub.sh $W/carlib/libc.syms libc.so.3 $W/out/lib/libc.so.3
[ -f $W/out/lib/libm.so.2 ] || sh $W/tools/mkstub.sh $W/carlib/libm.syms libm.so.2 $W/out/lib/libm.so.2
[ -f $W/out/lib/libsocket.so.3 ] || sh $W/tools/mkstub.sh $W/carlib/libsocket.syms libsocket.so.3 $W/out/lib/libsocket.so.3
gcc -m32 -c $W/rt/crt_qnx.S -o $O/crt_qnx.o
OBJS=""
for s in $W/rt/cxxrt.cpp "$@"; do
  o=$O/$(basename "$s" | sed 's/\.[^.]*$//').o
  g++ -std=gnu++11 $FL $INC -c "$s" -o "$o"
  OBJS="$OBJS $o"
done
ld -m elf_i386 -o $W/out/$P --hash-style=sysv --build-id=none -z noexecstack -z norelro -z noseparate-code \
   --gc-sections -dynamic-linker /usr/lib/ldqnx.so.2 $O/crt_qnx.o $OBJS \
   -L$W/out/lib -l:libsocket.so.3 -l:libm.so.2 -l:libc.so.3 $(gcc -m32 -print-libgcc-file-name)
strip $W/out/$P
ls -l $W/out/$P
readelf -dW $W/out/$P | grep NEEDED
# anything left undefined that none of the car libraries exports is a load failure on the car
readelf -sW --dyn-syms $W/out/$P | awk '$7=="UND" && $8!="" {print $8}' | sort -u > /tmp/und.txt
cat $W/carlib/libc.syms $W/carlib/libm.syms $W/carlib/libsocket.syms | awk '{print $2}' | sort -u > /tmp/have.txt
missing=$(comm -23 /tmp/und.txt /tmp/have.txt)
if [ -n "$missing" ]; then echo "NOT IN CAR LIBS:"; echo "$missing"; exit 3; fi
echo "all undefined symbols are in the car's libc/libm/libsocket"
