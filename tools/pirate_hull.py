"""Pirate ship look for the extra boat (packs/.examples/pirate-brig, model=pirate_hull): one OBJ in the PT-109 boat ROOT frame
(metres, +Y up, +Z bow, +X starboard), sized to the PT-109's footprint (24 x 6.2 m, crew deck at y 1.1) so the game's
colliders, float points and crew deck still fit it; the mod scales the whole boat ([boat] scale, 1.5 = 36 m).

Kept clear of the PT-109's gun slots (Utility z 8.3, Main Gun Fore z 6.4, rockets x +-1.9 z 2.3, turrets (1.3, 0.5) and
(-0.8, -4.9), Main Gun Aft z -10.3): two masts (a brig) at z 3.2 and -1.6 with their shroud feet off the tubes and racks, sails start 5.5 m up; the rail is
0.65 m with a 0.15 m waist amidships for the side torpedo tubes and rocket racks, and the stern stays low for the aft gun.
Plain colours only (.mtl Kd, material names 'kd.*'); the mod draws them with a lit Diffuse material. Every face is
written both ways round, so the hull shows whichever winding the OBJ importer uses.

Usage: python pirate_hull.py <models folder>
"""
import math
import pathlib
import sys

COLORS = {
    'kd.pirate_black': (0.06, 0.05, 0.05),
    'kd.pirate_gold': (0.78, 0.60, 0.18),
    'kd.pirate_bottom': (0.38, 0.10, 0.07),
    'kd.pirate_port': (0.55, 0.08, 0.06),
    'kd.pirate_deck': (0.50, 0.36, 0.22),
    'kd.pirate_wood': (0.30, 0.19, 0.11),
    'kd.pirate_sail': (0.86, 0.80, 0.66),
    'kd.pirate_flag': (0.03, 0.03, 0.03),
    'kd.pirate_bone': (0.93, 0.91, 0.85),
    'kd.pirate_glass': (0.95, 0.78, 0.35),
    'kd.pirate_rope': (0.20, 0.16, 0.11),
}


class Mesh:
    def __init__(self):
        self.objects = {}                                  # object name -> list of (material, [p0, p1, p2])

    def tri(self, obj, mat, a, b, c):
        self.objects.setdefault(obj, []).append((mat, [a, b, c]))

    def quad(self, obj, mat, a, b, c, d):
        self.tri(obj, mat, a, b, c)
        self.tri(obj, mat, a, c, d)

    def box(self, obj, mat, center, size):
        cx, cy, cz = center
        hx, hy, hz = size[0] / 2, size[1] / 2, size[2] / 2
        v = [(cx + sx * hx, cy + sy * hy, cz + sz * hz) for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
        for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)):
            self.quad(obj, mat, *[v[i] for i in f])

    def cyl(self, obj, mat, p0, p1, r0, r1=None, seg=10):
        r1 = r0 if r1 is None else r1
        d = [p1[i] - p0[i] for i in range(3)]
        ln = math.sqrt(sum(x * x for x in d))
        d = [x / ln for x in d]
        up = (0, 1, 0) if abs(d[1]) < 0.9 else (1, 0, 0)
        u = cross(d, up); u = norm(u)
        w = cross(d, u)
        ring = lambda p, r: [tuple(p[i] + r * (math.cos(a) * u[i] + math.sin(a) * w[i]) for i in range(3))
                             for a in [2 * math.pi * k / seg for k in range(seg)]]
        a, b = ring(p0, r0), ring(p1, r1)
        for k in range(seg):
            k2 = (k + 1) % seg
            self.quad(obj, mat, a[k], a[k2], b[k2], b[k])
        for k in range(1, seg - 1):
            self.tri(obj, mat, a[0], a[k], a[k + 1])
            self.tri(obj, mat, b[0], b[k], b[k + 1])

    def write(self, folder, name):
        folder = pathlib.Path(folder)
        vl, nl, body, vidx, nidx = [], [], [], {}, {}
        ntri = 0
        for obj, tris in self.objects.items():
            groups = {}
            for mat, ps in tris:
                groups.setdefault(mat, []).append(ps)
            for gi, (mat, group) in enumerate(groups.items()):
                body.append('o %s_%d' % (obj, gi))
                body.append('usemtl %s' % mat)
                for ps in group:
                    n = norm(cross(sub(ps[1], ps[0]), sub(ps[2], ps[0])))
                    for order, nn in ((ps, n), (ps[::-1], tuple(-x for x in n))):   # both windings
                        ids = []
                        nk = tuple(round(x, 3) + 0.0 for x in nn)
                        if nk not in nidx:
                            nidx[nk] = len(nidx) + 1; nl.append('vn %.3f %.3f %.3f' % nk)
                        for p in order:
                            q = tuple(round(x, 4) + 0.0 for x in p)
                            if q not in vidx:
                                vidx[q] = len(vidx) + 1; vl.append('v %.4f %.4f %.4f' % q)
                            ids.append('%d//%d' % (vidx[q], nidx[nk]))
                        body.append('f ' + ' '.join(ids)); ntri += 1
        head = ['# pirate ship look for the extra boat (tools/pirate_hull.py)', 'mtllib %s.mtl' % name]
        (folder / ('%s.obj' % name)).write_text('\n'.join(head + vl + nl + body) + '\n')
        (folder / ('%s.mtl' % name)).write_text(''.join('newmtl %s\nKd %.3f %.3f %.3f\n\n' % ((k,) + v) for k, v in COLORS.items()))
        return ntri, len(vl)


