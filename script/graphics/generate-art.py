"""Draw Noctwade's source artwork. Optional: run from the project root with Pillow and NumPy.
The checked-in assets are sufficient to build the application. No network or fonts needed.
"""
from pathlib import Path
from random import Random

import numpy as np
from PIL import Image, ImageDraw

OUT = Path('res/noctwade')
PAPER = '#10130f'
# The original idle icon is the app identity, independent of status.
WHITE = '#d6dcd8'


def moon(size, badge=None):
    # The same horizon at all scales. Open up the counters for Windows' 16px tray.
    side = 1024
    small = size < 28
    im = Image.new('RGBA', (side, side))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((12, 12, 1011, 1011), radius=245, fill=WHITE)
    d.ellipse((154, 142, 868, 856), fill=PAPER)
    d.ellipse((425, 32, 932, 540), fill=WHITE)
    # Guide star in the negative space of the crescent.
    x, y = 677, 279
    r, a = (110, 43) if small else (108, 30)
    d.polygon([(x, y-r), (x+a, y-a), (x+r, y), (x+a, y+a),
               (x, y+r), (x-a, y+a), (x-r, y), (x-a, y-a)], fill=PAPER)
    d.rectangle((100, 617, 923, 890), fill=WHITE)
    for x, y, w, h in ([(128, 678, 768, 72), (320, 812, 384, 55)] if small else
                       [(120, 668, 784, 68), (296, 789, 432, 52)]):
        d.rounded_rectangle((x, y, x + w, y + h), h/2, fill=PAPER)
    if badge:
        # Four-pixel light with a dark rim at 16px, visible on either taskbar color.
        d.ellipse((680, 680, 1022, 1022), fill=PAPER)
        d.ellipse((723, 723, 979, 979), fill=badge)
    return im.resize((size, size), Image.Resampling.LANCZOS)


def brand():
    base = moon(256)
    base.save(OUT / 'NoctWadePC.png')
    for name, color in {'Running': '#c4f979', 'Connecting': '#ffbd57',
                        'Proxy': '#70ceff', 'Tun': '#c1a8ff'}.items():
        moon(256, color).save(OUT / (name + '.png'))
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    base.save(OUT / 'Noctwade.ico', sizes=[(i, i) for i in sizes],
              append_images=[moon(i) for i in sizes[:-1]])


