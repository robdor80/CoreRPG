#!/usr/bin/env python3
"""Compare two revisions and profile the candidate in disposable source copies."""

import argparse
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import statistics
import subprocess
import tarfile
import tempfile

BENCH = Path(__file__).resolve().parent
REPO = BENCH.parents[2]
SCALES = (1_000, 10_000, 30_000)
CASES = [(scale, workload) for scale in SCALES for workload in ("transfer", "edit")]
CASES.append((10_000, "linked-transfer"))
VARIANTS = ("base", "candidate", "profile")
SAMPLE_FIELDS = ("ns", "archive_bytes", "allocations", "requested_bytes", "allocation_ns")


def command(*args, **kwargs):
    return subprocess.check_output(args, text=True, **kwargs).strip()


def build(path, revision, instrumented, jobs):
    path.mkdir()
    with tempfile.TemporaryFile() as archive:
        subprocess.run(["git", "archive", revision], cwd=REPO, stdout=archive, check=True)
        archive.seek(0)
        with tarfile.open(fileobj=archive) as source:
            source.extractall(path, filter="data")
    if instrumented:
        subprocess.run(["patch", "-p1", "--input", BENCH / "profile.patch"], cwd=path, check=True)
    build_dir = path / "build"
    subprocess.run(["cmake", "-S", BENCH, "-B", build_dir, f"-DCORE_SOURCE_DIR={path}",
                    "-DCMAKE_BUILD_TYPE=Release", f"-DPROFILE_COMPOSITE={'ON' if instrumented else 'OFF'}"],
                   check=True)
    log = path.parent / f"{path.name}-build.log"
    with log.open("w") as output:
        try:
            subprocess.run(["cmake", "--build", build_dir, "--parallel", str(jobs)],
                           stdout=output, stderr=subprocess.STDOUT, check=True)
        except subprocess.CalledProcessError:
            print(log.read_text()[-8000:], flush=True)
            raise
    return build_dir / "composite_i1_review"


def summarize(rows):
    grouped = {}
    for row in rows:
        key = (row["variant"], str(row["enrolled"]), row["workload"], row["phase"])
        bucket = grouped.setdefault(key, {field: [] for field in SAMPLE_FIELDS})
        for field in SAMPLE_FIELDS:
            bucket[field].append(int(row[field]))
    report = {}
    for (variant, enrolled, workload, phase), series in grouped.items():
        modes = report.setdefault(variant, {}).setdefault(enrolled, {}).setdefault(workload, {})
        modes[phase] = {"samples": len(series["ns"])}
        for field, values in series.items():
            ordered = sorted(values)
            modes[phase][field] = {
                "median": statistics.median(values),
                "p95": ordered[math.ceil(len(values) * 0.95) - 1],
                "p99": ordered[math.ceil(len(values) * 0.99) - 1],
            }
    return report


def run_cases(executables, work, cpu, samples, destination):
    rows = []
    digests = {}
    with (destination / "samples.csv").open("w", newline="") as output:
        writer = csv.DictWriter(output, fieldnames=[
            "variant", "pass", "enrolled", "workload", "sample", "phase", "units", *SAMPLE_FIELDS])
        writer.writeheader()
        for pass_index, variants in enumerate((VARIANTS, ("candidate", "base", "profile")), start=1):
            cases = CASES if pass_index == 1 else reversed(CASES)
            for enrolled, workload in cases:
                case = f"{enrolled}-{workload}"
                for variant in variants:
                    print(f"{pass_index} {case} {variant}", flush=True)
                    prefix = work / f"{pass_index}-{case}-{variant}"
                    csv_output = command("taskset", "-c", str(cpu), executables[variant],
                                         str(enrolled), workload, str(samples), prefix)
                    for raw in csv.DictReader(csv_output.splitlines()):
                        row = {"variant": variant, "pass": pass_index, "enrolled": enrolled, "workload": workload, **raw}
                        writer.writerow(row)
                        rows.append(row)
                    output.flush()
                    for kind in ("bin", "trace"):
                        data = prefix.with_suffix(f".{kind}").read_bytes()
                        digest = hashlib.sha256(data).hexdigest()
                        first = digests.setdefault(case, {}).setdefault(kind, digest)
                        if digest != first:
                            raise RuntimeError(f"Different {kind} for {case} / {variant} / pass {pass_index}")
    return {"digests": digests, "measurements": summarize(rows)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base")
    parser.add_argument("candidate")
    parser.add_argument("output", type=Path)
    parser.add_argument("--samples-per-pass", type=int, default=16)
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--cpu", type=int, default=min(os.sched_getaffinity(0)))
    options = parser.parse_args()
    if options.samples_per_pass < 1:
        parser.error("--samples-per-pass must be positive")
    options.output.mkdir(parents=True, exist_ok=True)
    revisions = {name: command("git", "rev-parse", f"{value}^{{commit}}", cwd=REPO)
                 for name, value in (("base", options.base), ("candidate", options.candidate))}
    revisions["profile"] = revisions["candidate"]
    metadata = {
        "revisions": revisions,
        "architecture": platform.machine(),
        "kernel": platform.release(),
        "cpu": options.cpu,
        "cpuinfo": next((line.split(":", 1)[-1].strip() for line in Path("/proc/cpuinfo").read_text().splitlines()
                         if line.startswith("model name")), None),
        "cpu_quota": Path("/sys/fs/cgroup/cpu.max").read_text().strip(),
        "memory_limit_bytes": Path("/sys/fs/cgroup/memory.max").read_text().strip(),
        "compiler": command("c++", "--version").splitlines()[0],
        "cmake": command("cmake", "--version").splitlines()[0],
        "build_type": "Release",
        "samples_per_pass": options.samples_per_pass,
        "warmup_per_pass": 4,
        "batch_size": 64,
        "seed": 3401,
    }
    with tempfile.TemporaryDirectory(prefix="corerpg-composite-i1-") as directory:
        work = Path(directory)
        executables = {variant: build(work / variant, revisions[variant], variant == "profile", options.jobs)
                       for variant in VARIANTS}
        report = run_cases(executables, work, options.cpu, options.samples_per_pass, options.output)
    (options.output / "summary.json").write_text(json.dumps({**metadata, **report}, indent=2) + "\n")


if __name__ == "__main__":
    main()
