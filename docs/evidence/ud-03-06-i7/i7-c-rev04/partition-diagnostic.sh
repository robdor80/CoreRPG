#!/usr/bin/env bash
# From the repository root. Link instrumented copies against the Release archive.
set -euo pipefail
build=${1:?Release build directory}
out=${2:?fresh scratch directory}
mkdir -p "$out"
python3 -B - "$out" <<'PY'
from pathlib import Path
import sys

out = Path(sys.argv[1])

def insert(source, before, extra):
    assert source.count(before) == 1, before
    return source.replace(before, extra + before)

engine = Path("src/psychology_campaign.cpp").read_text()
engine = insert(engine, '                ++out.processed;\n                out.effects += result.effects;',
    '''                if (result.status == effect_limit)
                    std::fprintf(stderr, "RECEIVE_RETRY %llu %llu %llu %llu\\n",
                        static_cast<unsigned long long>(now()),
                        static_cast<unsigned long long>(root->current()->request.key.id),
                        static_cast<unsigned long long>(budget.effects - out.effects),
                        static_cast<unsigned long long>(result.effects));
''')
(out / "psychology_campaign.cpp").write_text("#include <cstdio>\n" + engine)
bank = Path("benchmarks/psychology/benchmark.cpp").read_text()
header = Path("benchmarks/psychology/p42_scenarios.hpp").read_text()
header = insert(header, '                const auto result = state.advance(training_tick + offset, {limit, 64, 64, limit});',
    '''                std::fprintf(stderr, "PARTITION_CALL %u %zu\\n", batch, step + 1);
''')
(out / "driver.cpp").write_text(bank)
(out / "p42_scenarios.hpp").write_text(header)
PY
for unit in psychology_campaign driver; do
    c++ -std=gnu++20 -O3 -DNDEBUG -DCORERPG_SOURCE_DIR=\""$PWD"\" \
        -Iinclude -Isrc -Ibenchmarks/psychology -c "$out/$unit.cpp" -o "$out/$unit.o"
done
c++ "$out/driver.o" "$out/psychology_campaign.o" "$build/libCoreRPG.a" -o "$out/diagnostic"
status=0
"$out/diagnostic" 10000 p42-partitions >"$out/part.csv" 2>"$out/part.log" || status=$?
printf '%s\n' "$status" >"$out/part.exit"
exit "$status"
