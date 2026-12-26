# Four hands: a felt pen, a flat brush, a comic letterer and a broad nib.
# Every stroke is a list of points the hand passes through. A point may give
# the direction there, in degrees; None between two points makes a corner.
import cmath, math
import numpy as np
import letters, symbols as sy
from engine import *
from depth import Look, MANY
_ = None

# ------------------------------------------------ a smooth line through points

def rho(a, b):
    return (2 + math.sqrt(2) * (math.sin(a) - math.sin(b) / 16) * (math.sin(b) - math.sin(a) / 16) * (math.cos(a) - math.cos(b))) / (1 + .5 * (math.sqrt(5) - 1) * math.cos(a) + .5 * (3 - math.sqrt(5)) * math.cos(b)) / 3

def through(knots, closed=False):
    """Bends (four points each) through the knots, as even as a hand draws them."""
    z = [complex(k[0], k[1]) for k in knots]; way = [math.radians(k[2]) if len(k) > 2 else None for k in knots]; n = len(z)
    if closed:
        first = next((i for i, w in enumerate(way) if w is not None), None)
        if first is not None: k = knots[first:] + knots[:first]; return through(k + [k[0]])
        m = n; c = [z[(i + 1) % n] - z[i] for i in range(n)]
    else: m = n - 1; c = [z[i + 1] - z[i] for i in range(m)]
    turn = lambda v: cmath.phase(v); psi = [0.0] * n
    for i in range(n):
        if closed: psi[i] = turn(c[i] / c[i - 1])
        elif 0 < i < n - 1: psi[i] = turn(c[i] / c[i - 1])
    if not closed and n == 2 and way[0] is None and way[1] is None: return [(z[0], z[0] + c[0] / 3, z[1] - c[0] / 3, z[1])]
    A = np.zeros((n, n)); b = np.zeros(n); near = lambda v: (v + math.pi) % (2 * math.pi) - math.pi
    for i in range(n):
        if way[i] is not None: A[i, i] = 1; b[i] = near(way[i] - turn(c[i] if i < m else c[i - 1])); continue
        if not closed and i == 0: A[0, 0] = A[0, 1] = 1; b[0] = -psi[1]; continue
        if not closed and i == n - 1: A[i, i - 1] = A[i, i] = 1; continue
        d0, d1 = abs(c[i - 1]), abs(c[i]); p, q = (i - 1) % n, (i + 1) % n
        A[i, p] += 1 / d0; A[i, i] += 2 / d0 + 2 / d1; A[i, q] += 1 / d1; b[i] = -2 * psi[i] / d0 - psi[q] / d1
        if not closed and way[q] is not None and q < n - 1: pass
    th = np.linalg.solve(A, b); out = []
    for i in range(m):
        j = (i + 1) % n; a = th[i]; f = near(-psi[j] - th[j]) if (closed or j < n - 1) else -th[j]
        a = near(a); out.append((z[i], z[i] + cmath.exp(1j * a) * c[i] * rho(a, f), z[j] - cmath.exp(-1j * f) * c[i] * rho(f, a), z[j]))
    return out

def runs(knots, closed=False):
    """The stroke as smooth stretches, cut at its corners."""
    out, part = [], []
    for k in knots:
        if k is None:
            if len(part) > 1: out.append(through(part))
            part = part[-1:]
        elif part and tuple(k[:2]) == tuple(part[-1][:2]): part[-1] = k
        else: part.append(k)
    if closed and out and tuple(part[-1][:2]) != tuple(knots[0][:2]): part.append(knots[0])
    if len(part) > 1: out.append(through(part, closed and not out))
    return out

def as_path(rs, closed=False):
    p = Path(); n = p.getPen(); q = lambda c: (c.real, c.imag); n.moveTo(q(rs[0][0][0]))
    for r in rs:
        for a, b, c, d in r: n.curveTo(q(b), q(c), q(d))
    n.closePath() if closed else n.endPath(); return p

# ------------------------------------------- dense lines turned into few bends

def fit(p, t0, t1, near=.7, deep=0):
    """Bends along a dense line p (complex) that leave by t0 and arrive by t1."""
    n = len(p); L = abs(p[-1] - p[0])
    if n < 3 or deep > 9: return [(p[0], p[0] + t0 * L / 3, p[-1] - t1 * L / 3, p[-1])]
    s = np.concatenate([[0], np.cumsum(np.abs(np.diff(p)))]); s /= max(s[-1], 1e-9); dot = lambda a, b: a.real * b.real + a.imag * b.imag
    for _i in range(6):
        b0, b1, b2, b3 = (1 - s) ** 3, 3 * s * (1 - s) ** 2, 3 * s * s * (1 - s), s ** 3
        A1, A2 = t0 * b1, -t1 * b2; r = p - p[0] * (b0 + b1) - p[-1] * (b2 + b3)
        m = np.array([[dot(A1, A1).sum(), dot(A1, A2).sum()], [dot(A1, A2).sum(), dot(A2, A2).sum()]]); y = np.array([dot(A1, r).sum(), dot(A2, r).sum()])
        try: a, b = np.linalg.solve(m, y)
        except np.linalg.LinAlgError: a = b = L / 3
        if a < L * .02 or b < L * .02: a = b = L / 3
        c = (p[0], p[0] + t0 * a, p[-1] - t1 * b, p[-1]); q = c[0] * b0 + c[1] * b1 + c[2] * b2 + c[3] * b3; e = np.abs(q - p); k = int(e.argmax())
        if e[k] < near: return [c]
        d1 = 3 * ((c[1] - c[0]) * (1 - s) ** 2 + 2 * (c[2] - c[1]) * s * (1 - s) + (c[3] - c[2]) * s * s); d2 = 6 * ((c[2] - 2 * c[1] + c[0]) * (1 - s) + (c[3] - 2 * c[2] + c[1]) * s)
        f = dot(d1, d1) + dot(q - p, d2); s = np.clip(np.where(np.abs(f) > 1e-9, s - dot(q - p, d1) / np.where(np.abs(f) > 1e-9, f, 1), s), 0, 1)
    k = min(max(k, 1), n - 2); w = p[min(k + 2, n - 1)] - p[max(k - 2, 0)]; t = w / (abs(w) or 1)
    return fit(p[:k + 1], t0, t, near, deep + 1) + fit(p[k:], t, t1, near, deep + 1)

def outline_of(parts):
    """A closed outline from dense lines that meet in corners, or smoothly
    where they run on in the same direction."""
    p = Path(); n = p.getPen(); q = lambda c: (float(c.real), float(c.imag)); start = True; unit = lambda v: v / (abs(v) or 1); ways = []
    parts = [x[np.concatenate([[True], np.abs(np.diff(x)) > 1e-6])] for x in parts]; parts = [x for x in parts if len(x) > 1]
    for x in parts: ways.append([unit(x[1] - x[0]), unit(x[-1] - x[-2])])
    for i in range(len(parts)):
        a, b = ways[i - 1][1], ways[i][0]
        if abs(cmath.phase(b / a)) < .3: ways[i - 1][1] = ways[i][0] = unit(a + b)
    for x, (t0, t1) in zip(parts, ways):
        if start: n.moveTo(q(x[0])); start = False
        for c in fit(x, t0, t1): n.curveTo(q(c[1]), q(c[2]), q(c[3]))
    n.closePath(); return tidy(p)

def unlooped(p):
    """A side line without the small loops a wide pen leaves inside a bend.
    Answers its stretches."""
    out, i, start = [], 0, 0; p = list(p); keep = [p[0]]
    while i < len(p) - 1:
        a, b = p[i], p[i + 1]; hit = None
        for j in range(min(len(p) - 2, i + 130), i + 1, -1):
            c, d = p[j], p[j + 1]; r, s = b - a, d - c; k = r.real * s.imag - r.imag * s.real
            if abs(k) < 1e-9: continue
            w = c - a; t = (w.real * s.imag - w.imag * s.real) / k; u = (w.real * r.imag - w.imag * r.real) / k
            if 0 <= t <= 1 and 0 <= u <= 1: hit = (j, a + r * t); break
        if hit: keep.append(hit[1]); out.append(np.array(keep)); keep = [hit[1]]; i = hit[0] + 1; keep.append(p[i])
        else: i += 1; keep.append(p[i])
    out.append(np.array(keep)); return out

class Tool:
    """What the hand holds. `felt`: an even pen. `brush`: a flat oval whose
    pressure swells and fades. `nib`: a straight edge drawing broken lines."""
    def __init__(self, kind, a, b, angle=0, ends=(.5, 90, .3, 130), broken=0):
        self.kind, self.a, self.b, self.angle, self.ends, self.broken = kind, a, b, math.radians(angle), ends, broken
    def stroke(self, knots, k=1.0, ends=None, closed=False):
        rs = runs(knots, closed)
        return getattr(self, self.kind)(rs, k, ends or self.ends, closed)
    def felt(self, rs, k, ends, closed):
        a, b = self.a * k, self.b * k; c, s = math.cos(self.angle), math.sin(self.angle); f = a / b; q = turned(as_path(rs, closed), c, -s * f, s, c * f)
        q.stroke(a, LineCap.ROUND_CAP, LineJoin.ROUND_JOIN, 6); q.convertConicsToQuads(.4); return tidy(turned(q, c, s, -s / f, c / f))
    def brush(self, rs, k, ends, closed):
        a, b = self.a * k / 2, self.b * k / 2; f = a / b; e = cmath.exp(-1j * self.angle); put = lambda z: (lambda w: w.real + 1j * w.imag * f)(z * e); back = lambda w: (w.real + 1j * w.imag / f) / e
        ts = np.linspace(0, 1, 41); dense = []
        for r in rs:
            q = np.concatenate([(x[0] * (1 - ts) ** 3 + 3 * x[1] * ts * (1 - ts) ** 2 + 3 * x[2] * ts ** 2 * (1 - ts) + x[3] * ts ** 3)[(1 if i else 0):] for i, x in enumerate(r)]); dense.append(q)
        lengths = [np.concatenate([[0], np.cumsum(np.abs(np.diff(q)))]) for q in dense]; whole = sum(x[-1] for x in lengths); at = 0; out = []; r0, l0, r1, l1 = ends
        l0, l1 = min(l0, whole * .45), min(l1, whole * .45); ease = lambda t: np.sin(np.clip(t, 0, 1) * math.pi / 2)
        for i, (q, s) in enumerate(zip(dense, lengths)):
            s = s + at; at = s[-1]; press = np.ones(len(q)) if closed else np.minimum(r0 + (1 - r0) * ease(s / max(l0, 1)), r1 + (1 - r1) * ease((whole - s) / max(l1, 1)))
            w = np.array([put(z) for z in q]); r = a * press; d = np.gradient(w); sp = np.abs(d); d = d / np.where(sp > 0, sp, 1); dr = np.clip(np.gradient(r) / np.where(sp > 0, sp, 1), -.9, .9)
            n1 = -dr * d + 1j * d * np.sqrt(1 - dr * dr); n2 = -dr * d - 1j * d * np.sqrt(1 - dr * dr)
            def cap(c, rad, u, v):                 # round the end from u to v, the short way that leads outwards
                x0 = cmath.phase(u); x1 = cmath.phase(v / u); x1 = x1 - 2 * math.pi if x1 > 0 else x1; g = np.linspace(0, x1, 24); return c + rad * np.exp(1j * (x0 + g))
            left = unlooped(w + r * n1); right = unlooped((w + r * n2)[::-1])
            tip = cap(w[-1], r[-1], n1[-1], n2[-1]); tail = cap(w[0], r[0], n2[0], n1[0])
            out.append(outline_of([np.array([back(z) for z in x]) for x in left + [tip] + right + [tail]]))
        return joined(out)
    def nib(self, rs, k, ends, closed):
        a, b = self.a * k / 2, self.b * k / 2; e = cmath.exp(1j * self.angle); foot = [e * complex(x, y) for x, y in ((-a, -b), (a, -b), (a, b), (-a, b))]; pts = []
        for r in rs:
            q = [r[0][0]]
            for x in r:
                d0, d1 = x[1] - x[0], x[3] - x[2]; bend = abs(cmath.phase((x[2] - x[1]) / d0)) + abs(cmath.phase(d1 / (x[2] - x[1]))) if abs(d0) > 1e-6 and abs(d1) > 1e-6 and abs(x[2] - x[1]) > 1e-6 else 0
                m = max(1, round(bend / 1.05)); q += [x[0] * (1 - t) ** 3 + 3 * x[1] * t * (1 - t) ** 2 + 3 * x[2] * t * t * (1 - t) + x[3] * t ** 3 for t in [(i + 1) / m for i in range(m)]]
            pts += q if not pts else q[1:]
        return joined([hull([p + f for p in (pts[i], pts[i + 1]) for f in foot]) for i in range(len(pts) - 1)])

