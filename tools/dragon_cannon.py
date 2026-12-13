"""The example gun pack's model: packs/.examples/dragon-guns/models/dragon_cannon.obj, the Dragon Cannon of
docs/CONTENT-PACKS.md ("A folder pack example"). A 3-inch gun dressed as a dragon: a scaled neck for a barrel, the head
round the muzzle with open jaws, horns and red eyes, spines along the top and two folded wings on the cradle. The jaws end at the stock muzzle (2.86 m), where the
muzzle flash shows. Built on
the 3-inch pedestal (model_keep=Stand,US_3in_base,Bofors Hand Crank), same method as sg2_heavy.py.

Usage: python dragon_cannon.py <models folder> [--preview <folder>]
       (needs the game installed and UnityPy; run python WITHOUT -I, from tools/)
"""
import pathlib
import sys

from make_sidegrade_models import *          # Model, shapes, X3/Y3 = the 3-inch bore
import make_turret_models as tm
from sg2_heavy import shift_parts
from sg3_heavy import KdPaint

SCALE = KdPaint('dragon_green', (0.16, 0.36, 0.20))
BELLY = KdPaint('dragon_belly', (0.62, 0.55, 0.30))
HORN = KdPaint('dragon_horn', (0.85, 0.80, 0.62))
EYE = KdPaint('dragon_eye', (0.90, 0.12, 0.06))


def dragon_cannon():
    m = Model('dragon_cannon', 'us3', keep=['Stand', 'US_3in_base', 'Bofors Hand Crank'], item='Dragon Cannon')
    t, b = m.turret(), m.barrel()
    # the neck: scaled bands down the barrel, thinning towards the head; the bore runs through it
    z, r = -0.55, 0.13
    while z < 2.1:
        lathe(b, SCALE, (0, 0, z), (0, 0, 1), [(0, r), (0.14, r * 0.93), (0.14, 0.0)], seg=12, smooth=False)
        z += 0.14; r = max(0.085, r - 0.004)
    for k in range(9):                                                                    # spines along the top
        zz = -0.35 + 0.26 * k
        lathe(b, HORN, (0, 0.08, zz), (0, 1, -0.4), [(0, 0.03), (0.09 - 0.004 * k, 0.0)], seg=6)
    # the head: upper jaw with the snout, lower jaw dropped open, the bore's mouth between them at the stock muzzle
    chamfer_box(b, SCALE, (0, 0.07, 2.35), (0.28, 0.17, 0.5), 0.05)                         # skull
    chamfer_box(b, SCALE, (0, 0.07, 2.7), (0.19, 0.1, 0.35), 0.035)                          # snout
    box(b, BELLY, (0, -0.11, 2.55), (0.19, 0.05, 0.55), r=(14, 0, 0))                         # lower jaw, open
    lathe(b, DARK, (0, 0, 2.31), (0, 0, 1), [(0, 0.06), (0.55, 0.06), (0.55, 0.0)], seg=12)  # the throat (the real bore)
    for sx in (-1, 1):
        cyl(b, HORN, (sx * 0.08, 0.14, 2.25), (sx * 0.15, 0.34, 1.98), 0.035, 0.004, seg=8)  # horns
        box(b, EYE, (sx * 0.135, 0.11, 2.42), (0.02, 0.035, 0.06))                          # eyes
        box(b, DARK, (sx * 0.05, 0.12, 2.87), (0.025, 0.02, 0.02))                           # nostrils
        for k in range(3):                                                                   # teeth
            zz = 2.58 + 0.1 * k
            cyl(b, HORN, (sx * 0.065, 0.02, zz), (sx * 0.065, -0.035, zz), 0.014, 0.0, seg=5)
            cyl(b, HORN, (sx * 0.06, -0.08 + 0.025 * k, zz - 0.05), (sx * 0.06, -0.03 + 0.025 * k, zz - 0.05), 0.012, 0.0, seg=5)
    # the chest round the breech, and two folded wings on the cradle (they elevate with the gun)
    chamfer_box(t, SCALE, (0, -0.05, -0.45), (0.36, 0.34, 0.5), 0.07)
    box(t, BELLY, (0, -0.2, -0.45), (0.26, 0.06, 0.46))
    wing = [(-0.7, 0.0), (0.25, 0.06), (0.0, 0.26), (-0.3, 0.42), (-0.55, 0.3)]
    for sx in (-1, 1):
        extrude(t, SCALE, wing, (0, 0, 1), (0, 1, 0), (1, 0, 0), sx * 0.19, sx * 0.21)
        for zz, yy in ((-0.3, 0.42), (0.0, 0.26)):                                         # wing bones
            cyl(t, HORN, (sx * 0.2, 0.04, -0.2), (sx * 0.2, yy, zz), 0.012, seg=5)
    shift_parts(m, (X3, Y3, 0))
    return m


def main():
    out = pathlib.Path(sys.argv[1])
    m = dragon_cannon()
    n = m.write(out)
    print('%-20s %5d triangles  keep=%s' % (m.name, n, ','.join(m.keep)))
    if '--preview' in sys.argv:
        prev = pathlib.Path(sys.argv[sys.argv.index('--preview') + 1]); prev.mkdir(parents=True, exist_ok=True)
        tm.detail_sheet([m], prev / 'dragon_cannon.png')


if __name__ == '__main__':
    main()
