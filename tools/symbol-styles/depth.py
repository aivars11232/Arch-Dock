# How a style looks solid: light from the upper left on a surface that is
# round at its edges, a colour that deepens downwards, light thrown back from
# below, a soft shadow. The same sums as the shader's.
import math
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
S = 4      # drawn so many times as large, and made small again

def rgb(c):
    c = c.lstrip("#"); return np.array([int(c[i:i + 2], 16) / 255 for i in (0, 2, 4)])
def blur(a, r):
    if r < .05: return a
    n = int(math.ceil(r * 2.6)); k = np.exp(-.5 * (np.arange(-n, n + 1) / r) ** 2); k /= k.sum(); b = np.pad(a.astype("float32"), n, mode="edge"); h, w = a.shape
    b = sum(k[i] * b[i:i + h, :] for i in range(2 * n + 1)); return sum(k[i] * b[:, i:i + w] for i in range(2 * n + 1))

# The colours of the symbols in a many-coloured style: upper, lower.
MANY = {"wifi": ("#5cc8ff", "#1f7bff"), "mobile": ("#5cc8ff", "#1f7bff"), "wired": ("#5cc8ff", "#1f7bff"), "hotspot": ("#5cc8ff", "#1f7bff"), "bluetooth": ("#7ea2ff", "#3d5bff"), "volume": ("#ff9bd0", "#ff3d8b"), "headphones": ("#ff9bd0", "#ff3d8b"), "note": ("#ff9bd0", "#ff3d8b"),
        "battery": ("#7ff0a4", "#1fc06a"), "charging": ("#7ff0a4", "#1fc06a"), "bell": ("#ffdc6b", "#ff9d1c"), "sun": ("#ffdc6b", "#ff9d1c"), "brightness": ("#ffdc6b", "#ff9d1c"), "mic": ("#ffb17a", "#ff6a2b"), "warning": ("#ffb17a", "#ff6a2b"), "camera": ("#ff9a8f", "#ff4d43"), "power": ("#ff9a8f", "#ff4d43"),
        "clipboard": ("#c9a6ff", "#8a4dff"), "night": ("#c9a6ff", "#7a5cff"), "moon": ("#c9a6ff", "#7a5cff"), "lock": ("#ffdc6b", "#ff9d1c"), "vpn": ("#7ff0d8", "#14b8a0"), "shield": ("#7ff0d8", "#14b8a0"), "phone": ("#7ff0d8", "#14b8a0"), "update": ("#7ff0d8", "#14b8a0"), "cloud": ("#e4f2ff", "#9cc4f0"), "rain": ("#e4f2ff", "#9cc4f0"), "snow": ("#e4f2ff", "#9cc4f0"), "storm": ("#e4f2ff", "#9cc4f0"), "flight": ("#ffb17a", "#ff6a2b"),
        "restart": ("#7ff0d8", "#14b8a0"), "leave": ("#ffb17a", "#ff6a2b"), "user": ("#7ea2ff", "#3d5bff"), "sleep": ("#c9a6ff", "#7a5cff"), "hibernate": ("#5cc8ff", "#1f7bff")}

class Look:
    def __init__(self, **k):
        self.upper, self.lower = "#ffffff", "#c9d6ea"; self.many = None     # one pair of colours, or one for each symbol
        self.bevel = 1.0; self.rim = .9; self.shade = .55; self.back = .25; self.shine = .35; self.sharp = 26
        self.shadow = .5; self.shadowColour = None; self.drop = 1.0; self.clear = 0.0; self.metal = 0.0; self.glow = 0.0; self.film = 0.0; self.faint = .34
        self.keep = False                          # its colours stay on a light bubble too; else these are for that:
        self.onLight = ("#4a5872", "#161d2b")
        self.__dict__.update(k)

