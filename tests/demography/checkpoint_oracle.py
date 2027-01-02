"""Private DMP2 seal. The writer exits before the reader opens the files."""
import base64
import csv
import hmac
from pathlib import Path
import subprocess
import sys
import tempfile
import zlib

import dmp_seed_oracle as ref


def fail_unless(ok, detail):
    if not ok:
        raise RuntimeError(detail)


def flip(body, pos):
    data = bytearray(body)
    data[pos] ^= 1
    return bytes(data)


def replace(data, pos, value):
    return data[:pos] + value + data[pos+len(value):]


def variants(saved):
    image, custody, cat = saved
    header, policy, desc, photo, bundle, direct, signed, pointer = ref.records(custody, 8)
    yield "truncated", (image[:-1], custody, cat)
    yield "extra", (image+b"0", custody, cat)
    yield "CRC", (flip(image, -1), custody, cat)
    yield "catalog", (image, custody, flip(cat, -1))
    yield "detached", (image, flip(custody, 36), cat)
    yield "tail", (image, custody+b"x", cat)
    yield "pointer", (image, flip(custody, -1), cat)
    broken = flip(signed, -1)
    yield "MAC", (image, ref.vec([header, policy, desc, photo, bundle, direct, broken,
                                  ref.p("Q", 1)+ref.h(broken)]), cat)
    # A valid signature alone cannot establish semantic validity. Simulate
    # a provider committing to bad input, including a fresh current pointer.
    def altered(data):
        hdr = replace(header, 196, ref.h(data))
        return data, ref.seal(hdr, policy, desc, photo, bundle, cat, direct), cat
    for pos in (7, 8, 12, 16, 24, 56, 60, 64, 66, 68, 72, 80, 84+16):
        yield "DMP@%d" % pos, altered(ref.framed(flip(image[:-4], pos)))
    pos = 64
    starts = {}
    for tag in range(1, 10):
        starts[tag] = pos+16
        pos += 16+ref.u(image, pos+8, 8)
    for tag in range(1, 10):
        yield "schema%d" % tag, altered(ref.framed(flip(image[:-4], starts[tag]-14)))
    # Same shape and recomputed trust, including a reordered or duplicated
    # pair of real members in both representations.
    at = starts[2]
    first, second = image[at:at+116], image[at+116:at+232]
    for name,pair in (("order",second+first),("duplicate",first+first)):
        yield name, altered(ref.framed(replace(image[:-4],at,pair)))
    rows = ref.records(photo[4:],ref.u(photo,4))
    for name,pair in (("photo-order",[rows[3],rows[2]]),("photo-duplicate",[rows[2],rows[2]])):
        change = ref.paged(rows[:2]+pair+rows[4:])
        hdr = replace(header,100,ref.h(change))
        yield name,(image,ref.seal(hdr,policy,desc,change,bundle,cat,direct),cat)
    for offset in (starts[2]+4+24, starts[2]+4+80, starts[9]+4+185, pos-1):
        yield "row%d" % offset, altered(ref.framed(flip(image[:-4], offset)))
    if starts[3] < starts[4]-16:
        yield "segment", altered(ref.framed(flip(image[:-4], starts[3]+4+34)))
    if starts[7] < starts[8]-16:
        yield "DEV", altered(ref.framed(flip(image[:-4], starts[7]+4+17)))
    for at in (8, 220, 232, 224+40):
        inside = flip(image[pos:-8], at)
        if at >= 224:
            end = 224+ref.u(inside, 24, 8)
            inside = replace(inside, end-4, ref.crc(inside[224:end-4]))
        inner = ref.framed(inside)
        changed = ref.framed(image[:pos]+inner)
        hdr = replace(replace(header, 164, ref.h(inner)), 196, ref.h(changed))
        yield "inner%d" % at, (changed, ref.seal(hdr, policy, desc, photo, bundle, cat, direct), cat)
    for pos in (8, 12, 20, 28, 36, 68, 132, 228, 260, 292, 300, 308, 316, 324, 340):
        yield "DCT%d" % pos, (image, ref.seal(flip(header,pos),policy,desc,photo,bundle,cat,direct),cat)
    for body in (flip(photo,4),flip(photo,-1)):
        hdr = replace(header,100,ref.h(body))
        yield "photo", (image, ref.seal(hdr,policy,desc,body,bundle,cat,direct),cat)
    yield "policy", (image, ref.seal(header,flip(policy,-1),desc,photo,bundle,cat,direct),cat)
    yield "bundle", (image, ref.seal(header,policy,desc,photo,flip(bundle,8),cat,direct),cat)
    yield "direct", (image, ref.seal(header,policy,desc,photo,bundle,cat,ref.direct_wire([1])),cat)


