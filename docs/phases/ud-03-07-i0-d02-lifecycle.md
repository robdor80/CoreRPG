# UD-03.07 · I0 · D02 — Modelo del ciclo vital
Estado: candidato documental, sujeto a G0. Base funcional afc9d7c727723ed6d67a330c80747de0bbc6042b. Depende de [D01](ud-03-07-i0-d01-inventory.md), UD-02 C01–C08 y contratos .04–.06. Sin código ni cambios de wire. Alcance P01/P02 y obligaciones de interfaz P06; D03/D04/D05/D06/D07/D08 concretarán sus propios contratos.

## 1. Autoridad y configuración
Core posee identidad, tiempo, estado y transiciones confirmadas. Pack declara perfiles vitales versionados, unidades, etapas, umbrales, tasas, capacidades, causas permitidas y política de mortalidad; HOST solicita hechos autorizados, nunca escribe edad o muerte directamente. No dependencia de cámara, FPS, LLM o nombres de producto. Perfil optativo por campaña y tipo: deshabilitado (semántica histórica), edad y etapas sin reproducción, ciclo completo (dependiente D04). Deshabilitar reproducción no deshabilita envejecimiento ni muerte si el perfil los habilita. Entidades no biológicas pueden carecer de perfil o usar etapas propias. Ninguna edad humana universal, duración de gestación ni expectativa de vida codificada en Core. Cambiar perfil exige migración explícita, no reinterpretación silenciosa.

## 2. Ejes ortogonales
| Eje | Semántica |
|---|---|
| Identidad | EntityId emitido e inmutable; nunca reutilizado, incluso tras muerte/archivo. Un latente agregado sin ID no es un individuo identificado. |
| Lifecycle tipado | active/inactive/deceased existente. Inactivo no significa menor, enfermo, latente ni fallecido. Fallecido es terminal para este modelo. |
| Edad cronológica | Tiempo de campaña transcurrido desde origen vital acreditado, o edad inicial con ancla y procedencia. No usar reloj real. |
| Desarrollo | Etapa derivada de perfil y progreso de maduración; no equivale a edad cronológica ni rango profesional. |
| Envejecimiento | Progreso biológico independiente, con tasa declarada y modificadores autorizados; no implica deterioro universal ni muerte automática salvo regla explícita. |
| Fisiología | Medidas y capacidades de .05; no duplicar hambre, recuperación, lesión ni aptitud. |
| Residencia/fidelidad | Localización, materialización y archivo son ejes separados. Cambiar nivel no reinicia edad ni historia. |

## 3. Modelo lógico candidato
Registro mínimo conceptual: identidad, referencia/version de perfil, ancla cronológica (tick, edad inicial, procedencia), anclas de desarrollo/envejecimiento cuando habilitadas, etapa confirmada o derivable, última transición causal y estado terminal si procede. No fija layout, tipos wire ni tamaño. Edad inicial desconocida se conserva desconocida, no cero; edad estimada se marca como tal con fuente y precisión, sin fabricar nacimiento. Origen anterior a época se representa mediante edad inicial no negativa, sin ticks negativos ni underflow. Nacimiento real en campaña fija edad cero al tick confirmado; admisión de adulto no es nacimiento. Perfil de longevidad, maduración o tasa cero puede representar especies longevas o estasis sin reglas de producto en motor.

Edad cronológica en unidades enteras canónicas = edad en ancla + diferencia de ticks convertida mediante escala racional validada; cálculo exacto o redondeo explícito y estable, sin floats dependientes de plataforma. Edad no decrece. Progreso biológico se integra por tramos de tasa entre anclas; cambio de tasa conserva prefijo y valor en frontera. Aritmética comprobada, rechazo atómico si desborda; no wrap ni saturación silenciosa. Límites y unidades declarados. La etapa es función de umbrales ordenados y progreso; cruzar varios umbrales produce transiciones causales ordenadas, no omite efectos obligatorios. Etapas irreversibles en modelo básico; rejuvenecimiento narrativo, resurrección y viaje temporal quedan fuera, no se simulan cambiando IDs ni fechas.

