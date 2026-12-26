# Six playful styles: Balloon, Liquid, Neon, Deco, Ribbon and Fable.
# The first three are drawn as soft bodies on a fine grid and traced again as
# curves, so that parts can swell, pinch and run together. The other three are
# cut from flat shapes.
import math
import numpy as np
from PIL import Image, ImageDraw
from engine import *
from depth import Look, MANY, blur
from letters import L, SIDES
from symbols import NAMES, draw as plainly, soft, outline, grown, Shapes, BOLT
import engine, os

U = 1000 / 24


# ---------------------------------------------------------------- lines as points

def beziers(ops, full=.5523):
    """A path as lists of pieces: (from, to) or (from, two handles, to); and whether it is closed."""
    out = []; i = 0; at = start = None
    far = lambda a, b: math.hypot(a[0] - b[0], a[1] - b[1]) > 1
    while i < len(ops):
        o = ops[i]
        if o == "M": at = start = (ops[i + 1], ops[i + 2]); out.append([[], False]); i += 3; continue
        if o == "Z":
            if far(at, start): out[-1][0].append((at, start))
            out[-1][1] = True; at = start; i += 1; continue
        if o == "C": q = ops[i + 1:i + 7]; to = (q[4], q[5]); out[-1][0].append((at, (q[0], q[1]), (q[2], q[3]), to)); at = to; i += 7; continue
        x, y = ops[i + 1], ops[i + 2]; x0, y0 = at; dx, dy = x - x0, y - y0; i += 3
        if o == "L":
            if far(at, (x, y)): out[-1][0].append((at, (x, y)))
        elif o == "h": out[-1][0].append((at, (x0 + full * dx, y0), (x, y - full * dy), (x, y)))
        else: out[-1][0].append((at, (x0, y0 + full * dy), (x - full * dx, y), (x, y)))
        at = (x, y)
    return out

def unit(v): l = math.hypot(*v) or 1; return (v[0] / l, v[1] / l)
def setsOff(s): return unit((s[1][0] - s[0][0], s[1][1] - s[0][1]))
def arrives(s): return unit((s[-1][0] - s[-2][0], s[-1][1] - s[-2][1]))
def bendBetween(a, b): p, q = arrives(a), setsOff(b); return math.degrees(math.acos(max(-1, min(1, p[0] * q[0] + p[1] * q[1]))))

def runs(ops, sharp=25, full=.5523):
    """The path cut at its corners: (pieces, ring, a corner at its start, a corner at its end)."""
    out = []
    for segs, closed in beziers(ops, full):
        if not segs: continue
        breaks = [i for i in range(1, len(segs)) if bendBetween(segs[i - 1], segs[i]) > sharp]; seam = closed and bendBetween(segs[-1], segs[0]) > sharp
        if closed and not seam:
            if not breaks: out.append((segs, True, False, False)); continue
            segs = segs[breaks[0]:] + segs[:breaks[0]]; breaks = [b - breaks[0] for b in breaks[1:]]; seam = True
        marks = [0] + breaks + [len(segs)]
        for a, b in zip(marks, marks[1:]): out.append((segs[a:b], False, a > 0 or seam, b < len(segs) or seam))
    return out

def dense(segs, step=6.0, ring=False):
    P = [segs[0][0]]
    for s in segs:
        l = sum(math.hypot(s[k + 1][0] - s[k][0], s[k + 1][1] - s[k][1]) for k in range(len(s) - 1)); n = max(2, int(math.ceil(l / step)))
        for k in range(1, n + 1):
            t = k / n
            if len(s) == 2: P.append((s[0][0] + t * (s[1][0] - s[0][0]), s[0][1] + t * (s[1][1] - s[0][1])))
            else: u = 1 - t; P.append(tuple(u ** 3 * s[0][j] + 3 * t * u * u * s[1][j] + 3 * t * t * u * s[2][j] + t ** 3 * s[3][j] for j in (0, 1)))
    P = np.array(P, float); return P[:-1] if ring else P

def along(P): return np.concatenate([[0], np.cumsum(np.hypot(*np.diff(P, axis=0).T))])
def evenly(P, step=6.0):
    s = along(P); n = max(3, int(s[-1] / step) + 1); t = np.linspace(0, s[-1], n); return np.column_stack([np.interp(t, s, P[:, 0]), np.interp(t, s, P[:, 1])])
def headings(P, ring=False):
    d = np.roll(P, -1, 0) - np.roll(P, 1, 0) if ring else np.gradient(P, axis=0); return d / np.maximum(np.hypot(d[:, 0], d[:, 1]), 1e-9)[:, None]
def nearest(P, Q):
    """How far each point of P is from the points Q."""
    if not len(Q): return np.full(len(P), 1e9)
    return np.sqrt(((P[:, None, :] - Q[None, :, :]) ** 2).sum(-1).min(1))


# ---------------------------------------------------------------- soft bodies on a grid

H = 5.0; FAR = 110.0
XS = np.arange(-440, 1560, H); YS = np.arange(-440, 1180, H)
def nothing(): return np.full((len(YS), len(XS)), FAR)

def stroke(P, R, f=None):
    """How far every place of the grid is from a line with a changing half width; less than nought is inside."""
    f = nothing() if f is None else f; R = np.broadcast_to(np.asarray(R, float), (len(P),))
    for (x, y), r in zip(P, R):
        k = r + FAR; i0, i1 = max(int((x - k + 440) / H), 0), min(int((x + k + 440) / H) + 2, len(XS)); j0, j1 = max(int((y - k + 440) / H), 0), min(int((y + k + 440) / H) + 2, len(YS))
        if i1 <= i0 or j1 <= j0: continue
        w = f[j0:j1, i0:i1]; np.minimum(w, np.sqrt((XS[None, i0:i1] - x) ** 2 + (YS[j0:j1, None] - y) ** 2) - r, out=w)
    return f

def melt(a, b, k):
    """Both together; where they come near each other a web of the size k fills the corner."""
    h = np.clip(k - np.abs(a - b), 0, None) / k; return np.minimum(a, b) - h * h * k / 4

EDGE = {1: "BL", 2: "RB", 4: "TR", 8: "LT", 3: "RL", 6: "TB", 12: "LR", 9: "BT", 7: "TL", 14: "LB", 13: "BR", 11: "RT"}
def loops(f):
    """The lines where the field is nought, the inside on their left."""
    f = f.copy(); f[0] = f[-1] = FAR; f[:, 0] = f[:, -1] = FAR; f[f == 0] = 1e-6; s = f < 0
    code = s[:-1, :-1] * 1 + s[:-1, 1:] * 2 + s[1:, 1:] * 4 + s[1:, :-1] * 8; go = {}
    for j, i in zip(*np.nonzero((code > 0) & (code < 15))):
        c = int(code[j, i]); e = {"B": (0, j, i), "T": (0, j + 1, i), "L": (1, j, i), "R": (1, j, i + 1)}
        if c in (5, 10): full = f[j, i] + f[j, i + 1] + f[j + 1, i] + f[j + 1, i + 1] < 0; ways = (("TL", "BR") if full else ("BL", "TR")) if c == 5 else (("RT", "LB") if full else ("RB", "LT"))
        else: ways = (EDGE[c],)
        for a, b in ways: go[e[a]] = e[b]
    def place(e):
        k, j, i = e
        if k == 0: a, b = f[j, i], f[j, i + 1]; return (XS[i] + H * a / (a - b), YS[j])
        a, b = f[j, i], f[j + 1, i]; return (XS[i], YS[j] + H * a / (a - b))
    out = []
    while go:
        first = e = next(iter(go)); ring = []
        while e in go: ring.append(place(e)); e = go.pop(e)
        P = np.array(ring); x, y = P.T; area = abs((x * np.roll(y, -1) - y * np.roll(x, -1)).sum()) / 2
        if len(P) > 7 and area > 220: out.append(P)
    return out

def curves(P, t0, t1, tol, out, deep=0):
    """Fits bends to a row of points, their ends' directions given."""
    n = len(P); l = np.hypot(*(P[-1] - P[0]))
    if n < 4: k = l / 3; out.append((P[0] + t0 * k, P[-1] - t1 * k, P[-1])); return
    u = along(P); u = u / u[-1]
    for turn_ in range(4):
        b0, b1, b2, b3 = (1 - u) ** 3, 3 * u * (1 - u) ** 2, 3 * u * u * (1 - u), u ** 3
        A1, A2 = t0[None] * b1[:, None], -t1[None] * b2[:, None]; D = P - P[0][None] * (b0 + b1)[:, None] - P[-1][None] * (b2 + b3)[:, None]
        c00, c01, c11 = (A1 * A1).sum(), (A1 * A2).sum(), (A2 * A2).sum(); x0, x1 = (A1 * D).sum(), (A2 * D).sum(); det = c00 * c11 - c01 * c01
        a, b = ((x0 * c11 - x1 * c01) / det, (c00 * x1 - c01 * x0) / det) if abs(det) > 1e-9 else (0, 0)
        if a < l * .02 or b < l * .02: a = b = l / 3
        h1, h2 = P[0] + t0 * a, P[-1] - t1 * b; Q = P[0][None] * b0[:, None] + h1[None] * b1[:, None] + h2[None] * b2[:, None] + P[-1][None] * b3[:, None]
        off = np.hypot(*(Q - P).T); worst = int(off.argmax())
        if off[worst] < tol: out.append((h1, h2, P[-1])); return
        d1 = 3 * ((h1 - P[0])[None] * ((1 - u) ** 2)[:, None] + (h2 - h1)[None] * (2 * u * (1 - u))[:, None] + (P[-1] - h2)[None] * (u * u)[:, None]); d2 = 6 * ((h2 - 2 * h1 + P[0])[None] * (1 - u)[:, None] + (P[-1] - 2 * h2 + h1)[None] * u[:, None])
        num = ((Q - P) * d1).sum(1); den = (d1 * d1).sum(1) + ((Q - P) * d2).sum(1); v = np.clip(u - num / np.where(np.abs(den) > 1e-9, den, 1e9), 0, 1); v[0], v[-1] = 0, 1
        if (np.diff(v) <= 0).any(): break
        u = v
    m = min(max(worst, 2), n - 3); m = m if 1 < m < n - 2 else n // 2
    a, b = max(m - 2, 0), min(m + 2, n - 1); t = P[b] - P[a]; t = t / max(np.hypot(*t), 1e-9)
    curves(P[:m + 1], t0, t, tol, out, deep + 1); curves(P[m:], t, t1, tol, out, deep + 1)

def traced(f, tol=.7):
    """The field's shape as a path of bends, its true corners kept sharp."""
    path = Path(); pen = path.getPen()
    for P in loops(f):
        Q = np.vstack([P, P[:1]]); s = along(Q); total = s[-1]; n = max(12, int(total / 4)); step = total / n; at = lambda t: np.column_stack([np.interp(np.mod(t, total), s, Q[:, 0]), np.interp(np.mod(t, total), s, Q[:, 1])])
        t = np.arange(n) * step; E = at(t); a, b = E - at(t - 12), at(t + 12) - E; turn_ = np.abs(np.degrees(np.arctan2(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0], (a * b).sum(1))))
        near = np.max([np.roll(turn_, k) for k in range(-3, 4)], axis=0); corners = [i for i in range(n) if turn_[i] > 42 and turn_[i] >= near[i]]
        corners = [c for k, c in enumerate(corners) if k == 0 or c - corners[k - 1] > 3]
        def corner(i):
            (p, q, r, v) = at(np.array([t[i] - 15, t[i] - 6, t[i] + 6, t[i] + 15])); d1, d2 = q - p, r - v; det = d1[0] * d2[1] - d1[1] * d2[0]
            if abs(det) > 1e-6: k = ((v - p)[0] * d2[1] - (v - p)[1] * d2[0]) / det; x = p + d1 * k; return x if np.hypot(*(x - E[i])) < 9 else E[i]
            return E[i]
        def heading(X, a, b): d = X[b] - X[a]; return d / max(np.hypot(*d), 1e-9)
        out = []
        if not corners:
            X = np.vstack([E, E[:1]]); d = heading(E, -2, 2); first = X[0]
            half = n // 2; m = heading(E, half - 2, half + 2); curves(X[:half + 1], d, m, tol, out); curves(X[half:], m, d, tol, out)
        else:
            spots = [corner(i) for i in corners]; first = spots[0]
            for k, i in enumerate(corners):
                j = corners[(k + 1) % len(corners)]; j = j if j > i else j + n; X = np.vstack([spots[k]] + [E[(q) % n][None] for q in range(i + 2, j - 1)] + [spots[(k + 1) % len(corners)]])
                w = min(2, len(X) - 1); curves(X, heading(X, 0, w), heading(X, -1 - w, -1), tol, out)
        pen.moveTo(tuple(first)); [pen.curveTo(tuple(x), tuple(y), tuple(z)) for x, y, z in out]; pen.closePath()
    return tidy(path) if len(list(path.segments)) else path

def painted_(p, fine=4):
    """A path as a field: how much of every place it covers, softly."""
    q = Path(p); q.convertConicsToQuads(.4); w, h = len(XS) * fine, len(YS) * fine; out = np.zeros((h, w), bool); k = fine / H; contour = []; at = None
    def close():
        nonlocal out
        if len(contour) > 2: m = Image.new("1", (w, h)); ImageDraw.Draw(m).polygon([((x - XS[0]) * k + fine / 2 - .5, (y - YS[0]) * k + fine / 2 - .5) for x, y in contour], fill=1); out ^= np.asarray(m)
    T = [i / 10 for i in range(1, 11)]
    for verb, pts in q.segments:
        if verb == "moveTo": close(); contour = [pts[0]]; at = pts[0]
        elif verb == "lineTo": contour.append(pts[0]); at = pts[0]
        elif verb == "qCurveTo":
            cs = list(pts[:-1]); last = pts[-1]
            if last is None: close(); at = last = ((cs[-1][0] + cs[0][0]) / 2, (cs[-1][1] + cs[0][1]) / 2); contour = [at]
            for i, c in enumerate(cs):
                e = last if i == len(cs) - 1 else ((c[0] + cs[i + 1][0]) / 2, (c[1] + cs[i + 1][1]) / 2)
                contour += [((1 - t) ** 2 * at[0] + 2 * t * (1 - t) * c[0] + t * t * e[0], (1 - t) ** 2 * at[1] + 2 * t * (1 - t) * c[1] + t * t * e[1]) for t in T]; at = e
        elif verb == "curveTo":
            a, b, e = pts; contour += [((1 - t) ** 3 * at[0] + 3 * t * (1 - t) ** 2 * a[0] + 3 * t * t * (1 - t) * b[0] + t ** 3 * e[0], (1 - t) ** 3 * at[1] + 3 * t * (1 - t) ** 2 * a[1] + 3 * t * t * (1 - t) * b[1] + t ** 3 * e[1]) for t in T]; at = e
    close(); return out.reshape(len(YS), fine, len(XS), fine).mean((1, 3))

def body(p): return (.5 - blur(painted_(p), .7)) * 20
# Joining and cutting: the exact way first, on the grid where that fails.
def told(what):
    if os.environ.get("TELL"): print("   on the grid:", what)
def joined(paths):
    paths = [p for p in paths if len(list(p.segments))]
    try: return engine.joined(paths)
    except ValueError: told("join"); return traced(np.minimum.reduce([body(tidy(Path(p))) for p in paths]))
def plus(p, q): return joined([p, q])
def minus(p, q):
    try: return engine.minus(p, q)
    except ValueError: told("cut"); return traced(np.maximum(body(p), -body(q)))
def within(p, q):
    try: return engine.within(p, q)
    except ValueError: told("within"); return traced(np.maximum(body(p), body(q)))
def cut(g, p):
    g.ink = [minus(joined(g.ink), p)] if g.ink else []; g.dim = [minus(joined(g.dim), p)] if g.dim else []

def runny(p, much=22, level=.5):
    """A shape as a liquid would settle in it: every corner, inner and outer, round."""
    if not len(list(p.segments)): return p
    return traced((level - blur(painted_(p), much / H)) * 60)


# ---------------------------------------------------------------- the bones as notes

class Bones(Drawing):
    """Writes a letter's lines down instead of drawing them."""
    def __init__(self, style, wide=None, high=None):
        super().__init__(style); self.notes = []
        if wide: self.wide = wide; self.high = high or wide; self.T = self.C - self.high / 2; self.B = self.high / 2; self.Tx = self.X - self.high / 2
    def line(self, *ops, wide=None, high=None, cap=None, join=None, mode=None, dim=False): self.notes.append(("line", list(ops), wide or self.wide, high or (wide or self.high)))
    def slope(self, *points, low=0, high=None, wide=None, join=None):
        if self.cap == "round": return super().slope(*points, low=low, high=high, wide=wide)
        self.notes.append(("slope", list(points), wide or self.wide, low, self.C if high is None else high))
    def weld(self, *ops, how="end"): self.notes.append(("line", list(ops), self.wide, self.high, how))
    def dotAt(self, x, y, size=None): self.notes.append(("dot", x, y, size or self.wide * self.p.dotSize))
    def add(self, path, dim=False): self.notes.append(("shape", path)); return path

def alphabetOf(render, own, light=None):
    """Every letter from its bones, or from the style's own ones, drawn by `render(notes, style, c)`."""
    def one(c):
        def f(g):
            b = Bones(g.p, *(light(c) if light else ()))
            if "dotAt" in g.__dict__: b.dotAt = g.dotAt
            sides = own[c](b) if c in own else L[c][0](b)
            s = render(b.notes, g.p, c)
            if len(list(s.segments)): g.ink = [s]
            return sides if isinstance(sides, str) else L[c][1]
        return f
    return {c: one(c) for c in L}

def exclaim(g): C = g.C; d = g.wide * g.p.dotSize; g.dotAt(0, d / 2); g.line("M", 0, C - g.wide / 2, "L", 0, d * 1.42 + g.wide / 2)
def question(g):
    C, T, W = g.C, g.T, 320; d = g.wide * g.p.dotSize; g.dotAt(W * .46, d / 2); g.line("M", 0, .77 * C, "v", W * .5, T, "h", W, .745 * C, "C", W, .60 * C, W * .46, .58 * C, W * .46, max(.36 * C, d * 1.42 + g.wide / 2))
def symbolsOf(own, rest):
    """Every symbol: the style's own drawing of its family, or `rest(g, name)`."""
    def one(n):
        base, _, k = n.rpartition("-"); base = base if k.isdigit() or k in ("on", "off", "none") else n; k = k if base != n else ""
        def f(g):
            own[base](g, k) if base in own else rest(g, n)
            g.ink = [joined(g.ink)] if g.ink else []; g.dim = [joined(g.dim)] if g.dim else []
        return f
    return {n: one(n) for n in NAMES}

def flatly(style, n, treat):
    """For the less common symbols: the neutral drawing, given a last hand by `treat`."""
    def f(g):
        s = style(); q = Symbol(s); plainly(q, n); front, back = q.shape(), joined(q.dim); g.add(treat(front))
        if len(list(back.segments)): g.add(treat(back), True)
    return f

def sq(ops):
    """Squares of 24, down and to the right, as the font's lengths."""
    out = []; i = 0
    for o in ops:
        if isinstance(o, str): out.append(o); i = 0
        else: out.append(o * U if i % 2 == 0 else 850 - o * U); i += 1
    return out
def ringAt(x, y, r, turn_=0):
    """A circle in squares that begins `turn_` degrees from the right, counted upwards."""
    k = 4 / 3 * math.tan(math.radians(90) / 4); out = []
    for i in range(4):
        a, b = math.radians(turn_ + 90 * i), math.radians(turn_ + 90 * (i + 1)); p = lambda t, e: (x + r * (math.cos(t) - e * math.sin(t)), y - r * (math.sin(t) + e * math.cos(t)))
        if not i: out += ["M", *p(a, 0)]
        out += ["C", *p(a, k), *p(b, -k), *p(b, 0)]
    return out + ["Z"]
def bowAt(x, y, r, a0, a1):
    n = max(1, math.ceil(abs(a1 - a0) / 60)); out = []; st = (a1 - a0) / n; k = 4 / 3 * math.tan(math.radians(st) / 4)
    for i in range(n):
        a, b = math.radians(a0 + st * i), math.radians(a0 + st * (i + 1)); p = lambda t, e: (x + r * (math.cos(t) - e * math.sin(t)), y - r * (math.sin(t) + e * math.cos(t)))
        if not i: out += ["M", *p(a, 0)]
        out += ["C", *p(a, k), *p(b, -k), *p(b, 0)]
    return out
def boxAt(x0, y0, x1, y1, r):
    """A box in squares that begins on its upper side, right of the middle."""
    r = min(r, (x1 - x0) / 2 - .01, (y1 - y0) / 2 - .01); m = x0 + (x1 - x0) * .64; m = min(max(m, x0 + r), x1 - r)
    return ["M", m, y0, "L", x1 - r, y0, "h", x1, y0 + r, "L", x1, y1 - r, "v", x1 - r, y1, "L", x0 + r, y1, "h", x0, y1 - r, "L", x0, y0 + r, "v", x0 + r, y0, "Z"]
def discOf(x, y, r): return oval(x * U, 850 - y * U, r * U)
def shut(points): return poly([(x * U, 850 - y * U) for x, y in points])
def left(x): return rect(-600, -600, x * U, 1400)
def below(y): return rect(-600, -700, 1700, 850 - y * U)
def steps(k): return int(k) if k.isdigit() else 0
def pairs(colour, **more): d = {n.rpartition("-")[0] if n.rpartition("-")[2].isdigit() or n.rpartition("-")[2] in ("on", "off", "none") else n: colour for n in NAMES}; d.update(more); return d

SLASH = ("M", 3.4, 3.8, "L", 20.6, 20.2)
def crossed(g, line, wide, gap):
    """Crosses a symbol out: the line, and air on either side of it."""
    cut(g, g.stroked(tidyPath(sq(SLASH)), (wide + 2 * gap) * U, None, "round")); g.add(line)
