"""G5: Windows x64 measurement adapter, no Core engine source modifications."""
import argparse
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import shutil
import subprocess
import tempfile
import zipfile

PIN = "e3071769432f3baeafb5ea5006f1fb98d3620e15"
HERE = Path(__file__).resolve().parent
CORE = HERE.parents[2]
BANK = CORE / "benchmarks/dynamic-universe"
OLD = BANK / "composite-i1-validation"

def require(ok, message):
    if not ok:
        raise RuntimeError(message)

def git(*args):
    return subprocess.check_output(["git", "-C", str(CORE), *args], text=True).strip()

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def replace(s, old, new):
    require(s.count(old) == 1, "source adapter mismatch: " + old[:100])
    return s.replace(old, new)

def block(s, start, end, value):
    require(s.count(start) == 1, "source adapter mismatch: " + start)
    i = s.index(start)
    j = s.index(end, i)
    return s[:i] + value + "\n" + s[j:]

def write(path, s):
    path.write_text(s, encoding="utf-8", newline="\n")

def generate(src):
    shutil.copyfile(HERE / "windows_metrics.hpp", src / "windows_metrics.hpp")
    a = (OLD / "allocation_metrics.hpp").read_text(encoding="utf-8")
    a = replace(a, "else if (posix_memalign(&memory, alignment, size ? size : 1) != 0) memory = nullptr;",
                "else memory = _aligned_malloc(size ? size : 1, alignment);")
    for decl in ("void operator delete(void* pointer, std::align_val_t)",
                 "void operator delete[](void* pointer, std::align_val_t)",
                 "void operator delete(void* pointer, std::size_t, std::align_val_t)",
                 "void operator delete[](void* pointer, std::size_t, std::align_val_t)"):
        a = replace(a, decl + " noexcept { std::free(pointer); }",
                    decl + " noexcept { _aligned_free(pointer); }")
    write(src / "allocation_metrics.hpp", '#include "windows_metrics.hpp"\n' + a)
    s = (OLD / "agenda_lifecycle.cpp").read_text(encoding="utf-8")
    s = block(s, "Memory memory() {", "\nstruct Sample",
              "Memory memory() { const auto m = g5::memory(); return {m.rss, m.peak}; }\n"
              "std::uint64_t thread_cpu_ns() { return g5::thread_ns(); }")
    write(src / "agenda_lifecycle.cpp", '#include "windows_metrics.hpp"\n' + s)
    s = (OLD / "agenda_temporal.cpp").read_text(encoding="utf-8")
    s = block(s, "std::uint64_t cpu_ns() {", "\nstruct Sample",
              "std::uint64_t cpu_ns() { return g5::thread_ns(); }")
    s = block(s, "std::uint64_t rss() {", "\nstruct Digest",
              "std::uint64_t rss() { return g5::memory().rss; }")
    s = replace(s, "context.enabled << ',' << context.subscriptions << ',' << context.archive << '\\n';",
                "context.enabled << ',' << context.subscriptions << ',' << context.archive << ',' << g5::memory().peak << '\\n';")
    s = replace(s, '"invalidated,pending,pauses,ticks,population,enabled,subscriptions,archive_bytes\\n";',
                '"invalidated,pending,pauses,ticks,population,enabled,subscriptions,archive_bytes,hwm_kib\\n";')
    write(src / "agenda_temporal.cpp", '#include "windows_metrics.hpp"\n' + s)
    s = (BANK / "agenda_i4.cpp").read_text(encoding="utf-8")
    s = block(s, "Memory memory() {", "\nstruct Bank",
              "Memory memory() { const auto m = g5::memory(); return {static_cast<std::size_t>(m.rss), static_cast<std::size_t>(m.peak)}; }")
    s = replace(s, "const auto cpu_start = std::clock();", "const auto cpu_start = g5::thread_ns();")
    s = replace(s, "const auto cpu_ns = (std::clock() - cpu_start) * (1e9 / CLOCKS_PER_SEC);",
                "const auto cpu_ns = g5::thread_ns() - cpu_start;")
    needle = """                require(restored_time.terminal_count() == time.terminal_count());
                return bytes.bytes.size();
            });"""
    s = replace(s, needle, needle + """
            CampaignArchiveBytes durable;
            measure("save-durable", sample, time.terminal_count(), [&] {
                durable = save(world, rng, time);
                require(durable.status == CampaignArchiveStatus::success);
                g5::durable_write(durable.bytes);
                return durable.bytes.size();
            });
            WorldState disk_world;
            RandomStreams disk_rng{0};
            Timeline disk_time;
            std::vector<std::uint8_t> read;
            measure("load-durable", sample, time.terminal_count(), [&] {
                read = g5::durable_read();
                const auto status = profile
                    ? CampaignPersistence::load_typed(read, disk_world, disk_rng, disk_time, *profile)
                    : CampaignPersistence::load(read, disk_world, disk_rng, disk_time);
                require(status == CampaignArchiveStatus::success);
                return read.size();
            });
            require(read == durable.bytes && durable.bytes == bytes.bytes);
            const auto checked = save(disk_world, disk_rng, disk_time);
            require(checked.status == CampaignArchiveStatus::success && checked.bytes == durable.bytes);
""")
    # Keep proof allocations outside timings and avoid simultaneous retained restored worlds.
    s = replace(s, "            WorldState restored;\n", "            {\n            WorldState restored;\n")
    s = replace(s, "            CampaignArchiveBytes durable;\n", "            }\n            CampaignArchiveBytes durable;\n")
    write(src / "agenda_i4.cpp", '#include "windows_metrics.hpp"\n' + s)
    write(src / "CMakeLists.txt", """cmake_minimum_required(VERSION 3.25)
project(G5Windows LANGUAGES CXX)
if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "G5 needs native MSVC x64")
endif()
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(CORERPG_BUILD_CONTENT_JSON OFF CACHE BOOL "" FORCE)
add_subdirectory("${CORE}" core)
foreach(target agenda_lifecycle agenda_temporal agenda_i4)
  add_executable(${target} ${target}.cpp)
  target_compile_features(${target} PRIVATE cxx_std_20)
  target_include_directories(${target} PRIVATE "${CORE}/tests"
    "${CORE}/benchmarks/dynamic-universe/composite-i1-validation"
    "${CORE}/benchmarks/dynamic-universe/composite-i1-review")
  target_link_libraries(${target} PRIVATE CoreRPG::CoreRPG Psapi)
endforeach()
target_compile_definitions(agenda_lifecycle PRIVATE PROFILE_COMPOSITE AGENDA_LIFECYCLE)
target_compile_definitions(agenda_temporal PRIVATE PROFILE_COMPOSITE)
""")

