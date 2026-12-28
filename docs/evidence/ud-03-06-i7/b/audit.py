"""Audit the writer's raw TIME18 files without importing CoreRPG."""
import csv
import hashlib
from pathlib import Path
import struct
import sys

if not __debug__:
    raise RuntimeError("Run without -O")
evidence = Path(sys.argv[1])
files = Path("build/dev/tests/recovery-process")
table = []
for byte in range(256):
    x = byte
    for bit in range(8):
        x = (x >> 1) ^ (0x82f63b78 if x & 1 else 0)
    table.append(x)


def verify_crc(data):
    crc = 0xffffffff
    for byte in data[:-4]:
        crc = (crc >> 8) ^ table[(crc ^ byte) & 255]
    assert crc ^ 0xffffffff == int.from_bytes(data[-4:], "little")


def read(path):
    data = path.read_bytes()
    verify_crc(data)
    assert data[:12] == b"CRPGTIME\x12\0\0\0"
    size, tick, pending, terminal, total = struct.unpack_from("<5Q", data, 24)
    assert pending + terminal == total
    assert len(data) <= 256 * 1024**2
    assert size + 228 <= len(data)
    assert data[224:236] == b"CRPGSAVE\x0c\0\0\0"
    verify_crc(data[224:224 + size])
    event, recipient = struct.unpack_from("<2Q", data, 200)
    assert event <= terminal
    return tick, total, (event, recipient), len(data)


for line in (evidence / "prefixes.sha256").read_text().splitlines():
    digest, path = line.split()
    assert hashlib.sha256((files / path).read_bytes()).hexdigest() == digest

with (evidence / "sweep.csv").open() as stream:
    rows = list(csv.DictReader(stream))
seen = set()
print("scenario prefixes deferred allocation_cuts peak_extra_bytes final_ids final_bytes")
for scenario in range(7):
    base = files / str(scenario)
    n, deferred = map(int, (base / "counts").read_text().split())
    trace = (base / "trace").read_text().splitlines()
    assert len(trace) == n
    assert (evidence / f"trace-{scenario}.txt").read_text().splitlines() == trace
    prior_tick, prior_id, prior_cursor = 0, 0, (0, 0)
    owed = set()
    for i, line in enumerate(trace):
        ordinal, now, last, receipts, event, recipient, length = map(int, line.split())
        tick, total, cursor, size = read(base / str(i))
        assert (i, tick, total, size) == (ordinal, now, last, length)
        assert tick >= prior_tick and total >= prior_id and cursor >= prior_cursor
        prior_tick, prior_id, prior_cursor = tick, total, cursor
        seen.add((str(scenario), str(i)))
        if event:
            assert recipient and (event, recipient) not in owed and event <= last
            key = "ack" + str(len(owed))
            # A measurement of an unfinished trial also schedules its
            # causal opportunity in the same credit transaction (P38).
            measured = scenario == 5 and not owed
            assert read(base / key)[:3] == (tick, total + measured, cursor)
            if measured:
                wake = struct.pack("<3Q4BIIQQQQB", total + 1, tick, recipient,
                                   5, 7, 1, 0, 3, 0, 0, 0, 0, event, 2)
                assert (base / key).read_bytes().count(wake) == 1
            assert (base / key).read_bytes() != (base / str(i)).read_bytes()
            seen.add((str(scenario), key))
            owed.add((event, recipient))
        if i + 1 < n:
            assert int(trace[i + 1].split()[3]) == receipts + bool(event)
    assert len(owed) == deferred
    end, ids, cursor, size = read(base / "control")
    assert end == 51 and cursor >= prior_cursor and ids >= prior_id
    selected = [r for r in rows if int(r["scenario"]) == scenario]
    print(scenario, n, deferred, sum(int(r["cuts"]) for r in selected),
          max(int(r["peak_extra_bytes"]) for r in selected), ids, size)
assert len(rows) == len(seen) and {(r["scenario"], r["prefix"]) for r in rows} == seen
print("PASS", len(rows), "prefixes", sum(int(r["cuts"]) for r in rows), "allocation cuts")
