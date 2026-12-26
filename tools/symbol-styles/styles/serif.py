# Five serif styles. One kit draws them all: strokes whose thickness is set at
# every turning point, stems with feet and heads, arms with beaks. Each style
# says how its feet, ends and strokes are made.
import math
import letters as bones
import symbols as signsOf
from engine import *
from symbols import Shapes, soft, grown, erode, outline
from depth import Look


# ------------------------------------------------------------ strokes

def eased(kind, t):
    """How the thickness goes from one point to the next, and how fast."""
    if kind == "in": return t ** 2.6, 2.6 * t ** 1.6                      # late: an end that opens
    if kind == "out": return 1 - (1 - t) ** 2.6, 2.6 * (1 - t) ** 1.6     # early: a start that closes
    if kind == "even": return t, 1.0
    if kind in ("up", "down"):                                            # as between two ovals: thick only at the side itself
        k = 1.6 if kind == "up" else -1.6; return t * t * (3 - 2 * t) + k * (t * (1 - t)) ** 2, 2 * t * (1 - t) * (3 + k * (1 - 2 * t))
    return t * t * (3 - 2 * t), 6 * t * (1 - t)

def ribbon(segs, wide, caps=("butt", "butt"), ease=None, closed=False, bias=(0, 0)):
    """A stroke along bends (four points each), as thick as `wide` says where they meet."""
    left, right = [], []
    for i, (a, b, c, d) in enumerate(segs):
        w0, w1 = wide[i], wide[i + 1]; how = ease[i] if ease else "soft"
        straight = abs((b[0] - a[0]) * (d[1] - a[1]) - (b[1] - a[1]) * (d[0] - a[0])) < .5 and abs((c[0] - a[0]) * (d[1] - a[1]) - (c[1] - a[1]) * (d[0] - a[0])) < .5
        n = 1 if straight and abs(w0 - w1) < .01 else 4
        def at(t):
            u = 1 - t
            p = [u ** 3 * a[k] + 3 * t * u * u * b[k] + 3 * t * t * u * c[k] + t ** 3 * d[k] for k in (0, 1)]
            v = [3 * (u * u * (b[k] - a[k]) + 2 * u * t * (c[k] - b[k]) + t * t * (d[k] - c[k])) for k in (0, 1)]
            q = [6 * (u * (c[k] - 2 * b[k] + a[k]) + t * (d[k] - 2 * c[k] + b[k])) for k in (0, 1)]
            l = math.hypot(*v) or 1e-6; T = (v[0] / l, v[1] / l); N = (-T[1], T[0]); turn = (v[0] * q[1] - v[1] * q[0]) / (l * l)
            e, de = eased(how, t); w = (w0 + (w1 - w0) * e) / 2; dw = (w1 - w0) * de / 2; r = []
            for s in (1, -1):
                r.append(((p[0] + s * w * N[0], p[1] + s * w * N[1]), tuple(v[k] + s * (dw * N[k] - w * turn * T[k]) for k in (0, 1))))
            return r + [T]
        for j in range(n):
            A, B = at(j / n), at((j + 1) / n); h = 1 / (3 * n)
            for side, k in ((left, 0), (right, 1)):
                (p0, v0), (p1, v1) = A[k], B[k]; side.append((p0, (p0[0] + v0[0] * h, p0[1] + v0[1] * h), (p1[0] - v1[0] * h, p1[1] - v1[1] * h), p1))
        if i == 0: first = A0 = at(0)[2]
        last = at(1)[2]
    P = Path(); n = P.getPen()
    if closed:
        n.moveTo(left[0][0]); [n.curveTo(*s[1:]) for s in left]; n.closePath(); Q = Path(); m = Q.getPen(); m.moveTo(right[0][0]); [m.curveTo(*s[1:]) for s in right]; m.closePath()
        P, Q = tidy(P), tidy(Q); size = lambda p: (p.bounds[2] - p.bounds[0]) * (p.bounds[3] - p.bounds[1])
        return minus(P, Q) if size(P) > size(Q) else minus(Q, P)
    def round_cap(p, q, T, w):          # from p to q, bulging along T
        k = .5523 * w / 2; o = (T[0] * w / 2, T[1] * w / 2); m = ((p[0] + q[0]) / 2 + o[0], (p[1] + q[1]) / 2 + o[1]); e = ((q[0] - p[0]) / 2 * .5523, (q[1] - p[1]) / 2 * .5523)
        n.curveTo((p[0] + T[0] * k, p[1] + T[1] * k), (m[0] - e[0], m[1] - e[1]), m); n.curveTo((m[0] + e[0], m[1] + e[1]), (q[0] + T[0] * k, q[1] + T[1] * k), q)
    n.moveTo(left[0][0]); [n.curveTo(*s[1:]) for s in left]; a, b = left[-1][3], right[-1][3]
    if caps[1] == "round": round_cap(a, b, last, wide[-1])
    else:
        if bias[1] > 0: n.lineTo((a[0] + last[0] * bias[1], a[1] + last[1] * bias[1]))
        if bias[1] < 0: n.lineTo((b[0] - last[0] * bias[1], b[1] - last[1] * bias[1]))
        n.lineTo(b)
    [n.curveTo(s[2], s[1], s[0]) for s in reversed(right)]; a, b = right[0][0], left[0][0]; T = (-first[0], -first[1])
    if caps[0] == "round": round_cap(a, b, T, wide[0])
    else:
        if bias[0] > 0: n.lineTo((b[0] + T[0] * bias[0], b[1] + T[1] * bias[0]))
        if bias[0] < 0: n.lineTo((a[0] - T[0] * bias[0], a[1] - T[1] * bias[0]))
    n.closePath(); return tidy(P)

def bends(nodes, full=.56, closed=False):
    """Turning points to bends. ("t", x, y, w) is the top of a round: y is its outer edge;
    "b" the bottom, "l" and "r" the sides; ("p", x, y, w, degrees) any point of the middle line."""
    pts = []
    for n in nodes:
        k, x, y, w = n[:4]; pts.append({"t": (x, y - w / 2), "b": (x, y + w / 2), "l": (x + w / 2, y), "r": (x - w / 2, y), "p": (x, y)}[k])
    N = len(nodes); dirs = []
    for i, n in enumerate(nodes):
        j = i + 1 if i + 1 < N or closed else i; h = i if j != i else i - 1; a, b = pts[h], pts[j % N]
        dirs.append((math.cos(math.radians(n[4])), math.sin(math.radians(n[4]))) if n[0] == "p" else ((1 if b[0] > a[0] else -1), 0) if n[0] in "tb" else (0, (1 if b[1] > a[1] else -1)))
    segs = []
    for i in range(N if closed else N - 1):
        a, b, S, T = pts[i], pts[(i + 1) % N], dirs[i], dirs[(i + 1) % N]; d = (b[0] - a[0], b[1] - a[1]); l = math.hypot(*d) or 1
        s, t = d[0] * S[0] + d[1] * S[1], d[0] * T[0] + d[1] * T[1]
        if s > .999 * l and t > .999 * l: s = t = l / 3
        else: s = max(s * full, .12 * l); t = max(t * full, .12 * l)
        segs.append((a, (a[0] + S[0] * s, a[1] + S[1] * s), (b[0] - T[0] * t, b[1] - T[1] * t), b))
    return segs


def cutOut(whole, part):
    """The whole without the part, moved a hair's breadth where the two edges would touch."""
    for dx, dy in ((0, 0), (.7, .4), (-.6, .9), (1.3, -1.1), (-1.7, -.8), (2.3, 1.9)):
        try: return minus(whole, turned(part, 1, 0, 0, 1, dx, dy))
        except ValueError: pass
    raise ValueError("a line could not be cut")


# ------------------------------------------------------------ the kit

class Cut:
    """How a style's letters are cut. Lengths in thousandths of the letters' size."""
    def __init__(self, **k):
        self.V, self.H = 130, 46          # thick and thin strokes of capitals and digits
        self.v, self.h = 114, 42          # and of small letters
        self.w = 1.0; self.sw = 1.0; self.dw = 1.0   # how wide capitals, small letters, digits are
        self.L = 46                       # how far a foot stands out,
        self.tt, self.tb, self.br = 22, 24, 34   # how thick its tip is, where it meets the stem, how high it climbs there
        self.c1, self.c1y, self.c2 = .35, 0, .35  # how that climb bends
        self.flag = 40                    # how much a small letter's head slants
        self.drop = 1.0; self.cap = "round"; self.ease = "soft"; self.bias = 0   # the ends of round strokes, in small stems
        self.arm = "beak"; self.beak = .20; self.beakLong = .15; self.lean = 12
        self.full = .56                   # how full rounds are
        self.ridge = 0                    # a line cut along the middle, as a part of the stroke
        self.eight = "spine"; self.apex = 10
        self.__dict__.update(k)

class Kit:
    def __init__(self, g, small=False):
        self.g = g; self.p = p = g.p.cut; self.small = small; self.C, self.X, self.A, self.D, self.o = g.C, g.X, g.p.A, g.p.D, g.o
        self.V, self.H = (p.v, p.h) if small else (p.V, p.H); self.lines = []; self.full = p.full; self.tw = p.drop * self.V
    def add(self, *shapes): [self.g.ink.append(s) for s in shapes]; return shapes[-1]
    def poly(self, *pts): return self.add(poly(list(pts)))
    def rect(self, x0, y0, x1, y1): return self.add(rect(x0, y0, x1, y1))

    def stroke(self, nodes, start=None, end=None, closed=False, full=None, ridge=True):
        """start, end: None cut across, "drop" the style's own end of a round stroke."""
        p = self.p; nodes = list(nodes); segs = bends(nodes, full or self.full, closed); w = [n[3] for n in nodes] + ([nodes[0][3]] if closed else []); ease = ["up" if b > a else "down" for a, b in zip(w, w[1:])]; caps = ["butt", "butt"]; bias = [0, 0]
        if start == "drop": caps[0] = p.cap; ease[0] = "out" if p.ease == "in" else p.ease; bias[0] = -p.bias
        if end == "drop": caps[1] = p.cap; ease[-1] = p.ease; bias[1] = p.bias
        self.add(ribbon(segs, w, caps, ease, closed, bias))
        if p.ridge and ridge:
            r = [max(p.ridge * (x - self.H * 1.35), 0) for x in w]
            if ridge == "tips": r[0] = r[-1] = 0
            elif not closed: r[0] = r[0] if start is None and nodes[0][0] == "p" else 0; r[-1] = r[-1] if end is None and nodes[-1][0] == "p" else 0
            i = 0
            while i < len(segs):           # one cut for each thick part, pointed where the stroke grows thin
                j = i + 1
                while j < len(segs) and r[j] > 4: j += 1
                if max(r[i:j + 1]) > 4: self.lines.append(ribbon(segs[i:j], [max(x, 1.6) for x in r[i:j + 1]]))
                i = j
    def ring(self, x0, y0, x1, y1, V=None, H=None, full=None, lean=0):
        V = V or self.V; H = H or self.H; x, y = (x0 + x1) / 2, (y0 + y1) / 2; o = self.o
        self.stroke([("t", x - lean, y1 + o, H), ("r", x1, y + lean, V), ("b", x + lean, y0 - o, H), ("l", x0, y - lean, V)], closed=True, full=full)
    def done(self):
        if not self.lines: return
        s = joined(self.g.ink)
        for l in self.lines: s = cutOut(s, l)
        self.g.ink = [s]; self.lines = []

    # A foot (up 1) or head (up -1) at the end of a stroke that is 2 h wide there
    # and moves by m to the side for each step up.
    def foot(self, x, y, h, up=1, l=1, r=1, m=0, k=1.0):
        p = self.p; L = p.L * k; l, r = l * L, r * L; t = p.tb + p.br; at = lambda dx, dy: (x + dx + m * up * dy, y + up * dy); P = Path(); n = P.getPen(); go = lambda dx, dy: (x + dx, y + up * dy)
        n.moveTo(go(-h - l, 0)); n.lineTo(go(h + r, 0))
        if r and p.br:
            n.lineTo(go(h + r, p.tt)); n.curveTo((x + h + r * p.c1, y + up * (p.tb + p.c1y * p.br)), at(h, p.tb + p.br * p.c2), at(h, t))
        elif r: n.lineTo(go(h + r, p.tt)); n.lineTo(at(h, p.tt))
        else: n.lineTo(at(h, t))
        if l and p.br:
            n.lineTo(at(-h, t)); n.curveTo(at(-h, p.tb + p.br * p.c2), (x - h - l * p.c1, y + up * (p.tb + p.c1y * p.br)), go(-h - l, p.tt))
        elif l: n.lineTo(at(-h, p.tt)); n.lineTo(go(-h - l, p.tt))
        else: n.lineTo(at(-h, t))
        n.closePath(); self.add(tidy(P))
        if p.ridge and h * 2 > self.H * 1.5:
            q = p.ridge * h * .8
            for s, e in ((-1, l), (1, r)):
                if e: a = at(0, h * 1.1); tip = go(s * (h + e * .55), 7); self.lines.append(poly([(a[0] - s * q * .2, a[1] + up * q * .9), tip, (a[0] - s * q * .2, a[1] - up * q * .5)]))
    def head(self, x, y, h, k=1.0):
        """The slanting head of a small letter's stem."""
        p = self.p
        if not p.flag: self.foot(x, y, h, -1, 1, 0, k=k); return
        L = p.L * k; f = p.flag; xl = x - h - L; P = Path(); n = P.getPen(); n.moveTo((x + h, y)); n.lineTo((xl, y - f)); n.lineTo((xl, y - f - p.tt)); n.curveTo((x - h - L * p.c1, y - f - p.tb - p.c1y * p.br), (x - h, y - f - p.tb - p.br * p.c2), (x - h, y - f - p.tb - p.br)); n.lineTo((x + h, y - f - p.tb - p.br)); n.closePath(); self.add(tidy(P))
        if p.ridge: q = p.ridge * h * 1.1; self.lines.append(poly([(x, y - f - h * 1.2 + q), (xl + L * .4, y - f - 7), (x, y - f - h * 1.2 - q)]))
    def stem(self, x, y0, y1, w=None, foot=(1, 1), head=(1, 1), flag=False, k=1.0):
        """An upright stem; x is its middle."""
        w = w or self.V; h = w / 2; top = y1 - (self.p.flag if flag else 0); q = self.p.bulge * h
        if q and top - y0 > 2 * w: m = (top - y0) / 3; P = Path(); n = P.getPen(); n.moveTo((x - h, y0)); n.curveTo((x - h - q, y0 + m), (x - h - q, top - m), (x - h, top)); n.lineTo((x + h, top)); n.curveTo((x + h + q, top - m), (x + h + q, y0 + m), (x + h, y0)); n.closePath(); self.add(tidy(P))
        else: self.rect(x - h, y0, x + h, top)
        if foot: self.foot(x, y0, h, 1, *foot, k=k)
        if flag: self.head(x, y1, h, k)
        elif head: self.foot(x, y1, h, -1, *head, k=k)
        if self.p.ridge and w > self.H * 1.5:
            q = self.p.ridge * w * .31; a = h * 1.1; b0 = y0 + (a if foot else 0); b1 = y1 - (a if (head or flag) else h * .7 if y1 == self.g.C and self.g.C - y0 > 500 and head is None and foot else 0) - (self.p.flag if flag else 0)
            self.lines.append(poly([(x - q, b0), (x, b0 - q * .4), (x + q, b0), (x + q, b1), (x, b1 + q * .4), (x - q, b1)]))
    def slant(self, xa, ya, xb, yb, w):
        """A slanting stroke cut level at both ends; xa, xb its middle, w measured level."""
        self.poly((xa - w / 2, ya), (xb - w / 2, yb), (xb + w / 2, yb), (xa + w / 2, ya))
        if self.p.ridge and w > self.H * 1.6: self.ridgeLine((xa, ya), (xb, yb), w)
    def leg(self, xa, ya, xb, yb, w, a, b):
        """A slanting stroke that sets off from the middle of the line a b."""
        s = (xb - xa) / (yb - ya); e = (b[0] - a[0]) / (b[1] - a[1]); up = ya + 400
        q = poly([(xa + s * (up - ya) - w / 2, up), (xb - w / 2, yb), (xb + w / 2, yb), (xa + s * (up - ya) + w / 2, up)])
        self.add(within(q, poly([(a[0] + e * -400, a[1] - 400), (a[0] + e * 1500, a[1] + 1500), (3000, a[1] + 1500), (3000, a[1] - 400)])))
        if self.p.ridge: self.ridgeLine((xa, ya), (xb, yb), w, (.55, .55))
    def ridgeLine(self, a, b, w, cut=(.55, .55)):
        q = self.p.ridge * w * .62; d = (b[0] - a[0], b[1] - a[1]); l = math.hypot(*d) or 1; d = (d[0] / l, d[1] / l)
        a = (a[0] + d[0] * w * cut[0], a[1] + d[1] * w * cut[0]); b = (b[0] - d[0] * w * cut[1], b[1] - d[1] * w * cut[1]); m = (-d[1] * q / 2, d[0] * q / 2); e = (d[0] * q * .8, d[1] * q * .8)
        if q > 3: self.lines.append(poly([(a[0] - e[0], a[1] - e[1]), (a[0] + m[0], a[1] + m[1]), (b[0] + m[0], b[1] + m[1]), (b[0] + e[0], b[1] + e[1]), (b[0] - m[0], b[1] - m[1]), (a[0] - m[0], a[1] - m[1])]))
        if q > 3: self.lines.append(ribbon([(lambda s, e: (s, tuple(s[k] + (e[k] - s[k]) / 3 for k in (0, 1)), tuple(s[k] + (e[k] - s[k]) * 2 / 3 for k in (0, 1)), e))((a[0] + d[0] * w * cut[0], a[1] + d[1] * w * cut[0]), (b[0] - d[0] * w * cut[1], b[1] - d[1] * w * cut[1]))], [q, q]))
    def vee(self, xl, xm, xr, yo, ya, wl, wr, flat=None):
        """Two slanting strokes that meet at (xm, ya); xl, xr their outer corners at yo; wl, wr measured level."""
        f = self.p.apex if flat is None else flat; al, ar = xm - f / 2, xm + f / 2; ml, mr = (al - xl) / (ya - yo), (ar - xr) / (ya - yo)
        # inner edges: x = xl + wl + ml t and x = xr - wr + mr t
        t = (xr - wr - xl - wl) / (ml - mr); ix, iy = xl + wl + ml * t, yo + t
        self.poly((xl, yo), (al, ya), (ar, ya), (xr, yo), (xr - wr, yo), (ix, iy), (xl + wl, yo))
        if self.p.ridge:
            meet = lambda w, x, m: (x + m * (iy - yo) * .98, yo + (iy - yo) * .98)
            for w, x, m, s in ((wl, xl + wl / 2, ml, 1), (wr, xr - wr / 2, mr, -1)):
                if w > self.H * 1.6: self.ridgeLine((x, yo), meet(w, x, m), w, (.55, -.25))
        return lambda y: (xl + ml * (y - yo), xr + mr * (y - yo)), ml, mr
    def arm(self, x0, x1, y, th=None, up=-1, beak=None, long=None, k=1.0):
        """A level stroke from x0 to its free end x1; y is its outer edge, `up` -1 when its beak hangs, 1 when it stands."""
        p = self.p; th = th or self.H; s = 1 if x1 > x0 else -1; d = (beak if beak is not None else p.beak) * self.g.C * k; b = (long or p.beakLong) * self.g.C * k; P = Path(); n = P.getPen()
        e = x1 - s * b * .5 if p.arm == "flare" else x1; self.rect(min(x0, e), min(y, y + up * th), max(x0, e), max(y, y + up * th))
        if p.arm == "slab": q = p.slabWide; self.rect(min(x1, x1 - s * q), min(y, y + up * d), max(x1, x1 - s * q), max(y, y + up * d)); return
        if p.arm == "flare":
            e = d * .16; i = d * .84; n.moveTo((x1 - s * b, y)); n.curveTo((x1 - s * b * .5, y), (x1 - s * b * .2, y - up * e * .3), (x1, y - up * e)); n.lineTo((x1 - s * p.lean, y + up * (th + i)))
            n.curveTo((x1 - s * b * .25, y + up * (th + i * .3)), (x1 - s * b * .5, y + up * th), (x1 - s * b, y + up * th)); n.closePath(); self.add(tidy(P)); return
        n.moveTo((x1, y)); n.lineTo((x1 + s * p.lean, y + up * d)); n.lineTo((x1 + s * (p.lean - p.tt * .8), y + up * d)); n.curveTo((x1 - s * b * .30, y + up * (th + (d - th) * .35)), (x1 - s * b * .55, y + up * th), (x1 - s * b, y + up * th)); n.lineTo((x1 - s * b, y)); n.closePath(); self.add(tidy(P))
        if p.ridge: self.lines.append(poly([(x1 - s * b * .7, y + up * th * .38), (x1 + s * (p.lean * .6 - 4), y + up * d * .82), (x1 - s * b * .5, y + up * th * .72)]))
    def bothBeaks(self, x0, x1, y, th, k=1.0, up=-1): m = (x0 + x1) / 2; self.arm(m, x1, y, th, up, k=k); self.arm(m, x0, y, th, up, k=k)


