#!/usr/bin/env python3
"""Print values stored at a virtual address of an ELF made by le2elf.py.

Usage: tools/readva.py ELF VA COUNT FORMAT [STRIDE]

  FORMAT is a Python struct format for one entry, little-endian is implied
  (e.g. "h" = int16, "I" = uint32, "14i" = 14 x int32, "s" = raw bytes).
  COUNT entries are printed, STRIDE bytes apart (default: the entry size).

Addresses past the end of a segment's file data are BSS: they read as zero
here because the game fills them at run time.
"""
import struct
import sys


def segments(data):
    phoff, = struct.unpack_from("<I", data, 0x1C)
    phnum, = struct.unpack_from("<H", data, 0x2C)
    return [struct.unpack_from("<8I", data, phoff + 32 * i) for i in range(phnum)]


def read(data, segs, va, size):
    for _, off, vaddr, _, filesz, memsz, _, _ in segs:
        if vaddr <= va and va + size <= vaddr + memsz:
            start = va - vaddr
            chunk = data[off + start: off + min(start + size, filesz)] if start < filesz else b""
            return chunk + bytes(size - len(chunk))
    raise SystemExit("0x%x is not inside any segment" % va)


def main():
    if len(sys.argv) not in (5, 6):
        raise SystemExit(__doc__)
    data = open(sys.argv[1], "rb").read()
    segs = segments(data)
    va, count, fmt = int(sys.argv[2], 0), int(sys.argv[3], 0), "<" + sys.argv[4]
    size = struct.calcsize(fmt)
    stride = int(sys.argv[5], 0) if len(sys.argv) == 6 else size
    for i in range(count):
        values = struct.unpack(fmt, read(data, segs, va + i * stride, size))
        print("%4d @0x%06x: %s" % (i, va + i * stride, " ".join(str(v) for v in values)))


if __name__ == "__main__":
    main()
