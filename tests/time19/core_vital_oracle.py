"""Independent raw TIME19 checks for the native crossing source, closed domain.

Read only the three images produced by core_vital, no engine callbacks or
fixture authority table. The synthetic rule has four members with thresholds
30; subjects 1/2 have rate 3, 4/5 rate 1. No bonds in this saturated case.
"""
import pathlib
import sys

if not __debug__:
    raise RuntimeError("assertions required")
root = pathlib.Path(sys.argv[1])

def u(data, n, k=8):
    return int.from_bytes(data[n:n+k], "little")

def word(n, k=8):
    return n.to_bytes(k, "little")

def crc32c(data):
    crc = 0xffffffff
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0x82f63b78 if crc & 1 else 0)
    return crc ^ 0xffffffff

def envelope(name):
    data = (root / name).read_bytes()
    assert data[:8] == b"CRPGTIME" and u(data, 8, 4) == 19
    assert u(data, len(data) - 4, 4) == crc32c(data[:-4])
    size = u(data, 24)
    save = data[224:224 + size]
    assert save[:8] == b"CRPGSAVE" and u(save, 8, 4) == 12
    assert u(save, len(save) - 4, 4) == crc32c(save[:-4])
    assert u(data, 220, 4) == 4
    return data, save, data[224 + size:-4]

initial, before, anchors = envelope("initial")
crossing, middle, proof = envelope("crossing")
final, after, events = envelope("confirmed")
assert len(anchors) == 4 * 136 and len(proof) == len(anchors) + 2 * 97
assert len(events) == len(proof) + 2 * 108
assert [u(x, 32) for x in (initial, crossing, final)] == [0, 10, 20]
assert [u(x, 56) for x in (initial, crossing, final)] == [0, 2, 4]
assert u(final, 64) == 11 and u(final, 72) == 4 and u(final, 80) == 0
assert all(u(x, 96) == u(initial, 96) for x in (crossing, final))
assert before == middle
rev = u(before, 24)
assert u(after, 24) == rev + 2
typed_delta = bytearray(before[:-4])
typed_delta[24:32] = word(rev + 2)
# Inventory fixture: no graph edges or streams, four resident life rows.
section = 112
assert u(before, 64) == 0 and u(before, 40) == 0
first = section + 8 + 48 + u(before, section + 44, 4)
for person in (1, 2):
    index = first + 11 * (person - 1)
    assert u(typed_delta, index) == person and typed_delta[index+10] == 1
    typed_delta[index+10] = 3
assert after[:-4] == typed_delta
expected_anchors = bytearray(anchors)
for slot, subject in enumerate((1, 2, 4, 5)):
    start = slot * 136
    assert u(anchors, start) == subject and u(anchors, start + 8, 4) == 707
    assert u(anchors, start + 28) == (1 << 63) + (3 if slot < 2 else 1)
    assert anchors[start+52:start+56] == b"\x01\x01\x01\x00"
    if slot < 2:
        expected_anchors[start+55] = 1
assert proof[:544] == expected_anchors and events.startswith(proof)
for slot in range(2):
    person = slot + 1
    row = proof[544+slot*97:544+(slot+1)*97]
    payload = (word(person) + word(10) + word(person) + b"\x03\x05\x00\x00"
               + word(slot, 4) + word(707, 4) + word(1)
               + word((1 << 63) + 30) * 2 + b"\x01")
    assert row == payload + word(1, 4) + word(rev) * 2 + bytes(16)
    fact = events[len(proof)+slot*108:len(proof)+(slot+1)*108]
    header = word(3+slot) + word(11) + word(7) + b"\x00\x0d\x00\x00"
    body = word(40, 4) + b"\x01\x01\x03\x00" + word(1, 4) + word(1) + word(person)*3
    assert fact == header + body + word(1, 4) + word(rev+slot) + word(rev+slot+1) + bytes(16)
# Crossings reserve 106 B (including an optional 9-byte cause).
# Generation-one crossings use 97 B, releasing 9 B apiece. There is
# zero ordinary free space at activation, only 18 B before confirmation.
assert u(initial, 96) == 4*136 + 4*106 + 4*108
assert u(initial, 96) - (len(proof) + 2*106 + 4*108) == 18
assert u(initial, 96) - (len(events) + 2*106 + 2*108) == 18
print("PASS independent raw anchors, 2 crossings, 2 terminal controls (108 B each), exact revision/life diff, 0 B free at activation / 18 B before death")

