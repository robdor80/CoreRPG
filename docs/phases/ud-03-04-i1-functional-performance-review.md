# UD-03.04-I1 — Revisión funcional y rendimiento

## A-I1-01 · Coherencia de la agenda

La base auditada, `85424111ef626f514fa8df3e7b54dbee0c5bcfd0`, aceptaba un recibo `pending` dentro del registro terminal si el resto de la estructura, incluida la frontera, era coherente. La validación posterior usaba el estado del recibo para decidir si debía comprobarlo como terminal. Al restaurar, el registro quedaba fuera del heap y el trabajo nunca se ejecutaba.

El candidato funcional `c2c42d6907a0803cdbf7222ebad8f226cd486483` comprueba la pertenencia al registro antes de validar las causas y la secuencia de revisiones. El snapshot mal clasificado y su versión CRPGTIME v4 con CRC válido devuelven `invalid_timeline` al validar, serializar, deserializar, restaurar y cargar. Los destinos preexistentes conservan sus bytes canónicos después de cada intento. Una segunda prueba comprueba que la validación rechaza un recibo terminal en pendientes, una frontera que invade la cola y un rechazo causal que sólo tiene una asociación informativa. También comprueba la validez de un prefijo correcto a mitad de un empate. [Reproducción anterior al arreglo](evidence/ud-03-04-i1/review/agenda-before.log)

La suite GCC Debug con ContentJson y el pack externo fijado por CI obtuvo **641/641**. Incluye los dos nuevos casos, los goldens, los procesos independientes legacy y tipado, el estrés de 100.000 terminales y los fallos de asignación. Los 30 archivos del manifiesto de evidencia original pasaron `sha256sum -c`. [JUnit](evidence/ud-03-04-i1/review/gcc-debug-junit.xml.gz) · [Log de CTest](evidence/ud-03-04-i1/review/gcc-debug-ctest.log.gz) · [Evidencia original](evidence/ud-03-04-i1/cloud/SHA256SUMS)

