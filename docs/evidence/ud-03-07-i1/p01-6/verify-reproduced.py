"""Compare regenerated fixtures and regression outputs against immutable archives."""
import csv
import hashlib
import pathlib
import sys
import zipfile

root = pathlib.Path(sys.argv[1])
evidence = pathlib.Path("docs/evidence/ud-03-07-i1")
groups = {"p01-4-rev03": 61, "p01-4-rev04": 40, "p01-5": 28}
writer = csv.writer(sys.stdout, lineterminator="\n")
writer.writerow(["archive", "member", "bytes", "sha256", "result"])
for group, expected in groups.items():
    with zipfile.ZipFile(evidence / group / "fixtures.zip") as archive:
        members = [n for n in archive.namelist() if n != "SHA256SUMS"]
        assert len(members) == expected and len(set(members)) == expected
        for member in members:
            if member.startswith(("historical/", "regression/")):
                local = root / "regression" / member.partition("/")[2]
            else:
                local = root / "fixtures" / member
            actual = local.read_bytes()
            reference = archive.read(member)
            assert actual == reference, (group, member)
            writer.writerow([group, member, len(actual),
                             hashlib.sha256(actual).hexdigest(), "IDENTICAL"])
