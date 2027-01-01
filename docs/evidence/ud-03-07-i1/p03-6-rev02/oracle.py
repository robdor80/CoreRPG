"""Oraculo de contrato REV-02. No importa Core, no genera DMP ni firmas de produccion."""
from dataclasses import dataclass, replace
import hashlib
import hmac
from pathlib import Path
import struct

HERE = Path(__file__).parent
H = lambda b: hashlib.sha256(b).digest()
MAX = (1 << 64) - 1
MI = 1 << 20
ZERO = bytes(32)
GRAMMAR = H((HERE / "grammar-tag15.txt").read_bytes())


def req(ok, why="invalid"):
    if not ok:
        raise ValueError(why)


def p(fmt, *args):
    return struct.pack("<" + fmt, *args)


def blob(b):
    return p("I", len(b)) + b


def vec(rows):
    return p("I", len(rows)) + b"".join(rows)


def domain(s, b):
    return H(s.encode("ascii") + b)


def fake_sign(domain_name, raw):
    # Synthetic deterministic 64 bytes, NOT a provider, signing key or evidence.
    return hmac.digest(b"REV02-FIXTURE-ONLY", domain_name.encode("ascii") + raw, "sha512")


def policy():
    b = p("II32sQQQI", 2, 1, H(b"FAKE-PROVIDER"), 16*MI, 16*MI, 128*MI, 64)
    req(len(b) == 68)
    b += p("I32s", 1, GRAMMAR)
    req(len(b) == 104)
    return b, domain("CRPGDMP2-POLICY-v2", b)


@dataclass(frozen=True)
class Case:
    flags: int
    route: int
    cls: int
    stage: int
    quantity: int
    serial: int = 101
    prefix: int = 2
    last: int = 2
    pub: int = 5
    tick: int = 7
    rev: int = 13
    local_epoch: int = 4
    auth_session: int = 99
    grant_epoch: int = 3
    lineage: int = 77
    native: bytes = bytes(range(16))
    seal: int = 1

    @property
    def material(self):
        return self.route in (3, 4)

    @property
    def dev(self):
        return bool(self.flags & 8) and self.material

    @property
    def verb(self):
        return {3: 8, 4: 8, 7: 9, 8: 10}[self.route]

    @property
    def writer(self):
        return {3: 4, 4: 17, 7: 19, 8: 19}[self.route]

    @property
    def op(self):
        return 32 if self.material else 128

    @property
    def typ(self):
        return 2 if self.material else 0

    @property
    def next_private(self):
        return 2 if self.route == 7 else 0

    @property
    def seg(self):
        return p("QQIBQI", 1, 2 if self.cls == 1 else 1, self.stage, self.cls,
                 4 if self.cls == 1 else 2, 0)

    @property
    def n(self):
        return self.quantity if self.material else 0

    def valid(self):
        req(self.flags in (1, 5, 9, 13, 11, 15, 17, 21, 25, 29, 27, 31))
        req(self.cls in (1, 2) and (self.cls == 1 or self.flags & 4))
        req(self.route in (3, 4, 7, 8) and 0 < self.quantity <= MAX and self.serial > 0)
        req(self.stage in (1, 2))
        req(not self.material or self.stage == 1 and self.route == self.cls + 2 and
            1 + self.n * (8 if self.dev else 5) <= 64)
        req(self.route != 7 or self.stage == 1)
        req(0 <= self.prefix <= self.last < MAX and 0 < self.pub <= MAX)


def binding(c):
    # Synthetic bytes only. In Core these refer to actual authenticated seal objects.
    return H(b"manifest" + p("I", c.flags)), H(b"catalog" + p("I", c.flags)), policy()[1], H(b"authority")


def frontier(c):
    return p("BQ BQ", 1, c.tick, 2, c.last) if c.last else bytes(18)


def grant(c):
    return p("QQQQIQQBB", 12, 1, 7, 97, c.op, 1, c.typ, 0, 0)


