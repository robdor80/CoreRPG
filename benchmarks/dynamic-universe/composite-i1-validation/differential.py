#!/usr/bin/env python3
"""Run the same behavioral and fault-injection tests across the I1 Release libraries."""

import argparse
import gzip
import json
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET

from run import REPO

GROUPS = {
    "behavior": ("composite_effects", "typed_state", "agenda", "procedural_admission", "procedural_reserves"),
    "persistence-allocation": ("persistence_allocation",),
    "typed-allocation": ("typed_schema_allocation",),
    "agenda-allocation": ("timeline_allocation",),
    "admission-allocation": ("procedural_allocation",),
}

CHANGED_ALLOCATION_COUNTS = {
    ("TimelineAllocation.I1TypedAdvanceAndJointRestoreInjectEveryAllocation", "injected_advance_allocations"),
    ("TimelineAllocation.NumericDirectPublicationIsAtomicWithAndWithoutASharedSnapshot", "shared_copy_allocations"),
    ("TimelineAllocation.NumericDirectPublicationIsAtomicWithAndWithoutASharedSnapshot", "exclusive_publication_allocations"),
}


def outcome(xml):
    return {f"{test.get('classname')}.{test.get('name')}": {
        "result": test.get("result"),
        "properties": {item.get("name"): item.get("value") for item in test.findall("properties/property")},
    } for test in ET.parse(xml).iterfind(".//testcase")}


def compare(reference, candidate, allow_allocation_changes):
    if reference.keys() != candidate.keys():
        raise RuntimeError("The Release libraries ran different groups")
    for group, expected_tests in reference.items():
        actual_tests = candidate[group]
        if expected_tests.keys() != actual_tests.keys():
            raise RuntimeError(f"Different tests for {group}")
        for name, expected in expected_tests.items():
            actual = actual_tests[name]
            if expected["result"] != actual["result"] or expected["properties"].keys() != actual["properties"].keys():
                raise RuntimeError(f"Different outcome for {name}")
            for key, value in expected["properties"].items():
                other = actual["properties"][key]
                if allow_allocation_changes and (name, key) in CHANGED_ALLOCATION_COUNTS:
                    lower_bound = 0 if key == "exclusive_publication_allocations" else 1
                    if not lower_bound <= int(other) < int(value):
                        raise RuntimeError(f"Unexpected allocation count for {name}/{key}: {value} -> {other}")
                elif value != other:
                    raise RuntimeError(f"Different evidence for {name}/{key}: {value} -> {other}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work_dir", type=Path, help="directory produced by run.py --phase build")
    parser.add_argument("gtest_build", type=Path, help="configured CoreRPG development build")
    parser.add_argument("output", type=Path)
    parser.add_argument("--localized", action="store_true", help="compare R-I1-01B with its forced general path")
    parser.add_argument("--indexed", action="store_true", help="compare R-I1-01C with the historical libraries")
    options = parser.parse_args()
    options.output.mkdir(parents=True, exist_ok=True)
    gtest = options.gtest_build.resolve()
    manifest = {}
    if options.indexed:
        variants = ("base", "anchor", "localized", "indexed")
        # Compile identical historical cases against all four headers. The
        # C-only tests use new profile declarations and run separately.
        tests = options.work_dir.resolve() / "localized/source/tests"
    else:
        variants = ("base", "anchor", "localized-general", "localized") if options.localized else ("base", "anchor")
        tests = REPO / "tests"
    for variant in variants:
        root = options.work_dir.resolve() / variant
        source = root / "source"
        manifest[variant] = {"revision": (root / "revision").read_text().strip(), "groups": {}}
        for group, files in GROUPS.items():
            name = f"{variant}-{group}"
            executable = root / name
            xml = root / f"{name}.xml"
            args = ["c++", "-std=c++20", "-O2", f"-I{source / 'include'}",
                    f"-I{gtest / '_deps/googletest-src/googletest/include'}",
                    f'-DCORERPG_SOURCE_DIR="{REPO}"',
                    *(tests / f"{file}_test.cpp" for file in files),
                    gtest / "lib/libgtest_main.a", gtest / "lib/libgtest.a",
                    root / "build/core/libCoreRPG.a", "-pthread", "-o", executable]
            subprocess.run(args, check=True)
            data = subprocess.check_output([executable, f"--gtest_output=xml:{xml}"])
            with gzip.open(options.output / f"{name}.log.gz", "wb") as log:
                log.write(data)
            manifest[variant]["groups"][group] = outcome(xml)
    for variant in variants[1:]:
        compare(manifest["base"]["groups"], manifest[variant]["groups"], variant in ("localized", "indexed"))
    with gzip.open(options.output / "differential.json.gz", "wt") as report:
        json.dump(manifest, report, indent=2)
        report.write("\n")


if __name__ == "__main__":
    main()
