#!/usr/bin/env python3
"""Run the same behavioral and fault-injection tests against both Release libraries."""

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


def outcome(xml):
    return {f"{test.get('classname')}.{test.get('name')}": {
        "result": test.get("result"),
        "properties": {item.get("name"): item.get("value") for item in test.findall("properties/property")},
    } for test in ET.parse(xml).iterfind(".//testcase")}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work_dir", type=Path, help="directory produced by run.py --phase build")
    parser.add_argument("gtest_build", type=Path, help="configured CoreRPG development build")
    parser.add_argument("output", type=Path)
    options = parser.parse_args()
    options.output.mkdir(parents=True, exist_ok=True)
    gtest = options.gtest_build.resolve()
    manifest = {}
    for variant in ("base", "anchor"):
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
                    *(REPO / f"tests/{file}_test.cpp" for file in files),
                    gtest / "lib/libgtest_main.a", gtest / "lib/libgtest.a",
                    root / "build/core/libCoreRPG.a", "-pthread", "-o", executable]
            subprocess.run(args, check=True)
            data = subprocess.check_output([executable, f"--gtest_output=xml:{xml}"])
            with gzip.open(options.output / f"{name}.log.gz", "wb") as log:
                log.write(data)
            manifest[variant]["groups"][group] = outcome(xml)
    if manifest["base"]["groups"] != manifest["anchor"]["groups"]:
        raise RuntimeError("The Release libraries produced different test results or allocation-failure counts")
    with gzip.open(options.output / "differential.json.gz", "wt") as report:
        json.dump(manifest, report, indent=2)
        report.write("\n")


if __name__ == "__main__":
    main()
