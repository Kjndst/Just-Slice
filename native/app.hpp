#pragma once
#include "renderer.hpp"
#include <xaudio2.h>
#include <shellapi.h>
#include <chrono>
#include <memory>
#include <psapi.h>
namespace kh {
inline double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
inline double cpuSeconds(){FILETIME c,e,k,u;GetProcessTimes(GetCurrentProcess(),&c,&e,&k,&u);ULARGE_INTEGER a,b;a.LowPart=k.dwLowDateTime;a.HighPart=k.dwHighDateTime;b.LowPart=u.dwLowDateTime;b.HighPart=u.dwHighDateTime;return(a.QuadPart+b.QuadPart)*1e-7;}
class Sound {
    ComPtr<IXAudio2> engine;IXAudio2MasteringVoice* master=nullptr;IXAudio2SourceVoice* feverBed=nullptr;IXAudio2SourceVoice* drums=nullptr;int musicRank=0;float drumGain=0,musicLoss=0;
    struct Voice{IXAudio2SourceVoice* v=nullptr;int priority=0;uint64_t order=0;};
    WAVEFORMATEX fmt={};
    bool make(Voice& slot){if(slot.v)slot.v->DestroyVoice();slot={};return SUCCEEDED(engine->CreateSourceVoice(&slot.v,&fmt,0,1.30f));}
    std::array<Voice,8> voices{};uint64_t order=0;int sliceVariant=0;bool paused=false;
public:
    bool muted=false,available=true;
    Sound()=default;
    bool init(){
        if(engine&&master)return true;
        if(FAILED(XAudio2Create(&engine,0,XAUDIO2_DEFAULT_PROCESSOR))){available=false;return false;}
        if(FAILED(engine->CreateMasteringVoice(&master))){engine.Reset();available=false;return false;}
        fmt.wFormatTag=WAVE_FORMAT_PCM;fmt.nChannels=2;fmt.nSamplesPerSec=48000;fmt.wBitsPerSample=16;fmt.nBlockAlign=4;fmt.nAvgBytesPerSec=192000;
        // Voices are allocated on demand, never eight eagerly.
        master->SetVolume(.70f);available=true;return true;
    }
    ~Sound(){release();}
    void release(){stop();if(master){master->DestroyVoice();master=nullptr;}engine.Reset();}
    // DestroyVoice synchronously removes the playing buffer as well as queued buffers.
    // Only lifecycle/rare priority preemption recreates a voice, not every ordinary slice.
    void stop(){stopMusic();for(auto& slot:voices)if(slot.v){slot.v->DestroyVoice();slot={};}}
    void pause(bool p){paused=p;if(p){if(engine)engine->StopEngine();release();}else if(!muted&&init())engine->StartEngine();}
    void mute(bool m){if(m==muted)return;muted=m;if(m){if(engine)engine->StopEngine();release();}else if(!paused&&init())engine->StartEngine();}
    void stopMusic(){
        if(feverBed){feverBed->DestroyVoice();feverBed=nullptr;}
        if(drums){drums->DestroyVoice();drums=nullptr;}
        musicRank=0;drumGain=musicLoss=0;
    }
    void syncMusic(int rank,float dt=.016f){
        if(muted||paused||!available){if(musicRank)stopMusic();return;}
        if(rank<2){
            if(!musicPlaying()){if(musicRank)stopMusic();return;}
            musicLoss=std::min(.32f,musicLoss+std::max(0.f,dt));
            if(musicLoss>=.32f){stopMusic();return;}
            float u=musicLoss/.32f,rate=1-.75f*u,fade=(1-u)*(1-u);
            feverBed->SetFrequencyRatio(rate,2);drums->SetFrequencyRatio(rate,2);
            feverBed->SetVolume(.24f*fade,2);drums->SetVolume(drumGain*fade,2);
            engine->CommitChanges(2);return;
        }
        if(musicLoss>0&&musicPlaying()){
            musicLoss=0;feverBed->SetFrequencyRatio(1,2);drums->SetFrequencyRatio(1,2);
            feverBed->SetVolume(.24f,2);drums->SetVolume(drumGain,2);engine->CommitChanges(2);
        }
        if(!feverBed&&musicRank!=rank){
            musicRank=rank;
            if(!init())return;
            auto stem=[&](IXAudio2SourceVoice*& voice,int id,float volume){
                if(FAILED(engine->CreateSourceVoice(&voice,&fmt,0,1.f)))return false;
                Resource bytes(id);XAUDIO2_BUFFER b{};b.AudioBytes=bytes.size;b.pAudioData=bytes.data;b.LoopCount=XAUDIO2_LOOP_INFINITE;
                return SUCCEEDED(voice->SetVolume(volume))&&SUCCEEDED(voice->SubmitSourceBuffer(&b))&&SUCCEEDED(voice->Start(0,1));
            };
            // Start both sample-aligned stems in one XAudio operation set. Blue only raises drums.
            if(!stem(feverBed,340,.24f)||!stem(drums,341,0)||FAILED(engine->CommitChanges(1))){stopMusic();musicRank=rank;return;}
        }
        musicRank=rank;if(!drums)return;
        float target=rank==3?.31f:0,change=clamp(target-drumGain,-dt*3,dt*3);
        if(std::abs(change)>.0001f){drumGain+=change;drums->SetVolume(drumGain);}
    }
    bool musicPlaying()const{return feverBed&&drums;}
    float musicDrumGain()const{return drumGain;}
    float musicRate()const{float rate=0;if(feverBed)feverBed->GetFrequencyRatio(&rate);return rate;}
    uint64_t musicSyncError()const{if(!musicPlaying())return UINT64_MAX;XAUDIO2_VOICE_STATE a{},b{};feverBed->GetState(&a);drums->GetState(&b);return a.SamplesPlayed>b.SamplesPlayed?a.SamplesPlayed-b.SamplesPlayed:b.SamplesPlayed-a.SamplesPlayed;}
    float lastFrequencyRatio()const{
        for(const auto& slot:voices)if(slot.v&&slot.order==order){float ratio=1;slot.v->GetFrequencyRatio(&ratio);return ratio;}
        return 1;
    }
    int playing()const{int n=0;for(auto& v:voices)if(v.v){XAUDIO2_VOICE_STATE s={};v.v->GetState(&s,XAUDIO2_VOICE_NOSAMPLESPLAYED);n+=s.BuffersQueued!=0;}return n;}
    bool play(Cue cue,int combo=0,float power=1){
        if(muted||paused||!available||!init())return false;
        int priority=cue==Bonus?4:(cue==JackpotTick||cue==BlueCue||cue==ComboLost||cue==ElixirCue||cue==HexCue||cue>=TimeResume)?3:(cue==Boom||cue==Crash||cue==Break||cue==CocoBreak)?3:(cue==Warning||cue==Urgent||cue==Damage||cue==Arrival||cue==FeverCue||cue==CocoCall)?2:cue==Fuse?0:1;
        Voice* slot=nullptr;
        for(auto& v:voices){XAUDIO2_VOICE_STATE state={};if(v.v)v.v->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);if(!state.BuffersQueued){slot=&v;break;}if(!slot||v.priority<slot->priority||(v.priority==slot->priority&&v.order<slot->order))slot=&v;}
        if(!slot)return false;XAUDIO2_VOICE_STATE state={};if(slot->v)slot->v->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if(state.BuffersQueued&&slot->priority>=priority)return false;
        if((!slot->v||state.BuffersQueued)&&!make(*slot))return false;
        int resource=300+cue;if(cue==Slice){int variant=(sliceVariant++)%3;resource=variant?349+variant:300;}
        Resource bytes(resource);if(bytes.size%4)return false;
        if(FAILED(slot->v->SetFrequencyRatio(cue==JackpotTick?clamp(power,1,1.30f):cutPitch(cue,combo))))return false;
        slot->v->SetVolume(isCut(cue)?cutGain(combo,power):cue>=TimeResume?.44f:cue==ElixirCue||cue==HexCue?.58f:cue==ComboLost?.66f:cue==BlueCue?.72f:cue==JackpotTick?.62f:cue==PomYelp?.37f:cue==Fuse?.32f:cue==Bonus?.68f:cue==CocoBreak?.70f:(cue==Boom||cue==Crash)?.58f:priority==2?.68f:.78f);
        XAUDIO2_BUFFER buffer={};buffer.Flags=XAUDIO2_END_OF_STREAM;buffer.AudioBytes=bytes.size;buffer.pAudioData=bytes.data;
        if(FAILED(slot->v->SubmitSourceBuffer(&buffer))||FAILED(slot->v->Start(0)))return false;
        slot->priority=priority;slot->order=++order;return true;
    }
};
inline DWORD readBest(){DWORD best=0,size=sizeof(best);RegGetValueW(HKEY_CURRENT_USER,L"Software\\KiemHoa",L"BestV2",RRF_RT_REG_DWORD,nullptr,&best,&size);return best;}
inline void writeBest(DWORD best){RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\KiemHoa",L"BestV2",REG_DWORD,&best,sizeof(best));}
constexpr DWORD OverlayStyle=WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_APPWINDOW|WS_EX_TRANSPARENT|WS_EX_LAYERED|WS_EX_NOREDIRECTIONBITMAP;
constexpr UINT TrayMessage=WM_APP+17,ActivateMessage=WM_APP+18;
enum Menu {NewGame=101,Trial=102,Toggle=103,Mute=104,Quit=105,Dismiss=106};
class App {
    HINSTANCE instance=GetModuleHandleW(nullptr);NOTIFYICONDATAW tray={};
    bool registered[6]={},quitting=false,noTray=false,displayChanged=false,forceFrame=true,hasCursor=false,home=true;
    bool previousVisible=false,overInput=false,rawKeyboard=false;V previousCursor;double lastClock=0,lastFrame=0;
    RECT monitor={},work={};HMONITOR monitorHandle=nullptr;DWORD best=0;
    HWND hud=nullptr;RECT hudRect{};V hudPosition{.5f,HudDefaultY},dragOffset{};bool dragging=false;
    static LRESULT CALLBACK hudProc(HWND h,UINT m,WPARAM w,LPARAM l){
        if(m==WM_NCCREATE){auto* p=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(p));}
        auto* app=reinterpret_cast<App*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(m==WM_NCHITTEST)return HTCLIENT;
        if(m==WM_PAINT){PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);FillRect(dc,&ps.rcPaint,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));EndPaint(h,&ps);return 0;}
        if(!app)return DefWindowProcW(h,m,w,l);
        if(m==WM_LBUTTONDOWN||m==WM_LBUTTONUP){
            POINT p={short(LOWORD(l)),short(HIWORD(l))};ClientToScreen(h,&p);
            if(m==WM_LBUTTONDOWN)app->beginHudDrag(p);else if(app->dragging){app->moveHud(p);app->finishHudDrag();}
            return 0;
        }
        if(m==WM_CANCELMODE){app->finishHudDrag();return 0;}
        return DefWindowProcW(h,m,w,l);
    }
    void beginHudDrag(POINT p){
        if(life.hidden||life.ended||!renderer||dragging)return;
        auto b=renderer->scoreArea();
        dragOffset={float(p.x-work.left)-(b.left+b.right)*.5f,float(p.y-work.top)-(b.top+b.bottom)*.5f};
        dragging=true;hasCursor=false;game->trail.clear();
    }
    void moveHud(POINT p){
        if(!dragging)return;
        auto b=renderer->scoreArea();float hx=(b.right-b.left)*.5f,hy=(b.bottom-b.top)*.5f;
        float x=clamp(float(p.x-work.left)-dragOffset.x,hx,std::max(hx,game->width-hx));
        float y=clamp(float(p.y-work.top)-dragOffset.y,hy,std::max(hy,game->height-hy));
        hudPosition={clamp(x/game->width,0,1),clamp(y/game->height,0,1)};renderer->hudPosition=hudPosition;forceFrame=true;
    }
    void finishHudDrag(){
        if(!dragging)return;dragging=false;hasCursor=false;
        if(!noTray){DWORD packed=DWORD(hudPosition.x*65535+.5f)|(DWORD(hudPosition.y*65535+.5f)<<16);
            RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\KiemHoa",L"HudPositionV3",REG_DWORD,&packed,sizeof(packed));}
    }
    void syncHud(){
        if(!hud)return;
        if(life.hidden||life.ended||home){finishHudDrag();if(IsWindowVisible(hud))ShowWindow(hud,SW_HIDE);return;}
        auto b=renderer->scoreArea();OffsetRect(&b,work.left,work.top);
        if(EqualRect(&b,&hudRect)&&IsWindowVisible(hud))return;
        hudRect=b;SetWindowPos(hud,HWND_TOPMOST,b.left,b.top,b.right-b.left,b.bottom-b.top,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    }
    static LRESULT CALLBACK windowProc(HWND h,UINT m,WPARAM w,LPARAM l){
        if(m==WM_NCCREATE){auto* p=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(p));p->hwnd=h;}
        auto* app=reinterpret_cast<App*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(m==WM_NCHITTEST)return app&&app->overInput?HTCLIENT:HTTRANSPARENT;if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(m==WM_SETCURSOR&&app&&app->overInput){SetCursor(nullptr);return TRUE;}
        if(m==WM_ERASEBKGND)return 1;if(m==WM_PAINT){PAINTSTRUCT ps;BeginPaint(h,&ps);EndPaint(h,&ps);return 0;}
        if(!app)return DefWindowProcW(h,m,w,l);
        if(m==WM_HOTKEY){app->hotkey(int(w));return 0;}
        if(m==ActivateMessage){if(app->game&&app->life.hidden)app->show();return 0;}
        if(app->overInput){
            if(m==WM_INPUT){RAWINPUT input={};UINT size=sizeof(input);if(GetRawInputData(reinterpret_cast<HRAWINPUT>(l),RID_INPUT,&input,&size,sizeof(RAWINPUTHEADER))!=UINT(-1)&&input.header.dwType==RIM_TYPEKEYBOARD&&!(input.data.keyboard.Flags&RI_KEY_BREAK)&&input.data.keyboard.VKey!=VK_CAPITAL)app->dismissInput();return DefWindowProcW(h,m,w,l);}
            if((m==WM_KEYDOWN||m==WM_SYSKEYDOWN)&&w!=VK_CAPITAL){app->dismissInput();return 0;}
            if(m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN||m==WM_MBUTTONDOWN||m==WM_XBUTTONDOWN){app->dismissInput();return 0;}
        }
        if(m==WM_COMMAND){app->menuCommand(LOWORD(w));return 0;}
        if(m==TrayMessage){if(LOWORD(l)==WM_RBUTTONUP||LOWORD(l)==WM_CONTEXTMENU)app->menu();else if((LOWORD(l)==WM_LBUTTONUP||LOWORD(l)==WM_LBUTTONDBLCLK)&&app->life.hidden)app->show();return 0;}
        if(m==WM_DISPLAYCHANGE||m==WM_DPICHANGED){app->displayChanged=true;app->hide();return 0;}
        if(m==WM_CLOSE){app->quitting=true;return 0;}
        if(m==WM_DESTROY){PostQuitMessage(0);return 0;}
        return DefWindowProcW(h,m,w,l);
    }
    void endInput(bool enable){
        if(overInput==enable)return;overInput=enable;
        RAWINPUTDEVICE raw={1,6,enable?DWORD(RIDEV_INPUTSINK):DWORD(RIDEV_REMOVE),enable?hwnd:nullptr};
        if(enable)rawKeyboard=RegisterRawInputDevices(&raw,1,sizeof(raw))!=FALSE;
        else if(rawKeyboard){RegisterRawInputDevices(&raw,1,sizeof(raw));rawKeyboard=false;}
        LONG_PTR style=GetWindowLongPtrW(hwnd,GWL_EXSTYLE);SetWindowLongPtrW(hwnd,GWL_EXSTYLE,enable?style&~LONG_PTR(WS_EX_TRANSPARENT):style|WS_EX_TRANSPARENT);
        SetWindowPos(hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_FRAMECHANGED);
        POINT p={};GetCursorPos(&p);if(enable&&PtInRect(&monitor,p))SetCursor(nullptr);else if(!enable)SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)));
    }
    void dismissInput(){
        if(!life.ended||life.hidden)return;
        double stamp=now();life.advance(float(std::max(0.,stamp-lastClock)));lastClock=stamp;
        if(life.canRestart())normalDismiss();
    }
    void chooseMonitor(bool followCursor){
        POINT p={};GetCursorPos(&p);
        HMONITOR m=followCursor||!monitorHandle?MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST):monitorHandle;
        MONITORINFO info={sizeof(info)};
        if(!GetMonitorInfoW(m,&info)){m=MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST);if(!GetMonitorInfoW(m,&info))throw std::runtime_error("No monitor");}
        monitorHandle=m;monitor=info.rcMonitor;work=info.rcWork;
    }
    void setupRenderer(bool followCursor){
        RECT oldMonitor=monitor,oldWork=work;chooseMonitor(followCursor);
        const UINT w=monitor.right-monitor.left,h=monitor.bottom-monitor.top;
        if(renderer&&renderer->width==w&&renderer->height==h&&!displayChanged&&EqualRect(&oldMonitor,&monitor)&&EqualRect(&oldWork,&work)){
            SetWindowPos(hwnd,HWND_TOPMOST,monitor.left,monitor.top,w,h,SWP_NOACTIVATE);
        }else{
            renderer.reset();
            SetWindowPos(hwnd,HWND_TOPMOST,monitor.left,monitor.top,w,h,SWP_NOACTIVATE);
            renderer=std::make_unique<Renderer>(hwnd,w,h,V{float(work.left-monitor.left),float(work.top-monitor.top)});
        }
        renderer->hudPosition=hudPosition;
        if(!game){masks=std::move(renderer->masks);game=std::make_unique<Game>(masks,seed);game->sound=[this](Cue c,float power){
            int combo=game->combo;
            if(c>=Charge0&&c<=Charge2)for(const auto& f:game->fruits)if(f.kind==Pom){combo=std::max(combo,1+f.bonusUnits/4);break;}
            audio.play(c,combo,power);
        };}
        float nw=float(work.right-work.left),nh=float(work.bottom-work.top);
        for(auto& m:renderer->masks){m.alpha.clear();m.alpha.shrink_to_fit();m.n=0;}for(auto& m:renderer->masks.durianParts){m.alpha.clear();m.alpha.shrink_to_fit();m.n=0;}
        if(game->width!=nw||game->height!=nh){
            float x=nw/game->width,y=nh/game->height,s=std::min(x,y);
            auto position=[&](V& p){p.x*=x;p.y*=y;};
            for(auto& f:game->fruits){position(f.pos);position(f.prev);position(f.start);position(f.delta);position(f.anchor);position(f.furthest);f.size*=s;f.base*=s;f.arc*=y;}
            for(auto& p:game->pieces){position(p.pose.pos);position(p.velocity);p.pose.sx*=s;p.pose.sy*=s;}
            for(auto& p:game->particles){position(p.pos);position(p.vel);p.radius*=s;}
            for(auto& hit:game->impacts)position(hit.pos);
            game->trail.clear();game->strikes.clear();game->marks.clear();game->width=nw;game->height=nh;
        }
        displayChanged=false;
    }
    void show(){
        if(displayChanged)setupRenderer(false);life.hidden=false;hasCursor=false;game->trail.clear();
        renderer->render(*game,life.endAge,!home);
        SetWindowPos(hwnd,HWND_TOPMOST,monitor.left,monitor.top,monitor.right-monitor.left,monitor.bottom-monitor.top,SWP_NOACTIVATE|SWP_SHOWWINDOW);
        if(!noTray&&!registered[5])registered[5]=RegisterHotKey(hwnd,5,MOD_NOREPEAT,VK_ESCAPE)!=0;
        endInput(life.ended);syncHud();audio.pause(false);if(home&&game->time==0)audio.play(Warning);audio.syncMusic(home?3:game->rank());lastClock=lastFrame=now();forceFrame=true;
    }
    void hide(){
        if(life.hidden)return;
        life.hidden=true;hasCursor=false;if(registered[5]){UnregisterHotKey(hwnd,5);registered[5]=false;}syncHud();if(hwnd){ShowWindow(hwnd,SW_HIDE);endInput(false);}if(game){game->trail.clear();}audio.pause(true);if(renderer)renderer->trim();lastClock=lastFrame=now();
    }
    void saveBest(){
        if(game&&!game->trial&&!noTray&&DWORD(game->score)>best){best=DWORD(game->score);writeBest(best);}
    }
    void menu(){
        HMENU m=CreatePopupMenu();if(!m)return;
        std::wstring score=L"\u0110i\u1ec3m: "+std::to_wstring(game->score)+L"  |  K\u1ef7 l\u1ee5c: "+std::to_wstring(best);
        AppendMenuW(m,MF_STRING|MF_GRAYED,0,score.c_str());AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        AppendMenuW(m,MF_STRING|(life.canRestart()?0:MF_GRAYED),NewGame,L"V\u00e1n m\u1edbi");
        AppendMenuW(m,MF_STRING|(life.canRestart()?0:MF_GRAYED),Trial,L"Th\u1eed arcade: s\u1ea7u ri\u00eang, l\u1ef1u, bom");
        AppendMenuW(m,MF_STRING|(!life.hidden&&life.ended&&!life.canRestart()&&registered[1]?MF_GRAYED:0),Toggle,life.hidden?L"Ti\u1ebfp t\u1ee5c (Caps Lock)":life.ended?L"\u1ea8n m\u00e0n h\u00ecnh v\u1ee1":L"\u1ea8n game (Caps Lock)");
        AppendMenuW(m,MF_STRING|(!audio.available?MF_GRAYED:0)|(audio.muted?MF_CHECKED:0),Mute,L"T\u1eaft \u00e2m thanh");
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);AppendMenuW(m,MF_STRING,Quit,L"Tho\u00e1t (Ctrl+Alt+Q)");
        POINT p={};GetCursorPos(&p);SetForegroundWindow(hwnd);UINT cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,p.x,p.y,0,hwnd,nullptr);DestroyMenu(m);PostMessageW(hwnd,WM_NULL,0,0);if(cmd)menuCommand(cmd);
    }
    void menuCommand(UINT id){
        if(id==Quit){quitting=true;return;}
        if(id==Toggle){if(life.ended&&!life.hidden&&registered[1])normalDismiss();else emergency();return;}
        if(id==Mute){audio.mute(!audio.muted);audio.syncMusic(life.hidden?0:home?3:game->rank());return;}
        if(id==Dismiss){normalDismiss();return;}
        if(id==NewGame&&life.canRestart())beginIntro();else if(id==Trial&&life.canRestart())restart(true);
    }
    void hotkey(int id){
        if(id==5){if(life.ended)dismissInput();else if(!life.hidden)hide();return;}if(id==1)emergency();else if(id==2){if(!registered[1])emergency();else if(life.ended)normalDismiss();else emergency();}
        else if(id==3)menuCommand(Mute);else if(id==4)quitting=true;
    }
    void tick(float dt,bool input){
        if(life.hidden)return;
        if(life.ended){life.advance(dt);return;}
        if(dragging){
            if(input){POINT p={};GetCursorPos(&p);moveHud(p);if(!(GetAsyncKeyState(VK_LBUTTON)&0x8000))finishHudDrag();}
            return; // Adjusting the HUD pauses the run and never creates a swipe.
        }
        game->step(dt);
        if(input&&!game->over()){
            POINT p={};GetCursorPos(&p);V q{float(p.x-work.left),float(p.y-work.top)};bool inside=q.x>=0&&q.x<=game->width&&q.y>=0&&q.y<=game->height;
            if(hasCursor&&inside&&previousVisible&&len2(q-previousCursor)>0){auto c=renderer->lastSubmittedCamera();game->appendTrail(previousCursor,q,dt);game->swipe(c.unproject(previousCursor),c.unproject(q),dt,false);}
            previousCursor=q;previousVisible=inside;hasCursor=true;
        }
        audio.syncMusic(home?3:game->rank(),dt);
        if(home&&!game->over()&&!game->any(Durian)){restart(false);return;}
        if(game->over()){if(home){audio.stopMusic();home=false;}life.die();syncHud();endInput(true);SetWindowPos(hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE);saveBest();}
    }
