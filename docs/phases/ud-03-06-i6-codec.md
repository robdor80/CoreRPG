# UD-03.06 I6 · SAVE12/CRPGTIME17

El marco TIME17 conserva el encabezado, relojes, agenda, cursores y CRC32C
de TIME16. El SAVE interior conserva la versión 12 y el bloque personal
conserva el esquema 7. El descriptor personal termina en la extensión I6
`1:u32, bytes:u32, contenido`. El contenido admite hasta 16.384 bytes,
excluyendo el prefijo de ocho bytes. La comparación incluye todos los bytes.
La imagen TIME16 se valida con su política antes de crear una copia TIME17.
Los lectores sin catálogo I6 rechazan TIME17.

## Descriptor

Todos los enteros se codifican en little-endian. Los pesos/prioridades con
signo se representan en complemento a dos. Las enumeraciones comienzan en
uno, salvo donde se indica un valor reservado. Los IDs no pueden ser cero,
salvo los opcionales indicados expresamente.

| Registro | Campos en orden | Cardinalidad |
|---|---|---:|
| Cabecera | versión de catálogo:u32, longitud de manifiesto:u16, bytes de manifiesto, número de reglas:u8, número de tareas:u8, número de métodos:u8 | uno |
| Regla | ID:u32, versión:u32, acción de selección I1:u32, definición de meta:u64, ámbito:u64, objeto:u64, clase de causa:u8, clase de disparo:u64, tarea raíz:u32, ventana:u32, enfriamiento:u32, prioridad:i16, revisión requerida:u8 (0/1). A partir de versión 2, nº de alternativas:u8 y pares persona:u64, rol:u16 ordenados por preferencia del catálogo | 1–32 reglas, 0–6 alternativas por regla |
| Tarea | ID:u32, versión:u32, dominio:u8, operación/definición:u32, versión de operación:u32, uso exclusivo I6:u8 (0/1), parámetros:u8 y cuerpo según tipo | 1–64 |
| Método | ID:u32, versión:u32, tarea compuesta:u32, orden:u8, número de hijos:u8, hijos (tarea:u32, precedencias:u32), acción de elegibilidad I1:u32 a partir de la versión de método 2 (cero indica ausencia) | 0–63 |

El manifiesto es obligatorio y ocupa 1–4.096 bytes. Las reglas y tareas se
ordenan por ID. Los métodos se ordenan por tarea, orden e ID. Una tarea
compuesta tiene dominio cero, operación y versión de operación cero y 1–4
métodos. Una tarea primitiva carece de métodos. Dominios de hojas y recibos
`1 I2 actividad, 2 I3 organización, 3 I4 producción, 4 I5 logística`.
Los parámetros de tarea usan `0` para actividad, producción directa y tarea
compuesta, `1` para reposición I5 con nivel objetivo y términos `u64,u64`
seguidos desde la versión de tarea 2 de un indicador `u8` de entrega requerida (0/1), y
`2` para solicitud institucional I3 con instalación y receta `u64,u32`.
El nodo de una hoja de I3 o I5 referencia la tarea y su versión. Las hojas
I2/I4 referencian la acción del catálogo y su versión. Una reposición sin entrega
requerida acredita la solicitud. Con entrega requerida, el hito enlaza la liquidación
I5 con una oferta autorizada. Un nodo dependiente puede incorporar el mínimo de
aprovisionamiento al buscar el plan. La hoja material posterior comprueba existencias
efectivas en la frontera de admisión. La solicitud institucional acredita
la ejecución material mediante el recibo de conclusión I4.

Cada máscara identifica sólo hijos anteriores. Los hijos tienen orden
declarativo, hasta 32 por método. Tareas y métodos suman como máximo 64.
El grafo del catálogo es acíclico y tiene profundidad máxima 8, incluida
la raíz. La clase de causa identifica `1 cruce, 2 actividad, 3 organización,
4 logística, 5 memoria, 6 oportunidad, 7 resultado de ensayo`. Una clase de disparo cero acepta
cualquier tipo válido dentro de su clase. Para un ensayo, los discriminantes del
resultado se toman del recibo I4 y se exige memoria accesible del checkpoint.
Ámbito y objeto cero en una regla
se vinculan a los del acto local que acredita el episodio.

## Actos de agenda

Tag 10, seguido de longitud `u32` del cuerpo, subtipo `u8` y los campos de su
fila. No hay lifecycle exterior para estos actos. La clave y el actor están
en la cabecera común. Las referencias causales exteriores llevan el mismo
orden y codificación que TIME16 y se limitan a cuatro. La clase es decisión
para evaluación, búsqueda y respuesta, control para retirada y cancelación,
y autónoma para el resto. El orden global se conserva.

