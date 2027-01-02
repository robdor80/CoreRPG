"""Read the genuine REV-02 negative fixtures without importing CoreRPG."""
import hashlib
from pathlib import Path
import struct
import sys

def word(data, pos, size=8):
    return int.from_bytes(data[pos:pos+size], "little")

def crc32c(data):
    crc = 0xffffffff
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0x82f63b78 if crc & 1 else 0)
    return crc ^ 0xffffffff

root = Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).parent/"parent"
assert __debug__
for carrier,version in (("independent",22),("integrated",21)):
    data = (root/(carrier+".bin")).read_bytes()
    trust = (root/(carrier+".custody")).read_bytes()
    digest = hashlib.sha256(data).digest()
    assert len(trust)==128 and trust[:64]==digest*2 and trust[96:]==bytes(32)
    assert data[:8]==b"CRPGDVP1" and word(data,len(data)-4,4)==crc32c(data[:-4])
    size,bsize,count,pending,reserved = struct.unpack_from("<QIIII",data,8)
    assert (count,pending,reserved)==(1,0,0)
    binding = data[32:32+bsize]
    row = struct.unpack_from("<QQQQQBIIIBQH3q",data,32+bsize)
    assert row==(1,1,7,0,6,1,0,1,2,0,0,0,0,0,0)
    admission = binding+struct.pack("<IQQQQBIII3q",1,1,1,7,0,1,0,1,2,0,0,0)
    assert hashlib.sha256(admission).digest()==trust[64:96]
    inner = data[120+bsize:-4]
    assert len(inner)==size and inner[:8]==b"CRPGTIME" and word(inner,8,4)==version
    assert word(inner,32)==12 and word(inner,len(inner)-4,4)==crc32c(inner[:-4])
    assert word(inner,220,4)==3
    start=224+word(inner,24)
    assert word(inner,248)==24
    for slot,axis,epoch,value,rate,maximum,cause in (
        (0,901,0,0,1,1000,0),(1,902,10,30,0,42,1),(2,903,10,20,0,28,2)):
        a=inner[start+136*slot:start+136*(slot+1)]
        assert (word(a,0),word(a,8,4),word(a,12),word(a,20)-(1<<63),
                word(a,28)-(1<<63),word(a,44)-(1<<63),word(a,128))==(
                    1,axis,epoch,value,rate,maximum,cause)
    journal=inner[start+408:-4]
    assert len(journal)==718
    for n,axis,maximum in ((1,902,42),(2,903,28)):
        q=journal[(n-1)*165:n*165]
        assert struct.unpack_from("<QQQ4B",q)==(n,10,1,4,4,0,0)
        assert word(q,28)==1 and word(q,36,4)==axis and word(q,40)==0
        assert [word(q,x)-(1<<63) for x in (48,56,64)]==[0,0,maximum]
        assert q[129:]==bytes((1,0,0,0))+struct.pack("<QQ",24,24)+bytes(16)
    for n,tick in ((3,1),(4,1),(5,7),(6,9)):
        q=journal[330+(n-3)*97:330+(n-2)*97]
        assert struct.unpack_from("<QQQ4B",q)==(n,tick,1,3,5,0,0)
        assert q[-36:]==bytes((1,0,0,0))+struct.pack("<QQ",24,24)+bytes(16)
    # Both original deadlines were 14. At the first late key t=10 the
    # next autonomous tick 11 cannot preserve N=4. Final rates hide this.
    assert min(42//3,28//2)==14 and 14-10==4 and 14-11==3
    print(f"H01-R1 parent oracle {carrier} PASS: custody, CRCs, two accepted t=10 edits, four earlier crossings")
