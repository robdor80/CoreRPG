# UD-03.07 · I0 · D07 — Persistencia segmentada e incremental
Candidato documental G0. Base funcional afc9d7c727723ed6d67a330c80747de0bbc6042b. Depende de D01–D06, UD-02 C01–C08, I7 y D-06-STORE. Alcance I4 P19–P24. Sin implementación, formato binario definitivo ni pruebas nuevas.

## 1. Contraste y brecha
[campaign_persistence.hpp](../../include/corerpg/campaign_persistence.hpp) y [campaign_persistence.cpp](../../src/campaign_persistence.cpp): captura mundo/RNG/Timeline, validación, serialización, restore tipado y migraciones explícitas; límites de raíz, reservas de streams y CRC. No acreditan captura concurrente arbitraria ni guardado incremental integral.
[history.hpp](../../include/corerpg/history.hpp) y [history.cpp](../../src/history.cpp): CRPGHST1, CRPGSEG1, objetos inmutables SHA-256, checkpoint CRPGTIME, CURRENT durable, bloqueo escritor, validación de generación, recuperación sin fallback obsoleto y fallos inyectables. validate_active rechaza agenda y perfil tipado: no reutilizar como si soportase SAVE12/TIME19. Publicación verifica segmentos históricos existentes; medir coste de esa lectura antes de extender a horizontes largos. [persistence_limits.hpp](../../include/corerpg/persistence_limits.hpp): techos versionados y límites antes de asignar. Reutilizar garantías demostrables, no copiar restricciones de perfil sin análisis. Un solo estado autoritativo y un único protocolo de publicación por campaña; no dos CURRENT independientes para historia y estado vivo.

## 2. Modelo lógico
Generación inmutable identificada por campaña, secuencia monotónica y huella de manifiesto. Captura en frontera confirmada única de mundo, reloj, RNG, agenda, historia y recibos. No capturar ejecución transitoria; continuación persistente válida sí. Escritor único, revisión esperada, exclusión de publicación concurrente; lectores fijan generación y permisos. Captura coherente mediante raíz inmutable o barrera demostrada; no asumir thread safety de capture actual. No congelar lógica por cámara. Estado en memoria puede avanzar después de captura solo bajo protocolo que preserve revisión, dirty tracking y resultado durable exacto.
Familias candidatas de segmentos:
| Familia | Contenido mínimo |
|---|---|
| Identidad/población | IDs emitidos, origen, lifecycle, cohortes, balances, filiación, anclas vitales |
| Agenda/continuidad | reloj, RNG/streams, pendientes, terminales, causas, generaciones, cursor, actividad y tránsito |
| Personal | personalidad, fisiología, aprendizaje, memoria, creencias y conocimiento autorizado |
| Relaciones/historia | vínculos, hechos D03, antecedentes, intervalos, referencias y legado |
| Recursos/organización | inventarios, producción, logística, puestos, compromisos, reservas, proyectos |
| Recibos/control | dedup, huellas, watermarks, perfiles, versiones, créditos y dependencias |
Partición por clave/rango estable y dominio, no por cámara ni orden de asignación. Cada registro autoritativo pertenece a un segmento lógico único; referencias cruzadas por identidad estable. Familias son propuesta, no seis archivos obligatorios. Índices/cachés reconstruibles fuera de autoridad; persistir aceleradores solo como derivados verificables y descartables. No omitir estado necesario para continuación exacta.

## 3. Manifiesto y objetos
Manifiesto raíz candidato: versión, campaña, generación, padre/huella anterior cuando requerido por custodia, revisión, tick/frontier, perfil y catálogo/versiones, descriptor de cada segmento, rangos y recuentos, dependencias, límites y huella global. Descriptor: clave lógica, versión de esquema/codec, longitud codificada y decodificada, hash de bytes almacenados, integridad canónica lógica, dependencias y clasificación de retención. Orden canónico, sin claves duplicadas, rangos incompatibles, referencias futuras o rutas externas. No fijar magic, encoding ni algoritmo de compresión aquí. SHA-256 existente candidato para identidad de contenido; CRC histórico no sustituye validación semántica. Hash no autentica por sí solo contra atacante con acceso de escritura; no prometer cifrado ni autenticidad criptográfica.
Objetos inmutables reutilizables solo si contenido, esquema y contexto semántico compatibles. No confiar en nombre de archivo sin verificar. Validar tamaños, aritmética, profundidad, recuentos, límites acumulados y expansión antes de asignar; impedir path traversal, enlaces no autorizados y descompresión descontrolada. Rutas derivadas de identificadores validados dentro de raíz autorizada. No depender de timestamps de filesystem.

