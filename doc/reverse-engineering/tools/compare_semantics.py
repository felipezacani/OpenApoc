"""Compare functions across two builds that were compiled differently.

Usage: python3 -I tools/compare_semantics.py notes/printsfull_A.txt notes/printsfull_B.txt ADDR...

Inputs come from FunctionPrints.java with "full". Instruction encodings differ between the
builds, so each function is reduced to what it uses: the data addresses it references
(>= 0xd0000, identical in both builds), the other constants and record offsets it uses (stack
offsets dropped), and its number of calls. For each ADDR (a function of A) the most similar B
function, by shared data addresses, is reported with the differences in those three things.
"""
import re
import sys
from collections import Counter

HEX = re.compile(r"0x([0-9a-fA-F]+)")


def load(path):
    funcs, cur = {}, None
    for line in open(path):
        if line.startswith(" "):
            funcs[cur].append(line.strip())
        else:
            cur = int(line.split()[0], 16)
            funcs[cur] = []
    return funcs


LOAD = re.compile(r"^MOV (E[A-Z]{2}),(?:dword ptr )?\[(.*?)0x([0-9a-fA-F]+)\]$")


def unshift(insns):
    """v1.0 often reads the 16-bit field at X as 'MOV r,dword ptr [.. + X-2]' then 'SAR r,0x10';
    the other build reads it directly. Rewrite the first form to the field's own offset."""
    out = list(insns)
    for k, i in enumerate(out):
        m = LOAD.match(i)
        if not m:
            continue
        reg = m.group(1)
        for j in range(k + 1, min(k + 7, len(out))):
            if out[j] == f"SAR {reg},0x10":
                x = int(m.group(3), 16) + 2
                out[k] = f"MOV {reg},word ptr [{m.group(2)}{x:#x}]"
                out[j] = "NOP"
                break
            if out[j].startswith(("MOV " + reg + ",", "XOR " + reg + ",", "LEA " + reg + ",")):
                break
    return out


def reduce(insns):
    data, consts, calls = Counter(), Counter(), 0
    for i in unshift(insns):
        if i.startswith("CALL"):
            calls += 1
        if "ESP" in i or "EBP" in i and "ptr [EBP" in i and False:
            i = re.sub(r"\[ESP[^\]]*\]", "[ESP]", i)
        for m in HEX.finditer(i):
            v = int(m.group(1), 16)
            if v >= 0xD0000:
                data[v] += 1
            else:
                consts[v] += 1
    return data, consts, calls


a, b = load(sys.argv[1]), load(sys.argv[2])
rb = {k: reduce(v) for k, v in b.items()}
for arg in sys.argv[3:]:
    addr = int(arg, 16)
    if addr not in a:
        print(f"== A {addr:#x}: not a function entry in A")
        continue
    da, ca, na = reduce(a[addr])
    sa = set(da)

    def score(k):
        sb = set(rb[k][0])
        if not sa and not sb:
            return 0
        return len(sa & sb) / len(sa | sb) if (sa | sb) else 0

    best = max(rb, key=lambda k: (score(k), -abs(len(b[k]) - len(a[addr]))))
    db, cb, nb = rb[best]
    print(f"== A {addr:#x} ({len(a[addr])} insns, {na} calls) ~ B {best:#x} "
          f"({len(b[best])} insns, {nb} calls), data-ref similarity {score(best):.2f}")
    dd = {hex(k): (da[k], db[k]) for k in set(da) | set(db) if da[k] != db[k]}
    dc = {hex(k): (ca[k], cb[k]) for k in set(ca) | set(cb) if ca[k] != cb[k]}
    print("   data refs differing (A, B counts):", dd if dd else "none")
    print("   constants differing (A, B counts):", dc if dc else "none")
