#!/usr/bin/env python3
"""Rejected #218 hand-ramp partition-of-unity baseline (exact port from #220)."""
from __future__ import annotations

from compat import candidates220


def run(feat, params):
    return candidates220.memberships_218(feat)