def sub(a, b): return tuple(a[i] - b[i] for i in range(3))
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def norm(a):
    ln = math.sqrt(sum(x * x for x in a)) or 1.0
    return tuple(x / ln for x in a)


# ---- hull --------------------------------------------------------------------------------------------------------------
Z_STERN, Z_BOW = -11.8, 11.6
DECK_Y = 1.10


def half_beam(z):
    """Full 3.05 m from the stern to amidships, a rounded bow narrowing to a point; the stern stays broad (transom)."""
    if z >= 2.0:
        t = (z - 2.0) / (Z_BOW - 2.0)
        return 3.05 * math.sqrt(max(0.0, 1.0 - t * t)) + 0.08
    if z <= -6.0:
        t = (-6.0 - z) / (-6.0 - Z_STERN)
        return 3.05 - 0.75 * t * t
    return 3.05


def keel_y(z):
    if z > 4.0:
        return -1.5 + 0.9 * ((z - 4.0) / (Z_BOW - 4.0)) ** 2
    if z < -8.0:
        return -1.5 + 0.4 * ((-8.0 - z) / (-8.0 - Z_STERN))
    return -1.5


def rail_y(z):
    """Bulwark top: 0.65 m above the deck, rising to a forecastle rail at the bow. Amidships (z -4.5..5) it drops to a
    0.15 m waist so the side torpedo tubes (x +-2.7, y 1.6, z about -3..1) and the rocket racks (x +-2.9, z 3) clear it;
    aft it stays at 0.65 m so the aft gun (y 2.4) swings over it."""
    y = DECK_Y + 0.65
    if z > 7.0:
        y += 0.9 * ((z - 7.0) / (Z_BOW - 7.0)) ** 1.5
    waist = 0.0
    if -4.5 <= z <= 5.0:
        waist = 1.0
    elif -6.0 < z < -4.5:
        waist = (z + 6.0) / 1.5
    elif 5.0 < z < 6.5:
        waist = (6.5 - z) / 1.5
    return y - 0.5 * waist


def section(z):
    """Starboard half-section from the keel up, with the material of each segment above its point."""
    w, yk, yt = half_beam(z), keel_y(z), rail_y(z)
    pts = [((0.0, yk), 'kd.pirate_bottom'),
           ((w * 0.55, yk + 0.25), 'kd.pirate_bottom'),
           ((w * 0.93, -0.55), 'kd.pirate_bottom'),
           ((w, -0.1), 'kd.pirate_black'),
           ((w * 1.01, 0.95), 'kd.pirate_gold'),
           ((w * 1.0, 1.25), 'kd.pirate_black'),
           ((w * 0.96, yt), None)]
    return pts


