# Five styles from a time to come: Orbit, Hunter, Hull, Prism, Circuit.
import math
import letters, symbols
from engine import *
from symbols import Shapes, soft, outline
from depth import Look, MANY

# ---------------------------------------------------------------- tools

def turn(points, r, kind="round", closed=False, at=None):
    """A line through points whose bends are rounded or cut. A point may bring its own bend as a third number."""
    at = at or (lambda x, y: (x, y)); n = len(points); out = []
    for i, q in enumerate(points):
        x, y = q[0], q[1]; own = q[2] if len(q) > 2 else r
        if not closed and i in (0, n - 1) or own <= 0: out.append(((x, y),)); continue
        a, b = points[i - 1], points[(i + 1) % n]; la, lb = math.hypot(a[0] - x, a[1] - y), math.hypot(b[0] - x, b[1] - y)
        ends = lambda k: 1.0 if not closed and k % n in (0, n - 1) else .5
        d = min(own, la * ends(i - 1), lb * ends(i + 1)); ua, ub = ((a[0] - x) / la, (a[1] - y) / la), ((b[0] - x) / lb, (b[1] - y) / lb)
        phi = math.pi - math.acos(max(-1, min(1, ua[0] * ub[0] + ua[1] * ub[1])))
        if phi < .02: out.append(((x, y),)); continue
        k = 1 - 4 / 3 * math.tan(phi / 4) / math.tan(phi / 2); p = lambda u, l: (x + u[0] * l, y + u[1] * l)
        out.append((p(ua, d),) + ((p(ua, d * k), p(ub, d * k)) if kind == "round" else ()) + (p(ub, d),))
    path = Path(); pen = path.getPen(); pen.moveTo(at(*out[0][-1] if closed else out[0][0])); last = out[0][-1]
    for o in out[1:] + (out[:1] if closed else []):
        if math.hypot(o[0][0] - last[0], o[0][1] - last[1]) > 1e-6: pen.lineTo(at(*o[0]))
        if len(o) == 4: pen.curveTo(at(*o[1]), at(*o[2]), at(*o[3]))
        elif len(o) == 2: pen.lineTo(at(*o[1]))
        last = o[-1]
    pen.closePath() if closed else pen.endPath(); return path

def edge(points, r, kind="round", at=None): return tidy(turn(points, r, kind, True, at))

def grow(p, r, join=LineJoin.MITER_JOIN):
    q = Path(p); q.stroke(2 * r, LineCap.BUTT_CAP, join, 8); return plus(p, tidy(q))

def whole(p, least=2600):
    """Without the splinters a cut may leave."""
    out = Path(); n = out.getPen()
    for c in p.contours:
        if abs(c.area) >= least: c.draw(n)
    return out

class Hand:
    """What a style draws its letters with: lines of its own pen, solid parts, cuts."""
    def __init__(self, g, r, kind="round", cap="butt", join="miter"):
        self.g, self.r, self.kind, self.cap, self.join = g, r, kind, cap, join
    def line(self, *pts, r=None, wide=None, high=None, cap=None, join=None, closed=False, low=None, top=None, keep=False):
        s = self.g.stroked(turn(pts, self.r if r is None else r, self.kind, closed), wide, high, cap or self.cap, join or self.join)
        if low is not None or top is not None: s = within(s, rect(-900, -900 if low is None else low, 2400, 1500 if top is None else top))
        if not keep: self.g.ink.append(s)
        return s
    def box(self, x0, y0, x1, y1, r=0, keep=False):
        s = edge([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], r, self.kind)
        if not keep: self.g.ink.append(s)
        return s
    def poly(self, *pts, r=0, keep=False):
        s = edge(pts, r, self.kind)
        if not keep: self.g.ink.append(s)
        return s
    def cut(self, *shapes): [self.g.cut(s) for s in shapes]

class Sign(Shapes):
    """The same for the symbols, on their 24 squares."""
    bend, kind, cap = 3.0, "round", "butt"
    def way(self, *pts, r=None, wide=None, closed=False, cap=None, join="miter"):
        return self.g.stroked(turn(pts, self.bend if r is None else r, self.kind, closed, self.g.place), (wide or self.pen) * self.u, None, cap or self.cap, join)
    def tile(self, *pts, r=0): return edge(pts, r, self.kind, self.g.place)
    def slab(self, x0, y0, x1, y1, r=0): return self.tile((x0, y0), (x1, y0), (x1, y1), (x0, y1), r=min(r, (x1 - x0) / 2, (y1 - y0) / 2))
    def cut(self, *shapes): self.g.cut(joined(shapes))

def usual(name, kit, **more):
    """One of the usual symbols, built from the parts of a kit of its own."""
    def f(g):
        keep, was = g.p, symbols.Shapes; g.p = keep.but(symbols={}, **more); symbols.Shapes = kit
        try: symbols.draw(g, name)
        finally: g.p, symbols.Shapes = keep, was
    return f

def own_hand(drawing, mark=None, apart=0, close=None):
    """The whole alphabet, its accents and dots drawn by this style's own hand. apart: the gap kept where two parts of a letter would touch. close: by how much Æ and Œ share an upright line."""
    def f(style):
        was = letters.Drawing, letters.mark, letters.plus; letters.Drawing = drawing; letters.mark = mark or was[1]
        if apart: letters.plus = lambda a, b: was[2](a, minus(b, grow(a, apart)))
        try:
            out = letters.alphabet(style)
            g = drawing(style); letters.mark(g, "acute", False); s, wide = out["g"]; x0, _, x1, _ = s.bounds      # its comma stands above it, as Latvian has it
            out["ģ"] = (plus(s, turned(g.shape(), 1, 0, 0, 1, (x0 + x1) / 2, style.X + 45)), wide)
            if close:
                for c, a in (("Æ", "A"), ("Œ", "O")):
                    (sa, wa), (sb, wb) = out[a], out["E"]; dx = sa.bounds[2] - sb.bounds[0] - close; out[c] = (plus(sa, turned(sb, 1, 0, 0, 1, dx, 0)), dx + wb)
            return out
        finally: letters.Drawing, letters.mark, letters.plus = was
    return f

def table(f, names): return {n: (lambda g, n=n: f(g, n)) for n in names}
TENS = [str(i) for i in range(11)]
ARROW = ((8.0, 10.4), (15.6, 10.4), (15.6, 6.0), (22.6, 12), (15.6, 18.0), (15.6, 13.6), (8.0, 13.6))
ROUND = ((13.8, 4.4), (7.4, 4.4), (3.0, 8.8), (3.0, 16.4), (7.6, 21.0), (16.4, 21.0), (21.0, 16.4), (21.0, 10.8))
def arms(*spots, n=6, turned_=30):
    """The same places on each arm of a flake: (how far out, how far aside)."""
    for i in range(n):
        c, s = math.cos(math.radians(360 / n * i + turned_)), math.sin(math.radians(360 / n * i + turned_)); yield [(12 + r * c - o * s, 12 + r * s + o * c) for r, o in spots]
LETTERS = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"

# ---------------------------------------------------------------- Orbit
# Wide rounded boxes. Where a line would close there is an open gap, and the
# level lines run through.

class OrbitDrawing(Drawing):
    def dotAt(self, x, y, size=None):
        s = (size or self.wide * self.p.dotSize) / 2; self.ink.append(edge([(x - s * 1.12, y - s * .9), (x + s * 1.12, y - s * .9), (x + s * 1.12, y + s * .9), (x - s * 1.12, y + s * .9)], s * .55))

def orbit(g, c):
    small = c.isalpha() and c.islower(); C, X, A, D = g.C, g.X, g.p.A, g.p.D; h, b = g.wide / 2, g.high / 2; G = 46
    H = Hand(g, 165 if not small else 135); l = H.line; T, B = C - b, b; t = X - b; over = lambda y: y + b + G; under = lambda y: y - b - G
    def ring(W, T):                                # a closed box with a gap in either side, across from each other
        r = H.r; q = r + 6; l((0, B + q + G), (0, T), (W, T), (W, T - q)); l((W, T - q - G), (W, B), (0, B), (0, B + q))
    if c.isdigit():
        W = 440; K = .515 * C; x = W / 2
        if c == "0": ring(W, T)
        elif c == "1": l((x - 175, T), (x + 25, T, 0), (x + 25, over(B))); l((x - 175, B), (x + 25 + 175, B))
        elif c == "2": l((-h, T), (W, T), (W, K), (0, K), (0, over(B))); l((-h, B), (W + h, B))
        elif c == "3": l((-h, T), (W, T), (W, B), (-h, B)); l((W * .13, K), (W - h - G, K))
        elif c == "4": k = .29 * C; l((0, C), (0, k), (W + h, k)); l((W - 40, k), (W - 40, 0)); l((W - 40, over(k)), (W - 40, C))
        elif c == "5": l((W + h, T), (0, T), (0, over(K))); l((-h, K), (W, K), (W, B), (-h, B))
        elif c == "6": l((W + h * .6, T), (0, T), (0, B), (W, B), (W, K), (h + G, K))
        elif c == "7": l((-h, T), (W, T), (W, .56 * C, 120), (W * .40, -60), low=0)
        elif c == "8": l((24, over(K)), (24, T), (W - 24, T), (W - 24, over(K))); l((0, K, 0), (W, K, 0), (W, B), (0, B), closed=True)
        elif c == "9": k = C - K; l((-h * .6, B), (W, B), (W, T), (0, T), (0, k), (W - h - G, k))
        return "oo"
    if c == "&": l((500, .44 * C), (310, B), (0, B), (0, .36 * C), (290, .68 * C), (290, T), (70, T), (70, .66 * C), (540, -60), r=110, low=0); return "oo"
    if not small:
        W = 450; K = .5 * C
        if c == "A": k = .33 * C; l((0, over(k)), (0, T), (W, T), (W, 0)); l((0, 0), (0, k, 0), (W, k)); return "ss"
        if c == "B": W = 435; l((0, B), (0, T, 0), (W * .97, T), (W * .97, over(K))); l((0, K), (W, K), (W, B), (-h, B)); return "ss"
        if c == "C": l((W + h, T), (0, T), (0, B), (W + h, B)); return "sd"
        if c == "D": l((-h, T), (W, T), (W, B), (0, B, 0), (0, under(T))); return "ss"
        if c == "E": W = 385; l((W + h, T), (0, T), (0, B), (W + h, B)); l((h + G, K), (W + h * .5, K)); return "sd"
        if c == "F": W = 375; l((W + h, T), (0, T), (0, 0)); l((h + G, .47 * C), (W + h * .5, .47 * C)); return "sd"
        if c == "G": l((W + h, T), (0, T), (0, B), (W, B), (W, K, 0), (W * .47, K)); return "ss"
        if c == "H": l((0, 0), (0, C)); l((W, 0), (W, C)); l((h + G, K), (W, K)); return "ss"
        if c == "I": l((0, 0), (0, C)); return "ss"
        if c == "J": W = 340; l((W, C), (W, B), (-h, B)); return "ds"
        if c == "K": l((0, 0), (0, C)); l((W + 90, C + 70), (.27 * W, K, 60), (W + 90, -70), low=0, top=C); g.cut(rect(h, -10, h + G, C + 10)); return "sd"
        if c == "L": W = 360; l((0, C), (0, B), (W + h, B)); return "sd"
        if c == "M": W = 640; l((0, 0), (0, T), (W, T), (W, 0)); l((W / 2, under(T)), (W / 2, .20 * C)); return "ss"
        if c == "N": l((0, 0), (0, C)); l((W, 0), (W, C)); s = l((-90, C + 160), (W + 90, -160), low=0, top=C, keep=True, wide=g.wide * 1.02); g.add(minus(s, joined([rect(-400, -9, h + 0, C + 9), rect(W - h - G, -9, W + 400, C + 9)]))); return "ss"
        if c == "O": ring(500, T); return "ss"
        if c == "P": k = .40 * C; l((0, 0), (0, T, 0), (W, T), (W, k), (h + G, k)); return "so"
        if c == "Q": W = 490; l((W + h + 80, B), (0, B), (0, T), (W, T), (W, over(B))); return "ss"
        if c == "R": k = .42 * C; l((0, 0), (0, T, 0), (W, T), (W, k), (h + G, k)); s = l((W * .28, k + 120), (W + 50, -110), low=0, top=under(k) + 0); return "sd"
        if c == "S": l((W + h * .7, T), (0, T), (0, K), (W, K), (W, B), (-h * .7, B)); return "oo"
        if c == "T": W = 470; l((-h * .5, T), (W + h * .5, T)); l((W / 2, 0), (W / 2, under(T))); return "dd"
        if c == "U": l((0, C), (0, B), (W, B), (W, C)); return "ss"
        if c == "V": l((-60, C + 170), (W / 2 + 10, h * .9, 40), (W + 80, C + 170), top=C, low=0); return "dd"
        if c == "W": W = 640; l((0, C), (0, B), (W, B), (W, C)); l((W / 2, over(B)), (W / 2, .80 * C)); return "ss"
        if c == "X": a = l((-70, -100), (W + 70, C + 100), low=0, top=C, keep=True); s = l((-70, C + 100), (W + 70, -100), low=0, top=C, keep=True); g.add(minus(s, grow(a, G))); g.add(a); return "dd"
        if c == "Y": k = .40 * C; l((0, C), (0, k), (W, k), (W, C)); l((W / 2, 0), (W / 2, under(k))); return "ss"
        if c == "Z": l((-h * .6, T), (W + h * .6, T)); l((-h * .6, B), (W + h * .6, B)); g.add(within(l((W + 60, C + 40), (-40, -60), low=over(B), top=T, keep=True), rect(-h * .6, 0, W + h * .6, C))); return "dd"
    W = 335; K = .5 * X
    if c == "a": l((-h * .5, t), (W, t), (W, 0)); l((W - h - G, K + 18), (0, K + 18), (0, B), (W, B, 0), r=100); return "os"
    if c == "b": l((0, A), (0, 0)); l((h + G, t), (W, t), (W, B), (h + G, B)); return "ss"
    if c == "c": W = 320; l((W + h * .7, t), (0, t), (0, B), (W + h * .7, B)); return "sd"
    if c == "d": l((W, A), (W, 0)); l((W - h - G, t), (0, t), (0, B), (W - h - G, B)); return "ss"
    if c == "e": l((h + G - 10, K), (W, K, 0), (W, t), (0, t), (0, B), (W + h * .5, B)); return "so"
    if c == "f": W = 200; l((W + h * .9, A - b), (0, A - b), (0, 0), r=110); l((h + G, t), (W + h * .6, t)); l((-h - 60, t), (0, t)); return "dd"
    if c == "g": l((W, X), (W, D + b), (-h * .4, D + b)); l((W - h - G, t), (0, t), (0, B + 8), (W - h - G, B + 8)); return "ss"
    if c == "h": l((0, A), (0, 0)); l((h + G, t), (W, t), (W, 0)); return "ss"
    if c == "i": l((0, 0), (0, X)); g.dotAt(0, C - 22); return "ss"
    if c == "j": l((0, X), (0, D + b), (-150, D + b), r=90); g.dotAt(0, C - 22); return "ss"
    if c == "k": l((0, A), (0, 0)); l((W + 80, X + 70), (.24 * W, K, 50), (W + 80, -70), low=0, top=X); g.cut(rect(h, -10, h + G, X + 10)); return "sd"
    if c == "l": l((0, A), (0, B), (125, B), r=90); return "sd"
    if c == "m": W = 560; l((0, 0), (0, X)); l((h + G, t), (W, t), (W, 0)); l((W / 2 + 14, 0), (W / 2 + 14, under(t))); return "ss"
    if c == "n": l((0, 0), (0, X)); l((h + G, t), (W, t), (W, 0)); return "ss"
    if c == "o": ring(350, t); return "ss"
    if c == "p": l((0, X), (0, D)); l((h + G, t), (W, t), (W, B), (h + G, B)); return "ss"
    if c == "q": l((W, X), (W, D)); l((W - h - G, t), (0, t), (0, B), (W - h - G, B)); return "ss"
    if c == "r": l((0, 0), (0, X)); l((h + G, t), (h + G + 165, t)); return "sd"
    if c == "s": W = 300; l((W + h * .7, t), (0, t), (0, K), (W, K), (W, B), (-h * .7, B), r=92); return "oo"
    if c == "t": W = 200; l((0, C - 10), (0, B), (W + h * .7, B), r=110); l((h + G, t), (W + h * .6, t)); l((-h - 60, t), (0, t)); return "dd"
    if c == "u": l((W, X), (W, 0)); l((0, X), (0, B), (W - h - G, B)); return "ss"
    if c == "v": l((-60, X + 170), (W / 2 + 0, h * .9, 40), (W + 60, X + 170), top=X, low=0); return "dd"
    if c == "w": W = 560; l((0, X), (0, B), (W, B), (W, X)); l((W / 2, over(B)), (W / 2, X)); return "ss"
    if c == "x": a = l((-70, -100), (W + 70, X + 100), low=0, top=X, keep=True); s = l((-70, X + 100), (W + 70, -100), low=0, top=X, keep=True); g.add(minus(s, grow(a, G * .9))); g.add(a); return "dd"
    if c == "y": l((W, X), (W, D + b), (-h * .4, D + b)); l((0, X), (0, B + 8), (W - h - G, B + 8)); return "ss"
    if c == "z": W = 310; l((-h * .6, t), (W + h * .6, t)); l((-h * .6, B), (W + h * .6, B)); g.add(within(l((W + 40, X + 20), (-30, -40), low=over(B) - 6, top=t, keep=True), rect(-h * .6, 0, W + h * .6, X))); return "dd"

class OrbitSign(Sign):
    bend = 4.6
    def __init__(self, g): super().__init__(g); self.pen = 2.7; self.round = .7; self.gap = 1.5
    def pen_(self, *ops, wide=None, cap=None, mode=("round", .62)): return super().pen_(*ops, wide=wide, cap=cap or "butt", mode=mode)
    def bow(self, x, y, r, a0, a1, wide=None, cap=None): return super().bow(x, y, r, a0, a1, wide, cap or "butt")
    def disc(self, x, y, r): return self.slab(x - r, y - r, x + r, y + r, r * .74) if r > 1.3 else self.slab(x - r * 1.15, y - r * .9, x + r * 1.15, y + r * .9, r * .5)
    def slit(self, y, x0=-1, x1=25, wide=1.2): return self.slab(x0, y - wide / 2, x1, y + wide / 2)
    def slash(self):
        a, b = (3.0, 3.4), (21.0, 20.6); w = 2.5; self.g.cut(self.way(a, b, wide=w + 2 * self.gap, cap="square")); self.lit(self.way(a, b, wide=w))

