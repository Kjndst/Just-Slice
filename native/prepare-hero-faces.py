"""Original game-ready transparent expression atlases, based on the owner-approved chibi concept.
Coordinates match the existing fruit atlas. Supersampled offline; no runtime drawing of facial details."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
import math
ROOT=Path(__file__).parent; OUT=ROOT/"assets"; N=256; S=5.12
DARK="#55152e"; INK="#331429"; WHITE="#fff6eb"
def pt(p):return tuple(round(v*S) for v in p)
def bez(a,b,c,d,n=24):
    return [tuple((1-t)**3*a[k]+3*(1-t)**2*t*b[k]+3*(1-t)*t*t*c[k]+t**3*d[k] for k in (0,1)) for t in (i/n for i in range(n+1))]
def shape(d,points,fill):d.polygon([pt(p) for p in points],fill=fill)
def curve(d,points,color,width=1):
    d.line([pt(p) for p in points],fill=color,width=max(1,round(width*S)),joint="curve")
def oval(d,x,y,w,h,color):
    d.ellipse([pt((x-w,y-h)),pt((x+w,y+h))],fill=color)
def heart(d,x,y,r,color):
    p=bez((x,y+r),(x-2*r,y-r),(x-r,y-1.7*r),(x,y-r*.4))+bez((x,y-r*.4),(x+r,y-1.7*r),(x+2*r,y-r),(x,y+r));shape(d,p,color)
def droplet(d,x,y,scale=1):
    p=bez((x,y-4*scale),(x-1.1*scale,y-1.5*scale),(x-3*scale,y+1.8*scale),(x,y+3*scale))+bez((x,y+3*scale),(x+2.8*scale,y+2*scale),(x+1.4*scale,y-.9*scale),(x,y-4*scale))
    shape(d,p,"#d4f6ff");oval(d,x-.5*scale,y+.15*scale,.52*scale,1.15*scale,"#ffffff")
def star(d,x,y,r,c):
    shape(d,[(x+math.cos(i*math.pi/5-math.pi/2)*r*(1 if i%2==0 else .4),y+math.sin(i*math.pi/5-math.pi/2)*r*(1 if i%2==0 else .4)) for i in range(10)],c)
def eyes(im,d,mode):
    for j,x in enumerate((34.5,65.5)):
        side=1 if j==0 else -1;y=52.8
        if mode in ("squeezed","laugh","blink"):
            if mode=="squeezed":
                curve(d,[(x-side*9,y-6),(x+side*6,y),(x-side*8,y+5)],INK,3.15)
                curve(d,bez((x-side*9,y-12),(x-side*3,y-10),(x+side*3,y-9),(x+side*8,y-8)),DARK,1.45)
            else:
                curve(d,bez((x-10,y+2),(x-4,y-8),(x+4,y-8),(x+10,y+1)),INK,3.0)
                if mode=="laugh":curve(d,[(x-side*9,y+1),(x-side*12,y-1)],INK,1.8)
            continue
        w=10.4;top=8.5 if mode in ("happy","wow","dizzy","wild","heart") else 4.5
        bottom=7.1
        a=(x-w,y+side*.5);b=(x+w,y-1.0)
        topedge=bez(a,(x-w*.60,y-top*1.8),(x+w*.58,y-top*1.28),b)
        lower=bez(b,(x+w*.59,y+bottom*1.4),(x-w*.65,y+bottom*1.2),a)
        poly=topedge+lower
        shape(d,poly,WHITE)
        if mode=="dizzy":
            spiral=[(x+math.cos(i*.22+j*.7)*i*.081,y+math.sin(i*.22+j*.7)*i*.081) for i in range(87)]
            curve(d,spiral,INK,1.6)
        else:
            ix=x+(side*1.1 if mode=="wild" else 0);iy=y+(-2.1 if mode=="wild" else .25)
            iris=Image.new("RGBA",im.size);di=ImageDraw.Draw(iris)
            oval(di,ix,iy,5.5 if mode!="wild" else 3.0,7.0 if mode!="wild" else 3.5,"#812047")
            for k in range(12):
                f=k/12;oval(di,ix,iy+1.7*f,4.9-1.8*f,6.1-2*f,(152+int(f*90),28+int(f*95),65+int(f*73),255))
            oval(di,ix,iy-.3,2.75 if mode!="wild" else 1.65,4.1 if mode!="wild" else 2,INK)
            if mode=="heart":heart(di,ix,iy-1,3.4,"#ffb8e4")
            else:
                oval(di,ix-1.8,iy-3.0,2.1,1.8,"#fffdf7")
                oval(di,ix+1.8,iy+3.2,.85,.8,"#ffd4b9")
                if mode=="wow":star(di,ix+.8,iy+1,2.0,"#fff4a8")
            mask=Image.new("L",im.size);dm=ImageDraw.Draw(mask);shape(dm,poly,255)
            im.paste(iris,(0,0),Image.composite(iris.getchannel("A"),Image.new("L",im.size),mask))
        curve(d,topedge,INK,2.6);curve(d,lower,"#6c1835",.72)
        shape(d,[a,(x-w-side*3.6,y-3.6),(x-w*.73,y-4),(x-w*.52,y-5)],INK)
        # Eyebrows are asymmetric and move with expression, rather than frozen circles.
        brow_y=y-14 if mode in ("wow","wild") else y-12
        inner=brow_y+(3 if mode=="dizzy" else -1)
        curve(d,bez((x-side*8,brow_y+1),(x-side*2,brow_y-3),(x+side*4,inner),(x+side*8,inner+1)),DARK,1.45)
def pom_face(mode):
    im=Image.new("RGBA",(512,512));d=ImageDraw.Draw(im)
    blush=Image.new("RGBA",im.size);b=ImageDraw.Draw(blush)
    for x in (29,71):oval(b,x,64,9.6,5.4,(255,120,150,175))
    im.alpha_composite(blush.filter(ImageFilter.GaussianBlur(9)))
    for x in (26,31,67,72):curve(d,[(x-1.5,62),(x+1.5,65.3)],(255,214,191,125),.75)
    eyes(im,d,mode)
    # Mouth has dark depth, teeth, tongue, contour and individual expression shape.
    if mode=="blink":
        curve(d,bez((40,72),(46,79),(55,79),(61,70)),DARK,2.1)
    else:
        h=10 if mode in ("laugh","heart","wild","wow") else 7 if mode in ("happy","dizzy") else 4.7
        w=13 if mode in ("laugh","heart","wild") else 9.5 if mode!="wow" else 7.5
        y=71.5
        upper=bez((50-w,y-h*.50),(45,y-h*.80),(55,y-h*.75),(50+w,y-h*.62))
        bottom=bez((50+w,y-h*.62),(50+w*.80,y+h*1.38),(50-w*.59,y+h*1.50),(50-w,y-h*.50))
        mouth=upper+bottom
        shape(d,mouth,INK)
        tongue=bez((50-w*.71,y+h*.14),(48,y-h*.05),(56,y-h*.10),(50+w*.72,y+h*.14))+bez((50+w*.72,y+h*.14),(55,y+h*1.03),(44,y+h*1.02),(50-w*.71,y+h*.14))
        shape(d,tongue,"#ee6b82")
        teeth=bez((50-w*.8,y-h*.49),(46,y-h*.53),(55,y-h*.67),(50+w*.8,y-h*.52))+bez((50+w*.8,y-h*.52),(56,y-h*.08),(45,y-h*.05),(50-w*.8,y-h*.49))
        if mode!="dizzy":shape(d,teeth,WHITE)
        curve(d,mouth,DARK,.9)
    if mode in ("heart","wild","dizzy"):
        droplet(d,57,82,1.0 if mode=="wild" else .69)
        droplet(d,25,65,.65);droplet(d,76,65,.57)
    if mode=="squeezed":droplet(d,24,58,.75);droplet(d,77,61,.75)
    return im.resize((N,N),Image.Resampling.LANCZOS)
def durian_face(mode):
    im=Image.new("RGBA",(512,512));d=ImageDraw.Draw(im)
    glow=Image.new("RGBA",im.size);g=ImageDraw.Draw(glow)
    for x in (33,67):oval(g,x,49,14,8,(255,60,25,190))
    im.alpha_composite(glow.filter(ImageFilter.GaussianBlur(13 if mode else 8)))
    for j in range(2):
        x=34 if j==0 else 66;side=1 if j==0 else -1
        P=[(x-side*12,43),(x+side*13,52),(x+side*4,58),(x-side*7,54)]
        shape(d,P,"#32121a");shape(d,[(x-side*9,46),(x+side*9,52),(x+side*3,55),(x-side*5,52)],"#ff6036" if not mode else "#ffdb7a")
        oval(d,x+side*2,51,1.6,3,"#fff3c1")
        curve(d,[(x-side*12,40),(x+side*12,49)],"#402321",2.7)
    w=19 if mode else 14;h=11 if mode else 8
    a=(50-w,66);b=(50+w,66)
    mouth=bez(a,(44,62),(57,62),b)+bez(b,(66,80+h*.4),(34,83+h*.4),a);shape(d,mouth,"#38191c")
    for j in range(6):
        x=50-w+4+j*(2*w-8)/5
        shape(d,[(x-2,66.1),(x+2,66.1),(x,72+(j%2)*2)],"#ffe6a4")
    for j in range(4):
        x=50-w*.58+j*w*.39;shape(d,[(x-2,77),(x+2,77),(x,72)],"#ffdfa1")
    return im.resize((N,N),Image.Resampling.LANCZOS)
modes=("happy","blink","squeezed","dizzy","heart","wild","laugh","wow")
atlas=Image.new("RGBA",(N*4,N*2))
for i,m in enumerate(modes):atlas.paste(pom_face(m),(i%4*N,i//4*N))
atlas.save(OUT/"pom-faces.png",optimize=True)
atlas=Image.new("RGBA",(N*2,N))
for i in range(2):atlas.paste(durian_face(i),(i*N,0))
atlas.save(OUT/"durian-faces.png",optimize=True)
print("8 original pomegranate face sprites + 2 durian face sprites baked.")
