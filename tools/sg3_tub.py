"""Third batch of Tub Turret models, on the single Oerlikon in its tub: the 2 cm Flak 30 (the naval C/30 of the S-boats,
the Flak 38's slower parent) and the Solothurn S-18/100 20 mm anti-tank rifle on a pintle. Same method and paints as
sg2_medium.py (the Oerlikon's own baked atlas, squeezed onto flat patches).

Usage: python sg3_tub.py <models folder> [--preview <folder>] [--only name,name] [--closeups]
       (needs the game installed and UnityPy; run python WITHOUT -I, from tools/)
"""
import math
import pathlib
import sys

import numpy as np

import make_turret_models as tm
from make_sidegrade_models import *                     # noqa: F401,F403  Model, paints, shapes, closeup_sheet
from make_sidegrade_models import Model, closeup_sheet
from sg2_medium import OER, OER_BAR, OER_MAG, ring_sight, shoulder_rests


def flak30():
    """2 cm Flak 30 / C/30: a long smooth receiver (no ribs, unlike the Flak 38), the curved 20-round box in from the
    left, a long barrel with the slim cone flash hider and the large ring sight on an arm to the left. The mount's
    shoulder rests are kept."""
    m = Model('flak30', 'tub20', item='2 cm Flak 30')
    t, b = m.turret(), m.barrel()
    P = OER
    chamfer_box(t, P, (0.0, 0.015, -0.08), (0.12, 0.17, 1.0), 0.03)                            # receiver
    box(t, P, (0.0, 0.105, -0.12), (0.085, 0.016, 0.78))                                       # top cover
    lathe(t, P, (0.0, 0.01, -0.58), (0, 0, -1), [(0, 0.05), (0.05, 0.05), (0.08, 0.03), (0.09, 0.0)], seg=14)   # buffer
    box(t, P, (0.0, -0.1, -0.26), (0.05, 0.06, 0.2))                                           # trigger housing
    cyl(t, P, (0.06, 0.04, -0.12), (0.15, 0.04, -0.12), 0.011, seg=8)                           # cocking lever
    lathe(t, P, (0.15, 0.04, -0.12), (1, 0, 0), [(0, 0.02), (0.03, 0.02), (0.04, 0.0)], seg=10)
    # the 20-round box: a feed housing on the left, the box curving forward as it goes out
    box(t, P, (-0.08, 0.03, 0.04), (0.04, 0.13, 0.17))
    for k in range(5):
        a = math.radians(4 * k)
        chamfer_box(t, OER_MAG, (-0.125 - 0.05 * k, 0.03, 0.04 + 0.05 * k * math.sin(a)), (0.052, 0.11, 0.15), 0.01, axis=0)
    box(t, DARK, (-0.08, 0.11, 0.04), (0.03, 0.03, 0.05))                                       # magazine catch
    # big ring sight forward on an arm to the left, eyepiece at the back
    box(t, P, (-0.13, 0.13, 0.16), (0.14, 0.014, 0.03))
    ring_sight(t, DARK, (-0.2, 0.25, 0.16), 0.085, spokes=6, post_to=(-0.2, 0.13, 0.16))
    box(t, P, (-0.13, 0.13, -0.38), (0.14, 0.014, 0.03))
    box(t, DARK, (-0.2, 0.18, -0.38), (0.02, 0.1, 0.02))
    box(t, DARK, (-0.2, 0.23, -0.38), (0.035, 0.035, 0.008))
    shoulder_rests(t, 0.06, 0.1, -0.52)
    lathe(b, OER_BAR, (0.0, 0.0, 0.42), (0, 0, 1), [(0, 0.052), (0.14, 0.052), (0.14, 0.03), (0.24, 0.026), (1.45, 0.02),
                                                 (1.45, 0.023), (1.5, 0.023), (1.72, 0.038), (1.72, 0.03), (1.7, 0.0)], seg=16)
    box(b, P, (0.0, 0.035, 1.85), (0.006, 0.03, 0.012))                                       # front sight
    return m


