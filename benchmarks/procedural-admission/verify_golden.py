#!/usr/bin/env python3
"""Reproduce the ratified I3 bytes with Python stdlib and compare a Core archive."""

import argparse
import hashlib
import struct
from pathlib import Path


def u8(value):
    return struct.pack("<B", value)


def u16(value):
    return struct.pack("<H", value)


def u32(value):
    return struct.pack("<I", value)


def u64(value):
    return struct.pack("<Q", value)


def text(value):
    ascii_bytes = value.encode("ascii")
    return u32(len(ascii_bytes)) + ascii_bytes


def key(parts):
    return b"".join(map(text, parts))


def crc32c(data):
    crc = 0xFFFFFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0x82F63B78 if crc & 1 else 0)
    return crc ^ 0xFFFFFFFF


def checksum(data):
    return data + u32(crc32c(data))


def recipe(name, fingerprint, dependencies):
    return (text(name) + u32(1) + bytes([fingerprint]) * 32 + u32(len(dependencies))
            + b"".join(text(d) + u32(1) for d in dependencies))


def record(parts, entity, ordinal, payload):
    return key(parts) + u64(entity) + u32(ordinal) + u32(len(payload)) + payload


def golden():
    group_key = ("test.pack", "region/a", "group", "reserve/1")
    person_a = ("test.pack", "region/a", "person", "npc/0001")
    person_b = ("test.pack", "region/a", "person", "npc/0002")
    group_ref = u8(1) + key(group_key)
    origin_magic = b"CRPG-PROC-ORIGIN-V2\0"
    group = (origin_magic + u8(1) + text("test.pack:outpost") + text("site") + u8(1)
             + u32(0) + u8(0) + u32(0) + u8(1) + u64(50))
    person = (origin_magic + u8(2) + text("test.pack:resident") + text("person") + u8(1)
              + u32(2) + text("enabled") + bytes([1, 1, 1]) + text("home") + bytes([1, 6])
              + group_ref + text("site") + u8(1) + group_ref + u32(0) + u8(2) + group_ref)
    cap = b"CRPG-PROC-CAP-V1\0" + u32(1) + u32(0)
    recipes = recipe("test.pack:person", 0x11, ["test.pack:site"]) + recipe("test.pack:site", 0x22, [])
    section = (b"CRPG-PROC-STATE-V2\0" + u32(2) + u64(7) + u32(1) + u32(len(cap)) + cap
               + bytes([0x33]) * 32 + u32(2) + recipes + u32(3)
               + record(group_key, 1, 1, group) + record(person_a, 2, 0, person) + record(person_b, 3, 0, person))
    schema = (text("corerpg.typed.schema") + u32(1) + text("test.pack") + u32(1) + u32(2)
              + text("person") + u32(2) + text("enabled") + bytes([1, 0, 0, 0, 1])
              + text("home") + bytes([1, 0, 0, 0, 6]) + text("site") + text("site") + u32(0) + u32(0))
    fingerprint = 14695981039346656037
    for byte in schema:
        fingerprint = ((fingerprint ^ byte) * 1099511628211) & ((1 << 64) - 1)
    if len(schema) != 116 or fingerprint != 4992755944529447187:
        raise ValueError("schema fingerprint")

    def enrollment(entity, ordinal):
        return u64(entity) + u16(ordinal) + u8(1)

    def properties(entity):
        return u64(entity) + u16(0) + bytes([1, 1]) + u64(entity) + u16(1) + u8(6) + u64(1)

    typed = (u8(1) + bytes(15) + u64(8) + u32(1) + u64(fingerprint) + u32(len(schema)) + u32(3) + u32(4)
             + schema + enrollment(1, 1) + enrollment(2, 0) + enrollment(3, 0)
             + properties(2) + properties(3))
    header = b"CRPGSAVE" + u32(5) + u32(1) + struct.pack("<10Q", 3, 10, 42, 2, 0, 3, 0, 1, 2, 0)
    links = struct.pack("<4Q", 2, 1, 3, 1)
    bindings = (u64(1) + text("test.pack:outpost") + u64(2) + text("test.pack:resident")
                + u64(3) + text("test.pack:resident"))
    population = struct.pack("<7Q", 1, 50, 48, 2, 1, 3, 1)
    save = checksum(header + u64(len(typed)) + u64(len(section)) + links + bindings + population + typed + section)
    archive = checksum(b"CRPGTIME" + u32(3) + struct.pack("<4Q", len(save), 0, 0, 1) + save)
    return group, person, section, typed, save, archive


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path, help="binary produced by corerpg_procedural_reserves_process write")
    args = parser.parse_args()
    vectors = golden()
    expected = (
        ("group", 69, "66fc1d652063d85580462b6429bd439b000ebfc17fd16530a71c9dfa4e801b15"),
        ("person", 240, "97471d96dee1f2ba936723549caa9ea117256ce385803a7fdad30c7e334347c5"),
        ("section", 982, "0c8d0509b3118babf9158a080a51f2929705b5d9a7bf680edbc98c071b57342f"),
        ("typed", 259, "5f96fea8069e493c0d4e44085cfb51f39ddce16802dc6860cccea605ad3bf591"),
        ("save", 1534, "68835445c662e7930c4d47326ffbf4cc56469deb66e070e57ee36d1e6460bc93"),
        ("archive", 1582, "62e7ee2dea20d6b8dc537d68b7e1aebdee1945051c38022bb3959b5bf235afd1"),
    )
    for data, (name, size, digest) in zip(vectors, expected, strict=True):
        if (len(data), hashlib.sha256(data).hexdigest()) != (size, digest):
            raise ValueError(f"{name}: mismatch with ratified vector")
        print(name, size, digest)
    if (vectors[-2][-4:].hex(), vectors[-1][-4:].hex()) != ("c7ed090e", "f7abb425"):
        raise ValueError("CRC mismatch")
    if args.archive.read_bytes() != vectors[-1]:
        raise ValueError("Core archive differs from the independent golden")
    print("CRC32C c7ed090e f7abb425")
    print("Core archive matches independent bytes")


if __name__ == "__main__":
    main()