def orbit_sign(g, n):
    S = OrbitSign(g); base, _, k = n.rpartition("-"); k = int(k) if k.isdigit() else -1; lit, way, slab = S.lit, S.way, S.slab; off = n.endswith("-off")
    if n.startswith("wifi"):
        k = 4 if off else k; lit(slab(9.4, 14.0, 14.6, 18.9, 1.9), k > 0)
        lit(way((6.55, 15.6), (6.55, 10.9), (17.45, 10.9), (17.45, 15.6), r=3.6), k > 1); lit(way((2.2, 12.6), (2.2, 6.6), (21.8, 6.6), (21.8, 12.6), r=5.4), k > 2)
    elif n.startswith("wired"):
        lit(slab(1.2, 3.4, 22.8, 20.6, 4.6)); S.cut(S.tile((5.4, 16.8), (5.4, 10.2), (8.6, 10.2), (8.6, 7.0), (15.4, 7.0), (15.4, 10.2), (18.6, 10.2), (18.6, 16.8), r=.7)); [lit(slab(x - .75, 13.0, x + .75, 17.2)) for x in (8.4, 12, 15.6)]
    elif n == "hotspot":
        lit(slab(9.0, 9.4, 15.0, 14.6, 2))
        for s in (-1, 1): lit(way((12 + s * 4.3, 7.0), (12 + s * 6.3, 7.0), (12 + s * 6.3, 17.0), (12 + s * 4.3, 17.0), r=2.4, wide=2.3)); lit(way((12 + s * 6.6, 3.3), (12 + s * 10.2, 3.3), (12 + s * 10.2, 20.7), (12 + s * 6.6, 20.7), r=4.0, wide=2.3))
    elif base == "mobile":
        for i in range(4): h = 4.6 + i * 4.0; x = 1.2 + i * 5.6; lit(slab(x, 20.2 - h, x + 4.8, 20.2, 1.5), k > i)
    elif n.startswith("bluetooth"):
        w = 2.6; lit(way((5.4, 17.2), (17.8, 7.6, 1.0), (12.0, 2.9, .9), (12.0, 21.1, .9), (17.8, 16.4, 1.0), (5.4, 6.8), wide=w))
        if n.endswith("on"): [lit(slab(x - 1.6, 10.8, x + 1.6, 13.2, .9)) for x in (2.6, 21.4)]
    elif base == "volume":
        cone = S.tile((1.2, 9.0), (4.6, 9.0, .6), (9.4, 4.4, 1.5), (9.4, 19.6, 1.5), (4.6, 15.0, .6), (1.2, 15.0), r=1.7)
        if k == 0: lit(turned(cone, 1.2, 0, 0, 1.2, (12 - 5.3 * 1.2) * g.u, -.2 * 350)); S.slash(); return
        lit(cone); [lit(way((x - 2.6 - i * .5, y), (x, y), (x, 24 - y), (x - 2.6 - i * .5, 24 - y), r=2.0 + i * .7, wide=2.2), k > i) for i, (x, y) in enumerate(((14.6, 9.0), (18.3, 6.1), (22.0, 3.2)))]
    elif base in ("battery", "charging") or n == "battery-none":
        k = max(k, 0); body = slab(.8, 5.8, 20.8, 18.2, 4.2); L = .8 + 2.0 * k; cells = [slab(x - .45, 5, x + .45, 19) for x in (4.8, 8.8, 12.8, 16.8)]
        if base != "charging": body = minus(body, joined(cells))
        full = slab(-1, 0, L, 24)
        if k: lit(within(body, full))
        if k < 10: lit(minus(body, full) if k else body, False)
        lit(slab(22.0, 9.2, 23.4, 14.8, .7), k >= 10)
        if base == "charging": bolt = S.tile((13.2, 2.2), (4.9, 13.2), (10.0, 13.2), (8.4, 21.8), (16.7, 10.8), (11.6, 10.8), r=.35); g.cut(grow(bolt, 1.2 * g.u)); lit(bolt)
        if n == "battery-none": g.cut(joined([way((7.4, 8.6), (14.2, 15.4), wide=2.1), way((14.2, 8.6), (7.4, 15.4), wide=2.1)]))
    elif n.startswith("bell"):
        lit(S.tile((4.6, 14.4, .6), (4.6, 2.0, 6.6), (19.4, 2.0, 6.6), (19.4, 14.4, .6))); lit(slab(1.6, 15.8, 22.4, 18.4, 1.2)); lit(slab(8.6, 19.8, 15.4, 22.4, 1.3))
        if n.endswith("on"): d = slab(15.2, 1.4, 22.6, 7.8, 2.6); g.cut(grow(d, S.gap * g.u, LineJoin.ROUND_JOIN)); lit(d)
    elif n.startswith("mic"):
        lit(minus(slab(7.6, 1.2, 16.4, 13.8, 3.9), joined([S.slit(6.0, 11.6, 25, 1.15), S.slit(9.0, 11.6, 25, 1.15)]))); lit(way((4.0, 9.4), (4.0, 17.0), (20.0, 17.0), (20.0, 9.4), wide=2.4, r=5)); lit(slab(6.4, 19.8, 17.6, 22.4, 1.2))
    elif n == "clipboard":
        clip = slab(7.4, 1.4, 16.6, 6.2, 1.9); lit(S.apart(slab(3.0, 3.4, 21.0, 22.4, 3.9), clip, 1.3)); lit(clip); S.cut(S.slit(11.7, 7.4), S.slit(15.0, 7.4), S.slit(18.3, 12.4))
    elif n in ("up", "down", "left", "right"):
        p = {"up": ((2.6, 15.9), (12, 8.1), (21.4, 15.9)), "down": ((2.6, 8.1), (12, 15.9), (21.4, 8.1)), "left": ((15.9, 2.6), (8.1, 12), (15.9, 21.4)), "right": ((8.1, 2.6), (15.9, 12), (8.1, 21.4))}[n]
        lit(way(*p, wide=3.4, r=1.6))
    elif n in ("brightness", "sun"):
        core = slab(7.0, 7.4, 17.0, 16.6, 3.5); lit(core if n == "brightness" else minus(core, S.slit(12.9, wide=1.25)))
        for a, b in (((12, .9), (12, 4.6)), ((12, 19.4), (12, 23.1)), ((.9, 12), (4.6, 12)), ((19.4, 12), (23.1, 12)), ((3.6, 4.2), (6.2, 6.6)), ((20.4, 4.2), (17.8, 6.6)), ((3.6, 19.8), (6.2, 17.4)), ((20.4, 19.8), (17.8, 17.4))): lit(way(a, b, wide=2.4))
    elif n in ("night", "moon", "sleep"):
        m = symbols.crescent(Shapes(g)); lit(minus(m, joined([S.slit(15.2, wide=1.1), S.slit(18.4, wide=1.1)])))
    elif n == "headphones":
        lit(way((3.4, 12.0), (3.4, 3.6), (20.6, 3.6), (20.6, 12.0), r=6.4)); [lit(slab(a, 13.4, a + 7.0, 21.8, 2.3)) for a in (1.6, 15.4)]
    elif n == "lock": lit(minus(slab(2.6, 11.2, 21.4, 22.2, 3.4), S.slit(16.7, 11.0))); lit(way((6.6, 9.8), (6.6, 3.1), (17.4, 3.1), (17.4, 9.8), r=4.0))
    elif n == "vpn": lit(minus(slab(1.2, 6.4, 12.4, 17.6, 4.2), slab(4.4, 10.0, 7.8, 14.0, 1.2))); lit(way((13.8, 10.6), (21.6, 10.6), (21.6, 16.0), r=0, wide=2.7)); lit(slab(16.2, 13.2, 18.8, 16.0, .4))
    elif n == "calendar":
        lit(S.tile((1.8, 8.4, .5), (1.8, 3.2), (22.2, 3.2), (22.2, 8.4, .5), r=3.6)); lit(minus(S.tile((1.8, 9.8, .5), (22.2, 9.8, .5), (22.2, 21.8), (1.8, 21.8), r=3.6), joined([slab(x - 1.35, y - 1.0, x + 1.35, y + 1.0, .6) for x, y in ((7, 13.6), (12, 13.6), (17, 13.6), (7, 17.8), (12, 17.8))])))
        g.cut(joined([slab(x - 2.2, 0, x + 2.2, 5.6, .8) for x in (7.2, 16.8)])); [lit(slab(x - 1.1, 1.4, x + 1.1, 5.0, .8)) for x in (7.2, 16.8)]
    elif n == "search": lit(way((9.6, 9.6 - 7.2), (17.2, 2.4), (17.2, 17.0), (2.4, 17.0), (2.4, 2.4), closed=True, r=5.2)); lit(way((18.0, 17.4), (22.2, 21.8), wide=3.3))
    elif n == "power": lit(way((7.0, 4.6), (2.9, 4.6), (2.9, 20.9), (21.1, 20.9), (21.1, 4.6), (17.0, 4.6), r=5.6)); lit(way((12, 1.6), (12, 12.2)))
    elif n == "settings":
        for y, x in ((4.8, 15.6), (12, 7.6), (19.2, 13.6)): bar = slab(1.2, y - 1.3, 22.8, y + 1.3, .9); knob = slab(x - 2.9, y - 2.9, x + 2.9, y + 2.9, 1.7); lit(S.apart(bar, knob, 1.1)); lit(knob)
    elif n == "drive": lit(minus(slab(3.8, 9.4, 20.2, 22.4, 3.4), S.slit(18.4, 12))); lit(minus(slab(6.6, 1.6, 17.4, 8.0, 1.2), joined([slab(9.0, 3.8, 11.0, 5.8), slab(13.0, 3.8, 15.0, 5.8)])))
    elif n == "keyboard": lit(minus(slab(.9, 4.8, 23.1, 19.2, 3.6), joined([slab(x - 1.35, 8.2, x + 1.35, 10.4, .4) for x in (5.4, 9.8, 14.2, 18.6)] + [slab(6.4, 13.4, 17.6, 15.6, .5)])))
    elif n == "camera": lit(minus(slab(.9, 5.2, 15.6, 18.8, 3.7), S.slit(9.2, 7.6))); lit(S.tile((17.1, 10.4, .5), (23.0, 6.6), (23.0, 17.4), (17.1, 13.6, .5), r=.9))
    elif n == "phone": lit(minus(slab(4.8, 1.2, 19.2, 22.8, 3.6), joined([S.slit(5.4, 9.2, 14.8), S.slit(18.6, 9.2)])))
    elif n == "mail": lit(minus(slab(1.0, 4.0, 23.0, 20.0, 3.8), way((-.6, 7.2), (12, 14.6), (24.6, 7.2), r=2, wide=1.5)))
    elif n == "fog": [lit(slab(a, y - 1.35, b, y + 1.35, 1.1)) for a, b, y in ((5.4, 21.2, 4.6), (1.4, 14.8, 9.5), (9.0, 22.6, 14.4), (3.6, 17.4, 19.3))]
    elif n == "update": lit(slab(1.6, 1.8, 22.4, 22.2, 6.6)); g.cut(joined([slab(10.8, 5.6, 13.2, 14.4), way((6.8, 11.4), (12, 16.2, .8), (17.2, 11.4), wide=2.4)]))
    elif n in ("rain", "storm", "snow", "cloud", "sun-cloud"):
        def cl(x, y, k): q = lambda *p: tuple(12 + (v - 12) * k + (x, y)[i] if i < 2 else v * k for i, v in enumerate(p)); return S.tile(q(1.2, 19.2, 4.4), q(1.2, 10.2, 4.0), q(6.6, 10.2, .4), q(6.6, 4.6, 5.0), q(17.6, 4.6, 5.0), q(17.6, 10.4, .4), q(22.8, 10.4, 4.0), q(22.8, 19.2, 4.4))
        if n == "cloud": lit(minus(cl(0, 0, 1), S.slit(14.8, 12.6)))
        elif n == "sun-cloud":
            lit(slab(4.6, 4.8, 13.6, 13.2, 3.4)); [lit(way(a, b, wide=2.0)) for a, b in (((9, .9), (9, 3.4)), ((.9, 9), (3.2, 9)), ((2.8, 3.0), (4.6, 4.7)), ((15.2, 3.0), (13.4, 4.7)))]; c = cl(2.0, 3.2, .80); g.cut(grow(c, 1.4 * g.u, LineJoin.ROUND_JOIN)); lit(c)
        else:
            c = cl(0, -3.4, .92)
            if n == "storm": b = S.tile((14.6, 9.6), (7.6, 17.6), (11.8, 17.6), (10.2, 23.2), (17.0, 15.2), (12.8, 15.2), r=.3); lit(minus(c, grow(b, 1.2 * g.u))); lit(b)
            else: lit(c); [lit(way((x + .6, 17.4), (x - 1.0, 21.6), wide=2.4) if n == "rain" else slab(x - 1.6, y - 1.4, x + 1.6, y + 1.4, .9)) for x, y in ((6.4, 18.6), (12, 21.0), (17.6, 18.6))]
    else: usual(n, OrbitSign)(g)
    if off: S.slash()

ORBIT = Style(id="orbit", name="Orbit", stem=116, bar=104, wide=1.25, X=540, A=740, D=-190, side=62, turn=("rrect", 150), dot="square", dotSize=1.12, symbolPen=108, symbolCap="butt", symbolJoin="miter", soft=.8, gap=1.5,
    letters=table(orbit, LETTERS + "&"), symbols=table(orbit_sign, symbols.NAMES), make=own_hand(OrbitDrawing, close=116),
    look=Look(upper="#f6feff", lower="#5fd4f5", glow=.28, bevel=1.0, shine=.4, back=.4, onLight=("#1787ad", "#063a5c")))

# ---------------------------------------------------------------- Hunter
# Blades and fangs: straight backs, curved edges, sharp ends, and a thin gap
# where one blade meets another.

def blade(text, at=None):
    """A shape from its corners "x,y"; "~x,y" before a corner bends the edge to it (once or twice)."""
    t = text.split(); k = next(i for i in range(len(t)) if t[i][0] != "~"); at = at or (lambda x, y: (x, y)); p = Path(); n = p.getPen(); bends = []; last = None
    for w in t[k:] + t[:k + 1]:
        v = at(*[float(x) for x in w.lstrip("~").split(",")])
        if w[0] == "~": bends.append(v); continue
        if last is None: n.moveTo(v)
        elif len(bends) == 1: c = bends[0]; n.curveTo((last[0] + (c[0] - last[0]) * 2 / 3, last[1] + (c[1] - last[1]) * 2 / 3), (v[0] + (c[0] - v[0]) * 2 / 3, v[1] + (c[1] - v[1]) * 2 / 3), v)
        elif bends: n.curveTo(*bends, v)
        elif math.hypot(v[0] - last[0], v[1] - last[1]) > 1e-6: n.lineTo(v)
        bends = []; last = v
    n.closePath(); return tidy(p)

def dagger(x, y0, y1, w=138, s=74): return "%g,%g %g,%g %g,%g %g,%g" % (x, y1 - s, x + w, y1, x + w, y0 + s, x, y0)

TOP3, LOW3 = "0,700 365,700 480,592 480,478 ~410,376 176,350 ~340,410 342,494 342,528 306,562 112,562", "0,0 380,0 496,112 496,262 ~470,352 336,388 ~356,300 356,262 356,176 316,138 112,138"
HUNT = {
    "0": ["500,700 132,700 0,566 0,14 ~140,150 142,330 142,508 196,562 330,562 ~440,575 500,700", "^500,700"],
    "1": ["176,560 322,700 322,170 176,0", "142,660 0,440 ~70,470 142,476"],
    "2": ["4,452 116,700 376,700 492,588 492,430 222,172 0,172 350,486 350,524 312,562 214,562 ~110,560 4,452", "0,0 0,138 350,138 ~460,126 520,0"],
    "3": [TOP3, LOW3],
    "4": ["166,700 314,700 164,302 390,302 ~486,290 536,164 0,164 0,292", "300,410 440,530 440,74 300,0"],
    "5": ["510,700 26,700 26,300 166,374 166,562 370,562 ~460,572 510,700", "120,446 372,446 494,330 494,118 370,0 0,0 ~50,128 130,138 314,138 354,178 354,272 316,308 120,308"],
    "6": ["490,700 146,700 0,556 0,128 122,0 372,0 ~316,126 236,138 194,138 142,186 142,506 200,562 330,562 ~436,575 490,700", "60,360 ~140,440 240,440 376,440 496,324 496,118 376,0 250,0 250,138 316,138 356,178 356,268 316,306 200,306 ~120,310 60,360"],
    "7": ["0,700 510,700 442,562 146,562 ~50,575 0,700", "286,528 436,528 146,0 ~140,260 286,528"],
    "8": ["128,700 374,700 482,598 482,470 412,368 500,268 500,112 380,0 120,0 0,112 0,268 88,368 18,470 18,598"],
    "A": ["182,700 332,700 520,0 366,72", "0,0 172,662 300,662 ~210,240 0,0", "110,262 420,262 420,136 230,136 ~140,150 80,190"],
    "B": [dagger(0, 0, 700), TOP3.replace("0,700", "40,700", 1), LOW3.replace("0,0", "40,0", 1)],
    "C": ["500,700 140,700 0,560 0,140 140,0 500,0 ~436,128 330,138 196,138 142,190 142,510 196,562 330,562 ~436,572 500,700"],
    "D": [dagger(0, 0, 700), "60,700 344,700 496,548 496,152 344,0 60,0 ~100,130 172,138 288,138 354,204 354,496 288,562 172,562 ~100,570 60,700"],
    "E": [dagger(0, 0, 700), "80,700 474,700 ~420,570 330,562 80,562", "80,420 330,420 400,350 330,282 80,282", "80,0 474,0 ~420,130 330,138 80,138"],
    "F": [dagger(0, 0, 700), "80,700 474,700 ~420,570 330,562 80,562", "80,404 330,404 400,334 330,266 80,266"],
    "G": ["500,700 140,700 0,560 0,140 140,0 340,0 ~300,130 230,138 196,138 142,190 142,510 196,562 330,562 ~436,572 500,700", "250,374 508,374 508,120 390,0 250,0 250,138 330,138 366,170 366,244 320,244"],
    "H": [dagger(0, 0, 700), dagger(356, 0, 700), "100,418 390,418 390,280 100,280"],
    "I": [dagger(0, 0, 700)],
    "J": ["230,626 370,700 370,134 240,0 0,0 ~40,130 110,138 192,138 230,178"],
    "K": [dagger(0, 0, 700), "110,316 330,700 500,700 ~330,420 110,316", "196,330 306,470 520,0 356,60"],
    "L": [dagger(0, 0, 700), "80,0 460,0 ~400,130 310,138 80,138"],
    "M": [dagger(0, 0, 700, 134), dagger(470, 0, 700, 134), "60,700 150,700 302,470 454,700 540,700 302,150"],
    "N": [dagger(0, 0, 700, 134), dagger(376, 0, 700, 134), "40,700 150,700 470,0 360,0"],
    "O": ["540,700 142,700 0,556 0,14 ~140,150 142,330 142,502 202,562 370,562 ~480,575 540,700", "^540,700"],
    "P": [dagger(0, 0, 700), "40,700 366,700 490,580 490,376 366,256 60,256 ~100,384 170,394 312,394 350,430 350,526 312,562 60,562"],
    "Q": ["540,700 142,700 0,556 0,14 ~140,150 142,330 142,502 202,562 370,562 ~480,575 540,700", "270,210 400,210 600,-110 ~440,-40 270,210", "^540,700"],
    "R": [dagger(0, 0, 700), "40,700 366,700 486,586 486,396 366,284 60,284 ~100,406 170,418 310,418 346,452 346,528 310,562 60,562", "190,250 350,250 530,0 ~420,0 356,30"],
    "S": ["496,700 124,700 8,588 8,452 ~60,352 356,300 ~160,400 150,486 150,526 188,562 330,562 ~440,572 496,700", "^500,700"],
    "T": ["0,700 520,700 ~470,570 380,562 140,562 ~50,570 0,700", "190,600 330,600 330,74 190,0"],
    "U": ["0,626 140,700 140,192 194,138 330,138 ~400,120 460,0 136,0 0,136", dagger(360, 0, 700)],
    "V": ["372,700 532,700 330,0 ~190,0 188,0 ~250,200 372,700", "0,700 156,700 ~230,420 260,60 180,60"],
    "W": ["0,700 142,700 ~180,420 226,240 300,560 420,560 ~310,300 280,0 130,0", "646,700 800,700 660,0 510,0 ~430,300 440,560 500,560 578,240"],
    "X": ["0,0 340,700 510,700 ~230,260 0,0", "0,700 160,700 520,0 356,60"],
    "Y": ["348,700 510,700 326,330 326,74 186,0 186,330", "0,700 160,700 260,470 180,300"],
    "a": [dagger(292, 0, 540, 122, 64), "340,540 116,540 0,424 0,116 116,0 340,0 340,120 166,120 122,162 122,378 166,420 340,420"],
    "b": [dagger(0, 0, 740, 122, 64), "74,540 298,540 414,424 414,116 298,0 74,0 74,120 248,120 292,162 292,378 248,420 74,420"],
    "c": ["400,540 116,540 0,424 0,116 116,0 400,0 ~352,112 266,120 166,120 122,162 122,378 166,420 266,420 ~352,428 400,540"],
    "d": [dagger(292, 0, 740, 122, 64), "340,540 116,540 0,424 0,116 116,0 340,0 340,120 166,120 122,162 122,378 166,420 340,420"],
    "e": ["250,540 116,540 0,424 0,116 116,0 404,0 ~356,108 270,116 166,116 122,158 122,382 166,424 250,424", "200,540 300,540 414,430 414,210 90,210 ~130,306 200,314 296,314 296,386 258,424 200,424"],
    "f": ["320,740 160,740 62,642 62,0 184,64 184,594 214,622 ~286,630 320,740", "-46,540 310,540 ~276,436 200,428 -20,428"],
    "g": ["292,476 414,540 414,-86 310,-190 20,-190 ~62,-84 130,-76 256,-76 292,-40", "340,540 116,540 0,424 0,130 116,14 340,14 340,132 166,132 122,174 122,378 166,420 340,420"],
    "h": [dagger(0, 0, 740, 122, 64), "74,540 296,540 408,428 408,64 286,0 286,382 248,420 74,420"],
    "i": [dagger(0, 0, 540, 122, 64)],
    "j": ["0,476 122,540 122,-86 18,-190 -160,-190 ~-126,-84 -70,-76 -36,-76 0,-40"],
    "k": [dagger(0, 0, 740, 122, 64), "90,236 280,540 430,540 ~280,330 90,236", "166,250 262,366 444,0 300,48"],
    "l": [dagger(0, 0, 740, 122, 64)],
    "m": [dagger(0, 0, 540, 122, 64), "74,540 270,540 366,444 366,64 248,0 248,396 224,420 74,420", "300,540 520,540 618,442 618,64 500,0 500,396 476,420 300,420"],
    "n": [dagger(0, 0, 540, 122, 64), "74,540 296,540 408,428 408,64 286,0 286,382 248,420 74,420"],
    "o": ["420,540 116,540 0,424 0,14 ~118,120 122,250 122,378 166,420 276,420 ~370,430 420,540", "^420,540"],
    "p": [dagger(0, -190, 540, 122, 64), "74,540 298,540 414,424 414,116 298,0 74,0 74,120 248,120 292,162 292,378 248,420 74,420"],
    "q": [dagger(292, -190, 540, 122, 64), "340,540 116,540 0,424 0,116 116,0 340,0 340,120 166,120 122,162 122,378 166,420 340,420"],
    "r": [dagger(0, 0, 540, 122, 64), "74,540 340,540 ~300,428 220,420 74,420"],
    "s": ["396,540 104,540 8,448 8,356 ~50,270 290,228 ~140,310 130,372 130,398 156,422 280,422 ~356,430 396,540", "^400,540"],
    "t": ["62,636 184,700 184,156 214,118 ~286,110 320,0 160,0 62,98", "-46,540 310,540 ~276,436 200,428 -20,428"],
    "u": [dagger(286, 0, 540, 122, 64), "0,476 122,540 122,158 160,120 340,120 340,0 112,0 0,112"],
    "v": ["282,540 420,540 270,0 150,0 ~210,200 282,540", "0,540 134,540 ~190,330 216,60 150,60"],
    "w": ["0,540 122,540 ~150,330 182,196 236,430 340,430 ~250,240 226,0 106,0", "520,540 642,540 536,0 414,0 ~350,230 360,430 410,430 466,196"],
    "x": ["0,0 260,540 412,540 ~190,210 0,0", "0,540 140,540 420,0 272,48"],
    "y": ["276,540 420,540 180,-190 40,-190 ~190,150 276,540", "0,540 136,540 ~190,330 226,90 170,40"],
}
HUNT["Z"] = ["0,700 506,700 506,578 194,172 20,172 318,562 146,562 ~50,575 0,700", "0,0 0,138 356,138 ~456,126 516,0"]
HUNT["z"] = ["0,540 410,540 410,446 166,146 0,146 238,424 122,424 ~40,434 0,540", "0,0 0,116 288,116 ~370,106 416,0"]
HUNT_SIDES = {c: "ss" for c in "abdghijmnpquHIMNGDOoQ"}; HUNT_SIDES.update({c: "sd" for c in "ceklrEFKLCBPR"}, **{c: "dd" for c in "fstvwxyzAJSTVWXYZ"})

class HunterDrawing(Drawing):
    def dotAt(self, x, y, size=None):
        s = (size or self.wide * self.p.dotSize) / 2; self.ink.append(poly([(x - s, y - s * 1.15), (x + s * .55, y - s * .75), (x + s, y + s * 1.15), (x - s * .55, y + s * .75)]))

def hunter_mark(g, name, big):
    """Accents: small fangs."""
    p = lambda t: g.ink.append(blade(t))
    if name == "acute": p("-60,14 20,150 116,150 ~40,60 -60,14")
    elif name == "grave": p("60,14 -20,150 -116,150 ~-40,60 60,14")
    elif name in ("circumflex", "caron"):
        for s in (1, -1): t = [(-124, 14), (-50, 150), (-10, 150), (-10, 84)]; t = [(x * s, y if name == "circumflex" else 164 - y) for x, y in t]; g.ink.append(poly(t))
    elif name == "tilde": p("-130,24 -76,132 20,96 60,96 130,140 76,34 -20,70 -60,70")
    elif name == "diaeresis": g.dotAt(-80, 78, 96); g.dotAt(80, 78, 96)
    elif name == "dot": g.dotAt(0, 78, 106)
    elif name == "macron": p("-136,46 -104,122 136,122 104,46")
    elif name == "breve": p("-130,150 -56,150 0,92 56,150 130,150 50,20 -50,20")
    elif name == "ring": g.add(minus(poly([(-76, 82), (0, 150), (76, 82), (0, 14)]), poly([(-34, 82), (0, 113), (34, 82), (0, 51)])))
    elif name == "double acute": p("-116,14 -56,150 28,150 ~-30,60 -116,14"); p("12,14 72,150 156,150 ~98,60 12,14")
    elif name == "cedilla": p("-30,-30 50,-30 ~110,-150 -70,-196 ~20,-120 -30,-30")
    elif name == "ogonek": p("30,-30 -50,-30 ~-110,-150 70,-196 ~-20,-120 30,-30")
    elif name == "comma": p("-40,-46 56,-46 ~40,-150 -60,-196 ~-20,-120 -40,-46")

class Blades:
    """Lays blades; a later one keeps a thin gap from those before it."""
    def __init__(self, g, gap, at=None): self.g, self.gap, self.at, self.laid = g, gap, at, []
    def put(self, *texts, on=True, keep=False):
        for t in texts:
            if t[0] == "^": W, H = [float(v) for v in t[1:].split(",")]; s = turned(self.laid[0], -1, 0, 0, -1, W, H)
            else: s = blade(t, self.at)
            if self.laid and not keep: s = minus(s, grow(joined(self.laid), self.gap)); s = whole(s, 2600 if self.at is None else 900)
            self.laid.append(s); (self.g.ink if on else self.g.dim).append(s)
        return s

