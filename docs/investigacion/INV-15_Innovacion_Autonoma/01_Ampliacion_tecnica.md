# INV-15 — Ampliación técnica solicitada por Control Maestro
11/12/2026. **Candidato documental, no ratificado.** Complementa el README inicial; no modifica contratos ni runtime.

## A. Descubrimiento frente a invención
**Descubrimiento relativo:** el fenómeno existe en WorldState antes de observarlo; un individuo puede ignorarlo, una institución conocerlo y otro grupo redescubrirlo. **Descubrimiento nuevo para la campaña:** una relación preexistente en reglas del pack no había sido validada por ningún actor; no se crea física nueva. **Invención:** un diseño nuevo es una combinación admisible de principios/componentes previamente definidos, cuyo efecto debe calcularse por un evaluador de dominio versionado; que no exista una receta textual idéntica no basta para considerarlo válido. **Innovación incremental:** ajuste de parámetros dentro de intervalos autorizados, con costes/compromisos. **Fundamental:** hipótesis causal nueva dentro de un espacio de relaciones admitido por el pack; requiere un modelo más rico y debe diferirse del MVP.

El catálogo de oportunidades se deriva de observaciones aceptadas, incidencias, necesidades y preguntas; no de un catálogo global de secretos expuesto al NPC. El espacio de diseños se construye de **módulos tipados, interfaces, restricciones de era, disponibilidad, precedencias y reglas de efectos**. La identidad del diseño es un hash estable de estructura normalizada, parámetros y versión del pack. Dos diseños equivalentes se deduplican sin revelar su existencia a quien no tiene acceso.

### Pseudoflujo propuesto (no API)
```text
on_event(e):
  for actor in observers_authorized_for(e):
    if not available(actor) or not motivated(actor,e): continue
    local_view = permitted_observations_and_learned_knowledge(actor)
    opportunity = classify(e,local_view)   # no hidden WorldState access
    hypotheses = generate_bounded(opportunity,local_view,pack_rules)
    for h in hypotheses:
      if violates_era_or_known_constraints(h): discard(h); continue
      test = choose_feasible_test(h, alternatives, equipment, resources, permissions)
      if not test: defer_or_abandon(h); continue
      project = request_existing_agenda_and_resources(test)
      if not project.authorized: defer_or_reject(h); continue
      receipt = execute_domain_test_idempotently(project, test, pack_rule_version)
      record_evidence_and_consumption(receipt)  # includes negative/inconclusive
      update_actor_beliefs_without_exposing_hidden_truth(receipt)
      if independent_review_accepts(evidence_set):
        design = propose_compatible_design_if_any(local_view,receipt)
        require_separate_design_review_and_deployment_authorities(design)
```
El validador puede negar una hipótesis imposible sin devolver el hecho secreto que la refuta. No hay progreso garantizado, reroll por reabrir partida ni investigación por tick global.

## B. Método experimental
Una medición es dato con error, calibración y fuente; la verdad del dominio es independiente; la confianza de un actor es una estimación falible. Mantener hipótesis rivales, incluida «instrumento averiado». Elegir prueba que discrimine hipótesis, **sujeta a coste y permisos**. Baseline: receta determinista de observación; variante: resultado con incertidumbre muestreada mediante semilla de evento persistente; ampliación: elegir entre pruebas por utilidad informativa aproximada, no optimización bayesiana global obligatoria.

**Ejemplo sintético, no balance aprobado:** lecturas de pérdida EPS de 8 y 12 unidades con un instrumento A; un control de calibración encuentra desviación +4 en A; un instrumento B calibrado registra 8. H1 «pérdida real elevada» y H2 «sesgo de A» siguen abiertas hasta controlar condiciones. Dos investigadores leyendo el mismo registro A constituyen **una fuente**, no dos corroboraciones independientes. Una prueba negativa consume muestra y puede reducir la credibilidad de H1 sin crear un descubrimiento. Una prueba inconclusa puede exigir recalibración. El criterio de B06 de dos observaciones positivas con instrumentos e investigadores distintos es **regla del adaptador de referencia**, no ley universal. Persistir identidad del experimento, semilla, condiciones, resultado y fuente; repetir lectura no fabrica independencia. Revisión puede retractar conclusiones, nunca borrar el recibo histórico.

## C. Innovación técnica: alternativas y límites
- **Recetas fijas:** buen MVP, autoría y costes; descubrir receta disponible no equivale a inventar una no prevista.
- **Modificadores acotados:** combinan efectos compatibles con límites y costes; sin suma ilimitada de bonos.
- **Grafo de módulos tipados:** permite diseños no enumerados completos; filtrar por compatibilidad, era, seguridad, materiales, instalaciones, energía y efectos comprobables. Generación con beam acotado y poda por dominancia, sin búsqueda exhaustiva.
- **Planificación causal abierta:** mayor expresividad, elevado coste y difícil verificación; diferir.

