"""Private views and fault boundaries of the preflight model only."""
from hashlib import sha256
from wire import Invalid, PAIR, SCOPE, REGISTRAR, OPEN, END, require
from replay import restore


class Views:
    def __init__(self, proof, feelings, known):
        self.proof, self.feelings, self.known = proof, feelings, known
        self.grants = {}
        self.tokens = {}

    def authorize(self, who, scope, begin, end):
        self.grants[who] = (scope, begin, end, object())

    def page(self, who, plane, owner, tick, cursor=None):
        grant = self.grants.get(who)
        if plane == 'registry':
            allowed = owner == SCOPE and (who in (*PAIR, REGISTRAR) or
                (grant and grant[0] == owner and grant[1] <= tick < grant[2]))
            if not allowed:
                return None
            # Strip internal IDs, causes and gaps in the global key space.
            def public(row):
                if row[0] == 'notice':
                    return row
                return (row[0], row[-1])
            rows = tuple(map(public, self.proof.docs))
        elif plane == 'effective' and who in PAIR and owner == PAIR:
            rows = tuple((e.op, e.tick) for e in self.proof.receipts.values()
                         if e.pair == owner and e.op in (OPEN, END))
        elif plane in ('feelings', 'learned') and who == owner:
            rows = (self.feelings if plane == 'feelings' else self.known).get(owner, ())
        else:
            return None
        context = (who, plane, owner, grant)
        offset = 0
        if cursor is not None:
            entry = self.tokens.get(cursor)
            if not entry or entry[0] != context:
                return None
            offset = entry[1]
        more = None
        if offset + 1 < len(rows):
            more = object()
            self.tokens[more] = (context, offset + 1)
        return rows[offset:offset + 1], len(rows), more


def digest(b):
    return sha256(b).digest()


class Storage:
    """Injected CURRENT under the serialized C08 assumptions, no disk protocol."""
    def __init__(self, base, current, validator=restore):
        self.validate = validator
        self.base = base
        self.current = self.writer = current
        self.confirmed = digest(current)
        self.attempt = None

    def publish(self, successor, cut):
        require(self.writer is not None, 'blocked')
        if cut == 'allocate':
            raise MemoryError
        staged = bytes(bytearray(successor))
        if cut == 'stage':
            raise OSError
        if cut == 'readback':
            staged = staged[:-1]
        require(digest(staged) == digest(successor), 'readback')
        if cut == 'verify':
            raise MemoryError
        check = self.validate(self.base, staged)
        require(check.image() == staged, 'canonical')
        if cut == 'before':
            raise OSError
        self.attempt = digest(staged)
        self.writer = None
        if cut == 'replace-old':
            raise OSError
        self.current = staged
        if cut == 'replace-new':
            raise OSError
        self.confirmed, self.attempt, self.writer = digest(staged), None, staged

    def recover(self):
        require(self.writer is None and self.current is not None, 'CURRENT unavailable')
        identity = digest(self.current)
        require(identity in (self.confirmed, self.attempt), 'CURRENT unrelated')
        # The original TIME18 source has already been validated by Core.
        if self.current != self.base.source:
            self.validate(self.base, self.current)
        self.confirmed, self.attempt, self.writer = identity, None, self.current


def rejects(call):
    try:
        call()
    except Invalid:
        return
    raise AssertionError('invalid case accepted')


def cuts(base, old, new):
    for step in ('allocate', 'stage', 'readback', 'verify', 'before', 'replace-old', 'replace-new', 'ok'):
        store = Storage(base, old)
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
        if expected == old:
            store.publish(new, 'ok')
        assert store.writer == new and store.current == new
