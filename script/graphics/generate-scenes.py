"""Deterministic scene paintings and transparent stickers. Run from repository root with Pillow and NumPy."""
from pathlib import Path
from random import Random
import math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageColor

OUT = Path('res/noctwade')
W,H = 1280,800
Y,X = np.mgrid[:H,:W].astype('float32')
rng = Random(8291)
npgen = np.random.default_rng(42)


def rgb(code):
    return np.array(ImageColor.getrgb(code),dtype='float32')


def gradient(stops):
    result = np.zeros((H,W,3), np.float32)
    yy, colors = zip(*stops)
    for i,channel in enumerate(zip(*(rgb(c) for c in colors))):
        result[:,:,i] = np.interp(Y, yy, channel)
    return result


def noise(sx,sy):
    sample = Image.fromarray(npgen.normal(0,1,(sy,sx)).astype('float32'))
    return np.asarray(sample.resize((W,H),Image.Resampling.BICUBIC))


def cloud(sx,sy):
    return sum(noise(sx*2**i,sy*2**i)*.59**i for i in range(6))


def to_image(pixels):
    return Image.fromarray(pixels.clip(0,255).astype('uint8'))


def save(img, name, grain=1.0):
    pixels = np.asarray(img).astype('float32')
    if grain:
        pixels += npgen.normal(0,grain,(H,W,1))
    to_image(pixels).save(OUT/(name+'.jpg'),quality=92,optimize=True,subsampling=0)


def stars(img, count, color, limit=H):
    pen=ImageDraw.Draw(img, 'RGBA')
    for i in range(count):
        x,y=rng.randint(0,W-1),rng.randint(0,limit-1)
        ink=(*color, rng.randint(55,225))
        if i%53==0:
            r=rng.randint(3,7)
            pen.line((x-r,y,x+r,y),ink); pen.line((x,y-r,x,y+r),ink)
            pen.ellipse((x-1,y-1,x+1,y+1),(255,255,255,255))
        elif i%6==0: pen.rectangle((x,y,x+1,y+1),ink)
        else: pen.point((x,y),ink)


def profile(control, roughness):
    x,y=zip(*control)
    result=np.interp(np.arange(W),x,y)
    for k in range(8):
        n=6*2**k
        result+=np.interp(np.arange(W),np.linspace(0,W,n),npgen.normal(0,roughness*.65**k,n))
    return result.astype(int)


def fill_profile(img, line, color, edge=H):
    ImageDraw.Draw(img,'RGBA').polygon(list(enumerate(line.tolist()))+[(W,edge),(0,edge)],color)