def hull(points):
    p = sorted({(round(z.real, 3), round(z.imag, 3)) for z in points})
    def half(ps):
        h = []
        for q in ps:
            while len(h) > 1 and (h[-1][0] - h[-2][0]) * (q[1] - h[-2][1]) - (h[-1][1] - h[-2][1]) * (q[0] - h[-2][0]) <= 0: h.pop()
            h.append(q)
        return h
    return poly(half(p)[:-1] + half(p[::-1])[:-1])

# ----------------------------------------------------------- a hand's alphabet

class Hand(Drawing):
    """A letter drawn with the style's own tool; what the common bones draw
    with lines is drawn with it too."""
    def s(self, *knots, k=1.0, ends=None, closed=False):
        p = self.p.tool.stroke(list(knots), k, ends, closed); self.ink.append(p); return p
    def blob(self, *knots): p = tidy(as_path(runs(list(knots), True), True)); self.ink.append(p); return p
    def dots(self): return "dotAt" not in self.__dict__
    def dotAt(self, x, y, size=None):
        own = getattr(self.p, "ownDot", None)
        if own: self.ink.append(own(x, y, size or self.wide * self.p.dotSize))
        else: super().dotAt(x, y, size)

def alphabet_of(style):
    """The common alphabet's maker, with this file's drawing hand and marks."""
    keep = letters.Drawing, letters.mark; letters.Drawing = getattr(style, "hand", Hand)
    if getattr(style, "marks", None): letters.mark = style.marks
    try:
        out = letters.alphabet(style); s, sides = letters.drawn(style, "g"); g = letters.Drawing(style); letters.mark(g, "acute", False)
        a, _b, b, _t = s.bounds; l = style.side * letters.SIDES[sides[0]] - a; both_ = plus(s, turned(g.shape(), 1, 0, 0, 1, (a + b) / 2, style.X + 45)); out["ģ"] = letters.finish(turned(both_, 1, 0, 0, 1, l, 0), style, "ģ"), out["g"][1]
        return out
    finally: letters.Drawing, letters.mark = keep

def dense(knots, closed=False):
    t = np.linspace(0, 1, 30)[:, None]; out = []
    for r in runs(knots, closed):
        for a, b, c, d in r: out.append((a * (1 - t) ** 3 + 3 * b * t * (1 - t) ** 2 + 3 * c * t * t * (1 - t) + d * t ** 3).ravel())
    return np.concatenate(out)

def meeting(ss, near=30):
    """The strokes, their ends put on the middle of the stroke they run into:
    an end just beside it would show as a bump."""
    lines = [dense(q) for q in ss]; out = []
    for i, q in enumerate(ss):
        q = list(q)
        for end in (0, -1):
            z = complex(q[end][0], q[end][1]); best_ = None
            for j, l in enumerate(lines):
                if j == i:
                    s_ = np.concatenate([[0], np.cumsum(np.abs(np.diff(l)))]); l = l[(s_ if end == 0 else s_[-1] - s_) > 160]
                elif abs(z - l[0]) < near or abs(z - l[-1]) < near: l = np.array([l[0], l[-1]])
                if len(l):
                    k = int(np.abs(l - z).argmin()); d = abs(l[k] - z)
                    if d < near and (best_ is None or d < best_[0]): best_ = d, l[k]
            if best_: q[end] = (float(best_[1].real), float(best_[1].imag), *q[end][2:])
        out.append(tuple(q))
    return out

def strokes(table, wider=lambda c: 1.0, table_meets=True):
    """{character: (sides, stroke, stroke, …)} as drawing functions."""
    def one(c, sides, ss):
        w = wider(c); ss = [tuple((k[0] * w, *k[1:]) if isinstance(k, tuple) else k for k in q) if q[0] != 'dot' else (q[0], q[1] * w, q[2]) for q in ss]
        plain = [i for i, q in enumerate(ss) if q[0] != "dot" and not (isinstance(q[0], dict) and "closed" in q[0])]
        if table_meets:
            fixed = meeting([ss[i][1:] if isinstance(ss[i][0], dict) else ss[i] for i in plain])
            for i, q in zip(plain, fixed): ss[i] = (ss[i][0], *q) if isinstance(ss[i][0], dict) else q
        def f(g):
            for q in ss:
                if q[0] == "dot": g.dotAt(q[1], q[2])
                elif isinstance(q[0], dict): g.s(*q[1:], **{**q[0], "k": q[0].get("k", 1) * (getattr(g.p, "smallPen", 1) if c.islower() else 1)})
                else: g.s(*q)
            return sides
        return f
    return {c: one(c, v[0], v[1:]) for c, v in table.items()}

# ---------------------------------------------------------------- the felt pen

MARKER = strokes({
    "0": ("oo", [(200, 652, 178), (46, 372, -91), (196, 48, 0), (360, 336, 91), (200, 652, 178)]),
    "1": ("oo", [(70, 515), (236, 655), _, (222, 45)]),
    "2": ("oo", [(42, 520), (200, 652), (342, 495), (200, 235), (30, 58), _, (385, 66)]),
    "3": ("oo", [(48, 590), (205, 652), (330, 512), (168, 368), _, (360, 212), (195, 48), (25, 118)]),
    "4": ("oo", [(165, 655), (30, 250), _, (398, 262)], [(300, 470), (272, 40)]),
    "5": ("oo", [(84, 648), (62, 350), _, (215, 415), (360, 232), (200, 48), (22, 110)], [(84, 648), (372, 656)]),
    "6": ("oo", [(300, 655), (110, 440), (52, 205), (200, 48), (352, 210), (215, 372), (66, 250)]),
    "7": ("oo", [(28, 636), (368, 642), _, (235, 330), (168, 42)], [(112, 328), (335, 344)]),
    "8": ("oo", [(338, 560), (200, 652), (78, 522), (205, 365), (352, 200), (198, 48), (46, 190), (205, 365), (332, 515), (300, 620)]),
    "9": ("oo", [(338, 480), (195, 330), (50, 490), (195, 652), (340, 500), (232, 45)]),
    "A": ("dd", [(10, 45), (208, 655), _, (398, 45)], [(62, 222), (415, 240)]),
    "B": ("so", [(66, 648), (58, 48)], [(66, 648), (190, 652), (322, 520), (180, 366), (60, 356)], [(180, 366), (376, 212), (195, 50), (58, 48)]),
    "C": ("oo", [(392, 545), (238, 652), (48, 345), (225, 48), (405, 145)]),
    "D": ("so", [(72, 648), (64, 50)], [(72, 648), (180, 646, -4), (428, 350, -90), (170, 52, 183), (64, 50)]),
    "E": ("sd", [(345, 656), _, (68, 648), _, (58, 52), _, (358, 60)], [(62, 356), (306, 366)]),
    "F": ("sd", [(348, 656), _, (68, 648), _, (58, 42)], [(62, 340), (306, 350)]),
    "G": ("os", [(402, 550), (240, 652), (48, 340), (235, 48), (412, 170), (418, 298), _, (258, 292)]),
    "H": ("ss", [(66, 655), (58, 42)], [(402, 660), (398, 42)], [(18, 340), (446, 358)]),
    "I": ("ss", [(62, 655), (56, 45)]),
    "J": ("ds", [(262, 652), (258, 215), (135, 48), (12, 150)], [(122, 646), (352, 654)]),
    "K": ("sd", [(66, 655), (58, 42)], [(375, 652), (70, 288)], [(165, 398), (405, 45)]),
    "L": ("sd", [(68, 655), (58, 54), _, (358, 62)]),
    "M": ("ss", [(38, 45), (84, 650), _, (268, 215), _, (456, 655), _, (498, 45)]),
    "N": ("ss", [(58, 45), (62, 650), _, (398, 58), _, (404, 662)]),
    "O": ("oo", [(250, 652, 178), (48, 356, -91), (250, 48, 0), (468, 348, 91), (250, 652, 178)]),
    "P": ("so", [(66, 648), (56, 42)], [(66, 648), (195, 652), (348, 488), (200, 318), (60, 306)]),
    "Q": ("oo", [(250, 652, 178), (48, 356, -91), (250, 48, 0), (468, 348, 91), (250, 652, 178)], [(300, 214), (500, 4)]),
    "R": ("sd", [(66, 648), (56, 42)], [(66, 648), (192, 652), (340, 498), (190, 336), (60, 322)], [(190, 336), (400, 44)]),
    "S": ("oo", [(352, 565), (208, 652), (64, 512), (208, 356), (364, 192), (200, 48), (24, 130)]),
    "T": ("dd", [(214, 648), (208, 42)], [(4, 642), (430, 654)]),
    "U": ("ss", [(62, 655), (56, 235, -90), (220, 48, 0), (394, 245, 90), (400, 660)]),
    "V": ("dd", [(18, 655), (205, 48), _, (396, 662)]),
    "W": ("dd", [(18, 655), (150, 48), _, (302, 540), _, (452, 48), _, (590, 662)]),
    "X": ("dd", [(34, 655), (392, 42)], [(385, 660), (18, 42)]),
    "Y": ("dd", [(22, 652), (243, 322)], [(396, 662), (128, 42)]),
    "Z": ("dd", [(36, 644), (378, 652), _, (24, 54), _, (398, 62)]),
    "a": ("os", [(334, 352, 128), (200, 448), (46, 232), (162, 50), (332, 232, 58)], [(340, 452), (334, 46)]),
    "b": ("so", [(62, 712), (56, 48)], [(60, 262, 58), (220, 448), (372, 252), (208, 48), (58, 142, 130)]),
    "c": ("oo", [(328, 372), (200, 448), (46, 242), (195, 48), (342, 122)]),
    "d": ("os", [(334, 352, 128), (200, 448), (46, 232), (162, 50), (332, 232, 58)], [(342, 712), (334, 46)]),
    "e": ("oo", [(52, 238), (344, 262), _, (205, 448), (46, 235), (200, 48), (348, 126)]),
    "f": ("dd", [(292, 672), (208, 706), (122, 555, -91), (118, 45)], [(14, 430), (264, 442)]),
    "g": ("os", [(334, 352, 128), (200, 448), (46, 232), (162, 50), (332, 232, 58)], [(340, 452), (334, 10, -91), (180, -178), (40, -120)]),
    "h": ("ss", [(62, 712), (56, 45)], [(58, 262, 58), (212, 448), (328, 305, -90), (332, 45)]),
    "i": ("ss", [(58, 446), (54, 45)], ("dot", 62, 622)),
    "j": ("ss", [(140, 446), (136, 5, -91), (30, -175), (-55, -140)], ("dot", 146, 622)),
    "k": ("sd", [(62, 712), (56, 45)], [(312, 444), (68, 196)], [(146, 276), (336, 45)]),
    "l": ("sd", [(62, 712), (57, 160, -91), (118, 49, 0), (168, 66)]),
    "m": ("ss", [(58, 448), (54, 45)], [(56, 268, 58), (186, 448), (288, 315, -90), (288, 45)], [(288, 268, 58), (420, 448), (522, 310, -90), (526, 45)]),
    "n": ("ss", [(58, 448), (54, 45)], [(56, 262, 58), (208, 448), (324, 305, -90), (328, 45)]),
    "o": ("oo", [(196, 448, 178), (46, 254, -91), (192, 48, 0), (346, 246, 91), (196, 448, 178)]),
    "p": ("so", [(60, 450), (52, -190)], [(58, 262, 58), (220, 448), (372, 252), (208, 48), (56, 142, 130)]),
    "q": ("os", [(334, 352, 128), (200, 448), (46, 232), (162, 50), (332, 232, 58)], [(340, 452), (330, -190)]),
    "r": ("sd", [(58, 448), (54, 45)], [(56, 262, 58), (156, 424), (262, 432)]),
    "s": ("oo", [(284, 385), (168, 448), (56, 350), (168, 252), (296, 145), (158, 48), (22, 104)]),
    "t": ("dd", [(118, 612), (112, 160, -91), (185, 49, 0), (252, 76)], [(6, 436), (258, 448)]),
    "u": ("ss", [(58, 448), (54, 195, -90), (164, 48), (326, 222, 58)], [(332, 452), (330, 45)]),
    "v": ("dd", [(18, 448), (170, 48), _, (336, 454)]),
    "w": ("dd", [(18, 448), (128, 48), _, (252, 370), _, (374, 48), _, (486, 454)]),
    "x": ("dd", [(30, 448), (322, 42)], [(316, 452), (12, 42)]),
    "y": ("dd", [(22, 448), (182, 66)], [(346, 456), (88, -190)]),
    "z": ("dd", [(30, 438), (310, 446), _, (22, 56), _, (330, 64)]),
    "ß": ("so", [(60, 45), (62, 540), (196, 706), (316, 575), (196, 410), _, (366, 222), (240, 48), (150, 66)]),
    "&": ("oo", [(440, 48), (96, 530), (200, 652), (304, 532), (14, 184), (176, 48), (440, 300)]),
    "?": ("oo", [(30, 545), (175, 652), (312, 500), (165, 330), (150, 230)], ("dot", 150, 62)),
}, lambda c: 1.07)

