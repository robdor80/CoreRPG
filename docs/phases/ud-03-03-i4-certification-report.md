# UD-03.03-I4 — Informe de certificación

> Informe histórico provisional del candidato inicial. P19/P20 fueron resueltas mediante P19-01 y recertificación I4-002. El dictamen y estado actuales se mantienen en el [acta de certificación PC](ud-03-03-closure-pc.md). Se conserva el informe inicial sin reescribir sus mediciones.

**Dictamen provisional.** P01–P18 aprobados en Cloud en el alcance Core y fixtures. P19 (MSI Release) y P20 (compatibilidad histórica integral PC) siguen pendientes. La evidencia de Nimroel en Linux headless cubre el bridge y V001. Las puertas G2/G3 y UDA03 quedan abiertas para auditoría técnica.

## Identidad y puerta de entrada

- I3 posfusión en `main` `fba46cbb515920fb6200b6384ebad5c7c57a1e42`, 6/6 trabajos. [CI 47042452436](https://github.com/robdor80/CoreRPG/actions/runs/47042452436)
- Diseño ratificado `a2522f66354d92cbe5c0887d05f4312d4c608c04`, 12/12 trabajos. PR #49 fusionada sin conflictos en `351549787712e5cb6ab3e21a88cea993487b08a6`, 6/6 posfusión. [PR #49](https://github.com/robdor80/CoreRPG/pull/49) · [CI push](https://github.com/robdor80/CoreRPG/actions/runs/47042733780) · [CI PR](https://github.com/robdor80/CoreRPG/actions/runs/47042739094) · [CI posfusión](https://github.com/robdor80/CoreRPG/actions/runs/47043803913)
- Candidato de ejecución `3d5c676672f46906f547f454eb858a934f0dd7e3`, árbol `edbc98bd7cac3dac265a1562bfa25709e0aa4d1d`. El binario Release de Cloud se construyó con el código C++ de `4262e60db69fb2a3d322282097abe80be6febde8`. Entre ambos SHA cambió exclusivamente el lanzador Python del MSI. El diff de `src/`, `include/`, `schemas/` y las referencias históricas está vacío respecto a la base documental. [CI del candidato de ejecución](https://github.com/robdor80/CoreRPG/actions/runs/47045284997)
- GCC 14.2.0 Release en Linux x86-64, ContentJson y el pack externo fijado `0fdf16925ef6171acc6f4f65c13d134ffd043df3`: 615 PASS. Datos, versión del entorno, seis SHA-256 de los vectores independientes I3, dos CRC32C y huellas de ejecución. [Evidencia Cloud](evidence/ud-03-03-i4/cloud.json)

## Matriz de aceptación

| Criterio | Resultado | Evidencia y alcance |
| --- | --- | --- |
| P01 | PASS Core | `ProceduralIdentity` y `ProceduralSeed` cubren gramática ASCII, cotas, alias, framing, propósito, versión, padding SHA-256 y vectores externos. La CI coteja los mismos valores en MSVC y GCC. |
| P02 | PASS Core | `ProceduralPreview` y los 3 ensayos de 4.096 claves preservan el archive completo, incluido RNG, tick y revisión, con preview repetido e invertido. |
| P03 | PASS Core | `ProceduralCapabilities`, `ProceduralRecipes` y `ProceduralComposition.InvalidPlansAreRejectedBeforeAnyEmission` cubren permutaciones de DAG, ciclos, dependencias/versiones ausentes y cotas. |
| P04 | PASS fixture | Los tres manifests y sus publicaciones se comprueban con descriptores permutados. Dependencias incompatibles y ciclos se rechazan. El perfil sin stock carece de esa propiedad y de la regla asociada. Restore cruzado sobre un mundo activo conserva sus bytes. |
| P05 | PASS Core y fixture | `ProceduralAdmission.PreservesOriginsAcrossMovesDeathAndRestoreAndRejectsStale`. Los tres perfiles conservan el valor adquirido de formación y la revisión tras un reintento exacto. |
| P06 | PASS Core | `ProceduralAdmission` ejercita conflictos mixtos, receta y procedencia por igualdad exacta, permutación y rollback integral. Los vectores I2/I3 se preservan. |
| P07 | PASS Core y fixture | Las visitas A→B/B→A asignan IDs en orden distinto y conservan el origen, el payload y el destino lógico de cada referencia por clave. Un recorrido repetido y uno recuperado conservan los mismos bytes. |
| P08 | PASS Core | `ProceduralAdmission` y `ProceduralReserves` rechazan referencias o bindings incompatibles, dependencias y participantes inválidos, ciclos y reserva fuera de ámbito. El fixture rechaza admisión de residentes antes de publicar la infraestructura requerida. |
| P09 | PASS Core | `ProceduralAdmissionAllocation`, pruebas de asignación de reservas, exhaustión y último efecto, y callbacks con rechazo/excepción. Se compara el estado completo y se comprueba que el rechazo tardío permite reintento. |
| P10 | PASS Core | `TypedSaveBudget`, `ProceduralAdmission.EnforcesExactBudgetIncludingEnvelopeAndReservedStreams` y `ProceduralReserves.BudgetCountsDeclarationMembersRngAndExactFraming` repiten los bordes de guardabilidad y la regresión #27. Los ensayos Cloud de 10k entraron en el presupuesto publicado con el codec real. |
| P11 | PASS Core y fixture | Golden neutral 50 = 2 + 48, consumo insuficiente, cambio de ciclo vital y restore. Aldea/gremio declara 56 y termina con 28 individualizados y 28 latentes. |
| P12 | PASS Core y fixture | Se reejecuta 120/90/100 de I3. Los tres packs reutilizan búsqueda aumentante y oráculo de flujo independiente, verifican capacidad por destino y declaran el déficit. |
| P13 | PASS Core y fixture | Golden SAVE, secciones v1/v2, CRPGTIME, restauraciones en procesos nuevos, archivos truncados/corruptos, origen forjado y downgrade. Los seis procesos I4 incluyen restore cruzado y recuperación del prefijo. |
| P14 | PASS para la frontera actual | `HistoryAndMismatchedTrustedProfilesFailClosed` y `HistoryTest` comprueban rechazo de History v1 tipada, proyección incompleta, raíz y recuperación. Los casos de identidad descargada y migración física se especifican en la auditoría. |
| P15 | PASS Core | `InspectorIntegration`, `ContextSecurity` y regresiones de ObserverView verifican la frontera de conocimiento. El diff no amplía la proyección ni expone origen, seed o contadores a observadores. |
| P16 | PASS Core | Activación opt-in explícita, referencias legacy, reservas sobre grupo legacy con autoridad, mutadores legacy y guardias de presupuesto. |
| P17 | PASS Core y fixture | `ProceduralComposition` rechaza un componente excesivo antes de publicar, conserva un prefijo ante fallo tardío y reanuda en otro proceso. Cada pack I4 repite rechazo tardío de la segunda región, restore y recuperación byte a byte. |
| P18 | PASS fixture | Seed 42, dos propósitos, versión por pack, top 2 bits SplitMix64, 4.096 claves, tolerancia 19–31% por categoría y elegibilidad dependiente de origen. Formación modificada persiste en reintento y restore. |
| P19 | PENDING MSI | Banco P19 preparado. Cloud validó funcionamiento de la carga tipada y guardabilidad a 1k/10k. Faltan protocolo completo, muestras Windows MSI y comparación de rendimiento. |
| P20 | PENDING integral | Core/ContentJson y bridge V001 Linux aprobados en su alcance. HOST requiere ejecución con una autorización exacta adicional en Windows. B04 Windows y su sonda histórica siguen pendientes. |

## Tres perfiles externos

Cada pack tiene catálogo y esquema propios, dos regiones con dependencia explícita de un hub, receta regional y de residente versionadas, y una publicación de admisión con namespace exclusivo. La estación usa instalaciones, turnos especializados y stock de flota. La aldea usa hogares/talleres, asociaciones gremiales y una reserva que mantiene latentes como contador. La ciudad industrial usa depósito, apartamentos, plantas y cooperativas con capacidades, calificaciones y stock propios. La asignación de vivienda y puesto se compara con el oráculo I3. Ocupación, profesión, puesto y afiliación son hechos separados. El hub conserva el papel de autoridad de los dos sectores. El fixture utiliza categorías sintéticas y formación modificable, con biografía e historia simulada fuera del alcance.

| Pack | Residentes | Déficit de vivienda | Déficit de empleo | Stock inicial conservado | Bytes del checkpoint / final |
| --- | ---: | ---: | ---: | ---: | ---: |
| `fixture.station` | 36 | 13 | 15 | 60 | 12.360 / 23.422 |
| `fixture.village` | 28 | 16 | 13 | capacidad desactivada | 10.888 / 20.028 |
| `fixture.industry` | 42 | 15 | 19 | 144 | 14.404 / 27.045 |

Los ocho conteos de categorías por perfil están en el JSON. La aptitud compartida es 100% alta al condicionar por el bit alto de su categoría de origen. La independiente fue 50,73%, 50,56% y 48,95% en estación, aldea y ciudad respectivamente. Las cifras describen la distribución sintética del fixture. Las pruebas ejercitan una segunda región que falla sin mutar el archivo, la misma región reintentada después de restaurar, y el restore incompatible en otro pack. [Proceso de prueba](../../tests/procedural_universes_process.cpp) · [Conteos y SHA-256](evidence/ud-03-03-i4/cloud.json)

## P19 — Rendimiento y guardabilidad

El entorno disponible se identificó como Linux x86-64. El banco oficial requiere el MSI Windows x64 en Release. Los límites de aceptación siguen siendo p95 ≤ 10 ms y p99 ≤ 25 ms para alta ordinaria, alta desde reserva y rechazo a 10k. Working set incremental ≤ 256 MiB, snapshot ≤ 128 MiB, archivo guardable ≤ 64 MiB con la política por defecto, guardado y restore ≤ 3 s. Para escenarios comparables se revisará p95 o RSS > 10% en dos ejecuciones y p99 > 10% repetido. C07 mantiene pendientes sus lotes de avance autónomo y su evidencia independiente.

La sonda Cloud usa 1 calentamiento y 2 muestras crudas por carga. Los tamaños 1k y 10k son entidades totales antes del lote. Para 10k son 8.999 personas, 501 infraestructuras y 500 organizaciones. En las variantes procedurales se prueban 32 altas de dos efectos cada una, un rechazo tardío atómico, un reintento exacto y 64 ediciones tipadas de formación en otra operación. El control neutral usa el mismo esquema y las mismas 64 ediciones con enrollments directos. Las referencias a servicios y organizaciones son tipadas. Los casos de ocupación física y sus efectos de contención se verifican en los tres perfiles de composición. La sonda separa serialización, escritura con flush, lectura más restore, decodificación/validación y staging/publicación. También se reabre el checkpoint desde otro proceso. [Muestras Cloud](evidence/ud-03-03-i4/cloud-measurements.csv)

| 10k en Cloud | Bytes totales | Sección tipada | Sección de origen | Registros de origen | Lectura y restore en proceso nuevo |
| --- | ---: | ---: | ---: | ---: | ---: |
| Alta ordinaria | 4.900.580 | 987.968 | 3.557.329 | 10.032 | 112,30 ms |
| Alta desde reserva | 5.382.625 | 987.815 | 3.889.976 | 10.032 | 142,50 ms |
| Control sin registro | 1.338.731 | 984.576 | 0 | 0 | 30,96 ms |

El CSV conserva bytes de claves, payload e índice de registros, pico RSS, tiempos y cardinalidades de los dos tamaños. El pico Cloud incluye preparación y restore. Las dos muestras Cloud no determinan percentiles de aceptación, memoria incremental MSI ni ausencia de regresión. [Datos y hashes](evidence/ud-03-03-i4/cloud.json)

### Ejecución pendiente en MSI

Usar un laboratorio de trabajo con rutas cortas, Developer PowerShell x64, Visual Studio 18 2026 y los mismos ajustes de CPU/energía durante la sesión. Crear worktrees limpios dentro del laboratorio para el candidato exacto, I3 `fba46cbb515920fb6200b6384ebad5c7c57a1e42`, I2 `6853bb1ee2452a0b925821d73ba3514819d1b9e5` y la base .02 `5b8d100dc188ab8a2aa8e248997d666cfe22aff9`. Reusar caches CMake comprobados de la misma revisión/configuración. Excluir compilación, exportación y diagnósticos externos del intervalo medido.

En el candidato ejecutar el lanzador con rutas de build fuera de los worktrees. Compila o actualiza cada biblioteca Release antes de cronometrar. Fija identidad, configuración, hashes, orden invertido de las dos rondas y 200 observaciones por revisión y ronda para los casos a 10k. Usa un único checkpoint temporal por ejecución; conserva los CSV, resumen JSON y huellas. Verificar los resultados contra los límites anteriores y registrar máximos y extremos. [Lanzador MSI](../../benchmarks/procedural-admission/run_msi.py)

```powershell
python -B benchmarks/procedural-admission/run_msi.py `
  --i2-tree $I2 --i2-build "$Lab/i2-build" `
  --i3-tree $I3 --i3-build "$Lab/i3-build" `
  --i4-tree $I4 --i4-build "$Lab/i4-build" `
  --i4-sha 3d5c676672f46906f547f454eb858a934f0dd7e3 `
  --output "$Lab/admission-evidence"
```

Ejecutar los cinco escenarios del banco reutilizable .01 sobre la base .02 y el candidato I4. Usar ambos binarios ya preparados para las rondas base→candidato y candidato→base; preservar los informes del comparador. `76a7b7b485616d8c4994f384a90f123bf333591d` identifica la referencia histórica .01 y sus resultados publicados. Si se necesita reconstrucción, usar el directorio versionado `reference/` y registrar exactamente qué entradas de laboratorio están disponibles. El comparador reutilizable opera con los informes nuevos. [Banco .01 y comparador](../../benchmarks/dynamic-universe/README.md)

Ejecutar también el banco compuesto existente con 64 efectos a 1k/10k, compilado contra I3 fusionada y el candidato con el mismo Toolset. Registrar la cardinalidad propia del banco, incluido el actor y cualquier entidad fuera del perfil. Comparar transferencia, creación, mezcla y rechazo tardío. El cotejo P19 usa las muestras de ambos bancos y distingue efectos compuestos, altas procedurales y unidades de avance. Una vez custodiados informes, CSV, hashes y diagnósticos, retirar del laboratorio únicamente checkpoints y directorios de build propios que ya no se necesiten. [Banco compuesto](../../benchmarks/composite-effects/)

## P20 — Consumidores históricos

**HOST/Star Trek, PENDING.** El manifiesto de oráculo recuperado en `bae4d6dc294fb13fac6391a132faafe887e4981e` conserva SHA-256 `1d5a8faf6915c8e710de564818b713d654f30b0b1faecc1b6c3efd788ea5acb7` con baseline `d49024854eb0eda5cbbe9c96432e1f995d5bbcca`. El registro verificado contiene tres autorizaciones históricas, incluida I3-002 para `83bbecce496bbdd664caf4ce6871ed951229218f`. El ejecutor oficial y el lanzador I3-002 exigen Windows nativo; la fila anterior tampoco autoriza el SHA I4. [HOST #241](https://github.com/robdor80/Videojuego_StarTrek/pull/241) · [Ejecutor y criterios](https://github.com/robdor80/Videojuego_StarTrek/tree/bae4d6dc294fb13fac6391a132faafe887e4981e/proyecto/docs/architecture/host/evidence/UD-03.02-I3-002)

La orden de ejecución HOST para revisión debe seleccionar `3d5c676672f46906f547f454eb858a934f0dd7e3` y el alcance `f04-historical-validation-only`, con registro nuevo de compatibilidad en un worktree HOST aislado y hash del manifiesto anterior. Mantener el pin histórico `89a0e4fe4c10fb86a03086f09f034fdd0b3d3d98` y el productor del oráculo `63d2401edaf85960b4baaf6b537ae571ba52a439`. Adaptar la configuración del lanzador a la nueva fila y fijar el SHA del worktree HOST, sin sustituir el ejecutor ni el oráculo. Recoger las seis campañas 1–5 a 365 días y 5 a 730, las seis reanudaciones en proceso nuevo, auditoría de 370 bloques y 1.948.872 hechos conforme al protocolo anterior, controles de referencia y estricto, y regresiones F04/F11. La revisión de HOST debe cotejar checkpoints, bytes, hashes y continuaciones. [Registro y lanzador históricos](https://github.com/robdor80/Videojuego_StarTrek/tree/bae4d6dc294fb13fac6391a132faafe887e4981e/desarrollo/integration/f04/tests/compatibility)

**Nimroel, PASS parcial Linux headless; B04 PC pendiente.** Compilé el bridge de `223f1e49adfbc73be6a80c6ce36e7aab506450c2` con override local `FETCHCONTENT_SOURCE_DIR_CORERPG` a Core I4, godot-cpp original `e83fd0904c13356ed1d4c3d09f8bb9132bdc6b77` y Godot 4.7.2. Se reutilizaron `stage_pack.py`, `native_lab.py` y sus scripts originales. El wrapper local seleccionó el binario Godot disponible y pasó la ruta Core explícita al preflight. El campo `core_commit` en la prueba de bridge conserva el literal histórico del pin. La identidad efectiva se verifica en la configuración de enlace y en el SHA-256 del ELF. El stage verificó los nueve archivos del release. Bridge nativo 129/129, diez scripts de regresión, 48 pruebas Python offline, 18 pruebas del empaquetador y V001 en procesos distintos con 16 comprobaciones de escritura y 97 de lectura. Se verificaron reserva, conocimiento parcial, slot/backup, preservación ante rechazos, restauración fría y continuidad RNG. El SHA-256 del payload V001 resultante coincide con el histórico de #96. La misma suite reconstruyó el slot en Linux con el Core histórico de #96, `83bbecce496bbdd664caf4ce6871ed951229218f`. Antes de cargarlo, el slot de 2.099 bytes coincidía con el SHA-256 publicado. I4 realizó la lectura en otro proceso (97/97), y el slot y su backup conservaron esa misma huella tras las pruebas de recuperación. [Informes y huellas](evidence/ud-03-03-i4/cloud.json) · [B04 histórico](https://github.com/robdor80/Videojuego_Nimroel/pull/96)

Para completar la recertificación B04 Windows, ejecutar en workspace consumidor aislado el mismo consumidor y el candidato exacto, manteniendo el pin productivo `4f282863737bcd8f5add401202a9e1064c133672`. Recuperar los insumos aprobados de #96 para la sonda Windows, incluido el runner `replay_b04.py` y la sonda `b04_boundary.gd`; sus SHA-256 están en el acta. Además de los scripts versionados, repetir la sonda de catálogo incompatible, corrupción, truncado, versión futura y lock de publicación. Usar el slot reconstruido con el Core histórico una vez cotejada la huella, y verificar backup y payload de 1.528 bytes contra las referencias ya publicadas. El expediente de #96 señala que el ZIP bruto se custodia fuera del repositorio. [Evidencia B04 original](https://github.com/robdor80/Videojuego_Nimroel/tree/844016d6b9e2d40a92d836632bfe4b132c3b255e/Docs/Certificaciones/UD-03.02-I3-002-B04)

## Auditoría de preparación para segmentación futura

- **Identidad global.** El registro ordena por la clave completa y mantiene un índice por EntityId. El restore rechaza claves o IDs duplicados, perfiles incompatibles y desajustes de bindings y origen poblacional. Una implementación futura deberá mantener unicidad a través de residentes y no residentes, con un watermark de IDs publicados y referencias globales independientes de la ubicación física. [Registro de origen](../../src/procedural_origin.cpp) · [Restore Core](../../src/persistence.cpp)
- **Origen y versiones.** El origen conserva receta y payload exactos aparte del estado adquirido. SAVE v5 versiona sus secciones y encuadra sus bytes dentro del presupuesto total; CRPGTIME publica campaña, mundo, RNG y Timeline coordinadamente. La futura raíz tendrá que comprometer catálogo, versiones, origen, estado y continuidad en la misma generación; migrar entre layouts físicos deberá preservar la procedencia y el resultado del reintento. [Codec y restore](../../src/campaign_persistence.cpp) · [Presupuesto del estado](../../src/typed_state.cpp)
- **Referencias.** Hoy la integridad usa el snapshot completo para validar entidades, relaciones, referencias tipadas, conocimiento y miembros poblacionales. La futura carga parcial necesita un resolvedor de identidad que distinga ausente, archivado y temporalmente descargado, con validación de referencias y políticas de ciclo. El caso nuevo debe leer una referencia a un destino válido fuera de memoria, preservar visibilidad y origen, y rechazar un destino inexistente o de otra campaña antes de publicar. [Validación de carga](../../src/persistence.cpp) · [Registro inmutable](../../src/procedural_origin.cpp)
- **Raíz y recuperación.** History v1 usa una raíz `CURRENT` y objetos identificados por hash en legacy; su límite actual rechaza SAVE tipado. Validar en un diseño posterior una raíz A con un segmento B íntegro pero de otra generación, un segmento ausente y un fallo entre escritura de objetos y publicación de raíz. Tras fallo, reabrir la generación completa anterior o la nueva completa y preservar continuidad. Para migración, cotejar bytes lógicos y siguiente ID antes y después, incluido rollback y doble ejecución. [History](../../src/history.cpp) · [Recuperación y fallos](../../tests/history_test.cpp)
- **Escala.** La preparación actual reconstruye el índice por EntityId y contabiliza un registro canónico completo; las mutaciones tipadas preparan estado antes de publicar. Los límites de tablas y secciones siguen activos. Los datos de 1k/10k permiten estimar bytes por registro en los fixtures; UDA10 en .07 conserva su propia puerta. Quedan por diseñar las garantías de actualización incremental, coste de índice y leyes de retención/compactación.

El cierre PC/headless requiere los resultados P19 y P20, CI del Draft y dictamen técnico. UD-03.04 queda fuera de esta ejecución.
