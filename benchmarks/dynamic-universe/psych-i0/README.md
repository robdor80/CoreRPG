# Laboratorio independiente UD-03.05-I0

Únicamente para comparar almacenamiento y estudiar la frontera de publicación. El CMake principal no entra aquí. Ni LAB0 ni el código del laboratorio están habilitados para campañas. Véanse [dictamen y alcance](../../../docs/phases/ud-03-05-i0-viabilidad.md) y [evidencia](../../../docs/phases/evidence/ud-03-05-i0/).

## Repetición

Linux x86-64, glibc con `mallinfo2`, procfs, cgroup v2, CMake ≥3.25, C++20, Python 3.10+ y util-linux. Desde la raíz del repositorio. La ruta de salida de run.py debe ser nueva. La ejecución individual requiere una ruta temporal privada que pueda sobrescribirse.

```sh
lab=benchmarks/dynamic-universe/psych-i0
out=$(mktemp -d)
export LC_ALL=C
cmake -S "$lab" -B "$out/release" -DCMAKE_BUILD_TYPE=Release
cmake --build "$out/release" --parallel 2
exe="$out/release/psych_i0"
"$exe"
python3 "$lab/run.py" "$exe" "$out/results"
python3 "$lab/summarize.py" "$out/results"
python3 "$lab/check_wire.py" "$exe" "$out/results/runs.jsonl"
cmake -S "$lab" -B "$out/san" -DCMAKE_BUILD_TYPE=Debug -DLAB_SANITIZED=ON
cmake --build "$out/san" --parallel 2
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 "$out/san/psych_i0"
(cd docs/phases/evidence/ud-03-05-i0 && sha256sum -c SHA256SUMS)
```

En Cloud se usó `PATH=/workspace/.corerpg/venv/bin:$PATH`, builds `/tmp/psych` y `/tmp/i0-san` y resultados `/tmp/i0-r2`. El ejecutable sin argumentos corre oráculo y negativos. El modo sanitizado desactiva los reemplazos de new/delete y la inyección de fallos. La ejecución con argumentos es sólo para run.py y check_wire.py. El primero borra los archivos temporales al acabar y preserva tamaños, SHA-256, digest y resultados. El segundo reproduce bytes con Python y comprueba rechazos con checksum recalculado. Para regenerar los resúmenes sin ejecutar el banco, copiar cada directorio r1/r2 y ejecutar summarize.py sobre la copia. Los CSV de salida se reemplazan. Los scripts de análisis y este texto se añadieron después de medir. Los hashes de fuentes en environment.json identifican lo presente durante cada corrida.

Suite existente, con dependencias ya disponibles en el checkout Cloud (`dev`, GCC Debug, JSON y Nimroel fijado en `0fdf16925ef6171acc6f4f65c13d134ffd043df3`). El laboratorio no forma parte de estos tests.

```sh
cmake --preset dev -DFETCHCONTENT_FULLY_DISCONNECTED=ON
cmake --build --preset dev --parallel 2
ctest --preset dev --output-on-failure --output-junit /tmp/i0-regressions.xml
```

## Protocolo