def fitted(style, c, draw):
    """A letter the common maker draws by itself, drawn by this hand."""
    g = style.hand(style); sides = draw(g); s = g.shape(); a, _b, b, _t = s.bounds; l, r = [style.side * letters.SIDES[k] for k in sides]
    return letters.finish(turned(s, 1, 0, 0, 1, l - a, 0), style, c), b - a + l + r

def make(style):
    out = alphabet_of(style)
    for c, like in (("j", "i"), ("ĵ", "i")):        # its hook hangs under the letter before
        if c in out: p, _w = out[c]; w = out[like][1]; out[c] = turned(p, 1, 0, 0, 1, out[like][0].bounds[2] - p.bounds[2], 0), w
    if "ß" in style.letters: out["ß"] = fitted(style, "ß", style.letters["ß"])
    return out
# -------------------------------------------------------------- the flat brush

DOWN = dict(ends=(.42, 80, .62, 50))      # a full stroke pulled down
FLY = dict(ends=(.25, 120, .16, 190))     # one that flies in and out
OUT = dict(ends=(.55, 60, .14, 130))      # one that leaves by a thin tail
RING = dict(closed=True)                  # round and back into itself
def st(kind, *knots, k=1.0): return ({**kind, 'k': k}, *knots)

BRUSH = strokes({
    "0": ("oo", st(RING, (180, 648, 180), (42, 330, -90), (172, 48, 0), (318, 366, 90))),
    "1": ("oo", st(dict(ends=(.2, 130, .62, 50)), (52, 500), (214, 648), _, (196, 40))),
    "2": ("oo", st(dict(ends=(.35, 120, .9, 10)), (44, 505), (184, 650), (304, 510), (170, 240), (12, 66)), st(OUT, (12, 66), (130, 92), (258, 46), (372, 112))),
    "3": ("oo", st(dict(ends=(.35, 110, .9, 10)), (56, 560), (196, 650), (302, 528), (150, 366)), st(OUT, (150, 366), (320, 215), (160, 46), (4, 108))),
    "4": ("oo", st(dict(ends=(.5, 70, .22, 120)), (236, 655), (8, 232), _, (180, 226), (392, 262)), st(DOWN, (292, 470), (256, 8))),
    "5": ("oo", st(dict(ends=(.9, 10, .9, 10)), (116, 624), (78, 372)), st(OUT, (78, 372), (206, 402), (322, 235), (170, 46), (2, 100)), st(dict(ends=(.9, 10, .14, 130)), (116, 624), (240, 614), (380, 676))),
    "6": ("oo", st(dict(ends=(.2, 150, .3, 90)), (318, 655), (130, 480), (42, 205), (170, 46), (314, 210), (200, 356), (70, 232))),
    "7": ("oo", st(dict(ends=(.25, 110, .62, 50)), (18, 560), (130, 640), (240, 606), (362, 644), _, (208, 330), (128, 22))),
    "8": ("oo", st(RING, (208, 650, 180), (84, 520, -90), (190, 356), (314, 188, -90), (166, 46, 180), (36, 178, 90), (190, 356), (326, 526, 90))),
    "9": ("oo", st(dict(ends=(.4, 90, .4, 80)), (316, 566), (206, 650), (56, 462), (150, 330), (304, 480)), st(dict(ends=(.5, 60, .18, 170)), (328, 632), (296, 350), (96, 24))),
    "A": ("dd", st(dict(ends=(.2, 170, .14, 120)), (-34, 36), (120, 250), (272, 655), _, (312, 130), (366, 48), (436, 100)), st(dict(ends=(.4, 60, .5, 60)), (74, 206), (300, 236))),
    "B": ("so", st(DOWN, (108, 640), (78, 48)), st(dict(ends=(.2, 130, .9, 10)), (-6, 552), (190, 652), (322, 526), (170, 364)), st(OUT, (170, 364), (352, 214), (176, 46), (-6, 90))),
    "C": ("oo", st(dict(ends=(.55, 70, .14, 150)), (372, 520), (262, 652), (44, 310), (190, 46), (378, 172))),
    "D": ("so", st(DOWN, (112, 636), (76, 52)), st(dict(ends=(.2, 130, .3, 130)), (-10, 560), (190, 652), (404, 370, -91), (180, 46), (-6, 92))),
    "E": ("sd", st(OUT, (104, 636), (62, 150), (170, 48), (342, 128)), st(OUT, (20, 570), (150, 636), (350, 654)), st(OUT, (78, 340), (180, 362), (296, 372))),
    "F": ("sd", st(dict(ends=(.55, 60, .25, 150)), (122, 630), (86, 180), (-4, 30)), st(FLY, (-6, 548), (130, 640), (250, 612), (394, 668)), st(OUT, (90, 336), (190, 352), (306, 370))),
    "G": ("os", st(dict(ends=(.55, 70, .5, 60)), (376, 530), (262, 652), (44, 310), (180, 46), (334, 170)), st(dict(ends=(.4, 60, .16, 160)), (228, 292), (372, 316), _, (330, 90), (250, -70))),
    "H": ("ss", st(DOWN, (110, 652), (66, 40)), st(OUT, (404, 664), (362, 130), (400, 46), (474, 100)), st(FLY, (-6, 306), (180, 340), (440, 366))),
    "I": ("ss", st(DOWN, (92, 655), (56, 42))),
    "J": ("ds", st(dict(ends=(.6, 50, .16, 170)), (276, 636), (240, 150), (110, -20), (-30, 60)), st(FLY, (70, 560), (200, 636), (400, 662))),
    "K": ("sd", st(DOWN, (110, 655), (66, 40)), st(FLY, (408, 672), (250, 440), (84, 316)), st(OUT, (176, 374), (290, 110), (360, 48), (440, 104))),
    "L": ("sd", st(dict(ends=(.5, 70, .16, 170)), (110, 660), (54, 80), _, (180, 90), (270, 50), (384, 126))),
    "M": ("ss", st(dict(ends=(.18, 170, .14, 120)), (-24, 40), (58, 230), (112, 650), _, (242, 170), _, (440, 660), _, (438, 130), (478, 48), (548, 100))),
    "N": ("ss", st(dict(ends=(.18, 170, .2, 170)), (-24, 40), (56, 230), (100, 650), _, (318, 60), _, (392, 420), (444, 690))),
    "O": ("oo", st(RING, (232, 650, 180), (42, 330, -90), (208, 46, 0), (404, 366, 90))),
    "P": ("so", st(DOWN, (110, 636), (70, 30)), st(dict(ends=(.2, 130, .3, 100)), (-6, 540), (196, 654), (348, 510), (196, 320), (96, 322))),
    "Q": ("oo", st(RING, (232, 650, 180), (42, 330, -90), (208, 46, 0), (404, 366, 90)), st(OUT, (196, 200), (310, 40), (470, 0))),
    "R": ("sd", st(DOWN, (110, 636), (70, 40)), st(dict(ends=(.2, 130, .9, 10)), (-6, 540), (196, 654), (334, 520), (170, 344)), st(OUT, (170, 344), (286, 110), (356, 48), (436, 104))),
    "S": ("oo", st(dict(ends=(.5, 80, .16, 150)), (350, 548), (240, 652), (84, 520), (200, 358), (312, 200), (160, 46), (-10, 120))),
    "T": ("dd", st(dict(ends=(.6, 50, .55, 60)), (226, 620), (180, 36)), st(FLY, (-14, 548), (130, 640), (270, 612), (450, 672))),
    "U": ("ss", st(dict(ends=(.3, 100, .5, 60)), (62, 640), (36, 240), (150, 46), (350, 330), (400, 650)), st(OUT, (400, 655), (352, 140), (392, 46), (466, 100))),
    "V": ("dd", st(dict(ends=(.4, 90, .16, 190)), (30, 640), (84, 560), (140, 50), _, (300, 330), (420, 690))),
    "W": ("dd", st(dict(ends=(.4, 90, .16, 190)), (30, 640), (72, 560), (116, 50), _, (304, 560), _, (350, 50), _, (500, 330), (610, 690))),
    "X": ("dd", st(dict(ends=(.4, 90, .14, 140)), (40, 620), (120, 610), (300, 80), (420, 100)), st(FLY, (420, 672), (220, 350), (-20, 32))),
    "Y": ("dd", st(dict(ends=(.4, 90, .9, 10)), (30, 640), (70, 440), (216, 336)), st(dict(ends=(.35, 90, .3, 150)), (420, 672), (232, 340), (120, 36))),
    "Z": ("dd", st(dict(ends=(.25, 110, .9, 10)), (30, 560), (150, 640), (260, 610), (384, 648), _, (0, 62)), st(OUT, (0, 62), (150, 96), (270, 46), (410, 122))),
    "a": ("os", st(dict(ends=(.4, 90, .35, 90)), (300, 344, 128), (206, 424), (42, 190), (122, 46), (284, 226, 58)), st(OUT, (318, 430), (276, 130), (322, 46), (404, 118))),
    "b": ("so", st(dict(ends=(.4, 80, .35, 110)), (116, 712), (52, 180), (148, 46), (308, 250), (212, 424), (74, 250))),
    "c": ("oo", st(dict(ends=(.55, 60, .14, 140)), (290, 340), (206, 424), (42, 190), (140, 46), (306, 142))),
    "d": ("os", st(dict(ends=(.4, 90, .35, 90)), (300, 344, 128), (206, 424), (42, 190), (122, 46), (284, 226, 58)), st(OUT, (356, 712), (276, 140), (322, 46), (404, 118))),
    "e": ("oo", st(dict(ends=(.4, 60, .14, 140)), (56, 214), (190, 268), (292, 366, 84), (210, 428, 180), (42, 200), (150, 46), (316, 146))),
    "f": ("dd", st(dict(ends=(.4, 90, .2, 170)), (366, 640), (276, 706), (166, 420), (100, 40), (-20, -170)), st(FLY, (24, 370), (150, 404), (312, 428))),
    "g": ("os", st(dict(ends=(.4, 90, .35, 90)), (300, 344, 128), (206, 424), (42, 190), (122, 46), (284, 226, 58)), st(dict(ends=(.55, 60, .16, 180)), (318, 430), (258, 20), (120, -176), (-40, -100))),
    "h": ("ss", st(DOWN, (112, 712), (42, 40)), st(dict(ends=(.22, 130, .14, 120)), (56, 170, 66), (218, 422), (276, 300), (252, 110), (300, 46), (378, 116))),
    "i": ("ss", st(OUT, (84, 430), (44, 140), (90, 46), (170, 116)), ("dot", 112, 598)),
    "j": ("ss", st(dict(ends=(.55, 60, .16, 180)), (170, 430), (112, 20), (-20, -176), (-170, -100)), ("dot", 200, 598)),
    "k": ("sd", st(DOWN, (112, 712), (42, 40)), st(dict(ends=(.22, 130, .9, 10)), (60, 170, 66), (220, 420), (270, 320), (120, 226)), st(OUT, (120, 226), (220, 90), (280, 46), (356, 110))),
    "l": ("ss", st(OUT, (118, 712), (46, 140), (92, 46), (172, 116))),
    "m": ("ss", st(DOWN, (84, 428), (42, 40)), st(dict(ends=(.22, 130, .6, 50)), (56, 170, 66), (206, 422), (256, 300), (232, 40)), st(dict(ends=(.22, 130, .14, 120)), (246, 170, 66), (398, 422), (450, 300), (426, 110), (474, 46), (552, 116))),
    "n": ("ss", st(DOWN, (84, 428), (42, 40)), st(dict(ends=(.22, 130, .14, 120)), (56, 170, 66), (216, 422), (270, 300), (246, 110), (294, 46), (372, 116))),
    "o": ("oo", st(RING, (186, 424, 180), (42, 226, -90), (142, 46, 0), (288, 244, 90))),
    "p": ("so", st(DOWN, (84, 440), (8, -190)), st(dict(ends=(.22, 130, .3, 90)), (52, 170, 66), (210, 424), (300, 260), (140, 46), (44, 110))),
    "q": ("os", st(dict(ends=(.4, 90, .35, 90)), (300, 344, 128), (206, 424), (42, 190), (122, 46), (284, 226, 58)), st(DOWN, (318, 430), (236, -190))),
    "r": ("sd", st(DOWN, (84, 428), (42, 40)), st(dict(ends=(.22, 130, .5, 50)), (56, 170, 66), (180, 400), (278, 404))),
    "s": ("oo", st(dict(ends=(.5, 70, .16, 130)), (268, 356), (188, 424), (80, 336), (170, 236), (246, 136), (128, 46), (-8, 98))),
    "t": ("dd", st(OUT, (164, 600), (92, 150), (138, 46), (232, 116)), st(FLY, (10, 366), (130, 402), (290, 426))),
    "u": ("ss", st(dict(ends=(.4, 80, .35, 90)), (78, 428), (38, 160), (120, 46), (282, 220, 58)), st(OUT, (316, 430), (268, 130), (314, 46), (394, 116))),
    "v": ("dd", st(dict(ends=(.4, 80, .2, 130)), (30, 410), (80, 380), (124, 50), _, (290, 260), (300, 440))),
    "w": ("dd", st(dict(ends=(.4, 80, .2, 130)), (30, 410), (74, 370), (106, 50), _, (260, 360), _, (300, 50), _, (450, 260), (462, 440))),
    "x": ("dd", st(dict(ends=(.4, 80, .14, 120)), (30, 400), (100, 400), (220, 66), (330, 106)), st(FLY, (330, 444), (170, 236), (-20, 26))),
    "y": ("dd", st(dict(ends=(.4, 80, .35, 90)), (78, 428), (38, 160), (120, 46), (282, 220, 58)), st(dict(ends=(.55, 60, .16, 180)), (316, 430), (250, 10), (110, -176), (-46, -100))),
    "z": ("dd", st(dict(ends=(.3, 90, .9, 10)), (26, 352), (120, 416), (296, 412), _, (-6, 56)), st(OUT, (-6, 56), (120, 84), (210, 46), (324, 114))),
    "ß": ("so", st(dict(ends=(.3, 120, .2, 120)), (-10, -150), (70, 200), (150, 640), (270, 690), (310, 560), (170, 390)), st(OUT, (170, 390), (320, 230), (220, 50), (100, 80))),
    "&": ("oo", st(dict(ends=(.35, 90, .98, 10)), (440, 48), (112, 520), (212, 652), (308, 532, -100)), st(dict(ends=(.98, 10, .3, 120)), (308, 532, -100), (16, 176), (168, 46), (450, 304))),
    "?": ("oo", st(dict(ends=(.4, 90, .5, 60)), (40, 540), (190, 652), (310, 520), (150, 330), (132, 210)), ("dot", 120, 62)),
    "-": ("oo", st(FLY, (-10, 236), (110, 262), (240, 274))), "–": ("oo", st(FLY, (-10, 236), (170, 262), (370, 276))),
    "/": ("dd", st(dict(ends=(.4, 90, .3, 120)), (250, 700), (0, -40))),
    "%": ("oo", *[st(RING, (x + 62, y + 210, 180), (x, y + 96, -90), (x + 58, y, 0), (x + 122, y + 112, 90), k=.55) for x, y in ((20, 420), (290, 32))], st(dict(ends=(.4, 90, .3, 120)), (360, 660), (56, 30), k=.6)),
    "@": ("oo", st(dict(ends=(.5, 60, .5, 60)), (350, 420), (262, 440), (160, 250), (226, 150), (330, 270), k=.62), st(dict(ends=(.5, 60, .3, 160)), (360, 440), (330, 180), (420, 140), (520, 340), (320, 640), (44, 290), (230, -70), (440, -30), k=.62)),
    "!": ("ss", st(dict(ends=(.7, 60, .3, 120)), (92, 660), (36, 220)), ("dot", 16, 62)),
}, lambda c: 1.2 if c.islower() else 1.12)

