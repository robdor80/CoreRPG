# UD-03.04-I1 — Agenda y formato CRPGTIME v4

## API y autoridad

El propietario de campaña opera `WorldState`, `RandomStreams` y `Timeline` con un único escritor, desde la frontera privilegiada de Core. `CampaignPersistence::extended_copy` convierte una copia validada de un snapshot. `restore` o `restore_typed` instala esa copia junto con sus presupuestos. La campaña fuente sigue disponible para rollback y la lectura de CRPGTIME v1–3 conserva el modo histórico. Una campaña v4 vacía continúa en modo extendido.

Ambos modos ejecutan mediante un heap binario indexado por ID. El modo histórico conserva sus APIs, vector de registros, orden `(due,id)`, máximo de 4.096 registros y codificación. En modo extendido, `schedule` recibe una solicitud propietaria y `find(id)` resuelve el registro pendiente o terminal. `records()` sigue siendo la vista histórica. El ID de solicitud es también la secuencia, empieza en 1 y sólo se emite tras completar el alta. Un retry compara la solicitud canónica completa y devuelve `no_change` incluso tras consolidación. Una diferencia devuelve conflicto. La huella consultable es FNV-1a-64 de los bytes de solicitud v4 y se reconstruye de esos bytes. La comparación exacta no depende de la huella.

El heap ordena por tick, clase estable e ID. La clase 1 es la prioridad de las tareas legado y la clase 2 es la prioridad autónoma. La clase 0 está reservada. Una operación neutral tipada puede entrar por cualquiera de las dos clases mediante un productor de confianza. Las cinco operaciones históricas se ejecutan por `ActionEngine` en la clase 1 de campañas legacy. La variante tipada que ejecuta I1 es una transferencia de magnitud positiva entre dos participantes distintos, con actor participante y una dependencia de lectura opcional. Al ejecutar se materializa un único `CompositeTransaction`, con revisión actual, revisión explícita opcional, campaña, ID de solicitud, principal, autoridad, procedencia y tipo de acción. El validador confiable evalúa la misma transacción candidata. La transferencia no consume RNG.

Las causas se ordenan por ID estricto y todas anteceden a la solicitud por ID y por clave de ejecución. Una dependencia de éxito acepta los resultados `accepted` y `no_change`. Una asociación admite un antecedente terminal de cualquier resultado. Todo terminal, incluido un rechazo causal, se conserva con la solicitud original y el recibo. La consolidación retira el nodo del heap y transfiere el mismo nodo al registro terminal sin asignaciones. Los registros terminales siguen disponibles para resolver causas antiguas. La agenda contabiliza el coste del recibo desde el alta. La publicación del efecto por el motor existente va seguida exclusivamente de operaciones sin asignación en la agenda. Un fallo transitorio con prefijo vacío conserva los bytes de la frontera y devuelve la continuación del intento. Si ya hay prefijo, se publica su continuación. Una llamada reentrante desde el validador no puede volver a avanzar, encolar, capturar o restaurar la agenda durante el trabajo activo.

`advance(horizon,budget)` devuelve tick alcanzado, trabajo procesado y próxima clave cuando queda trabajo dentro del horizonte. Una pausa conserva el prefijo, incluso dentro de un empate. El watermark jamás supera el primer trabajo pendiente. La siguiente solicitud al tick actual debe ser posterior por clave a la frontera. El caller utiliza entradas a los mismos ticks para comparar particiones. El máximo tick es uint64 máximo.

## Presupuesto conjunto

V4 conserva la política de recursos del modo opt-in. Su techo inicial es 65.536 pendientes, 64 causas por solicitud y 16 MiB de presupuesto de registros. El contador de terminales está acotado por este presupuesto y la longitud mínima de registro, no por el antiguo límite de 4.096. Cada pendiente reserva sus futuros 28 bytes de recibo. El valor configurado de streams reserva 16 bytes por stream; únicamente se guardan streams abiertos. El total reservable se carga contra el límite global, con máximo histórico de 64 MiB por defecto. Los límites de sección SAVE tipada y procedural y los límites estructurales históricos siguen vigentes.

La reserva se instala en el presupuesto tipado y la usan edición, transacción compuesta y admisión procedural. En una campaña legacy extendida, WorldState revisa el crecimiento antes de insertar vínculos, definiciones, relaciones, poblaciones, miembros o conocimiento. El coste de texto se contabiliza de forma derivada. El RNG rechaza la apertura de un stream fuera de su reserva y permite reutilizar los abiertos. Un crecimiento que excede la capacidad devuelve un error transitorio al driver de agenda. La política forma parte de la raíz y el lector impone su límite de recursos superior al cargarla.

## Formato binario

