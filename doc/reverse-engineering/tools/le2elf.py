#!/usr/bin/env python3
"""Convert a DOS/4GW-bound LE executable into a flat ELF32 for disassemblers.

Each LE object is placed at its preferred base address, internal fixups are
applied against those bases, and the result is written as an ELF32 i386
executable with one PT_LOAD segment and one section per object. Selectors in
16:32 fixups are written as 0 (flat model).

Usage: le2elf.py INPUT.EXE OUTPUT.elf
"""

import struct
import sys

OBJ_READ, OBJ_WRITE, OBJ_EXEC = 0x1, 0x2, 0x4


def find_le_header(data):
    off = data.find(b"LE\x00\x00")
    if off < 0:
        raise SystemExit("no LE header found")
    return off


def find_inner_mz(data, le):
    """Binding prepends the DOS/4GW stub, so the LE data-pages offset is relative
    to the MZ header whose e_lfanew points at the LE header, not to the file."""
    i = 0
    while True:
        i = data.find(b"MZ", i)
        if i < 0 or i > le:
            raise SystemExit("no MZ header points at the LE header")
        if struct.unpack_from("<I", data, i + 0x3C)[0] + i == le:
            return i
        i += 1


def parse(data):
    le = find_le_header(data)
    u32 = lambda o: struct.unpack_from("<I", data, le + o)[0]
    hdr = {
        "num_pages": u32(0x14),
        "eip_obj": u32(0x18),
        "eip": u32(0x1C),
        "page_size": u32(0x28),
        "last_page_size": u32(0x2C),
        "obj_table": le + u32(0x40),
        "num_objs": u32(0x44),
        "obj_page_table": le + u32(0x48),
        "fixup_page_table": le + u32(0x68),
        "fixup_record_table": le + u32(0x6C),
        "data_pages": find_inner_mz(data, le) + u32(0x80),
    }

    objects = []
    for i in range(hdr["num_objs"]):
        vsize, base, flags, page_index, page_count, _ = struct.unpack_from(
            "<6I", data, hdr["obj_table"] + i * 24)
        objects.append({"vsize": vsize, "base": base, "flags": flags,
                        "page_index": page_index, "page_count": page_count})

    # LE object page table: 4 bytes per page, 24-bit page number then a flags byte.
    page_numbers = []
    for i in range(hdr["num_pages"]):
        b = data[hdr["obj_page_table"] + i * 4: hdr["obj_page_table"] + i * 4 + 4]
        page_numbers.append((b[0] << 16) | (b[1] << 8) | b[2])

    fixup_offsets = struct.unpack_from(
        "<%dI" % (hdr["num_pages"] + 1), data, hdr["fixup_page_table"])
    return hdr, objects, page_numbers, fixup_offsets


def load_objects(data, hdr, objects, page_numbers):
    page_size = hdr["page_size"]
    images = []
    for obj in objects:
        size = max(obj["vsize"], obj["page_count"] * page_size)
        img = bytearray(size)
        file_bytes = 0
        for p in range(obj["page_count"]):
            logical = obj["page_index"] - 1 + p
            phys = page_numbers[logical]
            length = page_size
            if logical == hdr["num_pages"] - 1:
                length = hdr["last_page_size"]
            src = hdr["data_pages"] + (phys - 1) * page_size
            img[p * page_size: p * page_size + length] = data[src: src + length]
            file_bytes = p * page_size + length
        images.append((img, file_bytes))
    return images


def apply_fixups(data, hdr, objects, images, fixup_offsets):
    page_size = hdr["page_size"]
    counts = {}
    unhandled = 0

    # Map logical page -> (object index, offset of page within object).
    page_owner = {}
    for oi, obj in enumerate(objects):
        for p in range(obj["page_count"]):
            page_owner[obj["page_index"] - 1 + p] = (oi, p * page_size)

    for page in range(hdr["num_pages"]):
        if page not in page_owner:
            continue
        oi, page_off = page_owner[page]
        img = images[oi][0]
        pos = hdr["fixup_record_table"] + fixup_offsets[page]
        end = hdr["fixup_record_table"] + fixup_offsets[page + 1]
        while pos < end:
            src_type = data[pos]
            flags = data[pos + 1]
            pos += 2
            has_list = src_type & 0x10
            if has_list:
                count = data[pos]
                pos += 1
            else:
                srcoff = struct.unpack_from("<h", data, pos)[0]
                pos += 2

            if flags & 0x3 != 0:
                raise SystemExit("import fixups not supported (flags 0x%02x)" % flags)
            if flags & 0x40:
                tobj = struct.unpack_from("<H", data, pos)[0]
                pos += 2
            else:
                tobj = data[pos]
                pos += 1
            kind = src_type & 0x0F
            toff = 0
            if kind != 0x02:  # selector-only fixups carry no offset
                if flags & 0x10:
                    toff = struct.unpack_from("<I", data, pos)[0]
                    pos += 4
                else:
                    toff = struct.unpack_from("<H", data, pos)[0]
                    pos += 2
            if flags & 0x04:
                if flags & 0x20:
                    toff += struct.unpack_from("<I", data, pos)[0]
                    pos += 4
                else:
                    toff += struct.unpack_from("<H", data, pos)[0]
                    pos += 2

            if has_list:
                sources = struct.unpack_from("<%dh" % count, data, pos)
                pos += 2 * count
            else:
                sources = (srcoff,)

            target = objects[tobj - 1]["base"] + toff
            for s in sources:
                at = page_off + s
                if at < 0 or at >= len(img):
                    unhandled += 1
                    continue
                if kind == 0x07:  # 32-bit offset
                    struct.pack_into("<I", img, at, target & 0xFFFFFFFF)
                elif kind == 0x08:  # 32-bit self-relative
                    va = objects[oi]["base"] + at
                    struct.pack_into("<i", img, at, target - (va + 4))
                elif kind == 0x06:  # 16:32 pointer, flat selector
                    struct.pack_into("<IH", img, at, target & 0xFFFFFFFF, 0)
                elif kind == 0x05:  # 16-bit offset
                    struct.pack_into("<H", img, at, target & 0xFFFF)
                elif kind == 0x02:  # 16-bit selector
                    struct.pack_into("<H", img, at, 0)
                else:
                    unhandled += 1
                    continue
                counts[kind] = counts.get(kind, 0) + 1
    return counts, unhandled


