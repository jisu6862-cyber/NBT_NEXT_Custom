#!/usr/bin/env python3
"""qcc's options for gcc 4.4.2 (-V..., -lang-c++, -Wc,...) passed on to our GCC 8.5 QNX cross compiler."""
import os
import sys

args, cxx = [], False
for a in sys.argv[1:]:
    if a.startswith('-V'):
        cxx = cxx or 'cpp' in a
    elif a == '-lang-c++':
        cxx = True
    elif a.startswith('-Wc,'):
        args += a[4:].split(',')
    else:
        args.append(a)
cc = '/opt/qnxgcc/bin/i386-pc-nto-qnx6.5.0-' + ('g++' if cxx else 'gcc')
extra = ['-fno-sized-deallocation'] if cxx else []   # gcc 4.4 has no sized operator delete; the car's libcpp-ne neither
os.execv(cc, [cc, '-Wno-error', '-include', '/b/qnx65-extra.h', '-idirafter', '/b/inc'] + extra + args)
