#!/bin/bash
set -euo pipefail
out=${1:-build/i7-b}
g++ -DCORERPG_SOURCE_DIR=\""$PWD"\" -Iinclude -Itests -std=gnu++20 -g \
    docs/evidence/ud-03-06-i7/b/sweep.cpp build/dev/libCoreRPG.a -o build/dev/sweep
build/dev/sweep registry > "$out/registry.csv" 2> "$out/registry.log"
build/dev/sweep build/dev/tests/recovery-process > "$out/sweep.csv" 2> "$out/sweep.log"
