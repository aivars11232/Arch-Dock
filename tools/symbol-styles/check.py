# check.py [ids]: what every style must keep to
import sys, os, glob
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here)
from fontTools.ttLib import TTFont
from symbols import CODE
import letters
need = set("0123456789 .,:;/-–'!?()%+°&ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz\u00a0\u202f") | set(letters.ACCENTED) | set("ıđĐøØłŁæÆœŒß")
bad = 0
for f in sorted(glob.glob(os.path.join(here, "..", "..", "qml", "ArchDock", "Rendering", "fonts", "*.ttf"))):
    i = os.path.basename(f)[:-4]
    if sys.argv[1:] and i not in sys.argv[1:]: continue
    t = TTFont(f); cm = t.getBestCmap(); g = t["glyf"]; hm = t["hmtx"]; say = []
    miss = [c for c in sorted(need) if ord(c) not in cm]
    if miss: say.append("missing letters: " + "".join(miss))
    w = {hm[cm[ord(c)]][0] for c in "0123456789" if ord(c) in cm}
    if len(w) != 1: say.append("digits are not all as wide: %s" % sorted(w))
    for n, code in CODE.items():
        if code not in cm and code + 0x100 not in cm: say.append("no symbol " + n)
        for k in (code, code + 0x100):
            if k in cm:
                o = g[cm[k]]
                if hm[cm[k]][0] != 1000: say.append("%s is not 1000 wide" % n)
                if o.numberOfContours and (o.xMin < 15 or o.xMax > 985 or o.yMin < -135 or o.yMax > 835): say.append("%s reaches out of its box: %s" % (n, (o.xMin, o.yMin, o.xMax, o.yMax)))
    for c in "0123456789:/.APMapmSatunFriday":
        o = g[cm[ord(c)]] if ord(c) in cm else None
        if o is not None and o.numberOfContours and (o.yMax > 900 or o.yMin < -290): say.append("%s is too high or low: %d %d" % (c, o.yMin, o.yMax))
    for c in letters.ACCENTED:
        o = g[cm[ord(c)]] if ord(c) in cm else None
        if o is not None and o.numberOfContours and (o.yMax > 1000 or o.yMin < -300): say.append("%s stands out of the line: %d %d" % (c, o.yMin, o.yMax))
    kb = os.path.getsize(f) // 1024
    if kb > 260: say.append("%d KB is too large" % kb)
    print(i, "ok" if not say else "", "%d KB" % kb); [print("   ", x) for x in say[:14]]; bad += bool(say)
sys.exit(bad > 0)
