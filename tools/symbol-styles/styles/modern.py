# Five styles of today: Flow, Duo, Wide, Tower, Ink Trap.
# The first half draws letters from solid shapes (an outer shape and the room
# inside it), so that every stem and curve ends exactly where another begins.
# The second half draws the symbols, each style in its own way.
from engine import *
from depth import Look, MANY
import letters as bones
import symbols as signs_
from symbols import Shapes, soft, grown, outline

# ------------------------------------------------------------------ letters

def sb(x0, y0, x1, y1, tl=None, tr=None, br=None, bl=None, f=.5523):
    """A box, each corner square or turned with its own (width, height)."""
    p = Path(); n = p.getPen(); a, b, c, d = [q or (0, 0) for q in (tl, tr, br, bl)]
    n.moveTo((x0 + a[0], y1)); n.lineTo((x1 - b[0], y1))
    if b[0]: n.curveTo((x1 - b[0] + f * b[0], y1), (x1, y1 - b[1] + f * b[1]), (x1, y1 - b[1]))
    n.lineTo((x1, y0 + c[1]))
    if c[0]: n.curveTo((x1, y0 + c[1] - f * c[1]), (x1 - c[0] + f * c[0], y0), (x1 - c[0], y0))
    n.lineTo((x0 + d[0], y0))
    if d[0]: n.curveTo((x0 + d[0] - f * d[0], y0), (x0, y0 + d[1] - f * d[1]), (x0, y0 + d[1]))
    n.lineTo((x0, y1 - a[1]))
    if a[0]: n.curveTo((x0, y1 - a[1] + f * a[1]), (x0 + a[0] - f * a[0], y1), (x0 + a[0], y1))
    n.closePath(); return tidy(p)

FAR = 3000
def vee(x0, x1, top, low, h, t):
    """Two slanting legs, each h wide along the line, that meet in a flat tip t wide."""
    m = (x0 + x1) / 2; run = (m - t / 2 - x0) / (top - low); y = top - (m - x0 - h) / run
    return poly([(x0, top), (x0 + h, top), (m, y), (x1 - h, top), (x1, top), (m + t / 2, low), (m - t / 2, low)])
def lean(xa, ya, xb, yb, h):
    """A slanting bar cut level at both ends; xa and xb are its left corners."""
    return poly([(xa, ya), (xa + h, ya), (xb + h, yb), (xb, yb)])
def across(p, q, y):
    """Where the line through p and q is at height y."""
    return p[0] + (q[0] - p[0]) * (y - p[1]) / (q[1] - p[1])

class Hand:
    """What all letters of a style share: its stems, bars, turns and ends."""
    def __init__(self, g):
        p = self.p = g.p; self.g = g; self.s = p.stem; self.b = p.bar; self.C = p.C; self.X = p.X; self.A = p.A; self.D = p.D; self.o = p.over
        self.f = p.full; self.fi = p.fullIn or p.full; self.lim = p.rad; self.ri = p.radIn; self.ends = p.ends; self.k = p.wide
        self.h = p.lean or self.s * 1.06                      # how wide a slanting bar is along the line
    def w(self, v):
        """An outer width: heavier letters are wider, narrow ones keep room between two stems."""
        if not self.lim: return v * self.k + (self.s - 100) * .55
        w = v * self.k + 40; return max(w, 2 * self.s + self.p.slit) if v >= 412 else w
    def cr(self, w, h, full=False):
        a, b = w / 2, h / 2
        return (a, b) if self.lim is None or full else (min(a, self.lim[0]), min(b, self.lim[1]))
    def add(self, *q): [self.g.add(i) for i in q]
    def cut(self, q): self.g.cut(q)
    def inner(self, r, s, b): return (max(r[0] - s, self.ri), max(r[1] - b, self.ri))
    def ring(self, x0, y0, x1, y1, c="1111", r=None, s=None, b=None, top=True, low=True, left=True, right=True):
        """A closed line round a box: c says which corners turn (upper left first, then clockwise)."""
        s = s or self.s; b = b or self.b; r = r or self.cr(x1 - x0, y1 - y0); on = [k == "1" for k in c]; r = r if isinstance(r, list) else [r] * 4
        out = sb(x0, y0, x1, y1, *[q if k else None for q, k in zip(r, on)], f=self.f)
        ix0, ix1 = x0 + (s if left else -FAR), x1 - (s if right else -FAR); iy0, iy1 = y0 + (b if low else -FAR), y1 - (b if top else -FAR)
        ins = [(min(q[0], (ix1 - ix0) / 2 - .5), min(q[1], (iy1 - iy0) / 2 - .5)) for q in (self.inner(i, s, b) for i in r)]
        keep = [on[0] and left and top, on[1] and right and top, on[2] and right and low, on[3] and left and low]
        return minus(out, sb(ix0, iy0, ix1, iy1, *[q if k else None for q, k in zip(ins, keep)], f=self.fi))
    def bowl(self, W, y0, y1, side):
        """A round part that grows out of a stem at one side (-1 left, 1 right) and leaves it with a clear crotch."""
        if self.lim: return self.ring(0, y0, W, y1, "0110" if side < 0 else "1001")
        h = y1 - y0; near, far = (W * .54, h * .46), (W * .46, h * .5); n, a = ((near, far) if side < 0 else (far, near)); s, b = self.s, self.b
        out = sb(0, y0, W, y1, n, a, a, n, f=self.p.near); iw, ih = W - 2 * s, h - 2 * b; q = (iw * .5 - .5, ih * .5 - .5)
        return minus(out, sb(s, y0 + b, W - s, y1 - b, q, q, q, q, f=self.fi))
    def arch(self, x0, x1, y):
        """An arch that springs from the stem at its left."""
        w = x1 - x0
        if self.lim: r = self.cr(w, y * 2); return self.ring(x0, 0, x1, y, "0100", (r[0], min(r[1], y * .5)), low=False)
        s, b = self.s, self.b; iw = w - 2 * s; top = y + self.o; rise = min(y * .5, w * .62)
        out = sb(x0, 0, x1, top, (w * .56, rise * 1.05), (w * .44, rise), f=self.p.near); return minus(out, sb(x0 + s, -FAR, x1 - s, top - b, (iw * .54, rise * .84), (iw * .455, max(rise - b * .7, 30)), f=self.fi))
    def hull(self, x0, y0, x1, y1): r = self.cr(x1 - x0, y1 - y0); return sb(x0, y0, x1, y1, r, r, r, r, f=self.f)
    def open_(self, shape, x, y0, y1, side=1, cx=None, cy=None, turn=None):
        """Opens a round letter at one side: cut level, upright or square to the line."""
        kind = self.ends
        if kind == "level": return minus(shape, rect(x if side > 0 else -FAR, y0, FAR if side > 0 else x, y1))
        return minus(shape, poly([(cx, cy), (cx + side * FAR, cy + FAR * turn[0]), (cx + side * FAR, cy - FAR * turn[1])]))
    # The pen, for the few letters whose line swings from side to side.
    def pen(self, *ops, wide=None, high=None, f=None): return self.g.line(*ops, wide=wide or self.s, high=high or self.b, cap="butt", join="miter", mode=("round", f or self.mid()))
    def mid(self): return (self.f + self.fi) / 2
    def swing(self, x, y, xc, yc, start=True):
        """From a side (x, y) round to the top or bottom (xc, yc), or back: straight as far as the turn allows."""
        rx, ry = abs(xc - x), abs(yc - y)
        if self.lim: rx = min(rx, max(self.lim[0] - self.s / 2, 20)); ry = min(ry, max(self.lim[1] - self.b / 2, 20))
        sx = 1 if xc > x else -1; sy = 1 if yc > y else -1; a = (x, yc - sy * ry); b = (x + sx * rx, yc)
        if start: return ["L", *a, "v", *b, "L", xc, yc]
        return ["L", *b, "h", *a, "L", x, y]
    def dot(self, x, y, d=None):
        """A dot; x and y are its middle."""
        d = d or self.s * self.p.dotSize; kind = self.p.dot; v = min(d, self.p.dotHigh or d)
        q = oval(x, y, d / 2) if kind == "round" else sb(x - d / 2, y - v / 2, x + d / 2, y + v / 2, *[(d * .3, v * .42)] * 4, f=.62) if kind == "pill" else rect(x - d / 2, y - v / 2, x + d / 2, y + v / 2)
        self.g.add(q); return d

def stemOf(H, x, y0, y1): H.add(rect(x, y0, x + H.s, y1))

def upper(H, c):
    C, s, b, o, w, h = H.C, H.s, H.b, H.o, H.w, H.h; R = rect; lim = H.lim
    if c == "A" and lim:
        W = w(575); H.add(H.ring(0, 0, W, C, "1100", low=False), R(s * .5, .30 * C, W - s * .5, .30 * C + b * .92)); return "ss"
    if c == "A":
        W = w(620); t = h * 1.08; q = turned(vee(0, W, C, 0, h, t), 1, 0, 0, -1, 0, C); H.add(q)
        y = C * H.p.barA; run = (W / 2 - t / 2) / C; H.add(R(run * y + h * .5, y, W - run * y - h * .5, y + b)); return "dd"
    if c == "B":
        W = w(500); k = .53 * C; q = W * .94; r = lambda W, a: (min(W * .5, a * .72) if not lim else H.cr(W, a)[0], a / 2 if not lim else H.cr(W, a)[1])
        H.add(H.ring(0, k - b / 2, q, C, "0110", r(q, C - k + b / 2)), H.ring(0, 0, W, k + b / 2, "0110", r(W, k + b / 2))); return "so"
    if c in "CG":
        W = w(620 if c == "C" else 640); q = H.ring(0, -o, W, C + o); a, e = H.p.gapC
        if c == "C": H.add(H.open_(q, W * .52, e * C, a * C, 1, W * .5, C / 2, H.p.gapTurn))
        else:
            y = .5 * C; q = H.open_(q, W * .52, y - 1, a * C, 1, W * .5, C / 2, (H.p.gapTurn[0], .02))
            q = minus(q, R(W * .6, y - 1, FAR, C * .56)); H.add(q, within(R(W * .53, y - b, W, y), H.hull(0, -o, W, C + o))); 
        return "oo"
    if c == "D": W = w(585); r = (W * .56, C / 2) if not lim else H.cr(W, C); H.add(H.ring(0, 0, W, C, "0110", r)); return "so"
    if c in "EF":
        W = w(465 if c == "E" else 445); H.add(R(0, 0, s, C), R(0, C - b, W, C), R(0, .51 * C - b / 2, W * .92, .51 * C + b / 2)); c == "E" and H.add(R(0, 0, W, b)); return "sd"
    if c == "H": W = w(575); H.add(R(0, 0, s, C), R(W - s, 0, W, C), R(0, .51 * C - b / 2, W, .51 * C + b / 2)); return "ss"
    if c == "I": H.add(R(0, 0, s, C)); return "ss"
    if c == "J":
        W = w(415); r = H.cr(W, C * 2); r = (r[0], min(r[1], W * .55)) ; q = H.ring(0, -o, W, C, "0011", r, top=False); H.add(minus(q, R(-FAR, .28 * C, W * .5, FAR))); return "ds"
    if c == "K":
        W = w(560); a = ((s - h - 2, .29 * C), (W - h * 1.03, C)); g = lambda y: across(a[0], a[1], y); y1 = .50 * C; H.add(R(0, 0, s, C)); H.add(within(poly([a[0], (a[0][0] + h, a[0][1]), (a[1][0] + h, C), a[1]]), R(s * .4, 0, FAR, C)))
        x1 = g(y1) + h * .12; foot = W - h * 1.02; run = (foot - x1) / y1; top = lambda x0: next(y / 100 * C for y in range(100) if x0 - run * (y / 100 * C) <= g(y / 100 * C) + h * .5)
        ya, yb = top(foot), top(foot + h); H.add(poly([(foot, 0), (foot + h, 0), (foot + h - run * yb, yb), (foot - run * ya, ya)])); return "sd"
    if c == "L": W = w(440); H.add(R(0, 0, s, C), R(0, 0, W, b)); return "sd"
    if c == "M":
        W = w(690) + (s - 100) * .5; q = h * (1.04 if not lim else .92); H.add(R(0, 0, s, C), R(W - s, 0, W, C), vee(0, W, C, H.p.tipM * C, q, h * .9)); return "ss"
    if c == "N": W = w(590); H.add(R(0, 0, s, C), R(W - s, 0, W, C), lean(0, C, W - H.p.leanN * h, 0, H.p.leanN * h)); return "ss"
    if c in "OQ":
        W = w(670); H.add(H.ring(0, -o, W, C + o))
        if c == "Q" and H.p.tailQ == "stub": H.add(R(W * .5 - s * .1, -.075 * C, W * .5 + s * .9, .15 * C))
        elif c == "Q" and H.p.tailQ == "out": H.add(lean(W * .58, .13 * C, W * 1.02 - h * .9, -.05 * C, h * .9))
        elif c == "Q": H.add(lean(W * .52, .25 * C, W * .98 - h * .8, -.05 * C, h * .98))
        return "oo"
    if c in "PR":
        W = w(495 if c == "P" else 505); k = .40 * C if c == "P" else .42 * C; a = C - k; r = (min(W * .5, a * .72), a / 2) if not lim else H.cr(W, a); H.add(R(0, 0, s, C), H.ring(0, k, W, C, "0110", r))
        if c == "R":
            if H.p.legR == "upright": H.add(sb(W - s, 0, W, k + b * .9, None, (min(W * .3, lim[0] if lim else 99), b * .8)))
            else: H.add(lean(W * .42 - h * .1, k + b * .3, W * 1.03 - h, 0, h))
        return "so" if c == "P" else "sd"
    if c == "S": W = w(520); ess(H, W, C); return "oo"
    if c == "T": W = w(560); H.add(R(0, C - b, W, C), R(W / 2 - s / 2, 0, W / 2 + s / 2, C)); return "dd"
    if c == "U": W = w(570); r = H.cr(W, C * 2); r = (r[0], min(r[1], W * .56)); H.add(H.ring(0, -o, W, C, "0011", r, top=False)); return "ss"
    if c == "V": W = w(610); H.add(vee(0, W, C, 0, h, h * 1.08)); return "dd"
    if c == "W":
        W = w(900) + (s - 100) * .6; m = W / 2; q = h * .98; H.add(vee(0, m + q * .5, C, 0, q, q * 1.04), vee(m - q * .5, W, C, 0, q, q * 1.04)); return "dd"
    if c == "X": W = w(590); H.add(lean(0, C, W - h * 1.02, 0, h * 1.02), lean(0, 0, W - h * 1.02, C, h * 1.02)); return "dd"
    if c == "Y": W = w(590); k = .40 * C; H.add(vee(0, W, C, k, h, s), R(W / 2 - s / 2, 0, W / 2 + s / 2, k + 1)); return "dd"
    if c == "Z": W = w(530); q = h * 1.12; H.add(R(0, C - b, W, C), R(0, 0, W, b), poly([(W - q, C - b), (W, C - b), (q, b), (0, b)])); return "dd"

