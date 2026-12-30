"""Independent DVP1 byte and arithmetic oracle; no CoreRPG imports."""
import hashlib
import pathlib
import struct
import sys
from fractions import Fraction

if not __debug__:
    raise RuntimeError("assertions required")
root = pathlib.Path(sys.argv[1])

def u(b, pos, n=8):
    return int.from_bytes(b[pos:pos+n], "little")

def crc32c(b):
    crc = 0xffffffff
    for byte in b:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0x82f63b78 if crc & 1 else 0)
    return crc ^ 0xffffffff

def str8(s):
    return bytes([len(s)]) + s

def configuration(age_max=1000, second_biology=28):
    data = b"CRPGDEV\x01" + struct.pack("<H", 2)
    for profile, denominator in ((1, 3), (2, 7)):
        data += struct.pack("<QI", profile, 1) + str8(b"person")
        axes = [(901, 1, age_max, (), b"age"),
                (902, 3, 1000, (2, 3, 21, 27), b"maturity"),
                (903, 2, 1000 if profile == 1 else second_biology, (), b"biology")]
        for subsystem, rate, maximum, thresholds, unit in axes:
            data += struct.pack("<IIqqB4q", subsystem, denominator, rate, maximum,
                                len(thresholds), *(thresholds + (0,) * (4-len(thresholds))))
            data += str8(unit)
        data += struct.pack("<HQBB", 1, 42, 2, 4)
    return data

def decode(name, tick, terminal):
    data = (root/name).read_bytes()
    assert data[:8] == b"CRPGDVP1"
    assert u(data, len(data)-4, 4) == crc32c(data[:-4])
    assert hashlib.sha256(data).digest() == (root/(name+".trust")).read_bytes()
    size, bsize, count, pending, reserved = struct.unpack_from("<QIIII", data, 8)
    assert (count, pending, reserved) == (3, 2 if name=="pending" else 0, 0)
    binding = data[32:32+bsize]
    assert binding == configuration()
    rows = []
    pos = 32+bsize
    admissions = binding + struct.pack("<I", count)
    for index in range(count):
        row = struct.unpack_from("<QQQQQBIIIBQH3q", data, pos)
        pos += 88
        owner, profile, source, precision, last, origin, s0, s1, s2, dead, death, zero, *initial = row
        assert zero == 0
        assert (owner,profile,source,precision,origin,(s0,s1,s2),initial) == [
            (1,1,7,0,1,(4,5,6),[301,0,0]),
            (2,2,0,0,3,(4294967295,7,8),[0,0,0]),
            (4,2,9,2,2,(9,10,11),[20,0,0])][index]
        assert (dead,death) == ((1,11) if terminal and index==0 else (0,0))
        assert last == ([2,4,6] if name=="pending" else [16,13,14])[index]
        admissions += struct.pack("<QQQQBIII3q",owner,profile,source,precision,origin,s0,s1,s2,*initial)
        rows.append(row)
    assert hashlib.sha256(admissions).digest() == (root/(name+".admission")).read_bytes()
    for i in range(pending):
        assert struct.unpack_from("<QQ",data,pos)==(7+i,1)
        pos += 16
    inner = data[pos:-4]
    assert len(inner)==size and len(data)-size==36+bsize+88*count+16*pending
    assert inner[:12]==b"CRPGTIME\x16\x00\x00\x00"
    assert u(inner,len(inner)-4,4)==crc32c(inner[:-4])
    assert u(inner,32)==tick and u(inner,40)==pending
    assert u(inner,220,4)==12
    start=224+u(inner,24)
    assert inner[224:236]==b"CRPGSAVE\x0c\x00\x00\x00"
    def anchor(slot):
        a=inner[start+136*slot:start+136*(slot+1)]
        return (u(a,0),u(a,8,4),u(a,12),u(a,20)-(1<<63),
                u(a,28)-(1<<63),a[55],u(a,120),u(a,128))
    def coordinate(slot, at, denominator):
        _,_,epoch,value,rate,_,_,_=anchor(slot)
        return Fraction(value+(at-epoch)*rate,denominator)
    cutoff=11 if terminal else tick
    assert coordinate(4,cutoff,3)==Fraction(301+cutoff,3)
    assert coordinate(6,cutoff,3)==Fraction(2*cutoff,3)
    assert coordinate(8,tick,7)==Fraction(2*tick,7)
    assert coordinate(9,tick,7)==Fraction(20+tick,7)
    if terminal:
        # Rate 3 to tick 2, zero through tick 4, then 3 until death at 11.
        # The threshold 27 is due at death; control wins, so stage remains 3.
        assert coordinate(5,cutoff,3)==Fraction(27,3)
        assert anchor(5)[5:7]==(7,3)
    else:
        assert coordinate(5,tick,3)==Fraction(3*tick,3)
        assert anchor(5)[5:7]==(3,1)
    return inner

