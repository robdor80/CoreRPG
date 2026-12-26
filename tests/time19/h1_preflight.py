"""Only the H1 delta. Run from the repository root via h1.sh."""
import csv
from dataclasses import replace
from hashlib import sha256
from pathlib import Path
import sys

from boundaries import Storage, digest, rejects
from h1 import Fact, Witness, restore, counters, AWAY, BACK
from replay import Prefix, Limits, fence
from vectors import DOCUMENT, RENEW, BREAK
from wire import (MAX, PAIR, CORRECT, END, NOTICE, CLOSE, CONSENT, OPEN, REGISTER,
                  OFFER, YES, Event, get, seal, Invalid, envelopes)

if not __debug__:
    raise RuntimeError('assertions required')
path = Path(sys.argv[2])
log = Path('docs/evidence/ud-03-06-i7/time19/run.log').read_text().splitlines()
hashes = {r.split()[0]: r.split()[-1] for r in log if len(r.split()[-1]) == 64}

# Separate trusted input, never inferred from the image or from the request.
TRUST = {
    101: Fact(101, 15, (1,)), 102: Fact(102, 15, (1, 2)),
    103: Fact(103, 6, (1,), AWAY), 104: Fact(104, 7, (1,), BACK),
    105: Fact(105, 16, (1,)), 106: Fact(106, 15, (4,)),
    107: Fact(107, 15, (1, 2, 4, 5)),
}
DIE = Fact(101, 15, (1,))
BOTH = Fact(102, 15, (1, 2))
OUT = Fact(103, 6, (1,), AWAY)
RETURN = Fact(104, 7, (1,), BACK)


def base(name):
    b = Prefix((path / name).read_bytes(), bytes.fromhex(hashes[name]))
    b.trusted = TRUST.copy()
    b.channels = {(PAIR, 7, 7)}
    return b


def advance(s, events):
    for e in events:
        s, _ = s.prepare(s.last + 1, e)
    return s


def offer(pair, first, opening=False):
    a, b = pair
    events = [Event(OFFER, 10, a, pair, terms=1, until=20),
              Event(YES, 10, a, pair, basis=first), Event(YES, 10, b, pair, basis=first)]
    if opening:
        events.append(Event(OPEN, 10, a, pair, basis=first, x=first+1, y=first+2))
    return events


MULTI = (RENEW[:3] + offer((1, 4), 9, True) + offer((2, 5), 13, True)
         + offer((1, 5), 17) + offer((2, 4), 20) + offer((4, 5), 23))
LATE = Event(NOTICE, 23, 7, interval=7, basis=12, x=7, y=11, reason=5)
OLD = Event(NOTICE, 23, 7, basis=7, x=7, y=6, reason=5)
CASES = {
    'legacy': ('live', [], [DIE]),
    'unlinked': ('unlinked', [], [DIE]),
    'pending': ('pending', [], [DIE]),
    'reversible': ('pending', [], [OUT, RETURN, DIE]),
    'inactive': ('pending', [OUT], [DIE]),
    'voluntary': ('live', [BREAK], [DIE]),
    'historical': ('registered', [], [DIE, OLD, Event(CORRECT, 26, 5, basis=8, x=7, y=6, reason=3)]),
    'registered': ('free', DOCUMENT[:8], [DIE, LATE, Event(CLOSE, 26, 5, basis=11, x=13)]),
    'admin': ('registered', [], [DIE, Event(CLOSE, 26, 5, basis=6)]),
    'multi': ('pending', MULTI, [BOTH]),
    'single': ('pending', MULTI, [DIE]),
    'all': ('pending', MULTI, [Fact(107, 15, (1, 2, 4, 5))]),
    'other': ('live', [], [Fact(106, 15, (4,))]),
}


def row(name, state):
    data = state.image()
    return [name, len(data), state.last, state.tick, state.rev, len(state.edges),
            len(state.tail), state.reserve, state.used.agenda, state.used.typed,
            state.used.origins, state.used.root, state.work.get(state.last, 0),
            state.seat or 0, sha256(data).hexdigest()]


