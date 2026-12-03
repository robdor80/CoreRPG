"""Profile the original I4 scale fixtures in a separate MSVC diagnostic executable."""
import argparse
import json
from pathlib import Path
import subprocess

from run_msi import build_release, digest, identity

BASE = "3d5c676672f46906f547f454eb858a934f0dd7e3"
HERE = Path(__file__).resolve().parent


def replace(text, anchor, update):
    if text.count(anchor) != 1:
        raise ValueError(f"Expected a single diagnostic anchor: {anchor}")
    return text.replace(anchor, update)


def instrument_admission(text):
    text = '#include "p19_01_profile.hpp"\n' + text
    stages = [
        ('        if (!additions) {', 'preflight_scope_encode_and_definition_checks'),
        ('        auto candidate = before', 'plan_population_and_limits'),
        ('        auto registry = std::make_shared', 'copy_state'),
        ('        std::ranges::sort(registry->records', 'copy_origin_records_append_enrollments'),
        ('        registry->prepare(*profile.admission);', 'sort_origin_keys'),
        ('        candidate->origins = std::move(registry);', 'prepare_origin_registry'),
        ('        WorldState::TypedSlot detached;', 'copy_world'),
        ('        require_ok(detail::validate_complete', 'stage_entities_bindings_and_links'),
        ('        require_admission(prepare_save_budget', 'validate_complete'),
        ('        const corerpg::detail::WorldValidationView view{', 'prepare_save_budget'),
        ('        const auto changed = std::span{affected}', 'validate_world_structure'),
    ]
    for anchor, name in stages:
        text = replace(text, anchor, f'        p19_profile::mark("{name}");\n' + anchor)
    parse_points = (
        ('                const auto initial = detail::parse_origin(*before', 'before_existing_origin_parse'),
        ('                if (initial.population_origin.is_valid())', 'parse_existing_origin'),
        ('            const auto initial = detail::parse_origin(*entry.record', 'stage_entities_bindings_and_links'),
        ('            require_admission(initial.population_origin == entry.population_origin', 'parse_new_origin'),
        ('        require_ok(bootstrap ? candidate->domain_bootstrap', 'prepare_callback_scope'),
    )
    for anchor, name in parse_points:
        indent = anchor[:len(anchor) - len(anchor.lstrip())]
        text = replace(text, anchor, f'{indent}p19_profile::mark("{name}");\n' + anchor)
    text = replace(text, '''        require_ok(bootstrap ? candidate->domain_bootstrap(ValidationPhase::activate, staged)
            : candidate->domain_snapshot(ValidationPhase::candidate, staged, {changed.begin(), unique.begin()}, scope));''',
                   '''        const auto state_callback = bootstrap ? candidate->domain_bootstrap(ValidationPhase::activate, staged)
            : candidate->domain_snapshot(ValidationPhase::candidate, staged, {changed.begin(), unique.begin()}, scope);
        p19_profile::mark("candidate_state_callback");
        require_ok(state_callback);''')
    for prefix, indentation in (('before', '            '), ('candidate', '        ')):
        anchor = indentation + f'require_ok({prefix}->domain_admission({{phase, &request, {{}}, scope,\n'
        # The identical-authority conflict branch uses the same callback but does not run in this fixture.
        if prefix == 'before':
            anchor = '        if (!additions) {\n' + anchor
        old = '                {before, scope, &world}, {before, scope, &world}}));' if prefix == 'before' else (
            '            {before, scope, &world}, {candidate.get(), scope, &staged}}));')
        full = anchor + old
        new = full.replace(f'require_ok({prefix}->domain_admission', f'const auto callback = {prefix}->domain_admission')
        new = new[:-3] + ');'  # Ends the original call after its aggregate argument.
        name = "retry_admission_callback" if prefix == "before" else "admission_callback"
        text = replace(text, full, new + f'\n{indentation}p19_profile::mark("{name}");\n{indentation}require_ok(callback);')
    return text


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tree", required=True, type=Path)
    parser.add_argument("--build", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--samples", type=int, default=24)
    args = parser.parse_args()
    tree, build, out = [path.resolve() for path in (args.tree, args.build, args.output)]
    source = identity(tree, BASE)
    library, metadata = build_release(tree, build)
    out.mkdir()
    scratch = out / "instrumented"
    scratch.mkdir()
    engine = scratch / "procedural_admission.cpp"
    bench = scratch / "benchmark.cpp"
    engine.write_text(instrument_admission((tree / "src/procedural_admission.cpp").read_text(encoding="utf-8")),
                      encoding="utf-8", newline="\n")
    modified = '#include "p19_01_profile.hpp"\n' + (tree / "benchmarks/procedural-admission/benchmark.cpp").read_text(encoding="utf-8")
    modified = replace(modified, '    const auto ok = work();', '    p19_profile::begin(operation, sample);\n'
                       '    const auto ok = work();\n    p19_profile::finish(operation, sample);')
    bench.write_text(modified, encoding="utf-8", newline="\n")
    exe = scratch / "diagnostic.exe"
    command = ["cl", "/nologo", "/std:c++20", "/EHsc", "/O2", "/MD", "/DNDEBUG", "/Zc:__cplusplus",
               "/DCORERPG_BENCH_I3", "/DCORERPG_BENCH_I4",
               *(f"/I{directory}" for directory in (HERE, tree/"include", tree/"src", tree/"tests",
                                                    tree/"benchmarks/procedural-admission")),
               str(engine), str(bench), str(library), "Psapi.lib", f"/Fe:{exe}"]
    subprocess.run(command, cwd=scratch, check=True, timeout=180)
    report = {"revision": source, "cmake": metadata, "library_sha256": digest(library), "exe_sha256": digest(exe),
              "instrumented_sources_sha256": {file.name: digest(file) for file in
                                             (engine, bench, HERE/"p19_01_profile.hpp", Path(__file__))},
              "samples_per_case": args.samples, "runs": []}
    checkpoint = scratch / "checkpoint.bin"
    for size in (1000, 10000):
        for mode in ("scale-active", "scale-reserve"):
            output = out / f"{mode}-{size}.csv"
            with output.open("wb") as stream:
                stream.write(b"operation,sample,stage,qpc_ns,thread_cycles\n")
                stream.flush()
                subprocess.run([exe, mode, str(size), str(args.samples), checkpoint],
                               stdout=subprocess.DEVNULL, stderr=stream, check=True, timeout=600)
            report["runs"].append({"mode": mode, "size": size, "samples_sha256": digest(output),
                                   "checkpoint_sha256": digest(checkpoint)})
            checkpoint.unlink()
    identity(tree, BASE)
    (out/"report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
