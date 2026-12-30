"""Read captured parent fixtures as data; no Core runtime dependency."""
from hashlib import sha256
from pathlib import Path
import struct
import sys


def crc32c(data):
    crc = 0xffffffff
    for byte in data:
        crc ^= byte
        for bit in range(8):
            crc = (crc >> 1) ^ (0x82f63b78 if crc & 1 else 0)
    return crc ^ 0xffffffff


fixtures = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("tests/fixtures/development-h02")
paths = sorted(fixtures.glob("*.txt"))
assert len(paths) == 2
for path in paths:
    lines = path.read_text().splitlines()
    source_size, target_size, activation_id, tick, revision, terminals, entities, generation = map(int, lines[0].split())
    members, pending = map(int, lines[1].split())
    assert members == 4 and pending == 1
    i = 2 + members + pending
    assert len(lines) == i + 6
    source, target, prefix, descriptor = map(bytes.fromhex, lines[i:i+4])
    annex, image = map(bytes.fromhex, lines[i+4:i+6])
    assert len(image) == target_size and sha256(image).digest() == target
    assert image[:8] == b"CRPGTIME" and image[8] == (20 if path.stem == "independent" else 19)
    assert crc32c(image[:-4]) == int.from_bytes(image[-4:], "little")
    assert all(len(x) == 32 for x in (source, target, prefix, descriptor))
    assert struct.unpack_from("<IQQ", annex) == (2, activation_id, tick) and annex[20:52] == source
    print(f"{path.name}: PASS TIME{image[8]}, {len(image)} bytes, SHA256={target.hex()}, CRC32C, annex activation ID and tick match source fingerprint")
