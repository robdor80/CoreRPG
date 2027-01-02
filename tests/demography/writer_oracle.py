"""Private W14/W18 reference. No access to Core state, RNG or codec."""
from pathlib import Path
import subprocess
import sys
import struct
from types import SimpleNamespace
from dmp_seed_oracle import h, p, u, rec, vec, records, must_fail, require, descriptor, sign, validate_provider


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


# The sample number is a test label only. It never enters a signed object.
FIELDS = """sample eid tick pub prefix last rev present due priority frontier
kind change principal actor authority provenance serial rule version unit attempt
expiry pid generation cause key num den minimum maximum why control through
observed effective limit mask scope target consent epoch admitted previous
publication exists prior_due prior_priority prior_id""".split()
ZERO = bytes(32)
DESC = descriptor()


def inputs(values):
    nums = iter(map(int, values))
    r = SimpleNamespace(**{key:next(nums) for key in FIELDS})
    r.people = [next(nums) for _ in range(next(nums))]
    r.roles = [(next(nums),next(nums),next(nums)) for _ in range(next(nums))]
    r.outcomes = [(next(nums),next(nums),next(nums),next(nums)) for _ in range(next(nums))]
    require(next(nums, None) is None and 0 < len(r.roles) <= 16, "witness length")
    return r


def prefix(r, admission=False):
    if admission:
        return p("3QBQBQ", r.admitted,r.previous,r.publication,r.exists,r.prior_due,r.prior_priority,r.prior_id)
    return p("3QBQBQ", r.prefix,r.last,r.pub-1,r.present,r.due,r.priority,r.frontier)


def automatic(r):
    return r.kind == 4 or r.why in (2,3,4)


def grant(r):
    bit = 1 << (r.kind-1)
    require(bit & r.mask and r.scope in (0,r.unit) and r.target in (0,r.rule), "grant")
    require(not automatic(r) or (r.serial == r.eid and not r.consent and not r.people), "standing")
    return p("4QIQQBB", r.principal,r.actor,r.authority,r.provenance,r.mask,r.scope,r.target,0,r.consent)


def admission(r, seal):
    # Captured by the registry before Stage::process. No assigned request
    # ID, result, schedule, draw or later checkpoint enters this object.
    if automatic(r):
        return b""
    persons = [] if r.kind == 5 else [r.actor] if r.change == 3 else [role[2] for role in r.roles]
    require(r.people == persons and (r.change != 3 or r.mask & 256), "consent")
    command = p("BB7QI", r.kind,r.change,r.serial,r.unit,0 if r.kind == 1 else r.attempt,
                r.pid if r.kind == 3 else 0,r.generation,r.key,r.rule,r.version)
    roles = p("I",len(r.roles))+b"".join(p("IIQ",*x) for x in r.roles)
    people = p("I",len(persons))+b"".join(p("Q",x) for x in persons)
    return (b"CRPGA14A"+p("I",1)+seal+grant(r)+p("3Q",r.tick,r.rev,r.epoch)+prefix(r,True)+
            command+p("qI",r.num,r.den)+roles+people)


def resolve(r, start):
    require(start is not None and start.kind == 2 and
            (start.eid, start.attempt, start.rule, start.version, start.unit) ==
            (r.pid, r.attempt, r.rule, r.version, r.unit), "process origin")
    require(r.observed in (1,2,3,4) and r.cause == (r.control or r.pid), "trigger origin")
    latest = start.tick+start.maximum
    require(r.tick <= latest and r.generation >= 1, "window")
    effective = r.observed
    for trigger, _, kind, extension in r.outcomes:
        if trigger == r.observed and kind == 3:
            require(trigger in (2,3), "continuation")
            if r.generation-1 >= r.limit or extension > latest-r.tick:
                effective = 4
    require(r.effective == effective and any(o[0] == effective for o in r.outcomes), "OutcomeSet")
    return effective


def signed_admission(data):
    return data+sign(0,b"CRPGDMP2-ADMIT14-v1"+data,DESC) if data else b""


