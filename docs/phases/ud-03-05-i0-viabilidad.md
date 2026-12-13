# UD-03.05-I0 · Arquitectura y viabilidad V01–V05

13 de diciembre de 2026 · Evidencia de viabilidad del candidato auditado. **G0 pendiente. I1 sin liberar.** Dirección Técnica aceptó V01–V03 y V05 y seleccionó B. El cierre V04 se presenta por separado. [Dictamen de Dirección](https://github.com/robdor80/CoreRPG/pull/65#issuecomment-7669338465) · [G0-C01](ud-03-05-i0-g0-c01.md)

**Recomendación.** Someter a G0 la alternativa B como bloque tipado opcional dentro de la autoridad de WorldState. Mantener sin cambios la propiedad de identidades, hechos estructurales, conocimiento, agenda y transacciones. Conservar A como control integrado y opción para perfiles ligeros que quepan con el resto de la campaña. El motivo decisivo es la capacidad comprobada bajo datos equivalentes, junto con el coste de sustituir colecciones. La latencia aislada de B no predice la del motor.

**Alcance viable para la próxima puerta.** Proponer 1k para profundidad, 10k para perfil base, mixto y objetivo conjunto 4/8, 30k sólo como diagnóstico. Condicionar 12/32 a evidencia de guardabilidad conjunta. Con 30/100 sólo se llegó al objetivo a 1k. B necesita una variante de formato autorizada y prueba de publicación conjunta. Sin ellas no hay arquitectura integrada aprobada ni certificación cognitiva.

## Base y trazabilidad

La [PR #64](https://github.com/robdor80/CoreRPG/pull/64) consta fusionada el 12 de diciembre a las 18:13:01 UTC. El [push de CI 49008535296](https://github.com/robdor80/CoreRPG/actions/runs/49008535296) para su SHA terminó en success. Se verificaron los seis jobs completados con éxito, Core-only Linux y Windows (150741815715 y 150741816176), conjuntos GCC y MSVC (150741816035 y 150741816229), ASan + UBSan de Core y ContentJson externo (150741816301 y 150741818250). GitHub y `git ls-remote origin refs/heads/main` coincidieron con **`d5afc00b08b017586fb808176ed8645231e941fe`**. El checkout inicial limpio `work` estaba en `e3071769432f3baeafb5ea5006f1fb98d3620e15`. Se revisó el desfase de ocho archivos de G5 y planificación y se creó `codex/ud-03-05-i0-viabilidad` desde el SHA autorizado, sin avanzar work. Se volvió a comprobar main al reanudar.

La [PR #63](https://github.com/robdor80/CoreRPG/pull/63), fusión `4634ffc685ed50f3bfd0998c2e1d280f6796e8e6`, es la base previa a la planificación. Su descripción inicial difería del estado definitivo del [acta G5](ud-03-04-g5-closure-pc.md). Se mantiene el alcance físico PC/headless indexado, incluido el fallo de latencia por barrido. Ninguna repetición MSI. La CI documental de apertura y la CI ordinaria de esta rama no ejecutan este laboratorio optativo.

| Revisión | Evidencia y decisión |
|---|---|
| V01 | [Inventario de identidad, estado, generación, operaciones y consultas](ud-03-05-i0-inventario.md) y [reloj, recepciones y persistencia](ud-03-05-i0-continuidad.md). Símbolos y referencias de base, costes, límites, riesgos y reutilización. |
| Antes de V02 | [Modelo semántico A–G](ud-03-05-i0-semantica.md) y [transferencia y evaluación selectiva](ud-03-05-i0-transferencia.md). Incluyen dictámenes, contradicciones, criterios y pruebas de I+D pendientes. |
| V02–V03 | [Laboratorio C++20](../../benchmarks/dynamic-universe/psych-i0/README.md), [crudos R2](evidence/ud-03-05-i0/r2/samples.csv.gz), [entorno](evidence/ud-03-05-i0/r2/environment.json), [resúmenes](evidence/ud-03-05-i0/r2/summary.csv), [capacidades](evidence/ud-03-05-i0/r2/capacity.csv), [resultados por proceso](evidence/ud-03-05-i0/r2/runs.jsonl). |
| V04 | [Propuesta de continuidad](ud-03-05-i0-continuidad.md) y [contrato candidato I1](ud-03-05-i0-contrato-i1.md). Especifican las fronteras que el bloque experimental aún no implementa. |
| V05 | Distribución, actividad, envejecimiento y oráculos de este informe. [Regresión base](evidence/ud-03-05-i0/regresiones.csv), [sanitizadores](evidence/ud-03-05-i0/sanitizers.txt), [contraste binario](evidence/ud-03-05-i0/r2/independent.txt) y [manifiesto](evidence/ud-03-05-i0/SHA256SUMS). |

Prevalecen [UD-02](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md) y [plan aprobado](ud-03-05-i0-plan-and-viability.md) sobre las propuestas. El [control](../control/ud-id-control-maestro.md) contiene hitos anteriores y el [mapa](../control/ud-roadmap-id-transfer.md) dictámenes posteriores. Para .05 rige el desglose I1–I4 del plan. El cierre G0-C01 concreta la representación plural de objetivos en I3/G3 con verificación G5 y la prueba contrafactual autorizada exigida por UD-02 §10. D10 y UDA08 reservan autonomía y ejecución social para .06. [Resolución C01-C](ud-03-05-i0-g0-c01.md#c01-c--objetivos-y-memoria)

## Comparación física V02

La ficha habilitada común tiene 16 valores enteros acotados, 8 pares de clave y peso y listas opcionales. Un vínculo registra destino, contexto, confianza, tick y causa. Una percepción inmediata registra fuente, tick, causa, clase, valoración y confianza. En ambas variantes se recuperan todos los campos, orden y ausencias. El episodio se identifica por dueño y causa bajo la restricción de una percepción directa por causa. Acceso privado, participantes dueño y fuente, aprendizaje inmediato, relevancia uniforme y recuerdo vigente son constantes de la prueba. No se ha medido una creencia completa ni una red de múltiples dimensiones simultáneas. Los cambios sintéticos de control no constituyen experiencias acreditadas.

| Criterio | A · API vigente | B · laboratorio | Decisión de integración |
|---|---|---|---|
| Autoridad | WorldState real, TypedState y CompositeTransaction con revisión, identificadores privilegiados fijos, esquema y callback local. | Filas ordenadas de perfiles habilitados, directorio derivado sobre residentes contiguos simulados. Sin mundo, agenda ni autorización externa. | B sólo como parte del mismo State. No adoptar el almacén, contador ni directorio de prueba como autoridades de producto. |
| Forma | 16 escalares con unidad, dos listas de interés y cinco/seis columnas tipadas por familia no vacía. Referencias de entidad reales, invariantes cruzados de cardinalidad y orden. | Dos vectores paralelos por ordinal. Fila frecuente con dueño y 16 i16. Fila menos frecuente con 8 pares y dos vectores variables de registros completos. | Conservar claves fuertes en las fronteras. Cambiar a filas dispersas por definición cuando las capacidades varíen. Ninguna lista opaca, entidad por recuerdo o red densa. |
| Granularidad | Buen camino para ajustar un número ya existente. Sustituir una lista pasa por el candidato general. | 512 B de staging para 64 cambios. Dos vectores variables por habilitado, copia de una lista al reemplazarla. | Agrupar por propietario, probar bloques compartidos e inmutables con capturas vivas. Una edición no debe copiar toda la población. |
| Lectura | Búsqueda binaria por propiedad. Procesar una fila necesita varias lecturas. | Acceso por ordinal y recorrido contiguo local, búsqueda binaria posible por destino. | AoS local favorece validar/reconstruir el registro completo. Una SoA global por cada rasgo beneficiaría barridos que no son la carga objetivo. No se ha medido esa variante. |
| Índices | Índice inverso de dependencias escalares, sin dependencias externas mutables en este ensayo. | Vector de ordinales reconstruible. Sin índice de entrada, dependencias de pack ni estructura temporal. | Añadir inverso disperso sólo ante invariantes entrantes o consulta limitada demostrada. Cobrar invalidación y reconstrucción. Nunca dimensionar por el máximo histórico de ID. |
| Validación y fallo | Core comprueba referencias, tipo, límites, estado y ámbito. Validador comprueba la fila completa. | Valida filas al ingresar y cargar, sólo campos afectados en deltas, ID dentro de 1…N y existencia de perfil del dueño. Sin preflight del mundo real. | Exigir la misma autoridad y dependencias a B. Las latencias no permiten inferir aceleración de una transacción integrada. |
| Archivo | CRPGTIME v2 sobre SAVE v4 real, sin agenda activa, con reservas configuradas de 4.096 streams y 16 MiB + 180 B adicionales de agenda. | LAB0 privado, little endian, orden explícito y checksum, tope hipotético de 14 MiB. | T + extensión ≤ 16 MiB. Los 2 MiB apartados se contrastan con el mundo real, sin garantía de suficiencia. Mantener 64 MiB efectivos de raíz. |
| Complejidad | Menos superficie nueva, pero columnas coordinadas, alcance de todas las referencias y coste por propiedad. | Más código de validación, codec, revisión de migraciones y staging. Distingue dimensión de entidad y evita claves repetidas. | Preferir B para profundidad con revisión previa. A sólo para datos ligeros. No duplicar el mismo dato en A y B ni migrar campañas en caliente. |

No se selecciona una tercera representación de campos empaquetados. Incluso redistribuyendo escalares y listas de A, la carga explícita 4/8 supone un millón de átomos a 10k frente a una cota optimista de 524.288. El motivo para considerar B persiste sin comparar tiempos. La separación frecuente/infrecuente deja explorar SoA parcial, arenas por bloque o pequeños vectores en futuras puertas si el perfilado justifica su complejidad. En particular B paga 48 B por dos vectores aun vacíos y dos asignaciones por cada dueño con ambas listas. Un directorio de tramos no vacíos puede reducir esos costes con más búsquedas. Queda por medir.

## Resultados V03 y V05

R2, Linux x86-64 AMD EPYC 9V74 virtualizado, cuota de dos CPU y 8 GiB, GCC 14.2.0 Release `-O3 -DNDEBUG`, C++20, semilla 3505. Proceso individual, sin fijar afinidad. R1 en `51c9af595096c79a2aac0a27fcc71680c378006a`, R2 en `23da8c58a7e26b003bb73361e45fb6eb03af1782`. Se conservaron las dos series, 53.567 y 66.513 filas con calentamientos. El [protocolo](../../benchmarks/dynamic-universe/psych-i0/README.md) permite recalcular cada columna.

### Capacidad y memoria

Los bytes de A incluyen campaña mínima. Los de B sólo el bloque. La columna de memoria son bytes útiles de asignador retenidos tras activar, sin fixture ni setup. N indica residentes. Q/J son propiedades y átomos de listas de A.

| N y distribución | Q / J | Archivo A (B) | LAB0 B (B) | Retenido A / B (bytes) |
|---|---:|---:|---:|---:|
| 1k, 0/0 | 18.000 / 16.000 | 486.587 | 76.032 | 2.068.368 / 124.024 |
| 1k, 4/8 | 29.000 / 84.000 | 1.241.587 | 428.032 | 6.106.896 / 524.024 |
| 1k, 12/32 | 29.000 / 268.000 | rechazo | 1.372.032 | — / 1.548.024 |
| 10k, sin perfiles | 0 / 0 | 111.587 | 32 | 325.512 / 40.008 |
| 10k, 0/0 | 180.000 / 160.000 | 4.851.587 | 760.032 | 20.649.336 / 1.244.200 |
| 10k, 0/1 | 240.000 / 220.000 | 6.171.587 | 1.060.032 | 29.766.520 / 1.644.200 |
| 10k, mixta | 119.000 / 256.000 | 4.538.587 | 1.280.032 | 20.238.328 / 1.676.968 |
| 10k, 4/8 | 290.000 / 840.000 | rechazo | 4.280.032 | — / 5.244.200 |
| 10k, 12/32 | 290.000 / 2.680.000 | rechazo | 13.720.032 | — / 15.484.200 |
| 30k, 0/0 | 540.000 / 480.000 | rechazo | 2.280.032 | — / 3.720.360 |
| 30k, 4/8 | 870.000 / 2.520.000 | rechazo | 12.840.032 | — / 15.720.360 |

La mixta tiene 40 % sin perfil, 50 % básicos, 5 % medios y 5 % ricos. Diez mil residentes dan 6.000 habilitados, 8.000 aristas y 20.000 episodios. A sólo deja 6.144 elementos para el resto. A 30k se sondea el cruce entre límites globales, asignación dispersa y consumo de otras capacidades. No se ensayaron escalas superiores.

* A paga 11 B por inscrito más 474 B por perfil antes de vínculos y memoria. Las columnas añaden 65 B por dueño con aristas, 45 B por arista, 78 B por dueño con episodios y 54 B por episodio. La campaña sin perfiles permite separar la base. En heap a 1k, restar la base habilitada a las series 12/0 y 0/32 y dividir por las entradas da **250,04 B/arista y 262,44 B/episodio**, incluida la primera apertura de columnas. No son pendientes constantes. ScalarValue ocupa 40 B, InitialProperty 64 B.
* B paga 32 B fijos y 76/28/30 B por perfil/arista/episodio en wire. En RAM, filas frecuentes 40 B y frías 80 B con alineación 8, aristas 32 B (4 de relleno) y episodios 32 B (2 de relleno). El índice pide 4 × (N+1) B. Se observaron **124,42 B por perfil base a 10k** incluido índice, y a 1k por diferencia 32,67 B/arista y 32,25 B/episodio. En 10k rico se solicitaron 15.320.004 B en 20.003 asignaciones y quedaron 15.484.200 B útiles. Los redondeos y el heap libre no son una medida completa de fragmentación.
* El coste de crear el fixture se registra aparte. El pico de RSS sí incluye sus filas, buffers, relecturas y temporales. En 10k el incremento de pico fue 73.700 KiB en A base, 64.852 en A mixta, 24.748 en B media, 74.432 en B rica y 78.964 en B envejecida. El rechazo A rico llegó a 140.368 KiB, con 126.240.000 B solicitados sólo al preparar entradas de activación. En producción conviene precontar **antes** de materializar columnas. En el último grupo parcial de crecimiento B se observan 36.581.376 B de arena más mmap y 546.896 B libres. En el guardado rico más lento había 29.399.664 B libres. No se puede atribuir causalidad a ese dato.

### Trabajo medido

Microsegundos de pared por muestra, rango superior tras ocho calentamientos y 512 muestras. CPU es mediana de tiempo de proceso. El rendimiento cuenta destinatarios o lecturas por segundo. El campo dinámico ajustado representa una operación trivial de dominio por destinatario. No hay checkpoints .04.

| Caso | Unidades | p50 / p95 / p99 µs | CPU µs | Unidades/s |
|---|---:|---:|---:|---:|
| A 1k 4/8, ajustes | 64 | 119,520 / 173,682 / 492,001 | 119,838 | 468.242 |
| B 1k 4/8, ajustes | 64 | 0,682 / 0,721 / 1,122 | 0,891 | 83.844.869 |
| A 10k base, ajustes indexados | 64 | 148,073 / 204,949 / 236,887 | 148,360 | 432.430 |
| A 10k base, barrido | 64 | 341,315 / 395,857 / 456,367 | 341,766 | 185.135 |
| A 10k base, lectura selectiva | 64 | 26,430 / 36,505 / 79,090 | 26,650 | 2.731.006 |
| A 10k base, filas completas | 64 | 321,865 / 392,892 / 473,384 | 322,198 | 197.870 |
| A 10k base, 1 % próximo | 100 | 184,128 / 244,398 / 307,333 | 184,414 | 552.489 |
| A 10k base, 10 % disperso | 1.000 | 2.621,250 / 2.985,931 / 3.113,212 | 2.621,698 | 369.996 |
| A 10k mixta, ajustes | 64 | 137,848 / 172,040 / 233,562 | 138,215 | 465.607 |
| B 10k mixta, ajustes | 64 | 0,701 / 0,712 / 1,051 | 0,891 | 89.895.532 |
| B 10k rica, preparación | 64 | 0,671 / 0,701 / 1,042 | 0,881 | 93.300.493 |
| B 10k rica, ajustes | 64 | 0,711 / 0,742 / 1,081 | 0,921 | 75.658.677 |
| B 10k rica, filas completas | 64 | 8,893 / 21,042 / 34,712 | 9,174 | 5.557.255 |
| B 30k 4/8, ajustes | 64 | 0,731 / 0,751 / 0,851 | 0,941 | 87.366.889 |

En R2 se ejecutaron también ausencia de actividad sobre perfiles existentes, cambios localizados o dispersos del 1 % y 10 % de los habilitados y lecturas puras. Ajustar un elemento no recorre la lista fría de B. El coste real del callback, de consultar permisos o de resolver causas no está incluido en B. No dividir latencias para prometer un factor de aceleración. Las muestras cortas son sensibles a la resolución del reloj, al orden de las lecturas y a los datos calientes.

**Sensibilidad al staging.** En A base 10k no hubo asignaciones en la mediana de los ajustes indexados exclusivos. Al retener captura y cambiar 64 IDs contiguos, la mediana subió a 898,043 µs con 13.280.424 B solicitados en tres asignaciones. Cambian tanto retención como localidad. La copia condicional también está verificada en código. Para una sola alta de arista o episodio en el primer dueño se solicitaron 39.201.088 o 39.201.216 B. p95 de alta/baja fue 5,032/4,355 ms para arista y 4,026/3,372 ms para episodio. Un ajuste individual dio 8,683 µs p95. En B rica, alta de episodio 1.056 B solicitados y baja 1.024 B, una asignación cada una. La validación global B rica cuesta 940,257 µs p95 y reconstruir ordinales 7,461 µs p95. Son 32 muestras tras dos calentamientos. Validación y staging de A se miden juntos. Las 64 altas episódicas hipotéticas requerirían 384 efectos en A. No se midieron como una transacción válida.

**E/S.** Tras un calentamiento, 32 mediciones por fase. En A 10k base guardar con fsync y leer/restaurar dieron p95 43,44 y 72,30 ms, máximos 55,53 y 74,30 ms. En B 10k rica, 31,57 y 23,02 ms, máximos 62,20 y 23,26 ms, únicamente para LAB0. El resto de los escenarios con cuatro muestras se publica sin colas estimadas. El almacenamiento Cloud y la caché del SO no acreditan publicación durable de una campaña en MSI.

**Resultados adversos y repetición.** R1 conserva [datos originales](evidence/ud-03-05-i0/r1/samples.csv.gz) y [resúmenes](evidence/ud-03-05-i0/r1/summary.csv). Su medición de pico heredaba el lanzador y el barrido elegía otro orden de destinatarios. R2 corrige ambos, añade controles de inactividad, lectura de filas y edición individual. No se agrupan las distribuciones. A base indexada de 64 dio p95/p99 181,514/228,724 µs en R1. En R2 la muestra 334 de A 10k dispersa de 1.000 alcanzó **44,368 ms** de pared y 42,145 de CPU sin asignaciones. El guardado rico B nº 6 alcanzó 62,198 ms. No se identifica una causa concluyente. Conservar y repetir en banco integrado. El primer desarrollo de A rechazó por orden no canónico de propiedades de aptitud. Se corrigió el fixture antes de las rondas, sin alterar el validador del motor.

### Envejecimiento, agotamiento y continuidad

1. **A real.** A 10k se cargaron 17.023 episodios repartidos con uno o dos por dueño y ninguna arista. La siguiente inserción ocupó exactamente 262.144 elementos. La posterior habría requerido 262.150. Rechazo en 8,434 ms en una observación, igualdad binaria y de filas comprobada. Las cinco activaciones rechazadas de la matriz admitieron el posterior perfil vacío. También se ensayó la frontera de 64/65 efectos y de 64/65 referencias distintas de lectura al sustituir episodios.
2. **B aislada.** En cohortes de cien dueños, 1k pasó de 4/8 a 12/32 y 30/100. Terminó en 3.916.032 B. A 10k el primer escalón de crecimiento se completó en cien grupos con p50/p95 de 33,711/43,245 µs por grupo. En el siguiente se confirmó el conjunto de aristas del dueño 378 y se rechazó su ampliación de episodios de 2.040 B, con 126.804 aristas, 345.636 episodios y 14.679.624 B. **Son operaciones independientes**. Una operación que exija ambos cambios requeriría staging conjunto y el ensayo no acredita su atomicidad. Tras 14 episodios individuales adicionales quedaron 20 B de 14 MiB. El siguiente de 30 B se rechazó con imagen intacta. 30/100 uniforme a 10k exigiría 39.160.032 B sin integrar recibos. Ni siquiera una sección tipada totalmente vacía tiene esa capacidad.
3. **Datos aún no implementados.** Cada arista mantiene sólo la valoración vigente y cada percepción una experiencia con causa. Como sensibilidad sobre 10k medios, conservar cuatro cambios adquiridos de 20 B por persona (clave, delta, tick, causa), ocho creencias de 24 B (clave u32, confianza y estado u16, fuente y causa u64) y una referencia adicional u64 por episodio costaría 800.000 + 1.920.000 + 640.000 B. Ocho nuevos KnownFact estructurales sin texto por residente serían 4.960.000 B en SAVE sólo si son claves diferentes. Sustituir observaciones de la misma clave no equivale a conservar versiones. Son escenarios aritméticos, sin aserción de calidad psicológica ni implementación de creencias, memoria ilimitada o años simulados. Asegurar la trazabilidad de revisiones, contradicciones, consolidación y olvido antes de liberar capacidad.
4. **Prueba reproducible.** Se obtuvieron 30 archivos con restauración en proceso independiente de 36 casos R2, cinco rechazos de alta y el límite A. R1 produjo 28 archivos en 34 casos. El oráculo en tres variantes, cuatro particiones y dos modos completó 24 recorridos de 243 cambios con traza `141019107958379318`. Se cotejaron contenido completo, prefijo y bytes por partición. Se verificaron ocho negativos por variante, 262 cortes de asignación de restore B y el primer fallo de sustitución B. Python reprodujo la imagen B base 1k, SHA-256 `b986f37876376e63bcd8415d337bac27e7d2fe9e4f3592974f8e5c5b9de13a0b`, y se rechazaron nueve alteraciones con checksum recalculado. El oráculo sin inyección también pasó ASan y UBSan. Los 697 tests existentes de CTest pasaron en Debug, incluidos históricos disponibles, JSON y Nimroel. Sin cambiar goldens, producto ni pins.

## Decisiones para la puerta técnica

| Evidencia | Qué permite concluir | Qué falta |
|---|---|---|
| Prototipo aislado | B representa el subconjunto acotado y rechaza crecimiento sin recorte. | Snapshots compartidos, dependencias reales, coste de resolver permisos y causas, coste de la llamada íntegra. |
| Core real | A cubre escenarios ligeros y sirve como control de semántica. Los límites de representación se alcanzan antes que el techo de archivo en 4/8 a 10k. | Ninguna prueba de episodio autorizado completo en TIME v7. El perfil sintético usa validación local y política fija. |
| Integración estimada | El [presupuesto conjunto](ud-03-05-i0-continuidad.md) cuenta identidad, inventario, relaciones, conocimiento, RNG, orígenes, agenda, anclas, reservas y recibos. La [propuesta I1](ud-03-05-i0-contrato-i1.md) desarrolla el contrato del bloque. El ejemplo de 246 B por perfil en G0-C01 corresponde al wire I1 con procedencia. | Implementar las variantes optativas y el preflight exacto, probar fallos entre efecto y ACK y medir memoria simultánea. No sumar p95 de componentes ni extrapolar máximos históricos. |
| Certificación pendiente | C07 PC a 10k exige p95 ≤ 10 ms y p99 ≤ 25 ms por **64 unidades de avance**, pico de RAM incremental ≤ 256 MiB, snapshot ≤ 128 MiB subordinado a 64 MiB efectivos y guardar/cargar ≤ 3 s. | Una carga psicológica integrada comparable en hardware objetivo. Los 64 ajustes, 64 efectos genéricos y 64 checkpoints certificados en .04 no son equivalentes. Sin PASS C07 nuevo, UDA10, MSI, Android, UE o producto. |

**Dictamen para G0.** Evidencia suficiente para descartar A como representación general de esta profundidad y proponer B condicionada. Mantener el camino A y los formatos actuales intactos si no se autoriza el nuevo bloque. No activar un dominio cuyo efecto, recibo y causa no puedan persistir juntos. Ratificar contrato I1, política de autoridad, versiones, límites y criterios de aceptación antes de implementar. Los requisitos D01–D03, D05–D07 y D10 se trazan al modelo y transferencia. D04 y D08 corresponden a continuidad y contrato. D09 se contrasta con actividad, presión y crecimiento de este banco. P01–P24 y los experimentos I+D siguen sin certificación en I0.
