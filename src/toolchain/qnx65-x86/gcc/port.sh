#!/bin/sh
# port.sh <gcc source>: our x86 QNX 6.5 settings on an unmodified GCC 8.5.0
set -e
P=$(cd "$(dirname "$0")" && pwd); cd "$1"
cp $P/nto.h gcc/config/i386/nto.h
cp $P/gthr-posix.h libgcc/gthr-posix.h
# fixed-width types come from GCC itself
sed -i '/^i\[34567\]86-\*-nto-qnx\*)/,/;;/{s#i386/unix.h i386/nto.h#i386/unix.h glibc-stdint.h i386/nto.h#;s#^\tgas=yes#\tgas=yes\n\tuse_gcc_stdint=wrap\n\tdefault_use_cxa_atexit=yes#}' gcc/config.gcc
sed -i '/^i\[34567\]86-\*-nto-qnx\*)/,/;;/{s#extra_parts=crtbegin.o#extra_parts="crtbegin.o crtbeginS.o crtend.o crtendS.o"#;s#i386/t-nto#t-crtstuff-pic#}' libgcc/config.host
# libstdc++: 6.5 behaves as the old 6.x entry; the float/long double functions are all in the car's libm
F="ACOSF ASINF ATANF ATAN2F CEILF EXPF FABSF FLOORF FMODF FREXPF HYPOTF LDEXPF MODFF POWF SQRTF TANF TANHF
   ACOSL ASINL ATANL ATAN2L CEILL EXPL FABSL FLOORL FMODL FREXPL HYPOTL LDEXPL MODFL POWL SQRTL TANL TANHL"
sed -i 's/\*-qnx6\.1\* | \*-qnx6\.2\*)/*-qnx6.*)/' libstdc++-v3/configure
for f in $F; do printf '    $as_echo "#define HAVE_%s 1" >>confdefs.h\n' $f; done > /tmp/defs
sed -i '/^  \*-qnx6\.\*)/r /tmp/defs' libstdc++-v3/configure
grep -A6 'nto-qnx' gcc/config.gcc | grep -E 'stdint'; grep -A3 '86-\*-nto' libgcc/config.host; grep -c 'define HAVE_POWF 1' libstdc++-v3/configure
