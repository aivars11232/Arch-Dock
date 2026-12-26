# Draws one symbol style: its letters, digits and symbols, all with one pen,
# and writes them as a font.
import json, math, os, unicodedata
import numpy as np
import pathops
from PIL import Image, ImageDraw
from pathops import Path, LineCap, LineJoin, PathOp
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.pens.cu2quPen import Cu2QuPen

CAPS = {"butt": LineCap.BUTT_CAP, "round": LineCap.ROUND_CAP, "square": LineCap.SQUARE_CAP}
JOINS = {"round": LineJoin.ROUND_JOIN, "miter": LineJoin.MITER_JOIN, "bevel": LineJoin.BEVEL_JOIN}
UP, DOWN = 1000, -300          # a line's room: its middle is the middle of the capitals
MIDDLE = 350


class Style:
    """What a style is like. Every length is in thousandths of the letters' size."""
    def __init__(self, **more):
        self.id = "round"; self.name = "Round"; self.note = ""
        self.C = 700; self.X = 522; self.A = 735; self.D = -195
        self.wide = 1.0            # how wide the letters are
        self.stem = 104            # the pen: how thick upright lines are,
        self.bar = None            # and level ones (None: the same),
        self.angle = 0             # and how far the pen is turned, in degrees
        self.cap = "butt"; self.join = "miter"
        self.turn = ("round", 0.62)   # how corners turn: ("round", how full), ("rrect", radius), ("cut", length)
        self.over = 10             # how far round letters reach past straight ones
        self.serif = None          # None, "slab", "bracket", "hair", "wedge"
        self.serifLong = 60; self.serifThick = 40
        self.slant = 0             # degrees
        self.side = 50             # room beside a straight letter
        self.dot = "round"         # or "square", "diamond"
        self.dotSize = 1.18        # as many pens as a dot is wide
        self.a = "double"; self.one = "flag"; self.four = "closed"; self.seven = "plain"; self.zero = "plain"
        self.symbolPen = 100       # the pen of the symbols
        self.symbolCap = "round"; self.symbolJoin = "round"; self.symbolTurn = None
        self.soft = 1.1            # how soft the corners of their solid parts are, in squares of 24
        self.gap = 1.25            # the air between two parts of a symbol
        self.corner = "round"      # their boxes: "round", "cut" or "sharp"
        self.wifi = "fan"          # or "arcs", "bars"
        self.battery = "flat"      # or "upright"
        self.look = None           # its material and colours (depth.Look)
        self.minutes = None        # another Style: its digits stand after a colon (heavy hours, fine minutes)
        self.after = None          # a last hand over every shape: after(shape, style, name)
        self.letters = {}          # own drawings: {character: function(g)}
        self.symbols = {}          # own drawings: {name: function(g)}
        for k, v in more.items():
            setattr(self, k, v)
        if self.bar is None:
            self.bar = self.stem * .88 if self.cap == "butt" else self.stem

    def but(self, **more):
        s = Style(); s.__dict__.update(self.__dict__); s.__dict__.update(more); return s


def rect(x0, y0, x1, y1):
    p = Path(); n = p.getPen(); n.moveTo((x0, y0)); n.lineTo((x1, y0)); n.lineTo((x1, y1)); n.lineTo((x0, y1)); n.closePath(); return p

def poly(points):
    p = Path(); n = p.getPen(); n.moveTo(points[0]); [n.lineTo(q) for q in points[1:]]; n.closePath(); return p

def oval(cx, cy, rx, ry=None):
    ry = rx if ry is None else ry; k = 0.5523
    p = Path(); n = p.getPen(); n.moveTo((cx + rx, cy))
    n.curveTo((cx + rx, cy + k * ry), (cx + k * rx, cy + ry), (cx, cy + ry)); n.curveTo((cx - k * rx, cy + ry), (cx - rx, cy + k * ry), (cx - rx, cy))
    n.curveTo((cx - rx, cy - k * ry), (cx - k * rx, cy - ry), (cx, cy - ry)); n.curveTo((cx + k * rx, cy - ry), (cx + rx, cy - k * ry), (cx + rx, cy)); n.closePath(); return p