# ------------------------------------------------------------ capitals

def capital(g, c, K=None, C=None):
    """A capital C high; the small capitals are the same ones, less high."""
    K = K or Kit(g); p = K.p; C = C or g.C; z = C / g.C; w = p.w * (z ** .82); V, H, o = K.V, K.H, K.o; h = V / 2; t = H / 2; side = None
    N = H * p.thinStem if hasattr(p, "thinStem") else H * 1.15; hw = lambda s, dx: s * math.hypot(1, dx / C)
    if c == "A":
        W = 640 * w; outer, ml, mr = K.vee(0, W * .5 - V * .10, W, 0, C + o, hw(N, W / 2), hw(V, W / 2)); y = .27 * C; a, b = outer(y + H); K.rect(a + N * .5, y, b - V * .5, y + H)
        K.foot(hw(N, W / 2) / 2, 0, hw(N, W / 2) / 2, 1, m=ml); K.foot(W - hw(V, W / 2) / 2, 0, hw(V, W / 2) / 2, 1, m=mr); side = "dd"
    elif c in "BPR":
        W = {"B": 520, "P": 500, "R": 500}[c] * w; k = {"B": .535, "P": .43, "R": .47}[c] * C; K.stem(h, 0, C, foot=(1, 0) if c == "B" else (1, 1), head=(1, 0)); W1 = W * (.93 if c == "B" else 1)
        K.stroke([("p", h, C - t, H, 0), ("t", W1 * .52, C, H), ("r", W1, (C + k) / 2 + (0 if c != "B" else 4), V * (.92 if c == "B" else 1)), ("b", W1 * .52, k - t, H), ("p", h, k, H, 180)])
        if c == "B": K.stroke([("p", h, k, H, 0), ("t", W * .52, k + t, H), ("r", W, k / 2, V), ("b", W * .52, 0, H), ("p", h, t, H, 180)])
        if c == "R": a, b = W * .53, W * 1.06; q = hw(V, (b - a) * C / k); K.slant(a, k, b, 0, q); K.foot(b, 0, q / 2, 1, .35, 1, m=(a - b) / k)
        side = "so" if c != "R" else "sd"
    elif c in "CG":
        W = (590 if c == "C" else 620) * w; e = W * .95
        if p.arm == "beak" and not p.balls:
            K.stroke([("p", e - 14, C * .745, H * 1.1, 112), ("t", W * .55, C + o, H), ("l", 0, C / 2, V), ("b", W * .56, -o, H)] + ([("p", e, .235 * C, H, 62)] if c == "C" else [("r", W, .25 * C, V)]))
            b = .27 * C; q = H * .9; K.poly((e + 2, C + o * .4), (e + 2, C - b), (e - q * .75, C - b), (e - .125 * C, C - .055 * C), (e - .05 * C, C - .06 * C))
        else:
            K.stroke([("r", e, p.bend * C, K.tw * .95), ("t", W * .53, C + o, H), ("l", 0, C / 2, V), ("b", W * .54, -o, H)] + ([("r", e, (1 - p.bend) * C, K.tw * .95) if p.cap == "butt" else ("p", e + 6, .225 * C, H * .95, 58)] if c == "C" else [("r", W, .25 * C, V)]), start="drop", end="drop" if c == "C" and p.cap == "butt" else None)
        if c == "G":
            K.rect(W - V, .245 * C, W, .40 * C); K.foot(W - h, .40 * C, h, -1, 1, .7 if p.arm != "flare" else .4)
            if p.arm == "flare" or p.arm == "slab": K.rect(W * .60, .40 * C - H, W, .40 * C)
        side = "oo" if c == "C" else "os"
    elif c == "D":
        W = 620 * w; K.stem(h, 0, C, foot=(1, 0), head=(1, 0)); K.stroke([("p", h, C - t, H, 0), ("t", W * .42, C, H), ("r", W, C / 2, V), ("b", W * .42, 0, H), ("p", h, t, H, 180)], full=min(K.full + .03, .62)); side = "so"
    elif c in "EF":
        W = (510 if c == "E" else 480) * w; K.stem(h, 0, C, foot=(1, 0) if c == "E" else (1, 1), head=(1, 0)); K.arm(h, W, C); y = .50 * C if c == "E" else .47 * C
        if p.arm == "beak": q = W * .73; d = .105 * C; K.rect(h, y, q, y + H); K.poly((q, y + t - d), (q, y + t + d), (q - p.tt * .5, y + t + d), (q - .10 * C, y + H), (q - .10 * C, y), (q - p.tt * .5, y + t - d))
        elif p.arm == "slab": q = W * .76; K.rect(h, y, q, y + H); K.rect(q - p.slabWide, y + t - .13 * C, q, y + t + .13 * C)
        else: K.arm(h, W * .84, y + H, k=.8)
        if c == "E": K.arm(h, W * 1.04, 0, up=1, beak=p.beak * 1.12)
        side = "sd"
    elif c == "H": W = 660 * w; K.stem(h, 0, C); K.stem(W - h, 0, C); K.rect(h, .5 * C - t, W - h, .5 * C + t); side = "ss"
    elif c == "I": K.stem(h, 0, C); side = "ss"
    elif c == "J": W = 380 * w; K.stem(W - h, .26 * C, C, foot=None); K.stroke([("p", W - h, .26 * C + 1, V, 270), ("b", W * .42, -o, H), ("l", 0, .20 * C, K.tw)], end="drop"); side = "os"
    elif c == "K":
        W = 610 * w; K.stem(h, 0, C); a = W * .88; q = hw(N, W * .75); K.slant(V * .8, .30 * C, a, C, q); K.foot(a, C, q / 2, -1, m=(a - V * .8) / (.70 * C)); y = .30 * C + (W * .42 - V * .8) / (a - V * .8) * .70 * C
        b = W * .97; r = hw(V, (b - W * .42) * C / y); K.leg(W * .42, y, b - 0, 0, r, (V * .8, .30 * C), (a, C)); K.foot(b, 0, r / 2, 1, .6, 1, m=(W * .42 - b) / y); side = "sd"
    elif c == "L": W = 490 * w; K.stem(h, 0, C, foot=(1, 0)); K.arm(h, W, 0, up=1, beak=p.beak * 1.2); side = "sd"
    elif c == "M":
        W = 780 * w; K.stem(N / 2, 0, C, N, head=(1, 0)); K.stem(W - h, 0, C, head=(0, 1)); K.vee(0, W * .5 - h * .4, W, C, -o * .3, hw(V, W / 2), hw(N, W / 2) + V * .1, flat=p.apex + 6); side = "ss"
    elif c == "N":
        W = 660 * w; K.stem(N / 2, 0, C, N, head=(1, 0)); K.stem(W - N / 2, 0, C, N, foot=None); q = hw(V, W * .75) ; K.poly((0, C), (q * .92, C), (W, 0), (W - q * .5, 0), (W - q * .92, 0)) ; side = "ss"
        if p.ridge: K.ridgeLine((q * .5, C), (W - q * .46, 0), q, (.5, .6))
    elif c in "OQ":
        W = 660 * w; K.ring(0, 0, W, C)
        if c == "Q": K.stroke([("p", W * .46, .10 * C, H, -8), ("p", W * .74, -.05 * C, V * .72, -40), ("p", W * 1.06, -.13 * C, H * .5, 12)], full=.36)
        side = "oo"
    elif c == "S": W = 480 * w; ess(K, W, C); side = "oo"
    elif c == "T": W = 590 * w; K.stem(W / 2, 0, C, head=None); K.bothBeaks(0, W, C, H); side = "dd"
    elif c == "U": W = 640 * w; K.stem(h, .33 * C, C, foot=None); K.stem(W - N / 2, .33 * C, C, N, foot=None); K.stroke([("p", h, .33 * C + 1, V, 270), ("b", W * .51, -o, H * 1.1), ("p", W - N / 2, .33 * C + 1, N, 90)]); side = "ss"
    elif c == "V": W = 630 * w; a, b = hw(V, W / 2), hw(N, W / 2); _, ml, mr = K.vee(0, W * .5 + V * .10, W, C, -o, a, b); K.foot(a / 2, C, a / 2, -1, m=-ml * -1); K.foot(W - b / 2, C, b / 2, -1, m=mr); side = "dd"
    elif c == "W":
        W = 940 * w; a, b = hw(V, W / 4), hw(N, W / 4); e = W * .545; _, m1, m2 = K.vee(0, W * .275 + V * .08, e, C, -o, a, b); _, m3, m4 = K.vee(e - b, W * .735 + V * .10, W, C, -o, a, b); K.foot(a / 2, C, a / 2, -1, m=m1); K.foot(W - b / 2, C, b / 2, -1, m=m4)
        K.foot(e - b + a / 2, C, a / 2, -1, .7, .6, m=m3); side = "dd"
    elif c == "X":
        W = 610 * w; a, b = hw(V, W * .75), hw(N, W * .75); K.slant(a / 2, C, W - a / 2, 0, a); K.slant(b / 2 + W * .02, 0, W - b / 2 - W * .03, C, b); m = (W - a) / C; K.foot(a / 2, C, a / 2, -1, m=-m); K.foot(W - a / 2, 0, a / 2, 1, m=-m); m = (W * .95 - b) / C; K.foot(b / 2 + W * .02, 0, b / 2, 1, m=m); K.foot(W * .97 - b / 2, C, b / 2, -1, m=m); side = "dd"
    elif c == "Y":
        W = 600 * w; a, b = hw(V, W * .72), hw(N, W * .72); k = .40 * C; x = W * .5 + V * .04; K.stem(x, 0, k + 2, head=None)
        ma = (x - h - 0) / (k - C); K.poly((0, C), (a, C), (x + h, k + V * .15), (x + h, k), (x - h, k)); K.poly((W, C), (W - b, C), (x + h - b * 1.0, k + V * .45), (x, k), (x + h, k))
        K.foot(a / 2, C, a / 2, -1, m=ma); K.foot(W - b / 2, C, b / 2, -1, m=(x + h - W) / (k - C)); side = "dd"
        if p.ridge: K.ridgeLine((a / 2, C), (x, k), a, (.55, -.1))
    elif c == "Z": W = 540 * w; q = hw(V, W * .85); K.arm(W * .6, W * .02, C); K.arm(W * .4, W, 0, up=1, beak=p.beak * 1.1); K.rect(W * .3, C - H, W * .97, C); K.rect(0, 0, W * .7, H); K.slant(W * .97 - q / 2, C, q / 2, 0, q); side = "dd"
    K.done(); return side

