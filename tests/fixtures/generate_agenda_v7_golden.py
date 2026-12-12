"""Encode a v7 proposal and its pending deadline independently of CoreRPG."""
from pathlib import Path
from struct import pack


def with_crc32c(data):
    remaining = 0xFFFFFFFF
    for byte in data:
        remaining ^= byte
        for _ in range(8):
            remaining = (remaining >> 1) ^ (0x82F63B78 if remaining & 1 else 0)
    return data + pack("<I", remaining ^ 0xFFFFFFFF)


core = with_crc32c(b"CRPGSAVE" + pack("<II5Q", 1, 1, 1, 1, 17, 0, 0))
header = b"CRPGTIME" + pack(
    "<4I24Q2I", 7, 1, 3, 1,
    len(core), 0, 1, 1, 2, 0, 1, 2, 0,
    1024, 0, 8, 4096,
    10, 0, 10, 10, 10, 10, 64, 10,
    0, 0, 0,
    1, 0,
)
proposal = pack("<3Q4BB8Q2I3QB", 1, 0, 1, 2, 6, 0, 0,
                1, 0, 0, 0, 1, 0, 1, 9, 0, 2, 0, 12, 7, 15, 0)
expiry = pack("<3Q4BB8Q2I3QB", 2, 9, 1, 0, 6, 1, 0,
              12, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
expiry += pack("<QB", 1, 2)
receipt = pack("<4B4Q", 1, 0, 0, 0, 1, 1, 0, 0)
result = with_crc32c(header + core + expiry + proposal + receipt)
Path(__file__).with_name("agenda-v7-golden.hex").write_text(
    "\n".join(result[i:i + 16].hex(" ") for i in range(0, len(result), 16)) + "\n",
    encoding="ascii",
)
