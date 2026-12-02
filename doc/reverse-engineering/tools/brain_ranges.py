#!/usr/bin/env python3
"""Print each net's per-input value span from an EXPERIEN/EXPER0 file (min..max over records).

Usage: brain_ranges.py EXPER0.DAT [NETID...]
"""
import struct, sys
from collections import defaultdict

def main():
    d = open(sys.argv[1], 'rb').read()
    want = {int(x) for x in sys.argv[2:]}
    spans = defaultdict(lambda: None)
    count = defaultdict(int)
    for r in range(len(d) // 0x72):
        b = r * 0x72
        nid, n = struct.unpack_from('<ii', d, b + 2)
        if want and nid not in want:
            continue
        v = struct.unpack_from('<%di' % n, d, b + 10)
        count[nid] += 1
        s = spans[nid]
        spans[nid] = [(min(a, x), max(c, x)) for (a, c), x in zip(s, v)] if s else [(x, x) for x in v]
    for nid in sorted(spans):
        print('net %d (%d records)' % (nid, count[nid]))
        for i, (a, c) in enumerate(spans[nid]):
            print('  %2d: %d .. %d' % (i, a, c))

main()
