# The bones of the letters and digits. Each is drawn from x = 0; the font's
# maker adds the room on either side of it.
import unicodedata
from engine import *

# Room beside a letter: "s" next to an upright, "o" next to a round side, "d" next to a slanting one.
SIDES = {"s": 1.0, "o": 0.62, "d": 0.28}
L = {}
def letter(chars, sides="ss"):
    def keep(f):
        for c in chars: L[c] = (f, sides)
        return f
    return keep

def round_(g): return g.mode[0] == "round"

def capital(g, c):
    C, T, B, o = g.C, g.T, g.B, g.o; w = g.p.wide; m = C / 2; h = g.wide / 2
    if c == "A":
        W = 560 * w; g.slope((0, 0), (W / 2, C + (0 if g.cap == "round" else h * 0.4)), (W, 0)) if g.p.join != "round" or g.cap == "round" else g.slope((0, 0), (W / 2, C - g.B), (W, 0))
        y = C * 0.28; q = W / 2 * (y / C); g.line("M", q, y, "L", W - q, y, cap="butt")
        if g.p.serif: g.serif(0, 0); g.serif(W, 0)
    elif c == "B":
        W = 400 * w; k = 0.52 * C; g.stem(0, 0, C, head="", foot=""); 
        g.line("M", 0, T, "L", W * .45, T, "h", W * .9, (T + k) / 2, "v", W * .45, k, "L", 0, k, cap="butt"); g.line("M", W * .4, k, "L", W * .5, k, "h", W, (k + B) / 2, "v", W * .5, B, "L", 0, B, cap="butt")
        if g.p.serif: g.serif(0, 0, 1, 1, 0); g.serif(0, C, -1, 1, 0)
    elif c in "CG":
        W = (520 if c == "C" else 545) * w; a = .73 * C; e = .27 * C
        ops = ["M", W * .97, a, "v", W * .52, T + o, "h", 0, m, "v", W * .52, B - o]
        if c == "C": g.line(*ops, "h", W * .97, e)
        else: g.line(*ops, "h", W * .97, e + (0 if round_(g) else 0), "L", W * .97, .43 * C, "L", W * .56, .43 * C)
        if g.p.serif and c == "C": g.serif(W * .97, a, 1, .6, .0)
    elif c == "D":
        W = 500 * w; r = W * .42
        g.line("M", 0, B, "L", 0, T, "L", r, T, "h", W, m, "v", r, B, "Z")
        if g.p.serif: g.serif(0, 0, 1, 1, 0); g.serif(0, C, -1, 1, 0)
    elif c in "EF":
        W = (385 if c == "E" else 365) * w; g.stem(0, 0, C, head="", foot="")
        ce = "butt" if g.cap == "butt" else g.cap
        g.line("M", 0, T, "L", W, T); g.line("M", 0, .515 * C, "L", W * .86, .515 * C)
        if c == "E": g.line("M", 0, B, "L", W, B)
        if g.p.serif: g.serif(0, 0, 1, 1, 1 if c == "F" else 0); g.serif(0, C, -1, 1, 0)
    elif c == "H":
        W = 480 * w; g.stem(0, 0, C); g.stem(W, 0, C); g.line("M", 0, .51 * C, "L", W, .51 * C, cap="butt")
    elif c == "I":
        g.stem(0, 0, C)
    elif c == "J":
        W = 320 * w; g.line("M", W, T if g.cap == "round" else C, "L", W, .26 * C, "v", W * .5, B - o, "h", 0, .23 * C)
        if g.p.serif: g.serif(W, C, -1)
    elif c == "K":
        W = 450 * w; g.stem(0, 0, C); g.slope((W * .96, C), (0, .33 * C)); g.slope((W * .30, .33 * C + .67 * C * .31), (W, 0))
        if g.p.serif: g.serif(W, 0); g.serif(W * .96, C, -1)
    elif c == "L":
        W = 350 * w; g.stem(0, 0, C, foot=""); g.line("M", 0, B, "L", W, B)
        if g.p.serif: g.serif(0, 0, 1, 1, 0)
    elif c == "M":
        W = 600 * w; g.stem(0, 0, C, headRight=0); g.stem(W, 0, C, headLeft=0); g.slope((0, C), (W / 2, .16 * C), (W, C))
    elif c == "N":
        W = 490 * w; g.stem(0, 0, C, headRight=0); g.stem(W, 0, C, foot=None if False else ""); g.slope((0, C), (W, 0))
    elif c in "OQ":
        W = 565 * w; g.line("M", W / 2, T + o, "h", W, m, "v", W / 2, B - o, "h", 0, m, "v", W / 2, T + o, "Z")
        if c == "Q": g.line("M", W * .62, .24 * C, "L", W * 1.0, -.03 * C)
    elif c in "PR":
        W = (410 if c == "P" else 415) * w; k = .43 * C; g.stem(0, 0, C, head="")
        g.line("M", 0, T, "L", W * .5, T, "h", W, (T + k) / 2, "v", W * .5, k, "L", 0, k, cap="butt")
        if c == "R": g.slope((W * .46, k), (W * 1.06, 0), low=0, high=C); (g.serif(W * 1.06, 0, 1, 0, 1))
        if g.p.serif: g.serif(0, C, -1, 1, 0)
    elif c == "S":
        W = 415 * w; s_(g, W, C, T, B)
    elif c == "T":
        W = 480 * w; g.stem(W / 2, 0, C, head=""); g.line("M", 0, T, "L", W, T)
        if g.p.serif: ticks(g, 0, W, T)
    elif c == "U":
        W = 480 * w; e = C if g.cap != "round" else T
        g.line("M", 0, e, "L", 0, .33 * C, "v", W / 2, B - o, "h", W, .33 * C, "L", W, e)
        if g.p.serif: g.serif(0, C, -1); g.serif(W, C, -1)
    elif c == "V":
        W = 540 * w; g.slope((0, C), (W / 2, 0), (W, C))
        if g.p.serif: g.serif(0, C, -1); g.serif(W, C, -1)
    elif c == "W":
        W = 820 * w; g.slope((0, C), (W * .26, 0), (W * .5, C * (.98)), (W * .74, 0), (W, C)) if g.cap == "round" else g.slope((0, C), (W * .26, 0), (W * .5, C), (W * .74, 0), (W, C))
        if g.p.serif: g.serif(0, C, -1); g.serif(W, C, -1)
    elif c == "X":
        W = 490 * w; g.slope((0, 0), (W, C)); g.slope((0, C), (W, 0))
        if g.p.serif: [g.serif(x, y, u) for x, y, u in ((0, 0, 1), (W, 0, 1), (0, C, -1), (W, C, -1))]
    elif c == "Y":
        W = 500 * w; k = .42 * C; g.slope((0, C), (W / 2, k), (W, C)); g.stem(W / 2, 0, k, head=None)
        if g.p.serif: g.serif(0, C, -1); g.serif(W, C, -1)
    elif c == "Z":
        W = 450 * w; g.line("M", 0, T, "L", W, T); g.line("M", 0, B, "L", W, B); g.slope((W - (h if g.cap == "butt" else 0) * .5, C), ((h if g.cap == "butt" else 0) * .5, 0))

