"""Independent cross-run comparisons. Run from repo root with Python >= 3.10."""
import csv
from collections import Counter
from pathlib import Path
import sys

sys.path.insert(0, "benchmarks/psychology")
from p42_report import rows
from p42_viability import verify

root = Path(sys.argv[1])
out = Path(sys.argv[2])
out.mkdir(exist_ok=True, parents=True)
if not __debug__:
    raise ValueError("assertions required")


def write(path, fields, records):
    with (out / path).open("w", newline="", encoding="ascii") as output:
        table = csv.writer(output, lineterminator="\n")
        table.writerow(fields.split())
        table.writerows(records)


def lines(directory, prefix):
    return [s for s in (root / directory / "10000.log").read_text().splitlines() if s.startswith(prefix)]


def logical(slate):
    metrics = "ns cpu_ns allocations requested retained rss_kib peak_kib initial_kib".split()
    return [{k: v for k, v in row.items() if k not in metrics} for row in slate]


def memory():
    phase_rows = []
    summary = []
    final = ("probe", "repeat2", "repeat3")
    baseline = rows(root / "../i7-c-rev03/probe/10000.csv")
    after = rows(root / "probe/10000.csv")
    for run in ("before", "before-serial", "social-only", "trial", "reuse", "chunk", *final):
        directory = root / run
        for n in ((1000, 10000) if run == "probe" else (10000,)):
            slate = rows(directory / f"{n}.csv")
            assert (directory / f"{n}.exit").read_text().strip() == "0"
            if n == 10000:
                previous = run.startswith("before")
                assert logical(slate) == logical(baseline if previous else after), run
                ref = "../i7-c-rev03/probe" if previous else "probe"
                assert lines(run, "") == lines(ref, ""), run
            if run in final:
                assert verify(directory, n, out / f"{n}-cases.csv") == 0
                for file in ("cases", "outcomes"):
                    name = f"{n}-{file}.csv"
                    assert (out / name).read_bytes() == (directory / name).read_bytes()
            initial = int(slate[0]["initial_kib"])
            top = max(slate, key=lambda r: max(int(r["peak_kib"]), int(r["rss_kib"])))
            delta = max(int(top["peak_kib"]), int(top["rss_kib"])) - initial
            summary.append((run, n, initial, max(int(r["peak_kib"]) for r in slate),
                            max(int(r["rss_kib"]) for r in slate), delta, delta / 1024, 262144 - delta,
                            top["phase"], sum(int(r["requested"]) for r in slate),
                            sum(int(r["ns"]) for r in slate), sum(int(r["cpu_ns"]) for r in slate)))
            for r in slate:
                if not (r["phase"].endswith("_bind") or r["phase"].startswith(("i7_", "p42_"))):
                    continue
                phase_rows.append((run, n, r["phase"], r["sample"], r["requested"], r["retained"],
                                   r["rss_kib"], r["peak_kib"], int(r["rss_kib"]) - initial,
                                   max(int(r["rss_kib"]), int(r["peak_kib"])) - initial,
                                   r["ns"], r["cpu_ns"], r["archive"]))
    write("phases.csv", "run n phase sample requested_B retained_B rss_KiB hwm_KiB delta_rss_KiB peak_delta_KiB ns cpu_ns archive_B", phase_rows)
    write("summary.csv", "run n initial_KiB hwm_KiB rss_max_KiB delta_KiB MiB margin_KiB phase requested_B measured_ns cpu_ns", summary)
    print("PASS identical logical rows and complete logs within each cohort")


def traces():
    memory_rows = []
    social = []
    for run in ("base_diag", "after_diag"):
        for line in lines(run, "TRACE,"):
            memory_rows.append([run, *line.split(",")[1:]])
        path = [x.split()[1:] for x in lines(run, "PATH ")]
        votes = [x.split()[1:] for x in lines(run, "P42_EVENT ") if " bond " in x]
        assert len(lines(run, "RESULT ")) == len(votes)
        assert all(r.split()[-1] == "0" for r in lines(run, "RESULT "))
        for group in range(10):
            for case in (8, 9):
                key = [str(group), str(case)]
                steps = [r for r in path if r[:2] == key]
                openings = [r for r in steps if r[6] == "open"]
                proposals = [r for r in steps if r[6] == "proposal"]
                operations = [r for r in votes if r[:2] == key]
                admitted = run == "after_diag" or group < 4
                assert len(openings) == 2 and all(r[5] == ("1" if admitted else "3") for r in openings)
                assert len(proposals) == (2 if admitted else 0)
                assert [r[7] for r in operations] == ((list("1225") if case == 8 else list("123")) if admitted else [])
                social.append((run, group, case, openings[0][4], openings[1][4],
                               openings[0][2], openings[1][2], openings[0][5], openings[0][9],
                               *([r[2] for r in proposals] or ["", ""]),
                               " ".join(r[2] for r in operations), " ".join(r[7] for r in operations)))
        print(run, "admissions", Counter(r[5] for r in path if r[6] == "open"), "bond receipts", len(votes))
    write("social.csv", "run group case actor peer open_actor open_peer state end proposal_actor proposal_peer receipts verbs", social)
    write("trace.csv", "run monotonic_ns phase rss_KiB hwm_KiB smaps_KiB private_KiB cpp_live_B cpp_interval_peak_B glibc_B free_arena_B mmap_B requested_total_B size_B capacity_B", memory_rows)


