"""Original, editable vector cels for Kiem Hoa. Offline only: QtSvg -> PNG atlases.
Every frame is an SVG file, built from explicit paths and time/pose keyframes.
No generated image, embedded raster, web asset, SVG parser or Qt at game runtime.
"""
from pathlib import Path
import os, math, random, hashlib, json, io
os.environ.setdefault("QT_QPA_PLATFORM","offscreen")
from PySide6.QtGui import QGuiApplication,QImage,QPainter
from PySide6.QtCore import QByteArray,QRectF
from PySide6.QtSvg import QSvgRenderer
from PIL import Image,ImageDraw,ImageChops,ImageFilter
R=Path(__file__).resolve().parent; A=R/"assets"; S=R/"vector-cels"; S.mkdir(exist_ok=True)
APP=QGuiApplication([]); TAU=math.tau; manifest=[]
def f(v):return f"{v:.3f}"
def cl(v):return max(0,min(1,v))
def path(d,fill,stroke="none",w=1,extra=""):
    return f'<path d="{d}" fill="{fill}" stroke="{stroke}" stroke-width="{w}" stroke-linejoin="round" stroke-linecap="round" {extra}/>'
def ell(x,y,rx,ry,c,stroke="none",w=1,extra=""):
    return f'<ellipse cx="{f(x)}" cy="{f(y)}" rx="{f(rx)}" ry="{f(ry)}" fill="{c}" stroke="{stroke}" stroke-width="{w}" {extra}/>'
def circle(x,y,r,c,extra=""):return ell(x,y,r,r,c,extra=extra)
def group(body,transform="",extra=""):return f'<g transform="{transform}" {extra}>{body}</g>'
def grad(id,stops,x1="0%",y1="0%",x2="60%",y2="100%"):
    return f'<linearGradient id="{id}" x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}">'+''.join(f'<stop offset="{i/(len(stops)-1):.3f}" stop-color="{c}"/>' for i,c in enumerate(stops))+'</linearGradient>'
def radial(id,c,alpha=1):
    return f'<radialGradient id="{id}"><stop offset="0" stop-color="{c}" stop-opacity="{alpha}"/><stop offset=".45" stop-color="{c}" stop-opacity="{alpha*.52}"/><stop offset="1" stop-color="{c}" stop-opacity="0"/></radialGradient>'
def svg(body,defs=""):
    return '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><defs>'+defs+'</defs>'+body+'</svg>'
def render(name,body,n,defs=""):
    data=svg(body,defs).encode(); (S/(name+".svg")).write_bytes(data)
    r=QSvgRenderer(QByteArray(data)); assert r.isValid(),name
    im=QImage(n*2,n*2,QImage.Format.Format_RGBA8888);im.fill(0)
    p=QPainter(im);p.setRenderHint(QPainter.RenderHint.Antialiasing);r.render(p,QRectF(0,0,n*2,n*2));p.end()
    out=Image.frombytes("RGBA",(n*2,n*2),bytes(im.constBits())).resize((n,n),Image.Resampling.LANCZOS)
    assert out.getchannel("A").getbbox(),name
    return out
