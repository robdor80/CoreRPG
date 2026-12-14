"""Audit the I2 raw series. R5 remains a diagnostic even when below C07."""
import csv
import math
import sys


def upper(samples, percent):
    assert len(samples) >= 30
    return sorted(samples)[math.ceil(len(samples) * percent / 100) - 1]


def audit(path):
    with open(path, encoding="ascii") as source:
        rows = list(csv.DictReader(source))
    n = int(rows[0]["n"])
    assert all(int(r["n"]) == n for r in rows)

    def series(*names):
        return [int(r["ns"]) for r in rows if r["phase"] in names and int(r["sample"]) >= 0]

    advance = series("i1_advance64", "i2_advance64")
    activity = series("i2_advance64")
    saves = series("i1_durable")
    loads = series("i1_restore")
    assert len(saves) == len(loads) == 30
    baseline = int(rows[0]["initial_kib"])
    peak = max(rows, key=lambda row: int(row["peak_kib"]))
    rss = int(peak["peak_kib"]) - baseline
    size = max(int(r["archive"]) for r in rows)
    checks = [
        ("p95_ns", upper(advance, 95), 10_000_000),
        ("p99_ns", upper(advance, 99), 25_000_000),
        ("activity_p95_ns", upper(activity, 95), 10_000_000),
        ("activity_p99_ns", upper(activity, 99), 25_000_000),
        ("rss_kib", rss, 256 * 1024),
        ("archive_bytes", size, 128 * 1024 * 1024),
        ("save_p95_ns", upper(saves, 95), 3_000_000_000),
        ("restore_p95_ns", upper(loads, 95), 3_000_000_000),
    ]
    failed = [key for key, value, limit in checks if value > limit]
    print(n, "samples", len(advance), "activity", len(activity), "peak", peak["phase"], peak["sample"],
          *[f"{k}={v}" for k, v, _ in checks], "over", failed)
    return n == 30000 or not failed


if __name__ == "__main__":
    results = [audit(path) for path in sys.argv[1:]]
    if len(results) < 2 or not all(results):
        sys.exit(1)
