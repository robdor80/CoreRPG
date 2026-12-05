#!/usr/bin/env python3
"""Replay the I1 workloads and compare the complete walk with optimized anchor queries."""

import argparse
import csv
import gzip
import hashlib
import itertools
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
ROUTES = {"direct": ("transfer", "edit", "distributed"), "agenda": ("transfer", "distributed")}
CASES = [(scale, route, work) for scale in SCALES for route, workloads in ROUTES.items() for work in workloads]
CASES += [(10_000, route, work) for route, work in
          itertools.product(ROUTES, ("linked-transfer", "fanout"))]
VARIANTS = ("base", "anchor", "base-profile", "anchor-profile")
FIELDS = ("ns", "queries", "allocations", "requested_bytes", "rss_kib", "hwm_kib")


def command(*args, **kwargs):
    return subprocess.check_output(args, text=True, **kwargs).strip()


def build(path, revision, instrumented, jobs):
    path.mkdir(parents=True, exist_ok=True)
    source = path / "source"
    source.mkdir()
    with tempfile.TemporaryFile() as archive:
        subprocess.run(["git", "archive", revision], cwd=REPO, stdout=archive, check=True)
        archive.seek(0)
        with tarfile.open(fileobj=archive) as snapshot:
            snapshot.extractall(source, filter="data")
    if instrumented:
        profile = BENCH.parent / "composite-i1-review" / "profile.patch"
        subprocess.run(["patch", "-p1", "--input", profile], cwd=source, check=True)
        typed = source / "src/typed_state.cpp"
        code = typed.read_text()
        marker = "            const auto count = profile.bootstrap_dependencies\n"
        if code.count(marker) != 1:
            raise RuntimeError(f"Unexpected dependency call in {revision}")
        typed.write_text('#include "validation_profile.hpp"\n' + code.replace(
            marker, "            if (profile.bootstrap_dependencies) ++::validation_profile::queries;\n" + marker))
    with (path / "build.log").open("w") as log:
        for arguments in (
            ["cmake", "-S", BENCH, "-B", path / "build", f"-DCORE_SOURCE_DIR={source}",
             "-DCMAKE_BUILD_TYPE=Release", f"-DPROFILE_COMPOSITE={'ON' if instrumented else 'OFF'}"],
            ["cmake", "--build", path / "build", "--parallel", str(jobs)],
        ):
            subprocess.run(arguments, stdout=log, stderr=subprocess.STDOUT, check=True)
    (path / "revision").write_text(revision + "\n")


def summarize(rows):
    grouped = {}
    for row in rows:
        key = (row["variant"], str(row["enrolled"]), row["route"], row["workload"], row["phase"])
        bucket = grouped.setdefault(key, {field: [] for field in FIELDS})
        for field in FIELDS:
            bucket[field].append(int(row[field]))
    report = {}
    for (variant, enrolled, route, workload, phase), series in grouped.items():
        modes = report.setdefault(variant, {}).setdefault(enrolled, {}).setdefault(route, {}).setdefault(workload, {})
        modes[phase] = {"samples": len(series["ns"])}
        for field, values in series.items():
            ordered = sorted(values)
            modes[phase][field] = {
                "p50": statistics.median(values),
                "p95": ordered[math.ceil(len(values) * 0.95) - 1],
                "p99": ordered[math.ceil(len(values) * 0.99) - 1],
            }
    return report


def compare(executables, cpu, samples, destination, selected):
    rows = []
    digests = {}
    with tempfile.TemporaryDirectory(prefix="i1-validation-traces-") as work, \
         gzip.open(destination / "samples.csv.gz", "wt", newline="") as output, \
         gzip.open(destination / "traces.csv.gz", "wt", newline="") as traces:
        writer = csv.DictWriter(output, fieldnames=[
            "variant", "pass", "enrolled", "route", "workload", "sample", "phase", "units", *FIELDS])
        writer.writeheader()
        trace_writer = csv.writer(traces)
        trace_writer.writerow(["case", "request", "receipt_fingerprint", "receipt_state", "receipt_rejection",
                               "typed_status", "rev_before", "rev_after", "creations"])
        for pass_index, variants in enumerate((VARIANTS, tuple(reversed(VARIANTS))), start=1):
            cases = selected if pass_index == 1 else reversed(selected)
            for enrolled, route, workload in cases:
                case = f"{enrolled}-{route}-{workload}"
                for variant in variants:
                    print(f"{pass_index} {case} {variant}", flush=True)
                    prefix = Path(work) / case
                    csv_output = command("taskset", "-c", str(cpu), executables[variant],
                                         str(enrolled), route, workload, str(samples), prefix)
                    progress = {"variant": variant, "pass": pass_index, "enrolled": enrolled,
                                "route": route, "workload": workload}
                    metrics = list(csv.DictReader(csv_output.splitlines()))
                    if sum(row["phase"] == "batch" for row in metrics) != samples:
                        raise RuntimeError(f"Incomplete batches for {case} / {variant} / pass {pass_index}")
                    for raw in metrics:
                        row = {**progress, **raw}
                        writer.writerow(row)
                        rows.append(row)
                    output.flush()
                    case_digests = digests.setdefault(case, {})
                    for kind in ("bin", "trace"):
                        file = prefix.with_suffix(f".{kind}")
                        data = file.read_bytes()
                        digest = hashlib.sha256(data).hexdigest()
                        if kind == "trace" and kind not in case_digests:
                            for request, line in enumerate(data.decode().splitlines(), start=1):
                                row = line.split(",")
                                trace_writer.writerow([case, request, *([] if route == "agenda" else [""] * 3), *row])
                        if digest != case_digests.setdefault(kind, digest):
                            raise RuntimeError(f"Different {kind} for {case} / {variant} / pass {pass_index}")
                        file.unlink()
    return {"digests": digests, "measurements": summarize(rows)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base")
    parser.add_argument("anchor")
    parser.add_argument("output", type=Path)
    parser.add_argument("--work-dir", required=True, type=Path)
    parser.add_argument("--phase", choices=("all", "build", "measure"), default="all")
    parser.add_argument("--case", help="Run a single case, e.g. 10000-direct-transfer")
    parser.add_argument("--samples-per-pass", type=int, default=16)
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--cpu", type=int, default=min(os.sched_getaffinity(0)))
    options = parser.parse_args()
    if options.samples_per_pass < 1:
        parser.error("--samples-per-pass must be positive")
    selected = [case for case in CASES if not options.case or "-".join(map(str, case)) == options.case]
    if not selected:
        parser.error("unknown --case")
    revisions = {name: command("git", "rev-parse", f"{value}^{{commit}}", cwd=REPO)
                 for name, value in (("base", options.base), ("anchor", options.anchor))}
    revisions.update({f"{name}-profile": revision for name, revision in revisions.items()})
    options.work_dir = options.work_dir.resolve()
    executables = {}
    for variant, revision in revisions.items():
        path = options.work_dir / variant
        if options.phase != "measure":
            print(f"build {variant} {revision}", flush=True)
            build(path, revision, variant.endswith("-profile"), options.jobs)
        elif (path / "revision").read_text().strip() != revision:
            raise RuntimeError(f"Unexpected build revision in {path}")
        executables[variant] = path / "build/composite_i1_validation"
    if options.phase == "build":
        return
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
    options.output.mkdir(parents=True, exist_ok=True)
    report = compare(executables, options.cpu, options.samples_per_pass, options.output, selected)
    with gzip.open(options.output / "summary.json.gz", "wt") as summary:
        summary.write(json.dumps({**metadata, **report}, indent=2) + "\n")


if __name__ == "__main__":
    main()
