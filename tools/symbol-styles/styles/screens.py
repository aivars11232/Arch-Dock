# Five styles from screens: a code editor's letters, a dot matrix, pixels,
# the segments of a watch, and letters cut by level gaps.
import math, unicodedata
from engine import *
from depth import Look, MANY
from letters import ACCENTED, MARKS
from symbols import NAMES, Shapes, soft, grown, outline, cloud as cloudShape


# ------------------------------------------------ shapes made of many small parts

class Parts:
    """Many small parts that never touch: dots (x, y, radius) and pieces with
    straight edges (a list of points). Written as they are, with few points."""
    def __init__(self, parts): self.parts = parts
    @property
    def segments(self): return self.parts
    @property
    def bounds(self):
        xs, ys = [], []
        for p in self.parts:
            if isinstance(p, tuple): x, y, r = p; xs += [x - r, x + r]; ys += [y - r, y + r]
            else: xs += [q[0] for q in p]; ys += [q[1] for q in p]
        return (min(xs), min(ys), max(xs), max(ys)) if xs else (0, 0, 0, 0)
    def moved(self, dx, dy=0):
        return Parts([(p[0] + dx, p[1] + dy, p[2]) if isinstance(p, tuple) else [(x + dx, y + dy) for x, y in p] for p in self.parts])
    def draw(self, pen):
        for p in self.parts:
            if isinstance(p, tuple):              # a circle of six bends
                x, y, r = p; k = r / math.cos(math.pi / 6) * .995
                pen.qCurveTo(*[(x + k * math.cos(a), y - k * math.sin(a)) for a in [math.pi / 3 * i + math.pi / 6 for i in range(6)]], None); pen.closePath()
            else:
                turn = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(p, p[1:] + p[:1])); q = p if turn < 0 else p[::-1]
                pen.moveTo(q[0]); [pen.lineTo(v) for v in q[1:]]; pen.closePath()

def byHand(pictures):
    """Symbols that are not built with the pen: `pictures(name)` answers the lit
    and the faint parts. A square stands in for each until the last hand."""
    def one(n):
        def f(g):
            lit, dim = pictures(n)
            if lit: g.ink.append(rect(100, 100, 400, 400))
            if dim: g.dim.append(rect(600, 100, 900, 400))
        return f
    def last(shape, style, name):
        if not name.startswith("sym:"): return shape
        lit, dim = pictures(name[4:]); return Parts(lit if shape.bounds[0] < 500 else dim)
    return {"symbols": {n: one(n) for n in NAMES}, "after": last}


# ------------------------------------------------ letters on a grid

def cells(rows, top):
    """{(column, row): mark}; rows count upwards from the line."""
    return {(i, top - 1 - j): c for j, r in enumerate(rows.split()) for i, c in enumerate(r) if c != "."}

class Grid:
    """An alphabet drawn square by square."""
    def __init__(self, caps, small, marks, high, low, pitch, piece, side, space, digit, above=1, bigAbove=1, dotless=2):
        self.__dict__.update(locals()); self.set = {}
        for rows, top in ((caps, high), (small, low)):
            for c, r in rows.items(): self.set[c] = (cells(r, top), max(len(x) for x in r.split()))
    def shape(self, these): return Parts([self.piece(i, j, c, self.pitch) for (i, j), c in these.items()])
    def alphabet(self, style):
        out = {}; p = self.pitch
        def put(c, these, wide, adv=None):
            adv = adv or wide * p + self.side; out[c] = (self.shape(these).moved((adv - wide * p) / 2), adv)
        for c, (these, wide) in self.set.items(): put(c, these, wide, self.digit * p + self.side if c in "0123456789" else None)
        for c in ACCENTED:
            base, m = unicodedata.normalize("NFD", c); name = MARKS[m]
            if base not in self.set: continue
            these, wide = self.set[base]; these = dict(these); big = base.isupper(); top = self.high if big or base in "bdfhklt" else self.low
            if c in "ķļņģŗĶĻŅĢŖţŢ": name = "comma"
            if base in "ij" and name not in ("ogonek", "cedilla", "comma"): these = {k: v for k, v in these.items() if k[1] < self.low}
            grow = 0
            if base in "dltL" and name == "caron":     # beside the letter
                k = max(i for i, j in these if j >= self.high - 3) + 2 if base != "L" else 3; these.update({(k + i, j): v for (i, j), v in cells(self.marks["beside"][0], self.high).items()}); grow = max(0, k + 1 - wide) * p
            else:
                if c == "ģ": name = "acute"
                rows = self.marks[name][wide % 2]; w = len(rows.split()[0]); n = len(rows.split())
                if name in ("cedilla", "comma"): x = (wide - w + (1 if (wide - w) % 2 else 0)) // 2; y = 0
                elif name == "ogonek": x = wide - w; y = 0
                else: y = top + (self.bigAbove if top == self.high else self.above) + n; x = (wide - w) / 2; x = math.floor(x + .5)
                if base in "ij" and y > 0: x = max(i for i, j in these) - (w - 1) // 2
                these.update({(i + x, j): v for (i, j), v in cells(rows, y).items()})
            a = min(i for i, j in these) if base in "ij" else 0; adv = wide * p + self.side + grow
            out[c] = (self.shape(these).moved(self.side / 2), adv)
        these, wide = self.set["i"]; put("ı", {k: v for k, v in these.items() if k[1] < self.low}, wide)
        for c, k in ((" ", 1), ("\u00a0", 1), ("\u202f", .6), ("\u2009", .6)): out[c] = (Path(), self.space * p * k)
        out["\u2007"] = (Path(), self.digit * p + self.side); out["\u200b"] = (Path(), 0)
        for c, like in (("\u00ad", "-"), ("’", "'"), ("‘", "'"), ("“", '"'), ("”", '"'), ("∙", "·"), ("Ð", "Đ")): out.setdefault(c, out[like])
        return out

def picture(rows, pitch, piece, faint="xw", marks=None):
    """A symbol drawn square by square, in the middle of its box."""
    rows = rows.split() if isinstance(rows, str) else rows; w, h = max(map(len, rows)), len(rows); lit, dim = [], []
    for j, r in enumerate(rows):
        for i, c in enumerate(r):
            if c == ".": continue
            x, y, *more = 0, 0; part = piece(i, h - 1 - j, {"x": "O", "w": "o"}.get(c, c), pitch); dx, dy = 500 - w * pitch / 2, MIDDLE - h * pitch / 2
            (dim if c in faint else lit).append((part[0] + dx, part[1] + dy, part[2]) if isinstance(part, tuple) else [(a + dx, b + dy) for a, b in part])
    return lit, dim

def charging(k, wide, high, bolt, frame, on, size):
    """A shorter gauge with the bolt beside it; its squares fill up one by one."""
    e = 1 if frame else 0; inner = (wide - 2 * e) * (high - 2 * e); full = round(inner * k / 10); b = bolt.split(); tall = max(high, len(b)); t = (tall - high) // 2; out = []
    for j in range(tall):
        r = ""
        for i in range(wide):
            y = j - t
            if not 0 <= y < high: r += "."; continue
            corner = i in (0, wide - 1) and y in (0, high - 1); edge = frame and (i in (0, wide - 1) or y in (0, high - 1)); lit = edge or (i - e) * (high - 2 * e) + (high - e - 1 - y) < full
            r += "." if corner and frame else (("o" if lit else "w") if corner else on if lit else "x")
        y = j - t; r += (on if frame or k > 9 else "x") if abs(2 * y + 1 - high) < size else "."; q = j - (tall - len(b)) // 2; out.append(r + "." + (b[q] if 0 <= q < len(b) else "." * len(b[0])))
    return " ".join(out)
def flipped(rows): return " ".join(reversed(rows.split()))
def lying(rows): r = rows.split(); return " ".join("".join(q[i] for q in r) for i in range(len(r[0])))
def mirrored(rows): return " ".join(q[::-1] for q in rows.split())
def folded(rows, middle=""):                      # the lower half repeats the upper one
    r = rows.split(); return " ".join(r + middle.split() + r[::-1])
def onto(back, front, x, y, clear=1, corners=True):
    """`front` laid on `back`, with a clear line of squares round it."""
    b = [list(r) for r in back.split()]; f = front.split(); on = [(x + i, y + j, c) for j, r in enumerate(f) for i, c in enumerate(r) if c != "."]
    for i, j, c in on:
        for v in range(-clear, clear + 1):
            for u in range(-clear, clear + 1):
                if (corners or not (u and v)) and 0 <= j + v < len(b) and 0 <= i + u < len(b[0]): b[j + v][i + u] = "."
    for i, j, c in on:
        if 0 <= j < len(b) and 0 <= i < len(b[0]): b[j][i] = c
    return " ".join("".join(r) for r in b)
def padded(rows, w, h):
    r = rows.split(); a = (w - len(r[0])) // 2; t = (h - len(r)) // 2; r = ["." * a + q + "." * (w - a - len(q)) for q in r]
    return " ".join(["." * w] * t + r + ["." * w] * (h - t - len(r)))


# ------------------------------------------------ Matrix: balls on a grid, small ones where a line bends

M_CAPS = {
 "0": "oOOOo O...O O...O O...O O...O O...O oOOOo", "1": ".O. OO. .O. .O. .O. .O. OOO", "2": "oOOOo O...O ....O ..oOo .oOo. oOo.. OOOOO", "3": "oOOOo O...O ....O ..OOo ....O O...O oOOOo",
 "4": "...O. ..OO. .OoO. Oo.O. OOOOO ...O. ...O.", "5": "OOOOO O.... OOOOo ....O ....O O...O oOOOo", "6": "oOOOo O...O O.... OOOOo O...O O...O oOOOo", "7": "OOOOO ....O ...oO ...Oo ..oO. ..O.. ..O..",
 "8": "oOOOo O...O O...O oOOOo O...O O...O oOOOo", "9": "oOOOo O...O O...O oOOOO ....O O...O oOOOo",
 "A": ".oOo. oO.Oo O...O O...O OOOOO O...O O...O", "B": "OOOOo O...O O...O OOOOo O...O O...O OOOOo", "C": "oOOOo O...O O.... O.... O.... O...O oOOOo", "D": "OOOo. O..Oo O...O O...O O...O O..Oo OOOo.",
 "E": "OOOO O... O... OOOo O... O... OOOO", "F": "OOOO O... O... OOOo O... O... O...", "G": "oOOOo O...O O.... O.OOO O...O O...O oOOOo", "H": "O...O O...O O...O OOOOO O...O O...O O...O", "I": "OOO .O. .O. .O. .O. .O. OOO",
 "J": "...O ...O ...O ...O ...O O..O oOOo", "K": "O...O O..Oo O.oO. OOO.. O.oO. O..Oo O...O", "L": "O... O... O... O... O... O... OOOO", "M": "O...O OO.OO OoOoO O.O.O O...O O...O O...O", "N": "O...O OO..O OoO.O O.O.O O.OoO O..OO O...O",
 "O": ".oOo. oO.Oo O...O O...O O...O oO.Oo .oOo.", "P": "OOOOo O...O O...O OOOOo O.... O.... O....", "Q": ".oOo. oO.Oo O...O O...O O.O.O oO.Oo .oO.O", "R": "OOOOo O...O O...O OOOOo O.oO. O..Oo O...O", "S": "oOOOo O...O O.... oOOOo ....O O...O oOOOo",
 "T": "OOOOO ..O.. ..O.. ..O.. ..O.. ..O.. ..O..", "U": "O...O O...O O...O O...O O...O O...O oOOOo", "V": "O...O O...O O...O Oo.oO .O.O. .OoO. ..O..", "W": "O...O O...O O...O O.O.O OoOoO OO.OO O...O", "X": "O...O Oo.oO .OoO. ..O.. .OoO. Oo.oO O...O",
 "Y": "O...O Oo.oO .OoO. ..O.. ..O.. ..O.. ..O..", "Z": "OOOOO ...oO ..oOo ..O.. oOo.. Oo... OOOOO",
 "b": "O... O... OOOo O..O O..O O..O OOOo", "d": "...O ...O oOOO O..O O..O O..O oOOO", "f": ".oO .O. OOO .O. .O. .O. .O.", "h": "O... O... OOOo O..O O..O O..O O..O", "i": "O . O O O O O", "j": ".O .. .O .O .O .O .O .O Oo", "k": "O... O... O..O O.oO OOO. O.oO O..O", "l": "O. O. O. O. O. O. oO", "t": "... .O. OOO .O. .O. .O. .oO",
 ".": ". . . . . . O", ",": ".. .. .. .. .. .. .O Oo", ":": ". O . . . O .", ";": ".. .. .O .. .. .. .O Oo", "/": "..O ..O .oO .O. Oo. O.. O..", "\\": "O.. O.. Oo. .O. .oO ..O ..O", "-": "... ... ... OOO", "–": ".... .... .... OOOO", "—": "...... ...... ...... OOOOOO", "_": "..... ..... ..... ..... ..... ..... ..... OOOOO",
 "'": "O O", '"': "O.O O.O", "„": "... ... ... ... ... ... O.O O.O", "!": "O O O O O . O", "?": "oOOOo O...O ....O ..oOo ..O.. ..... ..O..", "(": "oO Oo O. O. O. Oo oO", ")": "Oo oO .O .O .O oO Oo", "[": "OO O. O. O. O. O. OO", "]": "OO .O .O .O .O .O OO",
 "+": "... ... .O. OOO .O.", "=": "... ... OOO ... OOO", "<": "... ..O .Oo Oo. .Oo ..O", ">": "... O.. oO. .oO oO. O..", "|": "O O O O O O O O", "%": "OO..O OO.oO ..oO. ..O.. .Oo.. Oo.OO O..OO", "°": ".O. O.O .O.", "·": ". . . O", "•": "... ... oOo OOO oOo",
 "&": "oOo.. O.O.. O.O.. oO..o O.O.O O..O. oOO.O", "#": ".O.O. .O.O. OOOOO .O.O. OOOOO .O.O. .O.O.", "*": "O.O .O. O.O", "@": "oOOOo O...O O.OOO O.O.O O.OOo O.... oOOOo",
 "Æ": "oOOOOO O.O... O.O... OOOOO. O.O... O.O... O.OOOO", "Œ": "oOOOOO O.O... O.O... O.OOO. O.O... O.O... oOOOOO", "ß": "oOOo O..O O..O O.Oo O..O O..O O.Oo", "đ": "...O. ..OOO oOOO. O..O. O..O. O..O. oOOO.", "Đ": ".OOOo .O..O .O..O OOO.O .O..O .O..O .OOOo",
 "Ø": "oOOOo O..OO O.oOO O.O.O OOo.O OO..O oOOOo", "ł": ".O. .O. .OO .O. OO. .O. .O.", "Ł": ".O... .O... .OO.. .O... OO... .O... .OOOO",
}
M_SMALL = {
 "a": "oOOo ...O oOOO O..O oOOO", "c": "oOOO O... O... O... oOOO", "e": "oOOo O..O OOOO O... oOOO", "g": "oOOO O..O O..O O..O oOOO ...O OOOo", "m": "OOoOo O.O.O O.O.O O.O.O O.O.O", "n": "OOOo O..O O..O O..O O..O", "o": "oOOo O..O O..O O..O oOOo",
 "p": "OOOo O..O O..O O..O OOOo O... O...", "q": "oOOO O..O O..O O..O oOOO ...O ...O", "r": "OoO OO. O.. O.. O..", "s": "oOOO O... oOOo ...O OOOo", "u": "O..O O..O O..O O..O oOOO", "v": "O...O O...O Oo.oO .OoO. ..O..", "w": "O...O O.O.O O.O.O O.O.O oOoOo",
 "x": "O...O oO.Oo .oOo. oO.Oo O...O", "y": "O..O O..O O..O O..O oOOO ...O OOOo", "z": "OOOO ..oO .OO. Oo.. OOOO", "æ": "OOoOo ..O.O oOOOO O.O.. oOoOO", "œ": "oOoOo O.O.O O.OOO O.O.. oOoOO", "ø": "oOOOo O.oOO O.O.O OOo.O oOOOo",
}
M_MARKS = {  # over an even and over an odd letter
 "acute": (".O o.", ".O o."), "grave": ("O. .o", "O. .o"), "circumflex": (".OO. O..O", ".O. O.O"), "caron": ("O..O .OO.", "O.O .O."), "tilde": ("oO.o o.Oo", ".O.O O.O."), "diaeresis": ("O..O", "O.O"), "dot": ("OO", "O"), "macron": ("OOOO", "OOO"), "breve": ("O..O oOOo", "O.O oOo"),
 "ring": ("oOOo oOOo", "oOo oOo"), "double acute": (".O.O o.o.", ".O.O o.o."), "cedilla": (".O Oo", ".O Oo"), "comma": (".. .O o.", ".. .O o."), "ogonek": ("O. oO", "O. oO"), "beside": ("O o",),
}
def ball(i, j, c, p): return ((i + .5) * p, (j + .5) * p, p * (.52 if c != "o" else .34))
def pearl(i, j, c, p): return ((i + .5) * p, (j + .5) * p, p * (.498 if c != "o" else .335))

