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
                (3, 0, 273), (4, 0, 638), (5, 0, 165), (6, 0, 108),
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
    cat, manifest, native, authority, data = map(bytes.fromhex, rest)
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
    initial = vec([p("H", tag)+body for tag, _, body in sorted(photo, key=photo_key)])
    root = trie(photo)
    empty = h(vec([]))
    sections[9] = [p("B3Q", 1, 1, 1, 0) + authority + empty + h(vec(sections[1])) +
                   empty + empty + trie(derived+literal) + h(cat)]
    sections[9].extend(payload for _, _, payload in literal)
    sections[9].append(p("BQ", 5, len(derived)) + trie(derived))
    envelope = b"CRPGDMP2" + p("IIQ32sII", 2, flags, len(inner), binding, 9, 0)
    for tag, rows in sections.items():
        content = b"".join(map(rec, rows))
        envelope += p("HHIQ", tag, 2 if tag in (5, 9) else 1, len(rows), len(content)) + content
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
    objects = [(b"header", header), (b"policy", policy), (b"descriptor", desc),
               (b"initial", initial), (b"cohort-authority-v1", bundle), (b"catalog", cat)]
    index = vec([rec(role)+p("IQQ", 1, i, len(body))+h(body) for i, (role, body) in enumerate(objects, 1)])
    signed = index + sign(2, b"CHECKPOINT" + native + index, desc)
    pointer = p("Q", 1) + h(signed)
    custody = vec([body for _, body in objects[:-1]] + [signed, pointer])
    d = len(image) - len(inner) - 93*len(dev_rows) + max(floor, 93*len(dev_rows))
    require(d+2*638 <= 16*MI and len(custody)+2*530 <= 16*MI, "D/Q")
    return image, custody, cat, inner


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


def trusted_digest(trust, cat, current):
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
    return header[196:228]


def custody_tests(trust, cat, current):
    objects = records(trust, 7)
    for i in range(len(objects)):
        bad = objects.copy()
        bad[i] = bad[i][:-1] + bytes([bad[i][-1] ^ 1])
        must_fail(trusted_digest, vec(bad), cat, current)
    must_fail(trusted_digest, trust, cat[:-1], current)
    must_fail(trusted_digest, trust, cat, b"")
    # Even rebasing the pointer does not authorize a forged checkpoint.
    objects[5] = objects[5][:-1] + bytes([objects[5][-1] ^ 1])
    objects[6] = p("Q", 1) + h(objects[5])
    must_fail(trusted_digest, vec(objects), cat, objects[6])
    return 10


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
    reject = []
    print("case,flags,TIME,SAVE,DMP_bytes,Q_fixture_bytes,CAT_bytes,negative,sha256")
    for i, (line, f, reference) in enumerate(zip(lines, FLAGS, frozen), 1):
        image, trust, cat, inner = seed(line, f)
        golden = zlib.decompress(base64.b64decode(reference, validate=True))
        require(golden == vec([image, trust, cat]), "golden drift DMP%02d" % i)
        trusted, sealed, catalog = records(golden, 3)
        current = records(sealed, 7)[-1]
        digest = trusted_digest(sealed, catalog, current)
        verify(image, f, trusted, digest)
        n = negatives(image, f, inner, digest) + custody_tests(trust, cat, current)
        reject.extend([image.hex(), inner.hex()])
        print(f"DMP{i:02},{f},{inner[8]},12,{len(image)},{len(trust)},{len(cat)},{n},{h(image).hex()}")
    subprocess.run([exe, "reject-seeds"], input="\n".join(reject)+"\n", text=True, check=True)


if __name__ == "__main__":
    run(sys.argv[1])
