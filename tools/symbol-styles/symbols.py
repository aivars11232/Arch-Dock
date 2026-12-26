# The symbols: drawn on 24 by 24 squares, down and to the right. A style may
# say how the common ones are built (`wifi`, `battery`, `volume` ...) or draw
# any of them itself (`symbols`).
import json, os
from engine import *
NAMES = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "names.json")))
CODE = {n: 0xE000 + i for i, n in enumerate(NAMES)}      # and 0xE100 on for the fainter part behind

def erode(p, r): return minus(p, outline(p, 2 * r))
def outline(p, w, join=LineJoin.ROUND_JOIN):
    q = Path(p); q.stroke(w, LineCap.ROUND_CAP, join, 4); return tidy(q)
def soft(p, r):
    """The shape with its outer corners rounded by r (in the font's lengths)."""
    if r <= 0: return p
    q = erode(p, r); return plus(q, outline(q, 2 * r)) if len(list(q.segments)) else p
def grown(p, r): return plus(p, outline(p, 2 * r))

class Shapes:
    """Solid parts with even gaps between them: what a symbol is built of.
    Lengths in squares of 24."""
    def __init__(self, g):
        self.g = g; self.u = g.u; p = g.p
        self.round = getattr(p, "soft", 1.1)      # how soft outer corners are
        self.gap = getattr(p, "gap", 1.25)        # the air between two parts
        self.pen = min(max(g.pen, 1.0), 3.0)
    def at(self, *pts): return [self.g.place(x, y) for x, y in pts]
    def poly(self, *pts, r=None): return soft(poly(self.at(*pts)), (self.round if r is None else min(r, r if self.round else 0)) * self.u)
    def box(self, x0, y0, x1, y1, r):
        k = getattr(self.g.p, "corner", "round"); r = min(r, (x1 - x0) / 2, (y1 - y0) / 2)
        if k == "sharp" or r <= 0.01: return poly(self.at((x0, y0), (x1, y0), (x1, y1), (x0, y1)))
        if k == "cut": r *= .72; return poly(self.at((x0 + r, y0), (x1 - r, y0), (x1, y0 + r), (x1, y1 - r), (x1 - r, y1), (x0 + r, y1), (x0, y1 - r), (x0, y0 + r)))
        return tidy(self.g.path("M", x0 + r, y0, "L", x1 - r, y0, "h", x1, y0 + r, "L", x1, y1 - r, "v", x1 - r, y1, "L", x0 + r, y1, "h", x0, y1 - r, "L", x0, y0 + r, "v", x0 + r, y0, "Z", mode=("round", 0.62)))
    def disc(self, x, y, r): return oval(*self.g.place(x, y), r * self.u)
    def path(self, *ops, r=None): return soft(tidy(self.g.path(*ops, mode=("round", 0.5523))), (self.round if r is None else r) * self.u)
    def pen_(self, *ops, wide=None, cap=None, mode=("round", 0.5523)): return self.g.stroked(self.g.path(*ops, mode=mode), (wide or self.pen) * self.u, None, cap)
    def bow(self, x, y, r, a0, a1, wide=None, cap=None): return self.g.stroked(self.g.bow(x, y, r, a0, a1), (wide or self.pen) * self.u, None, cap)
    def band(self, x, y, r0, r1, a0, a1, soften=None):
        """Part of a ring between two radii, its corners soft."""
        q = min(self.round if soften is None else soften, (r1 - r0) / 2 - .02); q = max(q, 0); e = math.degrees(q / max((r0 + r1) / 2, .1)); w = r1 - r0 - 2 * q
        inner = self.g.stroked(self.g.bow(x, y, (r0 + r1) / 2, a0 + e, a1 - e), max(w, .02) * self.u, None, "butt")
        return plus(inner, outline(inner, 2 * q * self.u)) if q else inner
    def apart(self, whole, part, gap=None):
        """The whole with room cut out of it for the part, and the part."""
        return minus(whole, grown(part, (gap or self.gap) * self.u))
    def lit(self, shape, on=True): (self.g.ink if on else self.g.dim).append(shape)
    def slash(self):
        a, b = (3.2, 3.6), (20.8, 20.4); w = max(self.pen, 1.9); self.g.cut(self.g.stroked(self.g.path("M", *a, "L", *b), (w + 2 * self.gap) * self.u, None, "round")); self.lit(self.pen_("M", *a, "L", *b, wide=w))

