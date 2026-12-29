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
