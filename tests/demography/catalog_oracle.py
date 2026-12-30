"""Independent CRPGCAT1/CRPGDEM-v2 vectors, from the ratified B1/B2 fields.
No Core imports. With no arguments emits immutable fixture lines; --check
compares them byte for byte with the versioned golden.
"""
import hashlib
import pathlib
import struct
import sys

def p(fmt, *args):
    return struct.pack("<" + fmt, *args)

def key(s):
    b = s.encode("ascii")
    return p("I", len(b)) + b

def vec(rows):
    return p("I", len(rows)) + b"".join(rows)

def records(rows):
    return vec([p("I", len(r)) + r for r in rows])

def golden():
    for flags in range(32):
        mode, repro, dev = flags & 3, bool(flags & 4), bool(flags & 8)
        if not mode or (mode != 1 and not dev):
            continue
        feat = {1: (0x3f, 0xbf), 2: (0x09, 0x49), 3: (0x3f, 0xff)}[mode][repro]
        latent = 10000 if feat & 32 else 0
        cls = 2 if dev else 1
        admits = 17 | (6 if feat & 2 else 0) | (8 if feat & 64 else 0)
        cat = b"CRPGCAT1" + p("III6Q6I2QI", 1, flags, feat, 77, 1, 1, 65536, 10002,
            latent, 8 if repro else 0, 10003, 32, 32, 65536, 32, 16777216, 16777216, 65536)
        cat += records([p("8Q", n, latent, 10002, 10002, 10002, 10002, 10002, 10002) for n in (1, 2)])
        cat += records([p("QBBHQIQIQQ", 1, 0, 16, 0, 0, 0, 0, 0, 0, 0),
                        p("QBBHQIQIQQ", 2, cls, admits, 0, int(dev), int(dev), 4, 1, 1, 1)])
        cat += records([p("QQ", 1, 2) + key("person") +
                        vec([key("stock") + key("unit") + p("BBQ", 0, 2, 2)])])
        rules = []
        if repro:
            individual = bool(feat & 64)
            rule = p("QIB4QI4QqIqIqI7I", 10, 1, 2 if individual else 4, 2, 1, 1,
                     0 if individual else 1, 0 if individual else 1, 0, 0, 0, 0,
                     0, 1, 0, 1, 0, 1, 2, 1, 0, 0, 1, 1, 8)
            rule += vec([p("IBBII", 1, 1, 0, 1, 2) + vec([p("Q", 2)]) + p("B", individual)])
            rule += vec([p("BIBIIQQ", t, 1, 1 if t == 1 else 2, 1 if t == 1 else 0, 2 if t == 1 else 0, 1, 0) for t in range(1,5)])
            rule += vec([]) * 4
            rules.append(rule)
        cat += records(rules)
        grants = [p("4QI2Q2B", 12, 1, 7, 97, 512, 0, 0, 1, 0)]
        if repro:
            grants.append(p("4QI2Q2B", 13, 2, 7, 97, 3, 1, 10, 0, 1))
        cat += records(grants) + records([p("2Q2I2B", 20, 1, 1, 1, 0, 1)])
        digest = hashlib.sha256(cat).digest()
        block = b"CRPGDEM\x02" + p("III", 40, 2, flags) + digest
        manifest = b"seed"+block
        binding = hashlib.sha256(b"CRPGDEM-BIND-v2"+p("I", len(manifest))+manifest+digest).hexdigest()
        yield f"{flags} {cat.hex()} {block.hex()} {binding}\n"

if __name__ == "__main__":
    result = "".join(golden())
    if sys.argv[1:] == ["--check"]:
        assert result == pathlib.Path(__file__).with_name("catalog_golden.txt").read_text(encoding="ascii")
        print("16 independent catalog and manifest goldens: PASS")
    else:
        sys.stdout.write(result)
