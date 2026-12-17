"""Offline tests for series.py. No game assets or window required."""
import csv
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import series


class SeriesTests(unittest.TestCase):
    def test_schedule(self):
        order = list(series.schedule(["base", "prev", "new"], 3))
        for i in range(3):
            self.assertEqual({name for _, name in order[i::3]}, {"base", "prev", "new"})
        self.assertEqual([v for _, v in series.schedule(["a", "b"], 2)], list("abba"))

    def test_noise(self):
        self.assertEqual(series.verdict([5, 6], [1, 2, 3]), "insufficient")
        self.assertEqual(series.verdict([4, 5, 6], [1, 2, 4]), "overlap")
        self.assertEqual(series.verdict([4, 5, 6], [1, 2, 3]), "faster")
        self.assertEqual(series.verdict([1, 2, 3], [4, 5, 6]), "slower")
        self.assertEqual(series.verdict([1, 2, 3], [4, 5, 6], identical=True), "drift")

    def test_protocol_mismatch(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(series, "ROOT", Path(tmp)), patch.object(series, "inputs", return_value={}):
            ref = series.folder("ref")
            ref.mkdir()
            series.save(ref / "manifest.json", {"baseline": "ref", "settings": {}})
            series.save(ref / "results.json", [])
            with self.assertRaisesRegex(ValueError, "protocol"):
                series.run("next", "ref", 3)
            self.assertFalse(series.folder("next").exists())

    def test_cpu_modes(self):
        def row(t, other):
            return dict(total_ms=10, thread_cpu_total_ms=t, process_cpu_total_ms=t + other)
        before = row(0, 0)
        self.assertEqual(series.classify(before, [row(10, 0), row(20, 0)]), "low")
        self.assertEqual(series.classify(before, [row(10, 4), row(20, 8)]), "high")
        self.assertEqual(series.classify(before, [row(10, 0), row(20, 8)]), "mixed")
        self.assertEqual(series.classify({}, [row(10, 0), row(20, 8)]), "unknown")

    @patch.object(series, "WARMUP", 1)
    @patch.object(series, "COUNT", 2)
    def test_window(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "summary.txt").touch()
            (root / "run.log").write_text("Version: test\n*Video adapter: test\n*OpenGL version: test\n"
                                          "[Projection] raster=GPU fp32\n[LevelMesh] verified\n")

            def write(name, data):
                with (root / name).open("w", newline="") as stream:
                    writer = csv.DictWriter(stream, fieldnames=data[0].keys())
                    writer.writeheader()
                    writer.writerows(data)

            frames = [dict(frame_index=i, timer=i, level_id=306, game_mode1=1, num_plyr=1,
                           frame_presents=1, loading_stage=-1, bool_demo_mode=1, total_ms=t,
                           renderer_draw_triangles_ms=1, level_draw_1p_ms=2, swap_window_ms=1,
                           frame_draws=10, frame_vertices=100) for i, t in enumerate([99, 3, 5])]
            write("frame_times.csv", frames)
            write("present_times.csv", [dict(frame_index=i, phase=0, width=512, height=216) for i in range(3)])
            write("gpu_frame_times.csv", [dict(frame_index=i, gpu_ms=t) for i, t in [(2, 3), (0, 55), (1, 1)]])
            result = series.measure(root)
            self.assertEqual((result["mean"], result["p95"], result["gpu"]), (4, 5, 2))
            write("gpu_frame_times.csv", [dict(frame_index=1, gpu_ms=1)])
            self.assertIsNone(series.measure(root)["gpu"])
            write("frame_times.csv", frames[:-1])
            with self.assertRaisesRegex(ValueError, "incomplete"):
                series.measure(root)


if __name__ == "__main__":
    unittest.main()
