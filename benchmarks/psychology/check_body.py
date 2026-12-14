"""Recount the unchanged I3 workload and independently check the B4 increments."""
import csv
from collections import defaultdict
from pathlib import Path
import subprocess
import sys
from statistics import median

out = Path(sys.argv[1])
scripts = Path(__file__).parent
section = 16 * 1024**2
with (out/"summary.csv").open() as source:
    reported = {(int(r["n"]), r["phase"]): r for r in csv.DictReader(source)}


def verify_times(n, phase, rows, parts):
    # Recalculate upper ranks directly from integer nanoseconds per sample.
    ns = sorted(sum(rows[p][i]["ns"] for p in parts)
                for i, r in enumerate(rows[parts[0]]) if r["sample"] >= 0)
    count = len(ns)
    record = reported[n, phase]
    assert int(record["samples"]) == count
    for label, value in (("p50", median(ns)), ("p95", ns[(95*count-1)//100]),
                         ("p99", ns[(99*count-1)//100]), ("max", ns[-1])):
        assert abs(float(record[label + "_us"])*1000 - value) < 0.01


for path in sorted(out.glob("[13]*.csv")):
    n = int(path.stem)
    samples = defaultdict(list)
    with path.open(encoding="ascii") as source:
        for record in csv.DictReader(source):
            name = record.pop("phase")
            row = {k: int(v) for k, v in record.items()}
            samples[name].append(row)
    for phase in ("social_advance10", "social_reserve", "capacity", "private", "absent",
                  "cross64", "scan", "change64", "idle", "advance1", "advance10", "prefix"):
        verify_times(n, phase, samples, [phase])
    verify_times(n, "persist", samples, ["capture", "serialize", "write", "fsync"])
    verify_times(n, "reload", samples, ["readback", "restore"])
    start, = samples["social_start"]
    end, = samples["social_end"]
    b = 5500 if n == 30000 else n
    assert start["bodies"] == b and start["measures"] == 4*b
    assert start["anchors"] == b+1
    assert sum(r["body_reserved"] for r in samples["schedule"]) == 89*b
    for name in ("change64", "cross64", "scan", "capacity", "private", "absent", "advance1", "advance10", "idle"):
        assert [x["sample"] for x in samples[name]] == list(range(-4, 40))
    for change, crossed in zip(samples["change64"], samples["cross64"], strict=True):
        assert change["crossing_reserve"] == 106*64 and not crossed["crossing_reserve"]
        assert change["agenda_charge"] == crossed["agenda_charge"]
        assert crossed["units"] == 64 and change["receipts"] == crossed["receipts"]
        assert change["block"] == crossed["block"]
    for row in samples["capacity"]:
        assert row["allocations"] == row["requested"] == 0
    if n == 10000:
        with (out/"control"/"10000.csv").open() as control:
            old = list(csv.DictReader(control))
        base, = (r for r in old if r["phase"] == "social_end")
        assert int(base["block"]) + 420 + 89*n == end["block"]
        for k in ("episodes","edges","objectives","beliefs","independent_roots"):
            assert int(base[k]) == end[k]
        assert [int(r["sample"]) for r in old if r["phase"]=="social_advance10"] == list(range(-4,40))
    if n == 30000:
        with (out/"full.csv").open() as f:
            refused = list(csv.DictReader(f))[-1]
        assert refused["phase"] == "refused" and int(refused["bodies"]) == 30000
        used = int(refused["block"])+int(refused["typed_core"])+8
        assert used <= section < used + 2298*int(refused["units"])

for folder, filename in (("control", "10000.csv"), ("repeat", "1000.csv")):
    target = out / folder
    if target.exists():
        calc = subprocess.check_output([sys.executable, scripts/"summarize.py", target/filename])
        assert calc == (target/"summary.csv").read_bytes()
subprocess.run([sys.executable, scripts/"check_social.py", out, *sys.argv[2:]], check=True)

# Post-audit repeat: compare every logical sample, excluding process measurements.
recheck = out / "recheck"
if recheck.exists():
    with (out/"10000.csv").open() as original, (recheck/"10000.csv").open() as repeated:
        a, b = csv.DictReader(original), csv.DictReader(repeated)
        assert a.fieldnames == b.fieldnames
        fields = a.fieldnames[:4] + a.fieldnames[12:]
        repeat = defaultdict(list)
        for before, after in zip(a, b, strict=True):
            assert all(before[key] == after[key] for key in fields), (before["phase"], before["sample"])
            phase = after.pop("phase")
            repeat[phase].append({k: int(v) for k, v in after.items()})
    calc = subprocess.check_output([sys.executable, scripts/"summarize.py", recheck/"10000.csv"])
    assert calc == (recheck/"summary.csv").read_bytes()
    with (recheck/"summary.csv").open() as source:
        reported = {(int(r["n"]), r["phase"]): r for r in csv.DictReader(source)}
    for phase in ("social_advance10", "capacity", "cross64", "scan", "prefix"):
        verify_times(10000, phase, repeat, [phase])
    verify_times(10000, "persist", repeat, ["capture", "serialize", "write", "fsync"])
    verify_times(10000, "reload", repeat, ["readback", "restore"])