def emit():
    with (path / 'h1.csv').open('w', newline='') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow('frame bytes id tick rev edges A R debit typed origins root work seat sha256'.split())
        for case, (source, prefix, steps) in CASES.items():
            state = advance(Witness(base(source)), prefix)
            for i, e in enumerate([None] + steps):
                if e:
                    state = advance(state, [e])
                name = f'{case}-{i}'
                (path / 'frames' / name).write_bytes(state.image())
                writer.writerow(row(name, state))
    print('PASS H1 write / origins match REV-01 / scenarios', len(CASES))


def cut(state, event, new):
    old = state.image()
    for step in ('allocate', 'stage', 'readback', 'verify', 'before', 'replace-old', 'replace-new', 'ok'):
        store = Storage(state.base, old, restore)
        try:
            store.publish(new, step)
        except (MemoryError, OSError, Invalid):
            assert step != 'ok'
        else:
            assert step == 'ok'
        expected = new if step in ('ok', 'replace-new') else old
        assert store.current == expected
        if step.startswith('replace'):
            assert store.writer is None
            rejects(lambda: store.publish(new, 'ok'))
            for foreign in (None, new[:-1], old + b'X'):
                store.current = foreign
                rejects(store.recover)
                assert store.writer is None
            store.current = expected
            store.recover()
        assert store.writer == expected and store.attempt is None
        recovered = restore(state.base, store.current)
        again, receipt = recovered.prepare(state.last + 1, event)
        assert again.image() == new and receipt == new[-40:-4]
        if expected == old:
            store.publish(again.image(), 'ok')
        else:
            assert again is recovered
        assert store.current == store.writer == new


def reopen():
    cuts = retries = frames = 0
    with (path / 'h1.csv').open() as stream:
        rows = list(csv.reader(stream))[1:]
    for case, (source, _, steps) in CASES.items():
        b = base(source)
        for i, e in enumerate([None] + steps):
            name = f'{case}-{i}'
            data = (path / 'frames' / name).read_bytes()
            state = restore(b, data)
            assert rows[frames] == list(map(str, row(name, state)))
            frames += 1
            if e:
                cut(previous, e, data)
                cuts += 8
                same, result = state.prepare(state.last, e)
                assert same is state and result == data[-40:-4]
                rejects(lambda: state.prepare(state.last, replace(e, tick=e.tick+1)))
                retries += 1
            previous = state
    assert frames == len(rows)
    print('PASS fresh process / frames, exact+conflicting retries, C08 branches', frames, retries, cuts)