def ess(H, W, T):
    """S and s: a line that swings from side to side."""
    s, b, o = H.s, H.b, H.o; xl, xr, m = s / 2, W - s / 2, W / 2; t, l = T - b / 2 + o, b / 2 - o; a, e = H.p.gapS; k = T / 2; in_ = W * .025
    y1, y0 = T * .735, T * .265
    if H.lim: y1, y0 = max(T - H.lim[1], k + b * .55 + 22), min(H.lim[1], k - b * .55 - 22)
    first = ["M", xr - in_, a * T] + H.swing(xr - in_, a * T, m, t); last = H.swing(xl, e * T, m, l, False)
    spine = ["C", xl + in_, k - (y1 - k) * H.p.spine, xr, k + (k - y0) * H.p.spine, xr, y0] if not H.lim else ["C", xl + in_, k + b * .10, xr, k - b * .10, xr, y0]
    H.pen(*first, *H.swing(xl + in_, y1, m, t, False), *spine, *H.swing(xr, y0, m, l), *last)
    if H.ends == "square":
        q = joined(H.g.ink); H.g.ink = [minus(minus(q, poly([(m, T * .70), (FAR, T * .70 + FAR * .34), (FAR, k + b * .62), (m, k + b * .62)])), poly([(m, T * .30), (-FAR, T * .30 - FAR * .34), (-FAR, k - b * .62), (m, k - b * .62)]))]

def lower(H, c):
    H.b = H.p.barLow or H.b; X, s, b, o, w, A, D, C = H.X, H.s, H.b, H.o, H.w, H.A, H.D, H.C; h = H.h * .98; R = rect; lim = H.lim
    def arch(x0, x1, y=X): return H.arch(x0, x1, y)
    if c == "o": W = w(490); H.add(H.ring(0, -o, W, X + o)); return "oo"
    if c in "bdpqg" or c == "a" and H.p.a == "single":
        W = w(482); H.add(H.bowl(W, -o, X + o, -1 if c in "bp" else 1)); x = 0 if c in "bp" else W - s
        if c in "bd": H.add(R(x, 0, x + s, A))
        elif c in "pq": H.add(R(x, D, x + s, X))
        elif c == "a": H.add(R(x, 0, x + s, X))
        else:
            r = H.cr(W, 400); r = (r[0], min(r[1], -D + b * .6)); q = H.ring(W * .06, D, W - .7, X * .5, "0011", r, top=False); H.add(minus(q, R(-FAR, D + b + (18 if not lim else 40), W * .5, FAR)))
        return "so" if c in "bp" else "os"
    if c == "a":
        W = w(450); k = X * .59; r = H.cr(W, X * 1.5); r = (r[0], min(r[1], X * .42)); q = H.ring(W * .03, 0, W, X + o, "1100", r, low=False); H.add(minus(q, R(-FAR, -1, W - s - 1, H.p.gapA * X)))
        a = k + o; r = (min(W * .42, a * .62), a / 2) if not lim else H.cr(W, a); H.add(H.ring(0, 0, W, k, "1001", r)); return "os"
    if c == "c": W = w(455); a, e = H.p.gapC; H.add(H.open_(H.ring(0, -o, W, X + o), W * .52, e * X, a * X, 1, W * .5, X / 2, H.p.gapTurn)); return "od"
    if c == "e":
        W = w(484); y = .5 * X - b * .42; q = H.ring(0, -o, W, X + o); e = H.p.gapE * X
        if H.ends == "level": q = minus(q, R(W * .52, e, FAR, y))
        else: q = minus(q, poly([(W * .5, y), (FAR, y), (FAR, y - FAR * .42), (W * .5, y - b * .2)]))
        H.add(q, R(s * .5, y, W - s * .5, y + b * .92), within(H.ring(0, -o, W, X + o), R(W * .5, y, FAR, FAR))); return "oo"
    if c == "f":
        W = w(320); x = W * .24; r = H.cr(2 * (W - x), 400); r = (min(r[0], W - x), min(r[1], .24 * C)); H.add(H.ring(x, 0, x + 2 * W, A, "1000", (r[0] * .98, r[1]), low=False)); H.g.ink = [minus(H.g.ink[0], R(W, -1, FAR, FAR))]; H.add(R(0, X - b, W * .94, X)); return "dd"
    if c in "hn": W = w(460); H.add(R(0, 0, s, A if c == "h" else X), arch(0, W)); return "ss"
    if c == "m": W = w(735) + (s - 100) * .35; m = W / 2; H.add(R(0, 0, s, X), arch(0, m + s / 2), arch(m - s / 2, W)); return "ss"
    if c == "u": W = w(460); H.add(turned(arch(0, W), -1, 0, 0, -1, W, X), R(W - s, 0, W, X)); return "ss"
    if c in "ij":
        v = min(s * H.p.dotSize, H.p.dotHigh or s * H.p.dotSize); H.dot(s / 2, max(A - v / 2, X + v / 2 + H.p.gapI))
        if c == "i": H.add(R(0, 0, s, X))
        else: W = w(230); r = (min(W * .9, lim[0] if lim else W), min(-D + b * .8, lim[1] if lim else FAR)); q = H.ring(s - 2 * W, D, s, X, "0010", r, top=False); H.add(minus(q, R(-FAR, -FAR, s - W, FAR)))
        return "ss"
    if c == "k":
        W = w(465); a = ((s - h - 2, .16 * X), (W - h * 1.06, X)); g = lambda y: across(a[0], a[1], y); H.add(R(0, 0, s, A), within(poly([a[0], (a[0][0] + h, a[0][1]), (a[1][0] + h, X), a[1]]), R(s * .4, 0, FAR, X)))
        x1 = g(.46 * X) + h * .10; foot = W - h * 1.0; run = (foot - x1) / (.46 * X); top = lambda x0: next(y / 100 * X for y in range(100) if x0 - run * (y / 100 * X) <= g(y / 100 * X) + h * .5)
        ya, yb = top(foot), top(foot + h); H.add(poly([(foot, 0), (foot + h, 0), (foot + h - run * yb, yb), (foot - run * ya, ya)])); return "sd"
    if c == "l": H.add(R(0, 0, s, A)); return "ss"
    if c == "r": W = w(318); q = arch(0, 2 * W * .92); H.add(R(0, 0, s, X), minus(q, R(W, -1, FAR, FAR))); return "sd"
    if c == "s": W = w(415); ess(H, W, X); return "oo"
    if c == "t":
        W = w(330); x = W * .22; r = (min(W - x, lim[0] if lim else FAR) * .98, min(.32 * X, lim[1] if lim else FAR)); q = H.ring(x, 0, x + 2 * W, X + .20 * C, "0001", r, top=False); H.add(minus(q, R(W, -FAR, FAR, FAR)), R(0, X - b, W * .96, X)); return "dd"
    if c in "vy":
        W = w(490)
        if c == "v": H.add(vee(0, W, X, 0, h, h * 1.05))
        else:
            t = h * 1.05; H.add(vee(0, W, X, 0, h, t)); x = across((W, X), (W / 2 + t / 2, 0), D); H.add(poly([(W - h, X), (W, X), (x, D), (x - h, D)]))
        return "dd"
    if c == "w": W = w(735) + (s - 100) * .5; m = W / 2; q = h * .95; H.add(vee(0, m + q * .5, X, 0, q, q * 1.02), vee(m - q * .5, W, X, 0, q, q * 1.02)); return "dd"
    if c == "x": W = w(480); H.add(lean(0, X, W - h * 1.04, 0, h * 1.04), lean(0, 0, W - h * 1.04, X, h * 1.04)); return "dd"
    if c == "z": W = w(430); q = h * 1.12; H.add(R(0, X - b, W, X), R(0, 0, W, b), poly([(W - q, X - b), (W, X - b), (q, b), (0, b)])); return "dd"
    if c == "ß":
        W = w(490); k = .52 * A; q = W * .9; H.add(H.ring(0, k - b, q, A, "1100", (min(q * .5, lim[0] if lim else FAR), min((A - k + b) * .5, lim[1] if lim else FAR)), low=False)); H.g.ink = [minus(H.g.ink[0], R(s + 1, 0, FAR, k + (A - k) * .30))]
        a = A - k + b; H.add(R(0, 0, s, A - min((A - k + b) * .5, lim[1] if lim else FAR))); r2 = (W * .42, (k) / 2) if not lim else H.cr(W, k); H.add(minus(H.ring(-W * .3, k - b, q, A, "0110", (q * .5 if not lim else lim[0], min(a * .5, lim[1] if lim else FAR))), R(-FAR, 0, W * .5, FAR))); H.add(R(W * .48, k - b, W * .52, k)) ; H.add(minus(H.ring(-W * .3, 0, W, k, "0110", r2), R(-FAR, -1, W * .42, FAR))); return "so"

def figure(H, c):
    C, s, b, o, h = H.C, H.s, H.b, H.o, H.h; W = H.w(H.p.digit); R = rect; lim = H.lim
    if c == "0": H.add(H.ring(0, -o, W, C + o)); return
    if c == "1":
        x = W * H.p.oneAt; t = b * H.p.flag; dy = C * .175; x0 = W * .06
        H.add(R(x, 0, x + s, C), poly([(x + 1, C), (x0, C - dy), (x0, C - dy - t), (x + 1, C - t)]))
        if H.p.one == "foot": H.add(R(0, 0, W, b))
        return
    if c == "2":
        xr, m = W - s / 2 - W * .02, W * .5; t = C - b / 2 + o; a = H.p.gap2 * C; y1 = .70 * C if not lim else C - lim[1]; xl = s / 2 + W * .01
        ops = ["M", xl, a, *H.swing(xl, a, m, t), *H.swing(xr, y1, m, t, False)]
        if lim: ops += ["C", xr, y1 - .20 * C, s * .5, .36 * C, s * .5, b * .4, "L", s * .5, -60]
        else: ops += ["C", xr, .47 * C, W * .30, .37 * C, s * .34, b * .62, "L", s * .34 - 60, b * .62 - 58]
        q = H.pen(*ops); H.g.ink = [minus(q, R(-FAR, -FAR, FAR, 1)) if lim else minus(minus(q, R(-FAR, -FAR, FAR, 1)), R(-FAR, 0, 0, .3 * C))]; ends(H, W, C, left=(a * 1.0,)); H.add(R(0, 0, W, b)); return
    if c == "3":
        k = .53 * C; q = W * .955; x0 = -W * .02; mid = W * .36; top = H.ring(x0 + W * .05, k - b / 2, q, C + o); low = H.ring(0, -o, W, k + b / 2)
        a, e = H.p.gap3 if H.ends == "level" else (max(.66, (k + b / 2) / C + .045), min(.33, (k - b / 2) / C - .045)); T = joined([minus(top, R(-FAR, 0, W * .5, a * C)), R(mid, k - b / 2, W * .52, k + b / 2)]); Q = minus(low, R(-FAR, e * C, W * .5, FAR)); H.g.ink = [T]; u, l = (k + b / 2) / C, (k - b / 2) / C; ends(H, W, C, (a * C,), up=(max(.66, u + .045), u)); T = H.g.ink[0]; H.g.ink = [Q]; ends(H, W, C, (e * C,), low=(min(.33, l - .045), l)); H.add(T); return
    if c == "4":
        x = W * .70 - s * .32 if not lim else W - s - 16; yb = .215 * C; e = H.p.four4 * s; hd = h * 1.12 if not lim else s * .88; run = (x - e) / (C - yb - b); y1 = yb + b + (x - hd) / run
        H.add(minus(poly([(x + s, C), (x - e, C), (0, yb + b), (0, yb), (x + s, yb)]), poly([(x, yb + b), (hd, yb + b), (x, y1)]))); H.add(R(x, 0, x + s, C), R(x, yb, W * 1.02 if not lim else W, yb + b)); return
    if c == "5":
        k = .625 * C; x = W * .05; e = H.p.gap5 if H.ends == "level" else .33; low = H.ring(0, -o, W, k); sy = min(max(k - b * (1.65 if not lim else 1.35), (H.p.gap5 + .10) * C), k - b); sy = k - b if sy > k - b - 20 else sy; H.add(minus(low, R(-FAR, e * C, W * .5, max(k * .5, sy))) if not lim else minus(low, R(-FAR, e * C, s + 1, FAR)))
        H.g.ink = [minus(H.g.ink[0], R(-FAR, e * C, x + s * .95, FAR))]; ends(H, W, C, left=(e * C,)); st = s * .98; H.add(R(x, sy, x + st, C), R(x, C - b, W * .95, C)); return
    if c in "69":
        k = .61 * C; r = [(W / 2, C + o - k / 2), (W / 2, .42 * C), (0, 0), (0, 0)] if not lim else H.cr(W, C); top = H.ring(0, k / 2, W, C + o, "1100", r, low=False); a = H.p.gap6 * C; top = minus(top, R(W * .5, 0, FAR, a)) if H.ends != "square" else top
        if H.ends == "square": top = minus(top, poly([(W * .5, C * .66), (FAR, C * .66 + FAR * .42), (FAR, 0), (W * .5, 0)]))
        q = joined([H.ring(0, -o, W, k), minus(top, R(s + 1, 0, W * .5, k * .8))]); H.add(q if c == "6" else turned(q, -1, 0, 0, -1, W, C)); return
    if c == "7":
        q = h * 1.10; x = W * H.p.sevenAt; H.add(R(0, C - b, W, C), poly([(W - q, C - b), (W, C - b), (x + q, 0), (x, 0)])); return
    if c == "8":
        k = .535 * C; e = W * .035; H.add(H.ring(e, k - b / 2, W - e, C + o), H.ring(0, -o, W, k + b / 2)); return