**Star Trek, ejemplo hipotético:** anomalía de eficiencia EPS observada por Ingeniería; hipótesis «acoplamiento» y «sensor descalibrado»; ensayo de banco aislado, instrumentos, horas y repuestos; prototipo de acoplador con dos variantes (menor pérdida frente a mayor carga térmica, o mayor fiabilidad con mayor masa). Una variante se descarta por clase de nave o seguridad. Conclusión positiva no instala nada. Investigación, ensayo, homologación, autorización de mejora por **Capitán y Mando de la Flota**, orden de reforma en **astillero**, recursos, trabajo, ensayo posterior y activación en nave individual; un superior que firma no se apropia del hallazgo. **Nimrodel:** herrera prueba dos tratamientos de metal, uno mejora resistencia pero consume combustible escaso y reduce ductilidad; otro falla, queda como evidencia negativa. La receta puede aprenderse por enseñanza sin que el aprendiz sea inventor; sólo talleres con herramientas/materiales pueden fabricarla. Ninguna mejora se extiende universalmente.

## D. Instituciones, difusión y legado
Proyecto compartido tiene propuesta, responsable, participantes, hitos y contribuciones por recibo, con prioridad y competencia por recursos. Dos equipos pueden descubrir lo mismo independientemente sin compartir secretos: deduplicación interna no equivale a aviso visible. La institución puede revisar prioridad sin revelar proyectos clasificados. Transferir un documento **no** implica leerlo; leerlo **no** implica entenderlo; entenderlo **no** acredita práctica; práctica **no** crea herramientas ni instalaciones. Acceso, competencia, manufactura e instalación son estados separados. Revisiones y permisos son registros de autoridad, no crédito científico. Si un investigador muere o cambia de destino, se conserva su contribución y el proyecto puede reasignarse; hallazgos no publicados pueden perderse o redescubrirse. Disputas de autoría requieren procedencia y revisión institucional; no atribución automática.

## E. Escala y persistencia
Coste por oportunidad: O(A_e × K × V), donde A_e es conjunto de actores autorizados/afectados, K candidatos generados y V coste de validación; **no** O(N global × catálogo). Índices por evento, tema, disponibilidad, permiso y vencimiento; activar sólo proyectos con causa o plazo. Memoria aproximada O(P+E+D+G) para proyectos, evidencias, diseños y concesiones de conocimiento, con archivo/compactación de proyecciones derivadas **sin borrar recibos causales ni legados**. Semillas estables y reglas versionadas; migración explícita. Baseline de receta fija contra grafo acotado en tiempo CPU, memoria, candidatos, diseños válidos, rechazo, consistencia y calidad; no confundir throughput con calidad de invención. No hay rendimiento certificado ni 30k investigadores garantizados.

## F. Matriz de transferencia diferencial — propuesta
| Destino | Ya cubierto / dependencia | Novedad candidata | Coste relativo | Validación futura |
|---|---|---|---|---|
| .05 I1–I3 | INV-10 cognición, conocimiento y personalidad | Hipótesis/evidencia subjetiva, acceso y motivación científica | Medio | Desconocimiento legítimo y revisión |
| .06 I1–I3 | INV-11.02 procedimientos, equipo, agenda y reservas | Oportunidad, selección de experimento y recibos científicos | Medio-alto | Autonomía sin trabajo ficticio |
| .06 I4–I5 | Inventario, producción y economía existentes/previstos | Prototipo, consumos y capacidad por instalación | Medio | Sin recursos gratuitos |
| .06 I6–I7 | Replanificación e interrupciones | Continuidad del proyecto, revisión y abandono | Medio | Relevo, fallo y cancelación |
| .07 I2–I4 | Historia, persistencia, índices y eventos | Difusión/legado y archivado de evidencia | Medio | Save/load, secreto, determinismo |
| .08 | Integración y certificación | Verticales de ciencia multipack | Alto | ST/NIM/ROM comparables |
| HOST/pack | B06, S05, LORE-02 D | Reglas de dominio, UI de informes, herramientas | Alto | Autoridad y era |
| .04 | Fronteras canónicas existentes | **Ninguna ampliación por defecto** | Verificación | Incompatibilidad real documentada |

## G. Protocolos no ejecutados
Consolidar T1–T8 del README con ST001–018 y V1–V5: fixture con dos actores y permisos distintos; dos hipótesis rivales; instrumento calibrado/descalibrado; ensayo con recibo positivo/negativo/inconcluso; duplicación del mismo evento; save/load antes/después del commit; pérdida de recursos; revisión independiente; doble autorización y astillero; transferencia parcial de conocimiento; NPC fuera de cámara; tres packs con idéntico núcleo. **Oráculos:** no filtración de secretos, cero efectos duplicados, consumos exactos, bloqueo por falta de autoridad, trazas canónicas idénticas con mismas entradas y versión, conservación de crédito y rechazos sin mutación. Umbrales de rendimiento sólo tras baseline medido.

**Estado:** propuesta de investigación, no resultado experimental ni certificación de compatibilidad. Ver conciliación documental y fuentes complementarias.
