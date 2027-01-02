"""C1 count-view fixture. Independent of Core and its SHA implementation."""
import hashlib
import hmac
from pathlib import Path
import struct
import sys


def pack(fmt, *args):
    return struct.pack("<" + fmt, *args)


def digest(msg):
    return hashlib.sha256(msg).digest()


def token():
    metrics = 127
    scope = pack("QQIII", 20, 1, 2, 1, metrics)
    epoch = digest(b"P03-PERM-v1" + scope)
    projection = pack("BIQII", 1, 2, 1, metrics, 7)
    for k, v in enumerate([1, 0, 1, 0, 0, 0, 0], 1):
        projection += pack("BQ", k, v)
    revision = digest(b"P03-VIEW-v1" + projection)
    header = pack("BQQQQII", 1, 77, 42, 20, 1, 1, 2)
    raw = header + digest(pack("I", metrics)) + epoch + revision + pack("QI", 2, 2)
    mac = hmac.digest(bytes(range(32)), b"P03-PAGE-v1" + raw, "sha256")
    if len(raw) != 149 or len(mac) != 32:
        raise ValueError("unexpected page token width")
    return (raw + mac).hex()


if __name__ == "__main__":
    if sys.argv[1:] == ["--check"]:
        if Path(__file__).with_name("page_golden.txt").read_text("ascii") != token() + "\n":
            raise SystemExit("page token mismatch")
        print("C1 count page: independent 149+32 B PASS")
    else:
        print(token())
