"""Verify both authentic source and target bytes captured from REV-05.

No Core import; the seal metadata is captured custody, not an external signature.
"""
from hashlib import sha256
from pathlib import Path
import struct
import sys


def crc32c(data):
    crc = 0xffffffff
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0x82f63b78 if crc & 1 else 0)
    return crc ^ 0xffffffff


fixtures = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("tests/fixtures/development-h02-r1")
paths = sorted(fixtures.glob("*.txt"))
assert len(paths) == 2
for path in paths:
    lines = path.read_text().splitlines()
    source_size, target_size, activation_id, tick, revision, terminals, entities, generation = map(int, lines[0].split())
    members, pending = map(int, lines[1].split())
    assert (activation_id, tick, revision, terminals, entities, generation) == (4, 0, 24, 0, 23, 1)
    assert (members, pending) == (4, 4)
    assert [tuple(map(int, x.split())) for x in lines[2:6]] == [(1, 1), (2, 1), (4, 1), (5, 1)]
    assert list(map(int, lines[6:10])) == [1, 2, 3, 4]
    i = 2 + members + pending
    assert len(lines) == i + 7
    source_hash, target_hash, prefix, descriptor = map(bytes.fromhex, lines[i:i+4])
    annex, target, source = map(bytes.fromhex, lines[i+4:i+7])
    assert len(source) == source_size and sha256(source).digest() == source_hash
    assert len(target) == target_size and sha256(target).digest() == target_hash
    for image in (source, target):
        assert image[:8] == b"CRPGTIME"
        assert crc32c(image[:-4]) == int.from_bytes(image[-4:], "little")
    assert target[8] == (20 if path.stem == "independent" else 19)
    assert all(len(x) == 32 for x in (source_hash, target_hash, prefix, descriptor))
    assert struct.unpack_from("<IQQ", annex) == (2, activation_id, tick) and annex[20:52] == source_hash
    print(f"{path.name}: PASS source TIME{source[8]} {source_size} bytes SHA256={source_hash.hex()}, "
          f"target TIME{target[8]} {target_size} bytes SHA256={target_hash.hex()}, "
          "both CRC32C, captured seal IDs and source fingerprint")