## 4. Guardado incremental y publicación
1. Capturar revisión confirmada y conjunto de segmentos modificados. Dirty tracking cubre todas las rutas de mutación, incluidos RNG, agenda, dedup, efectos indirectos y migración. Cambios durante captura pertenecen a revisión posterior; no limpiar marcas de cambios nuevos.
2. Construir objetos nuevos fuera de generación activa, reutilizar objetos idénticos verificados, validar referencias cruzadas y candidato completo. Si no puede probarse cobertura dirty, reconstrucción completa segura o rechazo; nunca omitir cambios.
3. Escribir objetos temporales exclusivos, comprobar longitud/hash, flush durable y publicar nombres inmutables. Sin sobrescribir objetos alcanzables.
4. Escribir y verificar manifiesto nuevo; asegurar durabilidad de objetos y directorios conforme a plataforma antes de publicar puntero.
5. Bajo bloqueo escritor y comparación de generación esperada, sustituir CURRENT atómicamente y confirmar durabilidad según protocolo de plataforma. POSIX fsync archivo/directorio; Windows contrastar FlushFileBuffers y reemplazo existente con pruebas físicas, no asumir garantías idénticas. ACK durable solo tras confirmación. No publicar dos raíces por separado.
6. Registrar generación confirmada y liberar captura/dirty correspondientes; mantener cambios posteriores. Reintento de misma operación devuelve resultado confirmado, no crea efectos de juego. Guardado no consume RNG ni avanza reloj.
Fallo previo a sustitución: raíz anterior intacta; objetos huérfanos no visibles. Fallo después de sustitución o ACK incierto: bloquear nuevas mutaciones/publicaciones hasta recuperar autoridad; no reintentar a ciegas ni restaurar raíz antigua. Si CURRENT corrupto o referencia objeto ausente, error explícito; recuperación de backup solo operación autorizada separada, nunca fallback silencioso. No prometer que cada guardado sea menor: primera generación, migración o cambio masivo pueden requerir escritura completa. Medir bytes realmente escritos y reutilizados.

## 5. Compresión, consolidación y custodia
Compresión sin pérdida por segmento, codec/version declarados, límites de expansión y memoria de trabajo; verificar contenido decodificado. Elegir codec por evidencia CPU/RAM/disco, no dependencia nueva decidida. Consolidación semántica distinta de compresión: solo D05 permite reducción de detalle, preservando causas, IDs, terminales, dedup, filiación, créditos, permisos y referencias activas. No replay de actividades ni reconstrucción de historia desde semilla. Compactar en generación candidata, validar proyecciones y dependencias, publicar con mismo protocolo. No modificar segmento activo in situ.
GC por alcanzabilidad desde CURRENT, generaciones retenidas, backups autorizados, lectores/capturas fijados y operaciones pendientes; exclusión con escritor, validar conjunto antes de eliminar. Si duda, conservar. No borrar evidencias G8 ni ramas de custodia. Objetos huérfanos tras fallo pueden recuperarse o eliminarse solo tras demostrar no alcanzabilidad. Política de retención de generaciones y cuotas pendiente D08/G0; no eliminar historia imprescindible por antigüedad. Medir espacio total del almacén, raíz lógica, objetos compartidos, temporales, backups y pico durante compactación. No confundir delta pequeño con cumplimiento de archivo C07.

## 6. Restore y migración
Leer CURRENT una vez bajo protocolo de generación fijada; validar manifiesto, campaña, perfil, versiones, tamaños y grafo de referencias. Verificar todos los objetos necesarios, streaming acotado cuando posible, reconstruir candidato aislado y comprobar invariantes globales D02–D06, reloj/RNG, agenda, balances, dedup, causas y permisos. Índices derivados se reconstruyen determinísticamente; caché inválida no altera autoridad. Publicar destino en memoria solo tras validación completa; cualquier error deja destino anterior intacto o sesión cerrada, nunca estado parcial. No ejecutar efectos ni resolver pendientes durante decode. Continuar desde cursor y generación confirmados; invalidar tokens HOST conforme contrato, sin modificar ABI aquí.
Mantener lectores y perfiles históricos, incluido SAVE12/TIME19 optativo, sin reinterpretación. Nuevo formato optativo, versión explícita y rechazo de desconocidos. Migración desde snapshot histórico validado: fuente inmutable, candidato nuevo, reconciliación de reservas D04 y procedencias D05, comparación de proyección/continuación, publicación separada y evidencia. No inventar hechos, edades o vivos desconocidos. Migración fallida conserva origen. No prometer downgrade si se perdería semántica; exportación antigua solo si representable y validada. D08 fija matriz exacta de formatos/fixtures y criterios de migración.