pending=decode("pending",1,False)
dead=decode("dead",11,True)
final=decode("final",12,True)
assert dead[224:]==final[224:] or dead[224:-4]==final[224:-4]
print("PASS independent DVP1 layout, CRC32C, SHA256 custody, admission binding, exact rational coordinates, frozen frontier and generation")

# REV-02 focal boundary images on all four carrier/domain combinations.
# Read bytes independently of the engine. This is not a full TIME21/22
# semantic oracle (the P01 source/receipt oracle remains separate).
def focal_frame(name, time_version, tick, terminal):
    data = (root/name).read_bytes()
    digest = hashlib.sha256(data).digest()
    assert digest == (root/(name+".trust")).read_bytes()
    if name.endswith("pending-activation"):
        assert data[:8] == b"CRPGTIME" and u(data,8,4)==time_version-2
        assert u(data,32)==0
        assert u(data,len(data)-4,4)==crc32c(data[:-4])
        return
    assert data[:8] == b"CRPGDVP1"
    assert u(data,len(data)-4,4)==crc32c(data[:-4])
    size,bsize,count,pending,reserved=struct.unpack_from("<QIIII",data,8)
    assert (count,pending,reserved)==(1,0,0)
    binding=data[32:32+bsize]
    assert binding[:8]==b"CRPGDEV\x01"
    row=struct.unpack_from("<QQQQQBIIIBQH3q",data,32+bsize)
    owner,profile,source,precision,last,origin,s0,s1,s2,dead,death,zero,*initial=row
    assert (owner,profile,source,precision,origin,zero,initial)==(1,1,7,0,1,0,[0,0,0])
    assert (dead,death)==((1,tick) if terminal else (0,0))
    admissions=binding+struct.pack("<IQQQQBIII3q",count,owner,profile,source,precision,origin,s0,s1,s2,*initial)
    assert hashlib.sha256(admissions).digest()==(root/(name+".admission")).read_bytes()
    inner=data[32+bsize+88:-4]
    assert len(inner)==size and inner[:8]==b"CRPGTIME" and u(inner,8,4)==time_version
    assert u(inner,32)==tick and u(inner,len(inner)-4,4)==crc32c(inner[:-4])
    if "-v2-" in name:
        assert digest==(root/(name+".p01-checkpoint")).read_bytes()
        assert len((root/(name+".origin")).read_bytes())==32
    if terminal:
        assert last>0
        start=224+u(inner,24)+136*s0
        a=inner[start:start+136]
        # Chronology is exactly representable at the protected control.
        assert u(a,20)-(1<<63)+(tick-u(a,12))*(u(a,28)-(1<<63))==tick

for carrier,time_version in (("integrated",21),("independent",22)):
    for version,origin_tick in (("v1",10),("v2",0)):
        stem=f"{carrier}-{version}-0"
        focal_frame(stem+"-pending-activation",time_version,0,False)
        focal_frame(stem+"-origin",time_version,origin_tick,False)
        focal_frame(stem+"-terminal",time_version,origin_tick+1,True)
