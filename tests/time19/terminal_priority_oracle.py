"""REV-04 raw wire oracle, independent of engine and custodian callbacks."""
import hashlib
import pathlib
import sys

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

def origin_chain(*transactions):
    result = bytes(32)
    for tx in transactions:
        result = hashlib.sha256(b"VIT-ORIGIN-2" + result + tx).digest()
    return result

def check_all(root):
    assert __debug__, "assertions required"
    for carrier, wire in (("domain", 19), ("standalone", 20)):
        for inactive in (False, True):
            name = carrier + "_terminal_" + ("inactive" if inactive else "active")
            tick, origin = (3, 4) if inactive else (0, 2)
            def read(stage, ids, transactions):
                path = root / (name + stage)
                data = path.read_bytes()
                assert data[:12] == b"CRPGTIME" + word(wire, 4)
                assert u(data, len(data)-4, 4) == crc32c(data[:-4])
                end = 224 + u(data, 24)
                core = data[224:end]
                assert core[:12] == b"CRPGSAVE" + word(12, 4)
                assert u(core, len(core)-4, 4) == crc32c(core[:-4])
                assert u(data, 112) == 1
                fields = [int(x) for x in pathlib.Path(str(path)+".custody").read_text().split()]
                assert bytes(fields[:32]) == hashlib.sha256(data).digest()
                assert bytes(fields[32:64]) == origin_chain(*transactions)
                assert fields[64:66] == [0, len(ids)] and fields[66:] == ids
                return data, core, data[end:-4]
            # This fixed fixture is the two-record absence prefix, if present.
            q = (root / (name+"_queued")).read_bytes()
            rev = u(q, 224+24)
            r1 = transfer(1,2,701,1,7) + receipt(rev-2,rev-1) if inactive else b""
            prior = r1 + fact(2,3,2,2,1,1,rev-1) if inactive else b""
            chain = [r1] if inactive else []
            future = transfer(origin-1,tick+2,703,1,7)
            loss = transfer(origin,tick,703,1,7) + receipt(rev,rev+1)
            q, pre, tail = read("_queued", [], chain)
            assert tail == future+prior and u(q,32)==tick
            d, mid, tail = read("_direct", [origin], chain+[loss])
            assert tail == future+prior+loss and u(d,32)==tick
            f, post, tail = read("_final", [origin], chain+[loss])
            assert tail == prior+future+receipt(rev+2,rev+2,3,20)+loss+fact(origin+1,tick+1,1,4,origin,1,rev+1)
            assert u(f,32)==tick+3
            assert u(q,96)==u(d,96)==u(f,96)
            person_first=112+8+48+u(pre,112+44,4)
            assert u(pre,person_first)==1
            assert pre[person_first+10]==(2 if inactive else 1)
            expected=bytearray(pre[:-4])
            expected[24:32]=word(rev+1)
            expected[1067:1075]=word(u(pre,1067)-1)
            expected[1181:1189]=word(u(pre,1181)+1)
            assert mid[:-4]==expected
            expected[24:32]=word(rev+2)
            expected[person_first+10]=3
            assert post[:-4]==expected
            ordinary = future+receipt(rev,rev+1)
            n, nc, tail = read("_ordinary", [], chain+[ordinary])
            assert tail==prior+ordinary and u(n,32)==tick+2 and nc==mid
            after, ac, tail2 = read("_ordinary_after", [], chain+[ordinary])
            assert after==n and ac==nc and tail2==tail
            print("PASS independent raw REV-04", name, "exact request/receipt order, typed delta, custody and confirmed negative")

if __name__ == "__main__":
    check_all(pathlib.Path(sys.argv[1]))