def stamps():
    """One-bit scenery drawn on a 28px grid, tinted by the profile delegate."""
    strip = Image.new('RGBA', (8*28, 28))
    for i in range(8):
        plate = Image.new('L', (28, 28))
        pen = ImageDraw.Draw(plate)
        def line(*points, ink=255):
            pen.line(points, ink)
        def box(x1,y1,x2,y2,ink=255):
            pen.rectangle((x1,y1,x2,y2),ink)
        def star(x,y):
            line(x-1,y,x+1,y)
            line(x,y-1,x,y+1)
        def moon(x,y,r):
            pen.ellipse((x-r,y-r,x+r,y+r),255)
            pen.ellipse((x-r+3,y-r-2,x+r+3,y+r-2),0)
        def peak(x,y,half):
            pen.polygon([(x-half,20),(x,y),(x+half,20)],155)
            pen.polygon([(x-2,y+4),(x,y),(x+4,y+6),(x+1,y+4),(x,y+5)],255)
        def pine(x,y):
            for k in (0,3,7):
                pen.polygon([(x,y+k),(x-2-k//3,y+4+k),(x+2+k//3,y+4+k)],255)
            line(x,y,x,20)
        if i == 0:  # Snow pass
            moon(18,6,4); peak(19,12,8); peak(10,6,10); star(3,6)
        elif i == 1:  # Lighthouse
            moon(6,7,4); star(23,5)
            line(1,20,5,18,8,18,13,16,19,16,26,20,ink=145)
            pen.polygon([(13,19),(15,9),(17,9),(19,19)],255)
            box(13,9,19,10); line(14,8,14,6,16,4,18,6,18,8)
            line(13,6,19,6); line(16,3,16,5); box(16,16,16,19,0)
            line(15,13,17,13,ink=0); line(20,8,26,7,ink=175)
        elif i == 2:  # City
            moon(20,6,4); star(4,5)
            for a,b,w in [(1,14,4),(6,9,4),(11,5,4),(16,13,5),(22,15,4)]:
                box(a,b,a+w-1,20,185 if b>10 else 255)
                for y in range(b+2,20,3):
                    for x in range(a+1,a+w,2):
                        pen.point((x,y),0)
            line(12,5,12,2)
        elif i == 3:  # Forest
            pen.ellipse((10,4,20,14),175); star(24,7)
            peak(14,14,14); pine(6,5); pine(11,10); pine(22,9)
        elif i == 4:  # Observatory
            moon(5,6,4);star(23,6);star(12,3)
            pen.ellipse((8,8,22,22),220);box(6,15,24,16,0);box(6,16,24,20)
            line(15,8,11,14,ink=0);line(14,8,10,14,ink=0)
            box(17,18,19,20,0);box(7,9,13,10);line(6,8,6,11)
        elif i == 5:  # Bridge
            moon(14,6,4);star(24,5)
            for x in (4,21):
                box(x,7,x+1,19)
            line(0,14,5,8,9,12,12,13,15,13,18,12,22,8,27,14)
            for x,y in [(2,12),(7,10),(10,13),(13,14),(16,13),(19,11),(24,11)]:
                line(x,y,x,16,ink=170)
            box(0,16,27,17);line(3,19,6,19);line(20,19,23,19)
        elif i == 6:  # Sailboat
            moon(6,6,4);star(23,6)
            pen.polygon([(15,3),(15,15),(6,15)],255)
            pen.polygon([(17,7),(17,15),(23,15)],165)
            line(15,4,15,17);box(4,17,24,17);box(6,18,22,18);box(8,19,20,19)
        else:  # Islands
            pen.ellipse((8,4,20,16),255)
            pen.polygon([(0,11),(7,15),(10,15),(15,20),(0,20)],165)
            pen.polygon([(27,9),(21,14),(18,15),(14,20),(27,20)],190)
            line(10,15,19,15,ink=0);star(4,6);star(24,4)
        line(1,21,26,21);line(6,23,12,23,ink=150);line(15,23,21,23,ink=160)
        line(11,25,17,25,ink=210)
        stamp = Image.new('RGBA', (28,28), 'white')
        stamp.putalpha(plate)
        strip.paste(stamp, (i*28,0))
    strip.save(OUT / 'stamps.png', optimize=True)


def landscape():
    # Ink density plate, at 2x. The panel adds moving reflection strokes and sky marks.
    rng = Random(48911)
    w, h, shore = 1280, 720, 456
    x, y = np.meshgrid(np.arange(w), np.arange(h))
    def noise(step):
        return np.interp(x[0], np.arange(0, w+step, step),
                         [rng.uniform(-1, 1) for _ in range(0, w+step, step)])
    def ridge(points, rough):
        outline = np.interp(x[0], *zip(*points))
        for step in (51, 24, 11, 6, 3, 1):
            outline += noise(step) * rough * (step/24)**.64
        return outline.astype(int)
    # Keep the sky clear behind the clock; atmospheric light deepens toward the waterline.
    sky = (np.exp(-abs(y-shore)/125) * 114 + np.exp(-((y-345)/150)**2)*14)
    sky *= .54 + .46*np.exp(-((x-640)/420)**2)
    sky *= np.clip((y-15)/108, 0, 1)
    plate = Image.fromarray(sky.astype('uint8'))
    d = ImageDraw.Draw(plate)
    # Scattered strands of cloud: many small, perfectly horizontal typewriter strokes.
    for cx,cy,r in [(121,244,138), (250,315,200), (456,293,82), (1054,281,200), (1195,212,105)]:
        for _ in range(58):
            a = int(rng.gauss(cx, r*.39)); b = int(rng.gauss(cy, 7))
            length = rng.randrange(3, 55)
            if 0 <= a < w:
                d.line((a,b,a+length,b), int(sky[b,a])+rng.randint(2,12))
    # Small, distant alpine faces. Slope-dependent, broken contour cuts catch the light.
    ranges = [
        [(0,267),(60,218),(110,242),(152,234),(220,310),(304,265),(350,304),
         (398,281),(495,355),(626,390),(777,352),(906,273),(954,304),(1038,221),
         (1103,263),(1137,253),(1193,290),(1279,230)],
        [(0,282),(96,312),(134,288),(181,327),(219,319),(278,343),(345,332),
         (421,375),(545,394),(653,440),(854,356),(944,340),(988,310),(1059,313),
         (1167,252),(1279,306)],
        [(0,318),(71,335),(136,367),(230,370),(322,399),(379,402),(510,447),
         (635,453),(772,434),(871,397),(983,388),(1037,370),(1125,364),(1279,301)]]
    for layer, points in enumerate(ranges):
        line = ridge(points, [10, 7, 4][layer])
        for i, peak in enumerate(line):
            light = int((line[min(i+5,w-1)] - line[max(i-6,0)]) * (1 if i<640 else -1))
            value = [24, 11, 5][layer]
            d.line((i, peak, i, shore), value)
            if light > 0 and layer < 2:
                for j in range(min(65, light*3)):
                    if rng.random() < .32:
                        a = i + int(j*(.76 if i<640 else -.76))
                        if 0 <= a < w and line[a] <= peak+j:
                            d.line((a,peak+j,a+1,peak+j), value+int((1-j/68)*rng.randrange(4,23)))
        dots = np.array(plate).astype(float)
        mist = np.clip((y-line)/np.maximum(50, shore-line), 0, 1)**1.85
        dots += mist * [57, 48, 27][layer]
        plate = Image.fromarray(dots.astype('uint8'))
        d = ImageDraw.Draw(plate)
    # Pine silhouettes. Three overlapping peninsulas on each side.
    def pine(a,b,size,ink):
        d.line((a,b-size,a,b+3),ink,max(1, size//42))
        for dy in range(3,size,2):
            width = (dy*.14+1) * rng.uniform(.32,1.3)
            yy = b-size+dy
            for sign in (-1,1):
                k = rng.uniform(.7,1.2)
                d.line((a,yy,a+sign*width*k,yy+width*.62+1),ink,2)
    for side in (-1, 1):
        for length, ht, gap, value in [(488,62,0,12),(355,74,7,5),(218,61,17,1)]:
            length += rng.randrange(-24,23)
            heights = ridge([(0,ht),(length*.5,ht*.44),(length-24,3),(length,0)], 2.4)
            for i in range(length):
                a = i if side<0 else w-1-i
                b = shore+gap-int(heights[i])
                d.line((a,b,a,shore+gap),value)
                if rng.random() < .46:
                    pine(a,b, int((1-i/length)*rng.uniform(7, 44))+4, value)
            if gap==17:
                for a, size in [(9, 155), (39, 114), (57, 171), (86, 102), (119, 72), (146, 61)]:
                    pine(a if side<0 else w-1-a,shore+gap-int(heights[a]),int(size*rng.uniform(.8,1.25)),1)
    # Reflection with stepped offsets. Only horizontal strokes — no reflected UI or text.
    source = np.asarray(plate)
    lake = np.zeros_like(source)
    for row in range(h-shore):
        offset = int((1+row*.36)*rng.uniform(-1, 1))
        v = source[shore-1-int(row*.77)]
        lake[row+shore] = np.roll(v,offset)*rng.uniform(.36,.8)
    values = np.asarray(plate).copy()
    values[shore:] = np.minimum(values[shore:],lake[shore:])
    plate = Image.fromarray(values); d = ImageDraw.Draw(plate)
    for _ in range(2600):
        a, b = rng.randrange(w), rng.randrange(shore, h)
        d.line((a,b,a+rng.randrange(1, 22),b),rng.randrange(1,23))
    for _ in range(650):
        b = rng.randrange(shore, h)
        a = int(rng.gauss(w*.5, 59+(b-shore)*.21))
        d.line((a,b,a+rng.randrange(3, 27),b),rng.randrange(18,96))
    fade = np.clip((h-24-y)/208,0,1)**1.65
    values = np.array(plate)*fade
    # Ordered halftone. Each two-pixel dash is part of the landscape, not screen noise.
    bayer = np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])
    values = values*.70 + 12*np.floor((values*.30/12) + bayer[y%4,(x//2)%4]/16)
    Image.fromarray(values.astype('uint8')).save(OUT / 'night.png', optimize=True)


def mode_scenes():
    """Two 72x44 single-ink illustrations. Qt tints the ink with the mode state."""
    for name in ('tunnel', 'relay'):
        plate = Image.new('L', (72, 44))
        d = ImageDraw.Draw(plate)
        def star(x, y, bright=211):
            d.line((x-1, y, x+1, y), bright)
            d.line((x, y-1, x, y+1), bright)
        def pine(x, y):
            for i in range(3):
                k = y + i*3
                d.polygon([(x,k), (x-1-i,k+4), (x+1+i,k+4)], 105)
            d.line((x,y,x,y+13), 105)
        for x,y in [(17,11),(31,16),(40,5),(21,21),(55,7),(66,16),(11,6),(26,4),(60,20)]:
            d.point((x,y), 161)
        if name == 'tunnel':
            d.ellipse((26,6,34,14), 238)
            d.ellipse((29,4,36,11), 0)
            star(17,17); star(64,8)
            # Two ridges. A rim of moonlight separates the tunnel from the cliff.
            d.polygon([(0,33),(21,18),(26,22),(35,14),(51,33)], 53)
            d.polygon([(3,34),(24,30),(38,19),(49,8),(63,21),(71,14),(71,38)], 123)
            d.polygon([(37,21),(49,8),(43,19),(45,19),(40,24)], 203)
            d.polygon([(48,11),(62,21),(71,14),(71,35),(60,30),(49,16),(46,16)], 51)
            d.polygon([(53,19),(61,25),(64,21),(71,19),(71,35),(63,35)], 24)
            for x,y in [(21,26),(28,23),(65,24),(69,20)]:
                pine(x,y)
            for r, ink in ((12,29), (11,218), (10,121), (8,31), (7,0)):
                d.pieslice((47-r,31-r,47+r,31+r),180,360, ink)
                d.rectangle((47-r,31,47+r,36), ink)
            for x in (41,52):
                d.line((x,30,x,32), 247)
            d.rectangle((0,35,71,43), 42)
            d.polygon([(41,35),(53,35),(65,43),(12,43)], 3)
            d.line((41,35,12,43), 162); d.line((53,35,65,43), 162)
            d.line((46,36,44,37), 251); d.line((41,39,35,42), 195)
        else:
            star(23,8); star(62,6); star(35,19,133)
            # Rooftops and their lit windows, behind the mast.
            for x, y, w in [(0,33,12),(12,24,7),(20,30,4),(25,20,6),(32,27,7),
                            (40,32,8),(52,30,8),(59,23,5),(66,19,6)]:
                d.rectangle((x,y,x+w,43), 62)
                d.line((x,y,x+w,y), 105)
                for i in range(x+2,x+w,3):
                    for j in range(y+3,41,4):
                        d.line((i,j,i,j+1), 171 if (i*j)%5<2 else 12)
            d.line((28,17,28,20),142); d.line((68,15,68,19),164)
            d.polygon([(0,39),(23,33),(35,37),(51,30),(71,39),(71,43),(0,43)], 30)
            d.polygon([(36,43),(45,16),(49,16),(58,43)], 0)
            for r, ink in [(5,248),(9,188),(13,128)]:
                for start in [-45,135]:
                    d.arc((47-r,14-r,47+r,14+r), start,start+90, ink)
            d.ellipse((45,12,49,16), 255)
            d.line((47,16,40,41), 239); d.line((47,16,54,41), 239)
            d.line((43,27,52,34,40,41), 173); d.line((51,27,42,34,54,41), 173)
            d.line((42,27,52,27), 201); d.line((40,34,54,34), 189)
            d.rectangle((0,41,71,43), 69)
        # Fade out before the text; keep the near ridge and the highlights crisp.
        alpha = np.asarray(plate) * np.clip(np.arange(72)/38, 0, 1)**1.4
        img = Image.new('RGBA', plate.size, 'white')
        img.putalpha(Image.fromarray(alpha.astype('uint8')))
        img.save(OUT / (name+'.png'), optimize=True)


def controls():
    """Masks on a common 16-unit canvas; supersample the paths, not the finished bitmap."""
    s = 48
    for name in ('Commands','Menu','Console','Settings','Add','Groups','Filter','Refresh','Test'):
        alpha = Image.new('L', (16*s,16*s))
        d = ImageDraw.Draw(alpha)
        def circle(x,y,r,ink=255):
            d.ellipse((round(s*(x-r)),round(s*(y-r)),round(s*(x+r))-1,round(s*(y+r))-1), ink)
        def line(*points, width=1.6):
            d.line([(round(s*x),round(s*y)) for x,y in points], 255, round(s*width), joint='curve')
            for x,y in points:
                circle(x,y,width/2)
        if name == 'Commands':
            circle(6.6,6.6,5.6); circle(6.6,6.6,3.95,0)
            line((10.1,10.1),(14.3,14.3),width=1.8)
        elif name == 'Menu':
            for y in (3.5,8,12.5): line((1.8,y),(14.2,y))
        elif name == 'Console':
            line((2,3.5),(6.5,8),(2,12.5)); line((8.5,12.5),(14,12.5))
        elif name == 'Settings':
            for x,y in ((5.5,4.5),(10.5,11.5)):
                line((1.5,y),(14.5,y)); circle(x,y,2.8); circle(x,y,1.35,0)
        elif name == 'Add':
            line((2,8),(14,8)); line((8,2),(8,14))
        elif name == 'Groups':
            for y in (1.5,9.5):
                d.rounded_rectangle((s,s*y,s*15-1,s*(y+5)-1),s*1.5,outline=255,width=round(s*1.35))
                circle(4.5,y+2.5,.75)
        elif name == 'Filter':
            for x,y in ((1.8,3.5),(4,8),(6.5,12.5)): line((x,y),(16-x,y))
        elif name == 'Refresh':
            d.arc((s,1.25*s,14.5*s,14.75*s), 42,331,255,round(1.55*s))
            line((9.5,5.2),(13.6,5.2),(13.6,1.4))
        elif name == 'Test':
            d.polygon([(s*x,s*y) for x,y in [(9.6,.4),(1.6,9),(7.1,9),(6.4,15.6),(14.4,7),(8.9,7)]],255)
        for k in (1,2,3):
            mask = Image.new('RGBA',(16*k,16*k),'white')
            mask.putalpha(alpha.resize(mask.size, Image.Resampling.LANCZOS))
            suffix = '' if k==1 else f'@{k}x'
            mask.save(OUT / f'nw{name}{suffix}.png', optimize=True)


if __name__ == '__main__':
    brand()
    stamps()
    landscape()
    mode_scenes()
    controls()
