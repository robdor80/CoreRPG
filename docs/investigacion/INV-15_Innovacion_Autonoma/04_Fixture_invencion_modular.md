# INV-15 — Entregable final A: fixture documental de invención modular
11/12/2026 · Respuesta focal a `03_Segunda_revision_Control_Maestro.md`. **Todos los valores son sintéticos; no representan ingeniería Trek, balance aprobado, pruebas ejecutadas ni una API.**

## Dominio y catálogo de módulos
Caso no bélico: recuperador de energía auxiliar para un circuito EPS de laboratorio, no modificación instalada en una nave. Un diseño contiene exactamente una pieza de cada tipo `Captación → Regulación → Intercambio → Monitorización`. El pack define piezas, conectores, métricas y reglas; CoreRPG sólo podría gestionar estado, transacciones y causalidad cuando la puerta correspondiente lo autorice.

| Módulo tipado | Interfaz | Pérdida de eficiencia (puntos) | Calor (u) | Coste material (créditos sintéticos) | Requisito |
|---|---|---:|---:|---:|---|
| C1 captador convencional | C:estándar | 8 | 2 | 10 | era vigente |
| C2 captador de flujo alto | C:alto | 4 | 4 | 18 | era vigente; banco aislado |
| R1 regulador convencional | acepta C:estándar o C:alto | 9 | 1 | 12 | era vigente |
| R2 regulador de control fino | acepta solo C:estándar | 5 | 2 | 20 | software calibrado |
| X1 intercambiador compacto | acepta calor ≤7 | 7 | -3 | 9 | refrigerante A |
| X2 intercambiador de alto caudal | acepta calor ≤9 | 4 | -4 | 16 | refrigerante B, banco B |
| M1 monitor de seguridad | salida estándar | 2 | 0 | 6 | calibración vigente |

Los **7 módulos** se han declarado individualmente; **no** se han enumerado recetas completas para todas las combinaciones. Cada combinación tiene cuatro posiciones (captador, regulador, intercambiador, monitor). El conjunto bruto son 2×2×2×1 = **8 diseños estructurales**. Las reglas de compatibilidad los reducen. La combinación C2+R2 se rechaza por interfaz, aunque los módulos existan. La disponibilidad de banco B es un requisito de ejecución, no una prohibición ontológica del diseño.

### Evaluador versionado ilustrativo
Primero se comprueba: piezas conocidas, una por ranura, conectores, era, materiales y seguridad. Después:
- `rendimiento = 100 - pérdida(C) - pérdida(R) - pérdida(X) - pérdida(M)`.
- `calor_residual = calor(C) + calor(R) + calor(X) + calor(M)`.
- `coste_material = suma(coste)`.
- `margen_termico = 4 - calor_residual`; seguridad exige margen ≥0. La capacidad de X se comprueba sobre **calor antes del intercambio**.
- El prototipo necesita 2 turnos de banco, 3 unidades de energía de ensayo, una unidad de muestra y revisión por persona distinta de la autora; cantidades sintéticas. La fabricación/obra real requiere otra orden y otros consumos.
- Efecto hipotético: un rendimiento mayor sólo es un **resultado previsto del modelo**, no una mejora del mundo. La medición de prototipo puede contradecirlo y bloquear homologación. Ningún efecto es aplicable antes de permisos, instalación y ensayo.

| Diseño | Origen | Rendimiento previsto | Calor antes/después | Coste material | Decisión |
|---|---|---:|---|---:|---|
| B0 = C1+R1+X1+M1 | **Receta conocida** de referencia | 74 | 3 / 0 | 37 | Baseline; aprenderla no es inventarla |
| N1 = C1+R2+X1+M1 | **Combinación nueva**, no receta enumerada | 78 | 4 / 1 | 45 | Compatible; candidata a prototipo, **no aprobada** |
| N2 = C2+R2+X2+M1 | **Combinación nueva**, no receta enumerada | 85 (cálculo teórico no admisible) | 6 / 2 | 60 | **Rechazada antes de valorar rendimiento**: R2 no acepta C:alto |
| N3 = C2+R1+X2+M1 | Combinación nueva, no receta enumerada | 81 | 5 / 1 | 52 | Diseño válido en catálogo, pero no ensayable sin banco B/refrigerante B |

