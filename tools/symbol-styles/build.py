# Draws the letters, digits and symbols of Arch Dock's symbol styles and writes
# them as fonts, one for each style in styles/. Original work, GPL-3.0-or-later,
# with nothing taken from any other font or icon set. Needs fontTools,
# skia-pathops, numpy and Pillow; the same sources give the same files.
#   build.py [--to <folder>] [style ids…]
import sys, os, glob, importlib.util, time
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here)
from engine import *; from letters import alphabet; from symbols import signs
FONTS = os.path.join(here, "..", "..", "qml", "ArchDock", "Rendering", "fonts")
def styles():
    out = []
    for f in sorted(glob.glob(os.path.join(here, "styles", "*.py"))):
        s = importlib.util.spec_from_file_location("style_" + os.path.basename(f)[:-3], f); m = importlib.util.module_from_spec(s); s.loader.exec_module(m); out += m.STYLES
    return out
if __name__ == "__main__":
    want = sys.argv[1:]; to = FONTS
    if want[:1] == ["--to"]: to = want[1]; want = want[2:]
    os.makedirs(to, exist_ok=True)
    for s in styles():
        if want and s.id not in want: continue
        t = time.time(); f = os.path.join(to, s.id + ".ttf"); make = getattr(s, "make", None)
        a = make(s) if make else alphabet(s); fine = {c: v for c, v in alphabet(s.minutes).items() if c in "0123456789"} if s.minutes else None; written(f, s, a, signs(s), fine); print("%-14s %5.1f s %4d KB" % (s.id, time.time() - t, os.path.getsize(f) // 1024))
