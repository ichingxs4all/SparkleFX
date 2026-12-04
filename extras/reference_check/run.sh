#!/bin/sh
# Compares SparkleFX against the original Plinky firmware code, sample by sample.
# Usage: extras/reference_check/run.sh /path/to/plinky_public
# The firmware functions are cut out of plinky.c by line number, for the
# plinky_public version this port was made from (Oct 2025).
set -e
P="${1:?path to plinky_public}"
SRC="$P/sw/Core/Src"
HERE="$(cd "$(dirname "$0")" && pwd)"
LIB="$HERE/../../src"
T="$(mktemp -d)"
sed -n 1203,1419p "$SRC/plinky.c" > "$T/reverb_orig.inc"
sed -n 2177,2464p "$SRC/plinky.c" > "$T/fx_orig.inc"
c++ -std=c++11 -O2 -w -I"$T" -I"$SRC" -I"$LIB" "$HERE/ref_reverb.cpp" "$LIB"/sparkle/*.cpp -o "$T/ref_reverb"
c++ -std=c++11 -O2 -w -DUSE_MY_SIGMOID -I"$T" -I"$SRC" -I"$LIB" "$HERE/ref_chain.cpp" "$LIB"/sparkle/*.cpp -o "$T/ref_chain_same_table"
c++ -std=c++11 -O2 -w -I"$T" -I"$SRC" -I"$LIB" "$HERE/ref_chain.cpp" "$LIB"/sparkle/*.cpp -o "$T/ref_chain_orig_table"
"$T/ref_reverb"
printf "same saturator table:     "; "$T/ref_chain_same_table"
printf "original 128 KB table:    "; "$T/ref_chain_orig_table"