def wifi(g, n):
    """n: 0 to 4; three thick bands of a fan, the unlit ones faint."""
    S = Shapes(g); kind = getattr(g.p, "wifi", "fan"); cy = 20.0; R = 15.6; gap = S.gap; t = (R - 2 * gap) / 3; lit = min(n, 3)
    if kind == "bars": return mobile(g, n)
    if kind == "arcs":                                   # round-ended arcs over a dot
        w = min(S.pen * 1.08, 3.2); S.lit(S.disc(12, 18.6, w * .72), lit > 0)
        for i, r in ((2, 7.4), (3, 13.2)): S.lit(S.bow(12, 19.0, r - (0 if i == 2 else w * .1), 47, 133, wide=w), lit >= i)
        return
    r0 = t * 1.12; wedge = tidy(g.path("M", 12, cy, "L", 12 - r0 * .7071, cy - r0 * .7071, "C", 12 - r0 * .36, cy - r0 * 1.06, 12 + r0 * .36, cy - r0 * 1.06, 12 + r0 * .7071, cy - r0 * .7071, "Z"))
    S.lit(soft(wedge, min(S.round, 1.0) * g.u), lit > 0); t2 = (R - r0 - 2 * gap) / 2
    for i in (2, 3): a = r0 + gap + (i - 2) * (t2 + gap); S.lit(S.band(12, cy, a, a + t2, 45, 135), lit >= i)

def mobile(g, n):
    S = Shapes(g); w = 4.0; gap = (21 - 4 * w) / 3
    for i in range(4): h = 5.6 + i * 4.2; x = 1.5 + i * (w + gap); S.lit(S.box(x, 20.6 - h, x + w, 20.6, min(1.5, S.round * 1.3)), n > i)

BOLT = ((13.6, 2.6), (6.6, 13.2), (11.1, 13.2), (10.0, 21.4), (17.4, 10.4), (12.7, 10.4))
def battery(g, n, charging=False, none=False):
    S = Shapes(g); kind = getattr(g.p, "battery", "flat")
    if kind == "upright":
        body = S.box(6.2, 4.4, 17.8, 22.4, 3.4); nub = S.box(9.4, 1.5, 14.6, 3.3, .9); level = 22.4 - 18.0 * n / 10; lower = rect(-100, -500, 1100, g.place(0, level)[1])
        S.lit(within(body, lower)); S.lit(minus(body, lower), False); S.lit(nub, n >= 10)
        bolt = poly(S.at(*[(12 + (x - 12) * .74, 13.6 + (y - 12) * .74) for x, y in BOLT]))
    else:
        body = S.box(1.2, 5.6, 20.4, 18.4, 4.3); nub = within(S.disc(20.6, 12, 2.5), rect(*[g.place(21.3, 0)[0], -500], 1100, 1100)); level = g.place(1.2 + 19.2 * n / 10, 0)[0]
        S.lit(within(body, rect(-100, -500, level, 1100))) if n else None; S.lit(minus(body, rect(-100, -500, level, 1100)), False) if n < 10 else None; S.lit(nub, n >= 10)
        bolt = poly(S.at(*[(10.8 + (x - 12) * .86, 12 + (y - 12) * .86) for x, y in BOLT]))
    if charging: b = soft(bolt, min(.7, S.round) * g.u); g.cut(grown(bolt, S.gap * .92 * g.u)); S.lit(b)
    if none: x = plus(S.pen_("M", 8, 9.4, "L", 13.4, 14.8, wide=1.9), S.pen_("M", 13.4, 9.4, "L", 8, 14.8, wide=1.9)); g.cut(x)

def bluetooth(g, on=False, off=False):
    S = Shapes(g); w = max(S.pen, 1.7); k = 1.0
    S.lit(S.pen_("M", 6.6, 7.2, "L", 17.4, 16.6, "L", 12, 21.4, "L", 12, 2.6, "L", 17.4, 7.4, "L", 6.6, 16.8, wide=w))
    if on: [S.lit(S.disc(x, 12, w * .66)) for x in (3.4, 20.6)]
    if off: S.slash()

