"""Recalculate the G7 contractual series from the original CSV and log."""

import csv
import re
import sys
from pathlib import Path

from activity_report import upper
from initiative_report import audit as audit_i6
from logistics_report import audit as audit_i5
from p42_viability import scenarios
from production_report import audit as audit_i4

MIB = 1024**2
PAIR_SAMPLES = list(range(-1, 30))
ADVANCE = ("i1_advance64", "i2_advance64", "i6_advance64")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def main(csv_path):
    with csv_path.open(encoding="ascii", newline="") as source:
        rows = list(csv.DictReader(source))
    log_path = csv_path.with_suffix(".log")
    log = log_path.read_text(encoding="ascii")
    n = int(rows[0]["n"])
    require(n in (1000, 10000), f"unexpected scale {n}")
    require(all(int(row["n"]) == n and None not in row for row in rows), "malformed raw rows")
    require(len({row["initial_kib"] for row in rows}) == 1, "inconsistent RSS baseline")
    output = csv_path.with_name(f"{n}-metrics.csv")
    failed = []
    coverage = []

    def result(label, ok):
        print(f"{'PASS' if ok else 'FAIL'} {label}", flush=True)
        if not ok:
            failed.append(label)

    def verify(label, oracle):
        try:
            oracle()
        except (AssertionError, KeyError, ValueError, IndexError, OSError) as exc:
            result(f"{label}: {type(exc).__name__} {exc}", False)
        else:
            result(label, True)

    def peak(row):
        return max(int(row["rss_kib"]), int(row["peak_kib"])) - int(row["initial_kib"])

    def report(writer, label, values, units, limit95=None, limit99=None):
        if len(values) < 30:
            writer.writerow((label, "NOT_RUN", len(values), units, "", "", "", max(values, default=""),
                             limit95 or "", limit99 or "", ""))
            coverage.append(label)
            return
        p50, p95, p99 = (upper(values, p) for p in (50, 95, 99))
        ok = (limit95 is None or p95 <= limit95) and (limit99 is None or p99 <= limit99)
        writer.writerow((label, "PASS" if ok else "FAIL", len(values), units, p50, p95, p99,
                         max(values), limit95 or "", limit99 or "", ""))
        result(label, ok)

    def maximum(writer, label, row, value, units, limit, applicable=True):
        ok = value <= limit
        writer.writerow((label, ("PASS" if ok else "FAIL") if applicable else "SKIP",
                         len(rows), units, "", "", "", value, "", "", limit if applicable else ""))
        print(f"{label} {value} {units} at {row['phase']}/{row['sample']}", flush=True)
        if applicable:
            result(label, ok)

    with output.open("w", encoding="ascii", newline="") as destination:
        writer = csv.writer(destination, lineterminator="\n")
        writer.writerow(("criterion", "status", "n", "unit", "p50", "p95", "p99", "max",
                         "p95_limit", "p99_limit", "max_limit"))
        top = max(rows, key=peak)
        maximum(writer, "C07 RSS increment", top, peak(top), "KiB", 256 * 1024, n == 10000)
        for label, amount, budget in (
            ("C07 archive", lambda r: int(r["archive"]), 128),
            ("D05 typed", lambda r: sum(int(r[k]) for k in ("typed_core", "block", "reserved")) + 8, 64),
            ("D05 agenda", lambda r: int(r["agenda_charge"]), 64),
            ("D05 origins", lambda r: int(r["origins"]), 32),
            ("D05 technical root", lambda r: int(r["root_charge"]), 256),
        ):
            top = max(rows, key=amount)
            maximum(writer, label, top, amount(top), "bytes", budget * MIB)
        private = [int(row["private_kib"]) for row in rows if row.get("private_kib")]
        writer.writerow(("private resident, descriptive",
                         "PASS" if len(private) == len(rows) else "SKIP",
                         len(private), "KiB", "", "", "", max(private, default=""), "", "", ""))
        for series, phases in (("ordinary", ADVANCE[:1]), ("active", ADVANCE[1:]), ("aggregate", ADVANCE)):
            values = [int(r["ns"]) for r in rows if r["phase"] in phases and int(r["sample"]) >= 0]
            report(writer, f"C07 advance {series}", values, "ns", 10_000_000, 25_000_000)
        for series in ("ordinary", "active", "aggregate"):
            classes = ("ordinary", "active") if series == "aggregate" else (series,)
            for operation in ("save", "restore"):
                values = []
                for subgroup in classes:
                    part = [r for r in rows if r["phase"] == f"g7_{subgroup}_{operation}"]
                    if [int(r["sample"]) for r in part] != PAIR_SAMPLES:
                        coverage.append(f"{subgroup} {operation} pair coverage")
                        break
                    values.extend(int(r["ns"]) for r in part if int(r["sample"]) != -1)
                else:
                    report(writer, f"C07 {operation} {series}", values, "ns", 3_000_000_000)
                    continue
                writer.writerow((f"C07 {operation} {series}", "NOT_RUN", len(values), "ns", "", "",
                                 "", max(values, default=""), 3_000_000_000, "", ""))

    def advance_evidence():
        measured = [(int(r["sample"]), r) for r in rows if r["phase"] in ADVANCE]
        records = [line.split()[1:] for line in log.splitlines() if line.startswith("G7_ADV ")]
        require(len(measured) == len(records), "missing advance details")
        require([i for i, _ in measured] == list(range(len(records))), "missing advance sample")
        require(len(records) > 0, "missing advance samples")
        for (sample, measurement), (series, *fields) in zip(measured, records, strict=True):
            i, horizon, reached, work, decisions, effects, events, status, more, pending = map(int, fields)
            require(sample == i and int(measurement["processed"]) == work, str(sample))
            require(int(measurement["pending"]) == pending and reached <= horizon, str(sample))
            require(all(0 <= v <= 64 for v in (work, decisions, effects, events)), str(sample))
            require((series == "ordinary") == (measurement["phase"] == "i1_advance64"), str(sample))
            require((status == 0) == (not more), str(sample))
        wave_rows = re.findall(r"^i1 wave (\d+) actors (\d+) decisions (\d+) selected (\d+) (\d+) (\d+)$",
                               log, re.M)
        require([int(w[0]) for w in wave_rows] == [10, 25, 50, 100], "missing historical waves")
        for percent, actors, decisions, *selected in (map(int, w) for w in wave_rows):
            require(actors == n * percent // 100 == sum(selected) and decisions >= actors, "wave mismatch")
        if n == 10000:
            initial = next(row for row in rows if row["phase"] == "i1_image")
            require(int(initial["anchors"]) == 10001, "initial anchors")
            require(f"I3 sessions 50 covered seats 1000 substitutions 1" in log, "I3 seats")
            require(re.search(r"^I3B audits 10 courses 9 voluntary 9 mandatory 9 extraordinary 1 baseline decisions 54500$", log, re.M),
                    "I3B historical decisions and selections")
        require(re.search(rf"^I3 decisions \d+ sessions {n // 20} participants credited {n} effects \d+ events \d+$",
                          log, re.M), "historical sessions and credits")

    def pairs():
        reports = {"ordinary": {}, "active": {}}
        for series, sample, tick, size, pending in re.findall(
                r"^G7_PAIR (ordinary|active) (-?\d+) (\d+) (\d+) (\d+) exact$", log, re.M):
            sample = int(sample)
            require(sample not in reports[series], f"duplicated pair marker {series}/{sample}")
            reports[series][sample] = tuple(map(int, (tick, size, pending)))
        for series, sample_reports in reports.items():
            require(list(sample_reports) == PAIR_SAMPLES, f"{series}: missing complete pairs")
            for operation in ("save", "restore"):
                written = [r for r in rows if r["phase"] == f"g7_{series}_{operation}"]
                for sample, row in zip(PAIR_SAMPLES, written, strict=True):
                    _, size, pending = sample_reports[sample]
                    require(int(row["sample"]) == sample and int(row["archive"]) == size and
                            int(row["pending"]) == pending and size > 0 and
                            bool(pending) == (series == "active"), f"{series}/{sample}")
            require(len(set(sample_reports.values())) == 1, f"unstable {series} frontier")
            require(re.findall(rf"^g7_{series} sha256 [a-f0-9]{{64}} bytes (\d+)$", log, re.M) ==
                    [str(sample_reports[0][1])], f"{series} canonical hash")
        require(len([r for r in rows if r["phase"] == "g7_exact_comparison"]) == 62, "comparison count")
        require(len([r for r in rows if r["phase"] == "g7_retained_capture" and r["sample"] == "1"]) == 1,
                "retained capture")
        require([r["phase"] for r in rows if r["phase"] in ("p42_bad_restore", "p42_verify_rollback")] ==
                ["p42_bad_restore", "p42_verify_rollback"], "rollback sequence")

    verify("advance accounting and accumulated historical loads", advance_evidence)
    verify("C08 durable pair and canonical image coverage", pairs)
    verify("I4 accumulated production oracle", lambda: audit_i4(log_path))
    verify("I5 accumulated logistics oracle", lambda: audit_i5(log_path))
    verify("I6 accumulated initiative oracle", lambda: audit_i6(csv_path, log_path, g7=True))
    verify("10/100 individual P42 outcomes", lambda: require(
        scenarios(log, n, csv_path.with_name(f"{n}-cases.csv"), reopenings=30), "nonconforming outcomes"))
    for name in dict.fromkeys(coverage):
        print(f"NOT_RUN {name}", flush=True)
    result("benchmark exit status", csv_path.with_suffix(".exit").read_text().strip() == "0")
    return bool(failed or coverage)


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Cannot run acceptance oracles with assertions disabled")
    raise SystemExit(main(Path(sys.argv[1])))