def ticks(g, x0, x1, y):
    """The small drops at the ends of a serif T's bar."""
    if g.p.serif in ("bracket", "hair", "wedge"):
        d = .16 * g.C; t = max(g.high * .9, 16)
        for x, s in ((x0, 1), (x1, -1)):
            g.ink.append(poly([(x - s * t * .2, y + g.high / 2), (x + s * t * 1.6, y + g.high / 2), (x + s * t * .5, y - d), (x - s * t * .2, y - d)]))

def s_(g, W, C, T, B):
    o = g.o
    if round_(g):
        g.line("M", W * .95, .775 * C, "v", W * .5, T + o, "h", W * .03, .745 * C, "C", W * .03, .56 * C, W, .50 * C, W, .265 * C, "v", W * .49, B - o, "h", 0, .235 * C)
    else:
        k = C / 2; g.line("M", W, .76 * C, "v", W * .5, T, "h", 0, (T + k) / 2, "v", W * .5, k, "h", W, (k + B) / 2, "v", W * .5, B, "h", 0, .24 * C)

for c, s in {"A": "dd", "B": "so", "C": "oo", "D": "so", "E": "sd", "F": "sd", "G": "os", "H": "ss", "I": "ss", "J": "ds", "K": "sd", "L": "sd", "M": "ss", "N": "ss", "O": "oo", "P": "so", "Q": "oo", "R": "sd", "S": "oo", "T": "dd", "U": "ss", "V": "dd", "W": "dd", "X": "dd", "Y": "dd", "Z": "dd"}.items():
    L[c] = (lambda g, c=c: capital(g, c), s)

