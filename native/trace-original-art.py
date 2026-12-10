"""Trace original art without inventing a replacement style.
The exact original body/armor atlases remain canonical GPU textures.
Editable SVG paths reproduce source pixel runs; only facial feature transforms
are rasterized to a new atlas. This is a fidelity-first trace, not Bezier fitting.
"""
from pathlib import Path
from collections import defaultdict
import math, os, json, hashlib, shutil
os.environ.setdefault("QT_QPA_PLATFORM","offscreen")
from PIL import Image, ImageChops, ImageStat
from PySide6.QtCore import QByteArray,QRectF
from PySide6.QtGui import QGuiApplication,QImage,QPainter
from PySide6.QtSvg import QSvgRenderer
R=Path(__file__).resolve().parent; A=R/"assets"; ref=R/"asset-source"/"original-art"; S=R/"vector-cels"; S.mkdir(exist_ok=True)
app=QGuiApplication([])
def crop(im,i,n,cols):return im.crop((i%cols*n,i//cols*n,(i%cols+1)*n,(i//cols+1)*n))
def trace(im):
    # Horizontal pixel runs, grouped by exact source RGBA; transparent pixels omitted.
    # Each path is filled once and contains non-overlapping subpaths.
    n,h=im.size;p=im.load();d=defaultdict(list)
    for y in range(h):
        x=0
        while x<n:
            col=p[x,y];a=x;x+=1
            while x<n and p[x,y]==col:x+=1
            if col[3]:d[col].append(f"M{a} {y}h{x-a}v1h{a-x}z")
    return ''.join(f'<path fill="#{r:02x}{g:02x}{b:02x}" fill-opacity="{a/255:.8f}" d="{"".join(parts)}"/>' for (r,g,b,a),parts in d.items())
def doc(body,n):return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {n} {n}" shape-rendering="crispEdges">{body}</svg>'
def bake(s,n,aa=False):
    v=QSvgRenderer(QByteArray(s.encode()));assert v.isValid()
    im=QImage(n,n,QImage.Format.Format_RGBA8888);im.fill(0);p=QPainter(im)
    p.setRenderHint(QPainter.RenderHint.Antialiasing,aa);v.render(p,QRectF(0,0,n,n));p.end()
    return Image.frombytes("RGBA",(n,n),bytes(im.constBits()))
def fidelity(a,b):
    vals=[]
    for bg in ("#18191d","#f2efea"):
        a1=Image.new("RGBA",a.size,bg);b1=a1.copy();a1.alpha_composite(a);b1.alpha_composite(b)
        d=ImageChops.difference(a1.convert("RGB"),b1.convert("RGB"));vals.append({"mae":round(sum(ImageStat.Stat(d).mean)/3,4),"max":max(x[1] for x in d.getextrema())})
    return vals
def save(name,s): (S/(name+".svg")).write_text(s,encoding="utf8")
fruits=Image.open(ref/"fruit.png").convert("RGBA");durian=Image.open(ref/"durian-plates.png").convert("RGBA")
checks=[]
for im,n,cols,names in [(fruits,418,3,["melon","tangerine","lemon","apple","plum","dragon","durian","pomegranate","bomb"]),(durian,256,4,["interior","plate1","plate2","plate3","plate4","plate5","plate6","intact"])]:
    for i,name in enumerate(names):
        key=("fruit-" if cols==3 else "durian-")+name
        original=crop(im,i,n,cols);s=doc(trace(original),n);save(key,s);measures=fidelity(original,bake(s,n))
        checks.append(dict(cel=key,exact_source_rgba=True,composited_roundtrip=measures))
        assert max(x["mae"] for x in measures)<.65,(key,measures)
for name in ("fruit.png","durian-plates.png"):
    shutil.copyfile(ref/name,A/name)
    assert (A/name).read_bytes()==(ref/name).read_bytes()
# Trace the existing eyes/blush/mouth shapes once, at the original 256 px anchor.
# The old keyframes retain the preferred art, not a new face design.
old=Image.open(ref/"pom-faces.png").convert("RGBA")
# Transform contiguous row bands so that cheeks, eyes and lips change without
# flickering across unrelated poses. Source sections partition original pixels.
# Individual keyframe SVGs contain only vector paths, no embedded bitmap.
bounds=[0,89,110,150,167,207,256]
keys=[]
for k in range(8):
    im=crop(old,k,256,4)
    sections=[]
    for lo,hi in zip(bounds,bounds[1:]):
        band=Image.new("RGBA",(256,256));band.paste(im.crop((0,lo,256,hi)),(0,lo))
        sections.append(trace(band))
    keys.append(sections)
    save(f"pom-key-{k}",doc("".join(sections),256))
frames=[]
for state in range(5):
    for j in range(8):
        t=math.tau*j/8
        k=([0,0,0,1,1,0,0,0][j] if state==0 else [0,7,2,2,2,7,0,0][j] if state==1 else 4 if state==2 else 5 if state==3 else 3)
        # Subtle local squash/stretch on eyes/mouth; increasing shape change at each tier.
        if state<2:
            de=[0,89,110,150,167,207,256]
        else:
            z=state-1
            de=[0,89-.7*z,110-1.3*z,150+1.1*z,167-.8*z,207+2.7*z+1.2*math.sin(t),256]
        body=""
        for lo,hi,dlo,dhi,part in zip(bounds,bounds[1:],de,de[1:],keys[k]):
            scale=(dhi-dlo)/(hi-lo);offset=dlo-lo*scale
            body+=f'<g transform="matrix(1 0 0 {scale:.6f} 0 {offset:.6f})">{part}</g>'
        # Animated fruit-juice droplets, drawn in the same light cyan highlight palette.
        if state>=2:
            for i in range(state-1):
                x=144+7*i;y=207+2*i;h=5+3*(state-1)+2.2*math.sin(t+i)
                body+=f'<path d="M{x} {y} q-1 {h*.58:.2f} 0 {h:.2f} q4 4 5 -1 q0 -3 -5 {-h+1:.2f}z" fill="#d7f5fc" stroke="#79becd" stroke-width=".8"/><path d="M{x+1} {y+h-2:.2f}l0 2" stroke="#fff" stroke-width="1.2" stroke-linecap="round"/>'
        s=doc(body,256);save(f"pom-face-{state}-{j:02}",s)
        # Render at source resolution and resample once, preserving old line weights.
        frames.append(bake(s,256).resize((192,192),Image.Resampling.LANCZOS))
out=Image.new("RGBA",(1568,980))
for i,im in enumerate(frames):out.paste(im,(i%8*196+2,i//8*196+2))
out.save(A/"pom-expressions.png",optimize=True)
# Direct comparison / frame contact sheet on backgrounds; original fruit unchanged.
preview=Image.new("RGB",(1024,768),"#232832")
def put(im,x,y,n,bg):
    b=Image.new("RGBA",(n,n),bg);b.alpha_composite(im.resize((n,n),Image.Resampling.LANCZOS));preview.paste(b.convert("RGB"),(x,y))
for i in range(9):
    put(crop(fruits,i,418,3),(i%8)*128,(i//8)*128,128,"#eeece7" if i%2 else "#252a33")
pom=crop(fruits,7,418,3).resize((192,192),Image.Resampling.LANCZOS)
for st in range(5):
    for j in range(8):
        im=pom.copy();im.alpha_composite(frames[st*8+j]);put(im,j*128,256+st*100,100,"#ecebe7" if j%2 else "#252a33")
preview.save(R.parent/"Original-Art-Trace-Preview.jpg",quality=95)
for st in range(5):
    imgs=[]
    for frame in frames[st*8:st*8+8]:
        im=Image.new("RGBA",(192,192),"#292d37");im.alpha_composite(pom);im.alpha_composite(frame);imgs.append(im.convert("RGB"))
    imgs[0].save(R.parent/f"Pom-Trace-{st}.gif",save_all=True,append_images=imgs[1:],duration=[30,30,40,30,30,40,30,40],loop=0,disposal=2)
m=json.loads((R/"vector-asset-manifest.json").read_text(encoding="utf8"))
m["source"]="Original fruit/armor PNG kept byte-identical; per-pixel SVG trace, original traced face features with vector transforms; new SVG coconut/aura/FX."
m["trace_checks"]=checks
m["assets"]=[a for a in m["assets"] if a["file"] not in ("fruit.png","durian-plates.png","pom-expressions.png")]
for name,n,cols,padding,count in [("fruit.png",418,3,0,9),("durian-plates.png",256,4,0,8),("pom-expressions.png",192,8,2,40)]:
    p=A/name
    m["assets"].append(dict(file=name,frames=count,cell=n,columns=cols,padding=padding,sha256=hashlib.sha256(p.read_bytes()).hexdigest()))
m["svg_count"]=len(list(S.glob("*.svg")));(R/"vector-asset-manifest.json").write_text(json.dumps(m,indent=2),encoding="utf8")
print("Original fruit+armor byte-identical. Traced",len(checks),"cels; max composite MAE",max(x["mae"] for c in checks for x in c["composited_roundtrip"]),"40 face frames.")
