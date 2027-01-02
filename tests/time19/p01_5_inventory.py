"""Verify the P01.5 fixture handoff against the three earlier/new manifests.
This is evidence validation, not a second run of the engine or D08 gates.
"""
import csv
import hashlib
from pathlib import Path
import sys
import zipfile

def sha(data):
    return hashlib.sha256(data).hexdigest()

def check(root):
    assert __debug__, "assertions required"
    base=root/"docs/evidence/ud-03-07-i1"
    files={}
    for folder in ("p01-3","p01-4-rev03","p01-4-rev04","p01-5"):
        directory=base/folder
        manifest={}
        for line in (directory/"SHA256SUMS").read_text().splitlines():
            digest,name=line.split("  ",1)
            assert name not in manifest and sha((directory/name).read_bytes())==digest
            manifest[name]=digest
            files[f"{folder}/{name}"]=digest
        if folder=="p01-3":
            continue
        with (directory/"fixtures.csv").open(newline="") as stream:
            rows=list(csv.DictReader(stream))
        expected={row.get("name",row.get("zip_member")):(int(row["bytes"]),row["sha256"]) for row in rows}
        assert len(expected)==len(rows)
        with zipfile.ZipFile(directory/"fixtures.zip") as archive:
            assert archive.testzip() is None
            names=archive.namelist()
            assert sorted(names)==sorted([*expected,"SHA256SUMS"])
            inner={}
            for line in archive.read("SHA256SUMS").decode().splitlines():
                digest,name=line.split("  ",1)
                assert name not in inner
                inner[name]=digest
            assert inner=={name:digest for name,(_,digest) in expected.items()}
            for name,(size,digest) in expected.items():
                data=archive.read(name)
                assert len(data)==size and sha(data)==digest
                files[f"{folder}/fixtures.zip!{name}"]=digest
        print(f"PASS {folder}: {len(expected)} indexed archive members")
    with (base/"p01-5/coverage.csv").open(newline="") as stream:
        rows=list(csv.DictReader(stream))
    assert [r["local_id"] for r in rows]==[f"F{i:02}" for i in range(1,16)]
    refs=set()
    for row in rows:
        assert all(row[field] for field in ("d08_trace","test_entry","expected","remaining_gate"))
        assert row["status"] in {"REUSE_FOCAL","NEW_FOCAL","NEW_AND_REUSE_FOCAL","REFERENCE_ONLY"}
        for ref in row["evidence_refs"].split(";"):
            assert ref in files, ref
            refs.add(ref)
    print(f"PASS {len(rows)} mapped fixture groups, {len(refs)} distinct evidence references; no D08 gate upgraded")

if __name__=="__main__":
    check(Path(sys.argv[1]) if len(sys.argv)>1 else Path("."))
