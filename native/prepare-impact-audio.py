"""Offline stereo SFX mastering. Source samples are the previously documented CC0 originals.
48 kHz, signed 16-bit stereo. No runtime synthesis or dependencies."""
from pathlib import Path
import array, math, random, subprocess
R=48000; root=Path(__file__).parent; ref=root/"asset-source"; out=root/"assets"
tau=math.tau
def clip(x,lo=0,hi=1):return max(lo,min(hi,x))
def source(name,seconds,gate=.008,low=0,high=0,stretch=1):
    p=ref/name; af=[]
    if stretch!=1:af += [f"asetrate={int(R*stretch)}",f"aresample={R}"]
    if low:af.append(f"highpass=f={low}")
    if high:af.append(f"lowpass=f={high}")
    args=["ffmpeg","-v","error","-i",str(p),"-ac","1","-ar",str(R)]
    if af:args+=["-af",",".join(af)]
    a=array.array("h");a.frombytes(subprocess.check_output(args+["-f","s16le","-"]))
    s=next((i for i,v in enumerate(a) if abs(v)>gate*32768),0)
    return [v/32768 for v in a[max(0,s-75):max(0,s-75)+int(seconds*R)]]
def synth(d,fn,seed=982):
    n=int(d*R);r=random.Random(seed);lo=mid=0;data=[]
    for i in range(n):
        t=i/R;w=r.uniform(-1,1);lo+=.025*(w-lo);mid+=.17*(w-mid)
        data.append(fn(t,w,lo,mid))
    return data
def env(t,attack,decay):return min(1,t/max(.0001,attack))*math.exp(-t*decay)
def metal(f,d=.55,hard=1):
    # Inharmonic resonant steel modes with a short, bright scrape transient.
    modes=[(1,.62,7),(1.482,.31,13),(2.137,.26,18),(2.765,.18,24),(4.129,.10,35),(5.39,.058,45)]
    return synth(d,lambda t,w,l,m:sum(a*math.sin(tau*f*k*t+.18*math.sin(tau*13*t))*env(t,.0014,dec) for k,a,dec in modes)*hard + (w-m)*env(t,.0006,95)*.23)
def bell(f,d=.9):
    # Tuned, slightly inharmonic mechanical bell rather than square-wave beeps.
    modes=[(1,.60,4.3),(2.007,.32,6.1),(3.013,.14,10),(4.225,.095,14),(5.43,.055,20)]
    return synth(d,lambda t,w,l,m:sum(a*math.sin(tau*f*k*t)*env(t,.0032,dec) for k,a,dec in modes)+.085*(w-m)*env(t,.001,60))
def bass(d=.9,f=102,end=31):
    k=12
    return synth(d,lambda t,w,l,m:env(t,.004,5.5)*(math.sin(tau*(end*t+(f-end)*(1-math.exp(-k*t))/k))*.77+math.sin(tau*2*(end*t+(f-end)*(1-math.exp(-k*t))/k))*.14)+l*env(t,.006,7)*.36)
def mix(name,d,layers,peak=.78,room=.15,drive=0):
    n=int(d*R);L=[0.0]*n;Q=[0.0]*n
    for a,start,gain,pan in layers:
        off=int(start*R);left=math.sqrt((1-pan)*.5)*gain;right=math.sqrt((1+pan)*.5)*gain
        for i in range(min(len(a),max(0,n-off))):L[i+off]+=a[i]*left;Q[i+off]+=a[i]*right
    # Early reflections with cross-channel decorrelation, no runtime reverb.
    for ms,g in ((21,.36),(39,.24),(67,.17),(103,.10),(151,.06)):
        delay=int(ms*R/1000);g*=room
        for i in range(n-1,delay-1,-1):
            L[i]+=Q[i-delay]*g;Q[i]+=L[i-delay]*g*.83
    maxv=max(.01,max(map(abs,L)),max(map(abs,Q)));scale=peak/maxv
    if drive:
        scale=peak/math.tanh(drive)
        L=[math.tanh(x*drive/maxv) for x in L];Q=[math.tanh(x*drive/maxv) for x in Q]
    pcm=array.array("h")
    for i in range(n):
        fade=min(1,i/48,(n-1-i)/(R*.018))
        pcm.extend((int(clip(L[i]*scale*fade,-1,1)*32760),int(clip(Q[i]*scale*fade,-1,1)*32760)))
    (out/(name+".pcm")).write_bytes(pcm.tobytes())
    return maxv
