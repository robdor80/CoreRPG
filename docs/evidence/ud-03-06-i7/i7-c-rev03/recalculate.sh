#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C TZ=UTC
evidence=${1:?Directorio con CSV y logs}
scratch=${2:?Directorio de salida de auditores}
mkdir -p "$scratch"
history="$PWD/docs/evidence/ud-03-05-g5/cloud"
probe="$PWD/docs/evidence/ud-03-06-i7"
python3 -B - "$evidence" "$history" "$probe" <<'PY'
from pathlib import Path
import sys
sys.path.insert(0, "benchmarks/psychology")
from p42_report import control, reference
out, historical, i7 = map(Path, sys.argv[1:])
reference(out / "r0")
for population in (2, 8, 32):
    for extension in ("csv", "log"):
        name = f"{population}.{extension}"
        assert (out / "r0" / name).read_bytes() == (i7 / "i7-c/r0" / name).read_bytes(), name
print("R0: CSV y huellas idénticos a REV-01")
control(out / "r2", historical)
PY
mkdir -p "$scratch/r2-verify"
ln -sfn "$history/1000.csv" "$scratch/r2-verify/1000.csv"
ln -sfn "$history/control" "$scratch/r2-verify/control"
ln -sfn "$(realpath "$evidence/r2/10000.csv")" "$scratch/r2-verify/10000.csv"
python3 -B benchmarks/psychology/summarize.py "$scratch"/r2-verify/{1000,10000}.csv >"$scratch/r2-verify/summary.csv"
python3 -B benchmarks/psychology/check_body.py "$scratch/r2-verify" --reference
for scale in 1000 10000; do
    status=0
    python3 -B benchmarks/psychology/p42_viability.py "$evidence/probe" "$scale" "$scratch/$scale-cases.csv" || status=$?
    [[ $status = 0 || $status = 2 || $status = 4 || $status = 6 ]]
done