## 4. Integración existente
[temporal.hpp](../../include/corerpg/temporal.hpp) y [temporal.cpp](../../src/temporal.cpp): TemporalIdentity(owner, subsystem), TemporalRule con hasta cuatro umbrales, TemporalAnchor con generación/causa y cruces de agenda. Reutilización candidata de autoridad y anclas, no asumir que cuatro umbrales bastan ni elevar límite. Perfiles con más etapas requieren diseño acotado y prueba posterior; no dividir en subsistemas sin demostrar consistencia. Cruces obsoletos no aplican efectos de generación actual. [physiology.hpp](../../include/corerpg/physiology.hpp) permite enlace de solo lectura al ancla .04; no crear segundo reloj ni segundo estado fisiológico. [physiology.cpp](../../src/physiology.cpp) valida enlace y usa peso temporal en capacidad. [typed_state.hpp](../../include/corerpg/typed_state.hpp) y [typed_state.cpp](../../src/typed_state.cpp) contienen Lifecycle y rechazo de edición de fallecido; no se presume que cubran toda cancelación transversal. [timeline.hpp](../../include/corerpg/timeline.hpp) ordena AgendaKey(due,priority,id), causas y recibos; D03 concreta la fuente vital productiva y el orden vinculante de [TIME19 §2.1 H1](https://github.com/robdor80/CoreRPG/blob/afc9d7c727723ed6d67a330c80747de0bbc6042b/docs/phases/ud-03-06-i7-time19.md#L49-L63); no altera prioridades históricas ni sustituye la autoridad de campaña.

## 5. Transiciones y consecuencias
| Transición | Precondición y efecto |
|---|---|
| Admisión inicial | Perfil compatible, identidad nueva autorizada, edad/procedencia válida; no generar nacimiento histórico auténtico. |
| Avance | Tick monótono; actualizar proyección por anclas, ejecutar cruces debidos con causas y sin escaneo global por tick. |
| Cambio de tasa | Autorización, perfil y generación vigentes; integrar hasta frontera, sustituir tasa prospectiva, invalidar cruces futuros obsoletos. |
| Cambio de etapa | Umbral acreditado; actualizar capacidades/eligibilidad por reglas del pack, no conceder aprendizaje, empleo ni habilidades automáticamente. |
| Inactivación/reactivación | Conservar identidad, edad, anclas, vínculos y autorizaciones, sujetos a sus vencimientos y controles ordinarios de uso; no confundir con muerte; política de actividad y envejecimiento independientes. |
| Fallecimiento | Causa autorizada (edad si regla, enfermedad, lesión u otra causa admitida); único terminal, tick y causa persistentes. No deducir muerte de desaparición, archivo o falta de actualización. |
| Archivo | Solo conforme a reglas de retención y referencias; no borra identidad ni causa terminal, no equivale a muerte. |

La muerte impide nuevos actos, consentimientos y elegibilidad del fallecido desde su frontera efectiva. Conforme a [TIME19 §2.1 H1](https://github.com/robdor80/CoreRPG/blob/afc9d7c727723ed6d67a330c80747de0bbc6042b/docs/phases/ud-03-06-i7-time19.md#L49-L63) y D03 §§4–6, la transición terminal y el conjunto exacto de extinciones, retirada de ambas aristas por intervalo, invalidación de ofertas, votos, declaraciones, confirmaciones y permisos dependientes, recibo y revisiones se publican indivisiblemente en la misma raíz. No queda un intervalo protegido abierto ni una autorización dependiente utilizable aunque pertenezca al superviviente. Muerte desde activo o inactivo; ausencia reversible y retorno no extinguen. En la frontera vital, control 0 y ID global ordenan el hecho; ningún dependiente adelanta un hecho ya debido. Efectos confirmados anteriores se conservan. Si el trabajo excede presupuesto, preparar privadamente por tramos o suspender en la raíz previa segura; nunca publicar barrera sin el mínimo indivisible H1. Solo las obligaciones adicionales de actividad, recursos, compromisos, puestos, custodia y otros dominios pueden resolverse por continuaciones posteriores con revalidación; no atribuirles efectos automáticos, ni transferir propiedad, autoridad o conocimiento. D04 fija conservación demográfica y filiación; D05 retención histórica; D07 durabilidad. No afirmar que CompositeTransaction ya cubra estas operaciones.

## 6. Desarrollo, aprendizaje y autonomía
Etapas habilitan o restringen actividades según capacidades y reglas del pack. Educación, entrenamiento, habilidades y maduración social son resultados de actividades y experiencia acreditadas de .05/.06, no premios automáticos por edad. Dependencia/cuidado/tutela se expresan mediante relaciones y compromisos autorizados; no imponer familia humana ni calendario escolar universal. Un cambio de etapa puede despertar reevaluación selectiva de autonomía, no ordenar conducta ni escanear todos los NPC. La información visible se limita a hechos observados/autorizados; edad real, salud y causas privadas no se filtran por inferencia de motor.

## 7. Invariantes y oráculos candidatos
| ID | Caso | Resultado exigido |
|---|---|---|
| LV01 | Perfil deshabilitado y save histórico | Semántica y trazas históricas preservadas. |
| LV02 | Nacimiento, admisión adulta, edad desconocida | Tres procedencias distintas; no nacimiento ficticio ni edad cero por defecto. |
| LV03 | Avance partido vs continuo, mismo modelo/entradas | Igual edad, etapa, causas y efectos confirmados. |
| LV04 | Cambio de tasa, estasis, tasa cero, cruces múltiples | Continuidad exacta, orden estable, sin doble transición. |
| LV05 | Overflow, perfil inválido, umbral desordenado | Rechazo sin mutación de estado, reloj, RNG ni recibos. |
| LV06 | Guardado antes/en/después de cruce y restauración | Igual prefijo y continuación; sin duplicados. |
| LV07 | Inactivo/reactivado, cambio de fidelidad | Identidad y anclas preservadas; no reinicio. |
| LV08 | Muerte desde activo/inactivo, actividad simultánea, varios sujetos de causa común, ausencia/retorno, reintento y recuperación | Una clave de control 0 por hecho, ningún dependiente adelanta lo debido; prefijo intacto; estado y extinciones/invalidez H1 indivisibles, superviviente sin facultades dependientes, ausencia conserva vínculos; mismo recibo/ID al repetir, reservas adicionales resueltas una vez. |
| LV09 | Edad habilita aprendizaje | No crédito sin práctica/actividad acreditada. |
| LV10 | Dos perfiles sintéticos de distinta longevidad y etapas | Mismo motor, reglas diferentes, sin nombres de producto. |
| LV11 | Consulta no autorizada | Sin fuga de edad privada, salud ni causa. |
| LV12 | Migración de perfil incompatible | Rechazo o migración explícita validada; no reinterpretación silenciosa. |

Oráculos de referencia pequeños independientes, regresión acumulativa .04–.06, pruebas de frontera y recuperación multiproceso. Escala y presupuestos heredados D01, concretados en D06/D08; no nueva certificación. UDA09/UDA10 permanecen vigentes. Todos los casos son criterios propuestos, NOT_RUN.

## 8. Decisiones y pendientes
Se propone separar cronología, maduración y envejecimiento; perfiles optativos, muerte terminal, aritmética entera y proyección por anclas. Son decisiones técnicas candidatas sujetas a ratificación G0. No se fija wire, API, número de umbrales soportado, política reproductiva, distribución de mortalidad, esquema de filiación ni algoritmo de persistencia. D03 debe resolver fuente auténtica, idempotencia y frontera causal; D04 demografía; D05 retención; D06 presupuesto; D07 persistencia; D08 pruebas/migración. No se ha implementado ni ejecutado prueba alguna. Auditoría conjunta G0 conforme a PGAD; no fusionar ni iniciar D03 sin autorización.
