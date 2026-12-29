"""Native pixel sprites for Pip's listening room. All end points inclusive."""
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).parent
ink = '#271920'
gold = '#efb762'
plum = '#9d5874'
rose = '#d88694'
wine = '#61364e'

# Button-tufted cushion. The paws sit on the tenth row, behind the piping.
pillow = Image.new('RGBA', (64, 17))
p = ImageDraw.Draw(pillow)
p.polygon([(0, 5), (2, 2), (6, 1), (13, 2), (24, 0), (41, 0), (52, 2),
           (59, 1), (63, 3), (63, 7), (61, 10), (62, 13), (59, 15),
           (53, 14), (46, 16), (17, 16), (10, 14), (4, 15), (1, 13),
           (2, 10), (0, 8)], ink)
p.polygon([(2, 5), (5, 3), (13, 4), (24, 2), (40, 2), (51, 4), (59, 3),
           (61, 4), (61, 7), (59, 10), (60, 13), (53, 12), (46, 14),
           (17, 14), (10, 12), (3, 13), (4, 10), (2, 8)], wine)
p.ellipse((3, 3, 60, 12), plum)
p.line([(2, 6), (4, 4), (8, 4), (14, 6), (18, 5)], rose)
p.line([(3, 8), (7, 10), (21, 12), (43, 12), (56, 10), (60, 8)], gold)
for x in (8, 55):
    p.line((x - 2, 6, x + 2, 8), wine)
    p.line((x - 2, 8, x + 2, 6), wine)
    p.point((x, 7), gold)
pillow.save(ROOT / 'cushion.png')

# Diamond border, tassels and two little paw prints. Draw at half display size.
rug = Image.new('RGBA', (104, 76))
r = ImageDraw.Draw(rug)
for y in range(6, 70, 2):
    r.line((0, y, 103, y), '#bf9068' if y % 4 else '#936351')
for inset, colour in enumerate([ink, '#ae7257', '#e4af73', wine, '#754053',
                                wine, '#ca885e', '#512e40', '#634052']):
    i = inset
    r.polygon([(4+i, 4+i), (7+i, 1+i), (96-i, 1+i), (99-i, 4+i),
               (99-i, 71-i), (96-i, 74-i), (7+i, 74-i), (4+i, 71-i)], colour)
for y in range(10, 66, 4):
    for x in range(14 + y % 8, 90, 8):
        r.line((x, y, x+1, y), '#724656')
def diamond(x, y):
    r.polygon([(x-2, y), (x, y-1), (x+2, y), (x, y+1)], '#d99c70')
    r.point((x, y), wine)
for x in range(11, 96, 9):
    diamond(x, 5)
    diamond(x, 70)
for x in (8, 95):
    for y in range(10, 70, 8):
        diamond(x, y)
for x in (21, 82):
    for dx, y in [(-4, 49), (-2, 47), (1, 47), (3, 49)]:
        r.rectangle((x+dx, y, x+dx+1, y+1), '#bb786f')
    r.ellipse((x-3, 50, x+3, 54), '#bb786f')
r.ellipse((27, 58, 77, 64), '#452a39')
rug.save(ROOT / 'rug.png')

# A transparent parquet repeat so the desktop palette supplies the wood colour.
floor = Image.new('RGBA', (144, 72))
f = ImageDraw.Draw(floor)
for j, x in enumerate((23, 94, 49)):
    y = j * 24
    f.line((0, y, 143, y), '#1b121520')
    f.line((0, y+1, 143, y+1), '#efbd9312')
    f.line((x, y, x, y+23), '#24151826')
    f.line((x+1, y+1, x+1, y+23), '#efbd9311')
    for dx, dy, w in [(7, 5, 25), (39, 16, 16), (49, 18, 28), (99, 7, 12)]:
        u = (x+dx) % 144
        f.line((u, y+dy, u+w, y+dy), '#efbd930b')
floor.save(ROOT / 'floor.png')

# Walnut bookshelf monitors. QML places the live meter in the cone centre.
for sub in (False, True):
    width = 40 if sub else 32
    cx, cy, radius = (20, 20, 14) if sub else (16, 26, 10)
    box = Image.new('RGBA', (width, 40))
    b = ImageDraw.Draw(box)
    b.rectangle((3, 36, width-4, 39), ink)
    b.rectangle((0, 0, width-1, 37), ink)
    b.rectangle((1, 1, width-2, 35), '#9d573b')
    b.rectangle((2, 1, width-3, 3), '#d18a54')
    b.line((1, 1, width-3, 1), '#efb779')
    b.line((1, 2, 1, 34), '#d98a52')
    b.rectangle((3, 4, width-4, 35), '#412931', outline=ink)
    for x in (5, width-6):
        for y in (6, 33):
            b.point((x, y), '#dfad72')
    def cone(y, size):
        for i, colour in enumerate([ink, '#ca9463', '#795449', ink, '#625462', '#504250']):
            if i == size:
                break
            d = size - i
            b.ellipse((cx-d, y-d, cx+d-1, y+d-1), colour)
        b.ellipse((cx-size//2, y-size//2, cx+size//2-1, y+size//2-1), ink)
    if not sub:
        cone(10, 5)
        b.rectangle((15, 9, 16, 10), '#ead2a2')
    cone(cy, radius)
    box.save(ROOT / ('woofer.png' if sub else 'monitor.png'))
