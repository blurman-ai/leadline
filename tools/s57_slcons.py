"""Shared CATSLC hard-wall rule for the transitional S-57 ingesters.

Author decision #194: a zero-width CATSLC 4 linear pier is treated as a pile-supported/open
structure, not as a vertical seabed wall. Area geometry is outside that decision's scope.
"""
import math

_HARD_WALL_CATSLC = {4.0, 5.0, 6.0}
_LINEAR_GEOMETRIES = {"LineString", "MultiLineString"}
_WALL_CAPABLE_GEOMETRIES = _LINEAR_GEOMETRIES | {"Polygon", "MultiPolygon"}


def catslc_number(value):
    """Numeric CATSLC, or -1 when the source value is absent/non-numeric."""
    try:
        out = float(value)
    except (TypeError, ValueError):
        return -1.0
    return out if math.isfinite(out) else -1.0


def is_open_pier_line(catslc, geom_type):
    """True only for the zero-width linear CATSLC 4 piers ignored by #194."""
    return catslc_number(catslc) == 4.0 and geom_type in _LINEAR_GEOMETRIES


def is_hard_wall_slcons_part(catslc, geom_type):
    """True when this SLCONS part remains a hard wall constraint."""
    return (geom_type in _WALL_CAPABLE_GEOMETRIES and catslc_number(catslc) in _HARD_WALL_CATSLC
            and not is_open_pier_line(catslc, geom_type))
