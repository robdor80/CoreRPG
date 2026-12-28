"""Recalculate the R0, R2 and I7 storage-probe evidence from Cloud."""

import argparse
import csv
import re
from pathlib import Path

from activity_report import upper


def rows(path):
    with path.open(encoding="ascii", newline="") as source:
        return list(csv.DictReader(source))


def reference(directory):
    for population in (2, 8, 32):
        slate = rows(directory / f"{population}.csv")
        observed = {(int(row["tick"]), int(row["actor"])): row for row in slate}
        assert len(observed) == len(slate) == 8 * population

        # All receive one unit at tick 1. The interests are equal, so the first
        # admitted key gets the only slot at tick 4. The others cannot acquire
        # it and expire at tick 7. The alternative remains available until 9.
        original_stock = 100
        completed_checkpoint = int(observed[6, 2]["checkpoint"])
        assert completed_checkpoint > 0
        for tick in range(2, 10):
            held = 4 <= tick < 6
            completed = tick >= 6
            committed_total = original_stock - population - completed
            for actor in range(2, population + 2):
                row = observed[tick, actor]
                winner = actor == 2
                state = 0
                if tick >= 4:
                    state = (6 if completed else 4) if winner else (9 if tick >= 7 else 2)
                expected = {
                    "n": population,
                    "choice": 2 if tick in (7, 8) else 0,
                    "state": state,
                    "checkpoint": completed_checkpoint if winner and completed else 0,
                    "reserved": int(held),
                    "available": int(not held),
                    "source_stock": committed_total,
                    "actor_stock": original_stock + 1 + (winner and completed),
                    "episodes": 1 + (winner and tick in (6, 7)),
                }
                for field, value in expected.items():
                    assert int(row[field]) == value, (population, tick, actor, field)
            assert committed_total + sum(int(observed[tick, actor]["actor_stock"])
                                         for actor in range(2, population + 2)) == 100 * (population + 1)

        log = (directory / f"{population}.log").read_text(encoding="ascii")
        assert len(re.findall(r"^R0 sha256 [0-9a-f]{64} bytes [1-9]\d*$", log, re.M)) == 8
        print(f"R0 {population}: {len(slate)} individual observations, 8 fingerprints, "
              "one checkpoint and one transfer, reservations released, PASS")


def print_series(label, samples):
    assert len(samples) >= 30
    print(label, f"n={len(samples)}", *[f"p{p}_ns={upper(samples, p)}" for p in (50, 95, 99)],
          f"max_ns={max(samples)}")


def control(directory, historical):
    observed = rows(directory / "10000.csv")
    original = rows(historical / "10000.csv")
    process_fields = {"ns", "cpu_ns", "allocations", "requested", "retained", "rss_kib",
                      "peak_kib", "initial_kib", "private_kib", "initial_private_kib"}
    for actual, expected in zip(observed, original, strict=True):
        assert actual.keys() == expected.keys()
        assert all(actual[key] == expected[key] for key in actual.keys() - process_fields), actual["phase"]
    assert (directory / "10000.log").read_bytes() == (historical / "10000.log").read_bytes()

    def series(phase):
        result = {int(row["sample"]): int(row["ns"]) for row in observed
                  if row["phase"] == phase and int(row["sample"]) >= 0}
        assert len(result) == sum(row["phase"] == phase and int(row["sample"]) >= 0 for row in observed)
        return result

    advance = series("social_advance10")
    assert sorted(advance) == list(range(40))
    print_series("R2 advance64", list(advance.values()))
    assert upper(list(advance.values()), 95) <= 10_000_000
    assert upper(list(advance.values()), 99) <= 25_000_000
    for label, phases in (("persist", ("capture", "serialize", "write", "fsync")),
                          ("reload", ("readback", "restore")), ("rebuild", ("prefix",))):
        parts = [series(phase) for phase in phases]
        assert all(sorted(part) == list(range(30)) for part in parts)
        durations = [sum(part[sample] for part in parts) for sample in range(30)]
        print_series(f"R2 {label}", durations)
        if label != "rebuild":
            assert upper(durations, 95) <= 3_000_000_000
    peak = max(max(int(row["rss_kib"]), int(row["peak_kib"])) - int(row["initial_kib"]) for row in observed)
    archive = max(int(row["archive"]) for row in observed)
    assert peak <= 256 * 1024 and archive <= 128 * 1024**2
    print(f"R2 {len(observed)} identical logical rows and 2 identical hashes, "
          f"incremental_rss_kib={peak} archive_bytes={archive}, PASS")


