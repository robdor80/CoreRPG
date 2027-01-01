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


def read_initial(data, expected):
    # expected is the ordered projection regenerated from the sealed inputs.
    # No allocation or loop bound comes from an unverified length.
    pages = u(data, 0)
    require(pages == (len(expected)+PAGE-1)//PAGE, "page count")
    pos = 4
    for start in range(0, len(expected), PAGE):
        n = u(data, pos)
        pos += 4
        require(0 < n == min(PAGE, len(expected)-start), "page size")
        for idx in range(start, start+n):
            width = u(data, pos)
            pos += 4
            require(2 < width == len(expected[idx]) <= len(data)-pos, "row length")
            require(data[pos:pos+width] == expected[idx], "row key, content or global order")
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
    q0 = 32+sum(map(len,records(custody,7)))+len(cat)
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
    objects = records(custody, 7)+[cat]
    require(sum(map(len, objects))+32 == q and len(inner) == 228+size+136*anchors, "physical size")
    boundaries(dict(enumerate(map(len,objects))), dict.fromkeys(range(8),caps[38]))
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
    def photo_key(r):
        tag, key, _ = r
        if tag == 9:
            return (tag, *struct.unpack("<BIQQ", key))
        if tag == 10:
            return (tag, u(key, 0, 8), key[12:])
        return (tag, key)
    rows = [p("H", tag)+body for tag, _, body in sorted(photo, key=photo_key)]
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
    custody = seal(header, policy, desc, initial, bundle, cat)
    sizes = costs(book, image, inner, floor, 93*len(dev_rows), custody, cat)
    return image, custody, cat, inner, rows, sizes


def seal(header, policy, desc, initial, bundle, cat):
    native = header[-48:-32]
    objects = [(b"header", header), (b"policy", policy), (b"descriptor", desc),
               (b"initial", initial), (b"cohort-authority-v1", bundle), (b"catalog", cat)]
    index = vec([rec(role)+p("IQQ", 1, i, len(body))+h(body) for i, (role, body) in enumerate(objects, 1)])
    signed = index + sign(2, b"CHECKPOINT" + native + index, desc)
    pointer = p("Q", 1) + h(signed)
    custody = vec([body for _, body in objects[:-1]] + [signed, pointer])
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


def trusted_digest(trust, cat, current, expected):
    header, policy, desc, initial, bundle, signed, pointer = records(trust, 7)
    validate_provider(desc)
    require(pointer == current == p("Q", 1) + h(signed), "generation or pointer")
    require(len(header) == 372 and header[:12] == b"CRPGDCT2" + p("I", 2), "DCT")
    native = header[-48:-32]
    index, mac = signed[:-64], signed[-64:]
    require(hmac.compare_digest(sign(2, b"CHECKPOINT"+native+index, desc), mac), "checkpoint")
    roles = (b"header", b"policy", b"descriptor", b"initial", b"cohort-authority-v1", b"catalog")
    objects = header, policy, desc, initial, bundle, cat
    for i, entry in enumerate(records(index, 6)):
        role, obj = roles[i], objects[i]
        require(entry == rec(role)+p("IQQ", 1, i+1, len(obj))+h(obj), "reference or order")
    require(header[68:100] == h(cat) and header[100:132] == h(initial), "input binding")
    require(len(policy) == 104 and policy[8:40] == h(desc) and policy[-32:].hex() == GRAMMAR, "policy")
    require(h(b"CRPGDMP2-POLICY-v2"+policy) == header[-32:], "policy digest")
    require(bundle == b"CRPGC15A"+p("IQ16sQ32sI", 1, 9, native, 1, header[-32:], 0), "bundle")
    read_initial(initial, expected)
    return header[196:228]


def custody_tests(trust, cat, current, expected):
    objects = records(trust, 7)
    for i in range(len(objects)):
        bad = objects.copy()
        bad[i] = bad[i][:-1] + bytes([bad[i][-1] ^ 1])
        must_fail(trusted_digest, vec(bad), cat, current, expected)
    must_fail(trusted_digest, trust, cat[:-1], current, expected)
    must_fail(trusted_digest, trust, cat, b"", expected)
    # Even rebasing the pointer does not authorize a forged checkpoint.
    objects[5] = objects[5][:-1] + bytes([objects[5][-1] ^ 1])
    objects[6] = p("Q", 1) + h(objects[5])
    must_fail(trusted_digest, vec(objects), cat, objects[6], expected)
    header, policy, desc, initial, bundle = objects[:5]
    corrupt = [vec(expected), initial[:-1], initial+b"0", p("I",2)+initial[4:],
               p("II",1,0), p("II",1,4097)+initial[8:], paged(expected[::-1]),
               paged(expected[1:]+expected[-1:]), paged(expected[:-1])]
    for photo in corrupt:
        updated = header[:100]+h(photo)+header[132:]
        bad = seal(updated,policy,desc,photo,bundle,cat)
        must_fail(trusted_digest, bad, cat, records(bad,7)[-1], expected)
    return 10+len(corrupt)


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
    lines = subprocess.check_output([exe, "seeds"], text=True).splitlines()
    frozen = (HERE / "dmp_seed_golden.txt").read_text("ascii").splitlines()
    require(len(lines) == len(frozen) == len(FLAGS), "missing seed")
    page_tests()
    reject = []
    print("case,flags,TIME,SAVE,DMP_bytes,Q_fixture_bytes,CAT_bytes,negative,sha256,typed,Oleg,D,F7,L,A,R,Q,B,archive,T,A_R,D_star,F_star,Q_star,OR_star,G,archive_star")
    for i, (line, f, reference) in enumerate(zip(lines, FLAGS, frozen), 1):
        image, trust, cat, inner, expected, amounts = seed(line, f)
        golden = zlib.decompress(base64.b64decode(reference, validate=True))
        require(golden == vec([image, trust, cat]), "golden drift DMP%02d" % i)
        trusted, sealed, catalog = records(golden, 3)
        current = records(sealed, 7)[-1]
        digest = trusted_digest(sealed, catalog, current, expected)
        verify(image, f, trusted, digest)
        n = negatives(image, f, inner, digest) + custody_tests(trust, cat, current, expected)
        reject.extend([image.hex(), inner.hex()])
        print(f"DMP{i:02},{f},{inner[8]},12,{len(image)},{len(trust)},{len(cat)},{n},{h(image).hex()}", *amounts, sep=",")
    subprocess.run([exe, "reject-seeds"], input="\n".join(reject)+"\n", text=True, check=True)


if __name__ == "__main__":
    run(sys.argv[1])