def quantiles(values):
    values = sorted(values)
    return {f"p{q}": values[math.ceil(q * len(values) / 100) - 1] for q in (50, 95, 99)}

def summarize(rows, bank):
    groups = {}
    for row in rows:
        groups.setdefault(row["phase"], []).append(row)
    baseline = int(groups["baseline"][0]["rss_kib"]) if "baseline" in groups else None
    wall = "wall_ns" if bank == "agenda_i4" else "ns"
    result = {}
    for phase, series in groups.items():
        numbers = [int(x[wall]) for x in series]
        complete = [int(x[wall]) for x in series if int(x["units"]) == 64]
        rates = [int(x["units"])*1e9/int(x[wall]) for x in series if int(x[wall]) > 0]
        record = {"samples": len(series), "wall_ns": quantiles(numbers)}
        if complete:
            record["complete_64"] = {"samples": len(complete), **quantiles(complete)}
        if rates:
            record["throughput_per_second"] = quantiles(rates)
        for k in ("thread_cpu_ns", "cpu_ns", "allocations", "requested_bytes", "allocated_bytes",
                  "rss_kib", "rss_peak_delta_kib", "hwm_kib", "archive_bytes", "pending", "terminal",
                  "evaluated", "ticks"):
            if k in series[0]:
                record[k+"_max"] = max(int(x[k]) for x in series)
        if baseline is not None and "hwm_kib" in series[0]:
            record["peak_over_ready_baseline_kib"] = max(0, record["hwm_kib_max"]-baseline)
        result[phase] = record
    return result