def atlas(name,frames,cols,n,pad=2):
    step=n+2*pad;out=Image.new("RGBA",(cols*step,math.ceil(len(frames)/cols)*step))
    for i,im in enumerate(frames):
        assert im.size==(n,n)
        out.paste(im,((i%cols)*step+pad,(i//cols)*step+pad))
    out.save(A/name,optimize=True)
    manifest.append(dict(file=name,frames=len(frames),cell=n,columns=cols,padding=pad,sha256=hashlib.sha256((A/name).read_bytes()).hexdigest()))
    return out
# Dry coconut: clean dark contour, hand-drawn curved fibres, coherent crack states.
coco="M48 9 C73 6 88 29 89 54 C91 78 74 92 51 93 C26 94 11 79 12 54 C12 31 26 12 48 9Z"
c=path(coco,"url(#coco)","#563321",2)
for k in range(11):
    x=20+k*5.8
    c+=path(f"M{f(x)} {f(22+abs(x-50)*.32)} Q{f(x-10)} 50 {f(x+2)} {f(81-abs(x-50)*.15)}","none",["#a86f45","#7e4a2d","#c38b55"][k%3],1.2,extra='opacity=".65"')
c+=path("M16 61 Q47 92 87 54 Q86 80 65 90 Q36 99 16 74Z","#633922",extra='opacity=".55"')+path("M23 39 Q28 23 41 22 Q44 27 34 31 Q28 35 23 39Z","#e8bb81")
for x,y,rr in [(39,23,3.5),(51,17,3.6),(62,26,3.4)]:c+=ell(x,y,rr,rr*.8,"#503020","#b78052",.7)
cracks=["M22 34 L34 40 L40 35 L49 50 L44 59 L60 73 L68 86","M49 50 L64 40 L70 43 L82 39 M44 59 L31 65 L24 77 M40 35 L46 24 L52 12"]
cocoFrames=[]
for i in range(3):
    b=c
    if i:
        for d in cracks[:i]:
            b+=path(d,"none","#462c24",3.1)+path(d,"none","#ffe4ac",.96,extra='transform="translate(.7 .45)"')
    cocoFrames.append(render("coconut-state-"+str(i),b,256,grad("coco",["#e5b87c","#b67b4a","#8b532f","#5b3724"])))
atlas("coconut-parts.png",cocoFrames,3,256)
# A flame aura is a collection of upward, sharp and curved tongues with a hollow
# middle. Each phase redraws their curves. No opaque circular sun, no expensive blur.
def aura(j):
    t=TAU*j/32;b=ell(50,60,46,38,"url(#glow)")
    for side in [-1,1]:
        for k in range(5):
            x=50+side*(17+4.4*k);base=79-1.3*k;h=39+24*math.sin((k+1)*.71)+8*math.sin(t+k*1.7+side*.8)
            tip=x+side*(6+4*math.sin(t*2+k));yt=max(3,base-h)
            d=f"M{f(x-side*10)} {f(base)} C{f(x+side*6)} {f(base-15)} {f(x-side*5)} {f(yt+17)} {f(tip)} {f(yt)} C{f(tip-side*5)} {f(yt+23)} {f(x+side*18)} {f(base-10)} {f(x+side*5)} {f(base+6)} Q50 98 {f(x-side*10)} {f(base)}Z"
            b+=path(d,["#f6a82d","#ffd653","#ffe690","#fff4bc","#ffdb57"][k],extra=f'opacity="{.28+.09*k:.2f}"')
    b+=path(f"M20 72 Q50 {f(101+3*math.sin(t))} 80 72 Q68 97 50 97 Q30 96 20 72Z","#fff1ac",extra='opacity=".77"')
    for k in range(4):
        yy=(j*2.7+k*19)%73+7;x=50+(-1 if k%2 else 1)*(28+5*math.sin(t+k))
        b+=path(f"M{f(x)} {f(yy+6)} l3 -10 l-1 7 l3 -1 l-5 8Z","#fffbd6",extra='opacity=".82"')
    return b
auras=[render(f"aura-{i:02}",aura(i),128,radial("glow","#ffbd4c",.24)) for i in range(32)]
atlas("fever-aura.png",auras,8,128)
# Effects are keyed vector cels with an intentional one-frame smear, hot core,
# widening fragmented speed streaks and delayed decay. Distinct material palette.
def burst(kind,j):
    t=j/31;fade=(1-t)**1.5;r=7+40*t**.65
    cols=[("#ee496c","#ffb35a"),("#c8db62","#f8ce75"),("#ffc956","#fff2b1")][kind]
    b=ell(50,50,12+34*t,12+34*t,"url(#glow)",extra=f'opacity="{fade:.3f}"')
    rng=random.Random(3121+kind)
    for k in range(18):
        a=k*TAU/18+rng.uniform(-.10,.10);rr=r*rng.uniform(.78,1.04);ll=(9+rng.random()*12)*(1-t)
        x=50+math.cos(a)*rr;y=50+math.sin(a)*rr
        # Torn, pointed streaks rather than circles/rings.
        tip=(x+math.cos(a)*ll,y+math.sin(a)*ll);nx=-math.sin(a)*2.6*fade;ny=math.cos(a)*2.6*fade
        d=f"M{f(x-nx)} {f(y-ny)} Q{f(x+math.cos(a)*ll*.55)} {f(y+math.sin(a)*ll*.55)} {f(tip[0])} {f(tip[1])} L{f(x+nx)} {f(y+ny)}Z"
        b+=path(d,cols[k%2],extra=f'opacity="{fade*.85:.3f}"')
    if j<8:
        s=6+2.6*j
        b+=path(f"M50 {f(50-s*1.65)} Q53 47 {f(50+s*1.8)} 50 Q53 53 50 {f(50+s*1.65)} Q47 53 {f(50-s*1.8)} 50 Q47 47 50 {f(50-s*1.65)}Z","#fff8d9",extra=f'opacity="{1-j/8:.3f}"')
    if j>=28:b+=circle(50,50,1.3,"#fff2b1",extra='opacity=".035"')
    return b
def slash(j):
    t=j/15;fade=(1-t)**1.5;w=1+9*math.sin(math.pi*cl(t+.08));y=50
    b=path(f"M4 70 Q51 {f(76-w)} 95 24 Q65 {f(70+w)} 4 70Z","#ffbb49",extra=f'opacity="{fade*.32:.3f}"')
    b+=path(f"M5 68 Q52 {f(64-w)} 96 24 Q62 {f(73+w*.55)} 5 68Z","#ffdc80",extra=f'opacity="{fade*.85:.3f}"')
    b+=path(f"M9 66 Q52 {f(60-w*.65)} 94 26 Q63 {f(68+w*.15)} 9 66Z","#fffdf0",extra=f'opacity="{fade:.3f}"')
    b+=path("M12 76 Q51 76 88 43","none","#fff0bd",.9,extra=f'opacity="{fade*.68:.3f}"')
    if j>=14:b+=circle(50,50,1.1,"#fff2b1",extra='opacity=".035"')
    return b
def crack(j):
    b="";paths=["M50 50 L39 43 L37 32 L26 24 L13 20","M50 50 L62 41 L70 28 L83 24","M50 50 L47 63 L57 75 L54 90","M50 50 L64 59 L79 64 L92 81"]
    for k,d in enumerate(paths):
        if j<k:continue
        # Frame progression reveals branches; matching path topology, no runtime path morph.
        pts=d.split(" L");d=" L".join(pts[:min(len(pts),2+(j-k)//2)])
        b+=path(d,"none","#493623",2.6)+path(d,"none","#f9da8e",.9,extra='transform="translate(.65 .5)"')
    return b
fx=[]
for kind in range(3):
    for j in range(32):fx.append(render(f"fx-burst-{kind}-{j:02}",burst(kind,j),96,radial("glow",["#ff708c","#ffde87","#ffcf60"][kind],.48)))
for j in range(16):fx.append(render(f"fx-slash-{j:02}",slash(j),96))
for j in range(8):fx.append(render(f"fx-crack-{j:02}",crack(j),96))
atlas("hero-fx.png",fx,8,96)
# Authored vector sword design and cross-section, used as runtime art direction.
(S/"trail-design.svg").write_text(svg(path("M4 73 C38 83 76 54 96 12 C85 60 45 88 4 73Z","#e4a74b",extra='opacity=".24"')+path("M4 73 C42 77 78 48 96 12 C85 57 43 84 4 73Z","#ffd877")+path("M5 73 C43 73 77 45 96 12 C82 54 43 79 5 73Z","#fffbe9")+path("M7 80 C43 88 77 66 92 35","none","#ffc95a",.8,extra='opacity=".7"')),encoding="utf8")
(R/"vector-asset-manifest.json").write_text(json.dumps({"source":"Original Kiem Hoa hand-authored SVG paths; offline QtSvg rasterization; no ImageGen","fps":30,"pivot":[50,50],"assets":manifest,"svg_count":len(list(S.glob("*.svg")))},indent=2),encoding="utf8")
print("SVG cels:",len(list(S.glob("*.svg"))),"atlases:",len(manifest))
