"""Read-only second implementation. No imports from the protocol bench."""
import csv
from hashlib import sha256
from pathlib import Path
import sys

if not __debug__:
    raise RuntimeError('assertions required')
path = Path(sys.argv[1])


def number(data, at, n=8):
    assert 0 <= at <= len(data) - n
    return int.from_bytes(data[at:at+n], 'little')


def word(n, width=8):
    return n.to_bytes(width, 'little')


# Each step specifies life state, surviving edges, pending offers, confirmations,
# active seat, last work debit, tag-13 source serial (or specific document).
AB = ((1, 2),)
TRIPLE = AB + ((1, 4), (2, 5))
FULL = ('1111', TRIPLE, 3, 2, 0, 1, None)
ALIVE = ('1111', AB, 0, 0, 0, 0, None)
PENDING = ('1111', AB, 0, 1, 0, 0, None)
PAUSED = ('2111', AB, 0, 1, 0, 2, 103)
DEAD = ('3111', (), 0, 0, 0, 7, 101)
SEAT = ('1111', AB, 0, 0, 6, 0, None)
WIDOWED = ('3111', (), 0, 0, 6, 5, 101)
plan = {
    'legacy': ('live', [ALIVE, ('3111', (), 0, 0, 0, 5, 101)]),
    'unlinked': ('unlinked', [('1111', (), 0, 0, 6, 0, None), ('3111', (), 0, 0, 6, 2, 101)]),
    'pending': ('pending', [PENDING, DEAD]),
    'reversible': ('pending', [PENDING, PAUSED, ('1111', AB, 0, 1, 0, 2, 104), DEAD]),
    'inactive': ('pending', [PAUSED, DEAD]),
    'voluntary': ('live', [('1111', (), 0, 0, 0, 3, 'end'), ('3111', (), 0, 0, 0, 2, 101)]),
    'historical': ('registered', [SEAT, WIDOWED, ('3111', (), 0, 0, 6, 1, 'old'),
                                  ('3111', (), 0, 0, 6, 1, 'qualify')]),
    'registered': ('free', [('1111', AB, 0, 0, 11, 1, None), ('3111', (), 0, 0, 11, 5, 101),
                            ('3111', (), 0, 0, 11, 1, 'new'), ('3111', (), 0, 0, 0, 1, 'close')]),
    'admin': ('registered', [SEAT, WIDOWED, ('3111', (), 0, 0, 0, 1, 'admin')]),
    'multi': ('pending', [FULL, ('3311', (), 1, 0, 0, 22, 102)]),
    'single': ('pending', [FULL, ('3111', ((2, 5),), 2, 0, 0, 15, 101)]),
    'all': ('pending', [FULL, ('3333', (), 0, 0, 0, 27, 107)]),
    'other': ('live', [ALIVE, ('1131', AB, 0, 0, 0, 2, 106)]),
}
# tick, kind, target, subjects, exact bytes
facts = {101: (15, 1, 3, [1], 108), 102: (15, 1, 3, [1, 2], 116),
         103: (6, 2, 2, [1], 108), 104: (7, 3, 1, [1], 108),
         106: (15, 1, 3, [4], 108), 107: (15, 1, 3, [1, 2, 4, 5], 132)}
with (path/'h1.csv').open() as f:
    rows = list(csv.DictReader(f))
table = {r['frame']: r for r in rows}
assert len(rows) == len(table) == sum(len(v) for _, v in plan.values())

