#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <random>
#include <vector>

namespace kh {
constexpr float Pi=3.14159265358979323846f;
inline float clamp(float x,float lo,float hi){return std::max(lo,std::min(hi,x));}
struct V {
    float x=0,y=0;
    V operator+(V b)const{return{x+b.x,y+b.y};}
    V operator-(V b)const{return{x-b.x,y-b.y};}
    V operator*(float s)const{return{x*s,y*s};}
    V operator/(float s)const{return{x/s,y/s};}
    V& operator+=(V b){x+=b.x;y+=b.y;return *this;}
};
inline float dot(V a,V b){return a.x*b.x+a.y*b.y;}
inline float cross(V a,V b){return a.x*b.y-a.y*b.x;}
inline float len2(V a){return dot(a,a);}
inline float len(V a){return std::sqrt(len2(a));}
inline V norm(V a){float n=len(a);return n>.0001f?a/n:V{1,0};}
inline V perp(V a){return{-a.y,a.x};}
inline V rot(V v,float a){float c=std::cos(a),s=std::sin(a);return{v.x*c-v.y*s,v.x*s+v.y*c};}
inline V mix(V a,V b,float t){return a+(b-a)*t;}
inline float ease(float t){t=clamp(t,0,1);return t*t*(3-2*t);}
enum Kind {Melon,Tangerine,Lemon,Apple,Plum,Dragon,Durian,Pom,Bomb,Coconut,Banana,Elixir,Hex,Eggplant,KindCount};
enum Route {Across,Drop,Approach};
enum Cue {Slice,Combo,Combo2,Charge0,Charge1,Charge2,Husk,Crack,Break,Boom,Crash,Damage,Bonus,Fuse,Arrival,Warning,Urgent,FeverCue,CocoCall,CocoTap,CocoCrack,CocoBreak,JackpotTick,PomYelp,BlueCue,ComboLost,ElixirCue,HexCue,TimeResume,Release2,Release3,Release4,TimeSettle,CueCount};
inline bool isCut(Cue cue){return (cue>=Slice&&cue<=Break)||(cue>=CocoTap&&cue<CocoBreak);}
constexpr int ComboGold=12,ComboRed=36,ComboBlue=88;
inline bool rankAccent(int combo){return combo==ComboGold||combo==ComboRed||combo==ComboBlue;}
inline int cutRank(int combo){return combo>=ComboBlue?3:combo>=ComboRed?2:combo>=ComboGold?1:0;}
inline float cutPitch(Cue cue,int combo){return isCut(cue)?1.f+.18f*std::min(1.f,std::max(0,combo-1)/float(ComboBlue-1)):1.f;}
constexpr size_t TrailCap=128,ScarCap=12,FruitScarCap=4,StainCap=16,MarkCap=ScarCap+StainCap,StrikeCap=32;
constexpr float ScarLife=3.6f,StainLife=.85f,ReleaseLead=.065f,ReleaseBeat=.055f,ReleaseFlash=.15f;
struct Gesture {
    V end{},dir{1,0};float amount=0,at=-10;
    bool advance(V a,V b,V direction,float now,float inside,float need){
        if(now-at>.10f||dot(dir,direction)<.25f||len2(a-end)>16.f)amount=0;
        amount+=inside;end=b;dir=direction;at=now;
        if(amount<need)return false;
        amount=0;return true;
    }
};
inline bool potion(Kind k){return k==Elixir||k==Hex;}
inline bool hero(Kind k){return k==Pom||k==Durian||k==Coconut;}
constexpr uint32_t flesh[]={0xff6763,0xffad41,0xffe98e,0xffe6b0,0xf8a46d,0xffefe1,0xffd264,0xe53265,0xffc255,0xfff4dc,0xffedaf,0x58dbe8,0xb26dea,0xe9ebbc};
constexpr uint32_t seedColor[]={0x543138,0xffeed0,0xe8b643,0x956049,0x9f614c,0x40323f,0xba8b41,0xa91c51,0x484050,0x79482a,0xb79750,0x3788a9,0x8653aa,0xa49565};
constexpr int DurianHits=18, HealthMax=5;
constexpr int fruitPoints[]={13,11,17,19,23,29,333,0,0,111,19,0,0,33};
inline float cutGain(int combo,float power){return .70f*clamp(power,.9f,1.1f)*(combo>=ComboBlue?.90f:combo>=ComboRed?.95f:1.f);}
constexpr float PomFuse=4.4f, OverCooldown=1.f, SlashLife=.12f;
constexpr float HudDefaultY=-1.f; // automatic top margin until dragged
inline int slashFrame(float age){return age>=0&&age<SlashLife?std::min(15,int(age*16/SlashLife)):-1;}
struct Pose {
    V pos;float sx=1,sy=1,angle=0;
    V toWorld(V p)const{return pos+rot({(p.x-50)*sx,(p.y-50)*sy},angle);}
    V toLocal(V p)const{V v=rot(p-pos,-angle);return{50+v.x/sx,50+v.y/sy};}
};
struct Mask {
    int n=0;std::vector<uint8_t> alpha;
    bool solid(int x,int y)const{size_t i=size_t(y)*n+x;return (alpha[i>>3]&(1u<<(i&7)))!=0;}
    void set(int x,int y){size_t i=size_t(y)*n+x;alpha[i>>3]|=uint8_t(1u<<(i&7));}
    bool inside(V p)const{
        if(p.x<0||p.x>=100||p.y<0||p.y>=100||!n)return false;
        int x=std::min(n-1,int(p.x*n/100)),y=std::min(n-1,int(p.y*n/100));
        return solid(x,y);
    }
    // Crop the input segment to the sprite before testing the original alpha samples.
    bool hit(V a,V b,V& at)const{
        V d=b-a;float lo=0,hi=1;
        for(int j=0;j<2;j++){
            float p=j?a.y:a.x,v=j?d.y:d.x;
            if(std::abs(v)<.00001f){if(p<0||p>=100)return false;continue;}
            float x=-p/v,y=(99.999f-p)/v;if(x>y)std::swap(x,y);
            lo=std::max(lo,x);hi=std::min(hi,y);if(lo>hi)return false;
        }
        int steps=std::max(1,int(std::ceil(len(d)*(hi-lo)*n/100.f)));
        for(int i=0;i<=steps;i++){V p=a+d*(lo+(hi-lo)*i/steps);if(inside(p)){at=p;return true;}}
        return false;
    }
    std::array<float,2> chord(V c,V t)const{
        // Use the longest solid run along the actual cut, excluding transparent holes.
        float bestA=0,bestB=0,start=0;bool in=false;
        const float step=100.f/std::max(1,n);
        for(float x=-150;x<=150+step;x+=step){
            bool now=x<=150&&inside(c+t*x);
            if(now&&!in){start=x;in=true;}
            if(!now&&in){if(x-step*.5f-start>bestB-bestA){bestA=start-step*.5f;bestB=x-step*.5f;}in=false;}
        }
        return{bestA,bestB};
    }
};
struct Masks : std::array<Mask,KindCount>{std::array<Mask,7> durianParts;};
inline V platePivot(int n){constexpr V p[]={{74,55},{62,77},{36,76},{25,51},{38,27},{65,27}};return p[n];}
struct Fruit {
    Gesture gesture;float bendAt=-1;
    uint32_t id=0;Kind kind=Apple;Route route=Across;
    V start,pos,prev,delta,hitAt,hitLocal,anchor,stroke{1,0},furthest;
    float age=0,travel=4,arc=0,base=100,size=100,angle=0,spin=0,lastHit=-10,fuse=0,glow=0,nextHiss=.4f,maxAlong=0;
    int hits=0,bonusUnits=0,spinDir=0,hitPlate=-1;float spinTravel=0,lastSpin=-10;uint16_t shell=0;
    bool needsExit=false,chargeAnchored=false,warned=false;
    int requiredCuts=1;
    std::array<V,FruitScarCap> scarAt{},scarDir{};
    int faceState(float time)const{if(bonusUnits>=100)return 4;if(bonusUnits>=50)return 3;if(bonusUnits>=20)return 2;return hits>0&&time-lastHit<8.f/30?1:0;}
    int faceFrame(float time)const{int s=faceState(time);if(s==1)return std::min(7,std::max(0,int((time-lastHit)*30)));if(s==0){float t=std::fmod(std::max(0.f,time+id*.17f),2.2f);return t<8.f/30?std::min(7,int(t*30)):0;}return int(std::max(0.f,time)*30)%8;}
    Pose pose(float time)const{
        float hitAge=time-lastHit;
        float recoil=hitAge>=0&&hitAge<.14f?std::sin(Pi*hitAge/.14f)*std::exp(-hitAge*5):0;
        if(kind==Pom&&hitAge>=0&&hitAge<.14f)recoil=std::cos(hitAge*38)*std::exp(-hitAge*28);
        float wobble=hero(kind)?0:.027f*std::sin(age*(4+std::abs(spin)));
        float flip=(kind<=Dragon||kind==Banana||kind==Eggplant)?1-.11f*(1-std::cos(age*(3+std::abs(spin)))):1;
        constexpr float aspects[]={1.03f,.98f,1.13f,1.02f,.92f,.94f,1.f,1.f,1.f,.94f,1.05f,1.f,1.f,1.f};
        const float aspect=aspects[kind];
        float pulse=kind==Pom?1+.06f*glow:1;
        float squash=kind==Pom?.16f:kind==Durian?.075f:.055f;
        V bump=kind==Pom?norm(hitAt-pos)*(-size*.028f*recoil):V{};
        return{pos+bump,size*(pulse+squash*recoil+wobble)*flip*aspect/100,size*(pulse-squash*.82f*recoil-wobble*.7f)/(100*aspect),angle+(kind==Pom?.17f:.065f)*recoil*(hits%2?1:-1)};
    }
};
enum PieceType {Half,Shell,Pod};
struct Piece {
    Gesture gesture;
    uint32_t id=0;Kind kind=Apple;PieceType type=Half;int sector=0,side=1;
    Pose pose;V velocity,cut,tangent,pivot{50,50};float min=0,max=0,spin=0,age=0,life=.84f;
    int slowGroup=-1;float launchAt=0;
    V recutAt,recutDir;int recutSide=0;float recutMin=0,recutMax=0;
    Pose shownPose()const{Pose p=pose;p.sx*=1-.21f*(1-std::cos(age*5))*.5f;return p;}
    bool inHalf(V q)const{return cross(tangent,q-cut)*side>=0;}
};
enum ParticleType {Juice,Seed,Smoke,Ember,Splash};
struct Particle {V pos,vel;float radius=2,life=.5f,total=.5f;uint32_t color=0xffffff;ParticleType type=Juice;float angle=0;};
struct TrailPoint {V pos;float time=0,speed=0;bool start=false;float life=.23f;};
struct Impact {V pos;int strength=1;uint32_t seed=0;};
struct Strike {V pos;Kind kind=Apple;float time=0,size=100;uint32_t seed=0;float angle=0;bool accent=false,perfect=false,echo=false;float echoEnd=0,releaseAt=0;int group=0;};
struct Mark {V pos,dir;float size=0,born=0;uint32_t color=0,seed=0;bool scar=false;V anchor{};uint32_t owner=0;};
struct Camera { V pivot,offset;float scale=1;V unproject(V p)const{return pivot+(p-pivot-offset)/scale;} };
struct Game {
    const Masks& masks;std::mt19937 rng,fxRng;
    std::vector<Fruit> fruits;std::vector<Piece> pieces;std::vector<Particle> particles;std::vector<TrailPoint> trail;std::vector<Impact> impacts;std::vector<Strike> strikes;std::vector<Mark> marks;
    std::function<void(Cue,float)> sound;
    float width=1600,height=900,time=0,debt=0,nextSpawn=0,nextPom=0,nextDurian=0,nextCoconut=0,lastScore=-10,jackpotNext=0,lastJackpotTick=-10,blueAt=-10,breakAt=-10,lastPhrase=-10;
    int score=0,health=HealthMax,combo=0,gain=0,jackpot=0,phase=0,trialIndex=0,mastery=0,jackpotPending=0,jackpotChunk=0,jackpotDelta=0,phraseCount=0;
    V bluePos{},blueDir{1,0};
    float rankUntil=0,rankRate=1,redReady=0,blueReady=0,potionUntil=0,potionRate=1,nextPotion=95;
    bool nextHex=false;int slowCuts=0;float idleOpportunity=0,lastScar=-10,scarSample=-10;V scarFrom{},scarEnd{},scarDir{1,0};
    // Wall time owns score, fuse, input, cooldown and difficulty; only motion uses the scaled delta.
    float remaining()const{return std::max(0.f,(time<potionUntil?potionUntil:rankUntil)-time);}
    float targetRate()const{return over()?1.f:time<potionUntil?potionRate:time<rankUntil?rankRate:1.f;}
    float worldRate()const{return 1+(targetRate()-1)*clamp(remaining()/.18f,0,1);}
    float motionDelta(float dt)const{
        auto area=[](float r){r=std::max(0.f,r);return r>.18f?r-.09f:r*r/.36f;};
        float r=remaining();return dt+(targetRate()-1)*(area(r)-area(r-dt));
    }
    bool fastAlchemy()const{return time<potionUntil&&potionRate>1;}
    int ordinaryReward(Kind k)const{return fastAlchemy()?(fruitPoints[k]*3+1)/2:fruitPoints[k];}
    void endSlow(bool reward){
        bool burst=reward&&slowCuts>=2;
        // Existing cuts, not new collisions: the same four beats drive echoes and fragments.
        for(auto& s:strikes)if(s.echo&&!s.releaseAt){
            s.releaseAt=burst?time+ReleaseLead+s.group*ReleaseBeat:0;
            if(!burst)s.echo=false;
            s.echoEnd=burst?s.releaseAt+ReleaseFlash:time+.14f;
        }
        for(auto& p:pieces)if(p.slowGroup>=0){
            if(burst){p.launchAt=time+ReleaseLead+p.slowGroup*ReleaseBeat;p.life=std::max(p.life,p.age+.43f);}
            p.slowGroup=-1;
        }
        if(reward){
            if(burst){
                for(auto& p:particles)if(p.type==Juice||p.type==Splash||p.type==Seed)p.vel=p.vel*1.85f;
                play(Cue(int(Release2)+std::min(4,slowCuts)-2));
            }else play(TimeResume);
        }
        slowCuts=0;idleOpportunity=0;
    }
    void awakenTime(int rank){
        if(trial||time<potionUntil)return;
        float& ready=rank==3?blueReady:redReady;
        if(time<ready)return;
        ready=time+12.f;rankRate=rank==3?.30f:.52f;rankUntil=time+(rank==3?2.2f:1.15f);
        for(auto& s:strikes)if(s.echo&&!s.releaseAt)s.echoEnd=std::max(s.echoEnd,rankUntil+.42f);
        play(ElixirCue);
    }
    void takePotion(Kind k){
        if(time<potionUntil)return;
        if(time<rankUntil)endSlow(false);
        rankUntil=0;potionRate=k==Hex?1.35f:.55f;potionUntil=time+(k==Hex?5.f:2.5f);
        play(k==Hex?HexCue:ElixirCue);
    }
    bool trial=false,intro=false;uint32_t nextId=1;
    explicit Game(const Masks& m,uint32_t s=1729):masks(m),rng(s),fxRng(s^0x97b4251u){
        fruits.reserve(26);pieces.reserve(48);particles.reserve(180);trail.reserve(TrailCap);impacts.reserve(5);strikes.reserve(StrikeCap);marks.reserve(MarkCap);reset();
    }
    float range(float a,float b){return a+(b-a)*std::generate_canonical<float,24>(rng);}
    float fx(float a,float b){return a+(b-a)*std::generate_canonical<float,24>(fxRng);}
    bool over()const{return health<=0;}
    float shortSide()const{return std::min(width,height);}
    int rank()const{return over()?0:cutRank(combo);}
    bool fever()const{return rank()>=2;}
    int displayScore()const{return score-jackpotPending;}
    int pomReward(int units)const{
        int raw=5555+55*units;
        int64_t landing=int64_t(score)+raw;
        // A small real jackpot bonus can land on a repeated-digit milestone, not a fake HUD value.
        for(int64_t place=1111;place<=111111111;place=place*10+1){
            for(int d=1;d<=9;d++){int64_t goal=place*d;
                if(goal>=landing&&goal-landing<=555)return raw+int(goal-landing);
            }
        }
        return raw;
    }
    void startPayout(int total){
        jackpot=total;jackpotPending=total;jackpotChunk=std::max(111,((total+16*111-1)/(16*111))*111);
        jackpotNext=time+.055f;jackpotDelta=0;lastJackpotTick=-10;
    }
    void payTick(){
        if(!jackpotPending||time<jackpotNext)return;
        jackpotDelta=std::min(jackpotPending,jackpotChunk);jackpotPending-=jackpotDelta;
        gain=std::min(24,jackpotDelta);lastScore=lastJackpotTick=time;jackpotNext=time+.09f;
        float progress=float(jackpot-jackpotPending)/std::max(1,jackpot);
        play(JackpotTick,1.f+.30f*clamp(.60f*jackpot/18000.f+.40f*progress,0,1));
    }
    float feedbackPower(float speed)const{return .9f+.2f*clamp(speed/(shortSide()*2.f),0,1);}
    Camera camera(bool motion=true)const{
        Camera c;c.pivot={width*.5f,height*.5f};if(!motion)return c;
        for(auto it=strikes.rbegin();it!=strikes.rend();++it){
            float age=time-it->time;bool milestone=it->accent;
            float duration=it->kind==Bomb?(it->size>shortSide()*.35f?.32f:.24f):it->kind==Pom?.24f:it->kind==Durian?.19f:milestone?.07f:0.f;
            if(duration<=0||age<0||age>=duration)continue;
            float fall=1-age/duration;fall*=fall;
            float power=(it->kind==Bomb?(it->size>shortSide()*.35f?23.f:13.f):it->kind==Pom?18.f:it->kind==Durian?10.f:3.f)*clamp(shortSide()/1080,.65f,1.6f);
            V dir{std::cos(it->angle),std::sin(it->angle)};
            c.offset=dir*(std::cos(age*119)*power*fall)+perp(dir)*(std::sin(age*141)*power*.45f*fall);
            c.scale=1+(it->kind==Bomb?.014f:milestone?.002f:.009f)*fall;break;
        }
        // Material-dependent accepted-hit impulse; never move the desktop or trail.
        for(const auto& f:fruits)if(hero(f.kind)&&f.hits>0){
            bool pom=f.kind==Pom;
            float duration=pom?(f.bonusUnits>=50?.12f:.09f):.065f,age=time-f.lastHit;if(age<0||age>=duration)continue;
            float fall=1-age/duration;fall*=fall;
            float power=clamp(shortSide()/1080,.65f,1.6f)*(pom?7.5f+std::min(4.5f,f.bonusUnits*.045f):f.kind==Durian?4.5f:2.8f);
            V dir=f.stroke;V kick=dir*(std::cos(age*119)*power*fall)+perp(dir)*(std::sin(age*141)*power*.45f*fall);
            c.offset+=kick;float magnitude=len(c.offset),cap=clamp(shortSide()*.018f,12.f,24.f);
            if(magnitude>cap)c.offset=c.offset*(cap/magnitude);
            c.scale=std::max(c.scale,1+(pom?.008f:.003f)*fall);break;
        }
        return c;
    }
    void play(Cue c,float power=1){if(sound)sound(c,power);}
    void reset(){
        intro=false;fruits.clear();pieces.clear();particles.clear();trail.clear();impacts.clear();strikes.clear();marks.clear();
        time=debt=jackpotNext=0;score=combo=gain=jackpot=phase=trialIndex=mastery=jackpotPending=jackpotChunk=jackpotDelta=0;health=HealthMax;lastScore=lastJackpotTick=blueAt=breakAt=lastPhrase=-10;phraseCount=slowCuts=0;idleOpportunity=0;lastScar=scarSample=-10;rankUntil=redReady=blueReady=potionUntil=0;rankRate=potionRate=1;nextPotion=95;nextHex=false;nextSpawn=.2f;nextPom=range(58,82);nextDurian=range(32,50);nextCoconut=range(22,37);
    }
    float pace()const{
        float minutes=time/60;
        // First Pom is a deliberate cliff; time adds a steep late-game pressure curve.
        float wave=phase==0?1.f:1.92f+.18f*std::min(phase-1,22);
        float late=std::max(0.f,minutes-8),extreme=std::max(0.f,minutes-13);
        return wave*(1.05f+.045f*std::max(0.f,minutes-2)+.050f*late*late+.15f*extreme*extreme);
    }
    Kind regularKind(){
        if(phase>=1&&range(0,1)<.15f)return Eggplant;
        int k=int(range(0,time<12.f?5.9999f:6.9999f));
        return k==6?Banana:Kind(k);
    }
    Fruit& spawn(Kind k,Route r){
        Fruit f;f.id=nextId++;f.kind=k;f.route=k==Durian?Approach:r;
        float s=clamp(shortSide()*range(.156f,.225f),85,290);
        if(k==Pom)s=shortSide()*.40f;if(k==Durian)s=shortSide()*.32f;if(k==Coconut)s=shortSide()*.17f;if(k==Bomb)s*=.86f;if(potion(k))s=clamp(shortSide()*.15f,86.f,200.f);
        f.base=f.size=s;
        if(k==Eggplant)f.requiredCuts=phase>=4&&time>=480.f?3:2;
        bool left=range(0,1)<.5f;
        float p=pace();f.travel=range(3.4f,4.6f)/std::sqrt(p);f.angle=range(-Pi,Pi);f.spin=range(1.1f,2.8f)*(left?1:-1);
        if(f.route==Across){f.start={left?-s:width+s,range(.24f,.75f)*height};f.delta={width+2*s,range(-.10f,.13f)*height};if(!left)f.delta.x=-f.delta.x;f.arc=range(.05f,.18f)*height;}
        else if(f.route==Drop){f.start={range(.15f,.85f)*width,-s};f.delta={range(-.12f,.12f)*width,height+2*s};f.travel*=.84f;}
        else {f.start={range(.23f,.77f)*width,range(.25f,.48f)*height};f.delta={range(-.18f,.18f)*width,height+s-f.start.y};f.arc=height*.16f;f.size=s*.20f;}
        if(k==Pom){f.route=Approach;f.start={width*.5f,height*.46f};f.delta={};f.arc=0;f.travel=4.1f;f.size=s*.30f;f.angle=0;f.spin=0;f.shell=255;play(Arrival);}
        if(k==Durian){f.start={range(.29f,.71f)*width,range(.29f,.60f)*height};f.delta={range(-.07f,.07f)*width,height*.07f};f.arc=height*.03f;f.travel=range(3.65f,4.05f)/std::min(1.12f,1+.012f*phase);f.size=s*.46f;f.angle=range(-.40f,.40f);f.spin=range(-.65f,.65f);f.shell=63;play(Warning);}
        if(k==Coconut){f.travel=std::max(4.2f,5.6f/std::sqrt(p));f.angle=range(-.25f,.25f);f.spin=range(-.45f,.45f);play(CocoCall);}
        if(potion(k)){f.travel=std::max(2.8f,4.4f/std::sqrt(p));f.angle=range(-.16f,.16f);f.spin=range(-.30f,.30f);}
        f.pos=f.prev=f.start;fruits.push_back(f);return fruits.back();
    }
    void startIntro(){reset();intro=true;spawn(Durian,Approach);}
    void addParticle(V p,V v,float radius,float life,uint32_t c,ParticleType kind){
        if(particles.size()>=180)particles.erase(particles.begin());
        particles.push_back({p,v,radius,life,life,c,kind,fx(0,Pi*2)});
    }
    void burst(V p,uint32_t c,int n,float force=1,ParticleType type=Juice){
        for(int i=0;i<n;i++){
            float a=fx(0,2*Pi),s=fx(55,240)*force;
            addParticle(p,{std::cos(a)*s,std::sin(a)*s-80},type==Seed?fx(3,7):fx(1.8f,4.9f),fx(.29f,.72f),c,type);
        }
    }
    void mark(V at,V dir,float size,uint32_t color,bool scar){
        if(!scar){
            float radius=shortSide()*.035f;
            for(auto& m:marks)if(!m.scar&&m.color==color&&time-m.born<.38f&&len2(m.pos-at)<radius*radius){
                m.pos=mix(m.pos,at,.25f);m.size=std::max(m.size,size);m.born=time;return;
            }
        }
        V anchor=at;
        if(scar){
            float radius=shortSide()*.10f;size_t nearby=0;auto first=marks.end();
            for(auto it=marks.begin();it!=marks.end();++it)if(it->scar&&len2(it->anchor-anchor)<radius*radius){
                ++nearby;if(first==marks.end())first=it;
            }
            if(nearby>=FruitScarCap)marks.erase(first);
        }
        size_t count=0;auto oldest=marks.end();
        for(auto it=marks.begin();it!=marks.end();++it)if(it->scar==scar){++count;if(oldest==marks.end())oldest=it;}
        if(count>=(scar?ScarCap:StainCap))marks.erase(oldest);
        if(scar){
            // Two crossing directions, with small parallel offsets inside each direction, not a fan.
            V axis=norm(dir);if(axis.x<0||(axis.x==0&&axis.y<0))axis=axis*-1.f;
            float gap=shortSide()*.009f,best=1e9f;V bestAt=at,bestDir=axis;
            for(int turn:{0,1}){
                V d=rot(axis,turn*Pi*.36f),n=perp(d);
                for(int lane:{0,1,-1,2,-2}){
                    V p=at+n*(gap*lane);float cost=.60f*turn+.25f*std::abs(lane);int similar=0;
                    if(p.x<0||p.x>width||p.y<0||p.y>height)cost+=2.f;
                    for(const auto& m:marks)if(m.scar){
                        float parallel=std::abs(dot(m.dir,d));
                        if(parallel>.94f){++similar;if(len2(m.anchor-anchor)<std::pow(shortSide()*.10f,2.f))cost+=1.15f;}
                        V delta=p-m.pos;
                        if(parallel>.94f&&std::abs(dot(delta,d))<(size+m.size)*.5f&&std::abs(dot(delta,n))<gap*1.1f)
                            cost+=3.5f*(1-std::abs(dot(delta,n))/(gap*1.1f))+.75f;
                    }
                    cost+=.85f*std::max(0,similar-2);
                    if(cost<best){best=cost;bestAt=p;bestDir=d;}
                }
            }
            at=bestAt;dir=bestDir;
        }
        marks.push_back({at,dir,size,time,color,fxRng(),scar,anchor,0});
    }
    void ownScar(const Fruit& f){
        // Associate only a recent, nearby decorative mark with a real accepted hit.
        auto it=std::find_if(marks.rbegin(),marks.rend(),[&](const Mark& m){
            return m.scar&&!m.owner&&time-m.born<=.06f&&len2(m.anchor-f.pos)<std::pow(f.size*.8f+shortSide()*.08f,2.f);
        });
        if(it==marks.rend())return;
        it->owner=f.id;
        size_t n=0;auto first=marks.end();
        for(auto m=marks.begin();m!=marks.end();++m)if(m->scar&&m->owner==f.id){++n;if(first==marks.end())first=m;}
        if(n>FruitScarCap)marks.erase(first);
    }
    void cutJuice(V p,V direction,uint32_t color,int n,float force=1){
        float s=shortSide();
        mark(p,direction,s*(n>=15?.055f:n>=8?.034f:.022f),color,false);
        if(n>=15){V side=perp(direction)*(fx(0,1)<.5f?-1.f:1.f);mark(p+side*fx(.035f,.075f)*s+direction*fx(-.02f,.03f)*s,side,s*.017f,color,false);}
        float unit=clamp(shortSide()/900,.75f,1.45f);
        for(int i=0;i<n;i++){
            float side=i%2?1.f:-1.f;
            V dir=perp(direction)*side*fx(.75f,1.15f)+direction*fx(-.18f,.62f);
            addParticle(p,dir*(fx(155,410)*unit*force)+V{0,-65},fx(2,4.8f)*unit,fx(.22f,.53f),i%5?color:0xffe9ca,Juice);
        }
    }
    void pomJuice(const Fruit& f,int points){
        V d=f.hitAt-f.pos;float length=len(d);
        V p=f.pos+(length>f.size*.46f?d*(f.size*.46f/length):d);
        burst(p,0xef426c,points==3?5:3,1.3f,Seed);
        cutJuice(p,f.stroke,0xff5778,points==3?4:3,.78f);
    }
    void jackpotBurst(const Fruit& f){
        mark(f.pos,{1,0},f.size*.38f,flesh[Pom],false);
        float unit=clamp(shortSide()/900,.75f,1.45f);
        for(int i=0;i<180;i++){
            float a=fx(0,2*Pi),r=std::sqrt(fx(0,1))*f.size*.33f;V dir{std::cos(a),std::sin(a)};
            V at=f.pos+dir*r;bool liquid=i>=76&&i<158,gold=i>=158;
            V v=dir*fx(liquid?390.f:220.f,liquid?1120.f:830.f)*unit+V{0,-fx(90,300)*unit};
            addParticle(at,v,fx(gold?3.f:liquid?4.f:4.5f,gold?6.5f:liquid?9.f:9.5f)*unit,
                liquid?fx(.40f,.88f):fx(.65f,1.35f),gold?0xffd36f:(i%3?0xe1285a:0xff8fa9),gold?Ember:liquid?Splash:Seed);
        }
    }
    void smoke(V p,float s){
        for(int i=0;i<14;i++)addParticle(p,{fx(-s,s),fx(-s*.9f,-30)},fx(12,32),fx(.48f,.86f),0x595464,Smoke);
    }
    void addStrike(V p,Kind k,float size,V direction={1,0}){
        if(strikes.size()>=StrikeCap)strikes.erase(strikes.begin());
        bool echo=targetRate()<1&&k!=Bomb&&!potion(k);
        int group=std::min(3,slowCuts);
        if(echo)++slowCuts;
        strikes.push_back({p,k,time,size,fxRng(),std::atan2(direction.y,direction.x),false,false,echo,echo?time+remaining()+.42f:0.f,0,group});
    }
    void advanceCombo(bool feat=false){
        ++combo;idleOpportunity=0;
        if(feat||combo%15==0)mastery=std::min(3,mastery+1);
    }
    void announceRank(int previous,V at,V dir={1,0}){
        int current=rank();if(current<=previous||current<2)return;
        if(current==3){blueAt=time;bluePos=at;blueDir=norm(dir);play(BlueCue);}
        else play(FeverCue);
        awakenTime(current);
    }
    void breakCombo(){
        if(combo>=ComboGold){breakAt=time;play(ComboLost);}
        combo=0;if(time<rankUntil&&time>=potionUntil)endSlow(false);rankUntil=0;blueAt=lastPhrase=-10;phraseCount=0;
    }
    Cue phraseCue(int count,Cue base){
        int prior=time-lastPhrase<=.18f?phraseCount:0;
        int next=prior+count;lastPhrase=time;phraseCount=next%4;
        if(base==Combo2||next>=4||count>=3)return Combo2;
        if(base==Combo||count>=2||(prior<2&&next>=2))return Combo;
        return Slice;
    }
    void award(int points,bool bonus=false,bool feat=false){
        advanceCombo(feat);
        int earned=points*(bonus?1:std::max(1,rank()));score+=earned;
        if(!bonus){lastScore=time;gain=std::min(48,earned/2);}debt=std::max(0.f,debt-(phase==0||trial?.42f:.12f));
    }
    void hurt(V p,int amount,Cue cue){
        if(over())return;
        breakCombo();health=std::max(0,health-amount);impacts.push_back({p,amount,fxRng()});play(cue);
        if(cue==Boom||cue==Crash){bool crash=cue==Crash;addStrike(p,Bomb,shortSide()*(crash?.52f:.28f));burst(p,0xffb341,crash?68:38,crash?3.4f:2.4f,Ember);smoke(p,crash?235:160);}
        if(over()){jackpotPending=0;fruits.clear();trail.clear();pieces.clear();particles.clear();strikes.clear();marks.clear();}
    }
    bool any(Kind k)const{return std::any_of(fruits.begin(),fruits.end(),[&](const Fruit& f){return f.kind==k;});}
    void phaseEnd(){if(!trial)++phase;}
    // Solve a flight through a chosen point: each fruit has independent entry, speed and bend.
    float launch(Fruit& f,V target,float angle){
        V d{std::cos(angle),std::sin(angle)};
        auto edge=[&](V v){
            float x=v.x>0?(width+f.size-target.x)/v.x:v.x<0?(-f.size-target.x)/v.x:1e9f;
            float y=v.y>0?(height+f.size-target.y)/v.y:v.y<0?(-f.size-target.y)/v.y:1e9f;
            return std::min(x,y);
        };
        float before=edge(d*-1.f),after=edge(d),distance=before+after;
        f.route=Across;f.start=target-d*before;f.delta=d*distance;f.pos=f.prev=f.start;
        float speed=shortSide()*range(.40f,.68f)*std::sqrt(pace());
        f.travel=distance/speed;f.arc=range(-.14f,.14f)*height;f.bendAt=before/distance;
        return before/speed;
    }
    void wave(){
        float r=range(0,1),path=range(0,1);
        bool special=any(Pom)||any(Durian)||any(Coconut)||time>=nextPom||time>=nextDurian||time>=nextCoconut;
        float bombChance=phase==0?.10f:std::min(.28f,.16f+.012f*(phase-1));
        bool opening=time<12.f;
        Kind kind=!opening&&r<bombChance?Bomb:regularKind();
        Route route=opening?Across:path<.85f?Across:path<.96f?Drop:Approach;
        if(!opening){
            int count=kind!=Bomb&&range(0,1)<.68f?2+(range(0,1)<.43f):1;
            count=std::min(count,25-int(fruits.size()));
            bool align=count>=2&&range(0,1)<.60f;
            V center{range(.34f,.66f)*width,range(.36f,.64f)*height};
            float theta=range(-Pi,Pi);V axis{std::cos(theta),std::sin(theta)},normal=perp(axis);
            float curve=range(0,1)<.33f?range(-.10f,.10f)*shortSide():0;
            float orientation=range(-Pi,Pi),rendezvous=0;
            size_t start=fruits.size();std::array<float,3> arrivals{};
            for(int i=0;i<count;i++){
                auto& f=spawn(i?regularKind():kind,Across);
                float offset=i-(count-1)*.5f;
                V aim=align?center+axis*(offset*shortSide()*.21f)+normal*(offset*offset*curve):V{range(.23f,.77f)*width,range(.22f,.78f)*height};
                float heading=align?orientation+i*(2*Pi/count)+range(-.19f,.19f):range(-Pi,Pi);
                arrivals[i]=launch(f,aim,heading);rendezvous=std::max(rendezvous,arrivals[i]);
                f.age=align?0:-range(0,.35f);
            }
            if(align)for(int i=0;i<count;i++)fruits[start+i].age=arrivals[i]-rendezvous;
            nextSpawn=time+count*std::max(.085f,range(.72f,1.04f)/pace())*(special?1.12f:1.f);
            return;
        }
        auto& lead=spawn(kind,route);
        if(opening){lead.start.y=height*.52f;lead.delta.y=0;lead.arc=height*.055f;lead.travel=2.9f;lead.pos=lead.prev=lead.start;}
        int count=std::min(time<2.f?1:time<5.f?2:3,1+25-int(fruits.size()));
        Fruit first=lead;
        float stagger=clamp(shortSide()*.24f*first.travel/std::max(1.f,len(first.delta)),.12f,.48f);
        float side=first.start.y>height*.5f?-1.f:1.f;
        for(int i=1;i<count;i++){
            auto& f=spawn(regularKind(),route);f.start=first.start;f.delta=first.delta;f.travel=first.travel;f.arc=first.arc;
            float off=time<5.f?0.f:side*shortSide()*.055f*i;
            if(route==Across)f.start.y+=off;else f.start.x+=off;
            f.pos=f.prev=f.start;f.age=-i*stagger;
        }
        nextSpawn=time+(count==1?2.1f:2.7f);
    }
    void step(float dt){
        if(over()||dt<=0)return;
        float oldRate=targetRate(),worldDt=motionDelta(dt);if(nextSpawn>time)nextSpawn+=dt-worldDt;
        time+=dt;
        if(oldRate<1&&targetRate()==1)endSlow(true);
        else if(oldRate>1&&targetRate()==1)play(TimeSettle);
        payTick();
        for(int i=int(fruits.size())-1;i>=0;i--){
            Fruit& f=fruits[i];f.prev=f.pos;f.glow=std::max(0.f,f.glow-dt*6);f.age+=worldDt;if(f.age<0)continue;
            if(f.kind==Pom&&f.hits>0){
                f.fuse-=dt;f.pos=mix(f.pos,{width*.5f,height*.46f+std::sin(time*3.1f)*height*.012f},std::min(1.f,worldDt*5));
                f.size+=(f.base-f.size)*std::min(1.f,worldDt*7);
                // Same pose drives sprite and hit geometry; signed momentum follows the player's sword.
                f.angle=std::remainder(f.angle+f.spin*dt,2*Pi);
                f.spin*=std::exp(-dt*5.f);
                if(f.fuse<=0){Fruit dead=f;fruits.erase(fruits.begin()+i);startPayout(pomReward(dead.bonusUnits));
                    int previous=rank();award(jackpot,true,dead.bonusUnits>=20);announceRank(previous,dead.pos);jackpotBurst(dead);addStrike(dead.pos,Pom,dead.size);play(Bonus);if(dead.bonusUnits>=100)play(PomYelp);phaseEnd();if(!trial)nextSpawn=std::max(nextSpawn,time+.65f);}
                continue;
            }
            float u=clamp(f.age/f.travel,0,1);
            if(f.kind==Pom){
                float intro=ease(f.age/.58f),out=ease((f.travel-f.age)/.62f);
                f.size=f.base*(.30f+.70f*intro*(.18f+.82f*out));
                f.pos={width*.5f+std::sin(f.age*2)*width*.018f,height*.46f+std::sin(f.age*3.1f)*height*.014f};
                if(f.travel-f.age<.62f)f.pos.y-=height*.12f*(1-out);
                f.angle=.07f*std::sin(f.age*2.2f);
            }else{
                float dy=f.route==Drop?.35f*u+.65f*u*u:f.route==Approach?u*u*u:u;
                f.pos=f.start+V{f.delta.x*u,f.delta.y*dy-f.arc*std::sin(Pi*u)*(f.bendAt>=0?2*(u-f.bendAt):1.f)};
                if(f.route==Approach)f.size=f.kind==Durian?f.base*(.40f+1.97f*u*u*u+.40f*u):f.base*(.20f+1.45f*std::min(1.f,u/.72f));
                f.angle+=f.spin*worldDt;
            }
            if(f.kind==Durian&&u>.66f&&!f.warned){f.warned=true;play(Urgent);}
            if(f.kind==Bomb&&f.age>=f.nextHiss&&f.pos.x>0&&f.pos.x<width&&f.pos.y>0&&f.pos.y<height){
                f.nextHiss=f.age+1.1f;play(Fuse);
            }
            if(u<1)continue;
            Kind k=f.kind;V at=f.pos;fruits.erase(fruits.begin()+i);
            if(k==Durian){hurt(at,intro?HealthMax:3,Crash);if(over())return;if(!trial)nextSpawn=std::max(nextSpawn,time+.55f);}
            else if(k==Pom){breakCombo();phaseEnd();if(!trial)nextSpawn=std::max(nextSpawn,time+.35f);}
            else if(k==Coconut){breakCombo();}
            else if(k!=Bomb&&!potion(k)){breakCombo();float threshold=phase==0||trial?5.f:3.f;if((debt+=1)>=threshold){debt=0;hurt({clamp(at.x,25,width-25),clamp(at.y,25,height-25)},1,Damage);if(over())return;}}
        }
        // Sustain high rank only while a safe ordinary target is actually available.
        if(rank()>=2){
            bool available=false;
            for(const auto& f:fruits)if(!hero(f.kind)&&!potion(f.kind)&&f.kind!=Bomb&&f.age>=0&&f.pos.x>f.size*.4f&&f.pos.x<width-f.size*.4f&&f.pos.y>f.size*.4f&&f.pos.y<height-f.size*.4f){
                if(!std::any_of(fruits.begin(),fruits.end(),[&](const Fruit& b){return b.kind==Bomb&&len2(b.pos-f.pos)<std::pow((b.size+f.size)*.58f,2.f);})){available=true;break;}
            }
            if(!available||targetRate()<1||any(Pom)||any(Durian))idleOpportunity=0;
            else if((idleOpportunity+=dt)>(rank()==3?1.25f:1.95f)){
                combo=rank()==3?ComboBlue-12:ComboRed-6;idleOpportunity=0;blueAt=-10;
            }
        }
        if(intro){
            // The opening durian is the only target until it breaks or collides.
        }else if(trial){
            if(time>=nextSpawn&&fruits.empty()){Kind k=trialIndex==0?Durian:trialIndex==1?Pom:trialIndex==2?Coconut:Bomb;spawn(k,k==Durian?Approach:Across);trialIndex=(trialIndex+1)%4;nextSpawn=time+2;}
        }else{
            // Drain the previous wave before a major hero, then give that encounter the full stage.
            bool focused=any(Pom)||any(Durian),pending=time>=nextPom||time>=nextDurian;
            if(!focused&&pending&&fruits.empty()&&time>=nextSpawn){
                if(time>=nextPom){spawn(Pom,Approach);nextPom=time+range(60,120);}
                else {
                    if(phase>=2&&range(0,1)<.18f){
                        // Two readable lanes, partially overlapping in time, not two identical targets.
                        bool flip=range(0,1)<.5f;
                        for(int j=0;j<2;j++){
                            auto& d=spawn(Durian,Approach);
                            d.base=shortSide()*.235f;d.size=d.base*.46f;
                            d.start=d.pos=d.prev={width*((j==0)^flip?.31f:.69f),height*(j==0?.39f:.48f)};
                            d.delta={0,height*.06f};d.travel=4.65f;d.age=j==0?0.f:-1.25f;
                        }
                    }else spawn(Durian,Approach);
                    nextDurian=time+range(47,76)/std::min(1.20f,std::sqrt(pace()));
                }
                focused=true;
            }else if(!focused&&!pending&&!any(Coconut)&&time>=nextCoconut&&fruits.size()<21){
                spawn(Coconut,Across);nextCoconut=time+range(31,53);
            }
            if(!focused&&!pending&&phase>=1&&time>=nextPotion&&fruits.size()<20&&!any(Elixir)&&!any(Hex)&&time>=potionUntil){
                spawn(nextHex&&phase>=2?Hex:Elixir,Across);nextHex=!nextHex;nextPotion=time+42.f+float(nextId%13);
            }
            if(!focused&&!pending&&time>=nextSpawn&&fruits.size()<24)wave();
        }
        for(auto& p:pieces){
            float move=worldDt;
            if(p.launchAt>0){
                if(time>=p.launchAt){
                    float released=clamp(time-p.launchAt,0,dt);
                    float before=std::max(0.f,dt-released)*.16f;
                    p.pose.pos+=p.velocity*before;p.age+=before;p.pose.angle+=p.spin*before;
                    p.velocity=p.velocity*2.65f;p.spin*=1.5f;p.launchAt=0;move=released;
                }else move=worldDt*.16f;
            }
            p.age+=move;p.pose.pos+=p.velocity*move;p.velocity.y+=shortSide()*.55f*move;p.pose.angle+=p.spin*move;
        }
        pieces.erase(std::remove_if(pieces.begin(),pieces.end(),[](const Piece& p){return p.age>=p.life;}),pieces.end());
        for(auto& p:particles){p.life-=worldDt;p.pos+=p.vel*worldDt;p.vel.y+=(p.type==Smoke?-12.f:shortSide()*.49f)*worldDt;if(p.type==Smoke)p.radius+=worldDt*45;}
        particles.erase(std::remove_if(particles.begin(),particles.end(),[](const Particle& p){return p.life<=0;}),particles.end());
        trail.erase(std::remove_if(trail.begin(),trail.end(),[&](const TrailPoint& p){return time-p.time>p.life;}),trail.end());
        marks.erase(std::remove_if(marks.begin(),marks.end(),[&](const Mark& m){return time-m.born>(m.scar?ScarLife:StainLife);}),marks.end());
        strikes.erase(std::remove_if(strikes.begin(),strikes.end(),[&](const Strike& p){return time-p.time>(hero(p.kind)?32.f/30:p.kind==Bomb?.60f:SlashLife)&&time>=p.echoEnd;}),strikes.end());
    }
    void appendTrail(V a,V b,float dt){
        if(len2(b-a)<.0036f||dt<=0)return;
        float speed=len(b-a)/dt;
        // A scar is a rare, committed screen-space sword swing, independent of fruit damage.
        if(speed>=shortSide()*4.8f){
            V direction=norm(b-a);
            if(trail.empty()||time-scarSample>.05f||len2(a-scarEnd)>16.f||dot(direction,scarDir)<.72f||time-lastScar<.18f)scarFrom=a;
            V d=b-scarFrom;
            if(time-lastScar>=.18f&&len(d)>=shortSide()*.09f){
                float l=2.f*std::min(len(d),shortSide()*.115f);
                mark(b-norm(d)*l*.5f,norm(d),l,0x111014,true);scarFrom=b;lastScar=time;
            }
            scarEnd=b;scarDir=direction;scarSample=time;
        }else{scarFrom=scarEnd=b;scarSample=-10;}
        float life=targetRate()<1?.32f:.23f;
        if(trail.empty()||len2(trail.back().pos-a)>4.f){
            if(trail.size()>=TrailCap)trail.erase(trail.begin());
            trail.push_back({a,time-dt,speed,true,life});
        }
        if(trail.size()>=TrailCap)trail.erase(trail.begin());
        trail.push_back({b,time,speed,false,life});
    }
    void addPiece(Piece p){if(targetRate()<1){p.slowGroup=std::min(3,slowCuts);p.launchAt=0;}if(pieces.size()>=48)pieces.erase(pieces.begin());p.id=nextId++;pieces.push_back(p);}
    void peel(Fruit& f,V at){
        constexpr int sectors=6;if(f.kind!=Durian||!f.shell)return;
        int desired=std::min(sectors,f.hits/3);
        int remaining=0;for(int k=0;k<sectors;k++)if(f.shell&(1<<k))remaining++;
        if(sectors-remaining>=desired)return;
        Pose pose=f.pose(time);V local=pose.toLocal(at)-V{50,50};
        int selected=-1;float best=1e9f;
        for(int k=0;k<sectors;k++)if(f.shell&(1<<k)){float d=len2(platePivot(k)-V{50,50}-local);if(d<best){best=d;selected=k;}}
        if(selected<0)return;
        f.shell&=uint16_t(~(1<<selected));
        Piece part;part.kind=f.kind;part.type=Shell;part.sector=selected;part.pose=pose;part.pivot=platePivot(selected);part.pose.pos=pose.toWorld(part.pivot);
        part.velocity=norm(part.pose.pos-f.pos)*fx(245,435)+V{0,-120};part.spin=fx(2.7f,5.4f)*(selected%2?-1:1);part.life=.95f;addPiece(part);
        burst(at,0xa8b93e,18,2.2f);burst(at,0xffe0a1,8,1.8f,Ember);
    }
    float split(const Fruit& f,V cut,V tangent,Pose pose,float dt,float power){
        auto span=masks[f.kind].chord(cut,tangent);
        V world=norm(pose.toWorld(cut+tangent)-pose.toWorld(cut)),velocity=(f.pos-f.prev)/dt;
        for(int side:{-1,1}){
            Piece p;p.kind=f.kind;p.type=Half;p.side=side;p.pose=pose;p.cut=cut;p.tangent=tangent;p.min=span[0];p.max=span[1];p.spin=side*fx(1.5f,3.6f);
            p.velocity=perp(world)*(side*fx(230,360)*clamp(f.size/180,.8f,1.6f)*power)+V{clamp(velocity.x*.23f,-160,160),-110};addPiece(p);
        }
        return span[1]-span[0];
    }
    void smashDurian(Fruit& f,V at,float power){
        while(f.shell){
            int i=0;while(!(f.shell&(1<<i)))++i;
            Pose p=f.pose(time);
            Piece piece;piece.kind=Durian;piece.type=Shell;piece.sector=i;piece.pose=p;piece.pivot=platePivot(i);piece.pose.pos=p.toWorld(piece.pivot);piece.velocity=norm(piece.pose.pos-f.pos)*330+V{0,-80};piece.spin=fx(-4,4);addPiece(piece);f.shell&=uint16_t(~(1<<i));
        }
        for(int i=0;i<3;i++){Piece p;p.kind=Durian;p.type=Pod;p.sector=i;p.pose=f.pose(time);p.pose.pos+=V{float(i-1)*f.size*.11f,0};p.pose.sx*=.82f;p.pose.sy*=.82f;p.velocity=V{float(i-1)*fx(550,760),fx(-620,-410)}*clamp(shortSide()/900,.75f,1.45f);p.spin=fx(-7,7);addPiece(p);}
        burst(at,0xffcf60,34,3.5f,Seed);burst(at,0xa9bb44,24,2.6f);burst(at,0xffeeb3,12,3.2f,Ember);addStrike(at,Durian,f.size);if(!intro)award(fruitPoints[Durian],false,true);play(Break,power);if(!trial)nextSpawn=std::max(nextSpawn,time+.55f);
    }
    void chargePom(Fruit& f,V a,V b,float speed){
        V v=b-a,from=a-f.pos;float radius=f.size*.64f,aa=len2(v),bb=2*dot(from,v),cc=len2(from)-radius*radius,disc=bb*bb-4*aa*cc;
        if(aa<.001f||disc<=0||speed<std::max(310.f,f.size*1.3f)){f.chargeAnchored=false;f.spinTravel=0;f.spinDir=0;return;}
        float root=std::sqrt(disc),lo=std::max(0.f,(-bb-root)/(2*aa)),hi=std::min(1.f,(-bb+root)/(2*aa));
        if(lo>=hi){f.chargeAnchored=false;f.spinTravel=0;f.spinDir=0;return;}
        V start=a+v*lo,end=a+v*hi,x=start-f.pos,y=end-f.pos;
        float turn=std::atan2(cross(x,y),dot(x,y)),magnitude=std::abs(turn);
        bool orbit=len(x)>f.size*.25f&&len(y)>f.size*.25f&&magnitude>.002f&&magnitude<.8f;
        int points=0;
        if(orbit){
            int dir=turn>0?1:-1;
            if(f.spinDir!=dir)f.spinTravel=0;
            f.spinDir=dir;f.spinTravel+=magnitude;
            f.angle=std::remainder(f.angle+turn*.85f,2*Pi);
            f.spin=dir*clamp(speed/std::max(f.size*.25f,len(x))*.12f,.5f,2.4f);
            f.anchor=end;f.chargeAnchored=true;
            if(f.spinTravel>=.40f&&time-f.lastHit>=.035f){f.spinTravel-=.40f;points=3;f.lastSpin=time;}
        }else{
            f.spinTravel=0;f.spinDir=0;
            if(!f.chargeAnchored||lo>0||len(f.anchor-f.pos)>radius){f.anchor=start;f.chargeAnchored=true;}
            if(time-f.lastHit>=.065f&&len(end-f.anchor)>=f.size*.47f){f.anchor=end;points=1;}
        }
        f.chargeAnchored=hi>=1;
        if(!points)return;
        f.lastHit=time;f.hits++;f.bonusUnits+=points;f.glow=1;f.hitAt=end;f.stroke=norm(v);
        if(!orbit){float torque=cross(norm(end-f.pos),f.stroke);f.spin=clamp(f.spin+(std::abs(torque)>.1f?torque*1.8f:(v.x>=0?1.f:-1.f)), -3.2f,3.2f);}
        pomJuice(f,points);
        play(f.hits%3==0?Charge0:f.hits%3==1?Charge1:Charge2,feedbackPower(speed));
    }
    bool visibleInside(const Fruit& f,V p)const{if(f.kind!=Durian||f.shell==63)return masks[f.kind].inside(p);if(masks.durianParts[0].inside(p))return true;for(int i=0;i<6;i++)if((f.shell&(1<<i))&&masks.durianParts[i+1].inside(p))return true;return false;}
    bool visibleHit(const Fruit& f,V p,V q,V& at)const{if(f.kind!=Durian||f.shell==63)return masks[f.kind].hit(p,q,at);float best=1e9f;for(int i=0;i<7;i++)if(i==0||(f.shell&(1<<(i-1)))){V hit;if(masks.durianParts[i].hit(p,q,hit)){float d=len2(hit-p);if(d<best){best=d;at=hit;}}}return best<1e9f;}
    bool recutPieces(V a,V b,V direction,float power){
        if(pieces.size()>=47)return false;
        int cuts=0;
        for(int i=int(pieces.size())-1;i>=0&&cuts<2&&pieces.size()<48;--i){
            Piece& original=pieces[i];if(original.type!=Half||original.recutSide||original.age<.065f||original.age>(targetRate()<1?.68f:.40f))continue;
            Pose pose=original.shownPose();float extent=std::max(pose.sx,pose.sy)*75.f;
            V ab=b-a;float u=clamp(dot(pose.pos-a,ab)/std::max(.001f,len2(ab)),0,1);
            if(len2(a+ab*u-pose.pos)>extent*extent)continue;
            V p=pose.toLocal(a),q=pose.toLocal(b),d=q-p;float da=cross(original.tangent,p-original.cut)*original.side,db=cross(original.tangent,q-original.cut)*original.side;
            if(da<0&&db<0)continue;
            if(da<0)p=p+d*(da/(da-db));else if(db<0)q=p+d*(da/(da-db));
            V at;if(!masks[original.kind].hit(p,q,at)||len2(q-p)<.5f)continue;
            V tangent=norm(q-p),normal=perp(tangent);float lo=0,hi=0;
            V end;if(!masks[original.kind].hit(q,p,end))continue;
            float moved=std::min(len(b-a),len(pose.toWorld(end)-pose.toWorld(at)));
            if(!original.gesture.advance(a,b,direction,time,moved,std::max(10.f,std::max(pose.sx,pose.sy)*14.f)))continue;
            const auto& mask=masks[original.kind];
            auto inside=[&](V z){return original.inHalf(z)&&mask.inside(z);};
            // Find the actual chord inside the parent silhouette, not the removed half.
            for(float x=-1; x>=-120&&inside(at+tangent*x);x-=1)lo=x;
            for(float x=1; x<=120&&inside(at+tangent*x);x+=1)hi=x;
            if(hi-lo<12)continue;
            V mid=at+tangent*((lo+hi)*.5f);
            if(!inside(mid+normal*4)||!inside(mid-normal*4))continue;
            Piece parent=original;if(targetRate()<1){parent.slowGroup=std::min(3,slowCuts);parent.launchAt=0;}parent.recutAt=at;parent.recutDir=tangent;parent.recutMin=lo;parent.recutMax=hi;
            parent.recutSide=-1;parent.id=nextId++;parent.velocity+=perp(direction)*(-190*power);parent.spin-=1.5f;pieces[i]=parent;
            parent.recutSide=1;parent.velocity+=perp(direction)*(380*power);parent.spin+=3;addPiece(parent);
            V contact=pose.toWorld(mid);cutJuice(contact,direction,flesh[parent.kind],6,power*.75f);
            addStrike(contact,parent.kind,std::max(pose.sx,pose.sy)*62,direction);
            advanceCombo();strikes.back().accent=rankAccent(combo);++cuts;
        }
        return cuts>0;
    }
    void coconutClear(V origin,float dt,float power){
        // Resolve the entire already-spawned ordinary wave exactly once; heroes are untouched.
        for(int i=int(fruits.size())-1;i>=0;--i){
            Fruit& f=fruits[i];if(hero(f.kind)||potion(f.kind))continue;
            bool visible=f.age>=0&&f.pos.x>=-f.size*.3f&&f.pos.x<=width+f.size*.3f&&f.pos.y>=-f.size*.3f&&f.pos.y<=height+f.size*.3f;
            if(f.kind==Bomb){
                f.kind=Kind(f.id%6);f.requiredCuts=1;f.hits=0;f.needsExit=false;f.lastHit=-10;f.glow=1;
                if(visible)burst(f.pos,0xffe5b0,10,1.4f,Ember);
                continue;
            }
            Fruit dead=f;fruits.erase(fruits.begin()+i);
            if(visible){
                Pose pose=dead.pose(time);V dir=norm(dead.pos-origin),line=norm(pose.toLocal(dead.pos+perp(dir))-pose.toLocal(dead.pos));
                split(dead,{50,50},line,pose,dt,power);
                cutJuice(dead.pos,perp(dir),flesh[dead.kind],9,power);
            }
            award(ordinaryReward(dead.kind));
        }
        if(!trial)nextSpawn=std::max(nextSpawn,time+.32f);
    }
    void swipe(V a,V b,float dt,bool emitTrail=true){
        V travel=b-a;float distance=len(travel);if(over()||distance<.06f||dt<=0)return;
        float speed=distance/dt,power=feedbackPower(speed);if(emitTrail)appendTrail(a,b,dt);V direction=travel/distance;
        int regularCuts=0,previousRank=rank();
        bool recut=speed>=shortSide()*.42f&&recutPieces(a,b,direction,power),accepted=false,bombed=false,cocoCleared=false;
        V clearOrigin{};Kind collected=KindCount;
        Cue normalCue=recut&&rank()>previousRank?(rank()==1?Combo:Combo2):Slice;
        // Resolve a coconut's actual last hit first, so a simultaneous bomb becomes safe.
        for(int pass=0;pass<2;++pass){
        for(int i=int(fruits.size())-1;i>=0;i--){
            Fruit& f=fruits[i];if((f.kind==Coconut)!=(pass==0)||f.age<0||(cocoCleared&&!hero(f.kind)&&!potion(f.kind)))continue;if(f.kind==Pom&&f.hits>0){int previous=f.hits;chargePom(f,a,b,speed);if(f.hits!=previous){accepted=true;ownScar(f);}continue;}
            V relA=a-f.prev,relB=b-f.pos,delta=relB-relA;float u=len2(delta)>.0001f?clamp(-dot(relA,delta)/len2(delta),0,1):0;
            if(!f.needsExit&&len(relA+delta*u)>f.size*.74f)continue;
            Pose pose=f.pose(time);V p=pose.toLocal(a+(f.pos-f.prev)),q=pose.toLocal(b),at;
            V line=norm(q-p);
            bool qInside=visibleInside(f,q),pInside=visibleInside(f,p);
            bool reversal=false;
            if(f.needsExit){
                if(!pInside)f.needsExit=false;
                else{
                    if(!qInside){f.needsExit=false;continue;}
                    if(f.kind!=Durian&&f.kind!=Coconut&&f.requiredCuts==1)continue;
                    float along=dot(b-f.anchor,f.stroke);
                    if(along>f.maxAlong){f.maxAlong=along;f.furthest=b;}
                    bool chop=speed>=std::max(430.f,f.size*1.25f)&&dot(direction,f.stroke)<-.28f&&len(b-f.furthest)>=std::max(18.f,f.size*.15f);
                    if(!chop)continue;reversal=true;
                }
            }
            if(!visibleHit(f,p,q,at)||time-f.lastHit<.073f)continue;
            if(!reversal){
                V last;if(!visibleHit(f,q,p,last))continue;
                float inside=std::min(distance,len(pose.toWorld(last)-pose.toWorld(at)));
                float need=f.kind==Banana?std::max(shortSide()*.009f,f.size*.115f):std::max(shortSide()*.012f,f.size*(hero(f.kind)?.15f:.22f));
                if(speed<shortSide()*.12f||!f.gesture.advance(a,b,direction,time,inside,need))continue;
            }
            f.gesture.amount=0;
            V cut=p+line*dot(V{50,50}-p,line),contact=pose.toWorld(at);
            accepted=true;int beforeHit=f.hits;
            // Power is fixed at stroke start so traversal order cannot unlock a stronger hit mid-stroke.
            ownScar(f);
            f.hits+=previousRank==3&&f.requiredCuts>1?std::min(2,f.requiredCuts-f.hits):1;
            f.lastHit=time;f.hitAt=contact;f.hitLocal=at;f.hitPlate=-1;if(f.kind==Durian){for(int j=0;j<6;j++)if((f.shell&(1<<j))&&masks.durianParts[j+1].inside(at)){f.hitPlate=j;break;}}f.stroke=direction;f.anchor=f.furthest=b;f.maxAlong=0;f.needsExit=qInside;f.glow=1;
            if(potion(f.kind)){
                Kind k=f.kind;float size=f.size;fruits.erase(fruits.begin()+i);
                collected=k;burst(contact,flesh[k],22,2.1f,Splash);addStrike(contact,k,size,direction);continue;
            }
            if(f.kind==Bomb){bombed=true;fruits.erase(fruits.begin()+i);hurt(contact,1,Boom);if(over())return;continue;}
            if(f.kind==Pom){f.fuse=PomFuse;f.bonusUnits=1;f.chargeAnchored=false;float torque=cross(norm(contact-f.pos),direction);f.spin=std::abs(torque)>.1f?torque*1.8f:(direction.x>=0?1.f:-1.f);pomJuice(f,3);play(Charge0,power);continue;}
            if(f.kind==Coconut&&f.hits<3){burst(contact,0xb7804b,12,1.6f);play(f.hits==1?CocoTap:CocoCrack,power);continue;}
            if(f.hits<f.requiredCuts){
                for(int j=beforeHit;j<f.hits&&j<int(FruitScarCap);j++){
                    V d=line;
                    if(j>0&&std::abs(dot(f.scarDir[j-1],d))>.90f)d=rot(d,Pi*.36f);
                    V point=cut+perp(d)*(j>=2?3.f:0.f);
                    f.scarAt[j]=point;f.scarDir[j]=d;
                }
                cutJuice(contact,direction,flesh[f.kind],8,.8f);addStrike(contact,f.kind,f.size,direction);play(Slice,power);continue;
            }
            if(f.kind==Durian){peel(f,contact);if(f.hits<DurianHits){burst(contact,0xb4bf4c,9,1.7f);burst(contact,0xffd879,4,1.8f,Ember);play(f.hits%3==0?Crack:Husk,power);continue;}smashDurian(f,contact,power);fruits.erase(fruits.begin()+i);continue;}
            Fruit dead=f;fruits.erase(fruits.begin()+i);float chord=split(dead,cut,line,pose,dt,power);cutJuice(contact,direction,flesh[dead.kind],15,power);addStrike(pose.toWorld(cut),dead.kind,dead.size,direction);award(dead.kind==Coconut?fruitPoints[dead.kind]:ordinaryReward(dead.kind),false,dead.kind==Coconut);if(dead.kind==Coconut){cocoCleared=true;clearOrigin=dead.pos;}else{
                ++regularCuts;bool milestone=rankAccent(combo);strikes.back().accent=milestone;
                // Visual-only precision reward: fast central cut across a substantial solid chord.
                strikes.back().perfect=len(cut-V{50,50})<=13.f&&chord>=37.f&&speed>=shortSide()*1.8f;
                if(milestone)normalCue=combo==ComboGold?Combo:Combo2;
            }
        }
        if(pass==0&&cocoCleared){
            coconutClear(clearOrigin,dt,power);
            burst(clearOrigin,0xffdc6c,26,2.4f,Ember);
            burst(clearOrigin,0xfff4dc,24,2.8f,Splash);
            play(CocoBreak);
        }
        }
        // A bomb in the same stroke wins unless the completed coconut already neutralized it.
        if(collected!=KindCount)takePotion(collected);
        if(bombed)breakCombo();else announceRank(previousRank,b,direction);
        if(regularCuts)play(bombed?normalCue:phraseCue(regularCuts,normalCue),power);
        else if(recut&&!accepted)play(bombed?Slice:phraseCue(1,normalCue),.9f);
    }
};
// One lifecycle policy for both the native window and the unit tests.
struct Lifecycle {
    bool hidden=false,ended=false;float endAge=0;
    void reset(){hidden=ended=false;endAge=0;}
    void die(){ended=true;endAge=0;}
    void advance(float dt){if(ended&&!hidden)endAge+=dt;}
    bool emergency(){hidden=!hidden;return hidden;}
    bool normalDismiss(){if(ended&&endAge<OverCooldown)return false;hidden=true;return true;}
    bool canRestart()const{return !ended||endAge>=OverCooldown;}
};
}