def cone(S): return S.poly((1.8, 8.6), (6.0, 8.6), (11.6, 3.8), (11.6, 20.2), (6.0, 15.4), (1.8, 15.4), r=min(S.round * 1.25, 1.6))
def volume(g, n):
    S = Shapes(g); w = min(max(S.pen, 1.6), 2.7)
    if n == 0: S.lit(turned(cone(S), 1.12, 0, 0, 1.12, (12 - 6.7 * 1.12) * g.u, -.12 * MIDDLE)); S.slash(); return
    S.lit(cone(S))
    for i, r in enumerate((4.3, 4.3 + w + S.gap, 4.3 + 2 * (w + S.gap))):
        r = min(r, 23.3 - 11.2 - w / 2); S.lit(S.bow(11.2, 12, r, -(50 - 3 * i), 50 - 3 * i, wide=w), n > i)

def bell(g, on=False, off=False):
    S = Shapes(g); b = S.path("M", 12, 1.8, "C", 7.4, 1.8, 5.0, 5.0, 5.0, 9.0, "L", 5.0, 11.8, "C", 5.0, 13.6, 2.9, 14.6, 2.9, 16.4, "C", 2.9, 17.6, 3.8, 18.2, 5.0, 18.2, "L", 19.0, 18.2, "C", 20.2, 18.2, 21.1, 17.6, 21.1, 16.4, "C", 21.1, 14.6, 19.0, 13.6, 19.0, 11.8, "L", 19.0, 9.0, "C", 19.0, 5.0, 16.6, 1.8, 12, 1.8, "Z", r=.4)
    S.lit(b); S.lit(S.path("M", 8.4, 19.7, "L", 15.6, 19.7, "C", 15.0, 23.2, 9.0, 23.2, 8.4, 19.7, "Z", r=.4))
    if on: d = S.disc(18.4, 5.2, 3.7); g.cut(grown(d, S.gap * g.u)); S.lit(d)
    if off: S.slash()

def arrow(g, d):
    S = Shapes(g); p = {"up": (4.6, 15.6, 12, 8.4, 19.4, 15.6), "down": (4.6, 8.4, 12, 15.6, 19.4, 8.4), "left": (15.6, 4.6, 8.4, 12, 15.6, 19.4), "right": (8.4, 4.6, 15.6, 12, 8.4, 19.4)}[d]
    S.lit(S.pen_("M", p[0], p[1], "L", p[2], p[3], "L", p[4], p[5], wide=min(S.pen * 1.18, 3.4)))

def cloud(S, x=0, y=0, k=1.0):
    q = lambda a, b: (12 + (a - 12) * k + x, 12 + (b - 12) * k + y); d = lambda a, b, r: S.disc(*q(a, b), r * k)
    return joined([d(6.6, 14.6, 5.0), d(12.6, 10.6, 6.6), d(18.0, 14.9, 4.7), S.box(*q(6.6, 11), *q(18.0, 19.6), .01)])
def sunny(S, x, y, r, r0, r1, wide):
    S.lit(S.disc(x, y, r))
    for i in range(8): a = math.radians(45 * i + 0); S.lit(S.pen_("M", x + r0 * math.cos(a), y + r0 * math.sin(a), "L", x + r1 * math.cos(a), y + r1 * math.sin(a), wide=wide))
def crescent(S): return soft(minus(S.disc(11.4, 12.6, 9.6), S.disc(16.6, 7.8, 8.6)), .7 * S.u)

