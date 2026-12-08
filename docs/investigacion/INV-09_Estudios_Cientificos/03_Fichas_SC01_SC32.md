# Fichas SC01–SC32 — descubrimientos y propuestas
Fecha 2026-12-02. Cada ficha separa evidencia bibliográfica (S; ver 02) de propuesta CoreRPG (P). P0 = decisión de frontera a revisar antes de puerta; P1 = candidato de alto valor; P2 = opcional o diferido. Coste estimado cualitativo, no medición; coste incluye implementación, mantenimiento y carga de datos. N individuos, d rasgos, E aristas, M episodios, K candidatos, A agenda. Las 32 fichas no representan 32 algoritmos demostrados ni autorizados.

## SC01 — Perfil de rasgos continuos
Área A; evidencia: S01–02; prioridad/fase candidata: P1 .03/.05.

**Transferencia (P):** Cinco factores como candidato humano base; sexto factor opcional si aporta conducta distinguible. Facetas sólo cuando un caso de juego las usa.

**Coste/alternativa:** O(Nd), bajo; coste de autoría medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** Comparar Big Five, HEXACO y perfil mínimo sin imponer equivalencia de ejes; E01. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC02 — Correlación y procedencia
Área A; evidencia: S01–04; prioridad/fase candidata: P0 .03.

**Transferencia (P):** Muestreo multivariante con matriz PSD validada por pack; cuantiles acotados, versión y subsemilla por propósito; no asignar temperamento por profesión o especie sin regla explícita.

**Coste/alternativa:** O(Nd²) al admitir; bajo para d fijo. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E02: reproducibilidad y correlaciones realizadas tras truncamiento; sin coeficientes empíricos extraídos. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC03 — Rasgo frente a conducta
Área A; evidencia: S03–05; prioridad/fase candidata: P1 .05.

**Transferencia (P):** Separar rasgo estable, estado contextual y elección; ruido versionado por evento, no recalcular identidad. Dos personas pueden compartir rasgo y elegir distinto.

**Coste/alternativa:** O(1) por decisión; bajo. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E03: repetición contextual, diferencia inter e intraindividual. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC04 — Cambio lento y valores
Área A; evidencia: S03–07; prioridad/fase candidata: P2 .05.

**Transferencia (P):** Tendencia por etapa vital y experiencias acumuladas; acotar delta por periodo. Valores, gustos y rasgos independientes; conflicto entre metas explícito.

**Coste/alternativa:** O(d) por frontera; medio en calibración. Alternativa: mantener desactivado o usar regla de dominio simple hasta demostrar beneficio. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E04: deriva, estabilidad relativa y cambios excepcionales; congelar rasgos como baseline. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC05 — Motivación y preferencias
Área A; evidencia: S06–07; prioridad/fase candidata: P1 .05/.06.

**Transferencia (P):** Preferencia por categoría, saciedad, competencia percibida y autonomía; reforzar o modificar por experiencia, no por identidad de jugador.

**Coste/alternativa:** O(k) opciones activas; medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E05: ocio, rechazo y variedad sin oscilación. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC06 — Valoración contextual
Área B; evidencia: S08; prioridad/fase candidata: P1 .05.

**Transferencia (P):** Valorar hecho observado por relevancia a meta, control, agencia y expectativa; generar impulso afectivo firmado, no emoción universal por evento.

**Coste/alternativa:** O(m) metas relevantes; medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E06: pérdida idéntica, diferente relación y objetivo. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC07 — Emoción, ánimo, estrés
Área B; evidencia: S08–10; prioridad/fase candidata: P0 .04/.05.

**Transferencia (P):** Impulso rápido con caducidad; ánimo acumulado lento; carga de estrés separada y acotada; no confundir confianza relacional con autoconfianza.

**Coste/alternativa:** O(1) por impulso + agenda; bajo/medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E07: tramo partido, saturación, expiración sin borrar recuerdo. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC08 — Resiliencia y recuperación
Área B; evidencia: S09–10; prioridad/fase candidata: P1 .05.

**Transferencia (P):** Factores de apoyo, descanso, afrontamiento y persistencia de estresor; rates configurados, no diagnósticos ni curación automática.

**Coste/alternativa:** O(1) por frontera; medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E08: estrés repetido, recuperación y cambios de tasa. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC09 — Memorias de distinto tipo
Área C; evidencia: S11–12; prioridad/fase candidata: P1 .05.

**Transferencia (P):** Episodio con causa y dueño; conocimiento semántico con fuente; habilidad procedimental en subsistema de aprendizaje (no tercera copia).

**Coste/alternativa:** O(M+K+S); medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E09: consulta autorizada y aprendizaje sin inventar hechos. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC10 — Recuperación y consolidación
Área C; evidencia: S12–13; prioridad/fase candidata: P0 .04/.05/.07.

**Transferencia (P):** Recencia, frecuencia, saliencia y pertinencia; shortlist por etiquetas autorizadas; consolidación preserva referencias, olvido no altera historia.