def write_elf(path, hdr, objects, images):
    names = [(".obj%d" % (i + 1)).encode() for i in range(len(objects))]
    shstrtab = b"\x00" + b"\x00".join(names) + b"\x00.shstrtab\x00"
    name_offsets, o = [], 1
    for n in names:
        name_offsets.append(o)
        o += len(n) + 1
    shstrtab_name = o

    ehsize, phentsize, shentsize = 52, 32, 40
    phoff = ehsize
    data_off = phoff + phentsize * len(objects)
    data_off = (data_off + 0xFFF) & ~0xFFF
    blobs, offsets = [], []
    for img, file_bytes in images:
        offsets.append(data_off)
        blobs.append(bytes(img[:file_bytes]))
        data_off += (file_bytes + 0xFFF) & ~0xFFF
    shstr_off = data_off
    shoff = (shstr_off + len(shstrtab) + 3) & ~3

    entry = objects[hdr["eip_obj"] - 1]["base"] + hdr["eip"]
    out = bytearray()
    out += b"\x7fELF" + bytes([1, 1, 1, 0]) + bytes(8)
    out += struct.pack("<HHIIIIIHHHHHH", 2, 3, 1, entry, phoff, shoff, 0,
                       ehsize, phentsize, len(objects), shentsize,
                       len(objects) + 2, len(objects) + 1)
    for obj, (img, file_bytes), off in zip(objects, images, offsets):
        pflags = ((4 if obj["flags"] & OBJ_READ else 0) |
                  (2 if obj["flags"] & OBJ_WRITE else 0) |
                  (1 if obj["flags"] & OBJ_EXEC else 0))
        out += struct.pack("<8I", 1, off, obj["base"], obj["base"], file_bytes,
                           max(obj["vsize"], file_bytes), pflags, 0x1000)
    out += bytes(offsets[0] - len(out))
    for blob, off in zip(blobs, offsets):
        out += bytes(off - len(out)) + blob
    out += bytes(shstr_off - len(out)) + shstrtab
    out += bytes(shoff - len(out))
    out += bytes(shentsize)  # null section
    for i, (obj, (img, file_bytes), off) in enumerate(zip(objects, images, offsets)):
        shflags = 0x2 | (0x1 if obj["flags"] & OBJ_WRITE else 0) | (
            0x4 if obj["flags"] & OBJ_EXEC else 0)
        out += struct.pack("<10I", name_offsets[i], 1, shflags, obj["base"], off,
                           file_bytes, 0, 0, 16, 0)
    out += struct.pack("<10I", shstrtab_name, 3, 0, 0, shstr_off, len(shstrtab),
                       0, 0, 1, 0)
    with open(path, "wb") as f:
        f.write(out)
    return entry


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    data = open(sys.argv[1], "rb").read()
    hdr, objects, page_numbers, fixup_offsets = parse(data)
    images = load_objects(data, hdr, objects, page_numbers)
    counts, unhandled = apply_fixups(data, hdr, objects, images, fixup_offsets)
    entry = write_elf(sys.argv[2], hdr, objects, images)
    for i, o in enumerate(objects):
        print("obj%d base 0x%08x vsize 0x%08x flags 0x%04x pages %d" % (
            i + 1, o["base"], o["vsize"], o["flags"], o["page_count"]))
    print("data pages at file offset 0x%x, page size 0x%x" % (
        hdr["data_pages"], hdr["page_size"]))
    print("fixups applied by type:", {hex(k): v for k, v in sorted(counts.items())},
          "unhandled:", unhandled)
    print("entry 0x%08x" % entry)


if __name__ == "__main__":
    main()