def hull(m):
    zs = [Z_STERN + (Z_BOW - Z_STERN) * k / 40 for k in range(41)]
    secs = [section(z) for z in zs]
    for side in (1, -1):
        for i in range(len(zs) - 1):
            a, b = secs[i], secs[i + 1]
            for j in range(len(a) - 1):
                mat = a[j][1]
                p = lambda s, k, z: (side * s[k][0][0], s[k][0][1], z)
                m.quad('hull', mat, p(a, j, zs[i]), p(b, j, zs[i + 1]), p(b, j + 1, zs[i + 1]), p(a, j + 1, zs[i]))
        # inner face of the bulwark (wood) from the deck to the rail, and the rail cap
        for i in range(len(zs) - 1):
            za, zb = zs[i], zs[i + 1]
            wa, wb = half_beam(za) * 0.96 - 0.12, half_beam(zb) * 0.96 - 0.12
            if wa < 0.15 or wb < 0.15:
                continue
            m.quad('hull', 'kd.pirate_wood', (side * wa, DECK_Y, za), (side * wb, DECK_Y, zb), (side * wb, rail_y(zb), zb), (side * wa, rail_y(za), za))
            oa, ob = half_beam(za) * 0.96, half_beam(zb) * 0.96
            m.quad('hull', 'kd.pirate_gold', (side * wa, rail_y(za), za), (side * wb, rail_y(zb), zb), (side * ob, rail_y(zb), zb), (side * oa, rail_y(za), za))
    # deck planks at the crew's feet
    for i in range(len(zs) - 1):
        za, zb = zs[i], zs[i + 1]
        wa, wb = half_beam(za) * 0.96 - 0.12, half_beam(zb) * 0.96 - 0.12
        if wa < 0.15 or wb < 0.15:
            continue
        m.quad('deck', 'kd.pirate_deck', (-wa, DECK_Y, za), (wa, DECK_Y, za), (wb, DECK_Y, zb), (-wb, DECK_Y, zb))
    for k in range(-5, 6):                                 # dark seams between planks, only where the deck is
        x = k * 0.5
        inside = [z for z in zs if half_beam(z) * 0.96 - 0.12 > abs(x) + 0.05]
        if inside:
            z0, z1 = min(inside), max(inside)
            m.quad('deck', 'kd.pirate_wood', (x - 0.02, DECK_Y + 0.005, z0), (x + 0.02, DECK_Y + 0.005, z0),
                   (x + 0.02, DECK_Y + 0.005, z1), (x - 0.02, DECK_Y + 0.005, z1))
    # transom: the flat stern from the keel to the stern rail, with gold-lit windows and two lanterns
    s = section(Z_STERN)
    for j in range(len(s) - 1):
        (x0, y0), mat = s[j]
        (x1, y1), _ = s[j + 1]
        if j == 0:                                        # the keel point: one triangle, not a quad with a zero side
            m.tri('hull', mat or 'kd.pirate_black', (0.0, y0, Z_STERN), (x1, y1, Z_STERN), (-x1, y1, Z_STERN))
            continue
        m.quad('hull', mat or 'kd.pirate_black', (-x0, y0, Z_STERN), (x0, y0, Z_STERN), (x1, y1, Z_STERN), (-x1, y1, Z_STERN))
    m.quad('hull', 'kd.pirate_wood', (-half_beam(Z_STERN) * 0.96, DECK_Y, Z_STERN + 0.05), (half_beam(Z_STERN) * 0.96, DECK_Y, Z_STERN + 0.05),
           (half_beam(Z_STERN) * 0.96, rail_y(Z_STERN), Z_STERN + 0.05), (-half_beam(Z_STERN) * 0.96, rail_y(Z_STERN), Z_STERN + 0.05))
    for k in range(-2, 3):                                # lit cabin windows under the stern rail, clear of the aft gun
        m.box('hull', 'kd.pirate_glass', (k * 0.75, 0.75, Z_STERN - 0.05), (0.45, 0.5, 0.06))
        m.box('hull', 'kd.pirate_gold', (k * 0.75, 1.05, Z_STERN - 0.07), (0.55, 0.08, 0.08))
    # painted gunports along both sides
    for side in (1, -1):
        for z in [-8.4 + 2.15 * k for k in range(9)]:
            w = half_beam(z) + 0.03
            m.quad('hull', 'kd.pirate_port', (side * w, 0.30, z - 0.32), (side * w, 0.30, z + 0.32), (side * w, 0.82, z + 0.32), (side * w, 0.82, z - 0.32))


