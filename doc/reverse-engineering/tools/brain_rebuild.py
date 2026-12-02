#!/usr/bin/env python3
"""Rebuild a BRAIN.DAT model from an EXPERIEN.DAT experience file, following
doc/battle-ai-spec.md (section 3), and optionally compare it with a reference BRAIN file.

Usage: brain_rebuild.py EXPER0.DAT [BRAIN0.DAT] [-o OUT.DAT]
"""
import math
import struct
import sys

REC = 0x72
NET = 0x56DC
CLS = 0xE78
MAXNETS = 25


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


def erfcc_scaled(t):
    """erfc(t) * exp(t*t) with the Numerical Recipes Chebyshev fit (t >= 0)."""
    r = 1.0 / (1.0 + 0.5 * t)
    p = -1.26551223 + r * (1.00002368 + r * (0.37409196 + r * (0.09678418 + r * (
        -0.18628806 + r * (0.27886807 + r * (-1.13520398 + r * (1.48851587 + r * (
            -0.82215223 + r * 0.17087277))))))))
    return r * math.exp(p)


def probit(p):
    """Inverse normal CDF by Newton steps until a step is at most 0.01."""
    if p < 1e-6 or p > 0.999999:
        return 0.0  # never used: such bins are overwritten
    z = 0.0
    while True:
        t = abs(z * 0.707106781)
        a = f32(erfcc_scaled(t))
        e = math.exp(t * t)
        if z < 0:
            res = e * -2.0 * p + a
        else:
            res = (1.0 - p) * e * 2.0 - a
        step = res * -1.25331414
        z = f32(z + step)
        if abs(step) <= 0.01:
            return z


def trunc(x):
    return int(x)  # toward zero, like the original's rounding helper