def cases(smoke):
    if smoke:
        return [("agenda_lifecycle", 1000, "indexed", "ordinary", "32", "v4"),
                ("agenda_lifecycle", 1000, "indexed", "restore", "32", "v5"),
                ("agenda_temporal", 1000, "indexed", "restore", "32"),
                ("agenda_i4", 1000, "typed-indexed")]
    work = []
    for n in (1000, 10000, 30000):
        for v in ("v4", "v5"):
            work.append(("agenda_lifecycle", n, "indexed", "ordinary", "32", v))
        for mode in ("ordinary", "restore", "year"):
            work.append(("agenda_temporal", n, "indexed", mode, "32"))
        work += [("agenda_i4", n, "typed-indexed"), ("agenda_i4", n, "independent")]
    for n in (10000, 30000):
        for v in ("v4", "v5"):
            for mode in ("ordinary", "restore"):
                work.append(("agenda_lifecycle", n, "full", mode, "32", v))
        work.append(("agenda_lifecycle", n, "indexed", "restore", "32", "v5"))
        work.append(("agenda_i4", n, "typed-full"))
    work += [("agenda_i4", 10000, "shared"), ("agenda_i4", 10000, "legacy-v7"),
             ("agenda_temporal", 10000, "discrete", "ordinary", "32"),
             ("agenda_temporal", 30000, "indexed", "dirty100", "32")]
    return work

