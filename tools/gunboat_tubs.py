"""Gun tub bases for the PT gunboat (packs/.examples/pt-gunboat, model=gunboat_tubs): one OBJ in the PT-109 boat ROOT frame
(metres, +Y up, +Z bow, +X starboard) with a drum and a floor under each of the four added Gun Tub slots, so their guns
sit in a tub like the stock Left/Right Turret instead of standing on the bare deck. The PT-109 hull stays visible
(drops.ini extra_boat_hide=none). Sizes measured from the stock tub (pt-gunboat-plan note, 2026-12-06): drum r 0.62 in (8 cm wall),
up to 2.42 (the MG ring and Oerlikon rim sink into it like the stock ledge at 2.46), floor at 1.34 under the seats. No
shield: above y 2.50 the Oerlikon stand flange and the MG ammo belt would poke through it.

Usage: python gunboat_tubs.py <models folder>
"""
import math
import sys

import pirate_hull as ph

ph.COLORS = {'kd.gunboat_tub': (0.46, 0.48, 0.48)}           # shaded grey so the drums sit back; Mesh.write writes the .mtl from this
TOP, FLOOR, R_IN = 2.42, 1.34, 0.62
# (x, z, deck y, outer radius, hull edge |x| there): the aft drums are thinner so they stay inside the narrower stern
TUBS = [(-2.2, -2.4, 1.09, 0.70, 2.95), (2.2, -2.4, 1.09, 0.70, 2.95),
        (-1.7, -8.8, 1.07, 0.68, 2.40), (1.7, -8.8, 1.07, 0.68, 2.40)]


def drum(m, cx, cz, yd, r_out, seg=24):
    ring = lambda r, y: [(cx + r * math.cos(2 * math.pi * k / seg), y, cz + r * math.sin(2 * math.pi * k / seg)) for k in range(seg)]
    out_lo, out_hi, in_hi, in_lo = ring(r_out, yd - 0.02), ring(r_out, TOP), ring(R_IN, TOP), ring(R_IN, FLOOR)
    floor = ring(R_IN, FLOOR)
    for k in range(seg):
        k2 = (k + 1) % seg
        m.quad('tubs', 'kd.gunboat_tub', out_lo[k], out_lo[k2], out_hi[k2], out_hi[k])
        m.quad('tubs', 'kd.gunboat_tub', out_hi[k], out_hi[k2], in_hi[k2], in_hi[k])
        m.quad('tubs', 'kd.gunboat_tub', in_hi[k], in_hi[k2], in_lo[k2], in_lo[k])
        m.tri('tubs', 'kd.gunboat_tub', (cx, FLOOR, cz), floor[k2], floor[k])


def main():
    if len(sys.argv) < 2:
        print(__doc__); return 1
    for x, z, yd, r, edge in TUBS:                            # the drums must not hang past the hull side
        assert abs(x) + r <= edge + 0.05, (x, z, r, edge)
    m = ph.Mesh()
    for x, z, yd, r, edge in TUBS:
        drum(m, x, z, yd, r)
    ntri, nv = m.write(sys.argv[1], 'gunboat_tubs')
    print('gunboat_tubs: %d triangles (both windings), %d vertices' % (ntri, nv))
    return 0


if __name__ == '__main__':
    sys.exit(main())
