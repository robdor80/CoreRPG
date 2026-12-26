"""H1 witness over the TIME18 inventory fixture. No source of life events."""
from copy import deepcopy
from dataclasses import dataclass, replace
from itertools import combinations
from struct import Struct, pack, unpack_from

from replay import Check, Limits, fits
from wire import (Invalid, MAX, PAIR, SCOPE, COMMON, RECEIPT, REGISTRAR, NOTICE, CORRECT,
                  CLOSE, REGISTER, OPEN, END, CONSENT, DECLARE, decode, envelopes,
                  frame, get, require)

PEOPLE = (1, 2, 4, 5)
BODY = Struct('<BBBBIQQQ')
DEATH, AWAY, BACK = 1, 2, 3
TARGET = {DEATH: 3, AWAY: 2, BACK: 1}


@dataclass(frozen=True)
class Fact:
    source_id: int
    tick: int
    subjects: tuple
    kind: int = DEATH
    actor: int = 7
    authority: int = 41
    provenance: int = 900

    def encode(self, index, before, after):
        size = len(self.subjects)
        return (COMMON.pack(index, self.tick, self.actor, 0, 13, 0, 0)
                + pack('<I', 32 + 8 * size)
                + BODY.pack(1, self.kind, TARGET[self.kind], 0, size, self.authority,
                            self.provenance, self.source_id)
                + pack(f'<{size}Q', *self.subjects)
                + RECEIPT.pack(1, 0, 0, 0, before, after, 0, 0))


def read(data, at):
    require(len(data) - at >= 28, 'header')
    if data[at + 25] != 13:
        return decode(data, at)
    require(len(data) - at >= 108, 'short fact')
    idx, tick, actor, priority, _, causes, life = COMMON.unpack_from(data, at)
    version, kind, target, zero, n, grant, origin, source = BODY.unpack_from(data, at + 32)
    require(version == 1 and not (priority or causes or life or zero)
            and TARGET.get(kind) == target and kind in TARGET, 'grammar')
    require(1 <= n <= len(PEOPLE) and n <= (len(data) - at - 100) // 8
            and get(data, at + 28, 'I') == 32 + 8 * n, 'extent')
    people = unpack_from(f'<{n}Q', data, at + 64)
    return idx, Fact(source, tick, people, kind, actor, grant, origin), at + 100 + 8 * n