def semantic():
    before = advance(Witness(base('pending')), MULTI)
    old = before.image()
    for bad in (replace(BOTH, actor=1), replace(BOTH, actor=5), replace(BOTH, authority=42),
                replace(BOTH, source_id=0), replace(BOTH, provenance=901), replace(BOTH, tick=14),
                replace(BOTH, subjects=(1,)), replace(BOTH, subjects=(2, 1)),
                replace(BOTH, subjects=(1, 1)), replace(BOTH, subjects=(1, 7))):
        rejects(lambda: advance(before, [bad]))
    for op in ('edit.life', 'policy.invalidates', 'admit.life'):
        rejects(lambda: fence([(op, 1), (op, 1)], before.holder_set()))
    for step in ('life', 'edge', 'rights', 'reserved'):
        try:
            before.prepare(26, BOTH, step)
        except MemoryError:
            assert before.image() == old
        else:
            raise AssertionError(step)
    rejects(lambda: before.prepare(26, BOTH, allowance=21))
    after, _ = before.prepare(26, BOTH, allowance=22)
    assert before.image() == old and after.rev == 38 and after.work[26] == 22
    assert after.extinct == {((1, 2), 0): 26, ((1, 4), 12): 26, ((2, 5), 16): 26}
    assert after.invalid == {26: ((17, 20), (18, 19, 21, 22), (4, 7), (5, 8))}
    assert not (after.live or after.confirmed or after.claims or after.edges)
    assert after.docs == before.docs and after.votes == before.votes and after.tail.startswith(before.tail)
    assert set(after.offers) == {23}
    for bad in (BOTH, Fact(105, 16, (1,)), Event(END, 16, 1, reason=1),
                Event(OPEN, 16, 1, (1, 5), basis=17, x=18, y=19),
                Event(REGISTER, 16, 5, basis=7), Event(REGISTER, 16, 5, basis=4),
                Event(CONSENT, 16, 1, basis=7, terms=2)):
        rejects(lambda: advance(after, [bad]))
    assert advance(after, [Event(OPEN, 16, 4, (4, 5), basis=23, x=24, y=25)]).live == {(4, 5): 27}
    single = advance(before, [DIE])
    assert single.live == {(2, 5): 16} and set(single.offers) == {20, 23}
    assert single.invalid[26] == ((17,), (18, 19), (4, 7), (5, 8))
    paused = advance(Witness(base('pending')), [OUT])
    assert paused.status[1] == 2 and paused.live == {PAIR: 0} and paused.confirmed == {4}
    assert not paused.extinct and not paused.invalid and paused.reserve == 701
    rejects(lambda: advance(paused, [BREAK]))
    returned = advance(paused, [RETURN])
    assert returned.live == paused.live and returned.status[1] == 1
    assert not advance(returned, [replace(BREAK, tick=8)]).live
    reopened = restore(before.base, after.image())
    same, result = reopened.by_source(BOTH)
    assert same is reopened and result == after.image()[-40:-4]
    rejects(lambda: reopened.by_source(replace(BOTH, subjects=(1,))))
    # Same control tick, the earlier key decides. No second end or retroactive change.
    tied = advance(Witness(base('live')), [replace(BREAK, tick=15), DIE])
    assert tied.previous == {PAIR: 4} and not tied.extinct
    gone = advance(Witness(base('live')), [DIE])
    rejects(lambda: advance(gone, [Event(END, 15, 2, reason=1)]))
    expired = advance(Witness(base('free')), [Event(OFFER, 10, 1, terms=1, until=15), DIE])
    assert expired.invalid[5] == ((), (), (), ())
    assert after.pages[26] == ((1, 8, 13, 0),)
    bulk = advance(Witness(base('free')), [Event(OFFER, 7, 1, terms=1, until=20)] * 65)
    original = bulk.image()
    try:
        bulk.prepare(69, DIE, 'between')
    except MemoryError:
        assert bulk.image() == original
    else:
        raise AssertionError('missing cut')
    drained = advance(bulk, [DIE])
    assert drained.pages[69] == ((1, 1, 64, 0), (0, 0, 1, 0))
    assert not restore(bulk.base, drained.image()).offers
    print('PASS 65 offers / private plan 64+1 / cut and retry')
    print('PASS authority, exact dependency sets, shared interval, unrelated opening, reversible, 4 preparation faults')


def quota():
    for limit, prefix, event, debit in [(1346, [], DIE, 1077), (5151, MULTI, BOTH, 4057)]:
        b = base('pending')
        exact = Limits(agenda=limit)
        s = advance(Witness(b, exact), prefix)
        assert s.used.agenda == limit
        rejects(lambda: advance(Witness(b, Limits(agenda=limit-1)), prefix))
        rejects(lambda: restore(b, s.image(), Limits(agenda=limit-1)))
        extra = Event(OFFER, 11, 1, (1, 5), terms=1, until=20) if prefix else OUT
        advance(advance(Witness(b), prefix), [extra])
        rejects(lambda: advance(s, [extra]))
        end = advance(s, [event])
        assert end.used.agenda == debit and restore(b, end.image(), exact).used == end.used
        for key in ('root', 'typed', 'origins', 'relations'):
            n = getattr(s.used, key)
            if n:
                restore(b, s.image(), replace(exact, **{key: n}))
                rejects(lambda: restore(b, s.image(), replace(exact, **{key: n-1})))
    counters(25, MAX-10, 8, 4, 3, MAX, 0, 37*81)
    for args in [(25, MAX-9, 8, 4, 3, MAX, 0, 37*81), (25, 30, 8, 4, 3, MAX, 1, 37*81),
                 (25, 30, 8, 4, 3, MAX, 0, 37*81-1), (MAX-11, 30, 8, 4, 3, MAX, 0, MAX*81)]:
        rejects(lambda: counters(*args))
    print('PASS caller agenda 1346/1345 and 5151/5150, D05, IDs, revisions, final control')