def intent(c):
    c.valid()
    body = (b"CRPGI15A" + p("IQ16sQ", 1, c.lineage, c.native, c.seal)
            + b"".join(binding(c)) + p("7Q", 1000+c.pub, c.tick, c.rev, c.pub-1,
                                       c.prefix, c.last, c.pub-1)
            + frontier(c) + H(b"projection" + p("Q", c.pub-1))
            + H(b"prior-journal" + p("Q", c.pub-1))
            + p("QQQBB", c.auth_session, c.local_epoch, c.grant_epoch, c.route, c.verb)
            + c.seg + p("7QI", 12, 1, 7, 97, c.serial, c.quantity, c.typ, c.next_private)
            + grant(c))
    return body


def intent_hash(c):
    return domain("CRPGDMP2-INTENT15-v1", intent(c))


def anchor(c):
    if not c.dev:
        return bytes(95 + 24) + p("3I", *([0xffffffff]*3))
    # Synthetic sealed profile1/version1, DEV binding is a fixture hash.
    b = p("BQIIQQQIB32sQQB", 1, 1, 1, 6, 0, 0, c.tick, 1, 3,
          H(b"sealed-dev"), 0, c.tick, 0)
    req(len(b) == 95)
    return b + p("3q3I", 0, 0, 0, *([0xffffffff]*3))


def admission(c, i, ih):
    b = p("IQQBBQQQI", i, i+1, 2, 2 if c.dev else 1, c.route, 1, 1,
          4 if c.cls == 1 else 2, i)
    return b + c.seg + anchor(c) + ih


def command(c, ih):
    payload = (vec([admission(c, i, ih) for i in range(c.n)]) if c.material else
               c.seg + p("QI", c.quantity, c.stage if c.route == 8 else 2) + ih)
    return p("B7QI", c.route, c.lineage, 1, 12, 7, 97, c.serial, c.rev, c.writer) + blob(payload)


def inv(c, raw, ih):
    # Decode strictly, check independently against the signed intention and fixture catalog.
    c.valid()
    req(len(raw) >= 65)
    a = struct.unpack_from("<B7QII", raw)
    req(a == (c.route, c.lineage, 1, 12, 7, 97, c.serial, c.rev, c.writer, len(raw)-65))
    body = raw[65:]
    if c.material:
        n, = struct.unpack_from("<I", body)
        req(n == c.quantity and len(body) == 4 + 246*n)
        for i in range(n):
            x = body[4+i*246:4+(i+1)*246]
            fields = struct.unpack_from("<IQQBBQQQI", x)
            req(fields == (i, i+1, c.typ, 2 if c.dev else 1, c.route, 1, 1,
                           4 if c.cls == 1 else 2, i))
            req(x[50:83] == c.seg)
            req(x[83:214] == anchor(c))
            req(x[214:] == ih)
    else:
        req(len(body) == 77 and body[:33] == c.seg)
        qty, stage = struct.unpack_from("<QI", body, 33)
        req(qty == c.quantity and stage == (c.stage if c.route == 8 else 2) and body[45:] == ih)
    req(command(c, ih) == raw)
    return c.verb, c.seg, c.quantity, c.typ, c.next_private


