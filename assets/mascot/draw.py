"""Draw Pip on a 64-square pixel grid. Coordinates in pairs, end pixels inclusive."""
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).parent
INK = '#271920'
PALETTE = dict(k=INK, b='#61352c', r='#975035', t='#cb7844', a='#efac62',
               s='#edbf8b', c='#ffe3b4', w='#fff3d6', h='#fffcef',
               p='#633753', m='#985779', l='#d18ba1', g='#f9c458', y='#fff39c',
               d='#402937', n='#ef7c72', f='#ffac88', e='#422330')

def start():
    global im, pen
    im = Image.new('RGBA', (64,64))
    pen = ImageDraw.Draw(im)

def save(name):
    im.save(ROOT / (name + '.png'))

def poly(color, *xy):
    pen.polygon(xy, PALETTE[color])

def oval(color, *xy):
    pen.ellipse(xy, PALETTE[color])

def box(color, *xy):
    pen.rectangle(xy, PALETTE[color])

def line(color, *xy):
    pen.line(xy, PALETTE[color])

def pair(draw):
    """Paint both sides, sharing one set of coordinates."""
    global im, pen
    layer = im
    start()
    draw()
    layer.alpha_composite(im)
    layer.alpha_composite(im.transpose(Image.Transpose.FLIP_LEFT_RIGHT))
    im, pen = layer, ImageDraw.Draw(layer)

start()
poly('k',39,57, 46,50, 51,50, 54,47, 54,43, 57,40, 61,42, 63,46, 63,53, 60,57, 55,60, 46,61)
poly('r',41,57, 47,52, 53,51, 56,47, 56,43, 58,42, 61,46, 61,53, 58,56, 54,58, 45,59)
poly('t',45,55, 53,51, 56,47, 56,43, 58,42, 61,46, 60,51, 57,54, 52,55)
poly('c',53,51, 56,47, 56,43, 58,42, 61,46, 61,51, 59,49, 59,52, 56,50)
poly('w',55,48, 56,43, 58,42, 60,45, 60,48, 58,46, 58,48)
save('tail')

start()
def body():
    poly('k',32,41, 20,43, 15,50, 15,54, 12,57, 12,60, 15,63, 32,63)
    poly('r',32,44, 21,45, 17,51, 17,59, 32,61)
    poly('t',21,45, 17,51, 17,57, 23,57, 26,48)
    poly('s',32,48, 22,49, 24,52, 22,53, 26,55, 25,57, 30,61, 32,61)
    poly('w',32,50, 24,50, 27,53, 25,53, 29,56, 27,57, 32,60)
    poly('k',20,43, 20,48, 23,51, 31,53, 32,43)
    poly('m',21,45, 22,48, 25,50, 32,51, 32,45)
    oval('k',13,53, 26,63)
    oval('c',15,55, 24,61)
    oval('w',16,55, 23,60)
    line('b',18,59, 18,61)
    line('b',22,59, 22,61)
pair(body)
# Brass tag with an eighth note
oval('k',26,48,37,59)
oval('t',28,49,35,57)
oval('g',28,49,35,56)
line('y',29,51,30,50,33,50)
line('d',30,54,32,54,32,51,34,51)
box('d',30,54,32,55)
save('body')

start()
def ears():
    poly('k',24,11, 19,8, 14,4, 9,4, 5,7, 3,13, 0,20, 0,25, 2,24, 1,29,
         3,34, 6,36, 10,34, 17,23)
    poly('b',21,12, 16,8, 12,6, 9,6, 7,8, 5,14, 2,21, 4,20, 3,28, 5,32, 10,30, 16,21)
    poly('r',21,12, 16,8, 12,6, 9,6, 7,8, 5,14, 2,21, 5,18, 4,25, 9,21, 12,16, 14,20)
    poly('t',19,10, 14,7, 12,6, 9,6, 7,9, 5,15, 10,12, 8,16, 13,13, 15,16)
    line('a',8,9,10,7,12,7,15,8)
    line('b',8,21,11,16,12,16)
pair(ears)
save('ears')

start()
# Padded headband
oval('k',9,1,54,45)
oval('p',11,3,52,42)
oval('m',12,3,51,40)
oval('l',14,3,49,36)
oval('p',14,5,49,39)
oval('k',14,7,49,43)
line('g',15,13,18,10,20,9)
line('g',43,9,45,10,48,13)
def fluff():
    poly('k',32,9, 23,10, 17,14, 13,21, 13,32, 10,36, 12,36, 9,40, 15,40,
         13,44, 19,44, 19,45, 27,49, 32,48)
    poly('s',32,11, 23,12, 18,16, 15,22, 15,34, 14,35, 16,35, 12,38, 19,38,
         16,42, 21,42, 22,44, 28,47, 32,47)
    poly('w',32,11, 23,12, 18,16, 15,22, 15,34, 14,35, 17,35, 14,37, 21,38,
         18,41, 23,41, 24,43, 29,45, 32,45)
    poly('h',32,33, 27,34, 25,38, 27,42, 32,44)