def tidyPath(ops):
    p = Path(); n = p.getPen()
    for segs, closed in beziers(ops):
        n.moveTo(segs[0][0]); [n.lineTo(s[1]) if len(s) == 2 else n.curveTo(*s[1:]) for s in segs]; n.closePath() if closed else n.endPath()
    return p


# ================================================================ Balloon
# Every stroke is a foil cushion: widest in its middle, pinched where it meets
# the next, with small creases on the inside of its bends.

def halves(parts):
    """A ring is blown up as two bananas that meet above and below."""
    for segs, ring, a, b in parts:
        if ring and len(segs) == 4: yield segs[:2], False, True, True; yield segs[2:], False, True, True
        else: yield segs, ring, a, b

def cushions(notes, full=1.0, crease=True, pinch=.70):
    f = nothing(); folds = []
    for n in notes:
        if n[0] == "dot": f = np.minimum(f, stroke(np.array([[n[1], n[2]]]), n[3] / 2)); continue
        if n[0] == "shape": f = np.minimum(f, (.5 - blur(painted_(n[1]), .8)) * 18); continue
        for segs, ring, a, b in halves(runs(n[1])):
            P = dense(segs, ring=ring); P = P if ring else evenly(P); d = headings(P, ring); r = (n[2] * d[:, 1] ** 2 + n[3] * d[:, 0] ** 2) / 2 * full
            if not ring:
                s = along(P); l = s[-1]; m = np.minimum(s, l - s); k = np.clip(m / min(max(l * .46, 1), 200), 0, 1); r = r * (pinch + (1.08 - pinch) * np.sin(k * math.pi / 2) ** .8)
            stroke(P, r, f)
            if crease:
                for sgm in segs:
                    if len(sgm) != 4: continue
                    p, q = setsOff(sgm), arrives(sgm); turn_ = p[0] * q[1] - p[1] * q[0]
                    size = math.hypot(sgm[3][0] - sgm[0][0], sgm[3][1] - sgm[0][1])
                    if abs(turn_) < .5 or size < 120: continue
                    M = dense([sgm]); i = len(M) // 2; h = M[i + 1] - M[i - 1]; h /= np.hypot(*h); side = np.array([-h[1], h[0]]) * (1 if turn_ > 0 else -1); w = (n[2] * h[1] ** 2 + n[3] * h[0] ** 2) / 2 * full
                    folds.append((M[i] + side * w * 1.10, M[i] + side * w * .32, w))
    for a, b, w in folds:
        t = np.linspace(0, 1, 16)[:, None]; f = np.maximum(f, -stroke(a + (b - a) * t, np.linspace(w * .115, 2.2, 16)))
    return traced(f)

def balloonDigits():
    def one(g): W = 300; g.line("M", 0, .74 * g.C, "L", W * .62, g.T - 6, "L", W * .62, g.B)
    def four(g): W = 420; k = .27 * g.C; g.line("M", W * .74, g.T, "L", W * .74, g.B); g.line("M", W * .62, g.T - 10, "L", 0, k, "L", W, k)
    def five(g):
        C, T, B, W = g.C, g.T, g.B, 390; k = .56 * C
        g.line("M", W * .94, T, "L", 24, T, "L", 8, .47 * C); g.line("M", 14, .47 * C, "C", 90, k + 14, 150, k, W * .5, k, "h", W, (k + B) / 2, "v", W * .48, B, "C", 100, B, 30, .15 * C, 0, .21 * C)
    def seven(g): W = 400; g.line("M", 0, g.T, "L", W, g.T, "C", W * .72, .62 * g.C, W * .46, .40 * g.C, W * .40, g.B)
    def two(g): C, T, B, W = g.C, g.T, g.B, 390; g.line("M", 0, .72 * C, "C", 10, T - 30, 90, T, W * .5, T, "h", W * .98, .69 * C, "C", W * .98, .50 * C, 80, .32 * C, 10, B, "L", W, B)
    def three(g):
        C, T, B, W = g.C, g.T, g.B, 390; k = .525 * C
        g.line("M", 10, .80 * C, "C", 50, T - 20, 100, T, W * .5, T, "h", W * .95, (T + k) / 2, "v", W * .42, k); g.line("M", W * .42, k, "C", W * .8, k, W, k - 60, W, (k + B) / 2, "v", W * .48, B, "C", 90, B, 40, B + 20, 0, .20 * C)
    def zero(g): C, T, B, W = g.C, g.T, g.B, 400; g.line("M", W / 2, T, "h", W, C / 2, "v", W / 2, B); g.line("M", W / 2, B, "h", 0, C / 2, "v", W / 2, T)
    def eight(g):
        C, T, B, W = g.C, g.T, g.B, 390; k = .535 * C; a = 26
        g.line("M", W / 2, T, "h", W - a, (T + k) / 2, "v", W / 2, k, "h", a, (T + k) / 2, "v", W / 2, T, "Z"); g.line("M", W / 2, k, "h", W, (k + B) / 2, "v", W / 2, B, "h", 0, (k + B) / 2, "v", W / 2, k, "Z")
    def sixnine(up):
        def f(g):
            C, T, B, W = g.C, g.T, g.B, 390; k = .57 * C; q = (lambda x, y: (x, y)) if up else (lambda x, y: (W - x, C - y))
            g.line("M", *q(W * .88, .83 * C), "C", *q(W * .78, T), *q(W * .62, T), *q(W * .52, T), "h", *q(0, .47 * C), "L", *q(0, .32 * C)); g.line("M", *q(W / 2, k), "h", *q(W, (k + B) / 2), "v", *q(W / 2, B), "h", *q(0, (k + B) / 2), "v", *q(W / 2, k), "Z")
        return f
    return {"!": exclaim, "?": question, "0": zero, "1": one, "2": two, "3": three, "4": four, "5": five, "6": sixnine(True), "7": seven, "8": eight, "9": sixnine(False)}

def balloon():
    look = Look(upper="#ffa6dc", lower="#9a50ff", rim=1.0, shade=.55, back=.75, shine=1.0, sharp=14, bevel=1.8, keep=True, shadow=.45,
                many={**MANY, "wired": ("#7ff0d8", "#14a9b8"), "bluetooth": ("#8fb0ff", "#4b45ff"), "up": ("#ff9ad8", "#8b46ff"), "down": ("#ff9ad8", "#8b46ff"), "left": ("#ff9ad8", "#8b46ff"), "right": ("#ff9ad8", "#8b46ff")})
    thin = lambda c: (150, 116) if c.islower() else (110,) if c in "#%&@*°\"“”„'’‘()[]+=<>/\\|-–—_" else (196, 158) if c.isdigit() else (174, 142)
    s = Style(id="balloon", name="Balloon", C=724, X=560, A=760, D=-196, stem=168, bar=140, wide=.98, cap="round", join="round", turn=("round", .5523), over=0, side=30, dotSize=1.16, look=look, symbolPen=128, soft=2.2, gap=.95)
    s.letters = alphabetOf(lambda notes, st, c: cushions(notes, crease=c.isalnum()), balloonDigits(), thin); s.symbols = balloonSymbols(s); return s

def balloonSymbols(s):
    def tube(*ops, w=3.6, crease=False, pinch=.8): return cushions([("line", sq(ops), w * U, w * U)], crease=crease, pinch=pinch)
    def wrinkled(p, places):
        """Small creases that run from a cushion's corner towards its middle."""
        f = nothing()
        for (x0, y0), (x1, y1), w in places: t = np.linspace(0, 1, 14)[:, None]; stroke(np.array([[x0 * U, 850 - y0 * U]]) * (1 - t) + np.array([[x1 * U, 850 - y1 * U]]) * t, np.linspace(w * U / 2, 2.4, 14), f)
        return minus(p, traced(f))
    def pillow(x0, y0, x1, y1, bulge=.7, r=2.2):
        """A foil cushion: its corners stand out a little, its sides are blown up between them."""
        b = bulge; p = tidyPath(sq(("M", x0 + r, y0 + b * .55, "C", (x0 * 2 + x1) / 3, y0 - b * .35, (x0 + 2 * x1) / 3, y0 - b * .35, x1 - r, y0 + b * .55, "C", x1 - r * .3, y0 + b * .5, x1 - b * .2, y0 + r * .5, x1 - b * .45, y0 + r + b * .4,
                                    "C", x1 + b * .35, (y0 * 2 + y1) / 3 + .3, x1 + b * .35, (y0 + 2 * y1) / 3 - .3, x1 - b * .45, y1 - r - b * .4, "C", x1 - b * .2, y1 - r * .5, x1 - r * .3, y1 - b * .5, x1 - r, y1 - b * .55,
                                    "C", (x0 + 2 * x1) / 3, y1 + b * .35, (x0 * 2 + x1) / 3, y1 + b * .35, x0 + r, y1 - b * .55, "C", x0 + r * .3, y1 - b * .5, x0 + b * .2, y1 - r * .5, x0 + b * .45, y1 - r - b * .4,
                                    "C", x0 - b * .35, (y0 + 2 * y1) / 3 - .3, x0 - b * .35, (y0 * 2 + y1) / 3 + .3, x0 + b * .45, y0 + r + b * .4, "C", x0 + b * .2, y0 + r * .5, x0 + r * .3, y0 + b * .5, x0 + r, y0 + b * .55, "Z")))
        return tidy(p)
    def corners(x0, y0, x1, y1, l=2.4, w=.62): return [((x0 + .3, y0 + .3), (x0 + l, y0 + l), w), ((x1 - .3, y0 + .3), (x1 - l, y0 + l), w), ((x0 + .3, y1 - .3), (x0 + l, y1 - l), w), ((x1 - .3, y1 - .3), (x1 - l, y1 - l), w)]
    def knot(x, y, w=1.6): return shut([(x, y - .5), (x + w, y + 1.7), (x - w, y + 1.7)])
    def off(g): crossed(g, tube(*SLASH, w=3.0), 3.0, .9)
    def wifi(g, k):
        n = 4 if k == "off" else steps(k); g.add(discOf(12, 19.2, 2.75), n < 1); g.add(tube(*bowAt(12, 20.6, 8.6, 140, 40), w=4.0, pinch=.72), n < 2); g.add(tube(*bowAt(12, 20.6, 14.8, 131, 49), w=4.4, pinch=.66), n < 3)
        if k == "off": off(g)
    def mobile(g, k):
        for i in range(4): x = 3.2 + i * 5.87; g.add(tube("M", x, 20.4, "L", x, 16.2 - i * 3.9, w=4.7, pinch=.92), steps(k) <= i)
    def blue(g, k):
        g.add(tube("M", 6.4, 7.4, "L", 16.9, 16.6, "L", 12, 21.0, "L", 12, 3.0, "L", 16.9, 7.4, "L", 6.4, 16.6, w=3.2, pinch=.84))
        if k == "on": [g.add(discOf(x, 12, 1.7)) for x in (3.0, 21.0)]
        if k == "off": off(g)
    def volume(g, k):
        n = steps(k); horn = wrinkled(soft(shut([(1.0, 7.6), (6.0, 7.6), (12.2, 2.8), (12.2, 21.2), (6.0, 16.4), (1.0, 16.4)]), 1.9 * U), [((6.0, 7.2), (6.7, 10.2), .7), ((6.0, 16.8), (6.7, 13.8), .7)])
        if not n: g.add(turned(horn, 1.1, 0, 0, 1.1, (12 - 6.8 * 1.1) * U, -35)); off(g); return
        g.add(horn)
        for i, (r, a) in enumerate(((3.9, 38), (7.0, 46), (10.1, 50))): g.add(tube(*bowAt(11.6, 12, r, -a, a), w=2.35, pinch=.76), n <= i)
    def battery(g, k, charging=False):
        body = pillow(1.0, 5.2, 20.6, 18.8, .9, 2.4); nub = tube("M", 22.3, 10.6, "L", 22.3, 13.4, w=2.3); n = steps(k); edge = 1.2 + 19.4 * n / 10
        body = wrinkled(body, corners(1.0, 5.2, 20.6, 18.8, 3.2, .75))
        full = within(body, left(edge)) if n else None
        if full: g.add(full)
        if n < 10: g.add(minus(body, left(edge)) if n else body, True)
        g.add(nub, n < 10)
        if k == "none": x = joined([tube("M", 8.0, 9.2, "L", 13.6, 14.8, w=2.0), tube("M", 13.6, 9.2, "L", 8.0, 14.8, w=2.0)]); cut(g, x)
        if charging: b = shut([(10.8 + (x - 12) * .88, 12 + (y - 12) * .9) for x, y in BOLT]); cut(g, grown(b, 1.0 * U)); g.add(soft(b, .55 * U))
    def bell(g, k):
        b = traced(runnyField(tidyPath(sq(("M", 12, 1.7, "C", 7.2, 1.7, 4.9, 5.2, 4.9, 9.2, "C", 4.9, 12.6, 2.0, 13.6, 2.0, 16.0, "C", 2.0, 18.6, 7, 19.0, 12, 19.0, "C", 17, 19.0, 22, 18.6, 22, 16.0, "C", 22, 13.6, 19.1, 12.6, 19.1, 9.2, "C", 19.1, 5.2, 16.8, 1.7, 12, 1.7, "Z"))), 10))
        g.add(wrinkled(b, [((5.0, 14.4), (9.0, 15.2), .8), ((19.0, 14.4), (15.0, 15.2), .8), ((12, 19.3), (12, 16.2), .7)])); g.add(tube("M", 10.6, 21.1, "L", 13.4, 21.1, w=2.9, pinch=1))
        if k == "on": d = discOf(18.9, 5.0, 3.8); cut(g, grown(d, 1.0 * U)); g.add(d)
        if k == "off": off(g)
    def wired(g, k):
        body = wrinkled(pillow(1.4, 2.4, 22.6, 21.6, .9, 2.6), corners(1.4, 2.4, 22.6, 21.6, 3.0, .7)); hole = soft(shut([(6.0, 17.4), (6.0, 10.4), (8.8, 10.4), (8.8, 7.0), (15.2, 7.0), (15.2, 10.4), (18.0, 10.4), (18.0, 17.4)]), .8 * U)
        g.add(minus(body, hole)); [g.add(tube("M", x, 13.6, "L", x, 18.6, w=1.7, pinch=.9)) for x in (9.0, 12.0, 15.0)]
        if k == "off": off(g)
    def mic(g, k):
        g.add(wrinkled(tube("M", 12, 5.4, "L", 12, 10.4, w=8.0, pinch=.96), [((7.7, 8.0), (10.6, 8.3), .7), ((16.3, 8.0), (13.4, 8.3), .7)])); g.add(tube("M", 4.4, 10.8, "C", 4.4, 15.6, 7.4, 18.0, 12, 18.0, "C", 16.6, 18.0, 19.6, 15.6, 19.6, 10.8, w=2.6, pinch=.8)); g.add(tube("M", 12, 18.4, "L", 12, 21.4, w=2.8, pinch=.95))
        if k == "off": off(g)
    def clip(g, k):
        clasp = tube("M", 9.6, 4.0, "L", 14.4, 4.0, w=4.4, pinch=1); g.add(minus(wrinkled(pillow(3.0, 3.6, 21.0, 22.6, .8, 2.4), corners(3.0, 3.6, 21.0, 22.6, 2.6, .7)), grown(clasp, .9 * U))); g.add(clasp); cut(g, joined([tube("M", 8.0, 12.0, "L", 16.0, 12.0, w=2.0), tube("M", 8.0, 16.8, "L", 13.4, 16.8, w=2.0)]))
    def arrow(pts):
        def f(g, k): g.add(tube("M", *pts[0], "L", *pts[1], "L", *pts[2], w=4.6, pinch=.78))
        return f
    def sun(g, k):
        g.add(discOf(12, 12, 4.7)); [g.add(tube("M", 12 + 8.6 * math.cos(a), 12 + 8.6 * math.sin(a), "L", 12 + 9.6 * math.cos(a), 12 + 9.6 * math.sin(a), w=3.0, pinch=1)) for a in (math.pi / 4 * i for i in range(8))]
    def lock(g, k):
        g.add(tube("M", 7.4, 11, "L", 7.4, 7.4, "v", 12, 3.2, "h", 16.6, 7.4, "L", 16.6, 11, w=3.2, pinch=.95)); body = pillow(3.2, 10.6, 20.8, 22.6, .8, 2.4); cut(g, grown(body, .6 * U)); g.add(minus(wrinkled(body, corners(3.2, 10.6, 20.8, 22.6, 2.6, .7)), tube("M", 12, 15.2, "L", 12, 17.8, w=2.2)))
    own = {"wifi": wifi, "mobile": mobile, "bluetooth": blue, "volume": volume, "battery": battery, "charging": lambda g, k: battery(g, k, True), "bell": bell, "wired": wired, "mic": mic, "clipboard": clip, "brightness": sun, "sun": sun, "lock": lock,
           "up": arrow(((4.4, 15.4), (12, 8.8), (19.6, 15.4))), "down": arrow(((4.4, 8.6), (12, 15.2), (19.6, 8.6))), "left": arrow(((15.4, 4.4), (8.8, 12), (15.4, 19.6))), "right": arrow(((8.6, 4.4), (15.2, 12), (8.6, 19.6)))}
    base = lambda: Style(symbolPen=128, soft=2.4, gap=.95)
    return symbolsOf(own, lambda g, n: flatly(base, n, lambda p: traced(runnyField(p, 11)))(g))

def runnyField(p, much): return (.5 - blur(painted_(p), much / H)) * 60


# ================================================================ Liquid
# Lines like mercury: thin above, heavier below, a drop at every loose end, and
# a web of liquid wherever two of them meet.

def poured(notes, st, web=78, size=None, floor=0, height=None, k=1.0):
    height = height or st.C; f = nothing(); lines = []
    for n in notes:
        if n[0] == "line":
            for segs, ring, a, b in runs(n[1]): P = dense(segs, ring=ring); lines.append((P if ring else evenly(P), ring, a, b, n[2], n[3]))
    for i, (P, ring, a, b, wide, high) in enumerate(lines):
        d = headings(P, ring); low = np.clip((P[:, 1] - floor) / height, 0, 1); r = (wide * d[:, 1] ** 2 + high * d[:, 0] ** 2) / 2 * (.74 + .50 * (1 - low) ** 1.15) * k
        if not ring:
            s = along(P); others = [q[0] for j, q in enumerate(lines) if j != i]; others = np.vstack(others) if others else np.zeros((0, 2))
            for end, corner, far in ((P[0], a, s), (P[-1], b, s[-1] - s)):
                if corner or (len(others) and nearest(end[None], others)[0] < wide * .5): continue
                deep = min(max(1 - (end[1] - floor) / height, 0), 1); r = r * (1 + (.04 + .42 * deep ** 2) * np.exp(-(far / (wide * .56)) ** 2)) * (1 - (.02 + .16 * deep ** 2) * np.exp(-((far - wide * 1.5) / (wide * .62)) ** 2))
        f = melt(f, stroke(P, r), web)
    for n in notes:
        if n[0] == "dot": f = np.minimum(f, stroke(np.array([[n[1], n[2]]]), n[3] / 2))
        if n[0] == "drop":                      # a drop that hangs: round below, drawn out above
            x, y, r, lx, ly = n[1:]; t = np.linspace(0, 1, 14); f = np.minimum(f, stroke(np.column_stack([x + lx * t, y + ly * t]), r * (1 - t) ** .75 + 5 * t))
        if n[0] == "shape": f = np.minimum(f, (.5 - blur(painted_(n[1]), 2.6)) * 40)
    return traced(f)

def liquidOwn():
    def note(g, *n): g.notes.append(n)
    def one(g): g.line("M", 20, .755 * g.C, "C", 100, .79 * g.C, 150, .86 * g.C, 190, g.T, "L", 190, g.B + 14)
    def two(g): C, T, B, W = g.C, g.T, g.B, 390; g.line("M", 8, .70 * C, "C", 10, T - 20, 90, T + 4, W * .5, T + 4, "h", W * .97, .70 * C, "C", W * .97, .48 * C, 90, .34 * C, 16, B + 12, "L", W, B + 6)
    def three(g):
        C, T, B, W = g.C, g.T, g.B, 390; k = .54 * C
        g.line("M", 14, .78 * C, "C", 50, T - 10, 110, T + 4, W * .5, T + 4, "h", W * .93, (T + k) / 2 + 6, "C", W * .93, .60 * C, W * .72, k, W * .44, k); g.line("M", W * .44, k, "C", W * .84, k, W, .40 * C, W, .27 * C, "v", W * .48, B + 6, "C", 100, B + 6, 40, .11 * C, 0, .20 * C)
    def four(g): C, W = g.C, 430; k = .27 * C; x = W * .72; g.line("M", x, g.T, "L", x, g.B + 14); g.line("M", x, g.T, "C", x - 90, .70 * C, 90, .44 * C, 6, k, "L", W + 24, k)
    def five(g):
        C, T, B, W = g.C, g.T, g.B, 390; k = .565 * C
        g.line("M", W * .90, T, "L", 44, T, "L", 26, .47 * C); g.line("M", 26, .47 * C, "C", 100, k, 150, k + 4, W * .5, k + 4, "h", W, .30 * C, "v", W * .48, B + 6, "C", 100, B + 6, 40, .10 * C, 0, .19 * C)
    def seven(g): C, T, W = g.C, g.T, 400; g.line("M", 6, T - 4, "L", W, T, "C", W * .70, .66 * C, W * .44, .36 * C, W * .36, g.B + 14); note(g, "drop", 10, .60 * C, 36, 0, 96)
    def zero(g): C, T, B, W = g.C, g.T, g.B, 405; g.line("M", W / 2, T + 6, "h", W, C / 2, "v", W / 2, B + 6, "h", 0, C / 2, "v", W / 2, T + 6, "Z")
    def sixnine(up):
        def f(g):
            C, T, B, W = g.C, g.T, g.B, 395; k = .57 * C
            if up: g.line("M", W * .86, .84 * C, "C", W * .76, T, W * .64, T + 4, W * .54, T + 4, "h", 0, .44 * C, "L", 0, .30 * C); g.line("M", W / 2, k, "h", W, (k + B) / 2 + 4, "v", W / 2, B + 8, "h", 0, (k + B) / 2 + 4, "v", W / 2, k, "Z")
            else: k = .42 * C; g.line("M", W / 2, T + 4, "h", W, (k + T) / 2, "v", W / 2, k, "h", 0, (k + T) / 2, "v", W / 2, T + 4, "Z"); g.line("M", W, .70 * C, "L", W, .52 * C, "v", W * .44, B + 6, "C", W * .3, B + 6, W * .18, .10 * C, W * .10, .18 * C)
        return f
    def eight(g):
        C, T, B, W = g.C, g.T, g.B, 395; k = .55 * C; a = 34
        g.line("M", W / 2, T + 4, "h", W - a, (T + k) / 2, "v", W / 2, k, "h", a, (T + k) / 2, "v", W / 2, T + 4, "Z"); g.line("M", W / 2, k, "h", W, (k + B) / 2, "v", W / 2, B + 8, "h", 0, (k + B) / 2, "v", W / 2, k, "Z")
    def tee(g): C, T = g.C, g.T; g.line("M", 0, T, "L", 470, T); g.line("M", 235, T, "L", 235, g.B); note(g, "drop", 452, .60 * C, 34, 0, 92)
    def eye(g): X = g.X; g.line("M", 0, X - g.B, "L", 0, g.B); note(g, "drop", 0, X + 78, 60, 0, 118)
    def gee(g): X, D, W = g.X, g.p.D, 385; g.line("M", W / 2, g.Tx, "h", W, X / 2 + 14, "v", W / 2, 74, "h", 0, X / 2 + 14, "v", W / 2, g.Tx, "Z"); g.line("M", W, g.Tx, "L", W, D * .10, "C", W, D * .62, W * .82, D + 40, W * .50, D + 40, "C", W * .34, D + 40, W * .22, D + 46, W * .12, D + 62); return "os"
    return {"g": gee, "0": zero, "1": one, "2": two, "3": three, "4": four, "5": five, "6": sixnine(True), "7": seven, "8": eight, "9": sixnine(False), "T": tee, "i": eye, "!": exclaim, "?": question}

