# UD-03.07 I1.P02.2–P02.4 — diseño de representación y mapa de escritores
Base P02.1: 1753bb4639265ef33ab5fadaa24a1c54d17608a5 (PR #85); P01 ratificado. PGAD vigente consultado. Alcance autorizado: P02.2, P02.3, P02.4; no P02.5 ni P02.6.

## Representación candidata de ejecución (NO contrato de persistencia)
Ejes independientes cronología, maduración y biología. Cada eje tiene coordenada no negativa i64, tasa i64 no negativa en subunidades/tick, máximo i64 y denominador u32 no nulo, fijo por perfil/version. El valor real es numerador/denominador; tasas racionales expresables en esa unidad se representan exactamente. El cociente y resto se calculan al consultar, no al avanzar. Una tasa de denominador distinto solo es admisible si su conversión al denominador fijo es exacta; no se cambia la unidad en ejecución. La cronología de procedencia desconocida no tiene ancla, pero reserva su identidad; conocidas requieren fuente y estimadas fuente + precisión. No se fabrica un nacimiento.

Configuración canónica CRPGDEV v1 (bytes de configuración, no campos de estado):
- 8 bytes de cabecera ASCII CRPGDEV y versión 1; número de perfiles LE u16 (1..256).
- Por perfil ordenado por ID: id u64, versión u32, tipo longitud u8 + bytes (1..64).
- Tres ejes en orden fijo: subsistema u32, denominador u32, tasa i64, máximo i64, cantidad de umbrales u8, cuatro i64 umbrales (cero en sufijo), unidad longitud u8 + bytes (1..64).
- Número de puertas u16 (0..256); por puerta ordenada por acción: acción u64, primera etapa u8, última u8. Intervalo inclusivo de etapas confirmadas.
- La cadena es idéntica a la declarada en el manifiesto sellado inmediatamente anterior al sufijo CRPGVIT; la fuente de confianza autoriza cada admisión concreta y cada modificación. No se asigna un número TIME ni se añade un tag a esta entrega.

Cada perfil tiene hasta cuatro cruces por eje de progreso (cinco bandas), sin cronología por etapas. Se cubren modelos sintéticos de maduración temprana/longevidad y escalas 1/3 y 1/7, sin universo particular. Un quinto umbral se rechaza; no se trunca ni promete soporte arbitrario. La indización vigente de agenda admite estos cruces sin nueva cola. La etapa es popcount de lados confirmados; dos cruces en un tick conservan dos recibos en orden estable. Un acto sujeto a puerta no puede usar la etapa anterior ni la anticipada cuando hay un cruce ya debido. Se conserva el orden histórico de AgendaClass; control terminal 0 prevalece. Un fallecimiento P01 congela la proyección en ese tick, elimina wakes futuros y libera exclusivamente sus reservas de cruces; conserva recibos anteriores.

## Cargos y límites
- Cada ancla reutiliza cargo exacto vigente 136 bytes; cada cruce reservado 106 bytes (28 cabecera + 33 payload + hasta 9 causa + 36 recibo). El perfil se carga por su binding exacto, adicional al cargo de manifiesto ya existente: conservador hasta que P02.5 determine el layout definitivo.
- Por individuo: 64 bytes lógicos provisionales (ID 8 + perfil 8 + fuente 8 + precisión 8 + última causa 8 + origen 1 + tres slots 12 + estado terminal 1 + tick terminal 8 = 62, dos bytes de margen). Petición de tasa pendiente: 16 (ID u64 + generación esperada u64); se libera al recibo terminal. No es estimación de RAM ni layout de disco.
- Cuota conjunta con reservas H02, IDs, anclas, cruces y ledger antes de publicar la activación; candidato privado de Timeline, sin alterar campaña si falla. La activación se limita al prefijo sellado inicial y no admite alias de anclas ni cambios directos pendientes sobre esos ejes. Los cambios de tasa revalidan generación, autoridad, límites y ausencia de dependencia; el reloj se valida ante cada frontera. Un índice ordenado por último tick representable evita escaneo por tick. Los cambios hacen rekey sin reserva nueva del índice; muerte retira como máximo tres slots por sujeto. No se eleva ningún límite C07/D05.

## Mapa de escritores y lecturas
| Ruta vigente | Control candidato |
|---|---|
| Root::activate / Seal | Se conserva P01; la activación runtime posterior exige binding exacto + autorización por individuo y prefijo estable. |
| Campaign::enroll_temporal / Timeline::enroll_temporal | Bloqueo de identidad vital, incluso desconocida; alta runtime solo por Root con candidato privado. |
| Campaign::schedule / Timeline::apply_temporal_change | Cambios de cronología, límites, signo, suscripciones y aliases prohibidos; cambio prospectivo del progreso vinculado a generación al admitir, revalidado al ejecutar. |
| Timeline::execute_crossing | Única fuente de cruces; registra última causa confirmada; no muta aprendizaje ni concede permisos. |
| Campaign::advance / Root::dispatch_vital | Comprueba horizonte de representación antes de cada movimiento real del reloj, también fronteras sociales y control vital. |
| Root::commit terminal P01 | Único origen terminal: congelación y cancelación de cruces en sección no asignadora después de publicación indivisible H1; no se altera fuente ni reserva P01. |
| TypedState / Campaign::apply/admit / AgendaTransfer | Las acciones declaradas por perfil se revalidan sobre etapa confirmada; hecho terminal P01 no depende de la puerta. |
| project_decision / effective / stage_allowed | Puerta adicional AND, sin cambiar competencia, autoridad, consenso, disponibilidad ni demás oráculos. Reevalúa mediante wake_crossings del pack vigente; no premio automático. |
| organization_available / continuity | Selección, ejecución de curso y capacidad comprueban puerta; evaluación sigue exigiendo actividad y recibo de práctica. |
| project_condition / task_capacity | Conversión a unidad declarada y escala decimal 0..3, redondeo hacia abajo a la salida, rango i32 comprobado; exactitud interna intacta. Leer no otorga cambiar. |
| decision_view / intention / coverage / staffing_report | Revalidación de permiso vital además de la autorización histórica; lectura de exacto desconocido no inventa edad. Los actos observables legítimos son distintos de divulgar los campos privados. |
| capture / serialize_once / checkpoint / restore_bonds | Cierre fail-closed con desarrollo activo: no generar ni restaurar imágenes incompletas sobre esa raíz. P02.5 debe habilitar la custodia y continuidad; esta entrega no las certifica. |

## Delta prospectivo de matriz
Se mantiene sin modificación cada una de las 131 filas de la matriz wire vigente (incluidas las versiones y goldens existentes). Candidato runtime optativo, ningún nuevo portador, versión, tag, campo de ancla o recibo ni cambio de interpretación de los formatos históricos. Para raíz activa con desarrollo, todas las rutas de emisión de imagen deben rechazar (no serializar como si fuese una raíz P01); no hay nueva combinación de lectura/restauración válida hasta P02.5. El binding de configuración usa el canal de manifiesto existente; no sustituye estado, procedencia individual ni generación pendiente. P02.5 requiere su propia matriz exacta, custodia, migración y rechazo cruzado, antes de su código. Esta decisión no ratifica persistencia ni los oráculos LV06/LV12.

## Evidencia y frontera
Casos focales en tests/time19/development.cpp. Las mediciones reales de RAM, recuperación multiproceso del desarrollo, presupuesto G3/G4, regresión integral y auditoría Data siguen en los paquetes/puertas previstos; no se adelantan. Sol Alto, sin Codex ni MSI. Entrega candidata, pendiente de evaluación técnica, CI y auditoría P02 integral tras P02.6.