def tidy(p):
    p.convertConicsToQuads(0.4); p.simplify(fix_winding=True, keep_starting_points=False); return p

# Joining and cutting shapes now and then loses a piece where two edges almost
# touch: every result is compared, painted small, with what it should be, and
# done another way where it is not that.
CELL = 9
def painted(p, box):
    """Which squares of CELL lengths a tidy shape covers."""
    x0, y0, w, h = box; im = Image.new("1", (w, h)); q = Path(p); q.convertConicsToQuads(1.0); out = np.zeros((h, w), bool)
    contour, at = [], None
    def close():
        nonlocal out
        if len(contour) > 2:
            m = Image.new("1", (w, h)); ImageDraw.Draw(m).polygon([((x - x0) / CELL, (y - y0) / CELL) for x, y in contour], fill=1); out ^= np.asarray(m)
    for verb, pts in q.segments:
        if verb == "moveTo": close(); contour = [pts[0]]; at = pts[0]
        elif verb == "lineTo": contour.append(pts[0]); at = pts[0]
        elif verb == "qCurveTo":
            ends = list(pts); cs = ends[:-1]; last = ends[-1]
            if last is None:                       # a closed line with bends only: from the middle of two of them
                close(); at = last = ((cs[-1][0] + cs[0][0]) / 2, (cs[-1][1] + cs[0][1]) / 2); contour = [at]
            for k, c in enumerate(cs):
                e = last if k == len(cs) - 1 else ((c[0] + cs[k + 1][0]) / 2, (c[1] + cs[k + 1][1]) / 2)
                contour += [((1 - t) ** 2 * at[0] + 2 * t * (1 - t) * c[0] + t * t * e[0], (1 - t) ** 2 * at[1] + 2 * t * (1 - t) * c[1] + t * t * e[1]) for t in (.2, .4, .6, .8, 1)]; at = e
        elif verb == "curveTo":
            a, b, e = pts; contour += [((1 - t) ** 3 * at[0] + 3 * t * (1 - t) ** 2 * a[0] + 3 * t * t * (1 - t) * b[0] + t ** 3 * e[0], (1 - t) ** 3 * at[1] + 3 * t * (1 - t) ** 2 * a[1] + 3 * t * t * (1 - t) * b[1] + t ** 3 * e[1]) for t in (.15, .3, .45, .6, .75, .9, 1)]; at = e
    close(); return out

def around(paths):
    bs = [p.bounds for p in paths if len(list(p.segments))]
    x0, y0 = min(b[0] for b in bs) - 2 * CELL, min(b[1] for b in bs) - 2 * CELL
    return x0, y0, int((max(b[2] for b in bs) - x0) / CELL) + 3, int((max(b[3] for b in bs) - y0) / CELL) + 3

def apart_from(a, b):
    """The largest square lump by which two pictures differ: edges alone make thin lines."""
    d = a ^ b; return int((d[1:-1, 1:-1] & d[:-2, 1:-1] & d[2:, 1:-1] & d[1:-1, :-2] & d[1:-1, 2:]).sum())

def best(want, box, ways):
    least = None
    for way in ways:
        try: r = way()
        except pathops.PathOpsError: continue
        off = apart_from(want, painted(r, box))
        if off == 0: return r
        if least is None or off < least[0]: least = (off, r)
    if least is None or least[0] > 1: raise ValueError("a join went wrong by %s" % (least and least[0]))
    return least[1]

def solidly(p): q = Path(p); return tidy(q)
def nudged(p, k): return turned(p, 1, 0, 0, 1, .137 * k, .091 * k)