def liquid():
    look = Look(upper="#ffffff", lower="#7fdcff", metal=.55, rim=1.1, shade=.5, back=.8, shine=1.0, sharp=18, bevel=1.5, shadow=.5, onLight=("#7cc6e6", "#075079"), light={"metal": .5})
    thin = lambda c: (112, 92) if c.islower() else (92,) if c in "#%&@*°\"“”„'’‘()[]+=<>/\\|" else (134, 112)
    s = Style(id="liquid", name="Liquid", C=718, X=540, A=752, D=-190, stem=134, bar=112, wide=1.0, cap="round", join="round", turn=("round", .5523), over=4, side=38, dotSize=1.12, look=look, symbolPen=100, soft=1.5, gap=1.2)
    def render(notes, st, c): return poured(notes, st, web=44 if c in "geabdk" else 58 if c.islower() else 34 if c in "%&@#*" else 66 if c in "45" else 92, height=st.X if c.islower() else st.C)
    s.letters = alphabetOf(render, liquidOwn(), thin); s.symbols = liquidSymbols(s); return s

def liquidSymbols(s):
    def run(*lines, w=2.9, web=1.9, more=(), k=1.0): return poured([("line", sq(o), w * U, w * U) for o in lines] + [("dot", x * U, 850 - y * U, 2 * r * U) for x, y, r in more], s, web=web * U, floor=-100, height=900, k=k)
    def hanging(x, y, r, up): return poured([("drop", x * U, 850 - y * U, r * U, 0, up * U)], s)
    def off(g): crossed(g, run(SLASH, w=2.5), 2.6, 1.0)
    def swag(cy, r, a, w, top=.62):
        """A bow that has run down to its two ends."""
        P = dense([tuple(x) for x in [] ] or beziers(sq(bowAt(12, cy, r, 90 + a, 90 - a)))[0][0]); s_ = along(P); m = np.abs(s_ / s_[-1] * 2 - 1); return traced(stroke(P, w * U / 2 * (top + (1 - top) * m ** 1.7)))
    def wifi(g, k):
        n = 4 if k == "off" else steps(k); g.add(hanging(12, 19.4, 2.5, 5.0), n < 1); g.add(swag(20.4, 9.0, 42, 4.2), n < 2); g.add(swag(20.4, 14.9, 39, 4.4), n < 3)
        if k == "off": off(g)
    def mobile(g, k):
        for i in range(4): x = 3.1 + i * 5.93; h = 2.4 + i * 4.1; g.add(hanging(x, 19.6, 2.45, h + 1.6), steps(k) <= i)
    def blue(g, k):
        g.add(run(("M", 6.6, 7.4, "L", 17.0, 16.4, "L", 12, 20.8, "L", 12, 3.4, "L", 17.0, 7.6, "L", 6.6, 16.4), w=2.7, web=1.5))
        if k == "on": [g.add(discOf(x, 12, 1.6)) for x in (3.2, 20.8)]
        if k == "off": off(g)
    def volume(g, k):
        n = steps(k); horn = runny(shut([(1.4, 8.4), (5.6, 8.4), (11.8, 2.9), (11.8, 21.1), (5.6, 15.6), (1.4, 15.6)]), 30)
        if not n: g.add(turned(horn, 1.1, 0, 0, 1.1, (12 - 6.7 * 1.1) * U, -35)); off(g); return
        g.add(horn)
        for i, (r, a) in enumerate(((4.1, 40), (7.5, 47), (11.0, 50))):
            P = dense(beziers(sq(bowAt(11.4, 12, r, a, -a)))[0][0]); m = np.linspace(0, 1, len(P)); g.add(traced(stroke(P, U * (.62 + .62 * m ** 2.2 + .30 * (1 - m) ** 6))), n <= i)
    def battery(g, k, charging=False):
        # a standing flask, its liquid with a wave on top
        n = steps(k); body = runny(joined([rect(5.4 * U, 850 - 22.6 * U, 18.6 * U, 850 - 4.0 * U)]), 62); neck = tidy(tidyPath(sq(boxAt(8.9, 1.2, 15.1, 3.5, 1.1)))); y = 22.6 - 18.6 * n / 10; h = .85 if 0 < n < 10 else 0
        water = tidyPath(sq(("M", 3, y, "C", 7.5, y - 2.6 * h, 9.6, y - 1.6 * h, 12, y, "C", 14.4, y + 1.6 * h, 16.5, y + 2.6 * h, 21, y, "L", 21, 24, "L", 3, 24, "Z")))
        if n: g.add(within(body, tidy(water)))
        if n < 10: g.add(minus(body, tidy(water)) if n else body, True)
        g.add(neck, n < 10)
        if k == "none": cut(g, run(("M", 9.4, 10.6, "L", 14.6, 16.0), ("M", 14.6, 10.6, "L", 9.4, 16.0), w=2.0, web=1))
        if charging: b = shut([(12 + (x - 12) * .80, 13.4 + (y - 12) * .80) for x, y in BOLT]); cut(g, grown(b, 1.15 * U)); g.add(runny(grown(b, .22 * U), 13))
    def bell(g, k):
        g.add(runny(joined([discOf(12, 2.9, 1.7), tidy(tidyPath(sq(("M", 12, 3.0, "C", 7.8, 3.0, 6.0, 6.0, 6.0, 9.6, "C", 6.0, 13.4, 2.0, 14.4, 2.0, 18.2, "L", 22, 18.2, "C", 22, 14.4, 18, 13.4, 18, 9.6, "C", 18, 6.0, 16.2, 3.0, 12, 3.0, "Z"))))]), 26)); g.add(hanging(12, 21.0, 1.75, 2.4))
        if k == "on": d = discOf(18.8, 5.2, 3.6); cut(g, grown(d, 1.1 * U)); g.add(d)
        if k == "off": off(g)
    def wired(g, k):
        g.add(run(("M", 12, 7.0, "L", 12, 12.6), ("M", 4.6, 17.0, "L", 4.6, 12.6, "L", 19.4, 12.6, "L", 19.4, 17.0), ("M", 12, 12.6, "L", 12, 17.0), w=2.2, web=2.0, more=())); g.add(discOf(12, 4.6, 3.3)); [g.add(discOf(x, 19.4, 2.95)) for x in (4.2, 12, 19.8)]
        g.ink = [runny(joined(g.ink), 15)]
        if k == "off": off(g)
    def mic(g, k):
        g.add(traced(stroke(dense([((12 * U, 850 - 5.0 * U), (12 * U, 850 - 10.6 * U))]), np.linspace(3.5 * U, 4.3 * U, 40)[:len(dense([((12 * U, 850 - 5.0 * U), (12 * U, 850 - 10.6 * U))]))]))); g.add(run(("M", 4.4, 11.4, "C", 4.6, 15.8, 7.6, 18.2, 12, 18.2, "C", 16.4, 18.2, 19.4, 15.8, 19.6, 11.4), ("M", 12, 18.2, "L", 12, 21.4), w=2.2, web=2.4))
        if k == "off": off(g)
    def clip(g, k):
        clasp = runny(joined([rect(7.6 * U, 850 - 6.6 * U, 16.4 * U, 850 - 2.4 * U), discOf(12, 2.6, 2.0)]), 20); body = runny(rect(3.2 * U, 850 - 22.8 * U, 20.8 * U, 850 - 3.6 * U), 48); g.add(minus(body, grown(clasp, 1.1 * U))); g.add(clasp); cut(g, joined([run(("M", 8.2, 12.2, "L", 15.6, 12.2), w=1.8), run(("M", 8.2, 16.9, "L", 12.8, 16.9), w=1.8)]))
    def arrow(p):
        def f(g, k): g.add(run(("M", *p[0], "L", *p[1], "L", *p[2]), w=3.4, web=2.4))
        return f
    def sun(g, k): g.add(discOf(12, 12, 4.9)); [g.add(poured([("drop", (12 + 9.3 * math.cos(a)) * U, 850 - (12 - 9.3 * math.sin(a)) * U, 1.45 * U, -2.5 * math.cos(a) * U, -2.5 * math.sin(a) * U)], s)) for a in (math.pi / 4 * i for i in range(8))]
    def rain(g, k): g.add(runny(joined([discOf(6.6, 11.0, 4.7), discOf(12.6, 7.4, 6.2), discOf(17.8, 11.3, 4.4), rect(6.6 * U, 850 - 15.7 * U, 17.8 * U, 850 - 9 * U)]), 14)); [g.add(hanging(x, y, 1.55, 3.0)) for x, y in ((6.8, 20.4), (12.2, 21.8), (17.6, 20.4))]
    own = {"wifi": wifi, "mobile": mobile, "bluetooth": blue, "volume": volume, "battery": battery, "charging": lambda g, k: battery(g, k, True), "bell": bell, "wired": wired, "mic": mic, "clipboard": clip, "brightness": sun, "sun": sun, "rain": rain,
           "up": arrow(((4.6, 15.6), (12, 8.2), (19.4, 15.6))), "down": arrow(((4.6, 8.4), (12, 15.8), (19.4, 8.4))), "left": arrow(((15.6, 4.6), (8.2, 12), (15.6, 19.4))), "right": arrow(((8.4, 4.6), (15.8, 12), (8.4, 19.4)))}
    base = lambda: Style(symbolPen=104, soft=1.6, gap=1.25)
    return symbolsOf(own, lambda g, n: flatly(base, n, lambda p: runny(p, 15))(g))


# ================================================================ Neon
# One glass tube of even weight, bent: where it would touch itself or another
# tube it ends in time, its loose ends are hooked.

def bent(parts, d):
    """The runs of a path joined again, their corners bent round by a tube's smallest bend."""
    out = []; ring = False
    for segs, r, a, b in parts:
        P = dense(segs, ring=r); P = P if r else evenly(P, 5)
        if r: out.append((P, True)); continue
        if a and out and not out[-1][1] and np.hypot(*(out[-1][0][-1] - P[0])) < 2:
            Q = out[-1][0]; k = min(d, along(Q)[-1] * .48, along(P)[-1] * .48); sq_, sp = along(Q), along(P); q = Q[sq_ <= sq_[-1] - k]; p = P[sp >= k]; t = np.linspace(0, 1, 24)[1:-1, None]; c = P[0]
            out[-1] = (np.vstack([q, (1 - t) ** 2 * q[-1] + 2 * t * (1 - t) * c + t * t * p[0], p]), False)
        else: out.append((P, False))
    # a closed path with corners: its last corner is bent too, and it becomes a ring
    done = []
    for P, r in out:
        if not r and len(P) > 12 and np.hypot(*(P[0] - P[-1])) < 2 and parts[0][2]:
            s_ = along(P); k = min(d, s_[-1] * .2); c = P[0]; q = P[(s_ >= k) & (s_ <= s_[-1] - k)]; t = np.linspace(0, 1, 24)[1:-1, None]; done.append((np.vstack([q, (1 - t) ** 2 * q[-1] + 2 * t * (1 - t) * c + t * t * q[0]]), True))
        else: done.append((P, r))
    return done

def opened(P, at, gap):
    """A ring cut open: `gap` of it is left out, its middle at the part `at` of the way round."""
    n = len(P); P = np.roll(P, -int(n * at), 0); Q = np.vstack([P, P[:1]]); s_ = along(Q); return Q[(s_ >= gap / 2) & (s_ <= s_[-1] - gap / 2)]

def tubes(lines, w, gap, bend=60, least=.55, dots=(), at=.0):
    """lines: (ops, width or None, where a ring is open or None, welded). The earlier ones go through, the later ones make
    way; a line welded "end" may touch at its end, one welded "all" everywhere."""
    done = []; f = nothing()
    for ops, wide, spot, *weld in lines:
        wide = wide or w; weld = weld[0] if weld else None
        for P, ring in bent(runs(ops), bend):
            if ring:
                if spot is None: parts = [np.vstack([P, P[:1]])]
                else: parts = [opened(P, spot, wide + gap)]
            else:
                P = evenly(P, 5); s_ = along(P)       # an end that comes back to its own line stops before it
                a, b = 0, len(P); far = lambda i: np.abs(s_ - s_[i]) > 2.6 * (wide + gap)
                while a < b - 4 and nearest(P[a][None], P[far(a)])[0] < wide + gap: a += 1
                while weld is None and b > a + 4 and nearest(P[b - 1][None], P[a:b][far(b - 1)[a:b]])[0] < wide + gap: b -= 1
                parts = [P[a:b]]
            for Q in parts:
                free = np.ones(len(Q), bool)
                for D, dw in done if weld != "all" else (): free &= nearest(Q, D) >= (wide + dw) / 2 + gap
                if weld == "end": s_ = along(Q); free |= s_ > s_[-1] - 2.2 * (wide + gap)
                edges = np.flatnonzero(np.diff(np.concatenate([[0], free.astype(int), [0]])))
                for a, b in zip(edges[::2], edges[1::2]):
                    piece = Q[a:b]
                    if 1 < len(piece) < len(Q) and along(piece)[-1] < least * wide: continue
                    done.append((piece, wide)); stroke(evenly(piece, 5) if len(piece) > 3 else piece, wide / 2, f)
    for x, y, r in dots: stroke(np.array([[x, y]]), r, f)
    return traced(f, .5)

def neonOwn():
    def zero(g): C, T, B, W = g.C, g.T, g.B, 372; g.line("M", W * .60, T, "C", W * .16, T + 8, 0, .72 * C, 0, C / 2, "v", W / 2, B, "h", W, C / 2, "C", W, .70 * C, W * .98, .76 * C, W * .84, .85 * C)
    def one(g): C, T, B = g.C, g.T, g.B; g.line("M", 0, .74 * C, "C", 90, .77 * C, 150, .85 * C, 176, T, "L", 176, B + 60, "C", 176, B + 10, 200, B, 262, B)
    def two(g): C, T, B, W = g.C, g.T, g.B, 360; g.line("M", 40, .64 * C, "C", -26, .74 * C, 20, T, W * .5, T, "h", W * .96, .70 * C, "C", W * .96, .48 * C, 60, .30 * C, 0, B, "L", W * .86, B, "C", W * .98, B, W * 1.02, B + 20, W * 1.02, B + 66)
    def three(g):
        C, T, B, W = g.C, g.T, g.B, 360; k = .53 * C
        g.line("M", W * .30, k, "L", W * .5, k, "h", W, (k + B) / 2, "v", W * .48, B, "C", 80, B, 0, .10 * C, 0, .24 * C); g.line("M", 16, .73 * C, "C", 0, .90 * C, 90, T, W * .48, T, "h", W * .94, .755 * C, "C", W * .94, .66 * C, W * .90, .62 * C, W * .74, k)
    def four(g): C, W = g.C, 400; k = .27 * C; x = W * .74; g.line("M", x, .56 * C, "L", x, g.B); g.line("M", x - 66, g.T, "L", 0, k + 20, "C", -14, k, 0, k, 30, k, "L", W + 26, k)
    def five(g):
        C, T, B, W = g.C, g.T, g.B, 366; k = .57 * C
        g.line("M", W * .94, T, "L", 30, T, "L", 14, .46 * C, "C", 70, k - 10, 130, k, W * .5, k, "h", W, .30 * C, "v", W * .48, B, "C", 80, B, 0, .10 * C, 0, .24 * C)
    def seven(g): C, T, W = g.C, g.T, 376; g.line("M", 0, .74 * C, "L", 0, T, "L", W, T, "C", W * .70, .64 * C, W * .42, .36 * C, W * .38, g.B)
    def eight(g):
        C, T, B, W = g.C, g.T, g.B, 372; k = .55 * C      # the lower ring whole, the upper bow welded to it on one side
        g.line("M", W / 2, k, "h", W, (k + B) / 2, "v", W / 2, B, "h", 0, (k + B) / 2, "v", W / 2, k, "Z"); g.weld("M", W * .16, .56 * C, "C", W * .04, .62 * C, W * .05, .69 * C, W * .05, .745 * C, "v", W / 2, T, "h", W * .95, .745 * C, "C", W * .95, .66 * C, W * .88, .60 * C, W * .60, k)
    def six(g): C, T, B, W = g.C, g.T, g.B, 372; k = .58 * C; g.line("M", W * .94, .80 * C, "C", W * .90, .94 * C, W * .74, T, W * .56, T, "C", W * .12, T, 0, .66 * C, 0, .32 * C, "v", W / 2, B, "h", W, (k + B) / 2, "v", W * .54, k, "C", W * .40, k, W * .30, .555 * C, W * .20, .50 * C)
    def nine(g):
        C, T, B, W = g.C, g.T, g.B, 372; q = lambda x, y: (W - x, C - y); k = .58 * C
        g.line("M", *q(W * .94, .80 * C), "C", *q(W * .90, .94 * C), *q(W * .74, T), *q(W * .56, T), "C", *q(W * .12, T), *q(0, .66 * C), *q(0, .32 * C), "v", *q(W / 2, B), "h", *q(W, (k + B) / 2), "v", *q(W * .54, k), "C", *q(W * .40, k), *q(W * .30, .555 * C), *q(W * .20, .50 * C))
    def el(g): A, B = g.p.A, g.B; g.line("M", 0, A - B, "L", 0, .22 * g.X, "C", 0, B + 10, 20, B, 92, B); return "sd"
    def eye(g): X, B = g.X, g.B; g.line("M", 0, X - B, "L", 0, .22 * g.X, "C", 0, B + 10, 20, B, 92, B); g.dotAt(0, X + (g.C - X) * .62 + 12); return "sd"
    def tee(g): X, B = g.X, g.B; g.line("M", 90, X + .17 * g.C, "L", 90, .24 * X, "C", 90, B + 6, 120, B, 226, B); g.weld("M", -34, g.Tx, "L", 226, g.Tx, how="all"); return "dd"
    def bowl(g, W, mirror=False):
        X, T, B = g.X, g.Tx, g.B; q = (lambda x: W - x) if mirror else (lambda x: x)
        if mirror: g.weld("M", 0, .36 * X, "v", W * .5, B, "h", W, X / 2, "v", W * .5, T, "h", 0, .60 * X)
        else: g.weld("M", W, .64 * X, "v", W * .5, T, "h", 0, X / 2, "v", W * .5, B, "h", W, .40 * X)
    def ay(g): X, T, B = g.X, g.Tx, g.B; W = 344; g.line("M", W, T, "L", W, .20 * X, "C", W, B + 6, W + 16, B, W + 56, B); bowl(g, W); return "od"
    def dee(g): W = 344; g.line("M", W, g.p.A - g.B, "L", W, g.B); bowl(g, W); return "os"
    def queue(g): W = 344; g.line("M", W, g.Tx, "L", W, g.p.D + g.B); bowl(g, W); return "os"
    def gee(g): W = 344; D = g.p.D; g.line("M", W, g.Tx, "L", W, D * .1, "v", W * .48, D + g.B, "C", W * .2, D + g.B, 20, D * .75, 10, D * .30); bowl(g, W); return "os"
    def bee(g): W = 344; g.line("M", 0, g.p.A - g.B, "L", 0, g.B); bowl(g, W, True); return "so"
    def pee(g): W = 344; g.line("M", 0, g.Tx, "L", 0, g.p.D + g.B); bowl(g, W, True); return "so"
    def you(g): X, B = g.X, g.B; W = 326; g.line("M", W, g.Tx, "L", W, B); g.weld("M", 0, g.Tx, "L", 0, .40 * X, "v", W * .46, B, "h", W, .42 * X); return "ss"
    def why(g): X = g.X; W = 350; x = W * .16; g.line("M", W, g.Tx, "L", W * .42, g.p.D + 90, "C", W * .36, g.p.D + g.B + 6, W * .28, g.p.D + g.B, W * .10, g.p.D + g.B); g.weld("M", 0, g.Tx, "L", W * .56, .17 * X); return "dd"
    def eff(g): A, X = g.p.A, g.X; g.line("M", 226, A - g.B, "C", 130, A - g.B, 84, A - 60, 84, A - 160, "L", 84, g.B); g.weld("M", -20, g.Tx, "L", 200, g.Tx, how="all"); return "dd"
    def are(g): X = g.X; g.line("M", 0, g.Tx, "L", 0, g.B); g.line("M", 0, .54 * X, "C", 14, g.Tx - 20, 90, g.Tx, 214, g.Tx); return "sd"
    def capD(g): C, T, B, W = g.C, g.T, g.B, 450; g.line("M", 0, T, "L", 0, B); g.weld("M", 0, B, "L", W * .42, B, "h", W, C / 2, "v", W * .42, T, "L", 0, T); return "so"
    def capP(g): C, T, W = g.C, g.T, 366; k = .42 * C; g.line("M", 0, T, "L", 0, g.B); g.weld("M", 0, k, "L", W * .48, k, "h", W, (T + k) / 2, "v", W * .48, T, "L", 0, T); return "so"
    def capR(g): C, T, W = g.C, g.T, 372; k = .44 * C; capP(g); g.line("M", W * .52, k, "L", W * 1.02, g.B); return "sd"
    def capB(g): C, T, B, W = g.C, g.T, g.B, 380; k = .53 * C; g.line("M", 0, T, "L", 0, B); g.weld("M", 0, k, "L", W * .46, k, "h", W * .90, (T + k) / 2, "v", W * .46, T, "L", 0, T); g.weld("M", W * .62, k - 20, "C", W * .86, k - 50, W, .40 * C, W, (k + B) / 2, "v", W * .48, B, "L", 0, B); return "so"
    def capQ(g): L["O"][0](g); C = g.C; g.weld("M", 330, .25 * C, "L", 500, -.02 * C, how="all"); return "oo"
    def capT(g): W = 440; g.line("M", 0, g.T, "L", W, g.T); g.line("M", W / 2, g.T, "L", W / 2, g.B); return "dd"
    def capA(g): C, T, B = g.C, g.T, g.B; W = 500; g.line("M", 0, B, "L", W / 2 - 40, T - 60, "C", W / 2 - 14, T, W / 2 + 14, T, W / 2 + 40, T - 60, "L", W, B); g.line("M", 60, .30 * C, "L", W - 60, .30 * C); return "dd"
    def capE(g): C, T, B = g.C, g.T, g.B; W = 350; g.line("M", W, T, "L", 0, T, "L", 0, B, "L", W, B); g.line("M", 0, .515 * C, "L", W * .84, .515 * C)
    def capF(g): C, T, B = g.C, g.T, g.B; W = 340; g.line("M", W, T, "L", 0, T, "L", 0, B); g.line("M", 0, .5 * C, "L", W * .84, .5 * C)
    def capL(g): g.line("M", 0, g.T, "L", 0, g.B, "L", 320, g.B)
    def capZ(g): W = 420; g.line("M", 0, g.T, "L", W, g.T, "L", 0, g.B, "L", W, g.B)
    def zed(g): W = 320; g.line("M", 0, g.Tx, "L", W, g.Tx, "L", 0, g.B, "L", W, g.B)
    def capM(g): W = 540; g.line("M", 0, g.B, "L", 0, g.T, "L", W / 2, .24 * g.C, "L", W, g.T, "L", W, g.B)
    def capN(g): W = 440; g.line("M", 0, g.B, "L", 0, g.T, "L", W, g.B, "L", W, g.T)
    def capS(g): C, T, B, W = g.C, g.T, g.B, 380; g.line("M", W * .96, .74 * C, "C", W * .94, .92 * C, W * .76, T, W * .5, T, "h", W * .03, .74 * C, "C", W * .03, .56 * C, W, .50 * C, W, .265 * C, "v", W * .49, B, "C", W * .2, B, 0, .10 * C, 0, .27 * C)
    return {"0": zero, "1": one, "2": two, "3": three, "4": four, "5": five, "6": six, "7": seven, "8": eight, "9": nine, "l": el, "i": eye, "t": tee, "a": ay, "d": dee, "q": queue, "g": gee, "b": bee, "p": pee, "u": you, "y": why, "f": eff, "r": are, "D": capD, "P": capP, "R": capR, "B": capB, "T": capT, "Q": capQ, "A": capA, "E": capE, "F": capF, "L": capL, "Z": capZ, "z": zed, "M": capM, "N": capN, "S": capS}

