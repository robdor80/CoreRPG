"""Run from reproduce.sh. Assertions are mandatory."""
import csv
import sys
from dataclasses import replace
from itertools import permutations
from pathlib import Path
from struct import pack_into

from boundaries import Views, Storage, cuts, digest, rejects
from replay import Prefix, candidate, restore, Limits, fits, fence, room
from vectors import CASES, FRESH, RACE, WIN_A, WIN_B, REVOKED, DOCUMENT, LATE, RETRACT, BREAK
from wire import (MAX, PROFILE, PAIR, YES, END, OPEN, REVOKE, NOTICE, CONSENT,
                  REGISTER, CLOSE, Event, get, envelopes, personal, descriptor, seal)

if not __debug__:
    raise RuntimeError('Assertions required')
ROOT = Path(sys.argv[2])
FRAMES = ROOT / 'frames'
HASHES = {row[0]: bytes.fromhex(row[-1]) for row in
          (line.split() for line in (ROOT / 'core.log').read_text().splitlines()) if len(row) == 5}


def origin(name):
    return Prefix((ROOT / name).read_bytes(), HASHES[name])


def write():
    count = 0
    FRAMES.mkdir(exist_ok=False)
    with (ROOT / 'prefixes.csv').open('w', newline='') as stream:
        out = csv.writer(stream, lineterminator='\n')
        out.writerow('case prefix origin bytes typed root agenda held revision sha256'.split())
        for name, (source, events, live, reserve) in CASES.items():
            base = origin(source)
            old = base.source
            for i in range(len(events) + 1):
                state = candidate(base, events[:i])
                image = state.image()
                cuts(base, old, image)
                old = image
                (FRAMES / f'{name}.{i}').write_bytes(image)
                u = state.used
                out.writerow([name, i, source, len(image), u.typed, u.root, u.agenda,
                              state.reserve, state.rev, digest(image).hex()])
                count += 1
            assert state.live == live and state.reserve == reserve
            assert digest(base.source) == HASHES[source]
    print('PASS copy / terminal prefixes / C08', len(CASES), count, count * 8)


def reopen():
    count = retries = 0
    for name, (source, events, live, reserve) in CASES.items():
        base = origin(source)
        for i in range(len(events) + 1):
            saved = (FRAMES / f'{name}.{i}').read_bytes()
            p = restore(base, saved)
            if p.receipts:
                e = p.retry(p.last, events[i-1])
                rejects(lambda: p.retry(p.last, replace(e, tick=e.tick + 1)))
                assert p.image() == saved
                retries += 1
            for e in events[i:]:
                p.accept(p.last + (not p.pending), e)
            assert p.image() == (FRAMES / f'{name}.{len(events)}').read_bytes()
            assert p.live == live and p.reserve == reserve
            count += 1
    a, b = [(FRAMES / f'{s}.5').read_bytes() for s in 'AB']
    # Identical entire SAVE12, outer header, inherited prefix and archive length.
    assert len(a) == len(b) and a != b and a[:224 + get(a, 24) + 387] == b[:224 + get(b, 24) + 387]
    assert restore(origin('double'), a).live[PAIR] != restore(origin('double'), b).live[PAIR]
    print('PASS independent process / exact suffix / retries / A-B', count, retries)


