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

# TIME20: standalone carrier. The reader-independent contract fixes TIME/SAVE
# version bytes, requires the same typed payload as TIME12 and checks the
# causal journal independently of the C++ seal and custodian.
def independent(name, source=False):
    data = (root / ("standalone_" + name)).read_bytes()
    assert data[:12] == b"CRPGTIME" + word(12 if source else 20, 4)
    assert u(data, 12, 4) in (1, 3)
    assert u(data, len(data) - 4, 4) == crc32c(data[:-4])
    size = u(data, 24)
    save = data[224:224 + size]
    assert save[:12] == b"CRPGSAVE" + word(10 if source else 12, 4)
    assert u(save, len(save) - 4, 4) == crc32c(save[:-4])
    return data, save, data[224 + size:-4]

ds, bs, ts = independent("source", True)
si, bi, ti = independent("initial")
sq, bq, tq = independent("pending")
sp, bp, tp = independent("proof")
sa, ba, ta = independent("absent")
sr, br, tr = independent("return")
sf, bf, tf = independent("terminal")
sc, bc, tc = independent("clock")
assert ts == ti == b""
assert [u(x, 32) for x in (si, sq, sp, sa, sr, sf, sc)] == [0, 0, 2, 3, 5, 7, 11]
assert [u(x, 220, 4) for x in (si, sq, sp, sa, sr, sf, sc)] == [0]*6 + [4]
assert bq == bi
rev = u(bi, 24)
assert u(bs, 24) == rev
assert [u(x, 24) for x in (bp, ba, br, bf)] == [rev+1, rev+2, rev+4, rev+7]

# Same underlying typed section, not just matching entity counts.
def payload(save):
    size = u(save, 96)
    origins = u(save, 104)
    start = len(save) - 4 - origins - size
    core_size = u(save, start)
    assert 8 + core_size <= size
    return save[start+8:start+8+core_size], save[start+8+core_size:start+size]

typed_source, personal_source = payload(bs)
typed_initial, personal_initial = payload(bi)
assert typed_source == typed_initial
assert u(personal_source, 0, 4) == u(personal_initial, 0, 4) == 5
descriptor = personal_initial[40:40+u(personal_initial, 4, 4)]
old_descriptor = personal_source[40:40+u(personal_source, 4, 4)]
assert descriptor.startswith(old_descriptor)
assert descriptor.count(b"CRPGVIT") == 1
at = descriptor.index(b"CRPGVIT")
assert descriptor[at:at+8] == b"CRPGVIT\x02"
assert u(descriptor, at+8) == 7 and u(descriptor, at+16, 4) == 0
assert u(descriptor, at+28, 4) == 3
assert tq == transfer(1, 2, 701, 1, 7)
assert tp == tq + receipt(rev, rev+1)
assert ta == tp + fact(2, 3, 2, 2, 1, 1, rev+1)
assert tr == ta + transfer(3, 4, 702, 7, 1) + receipt(rev+2, rev+3) + fact(4, 5, 3, 3, 3, 1, rev+3)
assert tf == tr + transfer(5, 6, 703, 24, 7) + receipt(rev+5, rev+6) + fact(6, 7, 1, 4, 5, 24, rev+6)
person_first = 112 + 8 + 48 + u(bi, 112 + 44, 4)
assert bi[person_first+10] == 1 and ba[person_first+10] == 2 and br[person_first+10] == 1
assert u(bf, person_first+23*11) == 24 and bf[person_first+23*11+10] == 3
assert len(tc) == 4*136 + 2*97 + 2*108
assert bc[person_first+10] == 3 and bc[person_first+21] == 3
print("PASS TIME20/SAVE12 raw standalone carrier, unchanged typed source, single manifest binding, independent domain and temporal journal, lifecycle and revision")

# REV-02: custody, unlike the untrusted SAVE digest/CRC, is emitted by the
# live Core on a separate trust channel. Independently compute the exact
# transaction stream and compare the retained attestation and admission cut.
import hashlib

def custody_file(name):
    fields = [int(x) for x in (root / ("standalone_" + name + ".custody")).read_text().split()]
    assert len(fields) >= 66
    digest, chain = bytes(fields[:32]), bytes(fields[32:64])
    n, d = fields[64:66]
    cuts = [fields[66+i*21:66+(i+1)*21] for i in range(n)]
    direct = fields[66+n*21:]
    assert len(direct) == d
    return digest, chain, cuts, direct

def origin_chain(*transactions):
    result = bytes(32)
    for tx in transactions:
        result = hashlib.sha256(b"VIT-ORIGIN-2" + result + tx).digest()
    return result

r1 = transfer(1, 2, 701, 1, 7) + receipt(rev, rev+1)
r2 = transfer(3, 4, 702, 7, 1) + receipt(rev+2, rev+3)
r3 = transfer(5, 6, 703, 24, 7) + receipt(rev+5, rev+6)
for name, raw, expected_chain in (
    ("pending", sq, origin_chain()), ("proof", sp, origin_chain(r1)),
    ("terminal", sf, origin_chain(r1, r2, r3))):
    digest, chain, cuts, direct = custody_file(name)
    assert digest == hashlib.sha256(raw).digest() and chain == expected_chain and not direct
    if name != "terminal":
        assert not cuts
    else:
        assert cuts == [[24, 5, 4, 4, rev+4, rev+5, 1, 103, 12, 7, 15, 8,
                         len(tr), 5*(108+165), 10, 10, len(tr), 0, 0, 0, 1]]
