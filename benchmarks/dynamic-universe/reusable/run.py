"""Run sequential, isolated UD-03.01 writer/reader pairs on Windows x64."""
import argparse
import ctypes as ct
from ctypes import wintypes as wt
from datetime import datetime
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import time
from build import core_identity, executable_identity, source_identity


SCENARIOS = ("resident-1000", "resident-10000", "resident-100000",
             "latent-1000000", "timeline-4096")
DOCS = {
    "UD-01": "https://github.com/robdor80/CoreRPG/blob/51b6521310dc0713650ca12ab60d8dbac7cc1809/docs/phases/ud-01-dynamic-universe-audit.md",
    "UD-02": "https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md",
    "UD-03.01": "https://github.com/robdor80/CoreRPG/blob/904be38b2fa3538bc4521239f578f6d6feabc105/docs/phases/ud-03-01-baseline-compatibility.md",
    "PR-15": "https://github.com/robdor80/CoreRPG/pull/15",
}
GIB = 1024 ** 3
PRIVATE_LIMIT = 4 * GIB
AVAILABLE_MINIMUM = 4 * GIB
DISK_MINIMUM = 2 * GIB
PROCESS_TIMEOUT = 180
PERF_PERIOD = 1.0
FORMAT_LARGE = 0x400


def now():
    return datetime.now().astimezone().isoformat(timespec="milliseconds")


def check(condition, message):
    if not condition:
        raise RuntimeError(message)


def sha256(path):
    with path.open("rb") as stream:
        checksum = hashlib.sha256()
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            checksum.update(block)
    return checksum.hexdigest()


def save_json(path, value):
    with path.open("x", encoding="utf-8") as stream:
        json.dump(value, stream, ensure_ascii=False, indent=2)
        stream.write("\n")


def api(lib, name, result, *args):
    call = getattr(lib, name)
    call.restype = result
    call.argtypes = args
    return call


class ProcessMemory(ct.Structure):
    _fields_ = [("cb", wt.DWORD), ("faults", wt.DWORD)] + [
        (field, ct.c_size_t) for field in
        ("peak_ws", "ws", "peak_paged", "paged", "peak_nonpaged", "nonpaged",
         "commit", "peak_commit", "private")
    ]


class SystemMemory(ct.Structure):
    _fields_ = [("length", wt.DWORD), ("load", wt.DWORD)] + [
        (field, ct.c_ulonglong) for field in
        ("total", "available", "total_page", "available_page", "total_virtual",
         "available_virtual", "available_extended")
    ]


class PdhValue(ct.Structure):
    _fields_ = [("status", wt.DWORD), ("value", ct.c_longlong)]


