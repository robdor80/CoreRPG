"""Check the deep advance series against the published workload and unchanged quotas."""
import csv
import sys
from collections import defaultdict

samples = defaultdict(list)
with open(sys.argv[1], encoding="ascii") as source:
    for row in csv.DictReader(source):
        phase = row.pop("phase")
        samples[phase].append({name: int(value) for name, value in row.items()})

typed_limit = 16 * 1024 * 1024
root_limit = 64 * 1024 * 1024
start, = samples["deep_start"]
end, = samples["deep_end"]
assert start["episodes"] == 82_851
assert start["beliefs"] == 11_000 and 0 < start["independent_roots"] < start["episodes"]
assert end["episodes"] == start["episodes"] + 44 * 32
assert len(samples["deep_reserve"]) == len(samples["advance_deep10"]) == 44

before = start
reserve_margin = typed_limit
valid_peaks = []
for sample, (queued, advanced) in enumerate(
        zip(samples["deep_reserve"], samples["advance_deep10"], strict=True), start=-4):
    assert queued["sample"] == advanced["sample"] == sample
    assert (queued["units"], advanced["units"]) == (32, 64)
    assert queued["reserved"] == 32 * 2_270
    assert queued["pending"] == queued["memory_pending"] == 32
    assert queued["episodes"] == before["episodes"] == before["receipts"] == queued["receipts"]
    assert advanced["episodes"] == advanced["receipts"] == queued["episodes"] + 32
    assert advanced["reserved"] == advanced["pending"] == advanced["memory_pending"] == 0
    assert advanced["block"] - queued["block"] == 32 * (111 + 25)
    for row in (queued, advanced):
        assert row["n"] == row["owners"] == row["profiled_with_memory"] == 10_000
        typed_charge = 8 + row["typed_core"] + row["block"] + row["reserved"]
        assert typed_charge <= typed_limit
        assert row["agenda_charge"] <= typed_limit
        assert row["root_charge"] <= root_limit
    if sample >= 0:
        reserve_margin = min(reserve_margin, typed_limit - 8 - queued["typed_core"] -
                             queued["block"] - queued["reserved"])
        valid_peaks.append(advanced["peak_kib"] - advanced["initial_kib"])
    before = advanced

assert len(valid_peaks) == 40
assert end["episodes"] == before["episodes"]
print("valid_lots,first_valid_before,episodes_end,beliefs_end,roots_end,min_reserved_typed_margin,peak_incremental_kib")
print(40, samples["deep_reserve"][4]["episodes"], end["episodes"], end["beliefs"],
      end["independent_roots"], reserve_margin, max(valid_peaks), sep=",")