def ends(H, W, C, left, up=(.66, .57), low=(.33, .35)):
    """The open ends at the left of 2, 3 and 5, cut as the style cuts its ends."""
    if H.ends == "level": return
    q = joined(H.g.ink)
    for y in left:
        (a, z), way = (up, 1) if y > C / 2 else (low, -1); q = minus(q, poly([(W * .5, C * a), (-FAR, C * a + way * FAR * .36), (-FAR, C * z), (W * .5, C * z)]))
    H.g.ink = [q]

def point(H, c):
    C, s, b, h = H.C, H.s, H.b, H.h
    if c == "&":
        W = H.w(600); q = min(s, 130); v = min(b, 118); f = .5523; l = v / 2 - H.o; n = q / 2; x1, x2, y = W * .16 + n * .5, W * .70, .775 * C
        H.g.line("M", W * .90, .45 * C, "C", W * .90, .18 * C, W * .70, l, W * .42, l, "h", n, .215 * C, "C", n, .46 * C, x2, .46 * C, x2, y, "v", (x1 + x2) / 2, C - v / 2 + H.o, "h", x1, y, "C", x1, .62 * C, W * .36, .46 * C, W * .50, .33 * C, "L", W * 1.12, -.24 * C, wide=q, high=v, cap="butt", mode=("round", f))
        q = joined(H.g.ink); H.g.ink = [minus(q, rect(W * .72, -FAR, FAR, 0))]; return "oo"
    g = H.g; d = s * H.p.dotSize; v = min(d, H.p.dotHigh or d); R = rect
    if c == ".": H.dot(0, v / 2); return "ss"
    if c == ":": z = H.p.colon * C; H.dot(0, C / 2 - z); H.dot(0, C / 2 + z); return "ss"
    if c in ",;":
        q = d * .82; H.add(poly([(-q * .42, v * .92), (q * .58, v * .92), (q * .16, -.17 * C), (-q * .62, -.17 * C)]))
        if c == ";": H.dot(0, H.X - v / 2)
        return "ss"
    if c == "/": q = min(h, 110); H.add(lean(0, -.07 * C, .36 * C * max(H.k, .7), 1.06 * C, q)); return "dd"
    if c in "-\u00ad–—": W = {"–": .56, "—": .95}.get(c, .36) * 640 * max(H.k, .75); y = .5 * H.X; q = min(b, 120 if H.k > .7 else 82); H.add(R(0, y - q / 2, W, y + q / 2)); return "oo"
    if c in "'’‘\"“”„":
        q = d * .72; y = 0 if c != "„" else -.74 * C - .10 * C
        for x in ((0, q * 1.5) if c in "\"“”„" else (0,)): H.add(poly([(x, C + y), (x + q, C + y), (x + q * .8, C * .70 + y), (x + q * .2, C * .70 + y)]))
        return "ss"
    if c == "!": H.dot(0, v / 2); q = s * 1.04; z = v + max(.09 * C, 50); H.add(poly([(-q / 2, C), (q / 2, C), (q * .36, z), (-q * .36, z)])); return "ss"
    if c == "?":
        W = H.w(425); a = H.p.gap2 * C; t = C - b / 2 + H.o; m = W / 2; xl, xr = s / 2, W - s / 2; z = v + max(.08 * C, 46); y1 = .72 * C if not H.lim else C - H.lim[1]
        H.pen("M", xl, a, *H.swing(xl, a, m, t), *H.swing(xr, y1, m, t, False), "C", xr, y1 - .17 * C, m, y1 - .13 * C, m, z + (.13 * C if not H.lim else .09 * C), "L", m, z); ends(H, W, C, (a,)); H.dot(m, v / 2); return "oo"
    if c == "+": q = min(b, 110); r = .24 * C * max(1, H.k * .9); y = .44 * C; H.add(R(0, y - q / 2, 2 * r, y + q / 2), R(r - q / 2, y - r, r + q / 2, y + r)); return "oo"
    if c == "%":
        t = min(s, 96 if H.k < 1.2 else 120) * .82; r = 122 * max(H.k, .62) + (t - 60) * .4; ry = max(r, 122) * C / 700; W = 4 * r + 110 * H.k + t * .4; q = min(h, 96)
        for x, y in ((r, C - ry), (W - r, ry)): H.add(minus(oval(x, y, r, ry), oval(x, y, r - t, ry - t * (b / s) ** .5)))
        H.add(lean(W * .5 - .17 * C * max(H.k, .5) - q / 2, 0, W * .5 + .17 * C * max(H.k, .5) - q / 2, C, q)); return "oo"
    if c == "°": r = .145 * C; H.add(minus(oval(r, C - r, r), oval(r, C - r, r - min(s, .085 * C)))); return "oo"

DRAW = {**{c: upper for c in "ABCDEFGHIJKLMNOPQRSTUVWXYZ"}, **{c: lower for c in "abcdefghijklmnopqrstuvwxyzß"}, **{c: figure for c in "0123456789"}, **{c: point for c in ".:,;/-\u00ad–—'’‘\"“”„!?+%°&"}}

def accent(style, name, big):
    """An accent round x = 0, its foot at y = 0."""
    g = Drawing(style); H = Hand(g); t = min(H.s * .84, H.p.markMax); v = min(t, H.b); hi = H.p.markHigh; k = max(H.k, .74); u = (104 + t * .16) * k; q = t * 1.12
    if name == "acute": g.add(lean(-u * .55, 0, u * .62 - q * .45, hi, q))
    elif name == "grave": g.add(lean(u * .55 - q, 0, -u * .62 - q * .55, hi, q))
    elif name == "caron": g.add(vee(-u * 1.16, u * 1.16, hi, 0, q * .98, q * .72))
    elif name == "circumflex": g.add(turned(vee(-u * 1.16, u * 1.16, hi, 0, q * .98, q * .72), 1, 0, 0, -1, 0, hi))
    elif name == "tilde": g.line("M", -u * 1.2, hi * .32, "C", -u * .7, hi * 1.2, u * .7, hi * -.1, u * 1.2, hi * .78, wide=v * .9, high=v * .9, cap="butt")
    elif name == "diaeresis": d = q * 1.02; [H.dot(x, d * .5 + 6, d) for x in (-u * .86, u * .86)]
    elif name == "dot": d = q * 1.08; H.dot(0, d * .5 + 6, d)
    elif name == "macron": g.add(rect(-u * 1.12, 22, u * 1.12, 22 + v * .95))
    elif name == "breve": g.add(H.ring(-u * 1.02, 0, u * 1.02, hi, "0011", (u * 1.02, hi * .95), s=v * .95, b=v * .9, top=False))
    elif name == "ring": r = 84; g.add(minus(oval(0, r - 8, r), oval(0, r - 8, r - min(t, 48))))
    elif name == "double acute": g.add(lean(-u * 1.0, 0, -u * .30, hi, q * .9)); g.add(lean(u * .12, 0, u * .82, hi, q * .9))
    elif name == "comma": g.add(poly([(-q * .38, -48), (q * .62, -48), (q * .12, -48 - hi * 1.0), (-q * .62, -48 - hi * 1.0)]))
    elif name == "cedilla": g.line("M", 0, 10, "L", 0, -50, "C", u * .85, -50, u * .8, -172, -u * .6, -158, wide=v * .8, high=v * .72, cap="butt")
    elif name == "ogonek": g.line("M", 0, 12, "C", -u * .75, -50, -u * .6, -176, u * .45, -152, wide=v * .8, high=v * .72, cap="butt")
    return g.shape()

def alphabet(style, only=None):
    """All letters of a style: {character: (shape, room)}."""
    out = {}; raw = {}; S = style.side; rise = style.rise; SIDES = bones.SIDES; box = bones.box
    def draw(c):
        g = Drawing(style); own = style.letters.get(c)
        if own: sides = own(Hand(g))
        elif c in DRAW: sides = DRAW[c](Hand(g), c)
        else:
            if c in "@#*" and style.stem > 90: g = Drawing(style.but(wide=max(style.wide, .8), stem=90 if c != "@" else 84, bar=80 if c != "@" else 72))
            f, sides = bones.L[c]; sides = f(g) or sides
        try: return g.shape(), sides or "oo"
        except ValueError as e: raise ValueError("%s, letter %s: %s" % (style.id, c, e))
    def put(c, s, sides, width=None, edges=None):
        """edges: the letter's own sides where an accent stands out of them."""
        a, _, b, _ = edges or box(s)
        if width: dx, adv = (width - (b - a)) / 2 - a, width
        else: l, r = S * SIDES[sides[0]], S * SIDES[sides[1]]; dx, adv = l - a, b - a + l + r
        out[c] = (turned(bones.finish(s, style, c), 1, 0, 0, 1, dx, rise), adv)
    figures = {c: draw(c) for c in "0123456789"}; room = max(box(s)[2] - box(s)[0] for s, _ in figures.values()) + 2 * S * style.figureSide
    for c, (s, _) in figures.items(): put(c, s, "oo", room)
    if only: return out
    for c in set(bones.L) | set(DRAW):
        if c in figures: continue
        s, sides = draw(c); raw[c] = (s, sides)
        if c == "j": b = box(s); put(c, s, sides, None, (0, 0, style.stem, 0)); continue
        put(c, s, sides)
    for c in bones.ACCENTED:
        base, m = unicodedata.normalize("NFD", c); name = bones.MARKS[m]; big = base.isupper()
        if base not in raw: continue
        if c in "ķļņŗĶĻŅĢŖţŢ": name = "comma"
        if c == "ģ": name = "acute"
        s, sides = raw[base]
        if base in "ij" and name not in ("ogonek", "comma"): s = within(s, rect(-FAR, -FAR, FAR, style.X + 1))
        a, _, b, top = box(s); a = 0 if base == "j" else a; b = style.stem if base == "j" else b; x = (a + b) / 2; extra = 0
        if name in ("caron",) and base in "dltL":              # a mark beside the tall letter
            g = Drawing(style); point(Hand(g), "'"); acc = g.shape(); q = box(acc); x = (b if base != "L" else style.stem * 1.0) + style.stem * .28 - q[0]; y = (style.A if base != "L" else style.C) - style.C; extra = (q[2] - q[0] + style.stem * .28) * (base != "L")
            if base == "t": x = b - style.stem * .1 - q[0]; y = style.X + .24 * style.C - style.C; extra = 40
        else:
            acc = accent(style, name, big); y = 0
            if name == "ogonek": x = b - style.stem * .5 if base not in "Uu" else x
            elif name not in ("cedilla", "comma"): y = (style.C if big else style.A if base in "hdlk" else style.X) + style.markGap
        whole = plus(s, turned(acc, 1, 0, 0, 1, x, y)); wide = base in "ijltI" or name in ("ogonek",) or extra
        put(c, whole, sides, None, (a, 0, b + extra, 0) if wide else None)
        if base in "iI" and not extra: over_ = max(0, (box(whole)[2] - box(whole)[0] - (b - a)) / 2 - S * .45); q, adv = out[c]; out[c] = (turned(q, 1, 0, 0, 1, over_, 0), adv + 2 * over_)
    def variant(c, base, more):
        s, sides = raw[base]; g = Drawing(style); g.ink = [s]; more(g, box(s)); put(c, g.shape(), sides, None, box(s))
    put("ı", within(raw["i"][0], rect(-FAR, -FAR, FAR, style.X + 1)), "ss")
    t = min(style.bar, 74); X, C, A = style.X, style.C, style.A
    variant("đ", "d", lambda g, b: g.add(rect(b[2] - style.stem - 120 * style.wide, (X + A) / 2 - t / 2 + 6, b[2] + 46, (X + A) / 2 + t / 2 + 6)))
    for c in "ĐÐ": variant(c, "D", lambda g, b: g.add(rect(b[0] - 58, C / 2 - style.bar * .45, b[0] + style.stem + 90 * style.wide, C / 2 + style.bar * .45)))
    def slashed(k): return lambda g, b: g.add(lean(b[0] - 4, -34, b[2] + 4 - t, k + 34, t))
    variant("ø", "o", slashed(X)); variant("Ø", "O", slashed(C))
    def crossed(y): return lambda g, b: g.add(turned(rect(-108, -t / 2, 108, t / 2), .89, .45, 0, 1, b[0] + style.stem / 2, y))
    variant("ł", "l", crossed(A * .52)); variant("Ł", "L", crossed(C * .46))
    def pair(c, a, b, k):
        (sa, ia), (sb_, ib) = raw[a], raw[b]; p, q = box(sa), box(sb_); put(c, plus(sa, turned(sb_, 1, 0, 0, 1, p[2] - q[0] - k, 0)), ia[0] + ib[1])
    pair("æ", "a", "e", style.stem); pair("œ", "o", "e", style.stem)
    pair("Œ", "O", "E", style.stem if style.rad else style.stem * 1.25)
    if style.rad: pair("Æ", "A", "E", style.stem)
    g = Drawing(style); H = Hand(g); W = H.w(840) + (H.s - 100) * .4; m = W * .47; b_ = H.b; run = (m - H.h * .2) / C; y = C * H.p.barA
    g.add(poly([(0, 0), (H.h, 0), (m + H.s * .4, C - 1), (m + H.s * .4, C), (m - H.h * .2, C)])); g.add(rect(m, 0, m + H.s, C)); g.add(rect(m - H.h * .2, C - b_, W, C)); g.add(rect(m, 0, W, b_)); g.add(rect(m, .51 * C - b_ / 2, W * .97, .51 * C + b_ / 2)); g.add(rect(run * y + H.h * .5, y, m + 2, y + b_)); style.rad or put("Æ", g.shape(), "dd")
    space = style.space
    for c, v in ((" ", space), ("\u00a0", space), ("\u202f", space * .6), ("\u2009", space * .6), ("\u2007", room), ("\u200b", 0)): out[c] = (Path(), v)
    return out