def check_fence(results, label, parent):
    groups = ["".join(results[i:i+4]) for i in range(0,len(results),4)]
    expected = ["1111"] + (["0000"]+["1110"]*7+["0000"] if parent else ["0000"]*9)
    fail_unless(groups==expected, ("physical", label, groups, expected))
    print(label, "physical", *groups, file=sys.stderr)


def page_bounds(image, trust, cat):
    # Independent byte counts from the authenticated objects and this closed
    # fixture: 160 living subjects, 480 anchors, no legacy origins/streams,
    # 262144 entry bytes, 4096 reserved streams, literal H1 rights.
    n, anchors = 160, 480
    size = ref.u(image,16,8)
    inner = image[-4-size:-4]
    save = ref.u(inner,24,8)
    f7 = 93*n
    d = len(image)-size-f7+638*n
    q = len(trust)+len(cat)+530*n
    agenda = 136*anchors+f7+273*n
    root = save+228+262144+16*4096
    archive = len(image)+len(trust)+len(cat)+(638+530+273)*n
    largest = max(map(len,ref.records(trust,8)+[cat]))
    return save,agenda,d,d+f7,q,d+q,root+d+q,archive,largest


def run(exe, folder, writing, golden, pages=False, parent=False):
    mode = "checkpoint-write" if writing else "checkpoint-read"
    if pages:
        mode = "checkpoint-pages"
    with subprocess.Popen([exe, mode], text=True, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
        def reply(*args):
            print(*(v.hex() if isinstance(v, bytes) else v for v in args), file=proc.stdin, flush=True)

        def receive(want):
            while True:
                fields = proc.stdout.readline().split()
                fail_unless(fields, (mode, flags, case, want))
                op, *rest = fields
                if op == "SIGN":
                    reply(ref.sign(2, bytes.fromhex(rest[0]), ref.descriptor()))
                elif op == "VERIFY":
                    data, signature = map(bytes.fromhex, rest)
                    valid = hmac.compare_digest(ref.sign(2, data, ref.descriptor()), signature)
                    reply(bytes([valid]))
                elif op == "CURRENT":
                    reply(bytes([hmac.compare_digest(bytes.fromhex(rest[0]), current)]))
                else:
                    fail_unless(op == want, (mode, flags, case, fields[:2]))
                    return rest

        if pages:
            case, flags = "pages", 26
            reply(ref.descriptor())
            image, trust, cat = map(bytes.fromhex,receive("WRITE"))
            header, policy, desc, photo, bundle, direct, signed, original = ref.records(trust,8)
            fail_unless(ref.u(photo,0)==2 and ref.u(photo,4)==4096, "page count")
            pos = 8
            for _ in range(4096):
                pos += 4+ref.u(photo,pos)
            one = ref.records(photo[4:pos],4096)
            two = ref.records(photo[pos:],69)
            rows = one+two
            ref.trusted_digest(trust,cat,original,rows)
            for case, changed in (
                ("cross",ref.paged(one[:-1]+[two[0],one[-1]]+two[1:])),
                ("duplicate",ref.paged(one+[one[-1]]+two[1:])),
                ("short",ref.p("I",2)+ref.vec(one[:-1])+ref.vec([one[-1]]+two)),
                ("count",replace(photo,4,ref.p("I",0xffffffff)))):
                hdr = replace(header,100,ref.h(changed))
                corrupted = ref.seal(hdr,policy,desc,changed,bundle,cat,direct)
                current = ref.records(corrupted,8)[-1]
                reply(corrupted)
                receive("REJECT")
            current = original
            reply(*page_bounds(image,trust,cat))
            check_fence(receive("FENCE"),"PAGES",parent)
            receive("PAGES")
            print("160 living / 480 anchors / 4096+69 rows / four authenticated rejections / C1 rotation PASS")
            print("DMP",len(image),"Q",len(trust)+len(cat),"SHA256",ref.h(image).hex())
        else:
            for i, flags in enumerate(ref.FLAGS):
                case = "profile"
                fail_unless(receive("PROFILE") == [str(flags)], "profile order")
                row = costs[i]
                vector = ref.records(golden[i],3)
                largest = max(map(len, ref.records(vector[1],8)+[vector[2]]))
                fail_unless(int(row["flags"]) == flags and row["sha256"] == ref.h(vector[0]).hex(), "frozen costs")
                reply(ref.descriptor(), *(int(row[k]) for k in
                    ("T","A_R","D_star","F_star","Q_star","OR_star","G","archive_star")), largest)
                files = [folder / ("%02d.%s" % (i+1, ext)) for ext in ("dmp","dct","cat","pointer")]
                trace_file = folder / ("%02d.trace" % (i+1))
                label = "DMP%02d" % (i+1)
                if writing:
                    if flags&4:
                        results=receive("WRITER")
                        fail_unless(results==(["1","1"] if parent else ["0","0"]), ("writer",label,results))
                        print(label,"writer",*results,file=sys.stderr)
                    trace_file.write_bytes(bytes.fromhex(receive("TRACE")[0]))
                    saved = tuple(map(bytes.fromhex, receive("WRITE")))
                    fail_unless(ref.vec(saved) == golden[i], ("golden mismatch", flags))
                    for path, data in zip(files, (*saved, ref.records(saved[1],8)[-1])):
                        path.write_bytes(data)
                    continue
                image, trust, cat, current = [path.read_bytes() for path in files]
                saved = image, trust, cat
                original = current
                bad = list(variants(saved))
                bad.append(("rollback", saved))
                for j, other in enumerate(golden):
                    if i != j:
                        bad.append(("profile%d" % j, tuple(ref.records(other,3))))
                for case, sample in bad:
                    current = original if case in ("pointer","detached","tail") else ref.records(sample[1],8)[-1]
                    if case == "rollback":
                        current = flip(original,0)
                    reply("BAD", *sample)
                    receive("REJECT")
                case, current = "valid", original
                reply("GOOD", *saved)
                check_fence(receive("FENCE"),label,parent)
                if flags&4:
                    results=receive("LOGICAL")
                    fail_unless(results==(["1","1","1","1"]*2 if parent else ["0"]*8), ("logical",label,results))
                    print(label,"logical", "".join(results[:4]),"".join(results[4:]),file=sys.stderr)
                trace = bytes.fromhex(receive("TRACE")[0])
                fail_unless(trace and trace == trace_file.read_bytes(), ("cross-process replay", flags))
                actual = receive("PASS")
                fail_unless(actual == [str(flags), str(len(bad)+23)], actual)
                print("DMP%02d,%d,%d,%d,%d,%s,%s,PASS" %
                      (i+1,flags,len(image),len(trust)+len(cat),len(bad)+23,ref.h(image).hex(),ref.h(trace).hex()), flush=True)
        proc.stdin.close()
        fail_unless(proc.stdout.read() == "" and proc.wait() == 0, mode)


if __name__ == "__main__":
    options=set(sys.argv[2:])
    fail_unless(options <= {"--pages","--parent"}, "unknown options")
    parent="--parent" in options
    if "--pages" in options:
        run(sys.argv[1],None,False,None,True,parent)
        sys.exit(0)
    frozen = (Path(__file__).parent / "dmp_seed_golden.txt").read_text("ascii").splitlines()
    fail_unless(len(frozen)==16, "golden count")
    matrix = Path(__file__).resolve().parents[2] / "docs/evidence/ud-03-07-i1/p03-6-rev06/matrix.csv"
    with matrix.open("r", encoding="ascii", newline="") as stream:
        costs = list(csv.DictReader(stream))
    fail_unless(len(costs)==16, "cost rows")
    vectors = [zlib.decompress(base64.b64decode(line, validate=True)) for line in frozen]
    print("case,flags,DMP_bytes,Q_bytes,rejected,sha256,trace_sha256,seal_restore_resave_continuation")
    with tempfile.TemporaryDirectory() as temp:
        run(sys.argv[1], Path(temp), True, vectors, parent=parent)
        run(sys.argv[1], Path(temp), False, vectors, parent=parent)