# ---------------------------------------------------------------- the broad nib

def up(x, top, low=65, lead=46, foot=46):
    """An upright stroke with a broken head and a broken foot."""
    return [(x - lead, top - 4), _, (x, top - 54)] * (lead > 0) + [(x, top)] * (lead == 0) + [_] + ([(x, low + 54), _, (x + foot, low + 4)] if foot else [(x, low)])
def zig(*pts): return [q for p in pts for q in (p, _)][:-1]
LOW = 452                                    # where the nib stands at the top of small letters
BOWL = zig((232, 345), (118, 452), (0, 345), (0, 165), (108, 65), (232, 175))
SCRIBE = strokes({
    "0": ("oo", zig((122, 638), (6, 532), (6, 168), (118, 62)), zig((122, 638), (238, 532), (238, 168), (118, 62))),
    "1": ("oo", zig((6, 520), (134, 636)), up(134, 640, 62, 0, 40)),
    "2": ("oo", zig((6, 512), (116, 636), (232, 530), (232, 430), (14, 130)), zig((10, 134), (92, 66), (176, 66), (262, 144))),
    "3": ("oo", zig((8, 520), (118, 638), (222, 540), (222, 446), (112, 360), (238, 250), (238, 166), (124, 62), (2, 172))),
    "4": ("oo", zig((136, 646), (8, 420), (8, 310), (84, 232), (306, 232)), zig((214, 440), (214, 119), (260, 69))),
    "5": ("oo", zig((262, 612), (34, 612), (34, 400)), zig((34, 400), (122, 452), (238, 344), (238, 166), (124, 62), (2, 172))),
    "6": ("oo", zig((240, 556), (130, 638), (6, 520), (6, 168), (118, 62), (238, 172), (238, 300), (130, 400), (6, 296))),
    "7": ("oo", zig((-4, 560), (54, 612), (250, 612), (112, 330), (112, 62))),
    "8": ("oo", zig((122, 638), (12, 540), (12, 462), (234, 262), (234, 164), (122, 62), (6, 164), (6, 262), (228, 462), (228, 540), (122, 638))),
    "9": ("oo", zig((238, 404), (114, 300), (6, 400), (6, 528), (126, 638), (238, 532), (238, 180), (114, 62), (4, 144))),
    "a": ("os", zig((14, 372), (104, 452), (222, 352)), up(222, 380, 65, 0, 46), zig((222, 276), (104, 276), (6, 196), (6, 150), (96, 65), (222, 176))),
    "b": ("so", zig((-46, 696), (0, 646), (0, 165), (110, 62), (226, 172), (226, 345), (118, 452), (0, 345))),
    "c": ("oo", zig((222, 356), (120, 452), (0, 345), (0, 165), (108, 62), (222, 168))),
    "d": ("os", BOWL, up(232, 700, 65, 46, 46)),
    "e": ("oo", zig((6, 224), (214, 296), (214, 360), (118, 452), (0, 345), (0, 165), (108, 62), (222, 168))),
    "f": ("dd", zig((262, 600), (176, 694), (92, 590), (92, 62)), zig((0, 418), (220, 418))),
    "g": ("os", BOWL, zig((186, 448), (232, 398), (232, -70), (110, -180), (-6, -76))),
    "h": ("ss", up(0, 700, 65, 46, 0), zig((0, 345), (112, 452), (224, 345), (224, 119), (270, 69))),
    "i": ("ss", up(0, LOW), ("dot", 4, 624)),
    "j": ("ss", zig((-46, 448), (0, 398), (0, -70), (-110, -176)), ("dot", 4, 624)),
    "k": ("sd", up(0, 700, 65, 46, 0), zig((14, 240), (214, 440)), zig((90, 296), (206, 120), (258, 71))),
    "l": ("ss", up(0, 700)),
    "m": ("ss", up(0, LOW, 65, 46, 0), zig((0, 345), (108, 452), (216, 345), (216, 65)), zig((216, 345), (324, 452), (432, 345), (432, 119), (478, 69))),
    "n": ("ss", up(0, LOW, 65, 46, 0), zig((0, 345), (112, 452), (224, 345), (224, 119), (270, 69))),
    "o": ("oo", zig((112, 452), (0, 345), (0, 165), (108, 62), (222, 172), (222, 345), (112, 452))),
    "p": ("so", up(0, LOW, -190, 46, 0), zig((0, 110), (110, 62), (226, 172), (226, 345), (118, 452), (0, 345))),
    "q": ("os", BOWL, zig((186, 448), (232, 398), (232, -190))),
    "r": ("sd", up(0, LOW, 65, 46, 46), zig((0, 345), (104, 452), (184, 384))),
    "s": ("oo", ({"k": .84}, *zig((212, 366), (112, 458), (4, 362), (212, 158), (104, 56), (-6, 152)))),
    "t": ("dd", zig((84, 590), (84, 165), (176, 65), (240, 126)), zig((0, 418), (212, 418))),
    "u": ("ss", zig((-46, 448), (0, 398), (0, 165), (104, 65), (224, 176)), up(224, LOW)),
    "v": ("dd", zig((-46, 448), (0, 398), (0, 190), (112, 62), (222, 172), (222, 360), (150, 440))),
    "w": ("dd", zig((-46, 448), (0, 398), (0, 180), (108, 62), (212, 172), (212, 440)), zig((212, 180), (320, 62), (424, 172), (424, 360), (352, 440))),
    "x": ("dd", zig((0, 446), (52, 408), (180, 108), (236, 71)), zig((234, 440), (150, 330), (80, 190), (-6, 76))),
    "y": ("dd", zig((-46, 448), (0, 398), (0, 165), (104, 65), (224, 176)), zig((178, 448), (224, 398), (224, -40), (90, -184))),
    "z": ("dd", zig((0, 418), (212, 418), (6, 130)), zig((4, 130), (80, 70), (150, 70), (228, 142))),
    "A": ("dd", zig((14, 540), (110, 638), (236, 520)), zig((236, 640), (236, 109), (274, 71)), zig((110, 638), (40, 330), (40, 170), (-40, 76)), zig((40, 290), (236, 290))),
    "B": ("so", zig((-46, 636), (0, 586), (0, 172), (124, 62)), zig((0, 540), (112, 638), (226, 540), (226, 446), (112, 360), (242, 250), (242, 166), (124, 62)), zig((112, 360), (0, 360))),
    "C": ("oo", zig((252, 540), (142, 638), (0, 512), (0, 178), (126, 62), (256, 180))),
    "D": ("so", zig((-46, 636), (0, 586), (0, 172), (124, 62)), zig((0, 540), (112, 638), (252, 512), (252, 184), (124, 62))),
    "E": ("sd", zig((240, 548), (142, 638), (0, 512), (0, 178), (126, 62), (246, 172)), zig((0, 352), (206, 352))),
    "F": ("sd", zig((-46, 636), (0, 586), (0, 109), (38, 71)), zig((0, 540), (92, 622), (160, 566), (246, 640)), zig((0, 340), (196, 340))),
    "G": ("os", zig((252, 540), (142, 638), (0, 512), (0, 178), (126, 62), (252, 178), (252, 330)), zig((130, 330), (290, 330))),
    "H": ("ss", up(0, 640, 65, 46, 0), up(250, 640, 65, 46, 46), zig((0, 352), (250, 352))),
    "I": ("ss", up(0, 640)),
    "J": ("ds", zig((60, 612), (250, 612)), zig((206, 640), (206, 178), (90, 62), (-20, 166))),
    "K": ("sd", up(0, 640, 65, 46, 0), zig((10, 330), (150, 460), (150, 520), (262, 636)), zig((104, 420), (226, 260), (226, 109), (270, 71))),
    "L": ("sd", zig((-46, 636), (0, 586), (0, 130), (74, 66), (146, 66), (240, 150))),
    "M": ("ss", up(0, 640, 65, 46, 0), zig((0, 530), (112, 638), (222, 530), (222, 240)), zig((222, 530), (334, 638), (446, 530), (446, 109), (484, 71))),
    "N": ("ss", up(0, 640, 65, 46, 0), zig((0, 530), (112, 638), (246, 512), (246, 109), (284, 71))),
    "O": ("oo", zig((130, 638), (0, 520), (0, 180), (126, 62)), zig((130, 638), (258, 520), (258, 180), (126, 62))),
    "P": ("so", zig((-46, 636), (0, 586), (0, 62)), zig((0, 540), (112, 638), (240, 520), (240, 370), (124, 262), (0, 330))),
    "Q": ("oo", zig((130, 638), (0, 520), (0, 180), (126, 62)), zig((130, 638), (258, 520), (258, 180), (126, 62)), zig((150, 190), (300, 20))),
    "R": ("sd", zig((-46, 636), (0, 586), (0, 62)), zig((0, 540), (112, 638), (232, 530), (232, 420), (112, 326), (0, 326)), zig((112, 326), (232, 200), (232, 109), (276, 71))),
    "S": ("oo", zig((246, 540), (134, 638), (4, 530), (4, 460), (246, 266), (246, 172), (122, 62), (-6, 172))),
    "T": ("dd", zig((-20, 556), (56, 622), (150, 580), (266, 640)), zig((130, 590), (130, 109), (170, 71))),
    "U": ("ss", zig((-46, 636), (0, 586), (0, 178), (112, 62), (246, 190)), up(246, 640)),
    "V": ("dd", zig((-46, 636), (0, 586), (0, 210), (126, 62), (246, 184), (246, 520), (166, 620))),
    "W": ("dd", zig((-46, 636), (0, 586), (0, 180), (112, 62), (222, 172), (222, 590)), zig((222, 180), (334, 62), (446, 172), (446, 520), (366, 620))),
    "X": ("dd", zig((-6, 632), (52, 584), (208, 124), (272, 71)), zig((262, 632), (178, 480), (84, 220), (-6, 76))),
    "Y": ("dd", zig((-46, 636), (0, 586), (0, 430), (110, 330), (240, 450)), zig((206, 632), (240, 594), (240, 190), (110, 62), (0, 150))),
    "Z": ("dd", zig((-10, 560), (44, 612), (250, 612), (10, 130)), zig((6, 130), (86, 66), (166, 66), (258, 146))),
    "ß": ("so", zig((0, 62), (0, 580), (108, 690), (212, 590), (212, 510), (112, 420), (232, 300), (232, 166), (124, 62))),
    "&": ("oo", ({"k": .84}, *zig((320, 330), (120, 56), (-10, 172), (-10, 262), (212, 480), (212, 550), (116, 644), (10, 550), (10, 470), (260, 109), (330, 60)))),
    "?": ("oo", zig((0, 530), (108, 638), (222, 530), (222, 440), (104, 320), (104, 250)), ("dot", 104, 66)),
    "-": ("oo", zig((0, 250), (150, 250))), "–": ("oo", zig((0, 250), (300, 250))),
    "/": ("dd", zig((240, 700), (0, -30))), "!": ("ss", zig((0, 640), (0, 280)), ("dot", 0, 66)),
    "@": ("oo", ({"k": .56}, *zig((440, 20), (300, -50), (190, -50), (0, 130), (0, 480), (230, 660), (480, 470), (480, 230), (410, 160), (340, 230), (340, 440))), ({"k": .56}, *zig((340, 420), (240, 500), (140, 400), (140, 250), (230, 170), (340, 270)))),
    "%": ("oo", ({"k": .9}, (22, 582), (78, 530)), ({"k": .9}, (322, 160), (378, 108)), ({"k": .62}, *zig((352, 660), (48, 30)))),
}, lambda c: 1.12 if c.isdigit() else 1.05, table_meets=False)

