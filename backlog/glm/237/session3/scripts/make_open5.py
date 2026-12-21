#!/usr/bin/env python3
"""#237 session 3 OPEN controls for round rF, from the rE critic findings (orchestrator; open to
executors). Class definitions: a channel is open at least at one end and >= 6 widths long; a closed
flat-bottom pit (aspect 1-10) and a pit chain are not channels.
  o5_rect_pit_a5_dx10        closed rectangular flat-bottom pit 400 x 80 m, rot 30, floor soundings  no channel
  o5_capsule_pit_a7_dx12     closed capsule (stadium) flat-bottom pit 560 x 80 m, rot 110             no channel
  o5_rect_pit_a9_dx10        closed rectangular flat-bottom pit 720 x 80 m, rot 0                      no channel
  o5_pitchain_rect_dx12      3 rectangular pits 200 x 110 m, isthmus centre only 0.3 m below bank      no channel
  o5_pitchain_round_dx15     4 round pits d 200 m, saddles 0.4 m below bank                           no channel
  o5_dredged_open_dx10       flat-floored rectangular-section channel 90 m wide, one end leaves the
                             scene, the other ends inside (same cross-section as the pits)             channel
  o5_pitpair_narrow_{a,b}    2 narrow rectangular pits 160 x 30 m, isthmus centre 0.3/0.25 m below bank  no channel
"""
import json, math
import numpy as np
import make_limit_controls as L
M = L.M
OUT = L.HERE.parent / 'F21' / 'limit_controls5'
L.OUT = OUT
BANK = 5.0


def rot(X, Y, cx, cy, deg):
    r = math.radians(deg)
    return (X - cx) * math.cos(r) + (Y - cy) * math.sin(r), -(X - cx) * math.sin(r) + (Y - cy) * math.cos(r)


def s_rect(u, v, hl, hw):          # signed inside distance of a rectangle
    return np.minimum(hl - np.abs(u), hw - np.abs(v))


def s_stadium(u, v, hl, hw):
    au = np.abs(u)
    return hw - np.where(au <= hl, np.abs(v), np.hypot(au - hl, v))


def prof(s, relief, wall=20.0):    # bank -> flat floor across a wall of `wall` m
    return BANK + relief * np.clip((s + wall) / (2 * wall), 0, 1)


def levels(z):
    lo, hi = float(z.min()), float(z.max())
    return np.arange(math.floor(lo) + 1.0, hi - 0.2, 1.0).tolist()


def grid(dx, n):
    return np.meshgrid(np.arange(n) * dx, np.arange(n) * dx)


def main():
    OUT.mkdir(exist_ok=True); man = {'scenes': {}}; none = lambda X: np.zeros(X.shape, bool)
    dx = 10.0; X, Y = grid(dx, 161)
    u, v = rot(X, Y, 800, 800, 30); z = prof(s_rect(u, v, 200, 40), 6.0)
    man['scenes']['o5_rect_pit_a5_dx10'] = L.build('o5_rect_pit_a5_dx10', 'basin', z, dx, none(X), levels(z), snd_step=3)
    dx = 12.0; X, Y = grid(dx, 151)
    u, v = rot(X, Y, 900, 900, 110); z = prof(s_stadium(u, v, 240, 40), 5.0)
    man['scenes']['o5_capsule_pit_a7_dx12'] = L.build('o5_capsule_pit_a7_dx12', 'basin', z, dx, none(X), levels(z), snd_step=4)
    dx = 10.0; X, Y = grid(dx, 161)
    u, v = rot(X, Y, 800, 800, 0); z = prof(s_rect(u, v, 360, 40), 4.0)
    man['scenes']['o5_rect_pit_a9_dx10'] = L.build('o5_rect_pit_a9_dx10', 'basin', z, dx, none(X), levels(z), snd_step=5)
    dx = 12.0; X, Y = grid(dx, 151)
    u, v = rot(X, Y, 900, 900, 20)
    s = np.max([s_rect(u - k * 260.0, v, 100, 55) for k in (-1, 0, 1)], axis=0)
    z = prof(s, 7.0)
    isth = (np.abs(v) < 55) & (np.abs(u) < 390) & (z < BANK + 0.3)
    z = np.where(isth, BANK + 0.3, z)        # isthmus centre 0.3 m below bank
    man['scenes']['o5_pitchain_rect_dx12'] = L.build('o5_pitchain_rect_dx12', 'basin', z, dx, none(X), levels(z), snd_step=4)
    dx = 15.0; X, Y = grid(dx, 141)
    u, v = rot(X, Y, 1050, 1050, -35)
    s = np.max([100.0 - np.hypot(u - k * 280.0, v) for k in (-1.5, -0.5, 0.5, 1.5)], axis=0)
    z = prof(s, 6.0, wall=30.0)
    sad = (np.abs(v) < 60) & (np.abs(u) < 520) & (z < BANK + 0.4)
    z = np.where(sad, BANK + 0.4, z)
    man['scenes']['o5_pitchain_round_dx15'] = L.build('o5_pitchain_round_dx15', 'basin', z, dx, none(X), levels(z), snd_step=4)
    dx = 10.0; X, Y = grid(dx, 161)
    u, v = rot(X, Y, 0, 900, 15)              # starts at the west edge, runs 1100 m into the scene
    s = s_rect(u - 550.0, v, 600, 45); s = np.where(u < 0, np.minimum(45 - np.abs(v), 1e3), s)
    z = prof(s, 5.0)
    truth = z - BANK > 0.25 * 5.0
    pts = np.array([[0.0 - 50 * math.cos(math.radians(15)), 900 - 50 * math.sin(math.radians(15))],
                    [1150 * math.cos(math.radians(15)), 900 + 1150 * math.sin(math.radians(15))]])
    man['scenes']['o5_dredged_open_dx10'] = L.build('o5_dredged_open_dx10', 'channel', z, dx, truth, levels(z),
        axes=[{'points_xy': pts.tolist(), 'width_m': 90.0}], snd_step=4)
    dx = 10.0; X, Y = grid(dx, 161)
    for tag, ang, gap in (('a', 0.0, 0.3), ('b', 55.0, 0.25)):
        u, v = rot(X, Y, 800, 800, ang)
        s2 = np.max([s_rect(u - k * 125.0, v, 80, 15) for k in (-1, 1)], axis=0)
        z = prof(s2, 9.0, wall=15.0)
        isth = (np.abs(v) < 15) & (np.abs(u) < 100) & (z < BANK + gap)
        z = np.where(isth, BANK + gap, z)
        man['scenes'][f'o5_pitpair_narrow_{tag}_dx10'] = L.build(f'o5_pitpair_narrow_{tag}_dx10', 'basin', z, dx, none(X), levels(z), snd_step=3)
    json.dump(man, open(OUT / 'manifest.json', 'w'), indent=1); print('ok', list(man['scenes']))


if __name__ == '__main__':
    main()