# ---- gun tubs ------------------------------------------------------------------------------------------------------------
# The PT-109's two turret guns (Tub Turret slots at (1.3, 0.5) and (-0.8, -4.9)) ride on ring mounts that rest on the rim
# of round wells built into the PT hull: floor at the deck, wall up to about 2.3 m at radius 0.6-1.0 (measured from the
# hull mesh). With the PT hull hidden the ring mounts float, so each gets a wooden barbette: an open drum from the deck to
# a rim at y 2.25, inner radius 0.72 (the mount ring is 0.7), outer 1.05.
TUBS = ((1.3, 0.5), (-0.8, -4.9),                                   # the stock Right and Left Turret
        (-1.3, 0.5), (-1.3, -2.6), (1.3, -2.6), (1.7, -5.2))       # the extra turret slots (wm_boat_clone.h kExtraTurrets)


def barbette(m, cx, cz, r_in=0.72, r_out=1.05, y_top=2.25, seg=24):
    ring = lambda r, y: [(cx + r * math.cos(2 * math.pi * k / seg), y, cz + r * math.sin(2 * math.pi * k / seg)) for k in range(seg)]
    out_lo, out_hi, gold = ring(r_out, DECK_Y - 0.02), ring(r_out, y_top - 0.12), ring(r_out, y_top)
    in_lo, in_hi = ring(r_in, DECK_Y - 0.02), ring(r_in, y_top)
    for k in range(seg):
        k2 = (k + 1) % seg
        m.quad('tubs', 'kd.pirate_wood', out_lo[k], out_lo[k2], out_hi[k2], out_hi[k])
        m.quad('tubs', 'kd.pirate_gold', out_hi[k], out_hi[k2], gold[k2], gold[k])
        m.quad('tubs', 'kd.pirate_deck', gold[k], gold[k2], in_hi[k2], in_hi[k])
        m.quad('tubs', 'kd.pirate_wood', in_hi[k], in_hi[k2], in_lo[k2], in_lo[k])


# ---- masts, sails, bowsprit, flag --------------------------------------------------------------------------------------
def square_sail(m, z, y0, y1, half_w0, half_w1, belly=0.6):
    """A square sail hung from a yard at y1 down to y0, bellied forward (+Z) in the middle."""
    rows, cols = 4, 6
    def p(i, j):
        t, s = i / rows, j / cols
        y = y0 + (y1 - y0) * t
        hw = half_w0 + (half_w1 - half_w0) * t
        x = -hw + 2 * hw * s
        b = belly * math.sin(math.pi * s) * math.sin(math.pi * (0.15 + 0.85 * t))
        return (x, y, z + 0.25 + b)
    for i in range(rows):
        for j in range(cols):
            m.quad('sails', 'kd.pirate_sail', p(i, j), p(i, j + 1), p(i + 1, j + 1), p(i + 1, j))


def mast(m, z, top, yards, feet):
    """feet: the z of each shroud's foot on the rail, kept off the torpedo tubes and rocket racks."""
    m.cyl('masts', 'kd.pirate_wood', (0, DECK_Y - 0.1, z), (0, top, z), 0.24, 0.13, seg=12)
    for y, hw in yards:
        m.cyl('masts', 'kd.pirate_wood', (-hw - 0.3, y, z + 0.25), (hw + 0.3, y, z + 0.25), 0.09, seg=8)
    for side in (1, -1):                                  # shrouds from the masthead to the rail
        for zr in feet:
            m.cyl('rigging', 'kd.pirate_rope', (side * (half_beam(zr) * 0.95), rail_y(zr), zr), (side * 0.15, top - 1.2, z), 0.025, seg=4)


def jolly_roger(m, z, y_top):
    """Black flag aft of the main masthead with a skull and crossbones on both faces (x = +-0.04)."""
    y0, y1, z0, z1 = y_top - 1.7, y_top, z - 0.1, z - 2.7
    m.quad('flag', 'kd.pirate_flag', (0, y0, z0), (0, y0, z1), (0, y1, z1), (0, y1, z0))
    cz, cy = (z0 + z1) / 2, (y0 + y1) / 2 + 0.15
    for sx in (0.04, -0.04):
        seg = 14
        pts = [(sx, cy + 0.42 * math.sin(2 * math.pi * k / seg), cz + 0.38 * math.cos(2 * math.pi * k / seg)) for k in range(seg)]
        for k in range(seg):
            m.tri('flag', 'kd.pirate_bone', (sx, cy, cz), pts[k], pts[(k + 1) % seg])
        m.quad('flag', 'kd.pirate_bone', (sx, cy - 0.55, cz - 0.22), (sx, cy - 0.55, cz + 0.22), (sx, cy - 0.3, cz + 0.22), (sx, cy - 0.3, cz - 0.22))
        for ez in (-0.15, 0.15):                          # eye sockets
            e = 1.6 * sx
            m.quad('flag', 'kd.pirate_flag', (e, cy - 0.02, cz + ez - 0.09), (e, cy - 0.02, cz + ez + 0.09), (e, cy + 0.14, cz + ez + 0.09), (e, cy + 0.14, cz + ez - 0.09))
        by = cy - 0.85                                      # crossbones under the skull
        for d in (1, -1):
            a, b = (sx, by - 0.3, cz - d * 0.6), (sx, by + 0.3, cz + d * 0.6)
            ny = 0.06 * 0.6 / 0.67
            m.quad('flag', 'kd.pirate_bone', (sx, a[1] - ny, a[2]), (sx, b[1] - ny, b[2]), (sx, b[1] + ny, b[2]), (sx, a[1] + ny, a[2]))


