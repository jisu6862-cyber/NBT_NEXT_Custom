#!/bin/sh
# build.sh <patched gcc source> <build dir> <prefix>: cross GCC 8.5 (C, C++17) for i386-pc-nto-qnx6.5.0
set -e
SRC=$1; OBJ=$2; PFX=$3; T=i386-pc-nto-qnx6.5.0; SYS=$PFX/$T/sysroot; S=/opt/qnx65; J=$(nproc)
mkdir -p $OBJ $SYS/usr/include $SYS/usr/lib $PFX/$T/bin
cp -r $S/include/. $SYS/usr/include/
cp -P $S/lib/lib*.so* $S/lib/libqnxextra.a $SYS/usr/lib/
for t in ar as ld nm ranlib strip readelf objdump objcopy; do ln -sf /usr/bin/$t $PFX/$T/bin/$t; done
cp $S/lib/crt_qnx.o $SYS/usr/lib/crt1.o
gcc -m32 -O2 -fPIC -ffreestanding -fno-stack-protector -fcf-protection=none -fno-asynchronous-unwind-tables -c "$(dirname "$0")/soinit.c" -o $SYS/usr/lib/soinit.o
ld -m elf_i386 -shared -z noseparate-code -z norelro --verbose | awk '/^=====/{n++; next} n==1' | \
  awk '/^  \.(init|fini)_array/ {k=($1 ~ /init/) ? "ctors" : "dtors"; print "  .qnx_" k " :"; print "  {"; print "    PROVIDE_HIDDEN (__qnx_" k "_start = .);"; getline; next_=1; sec=k; next}
       sec!="" && /^  }/ {print "    PROVIDE_HIDDEN (__qnx_" sec "_end = .);"; sec=""} {print}' > $SYS/usr/lib/qnx-so.ld
cd $OBJ
# position independent: the static libstdc++ also goes into our .so files
export CFLAGS_FOR_TARGET="-O2 -fPIC" CXXFLAGS_FOR_TARGET="-O2 -fPIC"
[ -f Makefile ] || $SRC/configure --target=$T --prefix=$PFX --with-sysroot=$SYS --with-build-sysroot=$SYS \
  --with-gnu-as --with-gnu-ld --with-as=/usr/bin/as --with-ld=/usr/bin/ld --with-arch=i686 --with-tune=generic \
  --enable-languages=c,c++ --enable-threads=posix --disable-tls --enable-initfini-array --enable-__cxa_atexit \
  --disable-shared --enable-static --disable-multilib --disable-nls --disable-libssp --disable-libquadmath --disable-libgomp \
  --disable-libatomic --disable-libitm --disable-libsanitizer --disable-libvtv --disable-libmpx --disable-decimal-float \
  --disable-lto --disable-bootstrap --disable-werror --disable-libstdcxx-pch --disable-wchar_t --enable-clocale=generic \
  --enable-libstdcxx-time=yes --disable-libstdcxx-filesystem-ts --with-pic MAKEINFO=true > configure.out 2>&1
for g in ${STEPS:-all-gcc all-target-libgcc all-target-libstdc++-v3}; do
  echo "== $g"; make -j$J MAKEINFO=true $g > log.$g 2>&1 || { grep -nE 'error:|Error [0-9]|undefined ref|\*\*\*' log.$g | head -${ERRS:-25}; exit 1; }
done
if [ -z "$STEPS" ]; then
  make MAKEINFO=true install-gcc install-target-libgcc install-target-libstdc++-v3 > log.install 2>&1 || { tail -20 log.install; exit 1; }
  find $PFX/bin $PFX/libexec -type f -exec strip {} + 2>/dev/null || true
  rm -rf $PFX/share
fi
echo "== done"