**Coste/alternativa:** O(log M+k) con índice adecuado; alto si sin límites. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E10: recuerdo importante viejo vs reciente irrelevante, restore. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC11 — Creencia y desinformación
Área C; evidencia: S13; prioridad/fase candidata: P1 .05.

**Transferencia (P):** Mantener hipótesis contradictorias con confianza y cadena de fuente, evitar multiplicar evidencia correlacionada; revisión al recibir dato contrario.

**Coste/alternativa:** O(k) evidencias acotadas; medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E11: rumores en ciclo no ganan certeza infinita, no omnisciencia. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC12 — Observación y enseñanza
Área C; evidencia: S14, S22; prioridad/fase candidata: P1 .05/.06.

**Transferencia (P):** Evento autorizado puede otorgar conocimiento o habilitar práctica supervisada; no dominar por ver. Tutor con tiempo y capacidad reservados.

**Coste/alternativa:** O(fanout) con presupuesto; medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E12: ausente no aprende; presencia y duplicación. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC13 — Oportunidad y amistad
Área D; evidencia: S15, S27; prioridad/fase candidata: P1 .05/.06.

**Transferencia (P):** Contactos por guardias, hogar, ocio y comunicación real; duración y calidad distintas; saturación, negativa y mantenimiento.

**Coste/alternativa:** O(contactos efectivos); medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E13: co-presencia no obliga amistad; sin jugador. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC14 — Confianza dirigida
Área D; evidencia: S16, S30; prioridad/fase candidata: P1 .05.

**Transferencia (P):** Actualizar confianza ante evidencia de cumplimiento, fallo o ayuda con peso de contexto; reciprocidad emergente, no simetría automática.

**Coste/alternativa:** O(1) por arista afectada; bajo. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E14: A confía en B sin inversa, cooperación y traición. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC15 — Atracción y compatibilidad
Área D; evidencia: S18, S27; prioridad/fase candidata: P1 .05/.06.

**Transferencia (P):** Preferencias, atracción, afinidad y disponibilidad separadas; compatibilidad débil como sesgo de oportunidad, nunca destino ni inferencia por especie/sexo.

**Coste/alternativa:** O(k) contactos; medio en diseño. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E15: interés unilateral, rechazo, límites, cambios; no matriz. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC16 — Compromiso y ruptura
Área D; evidencia: S17–18; prioridad/fase candidata: P1 .05/.06.

**Transferencia (P):** Satisfacción, inversión y alternativas percibidas influyen en intención individual; acuerdo bilateral válido, ruptura unilateral permitida; inversión no impide salir.

**Coste/alternativa:** O(1) por evaluación; medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E16: 730 días, relación nace y termina sin jugador. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC17 — Conflicto y reparación
Área D; evidencia: S16–18; prioridad/fase candidata: P1 .05/.06.

**Transferencia (P):** Celos como valoración de amenaza percibida opcional; conflicto por episodio, disculpa/rectificación/acciones reparadoras separadas; nunca perdón obligatorio.

**Coste/alternativa:** O(1) por interacción; medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E17: reputación no equivale a confianza, reconciliación parcial. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC18 — Familia, lealtad y grupos
Área D; evidencia: S17, S27, S31; prioridad/fase candidata: P1 .03/.05/.06.

**Transferencia (P):** Familia objetiva y vínculo subjetivo distintos; lealtad a persona e institución separada de autoridad; afiliación no da acceso a memoria.

**Coste/alternativa:** O(aristas y membresías); medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E18: deber versus amistad, traslado y fallecimiento. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC19 — Curva de aprendizaje
Área E; evidencia: S19–21; prioridad/fase candidata: P1 .04/.06.

**Transferencia (P):** Comparar exponencial, potencia y tasa decreciente por bandas KE04–09; crédito residual por práctica confirmada, no tiempo calendario.

**Coste/alternativa:** O(bandas cruzadas); bajo. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E19: equivalencia de fragmentación y límite, diferentes aptitudes. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC20 — Teoría, práctica, aptitud y rendimiento
Área E; evidencia: S19–22, S37; prioridad/fase candidata: P0 .03/.05/.06.

**Transferencia (P):** Conocimiento habilita, práctica aumenta base, aptitud modula tasa, función efectiva depende de contexto, licencia autoriza; no mismo campo.

**Coste/alternativa:** O(habilidades presentes); medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E20: experto lesionado conserva habilidad, novato no asciende por azar. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC21 — Mentoría y especialización
Área E; evidencia: S07, S21–22; prioridad/fase candidata: P2 .06.

**Transferencia (P):** Tutor mejora calidad condicionalmente; tiempo, interés y acceso escasos; experiencia acreditada por actividad, formación y promoción separadas.

**Coste/alternativa:** O(k) por actividad; medio. Alternativa: mantener desactivado o usar regla de dominio simple hasta demostrar beneficio. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E21: tutor ocupado, aprendizaje sin mentor, especialización. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC22 — Racionalidad limitada
Área F; evidencia: S23, S25; prioridad/fase candidata: P1 .06.