BASE = dict(full=.62, near=.57, fullIn=None, rad=None, radIn=8, ends="level", lean=None, barA=.24, tipM=0, gapC=(.70, .30), gapTurn=(.6, .6), gapS=(.70, .30), gapA=.70, gapE=.31, gapI=70, gap2=.70, gap3=(.725, .275), gap5=.27, gap6=.745, legR="lean",
            digit=490, oneAt=.52, flag=1.12, four4=.1, sevenAt=.17, dotHigh=None, colon=.19, markMax=92, markHigh=138, markGap=52, figureSide=.62, rise=0, space=240, slit=72, tailQ="in", leanN=1.06, spine=-.08, barLow=None, make=alphabet, bar=None)
def style(**k): return Style(**{**BASE, **k})

# ------------------------------------------------------------------ notches

def edges(shape):
    """Every closed line of a shape as pieces: start, end, and the way they set off and arrive."""
    out = []; now = []; at = None; first = None
    for verb, pts in shape.segments:
        if verb == "moveTo": now = []; at = first = pts[0]
        elif verb in ("closePath", "endPath"):
            if at != first and math.dist(at, first) > .01: now.append((at, first, at, first))
            if now: out.append(now)
            now = []
        elif verb == "lineTo":
            if math.dist(at, pts[0]) > .01: now.append((at, pts[0], at, pts[0]))
            at = pts[0]
        else: now.append((at, pts[-1], pts[-2], pts[0])) if len(pts) > 1 else None; at = pts[-1]
    return out

def notched(shape, deep, mouth, bridge=66, least=24, share=.56, limit=.9):
    """Cuts a pointed notch into every inner corner of a shape."""
    def unit(a, b): l = math.dist(a, b) or 1; return ((b[0] - a[0]) / l, (b[1] - a[1]) / l)
    box = around([shape]); ink = painted(shape, box); hh, ww = ink.shape
    def solid(x, y): i, j = int((y - box[1]) / CELL), int((x - box[0]) / CELL); return 0 <= i < hh and 0 <= j < ww and bool(ink[i, j])
    found = []; seen = []
    for ring in edges(shape):
        for k, e in enumerate(ring):
            n = ring[(k + 1) % len(ring)]; p = e[1]; a = unit(e[2] if e[2] != p else e[0], p); q = n[3] if math.dist(n[3], p) > .01 else n[1]; b = unit(p, q); turn = math.degrees(math.atan2(a[0] * b[1] - a[1] * b[0], a[0] * b[0] + a[1] * b[1]))
            if abs(turn) < least: continue
            u, v = (-a[0], -a[1]), b; s = (u[0] + v[0], u[1] + v[1]); l = math.hypot(*s)
            if l < .05: continue
            mid = (s[0] / l, s[1] / l)                         # halfway between the two edges
            half = math.sqrt(max(0, (1 - u[0] * v[0] - u[1] * v[1]) / 2)); reach = min(100, 17 / max(half, .1))      # the sine of half the angle between them
            if solid(p[0] + mid[0] * reach, p[1] + mid[1] * reach): continue                                     # an outer corner: ink lies there
            way = (-mid[0], -mid[1]); t = 12
            if not solid(p[0] + way[0] * 14, p[1] + way[1] * 14): continue
            while t < 4 * deep and solid(p[0] + way[0] * t, p[1] + way[1] * t): t += 5
            if any(math.dist(p, z) < mouth * .5 for z in seen): continue
            seen.append(p); d = min(deep, t * share); m = min(mouth, math.dist(e[0], e[1]) * limit, math.dist(n[0], n[1]) * limit)
            if d < 14 or m < 6: continue
            m = min(m, mouth * .62 / max(half, .2))
            found.append([p, u, v, way, mid, d, m])
    # Two notches that point at each other stay so far apart that the line between them holds.
    tip = lambda q: (q[0][0] + q[3][0] * q[5], q[0][1] + q[3][1] * q[5])
    for _ in range(14):
        for i, a in enumerate(found):
            for c in found[i + 1:]:
                z = min(math.dist(tip(a), tip(c)), math.dist(tip(a), c[0]), math.dist(tip(c), a[0]))
                if z < bridge: a[5] *= .92; c[5] *= .92
    for p, u, v, way, mid, d, m in found:
        if d > 16: shape = minus(shape, poly([(p[0] + u[0] * m, p[1] + u[1] * m), (p[0] + way[0] * d, p[1] + way[1] * d), (p[0] + v[0] * m, p[1] + v[1] * m), (p[0] + mid[0] * m * .3, p[1] + mid[1] * m * .3)]))
    return shape

def smooth(r):
    """A last hand that takes the edge off every outer corner."""
    return lambda shape, style, name: shape if name.startswith("sym:") else soft(shape, r)
def trapped(shape, style, name):
    if name.startswith("sym:"): return shape
    if name in "łŁQSs.,:;!?&@%()[]'’‘\"“”„-–—\u00ad": return shape
    k = {"K": .6, "k": .5, "a": .8, "æ": .6, "ķ": .5}.get(name, 1.0)
    return notched(shape, style.stem * .92 * k, style.stem * .34, bridge=60)

# ------------------------------------------------------------------ symbols

def bare(style):
    """The same style without its own symbols, for a symbol it takes over as the others draw it."""
    return style.but(symbols={})
def plain(g, n, across=1.0, up=1.0, at=(12, 12)):
    """The common drawing, its places drawn apart or together while the lines keep their thickness."""
    keep, place = g.p, g.place; g.p = bare(keep)
    if (across, up) != (1.0, 1.0): g.place = lambda x, y: Symbol.place(g, 12 + (x - at[0]) * across, 12 + (y - at[1]) * up)
    signs_.draw(g, n); g.p, g.place = keep, place
def whole(g, across, up, x=0.0, y=0.0):
    """All drawn so far made wider or lower about the middle."""
    u = g.u; f = lambda p: turned(p, across, 0, 0, up, 500 * (1 - across) + x * u, MIDDLE * (1 - up) - y * u); g.ink = [f(p) for p in g.ink]; g.dim = [f(p) for p in g.dim]
def halfplane(S, x0=None, x1=None, y0=None, y1=None):
    """Everything between two uprights or two levels, in squares."""
    a, b = S.at((0 if x0 is None else x0, 30 if y1 is None else y1), (24 if x1 is None else x1, -6 if y0 is None else y0)); return rect(-FAR if x0 is None else a[0], a[1], FAR if x1 is None else b[0], b[1])
def struck(S, wide, gap=None, a=(2.5, 2.6), b=(21.5, 21.4), cap=None):
    """A line across everything, with clear air on both sides of it."""
    g = S.g; g.cut(S.pen_("M", *a, "L", *b, wide=wide + 2 * (gap or S.gap), cap="round")); S.lit(S.pen_("M", *a, "L", *b, wide=wide, cap=cap))
def filled(S, body, n, part, bolt=None, gap=1.1, back=None):
    """A battery's body filled to n tenths: part(n) is the full side; a bolt stands in its own clear room."""
    room = grown(bolt, gap * S.u) if bolt else None; full = part(n) if n else None
    for shape, on in ((within(body, full) if n else None, True), ((minus(back or body, full) if n else back or body) if n < 10 else None, False)):
        if shape is None: continue
        if room:
            shape = minus(shape, room); q = .30 * S.u; core = signs_.erode(shape, q)            # slivers beside the bolt fall away
            if not len(list(core.segments)): continue
            shape = within(shape, grown(core, 1.3 * q))
        S.lit(shape, on)
    if bolt: S.lit(bolt)
def bolt_(S, x, y, k, tall=1.0, r=.45): return soft(poly(S.at(*[(x + (a - 12) * k, y + (b - 12) * k * tall) for a, b in signs_.BOLT])), r * S.u)
def cross(S, x, y, r, wide): return joined([S.pen_("M", x - r, y - r, "L", x + r, y + r, wide=wide, cap="butt"), S.pen_("M", x + r, y - r, "L", x - r, y + r, wide=wide, cap="butt")])
def level(n):
    """battery-7, charging-3 and battery-none: how full, with a bolt, or missing."""
    base, _, k = n.partition("-"); return (int(k), base == "charging", False) if k.isdigit() else (0, False, True)

# ---- Flow

def flowSymbol(g, n):
    S = Shapes(g)
    if n.startswith(("battery", "charging")):
        k, bolt, none = level(n); body = S.box(.9, 5.4, 20.5, 18.6, 4.5); nub = within(S.disc(20.4, 12, 3.0), halfplane(S, x0=21.5))
        filled(S, body, k, lambda k: halfplane(S, x1=.9 + 19.6 * k / 10), bolt_(S, 10.7, 12, .90, r=.7) if bolt else None, 1.15); S.lit(nub, k >= 10)
        if none: g.cut(cross(S, 10.7, 12, 2.6, 1.9))
    elif n == "wired" or n == "wired-off":
        hole = S.poly((5.9, 17.8), (5.9, 10.4), (8.8, 10.4), (8.8, 7.2), (15.2, 7.2), (15.2, 10.4), (18.1, 10.4), (18.1, 17.8), r=.8)
        S.lit(minus(S.box(1.4, 2.4, 22.6, 21.6, 5.2), hole)); [S.lit(S.box(x - .75, 13.4, x + .75, 17.8, .5)) for x in (8.6, 12, 15.4)]
        if n.endswith("off"): struck(S, 2.1)
    else: plain(g, n)

# ---- Duo: a heavy first part and a fine second one

