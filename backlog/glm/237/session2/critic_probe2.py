#!/usr/bin/env python3
"""Critic sensitivity: COMPACT_RATIO margin on channel-like closed loops, and
threshold perturbation (+/-25%) against open controls, limits2 and named cases."""
import os, sys, json
import numpy as np
import importlib.util
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

def fresh():
    spec = importlib.util.spec_from_file_location('axx', os.path.join(HERE, 'axis_prototype.py'))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m

import critic_probe as CP  # reuses depth_field/run; runs base probes again

# (a) short dumbbell: basins 120 m apart -> enclosing loop less elongated
D1b = CP.depth_field(60, 60, [('disc', (100, 300, 150), 10.0),
                              ('disc', (500, 300, 150), 10.0),
                              ('capsule', (140, 300, 460, 300, 50), 8.0)])
s1b = CP.line_snd(100, 300, 500, 300, 8.6)
print('-- P1b short dumbbell (real channel, tight basins)')
CP.run('P1b_dumbbell_short', D1b, [4, 6, 8], s1b)

# (b) pit aspect ladder through the compact gate: capsule length fixed, halfwidth varies
print('-- P2 pit aspect ladder (truth: no channel in all)')
for hw, tag in [(40, 'a5.5'), (55, 'a6'), (80, 'a7.5'), (110, 'a9.5')]:
    Dp = CP.depth_field(80, 60, [('capsule', (150, 300, 650, 300, hw), 7.0)])
    sp = [(x, 300 + 8 * np.sin(x * 0.05), 6.8) for x in range(200, 620, 60)]
    CP.run('P2_pit_' + tag, Dp, [4, 6], sp)