def small(g, c):
    X, T, B, o = g.X, g.Tx, g.B, g.o; w = g.p.wide; A = g.p.A; D = g.p.D; m = X / 2; h = g.wide / 2; q = g.B if g.cap == "round" else 0; Db = D + g.high / 2
    if c in "ao" and (c == "o" or g.p.a == "single") or c in "bdpqg" :
        W = {"o": 400}.get(c, 385) * w
        if c == "o": g.line("M", W / 2, T + o, "h", W, m, "v", W / 2, B - o, "h", 0, m, "v", W / 2, T + o, "Z"); return
        x = 0 if c in "bp" else W; y = W - x
        g.line("M", W / 2, T + o, "h", W, m, "v", W / 2, B - o, "h", 0, m, "v", W / 2, T + o, "Z")
        if c == "a": g.stem(x, 0, X, head="", footLeft=0)
        elif c in "bd": g.stem(x, 0, A, headRight=0, foot="" if c == "b" else True, footLeft=0)
        elif c in "pq": g.stem(x, D, X, headRight=0, head=c == "p" or "")
        else:
            g.line("M", x, X - q, "L", x, D * .1, "v", W * .48, Db, "h", W * .04, D * .42)
    elif c == "a":
        W = 350 * w; k = .56 * X
        g.line("M", W * .06, .76 * X, "v", W * .5, T + o, "h", W, .66 * X, "L", W, q)
        if g.p.serif: g.serif(W, 0, 1, 0, 1)
        g.line("M", W, k, "L", W * .46, k, "h", 0, .285 * X, "v", W * .42, B - o, "h", W, .30 * X, cap="butt")
    elif c == "c":
        W = 375 * w; g.line("M", W * .97, .71 * X, "v", W * .52, T + o, "h", 0, m, "v", W * .52, B - o, "h", W * .97, .29 * X)
    elif c == "e":
        W = 390 * w; k = .52 * X; g.line("M", 0, k, "L", W, k, "v", W * .5, T + o, "h", 0, m, "v", W * .52, B - o, "h", W * .95, .245 * X, join="round" if g.join == "round" else "miter")
    elif c == "f":
        W = 270 * w; x = W * .38; g.line("M", W * 1.08, A - g.high / 2, "h", x, A - .2 * g.C, "L", x, q); g.line("M", 0, T, "L", W, T)
        if g.p.serif: g.serif(x, 0)
    elif c in "hnm":
        W = (365 if c != "m" else 640) * w; g.stem(0, 0, A if c == "h" else X, headRight=0); r = W if c != "m" else W / 2
        def arch(x0, x1): g.line("M", x0, .60 * X, "v", x0 + (x1 - x0) * .55, T + o, "h", x1, .60 * X, "L", x1, q, cap=g.cap)
        arch(0, r)
        if c == "m": arch(r, W); (g.serif(r, 0) if g.p.serif else None)
        if g.p.serif: g.serif(W, 0)
    elif c in "ij":
        g.dotAt(0, (g.C + X) / 2 + g.wide * .42 if False else X + (g.C - X) * .62 + (g.wide * g.p.dotSize) * .12)
        if c == "i": g.stem(0, 0, X, headRight=0)
        else:
            W = 150 * w; g.line("M", 0, X - q, "L", 0, D * .1, "v", -W, Db); (g.serif(0, X, -1, 1, 0) if g.p.serif else None)
    elif c == "k":
        W = 370 * w; g.stem(0, 0, A, headRight=0); g.slope((W * .92, X), (0, .19 * X), high=X); g.slope((W * .30, .19 * X + .81 * X * .326), (W, 0), low=0, high=X)
        if g.p.serif: g.serif(W, 0); g.serif(W * .92, X, -1)
    elif c == "l":
        g.stem(0, 0, A, headRight=0)
    elif c == "r":
        W = 235 * w; g.stem(0, 0, X, headRight=0); g.line("M", 0, .56 * X, "v", W, T + o)
    elif c == "s":
        W = 320 * w; s_(g, W, X, T, B)
    elif c == "t":
        W = 260 * w; x = W * .36; g.line("M", x, X + .19 * g.C - q, "L", x, .25 * X, "v", W, B); g.line("M", 0, T, "L", W, T)
    elif c == "u":
        W = 365 * w; g.line("M", 0, X - q, "L", 0, .40 * X, "v", W * .45, B - o, "h", W, .40 * X); g.stem(W, 0, X, headRight=0, footLeft=0)
        if g.p.serif: g.serif(0, X, -1, 1, 0)
    elif c in "vy":
        W = 400 * w
        if c == "v": g.slope((0, X), (W / 2, 0), (W, X), high=X)
        else: g.slope((0, X), (W / 2, 0), high=X); x = W / 2 + W / 2 * (D / X); g.slope((W, X), (x, D), low=D, high=X)
        if g.p.serif: g.serif(0, X, -1); g.serif(W, X, -1)
    elif c == "w":
        W = 610 * w; g.slope((0, X), (W * .26, 0), (W * .5, X), (W * .74, 0), (W, X), high=X)
        if g.p.serif: g.serif(0, X, -1); g.serif(W, X, -1)
    elif c == "x":
        W = 380 * w; g.slope((0, 0), (W, X), high=X); g.slope((0, X), (W, 0), high=X)
        if g.p.serif: [g.serif(a, b, u) for a, b, u in ((0, 0, 1), (W, 0, 1), (0, X, -1), (W, X, -1))]
    elif c == "z":
        W = 350 * w; g.line("M", 0, T, "L", W, T); g.line("M", 0, B, "L", W, B); d = h * .5 if g.cap == "butt" else 0; g.slope((W - d, X), (d, 0), high=X)