THIN = 1.5
def duoSymbol(g, n):
    S = Shapes(g); base, _, k = n.partition("-"); on = S.lit; u = S.u; k = int(k) if k.isdigit() else None
    line = lambda *o, wide=THIN, cap="butt": S.pen_(*o, wide=wide, cap=cap)
    def rim(p, w=THIN): return minus(p, signs_.erode(p, w * u))                      # a fine line just inside a shape's edge
    def glass(p, w=THIN): on(rim(p, w)); on(signs_.erode(p, (w - .02) * u), False)    # and a faint pane within it
    if base == "wifi":
        c = 4 if k is None else k; cy = 20.4
        on(soft(within(S.disc(12, cy, 4.25), poly(S.at((12, cy + .2), (0, cy - 11.8), (24, cy - 11.8)))), .5 * u), c > 0)
        for i, a in ((2, 5.6), (3, 10.0)):
            if c >= i: on(S.band(12, cy, a, a + 3.05, 45, 135, .5))
            else: on(S.bow(12, cy, a + 1.52, 45, 135, wide=THIN, cap="butt"))
        on(S.bow(12, cy, 15.2, 45, 135, wide=1.4, cap="butt"))
        if n == "wifi-off": struck(S, THIN * 1.15, 1.15)
    elif base == "mobile":
        for i in range(4):
            h = 6.2 + i * 4.8; x = 3.3 + i * 5.8; on(S.box(x - 2.2, 22 - h, x + 2.2, 22, .9) if k > i else line("M", x, 22 - h, "L", x, 22))
    elif base in ("battery", "charging"):
        k, bolt, none = level(n); body = S.box(.9, 5.2, 20.7, 18.8, 4.2); fine = rim(body); part = halfplane(S, x1=.9 + 19.8 * k / 10); b = bolt_(S, 10.8, 12, .94, r=.3) if bolt else None
        ink = joined([fine, within(body, part)]) if k else fine; pane = minus(signs_.erode(body, (THIN - .02) * u), part) if k else signs_.erode(body, (THIN - .02) * u)
        if b: q = grown(b, 1.05 * u); ink = minus(ink, q); pane = minus(pane, q); on(b)
        on(ink)
        if k < 10: on(pane, False)
        if none: on(cross(S, 10.8, 12, 2.7, 2.6))
        on(line("M", 22.6, 9.6, "L", 22.6, 14.4))
    elif base == "bluetooth":
        w = 2.6; x = 12.4 if n != "bluetooth-on" else 11.0
        on(S.pen_("M", x - .1, 12, "L", x + 5.5, 16.8, "L", x, 20.9, "L", x, 3.1, "L", x + 5.5, 7.2, "L", x - .1, 12, wide=w, cap="butt", mode=("round", .55)))
        for s in (1, -1): on(line("M", x - .8, 12 - .6 * s, "L", x - 6.4, 12 - 5.2 * s))
        if n.endswith("on"): on(S.bow(13.4, 12, 8.4, -32, 32, wide=THIN, cap="butt"))
        if n.endswith("off"): struck(S, THIN * 1.15, 1.15)
    elif base == "volume":
        cone = S.poly((1.2, 8.0), (5.6, 8.0), (11.6, 2.8), (11.6, 21.2), (5.6, 16.0), (1.2, 16.0), r=.7)
        if k == 0: on(turned(cone, 1.06, 0, 0, 1.06, (12 - 6.4 * 1.06) * u, -.06 * MIDDLE)); struck(S, THIN * 1.15, 1.15); return
        on(cone); [on(S.bow(10.6, 12, q, -52, 52, wide=THIN, cap="butt"), k > i) for i, q in enumerate((4.9, 8.4, 11.9))]
    elif base == "bell":
        y = 0; on(S.path("M", 12, 2.2, "C", 7.8, 2.2, 5.6, 5.2, 5.6, 9.0, "L", 5.6, 12.4, "C", 5.6, 14.2, 3.4, 15.2, 3.4, 18.2, "L", 20.6, 18.2, "C", 20.6, 15.2, 18.4, 14.2, 18.4, 12.4, "L", 18.4, 9.0, "C", 18.4, 5.2, 16.2, 2.2, 12, 2.2, "Z", r=.5))
        on(S.bow(12, 17.6, 4.7, 207, 333, wide=THIN, cap="butt"))
        if n.endswith("on"): on(S.bow(12, 9.4, 9.3, 28, 62, wide=THIN, cap="butt")); on(S.bow(12, 9.4, 9.3, 118, 152, wide=THIN, cap="butt"))
        if n.endswith("off"): struck(S, THIN * 1.15, 1.15)
    elif base == "wired":
        for b in ((8.2, 1.6, 15.8, 8.4), (1.0, 15.6, 8.6, 22.4), (15.4, 15.6, 23.0, 22.4)): on(S.box(*b, 1.7))
        on(line("M", 12, 8, "L", 12, 12)); on(line("M", 4.8, 16, "L", 4.8, 12, "L", 19.2, 12, "L", 19.2, 16))
        if n.endswith("off"): struck(S, THIN * 1.15, 1.15)
    elif base == "mic":
        on(S.box(7.6, 1.2, 16.4, 14.6, 4.4)); on(line("M", 4.0, 10.4, "v", 12, 18.4, "h", 20.0, 10.4)); on(line("M", 12, 18.0, "L", 12, 22.8)); on(line("M", 8.2, 22.1, "L", 15.8, 22.1))
        if n.endswith("off"): struck(S, THIN * 1.15, 1.15)
    elif n == "headphones": on(line("M", 3.4, 15, "L", 3.4, 11.4, "v", 12, 2.6, "h", 20.6, 11.4, "L", 20.6, 15)); [on(S.box(*b, 2.2)) for b in ((1.6, 12.8, 8.2, 22.2), (15.8, 12.8, 22.4, 22.2))]
    elif n == "clipboard":
        glass(S.box(3.4, 3.8, 20.6, 22.8, 3.0)); clip = S.box(7.2, 1.2, 16.8, 7.2, 1.5); g.cut(grown(clip, 1.0 * u)); on(clip); [on(line("M", 7.0, y, "L", x, y, wide=2.6)) for y, x in ((12.4, 17.0), (17.4, 13.4))]
    elif n in ("brightness", "sun"):
        on(S.disc(12, 12, 5.6)); [on(line("M", 12 + 7.6 * math.cos(a), 12 + 7.6 * math.sin(a), "L", 12 + 11.4 * math.cos(a), 12 + 11.4 * math.sin(a))) for a in [math.radians(45 * i) for i in range(8)]]
    elif n in ("night", "moon"):
        disc = S.disc(12, 12, 10.8); shade = S.disc(16.6, 8.6, 8.6); on(minus(disc, shade)); on(minus(within(rim(disc), shade), grown(minus(disc, shade), .02 * u))); on(signs_.erode(within(disc, shade), (THIN - .02) * u), False)
    elif n in ("up", "down", "left", "right"):
        q = lambda x, y: {"up": (x, y), "down": (x, 24 - y), "left": (y, x), "right": (24 - y, x)}[n]
        on(S.pen_("M", *q(3.6, 13.8), "L", *q(12, 5.4), "L", *q(20.4, 13.8), wide=3.6, cap="butt")); on(line("M", *q(4.4, 19.4), "L", *q(12, 11.8), "L", *q(19.6, 19.4)))
    elif n == "hotspot": on(S.disc(12, 12, 3.6)); [on(S.bow(12, 12, a, s - 48, s + 48, wide=THIN, cap="butt")) for a in (6.8, 10.6) for s in (0, 180)]
    elif n == "lock": on(S.box(3.2, 10.6, 20.8, 22.8, 2.8)); on(line("M", 6.8, 11, "L", 6.8, 7.2, "v", 12, 2.0, "h", 17.2, 7.2, "L", 17.2, 11))
    elif n == "vpn": q = S.disc(7.4, 12, 6.4); on(minus(q, S.disc(6.8, 12, 2.0))); on(line("M", 13, 12, "L", 23, 12)); on(line("M", 17.6, 12, "L", 17.6, 15.8)); on(line("M", 22.25, 12, "L", 22.25, 16.8))
    elif n == "drive": on(S.box(4.4, 9.4, 19.6, 22.8, 2.8)); on(within(rim(S.box(7.2, 1.4, 16.8, 14, 1.0)), halfplane(S, y1=9.6))); [on(S.box(x - .9, 4.4, x + .9, 6.4, .2)) for x in (10.2, 13.8)]
    elif n == "note": [on(turned(S.disc(x, y, 3.9), 1, 0, 0, 1)) for x, y in ((5.6, 18.6), (17.6, 16.4))]; on(line("M", 8.7, 18.6, "L", 8.7, 5.0, "L", 20.7, 2.6, "L", 20.7, 16.4)); on(line("M", 8.7, 9.2, "L", 20.7, 6.8))
    elif n == "play": on(rim(S.disc(12, 12, 11.2))); on(S.poly((8.4, 6.4), (18.0, 12), (8.4, 17.6), r=.7))
    elif n == "pause": on(S.box(4.4, 3.2, 11.6, 20.8, 1.4)); on(line("M", 16.6, 3.2, "L", 16.6, 20.8, wide=2.0))
    elif n == "phone": glass(S.box(5.0, .9, 19.0, 23.1, 3.0)); on(line("M", 9.2, 18.9, "L", 14.8, 18.9, wide=2.6)); 
    elif n == "printer": on(S.box(1.2, 8.0, 22.8, 18.4, 2.6)); paper = S.box(6.0, 13.8, 18.0, 22.8, 1.0); g.cut(grown(paper, .9 * u)); glass(paper); on(line("M", 6.75, 7.1, "L", 6.75, 1.9, "L", 17.25, 1.9, "L", 17.25, 7.1))
    elif n == "update": on(rim(S.disc(12, 12, 11.2))); on(line("M", 12, 5.6, "L", 12, 14, wide=3.0)); on(S.poly((6.4, 11.6), (17.6, 11.6), (12, 18.4), r=.4))
    elif n == "keyboard": glass(S.box(.9, 4.4, 23.1, 19.6, 3.0)); [on(S.box(x - 1.35, 7.9, x + 1.35, 10.6, .4)) for x in (5.4, 9.8, 14.2, 18.6)]; on(line("M", 6.6, 14.8, "L", 17.4, 14.8, wide=2.6))
    elif n == "camera": on(S.box(.8, 5.0, 15.6, 19.0, 3.0)); glass(S.poly((16.9, 10.6), (23.2, 6.0), (23.2, 18.0), (16.9, 13.4), r=.3), 1.3)
    elif n == "touchpad": b = S.box(1.2, 3.2, 22.8, 20.8, 3.0); glass(b); on(minus(within(b, halfplane(S, y0=14.0)), line("M", 12, 13, "L", 12, 24, wide=1.3)))
    elif n == "shield":
        b = S.path("M", 12, 1.0, "L", 21.4, 4.4, "L", 21.4, 11.2, "C", 21.4, 17.2, 17.4, 21.2, 12, 23.2, "C", 6.6, 21.2, 2.6, 17.2, 2.6, 11.2, "L", 2.6, 4.4, "Z", r=.6); glass(b); on(within(b, halfplane(S, x1=12.02)))
    elif n == "power": on(S.bow(12, 13.2, 9.2, 125, 415, wide=THIN, cap="butt")); on(line("M", 12, 1.4, "L", 12, 12.2, wide=3.4))
    elif n == "info": on(rim(S.disc(12, 12, 11.2))); on(line("M", 12, 10.6, "L", 12, 18.2, wide=3.0)); on(S.disc(12, 7.2, 1.8))
    elif n == "warning": on(rim(S.poly((12, .4), (24.2, 22.0), (-.2, 22.0), r=2.0))); on(line("M", 12, 7.8, "L", 12, 14.2, wide=3.0)); on(S.disc(12, 17.4, 1.75))
    elif n == "cloud": c = signs_.cloud(S, -.9, 1.9, .94); back = signs_.cloud(S, 1.6, -2.4, .80); on(minus(rim(back), grown(c, 1.1 * u))); on(c)
    elif n == "sun-cloud":
        c = signs_.cloud(S, -.4, 3.5, .88); g.ink = [rim(S.disc(15.0, 8.8, 4.8))] + [line("M", 15.0 + 6.4 * math.cos(a), 8.8 + 6.4 * math.sin(a), "L", 15.0 + 8.1 * math.cos(a), 8.8 + 8.1 * math.sin(a)) for a in [math.radians(45 * i) for i in range(8)]]; g.cut(grown(c, 1.1 * u)); on(c)
    elif n in ("rain", "snow", "storm"):
        c = signs_.cloud(S, 0, -3.6, .94)
        if n == "storm": b = soft(poly(S.at((13.8, 11.0), (7.4, 18.0), (11.3, 18.0), (9.6, 23.4), (16.4, 15.8), (12.6, 15.8))), .3 * u); on(minus(c, grown(b, 1.1 * u))); on(b)
        else: on(c); [on(line("M", x, 17.8, "L", x - (1.8 if n == "rain" else 0), 22.8)) for x in ((7.4, 12.9, 18.4) if n == "rain" else ())]; n == "snow" and [on(cross(S, x, 20.3, 1.55, 1.2)) for x in (6.4, 12, 17.6)]
    elif n == "fog": [on(line("M", a, y, "L", b, y, wide=w)) for a, b, y, w in ((5.0, 21.0, 3.8, THIN), (1.4, 17.4, 8.6, 3.2), (6.6, 22.6, 14.4, 3.2), (3.0, 19.0, 19.4, THIN))]
    elif n == "calendar":
        b = S.box(2.0, 2.8, 22.0, 22.6, 3.0); glass(b); on(within(b, halfplane(S, y1=9.2))); on(S.box(13.0, 13.2, 18.4, 18.6, .8)); [(g.cut(line("M", x, 0, "L", x, 5.2, wide=THIN + 2.0)), on(line("M", x, 1.0, "L", x, 5.2))) for x in (7.6, 16.4)]
    elif n == "search": glass(S.disc(9.8, 9.8, 8.8)); on(line("M", 16.0, 16.0, "L", 22.0, 22.0, wide=4.0))
    elif n == "settings":
        d = [math.radians(45 * i) for i in range(8)]; b = joined([S.disc(12, 12, 8.6)] + [S.disc(12 + 8.0 * math.cos(a), 12 + 8.0 * math.sin(a), 3.0) for a in d]); on(rim(b)); on(minus(S.disc(12, 12, 5.6), S.disc(12, 12, 2.2)))
    elif n == "mail": b = S.box(1.0, 3.8, 23.0, 20.2, 2.8); glass(b); on(within(b, poly(S.at((-2, 3.0), (26, 3.0), (26, 3.9), (12, 14.2), (-2, 3.9)))))
    else: plain(g, n)

# ---- Wide: everything long and low; its lines stand heavy and lie finer, as in its letters

