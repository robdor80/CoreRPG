"""Independent inspection of SAVE12/TIME19. No Core calls or generated parsers."""
import csv
import hashlib
from pathlib import Path
import struct
import sys

if not __debug__:
    raise RuntimeError("Run without -O")
root = Path(sys.argv[1])
files = root / 'recovery'
results = root / 'evidence'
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


def records(data, offset, pending, total):
    rows = {}
    choices = []
    for i in range(total):
        start = offset
        key, tick, actor, priority, tag, n, life = struct.unpack_from('<3Q4B', data, offset)
        offset += 28
        assert key not in rows and 1 <= key <= total
        if tag in (10, 11, 12):
            length, = struct.unpack_from('<I', data, offset)
            offset += 4
            if tag == 12:
                assert length == 72 and not priority and not life and i >= pending
                op, reason, mode, zero, low, high, terms, end, interval, base, a, b = struct.unpack_from(
                    '<2BHI8Q', data, offset)
                assert (mode, zero, low, high) == (1, 0, 3, 5)
                assert actor in (low, high) and 1 <= op <= 6 and reason == int(op == 6)
                assert (terms, end > tick) == ((1, True) if op == 1 else (0, False))
                links = sorted(set((interval, base, a, b)) - {0})
                assert len(links) == n and all(ref < key for ref in links)
                assert data[offset+72:offset+72+9*n] == b''.join(struct.pack('<QB', v, 2) for v in links)
                choices.append((key, tick, actor, op, interval, base, a, b))
            offset += length
        elif tag == 9:
            offset += 79 + 41 * data[offset+77] + 24 * data[offset+78]
        elif tag in (2, 6):
            payload = 1
            if tag == 6:
                payload = data[offset+97]
                offset += 98
            if payload == 1:
                offset += 91 + sum(data[offset+89:offset+91])
            elif payload == 2:
                offset += 15 + 24 * data[offset+13] + 25 * data[offset+14]
            else:
                assert not payload
        else:
            offset += {3: 41, 4: 101, 5: 33, 7: 32, 8: 65}[tag]
        offset += 9 * n
        if life:
            offset += 31 + 8 * data[offset+29]
        request = data[start:offset]
        receipt = b''
        if i >= pending:
            receipt = data[offset:offset+36]
            offset += 36
            if tag == 12:
                status, before, after, roll, intervention = struct.unpack('<I4Q', receipt)
                assert status == 1 and not roll and not intervention and after-before == 2*(op in (5, 6))
        rows[key] = (request, receipt)
    assert offset == len(data)-4
    return rows, choices


def check_actions(choices, scenario):
    wanted = {0: '1225', 1: '123', 7: '122561225', 8: '12256', 9: '12', 10: '14'}.get(scenario, '')
    ops = ''.join(str(v[3]) for v in choices)
    assert wanted.startswith(ops)
    active = previous = proposal = 0
    votes = {}
    for key, tick, actor, op, interval, base, a, b in choices:
        if op == 1:
            assert not active and previous == base and actor == 5
            votes = {}
            proposal = key
        elif op in (2, 3):
            assert base == proposal and actor not in votes
            votes[actor] = key
        elif op == 4:
            assert actor == 5 and base == proposal
        elif op == 5:
            assert not active and base == proposal and actor == 5
            assert votes == {3: a, 5: b}
            active = key
        else:
            assert op == 6 and actor == 3 and active and interval == active
            previous, active = key, 0
    return ops, wanted, bool(active)


def read(path, scenario, last):
    data = path.read_bytes()
    verify_crc(data)
    assert data[:12] == b'CRPGTIME\x13\0\0\0'
    size, tick, pending, terminal, total = struct.unpack_from('<5Q', data, 24)
    assert pending + terminal == total and size+228 <= len(data) <= 256 * 1024**2
    assert data[224:236] == b'CRPGSAVE\x0c\0\0\0'
    verify_crc(data[224:224+size])
    event, recipient = struct.unpack_from('<2Q', data, 200)
    anchors, = struct.unpack_from('<I', data, 220)
    assert event <= terminal
    current, choices = records(data, 224 + size + 136*anchors, pending, total)
    for k, (request, receipt) in last.items():
        assert current[k][0] == request and (not receipt or current[k][1] == receipt)
    last.update(current)
    ops, wanted, active = check_actions(choices, scenario)
    edges, = struct.unpack_from('<Q', data, 288)
    if scenario in (0, 1, 7, 8, 9, 10):
        assert edges == 2 * active
    if path.name == 'control':
        assert not pending and ops == wanted
    return tick, total, (event, recipient), len(data)


def audit(scenario):
    base = files / str(scenario)
    n, deferred = map(int, (base / 'counts').read_text().split())
    trace = (base / 'trace').read_text().splitlines()
    assert len(trace) == n
    last, owed = {}, set()
    prior = 0, 0, (0, 0)
    for i, line in enumerate(trace):
        ordinal, now, last_id, receipts, event, recipient, length = map(int, line.split())
        tick, total, cursor, size = read(base / str(i), scenario, last)
        assert (i, tick, total, size) == (ordinal, now, last_id, length)
        assert tick >= prior[0] and total >= prior[1] and cursor >= prior[2]
        prior = tick, total, cursor
        seen.add((str(scenario), str(i)))
        if event:
            assert recipient and (event, recipient) not in owed and event <= last_id
            key = 'ack' + str(len(owed))
            measured = scenario == 5 and not owed
            assert read(base / key, scenario, last)[:3] == (tick, total + measured, cursor)
            assert (base / key).read_bytes() != (base / str(i)).read_bytes()
            seen.add((str(scenario), key))
            owed.add((event, recipient))
        if i + 1 < n:
            assert int(trace[i + 1].split()[3]) == receipts + bool(event)
    assert len(owed) == deferred
    end, ids, cursor, size = read(base / 'control', scenario, last)
    assert end == {7: 98, 8: 182}.get(scenario, 51) and cursor >= prior[2] and ids >= prior[1]
    print(scenario, n, deferred, ids, size)


seen = set()
print('scenario prefixes deferred final_ids final_bytes')
for run in range(11):
    audit(run)
print('PASS CRC32C, IDs, retained receipts, references, votes, intervals, credits and ACK', len(seen))
with (root/'h1.csv').open() as source, (results/'writer.csv').open() as output:
    expected = {r['frame']: r for r in csv.DictReader(source)}
    rows = list(csv.DictReader(output))
    assert len({r['frame'] for r in rows}) == len(rows) == len(expected) == 33
    for r in rows:
        for key, value in r.items():
            assert expected[r['frame']][key] == value, (r['frame'], key, value, expected[r['frame']][key])
print('PASS H1 writer, charges and work')
with (results/'faults.csv').open() as f:
    faults = [row for row in csv.reader(f) if row[0] == 'prefix']
assert len(faults) == len(seen) and {(r[1], r[2]) for r in faults} == seen
assert all(int(r[-1]) == 8 for r in faults)
print('PASS allocation cuts', sum(int(r[3]) for r in faults), 'publication cases', len(faults)*8)