def joined(paths):
    """All of them as one shape, whichever way round each is drawn."""
    parts = [solidly(p) for p in paths]; parts = [p for p in parts if len(list(p.segments))]
    if not parts: return Path()
    if len(parts) == 1: return parts[0]
    box = around(parts); want = np.zeros((box[3], box[2]), bool)
    for p in parts: want = want | painted(p, box)
    def heap(k=0):
        out = Path()
        for i, p in enumerate(parts): (nudged(p, k * i) if k else p).draw(out.getPen())
        return tidy(out)
    def built(k=0):
        b = pathops.OpBuilder(fix_winding=True, keep_starting_points=False); [b.add(nudged(p, k * i) if k else p, PathOp.UNION) for i, p in enumerate(parts)]; return tidy(b.resolve())
    def one_by_one(k=0):
        r = parts[0]
        for i, p in enumerate(parts[1:]): r = tidy(pathops.op(r, nudged(p, k * (i + 1)) if k else p, PathOp.UNION))
        return r
    return best(want, box, [heap, built, one_by_one] + [lambda k=k, f=f: f(k) for k in (1, -1, 2, -3) for f in (heap, built, one_by_one)])

def both(a, b, how):
    a, b = solidly(a), solidly(b); ea, eb = not len(list(a.segments)), not len(list(b.segments))
    if ea or eb: return Path() if (how == PathOp.INTERSECTION or (how == PathOp.DIFFERENCE and ea)) else (b if ea else a)
    box = around([a, b]); A, B = painted(a, box), painted(b, box); want = A & ~B if how == PathOp.DIFFERENCE else A & B if how == PathOp.INTERSECTION else A | B
    return best(want, box, [lambda k=k: tidy(pathops.op(a, nudged(b, k) if k else b, how)) for k in (0, 1, -1, 2, -3, 5)])
def minus(a, b): return both(a, b, PathOp.DIFFERENCE)
def within(a, b): return both(a, b, PathOp.INTERSECTION)
def plus(a, b): return both(a, b, PathOp.UNION)

def turned(p, a, b, c, d, e=0, f=0):
    """x' = a x + c y + e, y' = b x + d y + f"""
    q = p.transform(a, b, c, d, e, f); return q