def semantics():
    free, pending, registered = map(origin, ('free', 'pending', 'registered'))
    def bad(start, seq):
        rejects(lambda: candidate(start, seq))
    for e in (replace(FRESH[0], pair=(2, 1)), replace(FRESH[0], pair=(1, 1)),
              replace(FRESH[0], actor=5), replace(FRESH[0], terms=2), replace(FRESH[0], until=7)):
        bad(free, [e])
    bad(free, FRESH[:2] + [FRESH[3]])
    bad(free, FRESH[:2] + [FRESH[1]])
    bad(free, FRESH[:3] + [replace(FRESH[3], tick=12)])
    bad(free, FRESH[:3] + [replace(FRESH[3], actor=5)])
    bad(free, RACE + [replace(WIN_A, y=7)])
    bad(free, RACE + [replace(WIN_A, x=8, y=6)])
    bad(free, REVOKED + [WIN_A])
    bad(free, RACE + [Event(REVOKE, 9, 1, basis=8)])
    bad(free, RACE + [WIN_B, WIN_A])
    bad(free, DOCUMENT[:9] + [FRESH[0]])
    bad(free, DOCUMENT[:9] + [replace(FRESH[0], tick=16, until=25)])
    bad(free, DOCUMENT[:12] + [replace(DOCUMENT[12], x=6, y=5)])
    bad(free, DOCUMENT[:13] + [replace(DOCUMENT[13], interval=16)])
    bad(free, DOCUMENT[:13] + [Event(END, 20, 1, interval=16, reason=1),
                                Event(NOTICE, 23, 1, reason=2, interval=16, basis=17, x=7, y=11)])
    bad(free, DOCUMENT[:14] + [replace(DOCUMENT[14], x=8)])
    bad(free, DOCUMENT[:7] + [replace(DOCUMENT[7], actor=4)])
    bad(free, DOCUMENT[:7] + [Event(CONSENT, 14, 1, basis=9, terms=2), DOCUMENT[7]])
    bad(free, DOCUMENT[:7] + [replace(DOCUMENT[8], tick=14), DOCUMENT[7]])
    bad(pending, [Event(REGISTER, 6, 5, basis=4)])
    bad(pending, [replace(BREAK, actor=5)])
    bad(pending, [replace(BREAK, interval=4)])
    bad(pending, [BREAK, BREAK])
    bad(pending, [RETRACT, replace(RETRACT, terms=1)])
    bad(pending, [BREAK, replace(FRESH[0], basis=6), Event(YES, 8, 1, basis=7),
                  Event(YES, 9, 2, basis=7), Event(OPEN, 10, 2, basis=7, x=8, y=9),
                  Event(REGISTER, 11, 5, basis=4)])
    for e in (replace(LATE[-1], actor=1), replace(LATE[-1], actor=4),
              replace(LATE[-1], x=8), replace(LATE[-1], y=4), replace(LATE[-1], interval=11)):
        bad(registered, LATE[:-1] + [e])
    bad(registered, LATE + [LATE[-1]])
    bad(registered, LATE[:5] + [replace(LATE[5], actor=5)])
    bad(registered, LATE[:5] + [replace(LATE[5], x=8)])
    # Independent truth table for same-tick arbitration and prior withdrawal.
    for order in permutations((WIN_A, WIN_B)):
        for mask in range(4):
            seq = RACE.copy()
            for bit, vote in enumerate((8, 7)):
                if mask & (1 << bit):
                    seq.append(Event(REVOKE, 9, 2, basis=vote))
            winner = None
            for attempt in order:
                if winner or mask & (1 << (attempt.basis - 4)):
                    bad(free, seq + [attempt])
                else:
                    winner = attempt
                    seq.append(attempt)
            state = candidate(free, seq)
            assert bool(state.live) == (mask != 3)
            if winner:
                assert state.receipts[state.live[PAIR]] == winner
    print('PASS authority / interval / historical pending / 8 arbitration orders and masks')