Comprobación manual: B0=100−8−9−7−2=74; N1=100−8−5−7−2=78; N2=100−4−5−4−2=85 **no es resultado permitido** porque falla el conector; N3=100−4−9−4−2=81. El rendimiento mayor de N3 tiene mayor coste y depende de otros medios. El rechazo de N2 ocurre **antes** de calcular una ventaja utilizable.

## Generación, poda, conocimiento y evidencia
1. Un NPC con acceso a una avería observada formula H1 «regulación ineficiente» y H2 «sensor descalibrado». Su vista no incluye módulos clasificados ni hechos ocultos.
2. El pack ofrece solo piezas aprendidas o consultables con permiso. Se parte de B0, se proponen sustituciones por ranura y se enumeran combinaciones **dentro de presupuesto de búsqueda**. Fixture de referencia: máximo 8 combinaciones inspeccionadas y 2 propuestas para revisión; **límites del ejemplo, no límites del motor**.
3. Orden canónico por IDs y versión de reglas; filtro de conectores, era, medios y seguridad. N2 falla interfaz; N3 queda en espera de medios; N1 llega a evaluación. La poda de dominancia solo puede comparar diseños con idénticos requisitos y riesgos; no descartar N3 solo por precio.
4. Antes de concluir H1 se calibra M1 y se toma una segunda medición con cadena instrumental independiente. Dos lecturas del mismo log no constituyen independencia. Una lectura negativa o inconclusa conserva recibo y puede favorecer H2. **No se presupone que H1 sea verdadera**.
5. Con H1 corroborada, N1 puede solicitar recursos y ensayo; el ensayo puede fallar. Protocolo y regla versionados determinan si se acepta el resultado, nunca el texto del NPC. Un diseño no se convierte en mejora de nave por su cálculo teórico.
6. La identidad `design_key` se deriva de `campaign_id + pack_id + rules_version + ranuras normalizadas + parámetros`; clave de evento/experimento aparte. El índice global puede detectar equivalencia, pero la respuesta al actor sin autorización es genérica y **no revela existencia, propietario ni secreto**.
7. Guardar propuesta, reglas, alternativas descartadas con motivo, recursos, semilla/resultado del ensayo y recibos. Reintento del mismo ID y contenido devuelve resultado anterior; mismo ID con contenido diferente se rechaza. Una nueva réplica requiere nueva muestra, coste, propósito y cadena de evidencia; no es reroll gratuito.

### Oráculo documental mínimo
Entradas B0,N1,N2,N3 y catálogo anterior; resultados esperados exactamente 74/78/rechazo de interfaz/81-en-espera, con costes 37/45/60-no-ejecutable/52. Modificar `rules_version` obliga a migración explícita y nunca reinterpreta recibos históricos. Un segundo investigador sin acceso a N1 no recibe N1 al consultar deduplicación. Repetir el evento N1 no consume dos veces los 45 créditos ni genera dos prototipos. **Estos oráculos son propuestas de futuras pruebas, no tests ejecutados.**

## Contraste histórico multipack
En Roma republicana o Nimrodel se sustituye el catálogo por `árido` (fino/grueso), `aglomerante` (A/B), `curado` (seco/húmedo), `control` (muestra calibrada); el mismo algoritmo de módulos tipados combina una receta conocida y una mezcla no enumerada, pero **las reglas del pack** calculan resistencia, tiempo de curado, coste y compatibilidad climática. No se trasplantan pérdidas EPS ni se inventa cemento moderno. Una mezcla que supera una muestra no autoriza obra pública: requiere materiales, artesanos, revisión y permiso local. La novedad reside en la **estructura combinada**, no en renombrar receta ni sumar un modificador libre.

## Coste de autoría y criterio de adopción
El pack debe autorar módulos, puertos, restricciones, métricas, fórmulas, procedimientos, instrumentación, fallos y migraciones; combinatoria sin estas reglas produce absurdos. Baseline de receta fija: poco coste autoral, descubrimientos preenumerados. Recombinación: mayor variedad pero mayor superficie de QA, seguridad y rendimiento. **Adoptar solo si** una vertical reproducible demuestra diseños no enumerados válidos, rechazo correcto de inválidos, diferencias jugables con compromisos y coste/latencia aceptables frente a B0; **diferir** si solo cambia nombres o multiplica bonos, si no hay instrumentos/recursos reales, si el pack no puede expresar seguridad o si la puerta Core no garantiza transacción y guardado. No se fijan cifras de rendimiento sin medir.
