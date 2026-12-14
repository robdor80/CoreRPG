"""Recount the integrated workload, quotas and CSV summaries from raw samples."""
import csv
from collections import defaultdict
from pathlib import Path
import subprocess
import sys

out = Path(sys.argv[1])
raw = sorted(out.glob("[13]*.csv"))
expected = {
    (): {"1000.csv", "10000.csv", "30000.csv"},
    ("--reference",): {"1000.csv", "10000.csv"},
    ("--smoke",): {"1000.csv"},
}
assert {p.name for p in raw} == expected[tuple(sys.argv[2:])]
summary = Path(__file__).with_name("summarize.py")
assert subprocess.check_output([sys.executable, summary, *raw]) == (out/"summary.csv").read_bytes()
section = 16 * 1024**2
report = csv.writer(sys.stdout, lineterminator="\n")
report.writerow(("n start first_valid final roots beliefs destinations objectives active social_B "
                 "typed_B min_margin max_root_reserved max_agenda lots i3_edits advance_peak_KiB "
                 "first_save_peak_KiB restore_peak_KiB pending_at_limit free_at_limit").split())
for path in raw:
    n = int(path.stem)
    samples = defaultdict(list)
    with path.open(encoding="ascii") as source:
        for record in csv.DictReader(source):
            name = record.pop("phase")
            row = {k: int(v) for k, v in record.items()}
            assert row["n"] == n and row["entities"] == 101*n + 33
            assert row["receipts"] == row["episodes"]
            assert row["owners"] == row["profiled_with_memory"]
            assert row["edges"] == row["destinations"]
            assert row["objectives"] == row["active_states"]
            assert row["reserved"] == row["pending"]*2270 + row["social_reserved"] + row.get("body_reserved", 0)
            assert row["pending"] == row["memory_pending"]
            row["typed"] = row["typed_core"] + row["block"] + 8
            row["margin"] = section - row["typed"] - row["reserved"]
            assert row["margin"] >= 0 and row["agenda_charge"] <= section
            assert row["origins"] <= 2*section and row["root_charge"] <= 4*section
            assert row["archive"] <= 4*section and row["streams"] == 32
            samples[name].append(row)
    start, = samples["social_start"]
    end, = samples["social_end"]
    small = samples["growth_prefix"][0]
    rounds = {1000: 31, 10000: 7, 30000: 1}[n]
    # One distinct directed pair per contact. Repeated rumors from the first
    # participant count only once, and never vote again for the original witness.
    origins = n + 2851
    cells = n
    goals = n
    event = origins
    seen = {1}
    contacts = defaultdict(set)
    for turn in range(rounds):
        for first in range(1, n+1, 32):
            event += 1
            for person in range(first, min(first+32, n+1)):
                if event % 4:
                    origins += 1
                elif person in seen:
                    continue
                else:
                    seen.add(person)
                if turn == 0 and n != 30000:
                    goals += 1
                cap = 11 if n == 1000 else 1 if n == 30000 else {0: 7, 1: 1}.get(person % 10, 3)
                contacts[person].add((person+turn % cap) % n + 1)
    cells += sum(map(len, contacts.values()))
    assert start["edges"] == cells and start["objectives"] == goals
    assert start["independent_roots"] == origins and start["episodes"] == n*(1+rounds)+2851
    assert start["block"]-small["block"] == n*rounds*136 + (cells-n)*28 + (goals-n)*54
    assert len(samples["social_reserve"]) == len(samples["social_advance10"]) == 44
    before = start
    for i, (q, a) in enumerate(zip(samples["social_reserve"], samples["social_advance10"]), -4):
        assert q["sample"] == a["sample"] == i and q["units"] == 32 and a["units"] == 64
        assert q["pending"] == 32 and q["reserved"] == 72640 and not a["reserved"]
        assert q["episodes"] == before["episodes"] == a["episodes"]-32
        assert a["independent_roots"] == before["independent_roots"]+32
        assert a["block"] == q["block"] + 4352 and a["owners"] == n
        assert a["edges"] == cells and a["objectives"] == goals
        before = a
    assert end["episodes"] == before["episodes"] and end["beliefs"] == start["beliefs"]
    full, = samples["save_full"]
    assert full["margin"] < 2270 and full["reserved"] == 2270*full["pending"]
    valid = samples["social_reserve"][4:]
    def peak(phase):
        return max(r["peak_kib"]-r["initial_kib"] for r in samples[phase])
    for phase in ("capture", "serialize", "write", "fsync", "readback", "restore", "prefix"):
        assert [r["sample"] for r in samples[phase]] == list(range(-1,30))
        assert all(r["episodes"] == end["episodes"] for r in samples[phase])
    report.writerow([n, start["episodes"], valid[0]["episodes"], end["episodes"],
                     end["independent_roots"], end["beliefs"], cells, goals, end["active_states"],
                     28*cells+54*goals, end["typed"], min(q["margin"] for q in valid),
                     max(q["root_charge"] for q in valid), end["agenda_charge"], len(valid),
                     len(valid)*32, peak("social_advance10"), peak("save"), peak("restore"),
                     full["pending"], full["margin"]])