class Drawing:
    """A letter or a symbol while it is drawn."""
    def __init__(self, style, symbol=False):
        self.p = style; self.symbol = symbol
        self.ink = []; self.cuts = []; self.dim = []
        s = style
        if symbol:
            self.wide = self.high = s.symbolPen or s.stem
            self.cap = s.symbolCap or s.cap; self.join = s.symbolJoin or s.join; self.mode = s.symbolTurn or s.turn
            if self.mode[0] != "round":
                self.mode = (self.mode[0], self.mode[1])
        else:
            self.wide = s.stem; self.high = s.bar; self.cap = s.cap; self.join = s.join; self.mode = s.turn
        self.C = s.C; self.X = s.X; self.T = s.C - self.high / 2; self.B = self.high / 2; self.Tx = s.X - self.high / 2
        self.o = s.over

    # A path as a list: "M", x, y, "L", x, y, "h", x, y (a quarter turn that
    # sets off level and arrives upright), "v", x, y (sets off upright, arrives
    # level), "C", six numbers, "Z".
    def path(self, *ops, mode=None):
        ops = list(ops); mode = mode or self.mode
        path = Path(); n = path.getPen(); at = start = None; i = 0; is_open = False
        def put(x, y): return self.place(x, y)
        while i < len(ops):
            o = ops[i]
            if o == "M":
                if is_open: n.endPath()
                at = start = (ops[i + 1], ops[i + 2]); n.moveTo(put(*at)); is_open = True; i += 3
            elif o == "L":
                at = (ops[i + 1], ops[i + 2]); n.lineTo(put(*at)); i += 3
            elif o in "hv":
                x, y = ops[i + 1], ops[i + 2]; x0, y0 = at; dx, dy = x - x0, y - y0
                kind, much = mode[0], mode[1]
                if kind == "round":
                    if o == "h": n.curveTo(put(x0 + much * dx, y0), put(x, y - much * dy), put(x, y))
                    else: n.curveTo(put(x0, y0 + much * dy), put(x - much * dx, y), put(x, y))
                else:
                    r = min(abs(dx), abs(dy), self.reach(much)); sx = (dx > 0) - (dx < 0); sy = (dy > 0) - (dy < 0)
                    if o == "h": a, b, corner = (x - sx * r, y0), (x, y0 + sy * r), (x, y0)
                    else: a, b, corner = (x0, y - sy * r), (x0 + sx * r, y), (x0, y)
                    if a != at: n.lineTo(put(*a))
                    if kind == "cut": n.lineTo(put(*b))
                    else:
                        k = 0.5523
                        n.curveTo(put(a[0] + k * (corner[0] - a[0]), a[1] + k * (corner[1] - a[1])), put(b[0] + k * (corner[0] - b[0]), b[1] + k * (corner[1] - b[1])), put(*b))
                    if b != (x, y): n.lineTo(put(x, y))
                at = (x, y); i += 3
            elif o == "C":
                a = ops[i + 1:i + 7]; n.curveTo(put(a[0], a[1]), put(a[2], a[3]), put(a[4], a[5])); at = (a[4], a[5]); i += 7
            elif o == "Z":
                n.closePath(); is_open = False; at = start; i += 1
            else:
                raise ValueError(o)
        if is_open: n.endPath()
        return path

    def reach(self, r): return r
    def place(self, x, y): return (x, y)

    def stroked(self, path, wide=None, high=None, cap=None, join=None, angle=None):
        """The path as the pen draws it: an oval pen is a round one on
        paper that is squeezed and let go again."""
        a = wide or self.wide; b = high or (wide if wide else self.high); turn = math.radians(self.p.angle if angle is None else angle)
        c, s = math.cos(turn), math.sin(turn); f = a / b
        cap = CAPS[cap or self.cap]; join = JOINS[join or self.join]
        if abs(f - 1) < 1e-6:
            q = Path(path); q.stroke(a, cap, join, 6); return tidy(q)
        q = turned(path, c, -s * f, s, c * f)         # into the pen's own lie, its thin way stretched
        q.stroke(a, cap, join, 6); q.convertConicsToQuads(0.4)
        return tidy(turned(q, c, s, -s / f, c / f))

    # Lines the pen draws.
    def line(self, *ops, wide=None, high=None, cap=None, join=None, mode=None, dim=False):
        s = self.stroked(self.path(*ops, mode=mode), wide, high, cap, join); (self.dim if dim else self.ink).append(s); return s

    # Slanting lines that end level, at `low` and `high`: drawn too long and cut.
    def slope(self, *points, low=0, high=None, wide=None, join=None):
        high = self.C if high is None else high
        if self.cap == "round":
            q = self.B
            pts = [(x, min(max(y, low + q), high - q)) for x, y in points]
            return self.line("M", *pts[0], *[v for p in pts[1:] for v in ("L", *p)], wide=wide, join=join)
        pts = list(points)
        def longer(a, b):
            dx, dy = a[0] - b[0], a[1] - b[1]; l = math.hypot(dx, dy) or 1; e = 2.2 * self.wide
            return (a[0] + dx / l * e, a[1] + dy / l * e)
        first = longer(pts[0], pts[1]) if pts[0][1] in (low, high) else pts[0]
        last = longer(pts[-1], pts[-2]) if pts[-1][1] in (low, high) else pts[-1]
        pts = [first] + pts[1:-1] + [last]
        s = self.stroked(self.path("M", *pts[0], *[v for p in pts[1:] for v in ("L", *p)]), wide, None, "butt", join)
        s = within(s, rect(-900, low, 2400, high)); self.ink.append(s); return s

    def fill(self, *ops, mode=None, dim=False):
        p = tidy(self.path(*ops, mode=mode)); (self.dim if dim else self.ink).append(p); return p
    def add(self, path, dim=False): (self.dim if dim else self.ink).append(path); return path
    def cut(self, path):
        self.ink = [minus(joined(self.ink), path)] if self.ink else []
        self.dim = [minus(joined(self.dim), path)] if self.dim else []

    # A closed shape: a line round it, or filled where the style is solid.
    def body(self, *ops, mode=None, wide=None):
        path = self.path(*ops, mode=mode); s = self.stroked(path, wide)
        self.ink.append(plus(s, tidy(Path(path))))

    def dotAt(self, x, y, size=None):
        s = size or self.wide * self.p.dotSize; r = s / 2; x, y = self.place(x, y); kind = self.p.dot
        self.ink.append(rect(x - r, y - r, x + r, y + r) if kind == "square" else poly([(x - 1.2 * r, y), (x, y - 1.2 * r), (x + 1.2 * r, y), (x, y + 1.2 * r)]) if kind == "diamond" else oval(x, y, r))

    # A letter's foot or head at an upright stem's end: `up` 1 for a foot, -1
    # for a head; `left` and `right` how much of it stands out.
    def serif(self, x, y, up=1, left=1, right=1):
        p = self.p; kind = p.serif
        if not kind: return
        h = self.wide / 2; l, t = p.serifLong, p.serifThick
        x0, x1 = x - h - l * left, x + h + l * right
        if kind in ("slab", "hair"):
            self.ink.append(rect(x0, min(y, y + up * t), x1, max(y, y + up * t)))
        elif kind == "bracket":
            n_ = Path(); n = n_.getPen(); r = l * 0.95; g = lambda v: y + up * v
            n.moveTo((x0, g(0))); n.lineTo((x1, g(0))); n.lineTo((x1, g(t * 0.62)))
            if right: n.curveTo((x + h + r * 0.35, g(t)), (x + h, g(t + r * 0.25)), (x + h, g(t + r)))
            else: n.lineTo((x + h, g(t + r)))
            n.lineTo((x - h, g(t + r)))
            if left: n.curveTo((x - h, g(t + r * 0.25)), (x - h - r * 0.35, g(t)), (x0, g(t * 0.62)))
            n.closePath(); self.ink.append(tidy(n_))
        elif kind == "wedge":
            g = lambda v: y + up * v; n_ = Path(); n = n_.getPen(); r = l * 2.6
            n.moveTo((x0, g(0))); n.lineTo((x1, g(0)))
            n.curveTo((x + h + l * 0.3 * right, g(r * 0.22)), (x + h, g(r * 0.5)), (x + h, g(r))); n.lineTo((x - h, g(r)))
            n.curveTo((x - h, g(r * 0.5)), (x - h - l * 0.3 * left, g(r * 0.22)), (x0, g(0))); n.closePath(); self.ink.append(tidy(n_))

    # An upright stem with its feet: serifs "" none, "f" a foot, "h" a head;
    # a head of small letters reaches to the left only.
    def stem(self, x, low, high, foot=True, head=True, headLeft=1, headRight=1, footLeft=1, footRight=1, wide=None):
        q = self.B if self.cap == "round" else 0
        self.line("M", x, low + (q if foot is not None else 0), "L", x, high - (q if head is not None else 0), wide=wide)
        if foot: self.serif(x, low, 1, footLeft, footRight)
        if head: self.serif(x, high, -1, headLeft, headRight)

    def shape(self):
        s = joined(self.ink)
        for c in self.cuts: s = minus(s, c)
        return s


