#!/usr/bin/env python3
"""Replay the I1 workloads across the reference, anchor, localized and indexed revisions."""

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
FIELDS = ("ns", "queries", "allocations", "requested_bytes", "rss_kib", "hwm_kib")


def command(*args, **kwargs):
    return subprocess.check_output(args, text=True, **kwargs).strip()


def replace_once(code, old, new):
    if code.count(old) != 1:
        raise RuntimeError(f"Expected a single instrumentation marker: {old.strip()}")
    return code.replace(old, new)


def instrument(source, localized, measure_cleanup, projection):
    composite = source / "src/composite_effects.cpp"
    if localized:
        code = '#include "profile.hpp"\n' + composite.read_text()
        markers = (
            ("    const auto revision = world.revision();", "preflight"),
            ("            replacements.emplace();", "staging"),
            ("            candidate = std::make_shared<State>(before);", "typed_copy"),
            ("            for (std::size_t i = 0; i < result.creation_count; ++i)", "creation_setup"),
            ("            staged.emplace(world);", "world_copy"),
            ("        Staging effects{", "staging"),
            ("        if (!effects.conserved(", "conservation"),
            ("        if (staged && staged->revision_", "save_budget"),
            ("        auto status = after.domain_snapshot(", "snapshot_validator"),
            ("        status = after.domain_composite({", "transaction_validator"),
            ("        if (edits) {", "publication"),
            ("                candidate = std::make_shared<State>(before);", "typed_copy"),
            ("                edits->publish(*candidate);", "publication"),
            ("        return result;\n    } catch (const std::bad_alloc&)", "cleanup"),
        )
        for marker, phase in markers:
            if phase == "preflight":
                hook = "    ::composite_profile::Apply profile;\n"
            else:
                indent = marker[:len(marker) - len(marker.lstrip())]
                hook = f"{indent}profile.mark(::composite_profile::{phase});\n"
            code = replace_once(code, "\n" + marker, "\n" + hook + marker)
    else:
        profile = BENCH.parent / "composite-i1-review" / "profile.patch"
        subprocess.run(["patch", "-p1", "--input", profile], cwd=source, check=True)
        code = composite.read_text()
    if measure_cleanup:
        code = replace_once(code,
            "    const auto reject = [revision](StateStatus status) { return CompositeResult{{status, revision, revision}}; };",
            "    const auto reject = [revision, &profile](StateStatus status) {\n"
            "        profile.mark(::composite_profile::cleanup);\n"
            "        return CompositeResult{{status, revision, revision}};\n    };")
    composite.write_text(code)
    typed = source / "src/typed_state.cpp"
    marker = "            const auto count = profile.bootstrap_dependencies\n"
    code = replace_once(typed.read_text(), marker,
        "            if (profile.bootstrap_dependencies) ++::validation_profile::queries;\n" + marker)
    if projection:
        for marker, hook in (
            ("                                                const PropertyEdits* edits, SnapshotAnchor* anchor) const noexcept {\n"
             "    const auto& rules = profile.dependency_projection->rules;", None),
            ("        auto index = std::make_shared<ReverseDependencies>();",
             "::validation_profile::IndexCost cost{::validation_profile::rebuilds++ == 0 ?\n"
             "            ::validation_profile::index_construction : ::validation_profile::index_reconstruction};"),
            ("    if (!reverse_dependencies) {", "::validation_profile::IndexCost cost{::validation_profile::index_update};"),
        ):
            if hook is None:
                code = replace_once(code, marker, marker + "\n    ++::validation_profile::queries;")
            else:
                indent = marker[:len(marker) - len(marker.lstrip())]
                code = replace_once(code, "\n" + marker, "\n" + indent + hook + "\n" + marker)
    typed.write_text('#include "validation_profile.hpp"\n' + code)


