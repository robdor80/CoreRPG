"""Independent wire golden for one enrolled device, two issued IDs, and tick 42."""
from pathlib import Path
from struct import pack


def key(text):
    raw = text.encode("ascii")
    return pack("<I", len(raw)) + raw


def checksum(data):
    # Reflected CRC32C over the complete record before its checksum.
    crc = 0xFFFFFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0x82F63B78 if crc & 1 else 0)
    return data + pack("<I", crc ^ 0xFFFFFFFF)


def fnv(data):
    value = 14695981039346656037
    for byte in data:
        value = ((value ^ byte) * 1099511628211) & ((1 << 64) - 1)
    return value


descriptor = (key("corerpg.typed.schema") + pack("<I", 1) + key("test.golden") +
              pack("<II", 1, 1) + key("device") + pack("<I", 1) + key("powered") +
              bytes((1, 1, 0, 0, 1)) + pack("<I", 0))
entity = pack("<QHB", 1, 0, 1)
property_value = pack("<QHBB", 1, 0, 1, 1)
profile = (b"\x42" + bytes(15) + pack("<QIQIII", 7, 1, fnv(descriptor), len(descriptor), 1, 1)
           + descriptor + entity + property_value)
save = checksum(b"CRPGSAVE" + pack("<II", 4, 1) + pack("<11Q", 2, 3, 42, *([0] * 7), len(profile)) + profile)
archive = checksum(b"CRPGTIME" + pack("<IQQQQ", 2, len(save), 42, 0, 1) + save)
lines = [", ".join(f"0x{byte:02x}" for byte in archive[i:i+12]) + "," for i in range(0, len(archive), 12)]
golden = ('#pragma once\n#include <array>\n#include <cstdint>\n\n'
          '// Generated independently by typed_v4_golden.py.\n'
          f'inline constexpr std::array<std::uint8_t, {len(archive)}> golden_v4{{\n'
          + "\n".join("    " + line for line in lines) + "\n};\n")
Path(__file__).with_suffix(".hpp").write_text(golden, encoding="ascii", newline="\n")