# The symbols as single lines, in squares of 24. A line, or a pair: the line
# and how many pens it is thick. "box", "ring" and "dot" are short ways.
WIRES = {
    "bluetooth": [("M", 6.6, 7.4, "L", 17.2, 16.6, "L", 12, 21.0, "L", 12, 3.0, "L", 17.2, 7.4, "L", 6.6, 16.6)],
    "wired": [("M", 14.6, 3.6, "L", 16.6, 3.6, "L", 16.6, 8.4, "L", 21.0, 8.4, "L", 21.0, 20.4, "L", 3.0, 20.4, "L", 3.0, 8.4, "L", 7.4, 8.4, "L", 7.4, 3.6, "L", 9.8, 3.6), ("M", 8.0, 13.2, "L", 8.0, 16.2), ("M", 12, 13.2, "L", 12, 16.2), ("M", 16.0, 13.2, "L", 16.0, 16.2)],
    "hotspot": [("dot", 12, 12, 1.9), ("bow", 12, 12, 5.6, 130, 230), ("bow", 12, 12, 5.6, -50, 50), ("bow", 12, 12, 9.8, 130, 230), ("bow", 12, 12, 9.8, -50, 50)],
    "flight": [("M", 10.0, 20.8, "L", 6.6, 20.8, "L", 6.6, 19.4, "L", 9.6, 17.0, "L", 9.6, 14.0, "L", 2.4, 15.6, "L", 2.4, 13.4, "L", 9.6, 8.8, "L", 9.6, 5.2, "C", 9.6, 1.8, 14.4, 1.8, 14.4, 5.2, "L", 14.4, 8.8, "L", 21.6, 13.4, "L", 21.6, 15.6, "L", 14.4, 14.0, "L", 14.4, 17.0, "L", 17.4, 19.4, "L", 17.4, 20.8, "L", 14.0, 20.8)],
    "vpn": [("ring", 7.0, 12, 4.4, None), ("M", 21.8, 15.6, "L", 21.8, 12, "L", 11.4, 12, "all"), ("M", 17.0, 15.2, "L", 17.0, 12, "all")],
    "mic": [("M", 12, 13.8, "h", 8.4, 10.2, "L", 8.4, 6.2, "v", 12, 2.6, "h", 15.6, 6.2, "L", 15.6, 10.2, "v", 12, 13.8, "Z", "none"), ("M", 4.2, 11.0, "C", 4.2, 15.6, 7.6, 18.0, 12, 18.0, "C", 16.4, 18.0, 19.8, 15.6, 19.8, 11.0, "all"), ("M", 12, 21.6, "L", 12, 18.0, "all")],
    "headphones": [("M", 3.4, 13.8, "L", 3.4, 11.8, "v", 12, 3.0, "h", 20.6, 11.8, "L", 20.6, 13.8), ("box", 3.4, 13.8, 7.8, 21.0, 1.9, None), ("box", 16.2, 13.8, 20.6, 21.0, 1.9, None)],
    "clipboard": [("M", 8.4, 4.6, "L", 8.4, 2.6, "L", 15.6, 2.6, "L", 15.6, 6.4, "L", 8.4, 6.4, "L", 8.4, 4.6, "Z"), ("M", 8.4, 4.6, "L", 4.0, 4.6, "L", 4.0, 21.4, "L", 20.0, 21.4, "L", 20.0, 4.6, "L", 15.6, 4.6), ("M", 8.4, 11.6, "L", 15.6, 11.6), ("M", 8.4, 16.4, "L", 12.8, 16.4)],
    "drive": [("M", 12.4, 9.6, "L", 18.4, 9.6, "L", 18.4, 21.6, "L", 5.6, 21.6, "L", 5.6, 9.6, "Z"), ("M", 8.4, 9.6, "L", 8.4, 2.8, "L", 15.6, 2.8, "L", 15.6, 9.6, "all")],
    "note": [("ring", 6.2, 18.2, 2.7, None), ("ring", 17.0, 16.2, 2.7, None), ("M", 8.9, 18.2, "L", 8.9, 5.6, "L", 19.7, 3.2, "L", 19.7, 16.2, "all")],
    "play": [("M", 6.0, 9.0, "L", 6.0, 3.4, "L", 20.8, 12, "L", 6.0, 20.6, "Z")],
    "pause": [("M", 7.4, 4.4, "L", 7.4, 19.6, 1.6), ("M", 16.6, 4.4, "L", 16.6, 19.6, 1.6)],
    "phone": [("box", 5.6, 2.4, 18.4, 21.6, 3.0), ("M", 10.8, 17.6, "L", 13.2, 17.6)],
    "printer": [("M", 7.0, 7.6, "L", 7.0, 2.8, "L", 17.0, 2.8, "L", 17.0, 7.6), ("M", 6.4, 17.2, "L", 2.6, 17.2, "L", 2.6, 9.0, "L", 21.4, 9.0, "L", 21.4, 17.2, "L", 17.6, 17.2), ("M", 14, 14.2, "L", 17.0, 14.2, "L", 17.0, 21.4, "L", 7.0, 21.4, "L", 7.0, 14.2, "Z", "none")],
    "update": [("M", 12, 3.0, "L", 12, 14.6), ("M", 6.8, 10.0, "L", 12, 15.2, "L", 17.2, 10.0), ("M", 3.4, 15.6, "L", 3.4, 20.6, "L", 20.6, 20.6, "L", 20.6, 15.6)],
    "keyboard": [("box", 2.0, 5.4, 22.0, 18.6, 3.2), ("dot", 7.0, 9.9, 1.05), ("dot", 10.4, 9.9, 1.05), ("dot", 13.8, 9.9, 1.05), ("dot", 17.2, 9.9, 1.05), ("M", 8.6, 14.2, "L", 15.4, 14.2)],
    "up": [("M", 4.4, 15.8, "L", 12, 8.2, "L", 19.6, 15.8, 1.25)], "down": [("M", 4.4, 8.2, "L", 12, 15.8, "L", 19.6, 8.2, 1.25)], "left": [("M", 15.8, 4.4, "L", 8.2, 12, "L", 15.8, 19.6, 1.25)], "right": [("M", 8.2, 4.4, "L", 15.8, 12, "L", 8.2, 19.6, 1.25)],
    "camera": [("box", 2.2, 6.0, 15.0, 18.0, 3.2), ("M", 17.9, 10.2, "L", 21.9, 7.4, "L", 21.9, 16.6, "L", 17.9, 13.8, "Z", "none")],
    "lock": [("box", 4.4, 10.4, 19.6, 21.6, 3.0, None), ("M", 7.6, 10.4, "L", 7.6, 7.0, "v", 12, 2.6, "h", 16.4, 7.0, "L", 16.4, 10.4, "all"), ("M", 12, 15.2, "L", 12, 17.0)],
    "touchpad": [("box", 2.4, 4.0, 21.6, 20.0, 3.2, None), ("M", 2.4, 14.6, "L", 21.6, 14.6, "all"), ("M", 12, 14.6, "L", 12, 20.0, "all")],
    "shield": [("M", 8.4, 3.9, "L", 12, 2.4, "L", 20.2, 5.4, "L", 20.2, 11.4, "C", 20.2, 16.6, 16.8, 20.2, 12, 21.8, "C", 7.2, 20.2, 3.8, 16.6, 3.8, 11.4, "L", 3.8, 5.4, "Z"), ("M", 8.2, 11.6, "L", 11.0, 14.6, "L", 16.0, 8.8)],
    "power": [("bow", 12, 13, 8.4, 130, 410), ("M", 12, 2.6, "L", 12, 11.6)],
    "restart": [("bow", 12, 13, 8.4, 86, 372), ("M", 11.6, 1.7, "L", 15.2, 4.8, "L", 11.6, 8.2, "all")],
    "leave": [("M", 11.0, 2.8, "L", 6.4, 2.8, "h", 3.2, 6.0, "L", 3.2, 18.0, "v", 6.4, 21.2, "L", 11.0, 21.2), ("M", 9.2, 12, "L", 20.8, 12, "all"), ("M", 16.0, 7.2, "L", 20.8, 12, "L", 16.0, 16.8, "all")],
    "user": [("ring", 12, 7.4, 4.8, None), ("M", 3.0, 21.2, "C", 3.0, 16.6, 7.0, 14.9, 12, 14.9, "C", 17.0, 14.9, 21.0, 16.6, 21.0, 21.2)],
    "sleep": [("moon",)],
    "hibernate": [("M", 12, 1.8, "L", 12, 22.2, "all"), ("M", 3.2, 6.9, "L", 20.8, 17.1, "all"), ("M", 20.8, 6.9, "L", 3.2, 17.1, "all"), ("M", 8.6, 2.6, "L", 12, 6.0, "L", 15.4, 2.6, "all"), ("M", 8.6, 21.4, "L", 12, 18.0, "L", 15.4, 21.4, "all")],
    "info": [("ring", 12, 12, 9.4, 60), ("M", 12, 11.6, "L", 12, 16.8), ("dot", 12, 7.2, 1.3)],
    "warning": [("M", 9.0, 7.4, "L", 12, 2.4, "L", 22.4, 20.6, "L", 1.6, 20.6, "Z"), ("M", 12, 9.2, "L", 12, 13.0), ("dot", 12, 16.8, 1.25)],
    "cloud": [("cloud", 0, 0, 1.0)],
    "sun-cloud": [("cloud", 1.8, 3.4, .80), ("bow", 9.4, 8.8, 3.1, 0, 215)] + [("M", 9.4 + 6.4 * math.cos(math.radians(a)), 8.8 - 6.4 * math.sin(math.radians(a)), "L", 9.4 + 6.9 * math.cos(math.radians(a)), 8.8 - 6.9 * math.sin(math.radians(a))) for a in (35, 85, 135, 185)],
    "rain": [("cloud", 0, -3.8, .90), ("M", 7.6, 18.4, "L", 6.6, 21.4), ("M", 12.6, 18.4, "L", 11.6, 21.4), ("M", 17.6, 18.4, "L", 16.6, 21.4)],
    "snow": [("cloud", 0, -3.8, .90), ("dot", 6.8, 19.2, 1.35), ("dot", 12, 21.2, 1.35), ("dot", 17.2, 19.2, 1.35)],
    "storm": [("M", 13.2, 11.2, "L", 8.8, 17.0, "L", 13.2, 17.0, "L", 10.2, 22.2), ("cloud", 0, -3.8, .90)],
    "fog": [("M", 5.4, 5.0, "L", 19.4, 5.0), ("M", 2.8, 9.7, "L", 15.0, 9.7), ("M", 8.6, 14.4, "L", 21.2, 14.4), ("M", 4.8, 19.1, "L", 17.0, 19.1)],
    "calendar": [("M", 11.4, 4.8, "L", 21.0, 4.8, "L", 21.0, 21.4, "L", 3.0, 21.4, "L", 3.0, 4.8, "Z", "none"), ("M", 8.0, 2.6, "L", 8.0, 6.4, "all"), ("M", 16.0, 2.6, "L", 16.0, 6.4, "all"), ("M", 3.0, 10.6, "L", 21.0, 10.6, "all"), ("dot", 8.2, 16.0, 1.35), ("dot", 12.6, 16.0, 1.35)],
    "search": [("ring", 10.2, 10.2, 7.0, 60), ("M", 21.4, 21.4, "L", 15.2, 15.2, "all")],
    "settings": [("gear",), ("ring", 12, 12, 2.7, None)],
    "mail": [("M", 2.6, 6.2, "L", 12, 13.6, "L", 21.4, 6.2), ("box", 2.2, 4.6, 21.8, 19.4, 3.0)],
    "night": [("moon",)], "moon": [("moon",)],
    "sun": [("ring", 12, 12, 4.3, 60)] + [("M", 12 + 8.2 * math.cos(math.radians(a)), 12 + 8.2 * math.sin(math.radians(a)), "L", 12 + 9.8 * math.cos(math.radians(a)), 12 + 9.8 * math.sin(math.radians(a))) for a in range(0, 360, 45)],
    "bell": [("M", 9.2, 18.0, "L", 2.8, 18.0, "C", 5.4, 15.6, 5.4, 12.6, 5.4, 9.4, "C", 5.4, 5.2, 8.0, 2.8, 12, 2.8, "C", 16.0, 2.8, 18.6, 5.2, 18.6, 9.4, "C", 18.6, 12.6, 18.6, 15.6, 21.2, 18.0, "L", 12.2, 18.0), ("M", 10.4, 21.6, "L", 13.6, 21.6)],
}
WIRES["brightness"] = WIRES["sun"]
def cloudAt(x, y, k):
    q = lambda a, b: (12 + (a - 12) * k + x, 12 + (b - 12) * k + y)
    return ["M", *q(9.4, 19.2), "L", *q(6.4, 19.2), "C", *q(.8, 19.2), *q(.8, 11.4), *q(6.0, 11.0), "C", *q(7.0, 2.8), *q(17.4, 3.4), *q(18.0, 10.2), "C", *q(23.2, 10.8), *q(23.0, 19.2), *q(17.4, 19.2), "L", *q(12.4, 19.2)]
MOON = ["M", 19.8, 14.2, "C", 13.6, 16.6, 7.8, 10.8, 10.2, 3.6, "C", 1.0, 6.4, 1.4, 20.4, 12.0, 20.8, "C", 16.0, 20.8, 18.6, 18.4, 19.8, 14.2, "Z"]
GEAR = []
for i_ in range(8):          # eight teeth, their sides leaning
    for a_, r_ in ((-14, 7.2), (-9, 9.7), (9, 9.7), (14, 7.2)): t_ = math.radians(i_ * 45 + a_ + 22.5); GEAR += ["L" if GEAR else "M", 12 + r_ * math.cos(t_), 12 - r_ * math.sin(t_)]
GEAR += ["Z"]
def wires(name):
    """A symbol's lines as (ops in squares, pens or None, where a ring is open or None, how it is welded) and its dots."""
    lines, dots = [], []
    for w in WIRES[name]:
        k = w[0]
        if k == "dot": dots.append(w[1:])
        elif k == "box": lines.append((boxAt(*w[1:6]), None, None if len(w) > 6 else 0.0, None))
        elif k == "ring": lines.append((ringAt(*w[1:4], w[4] or 0), None, None if w[4] is None else 0.0, None))
        elif k == "bow": lines.append((bowAt(*w[1:]), None, None, None))
        elif k == "cloud": lines.append((cloudAt(*w[1:]), None, None, None))
        elif k == "moon": lines.append((MOON, None, None, None))
        elif k == "gear": lines.append((GEAR, None, None, None))
        else:
            thick = weld = None; spot = 0.0; w = list(w)
            if w[-1] in ("all", "end"): weld = w.pop()
            elif w[-1] == "none": w.pop(); spot = None
            if not isinstance(w[-1], str) and sum(not isinstance(v, str) for v in w) % 2: thick = w.pop()
            lines.append((w, thick, spot, weld))
    return lines, dots

def neon():
    CYAN = ("#9ff0ff", "#0fa4f2")
    look = Look(upper="#ffd3e6", lower="#ff3f97", many=pairs(CYAN), glow=.75, rim=.9, shade=.32, back=.7, shine=.8, sharp=10, bevel=1.1, shadow=.35, faint=.26, onLight=("#ff4d9f", "#c4105f"), light={"glow": .22, "shadow": .3})
    s = Style(id="neon", name="Neon", C=720, X=534, A=752, D=-190, stem=92, bar=92, wide=.92, cap="round", join="round", turn=("round", .5523), over=0, side=52, dotSize=1.22, a="single", look=look, symbolPen=92)
    small = lambda c: (84,) if c.islower() else (92,)
    def render(notes, st, c):
        w = 84 if c.islower() else 92; lines, dots = [], []; shapes = []
        for n in notes:
            if n[0] == "line": lines.append((n[1], min(n[2], w), .06 if c not in "oOQ" else .12, n[4] if len(n) > 4 else "all" if c in "+#*&%@" else None))
            elif n[0] == "dot": dots.append((n[1], n[2], n[3] / 2))
            else: shapes.append(n[1])
        out = tubes(lines, w, 44, bend=92, dots=dots); return joined([out] + shapes) if shapes else out
    s.letters = alphabetOf(render, neonOwn(), small); s.symbols = neonSymbols(); return s