def ess(K, W, C, digit=False):
    p = K.p; V, H, o = K.V, K.H, K.o; q = K.tw * (p.essDrop if p.cap == "round" else 1); V *= p.essV
    if p.arm == "beak" and not p.balls and (not K.small or p.smallCaps):
        K.stroke([("p", W * .88, C * .765, H * 1.05, 108), ("t", W * .49, C + o, H), ("l", 0, C * .745, V * .86), ("p", W * .49, C * .515, V * 1.02, -31), ("r", W, C * .255, V * .9), ("b", W * .50, -o, H), ("p", W * .085, C * .235, H * 1.05, 108)])
        for x, s, y in ((W * .92, 1, C), (W * .04, -1, 0)): u = -s; K.poly((x, y + s * o * .3), (x, y + u * .27 * C), (x - s * H * .7, y + u * .27 * C), (x - s * .12 * C, y + u * .06 * C), (x - s * .05 * C, y + u * .055 * C))
        return
    K.stroke([("r", W * .955, C * .735, q), ("t", W * .50, C + o, H), ("l", W * .02, C * .74, V * .88), ("p", W * .50, C * .51, V * 1.0, -30), ("r", W, C * .26, V * .92), ("b", W * .49, -o, H), ("l", 0, C * .255, q)], "drop", "drop")


# ------------------------------------------------------------ small letters

def small(g, c):
    p = g.p.cut
    if p.smallCaps: g2 = Kit(g, True); return capital(g, c.upper(), g2, g.X)
    K = Kit(g, True); X, A, D, o, V, H = K.X, K.A, K.D, K.o, K.V, K.H; w = p.sw; h = V / 2; t = H / 2; C = g.C; J = H * 1.05; tw = K.tw * p.smallDrop; inn = max(min(V * .36, V - H - 5), 2)      # inn: how deep in the stem a bow begins
    bowlL = lambda x0, W, y0=0: K.stroke([("t", x0 + (W - x0) * .54, X + o, J), ("r", W, X / 2, V), ("b", x0 + (W - x0) * .54, -o, J), ("l", x0, X / 2, H)], closed=True)
    bowlR = lambda x1: K.stroke([("t", x1 * .46, X + o, J), ("r", x1, X / 2, H), ("b", x1 * .46, -o, J), ("l", 0, X / 2, V)], closed=True)
    arch = lambda x0, x1: K.stroke([("l", x0 + inn, .56 * X, H), ("t", x0 + V + (x1 - V - x0 - V) * .56, X + o, J * 1.05), ("r", x1, .62 * X, V), ("p", x1 - h, 0, V, 270)])
    side = "ss"
    if c == "o": K.ring(0, 0, 510 * w, X); side = "oo"
    elif c == "b": W = 535 * w; K.stem(h, 0 if p.arm != "beak" else .10 * X, A, foot=None, flag=True); (K.rect(0, 0, V, .2 * X) if p.arm != "beak" else None); bowlL(inn, W); side = "so"
    elif c == "p": W = 535 * w; K.stem(h, D, X, flag=True); bowlL(inn, W); side = "so"
    elif c == "d": W = 535 * w; K.stem(W - h, 0, A, foot=(0, 1), flag=True); bowlR(W - inn); side = "os"
    elif c == "q": W = 535 * w; K.stem(W - h, D, X, head=(0, 0)); bowlR(W - inn); side = "os"
    elif c == "g":
        if p.g == "one": 
            W = 525 * w; bowlR(W - inn); K.rect(W - V, .1 * X, W, X); K.stroke([("p", W - h, .12 * X, V, 270), ("r", W, .02 * X, V), ("b", W * .46, D, H * 1.1)] + ([("p", W * .06, D + H * .55, H * p.level, 180)] if p.level else [("l", W * .03, D * .56, tw)]), end="drop"); side = "os"
        else:
            W = 500 * w; y0 = .345 * X; K.ring(W * .03, y0, W * .86, X, V * .86, J)
            K.stroke([("p", W * .30, y0 + .02 * X, H, 215), ("l", W * .07, .20 * X, H * 1.35), ("p", W * .48, .035 * X, V * .88, -5), ("r", W, -.155 * X, V * .74), ("b", W * .46, D, H * 1.05), ("l", -W * .03, -.215 * X, V * .62), ("p", W * .36, .015 * X, H, 28)])
            K.stroke([("p", W * .72, .86 * X, H, 38), ("p", W * .985, .955 * X, tw * .78, 0)], end="drop"); side = "oo"
    elif c == "a":
        W = 460 * w; r = W; K.stroke([("l", W * .05, .705 * X, tw), ("t", W * .47, X + o, J), ("r", r, .64 * X, V), ("p", r - h, .16 * X, V, 270)], "drop")
        if p.arm == "beak": K.stroke([("p", r - h, .17 * X, V, 270), ("b", r + V * .22, -o * .6, H * 1.15), ("p", r + V * .72, .10 * X, H * .8, 58)])
        else: K.stem(r - h, 0, .3 * X, foot=(0, 1), head=None)
        K.stroke([("p", r - h, .575 * X, H, 185), ("l", 0, .255 * X, V * .96), ("b", W * .38, -o, J), ("p", r - h * .9, .20 * X, H, 62)]); side = "od"
    elif c == "c": W = 440 * w; K.stroke([("r", W * .96, .715 * X, tw), ("t", W * .54, X + o, J), ("l", 0, X / 2, V), ("b", W * .57, -o, J)] + ([("p", W * .985, .205 * X, H * .85, 55)] if p.arm != "slab" else [("r", W * .97, .285 * X, tw)]), "drop", "drop" if p.arm == "slab" else None); side = "oo"
    elif c == "e":
        W = 480 * w; k = .50 * X; q = V * .78; K.rect(V * .5, k, W - q * .5, k + H); K.stroke([("p", W - q / 2, k, q, 90), ("r", W, .62 * X, q), ("t", W * .51, X + o, J), ("l", 0, .49 * X, V), ("b", W * .55, -o, J)] + ([("p", W * .985, .21 * X, H * .85, 55)] if p.arm == "beak" else [("p", W * .97, .235 * X, tw * .8, 62)]), None, "drop" if p.arm != "beak" else None); side = "oo"
    elif c == "f": x = 88 * w; K.stem(x + h, 0, .8 * X, head=None); K.stroke([("p", x + h, .5 * X, V, 90), ("l", x, A - .20 * C, V), ("t", x + V * .5 + 150 * w, A + o, J)] + ([("p", x + V + 160 * w, A + o - J / 2, H * p.level, 0)] if p.level else [("r", x + V + 185 * w, A - .115 * C, tw * .92)]), end="drop"); K.rect(0, X - H, x + V + 95 * w, X); side = "dd"
    elif c in "hn": W = 545 * w; K.stem(h, 0, A if c == "h" else X, flag=True); arch(0, W); K.foot(W - h, 0, h)
    elif c == "m": W = 850 * w; q = (W + V) / 2; K.stem(h, 0, X, flag=True, foot=(1, .7)); arch(0, q); arch(q - V, W); K.foot(q - h, 0, h, l=.7, r=.7); K.foot(W - h, 0, h, l=.7)
    elif c in "ij":
        r = V * p.dot / 2; y = X + (C - X) * p.dotUp
        if c == "i": K.stem(h, 0, X, flag=True)
        else: K.head(h, X, h); K.rect(0, 0, V, X - p.flag); K.stroke([("p", h, 2, V, 270), ("r", V, D * .15, V), ("b", V - 150 * w, D, J)] + ([("p", V - 245 * w, D + J * .5, H * p.level, 180)] if p.level else [("l", V - 250 * w, D * .55, tw * .9)]), end="drop")
        g.dotAt(h - (0 if p.arm != "beak" else V * .05), y, r * 2)
    elif c == "k": W = 510 * w; K.stem(h, 0, A, flag=True); a = W * .86; q = H * 1.35; K.slant(V * .8, .27 * X, a, X, q); K.foot(a, X, q / 2, -1, .8, .8, m=(a - V * .8) / (.73 * X)); y = .27 * X + (W * .42 - V * .8) / (a - V * .8) * .73 * X; r = V * 1.28; K.leg(W * .42, y, W * .95, 0, r, (V * .8, .27 * X), (a, X)); K.foot(W * .95, 0, r / 2, 1, .5, .9, m=(W * .42 - W * .95) / y); side = "sd"
    elif c == "l": K.stem(h, 0, A, flag=True)
    elif c == "r": W = V + 215 * w; K.stem(h, 0, X, flag=True); K.stroke([("l", inn, .55 * X, H), ("t", W * .74, X + o, J * 1.05), ("r", W, .79 * X, tw * .92)], end="drop"); side = "sd"
    elif c == "s": ess(K, 380 * w, X); side = "oo"
    elif c == "t":
        x = 70 * w; W = x + V + 165 * w; K.poly((x + V, X - H), (x + V, X + .20 * C), (x + V * .62, X + .20 * C), (x - 45 * w, X), (x - 45 * w, X - H)) if p.arm == "beak" else K.rect(x, .3 * X, x + V, X + .19 * C); K.rect(x, .3 * X, x + V, X); K.rect(x - 60 * w, X - H, W - 20 * w, X)
        K.stroke([("p", x + h, .4 * X, V, 270), ("l", x, .25 * X, V), ("b", x + V + 60 * w, -o, J)] + [("p", W + 8, .12 * X, H * .85, 52)], None, None); side = "dd"
    elif c == "u": W = 545 * w; K.head(h, X, h); K.rect(0, .4 * X, V, X - p.flag); K.stroke([("p", h, .42 * X, V, 270), ("l", 0, .36 * X, V), ("b", V + (W - 2 * V) * .44, -o, J * 1.05), ("r", W - inn, .44 * X, H)]); K.stem(W - h, 0, X, foot=(0, 1), flag=True)
    elif c in "vy":
        W = 510 * w; a, b = V * 1.13, H * 1.3; xm = W * .5 + V * .09; _, ml, mr = K.vee(0, xm, W, X, -o, a, b); K.foot(a / 2, X, a / 2, -1, .85, .85, m=ml); K.foot(W - b / 2, X, b / 2, -1, .85, .85, m=mr); side = "dd"
        if c == "y": e = .42 * D; x = W + mr * (e - X); s = math.degrees(math.atan2(-1, -mr)); K.poly((W, X), (W - b, X), (x - b, e), (x, e)); q = b * math.sin(math.radians(-s)); K.stroke([("p", x - b / 2 - mr * -14, e + 14, q, s), ("b", W * .19, D, H * 1.15)] + ([("p", W * .02, D + H * .575, H * p.level, 180)] if p.level else [("l", W * .00, D * .62, tw * .84)]), end="drop", full=.52)
    elif c == "w":
        W = 760 * w; a, b = V * 1.08, H * 1.25; e = W * .55; _, m1, m2 = K.vee(0, W * .28 + V * .06, e, X, -o, a, b); _, m3, m4 = K.vee(e - b, W * .74 + V * .08, W, X, -o, a, b); K.foot(a / 2, X, a / 2, -1, .85, .7, m=m1); K.foot(W - b / 2, X, b / 2, -1, .8, .8, m=m4); side = "dd"
    elif c == "x": W = 500 * w; a, b = V * 1.24, H * 1.45; m = (W - a) / X; K.slant(a / 2, X, W - a / 2, 0, a); K.slant(b / 2, 0, W - b / 2 - 6, X, b); K.foot(a / 2, X, a / 2, -1, .8, .8, m=-m); K.foot(W - a / 2, 0, a / 2, 1, .8, .8, m=-m); m = (W - b - 6) / X; K.foot(b / 2, 0, b / 2, 1, .8, .8, m=m); K.foot(W - b / 2 - 6, X, b / 2, -1, .8, .8, m=m); side = "dd"
    elif c == "z": W = 430 * w; q = V * 1.25; K.arm(W * .6, W * .02, X, k=.78); K.arm(W * .4, W, 0, up=1, k=.82); K.rect(W * .3, X - H, W * .98, X); K.rect(0, 0, W * .7, H); K.slant(W * .98 - q / 2, X, q / 2, 0, q); side = "dd"
    K.done(); return side


# ------------------------------------------------------------ digits

