"""Independent pre-codec B1/B3 candidate vectors for the 16 initial cuts.

The legacy TIME/SAVE bytes come from the C++ fixture. Only the test process
knows this public deterministic test key. Nothing here activates a Core reader.
"""
import base64
import hashlib
import hmac
from pathlib import Path
import struct
import subprocess
import sys
import zlib

HERE = Path(__file__).resolve().parent
FLAGS = [f + port for f in (1, 5, 9, 13, 10, 14, 11, 15) for port in (0, 16)]
GRAMMAR = "9474eadedc2e327c62440616b6da2a26f309266f250703ad5bcb443ed9d25914"
TEST_KEY = b"DEMO-REV04-PUBLIC-TEST-ONLY"
MI = 1 << 20


def require(cond, msg):
    if not cond:
        raise ValueError(msg)


def p(fmt, *fields):
    return struct.pack("<" + fmt, *fields)


def u(data, off, width=4):
    require(0 <= off <= len(data) - width, "truncated")
    return int.from_bytes(data[off:off+width], "little")


def h(data):
    return hashlib.sha256(data).digest()


def rec(data):
    return p("I", len(data)) + data


def vec(rows):
    return p("I", len(rows)) + b"".join(rec(row) for row in rows)


def crc_table():
    for x in range(256):
        for _ in range(8):
            x = (x >> 1) ^ (0x82F63B78 if x & 1 else 0)
        yield x


TABLE = tuple(crc_table())


def crc(data):
    x = 0xFFFFFFFF
    for b in data:
        x = TABLE[(x ^ b) & 255] ^ (x >> 8)
    return p("I", x ^ 0xFFFFFFFF)


def framed(data):
    return data + crc(data)


def checked(data):
    require(len(data) >= 4 and crc(data[:-4]) == data[-4:], "CRC32C")


def node(left, right):
    return h(b"CRPG-P03-NODE-v1" + left + right)


def trie(rows):
    # Rebuild bottom up. Keys use the logical subtype, not the physical selector.
    empty = h(b"CRPG-P03-EMPTY-v1")
    level = {}
    for tag, key, payload in rows:
        digest = h(b"CRPG-P03-KEY-v1" + p("H", tag) + key)
        index = int.from_bytes(digest, "big")
        require(index not in level, "duplicate projection key")
        level[index] = h(b"CRPG-P03-LEAF-v1" + digest + h(payload))
    for _ in range(256):
        level = {i: node(level.get(2*i, empty), level.get(2*i+1, empty))
                 for i in {k >> 1 for k in level}}
        empty = node(empty, empty)
    return level.get(0, empty)


def descriptor(widths=(32, 48, 64), variable=False):
    return b"FIXTURE-HMAC-v1" + p("B3I", variable, *widths)


def validate_provider(desc):
    require(desc == descriptor(), "unapproved descriptor or value-dependent cost")
    return struct.unpack("<3I", desc[-12:])


def sign(role, data, desc):
    width = validate_provider(desc)[role]
    return hmac.digest(TEST_KEY, p("B", role) + data, ("sha256", "sha384", "sha512")[role])[:width]


PAGE = 4096


def paged(rows):
    return p("I", (len(rows)+PAGE-1)//PAGE) + b"".join(
        vec(rows[i:i+PAGE]) for i in range(0, len(rows), PAGE))


