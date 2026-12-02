# UD-03.03-I2 — Diseño de admisión persistente / G1-I2

2026-12-02. Diseño técnico candidato, no implementación ni certificación. Base funcional I1 fusionada: 3c7a714eb9e154f28c0bc51db23738355549c7b8 (#41, candidato 8527f18f5ba36cbf8b256c173035c62b2a59d133, CI previa 12/12, A-I1-01 resuelta). CI posfusión certificada: [46914388301](https://github.com/robdor80/CoreRPG/actions/runs/46914388301) y [46914301791](https://github.com/robdor80/CoreRPG/actions/runs/46914301791), 6/6 PASS cada una verificadas por SHA exacto. No iniciar código hasta certificar I1 y ratificar esta puerta mediante revisión/CI documental. El propietario autoriza I2 y delega permanentemente las fusiones; se mantienen puertas técnicas. Complementa [diseño aprobado](ud-03-03-procedural-admission.md), §§2,4,5,9.2,10.6 y [UD-02 normativo](https://github.com/robdor80/Videojuego_StarTrek/blob/757f83c49018951a625502f2a60c9494a5385257/proyecto/docs/architecture/host/UD_02_CONTRATOS_UNIVERSO_DINAMICO_v1_2026-11-29.md) C01–C03/C07/C08, sin modificarlo.

## 1. Auditoría y arquitectura

Fuentes del SHA fusionado: typed_state.hpp, world_state.hpp, persistence.hpp, campaign_persistence.hpp, typed_schema.hpp, content_catalog.hpp, src/typed_state.cpp, typed_state_internal.hpp, composite_effects.cpp, typed_persistence.cpp, typed_persistence_internal.hpp, persistence.cpp, persistence_internal.hpp y campaign_persistence.cpp. Auditoría estática, sin nueva compilación ni benchmark.

- I3 copia State y WorldState, desliga el slot sólo en scratch privado, utiliza primitivas estructurales y valida conservación, presupuesto, estructura, invariantes snapshot y dominio antes de swap. La transacción exige actor activo, participante y revisión. CompositeEffect carece de binding. Prohibido aplicar transacción sobre mundo vivo y después insertar origen.
- Elegir un subestado procedural inmutable compartido dentro de typed::detail::State, que WorldState y snapshots ya poseen. Registro único ordenado por ProceduralKey; índice inverso reconstruible ordenado por EntityId, no segunda autoridad. Copiar subestado sólo al admitir; mutaciones ordinarias comparten el mismo registro/payload inmutable. Igualdad por contenido, no direcciones; sin punteros persistentes, sin almacenamiento proporcional a latentes ni copia de todo el estado adquirido.
- Profile añade configuración procedural opt-in, propiedad compartida inmutable de manifests I1 y callback de admisión con ID/versión positivos. Preservar agregados históricos, APIs y bytes sin configuración. Catálogo de confianza prestado en la operación, sin retener puntero en estado. Publication fingerprint suministrado por adaptador de confianza, no autentica bytes del catálogo. Resolver DefinitionId en ContentCatalog y validar publicación, receta, namespace propietario y permiso cross-pack. No equiparar RecipeId, TypeId y DefinitionId.
- Revalidar forma y coherencia de key/ID/pack/path/value en frontera autoritativa; un objeto movido desde origen no se presume válido. Copy-before-commit, sin asignaciones tras publicación; probar especialmente MSVC debug y allocation failures.

## 2. Activación y autoridad

API ilustrativa: activate_procedural para mundo legacy elegible con enrollments no vacíos y configuración confiable; activate_and_admit para mundo prístino; admit para perfil opt-in activo. La primera conserva reglas de activate. La segunda configura perfil y admite lote no vacío en el mismo scratch y una publicación: issued=0, revision=0, sin tablas, typed slot ni activation_blocked, timeline tick inicial 0 sin registros. No guardar un perfil vacío ni relajar domain_snapshot (rechaza entities.empty), no inventar actor. No convertir automáticamente v4 activo; migración explícita fuera de I2. No inferir orígenes para legacy, no reabrir History v1.

Normal exige actor existente, enrolado, activo y en ámbito; contract_version=1, CampaignId, request_id, principal, authority, provenance, action_kind no cero y expected_revision actual. Bootstrap es variante explícita sin actor, exclusivamente activate_and_admit; actor 0 no válido en operaciones ordinarias. Si todos los actores mueren, no adquirir autoridad automáticamente; futura política sistémica requiere diseño. BootstrapDependencies selecciona dependencias, no concede permiso.

AdmissionValidator obligatorio, identidad/version persistente, función estática confiable, pura, sin reentrada/I/O/azar, vista before/after acotada con binding/origen sólo dentro del ámbito. Valida bootstrap, normal, no-op/reintento y compatibilidad de restore; false/excepción/alloc rechaza. Mantener invariantes snapshot por domain_snapshot/domain_bootstrap en scratch completo; callback de admisión valida este acto específico, no fabricar CompositeTransaction ordinaria. Ambos validadores vinculados al mismo perfil; no serializar callbacks. HOST autentica principal, ordena y delimita capacidades/ámbito. Nada de mapping privado a cliente.

## 3. Entrada y ownership

Candidato: key, RecipeRef exacto en manifiesto, origin_kind (1 authored, 2 procedural), definición existente, tipo, lifecycle inicial, propiedades iniciales, contenedor opcional y relaciones iniciales salientes. Reservas/population origin, transferencias, observaciones, actualizaciones de existentes y migración fuera de I2. Core construye el payload canónico a partir de los efectos iniciales validados; no acepta blob opaco arbitrario.

Referencias por ProceduralKey admitida o dentro del lote, o EntityId legacy enrolado de misma campaña sin origen procedural. Rechazar alias numérico a entidad procedural, IDs futuros, claves ausentes, refs no autorizadas. Verificar tipo real/candidato. Canonicalizar por key, propiedades por PropertyId, relaciones por (RelationKind,target lógico), rechazar duplicados. Colecciones preservan orden y cardinalidad del schema. Cada nuevo candidato posee su creación, binding y estado inicial, contención y relaciones salientes; no relaciones que parten de existente. Targets existentes sujetos a mismas guardias I3 de mutabilidad/participación si estructurales; lecturas no conceden escritura. Scope único, disjunto y con actor si normal; dependencias de invariantes explícitas. No conocimiento implícito.

Preflight: 64 efectos solicitados contando creación + binding como dos, más una unidad por contención o relación saliente; origen inseparable del alta. Máximo 32 candidatos por petición, también reintentos. Límites I3 193 participantes, 64 lecturas, 65536 enrollments, 262144 propiedades/ítems; schema sin cambios. Contar altas nuevas para estado y todas las propuestas para trabajo; no truncar. Reserva/origen poblacional no admisible aún.

## 4. Registro, encoding y reintento

Registro key completa, ID emitido, RecipeRef exacto congelado, payload inicial normalizado; origin_kind en payload. Binding inmutable coincide con definición inicial y tipo enrolado coincide con tipo inicial, no comparar lifecycle, contención, relaciones o propiedades adquiridas actuales con origen. Refs históricas deben apuntar a emitidos, no necesariamente activos. Hash opcional derivado, nunca identidad ni sustituto de bytes. <=65536 registros y <=enrollments. Lookup privilegiado por key/ID, conservar tras muerte/traslado/restore.

Encoding candidato origin v1: ASCII CRPG-PROC-ORIGIN-V1 + NUL, u8 kind, str(definition), str(type), u8 lifecycle, u32 count properties; por propiedad str(id), u8 forma (1 scalar, 2 collection seguida de u32 count), átomos. Átomo u8 tag: 1 boolean u8 0/1; 2 signed u64 módulo 2^64 + str(unit); 3 unsigned u64 + str(unit); 4 fixed u64 raw módulo 2^64 + u8 scale + str(unit); 5 enum str(symbol); 6 ref (ref lógica + str(type)). Ref lógica u8 1 + cuatro str key, o 2 + u64 ID legacy. u8 contenedor 0 ausente, 1 + ref; u32 relaciones, cada u64 kind + ref. str=u32 LE length + ASCII conforme a schema/DefinitionId y cotas respectivas. Enteros LE, orden refs por tag y key tupla o ID numérico. Ausencia de propiedad es ausencia en lista, colección vacía explícita. No representación nativa/ordinal variant. Payload <=16 KiB, lote <=512 KiB; preflight checked, límite DefinitionId legacy de PersistenceLimits, sin recortar. Receta e identidad separadas; igualdad exacta de key, RecipeRef y bytes. Restore valida canonicalidad, schema, refs y binding, sin regeneración ni comparación con estado adquirido.

Validar campaña/perfil/revisión/ámbito/forma y autoridad incluso si todo existe. No mapping si denegado. Stale siempre rechazo, duplicado intra-lote aunque idéntico rechazo, cualquier conflicto aborta todo. Todos existentes idénticos -> mismos IDs sin mutación/revisión/azar/tick, sin reaplicar efectos aunque fallecidos o trasladados; autorización de reintento no exige destinatarios vivos. Si mixto, sólo nuevas altas en orden key y sólo sus efectos; referencias existentes sin reset. No rechazar idénticos por cambios vitales posteriores. request_id no dedup universal. Diferentes visitas equivalencia por key y refs lógicas, no ID ni bytes, si recetas independientes; mismo orden y entradas producen bytes idénticos.

## 5. Staging y atomicidad

Reutilizar/factorizar planificación y staging I3; no duplicar lógica de conservación/tipos. Plan ordenado, mapping completo, todos los enrollments nuevos antes de resolver props/refs; crear, bind, propiedades iniciales, contención/relaciones en scratch. Revisiones según primitivas I3, al menos un incremento al publicar cambio; bootstrap incluye activación, comprobar overflow/monotonicidad. Conservar política de valores iniciales I3; sin transferir/ajustar existentes. Validar estructura, typed state completo, registro/índice, SaveBudget, invariantes snapshot y AdmissionValidator contra candidato real. Escritor único, no reentrada. Preparar recibo antes del commit, preferir array fijo de mappings ordenados por key (índice al input o ID, no asignaciones tras swap). Único swap noexcept con typed slot ya preparado. Rechazo preserva bytes, raíz, ID máximo, revisión, RNG y tick. RAM swap no es durabilidad física. Legacy mutators siguen bloqueados; CompositeTransaction ordinaria puede seguir creando no procedurales por sus reglas pero no registrar key/origen ni sustituir bindings. No cambiar orden/semántica ordinaria.

## 6. Codec y presupuesto

SAVE v5 opt-in y CRPGTIME v3; v1–v3 legacy y v4 typed + envelope v2 preservan lectores y bytes. SAVE v5: header v3 96B con versión 5 y dos longitudes u64 LE (typed section, procedural section), mismo body legacy y typed section v4 intacta, luego procedural section, CRC32C final existente. Typed section <=16 MiB. CRPGTIME v3 mismo framing 44+4B y tick policy1, exclusivamente SAVE v5 y agenda vacía. Rechazar cruces, versiones incompatibles, campos inesperados, trailing y downgrade. History v1 no admite perfil procedural. Configuración de confianza exacta, no sólo digest; no callback ni presupuesto en identidad wire.

Sección candidata v1: ASCII CRPG-PROC-STATE-V1 + NUL, u32 section_version=1, u64 admission_validator_id, u32 admission_validator_version, u32 len + encoding canónico CapabilityManifest I1, 32B fingerprint publicación catálogo, u32 recipe_count; recetas orden RecipeId: str(id), u32 version, 32B recipe_fingerprint, u32 dep_count, cada dep str(id)+u32 version orden ID (publication común). u32 origin_count, registros orden key: cuatro str, u64 EntityId, u32 recipe_ordinal (base cero en lista exacta de recetas), u32 payload_len + payload v1. Ordinal sólo referencia wire a tabla congelada, no identidad ni offset físico. Sin índices derivados ni hashes duplicados. Comprobar tamaños, tags, cotas, checksum, orden/duplicados antes de reservar; compare bytes exactos con trusted config; reconstruir índice y verificar typed state/binding antes de publicar. Snapshot público permite editar tablas: validate/restore también comprueban consistencia, no sólo decode. History/downgrade fallan cerrados. Inspector privilegiado coherente sin extender Visibility/ObserverView/ContextBuilder.

Cotas: sección procedural <=32 MiB incluye manifests/orígenes; <=65536 registros; payload <=16KiB y lote <=512KiB. No elevar límites previos ni max_bytes 64 MiB por defecto. Presupuesto exacto B=base v3 incl CRC y max(observados,reservados) RNG +16B headers v5 +48B envelope v3 + typed section + procedural section. Registro =32B+sum(key)+payload; key máx384B, registro máx416+payload. Ejemplo aritmético no benchmark: 10k orígenes key media 48B y payload256B ->3.36MB; payload1024B ->11.04MB, más manifests, bindings, estado tipado y mundo. I1 maxima manifest ~1.18MB y recipes ~5.69MB. Techos simultáneos pueden no caber, rechazo explícito. No prometer capacidad sin medir. Shared immutable registry/payload, no copiar payload entero en mutación ordinaria. Accounting derivado verificable contra encoder real. Medir RSS/tiempo staging en 1k/10k para I4; no imponer 100k en I2.

Actualizar conjuntamente prepare_save_budget, fits_save_budget, encoded_size, snapshot_accounting y activación/restore/structural/typed-only; preservar sección procedural, reserva RNG, envelope. Checked arithmetic y size_t; cambios de presupuesto restore recalculan antes de swap. Streams externos fuera de reserva siguen fuera de garantía #27. Comparar tamaños exactos y +-1 SAVE/envelope. Igualdad/copia/swap/History/callbacks y dominio restore. Segmentación posterior conserva key/ID y origen, raíz lógica indivisible, no diseño físico ahora.

## 7. Puerta de implementación

Una rama/PR Draft I2 independiente, sin I3/I4. Antes de código: ratificar golden independientes origin y sección, incluyendo referencia, manifest y archivo v5/v3 mínimo; revisar History/Inspector/validación estructural y reglas de autoridad/callbacks. Si requiere subdivisión, commits internos: contrato/API y pruebas red; staging/rollback; codec/budget; certificación. No fusionar incremento parcial sin persistencia conjunta. Codex Local GPT-6.2 Medium recomendado por Windows, proceso nuevo y medición local; Cloud posible para desarrollo, no sustituye evidencia MSI. Evitar laboratorios repetidos, conservar evidencias pequeñas, limpiar sólo temporales propios. Sin pins consumidores.

P04 restore exacto; P05 vigente/stale, muerte/traslado, restore; P06 origen diferente aun con digest coincidente, mixto; P07 permutaciones por key; P08 scope/autoridad/binding/catálogo/versiones/refs/ciclos/tipos; P09 fallos en todos puntos incluido último efecto/recibo, alloc/callback false/throw/overflow; P10 regresión #27 y combinación exacto/+-1, mutaciones posteriores, reserva RNG; P13 golden completo, proceso nuevo, corrupción con CRC recalculado, duplicate keys/IDs, binding y schema incompatible, formatos históricos/downgrade; P14 History; P15 privacidad; P16 bootstrap único y guardias. Rechazos byte a byte con RNG/tick/revision/IDs/manifests. Core-only y ContentJson+pack, GCC/MSVC, ASan/UBSan, CI exacta pre y posfusión. Al modificar estado/codec exigir regresiones históricas Core y compatibilidad HOST/Nimroel si evidencia afectación de lectores/bytes/ABI históricos; P20 integral obligatorio al cierre .03. No modificar oráculos. Informar tiempos/bytes y límites sin prometer C07 hasta medir hardware. Android físico separado. No implementar reservas, segmentación física, economía, agenda, psicología, genética, fisiología, generaciones, render ni cambios HOST.

Estado: G1-I2 revisada y ratificada en §9, pendiente CI documental y fusión. I1 certificada. Sin certificación funcional I2.


## 8. Golden preliminares independientes (Python struct/hashlib)

No ejecutan Core. Caso de encoding, no prueba de autoridad ni archivo completo: key persona (test.pack,region/a,person,npc/0001), key sitio (test.pack,region/a,site,site/1). Persona procedural activa, definición test.pack:resident, tipo person, enabled=true, home ref tipada site por key y contenedor sitio; sin relaciones. Sitio authored activo, definición test.pack:outpost, tipo site, sin props/contención/relaciones. IDs 1/2 respectivamente en orden key. RecipeIds test.pack:person y test.pack:site v1, fingerprints 0x11 y 0x22 repetidos 32 veces, persona depende de sitio v1, catálogo 0x33 repetido, capability manifest vacío I1, admission validator ID7 v1. El schema y archivo completo se fijan en §9. Los tres vectores se recalcularon independientemente y coinciden.

- Payload persona: 183B, SHA256 9913e54f1876ccc8b21e929e62277132862887cfada219e2730823191a0f91b8.
- Payload sitio: 60B, SHA256 4158a5e23f73534e39e41da8f993038916368e2cd68b294e55e1ddb4e9135f1b.
- Sección completa: 609B, SHA256 38969e791aa7ca6253116ae230361c60471f319d5b2a6898e996ca05865af484.

Reproducción independiente:
```python
import struct as s, hashlib as h
u8=lambda x:s.pack('<B',x)
u32=lambda x:s.pack('<I',x)
u64=lambda x:s.pack('<Q',x)
t=lambda x:u32(len(x))+x.encode('ascii')
k=lambda xs:b''.join(map(t,xs))
person=('test.pack','region/a','person','npc/0001')
site=('test.pack','region/a','site','site/1')
ref=u8(1)+k(site)
p=b'CRPG-PROC-ORIGIN-V1\0'+u8(2)+t('test.pack:resident')+t('person')+u8(1)+u32(2)+t('enabled')+u8(1)+u8(1)+u8(1)+t('home')+u8(1)+u8(6)+ref+t('site')+u8(1)+ref+u32(0)
q=b'CRPG-PROC-ORIGIN-V1\0'+u8(1)+t('test.pack:outpost')+t('site')+u8(1)+u32(0)+u8(0)+u32(0)
cap=b'CRPG-PROC-CAP-V1\0'+u32(1)+u32(0)
recipe=lambda name,fp,deps:t(name)+u32(1)+bytes([fp])*32+u32(len(deps))+b''.join(t(d)+u32(1) for d in deps)
recipes=recipe('test.pack:person',0x11,['test.pack:site'])+recipe('test.pack:site',0x22,[])
record=lambda key,id,ordinal,payload:k(key)+u64(id)+u32(ordinal)+u32(len(payload))+payload
section=b'CRPG-PROC-STATE-V1\0'+u32(1)+u64(7)+u32(1)+u32(len(cap))+cap+bytes([0x33])*32+u32(2)+recipes+u32(2)+record(person,1,0,p)+record(site,2,1,q)
for b in (p,q,section):
    print(len(b),h.sha256(b).hexdigest())
```


## 9. Ratificación técnica G1-I2 — 2026-12-02

I1 certificada en el SHA de fusión 3c7a714eb9e154f28c0bc51db23738355549c7b8: 12/12 trabajos posfusión en dos ejecuciones push, verificados directamente. Main ac678a8b9d1e2bf3eb9a2463fe9753d050fadc5c sólo añade cinco Markdown INV-08 sin interferir. CI del diseño preliminar #44 46916816720: 6/6 PASS. La revisión actual requiere su propia CI; no afirmar que se ejecutó código I2.

Aclaraciones obligatorias que prevalecen sobre formulaciones anteriores:
- Mantener la autoridad preexistente: el propietario confía en un perfil enlazado, no en un booleano del llamador. El namespace de la clave coincide con el de la receta; la definición de entidad puede ser cross-pack autorizada. En opt-in legacy activation también invocar AdmissionValidator con fase explícita de activación, sin admitir origen ficticio; en restore no inventar actor/principal de una transacción pasada. Las vistas se limitan al scope de cada llamada. La autorización se comprueba antes de devolver mapping o información de conflicto; cualquier consulta privilegiada queda en frontera de confianza. Una receta con dependencia en manifiesto no impone por sí sola una relación de entidad; sólo las refs concretas del candidato. No usar actor muerto ni actor ficticio para bootstrap; no habilitar un escritor sistémico general todavía.
- Las propiedades canónicas se validan mediante SchemaRegistry: tipos, propiedades y enums empiezan por a–z, luego a–z/0–9/underscore; unidades pueden ser vacías o dotted válidas. Las DefinitionId siguen gramática legacy. Ref histórica normalizada debe resolver tipo/identidad; validar required y conservation según el esquema inicial, sin exigir estado actual igual a origen. Validar que la relación kind sea no cero y que la contención inicial no se apunte a sí misma. El ciclo se comprueba sobre el candidato vivo cuando se aplica un alta, no sobre un grafo de contenciones de origen que podría representar instantes distintos. Reintento idéntico no puede revalidar efectos estructurales originales como si se ejecutasen hoy.
- Perfil procedural exige composite_validator y AdmissionValidator. La API activate ordinaria debe rechazar configuración procedural si no pasa por la activación autorizada; no abrir una ruta por el constructor Profile. Mantener la ruta legacy sin opt-in intacta. En restore validar misma configuración exacta de capabilities/recipes, identidad/version de los validadores y callbacks del destino ya enlazado. Verificar catálogo en restore con bindings/refs y política, no sólo fingerprint. No permitir alias mutable de manifests.
- Revisión inicial de bootstrap: +1 activación, +1 por creación, +1 por binding efectivo, +1 por contención/relación efectiva (semántica existente); comprobar overflow antes de commit, no emitir revisiones por registro de origen adicional. Los dos IDs y sus bindings y contención del golden suman revisión 6. No-op idéntico a revisión UINT64_MAX admisible si autoridad válida y no hay cambio; nuevo efecto rechaza overflow. No se modifican reglas de revisión legacy.
- En Inspector::diagnose, la vista actual sólo verifica estructura legacy y budget de registros. Incorporar validación de origen en perfil opt-in, con conteo de registros/bytes de trabajo y scratch explícito dentro de límites diagnósticos; no clonar ni serializar mundo vivo. Inspector::diagnose_snapshot usa Persistence::validate y debe rechazar manipulación de bindings/format_version. No ampliar proyección pública. History v1 tiene detección explícita SAVE v4 en read_segment y validate_active, y guardias typed_profile_active; extender rechazo explícito a SAVE v5 y CRPGTIME v3 en todos los puntos (incluyendo wire_version de checkpoints). No modificar HistoryHash ni oráculos. Validación estructural verifica revision>=issued y cuenta bindings/aristas; conservarla. Decode v5 preflight ambos tamaños antes de restar, verificar CRC y framing antes de reservas, validar todo antes de swap. Tests de snapshot falsificado y envelope mezclado obligatorios.
- Perfil opt-in con cero orígenes (activación legacy autorizada) usa v5 siempre; v4 no representa dicho perfil. El envelope v2 sólo admite v4, v3 sólo v5, no inferir por has_typed_profile a secas. Mantener funciones deserialize_typed/restore_typed/load_typed con contrato explícito según perfil; no permitir v5 con Profile histórico, ni v4 con Profile procedural. Comparación exacta de manifests; bytes de v4 intactos. Accounting incluye sección nueva en toda mutación incluso typed-only. Límites diagnósticos y de persistencia son independientes. No subir techos para pasar pruebas.

### Golden de archivo completo v5 / envelope v3

Fixture §8: schema namespace test.pack v1, tipos person y site ordenados, person tiene enabled bool y home ReferenceSpec(site), ambas required/read_only/privileged_only; site sin propiedades, sin reglas conservation. CampaignId bytes 01 seguidos de quince 00, validator_id=8/version=1, admission_validator_id=7/version=1, RNG master_seed=42 sin streams, tick=0, issued=2, revision=6, un link (1,2), dos bindings (1,test.pack:resident),(2,test.pack:outpost), demás tablas vacías. Fixture catálogo debe declarar ambas definiciones. No es perfil de producto. Schema encoding y typed section conservan v4 existentes. Golden externos (calculados con Python stdlib):
- Descriptor schema 116B, SHA256 37bf2b7bcea7bdcc4e49dfef6ff2809c3964e988cec1925ada630c5470dd130e; FNV1a 4992755944529447187.
- Typed section 217B, SHA256 59db1de0d8eb633898685841d9990083142b6ffe1b302eb266e66761c39b24a7.
- SAVE v5 1017B, SHA256 defca1555d30671871d271ec53f62292a427c9bc566418607c92717c0404a04f, CRC bytes LE 96be1a53.
- CRPGTIME v3 1065B, SHA256 673afabdb98ea097b19dd8b0895021fa20c4e910a7fe891e3411c443bae78acf, CRC bytes LE feb31dc5.

Continuación del script independiente §8:
```python
u16=lambda x:s.pack('<H',x)
schema=t('corerpg.typed.schema')+u32(1)+t('test.pack')+u32(1)+u32(2)+t('person')+u32(2)+t('enabled')+bytes([1,0,0,0,1])+t('home')+bytes([1,0,0,0,6])+t('site')+t('site')+u32(0)+u32(0)
f=14695981039346656037
for b in schema:
    f=((f^b)*1099511628211)&((1<<64)-1)
typed=bytes([1])+bytes(15)+u64(8)+u32(1)+u64(f)+u32(len(schema))+u32(2)+u32(2)+schema+u64(1)+u16(0)+u8(1)+u64(2)+u16(1)+u8(1)+u64(1)+u16(0)+u8(1)+u8(1)+u64(1)+u16(1)+u8(6)+u64(2)
def crc32c(b):
    c=0xffffffff
    for x in b:
        c^=x
        for _ in range(8):
            c=(c>>1)^(0x82f63b78 if c&1 else 0)
    return c^0xffffffff
save=b'CRPGSAVE'+u32(5)+u32(1)+b''.join(map(u64,[2,6,42,1,0,2,0,0,0,0]))+u64(len(typed))+u64(len(section))+u64(1)+u64(2)+u64(1)+t('test.pack:resident')+u64(2)+t('test.pack:outpost')+typed+section
save+=u32(crc32c(save))
env=b'CRPGTIME'+u32(3)+u64(len(save))+u64(0)+u64(0)+u64(1)+save
env+=u32(crc32c(env))
for b in (schema,typed,save,env):
    print(len(b),h.sha256(b).hexdigest())
```

Dictamen favorable G1-I2 documental, condicionado a CI y fusión de esta revisión. Las decisiones y golden son contrato candidato ratificado por dirección, no evidencia de implementación. Codex debe contrastar con tipos reales y elevar discrepancias antes de alterar contrato; ejecutar fixture, no autocertificar golden. La autorización general del propietario permite continuar automáticamente al siguiente incremento cuando el anterior esté certificado y la nueva puerta técnica satisfecha. Si requiere Codex Local, el propietario recibe prompt; no se presume acceso a MSI desde ChatGPT.
