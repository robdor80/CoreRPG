"""Run the I3 workloads in separate MSI processes and retain raw samples."""

import argparse
import hashlib
import json
import math
from pathlib import Path
import platform
import subprocess


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def metrics(samples, operations):
    if len(samples) != 30 or any(value <= 0 for value in samples):
        raise ValueError("Invalid sample count or elapsed time")
    ordered = sorted(samples)
    return {
        f"p{p}_ms": ordered[math.ceil(p * len(samples) / 100) - 1] for p in (50, 95, 99)
    } | {"operations_per_second": 1000 * operations * len(samples) / sum(samples)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--sha", required=True)
    args = parser.parse_args()
    exe = args.exe.resolve(strict=True)
    out = args.out.resolve()
    out.mkdir()
    report = {
        "host": platform.node(), "platform": platform.platform(),
        "exe_sha256": digest(exe), "core_sha": args.sha, "runs": [],
    }
    for repetition in (1, 2):
        for entities in (1000, 10000):
            for scenario in ("transfer", "creation", "mixed", "late-reject"):
                folder = out / f"rep-{repetition}" / f"{entities}-{scenario}"
                folder.mkdir(parents=True)
                snapshot = folder / "last.crpgtime"
                command = [str(exe), str(entities), scenario, str(snapshot)]
                with (folder / "raw.json").open("wb") as raw, (folder / "stderr.log").open("wb") as log:
                    run = subprocess.run(command, stdout=raw, stderr=log, timeout=180, check=True)
                row = json.loads((folder / "raw.json").read_text(encoding="utf-8"))
                if (row["core_sha"], row["entities"], row["scenario"], row["warmup"]) != (
                    args.sha, entities, scenario, 5
                ):
                    raise ValueError(f"Unexpected benchmark identity in {folder}")
                report["runs"].append({
                    "command": command, "exit": run.returncode,
                    "repetition": repetition, "entities": entities, "scenario": scenario,
                    "apply": metrics(row["apply_ms"], row["effects_per_batch"]),
                    "save": metrics(row["save_ms"], 1), "restore": metrics(row["restore_ms"], 1),
                    "rss_peak_bytes": row["rss_peak_bytes"],
                    "rss_incremental_bytes": row["rss_peak_bytes"] - row["rss_baseline_bytes"],
                    "rss_ready_incremental_bytes": row["rss_world_ready_bytes"] - row["rss_baseline_bytes"],
                    "snapshot_bytes": row["snapshot_bytes"], "snapshot_sha256": digest(snapshot),
                })
                (out / "summary.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    if digest(exe) != report["exe_sha256"]:
        raise RuntimeError("Benchmark executable was changed during measurement")


if __name__ == "__main__":
    main()
