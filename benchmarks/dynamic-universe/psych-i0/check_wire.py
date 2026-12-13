"""Independent LAB0 encoder for the 1k base trace. Never a SAVE golden."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

MASK = 2**64 - 1


def mix(x):
    x = ((x ^ (x >> 30)) * 0xbf58476d1ce4e5b9) & MASK
    x = ((x ^ (x >> 27)) * 0x94d049bb133111eb) & MASK
    return x ^ (x >> 31)


def encode():
    # 520 rounds of 10, 100 (two transactions), 64 plus
    # 34 pairs of single edits and 34 insert/remove pairs for each list.
    revision = 1 + 520 * 4 + 34 * 6
    body = bytearray(struct.pack('<4sIIIQ', b'LAB0', 1, 1000, 1000, revision))
    for owner in range(1, 1001):
        values = [mix(3505 + owner * 32 + j) % 1601 - 800 for j in range(24)]
        body.extend(struct.pack('<Q16h', owner, *values[:16]))
        for j in range(8):
            key = 32 * j + 1 + mix(3505 + owner + j) % 32
            body.extend(struct.pack('<Hh', key, values[16 + j]))
        body.extend(bytes(4))
    return body


def seal(body):
    h = 14695981039346656037
    for b in body:
        h = ((h ^ b) * 1099511628211) & MASK
    return body + struct.pack('<Q', h)


def main(exe, runs):
    expected = next(j for j in map(json.loads, runs.read_text().splitlines()) if j['run'] == 'B-1000-base')
    body = encode()
    digest = hashlib.sha256(seal(body)).hexdigest()
    if digest != expected['sha256']:
        raise ValueError('independent bytes differ')
    print('LAB0 SHA-256', digest)
    cases = [('version', 4, 'I', 2), ('count', 12, 'I', 1001), ('revision', 16, 'Q', 0),
             ('owner', 24, 'Q', 0), ('order', 100, 'Q', 1), ('score', 32, 'h', -1001),
             ('key', 64, 'H', 0), ('edges', 96, 'H', 257), ('episodes', 98, 'H', 257)]
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / 'lab.bin'
        args = [exe, 'B', '1000', 'base', '0', '0', path, 'verify']
        path.write_bytes(seal(body))
        subprocess.run(args, check=True, capture_output=True)
        for label, offset, fmt, value in cases:
            copy = body.copy()
            struct.pack_into('<' + fmt, copy, offset, value)
            path.write_bytes(seal(copy))
            test = subprocess.run(args, capture_output=True, text=True)
            if test.returncode != 1 or 'FAILED cross-process restore' not in test.stderr:
                raise ValueError(label)
            print('rejected', label)


if __name__ == '__main__':
    main(Path(sys.argv[1]).resolve(), Path(sys.argv[2]))
