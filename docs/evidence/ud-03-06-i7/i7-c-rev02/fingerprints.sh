#!/bin/bash
set -euo pipefail
root=$PWD
for pair in 'recovery-process b/prefixes 439' 'time19-process time19-functional/prefixes 837' 'time19-authority-process time19-rev06/images 13'; do
    read -r dir source count <<< "$pair"
    log="$2/$dir-sha256.log"
    (cd "$1/tests/$dir" && sha256sum -c "$root/docs/evidence/ud-03-06-i7/$source.sha256") > "$log"
    test "$(grep -c ': OK$' "$log")" -eq "$count"
done
