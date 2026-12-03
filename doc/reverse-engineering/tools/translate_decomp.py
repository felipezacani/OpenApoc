"""Rewrite addresses in decompiled C of build B into build A's addresses, so the two can be diffed.

Usage: python3 -I tools/translate_decomp.py PAIRS.txt DATAMAP.txt IN.c > OUT.c

PAIRS.txt and DATAMAP.txt come from match_builds.py (-o, -m; A = reference build, B = the build
whose decompiled C is IN.c). FUN_xxxx and LAB_xxxx are renamed through the function pairs (labels
only when they are function entries), DAT_xxxx and bare 0x constants >= the smallest mapped data
address through the data map. Unmapped B addresses are marked with a "B" suffix.
"""
import re
import sys

pairs = {}
for line in open(sys.argv[1]):
    f = line.split()
    if len(f) >= 4 and f[2] != "-":
        pairs[int(f[2], 16)] = int(f[0], 16)
dmap = {}
for line in open(sys.argv[2]):
    f = line.split()
    dmap[int(f[0], 16)] = int(f[1], 16)
lo = min(dmap) if dmap else 1 << 40
# for addresses not in the map, use the delta of the nearest mapped address below
keys = sorted(dmap)


def near(v):
    import bisect
    i = bisect.bisect_right(keys, v) - 1
    if i < 0:
        return None
    k = keys[i]
    if v - k > 0x400:
        return None
    return v + dmap[k] - k


def tr_fun(m):
    v = int(m.group(2), 16)
    return f"{m.group(1)}{pairs[v]:08x}" if v in pairs else f"{m.group(1)}{v:08x}B"


def tr_dat(m):
    v = int(m.group(2), 16)
    if v in dmap:
        return f"{m.group(1)}{dmap[v]:08x}"
    n = near(v)
    return f"{m.group(1)}{n:08x}~" if n else f"{m.group(1)}{v:08x}B"


def tr_hex(m):
    v = int(m.group(1), 16)
    if v < lo:
        return m.group(0)
    if v in dmap:
        return f"0x{dmap[v]:x}"
    n = near(v)
    return f"0x{n:x}~" if n else m.group(0) + "B"


src = open(sys.argv[3]).read()
src = re.sub(r"\b(FUN_)([0-9a-fA-F]{8})\b", tr_fun, src)
src = re.sub(r"\b(_?DAT_|ram0x)([0-9a-fA-F]{8})\b", tr_dat, src)
src = re.sub(r"\b0x([0-9a-fA-F]{5,8})\b", tr_hex, src)
sys.stdout.write(src)