def pine(d,x,y,h,c):
    x,y,h=map(int,(x,y,h)); tip=y-h
    d.line((x,tip,x,y), c, max(1,h//33))
    for k in range(1,22):
        cy=tip+k*h//26
        for side in (-1,1):
            end=x+int(k*h/150*rng.uniform(.66,1.3))*side
            d.polygon([(x,cy-h//10),(end,cy+h//16),(x,cy+h//46)],c)
            d.line((x,cy,end+side*2,cy+h//13),c)


def cosmic():
    sky=gradient([(0,'#110e23'),(380,'#271340'),(H,'#120d21')])
    fog=cloud(5,4)
    nebula=np.exp(-((Y+.47*X-665+fog*33)/164)**2)
    sky+=((.62+fog*.21)*nebula)[:,:,None]*rgb('#8343a4')
    sky+=np.exp(-((Y+.47*X-670+fog*20)/33)**2)[:,:,None]*rgb('#391858')
    img=to_image(sky); stars(img,1950,(251,228,255))
    sky=np.asarray(img).astype('float32')
    # Low, rim-lit planet with a weather system and a very thin upper atmosphere.
    dist=np.hypot(X-350,Y-1930)-1410
    inside=dist<0
    belts=cloud(9,65)
    land=rgb('#100e21')+np.maximum(0,(1+dist/205))[:,:,None]**3*(rgb('#714297')+belts[:,:,None]*rgb('#160f20'))
    sky[inside]=land[inside]
    sky+=np.exp(-abs(dist)/8)[:,:,None]*rgb('#bd94fa')+np.exp(-abs(dist)/54)[:,:,None]*rgb('#502588')
    img=to_image(sky)
    for cx,cy,r in [(1025,232,63),(232,349,21)]:
        planet=np.hypot(X-cx,Y-cy)
        shadow=np.hypot(X-cx+6*r/10,Y-cy+8*r/10)
        sphere=np.asarray(img).astype('float32')
        tone=rgb('#1d1333') + np.maximum(0,1-shadow/(1.55*r))[:,:,None]**2*rgb('#c481ee')
        tone+=np.exp(-abs(planet-r)/3)[:,:,None]*rgb('#604196')
        sphere[planet<r]=tone[planet<r]
        img=to_image(sphere)
    d=ImageDraw.Draw(img,'RGBA')
    for x,y in [(320,140),(873,310),(770,180),(250,292)]:
        for k in range(110):d.line((x+k*1.6,y-k*.64,x+(k+1)*1.6,y-(k+1)*.64),(255,205,252,int(185*(1-k/110))))
    save(img,'orbit')


def paper():
    base=gradient([(0,'#f6efe0'),(360,'#faf4e9'),(660,'#ddd6bd'),(H,'#efe6d6')]); base+=cloud(8,25)[:,:,None]*2.7
    img=to_image(base)
    # An ink print in four washes, with dry-brush edges and a separate interactive sun drawn by the client.
    d=ImageDraw.Draw(img,'RGBA')
    for i in range(145):
        x=rng.randint(300,1200);y=rng.randint(260,420)
        d.line((x,y,x+rng.randint(18,255),y),'#f8f2e5ad',rng.randint(1,3))
    for k,(ink,pts) in enumerate([
        ('#c7c6b6',[(0,325),(217,235),(323,335),(420,290),(790,470),(1050,320),(1280,340)]),
        ('#98a39a',[(0,280),(190,418),(272,395),(590,562),(800,447),(1060,392),(1240,316)]),
        ('#586d66',[(0,345),(225,482),(330,565),(610,680),(841,530),(1280,407)]),
        ('#29433f',[(0,480),(180,520),(500,711),(841,627),(1038,485),(1280,481)])]):
        ridge=profile(pts,21)
        layer=Image.new('RGB',(W,H),'white');fill_profile(layer,ridge,ink)
        wash=cloud(6,21)*.085
        alpha=np.clip((1.1-(Y-ridge)/177+wash)*(Y>=ridge),0,1)
        img=Image.composite(layer,img,Image.fromarray((alpha*255).astype('uint8')))
        d=ImageDraw.Draw(img,'RGBA')
        if k>=2:
            for i in range(270):
                x=rng.randint(0,W-1)
                pine(d,x,ridge[x]+4,rng.randint(9,35),ink+'b0')
    d=ImageDraw.Draw(img,'RGBA'); ink='#233932'
    # Five-storied pagoda on the eastern bank.
    x,y=1035,408
    d.line((x,245,x,310),ink,4)
    for t in range(6):d.ellipse((x-4,267+t*5,x+4,269+t*5),ink)
    for level in range(5):
        cy=y+level*38-105; span=41+level*7
        d.rectangle((x-span*.49,cy+21,x+span*.49,cy+61),ink)
        for dx in [-14,0,14]:d.rectangle((x+dx-3,cy+34,x+dx+3,cy+44),'#b9b4a1')
        for s in (-1,1):
            d.polygon([(x,cy-5),(x+s*span*.44,cy+14),(x+s*span,cy+20),(x+s*span*1.17,cy+14),(x+s*span,cy+27),(x,cy+32)],ink)
        d.line((x-span*.9,cy+29,x+span*.9,cy+29),ink,3)
    ridge=profile([(0,562),(140,648),(380,740),(740,773),(921,622),(1075,501),(1280,455)],15)
    fill_profile(img,ridge,'#223b36');d=ImageDraw.Draw(img,'RGBA')
    for i in range(65):
        x=rng.choice([rng.randint(0,214),rng.randint(1100,1279)])
        pine(d,x,ridge[x]+8,rng.randint(25,190),ink)
    for cx,cy,r in [(620,177,20),(662,145,14),(702,173,10),(588,146,10),(565,190,8)]:
        d.line((cx-r,cy-r*.4,cx-3,cy-2,cx,cy+5,cx+3,cy-2,cx+r,cy-r*.55),ink,3)
    save(img,'ink',3.3)


def ember():
    sky=gradient([(0,'#1d101f'),(240,'#702247'),(475,'#fd6341'),(555,'#ffb15e'),(580,'#31172b'),(H,'#150f1a')]);
    sky+=cloud(3,26)[:,:,None]*np.exp(-((Y-308)/178)**2)[:,:,None]*rgb('#0e0704')
    img=to_image(sky); stars(img,350,(255,213,167),240)
    d=ImageDraw.Draw(img,'RGBA')
    for y in range(86,515):
        r=int(math.sqrt(max(0,215**2-(300-y)**2)))
        if y>315 and (y-315)%23<1+(y-315)/14: continue
        d.line((640-r,y,640+r,y),(255,int(226-(y-86)*.33),105))
    for i in range(45):
        x=rng.randint(0,1279);y=rng.randint(225,465)
        d.line((x,y,x+rng.randrange(290),y),(255,215,146,52),rng.randrange(1,4))
    for k in range(3):
        x=-28
        while x<W:
            w=rng.randint(21,46)+k*13
            top=int(555-(1.14-abs(x-640)/1350)*rng.randrange(28,92)-abs(640-x)*rng.uniform(.14,.57))
            if k==1: top+=50
            if k==2: top+=98
            top=min(562,top)
            ink=['#7b2c3b','#42182a','#1c111d'][k]; tint=['#dda06c','#b85346','#f87d4b'][k]
            d.rectangle((x,top,x+w,588),ink)
            d.rectangle((x+w//5,top-12,x+w*.7,top+5),ink)
            if rng.random()<.54:
                antenna=rng.randint(20,65);d.line((x+w//3,top,x+w//3,top-antenna),ink,2);d.point((x+w//3,top-antenna),'#fff9b8')
            d.line((x+(w if x<620 else 0),top,x+(w if x<620 else 0),552),tint,2)
            for xx in range(x+6,x+w-6,9):
                for yy in range(top+7,563,13):
                    if rng.random()<.31:d.rectangle((xx,yy,xx+4,yy+2),rng.choice([tint,'#ffe275','#d73e48']))
            x+=w+1
    for k in range(-19,20): d.line((640+k*42,590,640+k*223,H),(222,73,71,165),2)
    for j in range(15):
        y=590+round(j*j*1.52); d.line((0,y,W,y),(254,120,67,192-j*7),2)
    save(img,'dusk')


def arctic():
    sky=gradient([(0,'#06122c'),(280,'#0c2946'),(550,'#5385a3'),(H,'#13263c')])
    for z,col in [(0,'#35e6bd'),(1,'#5772dc'),(2,'#44e8e4')]:
        dy=Y-(302+50*z+79*np.cos(X*.006+z*.55)+37*np.sin(X*.011+z*2)+X*.074)-X*.015
        dust=noise(560,2)*.08+noise(68,2)*.19+noise(15,4)*.24
        band=np.exp(-abs(dy)/np.where(dy<0,129,20))*(.59+dust)
        sky+=band[:,:,None]*rgb(col)*(.78-z*.12)
    img=to_image(sky);stars(img,1000,(196,237,254),494)
    d=ImageDraw.Draw(img,'RGBA')
    for pts,col in [([(0,446),(200,366),(460,510),(805,415),(890,464),(1080,318),(1280,490)],'#3c5a79'),
                    ([(0,489),(87,416),(398,593),(630,478),(818,556),(1140,401),(1280,420)],'#203752')]:
        line=profile(pts,30);fill_profile(img,line,col);d=ImageDraw.Draw(img,'RGBA')
        for x in range(0,W,2):
            y=line[x]; l=int(max(0,540-y)*rng.uniform(.18,.48)); d.line((x,y,x+l*.5,y+l),(154,220,239,125 if (x==0 or line[x]<line[x-1]) else 41),2)
    line=profile([(0,610),(360,634),(630,576),(1057,565),(1280,500)],12);fill_profile(img,line,'#0e2031');d=ImageDraw.Draw(img,'RGBA')
    for i in range(580):
        x=rng.randrange(W);pine(d,x,line[x]+10,rng.randint(16,54),'#0e2031')
    for i in range(64):
        x=rng.choice([rng.randint(0,290),rng.randint(990,W-1)])
        pine(d,x,rng.randint(700,834),rng.randint(129,405),'#081021')
    d.polygon([(0,649),(288,701),(441,712),(756,697),(980,663),(1280,633),(W,H),(0,H)],'#0a1221')
    save(img,'aurora')


def stickers():
    for n in ('astro','fox','kitten'):
        im=Image.new('RGBA',(480,480)); d=ImageDraw.Draw(im); dark='#15182d'; light='#edf6ff'
        if n=='astro':
            # Space traveller with a scarf and a mirrored visor.
            for s in (-1,1):
                x=240+s*54
                d.rounded_rectangle((x-43,355,x+43,444),32,'#a9b5ed',dark,12)
                d.rounded_rectangle((x-47,393,x+47,451),22,light,dark,11)
                x=240+111*s
                d.ellipse((x-46,244,x+46,363),'#b1b8f2',dark,10)
                d.ellipse((x-40,296,x+40,363),light,dark,10)
            d.rounded_rectangle((142,214,338,389),60,'#c7d6fa',dark,12)
            d.rounded_rectangle((182,303,298,364),13,'#44528a',dark,9)
            for x,c in [(208,'#6beacc'),(236,'#ffc056'),(264,'#fa718d')]:d.ellipse((x-7,326,x+7,340),c)
            d.line((112,133,91,55),dark,12); d.ellipse((65,24,112,72),'#ff7977',dark,10)
            d.ellipse((69,29,411,307),light,dark,12)
            d.rounded_rectangle((97,102,382,272),73,'#5766a8',dark,11)
            d.rounded_rectangle((113,121,366,265),61,'#242549')
            d.arc((126,135,270,214),181,269,'#c9e6ff',11)
            for x in [201,285]:d.rounded_rectangle((x-9,171,x+9,212),9,'#83ecfe')
            d.polygon([(350,222),(356,239),(372,245),(356,249),(350,268),(345,249),(328,245),(345,239)],'#ffffec')
        else:
            f=n=='fox'; coat='#ef743e' if f else '#444468'; shade='#aa4329' if f else '#2c2d4d'; cream='#fff0cc' if f else '#c4bbdf'
            d.ellipse((48,270,384,445),shade,dark,11);d.ellipse((146,218,341,443),coat,dark,11);d.ellipse((188,289,295,426),cream)
            for x in [167,294]:d.ellipse((x-42,377,x+42,453),coat,dark,11)
            for s in (-1,1):
                tip=(240+156*s,31)
                d.polygon([(240+172*s,189),tip,(240+39*s,104)],coat,dark,13)
                d.polygon([(240+139*s,149),(240+147*s,73),(240+76*s,122)],'#fdaf8c')
            d.ellipse((64,87,416,336),coat,dark,11)
            if f:
                d.polygon([(88,202),(161,224),(239,264),(319,224),(393,202),(360,274),(240,313),(129,275)],cream)
            for x in [172,308]:
                d.ellipse((x-18,175,x+18,222),dark);d.ellipse((x-8,180,x+4,193),'white')
                d.ellipse((x-42,239,x-8,252),'#fe8c86')
            d.polygon([(225,225),(255,225),(240,242)],dark)
            for x in [220,260]:d.arc((x-20,220,x+20,262),8,169,dark,6)
            d.polygon([(147,309),(228,342),(357,316),(336,356),(206,366)],'#fb6371' if not f else '#3da8a9',dark,8)
            if not f:
                d.ellipse((212,104,271,161),'#ffdb93');d.ellipse((225,94,283,150),coat)
        im.resize((320,320),Image.Resampling.LANCZOS).save(OUT/(n+'.png'),optimize=True)


if __name__=='__main__':
    cosmic(); paper(); ember(); arctic(); stickers()