def neonSymbols():
    W, G = 2.15, 1.05
    def lit(lines, dots=(), w=W, bend=1.9): return tubes([(sq(l[0]), (l[1] or 1) * w * U, *l[2:]) for l in lines], w * U, G * U, bend=bend * U, dots=[(x * U, 850 - y * U, r * U) for x, y, r in dots])
    def one(*ops, w=W): return lit([(list(ops), None, None)], w=w)
    def off(g): crossed(g, one(*SLASH), W, 1.0)
    def wired(n): return lambda g, k=None: g.add(lit(*wires(n)))
    def withOff(n):
        def f(g, k):
            g.add(lit(*wires(n)))
            if k == "off": off(g)
            if k == "on" and n == "bluetooth": [g.add(discOf(x, 12, 1.35)) for x in (3.0, 21.0)]
            if k == "on" and n == "bell": d = discOf(19.2, 5.0, 2.9); cut(g, grown(d, 1.2 * U)); g.add(d)
        return f
    def wifi(g, k):
        n = 4 if k == "off" else steps(k); g.add(discOf(12, 19.6, 1.75), n < 1); g.add(one(*bowAt(12, 19.8, 6.9, 142, 38)), n < 2); g.add(one(*bowAt(12, 19.8, 13.0, 137, 43)), n < 3)
        if k == "off": off(g)
    def mobile(g, k):
        for i in range(4): x = 3.0 + i * 6.0; g.add(one("M", x, 20.4, "L", x, 16.4 - i * 4.1, w=2.5), steps(k) <= i)
    def volume(g, k):
        n = steps(k); horn = ("M", 6.4, 8.6, "L", 11.6, 4.2, "L", 11.6, 19.8, "L", 6.4, 15.4, "L", 2.4, 15.4, "L", 2.4, 8.6, "Z"); c = lit([(list(horn), None, .0)], bend=1.6)
        if not n: g.add(turned(c, 1, 0, 0, 1, 5 * U, 0)); off(g); return
        g.add(c)
        for i, (x, r, a) in enumerate(((11.6, 3.5, 42), (11.6, 6.9, 47), (11.6, 10.3, 50))): g.add(one(*bowAt(x, 12, r + .3, -a, a), w=2.0), n <= i)
    def battery(g, k, charging=False):
        n = steps(k); case = lit([(boxAt(2.0, 6.0, 19.8, 18.0, 3.4), None, .0)]); g.add(case); g.add(one("M", 22.4, 10.8, "L", 22.4, 13.2, w=2.0))
        if k == "none": g.add(joined([one("M", 8.7, 9.8, "L", 13.1, 14.2, w=1.9), one("M", 13.1, 9.8, "L", 8.7, 14.2, w=1.9)])); return
        if charging:
            b = lit([(["M", 12.6, 3.0, "L", 8.0, 12.4, "L", 13.8, 12.4, "L", 9.2, 21.4], None, None)], w=2.2, bend=1.2); air = grown(b, 1.15 * U); g.ink = [minus(joined(g.ink), air)]
        else: air = None
        a, e = 6.0, 15.8; bar = one("M", a, 12, "L", e, 12, w=4.6); y = left(a - 2.3 + (e - a + 4.6) * n / 10); full = within(bar, y) if 0 < n < 10 else bar
        rest = minus(bar, y) if 0 < n < 10 else bar
        if n: g.add(minus(full, air) if air else full)
        if n < 10: g.add(minus(rest, air) if air else rest, True)
        if charging: g.add(b)
    own = {"wifi": wifi, "mobile": mobile, "volume": volume, "battery": battery, "charging": lambda g, k: battery(g, k, True), "bluetooth": withOff("bluetooth"), "bell": withOff("bell"), "wired": withOff("wired"), "mic": withOff("mic")}
    return symbolsOf(own, lambda g, n: g.add(lit(*wires(n))))


# ================================================================ boxes that Deco and Fable share
# Each gives them its own corners by `box(x0, y0, x1, y1)`.

def framed(box, gap=1.15, cap="butt"):
    def pen(*ops, w=1.5, c=None): p = tidyPath(sq(ops)); p.stroke(w * U, CAPS[c or cap], JOINS["miter"], 6); return tidy(p)
    def off(g): crossed(g, pen(*SLASH, w=2.2), 2.2, 1.1)
    def calendar(g, k):
        g.add(minus(box(2.6, 3.8, 21.4, 22.2), joined([pen("M", 0, 9.8, "L", 24, 9.8, w=1.2)] + [shut([(x, y), (x + 2.4, y), (x + 2.4, y + 2.2), (x, y + 2.2)]) for x, y in ((6.2, 12.6), (10.8, 12.6), (15.4, 12.6), (6.2, 16.6), (10.8, 16.6))])))
        for x in (8.0, 16.0): cut(g, pen("M", x, 0, "L", x, 6.4, w=1.8 + 2 * gap)); g.add(pen("M", x, 1.4, "L", x, 6.2, w=1.8))
    def keyboard(g, k): g.add(minus(box(1.4, 4.8, 22.6, 19.2), joined([shut([(x, 8.4), (x + 2.2, 8.4), (x + 2.2, 10.6), (x, 10.6)]) for x in (5.0, 8.93, 12.87, 16.8)] + [pen("M", 7.0, 14.6, "L", 17.0, 14.6, w=1.8)])))
    def mail(g, k): g.add(minus(box(1.4, 4.0, 22.6, 20.0), pen("M", 0, 5.4, "L", 12, 13.8, "L", 24, 5.4, w=1.4)))
    def phone(g, k): g.add(minus(box(5.2, 1.4, 18.8, 22.6), joined([pen("M", 10.0, 4.8, "L", 14.0, 4.8), pen("M", 3, 18.6, "L", 21, 18.6, w=1.2)])))
    def touchpad(g, k): g.add(minus(box(1.8, 3.4, 22.2, 20.6), joined([pen("M", 0, 14.8, "L", 24, 14.8, w=1.3), pen("M", 12, 14.8, "L", 12, 24, w=1.3)])))
    def printer(g, k): g.add(tidy(shut([(6.4, 1.8), (17.6, 1.8), (17.6, 5.8), (6.4, 5.8)]))); p = shut([(6.4, 14.2), (17.6, 14.2), (17.6, 22.2), (6.4, 22.2)]); g.add(minus(box(1.8, 5.8 + gap, 22.2, 18.6), grown(p, gap * U))); g.add(p)
    def drive(g, k): g.add(box(4.8, 8.6, 19.2, 22.4)); g.add(minus(tidy(shut([(7.4, 1.6), (16.6, 1.6), (16.6, 7.4), (7.4, 7.4)])), joined([shut([(x, 3.6), (x + 1.8, 3.6), (x + 1.8, 5.4), (x, 5.4)]) for x in (9.3, 12.9)])))
    def camera(g, k): g.add(box(1.4, 5.2, 15.8, 18.8)); g.add(shut([(17.0, 10.4), (22.8, 6.2), (22.8, 17.8), (17.0, 13.6)]))
    def update(g, k): g.add(minus(box(1.8, 1.8, 22.2, 22.2), joined([pen("M", 12, 5.8, "L", 12, 16.2, w=2.4), pen("M", 7.0, 11.8, "L", 12, 16.8, "L", 17.0, 11.8, w=2.4)])))
    def pause(g, k): [g.add(shut([(x, 3.4), (x + 5.4, 3.4), (x + 5.4, 20.6), (x, 20.6)])) for x in (4.6, 14.0)]
    return {"calendar": calendar, "keyboard": keyboard, "mail": mail, "phone": phone, "touchpad": touchpad, "printer": printer, "drive": drive, "camera": camera, "update": update, "pause": pause}, pen, off


# ================================================================ Deco
# One heavy, solid part and beside it two fine parallel lines; bowls that are
# straight on the inside; a high waist; steps.

FINE, AIR = 45, 32
def deco():
    look = Look(upper="#fff0b8", lower="#d99a2b", metal=.55, rim=1.0, shade=.6, back=.45, shine=.7, sharp=22, bevel=.95, shadow=.6, onLight=("#c98a1e", "#5e3a06"),
                many=pairs(("#a8f5d3", "#12a878"), **{n: ("#fff0b8", "#d99a2b") for n in ("battery", "charging", "bell", "sun", "brightness", "lock", "warning", "up", "down", "left", "right")}))
    s = Style(id="deco", name="Deco", C=720, X=512, A=766, D=-196, stem=98, bar=82, cap="butt", join="miter", turn=("round", .5523), over=0, side=40, dot="diamond", dotSize=1.28, look=look, symbolPen=92)
    s.letters = decoLetters(); s.symbols = decoSymbols(); return s

def decoLetters():
    out = {}
    class Cutter:
        """Draws the heavy parts and the pairs of fine lines of one letter."""
        def __init__(self, g, heavy, fine=FINE, air=AIR): self.g = g; self.heavy = heavy; self.f = fine; self.a = air; self.t = 2 * fine + air; self.q = self.t / 2
        def band(self, *ops, wide=None): return self.g.stroked(self.g.path(*ops), wide or self.t, None, "butt", "miter")
        def two(self, *ops, less=None, only=None):
            s = minus(self.band(*ops), self.band(*ops, wide=self.a))
            if less is not None: s = minus(s, less)
            if only is not None: s = within(s, only)
            self.g.add(s); return s
        def slab(self, x0, y0, x1, y1): self.g.add(rect(x0, y0, x1, y1))
        def side(self, *ops, upto=None, beyond=None, shut=False):
            """The part of a round shape on one side of an upright line, solid."""
            p = self.g.path(*ops); whole = plus(self.g.stroked(p, self.t, None, "butt", "miter"), tidy(self.g.path(*ops, "Z") if shut else Path(p))); self.g.add(within(whole, rect(-900, -900, upto, 1500) if upto is not None else rect(beyond, -900, 2500, 1500)))
        def lean(self, x0, x1, y0=0, y1=None, wide=None): w = wide or self.heavy; y1 = self.g.C if y1 is None else y1; return poly([(x0, y0), (x0 + w, y0), (x1 + w, y1), (x1, y1)])
        def leanTwo(self, x0, x1, y0=0, y1=None, less=None):
            y1 = self.g.C if y1 is None else y1; k = math.hypot(1, (x1 - x0) / (y1 - y0)); f, a = self.f * k, self.a * k
            for d in (0, f + a):
                s = poly([(x0 + d, y0), (x0 + d + f, y0), (x1 + d + f, y1), (x1 + d, y1)]); s = minus(s, less) if less is not None else s
                if len(list(s.segments)): self.g.add(s)
            return poly([(x0, y0), (x0 + 2 * f + a, y0), (x1 + 2 * f + a, y1), (x1, y1)])
    def drawn(chars, heavy, fine=FINE, air=AIR):
        def keep(fn):
            def one(g, c): sides = fn(Cutter(g, heavy, fine, air), c); g.ink = [joined(g.ink)]; return sides
            for c in chars: out[c] = lambda g, c=c: one(g, c)
            return fn
        return keep

    @drawn("0123456789", 178)
    def digit(k, c):
        g = k.g; C = g.C; q = k.q; T, B = C - q, q; W = 470; m = W / 2; l, r_ = q, W - q; S = k.heavy
        flip = lambda s: turned(s, -1, 0, 0, -1, W, C)
        if c == "0": o = ("M", m, T, "h", r_, C / 2, "v", m, B, "h", l, C / 2, "v", m, T, "Z"); k.two(*o); k.side(*o, upto=S)
        elif c == "1": k.slab(168, 0, 168 + S, C); k.slab(0, C - k.f, 170, C); k.slab(62, C - k.t, 170, C - k.t + k.f)
        elif c == "2": k.slab(0, 0, W, 142); k.two("M", l, .67 * C, "v", m, T, "h", r_, .69 * C, "C", r_, .50 * C, 190, .38 * C, 92, 90, only=rect(-50, 100, 900, 900))
        elif c == "3":
            w = .57 * C; k.two("M", l, .79 * C, "v", m, T, "h", r_ - 14, (T + w) / 2, "v", m, w, "L", 150, w); o = ("M", 150, w, "L", m, w, "h", r_, (w + B) / 2, "v", m, B, "h", l, .235 * C); k.two(*o); k.side(*o, shut=True, beyond=W - S)
        elif c == "4": x = 262; w = .25 * C; k.two("M", x + 90, C + 40, "L", 66, w, "L", W + 18, w, only=rect(-50, 0, 900, C)); k.slab(x, 0, x + S, C)
        elif c == "5": w = .585 * C; k.two("M", W - 26, T, "L", 66, T, "L", 66, w, "L", m, w, "h", r_, (w + B) / 2, "v", m, B, "h", l, .225 * C); k.side("M", 66, w, "L", m, w, "h", r_, (w + B) / 2, "v", m, B, "h", l, .225 * C, shut=True, beyond=W - S)
        elif c in "69":
            w = .61 * C; g.ink = []; k.two("M", r_ - 4, .775 * C, "v", m + 6, T, "h", l, C / 2, "L", l, C / 2 - 20); k.two("M", m, w, "h", r_, (w + B) / 2, "v", m, B, "h", l, (w + B) / 2, "v", m, w, "Z"); k.side("M", m, T, "h", r_, C / 2, "v", m, B, "h", l, C / 2, "v", m, T, shut=True, upto=S)
            if c == "9": g.ink = [flip(joined(g.ink))]
        elif c == "7": k.two("M", 0, T, "L", W, T); g.add(k.lean(92, W - S, 0, C - k.t + 8))
        elif c == "8":
            w = .575 * C; a = 22; u = ("M", m, T, "h", r_ - a, (T + w) / 2, "v", m, w, "h", l + a, (T + w) / 2, "v", m, T, "Z"); d = ("M", m, w, "h", r_, (w + B) / 2, "v", m, B, "h", l, (w + B) / 2, "v", m, w, "Z")
            k.two(*u); k.two(*d); k.side(*d, upto=S); k.side(*u, beyond=W - S + 6)
        return "oo"

    @drawn("ABCDEFGHIJKLMNOPQRSTUVWXYZ", 166)
    def capital(k, c):
        g = k.g; C = g.C; q = k.q; T, B = C - q, q; S = k.heavy; w = .60 * C; full = rect(-300, 0, 1500, C)
        def vee(x): g.add(k.lean(x + 196, x, wide=S)); k.leanTwo(x + 214, x + 438)
        if c == "A":
            W = 610; leg = k.lean(W - S, 222); g.add(leg); k.leanTwo(0, 222 - 4); f_ = k.f * 1.05
            bar = joined([rect(0, .19 * C, W - 100, .19 * C + k.f), rect(0, .19 * C + k.f + k.a, W - 100, .19 * C + k.t)]); g.add(within(bar, poly([(f_ + k.a, 0), (W - S + 40, 0), (262, C), (222 + f_, C)]))); return "dd"
        if c == "B": k.two("M", 80, T, "L", 210, T, "h", 372, (T + w) / 2, "v", 210, w, "L", 80, w); k.two("M", 80, w, "L", 236, w, "h", 430, (w + B) / 2, "v", 236, B, "L", 80, B); k.slab(0, 0, S, C); return "so"
        if c in "CG":
            W = 590; o = ["M", W - q - 6, .73 * C, "v", W * .52, T, "h", q, C / 2, "v", W * .52, B, "h", W - q - 6, .27 * C]
            k.side(*o, shut=True, upto=S + 6); o += ["L", W - q - 6, .44 * C, "L", W * .56, .44 * C] if c == "G" else []; k.two(*o); return "oo" if c == "C" else "os"
        if c == "D": W = 580; k.two("M", 80, T, "L", 250, T, "h", W - q, C / 2, "v", 250, B, "L", 80, B); k.slab(0, 0, S, C); return "so"
        if c in "EF":
            for y, x in ((T, 430), (w, 380)) + (((B, 446),) if c == "E" else ()): k.two("M", 80, y, "L", x, y)
            k.slab(0, 0, S, C); return "sd"
        if c == "H": W = 570; k.two("M", W - q, 0, "L", W - q, C); k.two("M", 80, w, "L", W - k.t + 6, w); k.slab(0, 0, S, C); return "ss"
        if c == "I": k.slab(0, 0, S, C); return "ss"
        if c == "J": W = 400; k.two("M", W - q, C, "L", W - q, .30 * C, "v", W * .47, B, "h", q, .27 * C); k.side("M", W - q, C, "L", W - q, .30 * C, "v", W * .47, B, "h", q, .27 * C, shut=True, beyond=W - S); k.slab(W - S, .30 * C, W, C); return "ds"
        if c == "K":
            arm = poly([(S - 10, .30 * C), (S - 10, .30 * C + 178), (372, C), (512, C), (S - 10, .30 * C)]); a0 = k.leanTwo(S - 190, 380); k.leanTwo(390, 214, 0, .60 * C, less=joined([a0, poly([(-200, 0), (S - 190, 0), (380, C), (-200, C)])])); g.ink = [within(joined(g.ink), rect(S - 8, 0, 900, C))]; k.slab(0, 0, S, C); return "sd"
        if c == "L": k.two("M", 80, B, "L", 410, B); k.slab(0, 0, S, C); return "sd"
        if c in "VMW":
            vee(0)
            if c != "V":
                x = 424; vee(x); g.ink = [joined(g.ink)]
                if c == "M": g.ink = [turned(g.ink[0], -1, 0, 0, -1, 980, C)]
            return "dd"
        if c == "N": W = 560; k.two("M", q, 0, "L", q, C); k.two("M", W - q, 0, "L", W - q, C); g.add(k.lean(W - S, 0)); return "ss"
        if c in "OQ":
            W = 650; o = ("M", W / 2, T, "h", W - q, C / 2, "v", W / 2, B, "h", q, C / 2, "v", W / 2, T, "Z"); k.two(*o); k.side(*o, upto=S + 26)
            if c == "Q": tail = k.lean(480, 330, -92, 190, wide=150); cut(g, grown(tail, 26)); g.add(tail)
            return "oo"
        if c in "PR":
            v = .46 * C; W = 450; k.two("M", 80, T, "L", 240, T, "h", W - q, (T + v) / 2, "v", 240, v, "L", 80, v)
            if c == "R": k.leanTwo(W - 82, 190, 0, v - q + 8)
            k.slab(0, 0, S, C); return "so" if c == "P" else "sd"
        if c == "S": serpent(k, 430, C); return "oo"
        if c == "T": W = 520; k.two("M", 0, T, "L", W, T); k.slab(W / 2 - S / 2, 0, W / 2 + S / 2, C - k.t + 6); return "dd"
        if c == "U": W = 560; o = ("M", q, C, "L", q, .35 * C, "v", W / 2, B, "h", W - q, .35 * C, "L", W - q, C); k.two(*o); k.side(*o, shut=True, upto=S); return "ss"
        if c == "X": W = 570; g.add(k.lean(W - S, 0)); k.leanTwo(0, W - 128, less=grown(k.lean(W - S, 0), k.a)); return "dd"
        if c == "Y": v = .44 * C; k.leanTwo(262, 430, v - 30, C, less=k.lean(212, 0, v - 40, C)); g.add(k.lean(212, 0, v - 40, C)); k.slab(212, 0, 212 + S, v); return "dd"
        if c == "Z": W = 520; k.two("M", 0, T, "L", W, T); k.two("M", 0, B, "L", W, B); g.add(k.lean(0, W - S, k.t - 8, C - k.t + 8, wide=S)); return "dd"

    def serpent(k, W, C):
        """An S of two pairs of lines with a solid spine between them."""
        g = k.g; q = k.q; T, B = C - q, q; o = ("M", W - q, .755 * C, "v", W * .5, T, "h", q, .735 * C, "C", q, .55 * C, W - q, .49 * C, W - q, .275 * C, "v", W * .49, B, "h", q, .245 * C)
        k.two(*o); spine = k.band("M", q, .735 * C, "C", q, .55 * C, W - q, .49 * C, W - q, .275 * C, wide=k.heavy * .94); g.add(within(spine, rect(0, .275 * C, W, .735 * C)))

    @drawn("abcdefghijklmnopqrstuvwxyz", 142, 37, 26)
    def small(k, c):
        g = k.g; X, A, D = g.X, g.p.A, g.p.D; q = k.q; T, B = X - q, q; S = k.heavy; W = 440; m = X / 2; ring = ("M", W / 2, T, "h", W - q, m, "v", W / 2, B, "h", q, m, "v", W / 2, T, "Z")
        if c in "adqgo":
            stem = rect(W - k.t, -900, W + 200, 1500); k.two(*ring, less=None if c == "o" else stem); k.side(*ring, upto=S + 6)
            if c in "ad": k.two("M", W - q, 0, "L", W - q, X if c == "a" else A)
            if c == "q": k.two("M", W - q, D, "L", W - q, X)
            if c == "g": k.two("M", W - q, X, "L", W - q, D * .2, "v", W * .5, D + q, "h", q, D * .30)
            return "oo" if c == "o" else "os"
        if c in "bp": k.two(*ring); k.slab(0, 0 if c == "b" else D, S, A if c == "b" else X); return "so"
        if c == "c": W = 410; o = ("M", W - q, .70 * X, "v", W * .52, T, "h", q, m, "v", W * .52, B, "h", W - q, .30 * X); k.two(*o); k.side(*o, shut=True, upto=S + 6); return "od"
        if c == "e":
            h = .47 * X; o = ("M", W - q, h, "L", W - q, m + 4, "v", W / 2, T, "h", q, m, "v", W * .52, B, "h", W - q - 6, .25 * X); k.two(*o); k.side(*o, shut=True, upto=S + 6); k.slab(S, h - 20, W, h + 20); return "oo"
        if c == "f": x = 58; k.two("M", 0, T, "L", 290, T); o = ("M", 300, A - q, "h", x + q, A - 170, "L", x + q, X); k.two(*o); k.side(*o, shut=True, upto=x + S); k.slab(x, 0, x + S, A - 170); k.slab(x + 50, A - 180, x + S, A - 108); return "dd"
        if c in "hnmr":
            if c == "r": k.two("M", 60, .46 * X, "v", 300, T); k.slab(0, 0, S, X); return "sd"
            V = 430 if c != "m" else 366; k.two("M", 70, .52 * X, "v", V * .60, T, "h", V - q, .56 * X, "L", V - q, 0)
            if c == "m": k.two("M", V - q, .52 * X, "v", V * 1.5, T, "h", 2 * V - 100 - q, .56 * X, "L", 2 * V - 100 - q, 0, less=rect(V - k.t, -9, V - k.f / 2, 900))
            k.slab(0, 0, S, A if c == "h" else X); return "ss"
        if c in "ij":
            g.dotAt(S / 2, X + 142, 138)
            if c == "i": k.slab(0, 0, S, X); return "ss"
            o = ("M", S - q, X, "L", S - q, D * .1, "v", -60, D + q, "L", -90, D + q); k.two(*o); k.slab(0, D * .1, S, X); return "ss"
        if c == "k": a0 = k.leanTwo(S - 170, 268, 0, X); k.leanTwo(306, 170, 0, .56 * X, less=joined([a0, poly([(-300, 0), (S - 170, 0), (268, X), (-300, X)])])); g.ink = [within(joined(g.ink), rect(S - 8, 0, 900, X))]; k.slab(0, 0, S, A); return "sd"
        if c == "l": k.slab(0, 0, S, A); return "ss"
        if c == "s": serpent(k, 366, X); return "oo"
        if c == "t": x = 62; k.two("M", 0, T, "L", 300, T); k.two("M", x + 60, B, "L", 306, B); k.slab(x, 0, x + S, X + .20 * g.C); return "dd"
        if c == "u": W = 430; o = ("M", q, X, "L", q, .42 * X, "v", W / 2, B, "h", W - q, .42 * X, "L", W - q, X); k.two(*o); k.side(*o, shut=True, upto=S); return "ss"
        if c in "vw":
            for x in (0,) if c == "v" else (0, 316): k.leanTwo(x + 160, x + 324, 0, X); g.add(k.lean(x + 148, x, 0, X))
            return "dd"
        if c == "x": W = 440; g.add(k.lean(W - S, 0, 0, X)); k.leanTwo(0, W - 114, 0, X, less=grown(k.lean(W - S, 0, 0, X), k.a)); return "dd"
        if c == "y": k.leanTwo(160 + 164 * D / X, 324, D, X, less=k.lean(148, 0, 0, X)); g.add(k.lean(148, 0, 0, X)); return "dd"
        if c == "z": W = 400; k.two("M", 0, T, "L", W, T); k.two("M", 0, B, "L", W, B); g.add(k.lean(0, W - S, k.t - 8, X - k.t + 8)); return "dd"
    return out

