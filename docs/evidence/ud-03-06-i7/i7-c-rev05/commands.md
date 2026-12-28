# Reproducción del banco G7 REV-05

Se compila desde el HEAD de evidencias de la [PR #84](https://github.com/robdor80/CoreRPG/pull/84), con el motor, las cabeceras públicas, la CI y las pruebas de regresión del candidato funcional `a7c8d5ce59f567ec6aa70f7795a82d943b9b94e5`. El conductor y los recálculos de REV-05 forman parte de la entrega. Registrar el SHA de la revisión usada y verificar el manifiesto desde el directorio de evidencias.

```bash
export LC_ALL=C TZ=UTC
git rev-parse HEAD
git diff --exit-code a7c8d5ce59f567ec6aa70f7795a82d943b9b94e5 HEAD -- src include tests CMakeLists.txt .github
d=docs/evidence/ud-03-06-i7/i7-c-rev05
(cd "$d" && sha256sum --check SHA256SUMS)
sha256sum --check "$d/BUILD_INPUT_SHA256SUMS"
bash "$d/references.sh"

# Usar rutas absolutas nuevas dentro del workspace.
# Reproducir el conductor de mediciones y el conductor R4 por separado.
root=$PWD
measured=/workspace/g7-reproduce/measured-source
measured_build=/workspace/g7-reproduce/measured-build
b=/workspace/g7-reproduce/build
out=/workspace/g7-reproduce/results
git worktree add --detach "$measured" HEAD
git -C "$measured" apply --unidiff-zero "$root/$d/measured-conductor.patch"
(cd "$measured" && sha256sum --check "$root/$d/MEASURED_INPUT_SHA256SUMS")
cmake -S "$measured" -B "$measured_build" -DBUILD_TESTING=ON \
  -DCORERPG_BUILD_CONTENT_JSON=OFF -DCORERPG_BUILD_PSYCHOLOGY_BENCHMARK=ON -DCMAKE_BUILD_TYPE=Release
cmake --build "$measured_build" --parallel 2 --target corerpg_psychology_benchmark
for n in 1000 10000; do
  bash "$d/run.sh" "$measured_build" "$out/contract" p42-contract "$n"
done
cmake -S . -B "$b" -DBUILD_TESTING=ON -DCORERPG_BUILD_CONTENT_JSON=OFF \
  -DCORERPG_BUILD_PSYCHOLOGY_BENCHMARK=ON -DCMAKE_BUILD_TYPE=Release
cmake --build "$b" --parallel 2 --target corerpg_psychology_benchmark
bash "$d/run.sh" "$b" "$out/r4" p42-r4 1000
bash "$d/run.sh" "$b" "$out/r4-saturation" p42-r4-saturation 10000
python3 -B "$d/report-r4.py" "$out"
python3 -B "$d/report-activity.py" "$out"
bash "$d/fingerprints-csv.sh" "$out" >"$out/canonical.csv"
cmake --build "$b" --parallel 2
ctest --test-dir "$b" --output-on-failure --no-tests=error -j2
ctest --test-dir "$b" -V --no-tests=error \
  -R 'Uda08|RevokedTrialPermitRejectsAdmittedCheckpoint|RecoveryAllocation.RestoreCreditAndAck|RecoveryProcess\.|AdaptationPreflight.ExactDescriptorAndMigrationAtomicity'
bash docs/evidence/ud-03-06-i7/i7-c-rev02/fingerprints.sh "$b" "$out"
python3 -B tests/p42_viability_test.py -v
```

El pin de GoogleTest es `b514bdc898e2951020cbdca1304b75f5950d1f59`. Si ya existe un checkout local de ese SHA, CMake acepta su ruta mediante `-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST`. Las escalas se ejecutaron en procesos independientes y en serie, con la semilla 3505 del fixture. Los perfiles R4 se ejecutan fuera de los procesos cronometrados de R1/R3. El primer binario había compilado la ruta contractual mientras se incorporaban los dos perfiles específicos de R4. Se conserva el delta exacto del conductor en `measured-conductor.patch`, su huella en `MEASURED_INPUT_SHA256SUMS` y la comprobación de reconstrucción en `contract-rebuild.log`. Las dos compilaciones enlazan el mismo `libCoreRPG.a`.

La serie activa de TIME19 se mide con P42 e I3B/I4/I5/I6 pendientes, en el tick 1.000.006. La serie ordinaria se mide sobre la misma raíz tras cerrar las cargas al tick 1.000.120. Cada serie tiene un par de calentamiento con ID −1 y 30 pares válidos de ID 0 a 29. El guardado incluye serialización, `fwrite`, `fflush` y `fsync`. La restauración incluye la lectura desde el archivo, la reconstrucción y la publicación de la raíz. La lectura puede usar la caché del SO. Los pasos de verificación canónica se cronometran aparte. El pico RSS del proceso incluye esos pasos y la reapertura con captura retenida. La memoria privada de Linux suma las tres categorías privadas de `smaps_rollup`.

Los avances ordinarios son los de las cuatro olas de I1. La serie activa comprende todos los avances de I2 e I6 del banco, incluidos remates, continuaciones y llamadas sin trabajo procesado. Los registros `G7_ADV` publican presupuesto utilizado, tick solicitado, tick alcanzado y cola por llamada. El agregado es la unión de ambas series. El rango superior toma el valor ordenado de índice `ceil(p × n)`, contando desde uno. El recálculo conserva los máximos de cada serie y mantiene el par de calentamiento visible en los crudos. Ningún par válido se descarta.

El C08 de escala verifica cada imagen contra el archivo durable intacto, con captura retenida en la reapertura activa 1 y verificación byte a byte tras rechazar la imagen truncada. Las particiones R4 reabren además en la frontera de ofertas. Las comparaciones conservan la evidencia de persistencia del estado completo, incluidos recibos, efectos, créditos, reservas, conocimiento y ACK, en complemento con los oráculos específicos por escenario y los focales de regresión.