def draw(g, n):
    own = g.p.symbols.get(n)
    if own: own(g); return
    base, _, k = n.rpartition("-"); S = Shapes(g); u = g.u
    if base == "wifi" and k.isdigit(): return wifi(g, int(k))
    if n == "wifi-off": wifi(g, 4); S.slash(); return
    if base == "mobile": return mobile(g, int(k))
    if base == "battery" and k.isdigit(): return battery(g, int(k))
    if base == "charging": return battery(g, int(k), charging=True)
    if n == "battery-none": return battery(g, 0, none=True)
    if n.startswith("bluetooth"): return bluetooth(g, n.endswith("on"), n.endswith("off"))
    if base == "volume": return volume(g, int(k))
    if n.startswith("bell"): return bell(g, n.endswith("on"), n.endswith("off"))
    if n in ("up", "down", "left", "right"): return arrow(g, n)
    w = min(max(S.pen, 1.6), 2.7); thin = 1.5
    line = lambda *o, wide=thin: S.pen_(*o, wide=wide)
    if n.startswith("wired"):
        # a network socket: a plate with the plug's stepped opening, its contacts in it
        hole = S.poly((6.0, 17.6), (6.0, 10.2), (8.9, 10.2), (8.9, 7.2), (15.1, 7.2), (15.1, 10.2), (18.0, 10.2), (18.0, 17.6), r=.6)
        S.lit(minus(S.box(1.6, 2.6, 22.4, 21.4, 4.4), hole)); [S.lit(S.pen_("M", x, 14.0, "L", x, 17.8, wide=1.25, cap="butt")) for x in (8.7, 10.9, 13.1, 15.3)]
        if n.endswith("off"): S.slash()
    elif n == "hotspot":
        S.lit(S.disc(12, 12, 2.5)); [S.lit(S.bow(12, 12, r, s - 44, s + 44, wide=w)) for r in (2.5 + S.gap + w / 2 + .3, 2.5 + 2 * S.gap + 1.5 * w + .6) for s in (0, 180)]
    elif n == "flight": S.lit(S.path("M", 12, 1.6, "C", 13.8, 1.6, 14.3, 3.6, 14.3, 5, "L", 14.3, 8.6, "L", 22.2, 13.4, "L", 22.2, 16.6, "L", 14.3, 14.4, "L", 14.3, 18.0, "L", 17.0, 20.0, "L", 17.0, 22.4, "L", 12, 21.0, "L", 7.0, 22.4, "L", 7.0, 20.0, "L", 9.7, 18.0, "L", 9.7, 14.4, "L", 1.8, 16.6, "L", 1.8, 13.4, "L", 9.7, 8.6, "L", 9.7, 5, "C", 9.7, 3.6, 10.2, 1.6, 12, 1.6, "Z", r=min(S.round, .8)))
    elif n in ("lock", "vpn"):
        if n == "lock": S.lit(S.box(3.8, 10.2, 20.2, 22.2, 3.4)); S.lit(S.pen_("M", 7.6, 11, "L", 7.6, 7.2, "v", 12, 2.9, "h", 16.4, 7.2, "L", 16.4, 11, wide=w, cap="butt"))
        else: r = S.disc(7.6, 12, 6.0); S.lit(minus(r, S.disc(6.6, 12, 1.9))); S.lit(S.pen_("M", 12, 12, "L", 21.6, 12, "L", 21.6, 15.6, wide=w)); S.lit(S.pen_("M", 17.2, 12, "L", 17.2, 14.8, wide=w))
    elif n.startswith("mic"):
        S.lit(S.box(8.0, 1.4, 16.0, 14.0, 4.0)); S.lit(S.pen_("M", 4.6, 10.6, "v", 12, 17.9, "h", 19.4, 10.6, wide=min(w, 2.3))); S.lit(S.pen_("M", 12, 17.9, "L", 12, 21.6, wide=min(w, 2.3)))
        if n.endswith("off"): S.slash()
    elif n == "headphones": S.lit(S.pen_("M", 3.6, 14.4, "L", 3.6, 11.4, "v", 12, 3.0, "h", 20.4, 11.4, "L", 20.4, 14.4, wide=w)); [S.lit(S.box(*b, 2.2)) for b in ((2.4, 13.2, 8.2, 21.8), (15.8, 13.2, 21.6, 21.8))]
    elif n == "clipboard":
        clip = S.box(7.8, 1.6, 16.2, 6.6, 1.9); S.lit(S.apart(S.box(3.8, 3.6, 20.2, 22.4, 3.6), clip)); S.lit(clip); g.cut(joined([line("M", 8.2, 12.2, "L", 15.8, 12.2, wide=1.7), line("M", 8.2, 16.8, "L", 13.2, 16.8, wide=1.7)]))
    elif n in ("brightness", "sun"): sunny(S, 12, 12, 4.9, 8.6, 10.2, min(w, 2.3))
    elif n in ("night", "moon", "sleep"): S.lit(crescent(S))
    elif n == "drive": S.lit(S.box(4.8, 8.6, 19.2, 22.4, 3.4)); a = S.box(7.4, 1.6, 16.6, 8.6 - S.gap, 1.4); S.lit(minus(a, joined([S.box(9.4, 3.6, 11.1, 5.3, .3), S.box(12.9, 3.6, 14.6, 5.3, .3)])))
    elif n == "note": S.lit(joined([S.disc(6.4, 18.2, 3.7), S.disc(17.2, 16.2, 3.7), poly(S.at((8.1, 5.2), (20.9, 2.6), (20.9, 7.0), (8.1, 9.6))), poly(S.at((8.1, 5.2), (10.1, 5.2), (10.1, 18.2), (8.1, 18.2))), poly(S.at((18.9, 3), (20.9, 2.6), (20.9, 16.2), (18.9, 16.2)))]))
    elif n == "play": S.lit(S.poly((5.6, 2.6), (21.6, 12), (5.6, 21.4), r=max(S.round, .01) * 1.7))
    elif n == "pause": [S.lit(S.box(x, 3.6, x + 5.4, 20.4, 2.0)) for x in (4.6, 14.0)]
    elif n == "phone": S.lit(minus(S.box(5.4, 1.4, 18.6, 22.6, 3.4), line("M", 10.4, 4.8, "L", 13.6, 4.8, wide=1.6)))
    elif n == "printer": S.lit(S.box(6.2, 1.8, 17.8, 6.6, 1.4)); paper = S.box(6.2, 14.0, 17.8, 22.2, 1.6); S.lit(S.apart(S.box(1.8, 6.6 + S.gap, 22.2, 18.6, 3.0), paper)); S.lit(paper)
    elif n == "update": S.lit(minus(S.disc(12, 12, 10.4), joined([line("M", 12, 6.8, "L", 12, 16.4, wide=2.2), line("M", 7.8, 12.6, "L", 12, 16.8, "L", 16.2, 12.6, wide=2.2)])))
    elif n == "keyboard": S.lit(minus(S.box(1.4, 5.0, 22.6, 19.0, 3.4), joined([S.disc(x, 9.7, 1.15) for x in (5.9, 9.97, 14.03, 18.1)] + [line("M", 7.4, 14.5, "L", 16.6, 14.5, wide=1.8)])))
    elif n == "camera": S.lit(S.box(1.4, 5.4, 15.8, 18.6, 3.6)); S.lit(S.poly((15.8 + S.gap, 10.4), (22.8, 6.2), (22.8, 17.8), (15.8 + S.gap, 13.6), r=.9))
    elif n == "touchpad": S.lit(minus(S.box(1.8, 3.6, 22.2, 20.4, 3.6), joined([line("M", 1, 14.8, "L", 23, 14.8, wide=1.3), line("M", 12, 14.8, "L", 12, 21, wide=1.3)])))
    elif n == "shield": S.lit(minus(S.path("M", 12, 1.6, "L", 20.8, 4.8, "L", 20.8, 11.2, "C", 20.8, 17.0, 17.0, 20.8, 12, 22.6, "C", 7.0, 20.8, 3.2, 17.0, 3.2, 11.2, "L", 3.2, 4.8, "Z"), line("M", 7.9, 11.9, "L", 11.0, 15.0, "L", 16.4, 8.6, wide=2.1)))
    elif n == "power": S.lit(S.bow(12, 13, 8.4, 130, 410, wide=max(w, 2.2))); S.lit(S.pen_("M", 12, 2.6, "L", 12, 11.4, wide=max(w, 2.2)))
    elif n == "restart":
        S.lit(S.bow(12, 12.8, 8.4, 66, 372, wide=max(w, 2.2))); S.lit(S.poly((14.0, .8), (20.4, 5.2), (14.0, 9.6), r=.7))
    elif n == "leave":
        a = plus(S.pen_("M", 8.6, 12, "L", 21.0, 12, wide=max(w, 2.2)), S.pen_("M", 16.4, 7.2, "L", 21.2, 12, "L", 16.4, 16.8, wide=max(w, 2.2)))
        S.lit(S.apart(S.box(2.2, 2.2, 13.4, 21.8, 3.2), a)); S.lit(a)
    elif n == "user": S.lit(S.disc(12, 7.0, 5.2)); S.lit(S.path("M", 2.4, 21.8, "C", 2.4, 16.6, 6.6, 13.2 + S.gap * .6, 12, 13.2 + S.gap * .6, "C", 17.4, 13.2 + S.gap * .6, 21.6, 16.6, 21.6, 21.8, "Z"))
    elif n == "hibernate":
        for i in range(3):
            c, s_ = math.cos(math.radians(60 * i + 30)), math.sin(math.radians(60 * i + 30)); to = lambda r, o: (12 + r * c - o * s_, 12 + r * s_ + o * c)
            S.lit(S.pen_("M", *to(-10, 0), "L", *to(10, 0), wide=min(w, 2.1)))
            for k in (1, -1): S.lit(S.pen_("M", *to(k * 9.2, 3.0), "L", *to(k * 6.2, 0), "L", *to(k * 9.2, -3.0), wide=min(w, 1.8)))
    elif n == "info": S.lit(minus(S.disc(12, 12, 10.4), joined([S.pen_("M", 12, 11.6, "L", 12, 17.2, wide=2.4), S.disc(12, 7.2, 1.55)])))
    elif n == "warning": S.lit(minus(S.poly((12, 1.4), (23.4, 21.4), (.6, 21.4), r=2.2 if S.round else 0), joined([S.pen_("M", 12, 8.8, "L", 12, 13.4, wide=2.3), S.disc(12, 17.4, 1.45)])))
    elif n == "cloud": S.lit(cloud(S))
    elif n == "sun-cloud":
        c = cloud(S, 1.8, 3.0, .80); sunny(S, 8.8, 8.8, 3.6, 6.1, 7.1, 1.7); g.cut(grown(c, S.gap * u)); S.lit(c)
    elif n in ("rain", "snow", "storm"):
        c = cloud(S, 0, -3.6, .92)
        if n == "storm": b = soft(poly(S.at((13.8, 11.4), (7.6, 18.0), (11.4, 18.0), (9.8, 23.4), (16.2, 16.0), (12.4, 16.0))), .4 * u); S.lit(S.apart(c, b)); S.lit(b)
        else:
            S.lit(c)
            if n == "rain": [S.lit(S.pen_("M", x, 18.6, "L", x - 1.3, 21.8, wide=2.0)) for x in (7.6, 12.6, 17.6)]
            else: [S.lit(S.disc(x, y, 1.55)) for x, y in ((6.8, 19.0), (12, 21.4), (17.2, 19.0))]
    elif n == "fog": [S.lit(S.pen_("M", a, y, "L", b, y, wide=2.3)) for a, b, y in ((5.4, 19.4, 4.8), (2.6, 15.2, 9.6), (8.4, 21.4, 14.4), (4.6, 17.0, 19.2))]
    elif n == "calendar":
        S.lit(minus(S.box(2.8, 3.6, 21.2, 22.0, 3.6), joined([line("M", 1, 9.6, "L", 23, 9.6, wide=1.3)] + [S.disc(x, y, 1.15) for x, y in ((7.7, 13.6), (12, 13.6), (16.3, 13.6), (7.7, 17.6), (12, 17.6))]))); [(g.cut(line("M", x, 1.0, "L", x, 5.6, wide=2.0 + 2 * S.gap)), S.lit(S.pen_("M", x, 2.4, "L", x, 5.4, wide=2.0))) for x in (7.8, 16.2)]
    elif n == "search": S.lit(g.stroked(S.disc(10.2, 10.2, 7.0), w * u)); S.lit(S.pen_("M", 15.4, 15.4, "L", 21.0, 21.0, wide=max(w, 2.3) * 1.12))
    elif n == "settings":
        s = joined([S.disc(12, 12, 8.3)] + [S.disc(12 + 7.7 * math.cos(math.radians(45 * i)), 12 + 7.7 * math.sin(math.radians(45 * i)), 2.7) for i in range(8)]); S.lit(minus(s, S.disc(12, 12, 3.5)))
    elif n == "mail": S.lit(minus(S.box(1.6, 4.0, 22.4, 20.0, 3.6), line("M", 1.0, 6.6, "L", 10.2, 12.9, "C", 11.4, 13.7, 12.6, 13.7, 13.8, 12.9, "L", 23.0, 6.6, wide=1.4)))
    else: raise KeyError(n)

def signs(style, only=None):
    from letters import finish
    out = []
    for n in only or NAMES:
        g = Symbol(style); draw(g, n); keep = style.slant; front = g.shape(); back = joined(g.dim)
        if back.bounds and front.bounds and len(list(back.segments)): back = minus(back, front)
        for code, s in ((CODE[n], front), (CODE[n] + 0x100, back)):
            if len(list(s.segments)): style.slant = 0; out.append((code, finish(s, style, "sym:" + n))); style.slant = keep
    return out
