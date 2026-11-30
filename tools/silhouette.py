"""Roster-card silhouette from an OBJ: a side view (bow to the right, +Z = bow, +Y = up), white with the shape in alpha,
512 x 171 like the game's '[Silhouette] PT-109' sprite, the whole model fitted in with a small margin. The view is turned
YAW degrees off the beam so square sails (edge-on from the side) show their width.

Usage: python silhouette.py <model.obj> <out.png> [yaw degrees, default 30]
"""
import math
import sys

from PIL import Image, ImageDraw

W, H, MARGIN, SS = 512, 171, 6, 4                       # SS: supersampling for smooth edges


def main():
    if len(sys.argv) < 3:
        print(__doc__); return 1
    V, faces = [], []
    for line in open(sys.argv[1]):
        t = line.split()
        if not t:
            continue
        if t[0] == 'v':
            V.append((float(t[1]), float(t[2]), float(t[3])))
        elif t[0] == 'f':
            faces.append([int(x.split('/')[0]) - 1 for x in t[1:]])
    yaw = math.radians(float(sys.argv[3]) if len(sys.argv) > 3 else 30.0)
    V = [(x, y, z * math.cos(yaw) + x * math.sin(yaw)) for x, y, z in V]     # screen x along the turned length
    zs, ys = [v[2] for v in V], [v[1] for v in V]
    z0, z1, y0, y1 = min(zs), max(zs), min(ys), max(ys)
    s = min((W - 2 * MARGIN) / (z1 - z0), (H - 2 * MARGIN) / (y1 - y0))
    ox = (W - (z1 - z0) * s) / 2
    oy = (H - (y1 - y0) * s) / 2
    img = Image.new('L', (W * SS, H * SS), 0)
    d = ImageDraw.Draw(img)
    for f in faces:
        pts = [((ox + (V[i][2] - z0) * s) * SS, (H - oy - (V[i][1] - y0) * s) * SS) for i in f]
        d.polygon(pts, fill=255)
    a = img.resize((W, H), Image.LANCZOS)
    out = Image.new('RGBA', (W, H), (255, 255, 255, 0))
    out.putalpha(a)
    out.save(sys.argv[2])
    print('%s: %dx%d, model %.1f x %.1f m drawn at %.1f px/m' % (sys.argv[2], W, H, z1 - z0, y1 - y0, s))
    return 0


if __name__ == '__main__':
    sys.exit(main())