def hunter(g, c):
    B = Blades(g, 34 if not (c.isalpha() and c.islower()) else 30)
    if c == "9": hunter(g, "6"); g.ink = [turned(joined(g.ink), -1, 0, 0, -1, 500, 700)]; return "oo"
    if c == "%": B.put("0,560 90,420 180,560 90,700", "330,140 420,0 510,140 420,280", "60,0 340,700 450,700 ~210,260 60,0"); g.cut(joined([poly([(x - 34, y), (x, y - 52), (x + 34, y), (x, y + 52)]) for x, y in ((90, 560), (420, 140))])); return "oo"
    if c == "&": B.put("360,700 126,700 40,612 40,520 560,0 390,0 170,250 ~160,300 180,440 172,520 172,560 200,578 270,578 ~340,590 360,700", "190,380 120,330 0,240 0,110 116,0 330,0 330,130 180,130 138,170 138,230 230,300", "430,330 580,330 ~520,120 330,0 330,130"); return "oo"
    if c == "?": B.put("4,452 116,700 340,700 450,592 450,452 ~420,360 300,300 300,240 166,190 166,340 ~300,420 310,486 310,528 276,562 200,562 ~100,560 4,452"); g.dotAt(233, 80); return "oo"
    B.put(*HUNT[c])
    if c == "8": g.cut(joined([blade("158,470 158,528 196,570 344,570 344,492 304,430 200,430"), blade("142,150 142,240 190,300 360,300 360,196 308,130 196,130"), poly([(340, 560), (362, 534), (560, 744), (538, 770)]), poly([(160, 140), (138, 166), (-60, -44), (-38, -70)])]))
    if c in "ij": g.dotAt(61, 676, 142)
    return HUNT_SIDES.get(c, "oo")

class HunterSign(Sign):
    bend = 0
    def __init__(self, g): super().__init__(g); self.pen = 2.6; self.round = 0; self.gap = 1.2
    def b(self, text, k=1.0, x=0, y=0): return blade(text, lambda a, b: self.g.place(12 + (a - 12) * k + x, 12 + (b - 12) * k + y))
    def tile(self, *pts, r=0): return poly(self.at(*pts))
    def set(self, gap=.85): return Blades(self.g, gap * self.u, self.g.place)
    def slash(self):
        a = self.b("1.6,1.0 6.0,2.0 23.0,23.4 18.4,21.6"); self.g.cut(grow(self.b("-1.6,-3 6.0,2.0 26.2,27.4 18.4,21.6"), self.gap * self.u)); self.lit(a)

def hunter_sign(g, n):
    S = HunterSign(g); base, _, k = n.rpartition("-"); k = int(k) if k.isdigit() else -1; lit, slab, tile, b, way = S.lit, S.slab, S.tile, S.b, S.way; off = n.endswith("-off")
    cutout = lambda s, *cuts: minus(s, joined(list(cuts)))
    if n.startswith("wifi"):
        k = 4 if off else k; lit(b("12,21.8 8.8,17.0 12,15.0 15.2,17.0"), k > 0)
        lit(b("4.6,16.6 7.2,11.6 12,9.6 16.8,11.6 19.4,16.6 ~16.0,13.6 12,13.3 ~8.0,13.6 4.6,16.6"), k > 1); lit(b("1.0,12.0 4.4,5.6 12,2.6 19.6,5.6 23.0,12.0 ~18.2,7.6 12,7.0 ~5.8,7.6 1.0,12.0"), k > 2)
    elif n.startswith("wired"):
        lit(cutout(b("4.6,2.4 23.0,2.4 23.0,17.6 19.4,21.6 1.0,21.6 1.0,6.4"), tile((5.4, 17.4), (5.4, 10.2), (8.6, 10.2), (8.6, 6.8), (15.4, 6.8), (15.4, 10.2), (18.6, 10.2), (18.6, 17.4)))); [lit(b("%g,12.8 %g,14.2 %g,18.0 %g,18.0" % (x - .85, x + .85, x + .85, x - .85))) for x in (8.6, 12, 15.4)]
    elif n == "hotspot":
        lit(b("12,8.8 14.7,12 12,15.2 9.3,12"))
        for s in (0, 1): [lit(z if s == 0 else turned(z, -1, 0, 0, 1, 1000, 0)) for z in (b("6.4,1.4 .8,9.0 .8,15.0 6.4,22.6 ~.8,12 6.4,1.4"), b("8.9,5.8 5.0,10.2 5.0,13.8 8.9,18.2 ~5.9,12 8.9,5.8"))]
    elif base == "mobile":
        for i in range(4): h = 5.4 + i * 4.6; x = 1.0 + i * 5.7; lit(tile((x, 21.6), (x, 21.6 - h + 2.6), (x + 4.7, 21.6 - h), (x + 4.7, 21.6)), k > i)
    elif n.startswith("bluetooth"):
        S.set(.7).put("10.6,.6 13.2,3.2 13.2,20.8 10.6,23.4", "13.0,1.4 19.8,7.4 4.6,18.6 ~9.8,11.4 15.4,7.3 12.0,4.4", "13.0,22.6 19.8,16.6 4.6,5.4 ~9.8,12.6 15.4,16.7 12.0,19.6")
        if n.endswith("on"): [lit(b("%g,12 %g,9.2 %g,12 %g,14.8" % (x - 1.6, x, x + 1.6, x))) for x in (2.4, 21.6)]
    elif base == "volume":
        cone = b("1.0,8.4 5.0,8.4 11.0,2.4 11.0,21.6 5.0,15.6 1.0,15.6")
        if k == 0: lit(turned(cone, 1.12, 0, 0, 1.12, (12 - 6.0 * 1.12) * g.u, -.12 * 350)); S.slash(); return
        lit(cone); [lit(b(t), k > i) for i, t in enumerate(("12.5,7.6 ~14.3,12 12.5,16.4 15.7,13.2 15.7,10.8", "15.3,4.6 ~18.7,12 15.3,19.4 19.6,14.2 19.6,9.8", "18.3,1.4 ~23.6,12 18.3,22.6 23.6,15.6 23.6,8.4"))]
    elif base in ("battery", "charging") or n == "battery-none":
        k = max(k, 0); body = b("4.0,5.0 21.0,5.0 21.0,15.4 17.6,19.0 .6,19.0 .6,8.6"); L = .6 + 2.04 * k; e = 1.4; full = tile((-3, -1), (L + (e if 0 < k < 10 else 0) + .0, -1), (L - (e if 0 < k < 10 else 0), 25), (-3, 25)) if k else None
        if base != "charging": body = cutout(body, *[tile((x + 1.75, 4), (x + 2.75, 4), (x - .95, 20), (x - 1.95, 20)) for x in (5.6, 10.7, 15.8)])
        if k: lit(within(body, full))
        if k < 10: lit(minus(body, full) if k else body, False)
        lit(b("22.1,8.4 23.5,9.8 23.5,13.0 22.1,14.6"), k >= 10)
        if base == "charging": z = b("15.6,1.0 4.4,13.4 9.6,13.4 6.2,23.0 17.4,10.4 12.2,10.4"); g.cut(grow(z, 1.15 * g.u)); lit(z)
        if n == "battery-none": g.cut(joined([b("6.6,8.0 9.0,8.0 15.0,16.0 12.6,16.0"), b("12.6,8.0 15.0,8.0 9.0,16.0 6.6,16.0")]))
    elif n.startswith("bell"):
        lit(b("12,.8 14.2,3.0 ~19.6,5.0 19.6,14.6 4.4,14.6 ~4.4,5.0 9.8,3.0")); lit(b("1.0,19.4 4.2,15.9 19.8,15.9 23.0,19.4 ~17.6,18.3 12,18.3 ~6.4,18.3 1.0,19.4")); lit(b("7.8,19.9 ~12,19.1 16.2,19.9 12,23.4"))
        if n.endswith("on"): d = b("19.0,.6 23.4,5.0 19.0,9.4 14.6,5.0"); g.cut(grow(d, S.gap * g.u)); lit(d)
    elif n.startswith("mic"):
        lit(cutout(b("12,.6 16.4,4.6 16.4,10.4 12,14.6 7.6,10.4 7.6,4.6"), tile((13.2, 5.0), (18, 2.6), (18, 3.8), (13.2, 6.2)), tile((13.2, 8.2), (18, 5.8), (18, 7.0), (13.2, 9.4)))); lit(b("3.2,8.6 5.8,10.6 5.8,12.4 9.8,16.4 14.2,16.4 18.2,12.4 18.2,10.6 20.8,8.6 20.8,13.6 15.4,19.0 8.6,19.0 3.2,13.6")); lit(b("12,19.6 17.4,23.4 ~12,22.4 6.6,23.4"))
    elif n == "clipboard":
        clip = b("9.0,1.0 17.4,1.0 15.4,6.4 6.6,6.4"); lit(cutout(S.apart(b("5.6,3.2 21.2,3.2 21.2,19.2 17.6,23.0 2.8,23.0 2.8,6.0"), clip, 1.15), b("6.6,10.4 18.0,10.4 16.6,12.2 6.6,12.2"), b("6.6,14.2 18.0,14.2 16.6,16.0 6.6,16.0"), b("6.6,18.0 14.0,18.0 12.6,19.8 6.6,19.8"))); lit(clip)
    elif n in ("up", "down", "left", "right"):
        s = joined([b("12,4.8 12,11.4 ~7.0,14.0 1.2,19.0 ~3.8,10.2 12,4.8"), b("12,4.8 ~20.2,10.2 22.8,19.0 ~17.0,14.0 12,11.4")]); s = cutout(s, tile((11.5, 0), (12.5, 0), (12.5, 24), (11.5, 24))); m = {"up": (1, 0, 0, 1), "down": (1, 0, 0, -1), "left": (0, 1, -1, 0), "right": (0, 1, 1, 0)}[n]
        a, b_, c_, d = m; lit(turned(s, a, b_, c_, d, 500 - a * 500 - c_ * 350, 350 - b_ * 500 - d * 350))
    elif n in ("brightness", "sun"):
        lit(b("12,6.2 16.1,7.9 17.8,12 16.1,16.1 12,17.8 7.9,16.1 6.2,12 7.9,7.9") if n == "brightness" else cutout(b("12,6.2 16.1,7.9 17.8,12 16.1,16.1 12,17.8 7.9,16.1 6.2,12 7.9,7.9"), tile((15.2, 5), (16.3, 5), (8.8, 19), (7.7, 19))))
        for i in range(8):
            r = math.radians(45 * i); e = 11.5 if i % 2 == 0 else 10.4; q = lambda d, s: (12 + d * math.cos(r) - s * math.sin(r), 12 + d * math.sin(r) + s * math.cos(r)); lit(tile(q(7.2, 1.7), q(e, -1.2), q(7.2, -1.5)))
    elif n in ("night", "moon", "sleep"): lit(cutout(b("11.0,.8 ~4.0,2.4 1.6,9.4 1.6,13.6 ~3.6,21.4 11.2,23.0 14.6,23.0 ~21.4,21.6 23.0,14.0 ~18.6,17.6 13.6,15.8 ~8.0,13.4 8.0,8.0 ~8.4,3.6 11.0,.8"), tile((8.6, 12.8), (9.7, 12.8), (5.0, 24), (3.9, 24))))
    elif n == "headphones": lit(b("2.0,14.0 2.0,9.6 8.4,1.6 15.6,1.6 22.0,9.6 22.0,14.0 18.8,12.0 18.8,10.6 14.2,5.0 9.8,5.0 5.2,10.6 5.2,12.0")); lit(b("1.6,15.6 8.4,12.4 8.4,20.0 5.8,23.0 1.6,20.4")); lit(b("22.4,15.6 15.6,12.4 15.6,20.0 18.2,23.0 22.4,20.4"))
    elif n == "lock": lit(cutout(b("4.4,10.4 21.6,10.4 21.6,19.4 18.2,23.2 2.4,23.2 2.4,12.6"), b("12,12.8 14.0,15.6 12,20.4 10.0,15.6"))); lit(b("5.4,9.2 5.4,5.8 9.6,1.0 14.4,1.0 18.6,5.8 18.6,9.2 15.4,9.2 15.4,7.0 13.0,4.2 11.0,4.2 8.6,7.0 8.6,9.2"))
    elif n == "vpn": lit(cutout(b("7.0,5.2 13.2,12 7.0,18.8 .8,12"), b("7.0,9.6 9.2,12 7.0,14.4 4.8,12"))); lit(b("13.0,10.4 23.4,10.4 23.4,17.6 20.4,15.8 20.4,13.6 18.6,13.6 18.6,16.6 15.8,15.0 15.8,13.6 14.0,13.6 14.8,12.0"))
    elif n == "calendar":
        lit(b("4.4,3.0 22.4,3.0 22.4,8.6 1.6,8.6 1.6,6.0")); lit(cutout(b("1.6,9.8 22.4,9.8 22.4,18.8 19.0,22.6 1.6,22.6"), *[b("%g,%g %g,%g %g,%g %g,%g" % (x - 1.0, y - 1.3, x + 1.9, y - 1.3, x + 1.0, y + 1.3, x - 1.9, y + 1.3)) for x, y in ((6.8, 14.0), (12, 14.0), (17.2, 14.0), (6.8, 18.4), (12, 18.4))]))
        g.cut(joined([slab(x - 2.1, 0, x + 2.1, 5.8) for x in (7.4, 16.6)])); [lit(b("%g,.8 %g,2.2 %g,5.0 %g,5.0" % (x - 1.15, x + 1.15, x + 1.15, x - 1.15))) for x in (7.4, 16.6)]
    elif n == "search": lit(cutout(b("9.6,.8 16.0,3.2 18.4,9.6 16.0,16.0 9.6,18.4 3.2,16.0 .8,9.6 3.2,3.2"), b("9.6,4.4 13.4,5.8 14.8,9.6 13.4,13.4 9.6,14.8 5.8,13.4 4.4,9.6 5.8,5.8"))); lit(b("15.4,18.2 18.2,15.4 23.4,23.4"))
    elif n == "restart": lit(b("12.4,3.0 4.6,5.8 1.4,11.0 1.4,15.0 8.4,22.6 15.6,22.6 22.6,15.0 22.6,10.4 ~19.4,14.4 14.2,18.8 9.8,18.8 5.0,13.6 ~5.0,8.0 12.4,6.4")); lit(b("13.6,.6 22.0,4.6 13.0,9.8 ~14.8,5.2 13.6,.6"))
    elif n == "leave": a = b("7.0,12 9.4,10.4 15.4,10.4 13.8,5.4 23.2,12 13.8,18.6 15.4,13.6 9.4,13.6"); lit(minus(b("5.0,2.0 13.6,2.0 11.8,5.0 11.8,19.0 13.6,22.0 5.0,22.0 1.8,18.0 1.8,6.0"), grow(a, S.gap * g.u))); lit(a)
    elif n == "user": lit(b("12,.8 17.2,4.6 16.4,9.0 12,12.6 7.6,9.0 6.8,4.6")); lit(b("1.4,23.0 4.4,16.6 9.2,14.0 12,16.0 14.8,14.0 19.6,16.6 22.6,23.0 ~12,20.6 1.4,23.0"))
    elif n == "hibernate": [lit(tile(*q)) for q in arms((1.6, 0), (6.0, -1.7), (11.4, 0), (6.0, 1.7))]; [lit(tile(*q)) for q in arms((6.6, 0), (9.0, -1.3), (10.6, 0), (9.0, 1.3), turned_=60)]
    elif n == "power": lit(b("7.8,2.4 1.4,10.0 1.4,14.6 8.6,22.4 15.4,22.4 22.6,14.6 22.6,10.0 16.2,2.4 ~18.8,8.0 18.8,13.2 14.0,18.4 10.0,18.4 5.2,13.2 ~5.2,8.0 7.8,2.4")); lit(b("10.4,2.4 13.6,.8 13.6,11.0 12,14.0 10.4,11.0"))
    elif n == "settings":
        o = []
        for i in range(8): a = 45 * i; o += [(12 + r * math.cos(math.radians(a + d)), 12 + r * math.sin(math.radians(a + d))) for r, d in ((7.6, -20), (11.3, -4), (10.6, 9), (7.6, 14))]
        lit(cutout(tile(*o), b("12,8.0 14.8,9.2 16.0,12 14.8,14.8 12,16.0 9.2,14.8 8.0,12 9.2,9.2")))
    elif n == "drive": lit(cutout(b("4.0,9.2 20.4,9.2 20.4,19.4 16.8,23.2 3.6,23.2 3.6,9.2"), tile((7.0, 19.8), (14.2, 19.8), (13.2, 18.4), (7.0, 18.4)))); lit(cutout(b("8.6,1.0 17.6,1.0 17.6,8.0 6.4,8.0 6.4,3.2"), slab(9.0, 3.8, 11.0, 5.8), slab(13.0, 3.8, 15.0, 5.8)))
    elif n == "keyboard": lit(cutout(b("4.0,4.4 23.4,4.4 23.4,16.0 20.0,19.6 .6,19.6 .6,8.0"), *[b("%g,8.0 %g,8.0 %g,10.4 %g,10.4" % (x - .9, x + 1.7, x + .9, x - 1.7)) for x in (5.4, 9.8, 14.2, 18.6)], b("6.8,13.6 18.4,13.6 17.0,16.0 5.4,16.0")))
    elif n == "camera": lit(b("4.0,4.8 15.4,4.8 15.4,15.6 12.0,19.2 .8,19.2 .8,8.4")); lit(b("16.8,12 23.4,4.8 23.4,19.2"))
    elif n == "phone": lit(cutout(b("8.0,.8 19.4,.8 19.4,19.6 16.0,23.2 4.6,23.2 4.6,4.4"), tile((9.6, 3.6), (15.2, 3.6), (14.2, 5.1), (8.6, 5.1)), tile((9.6, 19.0), (15.2, 19.0), (14.2, 20.5), (8.6, 20.5))))
    elif n == "mail": lit(b("1.0,4.0 23.0,4.0 12,14.0")); lit(b("1.0,6.0 12,16.0 23.0,6.0 23.0,16.6 19.4,20.4 1.0,20.4"))
    elif n == "note": lit(b("7.4,5.2 21.4,1.0 21.4,15.6 17.6,20.6 12.2,19.0 14.8,14.4 18.4,14.0 18.4,8.2 10.4,10.6 10.4,18.2 6.6,23.0 1.2,21.4 3.8,16.8 7.4,16.4"))
    elif n == "play": lit(b("4.0,1.0 22.8,12 4.0,23.0 ~7.6,12 4.0,1.0"))
    elif n == "pause": [lit(b("%g,4.4 %g,1.8 %g,19.6 %g,22.2" % (x, x + 5.6, x + 5.6, x))) for x in (4.4, 14.0)]
    elif n == "printer": paper = b("6.4,14.0 17.6,14.0 17.6,20.0 15.0,23.0 6.4,23.0"); lit(b("8.8,1.0 18.0,1.0 18.0,6.2 6.0,6.2 6.0,4.0")); lit(S.apart(b("4.2,7.5 23.0,7.5 23.0,16.0 20.2,19.0 1.0,19.0 1.0,11.0"), paper, 1.15)); lit(paper)
    elif n in ("update", "info"): lit(cutout(b("12,.4 20.2,3.8 23.6,12 20.2,20.2 12,23.6 3.8,20.2 .4,12 3.8,3.8"), b("10.6,6.4 13.4,4.6 13.4,11.6 17.8,11.0 12,19.2 6.2,11.0 10.6,11.6") if n == "update" else joined([b("12,4.0 14.0,6.4 12,8.8 10.0,6.4"), b("10.6,10.6 13.4,9.6 13.4,17.4 12,19.6 10.6,17.4")])))
    elif n == "warning": lit(cutout(b("12,.6 23.6,21.4 ~12,20.2 .4,21.4"), b("10.2,7.6 13.8,7.6 12,14.8"), b("12,15.0 13.5,16.8 12,18.6 10.5,16.8")))
    elif n == "shield": lit(cutout(b("12,.8 ~15.8,3.6 21.4,3.4 ~22.0,16.4 12,23.4 ~2.0,16.4 2.6,3.4 ~8.2,3.6 12,.8"), b("6.6,10.4 11.0,12.6 17.8,6.6 11.2,17.0")))
    elif n == "touchpad": lit(b("4.6,3.2 23.0,3.2 23.0,14.2 1.0,14.2 1.0,7.0")); lit(b("1.0,15.4 11.4,15.4 11.4,21.0 1.0,21.0")); lit(b("12.6,15.4 23.0,15.4 23.0,17.4 19.6,21.0 12.6,21.0"))
    elif n == "flight": lit(b("12,.4 ~14.4,3.6 14.4,8.0 23.4,16.8 ~18.0,14.4 14.2,14.4 13.8,18.4 17.4,23.2 ~14.0,21.4 12,21.4 ~10.0,21.4 6.6,23.2 10.2,18.4 9.8,14.4 ~6.0,14.4 .6,16.8 9.6,8.0 ~9.6,3.6 12,.4"))
    elif n == "fog": [lit(b("%g,%g %g,%g ~%g,%g %g,%g ~%g,%g %g,%g" % (a, y + 1.2, a + 3.0, y - 1.7, m, y - 1.2, e, y - 1.2, m, y + 1.9, a, y + 1.2))) for a, e, y in ((4.4, 22.0, 4.4), (1.0, 15.6, 9.6), (8.0, 23.0, 14.6), (3.0, 18.0, 19.8)) for m in ((a + e) / 2 + 2,)]
    elif n in ("rain", "storm", "snow", "cloud", "sun-cloud"):
        t = ".6,19.4 ~.8,11.0 6.4,10.6 ~6.8,4.2 12.6,4.0 ~18.0,4.4 18.4,9.4 ~23.0,10.4 23.4,16.0 20.0,19.4"
        if n == "cloud": lit(cutout(b(t), tile((13.8, 14.4), (15.0, 14.4), (12.6, 21), (11.4, 21))))
        elif n == "sun-cloud":
            o = lambda d, s, r: (9.0 + d * math.cos(r) - s * math.sin(r), 9.0 + d * math.sin(r) + s * math.cos(r)); lit(tile(*[o(4.9, 0, math.radians(45 * i)) for i in range(8)])); [lit(tile(o(6.1, 1.4, r), o(8.4, -.9, r), o(6.1, -1.3, r))) for r in (math.radians(45 * i) for i in (3, 4, 5, 6, 7))]; c = b(t, .80, 2.1, 3.4); g.cut(grow(c, S.gap * g.u)); lit(c)
        else:
            c = b(t, .92, 0, -3.8)
            if n == "storm": z = b("15.8,7.8 6.4,17.6 11.4,17.6 8.6,23.5 18.0,14.4 13.0,14.4"); lit(minus(c, grow(z, 1.15 * g.u))); lit(z)
            else: lit(c); [lit(b("%g,16.8 %g,16.8 %g,22.8" % (x - .8, x + 2.0, x - 1.8)) if n == "rain" else b("%g,%g %g,%g %g,%g %g,%g" % (x, y - 2.1, x + 1.8, y, x, y + 2.1, x - 1.8, y))) for x, y in ((6.0, 18.9), (12, 21.0), (18.0, 18.9))]
    if off: S.slash()

HUNTER = Style(id="hunter", name="Hunter", stem=138, bar=138, wide=1.05, X=540, A=740, D=-190, side=46, turn=("cut", 110), dotSize=1.0, symbolPen=108, symbolCap="butt", symbolJoin="miter", soft=0, gap=1.2, corner="cut", over=0,
    letters=table(hunter, LETTERS + "%&?"), symbols=table(hunter_sign, symbols.NAMES), make=own_hand(HunterDrawing, hunter_mark, 30),
    look=Look(upper="#ffd27a", lower="#ff3a1a", glow=.5, bevel=.85, rim=.8, shine=.5, back=.45, shade=.5, onLight=("#d2371a", "#6d0c08")))

# ---------------------------------------------------------------- Hull
# Every letter is a heavy steel plate with cut corners. Slots open it, and thin
# bridges along its middle keep the plate apart as a stencil does.

