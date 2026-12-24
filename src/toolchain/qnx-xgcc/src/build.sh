#!/bin/sh
# build: crt + program with the stock i386 GCC, linked for QNX's loader against a libc stub (soname libc.so.3)
set -e
cd /w/src
CF="-O2 -Wall -m32 -ffreestanding -fno-builtin -fno-stack-protector -fno-pie -fno-pic -fcf-protection=none -fno-asynchronous-unwind-tables -nostdinc -isystem $(gcc -print-file-name=include) -I."
mkdir -p ../out
gcc -m32 -fno-builtin -w -fPIC -shared -nostdlib -Wl,-soname,libc.so.3 -Wl,--hash-style=sysv -o ../out/libc.so.3 libc_stub.c
gcc $CF -c crt_qnx.S -o ../out/crt_qnx.o
for f in ${1:-hello} $2; do gcc $CF -c $f.c -o ../out/$f.o; done
ld -m elf_i386 -o ../out/${1:-hello} --hash-style=sysv --build-id=none -z noexecstack -z norelro -z noseparate-code \
   -dynamic-linker /usr/lib/ldqnx.so.2 ../out/crt_qnx.o ../out/${1:-hello}.o ${2:+../out/$2.o} -L../out -l:libc.so.3
file ../out/${1:-hello}
readelf -lW ../out/${1:-hello} | sed -n '/Program Headers/,/Section to/p'
readelf -dW ../out/${1:-hello} | grep -E 'NEEDED|HASH'