# ------------------------------------------------------ symbols, drawn by hand

U = 1000 / 24
BOLT = ((14.2, 2.4), (6.2, 13.4), (11.2, 13.2), (9.6, 21.8), (17.8, 10.2), (12.8, 10.4))

class Kit:
    """The few things a hand needs for symbols, on 24 by 24 squares. Each style
    has its own; `lean` is how far its symbols lean."""
    most = 945; lean = .07; gap = 1.2; pen = 2.7; wide = 1.0
    def __init__(self, g): self.g = g; self.tool = g.p.symbolTool
    def at(self, k): return None if k is None else (*self.g.place(k[0], k[1]), *k[2:])
    def lit(self, p, on=True): (self.g.ink if on else self.g.dim).append(p); return p
    def cut(self, p): self.g.cut(p)
    def room(self, p, gap=None): return sy.grown(p, (gap or self.gap) * U)
    def over(self, p, gap=None): self.cut(self.room(p, gap)); return self.lit(p)
    def pull(self, *knots, k=1.0, ends=None, closed=False): return self.tool.stroke([self.at(q) for q in knots], k * self.wide, ends, closed)
    def line(self, *knots, on=True, **more): return self.lit(self.pull(*knots, **more), on)
    def thin(self, *knots, w=1.6):
        """A line that is cut out of a solid part."""
        q = as_path(runs([self.at(k) for k in knots])); q.stroke(w * U, LineCap.ROUND_CAP, LineJoin.ROUND_JOIN, 6); return tidy(q)
    def smooth(self, *knots): return tidy(as_path(runs([self.at(q) for q in knots], True), True))
    def corners(self, *pts, r=.9): return sy.soft(poly([self.g.place(*q) for q in pts]), r * U)
    def disc(self, x, y, r): return self.smooth((x - r, y + .04 * r), (x + .05 * r, y - r), (x + r, y - .03 * r), (x - .04 * r, y + .99 * r))
    def dab(self, x, y, r=1.7): return self.disc(x, y, r)
    def hole(self, x, y, r): return oval(*self.g.place(x, y), r * U)
    bulge = .03
    def box(self, x0, y0, x1, y1, r=2.0):
        """A block with soft corners whose sides bulge a little."""
        b = min(x1 - x0, y1 - y0) * self.bulge; r = min(r, (x1 - x0) / 2.3, (y1 - y0) / 2.3); mx, my = (x0 + x1) / 2, (y0 + y1) / 2; b0 = b * .4
        return sy.soft(self.smooth((x0 + b0, y0 + b0), (mx, y0 - b0), (x1 - b0, y0 + b0), _, (x1 + b0, my), (x1 - b0, y1 - b0), _, (mx, y1 + b0), (x0 + b0, y1 - b0), _, (x0 - b0, my), (x0 + b0, y0 + b0), _), r * U)
    def bolt(self, x=12, y=12, k=1.0, r=.5): return self.corners(*[(x + (a - 12) * k, y + (b - 12) * k) for a, b in BOLT], r=r)
    def off(self): self.over(self.pull((3.2, 3.4), (20.8, 20.6), k=.9))
    def rays(self, x, y, r0, r1, k=.8, n=8, only=range(8)):
        for i in only:
            a = math.radians(360 / n * i + 2 * (i % 3 - 1)); e = r1 + .35 * (i % 2); self.line((x + r0 * math.cos(a), y + r0 * math.sin(a)), (x + e * math.cos(a), y + e * math.sin(a)), k=k, ends=(.7, 20, .6, 30))
    def moon(self): return sy.soft(minus(self.disc(11.4, 12.6, 9.6), self.disc(16.8, 7.6, 8.4)), .6 * U)
    def cloud(self, x=0, y=0, k=1.0):
        q = lambda a, b, *d: (12 + (a - 12) * k + x, 12 + (b - 12) * k + y, *d)
        return self.smooth(q(6.4, 19.6, 180), q(1.6, 15.0, 90), q(6.2, 10.4), _, q(6.2, 10.4), q(12.2, 4.4, 0), q(18.2, 10.0), _, q(18.2, 10.0), q(22.6, 14.8, -90), q(18.0, 19.6, 180), _)
    # The common ones; a style may build any of them its own way.
    def wifi(self, n):
        self.lit(self.dab(12, 19.0, 2.1), n > 0); self.line((6.0, 14.4), (12.1, 11.6), (18.2, 14.1), on=n > 1, k=1.08); self.line((1.9, 9.4), (12.1, 4.6), (22.1, 9.0), on=n > 2, k=1.08)
    def bluetooth(self, more):
        self.line((6.2, 7.0), _, (17.6, 16.6), _, (12, 21.6), _, (12.2, 2.4), _, (17.8, 7.2), _, (6.0, 17.2), k=.94)
        if more == "on": self.lit(self.dab(2.9, 12.1, 1.6)); self.lit(self.dab(21.2, 11.9, 1.6))
        if more == "off": self.off()
    def cone(self): return self.corners((1.4, 8.8), (5.4, 8.6), (10.9, 3.6), (11.1, 20.3), (5.5, 15.5), (1.4, 15.4), r=1.2)
    def volume(self, n):
        self.lit(self.cone())
        if n == 0: self.line((15.0, 8.6), (21.6, 15.4), k=.92); self.line((21.8, 8.4), (14.8, 15.6), k=.92); return
        for i, (x, y, b) in enumerate(((13.7, 3.0, 1.2), (16.7, 5.4, 2.0), (19.8, 7.8, 2.9))): self.line((x - .2, 12 - y), (x + b, 12.1), (x - .3, 12 + y), on=n > i, k=.78)
    def shell(self): return self.box(1.2, 5.4, 20.4, 18.6, 3.6)
    def nub(self): return self.pull((22.3, 10.2), (22.4, 13.8), k=.55)
    def battery(self, n, charging=False, none=False):
        body = self.shell(); x = self.g.place(1.2 + 19.2 * n / 10, 0)[0]; left = turned(rect(-600, -400, 0, 1200), 1, 0, self.level, 1, x - self.level * MIDDLE, 0)
        if n: self.lit(within(body, left) if n < 10 else body)
        if n < 10: self.lit(minus(body, left), False)
        self.lit(self.nub(), n > 9)
        if charging: self.over(self.bolt(10.8, 12, self.spark))
        if none: self.cut(joined([self.thin((8, 9.2), (13.6, 14.8), w=2), self.thin((13.6, 9.2), (8, 14.8), w=2)]))
    level = .12; spark = .92
    def bell(self, more):
        self.lit(sy.soft(self.smooth((2.6, 18.0), (5.0, 13.6), (5.8, 8.4), (12.0, 2.0, 0), (18.2, 8.2), (19.1, 13.4), (21.4, 17.8), _, (12, 18.5), (2.6, 18.0), _), .7 * U)); self.line((8.9, 21.0), (12, 22.0), (15.3, 20.8), k=.72)
        if more == "on": self.over(self.dab(18.8, 5.0, 3.5))
        if more == "off": self.off()
    def wired(self):
        self.lit(minus(self.box(1.6, 2.4, 22.4, 21.6, 3.8), self.corners((5.8, 17.8), (5.8, 10.0), (8.9, 10.0), (8.9, 6.8), (15.1, 6.8), (15.1, 10.0), (18.2, 10.0), (18.2, 17.8), r=.6))); [self.lit(self.thin((x, 14.4), (x, 18.6), w=1.5)) for x in (8.8, 12, 15.2)]
    def mic(self): self.lit(self.box(8.0, 1.2, 16.0, 14.0, 4)); self.line((4.6, 10.6), (12, 17.8, 0), (19.4, 10.4), k=.84); self.line((12, 17.8), (11.9, 22.0), k=.84)
    def clipboard(self):
        self.lit(self.box(3.6, 3.4, 20.4, 22.6, 3.0)); self.cut(joined([self.thin((8.0, 12.0), (12, 11.6), (16.0, 12.0), w=1.8), self.thin((8.0, 16.8), (13.4, 16.6), w=1.8)])); self.over(self.box(7.6, 1.2, 16.4, 6.4, 1.8))
    def arrow(self, n):
        t = {"up": 0, "right": 90, "down": 180, "left": 270}[n]; c, s = math.cos(math.radians(t)), math.sin(math.radians(t)); q = lambda x, y: (12 + x * c - y * s, 12 + x * s + y * c)
        self.line(q(-7.8, 4.0), _, q(.2, -3.8), _, q(7.9, 4.2), k=1.18)
    def plane(self): self.line((12, 3.0), (12.1, 21.0), k=1.35, ends=(.8, 40, .5, 200)); self.line((11.6, 8.6), (2.4, 14.8), k=1.15, ends=(1, 10, .5, 200)); self.line((12.4, 8.6), (21.6, 14.6), k=1.15, ends=(1, 10, .5, 200)); self.line((8.2, 21.6), _, (12, 18.8), _, (15.8, 21.4), k=.85)
    def mobile(self, n):
        for i in range(4): h = (4.8, 9.2, 13.9, 18.6)[i]; x = 1.4 + 5.6 * i; self.lit(self.box(x, 21.4 - h, x + 4.2, 21.4, 1.4), n > i)
    def key(self): self.lit(minus(self.disc(7.2, 12, 6.0), self.hole(6.4, 12, 2.0))); self.line((12, 12), _, (21.6, 11.8), _, (21.6, 15.4), k=.95); self.line((17.0, 12), (17.0, 15.0), k=.95)
    def lock(self): self.lit(self.box(3.6, 10.2, 20.4, 22.4, 2.8)); self.line((7.6, 11.4), (7.5, 7.4), (12, 2.8, 0), (16.5, 7.4), (16.5, 11.4), k=.95)
    def phones(self): self.line((3.6, 15.6), (3.4, 11.0), (12, 3.0, 0), (20.6, 11.0), (20.4, 15.6), k=.92); [self.lit(self.box(*b, 2.0)) for b in ((2.0, 13.0, 8.0, 22.0), (16.0, 13.0, 22.0, 22.0))]
    def drive(self): self.lit(self.box(4.6, 8.8, 19.4, 22.6, 2.8)); self.lit(minus(self.box(7.2, 1.4, 16.8, 7.7, 1.2), joined([self.hole(10.0, 4.6, .95), self.hole(14.0, 4.6, .95)])))
    def note(self): self.line((9.3, 18.0), (9.3, 5.6), k=.86); self.line((20.5, 16.0), (20.5, 3.6), k=.86); self.lit(self.corners((8.2, 4.2), (21.6, 1.8), (21.6, 7.4), (8.2, 9.8), r=1.0)); self.lit(self.dab(6.4, 18.2, 3.7)); self.lit(self.dab(17.4, 16.2, 3.7))
    def play(self): self.lit(self.corners((4.8, 2.0), (22.2, 11.8), (5.0, 22.0), r=1.7))
    def pause(self): [self.lit(self.box(x, 3.0, x + 5.8, 21.0, 2.0)) for x in (4.4, 13.8)]
    def phone(self): self.lit(minus(self.box(5.0, 1.2, 19.0, 22.8, 2.8), self.thin((10.2, 4.8), (13.8, 4.8))))
    def printer(self): paper = self.box(6.4, 13.8, 17.6, 22.6, 1.4); self.lit(self.box(6.4, 1.4, 17.6, 6.4, 1.2)); self.lit(minus(self.box(1.6, 7.6, 22.4, 18.8, 2.6), self.room(paper))); self.lit(paper)
    def update(self): self.lit(minus(self.disc(12, 12, 10.5), joined([self.thin((12, 6.4), (12, 16.6), w=2.2), self.thin((7.6, 12.4), _, (12, 16.8), _, (16.4, 12.4), w=2.2)])))
    def keyboard(self): self.lit(minus(self.box(1.2, 4.8, 22.8, 19.2, 3.0), joined([self.hole(x, 9.6, 1.2) for x in (5.7, 9.9, 14.1, 18.3)] + [self.thin((7.4, 14.6), (16.6, 14.6), w=1.9)])))
    def camera(self): self.lit(self.box(1.2, 5.2, 15.6, 18.8, 3.0)); self.lit(self.corners((16.9, 10.2), (23.0, 5.8), (23.0, 18.2), (16.9, 13.8), r=.8))
    def touchpad(self): self.lit(minus(self.box(1.6, 3.4, 22.4, 20.6, 3.0), joined([self.thin((0, 14.8), (24, 14.8), w=1.3), self.thin((12, 14.8), (12, 23), w=1.3)])))
    def shield(self): self.lit(minus(sy.soft(self.smooth((12, 1.4), (16.2, 3.8), (21.0, 4.8), _, (18.9, 16.2), (12, 22.8), _, (5.1, 16.2), (3.0, 4.8), _, (7.8, 3.8), (12, 1.4), _), .6 * U), self.thin((7.8, 11.8), _, (11.0, 15.0), _, (16.4, 8.4), w=2.2)))
    def power(self): self.line((7.0, 6.2), (3.7, 13.0), (12, 21.4, 0), (20.4, 13.0), (17.2, 6.4), k=1.0); self.line((12.1, 2.4), (12, 11.4), k=1.0)
    def restart(self): self.line((20.4, 11.0), (12, 21.5, 180), (3.6, 13.0, 90), (13.4, 4.9, 0), k=1.0); self.line((11.0, .9), _, (15.8, 4.9), _, (11.2, 9.2), k=.95)
    def leave(self): self.lit(self.box(2.0, 1.8, 13.2, 22.2, 2.4)); self.over(joined([self.pull((8.6, 12.1), (21.4, 11.9), k=.95), self.pull((16.6, 6.8), _, (21.8, 12), _, (16.4, 17.2), k=.95)]))
    def user(self): self.lit(self.disc(12, 6.9, 5.2)); self.lit(sy.soft(self.smooth((2.2, 21.8), (5.6, 15.4), (12, 13.6, 0), (18.4, 15.4), (21.8, 21.8), _, (12, 22.6), (2.2, 21.8), _), .7 * U))
    def hibernate(self):
        for i in range(3):
            c, s = math.cos(math.radians(60 * i + 30)), math.sin(math.radians(60 * i + 30)); q = lambda r, o: (12 + r * c - o * s, 12 + r * s + o * c)
            self.line(q(-10.4, 0), q(10.4, 0), k=.72); [self.line(q(e * 9.4, 3.2), _, q(e * 6.4, 0), _, q(e * 9.4, -3.2), k=.6) for e in (-1, 1)]
    def info(self): self.lit(minus(self.disc(12, 12, 10.5), joined([self.thin((12.1, 11.4), (11.9, 17.2), w=2.5), self.hole(12.1, 7.0, 1.6)])))
    def warning(self): self.lit(minus(self.corners((12, 1.0), (23.6, 21.6), (.4, 21.6), r=1.9), joined([self.thin((12, 8.6), (12, 13.6), w=2.4), self.hole(12, 17.6, 1.5)])))
    def suncloud(self): self.lit(self.disc(8.6, 8.6, 3.7)); self.rays(8.6, 8.6, 6.2, 6.9, k=.62, only=(3, 4, 5, 6, 7)); self.over(self.cloud(1.8, 3.0, .80))
    def wet(self, n):
        c = self.cloud(0, -3.4, .92)
        if n == "storm": b = self.bolt(11.9, 17.4, .60, .3); self.lit(minus(c, self.room(b, 1.1))); self.lit(b); return
        self.lit(c)
        if n == "rain": [self.line((x, 18.8), (x - 1.2, 21.8), k=.72, ends=(.6, 20, .9, 10)) for x in (7.6, 12.6, 17.6)]
        else: [self.lit(self.dab(x, y, 1.6)) for x, y in ((6.8, 19.2), (12, 21.4), (17.2, 19.2))]
    def fog(self): [self.line((a, y + .5), ((a * 2 + b) / 3, y - .4), ((a + b * 2) / 3, y + .4), (b, y - .5), k=.86) for a, b, y in ((5.0, 20.4, 4.4), (2.4, 16.0, 9.4), (8.0, 21.8, 14.4), (4.2, 17.2, 19.4))]
    def calendar(self): self.lit(minus(self.box(2.6, 3.4, 21.4, 22.4, 3.0), joined([self.thin((0, 9.6), (24, 9.6), w=1.3)] + [self.hole(x, y, 1.25) for x, y in ((7.6, 13.6), (12, 13.6), (16.4, 13.6), (7.6, 17.8), (12, 17.8))]))); [self.over(self.thin((x, 2.4), (x, 5.6), w=2.1), 1.0) for x in (7.6, 16.4)]
    def search(self): self.line((10.0, 3.2, 180), (3.1, 10.2, -90), (10.0, 17.0, 0), (17.0, 10.0, 90), closed=True, k=.98); self.line((15.4, 15.4), (21.2, 21.2), k=1.2)
    def gear(self): self.rays(12, 12, 7.0, 9.4, k=1.45); self.lit(self.disc(12, 12, 7.8)); self.cut(self.hole(12, 12, 3.4))
    def mail(self): self.lit(minus(self.box(1.4, 3.8, 22.6, 20.2, 2.8), self.thin((0, 6.0), _, (12, 14.0), _, (24, 6.0), w=1.5)))
    def hotspot(self): self.lit(self.dab(12, 12, 2.5)); [self.line((12 + s * a, 12 - h), (12 + s * b, 12), (12 + s * a, 12 + h), k=.88) for s in (-1, 1) for a, b, h in ((4.4, 5.8, 3.6), (7.8, 10.2, 7.0))]
    def finish(self, n): pass
    def draw(self, n):
        base, _d, k = n.rpartition("-")
        if base in ("wifi", "mobile", "volume", "battery") and k.isdigit(): return getattr(self, base)(int(k))
        if base == "charging": return self.battery(int(k), charging=True)
        if n == "battery-none": return self.battery(0, none=True)
        if n in ("wifi-off", "wired-off", "mic-off"): self.wifi(4) if n[1] == "i" and n[2] == "f" else getattr(self, base)(); return self.off()
        if n.startswith(("bluetooth", "bell")): return getattr(self, base or n)(k if base else "")
        if n in ("up", "down", "left", "right"): return self.arrow(n)
        if n in ("sun", "brightness"): self.lit(self.disc(12, 12, 5.0)); return self.rays(12, 12, 8.8, 10.0)
        if n in ("night", "moon", "sleep"): return self.lit(self.moon())
        if n == "cloud": return self.lit(self.cloud())
        if n in ("rain", "snow", "storm"): return self.wet(n)
        getattr(self, {"flight": "plane", "vpn": "key", "headphones": "phones", "settings": "gear", "sun-cloud": "suncloud"}.get(n, n))()