def intention(r, seal, prior, approval, care, start):
    require(r.eid == r.last+1 and r.cause < r.eid and r.control < r.eid, "future cause")
    require((r.kind == 5) == bool(r.why) and (r.kind == 1) == (prior == ZERO), "attempt")
    if r.kind == 5:
        require(r.why in (1,2,3,4) and r.attempt == r.cause and not r.pid and not r.generation, "cancel")
        require(bool(r.control) == (r.why == 3) and bool(care) == (r.why == 4), "cancel context")
        require(r.through == (r.expiry+1 if r.why == 2 else r.through if care else 0), "expiry")
        if care:
            require(r.through > r.expiry and r.through == r.tick+2, "care span")
    if approval and r.change != 3:
        require(prefix(r,True) == prefix(r), "admission drift")
    observed, effective = (r.observed,resolve(r,start)) if r.kind == 4 else (0,0)
    # The approved command has process=0 on start. The assigned key belongs
    # only to the act, never to the pre-admission command.
    pid = r.pid if r.kind in (3,4) else 0
    return (b"CRPGI14A"+p("I",1)+seal+grant(r)+p("B5Q",automatic(r),r.eid,r.tick,r.pub,r.rev,r.serial)+
            prefix(r)+p("BBQQI5Q",r.kind,r.change,r.unit,r.rule,r.version,r.attempt,r.expiry,pid,r.generation,r.cause)+
            p("QqI",r.key,r.num,r.den)+p("2QB3QBB",r.minimum,r.maximum,r.why,r.control,r.through,
            r.expiry+1 if r.kind == 5 else 0,observed,effective)+prior+
            (h(approval) if approval else ZERO)+(h(care) if care else ZERO))


def reference(intent):
    return h(b"CRPGDMP2-INTENT14-v1"+intent)


def role_proofs(r, ref):
    if automatic(r) or r.kind == 5:
        return []
    return [(role, h(b"CRPGDMP2-ROLE14-v1"+ref+p("IIQ",*role))) for role in r.roles if role[2] in r.people]


def canonical(r, ref):
    roles = p("I",len(r.roles))
    proofs = dict(role_proofs(r,ref))
    for role, ordinal, who in r.roles:
        roles += p("IIBQQ",role,ordinal,1,who,1)+bytes(33)+proofs.get((role,ordinal,who), ZERO)
    if r.kind == 1:
        param = p("2Q",r.unit,r.expiry)+roles+ref
    elif r.kind == 2:
        param = p("3Q",r.attempt,r.tick+r.minimum,r.tick+r.maximum)+roles+ref
    elif r.kind == 3:
        param = p("BQQqI",r.change,r.tick,r.key,r.num,r.den)+roles+ref
    elif r.kind == 4:
        param = p("BQQI",r.effective,r.cause,r.generation,r.effective)
    else:
        param = p("Q",r.attempt)+ref
    require(len(param) == (0,52+90*len(r.roles),60+90*len(r.roles),65+90*len(r.roles),21,40)[r.kind], "B4")
    common = p("3Q4B",r.eid,r.tick,r.actor,2,14,bool(r.cause),0)
    body = p("B8QII",r.kind,0 if r.kind == 2 else r.pid,r.generation,r.serial,r.rule,
             r.principal,r.authority,r.provenance,r.rev,r.version,len(param))+param
    return request(1,r.actor,r.principal,r.serial,r.rev,common+body+(p("QB",r.cause,2) if r.cause else b""))


def act(r, raw, ref):
    proofs = role_proofs(r,ref)
    return (p("6QIQQII",r.pub,r.actor,r.principal,r.authority,r.provenance,r.rule,r.version,
              r.eid,r.tick,1<<(r.kind-1),len(proofs))+
            b"".join(p("IIQ",*role)+proof for role,proof in proofs)+h(raw))


def result(r, values):
    after, outcome, quantity, checkpoint, complete, *steps = values
    if r.change == 3:
        require(r.eid < checkpoint < complete and len(steps) == 10, "care order")
        t,owner,op,before,end,t2,owner2,op2,before2,end2 = steps
        require(r.tick < t == t2 and r.eid < owner == owner2 < checkpoint and
                (op,op2) == (8,9) and r.rev == before < end <= before2 == end2, "704")
    else:
        require(not steps and not checkpoint and not complete, "unexpected care")
    if r.kind == 4:
        require(any(o[:2] == (r.effective,outcome) for o in r.outcomes), "outcome outside set")
    return p("QIIQQI",after,outcome,quantity,checkpoint,complete,len(steps))+b"".join(p("Q",v) for v in steps)


def bundle(r, raw, intent, approval, context, receipt):
    ref = reference(intent)
    auth = sign(0,b"CRPGDMP2-BIND14-v1"+intent,DESC)
    body = act(r,raw,ref)
    require(len(body) == 108+48*len(role_proofs(r,ref)), "authority width")
    stamp = sign(1,b"CRPGDMP2-ACT14-v1"+ref+h(auth)+body+p("QBQQ",r.tick,2,r.eid,r.pub),DESC)
    evidence = vec([approval,context,intent,auth,body,stamp,receipt])
    return evidence+sign(2,b"CRPGDMP2-TEST14-v1"+h(raw)+evidence,DESC)