* Semilla 3505. Datos calculados por clave con mezcla entera en bench.cpp. `fixture` prepara filas, `setup` crea el adaptador y, para A, emite IDs reales y construye el esquema. `activate` incluye la adaptación de entradas, inscripción, copias, validación e índices. Sólo una alta medida por proceso. El coste de crear el fixture se conserva aparte. Una activación rechazada sólo se acepta en A si el estado real devuelve limit_exceeded sin cambiar revisión. Ambos deben poder activar después la población sin perfil.
* `off` inscribe sólo residentes. `idle` mantiene perfiles sin operaciones y verifica captura estable. `base`, `medium`, `rich` son 0/0, 4/8 y 12/32 por perfil. `mixed` usa grupos deterministas de 20 residentes, 8 sin perfil, 10 básicos, 1 medio y 1 rico. `edges` y `memory` aíslan una familia. `sweep` deshabilita el índice de A. `age` y `limitA` prueban fronteras. El programa limita el CLI a 1k/10k/30k y usa 128 para el oráculo.
* `local_1pct` y `scatter_10pct` seleccionan el 1 % y el 10 % de **habilitados**, en orden de ID o permutación por semilla. Cada muestra cubre el grupo entero en transacciones consecutivas de hasta 64 cambios. `scatter64` siempre usa 64 destinatarios distintos. Un ajuste ±1 sobre el campo dinámico 10 por destinatario equivale en A a un efecto. Las parejas de muestras revierten los valores para comprobar deriva sin revertir las revisiones. Verificación íntegra contra el input antes y después, más el oráculo por frontera. La selección queda fuera del reloj. No se simulan decisiones, agenda ni causas reales.
* `read64` extrae un escalar, `read_rows64` materializa las filas, `stage64` prepara B sin publicar. Estos pasos preceden al ajuste y pueden calentar caché. `retained64` usa los primeros 64 IDs con captura viva en A, adquisición y liberación fuera del reloj. `adjust_one` mide un ajuste local con reversión fuera de la muestra. `add_*` y `remove_*` añaden y retiran la última entrada del primer propietario con autorización fija del experimento. Cada cambio sustituye la lista completa, en A por cinco o seis efectos. No se borra evidencia de producto. `validate_all` y `reindex` son micropruebas B. En A se paga validación dentro de Core, sin instrumentación invasiva.
* `grow_*` son cohortes sucesivas de hasta cien, con aristas y memoria en **dos publicaciones** por individuo. Mide sustitución y swap del estado esperado, preparación fuera. La última cohorte 10k hacia 30/100 se interrumpe, la columna units expresa el tamaño solicitado. En capacity.csv, perfiles, aristas, episodios, coste A/B y heap corresponden a la entrada inicial. actual_bytes mide la salida final. El caso límite de A se verifica en memoria, sin E/S. En los rechazos, el pico tabulado llega hasta la activación fallida.
* `save_fsync` incluye captura o validación, serialización, apertura, escritura, fsync del archivo y cierre. `read_restore` incluye apertura, lectura y sustitución del estado vivo. Se comprueba igualdad byte a byte fuera del reloj. El nuevo proceso compara bytes y digest lógico. Para age, el nuevo proceso toma las filas de la imagen y contrasta el digest con el primero, que sí mantuvo el modelo esperado durante el crecimiento. El sistema puede servir datos desde caché. No hay fsync del directorio, reemplazo de slot ni prueba de corte eléctrico.
* El oráculo compara con barrido discreto independiente, con y sin índice tipado, ante entradas invertidas y troceos 1/7/64/irregular. La continuación del ensayo es externa. Se exigen filas idénticas y el mismo orden. Las revisiones legítimas dependen del número de transacciones. La igualdad binaria se exige dentro de la misma variante y partición. En LAB0 el contador local sólo representa la revisión del ensayo.
* LAB0 little endian. Magic de cuatro bytes, versión experimental u32, residentes u32, habilitados u32, revisión u64. Por dueño ascendente, ID u64, 16 i16, ocho pares u16/i16 ordenados, dos conteos u16. Cada arista incluye destino, tick y causa u64, contexto u16 y confianza i16. Cada percepción incluye fuente, tick y causa u64, clase u16, valoración i16 y confianza u16. Orden por destino o causa, sin duplicados. FNV-1a u64 final para detectar daños accidentales. Rechazo de prefijos, sufijos, rangos, referencias y versiones incorrectos. Sin autenticación. Nada de este formato reserva una versión del motor.

## Lectura de datos

`samples.csv.gz` incluye calentamientos (sample negativo). R2 usa 8 + 512 en recorridos activos y lecturas, 2 + 32 en ediciones, validación y reconstrucción, 1 + 32 en E/S base y rica a 10k, 1 + 4 en las demás E/S. Las cohortes de crecimiento se miden una vez en secuencia. R1 usa 32 muestras de barrido y ocho en las E/S principales. Cuantiles de rango superior `ceil(n·p)`, sin interpolar. Sólo p50 desde una muestra, p95 desde 30 y p99 desde 100. Con 512, p99 es el sexto mayor. Las parejas y la misma VM introducen dependencia. No son intervalos de confianza. No interpretar un alta o una cohorte como distribución estable. Se conservan máximos y calentamientos sin filtrar colas.

`ns` mide steady_clock y `cpu_ns` CLOCK_PROCESS_CPUTIME_ID alrededor del reloj de pared. No se sustrae la instrumentación. Valores de decenas de ns están cerca del coste del reloj. Throughput agregado en unidades de cada fase por segundo. Para E/S es archivos/s. `calls/requested` miden llamadas y bytes solicitados acumulados a new C++ reemplazable en un único hilo. `live_before/after` y `peak_live` usan malloc_usable_size, incluidos redondeos y capacidad aún sin ocupar, sin cabeceras internas. Memoria retenida es diferencia tras activar. `arena` suma arena y mmap de mallinfo2 y `free` es fordblks, espacio libre observable del asignador. No equivale a pérdida irreversible. No se cuenta toda asignación de libc como new.

R2 lee VmHWM y VmRSS en KiB de /proc/self/status tras parar los relojes. Pico incremental de proceso desde baseline, incluido fixture, copia de entradas, verificaciones y E/S. Las páginas, memoria retenida por glibc y resolución de Linux limitan su precisión. R1 usó ru_maxrss que puede arrastrar el pico previo al exec y falsear deltas pequeños. Se descarta ese delta para decidir. R1 también accedió a IDs contiguos en sweep y dispersos en el control indexado. Usar R2 para ese contraste. Ningún descarte de muestras dentro de cada serie.