LOW = .70
def wideSymbol(g, n):
    S = Shapes(g); base, _, k = n.partition("-"); on = S.lit; u = S.u; k = int(k) if k.isdigit() else None; w = 3.1
    if base == "wifi":
        c = 4 if k is None else k; cy = 20.6; a = 37
        on(soft(within(S.disc(12, cy, 5.0), poly(S.at((12, cy + .4), (12 - 20, cy - 20 * math.tan(math.radians(a))), (12, -40), (12 + 20, cy - 20 * math.tan(math.radians(a)))))), .6 * u), c > 0)
        for i, r in ((2, 6.5), (3, 11.1)): on(S.band(12, cy, r, r + 3.2, a, 180 - a, .6), c >= i)
        whole(g, 1.0, LOW * 1.12)
        if n == "wifi-off": struck(S, 2.3, 1.2, (2.6, 4.9), (21.4, 19.1))
        return
    if base in ("battery", "charging"):
        k, bolt, none = level(n); body = S.box(.4, 4.6, 21.2, 19.4, 5.2); nub = S.box(22.1, 8.6, 23.6, 15.4, .7); b = poly(S.at(*[(10.8 + (x - 12) * 1.42, 12 + (y - 12) * 1.12) for x, y in signs_.BOLT])) if bolt else None
        filled(S, body, k, lambda k: halfplane(S, x1=.4 + 20.8 * k / 10), soft(b, .4 * u) if b else None, 1.2); on(nub, k >= 10)
        if none: g.cut(cross(S, 10.8, 12, 3.2, 2.4))
    elif base == "bluetooth":
        on(S.pen_("M", 3.6, 6.4, "L", 19.6, 17.4, "L", 12, 22.6, "L", 12, 1.4, "L", 19.6, 6.6, "L", 3.6, 17.6, wide=w, cap="butt"))
        if n.endswith("on"): [on(S.box(x, 9.6, x + 2.4, 14.4, .8)) for x in (.5, 21.1)]
    elif base == "volume":
        cone = S.poly((.6, 7.0), (5.0, 7.0), (12.0, 1.6), (12.0, 22.4), (5.0, 17.0), (.6, 17.0), r=.9)
        if k == 0: on(turned(cone, 1, 0, 0, 1, 5.7 * u, 0))
        else: on(cone); [on(S.bow(7.2, 12, r, -a, a, wide=2.3, cap="butt"), k > i) for i, (r, a) in enumerate(((7.6, 36), (11.4, 41), (15.2, 43)))]
    elif base == "bell":
        on(S.path("M", 12, 1.4, "C", 6.4, 1.4, 3.6, 4.6, 3.6, 9.6, "C", 3.6, 13.4, .6, 13.8, .6, 17.6, "L", 23.4, 17.6, "C", 23.4, 13.8, 20.4, 13.4, 20.4, 9.6, "C", 20.4, 4.6, 17.6, 1.4, 12, 1.4, "Z", r=.6)); on(S.box(7.0, 19.4, 17.0, 23.2, 1.9))
        if n.endswith("on"): d = S.disc(20.0, 4.2, 3.6); g.cut(grown(d, 1.3 * u)); on(d)
    elif base == "wired":
        hole = S.poly((4.6, 18.6), (4.6, 10.6), (8.0, 10.6), (8.0, 6.6), (16.0, 6.6), (16.0, 10.6), (19.4, 10.6), (19.4, 18.6), r=.5)
        on(minus(S.box(.5, 1.8, 23.5, 22.2, 5.0), hole)); [on(S.box(x - 1.0, 13.4, x + 1.0, 18.6, .3)) for x in (7.9, 12, 16.1)]
    elif base == "mic":
        on(S.box(6.2, .8, 17.8, 14.4, 5.0)); on(S.pen_("M", 2.4, 9.6, "v", 12, 18.4, "h", 21.6, 9.6, wide=2.6, cap="butt")); on(S.pen_("M", 12, 18.0, "L", 12, 23.4, wide=3.0, cap="butt")); on(S.box(6.8, 21.2, 17.2, 23.6, .4))
    elif n == "clipboard":
        clip = S.box(6.4, .8, 17.6, 6.8, 2.2); on(S.apart(S.box(.8, 3.4, 23.2, 23.2, 4.4), clip, 1.3)); on(clip); g.cut(joined([S.box(5.2, 10.6, 18.8, 12.9, .5), S.box(5.2, 16.0, 13.2, 18.3, .5)]))
    elif n in ("up", "down"): s = 1 if n == "up" else -1; on(S.pen_("M", 2.4, 12 + 4.9 * s, "L", 12, 12 - 4.9 * s, "L", 21.6, 12 + 4.9 * s, wide=3.8, cap="butt"))
    elif n in ("left", "right"): s = 1 if n == "left" else -1; on(S.pen_("M", 12 + 6.0 * s, 1.8, "L", 12 - 5.4 * s, 12, "L", 12 + 6.0 * s, 22.2, wide=3.9, cap="butt"))
    elif n in ("brightness", "sun"):
        on(S.disc(12, 12, 5.6)); [on(S.box(12 + x - 1.25 - e, 12 + y - 1.4, 12 + x + 1.25 + e, 12 + y + 1.4, .7)) for x, y, e in ((-9.8, 0, .4), (9.8, 0, .4), (0, -9.6, 0), (0, 9.6, 0), (-7.4, -7.4, 0), (7.4, -7.4, 0), (-7.4, 7.4, 0), (7.4, 7.4, 0))]
    elif n in ("night", "moon"): on(soft(minus(S.disc(12, 12, 11.2), S.disc(17.0, 7.2, 9.2)), .5 * u))
    elif n == "phone": on(minus(S.box(.6, 3.4, 23.4, 20.6, 4.4), S.box(19.0, 8.6, 20.8, 15.4, .8)))
    elif n == "settings":
        for y, x in ((4.4, 16.4), (12, 7.6), (19.6, 15.2)): q = S.box(x - 3.0, y - 3.4, x + 3.0, y + 3.4, 1.6); on(minus(S.box(.6, y - 1.6, 23.4, y + 1.6, .6), grown(q, 1.2 * u))); on(q)
    elif base == "mobile":
        for i in range(4): h = 6.4 + i * 5.2; x = .8 + i * 5.8; on(S.box(x, 22.8 - h, x + 4.8, 22.8, 1.2), k > i)
    elif n == "search": on(g.stroked(turned(oval(0, 0, 7.8 * u), 1, 0, 0, 1, *S.at((9.8, 9.6))[0]), 3.0 * u)); on(S.pen_("M", 15.4, 15.2, "L", 22.0, 22.0, wide=3.9, cap="butt"))
    elif n == "vpn": on(minus(S.disc(7.0, 12, 6.6), S.disc(6.2, 12, 2.3))); on(S.box(12.6, 9.9, 23.5, 13.6, .5)); on(S.box(20.4, 12, 23.5, 18.6, .5)); on(S.box(15.6, 12, 18.6, 17.4, .5))
    elif n == "pause": [on(S.box(x, 2.6, x + 7.4, 21.4, 1.9)) for x in (3.2, 13.4)]
    elif n == "play": on(S.poly((3.4, 1.2), (23.0, 12), (3.4, 22.8), r=1.2))
    elif n == "fog": [on(S.box(a, y, b, y + 3.5, 1.0)) for a, b, y in ((5.0, 21.2, 1.4), (.8, 16.6, 7.4), (7.2, 23.2, 13.4), (3.2, 18.6, 19.4))]
    elif n in ("cloud", "rain", "snow", "storm", "sun-cloud"):
        q = .95; puff = lambda x, y, m: joined([S.disc(12 + (a - 12) * m * q + x, 12 + (b - 12) * m + y, c * m) for a, b, c in ((5.4, 14.4, 5.6), (12.2, 9.8, 7.4), (18.6, 14.8, 5.2))] + [S.box(12 - 6.6 * m * q + x, 12 + m + y, 12 + 6.6 * m * q + x, 12 + 8.0 * m + y, .01)])
        if n == "cloud": on(puff(.2, .8, .98))
        elif n == "sun-cloud": c = puff(1.8, 4.2, .82); on(S.disc(8.2, 8.0, 4.6)); [on(S.box(8.2 + x - e, 8.0 + y - f, 8.2 + x + e, 8.0 + y + f, .4)) for x, y, e, f in ((0, -7.8, 1.1, 1.3), (-6.7, 0, 1.0, 1.4), (-5.2, -5.6, 1.0, 1.3), (5.2, -5.6, 1.0, 1.3), (-5.2, 5.6, 1.0, 1.3))]; g.cut(grown(c, 1.35 * u)); on(c)
        else:
            c = puff(0, -3.2, .94)
            if n == "storm": b = soft(poly(S.at((15.6, 9.4), (5.8, 18.4), (11.2, 18.4), (8.4, 25.4), (18.6, 15.4), (13.2, 15.4))), .3 * u); on(minus(c, grown(b, 1.3 * u))); on(b)
            else: on(c); [on(S.pen_("M", x + .9, 18.6, "L", x - .9, 24.4, wide=2.8, cap="butt") if n == "rain" else S.box(x - 1.7, 19.2, x + 1.7, 23.4, 1.2)) for x in (5.8, 12, 18.2)]
    elif n == "headphones": on(S.pen_("M", 2.6, 14.4, "L", 2.6, 11.6, "v", 12, 2.4, "h", 21.4, 11.6, "L", 21.4, 14.4, wide=2.9, cap="butt")); [on(S.box(*b, 2.0)) for b in ((.8, 13.0, 8.0, 22.8), (16.0, 13.0, 23.2, 22.8))]
    else:
        kx, q = {"lock": (1.26, 0), "pause": (1.45, 0), "play": (1.2, 0), "drive": (1.4, 0), "note": (1.08, 0), "info": (1, 0), "shield": (1.2, 0), "power": (1.18, 0), "flight": (1.05, 0), "calendar": (1.2, 0), "camera": (1.04, 0), "printer": (1.1, 0), "touchpad": (1.1, 0), "keyboard": (1.06, 0), "mail": (1.06, 0), "fog": (1.12, 0), "hotspot": (1, 0)}.get(n.removesuffix("-off"), (1, 0)); plain(g, n.removesuffix("-off"), kx, 1.0 if n in ("keyboard", "note", "info") else 1.06 if n not in ("lock", "warning", "update", "drive", "phone", "calendar", "flight", "shield") else 1.0)
    whole(g, 1.0, LOW)
    if n.endswith("-off") or n == "volume-0": struck(S, 2.3, 1.2, (2.6, 4.9), (21.4, 19.1))

# ---- Tower: everything slim and upright, cut from slabs with narrow slits between them