def inverse(intent, approval):
    # Parse the provider bytes, including the original command, independently
    # of the live process row. Widths include neither Record nor signatures.
    require(len(intent) == 530 and intent[:12] == b"CRPGI14A"+p("I",1), "intent layout")
    actor = struct.unpack_from("<4QIQQBB",intent,172)
    system,eid,tick,pub,rev,serial = struct.unpack_from("<B5Q",intent,226)
    kind,change,unit,rule,version,attempt,expiry,pid,gen,cause = struct.unpack_from("<BBQQI5Q",intent,309)
    rate = struct.unpack_from("<QqI",intent,371)
    require(eid and pub and serial and rate[2] and cause < eid, "assigned key")
    if system:
        require(not approval and kind in (4,5) and eid == serial and not actor[-1], "system proof")
        return rate
    require(len(approval) >= 422 and approval[:12] == b"CRPGA14A"+p("I",1) and
            approval[12:226] == intent[12:226], "admission seal")
    at, revision, epoch = struct.unpack_from("<3Q",approval,226)
    require((at,revision) == (tick,rev), "admission point")
    command = struct.unpack_from("<BB7QI",approval,292)
    require(command == (kind,change,serial,unit,0 if kind == 1 else attempt,
                        pid if kind == 3 else 0,gen,rate[0],rule,version), "original command")
    require(struct.unpack_from("<qI",approval,354) == rate[1:], "original fraction")
    n = u(approval,366)
    require(1 <= n <= 16 and len(approval) >= 406+16*n, "role count")
    m = u(approval,370+16*n)
    require(m <= n and len(approval) == 406+16*n+8*m, "approval framing")
    return rate


def provider_key(r, raw):
    # Resolve carries no H. Look up the assigned publication, independently
    # of the expected intent or any inferred result.
    if r.kind == 4:
        return (r.lineage, r.pub, r.eid)
    offset = len(raw)-(9 if r.cause else 0)
    return raw[offset-32:offset]


def recover(r, raw, store, expected, receipt):
    key = provider_key(r,raw)
    require(key in store, "missing intent")
    packed = store[key]
    proof, mac = packed[:-64], packed[-64:]
    require(mac == sign(2,b"CRPGDMP2-TEST14-v1"+h(raw)+proof,DESC), "evidence")
    approval, care, intent, auth, body, stamp, observed = records(proof,7)
    for value in (approval,care):
        if value:
            require(value[-32:] == sign(0,b"CRPGDMP2-ADMIT14-v1"+value[:-32],DESC), "approval")
    require(len(intent) == 530 and intent[12:44] == r.lineage, "lineage or seal generation")
    ref = reference(intent)
    if r.kind == 4:
        require(key == (intent[12:44],u(intent,243,8),u(intent,227,8)), "resolution index")
    else:
        require(key == ref, "wrong reference")
    require(intent == expected and observed == receipt, "prefix or receipt")
    require(intent[-64:] == (h(approval) if approval else ZERO)+(h(care) if care else ZERO), "approval link")
    require(auth == sign(0,b"CRPGDMP2-BIND14-v1"+intent,DESC), "intent")
    require(body == act(r,raw,ref) and stamp == sign(1,b"CRPGDMP2-ACT14-v1"+ref+h(auth)+body+
            p("QBQQ",r.tick,2,r.eid,r.pub),DESC), "act or exactRequest")
    require(raw == canonical(r,ref), "request inverse")
    rate = inverse(intent,approval)
    require(rate == (r.key,r.num,r.den), "original rate")
    return rate