def digit(g, c):
    K = Kit(g); p = K.p; C, o, V, H = K.C, K.o, K.V, K.H; W = 500 * p.dw; h = V / 2; t = H / 2; tw = p.drop * V * p.digitDrop; J = H * 1.05; z = p.reach
    if c == "0": K.ring(0, 0, W, C)
    elif c == "1":
        x = W * .53; K.stem(x, 0, C, head=None, foot=(p.one, p.one)); p.flagOne(K, x, C, h, W)
    elif c == "2":
        b = p.base * C; K.stroke([("l", W * .03, (.695 - z) * C, tw), ("t", W * .49, C + o, J), ("r", W * .95, .715 * C, V), ("p", W * .54, .345 * C, V * .74, 226), ("p", H * .28, -.02 * C, H * 1.05, 236)], "drop", full=.50)
        g.ink = [within(joined(g.ink), rect(0, 0, 2000, 2000))]; K.poly((0, 0), (H * .2 + b * .8, b), (W * .8, b), (W * .8, 0)); K.arm(W * .5, W, 0, b, up=1, beak=p.beak * 1.05 if p.arm != "flare" else p.beak * .8, long=p.beakLong * .8)
        if p.ridge: K.ridgeLine((W * .36, b * .48), (W * .86, b * .48), b, (0, 0))
    elif c == "3":
        k = .53 * C; K.stroke([("l", W * .06, (.735 - z) * C, tw), ("t", W * .47, C + o, J), ("r", W * .91, .765 * C, V * .9), ("b", W * .44, k - t, H), ("p", W * .28, k, H, 180)], "drop"); K.stroke([("p", W * .28, k, H, 0), ("t", W * .46, k + t, H), ("r", W, .27 * C, V), ("b", W * .46, -o, J), ("l", 0, (.235 + z) * C, tw)], end="drop")
    elif c == "4":
        x = W * .66; k = p.k4 * C; b = H * p.bar4; s = (C - k - b) / (x - h * .3); d = H * p.thin4; K.poly((0, k), (0, k + b), (x - h * .3, C), (x + h, C), (x + h, k)); hole = poly([(x - h, k + b), (x - h, C - d * s * .9 + (0) - (h * .7) * s * 1.0), (0 + d * 1.0 + 0, k + b)]); g.cut(hole)
        K.rect(x - h, k, W * 1.0, k + b); K.stem(x, 0, k + 5, head=None, foot=(p.four, p.four))
        if p.ridge: K.ridgeLine((x, h * 1.1), (x, C), V, (0, .5))
    elif c == "5":
        a = W * .10; q = H * p.thin4; b = p.base5 * C; K.poly((a, C), (a + q, C), (a - W * .025 + q, .425 * C), (a - W * .025, .425 * C)); p.flagFive(K, a, W * .92, C, b)
        K.stroke([("p", a - W * .025 + q * p.five[0], p.five[1] * C, q * p.five[2], p.five[3]), ("t", W * .50, .635 * C, H * 1.15), ("r", W, .315 * C, V), ("b", W * .46, -o, J), ("l", 0, (.225 + z) * C, tw)], end="drop")
    elif c in "69":
        K.stroke([("r", W * .94, (.775 - z) * C, tw * .96), ("t", W * .57, C + o, J), ("l", 0, .41 * C, V), ("b", W * .50, -o, J), ("r", W, .305 * C, V * .96), ("t", W * .55, .615 * C, J), ("l", max(min(V * .42, V - H - 5), 2), .36 * C, H)], "drop")
    elif c == "7":
        b = p.base * C; K.rect(W * .1, C - b, W * .9, C); K.arm(W * .5, W * .02, C, b, beak=p.beak * 1.05 if p.arm != "flare" else p.beak * .8, long=p.beakLong * .8)
        if p.arm == "slab" or p.arm == "flare": q = V * 1.08; K.slant(W * .985 - q / 2, C, W * .38, 0, q); (K.foot(W * .38, 0, q / 2, 1, .8, .8, m=(W * .605 - q / 2) / C) if p.arm == "flare" else None)
        else: K.rect(W * .5, C - b, W * .97, C); K.stroke([("p", W * .97 - H * .56, C - b * .7, H * 1.1, 243), ("p", W * .52, .30 * C, V * .92, 252), ("p", W * .44, 0, V * 1.14, 270)], full=.36, ridge="tips")
    elif c == "8":
        if p.eight == "spine": K.stroke([("t", W * .51, C + o, H), ("l", W * .07, .755 * C, V * .84), ("p", W * .50, .53 * C, V * 1.0, -33), ("r", W, .255 * C, V * .90), ("b", W * .5, -o, H)]); K.stroke([("b", W * .5, -o, H), ("l", 0, .245 * C, V * .74), ("p", W * .50, .535 * C, H * 1.2, 36), ("r", W * .93, .77 * C, V * .68), ("t", W * .51, C + o, H)])
        else: k = .535 * C; e = J * .5; K.ring(W * .06, k - e + o, W * .94, C, V * .92, J); K.ring(0, 0, W, k + e - o, V, J)
    K.done()
    if c == "9": s = g.shape(); g.ink = [turned(s, -1, 0, 0, -1, W, C)]; g.cuts = []


def flagPlain(K, x, C, h, W, low=.13, thick=.09):
    """A 1 whose flag falls to the left from the stem's top."""
    K.poly((x + h, C), (x + h * .2, C), (W * .06, C - low * C), (W * .06, C - (low + thick) * C), (x - h, C - (low + thick) * C * .82), (x, C - .3 * C))

def flagSlab(K, x, C, h, W, **k): K.rect(W * .10, C - K.p.tt, x, C)
def fiveSlab(K, a, b, C, t): K.arm(a, b, C, t, beak=.205)

# ------------------------------------------------------------ signs

def sign(g, c):
    K = Kit(g); p = K.p; C, o, V, H, X = K.C, K.o, K.V, K.H, K.X; d = V * p.dot * 1.02; h = V / 2; dot = lambda x, y: g.dotAt(x, y, d)
    def comma(x, y): dot(x, y); K.stroke([("p", x + d * .28, y + d * .05, d * .42, 275), ("p", x - d * .30, y - d * 1.15, H * .4, 225)], full=.4)
    if c == ".": dot(0, d / 2 - o * .3); return "ss"
    if c == ":": dot(0, d / 2 + .10 * C); dot(0, d / 2 + .10 * C + .40 * C); return "ss"
    if c in ",;": comma(0, d / 2); (dot(0, X - d / 2) if c == ";" else None); return "ss"
    if c in "'’": comma(0, C - d / 2) if c == "’" else K.stroke([("p", 0, C, d * .95, 270), ("p", 0, C - .27 * C, H * .5, 270)]); return "ss"
    if c in "\"”": [(comma(x, C - d / 2) if c == "”" else K.stroke([("p", x, C, d * .9, 270), ("p", x, C - .27 * C, H * .5, 270)])) for x in (0, d * 1.5)]; return "ss"
    if c in "‘“": [g.ink.append(turned(self_, -1, 0, 0, -1, 2 * d + x, 2 * C - d * 1.15)) for x in ((0,) if c == "‘" else (0, d * 1.5)) for self_ in [quote(g, d, C)]]; return "ss"
    if c == "„": [comma(x, d / 2) for x in (0, d * 1.5)]; return "ss"
    if c == "!": dot(0, d / 2 - o * .3); K.stroke([("p", 0, C, V * 1.1, 270), ("p", 0, .27 * C, max(H * .8, V * .38), 270)]); return "ss"
    if c == "?": W = 400 * p.dw; dot(W * .46, d / 2 - o * .3); K.stroke([("l", 0, .745 * C, p.drop * V * .92), ("t", W * .47, C + o, H), ("r", W, .755 * C, V), ("p", W * .60, .50 * C, V * .62, 222), ("p", W * .46, .27 * C, max(H, V * .36), 270)], "drop"); return "oo"
    if c in "()": s = 1 if c == "(" else -1; K.stroke([("p", s * .17 * C, 1.04 * C, H * .7, 270 - s * 38), ("l" if s > 0 else "r", 0, .455 * C, V * .82), ("p", s * .17 * C, -.13 * C, H * .7, 270 + s * 38)]); return "oo"
    b = max(H, V * p.dash)
    if c in "-\u00ad–—": l = {"–": .52, "—": .95}.get(c, .30) * C; y = .33 * C; K.stroke([("p", 0, y, b, 0), ("p", l, y, b, 0)]) if p.arm != "flare" else K.stroke([("p", 0, y, b * 1.35, 0), ("p", l / 2, y, b * .85, 0), ("p", l, y, b * 1.35, 0)]); return "oo"
    if c == "+": q = .52 * C; K.rect(0, .37 * C - b / 2, q, .37 * C + b / 2); K.rect(q / 2 - b / 2, .37 * C - q / 2, q / 2 + b / 2, .37 * C + q / 2); return "oo"
    if c == "=": [K.rect(0, y * C - b / 2, .52 * C, y * C + b / 2) for y in (.26, .50)]; return "oo"
    if c == "/": q = max(H * 1.3, V * .55); K.slant(q / 2, -.08 * C, .42 * C, 1.04 * C, q); return "dd"
    if c == "%":
        W = 640 * p.dw; a, e = V * .62, max(H * .8, 34); K.ring(0, .46 * C, W * .43, C, a, e); K.ring(W * .57, 0, W, .54 * C, a, e); q = max(H, 44); K.slant(W * .20, -.02 * C, W * .80, 1.02 * C, q); return "oo"
    if c == "°": r = .30 * C; r += 14 if p.lift else 0; K.ring(0, C - r, r, C, min(max(V * .42, 66), 70), min(max(H * .85, 46), 64)); return "oo"
    if c == "&":
        W = 640 * p.w; V = V * p.ampV
        K.stroke([("p", W * .985, .03 * C, V * .92, 141), ("p", W * .42, .56 * C, V * .92, 128), ("l", W * .16, .80 * C, V * .72), ("t", W * .40, C + o, H), ("r", W * .64, .82 * C, V * .6), ("p", W * .36, .52 * C, H * 1.1, 214), ("l", 0, .225 * C, V * .98), ("b", W * .36, -o, H * 1.1), ("p", W * .80, .30 * C, H * 1.05, 62), ("p", W * .90, .50 * C, H * 1.05, 70)], full=.46)
        g.ink = [within(joined(g.ink), rect(-200, -o - 5, W * 1.2, 2 * C))]; q = max(p.L * .8, 40); K.rect(W * .90 - q, .50 * C - max(p.tt, 30) * .5, W * .90 + q, .50 * C + max(p.tt, 30) * .5); return "od"
    raise KeyError(c)

def thinner(g, c):
    """The signs with many strokes in a small room, drawn with a finer pen."""
    g.wide = max(g.wide * .56, 64); g.high = max(g.high * .72, 46 if not g.p.cut.lift else 64); g.T, g.B, g.Tx = g.C - g.high / 2, g.high / 2, g.X - g.high / 2
    if c == "*":
        K = Kit(g); e = 64 if g.p.cut.lift else 44; y = .80 * g.C; [K.stroke([("p", 0, y, e, a), ("p", 148 * math.cos(math.radians(a)), y + 148 * math.sin(math.radians(a)), e * 1.55, a)], ridge=False) for a in (90, 162, 234, 306, 18)]; return "oo"
    return bones.sign(g, c)

def quote(g, d, C):
    k = Drawing(g.p); k.dotAt(d, C - d / 2, d); K = Kit(k); K.stroke([("p", d + d * .28, C - d / 2 + d * .05, d * .42, 275), ("p", d - d * .30, C - d / 2 - d * 1.15, K.H * .4, 225)], full=.4); return k.shape()

# ------------------------------------------------------------ accents

def mark(g, name, big):
    p = g.p.cut; K = Kit(g, not big); V, H = K.V, K.H; a = max(V * .74, H * 1.1); b = max(H * .9, 34); d = V * (.92 if p.cap == "round" else .86); u = 96 * p.sw; hi = 158 if not big else 150; st = lambda *n, **k: K.stroke(n, ridge=False, **k)
    if name == "acute": st(("p", -u * .42, 6, b, 52), ("p", u * .52, hi, a, 52))
    elif name == "grave": st(("p", u * .42, 6, b, 128), ("p", -u * .52, hi, a, 128))
    elif name in ("circumflex", "caron"):
        e = max(a * .66, 58); K.vee(-u * 1.32, 0, u * 1.32, 4, hi, e * 1.25, e * 1.25, flat=e * .5); g.ink = g.ink if name == "circumflex" else [turned(joined(g.ink), 1, 0, 0, -1, 0, hi + 4)]; K.lines = []
    elif name == "tilde": st(("p", -u * 1.2, hi * .22, b * .8, 65), ("t", -u * .58, hi * .86, a * .78), ("b", u * .58, hi * .18, a * .78), ("p", u * 1.2, hi * .82, b * .8, 65), full=.5)
    elif name == "diaeresis": e = max(u * .98, d * .5 + 40); g.dotAt(-e, d * .62, d); g.dotAt(e, d * .62, d)
    elif name == "dot": g.dotAt(0, d * .62, d * 1.08)
    elif name == "macron": q = max(H, V * .5); K.rect(-u * 1.15, 28, u * 1.15, 28 + q)
    elif name == "breve": st(("p", -u * 1.12, hi, b, 278), ("b", 0, 2, a * .86), ("p", u * 1.12, hi, b, 82))
    elif name == "ring": q = 68 if p.lift else min(max(H, 40), 52); g.add(g.stroked(oval(0, hi * .54, 36 + q / 2, 34 + q / 2), q))
    elif name == "double acute": [st(("p", x - u * .28, 6, b, 60), ("p", x + u * .34, hi, a * .9, 60)) for x in (-u * .62, u * .62)]
    elif name == "cedilla": st(("p", 0, 14, b, 262), ("p", -u * .10, -50, b, 268), ("r", u * .74, -122, a * .8), ("p", -u * .55, -182, b * .9, 190), full=.6)
    elif name == "comma": d *= .82; y = -d / 2 - 46; g.dotAt(0, y, d); st(("p", d * .28, y + 3, d * .42, 275), ("p", -d * .32, y - d * 1.05, min(b, 60) * .5, 225), full=.4)
    elif name == "ogonek": st(("p", u * .15, 12, b, 220), ("l", -u * .55, -98, a * .75), ("p", u * .55, -168, b * .8, 15), full=.55)
    if p.lift and name not in ("cedilla", "comma", "ogonek"): g.ink = [turned(joined(g.ink), 1, 0, 0, 1, 0, p.lift)]

