#!/usr/bin/env python3
"""Unit checks for the shared SLCONS hard-wall filter (#194)."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))

from s57_slcons import (
    catslc_number,
    is_hard_wall_slcons_part,
    is_open_pier_line,
    is_submerged_slcons,
    watlev_number,
)


class SlconsWallFilterTest(unittest.TestCase):
    def test_catslc4_zero_width_lines_are_ignored(self):
        for geom_type in ("LineString", "MultiLineString"):
            with self.subTest(geom_type=geom_type):
                self.assertTrue(is_open_pier_line(4, geom_type))
                self.assertFalse(is_hard_wall_slcons_part(4, geom_type))

    def test_catslc4_area_geometry_is_outside_decision_scope(self):
        for geom_type in ("Polygon", "MultiPolygon"):
            with self.subTest(geom_type=geom_type):
                self.assertFalse(is_open_pier_line(4, geom_type))
                self.assertTrue(is_hard_wall_slcons_part(4, geom_type))

    def test_catslc5_and6_linear_walls_remain_hard(self):
        for catslc in (5, 6):
            for geom_type in ("LineString", "MultiLineString", "Polygon"):
                with self.subTest(catslc=catslc, geom_type=geom_type):
                    self.assertFalse(is_open_pier_line(catslc, geom_type))
                    self.assertTrue(is_hard_wall_slcons_part(catslc, geom_type))

    def test_unsupported_or_missing_catslc_is_not_a_wall(self):
        for catslc in (None, "", "not-a-number", 0, 15, 16):
            with self.subTest(catslc=catslc):
                self.assertFalse(is_hard_wall_slcons_part(catslc, "LineString"))

    def test_non_wall_geometry_is_not_promoted_by_catslc(self):
        for catslc in (4, 5, 6):
            with self.subTest(catslc=catslc):
                self.assertFalse(is_hard_wall_slcons_part(catslc, "Point"))

    def test_numeric_strings_follow_existing_ingest_conversion(self):
        self.assertEqual(catslc_number("4"), 4.0)
        self.assertEqual(watlev_number("3"), 3.0)
        self.assertTrue(is_open_pier_line("4", "LineString"))
        self.assertTrue(is_hard_wall_slcons_part("6", "LineString"))

    def test_watlev3_submerged_is_skipped_for_lines_and_polygons(self):
        for watlev in (3, 3.0, "3"):
            for catslc in (4, 5, 6):
                for geom_type in ("LineString", "MultiLineString", "Polygon", "MultiPolygon"):
                    with self.subTest(watlev=watlev, catslc=catslc, geom_type=geom_type):
                        self.assertTrue(is_submerged_slcons(watlev))
                        self.assertFalse(is_hard_wall_slcons_part(catslc, geom_type, watlev))

    def test_watlev_2_4_and_missing_keep_existing_behavior(self):
        for watlev in (2, 4, "2", "4", None, "", float("nan")):
            with self.subTest(watlev=watlev):
                self.assertFalse(is_submerged_slcons(watlev))
                for geom_type in ("Polygon", "MultiPolygon"):
                    self.assertTrue(is_hard_wall_slcons_part(4, geom_type, watlev))
                for catslc in (5, 6):
                    for geom_type in ("LineString", "MultiLineString", "Polygon", "MultiPolygon"):
                        self.assertTrue(is_hard_wall_slcons_part(catslc, geom_type, watlev))
                self.assertFalse(is_hard_wall_slcons_part(4, "LineString", watlev))


if __name__ == "__main__":
    unittest.main()