def privacy():
    start = advance(Witness(base('free')), DOCUMENT[:8])
    dead = advance(start, [DIE])
    assert dead.seat == 11 and dead.docs == start.docs and dead.view(5, 'registry') == start.view(5, 'registry')
    assert all(dead.view(p, 'known') == () for p in (2, 4, 5))
    assert dead.view(1, 'known') is None
    for bad in (replace(LATE, x=8), replace(LATE, actor=1), replace(LATE, actor=5),
                replace(LATE, basis=7), replace(LATE, interval=0), replace(LATE, y=6),
                replace(LATE, reason=2, actor=2), replace(LATE, tick=14),
                Event(CLOSE, 23, 4, basis=11), Event(CLOSE, 23, 5, basis=11, x=12)):
        rejects(lambda: advance(dead, [bad]))
    informed = advance(dead, [LATE])
    rejects(lambda: advance(informed, [LATE]))
    assert informed.seat == 11 and informed.view(5, 'known') == (((1, 2), 15, 23),)
    assert informed.view(2, 'known') == () and informed.view(4, 'registry') is None
    assert informed.view(5, 'registry')[-1] == ('notice', 5, 15, 23)
    closed = advance(informed, [Event(CLOSE, 26, 5, basis=11, x=13)])
    assert closed.seat is None and closed.docs[-1] == ('closed', 11, 26)
    assert closed.extinct == dead.extinct and closed.rev == dead.rev
    assert restore(start.base, closed.image()).learned == informed.learned
    revoked = base('free')
    revoked.channels.clear()
    rejects(lambda: restore(revoked, informed.image()))
    print('PASS private reality 15 / scoped notice 23 / separate close 26, historical policy mismatch')


def altered():
    b = base('pending')
    old = advance(Witness(b), MULTI)
    data = advance(old, [BOTH]).image()
    off = len(data) - 120
    bad = []
    for pos in (0, 8, 16, 24, 25, 26, 27, 28, 32, 33, 34, 35, 36, 40, 48, 56, 64, 72,
                80, 81, 82, 83, 84, 92, 100, 108):
        copy = bytearray(data[:-4])
        copy[off + pos] ^= 1
        bad.append(seal(bytes(copy)))
    bad.append(seal(data[:off+108]))
    # Offsets refer to the TIME18 origin, which has one pair, removed here.
    positions = [old.offset[p] - 48 for p in (1, 2)]
    assert all(data[224 + i] == 3 for i in positions)
    for pos in [24] + positions:
        end = 224 + get(data, 24)
        save = bytearray(data[224:end-4])
        save[pos] ^= 1
        bad.append(seal(data[:224] + seal(bytes(save)) + data[end:-4]))
    # Current header + current history, with the old, CRC-valid SAVE12 only.
    prior = old.image()
    bad.append(seal(data[:24] + prior[24:32] + data[32:224] +
                    prior[224:224 + get(prior, 24)] + data[224 + get(data, 24):-4]))
    for invalid in bad:
        envelopes(invalid, 19)
        rejects(lambda: restore(b, invalid))
    lost = base('pending')
    lost.trusted.clear()
    rejects(lambda: restore(lost, data))
    store = Storage(b, old.image(), restore)
    store.writer, store.current, store.attempt = None, bad[-1], digest(bad[-1])
    rejects(store.recover)
    assert store.writer is None
    print('PASS CRC-correct rejects, including partial state with known digest', len(bad))


if sys.argv[1] == 'write':
    emit()
elif sys.argv[1] == 'read':
    reopen()
    semantic()
    quota()
    privacy()
    altered()
else:
    raise ValueError('mode')