def counters(last, rev, exits, alive, intervals, tick, priority, capacity):
    require(exits + alive <= min(MAX, capacity // 81) - last, 'IDs')
    require(alive + 2 * intervals <= MAX - rev, 'revisions')
    require(not (exits + alive) or tick < MAX or priority == 0, 'control')


class Witness(Check):
    pairs = tuple(combinations(PEOPLE, 2))
    end_reasons = (2, 5)

    def __init__(self, base, limits=Limits()):
        require(not base.pending, 'quiet fixture')
        save = base.save
        start = len(save) - 4 - get(save, 104) - get(save, 96) + 8
        first = start + 48 + get(save, start + 36, 'I')
        self.offset = {}
        for j in range(get(save, start + 40, 'I')):
            at = first + 11 * j
            if get(save, at) in PEOPLE:
                self.offset[get(save, at)] = at + 10
        require(set(self.offset) == set(PEOPLE), 'enrolment')
        self.status = {p: save[i] for p, i in self.offset.items()}
        self.facts, self.extinct, self.invalid = {}, {}, {}
        self.learned, self.work, self.raw, self.pages = {}, {}, {}, {}
        self.grant_id = {}
        for at in range(0, len(base.history), 129):
            if base.history[at + 28] == CONSENT:
                self.grant_id[get(base.history, at + 53)] = get(base.history, at)
        self.priority = get(base.source, 80)
        super().__init__(base, limits)

    def budget(self):
        super().budget()
        alive = sum(v != 3 for v in self.status.values())
        capacity = min(get(self.base.source, 96), self.limits.agenda)
        counters(self.last, self.rev, len(self.live) + len(self.offers)
                 + len(self.confirmed) + bool(self.seat), alive, len(self.live),
                 self.tick, self.priority, capacity)
        self.reserve += 108 * alive
        self.used = replace(self.used, agenda=self.used.agenda + 108 * alive)
        require(self.used.agenda <= capacity, 'life reserve')
        fits(self.used, self.limits)

    def image(self):
        save = bytearray(self.base.save)
        for p, at in self.offset.items():
            save[at] = self.status[p]
        annex = pack('<I', 2) + self.base.annex[4:]
        return frame(self.base.source, bytes(save), annex, self.edges, self.rev,
                     self.tail, self.last, self.tick, self.drained)

    def accept(self, idx, e):
        raise Invalid('only staged transactions')

    def by_source(self, fact):
        require(self.base.trusted.get(fact.source_id) == fact, 'source')
        return self.prepare(self.facts.get(fact.source_id, self.last + 1), fact)

    def prepare(self, idx, event, fail=None, allowance=MAX):
        if idx in self.receipts:
            self.retry(idx, event)
            return self, self.raw[idx]
        draft = deepcopy(self)
        draft._append(idx, event, fail, allowance)
        draft.budget()
        if fail == 'reserved':
            raise MemoryError
        return draft, draft.raw[idx]

    def _append(self, idx, e, fail, allowance):
        require(idx == self.last + 1 <= MAX and self.tick <= e.tick <= MAX
                and (self.tick < e.tick or not self.priority), 'frontier')
        self.offers = {k: v for k, v in self.offers.items() if v.until > e.tick}
        before = self.rev
        if isinstance(e, Fact):
            self._apply_fact(idx, e, fail, allowance)
            require(self.rev <= MAX, 'revisions')
            record = e.encode(idx, before, self.rev)
        else:
            self._ordinary(idx, e)
            self.rev += 2 * (e.op in (OPEN, END))
            require(self.rev <= MAX, 'revisions')
            record = e.encode(idx, before)
            self.work[idx] = 1 + self.rev - before
            require(self.work[idx] <= allowance, 'work')
            self.pages[idx] = ((1, self.rev - before, 0, 0),)
        self.receipts[idx], self.raw[idx] = e, record[-36:]
        self.tail += record
        self.last, self.tick, self.priority, self.drained = idx, e.tick, 0, True

    def _apply_fact(self, idx, e, fail, allowance):
        require(e.actor == 7 and e.authority == 41 and e.provenance == 900
                and e.source_id > 0 and e.kind in TARGET
                and self.base.trusted.get(e.source_id) == e, 'source')
        require(e.source_id not in self.facts and e.subjects
                and tuple(sorted(set(e.subjects))) == e.subjects, 'identity')
        affected = set(e.subjects)
        allowed = {DEATH: (1, 2), AWAY: (1,), BACK: (2,)}[e.kind]
        require(all(self.status.get(p) in allowed for p in affected), 'lifecycle')
        # Derive the union from the pre-state. No caller-supplied effect list.
        lost = affected if e.kind == DEATH else set()
        pairs = sorted(pair for pair in self.live if lost.intersection(pair))
        offers = {i for i, o in self.offers.items() if lost.intersection(o.pair)}
        votes = {v for (i, _), v in self.votes.items() if i in offers}
        # All institutional declarations of this fixture concern PAIR.
        claims = set(self.claims) if lost.intersection(PAIR) else set()
        grants = {self.grant_id[i] for i in self.confirmed & claims}
        groups = [pairs] + [sorted(s) for s in (offers, votes, claims, grants)]
        events = [(kind, key) for kind, keys in enumerate(groups) for key in keys]
        effects = [(p, None) for p in e.subjects]
        for a, b in pairs:
            effects.extend(((a, b), (b, a)))
        require(len(effects) <= MAX - self.rev, 'revisions')
        self.work[idx] = 1 + len(effects) + len(events)
        require(self.work[idx] <= allowance, 'work')
        self.facts[e.source_id] = idx
        pages = []
        invalid = [[], [], [], []]
        for start in range(0, max(len(effects), len(events)), 64):
            if start and fail == 'between':
                raise MemoryError
            writes = effects[start:start+64]
            updates = events[start:start+64]
            pages.append((int(not start), len(writes), len(updates), 0))
            for a, b in writes:
                if b is None:
                    self.status[a] = TARGET[e.kind]
                    if fail == 'life':
                        raise MemoryError
                else:
                    self.edges.remove((a, 51, b))
                    if fail == 'edge':
                        raise MemoryError
                self.rev += 1
            for kind, key in updates:
                if kind == 0:
                    self.extinct[key, self.live.pop(key)] = idx
                    self.previous[key] = idx
                else:
                    invalid[kind-1].append(key)
                    if kind == 1:
                        del self.offers[key]
                    elif kind == 3:
                        del self.claims[key]
                        self.confirmed.discard(key)
        if e.kind == DEATH:
            self.invalid[idx] = tuple(map(tuple, invalid))
        self.pages[idx] = tuple(pages)
        if fail == 'rights':
            raise MemoryError

    def _ordinary(self, idx, e):
        if e.op == NOTICE and e.reason == 5:
            require((e.pair, e.x, e.actor) in self.base.channels and e.actor == 7
                    and e.pair == PAIR and e.x == SCOPE and not (e.terms or e.until)
                    and self.extinct.get((e.pair, e.interval)) == e.basis, 'disclosure')
            require(not e.y or e.y == self.seat, 'seat')
            if e.y > self.base.cut:
                require(self.seat_interval(e.y) == e.interval, 'seat interval')
            key = (e.pair, e.interval, e.basis, e.x, e.y)
            require(key not in self.notices, 'duplicate notice')
            self.notices[key] = idx
            effective = self.receipts[e.basis].tick
            self.docs.append(('notice', 5, effective, e.tick))
            self.learned.setdefault(REGISTRAR, []).append((e.pair, effective, e.tick))
            return
        require(self.status.get(e.actor) == 1, 'inactive actor')
        if e.op not in (CLOSE, CORRECT, NOTICE):
            require(all(self.status.get(p) != 3 for p in e.pair), 'dead party')
        if e.op in (DECLARE, CONSENT, REGISTER, CLOSE, NOTICE, CORRECT):
            require(e.pair == PAIR, 'document scope')
        require(not any(isinstance(self.receipts.get(i), Fact) for i in e.links()),
                'fact is not a personal act')
        super().transition(idx, e)
        if e.op == CONSENT and e.terms == 1:
            self.grant_id[e.basis] = idx

    def view(self, viewer, plane):
        if self.status.get(viewer) != 1:
            return None
        if plane == 'known':
            return tuple(self.learned.get(viewer, ()))
        if plane == 'registry' and viewer in (*PAIR, REGISTRAR):
            return tuple(row if row[0] == 'notice' else (row[0], row[-1]) for row in self.docs)
        return None


def restore(base, image, limits=Limits()):
    _, tail = envelopes(image, 19)
    state = Witness(base, limits)
    require(tail.startswith(base.history), 'prefix')
    pos = len(base.history)
    while pos < len(tail):
        idx, event, pos = read(tail, pos)
        state, _ = state.prepare(idx, event)
    require(state.image() == image, 'recapture')
    return state