FIRST = {"wifi": "wifi-4", "mobile": "mobile-4", "battery": "battery-10", "charging": "battery-10", "volume": "volume-3", "bluetooth": "bluetooth", "bell": "bell", "mic": "mic", "wired": "wired"}
def by_hand(kit):
    """All symbols of a kit: each leans, and a whole family sits in the same
    place, its middle in the middle of the box."""
    where = {}
    def one(g, n):
        def bare(h, m): kit(h).draw(m)
        home = FIRST.get(n.split("-")[0], n) if n != "sun-cloud" else n
        if home not in where:
            h = Symbol(g.p); bare(h, home); b = [turned(p, 1, 0, kit.lean, 1, -kit.lean * MIDDLE, 0).bounds for p in h.ink + h.dim if len(list(p.segments))]
            x0, y0, x1, y1 = min(q[0] for q in b), min(q[1] for q in b), max(q[2] for q in b), max(q[3] for q in b); k = min(1.0, kit.most / (x1 - x0), kit.most / (y1 - y0)); where[home] = k, 500 - k * (x0 + x1) / 2, MIDDLE - k * (y0 + y1) / 2
        bare(g, n); k, dx, dy = where[home]; f = lambda p: turned(p, k, 0, k * kit.lean, k, dx - k * kit.lean * MIDDLE, dy); g.ink = [f(p) for p in g.ink]; g.dim = [f(p) for p in g.dim]; kit(g).finish(n)
    return {n: (lambda g, n=n: one(g, n)) for n in sy.NAMES}

