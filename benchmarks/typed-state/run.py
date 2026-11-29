"""Run the independent I2 profile and preserve all raw measurements."""
from argparse import ArgumentParser
import json
import math
from pathlib import Path
import subprocess


def percentiles(samples):
    assert len(samples) == 30 and all(value > 0 for value in samples)
    ordered = sorted(samples)
    return {f"p{p}_ms": ordered[math.ceil(len(ordered) * p / 100) - 1] for p in (50, 95, 99)}


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    exe = args.exe.resolve(strict=True)
    output = args.out.resolve()
    output.mkdir()
    reports = {}
    for count in (1000, 10000):
        reports[count] = []
        for repetition in (1, 2):
            prefix = output / f"entities-{count}-rep-{repetition}"
            call = subprocess.run([str(exe), str(count), str(prefix.with_suffix(".bin"))],
                                  capture_output=True, text=True, timeout=180)
            prefix.with_suffix(".log").write_text(call.stderr, encoding="utf-8")
            call.check_returncode()
            raw = json.loads(call.stdout)
            assert raw["entities"] == count and raw["effects_per_batch"] == 64 and raw["warmup"] == 5
            prefix.with_suffix(".json").write_text(call.stdout, encoding="utf-8")
            reports[count].append({
                "core_sha": raw["core_sha"],
                "snapshot_bytes": raw["snapshot_bytes"],
                "rss_incremental_bytes": raw["rss_world_ready_bytes"] - raw["rss_baseline_bytes"],
                "rss_peak_bytes": raw["rss_peak_bytes"],
                **{metric: percentiles(values) for metric, values in raw.items() if metric.endswith("_ms")},
            })
    (output / "summary.json").write_text(json.dumps(reports, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