# The few letters that are two in one.
def twos(style):
    """{character: (shape, sides)}"""
    p = style.cut; out = {}
    def shape(f): g = Drawing(style); f(g); return g.shape()
    def put(c, a, b, x, sides): out[c] = (plus(a, turned(b, 1, 0, 0, 1, x, 0)), sides)
    small_ = p.smallCaps; low = lambda c: shape(lambda g: small(g, c)); cap = lambda c: shape(lambda g: capital(g, c))
    def ae(g, K, C, w):               # a slanting thin stroke into an E
        V, H = K.V, K.H; W = 470 * w; x = W * .80; h = V / 2; N = H * 1.3; K.stem(x + h, 0, C, foot=None, head=None); K.poly((0, 0), (N, 0), (x + 2, C - H * 1.6), (x + V * .6, C - H), (x + V * .6, C), (x - 12, C)); K.foot(N / 2, 0, N / 2, m=(x - 12) / C)
        e = x + W * .98; K.arm(x + h, e, C, k=C / g.C); K.arm(x + h, e + 14, 0, up=1, k=C / g.C); K.rect(x + h, .5 * C, x + W * .68, .5 * C + H); y = .27 * C; K.rect(y / C * x + N * .5, y, x + h, y + H); K.done()
    def oe(g, K, C, w):
        V, H, o = K.V, K.H, K.o; W = 500 * w; h = V / 2; x = W * .86; K.stroke([("p", x + h, C - H / 2, H, 180), ("t", W * .58, C, H), ("l", 0, C / 2, V), ("b", W * .58, 0, H), ("p", x + h, H / 2, H, 0)], full=min(K.full + .02, .62)); K.stem(x + h, 0, C, foot=None, head=None)
        e = x + V + W * .62; K.arm(x + h, e, C, k=C / g.C); K.arm(x + h, e + 14, 0, up=1, k=C / g.C); K.rect(x + h, .5 * C - H / 2, x + V + W * .38, .5 * C + H / 2); K.done()
    if small_: out["đ"] = (shape(lambda g: (capital(g, "D", Kit(g, True), g.X), g.ink.append(rect(-62, g.X / 2 - p.h / 2, p.v * 1.75, g.X / 2 + p.h / 2)))), "so")
    else:                                 # a g keeps its comma above, turned over
        def over(g): small(g, "g"); k = Drawing(style); mark(k, "comma", False); m = turned(k.shape(), -1, 0, 0, -1); b = m.bounds; g.ink.append(turned(m, 1, 0, 0, 1, 235 * p.sw, g.X + 40 + p.lift - b[1]))
        out["ģ"] = (shape(over), "os")
    out["Æ"] = (shape(lambda g: ae(g, Kit(g), g.C, p.w)), "dd"); out["Œ"] = (shape(lambda g: oe(g, Kit(g), g.C, p.w)), "od")
    if small_:
        z = style.X / style.C; out["æ"] = (shape(lambda g: ae(g, Kit(g, True), g.X, p.w * z ** .82)), "dd"); out["œ"] = (shape(lambda g: oe(g, Kit(g, True), g.X, p.w * z ** .82)), "od")
        s = low("s"); q = s.bounds[2] - s.bounds[0]; put("ß", s, s, q + 60, "oo")
    else:
        def bowlA(g):
            K = Kit(g, True); X, o, V, H = K.X, K.o, K.V, K.H; W = 450 * p.sw; r = W; h = V / 2; J = H * 1.05
            K.stroke([("l", W * .05, .705 * X, K.tw), ("t", W * .47, X + o, J), ("r", r, .64 * X, V), ("p", r - h, .2 * X, V, 270)], "drop"); K.stroke([("p", r - h, .575 * X, H, 185), ("l", 0, .255 * X, V * .96), ("b", W * .42, -o, J), ("p", r - h, .24 * X, H, 62)]); K.done()
        e = low("e"); put("æ", shape(bowlA), e, 450 * p.sw - style.cut.v, "oo"); put("œ", low("o"), e, 510 * p.sw - style.cut.v, "oo")
        def eszett(g):
            K = Kit(g, True); X, A, o, V, H, J = K.X, K.A, K.o, K.V, K.H, K.H * 1.1; w = p.sw; W = 560 * w; h = V / 2; K.stem(h, 0, .5 * X, head=None, foot=(1, .4)); K.stroke([("p", h, .3 * X, V, 90), ("l", 0, A * .72, V), ("t", W * .47, A + o, J), ("r", W * .88, A * .80, V * .85), ("p", W * .60, A * .58, H * 1.2, 235), ("p", W * .72, X * .50, V * .95, -42), ("r", W, X * .26, V * .92), ("b", W * .66, -o, J), ("l", W * .40, X * .2, K.tw * .8)], end="drop", full=.52); K.done()
        out["ß"] = (shape(eszett), "so")
    return out

# ------------------------------------------------------------ symbols
# One class for each style's hand; they share how a symbol is put together.
# Lengths in squares of 24, down and to the right.

FAN = lambda a, b, n: [a + (b - a) * i / n for i in range(n + 1)]

class Hand(Shapes):
    wave = (4.5, 7.9, 11.3); waveWide = (2.3, 2.5, 2.6); waveSpan = (50, 48, 46); waveAt = 10.9; ends = "butt"; centre = 6.7
    def __init__(self, g): super().__init__(g); self.cutTop = 0
    # strokes of changing thickness
    def rib(self, *nodes, **k): return ribbon(bends([(n[0], *self.g.place(n[1], n[2]), n[3] * self.u, *n[4:]) for n in nodes], k.pop("full", .5523), k.get("closed", False)), [n[3] * self.u for n in nodes] + ([nodes[0][3] * self.u] if k.get("closed") else []), k.get("caps", (self.ends, self.ends)), k.get("ease"), k.get("closed", False))
    def arc(self, x, y, r, a0, a1, wide, caps=None, ease=None):
        """Part of a circle, as thick as `wide` says at even steps."""
        n = len(wide) - 1; parts = 1 if abs(a1 - a0) / n <= 60 else 2; segs = []; w = []
        if parts == 2: wide = [v for i in range(n) for v in (wide[i], (wide[i] + wide[i + 1]) / 2)] + [wide[-1]]; n *= 2
        for i in range(n):
            p = [q for q in self.g.bow(x, y, r, a0 + (a1 - a0) * i / n, a0 + (a1 - a0) * (i + 1) / n).segments]; at = p[0][1][0]; pts = [q for v, q in p[1:] if v == "curveTo"]
            if len(pts) == 1: segs.append((at, *pts[0]))
            else:                                  # two bends in one step: the middle keeps its own thickness
                segs.append((at, *pts[0])); segs.append((pts[0][2], *pts[1]))
            w += [wide[i]] + ([(wide[i] + wide[i + 1]) / 2] if len(pts) == 2 else [])
        return ribbon(segs, [v * self.u for v in w + [wide[-1]]], caps or (self.ends, self.ends), ease)
    def bar(self, a, b, wide, caps=None, ease=None):
        """A straight stroke from a to b."""
        n = len(wide) - 1; P = [self.g.place(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n) for i in range(n + 1)]
        segs = [(p, tuple(p[k] + (q[k] - p[k]) / 3 for k in (0, 1)), tuple(p[k] + (q[k] - p[k]) * 2 / 3 for k in (0, 1)), q) for p, q in zip(P, P[1:])]
        return ribbon(segs, [v * self.u for v in wide], caps or (self.ends, self.ends), ease)
    def take(self, path):
        """Cuts a shape out of all that is drawn so far."""
        g = self.g; g.ink = [cutOut(joined(g.ink), path)] if g.ink else []; g.dim = [cutOut(joined(g.dim), path)] if g.dim else []
    def between(self, shape, y0, y1): return within(shape, rect(-500, self.g.place(0, y1)[1], 1500, self.g.place(0, y0)[1]))
    def curve(self, *ops): return tidy(self.g.path(*ops, mode=("round", .5523)))
    def flat(self, *pts): return poly(self.at(*pts))
    def off(self): self.slashed(self.bar((3.4, 3.4), (20.6, 20.6), [2.6, 2.6]))
    def slash(self): self.off()
    def slashed(self, line):
        self.take(self.g.stroked(self.g.path("M", 2.6, 2.6, "L", 21.4, 21.4), (self.offWide + 2 * self.gap) * self.u, None, "square")); self.lit(line)
    offWide = 2.6
    # the common symbols
    def bands(self, n): raise NotImplementedError
    def volume(self, n):
        c = self.cone()
        if n == 0: b = c.bounds; self.lit(turned(c, 1.1, 0, 0, 1.1, 500 - 1.1 * (b[0] + b[2]) / 2 + 30, -.1 * MIDDLE)); self.off(); return
        self.lit(c)
        for i in range(3): self.lit(self.waveShape(i), n > i)
    def waveShape(self, i): e = self.waveSpan[i]; return self.arc(self.waveAt, 12, self.wave[i], -e, e, self.waveForm(self.waveWide[i]))
    def level(self, body, n, nub):
        """The body filled up to n tenths from the left; the rest is faint."""
        a, _, b, _ = body.bounds; x = a + (b - a) * n / 10; left = rect(-300, -500, x, 1500)
        if n: self.lit(within(body, left) if n < 10 else body)
        if n < 10: self.lit(minus(body, left) if n else body, False)
        self.lit(nub, n >= 10)
    def bolt(self, x, y, k): return self.flat(*[(x + (a - 12) * k, y + (b - 12) * k) for a, b in signsOf.BOLT])
    def battery(self, n, charging=False, none=False):
        body, nub, (x, y, k) = self.cell(); self.level(body, n, nub)
        if charging: self.spark(self.bolt(x, y, k))
        if none: self.take(joined([self.g.stroked(self.g.path("M", x - s * 2.8, y - 2.8, "L", x + s * 2.8, y + 2.8), 2.0 * self.u, None, self.ends) for s in (1, -1)]))
    def spark(self, b, r=.3): self.take(grown(b, self.gap * .86 * self.u)); self.lit(soft(b, r * self.u) if r else b)
    def arrow(self, d):
        up = joined(self.chevron()); k = {"up": 0, "right": 1, "down": 2, "left": 3}[d]
        for _ in range(k): up = turned(up, 0, -1, 1, 0, 500 - MIDDLE, MIDDLE + 500)
        self.lit(tidy(up))
    def bellOn(self):
        d = self.badge(); self.take(grown(d, self.gap * self.u)); self.lit(d)
    def badge(self): return self.disc(19.0, 5.0, 3.7)
    def sun(self, x, y, k): [self.lit(s) for s in self.rays(x, y, k)]
    def night(self): self.lit(self.moonShape())
    def moon(self): self.lit(self.moonShape())
    def tree(self, boxes, lines): [self.lit(s) for s in (joined(boxes + lines),)]

    def draw(self, n):
        base, _, k = n.rpartition("-")
        if base == "wifi" and k.isdigit(): [self.lit(s, min(int(k), 3) > i) for i, s in enumerate(self.bands())]
        elif n == "wifi-off": [self.lit(s) for s in self.bands()]; self.off()
        elif base == "mobile": [self.lit(self.column(i), int(k) > i) for i in range(4)]
        elif base == "volume": self.volume(int(k))
        elif base in ("battery", "charging") and k.isdigit(): self.battery(int(k), base == "charging")
        elif n == "battery-none": self.battery(0, none=True)
        elif n.startswith("bluetooth"):
            self.lit(self.rune())
            if n.endswith("on"): [self.lit(s) for s in self.pips()]
            if n.endswith("off"): self.off()
        elif n.startswith("bell"):
            [self.lit(s) for s in self.bell()]
            if n.endswith("on"): self.bellOn()
            if n.endswith("off"): self.off()
        elif n in ("up", "down", "left", "right"): self.arrow(n)
        elif n.startswith("wired") or n.startswith("mic"):
            [self.lit(s) for s in (self.wired() if n[0] == "w" else self.mic())]
            if n.endswith("off"): self.off()
        elif n == "clipboard": self.clipboard()
        elif n in ("brightness", "sun"): self.sun(12, 12, 1.0)
        elif n == "night": self.night()
        elif n == "moon": self.moon()
        else: return False
        return True


class Fine(Hand):
    """Editorial: crescents with pointed ends, thick and thin strokes."""
    offWide = 2.4; tip = .35
    wave = (4.3, 7.6, 11.0); waveWide = (2.5, 2.8, 3.0); waveSpan = (66, 60, 55)
    def waveForm(self, w): return [self.tip, w, self.tip]
    def off(self): self.slashed(self.bar((2.4, 2.4), (21.6, 21.6), [.5, 2.6, .5]))
    def horn(self, x, y, r, a0, a1, w):
        """A crescent on a circle: w thick in the middle, its ends pointed. Two circles through the same two points."""
        m = math.radians((a0 + a1) / 2); h = math.radians((a1 - a0) / 2); chord = r * math.sin(h); foot = r * math.cos(h); P = Path(); n = P.getPen()
        def side(q, back):                 # the circle through both ends and the point q away from the middle
            s = q - foot; R = (chord * chord + s * s) / (2 * s); c = q - R; e = math.atan2(chord, foot - c); N = 4; k = 4 / 3 * math.tan(e * 2 / N / 4); out = []
            for i in range(N):
                u, v = -e + 2 * e * i / N, -e + 2 * e * (i + 1) / N; at = lambda t, d=0: (c + R * (math.cos(t) - d * math.sin(t)), R * (math.sin(t) + d * math.cos(t))); out.append((at(u), at(u, k), at(v, -k), at(v)))
            return [tuple(reversed(b)) for b in reversed(out)] if back else out
        put = lambda p: self.g.place(x + p[0] * math.cos(m) - p[1] * math.sin(m), y - (p[0] * math.sin(m) + p[1] * math.cos(m)))
        low = max(r - w / 2, foot + .12); A, B = side(low + w, False), side(low, True); n.moveTo(put(A[0][0])); [n.curveTo(*[put(p) for p in b[1:]]) for b in A + B]; n.closePath(); return tidy(P)
    def waveShape(self, i): e = self.waveSpan[i]; return self.horn(self.waveAt, 12, self.wave[i], -e, e, self.waveWide[i])
    def pen_(self, *ops, wide=None, cap=None, mode=("round", .5523)):
        w = (wide or self.pen) * self.u; p = self.g.path(*ops, mode=mode)
        return self.g.stroked(p, w, None, "butt", "miter") if w < 1.95 * self.u else self.g.stroked(p, w * 1.2, w * .64, "butt", "miter", 0)
    def bow(self, x, y, r, a0, a1, wide=None, cap=None): w = wide or self.pen; return self.arc(x, y, r, a0, a1, [.6, w * 1.15, w * 1.2, w * 1.15, .6]) if abs(a1 - a0) > 200 else self.horn(x, y, r, a0, a1, w * 1.2)
    def box(self, x0, y0, x1, y1, r): return super().box(x0, y0, x1, y1, min(r, 1.0))
    def bands(self): return [self.disc(12, 19.0, 2.4), self.horn(12, 19.6, 8.3, 30, 150, 4.3), self.horn(12, 19.6, 14.2, 35, 145, 5.0)]
    def column(self, i): x = 1.6 + i * 5.55; h = (5.6, 9.8, 14.0, 18.2)[i]; return joined([self.flat((x, 21), (x, 21 - h + 1.5), (x + 4.0, 21 - h), (x + 4.0, 21)), self.flat((x - .7, 21), (x - .7, 20.3), (x + 4.7, 20.3), (x + 4.7, 21))])
    def cone(self): return self.curve("M", 1.4, 8.7, "L", 4.6, 8.7, "C", 7.8, 8.7, 10.2, 6.2, 11.6, 2.8, "L", 11.6, 21.2, "C", 10.2, 17.8, 7.8, 15.3, 4.6, 15.3, "L", 1.4, 15.3, "Z")
    def cell(self): return self.curve("M", 1.0, 6.6, "C", 6.5, 5.0, 14.3, 5.0, 19.8, 6.6, "L", 19.8, 17.4, "C", 14.3, 19.0, 6.5, 19.0, 1.0, 17.4, "Z"), self.horn(15.0, 12, 7.3, -46, 46, 2.2), (10.4, 12, .80)
    def rune(self): return self.between(self.g.stroked(self.g.path("M", 6.3, 7.0, "L", 17.6, 16.5, "L", 12.0, 21.6, "L", 12.0, 2.4, "L", 17.6, 7.5, "L", 6.3, 17.0), 3.3 * self.u, 1.5 * self.u, "butt", "miter", 45), 1.0, 23.0)
    def pips(self): return [self.horn(12, 12, 9.9, a - 20, a + 20, 2.2) for a in (0, 180)]
    def chevron(self): return [self.flat((2.8, 17.0), (11.2, 6.6), (12.8, 6.6), (21.4, 17.0), (15.4, 17.0), (10.13, 10.65), (5.0, 17.0))]
    def bell(self): return [joined([self.disc(12, 2.7, 1.5), self.curve("M", 12, 2.6, "C", 8.2, 2.6, 6.2, 5.2, 6.0, 9.2, "C", 5.8, 13.4, 5.0, 15.8, 1.8, 18.2, "L", 22.2, 18.2, "C", 19.0, 15.8, 18.2, 13.4, 18.0, 9.2, "C", 17.8, 5.2, 15.8, 2.6, 12, 2.6, "Z")]), self.curve("M", 7.6, 19.5, "L", 16.4, 19.5, "C", 15.0, 23.8, 9.0, 23.8, 7.6, 19.5, "Z")]
    def wired(self): return [joined([self.box(7.6, 2.0, 16.4, 9.2, .5), self.box(1.4, 14.8, 10.2, 22.0, .5), self.box(13.8, 14.8, 22.6, 22.0, .5), self.flat((11.35, 9), (12.65, 9), (12.65, 12.6), (11.35, 12.6)), self.flat((5.15, 11.35), (18.85, 11.35), (18.85, 15), (17.55, 15), (17.55, 12.65), (6.45, 12.65), (6.45, 15), (5.15, 15))])]
    def mic(self): return [Shapes.box(self, 8.1, 1.2, 15.9, 14.0, 3.9), joined([self.horn(12, 10.4, 8.0, 183, 357, 3.4), self.flat((11.2, 18), (12.8, 18), (12.8, 22), (11.2, 22)), self.curve("M", 6.6, 22.6, "C", 9.4, 22.2, 11.2, 21.6, 11.2, 20, "L", 12.8, 20, "C", 12.8, 21.6, 14.6, 22.2, 17.4, 22.6, "Z")])]
    def clipboard(self):
        clip = self.curve("M", 6.0, 6.6, "C", 8.8, 5.6, 8.2, 1.2, 12, 1.2, "C", 15.8, 1.2, 15.2, 5.6, 18.0, 6.6, "Z"); self.lit(self.apart(self.box(3.6, 3.8, 20.4, 22.6, .8), clip)); self.lit(clip); self.take(joined([self.flat((7.4, 10.6), (16.6, 10.6), (16.6, 13.0), (7.4, 13.0)), self.flat((7.4, 15.2), (16.6, 15.2), (16.6, 16.3), (7.4, 16.3)), self.flat((7.4, 18.2), (13.4, 18.2), (13.4, 19.3), (7.4, 19.3))]))
    def rays(self, x, y, k):
        r = lambda a, r0, r1, w: self.bar(*[(x + q * k * math.cos(math.radians(a)), y + q * k * math.sin(math.radians(a))) for q in (r0, r1)], [w * .30 * k, w * k, .3 * k], ease=["soft", "in"])
        return [self.disc(x, y, 4.7 * k)] + [r(45 * i, 6.2, (11.4, 10.2)[i % 2], (2.5, 2.1)[i % 2]) for i in range(8)]
    def star(self, x, y, r): q = r * .16; return self.curve("M", x, y - r, "C", x + q, y - q * 1.4, x + q * 1.4, y - q, x + r, y, "C", x + q * 1.4, y + q, x + q, y + q * 1.4, x, y + r, "C", x - q, y + q * 1.4, x - q * 1.4, y + q, x - r, y, "C", x - q * 1.4, y - q, x - q, y - q * 1.4, x, y - r, "Z")
    def moonShape(self): return minus(self.disc(11.0, 12.8, 9.8), self.disc(15.0, 9.4, 8.3))
    def night(self): self.lit(self.moonShape()); self.lit(self.star(17.6, 7.0, 5.0))


