#!/bin/sh
# libstdc++ configuration for the QNX target: no wide characters, no TLS, no gthreads, no extern templates (so
# std::string and friends are instantiated in our objects, nothing from libstdc++.so is needed), no uchar/NLS.
set -e
f=/w/cxxcfg/bits/c++config.h
cp /usr/include/i386-linux-gnu/c++/12/bits/c++config.h $f
sed -i \
  -e 's/^# define _GLIBCXX_EXTERN_TEMPLATE 1$/# define _GLIBCXX_EXTERN_TEMPLATE 0/' \
  -e 's/^#define _GLIBCXX_HAVE_TLS 1$/\/* QNX: no TLS *\//' \
  -e 's/^#define _GLIBCXX_HAVE_UCHAR_H 1$/\/* QNX: no uchar.h *\//' \
  -e 's/^#define _GLIBCXX_HAS_GTHREADS 1$/\/* QNX: no gthreads *\//' \
  -e 's/^#define _GLIBCXX_USE_C11_UCHAR_CXX11 1$/\/* off *\//' \
  -e 's/^#define _GLIBCXX_USE_NLS 1$/\/* off *\//' \
  -e 's/^#define _GLIBCXX_USE_UCHAR_C8RTOMB_MBRTOC8_CXX20 1$/\/* off *\//' \
  -e 's/^#define _GLIBCXX_USE_UCHAR_C8RTOMB_MBRTOC8_FCHAR8_T 1$/\/* off *\//' \
  -e 's/^#define _GLIBCXX_USE_WCHAR_T 1$/\/* QNX: wchar off *\//' \
  -e 's/^#define _GLIBCXX_HAVE_AT_QUICK_EXIT 1$/\/* off *\//' \
  -e 's/^#define _GLIBCXX_HAVE_QUICK_EXIT 1$/\/* off *\//' \
  $f
grep -c 'QNX' $f
