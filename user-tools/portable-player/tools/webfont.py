"""Optional regeneration of the bundled WOFF from build/font.bin (fontTools).
Adapted from GENMDDJ's local make_web_font.py; see NOTICES.
"""
from pathlib import Path
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

tiles = Path("build/font.bin").read_bytes()
assert len(tiles) == 64 * 32
cmap = {c: f"uni{c:04X}" for c in range(32, 96) if c not in (92, 94)}
glyphs = {".notdef": TTGlyphPen(None).glyph()}
for code, name in cmap.items():
    pen = TTGlyphPen(None)
    for row in range(8):
        bits = tiles[(code-32)*32 + row*4]
        for col in range(8):
            if bits & (128 >> col):
                x, y = (col+1)*128, (6-row)*128
                pen.moveTo((x, y))
                pen.lineTo((x, y+128))
                pen.lineTo((x+128, y+128))
                pen.lineTo((x+128, y))
                pen.closePath()
    glyphs[name] = pen.glyph()

font = FontBuilder(1024, isTTF=True)
font.setupGlyphOrder(list(glyphs))
font.setupCharacterMap(cmap)
font.setupGlyf(glyphs)
font.setupHorizontalMetrics({k: (896, getattr(g, "xMin", 0)) for k, g in glyphs.items()})
font.setupHorizontalHeader(ascent=896, descent=-128)
font.setupNameTable({"familyName": "SMSGGDJ", "styleName": "Regular",
                     "fullName": "SMSGGDJ Regular", "psName": "SMSGGDJ-Regular"})
font.setupOS2(sTypoAscender=896, sTypoDescender=-128, usWinAscent=896, usWinDescent=128)
font.setupPost()
font.font.recalcTimestamp = False
font.font["head"].created = font.font["head"].modified = 3850070400
font.font.flavor = "woff"
font.font.save("web/tracker.woff")