class Plump(Hand):
    """Velvet: swollen ends, pillows, little feet."""
    ends = "round"; offWide = 2.9
    wave = (4.4, 8.1, 11.2); waveWide = (1.95, 1.95, 1.95); waveSpan = (46, 43, 41); waveAt = 10.7
    def waveForm(self, w): return [w * 1.28, w * .92, w * 1.28]
    def off(self): self.slashed(self.bar((4.0, 4.0), (20.0, 20.0), [3.4, 2.4, 3.4]))
    def pen_(self, *ops, wide=None, cap=None, mode=("round", .5523)): return super().pen_(*ops, wide=(wide or self.pen) * 1.08, cap="round", mode=mode)
    def pillow(self, x0, y0, x1, y1, r, b=.7):
        """A box whose sides bulge by b."""
        x, y = (x0 + x1) / 2, (y0 + y1) / 2; k = .5; return self.curve("M", x0 + r, y0 + b * .5, "C", x0 + r + (x - x0 - r) * k, y0, x - (x - x0 - r) * k, y0, x, y0, "C", x + (x - x0 - r) * k, y0, x1 - r - (x - x0 - r) * k, y0, x1 - r, y0 + b * .5, "C", x1 - r * .45, y0 + b * .75, x1 - b * .5, y0 + r * .5, x1 - b * .4, y0 + r, "C", x1, y0 + r + (y - y0 - r) * k, x1, y, x1, y, "C", x1, y, x1, y1 - r - (y1 - r - y) * k, x1 - b * .4, y1 - r, "C", x1 - b * .5, y1 - r * .5, x1 - r * .45, y1 - b * .75, x1 - r, y1 - b * .5, "C", x1 - r - (x - x0 - r) * k, y1, x + (x - x0 - r) * k, y1, x, y1, "C", x - (x - x0 - r) * k, y1, x0 + r + (x - x0 - r) * k, y1, x0 + r, y1 - b * .5, "C", x0 + r * .45, y1 - b * .75, x0 + b * .5, y1 - r * .5, x0 + b * .4, y1 - r, "C", x0, y1 - r - (y1 - r - y) * k, x0, y, x0, y, "C", x0, y, x0, y0 + r + (y - y0 - r) * k, x0 + b * .4, y0 + r, "C", x0 + b * .5, y0 + r * .5, x0 + r * .45, y0 + b * .75, x0 + r, y0 + b * .5, "Z")
    def box(self, x0, y0, x1, y1, r):
        if x1 - x0 < 7 or y1 - y0 < 7: return super().box(x0, y0, x1, y1, max(r, min(x1 - x0, y1 - y0) * .42))
        return self.pillow(x0, y0, x1, y1, max(r, 3.6), .7)
    def feet(self, y, *xs): return [super(Plump, self).box(x - 1.7, y - 2.2, x + 1.7, y + 1.5, 1.4) for x in xs]
    def bands(self): return [self.disc(12, 18.9, 2.8), self.arc(12, 19.4, 7.7, 48, 132, [3.9, 3.0, 3.9]), self.arc(12, 19.4, 13.4, 50, 130, [4.2, 3.2, 4.2])]
    def column(self, i): x = 3.45 + i * 5.7; h = (6.0, 10.0, 14.0, 18.2)[i]; return joined([self.bar((x, 21.2 - h + 1.9), (x, 19.4), [4.1, 3.8, 3.9]), super().box(x - 2.4, 19.0, x + 2.4, 21.4, 1.2)])
    def cone(self): return self.curve("M", 3.6, 7.9, "C", 6.0, 7.9, 6.8, 6.0, 8.4, 4.3, "C", 10.2, 2.4, 12.2, 3.0, 12.2, 5.6, "L", 12.2, 18.4, "C", 12.2, 21.0, 10.2, 21.6, 8.4, 19.7, "C", 6.8, 18.0, 6.0, 16.1, 3.6, 16.1, "C", .4, 16.1, .4, 7.9, 3.6, 7.9, "Z")
    def cell(self): return joined([self.pillow(.8, 4.0, 20.2, 18.6, 4.6, .8)] + self.feet(18.6, 5.4, 15.6)), within(self.disc(19.6, 11.3, 4.0), rect(self.g.place(21.7, 0)[0], -500, 1100, 1500)), (10.5, 11.3, .82)
    def spark(self, b): self.take(grown(b, self.gap * 1.35 * self.u)); self.lit(soft(grown(b, .25 * self.u), .7 * self.u))
    def rune(self): return joined([self.g.stroked(self.g.path("M", 6.9, 7.3, "L", 17.2, 16.4, "L", 12.0, 20.6, "L", 12.0, 3.4, "L", 17.2, 7.6, "L", 6.9, 16.7), 2.4 * self.u, None, "round", "round")] + [self.disc(6.7, y, 1.75) for y in (7.1, 16.9)])
    def pips(self): return [self.disc(x, 12, 1.9) for x in (2.7, 21.3)]
    def chevron(self): return [self.bar((4.9, 15.6), (12, 8.8), [4.8, 3.6, 3.9]), self.bar((12, 8.8), (19.1, 15.6), [3.9, 3.6, 4.8])]
    def bell(self): return [joined([self.disc(12, 3.2, 2.1), self.curve("M", 12, 2.4, "C", 6.6, 2.4, 4.4, 6.2, 4.4, 10.4, "C", 4.4, 13.0, 4.4, 14.6, 3.6, 17, "L", 20.4, 17, "C", 19.6, 14.6, 19.6, 13.0, 19.6, 10.4, "C", 19.6, 6.2, 17.4, 2.4, 12, 2.4, "Z"), super().box(1.5, 14.6, 22.5, 18.6, 2.0)]), self.curve("M", 8.0, 20.2, "L", 16.0, 20.2, "C", 15.6, 24.2, 8.4, 24.2, 8.0, 20.2, "Z")]
    def wired(self):
        hole = joined([super().box(5.6, 9.6, 18.4, 16.8, 1.6), super().box(8.6, 6.4, 15.4, 13, 1.4)]); return [minus(joined([self.pillow(1.4, 1.6, 22.6, 19.8, 4.6, .8)] + self.feet(20.6, 6.4, 17.6)), minus(hole, joined([super(Plump, self).box(x - .85, 12.8, x + .85, 18, .7) for x in (9.8, 14.2)])))]
    def mic(self): return [super().box(7.3, 1.0, 16.7, 14.4, 4.7), joined([self.arc(12, 10.6, 8.0, 192, 348, [3.0, 2.3, 2.4, 2.3, 3.0]), self.bar((12, 18), (12, 21), [2.5, 2.5]), super().box(7.2, 20.0, 16.8, 23.0, 1.5)])]
    def clipboard(self):
        clip = super().box(7.9, .8, 16.1, 5.8, 2.4); self.lit(self.apart(joined([self.pillow(2.9, 2.9, 21.1, 21.1, 4.2, .7)] + self.feet(21.8, 7.4, 16.6)), clip)); self.lit(clip); self.take(joined([self.bar(a, b, [2.1, 2.1]) for a, b in (((8.3, 11.4), (15.7, 11.4)), ((8.3, 16.2), (12.6, 16.2)))]))
    def rays(self, x, y, k): return [self.disc(x, y, 5.2 * k)] + [self.bar(*[(x + q * k * math.cos(math.radians(45 * i)), y + q * k * math.sin(math.radians(45 * i))) for q in (8.6, 9.8)], [2.6 * k, 3.1 * k]) for i in range(8)]
    def moonShape(self): return soft(minus(self.disc(11.3, 12.7, 9.9), self.disc(17.0, 7.0, 7.7)), 1.3 * self.u)
    def night(self): self.lit(self.moonShape()); self.lit(self.disc(18.6, 5.4, 2.0))


