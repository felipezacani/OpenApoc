#!/bin/sh
# Usage: tools/ghidra.sh TACP|UFO2P SCRIPT.java OUTFILE [ARGS...]
set -eu
cd "$(dirname "$0")/.."
prog=$1; script=$2; out=$3; shift 3
case "$out" in /*) ;; *) out="$PWD/$out";; esac
tools/ghidra_12.0.4_PUBLIC/support/analyzeHeadless ghidra-projects apoc -process "$prog.elf" -noanalysis -readOnly \
  -scriptPath tools/ghidra_scripts -postScript "$script" "$out" "$@" > notes/ghidra-last.log 2>&1
grep -E "ERROR|Exception" notes/ghidra-last.log | head -5 || true
