"""Run the shared UD-03.05 reference bank and collect its evidence."""
import argparse
import csv
import ctypes
from datetime import datetime, timezone
from hashlib import sha256
import json
import os
from pathlib import Path
import platform
import re
import subprocess
import sys
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
CORE = HERE.parents[1]
I4 = CORE / "docs/evidence/ud-03-05-i4/series"
WINDOWS = sys.platform == "win32"
ZIP_NAME = "CoreRPG-UD-03.05-G5-MSI.zip"
PROCESS_FIELDS = {
    "ns", "cpu_ns", "allocations", "requested", "retained", "rss_kib",
    "peak_kib", "initial_kib", "private_kib", "initial_private_kib",
}


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def sha(path):
    digest = sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def write_json(path, data):
    path.write_text(json.dumps(data, indent=2, ensure_ascii=True) + "\n", encoding="ascii", newline="\n")


def git(*args):
    return subprocess.check_output(["git", "-C", str(CORE), *args], text=True).strip()


def checkout(expected):
    head = git("rev-parse", "HEAD")
    require(head == expected and not git("status", "--porcelain"), "checkout must be clean at --sha")
    return {"commit": head, "tree": git("rev-parse", "HEAD^{tree}"),
            "engine_trees": {p: git("rev-parse", f"HEAD:{p}") for p in ("src", "include")}}


def environment(out):
    data = {"platform": platform.platform(), "machine": platform.machine(),
            "logical_cpus": os.cpu_count(), "seed": 3505,
            "utc": datetime.now(timezone.utc).isoformat(),
            "wall_clock": "std::chrono::steady_clock",
            "process_cpu": "GetProcessTimes" if WINDOWS else "std::clock",
            "memory": "working set and private commit" if WINDOWS else "Linux RSS",
            "allocator_retained": "N/D (-1 in CSV)" if WINDOWS else "glibc mallinfo2",
            "disk_load": "cached read after flush"}
    if WINDOWS:
        require(ctypes.windll.kernel32.GetDriveTypeW(ctypes.c_wchar_p(out.anchor)) == 3,
                "place --out on a local fixed drive")
        with (out / "windows-host.log").open("wb") as target:
            for command in (
                ["powercfg", "/GETACTIVESCHEME"],
                ["powershell", "-NoProfile", "-Command",
                 "Get-CimInstance Win32_OperatingSystem | Select Caption,Version,BuildNumber,"
                 "TotalVisibleMemorySize,FreePhysicalMemory | Format-List; "
                 "Get-CimInstance Win32_Processor | Select Name,NumberOfLogicalProcessors | Format-List; "
                 "Get-PhysicalDisk | Select FriendlyName,MediaType,BusType,Size | Format-Table; "
                 "Get-Process | Sort-Object CPU -Descending | Select -First 12 ProcessName,CPU,WorkingSet64 "
                 "| Format-Table"],
            ):
                completed = subprocess.run(command, stdout=target, stderr=subprocess.STDOUT)
                target.write(f"\nExit {completed.returncode}\n".encode("ascii"))
        status = (ctypes.c_ubyte * 12)()
        if ctypes.windll.kernel32.GetSystemPowerStatus(ctypes.byref(status)):
            data["ac_line_status"] = {0: "battery", 1: "mains"}.get(status[0], "N/D")
        data["affinity"] = "default; no pinning by runner"
        data["temperature"] = "N/D; add condition to --notes if available"
    else:
        data["affinity"] = sorted(os.sched_getaffinity(0))
        data["cpu_model"] = next(line.split(":", 1)[1].strip()
                                 for line in Path("/proc/cpuinfo").read_text().splitlines()
                                 if line.startswith("model name"))
        data["os_release"] = Path("/etc/os-release").read_text()
        data["loadavg"] = Path("/proc/loadavg").read_text().strip()
        data["temp_volume"] = subprocess.check_output(
            ["df", "-T", tempfile.gettempdir()], text=True).strip()
        for name in ("cpu.max", "memory.max"):
            data[name] = Path("/sys/fs/cgroup", name).read_text().strip()
    return data


def build_windows(run, tmp, out, generator):
    build = tmp / "build"
    run(["cmake", "-S", CORE, "-B", build, "-G", generator, "-A", "x64",
         "-DBUILD_TESTING=OFF", "-DCORERPG_BUILD_CONTENT_JSON=OFF",
         "-DCORERPG_BUILD_PSYCHOLOGY_BENCHMARK=ON"], out / "configure.log")
    for metadata in [build / "CMakeCache.txt", *build.glob("CMakeFiles/*/CMakeCXXCompiler.cmake")]:
        (out / metadata.name).write_bytes(metadata.read_bytes())
    run(["cmake", "--build", build, "--config", "Release", "--parallel", "2",
         "--target", "corerpg_psychology_benchmark"], out / "build.log")
    binary = build / "tests/Release/corerpg_psychology_benchmark.exe"
    require(binary.is_file(), f"missing Release executable {binary}")
    return binary