class Blade(Hand):
    """Flare: every part grows wider towards its ends."""
    offWide = 3.0
    wave = (4.4, 7.9, 11.2); waveWide = (1.55, 1.7, 1.8); waveSpan = (46, 45, 43); waveAt = 10.6
    def waveForm(self, w): return [w * 1.8, w, w * 1.8]
    def off(self): self.slashed(self.bar((2.6, 2.6), (21.4, 21.4), [3.4, 1.9, 3.4], ease=["out", "in"]))
    def wing(self, p, a, w, long=4.2, much=.8):
        """The widening end of a stroke w wide that ends at p, going by a degrees (counted upwards)."""
        c, s = math.cos(math.radians(a)), -math.sin(math.radians(a)); q = (p[0] - c * long, p[1] - s * long); return self.bar(q, p, [w, w * (1 + much)], ease=["in"])
    def pen_(self, *ops, wide=None, cap=None, mode=("round", .5523)):
        w = wide or self.pen; base = self.g.stroked(self.g.path(*ops, mode=mode), w * self.u, None, "butt", "miter"); nums = [v for v in ops if not isinstance(v, str)]
        if w < 1.65 or "Z" in ops or (len(nums) == 4 and math.hypot(nums[0] - nums[2], nums[1] - nums[3]) < 6): return base
        a, b = tuple(nums[:2]), tuple(nums[-2:]); c, d = tuple(nums[2:4]), tuple(nums[-4:-2]); more = []
        if ops[3] == "L": l = math.hypot(a[0] - c[0], a[1] - c[1]); more.append(self.wing(a, math.degrees(math.atan2(-(a[1] - c[1]), a[0] - c[0])), w, min(4, l * .8), .6))
        if ops[-3] == "L": l = math.hypot(b[0] - d[0], b[1] - d[1]); more.append(self.wing(b, math.degrees(math.atan2(-(b[1] - d[1]), b[0] - d[0])), w, min(4, l * .8), .6))
        return joined([base] + more)
    def bow(self, x, y, r, a0, a1, wide=None, cap=None): w = wide or self.pen; return self.arc(x, y, r, a0, a1, [w * 1.45, w * .85, w * 1.45] if abs(a1 - a0) < 200 else [w * 1.5, w * .9, w * .9, w * .9, w * 1.5])
    def hide(self, x0, y0, x1, y1, b=.8):
        """A box whose sides are drawn in by b, its corners standing out."""
        c = .9; k = .30; X, Y = x1 - x0, y1 - y0; return self.curve("M", x0, y0, "C", x0 + X * k, y0 + b * 1.33, x1 - X * k, y0 + b * 1.33, x1, y0, "C", x1 - b * 1.33, y0 + Y * k, x1 - b * 1.33, y1 - Y * k, x1, y1, "C", x1 - X * k, y1 - b * 1.33, x0 + X * k, y1 - b * 1.33, x0, y1, "C", x0 + b * 1.33, y1 - Y * k, x0 + b * 1.33, y0 + Y * k, x0, y0, "Z")
    def box(self, x0, y0, x1, y1, r):
        if min(x1 - x0, y1 - y0) < 4.4: return super().box(x0, y0, x1, y1, min(r, .5))
        return soft(self.hide(x0, y0, x1, y1, min(.7, min(x1 - x0, y1 - y0) * .08)), .3 * self.u)
    def bands(self): return [self.disc(12, 19.0, 2.3), self.arc(12, 19.6, 7.7, 40, 140, [4.6, 2.5, 4.6]), self.arc(12, 19.6, 13.8, 45, 135, [5.0, 2.7, 5.0])]
    def column(self, i): x = 3.1 + i * 5.93; h = (6.2, 10.2, 14.2, 18.2)[i]; return self.bar((x, 21 - h), (x, 21), [4.6, 2.9, 4.6], ease=["out", "in"])
    def cone(self): return self.curve("M", 1.0, 7.4, "C", 2.4, 8.9, 3.8, 9.2, 5.0, 9.1, "C", 8.4, 8.8, 10.4, 5.4, 11.8, 1.9, "C", 10.9, 8.4, 10.9, 15.6, 11.8, 22.1, "C", 10.4, 18.6, 8.4, 15.2, 5.0, 14.9, "C", 3.8, 14.8, 2.4, 15.1, 1.0, 16.6, "C", 1.5, 13.6, 1.5, 10.4, 1.0, 7.4, "Z")
    def cell(self): return soft(self.hide(.8, 4.6, 20.4, 19.4, 1.05), .3 * self.u), self.curve("M", 21.1, 10.0, "C", 22.0, 10.0, 22.8, 9.5, 23.4, 8.4, "L", 23.4, 15.6, "C", 22.8, 14.5, 22.0, 14.0, 21.1, 14.0, "Z"), (10.7, 12, .76)
    def rune(self):
        w = 2.1; core = self.g.stroked(self.g.path("M", 9, 9.42, "L", 17.3, 16.6, "L", 12.0, 21.2, "L", 12.0, 2.8, "L", 17.3, 7.4, "L", 9, 14.58), w * self.u, None, "butt", "miter")
        return joined([core, self.bar((12, 12), (5.6, 6.5), [w, w * 1.9], ease=["in"]), self.bar((12, 12), (5.6, 17.5), [w, w * 1.9], ease=["in"])])
    def pips(self): return [self.bar((12 + s * 7.6, 12), (12 + s * 11.2, 12), [1.4, 3.6], ease=["in"]) for s in (1, -1)]
    def chevron(self): return [self.bar((12, 8.2), (3.6, 16.6), [2.7, 5.2], ease=["in"]), self.bar((12, 8.2), (20.4, 16.6), [2.7, 5.2], ease=["in"]), self.flat((10.09, 8.2), (12, 6.29), (13.91, 8.2), (12, 10.1))]
    def bell(self): return [self.curve("M", 13.9, .9, "C", 13.2, 1.8, 13.1, 2.2, 13.2, 2.8, "C", 16.0, 3.4, 17.4, 5.8, 17.6, 9.0, "C", 17.9, 13.4, 19.0, 16.4, 22.6, 18.6, "C", 16, 17.6, 8, 17.6, 1.4, 18.6, "C", 5.0, 16.4, 6.1, 13.4, 6.4, 9.0, "C", 6.6, 5.8, 8.0, 3.4, 10.8, 2.8, "C", 10.9, 2.2, 10.8, 1.8, 10.1, .9, "Z"), self.curve("M", 9.9, 19.4, "C", 11.2, 19.2, 12.8, 19.2, 14.1, 19.4, "C", 14.2, 20.8, 14.9, 21.9, 16.2, 23.0, "L", 7.8, 23.0, "C", 9.1, 21.9, 9.8, 20.8, 9.9, 19.4, "Z")]
    def wired(self):
        f = lambda x, y0, y1, w, e: self.curve("M", x - e, y0, "C", x - w, y0 + (y1 - y0) * .35, x - w, y1 - (y1 - y0) * .35, x - e, y1, "L", x + e, y1, "C", x + w, y1 - (y1 - y0) * .35, x + w, y0 + (y1 - y0) * .35, x + e, y0, "Z")
        return [joined([soft(self.hide(7.2, 1.6, 16.8, 8.8, .45), .2 * self.u), soft(self.hide(1.0, 15.2, 10.2, 22.4, .45), .2 * self.u), soft(self.hide(13.8, 15.2, 23.0, 22.4, .45), .2 * self.u), self.flat((11.1, 8), (12.9, 8), (12.9, 12), (11.1, 12)), self.curve("M", 3.4, 15.9, "C", 4.6, 14.6, 4.8, 13.4, 4.8, 11.2, "L", 19.2, 11.2, "C", 19.2, 13.4, 19.4, 14.6, 20.6, 15.9, "L", 16.0, 15.9, "C", 17.1, 14.8, 17.3, 14.0, 17.4, 13.0, "L", 6.6, 13.0, "C", 6.7, 14.0, 6.9, 14.8, 8.0, 15.9, "Z")])]
    def mic(self): return [self.bar((12, 5.6), (12, 10.9), [9.2, 6.6], ("round", "round"), ["even"]), joined([self.arc(12, 10.2, 7.7, 186, 354, [3.4, 1.9, 2.0, 1.9, 3.4]), self.curve("M", 11.0, 17.5, "L", 13.0, 17.5, "C", 13.0, 20.2, 14.2, 21.8, 17.6, 23.0, "L", 6.4, 23.0, "C", 9.8, 21.8, 11.0, 20.2, 11.0, 17.5, "Z")])]
    def clipboard(self):
        clip = soft(self.hide(6.6, .8, 17.4, 6.4, .8), .2 * self.u); self.lit(self.apart(soft(self.hide(2.6, 3.0, 21.4, 23.0, 1.2), .3 * self.u), clip)); self.lit(clip); self.take(joined([self.bar((7.0, 11.8), (17.0, 11.8), [2.6, 1.5, 2.6]), self.bar((7.0, 16.8), (13.6, 16.8), [2.6, 1.5, 2.6])]))
    def rays(self, x, y, k): return [self.disc(x, y, 4.9 * k)] + [self.bar(*[(x + q * k * math.cos(math.radians(45 * i)), y + q * k * math.sin(math.radians(45 * i))) for q in (6.6, 11.3)], [1.1 * k, 3.7 * k], ease=["in"]) for i in range(8)]
    def moonShape(self): return minus(self.disc(11.2, 12.8, 10.0), self.disc(16.2, 7.8, 8.0))


class Block(Hand):
    """Slab: even heavy strokes, square slabs to stand on."""
    offWide = 2.8
    wave = (4.6, 8.1, 11.3); waveWide = (2.4, 2.4, 2.4); waveSpan = (48, 46, 44); waveAt = 11.0
    def waveForm(self, w): return [w, w, w]
    def pen_(self, *ops, wide=None, cap=None, mode=("round", .5523)): return self.g.stroked(self.g.path(*ops, mode=mode), (wide or self.pen) * self.u, None, "butt", "miter")
    def off(self): self.slashed(self.bar((2.6, 2.6), (21.4, 21.4), [2.8, 2.8]))
    def bow(self, x, y, r, a0, a1, wide=None, cap=None): return super().bow(x, y, r, a0, a1, wide, "butt")
    def box(self, x0, y0, x1, y1, r): return super().box(x0, y0, x1, y1, .35)
    def r_(self, x0, y0, x1, y1): return self.flat((x0, y0), (x1, y0), (x1, y1), (x0, y1))
    def bands(self): return [joined([self.r_(10.35, 15.8, 13.65, 21), self.r_(6.4, 19.6, 17.6, 22.4)]), self.arc(12, 18.2, 6.6, 42, 138, [3.1, 3.1]), self.arc(12, 18.2, 12.2, 42, 138, [3.1, 3.1])]
    def column(self, i): x = 3.0 + i * 6.0; h = (6.6, 10.6, 14.6, 18.8)[i]; return joined([self.r_(x - 1.6, 21.6 - h, x + 1.6, 21.6), self.r_(x - 2.45, 19.4, x + 2.45, 21.6)])
    def cone(self): return joined([self.r_(1.0, 8.4, 5.4, 15.6), self.flat((5.0, 8.4), (9.6, 4.6), (9.6, 19.4), (5.0, 15.6)), self.r_(8.8, 2.4, 11.8, 21.6)])
    def cell(self): return self.r_(6.0, 4.4, 18.0, 18.4), self.r_(9.2, 1.2, 14.8, 3.3), (12, 11.4, .74)
    def level(self, body, n, nub):
        a, lo, b, hi = body.bounds; low = rect(-300, -500, 1500, lo + (hi - lo) * n / 10)
        if n: self.lit(within(body, low) if n < 10 else body)
        if n < 10: self.lit(minus(body, low) if n else body, False)
        self.lit(nub, n >= 10); self.lit(self.r_(2.6, 19.7, 21.4, 22.7))
    def rune(self): return self.between(self.g.stroked(self.g.path("M", 6.2, 6.7, "L", 17.4, 16.5, "L", 12.0, 21.2, "L", 12.0, 2.8, "L", 17.4, 7.5, "L", 6.2, 17.3), 2.7 * self.u, None, "butt", "miter"), .9, 23.1)
    def pips(self): return [self.r_(x - 1.4, 10.6, x + 1.4, 13.4) for x in (2.6, 21.4)]
    def chevron(self): return [within(self.g.stroked(self.g.path("M", 2.4, 19.4, "L", 12, 7.0, "L", 21.6, 19.4), 3.5 * self.u, None, "butt", "miter"), rect(-500, self.g.place(0, 16.6)[1], 1500, 1500)), self.r_(1.4, 15.2, 9.0, 18.2), self.r_(15.0, 15.2, 22.6, 18.2)]
    def bell(self): return [joined([self.r_(10.4, 1.0, 13.6, 5), self.curve("M", 4.6, 17, "L", 4.6, 10.4, "v", 12, 3.0, "h", 19.4, 10.4, "L", 19.4, 17, "Z"), self.r_(1.6, 15.8, 22.4, 18.8)]), self.curve("M", 8.2, 20.0, "L", 15.8, 20.0, "C", 15.8, 24.2, 8.2, 24.2, 8.2, 20.0, "Z")]
    def wired(self):
        hole = self.flat((6.2, 16.6), (6.2, 9.6), (9.0, 9.6), (9.0, 6.4), (15.0, 6.4), (15.0, 9.6), (17.8, 9.6), (17.8, 16.6)); return [joined([minus(self.r_(2.8, 2.2, 21.2, 19.6), minus(hole, joined([self.r_(x - .8, 13.0, x + .8, 18) for x in (8.8, 12, 15.2)]))), self.r_(1.0, 19.4, 23.0, 22.2)])]
    def mic(self): return [Shapes.box(self, 8.0, 1.0, 16.0, 13.6, 4.0), joined([self.pen_("M", 4.9, 9.2, "L", 4.9, 10.4, "v", 12, 17.3, "h", 19.1, 10.4, "L", 19.1, 9.2, wide=2.5), self.r_(10.7, 17, 13.3, 21), self.r_(6.2, 20.2, 17.8, 22.9)])]
    def clipboard(self):
        clip = joined([self.r_(6.8, 3.9, 17.2, 6.9), self.r_(9.6, 1.0, 14.4, 5)]); self.lit(self.apart(joined([self.r_(3.8, 3.4, 20.2, 21.6), self.r_(2.2, 20.2, 21.8, 22.9)]), clip)); self.lit(clip); self.take(joined([self.r_(7.2, 10.2, 16.8, 12.3), self.r_(7.2, 14.6, 13.4, 16.7)]))
    def rays(self, x, y, k): return [self.disc(x, y, 5.0 * k)] + [self.bar(*[(x + q * k * math.cos(math.radians(45 * i)), y + q * k * math.sin(math.radians(45 * i))) for q in (7.0, 10.8)], [2.8 * k, 2.8 * k]) for i in range(8)]
    def moonShape(self): return minus(minus(self.disc(11.6, 12.4, 10.2), self.disc(16.6, 7.4, 7.7)), joined([rect(self.g.place(20.4, 0)[0], -500, 2000, 1500), rect(-500, self.g.place(0, 3.6)[1], 2000, 1500)]))
    def night(self): self.lit(self.moonShape()); self.lit(self.r_(16.2, 2.6, 20.4, 6.8))
    def badge(self): return self.r_(15.6, 1.4, 22.6, 8.4)


