"""Compare two passes from the same reusable benchmark profile."""
import argparse
import json
from pathlib import Path
from statistics import median


def load(path):
    data = json.loads(path.read_text(encoding="utf-8"))
    if data["schema"] != 2 or data["status"] != "pass":
        raise ValueError(f"A completed reusable run is required: {path}")
    return data


def href(data):
    hardware = data["hardware"]
    return {key: hardware[key] for key in ("system", "cpu", "ram", "os", "power_plan", "disks")}


def compare(before, after):
    if before["provenance"]["source_sha256"] != after["provenance"]["source_sha256"]:
        raise ValueError("Benchmark source fingerprints differ")
    if before["runs"].keys() != after["runs"].keys():
        raise ValueError("Scenario sets differ")
    before_identity, after_identity = (entry["provenance"]["embedded_identity"] for entry in (before, after))
    keys = ("msvc", "compiler_full", "configuration", "architecture")
    same_toolchain = all(before_identity[key] == after_identity[key] for key in keys)
    same_toolchain &= before["provenance"]["cmake"] == after["provenance"]["cmake"]
    output = {"before_core": before["core_sha"], "after_core": after["core_sha"],
              "same_recorded_host_profile": href(before) == href(after),
              "same_toolchain": same_toolchain,
              "scenarios": {}}
    for scenario, previous in before["runs"].items():
        current = after["runs"][scenario]
        record = {}
        for key in ("checkpoint_sha256", "final_sha256", "continuation_trace_sha256", "benchmark_trace_sha256"):
            record[key + "_matches"] = previous[0][key] == current[0][key]
        for role in ("writer", "reader"):
            summary = {}
            record[role] = summary
            for phase, reference in previous[0][role]["metrics"].items():
                old = [rep[role]["metrics"][phase] for rep in previous]
                new = [rep[role]["metrics"][phase] for rep in current]
                if any(any(metric[k] != reference[k] for k in ("samples", "logical_batches_per_sample", "operations"))
                       for metric in old + new):
                    raise ValueError(f"Timing shapes differ for {scenario}/{role}/{phase}")
                old_p95 = [metric["p95_ms_per_logical_batch"] for metric in old]
                new_p95 = [metric["p95_ms_per_logical_batch"] for metric in new]
                low_precision = any(metric["low_precision_samples"] for metric in old + new)
                old_median = median(old_p95)
                summary[phase] = {
                    "before_p95_ms_per_logical_batch_by_repetition": old_p95,
                    "after_p95_ms_per_logical_batch_by_repetition": new_p95,
                    "after_over_before_median": None if low_precision or not old_median else median(new_p95) / old_median,
                    "low_precision_samples_present": low_precision,
                }
        output["scenarios"][scenario] = record
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    args = parser.parse_args()
    print(json.dumps(compare(load(args.before), load(args.after)), indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