# V2: the ordinary typed transfer and the control are distinct journal
# records. Parse the wire independently and verify actual property and life
# changes, not just the lifecycle result or a purported evidence serial.
def domain(name):
    data = (root / ("domain_" + name)).read_bytes()
    assert data[:12] == b"CRPGTIME" + word(19, 4)
    assert u(data, len(data) - 4, 4) == crc32c(data[:-4])
    size = u(data, 24)
    save = data[224:224 + size]
    assert save[:12] == b"CRPGSAVE" + word(12, 4)
    assert u(save, len(save) - 4, 4) == crc32c(save[:-4])
    assert u(data, 220, 4) == 0
    return data, save, data[224 + size:-4]

di, bi, ti = domain("initial")
dq, bq, tq = domain("pending")
dp, bp, tp = domain("proof")
da, ba, ta = domain("absent")
dr, br, tr = domain("return")
dx, bx, tx = domain("rejected")
dn, bn, tn = domain("admitted")
df, bf, tf = domain("terminal")
assert [u(x, 32) for x in (di, dq, dp, da, dr, dx, dn, df)] == [0, 0, 2, 3, 5, 7, 7, 9]
assert [len(x) for x in (ti, tq, tp, ta, tr, tx, tn, tf)] == [0, 129, 165, 273, 546, 711, 711, 984]
assert bq == bi and ti == b"" and tn == tx
rev = u(bi, 24)
assert [u(x, 24) for x in (bq, bp, ba, br, bx, bn, bf)] == [rev, rev+1, rev+2, rev+4, rev+4, rev+5, rev+7]

def transfer(id, due, action, source, target, expected=None):
    return (word(id) + word(due) + word(7) + b"\x02\x02\x00\x00" +
            b"\x01" + bytes(15) +
            b"".join(word(n) for n in (12, 7, 97, action, expected or 0, source, target, 0, 1)) +
            bytes((expected is not None, 5, 5)) + b"stockstock")

def receipt(before, after, status=1, typed_status=0):
    return bytes((status, 0, typed_status, 0)) + word(before) + word(after) + bytes(16)

def fact(id, due, cause, rule, origin, subject, revision):
    return (word(id) + word(due) + word(7) + b"\x00\x0d\x00\x00" +
            word(40, 4) + bytes((1, cause, (3, 2, 1)[cause-1], 0)) + word(1, 4) +
            word(rule) + word(origin)*2 + word(subject) + receipt(revision, revision+1))

assert tq == transfer(1, 2, 701, 1, 7)
assert tp == tq + receipt(rev, rev+1)
assert ta == tp + fact(2, 3, 2, 2, 1, 1, rev+1)
assert tr == ta + transfer(3, 4, 702, 7, 1) + receipt(rev+2, rev+3) + fact(4, 5, 3, 3, 3, 1, rev+3)
assert tx == tr + transfer(5, 6, 701, 1, 7, 0) + receipt(rev+4, rev+4, 3, 18)
assert tf == tn + transfer(6, 8, 703, 24, 7) + receipt(rev+5, rev+6) + fact(7, 9, 1, 4, 6, 24, rev+6)
# Fixture schema: required unsigned stock values. The physical SAVE byte
# offsets below come from the resident table and its sorted property rows.
# No runtime object, callbacks or engine-generated oracle is used.
person_first = 112 + 8 + 48 + u(bi, 112 + 44, 4)
assert u(bi, person_first) == 1
assert u(bi, 1067) == 1000 and u(bi, 1181) == 1000
expected = bytearray(bi[:-4])
expected[24:32] = word(rev+1)
expected[1067:1075] = word(999)
expected[1181:1189] = word(1001)
assert bp[:-4] == expected
expected[24:32] = word(rev+2)
expected[person_first+10] = 2
assert ba[:-4] == expected
expected = bytearray(bi[:-4])
expected[24:32] = word(rev+4)
assert br[:-4] == expected and bx == br
assert u(bn, person_first+23*11) == 24 and bn[person_first+23*11+10] == 1
assert bf[person_first+23*11+10] == 3
# The new resident extends the entity table by eleven bytes; the service's
# existing stock is still in the same sorted slot within the property table.
assert u(bn, 1192) == 1000 and u(bf, 1192) == 1001
print("PASS independent V2 raw source receipts, 3 matching controls, rejected stale source, identity and typed state effects")
