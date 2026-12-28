#!/usr/bin/env bash
# From the repository root, after building CoreRPG with the dev preset.
set -euo pipefail
out=${1:-build/time19}
mkdir -p "$out"
run=$(mktemp -d "$out/run.XXXXXXXX")
export PYTHONDONTWRITEBYTECODE=1
{
    echo 'TIME19 preflight / CoreRPG dev - seed 3505'
    uname -sm
    g++ --version | head -1
    cmake --version | head -1
    python3 --version
    grep -E '^CMAKE_BUILD_TYPE:|^CORERPG_BUILD_CONTENT_JSON:|^BUILD_TESTING:' build/dev/CMakeCache.txt
    git -C "$(sed -n 's/^CORERPG_NIMROEL_SOURCE_DIR:PATH=//p' build/dev/CMakeCache.txt)" rev-parse HEAD
    g++ -DCORERPG_SOURCE_DIR=\""$PWD"\" -Iinclude -Isrc -Itests -std=gnu++20 \
        tests/time19/core.cpp build/dev/libCoreRPG.a -o "$run/core"
    "$run/core" seed "$run" | tee "$run/core.log"
    python3 tests/time19/preflight.py write "$run"
    "$run/core" old "$run"
    python3 tests/time19/preflight.py read "$run"
    python3 tests/time19/audit.py "$run"
} 2>&1 | tee "$run/run.log"
cp "$run"/{run.log,prefixes.csv} "$out/"
echo "Original files in $run"