def series(path):
    with path.open(encoding="ascii", newline="") as source:
        return list(csv.DictReader(source))


def compare(raw, original):
    observed, expected = series(raw), series(original)
    fields = set(expected[0]) - PROCESS_FIELDS
    require(set(observed[0]) - PROCESS_FIELDS == fields, f"CSV schema differs in {raw.name}")
    for i, (a, b) in enumerate(zip(observed, expected, strict=True), 2):
        require(all(a[key] == b[key] for key in fields), f"{raw.name} differs at row {i}")
    return {"historical_csv": original.relative_to(CORE).as_posix(), "rows": len(observed)}


def analyze(out, scales):
    metrics = {}
    derived = series(out / "summary.csv")
    capacity = {int(row["n"]): row for row in series(out / "capacity.csv")}
    for n in scales:
        rows = series(out / f"{n}.csv")
        phases = {row["phase"]: row for row in derived if int(row["n"]) == n}
        sizes = capacity[n]
        max_wall = max((row for row in rows if row["phase"] == "social_advance10"),
                       key=lambda row: int(row["ns"]))
        archive = next(int(row["archive"]) for row in rows if row["phase"] == "save")
        peak = max(int(row["peak_kib"]) - int(row["initial_kib"]) for row in rows)
        checks = {"advance_p95": float(phases["social_advance10"]["p95_us"]) <= 10_000,
                  "advance_p99": float(phases["social_advance10"]["p99_us"]) <= 25_000,
                  "memory_peak": peak <= 256 * 1024,
                  "save_p95": float(phases["persist"]["p95_us"]) <= 3_000_000,
                  "load_p95": float(phases["reload"]["p95_us"]) <= 3_000_000,
                  "archive": archive <= 64 * 1024**2}
        digests = re.findall(r"^(persisted|pressure) sha256 ([0-9a-f]{64}) bytes (\d+)$",
                             (out / f"{n}.log").read_text(encoding="ascii"), re.M)
        require(len(digests) == 2, f"missing state fingerprints for {n}")
        metrics[str(n)] = {
            "logical_parity": [compare(out / f"{n}.csv", original) for original in (
                I4 / f"{n}.csv",
                I4 / ("repeat" if n == 1000 else "recheck") / f"{n}.csv",
            )],
            "archive_bytes": archive, "increment_peak_kib": peak,
            "private_commit_increase_sampled_kib": (
                max(int(row["private_kib"]) - int(row["initial_private_kib"]) for row in rows)
                if WINDOWS else None),
            "deep_wall_max": {k: int(max_wall[k]) for k in ("sample", "ns", "cpu_ns")},
            "phases": {k: phases[k] for k in ("idle", "advance1", "advance10", "social_reserve",
                       "social_advance10", "cross64", "capacity", "persist", "reload", "prefix")},
            "quotas": sizes,
            "counts": {"crossings": sum(int(row["units"]) for row in rows if row["phase"] == "cross64"),
                       "deep_pairs_valid": int(sizes["lots"]) * 32,
                       "deep_body_effects_valid": int(sizes["lots"]) * 32 * 3},
            "archive_digests": {label: {"sha256": digest, "bytes": int(size)}
                                for label, digest, size in digests},
            "budget_observations": checks,
        }
    return metrics


