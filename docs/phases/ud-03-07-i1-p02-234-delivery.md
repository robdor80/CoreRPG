# UD-03.07 I1.P02.2, P02.3, P02.4 — entrega candidata combinada
Fecha 29/12/2026. PR #85; base P02.1 1753bb4639265ef33ab5fadaa24a1c54d17608a5. Preflight registrado en PR #85 comentario 8198427210 y en [diseño](ud-03-07-i1-p02-2-preflight.md). P01 ratificado e intacto en su contrato. Trabajo realizado desde ChatGPT Sol Alto, sin Codex ni MSI.

## Entregables
- P02.2: catálogo versionado optativo bound al manifiesto, admisiones autorizadas con fuente/precisión y tres ejes independientes, aritmética exacta comprobada, índices y cargos lógicos acotados, exclusión de escritores genéricos, generación de cambio validada en admisión y ejecución.
- P02.3: reutilización de anclas y agenda, etapas confirmadas, cruces múltiples ordenados, conservación de fracción en cambios y estasis, rechazo de frontera no representable, congelación y retirada de wakes futuros en muerte auténtica confirmada por P01. No cambia la precedencia histórica ni reserva de fallecimiento.
- P02.4: puertas declaradas de maduración como AND con sistemas de autonomía, actividad, organización y transferencias, revalidación en escritor y lectura de fisiología con escala explícita. No se asigna competencia, experiencia, empleo, consentimiento, credencial ni aprendizaje por cruzar una etapa. La concesión sigue dependiendo de práctica acreditada y las autorizaciones existentes. Lecturas nuevas denegadas por defecto.

## Evidencia focal ejecutada en entorno Linux
Compilación de las unidades de CoreRPG con GCC C++20 -O1 -DNDEBUG -Wall -Wextra -Wpedantic; enlace de biblioteca estática. Se conservan advertencias previas de inicializadores incompletos ajenos a esta entrega. No es el banco físico ni toda la CI.

| Ejecución | Resultado observado |
|---|---|
| tests/time19/development.cpp (nuevo CTest Time20.DevelopmentRuntime) | PASS: aritmética exacta y límite, perfil inválido/quinto cruce, dos denominadores, tres procedencias, binding incompatible, activación atómica, carga exacta y -1 byte, tasa negativa/reloj protegidos, generación obsoleta, cambio autorizado/estasis, reparto de presupuesto 1 vs 64 con igual estado/causa/agenda/cargo, muerte coincidente y congelación, frontera +1 sin mutación, autorización de consulta/consulta revocada, escala fisiológica, puerta real de autonomía, acto prematuro rechazado y cruce sin crédito, revocación del escritor después de admitir. |
| tests/time19/core_vital.cpp | PASS: portadores integrado e independiente, REV-04 activo/inactivo, P01.5 H1 activo/inactivo y fuente temporal. |
| tests/time19/core_vital.cpp --recover-independent | PASS: recuperación P01 en proceso distinto. |
| tests/time19/core_vital_oracle.py | PASS: once líneas de resultado del oráculo previo, incluyendo REV-02/03/04, custodia, diferencias tipadas, prioridad, reservas y H1. |
| tests/time19/lifecycle.cpp | PASS: 50 comparaciones de transiciones, 14 de escritores, cercados/terminal mixto/replay/restauración del fixture controlado. |

Reproducción mediante CMake/CTest: Time20.DevelopmentRuntime, Time19.CoreVitalSource, Time20.IndependentVitalRecovery, Time19.CoreVitalOracle y Time19.LifecycleFences. La ejecución local se hizo con las mismas fuentes mediante g++ y biblioteca estática; no se atribuye PASS a CTest/cloud hasta que conste su ejecución.

## Límites deliberados y pendientes
- Implementación runtime interna candidata, no API HOST ni activación productiva definitiva. Sin persistencia/restore del estado vital nuevo: captura y serialización rechazan mientras activo y no admiten una restauración P01 superpuesta. P02.5 realizará layout/custodia/migración/matriz de wire y habilitación íntegra. No se promete compatibilidad de archivo nuevo todavía; LV06/LV12 NOT_RUN.
- Cuatro cruces por eje de progreso es límite acotado ratificado condicionalmente: se prueban dos perfiles distintos y rechazo del quinto; no se trunca. Perfiles arbitrariamente complejos requerirán decisión expresa.
- Los costes son cargos lógicos, no medición RAM real. No se afirma todavía el presupuesto G3/G4/G5/G6. El refinamiento de privacidad (diferencial de observaciones, informes históricos, permisos) y la regresión acumulativa completa corresponden a P02.6; las consultas y puertas focales se han probado, pero no se certifica LV11 global.
- Las pruebas de muerte desde activo/inactivo preexistentes pasan; el nuevo fixture de desarrollo cubre coincidencia activa y congelación. Inactividad/reactivación del nuevo modelo y oráculos independientes exhaustivos se incorporarán en P02.6, sin debilitar D08.
- No se abre auditoría independiente Data hasta completar P02.6 conforme al contrato P02.1. CI cloud pendiente de publicación/verificación. No se inicia P02.5, P02.6, P03, UD-03.08 ni se fusiona.