def build(path, revision, variant, intervention, jobs):
    instrumented = variant.endswith("-profile")
    projection = variant.startswith(("indexed", "projected"))
    path.mkdir(parents=True, exist_ok=True)
    source = path / "source"
    source.mkdir()
    with tempfile.TemporaryFile() as archive:
        subprocess.run(["git", "archive", revision], cwd=REPO, stdout=archive, check=True)
        archive.seek(0)
        with tarfile.open(fileobj=archive) as snapshot:
            snapshot.extractall(source, filter="data")
    if variant.startswith("localized-general"):
        composite = source / "src/composite_effects.cpp"
        marker = "if (std::ranges::all_of(tx.effects,"
        composite.write_text(replace_once(composite.read_text(), marker, "if (false && std::ranges::all_of(tx.effects,"))
    if instrumented:
        instrument(source, variant.startswith("localized") or projection, intervention, projection)
    with (path / "build.log").open("w") as log:
        for arguments in (
            ["cmake", "-S", BENCH, "-B", path / "build", f"-DCORE_SOURCE_DIR={source}",
             "-DCMAKE_BUILD_TYPE=Release", f"-DPROFILE_COMPOSITE={'ON' if instrumented else 'OFF'}",
             f"-DDEPENDENCY_PROJECTION={'ON' if projection else 'OFF'}"],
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
        if phase == "batch":
            rates = sorted(64_000_000_000 / ns for ns in series["ns"])
            modes[phase]["throughput_tx_per_second"] = {
                "p50": statistics.median(rates),
                "p05": rates[math.ceil(len(rates) * 0.05) - 1],
                "p01": rates[math.ceil(len(rates) * 0.01) - 1],
            }
    return report


def host_counters():
    paths = ("/sys/fs/cgroup/cpu.stat", "/proc/stat", "/proc/pressure/cpu",
             "/proc/pressure/memory", "/proc/interrupts", "/proc/self/status")
    return {path: Path(path).read_text() for path in paths if Path(path).is_file()}


def compare(executables, cpu, samples, destination, selected, passes):
    rows = []
    digests = {}
    with tempfile.TemporaryDirectory(prefix="i1-validation-traces-") as work, \
         gzip.open(destination / "samples.csv.gz", "wt", newline="") as output, \
         gzip.open(destination / "traces.csv.gz", "wt", newline="") as traces, \
         gzip.open(destination / "host.jsonl.gz", "wt") as host:
        writer = csv.DictWriter(output, fieldnames=[
            "variant", "pass", "enrolled", "route", "workload", "sample", "phase", "units", *FIELDS])
        writer.writeheader()
        trace_writer = csv.writer(traces)
        trace_writer.writerow(["case", "request", "receipt_fingerprint", "receipt_state", "receipt_rejection",
                               "typed_status", "rev_before", "rev_after", "creations"])
        measured = tuple(executables)
        for pass_index in range(1, passes + 1):
            variants = measured if pass_index % 2 else tuple(reversed(measured))
            cases = selected if pass_index % 2 else reversed(selected)
            for enrolled, route, workload in cases:
                case = f"{enrolled}-{route}-{workload}"
                for variant in variants:
                    print(f"{pass_index} {case} {variant}", flush=True)
                    prefix = Path(work) / case
                    before = host_counters()
                    mode = ["full"] if variant.startswith("projected") else ["legacy"] if variant.startswith("legacy") else []
                    csv_output = command("taskset", "-c", str(cpu), executables[variant],
                                         str(enrolled), route, workload, str(samples), prefix, *mode)
                    progress = {"variant": variant, "pass": pass_index, "enrolled": enrolled,
                                "route": route, "workload": workload}
                    host.write(json.dumps({**progress, "before": before, "after": host_counters()}) + "\n")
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
    parser.add_argument("--localized", help="R-I1-01B engine revision")
    parser.add_argument("--indexed", help="R-I1-01C engine revision")
    parser.add_argument("--work-dir", required=True, type=Path)
    parser.add_argument("--phase", choices=("all", "build", "measure"), default="all")
    parser.add_argument("--case", action="append", help="Select a case, e.g. 10000-direct-transfer. Repeat to select more.")
    parser.add_argument("--samples-per-pass", type=int, default=16)
    parser.add_argument("--passes", type=int, default=2)
    parser.add_argument("--variants", nargs="+", help="Build and measure only these variants, in the given order")
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--cpu", type=int, default=min(os.sched_getaffinity(0)))
    options = parser.parse_args()
    if options.samples_per_pass < 1 or options.passes < 1:
        parser.error("--samples-per-pass and --passes must be positive")
    cases = CASES if not options.localized else [
        (scale, route, work) for scale in SCALES for route, workloads in ROUTES.items()
        for work in (*workloads, "linked-transfer", "fanout")]
    if options.indexed:
        cases += [(scale, route, work) for scale in SCALES for route in ROUTES
                  for work in (("retained", "valid-fanout", "variable") if route == "direct" else ("retained",))]
    selected = [case for case in cases if not options.case or "-".join(map(str, case)) in options.case]
    if not selected or (options.case and len(selected) != len(set(options.case))):
        parser.error("unknown --case")
    revisions = {name: command("git", "rev-parse", f"{value}^{{commit}}", cwd=REPO)
                 for name, value in (("base", options.base), ("anchor", options.anchor))}
    revisions.update({f"{name}-profile": revision for name, revision in revisions.items()})
    if options.localized:
        localized = command("git", "rev-parse", f"{options.localized}^{{commit}}", cwd=REPO)
        revisions.update({name: localized for name in (
            "localized", "localized-profile", "localized-general", "localized-general-profile")})
    if options.indexed:
        indexed = command("git", "rev-parse", f"{options.indexed}^{{commit}}", cwd=REPO)
        revisions.update({name: indexed for name in (
            "indexed", "indexed-profile", "projected", "projected-profile", "legacy", "legacy-profile")})
    if options.variants:
        if any(name not in revisions for name in options.variants):
            parser.error("unknown --variants entry")
        revisions = {name: revisions[name] for name in options.variants}
    options.work_dir = options.work_dir.resolve()
    executables, built = {}, set()
    for variant, revision in revisions.items():
        library = variant
        if variant.startswith(("projected", "legacy")):
            library = "indexed-profile" if variant.endswith("-profile") else "indexed"
        path = options.work_dir / library
        if options.phase != "measure" and library not in built:
            print(f"build {library} {revision}", flush=True)
            build(path, revision, library, bool(options.localized), options.jobs)
            built.add(library)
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
        "available_affinity": sorted(os.sched_getaffinity(0)),
        "thread_cpu_clock": "CLOCK_THREAD_CPUTIME_ID",
        "cpuinfo": next((line.split(":", 1)[-1].strip() for line in Path("/proc/cpuinfo").read_text().splitlines()
                         if line.startswith("model name")), None),
        "cpu_quota": Path("/sys/fs/cgroup/cpu.max").read_text().strip(),
        "memory_limit_bytes": Path("/sys/fs/cgroup/memory.max").read_text().strip(),
        "compiler": command("c++", "--version").splitlines()[0],
        "cmake": command("cmake", "--version").splitlines()[0],
        "build_type": "Release",
        "samples_per_pass": options.samples_per_pass,
        "passes": options.passes,
        "warmup_per_pass": 4,
        "batch_size": 64,
        "seed": 3401,
    }
    options.output.mkdir(parents=True, exist_ok=True)
    report = compare(executables, options.cpu, options.samples_per_pass, options.output, selected, options.passes)
    with gzip.open(options.output / "summary.json.gz", "wt") as summary:
        summary.write(json.dumps({**metadata, **report}, indent=2) + "\n")


if __name__ == "__main__":
    main()