def plate(x0, y0, x1, y1, tl=0, tr=0, br=0, bl=0):
    p = []
    for x, y, c, sx, sy in ((x0, y0, bl, 1, 1), (x1, y0, br, -1, 1), (x1, y1, tr, -1, -1), (x0, y1, tl, 1, -1)):
        a, b = (x + sx * c, y), (x, y + sy * c); p += [(x, y)] if not c else ([b, a] if (sx > 0) == (sy > 0) else [a, b])
    return poly(p)

class HullDrawing(Drawing):
    def dotAt(self, x, y, size=None):
        s = (size or self.wide * self.p.dotSize) / 2; c = s * .5; self.ink.append(plate(x - s, y - s, x + s, y + s, c, c, c, c))

def hull(g, c):
    C, X, A, D = g.C, g.X, g.p.A, g.p.D; small = c.isalpha() and c.islower(); sl = 46; add = g.add
    def out(shape, *cuts): g.add(minus(shape, joined(list(cuts))) if cuts else shape)
    def mid(x, y0, y1): return rect(x - sl / 2, y0, x + sl / 2, y1)      # a bridge
    if c.isalnum() and not small:
        W, v, b, k = 560, 182, 148, 122; m = W / 2; y1, y2, y3, y4 = b, (C - b) / 2, (C + b) / 2, C - b; r = W - v; e = 34
        slot = lambda x0, y0, x1, y1: plate(x0, y0, x1, y1, e, e, e, e)
        all4 = plate(0, 0, W, C, k, k, k, k); nick = lambda x, s, y=C / 2, d=52: poly([(x - s * 2, y - d - s * 0), (x + s * d, y), (x - s * 2, y + d)])
        if c == "0": out(all4, slot(v, y1, r, y4), mid(m, -9, 200), mid(m, 500, 709)); return "oo"
        if c == "1": out(poly([(196, b + sl), (196 + v, b + sl), (196 + v, C), (190, C), (40, 556), (40, 440), (196, 440)])); add(plate(20, 0, 554, b, 0, 0, 60, 60)); return "oo"
        if c == "2": out(plate(0, 0, W, C, 60, k, 0, 0), plate(-9, y3, r, y4, 0, e, 0, 0), plate(v, y1, W + 9, y2, 0, 0, 0, e), poly([(W - k, y2), (W + 9, y2 - 9), (W + 9, y2 + k)]), poly([(-9, y3 + 9), (-9, y3 - k - 9), (k, y3)]), mid(m, y2 - 9, y3 + 9)); return "oo"
        if c == "3": out(plate(0, 0, W, C, 60, k, k, 60), plate(-9, y3, r, y4, 0, e, 0, 0), plate(-9, y1, r, y2, 0, 0, e, 0), rect(-9, y2 - 9, 100, y3 + 9), nick(W, -1), mid(m + 10, y2 - 9, y3 + 9)); return "oo"
        if c == "4": q = 128; out(poly([(0, C), (v, C), (v, q + b), (330, q + b), (330, C), (330 + v, C), (330 + v, 0), (330, 0), (330, q), (70, q), (0, q + 70)])); g.cut(mid(256, q - 9, q + b + 9)); add(plate(330 + v - 2, q, 580, q + b)); return "oo"
        if c == "5": out(plate(0, 0, W, C, 0, 0, k, 60), plate(v, y3, W + 9, y4, 0, 0, 0, 0), plate(-9, y1, r, y2, 0, e, e, 0), poly([(W - k, y3), (W + 9, y3 + 9), (W + 9, y3 - k)]), mid(m, y2 - 9, y3 + 9)); return "oo"
        if c in "69":
            p = minus(all4, joined([plate(v, y3, W + 9, y4, e, 0, 0, 0), slot(v, y1, r, y2), poly([(W - 90, y3 + 9), (W + 9, y3 + 9), (W + 9, y3 - 90 - 9), (W, y3 - 90), (W - 90, y3)]), mid(m, -9, y1 + 9)])); add(p if c == "6" else turned(p, -1, 0, 0, -1, W, C)); return "oo"
        if c == "7": out(poly([(0, C), (W - 60, C), (W, C - 60), (W, y4 - 40), (352, 0), (150, 0), (352, y4), (0, y4)]), mid(210, y4 - 9, C + 9)); return "oo"
        if c == "8": out(all4, slot(v, y1, r, y2), slot(v, y3, r, y4), mid(m, -9, y1 + 9), mid(m, y4 - 9, C + 9), nick(0, 1, d=44), nick(W, -1, d=44)); return "oo"
        s1 = lambda y0, y1: rect(v, y0, v + sl, y1)     # a bridge beside the stem
        if c == "A": out(plate(0, 0, W, C, 170, 170, 0, 0), plate(v, 372, r, y4, 50, 50, 0, 0), rect(v, -9, r, 372 - b), mid(m, y4 - 9, C + 9)); return "ss"
        if c == "B": out(plate(0, 0, W, C, 0, k, k, 0), rect(v, y1, r, y2), rect(v, y3, r, y4), nick(W, -1, d=44), s1(-9, y1 + 9), s1(y4 - 9, C + 9), s1(y2 - 9, y3 + 9)); return "ss"
        if c in "CG":
            out(all4, slot(v, y1, r, y4), *([rect(r - 40, 262, W + 9, 438)] if c == "C" else [rect(r - 40, 380, W + 9, 470)]), mid(m, -9, 200), mid(m, 500, 709))
            if c == "G": add(rect(m + 14, 380 - b * .9, W - 40, 380))
            return "ss"
        if c == "D": W = 570; out(plate(0, 0, W, C, 0, 170, 170, 0), plate(v, y1, W - v, y4, 0, 50, 50, 0), s1(-9, y1 + 9), s1(y4 - 9, C + 9)); return "ss"
        if c in "EF": W = 490 if c == "E" else 480; low = y1 if c == "E" else -9; out(plate(0, 0, W, C, 0, 0, 0, 0), rect(v, low, W + 9, y2), rect(v, y3, W + 9, y4), rect(W - 46, y2 - 9, W + 9, y3 + 9), s1(y2 - 9, y3 + 9)); return "sd"
        if c == "H": out(rect(0, 0, W, C), rect(v, -9, r, y2), rect(v, y3, r, C + 9), mid(m, y2 - 9, y3 + 9)); return "ss"
        if c == "I": add(plate(0, 0, v, C, 50, 0, 50, 0)); return "ss"
        if c == "J": W = 470; out(plate(0, 0, W, C, 0, 0, k, k), plate(v - 30, y1, W - v, C + 9, 0, 0, e, e), rect(-9, 270, v, C + 9), mid(W / 2 - 14, -9, y1 + 9)); return "ds"
        if c == "K": add(rect(0, 0, v, C)); add(poly([(v + sl, 290), (v + sl, 410), (380, C), (600, C), (400, 350), (600, 0), (380, 0)])); return "sd"
        if c == "L": W = 480; out(poly([(0, 0), (W, 0), (W, b), (v, b), (v, C), (0, C)]), s1(-9, b + 9)); return "sd"
        if c == "M": W = 780; out(plate(0, 0, W, C, k, k, 0, 0), rect(v, -9, 299, y4), rect(481, -9, W - v, y4), rect(290, -9, 490, 150), mid(240, y4 - 9, C + 9), mid(540, y4 - 9, C + 9)); return "ss"
        if c == "N": W = 600; W = 640; add(rect(0, 0, v, C)); add(rect(W - v, 0, W, C)); add(poly([(v + sl, C), (v + sl + 84, C), (W - v - sl, 236), (W - v - sl, 0), (W - v - sl - 84, 0), (v + sl, 464)])); return "ss"
        if c == "O": W = 620; m = W / 2; out(plate(0, 0, W, C, 150, 150, 150, 150), plate(v, y1, W - v, y4, 50, 50, 50, 50), mid(m, -9, 200), mid(m, 500, 709)); return "ss"
        if c == "P": out(plate(0, 0, W, C, 0, k, 0, 0), plate(v, 372, r, y4, 0, e, e, 0), rect(v, -9, W + 9, 372 - b), poly([(W - k, 372 - b - 9), (W + 9, 372 - b - 9), (W + 9, 372 - b + k), (W, 372 - b + k), (W - k + 0, 372 - b)]), s1(y4 - 9, C + 9), s1(372 - b - 9, 381)); return "so"
        if c == "Q": W = 620; m = W / 2; out(plate(0, 0, W, C, 150, 150, 0, 150), plate(v, y1, W - v, y4, 50, 50, 50, 50), mid(m, -9, 200), mid(m, 500, 709), rect(0, 0, 1, 1)); add(plate(m + sl / 2 + 60, -110, W, 40, 0, 0, 60, 60)); return "ss"
        if c == "R": q = 372 - b; out(plate(0, 0, W, C, 0, k, 0, 0), plate(v, 372, r, y4, 0, e, e, 0), poly([(v, -9), (r - 10, -9), (r - 100, q), (v, q)]), poly([(W + 40, 180), (W - 70, 270), (W + 9, 350)]), s1(y4 - 9, C + 9), s1(-9, 381)); return "ss"
        if c == "S": out(plate(0, 0, W, C, k, 60, k, 60), plate(v, y3, W + 9, y4, e, 0, 0, 0), plate(-9, y1, r, y2, 0, 0, e, 0), poly([(W - k, y3), (W + 9, y3 + 9), (W + 9, y3 - k)]), poly([(-9, y2 - 9), (-9, y2 + k), (k, y2)]), mid(m, y2 - 9, y3 + 9)); return "oo"
        if c == "T": m = 280; add(poly([(m - v / 2, 0), (m + v / 2, 0), (m + v / 2, C), (m - v / 2, C)])); add(plate(0, y4, m - v / 2 - sl, C, 50, 0, 0, 0)); add(plate(m + v / 2 + sl, y4, 560, C, 0, 50, 0, 0)); return "dd"
        if c == "U": out(plate(0, 0, W, C, 0, 0, k, k), plate(v, y1, r, C + 9, 0, 0, e, e), mid(m, -9, 200)); return "ss"
        if c == "V": out(poly([(0, C), (196, C), (300, 250), (404, C), (600, C), (420, 0), (180, 0)]), mid(300, -9, 400)); return "dd"
        if c == "W": W = 780; out(plate(0, 0, W, C, 0, 0, k, k), rect(v, y1, 299, C + 9), rect(481, y1, W - v, C + 9), rect(290, C - 150, 490, C + 9), mid(240, -9, y1 + 9), mid(540, -9, y1 + 9)); return "ss"
        if c == "X": out(poly([(0, 0), (206, 0), (290, 195), (374, 0), (580, 0), (412, 350), (580, C), (374, C), (290, 505), (206, C), (0, C), (168, 350)]), mid(290, 100, 600)); return "dd"
        if c == "Y": out(poly([(0, C), (200, C), (290, 480), (380, C), (580, C), (290 + v / 2, 300), (290 + v / 2, 0), (290 - v / 2, 0), (290 - v / 2, 300)]), mid(290, 256, 600), rect(100, 210, 480, 210 + sl)); return "dd"
        if c == "Z": W = 530; out(poly([(0, C), (W, C), (W, y4 - 30), (226, y1), (W, y1), (W, 0), (0, 0), (0, y1 + 30), (304, y4), (0, y4)]), mid(W / 2, y1 + 9, y4 - 9)); return "dd"
    if c == "%":
        for x, y in ((0, 380), (400, 0)): add(minus(plate(x, y, x + 280, y + 320, 80, 80, 80, 80), rect(x + 110, y + 100, x + 170, y + 220)))
        add(poly([(130, 0), (270, 0), (550, C), (410, C)])); return "oo"
    if c == "&": Hand(g, 110, "cut").line((560, .44 * C), (370, 60), (62, 60), (62, .34 * C), (372, .66 * C), (372, C - 60), (120, C - 60), (120, .64 * C), (640, -60), wide=124, high=120, low=0); return "oo"
    # Small letters: a lighter plate, or their slots would fill at a small size.
    W, v, b, k = 455, 150, 116, 92; m = W / 2; r = W - v; e = 26; y1, y2, y3, y4 = b, (X - b) / 2, (X + b) / 2, X - b; sl = 44
    s1 = lambda y0, y1, x=v: rect(x, y0, x + sl, y1); hole = plate(v, y1, r, y4, e, e, e, e)
    bowl = lambda left: out(plate(0, 0, W, X, k if left else 0, 0 if left else k, 0 if left else k, k if left else 0), hole, rect(r - sl, -9, r, X + 9) if left else rect(v, -9, v + sl, X + 9)) 
    if c == "a": out(plate(0, 0, W, X, 40, k, 0, k * .8), rect(-9, y3, r, y4), plate(v - 8, y1 - 6, r, y2 + 8, 0, 0, 0, 0), poly([(-9, y3 + 9), (-9, y3 - 70), (0, y3 - 61), (61, y3)]), rect(r - sl, y2 - 9, r, y3 + 9), rect(r - sl, -9, r, y1 + 9)); return "os"
    if c in "bd":
        bowl(c == "d"); add(rect(0, X - 2, v, A) if c == "b" else rect(r, X - 2, W, A)); return "so" if c == "b" else "os"
    if c in "pq": bowl(c == "q"); add(rect(0, D, v, 2) if c == "p" else rect(r, D, W, 2)); return "so" if c == "p" else "os"
    if c == "c": W = 430; out(plate(0, 0, W, X, k, 50, 50, k), plate(v, y1, W - 110, y4, e, 0, 0, e), rect(W - 112, 210, W + 9, X - 210), mid(m, -9, b + 9), mid(m, y4 - 9, X + 9)); return "od"
    if c == "e": out(plate(0, 0, W, X, k, k, 50, k), rect(v, y3 - 6, r, y4 + 6), rect(v, y1, W + 9, y2), mid(m, y4 - 9, X + 9), mid(m, -9, y1 + 9)); return "oo"
    if c == "f": out(plate(70, 0, 375, A, k, 0, 0, 0), rect(70 + v, -9, 384, A - b)); add(rect(0, y4, 70 + 9, X)); add(rect(70 + v - 2, y4, 350, X)); return "dd"
    if c == "t": out(plate(70, 0, 375, C, 40, 0, 0, k), rect(70 + v, b, 384, C + 9)); add(rect(0, y4, 79, X)); add(rect(70 + v - 2, y4, 350, X)); return "dd"
    if c == "g": out(plate(0, D, W, X, k, 0, k, 40), hole, rect(-9, D + b * .92, r, 0), poly([(-9, -9), (-9, k), (0, k), (k, 0), (k, -9)]), rect(r - sl, -9, r, X + 9)); return "os"
    if c == "h": add(rect(0, 0, v, A)); out(plate(v, 0, W, X, 0, k, 0, 0), plate(v - 9, -9, r, y4, 0, e, 0, 0), s1(0, X + 9)); return "ss"
    if c == "n": add(rect(0, 0, v, X)); out(plate(v, 0, W, X, 0, k, 0, 0), plate(v - 9, -9, r, y4, 0, e, 0, 0), s1(0, X + 9)); return "ss"
    if c == "u": add(rect(r, 0, W, X)); out(plate(0, 0, r, X, 0, 0, 0, k), plate(v, y1, r + 9, X + 9, 0, 0, 0, e), rect(r - sl, -9, r, X + 9)); return "ss"
    if c == "m": W = 690; out(plate(0, 0, W, X, 0, k, 0, 0), rect(v, -9, 270, y4), rect(420, -9, W - v, y4), s1(y4 - 9, X + 9), s1(y4 - 9, X + 9, 420)); return "ss"
    if c == "w": W = 690; out(plate(0, 0, W, X, 0, 0, k, k), rect(v, y1, 270, X + 9), rect(420, y1, W - v, X + 9), mid(210, -9, y1 + 9), mid(480, -9, y1 + 9)); return "ss"
    if c in "ij":
        if c == "i": add(rect(0, 0, v, X))
        else: out(plate(-150, D, v, X, 0, 0, k, 40), rect(-159, D + b * .92, 0, X + 9))
        g.dotAt(v / 2, C - 22, 146); return "ss"
    if c == "k": add(rect(0, 0, v, A)); add(poly([(v + sl, 222), (v + sl, 338), (300, X), (478, X), (330, 280), (478, 0), (300, 0)])); return "sd"
    if c == "l": add(plate(0, 0, v, A, 0, 0, 56, 0)); return "ss"
    if c == "o": W = 470; out(plate(0, 0, W, X, 105, 105, 105, 105), plate(v, y1, W - v, y4, e, e, e, e), mid(W / 2, -9, 150), mid(W / 2, X - 150, X + 9)); return "oo"
    if c == "r": add(rect(0, 0, v, X)); add(plate(v + sl, y4 - 24, 352, X, 0, 0, 0, 0)); return "sd"
    if c == "s": W = 430; m = W / 2; r = W - v; out(plate(0, 0, W, X, k, 40, k, 40), rect(v - 6, y3, W + 9, y4), rect(-9, y1, r + 6, y2), poly([(W - 70, y3 + 9), (W + 9, y3 + 9), (W + 9, y3 - 79), (W, y3 - 70), (W - 70, y3)]), poly([(70, y2 - 9), (-9, y2 - 9), (-9, y2 + 79), (0, y2 + 70), (70, y2)]), mid(m, y2 - 9, y3 + 9)); return "oo"
    if c == "v": out(poly([(0, X), (166, X), (240, 210), (314, X), (480, X), (340, 0), (140, 0)]), mid(240, -9, 350)); return "dd"
    if c == "x": out(poly([(0, 0), (172, 0), (235, 150), (298, 0), (470, 0), (338, 280), (470, X), (298, X), (235, 410), (172, X), (0, X), (132, 280)]), mid(235, 80, 480)); return "dd"
    if c == "y": add(plate(r, 0, W, X)); out(plate(0, 0, r, X, 0, 0, 0, k), plate(v, y1, r + 9, X + 9, 0, 0, 0, e), rect(r - sl, -9, r, X + 9)); out(plate(40, D, W, 2, 0, 0, k, 40), rect(31, D + b * .92, r, 11)); return "ss"
    if c == "z": W = 420; out(poly([(0, X), (W, X), (W, y4 - 20), (186, y1), (W, y1), (W, 0), (0, 0), (0, y1 + 20), (234, y4), (0, y4)]), mid(W / 2, y1 + 6, y4 - 6)); return "dd"