def rig(m):
    # a brig: foremast (z 3.2) and mainmast (z -1.6, between the turret tubs); a third mast aft would stand in the aft gun's forward arc
    mast(m, 3.2, 14.0, [(6.0, 3.0), (9.6, 2.6), (10.4, 2.3), (13.0, 1.8)], feet=(5.4, 6.2, 7.0))
    square_sail(m, 3.2, 6.1, 9.5, 3.1, 2.65)
    square_sail(m, 3.2, 10.5, 12.9, 2.35, 1.85, belly=0.45)
    mast(m, -1.6, 16.5, [(6.2, 3.6), (10.4, 3.1), (11.2, 2.8), (14.6, 2.1)], feet=(-4.6, -5.4, -6.2))
    square_sail(m, -1.6, 6.3, 10.3, 3.7, 3.15)
    square_sail(m, -1.6, 11.3, 14.5, 2.85, 2.15, belly=0.5)
    m.cyl('masts', 'kd.pirate_wood', (0, 13.9, -1.6), (0, 14.3, -1.6), 0.75, seg=12)     # crow's nest
    # spanker: a fore-and-aft gaff sail behind the mainmast, its boom 5.6 m up (over the aft turret and gun)
    m.cyl('masts', 'kd.pirate_wood', (0, 9.6, -1.8), (0, 12.6, -6.0), 0.07, seg=6)
    m.cyl('masts', 'kd.pirate_wood', (0, 5.6, -1.8), (0, 5.6, -8.0), 0.07, seg=6)
    for i in range(3):
        t0, t1 = i / 3, (i + 1) / 3
        a = lambda t: (0.0, 5.7, -1.9 - 5.9 * t)
        b = lambda t: (0.0, 9.5 + 3.0 * t, -1.9 - 4.0 * t)
        m.quad('sails', 'kd.pirate_sail', a(t0), a(t1), b(t1), b(t0))
    # bowsprit and jib
    m.cyl('masts', 'kd.pirate_wood', (0, 2.9, 11.3), (0, 5.0, 17.5), 0.16, 0.08, seg=10)
    m.tri('sails', 'kd.pirate_sail', (0, 4.7, 16.6), (0, 3.6, 12.2), (0, 12.6, 3.6))
    m.cyl('rigging', 'kd.pirate_rope', (0, 5.0, 17.5), (0, 13.8, 3.2), 0.025, seg=4)
    # figurehead: a gold bust on the stem
    m.box('hull', 'kd.pirate_gold', (0, 1.4, Z_BOW + 0.05), (0.35, 0.8, 0.5))
    m.cyl('hull', 'kd.pirate_gold', (0, 1.8, Z_BOW + 0.15), (0, 2.15, Z_BOW + 0.2), 0.17, seg=8)
    jolly_roger(m, -1.6, 18.4)
    m.cyl('masts', 'kd.pirate_wood', (0, 16.4, -1.6), (0, 18.5, -1.6), 0.06, seg=6)      # flag pole above the masthead


def main():
    if len(sys.argv) < 2:
        print(__doc__); return 1
    m = Mesh()
    hull(m)
    for cx, cz in TUBS:
        barbette(m, cx, cz)
    rig(m)
    ntri, nv = m.write(sys.argv[1], 'pirate_hull')
    print('pirate_hull: %d triangles (both windings), %d vertices' % (ntri, nv))
    return 0


if __name__ == '__main__':
    sys.exit(main())
