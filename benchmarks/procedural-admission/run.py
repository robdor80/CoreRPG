#!/usr/bin/env python3
"""Compare the same Release admission workload against I2 and I3 on Linux."""

import argparse
import csv
import json
import math
import os
import platform
import statistics
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
I3 = HERE.parents[1]
I2_SHA = "6853bb1ee2452a0b925821d73ba3514819d1b9e5"


def capture(*args):
    return subprocess.check_output(args, text=True).strip()


def build(tree, directory, executable, compiler, extended):
    command = [compiler, "-std=c++20", "-O3", "-DNDEBUG"]
    if extended:
        command.append("-DCORERPG_BENCH_I3")
    command += ["-I", tree / "include", "-I", tree / "tests", HERE / "benchmark.cpp",
                directory / "libCoreRPG.a", "-o", executable]
    subprocess.run(command, check=True)


def quantile(values, q):
    return sorted(values)[math.ceil(len(values) * q) - 1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--i2-tree", type=Path, required=True)
    parser.add_argument("--i2-build", type=Path, required=True)
    parser.add_argument("--i3-build", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--cxx", default="g++")
    parser.add_argument("--samples", type=int, default=30)
    args = parser.parse_args()
    if args.samples < 30:
        parser.error("Se requieren al menos 30 muestras por ronda")
    if capture("git", "-C", args.i2_tree, "rev-parse", "HEAD") != I2_SHA:
        parser.error("El worktree I2 debe apuntar al SHA autorizado")

    with tempfile.TemporaryDirectory() as scratch:
        i2, i3 = (Path(scratch) / name for name in ("i2", "i3"))
        build(args.i2_tree, args.i2_build, i2, args.cxx, False)
        build(I3, args.i3_build, i3, args.cxx, True)
        args.output.mkdir(parents=True, exist_ok=True)
        affinity = min(os.sched_getaffinity(0))
        data = {}
        with (args.output / "samples.csv").open("w", newline="") as output:
            writer = csv.writer(output, lineterminator="\n")
            writer.writerow(("round", "revision", "scenario", "size", "operation", "sample", "value"))
            for round_index in (1, 2):
                configs = [(i2, "ordinary"), (i3, "ordinary"), (i3, "reserves")]
                if round_index == 2:
                    configs.reverse()
                for size in (1000, 10000):
                    for exe, scenario in configs:
                        measure(exe, scenario, str(size), round_index, args.samples, affinity, writer, data)
                for size in ("normal", "scarce"):
                    measure(i3, "plan", size, round_index, args.samples, affinity, writer, data)
        cpu = next(line.split(":", 1)[1].strip()
                   for line in Path("/proc/cpuinfo").read_text().splitlines() if line.startswith("model name"))
        summary = {
            "i2": I2_SHA,
            "i3": capture("git", "-C", I3, "rev-parse", "HEAD"),
            "environment": {"system": platform.platform(), "cpu": cpu, "logical_cpu": affinity,
                            "compiler": capture(args.cxx, "--version").splitlines()[0],
                            "flags": "-O3 -DNDEBUG, Release",
                            "cpu_limit": Path("/sys/fs/cgroup/cpu.max").read_text().strip()},
            "method": {"rounds": 2, "measured_samples_per_round": args.samples, "warmup_per_round": 1,
                       "timing_unit": "ns", "percentiles": "nearest rank; p50 is the median",
                       "rss_unit": "KiB; process peak includes seed, operation samples and restore"},
            "results": {},
        }
        for scenario, operations in sorted(data.items()):
            summary["results"][scenario] = {}
            for name, values in sorted(operations.items()):
                summary["results"][scenario][name] = (
                    values if name in {"save_bytes", "peak_rss_kib"}
                    else {"p50": statistics.median(values), "p95": quantile(values, 0.95),
                          "p99": quantile(values, 0.99)})
        (args.output / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")


def measure(exe, scenario, size, round_index, samples, affinity, writer, data):
    rows = csv.reader(capture("taskset", "-c", str(affinity), exe, scenario, size, str(samples)).splitlines())
    for operation, sample, value in rows:
        writer.writerow((round_index, exe.name, scenario, size, operation, sample, value))
        data.setdefault(f"{exe.name}/{scenario}/{size}", {}).setdefault(operation, []).append(int(value))


if __name__ == "__main__":
    main()