sw=[source(f"swish-{i}.wav",.28,low=90,high=14500) for i in (1,2,4)]
pop=source("squishpop.mp3",.14,low=85,high=12000)
glass=source("glass_breaking.wav",.90,low=140,high=15000)
boom=source("explosion.wav",.85,low=32,high=13000)
coin=source("Coin01.aif",2.45,low=200,high=15000)
rise=source("Rise02.aif",1.55,low=100,high=14500)
# Short, dry blade air: no tonal ring, low-frequency pop, or delayed impact.
blade_sw=[source(f"swish-{i}.wav",.145,gate=.018,low=500,high=14500) for i in (1,2,4)]
def blade(d,seed,decay=38):
    return synth(d,lambda t,w,l,m:((w-m)*.82+(m-l)*1.08)*env(t,.0016,decay)+(w-m)*env(t,.0006,105)*.34,seed)
for i,a in enumerate(blade_sw):
    mix("slice"+str(i),.14,[(blade(.14,550+i*71,36+i*4),0,.95,(-.22,0,.22)[i]),(a,0,.92,(.18,-.10,-.18)[i])],.88,.025,1.15)
for i,name in enumerate(("combo","combo2")):
    mix(name,.15,[(blade(.15,750+i*97,34-i*3),0,1.03,-.14),(blade_sw[(i+1)%3],0,1.10,.18)],.91,.03,1.2)
# Fibrous fruit and rind: no pitched bells while chopping. Two distinct materials.
def tear(d,seed,hard):
    r=random.Random(seed)
    # Many independent short grain ruptures, with band-limited swish and crackle.
    strikes=[(r.uniform(0,d*.63),r.uniform(.10,.50),r.uniform(55,170)) for _ in range(20)]
    def sample(t,w,l,m):
        texture=(w-m)*.46+(m-l)*.90+l*.14
        snap=sum(g*math.exp(-(t-at)*rate) for at,g,rate in strikes if t>=at)
        return texture*(env(t,.002,19 if hard else 13)*.55+snap*.45)*(1+.2*math.sin(t*317))
    return synth(d,sample,seed)
for i in range(3):
    # Spinner can generate a valid cut every 35ms. Keep each voice short and dry.
    mix("charge"+str(i),.105,[(blade(.105,1151+i*93,48+i*4),0,1.08,(-.20,0,.20)[i]),(blade_sw[i],0,.76,.04),(tear(.08,191+i,False),0,.24,-.08)],.85,.02,1.16)
# Thick upholstery/leather ripping, with paper fibres and a small crunchy rind layer.
leather=tear(.24,831,True);paper=tear(.19,1771,True)
mix("husk",.31,[(sw[1],0,.92,-.18),(leather,.006,1.10,.13),(paper,.035,.63,-.21),(pop,.027,.14,0)],.84,.13,1.45)
mix("crack",.38,[(sw[2],0,.88,.16),(leather,.006,.96,-.14),(paper,.023,.94,.25),(glass,.041,.19,.06),(bass(.21,145,55),.013,.27,0)],.87,.16,1.45)
mix("break",.87,[(sw[0],0,.75,-.20),(leather,.002,1.0,0),(paper,.024,.92,.28),(glass,.023,.50,-.24),(pop,.053,.43,.22),(bass(.52,120,38),.008,.88,0)],.90,.21,1.55)
# Cinema hit: fast transient and weight in both sub bass and small-speaker audible bass.
rumble=synth(1.45,lambda t,w,l,m:(l*.9+(m-l)*.24)*env(t,.003,3.8))
thump=synth(.31,lambda t,w,l,m:(math.sin(tau*(165*t-110*t*t))*.61+math.sin(tau*(95*t-80*t*t))*.54+(m-l)*.9)*env(t,.0017,16))
for name,extra,dur,weight in (("bomb",.56,1.35,1.0),("crash",.94,1.72,1.28)):
    mix(name,dur,[(boom,0,1.48,0),(bass(dur,114,34),0,1.90*weight,0),(thump,0,1.34*weight,0),(rumble,.021,1.36*weight,0),(glass,.016,extra,.23),(glass,.065,extra*.45,-.41),(paper,.008,.25,-.1)],.94,.26,2.05)