class Symbol(Drawing):
    """Symbols are drawn on 24 by 24 squares, down and to the right, as
    icons are; the pen is as thick as the letters'."""
    def __init__(self, style):
        super().__init__(style, True); self.u = 1000 / 24
        self.pen = self.wide / self.u       # the pen in squares
    def place(self, x, y): return (x * self.u, MIDDLE + 500 - y * self.u)
    def reach(self, r): return r / self.u
    def dot(self, x, y, size): self.dotAt(x, y, size * self.u)
    def disc(self, x, y, r, dim=False): return self.add(oval(*self.place(x, y), r * self.u), dim)
    def ring(self, x, y, r, wide=None, dim=False):
        q = oval(*self.place(x, y), r * self.u); s = self.stroked(q, wide); return self.add(s, dim)
    # Part of a circle, its angles in degrees from the right, counted upwards.
    def arc(self, x, y, r, a0, a1, wide=None, cap=None, dim=False):
        s = self.stroked(self.bow(x, y, r, a0, a1), wide, None, cap); return self.add(s, dim)
    def bow(self, x, y, r, a0, a1):
        n_ = max(1, math.ceil(abs(a1 - a0) / 45)); p = Path(); n = p.getPen(); step = math.radians((a1 - a0) / n_); k = 4 / 3 * math.tan(step / 4)
        a = math.radians(a0); at = lambda a, e=0: self.place(x + r * (math.cos(a) - e * math.sin(a)), y - r * (math.sin(a) + e * math.cos(a)))
        n.moveTo(at(a))
        for _ in range(n_):
            b = a + step; n.curveTo(at(a, k), at(b, -k), at(b)); a = b
        n.endPath(); return p
    def sector(self, x, y, r, a0, a1, dim=False):
        b = self.bow(x, y, r, a0, a1); p = Path(); n = p.getPen(); n.moveTo(self.place(x, y)); first = True
        for verb, pts in b.segments:
            if verb == "moveTo": n.lineTo(pts[0])
            elif verb == "curveTo": n.curveTo(*pts)
            elif verb == "qCurveTo": n.qCurveTo(*pts)
        n.closePath(); return self.add(tidy(p), dim)
    # Crossed out: a line with a clear gap on either side of it.
    def slash(self, x0=4, y0=4, x1=20, y1=20):
        p = self.path("M", x0, y0, "L", x1, y1); self.cut(self.stroked(p, self.wide * 2.6, None, "butt")); self.ink.append(self.stroked(p))