Los enteros son LE sin signo. Los offsets están en bytes. El CRC-32C de raíz cubre todos los bytes salvo el propio CRC; el SAVE anidado conserva su CRC y formato. Los huecos reservados deben ser cero. Cualquier versión, flag, clase o tag desconocido falla de forma cerrada.

| Offset | Campo | Ancho |
|---:|---|---:|
| 0 | ASCII `CRPGTIME` | 8 |
| 8 | Versión 4 | 4 |
| 12 | Flags: 1 opt-in, 2 continuación presente. Válidos 1 y 3 | 4 |
| 16 | Política de orden 1 | 4 |
| 20 | Política de tick opaco uint64, versión 1 | 4 |
| 24 | Longitud del SAVE anidado | 8 |
| 32 | Tick actual | 8 |
| 40 | Pendientes | 8 |
| 48 | Terminales | 8 |
| 56 | Último ID emitido, igual a la suma de ambos conteos | 8 |
| 64 | Tick de la última clave confirmada | 8 |
| 72 | ID de la última clave confirmada | 8 |
| 80 | Clase de la última clave confirmada | 8 |
| 88 | Horizonte de continuación, 0 si no está presente | 8 |
| 96 | Presupuesto de bytes de registros con recibos incluidos | 8 |
| 104 | Streams RNG reservados | 8 |
| 112 | Límite de pendientes | 8 |
| 120 | Nueve límites: bytes de raíz, vínculos, streams, definiciones, relaciones, poblaciones, membresías, bytes de identificador de definición y hechos de conocimiento | 72 |
| 192 | SAVE v1–5, según perfil | Variable |
| tras SAVE | Solicitudes pendientes por ID ascendente | Variable |
| tras pendientes | Solicitudes terminales con su recibo, por ID ascendente | Variable |
| final | CRC-32C Castagnoli, init y xor final `0xffffffff` | 4 |

Los tres campos de la última clave son cero si no hay terminales. La próxima clave de la continuación se deriva de la primera entrada del heap y debe caer en el horizonte. No se guarda el layout del heap o su índice. Los dos registros canónicos forman una partición exacta del intervalo `[1,last_id]`.

Cada solicitud comienza con ID, tick y actor (8 cada uno), clase, tag de payload, contador de causas y cero reservado (1 cada uno). Sigue el payload y luego las causas. Cada causa ocupa 9 bytes (ID de 8, tipo de 1. Éxito obligatorio es 1, asociación es 2).

- Tag 1, acción histórica. Cuatro uint64 con operación y tres operandos. Tags de operación 1–5 de CRPGTIME v1–3: colocar entidad, quitar vínculo de contención, añadir relación, quitar relación y tirada. Los operandos sin uso son cero.
- Tag 2, transferencia tipada versión 1. Identidad de campaña de 16 bytes. Nueve uint64 en orden: principal, autoridad, procedencia, tipo de acción, revisión esperada, origen, destino, dependencia de lectura y magnitud. Siguen el flag de revisión (0 o 1) y las longitudes de las claves de débito y crédito (cada una de 1 byte). Una revisión ausente tiene valor cero. Cada clave es texto ASCII imprimible sin espacios de 1–64 bytes y la dependencia ausente es cero.

El recibo ocupa 28 bytes. Los primeros cuatro octetos son estado de `TimedState` (1 aceptado, 2 sin cambio, 3 rechazado, 4 rechazo causal), rechazo histórico, estado tipado y flag de tirada (0 o 1). Tres uint64 contienen las revisiones anterior y posterior y el valor de tirada. El valor ausente es cero. Los códigos de rechazo y estado conservan sus códigos Core y el código 0 significa `none` u `ok`.

El lector comprueba tamaños y recuentos antes de reservar. Valida CRC, el codec Core, el perfil, las solicitudes, los recibos, el orden, la precedencia causal, la secuencia de revisiones y la frontera antes de preparar los tres destinos. History v1 rechaza la envoltura v4 explícitamente. Los campos de persistencia autorizada para interfaces públicas o adaptadores siguen fuera del alcance I1.

## Costes

Altas y extracciones del heap cuestan O(log pendientes), con un índice derivado de cuatro bytes por ID emitido. Las búsquedas canónicas son O(log registros) y se accede sólo a las causas de cada trabajo. El restore reconstruye el heap linealmente tras preparar los registros. La validación ordena los terminales por clave para comprobar revisiones, usa un directorio temporal denso de IDs y recorre las causas una vez. La retención cuesta memoria proporcional al número de hechos y al tamaño de la solicitud. Una solicitud legacy sin causas ocupa 60 bytes pendiente y 88 terminal. La transferencia ocupa 119 bytes más claves y causas, con 28 bytes adicionales en terminal. El presupuesto de examen para una transferencia indivisible sigue ligado al motor compuesto.
