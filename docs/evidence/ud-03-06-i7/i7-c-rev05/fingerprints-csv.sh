#!/usr/bin/env bash
# Collect the exact hashes emitted by the benchmark and retained references.
set -euo pipefail
export LC_ALL=C
source=${1:?G7 evidence directory}
refs=docs/evidence/ud-03-06-i7/i7-c-rev04
printf '%s\n' 'source,line,stage,sha256,bytes'
awk '$2 == "sha256" && $4 == "bytes" && length($3) == 64 {
    printf "%s,%s,%s,%s,%s\n", FILENAME, FNR, $1, $3, $5
}' "$source"/contract/{1000,10000}.log "$source"/r4/1000.log \
   "$refs"/r0/{2,8,32}.log "$refs"/r2/10000.log