**Transferencia (P):** Filtrar por requisitos duros, evaluar shortlist y elegir suficiente o mejor entre K; percepción de riesgo y pérdidas versionadas, no cálculo global.

**Coste/alternativa:** O(K × f); bajo/medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E22: conducta explicable con creencias equivocadas y coste de búsqueda. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC23 — BDI reducido
Área F; evidencia: S24, S26; prioridad/fase candidata: P0 .04/.06.

**Transferencia (P):** Creencias autorizadas, metas candidatas, compromiso/intención durable con precondiciones y reconsideración; planes de etapas reutilizan C06.

**Coste/alternativa:** O(m+K) por deliberación; medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E23: preservar propósito tras interrupción y restore. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC24 — Conflicto y replanificación
Área F; evidencia: S07–08, S23–25; prioridad/fase candidata: P1 .04/.06.

**Transferencia (P):** Necesidades urgentes, compromisos válidos, obligaciones legítimas y preferencias compiten; histéresis y coste de cambio; urgencia sin esperar rutina.

**Coste/alternativa:** O(dep afectadas); medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E24: obligación revocada, descanso urgente, estabilidad. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC25 — Red social dispersa
Área G; evidencia: S27–29; prioridad/fase candidata: P0 .03/.05/.07.

**Transferencia (P):** Generar candidatos por contextos reales; aristas sólo significativas; afiliación institucional separada; no parejas globales.

**Coste/alternativa:** O(N+E+contactos); bajo/medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E25: distribución de grado y diversidad, no cliques artificiales. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC26 — Difusión y umbrales
Área G; evidencia: S28–29; prioridad/fase candidata: P2 .05/.06.

**Transferencia (P):** Adopción por fuentes independientes, exposición efectiva y umbral individual; reputación local con procedencia y vencimiento, no valor omnisciente.

**Coste/alternativa:** O(fanout acotado); medio. Alternativa: mantener desactivado o usar regla de dominio simple hasta demostrar beneficio. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E26: exposición múltiple, ciclo, bloqueo de canal. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC27 — Cooperación, liderazgo e instituciones
Área G; evidencia: S30–31; prioridad/fase candidata: P2 .06/.07.

**Transferencia (P):** Reciprocidad, coste y reglas de grupo, elección/delegación válida; competencia y alianzas por objetivos y recursos; jerarquía no rasgo.

**Coste/alternativa:** O(miembros afectados); alto si búsqueda global. Alternativa: mantener desactivado o usar regla de dominio simple hasta demostrar beneficio. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E27: cooperación, escisión, sustitución y conflicto sin director. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC28 — ABM reproducible
Área H; evidencia: S32–33; prioridad/fase candidata: P0 .04/.08.

**Transferencia (P):** Describir ODD, semillas, orden, políticas y métricas micro/macro; réplica exacta por inputs y troceado, múltiples semillas para plausibilidad.

**Coste/alternativa:** Coste documentación/CI medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E28: golden, replicación, sensibilidad y ablation. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC29 — Escala y granularidad
Área H; evidencia: S34–36; prioridad/fase candidata: P0 .04/.07.

**Transferencia (P):** Agrupar trabajo homogéneo, índices inversos y datos compactos; no mover autoridad a GPU ni aproximar hechos individuales; S0 agregado sólo no emitidos.

**Coste/alternativa:** O(N+E+M+A); alto en persistencia. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E29: 1k/10k/30k/100k; cuotas y picos. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC30 — Demografía por curso vital
Área H; evidencia: S36; prioridad/fase candidata: P2 .07.

**Transferencia (P):** Tasas por edad/especie/contexto y transiciones discretas; individuos emitidos preservan genealogía y hechos; reconciliar agregados por conservación.

**Coste/alternativa:** O(eventos); medio/alto. Alternativa: mantener desactivado o usar regla de dominio simple hasta demostrar beneficio. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E30: nacimientos, fallecimientos y migraciones, 10 años. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC31 — Fisiología y capacidad efectiva
Área I; evidencia: S10, S37–38; prioridad/fase candidata: P0 .03/.04/.05.

**Transferencia (P):** INV14 es dueño de fatiga, salud, gestación y función; psicología consume señales versionadas; no inferir incapacidad de grupo, no alterar habilidad base.

**Coste/alternativa:** O(canales cambiados); medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E31: descanso/lesión/gestación con diferencias individuales. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.

## SC32 — Hogar, bajas y obligaciones
Área I; evidencia: S07, S31, S36–38; prioridad/fase candidata: P1 .06.

**Transferencia (P):** Evento biológico no concede licencia; política de institución y pack gestiona permisos, sustituciones, cuidado y reincorporación de ambos progenitores según reglas.

**Coste/alternativa:** O(compromisos afectados); medio. Alternativa: baseline de política simple y almacenamiento sólo de estado necesario. Utilidad: continuidad y diferenciación en ambos productos, condicionada al perfil de capacidades.

**Validación y límite:** E32: ausencia de cámara, baja válida y suplencia sin duplicar plazas. Ninguna fuente fija parámetros de CoreRPG; comparar contra baseline y comprobar C01–C08.
