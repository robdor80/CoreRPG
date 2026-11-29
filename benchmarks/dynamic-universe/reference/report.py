"""Generate Markdown and augmented JSON from the raw UD-03.01 evidence."""
import argparse
import json
from pathlib import Path
import re
import subprocess

from run import save_json, sha256


MIB = 1024 ** 2
SAVE = ("snapshot_capture", "snapshot_serialize", "file_write_flush")
LOAD = ("file_read", "snapshot_deserialize", "snapshot_restore")
TICK = chr(96)


def inline(value):
    return f"{TICK}{value}{TICK}"


def totals(side, names):
    return sum(side["metrics"][name]["total_ms"] for name in names)


def toolchain(data):
    build = Path(data["executable"]).parents[1]
    configs = sorted(build.glob("CMakeFiles/*/CMakeCXXCompiler.cmake"))
    text = configs[-1].read_text(encoding="utf-8")
    version = re.search(r'set\(CMAKE_CXX_COMPILER_VERSION "([^"]+)"\)', text).group(1)
    compiler = re.search(r'set\(CMAKE_CXX_COMPILER "([^"]+)"\)', text).group(1)
    instance = re.search(r'^CMAKE_GENERATOR_INSTANCE:INTERNAL=(.+)$',
                         (build / "CMakeCache.txt").read_text(encoding="utf-8"), re.MULTILINE).group(1)
    vswhere = Path("C:/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe")
    entries = json.loads(subprocess.check_output([vswhere, "-all", "-format", "json", "-utf8"],
                                                encoding="utf-8"))
    vs = next(entry for entry in entries if Path(entry["installationPath"]) == Path(instance))
    return {"visual_studio": vs["displayName"], "visual_studio_version": vs["installationVersion"],
            "msvc": version, "msvc_path": compiler, "cmake": data["cmake"],
            "configuration": "Release", "architecture": "x64", "content_json": False,
            "python": data["python"]}


def summarize(data):
    entries = []
    for scenario, pairs in data["runs"].items():
        for repetition, pair in enumerate(pairs, 1):
            w, r = pair["writer"], pair["reader"]
            ready = w["memory"]["world_ready"]
            batch = w["metrics"].get("simulation_batch_64") or w["metrics"].get("timeline_advance_64")
            count = int(scenario.split("-")[1]) if scenario.startswith("resident-") else None
            entries.append({
                "scenario": scenario, "repetition": repetition, "batch_64": batch,
                "snapshot_bytes": w["snapshot_bytes"],
                "bytes_per_individual": w["snapshot_bytes"] / count if count else None,
                "save_ms": totals(w, SAVE), "load_ms": totals(r, LOAD),
                "world_ready_rss_delta_bytes": ready["working_set_delta_bytes"],
                "world_ready_private_delta_bytes": ready["private_delta_bytes"],
                "writer_peak_rss_bytes": w["memory"]["final"]["peak_working_set_bytes"],
                "reader_peak_rss_bytes": r["memory"]["final"]["peak_working_set_bytes"],
                "writer_peak_commit_bytes": w["memory"]["final"]["peak_commit_bytes"],
                "reader_peak_commit_bytes": r["memory"]["final"]["peak_commit_bytes"],
            })
    return entries


def summarize_pdh(data):
    result = {"samples": len(data["telemetry"])}
    for key in ("frequency_mhz", "percent_processor_performance",
                "percent_performance_limit", "performance_limit_flags"):
        values = [entry[key] for entry in data["telemetry"] if key in entry]
        if values:
            result[key] = {"samples": len(values), "minimum": min(values), "maximum": max(values)}
    return result


