# UD-03.03-I1 — Implementación y evidencia de certificación

Base aprobada `8079cd9a74106733ef2d11d8237d3aff73e3b803`, merge de la PR #39. El SHA candidato y los resultados de CI se registran en la PR Draft de implementación. La aceptación del incremento requiere auditoría de ChatGPT y autorización del propietario.

## Correspondencia con el diseño aprobado

| Requisito | Implementación y evidencia |
| --- | --- |
| §10.2, identidad | `ProceduralKey` conserva la tupla ASCII validada. `CapabilityId` y `RecipeId` reutilizan `DefinitionId` con tipos distintos y cotas propias. `RecipeRef` conserva el ID, la versión y ambas huellas. Las pruebas cubren gramáticas, límites, orden lexicográfico y separación de identidad y versión. |
| P01, semilla | `SeedPolicy::derive_v1` usa un buffer fijo y encoding explícito little-endian. Reutiliza la función pura `HistoryPersistence::hash` y entrega el digest, el preimage y los primeros ocho bytes como `uint64_t` LE. Las pruebas comparan los tres vectores aprobados, el framing al máximo y SHA-256 en los límites de padding. El preview reutiliza `DeterministicRandom::next()` y toma los ocho bits altos. |
| P02, preview | Un consumidor de prueba genera dos definiciones de catálogo en dos regiones y resuelve una dependencia entre recetas de distintos packs. Usa dos propósitos, compara la salida por clave con un oráculo independiente y repite con todas las entradas y la visita invertidas. La captura antes y después verifica estado, revisión, IDs, tick, RNG y bytes de campaña. |
| P03, recetas | Una publicación de catálogo por manifiesto y dependencias con versión exacta. La búsqueda binaria sobre IDs ordenados y el recorrido iterativo de Kahn con un heap por ID dan un orden estable. Se cubren permutaciones, ciclos, autorreferencias, duplicados, versiones inválidas e incompatibles, catálogos incompatibles, referencias ausentes y los límites. |
| P04, capacidades | Orden de serialización por ID y orden topológico por dependencias. Se conservan las huellas de capacidades desactivadas. Las pruebas cubren tres packs, permutaciones, el golden de 182 bytes, cambios de campos, dependencias desactivadas y versiones incompatibles. |
| P15, proyección | La API nueva vive en un header independiente. El diff y las regresiones de visibilidad, contexto y persistencia verifican la frontera de observador y los formatos previos. |

Los constructores de manifiesto toman spans de descriptores del llamador. El preflight de cardinalidad, forma y bytes termina antes de reservar estructuras del grafo o copiar descriptores. Un fallo de asignación devuelve `allocation_failure` sin manifiesto. La búsqueda y el heap requieren `O((V + E) log(V + 1))` para el grafo y la ordenación de cada lista de dependencias tiene un máximo de 64 entradas. El almacenamiento auxiliar crece con `V + E` y el tamaño de los datos acotados.

Para recetas, el presupuesto de 8 MiB se mide con una longitud u32 por ID, u32 para versiones y cardinalidad de dependencias y 32 bytes por huella. Es una cuenta interna de campos codificables. El peor caso de ese cálculo con los límites de §10.5 es 5.685.248 bytes. Para capacidades, el peor caso del encoding v1 es 1.175.833 bytes frente al tope de 2 MiB. Ambas guardias de bytes se verifican durante el preflight. Las pruebas ejercitan la mayor cardinalidad y los IDs de 256 bytes. Alcanzar el tope de bytes exclusivamente requeriría superar antes una de las otras cotas.

## Vectores independientes

- Semilla con versión 1 y `origin/profile` de 95 bytes. SHA-256 `f6a978d0f4cf685abee28bff5f09a8ab6de1250064b2ee62282fd2e706c2536f`; semilla `6514685511367961078`.
- Variante con versión 2. SHA-256 `583591cc6e813ae3322539a4cb7e32ea7b587fa40ad5de696b47da7000b686c2`; semilla `16373541708137313624`.
- Variante con `origin/skills`. SHA-256 `f7a3dadaccb89a7cca5a1db4f5d65e28911e134f8c4257ca964ba0c6fef81265`; semilla `8978691997101106167`.
- SplitMix64 desde la primera semilla. Primeras tres salidas `7010147603977768588`, `191354784105934036` y `10109098717709888513`.
- Manifiesto de 182 bytes. SHA-256 `86386d6fcb2a35b83e7ce1493b4939f0765237cedc91c8ed4e202ffb3dcc41c8`. El test compara además los 182 bytes publicados en §10.4.

Se recalcularon los oráculos con la biblioteca estándar de Python. El siguiente código reproduce los vectores aprobados y los atributos del preview sin compilar CoreRPG.

