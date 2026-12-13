"""Independent B3 encoder, using the fixed I2 framing and agenda as inputs."""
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


def vector(name, count=0, upgrade=False):
    a = bytes.fromhex((here.parent/'memory'/(name+'.hex')).read_text())
    size = unpack_from('<Q', a, 24)[0]
    save = a[224:224+size]
    typed, origins = unpack_from('<QQ', save, 96)
    offset = size - 4 - typed - origins
    pos = offset + 8 + unpack_from('<Q', save, offset)[0]
    d = unpack_from('<I', save, pos+4)[0]
    end = pos+40+d
    extension = pack('<I32sH', 1, sha256(b'S').digest(), 1)
    extension += key(b'trust')+key(b'work')+key(b'points')
    extension += pack('<BhhBBhQH', 1, -1000, 1000, 0, 0, -32768, 0, 1)
    extension += key(b'learn')+pack('<IB', 1, 1)
    tail = size-4-origins-25*count
    desc = save[pos+8:end]
    rows = bytearray(save[end+12:tail])
    edges = goals = b''
    if not upgrade:
        desc = desc[:-33]+sha256(b'P').digest()+desc[-1:]
        at = len(rows)-111*count
        people = (1, 2**40+7)
        for j, owner in enumerate(people):
            target = people[1-j]
            events = list(range(j, count, 2))
            if not events:
                continue
            for _ in events:
                rows[at+58:at+66] = pack('<Q', target)
                at += 111
            n = len(events)
            edges += pack('<QQHhQ', owner, target, 1, 3*n, n)
            goals += pack('<QQHhBQQQQBBQ', owner, 1, 1, 8 if n == 1 else -2,
                          n, 5, 0, 1, n, 1, 1, target)
    inc = 16+len(extension)+len(edges)+len(goals)
    out = save[:8]+pack('<I', 8)+save[12:96]+pack('<Q', typed+inc)+save[104:pos]
    out += pack('<II', 3, d+len(extension))+desc+extension+save[end:end+12]
    out += pack('<QII', 2 if upgrade else 0, len(edges)//28, len(goals)//63)
    out = crc(out+rows+edges+goals+save[tail:-4])
    result = crc(a[:8]+pack('<I', 10)+a[12:24]+pack('<Q', size+inc)+a[32:224]+out+a[224+size:-4])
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