## 7. Presupuestos
C07 heredado: 10k RSS/WS incremental <=256 MiB incluyendo captura, raíces coexistentes, buffers, índices y restauración según protocolo; archivo <=128 MiB; save durable y restore p95 <=3 s cada uno; avance 64 p95 <=10 ms/p99 <=25 ms. D05 admisión conjunta tipado 64, agenda 64, orígenes 32, raíz técnica 256 MiB; no elevar techos ni reinterpretar admisión como rendimiento. G8 margen 11,609375 MiB. Para formato segmentado medir tamaño lógico completo de generación recuperable (objetos alcanzables únicos más manifiesto), delta escrito, total físico retenido y pico temporal por separado. Propuesta conservadora: aplicar techo de archivo a generación recuperable completa, no solo delta; D08/G0 debe ratificar alcance exacto respecto a historia archivada y límites de almacén, sin relajar C07 por defecto. Si historia imprescindible supera capacidad, presión explícita y política autorizada, no borrar ni esconder bytes.
Medir guardado inicial, sin cambios, cambio disperso, cambio masivo, compactación, restore y recuperación de fallo; bytes leídos/escritos/reutilizados, coste de hash/codec/validación/reconstrucción, memoria privada/solicitada y WS/RSS. Mantener series contractuales I7 y datos crudos; no declarar optimización hasta evidencia. Evitar revalidación global por cada delta solo si protocolo de integridad/custodia y detección de corrupción demuestra garantías equivalentes; no omitir validación completa en restore.

## 8. Oráculos candidatos — NOT_RUN
| ID | Escenario | Resultado |
|---|---|---|
| PS01 | Lectores y perfiles históricos | Semántica y fixtures preservados |
| PS02 | Captura con agenda/continuación y cambios posteriores | Frontera coherente, dirty posterior conservado |
| PS03 | Guardado inicial y delta disperso | Misma proyección que referencia completa; reutilización medida |
| PS04 | Mutación indirecta de RNG/recibo/reserva | Dirty completo, sin pérdida |
| PS05 | Fallo antes de objeto/manifiesto/CURRENT | Raíz previa íntegra |
| PS06 | Fallo tras reemplazo y ACK perdido | Recuperar autoridad o bloquear, sin doble efecto |
| PS07 | Dos escritores y lector fijado | Conflicto seguro, generación coherente |
| PS08 | Objeto ausente/corrupto, hash o longitud inválidos | Rechazo, sin fallback silencioso |
| PS09 | Versión desconocida, expansión excesiva, ruta inválida | Rechazo antes de asignación peligrosa |
| PS10 | Referencias cruzadas, ciclos prohibidos, IDs duplicados | Validación global, destino intacto |
| PS11 | Restore y reconstrucción de índices | Igual continuación, RNG y consultas autorizadas |
| PS12 | Migración SAVE12/TIME19 y reserva incompleta | Origen intacto, reconciliación o rechazo |
| PS13 | Compactación con referencias fijadas | Causas, créditos, dedup y permisos conservados |
| PS14 | GC con lector, backup y huérfanos | No eliminar alcanzables |
| PS15 | Replay antiguo y proceso vital activo | Sin duplicado ni reejecución |
| PS16 | Cuota/overflow/fallo de asignación | Rechazo recuperable, sin publicación parcial |
| PS17 | 10k captura y raíces coexistentes | C07, métricas completas |
| PS18 | Historia prolongada y cambio masivo | Crecimiento y límites explícitos, sin pérdida semántica |
| PS19 | Fallos multiproceso POSIX/Windows | Durabilidad contrastada por plataforma |
| PS20 | Compresión y guardado sin cambios | Equivalencia exacta y coste medido |
D08 consolida con LV/VE/DM/HM/SC, UDA09/10 y regresiones .04–.06. No pruebas ejecutadas.

## 9. Decisiones y límites
Candidatos G0: objetos inmutables, manifiesto único, publicación atómica, dirty tracking por segmento, compresión sin pérdida opcional, GC por alcanzabilidad y migración explícita. No fijar wire, codec, tamaño de segmento, política de backups, API ni implementación de bloqueo. Brecha crítica: HistoryPersistence actual excluye agenda/perfil tipado; extensión integral requiere demostración, no simple activación. Pendiente probar captura coherente, cobertura dirty, durabilidad Windows, coste de validación y alcance C07 de archivo segmentado. D08 pendiente. Auditoría conjunta PGAD G0; Control Maestro ratifica. No fusionar ni iniciar D08.