```python
from hashlib import sha256
from struct import pack

def u32(value):
    return pack("<I", value)

def text(value):
    data = value.encode("ascii")
    return u32(len(data)) + data

def seed(master, key, version, purpose):
    data = (b"CRPG-PROC-SEED-V1\0" + pack("<Q", master)
            + b"".join(map(text, key)) + u32(version) + text(purpose))
    digest = sha256(data).digest()
    return len(data), digest.hex(), int.from_bytes(digest[:8], "little")

mask = (1 << 64) - 1
def splitmix64(state):
    state = (state + 0x9E3779B97F4A7C15) & mask
    value = state
    value = ((value ^ (value >> 30)) * 0xBF58476D1CE4E5B9) & mask
    value = ((value ^ (value >> 27)) * 0x94D049BB133111EB) & mask
    return state, value ^ (value >> 31)

key = ("test.pack", "region/a", "person", "npc/0001")
for version, purpose in ((1, "origin/profile"), (2, "origin/profile"), (1, "origin/skills")):
    print(seed(42, key, version, purpose))
state = seed(42, key, 1, "origin/profile")[2]
for _ in range(3):
    state, value = splitmix64(state)
    print(value)

base = "test.pack:base"
manifest = (b"CRPG-PROC-CAP-V1\0" + u32(1) + u32(2)
            + text(base) + u32(1) + bytes([1]) + text("standard") + bytes(range(32)) + u32(0)
            + text("test.pack:trade") + u32(2) + bytes([0]) + text("") + bytes([0x55]) * 32
            + u32(1) + text(base) + u32(1))
print(len(manifest), sha256(manifest).hexdigest())
for region in ("region/a", "region/b"):
    for owner, entity_class, local, version in (
        ("test.plan", "site", "site/1", 1),
        ("test.people", "person", "npc/1", 2),
    ):
        key = (owner, region, entity_class, local)
        print(key, [splitmix64(seed(42, key, version, purpose)[2])[1] >> 56
                    for purpose in ("origin/profile", "origin/skills")])
```

## Inventario y reproducción

- `include/corerpg/procedural.hpp` y `src/procedural.cpp` contienen los contratos puros.
- `CMakeLists.txt` y `tests/CMakeLists.txt` integran Core y las pruebas en la matriz existente.
- `tests/procedural_test.cpp` contiene golden, casos válidos, rechazo, orden y límites.
- `tests/procedural_allocation_test.cpp` aísla la inyección de fallos de heap.
- `tests/procedural_preview_test.cpp` contiene el consumidor de prueba y la comprobación de pureza.
- Este informe documenta trazabilidad, decisiones y reproducción.

Los seis trabajos de `.github/workflows/ci.yml` reproducen las configuraciones de GitHub Actions. Se puede seleccionar el incremento con `ctest --test-dir <build> -R '^Procedural' --output-on-failure`. El conteo de la PR corresponde a CTest e incluye los procesos registrados por las regresiones previas.

La comprobación de catálogo en I1 es estructural. La autoridad de catálogo, la admisión, la persistencia del manifiesto y la migración quedan en sus puertas aprobadas. Una semilla de 64 bits admite colisiones y las huellas representan contenido aportado por el productor. Las exclusiones cubren WorldState, TypedState, SaveBudget, SAVE, History, agenda, acciones, proyecciones y RNG de simulación, además de contratos normativos, oráculos, fixtures históricos, pins y repositorios consumidores.

## Corrección A-I1-01

Sobre `0953f6b27c82e4a8a7425fe1a55002cdde590c7a`, la inyección de `std::bad_alloc` en la segunda y la tercera reserva durante la asignación de los tipos reales reprodujo la incoherencia entre el texto, el pack y la ruta de los IDs. El repro también detectó asignación parcial de `RecipeRef` y de la tupla de `ProceduralKey`. [Dictamen de auditoría](https://github.com/robdor80/CoreRPG/pull/41#issuecomment-7349625656)

`ProceduralId` y `ProceduralKey` construyen una copia completa antes de reemplazar el destino mediante asignación por movimiento no lanzable. `RecipeRef` asigna primero el ID transaccional y después su versión y sus huellas, que se copian sin asignar memoria. Los manifiestos validados se transfieren mediante el propietario de `ProceduralResult`, con construcción y asignación por valor deshabilitadas.

Cinco pruebas nuevas barren los puntos de fallo por copia, verifican ambos operandos, reutilizan los IDs y referencias en los constructores de manifiestos, comprueban la semilla de la clave y ejercitan la transferencia sin asignación del propietario. La corrección conserva `DefinitionId` legacy, las gramáticas, los encodings y todos los golden.
