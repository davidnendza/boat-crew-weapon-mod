"""Draws the 0.9.15 release banner for Discord (1600x900): boat packs.

The 0.9.5 desk again, with a big pinned photo of the Pirate Brig in battle (a player screenshot, Dragon Cannons on its
deck) and a ship register card for it. Pillow only; Windows fonts.
    python tools/make_banner_0915.py <screenshot> <out.png>
"""
import os, random, sys
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageFont, ImageOps

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHOT, OUT = sys.argv[1], sys.argv[2]
W, H = 1600, 900
F = r'C:\Windows\Fonts'
def font(name, size): return ImageFont.truetype(os.path.join(F, name), size)
TYPE, TYPEB = 'cour.ttf', 'courbd.ttf'
random.seed(915)
INK, RED, PAPER = (43, 42, 38), (179, 38, 30), (232, 220, 192)


def paper(w, h, tint=PAPER):
    tex = Image.open(os.path.join(ROOT, 'models', 'ui_paper.png')).convert('RGB')
    if tex.width < w or tex.height < h: tex = tex.resize((max(w, tex.width), max(h, tex.height)))
    x = random.randint(0, tex.width - w); y = random.randint(0, tex.height - h)
    return Image.blend(tex.crop((x, y, x + w, y + h)), Image.new('RGB', (w, h), tint), 0.35).convert('RGBA')


def place(base, card, cx, cy, angle, shadow=18):
    r = card.rotate(angle, resample=Image.BICUBIC, expand=True)
    sh = Image.new('RGBA', r.size, (0, 0, 0, 0))
    sh.putalpha(r.getchannel('A').point(lambda a: int(a * 0.55)))
    sh = sh.filter(ImageFilter.GaussianBlur(shadow / 2))
    x, y = int(cx - r.width / 2), int(cy - r.height / 2)
    base.alpha_composite(sh, (x + shadow // 2, y + shadow))
    base.alpha_composite(r, (x, y))


def stamp(text, size, color=RED, pad=12, border=5):
    f = font('bahnschrift.ttf', size)
    im = Image.new('RGBA', (int(f.getlength(text)) + 2 * pad, size + 2 * pad), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((border // 2, border // 2, im.width - border // 2 - 1, im.height - border // 2 - 1), 8, outline=color + (230,), width=border)
    d.text((pad, pad - size // 8), text, font=f, fill=color + (235,))
    px = im.load()
    for _ in range(im.width * im.height // 9):                          # worn ink
        x, y = random.randrange(im.width), random.randrange(im.height)
        r, g, b, a = px[x, y]
        if a: px[x, y] = (r, g, b, int(a * random.uniform(0.2, 0.8)))
    return im


def pin(img, x, y):
    p = Image.new('RGBA', (34, 34), (0, 0, 0, 0))
    ImageDraw.Draw(p).ellipse((2, 2, 31, 31), fill=(170, 30, 30, 255), outline=(90, 10, 10, 255), width=2)
    img.alpha_composite(p, (x, y))


# ---- the desk (as 0.9.5) ----
img = Image.new('RGBA', (W, H), (16, 24, 34, 255))
g = Image.new('L', (W, H)); gd = ImageDraw.Draw(g)
for r in range(0, 900, 6):
    gd.ellipse((1100 - r * 1.5, 430 - r, 1100 + r * 1.5, 430 + r), fill=max(0, 120 - r // 6))
img = Image.composite(Image.new('RGBA', (W, H), (88, 70, 46, 255)), img, g.filter(ImageFilter.GaussianBlur(60)))
noise = Image.effect_noise((W, H), 18).convert('L')
img = Image.blend(img, Image.merge('RGBA', (noise, noise, noise, Image.new('L', (W, H), 255))), 0.06)

# ---- the brig in battle, a big pinned colour photo ----
sh = ImageOps.fit(Image.open(SHOT).convert('RGB'), (760, 400), centering=(0.55, 0.45))
sh = ImageEnhance.Color(sh).enhance(0.9)
photo = Image.new('RGBA', (sh.width + 36, sh.height + 92), (238, 233, 220, 255))
photo.paste(sh, (18, 18))
pd = ImageDraw.Draw(photo)
pd.text((24, sh.height + 30), "PIRATE BRIG 118'", font=font(TYPEB, 28), fill=INK)
pd.text((24, sh.height + 62), 'with two Dragon Cannons, somewhere off the Solomons', font=font(TYPE, 18), fill=INK)
place(img, photo, 1075, 318, 3, 26)
pin(img, 1052, 68)

# ---- the ship register card ----
card = paper(470, 292, (240, 234, 216))
cd = ImageDraw.Draw(card)
cd.text((24, 20), 'SHIP REGISTER', font=font(TYPEB, 18), fill=INK)
cd.line((24, 48, 446, 48), fill=INK, width=2)
rows = (('Class', 'PT-Brig'), ('Built from', 'PT-109, x1.5'), ('Guns', '4 + 4 broadside'), ('Hull', 'x2.5'),
        ('Source', 'packs\\pirate-brig'))
y = 62
for k, v in rows:
    cd.text((24, y), k, font=font(TYPE, 18), fill=INK); cd.text((190, y), v, font=font(TYPEB, 18), fill=INK); y += 28
card.alpha_composite(stamp('COMMISSIONED', 24).rotate(6, expand=True), (220, 206))
place(img, card, 1240, 738, -3)

# ---- the title (as 0.9.5) ----
shade = Image.new('RGBA', (W, H), (0, 0, 0, 0)); sh = ImageDraw.Draw(shade)
for x in range(720):
    sh.line((x, 0, x, H), fill=(10, 14, 20, int(235 * max(0, 1 - x / 720) ** 0.8)))
img.alpha_composite(shade)
d = ImageDraw.Draw(img)
d.text((70, 80), 'BOAT CREW', font=font('bahnschrift.ttf', 92), fill=(228, 230, 232))
mod = Image.open(os.path.join(ROOT, 'models', 'modded_banner.png')).convert('RGBA')
mod = mod.resize((560, int(mod.height * 560 / mod.width)), Image.LANCZOS)
img.alpha_composite(mod, (62, 182))
d.text((74, 382), 'WEAPON MOD 0.9.15', font=font('bahnschrift.ttf', 46), fill=(200, 190, 160))
d.line((74, 452, 600, 452), fill=(200, 190, 160), width=2)
d.text((72, 478), 'BOAT', font=font(TYPEB, 60), fill=PAPER)
d.text((72, 544), 'PACKS', font=font(TYPEB, 84), fill=PAPER)
d.text((76, 646), 'new boats, from a pack', font=font(TYPE, 30), fill=(200, 190, 160))
y = 708
for line in ('PT Gunboat and the Pirate Brig', 'PACKS tab: switch packs on and off', 'Example gun pack: the Dragon Cannon'):
    d.text((80, y), '>  ' + line, font=font(TYPE, 24), fill=(214, 206, 186)); y += 38

img.convert('RGB').save(OUT)
print('wrote', OUT)