class Felt(Kit):
    lean = .06; level = .10
    def shell(self):
        # coloured in with one stroke that goes up and down
        return self.pull(*zig((2.9, 17.0), (4.0, 7.1), (5.6, 17.2), (6.9, 6.9), (8.4, 17.1), (9.8, 7.0), (11.3, 17.2), (12.7, 6.9), (14.2, 17.1), (15.6, 7.0), (17.1, 17.2), (18.4, 7.0)), k=1.42)

class Paint(Kit):
    """Blocks are one pull of a wide brush: a pointed start at the upper left,
    bent sides, an end that runs out at the lower right."""
    lean = .05; wide = 1.14; bulge = .08; level = .16
    def box(self, x0, y0, x1, y1, r=2.0):
        w, h = x1 - x0, y1 - y0; m = min(w, h); b = .06 * m
        return sy.soft(self.smooth((x0 + .02 * w, y0 + .05 * h), (x0 + .45 * w, y0 + .4 * b), (x1 + .01 * w, y0 - .03 * h), _, (x1 - .3 * b, y0 + .5 * h), (x1 - .015 * w, y1 - .02 * h), _, (x0 + .5 * w, y1 + .3 * b), (x0 + .03 * w, y1 + .02 * h), _, (x0 + .5 * b, y0 + .55 * h), (x0 + .02 * w, y0 + .05 * h), _), min(.55, m * .12) * U)
    def disc(self, x, y, r): return self.smooth((x - 1.0 * r, y + .16 * r), (x + .02 * r, y - 1.0 * r), (x + 1.02 * r, y - .16 * r), (x - .06 * r, y + 1.0 * r)) if r > 4.5 else sy.soft(self.smooth((x - 1.06 * r, y + .5 * r), (x + .1 * r, y - 1.0 * r), (x + 1.1 * r, y - .55 * r), _, (x + .75 * r, y + .5 * r), (x - .2 * r, y + 1.0 * r), (x - 1.06 * r, y + .5 * r), _), .16 * r * U)
    def wifi(self, n):
        e = (.32, 170, .22, 230); self.lit(self.dab(11.8, 19.2, 2.3), n > 0); self.line((5.4, 15.0), (12.0, 11.4), (18.6, 14.0), on=n > 1, k=1.02, ends=(.4, 90, .3, 130)); self.line((1.2, 10.0), (11.6, 4.6), (22.6, 8.8), on=n > 2, k=1.12, ends=e)
    def off(self): self.over(self.pull((3.0, 3.0), (20.8, 20.6), k=.8, ends=(.5, 60, .3, 200)))
    def mic(self): self.lit(Kit.box(self, 7.9, 1.2, 16.1, 14.2, 4)); self.line((4.6, 10.4), (11.8, 18.2, 0), (19.6, 10.0), k=.84); self.line((12, 17.8), (11.8, 22.4), k=.84, ends=(.7, 20, .5, 60))
    def gear(self): [self.lit(self.dab(12 + 8.3 * math.cos(math.pi / 4 * i), 12 + 8.3 * math.sin(math.pi / 4 * i), 2.6)) for i in range(8)]; self.lit(self.disc(12, 12, 7.8)); self.cut(self.disc(12, 12, 3.5))

class Broken(Kit):
    """Corners cut the way the nib lies, points where a round would turn."""
    lean = 0; level = 0
    def firm(self, *pts, w=2.4, on=True, give=False):
        """An even line with sharp turns and cut ends."""
        q = as_path(runs([self.at(k) for k in zig(*pts)])); q.stroke(w * U, LineCap.BUTT_CAP, LineJoin.MITER_JOIN, 6); q = tidy(q); return q if give else self.lit(q, on)
    def drawn_by(self, pts, dx, dy, on=True):
        """A line with an edge that stays upright or level: ends cut that way."""
        a = [(x - dx / 2, y - dy / 2) for x, y in pts]; b = [(x + dx / 2, y + dy / 2) for x, y in pts]; return self.lit(poly([self.g.place(*q) for q in a + b[::-1]]), on)
    def thin(self, *knots, w=1.6): return self.firm(*[k for k in knots if k], w=w, give=True)
    def corners(self, *pts, r=0): return poly([self.g.place(*q) for q in pts])
    def box(self, x0, y0, x1, y1, r=2.0): c = min(r * 1.25, 3.1, .42 * min(x1 - x0, y1 - y0)); d = c * .9; return self.corners((x0 + c, y0), (x1, y0), (x1, y1 - d), (x1 - c, y1), (x0, y1), (x0, y0 + d))
    def disc(self, x, y, r): return self.corners((x + .12 * r, y - 1.06 * r), (x + .98 * r, y - .38 * r), (x + .98 * r, y + .36 * r), (x - .12 * r, y + 1.06 * r), (x - .98 * r, y + .38 * r), (x - .98 * r, y - .36 * r))
    def dab(self, x, y, r=1.7): c, s_ = .743 * r, .669 * r; return self.corners((x + 1.2 * c + .85 * s_, y - 1.2 * s_ + .85 * c), (x + 1.2 * c - .85 * s_, y - 1.2 * s_ - .85 * c), (x - 1.2 * c - .85 * s_, y + 1.2 * s_ - .85 * c), (x - 1.2 * c + .85 * s_, y + 1.2 * s_ + .85 * c))
    def hole(self, x, y, r): return self.dab(x, y, r)
    def off(self): self.over(self.firm((2.8, 3.4), (21.2, 20.6), w=2.5, give=True))
    def rays(self, x, y, r0, r1, k=.8, n=8, only=range(8)):
        for i in only: a = math.radians(360 / n * i); c, s_ = math.cos(a), math.sin(a); a0 = r0 - 1.5; e = r1 + (1.5 if i % 2 == 0 else 1.3); m = a0 + (e - a0) * .4; w = (1.6 if k > .7 else 1.15) * (1 if i % 2 == 0 else .85); self.lit(self.corners((x + c * a0, y + s_ * a0), (x + c * m - s_ * w, y + s_ * m + c * w), (x + c * e, y + s_ * e), (x + c * m + s_ * w, y + s_ * m - c * w)))
    def moon(self): return self.corners((13.4, 1.8), (6.0, 5.6), (2.2, 11.4), (3.6, 17.6), (9.0, 22.2), (15.8, 21.6), (21.8, 15.8), (15.8, 16.2), (11.4, 13.4), (10.2, 7.8))
    def cloud(self, x=0, y=0, k=1.0): return self.corners(*[(12 + (a - 12) * k + x, 12 + (b - 12) * k + y) for a, b in ((.8, 15.4), (3.8, 11.0), (6.2, 10.4), (7.4, 6.6), (12.4, 3.6), (16.8, 6.6), (18.0, 10.0), (20.6, 11.0), (23.2, 15.4), (19.4, 19.8), (4.6, 19.8))])
    def wifi(self, n):
        self.lit(self.dab(12, 19.4, 2.5), n > 0); self.drawn_by(((5.4, 15.4), (9.0, 12.2), (12, 10.9), (15.0, 12.2), (18.6, 15.4)), 0, 3.3, n > 1); self.drawn_by(((1.0, 10.6), (6.6, 5.9), (12, 3.6), (17.4, 5.9), (23.0, 10.6)), 0, 3.3, n > 2)
    def cone(self): return self.corners((1.0, 8.8), (5.2, 8.8), (10.8, 3.0), (10.8, 21.0), (5.2, 15.2), (1.0, 15.2))
    def volume(self, n):
        self.lit(self.cone())
        if n == 0: self.firm((14.2, 8.2), (22.2, 15.8)); self.firm((22.2, 8.2), (14.2, 15.8)); return
        for i, (x, y, b) in enumerate(((13.2, 3.6, 1.3), (16.3, 6.2, 1.9), (19.2, 8.8, 2.7))): self.drawn_by(((x, 12 - y), (x + b, 12 - .42 * y), (x + b, 12 + .42 * y), (x, 12 + y)), 2.1, 0, n > i)
    def nub(self): return self.corners((21.6, 9.6), (23.2, 8.6), (23.2, 14.4), (21.6, 15.4))
    def bell(self, more):
        self.lit(self.corners((12, .8), (16.4, 4.2), (18.6, 9.0), (18.6, 13.4), (22.2, 18.2), (1.8, 18.2), (5.4, 13.4), (5.4, 9.0), (7.6, 4.2))); self.lit(self.dab(12, 21.0, 1.9))
        if more == "on": self.over(self.dab(18.4, 6.4, 3.0))
        if more == "off": self.off()
    def mic(self): self.lit(self.corners((12, .4), (16.2, 4.2), (16.2, 11.0), (12, 14.8), (7.8, 11.0), (7.8, 4.2))); self.firm((4.4, 9.0), (4.4, 13.2), (12, 19.0), (19.6, 13.2), (19.6, 9.0), w=2.2); self.firm((12, 18.4), (12, 23.0), w=2.4)
    def arrow(self, n):
        k = -1 if n in ("up", "left") else 1; p = ((-8.6, -3.4 * k), (0, 3.8 * k), (8.6, -3.4 * k)); self.drawn_by([(12 + x, 12 + y) if n in ("up", "down") else (12 + y, 12 + x) for x, y in p], *((0, 4.3) if n in ("up", "down") else (4.3, 0)))
    def lock(self): self.lit(self.box(3.4, 10.0, 20.6, 22.4, 2.8)); self.firm((7.4, 11), (7.4, 6.6), (12, 2.6), (16.6, 6.6), (16.6, 11), w=2.5)
    def phones(self): self.firm((3.6, 18), (3.6, 9.6), (12, 2.8), (20.4, 9.6), (20.4, 18), w=2.4); [self.lit(self.box(*b, 1.8)) for b in ((2.4, 13.0, 8.4, 22.4), (15.6, 13.0, 21.6, 22.4))]
    def key(self): self.lit(minus(self.disc(7.2, 12, 6.4), self.hole(7.0, 12, 2.0))); self.firm((12, 12), (22.6, 12), w=2.6); self.firm((20.8, 12), (20.8, 16.8), w=2.4); self.firm((16.6, 12), (16.6, 16.0), w=2.2)
    def power(self): self.firm((7.8, 5.2), (3.8, 9.4), (3.8, 15.8), (12, 21.6), (20.2, 15.8), (20.2, 9.4), (16.2, 5.2), w=2.8); self.firm((12, 1.6), (12, 11.8), w=2.8)
    def search(self): self.lit(minus(self.disc(10.2, 10.2, 8.2), self.disc(10.2, 10.2, 5.0))); self.firm((14.8, 15.4), (21.6, 22.4), w=3.4)
    def shield(self): self.lit(minus(self.corners((12, .8), (15.8, 3.6), (21.0, 4.2), (21.0, 12.4), (17.8, 18.2), (12, 23.0), (6.2, 18.2), (3.0, 12.4), (3.0, 4.2), (8.2, 3.6)), self.thin((7.4, 11.6), (11.0, 15.4), (16.8, 8.2), w=2.3)))
    def hotspot(self):
        self.lit(self.dab(12, 12, 2.6))
        for s_ in (-1, 1): [self.drawn_by([(12 + s_ * a, 12 - h), (12 + s_ * b, 12 - .4 * h), (12 + s_ * b, 12 + .4 * h), (12 + s_ * a, 12 + h)], 2.3, 0) for a, b, h in ((4.8, 6.2, 4.4), (8.4, 10.6, 8.0))]
    def plane(self): self.lit(self.corners((12, .8), (14.2, 4.2), (14.2, 8.4), (22.8, 14.2), (22.8, 17.2), (14.2, 14.2), (13.6, 18.4), (17.2, 21.0), (17.2, 23.0), (12, 21.6), (6.8, 23.0), (6.8, 21.0), (10.4, 18.4), (9.8, 14.2), (1.2, 17.2), (1.2, 14.2), (9.8, 8.4), (9.8, 4.2)))
    def note(self): self.lit(self.corners((8.0, 5.0), (21.4, 1.8), (21.4, 6.6), (8.0, 9.8))); self.firm((9.1, 6), (9.1, 18.6), w=2.2); self.firm((20.3, 4), (20.3, 16.6), w=2.2); self.lit(self.dab(6.6, 18.8, 3.5)); self.lit(self.dab(17.8, 16.8, 3.5))
    def gear(self): [self.firm((12 - 11 * c, 12 - 11 * s_), (12 + 11 * c, 12 + 11 * s_), w=4.6) for c, s_ in ((1, 0), (0, 1), (.68, .68), (.68, -.68))]; self.lit(self.disc(12, 12, 8.2)); self.cut(self.disc(12, 12, 3.7))
    def fog(self): [self.lit(self.corners((a, y + 1.6), (a + 2.2, y - 1.2), (b, y - 1.2), (b - 2.2, y + 1.6))) for a, b, y in ((4.4, 20.4, 4.0), (1.6, 16.0, 9.2), (8.0, 22.4, 14.4), (4.0, 17.6, 19.6))]

