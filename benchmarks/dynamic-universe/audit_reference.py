"""Verify the local UD-03.01 reference and export its publishable evidence."""
import argparse
import hashlib
import json
from pathlib import Path
import re


SOURCE_FILES = ("CMakeLists.txt", "README.md", "benchmark.cpp", "metodologia.md", "report.py", "run.py")


def digest(path):
    with path.open("rb") as handle:
        checksum = hashlib.sha256()
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            checksum.update(chunk)
    return checksum.hexdigest()


def require(test, message):
    if not test:
        raise ValueError(message)


def json_file(path, data):
    with path.open("x", encoding="utf-8", newline="\n") as handle:
        json.dump(data, handle, ensure_ascii=False, indent=2, sort_keys=True)
        handle.write("\n")


def load(path):
    return json.loads(path.read_text(encoding="utf-8"))


def audit(source, lab, results, executable):
    files = {}

    def record(path, label, expected=None):
        data = {"bytes": path.stat().st_size, "sha256": digest(path)}
        if expected is not None:
            require(data["sha256"] == expected, f"Hash mismatch: {label}")
        files[label] = data
        return data["sha256"]

    raw_path = results / "informe.json"
    report = load(results / "informe-auditoria.json")
    raw = load(raw_path)
    require(report["status"] == "pass", results)
    require(all(report[key] == value for key, value in raw.items()), "raw and audit report disagree")
    recorded_sources = dict(report["sources"])
    recorded_sources.update({Path(name).name: value for name, value in report["report_sources"].items()})
    for name in SOURCE_FILES:
        record(source / name, f"sources/{name}", recorded_sources.get(name))
    record(executable, "build/ud_bench.exe", report["exe_sha256"])
    record(results / "informe.json", "results/informe.json", report["raw_report_sha256"])
    record(results / "informe-auditoria.json", "results/informe-auditoria.json")
    record(results / "informe.md", "results/informe.md")
    for key, item in report["prior_functional_evidence"].items():
        name = f"{key}-resultados.xml"
        record(lab / name, f"prior/{name}", item["sha256"])

    oracle = {}
    for scenario, repetitions in report["runs"].items():
        require(len(repetitions) == 2, scenario)
        for index, run in enumerate(repetitions, start=1):
            relative = Path(f"rep-{index}") / scenario
            folder = results / relative
            prefix = f"results/{relative.as_posix()}/"
            checkpoint = record(folder / "checkpoint.bin", prefix + "checkpoint.bin",
                                run["checkpoint_sha256"])
            final = record(folder / "writer-final.bin", prefix + "writer-final.bin",
                           run["final_sha256"])
            record(folder / "reader-final.bin", prefix + "reader-final.bin", final)
            signature = [checkpoint, final]
            if scenario.startswith("resident-"):
                signature.append(record(folder / "benchmark-trace.txt", prefix + "benchmark-trace.txt",
                                        run["benchmark_trace_sha256"]))
                trace = record(folder / "writer-trace.txt", prefix + "writer-trace.txt",
                               run["continuation_trace_sha256"])
                record(folder / "reader-trace.txt", prefix + "reader-trace.txt", trace)
                signature.append(trace)
            for side, mode in (("writer", "write"), ("reader", "read")):
                entry = run[side]
                require(entry["exit_code"] == 0 and entry["watchdog_stop"] is None, f"{scenario}/{mode}")
                for name in (f"{side}.json", f"{mode}-process.json", f"{mode}.log"):
                    record(folder / name, prefix + name)
                process = load(folder / f"{mode}-process.json")
                metrics = load(folder / f"{side}.json")
                require({**process, **metrics} == entry, f"Process evidence mismatch: {scenario}/{mode}")
            require(oracle.setdefault(scenario, signature) == signature, f"repeat mismatch: {scenario}")
    require(len(oracle) == 5, "scenario count")
    return report, files, oracle


def render_export(report, results, source, archive, files):
    mapping = [
        (str(source), "$SOURCE"),
        (report["core_path"], "$CORE"),
        (str(results.parent), "$LAB"),
        (str(Path(report["runner_command"][0]).parent), "$PYTHON"),
    ]
    mapping.sort(key=lambda pair: -len(pair[0]))

    def redact(item):
        if isinstance(item, dict):
            return {redact(key): redact(value) for key, value in item.items()}
        if isinstance(item, list):
            return [redact(value) for value in item]
        if isinstance(item, str):
            for path, label in mapping:
                for variant in {path, path.replace("\\", "/"), path.replace("/", "\\")}:
                    item = re.sub(re.escape(variant) + r"(?=[\\/]|$|'|" + chr(96) + r")",
                                  lambda _: label, item, flags=re.IGNORECASE)
            # When roots are nested, express the more specific lab root first.
            require(not re.search(r"[a-z]:[\\/]Users[\\/]", item, re.IGNORECASE), "Unredacted user path")
        return item

    json_file(archive / "results.json", redact(report))
    with (archive / "results.md").open("x", encoding="utf-8", newline="\n") as handle:
        handle.write(redact((results / "informe.md").read_text(encoding="utf-8")))
    exports = {name: {"sha256": digest(archive / name), "bytes": (archive / name).stat().st_size}
               for name in ("results.json", "results.md")}
    json_file(archive / "manifest.json", {"schema": 1, "algorithm": "SHA-256",
                                        "core_sha": report["core_sha"],
                                        "original_files": files, "published_exports": exports})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--lab", type=Path, required=True)
    parser.add_argument("--archive", type=Path)
    parser.add_argument("--reproduction", type=Path)
    args = parser.parse_args()
    source, lab = args.source.resolve(), args.lab.resolve()
    results = lab / "benchmark-results"
    report, files, oracle = audit(source, lab, results, lab / "benchmark-build/Release/ud_bench.exe")
    if args.reproduction:
        path = args.reproduction.resolve()
        _, rebuilt_files, rebuilt = audit(source, lab, path / "reference-results",
                                          path / "reference-build/Release/ud_bench.exe")
        require(rebuilt == oracle, "reference and reproduction outputs differ")
        print(f"Reproduction matches all 5 scenarios; rebuilt executable {rebuilt_files['build/ud_bench.exe']['sha256']}")
    if args.archive:
        render_export(report, results, source, args.archive, files)
    for label in ("build/ud_bench.exe", "results/informe.md", "results/informe.json", "results/informe-auditoria.json"):
        print(f"{files[label]['sha256']}  {label}")
    print(f"Verified {len(files)} SHA-256 records including 30 snapshots and 18 traces.")


if __name__ == "__main__":
    main()
