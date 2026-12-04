"""Generate the v4 fixture without CoreRPG or its CRC table."""
from pathlib import Path
from struct import pack


def with_crc32c(payload):
    remainder = 0xFFFFFFFF
    for byte in payload:
        remainder ^= byte
        for _ in range(8):
            remainder = (remainder >> 1) ^ (0x82F63B78 if remainder & 1 else 0)
    return payload + pack("<I", remainder ^ 0xFFFFFFFF)


def remove_containment(identity, tick, cause=None):
    request = pack("<3Q4B4Q", identity, tick, 1, 1, 1, int(cause is not None), 0, 2, 1, 0, 0)
    return request if cause is None else request + pack("<QB", cause, 2)


core = with_crc32c(b"CRPGSAVE" + pack("<II5Q", 1, 1, 1, 1, 17, 0, 0))
pending = remove_containment(2, 7, cause=1)
terminal = remove_containment(1, 7)
receipt = pack("<4B3Q", 2, 0, 0, 0, 1, 1, 0)
header = b"CRPGTIME" + pack(
    "<4I21Q", 4, 3, 1, 1,
    len(core), 7, 1, 1, 2, 7, 1, 1, 10,
    1024, 0, 8, 4096,
    10, 0, 10, 10, 10, 10, 64, 10,
)
result = with_crc32c(header + core + pending + terminal + receipt)
Path(__file__).with_name("agenda-v4-golden.hex").write_text(
    "\n".join(" ".join(f"{byte:02x}" for byte in result[i:i+16]) for i in range(0, len(result), 16)) + "\n",
    encoding="ascii",
)
digest = 14695981039346656037
for byte in terminal:
    digest = ((digest ^ byte) * 1099511628211) % (1 << 64)
print(f"bytes={len(result)} request_fingerprint={digest:#018x}")
