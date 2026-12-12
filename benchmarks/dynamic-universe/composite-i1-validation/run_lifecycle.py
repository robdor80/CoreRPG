#!/usr/bin/env python3
"""Measure the shared I1/I2 agenda workloads and the new I2 lifecycle operations."""

import argparse
import csv
import gzip
import io
import json
import math
import os
from pathlib import Path
import platform
import statistics
import subprocess

SHARED = ("ordinary", "simultaneous", "partial", "restore")
LIFECYCLE = ("cancellation", "revocation", "interruption", "fanout")
SCALES = (1000, 10000, 30000)
PROFILES = ("indexed", "full")


def quantiles(values):
    values = sorted(values)
    return {
        "p50": statistics.median(values),
        "p95": values[math.ceil(0.95 * len(values)) - 1],
        "p99": values[math.ceil(0.99 * len(values)) - 1],
    }


def summarize(rows, samples):
    phases = {}
    for row in rows:
        phases.setdefault(row["phase"], []).append(row)
    summary = {}
    for phase, series in phases.items():
        if phase not in {"baseline", "ready", "archive"} and len(series) != samples:
            raise RuntimeError(f"{phase}: expected {samples} samples, got {len(series)}")
        metrics = {
            field: quantiles([int(row[field]) for row in series])
            for field in ("ns", "allocations", "requested_bytes", "rss_kib", "hwm_kib", "pending", "archive_bytes", "thread_cpu_ns")
            if field in series[0]
        }
        baseline = int(phases["baseline"][0]["rss_kib"])
        metrics["rss_increment_kib"] = quantiles([int(row["rss_kib"]) - baseline for row in series])
        rates = [int(row["units"]) * 1e9 / int(row["ns"]) for row in series if int(row["ns"])]
        if rates:
            metrics["throughput_per_s"] = quantiles(rates)
        summary[phase] = {"samples": len(series), **metrics}
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path, help="I1 benchmark binary")
    parser.add_argument("candidate", type=Path, help="I2 benchmark binary")
    parser.add_argument("output", type=Path)
    parser.add_argument("--samples", type=int, default=32)
    parser.add_argument("--cpu", type=int)
    parser.add_argument("--scale", action="append", type=int, choices=SCALES)
    parser.add_argument("--scenario", action="append", choices=SHARED + LIFECYCLE)
    parser.add_argument("--profile", action="append", choices=PROFILES)
    args = parser.parse_args()
    if args.samples < 32:
        parser.error("at least 32 measured samples")
    if args.cpu is not None:
        os.sched_setaffinity(0, {args.cpu})
    args.output.mkdir(parents=True, exist_ok=True)
    stats = {
        "environment": {
            "platform": platform.platform(),
            "affinity": sorted(os.sched_getaffinity(0)),
            "cpu.max": Path("/sys/fs/cgroup/cpu.max").read_text().strip(),
            "compiler": subprocess.check_output(["c++", "--version"], text=True).splitlines()[0],
            "samples": args.samples,
            "warmup": 4,
            "seed": 3401,
        },
        "cases": {},
    }
    rows = []
    profiles = args.profile or PROFILES
    scenarios = args.scenario or SHARED + LIFECYCLE
    for scale in args.scale or SCALES:
        for scenario in scenarios:
            comparisons = {}
            for profile in profiles:
                variants = [("i2-v5", args.candidate, "v5")]
                if scenario in SHARED:
                    variants = [("i1-v4", args.baseline, "v4"), ("i2-v4", args.candidate, "v4")] + variants
                if profile == "full":
                    variants.reverse()
                for variant, file, version in variants:
                    label = f"{scale}-{profile}-{scenario}-{variant}"
                    result = subprocess.run(
                        [file.resolve(), str(scale), profile, scenario, str(args.samples), version],
                        text=True, capture_output=True, check=True,
                    )
                    digest = result.stderr.strip().removeprefix("canonical_digest=")
                    metrics = list(csv.DictReader(io.StringIO(result.stdout)))
                    stats["cases"][label] = {"digest": digest, "phases": summarize(metrics, args.samples)}
                    rows.extend({"entities": scale, "profile": profile, "scenario": scenario,
                                 "variant": variant, **row} for row in metrics)
                    comparisons[(profile, variant)] = digest
                    print(label, digest, flush=True)
            if len(set(comparisons.values())) != 1:
                raise RuntimeError(f"canonical differential mismatch: {scale}, {scenario}, {comparisons}")

    with (args.output / "samples.csv.gz").open("wb") as target:
        with gzip.GzipFile(fileobj=target, mode="wb", mtime=0) as zipped:
            with io.TextIOWrapper(zipped, encoding="utf-8", newline="") as stream:
                writer = csv.DictWriter(stream, fieldnames=rows[0].keys())
                writer.writeheader()
                writer.writerows(rows)
    (args.output / "summary.json").write_text(json.dumps(stats, indent=2) + "\n")


if __name__ == "__main__":
    main()
