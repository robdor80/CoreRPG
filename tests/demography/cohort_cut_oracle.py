"""Check P03.5 traces and size a documentary proposal. No DMP I/O."""
import hashlib
from pathlib import Path
import struct
import sys
import subprocess


def require(cond, msg):
    if not cond:
        raise ValueError(msg)


def sha(data):
    return hashlib.sha256(data).digest()


def inspect(lines):
    actual = [tuple(map(int, row.split(",")[1:])) for row in lines if row.startswith("CUT,")]
    expected = []
    # Rows: kind, class, serial, quantity, prefix, previous, event, pub, tick, actor, cause
    new = [(8, 2, 101, 1, 2, 2, 3, 3, 1, 1, 2),
           (9, 2, 102, 1, 5, 5, 6, 9, 2, 1, 2),
           (10, 2, 103, 1, 6, 6, 7, 10, 2, 1, 2)]
    legacy = [(8, 1, 105, 2, 7, 7, 8, 11, 2, 1, 0),
              (10, 1, 106, 3, 8, 8, 9, 12, 2, 1, 0)]
    off = [(8, 1, 100, 2, 0, 0, 1, 1, 1, 1, 0),
           (9, 1, 101, 1, 1, 1, 2, 2, 1, 1, 0),
           (10, 1, 102, 1, 2, 2, 3, 3, 1, 1, 0)]
    for carrier in (16, 0):
        for cycle, flags in enumerate((5, 15, 5, 15, 1, 11, 13, 9), 12):
            cases = off if not flags & 4 else new if cycle < 14 else new + legacy
            expected.extend((cycle, flags | carrier, *row) for row in cases)
    require(expected == actual, "missing, additional, reordered or altered cut")
    return actual


def matrix(rows):
    fixtures = {}
    for line in Path(__file__).with_name("catalog_golden.txt").read_text("ascii").splitlines():
        flags, cat, block, _ = line.split()
        fixtures[int(flags)] = (sha(bytes.fromhex(cat)).hex(), sha(bytes.fromhex(block)).hex())
    print("id,mode,time,save,flags_hex,features_hex,catalog_sha256,dem_block_sha256,cuts,dmp_roundtrip")
    for n, (mode, flags, mask) in enumerate(zip(
            ("A00", "A10", "A01", "A11", "I01", "I11", "M01", "M11"),
            (1, 5, 9, 13, 10, 14, 11, 15), (63, 191, 63, 191, 9, 73, 63, 255))):
        for independent in (0, 1):
            f = flags + 16 * independent
            count = sum(row[1] == f for row in rows)
            print(f"DMP{2*n+1+independent:02},{mode},{23+independent},12,{f:02X},{mask:02X},"
                  f"{fixtures[f][0]},{fixtures[f][1]},{count},NOT_RUN")


def vectors(rows):
    print("flags,cycle,route,event,bytes_with_receipt,request_hex,request_sha256")
    for cycle, flags, kind, cls, serial, qty, prefix, prev, event, pub, tick, actor, cause in rows:
        route = {(8, 1): 3, (8, 2): 4, (9, 1): 7, (9, 2): 7, (10, 1): 8, (10, 2): 8}[kind, cls]
        # Deliberately synthetic H, not a B4 request or a production proof.
        h = sha(b"FIXTURE-ONLY" + struct.pack("<BBBQQ", flags, cycle, route, serial, qty))
        common = struct.pack("<QQQBBBB", event, tick, actor, 2, 15, bool(cause), 0)
        payload = struct.pack("<BQQ32s", route, serial, pub, h)
        req = common + payload + (struct.pack("<QB", cause, 2) if cause else b"")
        require(len(req) + 36 == (122 if cause else 113), "proposal size")
        print(f"{flags},{cycle},{route},{event},{len(req)+36},{req.hex()},{sha(req).hex()}")


if __name__ == "__main__":
    if sys.argv[1] == "--run":
        data = subprocess.check_output([sys.argv[2], "cohort-cuts"], text=True).splitlines()
    else:
        data = Path(sys.argv[1]).read_text("ascii").splitlines()
    cuts = inspect(data)
    if sys.argv[2:] == ["--matrix"]:
        matrix(cuts)
    elif sys.argv[2:] == ["--vectors"]:
        vectors(cuts)
    else:
        print("Exact cut sequences PASS: 60 terminal, 18 R OFF, 42 R ON, 2 carriers")
