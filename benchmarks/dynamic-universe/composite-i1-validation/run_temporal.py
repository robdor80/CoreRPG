#!/usr/bin/env python3
"""Measure I3 in the I1/I2 Cloud bank and repeat matched I2 controls."""

import argparse
import csv
import gzip
import io
import json
import os
from pathlib import Path
import platform
import subprocess

from run_lifecycle import PROFILES, SCALES, quantiles

SCENARIOS = (
    "empty", "sparse", "ordinary", "dense", "burst", "dirty0", "dirty1", "dirty10", "dirty100",
    "disabled", "day", "month", "year", "restore",
)
DISCRETE = SCENARIOS[:11]
METRICS = (
    "ns", "thread_cpu_ns", "allocations", "requested_bytes", "units", "events", "evaluated", "invalidated",
    "pending", "pauses", "ticks", "population", "enabled", "subscriptions", "archive_bytes",
)


def summary(rows, expected):
    by_phase = {}
    for row in rows:
        by_phase.setdefault(row["phase"], []).append(row)
    baseline = int(by_phase["baseline"][0]["rss_kib"])
    result = {}
    for phase, series in by_phase.items():
        if phase not in {"baseline", "ready", "initialize", "enroll", "archive", "drain"}:
            if len(series) != expected:
                raise RuntimeError(f"{phase}: expected {expected} lots, got {len(series)}")
        metrics = {
            field: quantiles([int(row[field]) for row in series])
            for field in METRICS if field in series[0]
        }
        rss = [int(row["rss_kib"]) - baseline for row in series if int(row["rss_kib"])]
        if rss:
            metrics["rss_increment_kib"] = quantiles(rss)
        units = [int(row["units"]) * 1e9 / int(row["ns"]) for row in series if int(row["ns"])]
        if units:
            metrics["units_per_second"] = quantiles(units)
        events = [int(row["ns"]) / int(row["events"]) for row in series if int(row.get("events", 0))]
        if events:
            metrics["ns_per_event"] = quantiles(events)
        catchup = [int(row["ticks"]) * 1e9 / int(row["ns"])
                   for row in series if int(row["ns"]) and int(row.get("ticks", 0))]
        if catchup:
            metrics["ticks_per_second"] = quantiles(catchup)
        result[phase] = {"samples": len(series), **metrics}
    return result


def execute(binary, scale, profile, scenario, samples, version=None):
    command = [str(binary.resolve()), str(scale), profile, scenario, str(samples)]
    if version:
        command.append(version)
    completed = subprocess.run(command, capture_output=True, text=True, check=False)
    if completed.returncode:
        raise RuntimeError(f"{command}: {completed.stderr}")
    return list(csv.DictReader(io.StringIO(completed.stdout))), completed.stderr.strip()


def write_raw(path, rows):
    fields = list(dict.fromkeys(field for row in rows for field in row))
    with path.open("wb") as target:
        with gzip.GzipFile(filename="", fileobj=target, mode="wb", mtime=0) as zipped:
            with io.TextIOWrapper(zipped, encoding="utf-8", newline="") as stream:
                writer = csv.DictWriter(stream, fieldnames=fields)
                writer.writeheader()
                writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("temporal", type=Path)
    parser.add_argument("i2", type=Path)
    parser.add_argument("candidate_control", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--functional-sha", required=True)
    parser.add_argument("--samples", type=int, default=32)
    parser.add_argument("--cpu", type=int)
    parser.add_argument("--control-only", action="store_true", help="repeat only the existing I2 controls")
    parser.add_argument("--reverse-controls", action="store_true", help="measure the candidate before the base")
    args = parser.parse_args()
    if args.samples < 32:
        parser.error("at least 32 measured lots")
    if args.cpu is not None:
        os.sched_setaffinity(0, {args.cpu})
    args.output.mkdir(parents=True, exist_ok=True)
    stats = {
        "environment": {
            "functional_sha": args.functional_sha,
            "i2_base": "3b54596e860b58853894f8b1242b053e995a5f12",
            "platform": platform.platform(),
            "cpu_model": next(line.split(":", 1)[1].strip()
                              for line in Path("/proc/cpuinfo").read_text().splitlines()
                              if line.startswith("model name")),
            "affinity": sorted(os.sched_getaffinity(0)),
            "cpu.max": Path("/sys/fs/cgroup/cpu.max").read_text().strip(),
            "memory.max": Path("/sys/fs/cgroup/memory.max").read_text().strip(),
            "compiler": subprocess.check_output(["c++", "--version"], text=True).splitlines()[0],
            "build": "CMake Release, allocation counters from the existing I1/I2 bank",
            "samples": args.samples,
            "warmup": 4,
            "seed": 3401,
            "ticks_per_simulated_day": 1440,
            "control_only": args.control_only,
            "reverse_controls": args.reverse_controls,
        },
        "cases": {},
    }
    raw = []
    if not args.control_only:
        for scale in SCALES:
            for scenario in SCENARIOS:
                profiles = ["indexed"]
                if scenario in DISCRETE:
                    profiles.append("discrete")
                if scenario in {"ordinary", "restore", "dirty100"}:
                    profiles.append("full")
                digests = []
                for profile in profiles:
                    rows, digest = execute(args.temporal, scale, profile, scenario, args.samples)
                    label = f"{scale}-{profile}-{scenario}-i3"
                    stats["cases"][label] = {"digest": digest, **summary(rows, args.samples)}
                    digests.append(digest)
                    raw.extend({"scale": scale, "profile": profile, "scenario": scenario, "variant": "i3", **row}
                               for row in rows)
                    print(label, digest, flush=True)
                if len(set(digests)) != 1:
                    raise RuntimeError(f"{scale} {scenario}: temporal digest mismatch {digests}")
    for scale in (10000, 30000):
        for scenario in ("ordinary", "restore"):
            for profile in PROFILES:
                digests = []
                order = (("i2-base", args.i2), ("i3-v5-control", args.candidate_control))
                if args.reverse_controls:
                    order = tuple(reversed(order))
                for variant, binary in order:
                    rows, digest = execute(binary, scale, profile, scenario, args.samples, "v5")
                    label = f"{scale}-{profile}-{scenario}-{variant}"
                    stats["cases"][label] = {"digest": digest, **summary(rows, args.samples)}
                    raw.extend({"scale": scale, "profile": profile, "scenario": scenario, "variant": variant, **row}
                               for row in rows)
                    digests.append(digest)
                    print(label, digest, flush=True)
                if len(set(digests)) != 1:
                    raise RuntimeError(f"{scale} {profile} {scenario}: I2 digest changed")
    write_raw(args.output / "samples.csv.gz", raw)
    encoded = (json.dumps(stats, indent=2) + "\n").encode("utf-8")
    (args.output / "summary.json.gz").write_bytes(gzip.compress(encoded, mtime=0))


if __name__ == "__main__":
    main()