class Host:
    def __init__(self):
        kernel = ct.WinDLL("kernel32", use_last_error=True)
        psapi = ct.WinDLL("psapi", use_last_error=True)
        self.open_process = api(kernel, "OpenProcess", wt.HANDLE, wt.DWORD, wt.BOOL, wt.DWORD)
        self.close_process = api(kernel, "CloseHandle", wt.BOOL, wt.HANDLE)
        self.memory = api(psapi, "GetProcessMemoryInfo", wt.BOOL, wt.HANDLE,
                          ct.POINTER(ProcessMemory), wt.DWORD)
        self.global_memory = api(kernel, "GlobalMemoryStatusEx", wt.BOOL, ct.POINTER(SystemMemory))
        pdh = ct.WinDLL("pdh")
        open_query = api(pdh, "PdhOpenQueryW", wt.LONG, wt.LPCWSTR, ct.c_size_t, ct.POINTER(wt.HANDLE))
        add_counter = api(pdh, "PdhAddEnglishCounterW", wt.LONG, wt.HANDLE, wt.LPCWSTR,
                          ct.c_size_t, ct.POINTER(wt.HANDLE))
        self.collect = api(pdh, "PdhCollectQueryData", wt.LONG, wt.HANDLE)
        self.value = api(pdh, "PdhGetFormattedCounterValue", wt.LONG, wt.HANDLE,
                         wt.DWORD, ct.POINTER(wt.DWORD), ct.POINTER(PdhValue))
        self.close_query = api(pdh, "PdhCloseQuery", wt.LONG, wt.HANDLE)
        self.query = wt.HANDLE()
        self.counters = {}
        self.counter_status = {}
        result = open_query(None, 0, ct.byref(self.query))
        self.counter_status["query"] = result
        if result != 0:
            return
        for name, counter in (
            ("frequency_mhz", "Processor Frequency"),
            ("percent_processor_performance", "% Processor Performance"),
            ("percent_performance_limit", "% Performance Limit"),
            ("performance_limit_flags", "Performance Limit Flags"),
        ):
            handle = wt.HANDLE()
            path = "\\Processor Information(_Total)\\" + counter
            result = add_counter(self.query, path, 0, ct.byref(handle))
            self.counter_status[name] = result
            if result == 0:
                self.counters[name] = handle
        self.collect(self.query)

    def available(self):
        data = SystemMemory()
        data.length = ct.sizeof(data)
        check(self.global_memory(ct.byref(data)), "GlobalMemoryStatusEx")
        return data.available

    def performance(self):
        result = {}
        if self.counters and self.collect(self.query) == 0:
            for name, handle in self.counters.items():
                item = PdhValue()
                status = self.value(handle, FORMAT_LARGE, None, ct.byref(item))
                if status == 0 and item.status in (0, 1):
                    result[name] = item.value
        return result

    def close(self):
        if self.query:
            self.close_query(self.query)


def metadata():
    script = r"""
$ErrorActionPreference = 'Stop'
$cpu = Get-CimInstance Win32_Processor | Select-Object Name,NumberOfCores,NumberOfLogicalProcessors
$os = Get-CimInstance Win32_OperatingSystem | Select-Object Caption,Version,BuildNumber
$system = Get-CimInstance Win32_ComputerSystem | Select-Object Manufacturer,Model,TotalPhysicalMemory
$ram = @(Get-CimInstance Win32_PhysicalMemory | Select-Object Capacity,ConfiguredClockSpeed,SMBIOSMemoryType)
$disk = @(Get-PhysicalDisk | Select-Object BusType,MediaType)
try {
  $zones = @(Get-CimInstance -Namespace root/wmi -ClassName MSAcpi_ThermalZoneTemperature |
     Select-Object InstanceName,CurrentTemperature)
  $thermal = @{status='ACPI zones only, CPU package identity unverified'; zones=$zones}
} catch {
  $thermal = @{status='unavailable'; reason=$_.Exception.Message}
}
@{cpu=$cpu; os=$os; system=$system; ram=$ram; disks=$disk; thermal=$thermal;
  power_plan=(powercfg /getactivescheme | Out-String).Trim()} | ConvertTo-Json -Depth 6 -Compress
"""
    result = subprocess.check_output(["pwsh", "-NoProfile", "-Command", script], encoding="utf-8")
    return json.loads(result)