dq, _, tq = independent("saturated_queue")
digest, chain, cuts, direct = custody_file("saturated_queue")
assert u(dq, 112) == 1 and u(dq, 40) == 1 and u(dq, 48) == 1
assert dq[32:40] == word(0)
assert u(dq, 96) == 4*(108+165) + 165 + 108
assert tq == transfer(1, 2, 701, 1, 7) + transfer(2, 0, 703, 2, 7) + receipt(rev, rev+1)
assert digest == hashlib.sha256(dq).digest() and chain == origin_chain(tq[129:])
assert not cuts and direct == [2]
dl, bl, tl = independent("last_tick")
digest, chain, cuts, direct = custody_file("last_tick")
last = (1 << 64)-1
sources = [transfer(i, last-1, 703, subject, 7) + receipt(rev+i-1, rev+i)
           for i, subject in enumerate((1,2,4,5), 1)]
facts = [fact(i+4, last, 1, 4, i, subject, rev+i+3)
         for i, subject in enumerate((1,2,4,5), 1)]
assert u(dl, 32) == last and u(dl, 96) == 4*(108+165)
assert tl == b"".join(sources + facts)
assert digest == hashlib.sha256(dl).digest() and chain == origin_chain(*sources)
assert not cuts and direct == [1,2,3,4]
assert u(bl, 24) == rev+8
print("PASS REV-02 independent custody chain, exact admission cut, simultaneous full queue/bytes and four terminal origins at maximum time")

# REV-03: same-subject queue entries remain present, but may not overwrite death.
for name, before_events, future, loss, origin_id, due, final_rev in (
    ("same_active", b"", transfer(1,2,701,1,7), transfer(2,0,703,1,7), 2, 1, rev+2),
    ("same_inactive", ta, transfer(3,5,702,7,1), transfer(4,3,703,1,7), 4, 4, rev+4),
):
    for carrier in ("standalone", "domain"):
        if carrier == "standalone":
            data, core, tail = independent(name)
            digest, chain, cuts, direct = custody_file(name)
        else:
            data, core, tail = domain(name)
            fields = [int(x) for x in (root / ("domain_" + name + ".custody")).read_text().split()]
            digest, chain = bytes(fields[:32]), bytes(fields[32:64])
            assert fields[64:66] == [0,1]
            cuts, direct = [], fields[66:]
        assert digest == hashlib.sha256(data).digest() and not cuts and direct == [origin_id]
        assert u(data, 112) == 1 and u(data, 40) == 0
        assert u(core, 24) == final_rev and core[person_first+10] == 3
        assert tail.startswith(before_events + future)
        rejected = tail[len(before_events)+len(future):len(before_events)+165]
        assert rejected == receipt(final_rev,final_rev,3,20)
        assert tail == before_events + future + rejected + loss + receipt(final_rev-2, final_rev-1) + fact(origin_id+1, due, 1, 4, origin_id, 1, final_rev-1)
        assert chain == origin_chain(*(([r1] if before_events else []) + [loss + receipt(final_rev-2, final_rev-1)]))

for name, groups, used, ordinary, anchors, crossings, reserve_extra in (
    ("multi", [(rev,rev+2,103,0,2),(rev,rev+2,103,1,2)], 0,0,0,0,0),
    ("two_commits", [(rev,rev+1,103,0,1),(rev+1,rev+2,104,0,1)], 0,0,0,0,0),
    ("mixed_multi", [(rev,rev+2,103,0,2),(rev,rev+2,103,1,2)], 407,165,1,106,108),
):
    data, core, tail = independent(name)
    digest, chain, cuts, direct = custody_file(name)
    assert digest == hashlib.sha256(data).digest() and chain == bytes(32) and not direct
    assert u(core,24) == rev+2 and len(cuts) == 2 and u(data,220,4) == anchors
    assert used == ordinary + 136*anchors + crossings
    assert len(tail) == ordinary - (36 if ordinary else 0) + 136*anchors
    for i, (pre, post, request, index, count) in enumerate(groups):
        num = 5+i
        assert cuts[i] == [24+i,0,int(bool(ordinary)),0,pre,post,1,request,12,7,15,8,
                           used,num*273+reserve_extra,num*2+int(bool(ordinary)),num*2+int(bool(ordinary)),
                           ordinary,anchors,crossings,index,count]
    if name != "two_commits":
        assert u(data,96) == used+cuts[-1][13]
data, core, tail = independent("revision_multi")
digest, chain, cuts, direct = custody_file("revision_multi")
assert digest == hashlib.sha256(data).digest() and chain == bytes(32) and not direct
assert u(core,24) == last-12 and [x[4:6] for x in cuts] == [[last-14,last-12]]*2
assert cuts[-1][15] == 12
data, core, tail = independent("last_crossing")
digest, chain, cuts, direct = custody_file("last_crossing")
assert digest == hashlib.sha256(data).digest() and direct == [1,2,3,4] and not cuts
assert u(data,32) == last and u(data,56) == 9 and u(data,220,4) == 1
assert tail[136:136+4*165] == b"".join(sources)
assert chain == origin_chain(*sources)
assert tail[136+4*165+97:] == b"".join(fact(i+5,last,1,4,i,subject,rev+i+3) for i,subject in enumerate((1,2,4,5),1))
assert u(core,24) == rev+8
print("PASS REV-03 TIME19/TIME20 same-subject priority, admission groups, quota/revision and maximum-time later-priority crossing")

from terminal_priority_oracle import check_all
check_all(root)

from p01_5_oracle import check_all as check_p01_5
check_p01_5(root)
