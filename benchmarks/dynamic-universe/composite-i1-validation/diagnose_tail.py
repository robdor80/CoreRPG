#!/usr/bin/env python3
"""Summarize the 30k distributed agenda tail from run.py artifacts."""

import argparse
import collections
import csv
import gzip
import json
import math
from pathlib import Path
import statistics


def percentiles(values):
    ordered = sorted(values)
    return {"p50": statistics.median(ordered),
            "p95": ordered[math.ceil(0.95 * len(ordered)) - 1],
            "p99": ordered[math.ceil(0.99 * len(ordered)) - 1], "max": ordered[-1]}


def counters(raw):
    return {key: int(value) for key, value in (line.split() for line in raw.splitlines())}


def cpu_interrupts(raw, cpu):
    if not raw.strip():
        return None
    lines = raw.splitlines()
    slot = lines[0].split().index(f"CPU{cpu}")
    total = 0
    for line in lines[1:]:
        fields = line.partition(":")[2].split()
        if len(fields) > slot and fields[slot].isdigit():
            total += int(fields[slot])
    return total


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("evidence", type=Path)
    directory = parser.parse_args().evidence
    cases = collections.defaultdict(lambda: collections.defaultdict(dict))
    with gzip.open(directory / "samples.csv.gz", "rt") as samples:
        for row in csv.DictReader(samples):
            if (row["enrolled"], row["route"], row["workload"]) != ("30000", "agenda", "distributed"):
                continue
            cases[row["variant"], int(row["pass"])][row["sample"]][row["phase"]] = row
    environment = {}
    with gzip.open(directory / "host.jsonl.gz", "rt") as host:
        for line in host:
            row = json.loads(line)
            if (row["enrolled"], row["route"], row["workload"]) == (30_000, "agenda", "distributed"):
                environment[row["variant"], row["pass"]] = row
    output = []
    for (variant, pass_id), samples in cases.items():
        rows = [sample for sample in samples.values() if "batch" in sample]
        wall = [int(row["batch"]["ns"]) for row in rows]
        cpu = [int(row["thread_cpu"]["ns"]) for row in rows]
        affinity = sorted({int(row["cpu_affinity"][field]) for row in rows for field in ("units", "queries")})
        switches = [int(row["context_switches"]["units"]) for row in rows]
        diagnostic = environment[variant, pass_id]
        before, after = (diagnostic[key] for key in ("before", "after"))
        old, new = (counters(event["/sys/fs/cgroup/cpu.stat"]) for event in (before, after))
        irq = [cpu_interrupts(event.get("/proc/interrupts", ""), affinity[0]) for event in (before, after)]
        worst = wall.index(max(wall))
        output.append({"variant": variant, "pass": pass_id, "batches": len(rows),
                       "wall_ns": percentiles(wall), "thread_cpu_ns": percentiles(cpu),
                       "wall_minus_cpu_ns": percentiles([a - b for a, b in zip(wall, cpu)]),
                       "involuntary_context_switches": sum(switches),
                       "voluntary_context_switches": sum(int(row["context_switches"]["queries"]) for row in rows),
                       "minor_faults": sum(int(row["minor_faults"]["units"]) for row in rows), "cpus": affinity,
                       "cgroup_periods_throttled": new["nr_throttled"] - old["nr_throttled"],
                       "cgroup_throttled_us": new["throttled_usec"] - old["throttled_usec"],
                       "cpu_interrupts": irq[1] - irq[0] if all(value is not None for value in irq) else None,
                       "max_wall_batch": {"sample": int(rows[worst]["batch"]["sample"]), "wall_ns": wall[worst],
                           "cpu_ns": cpu[worst], "involuntary_switches": switches[worst]}})
    print(json.dumps(output, indent=2))


if __name__ == "__main__":
    main()
