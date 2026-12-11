# INV-15 — Investigación científica e innovación autónoma de NPC
**Entrega documental inicial — 11/12/2026. Estado: candidato para auditoría; no ratificado ni implementado.**
Orden: [INV-15](../INV-00_Control_Maestro/ORDEN_INV-15.md). Expediente: [PR #57](https://github.com/robdor80/CoreRPG/pull/57).

## Tesis técnica
Proponer un **ciclo de descubrimiento dirigido por oportunidades**, apoyado en hechos canónicos y experimentos de dominio declarativos. Los NPC pueden descubrir conocimiento sin jugador, pero nunca obtienen una verdad por pertenecer a un proyecto. La creatividad combina candidatos válidos de un catálogo/grafo de principios del pack, sin simular física universal ni conceder progresos por tiempo transcurrido.

### Separación obligatoria
1. **Realidad canónica:** hechos/estado existentes, autoridad del dominio.
2. **Observación:** medición con procedencia, actor, instrumento, error y acceso.
3. **Hipótesis:** afirmación tentativa y alternativas incompatibles; no es verdad.
4. **Evidencia:** recibo de experimento con protocolo, muestras, condiciones, versión, recursos, resultado y confianza.
5. **Conclusión:** juicio revisable del actor/equipo, con independencia de fuentes y contradicciones.
6. **Conocimiento:** accesible a personas/instituciones concretas; se transmite por canales autorizados.
7. **Diseño:** especificación candidata con prerrequisitos, componentes, límites, costes y compensaciones.
8. **Prototipo:** artefacto materializado, no capacidad instalada.
9. **Homologación:** revisión independiente y permisos específicos.
10. **Implantación:** trabajo, materiales, pruebas y puesta en servicio en entidad concreta.
11. **Difusión:** transmisión gradual, atribución, adopción, pérdida y redescubrimiento.

**Invariante:** la interfaz, el LLM y el texto narrativo no crean hechos científicos ni efectos. El validador del pack resuelve resultados; CoreRPG conserva causalidad, identidad, permisos, agenda y transacciones.

## Arquitectura candidata — sin API presupuesta
- **Opportunity**: evento elegible (anomalía observada, necesidad, fallo, comparación, interés), fuente y alcance de acceso.
- **ResearchProposal**: objetivo, hipótesis rivales, investigador proponente, restricciones y justificación.
- **ResearchProject**: estado versionado, equipo, agenda/roles existentes, hitos, recursos reservados, límites y responsable.
- **ExperimentRecipe**: entradas admisibles, controles, instrumento, consumo, regla de evaluación del pack, riesgos y repetibilidad.
- **EvidenceReceipt**: clave idempotente, semilla estable cuando haya incertidumbre, condiciones y resultado, incluidos negativos.
- **DesignCandidate**: grafo acotado de principios/módulos compatibles, métricas con compromisos y límites de generación.
- **ApprovalRecord**: autoridad, alcance, versión, revocación y separación de investigar/probar/homologar/instalar/activar.
- **KnowledgeGrant**: fuente, sujeto receptor, contenido, acceso, fecha, confidencialidad, crédito y caducidad/retractación.
Estos son **conceptos de análisis**, no clases, tablas ni contratos aprobados.

## Algoritmo mínimo propuesto
1. Evento de dominio crea una oportunidad visible **sólo** para actores con observación o comunicación legítima.
2. Un actor elegible pondera interés, experiencia, conocimiento, urgencia, riesgo, recursos y deberes actuales; puede ignorar la oportunidad.
3. Se generan hasta K hipótesis/diseños candidatos mediante reglas acotadas del pack y conocimientos accesibles; K se determinará por medición, no por decreto.
4. Se selecciona un experimento compatible; si faltan medios o permiso, se espera, renegocia o cancela, sin avance gratuito.
5. La ejecución consume recursos y agenda conforme a recibos canónicos; resultado positivo, negativo, parcial o inconcluso determinado por regla versionada y condiciones reales. Azar, si existe, usa semilla persistente.
6. Evidencias contradictorias provocan revisión, replicación o abandono. La conclusión es revisable y no sustituye al estado del mundo.
7. Si surge un diseño viable, requiere revisión independiente, fabricación/prototipo, pruebas y autorización antes de implantación.
8. Se registra contribución real de cada actor y se comunica sólo a receptores permitidos. La salida de escena no detiene la causalidad; tampoco la cámara la acelera.

## Alternativas evaluadas (provisional)
| Enfoque | Ventaja | Limitación | Decisión propuesta |
|---|---|---|---|
| Árbol de tecnología con puntos | Simple y predecible | Progreso automático, omnisciencia y desbloqueo global | Baseline de comparación, no núcleo |
| Recetas y proyectos prefijados | Determinista, auditable y barato | Poca novedad combinatoria | **MVP** |
| Grafo de prerrequisitos + recombinación limitada | Descubrimientos variables, explicables | Explosión de candidatos y balance | Ampliación condicionada |
| Planificador causal de experimentos | Mejor selección informada | Complejidad y riesgo de revelar verdad oculta | Sólo casos concretos |
| Modelo bayesiano de creencias | Maneja incertidumbre explícita | Calibración/coste de mantenimiento | Opcional por dominio |
| LLM que inventa resultados | Expresión flexible | No verificable, inconsistente y costoso | **Descartado como autoridad** |

## Tres verticales mínimas, aún hipotéticas
**ST-INV-A, Star Trek.** Pérdida EPS observada por oficial con acceso a sensores; hipótesis de degradación de acoplamiento frente a error de calibración; experimento aislado con control y recursos; informe y propuesta de rediseño. **Capitán y Mando de la Flota** autorizan toda mejora operativa; **reformas en astillero**, sin excepción a bordo no ratificada. Si el diseño no se aprueba, el hallazgo y los consumos persisten. Otra nave puede llegar antes al resultado.

**NIM-INV-A, Nimrodel.** Herrera compara tratamientos de una aleación disponible; consume muestras y combustible, registra pruebas fallidas, descubre una receta local con coste mayor y adopción limitada al taller; otros artesanos sólo aprenden mediante enseñanza/acceso.

**ROM-INV-A, Roma republicana.** Artesanos comparan proporciones de mortero para una obra; materiales, condiciones de curado y pruebas de muestra condicionan resultados; responsable de obra autoriza adopción, con coste y riesgo de fallo. Sin tecnologías ajenas a época.

## Persistencia, determinismo y escala
- Guardar identidad, estado, versión de reglas, etapa, hipótesis, evidencia, reservas, consumos, responsables, permisos, contribuciones y semilla de incertidumbre.
- Identificar cada efecto con clave idempotente; restaurar entre experimento y commit sin duplicar recursos ni resultados.
- Proyectos y vencimientos se indexan por eventos/agenda compartida; **no** sondear a todos los NPC ni generar combinaciones exhaustivas por tick.
- La fidelidad visual no gobierna causalidad. Se preserva el estado al alejarse el jugador; las aproximaciones distintas requieren equivalencias explícitas.
- No se afirma capacidad para 30.000 investigadores ni rendimiento sin pruebas.

## Riesgos y mitigación
**Omnisciencia:** restringir oportunidades e hipótesis a observaciones/conocimiento autorizados; validador interno puede rechazar sin revelar secreto. **Crecimiento infinito:** límites por dominio, incompatibilidades, rendimientos decrecientes, costes y deduplicación contextual. **Recursos ficticios:** consumir inventario real y bloquear por medios faltantes. **Falsos descubrimientos:** resultado por reglas versionadas, evidencia y replicación. **Autoría falsa:** recibos de contribución separados de firmas de aprobación. **Autoridad eludida:** puertas distintas para experimento, diseño, instalación y activación.

## Transferencia candidata, no normativa
| Destino existente | Aporte | Dependencia | Prioridad | Validación futura |
|---|---|---|---|---|
| UD .05 I1–I3 | Motivación, saber, creencias y cooperación | INV-10/02 | Alta | Sin conocimiento oculto |
| UD .06 I1–I3 | Iniciativa, procedimiento experimental y equipos | INV-11.02, agenda y reservas | Alta | Experimento autónomo reproducible |
| UD .06 I4–I5 | Materiales, costes, producción y logística | Inventario/producción | Alta | Consumo exacto, sin bonus |
| UD .06 I6–I7 | Interrupción, continuidad, replanificación | Recibos y autoridad | Media | Relevo y fracaso persistentes |
| UD .07 I2–I4 | Legado, difusión, persistencia y coste | Historial y eventos | Alta | Save/load e independencia de cámara |
| UD .08 | Integración y certificación multipack | Verticales aprobadas | Posterior | ST/NIM/ROM y regresión |
| HOST y packs | Fenómenos, instrumentos, recetas, políticas y UI | B06, LORE-02 D, S05 | Alta | Regla por pack y autoridad |
| UD .04 | Sólo contraste de fronteras existentes | ADR/RFC vigentes | Sin cambio | Elevar incompatibilidad, no ampliar |

## Protocolos de prueba **NO EJECUTADOS**
- **T1 causalidad y acceso:** dos NPC, sólo uno observa anomalía; el otro no puede inferir verdad oculta.
- **T2 evidencia:** positivo, negativo, contradictorio, replicación, retractación y resultados parciales con trazas.
- **T3 economía:** falta de materiales, colisión de reservas, fallo, cancelación y no duplicación.
- **T4 autoridad:** permisos diferenciados, revocación, rechazo, instalación bloqueada y doble autorización Star Trek.
- **T5 continuidad:** guardado a mitad de experimento, interrupción, relevo, cambio de puesto/muerte, sin crédito duplicado.
- **T6 autonomía:** proyecto de NPC distante avanza sin jugador con mismas entradas y estado canónico.
- **T7 multipack:** mismo mecanismo con reglas ST/Nimrodel/Roma, sin contaminación entre épocas.
- **T8 coste:** comparar baseline receta fija con grafo acotado en CPU, memoria, candidatos, calidad y causalidad; medir antes de umbrales.
Consolidar con V1–V5, X1–X4, E01–E64 y ST001–018 sin duplicar bancos.

## Fuentes de partida y límites de evidencia
- King et al. (2004), *Functional genomic hypothesis generation and experimentation by a robot scientist*, Nature 427, 247–252, https://doi.org/10.1038/nature02236 — ejemplo real de automatización experimental en dominio cerrado; **no** demuestra ciencia abierta en NPC.
- Langley et al. (1987), *Scientific Discovery: Computational Explorations of the Creative Processes*, MIT Press, https://mitpress.mit.edu/9780262620525/scientific-discovery/ — referencia clásica BACON; no prescribe un motor de juego.
- Settles (2009), *Active Learning Literature Survey*, University of Wisconsin–Madison, https://burrsettles.com/pub/settles.activelearning.pdf — selección informativa de observaciones; requiere modelos y oráculos.
- Pearl (2009), *Causality*, Cambridge University Press, https://doi.org/10.1017/CBO9780511803161 — causalidad formal; no inferir que el proyecto implementa sus algoritmos.
- Rogers (2003), *Diffusion of Innovations*, 5th ed., Free Press — adopción social no equivale a transferencia instantánea.
- [LORE-02 D](https://github.com/robdor80/Videojuego_StarTrek/blob/f1894390bd1279ef88e24e3213b51bbe9af09929/proyecto/docs/decisions/lore_02_d_author_decisions_v0.1.md), [B06](https://github.com/robdor80/Videojuego_StarTrek/blob/f1894390bd1279ef88e24e3213b51bbe9af09929/proyecto/docs/roadmap/procedural_science_technology_discovery_plan_v0.1.md), [ING-04B](https://github.com/robdor80/Videojuego_StarTrek/blob/f1894390bd1279ef88e24e3213b51bbe9af09929/sistemas/catalogo_sistemas/S05_NPC_Tripulacion/ING-04B_ID_TECNOLOGICA_A_BORDO.md), [dictamen INV-11.02](../INV-11_Escalabilidad/INV-11.02/04_Dictamen_Control_Maestro.md).
**Limitación expresa:** este documento formula una arquitectura candidata y protocolos; no constituye revisión exhaustiva de todos los originales ST001–018, contratos ni validación independiente de todas las fuentes. Completar contraste antes de dictamen definitivo. B06 18/18 COMPLETE_REFERENCE y runtime_implemented=false; ING-04A/B son diseño, no implementación. Ninguna prueba ejecutada.
