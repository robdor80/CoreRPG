"""Construct SAVE9/TIME11 without Core, starting from immutable B3 vectors."""
from hashlib import sha256
from pathlib import Path
from struct import pack, unpack_from

here = Path(__file__).parent
manifest = []


def crc(buf):
    n = 0xffffffff
    for b in buf:
        n ^= b
        for _ in range(8):
            n = (n >> 1) ^ (0x82f63b78 if n & 1 else 0)
    return buf + pack('<I', ~n & 0xffffffff)


def key(text):
    raw = b'test.pack:' + text
    return bytes([len(raw)]) + raw


def descriptor():
    out = pack('<I32sB', 1, sha256(b'F').digest(), 1)
    out += key(b'field') + pack('<IHI', 1, 1, 91)
    out += key(b'fatigue') + key(b'points') + bytes([1, 4])
    for name, high, value, rate, limit in (
            (b'deficit', 1000, 100, 1, 10), (b'impairment', 500, 0, 0, 10),
            (b'restriction', 500, 0, 0, 0), (b'strain', 1000, 0, 0, 12)):
        out += key(name) + key(b'points') + pack('<B5i', 1, 0, high, value, rate, limit)
    out += bytes([2])
    out += key(b'attention') + pack('<10h', 5, 5000, 100, 0, 0, 0, -1, 0, -1, 10)
    out += key(b'manual') + pack('<10h', 5, 5000, 100, -1, -2, -4, 0, 0, 0, 10)
    return out


def vector(name, count=0, upgrade=False):
    a = bytes.fromhex((here.parent/'social'/(name+'.hex')).read_text())
    size = unpack_from('<Q', a, 24)[0]
    save = a[224:224+size]
    typed, origins = unpack_from('<QQ', save, 96)
    offset = size - 4 - typed - origins
    pos = offset + 8 + unpack_from('<Q', save, offset)[0]
    d = unpack_from('<I', save, pos+4)[0]
    end = pos+40+d
    tail = size-4-origins-25*count
    extension = descriptor()
    bodies = b''
    owners = 0 if upgrade else min(count, 2)
    for owner in (1, 2**40+7)[:owners]:
        meal = count == 4 and owner != 1
        bodies += pack('<QBQQ', owner, 1, 1, 6 if meal else 5)
        bodies += pack('<iiQ', 61 if meal else 100, 1, 2 if meal else 1)
        bodies += pack('<iiQ', 0, 0, 1)*2
        bodies += pack('<iiQ', 10, -2, 2) if meal else pack('<iiQ', 0, 0, 1)
    inc = 12+len(extension)+len(bodies)
    out = save[:8]+pack('<I', 9)+save[12:96]+pack('<Q', typed+inc)+save[104:pos]
    out += pack('<II', 4, d+len(extension))+save[pos+8:end]+extension+save[end:end+28]
    out += pack('<QI', 2 if upgrade else 0, owners)
    out = crc(out+save[end+28:tail]+bodies+save[tail:-4])
    result = crc(a[:8]+pack('<I', 11)+a[12:24]+pack('<Q', size+inc)+a[32:224]+out+a[224+size:-4])
    if upgrade:
        name = 'upgrade'
    manifest.append(f'{sha256(result).hexdigest()} {len(result)} {name}')
    (here/(name+'.hex')).write_text(''.join(result[i:i+24].hex()+'\n'
                                        for i in range(0, len(result), 24)), encoding='ascii', newline='\n')


for case in ('empty', 'queued', 'before', 'origins'):
    vector(case)
vector('deferred', 1)
vector('ack', 1)
vector('enrolled', 2)
vector('rich', 4)
vector('rich', 4, True)
(here/'sha256.txt').write_text('\n'.join(manifest)+'\n', encoding='ascii', newline='\n')