def vectors(data):
    seals, rows, outcomes, moves = {}, {}, {}, []
    for line in data:
        tag, *v = line.split()
        if tag == "SEAL":
            case, generation, native, binding, catalog, manifest = v
            seal = p("Q16sQ",9,bytes.fromhex(native),int(generation))+bytes.fromhex(binding+catalog+manifest)+h(DESC)
            require(len(seal) == 160 and int(case) not in seals, "seal")
            seals[int(case)] = seal
        elif tag == "INPUT":
            r = inputs(v)
            require((r.sample,r.eid) not in rows, "duplicate cut")
            rows[r.sample,r.eid] = r
        elif tag == "RESULT":
            case, eid, *values = map(int,v)
            outcomes[case,eid] = values
        elif tag == "MOVE":
            moves.append(list(map(int,v)))
    require(rows.keys() == outcomes.keys() and len(rows) == 58 and len(moves) == 3, "missing witness")
    refs, saved, requests, stores = {}, {}, [], {}
    for (case,eid),r in sorted(rows.items()):
        seal = seals[case]
        r.lineage = seal[:32]
        prior = ZERO if r.kind == 1 else refs[case,r.attempt]
        approval = signed_admission(admission(r,seal))
        context = b""
        if r.why == 4:
            # The registry approved care before the foreign expiry. Reference
            # that input only. Never cite the future 704 as a cause.
            owner, = [x for x in rows.values() if x.sample == case and x.change == 3 and
                      x.admitted == r.prefix and x.previous == r.last and x.tick == r.tick]
            require(prefix(owner,True) == prefix(r) and owner.cause != eid and
                    owner.frontier == eid and owner.prefix == r.prefix+1, "intervening expiry")
            context = signed_admission(admission(owner,seal))
        start = rows.get((case,r.pid))
        intent = intention(r,seal,prior,approval,context,start)
        ref = refs[case,eid] = reference(intent)
        raw = canonical(r,ref)
        receipt = result(r,outcomes[case,eid])
        packed = bundle(r,raw,intent,approval,context,receipt)
        store = stores.setdefault(case,{})
        key = (seal[:32],r.pub,eid) if r.kind == 4 else ref
        require(key not in store, "duplicate provider key")
        store[key] = packed
        recover(r,raw,store,intent,receipt)
        must_fail(recover,r,raw,{},intent,receipt)
        must_fail(recover,r,raw,{key:packed[:-1]},intent,receipt)
        if r.kind == 4:
            for other in ((ZERO,r.pub,eid),(r.lineage,r.pub+1,eid),(r.lineage,r.pub,eid+1)):
                must_fail(recover,r,raw,{other:packed},intent,receipt)
        must_fail(recover,r,raw,store,intent,receipt+b"x")
        saved[case,eid] = (r,raw,store,intent,receipt)
        requests.append((f"W14-{case}-{eid}",raw,packed))
    for target,foreign in (((16,2),(17,2)),((2,2),(2,3)),((15,1),(15,3)),((12,2),(13,2)),((14,4),(15,4))):
        r,raw,store,intent,receipt = saved[target]
        _,other,external,_,_ = saved[foreign]
        must_fail(recover,r,other,external,intent,receipt)
    # Same approved roles, window, seal and fraction. Only the two H
    # references in the request may differ.
    left, right = saved[16,2][1], saved[17,2][1]
    require(seals[16] == seals[17] and refs[16,2] != refs[17,2] and
            left[:-73] == right[:-73] and left[-9:] == right[-9:], "alias")
    for case in (16,17):
        r,raw,store,intent,receipt = saved[case,2]
        require(recover(r,raw,store,intent,receipt) == (1 if case == 16 else 5,1,1), "alias key")
        for field in ("epoch","admitted","previous","publication","prior_id","attempt"):
            changed = SimpleNamespace(**vars(r))
            setattr(changed,field,getattr(r,field)+1)
            forged = signed_admission(admission(changed,seals[case]))
            alt = intent[:-64]+h(forged)+ZERO
            substitute = canonical(r,reference(alt))
            signed = bundle(r,substitute,alt,forged,b"",receipt)
            must_fail(recover,r,substitute,{reference(alt):signed},intent,receipt)
        loss = rows[case,6]
        require((loss.observed,loss.effective) == (2,4), "biological loss")
        must_fail(resolve,SimpleNamespace(**{**vars(loss),"effective":2}),r)
    require({r.why for r in rows.values() if r.kind == 5} == {1,2,3,4}, "cancellation matrix")
    require(rows[15,5].admitted == 3 and rows[15,5].prefix == 4 and rows[15,5].cause == 2, "704 prefix")
    for key,field in (((15,5),"cause"),((13,2),"through"),((14,4),"control"),((15,4),"through")):
        r = rows[key]
        changed = SimpleNamespace(**vars(r))
        setattr(changed,field, r.eid+1 if field == "cause" else 0)
        must_fail(intention,changed,seals[r.sample],refs[r.sample,r.attempt],b"",b"context" if r.why == 4 else b"",None)
    for position in (3,4,6,7,11,12):
        changed = outcomes[15,5].copy()
        changed[position] = 0
        must_fail(result,rows[15,5],changed)
    for v in moves:
        case, ordinal, actor, principal, authority, provenance, serial, person, src, dst, typ, tick, rev, epoch, n, last, pub, *front = v
        payload = p("3Q",person,src,dst)
        intent = b"CRPGI18A"+seals[case]+p("13Q",actor,principal,authority,provenance,serial,typ,tick,rev,epoch,n,last,pub,ordinal)+p("BQBQ",*front)+payload
        proof = h(intent)
        raw = request(6,actor,principal,serial,rev,payload+proof)
        requests.append((f"W18-{serial}",raw,intent+sign(0,intent,DESC)))
    return requests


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
    require(frozen == [name+" "+raw.hex()+" "+proof.hex() for name, raw, proof in vectors(data)], "B4 drift")
    check_roles()
    print("58 W14 + 3 W18, 4 cancellation causes, alias, 2->4, 704, ACK, 3 fixture widths, 6 compensating pairs PASS")


if __name__ == "__main__":
    check(sys.argv[1])