def instrumented_retries(raw):
    """Reconcile the ordinary run with retries observed inside receive."""
    directory = root / "partition_diagnostic"
    assert (directory / "part.exit").read_text().strip() == "0"
    traced = (directory / "part.log").read_text().splitlines()
    markers = ("PARTITION_CALL ", "RECEIVE_RETRY ")
    assert [r for r in traced if not r.startswith(markers)] == raw
    counts = Counter()
    calls = Counter()
    records = []
    current = None
    retry = None
    for line in traced:
        if line.startswith("PARTITION_CALL "):
            assert current is None
            batch, call = map(int, line.split()[1:])
            calls[batch] += 1
            assert call == calls[batch]
            current = (batch, call)
        elif line.startswith("RECEIVE_RETRY ") and current is not None:
            assert retry is None
            retry = tuple(map(int, line.split()[1:]))
        elif line.startswith("STEP "):
            batch, limit, tick, last, processed, decisions, effects, work, status, more = map(int, line.split()[1:])
            assert current == (batch, calls[batch])
            if retry is not None:
                at, delivery, residual, applied = retry
                assert at == tick and 0 < delivery <= last and residual == 64 - effects > 0
                assert status == 10 and more and processed and applied == 0
                counts[batch] += 1
                records.append((*current, at, delivery, residual, applied, "receive_retry"))
            elif status == 10 and effects < 64:
                records.append((*current, tick, "", 64 - effects, "", "other_effect_stop"))
            current = retry = None
    assert current is None
    write("partition-retries.csv", "batch call tick delivery remaining_effects applied_effects path", records)
    return counts


def partitions():
    data = []
    for run, ref in (("before", "before"), ("partitions", "probe")):
        folder = root / run
        assert (folder / "part.exit").read_text().strip() == "0"
        raw = (folder / "part.log").read_text().splitlines()
        observed_retries = instrumented_retries(raw) if run == "partitions" else None
        for stage in ("offer", "terminal"):
            fingerprints = [r for r in raw if r.startswith(stage + " sha256")]
            assert len(fingerprints) == 4 and len(set(fingerprints)) == 1
        events = lines(ref, ("P42_EVENT ", "P42_CASE drain 120 ", "P42_SUPPLY drain 120 "))
        assert [x for x in raw if x.startswith(("P42_EVENT ", "P42_CASE drain 120 ", "P42_SUPPLY drain 120 "))] == events * 4
        for batch in (64, 1, 7, 0):
            steps = [list(map(int, x.split()[2:])) for x in raw if x.startswith(f"STEP {batch} ")]
            assert f"PARTITION {batch} {len(steps)} 1" in raw
            assert steps[-1][1] == 1000120 and steps[-1][-2:] == [0, 0]
            for i, (limit, tick, last, processed, decisions, effects, work, status, more) in enumerate(steps):
                assert limit == (batch or (3, 17, 1, 64, 7, 29)[i % 6])
                assert max(processed, decisions) <= limit and max(effects, work) <= 64
            totals = tuple(sum(r[i] for r in steps) for i in range(3, 7))
            # The historical run has only step counters. With the repaired
            # fixture, distinguish receive retries from other budget stops.
            residual_stops = sum(r[-2] == 10 and r[5] < 64 for r in steps)
            retries = observed_retries[batch] if observed_retries is not None else residual_stops
            normalized = (totals[0] - retries, *totals[1:])
            if batch == 64:
                expected = normalized
            assert normalized == expected, (normalized, expected)
            data.append((run, batch or "irregular", len(steps), *totals, residual_stops,
                         retries, normalized[0], "traced" if observed_retries is not None else "inferred"))
        print("PASS", run, "partitions, byte equality, budgets and all final receipts")
    write("partitions.csv", "run batch calls processed decisions effects events residual_effect_stops receive_retries normalized_actions attribution", data)


if __name__ == "__main__":
    memory()
    traces()
    partitions()
