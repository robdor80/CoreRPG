"""Independent, read-only oracle. Uses only raw files and a literal test plan.
Does not import the preflight modules or take expected results from the writer.
"""
import csv
from hashlib import sha256
from pathlib import Path
import sys

assert __debug__
path = Path(sys.argv[1])


def u(data, i, width=8):
    assert i >= 0 and i + width <= len(data)
    return int.from_bytes(data[i:i+width], 'little')


# Physical deltas, including receipts and edge growth. Each letter fixes the
# subtype, number of causes, caller and size through the literal plan below.
# Offer, successor, vote, decline, revoke, start, legacy end, new end,
# evidence, attestation, correction, declare, consent, register, close.
size = dict(P=140, S=149, Y=149, N=149, V=149, A=167, L=140, E=149,
            M=149, T=140, B=167, H=158, Q=158, D=138, C=129, R=129,
            X=138, Z=129, W=129, J=129)
opcode = dict(P=1, S=1, Y=2, N=3, V=4, A=5, L=6, E=6, M=7, T=7, B=7,
              H=7, Q=8, D=17, C=18, R=19, X=20, Z=20, W=18, J=19)
plan = {
    'empty': '', 'absent': '', 'declared': '', 'legacy': '',
    'left': 'L', 'right': 'L', 'A': 'LSYYA', 'B': 'LSYYA',
    'old-vote': 'LW', 'old-reverse': 'WL', 'exact': 'LW', 'exact-reverse': 'WL',
    'plus': 'LW', 'queued': 'JLW', 'renew': 'TDCR', 'late': 'LSYYAHQ',
    'document': 'PYYAMDCRESYYABX', 'seat-only': 'Z',
    'race-a': 'PPYYYYA', 'race-b': 'PPYYYYA', 'withdraw': 'PPYYYYVA',
    'negative': 'PN', 'cancel': 'PV',
}
expected = {(k, n) for k, seq in plan.items() for n in range(len(seq)+1)}
seen = set()
with (path / 'prefixes.csv').open() as source:
    for row in csv.DictReader(source):
        case, step = row['case'], int(row['prefix'])
        assert (case, step) in expected - seen
        seen.add((case, step))
        data = (path / 'frames' / f'{case}.{step}').read_bytes()
        old = (path / row['origin']).read_bytes()
        seq = plan[case][:step]
        assert sha256(data).hexdigest() == row['sha256']
        assert data[:12] == b'CRPGTIME\x13\0\0\0' and data[224:236] == b'CRPGSAVE\x0c\0\0\0'
        cut = u(old, 56)
        prefix = old[224+u(old, 24)+93*u(old, 40):-4]
        assert len(prefix) == 129 * u(old, 48)
        mapped = u(old, 288)//2
        live = mapped
        rev = u(old, 248)
        offers = 0
        # A registered seat and a pending positive declaration both secure
        # one administrative exit. A rejected inherited request consumes none.
        administrative = int(cut >= 5 and row['origin'] != 'double')
        ext = 82 + 18 * mapped
        annex = data.find(sha256(old).digest()) - 20
        assert annex > 336 and u(data, annex, 4) == 1
        assert u(data, annex+4) == cut and u(data, annex+12) == u(old, 32)
        assert data[annex+52:annex+58] == bytes([1, 0, mapped, 0, 0, 0])
        assert data[annex+58:annex+82].hex() == '330000000000000001000000060000000000000001000000'
        pos = 224 + u(data, 24)
        if not step and u(old, 40):
            assert data[pos:-4] == old[224+u(old, 24):-4]
            pos += 93
        assert data[pos:pos+len(prefix)] == prefix
        pos += len(prefix)
        legacy = mapped
        for index, code in enumerate(seq, u(old, 48)+1):
            event = data[pos:pos+size[code]]
            i3 = code in 'DCRXZWJ'
            assert u(event, 0) == index and event[24:26] == bytes([0, 8 if i3 else 12])
            assert event[28 if i3 else 32] == opcode[code]
            assert event[-36:-32] == (b'\x03\x04\0\0' if code == 'J' else b'\1\0\0\0')
            assert u(event, len(event)-32) == rev and not any(event[-16:])
            if code in 'LAE':
                rev += 2
                live += 1 if code == 'A' else -1
                legacy -= code == 'L'
            assert u(event, len(event)-24) == rev
            if code in 'PS':
                offers += 1
            if code in 'NV':
                offers -= 1
            if code == 'A':
                offers = 0
                # Independently pin proposal, both votes and order of names.
                votes = {'race-a': (4, 6, 8), 'race-b': (5, 9, 7), 'withdraw': (5, 9, 7),
                         'late': (8, 9, 10), 'A': (5, 6, 7), 'B': (5, 6, 7)}
                assert tuple(u(event, k) for k in (80, 88, 96)) == votes.get(
                    case, (4, 6, 5) if index == 7 else (13, 14, 15))
            administrative += int(code == 'C') - int(code in 'XZW')
            pos += size[code]
        assert pos == len(data)-4
        assert rev == u(data, 248) == int(row['revision'])
        assert 2*live == u(data, 288)
        edges = [tuple(u(data, 336 + 24*i + j) for j in (0, 8, 16)) for i in range(2*live)]
        assert edges == sorted(set(edges))
        assert all(k == 51 and (y, k, x) in edges and x != y for x, k, y in edges)
        assert u(data, 320) == int(row['typed']) == u(old, 320) + ext
        assert u(data, 24) == u(old, 24) + ext + (live-mapped)*48
        holds = 140*legacy + 149*(live-legacy+offers) + 129*administrative
        assert int(row['held']) == holds
        assert int(row['agenda']) == len(prefix) + 129*u(data, 40) + sum(map(size.get, seq)) + holds
        assert int(row['root']) == 228 + u(data, 24) + u(old, 96) + 65536
        assert len(data) == int(row['bytes'])
assert seen == expected
# Literal complete tag 12 request and receipt, unilateral legacy cessation.
actual = (path/'frames'/'left.1').read_bytes()[-144:-4]
gold = ('040000000000000006000000000000000100000000000000000c000048000000'
        '060101000000000001000000000000000200000000000000' + '00'*48 +
        '010000001a000000000000001c00000000000000' + '00'*16)
assert actual.hex() == gold
print('PASS independent plan, raw offsets, votes, sizes, counters, holds, golden', len(seen))