M_DISC = "...OOOOO... .oOOOOOOOo. .OOOOOOOOO. OOOOOOOOOOO OOOOOOOOOOO OOOOOOOOOOO OOOOOOOOOOO OOOOOOOOOOO .OOOOOOOOO. .oOOOOOOOo. ...OOOOO..."
M_CLOUD = "....oOOo... ...OOOOOO.. .oOOOOOOO.. oOOOOOOOOOo OOOOOOOOOOO OOOOOOOOOOO oOOOOOOOOOo"
def holes(rows, *spots):
    r = [list(q) for q in rows.split()]
    for i, j in spots: r[j][i] = "."
    return " ".join("".join(q) for q in r)
M_BELL = ".....O..... ...oOOOo... ...OOOOO... ..oOOOOOo.. ..OOOOOOO.. ..OOOOOOO.. ..OOOOOOO.. .oOOOOOOOo. .OOOOOOOOO. ........... ....OOO...."
M_CONE = "....o ...OO ..OOO OOOOO OOOOO OOOOO ..OOO ...OO ....o"
M_UP = "....O.... ...OOO... ..OOoOO.. .OOo.oOO. OOo...oOO Oo.....oO"
M_SYMBOLS = {
 "bluetooth": "...Oo.. ...OOo. o..O.Oo Oo.O.oO .OoOoO. ..OOO.. .OoOoO. Oo.O.oO o..O.Oo ...OOo. ...Oo..",
 "bell": M_BELL, "bell-on": onto(M_BELL, "oOo OOO oOo", 8, 0),
 "wired": "oOOOOOOOOOo OOOOOOOOOOO OOOO...OOOO OOOO...OOOO OO.......OO OO.......OO OO.O.O.O.OO OO.O.O.O.OO OOOOOOOOOOO oOOOOOOOOOo",
 "hotspot": ".Oo.....oO. Oo.......oO O..O...O..O O.O.oOo.O.O O.O.OOO.O.O O.O.oOo.O.O O..O...O..O Oo.......oO .Oo.....oO.",
 "flight": ".....O..... ....oOo.... ....OOO.... ...oOOOo... ..OOOOOOO.. oOOOOOOOOOo OOO.OOO.OOO ....OOO.... ....OOO.... ...OOOOO... ..oO.O.Oo..",
 "vpn": "oOOOo...... OO.OO...... O...OOOOOOO O...OOOOOOO OO.OO..O.O. oOOOo..O.O.",
 "mic": "...oOo... ...OOO... ...OOO... O..OOO..O O..OOO..O Oo.oOo.oO oO.....Oo .oOOOOOo. ....O.... ....O.... ..OOOOO..",
 "headphones": "...OOOOO... .oOo...oOo. .O.......O. O.........O O.........O OOO.....OOO OOO.....OOO OOO.....OOO OOO.....OOO oOO.....OOo",
 "clipboard": "...OOO... oO.OOO.Oo OO.....OO OOOOOOOOO OO.....OO OOOOOOOOO OO.....OO OOOOOOOOO OO...OOOO OOOOOOOOO oOOOOOOOo",
 "sun": ".....O..... .O.......O. ........... ...oOOOo... ...OOOOO... O..OOOOO..O ...OOOOO... ...oOOOo... ........... .O.......O. .....O.....",
 "brightness": ".....o..... .o.......o. ........... ...oOOxw... ...OOOxx... o..OOOxx..o ...OOOxx... ...oOOxw... ........... .o.......o. .....o.....",
 "moon": "...oOO.... ..OOo..... .OOO...... oOOO...... OOOO...... OOOOo..... OOOOOo..oO oOOOOOOOOo .OOOOOOOO. ..oOOOOo..",
 "drive": ".OOOOO. .O.O.O. .OOOOO. ....... oOOOOOo OOOOOOO OOOOOOO OOOOOOO OOOOOOO OOOOOOO oOOOOOo",
 "note": "...oOOOOOOO ...OOOOOOOO ...O......O ...O......O ...O......O ...O......O ...O...oOOO oOOO...OOOO OOOO...oOOo oOOo.......",
 "play": folded("Oo....... OOO...... OOOOO.... OOOOOOO..", "OOOOOOOOO"), "pause": folded("oOo...oOo OOO...OOO OOO...OOO OOO...OOO OOO...OOO"),
 "phone": "oOOOOOo OO...OO OOOOOOO OOOOOOO OOOOOOO OOOOOOO OOOOOOO OOOOOOO OOOOOOO OOO.OOO oOOOOOo",
 "printer": "..OOOOOOO.. ..OOOOOOO.. ........... oOOOOOOOOOo OOOOOOOOO.O OOOOOOOOOOO OO.......OO oO.OOOOO.Oo ...OOOOO... ...OOOOO...",
 "update": holes(M_DISC, *[(5, j) for j in range(2, 9)], (3, 6), (4, 7), (6, 7), (7, 6)),
 "info": holes(M_DISC, (5, 2), *[(5, j) for j in range(4, 9)]),
 "keyboard": "oOOOOOOOOOo OO.O.O.O.OO OOOOOOOOOOO OO.O.O.O.OO OOOOOOOOOOO OOO.....OOO oOOOOOOOOOo",
 "up": M_UP, "down": flipped(M_UP), "left": lying(M_UP), "right": mirrored(lying(M_UP)),
 "camera": folded("oOOOOOOo... OOOOOOOO..O OOOOOOOO.OO", "OOOOOOOO.OO OOOOOOOO.OO"),
 "lock": "..oOOOo.. ..O...O.. ..O...O.. ..O...O.. oOOOOOOOo OOOOOOOOO OOOO.OOOO OOOO.OOOO OOOOOOOOO oOOOOOOOo",
 "touchpad": "oOOOOOOOOOo OOOOOOOOOOO OOOOOOOOOOO OOOOOOOOOOO OOOOOOOOOOO ........... OOOOO.OOOOO oOOOO.OOOOo",
 "shield": "oOOOOOOOo OOOOOOOOO OOOOOOO.O OOOOOO.OO O.OOO.OOO OO.O.OOOO OOO.OOOOO oOOOOOOOo .oOOOOOo. ..oOOOo.. ....O....",
 "restart": "....O...... ....OOO.... ..OOOOOOO.. .OO.OOO.... OO..O.....O O.........O O.........O O.........O OO.......OO .OO.....OO. ..OOOOOOO..", "leave": "OOOOOO..... OOOOOO.O... OOOOOO.OO.. OOO.....OO. OOO.OOOOOOO OOO.....OO. OOOOOO.OO.. OOOOOO.O... OOOOOO.....",
 "user": "...OOO... ..OOOOO.. ..OOOOO.. ..OOOOO.. ...OOO... ......... ..OOOOO.. .OOOOOOO. OOOOOOOOO OOOOOOOOO", "hibernate": "....OOO.... .O...O...O. ..O..O..O.. ...O.O.O... O...OOO...O OOOOOOOOOOO O...OOO...O ...O.O.O... ..O..O..O.. .O...O...O. ....OOO....",
 "power": ".....O..... ..O..O..O.. .Oo..O..oO. Oo...O...oO O....O....O O....O....O O.........O Oo.......oO .Oo.....oO. ..OOo.oOO.. ....OOO....",
 "warning": ".....O..... ....OOO.... ....OOO.... ...OO.OO... ...OO.OO... ..OOO.OOO.. ..OOO.OOO.. .OOOOOOOOO. .OOOO.OOOO. OOOOOOOOOOO",
 "cloud": M_CLOUD, "sun-cloud": "....O...... O.......O.. ...OOO..... ..OOOOO.... ..OOOo..... O.OO..oOOo. .....OOOOOO ...oOOOOOOO ...OOOOOOOO ...oOOOOOOo",
 "rain": M_CLOUD.rsplit(" ", 2)[0] + " oOOOOOOOOOo ........... ..O..O..O.. .oO.oO.oO.. .O..O..O...", "snow": M_CLOUD.rsplit(" ", 2)[0] + " oOOOOOOOOOo ........... ..O.....O.. .....O..... ..O.....O..",
 "storm": onto(M_CLOUD + " ........... ........... ........... ...........", "..OO .OO. OOOO ..OO .OO. .O..", 3, 5),
 "fog": "..OOOOOOOO. ........... OOOOOOO.... ........... ....OOOOOOO ........... .OOOOOOO...",
 "calendar": "..O.....O.. oO.OOOOO.Oo OOOOOOOOOOO ........... OOOOOOOOOOO OO.O.O.O.OO OOOOOOOOOOO OO.O.O.OOOO OOOOOOOOOOO oOOOOOOOOOo",
 "search": "..OOOO..... .Oo..oO.... Oo....oO... O......O... O......O... Oo....oO... .Oo..oO.... ..OOOOOo... ......oOO.. .......OOOo ........oOO",
 "settings": folded("....OOO.... .OO.OOO.OO. .OOOOOOOOO. ..OOOOOOO.. OOOO...OOOO", "OOO.....OOO"),
 "mail": "oOOOOOOOOOo .OOOOOOOOO. O.OOOOOOO.O OO.OOOOO.OO OOO.OOO.OOO OOOO...OOOO OOOOOOOOOOO oOOOOOOOOOo",
}
M_FAN = "..c33333c.. c33c...c33c 3c.......c3 ...b222b... ..22b.b22.. ..b.....b.. ....a1a.... ....111.... ....a1a...."
def crossed(rows, size, thick, clear, big):
    """Crossed out from corner to corner, with clear squares beside the line."""
    r = [list(q) for q in padded(rows, size, size).split()]
    for j in range(size):
        for i in range(size):
            d = i - j
            if -clear <= d <= clear + thick - 1: r[j][i] = big if 0 <= d < thick else "."
    return " ".join("".join(q) for q in r)