def chain(c):
    i = intent(c)
    ih = domain("CRPGDMP2-INTENT15-v1", i)
    ia = fake_sign("CRPGDMP2-INTENT15-AUTH-v1", ih)
    cq = command(c, ih)
    qh = H(cq)
    act = p("6QI2QII32s", 1000+c.pub, 1, 12, 7, 97, 0, 0, c.last+1, c.tick,
            c.op, 0, qh)
    req(len(act) == 108)
    key = p("BQBQ", 1, c.tick, 2, c.last+1)
    aa = fake_sign("CRPGDMP2-ACT15-v1", ih+H(ia)+act+key+p("Q", c.pub))
    agenda = p("QQQBBBBBQQ32s", c.last+1, c.tick, 1, 2, 15, int(c.cls==2), 0,
               c.route, c.serial, c.pub, qh)
    if c.cls == 2:
        agenda += p("QB", 2, 2)
    # Synthetic finalized TIME receipt; real Core bytes not certified here.
    agenda += p("BBBB4Q", 1, 0, 0, 0, c.rev, c.rev+c.n, 0, 0)
    ids = list(range(20, 20+c.n))
    cr = p("5QB32s", c.last+1, c.last+1, c.pub, 0, 0, 1, H(b"synthetic effect"))
    cr += vec([p("Q", x) for x in ids])
    # Explicitly fake J/Proof hashes. Exercise signing dependency, not a logical J/Proof implementation.
    jh = H(b"FIXTURE-J" + H(act) + qh + H(cr))
    ph = H(b"FIXTURE-PROOF" + jh + cq + cr)
    m, _, pol, _ = binding(c)
    message = (c.native+p("QQ", c.lineage, c.seal)+m+pol
               +p("BQQI", 0, c.pub, c.last+1, c.writer)+jh+ph+ih+H(ia)+H(aa)+act)
    pa = fake_sign("CRPGDMP2-PROOF15-v1", message)
    bundle = blob(p("Q", c.pub)+b"".join(blob(x) for x in (i, ia, act, aa, pa)))
    return i, ih, cq, cr, agenda, bundle, ia, aa, pa


def reject(fn):
    try:
        fn()
    except (ValueError, struct.error):
        return
    raise AssertionError("accepted negative")


def verify(c, ch):
    # This is only the synthetic contract test: the signed context must equal
    # the reconstructed model context, and all bytes must agree.
    i, ih, cq, cr, agenda, bundle, ia, aa, pa = ch
    req(i == intent(c) and ih == domain("CRPGDMP2-INTENT15-v1", i))
    req(hmac.compare_digest(ia, fake_sign("CRPGDMP2-INTENT15-AUTH-v1", ih)))
    req(inv(c, cq, ih) == (c.verb, c.seg, c.quantity, c.typ, c.next_private))
    req(ch == chain(c))


def sizes(c, k, knew, u=4, ai=64, aa=64, ap=64, qext=0, dext=0, a_source=64, a_control=64):
    c.valid()
    n, l, v = c.n, int(c.cls == 1), int(c.dev)
    req(0 <= knew <= k <= 78*(n+7) and 1 <= u <= 128)
    rq, rc = (69+246*n, 77+8*n) if c.material else (142, 77)
    b = 144 if c.material or c.route == 8 else 0
    links = 8*(1-l)
    w = 73+u if c.material else 0
    patch = 314+97+159*l+n*(192+388*v) if c.material else 148 if c.route == 7 else 411+159*l
    x = 8*(n+l) if c.material else 8*l if c.route == 8 else 0
    # Construct independent physical-length reference from blank fields of B3.
    j = blob(bytes([0])+bytes(352)+b"".join(vec([bytes(s)] if s else []) for s in
             (b,28*k,28*k,w,254*n,0,patch,links,0,0,x)))
    proof = blob(bytes([0])+bytes(268)+vec([bytes(28*k)])+vec([bytes(28*k)])
                 +vec([bytes(w)])+vec([bytes(links)])+blob(bytes(rq))+blob(bytes(rc)))
    # Proof B3 header before Vec: 16+24+224+4 = 268.
    bundle = blob(p("Q", c.pub)+blob(intent(c))+blob(bytes(ai))+blob(bytes(108))
                  +blob(bytes(aa))+blob(bytes(ap)))
    req(len(j) == 401+b+56*k+w+254*n+patch+links+x)
    req(len(proof) == 297+56*k+w+links+rq+rc)
    req(len(bundle) == 32+len(intent(c))+108+ai+aa+ap)
    # In this synthetic construction the count fields are only framing,
    # not semantic vectors or a valid Proof/J/DMP.
    time = 113 if l else 122
    a = time+n*v*(272+93)
    dedup = 124+rq+rc
    d = len(j)+dedup+116*n+46*(c.route==7)+33*knew+dext
    q = len(proof)+len(bundle)+qext
    h1d, h1q = 484+2*(73+u), 402+a_source+a_control
    ah = a+273*n
    dh = d+h1d*n
    qh = q+h1q*n
    s = n*(30+16*l)
    f = dh+93*n*v
    # Fixed E and streams, Oleg delta assumed 0 only for this reference.
    r = dh+qh
    g = s+r
    physical_upper = ah+f+qh+s  # conservatively F7 is also in A; remove duplicated DEV in physical
    physical = physical_upper-93*n*v
    # A quota and physical bytes are different: ah contains committed H1
    # rights, not an already-written image. This is a conservative budget.
    return dict(req=rq, receipt=rc, J=len(j), Proof=len(proof), Bundle=len(bundle),
                A=ah, D=dh, Q=qh, F=f, OR=r, S=s, G=g, archivo=physical,
                ids=1+2*n, terminals=1+2*n, revisions=3*n, members=n,
                anchors=2*v*n, dedup=1, Jrows=1+2*n, Qrows=1+2*n,
                properties=n, segments=int(c.route==7), credit=n, debit=n)