mix("damage",.60,[(glass,0,.68,.11),(paper,.005,.63,-.16),(bass(.27,105,47),0,.32,0)],.67,.16)
# Reward only: original mechanical jackpot / treasure-reveal fanfare. No commercial sample.
rng=random.Random(1379);notes=(523.25,659.25,783.99,1046.50,1318.51,1567.98)
bells=[bell(f,1.05) for f in notes];metals=[metal(f,.36) for f in (1450,1720,2130,2590)]
layers=[(bass(.88,105,36),0,.82,0),(coin,.04,1.1,.02),(rise,.0,.43,0),(glass,0,.19,.14)]
# Coin waterfall is irregular, not a series of 8-bit pips.
for i in range(67):
    t=.018+i*.024+max(0,i-32)**2*.00070
    layers.append((metals[i%4],t,rng.uniform(.12,.30),rng.uniform(-.88,.88)))
    if i%6==0:layers.append((coin[:int(.15*R)],t+.013,.14,rng.uniform(-.5,.5)))
for i,j in enumerate((0,1,2,3,4,2,3,4,5,4,3,5)):
    layers.append((bells[j],.08+i*.14,.51 if i<8 else .40,(-.36 if i%2 else .36)))
for j in (0,2,3,5):layers.append((bells[j],1.86,.63,(-.36 if j%2 else .36)))
layers.append((bass(.92,98,40),1.84,.47,0))
mix("bonus",3.75,layers,.95,.35,1.55)
mix("fuse",.51,[(synth(.48,lambda t,w,l,m:(w-m)*(.26+.10*math.sin(t*91))*math.sin(math.pi*t/.48)+.12*(m-l)),0,.55,.02)],.25,.04)
# Pom entrance: compact dramatic three-beat arcade call with an airy rising sword accent.
mix("arrival",.59,[(bell(f,.20),j*.105,.30,(-.18 if j%2 else .18)) for j,f in enumerate((392,523.25,783.99))]+[(bass(.23,130,67),0,.68,0),(bass(.25,170,84),.21,.54,0),(sw[1],.095,.29,0)],.59,.075,.55)
# Durian threat: low skin drum + rising rough air, not a notification chord.
threat=synth(.42,lambda t,w,l,m:env(t,.035,6)*((m-l)*(.6+t)+.16*math.sin(tau*(84*t+115*t*t))),19102)
mix("warning",.59,[(bass(.26,126,55),0,.63,0),(threat,.022,.67,0),(bass(.25,105,42),.20,.54,0),(tear(.13,3312,True),.16,.14,.18)],.55,.065,.45)
mix("urgent",.59,[(bass(.20,145,65),0,.64,-.12),(bass(.22,165,73),.16,.72,.12),(threat,.035,.46,0)],.56,.05)
# Rank-up stinger: a brief anime power-up, without a notification-like chord.
rankRush=synth(.33,lambda t,w,l,m:env(t,.018,9)*((m-l)*.65+.19*math.sin(tau*(440*t+1550*t*t))),19601)
mix("fever",.38,[(rankRush,0,.85,0),(bass(.22,165,85),.05,.54,0),(sw[0],0,.25,-.12)],.63,.055,.7)
# The owner's exact reference is the final cue in Joth's CC0 preview (Menu Error).
joth=array.array("f")
joth.frombytes(subprocess.check_output(["ffmpeg","-v","error","-i",str(ref/"joth-menu-error.mp3"),"-af","aresample=48000,asetrate=58560,aresample=48000,highpass=f=120,lowpass=f=6700","-ac","1","-f","f32le","-"]))
start=next(i for i,v in enumerate(joth) if abs(v)>.008)
joth=list(joth[max(0,start-96):max(0,start-96)+int(.32*R)])
mix("blue-rank",.34,[(joth,0,1,0)],.54,.025,.35)
# Original four-beat Fever accompaniment, short wooden/skin percussion.
# The 2-second buffer loops only during Fever. The action never waits for the beat.
skin=synth(.18,lambda t,w,l,m:env(t,.002,32)*(math.sin(tau*(118*t-95*t*t))*.65+(m-l)*.45),17723)
wood=synth(.075,lambda t,w,l,m:env(t,.0009,76)*(math.sin(tau*610*t)*.38+math.sin(tau*923*t)*.18+(w-m)*.35),17724)
tick=synth(.05,lambda t,w,l,m:env(t,.0007,120)*((w-m)*.65+(m-l)*.24),17725)
layers=[]
for j in range(4):
    at=j*.5
    layers.append((skin,at,.8 if j%2==0 else .60,0))
    layers.append((wood,at+.25,.70 if j%2 else .48,-.28 if j%2 else .28))
    layers.append((tick,at+.125,.24,-.38))
    layers.append((tick,at+.375,.32,.38))