def run_process(exe, mode, scenario, out, host, telemetry):
    cmd = [str(exe), mode, scenario, str(out)]
    check(host.available() >= AVAILABLE_MINIMUM, "available RAM before process")
    check(shutil.disk_usage(out).free >= DISK_MINIMUM, "available disk before process")
    start = time.monotonic()
    started = now()
    reason = None
    host_max = {"private_bytes": 0, "working_set_bytes": 0}
    with (out / f"{mode}.log").open("xb") as log:
        with subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT) as proc:
            handle = host.open_process(0x0410, False, proc.pid)
            try:
                next_counter = start
                while proc.poll() is None:
                    elapsed = time.monotonic() - start
                    available = host.available()
                    mem = ProcessMemory()
                    mem.cb = ct.sizeof(mem)
                    if handle and host.memory(handle, ct.byref(mem), mem.cb):
                        host_max["private_bytes"] = max(host_max["private_bytes"], mem.private)
                        host_max["working_set_bytes"] = max(host_max["working_set_bytes"], mem.ws)
                        if mem.private >= PRIVATE_LIMIT:
                            reason = "process private commitment reached 4 GiB"
                    if available < AVAILABLE_MINIMUM:
                        reason = "system available physical memory fell below 4 GiB"
                    if elapsed >= PROCESS_TIMEOUT:
                        reason = "process exceeded 180 s"
                    if reason:
                        proc.kill()
                        break
                    if start + elapsed >= next_counter:
                        if shutil.disk_usage(out).free < DISK_MINIMUM:
                            reason = "available disk fell below 2 GiB"
                            proc.kill()
                            break
                        telemetry.append({"time": now(), "pid": proc.pid, "scenario": scenario, "mode": mode,
                                          "available_physical_bytes": available, **host.performance()})
                        next_counter = time.monotonic() + PERF_PERIOD
                    try:
                        proc.wait(timeout=0.20)
                    except subprocess.TimeoutExpired:
                        pass
            except BaseException:
                if proc.poll() is None:
                    proc.kill()
                proc.wait()
                raise
            finally:
                if handle:
                    host.close_process(handle)
            code = proc.wait()
    process = {"command": cmd, "pid": proc.pid, "started": started, "ended": now(),
               "wall_ms_including_startup_oracles_and_final": (time.monotonic() - start) * 1000,
               "exit_code": code, "watchdog_stop": reason, "watchdog_observed_max": host_max,
               "log": str(out / f"{mode}.log")}
    save_json(out / f"{mode}-process.json", process)
    check(reason is None and code == 0, f"{scenario} {mode}: {reason or code}; {process['log']}")
    path = out / ("writer.json" if mode == "write" else "reader.json")
    result = json.loads(path.read_text(encoding="utf-8"))
    check(result["pid"] == proc.pid, "process output PID")
    return {**process, **result}


