"""Independent raw fixture checks for P01.5, limited to the fixed H1 corpus.
No runtime Core, no calls to the test custodian. Reuse earlier raw encoders.
"""
import hashlib
from pathlib import Path
import sys
from terminal_priority_oracle import u, word, crc32c, transfer, receipt, origin_chain

def parse_records(tail, pending):
    rows = {}
    at = 0
    order = []
    while at < len(tail):
        assert len(tail)-at >= 28
        ident, tag, count = u(tail, at), tail[at+25], tail[at+26]
        assert ident not in rows and tag in (2, 8, 12, 13)
        length = {2:129, 8:93, 12:104, 13:72}[tag]+9*count
        end = at+length
        if ident not in pending:
            end += 36
        assert end <= len(tail)
        rows[ident] = (tail[at:at+length],tail[at+length:end])
        order.append(ident)
        at=end
    assert at == len(tail)
    assert order == sorted(pending)+sorted(set(rows)-pending)
    return rows

def check_all(root):
    assert __debug__, "assertions required"
    for inactive in (False, True):
        name = "p015_h1_" + ("inactive" if inactive else "active")
        def read(stage, ids, transactions, death=False, pending=True):
            path = root / (name+stage)
            data = path.read_bytes()
            assert data[:12] == b"CRPGTIME"+word(19,4)
            assert u(data,len(data)-4,4)==crc32c(data[:-4])
            end=224+u(data,24)
            core=data[224:end]
            assert core[:12]==b"CRPGSAVE"+word(12,4)
            assert u(core,len(core)-4,4)==crc32c(core[:-4])
            assert u(data,56)==ids and u(data,40)==int(pending)
            assert u(core,64)==(0 if death else 2)
            assert u(data,220,4)==0
            graph=b"" if death else b"".join(word(n) for n in (1,51,2,2,51,1))
            assert core[112:112+len(graph)]==graph
            fields=[int(x) for x in Path(str(path)+".custody").read_text().split()]
            assert len(fields)==66 and fields[64:]==[0,0]
            assert bytes(fields[:32])==hashlib.sha256(data).digest()
            assert bytes(fields[32:64])==origin_chain(*transactions)
            rows=parse_records(data[end:-4],{8} if pending else set())
            assert set(rows)==set(range(1,ids+1))
            return data,core,rows
        q,initial,initial_rows=read("_initial",12,[])
        assert u(q,32)==2 and u(initial,24)==26
        # Independently pin every inherited action type, tick and actor
        # relevant to the H1 scenario (affiliations, notice, claim, consent,
        # dependent grant, queued registration, two offers and two votes).
        actions=[(1,5,8,1),(1,5,8,1),(1,5,8,1),(1,1,12,7),
                 (1,2,8,17),(1,1,8,18),(2,5,8,2),(10,5,8,19),
                 (2,1,12,1),(2,4,12,1),(2,1,12,2),(2,4,12,2)]
        for idx,(tick,actor,tag,op) in enumerate(actions,1):
            req,rec=initial_rows[idx]
            assert (u(req,8),u(req,16),req[25],req[28 if tag==8 else 32])==(tick,actor,tag,op)
            assert (rec==b"") if idx==8 else (rec[:4]==bytes((1,0,0,0)))
        assert u(initial_rows[8][0],53)==5  # register exact declaration
        assert u(initial_rows[11][0],80)==u(initial_rows[12][0],80)==9
        # SAVE body from the schema fixture, including all unaffected data.
        body=bytearray(initial[:-4])
        first=160+8+48+u(body,160+44,4)
        assert u(body,first)==1 and body[first+10]==1
        assert u(body,1115)==u(body,1229)==1000
        def state(rev,life,stock,remove=False):
            expected=body.copy()
            expected[24:32]=word(rev)
            expected[first+10]=life
            expected[1115:1123]=word(stock)
            expected[1229:1237]=word(2000-stock)
            if remove:
                expected[64:72]=word(0)
                del expected[112:160]
            return expected
        tx1=transfer(13,3,701,1,7)+receipt(26,27)
        ctl1=(word(14)+word(4)+word(7)+b"\x00\x0d\x00\x00"+
              word(40,4)+bytes((1,2,2,0))+word(1,4)+word(2)+word(13)*2+word(1)+receipt(27,28))
        chain=[tx1]
        a,absent,rows=read("_absent",14,chain)
        assert u(a,32)==4 and absent[:-4]==state(28,2,999)
        expected=dict(initial_rows)
        expected[13]=(tx1[:-36],tx1[-36:])
        expected[14]=(ctl1[:-36],ctl1[-36:])
        assert rows==expected
        if not inactive:
            tx2=transfer(15,5,702,7,1)+receipt(28,29)
            ctl2=(word(16)+word(6)+word(7)+b"\x00\x0d\x00\x00"+
                  word(40,4)+bytes((1,3,1,0))+word(1,4)+word(3)+word(15)*2+word(1)+receipt(29,30))
            chain.append(tx2)
            r,returned,rows=read("_returned",16,chain)
            expected[15]=(tx2[:-36],tx2[-36:])
            expected[16]=(ctl2[:-36],ctl2[-36:])
            assert u(r,32)==6 and returned[:-4]==state(30,1,1000) and rows==expected
        origin,rev,stock,life=(15,28,998,2) if inactive else (17,30,999,1)
        tx=transfer(origin,7,703,1,7)+receipt(rev,rev+1)
        chain.append(tx)
        expected[origin]=(tx[:-36],tx[-36:])
        p,proof,rows=read("_proof",origin,chain)
        assert u(p,32)==7 and proof[:-4]==state(rev+1,life,stock) and rows==expected
        paused,paused_core,rows=read("_pause",origin,chain)
        assert u(paused,32)==8 and paused_core==proof and rows==expected
        # Terminal advances by three revisions: one lifecycle and two
        # reciprocal graph edges. No fabricated END/NOTICE or other event.
        terminal=(word(origin+1)+word(8)+word(7)+b"\x00\x0d\x00\x00"+
                  word(40,4)+bytes((1,1,3,0))+word(1,4)+word(4)+word(origin)*2+word(1)+receipt(rev+1,rev+4))
        expected[origin+1]=(terminal[:-36],terminal[-36:])
        t,dead,rows=read("_terminal",origin+1,chain,death=True)
        assert u(t,32)==8 and dead[:-4]==state(rev+4,3,stock,True) and rows==expected
        # Corrupt exactly the native rule ordinal; CRC alone is insufficient.
        bad=(root/(name+"_bad_rule")).read_bytes()
        mutant=bytearray(t[:-4])
        offset=len(t)-4-108+40
        mutant[offset:offset+8]=word(2)
        assert bad[:-4]==mutant and u(bad,len(bad)-4,4)==crc32c(bad[:-4])
        assert hashlib.sha256(bad).digest()!=hashlib.sha256(t).digest()
        expected[8]=(initial_rows[8][0],bytes((3,4,0,0))+word(rev+4)*2+bytes(16))
        f,final,rows=read("_final",origin+1,chain,death=True,pending=False)
        assert u(f,32)==10 and final==dead and rows==expected
        assert all(u(d,96)==u(q,96) for d in (a,p,paused,t,f))
        print("PASS independent P01.5",name,"full typed delta, exact H1 journal, pending rejection, semantic mutation and custody")
if __name__=="__main__":
    check_all(Path(sys.argv[1]))
