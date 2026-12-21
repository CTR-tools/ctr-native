"""Offline tests for series.py. No game assets or window required."""
import csv
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import series


class SeriesTests(unittest.TestCase):
    def test_sector_worker_belongs_to_frozen_variant(self):
        self.assertEqual(series.variant_args({}), [])
        self.assertEqual(series.variant_args({"parallel_sectors": False}), [])
        self.assertEqual(series.variant_args({"parallel_sectors": True}), ["--bench-parallel-sectors"])

    def test_detail(self):
        self.assertEqual(series.variant_args({"settings": {"detail": True}}), ["--perf-detail"])
        frames = [dict(gl_draw_calls="2", gl_draw_ms=".5", gl_draw_max_ms=".4"),
                  dict(gl_draw_calls="4", gl_draw_ms="1", gl_draw_max_ms=".3")]
        self.assertEqual(series.detail_metrics(frames)["gl_draw"], dict(calls=3, ms=.75, longest=.4))
        with self.assertRaises(ValueError):
            series.detail_metrics([{}])

    def test_schedule(self):
        order = list(series.schedule(["base", "prev", "new"], 3))
        for i in range(3):
            self.assertEqual({name for _, _, name in order[i::3]}, {"base", "prev", "new"})
        self.assertEqual([v for _, _, v in series.schedule(["a", "b"], 2)], list("abba"))

    def test_suite_schedule(self):
        tracks = series.suite_args()
        self.assertEqual(series.TRACKS, {
            "dingo-canyon": "0", "hot-air-skyway": "7", "sunset-vista": "local:sunset-vista",
        })
        runs = list(series.schedule(["a", "b"], 2, tracks))
        self.assertEqual(len(runs), 4 * len(tracks))
        for track, flags in tracks.items():
            self.assertEqual([v for _, t, v in runs if t == track], list("abba"))
            self.assertNotIn("--bench-full-detail", flags)
            self.assertEqual(flags[flags.index("--bench-level") + 1], series.TRACKS[track])

    def test_grid16(self):
        grids = series.grid_args()
        self.assertEqual(set(grids), {"dingo-canyon", "sunset-vista"})
        for track, args in grids.items():
            self.assertEqual(args[args.index("--bench-level") + 1], series.TRACKS[track])
            self.assertIn("--bench-grid16", args)
            self.assertNotIn("--bench-grid16", series.suite_args()[track])
        frames = [dict(frame_index=str(i), grid_spawned="16", grid_submitted="16", grid_moving="16",
                       **dict.fromkeys(series.GRID_STAGES, str(i)))
                  for i in (1, 2)]
        self.assertEqual(series.grid_metrics(frames)["mainframe_execute_instances_ms"], 1.5)
        self.assertEqual(series.window(True), (4, 60))
        parked = [dict(row, grid_moving="0", frame_index=str(i-1)) for i, row in enumerate(frames)]
        self.assertEqual(series.grid_start(parked + frames, 2), (2, parked))
        with self.assertRaises(ValueError):
            series.grid_start(parked, 2)
        with self.assertRaises(ValueError):
            series.grid_start(frames, 2)
        with self.assertRaisesRegex(ValueError, "moving karts"):
            series.grid_metrics(frames, moving=False)
        for key in ("grid_spawned", "grid_submitted", "grid_moving"):
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, "frame 2"):
                series.grid_metrics([frames[0], dict(frames[1], **{key: "15"})])

    def test_average_includes_every_launch(self):
        runs = [dict(variant="new", mode=m, mean=t, level_draw_1p_ms=3, frame_draws=10)
                for m, t in [("low", 32), ("high", 24), ("high", 25), ("mixed", 39)]]
        runs.append(dict(variant="old", mean=50))
        self.assertEqual(series.averages(runs, "new")["mean"], 30)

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
                           frame_draws=10, frame_vertices=100, mainframe_level_geometry_ms=2.5) for i, t in enumerate([99, 3, 5])]
            write("frame_times.csv", frames)
            write("present_times.csv", [dict(frame_index=i, phase=0, width=512, height=216) for i in range(3)])
            write("gpu_frame_times.csv", [dict(frame_index=i, gpu_ms=t) for i, t in [(2, 3), (0, 55), (1, 1)]])
            result = series.measure(root)
            self.assertEqual((result["mean"], result["p95"], result["gpu"]), (4, 5, 2))
            with self.assertRaisesRegex(ValueError, "wrong track"):
                series.measure(root, "7")
            self.assertEqual(series.measure(root, "local:sunset-vista")["geometry_ms"], 2.5)
            write("gpu_frame_times.csv", [dict(frame_index=1, gpu_ms=1)])
            self.assertIsNone(series.measure(root)["gpu"])
            (root / "run.log").write_text("[LevelMesh] verified\n")
            with self.assertRaisesRegex(ValueError, "missing native raster"):
                series.measure(root)
            (root / "run.log").write_text("")
            with self.assertRaisesRegex(ValueError, "missing native mesh"):
                series.measure(root, "local:sunset-vista")
            write("frame_times.csv", frames[:-1])
            with self.assertRaisesRegex(ValueError, "incomplete"):
                series.measure(root)


if __name__ == "__main__":
    unittest.main()