public:
    HWND hwnd=nullptr;std::unique_ptr<Renderer> renderer;Masks masks;std::unique_ptr<Game> game;Sound audio;Lifecycle life;uint32_t seed;
    App(bool trial,bool hidden,bool muted,bool test=false,uint32_t randomSeed=0):noTray(test),seed(randomSeed?randomSeed:uint32_t(GetTickCount64())){home=!trial&&!test;
        WNDCLASSEXW wc={sizeof(wc)};wc.lpfnWndProc=windowProc;wc.hInstance=instance;wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));wc.hIconSm=static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED));wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.lpszClassName=L"JustSliceNative";RegisterClassExW(&wc);
        chooseMonitor(true);
        hwnd=CreateWindowExW(OverlayStyle,wc.lpszClassName,L"Just Slice",WS_POPUP,monitor.left,monitor.top,monitor.right-monitor.left,monitor.bottom-monitor.top,nullptr,nullptr,instance,this);
        if(!hwnd)throw std::runtime_error("Create game window");
        try{
            if(!SetLayeredWindowAttributes(hwnd,0,255,LWA_ALPHA))throw std::runtime_error("Layered overlay");
            if(!test){DWORD packed=0,size=sizeof(packed);if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\KiemHoa",L"HudPositionV3",RRF_RT_REG_DWORD,nullptr,&packed,&size)==ERROR_SUCCESS)hudPosition={float(packed&65535)/65535,float(packed>>16)/65535};}
            WNDCLASSW hc={};hc.lpfnWndProc=hudProc;hc.hInstance=instance;hc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32646));hc.lpszClassName=L"KiemHoaScoreHit";RegisterClassW(&hc);
            hud=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_LAYERED,hc.lpszClassName,L"",WS_POPUP,0,0,1,1,hwnd,nullptr,instance,this);
            if(!hud||!SetLayeredWindowAttributes(hud,0,1,LWA_ALPHA))throw std::runtime_error("Score drag surface");
            setupRenderer(false);game->trial=trial;audio.mute(muted||test);best=readBest();if(home){audio.pause(true);game->startIntro();}
            if(!test){
                registered[1]=RegisterHotKey(hwnd,1,MOD_NOREPEAT,VK_CAPITAL)!=0;
                registered[2]=RegisterHotKey(hwnd,2,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'P')!=0;
                registered[3]=RegisterHotKey(hwnd,3,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'M')!=0;
                registered[4]=RegisterHotKey(hwnd,4,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'Q')!=0;
                if(!registered[1]&&!registered[2])throw std::runtime_error("Both emergency hotkeys unavailable");
                tray.cbSize=sizeof(tray);tray.hWnd=hwnd;tray.uID=1;tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;tray.uCallbackMessage=TrayMessage;tray.hIcon=wc.hIconSm?wc.hIconSm:wc.hIcon;
                wcscpy_s(tray.szTip,registered[1]?L"Just Slice | Caps Lock \u0111\u1ec3 \u1ea9n":L"Just Slice | Ctrl+Alt+P to hide");
                if(!Shell_NotifyIconW(NIM_ADD,&tray))throw std::runtime_error("Tray unavailable");
            }
            if(hidden){life.hidden=true;audio.pause(true);renderer->clearFrame();lastClock=lastFrame=now();}
            else show();
        }catch(...){cleanup();throw;}
    }
    ~App(){cleanup();}
    void cleanup(){finishHudDrag();if(hud){DestroyWindow(hud);hud=nullptr;}saveBest();audio.pause(true);if(tray.hWnd)Shell_NotifyIconW(NIM_DELETE,&tray);if(hwnd){endInput(false);for(int i=1;i<=5;i++)if(registered[i])UnregisterHotKey(hwnd,i);renderer.reset();DestroyWindow(hwnd);hwnd=nullptr;}}
    void emergency(){if(life.hidden)show();else hide();}
    void normalDismiss(){if(life.ended&&!life.canRestart())return;if(life.ended)beginIntro();else hide();}
    void beginIntro(){endInput(false);saveBest();audio.pause(true);game->startIntro();game->trial=false;life.reset();home=true;hasCursor=false;previousVisible=false;show();}
    void restart(bool trial){if(!life.canRestart())return;endInput(false);saveBest();audio.stop();setupRenderer(true);game->reset();game->trial=trial;life.reset();home=false;hasCursor=false;show();}
    RECT monitorRect()const{return monitor;}
    bool isHome()const{return home;}
    bool gameOverInput()const{return overInput;}
    bool gameOverKeyboardRegistered()const{return rawKeyboard;}
    HWND hudWindow()const{return hud;}
    bool hudDragging()const{return dragging;}
    void testHudMove(POINT p){moveHud(p);}
    void renderFrame(){renderer->render(*game,life.endAge,!home);syncHud();}
    void forceOver(){game->hurt({game->width*.48f,game->height*.43f},HealthMax,Crash);audio.stopMusic();life.die();syncHud();endInput(true);SetWindowPos(hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE);forceFrame=true;renderer->render(*game,life.endAge);}
    // Test advances the same state machine without reading or injecting physical mouse events.
    void testAdvance(float dt){tick(dt,false);}
    void run(){
        while(!quitting){
            bool active=!life.hidden&&(home||!life.ended||life.endAge<.30f||forceFrame);
            HANDLE waitHandle=renderer->latency;DWORD count=active?1:0;
            DWORD timeout=active?1000:(!life.hidden&&life.ended&&life.endAge<OverCooldown?DWORD(std::max(1.f,(OverCooldown-life.endAge)*1000)):INFINITE);
            DWORD signal=MsgWaitForMultipleObjects(count,count?&waitHandle:nullptr,FALSE,timeout,QS_ALLINPUT);
            if(signal==WAIT_FAILED)throw std::runtime_error("Frame wait failed");
            MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){if(m.message==WM_QUIT){quitting=true;break;}TranslateMessage(&m);DispatchMessageW(&m);}
            if(quitting)break;
            double stamp=now(),elapsed=stamp-lastClock;lastClock=stamp;
            if(life.hidden)continue;
            if(life.ended){life.advance(float(std::max(0.,elapsed)));if((active&&signal==WAIT_OBJECT_0)||forceFrame){renderer->render(*game,life.endAge);forceFrame=false;}continue;}
            if((active&&signal==WAIT_OBJECT_0)||forceFrame){
                float dt=clamp(float(stamp-lastFrame),.0001f,.055f);lastFrame=stamp;tick(dt,true);renderFrame();forceFrame=false;
            }
        }
    }
};
}