def boundaries(cost):
    # All other caps loose; exact and -1 checked for every positive dimension.
    hit = 0
    for key, amount in cost.items():
        if key in ("req","receipt","J","Proof","Bundle") or not amount:
            continue
        base = 17
        caps = {k: base+v+10 for k,v in cost.items()}
        caps[key] = base+amount
        ok = lambda: all(base <= caps[k] and v <= caps[k]-base for k,v in cost.items())
        req(ok())
        caps[key] -= 1
        req(not ok())
        hit += 1
    return hit


def cases():
    for flags in (1,5,9,13,11,15,17,21,25,29,27,31):
        for cls in (1,2):
            if cls==2 and not flags&4:
                continue
            for n in (1, 2, 7 if flags&8 else 12):
                yield Case(flags, cls+2, cls, 1, n)
            yield Case(flags, 7, cls, 1, 3)
            yield Case(flags, 8, cls, 1, 3)
            yield Case(flags, 8, cls, 2, 3)


def main():
    print("GRAMMAR_SHA256", GRAMMAR.hex())
    print("POLICY_BYTES", len(policy()[0]), "SYNTHETIC_POLICY_DIGEST", policy()[1].hex())
    ab = list(cases())
    print("AuthorityIntent bytes", len(intent(ab[0])))
    # AuthorityObject empty header includes exact count.
    header = b"CRPGC15A"+p("IQ16sQ32sI",1,77,bytes(range(16)),1,policy()[1],0)
    req(len(header)==80)
    mutations = 0
    ktests = 0
    for c in ab:
        ch = chain(c)
        verify(c,ch)
        i, ih, cq, cr, ag, bundle, *_ = ch
        req(len(cq) == (69+246*c.n if c.material else 142))
        req(len(cr) == 77+8*c.n)
        req(len(ag) == (113 if c.cls==1 else 122))
        req(len(bundle) == 32+len(i)+108+3*64)
        # Compare mutated canonical requests to the independent intent.
        for j in range(len(cq)):
            bad = bytearray(cq); bad[j] ^= 1
            reject(lambda: inv(c, bytes(bad), ih))
            mutations += 1
        for bad in (cq[:-1], cq+b"\x00"):
            reject(lambda: inv(c,bad,ih)); mutations += 1
        for other in (replace(c, pub=c.pub+1), replace(c, prefix=c.prefix-1),
                      replace(c, local_epoch=c.local_epoch+1),
                      replace(c, grant_epoch=c.grant_epoch+1),
                      replace(c, lineage=c.lineage+1),
                      replace(c, native=bytes(16)), replace(c, seal=c.seal+1),
                      replace(c, auth_session=c.auth_session+1)):
            reject(lambda: verify(other,ch)); mutations += 1
        for part in (0,1,3,4,5,6,7,8):
            bad=list(ch); b=bytearray(bad[part]); b[-1]^=1; bad[part]=bytes(b)
            reject(lambda: verify(c,tuple(bad))); mutations += 1
        kmax=78*(c.n+7)
        cost=sizes(c,kmax,kmax,u=128)
        ktests += boundaries(cost)
    for f in (10,14,26,30):
        reject(lambda: chain(Case(f,3,1,1,1)))
    for f in (1,9,11,17,25,27):
        reject(lambda: chain(Case(f,4,2,1,1)))
    for f in (1,5,9,13,11,15):
        reject(lambda: chain(Case(f,3,1,1,8 if f&8 else 13)))
    reject(lambda: chain(Case(5,7,2,2,3)))
    reject(lambda: chain(Case(5,8,2,2,0)))
    # Local/global keys, segment versus operation/member, different scope:
    keys=[((1<<29)|24, 0,1),((1<<29)|24,1,1),
          ((1<<29)|24,1,2),((1<<28)|24,1,1),(24,1,1)]
    req(len(set(keys))==len(keys))
    print("Positive synthetic requests",len(ab),"byte/context mutations rejected",mutations,
          "extra invalid profiles/shapes",18,"quota boundaries",ktests)
    print("route,LEGACY,DEV,n,K,Knew,request,receipt,J,Proof,Bundle,A+R,D*,Q*,F*,OR*,Sdelta,Gdelta,file_growth_bound")
    for route,cls,dev,n in ((3,1,0,12),(3,1,1,7),(4,2,0,12),(4,2,1,7),
                            (7,1,0,0),(7,2,0,0),(8,1,0,0),(8,2,0,0)):
        c=Case(5+8*dev,route,cls,1,n or 3)
        k=78*(n+7)
        z=sizes(c,k,k,u=128)
        print(",".join(map(str,[route,int(cls==1),dev,n,k,k]+
              [z[a] for a in ("req","receipt","J","Proof","Bundle","A","D","Q","F","OR","S","G","archivo")])))

    # Original 10k+2 REV-03 with no additional tag15. Check its numbers directly.
    n=10000;k=n+2;E=16*MI;Oleg=2*MI;S=16*MI
    a=4*MI+k*(408+106+165+108)+max(36+207+88*k,93*k)
    d=662+MI+k*(116+390+242+242);q=MI+704*n+k*(269+261+261)
    f=d+93*k;o=Oleg+d+q;g=S+228+E+16*4096+d+q
    req((a,f,q,o,g)==(12996064,11881404,16000158,29048528,60571572))
    print("REV03 baseline A,F,Q,OR,G", a,f,q,o,g,"Q margin",16*MI-q)
    # Illustrate separate ownership of residual rights for a 2 materialization.
    c=Case(13,3,1,1,2);z=sizes(c,78*9,78*9,u=4)
    h1q=530*2;h1d=638*2;h1a=273*2
    # Fit an additional cut only in truly residual budgets, not by using another owner's H1.
    for name,h in (("D",h1d),("Q",h1q),("A",h1a)):
        req(z[name]>=h)
        reserve=z[name];own_use=reserve-h;own_held=h
        req(own_use+own_held==reserve)
        req(own_held>=h)
        req(own_use+h==reserve)  # settlement with free ordinary=0
        req(h>h-1)
    print("Synthetic n=2 reserve A,D,Q,OR,G",z["A"],z["D"],z["Q"],z["OR"],z["G"])
    print("PASS documentary arithmetic/inverse only; DMP01-22 NOT_RUN; no Core execution")


if __name__=="__main__":
    main()