| Subtipo | Nombre | Campos tras subtipo en orden | Bytes máx. cuerpo |
|---:|---|---|---:|
| 1 | Evaluación | ámbito, objeto, episodio, fin (u64 cada uno), página:u8 | 34 |
| 2 | Apertura | regla:u32, versión:u32, ámbito, objeto, episodio, meta, fin, enfriamiento (u64 cada uno) | 57 |
| 3 | Búsqueda | proyecto:u64, premisas:u64, generación:u32, intento:u8, reactivaciones:u8, examinados:u8, resultado:u8, nº marcos:u8, nº nodos:u8, marcos, nodos | 1467 |
| 4 | Plan | proyecto:u64, generación:u32, nº nodos:u8, nodos | 1038 |
| 5 | Propuesta | proyecto:u64, destinatario:u64, inicio:u64, fin:u64, términos:u32, rol:u32 | 41 |
| 6 | Respuesta | proyecto:u64, propuesta:u64, participante:u64, términos:u32, resultado:u8 | 30 |
| 7 | Hoja | proyecto:u64, acto:u64, generación:u32, nodo:u8, dominio:u8 | 23 |
| 8 | Hito | proyecto:u64, recibo:u64, generación:u32, nodo:u8, dominio:u8 | 23 |
| 9 | Cierre | proyecto:u64, enfriamiento:u64, generación:u32, resultado:u8 | 22 |
| 10 | Retirada | proyecto:u64, propuesta:u64, términos:u32 | 21 |
| 11 | Cancelación | proyecto:u64, generación:u32 | 13 |
| 12 | Hipótesis | proyecto:u64, proposición:u64, ensayo:u32, versión:u32, nº fuentes:u8, fuentes:u64[] | 58 |
| 13 | Revisión | proyecto:u64, hipótesis:u64, ensayo:u64, concesión:u64, resultado:u8 | 34 |
| 14 | Crédito | proyecto:u64, checkpoint:u64, participante:u64, generación:u32, rol:u32, nodo:u8 | 34 |

Los ticks de inicio y la revisión de premisas pueden valer cero. En apertura,
una meta cero solicita crear una meta .05. El recibo común de apertura
aceptada conserva el ID de la meta en su campo de intervención; una
reutilización debe acreditar el mismo ID que el acto. El replay reconstruye
la meta y valida el ID y el salto de revisión. Evaluación admite páginas 0–1. Búsqueda admite
1–3 intentos, 0–2 reactivaciones, 0–64 expansiones acreditadas. Cada página
realiza hasta ocho expansiones. Resultado de búsqueda `0 pendiente,
1 encontrado, 2 inviable, 3 límite, 4 espera, 5 pendiente con alternativa transitoria`. Respuesta `1 acepta,
2 rechaza`. Cierre `1 logrado, 2 expirado, 3 abandonado, 4 rechazado`.
La concesión de revisión puede ser cero para una atribución institucional
implícita vigente. Una respuesta aceptada repite su resultado en el recibo común de agenda.
La admisión de una colaboración exige ese recibo para cada persona y los
términos vigentes. El número de términos es `índice de nodo + 1 + 32 × ordinal de alternativa`.
La propuesta sustituta enlaza la negativa del destinatario anterior y su nueva
ventana exige otra aceptación de ambas personas. Revisión `1 aceptada, 2 rechazada, 3 requiere evidencia`. El ensayo conserva
su resultado en el recibo I4.

Un marco ocupa 52 bytes (tarea:u32, método:u32, precedencias:u32,
siguiente método:u8, siguiente hijo:u8, base de nodos:u8, generación de
premisas local:u32, reservado:u8=0, 32 extremos exclusivos de hijos:u8
en orden de declaración, cero en posiciones sin completar). Se guardan de cero a ocho marcos,
de raíz a hoja. Un nodo ocupa 32 bytes (índice:u8, dominio:u8,
definición:u32, versión:u32, actor:u64, argumento:u64, precedencias:u32,
rol:u16). Se guardan de cero a 32 nodos provisionales o de uno a 32 nodos
de plan. El índice parte de cero. La máscara sólo señala índices anteriores.
El conjunto admite hasta 64 aristas. El argumento opcional cero representa
ausencia. Fuentes: 1–4, únicas y ascendentes. Cada proyecto autoriza hasta 8
participantes y 8 invitaciones vigentes.

## Cargos y preflight

Cada registro se carga antes de publicar. El cargo de agenda es
`28 + 4 + cuerpo + 9 × causas + 36` bytes, incluido el recibo futuro,
también cuando todavía está pendiente. Máximo estructural de búsqueda
1.571 bytes por registro. El descriptor carga hasta 16.392 bytes de tipado
y raíz. Las metas y los efectos personales mantienen el cargo tipado y
las reservas de .05. Las hojas reservan a través de su dominio. Los índices
derivados se miden por RSS y carecen de imagen wire. El tamaño real se valida
contra la cuota de agenda tras sumar cada registro, sin elevar D05. En raíz
se conservan la admisión conjunta, los cargos de streams, CRC y cabeceras.
El archivo durable conserva además su límite independiente de C07.

La puerta inicial comprueba gramática, vectores, límites y corrupción
estructural. La integración con SAVE12 exige migración en copia, igualdad
de capturas, restauración multiproceso y rechazo atómico de imágenes
incompatibles. G6 requiere, además, guardados y restauraciones de estados
reales de P31–P36 en las fronteras descritas en el contrato.
