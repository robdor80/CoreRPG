# UD-03.07 · I1.P01.2 — Contrato técnico de estados vitales
Propuesta de implementación sin cambio funcional. Base afc9d7c727723ed6d67a330c80747de0bbc6042b; inventario 080214238bf8c433b855297ff52a527dcbd46e1c. Orden [Control Maestro](https://github.com/robdor80/CoreRPG/pull/85#issuecomment-8167927819), PGAD v1.0, D02/D03/D08 ratificados. Solo P01.2 autorizado; decisiones técnicas nuevas sujetas a ratificación cuando corresponda.

## 1. Dominio y autoridad
Reutilizar Lifecycle y raíz única de campaña. Perfil histórico deshabilitado conserva semántica y bytes; perfil vital optativo identifica mediante manifiesto versionado el dominio de identidades emitidas, independiente de residencia, carga, edad, relaciones y actividad. No inferir pertenencia de una pareja ni de un NPC visible. TIME19 Seal/Authority::member es punto de integración, no una segunda fuente de estado. Ledger.lives es proyección verificable del estado y prefijo, no autoridad independiente. Activación y restauración del perfil dependiente exigen fuente auténtica y prueba histórica verificables; si faltan, rechazo cerrado. No introducir nuevo enum, reloj, formato, API pública ni ABI en P01.2.

## 2. Tabla de transiciones del dominio protegido
| Origen | Destino | Resultado |
|---|---|---|
| active | inactive | Hecho autorizado causa 2, conserva identidad, anclas, vínculos y reserva |
| inactive | active | Hecho autorizado causa 3, conserva identidad, anclas, vínculos y reserva |
| active o inactive | deceased | Hecho autorizado causa 1, terminal indivisible H1 |
| active o inactive | mismo estado | Nueva solicitud sin transición: rechazo sin hecho ni revisión; repetición exacta de hecho confirmado se resuelve antes por recibo |
| deceased | cualquiera | Nueva transición rechazada; repetición exacta autenticada devuelve recibo anterior |
| cualquier estado | discriminante inválido | Rechazo sin mutación |
Códigos 1–3 son los existentes de Vital::target (bond_wire.hpp), no nuevos códigos de mortalidad. Causa de dominio y evidencia inmutable acreditan el hecho, no se confunden con el discriminante de transición. No cambiar comportamiento legado de TransitionLifecycle, que admite mismo estado vivo. Inactividad no equivale a muerte, enfermedad, edad, migración ni archivo. No conceder automáticamente capacidades, propiedad, conocimiento o aprendizaje.

## 3. Matriz de rutas y obligaciones de cercado
| Ruta | Contrato |
|---|---|
| TypedState::apply(Transaction), detail::edit | Mantener legado; impedir que una ruta accesible sobre raíz protegida publique transición de miembro fuera del escritor vital. No bloquear efectos no vitales legítimos por defecto. |
| CompositeTransaction / EditEntity / LocalReference | Resolver objetivo antes de publicar; conservar protected_edit y verificar alias/creación seguida de edición; no aceptar estado final que eluda reserva. |
| Campaign::apply/admit / Root::enroll | Reutilizar candidato privado y reserva previa; nuevas altas miembro activas conforme implementación existente. Alta histórica inicial de inactivo/fallecido solo por origen confiable y perfil compatible, no fabricar muerte ni nacimiento. |
| TypedState bootstrap/enrollment, procedural admission, materialización | Validar dominio, identidad y procedencia antes de publicar; altas no equivalen a transición. P03/P05 desarrollarán sus operaciones, no aquí. |
| Agenda transfer/transform (agenda.cpp 219–275) | Cuerpos inspeccionados: TransferProperty y AdjustProperty, no TransitionLifecycle. Mantener controles de actor y recursos; revalidar dependencias en ejecución. |
| Logistics (logistics.cpp 865–910) | Cuerpo inspeccionado: AdjustProperty y SetContainment, no transición directa. No calificar como bypass vital demostrado. |
| Bond writer (bond_campaign.cpp) | Única frontera vital protegida candidata: control 0, fuente, serial, conjunto exacto, preparación y publicación conjunta. |
| Restore/seed_bonds/typed persistence | Reconstruir proyección desde corte confiable, comparar estado y reservas; no aceptar bytes válidos como prueba de autoridad. |
| Autonomía, iniciativa, actividad, organización, logística, psicología | Revalidar elegibilidad y dependencia terminal al ejecutar, no solo al programar. Conservar prefijo y recibos. |
| Consultas y proyecciones | Autorización previa, no revelar causa privada ni existencia oculta por error, token, revisión o cursor. |
P01.3 debe demostrar cercado de rutas accesibles, alias y llamadas indirectas; la matriz no afirma cobertura funcional. No modificar rutas internas de transferencia por mera coincidencia de llamada.

## 4. Fuente y protocolo de confirmación
P01.4 localizará implementación productiva o integrará fuente verificable dentro de la autoridad existente, sin tabla de fixtures ni confianza en datos del solicitante. Servicio existente del mismo mundo distinto de sujetos; manifiesto fija fuente, linaje, facultad versionada y dominio. Solicitud conserva serial estable y prueba inmutable; Core valida tupla completa y autorización histórica. Clave externa (linaje, fuente fijada, serial) en biyección con (linaje, ID global de agenda); un conjunto canónico homogéneo por causa y clave (tick, control 0, ID). No retroactividad; coordinar antes de irreversibilidad, retener hasta ACK; si control pasó acordar próxima frontera legal, si incompatible detener/reconciliar. No adelantar dependientes. Reintento exacto autenticado devuelve recibo sin nuevo ID, RNG, revisión ni efecto; conflicto rechaza. Si no puede acreditarse fuente real con interfaces existentes, detener integración y elevar decisión, no simularla ni ampliar wire sin matriz ratificada.

## 5. Atomicidad, capacidad y recuperación
Antes de publicar validar estado, autoridad, orden, capacidad y revisión; preparar raíz privada. H02: A + R <= entry_bytes <=64 MiB, R = 108 por no fallecido del dominio +140 por intervalo heredado vivo +149 por intervalo nuevo vivo +149 por oferta abierta +129 por confirmación retirable +129 por asiento cerrable. Conservar plazas/IDs/revisiones y restantes límites D03/D08; sin doble cargo. Reserva no se libera por ausencia, descarga ni migración. Muerte legítima usa reserva sin hueco ordinario; fallo físico no equivale a garantía de disponibilidad.
H1: tras vencimientos ordinarios, derivar unión exacta desde prefijo, cambiar sujetos, retirar ambas aristas una vez por intervalo, invalidar ofertas/votos/declaraciones/confirmaciones/permisos dependientes, conservar historia, colas, asientos y permisos independientes. Publicar estado, índices, agenda, recibo, revisiones y reservas conjuntamente. Preparación privada por tramos <=64 por dimensión conforme D06, respetar presupuesto menor del llamante, no exponer raíz parcial. Fallo previo conserva raíz; ACK perdido recupera recibo; publicación durable incierta bloquea mutaciones hasta recuperación autoritativa. No declarar durabilidad nueva.
P06 resolverá consecuencias adicionales (actividad, recursos, compromisos, puestos, custodia) mediante continuaciones causales, nunca aplazar mínimo H1 ni permitir actos del fallecido. P02 edad, P03 reproducción, P04 filiación, P05 migración quedan fuera.

## 6. Verificación y puertas
| Caso focal P01 | Traza heredada | Resultado requerido |
|---|---|---|
| Legado y perfil optativo | LV01/LV12 | Semántica histórica; rechazo perfil incompatible |
| Ausencia y retorno | LV07/VE08 | Identidad, vínculos y reserva intactos |
| Terminal desde ambos estados, mismo estado, discriminante inválido | LV08/VE08/09 | Tabla anterior; ningún acto posterior ni publicación parcial |
| Autoridad falsa/ausente, serial repetido/conflictivo, orden | VE01/02/14 | Rechazo cerrado o recibo original |
| Altas y reserva exacta/menos un byte, agotamiento ID/plaza/revisión | DM04/15, VE03/14 | Sin alta parcial; salida mínima garantizada |
| Dependencias H1, varios sujetos, presupuesto por tramos | LV08/VE14 | Unión exacta, prefijo seguro |
| Privacidad diferencial | LV11/VE12 | Proyección autorizada indistinguible ante cambios ocultos; protocolo temporal previo a ejecución |
| Restauración y ACK perdido | VE14/PS12 | Prueba histórica, recibo y reserva íntegros, sin replay |
Casos focales no sustituyen los 100 oráculos ni certifican G1; todos NOT_RUN. P01.5 concretará fixtures y controles independientes; P01.6 ejecutará comprobaciones autorizadas. C07/D05 sin cambios, definición conservadora de archivo completo ratificada. No ejecutar estrés sin parámetros ratificados. Matriz exhaustiva de lectores/perfiles/fixtures y hashes exigida antes de cualquier código dependiente de wire (D08); no se declara completada aquí. Si P01.3/P01.4 requiere tocar wire, detener antes y obtener ratificación de matriz. No cambios HOST, ABI, pins ni formatos.

## 7. Entrega y decisiones
Contrato documental propuesto: reutilizar escritor TIME19 y preservar rutas históricas, no duplicar motor. Nueva solicitud de mismo estado en dominio protegido se rechaza; dedup confirmado precede a esa comprobación. Alta nueva miembro activa conserva regla existente; cualquier extensión requiere justificación. No se acredita fuente productiva ni cobertura exhaustiva de alias todavía. Sin código, pruebas, Codex, MSI, fusión o auditoría integral I1. P01.3 no iniciado.
