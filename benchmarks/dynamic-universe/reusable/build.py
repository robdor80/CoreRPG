"""Build a provenance-bound Windows Release benchmark in a fresh directory."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess


SOURCE_FILES = ("CMakeLists.txt", "benchmark.cpp", "build.py", "run.py")


def digest(path):
    with path.open("rb") as handle:
        checksum = hashlib.sha256()
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            checksum.update(chunk)
    return checksum.hexdigest()


def source_identity(source):
    hashes = {name: digest(source / name) for name in SOURCE_FILES}
    manifest = "".join(f"{name} {sha}\n" for name, sha in hashes.items())
    return hashes, hashlib.sha256(manifest.encode("ascii")).hexdigest()


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def core_identity(core):
    def git(*args):
        return subprocess.check_output(["git", "-C", core, *args], text=True).strip()

    require(Path(git("rev-parse", "--show-toplevel")) == core, "Pass the CoreRPG Git root")
    require(not git("status", "--porcelain"), f"CoreRPG checkout must be clean: {core}")
    return git("rev-parse", "HEAD"), git("rev-parse", "HEAD^{tree}")


def executable_identity(executable):
    return json.loads(subprocess.check_output([executable, "--identity"], text=True, timeout=10))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", required=True, type=Path)
    parser.add_argument("--build", required=True, type=Path)
    args = parser.parse_args()
    source = Path(__file__).resolve().parent
    core, output = args.core.resolve(strict=True), args.build.resolve()
    core_sha, core_tree = core_identity(core)
    hashes, source_sha = source_identity(source)
    output.mkdir()
    commands = [
        ["cmake", "-S", str(source), "-B", str(output), "-G", "Visual Studio 18 2026",
         "-A", "x64", f"-DCORERPG_SOURCE={core}", f"-DCORE_EXPECTED_SHA={core_sha}"],
        ["cmake", "--build", str(output), "--config", "Release", "--parallel", "2"],
    ]
    for command in commands:
        subprocess.run(command, check=True)
    require(core_identity(core) == (core_sha, core_tree), "CoreRPG changed while building")
    require(source_identity(source) == (hashes, source_sha), "Benchmark sources changed while building")
    executable = output / "Release" / "ud_bench.exe"
    identity = executable_identity(executable)
    require(identity["source_sha256"] == source_sha and identity["core_sha"] == core_sha
            and identity["configuration"] == "Release" and identity["architecture"] == "x64",
            "Embedded executable identity differs from the build inputs")
    cmake_version = subprocess.check_output(["cmake", "--version"], text=True).splitlines()[0]
    provenance = {"schema": 1, "core_path": str(core), "core_sha": core_sha, "core_tree": core_tree,
                  "source_path": str(source), "sources": hashes, "source_sha256": source_sha,
                  "executable": "Release/ud_bench.exe", "exe_sha256": digest(executable),
                  "embedded_identity": identity, "cmake": cmake_version, "commands": commands}
    with (output / "build-provenance.json").open("x", encoding="utf-8") as handle:
        json.dump(provenance, handle, indent=2)
        handle.write("\n")
    print(f"Built {executable} ({provenance['exe_sha256']})")


if __name__ == "__main__":
    main()
