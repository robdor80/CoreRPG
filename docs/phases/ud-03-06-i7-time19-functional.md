# UD-03.06 I7-B · TIME19 v2 y recuperación P40/P41 · REV-05

[Autorización](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8089780747) · [Ratificación H1](https://github.com/robdor80/CoreRPG/pull/84#issuecomment-8089504351) · [Contrato §5](ud-03-06-i7-contrato.md) · [Especificación](ud-03-06-i7-time19.md) · [Evidencias](../evidence/ud-03-06-i7/time19-functional/)

Rama `ud-03-06-i7`, PR [#84](https://github.com/robdor80/CoreRPG/pull/84) en borrador. BASE `10bd5018fddcff0311e31c37b7acac0ea463f750`. Partida `d936d0c5d31f50fce6b0582390c23f8070d6bf00`. Motor `6691fdf750665b1def072899cc0ddb38186d7956`. Candidato funcional con pruebas `92de0b64e8f5549ebd4c9f773d8586aa10c6a95b`. El acta de entrega de la PR contiene HEAD final y ejecuciones de CI.

## Dictamen propuesto

Propongo someter a REV-05 el cierre técnico de P40 y P41 para los recorridos y fronteras de la matriz. El banco focal pasa. Quedan pendientes el contraste independiente de Data y la ratificación de Control Maestro, especialmente sobre el cercado transversal R2 y el alcance de las mediciones de privacidad. No se da por superada la puerta ni se inicia I7-C.

## Qué se ha integrado

La entrada optativa es interna a Core. [Root](../../src/bond_campaign.cpp) valida la imagen TIME18 con el lector previo, trabaja en copia y devuelve al custodio una identidad de activación que se debe conservar fuera de la candidata. El lector compara el anexo v2, el catálogo previo y las solicitudes del corte, incluidas las todavía pendientes, reconstruye en orden efectivo y exige recaptura idéntica. La cronología de altas y bajas se contrasta con ambas aristas vivas y el estado tipado. Las filas heredadas conservan inicio desconocido. Una declaración heredada jamás acredita por sí misma continuidad del intervalo.

[Gramática](../../src/bond_wire.cpp), [agenda](../../src/agenda_persistence.cpp), [reconstrucción](../../src/psychology_persistence.cpp), [avance](../../src/psychology_campaign.cpp) e [I3](../../src/organization.cpp) comparten el escritor de Campaign. Los tags 12 y 13 son controles terminales privados y el expediente utiliza tag 8. El perfil exige habilitación expresa, sin cambios de cabeceras públicas, HOST, pins, techos ni contenido narrativo. Los componentes de prueba que conocen actores y estímulos concretos viven en [fixtures](../../tests/fixtures/bonds.hpp).

## Matriz de cumplimiento

| Criterio | Resultado observado y localización | Alcance |
|---|---|---|
| R1 | §3 aclara «Sólo registro de agenda confirmado/aceptado, sin cola de tag 13; discriminantes 1–3; sólo el discriminante 1 produce extinción objetiva». | Cambio editorial solicitado |
| R2 · cercado | [Time19](../../tests/bond_test.cpp) cubre edición directa e inversa, relación local, observación, ciclo transitorio, admisión con referencias lógicas y existentes y catálogos distintos. La agenda revalida actor, controles, I3 y ejecución. Se conservan las comprobaciones de actividad, logística, inventario e I6. | Pruebas focales y regresión |
| R2 · permisos | Una delegación y su cadena se revalidan por ámbito, actor, vigencia e intervalo exacto. No se presta el alta posterior a una solicitud anterior. Retorno tras inactividad, denegación durante ausencia, pérdida de permiso, registro en cola rechazado por precondición, caducidad de otro permiso y 2 sujetos con J+D+C+P = 4, sin duplicados. | Casos de cola y autoridad controlada |
| R2 · capacidad | R suma 108 por titular elegible vivo, 140/149 por intervalo heredado/nuevo, 149 por oferta y 129 por confirmación retirable o asiento. La agenda carga R una sola vez. Las plazas e IDs se limitan además por el mínimo de 81 B y se retienen H + 2J revisiones. El caso 1345 falla y 1346 y 1347 admiten retirada y cese. | [Comparación contra H1](../evidence/ud-03-06-i7/time19-functional/writer.csv) |
| R2 · trabajo | El escritor proyecta las dependencias, retiene el prefijo durante la reserva y verifica tramos de hasta 64. Destruir la preparación permite recomenzar. La prueba con 65 ofertas usa 66 llamadas de un evento. Una apertura acepta un efecto por llamada, una sola decisión y una acción. Reiniciar desde la captura previa converge. En H1, multi da (1,8,13,0) y all (1,10,16,0). | [Tramos](../evidence/ud-03-06-i7/time19-functional/writer.log) |
| R3 | La interfaz [Authority](../../src/bond_internal.hpp) recibe el linaje, clave, emisor, hecho íntegro y contexto histórico. Falta de fuente y divergencia de prueba fallan sin sustituir el destino. Un permiso vital resulta insuficiente para comunicar. | Tabla externa controlada en pruebas. La producción, autenticación y retención reales corresponden a UD-03.07 |
| P40 · autonomía | Un estímulo I6 abre una oportunidad. Se vuelven a proyectar señales personales I1 y memoria .05 para cada titular. El consentimiento I2 para la actividad no aporta ningún voto. Dos votos y apertura, negativa, silencio con vencimiento y retirada se distinguen en la agenda. Una nueva noticia lleva al otro titular a separarse. La reconciliación apunta al cese y exige dos votos nuevos. | Escenarios 0, 1, 7, 9 y 10. Los actos directos de protocolo quedan fuera de la prueba de autonomía |
| P40 · obligaciones | En 8, tras el conflicto y la separación se reconsideran tres proyectos ordinarios de pack. Rechazo de convivencia, cuidado compartido con dos créditos conjuntos y cumplimiento individual con dos créditos propios. El encuentro inicial conserva sus dos créditos. La separación no transfiere custodia ni liquida obligaciones. | [Oráculo de proyectos y roles](../../tests/recovery_process.cpp). Son actividades I2/I6, sin crear un dominio doméstico en Core |
| P40 · expediente | Registro y confirmación específicos, reclamación tardía referida al intervalo original, reclamación falsa o repetida rechazada, notificación autorizada de extinción, rectificación del asiento heredado y cierre administrativo independiente. Se preservan las fechas efectivas y de recepción. | Actos I3 controlados y vectores historical, registered y admin |
| P40 · privacidad | Dos mundos con proyecciones documentales iguales conservan opinión e interpretación de recuerdo de −30 y +30. Pruebas de tercero, página y conteo, denegación uniforme, sustitución de lector y de concesión, revocación y restauración del cursor. La lectura no cambia los bytes. | [Pruebas y muestras](../evidence/ud-03-06-i7/time19-functional/social.log). Comparación de latencia focal, sin garantía de tiempo constante |
| P41 · compatibilidad | Coincidencia exacta de 33 imágenes H1 en lector y escritor, recibos y reintentos, versión anterior rechaza las 33. Se rechazan mitad huérfana, versión futura, 9845 longitudes truncadas y 8 mutaciones con CRC externo válido incluida la versión. Coinciden las 439 huellas publicadas de TIME18. | [Compatibilidad](../evidence/ud-03-06-i7/time19-functional/compatibility.log), [banco anterior](../evidence/ud-03-06-i7/b/prefixes.sha256) |
| P41 · procesos | Se reabren 719 prefijos y 74 imágenes de crédito anterior al ACK en otro proceso. Los once recorridos convergen con el control, incluidas las decisiones de silencio y retirada. Las 837 huellas incluyen también los once originales TIME18, controles, conteos y trazas. | [Procesos](../evidence/ud-03-06-i7/time19-functional/process.log), [huellas](../evidence/ud-03-06-i7/time19-functional/prefixes.sha256) |
| P41 · fallos | 4258 cortes de asignación en los pasos de los 793 estados. Otros 62 en la extinción múltiple y 673 en su restauración. Se verifican 6344 casos de publicación en esos estados y 168 en 21 transiciones H1, incluida la activación. | [Prefijos](../evidence/ud-03-06-i7/time19-functional/faults.csv) y [H1](../evidence/ud-03-06-i7/time19-functional/h1-faults.csv) |

## Alcance del ensayo

Se reutilizan los siete recorridos anteriores en el mismo orden. Los casos 2–6 cubren interrupción, relevo, falta de cobertura, estudio y expedición. Para cada recorrido se comparan captura retenida, serialización síncrona y final de control, alternando lotes 7/1/64/3 y presupuesto inicial de decisiones cero durante lectura. Se reintenta cada crédito antes del ACK. Se comprueban saldos, custodia, contribuciones, RNG y bytes finales. La evaluación humana puede contrastar las trazas por ordinal, tick, último ID, recibos, evento pendiente, receptor y tamaño.

El [oráculo independiente](../../tests/time19/integration_oracle.py) lee directamente las dos capas, recalcula CRC32C, separa solicitudes y recibos, comprueba su inmutabilidad, identifica referencias, votos y ceses y confronta el número de aristas y créditos con las trazas. Los [vectores H1](../../tests/time19/h1_oracle.py) conservan sus resultados esperados publicados. El [diagnóstico Linux](../../tests/time19/recovery.cpp) exige igualdad de bytes de CURRENT con la generación prevista. En sustitución incierta deniega despacho y nueva publicación, rechaza una raíz corrupta y exige recuperar la anterior o la nueva verificada antes de seguir.

Las ocho ramas por pareja de generaciones son escritura real en `/dev/full`, corrupción de la candidata, fallo de rename contra un directorio, interrupción previa a sustituir, pérdida de respuesta tras sustituir, publicación confirmada, fallo real de asignación al publicar y cuota de verificación insuficiente. La inyección de memoria recorre las asignaciones ordinarias de C++ durante un paso o recepción en cada prefijo. El barrido exhaustivo de asignaciones de restore se concentra en la transición multi. No se extrapola a todos los dispositivos, asignadores ni campañas posibles. Las columnas de `prefix` son escenario, prefijo, cortes, pico adicional en bytes, microsegundos de paso, recuperación y publicación y número de ramas. `alloc` distingue operación vital (0) y restauración (1), cortes y pico. `C08` identifica transición y ramas.

## Recursos, regresión y límites

[Mediciones](../evidence/ud-03-06-i7/time19-functional/measurements.csv) en [Linux Debug](../evidence/ud-03-06-i7/time19-functional/environment.log), CPU compartida y caché del SO habilitada. La muestra por prefijo corresponde al primer paso que termina sin activar la inyección. La columna de memoria registra el máximo solicitado por encima del inicio de ese paso. El máximo RSS de proceso medido en el lote H1 y escenarios 2–6 fue 7188 KiB. No representa memoria incremental a 10k.

| Medida focal | n | Mediana / p95 / p99 / máximo |
|---|---:|---|
| Aumento de asignaciones vivas (B) | 793 | 48 / 2060 / 10352 / 12648 |
| Paso simple (µs) | 793 | 41 / 414 / 1418 / 2769 |
| Recuperación lógica (µs) | 793 | 10986 / 25896 / 48249 / 90942 |
| Publicación lógica (µs) | 793 | 20914 / 53753 / 91403 / 156360 |
| 512 consultas sin concesión (ns) | 40 | 175920.0 / 1278307 / 1896767 / 1896767 |
| 512 consultas revocadas (ns) | 40 | 177555.5 / 672426 / 887104 / 887104 |
| Diferencia emparejada, revocada menos ausente (ns) | 40 | -12309.0 / 512334 / 710558 / 710558 |

Las 40 parejas alternan el orden. Ambas vías devolvieron cero filas en todos los lotes. La diferencia de mediana emparejada equivale a -24.04 ns por lectura. Los extremos están expuestos a planificación y ruido. La muestra no permite excluir canales temporales en otras cargas o distribuciones privadas.

La prueba de silencio descubrió que el primer fallo de asignación del prefijo 26 podía adelantar el reloj de 11 a 12 sin publicar la acción. Se conservan el reloj, las reservas y los índices de la proyección inicial hasta confirmar el paso. La corrección supera los siete cortes de ese prefijo sin modificar la imagen esperada. Se compararon de nuevo los once directorios de imágenes completos, byte a byte. El barrido consolidado se repartió en tres procesos con almacenes independientes, para 0–1 y 7–8, 9–10 y H1 con 2–6. El script reproduce el mismo conjunto en un proceso para los cortes y separa escritura y reapertura de imágenes.

Los tramos limitan los cargos lógicos y la verificación de las filas. Proyectar el conjunto afectado en la reserva y materializar la copia final requiere memoria y tiempo proporcionales a los datos implicados. No se deriva una cota física por tramo. Los límites de ID y revisión se comprueban por resta. Se contrastan débitos y revisiones con H1 y el margen exacto de agenda con ±1 B. No se ha simulado agotar físicamente el espacio de 64 bits ni enumerado todas las composiciones de catálogos y permisos externos.

[Regresión focal](../evidence/ud-03-06-i7/time19-functional/regression.log) de 169 pruebas pertinentes de Recovery, Adaptation, agenda, actividad, organización, producción, logística, Initiative e historia. Las comprobaciones TIME19 se ejecutan y registran por separado. Sin repetición local de bancos históricos completos.

**NOT_RUN**. I7-C, P42, G7, G8, MSI, UD-03.07, certificación física .08 y H2 documental. No se modifican límites ni se certifica C07 a escala con este banco. La generación de pruebas vitales auténticas sigue fuera del alcance. La PR sigue en borrador. La decisión corresponde a Data y Control Maestro.

## Reproducción en Linux

Desde la raíz, con las dependencias del preset dev y el contenido externo fijado por el proyecto. El script genera los vectores ratificados y ejecuta la integración funcional. No ejecuta el preflight histórico completo.

```bash
git diff --exit-code 92de0b64e8f5549ebd4c9f773d8586aa10c6a95b HEAD -- src include tests CMakeLists.txt
cmake --preset dev -DCORERPG_NIMROEL_SOURCE_DIR=/workspace/.corerpg/nimroel -DCMAKE_CXX_COMPILER=g++
bash tests/time19/integration.sh build/time19-functional
d=docs/evidence/ud-03-06-i7/time19-functional
diff "$d/prefixes.sha256" build/time19-functional/evidence/prefixes.sha256
(cd "$d" && sha256sum -c SHA256SUMS)
```