def run_pair(exe, scenario, out, host, telemetry):
    out.mkdir()
    writer = run_process(exe, "write", scenario, out, host, telemetry)
    saved_sha = sha256(out / "checkpoint.bin")
    reader = run_process(exe, "read", scenario, out, host, telemetry)
    check(writer["pid"] != reader["pid"], "writer and reader PIDs must differ")
    check(saved_sha == sha256(out / "checkpoint.bin"), "original checkpoint changed")
    check(reader["snapshot_bytes"] == writer["snapshot_bytes"] == (out / "checkpoint.bin").stat().st_size,
          "snapshot byte count")
    final_sha = sha256(out / "writer-final.bin")
    check(final_sha == sha256(out / "reader-final.bin"), "continuation mismatch")
    trace_sha = None
    benchmark_trace_sha = None
    if scenario.startswith("resident-"):
        benchmark_trace_sha = sha256(out / "benchmark-trace.txt")
        trace_sha = sha256(out / "writer-trace.txt")
        check(trace_sha == sha256(out / "reader-trace.txt"), "action trace mismatch")
        check(writer["simulation_accepted"] == 2560 and reader["simulation_accepted"] == 320,
              "action count")
    if scenario == "timeline-4096":
        check(writer["timeline_accepted"] == 4096 and reader["timeline_accepted"] == 1856,
              "timeline count")
    return {"directory": str(out), "writer": writer, "reader": reader,
            "checkpoint_sha256": saved_sha, "final_sha256": final_sha,
            "continuation_trace_sha256": trace_sha, "benchmark_trace_sha256": benchmark_trace_sha,
            "canonical_roundtrip": True, "checkpoint_unmodified": True,
            "negative_load_atomicity": True, "continuation_matches": True}


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--build", type=Path, required=True)
    cli.add_argument("--out", type=Path, required=True)
    cli.add_argument("--scenario", choices=SCENARIOS, action="append")
    cli.add_argument("--repetitions", type=int, default=2, choices=range(2, 11))
    args = cli.parse_args()
    build = args.build.resolve(strict=True)
    out = args.out.resolve()
    provenance_path = build / "build-provenance.json"
    provenance = json.loads(provenance_path.read_text(encoding="utf-8"))
    check(provenance["schema"] == 1, "build provenance schema")
    check(provenance["executable"] == "Release/ud_bench.exe", "expected Release executable")
    exe = build / provenance["executable"]
    core = Path(provenance["core_path"]).resolve(strict=True)
    source = Path(__file__).resolve().parent
    core_sha, core_tree = core_identity(core)
    sources, source_sha = source_identity(source)
    check((core_sha, core_tree) == (provenance["core_sha"], provenance["core_tree"]), "Core provenance")
    check((sources, source_sha) == (provenance["sources"], provenance["source_sha256"]), "source provenance")
    check(sha256(exe) == provenance["exe_sha256"], "executable SHA-256")
    embedded = executable_identity(exe)
    check(embedded == provenance["embedded_identity"] and embedded["core_sha"] == core_sha
          and embedded["source_sha256"] == source_sha and embedded["job_commit_limit_bytes"] == PRIVATE_LIMIT,
          "embedded executable identity")
    scenarios = tuple(dict.fromkeys(args.scenario or SCENARIOS))
    out.mkdir()
    report = {
        "schema": 2, "core_sha": core_sha, "provenance": provenance,
        "build_provenance_sha256": sha256(provenance_path), "documents": DOCS, "started": now(),
        "runner_command": [sys.executable, str(Path(__file__).resolve()), *sys.argv[1:]],
        "python": sys.version.split()[0], "hardware": metadata(),
        "limits": {"process_job_commit_bytes": PRIVATE_LIMIT, "available_physical_bytes_min": AVAILABLE_MINIMUM,
                   "disk_bytes_min": DISK_MINIMUM, "seconds_per_process": PROCESS_TIMEOUT,
                   "timeline_fixture_records": 4096, "timeline_api_records": embedded["timeline_api_limit"],
                   "snapshot_reader_guard_bytes": 64 * 1024 * 1024},
        "runs": {}, "telemetry": [],
    }
    host = Host()
    report["pdh_counter_status"] = host.counter_status
    try:
        for repetition in range(1, args.repetitions + 1):
            iteration = out / f"rep-{repetition}"
            iteration.mkdir()
            for scenario in scenarios:
                print(f"{now()} rep {repetition} {scenario}", flush=True)
                pairs = report["runs"].setdefault(scenario, [])
                pair = run_pair(exe, scenario, iteration / scenario, host, report["telemetry"])
                pairs.append(pair)
                for side in ("writer", "reader"):
                    check(pair[side]["core_sha"] == core_sha and pair[side]["source_sha256"] == source_sha,
                          f"{scenario} {side} provenance")
                if repetition > 1:
                    for key in ("checkpoint_sha256", "final_sha256", "continuation_trace_sha256", "benchmark_trace_sha256"):
                        check(pairs[0][key] == pair[key], f"{scenario} across repetitions: {key}")
                    for side in ("writer", "reader"):
                        check(pairs[0][side]["query_checksum"] == pair[side]["query_checksum"],
                              f"{scenario} across repetitions: {side} queries")
        check(core_identity(core) == (core_sha, core_tree), "Core checkout changed")
        check(source_identity(source) == (sources, source_sha), "benchmark sources changed")
        check(sha256(exe) == provenance["exe_sha256"], "executable changed")
        report["status"] = "pass"
    except BaseException as error:
        report["status"] = "failed"
        report["error"] = str(error)
        raise
    finally:
        host.close()
        report["ended"] = now()
        save_json(out / "informe.json", report)


if __name__ == "__main__":
    main()
