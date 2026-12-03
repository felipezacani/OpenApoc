"""Pair functions of two builds whose data objects sit at different addresses.

Usage: python3 -I tools/match_builds.py notes/printsfull_A.txt DATA_A notes/printsfull_B.txt DATA_B
           [-o PAIRS.txt] [-m DATAMAP.txt] [ADDR_A...]

DATA_A / DATA_B are the data object bases (e.g. 0xd0000 for the beta TACP, 0xe0000 for v1.0).
compare_semantics.py pairs functions by shared data addresses, which only works when both builds
have the same data layout. This tool instead:

1. normalises each function (data addresses -> "D"), and pairs functions whose normalised text
   is identical and unique in both builds (anchors);
2. in each gap between anchors (functions keep their link order), pairs the rest by similarity of
   their mnemonic sequences;
3. derives a data-address map B -> A by aligning the instructions of paired functions;
4. for each ADDR_A, prints the B twin, the similarity, and the instruction-level differences with B's
   data addresses translated through the map.
"""
import difflib
import re
import sys
from collections import Counter, defaultdict

HEX = re.compile(r"0x([0-9a-fA-F]+)")


def load(path):
    funcs, cur = {}, None
    for line in open(path):
        if line.startswith(" "):
            funcs[cur].append(line.strip())
        elif line.strip():
            cur = int(line.split()[0], 16)
            funcs[cur] = []
    return funcs


def norm(insns, base):
    out = []
    for i in insns:
        out.append(HEX.sub(lambda m: "D" if int(m.group(1), 16) >= base else m.group(0), i))
    return out


def mnem(insns):
    return [i.split()[0] if i else "" for i in insns]


def main():
    args = sys.argv[1:]
    pairs_out = datamap_out = None
    if "-o" in args:
        k = args.index("-o"); pairs_out = args[k + 1]; del args[k:k + 2]
    if "-m" in args:
        k = args.index("-m"); datamap_out = args[k + 1]; del args[k:k + 2]
    fa, ba, fb, bb = args[0], int(args[1], 16), args[2], int(args[3], 16)
    queries = [int(x, 16) for x in args[4:]]
    A, B = load(fa), load(fb)
    na = {k: "\n".join(norm(v, ba)) for k, v in A.items()}
    nb = {k: "\n".join(norm(v, bb)) for k, v in B.items()}
    ca, cb = Counter(na.values()), Counter(nb.values())
    ib = {v: k for k, v in nb.items() if cb[v] == 1}
    pair = {}
    for k, v in na.items():
        if ca[v] == 1 and v in ib and len(A[k]) > 3:
            pair[k] = ib[v]
    # enforce monotonic order of anchors (drop crossings)
    seq = sorted(pair.items())
    lis_in = [b for _, b in seq]
    # longest increasing subsequence over B addresses
    import bisect
    tails, idx, prev = [], [], [-1] * len(seq)
    for n, b in enumerate(lis_in):
        p = bisect.bisect_left(tails, b)
        if p == len(tails):
            tails.append(b); idx.append(n)
        else:
            tails[p] = b; idx[p] = n
        prev[n] = idx[p - 1] if p else -1
    keep, n = set(), idx[-1] if idx else -1
    while n >= 0:
        keep.add(n); n = prev[n]
    pair = {seq[n][0]: seq[n][1] for n in keep}
    anchors = len(pair)
    # fill gaps by similarity
    ka, kb = sorted(A), sorted(B)
    anc = sorted(pair.items())
    bounds = [(-1, -1)] + anc + [(1 << 40, 1 << 40)]
    ma = {k: mnem(v) for k, v in A.items()}
    mb = {k: mnem(v) for k, v in B.items()}
    for (a0, b0), (a1, b1) in zip(bounds, bounds[1:]):
        ga = [k for k in ka if a0 < k < a1]
        gb = [k for k in kb if b0 < k < b1]
        cands = []
        for x in ga:
            for y in gb:
                la, lb = len(ma[x]), len(mb[y])
                if min(la, lb) == 0 or min(la, lb) / max(la, lb) < 0.5:
                    continue
                r = difflib.SequenceMatcher(None, ma[x], mb[y], autojunk=False).ratio()
                if r >= 0.6:
                    cands.append((r, x, y))
        cands.sort(reverse=True)
        ua, ub = set(), set()
        for r, x, y in cands:
            if x in ua or y in ub:
                continue
            pair[x] = y; ua.add(x); ub.add(y)
    # data map from aligned instructions
    votes = defaultdict(Counter)
    for x, y in pair.items():
        ia, ib_ = A[x], B[y]
        sm = difflib.SequenceMatcher(None, mnem(ia), mnem(ib_), autojunk=False)
        for tag, i1, i2, j1, j2 in sm.get_opcodes():
            if tag != "equal":
                continue
            for p, q in zip(range(i1, i2), range(j1, j2)):
                va = [int(m.group(1), 16) for m in HEX.finditer(ia[p])]
                vb = [int(m.group(1), 16) for m in HEX.finditer(ib_[q])]
                da = [v for v in va if v >= ba]
                db = [v for v in vb if v >= bb]
                if len(da) == len(db):
                    for u, w in zip(da, db):
                        votes[w][u] += 1
    dmap = {w: c.most_common(1)[0][0] for w, c in votes.items()}
    sys.stderr.write(f"A {len(A)} funcs, B {len(B)} funcs, anchors {anchors}, paired {len(pair)}, "
                     f"data addresses mapped {len(dmap)}\n")
    if pairs_out:
        with open(pairs_out, "w") as f:
            for x in sorted(A):
                y = pair.get(x)
                f.write(f"{x:08x} {len(A[x]):5d} " + (f"{y:08x} {len(B[y]):5d}" if y else "-") + "\n")
    if datamap_out:
        with open(datamap_out, "w") as f:
            for w in sorted(dmap):
                f.write(f"{w:08x} {dmap[w]:08x} {dmap[w] - w:+#x} {sum(votes[w].values())}\n")

    def tr(i):
        return HEX.sub(lambda m: (f"0x{dmap[int(m.group(1), 16)]:x}" if int(m.group(1), 16) in dmap
                                  else ("?" + m.group(0)) if int(m.group(1), 16) >= bb else m.group(0)), i)

    for q in queries:
        if q not in A:
            print(f"== A {q:#x}: not a function entry"); continue
        y = pair.get(q)
        if y is None:
            print(f"== A {q:#x} ({len(A[q])} insns): no twin in B"); continue
        ia = [HEX.sub(lambda m: f"0x{int(m.group(1), 16):x}", i) for i in A[q]]
        ib_ = [tr(i) for i in B[y]]
        r = difflib.SequenceMatcher(None, ia, ib_, autojunk=False).ratio()
        print(f"== A {q:#x} ({len(A[q])} insns) ~ B {y:#x} ({len(B[y])} insns), text similarity {r:.3f}")
        if ia == ib_:
            print("   identical after data mapping")
            continue
        for line in difflib.unified_diff(ia, ib_, "A", "B", n=2, lineterm=""):
            if line.startswith(("---", "+++")):
                continue
            print("   " + line)


main()
