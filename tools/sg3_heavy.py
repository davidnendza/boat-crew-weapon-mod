"""Third batch, Heavy slots: the Royal Navy eight-barrel 2-pdr pom-pom (mounting Mark VI) on the Bofors. Same method and
paints as make_sidegrade_models.py's quad pom-pom (pompom_quad), which this widens to two tiers of four guns.

Usage: python sg3_heavy.py <models folder> [--preview <folder>] [--only name,name] [--closeups]
       (needs the game installed and UnityPy; run python WITHOUT -I, from tools/)
"""
import pathlib
import sys

import numpy as np

import make_turret_models as tm
from make_sidegrade_models import *                     # noqa: F401,F403  Model, paints, shapes, closeup_sheet
from make_sidegrade_models import BOF, BOF_GREY, BRASS, DARK, Model, box_uv, closeup_sheet, round_row, handwheel


class KdPaint(tm.Paint):
    """A plain colour the mod never swaps for a game material ('kd.<name>' in the .mtl): for colours no base gun has."""
    def __init__(self, name, kd):
        super().__init__('#%02x%02x%02x' % tuple(int(c * 255) for c in kd), kd, box_uv(1.0))
        self.name = name

    @property
    def mtl(self):
        return 'kd.' + self.name


GUN_BLACK = KdPaint('gun_black', (0.07, 0.07, 0.08))
BAND = KdPaint('brass_band', (0.80, 0.62, 0.25))
SHELL_GREEN = KdPaint('shell_green', (0.24, 0.36, 0.20))
TIP_RED = KdPaint('tip_red', (0.62, 0.14, 0.10))


def shell_row(p, c, n, pitch, axis_dir, length, r, step_dir):
    """n 2-pdr rounds side by side like round_row, painted as in the Discord picture: brass case, green shell, red tip."""
    c, a, s = (np.asarray(x, float) for x in (c, axis_dir, step_dir))
    for i in range(n):
        q = c + s * pitch * (i - (n - 1) / 2) - a * length / 2
        lathe(p, BRASS, q, a, [(0, r), (length * 0.45, r), (length * 0.45, 0.0)], seg=6)
        lathe(p, SHELL_GREEN, q + a * length * 0.45, a, [(0, r * 0.9), (length * 0.3, r * 0.9), (length * 0.3, 0.0)], seg=6)
        lathe(p, TIP_RED, q + a * length * 0.75, a, [(0, r * 0.9), (length * 0.1, r * 0.75), (length * 0.25, r * 0.2), (length * 0.25, 0.0)], seg=6)


def pompom8():
    """QF 2-pdr Mk VIII on the octuple Mk VI mount (Discord, 2026-11-28): eight water-cooled guns in two tiers of four,
    cone flash hiders, the tall belt trays packed with rounds on both outboard sides, and the layer's seat and sights up
    on the left. All eight barrels are one barrel part: the Bofors base has a single barrel transform."""
    m = Model('pompom_octuple', 'bofors', item='QF 2-pdr octuple pom-pom')
    y0 = 0.075
    xs = (-0.48, -0.16, 0.16, 0.48)
    ys = (y0 - 0.12, y0 + 0.28)                                                        # lower tier near the Bofors bore
    t, b = m.turret(), m.barrel()
    for y in ys:
        for x in xs:
            chamfer_box(t, BOF, (x, y - 0.04, -0.05), (0.15, 0.28, 0.95), 0.025)       # receiver
            box(t, BOF_GREY, (x, y + 0.105, -0.08), (0.12, 0.02, 0.8))                 # top cover
            lathe(t, BOF, (x, y - 0.03, -0.52), (0, 0, -1), [(0, 0.06), (0.05, 0.05), (0.07, 0.0)], seg=10)
            prof = [(0.0, 0.07), (0.08, 0.07), (0.08, 0.064)]                           # ribbed water jacket, barrel, cone
            z = 0.12
            while z < 1.05:
                prof += [(z, 0.064), (z, 0.07), (z + 0.03, 0.07), (z + 0.03, 0.064)]
                z += 0.18
            prof += [(1.15, 0.064), (1.2, 0.05), (1.2, 0.03), (1.42, 0.028), (1.42, 0.034), (1.66, 0.072), (1.66, 0.06), (1.64, 0.0)]
            lathe(b, GUN_BLACK, (x, y, 0.45), (0, 0, 1), prof, seg=10)
            for zb, w in ((0.45, 0.06), (1.58, 0.04)):                                   # brass bands at both ends of the water jacket
                lathe(b, BAND, (x, y, zb), (0, 0, 1), [(0, 0.0), (0, 0.076), (w, 0.076), (w, 0.0)], seg=10)
            cyl(b, BOF_GREY, (x, y + 0.07, 0.6), (x, y + 0.1, 0.6), 0.016, seg=6)      # filler cap
    # the belt trays: one tall box per side spanning both tiers, open on top, rows of rounds lying across it
    for sx in (-1, 1):
        cx = sx * 0.78
        box(t, BOF_GREY, (cx, y0 + 0.06, -0.02), (0.22, 0.78, 0.9))
        for y in (ys[0] + 0.02, y0 + 0.08, ys[1] + 0.14):
            box(t, DARK, (cx, y, -0.02), (0.235, 0.015, 0.92))                           # tray shelves
            shell_row(t, (cx, y + 0.03, -0.02), 14, 0.06, (1, 0, 0), 0.2, 0.019, (0, 0, 1))
        box(t, BOF, (cx - sx * 0.14, y0 + 0.06, -0.02), (0.04, 0.82, 0.96))             # inboard plate
    # the cradle: cross members under each tier, trunnion stubs out to the mount's own
    for y in ys:
        box(t, BOF_GREY, (0, y - 0.2, -0.05), (1.3, 0.04, 0.7))
        box(t, BOF_GREY, (0, y - 0.04, 0.4), (1.3, 0.07, 0.06))
    for sx in (-1, 1):
        cyl(t, BOF, (sx * 0.5, -0.02, 0.0), (sx * 0.62, -0.02, 0.0), 0.08, seg=12)
    # the layer's ring sight and handwheel up on the left, over the belt tray
    c = np.array([-0.78, 0.62, 0.2])
    for R_ in (0.09, 0.045):
        ring(t, DARK, c, (0, 0, 1), R_, 0.004)
    cyl(t, DARK, (-0.78, 0.53, 0.2), (-0.78, 0.44, 0.2), 0.012, seg=6)
    box(t, DARK, (-0.78, 0.6, -0.35), (0.02, 0.05, 0.02))
    handwheel(t, DARK, (-0.95, 0.3, -0.3), (1, 0, 0), 0.12)
    return m


MODELS = [pompom8]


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
        tm.detail_sheet(built, prev / 'sg3_heavy_models.png')
        if '--closeups' in sys.argv:
            closeup_sheet(built, prev / 'sg3_heavy_closeups.png')


if __name__ == '__main__':
    main()
