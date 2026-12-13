"""Upper-rank quantiles. Negative samples are warmups."""
import csv
import math
import statistics
import sys
from collections import defaultdict

out = csv.writer(sys.stdout, lineterminator="\n")
out.writerow("n phase samples p50_us p95_us p99_us max_us median_cpu_us units_per_s median_allocations median_requested max_peak_kib peak_minus_initial_kib".split())
for path in sys.argv[1:]:
    phases = defaultdict(list)
    with open(path, encoding="ascii") as source:
        for record in csv.DictReader(source):
            name = record.pop("phase")
            if int(record["sample"]) >= 0:
                phases[name].append({k: int(v) for k, v in record.items()})
    if "readback" in phases:
        for combined, parts in (("persist", ("capture","serialize","fsync")), ("reload", ("readback","restore"))):
            if combined == "persist" and "write" in phases:
                parts = (*parts, "write")
            for batch in zip(*(phases[part] for part in parts), strict=True):
                assert len({row["sample"] for row in batch}) == 1
                item = dict(batch[-1], units=1)
                for key in ("ns", "cpu_ns", "allocations", "requested"):
                    item[key] = sum(row[key] for row in batch)
                phases[combined].append(item)
    for phase, rows in phases.items():
        times = sorted(r["ns"] / 1000 for r in rows)
        size = len(times)
        def quantile(p):
            return times[math.ceil(p * size) - 1] if size >= 30 else ""
        def median(k):
            return statistics.median(r[k] for r in rows)
        peak = max(r["peak_kib"] for r in rows)
        out.writerow([rows[0]["n"], phase, size, statistics.median(times), quantile(.95), quantile(.99),
                      max(times), median("cpu_ns")/1000, round(1e6*sum(r["units"] for r in rows)/sum(times)),
                      median("allocations"), median("requested"), peak, peak-rows[0]["initial_kib"]])