def towerSymbol(g, n):
    S = Shapes(g); base, _, k = n.partition("-"); on = S.lit; u = S.u; k = int(k) if k.isdigit() else None; R = 2.3; G = 1.3
    slab = lambda x0, y0, x1, y1, r=.35: S.box(x0, y0, x1, y1, r)
    line = lambda *o, wide=2.4: S.pen_(*o, wide=wide, cap="butt")
    strike = lambda: struck(S, 2.1, 1.15, (4.6, 1.8), (19.4, 22.2))
    if base == "wifi":
        c = 4 if k is None else k; cy = 25.4; a = 23.5
        for i, (r0, r1) in enumerate(((2.6, 8.6), (9.9, 16.0), (17.3, 23.6))): on(S.band(12, cy, r0, r1, 90 - a, 90 + a, .5) if i else soft(within(minus(S.disc(12, cy, r1), halfplane(S, y0=23.4)), poly(S.at((12, cy + 1.0), (12 - 15 * math.tan(math.radians(a)), cy - 14), (12 + 15 * math.tan(math.radians(a)), cy - 14)))), .5 * u), c > i)
        if n == "wifi-off": strike()
    elif base == "mobile": [on(slab(3.5 + i * 4.5, 22.8 - 6.6 - i * 5.0, 6.9 + i * 4.5, 22.8, .7), k > i) for i in range(4)]
    elif base in ("battery", "charging"):
        k, bolt, none = level(n); body = slab(6.3, 3.6, 17.7, 23.4, R); nub = slab(9.3, .6, 14.7, 2.5, .6)
        filled(S, body, k, lambda k: halfplane(S, y0=23.4 - 19.8 * k / 10), bolt_(S, 12, 13.5, .66, 1.22, r=.25) if bolt else None, 1.05); on(nub, k >= 10)
        if none: g.cut(cross(S, 12, 13.5, 2.5, 2.0))
    elif base == "bluetooth":
        x = 11.9; on(line("M", x - 4.8, 6.6, "L", x + 4.6, 16.8, "L", x, 20.5, "L", x, 3.5, "L", x + 4.6, 7.2, "L", x - 4.8, 17.4, wide=2.5))
        if n.endswith("on"): [on(slab(q, 9.4, q + 2.0, 14.6)) for q in (2.4, 19.6)]
        if n.endswith("off"): strike()
    elif base == "volume":
        cone = S.poly((2.2, 8.0), (5.4, 8.0), (10.4, 1.4), (10.4, 22.6), (5.4, 16.0), (2.2, 16.0), r=.45)
        if k == 0: on(turned(cone, 1, 0, 0, 1, 5.7 * u, 0)); strike()
        else: on(cone); [on(slab(x, 12 - h, x + 2.4, 12 + h, .6), k > i) for i, (x, h) in enumerate(((12.0, 3.6), (15.8, 6.6), (19.6, 9.8)))]
    elif base == "bell":
        on(sb(*S.at((6.4, 15.8))[0], *S.at((17.6, 1.0))[0], (5.0 * u, 6.0 * u), (5.0 * u, 6.0 * u), f=.62)); on(slab(4.2, 15.0, 19.8, 18.4, .5)); on(slab(9.0, 19.8, 15.0, 23.2, 1.2))
        if n.endswith("on"): d = slab(15.4, .8, 20.6, 7.0, 1.6); g.cut(grown(d, G * u)); on(d)
        if n.endswith("off"): strike()
    elif base == "wired":
        hole = poly(S.at((7.2, 20.0), (7.2, 10.2), (9.4, 10.2), (9.4, 4.4), (14.6, 4.4), (14.6, 10.2), (16.8, 10.2), (16.8, 20.0))); on(minus(slab(4.4, .9, 19.6, 23.1, R), hole)); [on(slab(x - .75, 13.0, x + .75, 20.6, .1)) for x in (9.7, 12, 14.3)]
        if n.endswith("off"): strike()
    elif base == "mic":
        on(slab(8.0, .8, 16.0, 14.6, 3.0)); on(S.g.stroked(S.g.path("M", 5.6, 9.6, "L", 5.6, 14.6, "v", 8.8, 17.8, "L", 15.2, 17.8, "h", 18.4, 14.6, "L", 18.4, 9.6, mode=("round", .6)), 2.2 * u, None, "butt")); on(slab(10.8, 17.6, 13.2, 23.2, .2)); on(slab(7.4, 21.2, 16.6, 23.4, .3))
        if n.endswith("off"): strike()
    elif n == "headphones": on(S.g.stroked(S.g.path("M", 5.4, 14, "L", 5.4, 7.4, "v", 10.0, 2.2, "L", 14.0, 2.2, "h", 18.6, 7.4, "L", 18.6, 14, mode=("round", .6)), 2.4 * u, None, "butt")); [on(slab(*b, 1.2)) for b in ((4.2, 12.0, 9.2, 23.2), (14.8, 12.0, 19.8, 23.2))]
    elif n == "clipboard":
        clip = slab(8.4, .7, 15.6, 5.6, 1.1); on(S.apart(slab(4.8, 2.8, 19.2, 23.4, R), clip, 1.15)); on(clip); g.cut(joined([slab(8.0, y, x, y + 1.9, .2) for y, x in ((9.6, 16.0), (13.6, 16.0), (17.6, 13.0))]))
    elif n in ("up", "down"): s = 1 if n == "up" else -1; on(line("M", 5.6, 12 + 7.4 * s, "L", 12, 12 - 5.2 * s, "L", 18.4, 12 + 7.4 * s, wide=3.3))
    elif n in ("left", "right"): s = 1 if n == "left" else -1; on(line("M", 12 + 3.8 * s, 1.8, "L", 12 - 3.4 * s, 12, "L", 12 + 3.8 * s, 22.2, wide=3.3))
    elif n in ("brightness", "sun"):
        on(slab(8.4, 7.2, 15.6, 16.8, 2.4)); [on(slab(*b, .3)) for b in ((10.9, .8, 13.1, 5.4), (10.9, 18.6, 13.1, 23.2), (4.4, 9.6, 6.6, 14.4), (17.4, 9.6, 19.6, 14.4), (5.6, 2.8, 7.8, 6.6), (16.2, 2.8, 18.4, 6.6), (5.6, 17.4, 7.8, 21.2), (16.2, 17.4, 18.4, 21.2))]
    elif n in ("night", "moon"): on(soft(minus(S.disc(12, 12, 11.4), S.disc(17.2, 8.6, 9.8)), .4 * u)); whole(g, .70, 1.0, .4)
    elif n == "hotspot": on(slab(10.3, 9.4, 13.7, 14.6, 1.0)); [on(slab(x - 1.1, 12 - h, x + 1.1, 12 + h, .5)) for x, h in ((7.6, 5.8), (16.4, 5.8), (4.0, 9.6), (20.0, 9.6))]
    elif n == "lock": on(minus(slab(5.0, 10.6, 19.0, 23.4, R), joined([slab(10.9, 14.6, 13.1, 19.4, .4)]))); on(S.g.stroked(S.g.path("M", 8.0, 11.4, "L", 8.0, 5.4, "v", 11.0, 1.9, "L", 13.0, 1.9, "h", 16.0, 5.4, "L", 16.0, 11.4, mode=("round", .6)), 2.4 * u, None, "butt"))
    elif n == "vpn": on(minus(slab(6.4, .7, 17.6, 11.6, R), slab(10.3, 3.7, 13.7, 7.4, .5))); on(slab(10.4, 11.0, 13.6, 23.4, .3)); [on(slab(13.0, y, 17.4, y + 2.4, .2)) for y in (15.4, 20.2)]
    elif n == "drive": on(slab(5.8, 9.2, 18.2, 23.4, R)); on(minus(slab(8.0, .8, 16.0, 7.9, .5), joined([slab(x, 3.2, x + 1.5, 5.2, .1) for x in (9.9, 12.6)])))
    elif n == "note": on(slab(4.4, 16.4, 10.8, 22.4, 1.8)); on(slab(13.2, 14.4, 19.6, 20.4, 1.8)); on(slab(8.4, 1.6, 10.8, 19.4, .2)); on(slab(17.2, 1.6, 19.6, 17.4, .2)); on(slab(8.4, 1.6, 19.6, 6.4, .3))
    elif n == "play": on(S.poly((6.2, .9), (18.6, 12), (6.2, 23.1), r=.7))
    elif n == "pause": [on(slab(x, 1.2, x + 4.6, 22.8, .8)) for x in (6.0, 13.4)]
    elif n == "phone": on(minus(slab(6.0, .7, 18.0, 23.3, R), joined([slab(10.0, 3.2, 14.0, 4.7, .2), slab(10.4, 18.6, 13.6, 20.6, .3)])))
    elif n == "printer": on(slab(7.4, .8, 16.6, 6.2, .5)); paper = slab(7.4, 14.2, 16.6, 23.2, .5); on(S.apart(slab(4.0, 7.5, 20.0, 18.8, 1.4), paper, 1.15)); on(paper)
    elif n in ("update", "info"):
        b = slab(5.2, .9, 18.8, 23.1, 3.0); on(minus(b, joined([slab(10.7, 5.0, 13.3, 14.4, .2), S.poly((7.6, 12.6), (16.4, 12.6), (12, 19.0), r=.2)])) if n == "update" else minus(b, joined([slab(10.6, 9.8, 13.4, 18.8, .2), slab(10.6, 5.2, 13.4, 7.8, .2)])))
    elif n == "keyboard": on(minus(slab(4.0, 1.4, 20.0, 22.6, R), joined([slab(x, y, x + 2.5, y + 3.1, .2) for x in (6.7, 10.75, 14.8) for y in (4.2, 8.9)] + [slab(6.7, 13.6, 17.3, 16.2, .2), slab(6.7, 17.7, 17.3, 19.8, .2)])))
    elif n == "camera": on(minus(slab(5.2, .9, 18.8, 16.2, R), joined([sb(*S.at((8.9, 12.6))[0], *S.at((15.1, 4.4))[0], *[(3.0 * u, 3.4 * u)] * 4, f=.6)]))); on(slab(10.5, 6.6, 13.5, 10.4, .8)); on(slab(10.6, 15.8, 13.4, 21.6, .2)); on(slab(6.8, 20.8, 17.2, 23.2, .4))
    elif n == "touchpad": on(minus(slab(4.6, 1.2, 19.4, 22.8, R), joined([rect(*S.at((3, 16.4))[0], *S.at((21, 15.1))[0]), rect(*S.at((11.35, 24))[0], *S.at((12.65, 15.8))[0])])))
    elif n == "shield": on(minus(S.path("M", 12, .7, "L", 19.4, 3.8, "L", 19.4, 13.0, "C", 19.4, 18.0, 16.4, 21.4, 12, 23.4, "C", 7.6, 21.4, 4.6, 18.0, 4.6, 13.0, "L", 4.6, 3.8, "Z", r=.4), line("M", 7.8, 11.8, "L", 11.0, 15.8, "L", 16.0, 7.6, wide=2.1)))
    elif n == "power": on(minus(minus(slab(4.8, 3.4, 19.2, 23.2, 3.4), slab(7.3, 5.9, 16.7, 20.7, 1.2)), slab(9.4, 0, 14.6, 8, .1))); on(slab(10.8, .8, 13.2, 12.4, .3))
    elif n == "warning": on(minus(S.poly((12, -.9), (21.4, 23.2), (2.6, 23.2), r=1.0), joined([slab(10.8, 9.0, 13.2, 16.2, .2), slab(10.8, 17.9, 13.2, 20.3, .2)])))
    elif n in ("cloud", "sun-cloud", "rain", "snow", "storm"):
        # a skyline of three rounded towers on one floor
        def sky(x, y, kx=1.0, ky=1.0): q = lambda a, b: (12 + (a - 12) * kx + x, 12 + (b - 12) * ky + y); return joined([S.box(*q(2.9, 11.0), *q(10.4, 20.4), 3.5), S.box(*q(6.9, 3.6), *q(16.1, 20.4), 4.4), S.box(*q(13.4, 9.4), *q(21.1, 20.4), 3.6), S.box(*q(6.0, 14.0), *q(17.0, 20.4), .4)])
        if n == "cloud": on(sky(0, -.2, 1, 1.12))
        elif n == "sun-cloud": c = sky(1.6, 3.7, .92, .86); on(slab(4.6, 6.6, 10.8, 16, 2.4)); [on(slab(*b, .2)) for b in ((6.7, .7, 8.7, 5.0), (2.4, 2.6, 4.4, 6.0), (11.0, 1.6, 13.0, 5.0), (.8, 8.4, 2.8, 13.0))]; g.cut(grown(c, 1.15 * u)); on(c)
        else:
            c = sky(0, -3.9, 1, .90)
            if n == "storm": b = bolt_(S, 12, 16.4, .72, 1.0, r=.2); on(minus(c, grown(b, 1.1 * u))); on(b)
            else: on(c); [on(slab(x - 1.05, y, x + 1.05, y + h, .3)) for x, y, h in (((6.6, 17.7, 4.0), (12, 17.7, 5.6), (17.4, 17.7, 4.0)) if n == "rain" else ((6.6, 17.8, 2.4), (12, 20.7, 2.4), (17.4, 17.8, 2.4)))]
    elif n == "fog": [on(slab(a, y, b, y + 2.4, .4)) for a, b, y in ((6.6, 19.4, 1.4), (4.6, 15.4, 6.0), (8.6, 19.4, 10.6), (4.6, 17.4, 15.2), (7.4, 15.4, 19.8))]
    elif n == "calendar": on(minus(slab(4.2, 3.0, 19.8, 23.4, R), joined([rect(*S.at((3, 9.6))[0], *S.at((21, 8.4))[0])] + [slab(x, y, x + 2.2, y + 2.6, .2) for x in (7.0, 10.9, 14.8) for y in (12.0, 16.8)]))); [(g.cut(slab(x - 2.1, -1, x + 2.1, 6.2, .2)), on(slab(x - 1.0, .8, x + 1.0, 5.2, .2))) for x in (8.2, 15.8)]
    elif n == "search": on(S.g.stroked(sb(*S.at((6.0, 15.6))[0], *S.at((16.0, 2.0))[0], *[(4.4 * u, 5.4 * u)] * 4, f=.6), 2.5 * u)); on(line("M", 14.0, 15.0, "L", 18.8, 22.8, wide=3.2))
    elif n == "settings":
        for x, y in ((6.0, 15.4), (12, 7.0), (18, 13.0)): q = slab(x - 2.5, y - 2.6, x + 2.5, y + 2.6, 1.0); on(minus(slab(x - 1.0, 1.0, x + 1.0, 23.0, .3), grown(q, 1.15 * u))); on(q)
    elif n == "mail": on(minus(slab(4.2, 2.2, 19.8, 21.8, R), line("M", 3.0, 4.6, "L", 12, 13.6, "L", 21.0, 4.6, wide=1.5)))
    elif n == "flight": plain(g, n, .78, 1.0)
    else: plain(g, n, .7)

# ---- Ink Trap: sturdy parts grown together, a pointed notch wherever two of them meet

