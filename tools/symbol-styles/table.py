# Writes the styles' names, families, colours and lights and the symbols'
# letters as Arch Dock reads them: qml/ArchDock/Rendering/SymbolLooks.js.
#   table.py [out.js]
import sys, os, json, importlib.util
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here)
import looks
from depth import Look
GROUPS = [("modern", "Modern"), ("serif", "Classic, made new"), ("hand", "By hand"), ("screens", "Screens"), ("future", "Future"), ("playful", "Playful")]
NUMBERS = ["bevel", "rim", "shade", "back", "shine", "sharp", "shadow", "drop", "clear", "metal", "glow", "film", "faint"]
usual = Look()

def number(v): return round(float(v), 3) if float(v) != int(v) else int(v)
def pairs(many): return {k: [v[0].lower(), v[1].lower()] for k, v in many.items()} if many else None
def told(values):
    """What a look has that differs from the usual."""
    out = {}
    for k, v in values.items():
        if k in NUMBERS: out[k] = number(v)
        elif k == "many": out[k] = pairs(v)
        elif k in ("upper", "lower", "shadowColour"): out[k] = v.lower() if v else ""
        elif k == "onLight": out[k] = [v[0].lower(), v[1].lower()]
        elif k == "light": out[k] = told(v)
        elif k == "keep": out[k] = bool(v)
        else: raise SystemExit("not known: %s" % k)
    return out
def look(l):
    d = {k: v for k, v in l.__dict__.items() if k in ("upper", "lower", "onLight", "light") or v != usual.__dict__.get(k)}
    if d.get("keep"): d.pop("onLight", None)
    return told({k: v for k, v in d.items() if v is not None})
def text(o): return json.dumps(o, separators=(", ", ": "), ensure_ascii=False)

out = [".pragma library", "// The symbol styles' colours and lights, one row for each font in fonts/, and", "// which letter of those fonts each symbol is. Written by",
       "// tools/symbol-styles/table.py; change them there.", "", "const groups = ["]
out.append(",\n".join("    { id: %s, name: %s }" % (text(g), text(n)) for g, n in GROUPS)); out += ["]", "const usual = " + text(told({k: usual.__dict__[k] for k in ["upper", "lower"] + NUMBERS + ["onLight"]})), "const styles = ["]
lines = []
for key, _ in GROUPS:
    f = os.path.join(here, "styles", key + ".py"); spec = importlib.util.spec_from_file_location("table_" + key, f); m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
    for s in m.STYLES: lines.append("    { id: %s, name: %s, group: %s, look: %s }" % (text(s.id), text(s.name), text(key), text(look(s.look or looks.LOOKS["porcelain"]))))
out.append(",\n".join(lines)); out += ["]", "// Colours and lights any of them can have in the place of its own.", "const finishes = {"]
out.append(",\n".join("    %s: %s" % (k, text(look(v))) for k, v in looks.LOOKS.items())); out += ["}", "// The symbols, in the order of their letters from U+E000 (what is lit of them)", "// and U+E100 (what is not)."]
names = json.load(open(os.path.join(here, "names.json"))); from symbols import CODE
assert all(CODE[n] == 0xE000 + i for i, n in enumerate(names))
row, rows = "", []
for n in names:
    if len(row) + len(n) > 110: rows.append(row); row = ""
    row += '"%s", ' % n
rows.append(row); out.append("const symbols = ["); out += ["    " + r.rstrip() for r in rows]; out[-1] = out[-1].rstrip(","); out.append("]")
open(sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "..", "qml", "ArchDock", "Rendering", "SymbolLooks.js"), "w").write("\n".join(out) + "\n"); print(len(lines), "styles")
