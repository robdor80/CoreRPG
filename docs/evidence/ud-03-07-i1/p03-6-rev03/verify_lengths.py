"""Modelo de costes de REV-03. No implementa firmas, proveedor ni codec de Core."""
from dataclasses import dataclass, replace
from hashlib import sha256
from struct import pack


def check(ok):
    if not ok:
        raise AssertionError("invariante incumplida")


def record(payload):
    return pack("<I", len(payload)) + payload


# Proyección sintética de un corte sin altas. Sólo varían los bytes externos.
# Valores de prueba para D, inner y B. Las cuotas incluyen derechos previos.
D, INNER, B = 900, 113, 0
NAMES = ("Q", "OR", "G", "archivo")
OTHER = (23, 31, 31, 31)
U_MAX = 2**64 - 1


@dataclass(frozen=True)
class Descriptor:
    intent: int = 64
    act: int = 64
    proof: int | None = 64
    ceiling: int = 96
    # Longitudes de envoltura, índice, copia y compromiso externo adicionales.
    extras: tuple = (12, 16, 0, 80)
    trusted: bool = True


@dataclass(frozen=True)
class Root:
    used: tuple = (1000, 2000, 5000, 4000)
    held: tuple = OTHER
    ordinal: int = 9
    published: tuple = ()


def increment(q):
    return (q, D + q, B + D + q, INNER + D + q)


def counters(used):
    # Dos cantidades físicas proyectadas. No es el write-set completo B3.
    return b"".join(pack("<IQQQ", kind, 0, 1, amount)
                    for kind, amount in ((2, used[1]), (37, used[0])))


def opaque(message, width):
    # Patrón determinista de la longitud solicitada. Sin claves ni autenticación.
    return (sha256(message).digest() * ((width + 31) // 32))[:width]


def width(x, lo, hi):
    return type(x) is int and lo <= x <= hi


def quote(d):
    fields = (d.intent, d.act, d.proof)
    if not (d.trusted and width(d.ceiling, 1, 2**32-1)
            and all(width(w, 1, d.ceiling) for w in fields)
            and len(d.extras) == 4 and all(width(w, 0, U_MAX) for w in d.extras)):
        return None
    bundle = 32 + 483 + 108 + sum(fields)
    if bundle - 4 > 2**32 - 1:
        return None
    # El testigo externo del modelo lleva dos snapshots de 2 x 28 B y un hash.
    q = (2 * 2 * 28 + 32) + bundle + sum(d.extras)
    return increment(q) if max(increment(q)) <= U_MAX else None


def attempt(before, d, caps, fault=None, slack=0):
    cost = quote(d)
    if cost is None:
        return before, "descriptor", 0
    # Reserva privada máxima, superior al gasto si se especifica holgura.
    for i, (used, held, cap, exact) in enumerate(zip(before.used, before.held, caps, cost)):
        if not (0 <= used <= cap <= U_MAX and held <= cap - used
                and exact + slack <= cap - used - held):
            return before, NAMES[i], 0
    # Los dos testigos anteriores ya tienen representación conocida.
    intent = opaque(b"prior-intent", d.intent)
    act = opaque(b"prior-act" + intent, d.act)
    after = tuple(u + c for u, c in zip(before.used, cost))
    snapshots = counters(before.used) + counters(after)
    entry = sha256(b"J-model" + snapshots).digest()
    external = snapshots + entry
    message = entry + sha256(external).digest() + sha256(intent + act).digest()
    # Una sola respuesta. Los fallos simulados se inyectan tras cerrar el plan.
    expected = (d.intent, d.act, d.proof) + d.extras
    actual = list(expected)
    for index, change in (fault or {}).items():
        actual[index] += change
    proof = opaque(message, actual[2])
    extras = tuple(bytes(n) for n in actual[3:])
    row = record(pack("<Q", before.ordinal + 1) + record(bytes(483))
                 + record(intent) + record(bytes(108)) + record(act) + record(proof))
    measured = tuple(map(len, (intent, act, proof) + extras))
    physical = len(external + row + b"".join(extras))
    if measured != expected or increment(physical) != cost:
        return before, "longitud", 1
    # Verificación de la instantánea usada para formar el mensaje.
    check(snapshots == counters(before.used) + counters(after))
    check(after[0] - before.used[0] == physical)
    check(after[1] - before.used[1] == D + physical)
    check(after[2] - before.used[2] == B + D + physical)
    check(after[3] - before.used[3] == INNER + D + physical)
    return Root(after, before.held, before.ordinal + 1,
                before.published + ((message, external, row, extras),)), "ok", 1


def main():
    before = Root()
    base = Descriptor()
    bad = [replace(base, proof=None, ceiling=64), replace(base, trusted=False),
           replace(base, proof=97), replace(base, intent=0), replace(base, act=None),
           replace(base, extras=(12, 16, 0, U_MAX)),
           replace(base, ceiling=2**32-1, proof=2**32-1)]
    for i in range(4):
        # Un coste dependiente de la firma o del contenido carece de valor previo.
        unknown = list(base.extras)
        unknown[i] = None
        bad.append(replace(base, extras=tuple(unknown)))
    for d in bad:
        root, reason, calls = attempt(before, d, (U_MAX,) * 4)
        check(root is before and reason == "descriptor" and calls == 0)
    print("Preflight rechazado antes de solicitar respuesta final:", len(bad))
    rejected = 0
    for size, golden in ((64, (1067, 1967, 1967, 2080)),
                         (96, (1099, 1999, 1999, 2112))):
        d = replace(base, proof=size)
        check(quote(d) == golden)
        caps = tuple(u + r + c for u, r, c in zip(before.used, before.held, golden))
        root, reason, count = attempt(before, d, caps)
        check(reason == "ok" and count == 1 and root.ordinal == before.ordinal + 1)
        check(len(root.published) == 1 and root.held == OTHER)
        check(tuple(u + h for u, h in zip(root.used, root.held)) == caps)
        row = root.published[0][2]
        check(len(row) == (815 if size == 64 else 847))
        print("ProofAuth", size, "BundleRow", len(row), "delta Q OR G archivo", *golden)
        # La reserva máxima supera el cargo real en 17 B por dimensión.
        roomy = tuple(v + 17 for v in caps)
        check(attempt(before, d, roomy, slack=17) == (root, "ok", 1))
        for i, name in enumerate(NAMES):
            short = list(caps)
            short[i] -= 1
            r, reason, calls = attempt(before, d, short)
            check(r is before and reason == name and calls == 0)
            rejected += 1
        for fault in ({2: -1}, {2: 1}, {3: -1}, {4: 1}, {5: 1}, {6: -1},
                      {2: -1, 4: 1}, {3: 1, 6: -1}):
            r, reason, calls = attempt(before, d, roomy, fault)
            check(r is before and reason == "longitud" and calls == 1)
            rejected += 1
    print("Rechazos por cuota o desviación física sin publicación:", rejected)
    print("PASS modelo H02-R1 | Core, proveedor, DMP y restore NOT_RUN")


if __name__ == "__main__":
    main()
