"""Controlled protocol inputs, with literal agenda IDs. Never NPC scripts."""
from wire import (Event, OFFER, YES, NO, REVOKE, OPEN, END, NOTICE, CORRECT,
                  DECLARE, CONSENT, REGISTER, CLOSE, PAIR)

BREAK = Event(END, 6, 1, reason=1)
RETRACT = Event(CONSENT, 6, 1, basis=4, terms=2)
FRESH = [
    Event(OFFER, 7, 2, terms=1, until=12),
    Event(YES, 8, 2, basis=4),
    Event(YES, 9, 1, basis=4),
    Event(OPEN, 10, 2, basis=4, x=6, y=5),
]
RACE = [
    Event(OFFER, 7, 1, terms=1, until=14),
    Event(OFFER, 7, 2, terms=1, until=14),
    Event(YES, 8, 1, basis=4),
    Event(YES, 8, 2, basis=5),
    Event(YES, 8, 2, basis=4),
    Event(YES, 8, 1, basis=5),
]
WIN_A = Event(OPEN, 9, 1, basis=4, x=6, y=8)
WIN_B = Event(OPEN, 9, 2, basis=5, x=9, y=7)
REVOKED = RACE + [Event(REVOKE, 9, 2, basis=8)]
DOCUMENT = FRESH + [
    Event(NOTICE, 11, 2, reason=1, interval=7, basis=7, x=7),
    Event(DECLARE, 12, 2, x=8, terms=1),
    Event(CONSENT, 13, 1, basis=9, terms=1),
    Event(REGISTER, 14, 5, basis=9),
    Event(END, 15, 2, interval=7, reason=1),
    Event(OFFER, 16, 1, terms=1, until=22, basis=12),
    Event(YES, 17, 1, basis=13),
    Event(YES, 18, 2, basis=13),
    Event(OPEN, 19, 1, basis=13, x=14, y=15),
    Event(NOTICE, 23, 1, reason=2, interval=7, basis=12, x=7, y=11),
    Event(CLOSE, 26, 5, basis=11, x=17),
]
LATE = [
    BREAK,
    Event(OFFER, 7, 2, terms=1, until=13, basis=7),
    Event(YES, 8, 1, basis=8),
    Event(YES, 9, 2, basis=8),
    Event(OPEN, 10, 2, basis=8, x=9, y=10),
    Event(NOTICE, 12, 2, reason=2, basis=7, x=7, y=6),
    Event(CORRECT, 19, 5, reason=3, basis=12, x=7, y=6),
]
RENEW = [
    Event(NOTICE, 6, 1, reason=4, x=7),
    Event(DECLARE, 7, 2, x=6, terms=1),
    Event(CONSENT, 8, 1, basis=7, terms=1),
    Event(REGISTER, 9, 5, basis=7),
]


def histories(pair):
    return [Event(END, 6, pair[0], pair, reason=1),
            Event(OFFER, 7, pair[0], pair, terms=1, until=12, basis=4),
            Event(YES, 8, pair[0], pair, basis=5),
            Event(YES, 9, pair[1], pair, basis=5),
            Event(OPEN, 10, pair[0], pair, basis=5, x=6, y=7)]


# origin / acts / independent final active intervals / remaining guaranteed bytes
CASES = {
    'empty': ('empty', [], {}, 0),
    'absent': ('unlinked', [], {}, 129),
    'declared': ('declared', [], {PAIR: 0}, 140),
    'legacy': ('live', [], {PAIR: 0}, 140),
    'left': ('live', [BREAK], {}, 0),
    'right': ('live', [Event(END, 6, 2, reason=1)], {}, 0),
    'A': ('double', histories(PAIR), {PAIR: 8, (4, 5): 0}, 289),
    'B': ('double', histories((4, 5)), {PAIR: 0, (4, 5): 8}, 289),
    'old-vote': ('pending', [BREAK, RETRACT], {}, 0),
    'old-reverse': ('pending', [RETRACT, BREAK], {}, 0),
    'exact': ('914', [BREAK, RETRACT], {}, 0),
    'exact-reverse': ('914', [RETRACT, BREAK], {}, 0),
    'plus': ('915', [BREAK, RETRACT], {}, 0),
    'queued': ('queued', [Event(REGISTER, 5, 5, basis=4), BREAK, RETRACT], {}, 0),
    'renew': ('pending', RENEW, {PAIR: 0}, 398),
    'late': ('registered', LATE, {PAIR: 11}, 278),
    'document': ('free', DOCUMENT, {PAIR: 16}, 149),
    'seat-only': ('registered', [Event(CLOSE, 6, 5, basis=6)], {PAIR: 0}, 140),
    'race-a': ('free', RACE + [WIN_A], {PAIR: 10}, 149),
    'race-b': ('free', RACE + [WIN_B], {PAIR: 10}, 149),
    'withdraw': ('free', REVOKED + [WIN_B], {PAIR: 11}, 149),
    'negative': ('free', [FRESH[0], Event(NO, 8, 1, basis=4)], {}, 0),
    'cancel': ('free', [FRESH[0], Event(REVOKE, 8, 2, basis=4)], {}, 0),
}