for c, s in {"a": "os", "b": "so", "c": "od", "d": "os", "e": "oo", "f": "dd", "g": "os", "h": "ss", "i": "ss", "j": "ss", "k": "sd", "l": "ss", "m": "ss", "n": "ss", "o": "oo", "p": "so", "q": "os", "r": "sd", "s": "oo", "t": "dd", "u": "ss", "v": "dd", "w": "dd", "x": "dd", "y": "dd", "z": "dd"}.items():
    L[c] = (lambda g, c=c: small(g, c), s)

# Digits all take the same room, so that a clock does not move as it counts.
DIGIT = 430
def digit(g, c):
    C, T, B, o = g.C, g.T, g.B, g.o; w = g.p.wide; m = C / 2; W = DIGIT * w; q = g.B if g.cap == "round" else 0; h = g.wide / 2
    if c == "0":
        g.line("M", W / 2, T + o, "h", W, m, "v", W / 2, B - o, "h", 0, m, "v", W / 2, T + o, "Z")
        if g.p.zero == "dot": g.dotAt(W / 2, m)
        elif g.p.zero == "slash": g.line("M", W * .34, .36 * C, "L", W * .66, .64 * C)
    elif c == "1":
        x = W * .58; foot = g.p.one == "foot" or bool(g.p.serif)
        if g.cap == "round": g.line("M", W * .16, .765 * C, "L", x, T, "L", x, q if not foot else B)
        else:
            g.stem(x, 0, C, head="", foot=""); s = g.stroked(g.path("M", x, C - g.high * .55, "L", W * .05, C - g.high * .55 - (x - W * .05) * .46), None, None, "butt"); g.ink.append(within(s, rect(W * .14, 0, x, C)))
        if foot:
            if g.p.serif: g.serif(x, 0, 1, 1.5, 1.5)
            else: g.line("M", W * .14, B, "L", W * 1.0, B)
    elif c == "2":
        if round_(g): g.line("M", W * .03, .715 * C, "v", W * .5, T + o, "h", W * .97, .715 * C, "C", W * .97, .50 * C, W * .12, .27 * C, 0 + h * .3, B, "L", W, B)
        else: k = .5 * C; g.line("M", 0, .75 * C, "v", W * .5, T, "h", W, (T + k) / 2, "v", W * .5, k, "h", 0, (k + B) / 2, "L", 0, B, "L", W, B)
    elif c == "3":
        k = .525 * C; r = .36 * W
        g.line("M", W * .05, .775 * C, "v", W * .5, T + o, "h", W * .95, (T + k) / 2, "v", W * .52, k, "L", W * .34, k); g.line("M", W * .44, k, "L", W * .52, k, "h", W, (k + B) / 2, "v", W * .5, B - o, "h", 0, .225 * C)
    elif c == "4":
        x = W * .74; k = .235 * C
        if g.cap == "round": g.line("M", x, q, "L", x, T, "L", W * -.02, k, "L", W * 1.03, k)
        else:
            g.stem(x, 0, C, head="", foot=""); s = g.stroked(g.path("M", x, C + .02 * C, "L", W * -.02, k, "L", W * 1.05, k), None, None, "butt", "miter"); g.ink.append(within(s, rect(-200, 0, W * 1.05, C)))
        if g.p.serif: g.serif(x, 0)
    elif c == "5":
        k = .585 * C; a = W * .10
        if round_(g):
            y = .40 * C; heavy = g.wide > 100 or g.cap != "round"
            if heavy:                              # the stem stands on the bowl, cut level
                g.line("M", W * .93, T, "L", a, T, cap="butt"); st = g.stroked(g.path("M", a, C, "L", a * .6, y), None, None, "butt"); g.ink.append(within(st, rect(-300, y, 900, C)))
                x0 = a * .6 - h; g.line("M", x0 + h * .55, y + g.high * .42, "C", W * .22, k * .97, W * .36, k, W * .5, k, "h", W, .30 * C, "v", W * .48, B - o, "h", 0, .20 * C)
            else: g.line("M", W * .93, T, "L", a, T, "L", a * .55, .43 * C, "C", W * .18, k * .985, W * .36, k, W * .5, k, "h", W, .30 * C, "v", W * .48, B - o, "h", 0, .20 * C)
        else: k = .56 * C; g.line("M", W, T, "L", 0, T, "L", 0, k, "L", W * .5, k, "h", W, (k + B) / 2, "v", W * .5, B, "h", 0, .22 * C)
    elif c in "69":
        def up(x, y): return (x, y) if c == "6" else (W - x, C - y)
        k = .575 * C; e = [up(W * .94, .785 * C), up(W * .53, T + o), up(0, .47 * C), up(0, .30 * C), up(W * .5, B - o), up(W, (k + B) / 2), up(W * .5, k), up(0, (k + B) / 2)]
        g.line("M", *e[0], "v", *e[1], "h", *e[2], "L", *e[3]); g.line("M", *e[4], "h", *e[5], "v", *e[6], "h", *e[7], "v", *e[4], "Z")
    elif c == "7":
        g.line("M", 0, T, "L", W, T); g.slope((W - (h * .6 if g.cap != "round" else 0), C), (W * .30, 0))
        if g.p.seven == "bar": g.line("M", W * .28, .47 * C, "L", W * .84, .47 * C)
    elif c == "8":
        k = .53 * C; a = .06 * W
        g.line("M", W / 2, T + o, "h", W - a, (T + k) / 2, "v", W / 2, k, "h", a, (T + k) / 2, "v", W / 2, T + o, "Z"); g.line("M", W / 2, k, "h", W, (k + B) / 2, "v", W / 2, B - o, "h", 0, (k + B) / 2, "v", W / 2, k, "Z")
