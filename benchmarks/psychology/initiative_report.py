"""Check the I6 scenario ledger and the joint quota measurements."""

import csv
import sys
from pathlib import Path

from activity_report import upper

MIB = 1024**2


def audit(csv_path, log_path):
    with csv_path.open(encoding="ascii") as source:
        rows = list(csv.DictReader(source))
    n = int(rows[0]["n"])
    expected = set(range(n // 100))
    active, closed, trials = {}, {}, {}
    for line in log_path.read_text(encoding="utf-8").splitlines():
        columns = line.split()
        if columns and columns[0] == "I6_TRIAL":
            group, receipt, outcome, quantity = map(int, columns[1:])
            assert group not in trials
            trials[group] = (receipt, outcome, quantity)
            continue
        if len(columns) != 6 or columns[0] != "I6":
            continue
        _, phase, group, project, state, detail = columns
        group, project, state, detail = map(int, (group, project, state, detail))
        ledger = {"active": active, "closed": closed}[phase]
        assert group not in ledger
        ledger[group] = (project, state, detail)
    assert set(active) == set(closed) == expected
    assert len({record[0] for record in active.values()}) == len(expected)
    for group in sorted(expected):
        role = group % 10
        assert active[group][0] == closed[group][0]
        if role == 0:
            assert active[group][1] == 0                  # planning
            assert closed[group][2] == 12
        if role == 1:
            assert closed[group][2] == 6
        if role == 2:
            assert active[group][1] == 1                  # response pending
        assert closed[group][1] == (7 if role == 4 else 4)  # rejected / achieved
        if role != 4:
            assert closed[group][2] > 0
        if role >= 7:
            receipt, outcome, quantity = trials[group]
            assert receipt and outcome == {7: 2, 8: 3, 9: 1}[role] and quantity == 2
    assert len(trials) == 3 * n // 1000
    active_advance = []
    for row in rows:
        if row["phase"] == "i6_advance64" and int(row["sample"]) >= 0:
            assert int(row["units"]) == 64 and 0 < int(row["processed"]) <= 64
            active_advance.append(int(row["ns"]))
    peak = {
        "typed": max(
            int(row["typed_core"]) + int(row["block"]) + int(row["reserved"]) + 8
            for row in rows
        ),
        "agenda": max(int(row["agenda_charge"]) for row in rows),
        "origins": max(int(row["origins"]) for row in rows),
        "root": max(int(row["root_charge"]) for row in rows),
    }
    p95, p99 = upper(active_advance, 95), upper(active_advance, 99)
    print(f"{n} groups={len(expected)} professional={n // 250} social={3 * (n // 1000)} "
          f"science={3 * (n // 1000)} i6_samples={len(active_advance)} p95_ns={p95} p99_ns={p99}",
          *[f"{key}={value}" for key, value in peak.items()])
    assert p95 <= 10_000_000 and p99 <= 25_000_000
    assert peak["typed"] <= 64 * MIB and peak["agenda"] <= 64 * MIB
    assert peak["origins"] <= 32 * MIB and peak["root"] <= 256 * MIB


if __name__ == "__main__":
    for directory in map(Path, sys.argv[1:]):
        for n in (1000, 10000):
            audit(directory / f"{n}.csv", directory / f"{n}.log")