pair(fluff)
# Cinnamon eye patch, blaze and cockatoo curl
poly('t',15,30, 15,22, 19,15, 25,12, 30,15, 27,21, 28,26, 26,33, 22,35, 18,34)
poly('a',15,25, 15,22, 19,15, 25,12, 30,15, 27,21, 24,23, 19,22)
poly('k',19,16, 23,11, 28,9, 26,5, 33,6, 36,9, 43,7, 42,11, 45,13, 48,17, 37,14)
poly('s',21,17, 25,13, 31,10, 29,7, 34,9, 35,12, 41,9, 39,13, 43,14, 46,17,
     37,16, 34,19, 34,16, 26,20, 28,16)
poly('w',21,16, 25,12, 31,10, 29,7, 34,9, 35,12, 41,9, 39,13, 43,14, 46,17,
     37,15, 35,17, 35,14, 28,18, 30,14)
line('h',25,13,30,11,33,11)
def phones():
    poly('k',11,19, 15,18, 17,21, 17,35, 14,38, 10,37, 7,34, 6,25)
    box('d',10,22,15,34)
    box('p',12,20,14,35)
    line('l',13,20,14,20,15,22)
    poly('k',9,21, 12,22, 12,35, 10,37, 6,35, 5,32, 5,25)
    poly('m',9,23, 10,23, 10,34, 8,34, 7,32, 7,25)
    box('p',7,29,10,32)
    line('l',7,27,7,25,9,23)
    box('g',8,26,9,31)
    box('y',8,26,8,28)
pair(phones)
save('head')

def eye(x, y, kind):
    if kind == 'blink':
        box('e',x-3,y,x+3,y+1)
        return
    if kind in ('bliss','excited'):
        line('e',x-4,y+1,x-1,y-2,x+1,y-2,x+4,y+1)
        line('e',x-4,y+2,x-1,y-1,x+1,y-1,x+4,y+2)
        return
    if kind == 'sleepy':
        line('e',x-4,y,x-2,y+2,x+2,y+2,x+4,y)
        line('e',x-4,y-1,x-2,y+1,x+2,y+1,x+4,y-1)
        return
    oval('k',x-3,y-5,x+3,y+4)
    box('k',x-3,y-2,x+3,y+2)
    oval('b',x-2,y,x+2,y+3)
    line('a',x-1,y+3,x+1,y+3)
    if kind == 'muted':
        box('w',x-4,y-5,x+4,y-2) if x > 31 else box('t',x-4,y-5,x+4,y-2)
        box('e',x-4,y-2,x+4,y-1)
        box('h',x-2,y,x-1,y+1)
        return
    box('h',x-2,y-3,x,y-1)
    box('h',x+1,y+1,x+1,y+1)

def face(pose, blink=False):
    start()
    for x in (22,41):
        eye(x,29,'blink' if blink else pose)
        oval('f',x-4,34,x+3,36)
        line('n',x-1,34,x-2,36)
        line('n',x+2,34,x+1,36)
    if pose == 'worried':
        line('b',19,23,23,22,25,20)
        line('b',38,20,40,22,44,23)
    else:
        line('w',19,22,21,21,23,21)
        if pose != 'tilt':
            line('r',40,21,42,21,44,22)
    poly('k',29,33, 30,32, 33,32, 34,33, 32,35, 31,35)
    line('c',30,33,31,33)
    if pose == 'worried':
        line('b',28,40,30,38,33,38,35,40)
    elif pose in ('muted','sleepy'):
        oval('e',30,37,33,39)
    else:
        if pose in ('excited','bliss','idle','headset'):
            oval('e',28,36,35,42 if pose=='excited' else 41)
            oval('n',30,38,34,41 if pose=='excited' else 40)
            line('f',31,38,33,38)
        line('e',26,36,28,37,30,37,31,36,32,36,34,37,36,37,37,35)
    if pose == 'excited':
        for x,y in [(5,42),(58,5)]:
            poly('g',x,y-5,x+1,y-1,x+4,y,x+1,y+1,x,y+5,x-1,y+1,x-4,y,x-1,y-1)
            box('y',x,y-1,x,y+1)
        box('y',10,46,11,47)
    if pose == 'listening':
        oval('g',1,44,5,47)
        box('g',4,39,5,45)
        line('g',6,40,8,41,8,43)
        line('y',2,45,3,45)
    if pose == 'sleepy':
        for x,y in [(1,41),(6,37)]:
            line('c',x,y,x+3,y,x,y+3,x+3,y+3)
    if pose == 'tilt':
        line('b',39,21,41,19,43,19)
        line('b',39,22,41,20,43,20)
        line('g',1,40,2,39,5,39,6,40,6,42,4,43,4,44)
        line('g',2,40,5,40,5,42,3,43,3,44)
        box('y',3,46,4,47)
    if pose == 'bliss':
        poly('n',4,46,0,42,0,40,2,39,4,41,6,39,8,40,8,42)
        box('w',1,41,2,41)
    if pose == 'worried':
        poly('k',56,15,60,21,60,24,58,26,54,26,52,24,52,21)
        poly('c',56,17,59,22,58,24,54,24,53,22)
        box('h',55,21,56,22)
    if pose == 'headset':
        line('k',52,34,48,40,41,40)
        line('s',52,35,48,41,41,41)
        oval('k',38,38,44,42)
        line('g',40,39,42,39)
    save(pose + ('-blink' if blink else ''))

for pose in ('idle','listening','bliss','muted','sleepy','excited','tilt','worried','headset'):
    face(pose)
    if pose not in ('bliss','sleepy','excited'):
        face(pose, True)