def logical_key(tag, body):
    # B3 keys: extract the canonical key bytes and its typed ordering tuple
    # from the payload itself. Only shapes present in these fixtures are
    # admitted; other product selectors remain outside this reference.
    if tag == 1:
        require(len(body) == 72, "balance shape")
        key, fmt = body[8:16], "Q"
    elif tag == 2:
        require(len(body) == 112, "member shape")
        key, fmt = body[:8], "Q"
    elif tag == 3:
        subtype = u(body, 0, 1)
        require((subtype, len(body)) in ((1,42),(2,73)), "segment shape")
        key, fmt = (body[:34],"BQQIBQI") if subtype == 1 else (body[:9],"BQ")
    elif tag == 7:
        require(len(body) == 89 and body[0] == 1, "DEV shape")
        key, fmt = body[:9], "BQ"
    elif tag == 9:
        require(len(body) == 29 and body[0] == 4, "counter shape")
        key, fmt = body[:21], "BIQQ"
    elif tag == 10:
        owner, n = u(body, 0, 8), u(body, 8)
        require(0 < n <= 128 and 12+n < len(body), "property length")
        name = body[12:12+n]
        require(all(c in b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.:-" for c in name),
                "property key")
        return body[:12+n], (tag,owner,name)
    elif tag == 11:
        require(len(body) == 136, "anchor shape")
        key, fmt = body[:12], "QI"
    else:
        raise ValueError("unapproved photo selector")
    return key, (tag,*struct.unpack("<"+fmt,key))


def ordered_photo(photo):
    def order(row):
        tag,key,body = row
        actual, typed = logical_key(tag,body)
        require(actual == key, "projection key mismatch")
        return typed
    sorted_rows = sorted(photo,key=order)
    require(all(order(a)<order(b) for a,b in zip(sorted_rows,sorted_rows[1:])), "duplicate photo key")
    return [p("H",tag)+body for tag,_,body in sorted_rows]


def read_initial(data, expected):
    # Bounded by independently regenerated cardinality, but canonicality
    # is also checked from received wire bytes, across page boundaries.
    pages = u(data, 0)
    require(pages == (len(expected)+PAGE-1)//PAGE, "page count")
    pos, previous = 4, None
    for start in range(0, len(expected), PAGE):
        n = u(data, pos)
        pos += 4
        require(0 < n == min(PAGE, len(expected)-start), "page size")
        for idx in range(start, start+n):
            width = u(data, pos)
            pos += 4
            require(2 < width == len(expected[idx]) <= len(data)-pos, "row length")
            raw = data[pos:pos+width]
            _, key = logical_key(u(raw,0,2),raw[2:])
            require(previous is None or previous < key, "noncanonical photo key")
            previous = key
            require(raw == expected[idx], "row content")
            pos += width
    require(pos == len(data), "page tail")


def page_tests():
    rows = [p("H9Q", 1, 77, i, 0, 0, 0, 0, 0, 0, 0) for i in range(PAGE+1)]
    for n in (0, 1, PAGE, PAGE+1):
        wire = paged(rows[:n])
        read_initial(wire, rows[:n])
        require(len(wire) == 4 + 4*((n+4095)//4096) + n*78, "page overhead")
    for left, right in ((4095, 2), (4097, 0), (4096, 0)):
        must_fail(read_initial, p("I", 2)+vec(rows[:left])+vec(rows[left:left+right]), rows)
    must_fail(read_initial, paged(rows[:-2]+rows[-2:][::-1]), rows)
    must_fail(read_initial, paged(rows)+p("I", 0), rows)


def boundary_tests(trust,cat,expected):
    # Derive correctly shaped fixtures from real seed rows. The expected
    # sequence is constructed numerically, not with the comparator under test.
    templates = {}
    for raw in expected:
        tag,body = u(raw,0,2),raw[2:]
        selector = (tag,body[0] if tag in (3,7,9) else 0)
        templates[selector] = body
    # Exercise every numeric key component, including secondary components
    # with all preceding components held constant.
    specs = [((1,0),8,8),((2,0),0,8),
             ((3,1),1,8),((3,1),9,8),((3,1),17,4),
             ((3,1),22,8),((3,1),30,4),((3,2),1,8),
             ((7,1),1,8),((9,4),1,4),((9,4),5,8),((9,4),13,8),
             ((10,0),0,8),((11,0),0,8),((11,0),8,4)]
    header,policy,desc,_,bundle,direct,*_ = records(trust,8)
    for selector,off,width in specs:
        tag,template = selector[0],templates[selector]
        source, numeric = [], []
        for i in range(1,PAGE+2):
            body = template[:off]+i.to_bytes(width,"little")+template[off+width:]
            key,_ = logical_key(tag,body)
            source.append((tag,key,body))
            numeric.append(p("H",tag)+body)
        # Reversed input forces the real sorting path. 255/256 and
        # 4095/4096/4097 are included, with the last crossing a page.
        require(ordered_photo(source[::-1]) == numeric, "numeric key order")
        for n in (PAGE,PAGE+1):
            read_initial(paged(numeric[:n]),numeric[:n])
        must_fail(ordered_photo,source+[source[-1]])
        # Keep the logical commitment of the unique underlying rows. The
        # authenticated positive exposes the same projection in canonical order.
        rooted = header[:132]+trie(source)+header[164:]
        photo = paged(numeric)
        good = seal(rooted[:100]+h(photo)+rooted[132:],policy,desc,photo,bundle,cat,direct)
        trusted_digest(good,cat,records(good,8)[-1],numeric)
        # A fresh signed checkpoint must still reject noncanonical pages,
        # even if supplied the *same* incorrect expected ordering.
        for malformed,reason in (
            (numeric[:254]+numeric[254:256][::-1]+numeric[256:],"noncanonical photo key"),
            (numeric[:-2]+numeric[-2:][::-1],"noncanonical photo key"),
            (numeric[:-1]+numeric[-2:-1],"noncanonical photo key")):
            photo = paged(malformed)
            bad = seal(rooted[:100]+h(photo)+rooted[132:],policy,desc,photo,bundle,cat,direct)
            reject_reason(reason,trusted_digest,bad,cat,records(bad,8)[-1],malformed)
        photo = p("I",2)+vec(numeric[:PAGE-1])+vec(numeric[PAGE-1:])
        bad = seal(rooted[:100]+h(photo)+rooted[132:],policy,desc,photo,bundle,cat,direct)
        reject_reason("page size",trusted_digest,bad,cat,records(bad,8)[-1],numeric)
    # Segment class is an enum, so use both legal classes rather than
    # artificially varying it over thousands of values.
    template = templates[(3,1)]
    parts = [template[:21]+p("B",c)+template[22:] for c in (1,2)]
    source = [(3,logical_key(3,body)[0],body) for body in parts]
    require(ordered_photo(source[::-1])==[p("H",3)+body for body in parts],"segment class order")
    # Names are compared by ASCII bytes, not their length prefix.
    template = templates[(10,0)]
    source,numeric = [],[]
    for name in (b"a",b"aa",b"b",b"z"):
        body = template[:8]+rec(name)+template[12+u(template,8):]
        key,_ = logical_key(10,body)
        source.append((10,key,body))
        numeric.append(p("H",10)+body)
    require(ordered_photo(source[::-1])==numeric,"property name order")
    read_initial(paged(numeric),numeric)
    # Mixed selectors verify tag and subtype/class precedence.
    require(ordered_photo([(u(r,0,2),logical_key(u(r,0,2),r[2:])[0],r[2:])
                           for r in expected[::-1]])==expected,"mixed keys")
    print("B3 photo: 15 numeric key axes x 4097, 15 authenticated positives, "
          "60 authenticated rejects (255/256, page inversion, duplicate, 4095+2); "
          "class, subtype, name and mixed tag order PASS",file=sys.stderr)


def reject_reason(reason,fn,*args):
    try:
        fn(*args)
    except ValueError as exc:
        require(str(exc)==reason,"wrong rejection: "+str(exc))
        return
    raise RuntimeError("negative accepted: "+reason)


def combined(a, b):
    # Dim numbers are one-based here. Only simultaneous peaks are reusable.
    require(len(a) == len(b) == 46, "dimension count")
    return [max(x, y) if i in (18, 19, 20, 21, 22, 32, 38) else x+y
            for i, (x, y) in enumerate(zip(a, b), 1)]


def leg(source, dev):
    agenda = 165 if source else 108
    d = 242 + 2*(8+9+8+2+18+32)*source
    q = 197 + validate_provider(descriptor())[2] + 8*source
    work = 4 if dev and not source else 1
    v = [0]*46
    for index, value in ((2,d+q),(3,agenda),(4,d),(5 if source else 6,agenda),
                         (7,d+q),(9,1),(10,1),(12,1),(18 if source else 19,work),
                         (24,int(not source)),(32,work),(33,1),(37,q),(41,d),
                         (42,d+q),(43,d+q),(44,1),(45,int(source))):
        v[index-1] = value
    return v


def fits(costs, caps):
    return costs.keys() == caps.keys() and all(0 <= v <= caps[k] for k,v in costs.items())


def boundaries(costs, limits):
    require(fits(costs, limits) and fits(costs, costs), "capacity")
    for k, amount in costs.items():
        if amount:
            short = costs.copy()
            short[k] -= 1
            require(not fits(costs, short), "short capacity accepted")


def witness(fields, count, dev, latent, derived, literal):
    stream = iter(fields)
    def row():
        raw = next(stream, "")
        require(raw, "missing witness")
        return list(map(int, raw.rstrip(",").split(",")))
    usage, used, held, caps = row(), row(), row(), row()
    require(len(usage) == 10 and len(used) == len(held) == len(caps) == 46, "shape")
    for unit in (0, 1):
        require(row() == [unit,2+8*latent,0,0,0,0,8*latent,2,2+8*latent], "unit balance")
    for entity in range(1, count+1):
        live = int(entity in (2,3))
        require(row() == [entity,1+live,live,1,0], "roster")
    require(row() == [1,2,0,100000,2], "service credit")
    owners, rebuilt, totals = {}, {}, [0]*46
    def add(kind, scope, owner, value):
        key = (kind,scope,owner)
        require(key not in rebuilt and value > 0, "counter collision")
        rebuilt[key] = value
    for person in (2,3):
        require(row() == [person,2,0,100000,0], "stock")
        owner, src, ctl, both = row(), row(), row(), row()
        require(owner == [1,person,0,person,1,1], "resource key")
        require(src == leg(True, dev) and ctl == leg(False, dev) and
                combined(src, ctl) == both, "leg or owner")
        totals = combined(totals, both)
        for k, amount in enumerate(both[:39], 1):
            if k != 7 and amount:
                add(k, 0, person, amount)
        add(7, 1, person, both[3])
        add(7, 2, person, both[36])
        add(24, 1, person, both[23])
        add(30, owner[3], person, owner[5])
        add(31, owner[4], person, owner[5])
        for i, value in enumerate(both):
            if value:
                owners[person,i] = value
    for i, qty in enumerate((5,3) if latent else ()):
        key, amount = row(), row()
        require(key == [11,4,i,1,2,1,1,4,i,qty] and amount == [0]*23+[qty]+[0]*22, "segment")
        totals = combined(totals, amount)
        for scope in (0,1):
            add((1<<29)|24, scope, i+1, qty)
    require(next(stream, None) is None and totals == held, "extra owner or total")
    logical = {}
    for tag,key,body in derived+literal:
        subtype,k,scope,owner,value = struct.unpack("<BIQQQ", body)
        require(tag == 9 and subtype == 4 and key == body[:-8], "counter key")
        logical[k,scope,owner] = value
    require(len(logical) == len(derived)+len(literal) and logical == rebuilt, "logical rows")
    boundaries(owners, {k:caps[k[1]] for k in owners})
    for key in owners:
        swapped = owners.copy()
        swapped[key] -= 1
        swapped[5-key[0],key[1]] += 1
        require(not fits(owners, swapped), "borrowed quota")
    boundaries(rebuilt, rebuilt)
    total = combined(used, held)
    require(all(x <= y for x,y in zip(total,caps)), "private caps")
    return usage, used, held, caps


def costs(book, image, inner, floor, f7, custody, cat):
    usage, used, held, caps = book
    typed, oleg, block, reserved, root, raw, streams, slots, anchors, crossing = usage
    size = u(inner, 24, 8)
    e = caps[2]
    base = size + reserved + 228 + e + 16*(slots-streams)
    require(root == base and not streams and not reserved and not crossing and
            typed+oleg+block+8 <= size and anchors*136+floor+held[2] == raw, "legacy charge")
    d = len(image)-len(inner)-f7
    a = raw-held[2]-floor+max(f7,floor)
    q = len(custody)+len(cat)
    require(used[2] == a and held[2] == held[4]+held[5], "ledger")
    ds, qs = d+held[3], q+held[36]
    archive = len(image)+q
    # Physical generation after both direct source/control pairs. No future
    # stream or anchor is minted by these two guaranteed closures.
    worst = archive+held[2]+held[3]+held[36]
    data = dict(T=size+reserved, A_R=a+held[2], D_star=ds, F_star=ds+f7, Q_star=qs,
                OR_star=oleg+ds+qs, G=base+ds+qs, archive_star=worst)
    limits = dict(zip(data, (caps[0],e,caps[3],caps[40],caps[36],caps[1],caps[41],caps[42])))
    # Independent count by record shape and actual unique custody objects.
    # Exercise residual capacity with the other owner's rights still held.
    d0 = 212+2*76+116*used[39]+253+45+int(bool(used[26]))*(2*46+77+4*33)
    q0 = 36+sum(map(len,records(custody,8)))+len(cat)
    require((d,q) == (d0,q0), "physical records")
    def acquire(free):
        def take(name, value):
            if value > free[name]:
                return False
            free[name] -= value
            return True
        parts = [("T",size+reserved),("A_R",136*anchors+max(f7,floor)),
                 ("D_star",d0),("F_star",d0+f7),("Q_star",q0),("OR_star",oleg+d0+q0),
                 ("G",root+d0+q0),("archive_star",size+228+136*anchors+d0+f7+q0)]
        for _ in range(2):
            for d1,q1,a1 in ((396,269,165),(242,261,108)):
                parts.extend((("A_R",a1),("D_star",d1),("F_star",d1),("Q_star",q1),
                              ("OR_star",d1+q1),("G",d1+q1),("archive_star",a1+d1+q1)))
        return all(take(*item) for item in parts)
    remaining = data.copy()
    require(acquire(limits.copy()) and acquire(remaining) and not any(remaining.values()), "residual")
    for dim in data:
        short = data.copy()
        short[dim] -= 1
        require(not acquire(short), "missing reservation "+dim)
    boundaries(data, limits)
    objects = records(custody, 8)+[cat]
    require(sum(map(len, objects))+36 == q and len(inner) == 228+size+136*anchors, "physical size")
    boundaries(dict(enumerate(map(len,objects))), dict.fromkeys(range(9),caps[38]))
    return [typed,oleg,d,f7,floor,a,held[2],q,base,archive,*data.values()]


def counters(dev, latent):
    # Closed fixture. stock has a four-byte unit. Source J=242+154;
    # control J=242. Two compact proofs and one direct ID per person.
    derived, literal = [], []
    def add(rows, kind, scope, owner, amount):
        key = p("BIQQ", 4, kind, scope, owner)
        rows.append((9, key, key + p("Q", amount)))
    for person in (2, 3):
        work = 4 if dev else 1
        for kind, scope, value in (
                (2, 0, 1168), (3, 0, 273), (4, 0, 638), (5, 0, 165), (6, 0, 108),
                (7, 1, 638), (7, 2, 530), (9, 0, 2), (10, 0, 2), (12, 0, 2),
                (18, 0, 1), (19, 0, work), (24, 0, 1), (24, 1, 1),
                (30, person, 1), (31, 1, 1), (32, 0, work), (33, 0, 2), (37, 0, 530)):
            add(derived, kind, scope, person, value)
    if latent:
        for scope in (0, 1):
            for owner, amount in ((1, 5), (2, 3)):
                add(literal, (1 << 29) | 24, scope, owner, amount)
    return derived, literal


def seed(line, flags):
    marker, raw, revision, count, *rest = line.split()
    require(marker == "SEED" and int(raw) == flags, "seed order")
    cat, manifest, native, authority, data = map(bytes.fromhex, rest[:5])
    dev, latent, standalone = bool(flags & 8), flags & 3 != 2, bool(flags & 16)
    require(len(native) == 16 and len(authority) == 32, "seal")
    require(cat[:16] == b"CRPGCAT1" + p("II", 1, flags), "CAT1")
    block = b"CRPGDEM" + p("BIII", 2, 40, 2, flags) + h(cat)
    require(manifest.count(block) == 1, "DEM2")
    binding = h(b"CRPGDEM-BIND-v2" + rec(manifest) + h(cat))
    checked(data)
    dev_rows = []
    floor = 0
    if dev:
        require(data[:8] == b"CRPGDVP1", "DVP")
        size, length, n, pending, reserved = struct.unpack_from("<Q4I", data, 8)
        floor = 36 + length + 88*n
        require(n == 2 and not pending and not reserved and len(data) == floor + size, "DVP shape")
        require(block + data[32:32+length] + b"CRPGVIT" in manifest, "DEV binding")
        for i in range(n):
            pos = 32 + length + 88*i
            require(u(data, pos, 8) == i+2, "DEV owner")
            dev_rows.append(b"\1" + data[pos:pos+88])
        data = data[floor-4:-4]
    else:
        require(block + b"CRPGVIT" in manifest, "unexpected DEV")
    checked(data)
    size = u(data, 24, 8)
    save = data[224:224+size]
    checked(save)
    require(data[:8] == b"CRPGTIME" and u(data, 8) == 19 + standalone + 2*dev, "port")
    require(save[:12] == b"CRPGSAVE" + p("I", 12) and save.count(manifest) == 1, "SAVE12")
    require(data[40:64] == bytes(24) and u(data, 220) == 6*dev and
            len(data) == 228 + size + 816*dev, "unaccounted agenda rows")
    inner = framed(data[:8] + p("I", 23 + standalone) + data[12:-4])
    sections = {i: [] for i in range(1, 10)}
    photo = []
    def row(tag, key, payload):
        photo.append((tag, key, payload))
        if tag <= 9:
            sections[tag].append(payload)
    for unit in (0, 1):
        row(1, p("Q", unit), p("9Q", 77, unit, 8*latent, 2, 0, 0, 0, 0, 2+8*latent))
    for entity in range(1, int(count)+1):
        live = entity in (2, 3)
        member = p("3Q3BQIQ", entity, 2 if live else 1, int(live),
                   (1+dev) if live else 0, 1 if live else 4, 1, 0, 0, 0) + bytes(33) + authority
        require(len(member) == 112, "member")
        row(2, member[:8], member)
    if latent:
        for index, qty in enumerate((5, 3)):
            key = p("BQQIBQI", 1, 1, 2, 1, 1, 4, index)
            row(3, key, key + p("Q", qty))
        row(3, p("BQ", 2, 4), p("B5Q", 2, 4, 9, 9, 1, 0) + h(vec([])))
    for payload in dev_rows:
        row(7, payload[:9], payload)
    derived, literal = counters(dev, latent)
    book = witness(rest[5:], int(count), dev, latent, derived, literal)
    photo.extend(literal)
    photo.extend(derived)
    for entity in range(1, int(count)+1):
        for name, val in ((b"lifecycle", p("BBB", 3, 0, 0)), (b"stock", p("BQB", 1, 2, 1))):
            key = p("Q", entity) + rec(name)
            row(10, key, key + p("B", 1) + val)
    for i in range(6*dev):
        pos = 224 + size + 136*i
        anchor = data[pos:pos+136]
        require(anchor[:12] == p("QI", 2+i//3, 901+i%3), "anchor identity")
        row(11, anchor[:12], anchor)
    rows = ordered_photo(photo)
    initial = paged(rows)
    root = trie(photo)
    empty = h(vec([]))
    sections[9] = [p("B3Q", 1, 1, 1, 0) + authority + empty + h(vec(sections[1])) +
                   empty + empty + trie(derived+literal) + h(cat)]
    sections[9].extend(payload for _, _, payload in literal)
    sections[9].append(p("BQ", 5, len(derived)) + trie(derived))
    envelope = b"CRPGDMP2" + p("IIQ32sII", 2, flags, len(inner), binding, 9, 0)
    for tag, contents in sections.items():
        content = b"".join(map(rec, contents))
        envelope += p("HHIQ", tag, 2 if tag in (5, 9) else 1, len(contents), len(content)) + content
    image = framed(envelope + inner)
    desc = descriptor()
    policy = p("II32sQQQII32s", 2, 1, h(desc), 16*MI, 16*MI, 128*MI, 64, 1, bytes.fromhex(GRAMMAR))
    digest = h(b"CRPGDMP2-POLICY-v2" + policy)
    bundle = b"CRPGC15A" + p("IQ16sQ32sI", 1, 9, native, 1, digest, 0)
    header = (b"CRPGDCT2" + p("IQQQ", 2, 9, 1, 1) + binding + h(cat) + h(initial) + root +
              h(inner) + h(image) + empty + empty + p("4Q", 0, 0, 0, int(revision)) + native + digest)
    require((len(header), len(policy), len(bundle)) == (372, 104, 80), "custody lengths")
    # Only the fixture's fixed, sealed object layout is admitted. IDs are
    # stable slots, one generation. Checkpoint and pointer are separate.
    custody = seal(header, policy, desc, initial, bundle, cat, direct_wire([]))
    sizes = costs(book, image, inner, floor, 93*len(dev_rows), custody, cat)
    return image, custody, cat, inner, rows, sizes


def direct_wire(ids):
    return p("I",len(ids))+b"".join(p("Q",i) for i in ids)


def read_direct(body, expected, last):
    require(len(body)==4+8*len(expected) and u(body,0)==len(expected),"direct size/count")
    ids = [u(body,4+8*i,8) for i in range(len(expected))]
    require(all(0 < i <= last for i in ids) and all(a<b for a,b in zip(ids,ids[1:])),
            "direct order/range")
    require(ids==expected,"direct origins")


def seal(header, policy, desc, initial, bundle, cat, direct):
    native = header[-48:-32]
    objects = [(b"header", header), (b"policy", policy), (b"descriptor", desc),
               (b"initial", initial), (b"cohort-authority-v1", bundle), (b"catalog", cat), (b"direct_origins", direct)]
    index = vec([rec(role)+p("IQQ", 1, i, len(body))+h(body) for i, (role, body) in enumerate(objects, 1)])
    signed = index + sign(2, b"CHECKPOINT" + native + index, desc)
    pointer = p("Q", 1) + h(signed)
    custody = vec([body for role, body in objects if role != b"catalog"] + [signed, pointer])
    return custody


def records(data, count):
    require(u(data, 0) == count, "vector count")
    rows = []
    pos = 4
    for _ in range(count):
        size = u(data, pos)
        pos += 4
        require(size <= len(data)-pos, "record overrun")
        rows.append(data[pos:pos+size])
        pos += size
    require(pos == len(data), "trailing bytes")
    return rows


def trusted_digest(trust, cat, current, expected, direct_expected=()):
    header, policy, desc, initial, bundle, direct, signed, pointer = records(trust, 8)
    validate_provider(desc)
    require(pointer == current == p("Q", 1) + h(signed), "generation or pointer")
    require(len(header) == 372 and header[:12] == b"CRPGDCT2" + p("I", 2), "DCT")
    native = header[-48:-32]
    index, mac = signed[:-64], signed[-64:]
    require(hmac.compare_digest(sign(2, b"CHECKPOINT"+native+index, desc), mac), "checkpoint")
    roles = (b"header", b"policy", b"descriptor", b"initial", b"cohort-authority-v1", b"catalog", b"direct_origins")
    objects = header, policy, desc, initial, bundle, cat, direct
    for i, entry in enumerate(records(index, 7)):
        role, obj = roles[i], objects[i]
        require(entry == rec(role)+p("IQQ", 1, i+1, len(obj))+h(obj), "reference or order")
    require(header[68:100] == h(cat) and header[100:132] == h(initial), "input binding")
    require(len(policy) == 104 and policy[8:40] == h(desc) and policy[-32:].hex() == GRAMMAR, "policy")
    require(h(b"CRPGDMP2-POLICY-v2"+policy) == header[-32:], "policy digest")
    require(bundle == b"CRPGC15A"+p("IQ16sQ32sI", 1, 9, native, 1, header[-32:], 0), "bundle")
    read_direct(direct,list(direct_expected),u(header,308,8))
    read_initial(initial, expected)
    return header[196:228]


def custody_tests(trust, cat, current, expected):
    objects = records(trust, 8)
    for i in range(len(objects)):
        bad = objects.copy()
        bad[i] = bad[i][:-1] + bytes([bad[i][-1] ^ 1])
        must_fail(trusted_digest, vec(bad), cat, current, expected)
    must_fail(trusted_digest, trust, cat[:-1], current, expected)
    must_fail(trusted_digest, trust, cat, b"", expected)
    # Even rebasing the pointer does not authorize a forged checkpoint.
    objects[6] = objects[6][:-1] + bytes([objects[6][-1] ^ 1])
    objects[7] = p("Q", 1) + h(objects[6])
    must_fail(trusted_digest, vec(objects), cat, objects[7], expected)
    header, policy, desc, initial, bundle = objects[:5]
    corrupt = [vec(expected), initial[:-1], initial+b"0", p("I",2)+initial[4:],
               p("II",1,0), p("II",1,4097)+initial[8:], paged(expected[::-1]),
               paged(expected[1:]+expected[-1:]), paged(expected[:-1])]
    for photo in corrupt:
        updated = header[:100]+h(photo)+header[132:]
        bad = seal(updated,policy,desc,photo,bundle,cat,objects[5])
        must_fail(trusted_digest, bad, cat, records(bad,8)[-1], expected)
    return 11+len(corrupt)


def parse_direct(line,flags):
    marker, f, *fields = line.split()
    require(marker=="DIRECT" and int(f)==flags and len(fields)==6,"direct witness")
    lists = []
    for field in fields[:-1]:
        count,*ids = map(int,field.split(","))
        require(count==len(ids),"direct witness count")
        lists.append(ids)
    require(lists==[[],[1],[1],[1,3],[1,3]] and int(fields[-1])==4,"real H1 source/control")
    return lists,int(fields[-1])


def direct_tests(trust,cat,expected,line,flags):
    lists,last = parse_direct(line,flags)
    header,policy,desc,initial,bundle,direct,signed,pointer = records(trust,8)
    require(direct==direct_wire(lists[0]),"empty direct at seal")
    index = records(signed[:-64],7)
    require(len(index[-1])==70 and len(direct)==4,"fixed direct custody")
    # Original REV-05 Q: omit the object, its outer record and its
    # index record. New fixed Q = +4 +4 + (4+70) = 82 bytes.
    old_index = vec(index[:-1])
    old_signed = old_index+sign(2,b"CHECKPOINT"+header[-48:-32]+old_index,desc)
    old_pointer = p("Q",1)+h(old_signed)
    old = vec([header,policy,desc,initial,bundle,old_signed,old_pointer])
    require(len(trust)-len(old)==82,"direct fixed charge")
    # Isolated custody-object contrast, not a full post-H1 image:
    # IDs come from live Core, the header's lastAgenda is advanced for
    # this test. Each new source costs exactly eight bytes.
    for ids,end in zip(lists,(0,1,2,3,last)):
        updated = header[:308]+p("Q",end)+header[316:]
        current = seal(updated,policy,desc,initial,bundle,cat,direct_wire(ids))
        require(len(current)-len(trust)==8*len(ids),"direct incremental charge")
        trusted_digest(current,cat,records(current,8)[-1],expected,ids)
    updated = header[:308]+p("Q",last)+header[316:]
    ids=lists[-1]
    malformed = [direct_wire(ids[::-1]),direct_wire([1,1]),direct_wire([0,3]),
                 direct_wire([1,5]),direct_wire([1,2]),direct_wire(ids)+b"0",
                 direct_wire(ids)[:-1],p("I",3)+direct_wire(ids)[4:],direct_wire([])]
    for body in malformed:
        bad = seal(updated,policy,desc,initial,bundle,cat,body)
        must_fail(trusted_digest,bad,cat,records(bad,8)[-1],expected,ids)
    must_fail(trusted_digest,old,cat,old_pointer,expected)
    return len(malformed)+1


def verify(image, flags, trusted, digest):
    checked(image)
    require(image[:16] == b"CRPGDMP2" + p("II", 2, flags), "dispatch")
    require(image[24:64] == trusted[24:64], "binding, count or reserved")
    pos = 64
    for i in range(1, 10):
        require(pos+16 <= len(image)-4, "section header")
        tag, schema, count, size = struct.unpack_from("<HHIQ", image, pos)
        pos += 16
        require((tag, schema) == (i, 2 if i in (5, 9) else 1), "section dispatch")
        require(size <= len(image)-4-pos and count <= min(65536, size//4), "section limit")
        end = pos+size
        for _ in range(count):
            require(pos+4 <= end, "record header")
            pos += 4+u(image, pos)
            require(pos <= end, "record size")
        require(pos == end, "trailing section")
    require(len(image)-4-pos == u(image, 16, 8), "inner size")
    inner = image[pos:-4]
    checked(inner)
    require(u(inner, 8) == 23+bool(flags & 16) and u(inner, 232) == 12, "TIME and SAVE")
    require(hmac.compare_digest(h(image), digest), "independent original commitment")


def must_fail(fn, *args):
    try:
        fn(*args)
    except ValueError:
        return
    raise RuntimeError("negative accepted")


def negatives(image, flags, inner, digest):
    bad = [image[:-1], image + b"\0", image[:-1] + bytes([image[-1]^1])]
    # Alter each dispatch axis, schema, lengths and a live balance with valid CRC.
    for pos in (7, 8, 12, 16, 24, 56, 60, 64, 66, 68, 72, 80, 84+16):
        buf = bytearray(image[:-4])
        buf[pos] ^= 1
        bad.append(framed(bytes(buf)))
    for pos in (8, 232, 224+40):
        buf = bytearray(inner[:-4])
        buf[pos] ^= 1
        if pos >= 224:
            end = 224 + u(inner, 24, 8)
            buf[end-4:end] = crc(buf[224:end-4])
        bad.append(framed(image[:-4-len(inner)]+framed(bytes(buf))))
    for sample in bad:
        must_fail(verify, sample, flags, image, digest)
    for other in FLAGS:
        if other != flags:
            must_fail(verify, image, other, image, digest)
    return len(bad)+15


def run(exe):
    grammar = HERE.parents[1] / "docs/evidence/ud-03-07-i1/p03-6-rev02/grammar-tag15.txt"
    require(h(grammar.read_bytes().replace(b"\r\n", b"\n")).hex() == GRAMMAR, "grammar")
    for desc in (b"", descriptor(variable=True), descriptor((0, 48, 64)), descriptor((64, 48, 32))):
        must_fail(validate_provider, desc)
    raw = subprocess.check_output([exe, "seeds"], text=True).splitlines()
    lines = [line for line in raw if line.startswith("SEED ")]
    direct_lines = [line for line in raw if line.startswith("DIRECT ")]
    require(len(raw)==2*len(FLAGS) and len(direct_lines)==len(FLAGS),"direct trace")
    frozen = (HERE / "dmp_seed_golden.txt").read_text("ascii").splitlines()
    require(len(lines) == len(frozen) == len(FLAGS), "missing seed")
    page_tests()
    reject = []
    print("case,flags,TIME,SAVE,DMP_bytes,Q_fixture_bytes,CAT_bytes,negative,sha256,typed,Oleg,D,F7,L,A,R,Q,B,archive,T,A_R,D_star,F_star,Q_star,OR_star,G,archive_star")
    for i, (line, f, reference, direct_line) in enumerate(zip(lines, FLAGS, frozen, direct_lines), 1):
        image, trust, cat, inner, expected, amounts = seed(line, f)
        golden = zlib.decompress(base64.b64decode(reference, validate=True))
        require(golden == vec([image, trust, cat]), "golden drift DMP%02d" % i)
        trusted, sealed, catalog = records(golden, 3)
        current = records(sealed, 8)[-1]
        digest = trusted_digest(sealed, catalog, current, expected)
        verify(image, f, trusted, digest)
        n = negatives(image, f, inner, digest) + custody_tests(trust, cat, current, expected)
        n += direct_tests(trust,cat,expected,direct_line,f)
        if f==15:
            boundary_tests(trust,cat,expected)
        reject.extend([image.hex(), inner.hex()])
        print(f"DMP{i:02},{f},{inner[8]},12,{len(image)},{len(trust)},{len(cat)},{n},{h(image).hex()}", *amounts, sep=",")
    subprocess.run([exe, "reject-seeds"], input="\n".join(reject)+"\n", text=True, check=True)


if __name__ == "__main__":
    run(sys.argv[1])