for c in "0123456789": L[c] = (lambda g, c=c: digit(g, c), "oo")

def sign(g, c):
    C, T, B, X = g.C, g.T, g.B, g.X; w = g.p.wide; m = C / 2; d = g.wide * g.p.dotSize; h = g.wide / 2
    if c == ".": g.dotAt(0, d / 2)
    elif c == ":": g.dotAt(0, m - .20 * C); g.dotAt(0, m + .20 * C)
    elif c in ",;":
        g.dotAt(0, d / 2); g.slope((d * .22, d * .5), (-d * .22, -.13 * C), low=-.13 * C, high=C, wide=g.wide * .75)
        if c == ";": g.dotAt(0, .40 * C + d / 2)
    elif c == "/": g.slope((0, -.06 * C), (.42 * C, 1.05 * C), low=-.06 * C, high=1.05 * C)
    elif c == "\\": g.slope((0, 1.05 * C), (.42 * C, -.06 * C), low=-.06 * C, high=1.05 * C)
    elif c in "-\u00ad": g.line("M", 0, .36 * C, "L", .28 * C, .36 * C)
    elif c == "–": g.line("M", 0, .36 * C, "L", .5 * C, .36 * C)
    elif c == "—": g.line("M", 0, .36 * C, "L", .95 * C, .36 * C)
    elif c == "_": g.line("M", 0, -.10 * C, "L", .6 * C, -.10 * C)
    elif c in "'’‘": g.slope((d * .1, C), (0, .74 * C), low=.74 * C, high=C)
    elif c in "\"“”„": y = 0 if c != "„" else -.74 * C - .13 * C + 0; [g.slope((d * .1 + x, C + y), (x, .74 * C + y), low=.74 * C + y, high=C + y) for x in (0, .19 * C)]
    elif c == "!": g.dotAt(0, d / 2); g.slope((0, C), (0, .27 * C), low=.27 * C)
    elif c == "?": W = 330 * w; g.dotAt(W * .45, d / 2); g.line("M", 0, .77 * C, "v", W * .5, T + g.o, "h", W, .74 * C, "C", W, .54 * C, W * .45, .54 * C, W * .45, .28 * C)
    elif c in "()": s = -1 if c == "(" else 1; g.line("M", 0, 1.03 * C, "C", s * .2 * C, .8 * C, s * .2 * C, .1 * C, 0, -.13 * C)
    elif c in "[]": s = -1 if c == "[" else 1; g.line("M", 0, 1.02 * C, "L", s * .17 * C, 1.02 * C, "L", s * .17 * C, -.12 * C, "L", 0, -.12 * C)
    elif c == "+": g.line("M", 0, .40 * C, "L", .5 * C, .40 * C); g.line("M", .25 * C, .15 * C, "L", .25 * C, .65 * C)
    elif c == "=": g.line("M", 0, .29 * C, "L", .5 * C, .29 * C); g.line("M", 0, .51 * C, "L", .5 * C, .51 * C)
    elif c == "<": g.line("M", .45 * C, .64 * C, "L", 0, .40 * C, "L", .45 * C, .16 * C)
    elif c == ">": g.line("M", 0, .64 * C, "L", .45 * C, .40 * C, "L", 0, .16 * C)
    elif c == "|": g.line("M", 0, 1.03 * C, "L", 0, -.13 * C)
    elif c == "%":
        W = 560 * w; r = W * .155; t = min(g.wide, r * 1.1); [g.add(g.stroked(oval(x, y, r, r * 1.12), t)) for x, y in ((r, C - r * 1.12 - t / 2), (W - r, r * 1.12 + t / 2))]; g.slope((W * .22, 0), (W * .78, C), wide=t)
    elif c == "°": r = .13 * C; g.add(g.stroked(oval(r, C - r - g.wide * .4, r), min(g.wide, .13 * C)))
    elif c in "·•∙": g.dotAt(0, .40 * C, d * (1.5 if c == "•" else 1))
    elif c == "&": W = 500 * w; g.line("M", W, .40 * C, "C", W * .9, .12 * C, W * .6, B - g.o, W * .38, B - g.o, "h", 0, .22 * C, "C", 0, .50 * C, W * .72, .50 * C, W * .72, .78 * C, "v", W * .44, T + g.o, "h", W * .16, .79 * C, "C", W * .16, .62 * C, W * .6, .3 * C, W, B)
    elif c == "#": W = 470 * w; [g.slope((x, 0), (x + .1 * C, C)) for x in (W * .18, W * .60)]; [g.line("M", x, y, "L", x + W * .95, y) for x, y in ((0, .32 * C), (W * .06, .68 * C))]
    elif c == "*": 
        for a in (90, 30, 150): p = math.radians(a); r = .15 * C; x, y = r * math.cos(p), r * math.sin(p); g.line("M", -x, .84 * C - y, "L", x, .84 * C + y, wide=min(g.wide, .09 * C))
    elif c == "@": W = 700 * w; g.line("M", W * .7, .5 * C, "v", W * .48, .7 * C, "h", W * .27, .43 * C, "v", W * .47, .18 * C, "h", W * .7, .40 * C, "Z"); g.line("M", W * .7, .70 * C, "L", W * .7, .32 * C, "v", W * .86, .17 * C, "h", W, .45 * C, "v", W * .5, T, "h", 0, .36 * C, "v", W * .5, -.16 * C, "L", W * .74, -.12 * C)
