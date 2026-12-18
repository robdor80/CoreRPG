# Saneamiento final CoreRPG — 18/12/2026

[Orden y registro de inspección](https://github.com/robdor80/Videojuego_StarTrek/pull/331#issuecomment-7840684624). Base 3ce0b233a653df512c63d848882dd0d40cf45d6c. Sin código, pruebas, compilaciones, CI manual ni recertificación.

- Recuperación de migración documentada en HISTORY_V1; instrucciones históricas marcadas en roadmap y control, actas preservadas.
- PR #78: descripción actualizada, abierta en borrador, HEAD 3915bee87425a51d3c45a4ab18754c07bc4938f1; runs 49889564585 y 49889576505 comprobados success. Resolver REV-02 y G5 en UD-03.06 ordinaria; no fusionar ni iniciar I6.
- Ramas: 73 incluyendo main antes de crear esta rama de entrega. Data identificó 43 candidatas y 29 a conservar. El conector disponible no expone borrado de referencias; no se ha borrado ninguna. Las puntas actuales se registran abajo; el informe no incluye SHA individuales históricos, por lo que no se acredita que no hayan cambiado desde su inspección. No se afirma recotejo de ascendencia individual en esta entrega. Antes de cualquier borrado, contrastar SHA de auditoría, ascendencia a main, protección, PR abiertas y uso externo; conservar excepciones. Las otras 29 quedan intactas.

| Rama candidata | SHA observado | Protección | Disposición |
|---|---|---|---|
| codex/ud-03-04-i1 | 26d66ce85936e2c91c1cee5d1156c033958e2a44 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| codex/ud-03-04-i3 | 12e4d89d1f54512df9dd674f869814c0e217264a | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| codex/ud-03-04-i4 | a3227ce69947b84cab32fe2ca6cb66decea3ece3 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| codex/ud-03-05-i1 | 046fc84e4aa78b612268318bcb4da024f58d1278 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| control/aip-00-cor-01 | af38b8330a4b3611c5b2c8853b66f3d28afc33b4 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| control/aip-00-cor-02 | 11abeeaad85677e92372d2079c2de42c4c068f98 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| control/ud-03-05-i0 | f956bf6cbdefaf97c77961823fafad02832bb9ed | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/id-transfer-inv-11-02-20261211 | fe55e849181f7fdb7c6dc492c6a7e1c561001447 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/id-transfer-inv-15-20261211 | 85c0f76417adb93e3940128adede8335048b4330 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/inv-01-02-transfer-dynamic-universe | d69456ebcd4c5d8b858674a5e8198fd39d83db20 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/inv-04-ampliacion-exhaustiva | dfea03d32bcb3b44bd0634132560c8184ac2fa70 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/inv-04-shadows-of-doubt | 97d3e0f09afb07f9be9874d3688415bab5821603 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/inv-05-ampliacion-final | 23d8a3e1ba3b99a5afe394e93689c8a4c7c039b1 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/inv-05-x4-foundations | 774734f556e1e8afcfb5e63937a0d17895744d4c | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/inv-06-crusader-kings-iii | ace5093454461d65cfaf959b1b16c3f3b3d87ae9 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/inv-07-caves-of-qud | 788353c7ae32134cc87cb653a4482d7c0700e5cf | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/inv-08-kenshi | 2127aca487e4344a7b6e544a7db6c8d4d0f0b237 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/inv-10-personalidad-conducta-20261208 | ed8bb4a7397890f6aa77121050cc46535f5e0808 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/inv-11-01-simulacion-temporal | 86b43477e47fc92844ed9f1e49ef7e72067046c8 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/protocolo-auditoria-dot-20261216 | e9df1fad588ad8483cb59cc5eeed4998b26ecf06 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/ud-01-core-audit | 644d68edabf230eeb1c8d503c0428ceee2467403 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/ud-03-01-baseline-compatibility | cbb49f505f52cba03bdc58b7785084d124cea76a | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/ud-03-01-closure | 5c335288b3b54c17a0c55287fa9bcb2e764fdd4a | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/ud-03-02-cierre-certificado | 68f0d636fda27b0eb3c1c18274dcebd845db7446 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/ud-03-02-typed-state-effects | b8034d12524f4543ed60ead04fd1669832dbb0b1 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/ud-03-03-i1-close | a8f82116d877d8cdd2944b82a411f7ec7eea4790 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/ud-03-03-i3-design | 8e31b45aaa86ec9c7c33ef784d50bb07211a3b53 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/ud-03-03-i4-design | a2522f66354d92cbe5c0887d05f4312d4c608c04 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/ud-03-03-ratification | 8116905d3d07e76f624710328397cca46ed03c5b | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/ud-03-04-design | 7ad3a4e06673d856104da0b826c02e6157f5cfff | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/ud-03-06-i0-roadmap | 9ee80bd1bb3b8d6b368ee2ffe6b8e4ee891c5116 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/ud-id-inv05-capacidades | 6d1388e8fce71374fb3d5765c6022ec417a40f22 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/ud-persistencia-segmentada | 2103bf507837d92603d241dfabfbbb20faa1fe43 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| docs/ud-roadmap-research-transfer | 6d0f096c9f3e0b9e5757157890edf86495f21bf0 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| feat/ud-03-02-i1-typed-schema | b09dcf0295eaa0cf955136af7fb7e05130adfbe2 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| feat/ud-03-02-i2-typed-state-transactions | 14dfb1855a55c74a7578124059a309ca96ae74fc | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| feat/ud-03-02-i3-composite-effects | dd73126878ec9f2139a4f41211334ef65ffa85a1 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| feat/ud-03-03-i1-procedural-contracts | 8527f18f5ba36cbf8b256c173035c62b2a59d133 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| feat/ud-03-03-i2-admission | 5587bb9ca3b869b350b3bdee13ed9643100d780b | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| feat/ud-03-03-i3-reserves-composition | 0f4ff8211aa4cda68450132ef35614ccf06aa8d7 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| fix/ud27-save-budget | 83bbecce496bbdd664caf4ce6871ed951229218f | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| test/ud-03-03-i4 | ecd1ca80f8ed75919b2a9f83b50dd8938170b243 | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |
| ud-03.05-i2-memoria | 31d3f4bf31e123ebf088b3700e1d3e557baf148b | no indicada | Conservada: sin operación de borrado disponible; recotejo final pendiente |

Resultado: 0 eliminadas, 43 pendientes por limitación operativa, 29 preservadas. No declarar limpieza completa ni solicitar auditoría final de eliminación hasta completar o recibir decisión expresa de cierre parcial.
