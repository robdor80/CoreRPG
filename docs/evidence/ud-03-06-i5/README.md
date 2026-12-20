# Evidencia UD-03.06 I5

El candidato funcional es `382ed5fcd787b266d4f72390a1bef97f6b90abb0`. Las carpetas `cloud` y `actions` conservan las series crudas R1/R3, los oráculos recalculados, la salida de pruebas focales, los cargos máximos y el compilador. `artifact-SHA256SUMS` corresponde a los archivos originales del ZIP de Actions. `SHA256SUMS` verifica los archivos publicados en este directorio. [Expediente G5](../../phases/ud-03-06-i5-g5.md) · [Artefacto original](https://github.com/robdor80/CoreRPG/actions/runs/49881423746/artifacts/17039470529)

Para verificar la copia de la PR, ejecutar `sha256sum -c SHA256SUMS` desde este directorio. Para recalcular resultados de una carpeta, descomprimir sus cuatro archivos de series conservando nombres `1000.csv`, `10000.csv`, `1000.log` y `10000.log`, y usar los tres oráculos del expediente. Las huellas de estado se publican en los logs de cada escala. Los máximos de cuotas se calculan sobre cada serie completa, sumando `typed_core + block + reserved + 8` para la sección tipada y tomando los máximos de `agenda_charge`, `origins` y `root_charge` por separado.

La sonda R5 conserva el código funcional y añade trazas al ejecutable del banco mediante `r5-probe.diff`. Después de la compilación Release del expediente, se puede reproducir desde la raíz con los siguientes comandos. El proceso devuelve 134 en la comprobación diagnóstica de selección.

```sh
patch -o build/i5/benchmark-probe.cpp benchmarks/psychology/benchmark.cpp \
  < docs/evidence/ud-03-06-i5/r5/r5-probe.diff
g++ -O3 -DNDEBUG -std=gnu++20 "-DCORERPG_SOURCE_DIR=\"$PWD\"" \
  -Iinclude -Ibenchmarks/psychology build/i5/benchmark-probe.cpp build/i5/libCoreRPG.a \
  -o build/i5/benchmark-probe
ulimit -c 0
build/i5/benchmark-probe 30000 i5-active > 30000.csv 2> 30000.log
```
