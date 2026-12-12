"""Encode a CRPGTIME v5 cancellation and half-delivered audience independently."""
from pathlib import Path
from struct import pack


def with_crc32c(data):
    crc = 0xFFFFFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0x82F63B78 if crc & 1 else 0)
    return data + pack("<I", crc ^ 0xFFFFFFFF)


core = with_crc32c(b"CRPGSAVE" + pack("<II5Q", 1, 1, 2, 2, 17, 0, 0))
header = b"CRPGTIME" + pack(
    "<4I24Q", 5, 1, 2, 1,
    len(core), 7, 0, 2, 2, 7, 1, 1, 0,
    1024, 0, 8, 4096,
    10, 0, 10, 10, 10, 10, 64, 10,
    0, 1, 1,
)
action = pack("<3Q4B4Q", 1, 7, 1, 1, 1, 0, 1, 2, 1, 0, 0)
audience = pack("<BQQIQBB2Q", 0, 0, 0, 0, 0, 2, 0, 1, 2)
cancelled = pack("<4B4Q", 5, 0, 0, 0, 2, 2, 0, 2)
control = pack("<3Q5B5Q", 2, 7, 1, 0, 3, 0, 0, 1, 1, 0, 12, 7, 15)
committed = pack("<4B4Q", 1, 0, 0, 0, 2, 2, 0, 0)
result = with_crc32c(header + core + action + audience + cancelled + control + committed)
Path(__file__).with_name("agenda-v5-golden.hex").write_text(
    "\n".join(result[i:i + 16].hex(" ") for i in range(0, len(result), 16)) + "\n",
    encoding="ascii",
)
