# UD-03.02 I2 — Correcciones de auditoría

Candidato auditado `0d5625bbd8afa405bdf15c5583725647a9f42eeb`. El acta de la [PR #20](https://github.com/robdor80/CoreRPG/pull/20) identifica el SHA corregido, las mediciones y los resultados por consumidor. La primera serie I2 y su manifiesto se conservan.

## Publicación incierta de History

El punto de decisión es la llamada que reemplaza `CURRENT`. Antes de esa llamada, el mundo se marca como no elegible para activar o recibir un perfil tipado. Una devolución de error tras el reemplazo sigue pudiendo dejar la generación nueva accesible. La marca queda vigente aunque no se haya adoptado la nueva generación en memoria. El inyector `publish_io_after_replace` reproduce un error de E/S tras el reemplazo y `after_publish` mantiene su comportamiento histórico.

Las pruebas cubren ambas interrupciones en migrate, publish y consolidate, con artefactos temporales nuevos. Verifican bytes legacy, generación en memoria, bloqueo de activación y de restore tipado, recuperación fallida y recuperación del nuevo `CURRENT`. Se ejercitan constructores y asignaciones de copia y movimiento, swap y restores legacy. La recuperación no habilita estado tipado sobre History v1. Las copias previas de un mundo legacy son valores independientes y el host tiene la responsabilidad de identificar el mundo autoritativo de una sesión.

## Correcciones de coste en persistencia

La ruta SAVE legacy especializa el mismo parser sin el camino de v4. El preflight ya comprueba política, longitudes, formato y presupuestos. Tras construir los registros se validan las invariantes del mundo sin recalcular los tamaños ya comprobados. La decodificación CRPGTIME transfiere los buffers del snapshot interno al resultado, con independencia del tipo de envelope. CRC32C utiliza una tabla determinista de 256 entradas que conserva el polinomio reflejado y los bytes previos.

`TypedSlot` aloja fuera de línea el puntero compartido solamente cuando existe un perfil. Su rama legacy carece de asignación y de contabilidad de referencias. El tamaño y la alineación se miden directamente por revisión. El recorrido estructural usa las mismas tablas ordenadas. Capturar Timeline sigue copiando su vector a un snapshot detached. Esa copia mantiene el contrato de lectura independiente y aún puede pagar asignación y primer acceso a páginas. El banco permanente conserva el protocolo y sus umbrales. Los controles invierten el orden y ejecutan al menos diez repeticiones por revisión. La consulta estructural se mide en bloques de 128 lotes. Captura y deserialización informan una observación de cada etapa por repetición, sin inferir un percentil poblacional de una sola muestra.

## Diagnóstico aislado de F04, protocolo v1

Los seis casos normativos siguen vinculados a `89a0e4fe4c10fb86a03086f09f034fdd0b3d3d98`. El runner compara `sha` con `core-history-revision.txt`. El verificador comprueba además la lista de revisiones autorizadas, los hashes del contrato y la procedencia de las aceptaciones antiguas. Un candidato nuevo no cumple esos controles de autorización por construcción.

El protocolo `UD-03.02-I2-F04-differential/v1` usa un CMake externo al repositorio HOST. Compila fuentes F04 intactas y el Core del checkout limpio con su SHA real. Comprueba dicha identidad ejecutando `sha`. Valida los seis oráculos con el verificador original y el SHA histórico autorizado para los insumos. Identifica por separado la revisión que generó el oráculo completo, la revisión autorizada de HOST y el candidato que se ejecuta. Cada oráculo se copia con creación exclusiva. El binario original de campaña verifica cada bloque y el futuro de siete días, otro proceso reanuda esa campaña y el auditor original compara todos los hechos archivados. Se vuelve a verificar el oráculo original y la copia. El runner oficial se ejecuta sin alteraciones y su resultado se conserva aparte.

Para certificar este SHA en HOST, el propietario del contrato debe autorizar una entrada de compatibilidad candidata vinculada al SHA real y a la huella del manifiesto, manteniendo las tres identidades y las huellas de los oráculos originales. El runner y el verificador oficiales requieren una vía explícita para esa entrada o una transición nueva revisada como la ya usada por F04/F11. No se cambia el pin de producto ni se promueve el ensayo externo a aceptación oficial.