for c in ".:,;/\\-\u00ad–—_'’‘\"“”„!?()[]+=<>|%°·•∙&#*@": L[c] = (lambda g, c=c: sign(g, c), "ss" if c in ".:,;!'’‘\"“”„|" else "dd" if c in "/\\" else "oo")

# ---- accents: drawn round x = 0, their foot at y = 0
def mark(g, name, big):
    k = g.wide * (.82 if big else .86); u = 92 * g.p.wide; hi = 150; t = min(k, 95); ln = lambda *o: g.line(*o, wide=t, high=min(t, g.high * 1.1) if g.high < g.wide else t)
    d = t * 1.15
    if name == "acute": ln("M", -u * .35, t * .5, "L", u * .55, hi)
    elif name == "grave": ln("M", u * .35, t * .5, "L", -u * .55, hi)
    elif name == "circumflex": ln("M", -u, t * .5, "L", 0, hi * .95, "L", u, t * .5)
    elif name == "caron": ln("M", -u, hi * .95, "L", 0, t * .5, "L", u, hi * .95)
    elif name == "tilde": ln("M", -u * 1.15, hi * .35, "C", -u * .7, hi * 1.15, u * .7, hi * .05, u * 1.15, hi * .85)
    elif name == "diaeresis": g.dotAt(-u * .85, hi * .55, d); g.dotAt(u * .85, hi * .55, d)
    elif name == "dot": g.dotAt(0, hi * .55, d)
    elif name == "macron": ln("M", -u * 1.05, hi * .5, "L", u * 1.05, hi * .5)
    elif name == "breve": ln("M", -u * .95, hi * .95, "C", -u * .8, hi * .15, u * .8, hi * .15, u * .95, hi * .95)
    elif name == "ring": g.add(g.stroked(oval(0, hi * .62, 62), min(t, 52)))
    elif name == "double acute": ln("M", -u * .95, t * .5, "L", -u * .25, hi); ln("M", u * .25, t * .5, "L", u * .95, hi)
    elif name == "cedilla": ln("M", 0, 10, "L", 0, -60, "C", u * .9, -60, u * .8, -185, -u * .6, -170)
    elif name == "comma": g.dotAt(0, -85, d); ln("M", d * .2, -95, "L", -d * .3, -175)
    elif name == "ogonek": ln("M", 0, 10, "C", -u * .7, -60, -u * .6, -190, u * .5, -165)