print("PASS REV02 12 raw boundary frames; custody, CRC32C, immutable admission digest and exact control tick")

# H01. Build the expected journal independently, including both accepted
# transfers, intervening maturity crossings and the two exact H1 controls.
def receipt(before, after):
    return bytes((1, 0, 0, 0)) + struct.pack("<QQ", before, after) + bytes(16)

def transfer(number, due, subject, revision):
    return (struct.pack("<QQQ4B", number, due, 7, 2, 2, 0, 0) + b"\x01" + bytes(15) +
            struct.pack("<9Q3B", 12, 7, 97, 703, 0, subject, 7, 0, 1, 0, 5, 5) +
            b"stockstock" + receipt(revision, revision+1))

def control(number, due, source, subject, revision):
    return (struct.pack("<QQQ4BI4BI4Q", number, due, 7, 0, 13, 0, 0, 40,
                        1, 1, 3, 0, 1, 4, source, source, subject) + receipt(revision, revision+1))

def crossing(number, threshold):
    return (struct.pack("<QQQ4BIIQQQB", number, 1, 4, 3, 5, 0, 0, 1, 902,
                        1, (1 << 63) + threshold, (1 << 63) + 3, 1) + receipt(27, 27))

def unprofiled(name, version, scheduled, tick):
    data = (root/name).read_bytes()
    digest = hashlib.sha256(data).digest()
    assert data[:8] == b"CRPGDVP1"
    assert u(data,len(data)-4,4) == crc32c(data[:-4])
    for suffix in (".trust", ".p01-checkpoint"):
        assert digest == (root/(name+suffix)).read_bytes()
    size, bsize, count, pending, reserved = struct.unpack_from("<QIIII",data,8)
    binding = data[32:32+bsize]
    assert (count,pending,reserved) == (1,0,0) and binding == configuration(4,1000)
    row = struct.unpack_from("<QQQQQBIIIBQH3q",data,32+bsize)
    assert row == (4,1,7,0,6 if tick==2 else 0,1,0,1,2,int(tick==2),2 if tick==2 else 0,0,0,0,0)
    admission = binding + struct.pack("<IQQQQBIII3q",1,4,1,7,0,1,0,1,2,0,0,0)
    assert hashlib.sha256(admission).digest() == (root/(name+".admission")).read_bytes()
    inner = data[32+bsize+88:-4]
    assert len(inner)==size and inner[:8]==b"CRPGTIME" and u(inner,8,4)==version
    assert u(inner,len(inner)-4,4)==crc32c(inner[:-4]) and u(inner,32)==tick
    assert u(inner,96) == 36+bsize+88+3*136+4*106+4*(108+165)+165*scheduled
    assert u(inner,220,4)==3 and u(inner,224+24)==(25,26,28)[tick]
    first = transfer(1,0,1,24)
    second = transfer(3,1,4,26)
    journal = first
    if tick:
        journal += control(2,1,1,1,25)
    if tick==2:
        journal += second + crossing(4,2) + crossing(5,3) + control(6,2,3,4,27)
    assert inner[224+u(inner,24)+3*136:-4] == journal
    direct = ([] if scheduled else [1]) + ([3] if tick==2 else [])
    assert list(map(int,(root/(name+".direct")).read_text().split())) == direct
    chain = bytes(32)
    for tx in ([first,second] if tick==2 else [first]):
        chain = hashlib.sha256(b"VIT-ORIGIN-2"+chain+tx).digest()
    assert chain == (root/(name+".origin")).read_bytes()

for carrier,version in (("independent",22),("integrated",21)):
    for case in (6,9):
        for tick,stage in enumerate(("origin","terminal","second")):
            unprofiled(f"{carrier}-v2-{case}-{stage}",version,case==9,tick)
print("PASS H01 12 raw frames, exact quotas, origin chains, direct IDs, two H1 controls and intervening journal")
