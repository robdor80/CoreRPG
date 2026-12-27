# Reproducción de REV-04

Ejecutar desde la raíz de la revisión publicada. Usar directorios nuevos para los resultados y conservar sus códigos de salida. `out` y `work` deben ser rutas absolutas locales. El banco focal usa semilla 3505 y el mismo colector ordinario de REV-03. Para comparar memoria y tiempos, evitar compilaciones concurrentes durante las sondas ordinarias. Los comandos de diagnóstico se ejecutan por separado y sus mediciones quedan fuera de C07.

```bash
set -euo pipefail
export LC_ALL=C TZ=UTC
root=$PWD
e=docs/evidence/ud-03-06-i7
d=$e/i7-c-rev04
work=$(mktemp -d)
out=$work/results
mkdir -p "$out"
cmake -S . -B "$work/build" -DBUILD_TESTING=ON \
    -DCORERPG_BUILD_CONTENT_JSON=OFF -DCORERPG_BUILD_PSYCHOLOGY_BENCHMARK=ON \
    -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/build" --parallel 2
ctest --test-dir "$work/build" --output-on-failure --no-tests=error -j2
bash "$e/i7-c-rev02/fingerprints.sh" "$work/build" "$out"
bash "$e/i7-c-rev02/regression.sh" "$work/build" "$work/h1"
bash "$e/i7-c-rev02/consumer.sh" "$work/build" "$work/h1"
python3 -B tests/p42_viability_test.py -v
bash "$d/final.sh" "$work/build" "$out"
for path in "$out"/{probe,repeat2,repeat3}/*-oracle.exit; do
    test "$(cat "$path")" = 0
done
test "$(cat "$out/partitions/part.exit")" = 0
```

Para validar las evidencias publicadas y recalcular la comparación cruzada sin volver a ejecutar el banco.

```bash
(cd "$d" && sha256sum --check SHA256SUMS)
python3 -B "$d/report.py" "$d" "$work/recheck"
```

Para reconstruir la línea base y los diagnósticos. El banco `before` usa el HEAD inicial sin cambios. `before-serial` repite ese binario en serie, inmediatamente antes de las sondas finales. `before/part` usa el original con el conductor diagnóstico de particiones y el fixture original. `before/oracle.log` y los informes de `social-only` y `trial` se conservaron durante la investigación con versiones intermedias del verificador. Los cuatro informes finales usan la revisión funcional entregada.

```bash
git worktree add --detach "$work/baseline" b74985b9ca25807f0732741addd3ffa345fc80f2
cmake -S "$work/baseline" -B "$work/build-base" -DBUILD_TESTING=ON \
    -DCORERPG_BUILD_CONTENT_JSON=OFF -DCORERPG_BUILD_PSYCHOLOGY_BENCHMARK=ON \
    -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/build-base" --parallel 2 --target corerpg_psychology_benchmark
bash "$e/i7-c-rev03/run.sh" "$work/build-base" "$out/before-serial" viability 10000
(
    cd "$work/baseline"
    bash "$root/$d/diag.sh" "$work/build-base" "$work/base-diag"
    "$work/base-diag/diag" 10000 p42-viability >"$out/base-diag.csv" 2>"$out/base-diag.log"
)
bash "$d/diag.sh" "$work/build" "$work/after-diag"
"$work/after-diag/diag" 10000 p42-viability >"$out/after-diag.csv" 2>"$out/after-diag.log"
bash "$d/partition-diagnostic.sh" "$work/build" "$out/partition_diagnostic"
```

Las series intermedias `social-only`, `trial`, `reuse` y `chunk` conservan CSV, logs, salidas y contadores de CPU. Aíslan sucesivamente el ajuste del fixture, la reutilización del búfer en el banco, el reaprovechamiento de capacidad en TIME19 y la comparación por tramos. La compilación de la entrega reutilizó GoogleTest desde su checkout local en el pin vigente, mediante `FETCHCONTENT_SOURCE_DIR_GOOGLETEST`. [Entorno y huellas](environment.log)