for case, (origin, steps) in plan.items():
    source = (path/origin).read_bytes()
    tail = source[224+number(source, 24):-4]
    cut, rev = number(source, 56), number(source, 248)
    heritage = number(source, 288) // 2
    tick = number(source, 32)
    previous = AB if heritage else ()
    # Independent byte counts of the ordinary setups preceding the experiment.
    if case in ('all', 'multi', 'single'):
        cut, rev, tick, previous = 25, 30, 10, TRIPLE
    elif case == 'registered':
        cut, rev, tick, previous = 11, 26, 14, AB
    for step, (status, pairs, offers, grants, seat, work, event) in enumerate(steps):
        name = f'{case}-{step}'
        data = (path/'frames'/name).read_bytes()
        row = table[name]
        sz = number(data, 24)
        new_tail = data[224+sz:-4]
        assert new_tail.startswith(tail)
        record = new_tail[len(tail):]
        if event is None:
            assert len(new_tail) == (3576 if pairs == TRIPLE else 1537 if case == 'registered' else len(tail))
        else:
            cut += 1
            before = rev
            assert number(record, 0) == cut
            if event in facts:
                tick, reason, target, people, size = facts[event]
                rev += len(people) + 2 * (len(previous) - len(pairs))
                prefix = word(cut) + word(tick) + word(7) + bytes.fromhex('000d0000')
                payload = word(size-68, 4) + bytes([1, reason, target, 0]) + word(len(people), 4)
                payload += word(41) + word(900) + word(event) + b''.join(map(word, people))
                assert len(record) == size and record[:-36] == prefix + payload
            elif event == 'end':
                rev += 2
                tick = 6
                assert len(record) == 140 and record[32:34] == b'\x06\x01' and number(record, 16) == 1
            elif event in ('old', 'new', 'qualify'):
                tick = 26 if event == 'qualify' else 23
                op, reason, actor, interval, basis, link = {
                    'old': (7, 5, 7, 0, 7, 6), 'new': (7, 5, 7, 7, 12, 11),
                    'qualify': (8, 3, 5, 0, 8, 6)}[event]
                assert record[32:34] == bytes([op, reason]) and number(record, 16) == actor
                assert [number(record, k) for k in (40, 48, 72, 80, 88, 96)] == [1, 2, interval, basis, 7, link]
                refs = sorted({interval, basis, link} - {0})
                assert record[104:-36] == b''.join(word(i) + b'\x02' for i in refs)
            else:
                tick = 26
                assert record[25] == 8 and record[28] == 20 and number(record, 16) == 5
                assert number(record, 53) == (11 if event == 'close' else 6)
                assert record[93:-36] == (word(13) + b'\x02' if event == 'close' else b'')
            assert number(record, 8) == tick
            assert record[-36:] == word(1, 4) + word(before) + word(rev) + bytes(16)
        tail, previous = new_tail, pairs
        assert number(data, 56) == cut and number(data, 32) == tick and number(data, 248) == rev
        expected = sorted((x, 51, y) for a, b in pairs for x, y in ((a, b), (b, a)))
        assert number(data, 288) == len(expected)
        assert data[336:336+24*len(expected)] == b''.join(word(v) for edge in expected for v in edge)
        # Compare *every* typed byte to the source after accounting for the new
        # descriptor and the four controlled life bytes. No other domain moves.
        offset = 336 + 48*len(pairs)
        old = bytearray(source[336+48*heritage:224+number(source, 24)-4])
        first = 8 + 48 + number(old, 44, 4)
        for who, value in zip([1, 2, 4, 5], status):
            index = first + 11*(who-1)
            assert number(old, index) == who
            old[index+10] = int(value)
        block = 8 + number(old, 0)
        end = block + 40 + number(old, block+4, 4)
        extra = 100 if heritage else 82
        old[block+4:block+8] = word(end-block-40+extra, 4)
        actual = data[offset:224+sz-4]
        assert actual[:end] + actual[end+extra:] == old
        assert number(actual, end, 4) == 2 and actual[end+20:end+52] == sha256(source).digest()
        held = 108*(4-status.count('3')) + 149*(offers+len(pairs)) + 129*(grants+bool(seat))
        if heritage and (1, 2) in pairs:
            held -= 9
        assert sz == number(source, 24) + extra + 48*(len(pairs)-heritage)
        assert number(data, 320) == number(source, 320) + extra
        values = [len(data), cut, tick, rev, len(expected), len(tail), held, len(tail)+held,
                  number(data, 320), 0, 228+sz+67108864+65536, work, seat]
        assert list(map(int, list(row.values())[1:-1])) == values
        assert sha256(data).hexdigest() == row['sha256']
print('PASS independent raw agenda, complete vital records, typed diff, reserves and revisions', len(rows))