class Gem(Hand):
    """Chisel: straight cuts, points, and the lines where two cuts meet."""
    offWide = 2.8; line = .52
    wave = (4.6, 8.2, 11.6); waveWide = (2.4, 2.5, 2.5); waveSpan = (48, 47, 46); waveAt = 10.6
    def edge(self, *pts, w=None):
        """Takes out the fine line where two cuts meet."""
        w = (w or self.line) * self.u; self.take(self.g.stroked(self.g.path("M", *pts[0], *[v for p in pts[1:] for v in ("L", *p)]), w, None, "butt", "miter"))
    def facets(self, *lines, w=None): [self.edge(*l, w=w) for l in lines]
    def pen_(self, *ops, wide=None, cap=None, mode=("cut", 99)): return self.g.stroked(self.g.path(*ops, mode=("round", .5523)), (wide or self.pen) * self.u, None, "butt", "miter")
    def bow(self, x, y, r, a0, a1, wide=None, cap=None): n = max(2, round(abs(a1 - a0) / 45)); return self.ring_(x, y, r, a0, a1, wide or self.pen, n)
    def polar(self, x, y, r, a): return (x + r * math.cos(math.radians(a)), y - r * math.sin(math.radians(a)))
    def ring_(self, x, y, r, a0, a1, w, n):
        """Part of a ring made of n straight pieces."""
        A = FAN(a0, a1, n); return self.flat(*[self.polar(x, y, r + w / 2, a) for a in A], *[self.polar(x, y, r - w / 2, a) for a in reversed(A)])
    def joints(self, x, y, r, a0, a1, w, n): return [(self.polar(x, y, r - w / 2 - .1, a), self.polar(x, y, r + w / 2 + .1, a)) for a in FAN(a0, a1, n)[1:-1]]
    def off(self): self.slashed(self.flat((1.6, 1.6), (5.4, 3.5), (20.5, 18.6), (22.4, 22.4), (18.6, 20.5), (3.5, 5.4)))
    def box(self, x0, y0, x1, y1, r): r = min(max(r, 1.0) * .66, (x1 - x0) / 2.4, (y1 - y0) / 2.4); return self.flat((x0 + r, y0), (x1 - r, y0), (x1, y0 + r), (x1, y1 - r), (x1 - r, y1), (x0 + r, y1), (x0, y1 - r), (x0, y0 + r))
    def disc(self, x, y, r):
        if r > 2.4: return self.flat(*[self.polar(x, y, r * 1.045, a) for a in FAN(22.5, 337.5, 7)])
        return self.flat(*[self.polar(x, y, r * 1.25, a) for a in (0, 90, 180, 270)])
    def poly(self, *pts, r=None): return self.flat(*pts)
    B = ((7.9, 3.9), (13.4, 4.2))
    def bands(self): return [self.flat((12, 15.6), (15.4, 19.0), (12, 22.4), (8.6, 19.0))] + [self.ring_(12, 19.4, r, 42, 138, w, 3) for r, w in self.B]
    def draw(self, n):
        ok = super().draw(n); u = n.rpartition("-")[0]
        if n.startswith("wifi") and n != "wifi-off": self.facets(((8.4, 19.0), (15.6, 19.0)), ((12, 15.4), (12, 22.6)), *[j for r, w in self.B for j in self.joints(12, 19.4, r, 42, 138, w, 3)])
        elif n == "wifi-off": pass
        elif n.startswith("volume") and n != "volume-0": self.facets(((.8, 12), (11.8, 12)), ((5.4, 8.2), (5.4, 15.8)), *[j for i in range(3) for j in self.joints(self.waveAt, 12, self.wave[i], -self.waveSpan[i], self.waveSpan[i], self.waveWide[i], 3)])
        elif u == "mobile": [self.edge((3.0 + i * 6.0, 21.6), (3.0 + i * 6.0, 21.2 - (6.4, 10.4, 14.4, 18.8)[i])) for i in range(4)]
        elif u == "battery": self.facets(((3.6, 7.4), (17.4, 7.4), (17.4, 16.6), (3.6, 16.6), (3.6, 7.0)), ((1.6, 5.2), (3.6, 7.4)), ((1.6, 18.8), (3.6, 16.6)), ((19.4, 5.2), (17.4, 7.4)), ((19.4, 18.8), (17.4, 16.6))) if n != "battery-none" else None
        elif u == "charging": pass
        elif n in ("bell", "bell-on"): self.facets(((12, 0), (12, 24)), ((1, 15.4), (23, 15.4)))
        elif n in ("bluetooth", "bluetooth-on"): self.facets(((8.0, 8.56), (17.0, 16.4), (12, 20.75), (12, 3.25), (17.0, 7.6), (8.0, 15.44)), w=.45)
        elif n in ("up", "down", "left", "right"):
            p = [(5.5, 14.9), (12, 8.6), (18.5, 14.9)]; q = {"up": 0, "right": 1, "down": 2, "left": 3}[n]
            for _ in range(q): p = [(24 - y, x) for x, y in p]
            self.edge(*p, w=.6)
        elif n == "mic": self.facets(((12, 1), (12, 14.4)), ((8, 4.6), (12, 6.4), (16, 4.6)), ((8, 10.8), (12, 9.0), (16, 10.8)))
        elif n in ("brightness", "sun"): self.gem(12, 12, 1.0)
        elif n in ("night", "moon"): self.take(self.arc(13.4, 10.6, 8.85, 140, 304, [.2, .7, .2]))
        elif not ok: return False
        return True
    def gem(self, x, y, k): R = 5.2 * k; T = [self.polar(x, y, R * .52, a) for a in FAN(0, 360, 8)[:-1]]; self.edge(*T, T[0], T[1], w=self.line * max(k, .85)); [self.edge(self.polar(x, y, R * .52, a), self.polar(x, y, R * 1.1, a + 0), w=self.line * max(k, .85)) for a in FAN(0, 360, 8)[:-1]] if k > .8 else None
    def column(self, i): x = 3.0 + i * 6.0; y = 21.4 - (6.4, 10.4, 14.4, 18.8)[i]; return self.flat((x - 2.1, 21.4), (x - 2.1, y + 2.0), (x, y), (x + 2.1, y + 2.0), (x + 2.1, 21.4))
    def cone(self): return self.flat((1.0, 8.4), (5.4, 8.4), (11.6, 2.6), (11.6, 21.4), (5.4, 15.6), (1.0, 15.6))
    def waveShape(self, i): e = self.waveSpan[i]; return self.ring_(self.waveAt, 12, self.wave[i], -e, e, self.waveWide[i], 3)
    def cell(self): return self.box(.9, 4.6, 20.1, 19.4, 3.4), self.flat((21.2, 9.0), (23.2, 10.8), (23.2, 13.2), (21.2, 15.0)), (10.5, 12, .82)
    def spark(self, b): self.take(grown(b, self.gap * .8 * self.u)); self.lit(b)
    def rune(self): return self.between(self.g.stroked(self.g.path("M", 6.2, 7.0, "L", 17.0, 16.4, "L", 12.0, 20.75, "L", 12.0, 3.25, "L", 17.0, 7.6, "L", 6.2, 17.0), 3.2 * self.u, None, "butt", "miter"), .7, 23.3)
    def pips(self): return [self.flat((x, 9.6), (x + 1.9, 12), (x, 14.4), (x - 1.9, 12)) for x in (2.6, 21.4)]
    def chevron(self): return [self.flat((12, 5.4), (22.4, 15.5), (17.6, 18.0), (12, 12.0), (6.4, 18.0), (1.6, 15.5))]
    def bell(self): return [self.flat((12, 1.0), (13.6, 2.6), (17.2, 5.6), (18.6, 13.0), (22.4, 18.4), (1.6, 18.4), (5.4, 13.0), (6.8, 5.6), (10.4, 2.6)), self.flat((7.8, 19.6), (16.2, 19.6), (12, 23.4))]
    def wired(self):
        hole = self.flat((6.0, 17.6), (6.0, 11.4), (8.8, 8.6), (8.8, 6.6), (15.2, 6.6), (15.2, 8.6), (18.0, 11.4), (18.0, 17.6)); return [minus(self.box(1.4, 2.2, 22.6, 21.8, 5.0), minus(hole, joined([self.flat((x - .9, 19), (x - .9, 14.2), (x, 13.2), (x + .9, 14.2), (x + .9, 19)) for x in (8.7, 12, 15.3)])))]
    def mic(self): return [self.flat((12, 1.0), (16.0, 4.4), (16.0, 11.0), (12, 14.4), (8.0, 11.0), (8.0, 4.4)), joined([self.g.stroked(self.g.path("M", 4.9, 8.8, "L", 4.9, 12.0, "L", 9.4, 17.0, "L", 14.6, 17.0, "L", 19.1, 12.0, "L", 19.1, 8.8), 2.4 * self.u, None, "butt", "miter"), self.flat((10.9, 17), (13.1, 17), (13.1, 20.6), (17.4, 22.9), (6.6, 22.9), (10.9, 20.6))])]
    def clipboard(self):
        clip = self.flat((9.4, 1.0), (14.6, 1.0), (17.4, 6.4), (6.6, 6.4)); self.lit(self.apart(self.box(3.0, 3.4, 21.0, 22.8, 4.0), clip)); self.lit(clip); self.take(joined([self.flat((6.4, 11.6), (7.6, 10.5), (16.4, 10.5), (17.6, 11.6), (16.4, 12.7), (7.6, 12.7)), self.flat((6.4, 16.8), (7.6, 15.7), (12.4, 15.7), (13.6, 16.8), (12.4, 17.9), (7.6, 17.9))]))
    def rays(self, x, y, k): return [self.disc(x, y, 5.2 * k)] + [self.flat(*[(x + r * k * math.cos(math.radians(45 * i + a)), y + r * k * math.sin(math.radians(45 * i + a))) for r, a in ((6.7, 0), (8.4, 11.5), ((11.5, 10.6)[i % 2], 0), (8.4, -11.5))]) for i in range(8)]
    def moonShape(self): return minus(Shapes.disc(self, 11.2, 12.6, 10.1), Shapes.disc(self, 15.6, 8.6, 8.1))
    def badge(self): return self.flat((18.8, .8), (22.8, 4.8), (18.8, 8.8), (14.8, 4.8))
    def star(self, x, y, r): return self.flat((x, y - r), (x + r * .28, y - r * .28), (x + r, y), (x + r * .28, y + r * .28), (x, y + r), (x - r * .28, y + r * .28), (x - r, y), (x - r * .28, y - r * .28))
    def night(self): self.lit(self.moonShape()); self.lit(self.star(18.2, 6.0, 4.4))


def noCrumbs(parts, least=900):
    """Leaves out the specks that a slanting cut may leave behind."""
    if not parts: return parts
    whole = joined(parts); out = Path(); n = out.getPen()
    for c in whole.contours:
        if abs(c.area) >= least: c.draw(n)
    return [out]

def symbol(hand, name):
    """A drawing of the symbol by this hand; the plain ones are put together of its boxes, strokes and discs."""
    def f(g):
        if hand(g).draw(name): g.ink, g.dim = noCrumbs(g.ink), noCrumbs(g.dim); return
        keep = signsOf.Shapes, signsOf.sunny, signsOf.crescent, g.p
        try:
            signsOf.Shapes = hand; signsOf.sunny = lambda S, x, y, r, r0, r1, wide: hand(g).sun(x, y, r / 5.0); signsOf.crescent = lambda S: hand(g).moonShape(); g.p = g.p.but(symbols={}); signsOf.draw(g, name)
        finally: signsOf.Shapes, signsOf.sunny, signsOf.crescent, g.p = keep
        g.ink, g.dim = noCrumbs(g.ink), noCrumbs(g.dim)
    return f
def drawnBy(hand): return {n: symbol(hand, n) for n in signsOf.NAMES}


CAPITALS, SMALL, DIGITS, SIGNS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ", "abcdefghijklmnopqrstuvwxyz", "0123456789", ".:,;'’\"”‘“„!?()-\u00ad–—+=/%°&"

def alphabet(style):
    """The whole alphabet, with this kit's accents and room beside each letter."""
    keep = bones.mark, dict(bones.SIDES)
    try:
        bones.mark = mark; bones.SIDES.update(style.room); out = bones.alphabet(style)
        for c, (s, sides) in twos(style).items():
            a, _, b, _ = s.bounds; l, r = (style.side * style.room[k] for k in sides); out[c] = (bones.finish(turned(s, 1, 0, 0, 1, l - a, 0), style, c), b - a + l + r)
    finally: bones.mark = keep[0]; bones.SIDES.update(keep[1])
    return out

def serif(cut, room, **more):
    own = {c: (lambda g, c=c: capital(g, c)) for c in CAPITALS}; own.update({c: (lambda g, c=c: small(g, c)) for c in SMALL}); own.update({c: (lambda g, c=c: digit(g, c)) for c in DIGITS}); own.update({c: (lambda g, c=c: sign(g, c)) for c in SIGNS}); own.update({c: (lambda g, c=c: thinner(g, c)) for c in "@#*[]<>|_\\"})
    base = dict(smallCaps=False, g="two", dot=1.12, one=1.9, four=1.0, digitDrop=1.0, base=.13, base5=.135, bar4=1.1, thin4=1.1, k4=.225, dash=.5, bulge=0, balls=False, smallDrop=1.0, dotUp=.60, level=0, bend=.73, essDrop=.92, essV=1.0, ampV=1.0, lift=0, reach=0, five=(.62, .475, .72, 45), slabWide=70, flagOne=flagPlain, flagFive=lambda K, a, b, C, t: K.poly((a, C), (b, C + 6), (b - .05 * C, C - t), (a, C - t)))
    base.update(cut); k = Cut(**base); k.arm = base.get("arm", "beak"); s = dict(cut=k, stem=k.v, bar=max(k.h, k.v * .5), room=dict(zip("sod", room)), letters=own, make=alphabet, side=50, digitWidth=500 * k.dw + 62, join="miter", cap="butt", dotSize=1.1); s.update(more)
    return Style(**s)

def melted(out, inn):
    """Every corner soft: outer ones by `out`, inner ones filled by `inn`."""
    def after(shape, style, name):
        if not len(list(shape.segments)): return shape
        i = 9 if name.startswith("sym:") else inn; return soft(erode(grown(shape, i), i), out)
    return after

# The colours of the plump style: berry, plum, caramel, rose and cream.
def colours(*pairs):
    names = "wifi mobile wired hotspot camera power warning", "bluetooth night moon sleep clipboard vpn shield user", "battery charging bell sun brightness lock", "volume headphones note mic flight phone update restart leave", "cloud rain snow storm fog hibernate"
    return {n: pair for pair, group in zip(pairs, names) for n in group.split()}
BERRIES = colours(("#ff8fae", "#c4285e"), ("#d8a0ff", "#8638c2"), ("#ffc87c", "#cc6c1f"), ("#ffa598", "#d64343"), ("#ffe6e2", "#e39cb0"))

STYLES = [
    serif(dict(V=156, H=40, v=136, h=40, w=.88, sw=.88, dw=.98, drop=.98, L=46), (.5, .72, .14), symbols=drawnBy(Fine), gap=1.1, soft=.25, id="editorial", name="Editorial", X=505, A=742, D=-205, look=Look(upper="#fffaf0", lower="#e9cc93", bevel=.8, shine=.4, rim=.7, shade=.5, onLight=("#a0762f", "#4a3009"))),
    serif(dict(V=176, H=90, v=156, h=82, w=1.02, sw=1.04, dw=1.12, L=50, tt=46, tb=54, br=120, c1=.62, c2=.42, flag=26, drop=.96, digitDrop=.84, smallDrop=.92, bulge=.08, balls=True, essDrop=.80, essV=.88, ampV=.82, lift=20, g="one", dotUp=.80, beak=.25, beakLong=.18, lean=0, base=.16, base5=.17, bar4=1.05, thin4=1.05, dot=1.1, apex=70, one=1.6), (.42, .56, .16), symbols=drawnBy(Plump), gap=1.5, soft=1.4, symbolPen=112, id="velvet", name="Velvet", X=525, A=745, D=-200, after=melted(30, 26), look=Look(upper="#ffb0c6", lower="#d03a70", many=BERRIES, bevel=1.35, shine=.2, sharp=9, rim=.75, shade=.5, back=.4, onLight=("#c23a6b", "#5f0f34"))),
    serif(dict(V=124, H=78, v=114, h=70, w=.95, sw=.94, dw=1.0, full=.575, L=46, tt=0, tb=0, br=250, c1=.42, c1y=.13, c2=.42, flag=0, arm="flare", drop=1.30, smallDrop=.84, level=1.5, bend=.74, reach=.03, cap="butt", ease="soft", bias=0, beak=.075, beakLong=.32, lean=10, base=.115, base5=.115, g="one", one=1.4, dot=1.2, apex=60, eight="rings", bar4=1.0, dash=.6), (.55, .60, .16), symbols=drawnBy(Blade), gap=1.15, soft=.3, id="flare", name="Flare", X=505, look=Look(upper="#dff5dd", lower="#4fb5a6", bevel=1.1, shine=.35, back=.35, onLight=("#2f8577", "#0b3a3d"))),
    serif(dict(V=146, H=122, v=130, h=104, w=1.08, sw=1.08, dw=1.14, L=62, tt=112, tb=112, br=0, flag=0, arm="slab", slabWide=116, drop=1.0, cap="butt", ease="soft", beak=.27, beakLong=.2, lean=0, base=.15, base5=.15, g="one", one=1.5, dot=1.15, apex=110, eight="rings", bar4=.95, thin4=1.0, level=1.0, k4=.26, flagOne=flagSlab, flagFive=fiveSlab, dash=.85, five=(.5, .515, .74, 8), reach=.035, full=.62), (.30, .70, .16), symbols=drawnBy(Block), gap=1.15, soft=.2, symbolPen=112, id="slab", name="Slab", X=520, A=720, D=-195, look=Look(upper="#ffc6a3", lower="#d5613c", metal=.45, bevel=1.0, rim=1.0, shade=.6, onLight=("#b9502f", "#571c0d"))),
    serif(dict(V=172, H=64, v=150, h=58, w=.98, sw=1.0, dw=1.08, L=48, tt=0, tb=0, br=86, c1=.55, c1y=.22, c2=.30, flag=0, drop=1.05, cap="butt", ease="soft", bias=14, reach=.02, beak=.25, beakLong=.2, lean=10, base=.15, base5=.15, smallCaps=True, ridge=.26, one=1.6, dot=1.05, apex=0, thinStem=1.35), (.46, .56, .12), symbols=drawnBy(Gem), gap=1.1, soft=0, corner="cut", symbolCap="butt", symbolJoin="miter", id="chisel", name="Chisel", X=545, dot="diamond", look=Look(upper="#ffe795", lower="#cf8414", metal=.7, bevel=1.5, rim=1.0, shade=.7, onLight=("#bd8617", "#573604"))),
]