MARKS = {"\u0301": "acute", "\u0300": "grave", "\u0302": "circumflex", "\u030c": "caron", "\u0303": "tilde", "\u0308": "diaeresis", "\u0307": "dot", "\u0304": "macron", "\u0306": "breve", "\u030a": "ring", "\u030b": "double acute", "\u0327": "cedilla", "\u0326": "comma", "\u0328": "ogonek"}
ACCENTED = [chr(c) for c in list(range(0xC0, 0x180)) + [0x218, 0x219, 0x21A, 0x21B] if len(unicodedata.normalize("NFD", chr(c))) == 2 and unicodedata.normalize("NFD", chr(c))[1] in MARKS]


def box(shape):
    b = shape.bounds; return b if b and b[2] > b[0] else (0, 0, 0, 0)

def finish(shape, style, name):
    if style.after: shape = style.after(shape, style, name) or shape
    if style.slant:
        k = math.tan(math.radians(style.slant)); shape = tidy(turned(shape, 1, 0, k, 1, -k * style.X / 2, 0))
    return shape

def drawn(style, c, bare=False):
    """The shape of one letter as its bones give it, and which sides it has."""
    own = style.letters.get(c); g = Drawing(style); sides = None
    if own: sides = own(g)
    else: f, sides = L[c]; f(g)
    s = g.shape()
    return s, (sides if isinstance(sides, str) else L[c][1] if c in L else "ss")

