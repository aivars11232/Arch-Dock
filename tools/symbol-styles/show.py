# show.py <out.png> "<banner>" <id>[=look] …: styles on glass bubbles, dark and light, with depth and colour
import sys, os
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here)
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from fontTools.ttLib import TTFont
from symbols import CODE
import depth; from depth import *; import looks, build
MINE = {s.id: s for s in build.styles()}
out, banner, *ids = sys.argv[1:]; K = 2          # twice as large as on a panel
W, H = 1500, 172; ROW = ["wifi-3", "bluetooth-on", "volume-3", "battery-8", "charging-5", "bell-on", "wired", "volume-0", "mic", "clipboard", "sun-cloud", "up"]
final = Image.new("RGB", (W, 40 + H * len(ids)))
d = ImageDraw.Draw(final); d.rectangle((0, 0, W, 40), fill="#a11717"); d.text((12, 9), banner, "white", ImageFont.load_default(20))
def scene(k):
    w, h = W * S // K, H * S // K; yy, xx = np.mgrid[0:h, 0:w] / float(w); a, b = [rgb(c) for c in (("#27324a", "#6a4b7c"), ("#2b5876", "#4e4376"), ("#1f3b4d", "#a06a5a"))[k % 3]]; t = np.clip(xx * .8 + yy * 2.2, 0, 1)[..., None]; return a * (1 - t) + b * t
def bubble(im, x0, y0, x1, y1, light):
    m = Image.new("L", (im.shape[1], im.shape[0])); r = (y1 - y0) // 2; ImageDraw.Draw(m).rounded_rectangle((x0, y0, x1, y1), r, 255); m = np.asarray(m) / 255.0
    e = blur(m, S * .5); c = np.array([1, 1, 1.0]) if light else np.array([.05, .06, .09]); al = (.72 if light else .46); im[:] = im * (1 - m[..., None] * al) + c * m[..., None] * al
    gy = np.gradient(e)[0]; im[:] = np.clip(im + (np.clip(gy * S, 0, 1) * .55 + np.clip(-gy * S, 0, 1) * .16)[..., None] * m[..., None], 0, 1)
for k, spec in enumerate(ids):
    i, _, name = spec.partition("="); look = looks.LOOKS[name] if name else MINE[i].look or looks.LOOKS["porcelain"]; font = os.path.join(here, "..", "..", "qml", "ArchDock", "Rendering", "fonts", i + ".ttf"); cm = TTFont(font).getBestCmap(); im = scene(k)
    for half, light in ((0, False), (1, True)):
        x = 8 + half * 372; y = 8; wide = 362; bubble(im, x * S, y * S, (x + wide) * S, (y + 40) * S, light); one = (look.upper, look.lower) if not light or look.keep else look.onLight
        kind = look if not light else Look(**{**look.__dict__, **getattr(look, "light", {})})
        glyphs(im, x + 16, y + 3, "15:42", font, 26, kind, one)
        for j, n in enumerate(ROW[:8]):
            c = look.many.get(n.split("-")[0], one) if look.many else one; X = x + 110 + j * 30.5
            for code, f in ((CODE[n] + 0x100, True), (CODE[n], False)):
                if code in cm: glyphs(im, X, y + 20 - 24 * .65, chr(code), font, 24, kind, c, f)
        glyphs(im, x + 16, y + 48, ("3:46 PM  Sat 26 Dec" if half == 0 else "0123456789  Friday"), font, 16, kind if half == 0 else look, (look.upper, look.lower)); 
        for j, n in enumerate(ROW[8:] if half == 0 else ["wifi-1", "battery-2", "bell-off", "flight"]):
            c = look.many.get(n.split("-")[0], (look.upper, look.lower)) if look.many else (look.upper, look.lower)
            for code, f in ((CODE[n] + 0x100, True), (CODE[n], False)):
                if code in cm: glyphs(im, x + 200 + j * 40, y + 45, chr(code), font, 24, look, c, f)
    p = Image.fromarray((np.clip(im, 0, 1) * 255).astype("uint8")).resize((W, H), Image.LANCZOS); final.paste(p, (0, 40 + k * H)); d.text((12, 40 + k * H + H - 26), "%s%s" % (i, (" · " + name) if name else ""), "#ffffff", ImageFont.load_default(16))
final.save(out); print(final.size)
