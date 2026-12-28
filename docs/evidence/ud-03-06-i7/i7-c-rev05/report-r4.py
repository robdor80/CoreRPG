"""Cross-check R4 observer partitions, bounded work, and the saturation control."""

import csv
import re
import sys
from pathlib import Path


def main(root):
    observed, saturated = (root / path for path in ("r4/1000", "r4-saturation/10000"))
    for path in (observed, saturated):
        assert path.with_suffix(".exit").read_text().strip() == "0", path
    log = observed.with_suffix(".log").read_text(encoding="ascii")
    contractual = (root / "contract/1000.log").read_text(encoding="ascii")
    restored = re.findall(r"^i7_probe_restored sha256 ([a-f0-9]{64}) bytes (\d+)$", log, re.M)
    active = re.findall(r"^g7_active sha256 ([a-f0-9]{64}) bytes (\d+)$", contractual, re.M)
    assert len(active) == 1 and restored == active
    print(f"PASS R4 starts from same canonical frontier as R1: {active[0][0]} ({active[0][1]} B)")
    for stage in ("offer", "terminal"):
        hashes = re.findall(rf"^{stage} sha256 ([a-f0-9]{{64}}) bytes (\d+)$", log, re.M)
        assert len(hashes) == 5 and len(set(hashes)) == 1, (stage, hashes)
        print(f"PASS {stage} canonical equivalence: {hashes[0][0]} ({hashes[0][1]} B)")
    variants = [tuple(map(int, row)) for row in re.findall(
        r"^R4_VARIANT (\d+) (\d+) (\d+) (\d+) (\d+) ([01])$", log, re.M)]
    assert [row[:2] for row in variants] == [(0, 64), (1, 1), (2, 7), (3, 0), (4, 64)]
    assert variants[0][2] == 0 and all(row[2] > 0 for row in variants[1:])
    assert all(row[4] > 0 and row[5] == 1 for row in variants)
    assert sum(row[3] for row in variants) > 0
    steps = [tuple(map(int, row)) for row in re.findall(
        r"^STEP (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) ([01])$", log, re.M)]
    assert steps
    assert all(0 <= processed <= limit and 0 <= decisions <= limit and 0 <= effects <= 64
               and 0 <= events <= 64 and (status == 0) == (not more)
               for _, limit, _, _, processed, decisions, effects, events, status, more in steps)
    canonical = re.findall(r"^P42_CASE drain 120 (.+)$", log, re.M)
    assert len(canonical) == 50 and canonical == canonical[:10] * 5
    assert re.findall(r"^P42_C08 truncated (\d+)$", log, re.M) == ["4"]
    with (root / "r4-variants.csv").open("w", newline="", encoding="ascii") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(("variant", "batch", "observations", "pending_receipt_samples", "budget_stops", "canonical_equal"))
        writer.writerows(variants)
    print(f"PASS {len(steps)} bounded steps including continuations and remates")
    print("PASS equal terminal P42 outcomes, observer-free and observer-interleaved paths")
    saturation = saturated.with_suffix(".log").read_text(encoding="ascii")
    scopes = [tuple(map(int, row)) for row in re.findall(
        r"^R4_SCOPE (\d+) (\d+) (\d+) (\d+) (\d+)$", saturation, re.M)]
    assert len(scopes) == 40
    assert all(len({row[column] for row in scopes}) == 40 for column in (0, 1, 3))
    assert {row[2] for row in scopes} == {91}
    assert [row[-1] for row in scopes] == [1] * 16 + [3] * 24
    with (root / "r4-saturation.csv").open("w", newline="", encoding="ascii") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(("opening_id", "actor", "scope", "cause", "receipt_state"))
        writer.writerows(scopes)
    print("PASS max_open_scope: admitted 16, rejected 24 in scope 91")


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Cannot run acceptance oracles with assertions disabled")
    main(Path(sys.argv[1]))
