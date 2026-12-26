"""Shared CATSLC/WATLEV hard-wall rule for the transitional S-57 ingesters.

Author decision #194: a zero-width CATSLC 4 linear pier is treated as a pile-supported/open
structure, not as a vertical seabed wall.
Author decision #291: an SLCONS object with WATLEV=3 (always under water/submerged) is never a
hard wall, neither as line nor as polygon.
"""
import math

_HARD_WALL_CATSLC = {4.0, 5.0, 6.0}
_WATLEV_SUBMERGED = 3.0
_LINEAR_GEOMETRIES = {"LineString", "MultiLineString"}
_WALL_CAPABLE_GEOMETRIES = _LINEAR_GEOMETRIES | {"Polygon", "MultiPolygon"}


def _numeric_code(value):
    """Numeric S-57 enum code, or -1 when the source value is absent/non-numeric."""
    try:
        out = float(value)
    except (TypeError, ValueError):
        return -1.0
    return out if math.isfinite(out) else -1.0


def catslc_number(value):
    """Numeric CATSLC, or -1 when the source value is absent/non-numeric."""
    return _numeric_code(value)


def watlev_number(value):
    """Numeric WATLEV, or -1 when the source value is absent/non-numeric."""
    return _numeric_code(value)


def is_submerged_slcons(watlev):
    """True when S-57 WATLEV marks the structure as always under water/submerged (3)."""
    return watlev_number(watlev) == _WATLEV_SUBMERGED


def is_open_pier_line(catslc, geom_type):
    """True only for the zero-width linear CATSLC 4 piers ignored by #194."""
    return catslc_number(catslc) == 4.0 and geom_type in _LINEAR_GEOMETRIES


def is_hard_wall_slcons_part(catslc, geom_type, watlev=None):
    """True when this SLCONS part remains a hard wall constraint."""
    return (geom_type in _WALL_CAPABLE_GEOMETRIES and catslc_number(catslc) in _HARD_WALL_CATSLC
            and not is_open_pier_line(catslc, geom_type) and not is_submerged_slcons(watlev))