def quotas():
    checks = 0
    tight = origin('913')
    rejects(lambda: candidate(tight, []))
    assert digest(tight.source) == HASHES['913']
    full = origin('914')
    rejects(lambda: candidate(full, [Event(NOTICE, 6, 1, reason=4, x=7)]))
    assert candidate(full, [BREAK, RETRACT]).used.agenda == 914
    for key, (src, seq, _, _) in CASES.items():
        base = origin(src)
        for n in range(len(seq)+1):
            state = candidate(base, seq[:n])
            used = state.used
            for dim, value in vars(used).items():
                if value:
                    rejects(lambda: fits(used, replace(Limits(), **{dim: value-1})))
                for margin in (0, 1):
                    fits(used, replace(Limits(), **{dim: value+margin}))
                checks += 1
            # Verify real agenda admission, including all earlier holds.
            cap = replace(Limits(), agenda=used.agenda)
            assert candidate(base, seq[:n], cap).image() == state.image(), key
            assert restore(base, state.image(), cap).used == used
            if used.agenda:
                less = replace(cap, agenda=used.agenda - 1)
                rejects(lambda: candidate(base, seq[:n], less))
                rejects(lambda: restore(base, state.image(), less))
    for field, cap in vars(Limits()).items():
        for d in (-1, 0, 1):
            value = replace(Limits(), **{field: cap+d})
            if d <= 0:
                fits(value, Limits())
            else:
                rejects(lambda: fits(value, value))
    room(MAX-1, MAX-2, 1, 1)
    rejects(lambda: room(MAX, MAX-2, 1, 1))
    rejects(lambda: room(MAX-1, MAX-1, 1, 1))
    for source, before, act in (
        ('live', [], BREAK), ('registered', [], Event(CLOSE, 6, 5, basis=6)),
        ('free', FRESH, replace(BREAK, tick=11, interval=7)),
        ('free', FRESH[:3], Event(REVOKE, 10, 1, basis=6)),
        ('free', DOCUMENT[:7], Event(CONSENT, 14, 1, basis=9, terms=2)),
        ('pending', [], RETRACT), ('pending', [RETRACT], BREAK), ('pending', [BREAK], RETRACT)):
        b = origin(source)
        p = candidate(b, before)
        exact = replace(Limits(), agenda=p.used.agenda)
        rejects(lambda: fits(replace(p.used, agenda=p.used.agenda+1), exact))
        after = candidate(b, before + [act], exact)
        assert after.used.agenda == p.used.agenda and after.reserve < p.reserve
    print('PASS marginal budgets', checks, 'D05 dimensions 5, counters and full-quota exits 8')


def exposure():
    a, b = (restore(origin('free'), (FRAMES / f'document.{i}').read_bytes()) for i in (8, 13))
    assert a.docs == b.docs and a.live != b.live
    def read(view, who, plane, owner, tick):
        page, count, token = view.page(who, plane, owner, tick)
        rows = list(page)
        while token:
            page, size, token = view.page(who, plane, owner, tick, token)
            assert size == count
            rows.extend(page)
        assert len(rows) == count
        return rows
    snapshots = []
    for proof, score in ((a, 60), (b, -30), (a, 60)):
        before = proof.image()
        v = Views(proof, {1: (score,)}, {4: ('rumor',)})
        assert read(v, 1, 'feelings', 1, 20) == [score]
        assert read(v, 4, 'learned', 4, 20) == ['rumor']
        assert read(v, 1, 'effective', PAIR, 20)[-1][1] == (10 if proof is a else 19)
        for who in (4, 5):
            for plane, owner in (('feelings', 1), ('learned', 4 if who == 5 else 1), ('effective', PAIR)):
                assert v.page(who, plane, owner, 20) is None
        rows = read(v, 5, 'registry', 7, 20)
        assert rows == read(v, 2, 'registry', 7, 20)
        snapshots.append(rows)
        assert v.page(4, 'registry', 7, 20) == v.page(4, 'registry', 8, 20) is None
        v.authorize(4, 7, 20, 25)
        assert read(v, 4, 'registry', 7, 20) == rows
        token = v.page(4, 'registry', 7, 20)[2]
        assert v.page(4, 'registry', 7, 20, object()) is None
        assert token and v.page(4, 'registry', 7, 19, token) is None
        assert v.page(4, 'registry', 7, 25, token) is None
        assert v.page(5, 'registry', 7, 20, token) is None
        del v.grants[4]
        assert v.page(4, 'registry', 7, 20, token) is None
        v.authorize(4, 7, 20, 25)
        assert v.page(4, 'registry', 7, 20, token) is None
        own = v.page(5, 'registry', 7, 20)[2]
        assert Views(proof, {}, {}).page(5, 'registry', 7, 20, own) is None
        assert proof.image() == before
    assert snapshots[0] == snapshots[1] == snapshots[2]
    final = candidate(origin('free'), DOCUMENT)
    assert read(Views(final, {}, {}), 5, 'registry', 7, 26)[-2:] == [
        ('notice', 2, 15, 23), ('closed', 26)]
    late = candidate(origin('registered'), LATE)
    assert read(Views(late, {}, {}), 5, 'registry', 7, 19) == [
        ('legacy', None), ('notice', 2, 6, 12), ('qualified', 19)]
    print('PASS four views / A-B-A / scope, access, pagination, expiry, revocation, session')


