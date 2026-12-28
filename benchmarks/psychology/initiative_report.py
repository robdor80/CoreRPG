"""Check the I6 scenario ledger and the joint quota measurements."""

import csv
import sys
from pathlib import Path

from activity_report import upper

MIB = 1024**2


def audit(csv_path, log_path, *, g7=False):
    with csv_path.open(encoding="ascii") as source:
        rows = list(csv.DictReader(source))
    n = int(rows[0]["n"])
    expected = set(range(n // 100))
    active, closed, trials = {}, {}, {}
    pairs, concurrent = {}, {}
    for line in log_path.read_text(encoding="utf-8").splitlines():
        columns = line.split()
        if columns and columns[0] == "I6_PAIR":
            _, sample, side, group, *evidence = columns
            ledger = pairs.setdefault((int(sample), side), {})
            group = int(group)
            assert group not in ledger
            ledger[group] = tuple(map(int, evidence))
            continue
        if columns and columns[0] == "I6_CONCURRENT":
            _, sample, side, *evidence = columns
            key = (int(sample), side)
            assert key not in concurrent
            concurrent[key] = tuple(map(int, evidence))
            continue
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
    expected_samples = {(sample, side) for sample in range(30) for side in ("before", "after")}
    assert set(pairs) == set(concurrent) == expected_samples
    assert {
        int(row["sample"]) for row in rows
        if row["phase"] == ("g7_active_save" if g7 else "i3b_durable") and int(row["sample"]) >= 0
    } == set(range(30))
    assert {
        int(row["sample"]) for row in rows
        if row["phase"] == ("g7_active_restore" if g7 else "i3b_restore") and int(row["sample"]) >= 0
    } == set(range(30))
    for sample in range(30):
        before, after = (sample, "before"), (sample, "after")
        slate = pairs[before]
        assert slate == pairs[after] and set(slate) == expected
        assert len({record[1] for record in slate.values()}) == len(expected)
        assert concurrent[before] == concurrent[after]
        training, procedure, production_reserved, moving, pending = concurrent[before]
        assert training and procedure and production_reserved and pending and moving == len(expected)
        totals = [0] * 5
        for group, record in sorted(slate.items()):
            project, cause, state, search, offer, commitment, reservation, hypothesis, trial = record
            assert (project, state) == active[group][:2] and 0 < cause < project
            assert search or offer or commitment
            role = group % 10
            if role == 0:
                assert search > project and state == 0
            if role == 1:
                assert commitment > project and reservation > project
            if role == 2:
                assert offer > project and state == 1
            if role >= 7:
                assert commitment > project and trial > hypothesis > project
            for index, value in enumerate((search, offer, commitment, reservation, trial)):
                totals[index] += bool(value)
        print(f"{n} pair={sample} groups={len(slate)} search={totals[0]} awaiting={totals[1]} "
              f"commitments={totals[2]} reservations={totals[3]} trials={totals[4]} "
              f"training={training}/{procedure} production_reserved={production_reserved} "
              f"shipments={moving} queue={pending}")
    active_advance = []
    for row in rows:
        if row["phase"] == "i6_advance64" and int(row["sample"]) >= 0:
            assert int(row["units"]) == 64
            assert (0 if g7 else 1) <= int(row["processed"]) <= 64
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