def trapSymbol(g, n):
    S = Shapes(g); base, _, k = n.partition("-"); on = S.lit; u = S.u; k = int(k) if k.isdigit() else None; deep = 1.0
    line = lambda *o, wide=2.6: S.pen_(*o, wide=wide, cap="butt")
    def sickle(x, y, r, a, w):
        """A bow that is full in its middle and runs out to points."""
        s = math.radians(a); d, t = r * math.cos(s), r * math.sin(s); e = r - w - d       # its ends are at (d, t), its inner side bulges by e
        r2 = (t * t + e * e) / (2 * e); return minus(within(S.disc(x, y, r), halfplane(S, x0=x + d)), S.disc(x + d + e - r2, y, r2))
    if base == "wifi":
        c = 4 if k is None else k; cy = 20.8; R = 16.2; fan = within(S.disc(12, cy, R), poly(S.at((12, cy + .3), (-18, cy - 30), (42, cy - 30))))
        whole_ = soft(fan, .35 * u); cuts = []
        for r in (5.5, 10.9):
            for s in (1, -1):
                pts = [(12, r)]; out, in_ = [], []
                for i in range(13):
                    f = i / 12; a = math.radians(90 - s * (6 + 44 * f)); q = 1.4 * f ** .75 + .02; out.append((12 + (r + q) * math.cos(a), cy - (r + q) * math.sin(a))); in_.append((12 + (r - q) * math.cos(a), cy - (r - q) * math.sin(a)))
                cuts.append(poly(S.at(*out, *in_[::-1])))
        for q in cuts: whole_ = minus(whole_, q)
        r = (0, 5.5, 10.9, 30)[min(c, 3)]
        if c >= 3: on(whole_)
        elif c: on(within(whole_, S.disc(12, cy, r))); on(minus(whole_, S.disc(12, cy, r)), False)
        else: on(whole_, False)
        deep = 0
        if n == "wifi-off": struck(S, 2.2, 1.2)
    elif base in ("battery", "charging"):
        k, bolt, none = level(n); body = joined([S.box(.7, 4.8, 20.6, 19.2, 2.6), S.box(19.6, 9.2, 23.2, 14.8, .7)]); body = notched(body, 40, 22)
        x = .7 + 19.9 * k / 10
        if 0 < k < 10 and not bolt: body = minus(minus(body, poly(S.at((x - 1.3, 4.0), (x + 1.3, 4.0), (x, 8.2)))), poly(S.at((x - 1.3, 20.0), (x + 1.3, 20.0), (x, 15.8))))
        filled(S, body, k, lambda k: halfplane(S, x1=30 if k >= 10 else x), bolt_(S, 10.7, 12, .98, r=0) if bolt else None, 1.1); deep = 0
        if none: g.cut(cross(S, 10.7, 12, 2.9, 2.2))
    elif base == "bluetooth":
        on(line("M", 5.9, 6.7, "L", 17.8, 16.6, "L", 12, 20.7, "L", 12, 3.3, "L", 17.8, 7.4, "L", 5.9, 17.3, wide=2.9)); 
        if n.endswith("on"): [on(S.poly(*[(12 + s * (a - 12), b) for a, b in ((20.0, 12), (23.4, 9.0), (23.4, 15.0))], r=0)) for s in (1, -1)]
        if n.endswith("off"): g.ink = [notched(joined(g.ink), 78, 30)]; struck(S, 2.2, 1.2); deep = 0
    elif base == "volume":
        cone = joined([S.box(1.0, 7.6, 6.4, 16.4, .8), S.poly((5.2, 10.6), (5.2, 13.4), (12.2, 21.4), (12.2, 2.6), r=.35)]); cone = notched(cone, 80, 38)
        if k == 0: on(turned(cone, 1.04, 0, 0, 1.04, 5.2 * u, -.04 * MIDDLE)); struck(S, 2.2, 1.2)
        else: on(cone); [on(sickle(x, 12, r, a, w), k > i) for i, (x, r, a, w) in enumerate(((10.5, 5.0, 62, 2.0), (10.9, 8.4, 57, 2.4), (11.1, 12.2, 52, 2.6)))]
        deep = 0
    elif base == "bell":
        on(S.path("M", 12, 1.0, "C", 7.0, 1.0, 5.0, 4.6, 5.0, 8.8, "L", 5.0, 12.4, "L", 1.8, 18.4, "L", 22.2, 18.4, "L", 19.0, 12.4, "L", 19.0, 8.8, "C", 19.0, 4.6, 17.0, 1.0, 12, 1.0, "Z", r=.3)); on(S.poly((7.6, 19.8), (16.4, 19.8), (12, 23.5), r=.1))
        g.ink = [notched(joined(g.ink), 92, 34, least=12)]; deep = 0
        if n.endswith("on"): d = S.disc(18.8, 5.0, 3.9); g.cut(grown(d, 1.25 * u)); on(d)
        if n.endswith("off"): struck(S, 2.2, 1.2)
    elif base == "wired":
        hole = S.poly((5.6, 17.8), (5.6, 10.2), (8.8, 10.2), (8.8, 6.8), (15.2, 6.8), (15.2, 10.2), (18.4, 10.2), (18.4, 17.8), r=0)
        on(notched(minus(S.box(1.0, 2.0, 23.0, 22.0, 2.6), hole), 46, 24)); [on(S.box(x - .8, 13.0, x + .8, 18.4, .05)) for x in (8.7, 12, 15.3)]; deep = 0
        if n.endswith("off"): struck(S, 2.2, 1.2)
    elif base == "mic":
        on(S.box(7.7, .8, 16.3, 14.4, 4.2)); on(line("M", 4.2, 9.8, "v", 12, 18.0, "h", 19.8, 9.8)); on(line("M", 12, 17.8, "L", 12, 23.2, wide=2.8)); on(line("M", 6.6, 22.1, "L", 17.4, 22.1, wide=2.5))
        if n.endswith("off"): g.ink = [notched(joined(g.ink), 62, 30)]; struck(S, 2.2, 1.2); deep = 0
    elif n == "clipboard": on(minus(notched(joined([S.box(3.2, 4.4, 20.8, 23.0, 1.8), S.box(7.2, .9, 16.8, 8.0, .9)]), 74, 40), joined([line("M", 7.0, 12.0, "L", 17.0, 12.0, wide=2.1), line("M", 7.0, 17.2, "L", 13.6, 17.2, wide=2.1)]))); deep = 0
    elif n in ("up", "down", "left", "right"):
        q = lambda x, y: {"up": (x, y), "down": (x, 24 - y), "left": (y, x), "right": (24 - y, x)}[n]; on(line("M", *q(3.6, 16.6), "L", *q(12, 8.2), "L", *q(20.4, 16.6), wide=4.2))
    elif n in ("brightness", "sun"):
        on(S.disc(12, 12, 5.4)); [on(poly(S.at(*[(12 + r * math.cos(math.radians(45 * i + d)), 12 + r * math.sin(math.radians(45 * i + d))) for r, d in ((7.0, 0), (11.5, 9), (11.5, -9))]))) for i in range(8)]; deep = 0
    elif n in ("night", "moon"): on(minus(S.disc(11.6, 12.2, 11.0), S.disc(17.0, 7.4, 9.2))); deep = 0
    elif n == "hotspot": on(S.disc(12, 12, 2.9)); q = [sickle(9.0, 12, 9.0, 52, 2.4), sickle(9.0, 12, 14.4, 48, 2.7)]; [(on(p), on(turned(p, -1, 0, 0, 1, 1000, 0))) for p in q]; deep = 0
    elif n in ("cloud", "sun-cloud", "rain", "snow", "storm"):
        three = lambda x, y, m: joined([S.disc(12 + (a - 12) * m + x, 12 + (b - 12) * m + y, r * m) for a, b, r in ((6.2, 14.6, 5.3), (12.6, 9.6, 6.6), (18.4, 15.0, 4.9))] + [S.box(12 + (6.2 - 12) * m + x, 12 + (13 - 12) * m + y, 12 + (18.4 - 12) * m + x, 12 + (19.9 - 12) * m + y, .01)])
        if n == "cloud": on(notched(three(-.3, .6, 1.02), 92, 40))
        elif n == "sun-cloud":
            c = notched(three(1.0, 3.4, .88), 80, 36); on(S.disc(8.6, 8.4, 4.0)); [on(poly(S.at(*[(8.6 + r * math.cos(math.radians(45 * i + d)), 8.4 + r * math.sin(math.radians(45 * i + d))) for r, d in ((5.2, 0), (8.0, 10), (8.0, -10))]))) for i in range(8)]; g.cut(grown(c, 1.15 * u)); on(c)
        else:
            c = notched(three(0, -3.2, .92), 84, 38)
            if n == "storm": b = poly(S.at((14.2, 10.6), (7.2, 17.8), (11.2, 17.8), (9.4, 23.6), (16.8, 15.6), (12.8, 15.6))); on(minus(c, grown(b, 1.15 * u))); on(b)
            else: on(c); [on(poly(S.at((x, 17.6), (x + 1.35, 21.4), (x, 23.4), (x - 1.35, 21.4))) if n == "rain" else poly(S.at((x, 18.0), (x + 2.2, 20.4), (x, 22.8), (x - 2.2, 20.4)))) for x in (6.6, 12, 17.4)]
        deep = 0
    elif n == "settings":
        d = [math.radians(45 * i) for i in range(8)]; on(minus(joined([S.disc(12, 12, 8.4)] + [line("M", 12, 12, "L", 12 + 11.3 * math.cos(a), 12 + 11.3 * math.sin(a), wide=4.4) for a in d[:]]), S.disc(12, 12, 3.4))); g.ink = [notched(joined(g.ink), 46, 24, bridge=40)]; deep = 0
    elif base == "mobile":
        # four bars grown together at their feet
        for i in range(4): h = 6.4 + i * 4.8; x = 1.0 + i * 5.7; on(S.box(x, 22.4 - h, x + 4.7, 22.4, .5), k > i)
        deep = 0
    elif n == "warning": on(minus(S.poly((12, .2), (24.0, 21.8), (0, 21.8), r=.9), joined([poly(S.at((10.3, 8.0), (13.7, 8.0), (12.9, 14.6), (11.1, 14.6))), S.disc(12, 17.6, 1.5)]))); deep = 0
    elif n == "info": on(minus(S.disc(12, 12, 11.2), joined([S.disc(12, 6.9, 1.75), poly(S.at((10.6, 10.4), (13.4, 10.4), (13.4, 18.6), (10.6, 18.6)))]))); deep = 0
    elif n == "power": on(S.bow(12, 13.0, 8.9, 128, 412, wide=2.8, cap="butt")); on(poly(S.at((10.2, 1.0), (13.8, 1.0), (12.9, 12.6), (11.1, 12.6)))); deep = 0
    elif n == "search": on(joined([g.stroked(S.disc(9.6, 9.6, 7.4), 2.9 * u), line("M", 14.4, 14.4, "L", 22.0, 22.0, wide=4.0)]))
    elif n == "play": on(S.poly((4.6, 1.4), (22.6, 12), (4.6, 22.6), r=.5)); g.cut(poly(S.at((3, 9.6), (3, 14.4), (9.6, 12)))); deep = 0
    elif n == "keyboard": on(minus(S.box(.9, 4.4, 23.1, 19.6, 2.6), joined([S.box(x - 1.25, 7.9, x + 1.25, 10.4, .05) for x in (5.3, 9.8, 14.2, 18.7)] + [line("M", 6.6, 14.9, "L", 17.4, 14.9, wide=2.3)]))); deep = 0
    elif n == "phone": on(minus(S.box(5.2, .8, 18.8, 23.2, 2.6), joined([poly(S.at((9.4, .2), (14.6, .2), (12, 5.0))), line("M", 9.6, 19.6, "L", 14.4, 19.6, wide=1.7)]))); deep = 0
    elif n == "update": on(minus(S.disc(12, 12, 11.2), joined([line("M", 12, 5.0, "L", 12, 13.0, wide=2.8), poly(S.at((6.2, 11.8), (17.8, 11.8), (12, 19.2)))]))); deep = 0
    elif n == "shield": on(minus(S.path("M", 12, .8, "L", 21.2, 4.2, "L", 21.2, 11.2, "C", 21.2, 17.2, 17.2, 21.2, 12, 23.2, "C", 6.8, 21.2, 2.8, 17.2, 2.8, 11.2, "L", 2.8, 4.2, "Z", r=.3), line("M", 7.0, 11.6, "L", 11.0, 15.6, "L", 17.0, 8.0, wide=2.4))); deep = 0
    elif n == "camera": on(joined([S.box(.7, 4.8, 16.2, 19.2, 2.6), S.poly((12, 12), (23.3, 5.2), (23.3, 18.8), r=.4)])); deep = 1.0
    elif n == "drive": on(notched(joined([S.box(4.2, 8.4, 19.8, 23.2, 2.2), S.box(7.0, .8, 17.0, 10, .6)]), 78, 38)); g.cut(joined([S.box(x - .95, 3.4, x + .95, 5.6, .05) for x in (10, 14)])); deep = 0
    elif n == "touchpad": on(minus(S.box(1.0, 3.0, 23.0, 21.0, 2.6), joined([line("M", 0, 14.4, "L", 24, 14.4, wide=1.5), poly(S.at((12, 13.0), (14.0, 22.0), (10.0, 22.0)))]))); deep = 0
    elif n == "mail": on(minus(S.box(.9, 3.6, 23.1, 20.4, 2.6), line("M", 0, 5.6, "L", 12, 13.8, "L", 24, 5.6, wide=1.6))); deep = .7
    elif n == "flight": plain(g, n); deep = .5
    else: plain(g, n)
    if deep: g.ink = [notched(joined(g.ink), 82 * deep, 34)] if g.ink else []

def drawnBy(f):
    """All symbols of a style, each drawn by one function."""
    return {n: (lambda g, n=n: f(g, n)) for n in signs_.NAMES}

# ------------------------------------------------------------------ the styles

FINE = dict(full=.5523, near=.53, ends="square", gapTurn=(.72, .72), a="double", spine=.2, tailQ="in", over=12, X=520, A=735, D=-200)
def duo(style):
    """Figures and capitals heavy, small letters and the signs between fine."""
    a = alphabet(style); fine = alphabet(style.fine)
    for c in fine:
        if c not in "0123456789:" and not c.isupper(): a[c] = fine[c]
    return a

# The colours of Flow's symbols: bright above, deep enough below to be read on a light bubble.
COLOURS = {**MANY, **{n: ("#a9d8ff", "#4d95ea") for n in ("cloud", "rain", "snow", "storm", "fog")}, **{n: ("#ffd45e", "#ff9414") for n in ("sun", "bell", "brightness", "lock")},
           **{n: ("#ff8f86", "#f5333f") for n in ("camera", "power")}, **{n: ("#8fb0d8", "#4a6fa8") for n in ("settings", "search", "keyboard", "touchpad", "printer", "drive")}, "calendar": ("#ff9a8f", "#ff4d43"), "mail": ("#6fd0ff", "#1f86ff"), "info": ("#6fd0ff", "#1f86ff"), "play": ("#7ff0a4", "#1fc06a"), "pause": ("#7ff0a4", "#1fc06a")}

STYLES = [
    style(id="flow", name="Flow", stem=106, bar=92, full=.67, side=52, after=smooth(15), soft=1.3, symbols=drawnBy(flowSymbol), look=Look(many=COLOURS, upper="#ffffff", lower="#cfdcf2", shine=.45, onLight=("#46598f", "#1a2444"))),
    style(id="duo", name="Duo", stem=172, bar=146, digit=500, side=44, space=250, make=duo, dotSize=.98, soft=.6, symbolCap="butt", symbolJoin="miter", symbols=drawnBy(duoSymbol), **FINE,
          fine=style(stem=78, bar=68, side=52, dotSize=1.35, **FINE), minutes=style(stem=78, bar=68, side=52, digit=500, make=alphabet, **FINE), look=Look(upper="#ffffff", lower="#72b6ff", onLight=("#2f78ea", "#0c2f86"))),
    style(id="wide", name="Wide", C=590, X=470, A=620, D=-212, wide=1.34, barLow=102, spine=.30, near=.55, tailQ="out", stem=176, bar=122, full=.74, fullIn=.8, side=36, digit=436, one="foot", oneAt=.42, flag=1.0, gapC=(.64, .36), gapS=(.68, .32), gap2=.66, gap3=(.69, .31), gap5=.31, gap6=.70, gapA=.68, gapE=.29, dot="pill", dotSize=1.0, dotHigh=140, colon=.22, rise=55, space=250, symbolPen=124, symbolCap="butt", symbolJoin="miter", soft=1.0, gap=1.45, symbols=drawnBy(wideSymbol), gapI=36, lean=200, look=Look(upper="#fff8f0", lower="#dcc4ff", film=.28, onLight=("#a04fb4", "#40186e"), light=dict(film=.12))),
    style(id="tower", name="Tower", C=860, X=650, A=860, D=-175, wide=.52, stem=102, bar=100, full=.60, rad=(104, 116), radIn=14, side=40, tailQ="stub", leanN=.86, tipM=.22, lean=100, digit=495, over=0, one="flag", oneAt=.45, gapC=(.66, .34), gapS=(.70, .30), gap2=.70, gap3=(.70, .30), gap5=.30, gap6=.68, gapE=.30, legR="upright", dot="square", dotSize=1.0, colon=.17, rise=-80, space=225, markMax=70, symbolPen=100, symbolCap="butt", symbolJoin="miter", soft=.4, symbols=drawnBy(towerSymbol), markGap=44, markHigh=118, look=Look(upper="#ffd23f", lower="#ff3b30", onLight=("#f0471c", "#a30f2c"))),
    style(id="trap", name="Ink Trap", stem=148, bar=126, barLow=114, spine=.2, tailQ="out", full=.57, side=46, ends="square", gapTurn=(.62, .62), dot="square", dotSize=1.0, after=trapped, symbolPen=108, symbolCap="butt", symbolJoin="miter", soft=.35, symbols=drawnBy(trapSymbol), look=Look(upper="#eaff7a", lower="#7be000", bevel=.8, onLight=("#3f8f0a", "#1b4d08"))),
]
for s in STYLES:
    if s.minutes: s.minutes.letters = {c: (lambda g, c=c: figure(Hand(g), c)) for c in "0123456789"}
