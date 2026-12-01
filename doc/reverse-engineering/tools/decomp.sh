#!/bin/sh
# Usage: tools/decomp.sh TACP|UFO2P OUTFILE ADDR [ADDR...]
set -eu
cd "$(dirname "$0")/.."
prog=$1; out=$2; shift 2
case "$out" in /*) ;; *) out="$PWD/$out";; esac
tools/ghidra_12.0.4_PUBLIC/support/analyzeHeadless ghidra-projects apoc -process "$prog.elf" -noanalysis -readOnly \
  -scriptPath tools/ghidra_scripts -postScript Decompile.java "$out" "$@" > notes/decomp-last.log 2>&1
grep -E "ERROR|Exception" notes/decomp-last.log | head -5 || true
wc -l "$out"
