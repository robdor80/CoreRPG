# Transferencia, arquitectura y validación experimental
Fecha 2026-12-02. Propuestas propias, no contrato ni encargo funcional. Base ac678a8b9d1e2bf3eb9a2463fe9753d050fadc5c. No experimentos ejecutados. Fuentes: [UD-02 fijado](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md) leído directamente C01–C08; [control maestro](../../control/ud-id-control-maestro.md), [diseño .03](../../phases/ud-03-03-procedural-admission.md), [transferencia #21](../../proposals/inv-01-02-dwarf-fortress-implementation-design.md). No auditoría integral del código ni de los consumidores. Los documentos pueden tener estados históricos: prevalecen las actas certificadas y coordinación. INV14/14.01: alcance de orden, especificación versionada no localizada en ruta tentativa; coordinación pendiente, no inventar contrato.

## 1. Contraste sin duplicación
| INV | Ya previsto según inventarios/control | Aporte específico de INV09 |
|---|---|---|
| [01](../INV-01_Dwarf_Fortress/README.md) | rasgos, episodios, relaciones y hechos | distribución multivariante validada, estabilidad/cambio y calibración |
| [02](../INV-02_Stanford_Google/README.md) | recuperación contextual, reflexión, planificación, LLM no obligatorio | frecuencia de recuperación acotada, diferenciación procedimental, procedencia de evidencia correlacionada; no nuevo motor de reflexión |
| [03](../INV-03_RimWorld/README.md) | RW03 impulsos, RW06 etapas y urgencia, RW09 actualización selectiva | valoración por expectativa/control, comparación de curvas de recuperación y regulación |
| [04](../INV-04_Shadows_of_Doubt/README.md) | hogares, empleo, observación y conocimiento | oportunidades de contacto y amistad condicionadas por calidad; no umbrales universales |
| [05](../INV-05_X4_Foundations/README.md) | organizaciones, autonomía, delegación, replanificación | conflicto motivacional y reputación no equivalente a autoridad |
| [06](../INV-06_Crusader_Kings_III/README.md) | familias, herencia, instituciones, opinión y escala | personalidad no reducible a genética; compromiso y lazos dirigidos |
| [07](../INV-07_Caves_of_Qud/README.md) | historia sintética, anatomía, generación restringida | distinguir antecedentes admisibles de experiencias realmente vividas; personalidad por perfil |
| [08](../INV-08_Kenshi/README.md) | KE04–09 práctica y capacidad efectiva, KE13–16 restricciones | contrastar curvas y mentoría; conservar diseño de crédito entero |
| [11.01](../INV-11_Escalabilidad/INV-11.01/01_Informe_simulacion_temporal.md) | agenda, integración anclada, causalidad y equivalencia | fronteras de afecto, consolidación, práctica y compromisos; no duplicar scheduler |
| INV14/14.01 | fisiología/anatomía/gestación según alcance comunicado | señales y dependencias, sin segundo estado biológico |

Se leyeron los inventarios INV01–08, apartados iniciales de INV11.01, transferencia INV01/02 y arquitectura INV08, control y .03 focalizados. No revisión exhaustiva línea a línea de todos sus informes ni nueva verificación de hallazgos de juegos. No se modifican documentos anteriores ni se reabren .02/I1. El contraste debe revalidarse en cada puerta.

## 2. Arquitectura lógica
Perfil de origen (receta/version, rasgos, preferencias iniciales, aptitud) admitido atómicamente por C02; estado vivo dinámico separado. AffectState (canales acotados, ancla, tasa, próximo cruce, causas); episodio estructurado del dueño y evidencia semántica con permisos; arista dirigida por dimensiones declaradas y vínculo objetivo separado; SkillState disperso por habilidad con crédito residual; Goal/Intent persistente asociado a actividad C06. No son nuevas firmas ni campos aprobados. Definiciones y catálogos inmutables compartibles; campos derivados no duplicar en save. Especies y culturas definidas por pack; estado psicológico no es diagnóstico.

Flujo: hecho confirmado → observaciones autorizadas según tick fuente → valoración individual → episodio/afecto/arista/creencia propuestos → commit atómico o rechazo → invalidación de dependencias → deliberación si procede → intención → validación de autoridad/capacidad → actividad → nuevo hecho. La observación no se entrega por omnisciencia; el mismo hecho no genera dos créditos por retry. Fanout grande: definir etapas de entrega durables y ordenadas, no pretender que un efecto de 64 entradas contiene miles de destinatarios; cada unidad indivisible conserva causalidad y presupuesto. No se altera la política C04 para evitar latencia. Lecturas son puras; el jugador elige acciones, no se automatiza su voluntad.

Anclas: si tasa constante en intervalo, materializar exclusivamente al cambio relevante, no al leer; cálculo sobre tick entero y estado anclado, residual cuando necesario; frontera mínima de cambio de tasa, caducidad, cruce de necesidad, cambio de permiso, cita, interrupción urgente y checkpoint lógico. Si un subsistema no puede demostrar composición exacta bajo misma política, usar pasos de referencia definidos por regla. Toda transición que modifica decisión o efecto confirmado necesita frontera explícita. No aproximar personas emitidas por distancia. Paralelizar sólo cálculo puro en snapshot con commit canónico y revalidación; no asumir que thread order es determinista. RNG según C02 para generación y política C04/C06 para eventos, no extraer ruido al consultar. Persistencia bajo C08, restaurar anclas, agenda, cursores y dedup con estado, no sidecar.

## 3. Modelo de coste (estimación aritmética, no medición)
Supuestos ilustrativos compactos, NO layout C++ ni tamaño de partida: 96 B de perfil/afecto/needs por individuo; 20 aristas dirigidas de 48 B; 64 episodios de 64 B; 12 habilidades de 24 B; 4 entradas de agenda de 48 B. Total 5632 B por individuo, excluye identidad, resto del mundo, índices, memoria de creencias, texto, allocator, staging, historia y formato. Si se duplican episodios, +4096 B/N. No confundir memoria con snapshot comprimido.
| Individuos | Pares no dirigidos potenciales | Aristas guardadas | Episodios | Subtotal MiB |
|---:|---:|---:|---:|---:|
| 1.000 | 499.500 | 20.000 | 64.000 | 5,37 |
| 10.000 | 49.995.000 | 200.000 | 640.000 | 53,71 |
| 30.000 | 449.985.000 | 600.000 | 1.920.000 | 161,13 |
| 100.000 | 4.999.950.000 | 2.000.000 | 6.400.000 | 537,11 |

Una matriz dirigida de 1 byte/par para 100k sería ~9,31 GiB por una sola dimensión. El subtotal tampoco cabe automáticamente en límites actuales: .03 registra 65.536 enrollments, 262.144 propiedades y elementos de colección, 64 efectos/lote; sección tipada 16 MiB según I2. 100k personas supera por sí sola el límite de enrollments si cada una lo requiere; 10k × 5 rasgos = 50k propiedades sin resto, 10k × 64 episodios = 640k registros, no viable como colección tipada genérica sin diseño. No crear entidad por recuerdo, ni aumentar límites sin presupuesto y evidencia. Estudiar bloques compactos y dispersos, segmentación incremental y retención con referencias; compatibilidad y raíz única C08. A 10k el subtotal de 53,71 MiB no garantiza presupuesto de RSS ≤256 MiB ni snapshot ≤128 MiB. C07 PC p95 ≤10 ms/p99 ≤25 ms por lote 64, save/load ≤3s; Android provisional 1k p95 ≤20ms, RSS incremental ≤128 MiB, snapshot ≤32 MiB, save/load ≤5s. No son mediciones. 30k/100k exploratorios; prioridad profundidad 1k/10k.
CPU: deliberación O(Kf) por agente elegible, contactos O(C) por eventos locales, aristas O(E), memoria O(M), agenda heap O(log A) por operación; índice de contexto O(log M+k) sólo si implementación lo acredita, peor caso acotar antes de scan. Evitar trabajo periódico en capacidades desactivadas, formación de pares global, snapshot entero por evento si coste prohibitivo. Medir costes de staging/copia/retención, picos y distribución de grados. No seleccionar GPU por benchmark de agentes sin estado complejo.

## 4. Mapa a puertas UD (recomendación para coordinación)
| Puerta | Revisar, no autorizar |
|---|---|
| .03 I2–I4 | SC02,20,25,31: perfiles/aptitudes de origen versionados, claves de contexto, referencia a definiciones y especie; no campos de ánimo vivo en origen ni reabrir I1. Evaluar coste de perfil y límites de admisión. |
| .04 | SC07,10,19,23,24,28,29,31: anclas, cambios de tasa, cruce/expiración, suscripciones, fanout, dedup por causa y etapas, RNG, prefijos, compromisos; reutilizar INV11.01. No diseñar psicología completa ahora. |
| .05 | SC01–18,20,25–26,31: candidato A perfil/afecto/necesidades; B episodios y aristas; C creencias/consolidación e inspector; representación compacta, permiso y retención desde diseño; validar vertical relacional. |
| .06 | SC05,12–24,26–27,32: elección limitada, BDI ligero, tareas, crédito, mentoría, permisos y obligaciones, grupos; políticas de dominio, no LLM obligatorio. |
| .07 | SC10,25,28–30: coste por entidad/arista/episodio, escala, retención, demografía, historia segmentada, no alterar identidad; comparar CPU y almacenamiento. |
| .08 | E01–32 consolidados con oráculos anteriores, dos productos, campañas 365/730 días y escenarios demográficos de años si autorizados. |
| UD-04 / HOST | Integración y proyección autorizadas, UI y narración opcionales. No autoridad psicológica en gráficos. |

P0 urgentes antes de .04: semántica de cruce temporal y estados anclados; dedup por causa sin filtrar secreto; delimitación de compromiso y práctica; suscripción local; frontera de capacidad funcional; coste disperso y compatibilidad. Ninguno exige reabrir .02 certificada según documentación leída. Antes de .05: decidir cuantización, representación y retención; antes de .06: definir reglas de habilitación, elección, aceptación y autoridad. Elevar cualquier necesidad de cambiar C01–08 a dirección.

## 5. Protocolos E01–E32 (todos pendientes)
Método ODD común: documentar propósito, entidades/estado y escala, reglas, orden, inicialización, entradas, semillas, configuración, versión, hardware/compilador. Comparar baseline simplificado con una variante por vez, mismos inputs/seed donde semántica idéntica; múltiples semillas fijas para patrones, no exigir identidad entre modelos de comportamiento distintos. Fixture mínimo exacto, luego población y larga duración. Métricas: integridad y determinismo (fallo = rechazo), calidad de distribución y comportamiento (umbrales de diseño aprobados antes de medir), p50/p95/p99, throughput, RSS pico, bytes/save/load, retención, intervención humana. Registrar trazas autorizadas y diff de estado, no datos reales; sin ejecutar nada. Los siguientes criterios son hipótesis y oráculos candidatos.

| ID | Diseño y criterio de contraste |
|---|---|
| E01 | Misma biblioteca de acciones, perfiles 3–4 vs 5 vs 6 dimensiones; comparar diversidad, explicabilidad, costes y ganancia de sexto rasgo por ablation. |
| E02 | Admisión por clave con orden de lotes distinto; igualdad de atributos por clave; comprobar cuantiles/correlaciones vs distribución objetivo y rechazo de matriz no PSD. |
| E03 | Repetir contexto e introducir cambios de fatiga/objetivo; varianza intra e interindividual, RNG de lectura intacto. |
| E04 | 10 años de vida, sucesos iguales y distintos; comparar rasgos fijos vs drift; límites, no convergencia artificial ni deriva por restore. |
| E05 | Ofrecer ocio variado y obligaciones; comprobar saciedad, rechazo, preferencias persistentes y ausencia de oscilación. |
| E06 | Mismo suceso observado por personas con metas/creencias distintas; valoración diferente coherente y episodio correcto; ausente no recibe emoción por hecho secreto. |
| E07 | Impulsos superpuestos, caducidades, saturación y anclas; paso por paso vs trozos 1/7/30 días con mismos inputs; misma traza y estado. |
| E08 | Estresor prolongado, retirada y apoyo en tick conocido; recuperación acotada y cambio de tasa sin diagnóstico ni pérdida de causa. |
| E09 | Hecho secreto, testigo, relato a tercero; memoria episódica vs conocimiento vs práctica; probar no interferencia y restore. |
| E10 | Insertar muchos episodios triviales y uno vital; comparar top K vs ACT-R simplificado, preservación de referencias y coste; lectura pura y retención por política. |
| E11 | Rumor circular, evidencia independiente y contradicción; no incremento por copia correlacionada, sin fuga por identificador ni cuenta. |
| E12 | Tutor y alumno presentes/ausentes, interrupción y retry; sólo aprendizaje autorizado y práctica efectiva; no doble crédito. |
| E13 | Guardias/ocio con calidad distinta y rechazo; amistad no obligatoria; sin jugador ni actores gráficos, comparar fixture equivalente de Nimroel. |
| E14 | Promesa cumplida, fallo y ayuda; verificar dirección de confianza, ausencia de reciprocidad automática y persistencia. |
| E15 | Atracción unilateral, preferencia y disponibilidad; rechazo sin vínculo objetivo ni pérdida automática de autonomía. |
| E16 | Dos NPC durante 730 días sin jugador: contacto, propuestas, aceptación o rechazo, posible ruptura, save/restore a mitad; cada cambio por causa válida, no forzar final concreto. |
| E17 | Conflicto, atribución errónea y corrección, reparación aceptada/rechazada; verificar separaciones de afinidad, conflicto y reputación. |
| E18 | Familia y afiliación, traslado/fallecimiento, orden legítima vs amistad; preservar historia y autoridad acotada. |
| E19 | Curva lineal, exponencial, potencia y bandas: igual práctica real y distintos niveles; rendimiento decreciente configurado, residual, cruce y equivalencia temporal. |
| E20 | Experto lesionado, novato con teoría, persona sin licencia; verificar competencia base, función, teoría y autorización separadas. |
| E21 | Tutor disponible/ocupado, estudiante con interés distinto; recursos/tiempo reales, comparar aprendizaje sin tutor y coste de coordinación. |
| E22 | Elección con shortlist K, información falsa y riesgo; ninguna acción inviable, trazabilidad de razones autorizadas, comparar con búsqueda mayor. |
| E23 | Meta larga, compromiso activo, fracaso y restore; mantener prefijo y objetivo o abandono causal; no duplicar planes ni reservas. |
| E24 | Urgencia durante tarea, revocación en empate, obligaciones incompatibles; orden C04, replanificación sin bucles y sin retroceder efectos. |
| E25 | Contextos de hogar/trabajo/ocio; medir grado, clustering, diversidad, aislados, coste de contactos; comparar distribución de referencia definida por pack, no matriz. |
| E26 | Difusión por red con umbrales, dos fuentes dependientes e independientes, canal revocado; cascadas reproducibles, sin omnisciencia. |
| E27 | Escasez, cooperación, elección de líder, escisión y alianza; validar autoridad, delegación, conservación y patrones locales/globales. |
| E28 | Especificación ODD, golden por ticks, múltiples semillas, ablación; diferenciar determinismo exacto de plausibilidad estadística; reproducibilidad con proceso nuevo. |
| E29 | Escala progresiva 1k/10k/30k/100k; cargas de contacto bajo/alto y picos simultáneos, perfiles inactivos, 30+ muestras, RSS/save/load/latencias C07. Detener por límite válido y registrar, no saltarlo. |
| E30 | Curso vital 10 años, nacimientos/muertes/migraciones, genealogía, transición agregada/emitida; conservación y referencias; calibrar por pack, no tasas humanas universales. |
| E31 | Cambio de capacidad/fatiga/dolor y condición fisiológica por fixture INV14; diferencias individuales, recuperación y habilidad conservada; ningún efecto por permiso inexistente. |
| E32 | Gestación/recuperación y cuidado de ambos progenitores, turnos y baja institucional, sustitución y vuelta; agenda, conservación de plazas y continuidad sin cámara. |

E07/E19/E23/E24/E28 se integran con INV11.01, E09–12 con C05/INV02 y E31–32 con INV14; no ejecutar suites duplicadas. Contrastar políticas con escenas no centradas en jugador y test de permutación de identidad del jugador. La igualdad bit a bit entre plataformas sólo si contrato/fixture ratificado; mismas reglas y inputs → misma traza exigida por C04 dentro del alcance declarado. No usar test estadístico como sustituto de invariantes.

## 6. Riesgos y mecanismos no recomendados
| Riesgo / descarte | Motivo y alternativa |
|---|---|
| MBTI/categorías rígidas como motor | No necesarios; continuo y contexto, sin caricaturas ni tipos deterministas. |
| Big Five + HEXACO + decenas de facetas simultáneas | Redundancia y contenido difícil de calibrar; elegir perfil mínimo por ablation. |
| Simulación neural, ACT-R completo, EMA completo | Coste alto y validez limitada para RPG; módulos reducidos contrastables. |
| Personalidad como predictor de romance perfecto | S18 advierte límites de predicción; historia y aceptación independiente. |
| Umbrales universales de horas de amistad | Hall no valida ley universal; preferencias y contexto. |
| XP por tiempo o nivel único | Confunde teoría/práctica/función; crédito por pasos. |
| Planificador exhaustivo, optimización perfecta | CPU y omnisciencia; racionalidad limitada, receta y shortlist. |
| LLM obligatorio para 100k NPC | Coste, latencia, determinismo; C06 baseline sin LLM. |
| Matriz social densa, scan periódico de todos | N² y carga de save; aristas dispersas, índices y agenda. |
| GPU como autoridad, segundo scheduler/almacén | Portabilidad e invariantes; explorar sólo tras medición CPU. |
| Olvido FIFO que rompe causas, reinicio fuera de escena | Incompatible C05/C07; retención referenciada y continuidad. |
| Cambios clínicos y hormonales detallados | Solapamiento INV14, utilidad incierta; señales funcionales, sin estereotipos. |
| Tasas demográficas humanas universales | Especies y cultura distintas; perfiles y validación por pack. |
| Paralelismo sin orden canónico | Divergencia; snapshot puro y commit estable. |

Dirección debe decidir parámetros, presupuestos y perfil mínimo antes de implementar. Prioridad: vertical de dos NPC con historia mutua sin jugador, aprendizaje real y conflicto de compromiso; después escala. No recomendar escalar a Medio/Alto o Codex por volumen bibliográfico. Si se autoriza trabajo posterior, razonamiento superior sería útil para verificar diseño de integración exacta, aristas y retención con presupuestos, sólo después de seleccionar mecanismos. La presente entrega no ejecuta experimentos, ni crea laboratorios, ni modifica control maestro, contratos, código, pins u oráculos.