def surface(A, look, up, low, y0, y1, unit):
    """A: the shape (S times as large). up, low: its colours. unit: a pixel's length here. Answers its colour (r, g, b, a) without the shadow."""
    h, w = A.shape; b = look.bevel * unit; H = blur(A, b * .62) * .6 + blur(A, b * 1.5) * .4
    gy, gx = np.gradient(H); k = 3.4 * b; nx, ny = -gx * k, -gy * k; l = np.sqrt(nx * nx + ny * ny + 1); nx, ny, nz = nx / l, ny / l, 1 / l
    L = np.array([-.42, -.78, .72]); L /= np.linalg.norm(L); d = nx * L[0] + ny * L[1] + nz * L[2] - L[2]
    v = np.clip((np.arange(h)[:, None] - y0) / max(y1 - y0, 1), 0, 1) * np.ones((1, w)); u, o = rgb(up), rgb(low)
    c = u[None, None] * (1 - v[..., None]) + o[None, None] * v[..., None]
    if look.metal:                                     # a room mirrored in it: sky, a dark horizon, ground
        t = np.clip(.5 + ny * .62 + (v - .5) * .5, 0, 1); band = np.interp(t, [0, .30, .47, .53, .72, 1], [1.12, 1.02, .82, .38, .72, 1.05]); m = c * band[..., None]; c = c * (1 - look.metal) + m * look.metal
    if look.film:                                      # colours of a soap skin, by how steep it stands
        f = (nx * .9 + ny * .7) * 1.4 + v * .5; r = np.stack([.5 + .5 * np.cos(6.283 * (f + p)) for p in (.0, .33, .67)], -1); c = c * (1 - look.film) + (c * .35 + r * .75) * look.film
    lit = np.clip(d, 0, 1)[..., None] * look.rim * 1.9; c = c + (1 - c) * np.clip(lit, 0, 1)
    dark = np.clip(-d, 0, 1)[..., None] * look.shade * 1.7; c = c * (1 - np.clip(dark, 0, .85) * (1 - o * .35))
    back = np.clip(nx * .3 + ny * .85 - .35, 0, 1)[..., None] * look.back * 1.6; c = c + (u * .6 + .4 - c) * np.clip(back, 0, 1)
    hx, hy, hz = L[0], L[1], L[2] + 1; q = math.sqrt(hx * hx + hy * hy + hz * hz); sp = np.clip((nx * hx + ny * hy + nz * hz) / q, 0, 1) ** look.sharp * np.clip(1 - v * 1.15, 0, 1); c = c + (1 - c) * (sp * look.shine)[..., None]
    a = A.copy()
    if look.clear: edge = np.clip(np.sqrt(nx * nx + ny * ny) * 1.5, 0, 1); a = A * (1 - look.clear * (1 - edge))
    return np.dstack([np.clip(c, 0, 1), a])

def over(im, x, y, layer):
    h, w = layer.shape[:2]; H, W = im.shape[:2]; x0, y0 = max(x, 0), max(y, 0); x1, y1 = min(x + w, W), min(y + h, H)
    if x1 <= x0 or y1 <= y0: return
    l = layer[y0 - y:y1 - y, x0 - x:x1 - x]; a = l[..., 3:]; im[y0:y1, x0:x1] = im[y0:y1, x0:x1] * (1 - a) + l[..., :3] * a

def glyphs(im, x, y, text, font, size, look, colours, faint=False, unit=None):
    """Draws a text at (x, y: the line's top) on an image that is S times as large."""
    f = ImageFont.truetype(font, size * S); pad = int(6 * S); w = int(f.getlength(text)) + 2 * pad; h = int(size * 1.3 * S) + 2 * pad
    m = Image.new("L", (w, h)); ImageDraw.Draw(m).text((pad, pad), text, 255, f); A = np.asarray(m) / 255.0
    unit = unit or S * size / 24.0; ys = np.nonzero(A.max(1) > .2)[0]; y0, y1 = (ys[0], ys[-1]) if len(ys) else (0, h)
    if len(text) > 1: y0, y1 = pad + int(size * S * .28), pad + int(size * S * 1.02)
    up, low = colours; X, Y = int(x * S) - pad, int(y * S) - pad
    if faint: l = surface(A, look, up, low, y0, y1, unit); l[..., 3] *= look.faint; over(im, X, Y, l); return
    if look.glow: g = blur(A, 3.2 * unit) * .9 + blur(A, 1.2 * unit) * .5; c = rgb(low) * .75 + rgb(up) * .25; over(im, X, Y, np.dstack([np.ones_like(A)[..., None] * c, np.clip(g * look.glow, 0, 1)]))
    if look.shadow: s = np.roll(np.roll(blur(A, 1.1 * unit * look.drop), int(1.3 * unit * look.drop), 0), int(.45 * unit * look.drop), 1); c = rgb(look.shadowColour) if look.shadowColour else rgb(low) * .16; over(im, X, Y, np.dstack([np.ones_like(A)[..., None] * c, np.clip(s * look.shadow, 0, 1)]))
    over(im, X, Y, surface(A, look, up, low, y0, y1, unit))
