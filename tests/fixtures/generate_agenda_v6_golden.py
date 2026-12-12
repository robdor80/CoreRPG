"""Encode a v6 checkpoint between two threshold crossings at tick 2."""
from pathlib import Path
from struct import pack


def with_crc32c(data):
    remaining = 0xFFFFFFFF
    for byte in data:
        remaining ^= byte
        for _ in range(8):
            remaining = (remaining >> 1) ^ (0x82F63B78 if remaining & 1 else 0)
    return data + pack("<I", remaining ^ 0xFFFFFFFF)


def ordered(value):
    return value + (1 << 63)


core = with_crc32c(b"CRPGSAVE" + pack("<II5Q", 1, 1, 1, 1, 17, 0, 0))
header = b"CRPGTIME" + pack(
    "<4I24Q2I", 6, 3, 3, 1,
    len(core), 2, 0, 1, 1, 2, 1, 3, 4,
    1024, 0, 8, 4096,
    10, 0, 10, 10, 10, 10, 64, 10,
    0, 0, 0,
    1, 1,
)
anchor = pack(
    "<QI5Q4B10Q",
    1, 1, 0, ordered(0), ordered(10), ordered(0), ordered(100),
    1, 1, 2, 1,
    ordered(11), ordered(13), ordered(0), ordered(0),
    5, 0, 0, 0, 1, 0,
)
crossing = pack("<3Q4B2I3QB", 1, 2, 1, 3, 5, 0, 0, 0, 1, 1, ordered(11), ordered(20), 1)
receipt = pack("<4B4Q", 1, 0, 0, 0, 1, 1, 0, 0)
result = with_crc32c(header + core + anchor + crossing + receipt)
Path(__file__).with_name("agenda-v6-golden.hex").write_text(
    "\n".join(result[i:i + 16].hex(" ") for i in range(0, len(result), 16)) + "\n",
    encoding="ascii",
)
