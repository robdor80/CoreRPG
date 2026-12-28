# UD-03.06 · I7-C REV-02 · Memoria física a 10.000 NPC

**La sonda vuelve a cumplir el límite físico con 4,86 MiB de margen.** El peor pico de tres ejecuciones es 251,14 MiB. La restauración con captura aumenta su tiempo en serie y supera 3 s bajo contención. G7 y el banco P42 ampliado siguen pendientes.

[Comparación ordinaria](#serie-ordinaria-y-decisión-técnica-a-limitada-a-la-sonda) · [Picos por operación](#diagnóstico-físico-separado) · [Invariantes](#invariantes-y-regresiones) · [Reproducción](#reproducción) · [CI](#ci-del-candidato-funcional) · [Manifiesto](SHA256SUMS)

## Identidad y alcance

[Mandato](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8113093344) · [Acta REV-01](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8113027891) · [Ratificación I7-B](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8112301874) · [Contrato §§6–7](../../../phases/ud-03-06-i7-contrato.md) · [G6](../../../phases/ud-03-06-i6-g6.md) · [G7](../../../phases/ud-03-06-i7-g7.md) · [Evidencia REV-01](../i7-c/)

| Referencia | Identidad contrastada en robdor80/CoreRPG |
|---|---|
| BASE main | `10bd5018fddcff0311e31c37b7acac0ea463f750` |
| Motor previo | `51d7095f926c5402bfb1f965d08b252c39ca0233` |
| HEAD inicial de ud-03-06-i7 | `bfa9dd55e8ee9d140e21874e58a3245978556d9c` |
| Candidato funcional | [cc5ccdbd264b6e840d5e3d2a980e52f1bf5d5fa3](https://github.com/robdor80/CoreRPG/compare/bfa9dd55e8ee9d140e21874e58a3245978556d9c...cc5ccdbd264b6e840d5e3d2a980e52f1bf5d5fa3) |
| HEAD documental | La [PR #84](https://github.com/robdor80/CoreRPG/pull/84) registra el SHA completo del commit que contiene este expediente, para evitar una autorreferencia. |

Antes de editar se contrastaron la PR abierta en borrador, ramas y SHA de origen. Sin diferencias en src, include, tests y CMakeLists.txt entre el motor anterior y la entrega auditada. Se mantuvo intacto el banco. En [entorno](environment.log) constan los árboles y las huellas de los ejecutables y bibliotecas. El banco anterior coincide con REV-01.

## Atribución y decisiones

La reproducción ordinaria inicial dio 337,18 MiB incrementales. Las [marcas anteriores](base_diag/full.log) y [posteriores](after_diag/full.log) permiten seguir la propiedad de cada generación. Los importes vivos de esta sección son bytes utilizables de asignaciones C++ simultáneas. Las diferencias entre intervalos se solapan y no se suman como ahorros de RSS.

1. **Coexistencia contractual.** El destino sigue publicado mientras se prepara otra raíz. Se mantienen la entrada, la imagen migrada y, cuando corresponde, la captura y la lectura. En TIME18 el reset de la raíz intermedia libera 94.640.456 B antes de la restauración. En TIME19 también se destruye la raíz, pero solo caen 43.484.912 B (251.961.400 → 208.476.488). Queda una referencia local al bloque personal al pasar `b` por copia a `Campaign::attach`. El orden de magnitud diferencial es 48,8 MiB, con estados y sellos distintos. Transferir el puntero deja la liberación a cargo de la raíz. El [ensayo de ese cambio aislado](trial/10000.csv) baja el pico a 298,77 MiB. En el candidato completo el reset libera 85.528.008 B. Se mantiene la restauración independiente antes del intercambio.
2. **Reconstrucción.** En la segunda lectura TIME19 original, entre released19 y decoded se añaden 40,41 MiB netos. De activities a journals se suman 41,14 MiB incluyendo la reproducción de eventos. De receipts a block_check se añaden otros 7,93 MiB. El intervalo organization → rebuilt suma 407.448 B netos y el máximo de ese intervalo queda a unos 8 KiB del final. No se justifica rediseñar organization.cpp. Para la migración síncrona previa de organizaciones se usa el serializador de un solo uso, evitando aplanar otra captura. El máximo vivo hasta la frontera baja de 218.032.352 a 186.800.840 B con el conjunto de cambios.
3. **Capacidad sobrante.** Las entradas de los diarios ocupan 15.097.600 B por reconstrucción. La capacidad conjunta baja de 25.856.000 a 16.742.400 B (8,69 MiB de ahorro). Durante la reproducción privada desde cuatro entradas se crece al menos dos o un cuarto, con tope de profundidad. En ensayos sucesivos de la misma variante [v7](trial/v7/) y [v8](trial/v8/), un cuarto sin mínimo dio 259,99 MiB frente a 251,08 con mínimo dos. La distribución y la reutilización de tamaños por glibc importan. En la identidad del prefijo se cuentan primero registros existentes y después se reservan 11.334.358 B para otros tantos usados, antes 16.777.216 B más el solape al crecer. Hay una pasada adicional. No se reserva desde una longitud de sello sin validar.
4. **Índices repetidos.** Tras reproducir y validar el historial se pueden compartir nodos persistentes de diarios, cuerpos y recibos del mismo linaje. Se exige igualdad de contenido y cardinalidad, incluidos pares ordenados, revisión y resultado de recibos. Ante diferencia se conservan los datos reconstruidos o se construye el índice nuevo. En la segunda lectura, receipts → block_check pasa de crecer a liberar 20.212.312 B netos. No se comparten políticas mutables ni se omite la reconstrucción de reservas y derivados. Solo la reproducción inédita modifica diarios en sitio, las ediciones posteriores copian. Se usa también en restauración de iniciativa y adaptación.
5. **Verificación canónica.** Antes, en check19 había 303.716.088 B vivos. La reserialización elevaba la cifra a 337.477.464 B (321,84 MiB) con otra imagen de 30.797.577 B y temporales. Ahora se valida la estructura todavía separada del bloque. El mismo escritor compara anclas y agenda byte a byte, exige longitud exacta, coteja el prefijo parcheado, los orígenes y el bloque por tramos y verifica ambos CRC. La marca frame de esa comparación da 582.479 B de 582.487 reservados y máximo de intervalo de 210.137.360 B. La autoridad se comprueba de nuevo antes del swap. Se descartó confiar solo en una huella.
6. **Captura.** En TIME19 se congela la estructura y agenda validadas (13.276.973 B en esta frontera) y se retiene el árbol personal inmutable. Se completa la imagen al serializar, incluso tras desaparecer el escritor. Los formatos anteriores conservan la captura convencional. Durante capture19 los bytes vivos crecen 35.103.520 → 13.277.568. Se adelanta trabajo al capturar y se reduce al comparar. Sigue siendo necesario producir imágenes completas para el cliente.
7. **Asignador y residuo.** En frame original de verificación TIME19, glibc declara 343.220.416 B en uso. Al acabar la activación quedan 99.938.656 B en uso y 251.739.808 B libres en arenas frente a 96.988.704 B libres en el candidato. La RSS puede mantenerse alta después de destruir los objetos. Esta retención explica parte de la meseta. No se ha demostrado una fuga ni se atribuye toda página a un objeto concreto. Quedan sin desglosar fragmentación, metadatos, cachés, pila, bibliotecas y residencia de páginas. No se fuerza trim, se cambia de asignador ni se reduce la historia.

## Serie ordinaria y decisión técnica A limitada a la sonda

**Peor candidato 251,14 MiB incrementales, margen 4,86 MiB (1,90 % del techo).** Respecto a REV-01 (337,35) se recuperan 86,21 MiB, el 25,56 %. Frente a la reproducción en serie before3 (337,14) son 86,00 MiB, el 25,51 %. El máximo original se alcanza en la zona de activación TIME19 y queda una meseta. El nuevo máximo llega al comparar con la captura retenida. Se propone continuar con el banco ampliado únicamente tras el dictamen independiente y una orden expresa. G7 sigue bloqueado para certificación. Los 100 casos nuevos de P42 pueden agotar el margen por historia adicional, divergencia de generaciones o cambios de capacidad. No se ha estimado su coste ni medido su cabida.

[CSV resumido](ordinary.csv) · [Recálculo](oracles.log). El [oráculo original](../../../../benchmarks/psychology/p42_report.py) toma el mayor valor entre RSS actual de statm y ru_maxrss acumulado de getrusage a lo largo de todas las filas, menos la RSS inicial. Se conservan ambas lecturas incluso si difieren por granularidad o momento de muestreo. C07 mantiene 262.144 KiB. Cada ejecución comienza en un proceso nuevo.

| Serie | Pico KiB | Pico MiB | Entorno de ejecución |
|---|---:|---:|---|
| [before](before/) | 345268 | 337,18 | Reproducción inicial, actividad compartida parcial |
| [before2](before2/) | 345452 | 337,36 | Concurrente |
| [before3](before3/) | 345236 | 337,14 | Serie |
| [after1](after1/) | 257168 | 251,14 | Concurrente |
| [after2](after2/) | 257024 | 251,00 | Serie |
| [after3](after3/) | 256992 | 250,97 | Serie |

Comparación en serie en orden before3 → after2 → after3. Cada columna contiene esos tres valores. RSS al salir y máximo hasta entonces en MiB incrementales. Duración de pared en ms. La frontera recoge todo el trabajo previo al activar. No se asigna su máximo al último avance.

| Operación | RSS al salir | Máximo acumulado | Duración |
|---|---|---|---|
| Frontera TIME17 | 203,09 / 190,04 / 190,01 | 225,27 / 214,93 / 214,95 | — |
| Activar TIME18 | 203,09 / 190,04 / 190,01 | 261,63 / 248,61 / 248,56 | 2312,9 / 2313,3 / 2249,0 |
| Activar TIME19 | 337,13 / 179,70 / 179,67 | 337,13 / 248,99 / 248,94 | 3368,1 / 3152,0 / 3259,6 |
| Guardado durable | 337,14 / 208,96 / 208,93 | 337,14 / 248,99 / 248,94 | 498,8 / 332,6 / 357,4 |
| Restaurar sobre raíz | 337,14 / 219,78 / 219,75 | 337,14 / 248,99 / 248,94 | 1148,3 / 1086,9 / 1126,3 |
| Capturar | 337,14 / 221,63 / 221,60 | 337,14 / 248,99 / 248,94 | 33,2 / 133,0 / 162,3 |
| Restaurar con captura | 337,14 / 232,44 / 232,41 | 337,14 / 248,99 / 248,94 | 1048,6 / 1192,9 / 1358,5 |
| Comparar | 337,14 / 251,00 / 250,97 | 337,14 / 251,00 / 250,97 | 999,4 / 962,8 / 1078,1 |

El coste temporal sí cambia. Las siete operaciones suman 9,41 / 9,17 / 9,59 s. Suben captura y segunda restauración. El guardado incluye escritura, vaciado y sincronización. La lectura admite caché del SO. Bajo contención (compilación y otras sondas), before2 dio 3919,0 y 3994,5 ms de restauración y after1 **3700,3 y 4079,9 ms**, ambos por encima de 3000 ms. El candidato consumió 1227,2 y 1341,5 ms de CPU y guardó en 1101,0 ms de pared. Los contadores del cgroup registran incrementos de throttled_usec de 190.870.266 y 149.581.555 en las dos ejecuciones concurrentes completas, cero en las tres en serie. Son contadores compartidos. No se deduce causalidad exclusiva ni se certifica el p95 de durabilidad, que requiere calentamiento y 30 pares por serie. Tampoco se certifican percentiles de avance.

## Diagnóstico físico separado

[Intervalos](diagnostic.csv) · [Original](base_diag/) · [Candidato](after_diag/). Valores en MiB antes → después. Pico de RSS muestreado menos base del proceso, subida respecto al inicio local, RSS absoluta al terminar, memoria privada absoluta al terminar y máximo vivo del intervalo. Se incluye el espacio ya residente al arrancar cada operación. La columna de subida sola omitiría coexistencias. Se conservan también HWM de proceso, tamaños vivos finales y arenas en el CSV.

| Intervalo | Pico − base | Pico − inicio | RSS final | Privada final | Vivo máximo |
|---|---|---|---|---|---|
| Completa · activar 18 | 262,05 → 248,93 | 58,75 → 58,75 | 205,36 → 192,30 | 203,75 → 190,73 | 233,72 → 225,00 |
| Completa · activar 19 | 337,36 → 249,28 | 134,05 → 59,10 | 339,41 → 181,97 | 337,80 → 180,41 | 321,84 → 224,26 |
| Completa · guardar | 337,36 → 209,11 | <0,01 → 29,25 | 339,42 → 211,22 | 337,80 → 209,65 | 124,06 → 113,97 |
| Completa · restaurar | 337,36 → 219,92 | 0 → 10,81 | 339,42 → 222,03 | 337,80 → 220,46 | 244,41 → 185,02 |
| Completa · capturar | 337,36 → 221,77 | 0 → 1,85 | 339,42 → 223,88 | 337,80 → 222,31 | 154,87 → 126,53 |
| Completa · restaurar con captura | 337,36 → 232,58 | 0 → 10,81 | 339,42 → 234,69 | 337,80 → 233,12 | 278,05 → 197,86 |
| Completa · comparar | 337,36 → 251,14 | 0 → 18,56 | 339,42 → 253,25 | 337,80 → 251,68 | 246,19 → 166,17 |
| Aislada · activar 18 | 254,08 → 236,67 | 129,04 → 120,32 | 228,07 → 210,84 | 226,48 → 209,29 | 242,34 → 224,93 |
| Aislada · activar 19 | 335,11 → 236,61 | 210,10 → 120,36 | 338,50 → 240,16 | 336,91 → 238,61 | 321,37 → 225,19 |
| Aislada · restaurar en vacío | 161,37 → 122,07 | 131,93 → 92,63 | 135,29 → 125,59 | 133,70 → 124,05 | 152,69 → 117,30 |
| Aislada · con raíz | 255,68 → 199,67 | 123,79 → 77,51 | 259,11 → 203,08 | 257,52 → 201,54 | 243,67 → 185,72 |
| Aislada · con raíz y captura | 289,57 → 212,33 | 129,57 → 75,98 | 292,89 → 215,71 | 291,31 → 214,16 | 276,98 → 198,39 |
| Aislada · serializar | 161,34 → 153,00 | 29,37 → 30,89 | 164,82 → 127,18 | 163,23 → 125,64 | 152,69 → 143,97 |

Al final de la completa, con imagen y captura aún vivas, los objetos medidos pasan de 204,15 a 136,80 MiB. En serialización aislada se conserva la entrada y se libera la salida tras compararla. La subida local aumenta 1,52 MiB pese a la caída del pico total. En la completa una subida nula en la versión anterior es compatible con reutilizar páginas residentes. El tráfico solicitado por la activación TIME19 ordinaria baja de 783.896.277 a 707.300.915 B y por restauración de 358.999.359 a 300.974.790 B. Cada suma cuenta también asignaciones ya liberadas.

### Método, resolución y coste

La sonda ordinaria conserva el código, el asignador glibc y la línea base de REV-01. En ejecutables separados, [instrument.py](instrument.py) genera copias instrumentadas del banco y dos unidades del motor. El observador [sample.py](sample.py) lee statm desde otro proceso con pausa de 1 ms. Cada .rss usa nanosegundos monotónicos y KiB. Se toman máximos entre muestras y marcas del intervalo, sin trasladar el HWM anterior. El planificador puede ocultar picos breves. En los intervalos publicados el mayor hueco fue de 85,22 ms y en las operaciones de las sondas completas de 51,84 ms. Los máximos de asignaciones se actualizan en cada new observado.

[trace.hpp](trace.hpp) registra TRACE en este orden tras el literal inicial.

```text
ns_monotónico,marca,rss_statm_KiB,ru_maxrss_KiB,rss_rollup_KiB,privada_KiB,
vivo_B,máximo_vivo_desde_marca_previa_B,glibc_en_uso_B,libre_arena_B,
mmap_glibc_B,solicitado_acumulado_B,tamaño_B,capacidad_B
```

Privada suma Private_Clean y Private_Dirty de smaps_rollup en cada marca. El máximo vivo parte del valor aún vivo en la marca anterior. Se usa malloc_usable_size en las rutas new/delete del banco, sin cabeceras añadidas. Incluye redondeo y capacidad sobrante, excluye rutas ajenas a ese contador. En mallinfo2 se suman uordblks y hblkhd para estimar uso y se separa fordblks. No equivalen a páginas físicas ni a tamaños lógicos. El observador añade consultas de proc, contadores, registro, una tabla de 10.001 enteros de 64 bits, volcados y verificaciones. Por ejemplo, la activación TIME19 instrumentada solicita 270.336 B y 262.144 B adicionales respectivamente (8.192 B por marca interna). Los picos muestreados de las completas instrumentadas, 345.460 y 257.168 KiB, difieren en +192 y 0 KiB frente a before y after1. La diferencia incluye variación entre procesos. Los tiempos de esos binarios quedan fuera de la comparación ordinaria.

Las [pruebas aisladas](isolated.hpp) parten en procesos distintos con la política original, la autoridad de prueba reconstruida y el sello generado localmente. Base en fixture antes de cargar la imagen. Se mide desde la marca de operación, una vez preparada la entrada y, en su caso, la raíz previa y captura. stable precede a la comprobación independiente de igualdad exacta. Los ficheros auxiliares de la prueba usan la misma ABI y se regeneran localmente, sin introducir un formato público ni aceptar sellos externos. Para activaciones se restaura antes la frontera de entrada. En la completa la serialización de origen está dentro del intervalo de activación. Los casos aislados sirven para atribución y no sustituyen la carga histórica de C07.

## Invariantes y regresiones

| Alcance | Evidencia y resultado |
|---|---|
| Carga activa y determinismo | Semilla 3505, tick 1.000.006, corte 82.149. Las seis series igualan las 7.319 filas lógicas y el log íntegro de REV-01. Los 100 grupos I6 conservan estado individual y carga concurrente con 24 unidades reservadas, 100 envíos en tránsito y 128 pendientes. Se mantienen identificadores, orden, RNG y contenido de imágenes. [Oráculos](oracles.log) |
| SAVE12 y migraciones optativas | TIME17/18/19 miden 30.797.477 / 30.797.495 / 30.797.577 B. Igualdad byte a byte entre versiones en tres volcados (cmp) y comprobación exacta de raíz y captura. [SHA previos](base_diag-images.sha256) y [actuales](after_diag-images.sha256). Archivo máximo 29,37 MiB frente a 128. |
| D05 | Máximos idénticos en B, tipado 28.587.117 de 67.108.864, agenda 13.795.986 de 67.108.864, orígenes 5.018 de 33.554.432 y raíz 95.999.703 de 268.435.456. Se conserva la reserva vital de 108 B por individuo, 1.080.000 B para 10.000. La fuente auténtica sigue diferida a UD-03.07. |
| Release Core-only Linux | [800 PASS, 0 FAIL, 0 SKIP](candidate/ctest.log). Respecto a las 799 anteriores se añade Time19.RetainedFrameSurvivesRollbackReplacementAndWriterDestruction. Prueba rechazo de corrupción sin reemplazar la raíz, restauración repetida, copia con almacenamiento reutilizado, destrucción del escritor y reapertura independiente. Los [avisos de compilación](candidate/build.log) se conservan. |
| Procesos, autoridad histórica y contemporánea | [439/439 TIME18](candidate/recovery-process-sha256.log), [837/837 TIME19](candidate/time19-process-sha256.log) y [13/13 H01/H02](candidate/time19-authority-process-sha256.log) con los manifiestos ratificados. Lectura y escritura en procesos independientes. El conjunto incluye revocación, consentimiento y privacidad. |
| H1, compatibilidad y C08 | [33 vectores](h1/compatibility.log), CRC, reserva y lector histórico. [Cortes](h1/all-cuts.csv) de edición y restauración hasta 62 y 661, conservación de captura, reintento y 21 filas C08 de ocho ramas. [Oráculo independiente](h1/oracle.log) sobre 793 prefijos incluidos ACK, 4.258 cortes de asignación y 6.344 casos de publicación en 11 escenarios. Se verifican créditos, recibos, votos e intervalos. |
| Reserva documental P35 | Se mantiene [el alcance de G6](../../../phases/ud-03-06-i6-g6.md#rev-03--revocación-del-permiso-de-ensayo-p35). Pasa RevokedTrialPermitRejectsAdmittedCheckpointWithoutScienceOrConsumption, con liberación de reserva sin consumo ni ciencia. |
| ABI y HOST | Se mantienen firmas públicas y los dos punteros compartidos de Snapshot. Cambia el tipo privado apuntado por el primero. [Consumidor GCC con cabeceras anteriores](h1/consumer.csv) enlazado con la nueva biblioteca reproduce [writer.csv](h1/writer.csv). Es una comprobación focal de interoperabilidad. No cubre todas las ABI. Sin cambios de HOST, pins ni dependencias. |

El [primer cotejo de writer.csv](candidate/initial-writer-order.log) detectó distinto orden de enumeración de directorio. Se comparan todas las filas ordenadas con LC_ALL=C, preservando multiplicidad, y cada campo por clave de imagen en el oráculo. Se conserva el CSV original. No se ordena ni modifica ninguna imagen, agenda o secuencia del motor.

## Reproducción

Desde la raíz de la PR, con Bash, Linux x86-64, GCC 14.2, glibc 2.41, CMake 3.31.6, Python 3.12 y GoogleTest en el commit de [environment.log](environment.log). La ruta por defecto para GoogleTest es build/dev/_deps/googletest-src. Puede indicarse otra mediante GOOGLETEST_SOURCE_DIR absoluto. Cloud expone tres CPU lógicas, cuota de dos CPU y límite de 8 GiB. Se conservan los contadores de cada corrida en before.cpu y after.cpu.

```bash
d=docs/evidence/ud-03-06-i7/i7-c-rev02
(cd "$d" && sha256sum -c SHA256SUMS)
bash "$d/commands.sh" /tmp/corerpg-rev02-nuevo
```

[commands.sh](commands.sh) crea dos exportaciones de solo lectura respecto a Git en un destino nuevo, compila Release Core-only y ejecuta en serie para facilitar la repetición. En la investigación se reutilizó el árbol CMake incremental, con la biblioteca inicial conservada y el banco de before3 reenlazado con huella idéntica. La receta evita reproducir contención accidental. No presupone los mismos tiempos ni distribución de páginas. Para recalcular desde los datos publicados sin compilar ni escribir sobre ellos se puede usar lo siguiente.

```bash
tmp=$(mktemp -d)
cp -R "$d/." "$tmp/"
python3 -B "$d/report.py" "$tmp" >"$tmp/oracles.log"
for f in ordinary.csv diagnostic.csv oracles.log; do cmp "$tmp/$f" "$d/$f"; done
```

Ensayos opcionales fuera del árbol de trabajo. Para reproducir trial, en la exportación de bfa9dd55e8ee9d140e21874e58a3245978556d9c sustituir únicamente `Campaign::attach(root, b);` por `Campaign::attach(root, std::move(b));` en src/bond_campaign.cpp. Para v7 o v8 aplicar en una exportación limpia del SHA funcional el correspondiente `git apply --unidiff-zero /ruta/absoluta/from-functional.patch`. Recompilar el objetivo corerpg_psychology_benchmark y usar probe.sh como en commands.sh. Estos parches reconstruyen prototipos descartados, nunca deben aplicarse al motor entregado. En la investigación se enlazaron los objetos modificados antes de la biblioteca inicial. Ningún ensayo exploratorio se cuenta en las tres repeticiones del candidato.

## CI del candidato funcional

[Push 52092090409](https://github.com/robdor80/CoreRPG/actions/runs/52092090409) y [PR 52092093896](https://github.com/robdor80/CoreRPG/actions/runs/52092093896) completados, 6/6 trabajos correctos en cada evento. [Extractos CTest con enlaces por trabajo](ci.log). Funcional `cc5ccdbd264b6e840d5e3d2a980e52f1bf5d5fa3`. La referencia temporal de integración `d3bed0aae020aaf215e37fdfb3598db79a097bd9` comparte el árbol `121b1aaf5cf206a865a6d482932c51387544d73a` con el candidato. El HEAD de documentación y su estado se consignan por separado en la PR.

| Configuración | Rama PASS / SKIP | PR PASS / SKIP |
|---|---:|---:|
| Linux GCC | 921 / 0 | 921 / 0 |
| Windows MSVC | 920 / 1 | 920 / 1 |
| Core-only Release Linux GCC | 800 / 0 | 800 / 0 |
| Core-only Release Windows MSVC | 800 / 0 | 800 / 0 |
| Linux Core ASan + UBSan | 800 / 0 | 800 / 0 |
| Linux ContentJson con pack externo ASan + UBSan | 921 / 0 | 921 / 0 |

El SKIP histórico corresponde a ContentPackLoaderFilesystemTest.ReportsUnreadableManifestWhenPlatformEnforcesIt. [Smoke G5 Windows](https://github.com/robdor80/CoreRPG/actions/runs/52092093898) correcto. Flujos de evidencia [I5](https://github.com/robdor80/CoreRPG/actions/runs/52092093922) e [I6](https://github.com/robdor80/CoreRPG/actions/runs/52092093883) omitidos. La integración sintética no implica fusión. No se repitieron R5 ni fases ratificadas. R1/R3 ampliados y R4 integrado siguen NOT_RUN. Parada tras publicación y solicitud focal conforme al [PGAD](https://github.com/robdor80/Videojuego_StarTrek/blob/main/proyecto/docs/PROTOCOLO_GENERAL_AUDITORIA_DOT.md).
