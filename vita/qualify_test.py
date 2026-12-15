import csv
import io
from pathlib import Path
import tempfile
import unittest
import zipfile

import measure
import qualify


def fixture(target=30):
    clocks = "arm=444 bus=222 gpu=222 xbar=166"
    period = 60 // target
    counts = [period] * (target * 20 - 1) + [period + 1]
    return "\n".join([
        "CLOCKS: set_rc=0,0,0,0",
        "CLOCKS: phase=startup " + clocks,
        "VITA: native GXM ready 960x544",
        f"SEGMENT: id=1 target={target} walk=1",
        "VITA: starting map garden1",
        "CLOCKS: phase=active " + clocks,
        "CLOCKS: phase=end " + clocks,
        "ENTRY: at_us=200000 vb=5 work_us=16000",
        f"OPENING: frames=11 intervals=10 vblanks={9 * period + 5} late=1 longest=5 cut=3",
        f"WINDOW: start_ms=5000 samples={len(counts)} cut=2 dead=7 switched=1",
        *(f"MOTION: ms={i*1000} pos={i},0.00,-2.00 view=0,0 health=80" for i in range(25)),
        *(f"DEVICE: interval_us={1000000 // target} vb={v}" for v in counts),
        "VITA: 1400 frames complete, 1380 presents, 460 snapshots",
        "VITA EXIT",
    ])


class Tours(unittest.TestCase):
    def test_device_callback_timestamps(self):
        marker = "scan_us=33367 submit_us=20000 ready_us=24500"
        line = "DEVICE: interval_us=33333"
        log = fixture().replace(line, line + " " + marker)
        path = Path("device.log")
        row = measure.summarize_section(path, log, True)
        self.assertEqual(row["callback_tail_ms"], 4.5)
        self.assertEqual(row["p95_ready_ms"], 24.5)
        self.assertNotIn("ready_ms", measure.summarize_section(path, fixture()))
        for bad in ("", "submit_us=0 ready_us=123", "submit_us=400 ready_us=300 scan_us=401",
                    "submit_us=400 ready_us=600 scan_us=500"):
            with self.assertRaisesRegex(ValueError, "display timestamps"):
                measure.summarize_section(path, log.replace(marker, bad, 1), True)

    def test_count_refreshes(self):
        slow = qualify.cadence([2, 1, 3, 3, 2, 4], 30)
        self.assertEqual(slow["early"], 1)
        self.assertEqual(slow["late"], 3)
        self.assertEqual(slow["max_late_run"], 2)
        self.assertEqual(slow["fps"], round(59.94 * 6 / 15, 4))
        fast = qualify.cadence([1, 2, 2, 1], 60)
        self.assertEqual(fast["on_time"], 2)
        self.assertEqual(fast["late"], 2)
        self.assertEqual(fast["over_2vb"], 0)
        for bad in ([], [0], [1, -2]):
            with self.assertRaises(ValueError):
                qualify.cadence(bad, 30)

    def test_opening_excluded_and_cut_death_retained(self):
        r, vb = qualify.scene(Path("a/engine.log"), fixture())
        self.assertEqual(r["n"], 600)
        self.assertEqual(sum(vb), 1201)
        self.assertEqual(r["max_vb"], 3)
        self.assertEqual(r["opening_longest"], 5)
        self.assertEqual(r["sampled_distance"], 19)
        self.assertEqual((r["cut"], r["dead"], r["switched"]), (2, 7, 1))

    def test_incomplete_or_wrong_profile(self):
        for old, new in (("xbar=166", "xbar=111"), ("walk=1", "walk=0"), ("samples=600", "samples=599"),
                         ("vb=5", "vb=1"), ("late=1", "late=0"), ("intervals=10", "intervals=9"),
                         ("switched=1", "switched=601"), ("vb=2", "vb=0"), ("start_ms=5000", "start_ms=12000")):
            with self.subTest(old=old):
                with self.assertRaises(ValueError):
                    qualify.scene(Path("a/engine.log"), fixture().replace(old, new))

    def test_coverage_csv_and_marker(self):
        with tempfile.TemporaryDirectory() as tmp:
            pack, a, b = [Path(tmp) / s for s in ("pack.zip", "a", "b")]
            with zipfile.ZipFile(pack, "w") as data:
                data.writestr("maps/garden1.bsp", b"")
                data.writestr("maps/garden1.scr", b"")
            a.write_text(fixture(), encoding="utf-8")
            b.write_text(fixture(60), encoding="utf-8")
            out = io.StringIO()
            qualify.write_csv(qualify.audit([a, b], pack), out)
            table = list(csv.DictReader(io.StringIO(out.getvalue())))
            self.assertEqual([r["target"] for r in table], ["30", "60"])
            self.assertEqual([r["late"] for r in table], ["1", "1"])
            with self.assertRaises(ValueError):
                qualify.audit([a], pack)
            with self.assertRaises(ValueError):
                qualify.audit([a, b, b], pack)
            a.write_text(fixture().replace("VITA EXIT", ""), encoding="utf-8")
            with self.assertRaises(ValueError):
                qualify.audit([a, b], pack)


if __name__ == "__main__":
    unittest.main()
