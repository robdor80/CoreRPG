"""Reproduce the I4 Cloud bank and matched controls from pre-built Release executables."""
import argparse
import csv
import gzip
import io
import json
import math
import os
from pathlib import Path
import platform
import subprocess


def quantiles(values):
    ordered = sorted(values)
    return {f"p{q}": ordered[math.ceil(q * len(ordered) / 100) - 1] for q in (50, 95, 99)}


def command(args):
    return subprocess.run(args, check=True, capture_output=True, text=True)


def run(output, label, args):
    result = command(args)
    (output / f"{label}.csv.gz").write_bytes(gzip.compress(result.stdout.encode(), mtime=0))
    return list(csv.DictReader(io.StringIO(result.stdout))), result.stderr.strip()


def stats(rows, metrics, wall):
    phases = {}
    for row in rows:
        phases.setdefault(row["phase"], []).append(row)
    summary = {}
    for phase, series in phases.items():
        rates = [int(row["units"]) * 1e9 / int(row[wall]) for row in series if int(row[wall])]
        summary[phase] = {
            "samples": len(series),
            **{metric: quantiles([int(row[metric]) for row in series]) for metric in metrics if metric in series[0]},
        }
        if rates:
            summary[phase]["throughput_per_second"] = quantiles(rates)
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("baseline_bank", type=Path)
    parser.add_argument("candidate_bank", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--cpu", type=int, required=True)
    parser.add_argument("--functional-sha", required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    os.sched_setaffinity(0, {args.cpu})
    result = {
        "platform": platform.platform(),
        "cpu": args.cpu,
        "cpu_max": Path("/sys/fs/cgroup/cpu.max").read_text().strip(),
        "compiler": command(["g++", "--version"]).stdout.splitlines()[0],
        "functional_sha": args.functional_sha,
        "warmup": 4,
        "samples": 32,
        "seed": 3404,
        "scenarios": {},
        "controls": {},
    }
    scenarios = [(scale, mode) for scale in (1000, 10000, 30000) for mode in ("independent", "shared")]
    scenarios += [(scale, "typed-indexed") for scale in (1000, 10000, 30000)]
    scenarios += [(scale, "typed-full") for scale in (10000, 30000)]
    scenarios += [(10000, mode) for mode in ("legacy-v5", "legacy-v6", "legacy-v7")]
    scenarios += [(100000, "legacy-v7"), (1000, "legacy-100k"), (1, "latent")]
    for population, mode in scenarios:
        label = f"{population}-{mode}"
        rows, _ = run(args.output, label, [args.binary, str(population), mode])
        result["scenarios"][label] = stats(rows, (
            "wall_ns", "cpu_ns", "allocations", "allocated_bytes", "rss_delta_kib", "rss_peak_delta_kib", "archive_bytes",
            "pending", "terminal"), "wall_ns")
    (args.output / "summary.json").write_text(json.dumps(result, indent=2) + "\n")

    controls = [
        ("agenda_lifecycle", 10000, "indexed", "ordinary"),
        ("agenda_lifecycle", 10000, "full", "ordinary"),
        ("agenda_lifecycle", 30000, "indexed", "restore"),
        ("agenda_lifecycle", 30000, "full", "restore"),
        ("agenda_temporal", 10000, "indexed", "ordinary"),
        ("agenda_temporal", 10000, "indexed", "restore"),
        ("agenda_temporal", 30000, "indexed", "restore"),
    ]
    for index, (binary, population, mode, workload) in enumerate(controls):
        label = f"{binary}-{population}-{mode}-{workload}"
        suffix = ["v5"] if binary == "agenda_lifecycle" else []
        banks = [("base", args.baseline_bank), ("candidate", args.candidate_bank)]
        if index % 2:
            banks.reverse()
        control = {}
        for variant, bank in banks:
            rows, digest = run(args.output, f"{label}-{variant}", [
                bank / binary, str(population), mode, workload, "32", *suffix])
            control[variant] = {
                "digest": digest,
                "measurements": stats(rows, (
                    "ns", "thread_cpu_ns", "allocations", "requested_bytes", "rss_kib", "archive_bytes",
                    "evaluated", "pending"), "ns"),
            }
        if control["base"]["digest"] != control["candidate"]["digest"]:
            raise ValueError(f"{label}: digest mismatch")
        result["controls"][label] = control
        (args.output / "summary.json").write_text(json.dumps(result, indent=2) + "\n")


if __name__ == "__main__":
    main()
