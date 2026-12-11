# Biblioteca permanente de I+D — CoreRPG

Creación: 2026-11-30. Biblioteca documental de CoreRPG, Star Trek Legends y Nimroel RPG. No constituye un contrato normativo, certificación, autorización de implementación ni roadmap paralelo.

## Autoridad y coordinación

La dirección técnica de CoreRPG decide prioridades, fases, aprobaciones y encargos a Codex. I+D investiga y propone. El registro central es `docs/control/ud-id-control-maestro.md`; como referencia histórica, consultar [la revisión coordinada](https://github.com/robdor80/CoreRPG/blob/d69456ebcd4c5d8b858674a5e8198fd39d83db20/docs/control/ud-id-control-maestro.md) y [PR #21](https://github.com/robdor80/CoreRPG/pull/21). No duplicar sus decisiones o diseños: enlazarlos.

## Índice

| ID | Investigación | Archivo | Estado documental |
| --- | --- | --- | --- |
| INV-01 | Dwarf Fortress y DFHack | [Carpeta e inventario](INV-01_Dwarf_Fortress/README.md) | Archivo permanente completo: seis originales; comparación Git SHA 6/6 comunicada por INV-01 |
| INV-02 | Stanford y Google — Generative Agents | [Carpeta e inventario](INV-02_Stanford_Google/README.md) | Archivo documental: tres documentos técnicos y dos originales v1.0 recuperados; huellas Git de los dos originales verificadas 2/2 |
| INV-03 | RimWorld | [Carpeta e inventario](INV-03_RimWorld/README.md) | Informe completo, evaluación favorable; experimentos pendientes |
| INV-04 | Shadows of Doubt | [Carpeta e inventario](INV-04_Shadows_of_Doubt/README.md) | Entrega documental v1.0 para revisión; SHD-01–12, 16 protocolos no ejecutados |
| INV-05 | X4: Foundations | [Carpeta e inventario](INV-05_X4_Foundations/README.md) | Entrega documental ampliada; revisión y pruebas pendientes |
| INV-06 | Crusader Kings III | [Carpeta e inventario](INV-06_Crusader_Kings_III/README.md) | Entrega documental inicial ampliada; auditoría y experimentos pendientes |
| INV-07 | Caves of Qud | [Carpeta e inventario](INV-07_Caves_of_Qud/README.md) | Entrega documental v1.0, 24 fichas y 25 protocolos pendientes |
| INV-08 y posteriores | Según autorización de CoreRPG | Una carpeta por INV | Incorporar al concluir cada estudio |

Los estados anteriores se refieren a archivo documental, no al cierre científico ni a la implementación. El control maestro de UD conserva el estado oficial.

## Norma de conservación

Cada carpeta tiene un README con inventario, procedencia, estado, fuentes, referencias a decisiones y documentos pendientes. Guardar los originales íntegros en Markdown con fecha, revisión y procedencia; no reemplazarlos por resúmenes ni reescribirlos silenciosamente. Si se produce una revisión, conservar la versión anterior o su commit verificable. No usar enlaces temporales de descarga como referencias permanentes.

Organización recomendada (adaptable al formato original; no duplicar texto):

- `01-investigacion.md`: informe íntegro original.
- `02-fuentes.md`: fuentes primarias, enlaces, fecha de consulta y revisión/commit cuando proceda.
- `03-analisis-tecnico.md`: algoritmos, estructuras, evidencia, límites y riesgos.
- `04-aplicacion-corerpg.md`: comparativa con código y contratos, adaptaciones y fases propuestas.
- `05-experimentos.md`: hipótesis, método, entorno, métricas y resultados reales; separar pendientes.
- `06-decisiones.md`: referencias a decisiones de dirección, no decisiones autónomas.
- `07-implementacion.md`: diseños y borradores de encargos Codex, no autorizaciones.

No crear archivos vacíos para simular completitud. Si el informe original ya contiene varias categorías, conservarlo completo y referenciar sus secciones. Clasificar hechos documentados, inferencias e hipótesis; identificar fuente y revisión de código; no confundir propuestas con capacidades certificadas. Distinguir experimentos propuestos de ejecutados.

## Eficiencia de cuota — directriz de dirección técnica (2026-11-30)

Todas las investigaciones comienzan en ChatGPT Instant. No utilizar Medio, Alto ni Codex por el mero hecho de profundizar. Evitar redundancias: si una tecnología está suficientemente estudiada o ya contemplada, referenciarla y continuar. Priorizar calidad y utilidad frente a cantidad.

Cuando un hallazgo aporte una ventaja técnica especialmente importante, comunicar a dirección la tecnología, beneficio potencial, aplicación en CoreRPG, riesgos y limitaciones, y justificación del análisis adicional. CoreRPG decidirá si autoriza razonamiento superior o cuota de Codex. No escatimar recursos autorizados cuando puedan mejorar significativamente arquitectura, persistencia, profundidad, autonomía o rendimiento del universo dinámico.

## Publicación

PR exclusivamente documental; revisar alcance y referencias con dirección. No cambiar código funcional, contratos normativos, pins, oráculos ni archivos del control maestro sin autorización. No fusionar sin coordinación. La biblioteca inicial (#22) y la PR de coordinación #21 están fusionadas; los documentos de #21 permanecen en sus rutas originales. La recuperación de INV-02 se publica en una PR documental independiente desde main actualizado.

## Recuperación inicial

INV-01: los seis originales identificados fueron publicados; verificación individual Git SHA 6/6 según comunicado de cierre (commit `a8e5e326c90adde251b52fcd1f7794cee4455599`). INV-02: informe de conversación, fragmentos de transferencia y comunicado técnico publicados (commit `6fa98026b172b1f428eeb36505cf70528ab6f0c1`); los dos Markdown originales v1.0 de especificación técnica y prompts de Codex han sido recuperados por el propietario y publicados íntegramente, con cotejo de huellas Git 2/2. Consultar el [inventario de INV-02](INV-02_Stanford_Google/README.md) para procedencia, huellas y carencias residuales de la interfaz de conversación. No confundir recuperación documental con certificación técnica ni autorización de implementación.


## Regularización 08/12/2026

- [INV-09 — Estudios científicos del comportamiento](INV-09_Estudios_Cientificos/README.md): informe narrativo, fuentes, 64 fichas y 64 protocolos pendientes. Transferencia candidata en [hoja de ruta UD](../control/ud-roadmap-id-transfer.md).
- [INV-14 — Fisiología persistente y gestación](INV-14_Fisiologia_Persistente/README.md): orden de investigación y planificación, sin investigación ni ensayos ejecutados; transferencia candidata a .05–.08/HOST.


## Expediente permanente y regularización INV-11.02 — 11/12/2026

[PR #57](https://github.com/robdor80/CoreRPG/pull/57) es el registro operativo vivo de Control Maestro I+D; [instantánea del índice](INV-00_Control_Maestro/README.md) enlaza originales históricos y encargos. Mantener la PR permanente abierta; transferencias independientes a main con auditoría y CI. [INV-11.02](INV-11_Escalabilidad/INV-11.02/README.md): cuatro originales preservados, [dictamen favorable](INV-11_Escalabilidad/INV-11.02/04_Dictamen_Control_Maestro.md), V1–V5 no ejecutadas; incorporación documental a incrementos existentes, no certificación funcional. Los estados de entrega originales se leen como históricos y prevalece el dictamen posterior.


## INV-15 — 11/12/2026

[Índice de entrega](INV-15_Innovacion_Autonoma/README.md) · [Dictamen final](INV-15_Innovacion_Autonoma/06_Dictamen_final_Control_Maestro.md) · [Fixture modular](INV-15_Innovacion_Autonoma/04_Fixture_invencion_modular.md) · [Matriz de viabilidad](INV-15_Innovacion_Autonoma/05_Matriz_viabilidad_Core_y_oraculos.md). Ratificada documentalmente, A1–A12 no ejecutados; incorporación mediante transferencia independiente. Los estados de candidatos originales son históricos y prevalece dictamen posterior. Registro vivo en #57; sin nuevas fases ni implementación.
