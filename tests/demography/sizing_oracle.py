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
            + p("BQBQ4Q", 2, 2, 2, 1, 1, 0, 1, 0))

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
    # Ratified conditional arithmetic: not claiming this S/DEV/OR shot exists.
    k = 10002
    d = 662 + 1024 * 1024 + k * (116 + 390 + 242 + 242)
    q = 1024 * 1024 + k * (269 + 261 + 261)
    # This Q subtotal omits the prior fixed/provider terms; no certification.
    assert d < 16 * 1024 * 1024 and q < 32 * 1024 * 1024
    print("B3/B4 compact independent physical lengths: PASS (synthetic fields, not proof)")

if __name__ == "__main__":
    main()
