#!/usr/bin/env bash
# Compare published reference evidence without rerunning the historical campaigns.
set -euo pipefail
export LC_ALL=C TZ=UTC
root=docs/evidence/ud-03-06-i7
rev4="$root/i7-c-rev04"
(cd "$rev4" && sha256sum --quiet --check SHA256SUMS)
python3 -B - "$root" <<'PY'
from pathlib import Path
import sys
sys.path.insert(0, "benchmarks/psychology")
from p42_report import control, reference

history = Path("docs/evidence/ud-03-05-g5/cloud")
root = Path(sys.argv[1])
rev4 = root / "i7-c-rev04"
reference(rev4 / "r0")
for population in (2, 8, 32):
    for suffix in ("csv", "log"):
        name = f"{population}.{suffix}"
        assert (rev4 / "r0" / name).read_bytes() == (root / "i7-c/r0" / name).read_bytes(), name
print("R0 SHA-256 manifest, published rows and fingerprints PASS")
control(rev4 / "r2", history)
print("R5 original CSV and incident preserved at i7-c/r5")
PY
