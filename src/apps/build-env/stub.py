"""Link stand-in for a firmware library whose section headers the boot image left out (user 2026-12-18): the names
and kinds of its exported dynamic symbols, read through the program headers, as C source for a 32-bit stub library
of the same soname. Only for linking: the emulator and the car load their own library.

  python3 stub.py <library> <out.c>
"""
import struct
import sys


def exports(data):
    phoff, = struct.unpack_from('<I', data, 28)
    phentsize, phnum = struct.unpack_from('<HH', data, 42)
    loads, dynamic = [], None
    for i in range(phnum):
        p_type, p_offset, p_vaddr, _, p_filesz, _, _, _ = struct.unpack_from('<8I', data, phoff + i * phentsize)
        if p_type == 1:
            loads.append((p_vaddr, p_offset, p_filesz))
        elif p_type == 2:
            dynamic = (p_offset, p_filesz)

    def at(vaddr):
        for v, o, n in loads:
            if v <= vaddr < v + n:
                return o + vaddr - v
        raise ValueError('address outside the file: %x' % vaddr)

    tags = {}
    o, n = dynamic
    for i in range(0, n, 8):
        tag, value = struct.unpack_from('<iI', data, o + i)
        if tag == 0:
            break
        tags.setdefault(tag, value)
    strtab, symtab, hashtab = at(tags[5]), at(tags[6]), at(tags[4])
    count, = struct.unpack_from('<I', data, hashtab + 4)   # DT_HASH nchain = number of symbols
    soname = data[strtab + tags[14]:data.index(b'\0', strtab + tags[14])].decode()
    out = []
    for i in range(1, count):
        name, _, size, info, _, shndx = struct.unpack_from('<IIIBBH', data, symtab + i * 16)
        if shndx == 0 or info >> 4 == 0:     # undefined or local
            continue
        text = data[strtab + name:data.index(b'\0', strtab + name)].decode()
        out.append((text, info & 15, size, info >> 4))
    return soname, out


def main(library, target):
    soname, symbols = exports(open(library, 'rb').read())
    lines = ['/* stub of %s */' % soname]
    for i, (name, kind, size, bind) in enumerate(symbols):
        weak = ' __attribute__((weak))' if bind == 2 else ''
        if kind == 1:
            lines.append('char s%d[%d] __asm__("%s")%s;' % (i, max(size, 1), name, weak))
        else:
            lines.append('void f%d(void) __asm__("%s")%s; void f%d(void) {}' % (i, name, weak, i))
    open(target, 'w').write('\n'.join(lines) + '\n')
    print(soname)


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