def logged(args, path):
    with path.open("w", encoding="utf-8") as log:
        subprocess.run([str(x) for x in args], stdout=log, stderr=subprocess.STDOUT, check=True)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--generator", default="Visual Studio 18 2026")
    parser.add_argument("--smoke", action="store_true", help="CI only; not physical certification")
    parser.add_argument("--cpu", type=int, help="optional Windows logical CPU bit index; record it")
    args = parser.parse_args()
    require(os.name == "nt" and platform.architecture()[0] == "64bit", "Windows x64 Python required")
    require(Path(git("rev-parse", "--show-toplevel")).resolve() == CORE.resolve(), "repository root mismatch")
    require(not git("status", "--porcelain", "--untracked-files=no"), "tracked checkout is dirty")
    changed = git("diff", "--name-only", PIN, "HEAD").splitlines()
    require(all(p.startswith("docs/") or p.startswith("benchmarks/dynamic-universe/g5-windows/")
                or p == ".github/workflows/g5-windows-smoke.yml" for p in changed),
            "functional candidate or original benchmark changed")
    if args.cpu is not None:
        import ctypes
        k = ctypes.WinDLL("kernel32", use_last_error=True)
        k.GetCurrentProcess.restype = ctypes.c_void_p
        k.SetProcessAffinityMask.argtypes = [ctypes.c_void_p, ctypes.c_size_t]
        require(0 <= args.cpu < ctypes.sizeof(ctypes.c_size_t)*8, "CPU mask index")
        require(k.SetProcessAffinityMask(k.GetCurrentProcess(), 1 << args.cpu), "SetProcessAffinityMask")
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    initial = git("rev-parse", "HEAD")
    result = {"schema": 1, "candidate": PIN, "checkout": initial,
              "tree": git("rev-parse", "HEAD^{tree}"), "smoke": args.smoke,
              "platform": platform.platform(), "processor": platform.processor(),
              "generator": args.generator, "cpu_affinity": args.cpu, "warmup": 4,
              "samples": 32, "script_sha256": sha(Path(__file__)), "changed_from_pin": changed, "scenarios": {}}
    logged(["cmake", "--version"], out / "cmake-version.txt")
    logged(["powershell", "-NoProfile", "-Command",
            "Get-CimInstance Win32_Processor | Select Name,NumberOfCores,NumberOfLogicalProcessors; "
            "Get-CimInstance Win32_ComputerSystem | Select Manufacturer,Model,TotalPhysicalMemory; "
            "Get-CimInstance Win32_OperatingSystem | Select Caption,Version; "
            "Get-PhysicalDisk | Select FriendlyName,MediaType,Size; powercfg /getactivescheme"],
           out / "environment.txt")
    def publish():
        write(out / "summary.json", json.dumps(result, indent=2)+"\n")
    publish()
    with tempfile.TemporaryDirectory(prefix="corerpg-g5-") as directory:
        root = Path(directory)
        src, build = root / "source", root / "build"
        src.mkdir()
        generate(src)
        result["generated_sha256"] = {p.name: sha(p) for p in src.iterdir() if p.is_file()}
        configure = ["cmake", "-S", src, "-B", build, "-G", args.generator, "-A", "x64",
                     "-DCORE="+CORE.as_posix()]
        compile = ["cmake", "--build", build, "--config", "Release", "--parallel", "2"]
        result["commands"] = [[str(x) for x in cmd] for cmd in (configure, compile)]
        publish()
        logged(configure, out / "configure.log")
        logged(compile, out / "build.log")
        executables = {bank: build / "Release" / (bank+".exe")
                       for bank in ("agenda_lifecycle", "agenda_temporal", "agenda_i4")}
        result["executables_sha256"] = {k: sha(v) for k,v in executables.items()}
        compiler = list(build.glob("CMakeFiles/*/CMakeCXXCompiler.cmake"))
        for index, file in enumerate(compiler):
            shutil.copyfile(file, out / f"compiler-{index}.txt")
        for bank, *params in cases(args.smoke):
            label = "-".join([bank, *map(str, params)])
            print(label, flush=True)
            env = dict(os.environ, CORERPG_G5_FILE=str(out / "checkpoint.tmp"))
            command = [str(executables[bank]), *map(str, params)]
            with (out / (label+".csv")).open("w", encoding="utf-8", newline="") as stdout, \
                 (out / (label+".log")).open("w", encoding="utf-8") as stderr:
                subprocess.run(command, env=env, stdout=stdout, stderr=stderr, check=True)
            rows = list(csv.DictReader((out / (label+".csv")).read_text(encoding="utf-8").splitlines()))
            require(rows and all(None not in row and None not in row.values() for row in rows), "malformed CSV")
            result["scenarios"][label] = {"command": command, "phases": summarize(rows, bank),
                "digest_log": (out / (label+".log")).read_text(encoding="utf-8").strip()}
            checkpoint = out / "checkpoint.tmp"
            if bank == "agenda_i4":
                require(checkpoint.is_file(), "missing durable checkpoint")
                result["scenarios"][label]["last_checkpoint_sha256"] = sha(checkpoint)
                for phase in ("save-durable", "load-durable"):
                    require(result["scenarios"][label]["phases"][phase]["samples"] == 32, "missing durable samples")
            checkpoint.unlink(missing_ok=True)
            publish()
    require(initial == git("rev-parse", "HEAD") and not git("status", "--porcelain", "--untracked-files=no"),
            "checkout changed")
    if not args.smoke:
        for n in (1000, 10000, 30000):
            for mode in ("ordinary", "restore"):
                left = result["scenarios"][f"agenda_temporal-{n}-indexed-{mode}-32"]["digest_log"]
                require(left.startswith("temporal_digest="), "missing temporal digest")
        a = result["scenarios"]["agenda_temporal-10000-indexed-ordinary-32"]["digest_log"]
        b = result["scenarios"]["agenda_temporal-10000-discrete-ordinary-32"]["digest_log"]
        require(a == b, "temporal reference digest mismatch")
        for n in (10000, 30000):
            for v in ("v4", "v5"):
                a = result["scenarios"][f"agenda_lifecycle-{n}-indexed-ordinary-32-{v}"]["digest_log"]
                b = result["scenarios"][f"agenda_lifecycle-{n}-full-ordinary-32-{v}"]["digest_log"]
                require(a.startswith("canonical_digest=") and a == b, "index/full digest mismatch")
    result["completed"] = True
    publish()
    write(out / "SHA256SUMS", "".join(f"{sha(p)}  {p.name}\n" for p in sorted(out.iterdir()) if p.is_file()))
    archive = out.with_suffix(".zip")
    with zipfile.ZipFile(archive, "x", zipfile.ZIP_DEFLATED) as z:
        for p in sorted(out.iterdir()):
            if p.is_file():
                z.write(p, p.name)
    print(archive, flush=True)

if __name__ == "__main__":
    main()
