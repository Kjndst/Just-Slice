#include "app.hpp"
#include <numeric>
#include <cwchar>
using namespace kh;
static void expect(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
static Fruit& place(Game& g,Kind k,V pos,float size=100){
    Fruit& f=g.spawn(k,Across);f.route=Across;f.pos=f.prev=f.start=pos;f.delta={};f.arc=0;f.angle=f.spin=0;f.age=0;f.travel=1000;f.base=f.size=size;return f;
}
static void crossFruit(Game& g,Fruit& f,int side=1){V v{f.size*.62f*side,0};g.swipe(f.pos-v,f.pos+v,.025f);}
static void quiet(Game& g){g.nextSpawn=g.nextPom=g.nextDurian=g.nextCoconut=g.nextPotion=1e8f;}
static void logic(const Masks& masks){
    Game g(masks,42);g.width=1280;g.height=720;quiet(g);
    auto& a=place(g,Apple,{320,220},150);uint32_t id=a.id;
    g.swipe({240,140},{400,140},.025f);expect(g.score==0,"near miss");
    for(int j=0;j<90;j++){g.step(.006f);g.swipe({320.f+(j%2),220},{321.f-(j%2),220},.006f);}
    expect(g.score==0&&g.any(Apple)&&g.pieces.empty(),"pixel jitter cannot cut");
    for(int hz:{60,144,240}){
        Game probe(masks,12);quiet(probe);place(probe,Apple,{440,350},180);
        float dt=1.f/hz;V pos{320,350};
        for(int j=0;j<int(.5f*hz)&&probe.any(Apple);++j){V next=pos+V{500*dt,0};probe.step(dt);probe.swipe(pos,next,dt);pos=next;}
        expect(probe.score==fruitPoints[Apple]&&!probe.any(Apple),"continuous real traversal across cadence");
    }
    g.swipe({205,205},{430,205},.025f);expect(g.score==fruitPoints[Apple]&&g.pieces.size()==2&&g.particles.size()>0,"cut");expect(len(g.camera().offset)==0&&g.camera().scale==1,"ordinary fruit never shakes the camera");
    expect(g.pieces[0].max-g.pieces[0].min>5&&g.pieces[0].side!=g.pieces[1].side,"cut chord");
    expect(len(g.pieces[0].pose.pos-g.pieces[1].pose.pos)<.001f&&len(g.pieces[0].velocity-g.pieces[1].velocity)>350,"exact cut silhouette and fast separation");
    expect(slashFrame(0)==0&&slashFrame(.06f)==8&&slashFrame(.12f)==-1,"slash starts immediately, gone in 120ms");
    expect(std::none_of(g.fruits.begin(),g.fruits.end(),[&](const Fruit& f){return f.id==id;}),"cut removes fruit");
    auto& b=place(g,Bomb,{640,360},100);
    expect(!masks[Bomb].inside({298.5f*100/418,112.5f*100/418}),"original fuse silhouette contains a real transparent gap");V gap=b.pose(g.time).toWorld({298.5f*100/418,112.5f*100/418});g.swipe(gap-V{.3f,0},gap+V{.3f,0},.016f);
    expect(g.health==5,"transparent fuse gap");
    crossFruit(g,b);expect(g.health==4&&g.impacts.size()==1,"bomb damage");
    expect(std::any_of(g.particles.begin(),g.particles.end(),[](const Particle& p){return p.type==Smoke;}),"bomb smoke");
    g.reset();quiet(g);
    auto& p=place(g,Pom,{640,330},240);crossFruit(g,p);expect(p.hits==1&&p.shell==255&&p.bonusUnits==1&&g.score==0,"pom armed, intact shell");
    auto kick=g.camera();expect(len(kick.offset)>4&&len(kick.offset)<=24&&kick.scale>1&&dot(kick.offset,p.stroke)>0,"first pom hit kicks immediately in stroke direction");
    expect(g.camera(false).scale==1&&len(g.camera(false).offset)==0,"reduced motion disables camera displacement");
    V at={390,170};V projected=kick.pivot+(at-kick.pivot)*kick.scale+kick.offset;expect(len(kick.unproject(projected)-at)<.001f,"pom shake inverse");
    g.step(.14f);expect(g.camera().scale==1&&len(g.camera().offset)==0,"pom shake recovers");
    V cursor=p.pos+V{p.size*.45f,0};
    for(int i=1;i<=180;i++){g.step(.01f);float angle=i*.15f;V next=p.pos+V{std::cos(angle),std::sin(angle)}*(p.size*.45f);g.swipe(cursor,next,.01f);cursor=next;}
    expect(p.faceState(g.time)==4&&p.faceFrame(g.time)>=0&&p.faceFrame(g.time)<8,"third overload state by current fruit points");
    {Fruit probe=p;for(int i=0;i<5;i++){probe.bonusUnits=i==4?100:i==3?50:i==2?20:0;probe.hits=i==0?0:1;probe.lastHit=g.time;expect(probe.faceState(g.time)==i,"five face states and three score thresholds");}}
    expect(std::abs(p.angle)>.1f&&p.spin>0,"Pom follows clockwise charge");
    int hits=p.hits,units=p.bonusUnits;expect(g.camera().scale>1,"continuous valid pom charge retriggers shake");expect(hits>=18&&units>hits*2&&p.shell==255&&g.score==0,"real continuous spin weighted, no peel");printf("Spinner continuous 1.8s: %d hits, %d weighted units\n",hits,units);
    int expectedJackpot=g.pomReward(units);
    cursor=p.pos;for(int i=0;i<25;i++){g.step(.01f);V next=cursor+V{i%2?1.f:-1.f,0};g.swipe(cursor,next,.01f);cursor=next;}
    expect(p.hits==hits,"spinner rejects jitter");expect(len(g.camera().offset)==0,"invalid jitter cannot retrigger camera");g.step(PomFuse+.1f);
    expect(g.score==expectedJackpot&&g.jackpot==g.score&&g.phase==1&&g.displayScore()==0,"earned score committed at detonation, visible payout pending");
    std::vector<float> pitches;g.sound=[&](Cue c,float power){if(c==JackpotTick)pitches.push_back(power);};
    int shown=g.displayScore(),ticks=0;for(int i=0;i<180&&g.jackpotPending;i++){g.step(.01f);if(g.displayScore()!=shown){expect(g.displayScore()-shown==g.jackpotDelta,"each visible increment exact");shown=g.displayScore();++ticks;}}
    expect(g.score==expectedJackpot&&g.displayScore()==g.score&&ticks>1&&ticks<=16&&pitches.size()==size_t(ticks)&&pitches.back()>=pitches.front(),"bounded exact jackpot count-up and rising pitch");g.sound={};
    g.reset();quiet(g);g.score=2000;expect(g.pomReward(40)==7999,"near repeated-digit landing awarded as actual points");
    expect(g.pomReward(41)>=g.pomReward(40)&&g.pomReward(100)>g.pomReward(40),"charge reward monotonic");
    for(int direction:{-1,1,0}){g.reset();quiet(g);auto& pom=place(g,Pom,{640,330},240);crossFruit(g,pom);V old=pom.pos+V{pom.size*.45f,0};for(int i=1;i<=180;i++){g.step(.01f);float turn=i*.15f*direction;V next=pom.pos+(direction?V{std::cos(turn),std::sin(turn)}:V{std::cos(i*.15f),0})*(pom.size*.45f);g.swipe(old,next,.01f);old=next;}printf("Gesture %d weighted units %d\n",direction,pom.bonusUnits);expect(direction?pom.bonusUnits>60:pom.bonusUnits<units/2,"both spins outperform straight cuts");if(direction)expect(pom.spin*direction>0,"signed Pom rotation follows gesture");}
    g.reset();quiet(g);auto& ignored=place(g,Pom,{640,330},240);ignored.travel=.1f;g.step(.11f);expect(g.phase==1&&g.score==0&&g.health==5,"missed pom advances phase, no damage");
    g.reset();quiet(g);auto& d=place(g,Durian,{640,360},240);V last=d.pos+V{-67,0};float elapsed=0;
    for(int i=1;i<=360&&g.any(Durian);i++){
        g.step(.01f);if(!g.any(Durian))break;
        float x=67.f*std::sin(i*.18f-Pi*.5f);V next=d.pos+V{x,0};g.swipe(last,next,.01f);last=next;elapsed=i*.01f;
    }
    if(g.any(Durian)){printf("DURIAN_DIAGNOSTIC hits=%d shell=%u time=%.2f needsExit=%d size=%.2f\n",d.hits,d.shell,g.time,d.needsExit,d.size);for(int k=0;k<7;k++)printf(" part %d n %d center %d bytes %zu\n",k,masks.durianParts[k].n,masks.durianParts[k].inside({50,50}),masks.durianParts[k].alpha.size());V hit;auto po=d.pose(g.time);auto p0=po.toLocal(d.pos-V{67,0}),p1=po.toLocal(d.pos+V{67,0});printf(" visible center=%d segment=%d p %.2f %.2f q %.2f %.2f\n",g.visibleInside(d,{50,50}),g.visibleHit(d,p0,p1,hit),p0.x,p0.y,p1.x,p1.y);}expect(!g.any(Durian)&&g.score==fruitPoints[Durian],"continuous short chops break durian");
    printf("Durian 18 meaningful chops cleared in %.2fs; pieces %zu\n",elapsed,g.pieces.size());
    expect(std::any_of(g.pieces.begin(),g.pieces.end(),[](const Piece& p){return p.type==Pod;}),"durian pods burst");
    g.reset();quiet(g);auto& miss=g.spawn(Durian,Approach);miss.age=miss.travel-.003f;g.step(.002f);expect(g.health==5,"no early impact");g.step(.003f);expect(g.health==2,"durian impact three health");
    auto& miss2=g.spawn(Durian,Approach);miss2.age=miss2.travel-.001f;g.step(.01f);expect(g.over(),"second unchecked hero can end game");
    g.startIntro();expect(g.intro&&g.score==0&&g.combo==0&&g.phase==0
        &&g.fruits.size()==1&&g.any(Durian),"intro uses exactly one real durian");
    expect(g.fruits.front().route==Approach&&g.fruits.front().hits==0
        &&g.fruits.front().shell==63,"intro reuses actual durian armor and trajectory");
    g.step(.3f);expect(g.fruits.size()==1&&!g.over()&&g.score==0,
        "intro does not spawn ordinary fruit or reveal a score");
    g.fruits.front().age=g.fruits.front().travel-.01f;g.step(.025f);
    expect(g.over()&&g.health==0&&g.score==0&&g.impacts.size()==1,
        "one untouched intro durian collision is an instant Game Over");
    g.startIntro();auto& opening=g.fruits.front();
    opening.route=Across;opening.pos=opening.prev=opening.start={640,360};
    opening.delta={};opening.arc=0;opening.angle=opening.spin=0;
    opening.travel=1000;opening.base=opening.size=240;
    V lastOpening=opening.pos+V{-67,0};
    for(int i=1;i<=360&&g.any(Durian);i++){
        g.step(.01f);
        float x=67.f*std::sin(i*.18f-Pi*.5f);
        V next=opening.pos+V{x,0};
        g.swipe(lastOpening,next,.01f);lastOpening=next;
    }
    expect(!g.any(Durian)&&g.score==0&&g.combo==0&&g.mastery==0&&!g.over(),
        "breaking actual 18-hit intro durian grants no score, combo or mastery");
    g.reset();quiet(g);auto& dragon=place(g,Dragon,{640,330},240);crossFruit(g,dragon);expect(!g.any(Dragon)&&g.score==fruitPoints[Dragon]&&!g.fever(),"restored dragon single normal slice");
    g.reset();quiet(g);auto& coconut=place(g,Coconut,{640,330},290);for(int hit=1;hit<=2;hit++){g.step(.14f);crossFruit(g,coconut,hit%2?1:-1);expect(g.any(Coconut)&&coconut.hits==hit&&!g.fever()&&g.score==0,"first two distinct coconut hits only crack");}g.step(.14f);crossFruit(g,coconut);expect(!g.any(Coconut)&&!g.fever()&&g.score==fruitPoints[Coconut],"low streak coconut splits without free fever");
    g.reset();quiet(g);g.combo=ComboGold-1;auto& earned=place(g,Coconut,{640,330},290);for(int i=0;i<3;i++){g.step(.14f);crossFruit(g,earned,i%2?-1:1);}
    expect(g.rank()==1,"coconut counts one clear, no separate fever");
    for(bool reverse:{false,true}){
        g.reset();quiet(g);g.phase=1;g.combo=ComboGold;
        if(reverse)place(g,Bomb,{575,330},130);
        place(g,Coconut,{440,330},220);
        if(!reverse)place(g,Bomb,{575,330},130);
        place(g,Apple,{800,230},130);place(g,Banana,{860,490},160);
        auto& pending=place(g,Plum,{-150,400},140);pending.age=-.4f;
        place(g,Durian,{1000,110},150);
        int points=fruitPoints[Coconut]+fruitPoints[Apple]+fruitPoints[Banana]+fruitPoints[Plum];
        auto coco=[&]()->Fruit&{return *std::find_if(g.fruits.begin(),g.fruits.end(),[](const Fruit& f){return f.kind==Coconut;});};
        for(int i=0;i<2;i++){V v{0,i?-140.f:140.f};V center=coco().pos;g.swipe(center-v,center+v,.025f);g.step(.14f);}
        expect(coco().hits==2&&g.health==HealthMax,"fixture charges coconut without touching bomb");
        place(g,Pom,{640,90},120);
        g.swipe({300,330},{680,330},.035f);
        expect(g.health==HealthMax&&!g.any(Coconut)&&!g.any(Bomb)&&g.any(Pom)&&g.any(Durian)&&g.fruits.size()==3,"coconut clear neutralizes bomb, preserves both heroes");
        expect(g.score==points&&g.combo==ComboGold+4,"clear every queued ordinary fruit once, no credit for converted bomb");
        auto converted=std::find_if(g.fruits.begin(),g.fruits.end(),[](const Fruit& f){return !hero(f.kind);});
        expect(converted!=g.fruits.end()&&converted->requiredCuts==1&&converted->hits==0,"bomb becomes live one-cut fruit");
        int beforeConverted=g.score;g.pieces.clear();g.step(.15f);crossFruit(g,*converted);expect(g.score>beforeConverted&&g.combo==ComboGold+5,"converted fruit independently earns normal reward");
    }
    g.reset();quiet(g);for(int i=0;i<ComboRed-1;i++)g.award(10);expect(g.rank()==1,"gold until red threshold");int points=g.score;g.award(10);expect(g.rank()==2&&g.score-points==20,"red doubles earned score");
    for(int i=ComboRed;i<ComboBlue-1;i++)g.award(10);expect(g.rank()==2,"red until blue threshold");g.award(10);expect(g.rank()==3,"blue reached by same chain");
    points=g.score;g.award(10);expect(g.score-points==30,"blue triples score");g.step(25);expect(g.rank()==3,"rank does not expire");
    g.hurt({200,200},1,Damage);expect(g.rank()==0&&g.combo==0,"damage breaks chain");
    g.reset();quiet(g);g.combo=ComboBlue;place(g,Apple,{400,350}).travel=.2f;g.step(.21f);expect(g.rank()==0&&g.combo==0,"miss drops blue immediately");
    // Same hand trajectory sampled at 60, 144 and 240 Hz: the gesture must still clear armor.
    for(int hz:{60,144,240}){g.reset();quiet(g);auto& df=place(g,Durian,{640,360},240);float dt=1.f/hz;V old=df.pos+V{-67,0};for(int j=1;j<=int(4.05f*hz)&&g.any(Durian);j++){g.step(dt);if(!g.any(Durian))break;V q=df.pos+V{67.f*std::sin(j*dt*18.f-Pi*.5f),0};g.swipe(old,q,dt);old=q;}printf("Durian gesture at %d Hz: %s\n",hz,g.any(Durian)?"incomplete":"cleared");expect(!g.any(Durian),"durian gesture independent of render cadence");}
    g.reset();quiet(g);g.time=1250;g.step(.05f);expect(!g.over(),"no hard timeout");
    float before=g.pace();g.phase++;expect(g.pace()>before*1.14f,"phase increases pace noticeably");
    g.reset();quiet(g);g.swipe({10,10},{30,10},.01f);g.step(.01f);g.swipe({30,10},{50,20},.01f);expect(g.trail.size()==3&&!g.trail.back().start,"continuous glow path");
    g.step(.08f);g.swipe({50,20},{51,20},.01f);expect(!g.trail.back().start&&g.trail.size()==4,"stationary turn does not split live trail");
    g.addStrike({640,350},Bomb,220);auto camera=g.camera();expect(camera.scale>1&&len(camera.offset)<12,"bounded heavy impact camera");V testPoint={390,170};V screen=camera.pivot+(testPoint-camera.pivot)*camera.scale+camera.offset;expect(len(camera.unproject(screen)-testPoint)<.001f,"camera inverse keeps hit-test aligned");g.step(.5f);expect(g.camera().scale==1,"impact recovers");
    // Opening is authored but still uses actual fruit trajectories and collision.
    g.reset();int visible=0,group=0;float firstVisible=-1;
    for(int i=1;i<=int(12/.01f);i++){g.step(.01f);expect(!g.any(Bomb),"no opening bomb");
        visible=0;for(const auto& f:g.fruits)if(f.age>=0&&f.pos.x>=0&&f.pos.x<=g.width&&f.pos.y>=0&&f.pos.y<=g.height)++visible;
        if(visible&&firstVisible<0)firstVisible=g.time;
        if(g.time<=5)group=std::max(group,visible);
    }
    printf("Opening first visible %.2fs; concurrent visible by 5s %d\n",firstVisible,group);
    expect(firstVisible>0&&firstVisible<=1&&group>=2,"readable early opportunity");
    g.reset();quiet(g);g.award(10);g.step(2);expect(g.combo==1,"no combo penalty without opportunity");
    place(g,Apple,{-300,100});g.step(2);expect(g.combo==1,"offscreen target not counted");
    g.fruits.clear();place(g,Apple,{400,350});place(g,Bomb,{400,350});g.step(2);expect(g.combo==1,"bomb-blocked opportunity does not consume combo");
    g.fruits.pop_back();g.step(5);expect(g.combo==1,"visible target still actionable, no timer penalty");
    g.reset();quiet(g);g.award(10);auto& missed=place(g,Apple,{400,350});missed.travel=.2f;g.step(.21f);expect(g.combo==0&&g.health==5,"actual missed fruit breaks streak");
    g.reset();quiet(g);g.time=20;g.combo=ComboBlue;bool feverGroup=false;
    for(int i=0;i<16;i++){g.fruits.clear();g.wave();if(g.fruits.size()>=3)feverGroup=true;expect(g.fruits.size()<=3,"bounded fever groups");}
    expect(feverGroup,"fever generates group opportunities");
    g.reset();quiet(g);g.time=65;auto& reward=place(g,Pom,{640,330},240);crossFruit(g,reward);reward.fuse=.01f;g.nextSpawn=g.time;
    g.step(.02f);expect(!g.any(Pom)&&g.nextSpawn>=g.time+.64f&&g.fruits.empty(),"jackpot recovery defers next wave");
    for(int seed=1;seed<=12;seed++)for(float w:{1280.f,1920.f,2560.f}){
        Game opening(masks,seed);opening.width=w;opening.height=w*9/16;float first=-1;int simultaneous=0;
        for(int i=1;i<=600;i++){opening.step(.02f);int n=0;for(const auto& f:opening.fruits)if(f.age>=0&&f.pos.x>=0&&f.pos.x<=opening.width&&f.pos.y>=0&&f.pos.y<=opening.height)++n;
            if(n&&first<0)first=opening.time;if(opening.time<=5)simultaneous=std::max(simultaneous,n);expect(!opening.any(Bomb),"safe opening across seeds");
        }
        expect(first>0&&first<=1&&simultaneous>=2,"opening timing across seeds and displays");
        opening.reset();while(opening.time<3.65f)opening.step(.02f);
        std::vector<V> targets;for(const auto& f:opening.fruits)if(f.age>=0&&f.pos.x>0&&f.pos.x<opening.width)targets.push_back(f.pos);
        expect(targets.size()==2,"opening pair is actionable");
        V routeDir=norm(targets[1]-targets[0]);opening.swipe(targets[0]-routeDir*opening.shortSide()*.20f,targets[1]+routeDir*opening.shortSide()*.20f,.025f);
        expect(opening.combo==2&&opening.score>=22&&opening.fruits.empty(),"one real slash cuts both opening fruits");
    }
    puts("PASS 36 opening configurations, safe combo, milestone audio, Fever groups, jackpot recovery");
    g.reset();quiet(g);std::vector<Cue> cues;g.sound=[&](Cue c,float){cues.push_back(c);};
    for(int i=1;i<=10;i++){auto& fruit=place(g,Apple,{400,350});crossFruit(g,fruit);g.step(.10f);}
    expect(g.combo==10&&std::count(cues.begin(),cues.end(),Combo)==3&&std::count(cues.begin(),cues.end(),Combo2)==2&&std::count(cues.begin(),cues.end(),Slice)==5,"rapid cuts make a four-note phrase");
    g.reset();quiet(g);
    float slowPower=0,fastPower=0;g.sound=[&](Cue c,float power){if(c==Slice)slowPower=power;};
    place(g,Apple,{400,350});g.swipe({325,350},{475,350},.20f);expect(g.score==fruitPoints[Apple]&&slowPower>0,"slow legitimate cut");
    g.reset();quiet(g);g.sound=[&](Cue c,float power){if(c==Slice)fastPower=power;};
    place(g,Apple,{400,350});g.swipe({325,350},{475,350},.025f);expect(g.score==fruitPoints[Apple]&&fastPower>slowPower&&fastPower<=1.101f,"speed changes feedback only");
    g.sound=[&](Cue c,float){cues.push_back(c);};
    g.reset();quiet(g);cues.clear();g.combo=ComboRed-1;place(g,Apple,{310,350});place(g,Lemon,{460,350});g.swipe({200,350},{560,350},.025f);
    expect(g.combo==ComboRed+1&&g.fruits.empty()&&cues.size()==3&&cues[0]==FeverCue&&cues[1]==ElixirCue&&cues[2]==Combo2&&len(g.camera().offset)>1,"multi-cut one coherent cue, retain real milestone impulse");
    g.reset();quiet(g);cues.clear();g.combo=ComboBlue-1;place(g,Apple,{440,350});crossFruit(g,g.fruits.front());
    expect(g.rank()==3&&std::count(cues.begin(),cues.end(),BlueCue)==1&&std::count(cues.begin(),cues.end(),FeverCue)==0,"blue has its own one-shot perfect cue");
    cues.clear();place(g,Apple,{440,350});crossFruit(g,g.fruits.front());expect(std::count(cues.begin(),cues.end(),BlueCue)==0,"blue sustain does not replay level-up");
    for(bool reverse:{false,true}){
        g.reset();quiet(g);cues.clear();g.combo=ComboBlue-1;
        if(reverse){place(g,Bomb,{460,350});place(g,Apple,{330,350});}else{place(g,Apple,{330,350});place(g,Bomb,{460,350});}
        g.swipe({200,350},{600,350},.025f);
        expect(g.combo==0&&std::count(cues.begin(),cues.end(),BlueCue)==0,"bombed stroke never plays success");
    }
    g.reset();quiet(g);cues.clear();g.combo=ComboBlue-2;auto& rankFruit=place(g,Apple,{440,350},160);crossFruit(g,rankFruit);g.pieces.resize(1);g.step(.09f);
    auto rankHalf=g.pieces.front();auto rankPose=rankHalf.shownPose();float ry=rankHalf.side>0?72.f:28.f;
    g.swipe(rankPose.toWorld({50,ry-17}),rankPose.toWorld({50,ry+17}),.015f);expect(g.rank()==3&&std::count(cues.begin(),cues.end(),BlueCue)==1,"real recut unlocks blue cue");
    g.reset();quiet(g);cues.clear();g.combo=ComboBlue;auto& lost=place(g,Apple,{400,350});lost.travel=.1f;g.step(.11f);
    expect(g.combo==0&&std::count(cues.begin(),cues.end(),ComboLost)==1&&g.time>=.11f,"real miss plays loss once, never slows time");
    cues.clear();auto& another=place(g,Apple,{400,350});another.travel=.1f;g.step(.11f);expect(std::count(cues.begin(),cues.end(),ComboLost)==0,"no repeated low-rank loss sound");
    g.reset();quiet(g);cues.clear();g.combo=ComboBlue-1;place(g,Apple,{440,350});crossFruit(g,g.fruits.front());
    expect(g.blueAt==g.time&&g.rank()==3,"awakening anchored to actual rank transition");
    g.hurt({400,350},1,Damage);expect(g.blueAt<0&&g.breakAt==g.time,"break cancels awakening");
    // Time Blade: real stroke triggers time dilation, real clock never changes speed.
    g.reset();quiet(g);cues.clear();g.combo=ComboRed-1;place(g,Apple,{440,350});crossFruit(g,g.fruits.front());
    expect(std::abs(g.worldRate()-.52f)<.001f&&std::abs(g.remaining()-1.15f)<.001f,"red unlocks short slow");
    auto& moving=place(g,Lemon,{700,300});moving.delta={1000,0};moving.travel=2;
    g.step(.10f);expect(std::abs(g.time-.10f)<.001f&&std::abs(moving.age-.052f)<.001f,"real and motion clocks separated");
    g.combo=ComboBlue-1;place(g,Apple,{440,350});crossFruit(g,g.fruits.back());
    expect(g.rank()==3&&std::abs(g.worldRate()-.30f)<.001f&&std::abs(g.remaining()-2.2f)<.001f,"blue replaces red, no stacking");
    float beforeAge=moving.age;g.step(.20f);expect(std::abs(moving.age-beforeAge-.06f)<.001f,"blue slows flight");
    expect(std::any_of(g.trail.begin(),g.trail.end(),[](const TrailPoint& p){return p.life>.3f;}),"slow has longer sword afterimage");
    g.breakCombo();expect(g.worldRate()==1,"rank break cancels slow immediately");
    g.combo=ComboBlue-1;place(g,Apple,{440,350});crossFruit(g,g.fruits.back());
    expect(g.rank()==3&&g.worldRate()==1,"same rank cannot refresh slow inside cooldown");
    g.step(12.1f);g.fruits.clear();g.breakCombo();g.combo=ComboBlue-1;place(g,Apple,{440,350});crossFruit(g,g.fruits.front());
    expect(g.worldRate()<.31f,"blue can rearm after real cooldown");
    float begin=g.time;g.step(2.21f);expect(g.worldRate()==1&&g.time-begin>2.2f,"slow ends on real time");
    g.reset();quiet(g);g.combo=ComboBlue;place(g,Apple,{700,350});
    g.step(1.3f);expect(g.rank()==2&&g.combo==ComboBlue-12,"blue sustain needs real ongoing action");
    g.step(2.0f);expect(g.rank()==1&&g.health==HealthMax,"red sustain fades without artificial miss");
    g.reset();quiet(g);cues.clear();g.combo=ComboBlue;g.awakenTime(3);
    place(g,Apple,{320,300},150);place(g,Lemon,{620,400},150);
    crossFruit(g,g.fruits.front());g.step(.25f);crossFruit(g,g.fruits.front());g.step(.8f);
    expect(g.slowCuts>=2&&std::any_of(g.strikes.begin(),g.strikes.end(),[&](const Strike& s){return s.echo&&s.echoEnd>g.time;}),"accepted slash echoes last through slow");
    int beforeRelease=g.score;g.step(1.16f);
    expect(g.worldRate()==1&&g.score==beforeRelease&&std::count(cues.begin(),cues.end(),Release2)==1&&g.slowCuts==0,"natural release plays two quiet cuts without scoring");
    expect(g.pieces.size()==4&&std::all_of(g.pieces.begin(),g.pieces.end(),[&](const Piece& p){return p.launchAt>g.time;}),"sheath lead precedes actual fragment ejection");
    float firstSpeed=len(g.pieces.front().velocity),secondSpeed=len(g.pieces.back().velocity);
    g.step(.075f);expect(len(g.pieces.front().velocity)>firstSpeed*2.4f&&g.pieces.back().launchAt>g.time&&len(g.pieces.back().velocity)<secondSpeed*1.1f,"first beat ejects only first cut");
    g.step(.06f);expect(g.pieces.back().launchAt==0&&len(g.pieces.back().velocity)>secondSpeed*2.4f,"second beat ejects next actual cut");
    expect(g.score==beforeRelease,"cinematic release grants no extra score");
    g.step(.45f);expect(std::none_of(g.strikes.begin(),g.strikes.end(),[&](const Strike& s){return s.echo&&s.echoEnd>g.time;}),"release echoes fade");
    g.reset();quiet(g);
    g.swipe({100,100},{260,100},.060f);
    expect(g.marks.empty(),"ordinary swipe does not scar");
    for(int hz:{60,144,240}){
        g.reset();quiet(g);float dt=1.f/hz;V old{100,100};
        for(int j=0;j<int(.08f*hz)+1;j++){
            V next=old+V{g.shortSide()*5.4f*dt,0};g.step(dt);g.appendTrail(old,next,dt);old=next;
        }
        expect(g.marks.size()==1&&g.marks[0].scar&&g.marks[0].size>=g.shortSide()*.179f&&g.marks[0].size<=g.shortSide()*.231f,"fast committed stroke creates one doubled scar at any cadence");
    }
    g.reset();quiet(g);
    V scarCenter{g.width*.5f,g.height*.5f};
    for(int j=0;j<6;j++)g.mark(scarCenter,j%2?V{-1,0}:V{1,0},g.shortSide()*.23f,0x111014,true);
    expect(g.marks.size()==FruitScarCap,"repeated cuts cap at four screen scars");
    expect(std::count_if(g.marks.begin(),g.marks.end(),[](const Mark& m){return std::abs(m.dir.y)>.80f;})==2&&std::count_if(g.marks.begin(),g.marks.end(),[](const Mark& m){return std::abs(m.dir.x)>.98f;})==2,"two crossing pairs, not fan");
    expect(std::all_of(g.marks.begin(),g.marks.end(),[&](const Mark& m){return len(m.pos-scarCenter)<=g.shortSide()*.019f;}),"cross offsets stay small");
    g.reset();quiet(g);
    auto& movingFruit=place(g,Pom,{200,350},170);
    for(int j=0;j<6;j++){
        movingFruit.pos={200.f+j*150,350};g.mark(movingFruit.pos,{1,0},100,0x111014,true);g.ownScar(movingFruit);g.step(.11f);
    }
    expect(std::count_if(g.marks.begin(),g.marks.end(),[&](const Mark& m){return m.owner==movingFruit.id;})==FruitScarCap,"moving fruit scar ownership cap");
    g.reset();quiet(g);
    for(int j=0;j<6;j++)g.mark({150.f+j%3*420,150.f+j/3*420},{1,0},170,0x111014,true);
    expect(std::any_of(g.marks.begin(),g.marks.end(),[](const Mark& m){return std::abs(m.dir.y)>.08f;}),"screen-wide repeated angles fan out");
    g.reset();quiet(g);
    for(int j=0;j<24;j++){g.step(.005f);g.appendTrail({100.f+(j%2)*20,100},{120.f-(j%2)*20,100},.005f);}
    expect(g.marks.empty(),"high speed jitter does not accumulate a scar");
    g.reset();quiet(g);g.swipe({100,100},{220,130},.025f);
    expect(std::any_of(g.marks.begin(),g.marks.end(),[](const Mark& m){return m.scar;}),"fast stroke leaves screen mark");
    place(g,Apple,{440,350},160);crossFruit(g,g.fruits.front());
    expect(std::any_of(g.marks.begin(),g.marks.end(),[](const Mark& m){return !m.scar&&m.color==flesh[Apple];}),"fruit leaves color stain");
    for(int i=0;i<30;i++){
        g.mark({float(100+i%6*180),float(100+i/6*160)},{1,0},60,0x111014,true);
        g.mark({float(100+i*38),180},{1,0},20,flesh[Melon],false);
    }
    expect(std::count_if(g.marks.begin(),g.marks.end(),[](const Mark& m){return m.scar;})==ScarCap&&std::count_if(g.marks.begin(),g.marks.end(),[](const Mark& m){return !m.scar;})==StainCap,"independent bounded decal pools");
    g.step(.86f);expect(g.marks.size()==ScarCap&&std::all_of(g.marks.begin(),g.marks.end(),[](const Mark& m){return m.scar;}),"fruit stains fade first");
    g.step(2.8f);expect(g.marks.empty(),"all scars fade by 3.6s");
    g.reset();quiet(g);g.combo=ComboBlue;g.awakenTime(3);
    for(int j=0;j<240;j++){g.step(.008f);g.appendTrail({100.f+j*2,100},{102.f+j*2,100},.008f);}
    expect(g.trail.size()<60,"slow does not rebuild seconds of freehand geometry");
    g.reset();quiet(g);g.combo=ComboBlue;g.awakenTime(3);place(g,Apple,{440,350},160);crossFruit(g,g.fruits.front());
    g.step(.40f);expect(g.pieces.size()==2,"slow keeps fragments available");g.breakCombo();
    expect(std::none_of(g.pieces.begin(),g.pieces.end(),[](const Piece& p){return p.slowGroup>=0||p.launchAt>0;}),"cancelled slow cannot launch later");
    g.reset();quiet(g);g.combo=ComboGold;auto& slowBottle=place(g,Elixir,{440,350},170);crossFruit(g,slowBottle);
    expect(g.worldRate()==.55f&&g.combo==ComboGold&&g.score==0&&!g.any(Elixir),"elixir optional, no score or chain credit");
    float expiry=g.potionUntil;g.takePotion(Hex);expect(g.potionUntil==expiry&&g.worldRate()==.55f,"alchemy cannot stack or replace active effect");
    g.awakenTime(3);expect(g.worldRate()==.55f&&g.rankUntil==0,"alchemy owns rate; rank cannot override");
    auto& armed=place(g,Pom,{640,350},220);crossFruit(g,armed);g.step(2);expect(std::abs(armed.fuse-(PomFuse-2))<.001f,"Pom fuse is real time under slow");
    g.step(PomFuse-2+.01f);expect(!g.any(Pom)&&g.jackpot>0&&g.worldRate()==1,"Pom pays on schedule, potion expires");
    g.reset();quiet(g);g.combo=ComboGold;auto& skipped=place(g,Elixir,{440,350});skipped.travel=.1f;g.step(.11f);
    expect(g.combo==ComboGold&&g.debt==0&&g.health==HealthMax&&g.worldRate()==1,"ignored potion has no penalty");
    g.reset();quiet(g);g.combo=ComboGold;place(g,Hex,{440,350},170);crossFruit(g,g.fruits.front());
    expect(g.worldRate()==1.35f&&g.remaining()==5.f,"hex applies faster motion for five seconds");
    auto& accelerated=place(g,Apple,{700,350},130);accelerated.delta={200,0};accelerated.travel=1;
    g.step(.2f);expect(std::abs(accelerated.age-.27f)<.001f&&std::abs(g.time-.2f)<.001f,"hex scales only motion");
    crossFruit(g,accelerated);expect(g.score==(fruitPoints[Apple]*3+1)/2,"hex earns exact ordinary bonus");
    g.breakCombo();expect(g.worldRate()>1,"loss does not remove accepted hex risk");
    g.step(5);expect(g.worldRate()==1,"hex expires");
    g.reset();quiet(g);place(g,Elixir,{400,350});place(g,Apple,{650,350});
    g.coconutClear({540,350},.025f,1);expect(g.any(Elixir)&&!g.any(Apple)&&g.score==fruitPoints[Apple]&&g.worldRate()==1,"coconut preserves optional potion");
    g.reset();quiet(g);g.takePotion(Hex);g.reset();expect(g.worldRate()==1&&g.remaining()==0,"new run clears both time effects");
    g.reset();quiet(g);g.time=100;g.nextPotion=g.time;g.step(.01f);expect(!g.any(Elixir)&&!g.any(Hex),"no alchemy before Pom I");
    g.phase=1;g.step(.01f);expect(g.any(Elixir)&&!g.any(Hex),"first natural potion is elixir");
    g.fruits.clear();g.phase=2;g.nextPotion=g.time;g.step(.01f);expect(g.any(Hex)&&!g.any(Elixir),"later alchemy alternates with hex");
    for(bool reverse:{false,true}){
        g.reset();quiet(g);g.phase=2;
        if(reverse){place(g,Hex,{410,330},120);place(g,Apple,{590,330},130).requiredCuts=1;}
        else{place(g,Apple,{590,330},130).requiredCuts=1;place(g,Hex,{410,330},120);}
        g.swipe({300,330},{700,330},.025f);
        printf("Potion order %d: score %d combo %d rate %.3f fruits %zu\n",int(reverse),g.score,g.combo,g.worldRate(),g.fruits.size());
        expect(g.score==fruitPoints[Apple]&&g.combo==1&&g.worldRate()>1,"potion changes the following stroke, not vector order");
    }
    puts("PASS rank time dilation, nonstacking real clocks, optional alchemy and unchanged Pom fuse");
    g.reset();quiet(g);auto& delayed=place(g,Apple,{400,350});delayed.age=-.5f;
    crossFruit(g,delayed);expect(g.score==0&&g.any(Apple),"delayed fruit cannot be hit");
    g.step(.51f);crossFruit(g,delayed);expect(g.score==fruitPoints[Apple],"fruit activates after delay");
    g.reset();quiet(g);for(int i=0;i<14;i++)g.award(10);expect(g.mastery==0,"no unearned sword form");g.award(10);
    expect(g.mastery==1&&!g.fever(),"form earned separately from fever");
    for(int i=15;i<60;i++)g.award(10);expect(g.mastery==3,"mastery bounded");
    g.hurt({200,200},1,Damage);expect(g.mastery==3&&!g.fever(),"run mastery persists, damage ends fever");
    g.reset();quiet(g);expect(g.mastery==0,"new run resets forms");
    cues.clear();g.spawn(Pom,Approach);g.spawn(Durian,Approach);g.spawn(Coconut,Across);
    expect(cues.size()==3&&cues[0]==Arrival&&cues[1]==Warning&&cues[2]==CocoCall,"three hero calls have distinct cues");
    g.reset();quiet(g);cues.clear();g.combo=ComboGold-1;auto& shellFruit=place(g,Coconut,{420,330},280);cues.clear();
    crossFruit(g,shellFruit);g.step(.14f);crossFruit(g,shellFruit,-1);g.step(.14f);crossFruit(g,shellFruit);
    expect(cues.size()==3&&cues[0]==CocoTap&&cues[1]==CocoCrack&&cues[2]==CocoBreak&&g.mastery==1,"coconut three material cues and earned form");g.sound={};
    g.reset();quiet(g);
    auto& cutFruit=place(g,Apple,{440,350},160);crossFruit(g,cutFruit);expect(g.pieces.size()==2&&g.score==fruitPoints[Apple],"initial halves");
    g.pieces.resize(1);g.step(.09f);
    auto parent=g.pieces.front();auto pose=parent.shownPose();float y=parent.side>0?72.f:28.f;
    int savedScore=g.score,savedCombo=g.combo;g.swipe(pose.toWorld({50,y-17}),pose.toWorld({50,y+17}),.015f);
    expect(g.pieces.size()==2&&g.pieces[0].recutSide==-1&&g.pieces[1].recutSide==1&&g.score==savedScore&&g.combo==savedCombo+1,"real clipped quarters grant combo only");
    g.step(.08f);g.swipe(pose.toWorld({50,y-17}),pose.toWorld({50,y+17}),.015f);
    expect(g.pieces.size()==2&&g.score==savedScore&&g.combo==savedCombo+1,"quarter cannot be recut indefinitely");
    g.reset();quiet(g);auto& expired=place(g,Apple,{440,350},160);crossFruit(g,expired);g.step(.45f);auto late=g.pieces.front();pose=late.shownPose();y=late.side>0?72.f:28.f;g.pieces.resize(1);
    g.swipe(pose.toWorld({50,y-17}),pose.toWorld({50,y+17}),.015f);expect(g.pieces.size()==1,"recut window ends");
    g.reset();quiet(g);auto& thick=place(g,Apple,{440,350},160);thick.requiredCuts=2;crossFruit(g,thick);
    expect(g.any(Apple)&&thick.hits==1&&g.score==0,"tough fruit marked first cut, no score");
    g.step(.14f);crossFruit(g,thick,-1);expect(!g.any(Apple)&&g.score==fruitPoints[Apple]&&g.combo==1,"second valid cut completes once");
    g.reset();quiet(g);int toughCount=0;for(int i=0;i<64;i++){g.fruits.clear();expect(g.spawn(Apple,Across).requiredCuts==1,"no early tough fruit");}
    for(int phase:{1,2,5,12}){
        g.phase=phase;g.time=phase*90.f;
        for(int k=0;k<=Dragon;k++)for(int i=0;i<32;i++){g.fruits.clear();toughCount+=g.spawn(Kind(k),Across).requiredCuts>1;}
    }
    expect(toughCount==0,"ordinary fruit never gains hidden armor");
    g.fruits.clear();expect(std::abs(g.spawn(Coconut,Across).base-g.shortSide()*.17f)<.01f,"smaller rescue coconut");
    g.fruits.clear();expect(std::abs(g.spawn(Durian,Approach).base-g.shortSide()*.32f)<.01f,"smaller single durian");
    g.reset();quiet(g);g.time=13;int bananas=0;
    for(int i=0;i<100;i++){Kind k=g.regularKind();expect(k!=Eggplant,"no eggplant before Pom I");bananas+=k==Banana;}
    expect(bananas>0&&bananas<35,"banana in ordinary pool after opening");
    g.phase=1;int eggs=0;for(int i=0;i<100;i++)eggs+=g.regularKind()==Eggplant;expect(eggs>0&&eggs<35,"eggplant introduced after Pom I");
    for(int phase:{0,1,4,8}){
        g.reset();quiet(g);g.phase=phase;g.time=phase*120.f;
        auto& banana=place(g,Banana,{440,350},210);expect(banana.requiredCuts==1,"banana always one cut");
        crossFruit(g,banana);expect(!g.any(Banana)&&g.score==fruitPoints[Banana]&&g.pieces.size()==2,"banana exact one-cut reward");
    }
    g.reset();quiet(g);g.phase=1;
    auto& egg=place(g,Eggplant,{440,350},210);expect(egg.requiredCuts==2,"eggplant two hits after Pom I");crossFruit(g,egg);expect(g.any(Eggplant)&&egg.hits==1&&g.score==0,"eggplant first cut intact");
    g.step(.14f);crossFruit(g,egg,-1);expect(!g.any(Eggplant)&&g.score==fruitPoints[Eggplant]&&g.pieces.size()==2,"eggplant two cuts exact reward");
    g.reset();quiet(g);g.phase=4;g.time=479.f;expect(g.spawn(Eggplant,Across).requiredCuts==2,"no early triple eggplant");g.fruits.clear();g.time=480.f;auto& lateEgg=place(g,Eggplant,{440,350},210);expect(lateEgg.requiredCuts==3,"late eggplant takes three");
    crossFruit(g,lateEgg);g.step(.14f);crossFruit(g,lateEgg,-1);
    expect(g.any(Eggplant)&&lateEgg.hits==2&&g.score==0&&g.combo==0,"two hits cannot clear late eggplant");
    expect(std::abs(dot(lateEgg.scarDir[1],lateEgg.scarDir[0]))<.90f,"parallel armor cuts cross visibly");
    g.step(.14f);crossFruit(g,lateEgg);expect(!g.any(Eggplant)&&g.score==fruitPoints[Eggplant]&&g.combo==1,"third valid hit gives one clear");
    for(int streak:{ComboRed,ComboBlue}){
        g.reset();quiet(g);g.phase=1;g.combo=streak;auto& f=place(g,Eggplant,{440,350},210);
        crossFruit(g,f);
        if(streak==ComboBlue)expect(!g.any(Eggplant)&&g.score==3*fruitPoints[Eggplant]&&g.combo==streak+1,"blue two-hit eggplant clear once");
        else expect(g.any(Eggplant)&&f.hits==1&&g.score==0&&g.combo==streak,"red remains one-hit power");
    }
    g.reset();quiet(g);g.phase=4;g.time=480;g.combo=ComboBlue;
    auto& blueTriple=place(g,Eggplant,{440,350},210);crossFruit(g,blueTriple);
    expect(g.any(Eggplant)&&blueTriple.hits==2&&g.combo==ComboBlue&&g.score==0&&std::abs(dot(blueTriple.scarDir[0],blueTriple.scarDir[1]))<.90f,"blue chips two layers and shows both scars");
    g.step(.14f);crossFruit(g,blueTriple,-1);expect(!g.any(Eggplant)&&g.score==3*fruitPoints[Eggplant]&&g.combo==ComboBlue+1,"blue needs two strokes for three layers");
    for(bool reverse:{false,true}){
        g.reset();quiet(g);g.combo=ComboBlue-1;
        if(reverse){place(g,Apple,{330,350});place(g,Eggplant,{460,350});}
        else{place(g,Eggplant,{460,350});place(g,Apple,{330,350});}
        g.swipe({200,350},{600,350},.025f);expect(g.rank()==3&&g.any(Eggplant)&&g.fruits.front().hits==1,"rank unlock cannot change power mid-swipe");
        g.step(.14f);crossFruit(g,g.fruits.front(),-1);expect(g.fruits.empty()&&g.combo==ComboBlue+1,"following swipe receives blue power");
    }
    g.reset();quiet(g);g.combo=ComboBlue;
    auto& heroCoco=place(g,Coconut,{440,350},220);crossFruit(g,heroCoco);expect(heroCoco.hits==1&&g.score==0,"hero shell still needs physical hits");
    g.reset();quiet(g);g.combo=ComboBlue;auto& heroDurian=place(g,Durian,{440,350},220);crossFruit(g,heroDurian);expect(heroDurian.hits==1&&g.score==0,"durian still uses distinct physical hits");
    int pairs=0,bombsEarly=0,bombsLate=0;
    for(int seed=1;seed<=160;seed++){
        for(int phase:{1,2}){
            Game probe(masks,seed);quiet(probe);probe.time=180;probe.phase=phase;probe.nextSpawn=probe.nextDurian=probe.time;
            probe.step(.01f);
            expect(probe.fruits.size()==1||phase==2&&probe.fruits.size()==2,"only one or two durians, pairs after Pom II");
            if(probe.fruits.size()==2){
                ++pairs;expect(probe.fruits[0].kind==Durian&&probe.fruits[1].kind==Durian&&probe.fruits[1].age<0&&std::abs(probe.fruits[0].start.x-probe.fruits[1].start.x)>probe.width*.35f,"dual durian readable lanes and stagger");
                probe.step(1.4f);expect(probe.fruits.size()==2&&probe.fruits[1].age>0&&probe.health==HealthMax,"both durians genuinely coexist");
            }
        }
        Game early(masks,seed),lateWave(masks,seed);quiet(early);quiet(lateWave);early.time=lateWave.time=60;lateWave.phase=8;early.wave();lateWave.wave();
        bombsEarly+=early.any(Bomb);bombsLate+=lateWave.any(Bomb);
    }
    printf("Dual durian %d/160 post-Pom II seeds; bomb waves early %d/160 late %d/160\n",pairs,bombsEarly,bombsLate);
    expect(pairs>=14&&pairs<=46&&bombsLate>bombsEarly,"bounded seeded extra threat");
    for(bool bombLast:{false,true}){
        g.reset();quiet(g);g.combo=ComboBlue;
        if(bombLast){place(g,Apple,{330,350});place(g,Bomb,{460,350});}else{place(g,Bomb,{460,350});place(g,Apple,{330,350});}
        g.swipe({200,350},{600,350},.025f);expect(g.combo==0&&g.health==HealthMax-1&&!g.any(Bomb)&&!g.any(Apple),"bomb wins same swipe independent of object order");
    }
    g.reset();quiet(g);g.combo=ComboGold-2;auto& farm=place(g,Apple,{440,350},160);crossFruit(g,farm);g.pieces.resize(1);g.step(.09f);auto fragment=g.pieces.front();auto fp=fragment.shownPose();float fy=fragment.side>0?72.f:28.f;
    int farmScore=g.score;float farmDebt=g.debt;g.swipe(fp.toWorld({50,fy-17}),fp.toWorld({50,fy+17}),.015f);
    expect(g.rank()==1&&g.combo==ComboGold&&g.score==farmScore&&g.debt==farmDebt,"real recut earns rank without points or debt relief");
    g.reset();quiet(g);float pressureBefore=g.pace();g.phaseEnd();expect(g.pace()>pressureBefore*1.8f,"first Pom pressure jump");
    g.time=600;float ten=g.pace();g.time=900;float fifteen=g.pace();expect(fifteen>ten*2&&g.health==HealthMax,"late pressure, no forced end");g.step(1);expect(!g.over(),"no artificial time limit");
    g.reset();quiet(g);g.phase=1;for(int i=0;i<3;i++){auto& f=place(g,Apple,{400,350});f.travel=.1f;g.step(.11f);}expect(g.health==HealthMax-1,"post-Pom three misses cost life");
    g.reset();quiet(g);auto& precise=place(g,Apple,{440,350},180);crossFruit(g,precise);expect(g.strikes.back().perfect&&len(g.camera().offset)==0&&g.score==fruitPoints[Apple],"perfect slash visual-only, no global shake or bonus");

    puts("PASS exact staged jackpot, recut silhouette and limits, two-hit fruit and smaller coconut");
    g.reset();quiet(g);g.time=70;g.nextPom=g.nextSpawn=g.time;auto& lastFruit=place(g,Apple,{400,350});lastFruit.travel=.2f;
    g.step(.1f);expect(!g.any(Pom)&&g.fruits.size()==1,"hero waits for ordinary wave");
    g.step(.11f);expect(g.any(Pom)&&g.fruits.size()==1,"hero receives isolated stage");
    g.step(.5f);expect(g.fruits.size()==1,"no regular spawns while focused");
    crossFruit(g,g.fruits.front());g.fruits.front().bonusUnits=20;g.fruits.front().fuse=.01f;g.nextDurian=g.time;
    g.step(.02f);expect(g.fruits.empty()&&g.phase==1&&g.mastery==1&&g.jackpot==6666,"earned pom form and recovery");
    g.step(.62f);expect(g.fruits.empty(),"next hero respects recovery");g.step(.05f);expect(g.any(Durian)&&g.fruits.size()==1,"next hero after recovery");
    int groupSeeds=0,aligned=0;std::vector<float> laneStarts;
    for(int seed=1;seed<=32;seed++){
        Game firstRun(masks,seed),secondRun(masks,seed);firstRun.time=secondRun.time=30;firstRun.mastery=secondRun.mastery=3;quiet(firstRun);quiet(secondRun);firstRun.wave();secondRun.wave();
        expect(firstRun.fruits.size()==secondRun.fruits.size()&&firstRun.nextSpawn==secondRun.nextSpawn,"seed reproducible");
        for(size_t i=0;i<firstRun.fruits.size();i++){const auto& f=firstRun.fruits[i];const auto& q=secondRun.fruits[i];expect(f.kind==q.kind&&f.route==q.route&&len2(f.start-q.start)==0&&f.age==q.age,"seeded formation reproducible");}
        laneStarts.push_back(firstRun.fruits.front().start.x+firstRun.fruits.front().start.y);
        if(firstRun.fruits.size()>1){++groupSeeds;expect(len2(firstRun.fruits.front().delta-firstRun.fruits.back().delta)>1&&len2(firstRun.fruits.front().start-firstRun.fruits.back().start)>1,"independent entry and velocity");
            const auto& f=firstRun.fruits.front();const auto& q=firstRun.fruits.back();
            if(std::abs(f.bendAt*f.travel-f.age-q.bendAt*q.travel+q.age)<.001f)++aligned;
        }
    }
    std::sort(laneStarts.begin(),laneStarts.end());laneStarts.erase(std::unique(laneStarts.begin(),laneStarts.end()),laneStarts.end());
    expect(groupSeeds>=12&&aligned>=6&&aligned<groupSeeds&&laneStarts.size()>=8,"varied independent waves with occasional rendezvous");
    int full=0,multicut=0,maxGroup=0,dispersed=0;
    for(int seed=1;seed<=64;seed++){
        Game row(masks,seed);row.time=90;row.phase=2;row.combo=ComboBlue;quiet(row);row.wave();
        int n=int(row.fruits.size());maxGroup=std::max(maxGroup,n);
        if(n<3||row.any(Bomb))continue;
        float t=row.fruits.front().bendAt*row.fruits.front().travel-row.fruits.front().age;
        if(std::any_of(row.fruits.begin(),row.fruits.end(),[&](const Fruit& f){return std::abs(f.bendAt*f.travel-f.age-t)>.001f;}))continue;
        quiet(row);
        Game later=row;later.step(t+.60f);later.step(.001f);
        if(later.fruits.size()!=row.fruits.size()||len(later.fruits.front().pos-later.fruits.back().pos)>row.shortSide()*.65f)++dispersed;
        row.step(t);row.step(.001f);std::vector<V> centers;
        for(auto& f:row.fruits)if(f.age>=0&&f.pos.x>f.size*.45f&&f.pos.x<row.width-f.size*.45f)centers.push_back(f.pos);
        if(int(centers.size())!=n)continue;
        ++full;V dir=norm(centers.back()-centers.front());int bestCuts=0;
        // Isolate actual removals from the new rank sustain policy.
        row.combo=ComboBlue;row.idleOpportunity=0;
        // A human can aim slightly above/below the centers, e.g. to hit the curved banana.
        for(float offset:{0.f,-.035f,.035f,-.065f,.065f}){
            Game probe=row;V shift=perp(dir)*(row.shortSide()*offset);
            probe.swipe(centers.front()-dir*200+shift,centers.back()+dir*200+shift,.035f);
            bestCuts=std::max(bestCuts,n-int(probe.fruits.size()));
        }
        if(bestCuts>=3)++multicut;
        else printf("Formation seed %d best %d of %d\n",seed,bestCuts,n);
    }
    printf("Rendezvous real slash: %d/%d three-fruit groups cut all, max group %d; dispersed after 600ms %d\n",multicut,full,maxGroup,dispersed);
    expect(dispersed>=full/2,"rendezvous is temporary, not a persistent train");
    expect(full>=5&&multicut>=full/2&&maxGroup==3,"actual alpha masks allow brief multi-fruit rendezvous");
    printf("PASS forms, multi-slice audio, focus/recovery, delayed target, 32 seeded patterns (%d grouped, %d aligned)\n",groupSeeds,aligned);
    Lifecycle life;life.die();expect(!life.normalDismiss()&&!life.canRestart(),"cooldown gate");
    life.emergency();life.advance(20);expect(life.hidden&&life.endAge==0,"emergency freezes gameover clock");life.emergency();life.advance(OverCooldown+.01f);expect(life.normalDismiss()&&life.canRestart(),"normal dismiss after cooldown");
    puts("PASS model: alpha cuts, weighted spinner, true armor parts, cadence, coconut 3 hits, restored dragon, fever, phase, trail, cooldown");
}
static double simulate(const Masks& masks,int seed,bool expert,bool engagePom=false,bool elite=false){
    Game g(masks,seed);g.width=1600;g.height=900;V hand{800,450};float ready=0;int side=1,maxCombo=0,fever1=0,fever2=0,previousRank=0;float blueSeconds=0;float firstPom=-1;int firstPomScore=0,firstPomPayout=0;
    while(!g.over()&&g.time<1500){
        g.step(.025f);if(g.phase>=1&&firstPom<0){firstPom=g.time;firstPomScore=g.score;firstPomPayout=g.jackpot;}maxCombo=std::max(maxCombo,g.combo);
        int rank=g.rank();if(rank==3)blueSeconds+=.025f;if(rank!=previousRank){if(rank==2)++fever1;if(rank==3)++fever2;previousRank=rank;}
        if(g.over()||g.time<ready)continue;
        Fruit* target=nullptr;float best=1e9f;
        for(auto& f:g.fruits){
            if(f.kind==Bomb||f.kind==Hex||(f.kind==Pom&&(!engagePom||f.hits>0))||f.pos.x<50||f.pos.x>g.width-50||f.pos.y<45||f.pos.y>g.height-45)continue;
            bool unsafe=std::any_of(g.fruits.begin(),g.fruits.end(),[&](const Fruit& b){return b.kind==Bomb&&len(b.pos-f.pos)<b.size*.6f+f.size*.64f;});
            if(unsafe)continue;
            float cost=(f.kind==Durian||f.kind==Pom)?-10000.f:f.kind==Elixir?-5000.f:len(f.pos-hand)+f.age*5;
            if(cost<best){best=cost;target=&f;}
        }
        if(!target)continue;
        float travel=len(target->pos-hand)/(elite?8200.f:expert?3300.f:1500.f);
        ready=g.time+(target->kind==Durian?(elite?.075f:expert?.083f:.135f):(elite?.045f:expert?.12f:.34f))+travel;
        hand=target->pos;
        {V span{target->size*(target->kind==Durian?.29f:.62f)*side,0};g.swipe(target->pos-span,target->pos+span,.035f);}side=-side;
        expect(g.fruits.size()<=25&&g.pieces.size()<=48&&g.particles.size()<=180&&g.trail.size()<=TrailCap&&g.marks.size()<=MarkCap&&g.strikes.size()<=StrikeCap,"bounded scene");
    }
    printf("[seed %d phase %d Pom1 %.1fs score %d payout %d max-combo %d red %d blue %d blue-uptime %.1f%%] ",seed,g.phase,firstPom,firstPomScore,firstPomPayout,maxCombo,fever1,fever2,100*blueSeconds/std::max(1.f,g.time));
    return g.time/60.;
}
static void sims(const Masks& masks){
    for(bool expert:{false,true}){
        std::vector<double> times;
        printf("%s simulation: ",expert?"expert":"ordinary");
        for(int i=1;i<=7;i++){double t=simulate(masks,i,expert);times.push_back(t);printf("%.2f ",t);}
        std::sort(times.begin(),times.end());printf(" median %.2f min\n",times[3]);
    }
    for(int tier=0;tier<3;tier++){
        std::vector<double> times;printf("%s Pom-engaged simulation: ",tier==0?"ordinary":tier==1?"expert":"elite");
        for(int i=1;i<=15;i++){double t=simulate(masks,i,tier>0,true,tier==2);times.push_back(t);printf("%.2f ",t);}
        std::sort(times.begin(),times.end());printf(" median %.2f min; range %.2f-%.2f\n",times[7],times.front(),times.back());
    }
}
static void pictures(App& app){
    Renderer& r=*app.renderer;Game g(app.masks,81);g.width=1200;g.height=720;g.time=6;quiet(g);
    g.startIntro();
    for(float elapsed:{.05f,1.2f,2.5f}){
        g.step(elapsed-g.time);
        wchar_t name[60];swprintf_s(name,L"Native-Intro-%d.png",int(elapsed*10));
        r.save(r.picture(g,1200,720,0,true,false),name);
    }
    g.reset();g.time=6;quiet(g);
    // Test a live regular-fruit batch, including painter order, rotation and edge clipping.
    for(int i=0;i<6;i++){auto& f=place(g,Kind(i),{float(80+i*94),float(130+(i%2)*85)},140);f.angle=.36f*i;f.age=.2f;}
    place(g,Pom,{360,365},180);for(int i=0;i<3;i++){auto& f=place(g,Kind(i),{float(470+i*95),340},160);f.angle=-.27f*i;}
    auto batch=r.picture(g,720,520),reference=r.picture(g,720,520,0,false);uint64_t total=0;size_t large=0;
    for(size_t i=0;i<batch.data.size();i++){unsigned delta=unsigned(std::abs(int(batch.data[i])-int(reference.data[i])));total+=delta;if(delta>16)++large;}
    double mean=double(total)/batch.data.size(),fraction=double(large)/batch.data.size();
    printf("Live sprite batch vs individual draws: mean channel error %.4f, >16 channel fraction %.6f\n",mean,fraction);
    expect(mean<.5&&fraction<.01,"batched fruits preserve pose, order and appearance");
    r.save(batch,L"Native-Live-Fruits.png");g.reset();g.time=6;quiet(g);
    // Six real cuts, at the original pose: face drawing may not leak outside the original alpha silhouette.
    for(int k=0;k<6;k++){
        g.reset();g.time=6;quiet(g);auto& f=place(g,Kind(k),{260,190},180);auto whole=r.picture(g,520,380);
        V p=f.pos;g.swipe(p+V{-125,-18},p+V{125,7},.025f);expect(g.pieces.size()==2,"six cut fixtures");g.particles.clear();g.strikes.clear();g.trail.clear();g.marks.clear();g.score=g.combo=0;g.lastScore=-10;
        auto cut=r.picture(g,520,380);int leaks=0;for(int y=50;y<325;y++)for(int x=110;x<410;x++){
            size_t i=(size_t(y)*520+x)*4+3;if(cut.data[i]<32)continue;bool neighbor=false;
            for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++)if(whole.data[(size_t(y+dy)*520+x+dx)*4+3]>4)neighbor=true;
            if(!neighbor)leaks++;
        }expect(leaks==0,"face cannot protrude beyond actual fruit silhouette (two-pixel filter tolerance)");
    }
    g.reset();g.time=6;quiet(g);
    // Whole/partial hero scenes use real gestures and real peel pieces.
    Fruit& pom=place(g,Pom,{600,330},315);crossFruit(g,pom);V cursor=pom.pos+V{pom.size*.44f,0};
    for(int i=1;i<=90;i++){g.step(.01f);float a=i*.16f;V next=pom.pos+V{std::cos(a),std::sin(a)}*(pom.size*.44f);g.swipe(cursor,next,.01f);cursor=next;}
    r.save(r.picture(g,1200,720),L"Native-Pom.png");
    for(int i=91;i<=170;i++){g.step(.01f);float a=i*.16f;V next=pom.pos+V{std::cos(a),std::sin(a)}*(pom.size*.44f);g.swipe(cursor,next,.01f);cursor=next;}
    r.save(r.picture(g,1200,720),L"Native-Pom-dizzy.png");
    r.save(r.picture(g,1200,720),L"Native-Pom-Rotation.png");
    while(g.any(Pom))g.step(.01f);g.step(.06f);r.save(r.picture(g,1200,720),L"Native-Pom-Wet-60ms.png");for(int i=0;i<8;i++)g.step(.01f);expect(g.particles.size()>=50,"jackpot particle shower at real timestep");r.save(r.picture(g,1200,720),L"Native-Jackpot.png");
    g.reset();g.time=6;quiet(g);auto& d=place(g,Durian,{600,330},370);for(int i=0;i<11;i++){g.step(.13f);crossFruit(g,d,i%2?1:-1);}
    r.save(r.picture(g,1200,720),L"Native-Durian.png");
    for(int i=11;i<DurianHits&&g.any(Durian);i++){g.step(.13f);crossFruit(g,g.fruits.front(),i%2?1:-1);}
    expect(!g.any(Durian),"visual fixture durian fully broken");g.step(.10f);r.save(r.picture(g,1200,720),L"Native-Durian-Burst.png");
    g.reset();g.time=6;quiet(g);auto& mini=place(g,Coconut,{600,330},g.shortSide()*.22f);r.save(r.picture(g,1200,720),L"Native-Coconut.png");for(int j=0;j<2;j++){g.step(.16f);crossFruit(g,mini,j%2?1:-1);g.step(.10f);r.save(r.picture(g,1200,720),j?L"Native-Coconut-crack2.png":L"Native-Coconut-crack1.png");}g.combo=ComboBlue-1;g.step(.15f);crossFruit(g,mini);expect(g.rank()==3,"picture blue uses real earned coconut kill");
    g.reset();quiet(g);g.time=90;g.phase=2;g.combo=ComboBlue;
    // Actual seeded flight formation, not manually positioned fruit.
    for(int seed=1;seed<=64;seed++){
        Game row(g.masks,seed);row.width=1200;row.height=720;row.time=90;row.phase=2;row.combo=ComboBlue;quiet(row);row.wave();
        if(row.fruits.size()!=3)continue;
        float t=row.fruits.front().bendAt*row.fruits.front().travel-row.fruits.front().age;
        if(std::any_of(row.fruits.begin(),row.fruits.end(),[&](const Fruit& f){return std::abs(f.bendAt*f.travel-f.age-t)>.001f;}))continue;quiet(row);row.step(t);row.step(.001f);
        r.save(r.picture(row,1200,720),L"Native-Rendezvous.png");break;
    }
    g.reset();quiet(g);g.time=6;
    place(g,Apple,{300,300},170);place(g,Melon,{840,380},190);place(g,Bomb,{930,200},150);auto& clearCoco=place(g,Coconut,{600,330},180);
    for(int j=0;j<2;j++){crossFruit(g,clearCoco,j? -1:1);g.step(.14f);}
    crossFruit(g,clearCoco);g.step(.08f);r.save(r.picture(g,1200,720),L"Native-Coconut-Clear.png");
    g.trail.clear();V prev{650,500};for(int j=1;j<=20;j++){g.step(.01f);V q={650+8.f*j,500-70.f*std::sin(j*.0785f)};g.appendTrail(prev,q,.01f);prev=q;}r.save(r.picture(g,1200,720),L"Native-Fever.png");
    g.reset();g.time=6;quiet(g);auto& rush=g.spawn(Durian,Approach);g.step(rush.travel*.87f);r.save(r.picture(g,1200,720),L"Native-Durian-rush.png");
    g.step(rush.travel*.15f);r.save(r.picture(g,1200,720),L"Native-Durian-impact.png");
    g.reset();g.time=6;quiet(g);for(int i=0;i<6;i++){auto& f=place(g,Kind(i),{210.f+(i%3)*390,190.f+(i/3)*285},170);V p=f.pos;g.swipe(p+V{-115,-19},p+V{115,10},.025f);}
    r.save(r.picture(g,1200,720),L"Native-Slices-hit.png");g.step(.04f);r.save(r.picture(g,1200,720),L"Native-Slices.png");g.step(.09f);expect(g.strikes.empty(),"short slash effects expire");r.save(r.picture(g,1200,720),L"Native-Slices-recovered.png");
    g.reset();g.time=6;quiet(g);auto& bomb=place(g,Bomb,{600,330},220);r.save(r.picture(g,1200,720),L"Native-Bomb.png");crossFruit(g,bomb);g.step(.13f);r.save(r.picture(g,1200,720),L"Native-Bomb-hit.png");g.step(.95f);r.save(r.picture(g,1200,720),L"Native-Crack.png");
    for(int i=0;i<4;i++){g.reset();g.time=6;quiet(g);g.hurt({600,330},5,Crash);g.impacts.back().seed=uint32_t(i+64);auto image=r.picture(g,1200,720,1.f);expect(image.data[3]==255&&image.data.back()==255,"full opaque LCD corners");wchar_t file[64];swprintf_s(file,L"Native-LCD-%d.png",i);r.save(image,file);}
    g.reset();g.time=6;quiet(g);V last{230,360};for(int i=1;i<=22;i++){g.step(.009f);float a=i*.13f;V next{230+i*25.f,360+std::sin(a)*125};g.swipe(last,next,.009f);last=next;}r.save(r.picture(g,1200,720),L"Native-Glow.png");
    g.reset();quiet(g);g.time=6;auto& fruit=place(g,Apple,{600,400},260);crossFruit(g,fruit);g.step(.09f);
    auto half=g.pieces.front();auto pp=half.shownPose();float yy=half.side>0?72.f:28.f;g.swipe(pp.toWorld({50,yy-18}),pp.toWorld({50,yy+18}),.015f);
    expect(std::any_of(g.pieces.begin(),g.pieces.end(),[](const Piece& p){return p.recutSide!=0;}),"recut GPU fixture created by actual slash");
    g.step(.09f);r.save(r.picture(g,1200,720),L"Native-Recut.png");
    g.reset();quiet(g);g.time=6;auto& perfect=place(g,Apple,{600,400},230);crossFruit(g,perfect);g.step(.018f);r.save(r.picture(g,1200,720),L"Native-Perfect.png");
    g.reset();quiet(g);g.time=6;auto& hard=place(g,Apple,{600,400},220);hard.requiredCuts=2;r.save(r.picture(g,1200,720),L"Native-Tough.png");
    g.reset();quiet(g);g.time=6;g.phase=1;auto& banana=place(g,Banana,{600,400},260);r.save(r.picture(g,1200,720),L"Native-Banana.png");
    crossFruit(g,banana);expect(g.pieces.size()==2,"banana visual one cut");g.step(.05f);r.save(r.picture(g,1200,720),L"Native-Banana-Cut.png");
    g.reset();quiet(g);g.time=6;g.phase=1;auto& egg=place(g,Eggplant,{600,400},260);r.save(r.picture(g,1200,720),L"Native-Eggplant-Two.png");
    crossFruit(g,egg);g.step(.15f);r.save(r.picture(g,1200,720),L"Native-Eggplant-One.png");crossFruit(g,egg,-1);expect(g.pieces.size()==2,"eggplant visual cut");g.step(.05f);r.save(r.picture(g,1200,720),L"Native-Eggplant-Cut.png");
    // Native pixel regression: a 180-degree reversal and a hard corner stay connected.
    g.reset();g.time=6;quiet(g);V route[]={{220,350},{340,350},{480,240},{340,350},{520,460},{690,390}};
    for(int i=1;i<6;i++){g.step(.013f);g.appendTrail(route[i-1],route[i],.013f);}
    auto bend=r.picture(g,1200,720);for(int i=1;i<5;i++){int x=int(route[i].x),y=int(route[i].y);expect(bend.data[(size_t(y)*1200+x)*4+3]>40,"trail alpha at sharp turn and reversal");}
    r.save(bend,L"Native-Trail-Reversal.png");
    for(int tier=0;tier<4;tier++){
        const int levels[]={0,ComboGold,ComboRed,ComboBlue};
        g.reset();quiet(g);g.time=6;g.combo=levels[tier];g.score=12450;
        V p{120,520};for(int j=1;j<=16;j++){g.time+=.008f;V q{120+float(j)*34,520-std::sin(j*.13f)*68};g.appendTrail(p,q,.008f);p=q;}
        auto styled=r.picture(g,1200,720);wchar_t filename[64];swprintf_s(filename,L"Native-Style-%d.png",tier);r.save(styled,filename);
        size_t central=0,corner=0;for(int y=0;y<720;y++)for(int x=0;x<1200;x++){
            if(styled.data[(size_t(y)*1200+x)*4+3]<20)continue;
            if(x>=430&&x<=770&&y>=35&&y<=160)central++;
            if(x>=900&&y<160)corner++;
        }
        expect(central>200&&corner==0,"central numeric HUD, no remote aura or full screen flash");
    }
    for(int i=0;i<3;i++){
        g.reset();quiet(g);g.time=6;g.combo=ComboBlue;g.score=i==0?9999:i==1?33333:99999;g.jackpotDelta=i==0?333:i==1?666:999;
        g.lastScore=g.lastJackpotTick=g.time-(i==0?.015f:i==1?.045f:.085f);g.gain=24;
        auto alignment=r.picture(g,1200,720);wchar_t f[64];swprintf_s(f,L"Native-Payout-Align-%d.png",i);r.save(alignment,f);
        int mainRight=-1,bonusRight=-1,mainTop=720,bonusBottom=-1;
        for(int y=0;y<720;y++)for(int x=0;x<1200;x++){
            size_t px=(size_t(y)*1200+x)*4;if(alignment.data[px+3]<64)continue;
            int blue=alignment.data[px],red=alignment.data[px+2];
            if(blue>red+25){mainRight=std::max(mainRight,x);mainTop=std::min(mainTop,y);}
            if(red>blue+25){bonusRight=std::max(bonusRight,x);bonusBottom=std::max(bonusBottom,y);}
        }
        printf("Payout %d: right edge %d / %d, vertical gap %d px\n",i,mainRight,bonusRight,mainTop-bonusBottom);
        expect(mainRight>0&&bonusRight>0&&std::abs(mainRight-bonusRight)<=3&&bonusBottom<mainTop,"rendered payout is above and right-aligned during score pulse");
    }
    g.reset();quiet(g);g.time=480;g.phase=4;auto& tripleEgg=place(g,Eggplant,{600,400},260);r.save(r.picture(g,1200,720),L"Native-Eggplant-Three.png");
    crossFruit(g,tripleEgg);g.step(.15f);g.swipe({600,230},{600,560},.025f);expect(tripleEgg.hits==2,"two different scar axes");g.step(.20f);r.save(r.picture(g,1200,720),L"Native-Eggplant-Two-Scars.png");
    g.reset();quiet(g);g.time=480;g.phase=4;g.combo=ComboBlue;auto& blueEgg=place(g,Eggplant,{600,400},260);crossFruit(g,blueEgg);expect(blueEgg.hits==2,"blue visual fixture two layers");g.step(.18f);r.save(r.picture(g,1200,720),L"Native-Blue-Eggplant.png");
    // Pixel evidence at the requested physical resolution, all four ranks.
    for(int tier=0;tier<4;tier++){
        g.reset();quiet(g);g.width=2560;g.height=1440;g.time=6;g.score=12450;
        const int ranks[]={0,ComboGold,ComboRed,ComboBlue};g.combo=ranks[tier];
        auto hud=r.picture(g,2560,1440);int top=1440,left=2560,right=-1,bottom=-1;
        for(int y=0;y<300;y++)for(int x=800;x<1760;x++)if(hud.data[(size_t(y)*2560+x)*4+3]>=64){top=std::min(top,y);left=std::min(left,x);right=std::max(right,x);bottom=std::max(bottom,y);}
        printf("2K HUD rank%d visible top=%d bounds=%d,%d to %d,%d\n",tier,top,left,top,right,bottom);
        expect(top>=50&&top<=100&&right>left,"2K visible score margin 50-100px");
        wchar_t f[64];swprintf_s(f,L"Native-HUD-2K-%d.png",tier);r.save(hud,f);
        // Verify jackpot alignment in BOTH simple and doubled styles, including white.
        g.jackpotDelta=777;g.lastScore=g.lastJackpotTick=g.time-.045f;g.gain=24;
        auto pay=r.picture(g,2560,1440);swprintf_s(f,L"Native-HUD-2K-Payout-%d.png",tier);r.save(pay,f);
    }
    g.width=1200;g.height=720;
    g.reset();quiet(g);g.time=6;
    g.swipe({250,200},{470,350},.025f);g.step(.19f);g.swipe({930,170},{750,320},.025f);
    place(g,Melon,{470,350},210);crossFruit(g,g.fruits.front());place(g,Tangerine,{750,320},180);crossFruit(g,g.fruits.front());
    g.step(.55f);g.pieces.clear();g.particles.clear();g.strikes.clear();g.trail.clear();
    r.save(r.picture(g,1200,720),L"Native-Screen-Marks.png");
    g.step(.40f);r.save(r.picture(g,1200,720),L"Native-Screen-Marks-Fade.png");
    g.reset();quiet(g);g.time=6;
    for(int j=0;j<6;j++)g.mark({590,365},j%2?V{-1,0}:V{1,0},g.shortSide()*.23f,0x111014,true);
    r.save(r.picture(g,1200,720),L"Native-Scar-Cross.png");
    g.reset();quiet(g);g.time=6;g.combo=ComboBlue;g.awakenTime(3);
    std::array<Pixels,3> cels;
    for(int i=0;i<3;i++){
        g.time=6.01f+i/12.f;cels[i]=r.picture(g,1200,720);
        wchar_t name[64];swprintf_s(name,L"Native-Manga-Speed-%d.png",i);r.save(cels[i],name);
    }
    // Speedlines must leave central play space unchanged, and each cel must differ at the perimeter.
    Game plain=g;plain.rankUntil=0;auto normal=r.picture(plain,1200,720);
    size_t changed=0,centerChanged=0;
    for(int y=0;y<720;y++)for(int x=0;x<1200;x++){
        size_t q=(size_t(y)*1200+x)*4;
        bool different=std::memcmp(cels[2].data.data()+q,normal.data.data()+q,4)!=0;
        changed+=different;
        if(x>=365&&x<835&&y>=220&&y<500)centerChanged+=different;
    }
    printf("Manga speedline: %zu changed pixels, %zu in safe center\n",changed,centerChanged);
    expect(changed>3000&&centerChanged==0&&cels[0].data!=cels[1].data&&cels[1].data!=cels[2].data&&cels[2].data!=cels[0].data,"three distinct speed cels, clear center");
    plain.time=g.time;expect(normal.data==r.picture(plain,1200,720).data,"no speedlines outside slow");
    g.reset();quiet(g);g.time=6;place(g,Coconut,{600,360},g.shortSide()*.17f);
    r.save(r.picture(g,1200,720),L"Native-Rescue-Coconut.png");
    for(int seed=1;seed<=160;seed++){
        Game dual(app.masks,seed);dual.width=1200;dual.height=720;dual.phase=2;dual.time=180;quiet(dual);dual.nextSpawn=dual.nextDurian=dual.time;dual.step(.01f);
        if(dual.fruits.size()!=2)continue;
        dual.step(2.9f);r.save(r.picture(dual,1200,720),L"Native-Twin-Durian.png");break;
    }
    g.reset();quiet(g);g.time=6;place(g,Elixir,{470,360},180);place(g,Hex,{730,360},180);r.save(r.picture(g,1200,720),L"Native-Alchemy.png");
    g.reset();quiet(g);g.time=6;g.combo=ComboBlue-1;place(g,Apple,{470,340},180);crossFruit(g,g.fruits.front());g.step(.12f);
    place(g,Melon,{740,460},190);g.swipe({650,580},{830,340},.025f);g.step(.08f);
    expect(g.worldRate()<.5f&&std::any_of(g.strikes.begin(),g.strikes.end(),[](const Strike& s){return s.echo;}),"time blade visual fixture");
    r.save(r.picture(g,1200,720),L"Native-Time-Blade.png");
    g.reset();quiet(g);g.time=6;g.combo=ComboBlue;g.awakenTime(3);
    for(int i=0;i<3;i++){
        V at{350.f+i*220,310.f+(i%2)*130};place(g,Kind(i),at,180);
        g.swipe(at-V{110,80},at+V{110,80},.025f);g.step(.36f);
    }
    r.save(r.picture(g,1200,720),L"Native-Thousand-Cuts-Hold.png");g.step(1.13f);
    r.save(r.picture(g,1200,720),L"Native-Thousand-Cuts-Sheathe.png");g.step(.075f);
    r.save(r.picture(g,1200,720),L"Native-Thousand-Cuts-Beat1.png");g.step(.11f);
    r.save(r.picture(g,1200,720),L"Native-Thousand-Cuts-Release.png");g.step(.22f);
    r.save(r.picture(g,1200,720),L"Native-Thousand-Cuts-After.png");
    g.reset();quiet(g);g.time=6;g.combo=ComboBlue-1;auto& awaken=place(g,Apple,{570,360},180);crossFruit(g,awaken);g.step(.025f);
    r.save(r.picture(g,1200,720),L"Native-Awakening-Ten.png");g.step(.130f);r.save(r.picture(g,1200,720),L"Native-Awakening-Bam.png");
    g.reset();quiet(g);g.time=6;auto& entrance=place(g,Pom,{600,360},240);entrance.age=.13f;r.save(r.picture(g,1200,720),L"Native-Boss-Entrance.png");
    g.reset();quiet(g);g.time=6;auto& coconutEntrance=place(g,Coconut,{600,360},200);coconutEntrance.age=.13f;r.save(r.picture(g,1200,720),L"Native-Coconut-Entrance.png");
    g.reset();quiet(g);g.time=6;g.score=12450;g.combo=1;auto one=r.picture(g,1200,720);g.combo=ComboGold-1;auto nine=r.picture(g,1200,720);
    expect(one.data==nine.data,"score-only HUD no hidden combo digits");
    expect(stylePalette(0).number==0xffffff&&stylePalette(1).body==0xffb92e&&stylePalette(2).body==0xff3759&&stylePalette(3).body==0x48b8ff,"four rank palettes");
    puts("PASS four style/HUD fixtures, no global Fever flash");
    puts("PASS GPU synthetic images: hero expressions, durian peel, fuse, smoke, six slices, glow, four full LCDs");
}
static void lifecycle(App& app){
    app.emergency();expect(IsWindowVisible(app.hwnd)!=0,"show");
    HWND hud=app.hudWindow();RECT before={};GetWindowRect(hud,&before);
    POINT middle={(before.left+before.right)/2,(before.top+before.bottom)/2};
    expect(IsWindowVisible(hud)&&WindowFromPoint(middle)==hud,"HUD is the real hit target");
    HWND focus=GetForegroundWindow();float t0=app.game->time;int score0=app.game->score;
    SendMessageW(hud,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM((before.right-before.left)/2,(before.bottom-before.top)/2));
    expect(app.hudDragging(),"HUD click starts drag");
    app.testAdvance(.3f);expect(app.game->time==t0&&app.game->score==score0,"drag pauses run and does not slice");
    app.testHudMove({middle.x+90,middle.y+60});app.renderFrame();
    RECT after={};GetWindowRect(hud,&after);
    expect(std::abs(after.left-before.left-90)<=2&&std::abs(after.top-before.top-60)<=2,"HUD follows drag");
    SendMessageW(hud,WM_LBUTTONUP,0,MAKELPARAM((after.right-after.left)/2,(after.bottom-after.top)/2));
    expect(!app.hudDragging()&&GetForegroundWindow()==focus,"drag release preserves focus");
    expect((GetWindowLongPtrW(app.hwnd,GWL_EXSTYLE)&WS_EX_TRANSPARENT)!=0,"main overlay remains click-through");
    expect((GetWindowLongPtrW(app.hwnd,GWL_EXSTYLE)&WS_EX_APPWINDOW)!=0
        &&(GetWindowLongPtrW(app.hwnd,GWL_EXSTYLE)&WS_EX_TOOLWINDOW)==0,"game visible on taskbar");
    SendMessageW(hud,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM((after.right-after.left)/2,(after.bottom-after.top)/2));
    app.testHudMove({-100000,-100000});app.renderFrame();RECT corner={};GetWindowRect(hud,&corner);
    RECT monitor=app.monitorRect();expect(corner.left>=monitor.left-1&&corner.top>=monitor.top-1,"HUD clamped inside monitor");
    SendMessageW(hud,WM_LBUTTONUP,0,MAKELPARAM((corner.right-corner.left)/2,(corner.bottom-corner.top)/2));
    GetWindowRect(hud,&after);
    SendMessageW(hud,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM((after.right-after.left)/2,(after.bottom-after.top)/2));
    app.emergency();expect(!IsWindowVisible(hud)&&!app.hudDragging(),"emergency hides HUD and cancels drag");
    app.emergency();expect(IsWindowVisible(hud),"HUD returns on resume");
    app.forceOver();expect(!IsWindowVisible(hud),"game-over owns input, HUD hidden");RECT actual={},target=app.monitorRect();GetWindowRect(app.hwnd,&actual);
    expect(EqualRect(&actual,&target)!=0,"gameover covers complete selected monitor");
    expect(app.gameOverInput()&&app.gameOverKeyboardRegistered(),"game-over cursor and raw keyboard scope");
    expect((GetWindowLongPtrW(app.hwnd,GWL_EXSTYLE)&WS_EX_TRANSPARENT)==0,"gameover cursor owner");
    expect(SendMessageW(app.hwnd,WM_NCHITTEST,0,0)==HTCLIENT&&SendMessageW(app.hwnd,WM_SETCURSOR,(WPARAM)app.hwnd,MAKELPARAM(HTCLIENT,WM_MOUSEMOVE))==TRUE,"gameover hides cursor in its client");
    CURSORINFO info={sizeof(info)};if(GetCursorInfo(&info))printf("Cursor state after WM_SETCURSOR: showing=%d\n",!!(info.flags&CURSOR_SHOWING));
    SendMessageW(app.hwnd,WM_KEYDOWN,VK_SPACE,0);app.normalDismiss();expect(IsWindowVisible(app.hwnd)!=0,"cooldown blocks normal key dismiss");
    SendMessageW(app.hwnd,WM_HOTKEY,5,0);expect(IsWindowVisible(app.hwnd)&&app.life.ended,"early Escape does not emergency-hide gameover");
    SendMessageW(app.hwnd,WM_HOTKEY,1,0);expect(!IsWindowVisible(app.hwnd)&&app.life.hidden,"Caps Lock bypasses cooldown");
    expect(!app.gameOverInput()&&!app.gameOverKeyboardRegistered()&&(GetWindowLongPtrW(app.hwnd,GWL_EXSTYLE)&WS_EX_TRANSPARENT)!=0,"emergency releases cursor and keyboard scope");
    float t=app.life.endAge;app.testAdvance(5);expect(app.life.endAge==t,"hidden cooldown frozen");
    SendMessageW(app.hwnd,WM_HOTKEY,1,0);expect(IsWindowVisible(app.hwnd)&&app.game->over(),"resume same gameover");
    app.testAdvance(OverCooldown+.01f);SendMessageW(app.hwnd,WM_KEYDOWN,VK_SPACE,0);
    expect(IsWindowVisible(app.hwnd)&&app.isHome()&&app.game->intro&&app.game->any(Durian)&&app.game->score==0&&!app.gameOverInput()&&!app.gameOverKeyboardRegistered(),"any key returns to fresh durian intro after one second");
    app.restart(false);app.forceOver();app.testAdvance(OverCooldown+.01f);
    SendMessageW(app.hwnd,WM_HOTKEY,5,0);
    expect(IsWindowVisible(app.hwnd)&&app.isHome()&&app.game->intro&&app.game->any(Durian)&&!app.gameOverInput(),"Escape returns to durian intro instead of hiding");
    app.restart(false);app.forceOver();app.testAdvance(OverCooldown+.01f);
    SendMessageW(app.hwnd,WM_LBUTTONDOWN,MK_LBUTTON,0);
    expect(IsWindowVisible(app.hwnd)&&app.isHome()&&app.game->any(Durian),"mouse click returns to durian intro");
    app.game->fruits.clear();app.testAdvance(.016f);
    expect(!app.isHome()&&!app.game->intro&&app.game->time==0&&app.game->score==0
        &&app.game->health==HealthMax&&IsWindowVisible(hud),
        "intro success enters the first scoring wave with a freshly visible HUD");
    app.beginIntro();
    app.game->fruits.front().age=app.game->fruits.front().travel-.01f;
    app.testAdvance(.025f);
    expect(app.game->over()&&app.life.ended&&!app.isHome(),
        "intro collision triggers Game Over in the app lifecycle");
    app.testAdvance(OverCooldown+.01f);app.restart(true);expect(!app.game->over()&&app.game->time==0&&app.game->trial,"restart");
    SendMessageW(app.hwnd,WM_HOTKEY,1,0);t=app.game->time;app.testAdvance(1);expect(app.game->time==t&&app.game->trail.empty(),"pause gameplay and clear trail");
    SendMessageW(app.hwnd,ActivateMessage,0,0);expect(IsWindowVisible(app.hwnd)&&!app.life.hidden,"activate hidden instance");
    SendMessageW(app.hwnd,ActivateMessage,0,0);expect(IsWindowVisible(app.hwnd)&&!app.life.hidden,"activation is not a toggle");
    auto& g=*app.game;g.addStrike({g.width*.5f,g.height*.5f},Pom,200);app.renderer->render(g);
    Camera displayed=app.renderer->lastSubmittedCamera(),expected=app.renderer->camera(g);
    expect(len2(displayed.offset-expected.offset)<.0001f&&displayed.scale==expected.scale,"input uses last submitted camera");
    g.step(.3f);expect(len2(app.renderer->lastSubmittedCamera().offset-displayed.offset)<.0001f,"simulation does not mutate submitted camera");
    app.emergency();
    puts("PASS native lifecycle, taskbar icon, one-second gameover, Escape/Caps, durian intro, restart, activation");
}
static double percentile(std::vector<double> v,double p){std::sort(v.begin(),v.end());return v[std::min(v.size()-1,size_t(v.size()*p))];}
static void bench(App& app,bool audible=false,bool recutWorkload=false,bool timeWorkload=false){
    app.emergency();auto& g=*app.game;auto& r=*app.renderer;g.reset();g.trial=!timeWorkload;quiet(g);
    if(audible){app.audio.mute(false);expect(app.audio.available,"benchmark audio available");}
    int spawned=0,phase=0,side=1,hits=0,maxFruit=0,maxPieces=0,maxParticles=0,late=0,maxRecuts=0,redFrames=0,blueFrames=0,slowFrames=0,fastFrames=0;
    float nextFruit=.1f,nextStroke=.15f,nextHero=1.f,nextRecutFruit=.35f,nextRecut=.10f;
    double start=now(),last=start,measure=0,cpu=0,lastSample=0;std::vector<double> gaps,draw,update;
    DXGI_FRAME_STATISTICS statsBegin={},statsEnd={};bool haveBegin=false;
    while(now()-start<16){
        HANDLE h=r.latency;DWORD sig=MsgWaitForMultipleObjects(1,&h,FALSE,1000,QS_ALLINPUT);
        MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        if(sig!=WAIT_OBJECT_0)continue;
        double stamp=now();float dt=clamp(float(stamp-last),.001f,.05f);last=stamp;
        if(stamp-start>=2&&measure==0){measure=stamp;cpu=cpuSeconds();}
        if(measure>0&&!haveBegin&&SUCCEEDED(r.statistics(&statsBegin)))haveBegin=true;
        g.step(dt);
        if(g.time>=nextFruit&&g.fruits.size()<21){float x=.13f+.74f*(spawned%7)/6.f,y=.62f+.17f*(spawned%2);auto& f=place(g,Kind(spawned%6),{g.width*x,g.height*y},170);f.spin=1.2f;spawned++;nextFruit+=.22f;}
        if(g.time>=nextHero&&phase<4){Kind k=phase%2==0?Durian:Pom;auto& f=place(g,k,{g.width*(phase%2?.32f:.70f),g.height*.33f},310);f.spin=.5f;phase++;nextHero+=3.f;}
        if(g.time>=nextStroke&&!g.fruits.empty()){
            nextStroke+=.13f;auto it=std::find_if(g.fruits.begin(),g.fruits.end(),[](const Fruit& f){return hero(f.kind);});if(it==g.fruits.end())it=g.fruits.begin();
            V pos=it->pos,span{it->size*.63f*side,it->size*.07f};uint32_t id=it->id;int before=it->hits;
            g.swipe(pos-span,pos+span,.025f);auto after=std::find_if(g.fruits.begin(),g.fruits.end(),[&](const Fruit& f){return f.id==id;});if(after==g.fruits.end()||after->hits>before)hits++;side=-side;
        }else{
            float a=g.time*8;V p={g.width*.50f+std::cos(a)*150,g.height*.49f+std::sin(a)*130},q={g.width*.50f+std::cos(a-dt*8)*150,g.height*.49f+std::sin(a-dt*8)*130};g.appendTrail(q,p,dt);
        }
        if(recutWorkload){
            if(g.time>=nextRecutFruit&&g.fruits.size()<21&&g.pieces.size()<44){
                nextRecutFruit=g.time+.36f;auto& f=place(g,Apple,{g.width*.18f,g.height*.24f},170);crossFruit(g,f);
            }
            if(g.time>=nextRecut){
                nextRecut=g.time+.065f;
                auto it=std::find_if(g.pieces.begin(),g.pieces.end(),[](const Piece& p){return p.type==Half&&!p.recutSide&&p.age>=.085f&&p.age<.28f;});
                if(it!=g.pieces.end()){Piece p=*it;auto po=p.shownPose();V n=perp(p.tangent)*float(p.side),mid=p.cut+n*22;g.swipe(po.toWorld(mid-n*17),po.toWorld(mid+n*17),.015f);}
            }
        }
        if(audible){
            if(g.time>=4&&g.time-dt<4){g.combo=ComboRed;if(timeWorkload)g.awakenTime(2);}
            if(g.time>=7&&g.time-dt<7){g.combo=ComboBlue;if(timeWorkload)g.awakenTime(3);}
            if(timeWorkload&&g.time>=9&&g.time-dt<9)g.takePotion(Elixir);
            if(timeWorkload&&g.time>=12&&g.time-dt<12)g.takePotion(Hex);
            app.audio.syncMusic(g.rank(),dt);
        }
        if(g.worldRate()<.98f)++slowFrames;if(g.worldRate()>1.02f)++fastFrames;
        maxRecuts=std::max(maxRecuts,int(std::count_if(g.pieces.begin(),g.pieces.end(),[](const Piece& p){return p.recutSide!=0;})));
        if(audible&&app.audio.musicPlaying()){if(g.rank()==3)++blueFrames;else if(g.rank()==2)++redFrames;}
        double d=now();app.renderFrame();double end=now();
        if(measure>0){if(lastSample>0){double gap=(stamp-lastSample)*1000;gaps.push_back(gap);if(gap>16.67)late++;}lastSample=stamp;draw.push_back((end-d)*1000);update.push_back((end-stamp)*1000);maxFruit=std::max(maxFruit,int(g.fruits.size()));maxPieces=std::max(maxPieces,int(g.pieces.size()));maxParticles=std::max(maxParticles,int(g.particles.size()));}
    }
    bool haveEnd=SUCCEEDED(r.statistics(&statsEnd));double elapsed=now()-measure,cpuEnd=cpuSeconds();
    PROCESS_MEMORY_COUNTERS_EX mem={sizeof(mem)};GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&mem,sizeof(mem));
    expect(gaps.size()>100&&hits>30&&maxPieces>2&&maxParticles>25,"real scripted game workload ran");
    printf("Native actual game (%s), %ux%u: %zu frames, %.2f Hz submit, median/p95/p99 %.2f / %.2f / %.2f ms, >16.67ms %d\n",audible?"audio":"silent",r.width,r.height,gaps.size(),draw.size()/elapsed,percentile(gaps,.5),percentile(gaps,.95),percentile(gaps,.99),late);
    printf("Draw+present median/p95 %.2f / %.2f ms; total update %.2f / %.2f ms; CPU %.2f%% one core; WS %.1f MiB private %.1f MiB; actors/pieces/particles %d/%d/%d; hits %d\n",percentile(draw,.5),percentile(draw,.95),percentile(update,.5),percentile(update,.95),100*(cpuEnd-cpu)/elapsed,mem.WorkingSetSize/1048576.,mem.PrivateUsage/1048576.,maxFruit,maxPieces,maxParticles,hits);
    if(recutWorkload)expect(maxRecuts>=2,"stress actually produces clipped fragments");
    printf("Recut pieces max %d; red music frames %d; blue music frames %d\n",maxRecuts,redFrames,blueFrames);
    if(timeWorkload){printf("Time workload slow %d frames, fast %d frames\n",slowFrames,fastFrames);expect(slowFrames>100&&fastFrames>100,"benchmark really exercises both rates");}
    if(haveBegin&&haveEnd)printf("DXGI observed present delta %u; refresh delta %u; %.2f presents/sec\n",statsEnd.PresentCount-statsBegin.PresentCount,statsEnd.PresentRefreshCount-statsBegin.PresentRefreshCount,(statsEnd.PresentCount-statsBegin.PresentCount)/elapsed);
    else puts("DXGI displayed present statistics unavailable; submit cadence only.");
    app.emergency();cpu=cpuSeconds();double pauseStart=now();Sleep(2000);printf("Hidden 2s: %.3f%% of one core (qualification sleep; no rendering)\n",100*(cpuSeconds()-cpu)/(now()-pauseStart));
}
static LRESULT CALLBACK underProc(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_PAINT){PAINTSTRUCT p;auto dc=BeginPaint(h,&p);RECT r;GetClientRect(h,&r);HBRUSH b=CreateSolidBrush(RGB(22,89,171));FillRect(dc,&r,b);DeleteObject(b);EndPaint(h,&p);return 0;}return DefWindowProcW(h,m,w,l);}
static void surface(App& app){
    // Controlled self-owned synthetic underlay. No desktop screenshot, no mouse injection.
    RECT m=app.monitorRect();int x=m.left+300,y=m.top+250;
    WNDCLASSW wc={};wc.lpfnWndProc=underProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"KiemHoaOwnedSurfaceCheck";RegisterClassW(&wc);
    HWND under=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,wc.lpszClassName,L"Owned alpha check",WS_POPUP,x,y,300,220,nullptr,nullptr,wc.hInstance,nullptr);
    expect(under!=nullptr,"own test underlay");
    try{
        SetWindowPos(under,HWND_TOPMOST,x,y,300,220,SWP_NOACTIVATE|SWP_SHOWWINDOW);UpdateWindow(under);DwmFlush();
        POINT center={x+150,y+110},empty={x+10,y+10};
        expect(WindowFromPoint(center)==under&&WindowFromPoint(empty)==under,"own test surface uncovered");
        auto& g=*app.game;g.reset();quiet(g);g.time=6;
        MONITORINFO mi={sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(app.hwnd,MONITOR_DEFAULTTONEAREST),&mi);
        place(g,Apple,{float(center.x-mi.rcWork.left),float(center.y-mi.rcWork.top)},150);
        HWND focus=GetForegroundWindow();app.emergency();app.renderer->render(g);DwmFlush();Sleep(40);DwmFlush();
        expect(GetForegroundWindow()==focus,"focus preserved");
        expect(WindowFromPoint(center)==under&&WindowFromPoint(empty)==under,"hit target underlying window");
        wchar_t path[MAX_PATH];GetModuleFileNameW(nullptr,path,MAX_PATH);
        wchar_t cmd[1024];swprintf_s(cmd,L"\"%s\" --hit-check %llu %d %d",path,(unsigned long long)(uintptr_t)under,center.x,center.y);
        STARTUPINFOW si={sizeof(si)};PROCESS_INFORMATION pi={};expect(CreateProcessW(path,cmd,nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)!=0,"cross-process hit probe");
        WaitForSingleObject(pi.hProcess,3000);DWORD code=1;GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);expect(code==0,"cross-process hit target");
        // Only sample the known, verified game-owned background region.
        HDC screen=GetDC(nullptr);COLORREF outside=GetPixel(screen,empty.x,empty.y),inside=GetPixel(screen,center.x,center.y);ReleaseDC(nullptr,screen);
        printf("Controlled composited colors: transparent %06lx, over apple %06lx, expected underlay %06lx\n",outside,inside,RGB(22,89,171));
        expect(outside==RGB(22,89,171),"true alpha outside game sprite");
        expect(inside!=CLR_INVALID&&GetRValue(inside)>GetBValue(inside)+20,"GPU sprite actually visible over underlay");
        RECT hudRect={};GetWindowRect(app.hudWindow(),&hudRect);
        POINT hudCenter={(hudRect.left+hudRect.right)/2,(hudRect.top+hudRect.bottom)/2};
        expect(WindowFromPoint(hudCenter)==app.hudWindow(),"HUD-only exception to click-through");
        swprintf_s(cmd,L"\"%s\" --hit-check %llu %d %d",path,(unsigned long long)(uintptr_t)app.hudWindow(),hudCenter.x,hudCenter.y);
        pi={};expect(CreateProcessW(path,cmd,nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)!=0,"cross-process HUD probe");
        WaitForSingleObject(pi.hProcess,3000);code=1;GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);expect(code==0,"cross-process score hit target");
        puts("PASS real DWM alpha, click-through outside score from separate process, HUD hit target, no foreground focus");
        app.emergency();
    }catch(...){DestroyWindow(under);throw;}
    DestroyWindow(under);
}
static void resources(){
    HMODULE mod=GetModuleHandleW(nullptr);HRSRC gr=FindResourceW(mod,MAKEINTRESOURCEW(101),MAKEINTRESOURCEW(14));expect(gr!=nullptr,"embedded icon group");
    const BYTE* bytes=static_cast<const BYTE*>(LockResource(LoadResource(mod,gr)));DWORD size=SizeofResource(mod,gr);
    expect(bytes&&size>=6,"icon group header");int count=bytes[4]|(bytes[5]<<8);expect(count>=7&&size>=6+14u*count,"seven embedded icon sizes");
    for(int n:{16,24,32,48,64,128,256}){bool found=false;for(int i=0;i<count;i++){auto* entry=bytes+6+i*14;int w=entry[0]?entry[0]:256,h=entry[1]?entry[1]:256;int id=entry[12]|(entry[13]<<8);if(w==n&&h==n){expect(FindResourceW(mod,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(3))!=nullptr,"actual icon image");found=true;}}expect(found,"required icon size");}
    for(int id=300;id<300+CueCount;id++){Resource a(id);expect(a.size>1000&&a.size%4==0,"embedded cue PCM");}
    for(int id:{300,301,302,303,304,305,306,307,308,319,320,350,351}){
        Resource base(id);expect(base.size>=48000*4*160/1000,"P26 material master with room");
        expect(FindResourceW(mod,MAKEINTRESOURCEW(400),MAKEINTRESOURCEW(10))==nullptr,"P29 katana variants removed");
    }

    Resource bed(340),drums(341);expect(bed.size==48000*4*2&&drums.size==bed.size,"two equal sample-aligned stems");
    expect(FindResourceW(mod,MAKEINTRESOURCEW(205),MAKEINTRESOURCEW(10))==nullptr,"oversized aura no longer embedded");
    puts("PASS all 7 icon resolutions, embedded SFX and Fever rhythm; obsolete aura removed");
}
static void audio(){
    resources();Sound s;expect(s.init()&&s.available,"XAudio2 audio device");
    for(int i=0;i<CueCount;i++){Resource a(300+i);expect(a.size>1000&&a.size%4==0&&a.size<=48000*4*5,"bounded embedded PCM");}
    Resource clearSound(300+CocoBreak),pomSound(300+Bonus);
    expect(clearSound.size<=48000*4*6/10&&pomSound.size<=48000*4*16/10,"clear SFX and jackpot jingle budgets");
    expect(s.play(Boom)&&s.play(Bonus)&&s.play(Slice),"real audio queue");
    expect(s.playing()>=2,"polyphony");for(int i=0;i<50;i++)s.play(Charge2);expect(s.playing()<=8,"bounded voices");
    s.syncMusic(2);expect(s.musicPlaying()&&s.musicDrumGain()==0,"red loop starts both aligned stems");
    Sleep(55);auto sync=s.musicSyncError();expect(sync<=480,"actual stems sample-aligned within one audio quantum");
    s.syncMusic(3,.12f);expect(s.musicPlaying()&&s.musicDrumGain()>.3f,"blue fades in drums");Sleep(55);expect(s.musicSyncError()<=480,"blue retains alignment");
    printf("Music stem start offset: %llu samples\n",(unsigned long long)sync);
    s.syncMusic(2,.12f);expect(s.musicPlaying()&&s.musicDrumGain()<.001f,"red fades drums without restarting base");
    s.pause(true);expect(s.playing()==0&&!s.musicPlaying()&&!s.play(Slice),"pause flush all music");s.syncMusic(3);expect(!s.musicPlaying(),"hidden does not restart stems");
    s.pause(false);s.syncMusic(2);expect(s.musicPlaying()&&s.play(CocoBreak),"resume bed and shell SFX");
    s.syncMusic(0,.12f);Sleep(45);printf("Loss music rate %.3f\n",s.musicRate());expect(s.musicPlaying()&&s.musicRate()<.90f,"miss slows actual playing music");
    s.syncMusic(3,.03f);Sleep(45);expect(s.musicPlaying()&&std::abs(s.musicRate()-1)<.001f,"recovery restores music speed");
    s.syncMusic(0,.16f);Sleep(45);expect(s.musicPlaying()&&s.musicRate()<.70f,"two stems slow together");
    s.syncMusic(0,.17f);expect(!s.musicPlaying(),"loss tail ends within 320ms");
    s.syncMusic(3);s.mute(true);expect(s.playing()==0&&!s.musicPlaying()&&!s.play(Boom),"mute stops all");
    s.mute(false);s.syncMusic(2);expect(s.musicPlaying(),"unmute restores loop");s.syncMusic(0);
    s.stop();
    expect(s.play(Slice,ComboBlue),"high-combo source voice");Sleep(35);
    expect(std::abs(s.lastFrequencyRatio()-1.18f)<.001f,"softer max blue pitch");
    Sleep(140);expect(s.play(Warning,25),"reuse source voice for warning");Sleep(35);
    expect(std::abs(s.lastFrequencyRatio()-1.f)<.001f,"non-cut voice reset to original pitch");
    expect(s.play(ComboLost),"combo loss cue plays");
    expect(s.play(BlueCue,ComboBlue),"blue perfect cue plays");
    expect(std::abs(s.lastFrequencyRatio()-1.f)<.001f,"blue perfect cue fixed pitch");
    expect(s.play(JackpotTick,0,1.23f),"payout tick plays");Sleep(35);
    expect(std::abs(s.lastFrequencyRatio()-1.23f)<.001f,"payout tick pitch independently set");
    expect(cutPitch(Slice,0)==1&&std::abs(cutPitch(Slice,ComboBlue)-1.18f)<.001f&&cutPitch(Bonus,ComboBlue)==1,"bounded softer pitch");
    s.stop();expect(s.play(ElixirCue)&&s.play(HexCue)&&s.play(Release4),"real time warp and release audio");
    puts("PASS XAudio2 PCM queue, mixed voices, Fever loop, pitch progression/reset, pause/mute/resume (listening not assessed)");
}
int wmain(int argc,wchar_t** argv){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(argc>=5&&wcscmp(argv[1],L"--hit-check")==0){HWND wanted=reinterpret_cast<HWND>(_wcstoui64(argv[2],nullptr,10));POINT p={_wtoi(argv[3]),_wtoi(argv[4])};return WindowFromPoint(p)==wanted?0:1;}
    HRESULT co=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(co))return 1;
    int result=0;
    try{
        std::wstring arg=argc>1?argv[1]:L"";
        if(arg==L"--audio")audio();
        else if(arg==L"--resources")resources();
        else if(arg==L"--pictures"||arg==L"--lifecycle"||arg==L"--bench"||arg==L"--bench-audio"||arg==L"--bench-recut"||arg==L"--bench-time"||arg==L"--surface"){
            App app(false,true,true,true,1729);
            if(arg==L"--pictures")pictures(app);else if(arg==L"--lifecycle")lifecycle(app);else if(arg==L"--surface")surface(app);else bench(app,arg!=L"--bench",arg==L"--bench-recut"||arg==L"--bench-time",arg==L"--bench-time");
        }else{
            ComPtr<IWICImagingFactory> wic;check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)),"test WIC");auto masks=getMasks(decode(wic.Get(),201),decode(wic.Get(),204),decode(wic.Get(),203),decode(wic.Get(),207),decode(wic.Get(),208),decode(wic.Get(),209));
            if(arg!=L"--simulate")logic(masks);sims(masks);
        }
    }catch(const std::exception& e){fprintf(stderr,"FAIL: %s\n",e.what());result=1;}
    CoUninitialize();return result;
}
