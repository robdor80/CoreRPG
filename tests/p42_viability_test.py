"""Mutate copies of the complete small probe, one criterion at a time."""
import contextlib
import csv
import io
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "benchmarks/psychology"))
import p42_viability as probe

SOURCE = ROOT / "docs/evidence/ud-03-06-i7/i7-c-rev03/probe"


class Viability(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.directory = Path(work.name)
        self.slate = probe.rows(SOURCE / "1000.csv")
        self.log = (SOURCE / "1000.log").read_text(encoding="ascii")
        # REV-03 lacked the directed opening records. Supply the four accepted
        # records for this deterministic fixture in the new trace format.
        self.log += ("P42_OPEN 0 8 15707 93426 93527 91 15246 1000024 1\n"
                     "P42_OPEN 0 8 15708 93527 93426 91 15247 1000024 1\n"
                     "P42_OPEN 0 9 15709 93729 93830 91 15248 1000024 1\n"
                     "P42_OPEN 0 9 15710 93830 93729 91 15249 1000024 1\n")
        (self.directory / "1000.exit").write_text("0")

    def verify(self, expected, *messages):
        with (self.directory / "1000.csv").open("w", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=self.slate[0])
            writer.writeheader()
            writer.writerows(self.slate)
        (self.directory / "1000.log").write_text(self.log, encoding="ascii")
        with contextlib.redirect_stdout(io.StringIO()) as output:
            result = probe.verify(self.directory, 1000, self.directory / "cases.csv")
        report = output.getvalue()
        self.assertEqual(expected, result, report)
        self.assertIn(("FAIL" if expected else "PASS") + " focal acceptance", report)
        for message in messages:
            self.assertIn(message, report)

    def test_compliant(self):
        self.verify(0, "PASS evidence collection", "SKIP C07 peak", "NOT_RUN G7", "10 PASS")

    def test_memory(self):
        for field in ("rss_kib", "peak_kib"):
            row = self.slate[0]
            original = row[field]
            row[field] = int(row["initial_kib"]) + 256 * 1024
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertTrue(probe.measurements(self.slate, 10000))
                row[field] += 1
                self.assertFalse(probe.measurements(self.slate, 10000))
            row[field] = original

    def test_typed(self):
        self.slate[0]["reserved"] = 64 * probe.MIB
        self.verify(2, "FAIL D05 typed", "PASS evidence collection")

    def test_agenda(self):
        self.slate[0]["agenda_charge"] = 64 * probe.MIB + 1
        self.verify(2, "FAIL D05 agenda")

    def test_origins(self):
        self.slate[0]["origins"] = 32 * probe.MIB + 1
        self.verify(2, "FAIL D05 origins")

    def test_root(self):
        self.slate[0]["root_charge"] = 256 * probe.MIB + 1
        self.verify(2, "FAIL D05 root")

    def test_archive(self):
        self.slate[0]["archive"] = 128 * probe.MIB + 1
        self.verify(2, "FAIL C07 archive")

    def remove(self, prefix):
        line = next(line for line in self.log.splitlines() if line.startswith(prefix))
        self.log = self.log.replace(line + "\n", "")

    def test_incomplete_case(self):
        self.remove("P42_CASE after 1 1000006 0 7 ")
        self.verify(8, "FAIL evidence")

    def test_rejected_opening(self):
        self.log = self.log.replace("15246 1000024 1", "15246 1000024 3")
        self.verify(4, "rejected or expired opening")

    def test_missing_opening(self):
        self.remove("P42_OPEN 0 8 15707 ")
        self.verify(8, "missing social admission")

    def test_missing_refusal(self):
        self.remove("P42_EVENT 0 9 15858 ")
        self.verify(4, "FAIL group=0 case=9")

    def test_missing_checkpoint(self):
        self.remove("P42_EVENT 0 0 15742 ")
        self.verify(4, "FAIL group=0 case=0")

    def test_missing_consent(self):
        self.remove("P42_EVENT 0 8 15855 ")
        self.verify(4, "FAIL group=0 case=8")

    def test_duplicate_effect(self):
        self.log += "P42_EVENT 0 8 15856 1000012 93426 1 bond 5 15814\n"
        self.verify(8, "duplicate event")

    def test_duplicate_new_id(self):
        self.log += "P42_EVENT 0 8 16856 1000012 93426 1 bond 5 15814\n"
        self.verify(4, "FAIL group=0 case=8")

    def test_incomplete_measurements(self):
        self.slate = [r for r in self.slate if r["phase"] != "i7_probe_capture19"]
        self.verify(8, "FAIL evidence")

    def test_rollback(self):
        self.remove("P42_C08")
        self.verify(8, "FAIL evidence")

    def test_simultaneous(self):
        self.slate[0].update(archive=129 * probe.MIB, root_charge=257 * probe.MIB)
        self.remove("P42_EVENT 0 9 15858 ")
        self.verify(6, "FAIL C07 archive", "FAIL D05 root", "FAIL group=0 case=9")

    def test_rev03_regression(self):
        with contextlib.redirect_stdout(io.StringIO()) as output:
            result = probe.verify(SOURCE, 10000, self.directory / "cases.csv")
        self.assertEqual(result, 2 | 8)
        self.assertIn("missing social admission", output.getvalue())


if __name__ == "__main__":
    unittest.main()
