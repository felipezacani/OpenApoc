#!/usr/bin/env python3
"""Call graph queries over a FindInsn.java dump of '^CALL 0x' instructions.

Usage:
  callgraph.py CALLS.txt up ADDR [DEPTH]     callers of ADDR, recursively (tree)
  callgraph.py CALLS.txt down ADDR [DEPTH]   callees of ADDR, recursively (tree)
"""
import sys, re
from collections import defaultdict

def load(path):
    callers, callees = defaultdict(set), defaultdict(set)
    for line in open(path):
        m = re.match(r'\s*([0-9a-f]+)\s+FUN_([0-9a-f]+)\s+CALL 0x([0-9a-f]+)', line)
        if not m:
            continue
        f, t = int(m.group(2), 16), int(m.group(3), 16)
        callers[t].add(f)
        callees[f].add(t)
    return callers, callees

def tree(graph, node, depth, seen, indent=0):
    print('  ' * indent + f'{node:08x}')
    if depth == 0 or node in seen:
        return
    seen.add(node)
    for n in sorted(graph.get(node, ())):
        tree(graph, n, depth - 1, seen, indent + 1)

def main():
    callers, callees = load(sys.argv[1])
    g = callers if sys.argv[2] == 'up' else callees
    depth = int(sys.argv[4]) if len(sys.argv) > 4 else 3
    tree(g, int(sys.argv[3], 16), depth, set())

main()
