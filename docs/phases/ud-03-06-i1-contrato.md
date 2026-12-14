# UD-03.06 I1 · Contrato técnico y preflight G1

Base `d0557ff30075670b7048fdc49bb47833c9e1a8bb`. Rigen [G0](https://github.com/robdor80/CoreRPG/pull/72#issuecomment-7693119339), D05 y los contratos C01–C08. Gate G1 pendiente de evidencia y ratificación.

## Política de almacenamiento y formato

El perfil optativo de autonomía usa SAVE10/CRPGTIME12. TIME12 conserva la cabecera de 224 bytes del perfil B4. SAVE10 conserva la cabecera extendida de SAVE9. Los dos CRC32C cubren las mismas regiones de sus respectivos marcos. La versión exterior selecciona el perfil antes de interpretar la agenda o admitir tamaños. El bloque personal usa esquema 5, mantiene la proyección B4 e incorpora la sección de autonomía. La ruta residente antigua conserva su política y su imagen canónica. La conversión de copia desde TIME11 valida íntegramente el original con su perfil histórico, vincula el perfil ampliado, comprueba los cargos y conserva los identificadores, el reloj y el prefijo causal. Sólo publica tras verificar el candidato. Los lectores anteriores rechazan las versiones nuevas. Los marcos internos de transcodificación carecen de validez como archivos públicos.

| Perfil | Sección tipada | Agenda con reservas | Orígenes | Archivo raíz |
|---|---:|---:|---:|---:|
| Histórico | 16 MiB | 16 MiB | 32 MiB | 64 MiB |
| Autonomía | 64 MiB | 64 MiB | 32 MiB | 256 MiB |

La admisión conjunta carga cabeceras, CRC, estructura, reserva íntegra de agenda, 16 bytes por stream reservado, sección tipada y orígenes. Cada delta se compara con el resto disponible antes de sumar o multiplicar. Las reservas corporales, sociales, episodios y receptores se incluyen aunque todavía carezcan de bytes materializados. El lector aplica también los límites más estrechos del llamante antes de reservar. Las cuotas de orígenes mantienen el mismo valor y las mismas garantías en ambas versiones. Se conservan los límites de conteo. C07 mantiene la referencia de archivo de 128 MiB, RAM incremental de 256 MiB, 10/25 ms p95/p99 por 64 y 3 s p95 en guardado durable y restauración.

## Frontera de decisión y persistencia

| Entrada | Regla |
|---|---|
| Proyección | `Campaign::decision_view` autentica principal=actor y exige frontera estable. Lee perfil propio, memoria concedida por compartimento, metas activas propias y fisiología autorizada. Proyecta referencias sólo si están en el conocimiento del actor. |
| Catálogo | Hasta 32 acciones versionadas, claves de acción únicas y ordenadas. Por cada definición de objetivo se toma la mejor meta local aplicable por prioridad e ID del actor. Los catálogos sobredimensionados se rechazan al activarlos. |
| Filtros | Existencia conocida, credencial recordada, competencia, capacidad, compromisos y ventana. El escritor consulta la capacidad remanente del recurso conocido y aplica `permit` antes de seleccionar o exponer una intención vigente. La salida omite la causa de la denegación. |
| Orden | Clase de obligación, prioridad, suma ponderada y clave lexicográfica de acción, versión, meta y destino. Diez señales. Cada señal y peso pertenece a [−1000, 1000]. El máximo absoluto de la suma es 10.000.000. Una intención vencida, inelegible o de menor clase/prioridad pierde la protección de histéresis. |
| Activación | Wake clase 5 y tag 7, posterior en el tick a control, transferencias y cruces. Payload de 32 bytes (motivo u32, acción solicitada u32, 24 bytes cero), actor de cabecera y hasta una causa. Fronteras futuras, recibo material permitido, necesidad por cruce, conclusión de compromiso y aviso explícito. |
| Propuesta | Una intención por actor. Registro de 56 bytes (actor u64, ID causal u64, acción/versión u32, meta/destino u64, vencimiento/revisión u64). La revisión de una intención retenida puede cambiar sin sustituir el ID. |
| Publicación | El wake terminal tiene recibo neutro. No puede ser causa de tipo `requires_success`. El cursor de propagación marca si aún falta evaluar. La nueva fila y el próximo wake se preparan antes de publicar y avanzar ese cursor. Un fallo conserva la evaluación pendiente y el trabajo anterior. Repetir un ID con la misma solicitud conserva el prefijo. |
| Paridad | La solicitud de una acción concreta y el ranking del NPC pasan por los mismos filtros y revalidación. Elegir y proponer carecen de efectos materiales. |
| Restauración | Verifica descriptor versionado, canon de filas, entidad, meta, ventana y referencias a wake/revisión. Las consultas y las evaluaciones revalidan permisos. |

El esquema 5 añade el descriptor canónico del catálogo y un contador de 4 bytes a la cabecera personal. Las filas de intención se ordenan por actor antes de la cola de recibos de 25 bytes. La reproducción valida por separado el bloque B4 y la extensión y comprueba la imagen canónica completa. El índice de intenciones usa el árbol inmutable existente. El índice de participantes activos deriva de las transiciones de la agenda. El selector no consume RNG. Los presupuestos de acciones, efectos, eventos y decisiones figuran por separado en `AgendaWorkBudget`.

D05 puede operar con catálogo de autonomía vacío. Las campañas con intenciones o wakes requieren el catálogo exacto. Los cambios de semántica de callbacks requieren versionar el manifiesto por el pack. Los cambios externos de disponibilidad o permiso se comunican mediante `Campaign::wake`.

## Fixture activo

R1 y R3 reutilizan la carga profunda G5 en Release con semilla 3505. R3 parte de 10.000 cuerpos, 84.259 episodios, 41.250 valoraciones, 19.999 objetivos y 10.001 anclas. El banco notifica a cohortes de 1.000, 2.500, 5.000 y 10.000 en cuatro ticks consecutivos. Las cohortes se solapan para medir continuidad. Cada residente debe recibir una intención válida. Descanso, práctica y estudio tienen fronteras a 12, 16 y 20 ticks desde la primera señal. Se conservan fronteras pendientes durante 30 escrituras durables y reaperturas, después se drena hasta la última frontera.

El primer catálogo priorizó el estudio para todos por prioridad de objetivo. La segunda corrida escalona la apertura de práctica y estudio para verificar variedad, con la misma densidad, residentes, objetivos y umbrales. Una frontera puede aportar trabajo adicional junto a los avisos externos de la cohorte. R5 emplea el mismo motor y agenda, con 30.000 cuerpos y un ciclo social en el perfil ampliado. Su menor historial por actor hace de R5 un diagnóstico separado del perfil contractual de 10.000.
