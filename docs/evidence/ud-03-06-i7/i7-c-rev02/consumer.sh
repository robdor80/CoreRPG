#!/bin/bash
# Compile with the old headers and fixture, link only the new library.
set -euo pipefail
out=$2
old=$out/previous
mkdir -p "$old"
git archive bfa9dd55e8ee9d140e21874e58a3245978556d9c include src tests/fixtures tests/time19/functional.cpp | tar xf - -C "$old"
g++ -DCORERPG_SOURCE_DIR=\""$PWD"\" -I"$old/include" -I"$old/src" -I"$old/tests" -std=c++20 -O3 -DNDEBUG \
    "$old/tests/time19/functional.cpp" "$1/libCoreRPG.a" -o "$out/previous.run"
"$out/previous.run" "$out" >"$out/evidence/consumer.csv" 2>"$out/evidence/consumer.log"
cmp "$out/evidence/consumer.csv" "$out/evidence/writer.csv"
