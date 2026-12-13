"""Transform independently authored I1 vectors using the I2 wire grammar only."""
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


def episode(owner, event):
    data = pack('<QQB', owner, event, 1)
    data += pack('<QHHBiQQ', 90, 1, 1, 1, 0, 0, 0)
    data += pack('<6Q', owner, 0, 0, event+4, event+4, 0)
    data += pack('<Hh9B', event, -3, 1, 1, 50, 7, 42, 1, 1, 3, 42)
    assert len(data) == 111
    return data


def vector(name, count=0, upgrade=False):
    a = bytes.fromhex((here.parent/'psychology'/(name+'.hex')).read_text())
    size = unpack_from('<Q', a, 24)[0]
    save = a[224:224+size]
    typed, origins = unpack_from('<QQ', save, 96)
    offset = size - 4 - typed - origins
    pos = offset + 8 + unpack_from('<Q', save, offset)[0]
    d = unpack_from('<I', save, pos+4)[0]
    end = pos+40+d
    extension = pack('<I32sB', 1, sha256(b'M').digest(), 1)
    entries = b'' if upgrade else b''.join(episode(owner, i//2+1)
                  for j, owner in enumerate((1, 2**40+7)) for i in range(j, count, 2))
    inc = 12 + len(extension) + len(entries)
    tail = size-4-origins-25*count
    out = save[:8]+pack('<I', 7)+save[12:96]+pack('<Q', typed+inc)+save[104:pos]
    out += pack('<II', 2, d+len(extension))+save[pos+8:end]+extension
    out += pack('<QI', 2 if upgrade else 0, len(entries)//111)
    out = crc(out+save[end:tail]+entries+save[tail:-4])
    result = crc(a[:8]+pack('<I', 9)+a[12:24]+pack('<Q', size+inc)+a[32:224]+out+a[224+size:-4])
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
