"""P9: reference-derived arcade illustration with editable SVG animation cels.
Use only the owner's supplied sources copied into the project. No provider calls.
The regular fruit atlas is untouched. All SVG work is offline; runtime uses PNG atlases.
"""
from pathlib import Path
from collections import defaultdict
import math, os, json, hashlib, random
os.environ.setdefault("QT_QPA_PLATFORM","offscreen")
from PIL import Image, ImageDraw, ImageChops, ImageFilter, ImageStat
from PySide6.QtCore import QByteArray,QRectF
from PySide6.QtGui import QGuiApplication,QImage,QPainter
from PySide6.QtSvg import QSvgRenderer
R=Path(__file__).resolve().parent; A=R/"assets"; S=R/"vector-cels"; REF=R/"asset-source"/"p9-references"; S.mkdir(exist_ok=True)
APP=QGuiApplication([]); TAU=math.tau
def clamp(x):return max(0,min(1,x))
def ref(i):return Image.open(REF/f"ref-{i:02}.png").convert("RGBA")
def cell(i,k):
    im=ref(i);w,h=im.size
    return im.crop((round(k%4*w/4),round(k//4*h/2),round((k%4+1)*w/4),round((k//4+1)*h/2)))
def clean_alpha(im,cut=10):
    im=im.copy();im.putalpha(im.getchannel("A").point(lambda a:0 if a<cut else min(255,round(a*255/252))))
    return im
def main_component(im):
    m=im.getchannel("A").point(lambda a:255 if a>64 else 0);rem=m.copy();best=None;area=0
    for _ in range(500):
        bb=rem.getbbox()
        if not bb:break
        x0,y0,x1,y1=bb;p=rem.load()
        seed=next(((x,y0) for x in range(x0,x1) if p[x,y0]),None)
        if seed is None:break
        ImageDraw.floodfill(rem,seed,128)
        co=rem.point(lambda a:255 if a==128 else 0);n=co.histogram()[255]
        if n>area:best=co;area=n
        rem=rem.point(lambda a:255 if a==255 else 0)
    assert best is not None
    im.putalpha(ImageChops.multiply(im.getchannel("A"),best.filter(ImageFilter.MaxFilter(7))));return im
def normalized(im,n,margin=.06):
    bbox=im.getchannel("A").point(lambda a:255 if a>=35 else 0).getbbox();assert bbox
    im=im.crop(bbox);im.thumbnail((round(n*(1-2*margin)),round(n*(1-2*margin))),Image.Resampling.LANCZOS)
    out=Image.new("RGBA",(n,n));out.paste(im,((n-im.width)//2,(n-im.height)//2));return out
def fixed_cell(i,k,n,cut=8):
    im=clean_alpha(cell(i,k),cut)
    return im.resize((n,n),Image.Resampling.LANCZOS)
def trace(im):
    # Exact source RGBA runs, grouped by color. No bitmap data URI.
    d=defaultdict(list);w,h=im.size;p=im.load()
    for y in range(h):
        x=0
        while x<w:
            color=p[x,y];start=x;x+=1
            while x<w and p[x,y]==color:x+=1
            if color[3]:d[color].append(f"M{start} {y}h{x-start}v1h{start-x}z")
    return ''.join(f'<path fill="#{r:02x}{g:02x}{b:02x}" fill-opacity="{a/255:.7f}" d="{"".join(parts)}"/>' for (r,g,b,a),parts in d.items())
def svg(body,n):return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {n} {n}">{body}</svg>'
def group(b,n,sx=1,sy=1,angle=0,dx=0,dy=0,a=1,center=None):
    cx,cy=center or (n/2,n/2)
    return f'<g opacity="{clamp(a):.5f}" transform="translate({dx+cx:.4f} {dy+cy:.4f}) rotate({angle:.4f}) scale({sx:.5f} {sy:.5f}) translate({-cx:.4f} {-cy:.4f})">{b}</g>'
def bake(name,b,n):
    xml=svg(b,n);(S/(name+".svg")).write_text(xml,encoding="utf8")
    q=QSvgRenderer(QByteArray(xml.encode()));assert q.isValid(),name
    im=QImage(n*2,n*2,QImage.Format.Format_RGBA8888);im.fill(0)
    p=QPainter(im);p.setRenderHint(QPainter.RenderHint.Antialiasing);q.render(p,QRectF(0,0,n*2,n*2));p.end()
    out=Image.frombytes("RGBA",(n*2,n*2),bytes(im.constBits())).resize((n,n),Image.Resampling.LANCZOS)
    if not out.getchannel("A").getbbox():raise ValueError(name+" empty")
    return out
def store_trace(name,im):(S/(name+".svg")).write_text(svg(trace(im),im.width),encoding="utf8")
def atlas(name,frames,n,cols,pad=2):
    stride=n+pad*2;im=Image.new("RGBA",(stride*cols,stride*math.ceil(len(frames)/cols)))
    for i,x in enumerate(frames):
        assert x.size==(n,n) and x.getchannel("A").getbbox(),(name,i)
        im.paste(x,(i%cols*stride+pad,i//cols*stride+pad))
    im.save(A/name,optimize=True)
    return dict(file=name,frames=len(frames),cell=n,columns=cols,padding=pad,sha256=hashlib.sha256((A/name).read_bytes()).hexdigest())
# True-alpha feature artwork (reference 01). The checkerboard sheet is used
# only for expression order and timing: never use its contaminated pixels.
source=ref(1)
def feature(box,poly,dest):
    q=source.crop(box);mask=Image.new("L",q.size);d=ImageDraw.Draw(mask)
    d.polygon([(x-box[0],y-box[1]) for x,y in poly],fill=255)
    a=q.getchannel("A").point(lambda v:0 if v<11 else min(255,round(v*255/252)))
    q.putalpha(ImageChops.multiply(a,mask.filter(ImageFilter.GaussianBlur(2))))
    x,y,w,h=dest;q=q.resize((w,h),Image.Resampling.LANCZOS);o=Image.new("RGBA",(192,192));o.paste(q,(x,y));return o
happy=feature((30,123,404,286),[(34,206),(48,169),(65,134),(116,124),(192,130),(210,153),(238,139),(255,128),(290,126),(312,145),(335,161),(388,185),(402,232),(370,275),(249,283),(219,258),(201,277),(80,278),(35,245)],(31,67,130,56))
laugh=feature((475,132,654,266),[(480,220),(499,184),(513,148),(553,134),(609,142),(633,167),(651,216),(633,245),(600,254),(531,255),(482,240)],(31,68,63,49))
laugh.alpha_composite(feature((655,128,847,268),[(658,182),(677,143),(723,130),(770,153),(803,174),(843,218),(828,242),(789,258),(690,251),(659,224)],(96,67,65,50)))
# Each spiral eye is cut on its real contour, not along a rectangular band.
left=feature((961,159,1114,302),[(966,222),(980,188),(1004,170),(1037,163),(1072,171),(1097,195),(1110,230),(1100,268),(1078,291),(1042,300),(1008,292),(980,270),(965,246)],(38,76,56,53))
right=feature((1125,148,1267,289),[(1127,217),(1137,186),(1163,162),(1193,151),(1227,159),(1252,179),(1263,211),(1258,245),(1235,271),(1201,285),(1165,277),(1139,253)],(99,76,55,53))
brows=feature((965,109,1099,178),[(966,159),(1018,130),(1065,111),(1080,113),(1097,139),(1086,151),(1036,166),(972,176)],(42,62,42,22))
brows.alpha_composite(feature((1114,110,1241,160),[(1115,125),(1138,116),(1180,119),(1239,136),(1232,152),(1184,151),(1138,142)],(104,64,44,17)))
smile=feature((156,280,302,398),[(161,293),(183,282),(273,280),(298,292),(299,333),(273,379),(237,396),(203,389),(168,358),(155,324)],(73,126,46,38))
laughm=feature((606,237,749,399),[(609,254),(643,246),(716,239),(739,241),(747,260),(738,320),(704,380),(671,398),(642,372),(613,318)],(72,122,48,49))
dizm=feature((1043,281,1231,428),[(1044,319),(1070,296),(1112,282),(1163,283),(1202,300),(1226,326),(1227,356),(1163,361),(1136,424),(1114,427),(1093,390),(1057,365),(1043,345)],(69,122,56,46))
# Small cleanup of isolated decorative orange/purple ink around the face.
for image in [happy,laugh,left,right,brows]:
    p=image.load()
    for y in range(192):
        for x in range(192):
            r,g,b,a=p[x,y]
            if a and ((b>r*1.13 and b>g*1.4) or (r>170 and g>110 and g>b*1.35 and r>g*1.1)):
                p[x,y]=(r,g,b,0)
features={name:trace(im) for name,im in [("happy",happy),("laugh",laugh),("left",left),("right",right),("brows",brows),("smile",smile),("laugh-mouth",laughm),("dizzy-mouth",dizm)]}
for name,art in features.items():(S/("p9-face-"+name+".svg")).write_text(svg(art,192),encoding="utf8")
# Face is assembled from independent eye/mouth/cheek cels. Three overload
# states increase eyes, mouth and cartoon juice droplets without resizing the fruit.
faces=[]
for state in range(5):
    for j in range(8):
        t=TAU*j/8;pulse=math.sin(t)
        b='<defs><radialGradient id="cheek"><stop offset="0" stop-color="#ff949e" stop-opacity=".75"/><stop offset=".62" stop-color="#ff748c" stop-opacity=".36"/><stop offset="1" stop-color="#ff748c" stop-opacity="0"/></radialGradient></defs>'
        blush=[.45,.55,.69,.82,1][state]
        for x in (49,143):
            b+=f'<ellipse cx="{x}" cy="115" rx="{17+max(0,state-1)*1.2:.1f}" ry="{10+max(0,state-1)*1.1:.1f}" fill="url(#cheek)" opacity="{blush}"/>'
        if state==0:
            blink=[1,.90,.45,.12,.12,.45,.90,1][j]
            b+=group(features["happy"],192,1,blink,center=(96,100))
            if j in (3,4):b+=group(features["laugh"],192,1,.68,center=(96,100))
            b+=group(features["smile"],192,1+.03*pulse,1+.04*pulse,center=(96,145))
        elif state==1:
            if j in (2,3,4):b+=group(features["laugh"],192,1+.02*pulse,.92+ .05*pulse,center=(96,100))
            else:b+=group(features["happy"],192,1.02,1.08+.05*pulse,center=(96,99))
            b+=group(features["laugh-mouth"],192,.85, .85+.08*pulse,center=(96,143))
        elif state==2:
            b+=group(features["happy"],192,1.02,1.10+.035*pulse,dy=-1.7,center=(96,99))
            b+=group(features["dizzy-mouth"],192,.88, .83+.07*pulse,center=(96,143))
        else:
            z=state-3;eyeScale=1+.065*z+.025*pulse
            b+=group(features["brows"],192,1.0,1+.025*pulse,dy=-z*1.7,center=(96,77))
            b+=group(features["left"],192,eyeScale,eyeScale,angle=4*math.sin(t),center=(66,102))
            b+=group(features["right"],192,eyeScale,eyeScale,angle=-4*math.sin(t),center=(126,102))
            b+=group(features["dizzy-mouth"],192,1+.20*z,1+.13*z+.065*math.sin(t+1),dy=-z*1.7,center=(96,140))
            if z:
                for i in range(2):
                    x=137+6*i;y=148+4*i+1.7*math.sin(t+i);h=5+3*math.sin(t+i+.8)
                    b+=f'<path d="M{x} {y:.2f}q3 -2 5 1q2 {h:.2f} -3 {h+2:.2f}q-4 -1 -2 {-h-3:.2f}z" fill="#c6edf8" fill-opacity=".84" stroke="#75abc2" stroke-width=".8"/><path d="M{x+1} {y+2:.2f}l1 3" stroke="#fff" stroke-width="1" stroke-linecap="round"/>'
        faces.append(bake(f"pom-face-{state}-{j:02}",b,192))
records=[atlas("pom-expressions.png",faces,192,8)]
# Natural golden thorny durian from the face-free sheet. Remove red motion FX.
raw=clean_alpha(cell(0,0),17);p=raw.load()
for y in range(raw.height):
    for x in range(raw.width):
        r,g,b,a=p[x,y]
        if a and r>116 and r>g*1.39 and r>b*1.03 and (g<r*.72 or b>g*.78):p[x,y]=(r,g,b,0)
raw=normalized(main_component(raw),256)
# Fit the new painted surface into the already qualified alpha silhouette.
# This preserves hit geometry, shell masks and break pacing, including stem.
def fit_surface(new,old,body=False):
    from collections import deque
    n=old.width;a=old.getchannel("A")
    if body:
        # The old stalk remains its own region. Scale the illustrated body
        # uniformly without the source leaf or row-by-row distortion.
        new=new.crop((0,45,n,n));target=(28,35,234,247)
    else:target=a.point(lambda v:255 if v>=32 else 0).getbbox()
    bb=new.getchannel("A").point(lambda v:255 if v>=32 else 0).getbbox()
    new=new.crop(bb).resize((target[2]-target[0],target[3]-target[1]),Image.Resampling.LANCZOS)
    aligned=Image.new("RGBA",old.size);aligned.paste(new,target[:2])
    src=list(aligned.getdata());oldpix=list(old.getdata());alpha=list(a.getdata())
    # Extend only edge colors of the resized texture into tiny uncovered
    # target-silhouette regions, instead of stretching or inventing spikes.
    owner=[-1]*(n*n);q=deque()
    for i,p in enumerate(src):
        if p[3]>=160:owner[i]=i;q.append(i)
    while q:
        i=q.popleft();x=i%n;y=i//n
        for k in ((i-1 if x else -1),(i+1 if x<n-1 else -1),(i-n if y else -1),(i+n if y<n-1 else -1)):
            if k>=0 and owner[k]<0:owner[k]=owner[i];q.append(k)
    inside=list(a.filter(ImageFilter.MinFilter(5)).getdata());result=[]
    for i,p in enumerate(oldpix):
        if not alpha[i] or (body and i//n<35) or owner[i]<0:
            result.append(p);continue
        v=src[i] if src[i][3]>=160 else src[owner[i]]
        weight=.90 if src[i][3]>=160 else .79
        edge=.72+.28*inside[i]/255
        rgb=tuple(round((p[j]*(1-weight)+v[j]*weight)*edge) for j in range(3))
        result.append(rgb+(alpha[i],))
    out=Image.new("RGBA",old.size);out.putdata(result);out.putalpha(a);return out
old=Image.open(R/"asset-source"/"original-art"/"durian-plates.png").convert("RGBA")
def oldpart(i):return old.crop((i%4*256,i//4*256,(i%4+1)*256,(i//4+1)*256))
refRaw=raw
raw=fit_surface(refRaw,oldpart(7),True)
# Preserve solid, qualified interior geometry while retouching the three
# flesh regions with the actual glossy flesh texture from the opened reference.
core=oldpart(0);baseAlpha=core.getchannel("A")
opened=ref(0)
for srcRect,dest in [((546,667,606,728),(65,67,126,151)),((724,567,783,631),(134,64,193,151)),((647,621,708,680),(87,152,172,218))]:
    tex=opened.crop(srcRect).resize((dest[2]-dest[0],dest[3]-dest[1]),Image.Resampling.LANCZOS)
    mask=Image.new("L",tex.size);dd=ImageDraw.Draw(mask);dd.ellipse((2,2,tex.width-3,tex.height-3),fill=222)
    tex.putalpha(ImageChops.multiply(tex.getchannel("A"),mask.filter(ImageFilter.GaussianBlur(3))))
    core.alpha_composite(tex,(dest[0],dest[1]))
core.putalpha(baseAlpha)
plates=[]
inside=raw.getchannel("A").filter(ImageFilter.MinFilter(15))
for i in range(6):
    m=oldpart(i+1).getchannel("A")
    im=raw.copy();im.putalpha(m)
    for width,col in [(9,"#76501e"),(5,"#e7b853"),(3,"#fff1a8")]:
        edge=ImageChops.multiply(ImageChops.subtract(m,m.filter(ImageFilter.MinFilter(width))),inside)
        layer=Image.new("RGBA",im.size,col);layer.putalpha(edge);im.alpha_composite(layer)
    im.putalpha(m);plates.append(im)
for i,im in enumerate([core,*plates,raw]):
    assert im.getchannel("A").tobytes()==oldpart(i).getchannel("A").tobytes(),i
    store_trace("durian-"+(["interior"]+[f"plate{k}" for k in range(1,7)]+["intact"])[i],im)
records.append(atlas("durian-plates.png",[core,*plates,raw],256,4,0))
# All normal fruit and pomegranate preserve the original PNG byte-for-byte.
fruit=Image.open(R/"asset-source"/"original-art"/"fruit.png").convert("RGBA")
(A/"fruit.png").write_bytes((R/"asset-source"/"original-art"/"fruit.png").read_bytes())
store_trace("p9-durian-reference",refRaw)
records.append(dict(file="fruit.png",frames=9,cell=418,columns=3,padding=0,sha256=hashlib.sha256((A/"fruit.png").read_bytes()).hexdigest()))
# Coconut: exact fibrous SD art from reference 08; three stable silhouettes.
coco=normalized(main_component(clean_alpha(cell(8,0),18)),256)
oldCoco=Image.open(R/"asset-source"/"original-art"/"coconut-p8.png").convert("RGBA").crop((2,2,258,258))
coco=fit_surface(coco,oldCoco)
assert coco.getchannel("A").tobytes()==oldCoco.getchannel("A").tobytes()
ct=trace(coco);store_trace("p9-coconut-intact",coco)
crack_paths=["M51 66 L75 82 L69 102 L104 116 L97 145 L126 169 L141 204",
             "M104 116 L139 91 L161 99 L188 79 M97 145 L65 166 L51 194 M75 82 L89 53 L111 38"]
cocos=[coco]
for st in (1,2):
    b=ct
    for d in crack_paths[:st]:
        b+=f'<path d="{d}" fill="none" stroke="#482617" stroke-width="6" stroke-linecap="round" stroke-linejoin="round"/><path d="{d}" transform="translate(2 1.3)" fill="none" stroke="{["#c28b58","#ffdb79"][st-1]}" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"/>'
    frame=bake(f"coconut-state-{st}",b,256);frame.putalpha(coco.getchannel("A"));cocos.append(frame)
store_trace("coconut-state-0",coco)
records.append(atlas("coconut-parts.png",cocos,256,3))
# Aura: 8 source poses, fixed centered pivot. Four in-between frames per pose.
# Alpha is feathered by the source; keep its hand-painted hot highlights.
auraKeys=[normalized(clean_alpha(cell(3,k),7),128,.015) for k in range(8)]
ak=[trace(im) for im in auraKeys]
for k,im in enumerate(auraKeys):store_trace(f"p9-aura-key-{k}",im)
auras=[]
for j in range(32):
    k=j//4;u=(j%4)/4;e=u*u*(3-2*u);t=TAU*j/32
    b=group(ak[k],128,1-.018*math.sin(t),1+.018*math.sin(t),angle=-1.5*math.sin(t),a=1-e)
    if e:b+=group(ak[(k+1)%8],128,1-.018*math.sin(t),1+.018*math.sin(t),angle=-1.5*math.sin(t),a=e)
    auras.append(bake(f"aura-{j:02}",b,128))
records.append(atlas("fever-aura.png",auras,128,8))
# Impact slash: the directional sweep sheet, kept in its original order. Do
# not normalize each arc to full size, which would destroy the smear timing.
slashKeys=[fixed_cell(4,k,96,6) for k in range(8)]
sk=[trace(im) for im in slashKeys]
for k,im in enumerate(slashKeys):store_trace(f"p9-slash-key-{k}",im)
# Isolated reward ring and blade streaks taken from the owner-supplied true-alpha refs.
seedArt=normalized(clean_alpha(cell(1,7),9),96,.05);seed=trace(seedArt);store_trace("p9-jackpot-key",seedArt)
slashArt=normalized(clean_alpha(cell(9,3),7),96,.03);cut=trace(slashArt);store_trace("p9-cut-key",slashArt)
def star(x,y,r,c,alpha=1,angle=0):
    return f'<path d="M{x-r:.2f} {y:.2f}Q{x:.2f} {y-r*.16:.2f} {x:.2f} {y-r:.2f}Q{x+r*.16:.2f} {y:.2f} {x+r:.2f} {y:.2f}Q{x:.2f} {y+r*.16:.2f} {x:.2f} {y+r:.2f}Q{x-r*.16:.2f} {y:.2f} {x-r:.2f} {y:.2f}Z" fill="{c}" opacity="{clamp(alpha):.4f}" transform="rotate({angle:.2f} {x:.2f} {y:.2f})"/>'
def burst(kind,j):
    t=j/31;fade=(1-t)**1.55;radius=4+38*t**.65;b=""
    # Real reference details expand; no duplicate solid fruit silhouette.
    if kind==0:
        b+=group(seed,96,.29+.90*t,.29+.90*t,angle=17*t,a=fade)
    else:
        a=.85*fade
        b+=group(cut,96,.25+1.02*t,.25+1.02*t,angle=-23+26*t,a=a)
        b+=group(cut,96,.24+.92*t,.24+.92*t,angle=63-28*t,a=a*.63)
    rng=random.Random(114+kind)
    pal=[("#ff596f","#ffbe54"),("#ff593b","#ffdc74"),("#ffbe3b","#fff1a1")][kind]
    for k in range(18):
        a=k*TAU/18+rng.uniform(-.12,.12);r=radius*rng.uniform(.72,1.08)
        x=48+math.cos(a)*r;y=48+math.sin(a)*r;length=(6+13*rng.random())*fade
        dx,dy=math.cos(a),math.sin(a);nx,ny=-dy*2.4*fade,dx*2.4*fade
        b+=f'<path d="M{x+nx:.2f} {y+ny:.2f}Q{x+dx*length*.5:.2f} {y+dy*length*.5:.2f} {x+dx*length:.2f} {y+dy*length:.2f}L{x-nx:.2f} {y-ny:.2f}Z" fill="{pal[k%2]}" opacity="{fade:.4f}"/>'
    if j<9:
        r=(8+j*3.4);b+=star(48,48,r,"#ffc75a",1-j/10,25)+star(48,48,r*.71,"#fffdf3",1-j/10,25)+star(48,48,r*.60,"#fff9de",1-j/10,105)
    for k in range(7):
        a=k*2.39996+kind;rr=radius*(.65+.27*math.sin(k*2))
        b+=star(48+math.cos(a)*rr,48+math.sin(a)*rr,2+4*fade,"#ffefb5",fade,k*13)
    if j>=28:b+=star(48,48,1.4,"#fff5ce",.04)
    return b
fx=[]
for kind in range(3):
    for j in range(32):fx.append(bake(f"fx-burst-{kind}-{j:02}",burst(kind,j),96))
# Hit-confirmation flash uses the isolated straight blade reference, not the ribbon arc.
def impact_slash(j):
    t=j/15
    art=group(cut,96,.86,.86,angle=35)
    return group(art,96,1+.06*t,1-.70*t,a=max(.025,(1-t)**1.65))
for j in range(16):fx.append(bake(f"fx-slash-{j:02}",impact_slash(j),96))
# Thin branching crack, bright golden edges matching the reference. It is
# clipped to the currently visible armor by the renderer.
paths=[[(48,48),(39,39),(41,31),(25,26),(13,12)],[(48,48),(63,42),(69,27),(86,21)],[(48,48),(42,63),(56,73),(54,93)],[(48,48),(62,58),(79,64),(91,82)]]
for j in range(8):
    b=""
    for k,points in enumerate(paths):
        if j<k:continue
        count=min(len(points),2+(j-k)//2);d="M"+" L".join(f"{x} {y}" for x,y in points[:count])
        b+=f'<path d="{d}" fill="none" stroke="#522d16" stroke-width="3.6" stroke-linecap="round" stroke-linejoin="round"/><path d="{d}" transform="translate(.8 .6)" fill="none" stroke="#ffb936" stroke-width="2.1"/><path d="{d}" fill="none" stroke="#fff2aa" stroke-width=".8"/>'
    fx.append(bake(f"fx-crack-{j:02}",b,96))
records.append(atlas("hero-fx.png",fx,96,8))
# Native resource sizes and layouts unchanged; original reference cells are editable.
def gif(name,frames,bg="#303741",base=None):
    imgs=[]
    for im in frames:
        b=Image.new("RGBA",(240,240),bg)
        if base:b.alpha_composite(base.resize((240,240),Image.Resampling.LANCZOS))
        b.alpha_composite(im.resize((240,240),Image.Resampling.LANCZOS));imgs.append(b.convert("RGB"))
    imgs[0].save(R.parent/(name+".gif"),save_all=True,append_images=imgs[1:],duration=[30,30,40]*(len(imgs)//3)+[30]*(len(imgs)%3),loop=0,disposal=2)
pom=fruit.crop((418,836,836,1254))
for state in range(5):gif(f"P9-Pom-{state}",faces[state*8:state*8+8],base=pom)
gif("P9-Aura",auras);gif("P10-Slash-cels",fx[96:112]);gif("P9-Jackpot",fx[:32])
preview=Image.new("RGB",(1152,1104),"#242832");pd=ImageDraw.Draw(preview)
def put(im,i,y,n):
    bg=Image.new("RGBA",(n,n),"#e9e5e1" if i%2 else "#303641")
    bg.alpha_composite(im.resize((n,n),Image.Resampling.LANCZOS));preview.paste(bg.convert("RGB"),(i*n,y))
for i,im in enumerate([raw,core,*plates]):put(im,i,0,144)
for i,im in enumerate(cocos):put(im,i,150,144)
for s in range(5):
    for j in range(8):
        b=pom.resize((192,192),Image.Resampling.LANCZOS);b.alpha_composite(faces[s*8+j]);put(b,j,302+s*110,110)
for i,j in enumerate(range(0,32,4)):put(auras[j],i,860,128)
for i,j in enumerate(range(0,16,2)):put(fx[96+j],i,990,112)
preview.save(R.parent/"P9-Asset-Preview.jpg",quality=95)
m={"source":"Owner-supplied ImageGen reference PNGs, original fruit art, exact RGBA-run SVG paths and controlled vector transforms","fps":30,"pivot":[50,50],"assets":records,"svg_count":len(list(S.glob("*.svg"))),"references":json.loads((REF/"provenance.json").read_text(encoding="utf-8-sig"))}
(R/"vector-asset-manifest.json").write_text(json.dumps(m,indent=2),encoding="utf8")
print("P9 six atlases; 40 facial frames, 32 aura, 120 FX. Reference-derived hero art; unchanged regular fruit.")