def s18():
    """Solothurn S-18/100 on a pintle: the long slim bullpup body with the shoulder pad and rear leg behind, the 10-round
    box sticking out flat on the left, a long thin barrel with the round perforated muzzle brake, the scope offset to
    the left and the bipod folded under the barrel. The Oerlikon's pedestal and cradle stay (it was never a naval
    gun: this is the pintle a crew would make)."""
    m = Model('solothurn_s18', 'tub20', keep=['Mount', 'Mount3_Holder'], item='Solothurn S-18/100')
    t, b = m.turret(), m.barrel()
    P = OER
    chamfer_box(t, P, (0.0, 0.0, -0.2), (0.085, 0.11, 1.0), 0.02)                              # body (barrel jacket + action)
    lathe(t, P, (0.0, 0.0, 0.3), (0, 0, 1), [(0, 0.04), (0.18, 0.036), (0.18, 0.0)], seg=12)     # jacket nose
    # the curved shoulder pad and the rear monopod at the back
    for sx in (-1, 1):
        box(t, P, (sx * 0.03, 0.0, -0.72), (0.012, 0.05, 0.06))
    arc = [(0.1 * math.sin(a), 0.1 * math.cos(a) - 0.02, -0.76) for a in np.radians(np.linspace(-70, 70, 9))]
    tube(t, LEATHER, arc, 0.022, seg=8)
    cyl(t, P, (0.0, -0.06, -0.66), (0.0, -0.2, -0.66), 0.013, seg=8)                            # rear leg, folded short
    cyl(t, P, (0.0, -0.2, -0.66), (0.0, -0.21, -0.66), 0.03, seg=10)
    # pistol grip and trigger ahead of the pad
    extrude(t, LEATHER, [(-0.46, -0.06), (-0.42, -0.06), (-0.44, -0.17), (-0.48, -0.17)], (0, 0, 1), (0, 1, 0), (1, 0, 0), -0.016, 0.016)
    tube(t, P, [(0, -0.06, -0.38), (0, -0.09, -0.385), (0, -0.095, -0.41), (0, -0.075, -0.44)], 0.004, seg=6)
    # the 10-round box flat out to the left, a feed lip into the body
    box(t, P, (-0.06, 0.0, -0.1), (0.04, 0.07, 0.12))
    chamfer_box(t, OER_MAG, (-0.2, 0.0, -0.1), (0.24, 0.06, 0.1), 0.008, axis=0)
    box(t, DARK, (-0.325, 0.0, -0.1), (0.012, 0.065, 0.105))
    # cocking handle on the right
    cyl(t, P, (0.045, 0.02, -0.2), (0.11, 0.02, -0.2), 0.01, seg=8)
    lathe(t, P, (0.11, 0.02, -0.2), (1, 0, 0), [(0, 0.016), (0.025, 0.016), (0.03, 0.0)], seg=8)
    # scope on a mount to the upper left
    box(t, P, (-0.05, 0.07, 0.0), (0.06, 0.03, 0.05))
    box(t, P, (-0.05, 0.07, -0.25), (0.06, 0.03, 0.05))
    lathe(t, DARK, (-0.075, 0.115, -0.38), (0, 0, 1), [(0, 0.0), (0, 0.022), (0.06, 0.022), (0.08, 0.015), (0.42, 0.015),
                                                     (0.44, 0.024), (0.52, 0.024), (0.52, 0.0)], seg=12)
    # barrel: thin and long, the round brake with rows of holes, the folded bipod legs along it
    lathe(b, OER_BAR, (0.0, 0.0, 0.48), (0, 0, 1), [(0, 0.03), (0.08, 0.026), (0.95, 0.019)], seg=12, caps=False)
    prof = [(0.95, 0.019), (0.95, 0.035)]
    z = 0.95
    for k in range(4):
        prof += [(z + 0.03, 0.035), (z + 0.03, 0.028), (z + 0.045, 0.028), (z + 0.045, 0.035)]
        z += 0.045
    prof += [(z + 0.03, 0.035), (z + 0.03, 0.0)]
    lathe(b, P, (0.0, 0.0, 0.48), (0, 0, 1), prof, seg=14)
    box(b, P, (0.0, -0.035, 0.62), (0.07, 0.025, 0.04))                                        # bipod clamp
    for sx in (-1, 1):
        cyl(b, P, (sx * 0.03, -0.045, 0.62), (sx * 0.025, -0.04, 1.08), 0.009, seg=6)
        box(b, P, (sx * 0.025, -0.04, 1.1), (0.03, 0.012, 0.04))
    return m


MODELS = [flak30, s18]


def main():
    out = pathlib.Path(sys.argv[1])
    prev = pathlib.Path(sys.argv[sys.argv.index('--preview') + 1]) if '--preview' in sys.argv else None
    only = sys.argv[sys.argv.index('--only') + 1].split(',') if '--only' in sys.argv else None
    built = []
    for make in MODELS:
        if only and make.__name__ not in only:
            continue
        m = make()
        n = m.write(out)
        print('%-20s %5d triangles  keep=%s  %s' % (m.name, n, ','.join(m.keep), getattr(m, 'note', '')))
        built.append(m)
    if prev:
        prev.mkdir(parents=True, exist_ok=True)
        tm.detail_sheet(built, prev / 'sg3_tub_models.png')
        if '--closeups' in sys.argv:
            closeup_sheet(built, prev / 'sg3_tub_closeups.png')


if __name__ == '__main__':
    main()
