"""Summarize timings and work per activity wave and per advance series."""

import csv
import sys
from pathlib import Path


def main(directory):
    fields = ("npc", "series", "wave_pct", "active_actors", "first_tick", "last_tick",
              "calls", "continuations", "finishes", "zero_processed", "actions", "decisions",
              "effects", "events", "max_queue", "max_horizon_gap_ticks", "sum_ns",
              "ns_per_event", "ns_per_active_actor")
    with (directory / "activity.csv").open("w", encoding="ascii", newline="") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(fields)
        for n in (1000, 10000):
            base = directory / "contract" / str(n)
            with base.with_suffix(".csv").open(encoding="ascii", newline="") as source:
                durations = {int(r["sample"]): int(r["ns"]) for r in csv.DictReader(source)
                             if r["phase"] in ("i1_advance64", "i2_advance64", "i6_advance64")}
            groups = {"ordinary": [], "active": []}
            wave = []
            seen = set()

            def summarize(series, data, percent="", actors=0):
                if not data:
                    return
                sample, horizon, reached, work, decisions, effects, events, status, more, queue = zip(*data)
                elapsed = sum(durations[i] for i in sample)
                count = sum(events)
                writer.writerow((n, series, percent, actors or "", min(horizon), max(horizon), len(data),
                                 sum(more), len(more) - sum(more), work.count(0), sum(work),
                                 sum(decisions), sum(effects), count, max(queue),
                                 max(a - b for a, b in zip(horizon, reached, strict=True)), elapsed,
                                 elapsed // count if count else "", elapsed // actors if actors else ""))

            for line in base.with_suffix(".log").read_text(encoding="ascii").splitlines():
                parts = line.split()
                if parts[:1] == ["G7_ADV"]:
                    series, values = parts[1], tuple(map(int, parts[2:]))
                    assert values[0] not in seen
                    seen.add(values[0])
                    groups[series].append(values)
                    if series == "ordinary":
                        wave.append(values)
                if parts[:2] == ["i1", "wave"]:
                    summarize("ordinary wave", wave, int(parts[2]), int(parts[4]))
                    wave.clear()
            assert not wave and seen == set(durations)
            for series, data in groups.items():
                summarize(series, data)
            summarize("aggregate", groups["ordinary"] + groups["active"])


if __name__ == "__main__":
    main(Path(sys.argv[1]))
