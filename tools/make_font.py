"""Subsets Inter Medium to ASCII and writes core/read_font.h. usage: make_font.py <pylib> <Inter zip> <cpp dir>"""
import io, os, sys, zipfile
sys.path.insert(0, sys.argv[1])
from fontTools import subset
from fontTools.ttLib import TTFont
z = zipfile.ZipFile(sys.argv[2])
f = TTFont(io.BytesIO(z.read('extras/ttf/Inter-Medium.ttf')))
o = subset.Options(); o.layout_features = []; o.hinting = False; o.name_IDs = [0, 1, 2, 13, 14]; o.notdef_outline = True
s = subset.Subsetter(o); s.populate(unicodes=range(32, 127)); s.subset(f)
b = io.BytesIO(); f.save(b); d = b.getvalue()
with open(sys.argv[3] + '/core/read_font.h', 'w', newline='\n') as h:
    h.write('// Inter Medium, ASCII only, made by tools/make_font.py. SIL Open Font License, see third_party/inter/LICENSE.txt\n#pragma once\nstatic const unsigned char READ_FONT[] = {\n')
    for i in range(0, len(d), 32): h.write(','.join(map(str, d[i:i + 32])) + ',\n')
    h.write('};\n')
os.makedirs(sys.argv[3] + '/third_party/inter', exist_ok=True)
open(sys.argv[3] + '/third_party/inter/LICENSE.txt', 'wb').write(z.read('LICENSE.txt'))
print(len(d), 'bytes')
