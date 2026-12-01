#!/usr/bin/env python3
"""Map file offsets in an LE executable (as used by OpenApoc's extractor) to the virtual
addresses of the ELF made by le2elf.py, and back.

Usage: tools/fileoff2va.py bin/UFO2P.EXE OFFSET [OFFSET...]
       tools/fileoff2va.py bin/UFO2P.EXE --va VA [VA...]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import le2elf  # noqa: E402


def page_map(data):
    hdr, objects, page_numbers, _ = le2elf.parse(data)
    page_size = hdr["page_size"]
    pages = []  # (file start, length, va)
    for obj in objects:
        for p in range(obj["page_count"]):
            logical = obj["page_index"] - 1 + p
            length = page_size
            if logical == hdr["num_pages"] - 1:
                length = hdr["last_page_size"]
            src = hdr["data_pages"] + (page_numbers[logical] - 1) * page_size
            pages.append((src, length, obj["base"] + p * page_size))
    return pages


def main():
    data = open(sys.argv[1], "rb").read()
    pages = page_map(data)
    to_file = sys.argv[2] == "--va"
    for arg in sys.argv[3 if to_file else 2:]:
        value = int(arg, 0)
        for src, length, va in pages:
            if to_file and va <= value < va + length:
                print(f"va {value:#x} -> file {src + value - va:#x}")
                break
            if not to_file and src <= value < src + length:
                print(f"file {value:#x} -> va {va + value - src:#x}")
                break
        else:
            print(f"{arg}: not in any object page")


if __name__ == "__main__":
    main()
