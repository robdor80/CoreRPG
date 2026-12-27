"""Recompute the short expanded P42 probe from its CSV and event log."""

import argparse
import csv
from collections import defaultdict
from pathlib import Path

from activity_report import upper
from p42_report import rows


CASES = (
    "work interruption", "care interruption", "leisure interruption", "evidence replan",
    "supply replan", "return to duty", "permanent replacement", "uncovered duty",
    "social agreement", "social refusal",
)
MIB = 1024**2
FRONTIER = 1_000_006


def scenarios(log, population, individual_csv):
    cases = defaultdict(dict)
    events = defaultdict(list)
    i6 = defaultdict(dict)
    concurrent = {}
    supply = {}
    shipments = {}
    for line in log.splitlines():
        fields = line.split()
        if fields[:1] == ["P42_CASE"]:
            _, stage, sample, tick, group, scenario, *state = fields
            snapshot, case_key = (stage, int(sample)), (int(group), int(scenario))
            assert case_key not in cases[snapshot], (snapshot, case_key)
            cases[snapshot][case_key] = (int(tick), *map(int, state))
        elif fields[:1] == ["P42_EVENT"]:
            _, group, scenario, *state = fields
            events[int(group), int(scenario)].append(state)
        elif fields[:1] == ["P42_SUPPLY"]:
            _, stage, sample, quantity = fields
            supply[stage, int(sample)] = int(quantity)
        elif fields[:2] == ["I5", "active"]:
            group, demand, shipment, load, stock, remaining, transit, received, outstanding = map(int, fields[2:])
            assert group not in shipments and 0 < demand < shipment < load
            assert stock == remaining + transit + received == 10 and (transit, received, outstanding) == (6, 0, 8)
            shipments[group] = (demand, shipment, load)
        elif fields[:2] == ["I6_PAIR", "0"]:
            _, _, side, group, *state = fields
            assert int(group) not in i6[side]
            i6[side][int(group)] = tuple(map(int, state))
        elif fields[:2] == ["I6_CONCURRENT", "0"]:
            _, _, side, *state = fields
            assert side not in concurrent
            concurrent[side] = tuple(map(int, state))

    keys = {(group, scenario) for group in range(population // 1000) for scenario in range(len(CASES))}
    active = cases["frontier", -1]
    assert set(active) == keys
    for sample in range(2):
        assert cases["before", sample] == cases["after", sample] == active, sample
    assert {row[0] for row in active.values()} == {FRONTIER}
    assert i6["before"] == i6["after"] and set(i6["before"]) == set(range(population // 100))
    assert concurrent["before"] == concurrent["after"]
    assert concurrent["before"][-3:-1] == (24, population // 100)
    assert set(shipments) == set(range(population // 100))
    assert len({event for group in shipments.values() for event in group}) == 3 * len(shipments)

    with individual_csv.open("w", encoding="ascii", newline="") as destination:
        writer = csv.writer(destination, lineterminator="\n")
        writer.writerow(("stage", "sample", "tick", "group", "case", "scenario", "actor",
                         "peer", "opening", "signal", "delivery", "activity", "peer_activity",
                         "on_duty", "suspend", "review", "resume", "abandon", "checkpoint",
                         "project", "offer", "consent", "refusal", "bond", "stock_actor", "stock_peer"))
        for (stage, sample), snapshot in cases.items():
            for (group, case), row in sorted(snapshot.items()):
                writer.writerow((stage, sample, row[0], group, case, CASES[case], *row[1:]))
    print(f"PASS reopening equivalence: {len(active)} cases, 2 reopenings, {len(i6['before'])} historical I6 groups")
    print(f"Frontier training, production, freight and agenda: {concurrent['before']}")
    drained = cases["drain", 120]
    assert set(drained) == keys
    assert supply["frontier", -1] == supply["before", 0] == supply["after", 0] == 200000
    assert supply["drain", 120] == 200000 + population // 1000
    assert "P42_C08 truncated 0" not in log and "P42_C08 truncated " in log

    outcomes = individual_csv.with_name(f"{population}-outcomes.csv")
    waits = []
    failures = 0
    with outcomes.open("w", encoding="ascii", newline="") as destination:
        writer = csv.writer(destination, lineterminator="\n")
        writer.writerow(("group", "case", "scenario", "actor", "peer", "prefix",
                         "suspensions", "resumes", "terminal_receipt", "terminal_tick",
                         "max_wait_ticks", "status", "detail"))
        for key in sorted(keys):
            group, case = key
            before, after = active[key], drained[key]
            identity = (group, case, CASES[case], *before[1:3])
            try:
                prefix, pauses, resumes, terminal, wait = check_outcome(key, before, after, events[key])
            except AssertionError as error:
                failures += 1
                detail = "no bilateral outcome in recorded events" if case >= 8 and not after[15] else str(error)
                writer.writerow((*identity, "", "", "", "", "", "", "FAIL", detail))
                print(f"FAIL group={group} case={case}: {detail}")
            else:
                waits.append(wait)
                writer.writerow((*identity, prefix, pauses, resumes, *terminal[:2], wait, "PASS", ""))
    print(f"Outcomes: {len(waits)} PASS, {failures} FAIL, maximum verified wait {max(waits, default=0)} ticks")
    print("PASS C08 short probe: retained comparison and rejection of truncated image")
    return failures == 0


def check_outcome(key, before, after, events):
    group, case = key
    actor, peer = before[1:3]
    assert before[1:6] == after[1:6], key
    assert sum(before[19:21]) == sum(after[19:21]), (key, "stock")
    trail = [(tuple(map(int, row[:4])), row[4], tuple(map(int, row[5:])))
             for row in events]
    links = [(identity, data) for identity, tag, data in trail if tag == "link" and identity[3] == 1]
    checkpoints = [(identity, data) for identity, tag, data in trail
                   if tag == "checkpoint" and identity[3] == 1]
    votes = [(identity, data) for identity, tag, data in trail if tag == "bond" and identity[3] == 1]
    pauses = [(identity, data) for identity, data in links if data[0] == 1]
    resumes = [(identity, data) for identity, data in links if data[0] == 3]
    stops = [(identity, data) for identity, data in links if data[0] == 4]
    prefix = 0
    if case < 8:
        assert pauses and after[9] and before[9], (key, "suspension")
        assert all(data[2] == pauses[0][1][2] and data[5] > 0 for _, data in links), key
        assert len({identity[0] for identity, _ in checkpoints}) == len(checkpoints), key
        prefix = checkpoints[0][0][0]
        assert checkpoints[0][1][1] == pauses[0][1][2], (key, "preserved prefix")
        if case <= 4:
            expected_reason = (1, 1, 1, 6, 4)[case]
            assert len(pauses) == len(resumes) == 1 and not stops, key
            assert pauses[0][1][1] == expected_reason and pauses[0][1][4] == before[4], key
            assert [data[0] for _, data in checkpoints] == {
                0: [230, 233, 230], 1: [231, 233, 231], 2: [232, 233, 232],
                3: [234, 235], 4: [234, 234],
            }[case], key
            if case == 4:
                assert resumes[0][0][1] >= 1_000_008, key
        elif case <= 6:
            assert not stops and before[8] == peer, key
            authors = [identity[2] for identity, _ in checkpoints]
            assert authors == ([actor, peer, actor] if case == 5 else [actor, peer, peer]), (key, authors)
            assert len(pauses) == len(resumes) == (2 if case == 5 else 1), key
        else:
            assert not resumes and len(stops) == len(checkpoints) == 1, key
            assert not before[8] and stops[0][0][1] <= stops[0][1][6], key
        resolutions = sorted(resumes + stops, key=lambda item: item[0][1])
        wait = max(resolution[0][1] - pause[0][1]
                   for pause, resolution in zip(pauses, resolutions, strict=True))
        terminal = (stops or checkpoints)[-1][0]
    else:
        assert before[14] and after[14] == before[14] and after[15], key
        assert [vote[1][0] for vote in votes] == ([1, 2, 2, 5] if case == 8 else [1, 2, 3]), key
        assert all(data[1] == votes[0][0][0] for _, data in votes[1:]), key
        assert bool(after[18]) == (case == 8) and bool(after[17]) == (case == 9), key
        assert votes[2][0][2] == peer, key
        terminal = votes[-1][0]
        wait = terminal[1] - votes[0][0][1]
    return prefix, len(pauses), len(resumes), terminal, wait


def measurements(slate, population):
    def peak(row):
        return max(int(row["rss_kib"]), int(row["peak_kib"])) - int(row["initial_kib"])

    top = max(slate, key=peak)
    increment = peak(top)
    limit = 256 * 1024
    code = "PASS" if increment <= limit else ("FAIL" if population == 10000 else "DIAGNOSTIC")
    print(f"{code} C07 peak={increment} KiB ({increment / 1024:.6f} MiB) limit={limit} KiB "
          f"margin={limit - increment} KiB phase={top['phase']} baseline={top['initial_kib']} KiB")
    for row in slate:
        if row["phase"].startswith(("i7_probe_", "p42_")):
            print(row["phase"], row["sample"], f"rss_kib={row['rss_kib']}", f"hwm_kib={row['peak_kib']}",
                  f"delta_kib={peak(row)}", f"ns={row['ns']}", f"requested_bytes={row['requested']}")
    for label, amount, budget in (
        ("D05 typed", max(sum(int(r[k]) for k in ("typed_core", "block", "reserved")) + 8 for r in slate), 64),
        ("D05 agenda", max(int(r["agenda_charge"]) for r in slate), 64),
        ("D05 origins", max(int(r["origins"]) for r in slate), 32),
        ("D05 root", max(int(r["root_charge"]) for r in slate), 256),
        ("C07 archive", max(int(r["archive"]) for r in slate), 128),
    ):
        print(f"{'PASS' if amount <= budget * MIB else 'FAIL'} {label}: {amount} B / {budget * MIB} B")
    for label, phases in (
        ("ordinary advances", ("i1_advance64",)),
        ("active advances", ("i2_advance64", "i6_advance64", "i6_boundary")),
        ("aggregate advances", ("i1_advance64", "i2_advance64", "i6_advance64", "i6_boundary")),
    ):
        samples = [int(row["ns"]) for row in slate if row["phase"] in phases and int(row["sample"]) >= 0]
        if len(samples) >= 30:
            print(f"Descriptive {label} n={len(samples)}", *[f"p{p}_ns={upper(samples, p)}" for p in (50, 95, 99)],
                  f"max_ns={max(samples)}")
    print("NOT_RUN contractual percentiles: viability probe without 30+30 pairs")
    return code


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("population", type=int, choices=(1000, 10000))
    parser.add_argument("individual_csv", type=Path)
    args = parser.parse_args()
    base = args.directory / str(args.population)
    slate = rows(base.with_suffix(".csv"))
    code = measurements(slate, args.population)
    log = base.with_suffix(".log").read_text(encoding="ascii")
    outcomes_ok = scenarios(log, args.population, args.individual_csv)
    result = (2 if code == "FAIL" else 0) + (0 if outcomes_ok else 4)
    raise SystemExit(result)


if __name__ == "__main__":
    main()