# -------------------------------------------------------------- comic lettering

def moved(p, f):
    """The shape with every point put where f says."""
    q = Path(); n = q.getPen()
    for verb, pts in p.segments:
        if verb == "moveTo": n.moveTo(f(*pts[0]))
        elif verb == "lineTo": n.lineTo(f(*pts[0]))
        elif verb == "qCurveTo": n.qCurveTo(*[None if a is None else f(*a) for a in pts])
        elif verb == "curveTo": n.curveTo(*[f(*a) for a in pts])
        elif verb == "closePath": n.closePath()
        else: n.endPath()
    return q

def whole(p):
    """The shape without its holes."""
    return joined(split(p))

def split(p):
    """Its separate pieces (a shape without holes)."""
    out = []; one = Path(); n = one.getPen()
    for verb, pts in p.segments:
        getattr(n, verb)(*pts)
        if verb in ("closePath", "endPath"): out.append(one); one = Path(); n = one.getPen()
    return out

def shaded(p, d=(96, -84), gap=42, fill=130, least=230, outside=0):
    """The hard shadow of a shape, a clear line of air between them. Without
    `fill` it is that of a skin stretched round all its parts."""
    w = whole(p); c = sy.erode(sy.grown(w, fill), fill - 2) if fill else sy.soft(hull([z for l in rounds(w) for z in l]), 40)
    air = sy.grown(plus(p, c), gap)
    if outside: air = plus(air, sy.erode(sy.grown(w, outside), outside - 2))      # nothing between the parts
    s = sy.soft(minus(turned(c, 1, 0, 0, 1, *d), air), 10); big = []
    for one in split(s):
        b = one.bounds
        if (b[2] - b[0]) + (b[3] - b[1]) > least: big.append(one)
    return joined(big)

def rounds(p):
    """The outlines of a shape as dense lines, a point every few units."""
    out, at, one = [], None, []
    for verb, pts in p.segments:
        if verb in ("closePath", "endPath"):
            if one: out.append(np.array(one + one[:1])); one = []
            continue
        z = [None if q is None else complex(*q) for q in pts]
        if verb == "moveTo": at = z[0]; one = [at]; continue
        if verb == "lineTo": bends = [(at, (at + z[0]) / 2, z[0])]
        else:
            last = z[-1]; cs = z[:-1]; bends = []; h = at
            if last is None: h = last = (cs[-1] + cs[0]) / 2
            for i, c in enumerate(cs): e = last if i == len(cs) - 1 else (c + cs[i + 1]) / 2; bends.append((h, c, e)); h = e
        for u, c, e in bends:
            t = np.linspace(0, 1, max(2, int((abs(c - u) + abs(e - c)) / 5) + 1))[1:]; one += list(u * (1 - t) ** 2 + 2 * c * t * (1 - t) + e * t * t); at = e
    return out

def glint(p, deep=46, wide=26, long=92, turn=17):
    """A small shine cut in along the edge at the upper left: a dash and a dot."""
    lines = rounds(sy.soft(sy.erode(p, deep), turn)); best_ = None
    for z in lines:
        s = np.concatenate([[0], np.cumsum(np.abs(np.diff(z)))])
        if s[-1] < 300: continue
        v = z.imag * .95 - z.real; k = int(v.argmax())
        if best_ is None or v[k] > best_[0]: best_ = v[k], z, s, k
    if not best_: return p
    _v, z, s, k = best_; n = len(z) - 1; way = 1 if z[(k + 6) % n].real < z[(k - 6) % n].real else -1; step = s[-1] / n
    walk = lambda a, b: np.array([np.interp((s[k] + way * d) % s[-1], s, z.real) + 1j * np.interp((s[k] + way * d) % s[-1], s, z.imag) for d in np.arange(a, b, 5.0)])
    dash = walk(-26, long - 26); u = lambda v: v / abs(v); q = as_path([fit(dash, u(dash[2] - dash[0]), u(dash[-1] - dash[-3]), 1.2)]); q.stroke(wide, LineCap.ROUND_CAP, LineJoin.ROUND_JOIN, 6); d = walk(long + 22, long + 28)[0]
    return minus(p, joined([tidy(q), oval(d.real, d.imag, wide * .55)]))

EVEN = "024689ACEGIKMOQSUWYacegikmoqsuwy"
def bounce(p, name):
    a, _b, b, _t = p.bounds; c = (a + b) / 2; one = 1 if name in EVEN else -1; k = .21 * one; t = math.radians(3.4 * one); y0 = 10 * one
    def f(x, y): v = (y - 330) / 700; x1 = (x - c) * (1 + k * v); y1 = y - 330; return c + x1 * math.cos(t) - y1 * math.sin(t), 330 + y0 + x1 * math.sin(t) + y1 * math.cos(t)
    return moved(p, f)

def low_marks(g, name, big):
    """The common accents, the ring a thicker one; those below the letter leave room for the shadow."""
    if name == "ring": g.add(g.stroked(oval(0, 92, 62), 68)); return
    KEEP(g, name, big)
    if name in ("cedilla", "ogonek", "comma"): g.ink = [turned(p, 1, 0, 0, .72) for p in g.ink]
KEEP = letters.mark

def pop_after(p, style, name):
    if name.startswith("sym:") or not len(list(p.segments)): return p
    p = sy.soft(p, 30)
    if name not in ".,:;-–'": p = bounce(p, name)
    s = shaded(p); return plus(glint(p) if name.isalnum() else p, s)

def pop_make(style):
    return {c: (p, w + (52 if w and len(list(p.segments)) else 0)) for c, (p, w) in alphabet_of(style).items()}

class Comic(Kit):
    """Fat and round, each a little askew, with a shine and a hard shadow."""
    lean = 0; wide = 1.28; gap = 1.3; bulge = .10; level = .0; most = 925; spark = .82
    loose = "wifi hotspot bluetooth fog flight up down left right pause mobile power".split()     # each part throws its own shadow
    skin = "volume sun brightness rain snow storm note settings".split()                          # one shadow round all parts
    def box(self, x0, y0, x1, y1, r=2.0): return Kit.box(self, x0, y0, x1, y1, r * 1.45)
    def wifi(self, n):
        self.lit(self.dab(12, 19.4, 2.7), n > 0); self.line((6.2, 14.6), (12, 12.0, 0), (17.8, 14.6), on=n > 1, k=1.02); self.line((2.0, 9.0), (12, 4.6, 0), (22.0, 9.0), on=n > 2, k=1.02)
    def volume(self, n):
        self.lit(self.cone())
        if n == 0: self.line((15.4, 8.6), (22.0, 15.4), k=.92); self.line((22.0, 8.6), (15.4, 15.4), k=.92); return
        for i, (x, y, b) in enumerate(((13.9, 3.0, 1.0), (17.4, 5.4, 1.8), (21.0, 7.8, 2.6))): self.line((x - .2, 12 - y), (x + b, 12, -90), (x - .2, 12 + y), on=n > i, k=.68)
    def cone(self): return self.corners((1.0, 8.4), (5.0, 8.4), (10.9, 2.8), (10.9, 21.2), (5.0, 15.6), (1.0, 15.6), r=1.9)
    def nub(self): return self.pull((22.6, 10.4), (22.6, 13.6), k=.6)
    def finish(self, n):
        g = self.g; t = math.radians({"up": 0, "down": 0, "left": 0, "right": 0}.get(n, -5 if len(n.split("-")[0]) % 2 else 5)); wedge = .0 if t == 0 else .10; k = .90; has = lambda p: len(list(p.segments)) > 0
        def f(x, y): v = (y - 350) / 500; x1, y1 = (x - 500) * k * (1 + wedge * v), (y - 350) * k; return 470 + x1 * math.cos(t) - y1 * math.sin(t), 380 + x1 * math.sin(t) + y1 * math.cos(t)
        front, back = [moved(joined(x), f) if x else Path() for x in (g.ink, g.dim)]; body = joined([x for x in (front, back) if has(x)]); s = shaded(body, (78, -72), 36, 24 if n.split("-")[0] in self.loose else 0 if n.split("-")[0] in self.skin else 100, least=195, outside=120 if n.split("-")[0] in self.loose else 0); g.ink, g.dim = [], []
        if has(front):
            g.ink = [glint(front, 44, 28, 84, 16)]
            if has(back): near = sy.grown(turned(whole(front), 1, 0, 0, 1, 78, -72), 3); g.ink.append(within(s, near)); g.dim = [back, minus(s, near)]
            else: g.ink.append(s)
        else: g.dim = [back, s]

# ------------------------------------------------------------------ the styles

NIB = Tool("nib", 146, 42, 42)
def lozenge(x, y, size): return NIB.stroke([(x - 16, y + 15), (x + 16, y - 15)], .96)
FLAT = Tool("brush", 158, 64, 26)
def dab(x, y, size): return FLAT.stroke([(x - 14, y + 16), (x + 16, y - 16)], 1.0, (.8, 20, .7, 20))

# Felt-pen colours, one for each kind of symbol.
def inks(**kinds): return {n: tuple(pair.split()) for pair, names in kinds.values() for n in names.split()}
INKS = inks(sky=("#6fd6ff #0f86ff", "wifi mobile wired hotspot cloud"), blue=("#8fa8ff #3f4dff", "bluetooth keyboard touchpad user"), pink=("#ff9ad2 #f5207f", "volume headphones note"), green=("#a6f27a #12b04c", "battery charging phone"),
    yellow=("#ffe45c #ffa200", "bell sun brightness warning"), orange=("#ffc07a #ff5a14", "mic flight camera play pause leave"), violet=("#d9a4ff #8a2be8", "clipboard night moon sleep calendar"), red=("#ff9c8a #ee2236", "power lock mail"), teal=("#86f5dc #06a99a", "vpn shield update restart drive printer info search settings"), rain=("#a8dcff #3b8ee8", "rain snow storm fog hibernate"))
STYLES = [
    Style(id="marker", name="Marker", hand=Hand, tool=Tool("felt", 134, 106, 38), make=make, letters=MARKER, C=700, X=496, A=760, D=-225, stem=120, bar=112, cap="round", join="round", slant=6, side=46, symbolPen=112, symbolTool=Tool('felt', 122, 98, 38), symbols=by_hand(Felt), look=Look(many=INKS, upper='#b4fff0', lower='#1cc3d6', shine=.45, onLight=('#0aa5b5', '#064f78'))),
    Style(id="brush", name="Brush", hand=Hand, tool=FLAT, ownDot=dab, smallPen=.95, make=make, letters=BRUSH, C=700, X=478, A=760, D=-225, stem=120, bar=80, cap="round", join="round", slant=11, side=34, symbolPen=112, symbolTool=Tool('brush', 160, 66, 30, (.5, 60, .3, 160)), symbols=by_hand(Paint), look=Look(upper='#b5e4ff', lower='#8c62ff', shine=.45, onLight=('#2a6cf2', '#5b1cba'))),
    Style(id="scribe", name="Scribe", hand=Hand, tool=NIB, ownDot=lozenge, make=make, letters=SCRIBE, C=700, X=520, A=760, D=-250, stem=130, bar=90, cap="butt", join="miter", side=40, symbolPen=112, symbolTool=Tool('nib', 140, 48, 42), symbols=by_hand(Broken), look=Look(upper='#ffffff', lower='#c3cfe6', metal=.5, onLight=('#d8203a', '#7a0c20'))),
    Style(id="pop", name="Pop", marks=low_marks, make=pop_make, after=pop_after, C=690, X=530, A=740, D=-190, stem=172, bar=138, cap="butt", join="miter", wide=1.0, side=58, zero="plain", soft=1.7, gap=1.1, symbolPen=128, symbolTool=Tool('felt', 112, 112), symbols=by_hand(Comic), look=Look(upper='#fff27a', lower='#ff4b2a', onLight=('#ff9a1f', '#d3122e'))),
]
