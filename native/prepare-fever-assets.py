"""Kiếm Hoa P6: deterministic 2D production assets from existing original fruit art.
All atlases use a fixed 100x100 logical coordinate / center pivot; runtime is Direct2D.
No generation service, runtime dependency, or third-party bitmap is added.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageChops
import math, random, hashlib, json
ROOT=Path(__file__).resolve().parent
A=ROOT/"assets"; N=256
atlas=Image.open(A/"fruit.png").convert("RGBA"); cell=atlas.width//3
def source(k):return atlas.crop(((k%3)*cell,(k//3)*cell,(k%3+1)*cell,(k//3+1)*cell)).resize((N,N),Image.Resampling.LANCZOS)
def P(p,n=N):return tuple(round(v*n/100) for v in p)
def bez(a,b,c,d,n=35):return [tuple((1-t)**3*a[k]+3*(1-t)**2*t*b[k]+3*(1-t)*t*t*c[k]+t**3*d[k] for k in (0,1)) for t in (i/n for i in range(n+1))]
def shape(points,n=N):
    m=Image.new("L",(n*3,n*3));ImageDraw.Draw(m).polygon([P(p,n*3) for p in points],fill=255);return m.resize((n,n),Image.Resampling.LANCZOS)
def gradient(mask,colors,fn):
    im=Image.new("RGBA",mask.size);pix=im.load();m=mask.load();n=mask.width
    for y in range(n):
        for x in range(n):
            if not m[x,y]:continue
            t=max(0,min(1,fn(x/n*100,y/n*100)));z=t*(len(colors)-1);i=min(len(colors)-2,int(z));u=z-i
            pix[x,y]=tuple(round(colors[i][k]*(1-u)+colors[i+1][k]*u) for k in range(3))+(m[x,y],)
    return im
def rgba(rgb,mask):
    im=Image.new("RGBA",mask.size,rgb);im.putalpha(mask);return im
def path(*segments):return sum((bez(*s) for s in segments),[])
def save_sheet(name,frames,cols):
    n=frames[0].width; out=Image.new("RGBA",(cols*n,math.ceil(len(frames)/cols)*n))
    for i,f in enumerate(frames):
        assert f.size==(n,n) and f.getchannel("A").getextrema()==(0,255), (name,i,f.getchannel("A").getextrema())
        out.paste(f,((i%cols)*n,(i//cols)*n))
    out.save(A/name,optimize=True)
# Dragon: 3 actual bracts with their own opaque collision mask and exposed oval pink body.
body=path(((50,13),(76,13),(89,35),(88,60)),((88,60),(88,82),(70,94),(50,94)),((50,94),(29,94),(13,78),(12,57)),((12,57),(11,34),(29,16),(50,13)))
bm=shape(body);inner=bm.filter(ImageFilter.MinFilter(7))
dragon=rgba((107,23,52),bm)
dragon.alpha_composite(gradient(inner,[(112,15,52),(207,19,85),(250,38,118),(255,108,149)],lambda x,y:.88-(x*.003+y*.006)+.16*math.exp(-((x-31)**2+(y-27)**2)/470)))
d=ImageDraw.Draw(dragon)
highlight=path(((26,40),(18,39),(25,24),(39,23)),((39,23),(52,22),(39,36),(26,40)))
d.polygon([P(p) for p in highlight],fill=(255,218,174,245))
# Fine warm specular and curved shadow, not an artificial black outline.
for x,y,r in [(28,44,.9),(32,21,.7),(37,19,.6)]:
    d.ellipse([P((x-r,y-r)),P((x+r,y+r))],fill=(255,216,178,205))
wings=[]
bracts=[
    path(((30,58),(13,51),(5,29),(15,22)),((15,22),(14,37),(27,38),(37,43)),((37,43),(44,50),(43,62),(37,69)),((37,69),(36,64),(35,61),(30,58))),
    path(((62,50),(72,39),(86,39),(90,22)),((90,22),(99,45),(88,63),(76,67)),((76,67),(70,71),(65,74),(62,80)),((62,80),(56,67),(54,59),(62,50))),
    path(((41,36),(34,26),(42,10),(57,5)),((57,5),(52,15),(56,20),(66,25)),((66,25),(71,34),(60,43),(54,48)),((54,48),(51,40),(46,39),(41,36)))
]
for i,outline in enumerate(bracts):
    m=shape(outline);e=m.filter(ImageFilter.MinFilter(7));im=rgba((52,62,20),m)
    im.alpha_composite(gradient(e,[(59,92,20),(121,160,30),(191,221,59),(240,245,134)],lambda x,y:.83-y*.005+(.20 if i==1 else -.08)*x/100))
    d=ImageDraw.Draw(im)
    veins=[((15,27),(19,43),(32,50),(38,63)),((90,29),(85,50),(70,57),(64,73)),((56,9),(47,20),(50,30),(54,42))]
    d.line([P(p) for p in bez(*veins[i])],fill=(218,237,116,210),width=3)
    im.putalpha(m)
    shadow=Image.new("L",(N,N));shadow.paste(m,(4,6));shadow=ImageChops.multiply(shadow.filter(ImageFilter.GaussianBlur(4)),bm).point(lambda x:round(x*.29))
    wing=rgba((75,13,39),shadow);wing.alpha_composite(im);wings.append(wing)
save_sheet("dragon-parts.png",[dragon,*wings],4)
# Durian: irregular plates split along an uneven fracture network, not radial pie wedges.
raw=source(6);alpha=raw.getchannel("A");px=raw.load();am=alpha.load()
for y in range(N):
    for x in range(N):
        r,g,b,a=px[x,y]
        if not a:continue
        light=.87+.20*(1-x/N)+.08*(1-y/N);warm=max(0,(r-g)*.08)
        px[x,y]=(min(255,int(r*light+warm)),min(255,int(g*light*.92)),min(255,int(b*.86+7)),a)
centers=[(74,55),(62,77),(36,76),(25,51),(38,27),(65,27)]
regions=[Image.new("L",(N,N)) for _ in centers];rp=[r.load() for r in regions]
for y in range(N):
    for x in range(N):
        if not am[x,y]:continue
        u=x/N*100;v=y/N*100
        # Non-periodic small ridges move seams around spikes rather than slicing straight through.
        xx=u+2.9*math.sin(v*.49)+1.5*math.sin((u+v)*.72)
        yy=v+3.2*math.sin(u*.39)+1.7*math.sin((u-v)*.62)
        k=min(range(6),key=lambda i:(xx-centers[i][0])**2+(yy-centers[i][1])**2)
        rp[k][x,y]=am[x,y]
pieces=[]
for k,m in enumerate(regions):
    # Draw thick exposed rind on *interior* fracture edges; retain the original outside silhouette.
    edge=ImageChops.subtract(m,m.filter(ImageFilter.MinFilter(9)))
    internal=ImageChops.multiply(edge,alpha.filter(ImageFilter.MinFilter(13)))
    im=raw.copy();im.putalpha(m)
    layer=rgba((100,67,21),internal);im.alpha_composite(layer)
    rim=ImageChops.multiply(ImageChops.subtract(m,m.filter(ImageFilter.MinFilter(3))),alpha.filter(ImageFilter.MinFilter(13)))
    im.alpha_composite(rgba((238,194,83),rim))
    im.putalpha(m);pieces.append(im)
# Interior: creamy pith with naturally curved, shaded golden pods. All within the true fruit alpha.
pith=path(((49,16),(65,13),(78,28),(81,45)),((81,45),(84,64),(71,88),(51,91)),((51,91),(31,90),(16,72),(18,48)),((18,48),(18,29),(36,16),(49,16)))
pm=ImageChops.multiply(shape(pith),alpha)
core=gradient(pm,[(86,60,26),(176,130,58),(242,219,161),(255,241,201)],lambda x,y:.80-y*.005+.15*math.sin(x*.09))
for j,outline in enumerate([
    path(((43,24),(27,20),(22,34),(24,49)),((24,49),(24,63),(42,64),(47,49)),((47,49),(51,39),(51,28),(43,24))),
    path(((58,23),(69,19),(80,35),(76,50)),((76,50),(73,61),(58,63),(52,51)),((52,51),(48,37),(49,29),(58,23))),
    path(((34,64),(42,53),(60,53),(68,63)),((68,63),(76,76),(64,87),(51,86)),((51,86),(35,86),(26,77),(34,64)))
]):
    m=ImageChops.multiply(shape(outline),pm)
    core.alpha_composite(rgba((158,103,35),m))
    center=[(32,37),(65,37),(48,69)][j]
    cx,cy=center
    core.alpha_composite(gradient(m.filter(ImageFilter.MinFilter(5)),[(157,90,24),(217,151,37),(255,211,96),(255,243,173)],lambda x,y:.29+.63*math.exp(-((x-cx)**2+(y-cy)**2)/220)+.065*math.sin((x-cx)*.40+(y-cy)*.13)))
    # Curved shallow folds on the pith/pods, never opaque lines outside the material.
    fold=Image.new('RGBA',(N,N));fd=ImageDraw.Draw(fold)
    for s in (-1,1):
        c=bez((cx+s*6,cy-11),(cx+s*10,cy-5),(cx+s*7,cy+6),(cx+s*3,cy+12))
        fd.line([P(q) for q in c],fill=(151,90,30,65),width=3)
        fd.line([P((q[0]-1,q[1]-.7)) for q in c],fill=(255,245,188,125),width=2)
    fold.putalpha(ImageChops.multiply(fold.getchannel('A'),m));core.alpha_composite(fold.filter(ImageFilter.GaussianBlur(.65)))
save_sheet("durian-plates.png",[core,*pieces,raw],4)
# Face animation: fixed-size, fixed anchor. Interpolate eyes, cheeks and mouth independently.
# No alpha cross-fade between unrelated expressions (which creates two sets of eyes).
src=Image.open(A/"pom-faces.png").convert("RGBA")
F=192
frames=[]
for phase in range(6):
    for i in range(8):
        base=src.crop((i%4*256,i//4*256,(i%4+1)*256,(i//4+1)*256)).resize((F,F),Image.Resampling.LANCZOS)
        # Piecewise continuous warping of facial feature bands. The body and crown remain fixed.
        t=phase*math.tau/6; eye=.75+.25*math.cos(t); mouth=1+.16*math.sin(t+.8)
        if i in (2,5,6):eye=.90+.12*math.cos(t*2);mouth=1+.23*math.sin(t+.2)
        if i==1:eye=1
        anchors=[(0,0),(.36,.36),(.45,.53-(.53-.45)*eye),(.53,.53),(.61,.53+(.61-.53)*eye),(.65,.65),(.72,.75-(.75-.72)*mouth),(.75,.75),(.83,.75+(.83-.75)*mouth),(.91,.91),(1,1)]
        # Mesh maps output rows back to source rows; all boundaries shared between strips.
        mesh=[]
        for (a,da),(b,db) in zip(anchors,anchors[1:]):
            y0,y1=round(da*F),round(db*F)
            if y1>y0:mesh.append(((0,y0,F,y1),(0,a*F,0,b*F,F,b*F,F,a*F)))
        frame=base.transform((F,F),Image.Transform.MESH,mesh,Image.Resampling.BICUBIC)
        frames.append(frame)
save_sheet("pom-motion.png",frames,8)
# Gold energy plume: 8 phases, rising flame tongues, soft falloff and clear cursor center.
aura=[]
for k in range(8):
    n=96;im=Image.new("RGBA",(n,n));p=im.load();t=k*math.tau/8
    for y in range(n):
        for x in range(n):
            u=(x-(n-1)/2)/(n/2);v=(y-(n-1)/2)/(n/2)
            # The center stays dark/clear: this is a corona, not a solid marker over the cursor.
            a=math.atan2(v,u);r=math.hypot(u,v)
            flare=.44+.08*math.sin(a*5+t)+.10*math.sin(a*9-t*1.5)
            plume=math.exp(-((v+.47)/.40)**2)*(1-max(0,min(1,abs(u)/.48)))**1.6
            arc=max(0,1-abs(r-flare)/.22)**2
            streak=0
            for j in range(5):
                lane=(j-2)*.16+.07*math.sin(t+j*1.7+v*4)
                reach=.48+.16*math.sin(t+j*2.2)
                if v<-.08 and v>-reach-0.32:
                    streak=max(streak,math.exp(-((u-lane*(1-.3*v))/.045)**2)*math.sin(math.pi*max(0,min(1,(-v-.08)/(reach+.24))))*.82)
            strength=min(1,(arc*.50+plume*.62+streak)*max(0,min(1,(1-r)/.16)))
            strength*=max(0,min(1,(r-.12)/.17))
            # Hot white-yellow center streaks, warm orange feathered fringe.
            p[x,y]=(255,round(128+110*strength),round(25+198*strength),round(255*strength))
    a=im.getchannel("A");mx=a.getextrema()[1];im.putalpha(a.point(lambda x:min(255,round(x*255/max(1,mx)))))
    aura.append(im)
save_sheet("fever-aura.png",aura,4)
files={"dragon-parts.png":(1024,256),"durian-plates.png":(1024,512),"pom-motion.png":(1536,1152),"fever-aura.png":(384,192)}
records=[]
for name,size in files.items():
    im=Image.open(A/name); assert im.size==size and im.mode=="RGBA" and im.getchannel("A").getextrema()==(0,255)
    records.append(dict(path=name,dimensions=size,pivot="center, 100x100 logical",source="original Kiếm Hoa atlas / original offline derived art",license="project original; local playtest",sha256=hashlib.sha256((A/name).read_bytes()).hexdigest(),technical_checks_passed=True))
(ROOT/"hero-asset-manifest.json").write_text(json.dumps(records,indent=2,ensure_ascii=False),encoding="utf-8")
# Preview at native-ish scale over light and dark backgrounds, not fake checker alpha.
sheet=Image.new("RGB",(1152,730),"#23272c");d=ImageDraw.Draw(sheet)
for i,im in enumerate([dragon,*wings,core,*pieces,raw]):
    bg=Image.new("RGBA",(192,192),(235,233,228,255) if i%2 else (30,33,38,255));bg.alpha_composite(im.resize((192,192),Image.Resampling.LANCZOS));sheet.paste(bg.convert("RGB"),(i%6*192,i//6*192))
for i in range(8):
    im=source(7).resize((144,144));im.alpha_composite(frames[2*8+i].resize((144,144)));bg=Image.new("RGBA",(144,144),(230,230,227,255) if i%2 else (27,31,35,255));bg.alpha_composite(im);sheet.paste(bg.convert("RGB"),(i*144,398))
for i in range(8):
    im=aura[i].resize((120,120));bg=Image.new("RGBA",im.size,(30,33,38,255));bg.alpha_composite(im);sheet.paste(bg.convert("RGB"),(i*144+12,555))
sheet.save(ROOT.parent/"hero-asset-preview.jpg",quality=93)
print("4 normalized game atlases; manifest and alpha QA complete")