def fencing():
    rejects(lambda: origin('half'))
    for src, events in (('live', []), ('free', FRESH[:2]), ('free', FRESH), ('pending', [BREAK])):
        proof = candidate(origin(src), events)
        kept = proof.image()
        for path in ('apply.edge', 'admit.edge', 'action.edge', 'checkpoint.edge', 'observe.edge'):
            fence([(path, 52)], proof.holder_set())
            rejects(lambda: fence([(path, 52), (path, 51), (path, 51)], proof.holder_set()))
        for path in ('edit.life', 'policy.invalidates', 'admit.life'):
            fence([(path, 4)], proof.holder_set())
            for who in PAIR:
                rejects(lambda: fence([(path, who)], proof.holder_set()))
        rejects(lambda: fence([('unknown', 0)], proof.holder_set()))
        assert proof.image() == kept
    fence([('edit.life', 1)], candidate(origin('live'), [BREAK]).holder_set())
    print('PASS normalized writer fence / transient edits / lifecycle / positive controls')


def damaged(data, edits):
    raw = bytearray(data)
    for offset, fmt, value in edits:
        pack_into('<' + fmt, raw, offset, value)
    end = 224 + get(data, 24)
    raw[224:end] = seal(raw[224:end-4])
    return seal(bytes(raw[:-4]))


def memory():
    # Inject on return *after* a method has modified the private candidate.
    # No allocator claims about C++, the OS or uninstrumented calls.
    points = {'wire': {'descriptor', 'frame', 'encode', 'decode'},
              'replay': {'transition', 'registry', 'budget', 'accept', 'restore'}}
    count = 0
    hit = set()
    for case, step in (('empty', 0), ('queued', 1), ('document', 15), ('late', 7), ('exact', 2)):
        name, seq, _, _ = CASES[case]
        base = origin(name)
        before = base.source if not step else (FRAMES / f'{case}.{step-1}').read_bytes()
        after = (FRAMES / f'{case}.{step}').read_bytes()
        for target in range(1, 1024):
            position = 0

            def intercept(frame, event, result):
                nonlocal position
                if event == 'return' and frame.f_code.co_name in points.get(frame.f_globals.get('__name__'), ()):
                    position += 1
                    if position == target:
                        hit.add(frame.f_code.co_name)
                        raise MemoryError('preflight')

            store = Storage(base, before)
            try:
                sys.setprofile(intercept)
                trial = Prefix(base.source, HASHES[name])
                fresh = candidate(trial, seq[:step]).image()
                store.publish(fresh, 'ok')
            except MemoryError:
                assert store.writer == store.current == before and store.attempt is None
                count += 1
            else:
                assert store.writer == store.current == after and position == target-1
                break
            finally:
                sys.setprofile(None)
        else:
            raise AssertionError('unfinished sweep')
    assert hit == set.union(*points.values())
    print('PASS injected MemoryError on model returns', count, 'points', ','.join(sorted(hit)))