def matrixPicture(n):
    base, _, k = n.rpartition("-"); k = int(k) if k.isdigit() else None
    def levels(rows, lit):                        # 1, 2, 3 and a, b, c: parts that light up one after another
        return "".join("O" if c in "123" and int(c) <= lit else "x" if c in "123" else ("o" if "abc".index(c) < lit else "w") if c in "abc" else c for c in rows)
    if base == "wifi" and k is not None: rows = levels(M_FAN, min(k, 3))
    elif n == "wifi-off": rows = crossed(levels(M_FAN, 3), 11, 1, 1, "O")
    elif base == "mobile": rows = " ".join("".join("." if c % 3 == 2 or 10 - j > (3, 5, 8, 10)[c // 3] else "O" if k > c // 3 else "x" for c in range(11)) for j in range(10))
    elif base in ("battery", "charging") and k is not None or n == "battery-none":
        k = k or 0; rows = " ".join("".join(("O" if i < k else "x") if not (i in (0, 9) and j in (0, 6)) else ("o" if i < k else "w") for i in range(10)) + (("O" if k > 9 else "x") if 2 <= j <= 4 else ".") for j in range(7))
        if base == "charging": rows = charging(k, 6, 7, "..O .OO .OO OO. OOO .OO .OO OO. O..", False, "O", 3)
        if n == "battery-none": rows = onto(rows, "O.O .O. O.O", 4, 2, 1, False)
    elif base == "volume":
        r = [list(q + "......") for q in M_CONE.split()]
        if k == 0: r = [list(q) for q in onto(" ".join("".join(q) for q in r), "O.O .O. O.O", 7, 3).split()]
        else:
            for w, spots in enumerate(([(6, 3, "O"), (6, 4, "O"), (6, 5, "O")], [(8, j, "O") for j in range(2, 7)] + [(7, 1, "o"), (7, 7, "o")], [(10, j, "O") for j in range(1, 8)] + [(9, 0, "o"), (9, 8, "o")])):
                for i, j, c in spots: r[j][i] = c if k > w else {"O": "x", "o": "w"}[c]
        rows = " ".join("".join(q) for q in r)
    elif n == "bluetooth-on": rows = " ".join(("OO"[0] if j == 5 else ".") + "." + q + "." + ("O" if j == 5 else ".") for j, q in enumerate(M_SYMBOLS["bluetooth"].split()))
    elif n.endswith("-off"): rows = crossed(M_SYMBOLS[n[:-4]], 11, 1, 1, "O")
    else: rows = M_SYMBOLS[{"night": "moon", "sleep": "moon"}.get(n, n)]
    return picture(rows, 86.5, pearl)

WHITE = ("#ffffff", "#ccd2de"); RED = ("#ff8a80", "#f0182d")
matrix = Style(id="matrix", name="Matrix", X=500, stem=100, make=Grid(M_CAPS, M_SMALL, M_MARKS, 7, 5, 100, ball, 100, 3.4, 5, bigAbove=.85).alphabet, **byHand(matrixPicture),
    look=Look(upper=WHITE[0], lower=WHITE[1], many={k: RED for k in ("bell", "power", "warning", "mic")}, bevel=1.25, rim=.8, shade=.75, shine=.8, sharp=18, back=.35, shadow=.55, faint=.26, onLight=("#5a6170", "#0d1016")))


# ------------------------------------------------ Voxel: blocks with a hair of air, two of them to a line

def times(*pairs): return " ".join(" ".join([r] * k) for r, k in zip(pairs[::2], pairs[1::2]))
V_CAPS = {
 "0": times(".#####.", 1, "#######", 1, "##...##", 6, "#######", 1, ".#####.", 1), "1": times("...##..", 1, "..###..", 1, ".####..", 2, "...##..", 4, ".######", 2),
 "2": ".#####. ####### ##...## .....## ....### ..####. .###... ###.... ####### #######", "3": ".#####. ####### ##...## .....## ..####. ..####. .....## ##...## ####### .#####.",
 "4": "....##. ...###. ..####. .##.##. ##..##. ##..##. ####### ####### ....##. ....##.", "5": "####### ####### ##..... ######. ####### .....## .....## ##...## ####### .#####.",
 "6": ".#####. ####### ##..... ##..... ######. ####### ##...## ##...## ####### .#####.", "7": "####### ####### .....## ....### ....##. ...###. ...##.. ..###.. ..##... ..##...",
 "8": ".#####. ####### ##...## ##...## .#####. .#####. ##...## ##...## ####### .#####.", "9": ".#####. ####### ##...## ##...## ####### .###### .....## .....## ####### .#####.",
 "A": times("..###..", 1, ".#####.", 1, "###.###", 1, "##...##", 2, "#######", 2, "##...##", 3), "B": "######. ####### ##...## ##...## ######. ######. ##...## ##...## ####### ######.",
 "C": times(".#####.", 1, "#######", 1, "##...##", 1, "##.....", 4, "##...##", 1, "#######", 1, ".#####.", 1), "D": times("#####..", 1, "######.", 1, "##..###", 1, "##...##", 4, "##..###", 1, "######.", 1, "#####..", 1),
 "E": times("######", 2, "##....", 2, "#####.", 2, "##....", 2, "######", 2), "F": times("######", 2, "##....", 2, "#####.", 2, "##....", 4), "G": ".#####. ####### ##...## ##..... ##.#### ##.#### ##...## ##...## ####### .#####.",
 "H": times("##...##", 4, "#######", 2, "##...##", 4), "I": times("####", 2, ".##.", 6, "####", 2), "J": times("....##", 7, "##..##", 1, "######", 1, ".####.", 1), "K": folded("##...## ##..### ##.###. #####.. ####..."), "L": times("##....", 8, "######", 2),
 "M": times("##....##", 1, "###..###", 1, "########", 2, "##.##.##", 2, "##....##", 4), "N": times("##...##", 1, "###..##", 2, "####.##", 2, "##.####", 2, "##..###", 2, "##...##", 1), "O": folded("..###.. .#####. ###.### ##...## ##...##"),
 "P": times("######.", 1, "#######", 1, "##...##", 2, "#######", 1, "######.", 1, "##.....", 4), "Q": "..###.. .#####. ###.### ##...## ##...## ##...## ##.#.## ###.### .#####. ..###.#", "R": "######. ####### ##...## ##...## ####### ######. ##.###. ##..### ##...## ##...##",
 "S": ".#####. ####### ##...## ##..... ######. .###### .....## ##...## ####### .#####.", "T": times("######", 2, "..##..", 8), "U": times("##...##", 8, "#######", 1, ".#####.", 1), "V": times("##...##", 5, "###.###", 1, ".##.##.", 1, ".#####.", 1, "..###..", 1, "...#...", 1),
 "W": times("##....##", 4, "##.##.##", 2, "########", 2, "###..###", 1, "##....##", 1), "X": folded("##...## ##...## ###.### .#####. ..###.."), "Y": times("##..##", 3, "######", 1, ".####.", 1, "..##..", 5), "Z": "####### ####### ....### ...###. ...##.. ..##... .###... ###.... ####### #######",
 "b": times("##....", 3, "#####.", 1, "######", 1, "##..##", 3, "######", 1, "#####.", 1), "d": times("....##", 3, ".#####", 1, "######", 1, "##..##", 3, "######", 1, ".#####", 1), "f": times("..###", 1, ".####", 1, ".##..", 1, "#####", 2, ".##..", 5), "h": times("##....", 3, "#####.", 1, "######", 1, "##..##", 5),
 "i": times("##", 2, "..", 1, "##", 7), "j": times("..##", 2, "....", 1, "..##", 8, "####", 1, "###.", 1), "k": times("##....", 3) + " ##..## ##.### ####.. ###... ####.. ##.### ##..##", "l": times("##.", 8, "###", 1, ".##", 1), "t": times(".....", 1, ".##..", 2, "#####", 2, ".##..", 3, ".####", 1, "..###", 1),
 ".": times("..", 8, "##", 2), ",": times("...", 8, ".##", 2, "##.", 1), ":": times("..", 2, "##", 2, "..", 2, "##", 2, "..", 2), ";": times("...", 3, ".##", 2, "...", 3, ".##", 2, "##.", 1), "/": times("...##", 2, "..###", 1, "..##.", 2, ".##..", 2, "###..", 1, "##...", 2), "\\": times("##...", 2, "###..", 1, ".##..", 2, "..##.", 2, "..###", 1, "...##", 2),
 "-": times("....", 5, "####", 2), "–": times("......", 5, "######", 2), "—": times("..........", 5, "##########", 2), "_": times("......", 10, "######", 2), "'": times("##", 3), '"': times("##.##", 3), "„": times(".....", 8, "##.##", 3), "!": times("##", 7, "..", 1, "##", 2),
 "?": ".#####. ####### ##...## .....## ...#### ..####. ..##... ....... ..##... ..##...", "(": times("..##", 1, ".###", 1, ".##.", 1, "##..", 4, ".##.", 1, ".###", 1, "..##", 1), ")": times("##..", 1, "###.", 1, ".##.", 1, "..##", 4, ".##.", 1, "###.", 1, "##..", 1), "[": times("####", 2, "##..", 6, "####", 2), "]": times("####", 2, "..##", 6, "####", 2),
 "+": times("......", 3, "..##..", 2, "######", 2, "..##..", 2), "=": times("......", 3, "######", 2, "......", 1, "######", 2), "<": "..... ..... ...## ..### .###. ###.. .###. ..### ...##", ">": "..... ..... ##... ###.. .###. ..### .###. ###.. ##...", "|": times("##", 12),
 "%": "##...## ##..### ....##. ...###. ...##.. ..##... .###... .##.... ###..## ##...##", "°": ".##. #..# #..# .##.", "·": times("..", 5, "##", 2), "•": times("....", 3) + " .##. #### #### .##.", "&": ".####.. ##..##. ##..##. .####.. .###... ####.## ##.###. ##..##. ####### .###.##",
 "#": times(".##.##.", 2, "#######", 2, ".##.##.", 2, "#######", 2, ".##.##.", 2), "*": "##.## .###. ##### .###. ##.##", "@": ".######. ######## ##....## ##.##### ##.##.## ##.##.## ##.##### ##...... #######. .######.",
 "Æ": times(".########", 1, "#########", 1, "##.##....", 2, "########.", 2, "##.##....", 2, "##.######", 2), "Œ": times(".########", 1, "#########", 1, "##.##....", 2, "##.#####.", 2, "##.##....", 2, "#########", 1, ".########", 1), "ß": ".####. ###### ##..## ##..## ##.##. ##.##. ##..## ##..## ##.### ##.##.",
 "đ": times("....##.", 1, "..#####", 1, "....##.", 1, ".#####.", 1, "######.", 1, "##..##.", 3, "######.", 1, ".#####.", 1), "Đ": ".#####.. .######. .##..### .##...## #####.## #####.## .##...## .##..### .######. .#####..", "Ø": "..###.# .###### ###.### ##..### ##.#.## ##.#.## ###..## ###.### ######. #.###..",
 "ł": ".##.. .##.. .##.# .#### .###. ###.. .##.. .##.. .#### ..###", "Ł": ".##.... .##.... .##.#.. .####.. .###... ###.... .##.... .##.... .###### .######",
}
V_SMALL = {
 "a": ".####. ###### ....## .##### ##..## ###### .#####", "c": times(".#####", 1, "######", 1, "##....", 3, "######", 1, ".#####", 1), "e": ".####. ###### ##..## ###### ##.... ###### .#####", "g": times(".#####", 1, "######", 1, "##..##", 3, "######", 1, ".#####", 1, "....##", 1, "######", 1, "#####.", 1),
 "m": times("#######.", 1, "########", 1, "##.##.##", 5), "n": times("#####.", 1, "######", 1, "##..##", 5), "o": times(".####.", 1, "######", 1, "##..##", 3, "######", 1, ".####.", 1), "p": times("#####.", 1, "######", 1, "##..##", 3, "######", 1, "#####.", 1, "##....", 3), "q": times(".#####", 1, "######", 1, "##..##", 3, "######", 1, ".#####", 1, "....##", 3),
 "r": times("##.##", 1, "#####", 1, "###..", 1, "##...", 4), "s": ".##### ###### ##.... .####. ....## ###### #####.", "u": times("##..##", 5, "######", 1, ".#####", 1), "v": times("##..##", 4, "######", 1, ".####.", 1, "..##..", 1), "w": times("##.##.##", 5, "########", 1, ".##..##.", 1), "x": "##..## ###### .####. ..##.. .####. ###### ##..##",
 "y": times("##..##", 5, "######", 1, ".#####", 1, "....##", 1, "######", 1, "#####.", 1), "z": "###### ###### ...##. ..##.. .##... ###### ######", "æ": ".######. ######## ...##.## .####### ##.##... ######## .#######", "œ": ".######. ######## ##.##.## ##.##### ##.##... ######## .#######", "ø": ".####.# ######. ##.###. ##.#.## .###.## .###### #.####.",
}
V_MARKS = {
 "acute": ("..## .##.", "..## .##."), "grave": ("##.. .##.", "##.. .##."), "circumflex": ("..##.. .####. ##..##", "..#.. .###. ##.##"), "caron": ("##..## .####. ..##..", "##.## .###. ..#.."), "tilde": (".##.## ##.##.", ".##.# #.##."), "diaeresis": ("##..## ##..##", "##.## ##.##"), "dot": ("## ##", "### ###"), "macron": ("###### ######", "##### #####"),
 "breve": ("##..## .####.", "##.## .###."), "ring": (".##. #..# .##.", ".###. .#.#. .###."), "double acute": (".##.## ##.##.", ".##.## ##.##."), "cedilla": (".##. ..## ####", ".#. .## ###"), "comma": ("... .## ##.", "... .## ##."), "ogonek": ("##. .##", "##. .##"), "beside": ("## ## #.",),
}
AIR = 2.7
def block(i, j, c, p): return [(i * p + AIR, j * p + AIR), (i * p + AIR, (j + 1) * p - AIR), ((i + 1) * p - AIR, (j + 1) * p - AIR), ((i + 1) * p - AIR, j * p + AIR)]

V_DISC = folded("....######.... ..##########.. .############. .############. ############## ############## ##############")
V_CLOUD = ".....####..... ....######.... ...########... .###########.. #############. ############## ############## .############."
V_BELL = times("......##......", 1, "....######....", 1, "...########...", 6, "..##########..", 1, ".############.", 2, "..............", 1, ".....####.....", 1, "......##......", 1)
V_UP = ".....##..... ....####.... ...######... ..###..###.. .###....###. ###......### ##........##"
V_CONE = "...## ..### .#### ##### ##### ##### ##### ##### ##### .#### ..### ...##"
V_RUNE = folded("...##... ...###.. ...####. ##.##.## .####.## ..#####. ...###..")
V_SYMBOLS = {
 "bluetooth": V_RUNE, "bell": V_BELL, "bell-on": onto(V_BELL, ".##. #### #### .##.", 10, 0),
 "wired": ".############. ############## #####....##### #####....##### ###........### ###........### ###........### ###.#.##.#.### ###.#.##.#.### ############## ############## .############.",
 "hotspot": ".##........##. ##..........## ##.##....##.## ##.##....##.## ##.##.##.##.## ##.##.##.##.## ##.##.##.##.## ##.##.##.##.## ##....##....## .##...##...##. ......##...... .....####.....",
 "flight": "......##...... .....####..... .....####..... .....####..... ....######.... ..##########.. ############## ############## ##...####...## .....####..... .....####..... ....######.... ...########... ...##.##.##...",
 "vpn": ".#####........ #######....... ##...######### ##...######### ##...##..##.## #######..##.## .#####........",
 "mic": "....####.... ...######... ...######... ...######... ...######... ##.######.## ##.######.## ##..####..## ###......### .##########. ..########.. .....##..... .....##..... ...######...",
 "headphones": times("....######....", 1, "..##########..", 1, ".####....####.", 1, ".##........##.", 1, "##..........##", 3, "####......####", 5, ".###......###.", 1),
 "clipboard": "....####.... .##.####.##. ###.####.### ###......### ############ ###......### ############ ###......### ############ ###....##### ############ ############ .##########.",
 "sun": folded("......##...... ......##...... .##........##. .##..####..##. ....######.... ...########... ##.########.##"), "brightness": folded(".............. ......##...... ..#........#.. .....####..... ....######.... ...########... .#.########.#."),
 "moon": "....####.... ..#####..... .####....... .####....... #####....... #####....... ######...... #######...## ############ .##########. .##########. ..########.. ....####....",
 "drive": times("..######..", 1, "..#.##.#..", 2, "..######..", 1, "..........", 1, ".########.", 1, "##########", 7, ".########.", 1), "note": times("....#########", 3, "....##.....##", 5, "....##..#####", 1, ".#####..#####", 1, "######..#####", 1, "######...###.", 1, ".####........", 1),
 "play": folded("##.......... ####........ ######...... ########.... ##########.. ############"), "pause": times("####..####", 12), "phone": times(".######.", 1, "###..###", 1, "########", 9, "###..###", 1, "########", 1, ".######.", 1),
 "printer": "...########... ...########... ...########... .............. .############. ############## ###########.## ############## ###........### ###.######.### ....######.... ....######.... ....######....",
 "update": holes(V_DISC, *[(i, j) for j in range(3, 11) for i in (6, 7)], (3, 7), (4, 7), (4, 8), (5, 8), (5, 9), (10, 7), (9, 7), (9, 8), (8, 8), (8, 9)), "info": holes(V_DISC, *[(i, j) for j in (3, 4, 6, 7, 8, 9, 10) for i in (6, 7)]),
 "keyboard": ".############. ############## ##.##.##.##.## ############## ##.##.##.##.## ############## ###........### ############## .############.",
 "up": V_UP, "down": flipped(V_UP), "left": lying(V_UP), "right": mirrored(lying(V_UP)), "camera": folded(".#######...... #########....# #########...## #########.#### #########.####"),
 "lock": times("..######..", 1, ".########.", 1, ".##....##.", 3, "##########", 2, "####..####", 3, "##########", 2, ".########.", 1), "touchpad": times(".############.", 1, "##############", 5, "..............", 1, "######..######", 2, ".#####..#####.", 1),
 "shield": ".....##..... ..########.. ############ ############ #########.## ########..## ##.####..### ##..##..#### ###....##### .###..#####. .##########. ..########.. ...######... .....##.....",
 "restart": "......#....... ......###..... ...########... ..##########.. .###..#####... ###...###...## ##....#.....## ##..........## ##..........## ###........### .###......###. ..##########.. ...########...",
 "leave": "########...... ########...... ########.#.... ########.###.. ####......###. ####.######### ####.######### ####......###. ########.###.. ########.#.... ########...... ########......",
 "user": "....####.... ...######... ...######... ...######... ...######... ....####.... ............ ...######... .##########. ############ ############ ############",
 "hibernate": ".....####..... ......##...... .##...##...##. .###..##..###. ...##.##.##... #...######...# ############## ############## #...######...# ...##.##.##... .###..##..###. .##...##...##. ......##...... .....####.....",
 "power": "......##...... ......##...... ..##..##..##.. .###..##..###. ###...##...### ##....##....## ##....##....## ##..........## ##..........## ###........### .###......###. ..##########.. ...########...",
 "warning": "......##...... .....####..... .....####..... ....######.... ....##..##.... ...###..###... ...###..###... ..####..####.. ..##########.. .#####..#####. .#####..#####. ############## ##############",
 "cloud": V_CLOUD, "sun-cloud": "....##........ #........#.... ...####....... ..######...... ..######...... #.####..###... ..###..#####.. ......#######. #....######### ....########## ....########## .....########.",
 "rain": V_CLOUD + " .............. ...##..##..##. ...##..##..##. ..##..##..##.. ..##..##..##..", "snow": V_CLOUD + " .............. ..##......##.. ..##..##..##.. ......##...... ..............", "storm": onto(V_CLOUD + " .............." * 6, "...##. ..##.. .##... #####. ..##.. .##... ##....", 4, 6),
 "fog": "...#########.. ...#########.. .............. ##########.... ##########.... .............. ....########## ....########## .............. ..########.... ..########....",
 "calendar": "..##......##.. #.##.####.##.# #.##.####.##.# ##....##....## ############## .............. ############## ##.##.##.##.## ############## ##.##.##.##### ############## .############.",
 "search": "...####....... .########..... .##....##..... ##......##.... ##......##.... ##......##.... ##......##.... .##....##..... .#########.... ...########... ........####.. .........####. ..........#### ...........##.",
 "settings": folded(".....####..... .##.######.##. .############. ..##########.. .####....####. #####....##### ####......####"),
 "mail": ".############. ..##########.. #..########..# ##..######..## ###..####..### ####......#### ######..###### ############## ############## .############.",
}
V_FAN = "...33333333... .333333333333. 333........333 33..222222..33 ...22222222... ..222....222.. ..22..11..22.. .....1111..... .....1111..... ......11......"
def voxelPicture(n):
    base, _, k = n.rpartition("-"); k = int(k) if k.isdigit() else None
    def levels(rows, lit): return "".join(("#" if int(c) <= lit else "x") if c in "123" else c for c in rows)
    if base == "wifi" and k is not None: rows = levels(V_FAN, min(k, 3))
    elif n == "wifi-off": rows = crossed(levels(V_FAN, 3), 14, 2, 1, "#")
    elif base == "mobile": rows = " ".join("".join("." if c % 4 > 1 or 12 - j > (3, 6, 9, 12)[c // 4] else "#" if k > c // 4 else "x" for c in range(14)) for j in range(12))
    elif base in ("battery", "charging") and k is not None or n == "battery-none":
        k = k or 0; e = k + 1 + (k > 9); rows = " ".join("".join("." if i in (0, 11) and j in (0, 7) else "#" if i < e or i in (0, 11) or j in (0, 7) else "x" for i in range(12)) + ("#" if 2 <= j <= 5 else ".") for j in range(8))
        if base == "charging": rows = charging(k, 7, 8, "...## ..### .###. ###.. ##### ##### ..### .###. ###.. ##...", True, "#", 4)
        if n == "battery-none": rows = onto(rows, "#..# .##. .##. #..#", 4, 2, 1, False)
    elif base == "volume":
        r = [list(q + "." * 9) for q in V_CONE.split()]
        if k == 0: r = [list(q) for q in onto(" ".join("".join(q) for q in r), "##..## .####. ..##.. ..##.. .####. ##..##", 8, 3).split()]
        else:
            for w, (a, b, c) in enumerate(((6, 4, 7), (9, 2, 9), (12, 0, 11))):
                for j in range(b, c + 1):
                    for i in (a, a + 1):
                        if not (w and j in (b, c) and i > a): r[j][i] = "#" if k > w else "x"
        rows = " ".join("".join(q) for q in r)
    elif n == "bluetooth-on": rows = " ".join(("##" if j in (6, 7) else "..") + "." + q + "." + ("##" if j in (6, 7) else "..") for j, q in enumerate(V_RUNE.split()))
    elif n.endswith("-off"): rows = crossed(V_SYMBOLS[n[:-4]], 14, 2, 1, "#")
    else: rows = V_SYMBOLS[{"night": "moon", "sleep": "moon"}.get(n, n)]
    return picture(rows, 69.2, block)

SKY, PINK, LIME, SUN, VIOLET, MINT, CORAL, ICE = ("#7ce7ff", "#1597ff"), ("#ff9be0", "#ff2f92"), ("#c6ff6b", "#35c92e"), ("#ffe95c", "#ff9a0a"), ("#cda4ff", "#7a35ff"), ("#7dffd8", "#06b993"), ("#ffa585", "#ff3f3f"), ("#f2fbff", "#9fd0ff")
def arcade(blue, pink, green, yellow, violet, mint, red, ice):
    out = {}
    for pair, names in ((blue, "wifi mobile hotspot flight camera user hibernate"), (violet, "bluetooth moon night sleep note clipboard"), (pink, "volume headphones play pause leave"), (green, "battery charging phone printer"), (yellow, "bell sun brightness lock sun-cloud"), (mint, "wired vpn shield update restart drive"), (red, "mic warning power storm calendar"), (ice, "cloud rain snow fog mail keyboard touchpad search settings info up down left right")):
        for n in names.split(): out[n] = pair
    return out
voxel = Style(id="voxel", name="Voxel", X=490, stem=140, make=Grid(V_CAPS, V_SMALL, V_MARKS, 10, 7, 70, block, 104, 4, 7).alphabet, **byHand(voxelPicture),
    look=Look(upper="#fff7b0", lower="#ffb21e", many=arcade(SKY, PINK, LIME, SUN, VIOLET, MINT, CORAL, ICE), bevel=.62, rim=1.0, shade=.75, shine=.25, back=.2, shadow=.6, faint=.27, onLight=("#7a4bd8", "#38148c")))


# ------------------------------------------------ Segment: long pieces that meet with an even thin gap

def clipped(points, nx, ny, far):
    """The part of a shape with bulging edges where nx·x + ny·y <= far."""
    out = []; n = len(points)
    for i in range(n):
        a, b = points[i], points[(i + 1) % n]; u, v = nx * a[0] + ny * a[1] - far, nx * b[0] + ny * b[1] - far
        if u <= 0: out.append(a)
        if (u < 0 < v) or (v < 0 < u): k = u / (u - v); out.append((a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k))
    return out

def pieces(edges, t, gap, ends=.5, bite=.56, tip=.32):
    """Every edge ((x, y), (x, y)) as one piece, t thick. Where pieces meet they
    are cut along the line between them; an outer corner is cut off a little, a
    free end reaches `ends` of the thickness further and has its corners cut."""
    nodes = {}; key = lambda p: (round(p[0], 1), round(p[1], 1)); out = []
    for a, b in edges: nodes.setdefault(key(a), []).append(b); nodes.setdefault(key(b), []).append(a)
    unit = lambda a, b: (lambda l: ((b[0] - a[0]) / l, (b[1] - a[1]) / l))(math.hypot(b[0] - a[0], b[1] - a[1]))
    for a, b in edges:
        d = unit(a, b); n = (-d[1], d[0]); h = t / 2; e = 3 * t
        q = [(p[0] + n[0] * s * h + d[0] * f, p[1] + n[1] * s * h + d[1] * f) for p, s, f in ((a, 1, -e), (b, 1, e), (b, -1, e), (a, -1, -e))]
        for p, w, r in ((a, d, b), (b, (-d[0], -d[1]), a)):        # w: from this end along the piece
            others = [o for o in nodes[key(p)] if key(o) != key(r)]; at = p[0], p[1]
            if others:
                for o in others:
                    v = unit(p, o); m = (v[0] - w[0], v[1] - w[1]); l = math.hypot(*m); m = (m[0] / l, m[1] / l); q = clipped(q, m[0], m[1], m[0] * at[0] + m[1] * at[1] - gap / 2)
                if len(others) == 1:
                    v = unit(p, others[0]); c = v[0] * w[0] + v[1] * w[1]; m = (-v[0] - w[0], -v[1] - w[1]); l = math.hypot(*m)
                    if l > .3: m = (m[0] / l, m[1] / l); q = clipped(q, m[0], m[1], m[0] * at[0] + m[1] * at[1] + t * (bite if c < .3 else .5))
                continue
            side = None
            for x, y in edges:                                  # an end on another piece's side stops before it
                if key(p) in (key(x), key(y)): continue
                v = unit(x, y); along = (p[0] - x[0]) * v[0] + (p[1] - x[1]) * v[1]; off = abs((p[0] - x[0]) * v[1] - (p[1] - x[1]) * v[0])
                if off < 1 and 0 < along < math.hypot(y[0] - x[0], y[1] - x[1]): side = (-v[1], v[0])
            if side:
                s = 1 if side[0] * w[0] + side[1] * w[1] > 0 else -1; m = (-s * side[0], -s * side[1]); q = clipped(q, m[0], m[1], m[0] * at[0] + m[1] * at[1] - h - gap)
            else:
                f = (at[0] - w[0] * ends * t, at[1] - w[1] * ends * t); q = clipped(q, -w[0], -w[1], -w[0] * f[0] - w[1] * f[1]); k = math.sqrt(.5)
                for s in (1, -1):
                    if tip: m = (k * (-w[0] + s * n[0]), k * (-w[1] + s * n[1])); c = (f[0] + s * n[0] * h, f[1] + s * n[1] * h); q = clipped(q, m[0], m[1], m[0] * c[0] + m[1] * c[1] - k * tip * t)
        out.append(q)
    return out

# Letters: a b c the upper row of points, d e f the middle, g h i the lower;
# small letters add A C above and G I below. Two letters are one piece.
G_BIG = {
 "0": "ac cf fi ig gd da", "1": "cf fi", "2": "ac cf fd dg gi", "3": "ac cf fi ig df", "4": "ad df cf fi", "5": "ca ad df fi ig", "6": "ca ad dg gi if fd", "7": "da ac cf fi", "8": "ac cf fi ig gd da df", "9": "fd da ac cf fi ig",
 "A": "gd da ac cf fi df", "B": "ag ac cf fi ig df", "C": "ca ag gi", "D": "ag ax xy yz zw wg", "E": "ca ad dg gi dm", "F": "ca ad dg dm", "G": "ca ag gi if fe", "H": "ad dg cf fi df", "I": "be eh ab bc gh hi", "J": "ci ig gd", "K": "ad dg dc di", "L": "ag gi",
 "M": "ag ci ae ec", "N": "ag ci ai", "O": "ac ci ig ga", "P": "da ac cf fd dg", "Q": "ac ci ig ga ei", "R": "da ac cf fe ed dg ei", "S": "ca ad df fi ig", "T": "ac bh", "U": "ag gi ic", "V": "ad cf dh fh", "W": "ag ci ge ei", "X": "ae ec eg ei", "Y": "ae ec eh", "Z": "ac cg gi",
}
G_SMALL = {
 "a": "ac cf fi ig gd df", "b": "Ag ac ci ig", "c": "ca ag gi", "d": "Ci ca ag gi", "e": "ac cf fd da dg gi", "f": "", "g": "ca ag gi cI IG", "h": "Ag ac ci", "k": "Ad dg dc di", "l": "Ag gn", "m": "ag ab bc bh ci", "n": "ag ac ci", "o": "ac ci ig ga", "p": "Ga ac ci ig", "q": "ca ag gi cI",
 "r": "ag ak", "s": "ca ad df fi ig", "t": "", "u": "ag gi ic", "v": "ah hc", "w": "ag gh hi ic bh", "x": "ae ec eg ei", "y": "ag gi cI IG", "z": "ac cg gi", "i": "ag", "j": "",
}
G_LEAN = math.tan(math.radians(6))
def segmentAlphabet(style):
    out = {}; gap = 17; side = 88; raw = {}
    def points(W, low, high, t, C=700):
        x0, x1, xm = 0, W, W / 2; lo, hi, md = low + t / 2, high - t / 2, (low + high) / 2; k = 118
        return dict(a=(x0, hi), b=(xm, hi), c=(x1, hi), d=(x0, md), e=(xm, md), f=(x1, md), g=(x0, lo), h=(xm, lo), i=(x1, lo), m=(W * .74, md), A=(x0, C - t / 2), C=(x1, C - t / 2), G=(x0, -200 + t / 2), I=(x1, -200 + t / 2), n=(W * .42, lo), k=(W * .74, hi), x=(x1 - k, hi), y=(x1, hi - k), z=(x1, lo + k), w=(x1 - k, lo))
    def net(text, P, t): return pieces([(P[q[0]], P[q[1]]) for q in text.split()], t, gap)
    def hexagon(x, y, w, h, c=.3): c *= min(w, h); return [(x - w / 2 + c, y - h / 2), (x + w / 2 - c, y - h / 2), (x + w / 2, y - h / 2 + c), (x + w / 2, y + h / 2 - c), (x + w / 2 - c, y + h / 2), (x - w / 2 + c, y + h / 2), (x - w / 2, y + h / 2 - c), (x - w / 2, y - h / 2 + c)]
    def leaning(parts): return Parts([[(x + G_LEAN * (y - 350), y) for x, y in p] for p in parts])
    def put(c, parts, adv=None, l=None, r=None):
        a, _, b, _ = Parts(parts).bounds; l = side / 2 if l is None else l; r = side / 2 if r is None else r; w = b - a + l + r; dx = l - a if adv is None else (adv - (b - a)) / 2 - a
        out[c] = (leaning(Parts(parts).moved(dx).parts), adv or w); raw[c] = (Parts(parts).moved(dx).parts, adv or w)
    td, tl, ts = 112, 104, 96; W = 348; room = W + td + side
    for c, v in G_BIG.items():
        t = td if c.isdigit() else tl; P = points({"M": 420, "W": 420, "I": 250, "J": 310, "E": 310, "F": 310, "L": 300, "T": 360, "Y": 380, "X": 370}.get(c, W if c.isdigit() else 356), 0, 700, t); put(c, net(v, P, t), room if c.isdigit() else None)
    w = 286; P = points(w, 0, 520, ts); T, B, X = 700 - ts / 2, ts / 2, 520 - ts / 2
    for c, v in G_SMALL.items():
        if v: put(c, net(v, P if c not in "mw" else points(420, 0, 520, ts), ts) + ([hexagon(0, 652, ts * 1.06, ts * 1.0)] if c == "i" else []))
    own = lambda *e, t=ts: pieces([((a, b), (c, d)) for a, b, c, d in e], t, gap)
    fx = 82; put("f", own((fx, T, 240, T), (fx, T, fx, X), (fx, X, fx, B), (-10, X, fx, X), (fx, X, 200, X)), l=side * .3, r=side * .1); put("t", own((fx, 640, fx, X), (fx, X, fx, B), (-10, X, fx, X), (fx, X, 215, X), (fx, B, 215, B)), l=side * .3, r=side * .3)
    j = own((0, X, 0, -152), (0, -152, -120, -152)); put("j", j + [hexagon(0, 652, ts * 1.06, ts * 1.0)], l=side / 2 - 90)
    d = 112; sq = lambda x, y: hexagon(x, y, d, d, .28); m = 350; low = -110
    tail = lambda x: [(x - d / 2, -12), (x + d / 2, -12), (x + d / 2 - 12, -40), (x - 18, -150), (x - d / 2 - 12, -150)]
    comma = lambda x, y=0: [[(x - d / 2 + 16, y + d), (x + d / 2 - 16, y + d), (x + d / 2, y + d - 16), (x + d / 2, y + 10), (x - 10, y - 110), (x - d / 2 - 10, y - 110), (x - d / 2, y)]]
    for c, parts in {".": [sq(0, d / 2)], ":": [sq(0, m - 150), sq(0, m + 150)], ",": comma(0), ";": comma(0) + [sq(0, m + 40)], "-": own((0, m, 150, m)), "–": own((0, m, 260, m)), "—": own((0, m, 560, m)), "_": own((0, -100, 380, -100)), "'": own((0, 620, 0, 560)), '"': own((0, 620, 0, 560), (170, 620, 170, 560)), "„": own((0, 0, 0, -60), (170, 0, 170, -60)),
        "!": own((0, T, 0, 290)) + [sq(0, d / 2)], "|": own((0, 720, 0, -60)), "/": own((0, 10, 230, 690)), "\\": own((230, 10, 0, 690)), "·": [sq(0, m)], "•": [hexagon(0, m, 220, 220)], "+": own((0, m, 160, m), (160, m, 320, m), (160, m, 160, 510), (160, m, 160, 190)), "=": own((0, m - 105, 300, m - 105), (0, m + 105, 300, m + 105)),
        "(": own((130, 720, 0, 590), (0, 590, 0, 110), (0, 110, 130, -20)), ")": own((0, 720, 130, 590), (130, 590, 130, 110), (130, 110, 0, -20)), "[": own((130, 690, 0, 690), (0, 690, 0, 10), (0, 10, 130, 10)), "]": own((0, 690, 130, 690), (130, 690, 130, 10), (130, 10, 0, 10)), "<": own((230, 580, 0, m), (0, m, 230, 120)), ">": own((0, 580, 230, m), (230, m, 0, 120)),
        "?": own((0, 500, 0, T), (0, T, w, T), (w, T, w, 370), (w, 370, w / 2, 370), (w / 2, 370, w / 2, 230)) + [sq(w / 2, d / 2)], "°": own((0, 520, 0, 665), (0, 665, 145, 665), (145, 665, 145, 520), (145, 520, 0, 520), t=70), "*": own((0, 560, 0, 690), (0, 560, 120, 600), (0, 560, -120, 600), (0, 560, 80, 450), (0, 560, -80, 450), t=64),
        "%": own((40, 0, 390, 700), t=84) + own((0, 480, 0, 655), (0, 655, 120, 655), (120, 655, 120, 480), (120, 480, 0, 480), t=66) + own((310, 45, 310, 220), (310, 220, 430, 220), (430, 220, 430, 45), (430, 45, 310, 45), t=66),
        "&": own((290, T, 40, T), (40, T, 40, m), (40, m, 0, m - 60), (0, m - 60, 0, B), (0, B, 260, B), (260, B, 260, m - 40), (40, m, 260, m - 40), (260, m - 40, 370, m - 40), t=88), "@": own((420, 40, 0, 40), (0, 40, 0, 660), (0, 660, 480, 660), (480, 660, 480, 190), (480, 190, 330, 190), (330, 190, 170, 190), (170, 190, 170, 480), (170, 480, 330, 480), (330, 480, 330, 190), t=78)}.items():
        put(c, parts, l=side * .35 if c in "/\\" else None, r=side * .35 if c in "/\\" else None)
    put("#", own(*[e for x in (110, 290) for e in ((x, 0, x, 230), (x, 230, x, 470), (x, 470, x, 700))], *[e for y in (230, 470) for e in ((0, y, 110, y), (110, y, 290, y), (290, y, 400, y))], t=78))
    put("Æ", own((0, B, 0, m), (0, m, 0, T), (0, T, 270, T), (270, T, 270, m), (270, m, 0, m), (270, m, 270, B), (270, T, 520, T), (270, m, 470, m), (270, B, 520, B))); put("Œ", own((270, T, 0, T), (0, T, 0, B), (0, B, 270, B), (270, B, 270, m), (270, m, 270, T), (270, T, 520, T), (270, m, 470, m), (270, B, 520, B)))
    y = 260; put("æ", own((0, X, 230, X), (230, X, 230, y), (230, y, 0, y), (0, y, 0, B), (0, B, 230, B), (230, B, 230, y), (230, X, 460, X), (460, X, 460, y), (460, y, 230, y), (230, B, 460, B))); put("œ", own((230, X, 0, X), (0, X, 0, B), (0, B, 230, B), (230, B, 230, y), (230, X, 230, y), (230, X, 460, X), (460, X, 460, y), (460, y, 230, y), (230, B, 460, B)))
    put("ß", own((0, -110, 0, T), (0, T, 240, T), (240, T, 240, 400), (240, 400, 110, 400), (240, 400, 300, 340), (300, 340, 300, B), (300, B, 150, B)))
    def struck(c, base, bar):                             # a thin bar over the letter, cut free of it
        parts = raw[base][0]; r = bar(Parts(parts).bounds); keep = []
        d_ = (r[2] - r[0], r[3] - r[1]); l = math.hypot(*d_); n = (-d_[1] / l, d_[0] / l); o = n[0] * r[0] + n[1] * r[1]; h = 34
        for p in parts:
            for s in (1, -1):
                q = clipped(p, s * n[0], s * n[1], s * o - h - gap)
                if len(q) > 2: keep.append(q)
        put(c, keep + pieces([((r[0], r[1]), (r[2], r[3]))], 2 * h, gap, 0))
    struck("ø", "o", lambda b: (b[0] - 10, -40, b[2] + 10, 560)); struck("Ø", "O", lambda b: (b[0] - 10, -40, b[2] + 10, 740)); struck("ł", "l", lambda b: (b[0] - 60, 300, b[0] + 156, 420)); struck("Ł", "L", lambda b: (b[0] - 70, 290, b[0] + 210, 420))
    p, adv = raw["d"]; b = Parts(p).bounds; put("đ", [q for q in p] + pieces([((b[2] - 210, 610), (b[2] - ts - gap - 5, 610))], 64, gap, 0) + pieces([((b[2] + gap, 610), (b[2] + 60, 610))], 64, gap, 0))
    p, adv = raw["D"]; b = Parts(p).bounds; put("Đ", p + pieces([((b[0] + tl + gap, m), (b[0] + 220, m))], 76, gap, 0) + pieces([((b[0] - 75, m), (b[0] - gap, m))], 76, gap, 0))
    def accent(name, big):
        t = 76; q = lambda *e, t=t: pieces([((a, b), (c, d)) for a, b, c, d in e], t, 14, .0)
        return {"acute": q((-55, 38, 65, 158)), "grave": q((55, 38, -65, 158)), "circumflex": q((-115, 40, 0, 135), (0, 135, 115, 40)), "caron": q((-115, 145, 0, 45), (0, 45, 115, 145)), "tilde": q((-150, 60, -60, 130), (-60, 130, 60, 60), (60, 60, 150, 130), t=62), "diaeresis": [hexagon(-88, 85, 96, 96), hexagon(88, 85, 96, 96)], "dot": [hexagon(0, 85, 104, 104)],
            "macron": q((-140, 85, 140, 85)), "breve": q((-125, 160, -70, 65), (-70, 65, 70, 65), (70, 65, 125, 160), t=64), "ring": q((-62, 26, -62, 150), (-62, 150, 62, 150), (62, 150, 62, 26), (62, 26, -62, 26), t=52), "double acute": q((-125, 38, -45, 158), (25, 38, 105, 158)),
            "cedilla": q((0, -40, 60, -100), (60, -100, -20, -170), t=62), "comma": [[(-45, -45), (50, -45), (50, -105), (-15, -200), (-65, -200), (-45, -120)]], "ogonek": q((10, -45, -30, -120), (-30, -120, 60, -165), t=62)}[name]
    for c in ACCENTED:
        base, mk = unicodedata.normalize("NFD", c); name = MARKS[mk]; big = base.isupper()
        if base not in raw: continue
        if c in "ķļņģŗĶĻŅĢŖţŢ": name = "comma"
        parts, adv = raw[base]; parts = list(parts)
        if base in "ij" and name not in ("ogonek", "cedilla", "comma"): parts = [q for q in parts if min(y for _, y in q) < 560]
        a, _, b, _ = Parts([q for q in parts if max(y for _, y in q) > (560 if big or base in "bdfhkl" else 300)]).bounds; x = (a + b) / 2; grow = 0
        if base in "dltL" and name == "caron": acc = Parts(own((0, 640, 0, 560), t=78)).moved((Parts(parts).bounds[2] if base != "L" else a + ts) + 75 - (60 if base in "lt" else 0)).parts; grow = 80 if base != "L" else 0
        else:
            if c == "ģ": name = "acute"
            if name == "ogonek": x = Parts(parts).bounds[2] - 60
            elif name in ("cedilla", "comma"): q = Parts(parts).bounds; x = (q[0] + q[2]) / 2
            y = 0 if name in ("ogonek", "cedilla", "comma") else (700 if big or base in "bdfhkl" else 640 if base == "t" else 520) + 30; acc = Parts(accent(name, big)).moved(x, y).parts
        out[c] = (leaning(parts + acc), adv + grow)
    p, adv = raw["i"]; out["ı"] = (leaning([q for q in p if min(y for _, y in q) < 560]), adv)
    space = 250
    for c, v in ((" ", space), ("\u00a0", space), ("\u202f", space * .6), ("\u2009", space * .6), ("\u2007", room), ("\u200b", 0)): out[c] = (Path(), v)
    for c, like in (("\u00ad", "-"), ("’", "'"), ("‘", "'"), ("“", '"'), ("”", '"'), ("∙", "·"), ("Ð", "Đ")): out[c] = out[like]
    return out

class Cut:
    """Symbols in pieces: bodies with cut corners, parted by thin even gaps."""
    def __init__(self, g): self.g = g; self.u = g.u; self.gap = .58
    def at(self, *pts): return [self.g.place(x, y) for x, y in pts]
    def lit(self, shape, on=True): (self.g.ink if on else self.g.dim).append(shape)
    def net(self, *lines, t=2.9, dim=(), ends=.5, tip=.32):
        """Lines "x,y x,y …"; pieces that meet share their gap, lit or not."""
        edges = []; flags = []
        for group, on in ((lines, True), (dim, False)):
            for l in group: q = self.at(*[tuple(map(float, a.split(","))) for a in l.split()]); edges += list(zip(q, q[1:])); flags += [on] * (len(q) - 1)
        for p, on in zip(pieces(edges, t * self.u, self.gap * self.u, ends, .56, tip), flags): self.lit(poly(p), on)
    def body(self, x0, y0, x1, y1, c=1.6, on=True, corners="1111"):
        """A box with cut corners: upper left, upper right, lower right, lower left."""
        a, b, d, e = [c * int(k) for k in corners]; p = [(x0 + a, y0), (x1 - b, y0), (x1, y0 + b), (x1, y1 - d), (x1 - d, y1), (x0 + e, y1), (x0, y1 - e), (x0, y0 + a)]; p = [q for i, q in enumerate(p) if q != p[i - 1]]
        s = poly(self.at(*p)); self.lit(s, on); return s
    def poly(self, *pts, on=True): s = poly(self.at(*pts)); self.lit(s, on); return s
    def eight(self, x, y, r, on=True): k = r * .4142; return self.poly((x - k, y - r), (x + k, y - r), (x + r, y - k), (x + r, y + k), (x + k, y + r), (x - k, y + r), (x - r, y + k), (x - r, y - k), on=on)
    def slit(self, *lines, wide=None):
        for l in lines: q = self.at(*[tuple(map(float, a.split(","))) for a in l.split()]); self.g.cut(self.g.stroked(self.g.path("M", *l_(l)[0], *[v for p in l_(l)[1:] for v in ("L", *p)]), (wide or self.gap) * self.u, None, "butt", "miter"))
    def room(self, shape, gap=None): self.g.cut(grownSharp(shape, (gap or self.gap * 1.6) * self.u))
def l_(l): return [tuple(map(float, a.split(","))) for a in l.split()]
def grownSharp(p, r): q = Path(p); q.stroke(2 * r, LineCap.BUTT_CAP, LineJoin.MITER_JOIN, 4); return plus(p, tidy(q))

BELL8 = ((9, 2.0), (15, 2.0), (19, 6), (19, 14.2), (21.4, 16.8), (21.4, 18.6), (2.6, 18.6), (2.6, 16.8), (5, 14.2), (5, 6))
def segmentSymbol(n):
    base, _, k = n.rpartition("-"); k = int(k) if k.isdigit() else None
    def f(g):
        S = Cut(g); net, body, slit = S.net, S.body, S.slit
        def slash(): p = poly(S.at((3.0, 5.0), (5.0, 3.0), (21.0, 19.0), (19.0, 21.0))); g.cut(grownSharp(p, 1.0 * g.u)); S.lit(p)
        def fan(i): parts = [None, "6.9,14.4 10.2,11.1 13.8,11.1 17.1,14.4", "2.9,10.4 8.2,5.1 15.8,5.1 21.1,10.4"]; net(*[p for w, p in enumerate(parts) if p and i > w], dim=[p for w, p in enumerate(parts) if p and i <= w]); S.poly((10.9, 15.4), (13.1, 15.4), (14.5, 16.8), (14.5, 18.2), (12, 20.7), (9.5, 18.2), (9.5, 16.8), on=i > 0)
        def bell(): S.poly(*BELL8); slit("4,14.5 20,14.5", "9.55,1 9.55,14.5", "14.45,1 14.45,14.5"); S.poly((8.4, 19.7), (15.6, 19.7), (13.6, 22.4), (10.4, 22.4))
        def cone(): S.poly((1.5, 8.2), (5.0, 8.2), (5.0, 15.8), (1.5, 15.8)); S.poly((5.6, 7.9), (9.6, 3.6), (11.0, 3.6), (11.0, 20.4), (9.6, 20.4), (5.6, 16.1))
        def cloud(x=0, y=0, k=1.0): q = lambda *p: [(12 + (a - 12) * k + x, 12 + (b - 12) * k + y) for a, b in p]; return poly(S.at(*q((9.6, 4.2), (14.4, 4.2), (18.2, 8.0), (18.6, 10.2), (20.4, 10.2), (22.8, 12.6), (22.8, 17.2), (20.4, 19.6), (4.2, 19.6), (1.2, 16.6), (1.2, 12.6), (4.0, 9.8), (5.8, 9.4), (5.8, 8.0))))
        def rays(x, y, r0, r1, t, steps=range(8)):
            for i in steps: a = math.radians(45 * i); net("%f,%f %f,%f" % (x + r0 * math.cos(a), y + r0 * math.sin(a), x + r1 * math.cos(a), y + r1 * math.sin(a)), t=t, ends=0)
        if base == "wifi" and k is not None: fan(min(k, 3))
        elif n == "wifi-off": fan(3); slash()
        elif base == "mobile":
            for i in range(4): x = 1.5 + i * 5.65; body(x, 20.8 - (5.6 + 4.0 * i), x + 4.05, 20.8, 1.0, k > i)
        elif base in ("battery", "charging") and k is not None or n == "battery-none":
            # five uprights of two halves: ten steps
            v = k or 0; w = 3.36
            for i in range(5):
                x = 1.0 + i * (w + .62); a, b = ("1000", "0001") if i == 0 else ("0100", "0010") if i == 4 else ("0000", "0000")
                body(x, 5.0, x + w, 11.7, 1.9, v >= 2 * i + 2, a); body(x, 12.3, x + w, 19.0, 1.9, v >= 2 * i + 1, b)
            body(21.1, 9.2, 23.0, 14.8, 1.0, v >= 10, "0110")
            if base == "charging": b = poly(S.at((13.0, 1.6), (5.8, 13.4), (10.0, 13.4), (8.4, 22.4), (15.8, 10.4), (11.4, 10.4))); S.room(b, .95); S.lit(b)
            if n == "battery-none": g.cut(joined([poly(S.at((6.4, 8.6), (7.8, 7.2), (15.0, 15.4), (13.6, 16.8))), poly(S.at((13.6, 7.2), (15.0, 8.6), (7.8, 16.8), (6.4, 15.4)))]))
        elif base == "volume":
            cone()
            if k == 0: net("14.6,8.6 18,12 21.4,15.4", "21.4,8.6 18,12 14.6,15.4", t=2.6)
            for i in range(3 if k else 0): h = (3.3, 5.8, 8.4)[i]; x = 12.5 + i * 3.6; body(x, 12 - h, x + 2.75, 12 + h, .9, k > i)
        elif n.startswith("bluetooth"):
            S.lit(g.stroked(g.path("M", 6.6, 6.9, "L", 17.0, 16.7, "L", 12, 21.0, "L", 12, 3.0, "L", 17.0, 7.3, "L", 6.6, 17.1), 2.5 * g.u, None, "butt", "miter")); slit("14.4,7.3 20,7.3", "14.4,16.7 20,16.7", "10.45,4 10.45,20")
            if n.endswith("on"): [S.poly((x - 1.9, 12), (x, 10.1), (x + 1.9, 12), (x, 13.9)) for x in (3.6, 20.4)]
            if n.endswith("off"): slash()
        elif n.startswith("bell"):
            bell()
            if n.endswith("on"): b = S.eight(18.9, 5.3, 3.7); g.ink.pop(); S.room(b, 1.0); S.lit(b)
            if n.endswith("off"): slash()
        elif n in ("up", "down", "left", "right"): net({"up": "4.6,15.8 12,8.4 19.4,15.8", "down": "4.6,8.2 12,15.6 19.4,8.2", "left": "15.8,4.6 8.4,12 15.8,19.4", "right": "8.2,4.6 15.6,12 8.2,19.4"}[n], t=3.5)
        elif n.startswith("wired"):
            body(1.6, 2.8, 22.4, 21.2, 2.4); g.cut(poly(S.at((5.6, 17.6), (5.6, 10.2), (8.6, 10.2), (8.6, 7.0), (15.4, 7.0), (15.4, 10.2), (18.4, 10.2), (18.4, 17.6)))); slit("1,14 6,14", "18,14 23,14", "12,2 12,8", "12,17 12,22"); [body(x, 13.0, x + 1.7, 17.0 + .6, .4) for x in (7.4, 9.9, 12.4, 14.9)]
            if n.endswith("off"): slash()
        elif n == "hotspot":
            S.eight(12, 12, 2.6); net("7.4,7.2 5.9,9.6 5.9,14.4 7.4,16.8", "16.6,7.2 18.1,9.6 18.1,14.4 16.6,16.8", "4.4,3.6 2.2,7.6 2.2,16.4 4.4,20.4", "19.6,3.6 21.8,7.6 21.8,16.4 19.6,20.4", t=2.3, ends=.2)
        elif n == "flight": S.poly((11, 1.6), (13, 1.6), (14.4, 3.6), (14.4, 8.4), (22.4, 13.2), (22.4, 16.4), (14.4, 14.4), (14.4, 18.2), (17.2, 20.2), (17.2, 22.4), (6.8, 22.4), (6.8, 20.2), (9.6, 18.2), (9.6, 14.4), (1.6, 16.4), (1.6, 13.2), (9.6, 8.4), (9.6, 3.6)); slit("9.3,7 9.3,16", "14.7,7 14.7,16", "8,18.0 16,18.0")
        elif n == "vpn": net("3.0,8.0 3.0,16.0", "3.0,8.0 10.2,8.0 10.2,12 10.2,16.0 3.0,16.0", "10.2,12 16.4,12 21.2,12 21.2,16.4", "16.4,12 16.4,15.6", t=2.8)
        elif n.startswith("mic"):
            body(8.0, 1.4, 16.0, 13.8, 2.2); slit("7,5.4 17,5.4", "7,9.6 17,9.6"); net("4.4,10.4 4.4,14.2 7.8,17.6 12,17.6 16.2,17.6 19.6,14.2 19.6,10.4", "12,17.6 12,22", t=2.3, ends=.2)
            if n.endswith("off"): slash()
        elif n == "headphones": net("3.6,12.8 3.6,9.4 8.4,4.4 15.6,4.4 20.4,9.4 20.4,12.8", t=2.8, ends=0); [body(x, 13.4, x + 5.4, 22.0, 1.6, True, c) for x, c in ((2.2, "0101"), (16.4, "1010"))]
        elif n == "clipboard": body(3.6, 3.6, 20.4, 22.6, 2.2); c = body(7.6, 1.4, 16.4, 6.4, 1.2); g.ink.pop(); S.room(c); S.lit(c); slit("3,11.4 21,11.4", "3,16.9 21,16.9"); g.cut(joined([rect(*S.at((8, 14.9))[0], *S.at((16, 13.4))[0]), rect(*S.at((8, 20.3))[0], *S.at((13.6, 18.8))[0])]))
        elif n in ("sun", "brightness"):
            S.eight(12, 12, 5.0)
            if n == "sun": slit("12,6 12,18", "6,12 18,12")
            else: a = g.ink.pop(); half = rect(*S.at((12.3, 24))[0], *S.at((24, 0))[0]); S.lit(minus(a, rect(*S.at((11.7, 24))[0], *S.at((24, 0))[0]))); S.lit(within(a, half), False)
            rays(12, 12, 6.9, 10.6 if n == "sun" else 9.6, 2.5)
        elif n in ("night", "moon", "sleep"): a = S.eight(11.6, 12.4, 10.2); b = poly(S.at(*[(15.6 + 8.6 * x, 8.4 + 8.6 * y) for x, y in ((-.4142, -1), (.4142, -1), (1, -.4142), (1, .4142), (.4142, 1), (-.4142, 1), (-1, .4142), (-1, -.4142))])); g.ink.pop(); S.lit(minus(a, b)); slit("0,24 12,12")
        elif n == "drive": body(5.0, 8.4, 19.0, 22.6, 2.0); slit("4,15.5 20,15.5"); body(7.2, 1.4, 16.8, 7.8, 1.0); g.cut(joined([rect(*S.at((9.3, 5.6))[0], *S.at((11.1, 3.6))[0]), rect(*S.at((12.9, 5.6))[0], *S.at((14.7, 3.6))[0])]))
        elif n == "note": net("8.8,18.0 8.8,4.6 19.6,4.6 19.6,16.0", t=2.9, ends=0); S.poly((4.2, 15.4), (7.0, 15.4), (7.0, 18.6), (10.2, 18.6), (10.2, 20.2), (8.2, 22.2), (4.2, 22.2), (2.4, 20.4), (2.4, 17.2)); S.poly((15.0, 13.4), (17.8, 13.4), (17.8, 16.6), (21.0, 16.6), (21.0, 18.2), (19.0, 20.2), (15.0, 20.2), (13.2, 18.4), (13.2, 15.2))
        elif n == "play": S.poly((4.8, 2.0), (6.8, 2.0), (21.8, 11.0), (21.8, 13.0), (6.8, 22.0), (4.8, 22.0)); slit("10.2,0 10.2,24", "15.8,0 15.8,24")
        elif n == "pause": [body(x, y, x + 5.8, y + 8.3, 1.6, True, c) for x in (4.6, 13.6) for y, c in ((3.4, "1100"), (12.3, "0011"))]
        elif n == "phone": body(5.0, 1.4, 19.0, 22.6, 2.2); slit("4,5.0 20,5.0", "4,18.6 20,18.6"); g.cut(rect(*S.at((10, 21.2))[0], *S.at((14, 20.0))[0]))
        elif n == "printer": body(6.2, 1.6, 17.8, 6.8, 1.2, True, "1100"); body(1.6, 7.4, 22.4, 18.6, 2.0); p = body(6.2, 13.6, 17.8, 22.4, 1.2, True, "0011"); g.ink.pop(); S.room(p, .9); S.lit(p); slit("6,18.0 18,18.0"); g.cut(rect(*S.at((17.4, 11.6))[0], *S.at((19.6, 10.0))[0]))
        elif n == "update": S.eight(12, 12, 10.6); g.cut(joined([poly(S.at((10.7, 5.4), (13.3, 5.4), (13.3, 11.8), (17.6, 11.8), (12, 18.2), (6.4, 11.8), (10.7, 11.8)))]))
        elif n == "info": S.eight(12, 12, 10.6); g.cut(joined([rect(*S.at((10.6, 18.0))[0], *S.at((13.4, 10.4))[0]), rect(*S.at((10.6, 8.4))[0], *S.at((13.4, 5.8))[0])]))
        elif n == "keyboard": body(1.2, 4.6, 22.8, 19.4, 2.2); g.cut(joined([rect(*S.at((x, 11.2))[0], *S.at((x + 2.3, 8.4))[0]) for x in (4.2, 8.63, 13.07, 17.5)] + [rect(*S.at((7.4, 16.2))[0], *S.at((16.6, 14.0))[0])]))
        elif n == "camera": body(1.4, 5.2, 15.4, 18.8, 2.2); slit("8.4,4 8.4,20"); S.poly((16.0, 9.6), (20.8, 5.6), (22.8, 5.6), (22.8, 18.4), (20.8, 18.4), (16.0, 14.4))
        elif n == "lock": body(3.8, 10.4, 20.2, 22.4, 2.0); slit("12,9 12,14", "12,18.8 12,24"); g.cut(poly(S.at((10.6, 14.0), (13.4, 14.0), (13.4, 19.0), (10.6, 19.0)))); net("7.6,8.4 7.6,5.6 9.8,3.2 14.2,3.2 16.4,5.6 16.4,8.4", t=2.8)
        elif n == "touchpad": body(1.6, 3.6, 22.4, 20.4, 2.2); slit("1,14.6 23,14.6", "12,14.6 12,21", wide=1.0)
        elif n == "shield": S.poly((11.2, 1.4), (12.8, 1.4), (20.8, 4.6), (20.8, 13.8), (12.8, 22.6), (11.2, 22.6), (3.2, 13.8), (3.2, 4.6)); slit("7.4,11.4 11.0,15.0 17.0,8.2", wide=2.3)
        elif n == "power": net("7.0,5.2 3.4,8.8 3.4,16.2 7.6,20.6 16.4,20.6 20.6,16.2 20.6,8.8 17.0,5.2", t=3.0, ends=.2); net("12,3.0 12,10.4", t=3.0)
        elif n == "restart": net("14.0,4.4 7.6,4.4 3.4,8.6 3.4,16.4 7.6,20.6 16.4,20.6 20.6,16.4 20.6,10.4", t=3.0, ends=.2); S.poly((14.4, .4), (15.4, .4), (20.0, 4.0), (20.0, 4.8), (15.4, 8.4), (14.4, 8.4))
        elif n == "leave": body(2.2, 2.0, 13.4, 22.0, 2.0); a = poly(S.at((8.0, 10.5), (15.8, 10.5), (15.8, 6.2), (22.4, 12), (15.8, 17.8), (15.8, 13.5), (8.0, 13.5))); S.room(a, .95); S.lit(a)
        elif n == "user": S.eight(12, 6.8, 5.3); S.poly((7.0, 13.4), (17.0, 13.4), (21.8, 18.0), (21.8, 22.4), (2.2, 22.4), (2.2, 18.0)); slit("12,12 12,24")
        elif n == "hibernate":
            for i in range(6): c, s = math.cos(math.radians(60 * i + 30)), math.sin(math.radians(60 * i + 30)); q = lambda r, o: "%.2f,%.2f" % (12 + r * c - o * s, 12 + r * s + o * c); net(q(1.2, 0) + " " + q(5.4, 0), t=2.2); net(q(9.6, 3.6) + " " + q(6.8, 0) + " " + q(9.6, -3.6), t=2.2)
        elif n == "warning": S.poly((11.0, 1.6), (13.0, 1.6), (23.2, 19.8), (22.2, 21.6), (1.8, 21.6), (.8, 19.8)); g.cut(joined([rect(*S.at((10.7, 14.4))[0], *S.at((13.3, 8.2))[0]), rect(*S.at((10.7, 18.6))[0], *S.at((13.3, 16.2))[0])]))
        elif n == "cloud": S.lit(cloud()); slit("0,14.9 24,14.9", "9.6,3 9.6,14.9")
        elif n == "sun-cloud": S.eight(8.6, 8.6, 3.7); rays(8.6, 8.6, 5.4, 7.6, 1.9); c = cloud(2.2, 3.4, .78); S.room(c, 1.0); S.lit(c); slit("4,17.7 24,17.7")
        elif n in ("rain", "snow", "storm"):
            S.lit(cloud(0, -3.4, .92))
            if n == "storm": b = poly(S.at((13.6, 9.6), (7.2, 17.6), (11.2, 17.6), (9.4, 23.4), (16.8, 15.0), (12.6, 15.0))); S.room(b, .95); S.lit(b)
            elif n == "rain": slit("0,11.2 24,11.2"); [net("%s,18.6 %s,21.4" % (x + .5, x - .9), t=2.2) for x in (6.6, 12.0, 17.4)]
            else: slit("0,11.2 24,11.2"); [S.poly((x - 1.9, y), (x, y - 1.9), (x + 1.9, y), (x, y + 1.9)) for x, y in ((6.6, 19.2), (12, 21.0), (17.4, 19.2))]
        elif n == "fog": [net("%s,%s %s,%s" % (a, y, b, y), t=3.0) for a, b, y in ((6.6, 12.2, 4.6), (15.9, 19.2, 4.6), (3.0, 14.4, 9.5), (9.6, 21.0, 14.4), (5.0, 8.4, 19.3), (12.1, 17.4, 19.3))]
        elif n == "calendar":
            body(2.4, 3.8, 21.6, 22.2, 2.2); slit("1,9.4 23,9.4", wide=.9); [g.cut(rect(*S.at((x - 1.95, 6.6))[0], *S.at((x + 1.95, 0))[0])) for x in (7.6, 16.4)]; [body(x - 1.2, 1.2, x + 1.2, 5.8, .6) for x in (7.6, 16.4)]
            g.cut(joined([rect(*S.at((x, y + 2.3))[0], *S.at((x + 2.4, y))[0]) for x, y in ((5.8, 12.0), (10.8, 12.0), (15.8, 12.0), (5.8, 16.7), (10.8, 16.7))]))
        elif n == "search": net("6.8,3.0 13.6,3.0 17.4,6.8 17.4,13.6 13.6,17.4 6.8,17.4 3.0,13.6 3.0,6.8 6.8,3.0", t=2.9); net("17.3,17.3 20.7,20.7", t=3.6)
        elif n == "settings": S.eight(12, 12, 7.9); [S.poly(*[(12 + r * math.cos(math.radians(45 * i + a)), 12 + r * math.sin(math.radians(45 * i + a))) for r, a in ((8.3, -17), (11.0, -11), (11.0, 11), (8.3, 17))]) for i in range(8)]; g.cut(poly(S.at(*[(12 + 3.7 * x, 12 + 3.7 * y) for x, y in ((-.4142, -1), (.4142, -1), (1, -.4142), (1, .4142), (.4142, 1), (-.4142, 1), (-1, .4142), (-1, -.4142))])))
        elif n == "mail": body(1.4, 4.0, 22.6, 20.0, 2.2); slit("1.4,4.6 12,13.6 22.6,4.6", wide=1.1)
        else: raise KeyError(n)
    return f

def leanSymbol(shape, style, name):
    """Symbols lean as the letters do, a little less."""
    if not name.startswith("sym:"): return shape
    k = math.tan(math.radians(4)); return turned(shape, .965, 0, k * .965, .965, 500 * .035 - k * MIDDLE * .965, MIDDLE * .035)

segment = Style(id="segment", name="Segment", X=520, stem=104, make=segmentAlphabet, symbols={n: segmentSymbol(n) for n in NAMES}, after=leanSymbol,
    look=Look(upper="#c8ffdf", lower="#1ff08c", glow=.55, bevel=.85, rim=.7, shade=.5, shine=.35, back=.3, shadow=.5, shadowColour="#00301c", faint=.20, onLight=("#0f8a63", "#033a2b"), light={"glow": 0, "shadowColour": None}))


# ------------------------------------------------ Mono: every letter as wide as the next, one corner cut in each

def way(points, closed=False):
    """A line through points (x, y, turn): 0 a sharp corner, more a round one of
    that radius, less a corner cut off by that length."""
    n = len(points); ops = []; at = lambda p, q, r: (lambda l: (p[0] + (q[0] - p[0]) / l * r, p[1] + (q[1] - p[1]) / l * r))(math.hypot(q[0] - p[0], q[1] - p[1]) or 1)
    for i, p in enumerate(points):
        r = p[2] if len(p) > 2 else 0
        if not closed and i in (0, n - 1) or not r: ops += ["L" if ops else "M", p[0], p[1]]; continue
        a, b = points[i - 1], points[(i + 1) % n]; far = lambda q: math.hypot(q[0] - p[0], q[1] - p[1]) * (.5 if len(q) > 2 and q[2] else 1)
        m = min(abs(r), far(a), far(b)); u, v = at(p, a, m), at(p, b, m); ops += ["L" if ops else "M", *u]
        if r < 0: ops += ["L", *v]
        else: k = .6; ops += ["C", u[0] + (p[0] - u[0]) * k, u[1] + (p[1] - u[1]) * k, v[0] + (p[0] - v[0]) * k, v[1] + (p[1] - v[1]) * k, *v]
    return ops + (["Z"] if closed else [])

R, K = 165, -150                                           # the round corners, and the cut one
def monoLetters():
    C, T, B, X, S, W = 700, 648, 52, 552, 500, 328; A, D = 745, -195; out = {}; m = 352
    def keep(chars, *lines, sides="ss", more=None, clip=None, **k):
        def f(g):
            for l in lines:
                ring = l[0] == "ring"; pts = l[1:] if ring else l; s = g.stroked(g.path(*way(list(pts), ring)), k.get("wide"), k.get("high"))
                if clip: s = within(s, rect(*clip))
                g.ink.append(s)
            if more: more(g)
            return sides
        for c in chars: out[c] = f
    up = lambda x, a, b: ((x, a), (x, b))
    zero = ("ring", (0, T, R), (W, T, K), (W, B, R), (0, B, R))
    keep("0", zero, more=lambda g: g.ink.append(within(g.stroked(g.path("M", 10, 90, "L", W - 10, C - 90), 78), rect(30, 60, W - 30, C - 60)))); keep("O", zero)
    keep("1", up(190, 0, C), ((-6, B), (W + 26, B)), more=lambda g: g.ink.append(within(g.stroked(g.path("M", 200, C - 30, "L", -40, C - 178), 100), rect(4, 0, 190, C))))
    keep("2", ((0, 500), (0, T, R), (W, T, K), (W, 415, 90), (-14, 20)), clip=(-59, 0, W + 60, C), more=lambda g: g.line("M", -59, B, "L", W + 56, B))
    keep("3", ((0, 520), (0, T, R), (W - 12, T, K), (W - 12, m, 100), (110, m)), ((110, m), (W, m, 110), (W, B, R), (0, B, R), (0, 180)))
    keep("4", up(238, 0, C), ((262, C + 40), (-18, 178), (W + 50, 178)), clip=(-64, 0, W + 50, C))
    keep("5", ((W + 20, T), (16, T), (16, 408), (W, 408, K), (W, B, R), (0, B, R), (0, 168)))
    keep("6", ((W, 520), (W, T, K), (0, T, R), (0, B, R), (W, B, R), (W, 408, 130), (0, 408)))
    keep("9", ((W, 292), (0, 292, 130), (0, T, R), (W, T, K), (W, B, R), (0, B, R), (0, 180)))
    keep("7", ((-46, T), (W, T), (84, -30)), clip=(-46, 0, W + 46, C))
    keep("8", ("ring", (14, T, 120), (W - 14, T, -112), (W - 14, m, 100), (14, m, 100)), ("ring", (0, m, 120), (W, m, 120), (W, B, R), (0, B, R)))
    keep("B", up(0, 0, C), ((0, T), (W - 24, T, -112), (W - 24, m, 100), (0, m)), ((0, m), (W, m, 120), (W, B, R), (0, B)))
    keep("C", ((W, 500), (W, T, K), (0, T, R), (0, B, R), (W, B, R), (W, 200)), sides="oo"); keep("D", ("ring", (0, T), (W, T, -165), (W, B, 190), (0, B)))
    keep("E", up(0, 0, C), ((0, T), (W, T)), ((0, m), (W - 40, m)), ((0, B), (W, B))); keep("F", up(0, 0, C), ((0, T), (W, T)), ((0, m - 14), (W - 40, m - 14)))
    keep("G", ((W, 500), (W, T, K), (0, T, R), (0, B, R), (W, B, R), (W, 335), (165, 335))); keep("H", up(0, 0, C), up(W, 0, C), ((0, m), (W, m))); keep("I", up(165, 0, C), ((0, T), (W, T)), ((0, B), (W, B)))
    keep("J", ((W - 10, C), (W - 10, B, R), (-20, B, R), (-20, 190))); keep("L", up(0, 0, C), ((0, B), (W + 10, B))); keep("P", up(0, 0, C), ((0, T), (W, T, K), (W, 285, 150), (0, 285)))
    keep("Q", zero, more=lambda g: g.line("M", 190, 200, "L", W + 50, -40, wide=92)); keep("R", up(0, 0, C), ((0, T), (W, T, K), (W, 300, 150), (0, 300)), more=lambda g: g.slope((130, 300), (W + 10, 0), high=300))
    keep("S", ((W, 520), (W, T, K), (0, T, R), (0, m, 130), (W, m, 130), (W, B, R), (0, B, R), (0, 180))); keep("T", up(180, 0, C), ((-20, T), (380, T))); keep("U", ((0, C), (0, B, R), (W, B, R), (W, C)))
    keep("a", ((14, S), (W, S, K), (W, 0)), ((W, 300), (0, 300, 120), (0, B, 120), (W, B))); keep("b", up(0, 0, A), ((0, S), (W, S, K), (W, B, R), (0, B)))
    keep("c", ((W, 395), (W, S, K), (0, S, R), (0, B, R), (W, B, R), (W, 157)), sides="oo"); keep("d", up(W, 0, A), ((W, S), (0, S, R), (0, B, R), (W, B)))
    keep("e", ((0, 276), (W, 276), (W, S, K), (0, S, R), (0, B, R), (W - 6, B))); keep("f", ((W + 30, A - 52), (130, A - 52, R), (130, 0)), ((-10, S), (W + 14, S)))
    keep("g", ((W, X), (W, D + 52, R), (14, D + 52)), ((W, S), (0, S, R), (0, B, R), (W, B))); keep("h", up(0, 0, A), ((0, S), (W, S, K), (W, 0)))
    dot = lambda x: (lambda g: None if "dotAt" in g.__dict__ else g.fill("M", x - 66, 636, "L", x - 66, 768, "L", x + 24, 768, "L", x + 66, 726, "L", x + 66, 636, "Z"))
    keep("i", ((14, S), (184, S), (184, 0)), ((-6, B), (W + 26, B)), more=dot(184)); keep("l", ((14, A - 52), (184, A - 52), (184, 0)), ((-6, B), (W + 26, B))); keep("j", ((40, S), (240, S), (240, D + 52, R), (0, D + 52)), more=dot(240))
    keep("k", up(0, 0, A), more=lambda g: (g.slope((W + 4, X), (30, 210), high=X), g.slope((104, 296), (W + 14, 0), high=X)))
    keep("m", up(-30, 0, X), up(165, 0, S), ((-30, S), (W + 30, S, -104), (W + 30, 0)), wide=92, high=100); keep("n", up(0, 0, X), ((0, S), (W, S, K), (W, 0))); keep("o", ("ring", (0, S, R), (W, S, K), (W, B, R), (0, B, R)))
    keep("p", up(0, D, X), ((0, S), (W, S, K), (W, B, R), (0, B))); keep("q", up(W, D, X), ((W, S), (0, S, R), (0, B, R), (W, B))); keep("r", ((-20, S), (96, S), (96, 0)), ((-20, B), (226, B)), ((96, S), (W + 20, S, K), (W + 20, 392)))
    keep("s", ((W - 4, S), (0, S, 112), (0, 276, 112), (W, 276, 112), (W, B, 112), (4, B))); keep("t", ((120, 700), (120, B, R), (W + 14, B)), ((-20, S), (W + 4, S))); keep("u", ((0, X), (0, B, R), (W, B)), up(W, 0, X))
    keep("y", ((0, X), (0, B, R), (W, B)), ((W, X), (W, D + 52, R), (14, D + 52))); keep("z", ((-30, S), (W + 30, S)), ((-30, B), (W + 30, B)), more=lambda g: g.slope((W + 4, X), (-4, 0), high=X))
    from letters import capital, small, sign
    def lent(c, f, wide, stem=116):                        # slanting letters, made as wide as the rest
        def draw_(g): g.p = g.p.but(wide=wide); g.wide = stem; f(g, c)
        out[c] = draw_
    for c, w, s in (("A", .80, 116), ("K", .86, 116), ("M", .64, 104), ("N", .70, 112), ("V", .84, 116), ("W", .585, 94), ("X", .88, 116), ("Y", .88, 116), ("Z", .86, 116)): lent(c, capital, w, s)
    out["@"] = lambda g: (setattr(g, "wide", 74), setattr(g, "high", 74), g.line(*way([(200, 180), (100, 180, 60), (100, 470, 60), (235, 470), (235, 180), (355, 180), (355, 653, 140), (-28, 653, 140), (-28, -20, 140), (330, -20)])), "oo")[-1]
    for c, w in (("%", .80), ("&", .80)): lent(c, sign, w, 100)
    for c, w, s in (("v", 1.06, 116), ("w", .76, 92), ("x", 1.06, 116)): lent(c, small, w, s)
    return out

ONE = 592
def monospaced(style):
    from letters import alphabet, box
    raw = alphabet(style); out = {}; narrow = {c: 400 for c in ".,:;'’‘!|·∙()[]"}; narrow.update({" ": 420, "\u00a0": 420, "\u202f": 250, "\u2009": 250, "\u200b": 0, "\u2007": ONE, "—": 760})
    middle = lambda s: (lambda b: (b[0] + b[2]) / 2)(within(s, rect(-900, 60, 2400, 430)).bounds)
    for c, (s, adv) in raw.items():
        w = narrow.get(c, ONE)
        if not len(list(s.segments)): out[c] = (s, w); continue
        a, _, b, _ = box(s); dx = (w - (b - a)) / 2 - a; base = unicodedata.normalize("NFD", c)[0]
        if c in "æœÆŒ—": out[c] = (s, adv); continue
        if base != c and base in raw: q, _ = raw[base]; e, _, f, _ = box(q); dx = (ONE - (f - e)) / 2 - e + middle(q) - middle(s)
        out[c] = (turned(s, 1, 0, 0, 1, dx, 0), w)
    return out

import symbols as common
class Notched(Shapes):
    """The common parts with crisp corners, the upper right one of every body cut off."""
    def box(self, x0, y0, x1, y1, r):
        s = super().box(x0, y0, x1, y1, min(r * .55, 1.8)); w = min(x1 - x0, y1 - y0)
        if w < 7.5: return s
        k = min(5.0, w * .42); return minus(s, poly(self.at((x1 - k, y0 - 1), (x1 + 1, y0 - 1), (x1 + 1, y0 + k), (x1, y0 + k), (x1 - k, y0))))
    def disc(self, x, y, r):
        s = super().disc(x, y, r)
        if r < 6: return s
        e = r + 1; k = r * 1.06; return minus(s, poly(self.at((x + e, y - e), (x + e, y + e - k), (x - e + k, y - e))))

def borrowed(kind, more=None, own=None):
    """The common symbols, built with another set of parts."""
    def one(n):
        def f(g):
            if own and n in own: own[n](g); return
            keep = common.Shapes; g.p = g.p.but(symbols={}); common.Shapes = kind
            try: common.draw(g, n)
            finally: common.Shapes = keep
            if more: more(g, n)
        return f
    return {n: one(n) for n in NAMES}
def rune(wide, dots):
    """Bluetooth, its points cut level."""
    def f(n):
        def draw_(g):
            u = g.u; s = g.stroked(g.path("M", 6.4, 6.7, "L", 17.2, 16.8, "L", 12, 21.2, "L", 12, 2.8, "L", 17.2, 7.2, "L", 6.4, 17.3), wide * u, None, "butt", "miter")
            g.add(within(s, rect(4 * u, g.place(0, 22.4)[1], 19.6 * u, g.place(0, 1.6)[1])))
            if n.endswith("on"): g.add(joined([dots(g, x) for x in (3.2, 20.8)]))
            if n.endswith("off"): Shapes(g).slash()
        return draw_
    return {n: f(n) for n in ("bluetooth", "bluetooth-on", "bluetooth-off")}
def gear(g):
    """A wheel with eight square teeth."""
    u = g.u; teeth = [poly([g.place(12 + r * math.cos(a) - q * math.sin(a), 12 + r * math.sin(a) + q * math.cos(a)) for r, q in ((6, -1.9), (10.9, -1.55), (10.9, 1.55), (6, 1.9))]) for a in [math.pi / 4 * i for i in range(8)]]
    g.add(minus(joined([oval(*g.place(12, 12), 8.2 * u)] + teeth), oval(*g.place(12, 12), 3.6 * u)))
def monoChops(g, n):
    """The shapes that are not boxes lose one corner too."""
    at = lambda *p: poly([g.place(*q) for q in p]); base = n.split("-")[0]
    if base == "wifi" and n != "wifi-off": g.cut(at((20.4, 2), (24, 2), (24, 13), (20.4, 13)))
    if n == "bell": g.cut(at((13.6, 1), (21, 1), (21, 8.4)))
    if n == "shield": g.cut(at((15.6, 1), (22, 1), (22, 8.0), (20.9, 8.0)))

INK = {"blue": ("#7dbdff", "#3684f2"), "violet": ("#d095ff", "#9550ea"), "green": ("#aee575", "#5cb535"), "orange": ("#ffb06b", "#f47a24"), "yellow": ("#ffdc7a", "#eba41c"), "red": ("#ff8792", "#ea3c50"), "cyan": ("#6fe9ea", "#17a9ba"), "grey": ("#d5dcec", "#8b9abb")}
CODE_INK = {"blue": "wifi mobile hotspot flight update cloud rain snow fog hibernate", "violet": "bluetooth clipboard night moon sleep keyboard user", "green": "battery charging phone shield drive", "orange": "volume headphones brightness note leave", "yellow": "bell sun lock storm", "red": "mic power warning camera calendar", "cyan": "wired vpn play pause search info mail printer restart", "grey": "up down left right settings touchpad"}
inked = lambda pairs: {n: pairs[c] for c, names in CODE_INK.items() for n in names.split()}
mono = Style(id="mono", name="Mono", X=552, A=745, stem=118, bar=104, cap="butt", join="miter", turn=("rrect", 150), dot="square", dotSize=1.24, over=0, letters=monoLetters(), make=monospaced,
    symbolPen=106, symbolCap="butt", symbolJoin="miter", soft=.35, gap=1.35, symbols=borrowed(Notched, monoChops, {"settings": gear, "volume-0": lambda g: loud("volume-0")(g), **rune(2.5, lambda g, x: poly([g.place(x + a, 12 + b) for a, b in ((-1.7, -1.7), (.6, -1.7), (1.7, -.6), (1.7, 1.7), (-1.7, 1.7))]))}),
    look=Look(upper="#ffffff", lower="#bcc8e2", many=inked(INK), bevel=.85, rim=.7, shade=.5, shine=.2, back=.2, shadow=.5, faint=.30, onLight=("#46506a", "#171c2b")))


# ------------------------------------------------ Slice: heavy leaning letters, cut by two level gaps that run through a whole word

CUTS = ((168, 208), (504, 544))
def sliced(shape, cuts=CUTS, far=0):
    edges = [-900] + [v for c in cuts for v in c] + [2000]; out = []
    for i in range(0, len(edges), 2):
        s = within(shape, rect(-900, edges[i], 2400, edges[i + 1]))
        if len(list(s.segments)): out.append(turned(s, 1, 0, 0, 1, far * (i // 2 - 1), 0))
    q = Path(); [s.draw(q.getPen()) for s in out]; return q
def sliceLetters():
    def a(g): g.slope((0, 0), (300, 700 + 60), (600, 0)); g.line("M", 110, 286, "L", 490, 286); return "dd"
    def four(g): W = 482; x = W * .72; g.stem(x, 0, 700, head="", foot=""); s = g.stroked(g.path("M", x + 20, 740, "L", -20, 275, "L", W * 1.06, 275), None, None, "butt", "miter"); g.ink.append(within(s, rect(-200, 0, W * 1.06, 700)))
    def hook(s): return lambda g: (g.line("M", 0, 1.02 * g.C, "L", s * 130, 1.02 * g.C, "L", s * 130, -.12 * g.C, "L", 0, -.12 * g.C, wide=110, high=96), "ss")[-1]
    return {"A": a, "4": four, "[": hook(-1), "]": hook(1)}
WHOLE = set(".,:;-\u00ad–—_'’‘\"“”„·•∙+=°*!%&@#()[]<>|")
# Where each symbol is cut (in squares, downwards); the others at the height of the letters' cuts.
SYMCUTS = {"up": (11.8,), "down": (12.2,), "sun": (10.1, 13.9), "brightness": (10.1, 13.9), "wired": (12.0,), "keyboard": (12.2,), "calendar": (15.6,), "clipboard": (9.3,), "info": (10.0, 18.9), "update": (5.0, 19.0), "warning": (7.2, 15.6), "shield": (6.4, 17.4),
    "lock": (13.8, 18.0), "mic": (5.5, 9.7), "headphones": (17.5,), "drive": (12.6, 17.2), "search": (7.6, 12.8), "power": (9.4, 16.4), "sun-cloud": (16.0,), "rain": (6.0, 9.9), "snow": (6.0, 9.9), "storm": (6.0, 9.9), "touchpad": (8.4,), "printer": (11.0,), "fog": (), "note": (6.9, 12.0), "bluetooth": (12.0,), "charging": (15.3,)}
WHOLE_LAST = {"bell-on", "storm", "bluetooth-on"}             # a badge, a bolt or the line across stays in one piece
def cutLevel(g, n):
    cuts = SYMCUTS.get(n, SYMCUTS.get(n.split("-")[0], (7.85, 15.85))); last = g.ink.pop() if n.endswith("-off") or n in WHOLE_LAST or n.startswith("charging") else None
    if cuts: g.cut(joined([poly([g.place(-9, c - .5), g.place(33, c - .5), g.place(33, c + .5), g.place(-9, c + .5)]) for c in cuts]))
    if last: g.ink.append(last)
def swept(n):
    """Wi-Fi as arcs whose ends are cut level."""
    def f(g):
        k = 4 if n.endswith("off") else int(n[-1]); u = g.u; S = Shapes(g); x, y = 12, 20.4; S.lit(S.disc(12, 18.9, 2.5), k > 0)
        for i, (r0, r1, low) in enumerate(((6.2, 9.9, 14.7), (11.1, 15.2, 11.4))): S.lit(soft(within(minus(oval(*g.place(x, y), r1 * u), oval(*g.place(x, y), r0 * u)), rect(-900, g.place(0, low)[1], 2400, 1200)), .35 * u), k > i + 1)
        if n.endswith("off"): S.slash()
    return f
def loud(n, cuts=()):
    """A loudspeaker; without sound a cross stands beside it."""
    def f(g):
        S = Shapes(g); k = int(n[-1]); w = 2.3; S.lit(common.cone(S))
        if cuts: g.cut(joined([poly([g.place(-9, c - .5), g.place(33, c - .5), g.place(33, c + .5), g.place(-9, c + .5)]) for c in cuts]))
        if k == 0: S.lit(joined([S.pen_("M", 14.6, 8.6, "L", 21.4, 15.4, wide=2.5, cap="butt"), S.pen_("M", 21.4, 8.6, "L", 14.6, 15.4, wide=2.5, cap="butt")])); return
        for i, q in enumerate((4.2, 7.9, 11.4)): S.lit(S.bow(10.9, 12, q, -(48 - 3 * i), 48 - 3 * i, wide=w), k > i)
    return f
def sliceHand(shape, style, name):
    if name.startswith("sym:"): k = math.tan(math.radians(8)); return turned(shape, .93, 0, k * .93, .93, 500 * .07 - k * MIDDLE * .93, MIDDLE * .07)
    return shape if name in WHOLE else sliced(shape, far=11)
def then(f, n): return lambda g: (f(g), cutLevel(g, n))
SQUARE = lambda g, x: poly([g.place(x + a, 12 + b) for a, b in ((-1.8, -1.9), (1.8, -1.9), (1.8, 1.9), (-1.8, 1.9))])
sliceOwn = {**{n: swept(n) for n in NAMES if n.startswith("wifi")}, **{n: then(f, n) for n, f in rune(2.5, SQUARE).items()}, **{n: loud(n, (9.2, 14.8)) for n in NAMES if n.startswith("volume")}, "settings": then(gear, "settings")}
ticker = Style(id="ticker", name="Slice", X=500, stem=152, bar=122, wide=1.12, side=46, cap="butt", join="miter", turn=("rrect", 190), dot="square", dotSize=1.0, slant=11, letters=sliceLetters(), after=sliceHand,
    symbolPen=122, symbolCap="butt", symbolJoin="miter", soft=.8, gap=1.2, symbols=borrowed(Shapes, cutLevel, sliceOwn),
    look=Look(upper="#ff4fb0", lower="#ff8a1c", bevel=.95, rim=.85, shade=.5, shine=.5, back=.35, shadow=.5, faint=.28, onLight=("#e0127c", "#ec5a00")))

STYLES = [mono, matrix, voxel, segment, ticker]
