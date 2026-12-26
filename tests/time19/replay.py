"""Finite witness checker for the closed vectors. Input acts are controlled
primitives. This cannot generate a decision or change a Core campaign.
"""
from dataclasses import dataclass
from hashlib import sha256
from wire import (MAX, MIB, PROFILE, PAIR, SCOPE, REGISTRAR, OFFER, YES, NO,
                  REVOKE, OPEN, END, NOTICE, CORRECT, DECLARE, CONSENT,
                  REGISTER, CLOSE, Event, get, graph, envelopes, require,
                  descriptor, frame, decode)


@dataclass(frozen=True)
class Limits:
    agenda: int = 64 * MIB
    typed: int = 64 * MIB
    origins: int = 32 * MIB
    root: int = 256 * MIB
    relations: int = 1_000_000


def fits(used, limits):
    for name in vars(used):
        require(0 <= getattr(used, name) <= min(getattr(limits, name), getattr(Limits(), name)), name)


def room(last, rev, holds, active):
    require(0 <= holds <= MAX - last and 0 <= active <= (MAX - rev) // 2, 'counter')


def fence(changes, protected):
    # Normalized before executing any batch. Includes resolved local targets.
    for path, target in changes:
        if path in ('apply.edge', 'admit.edge', 'action.edge', 'checkpoint.edge', 'observe.edge'):
            require(target != 51, 'protected kind')
        elif path in ('edit.life', 'policy.invalidates', 'admit.life'):
            require(target not in protected, 'holder')
        else:
            require(False, 'unclassified writer')


class Prefix:
    """One trusted TIME18 prefix supplied by core.cpp, never by the candidate."""
    def __init__(self, source, digest):
        require(sha256(source).digest() == digest, 'untrusted source')
        self.source = source
        self.save, self.tail = envelopes(source, 18)
        self.edges = set(graph(self.save))
        self.annex = descriptor(source, self.edges)
        self.cut, self.tick = get(source, 56), get(source, 32)
        self.pending = get(source, 40)
        require(not get(source, 220, 'I') and self.pending <= 1 and
                len(self.tail) == 129 * self.cut - 36 * self.pending, 'corpus')
        self.history = self.tail[93 * self.pending:]
        self.ops, self.claims, self.confirmed, self.seat = {}, {}, set(), None
        for pos in range(0, len(self.history), 129):
            row = self.history[pos:pos + 129]
            require(row[25:28] == b'\x08\0\0' and row[-36] == 1, 'trusted I3 prefix')
            idx, op, ref = get(row, 0), row[28], get(row, 53)
            self.ops[idx] = op
            if op == DECLARE:
                self.claims[idx] = get(row, 37)
            elif op == CONSENT:
                require(ref in self.claims, 'source declaration')
                if get(row, 69) == 1:
                    self.confirmed.add(ref)
                else:
                    self.confirmed.discard(ref)
            elif op == REGISTER:
                self.seat = idx
                self.confirmed.discard(ref)
                del self.claims[ref]
        if self.pending:
            row = self.tail[:93]
            require(row[28] == REGISTER and get(row, 53) in self.claims, 'corpus pending')
            self.inherited = Event(REGISTER, get(row, 8), get(row, 16), basis=get(row, 53))


class Check:
    pairs = (PAIR, (4, 5))
    end_reasons = (2,)

    def __init__(self, base, limits):
        self.base, self.limits = base, limits
        self.last, self.tick = base.cut, base.tick
        self.rev = get(base.save, 24)
        self.tail = base.tail
        self.receipts = {}
        self.edges = base.edges.copy()
        self.live = {(a, b): 0 for a, k, b in self.edges if a < b and k == 51}
        self.previous = {}
        self.offers, self.votes, self.notices = {}, {}, {}
        self.seat = base.seat
        self.claims = dict.fromkeys(base.claims)
        self.confirmed = base.confirmed.copy()
        self.docs = [('legacy', self.seat, None)] if self.seat else []
        self.docs.extend(('legacy pending', claim, None) for claim in self.claims)
        self.pending = base.pending
        self.drained = False
        self.budget()

    def budget(self):
        # The full configured agenda and all available RNG slots are already
        # in root charge. Neither a hold nor its conversion is charged twice.
        s = self.base.source
        alloc = get(s, 96)
        self.reserve = (sum(140 + 9 * bool(i) for i in self.live.values())
                        + 149 * len(self.offers) + 129 * (len(self.confirmed) + bool(self.seat)))
        agenda = len(self.tail) + 36 * self.pending + self.reserve
        require(agenda <= alloc <= 64 * MIB, 'entry_bytes')
        room(self.last, self.rev, len(self.offers) + len(self.live) +
             len(self.confirmed) + bool(self.seat), len(self.live))
        extra = len(self.base.annex)
        size = len(self.base.save) + extra + 24 * (len(self.edges) - len(self.base.edges))
        root = 228 + size + alloc + 16 * get(s, 104)
        require(root <= get(s, 120) and len(self.edges) <= get(s, 152), 'source limits')
        self.used = Limits(agenda, get(self.base.save, 96) + extra, get(self.base.save, 104),
                           root, len(self.edges))
        fits(self.used, self.limits)

    def holder_set(self):
        pairs = set(self.live) | {o.pair for o in self.offers.values()}
        if self.confirmed or self.seat:
            pairs.add(PAIR)
        return {p for pair in pairs for p in pair}

    def transition(self, idx, e):
        pair, actor, ref = e.pair, e.actor, e.basis
        require(pair in self.pairs, 'canonical holders')
        require(all(0 < i < idx for i in e.links()), 'reference')
        if e.op in (OFFER, YES, NO, REVOKE, OPEN, END, NOTICE):
            require(actor in pair, 'personal authority')
        if e.op == OFFER:
            require(pair not in self.live and self.previous.get(pair, 0) == ref
                    and e.terms == 1 and e.tick < e.until and not any((e.interval, e.x, e.y, e.reason)),
                    'stale offer')
            self.offers[idx] = e
        elif e.op in (YES, NO, REVOKE):
            require(not any((e.terms, e.until, e.interval, e.x, e.y, e.reason)), 'operand')
            target = self.receipts.get(ref)
            require(target and target.pair == pair, 'response target')
            if e.op == REVOKE:
                require(target.actor == actor and target.op in (OFFER, YES), 'revocation authority')
                original = ref if target.op == OFFER else target.basis
                require(original in self.offers, 'spent vote')
                del self.offers[original]
            else:
                require(ref in self.offers and (ref, actor) not in self.votes, 'duplicate response')
                if e.op == YES:
                    self.votes[ref, actor] = idx
                else:
                    del self.offers[ref]
        elif e.op == OPEN:
            q = self.offers.get(ref)
            require(q and q.pair == pair and actor == q.actor and pair not in self.live
                    and not any((e.terms, e.until, e.interval, e.reason))
                    and self.votes.get((ref, pair[0])) == e.x and self.votes.get((ref, pair[1])) == e.y,
                    'bilateral')
            self.live[pair] = idx
            self.offers = {k: v for k, v in self.offers.items() if v.pair != pair}
            self.edges.update(((pair[0], 51, pair[1]), (pair[1], 51, pair[0])))
        elif e.op == END:
            require(self.live.get(pair) == e.interval and e.reason == 1
                    and not any((ref, e.terms, e.until, e.x, e.y)), 'interval')
            del self.live[pair]
            self.previous[pair] = idx
            self.edges.remove((pair[0], 51, pair[1]))
            self.edges.remove((pair[1], 51, pair[0]))
        elif e.op in (NOTICE, CORRECT):
            fact = self.receipts.get(ref)
            attest = e.op == NOTICE and e.reason == 4 and not (ref or e.interval or e.y) and self.live.get(pair) == 0
            require(pair == PAIR and (attest or (fact and fact.pair == pair)) and e.x == SCOPE
                    and not (e.terms or e.until), 'disclosure scope')
            if e.op == NOTICE:
                require(attest or (fact.op in (OPEN, END) and e.reason == (1 if fact.op == OPEN else 2)
                        and e.interval == (ref if fact.op == OPEN else fact.interval)), 'effective fact')
                require(not e.y or (e.y == self.seat and fact.op == END), 'seat')
                if e.y > self.base.cut:
                    require(self.seat_interval(e.y) == e.interval, 'seat interval')
                key = (ref, e.x, e.y)
                require(key not in self.notices, 'duplicate communication')
                self.notices[key] = idx
                self.docs.append(('notice', e.reason, None if attest else fact.tick, e.tick))
            else:
                require(actor == REGISTRAR and e.reason == 3 and fact.op == NOTICE and fact.reason in self.end_reasons
                        and e.interval == fact.interval and self.seat == fact.y == e.y
                        and e.y in self.base.ops and not any(r[:3] == ("qualified", e.y, ref) for r in self.docs),
                        'rectification')
                self.docs.append(("qualified", e.y, ref, e.tick))
        else:
            self.registry(idx, e)
        self.receipts[idx] = e

    def seat_interval(self, idx):
        registration = self.receipts[idx]
        declaration = self.receipts[registration.basis]
        return self.receipts[declaration.x].interval

    def registry(self, idx, e):
        require(e.pair == PAIR and not any((e.reason, e.interval, e.y, e.until)), 'I3 shape')
        ref = e.basis
        if e.op == DECLARE:
            proof = self.receipts.get(e.x)
            require(e.actor in PAIR and proof and proof.op == NOTICE and proof.reason in (1, 4) and
                    proof.interval == self.live.get(PAIR) and not ref and e.terms == 1, 'declaration')
            self.claims[idx] = proof.interval
            self.docs.append(('declared', idx, e.tick))
        elif e.op == CONSENT:
            require(ref in self.claims and not e.x and e.actor in PAIR and
                    (e.actor == self.base.claims[ref] if ref <= self.base.cut else e.actor != self.receipts[ref].actor), 'respondent')
            if e.terms == 2:
                require(ref in self.confirmed, 'old revocation')
                self.confirmed.remove(ref)
            else:
                require(e.terms == 1 and ref not in self.confirmed and self.claims[ref] is not None
                        and self.live.get(PAIR) == self.claims[ref], 'historical consent')
                self.confirmed.add(ref)
        elif e.op == REGISTER:
            require(not self.seat and e.actor == REGISTRAR and not (e.x or e.terms)
                    and ref in self.confirmed and self.claims[ref] is not None
                    and self.live.get(PAIR) == self.claims[ref], 'unproven registration')
            self.confirmed.remove(ref)
            del self.claims[ref]
            self.seat = idx
            self.docs.append(('registered', idx, e.tick))
        elif e.op == CLOSE:
            require(ref == self.seat and e.actor in (*PAIR, REGISTRAR) and not e.terms, 'seat authority')
            if e.x:
                notice = self.receipts.get(e.x)
                require(notice and notice.op == NOTICE and notice.reason in self.end_reasons and notice.y == ref
                        and ref > self.base.cut and
                        self.seat_interval(ref) == notice.interval,
                        'wrong interval')
            self.seat = None
            self.docs.append(('closed', ref, e.tick))
        else:
            require(False, 'subtype')

    def accept(self, idx, e):
        require(e.tick >= self.tick, 'order')
        if self.pending:
            require(idx == self.last and e == self.base.inherited, 'inherited')
            record = e.encode(idx, self.rev, rejected=True)
            require(record[:-36] == self.tail[:93], 'pending bytes')
            self.tail = self.base.history + record
            self.pending = 0
        else:
            require(idx == self.last + 1 and idx <= MAX, 'agenda id')
            self.offers = {k: v for k, v in self.offers.items() if v.until > e.tick}
            self.transition(idx, e)
            self.tail += e.encode(idx, self.rev)
            self.rev += 2 * (e.op in (OPEN, END))
        self.last, self.tick, self.drained = idx, e.tick, True
        self.budget()

    def retry(self, idx, event):
        require(self.receipts.get(idx) == event, 'conflicting retry')
        return self.receipts[idx]

    def image(self):
        return frame(self.base.source, self.base.save, self.base.annex, self.edges, self.rev,
                     self.tail, self.last, self.tick, self.drained)


def candidate(base, events, limits=Limits()):
    proof = Check(base, limits)
    for event in events:
        proof.accept(proof.last + (not proof.pending), event)
    return proof


def restore(base, data, limits=Limits(), profile=PROFILE):
    require(profile == PROFILE, 'policy')
    _, tail = envelopes(data, 19)
    proof = Check(base, limits)
    if base.pending and get(data, 40):
        require(tail == base.tail, 'pending prefix')
        pos = len(tail)
    else:
        require(tail.startswith(base.history), 'inherited agenda')
        pos = len(base.history)
    while pos < len(tail):
        idx, event, pos = decode(tail, pos)
        proof.accept(idx, event)
    require(proof.image() == data, 'noncanonical or divergent root')
    return proof
