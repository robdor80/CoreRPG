"""C01-A, SAVE and agenda specs only. Does not read Core output."""
from hashlib import sha256
from pathlib import Path
from struct import pack

folder = Path(__file__).parent
manifest = []
campaign = b'\x01' + bytes(15)
lineage = b'\x09' + bytes(15)
far = 2**40 + 7


def crc(data):
    state = 0xffffffff
    for b in data:
        state ^= b
        for _ in range(8):
            state = (state >> 1) ^ (0x82f63b78 if state & 1 else 0)
    return data + pack('<I', state ^ 0xffffffff)


def emit(name, data):
    manifest.append(f'{sha256(data).hexdigest()} {len(data)} {name}')
    (folder / (name + '.hex')).write_text(
        ''.join(data[i:i+24].hex() + '\n' for i in range(0, len(data), 24)), encoding='ascii', newline='\n')


def key(s):
    return pack('<I', len(s)) + s.encode('ascii')


def k(s):
    return bytes([len(s)]) + s.encode('ascii')


def descriptor():
    d = sha256(b'market').digest() + k('test.pack:policy') + pack('<I', 1)
    d += sha256(b'harvest').digest() + pack('<HQQH', 2, 1, 2, 1)
    d += k('test.pack:grower') + pack('<I', 1) + k('person') + pack('<H', 11)
    for i, storage in enumerate([2, 1, 1, 1, 1, 2, 2, 3, 3, 4, 1], 1):
        d += k(f'test.pack:d{i:02}') + bytes([min(10, i), storage]) + k('test.pack:points')
        d += pack('<BhhBQ', i % 4, -1000, 1000, i == 1, 7 if i == 10 else 0)
    return d + pack('<H', 3) + k('test.pack:fruit') + k('test.pack:grain') + k('test.pack:herbs')


def typed(ids, completed):
    schema = key('corerpg.typed.schema') + pack('<I', 1) + key('test.pack') + pack('<II', 1, 1)
    schema += key('person') + pack('<I', 1) + key('stock') + bytes([1, 1, 0, 0, 3])
    schema += pack('<QQ', 0, 2**64 - 1) + key('unit') + pack('<I', 0)
    fnv = 14695981039346656037
    for b in schema:
        fnv = ((fnv ^ b) * 1099511628211) % (2**64)
    t = campaign + pack('<QIQIII', 8, 1, fnv, len(schema), 2, 2) + schema
    t += b''.join(pack('<QHB', id_, 0, 1) for id_ in ids)
    return t + b''.join(pack('<QHBQ', id_, 0, 3, 100 + (completed if i else -completed))
                        for i, id_ in enumerate(ids))


def origins():
    caps = b'CRPG-PROC-CAP-V1\0' + pack('<II', 1, 0)
    out = b'CRPG-PROC-STATE-V1\0' + pack('<IQII', 1, 7, 1, len(caps)) + caps
    out += b'\x33'*32 + pack('<I', 1) + key('test.pack:person') + pack('<I', 1) + b'\x11'*32 + pack('<II', 0, 2)
    payload = b'CRPG-PROC-ORIGIN-V1\0\x02' + key('test.pack:resident') + key('person')
    payload += pack('<BI', 1, 1) + key('stock') + pack('<BBQ', 1, 3, 100) + key('unit') + bytes(5)
    for i in (1, 2):
        out += key('test.pack') + key('valley') + key('person') + key(f'p{i}')
        out += pack('<QII', i, 0, len(payload)) + payload
    return out


def row(owner, changed):
    out = pack('<QQ3H', owner, 1, 1, 10 if changed else 9, 2)
    for i in range(1, 10):
        value = 0 if i == 1 else i
        if changed and i == 1:
            out += pack('<HBhhQ', i, 2, 0, 3, 2)
        elif i >= 8:
            out += pack('<HBhQ', i, 3, 12 if changed and i == 8 else value, 2 if changed and i == 8 else 0)
        else:
            out += pack('<HBh', i, 1, value)
    if changed:
        out += pack('<HBhQQ', 10, 4, 20, 2, 13)
    return out + pack('<HhQHhQ', 1, -6 if changed else -8, 2 if changed else 0, 2, 0, 0)


def request(i):
    out = pack('<3Q4B', i, i+4, 1, 2, 2, i-1, 1)
    out += campaign + pack('<9Q3B', 12, 7, 15, i, 0, 1, far, 0, 1, 0, 5, 5) + b'stockstock'
    if i == 2:
        out += pack('<QB', 1, 1)
    return out + pack('<BQQIQBBQQ', 1, 40, 0, 0, 0, 2, 0, 1, far)


def archive(name, version=8, terminal=0, queue=0, count=0, cursor=(0, 0), proc=False, legacy=False):
    ids = (1, 2 if proc else far)
    origin = origins() if proc else b''
    definitions = b''.join(pack('<Q', i)+key('test.pack:resident') for i in ids) if proc else b''
    initial = 5 if proc else far+1
    core = typed(ids, terminal)
    if version == 8:
        d = descriptor()
        block = pack('<HHIII16sQ', 1, 0, len(d), min(count, 2), count, lineage, 2 if legacy else 0) + d
        block += b''.join(row(id_, count >= 3 + j) for j, id_ in enumerate(ids[:count]))
        for j in range(count):
            block += pack('<3QB', j//2+1, ids[j % 2], initial+1+j+j//2, 1)
        core = pack('<Q', len(core)) + core + block
    fmt = 6 if version == 8 else 5 if proc else 4
    save = b'CRPGSAVE' + pack('<II11Q', fmt, 1, ids[1], initial+terminal+count, 42,
                              0, 0, 2 if proc else 0, 0, 0, 0, 0, len(core))
    save += pack('<Q', len(origin)) if fmt >= 5 else b''
    save = crc(save + definitions + core + origin)
    now = terminal+4 if terminal else 0
    time = b'CRPGTIME' + pack('<4I24Q2I', version, 1, 3, 1, len(save), now, queue, terminal, queue+terminal,
                              now, terminal, 2 if terminal else 0, 0, 2**24, 4096, 65536, 2**26,
                              *([10**6]*6), 4096, 10**6, 0, *cursor, 1, 0)
    payload = request(terminal+1) if queue else b''
    for i in range(1, terminal+1):
        prior = initial + 3*(i-1)
        payload += request(i) + pack('<4B4Q', 1, 0, 0, 0, prior, prior+1, 0, 0)
    emit(name, crc(time + save + payload))


archive('source', 7)
archive('empty')
archive('source_origins', 7, proc=True)
archive('origins', proc=True)
archive('source_legacy', 7, 1, 1, cursor=(0, 1))
archive('legacy', 8, 1, 1, cursor=(0, 1), legacy=True)
archive('queued', queue=1)
archive('before', terminal=1)
archive('deferred', terminal=1, count=1)
archive('ack', terminal=1, count=1, cursor=(0, 1))
archive('enrolled', terminal=1, count=2, cursor=(1, 0))
archive('rich', terminal=2, count=4, cursor=(2, 0))
(folder/'sha256.txt').write_text('\n'.join(manifest)+'\n', encoding='ascii', newline='\n')
