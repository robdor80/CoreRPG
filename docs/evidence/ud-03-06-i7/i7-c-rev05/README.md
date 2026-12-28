# UD-03.06 I7-C REV-05 · Banco contractual G7

| Identidad | Revisión |
|---|---|
| PR | [robdor80/CoreRPG #84](https://github.com/robdor80/CoreRPG/pull/84), `ud-03-06-i7`, borrador |
| BASE `main` | `10bd5018fddcff0311e31c37b7acac0ea463f750` |
| HEAD inicial de REV-05 | `c8224c8e61c9a71619cd64035e2885800995809e` |
| SHA funcional ratificado | `a7c8d5ce59f567ec6aa70f7795a82d943b9b94e5` |
| HEAD final de evidencias | SHA completo en el comentario de entrega de la PR, junto con la CI de rama y de integración de la PR |

[Autorización REV-05](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8147197736) · [Acta REV-04](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8146570941) · [Contrato I7 §§6–7](../../../phases/ud-03-06-i7-contrato.md#6-i7-c--p42-y-g7-pendientes-de-autorización) · [PGAD v1.0](https://github.com/robdor80/Videojuego_StarTrek/blob/main/proyecto/docs/PROTOCOLO_GENERAL_AUDITORIA_DOT.md)

**Dictamen técnico propuesto: PASS del banco contractual G7.** Sujeto a auditoría integral de Data y ratificación expresa de Control Maestro. Los 120 pares válidos se completaron y los 110 casos P42 se verificaron individualmente. Se excluyó únicamente el calentamiento de cada serie de persistencia para los percentiles.

| Perfil | Estado | Alcance |
|---|---|---|
| R0 · 2/8/32 | **PASS** | Referencia ratificada cotejada. |
| R1 · 1.000 NPC | **PASS** | Semilla 3505. 30 ordinarios + 30 activos. 10/10 desenlaces P42, carga histórica completa y C07/D05/C08 aplicables. |
| R2 · UD-03.05 | **PASS** | Equivalencia ratificada cotejada. |
| R3 · 10.000 NPC | **PASS** | Semilla 3505. 30 ordinarios + 30 activos. 100/100 desenlaces P42, carga histórica completa y C07/D05/C08 conformes. |
| R4 · simultaneidad y contención | **PASS** | Continuaciones desde la frontera de R1, saturación legítima a 10.000 NPC y regresión de contención y recuperación. |
| R5 · 30.000 NPC | **NOT_RUN** en REV-05 · **FAIL** histórico | Diagnóstico preservado, fuera de las puertas de G7. |

## C07 y D05

Todos los valores de la tabla son milisegundos. Cada celda de resultados muestra p50, p95, p99 y máximo, en ese orden. Los máximos de avance se incluyen aunque superen un límite definido sobre el percentil. [Métricas R1](contract/1000-metrics.csv) · [Métricas R3](contract/10000-metrics.csv)

| Serie | R1 n | R1 p50 / p95 / p99 / máx. | R3 n | R3 p50 / p95 / p99 / máx. |
|---|---:|---|---:|---|
| Avance ordinario | 78 | 0,142 / 0,339 / 0,644 / 0,644 | 768 | 0,198 / 0,449 / 0,867 / 1,717 |
| Avance activo | 308 | 0,149 / 0,460 / 0,633 / 0,799 | 2905 | 0,258 / 1,010 / 2,431 / 27,431 |
| Avance agregado | 386 | 0,145 / 0,378 / 0,644 / 0,799 | 3673 | 0,239 / 0,918 / 2,105 / 27,431 |
| Guardado ordinario | 30 | 102,424 / 123,855 / 125,923 / 125,923 | 30 | 519,211 / 636,805 / 652,987 / 652,987 |
| Restauración ordinaria | 30 | 322,432 / 364,228 / 387,257 / 387,257 | 30 | 1847,669 / 2072,759 / 2160,300 / 2160,300 |
| Guardado activo | 30 | 102,075 / 125,784 / 130,238 / 130,238 | 30 | 454,639 / 537,484 / 540,651 / 540,651 |
| Restauración activa | 30 | 332,329 / 447,982 / 470,142 / 470,142 | 30 | 1577,957 / 1833,184 / 1859,897 / 1859,897 |
| Guardado agregado | 60 | 102,140 / 124,824 / 130,238 / 130,238 | 60 | 499,245 / 562,306 / 652,987 / 652,987 |
| Restauración agregada | 60 | 325,568 / 387,257 / 470,142 / 470,142 | 60 | 1726,537 / 2022,600 / 2160,300 / 2160,300 |

| Máximo observado | R1 | R3 | Límite |
|---|---:|---:|---:|
| RSS incremental | 69.176 KiB, descriptivo | 259.532 KiB (**253,449 MiB**) | 262.144 KiB a 10.000 NPC |
| Archivo | 8.629.982 B | 31.722.572 B | 134.217.728 B |
| D05 tipado con reservas | 6.874.963 B | 28.593.262 B | 67.108.864 B |
| D05 agenda | 2.897.083 B | 14.647.094 B | 67.108.864 B |
| D05 orígenes | 5.018 B | 5.018 B | 33.554.432 B |
| D05 raíz técnica | 74.082.789 B | 96.020.068 B | 268.435.456 B |
| Memoria privada residente | 62.568 KiB | 244.052 KiB | Descriptiva |

**R-REV04-01.** La sonda focal de REV-04 acreditó 2.708 KiB (2,645 MiB) de margen. El banco completo R3 midió un margen de **2.612 KiB (2,551 MiB)** en la activación TIME19. El pico absoluto del proceso fue 261.564 KiB y la línea base 2.032 KiB. El mayor avance individual fue 27,431 ms. La muestra figura en las dos series que la contienen y p99 se mantuvo dentro de 25 ms. La aplicación del límite RSS a R1 figura como **SKIP** por ámbito contractual.

## R4 · simultaneidad y contención

| Criterio | Resultado | Evidencia |
|---|---|---|
| Competencia, rechazo y alternativa por recuerdo | **PASS** | UDA08 arbitra un recurso de capacidad uno, restaura con reserva vigente, verifica el rechazo y el abandono legítimo del competidor, acredita al sustituto y comprueba el cambio previsto de la decisión posterior por el recuerdo. [Regresión R4](r4-regression.log) |
| Interrupciones, alternativas, esperas y progreso | **PASS** | Los diez desenlaces de R4 permanecen idénticos al variar el avance y las consultas. R1/R3 acreditan resolución o abandono previsto de todos los casos contractuales, con espera máxima de 37 ticks en ausencia de cobertura y reanudación tras suministro. [Variantes](r4-variants.csv) · [Casos 1.000](contract/1000-outcomes.csv) · [Casos 10.000](contract/10000-outcomes.csv) |
| Relevos y ausencia de cobertura | **PASS** | El prefijo se conserva en las tres trayectorias de relevo. Las reaperturas preservan el ejecutor, el checkpoint y la autoría. [Casos 1.000](contract/1000-cases.csv) · [Casos 10.000](contract/10000-cases.csv) |
| Negativa y saturación de ámbitos | **PASS** | Se conservan diez acuerdos y diez negativas en R3. En el contrafactual R4 se concentran los cuarenta estímulos de apertura en el ámbito 91. Se admiten 16 aperturas y se rechazan 24, con recibo y ausencia de proyecto para cada rechazo. [Aperturas de saturación](r4-saturation.csv) |
| Observador alterno | **PASS** | El arranque R4 tiene la misma huella que la frontera activa de R1. Se comparan avance 64 sin observación y avance 64, 1, 7 e irregular con consultas intercaladas alternando al actor y a un tercero. Las cinco ejecuciones producen la misma imagen en oferta y al cierre. [Variantes](r4-variants.csv) · [Huella](r4-oracle.log) |
| Recepciones, créditos y ACK bajo presupuesto | **PASS** | R4 registra 1.155 avances acotados, incluidos remates, y 68 muestras con recepción pendiente. El registro conserva acciones, decisiones, efectos y eventos. Las continuaciones terminan sin entregas pendientes e igualan la imagen de referencia. UDA08 reabre con cursor de recepción antes del crédito y comprueba equivalencia, titularidad del crédito y conservación tras retirada. [Log R4](r4/1000.log) · [Regresión R4](r4-regression.log) |
| C08 · recuperación y atomicidad | **PASS** | Se restauran las continuaciones en la frontera de ofertas. R1/R3 verifican una captura retenida, rechazo de truncado, rollback canónico y publicación durable. Los ensayos de recuperación y ACK entre procesos complementan las pruebas de escala. Se conserva la campaña exhaustiva ratificada de REV-04. [Crudos R4](r4/) · [Regresión R4](r4-regression.log) · [Campaña histórica](../i7-c-rev04/h1/oracle.log) |

**R-REV04-02.** La distribución de los casos de aceptación conserva ámbitos 91, 94 y 95 y su límite de 16. El contrafactual de saturación y el caso UDA08 son entradas de contención propias de R4. Las trayectorias con observador se comparan byte a byte con la ejecución base de R4. El primer intento de arranque de R4 quedó **NOT_RUN** porque el binario de medición carecía de esos modos. Se preservó el intento y la reconstrucción binaria de R1/R3 coincidió byte a byte. [Intento de preparación](setup-attempt/README.md) · [Reconstrucción](contract-rebuild.log)


## Trazabilidad de las comprobaciones

| Comprobación | Evidencia |
|---|---|
| R0 · 2/8/32 en referencia | Se cotejaron 336 observaciones y 24 huellas con REV-01. [Recálculo](references.log) · [Crudos ratificados](../i7-c-rev04/r0/) |
| R2 · equivalencia UD-03.05 | Se cotejaron 3.631 filas lógicas y dos huellas con el banco histórico. [Recálculo](references.log) · [Crudos ratificados](../i7-c-rev04/r2/) |
| I0–I3B · historia, cuerpo, anclas, actividad, organización y formación | Olas 10/25/50/100 % y cierre de toda la población. R3 verifica los 84.259 episodios y las 41.250 valoraciones, 19.999 objetivos, 10.000 cuerpos y 10.001 anclas de partida, 54.500 decisiones base, 500 sesiones, 50 sesiones organizativas y 1.000 plazas. Se conservan nueve selecciones voluntarias, nueve designaciones y un relevo extraordinario. [R1/R3, logs y oráculos](contract/) |
| I4–I6 · producción, logística e iniciativa | Ocho checkpoints I4, 14 reservas consumidas, saldos 472/479/12/7. Los 10/100 grupos I5 conservan seis unidades en tránsito por grupo y el cierre 4/0/5/1/3. Los 10/100 grupos I6 mantienen búsquedas, términos, compromisos, ensayos y reservas junto con formación, producción y envíos pendientes en las 30 aperturas activas por escala. Los oráculos conservan todos los cierres por grupo. [R1/R3, logs y oráculos](contract/) |
| P42 interrupciones y replanteamientos | Se cotejan individualmente trabajo, cuidado y ocio, uso de evidencia y espera de suministro. Se preservan el primer checkpoint, la identidad de la causa, el cursor y el desenlace esperado. [10 desenlaces](contract/1000-outcomes.csv) · [100 desenlaces](contract/10000-outcomes.csv) |
| P42 relevos | Retorno (titular/sustituto/titular), sustitución (titular/sustituto/sustituto) y ausencia de cobertura (solo prefijo del titular, sin trabajo ficticio). [10 desenlaces](contract/1000-outcomes.csv) · [100 desenlaces](contract/10000-outcomes.csv) |
| P42 consentimiento y conocimiento | Reglas de decisión de REV-04 con acuerdo y negativa independientes por bloque. Registro de las dos aperturas por pareja, votos y recibos, acceso privado y conservación de cantidades. [Trazas 1.000](contract/1000-cases.csv) · [Trazas 10.000](contract/10000-cases.csv) |
| C08 · reaperturas, efectos, créditos, reservas, conocimiento y ACK | Comparación byte a byte contra el archivo durable en cada par. Las dos reaperturas designadas y las 28 restantes se cotejan individualmente. Captura retenida en reapertura 1. Rechazo de truncado y verificación byte a byte del rollback. Las reaperturas en oferta y los cortes C08 de regresión abarcan publicación, recuperación entre procesos y recepción interrumpida. [R1/R3](contract/) · [R4](r4/) · [Regresión R4](r4-regression.log) |
| R5 · 30.000 diagnóstico | Se conserva el FAIL histórico de 29 convocatorias con cero postulaciones, dos designaciones y dos acreditaciones por convocatoria. Salida 134 antes de la huella final. REV-05 **NOT_RUN**. [Diagnóstico y crudos](../i7-c/r5/) |
| P35 · revocación del permiso de ensayo | Se conserva la reserva documental de G6. La regresión focal comprueba el rechazo tras revocación, liberación de reserva y ausencia de consumo, medición y crédito. [Reserva P35](../../../phases/ud-03-06-i6-g6.md#rev-03--revocación-del-permiso-de-ensayo-p35) · [Regresión R4](r4-regression.log) |

## Regresiones y CI

Release Core-only local **801/801**, incluidos TIME18, TIME19, recuperación, publicación y los focales de autoridad. El contraste detallado de UDA08, P35, migración atómica, recuperación entre procesos y ACK dio **6/6 PASS**. El verificador focal conservó **19/19 PASS**. Coinciden **439 huellas TIME18, 837 TIME19 y 13 imágenes de autoridad** con los manifiestos ratificados. [CTest](ctest.log) · [Focales](r4-regression.log) · [Verificador](verifier.log) · [TIME18](recovery-process-sha256.log) · [TIME19](time19-process-sha256.log) · [Autoridad](time19-authority-process-sha256.log)

El motor funcional se identifica por el SHA ratificado. El árbol de pruebas y CI se verifica contra ese candidato. La PR registra por separado el HEAD final de evidencias, las matrices de rama y de integración sintética de la PR, y cada omisión observada en CI.

## Procedencia y reproducción

Los CSV y logs originales conservan tiempos de pared y CPU, RSS actual y máximo, memoria privada, asignaciones y bytes solicitados, colas, saldos y cargos de almacenamiento. Los registros `G7_ADV` desglosan decisiones, efectos y eventos por llamada junto con horizonte, tick alcanzado y cola. [Resumen de actividad y costes](activity.csv) · [Huellas canónicas](canonical.csv) · [Comandos](commands.md) · [Entorno](environment.log) · [Manifiesto SHA-256](SHA256SUMS) · [Insumos de compilación y auditoría](BUILD_INPUT_SHA256SUMS)

Las actas de I7-A, I7-B y la ratificación focal I7-C REV-04 siguen vigentes en su alcance. El dictamen técnico de REV-05 se presenta a auditoría independiente por Data y a ratificación expresa de Control Maestro. [I7-A](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-7948460700) · [I7-B](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8112301874) · [I7-C REV-04](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8146708089)