class HullSign(Sign):
    bend, kind = 3.0, "cut"
    def __init__(self, g): super().__init__(g); self.pen = 3.2; self.round = 0; self.gap = 1.3
    def pen_(self, *ops, wide=None, cap=None, mode=("cut", 110)): return super().pen_(*ops, wide=wide, cap="butt", mode=mode)
    def bow(self, x, y, r, a0, a1, wide=None, cap=None):
        n = max(1, round(abs(a1 - a0) / 45)); p = [(x + r * 1.04 * math.cos(math.radians(a0 + (a1 - a0) * i / n)), y - r * 1.04 * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]; return self.way(*p, r=0, wide=wide)
    def disc(self, x, y, r): c = r * .586; return self.slab(x - r, y - r, x + r, y + r, c)
    def slab(self, x0, y0, x1, y1, r=0): r = min(r, (x1 - x0) * .3, (y1 - y0) * .3); return self.tile((x0, y0), (x1, y0), (x1, y1), (x0, y1), r=r)
    def slit(self, x=12, y0=-1, y1=25, wide=1.25): return poly(self.at((x - wide / 2, y0), (x + wide / 2, y0), (x + wide / 2, y1), (x - wide / 2, y1)))
    def slash(self):
        a, b = (2.6, 3.0), (21.4, 21.0); w = 2.7; self.g.cut(self.way((0, .6), (24, 23.4), wide=w + 2 * self.gap)); self.lit(self.way(a, b, wide=w))

def hull_sign(g, n):
    S = HullSign(g); base, _, k = n.rpartition("-"); k = int(k) if k.isdigit() else -1; lit, way, slab, tile, slit = S.lit, S.way, S.slab, S.tile, S.slit; off = n.endswith("-off")
    cutout = lambda s, *cuts: minus(s, joined(list(cuts)))
    if n.startswith("wifi"):
        k = 4 if off else k; br = slit(12)
        lit(tile((9.2, 16.4), (14.8, 16.4), (14.8, 19.0), (12.9, 20.9), (11.1, 20.9), (9.2, 19.0)), k > 0)
        lit(cutout(way((5.2, 16.0), (9.0, 12.2), (15.0, 12.2), (18.8, 16.0), r=0, wide=3.9), br), k > 1); lit(cutout(way((1.9, 11.1), (7.1, 5.9), (16.9, 5.9), (22.1, 11.1), r=0, wide=3.9), br), k > 2)
    elif n.startswith("wired"):
        lit(slab(1.4, 2.0, 22.6, 22.0, 4.4)); S.cut(tile((5.2, 17.6), (5.2, 10.4), (8.4, 10.4), (8.4, 6.8), (15.6, 6.8), (15.6, 10.4), (18.8, 10.4), (18.8, 17.6))); [lit(slab(x - .95, 13.4, x + .95, 18.0)) for x in (8.4, 12, 15.6)]; S.cut(slit(12, 0, 7), slit(12, 17.4, 25))
    elif n == "hotspot":
        lit(slab(8.8, 8.8, 15.2, 15.2, 1.9))
        for s in (-1, 1): lit(way((12 + s * 3.9, 4.0), (12 + s * 9.4, 8.7), (12 + s * 9.4, 15.3), (12 + s * 3.9, 20.0), r=0, wide=3.4))
    elif base == "mobile":
        for i in range(4): h = 5.2 + i * 4.6; x = 1.0 + i * 5.7; lit(tile((x, 21.4), (x, 21.4 - h + 1.6), (x + 1.6, 21.4 - h), (x + 4.7, 21.4 - h), (x + 4.7, 21.4)), k > i)
    elif n.startswith("bluetooth"):
        w = 2.8; rune = way((5.2, 17.4), (17.6, 7.3), (12.2, 2.9), (12.2, 21.1), (17.6, 16.7), (5.2, 6.6), r=0, wide=w); lit(within(rune, slab(3.4, .8, 19.4, 23.2, 0)))
        if n.endswith("on"): [lit(slab(x - 1.5, 10.3, x + 1.5, 13.7, .9)) for x in (2.4, 21.6)]
    elif base == "volume":
        cone = tile((1.0, 8.4), (4.6, 8.4), (9.6, 3.4), (9.6, 20.6), (4.6, 15.6), (1.0, 15.6)); cone = cutout(cone, slit(5.2, 0, 25, 1.15))
        if k == 0: lit(turned(cone, 1.16, 0, 0, 1.16, (12 - 5.3 * 1.16) * g.u, -.16 * 350)); S.slash(); return
        lit(cone); [lit(way((x - 2.2, y), (x, y + 2.2), (x, 21.8 - y), (x - 2.2, 24 - y), r=0, wide=2.5), k > i) for i, (x, y) in enumerate(((13.8, 8.0), (17.8, 5.2), (21.8, 2.4)))]
    elif base in ("battery", "charging") or n == "battery-none":
        k = max(k, 0); body = slab(.8, 5.2, 20.8, 18.8, 3.4); L = .8 + 2.0 * k; full = slab(-1, 0, L, 24) if k else None
        if base != "charging": body = cutout(body, *[slit(x, 0, 25, 1.1) for x in (7.45, 14.15)])
        if k: lit(within(body, full))
        if k < 10: lit(minus(body, full) if k else body, False)
        lit(slab(21.9, 8.8, 23.5, 15.2), k >= 10)
        if base == "charging": bolt = tile((14.2, 1.6), (5.0, 13.4), (9.8, 13.4), (7.4, 22.4), (16.6, 10.6), (11.8, 10.6)); g.cut(grow(bolt, 1.2 * g.u)); lit(bolt)
        if n == "battery-none": g.cut(joined([way((7.2, 8.4), (14.4, 15.6), wide=2.4), way((14.4, 8.4), (7.2, 15.6), wide=2.4)]))
    elif n.startswith("bell"):
        lit(cutout(tile((4.6, 14.6), (4.6, 6.6), (8.8, 1.6), (15.2, 1.6), (19.4, 6.6), (19.4, 14.6)), slit(12, 0, 15))); lit(tile((1.8, 18.8), (1.8, 17.8), (4.0, 15.9), (20.0, 15.9), (22.2, 17.8), (22.2, 18.8))); lit(tile((8.4, 20.1), (15.6, 20.1), (13.4, 22.8), (10.6, 22.8)))
        if n.endswith("on"): d = slab(15.4, 1.2, 22.6, 8.4, 2.1); g.cut(grow(d, S.gap * g.u)); lit(d)
    elif n.startswith("mic"):
        lit(cutout(slab(7.6, 1.0, 16.4, 13.8, 2.6), slit(12, 0, 6.2))); lit(way((4.2, 9.2), (4.2, 13.4), (8.2, 17.2), (15.8, 17.2), (19.8, 13.4), (19.8, 9.2), r=0, wide=2.8)); lit(slab(7.0, 20.0, 17.0, 22.8)); lit(slab(10.4, 17, 13.6, 20.6))
    elif n == "clipboard":
        clip = slab(7.2, 1.2, 16.8, 6.6, 1.6); lit(S.apart(slab(2.8, 3.4, 21.2, 22.8, 3.2), clip, 1.25)); lit(clip); S.cut(slab(6.4, 10.8, 17.6, 12.5), slab(6.4, 14.4, 17.6, 16.1), slab(6.4, 18.0, 13.2, 19.7), slab(11.4, 0, 12.6, 3.4))
    elif n in ("up", "down", "left", "right"):
        p = {"up": ((2.4, 16.6), (12, 7.0), (21.6, 16.6)), "down": ((2.4, 7.4), (12, 17.0), (21.6, 7.4)), "left": ((16.6, 2.4), (7.0, 12), (16.6, 21.6)), "right": ((7.4, 2.4), (17.0, 12), (7.4, 21.6))}[n]
        up = n in ("up", "down"); lit(cutout(within(way(*p, r=0, wide=4.4), slab(.6, .6, 23.4, 23.4)), slit(12) if up else slab(-1, 11.4, 25, 12.6)))
    elif n in ("brightness", "sun"):
        core = slab(6.6, 6.6, 17.4, 17.4, 3.1); lit(core if n == "brightness" else cutout(core, slit(12)))
        lit(joined([slab(10.4, .6, 13.6, 4.8), slab(10.4, 19.2, 13.6, 23.4), slab(.6, 10.4, 4.8, 13.6), slab(19.2, 10.4, 23.4, 13.6)] + [way((12 + a * 6.2, 12 + b * 6.2), (12 + a * 8.6, 12 + b * 8.6), wide=3.2) for a in (-1, 1) for b in (-1, 1)]))
    elif n in ("night", "moon", "sleep"):
        lit(cutout(slab(1.2, 2.2, 21.8, 22.8, 6.0), tile((8.0, -1), (26, -1), (26, 16.2), (14.2, 16.2), (8.0, 10.0)), way((16, 8), (-2, 26), wide=1.25)))
    elif n == "headphones": lit(cutout(way((3.6, 13), (3.6, 8.2), (8.6, 3.2), (15.4, 3.2), (20.4, 8.2), (20.4, 13), r=0, wide=3.2), slit(12, 0, 6))); [lit(slab(a, 14.2, a + 6.8, 22.4, 1.7)) for a in (1.8, 15.4)]
    elif n == "lock": lit(cutout(slab(2.6, 11.0, 21.4, 22.8, 2.6), tile((10.0, 14.0), (14.0, 14.0), (14.0, 17), (10.0, 17)), slit(12, 16, 25))); lit(way((6.8, 9.7), (6.8, 6.4), (10.0, 3.0), (14.0, 3.0), (17.2, 6.4), (17.2, 9.7), r=0, wide=3.3))
    elif n == "vpn": lit(cutout(slab(.9, 5.8, 12.9, 18.2, 3.5), slab(4.6, 9.7, 8.2, 14.3))); lit(tile((14.2, 10.2), (23.2, 10.2), (23.2, 17.2), (20.0, 17.2), (20.0, 13.6), (18.4, 13.6), (18.4, 16.2), (15.8, 16.2), (15.8, 13.6), (14.2, 13.6)))
    elif n == "calendar":
        lit(tile((1.8, 8.6), (1.8, 5.8), (4.6, 3.0), (19.4, 3.0), (22.2, 5.8), (22.2, 8.6))); lit(cutout(tile((1.8, 9.9), (22.2, 9.9), (22.2, 19.6), (19.4, 22.4), (4.6, 22.4), (1.8, 19.6)), *[slab(x - 1.4, y - 1.2, x + 1.4, y + 1.2) for x, y in ((7, 13.8), (12, 13.8), (17, 13.8), (7, 18.2), (12, 18.2))]))
        g.cut(joined([slab(x - 2.4, 0, x + 2.4, 5.8) for x in (7.4, 16.6)])); [lit(slab(x - 1.25, 1.2, x + 1.25, 5.0)) for x in (7.4, 16.6)]
    elif n == "search": lit(cutout(slab(1.0, 1.0, 17.6, 17.6, 4.7), slab(4.3, 4.3, 14.3, 14.3, 2.7), slit(9.3, 0, 5))); lit(way((16.4, 16.4), (22.0, 22.0), wide=4.0))
    elif n == "restart": lit(way(*ROUND, r=0, wide=3.3)); lit(tile((14.8, .5), (16.4, .5), (21.6, 3.9), (21.6, 4.9), (16.4, 8.3), (14.8, 8.3)))
    elif n == "leave": a = tile(*ARROW); lit(cutout(tile((1.8, 4.6), (4.4, 2.0), (13.4, 2.0), (13.4, 22.0), (4.4, 22.0), (1.8, 19.4)), grow(a, S.gap * g.u), slit(5.0, 0, 7), slit(5.0, 17, 25))); lit(a)
    elif n == "user": lit(tile((9.6, 1.0), (14.4, 1.0), (17.4, 4.0), (17.4, 8.6), (14.4, 11.6), (9.6, 11.6), (6.6, 8.6), (6.6, 4.0))); lit(cutout(tile((6.6, 13.4), (17.4, 13.4), (22.4, 18.0), (22.4, 22.8), (1.6, 22.8), (1.6, 18.0)), slit(12, 17, 25)))
    elif n == "hibernate": [lit(way(*q, r=0, wide=2.5)) for q in arms((1.0, 0), (5.6, 0))]; [lit(way(*q, r=0, wide=2.5)) for q in arms((10.0, 3.9), (7.0, 0), (10.0, -3.9))]
    elif n == "power": lit(way((7.4, 4.4), (3.0, 8.6), (3.0, 16.4), (7.6, 21.0), (16.4, 21.0), (21.0, 16.4), (21.0, 8.6), (16.6, 4.4), r=0, wide=3.3)); lit(slab(10.35, 1.2, 13.65, 12.4))
    elif n == "settings": lit(cutout(joined([slab(3.6, 3.6, 20.4, 20.4, 4.9), slab(9.2, .8, 14.8, 23.2), slab(.8, 9.2, 23.2, 14.8), way((4.2, 4.2), (19.8, 19.8), wide=5.0), way((19.8, 4.2), (4.2, 19.8), wide=5.0)]), slab(8.3, 8.3, 15.7, 15.7, 2.1), slit(12, 0, 9), slit(12, 15, 25)))
    elif n == "drive": lit(cutout(slab(3.6, 9.2, 20.4, 22.8, 2.6), slit(12, 17, 25))); lit(cutout(slab(6.4, 1.2, 17.6, 7.9), slab(9.0, 3.6, 11.0, 5.8), slab(13.0, 3.6, 15.0, 5.8)))
    elif n == "keyboard": lit(cutout(slab(.9, 4.4, 23.1, 19.6, 3.0), *[slab(x - 1.35, 8.0, x + 1.35, 10.4) for x in (5.4, 9.8, 14.2, 18.6)], slab(6.0, 13.6, 18.0, 15.9)))
    elif n == "camera": lit(cutout(slab(.9, 4.8, 15.4, 19.2, 3.2), slit(8.2, 0, 9.4))); lit(tile((16.8, 10.4), (23.2, 5.6), (23.2, 18.4), (16.8, 13.6)))
    elif n == "phone": lit(cutout(slab(4.8, .9, 19.2, 23.1, 2.9), slab(8.8, 3.8, 15.2, 5.3), slit(12, 18.6, 25)))
    elif n == "mail": lit(tile((1.0, 9.0), (1.0, 6.6), (3.6, 4.0), (20.4, 4.0), (23.0, 6.6), (23.0, 9.0), (12, 15.0))); lit(tile((1.0, 10.6), (12, 16.6), (23.0, 10.6), (23.0, 17.6), (20.4, 20.2), (3.6, 20.2), (1.0, 17.6)))
    elif n == "note": lit(joined([slab(1.8, 14.6, 9.4, 21.8, 2.1), slab(13.0, 12.8, 20.6, 20.0, 2.1), slab(6.4, 5.0, 9.4, 18), slab(17.6, 3.0, 20.6, 16), tile((6.4, 4.6), (20.6, 1.6), (20.6, 7.0), (6.4, 10.0))])); S.cut(slit(12.4, 0, 12))
    elif n == "play": lit(cutout(tile((4.2, 1.8), (7.0, 1.8), (22.2, 11.2), (22.2, 12.8), (7.0, 22.2), (4.2, 22.2)), slit(9.6, 0, 25)))
    elif n == "pause": [lit(tile((x, 5.0), (x + 2, 3.0), (x + 6.6, 3.0), (x + 6.6, 19.0), (x + 4.6, 21.0), (x, 21.0))) for x in (3.8, 13.6)]
    elif n == "printer": lit(slab(5.6, 1.4, 18.4, 6.2)); paper = slab(6.6, 14.2, 17.4, 22.6); lit(S.apart(slab(1.2, 7.5, 22.8, 18.8, 2.7), paper)); lit(paper)
    elif n == "update": lit(slab(1.2, 1.2, 22.8, 22.8, 6.6)); g.cut(joined([slab(10.6, 5.2, 13.4, 13.6), tile((6.0, 11.8), (18.0, 11.8), (12, 18.6))]))
    elif n == "info": lit(cutout(slab(1.2, 1.2, 22.8, 22.8, 6.6), slab(10.5, 10.2, 13.5, 18.4), slab(10.5, 5.4, 13.5, 8.4)))
    elif n == "warning": lit(cutout(tile((9.8, 1.6), (14.2, 1.6), (23.4, 18.6), (23.4, 21.6), (.6, 21.6), (.6, 18.6)), slab(10.6, 7.4, 13.4, 14.2), slab(10.6, 16.0, 13.4, 18.8)))
    elif n == "shield": lit(cutout(tile((3.0, 2.0), (21.0, 2.0), (21.0, 14.6), (12, 22.8), (3.0, 14.6)), way((7.4, 10.8), (11.0, 14.4), (16.8, 7.6), r=0, wide=2.7)))
    elif n == "touchpad": lit(tile((1.4, 6.0), (4.2, 3.2), (19.8, 3.2), (22.6, 6.0), (22.6, 14.2), (1.4, 14.2))); lit(tile((1.4, 15.5), (11.35, 15.5), (11.35, 20.8), (4.2, 20.8), (1.4, 18.0))); lit(tile((12.65, 15.5), (22.6, 15.5), (22.6, 18.0), (19.8, 20.8), (12.65, 20.8)))
    elif n == "flight": lit(tile((12, .8), (14.2, 3.0), (14.2, 8.6), (23.0, 13.6), (23.0, 17.0), (14.2, 14.6), (14.2, 18.4), (17.4, 20.6), (17.4, 23.0), (12, 21.6), (6.6, 23.0), (6.6, 20.6), (9.8, 18.4), (9.8, 14.6), (1.0, 17.0), (1.0, 13.6), (9.8, 8.6), (9.8, 3.0)))
    elif n == "fog": [lit(slab(a, y - 1.6, b, y + 1.6, .9)) for a, b, y in ((5.0, 21.4, 4.0), (1.2, 15.2, 9.3), (8.8, 22.8, 14.6), (3.2, 17.6, 19.9))]
    elif n in ("rain", "storm", "snow", "cloud", "sun-cloud"):
        def cl(x, y, k): return tile(*[(12 + (a - 12) * k + x, 12 + (b - 12) * k + y) for a, b in ((.9, 17.2), (.9, 13.0), (4.0, 9.8), (6.4, 9.8), (6.4, 7.4), (9.4, 4.4), (14.6, 4.4), (18.0, 7.8), (18.0, 10.2), (20.4, 10.2), (23.1, 12.9), (23.1, 17.2), (20.6, 19.7), (3.4, 19.7))])
        if n == "cloud": lit(cutout(cl(0, 0, 1), slit(12, 13.4, 25)))
        elif n == "sun-cloud":
            lit(slab(4.2, 4.2, 13.6, 13.6, 2.7)); [lit(q) for q in (slab(7.7, .5, 10.1, 2.9), slab(.5, 7.7, 2.9, 10.1), way((2.2, 2.2), (4.2, 4.2), wide=2.5), way((15.6, 2.2), (13.6, 4.2), wide=2.5))]; c = cl(2.0, 3.4, .81); g.cut(grow(c, 1.3 * g.u)); lit(c)
        else:
            c = cl(0, -3.6, .92)
            if n == "storm": b = tile((14.8, 8.8), (7.2, 17.4), (11.6, 17.4), (9.8, 23.4), (17.2, 14.8), (12.8, 14.8)); lit(minus(c, grow(b, 1.2 * g.u))); lit(b)
            else: lit(c); [lit(tile((x - .4, 17.2), (x + 2.2, 17.2), (x + .4, 22.2), (x - 2.2, 22.2)) if n == "rain" else slab(x - 1.6, y - 1.6, x + 1.6, y + 1.6, .9)) for x, y in ((6.0, 18.8), (12, 21.2), (18.0, 18.8))]
    if off: S.slash()

HULL = Style(id="hull", name="Hull", stem=176, bar=142, wide=1.12, X=560, A=735, D=-190, side=46, turn=("cut", 110), dot="square", dotSize=.92, symbolPen=130, symbolCap="butt", symbolJoin="miter", soft=0, gap=1.3, corner="cut", over=0,
    letters=table(hull, LETTERS + "%&"), symbols=table(hull_sign, symbols.NAMES), make=own_hand(HullDrawing, close=182),
    look=Look(upper="#f4f7fa", lower="#bfa48f", metal=.42, bevel=.7, shade=.5, rim=.9, back=.6, shine=.35, shadow=.6, onLight=("#5a6675", "#33261f")))

# ---------------------------------------------------------------- Prism
# Letters cut like gems: flat facets with a hairline between them. Round
# letters are long six-cornered stones, their long sides split into triangles.

def clipped(p, a, b, off):
    """The part of a corner list that lies at least `off` to the left of the line a to b."""
    l = math.hypot(b[0] - a[0], b[1] - a[1]); n = (-(b[1] - a[1]) / l, (b[0] - a[0]) / l); d = lambda q: (q[0] - a[0]) * n[0] + (q[1] - a[1]) * n[1] - off; out = []
    for i, q in enumerate(p):
        o = p[i - 1]; dq, do = d(q), d(o)
        if (dq >= 0) != (do >= 0): t = do / (do - dq); out.append((o[0] + (q[0] - o[0]) * t, o[1] + (q[1] - o[1]) * t))
        if dq >= 0: out.append(q)
    return out

def leftwards(p): return p if sum(p[i - 1][0] * p[i][1] - p[i][0] * p[i - 1][1] for i in range(len(p))) > 0 else p[::-1]

def loosened(facets, gap):
    """Facets that touch are drawn apart: half the gap from each along a whole common edge, all of it from one that only ends there."""
    fs = [leftwards(f) for f in facets]; out = []
    def shared(a, b, c, d):
        l = math.hypot(b[0] - a[0], b[1] - a[1]); u = ((b[0] - a[0]) / l, (b[1] - a[1]) / l); s = lambda q: ((q[0] - a[0]) * u[0] + (q[1] - a[1]) * u[1], (q[0] - a[0]) * -u[1] + (q[1] - a[1]) * u[0]); (x0, y0), (x1, y1) = s(c), s(d)
        if abs(y0) > 1.5 or abs(y1) > 1.5: return 0, 0
        o = min(l, max(x0, x1)) - max(0, min(x0, x1)); return o / l, o / max(abs(x1 - x0), 1e-6)
    for i, f in enumerate(fs):
        r = list(f)
        for k in range(len(f)):
            a, b = f[k - 1], f[k]
            if math.hypot(b[0] - a[0], b[1] - a[1]) < 2: continue
            off = 0
            for j, h in enumerate(fs):
                if i == j: continue
                for m in range(len(h)):
                    if math.hypot(h[m][0] - h[m - 1][0], h[m][1] - h[m - 1][1]) < 2: continue
                    mine, its = shared(a, b, h[m - 1], h[m])
                    if mine > .05: off = max(off, gap / 2 if (mine > .9) == (its > .9) else gap if mine > .9 else 0)
            if off: r = clipped(r, a, b, off)
        out.append(r if len(r) > 2 else None)
    return out

def crossing(p, u, q, v):
    d = u[0] * v[1] - u[1] * v[0]; t = ((q[0] - p[0]) * v[1] - (q[1] - p[1]) * v[0]) / d; return (p[0] + u[0] * t, p[1] + u[1] * t)

def strip(points, w, closed=False, a=None, b=None, split=None, which=False):
    """A line as wide facets that meet in its bends; long ones become two triangles. a, b: how the ends are cut ("h" level, "v" upright)."""
    n = len(points); m = n if closed else n - 1; segs = []
    for i in range(m):
        p, q = points[i], points[(i + 1) % n]; l = math.hypot(q[0] - p[0], q[1] - p[1]); u = ((q[0] - p[0]) / l, (q[1] - p[1]) / l); segs.append((p, q, u, (-u[1] * w / 2, u[0] * w / 2), l))
    def corners(i):                                    # left and right corner at point i
        p = points[i]
        if closed or 0 < i < n - 1:
            s, t = segs[i - 1], segs[i % m]
            if abs(s[2][0] * t[2][1] - s[2][1] * t[2][0]) < 1e-3: return tuple((p[0] + k * t[3][0], p[1] + k * t[3][1]) for k in (1, -1))
            return tuple(crossing((p[0] + k * s[3][0], p[1] + k * s[3][1]), s[2], (p[0] + k * t[3][0], p[1] + k * t[3][1]), t[2]) for k in (1, -1))
        s = segs[0] if i == 0 else segs[-1]; way = a if i == 0 else b
        if not way: return tuple((p[0] + k * s[3][0], p[1] + k * s[3][1]) for k in (1, -1))
        d = {"h": (1, 0), "v": (0, 1)}.get(way, way); return tuple(crossing((p[0] + k * s[3][0], p[1] + k * s[3][1]), s[2], p, d) for k in (1, -1))
    c = [corners(i) for i in range(n)]; out = []; of = []
    for i in range(m):
        (la, ra), (lb, rb) = c[i], c[(i + 1) % n]; long_ = segs[i][4] > w * 2.45 if split is None else i in split
        if not long_: out.append([la, lb, rb, ra])
        elif i % 2: out += [[la, lb, rb], [la, rb, ra]]
        else: out += [[la, lb, ra], [ra, lb, rb]]
        of += [i] * (len(out) - len(of))
    return (out, of) if which else out

def fan(points, hub): return [[points[i - 1], points[i], hub] for i in range(len(points))]
def half(quad, k=0): a, b, c, d = quad[k:] + quad[:k]; return [[a, b, c], [a, c, d]]

class Gem:
    """Lays facets; what comes later is cut back from what lies there already."""
    def __init__(self, g, w, gap, at=None): self.g, self.w, self.gap, self.at = g, w, gap, at or (lambda x, y: (x, y)); self.u = getattr(g, "u", 1); self.laid = []
    def put(self, facets, on=True, keep=False):
        s = joined([poly([self.at(*q) for q in f]) for f in facets if f])
        if self.laid and not keep: s = minus(s, grow(joined(self.laid), self.gap * self.u)); s = whole(s, 700)
        self.laid.append(s); (self.g.ink if on else self.g.dim).append(s); return s
    def lay(self, facets, on=True, keep=False): return self.put(loosened(facets, self.gap), on, keep)
    def line(self, *pts, w=None, on=True, keep=False, late=(), low=None, top=None, **k):
        """late: segments that only end at the others and are cut back from them."""
        fs, of = strip(list(pts), w or self.w, which=True, **k); fs = loosened(fs, self.gap)
        if low is not None: fs = [f and clipped(leftwards(f), (-900, low), (900, low), 0) for f in fs]
        if top is not None: fs = [f and clipped(leftwards(f), (900, top), (-900, top), 0) for f in fs]
        self.put([f for f, i in zip(fs, of) if i not in late], on, keep)
        for i in late: self.put([f for f, j in zip(fs, of) if j == i], on)

class PrismDrawing(Drawing):
    def dotAt(self, x, y, size=None):
        s = (size or self.wide * self.p.dotSize) * .62; q = [(x - s, y), (x, y + s), (x + s, y), (x, y - s)]; self.ink += [poly(f) for f in loosened([[q[0], q[1], q[3]], [q[1], q[2], q[3]]], 22)]

def prism_mark(g, name, big):
    """Accents of small facets."""
    p = lambda *q: g.ink.append(poly(q)); u = 96
    if name == "acute": p((-40, 12), (28, 12), (92, 150), (-2, 150))
    elif name == "grave": p((40, 12), (-28, 12), (-92, 150), (2, 150))
    elif name == "circumflex": [p((-108 * s, 12), (-26 * s, 12), (-9 * s, 40), (-9 * s, 150), (-34 * s, 150)) for s in (1, -1)]
    elif name == "caron": [p((-108 * s, 150), (-26 * s, 150), (-9 * s, 122), (-9 * s, 12), (-34 * s, 12)) for s in (1, -1)]
    elif name == "tilde": p((-125, 40), (-70, 125), (-9, 125), (-9, 45)); p((125, 115), (70, 30), (9, 30), (9, 110))
    elif name == "diaeresis": g.dotAt(-u * .85, 76, 100); g.dotAt(u * .85, 76, 100)
    elif name == "dot": g.dotAt(0, 76, 108)
    elif name == "macron": [p((-125 * s, 40), (-105 * s, 110), (-9 * s, 110), (-9 * s, 40)) for s in (1, -1)]
    elif name == "breve": [p((-118 * s, 150), (-46 * s, 150), (-9 * s, 86), (-9 * s, 14), (-62 * s, 14)) for s in (1, -1)]
    elif name == "ring": g.add(joined([poly(f) for f in loosened(strip([(-34, 142), (34, 142), (68, 86), (34, 30), (-34, 30), (-68, 86)], 40, closed=True, split=()), 12)]))
    elif name == "double acute": [p((-44 + x, 12), (18 + x, 12), (76 + x, 150), (-6 + x, 150)) for x in (-74, 58)]
    elif name in ("cedilla", "ogonek"): s = 1 if name == "cedilla" else -1; p((-36 * s, -26), (36 * s, -26), (70 * s, -100), (0, -100)); p((-60 * s, -190), (22 * s, -190), (72 * s, -122), (2 * s, -122))
    elif name == "comma": p((-44, -40), (44, -40), (2, -190), (-64, -190))

def prism(g, c):
    small = c.isalpha() and c.islower(); C, X, A, D = g.C, g.X, g.p.A, g.p.D; w = 146 if not small else 126; h = w / 2; G = Gem(g, w, 23 if not small else 22); l, lay = G.line, G.lay; T, B = C - h, h; W = 396; K = C / 2
    box = lambda x0, y0, x1, y1, k=0: half([(x0, y0), (x0, y1), (x1, y1), (x1, y0)], k)
    stem = lambda x=0, y0=0, y1=C, k=0: lay(box(x - h, y0, x + h, y1, k))
    out, in_ = (1, 1.3), (1, -1.3)                 # slanting ends
    if c == "0": l((112, T), (W - 112, T), (W, K), (W - 112, B), (112, B), (0, K), closed=True); return "oo"
    if c == "1": lay(box(170, 0, 170 + w, C) + [[(170, C), (170, 492), (10, 380), (10, 560)]]); return "oo"
    if c == "2": lay(half([(-h, 0), (-h, w), (W + h - 40, w), (W + h, 0)], 1)); l((-8, 440), (100, T), (W - 110, T), (W - 8, 470), (40, -20), a="h", b="h"); return "oo"
    if c == "3": l((-50, T), (W - 116, T), (W - 14, 505), (W - 126, 352), (W, 190), (W - 116, B), (-60, B), a=out, b=in_); return "oo"
    if c == "4": x = 248; lay(box(x, 0, x + w, C) + [[(-h, 128), (-h, 128 + w), (x, 128 + w), (x, 128)], [(-h, 128 + w), (96, 128 + w), (x, 528), (x, C), (150, C)], [(x + w, 128), (x + w, 128 + w), (x + w + 62, 128 + w), (x + w + 104, 128)]]); return "oo"
    if c == "5": lay(half([(-h + 14, C - w), (-h + 14, C), (W + 42, C), (W, C - w)], 1) + [[(-h + 14, 309), (-h + 14, C - w), (h + 14, C - w), (h + 14, 309)]]); l((h - 30, 382), (W - 116, 382), (W, 230), (W - 116, B), (-62, B), b=in_); return "oo"
    if c in "69":
        l((W + 14, T), (150, T), (0, 330), (112, B), (W - 112, B), (W, 228), (W - 112, 384), (20, 384), a=out, late=(6,))
        if c == "9": g.ink = [turned(joined(g.ink), -1, 0, 0, -1, W, C)]
        return "oo"
    if c == "7": x = W + h - 44; lay(half([(-h + 10, C - w), (-h + 10, C), (W + h, C), (x, C - w)], 1) + half([(x - 158, C - w), (x, C - w), (x - 200, 0), (x - 358, 0)], 1)); return "oo"
    if c == "8":                                   # its two sides meet along an upright hairline in the middle
        K = .535 * C; fs, of = strip([(116, T), (W - 116, T), (W - 18, 512), (W - 128, K), (W, 206), (W - 112, B), (112, B), (0, 206), (128, K), (18, 512)], 142, closed=True, split=(), which=True); fs = loosened(fs, G.gap); m = W / 2; d = G.gap / 2
        G.put([clipped(leftwards(f), (m + d, C), (m + d, 0), 0) if i in (1, 2, 3, 4) else clipped(leftwards(f), (m - d, 0), (m - d, C), 0) if i in (6, 7, 8, 9) else f for f, i in zip(fs, of)]); return "oo"
    if c == "%":
        for x, y in ((0, C - 290), (330, 0)): lay(strip([(x + 80, y + 245), (x + 160, y + 245), (x + 205, y + 145), (x + 160, y + 45), (x + 80, y + 45), (x + 35, y + 145)], 72, closed=True, split=()), keep=True)
        l((120, -80), (450, C + 80), w=100, low=0, top=C); return "oo"
    if c == "?": l((-20, 520), (70, T), (210, T), (296, 508), (168, 340), (168, 190), w=128, a="h", b="h", split=()); g.dotAt(168, 76); return "oo"
    if c == "&": l((W + 90, 300), (W - 60, B), (110, B), (0, 190), (W - 110, 470), (W - 120, T), (110, T), (60, 480), (W + 110, -60), w=118, low=0, late=(7,), split=()); return "oo"
    if not small:
        if c == "A": a = [(-46, 0), (112, 0), (235, 396), (235, C), (170, C)]; lay([a[:2] + [(235, 396)], [(-46, 0), (235, 396), (235, C), (170, C)], [(470 - x, y) for x, y in a[:1] + a[2:]], [(470 - x, y) for x, y in a[:3]]]); lay([[(80, 128), (110, 246), (360, 246), (390, 128)]]); return "dd"
        if c == "B": stem(); l((60, T), (W - 132, T), (W - 34, 508), (W - 120, .53 * C), (W, 206), (W - 116, B), (60, B), split=()); l((60, .53 * C), (W - 186, .53 * C), split=()); return "so"
        if c == "C": l((W + 6, T), (136, T), (0, K), (136, B), (W + 6, B), a=out, b=in_); return "od"
        if c == "D": W = 420; stem(); l((60, T), (W - 140, T), (W, K), (W - 140, B), (60, B), split=(1, 2)); return "so"
        if c in "EF":
            W = 330; stem(); lay(half([(h - 40, C - w), (h - 40, C), (W + 42, C), (W, C - w)], 1)); lay([[(h - 40, K - 58), (h - 40, K + 62), (W - 60, K + 62), (W - 20, K + 2), (W - 60, K - 58)]])
            if c == "E": lay(half([(h - 40, 0), (h - 40, w), (W, w), (W + 42, 0)]))
            return "sd"
        if c == "G": lay(box(W - h, 0, W + h, 340)); lay([[(W * .46, 340 - 118), (W * .46 + 40, 340), (W, 340), (W, 340 - 118)]]); l((W + 14, T), (136, T), (0, K), (136, B), (W, B), a=out); return "os"
        if c == "H": W = 410; stem(); stem(W, k=1); l((0, K), (W, K)); return "ss"
        if c == "I": stem(); return "ss"
        if c == "J": W = 330; l((W, C), (W, 190), (W - 110, B), (90, B), (-10, 200), a="h", b="h"); return "ds"
        if c == "K": stem(); l((W + 60, C + 80), (112, K), (W + 80, -80), low=0, top=C); return "sd"
        if c == "L": W = 340; stem(); lay(half([(h - 40, 0), (h - 40, w), (W, w), (W + 42, 0)])); return "sd"
        if c == "M": W = 560; stem(); stem(W, k=1); l((-10, C + 80), (W / 2, 210), (W + 10, C + 80), top=C); return "ss"
        if c == "N": W = 440; stem(); stem(W); l((-28, C + 90), (W + 28, -90), low=0, top=C); return "ss"
        if c in "OQ":
            W = 470
            if c == "Q": lay([[(W - 190, 190), (W - 90, 190), (W + 70, -70), (W - 60, -70)]])
            l((136, T), (W - 136, T), (W, K), (W - 136, B), (136, B), (0, K), closed=True); return "oo"
        if c == "P": stem(); l((60, T), (W - 125, T), (W, .64 * C), (W - 125, .36 * C), (60, .36 * C), split=()); return "so"
        if c == "R": stem(); k = .40 * C; l((60, T), (W - 125, T), (W - 6, .66 * C), (W - 125, k), (60, k), split=()); y = k - h - G.gap; lay(half([(128, y), (278, y), (W + 72, 0), (W - 88, 0)], 1)); return "sd"
        if c == "S": l((W + 6, T), (114, T), (4, 490), (114, K), (W - 114, K), (W - 4, 210), (W - 114, B), (-10, B), a=out, b=out, split=()); return "oo"
        if c == "T": W = 450; lay(half([(-20, C - w), (-60 + 20, C), (W + 40, C), (W + 20, C - w)], 1)); stem(W / 2, 0, C - 20); return "dd"
        if c == "U": W = 410; l((0, C), (0, 200), (124, B), (W - 124, B), (W, 200), (W, C)); return "ss"
        if c == "V": a = [(-46, C), (112, C), (235, 304), (235, 0), (170, 0)]; lay([a[:3], [a[0], a[2], a[3], a[4]], [(470 - x, y) for x, y in a[:1] + a[2:]], [(470 - x, y) for x, y in a[:3]]]); return "dd"
        if c == "W": W = 600; l((-24, C + 120), (152, -60), (W / 2, C - 40), (W - 152, -60), (W + 24, C + 120), w=134, low=0, top=C); return "dd"
        if c == "X": W = 420; l((-50, -80), (W + 50, C + 80), low=0, top=C); l((-50, C + 80), (W + 50, -80), low=0, top=C); return "dd"
        if c == "Y": W = 430; l((-60, C + 80), (W / 2, 290), (W + 60, C + 80), top=C); stem(W / 2, 0, 330); return "dd"
        if c == "Z": W = 400; lay(half([(-30, C - w), (-60, C), (W + 60, C), (W + 60, C - w)], 1)); lay(half([(-60, 0), (-60, w), (W + 30, w), (W + 60, 0)], 1)); l((W + 10, C - 60), (-10, 60)); return "dd"
    W = 296; t = X - h; q = X / 2; sm = lambda x=0, y0=0, y1=X, k=0: lay(box(x - h, y0, x + h, y1, k))
    bowl = lambda x: l(*[(a if x else W - a, y) for a, y in ((W - 20, t), (98, t), (0, q), (98, B), (W - 20, B))], split=(1, 2))
    if c == "o": W = 306; l((92, t), (W - 92, t), (W, q), (W - 92, B), (92, B), (0, q), closed=True); return "oo"
    if c in "adqg":
        if c == "g": l((W, X), (W, D + 150), (W - 90, D + h), (0, D + h), b=in_)
        else: sm(W, D if c == "q" else 0, A if c == "d" else X)
        bowl(1); return "os"
    if c in "bp": sm(0, D if c == "p" else 0, A if c == "b" else X); bowl(0); return "so"
    if c == "c": l((W + 6, t), (100, t), (0, q), (100, B), (W + 6, B), a=out, b=in_); return "od"
    if c == "e": l((W + 14, 208), (W - 92, t), (94, t), (0, q), (98, B), (W + 4, B), a="h", b=in_, split=(2, 3)); lay([[(30, 208), (30, 304), (W - 20, 304), (W - 20, 208)]]); return "oo"
    if c == "f": l((262, A - h), (176, A - h), (90, A - 170), (90, 0), a=out); lay([[(-36, t - h + 12), (-14, X), (250, X), (228, t - h + 12)]]); return "dd"
    if c == "t": l((90, C), (90, 170), (176, B), (262, B), b=in_); lay([[(-36, t - h + 12), (-14, X), (250, X), (228, t - h + 12)]]); return "dd"
    if c in "hn": sm(0, 0, A if c == "h" else X); l((20, t), (W - 96, t), (W, t - 120), (W, 0), split=(2,)); return "ss"
    if c == "m": W = 510; sm(); l((20, t), (W - 86, t), (W, t - 110), (W, 0), split=(0, 2)); lay(box(W / 2 - h, 0, W / 2 + h, X - 40)); return "ss"
    if c in "ij":
        if c == "i": sm()
        else: l((0, X), (0, D + 140), (-80, D + h), (-150, D + h), b=in_)
        g.dotAt(0, C + 12, 150); return "ss"
    if c == "k": sm(0, 0, A); l((W + 50, X + 80), (104, q), (W + 70, -80), low=0, top=X); return "sd"
    if c == "l": sm(0, 0, A); return "ss"
    if c == "r": sm(); lay(half([(20, X - w), (20, X), (236, X), (196, X - w)], 1)); return "sd"
    if c == "s": W = 286; l((W + 4, t), (92, t), (6, 374), (92, q), (W - 92, q), (W - 6, 166), (W - 92, B), (-4, B), a=out, b=out, split=(), w=120); return "oo"
    if c == "u": sm(W); l((0, X), (0, 160), (92, B), (W - 20, B), split=(0,)); return "ss"
    if c == "v": a = [(-34, X), (104, X), (190, 252), (190, 0), (130, 0)]; lay([a[:3], [a[0], a[2], a[3], a[4]], [(380 - x, y) for x, y in a[:1] + a[2:]], [(380 - x, y) for x, y in a[:3]]]); return "dd"
    if c == "w": W = 480; l((-26, X + 100), (122, -60), (W / 2, X - 30), (W - 122, -60), (W + 26, X + 100), w=112, low=0, top=X); return "dd"
    if c == "x": W = 330; l((-50, -80), (W + 50, X + 80), low=0, top=X); l((-50, X + 80), (W + 50, -80), low=0, top=X); return "dd"
    if c == "y": l((W + 72, X + 110), (60, D - 110), low=D, top=X); l((-30, X + 100), (W / 2 + 36, 40), top=X); return "dd"
    if c == "z": W = 300; lay(half([(-24, X - w), (-50, X), (W + 50, X), (W + 50, X - w)], 1)); lay(half([(-50, 0), (-50, w), (W + 24, w), (W + 50, 0)], 1)); l((W + 6, X - 50), (-6, 50), split=()); return "dd"

class PrismSign(Sign):
    bend = 0
    def __init__(self, g): super().__init__(g); self.pen = 2.9; self.round = 0; self.gap = 1.25; self.hair = .72
    def gem(self, w=None, gap=None): return Gem(self.g, w or self.pen, gap or self.hair, self.g.place)
    def tile(self, *pts, r=0): return poly(self.at(*pts))
    def pen_(self, *ops, wide=None, cap=None, mode=("cut", 60)): return super().pen_(*ops, wide=wide, cap="butt", mode=mode)
    def six(self, x, y, r, k=.9): return [(x - r, y), (x - r / 2, y - r * k), (x + r / 2, y - r * k), (x + r, y), (x + r / 2, y + r * k), (x - r / 2, y + r * k)]
    def disc(self, x, y, r): return self.tile(*self.six(x, y, r, .92))
    def hairs(self, *pairs, w=None): return joined([self.way(a, b, wide=w or self.hair) for a, b in pairs])
    def cutstone(self, *pts, hub=None):
        """A solid corner list, split from an inner point to its corners."""
        s = self.tile(*pts); return minus(s, self.hairs(*[(hub, (hub[0] + (x - hub[0]) * 1.4, hub[1] + (y - hub[1]) * 1.4)) for x, y in pts])) if hub else s
    def slash(self):
        a, b = (2.8, 3.0), (21.2, 21.0); self.g.cut(self.way((-1, -.8), (25, 24.8), wide=2.6 + 2 * self.gap)); self.gem(2.6).line(a, b, split=(0,))

def prism_sign(g, n):
    S = PrismSign(g); base, _, k = n.rpartition("-"); k = int(k) if k.isdigit() else -1; lit, way, slab, tile, stone, hairs = S.lit, S.way, S.slab, S.tile, S.cutstone, S.hairs; off = n.endswith("-off")
    cutout = lambda s, *cuts: minus(s, joined(list(cuts)))
    if n.startswith("wifi"):
        k = 4 if off else k; cy = 20.6
        at = lambda r, a: (12 + r * math.cos(math.radians(a)) * .99, cy - r * math.sin(math.radians(a)))
        G = S.gem(); G.lay([[(12, cy), at(6.2, 134), at(5.7, 90), at(6.2, 46)]], k > 0, True)
        for r0, r1, y in ((7.6, 11.4, 2), (12.8, 16.6, 3)):
            A = (134, 105, 75, 46); quads = [[at(r0, A[i]), at(r1, A[i]), at(r1, A[i + 1]), at(r0, A[i + 1])] for i in range(3)]; G.lay(quads, k >= y, True)
    elif n.startswith("wired"):
        o = [(4.8, 2.2), (19.2, 2.2), (22.8, 5.8), (22.8, 18.2), (19.2, 21.8), (4.8, 21.8), (1.2, 18.2), (1.2, 5.8)]; hole = tile((5.6, 17.4), (5.6, 10.4), (8.8, 10.4), (8.8, 7.0), (15.2, 7.0), (15.2, 10.4), (18.4, 10.4), (18.4, 17.4))
        lit(cutout(tile(*o), hole, hairs(((8.8, 7), (3, 2)), ((15.2, 7), (21, 2)), ((5.6, 17.4), (1.2, 22)), ((18.4, 17.4), (22.8, 22)), ((5.6, 10.4), (0, 8.4)), ((18.4, 10.4), (24, 8.4))))); [lit(slab(x - .8, 13.0, x + .8, 17.9)) for x in (8.6, 12, 15.4)]
    elif n == "hotspot":
        lit(stone(*S.six(12, 12, 3.7), hub=(11.2, 11.4)))
        for s in (-1, 1): S.gem(2.9).line(*[(12 + s * a, b) for a, b in ((5.0, 3.4), (9.4, 12), (5.0, 20.6))], a="h", b="h")
    elif base == "mobile":
        for i in range(4): h = 5.4 + i * 4.6; x = 1.0 + i * 5.7; y = 21.4; S.gem().lay(half([(x, y), (x, y - h + 1.8), (x + 4.7, y - h), (x + 4.7, y)], i % 2), k > i, True)
    elif n.startswith("bluetooth"):
        G = S.gem(2.7, .6); G.line((12.3, .6), (12.3, 23.4), split=()); G.line((11.6, 1.6), (18.6, 7.3), (11.6, 13.0), split=()); G.line((11.6, 22.4), (18.6, 16.7), (11.6, 11.0), split=()); G.line((12.6, 12.6), (5.0, 6.0)); G.line((12.6, 11.4), (5.0, 18.0))
        if n.endswith("on"): [lit(tile((x - 1.9, 12), (x, 9.7), (x + 1.9, 12), (x, 14.3))) for x in (2.6, 21.5)]
    elif base == "volume":
        G = S.gem(); q = lambda x, y: (x, y) if k else (12 + (x - 5.3) * 1.16, 12 + (y - 12) * 1.16)
        G.lay([[q(.8, 8.6), q(4.6, 8.6), q(4.6, 15.4), q(.8, 15.4)], [q(4.6, 8.6), q(10.0, 3.2), q(4.6, 15.4)], [q(10.0, 3.2), q(10.0, 20.8), q(4.6, 15.4)]])
        if k == 0: S.slash(); return
        for i, (x, y, z) in enumerate(((12.6, 7.4, 2.2), (15.4, 4.6, 3.2), (18.2, 1.8, 4.2))): S.gem(2.3).line((x, y), (x + z, 12), (x, 24 - y), a="h", b="h", split=(), on=k > i)
    elif base in ("battery", "charging") or n == "battery-none":
        k = max(k, 0); body = tile((.8, 8.2), (3.4, 5.4), (18.2, 5.4), (20.8, 8.2), (20.8, 15.8), (18.2, 18.6), (3.4, 18.6), (.8, 15.8)); L = .8 + 2.0 * k; full = slab(-1, 0, L, 24) if k else None
        if base != "charging": body = cutout(body, hairs(*[((x, 5), (x + 4, 19)) if i % 2 == 0 else ((x + 4, 5), (x, 19)) for i, x in enumerate((.8, 4.8, 8.8, 12.8, 16.8))]))
        if k: lit(within(body, full))
        if k < 10: lit(minus(body, full) if k else body, False)
        lit(tile((22.0, 8.8), (23.5, 10.4), (23.5, 13.6), (22.0, 15.2)), k >= 10)
        if base == "charging": b = [(14.4, 1.6), (4.8, 13.4), (10.4, 13.4), (7.2, 22.4), (16.8, 10.6), (11.2, 10.6)]; g.cut(grow(tile(*b), 1.2 * g.u)); lit(cutout(tile(*b), hairs(((3, 13.9), (18.6, 10.1)))))
        if n == "battery-none": g.cut(joined([way((7.0, 8.4), (14.4, 15.6), wide=2.2), way((14.4, 8.4), (7.0, 15.6), wide=2.2)]))
    elif n.startswith("bell"):
        lit(cutout(tile((12, 1.4), (17.6, 5.0), (19.6, 14.8), (4.4, 14.8), (6.4, 5.0)), hairs(((12.2, 0), (8.6, 16)), ((9.9, 9.6), (21, 7.4))))); S.gem().lay([[(1.6, 18.9), (4.4, 16.1), (12, 16.1), (9.4, 18.9)], [(9.4, 18.9), (12, 16.1), (19.6, 16.1), (22.4, 18.9)]], True, True); lit(tile((8.2, 20.2), (15.8, 20.2), (12, 23.2)))
        if n.endswith("on"): d = tile(*S.six(18.6, 4.8, 4.0)); g.cut(grow(d, S.gap * g.u)); lit(stone(*S.six(18.6, 4.8, 4.0), hub=(18.0, 4.4)))
    elif n.startswith("mic"):
        lit(cutout(tile((12, .8), (16.4, 3.6), (16.4, 11.2), (12, 14.0), (7.6, 11.2), (7.6, 3.6)), hairs(((7, 3.2), (17, 11.6)), ((7.6, 11.6), (12, 7.4))))); S.gem(2.7).line((4.6, 8.8), (4.6, 13.4), (9.4, 17.4), (14.6, 17.4), (19.4, 13.4), (19.4, 8.8), split=()); lit(tile((12, 19.4), (17.2, 23.0), (6.8, 23.0)))
    elif n == "clipboard":
        clip = tile((8.8, 1.2), (15.2, 1.2), (17.2, 6.6), (6.8, 6.6)); board = tile((3.0, 3.4), (21.0, 3.4), (21.0, 17.4), (15.6, 22.8), (3.0, 22.8)); fold = tile((21.0, 17.4), (15.6, 22.8), (15.6, 17.4))
        lit(cutout(S.apart(board, clip, 1.2), hairs(((25, 17.4), (15.6, 17.4)), ((15.6, 17.0), (15.6, 24))), hairs(((6.4, 11.2), (17.6, 11.2)), ((6.4, 15.0), (17.6, 15.0)), ((6.4, 18.8), (12.6, 18.8)), w=1.6))); lit(clip)
    elif n in ("up", "down", "left", "right"):
        p = {"up": ((3.2, 16.4), (12, 7.6), (20.8, 16.4)), "down": ((3.2, 7.6), (12, 16.4), (20.8, 7.6)), "left": ((16.4, 3.2), (7.6, 12), (16.4, 20.8)), "right": ((7.6, 3.2), (16.4, 12), (7.6, 20.8))}[n]; e = "h" if n in ("up", "down") else "v"; S.gem(4.0).line(*p, a=e, b=e, split=())
    elif n in ("brightness", "sun"):
        o = [(12 + 5.5 * math.cos(math.radians(22.5 + 45 * i)), 12 + 5.5 * math.sin(math.radians(22.5 + 45 * i))) for i in range(8)]; lit(stone(*o, hub=(12, 12) if n == "sun" else (11.0, 11.0)))
        for i in range(8):
            r = math.radians(45 * i); e = 11.4 if i % 2 == 0 else 10.6; q = lambda d, s: (12 + d * math.cos(r) - s * math.sin(r), 12 + d * math.sin(r) + s * math.cos(r)); lit(tile(q(6.9, 1.75), q(e, 0), q(6.9, -1.75)))
    elif n in ("night", "moon", "sleep"):
        o = [(9.6, 1.6), (3.6, 5.2), (1.4, 12.0), (4.4, 18.8), (11.0, 22.4), (17.8, 21.0), (22.2, 15.6)]; i_ = [(9.6, 1.6), (8.4, 5.6), (8.2, 9.8), (10.2, 13.4), (13.6, 15.6), (17.8, 16.2), (22.2, 15.6)]
        S.gem().lay([[o[j], o[j + 1], i_[j + 1], i_[j]] if 0 < j < 5 else [o[j], o[j + 1], i_[j + 1]] if j == 0 else [o[5], o[6], i_[5]] for j in range(6)])
    elif n == "headphones": S.gem(3.0).line((3.6, 13.0), (3.6, 9.0), (8.4, 3.2), (15.6, 3.2), (20.4, 9.0), (20.4, 13.0), split=()); [S.gem().lay(half([(a, 14.2 + s), (a + 6.6, 14.2 + 2 - s), (a + 6.6, 22.6 - 2 + s), (a, 22.6 - s)], j), True, True) for j, (a, s) in enumerate(((1.8, 0), (15.6, 2)))]
    elif n == "lock": lit(cutout(tile((4.6, 10.8), (19.4, 10.8), (21.6, 13.0), (21.6, 22.6), (2.4, 22.6), (2.4, 13.0)), tile((12, 13.6), (14.2, 16.0), (12, 19.8), (9.8, 16.0)), hairs(((13.4, 14.8), (18.6, 9.6)), ((10.6, 18), (4.4, 24))))); S.gem(3.0).line((6.8, 9.6), (6.8, 6.6), (10.0, 2.7), (14.0, 2.7), (17.2, 6.6), (17.2, 9.6), split=())
    elif n == "vpn": lit(cutout(tile(*S.six(7.0, 12, 6.4, 1.0)), tile(*S.six(7.0, 12, 2.0, 1.0)), hairs(((5, 12), (-1, 12)), ((8, 10), (11.2, 3.8)), ((8, 14), (11.2, 20.2))))); S.gem().lay([[(14.6, 10.4), (23.2, 10.4), (20.6, 13.4), (14.6, 13.4)], [(23.2, 10.4), (23.2, 17.2), (20.6, 17.2), (20.6, 13.4)]], True, True); lit(tile((16.0, 14.1), (18.8, 14.1), (18.8, 16.6), (16.0, 16.6)))
    elif n == "calendar":
        lit(cutout(tile((4.4, 3.0), (19.6, 3.0), (22.2, 5.6), (22.2, 8.8), (1.8, 8.8), (1.8, 5.6)), hairs(((10.0, 2), (14.0, 10))))); lit(cutout(tile((1.8, 10.0), (22.2, 10.0), (22.2, 17.0), (16.8, 22.4), (1.8, 22.4)), hairs(((25, 17.0), (16.8, 17.0)), ((16.8, 16.6), (16.8, 24))), *[tile((x - 1.6, y), (x, y - 1.7), (x + 1.6, y), (x, y + 1.7)) for x, y in ((6.6, 13.8), (12, 13.8), (17.4, 13.8), (6.6, 18.4), (12, 18.4))]))
        g.cut(joined([slab(x - 2.2, 0, x + 2.2, 5.4) for x in (7.2, 16.8)])); [lit(tile((x - 1.2, 1.2), (x + 1.2, 1.2), (x + 1.2, 4.6), (x - 1.2, 4.6))) for x in (7.2, 16.8)]
    elif n == "search": S.gem(3.1).line((5.6, 2.8), (13.0, 2.8), (16.8, 9.3), (13.0, 15.8), (5.6, 15.8), (1.95, 9.3), closed=True, split=()); lit(tile((14.3, 17.0), (17.2, 14.6), (22.8, 20.2), (19.9, 22.9)))
    elif n == "restart": S.gem(3.1).line((13.4, 3.6), (7.2, 3.8), (2.8, 12.4), (7.2, 20.8), (16.8, 20.8), (21.2, 12.4), split=()); lit(cutout(tile((14.6, .5), (22.0, 4.4), (14.6, 8.3)), hairs(((14.0, 4.4), (22.4, 4.4)))))
    elif n == "leave": a = tile(*ARROW); lit(cutout(tile((1.8, 5.2), (5.0, 2.0), (13.4, 2.0), (13.4, 22.0), (5.0, 22.0), (1.8, 18.8)), grow(a, S.gap * g.u), hairs(((1.4, 8.4), (13.8, 3.6)), ((1.4, 15.6), (13.8, 20.4))))); lit(cutout(a, hairs(((15.6, 12), (23.0, 12)))))
    elif n == "user": lit(stone(*S.six(12, 6.6, 5.7), hub=(11.0, 5.8))); lit(cutout(tile((7.0, 13.8), (17.0, 13.8), (22.4, 18.6), (22.4, 23.0), (1.6, 23.0), (1.6, 18.6)), hairs(((7.0, 13.6), (10.4, 24)), ((17.0, 13.6), (13.6, 24)))))
    elif n == "hibernate": [lit(cutout(tile(*q), hairs((q[0], q[2])))) for q in arms((1.5, 0), (5.4, -1.9), (11.4, 0), (5.4, 1.9))]; [lit(tile(*q)) for q in arms((6.4, 0), (8.8, -1.5), (10.6, 0), (8.8, 1.5), turned_=60)]
    elif n == "power": S.gem(3.1).line((6.6, 4.4), (2.8, 12.4), (7.2, 20.8), (16.8, 20.8), (21.2, 12.4), (17.4, 4.4), split=()); S.gem().lay(half([(10.4, 1.2), (13.6, 1.2), (13.6, 12.4), (10.4, 12.4)]), True, True)
    elif n == "settings":
        o = []
        for i in range(6): a = 60 * i; o += [(12 + r * math.cos(math.radians(a + d)), 12 + r * math.sin(math.radians(a + d))) for r, d in ((8.0, -19), (11.0, -13), (11.0, 13), (8.0, 19))]
        lit(cutout(tile(*o), tile(*S.six(12, 12, 4.0, .87)), hairs(*[((12, 12), (12 + 13 * math.cos(math.radians(60 * i + 30)), 12 + 13 * math.sin(math.radians(60 * i + 30)))) for i in range(6)])))
    elif n == "drive": lit(cutout(tile((3.8, 9.4), (20.2, 9.4), (20.2, 19.4), (16.8, 22.8), (7.2, 22.8), (3.8, 19.4)), hairs(((3, 8.6), (17.2, 23.2))))); lit(cutout(tile((6.6, 1.2), (17.4, 1.2), (17.4, 8.2), (6.6, 8.2)), slab(9.0, 3.6, 11.0, 5.8), slab(13.0, 3.6, 15.0, 5.8)))
    elif n == "keyboard": lit(cutout(tile((3.4, 4.6), (20.6, 4.6), (23.2, 7.2), (23.2, 19.4), (.8, 19.4), (.8, 7.2)), *[tile((x - 1.7, 9.6), (x, 7.8), (x + 1.7, 9.6), (x, 11.4)) for x in (5.4, 9.8, 14.2, 18.6)], tile((6.0, 16.0), (7.4, 13.6), (16.6, 13.6), (18.0, 16.0))))
    elif n == "camera": lit(cutout(tile((3.4, 5.0), (13.0, 5.0), (15.4, 7.4), (15.4, 19.0), (.9, 19.0), (.9, 7.4)), hairs(((-1, 21), (17, 3.6))))); S.gem().lay([[(16.8, 12), (23.2, 5.6), (23.2, 12)], [(16.8, 12), (23.2, 12), (23.2, 18.4)]], True, True)
    elif n == "phone": lit(cutout(tile((6.8, .9), (17.2, .9), (19.2, 2.9), (19.2, 21.1), (17.2, 23.1), (6.8, 23.1), (4.8, 21.1), (4.8, 2.9)), slab(9.2, 3.6, 14.8, 5.1), hairs(((4, 20.8), (20, 7.6)))))
    elif n == "mail": S.gem(gap=1.0).lay([[(1.0, 4.2), (23.0, 4.2), (12, 13.6)], [(1.0, 4.2), (8.6, 10.7), (1.0, 19.8)], [(23.0, 4.2), (15.4, 10.7), (23.0, 19.8)], [(1.0, 19.8), (8.6, 10.7), (12, 13.6), (15.4, 10.7), (23.0, 19.8)]])
    elif n == "note": lit(cutout(joined([tile((6.6, 4.8), (20.8, 1.6), (20.8, 6.8), (6.6, 10.0)), tile((6.6, 5), (9.4, 5), (9.4, 18), (6.6, 18)), tile((18.0, 3), (20.8, 3), (20.8, 16), (18.0, 16)), tile(*S.six(5.4, 18.4, 4.2, .85)), tile(*S.six(16.8, 16.2, 4.2, .85))]), hairs(((6.0, 10.4), (22, 1.6)), ((1, 19.6), (10, 17.2)), ((12, 17.4), (21.6, 15.0)))))
    elif n == "play": lit(stone((4.0, 1.6), (22.6, 12), (4.0, 22.4), hub=(9.6, 11.0)))
    elif n == "pause": [S.gem().lay(half([(x, 3.0 + s), (x + 6.4, 5.0 - s), (x + 6.4, 21.0), (x, 21.0)], j), True, True) for j, (x, s) in enumerate(((3.8, 2.0), (13.8, 0)))]
    elif n == "printer": lit(tile((7.6, 1.4), (16.4, 1.4), (18.4, 6.4), (5.6, 6.4))); paper = tile((7.0, 14.2), (17.0, 14.2), (18.6, 22.6), (5.4, 22.6)); lit(cutout(S.apart(tile((3.6, 7.6), (20.4, 7.6), (22.8, 10.0), (22.8, 18.8), (1.2, 18.8), (1.2, 10.0)), paper), hairs(((7, 14.6), (3, 6.6)), ((17, 14.6), (21, 6.6))))); lit(paper)
    elif n in ("update", "info"):
        o = S.six(12, 12, 11.4, .94); inner = joined([slab(10.6, 5.4, 13.4, 13.0), tile((6.4, 12.0), (17.6, 12.0), (12, 18.4))]) if n == "update" else joined([slab(10.5, 10.6, 13.5, 18.2), tile((12, 4.6), (14.2, 6.9), (12, 9.2), (9.8, 6.9))])
        lit(cutout(tile(*o), inner, hairs(((6.6, 12), (-1, 12)), ((17.4, 12), (25, 12)), ((14.6, 7.6), (18.4, 0.6)), ((9.4, 7.6), (5.6, .6)), ((14.6, 16.4), (18.4, 23.4)), ((9.4, 16.4), (5.6, 23.4)))))
    elif n == "warning": lit(cutout(tile((12, 1.0), (23.6, 21.8), (.4, 21.8)), tile((10.4, 8.0), (13.6, 8.0), (12.9, 14.8), (11.1, 14.8)), tile((12, 15.8), (13.8, 17.6), (12, 19.4), (10.2, 17.6)), hairs(((12, 0), (12, 8)), ((13.4, 17.8), (25, 22.4)), ((10.6, 17.8), (-1, 22.4)))))
    elif n == "shield": lit(cutout(tile((12, 1.0), (21.2, 4.6), (20.0, 15.0), (12, 23.0), (4.0, 15.0), (2.8, 4.6)), way((7.2, 11.0), (11.0, 14.8), (17.2, 8.0), wide=2.4), hairs(((12, 0), (12, 11.2)), ((11.4, 15.4), (12, 24)), ((8, 12), (3, 16)), ((15, 12), (21.0, 15.8)))))
    elif n == "touchpad": S.gem().lay(half([(1.4, 3.4), (22.6, 3.4), (22.6, 14.4), (1.4, 14.4)], 1), True, True); lit(tile((1.4, 15.7), (11.4, 15.7), (11.4, 20.8), (3.8, 20.8), (1.4, 18.4))); lit(tile((12.6, 15.7), (22.6, 15.7), (22.6, 18.4), (20.2, 20.8), (12.6, 20.8)))
    elif n == "flight":
        f = [[(12, .8), (14.6, 6.4), (12, 21.4)], [(14.6, 6.4), (23.4, 16.2), (13.5, 13.4)], [(13.0, 16.0), (18.0, 22.6), (12, 21.4)]]; S.gem(gap=.8).lay(f + [[(24 - x, y) for x, y in t] for t in f])
    elif n == "fog": [lit(tile((a + 1.4, y - 1.6), (b, y - 1.6), (b - 1.4, y + 1.6), (a, y + 1.6))) for a, b, y in ((6.4, 21.8, 4.2), (1.2, 14.8, 9.4), (9.2, 22.8, 14.6), (3.0, 17.4, 19.8))]
    elif n in ("rain", "storm", "snow", "cloud", "sun-cloud"):
        def cl(x, y, k):
            q = lambda a, b: (12 + (a - 12) * k + x, 12 + (b - 12) * k + y); o = [q(*p) for p in ((.9, 15.0), (3.2, 10.4), (6.6, 9.6), (9.6, 4.6), (14.8, 4.6), (17.8, 9.2), (21.2, 10.6), (23.1, 15.0), (20.6, 19.6), (3.4, 19.6))]
            return tile(*o), hairs(*[(q(*a), q(*b)) for a, b in (((3.0, 20.4), (10.0, 13.6)), ((6.0, 8.8), (10.0, 13.6)), ((10.0, 13.6), (15.2, 3.6)), ((10.0, 13.6), (21.0, 20.4)), ((10.0, 13.6), (18.6, 9.0)))])
        if n == "cloud": lit(cutout(*cl(0, 0, 1)))
        elif n == "sun-cloud":
            lit(stone(*[(9.2 + 5.0 * math.cos(math.radians(22.5 + 45 * i)), 9.2 + 5.0 * math.sin(math.radians(22.5 + 45 * i))) for i in range(8)], hub=(8.4, 8.4)))
            for i in (3, 4, 5, 6, 7): r = math.radians(45 * i); q = lambda d, s: (9.2 + d * math.cos(r) - s * math.sin(r), 9.2 + d * math.sin(r) + s * math.cos(r)); lit(tile(q(6.1, 1.5), q(8.7, 0), q(6.1, -1.5)))
            a, b = cl(2.2, 3.4, .80); g.cut(grow(a, 1.25 * g.u)); lit(minus(a, b))
        else:
            a, b = cl(0, -3.6, .92)
            if n == "storm": z = tile((15.0, 8.6), (6.8, 17.4), (11.8, 17.4), (9.4, 23.4), (17.6, 14.6), (12.6, 14.6)); lit(minus(a, grow(z, 1.2 * g.u))); lit(minus(z, hairs(((5, 17.9), (19.4, 14.1)))))
            else: lit(minus(a, b)); [lit(tile((x + 1.4, 17.2), (x + 1.0, 22.6), (x - 1.9, 22.6)) if n == "rain" else tile((x - 1.9, y), (x, y - 2.0), (x + 1.9, y), (x, y + 2.0))) for x, y in ((6.0, 19.0), (12, 21.0), (18.0, 19.0))]
    if off: S.slash()

def prism_after(shape, style, name):
    if name not in "ß@": return None
    x0, _, x1, _ = shape.bounds; f = lambda x: x0 + (x1 - x0) * x; ways = ((0, .75, .45, 1.1), (.55, 1.1, 1.05, .6), (-.05, .3, 1.05, .42)) if name == "ß" else ((-.05, .1, .4, .5), (.6, .5, 1.05, 1.1), (-.05, 1.1, .4, .6), (.6, .4, 1.05, .1))
    cuts = [Path() for _ in ways]
    for p, (a, b, c, d) in zip(cuts, ways): n = p.getPen(); n.moveTo((f(a), b * 700)); n.lineTo((f(c), d * 700)); n.endPath(); p.stroke(22, LineCap.BUTT_CAP, LineJoin.MITER_JOIN, 4); tidy(p)
    return minus(shape, joined(cuts))

PRISM = Style(id="prism", name="Prism", stem=146, bar=146, wide=1.06, X=540, A=740, D=-190, side=44, turn=("cut", 110), dot="diamond", dotSize=1.12, symbolPen=120, symbolCap="butt", symbolJoin="miter", soft=0, gap=1.25, corner="cut", over=0,
    letters=table(prism, LETTERS + "%&?"), after=prism_after, symbols=table(prism_sign, symbols.NAMES), make=own_hand(PrismDrawing, prism_mark, 24),
    look=Look(upper="#ffffff", lower="#c3d2ff", film=.5, bevel=.6, rim=.9, shine=.45, back=.4, shade=.38, onLight=("#6a4fc0", "#1d2f7a")))

# ---------------------------------------------------------------- Circuit
# Thick tracks that bend by 45 degrees and end in a round pad with a hole.

PAD, HOLE = 95, 40                               # a pad's and its hole's radius

class CircuitDrawing(Drawing):
    """The holes are kept to the end, so that no line fills them again."""
    def __init__(self, style, symbol=False): super().__init__(style, symbol); self.holes = []
    def pad(self, x, y, r=PAD, hole=HOLE): self.ink.append(oval(x, y, r)); self.holes.append(oval(x, y, hole))
    def shape(self):
        s = super().shape(); return minus(s, joined(self.holes)) if self.holes else s
    def dotAt(self, x, y, size=None):
        s = (size or self.wide * self.p.dotSize) / 2
        if s > 50: self.pad(x, y, s, s * .38)
        else: self.ink.append(oval(x, y, s))

def circuit(g, c):
    C, X, A, D = g.C, g.X, g.p.A, g.p.D; small = c.isalpha() and c.islower(); h = g.wide / 2; b = h; T, B = C - h, h; t = X - h; P = PAD; K = C / 2
    r = 120 if not small else 105; H = Hand(g, r, "cut", "round", "round"); l, pad = H.line, g.pad; e = 180; f = e - h      # an end turns inwards by 45 degrees to its pad
    if c.isdigit():
        W = 400; m = W / 2; lo, hi = P, C - P
        if c == "0": l((0, B), (0, T), (W, T), (W, B), r=135, closed=True); pad(m, K)
        elif c == "1": l((50, C - 190), (m + 20, T - 10), (m + 20, lo), r=0); pad(m + 20, lo)
        elif c == "2": pad(45, C - e); l((45, C - e), (45 + f, T, 0), (W, T, 115), (W, .52 * C, 90), (0, .17 * C, 60), (0, B, 0), (W, B))
        elif c == "3": pad(45, e); l((20, T), (W - 15, T, 115), (W - 15, K, 75), (150, K)); l((45, e), (45 + f, B, 0), (W, B, 115), (W, K, 85), (150, K))
        elif c == "4": l((0, T), (0, .27 * C), (W + 10, .27 * C), r=85); l((W - 80, hi), (W - 80, h)); pad(W - 80, hi)
        elif c == "5": l((W - 10, T), (0, T, 0), (0, .57 * C, 0), (W, .57 * C), (W, B), (45 + f, B, 0), (45, e), r=125); pad(45, e)
        elif c == "6": k = .51 * C; l((270, hi), (0, hi - 270, 60), (0, B), (W, B), (W, k), (0, k), r=125); pad(270, hi)
        elif c == "7": l((0, T), (W, T), (W, .66 * C), (.36 * W, .30 * C), (.36 * W, lo), r=70); pad(.36 * W, lo)
        elif c == "8": k = .53 * C; l((20, k), (20, T), (W - 20, T), (W - 20, k), closed=True, r=110); l((0, k), (0, B), (W, B), (W, k), closed=True, r=110)
        elif c == "9": k = .49 * C; l((W - 270, lo), (W, lo + 270, 60), (W, T), (0, T), (0, k), (W, k), r=125); pad(W - 270, lo)
        return "oo"
    if c == "%": pad(120, C - 130, 130, 54); pad(500, 130, 130, 54); l((130, 40), (490, C - 40), wide=84); return "oo"
    if c == "&": l((460, .42 * C), (330, B), (0, B), (0, .36 * C), (300, .66 * C), (300, T), (70, T), (70, .66 * C), (470, h), r=90); return "oo"
    if not small:
        W = 420; m = W / 2; lo, hi = P, C - P; q = P - h
        if c == "A": l((0, h), (0, T), (W, T), (W, lo), r=150); l((0, .36 * C), (W, .36 * C)); pad(W, lo); return "ss"
        if c == "B": l((0, K), (0, T, 0), (W - 25, T, 110), (W - 25, K, 90), closed=True, r=0); l((0, K), (W, K, 90), (W, B, 110), (0, B), closed=True, r=0); return "ss"
        if c == "C": l((W - 30, C - e), (W - 30 - f, T, 0), (0, T), (0, B), (W - 30 - f, B, 0), (W - 30, e), r=150); pad(W - 30, C - e); pad(W - 30, e); return "ss"
        if c == "D": l((0, B, 0), (0, T, 0), (W, T), (W, B), closed=True, r=165); return "ss"
        if c == "E": W = 330; l((W, T), (0, T, 0), (0, B, 0), (W, B)); l((0, K), (W - 50, K)); pad(W - 50, K); return "sd"
        if c == "F": W = 320; l((W, T), (0, T, 0), (0, h)); l((0, .50 * C), (W - 50, .50 * C)); pad(W - 50, .50 * C); return "sd"
        if c == "G": l((W - 30, C - e), (W - 30 - f, T, 0), (0, T), (0, B), (W, B), (W, .42 * C, 0), (W - 170, .42 * C), r=150); pad(W - 30, C - e); return "ss"
        if c == "H": l((0, h), (0, T)); l((W, lo), (W, T)); l((0, K), (W, K)); pad(W, lo); return "ss"
        if c == "I": l((0, lo), (0, hi)); pad(0, lo); pad(0, hi); return "ss"
        if c == "J": W = 330; l((W, hi), (W, B), (0, B), (0, .26 * C), r=125); pad(W, hi); return "ss"
        if c == "K": l((0, h), (0, T)); l((0, .43 * C), (150, .43 * C), (W, C - 72), r=60); l((180, .43 * C), (W - 30, lo), r=0); pad(W - 30, lo); return "ss"
        if c == "L": W = 310; l((0, hi), (0, B, 0), (W, B)); pad(0, hi); return "sd"
        if c == "M": W = 580; l((0, h), (0, T, 0), (30, T, 0), (W / 2, .42 * C, 30), (W - 30, T, 0), (W, T, 0), (W, lo)); pad(W, lo); return "ss"
        if c == "N": W = 450; l((0, lo), (0, T, 0), (20, T, 0), (W - 20, B, 0), (W, B, 0), (W, hi)); pad(0, lo); pad(W, hi); return "ss"
        if c == "O": W = 470; l((0, B), (0, T), (W, T), (W, B), closed=True, r=165); return "ss"
        if c == "P": k = .40 * C; l((0, lo), (0, T, 0), (W, T), (W, k), (0, k), r=125); pad(0, lo); return "so"
        if c == "Q": W = 470; l((0, B), (0, T), (W, T), (W, B), closed=True, r=165); l((W * .56, .32 * C), (W + 10, 20)); return "ss"
        if c == "R": k = .42 * C; l((0, h), (0, T, 0), (W - 10, T), (W - 10, k), (0, k), r=120); l((150, k), (W - 20, lo), r=0); pad(W - 20, lo); return "ss"
        if c == "S": W = 400; l((W, T), (0, T), (0, K), (W, K), (W, B), (0, B), r=125); return "oo"
        if c == "T": W = 460; l((0, T), (W, T)); l((W / 2, T), (W / 2, lo)); pad(W / 2, lo); return "dd"
        if c == "U": l((0, hi), (0, B), (W, B), (W, hi), r=150); pad(0, hi); pad(W, hi); return "ss"
        if c == "V": W = 480; l((0, T), (0, .72 * C), (W / 2, B, 40), (W, .72 * C), (W, T), r=60); return "dd"
        if c == "W": W = 600; l((0, T), (0, .2 * C), (110, B, 60), (190, B, 60), (W / 2, .30 * C, 0), (W - 190, B, 60), (W - 110, B, 60), (W, .2 * C), (W, T), r=60); l((W / 2, .30 * C), (W / 2, hi - 90)); pad(W / 2, hi - 90); return "ss"
        if c == "X": l((0, h), (0, .16 * C), (W, C - .16 * C), (W, T), r=60); l((0, T), (0, C - .16 * C), (W, .16 * C), (W, h), r=60); return "ss"
        if c == "Y": l((0, T), (0, .70 * C), (m, .42 * C, 0), (W, .70 * C), (W, T), r=60); l((m, .42 * C), (m, lo)); pad(m, lo); return "ss"
        if c == "Z": l((0, T), (W, T), (W, .82 * C), (0, .18 * C), (0, B), (W, B), r=60); return "oo"
    W = 320; m = W / 2; lo = P; q = X / 2; hi = X - P
    pad = lambda x, y: g.pad(x, y, 86, 36); lo = 86; e = 158; f = e - h
    ring = lambda a=r, b=r: l((0, B, a), (0, t, a), (W, t, b), (W, B, b), closed=True, r=r)
    if c == "a": ring(b=0); return "os"
    if c in "bd": ring(*((0, r) if c == "b" else (r, 0))); x = 0 if c == "b" else W; l((x, q), (x, A - P)); pad(x, A - P); return "ss"
    if c in "pq": ring(*((0, r) if c == "p" else (r, 0))); x = 0 if c == "p" else W; l((x, q), (x, D + P - 8)); pad(x, D + P - 8); return "ss"
    if c == "c": l((W, t), (0, t), (0, B), (W - 30 - f, B, 0), (W - 30, e)); pad(W - 30, e); return "ss"
    if c == "e": l((0, q), (W, q, 0), (W, t), (0, t), (0, B), (W - 10, B)); return "so"
    if c == "f": l((250, A - h), (90, A - h), (90, h), r=90); l((0, t), (230, t)); return "dd"
    if c == "g": ring(b=0); l((W, q), (W, D + h), (30, D + h)); return "os"
    if c in "hn": l((0, h), (0, (A if c == "h" else X) - h)); l((0, t), (W, t), (W, lo)); pad(W, lo); return "ss"
    if c == "i": l((0, h), (0, t)); g.dotAt(0, C - 10, 176); return "ss"
    if c == "j": l((0, t), (0, D + h), (-120, D + h), r=80); g.dotAt(0, C - 10, 176); return "ss"
    if c == "k": l((0, h), (0, A - h)); l((0, .44 * X), (110, .44 * X), (W - 20, t), r=50); l((140, .44 * X), (W - 20, h)); return "sd"
    if c == "l": l((0, A - h), (0, B), (110, B), r=80); return "sd"
    if c == "m": W = 540; l((0, h), (0, t)); l((0, t), (W, t), (W, h)); l((W / 2, t), (W / 2, h)); return "ss"
    if c == "o": W = 340; ring(); return "oo"
    if c == "r": l((0, h), (0, t)); l((0, t - 90), (90, t), (190, t), r=0); return "sd"
    if c == "s": W = 300; l((W, t), (0, t), (0, q), (W, q), (W, B), (0, B), r=92); return "oo"
    if c == "t": l((90, C - h), (90, B), (240, B), r=90); l((0, t), (230, t)); return "dd"
    if c == "u": l((0, t), (0, B), (W, B)); l((W, t), (W, h)); return "ss"
    if c == "v": l((0, t), (0, .68 * X), (m, B, 30), (W, .68 * X), (W, t), r=50); return "ss"
    if c == "w": W = 500; l((0, t), (0, .3 * X), (90, B, 40), (160, B, 40), (W / 2, .34 * X, 0), (W - 160, B, 40), (W - 90, B, 40), (W, .3 * X), (W, t), r=50); l((W / 2, .34 * X), (W / 2, t)); return "ss"
    if c == "x": l((0, h), (0, .2 * X), (W, X - .2 * X), (W, t), r=50); l((0, t), (0, X - .2 * X), (W, .2 * X), (W, h), r=50); return "ss"
    if c == "y": l((0, t), (0, B), (W, B)); l((W, t), (W, D + h), (30, D + h)); return "ss"
    if c == "z": l((0, t), (W, t), (W, .76 * X), (0, .24 * X), (0, B), (W, B), r=50); return "oo"

class CircuitSign(Sign):
    bend, kind, cap = 2.6, "cut", "round"
    def __init__(self, g): super().__init__(g); self.pen = 2.3; self.round = .5; self.gap = 1.3; self.holes = []
    def way(self, *pts, r=None, wide=None, closed=False, cap=None, join="round"): return super().way(*pts, r=r, wide=wide, closed=closed, cap=cap, join=join)
    def track(self, *pts, on=True, a=True, b=True, r=None, wide=2.3, p=2.2):
        """A track with pads at its first and last point."""
        ends = [q for q, y in ((pts[0], a), (pts[-1], b)) if y]; s = joined([self.way(*pts, r=r, wide=wide)] + [oval(*self.g.place(*q), p * self.u) for q in ends])
        s = minus(s, joined([oval(*self.g.place(*q), p * .42 * self.u) for q in ends])) if ends else s; self.lit(s, on); return s
    def pad(self, x, y, r=2.2, on=True, hole=.42): s = minus(oval(*self.g.place(x, y), r * self.u), oval(*self.g.place(x, y), r * hole * self.u)); self.lit(s, on); return s
    def slash(self):
        a, b = (3.0, 3.2), (21.0, 20.8); self.g.cut(self.way(a, b, wide=2.3 + 2 * self.gap)); self.g.cut(joined([self.disc(*q, 2.2 + self.gap) for q in (a, b)])); self.track(a, b)

def circuit_sign(g, n):
    S = CircuitSign(g); base, _, k = n.rpartition("-"); k = int(k) if k.isdigit() else -1; lit, way, slab, tile, track, pad = S.lit, S.way, S.slab, S.tile, S.track, S.pad; off = n.endswith("-off")
    cutout = lambda s, *cuts: minus(s, joined(list(cuts)))
    def outline_(*pts, r=None, wide=2.3): return way(*pts, closed=True, r=r, wide=wide)
    if n.startswith("wifi"):
        k = 4 if off else k; pad(12, 18.6, 2.6, k > 0); track((6.0, 14.6), (9.4, 11.2), (14.6, 11.2), (18.0, 14.6), on=k > 1, r=0); track((2.7, 9.8), (7.7, 4.8), (16.3, 4.8), (21.3, 9.8), on=k > 2, r=0)
    elif n.startswith("wired"):
        lit(joined([way((12, 10), (12, 13.2), r=0), way((4.4, 18), (4.4, 13.2, 1.6), (19.6, 13.2, 1.6), (19.6, 18))])); lit(cutout(slab(6.4, 1.6, 17.6, 10.0, 2.0), slab(9.4, 4.4, 14.6, 7.2, .4))); [pad(x, 19.4, 2.9) for x in (4.4, 19.6)]
        s = joined(g.ink); g.ink = [s]
    elif n == "hotspot": pad(12, 12, 3.0); [track((12 + s * 4.4, 4.2), (12 + s * 9.2, 9.0), (12 + s * 9.2, 15.0), (12 + s * 4.4, 19.8), r=0) for s in (-1, 1)]
    elif base == "mobile":
        for i in range(4): x = 3.2 + i * 5.87; track((x, 20.2), (x, 17.0 - i * 4.6), b=False, on=k > i, wide=3.0, p=2.45)
    elif n.startswith("bluetooth"):
        track((5.4, 17.6), (17.4, 7.4), (12.0, 2.6), (12.0, 21.4), (17.4, 16.6), (5.4, 6.4), r=0, wide=2.2, p=2.1)
        if n.endswith("on"): [pad(x, 12, 2.0) for x in (2.4, 21.6)]
    elif base == "volume":
        cone = tile((1.2, 8.8), (4.8, 8.8, 0), (9.6, 4.0, .8), (9.6, 20.0, .8), (4.8, 15.2, 0), (1.2, 15.2), r=1.0); hole = S.disc(5.6, 12, 1.05); cone = minus(cone, hole)
        if k == 0: lit(turned(cone, 1.12, 0, 0, 1.12, (12 - 5.3 * 1.12) * g.u, -.12 * 350)); S.slash(); return
        lit(cone); [track((x - 2.0, y), (x, y + 2.0), (x, 22.0 - y), (x - 2.0, 24 - y), a=False, b=False, r=0, wide=2.2, on=k > i) for i, (x, y) in enumerate(((14.0, 8.4), (17.9, 5.6), (21.8, 2.9)))]
    elif base in ("battery", "charging") or n == "battery-none":
        k = max(k, 0); full_ = base == "charging"      # while charging the bolt stands on a whole battery: a frame would tangle with it
        if not full_: lit(outline_((2.2, 6.0), (20.0, 6.0), (20.0, 18.0), (2.2, 18.0), r=2.4, wide=2.0))
        lit(slab(21.2, 9.4, 23.4, 14.6, .8), k >= 10 or not full_)
        inner = slab(1.2, 5.0, 20.0, 19.0, 3.0) if full_ else slab(4.4, 8.2, 17.8, 15.8, 1.3); L = 1.2 + 1.88 * k if full_ else 4.4 + 1.34 * k; full = slab(-1, 0, L, 24) if k else None
        if k: lit(within(inner, full))
        if k < 10: lit(minus(inner, full) if k else inner, False)
        if base == "charging": bolt = tile((13.6, 2.0), (5.2, 13.2), (9.9, 13.2), (8.0, 22.0), (16.6, 10.8), (11.9, 10.8), r=.35); g.cut(grow(bolt, 1.2 * g.u)); lit(bolt)
        if n == "battery-none": g.dim = []; lit(way((8.4, 9.4), (13.8, 14.6))); lit(way((13.8, 9.4), (8.4, 14.6)))
    elif n.startswith("bell"):
        b = joined([tile((4.8, 16), (4.8, 7.6), (8.6, 3.2), (15.4, 3.2), (19.2, 7.6), (19.2, 16), r=0), way((3.0, 16.4), (21.0, 16.4), wide=2.6)]); lit(b); pad(12, 20.6, 2.4)
        if n.endswith("on"): d = S.disc(18.8, 5.0, 3.5); g.cut(grow(d, S.gap * g.u)); pad(18.8, 5.0, 3.5)
    elif n.startswith("mic"):
        lit(cutout(slab(7.6, 1.0, 16.4, 14.0, 2.9), S.disc(12, 5.4, 1.6))); lit(way((4.0, 10.2), (4.0, 13.4), (8.0, 17.4), (16.0, 17.4), (20.0, 13.4), (20.0, 10.2), r=0)); track((12, 17.4), (12, 20.9), a=False, p=2.1); g.ink = [joined(g.ink)]
    elif n == "clipboard":
        clip = slab(7.4, 1.2, 16.6, 6.2, 1.5); lit(S.apart(slab(3.0, 3.2, 21.0, 22.6, 2.6), clip, 1.2)); lit(clip); S.cut(joined([S.disc(8.0, y, 1.5) for y in (11.2, 17.2)] + [way((8.0, y), (17.0, y), wide=1.5) for y in (11.2, 17.2)]))
    elif n in ("up", "down", "left", "right"):
        p = {"up": ((3.4, 15.8), (12, 7.2), (20.6, 15.8)), "down": ((3.4, 8.2), (12, 16.8), (20.6, 8.2)), "left": ((15.8, 3.4), (7.2, 12), (15.8, 20.6)), "right": ((8.2, 3.4), (16.8, 12), (8.2, 20.6))}[n]; track(*p, r=0, wide=2.9, p=2.6)
    elif n in ("brightness", "sun"):
        core = slab(7.4, 7.4, 16.6, 16.6, 2.6); lit(cutout(core, S.disc(12, 12, 1.9)))
        for i in range(8):
            a = math.radians(45 * i); q = lambda r: (12 + r * math.cos(a), 12 + r * math.sin(a)); lit(S.disc(*q(9.9), 1.5) if n == "sun" and i % 2 else way(q(8.7), q(9.6 if i % 2 else 10.2), wide=2.3))
    elif n in ("night", "moon", "sleep"):
        m = cutout(tile((8.4, 2.8), (2.4, 8.8), (2.4, 15.6), (8.4, 21.6), (15.2, 21.6), (21.0, 15.8), (14.4, 15.8), (8.4, 9.8), r=.5), S.disc(7.5, 15.9, 1.7)); lit(m); pad(17.4, 7.0, 2.5)
    elif n == "headphones": lit(way((3.8, 14), (3.8, 8.2), (8.6, 3.4), (15.4, 3.4), (20.2, 8.2), (20.2, 14), r=0)); [lit(cutout(slab(a, 12.8, a + 7.0, 22.2, 1.9), S.disc(a + 3.5, 17.5, 1.3))) for a in (1.6, 15.4)]; g.ink = [joined(g.ink)]
    elif n == "lock": lit(cutout(slab(3.0, 10.8, 21.0, 22.6, 2.2), S.disc(12, 15.4, 1.9), way((12, 15.4), (12, 18.6), wide=1.6))); lit(way((7.2, 10.8), (7.2, 6.2), (10.2, 3.0), (13.8, 3.0), (16.8, 6.2), (16.8, 10.8), r=0, cap="butt"))
    elif n == "vpn": lit(minus(slab(1.0, 6.2, 12.2, 17.8, 3.0), S.disc(6.2, 12, 1.9))); lit(way((12, 12), (21.4, 12), (21.4, 15.8), r=0, wide=2.7)); lit(way((17.2, 12), (17.2, 15.2), wide=2.4)); g.ink = [joined(g.ink)]
    elif n == "calendar":
        lit(cutout(slab(2.4, 3.6, 21.6, 22.2, 2.6), slab(4.8, 8.8, 19.2, 10.2), *[S.disc(x, y, 1.35) for x, y in ((7.4, 13.7), (12, 13.7), (16.6, 13.7), (7.4, 18.1), (12, 18.1))])); g.cut(joined([way((x, 1), (x, 5.2), wide=4.4) for x in (7.6, 16.4)])); [lit(way((x, 2.6), (x, 5.0), wide=2.3)) for x in (7.6, 16.4)]
    elif n == "search": lit(outline_((2.6, 2.6), (16.8, 2.6), (16.8, 16.8), (2.6, 16.8), r=4.3, wide=2.6)); track((14.8, 14.8), (20.4, 20.4), a=False, wide=2.6, p=2.6); g.ink = [joined(g.ink)]
    elif n == "restart": track((12.6, 4.4), (7.6, 4.4), (3.0, 9.0), (3.0, 16.0), (7.8, 20.8), (16.2, 20.8), (21.0, 16.0), (21.0, 11.6), r=0, a=False); lit(tile((13.6, .4), (19.6, 4.4), (13.6, 8.4), r=.4))
    elif n == "leave": lit(way((11.6, 2.6), (5.6, 2.6), (2.8, 5.4), (2.8, 18.6), (5.6, 21.4), (11.6, 21.4), r=0, cap="butt")); track((8.6, 12), (19.6, 12), b=False); lit(tile((15.8, 6.4), (22.6, 12), (15.8, 17.6), (15.8, 14.2), (17.4, 12), (15.8, 9.8), r=.3))
    elif n == "user": lit(cutout(tile((9.8, 1.4), (14.2, 1.4), (17.2, 4.4), (17.2, 8.4), (14.2, 11.4), (9.8, 11.4), (6.8, 8.4), (6.8, 4.4)), S.disc(12, 6.4, 1.7))); track((3.4, 20.4), (3.4, 18.2), (7.4, 14.6), (16.6, 14.6), (20.6, 18.2), (20.6, 20.4), r=0)
    elif n == "hibernate": pad(12, 12, 2.4); [track(*q, r=0, a=False, p=1.75) for q in arms((3.6, 0), (9.4, 0))]
    elif n == "power": track((6.8, 5.2), (3.0, 9.0), (3.0, 16.0), (7.8, 20.8), (16.2, 20.8), (21.0, 16.0), (21.0, 9.0), (17.2, 5.2), r=0, a=False, b=False); track((12, 3.2), (12, 12.6), b=False, p=2.3)
    elif n == "settings":
        for x, y in ((4.4, 15.6), (12, 7.6), (19.6, 14.0)): lit(way((x, 2.4), (x, 21.6), wide=2.0)); d = S.disc(x, y, 3.1); g.cut(d); pad(x, y, 3.1)
        g.ink = [joined(g.ink)]
    elif n == "drive": lit(slab(4.0, 9.4, 20.0, 22.6, 2.4)); g.cut(joined([way((12, 14.2), (12, 18.4), wide=1.5), S.disc(12, 18.4, 1.6), S.disc(12, 13.6, 1.0)])); lit(cutout(slab(6.8, 1.4, 17.2, 8.1, .8), S.disc(9.9, 4.8, 1.2), S.disc(14.1, 4.8, 1.2)))
    elif n == "keyboard": lit(cutout(slab(.9, 4.6, 23.1, 19.4, 2.4), *[S.disc(x, 9.4, 1.3) for x in (5.6, 9.87, 14.13, 18.4)], way((7.6, 14.7), (16.4, 14.7), wide=1.9)))
    elif n == "camera": lit(cutout(slab(.9, 5.0, 15.6, 19.0, 2.4), S.disc(8.2, 12, 2.1))); lit(tile((17.0, 10.4), (23.0, 6.0), (23.0, 18.0), (17.0, 13.6), r=.4))
    elif n == "phone": lit(cutout(slab(4.8, 1.0, 19.2, 23.0, 2.4), way((10.2, 4.6), (13.8, 4.6), wide=1.5), S.disc(12, 18.9, 1.5)))
    elif n == "mail": lit(outline_((2.0, 4.8), (22.0, 4.8), (22.0, 19.2), (2.0, 19.2), r=2.4)); lit(way((3.0, 6.0), (10.0, 13.0), (14.0, 13.0), (21.0, 6.0), r=0)); g.ink = [joined(g.ink)]
    elif n == "note": lit(way((7.4, 18.2), (7.4, 6.6), (11.0, 3.4), (20.2, 3.4), (20.2, 16.4), r=0, wide=2.6)); [(g.cut(S.disc(x, y, 3.3)), pad(x, y, 3.4)) for x, y in ((5.4, 18.6), (18.2, 16.8))]; g.ink = [joined(g.ink)]; g.cut(joined([S.disc(5.4, 18.6, 1.4), S.disc(18.2, 16.8, 1.4)]))
    elif n == "play": lit(cutout(tile((5.0, 2.0), (22.6, 12), (5.0, 22.0), r=1.2), S.disc(10.4, 12, 2.0)))
    elif n == "pause": [lit(cutout(slab(x, 2.4, x + 6.6, 21.6, 1.7), S.disc(x + 3.3, 6.4, 1.3), S.disc(x + 3.3, 17.6, 1.3))) for x in (3.8, 13.6)]
    elif n == "printer": lit(slab(6.0, 1.6, 18.0, 6.4, 1.0)); paper = slab(6.6, 14.2, 17.4, 22.4, 1.0); lit(cutout(S.apart(slab(1.4, 7.7, 22.6, 18.8, 2.2), paper), S.disc(18.4, 11.0, 1.2))); lit(paper)
    elif n == "update": lit(outline_((2.6, 2.6), (21.4, 2.6), (21.4, 21.4), (2.6, 21.4), r=5.6)); lit(way((12, 7.0), (12, 16.0))); lit(way((8.0, 12.4), (12, 16.4), (16.0, 12.4), r=0)); g.ink = [joined(g.ink)]
    elif n == "info": lit(slab(1.4, 1.4, 22.6, 22.6, 6.2)); g.cut(joined([S.disc(12, 7.4, 1.9), way((12, 12), (12, 17.0), wide=2.5)]))
    elif n == "warning": lit(tile((12, .8), (23.6, 21.6), (.4, 21.6), r=2.2)); g.cut(joined([way((12, 9.0), (12, 12.8), wide=2.4), S.disc(12, 17.2, 1.7)]))
    elif n == "shield": lit(tile((12, 1.2), (21.0, 4.6), (21.0, 13.6), (12, 22.8), (3.0, 13.6), (3.0, 4.6), r=.8)); g.cut(joined([way((8.0, 11.0), (11.2, 14.2), (16.4, 9.0), r=0, wide=2.1)] + [S.disc(*q, 1.5) for q in ((8.0, 11.0), (16.4, 9.0))]))
    elif n == "touchpad": lit(cutout(slab(1.6, 3.4, 22.4, 20.6, 2.6), slab(-1, 14.2, 25, 15.4), slab(11.4, 14.8, 12.6, 25), S.disc(12, 8.8, 1.7)))
    elif n == "flight":
        lit(joined([way((12, 3.4), (12, 20.0), wide=4.2), way((2.4, 14.8), (12, 8.4), (21.6, 14.8), r=0, wide=3.4), way((7.6, 21.2), (12, 18.2), (16.4, 21.2), r=0, wide=2.8)])); g.cut(S.disc(12, 11.4, 1.3))
    elif n == "fog": [track((a, y), (b, y), wide=2.2, p=2.1, a=i % 2 == 0, b=i % 2 == 1) for i, (a, b, y) in enumerate(((5.6, 19.0, 3.9), (2.8, 15.0, 9.3), (9.0, 21.2, 14.7), (4.4, 17.0, 20.1)))]
    elif n in ("rain", "storm", "snow", "cloud", "sun-cloud"):
        def cl(x, y, k, hole=True):
            s = tile(*[(12 + (a - 12) * k + x, 12 + (b - 12) * k + y) for a, b in ((.9, 16.8), (.9, 13.4), (4.2, 10.0), (6.2, 10.0), (6.2, 7.8), (9.6, 4.4), (14.4, 4.4), (18.0, 8.0), (18.0, 10.2), (20.2, 10.2), (23.1, 13.1), (23.1, 16.8), (20.2, 19.7), (3.8, 19.7))], r=.3); return minus(s, joined([S.disc(12 + (a - 12) * k + x, 12 + (15 - 12) * k + y, 1.35 * max(k, .9)) for a in (6.4, 12, 17.6)])) if hole else s
        if n == "cloud": lit(cl(0, 0, 1))
        elif n == "sun-cloud":
            lit(slab(4.4, 4.4, 13.4, 13.4, 2.6)); [lit(way(a, b, wide=2.0)) for a, b in (((8.9, 1.4), (8.9, 2.2)), ((1.4, 8.9), (2.2, 8.9)), ((3.0, 3.0), (3.7, 3.7)), ((14.8, 3.0), (14.1, 3.7)))]; c = cl(2.0, 3.4, .81); g.cut(grow(cl(2.0, 3.4, .81, False), 1.3 * g.u)); lit(c)
        else:
            c = cl(0, -3.8, .92, n != "storm")
            if n == "storm": b = tile((14.6, 9.0), (7.4, 17.4), (11.7, 17.4), (10.0, 23.2), (17.0, 14.9), (12.7, 14.9), r=.3); lit(minus(c, grow(b, 1.2 * g.u))); lit(b)
            elif n == "rain": lit(c); [track((x, 17.8), (x, 20.6), a=False, wide=2.0, p=1.9) for x in (6.4, 12, 17.6)]
            else: lit(c); [pad(x, y, 2.0) for x, y in ((6.0, 19.0), (12, 21.0), (18.0, 19.0))]
    if off: S.slash()

CIRCUIT = Style(id="circuit", name="Circuit", stem=98, bar=98, wide=1.1, X=545, A=745, D=-195, side=66, turn=("cut", 110), cap="round", join="round", dotSize=1.6, symbolPen=96, symbolCap="round", symbolJoin="round", soft=.5, gap=1.3, corner="cut", over=0,
    letters=table(circuit, LETTERS + "%&"), symbols=table(circuit_sign, symbols.NAMES), make=own_hand(CircuitDrawing, close=98),
    look=Look(upper="#8dffc6", lower="#12c07a", glow=.45, bevel=.9, rim=1.0, shine=.45, back=.45, onLight=("#0f8f63", "#04442f")))

STYLES = [s for s in (globals().get(n) for n in ("ORBIT", "HUNTER", "HULL", "PRISM", "CIRCUIT")) if s]
