#!/usr/bin/env python3
"""Compare the I2, I3 and I4 Release libraries with one MSVC x64 admission harness."""
import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import tempfile

from run import HERE, I2_SHA, capture, summarize

I3_SHA = "fba46cbb515920fb6200b6384ebad5c7c57a1e42"


def digest(path):
    with path.open("rb") as stream:
        checksum = hashlib.sha256()
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            checksum.update(chunk)
        return checksum.hexdigest()


def identity(tree, expected):
    sha = capture("git", "-C", tree, "rev-parse", "HEAD")
    if sha != expected or capture("git", "-C", tree, "status", "--porcelain"):
        raise ValueError(f"{tree} must be a clean checkout at {expected}")
    return {"commit": sha, "tree": capture("git", "-C", tree, "rev-parse", "HEAD^{tree}")}


def build_release(tree, directory):
    subprocess.run(["cmake", "-S", tree, "-B", directory, "-DBUILD_TESTING=OFF",
                    "-DCORERPG_BUILD_CONTENT_JSON=OFF", "-A", "x64"], check=True, timeout=180)
    cache_file = directory / "CMakeCache.txt"
    cache = dict(line.split("=", 1) for line in cache_file.read_text(encoding="utf-8").splitlines()
                 if "=" in line and not line.startswith(("#", "//")))
    if (not cache.get("CMAKE_GENERATOR:INTERNAL", "").startswith("Visual Studio") or
            cache.get("CMAKE_GENERATOR_PLATFORM:INTERNAL") != "x64" or
            Path(cache["CMAKE_HOME_DIRECTORY:INTERNAL"]).resolve() != tree):
        raise ValueError(f"{directory} is not a Visual Studio x64 build for {tree}")
    subprocess.run(["cmake", "--build", directory, "--config", "Release", "--target", "CoreRPG", "--parallel", "2"],
                   check=True, timeout=600)
    library = (directory / "Release/CoreRPG.lib").resolve(strict=True)
    metadata = {name.split(":", 1)[0]: value for name, value in cache.items() if name.startswith(
        ("CMAKE_CXX_FLAGS:", "CMAKE_CXX_FLAGS_RELEASE:", "CMAKE_GENERATOR:", "CMAKE_GENERATOR_PLATFORM:",
         "CMAKE_GENERATOR_TOOLSET:"))}
    return library, metadata


def build(executable, tree, library, version):
    command = ["cl", "/nologo", "/std:c++20", "/EHsc", "/O2", "/MD", "/DNDEBUG", "/Zc:__cplusplus",
               f"/I{tree / 'include'}", f"/I{tree / 'tests'}"]
    if version != "i2":
        command.append("/DCORERPG_BENCH_I3")
    if version == "i4":
        command.append("/DCORERPG_BENCH_I4")
    command += [str(HERE / "benchmark.cpp"), str(library), "Psapi.lib", f"/Fe:{executable}"]
    subprocess.run(command, cwd=executable.parent, check=True, timeout=180)