def read_records(path):
    d = open(path, 'rb').read()
    out = []
    for r in range(len(d) // REC):
        b = r * REC
        nid, n = struct.unpack_from('<ii', d, b + 2)
        vals = struct.unpack_from('<25i', d, b + 10)
        cls = struct.unpack_from('<i', d, b + 110)[0]
        out.append((nid, n, vals, cls))
    return out


def invert(m, n=25):
    """Gauss-Jordan inverse of an n x n matrix (list of lists)."""
    a = [row[:] + [1.0 if i == j else 0.0 for j in range(n)] for i, row in enumerate(m)]
    for c in range(n):
        piv = max(range(c, n), key=lambda r: abs(a[r][c]))
        if abs(a[piv][c]) < 1e-12:
            raise ValueError('singular')
        a[c], a[piv] = a[piv], a[c]
        k = a[c][c]
        a[c] = [x / k for x in a[c]]
        for r in range(n):
            if r != c and a[r][c] != 0.0:
                f = a[r][c]
                a[r] = [x - f * y for x, y in zip(a[r], a[c])]
    return [row[n:] for row in a]


def bin_value(cl, i, x):
    lo, rng, bins = cl['min'][i], cl['range'][i], cl['bins'][i]
    k = trunc(f32((x - lo) / rng * 10.0))
    if k < 0:
        return -cl['pen']
    if k >= 10:
        return cl['pen']
    return bins[k]


def rebuild(recs):
    nets = []  # in order of first appearance
    index = {}

    def net(nid, n):
        if nid not in index:
            index[nid] = len(nets)
            nets.append({'id': nid, 'n': n, 'out': 0, 'cls': [None] * 6,
                         'count': [0] * 6, 'seen': [0] * 6, 'w': [0.0] * 6})
        return nets[index[nid]]

    # Pass 1: counts, classes, initial ranges
    for nid, n, vals, c in recs:
        t = net(nid, n)
        t['out'] = max(t['out'], c + 1)
        if t['count'][c] == 0:
            t['cls'][c] = {'min': [1e10] * 25, 'range': [-2e10] * 25,
                           'bins': [[0.0] * 10 for _ in range(25)], 'pen': 0.0,
                           'm': [[0.0] * 25 for _ in range(25)]}
        t['count'][c] += 1
    # Pass 2: ranges (every record below 100 per class, else a regular sample)
    for nid, n, vals, c in recs:
        t = nets[index[nid]]
        cnt, idx = t['count'][c], t['seen'][c]
        use = cnt < 100
        if not use:
            k = cnt // 100
            use = idx < k * 100 and idx % k == 0
        if use:
            cl = t['cls'][c]
            for i in range(t['n']):
                hi = max(f32(cl['min'][i] + cl['range'][i]), f32(vals[i] + 0.5))
                lo = min(cl['min'][i], f32(vals[i] - 0.5))
                cl['min'][i] = lo
                cl['range'][i] = f32(hi - lo)
        t['seen'][c] += 1
    # Pass 3: histograms with age weights
    total = len(recs)
    for i_rec, (nid, n, vals, c) in enumerate(recs):
        t = nets[index[nid]]
        age = total - 1 - i_rec
        w = f32(math.exp(-age * 0.0004))
        cl = t['cls'][c]
        for i in range(t['n']):
            k = trunc(f32((vals[i] - cl['min'][i]) / cl['range'][i] * 10.0))
            k = min(max(k, 0), 9)
            cl['bins'][i][k] = f32(cl['bins'][i][k] + w)
        t['w'][c] = f32(t['w'][c] + w)
    # Pass 4: bins -> normal scores, penalty
    for t in nets:
        for c in range(t['out']):
            if t['count'][c] <= 0:
                continue
            cl = t['cls'][c]
            for i in range(t['n']):
                b = cl['bins'][i]
                tot = f32(sum(b))
                cum, first, last = 0.0, 0, 9
                for j in range(10):
                    v = b[j]
                    if v != 0.0:
                        if cum == 0.0:
                            first = j
                        last = j
                    b[j] = probit(f32((f32(v * 0.5) + cum) / tot))
                    cum = f32(cum + v)
                for j in range(first):
                    b[j] = b[first]
                for j in range(last + 1, 10):
                    b[j] = b[last]
            cl['pen'] = -probit(f32(1.0 / (min(t['count'][c], 100) * 2.0)))
    # Pass 5/6: correlation of normal scores, weighted exp(-0.0008 age)
    for t in nets:
        for c in range(t['out']):
            if t['cls'][c]:
                t['cls'][c]['m'] = [[1.0 if i == j else 0.0 for j in range(25)] for i in range(25)]
    for i_rec, (nid, n, vals, c) in enumerate(recs):
        t = nets[index[nid]]
        cl = t['cls'][c]
        age = total - 1 - i_rec
        w2 = f32(math.exp(age * -2.0 * 0.0004))
        v = [bin_value(cl, i, vals[i]) for i in range(t['n'])]
        m = cl['m']
        for i in range(t['n']):
            for j in range(t['n']):
                if i != j:
                    m[i][j] = f32(m[i][j] + w2 * v[i] * v[j])
    # Pass 7: normalise and invert
    for t in nets:
        for c in range(t['out']):
            if t['count'][c] <= 0:
                continue
            m = t['cls'][c]['m']
            for i in range(t['n']):
                for j in range(t['n']):
                    if i != j:
                        m[i][j] = f32(m[i][j] / t['w'][c])
            t['cls'][c]['m'] = [[f32(x) for x in row] for row in invert(m)]
    return nets


def pack(nets):
    out = bytearray(NET * MAXNETS)
    for k, t in enumerate(nets):
        b = k * NET
        struct.pack_into('<iii', out, b, t['id'], t['n'], t['out'])
        for c in range(6):
            cl = t['cls'][c]
            if not cl:
                continue
            cb = b + 12 + c * CLS
            for i in range(25):
                struct.pack_into('<2f', out, cb + i * 0x30, cl['min'][i], cl['range'][i])
                struct.pack_into('<10f', out, cb + i * 0x30 + 8, *cl['bins'][i])
            struct.pack_into('<f', out, cb + 0x4B0, cl['pen'])
            for i in range(25):
                struct.pack_into('<25f', out, cb + 0x4B4 + i * 100, *cl['m'][i])
    return bytes(out)


def compare(ref, ours, nets):
    worst = {}
    refpos = {struct.unpack_from('<i', ref, k * NET)[0]: k for k in range(MAXNETS)}
    for k, t in enumerate(nets):
        rk = refpos.get(t['id'])
        if rk is None:
            print('net %d missing in reference' % t['id'])
            continue
        rb, b = rk * NET, k * NET
        rid, rn, rout = struct.unpack_from('<iii', ref, rb)
        if (rn, rout) != (t['n'], t['out']):
            print('net %d: reference has %d inputs / %d classes, ours %d / %d' % (t['id'], rn, rout, t['n'], t['out']))
        for c in range(t['out']):
            if not t['cls'][c]:
                continue
            cb = b + 12 + c * CLS
            rcb = rb + 12 + c * CLS
            for name, off, cnt in (('minmax', 0, None), ('pen', 0x4B0, 1), ('matrix', 0x4B4, 625)):
                if name == 'minmax':
                    offs = [cb + i * 0x30 + j * 4 for i in range(t['n']) for j in range(12)]
                    kind = lambda o: 'range' if (o - cb) % 0x30 < 8 else 'bins'
                else:
                    offs = [cb + off + 4 * j for j in range(cnt)]
                    kind = lambda o, name=name: name
                for o in offs:
                    a = struct.unpack_from('<f', ref, o - cb + rcb)[0]
                    z = struct.unpack_from('<f', ours, o)[0]
                    d = abs(a - z) / max(1.0, abs(a))
                    kk = kind(o)
                    if d > worst.get(kk, (0,))[0]:
                        worst[kk] = (d, t['id'], c, (o - cb), a, z)
    for kk, v in sorted(worst.items()):
        print('%-7s worst relative difference %.3g (net %d class %d offset 0x%x: ref %g ours %g)' % ((kk,) + v))


def main():
    args = sys.argv[1:]
    out = None
    if '-o' in args:
        i = args.index('-o')
        out = args[i + 1]
        del args[i:i + 2]
    recs = read_records(args[0])
    nets = rebuild(recs)
    data = pack(nets)
    if out:
        open(out, 'wb').write(data)
    if len(args) > 1:
        compare(open(args[1], 'rb').read(), data, nets)


main()
