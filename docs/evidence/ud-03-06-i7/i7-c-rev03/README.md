# UD-03.06 I7-C REV-03 · Sonda ampliada P42

**Dictamen técnico propuesto: G7 BLOQUEADO.** A 10.000 NPC, TIME19 elevó el pico físico incremental a **274,05 MiB**, **18,05 MiB por encima** de C07. El banco contractual de 30+30 pares por escala y R4 integrado quedan `NOT_RUN`. El oráculo verificó **88/100** desenlaces en el drenaje corto. En doce casos sociales persistió la identidad del proyecto, pero la traza no acredita acuerdo, rechazo ni vencimiento individual. Control Maestro conserva la ratificación.

[Autorización](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8118325761) · [Ratificación focal REV-02](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8118292166) · [Contrato §§6–7](../../../phases/ud-03-06-i7-contrato.md) · [Matriz G7](../../../phases/ud-03-06-i7-g7.md) · [PR #84 y CI del HEAD publicado](https://github.com/robdor80/CoreRPG/pull/84)

| Identidad | Revisión |
|---|---|
| BASE `main` | `10bd5018fddcff0311e31c37b7acac0ea463f750` |
| HEAD de partida `ud-03-06-i7` | `d414a2c30ada0610d4ecc2d334299a806ef2eb66` |
| SHA funcional ratificado | `cc5ccdbd264b6e840d5e3d2a980e52f1bf5d5fa3` |
| HEAD final | La descripción de la PR registra el SHA completo y sus ejecuciones de CI. Este expediente se incorpora a ese commit. |

El delta incorpora un perfil de banco y un oráculo independiente. Los árboles `src`, `include`, `tests` y la configuración CMake coinciden con el SHA funcional. La sonda usa compilación Release Core-only y la semilla 3505. Se conservan las cuatro olas 10/25/50/100 %, los arranques de 84.259 episodios, 41.250 valoraciones, 19.999 objetivos, 10.000 cuerpos y 10.001 anclas de R3, y las cargas del banco histórico antes de añadir P42. La traza registra 50 sesiones organizativas, 1.000 plazas y la última ola de 5.000 participantes con trabajo pendiente tras los otros 5.000. El conductor conserva la programación de las 500 sesiones y las cargas de producción, logística e iniciativa. El contraste histórico de 54.500 decisiones, selección, designación y formación I3B permanece en G6. La sonda llega a la frontera activa y drena P42. La acreditación contractual de todos los cierres I4/I5/I6 sigue pendiente. [G6](../../../phases/ud-03-06-i6-g6.md) · [CSV R3](probe/10000.csv) · [Log R3](probe/10000.log)

## C07 y D05 en la comprobación corta

La activación TIME18 se hace antes de admitir las circunstancias iniciales nuevas, para que las recuperaciones tengan un prefijo TIME18 legítimo. TIME19 se activa sobre copia en la frontera activa `1000006`. El pico es el máximo de RSS actual muestreada y `ru_maxrss`, menos la RSS inicial. Se guardó la imagen TIME19, se reabrió sobre una raíz viva, se retuvo una captura para la segunda reapertura y se compararon exactamente los bytes vivos y congelados. El fichero de guardado admite caché del SO en ambas lecturas.

| Operación a 10.000 NPC | Pared ms | RSS al salir KiB | Pico incremental KiB | Bytes solicitados durante la operación |
|---|---:|---:|---:|---:|
| Activar TIME18 | 2.469,716 | 221.984 | 249.588 | 623.247.175 |
| Admitir 100 casos P42 | 69,736 | 221.984 | 249.588 | 84.442.032 |
| Activar TIME19 | 3.571,466 | 250.920 | **280.632** | 715.932.906 |
| Guardar durable TIME19 | 363,589 | 250.936 | 280.632 | 38.249.098 |
| Reabrir sobre raíz viva | 1.150,998 | 250.936 | 280.632 | 304.585.314 |
| Retener captura | 147,454 | 250.936 | 280.632 | 20.712.121 |
| Reabrir con raíz y captura | 1.256,205 | 250.936 | 280.632 | 304.585.314 |
| Comparar imágenes | 893,303 | 264.528 | 280.632 | 38.249.098 |

Línea base de 2.096 KiB, máximo de proceso de 282.728 KiB y techo incremental de 262.144 KiB. La RSS muestreada también rebasa el techo al comparar imágenes, con 262.432 KiB incrementales, y llega a 262.652 KiB incrementales durante la comprobación C08. El máximo de la sonda de 1.000 NPC es 69.504 KiB incrementales. Las solicitudes al asignador son tráfico bruto. El CSV conserva asimismo los bytes en uso que devuelve `mallinfo2` y el tiempo de CPU. **SKIP** de memoria privada de proceso en este colector Linux. REV-02 conserva sus mediciones privadas diagnósticas. El contador de throttling del cgroup se mantuvo estable en ambas sondas. [Recálculo](oracles.log) · [CPU antes](probe/10000.before.cpu) · [CPU después](probe/10000.after.cpu) · [Entorno](environment.log)

| Medida observada | Límite | 1.000 NPC | 10.000 NPC | Sonda |
|---|---:|---:|---:|---|
| C07 archivo | 128 MiB | 8.560.568 B | 31.152.514 B | PASS |
| D05 tipado | 64 MiB | 6.874.963 B | 28.593.202 B | PASS |
| D05 agenda | 64 MiB | 2.885.371 B | 14.552.624 B | PASS |
| D05 orígenes | 32 MiB | 5.018 B | 5.018 B | PASS |
| D05 raíz técnica | 256 MiB | 74.082.789 B | 96.020.008 B | PASS |

El archivo de guardado se escribe, se vacía con `fflush` y se sincroniza con `fsync`. Las dos restauraciones incluyen lectura. El contador de tiempo incluye la reconstrucción dentro de Time19 y el banco R2 la mide por separado. Ambos tiempos aislados de restauración TIME19 quedan bajo 3.000 ms. Los p95 contractuales de guardado y restauración están `NOT_RUN`. El recálculo publica p50/p95/p99 y máximos descriptivos de los avances ordinarios, activos y agregados por rango superior. Incluye remates y continuaciones registrados por el banco. La separación contractual de esos tipos de trabajo queda pendiente. El agregado R3 da 0,175/0,512/1,160 ms y máximo de 9,906 ms. El R2 de control histórico conserva sus 30 muestras válidas, con p95 0,817 ms de avance, 278,623 ms de guardado, 568,852 ms de restauración y 266,454 ms de reconstrucción. [Recálculo](oracles.log)

## Casos, reaperturas y alcance

- **PASS de equivalencia de frontera.** El oráculo verifica cada uno de los 10/100 casos antes y después de ambas reaperturas, además de los 10/100 grupos I6. En R3 se conservan 24 unidades reservadas en producción, 100 envíos en curso con 6 unidades por envío, formación pendiente y 268 pendientes en total. Las parejas de P42 conservan sus saldos conjuntos y el suministro pasa de 200.000 a 200.010 unidades en R3. [Trazas 1.000](1000-cases.csv) · [Trazas 10.000](10000-cases.csv)
- **PASS de 10/10 y 88/100 desenlaces.** Las interrupciones retienen el cursor y recuperan trabajo, cuidado y ocio. El recuerdo acreditado cambia el método elegido. El suministro desbloquea la reanudación tras la entrega. Los relevos dan créditos al titular y al suplente según los checkpoints confirmados. La falta de cobertura termina en abandono con un solo checkpoint confirmado. El máximo verificado de espera entre suspensión y reanudación o abandono es 37 ticks. En los ocho desenlaces sociales acreditados a 10.000 hay cuatro acuerdos y cuatro rechazos. [Resultados 1.000](1000-outcomes.csv) · [Resultados 10.000](10000-outcomes.csv)
- **FAIL de acreditación de los doce desenlaces sociales restantes.** Los grupos 4–9 conservan el proyecto en los cortes y el banco llega a `1000120` con la cola vacía. La evidencia de esos casos carece de oferta, voto, intervalo y cierre individual verificable. La comprobación funcional del oráculo exige el desenlace bilateral configurado por las condiciones iniciales de cada pareja. Está pendiente distinguir vencimiento legítimo, pérdida de oportunidad bajo contención y cobertura insuficiente de la traza. La causa queda abierta. [Eventos y recibos](probe/10000.log) · [Oráculo](../../../../benchmarks/psychology/p42_viability.py)
- **PASS C08 focal.** Ambas reaperturas preservan los casos y la imagen canónica, incluida la captura anterior retenida. La imagen truncada devuelve `checksum_mismatch` y la huella de la raíz publicada se conserva. Los 4.258 cortes de asignación, 6.344 casos de publicación, huellas históricas 439/837/13 y regresión Release Core-only 800/800 se reutilizan del mismo motor ratificado. La reverificación de C08 en series P42 completas y el contraste de independencia del observador durante continuaciones a escala quedan `NOT_RUN`. Las consultas privadas focales pasan en la sonda. [REV-02](../i7-c-rev02/README.md) · [Log R3](probe/10000.log)

## Elevación y reproducción

La diferencia observada entre las sondas ampliada e histórica de REV-02 es 22,91 MiB de pico. La activación TIME18 ocurre en otra frontera y el historial vivo incorpora las contingencias. Esa diferencia no aísla el coste de los 100 casos. Una autorización posterior puede contrastar el mismo prefijo por etapas para separar retención del asignador, raíces durante la activación TIME19 y memoria de las imágenes en coexistencia. Si ese contraste confirma duplicación transitoria, comparar reutilización de búferes y reducción de vidas útiles temporales con las pruebas de publicación atómica, captura y equivalencia exacta. Para la incidencia social, reproducir el mismo prefijo con distintos tamaños de lote sin cambiar las circunstancias y verificar las oportunidades y cierres alrededor del tick 1.000.011. La evidencia y el mandato se elevan a Control Maestro antes de abrir otra investigación.

Desde la raíz del checkout, con Bash, GCC 14.2, glibc 2.41, CMake 3.31.6, Python 3.12 y GoogleTest en el SHA de `environment.log`. Usar instancias secuenciales sin compilaciones concurrentes. `w` es un directorio de trabajo nuevo fuera del checkout. `gtest` apunta al checkout de GoogleTest.

```bash
d=docs/evidence/ud-03-06-i7/i7-c-rev03
cmake -S . -B "$w/build" -DBUILD_TESTING=ON -DCORERPG_BUILD_CONTENT_JSON=OFF \
  -DCORERPG_BUILD_PSYCHOLOGY_BENCHMARK=ON -DCMAKE_BUILD_TYPE=Release \
  -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST="$gtest"
cmake --build "$w/build" --parallel 2 --target corerpg_psychology_benchmark
bash "$d/run.sh" "$w/build" "$w/evidence/probe" viability 1000
bash "$d/run.sh" "$w/build" "$w/evidence/probe" viability 10000
bash "$d/run.sh" "$w/build" "$w/evidence/r0" reference
bash "$d/run.sh" "$w/build" "$w/evidence/r2" control
bash "$d/recalculate.sh" "$w/evidence" "$w/audit"
(cd "$d" && sha256sum -c SHA256SUMS)
```

Para recalcular únicamente los crudos publicados, ejecutar `bash "$d/recalculate.sh" "$d" "$w/audit"`. El oráculo ampliado devuelve 2 por exceso C07 en R3, 4 por desenlaces fallidos o 6 por ambos. Las iteraciones previas del fixture a 1.000 NPC empleaban versiones distintas del banco. Se conservan todas las muestras de las sondas publicadas del banco definitivo. [SHA256SUMS](SHA256SUMS) · [Configuración](configure.log) · [Compilación](bank-build.log)
