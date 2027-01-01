#!/usr/bin/env bash
# Make the small fonts in assets/fonts: only the symbols that the screens use, and the letters of our languages.
# Usage: assets/fonts.sh <folder with GoogleSansFlex.ttf, MaterialSymbolsRounded.ttf and FiraCodeNerdFont-Bold.ttf>
set -euo pipefail
cd "$(dirname "$0")/.."; from=$1
icons=$(grep -rhoE '"[a-z_0-9]{3,}"' qml | tr -d '"' | sort -u)
python3 - "$from/MaterialSymbolsRounded.ttf" $icons <<'P'
import sys
from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
font = TTFont(sys.argv[1]); known = set(font.getGlyphOrder()); cmap = font.getBestCmap()
# A symbol is a ligature of the letters of its name.
ligatures = {}
for lookup in font["GSUB"].table.LookupList.Lookup:
    for table in lookup.SubTable:
        table = getattr(table, "ExtSubTable", table)
        for first, rest in getattr(table, "ligatures", {}).items():
            for l in rest: ligatures["".join(chr(next(c for c, g in cmap.items() if g == n)) for n in [first, *l.Component]).lower()] = l.LigGlyph
want = [n for n in sys.argv[2:] if n in ligatures]
o = subset.Options(); o.layout_closure = False; o.layout_features = ["*"]; o.notdef_outline = True
s = subset.Subsetter(o); s.populate(glyphs=[ligatures[n] for n in want], text="".join(want)); s.subset(font)
defaults = font["gvar"].variations
for g in font.getGlyphOrder():
    if g not in defaults: defaults[g] = []
font = instantiateVariableFont(font, {"GRAD": 0, "opsz": 24})
font.save("assets/fonts/Symbols.ttf"); print(len(want), "symbols:", *want)
P
python3 -m fontTools.subset "$from/GoogleSansFlex.ttf" --unicodes="U+0020-024F,U+0300-036F,U+0400-052F,U+1E00-1EFF,U+2000-206F,U+20A0-20BF,U+2122,U+2190-2193,U+2212,U+00D7" --layout-features='*' --output-file=out/gsf.ttf
python3 -m fontTools.varLib.instancer -q out/gsf.ttf wdth=100 slnt=0 ROND=60 opsz=18 -o assets/fonts/GoogleSansFlex.ttf; rm out/gsf.ttf
# For the code of the stick: every letter and digit has a shape of its own. Duxova has the same font.
python3 - "$from/FiraCodeNerdFont-Bold.ttf" <<'P'
import sys
from fontTools import subset
from fontTools.ttLib import TTFont
font = TTFont(sys.argv[1]); o = subset.Options(); o.layout_features = []; o.name_IDs = [0, 1, 2, 4, 6, 13, 14]
s = subset.Subsetter(o); s.populate(text="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-"); s.subset(font)
names = {1: "Liftoff Code", 4: "Liftoff Code Bold", 6: "LiftoffCode-Bold"}
for n in font["name"].names:
    if n.nameID in names: n.string = names[n.nameID]
font.save("assets/fonts/Code.ttf")
P
ls -la assets/fonts
