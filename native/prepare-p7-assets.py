"""P7 local, original authored sprite animation. A generated face atlas may replace
the exact same layout after import. No runtime dependencies; source/P6 art preserved."""
from PIL import Image,ImageDraw,ImageFilter,ImageChops
from pathlib import Path
import math, random, hashlib, json
R=Path(__file__).parent; A=R/'assets'; TAU=math.tau
def clamp(x):return max(0,min(1,x))
def sheet(name,frames,cols,n):
    stride=n+4
    out=Image.new('RGBA',(cols*stride,math.ceil(len(frames)/cols)*stride))
    for i,f in enumerate(frames):
        assert f.size==(n,n) and f.mode=='RGBA' and f.getchannel('A').getbbox()
        out.paste(f,(i%cols*stride+2,i//cols*stride+2))
    out.save(A/name,optimize=True)
    return dict(name=name,frames=len(frames),cell=n,stride=stride,cols=cols,sha256=hashlib.sha256((A/name).read_bytes()).hexdigest())
# Local fallback face motion is intentionally separate from the ImageGen-derived import.
# Reuse the original painted eyes/mouth and animate coherent feature parameters.
old=Image.open(A/'pom-faces.png').convert('RGBA')
faces=[]
for state in range(5):
    for j in range(8):
        t=j/8; pulse=math.sin(TAU*t)
        key=([0,0,1,1,1,0,0,0][j] if state==0 else [0,7,2,2,2,7,0,0][j] if state==1 else 4 if state==2 else 3 if state==3 else 5)
        src=old.crop((key%4*256,key//4*256,(key%4+1)*256,(key//4+1)*256)).resize((192,192),Image.Resampling.LANCZOS)
        if state>=2:
            # Independent eye and mouth deformation, no whole-face hopping.
            eye=[1.0,1.10,1.22][state-2]+.055*pulse
            mouth=[1.02,1.20,1.35][state-2]+.07*math.sin(TAU*t+.9)
            anchors=[(0,0),(.37,.37),(.46,.53-(.53-.46)*eye),(.53,.53),(.60,.53+(.60-.53)*eye),(.65,.65),(.71,.75-(.75-.71)*mouth),(.75,.75),(.83,.75+(.83-.75)*mouth),(.94,.94),(1,1)]
            mesh=[]
            for (a,da),(b,db) in zip(anchors,anchors[1:]):
                y0,y1=round(da*192),round(db*192)
                if y1>y0:mesh.append(((0,y0,192,y1),(0,a*192,0,b*192,192,b*192,192,a*192)))
            src=src.transform((192,192),Image.Transform.MESH,mesh,Image.Resampling.BICUBIC)
            d=ImageDraw.Draw(src)
            for k in range(state-1):
                x=109+k*8; y=153+k*2; end=y+5+4*(state-2)+3*pulse
                d.line([(x,y),(x+1,y+3),(x+2,end)],fill=(193,239,255,205),width=2)
                d.ellipse((x,end-2,x+5,end+5),fill=(207,244,255,215))
                d.ellipse((x+1,end,x+2,end+2),fill=(255,255,255,235))
        faces.append(src)
manifest=[sheet('pom-expressions.png',faces,8,192)]
# Coconut: solid dry brown oval with fibrous grain and three eyes. Stable alpha across damage states.
N=256; rng=random.Random(6703); body=Image.new('RGBA',(N,N));p=body.load()
for y in range(N):
    for x in range(N):
        u=(x-128)/94;v=(y-133)/110;z=u*u+v*v
        if z>1.015:continue
        a=clamp((1.015-z)*45);light=clamp(.22+.76*math.sqrt(max(0,1-z))+.16*(-u-v)*.5)
        grain=.90+.10*math.sin(u*47+v*9+2*math.sin(v*8))+.025*rng.uniform(-1,1)
        p[x,y]=(int((68+95*light)*grain),int((34+63*light)*grain),int((18+36*light)*grain),round(a*255))
layer=Image.new('RGBA',body.size);d=ImageDraw.Draw(layer)
for i in range(78):
    x=rng.uniform(48,211);y=rng.uniform(30,224);length=rng.uniform(7,30);tone=rng.choice([(230,175,103,80),(60,31,14,125),(174,107,51,140)])
    d.line([(x,y),(x-2,y+length*.45),(x+2,y+length)],fill=tone,width=rng.choice([1,1,2]))
for x,y,r in [(101,66,7),(126,53,8),(146,67,7)]:
    d.ellipse((x-r,y-r,x+r,y+r),fill=(56,29,18,255));d.arc((x-r,y-r,x+r,y+r),20,160,fill=(202,140,80,200),width=2)
layer.putalpha(ImageChops.multiply(layer.getchannel('A'),body.getchannel('A')));body.alpha_composite(layer)
def crack_state(stage):
    im=body.copy();d=ImageDraw.Draw(im)
    lines=[[(49,95),(83,112),(109,96),(139,132),(130,155),(165,185),(187,224)],[(139,132),(179,114),(210,128)],[(130,155),(99,174),(75,206)],[(109,96),(120,69),(151,31)]]
    for j,pts in enumerate(lines[:1 if stage==1 else 4]):
        d.line(pts,fill=(46,23,14,255),width=7 if stage==2 else 5,joint='curve')
        d.line([(x+2,y+1) for x,y in pts],fill=(236,215,167,255) if stage==2 else (192,136,76,255),width=3 if stage==2 else 2,joint='curve')
    im.putalpha(body.getchannel('A'));return im
manifest.append(sheet('coconut-parts.png',[body,crack_state(1),crack_state(2)],3,N))
# 32 individually baked energy frames. Seamless phase, vertical hot tongues, center stays clear.
auras=[];N=128
for k in range(32):
    t=TAU*k/32;im=Image.new('RGBA',(N,N));p=im.load()
    for y in range(N):
        for x in range(N):
            u=(x-63.5)/64;v=(y-63.5)/64;rr=math.hypot(u,v);a=math.atan2(v,u)
            # Upward flame envelope. Bottom converges into a bright, thin crescent.
            side=.45+.12*math.sin(6*a+t)+.08*math.sin(11*a-t*2)
            rim=math.exp(-((rr-side)/.115)**2)*.65
            upward=0
            for j in range(7):
                lane=(j-3)*.125+.055*math.sin(t*2+j+v*5);length=.62+.23*math.sin(t+j*2.4)
                if -length<v<.37:
                    h=clamp((v+length)/(length+.37))
                    w=.048+.09*h
                    upward=max(upward,math.exp(-((u-lane*(.60+.6*h)) / w)**2)*math.sin(math.pi*h)**.65)
            bottom=math.exp(-((v-.45)/.13)**2)*math.exp(-(u/.53)**4)
            strength=clamp((rim*.65+upward*.83+bottom*.65)*clamp((1-rr)/.12)*clamp((rr-.13)/.18))
            p[x,y]=(255,round(122+126*strength),round(16+220*strength),round(255*strength))
    a=im.getchannel('A');mx=a.getextrema()[1];im.putalpha(a.point(lambda v:round(255*v/max(1,mx))))
    auras.append(im)
manifest.append(sheet('fever-aura.png',auras,8,N))
# Shared baked FX atlas: 32 jackpot, 32 rind-break, 32 coconut reward, 16 slash,
# 8 local crack propagation. Particles are still independent physics sprites.
N=96
def burst_frame(kind,i,count):
    t=i/(count-1);r=random.Random(460+kind);im=Image.new('RGBA',(N,N));d=ImageDraw.Draw(im)
    glow=Image.new('RGBA',(N,N));g=ImageDraw.Draw(glow)
    rad=5+39*t**.73;fade=(1-t)**1.4
    warm=(255,198,77) if kind!=0 else (255,114,150)
    g.ellipse((48-rad,48-rad,48+rad,48+rad),outline=(*warm,int(225*fade)),width=max(1,int(10*(1-t))))
    if t<.28:
        rr=8+19*t/.28
        g.ellipse((48-rr,48-rr,48+rr,48+rr),fill=(255,220,143,int(160*(1-t/.28))))
    im.alpha_composite(glow.filter(ImageFilter.GaussianBlur(4)))
    for j in range(22 if kind==0 else 15):
        a=r.random()*TAU;speed=r.uniform(.70,1.35);dist=rad*speed
        x=48+math.cos(a)*dist;y=48+math.sin(a)*dist
        extent=(5+6*r.random())*fade
        color=(255,242,185) if j%3==0 else warm
        d.line((x,y,x+math.cos(a)*extent,y+math.sin(a)*extent),fill=(*color,int(245*fade)),width=max(1,int(2*fade)))
    if i==count-1:d.point((48,48),fill=(255,220,120,1))
    return im
fx=[]
for kind in range(3):fx.extend(burst_frame(kind,i,32) for i in range(32))
for i in range(16):
    t=i/15;im=Image.new('RGBA',(N,N));d=ImageDraw.Draw(im);fade=(1-t)**1.6
    pts=[(12,70),(28,65),(52,52),(77,27),(83,15),(74,37),(51,60),(25,73)]
    d.polygon(pts,fill=(255,180,47,round(110*fade)));im=im.filter(ImageFilter.GaussianBlur(3))
    d=ImageDraw.Draw(im);d.polygon(pts,fill=(255,245,202,round(245*fade)));fx.append(im)
for i in range(8):
    t=(i+1)/8;im=Image.new('RGBA',(N,N));d=ImageDraw.Draw(im)
    lines=[[(48,48),(36,38),(26,20),(12,16)],[(48,48),(61,42),(75,27),(82,14)],[(48,48),(43,61),(28,70),(22,86)],[(48,48),(61,59),(72,73),(85,80)]]
    for pts in lines:
        end=min(3,int(t*3)+1);a=round(240*(1-.42*t))
        d.line(pts[:end+1],fill=(53,31,10,a),width=4,joint='curve');d.line([(x+1,y+1) for x,y in pts[:end+1]],fill=(255,215,126,a),width=2,joint='curve')
    fx.append(im)
# A final fade frame must retain at least one nonzero alpha pixel.
for f in fx:
    if not f.getchannel('A').getbbox():f.putpixel((48,48),(255,215,126,1))
manifest.append(sheet('hero-fx.png',fx,8,N))
import shutil
imported=R/'asset-source'/'p7-pom'/'pom-expressions.png'
status='local original-art fallback; replace with qualified ImageGen import'
if imported.exists():
    expected='88fa13efaf5bf8eb597fe711d905190c39dc32587bbba2a9273247d53e14b4cf'
    assert hashlib.sha256(imported.read_bytes()).hexdigest()==expected
    assert Image.open(imported).size==(1568,980)
    shutil.copyfile(imported,A/'pom-expressions.png')
    manifest[0]['sha256']=expected
    status='ImageGen atlas imported and checksum verified; human visual approval pending'
(R/'p7-asset-manifest.json').write_text(json.dumps({'fps':30,'assets':manifest,'face_status':status,'source':'original project assets and offline authored frame sprites; optional ImageGen face import'},indent=2),encoding='utf8')
print('P7: 40 local face, 3 coconut damage, 32 aura, 120 shared FX frames; all RGBA and padded.')
