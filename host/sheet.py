# Joins the harness screenshots into contact sheets: python -I sheet.py <ppm dir> <out dir> [name filter...]
import glob, os, sys
from PIL import Image

src, out, names = sys.argv[1], sys.argv[2], sys.argv[3:]
files = [f for f in sorted(glob.glob(src + '/*.ppm')) if not names or any(n in os.path.basename(f) for n in names)]
ims = [Image.open(f).convert('RGB') for f in files]


def sheet(group, cols, width, tag):
    for k in range(0, len(group), cols * 3):
        part = group[k:k + cols * 3]
        h = part[0].height * width // part[0].width
        s = Image.new('RGB', (cols * (width + 6), ((len(part) + cols - 1) // cols) * (h + 6)), (90, 0, 0))
        for i, m in enumerate(part):
            s.paste(m.resize((width, h), Image.LANCZOS), ((i % cols) * (width + 6), (i // cols) * (h + 6)))
        s.save(f'{out}/{tag}{k // (cols * 3)}.png')


sheet([i for i in ims if i.width > i.height], 2, 960, 'land')
sheet([i for i in ims if i.width <= i.height], 4, 480, 'port')
print(len(ims), 'screenshots')