GitHub Actions obtuvo **12/12 jobs** para el candidato funcional entre `pull_request` y `push`. La matriz cubre GCC, MSVC, Core-only Release en ambos sistemas, Core-only con ASan y UBSan, y ContentJson con pack externo y sanitizadores. El job Windows con ContentJson de la PR conservó el skip histórico de `ReportsUnreadableManifestWhenPlatformEnforcesIt`. [Run PR](https://github.com/robdor80/CoreRPG/actions/runs/47500013203) · [Run push](https://github.com/robdor80/CoreRPG/actions/runs/47500009691) · [Detalle de jobs](evidence/ud-03-04-i1/review/ci-functional.json)

## R-I1-01 · Método

Se compara el HEAD auditado con el candidato funcional mediante `TypedState::apply`. El fixture usa el perfil de las pruebas compuestas, con 1.000, 10.000 o 30.000 entidades inscritas y una entidad legacy adicional. Se alterna una transferencia de magnitud 1 sobre el mismo par o se alterna un ajuste escalar de magnitud 1 en una entidad. Ambos casos declaran una dependencia de lectura. El control adicional de 10.000 transfiere entre el mismo par con 9.999 relaciones cargadas. Cada lote ejecuta 64 transacciones independientes con revisión y resultado propios. Se abre un stream RNG al inicio y se verifica su estado final.

Se tomaron dos pases de 16 lotes medidos por caso, con cuatro lotes de calentamiento por pase y un proceso nuevo por variante. El orden base/candidato se invirtió en el segundo pase y también se invirtió el orden de los casos. Se utilizó un único CPU lógico de Codex Cloud. Las duraciones globales se toman de binarios Release sin instrumentación. Un tercer binario añade marcas y contabiliza llamadas a `new` durante las fases del candidato en una copia de fuentes desechable.

Tras los lotes se mide una operación de persistencia en memoria por muestra, con la agenda extendida vacía. La configuración de agenda y su reserva de streams forman parte del archivo. Cada ronda compara los bytes tras cargar. Se registran hashes de la traza de aceptación y revisiones y del archivo final entre variantes y pases. El tiempo de `serialize` incluye sus propias comprobaciones y el de `restore_typed` incluye las suyas. Los tiempos se informan por llamada. El tiempo de asignación es un subconjunto del tiempo de su fase. Los bytes solicitados al allocator miden el tráfico acumulado de asignación por lote.

## R-I1-01 · Resultados

### Tiempo de aplicación

Cada celda de tiempo muestra p50, p95 y p99 en ms por lote de 64. Se usa el rango más próximo para p95 y p99. Con 32 muestras, p99 coincide con el máximo observado.

| Inscritas | Operación | Base p50 / p95 / p99 | Candidato p50 / p95 / p99 |
|---:|---|---:|---:|
| 1.000 | Transferencia | 10,67 / 11,66 / 11,78 | 10,71 / 11,53 / 23,12 |
| 1.000 | Ajuste | 10,63 / 11,59 / 11,75 | 10,48 / 11,47 / 11,56 |
| 10.000 | Transferencia | 135,52 / 145,25 / 192,15 | 136,47 / 170,14 / 203,96 |
| 10.000 | Ajuste | 135,19 / 184,13 / 205,97 | 133,22 / 146,15 / 193,33 |
| 30.000 | Transferencia | 420,28 / 463,89 / 872,25 | 423,51 / 436,54 / 441,15 |
| 30.000 | Ajuste | 422,55 / 446,95 / 452,59 | 421,17 / 482,90 / 573,32 |
| 10.000 | Transferencia con relaciones | 135,47 / 138,18 / 148,42 | 137,04 / 205,52 / 218,14 |

La prueba llegó a 30.000 inscritas y completó los lotes y los ciclos de guardado y restauración. Los binarios base, candidato e instrumentado produjeron los mismos hashes de traza y archivo para cada caso. El diff de producción sólo cambia la validación de la agenda. Las diferencias de latencia de esta comparación reflejan la variabilidad observada del ensayo. La referencia C07 es 10 ms p95 y 25 ms p99 por lote en PC. Los tiempos de Cloud son un diagnóstico del motor en este fixture.

### Perfil de la transferencia

Medianas en ms por lote de 64, tomadas del binario instrumentado. Las muestras incluyen el ajuste escalar y el control con relaciones. El resumen recoge p50, p95 y p99 de cada fase.

| Fase | 1.000 | 10.000 | 30.000 |
|---|---:|---:|---:|
| Prevalidación y ámbito | 0,012 | 0,044 | 0,062 |
| Copia de estado tipado | 0,817 | 12,725 | 37,005 |
| Preparación de altas | 0,002 | 0,004 | 0,007 |
| Copia de WorldState | 0,007 | 0,029 | 0,037 |
| Staging y validación de efectos | 0,065 | 0,186 | 0,258 |
| Conservación | 0,039 | 0,079 | 0,106 |
| Guardabilidad y tamaño codificado | 0,122 | 4,110 | 16,266 |
| Validador de snapshot candidato | 9,473 | 113,682 | 353,452 |
| Validador de transacción | 0,020 | 0,068 | 0,092 |
| Publicación | 0,002 | 0,007 | 0,007 |
| Destrucción de temporales y estado sustituido | 0,132 | 4,450 | 13,764 |
| Total instrumentado | 10,676 | 135,299 | 421,768 |

El validador de snapshot consumió el **84,0 %** del lote típico a 10.000 y el **83,9 %** a 30.000, según la mediana de la fracción por lote. El fixture invoca el proveedor de dependencias de bootstrap una vez por inscrito y por transacción, mientras el validador de snapshot comprueba dos anclas por transferencia. A 10.000 son 640.000 consultas al proveedor por lote. El staging, la conservación y la publicación dependen de los efectos y participantes del lote.

Si la copia tipada, la copia estructural, la guardabilidad y la limpieza medidas costaran cero, las medianas de los tiempos restantes serían de **114,15 ms** a 10.000 y **354,16 ms** a 30.000. Esta sustracción por lote dimensiona el trabajo pendiente en validación. Un cambio real podría alterar los costes de memoria y de comprobación restantes.

| Inscritas y fixture | Asignaciones por lote | MiB solicitados por lote | MiB de copia tipada | MiB de copia de WorldState | Tiempo dentro del allocator (ms) |
|---|---:|---:|---:|---:|---:|
| 1.000 · transferencia | 256 | 15,150 | 15,149 | 0,001 | 0,011 |
| 10.000 · transferencia | 256 | 151,381 | 151,380 | 0,001 | 0,036 |
| 30.000 · transferencia | 256 | 454,115 | 454,114 | 0,001 | 0,053 |
| 10.000 · transferencia con relaciones | 320 | 166,028 | 151,380 | 14,648 | 0,042 |

Con relaciones, el coste mediano de copiar `WorldState` pasó de 0,029 a 1,086 ms por lote a 10.000. El resto de fases utiliza el mismo par de participantes y perfil. Las tablas de estructura de producción pueden tener otras densidades.

### Persistencia

Medianas en ms por operación del candidato en el fixture de transferencia. La persistencia real se ejecuta fuera de los lotes. Durante la aplicación se mide la comprobación de guardabilidad y el cálculo de tamaño.

| Inscritas | Bytes de CRPGTIME v4 | Captura | Validación | Serialización | Deserialización | Restauración |
|---:|---:|---:|---:|---:|---:|---:|
| 1.000 | 68.681 | 0,000 | 0,236 | 1,187 | 1,358 | 0,756 |
| 10.000 | 680.681 | 0,001 | 2,640 | 12,517 | 14,182 | 8,679 |
| 30.000 | 2.040.681 | 0,002 | 8,752 | 39,471 | 44,265 | 27,461 |

[Muestras CSV](evidence/ud-03-04-i1/review/samples.csv.gz) · [Resumen, entorno y hashes](evidence/ud-03-04-i1/review/summary.json.gz) · [Manifiesto SHA-256](evidence/ud-03-04-i1/review/SHA256SUMS)

## Propuesta técnica para evaluación

Empezar con una ruta acotada para `TransferProperty` y `EditEntity` con ajustes numéricos de propiedades ya presentes y ancho fijo. Mantener el camino general para operaciones estructurales, cambios de ciclo de vida, colecciones, altas y bajas de propiedades y cualquier efecto de longitud variable.

| Alternativa | Coste que aborda | Condición de corrección |
|---|---|---|
| Copia por página en las tablas tipadas y staging disperso de los registros tocados | Copia material de entidades y propiedades, tráfico de asignación y liberación | Una vista candidata debe resolver también las lecturas fuera de las escrituras. Los snapshots anteriores comparten estado inmutable, por lo que todas sus páginas deben permanecer válidas. Hay que preparar las copias y el commit antes de publicar. |
| Journal de cambios | Asignación proporcional a las propiedades tocadas | Un journal que modifica el estado vivo durante la validación puede invalidar snapshots y observadores y dificultar el rollback. Para equivalencia necesita una vista candidata separada y publicación sin fallos. |
| Reutilizar la estructura de `WorldState` en la ruta no estructural | Copia de relaciones y demás tablas que la transacción sólo consulta | Las vistas mantienen el mismo ámbito y resultado de consultas estructurales. La revisión se publica después de validar. El camino general sigue preparando una estructura independiente cuando hay mutaciones. |
| Contabilidad exacta de bytes por registro | Recorrido de todas las propiedades en la guardabilidad | Inicializar el total con el codificador en activación y restore. Probar identidad del tamaño para ajustes numéricos de ancho fijo y calcular cambios exactos con el mismo codec cuando se amplíe el alcance. Verificar límites de sección, bytes base, reservas de agenda y streams y orígenes v5. |
| Índice inverso de dependencias de bootstrap | Barrido de inscritos para encontrar qué anclas deben revalidarse | Requiere un contrato explícito de dependencias deterministas e invalidación ante cambios de lecturas, propiedades y estructura. Reevaluar anclas modificadas y conservar el orden canónico de las validaciones. Aplicar el recorrido completo si el perfil no garantiza esas propiedades. |

La prioridad es reducir el barrido de bootstrap, que explica 113,68 ms de los 135,30 ms medianos del lote instrumentado a 10.000. Primero, medir una consulta por ancla que reutilice su entidad y su rango de propiedades ya ordenado, con las mismas llamadas y el mismo orden del validador. Si el recorrido sigue fuera del presupuesto, evaluar el índice inverso para perfiles con dependencias explícitas. La ruta usaría la unión ordenada de participantes y anclas que los leen. Las dependencias de las anclas que pueden cambiar se recalcularían sobre la vista candidata. Los perfiles con dependencias dinámicas o sin contrato apto conservarían la validación completa.

Después, combinar staging disperso y contabilidad exacta. A 10.000, la copia tipada y su limpieza consumen conjuntamente unos 17 ms de mediana por lote y la guardabilidad añade unos 4 ms. Reutilizar la estructura del mundo es una mejora complementaria para mundos con tablas más densas. La representación tipada y el contrato de validación son compartidos por transacciones, admisión y restauración. Se eleva a dirección la evaluación de impacto antes de introducir una ruta de producción.

La prueba de aceptación debe ejecutar ambos caminos sobre las mismas solicitudes y comparar resultados y revisiones, precedencia de los rechazos, identificadores, vistas antes y después, readset, conservación, recibos, bytes canónicos y estado RNG. Debe cubrir rechazo de dominio, fallos de asignación, límites exactos del guardado y trabajo pendiente tras el fallo. La publicación conjunta de efecto y recibo y la compatibilidad con los formatos existentes se mantienen como requisitos. El cambio en agenda de este candidato es independiente de la propuesta de optimización. La decisión de G1 corresponde a dirección.

## Reproducción

El controlador requiere Linux, Python 3, CMake, GCC, `patch` y `taskset`. Sustituir el CPU por uno permitido en el entorno si el 2 no está disponible.

```sh
python3 benchmarks/dynamic-universe/composite-i1-review/run.py \
  85424111ef626f514fa8df3e7b54dbee0c5bcfd0 \
  c2c42d6907a0803cdbf7222ebad8f226cd486483 /tmp/corerpg-i1-review --cpu 2
```
