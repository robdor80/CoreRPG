"""Executable wire specification, restricted to the Core-generated preflight corpus.

All inputs to this module are private test data. No selector, simulation, scheduler,
public archive reader or installation path. Only terminal additions to a quiet
prefix, plus the single inherited pending request from the queued vector.
"""
from dataclasses import dataclass
from hashlib import sha256
from struct import Struct, pack, pack_into, unpack_from

MIB = 1 << 20
MAX = (1 << 64) - 1
PROFILE = ((51, 1, 6, 1),)  # kind, modality version, action, terms version
HEADER = Struct('<IQQ32sHI')
MODE = Struct('<QIQI')
LEGACY = Struct('<HQQ')
COMMON = Struct('<QQQBBBB')
BODY = Struct('<BBHI8Q')
ORG = Struct('<B8Q')
RECEIPT = Struct('<4B4Q')
PAIR = (1, 2)
SCOPE = 7
REGISTRAR = 5
OFFER, YES, NO, REVOKE, OPEN, END, NOTICE, CORRECT = range(1, 9)
DECLARE, CONSENT, REGISTER, CLOSE = range(17, 21)


class Invalid(ValueError):
    pass


def require(condition, reason):
    if not condition:
        raise Invalid(reason)


def get(data, at, fmt='Q'):
    return unpack_from('<' + fmt, data, at)[0]


def crc_entry(n):
    for _ in range(8):
        n = (n >> 1) ^ (0x82F63B78 if n & 1 else 0)
    return n


TABLE = tuple(map(crc_entry, range(256)))


def checksum(data):
    v = 0xffffffff
    for byte in data:
        v = (v >> 8) ^ TABLE[(v ^ byte) & 255]
    return v ^ 0xffffffff


def seal(data):
    return data + pack('<I', checksum(data))


def envelopes(data, version):
    require(344 <= len(data) <= 256 * MIB and data[:8] == b'CRPGTIME'
            and get(data, 8, 'I') == version, 'TIME')
    size = get(data, 24)
    require(116 <= size <= len(data) - 228 and data[224:232] == b'CRPGSAVE'
            and get(data, 232, 'I') == 12, 'SAVE')
    save = data[224:224 + size]
    require(get(data, -4, 'I') == checksum(data[:-4]) and
            get(save, -4, 'I') == checksum(save[:-4]), 'CRC')
    return save, data[224 + size:-4]


def graph(save):
    # The inventory fixture has no containment, streams or definition bindings.
    require(not any(save[40:64]) and get(save, 64) <= 8, 'fixture structure')
    return tuple(unpack_from('<QQQ', save, 112 + i * 24) for i in range(get(save, 64)))


def descriptor(source, edges, profile=PROFILE):
    require(1 <= len(profile) <= 32 and all(all(row) for row in profile)
            and [r[0] for r in profile] == sorted(set(r[0] for r in profile))
            and len({r[2] for r in profile}) == len(profile), 'catalog')
    modes = {r[0]: i for i, r in enumerate(profile, 1)}
    protected = {(a, k, b) for a, k, b in edges if k in modes}
    require(all(a != b and (b, k, a) in protected for a, k, b in protected), 'reciprocity')
    legacy = sorted((modes[k], a, b) for a, k, b in protected if a < b)
    result = HEADER.pack(1, get(source, 56), get(source, 32), sha256(source).digest(),
                         len(profile), len(legacy))
    return result + b''.join(MODE.pack(*m) for m in profile) + b''.join(LEGACY.pack(*r) for r in legacy)


@dataclass(frozen=True)
class Event:
    op: int
    tick: int
    actor: int
    pair: tuple = PAIR
    terms: int = 0
    until: int = 0
    interval: int = 0
    basis: int = 0
    x: int = 0
    y: int = 0
    reason: int = 0

    def links(self):
        if self.op >= DECLARE:
            return [self.x] if self.x else []
        refs = {self.interval, self.basis}
        if self.op == OPEN:
            refs.update((self.x, self.y))
        if self.op in (NOTICE, CORRECT):
            refs.add(self.y)
        return sorted(refs - {0})

    def encode(self, index, rev, rejected=False):
        org = self.op >= DECLARE
        links = self.links()
        head = COMMON.pack(index, self.tick, self.actor, 0, 8 if org else 12, len(links), 0)
        if org:
            peer = self.pair[1] if self.actor == self.pair[0] else self.pair[0]
            payload = ORG.pack(self.op, SCOPE, peer if self.op == DECLARE else 0,
                               0, self.basis, 0, self.terms, 0, 0)
        else:
            payload = pack('<I', BODY.size) + BODY.pack(self.op, self.reason, 1, 0, *self.pair,
                self.terms, self.until, self.interval, self.basis, self.x, self.y)
        causes = b''.join(pack('<QB', i, 2) for i in links)
        delta = 2 if self.op in (OPEN, END) else 0
        receipt = RECEIPT.pack(3 if rejected else 1, 4 if rejected else 0, 0, 0, rev, rev + delta, 0, 0)
        return head + payload + causes + receipt


def decode(data, at):
    require(len(data) - at >= 129, 'short record')
    idx, tick, actor, priority, tag, count, life = COMMON.unpack_from(data, at)
    pos = at + COMMON.size
    require(not priority and not life and count <= 3, 'header')
    if tag == 12:
        require(get(data, pos, 'I') == BODY.size and len(data) - at >= 140, 'length')
        op, reason, mode, reserved, lo, hi, *fields = BODY.unpack_from(data, pos + 4)
        require(1 <= op <= 8 and mode == 1 and not reserved, 'tag 12')
        item = Event(op, tick, actor, (lo, hi), *fields, reason)
        pos += 4 + BODY.size
    else:
        require(tag == 8 and count <= 1, 'tag')
        op, scope, peer, target, basis, grant, value, start, end = ORG.unpack_from(data, pos)
        pos += ORG.size
        require(17 <= op <= 20 and scope == SCOPE and not any((target, grant, start, end))
                and len(data) - pos >= 9 * count, 'I3')
        item = Event(op, tick, actor, basis=basis, terms=value, x=get(data, pos) if count else 0)
    end = pos + 9 * count + RECEIPT.size
    require(end <= len(data), 'short receipt')
    return idx, item, end


def personal(save):
    start = len(save) - 4 - get(save, 104) - get(save, 96)
    require(start >= 112 and get(save, 96) >= 48, 'typed')
    block = start + 8 + get(save, start)
    require(block + 40 <= len(save) - 4 and get(save, block, 'I') == 7, 'schema')
    return block, block + 40 + get(save, block + 4, 'I')


def frame(source, save, annex, edges, rev, tail, last, tick, drained):
    block, after = personal(save)
    new = bytearray(save[:after] + annex + save[after:-4])
    pack_into('<I', new, block + 4, get(save, block + 4, 'I') + len(annex))
    pack_into('<Q', new, 96, get(save, 96) + len(annex))
    pack_into('<Q', new, 24, rev)
    pack_into('<Q', new, 64, len(edges))
    new[112:112 + get(save, 64) * 24] = b''.join(pack('<QQQ', *row) for row in sorted(edges))
    core = seal(bytes(new))
    header = bytearray(source[:224])
    pack_into('<I', header, 8, 19)
    pack_into('<Q', header, 24, len(core))
    if drained:
        pack_into('<7Q', header, 32, tick, 0, last, last, tick, last, 0)
        pack_into('<Q', header, 200, last)
    return seal(bytes(header) + core + tail)
