"""Recompute the short expanded P42 probe from its CSV and event log."""

import argparse
import csv
import re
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


def scenarios(log, population, individual_csv, reopenings=2):
    cases = defaultdict(dict)
    events = defaultdict(list)
    admissions = defaultdict(list)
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
        elif fields[:1] == ["P42_OPEN"]:
            _, group, scenario, *state = fields
            admissions[int(group), int(scenario)].append(tuple(map(int, state)))
        elif fields[:1] == ["P42_EVENT"]:
            _, group, scenario, *state = fields
            events[int(group), int(scenario)].append(state)
        elif fields[:1] == ["P42_SUPPLY"]:
            _, stage, sample, quantity = fields
            assert (stage, int(sample)) not in supply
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
    cuts = {("frontier", -1)} | {
        (side, sample) for side in ("before", "after") for sample in range(reopenings)
    }
    drains = {("drain", i) for i in (8, 10, 12, 16, 22, 38, 55, 120)}
    assert set(cases) == set(supply) == cuts | drains, "missing cut"
    for cut, snapshot in cases.items():
        tick = FRONTIER if cut in cuts else 1_000_000 + cut[1]
        assert set(snapshot) == keys and all(len(r) == 21 and r[0] == tick for r in snapshot.values()), cut
        assert supply[cut] == 200000 + (0 if cut in cuts else population // 1000), cut
    assert set(events) <= keys
    social = {k for k in keys if k[1] >= 8}
    assert set(admissions) == social and all(len(a) == 2 for a in admissions.values()), "missing social admission"
    opening_ids = [request[0] for group in admissions.values() for request in group]
    assert len(set(opening_ids)) == len(opening_ids), "duplicate opening"
    ids = [int(event[0]) for trail in events.values() for event in trail]
    assert len(set(ids)) == len(ids) and not set(ids).intersection(opening_ids), "duplicate event"
    active = cases["frontier", -1]
    for cut in drains:
        for key, row in cases[cut].items():
            assert row[1:6] == active[key][1:6] and row[14] == active[key][14], (cut, key)
    for sample in range(reopenings):
        assert cases["before", sample] == cases["after", sample] == active, sample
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
    print(f"PASS reopening equivalence: {len(active)} cases, {reopenings} reopenings, {len(i6['before'])} historical I6 groups")
    print(f"Frontier training, production, freight and agenda: {concurrent['before']}")
    drained = cases["drain", 120]
    assert [line for line in log.splitlines() if line.startswith("P42_C08")] == ["P42_C08 truncated 4"]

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
                if case >= 8:
                    check_admissions(before, admissions[key])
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
    print(f"Collected {2 * len(social)} directed social opening receipts")
    return failures == 0


def check_admissions(before, requests):
    actor, peer, first, signal = before[1:5]
    assert 0 < requests[0][0] < requests[1][0] == before[14], "opening id"
    room = requests[0][3]
    assert room > 0
    for request, participants in zip(requests, ((actor, peer, first), (peer, actor, signal)), strict=True):
        _, owner, other, scope, episode, end, state = request
        assert (owner, other, episode) == participants and scope == room
        assert end == 1_000_024 and state == 1, "rejected or expired opening"


def check_outcome(key, before, after, events):
    group, case = key
    actor, peer = before[1:3]
    assert actor == 1 + 101 * (1000 * group + 901 + 3 * case) and peer == actor + 101, key
    assert sum(before[19:21]) == sum(after[19:21]), (key, "stock")
    trail = [(tuple(map(int, row[:4])), row[4], tuple(map(int, row[5:])))
             for row in events]
    assert trail and all(i[0] > 0 and i[2] in (actor, peer) and i[3] == 1 and
                         len(data) == {"bond": 2, "checkpoint": 4, "link": 7}[tag]
                         for i, tag, data in trail), (key, "receipt")
    links = [(identity, data) for identity, tag, data in trail if tag == "link" and identity[3] == 1]
    checkpoints = [(identity, data) for identity, tag, data in trail
                   if tag == "checkpoint" and identity[3] == 1]
    votes = [(identity, data) for identity, tag, data in trail if tag == "bond" and identity[3] == 1]
    pauses = [(identity, data) for identity, data in links if data[0] == 1]
    resumes = [(identity, data) for identity, data in links if data[0] == 3]
    stops = [(identity, data) for identity, data in links if data[0] == 4]
    prefix = 0
    if case < 8:
        assert checkpoints and not votes and after[13] == checkpoints[-1][0][0], key
        for column, kind in enumerate((1, 2, 3, 4), 9):
            receipts = [i[0] for i, data in links if data[0] == kind]
            assert after[column] == (receipts[-1] if receipts else 0), (key, kind)
        assert pauses and after[9] and before[9], (key, "suspension")
        assert all(data[2] == pauses[0][1][2] and data[5] > 0 for _, data in links), key
        assert len({data[1:] for _, data in checkpoints}) == len(checkpoints), (key, "duplicate checkpoint")
        assert all(data[0] in (1, 2, 3, 4) for _, data in links), key
        if case <= 4 or case == 7:
            assert all(i[2] == actor for i, _ in checkpoints), key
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
        assert not links and not checkpoints and votes, key
        assert before[14] and after[14] == before[14] and after[15], key
        assert [vote[1][0] for vote in votes] == ([1, 2, 2, 5] if case == 8 else [1, 2, 3]), key
        assert all(data[1] == votes[0][0][0] for _, data in votes[1:]), key
        assert bool(after[18]) == (case == 8) and bool(after[17]) == (case == 9), key
        assert [i[2] for i, _ in votes] == ([actor, actor, peer, actor] if case == 8 else [actor, actor, peer]), key
        assert votes[0][1][1] == 0 and votes[0][0][0] == after[15], key
        assert after[16] == votes[-2][0][0] and votes[-1][0][0] == after[18 if case == 8 else 17], key
        assert votes[0][0][1] == 1_000_011 and all(i[1] == 1_000_012 for i, _ in votes[1:]), key
        terminal = votes[-1][0]
        wait = terminal[1] - votes[0][0][1]
    return prefix, len(pauses), len(resumes), terminal, wait


def validate_probe(slate, log, population):
    assert slate and slate[0]["phase"] == "empty", "initial sample"
    assert len({r["initial_kib"] for r in slate}) == 1
    for row in slate:
        assert int(row["n"]) == population and None not in row
        assert all(int(row[k]) > 0 for k in ("initial_kib", "rss_kib", "peak_kib", "archive", "root_charge"))
        assert all(int(row[k]) >= 0 for k in ("typed_core", "block", "reserved", "agenda_charge", "origins"))
    phases = [(r["phase"], int(r["sample"])) for r in slate if r["phase"].startswith(("i7_probe_", "p42_"))]
    advances = [int(r["sample"]) for r in slate if r["phase"] in
                ("i1_advance64", "i2_advance64", "i6_advance64", "i6_boundary")]
    assert advances == list(range(len(advances))), "missing advance"
    assert {"i1_advance64", "i2_advance64", "i6_advance64", "i3_bind", "i4_bind", "i5_bind",
            "i6_bind"} <= {r["phase"] for r in slate}, "historical load"
    assert [int(r["units"]) for r in slate if r["phase"] == "p42_admit"] == [population // 100]
    assert phases == [
        ("i7_probe_enable18", 0), ("p42_admit", 0), ("i7_probe_enable19", 0),
        ("i7_probe_durable19", 0), ("i7_probe_restore19", 0), ("i7_probe_capture19", 0),
        ("i7_probe_restore19", 1), ("i7_probe_compare19", 0), ("p42_bad_restore", 0),
        ("p42_verify_rollback", 0),
    ], "probe phases"
    assert slate[-1]["phase"] in ("i6_advance64", "i6_boundary") and int(slate[-1]["pending"]) == 0
    assert re.findall(r"^I7_PROBE (.*)$", log, re.M)[1:] == [
        "TIME19 0", "RESTORE19 0 0", "RESTORE19 1 0"]
    assert re.search(r"^I7_PROBE TIME18 0 [1-9]\d*$", log, re.M)
    size = next(r["archive"] for r in slate if r["phase"] == "i7_probe_durable19")
    assert re.findall(r"^i7_probe_restored sha256 [a-f0-9]{64} bytes (\d+)$", log, re.M) == [size]


def measurements(slate, population):
    def peak(row):
        return max(int(row["rss_kib"]), int(row["peak_kib"])) - int(row["initial_kib"])

    top = max(slate, key=peak)
    increment = peak(top)
    limit = 256 * 1024
    code = ("PASS" if increment <= limit else "FAIL") if population == 10000 else "SKIP"
    failed = code == "FAIL"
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
        failed |= amount > budget * MIB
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
    return not failed


def verify(directory, population, individual_csv):
    # The historical oracles use assertions. Refuse optimized Python even on good input.
    base = directory / str(population)
    result = 0
    try:
        if not __debug__:
            raise ValueError("assertions disabled")
        slate = rows(base.with_suffix(".csv"))
        log = base.with_suffix(".log").read_text(encoding="ascii")
        if base.with_suffix(".exit").read_text().strip() != "0":
            raise ValueError("probe exit")
        validate_probe(slate, log, population)
        if not measurements(slate, population):
            result |= 2
        if not scenarios(log, population, individual_csv):
            result |= 4
    except (OSError, AssertionError, ValueError, IndexError, KeyError, TypeError, csv.Error) as error:
        print(f"FAIL evidence: {type(error).__name__} {error}")
        result |= 8
    else:
        print("PASS evidence collection")
    print("FAIL" if result else "PASS", "focal acceptance")
    print("NOT_RUN G7")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("population", type=int, choices=(1000, 10000))
    parser.add_argument("individual_csv", type=Path)
    args = parser.parse_args()
    raise SystemExit(verify(args.directory, args.population, args.individual_csv))


if __name__ == "__main__":
    main()
