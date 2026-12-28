#!/usr/bin/env bash
# From the repository root, with the unchanged dev library already built.
set -euo pipefail
out=${1:-build/time19-h1}
mkdir -p "$out"
run=$(mktemp -d "$out/run.XXXXXXXX")
mkdir "$run/frames"
export PYTHONDONTWRITEBYTECODE=1
{
    echo 'TIME19 H1 / isolated preflight / seed 3505'
    uname -sm
    g++ --version | head -1
    cmake --version | head -1
    python3 --version
    grep -E '^CMAKE_BUILD_TYPE:|^CORERPG_BUILD_CONTENT_JSON:|^BUILD_TESTING:' build/dev/CMakeCache.txt
    git -C "$(sed -n 's/^CORERPG_NIMROEL_SOURCE_DIR:PATH=//p' build/dev/CMakeCache.txt)" rev-parse HEAD
    g++ -DCORERPG_SOURCE_DIR=\""$PWD"\" -Iinclude -Isrc -Itests -std=gnu++20 \
        tests/time19/core.cpp build/dev/libCoreRPG.a -o "$run/core"
    # Regenerate missing input bytes only. Do not execute the REV-01 bank.
    "$run/core" seed "$run" > "$run/core.log"
    sed -n '/^legacy17 /,/^unlinked /p' docs/evidence/ud-03-06-i7/time19/run.log | cmp - "$run/core.log"
    echo 'PASS TIME18 fixture generator transcript identical to REV-01'
    python3 tests/time19/h1_preflight.py write "$run"
    "$run/core" old "$run"
    python3 tests/time19/h1_preflight.py read "$run"
    python3 tests/time19/h1_oracle.py "$run"
    (cd "$run" && sha256sum h1.csv)
} 2>&1 | tee "$run/run.log"
cp "$run"/{run.log,h1.csv} "$out/"
echo "Original files in $run"