def attacks():
    free = origin('free')
    raw = (FRAMES / 'document.15').read_bytes()
    save, _ = envelopes(raw, 19)
    start = 224 + len(save) + 387
    # In this corpus, the first request pays 140, each vote 149, OPEN 167.
    opening = start + 438
    annex = 224 + personal(save)[1] - 82
    alternative = origin('pending')
    rejects(lambda: restore(alternative, raw))
    rejects(lambda: Prefix(free.source, HASHES['pending']))
    rejects(lambda: restore(free, raw, profile=((51, 1, 6, 2),)))
    rejects(lambda: restore(free, free.source))
    rejects(lambda: restore(free, raw + b'\0'))
    rejects(lambda: restore(free, raw[:-1] + bytes([raw[-1] ^ 1])))
    rejects(lambda: restore(free, damaged(raw, [(8, 'I', 20)])))
    rejects(lambda: restore(free, damaged(raw, [(8, 'I', 18)])))
    rejects(lambda: restore(free, damaged(raw, [(232, 'I', 13)])))
    for n in range(len(raw)):
        rejects(lambda: restore(free, raw[:n]))
    # Truncate *inside* the terminal stream and repair the outer CRC.
    for n in range(start, start + 140):
        rejects(lambda: restore(free, seal(raw[:n])))
    changes = [
        (32, 'Q', 9), (56, 'Q', 17), (72, 'Q', 4), (200, 'Q', 99),
        (248, 'Q', 29), (336, 'Q', 2), (344, 'Q', 52), (352, 'Q', 3),
        (annex, 'I', 2), (annex+4, 'Q', 2), (annex+12, 'Q', 0),
        (annex+20, 'B', raw[annex+20] ^ 1), (annex+52, 'H', 0),
        (annex+54, 'I', 1), (annex+58, 'Q', 52), (annex+78, 'I', 2),
        (start+24, 'B', 5), (start+25, 'B', 11), (start+26, 'B', 4),
        (start+27, 'B', 1), (start+28, 'I', 71), (start+28, 'I', 73),
        (start+32, 'B', 9), (start+33, 'B', 1), (start+34, 'H', 2),
        (start+36, 'I', 1), (start+40, 'Q', 2), (start+56, 'Q', 2),
        (start+64, 'Q', 10), (opening, 'Q', 8), (opening+8, 'Q', 8),
        (opening+16, 'Q', 5), (opening+72, 'Q', 7), (opening+80, 'Q', 3),
        (opening+88, 'Q', 5), (opening+96, 'Q', 4), (opening+104, 'Q', 3),
        (opening+112, 'B', 1), (opening+113, 'Q', 6), (opening+131, 'B', 2),
        (opening+143, 'Q', 24), (opening+159, 'Q', 1),
    ]
    tested = 0
    for change in changes:
        bad = damaged(raw, [change])
        assert bad != raw, change
        envelopes(bad, 19)
        rejects(lambda: restore(free, bad))
        # Even if the hash is among the attempted digests, replay must succeed.
        store = Storage(free, raw)
        store.writer, store.current, store.attempt = None, bad, digest(bad)
        rejects(store.recover)
        assert store.writer is None
        tested += 1
    # Change both the source ID and its association, leaving them consistent.
    bad = damaged(raw, [(opening+80, 'Q', 3), (opening+104, 'Q', 3)])
    rejects(lambda: restore(free, bad))
    # Neither a different inherited pair nor the other origin's cut is trusted.
    legacy = (FRAMES / 'legacy.0').read_bytes()
    point = 224 + personal(envelopes(legacy, 19)[0])[1]
    rejects(lambda: restore(origin('live'), damaged(legacy, [(point-8, 'Q', 4)])))
    for catalog in ((), PROFILE * 2, ((51, 1, 0, 1),),
                    tuple((i, 1, i, 1) for i in range(1, 34))):
        rejects(lambda: descriptor(free.source, (), catalog))
    assert len(descriptor(free.source, (), tuple((i, 1, i, 1) for i in range(1, 33)))) == 826
    print('PASS malformed CRC-correct', tested + 2, 'truncations', len(raw), '+ 140 sealed, versions and catalog')


if __name__ == '__main__':
    if sys.argv[1] == 'write':
        write()
    elif sys.argv[1] == 'read':
        reopen()
        semantics()
        fencing()
        quotas()
        exposure()
        attacks()
        memory()
    else:
        raise ValueError('mode')