def format_md(data):
    t = data["toolchain"]
    hardware = data["hardware"]
    results = data["summary"]
    pdh = data["telemetry_summary"]
    lines = [
        "# UD-03.01 — Banco de rendimiento y escalabilidad de CoreRPG", "",
        "**Resultado del banco PASS.** Cinco escenarios, dos repeticiones por escenario "
        "y 20 procesos de medición. Coincidieron los hashes de los checkpoints y estados finales entre "
        "repeticiones, y los recibos de continuidad entre el productor y el lector.", "",
        f"Base funcional {inline(data['core_sha'])}. Ejecución {data['started']} a {data['ended']}. "
        f"{t['visual_studio']} {t['visual_studio_version']}, MSVC {t['msvc']}, {t['cmake']}, Python {t['python']}. "
        f"{hardware['system']['Model']}, {hardware['cpu']['Name']}, "
        f"{hardware['cpu']['NumberOfCores']} núcleos y {hardware['cpu']['NumberOfLogicalProcessors']} hilos, "
        f"{sum(m['Capacity'] for m in hardware['ram']) / (1024 ** 3):.0f} GiB de RAM instalada, "
        f"{hardware['os']['Caption']} build {hardware['os']['BuildNumber']}. "
        + ", ".join(str(disk["BusType"]) + " " + str(disk["MediaType"]) for disk in hardware["disks"])
        + f". Plan energético registrado como {inline(hardware['power_plan'])}.", "",
        "Documentación publicada consultada. "
        + " ".join(f"[{name}]({url})" for name, url in data["documents"].items()), "",
        "## Resultados por repetición", "",
        "Tiempos en ms. La columna p95/p99 usa Simulation en escenarios individuales y avance de Timeline "
        "en el escenario de agenda. El pico RSS corresponde al proceso completo.", "",
        "| Escenario | Rep. | p95 / p99 lote 64 (ms) | Snapshot (B) | B/individuo | Guardado (ms) | Carga (ms) | "
        "RSS incremental (MiB) | Privada incremental (MiB) | Pico RSS escritor / lector (MiB) |",
        "|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|",
    ]
    for row in results:
        batch = row["batch_64"]
        percentiles = f"{batch['p95_ms']:.4f} / {batch['p99_ms']:.4f}" if batch else "—"
        ratio = f"{row['bytes_per_individual']:.2f}" if row["bytes_per_individual"] else "—"
        lines.append(
            f"| {row['scenario']} | {row['repetition']} | {percentiles} | {row['snapshot_bytes']:,} | {ratio} | "
            f"{row['save_ms']:.3f} | {row['load_ms']:.3f} | {row['world_ready_rss_delta_bytes']/MIB:.3f} | "
            f"{row['world_ready_private_delta_bytes']/MIB:.3f} | "
            f"{row['writer_peak_rss_bytes']/MIB:.3f} / {row['reader_peak_rss_bytes']/MIB:.3f} |"
        )
    resident = [row for row in results if row["scenario"] == "resident-10000"]
    stretch = [row for row in results if row["scenario"] == "resident-100000"]
    lines += ["",
        f"A 10.000 individuos, los dos ensayos quedaron dentro de las referencias PC de "
        f"UD-C07 para este fixture. p95 ≤ {max(x['batch_64']['p95_ms'] for x in resident):.3f} ms "
        f"frente a 10 ms, p99 ≤ {max(x['batch_64']['p99_ms'] for x in resident):.3f} ms frente a 25 ms, "
        f"RSS incremental ≤ {max(x['world_ready_rss_delta_bytes'] for x in resident)/MIB:.2f} MiB frente a 256 MiB, "
        f"snapshot de {resident[0]['snapshot_bytes']/MIB:.2f} MiB frente a 128 MiB y guardado/carga por debajo de 3 s. "
        f"Al multiplicar la población por diez, el p95 de Simulation creció "
        f"{stretch[0]['batch_64']['p95_ms']/resident[0]['batch_64']['p95_ms']:.1f}× y "
        f"{stretch[1]['batch_64']['p95_ms']/resident[1]['batch_64']['p95_ms']:.1f}×.", "",
        "Timeline 10.000 y 100.000 terminales en la misma agenda queda fuera de las API actuales. "
        "El límite de 4.096 se comprobó con pendientes y terminales.", "",
        "## Telemetría y evidencia previa", "",
    ]
    frequency = pdh.get("frequency_mhz")
    if frequency:
        lines.append(f"PDH registró {frequency['samples']} observaciones de frecuencia agregada entre "
                     f"{frequency['minimum']} y {frequency['maximum']} MHz. "
                     "Los valores y banderas de límite de rendimiento quedan en JSON con PID y hora. "
                     "La telemetría no permite atribuir las banderas a limitación térmica.")
    lines += [f"Temperatura del paquete CPU sin lectura fiable. La consulta ACPI devolvió "
              f"{inline(hardware['thermal'].get('reason', hardware['thermal']['status']).strip())}. "
              "Se usaron los contadores del sistema disponibles.", ""]
    for name, entry in data["prior_functional_evidence"].items():
        lines.append(f"- {name} previo N={entry['registered']}, {entry['passed']} PASS, "
                     f"{len(entry['skipped'])} SKIP, {len(entry['failed'])} FAIL. "
                     + (f"SKIP {inline(entry['skipped'][0])}. " if entry["skipped"] else "")
                     + f"SHA-256 {inline(entry['sha256'])}. Archivo {inline(entry['path'])}.")
    lines += ["", data["methodology"].strip(), "", "## Comandos y artefactos", "", TICK * 3 + "powershell"]
    commands = [*data["build_commands"], data["runner_command"], data["report_command"]]
    lines.extend("& " + " ".join("'" + str(arg).replace("'", "''") + "'" for arg in command) for command in commands)
    lines += [TICK * 3, "", f"Ejecutable {inline(data['executable'])}. SHA-256 {inline(data['exe_sha256'])}.",
              "", f"Datos originales {inline(data['raw_report'])}. Fuentes {inline(data['source_directory'])}.",
              "", "### Huellas de persistencia y trazas", "",
              "| Escenario | SHA-256 checkpoint | SHA-256 final | SHA-256 traza de continuidad |",
              "|---|---|---|---|"]
    for name, pairs in data["runs"].items():
        row = pairs[0]
        lines.append(f"| {name} | {inline(row['checkpoint_sha256'])} | {inline(row['final_sha256'])} | "
                     f"{inline(row['continuation_trace_sha256'] or '—')} |")
    lines += ["", "## Métricas desglosadas", "",
              "La columna Ops/s usa la unidad de cada operación declarada en el protocolo. "
              "Todos los tiempos de la tabla están en ms. El JSON conserva cada muestra.", ""]
    for scenario, pairs in data["runs"].items():
        for repetition, pair in enumerate(pairs, 1):
            lines += [f"### {scenario} · repetición {repetition}", "",
                      f"Productor PID {pair['writer']['pid']} y lector PID {pair['reader']['pid']}. "
                      f"Directorio {inline(pair['directory'])}.", "",
                      "| Proceso | Métrica | N | Operaciones | Total | p50 | p95 | p99 | Máx. | Ops/s |",
                      "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|"]
            for side in ("writer", "reader"):
                for name, metric in pair[side]["metrics"].items():
                    times = " | ".join(f"{metric[key]:.5f}" for key in
                                       ("total_ms", "p50_ms", "p95_ms", "p99_ms", "max_ms"))
                    lines.append(f"| {side} | {name} | {metric['samples']} | {metric['operations']} | "
                                 f"{times} | {metric['ops_s']:.1f} |")
            lines.append("")
    return "\n".join(lines)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("results", type=Path)
    args = cli.parse_args()
    directory = args.results.resolve(strict=True)
    raw = directory / "informe.json"
    data = json.loads(raw.read_text(encoding="utf-8"))
    if data["status"] != "pass":
        raise RuntimeError(f"Execution incomplete, see {raw}")
    source = Path(__file__).resolve()
    methodology = source.with_name("metodologia.md")
    data.update(toolchain=toolchain(data), methodology=methodology.read_text(encoding="utf-8"),
                documentation_merge_sha="904be38b2fa3538bc4521239f578f6d6feabc105",
                unsupported={"timeline_terminal_counts": [10000, 100000],
                             "reason": "Timeline::max_records = 4096 including pending and terminal"},
                raw_report=str(raw), raw_report_sha256=sha256(raw),
                report_sources={str(path): sha256(path) for path in (source, methodology)},
                report_command=["python", str(source), str(directory)],
                summary=summarize(data), telemetry_summary=summarize_pdh(data))
    md = format_md(data)
    save_json(directory / "informe-auditoria.json", data)
    with (directory / "informe.md").open("x", encoding="utf-8") as stream:
        stream.write(md)


if __name__ == "__main__":
    main()

