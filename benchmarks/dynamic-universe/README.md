# Banco de universo dinámico de CoreRPG

[Referencia histórica UD-03.01](../baselines/UD-03.01-MSI/) conserva los resultados MSI del 29 de noviembre de 2026. Las cinco fuentes auditadas se conservan byte a byte en [reference](reference/). Git preserva sus finales de línea. Las instrucciones de rutas locales del README original permanecen en el laboratorio. El manifiesto registra su SHA-256 junto con el del resto de las evidencias.

[Reusable](reusable/) ejecuta los mismos cinco fixtures contra revisiones Git limpias de CoreRPG. Es un proyecto CMake separado, Core-only, Release y headless. Usa Visual Studio 2026 x64, CMake, Git, Python 3 y PowerShell 7. Su protocolo agrupa las consultas muy cortas y tiene su propia huella. Conviene recompilar el mismo banco reutilizable para cada revisión de la comparativa.

## Reproducir la referencia

Usar un checkout aislado, limpio y separado de CoreRPG en el SHA `76a7b7b485616d8c4994f384a90f123bf333591d`. El runner histórico necesita el laboratorio original para comprobar los dos XML de CTest. Las carpetas de salida deben ser nuevas.

```powershell
cmake -S benchmarks/dynamic-universe/reference -B "$newLab/reference-build" -G 'Visual Studio 18 2026' -A x64 "-DCORERPG_SOURCE=$baselineCheckout"
cmake --build "$newLab/reference-build" --config Release --parallel 2
python -B benchmarks/dynamic-universe/reference/run.py --exe "$newLab/reference-build/Release/ud_bench.exe" --out "$newLab/reference-results" --core $baselineCheckout --lab $originalLab
python -B benchmarks/dynamic-universe/reference/report.py "$newLab/reference-results"
python -B benchmarks/dynamic-universe/audit_reference.py --source $originalSource --lab $originalLab --reproduction $newLab
```

`$originalSource` apunta al directorio local completo de las fuentes históricas. El auditor vuelve a calcular las huellas del original y de la reproducción y compara los checkpoints, los estados finales y las trazas entre los dos ensayos. El ejecutable recompilado tiene su propia huella. Las huellas históricas sirven para fijar los datos originales. Un directorio nuevo de build puede producir bytes diferentes en el PE.

## Evaluar una revisión

Desde el checkout del banco, pasar el checkout limpio de CoreRPG que se desea medir en `--core`. Puede ser el mismo checkout si está limpio. Crear el directorio padre de las dos salidas antes de empezar. Usar la misma versión de banco, entorno y escenarios en ambos lados de la comparación. Ejecutar secuencialmente las mediciones y dejar las compilaciones para otro intervalo.

```powershell
python -B benchmarks/dynamic-universe/reusable/build.py --core $candidateCheckout --build "$newLab/candidate-build"
python -B benchmarks/dynamic-universe/reusable/run.py --build "$newLab/candidate-build" --out "$newLab/candidate-results"
python -B benchmarks/dynamic-universe/reusable/compare.py "$newLab/base-results/informe.json" "$newLab/candidate-results/informe.json"
```

El runner admite `--scenario` repetido y `--repetitions` entre 2 y 10. El perfil completo usa dos repeticiones, 1k/10k/100k individuos estructurados, 1M latentes y 4.096 registros de Timeline. El comparador presenta p95 por repetición, el cociente de medianas cuando hay resolución suficiente, y las diferencias de hashes de persistencia y trazas. Las coincidencias de host y compilador son comprobaciones de metadatos. Una diferencia de bytes entre revisiones requiere revisión semántica del fixture.

### Procedencia y protección

- La compilación nueva registra revisión y árbol Git de CoreRPG, SHA-256 de los insumos del banco, comandos, versión de compilador y SHA-256 del ejecutable. El binario incorpora el SHA de Core y el manifiesto de insumos. El runner verifica ambos con `--identity`, valida el ejecutable y registra esas mismas identidades en los resultados de cada proceso. Las validaciones vuelven a ejecutarse al finalizar.
- Cada hijo entra en un Windows Job Object antes de levantar la sesión. El Job limita el compromiso del proceso a 4 GiB y permite un solo proceso activo. Si el entorno impide la asignación a un Job anidado, el ensayo falla antes de cargar el fixture. `ud_bench.exe --verify-job` prueba el rechazo de una reserva comprometida que supera un Job de 64 MiB. El supervisor añade un plazo de 180 s, comprobaciones de RAM y espacio y terminación del hijo al interrumpir la ejecución. Conserva los artefactos ya escritos.
- La medición usa `steady_clock` y 256 pares de lecturas para señalar intervalos muy cortos. El umbral se fija en el mayor de 5 µs y 50 veces el p95 de esos pares. Las consultas repiten su lote lógico dentro de un bloque cronometrado, 128 veces para individuos y 1.024 veces para latentes. El JSON conserva duraciones reales, operaciones, factor de agrupamiento, percentiles de bloque y valores por lote lógico. Estos últimos estiman el coste amortizado con caché caliente. El comparador omite el cociente si alguna muestra de la fase cae bajo el umbral. Las acciones mutantes y etapas de guardado/carga conservan sus fronteras de medición y se marcan los intervalos breves. El guardado y la carga siguen teniendo una observación por repetición.

### Límites del perfil

- Los fixtures miden estructura individual, hechos recordados y operaciones explícitas de Core. La reserva latente es un contador con una sonda de 256 materializaciones. El perfil cubre dos relaciones y tres hechos por individuo y mantiene separados la agenda, la población latente y los individuos.
- El baseline admite 4.096 registros totales en Timeline, incluidos terminales. Por tanto, 10k y 100k terminales quedan fuera del límite. Las 4.096 entradas del fixture son tiradas, con avance explícito, empates y un padre previo. El baseline carece de cancelación, replanificación, múltiples causas, autorización revocable persistida, compactación de terminales y agenda autónoma. El perfil conserva las 4.096 entradas si una revisión admite más. Un límite inferior produce un fallo explícito de compatibilidad del fixture.
- Working Set y memoria privada son contadores del proceso Windows. El pico incluye oráculos y recodificación. La lectura usa la caché normal del sistema. FlushFileBuffers delimita el guardado y no certifica la recuperación tras corte de energía. El banco cubre Windows x64 y esta matriz de fixtures. La igualdad entre plataformas, History y la regresión cruzada de consumidores siguen fuera de esta medición.
- Los contadores PDH muestran frecuencia y banderas de rendimiento agregadas del equipo. La lectura ACPI puede estar denegada o referirse a una zona distinta del paquete CPU. Estas observaciones no identifican la causa de una limitación térmica ni la frecuencia por núcleo o lote. No se requiere instalar software de sensores.

[Protocolo histórico y límites de API](reference/metodologia.md).