# Keep the accepted rhythmic pattern; add a restrained syncopated original pluck.
for j,f in enumerate((220,277.18,329.63,277.18,246.94,293.66,329.63,369.99)):
    pluck=synth(.20,lambda t,w,l,m,f=f:env(t,.008,17)*(.78*math.sin(tau*f*t)+.22*math.sin(tau*2*f*t)),18500+j)
    layers.append((pluck,j*.25+.055,.22,(-.28 if j%2 else .28)))
mix("fever-bed",2.0,layers,.65,.04,.6)
heavy=synth(.19,lambda t,w,l,m:env(t,.0025,24)*(.82*math.sin(tau*(98*t-115*t*t))+.24*(m-l)),19001)
snare=synth(.12,lambda t,w,l,m:env(t,.0018,44)*(.64*(w-m)+.30*(m-l)+.20*math.sin(tau*185*t)),19002)
extra=[]
for j in range(4):
    extra.append((heavy,j*.5,.90 if j%2==0 else .72,0))
    extra.append((snare,j*.5+.25,.46,(-.17 if j%2 else .17)))
    if j in (1,3):extra.append((heavy,j*.5+.375,.48,0))
mix("fever-drums",2.0,extra,.57,.025,.55)
# Pre-baked tape-stop gesture using our own rhythm, not an osu! sample.
music=array.array("h");music.frombytes((out/"fever-bed.pcm").read_bytes())
d=.42;pos=0;slow=[]
for i in range(int(d*R)):
    t=i/R;u=t/d;pos+=1-.78*u
    j=min(len(music)//2-2,int(pos));v=pos-j
    sample=((music[j*2]+music[j*2+1])*(1-v)+(music[j*2+2]+music[j*2+3])*v)/65536
    slow.append(sample*(1-u)**1.25)
drop=synth(.40,lambda t,w,l,m:env(t,.008,8)*(.62*math.sin(tau*(420*t-350*t*t))+.22*math.sin(tau*(840*t-700*t*t))+.10*(m-l)),25101)
mix("combo-lost",.44,[(slow,0,.24,0),(drop,.025,.72,0)],.48,.045,.55)
# Short payout transient; number animation supplies the timing and pitch.
# Electronic payout bell + two tiny inharmonic metal coin impacts per paid increment.
tickPay=synth(.108,lambda t,w,l,m:env(t,.0026,34)*(.64*math.sin(tau*880*t)+.23*math.sin(tau*1760*t)+.10*math.sin(tau*2640*t))+.12*(m-l)*env(t,.0018,65),19003)
coinDrop=metal(1830,.085);coinDrop2=metal(2370,.075)
mix("jackpot-tick",.115,[(tickPay,0,.9,0),(bell(1318.51,.075),.022,.44,0),(coinDrop,.032,.20,-.40),(coinDrop2,.062,.14,.42)],.57,.09,.55)
# Original stylized cartoon chirp for very high Pom jackpots only (no recorded voice).
yelp=synth(.29,lambda t,w,l,m:env(t,.019,8)*(sum((.48 if k==1 else .28/k)*math.sin(tau*k*(380*t+360*t*t-980*t*t*t)) for k in range(1,7))+.10*(m-l)),19004)
mix("pom-yelp",.29,[(yelp,0,1,0)],.43,.025)
# Replace the long competing coin waterfall with a short juicy payoff; ticks take over.
# A compact slot-machine payout opening with a real CC0 coin cue and irregular coin fall.
reward=[(pop,0,.62,-.09),(bass(.30,118,44),0,.44,0),(tear(.18,4462,False),.008,.30,.11),(coin[:int(.24*R)],.025,.26,0)]
for i,f in enumerate((659.25,830.61,987.77,1318.51)):
    reward.append((bell(f,.16),.035+i*.052,.39,(-.14 if i%2 else .14)))
for i,t in enumerate((.085,.139,.173,.246,.303,.361,.445,.525)):
    reward.append((metals[i%4],t,.11+(.025*(i%3)),(-.54 if i%2 else .48)))
mix("bonus",.68,reward,.65,.10,.68)
# Coconut is dry hard shell, not the leathery durian. Separate call, tap, crack and break.
shell=tear(.12,17726,True)
mix("coco-call",.32,[(wood,0,.95,-.15),(wood,.12,.8,.15),(skin,.12,.28,0)],.58,.05)
mix("coco-tap",.105,[(wood,0,1.1,0),(shell,0,.55,.18)],.79,.02)
mix("coco-crack",.145,[(wood,0,.74,-.1),(shell,0,1.0,.1),(paper,.014,.55,-.18)],.83,.025)
mix("coco-break",.24,[(skin,0,.65,0),(shell,0,1.2,.12),(paper,.018,.75,-.2),(wood,.06,.36,.2)],.87,.035)
# P18: recorded dry paper leads, wet texture under it, low-level steel tail.
# Each cut remains one PCM buffer/voice. All non-cut sounds are unchanged.
def recording(name,start,length,duration,low,high):
    raw=array.array("f")
    raw.frombytes(subprocess.check_output(["ffmpeg","-v","error","-i",str(ref/name),"-ac","1","-ar",str(R),"-af",f"highpass=f={low}:p=2,lowpass=f={high}:p=2","-f","f32le","-"]))
    raw=raw[int(start*R):int((start+length)*R)]
    if len(raw)<R*.025:raise ValueError(name+" empty selection")
    n=int(duration*R);ratio=len(raw)/n
    v=[]
    for i in range(n):
        at=i*ratio;j=min(int(at),len(raw)-1);u=at-j
        v.append(raw[j]*(1-u)+raw[min(j+1,len(raw)-1)]*u)
    rms=math.sqrt(sum(x*x for x in v)/n)
    if rms<.0001:raise ValueError(name+" silent selection")
    # Soft crest compression, not an added percussive transient.
    v=[math.tanh(x*.62/rms)*min(1,i/(R*.004),(n-1-i)/(R*.014)) for i,x in enumerate(v)]
    rms=math.sqrt(sum(x*x for x in v)/n)
    return [x/rms for x in v]
# Original CC0 steel recording: only the quiet decaying middle/tail, no contact transient.
# Keep its natural frequencies, no oscillator, no pitchy bell or duplicated echo.
def steel_tail(name,start,length):
    raw=array.array("f")
    raw.frombytes(subprocess.check_output(["ffmpeg","-v","error","-i",str(ref/name),"-ac","1","-ar",str(R),"-af","highpass=f=1450:p=2,lowpass=f=4300:p=2","-f","f32le","-"]))
    v=raw[int(start*R):int((start+length)*R)]
    rms=math.sqrt(sum(x*x for x in v)/len(v))
    return [x/max(rms,1e-9)*min(1,i/(R*.025),(len(v)-1-i)/(R*.055))**2 for i,x in enumerate(v)]
resonances=[steel_tail("machete_vs_spatula_1.wav",.345,.140),steel_tail("machete_vs_spatula_2.wav",.100,.135)]
def cut_master(name,index,seconds,shell=False):
    n=int(max(.260,seconds)*R);drydur=.185
    starts=(.235,.249,.220);lengths=(.170,.153,.181)
    dry=recording("paper-rip-luckius.mp3",starts[index%3],lengths[index%3],drydur,450,3850)
    wet_names=("wet-squish02.mp3","wet-squish05.mp3","wet-squish06.mp3")
    wet=recording(wet_names[index%3],(.036,.104,.065)[index%3],(.118,.115,.140)[index%3],min(.096,seconds-.008),140,2700)
    left=[0.]*n;right=[0.]*n
    def add(v,offset,gain,pan):
        off=int(offset*R);l=math.sqrt((1-pan)*.5)*gain;q=math.sqrt((1+pan)*.5)*gain
        for k,x in enumerate(v[:max(0,n-off)]):left[k+off]+=x*l;right[k+off]+=x*q
    pan=(-.10,0,.10)[index%3]
    pom=name.startswith("charge")
    coconut=name.startswith("coco-")
    durian=name in ("husk","crack","break")
    def decay(v,rate):
        return [x*math.exp(-rate*i/R) for i,x in enumerate(v)]
    add(decay(dry,8.5),0,.24 if pom else .65 if coconut else .39,pan)
    # CC0 close-mic actual apple slices; crop the fibrous penetration BEFORE the board-like snap.
    fruit=recording("vrymaa-apple-slice-preview.mp3",(2.605,7.305,10.36)[index%3],(.13,.13,.14)[index%3],min(.068,seconds-.010),210,3200)
    add(decay(fruit,21),.003,.44 if pom else .19 if coconut else .49 if durian else .57,-pan*.65)
    # Wet impact arrives at the beginning; do not carry the water as a long hiss.
    add(decay(wet,12),.003,2.65 if pom else .38 if coconut else 1.78,-pan)
    splash=recording(("rubberduck-splash_03.ogg","rubberduck-splash_06.ogg","rubberduck-splash_14.ogg")[index%3],(.036,.020,.015)[index%3],(.150,.175,.160)[index%3],min(.100,seconds-.016),180,2700)
    add(decay(splash,19),.008,1.03 if pom else .24 if coconut else .49 if durian else .76,-pan)
    # Barely audible real resonance behind the fruit, only the already-decaying tail.
    add(resonances[index%2],.094,.038 if pom else .048,pan*.35)
    if pom:
        # Real wet plant tissue, rather than a louder paper scrape.
        plant=recording(("peel_pumpkin_01.ogg","cut_pumpkin_01.ogg","cut_pumpkin_03.ogg")[index%3],(.565,1.515,1.065)[index%3],(.205,.155,.125)[index%3],min(.096,seconds-.004),260,4200)
        add(plant,.003,1.05,pan)
        gel=recording(wet_names[(index+1)%3],(.036,.104,.065)[(index+1)%3],.115,min(.058,seconds-.039),140,1900)
        add(gel,.039,.58,0)
    if coconut or durian:
        leaf=recording(("rustle02.flac","rustle09.flac","rustle10.flac")[index%3],(.115,.042,.060)[index%3],(.19,.145,.20)[index%3],min(.14,seconds-.003),500,4200)
        add(leaf,.003,.78 if coconut else .50,pan)
    if durian:
        # A short original low thump under the same blade, no long sub-bass drone.
        thump=synth(.085,lambda t,w,l,m:env(t,.0025,48)*(math.sin(tau*(125*t-340*t*t))+.25*math.sin(tau*(250*t-680*t*t))),7192+index)
        power=math.sqrt(sum(v*v for v in thump)/len(thump))
        add([v/power for v in thump],.004,.34 if name!="break" else .46,0)
    if not coconut:
        # Start the soft juicy crunch early and let it carry into the release.
        bite=recording("apple_bite.ogg",(.154,.330,.470)[index%3],.124,min(.064,seconds-.014),190,2900)
        add(decay(bite,24),.006,.29 if pom else .26 if durian else .27,-pan)
        if name.startswith("combo"):
            # Original short anime energy sweep; subtle, not a bell or wood click.
            d=.105; k=1 if name=="combo" else 1.22
            energy=synth(d,lambda t,w,l,m:env(t,.008,26)*(.65*(m-l)+.22*math.sin(tau*k*(1750*t-5200*t*t))+.10*math.sin(tau*k*(2540*t-6300*t*t))),2611+index)
            power=math.sqrt(sum(v*v for v in energy)/len(energy))
            add([v/power for v in energy],.009,.085 if name=="combo" else .13,0)
            # Phrase answer: one brief rounded pitched accent within the cut, no extra voice.
            f=523.25 if name=="combo" else 659.25
            note=synth(.080,lambda t,w,l,m:env(t,.007,32)*(.8*math.sin(tau*f*t)+.2*math.sin(tau*2*f*t)),25201+index)
            power=math.sqrt(sum(v*v for v in note)/len(note))
            add([v/power for v in note],.029,.075 if name=="combo" else .11,0)
    if shell:
        # Preserve the recognizable hard-shell material and payoff, under the tear.
        old=array.array("h");old.frombytes((out/(name+".pcm")).read_bytes())
        initial=old[:min(len(old),int(.14*R)*2)]
        oldrms=math.sqrt(sum((x/32768)**2 for x in initial)/len(initial)) or 1
        off=int(.006*R)
        for k in range(min(len(old)//2,n-off)):
            fade=min(1,k/(R*.008));gain=(.23 if coconut or name=="break" else .10)*fade
            left[k+off]+=gain*math.tanh(old[k*2]/32768/oldrms*.60)
            right[k+off]+=gain*math.tanh(old[k*2+1]/32768/oldrms*.60)
    # Level-match lead, leave -1.2dBFS headroom. No bass thud/wood click on soft cuts.
    # Do not boost the onset; a quiet, curved attack is applied after all normalization.
    lead=min(n,int(.14*R));head=min(lead,int(.015*R))
    rms=math.sqrt(sum(left[k]**2+right[k]**2 for k in range(lead))/(2*lead))
    # Gentle offline crest control keeps quiet variants from disappearing.
    limit=max(rms,1e-9)*2.25
    left=[limit*math.tanh(x/limit) for x in left]
    right=[limit*math.tanh(x/limit) for x in right]
    # Tame aggressive 15ms attacks without eliminating the material transient.
    power=sum(left[k]**2+right[k]**2 for k in range(lead));front=sum(left[k]**2+right[k]**2 for k in range(head))
    tame=min(1,math.sqrt(.12*max(0,power-front)/max(1e-9,.88*front)))
    for k in range(min(n,int(.035*R))):
        t=clip((k-head)/(R*.020));gain=tame+(1-tame)*t*t*(3-2*t)
        left[k]*=gain;right[k]*=gain
    # Match delivered levels across all cut types, including charged cuts.
    rms=math.sqrt(sum(left[k]**2+right[k]**2 for k in range(lead))/(2*lead))
    peak=max(max(map(abs,left)),max(map(abs,right)));scale=min((.19 if pom else .18)/max(rms,1e-9),.63/max(peak,1e-9))
    pcm=array.array("h")
    for k in range(n):
        fade=min(1,k/(R*.0018),(n-1-k)/(R*.010))
        pcm.extend((int(clip(left[k]*scale*fade,-1,1)*32760),int(clip(right[k]*scale*fade,-1,1)*32760)))
    (out/(name+".pcm")).write_bytes(pcm.tobytes())
for i,name in enumerate(("slice0","slice1","slice2","combo","combo2","charge0","charge1","charge2")):
    cut_master(name,i,.105 if name.startswith("charge") else .15 if name.startswith("combo") else .14)
for i,name in enumerate(("husk","crack","break","coco-tap","coco-crack","coco-break")):
    cut_master(name,i,(out/(name+".pcm")).stat().st_size/(R*4),True)
# Offline 8% short room: no XAudio reverb, additional voice, or runtime filtering.
# Match the earlier lead RMS at 90% amplitude after a gentle high-frequency softening.
for name in ("slice0","slice1","slice2","combo","combo2","charge0","charge1","charge2","husk","crack","break","coco-tap","coco-crack","coco-break"):
    p=out/(name+".pcm");raw=array.array("h");raw.frombytes(p.read_bytes())
    n=len(raw)//2;tail=int(.055*R);dry=[[0.]*(n+tail) for _ in range(2)]
    for c in (0,1):
        low=0
        for k in range(n):
            x=raw[k*2+c]/32768;low+=.42*(x-low)
            dry[c][k]=.65*x+.35*low
    taps=[(int(ms*R/1000),weight) for ms,weight in ((12,.37),(23,.27),(37,.22),(52,.14))]
    wet=[[0.]*(n+tail) for _ in range(2)]
    for c in (0,1):
        for k in range(n+tail):
            wet[c][k]=.92*dry[c][k]+.08*sum(weight*dry[1-c][k-delay] for delay,weight in taps if k>=delay)
    lead=min(n,int(.14*R))
    a=sum((raw[k]/32768)**2 for k in range(lead*2))
    b=sum(wet[c][k]**2 for c in (0,1) for k in range(lead))
    scale=.80*math.sqrt(a/max(b,1e-12))
    result=array.array("h")
    for k in range(n+tail):
        # 24ms smoothstep attack, baked into the final PCM; never delay the trigger.
        t=clip(k/(R*.024));attack=t*t*(3-2*t)
        fade=min(1,(n+tail-1-k)/(R*.010))*attack
        result.extend(int(clip(wet[c][k]*scale*fade,-1,1)*32760) for c in (0,1))
    p.write_bytes(result.tobytes())
# Rare rewards, not another cut voice. Reuse the documented CC0 water material.
wetburst=recording("rubberduck-splash_06.ogg",.020,.175,.20,130,4200)
wetfall=recording("rubberduck-splash_14.ogg",.015,.160,.26,160,3600)
mix("bonus",.68,reward+[(wetburst,.006,.30,-.18),(wetfall,.086,.22,.26)],.65,.10,.88)
# Coconut clear: shell snap, broad splash, short bright three-note arcade confirmation.
mix("coco-break",.49,[(skin,0,.46,0),(shell,0,.66,.12),(paper,.012,.30,-.2),(wetburst,.018,.37,.10),(wetfall,.09,.22,-.27)]+[(bell(f,.17),.065+j*.085,.28,(-.14 if j%2 else .14)) for j,f in enumerate((523.25,659.25,783.99))],.61,.08,.50)
# Time warp: one coherent air/water tone with genuinely changing playback speed.
# Same source motif downward for slow, upward for acceleration and return.
warp_src=synth(.95,lambda t,w,l,m:.55*math.sin(tau*360*t)+.24*math.sin(tau*721*t)+.12*(m-l)+.09*math.sin(tau*1085*t),30301)
def warp(d,a,b):
    v=[];pos=0
    for i in range(int(d*R)):
        u=i/(d*R);rate=a+(b-a)*u*u*(3-2*u);pos+=rate
        j=min(int(pos),len(warp_src)-2);frac=pos-int(pos)
        v.append((warp_src[j]*(1-frac)+warp_src[j+1]*frac)*min(1,u/.06)*(1-u)**.65)
    return v
mix("elixir",.42,[(warp(.35,1.25,.25),0,1,0),(sw[0],.025,.25,-.12)],.49,.06,.48)
mix("hex",.42,[(warp(.35,.65,1.85),0,1,0),(sw[1],.025,.22,.12)],.49,.06,.48)
mix("time-resume",.32,[(warp(.26,.40,1.1),0,1,0)],.39,.06,.40)
mix("time-settle",.26,[(warp(.22,1.35,1.0),0,1,0)],.35,.06,.40)
# One baked release voice. 2/3/4 quiet, staggered fruit cuts, no katana or fabricated hits.
def mono_pcm(name):
    a=array.array("h");a.frombytes((out/(name+".pcm")).read_bytes())
    return [(a[i]+a[i+1])/65536 for i in range(0,len(a),2)]
softcuts=[mono_pcm(n) for n in ("slice0","slice1","slice2")]
for n in (2,3,4):
    # Sheathe: quiet rounded click, then successive real cut echoes.
    sheath=synth(.055,lambda t,w,l,m:env(t,.003,66)*(.64*(m-l)+.36*math.sin(tau*850*t)),31160)
    layers=[(sheath,0,.19,0),(warp(.19,.42,1.18),.018,.085,0)]
    for i in range(n):
        layers.append((softcuts[i%3],.065+i*.055,.92-.10*i,(-.19 if i%2 else .19)))
    mix("release"+str(n),.30+n*.055,layers,.48,.035,.35)
print("Stereo cinematic SFX ready:",sum(p.stat().st_size for p in out.glob("*.pcm")),"PCM bytes")
