#!/bin/bash
set -eu
d=$(dirname "$0")
b=$1
w=$2
mkdir -p "$w"
python3 "$d/instrument.py" "$w"
for unit in driver bond_campaign psychology_persistence; do
    c++ -std=gnu++20 -O3 -DNDEBUG -DCORERPG_SOURCE_DIR=\""$PWD"\" -Iinclude -Isrc -Ibenchmarks/psychology -I"$d" -I"$d/../i7-c-rev02" -c "$w/$unit.cpp" -o "$w/$unit.o"
done
c++ "$w"/{driver,bond_campaign,psychology_persistence}.o "$b/libCoreRPG.a" -o "$w/diag"
