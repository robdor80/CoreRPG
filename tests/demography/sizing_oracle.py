"""Independent B3/B4/REV-03 *length* fixture, not a DMP codec.
Packing uses fixed-width fields and dummy values solely to measure framing.
These records are NOT admissible evidence or a persistence image.
"""
import struct

def p(fmt, *args):
    return struct.pack("<" + fmt, *args)

def record(body):
    return p("I", len(body)) + body

def key(s):
    return p("I", len(s)) + s

def witness(account, unit):
    # unsigned before+after each tag(1)+value(8); four reservation U
    return (p("Q", account) + key(b"stock") + key(unit) + p("BB", 0, 1)
            + p("BQBQ4Q", 1, 2, 1, 1, 1, 0, 1, 0))

def receipt():
    # fixed 77 byte B4 canonical receipt without created IDs, widths only
    return p("B5Q I", 1, 1, 1, 1, 1, 1, 0) + bytes(32)

def entry(selector, unit):
    header = bytes(160)
    witnesses = witness(1, unit) + witness(2, unit) if selector == 1 else b""
    return record(p("B", selector) + header + receipt() + witnesses)

def proof(selector, auth_bytes):
    # pubOrdinal, eventId, writer, entryHash, proofDigest, Auth108, provider
    return record(p("BQQI", selector, 1, 1, 10) + bytes(64) + bytes(108) + bytes(auth_bytes))

def main():
    assert len(receipt()) == 77
    assert len(witness(1, b"u")) == 74
    assert len(witness(1, b"unit")) == 77
    for unit, j in [(b"u", 390), (b"unit", 396)]:
        assert len(entry(1, unit)) == j
        assert len(entry(2, unit)) == len(entry(3, unit)) == 242
        assert len(proof(1, 64)) + 8 == 269
        assert len(proof(2, 64)) == len(proof(3, 64)) == 261
    # Closed REV-03 profile. Aggregate the framed rows independently.
    mib = 1 << 20
    n, k = 10000, 10002
    dev = 10 + 12 + len(b"person") + 3 * (8 + 16 + 1 + 32 + 2) + 2
    f7 = k * 93
    agenda = 4*mib + k*(3*136 + 165 + 108 + 106) + max(f7, 36 + dev + k*88)
    d = 212 + 2*76 + 253 + 45 + mib
    q = mib + n*(118 + 95 + 3*142 + 34 + 31)
    for _ in range(k):
        d += len(record(bytes(112))) + sum(len(entry(t, b"u")) for t in (1, 2, 3))
        q += 8 + sum(len(proof(t, 64)) for t in (1, 2, 3))
    origins = 2*mib + d + q
    root = 16*mib + 228 + 16*mib + 4096*16 + d + q
    totals = (agenda, d+f7, q, origins, root, root)
    assert totals == (12996064, 11881404, 16000158, 29048528, 60571572, 60571572)
    assert 16*mib-q == 777058
    print("10000+2 contractual A F Q OR root G:", *totals, "PASS")
    print("B3/B4 compact independent physical lengths: PASS (synthetic fields, not proof)")

if __name__ == "__main__":
    main()
