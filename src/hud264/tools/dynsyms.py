"""Exported dynamic symbols of an i386 ELF shared object that has no section headers (QNX /boot images).
Reads PT_DYNAMIC -> DT_HASH (symbol count), DT_SYMTAB, DT_STRTAB. Prints "<FUNC|OBJECT|...> <name>" per defined symbol."""
import struct, sys

f = open(sys.argv[1], 'rb').read()
phoff = struct.unpack_from('<I', f, 28)[0]
phnum = struct.unpack_from('<H', f, 44)[0]
loads, dyn = [], None
for i in range(phnum):
    t, off, va, pa, fs, ms, fl, al = struct.unpack_from('<8I', f, phoff + 32 * i)
    if t == 1:
        loads.append((va, off, fs))
    if t == 2:
        dyn = (off, fs)

def v2o(v):
    for va, off, fs in loads:
        if va <= v < va + fs:
            return off + v - va
    raise ValueError(hex(v))

d = {}
for i in range(0, dyn[1], 8):
    tag, val = struct.unpack_from('<iI', f, dyn[0] + i)
    if tag == 0:
        break
    d.setdefault(tag, val)
nsyms = struct.unpack_from('<I', f, v2o(d[4]) + 4)[0]   # DT_HASH nchain
sym, st = v2o(d[6]), v2o(d[5])
types = {0: 'NOTYPE', 1: 'OBJECT', 2: 'FUNC', 3: 'SECTION', 4: 'FILE', 6: 'TLS'}
out = []
for k in range(1, nsyms):
    name, value, size, info, other, shndx = struct.unpack_from('<IIIBBH', f, sym + 16 * k)
    if shndx == 0:
        continue
    bind = info >> 4
    if bind not in (1, 2):
        continue
    n = f[st + name: f.index(b'\0', st + name)].decode('latin-1')
    out.append('%s %s %d' % (types.get(info & 15, '?'), n, size))
for line in sorted(out, key=lambda s: s.split()[1]):
    print(line)