def storage(directory):
    slate = rows(directory / "10000.csv")
    log = (directory / "10000.log").read_text(encoding="ascii")
    states = {"before": {}, "after": {}}
    concurrent = {}
    for line in log.splitlines():
        fields = line.split()
        if fields[:2] == ["I6_PAIR", "0"]:
            side, group, *state = fields[2:]
            group = int(group)
            assert group not in states[side]
            states[side][group] = tuple(map(int, state))
        if fields[:2] == ["I6_CONCURRENT", "0"]:
            side, *state = fields[2:]
            assert side not in concurrent
            concurrent[side] = tuple(map(int, state))
    assert states["before"] == states["after"] and set(states["before"]) == set(range(100))
    assert concurrent["before"] == concurrent["after"] and concurrent["before"][-3:] == (24, 100, 128)
    print("Storage probe: 100 individual I6 records and concurrent load preserved")

    limit = 256 * 1024
    for row in slate:
        if not row["phase"].startswith("i7_probe_"):
            continue
        peak = int(row["peak_kib"]) - int(row["initial_kib"])
        sampled = int(row["rss_kib"]) - int(row["initial_kib"])
        print(row["phase"], row["sample"], f"incremental_peak_kib={peak} sampled_incremental_kib={sampled}",
              f"limit_kib={limit} elapsed_ns={row['ns']} requested_bytes={row['requested']}")
    assert "I7_PROBE RESTORE19 0 0\nI7_PROBE RESTORE19 1 0\n" in log
    assert re.search(r"^i7_probe_restored sha256 [0-9a-f]{64} bytes [1-9]\d*$", log, re.M)
    quotas = {
        "typed": max(sum(int(row[key]) for key in ("typed_core", "block", "reserved")) + 8 for row in slate),
        "agenda": max(int(row["agenda_charge"]) for row in slate),
        "origins": max(int(row["origins"]) for row in slate),
        "root": max(int(row["root_charge"]) for row in slate),
    }
    for (name, value), bound in zip(quotas.items(), (64, 64, 32, 256), strict=True):
        print(f"Storage probe {name}={value} limit={bound * 1024**2}")
    print("Storage probe archive_bytes=", max(int(row["archive"]) for row in slate), sep="")
    peak = max(max(int(row["rss_kib"]), int(row["peak_kib"])) - int(row["initial_kib"]) for row in slate)
    print(f"Storage probe C07 RSS {'FAIL' if peak > limit else 'PASS'}: {peak} KiB; limit {limit} KiB")
    return peak <= limit


def diagnostic(directory):
    log = (directory / "30000.log").read_text(encoding="ascii")
    slate = rows(directory / "30000.csv")
    status = (directory / "30000.exit").read_text(encoding="ascii").strip()
    peak = max(max(int(row["rss_kib"]), int(row["peak_kib"])) - int(row["initial_kib"]) for row in slate)
    archive = max(int(row["archive"]) for row in slate)
    print(f"R5 diagnostic exit={status} incremental_rss_kib={peak} archive_bytes={archive}")
    surveys = [tuple(map(int, line.split()[2:])) for line in log.splitlines() if line.startswith("R5 course ")]
    print(f"R5 courses={len(surveys)} without_volunteers={sum(survey[2] == 0 for survey in surveys)}")
    for label, phases in (
        ("advance64", ("i1_advance64", "i2_advance64")),
        ("ordinary save", ("i1_durable",)),
        ("ordinary restore", ("i1_restore",)),
        ("active save", ("i3b_durable",)),
        ("active restore", ("i3b_restore",)),
    ):
        times = [int(row["ns"]) for row in slate
                 if int(row["sample"]) >= 0 and row["phase"] in phases]
        if len(times) >= 30:
            print_series(f"R5 {label}", times)
        else:
            print(f"R5 {label} n={len(times)} quantiles=NOT_RUN")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("historical_r2", type=Path)
    args = parser.parse_args()
    reference(args.directory / "r0")
    control(args.directory / "r2", args.historical_r2)
    passed = storage(args.directory / "storage")
    if (args.directory / "r5/30000.exit").is_file():
        diagnostic(args.directory / "r5")
    if not passed:
        raise SystemExit(2)


if __name__ == "__main__":
    main()
