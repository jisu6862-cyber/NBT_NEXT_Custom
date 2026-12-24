#!/bin/sh
# mkstub.sh <syms file> <soname> <out .so>: a link-time stand-in for a car library (names and object sizes only;
# the car's real library is loaded at run time). asm labels keep names that are not C identifiers.
syms=$1; soname=$2; out=$3
c=/tmp/stub_$soname.c
awk '$1=="FUNC" || $1=="NOTYPE" { printf "void f%d(void) __asm__(\"%s\"); void f%d(void){}\n", NR, $2, NR }
     $1=="OBJECT" { n=$3; if (n<1) n=4; printf "char o%d[%d] __asm__(\"%s\");\n", NR, n, $2 }' "$syms" > $c
gcc -m32 -w -fPIC -shared -nostdlib -fno-builtin -Wl,-soname,$soname -Wl,--hash-style=sysv -o "$out" $c