def decoSymbols():
    def stepped(x0, y0, x1, y1, a=1.9):
        """A box with one clear step at each corner."""
        return shut([(x0 + a, y0), (x1 - a, y0), (x1 - a, y0 + a), (x1, y0 + a), (x1, y1 - a), (x1 - a, y1 - a), (x1 - a, y1), (x0 + a, y1), (x0 + a, y1 - a), (x0, y1 - a), (x0, y0 + a), (x0 + a, y0 + a)])
    own, pen, off = framed(stepped, 1.1)
    def block(x0, y0, x1, y1): return shut([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    def fan(cy, r0, r1, a0=45, a1=135): return pen(*bowAt(12, cy, (r0 + r1) / 2, a0, a1), w=r1 - r0)
    def wifi(g, k):
        n = 4 if k == "off" else steps(k); cy = 20.6; wedge = tidyPath(sq(("M", 12, cy, "L", *bowAt(12, cy, 5.0, 135, 45)[1:], "Z"))); g.add(tidy(wedge), n < 1)
        middle = fan(cy, 6.1, 10.0); g.add(minus(middle, joined([pen("M", 12, cy, "L", 12 + 14 * math.cos(math.radians(a)), cy - 14 * math.sin(math.radians(a)), w=1.0) for a in (75, 105)])), n < 2)
        g.add(joined([fan(cy, 11.1, 12.8), fan(cy, 14.1, 15.9)]), n < 3)
        if k == "off": off(g)
    def mobile(g, k):
        for i in range(4): x = 1.4 + i * 5.55; t = 14.6 - i * 4.0; g.add(joined([block(x, t + 1.5, x + 4.5, 21), block(x + 1.2, t, x + 3.3, t + 2)]), steps(k) <= i)
    def blue(g, k):
        spine = block(10.6, 1.2, 13.4, 22.8); rune = joined([pen("M", 6.0, 7.0, "L", 17.6, 16.4, "L", 12, 21.2, w=1.75), pen("M", 6.0, 17.0, "L", 17.6, 7.6, "L", 12, 2.8, w=1.75), spine]); g.add(within(rune, block(2, 1.2, 22, 22.8)))
        if k == "on": [g.add(shut([(x - 1.9, 12), (x, 10.1), (x + 1.9, 12), (x, 13.9)])) for x in (3.0, 21.0)]
        if k == "off": off(g)
    def volume(g, k):
        n = steps(k); horn = joined([block(1.2, 8.6, 4.6, 15.4), shut([(5.7, 8.2), (11.6, 2.6), (11.6, 21.4), (5.7, 15.8)])])
        if not n: g.add(turned(horn, 1.1, 0, 0, 1.1, (12 - 6.4 * 1.1) * U, -35)); off(g); return
        g.add(horn)
        for i, (r_, w, a) in enumerate(((4.0, 3.0, 48), (7.7, 1.6, 48), (10.5, 1.6, 48))): g.add(pen(*bowAt(10.6, 12, r_, -a, a), w=w), n <= i)
    def battery(g, k, charging=False):
        n = steps(k); a, b = 1.0, 17.8; edge = a + (b - a) * n / 10; body = block(a, 4.8, b, 19.2)
        if n: g.add(within(body, left(edge)) if n < 10 else body)
        if n < 10: g.add(minus(body, left(edge)) if n else body, True)
        g.add(block(19.0, 7.0, 20.5, 17.0), n < 9); g.add(block(21.7, 9.2, 23.2, 14.8), n < 10)
        if k == "none": cut(g, joined([pen("M", 6.4, 9.0, "L", 12.4, 15.0, w=1.8), pen("M", 12.4, 9.0, "L", 6.4, 15.0, w=1.8)]))
        if charging: bolt = shut([(9.4 + (x - 12) * .86, 12 + (y - 12) * .88) for x, y in BOLT]); cut(g, grown(bolt, 1.05 * U)); g.add(bolt)
    def bell(g, k):
        dome = tidy(tidyPath(sq(("M", 12, 2.6, "C", 7.6, 2.6, 5.6, 5.6, 5.6, 9.6, "L", 4.4, 16.0, "L", 19.6, 16.0, "L", 18.4, 9.6, "C", 18.4, 5.6, 16.4, 2.6, 12, 2.6, "Z"))))
        lines = joined([pen("M", x0, 0, "L", x1, 18, w=1.0) for x0, x1 in ((12.9, 14.1), (15.0, 16.9))]); g.add(minus(dome, lines)); g.add(block(10.9, .9, 13.1, 3)); g.add(block(2.6, 17.1, 21.4, 19.3)); g.add(within(discOf(12, 20.3, 2.7), below(20.4)))
        if k == "on": d = shut([(19.4, 1.0), (23.2, 4.8), (19.4, 8.6), (15.6, 4.8)]); cut(g, grown(d, 1.0 * U)); g.add(d)
        if k == "off": off(g)
    def wired(g, k):
        g.add(minus(stepped(1.6, 2.4, 22.4, 21.6), shut([(5.8, 17.8), (5.8, 10.6), (7.8, 10.6), (7.8, 8.4), (9.8, 8.4), (9.8, 6.2), (14.2, 6.2), (14.2, 8.4), (16.2, 8.4), (16.2, 10.6), (18.2, 10.6), (18.2, 17.8)]))); [g.add(block(x - .7, 13.6, x + .7, 18.2)) for x in (8.6, 12, 15.4)]
        if k == "off": off(g)
    def mic(g, k):
        cap = tidyPath(sq(boxAt(7.6, 1.2, 16.4, 14.2, 4.38))); g.add(minus(tidy(cap), joined([pen("M", 11.4, y, "L", 18, y, w=1.0) for y in (5.0, 7.3, 9.6)]))); g.add(pen("M", 4.6, 10.6, "L", 4.6, 11.0, "v", 12, 17.6, "h", 19.4, 11.0, "L", 19.4, 10.6, w=2.0)); g.add(block(11, 17.6, 13, 20.6)); g.add(block(7.4, 20.4, 16.6, 22.6))
        if k == "off": off(g)
    def clip(g, k):
        clasp = joined([block(7.4, 2.8, 16.6, 6.6), block(9.6, 1.2, 14.4, 4)]); g.add(minus(stepped(3.4, 4.0, 20.6, 22.8), grown(clasp, 1.05 * U))); g.add(clasp); cut(g, joined([pen("M", 7.4, 11.4, "L", 16.6, 11.4, w=1.3), pen("M", 7.4, 14.2, "L", 16.6, 14.2, w=1.3), pen("M", 7.4, 18.2, "L", 12.6, 18.2, w=2.2)]))
    def arrow(a, b, c, d):
        """A heavy chevron and two fine ones that follow it."""
        def f(g, k):
            for o, w in ((0, 3.6), (-4.0, 1.4), (-6.7, 1.4)): g.add(turned(chevron(o, w), a, b, c, d, *shift(a, b, c, d)))
        return f
    def chevron(o, w): y = 6.1 - o * .93; return within(pen("M", 0, y + 10.4, "L", 12, y, "L", 24, y + 10.4, w=w), block(4.2 , -2, 19.8, 30))
    def shift(a, b, c, d): m = 12 * U, 350; return m[0] - a * m[0] - c * m[1], m[1] - b * m[0] - d * m[1]
    def sun(g, k):
        g.add(discOf(12, 12, 4.5))
        for i in range(12):
            a = math.radians(30 * i); long = i % 3 == 0; p = lambda r_, e: (12 + r_ * math.cos(a) - e * math.sin(a), 12 - r_ * math.sin(a) - e * math.cos(a))
            g.add(shut([p(6.1, -.95), p(6.1, .95), p(11.2, .95), p(11.2, -.95)] if long else [p(6.1, -.62), p(6.1, .62), p(9.4, .62), p(9.4, -.62)]))
    def moon(g, k):
        g.add(minus(discOf(10.8, 12.4, 9.4), discOf(15.4, 8.8, 8.2))); ring = lambda r0, r1: minus(discOf(15.4, 8.8, r1), discOf(15.4, 8.8, r0)); keep = discOf(10.8, 12.4, 9.4); g.add(within(ring(5.6, 7.1), keep)); g.add(shut([(16.6, 6.4), (18.2, 8.8), (16.6, 11.2), (15.0, 8.8)]))
    def lock(g, k):
        g.add(minus(stepped(3.4, 10.6, 20.6, 22.6, 1.1), joined([discOf(12, 15.4, 1.6), block(11.2, 15.4, 12.8, 19.2)]))); o = lambda x: ("M", x, 9.5, "L", x, 7.6 if x < 7 else 7.6, "v", 12, 1.9 + (x - 5.9), "h", 24 - x, 7.6, "L", 24 - x, 9.5); g.add(pen(*o(5.9), w=1.5)); g.add(pen(*o(8.5), w=1.5))
    def info(g, k): g.add(minus(stepped(1.8, 1.8, 22.2, 22.2), joined([block(10.7, 10.2, 13.3, 18.0), shut([(12, 4.8), (14, 6.8), (12, 8.8), (10, 6.8)])])))
    def play(g, k): g.add(shut([(3.4, 2.4), (15.0, 12), (3.4, 21.6)])); [g.add(within(pen("M", x - 12, 1.2, "L", x, 12, "L", x - 12, 22.8, w=1.35), rect((x - 8.2) * U, -500, 2000, 1200))) for x in (18.6, 21.6)]
    own.update({"wifi": wifi, "mobile": mobile, "bluetooth": blue, "volume": volume, "battery": battery, "charging": lambda g, k: battery(g, k, True), "bell": bell, "wired": wired, "mic": mic, "clipboard": clip, "sun": sun, "brightness": sun, "night": moon, "moon": moon, "lock": lock, "info": info, "play": play, "settings": lambda g, k: g.add(minus(tidy(tidyPath(sq(GEAR))), discOf(12, 12, 3.4))),
                "up": arrow(1, 0, 0, 1), "down": arrow(1, 0, 0, -1), "left": arrow(0, 1, -1, 0), "right": arrow(0, -1, 1, 0)})
    base = lambda: Style(symbolPen=84, soft=.25, gap=1.1, corner="cut", symbolCap="butt", symbolJoin="miter")
    return symbolsOf(own, lambda g, n: flatly(base, n, lambda p: p)(g))


# ================================================================ Ribbon
# A flat band. At a sharp corner it is folded: the corner is cut slanting, the
# next part lies on the one before and leaves a thin gap beside its edge.

SLANT = math.tan(math.radians(20))
def strip(segs, w):
    """The band along a run, flat at its ends."""
    p = Path(); n = p.getPen(); n.moveTo(segs[0][0]); [n.lineTo(q[1]) if len(q) == 2 else n.curveTo(*q[1:]) for q in segs]; n.endPath(); p.stroke(w, LineCap.BUTT_CAP, LineJoin.ROUND_JOIN, 4); return tidy(p)
def longer(segs, a, b):
    """The same run with straight pieces of the lengths a and b set on its ends."""
    segs = list(segs); d = setsOff(segs[0]); e = arrives(segs[-1]); p, q = segs[0][0], segs[-1][-1]
    if a: segs = ([((p[0] - d[0] * a, p[1] - d[1] * a), segs[0][1])] + segs[1:]) if len(segs[0]) == 2 else [((p[0] - d[0] * a, p[1] - d[1] * a), p)] + segs
    if b: segs = (segs[:-1] + [(segs[-1][0], (q[0] + e[0] * b, q[1] + e[1] * b))]) if len(segs[-1]) == 2 else segs + [(q, (q[0] + e[0] * b, q[1] + e[1] * b))]
    return segs
def ending(d, fold, w):
    """How far a band has to be drawn on past a cut that runs along `fold`, and half the cut's length."""
    c = abs(d[0] * fold[1] - d[1] * fold[0]); return w / 2 * abs(d[0] * fold[0] + d[1] * fold[1]) / c + 6, w / 2 / c + 8
def away(p, fold, out, half, deep):
    """The piece that is cut off beyond a line through p."""
    q = [(p[0] + fold[0] * a + out[0] * b, p[1] + fold[1] * a + out[1] * b) for a, b in ((-half, 0), (half, 0), (half, deep), (-half, deep))]; return poly(q)
def cutAlong(d, how):
    """The line along which a loose end is cut, d being the band's heading there."""
    steep = abs(d[1]) > abs(d[0]); mixed = .38 < abs(d[1]) < .92
    if how == "level": return (1, 0)
    if how == "upright": return (0, 1)
    if how == "flat" or mixed: return (-d[1], d[0])
    return unit((1, SLANT)) if steep else unit((SLANT, 1))

def banded(lines, gap, least=.22):
    """lines: (ops, width, how each end is cut: "level", "slant" or "flat"). The first line lies on top; within a line the later part lies on the earlier."""
    on = []; bands = []
    for ops, w, *ends in lines:
        ends = ends[0] if ends else ("slant", "slant"); parts = runs(ops); shapes = []
        for i, (segs, ring, a, b) in enumerate(parts):
            if ring:                                   # a loop: its end lies on its beginning
                p = tidyPath(ops); p.stroke(w, LineCap.BUTT_CAP, LineJoin.ROUND_JOIN, 4); shapes.append(tidy(p)); continue
            cuts = []
            for at_end, folded in ((0, a), (1, b)):
                p = segs[-1][-1] if at_end else segs[0][0]; d = arrives(segs[-1]) if at_end else tuple(-v for v in setsOff(segs[0]))
                if folded:                             # the fold halves the turn between the two parts
                    other = parts[(i + (1 if at_end else -1)) % len(parts)][0]; e = setsOff(other[0]) if at_end else tuple(-v for v in arrives(other[-1])); fold = unit((d[0] + e[0], d[1] + e[1]))
                else: fold = cutAlong(d, ends[at_end])
                out = (-fold[1], fold[0]); out = out if out[0] * d[0] + out[1] * d[1] > 0 else (fold[1], -fold[0]); on_, half = ending(d, fold, w); cuts.append((on_, away(p, fold, out, half, 2 * on_ + 14)))
            s = strip(longer(segs, cuts[0][0], cuts[1][0]), w)
            for _, piece in cuts: s = minus(s, piece)
            shapes.append(s)
        closed = len(parts) > 1 and parts[0][2]; new = []
        for i in range(len(shapes) - 1, -1, -1):       # the last part on top of the ones before it
            s = shapes[i]
            if i + 1 < len(shapes): s = minus(s, grown(shapes[i + 1], gap))
            if closed and i == len(shapes) - 1: s = minus(s, grown(shapes[0], gap))
            new.append(s)
        for s in new:
            for o in on: s = minus(s, o)
            s = scraps(s, least * w * w)
            if len(list(s.segments)): bands.append(s)
        on += [grown(s, gap) for s in shapes]
    return joined(bands)
def scraps(p, least):
    """Without the crumbs a cut leaves behind."""
    out = Path(); pen = out.getPen(); holes = []
    for c in p.contours:
        if abs(c.area) >= least: c.draw(pen)
    return out

def ribbon():
    look = Look(upper="#ffc35a", lower="#f0286e", rim=.95, shade=.62, back=.4, shine=.45, sharp=22, bevel=.9, shadow=.55, onLight=("#ff8a2b", "#c30f58"))
    s = Style(id="ribbon", name="Ribbon", C=720, X=536, A=760, D=-196, stem=132, bar=122, wide=1.0, cap="butt", join="miter", turn=("round", .5523), over=0, side=34, dot="square", dotSize=1.06, a="single", look=look, symbolPen=110)
    def render(notes, st, c):
        w = 142 if c.isdigit() else 118 if c.islower() else 134 if c.isupper() else 100; gap = 26 if not c.islower() else 24; lines, more = [], []
        for n in notes:
            if n[0] == "line": lines.append((n[1], min(n[2], w), n[4] if len(n) > 4 else ("slant", "slant")))
            elif n[0] == "slope": o = ["M", *n[1][0]] + [v for p in n[1][1:] for v in ("L", *p)]; lines.append((o, min(n[2], w), ("level", "level")))
            elif n[0] == "dot": x, y, r_ = n[1], n[2], n[3] / 2; more.append(poly([(x - r_, y - r_ - r_ * SLANT), (x + r_, y - r_ + r_ * SLANT), (x + r_, y + r_ + r_ * SLANT), (x - r_, y + r_ - r_ * SLANT)]))
            else: more.append(n[1])
        if c in "abdpqg": lines.sort(key=lambda l: "Z" in l[0])        # the stem lies on the bowl
        if c in "+*#%&@": return joined([banded([l[:2] + (("flat", "flat"),)], gap) for l in lines] + more)
        return joined(([banded(lines, gap)] if lines else []) + more)
    s.letters = alphabetOf(render, ribbonOwn(), lambda c: (142, 142) if c.isdigit() else (118, 112) if c.islower() else (134, 128) if c.isupper() else (100, 96)); s.symbols = ribbonSymbols(); return s

def ribbonOwn():
    LV, SL, FL = "level", "slant", "flat"
    def lay(g, *ops, ends=(SL, SL), w=None): g.notes.append(("line", list(ops), w or g.wide, w or g.high, ends))
    def zero(g):
        C, T, B, W = g.C, g.T, g.B, 384
        lay(g, "M", W * .62, T, "L", W * .48, T, "C", W * .14, T, 0, .82 * C, 0, .60 * C, "L", 0, .40 * C, "C", 0, .18 * C, W * .12, B, W * .40, B, "L", W * .50, B); lay(g, "M", W * .42, T, "L", W * .52, T, "C", W * .86, T, W, .82 * C, W, .60 * C, "L", W, .40 * C, "C", W, .18 * C, W * .88, B, W * .60, B, "L", W * .36, B, ends=(FL, FL))
    def one(g): C = g.C; lay(g, "M", -44, .655 * C, "L", 180, .90 * C, "L", 180, 0, ends=("upright", SL))
    def two(g): C, T, B, W = g.C, g.T, g.B, 384; lay(g, "M", 0, .66 * C, "v", W * .5, T, "h", W, .70 * C, "C", W, .52 * C, 170, .30 * C, 66, B, "L", W + 30, B)
    def three(g): C, T, B, W = g.C, g.T, g.B, 384; k = .53 * C; lay(g, "M", 6, T, "L", W * .90, T, "L", W * .36, k - 6, "C", W * .80, k - 6, W, .42 * C, W, .285 * C, "v", W * .48, B, "h", 0, .20 * C)
    def four(g): C, W = g.C, 440; k = .235 * C; x = W * .70; lay(g, "M", x, .52 * C, "L", x, 0); lay(g, "M", x - 66, C, "L", 40, k, "L", W + 46, k, ends=(LV, SL))
    def five(g): C, T, B, W = g.C, g.T, g.B, 384; k = .575 * C; lay(g, "M", W * .98, T, "L", 40, T, "L", 40, k, "L", W * .5, k, "h", W, (k + B) / 2, "v", W * .48, B, "h", 0, .20 * C)
    def six(g):
        C, T, B, W = g.C, g.T, g.B, 390; k = .60 * C; m = (k + B) / 2
        lay(g, "M", W * .84, T + 6, "C", W * .30, .92 * C, 0, .68 * C, 0, m, "v", W * .46, B, "L", W * .54, B); lay(g, "M", 0, k, "L", W * .5, k, "h", W, m, "v", W * .54, B, "L", W * .38, B, ends=(FL, FL))
    def seven(g): T, W = g.T, 400; lay(g, "M", 0, T, "L", W - 24, T, "L", W * .30, 0, ends=(SL, LV))
    def eight(g):
        C, T, B, W = g.C, g.T, g.B, 384; k = .54 * C; a = 24
        lay(g, "M", 0, .23 * C, "L", 0, .29 * C, "C", 0, .50 * C, W - a, .53 * C, W - a, .755 * C, "v", W * .52, T, "L", W * .42, T); lay(g, "M", W * .62, T, "L", W * .50, T, "h", a, .755 * C, "C", a, .53 * C, W, .50 * C, W, .275 * C, "v", W / 2, B, "h", 0, .235 * C, "L", 0, .33 * C, ends=(FL, FL))
    def capE(g): C, T, B = g.C, g.T, g.B; lay(g, "M", 390, T, "L", 0, T, "L", 0, B, "L", 390, B); lay(g, "M", 0, .515 * C, "L", 340, .515 * C)
    def capF(g): C, T = g.C, g.T; lay(g, "M", 380, T, "L", 0, T, "L", 0, 0); lay(g, "M", 0, .49 * C, "L", 330, .49 * C)
    def capD(g): C, T, B, W = g.C, g.T, g.B, 500; lay(g, "M", 0, C, "L", 0, 0); lay(g, "M", 0, T, "L", W * .40, T, "h", W, C / 2, "v", W * .40, B, "L", 0, B, ends=(FL, FL)); return "so"
    def capL(g): lay(g, "M", 0, g.C, "L", 0, g.B, "L", 370, g.B)
    def capZ(g): W = 440; lay(g, "M", 0, g.T, "L", W, g.T, "L", 0, g.B, "L", W, g.B)
    def zed(g): W = 340; lay(g, "M", 0, g.Tx, "L", W, g.Tx, "L", 0, g.B, "L", W, g.B)
    def capT(g): W = 470; lay(g, "M", 0, g.T, "L", W, g.T); lay(g, "M", W / 2, g.T, "L", W / 2, 0)
    def capA(g): C = g.C; W = 540; lay(g, "M", 0, 0, "L", W / 2, C - 12, "L", W, 0, ends=(LV, LV)); lay(g, "M", 60, .25 * C, "L", W - 60, .25 * C, ends=(FL, FL)); return "dd"
    def capV(g): C = g.C; W = 530; lay(g, "M", 0, C, "L", W / 2, 12, "L", W, C, ends=(LV, LV)); return "dd"
    def capW(g): C = g.C; W = 860; lay(g, "M", 0, C, "L", W * .25, 12, "L", W * .5, C - 12, "L", W * .75, 12, "L", W, C, ends=(LV, LV)); return "dd"
    def capM(g): C = g.C; W = 600; lay(g, "M", 0, 0, "L", 0, C - 26, "L", W / 2, .20 * C, "L", W, C - 26, "L", W, 0); return "ss"
    def capN(g): C = g.C; W = 480; lay(g, "M", 0, 0, "L", 0, C - 28, "L", W, 28, "L", W, C); return "ss"
    def vee(g): X = g.X; W = 390; lay(g, "M", 0, X, "L", W / 2, 10, "L", W, X, ends=(LV, LV)); return "dd"
    def double(g): X = g.X; W = 640; lay(g, "M", 0, X, "L", W * .25, 10, "L", W * .5, X - 10, "L", W * .75, 10, "L", W, X, ends=(LV, LV)); return "dd"
    def why(g): X, D = g.X, g.p.D; W = 390; x = W / 2 + W / 2 * D / X; lay(g, "M", W, X, "L", x, D, ends=(LV, LV)); lay(g, "M", 0, X, "L", W / 2, 0, ends=(LV, LV)); return "dd"
    def capU(g): C, B, W = g.C, g.B, 460; lay(g, "M", 0, C, "L", 0, .34 * C, "v", W / 2, B, "h", W, .34 * C, "L", W, C); return "ss"
    def tee(g): X = g.X; x = 100; lay(g, "M", x, X + .20 * g.C, "L", x, g.B, "L", 270, g.B); lay(g, "M", -58, g.Tx, "L", 262, g.Tx); return "dd"
    def eff(g): A, x = g.p.A, 96; lay(g, "M", 264, A - g.high / 2, "h", x, A - .24 * g.C, "L", x, 0); lay(g, "M", -58, g.Tx, "L", 244, g.Tx); return "dd"
    def you(g): X, B, W = g.X, g.B, 356; lay(g, "M", 0, X, "L", 0, .42 * X, "v", W / 2, B, "h", W, .42 * X, "L", W, X); return "ss"
    def capY(g): C = g.C; W = 510; k = .43 * C; lay(g, "M", W / 2, k + 20, "L", W / 2, 0, ends=(LV, SL)); lay(g, "M", 0, C, "L", W / 2, k - 60, "L", W, C, ends=(LV, LV)); return "dd"
    def el(g): lay(g, "M", 0, g.p.A, "L", 0, g.B, "L", 150, g.B); return "sd"
    def capJ(g): C = g.C; W = 330; lay(g, "M", W, C, "L", W, .27 * C, "v", W * .46, g.B, "h", 0, .20 * C); return "ds"
    return {"0": zero, "1": one, "2": two, "3": three, "4": four, "5": five, "6": six, "7": seven, "8": eight, "D": capD, "9": lambda g: (six(g), half_turned(g, 390))[0], "E": capE, "F": capF, "L": capL, "Z": capZ, "z": zed, "T": capT, "A": capA, "V": capV, "W": capW, "M": capM, "N": capN, "v": vee, "w": double, "y": why, "U": capU, "t": tee, "l": el, "J": capJ, "f": eff, "u": you, "Y": capY}

def half_turned(g, W):
    """The notes turned upside down: a six becomes a nine."""
    for k, n in enumerate(g.notes):
        o = []; i = 0
        for v in n[1]:
            if isinstance(v, str): o.append(v); i = 0
            else: o.append(W - v if i % 2 == 0 else g.C - v); i += 1
        g.notes[k] = (n[0], o, *n[2:])

def ribbonSymbols():
    W, G = 2.75, .85
    def lay(*lines, w=W, gap=G, ends=("slant", "slant")): return banded([(sq(l[0]) if isinstance(l[0], (list, tuple)) else sq(l), (l[1] if isinstance(l[0], (list, tuple)) else w) * U, l[2] if isinstance(l[0], (list, tuple)) and len(l) > 2 else ends) for l in lines], gap * U)
    def off(g): crossed(g, lay(SLASH, w=2.4), 2.4, .95)
    F2 = ("flat", "flat")
    def wifi(g, k):
        n = 4 if k == "off" else steps(k); g.add(shut([(12, 17.0), (15.0, 20.0), (12, 23.0), (9.0, 20.0)]), n < 1)
        for i, (r_, a) in enumerate(((7.4, 46), (13.4, 45))): g.add(foldedBow(r_, a), n < 2 + i)
        if k == "off": off(g)
    def foldedBow(r_, a):
        """An arc of two bands: the left one lies on the right one at the top."""
        L_, R_ = strip([tuple(x) for x in beziers(sq(bowAt(12, 20.6, r_, 90 + a, 82)))[0][0]], 3.4 * U), strip(beziers(sq(bowAt(12, 20.6, r_, 98, 90 - a)))[0][0], 3.4 * U); y = 20.6 - r_
        L_ = minus(L_, shut([(13.2, y - 5), (20, y - 5), (20, y + 5), (10.8, y + 5)])); return joined([L_, minus(R_, grown(L_, .8 * U))])
    def mobile(g, k):
        for i in range(4): x = 3.0 + i * 6.0; g.add(lay(("M", x, 21.0, "L", x, 15.4 - i * 4.1), w=4.0), steps(k) <= i)
    def blue(g, k):
        g.add(lay((["M", 6.0, 6.8, "L", 17.2, 16.4, "L", 12, 21.0, "L", 12, 3.0, "L", 17.2, 7.6, "L", 6.0, 17.2], 2.8), gap=.6))
        if k == "on": [g.add(shut([(x - 1.5, 10.5), (x + 1.5, 10.5), (x + 1.5, 13.5), (x - 1.5, 13.5)])) for x in (3.0, 21.0)]
        if k == "off": off(g)
    def volume(g, k):
        n = steps(k); flap = shut([(1.2, 8.0), (5.4, 8.0), (5.4, 16.0), (1.2, 16.0)]); horn = joined([flap, shut([(6.3, 7.6), (12.0, 2.6), (12.0, 21.4), (6.3, 16.4)])])
        if not n: g.add(turned(horn, 1.1, 0, 0, 1.1, (12 - 6.6 * 1.1) * U, -35)); off(g); return
        g.add(horn)
        for i, r_ in enumerate((4.2, 7.7, 11.0)): g.add(lay((bowAt(11.2, 12, r_, -47, 47), 2.3), ends=F2), n <= i)
    def battery(g, k, charging=False):
        n = steps(k); case = lay((["M", 11.0, 5.4, "L", 19.2, 5.4, "L", 19.2, 18.6, "L", 2.4, 18.6, "L", 2.4, 5.4, "L", 11.6, 5.4], 2.3), gap=.7); g.add(case); g.add(shut([(21.4, 9.6), (23.2, 10.2), (23.2, 14.4), (21.4, 13.8)]))
        core = shut([(4.7, 7.7), (16.9, 7.7), (16.9, 16.3), (4.7, 16.3)]); t = 3.4 + 14.8 * n / 10; cutline = shut([(-9, 7.6), (t + 1.3, 7.6), (t - 1.3, 16.4), (-9, 16.4)])
        if k == "none": g.add(joined([lay(("M", 8.2, 9.4, "L", 13.4, 14.6), w=1.9), lay(("M", 13.4, 9.4, "L", 8.2, 14.6), w=1.9)])); return
        if n: g.add(within(core, cutline) if n < 10 else core)
        if n < 10: g.add(minus(core, cutline) if n else core, True)
        if charging: b = shut([(10.8 + (x - 12) * .74, 12 + (y - 12) * .60) for x, y in BOLT]); cut(g, grown(b, 1.0 * U)); g.add(b)
    def folded(p, y=0, gap=.85, x=12):
        """A solid part of two bands: a slanting gap runs across it."""
        return minus(p, tidy(tidyPath(sq(("M", -4, y + (x + 4) * SLANT - gap / 2, "L", 28, y - (28 - x) * SLANT - gap / 2, "L", 28, y - (28 - x) * SLANT + gap / 2, "L", -4, y + (x + 4) * SLANT + gap / 2, "Z")))))
    def bell(g, k):
        g.add(folded(tidy(tidyPath(sq(("M", 12, 1.6, "C", 7.6, 1.6, 5.2, 4.8, 5.2, 9.0, "L", 5.2, 15.4, "L", 18.8, 15.4, "L", 18.8, 9.0, "C", 18.8, 4.8, 16.4, 1.6, 12, 1.6, "Z")))), 11.8)); g.add(lay((["M", 2.0, 17.8, "L", 22.0, 17.8], 2.9))); g.add(shut([(8.6, 20.2), (15.4, 20.2), (13.2, 22.8), (10.8, 22.8)]))
        if k == "on": d = shut([(19.2, .9), (23.1, 4.8), (19.2, 8.7), (15.3, 4.8)]); cut(g, grown(d, .95 * U)); g.add(d)
        if k == "off": off(g)
    def wired(g, k):
        plate_ = minus(shut([(1.8, 2.6), (17.0, 2.6), (22.2, 7.8), (22.2, 21.4), (1.8, 21.4)]), shut([(6.0, 17.6), (6.0, 11.4), (8.6, 11.4), (8.6, 8.4), (15.4, 8.4), (15.4, 11.4), (18.0, 11.4), (18.0, 17.6)])); ear = shut([(17.0, 2.6), (22.2, 7.8), (17.0, 7.8)])
        g.add(minus(plate_, grown(ear, .75 * U))); g.add(ear); [g.add(lay(("M", x, 14.4, "L", x, 19), w=1.6, ends=F2)) for x in (9.0, 12, 15.0)]
        if k == "off": off(g)
    def mic(g, k):
        g.add(folded(tidy(tidyPath(sq(boxAt(8.0, 1.2, 16.0, 14.2, 3.99)))), 7.8)); g.add(lay((["M", 4.4, 10.4, "C", 4.4, 15.4, 7.4, 17.9, 12, 17.9, "C", 16.6, 17.9, 19.6, 15.4, 19.6, 10.4], 2.4), (["M", 12, 17, "L", 12, 22.4], 2.6), gap=.7))
        if k == "off": off(g)
    def clip(g, k): g.add(lay((["M", 7.6, 4.4, "L", 16.4, 4.4], 4.4), (["M", 9.0, 5.0, "L", 4.4, 5.0, "L", 4.4, 21.2, "L", 19.6, 21.2, "L", 19.6, 5.0, "L", 15.0, 5.0], 2.7, F2), gap=.8)); g.add(lay((["M", 8.4, 11.4, "L", 15.6, 11.4], 2.1), (["M", 8.4, 16.0, "L", 13.0, 16.0], 2.1)))
    def arrow(*p):
        def f(g, k): g.add(lay((["M", *p[0], "L", *p[1], "L", *p[2]], 4.0), gap=.85))
        return f
    def sun(g, k):
        g.add(discOf(12, 12, 4.5))
        for i in range(8): a = math.radians(45 * i); p = lambda r_, e: (12 + r_ * math.cos(a) - e * math.sin(a), 12 - r_ * math.sin(a) - e * math.cos(a)); g.add(shut([p(6.6, -1.3), p(6.6, 1.3), p(11.3 if i % 2 == 0 else 10.6, 1.3), p(10.2 if i % 2 == 0 else 9.5, -1.3)]))
    def moon(g, k): g.add(minus(discOf(11.2, 12.4, 9.8), discOf(16.4, 7.4, 8.4)))
    def lock(g, k): g.add(minus(shut([(3.6, 10.8), (20.4, 10.8), (20.4, 22.4), (3.6, 22.4)]), lay(("M", 12, 14.2, "L", 12, 19.0), w=2.4))); g.add(lay((["M", 7.0, 9.9, "L", 7.0, 7.2, "v", 12, 2.9, "h", 17.0, 7.2, "L", 17.0, 9.9], 2.7), ends=F2)); 
    own = {"wifi": wifi, "mobile": mobile, "bluetooth": blue, "volume": volume, "battery": battery, "charging": lambda g, k: battery(g, k, True), "bell": bell, "wired": wired, "mic": mic, "clipboard": clip, "sun": sun, "brightness": sun, "night": moon, "moon": moon, "lock": lock, "settings": lambda g, k: g.add(minus(tidy(tidyPath(sq(GEAR))), discOf(12, 12, 3.4))),
           "up": arrow((4.0, 16.4), (12, 7.8), (20.0, 16.4)), "down": arrow((4.0, 7.6), (12, 16.2), (20.0, 7.6)), "left": arrow((16.4, 4.0), (7.8, 12), (16.4, 20.0)), "right": arrow((7.6, 4.0), (16.2, 12), (7.6, 20.0))}
    base = lambda: Style(symbolPen=104, soft=0, gap=.95, corner="sharp", symbolCap="butt", symbolJoin="miter")
    return symbolsOf(own, lambda g, n: flatly(base, n, lambda p: p)(g))


# ================================================================ Fable
# A quill that swells and thins, stems that flare at their ends, curls that end
# in a drop, stars for dots.

def curl(x, y, heading, r, side, turn_=290, tight=.42):
    """A line that rolls itself up: from (x, y), first in the direction `heading`."""
    n = 40; P = [(x, y)]; a = math.radians(heading); total = math.radians(turn_)
    for i in range(n): q = r * (1 - (1 - tight) * i / n); d = total / n; a += side * d / 2; P.append((P[-1][0] + q * d * math.cos(a), P[-1][1] + q * d * math.sin(a))); a += side * d / 2
    return P

def quilled(notes, thick, thin, tip=22, flare=.30, ball=None):
    """notes: ("quill", points or ops, start, end, most, least). An end is "flat" (flared and cut level or upright), "ball", "fine" or "plain"."""
    f = nothing(); more = []; ball = ball or thick * .40
    for n in notes:
        if n[0] == "star": more.append(n[1]); continue
        if n[0] != "quill": continue
        _, ops, a, b, most, least = n; pen = math.radians(tip)
        for P, ring, first, last in ([(np.array(ops, float), False, True, True)] if not isinstance(ops, list) or not isinstance(ops[0], str) else [(dense(q[0], 5, q[1]), q[1], not q[2], not q[3]) for q in runs(ops, sharp=40)]):
            P = P if ring else evenly(P, 5); d = headings(P, ring); lean = np.abs(d[:, 1] * math.cos(pen) - d[:, 0] * math.sin(pen)); R = ((least or thin) + ((most or thick) - (least or thin)) * lean ** 1.35) / 2; g_ = nothing()
            if ring: stroke(P, R, f); continue
            s_ = along(P); full = s_[-1]; cuts = []
            for end, kind, way, dist, e in ((0, a if first else "plain", -1, s_, -d[0]), (-1, b if last else "plain", 1, full - s_, d[-1])):
                p = P[end]
                if kind == "flat":
                    R = R * (1 + flare * np.exp(-(dist / 78.0) ** 1.5) * (1 if abs(e[1]) > .5 else 1.5)); cuts.append((p, (0, math.copysign(1, e[1])) if abs(e[1]) > .5 else (math.copysign(1, e[0]), 0), e))
                elif kind == "ball": R = np.maximum(R, np.sqrt(np.clip(ball ** 2 - dist ** 2, 0, None))); R = np.maximum(R, np.where(dist < ball * 2.6, ball * .95 - (dist - 0) * .42, 0))
                elif kind == "fine": R = R * np.clip(.34 + dist / 150, 0, 1)
            Q, S = P, R
            for (p, out, e), at_end in zip(cuts, [k for k, z in ((0, a if first else ""), (1, b if last else "")) if z == "flat"]):
                m = float(S[-1] if at_end else S[0]); t = np.arange(5, m * 1.25 + 10, 5)[:, None]; X = p + e * t
                Q, S = (np.vstack([Q, X]), np.concatenate([S, np.full(len(X), m)])) if at_end else (np.vstack([X[::-1], Q]), np.concatenate([np.full(len(X), m), S]))
            stroke(Q, S, g_)
            for p, out, e in cuts:
                beyond = (XS[None] - p[0]) * out[0] + (YS[:, None] - p[1]) * out[1]; near = np.hypot(XS[None] - p[0], YS[:, None] - p[1]) < 260; ahead = (XS[None] - p[0]) * e[0] + (YS[:, None] - p[1]) * e[1] > -150; g_ = np.where(near & ahead, np.maximum(g_, beyond), g_)
            np.minimum(f, g_, out=f)
    return joined(([traced(f)] if (f < 0).any() else []) + more)

def rolled(ops, start=None, end=None):
    """A line with a curl at its start or end: (size, side, how far it turns)."""
    P = np.vstack([dense(q[0], 5)[0 if i == 0 else 1:] for i, q in enumerate(runs(ops, sharp=60))]); d = headings(P)
    if end: h = math.degrees(math.atan2(d[-1][1], d[-1][0])); P = np.vstack([P, curl(*P[-1], h, end[0], end[1], end[2], .6)[1:]])
    if start: h = math.degrees(math.atan2(-d[0][1], -d[0][0])); P = np.vstack([np.array(curl(*P[0], h, start[0], start[1], start[2], .6))[:0:-1], P])
    return P

def star(x, y, r, points=5, deep=.52, turn_=90, plump=.16):
    """A star with full, slightly rounded arms."""
    p = []
    for i in range(2 * points): a = math.radians(turn_ + 180 / points * i); q = r if i % 2 == 0 else r * deep; p.append((x + q * math.cos(a), y + q * math.sin(a)))
    return soft(poly(p), r * plump)

def fable():
    look = Look(upper="#ffe08a", lower="#a05cff", rim=1.0, shade=.6, back=.55, shine=.7, sharp=18, bevel=1.1, shadow=.55, onLight=("#c08a1c", "#5a1fb8"), glow=.10,
                many=pairs(("#d9b8ff", "#8a45f0"), **{"bell": ("#ffe79a", "#f0a01e"), "sun": ("#ffe79a", "#f0a01e"), "brightness": ("#ffe79a", "#f0a01e"), "wifi": ("#ffe79a", "#b46bff"), "battery": ("#a6ffd2", "#19b98a"), "charging": ("#a6ffd2", "#19b98a"), "lock": ("#ffe79a", "#f0a01e"), "night": ("#ffe79a", "#b46bff"), "moon": ("#ffe79a", "#b46bff"), "sleep": ("#ffe79a", "#b46bff"), "leave": ("#ffe79a", "#f0a01e"), "restart": ("#a6ffd2", "#19b98a"),
                                                          "volume": ("#ffb3d1", "#e0438f"), "mic": ("#ffb3d1", "#e0438f"), "note": ("#ffb3d1", "#e0438f"), "clipboard": ("#ffe9c2", "#d19a55"), "bluetooth": ("#a9c8ff", "#4a63f2"), "up": ("#ffe08a", "#a05cff"), "down": ("#ffe08a", "#a05cff"), "left": ("#ffe08a", "#a05cff"), "right": ("#ffe08a", "#a05cff")}))
    s = Style(id="fable", name="Fable", C=724, X=520, A=770, D=-198, stem=132, bar=66, cap="butt", join="miter", turn=("round", .5523), over=6, side=42, look=look, symbolPen=100)
    def render(notes, st, c):
        thick, thin = (140, 66) if c.isdigit() else (112, 54) if c.islower() else (132, 60) if c.isupper() else (92, 60); q = []
        for n in notes:
            if n[0] == "line":
                x = [v for v in n[1] if not isinstance(v, str)]; level = len(x) == 4 and abs(x[1] - x[3]) < 1; free = "flat"
                if len(x) > 4:
                    a = "ball" if n[1][3] in "vh" and c in "acfgjrsCGJS?&" else "flat"
                    b = "ball" if c in "acsyCS" and n[1][-3] in "hv" else "flat" if n[1][-3] == "L" else "fine" if c in "e" else "ball" if c in "gj" else "flat"
                    if n[1][3] == "L" and abs(n[1][2] - n[1][5]) < 1: a = "plain"
                    if n[1][-3] == "L" and abs(n[1][-1] - n[1][-4]) < 1: b = "plain"
                    if c in "hnmr": a = "plain"
                    if c == "u": b = "plain"
                if c in "+*#%&@": a = b = "plain"
                elif len(x) <= 4: a = b = "plain" if level and c in "HGe" else free
                q.append(("quill", n[1], a, b, None, thin * 1.35 if level else None))
            elif n[0] == "slope":
                k = thick * .46; top = max(y for _, y in n[1]); inner = [(x, y + k if y < 1 else y - k if y > top - 1 else y) for x, y in n[1][1:-1]]; q.append(("quill", ["M", *n[1][0]] + [v for p in inner + [n[1][-1]] for v in ("L", *p)], *["flat" if n[1][e][1] < 1 or n[1][e][1] > top - 1 else "plain" for e in (0, -1)], None, None))
            elif n[0] == "dot": q.append(("star", star(n[1], n[2], n[3] * .78 if c.isalpha() else n[3] * 1.02)))
            elif n[0] == "shape": q.append(("star", n[1]))
            else: q.append(n)
        return quilled(q, thick, thin)
    s.letters = alphabetOf(render, fableOwn(), lambda c: (140, 66) if c.isdigit() else (112, 58) if c.islower() else (132, 64) if c.isupper() else (92, 62)); s.symbols = fableSymbols(); return s

def fableOwn():
    def q(g, *ops, a="flat", b="flat", most=None, least=None): g.notes.append(("quill", list(ops), a, b, most, least))
    def roll(g, x, y, heading, r_, side, turn_=280, a="fine", most=None, least=None, tight=.42): g.notes.append(("quill", curl(x, y, heading, r_, side, turn_, tight), a, "ball", most, least))
    def curled(g, ops, start=None, end=None, a="ball", b="ball", most=None, least=None): g.notes.append(("quill", rolled(ops, start, end), a, b, most, least))
    def zero(g): C, W = g.C, 400; q(g, "M", W / 2, C - 30, "h", W, C / 2, "v", W / 2, 30, "h", 0, C / 2, "v", W / 2, C - 30, "Z"); g.notes.append(("star", star(W / 2, C / 2, 74, 4, .46)))
    def one(g): C = g.C; q(g, "M", 210, C, "L", 210, 0); curled(g, ["M", 215, C - 40, "C", 190, .80 * C, 130, .72 * C, 70, .72 * C], None, (52, -1, 190), a="plain", least=60)
    def two(g): C, W = g.C, 400; curled(g, ["M", 34, .735 * C, "C", 40, .88 * C, 110, C - 30, 208, C - 30, "h", W - 24, .70 * C, "C", W - 24, .47 * C, 170, .27 * C, 30, 44], (46, 1, 165), b="plain"); q(g, "M", 26, 46, "C", 120, 104, 240, 26, 320, 40, "C", 380, 50, 404, 90, 410, 150, a="plain", b="fine", least=104)
    def three(g):
        C, W = g.C, 400; k = .55 * C; curled(g, ["M", 42, .775 * C, "C", 52, .90 * C, 120, C - 30, 206, C - 30, "h", W - 40, .765 * C, "C", W - 40, .64 * C, 290, k, 176, k], (40, 1, 165), b="fine")
        curled(g, ["M", 176, k, "C", 320, k, W, .45 * C, W, .285 * C, "v", 200, 30, "C", 100, 30, 24, .08 * C, 26, .20 * C], None, (48, -1, 165), a="fine")
    def four(g): C = g.C; q(g, "M", 306, C, "L", 306, 0); q(g, "M", 290, C - 42, "C", 246, .66 * C, 150, .45 * C, 14, .262 * C, a="plain", b="plain", least=70); q(g, "M", 6, .255 * C, "L", 330, .255 * C, "C", 380, .255 * C, 424, .27 * C, 432, .345 * C, a="plain", b="fine", least=92)
    def five(g): C, W = g.C, 400; q(g, "M", 84, C - 52, "C", 170, C - 92, 250, C - 40, 330, C - 48, "C", 368, C - 52, 384, C - 20, 390, C + 22, a="plain", b="fine", least=104); q(g, "M", 88, C - 60, "L", 70, .50 * C, a="plain", b="plain", least=70, most=100); curled(g, ["M", 70, .50 * C, "C", 110, .575 * C, 160, .60 * C, 212, .60 * C, "h", W, .315 * C, "v", 200, 30, "C", 100, 30, 24, .07 * C, 26, .19 * C], None, (48, -1, 165), a="plain", least=70)
    def six(g): C, W = g.C, 400; k = .565 * C; curled(g, ["M", 364, .835 * C, "C", 350, .93 * C, 290, C - 30, 224, C - 30, "C", 80, C - 30, 0, .66 * C, 0, .34 * C, "C", 0, .14 * C, 80, 30, 200, 30, "h", W, .30 * C, "v", 212, k, "C", 120, k, 40, .50 * C, 4, .36 * C], (38, -1, 150), b="fine")
    def nine(g):
        six(g); n = g.notes.pop(); g.notes.append(("quill", np.array([400, g.C]) - n[1], *n[2:]))
    def seven(g): C = g.C; curled(g, ["M", 6, .80 * C, "C", 16, .92 * C, 70, C - 54, 160, C - 56, "C", 230, C - 58, 330, C - 80, 404, C - 34], (40, 1, 150), b="plain", least=100); q(g, "M", 398, C - 40, "C", 300, .66 * C, 200, .40 * C, 190, 0, a="plain", most=146, least=70)
    def eight(g): C, W = g.C, 400; k = .56 * C; q(g, "M", W / 2, C - 30, "h", W - 30, (C + k) / 2 - 12, "v", W / 2, k, "h", 30, (C + k) / 2 - 12, "v", W / 2, C - 30, "Z"); q(g, "M", W / 2, k, "h", W, k / 2 + 14, "v", W / 2, 30, "h", 0, k / 2 + 14, "v", W / 2, k, "Z")
    def capA(g): C = g.C; q(g, "M", 236, C, "L", 520, 0); q(g, "M", 262, C - 90, "C", 210, .50 * C, 150, .16 * C, 96, .07 * C, a="plain", b="plain", least=62); roll(g, 98, .075 * C, 232, 66, -1, 250); q(g, "M", 140, .27 * C, "L", 420, .27 * C, a="plain", b="plain", least=74); return "dd"
    def capE(g): C = g.C; q(g, "M", 0, C, "L", 0, 0); [q(g, "M", 0, y, "L", x, y, a="plain", least=84) for y, x in ((C - 52, 350), (.51 * C, 300), (52, 370))]; return "sd"
    def capF(g): C = g.C; q(g, "M", 0, C, "L", 0, 0); [q(g, "M", 0, y, "L", x, y, a="plain", least=84) for y, x in ((C - 52, 350), (.49 * C, 290))]; return "sd"
    def capD(g): C = g.C; W = 510; q(g, "M", 0, C, "L", 0, 0); q(g, "M", 0, C - 32, "L", W * .40, C - 32, "h", W, C / 2, "v", W * .40, 32, "L", 0, 32, a="plain", b="plain"); return "so"
    def zed(g): X = g.X; q(g, "M", 14, X - 110, "C", 20, X - 34, 70, X - 36, 140, X - 36, "L", 324, X - 36, a="ball", b="plain", least=72); q(g, "M", 316, X - 44, "L", 10, 44, a="plain", b="plain", least=62); q(g, "M", 0, 36, "L", 250, 36, "C", 300, 36, 330, 50, 338, 118, a="plain", b="fine", least=72); return "dd"
    def capL(g): C = g.C; q(g, "M", 0, C, "L", 0, 0); q(g, "M", 0, 46, "C", 110, 20, 250, 20, 320, 60, "C", 350, 80, 360, 110, 362, 160, a="plain", b="fine", least=88); return "sd"
    def capT(g): C = g.C; q(g, "M", 236, C - 40, "L", 236, 0, a="plain"); q(g, "M", 20, C - 150, "C", 30, C - 70, 70, C - 42, 130, C - 44, "C", 220, C - 48, 300, C - 80, 400, C - 58, "C", 440, C - 48, 462, C - 20, 470, C + 24, a="ball", b="fine", least=88); return "dd"
    def capR(g): C = g.C; W = 400; k = .44 * C; q(g, "M", 0, C, "L", 0, 0); q(g, "M", 0, C - 32, "L", W * .45, C - 32, "h", W, (C + k) / 2, "v", W * .45, k, "L", 0, k, a="plain", b="plain"); q(g, "M", W * .42, k, "C", W * .62, .30 * C, W * .74, .03 * C, W * 1.0, 34, "C", W * 1.10, 28, W * 1.18, 50, W * 1.20, 96, a="plain", b="fine"); return "sd"
    def capQ(g): C = g.C; W = 545; q(g, "M", W / 2, C - 26, "h", W, C / 2, "v", W / 2, 26, "h", 0, C / 2, "v", W / 2, C - 26, "Z"); q(g, "M", W * .46, .22 * C, "C", W * .66, .22 * C, W * .70, -.10 * C, W * 1.04, -.06 * C, a="fine", b="fine", least=92); return "oo"
    def capZ(g): C = g.C; q(g, "M", 20, C - 150, "C", 30, C - 40, 110, C - 46, 200, C - 46, "L", 430, C - 46, a="ball", b="plain", least=88); q(g, "M", 420, C - 60, "L", 10, 56, a="plain", b="plain", least=74); q(g, "M", 0, 46, "L", 330, 46, "C", 390, 46, 430, 60, 440, 150, a="plain", b="fine", least=88); return "dd"
    def tee(g): X = g.X; q(g, "M", 96, X + 130, "L", 96, .24 * X, "C", 96, 40, 140, 28, 180, 28, "C", 230, 28, 256, 54, 262, 100, b="fine"); q(g, "M", 0, X - 36, "L", 246, X - 36, least=72); return "dd"
    def el(g): q(g, "M", 0, g.p.A, "L", 0, .24 * g.X, "C", 0, 50, 24, 28, 64, 28, "C", 96, 28, 120, 44, 130, 80, b="fine"); return "sd"
    def eye(g): X = g.X; q(g, "M", 0, X, "L", 0, .24 * X, "C", 0, 50, 24, 28, 64, 28, "C", 96, 28, 120, 44, 130, 80, b="fine"); g.dotAt(0, X + 128); return "sd"
    def ay(g): X = g.X; W = 330; q(g, "M", 40, .755 * X, "C", 50, .92 * X, 100, X - 26, 170, X - 26, "h", W, .64 * X, "L", W, .20 * X, "C", W, 60, W + 20, 30, W + 62, 34, "C", W + 82, 36, W + 96, 50, W + 102, 76, a="ball", b="fine"); q(g, "M", W, .57 * X, "C", W * .6, .56 * X, 0, .50 * X, 0, .26 * X, "C", 0, 70, 60, 24, 130, 24, "C", 220, 24, W, .14 * X, W, .32 * X, a="plain", b="plain"); return "od"
    def why(g): X, D = g.X, g.p.D; q(g, "M", 0, X, "L", 206, .06 * X, b="plain"); q(g, "M", 390, X, "C", 330, .60 * X, 250, .02 * X, 170, D * .55, "C", 140, D * .9, 80, D + 40, 24, D * .70, b="ball", least=66); return "dd"
    def shout(g): C = g.C; g.dotAt(0, 74); q(g, "M", 0, C, "L", 0, .30 * C, b="fine", most=128); return "ss"
    return {"0": zero, "1": one, "2": two, "3": three, "4": four, "5": five, "6": six, "7": seven, "8": eight, "9": nine, "A": capA, "E": capE, "F": capF, "L": capL, "T": capT, "R": capR, "Q": capQ, "Z": capZ, "t": tee, "l": el, "i": eye, "a": ay, "y": why, "!": shout, "D": capD, "z": zed}

def fableSymbols():
    def plaque(x0, y0, x1, y1, r_=2.6):
        """A box whose corners are scooped out, as on a storybook's label."""
        return minus(shut([(x0, y0), (x1, y0), (x1, y1), (x0, y1)]), joined([discOf(x, y, r_) for x in (x0 - .5, x1 + .5) for y in (y0 - .5, y1 + .5)]))
    own, pen, off_ = framed(plaque, 1.1, "round")
    def quill(*lines, thick=3.2, thin=1.6, tip=22, flare=.3, ball=None): return quilled([("quill", sq(l[0]), l[1], l[2], (l[3] if len(l) > 3 else thick) * U, (l[4] if len(l) > 4 else thin) * U) for l in lines], thick * U, thin * U, tip, flare, (ball or thick * .5) * U)
    def star_(x, y, r_, n=5, deep=.5): return star(x * U, 850 - y * U, r_ * U, n, deep)
    def off(g): crossed(g, quill((SLASH, "fine", "fine", 3.0, 3.0)), 2.6, 1.0)
    def horned(cx, cy, r_, a, w, tip_=.24):
        """A bow like a thin moon: full in its middle, fine at its ends."""
        P = dense(beziers(sq(bowAt(cx, cy, r_, *a)))[0][0]); m = np.linspace(-1, 1, len(P)); return traced(stroke(P, w * U / 2 * (tip_ + (1 - tip_) * np.sqrt(np.clip(1 - m * m, 0, 1)))))
    def wifi(g, k):
        n = 4 if k == "off" else steps(k); g.add(star_(12, 19.2, 3.9), n < 1); g.add(horned(12, 20.4, 8.5, (143, 37), 4.2), n < 2); g.add(horned(12, 20.4, 14.6, (137, 43), 4.6), n < 3)
        if k == "off": off(g)
    def mobile(g, k):
        for i in range(4): x = 3.2 + i * 5.87; g.add(quill((("M", x, 21.4, "L", x, 15.0 - i * 4.0), "flat", "flat", 3.5, 3.5), flare=.28), steps(k) <= i)
    def blue(g, k):
        g.add(quill((("M", 12, 1.6, "L", 12, 22.4), "flat", "flat", 2.7, 2.7), (("M", 12, 2.8, "L", 17.4, 7.4, "L", 6.4, 16.8), "plain", "ball", 2.6, 1.9), (("M", 12, 21.2, "L", 17.4, 16.6, "L", 6.4, 7.2), "plain", "ball", 2.6, 1.9), ball=1.75, flare=.4))
        if k == "on": [g.add(star_(x, 12, 2.2, 4, .46)) for x in (3.0, 21.0)]
        if k == "off": off(g)
    def volume(g, k):
        n = steps(k); horn = tidy(tidyPath(sq(("M", 1.4, 8.6, "C", 2.6, 9.4, 4.6, 9.2, 6.2, 8.2, "C", 8.4, 6.8, 10.0, 5.0, 12.0, 2.2, "C", 11.2, 8.0, 11.2, 16.0, 12.0, 21.8, "C", 10.0, 19.0, 8.4, 17.2, 6.2, 15.8, "C", 4.6, 14.8, 2.6, 14.6, 1.4, 15.4, "C", 2.0, 13.0, 2.0, 11.0, 1.4, 8.6, "Z"))))
        if not n: g.add(turned(horn, 1.1, 0, 0, 1.1, (12 - 6.7 * 1.1) * U, -35)); off(g); return
        g.add(horn)
        for i, (r_, a) in enumerate(((4.4, 50), (7.6, 53), (10.6, 53))): g.add(horned(11.4, 12, r_, (-a, a), 2.8, .3), n <= i)
    def battery(g, k, charging=False):
        # a round bottle with a potion in it
        n = steps(k); glass = runny(joined([discOf(12, 15.0, 7.9), shut([(9.2, 5.0), (14.8, 5.0), (14.8, 12), (9.2, 12)])]), 20); glass = within(glass, below(5.0)); lip = traced(body(joined([shut([(7.6, 3.6), (16.4, 3.6), (16.4, 5.5), (7.6, 5.5)])]))); cork = shut([(9.9, .9), (14.1, .9), (13.7, 2.8), (10.3, 2.8)])
        y = 22.9 - 17.0 * n / 10; h = .7 if 2 < n < 9 else .35 if 0 < n < 10 else 0; potion = tidy(tidyPath(sq(("M", 2, y, "C", 7, y - 2.4 * h, 9.4, y - 1.5 * h, 12, y, "C", 14.6, y + 1.5 * h, 17, y + 2.4 * h, 22, y, "L", 22, 26, "L", 2, 26, "Z"))))
        if n: g.add(within(glass, potion) if n < 10 else glass)
        if n < 10: g.add(minus(glass, potion) if n else glass, True)
        g.add(lip); g.add(cork)
        if k == "none": cut(g, joined([pen("M", 9.6, 13.0, "L", 14.4, 17.8, w=1.9), pen("M", 14.4, 13.0, "L", 9.6, 17.8, w=1.9)]))
        if charging: b = shut([(12 + (x - 12) * .74, 14.6 + (y_ - 12) * .70) for x, y_ in BOLT]); cut(g, grown(b, 1.0 * U)); g.add(soft(b, .3 * U))
        elif n >= 5: cut(g, star_(14.6, 17.4, 1.9, 4, .44))
    def bell(g, k):
        b = tidy(tidyPath(sq(("M", 12, 3.2, "C", 8.2, 3.2, 6.6, 6.0, 6.2, 9.4, "C", 5.8, 13.4, 4.8, 15.6, 1.8, 18.4, "C", 8.4, 17.6, 15.6, 17.6, 22.2, 18.4, "C", 19.2, 15.6, 18.2, 13.4, 17.8, 9.4, "C", 17.4, 6.0, 15.8, 3.2, 12, 3.2, "Z")))); moon_ = minus(discOf(12.2, 11.4, 3.7), discOf(14.2, 10.2, 3.1)); g.add(minus(joined([b, discOf(12, 2.7, 1.6)]), moon_)); g.add(star_(12, 20.8, 2.5))
        if k == "on": d = star_(18.8, 5.0, 4.3); cut(g, grown(d, .95 * U)); g.add(d)
        if k == "off": off(g)
    def wired(g, k):
        g.add(minus(plaque(1.4, 2.2, 22.6, 21.8, 3.0), soft(shut([(6.0, 17.8), (6.0, 10.6), (8.8, 10.6), (8.8, 7.2), (15.2, 7.2), (15.2, 10.6), (18.0, 10.6), (18.0, 17.8)]), .5 * U))); [g.add(pen("M", x, 14.0, "L", x, 18.4, w=1.6, c="round")) for x in (9.0, 12.0, 15.0)]
        if k == "off": off(g)
    def mic(g, k):
        g.add(minus(tidy(tidyPath(sq(boxAt(7.8, 1.2, 16.2, 14.0, 4.19)))), star_(12, 7.0, 2.3, 4, .46))); g.add(horned(12, 9.6, 8.2, (-168, -12), 2.7, .45)); g.add(quill((("M", 12, 17.4, "L", 12, 22.6), "plain", "flat", 2.3, 2.3), flare=1.1))
        if k == "off": off(g)
    def clip(g, k):
        # a scroll, rolled up at its head and its foot
        roll_ = lambda x0, x1, y: joined([shut([(x0, y - 2.1), (x1, y - 2.1), (x1, y + 2.1), (x0, y + 2.1)]), discOf(x0, y, 2.1), discOf(x1, y, 2.1)]); page = shut([(5.0, 6.6), (19.0, 6.6), (19.0, 17.4), (5.0, 17.4)])
        g.add(roll_(4.6, 19.4, 3.6)); g.add(roll_(4.6, 19.4, 20.4)); g.add(minus(page, joined([pen("M", 8.2, 10.0, "L", 15.8, 10.0, w=1.6), pen("M", 8.2, 14.0, "L", 13.2, 14.0, w=1.6)])))
    def arrow(p):
        def f(g, k): g.add(quilled([("quill", sq(("M", *p[0], "L", *p[1])), "ball", "plain", 3.3 * U, 3.3 * U), ("quill", sq(("M", *p[1], "L", *p[2])), "plain", "ball", 3.3 * U, 3.3 * U)], 3.3 * U, 3.3 * U, ball=2.35 * U))
        return f
    def rays(cx, cy, r0, r1, n=8, w=2.1):
        out = []
        for i in range(n):
            a = 2 * math.pi * i / n; e = r1 if i % 2 == 0 else r1 - 1.3; p = lambda r_, o: (cx + r_ * math.cos(a) - o * math.sin(a), cy - r_ * math.sin(a) - o * math.cos(a)); out.append(tidy(tidyPath(sq(("M", *p(r0, -w), "C", *p(r0 + 1.4, -w * .5), *p(r0 + 2.6, -w * .25), *p(e, 0), "C", *p(r0 + 2.6, w * .25), *p(r0 + 1.4, w * .5), *p(r0, w), "C", *p(r0 + .4, w * .4), *p(r0 + .4, -w * .4), *p(r0, -w), "Z")))))
        return out
    def sun(g, k): g.add(discOf(12, 12, 4.7)); [g.add(x) for x in rays(12, 12, 5.9, 11.2)]
    def moon(g, k): g.add(soft(minus(discOf(11.0, 12.6, 9.7), discOf(15.8, 8.8, 8.0)), .3 * U)); g.add(star_(17.6, 7.6, 3.6))
    def lock(g, k):
        g.add(minus(runny(tidyPath(sq(("M", 4.2, 10.4, "L", 19.8, 10.4, "L", 21.0, 17.0, "C", 21.0, 21.0, 16.4, 22.4, 12, 22.6, "C", 7.6, 22.4, 3.0, 21.0, 3.0, 17.0, "Z"))), 12), star_(12, 16.2, 2.9))); g.add(quill((("M", 7.0, 9.6, "L", 7.0, 7.4, "v", 12, 2.8, "h", 17.0, 7.4, "L", 17.0, 9.6), "flat", "flat", 2.6, 2.6), flare=.25))
    def info(g, k): g.add(minus(discOf(12, 12, 10.4), joined([star_(12, 7.4, 2.5), quill((("M", 12, 11.0, "L", 12, 18.0), "flat", "flat", 2.3, 2.3), flare=.35)])))
    def play(g, k): g.add(runny(tidyPath(sq(("M", 5.0, 2.6, "C", 9.6, 7.4, 15.4, 10.4, 21.8, 12, "C", 15.4, 13.6, 9.6, 16.6, 5.0, 21.4, "C", 7.0, 15.6, 7.0, 8.4, 5.0, 2.6, "Z"))), 7))
    own.update({"wifi": wifi, "mobile": mobile, "bluetooth": blue, "volume": volume, "battery": battery, "charging": lambda g, k: battery(g, k, True), "bell": bell, "wired": wired, "mic": mic, "clipboard": clip, "sun": sun, "brightness": sun, "night": moon, "moon": moon, "lock": lock, "info": info, "play": play,
                "up": arrow(((4.6, 15.8), (12, 8.2), (19.4, 15.8))), "down": arrow(((4.6, 8.2), (12, 15.8), (19.4, 8.2))), "left": arrow(((15.8, 4.6), (8.2, 12), (15.8, 19.4))), "right": arrow(((8.2, 4.6), (15.8, 12), (8.2, 19.4)))})
    base = lambda: Style(symbolPen=96, soft=.9, gap=1.1)
    return symbolsOf(own, lambda g, n: flatly(base, n, lambda p: p)(g))

STYLES = [balloon(), liquid(), neon(), deco(), ribbon(), fable()]
