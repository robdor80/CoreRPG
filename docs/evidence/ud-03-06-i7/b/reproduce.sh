#!/bin/bash
set -euo pipefail
out=${1:-build/i7-b}
mkdir -p "$out"
{
    git rev-parse HEAD
    date -u
    uname -sm
    g++ --version
    cmake --version
    grep -E 'BUILD_TESTING:|CMAKE_BUILD_TYPE:|CORERPG_BUILD_CONTENT_JSON:|CORERPG_NIMROEL_SOURCE_DIR:' build/dev/CMakeCache.txt
    git -C "$(sed -n 's/^CORERPG_NIMROEL_SOURCE_DIR:PATH=//p' build/dev/CMakeCache.txt)" rev-parse HEAD
} > "$out/environment.log"
cmake --build --preset dev --parallel 2 2>&1 | gzip -n > "$out/build.log.gz"
ctest --test-dir build/dev --no-tests=error -V -R '^Recovery' > "$out/recovery.log" 2>&1
for dir in build/dev/tests/recovery-process/*; do
    cp "$dir/trace" "$out/trace-$(basename "$dir").txt"
done
(cd build/dev/tests/recovery-process && find . -type f | LC_ALL=C sort | xargs sha256sum) > "$out/prefixes.sha256"
ctest --test-dir build/dev --no-tests=error --output-on-failure -j2 -R '^(Recovery|Adaptation|AgendaI[24]\.|(Physiology\.)?(Autonomy|Activity|Organization|Production|Logistics)|Initiative|History|TypedHistory)' > "$out/focal.log" 2>&1
ctest --test-dir build/dev --no-tests=error --output-on-failure -j2 2>&1 | gzip -n > "$out/regression.log.gz"