def manifest(out):
    paths = sorted(p for p in out.rglob("*") if p.is_file())
    sums = out / "SHA256SUMS"
    sums.write_text("".join(f"{sha(p)}  {p.relative_to(out).as_posix()}\n" for p in paths),
                    encoding="ascii", newline="\n")
    return [*paths, sums]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True, help="new directory outside the checkout")
    parser.add_argument("--sha", required=True, help="full frozen Git SHA of the clean checkout")
    parser.add_argument("--binary", type=Path, help="already linked Release bank (Linux Cloud only)")
    parser.add_argument("--generator", default="Visual Studio 18 2026",
                        help="native Visual Studio CMake generator for Windows")
    parser.add_argument("--smoke", action="store_true", help="1k only, no physical evidence ZIP")
    parser.add_argument("--notes", default="", help="operator confirmation of disk, power, and load")
    args = parser.parse_args()
    require(WINDOWS != bool(args.binary), "use native MSVC on Windows or --binary on Linux")
    out = args.out.resolve()
    require(not out.is_relative_to(CORE), "--out must be outside the checkout")
    result = {"status": "incomplete", "profile": "smoke" if args.smoke else (
        "Windows native operator run" if WINDOWS else "Linux Cloud reference"), "notes": args.notes}
    out.mkdir(parents=True, exist_ok=False)

    def run(command, stdout, stderr=None, env=None):
        command = list(map(str, command))
        with (out / "commands.jsonl").open("a", encoding="ascii") as log:
            log.write(json.dumps(command) + "\n")
        with stdout.open("wb") as target:
            if stderr is None:
                subprocess.run(command, cwd=CORE, stdout=target, stderr=subprocess.STDOUT, env=env, check=True)
            else:
                with stderr.open("wb") as errors:
                    subprocess.run(command, cwd=CORE, stdout=target, stderr=errors, env=env, check=True)

    try:
        frozen = checkout(args.sha)
        result["revision"] = frozen
        result["environment"] = environment(out)
        result["source_sha256"] = {
            path: sha(CORE / path) for path in git("ls-files", "benchmarks/psychology",
                                                   "benchmarks/dynamic-universe/g5-windows/windows_metrics.hpp",
                                                   "CMakeLists.txt").splitlines()
        }
        with tempfile.TemporaryDirectory(prefix="work-", dir=out) as work:
            tmp = Path(work)
            bank = build_windows(run, tmp, out, args.generator) if WINDOWS else args.binary.resolve(strict=True)
            result["binary_sha256"] = sha(bank)
            env = dict(os.environ, CORERPG_G5_PERSISTENCE=str(tmp / "campaign.bin"))
            run([sys.executable, "--version"], out / "python.log", env=env)
            if WINDOWS:
                run(["cmake", "--version"], out / "cmake.log", env=env)
                require(args.smoke or result["environment"].get("ac_line_status") != "battery",
                        "connect the computer to mains for the physical run")
            else:
                run(["g++", "--version"], out / "compiler.log", env=env)
                run(["findmnt", "-T", tempfile.gettempdir()], out / "filesystem.log", env=env)
            scales = (1000,) if args.smoke else (1000, 10000)
            raw = []
            if not args.smoke:
                control = out / "control"
                control.mkdir()
                run([bank, 10000, "social"], control / "10000.csv", control / "10000.log", env)
                run([sys.executable, HERE / "summarize.py", control / "10000.csv"],
                    control / "summary.csv")
            for n in scales:
                path = out / f"{n}.csv"
                raw.append(path)
                if not WINDOWS:
                    (out / f"{n}-cgroup-before.txt").write_text(Path("/sys/fs/cgroup/cpu.stat").read_text())
                run([bank, n, "body"], path, out / f"{n}.log", env)
                if not WINDOWS:
                    (out / f"{n}-cgroup-after.txt").write_text(Path("/sys/fs/cgroup/cpu.stat").read_text())
            run([sys.executable, HERE / "summarize.py", *raw], out / "summary.csv")
            run([sys.executable, HERE / "check_body.py", out,
                 "--smoke" if args.smoke else "--reference"], out / "capacity.csv", out / "invariants.log")
            result["series"] = analyze(out, scales)
            require(checkout(args.sha) == frozen, "checkout changed while running")
            require(sha(bank) == result["binary_sha256"], "binary changed while running")
            (out / "invariants.log").write_text(
                "Shared workload, persistence equality, quota accounting, G4 CSV parity and hashes verified.\n",
                encoding="ascii", newline="\n")
            result["status"] = "complete"
    finally:
        failure = sys.exc_info()[1]
        if failure is not None:
            result["error"] = str(failure)
        write_json(out / "summary.json", result)
        paths = manifest(out)
        if WINDOWS and not args.smoke:
            archive = out / ZIP_NAME
            with zipfile.ZipFile(archive, "x", compression=zipfile.ZIP_DEFLATED) as zipped:
                for path in paths:
                    zipped.write(path, path.relative_to(out).as_posix())
            with zipfile.ZipFile(archive) as zipped:
                require(zipped.testzip() is None, "ZIP verification failed")
                require(set(zipped.namelist()) == {p.relative_to(out).as_posix() for p in paths},
                        "ZIP coverage mismatch")
            digest = sha(archive)
            (out / f"{ZIP_NAME}.sha256").write_text(f"{digest}  {ZIP_NAME}\n", encoding="ascii")
            print(f"{archive} | {archive.stat().st_size} B | SHA-256 {digest}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