def alphabet(style):
    out = {}; S = style.side; raw = {}
    def put(c, s, sides, width=None):
        a, _, b, _ = box(s)
        if width: dx = (width - (b - a)) / 2 - a; adv = width
        else: l, r = S * SIDES[sides[0]], S * SIDES[sides[1]]; dx = l - a; adv = b - a + l + r
        t = turned(s, 1, 0, 0, 1, dx, 0); out[c] = (finish(t, style, c), adv); return dx
    digits = {c: drawn(style, c) for c in "0123456789"}
    room = getattr(style, "digitWidth", None) or max(box(s)[2] - box(s)[0] for c, (s, _) in digits.items() if c != "1") + 2 * S * .62
    for c, (s, _) in digits.items(): put(c, s, "oo", room)
    for c in L:
        if c in digits: continue
        s, sides = drawn(style, c)
        if c == "j" and "j" not in style.letters:      # its hook hangs under the letter before
            a, _, b, _ = box(s); l = b - style.stem; dx = S - l; raw[c] = (s, sides, dx); out[c] = (finish(turned(s, 1, 0, 0, 1, dx, 0), style, c), S * 2 + style.stem); continue
        raw[c] = (s, sides, put(c, s, sides))
    for c in ACCENTED:
        base, m = unicodedata.normalize("NFD", c); name = MARKS[m]; big = base.isupper()
        if base not in raw: continue
        if c in "ķļņģŗĶĻŅĢŖţŢ" : name = "comma"
        s, sides, dx = raw[base]
        if base in "ij" and name not in ("ogonek", "cedilla", "comma"):
            g = Drawing(style); keep = g.dotAt; g.dotAt = lambda *a, **k: None; (style.letters.get(base) or L[base][0])(g); s = g.shape()
        a, _, b, top = box(s); g = Drawing(style); mark(g, name, big); acc = g.shape(); x = (a + b) / 2
        if name in ("cedilla", "comma", "ogonek"): y = 0; x = b - style.stem * .7 if name == "ogonek" and base not in "Uu" else x
        else:
            y = (style.X if not big else style.C) + 45
            if base in "dlt" and name == "caron" or base == "L" and name == "caron":
                g = Drawing(style); sign(g, "'"); acc = g.shape(); x = b + style.stem * .9; y = 0
            if base == "h": y = style.A + 25
            if c == "ģ": y = style.X + 45; g = Drawing(style); mark(g, "acute", False); acc = g.shape()
        put(c, plus(s, turned(acc, 1, 0, 0, 1, x, y)), sides, None)
        if base in "ijlt" or name == "ogonek":     # the letter keeps its own room, the accent may stand out
            l = S * SIDES[sides[0]]; t = turned(plus(s, turned(acc, 1, 0, 0, 1, x, y)), 1, 0, 0, 1, l - a, 0); out[c] = (finish(t, style, c), b - a + l + S * SIDES[sides[1]] + (style.stem * 1.6 if name == "caron" and base in "lt" else 0))
    # The few that are not a letter and an accent.
    def variant(c, base, more):
        if base not in raw: return
        s, sides, dx = raw[base]; g = Drawing(style); g.ink = [s]; more(g, box(s)); put(c, g.shape(), sides)
    variant("ı", "i", lambda g, b: g.ink.__setitem__(slice(None), [within(g.ink[0], rect(-900, -400, 2000, style.X + 2))]))
    bar = lambda y0, x0, x1: (lambda g, b: g.line("M", b[0] + x0, y0, "L", b[0] + x1, y0, wide=min(style.stem, 80), high=min(style.bar, 80)))
    variant("đ", "d", lambda g, b: g.line("M", b[2] - style.stem * 2.4, style.X + 110, "L", b[2] + 40, style.X + 110, wide=min(style.stem, 70)))
    variant("Đ", "D", lambda g, b: g.line("M", b[0] - 70, style.C / 2, "L", b[0] + 210, style.C / 2)); variant("Ð", "D", lambda g, b: g.line("M", b[0] - 70, style.C / 2, "L", b[0] + 210, style.C / 2))
    slashed = lambda k: (lambda g, b: g.slope((b[0] + 0, -30), (b[2], k + 30), low=-30, high=k + 30, wide=min(style.stem, 70)))
    variant("ø", "o", slashed(style.X)); variant("Ø", "O", slashed(style.C))
    cross = lambda y: (lambda g, b: g.line("M", (b[0] + min(b[2], b[0] + style.stem)) / 2 - 95, y - 70, "L", (b[0] + min(b[2], b[0] + style.stem)) / 2 + 95, y + 70, wide=min(style.stem, 70)))
    variant("ł", "l", cross(style.C * .5)); variant("Ł", "L", cross(style.C * .45))
    def pair(c, a, b, k):
        sa, sda, _ = raw[a]; sb, sdb, _ = raw[b]; A_, B_ = box(sa), box(sb); put(c, plus(sa, turned(sb, 1, 0, 0, 1, A_[2] - B_[0] - k, 0)), sda[0] + sdb[1])
    pair("æ", "a", "e", style.stem); pair("œ", "o", "e", style.stem); pair("Æ", "A", "E", style.stem * 2.2); pair("Œ", "O", "E", style.stem * 1.6)
    def eszett(g):
        X, A, B, o = g.X, g.p.A, g.B, g.o; W = 380 * g.p.wide; q = B if g.cap == "round" else 0
        g.line("M", 0, q, "L", 0, .78 * A, "v", W * .47, A - g.high / 2 + o, "h", W * .9, .80 * A, "v", W * .55, .56 * A, "L", W * .45, .56 * A); g.line("M", W * .5, .56 * A, "h", W, .28 * A, "v", W * .55, B - o, "L", W * .3, B - o)
    g = Drawing(style); eszett(g); put("ß", g.shape(), "so")
    for c, like in (("\u00a0", " "), ("\u202f", " "), ("\u2009", " "), ("\u2007", "0")): pass
    space = 230 * style.wide + S * .4
    for c, v in ((" ", space), ("\u00a0", space), ("\u202f", space * .6), ("\u2009", space * .6), ("\u2007", room), ("\u200b", 0)): out[c] = (Path(), v)
    return out
