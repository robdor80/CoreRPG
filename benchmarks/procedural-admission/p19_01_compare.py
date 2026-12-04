"""Repeat the affected P19 workloads using the existing, uninstrumented MSI harness."""
import argparse
import csv
import json
import os
from pathlib import Path
import platform
import shutil
import tempfile

from run_msi import build, build_release, capture, digest, identity, measure

BASE = "3d5c676672f46906f547f454eb858a934f0dd7e3"
HERE = Path(__file__).resolve().parent
MODES = ("ordinary", "reserves", "scale-active", "scale-reserve")
NS_PER_MS = 1_000_000
MIB = 1024**2
LIMITS = {"p95_ms": 10, "p99_ms": 25, "working_set_mib": 256, "snapshot_mib": 128,
          "default_archive_mib": 64, "save_or_restore_ms": 3000}


def verify_harness(tree):
    for name in ("benchmark.cpp", "scale.hpp", "run_msi.py", "run.py"):
        if (HERE / name).read_bytes() != (tree / "benchmarks/procedural-admission" / name).read_bytes():
            raise ValueError(f"Original benchmark source changed: {name}")


def evaluate(report, original):
    problems = []
    checkpoints = {(row["scenario"], row["size"]): row["checkpoint_sha256"]
                   for row in original["rounds"] if row.get("checkpoint_sha256")}
    for row in report["runs"]:
        mode, size = row["scenario"], row["size"]
        if mode.startswith("scale-") and row["checkpoint_sha256"] != checkpoints[(mode, size)]:
            raise ValueError(f"Checkpoint differs from the original P19 evidence: {mode}/{size}")
        if row["revision"] != "corrected" or size != 10000:
            continue
        limits = {}
        for op in ("admit", "reject"):
            for percentile in ("p95", "p99"):
                limits[f"{op}_{percentile}_ms"] = (
                    row["timings_ns"][op][percentile] / NS_PER_MS, LIMITS[f"{percentile}_ms"])
        counters = row["counters"]
        limits["peak_ws_delta_mib"] = ((counters["peak_rss_kib"] * 1024 - counters["baseline_ws_bytes"]) / MIB,
                                      LIMITS["working_set_mib"])
        limits["snapshot_mib"] = (counters["save_bytes"] / MIB, LIMITS["snapshot_mib"])
        limits["default_archive_mib"] = (counters["save_bytes"] / MIB, LIMITS["default_archive_mib"])
        if mode.startswith("scale-"):
            for op in ("save_with_flush", "disk_read_restore"):
                limits[f"{op}_max_ms"] = (row["timings_ns"][op]["max"] / NS_PER_MS, LIMITS["save_or_restore_ms"])
            limits["fresh_restore_ms"] = (
                row["fresh_process_ns"]["fresh_process_read_restore"] / NS_PER_MS, LIMITS["save_or_restore_ms"])
        for key, (reading, limit) in limits.items():
            if reading > limit:
                problems.append({"round": row["round"], "scenario": mode,
                                 "metric": key, "value": reading, "limit": limit})
    return problems


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("base-tree", "base-build", "corrected-tree", "corrected-build", "original-summary", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--corrected-sha", required=True)
    args = parser.parse_args()
    if platform.system() != "Windows" or os.environ.get("VSCMD_ARG_TGT_ARCH") != "x64" or not shutil.which("cl"):
        parser.error("Use an MSVC x64 Developer PowerShell on the MSI")
    paths = {name: getattr(args, name).resolve() for name in vars(args) if name != "corrected_sha"}
    trees = {key: paths[f"{key}_tree"] for key in ("base", "corrected")}
    if HERE.parents[1] != trees["corrected"] or paths["base_build"] == paths["corrected_build"]:
        parser.error("Use the corrected checkout to run the harness and separate build caches")
    original_path = paths["original_summary"]
    original = json.loads(original_path.read_bytes())
    if original["revisions"]["i4"]["commit"] != BASE or not original.get("samples_sha256"):
        parser.error("Pass the complete original P19 summary for the exact certified base")
    verify_harness(trees["base"])
    expected = {"base": BASE, "corrected": args.corrected_sha}
    metadata = {key: identity(tree, expected[key]) for key, tree in trees.items()}
    libraries = {}
    for key, tree in trees.items():
        library, flags = build_release(tree, paths[f"{key}_build"])
        libraries[key] = library
        metadata[key].update(cmake=flags, library_sha256=digest(library))
    if metadata["base"]["cmake"] != metadata["corrected"]["cmake"]:
        raise RuntimeError("CMake generator or C++ flags differ between revisions")
    out = paths["output"]
    out.mkdir()
    report = {"environment": {"platform": platform.platform(), "processor": os.environ.get("PROCESSOR_IDENTIFIER"),
                              "visual_studio": os.environ.get("VCToolsVersion"),
                              "power_scheme": capture("powercfg", "/getactivescheme")},
              "revisions": metadata, "harness_sha256": {name: digest(HERE / name) for name in
                                                        ("benchmark.cpp", "scale.hpp", "run_msi.py", Path(__file__).name)},
              "original_summary_sha256": digest(original_path), "limits": LIMITS,
              "warmup_per_process": 1, "runs": []}
    report_file = out / "summary.json"

    def update():
        report_file.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8", newline="\n")

    workloads = [(key, mode, size) for key in trees for size in (1000, 10000) for mode in MODES]
    with tempfile.TemporaryDirectory(prefix="measurement-", dir=out.parent) as temp:
        executables = {}
        for key, tree in trees.items():
            exe = Path(temp) / f"{key}.exe"
            build(exe, tree, libraries[key], "i4")
            executables[key] = exe
            metadata[key]["exe_sha256"] = digest(exe)
        samples = out / "samples.csv"
        with samples.open("x", encoding="utf-8", newline="") as stream:
            writer = csv.writer(stream, lineterminator="\n")
            writer.writerow(("round", "revision", "scenario", "size", "operation", "sample", "value"))
            for round_number, order in enumerate((workloads, tuple(reversed(workloads))), 1):
                for key, mode, size in order:
                    count = 200 if size == 10000 else 30
                    print(f"Round {round_number}: {key} {mode} {size} ({count} samples)", flush=True)
                    data = measure(executables[key], mode, size, count, (round_number, key, mode, size), writer)
                    report["runs"].append({"round": round_number, "revision": key, "scenario": mode, "size": size,
                                           "samples": count, **data})
                    stream.flush()
                    update()
        for key, tree in trees.items():
            identity(tree, expected[key])
            if digest(libraries[key]) != metadata[key]["library_sha256"]:
                raise RuntimeError(f"Library changed during measurement: {key}")
        report["samples_sha256"] = digest(samples)
        report["failures"] = evaluate(report, original)
        report["status"] = "FAIL" if report["failures"] else "PASS"
        update()


if __name__ == "__main__":
    main()