# ---------------------------------------------------------------- the font

def flat(shape, pen):
    shape.draw(pen)

def written(path, style, letters, symbols, minutes=None):
    """letters: {character: (shape, advance)}, symbols: [(code, shape)]"""
    order = [".notdef"]; cmap = {}; glyphs = {}; widths = {}
    def add(name, code, shape, advance):
        order.append(name); cmap[code] = name; pen = TTGlyphPen(None)
        shape.draw(Cu2QuPen(pen, 0.6, reverse_direction=False)); g = pen.glyph(); glyphs[name] = g; widths[name] = round(advance)
    glyphs[".notdef"] = TTGlyphPen(None).glyph(); widths[".notdef"] = 500
    for c, (shape, advance) in sorted(letters.items()): add("u%04X" % ord(c), ord(c), shape, advance)
    for code, shape in symbols: add("s%04X" % code, code, shape, 1000)
    if minutes:
        minutes = dict(sorted(minutes.items()))
        for c, (shape, advance) in minutes.items():
            add("m%04X" % ord(c), None, shape, advance)
    # What a symbol has nothing of (its unlit part) is an empty letter, and so are
    # the narrow spaces: else another font's box is drawn there.
    clear = TTGlyphPen(None).glyph(); order.append("clear"); glyphs["clear"] = clear; widths["clear"] = 1000
    for i in range(len(json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "names.json"))))): cmap.setdefault(0xE100 + i, "clear"); cmap.setdefault(0xE000 + i, "clear")
    for c in (0xA0, 0x2009, 0x202F, 0x2007): cmap.setdefault(c, cmap[0x20])
    cmap.pop(None, None)
    fb = FontBuilder(1000, isTTF=True); fb.setupGlyphOrder(order); fb.setupCharacterMap(cmap); fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics({n: (widths[n], getattr(glyphs[n], "xMin", 0) or 0) for n in order})
    fb.setupHorizontalHeader(ascent=UP, descent=DOWN)
    family = "Arch Dock " + style.name
    fb.setupNameTable({"copyright": "Arch Dock", "familyName": family, "styleName": "Regular", "uniqueFontIdentifier": "ArchDock-" + style.id, "fullName": family, "psName": "ArchDock-" + style.id, "version": "Version 1.0"})
    fb.setupOS2(sTypoAscender=UP, sTypoDescender=DOWN, sTypoLineGap=0, usWinAscent=UP, usWinDescent=-DOWN, sxHeight=style.X, sCapHeight=style.C, version=4, fsSelection=0x40 | 0x80)
    fb.setupPost(keepGlyphNames=False)
    if minutes:
        one, two = " ".join("u%04X" % ord(c) for c in minutes), " ".join("m%04X" % ord(c) for c in minutes)
        fb.addOpenTypeFeatures("@a=[%s]; @b=[%s]; feature calt { sub [u003A @b] @a' by @b; } calt;" % (one, two))
    fb.font["head"].created = fb.font["head"].modified = 3881260800
    fb.font.recalcTimestamp = False
    fb.save(path)
