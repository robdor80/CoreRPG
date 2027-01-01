"""Private W14/W18 reference. No access to Core state, RNG or codec."""
from pathlib import Path
import subprocess
import sys
from dmp_seed_oracle import h, p, rec, require, descriptor, sign, validate_provider


def expected():
    acts = []
    for cycle in range(1, 12):
        def event(eid, tick, kind, before, after, cause, rate=0, change=0,
                  trigger=0, draws=0, care=False, schedules=0):
            num = (0, 1, 2, 0)[rate]
            acts.append((cycle, eid, tick, eid+schedules, eid-1, kind, change,
                         0 if kind == 1 else 2, before, after, cause, eid, rate, num,
                         1, trigger, trigger, draws, 9 if care else 0, 10 if care else 0))
        event(1, 1, 1, 0, 0, 0)
        if cycle in (1, 5, 10):
            event(2, 1, 2, 0, 1, 1, trigger=1, draws=1 if cycle == 10 else 2)
            continue
        event(2, 1, 2, 0, 1, 1, rate=3 if cycle == 11 else 1)
        if cycle in (2, 6):
            event(3, 2, 3, 1, 2, 2, rate=3, change=1)
            event(4, 4, 3, 2, 3, 2, rate=2, change=1)
            event(5, 7, 4, 3, 3, 2, trigger=1, draws=2)
        elif cycle in (3, 4):
            event(5, 7, 4, 1, 2 if cycle == 3 else 1, 4, trigger=2, draws=1)
            if cycle == 3:
                event(6, 10, 4, 2, 2, 2, trigger=1, draws=2)
        elif cycle == 7:
            event(3, 2, 3, 1, 2, 2, change=3, care=True)
            event(11, 7, 4, 2, 2, 2, trigger=1, draws=2, schedules=7)
        elif cycle in (8, 9):
            event(3, 6, 4, 1, 1, 2, trigger=3, draws=1)
        else:
            event(3, 13, 4, 1, 1, 2, trigger=4, draws=1)
    return acts


def request(route, actor, principal, serial, revision, payload):
    return p("B7QI", route, 9, actor, principal, 7, 97, serial, revision, 14 if route == 1 else 18) + rec(payload)


def vectors():
    # Test-only opaque consent references. Bind the key AND fraction for
    # start without silently adding a field to the existing B4 parameter.
    for row in expected():
        cycle, eid, tick, pub, prefix, kind, change, pid, gen, _, cause, serial, key, num, den, _, trigger, *_ = row
        role = 2 if cycle in (7, 8, 9) else 3
        actor, principal = (1, 12) if kind == 4 else (2, 13)
        revision = 4 + 2 * int(eid >= 5 and cycle in (3, 4, 7))
        ctx = p("11Q", cycle, eid, tick, pub, prefix, serial, role, gen, key, num, den)
        consent = h(b"FIXTURE-W14" + ctx)
        roles = p("IIIBQQ", 1, 1, 0, 1, role, 1) + bytes(33) + h(b"FIXTURE-ROLE" + ctx)
        if kind == 1:
            param = p("QQ", 1, tick) + roles + consent
        elif kind == 2:
            earliest = 1 if not key else 4 if role == 2 else 3
            param = p("3Q", 1, earliest, 13 if key else 1) + roles + consent
        elif kind == 3:
            param = p("BQQqI", change, tick, key, num, den) + roles + consent
        else:
            # One set per trigger in this pack. Never use the selected outcome.
            param = p("BQQI", trigger, cause, gen, trigger)
        require(len(param) == (0, 142, 150, 155, 21)[kind], "parameter width")
        common = p("3Q4B", eid, tick, actor, 2, 14, int(bool(cause)), 0)
        body = p("B8QII", kind, 0 if kind == 2 else pid, gen, serial, 10, principal, 7, 97,
                 revision, 1, len(param)) + param
        raw = common + body + (p("QB", cause, 2) if cause else b"")
        yield f"W14-{cycle}-{eid}", request(1, actor, principal, serial, revision, raw)
    for serial, src, dst in ((51, 1, 2), (52, 2, 0), (53, 0, 1)):
        payload = p("3Q", 2, src, dst)
        proof = h(b"FIXTURE-W18" + p("Q", serial) + payload)
        yield f"W18-{serial}", request(6, 1, 12, serial, 4, payload + proof)


def check_roles():
    desc = descriptor()
    widths = validate_provider(desc)
    # Exercise role separation and component accounting with a public test
    # provider. This checks sizing, not a tag15 publication or HOST signature.
    planned = (483, widths[0], 108, widths[1], widths[2])
    actual = [bytes(483), sign(0, b"intent", desc), bytes(108),
              sign(1, b"act", desc), sign(2, b"proof", desc)]
    require(tuple(map(len, actual)) == planned, "provider width")
    size = 32 + sum(planned)
    require(len(rec(p("Q", 1) + b"".join(map(rec, actual)))) == size, "bundle width")
    for pos in (1, 3, 4):
        for other in (1, 3, 4):
            if pos == other:
                continue
            bad = actual.copy()
            bad[pos] = bad[pos][1:]
            bad[other] += b"\0"
            require(sum(map(len, bad)) + 32 == size and tuple(map(len, bad)) != planned, "offsetting drift")


def check(exe):
    data = subprocess.check_output([exe, "writers"], text=True).splitlines()
    actual = [tuple(map(int, row.split()[1:])) for row in data if row.startswith("ACT ")]
    require(actual == expected(), "unexpected W14 transition")
    frozen = Path(__file__).with_name("writer_golden.txt").read_text("ascii").splitlines()
    require(frozen == [name+" "+raw.hex() for name, raw in vectors()], "B4 drift")
    check_roles()
    print("36 W14 events, 39 B4 reference requests, 3 fixture widths, 6 compensating pairs PASS")


if __name__ == "__main__":
    check(sys.argv[1])