def measure(executable, mode, size, samples, row_prefix, writer):
    command = [executable, mode, str(size), str(samples)]
    checkpoint_hash = None
    fresh = {}
    if mode.startswith("scale-"):
        checkpoint = executable.parent / "checkpoint.bin"
        command.append(checkpoint)
        output = subprocess.check_output(command, text=True, timeout=600)
        checkpoint_hash = digest(checkpoint)
        control = subprocess.check_output([*command, "read"], text=True, timeout=120)
        fresh = {operation: int(value) for operation, index, value in csv.reader(control.splitlines()) if index == "1"}
        if "fresh_process_read_restore" not in fresh:
            raise ValueError(f"Missing independent restore for {mode}")
        for operation, value in fresh.items():
            writer.writerow((*row_prefix, operation, 1, value))
        if digest(checkpoint) != checkpoint_hash:
            raise RuntimeError("Independent restore changed the checkpoint")
        checkpoint.unlink()
    else:
        output = subprocess.check_output(command, text=True, timeout=600)
    operations = {}
    for operation, raw_index, raw_value in csv.reader(output.splitlines()):
        index, value = int(raw_index), int(raw_value)
        series = operations.setdefault(operation, [])
        if index != (len(series) + 1 if index else 0) or (index == 0 and series):
            raise ValueError(f"Unexpected sample index for {operation}: {index}")
        series.append(value)
        writer.writerow((*row_prefix, operation, index, value))
    counters = {name: values[0] for name, values in operations.items()
                if name.endswith(("_bytes", "_count")) or name in {"peak_rss_kib", "origin_records"}}
    if any(len(operations[name]) != 1 for name in counters):
        raise ValueError("Repeated single-observation counter")
    timing = {name: values for name, values in operations.items() if name not in counters}
    if not timing or any(len(values) != samples for values in timing.values()):
        raise ValueError(f"Incomplete timing series for {mode} at {size}")
    if "ready_ws_bytes" in counters:
        counters["ready_incremental_ws_bytes"] = counters["ready_ws_bytes"] - counters["baseline_ws_bytes"]
        counters["ready_incremental_private_bytes"] = (counters["ready_private_bytes"] -
                                                       counters["baseline_private_bytes"])
    if "compose" in timing:
        timing["compose_per_unit"] = [value / counters["coherent_unit_count"] for value in timing["compose"]]
    if "disk_write_flush" in timing:
        timing["save_with_flush"] = [encode + flush
                                     for encode, flush in zip(timing["serialize"], timing["disk_write_flush"])]
    if counters.get("origin_records"):
        for name in ("origin_key_bytes", "origin_payload_bytes", "origin_section_bytes"):
            counters[f"average_{name}"] = counters[name] / counters["origin_records"]
    result = {"timings_ns": summarize(timing), "counters": counters}
    if checkpoint_hash:
        result.update(fresh_process_ns=fresh, checkpoint_sha256=checkpoint_hash)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for version in ("i2", "i3", "i4"):
        parser.add_argument(f"--{version}-tree", type=Path, required=True)
        parser.add_argument(f"--{version}-build", type=Path, required=True)
    parser.add_argument("--i4-sha", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if platform.system() != "Windows" or os.environ.get("VSCMD_ARG_TGT_ARCH") != "x64" or not shutil.which("cl"):
        parser.error("Use an MSVC x64 Developer PowerShell on the MSI")
    revisions = {}
    trees = {}
    build_dirs = {}
    libraries = {}
    for label, sha in (("i2", I2_SHA), ("i3", I3_SHA), ("i4", args.i4_sha)):
        trees[label] = getattr(args, f"{label}_tree").resolve(strict=True)
        build_dirs[label] = getattr(args, f"{label}_build").resolve()
        revisions[label] = identity(trees[label], sha)
    if trees["i4"] != HERE.parents[1]:
        parser.error("Run the harness from the exact clean I4 checkout")
    if len(set(build_dirs.values())) != len(build_dirs):
        parser.error("Use a separate CMake cache for each revision")
    for label, tree in trees.items():
        libraries[label], configuration = build_release(tree, build_dirs[label])
        revisions[label].update(library_sha256=digest(libraries[label]), cmake=configuration)
    if any(revisions[label]["cmake"] != revisions["i4"]["cmake"] for label in revisions):
        raise RuntimeError("CMake generator or C++ flags differ between comparisons")
    args.output = args.output.resolve()
    args.output.mkdir()
    report = {"environment": {"platform": platform.platform(),
                              "processor": os.environ.get("PROCESSOR_IDENTIFIER"),
                              "visual_studio": os.environ.get("VCToolsVersion"),
                              "power_scheme": capture("powercfg", "/getactivescheme")},
              "revisions": revisions,
              "sources_sha256": {name: digest(HERE / name) for name in ("benchmark.cpp", "scale.hpp", "run_msi.py")},
              "warmup_per_process": 1,
              "thread_cpu_note": "GetThreadTimes uses 100 ns units, zero samples can reflect clock granularity.",
              "rounds": []}
    with tempfile.TemporaryDirectory(prefix="i4-", dir=args.output.parent) as scratch:
        executables = {}
        for label, tree in trees.items():
            executables[label] = Path(scratch) / f"{label}.exe"
            build(executables[label], tree, libraries[label], label)
            revisions[label]["exe_sha256"] = digest(executables[label])
        workloads = [(mode, size, label) for size in (1000, 10000)
                     for mode, labels in (("ordinary", ("i2", "i4")), ("reserves", ("i3", "i4")))
                     for label in labels]
        workloads += [("plan", case, "i4") for case in ("normal", "scarce")]
        workloads += [("portfolio", f"fixture.{name}", "i4") for name in ("station", "village", "industry")]
        workloads += [(mode, size, "i4") for size in (1000, 10000)
                      for mode in ("scale-active", "scale-reserve", "scale-control")]
        samples_file = args.output / "samples.csv"
        with samples_file.open("w", newline="", encoding="utf-8") as raw:
            writer = csv.writer(raw, lineterminator="\n")
            writer.writerow(("round", "revision", "scenario", "size", "operation", "sample", "value"))
            for round_number, order in enumerate((workloads, list(reversed(workloads))), 1):
                for mode, size, label in order:
                    count = 200 if size == 10000 else 30
                    result = measure(executables[label], mode, size, count,
                                     (round_number, label, mode, size), writer)
                    report["rounds"].append({"round": round_number, "revision": label, "scenario": mode,
                                             "size": size, "samples": count, **result})
                    raw.flush()
                    (args.output / "summary.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        for label in trees:
            identity(trees[label], revisions[label]["commit"])
            if digest(libraries[label]) != revisions[label]["library_sha256"]:
                raise RuntimeError(f"Library changed during measurement: {label}")
        report["samples_sha256"] = digest(samples_file)
        (args.output / "summary.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
