#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dwmapi.h>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <d2d1_1.h>
#include <d2d1_3.h>
#include <dcomp.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <map>
#include <stdexcept>
#include <string>
#include <cstdio>
#include "game.hpp"
namespace kh {
using Microsoft::WRL::ComPtr;
inline void check(HRESULT hr,const char* where){if(FAILED(hr)){char b[180];sprintf_s(b,"%s (0x%08lX)",where,(unsigned long)hr);throw std::runtime_error(b);}}
struct Resource {
    const BYTE* data;UINT size;
    explicit Resource(int id){HRSRC r=FindResourceW(nullptr,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(10));if(!r)throw std::runtime_error("Missing embedded asset "+std::to_string(id));size=SizeofResource(nullptr,r);data=static_cast<const BYTE*>(LockResource(LoadResource(nullptr,r)));if(!data||!size)throw std::runtime_error("Empty asset");}
};
struct Pixels {UINT w=0,h=0;std::vector<BYTE> data;};
inline Pixels decode(IWICImagingFactory* wic,int id){
    Resource resource(id);ComPtr<IWICStream> stream;check(wic->CreateStream(&stream),"WIC stream");
    check(stream->InitializeFromMemory(const_cast<BYTE*>(resource.data),resource.size),"WIC resource");
    ComPtr<IWICBitmapDecoder> decoder;check(wic->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnLoad,&decoder),"WIC decode");
    ComPtr<IWICBitmapFrameDecode> frame;check(decoder->GetFrame(0,&frame),"WIC frame");
    ComPtr<IWICFormatConverter> cv;check(wic->CreateFormatConverter(&cv),"WIC converter");
    check(cv->Initialize(frame.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom),"WIC pixels");
    Pixels p;check(cv->GetSize(&p.w,&p.h),"WIC size");p.data.resize(size_t(p.w)*p.h*4);
    check(cv->CopyPixels(nullptr,p.w*4,UINT(p.data.size()),p.data.data()),"WIC copy");return p;
}
inline Mask cellMask(const Pixels& p,int index,int n,int cols){Mask m;m.n=n;m.alpha.resize((size_t(n)*n+7)/8);for(int y=0;y<n;y++)for(int x=0;x<n;x++)if(p.data[(size_t(y+index/cols*n)*p.w+x+index%cols*n)*4+3]>=128)m.set(x,y);return m;}
inline Mask paddedMask(const Pixels& p,int index,int n,int cols){Mask m;m.n=n;m.alpha.resize((size_t(n)*n+7)/8);int stride=n+4;for(int y=0;y<n;y++)for(int x=0;x<n;x++)if(p.data[(size_t(y+2+index/cols*stride)*p.w+x+2+index%cols*stride)*4+3]>=128)m.set(x,y);return m;}
inline Masks getMasks(const Pixels& p,const Pixels& coconut,const Pixels& durian,const Pixels& banana,const Pixels& potions,const Pixels& eggplant){
    if(p.w!=p.h||p.w%3)throw std::runtime_error("Invalid fruit atlas");
    Masks m;int n=int(p.w/3);
    for(int k=0;k<=Bomb;k++)m[k]=cellMask(p,k,n,3);
    if(coconut.w!=780||coconut.h!=260)throw std::runtime_error("Invalid coconut atlas");m[Coconut]=paddedMask(coconut,0,256,3);
    if(banana.w!=256||banana.h!=256)throw std::runtime_error("Invalid banana sprite");m[Banana]=cellMask(banana,0,256,1);
    if(eggplant.w!=256||eggplant.h!=256)throw std::runtime_error("Invalid eggplant sprite");m[Eggplant]=cellMask(eggplant,0,256,1);
    if(potions.w!=512||potions.h!=256)throw std::runtime_error("Invalid potion atlas");m[Elixir]=cellMask(potions,0,256,2);m[Hex]=cellMask(potions,1,256,2);
    m[Durian]=cellMask(durian,7,256,4);for(int i=0;i<7;i++)m.durianParts[i]=cellMask(durian,i,256,4);return m;
}
inline D2D1_POINT_2F point(V p){return D2D1::Point2F(p.x,p.y);}
inline D2D1_RECT_F box(V p,float w,float h){return D2D1::RectF(p.x,p.y,p.x+w,p.y+h);}
using Mat=D2D1::Matrix3x2F;
struct DamageVisual {uint32_t seed=0;int variant=0;V pos;float size=0,angle=0,mirror=1;struct Stripe {float x,y,h,w;uint32_t color;float alpha;};std::vector<Stripe> lines;};
struct StylePalette {uint32_t halo,body,core,number;};
inline StylePalette stylePalette(int rank){
    if(rank==3)return {0x2168f0,0x48b8ff,0xf1fbff,0x78d5ff};
    if(rank==2)return {0xca183b,0xff3759,0xffeceb,0xff5d68};
    if(rank==1)return {0xb96a08,0xffb92e,0xfff3d1,0xffcd55};
    return {0x9eb5d2,0xd6e7ff,0xffffff,0xffffff};
}
class Renderer {
    ComPtr<ID3D11Device> d3d;ComPtr<IDXGIDevice> dxgi;ComPtr<IDXGISwapChain1> chain;ComPtr<IDXGISwapChain2> chain2;
    ComPtr<ID2D1Factory1> factory;ComPtr<ID2D1Device> device;
    ComPtr<IDCompositionDevice> comp;ComPtr<IDCompositionTarget> target;ComPtr<IDCompositionVisual> visual;
    ComPtr<ID2D1Bitmap1> back,atlas,smoke,ember,glint,pomFaces,durianArt,coconutArt,bananaArt,potionArt,eggplantArt,heroFx,pod,lcd;
    BOOL motionAllowed=TRUE;
    std::array<ComPtr<ID2D1Bitmap1>,6> crackTex;
    ComPtr<ID2D1DeviceContext3> batchDC;ComPtr<ID2D1SpriteBatch> spriteBatch;ComPtr<ID2D1Bitmap1> particleAtlas,markAtlas;
    std::array<std::array<ComPtr<ID2D1PathGeometry>,3>,3> speedCels;
    std::array<ComPtr<ID2D1PathGeometry>,KindCount> skins;
    std::array<ComPtr<ID2D1PathGeometry>,6> armorSkins;
    ComPtr<ID2D1SolidColorBrush> brush;ComPtr<ID2D1StrokeStyle> rounded;
    ComPtr<IDWriteFactory> write;ComPtr<IDWriteTextFormat> scoreFormat,bonusFormat,waterTitleFormat,waterSubFormat;
    ComPtr<IDWriteTextLayout> scoreText,bonusText,waterTitle,waterSub;
    int oldScore=-1,oldBonus=-1,overIndex=-1;
    Camera submittedCamera{};
    DWRITE_TEXT_METRICS scoreMetrics{},waterTitleMetrics{},waterSubMetrics{};
    RECT hudBounds{};
    std::map<uint32_t,ComPtr<ID2D1Bitmap1>> halves;
    std::vector<DamageVisual> damage;ComPtr<ID2D1CommandList> damageCommands;V damageOrigin{};UINT damageW=0,damageH=0;
    std::vector<DamageVisual::Stripe> endLines;
    UINT cell=0;uint32_t endSeed=0;bool overCached=false;
    V origin;Mat actorsWorld=Mat::Identity();
    struct Sprite{D2D1_RECT_F dest;D2D1_RECT_U src;D2D1_COLOR_F color;D2D1_MATRIX_3X2_F transform;};
    bool visible(V p,float extent)const{
        float scale=actorsWorld._11,x=p.x*scale+actorsWorld._31,y=p.y*scale+actorsWorld._32,r=extent*scale+2;
        return x+r>=0&&y+r>=0&&x-r<=width&&y-r<=height;
    }
    void submitSprites(ID2D1Bitmap1* texture,const Sprite* sprites,UINT count){
        if(!count)return;
        spriteBatch->Clear();check(spriteBatch->AddSprites(count,&sprites[0].dest,&sprites[0].src,&sprites[0].color,&sprites[0].transform,sizeof(Sprite),sizeof(Sprite),sizeof(Sprite),sizeof(Sprite)),"sprites");
        auto aa=dc->GetAntialiasMode();dc->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
        batchDC->DrawSpriteBatch(spriteBatch.Get(),texture,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,D2D1_SPRITE_OPTIONS_CLAMP_TO_SOURCE_RECTANGLE);dc->SetAntialiasMode(aa);
    }
    Mat world()const{return Mat::Translation(origin.x,origin.y);}
    Mat poseMatrix(const Pose& p,V pivot={50,50})const{return Mat::Translation(-pivot.x,-pivot.y)*Mat::Scale(p.sx,p.sy)*Mat::Rotation(p.angle*180/Pi)*Mat::Translation(p.pos.x,p.pos.y)*actorsWorld;}
    ID2D1SolidColorBrush* ink(uint32_t color,float alpha=1){brush->SetColor(D2D1::ColorF(color,clamp(alpha,0,1)));return brush.Get();}
    void ellipse(V p,float x,float y,uint32_t c,float a=1){dc->FillEllipse(D2D1::Ellipse(point(p),x,y),ink(c,a));}
    void line(V a,V b,uint32_t c,float w,float opacity=1){dc->DrawLine(point(a),point(b),ink(c,opacity),w,rounded.Get());}
    void rect(V p,float w,float h,uint32_t c,float a=1){if(w>0&&h>0)dc->FillRectangle(box(p,w,h),ink(c,a));}
    void bitmap(ID2D1Bitmap1* bm,D2D1_RECT_F dest,float opacity=1,const D2D1_RECT_F* src=nullptr){dc->DrawBitmap(bm,&dest,opacity,D2D1_INTERPOLATION_MODE_LINEAR,src,nullptr);}
    void artCell(ID2D1Bitmap1* bm,int index,int cols,float n=256.f,float opacity=1){auto src=D2D1::RectF((index%cols)*n,(index/cols)*n,(index%cols+1)*n,(index/cols+1)*n);bitmap(bm,box({},100,100),opacity,&src);}
    D2D1_RECT_F paddedRect(int index,int cols,float n)const{float stride=n+4,x=(index%cols)*stride+2,y=(index/cols)*stride+2;return D2D1::RectF(x,y,x+n,y+n);}
    void paddedCell(ID2D1Bitmap1* bm,int index,int cols,float n,D2D1_RECT_F dest,float opacity=1){auto src=paddedRect(index,cols,n);bitmap(bm,dest,opacity,&src);}
    void fruitBitmap(Kind k){if(potion(k)){auto src=box({float(k-Elixir)*256,0},256,256);bitmap(potionArt.Get(),box({},100,100),1,&src);return;}if(k==Banana||k==Eggplant){bitmap(k==Banana?bananaArt.Get():eggplantArt.Get(),box({},100,100));return;}if(k==Coconut){paddedCell(coconutArt.Get(),0,3,256,box({},100,100));return;}if(k==Durian){artCell(durianArt.Get(),7,4);return;}auto src=D2D1::RectF(float(k%3*cell),float(k/3*cell),float((k%3+1)*cell),float((k/3+1)*cell));bitmap(atlas.Get(),box({},100,100),1,&src);}
    void clip(ID2D1Geometry* g){D2D1_LAYER_PARAMETERS1 p=D2D1::LayerParameters1();p.contentBounds=D2D1::InfiniteRect();p.geometricMask=g;p.maskAntialiasMode=D2D1_ANTIALIAS_MODE_PER_PRIMITIVE;dc->PushLayer(p,nullptr);}
    void unclip(){dc->PopLayer();}
    ComPtr<ID2D1PathGeometry> poly(const V* p,size_t count){
        ComPtr<ID2D1PathGeometry> g;check(factory->CreatePathGeometry(&g),"polygon");ComPtr<ID2D1GeometrySink> s;check(g->Open(&s),"polygon sink");s->BeginFigure(point(p[0]),D2D1_FIGURE_BEGIN_FILLED);for(size_t i=1;i<count;i++)s->AddLine(point(p[i]));s->EndFigure(D2D1_FIGURE_END_CLOSED);check(s->Close(),"polygon close");return g;
    }
    ComPtr<ID2D1PathGeometry> face(V a,V b,V n,float depth){
        ComPtr<ID2D1PathGeometry> g;check(factory->CreatePathGeometry(&g),"face");ComPtr<ID2D1GeometrySink> s;check(g->Open(&s),"face sink");s->BeginFigure(point(a),D2D1_FIGURE_BEGIN_FILLED);s->AddLine(point(b));s->AddQuadraticBezier(D2D1::QuadraticBezierSegment(point(mix(a,b,.52f)+n*depth*2),point(a)));s->EndFigure(D2D1_FIGURE_END_CLOSED);check(s->Close(),"face close");return g;
    }
    ComPtr<ID2D1PathGeometry> trace(const Mask& m){
        int n=m.n,stride=n+1;std::vector<uint8_t> edges(size_t(stride)*stride);
        auto solid=[&](int x,int y){return x>=0&&x<n&&y>=0&&y<n&&m.solid(x,y);};
        auto add=[&](int x,int y,int dir){edges[y*stride+x]|=uint8_t(1<<dir);};
        for(int y=0;y<n;y++)for(int x=0;x<n;x++)if(solid(x,y)){
            if(!solid(x,y-1))add(x,y,0);if(!solid(x+1,y))add(x+1,y,1);if(!solid(x,y+1))add(x+1,y+1,2);if(!solid(x-1,y))add(x,y+1,3);
        }
        ComPtr<ID2D1PathGeometry> g;check(factory->CreatePathGeometry(&g),"skin path");ComPtr<ID2D1GeometrySink> s;check(g->Open(&s),"skin sink");s->SetFillMode(D2D1_FILL_MODE_ALTERNATE);
        auto vertex=[&](int v){return D2D1::Point2F(float(v%stride)*100/n,float(v/stride)*100/n);};
        auto next=[&](int v,int incoming){for(int turn=1;turn>=-2;--turn){int d=(incoming+turn+4)&3;if(edges[v]&(1<<d))return d;}throw std::runtime_error("Unclosed alpha contour");};
        const int offsets[]={1,stride,-1,-stride};
        for(int start=0;start<int(edges.size());start++)while(edges[start]){
            int v=start,d=next(v,3),steps=0;s->BeginFigure(vertex(v),D2D1_FIGURE_BEGIN_FILLED);
            do{edges[v]&=uint8_t(~(1<<d));v+=offsets[d];if(v<0||v>=int(edges.size())||++steps>int(edges.size())*4)throw std::runtime_error("Invalid alpha contour");if(v==start)break;int nd=next(v,d);if(nd!=d)s->AddLine(vertex(v));d=nd;}while(true);
            s->EndFigure(D2D1_FIGURE_END_CLOSED);
        }
        check(s->Close(),"skin close");return g;
    }
    ComPtr<ID2D1Bitmap1> gpu(const Pixels& p){
        ComPtr<ID2D1Bitmap1> bm;auto props=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        check(dc->CreateBitmap(D2D1::SizeU(p.w,p.h),p.data.data(),p.w*4,&props,&bm),"texture");return bm;
    }
    ComPtr<ID2D1Bitmap1> blank(UINT w,UINT h,D2D1_BITMAP_OPTIONS options=D2D1_BITMAP_OPTIONS_TARGET){
        auto props=D2D1::BitmapProperties1(options,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);ComPtr<ID2D1Bitmap1> bm;check(dc->CreateBitmap(D2D1::SizeU(w,h),nullptr,0,&props,&bm),"target texture");return bm;
    }
    template<class F> ComPtr<ID2D1Bitmap1> bake(UINT n,F fn){
        ComPtr<ID2D1Image> old;dc->GetTarget(&old);auto bm=blank(n,n);dc->SetTarget(bm.Get());dc->BeginDraw();dc->Clear(D2D1::ColorF(0.f,0.f,0.f,0.f));dc->SetTransform(Mat::Scale(n/100.f,n/100.f));fn();check(dc->EndDraw(),"bake");dc->SetTarget(old.Get());dc->SetTransform(Mat::Identity());return bm;
    }
    ComPtr<ID2D1Bitmap1> makeGlint(){
        Pixels p;p.w=p.h=64;p.data.resize(64*64*4);for(int y=0;y<64;y++)for(int x=0;x<64;x++){
            float a=std::abs(x-31.5f)/32,b=std::abs(y-31.5f)/32,r=std::sqrt(a*a+b*b);
            float star=std::max(std::pow(clamp(1-a,0,1),1.8f)*std::exp(-b*b*240),std::pow(clamp(1-b,0,1),1.8f)*std::exp(-a*a*240));
            float k=clamp(star*.91f+std::pow(clamp(1-r,0,1),3)*.62f,0,1);int i=(y*64+x)*4;p.data[i]=BYTE(181*k);p.data[i+1]=BYTE(236*k);p.data[i+2]=BYTE(255*k);p.data[i+3]=BYTE(255*k);
        }return gpu(p);
    }
    ComPtr<ID2D1Bitmap1> radial(uint32_t color,bool isSmoke){
        Pixels p;p.w=p.h=64;p.data.resize(64*64*4);float red=float((color>>16)&255),green=float((color>>8)&255),blue=float(color&255);
        for(int y=0;y<64;y++)for(int x=0;x<64;x++){float r=len(V{(x-31.5f)/32,(y-31.5f)/32});float a=std::pow(clamp(1-r,0,1),isSmoke?1.7f:2.6f);if(isSmoke)a*=.74f+.26f*std::sin(x*.45f+y*.32f);int i=(y*64+x)*4;p.data[i]=BYTE(blue*a);p.data[i+1]=BYTE(green*a);p.data[i+2]=BYTE(red*a);p.data[i+3]=BYTE(a*255);}
        return gpu(p);
    }
    void podArt(V p,float sx,float sy){
        ellipse(p,sx,sy,0xa96e27);ellipse(p+V{-sx*.07f,-sy*.08f},sx*.92f,sy*.92f,0xf1b949);ellipse(p+V{-sx*.18f,-sy*.16f},sx*.74f,sy*.77f,0xffdb7d);ellipse(p+V{-sx*.33f,-sy*.36f},sx*.25f,sy*.25f,0xffedb1,.82f);
    }
    void drawFace(const Fruit& f,float time){
        paddedCell(pomFaces.Get(),f.faceState(time)*8+f.faceFrame(time),8,192,box({},100,100));
    }
    void drawSlash(V at,float size,V dir,float age,float opacity=.9f){
        int frame=slashFrame(age);if(frame<0)return;
        dc->SetTransform(Mat::Rotation(std::atan2(dir.y,dir.x)*180/Pi,point(at))*actorsWorld);
        paddedCell(heroFx.Get(),96+frame,8,96,box(at-V{size*.5f,size*.5f},size,size),opacity);
        dc->SetTransform(actorsWorld);
    }
    void drawFruit(const Fruit& f,float time){
        if(f.age<0)return;
        if(motionAllowed&&hero(f.kind)&&f.age<.36f&&f.hits==0){
            dc->SetTransform(actorsWorld);float u=f.age/.36f,r=f.size*(.65f+(.48f*(1-u))),a=std::sin(Pi*u);
            uint32_t color=f.kind==Pom?0xff6182:f.kind==Coconut?0xffdc83:0xffa84d;
            for(int i=0;i<10;i++){
                float theta=i*2*Pi/10;V v{std::cos(theta),std::sin(theta)};
                line(f.pos+v*r,f.pos+v*(r+f.size*.35f*(1-u)),i%2?color:0xfff1ce,1.5f+2*a,a*.78f);
            }
        }
        if(f.kind==Durian&&f.route==Approach){
            float u=clamp(f.age/f.travel,0,1),power=ease((u-.27f)/.73f);
            if(power>0){dc->SetTransform(actorsWorld);float r=f.size*.5f;
                for(int i=0;i<17;i++){float a=i*2.39996f+f.id*.17f;V v{std::cos(a),std::sin(a)};float phase=std::fmod(time*3.4f+i*.177f,1.f);V p=f.pos+v*(r*(.90f+phase*.95f));float distance=r*(.28f+phase*.70f);line(p,p+v*distance,i%3==0?0xffd899:0xff4c37,2.f+power*2.1f,power*(1-phase)*.62f);if(i%3==0)line(p+v*distance*.25f,p+v*distance*.67f,0xfff3c1,1.1f,power*(1-phase)*.70f);}
            }
        }
        dc->SetTransform(poseMatrix(f.pose(time)));
        if(f.kind==Durian&&f.shell!=63){
            artCell(durianArt.Get(),0,4);for(int i=0;i<6;i++)if(f.shell&(1<<i))artCell(durianArt.Get(),i+1,4);
        }else if(f.kind==Coconut)paddedCell(coconutArt.Get(),std::min(2,f.hits),3,256,box({},100,100));else fruitBitmap(f.kind);
        if(f.kind==Pom)drawFace(f,time);
        if(f.requiredCuts>1){
            int remain=f.requiredCuts-f.hits;
            dc->DrawGeometry(skins[f.kind].Get(),ink(0x352036,.96f),4.2f);
            dc->DrawGeometry(skins[f.kind].Get(),ink(remain==3?0xff784d:remain==2?0xffd25e:0xcaff75,.98f),remain==1?1.9f:2.5f);
        }
        if(f.requiredCuts>1&&f.hits>0){
            clip(skins[f.kind].Get());
            for(int i=0;i<std::min(f.hits,int(FruitScarCap));i++){
                V d=f.scarDir[i],a=f.scarAt[i]-d*65.f,b=f.scarAt[i]+d*65.f;
                line(a,b,0x512047,3.f,.95f);V off=perp(d)*.8f;
                line(a+off,b+off,0xfff3bd,1.45f,.98f);
            }
            unclip();
        }
        if(f.requiredCuts>1){
            // Remaining armor pips stay screen-upright as the fruit spins.
            dc->SetTransform(actorsWorld);
            int remaining=f.requiredCuts-f.hits;
            float radius=clamp(f.size*.031f,4.0f,9.0f),gap=radius*2.8f;
            V top=f.pos+V{0,-f.size*.59f};
            for(int i=0;i<f.requiredCuts;i++){
                V p=top+V{(i-(f.requiredCuts-1)*.5f)*gap,0};
                ellipse(p,radius+1.6f,radius+1.6f,0x251d30,.95f);
                ellipse(p,radius,radius,i<remaining?(remaining==3?0xff784d:remaining==2?0xffd25e:0xcaff75):0x514158,.98f);
                if(i<remaining)ellipse(p+V{-radius*.20f,-radius*.24f},radius*.35f,radius*.28f,0xfffbec,.85f);
            }
            dc->SetTransform(poseMatrix(f.pose(time)));
        }
        if(f.kind==Coconut){
            dc->SetTransform(actorsWorld);
            float radius=f.size*.49f;
            ellipse(f.pos,radius*1.08f,radius*1.08f,0xffd76e,.09f+.04f*std::sin(time*5));
            // Small golden rescue sparkle, no obstruction of the cut surface.
            V p=f.pos+V{radius*.64f,-radius*.74f};
            line(p-V{7,0},p+V{7,0},0xffefba,1.8f,.9f);line(p-V{0,7},p+V{0,7},0xffefba,1.8f,.9f);
            dc->SetTransform(poseMatrix(f.pose(time)));
        }
        if(f.kind==Bomb){
            V tip{83,14};float flicker=.68f+.25f*std::sin(time*52+f.id)+.09f*std::sin(time*91);
            bitmap(ember.Get(),box(tip-V{13,13},26,26),flicker);ellipse(tip,2.5f,2.3f,0xfff4ae,flicker);
            for(int i=0;i<5;i++){float age=std::fmod(time*2.9f+i*.21f,1.f),a=i*2.4f+f.id*.6f;V p=tip+V{std::cos(a)*age*13,std::sin(a)*age*9-age*9};ellipse(p,.7f+1.1f*(1-age),.7f+1.1f*(1-age),i%2?0xffb63b:0xfff4aa,1-age);}
            bitmap(smoke.Get(),box(tip+V{-8,-18},15,18),.28f*(.7f+.3f*std::sin(time*9)));
        }
        if(f.kind==Durian&&f.warned&&f.shell==63){float threat=ease((f.age/f.travel-.65f)/.35f);dc->FillGeometry(skins[Durian].Get(),ink(0xb82819,.11f*threat));}
        if(f.kind==Durian&&f.hits>0&&f.hits%3!=0&&f.hitPlate>=0&&(f.shell&(1<<f.hitPlate))&&time-f.lastHit>=0&&time-f.lastHit<8.f/30){int frame=std::min(7,int((time-f.lastHit)*30));clip(armorSkins[f.hitPlate].Get());paddedCell(heroFx.Get(),112+frame,8,96,box(f.hitLocal-V{21,21},42,42));unclip();}
        if(f.kind==Pom&&f.hits>0)drawSlash(mix(f.pos,f.hitAt,.62f),f.size*.88f,f.stroke,time-f.lastHit,.94f);
        if((f.kind==Coconut||f.kind==Durian)&&f.hits>0)drawSlash(f.hitAt,f.size*.52f,f.stroke,time-f.lastHit,.72f);
        if(f.kind==Durian&&time-f.lastHit<.12f){dc->SetTransform(actorsWorld);float fade=clamp(1-(time-f.lastHit)/.12f,0,1),s=f.size*.24f;bitmap(glint.Get(),box(f.hitAt-V{s*.5f,s*.5f},s,s),fade*.86f);}
    }
    void drawFruits(const Game& g){
        // Preserve original painter order; batch only contiguous regular-fruit runs.
        for(size_t i=0;i<g.fruits.size();){
            if(!spriteBatch||g.fruits[i].kind>Dragon||g.fruits[i].requiredCuts>1){drawFruit(g.fruits[i++],g.time);continue;}
            size_t end=i+1;while(end<g.fruits.size()&&g.fruits[end].kind<=Dragon&&g.fruits[end].requiredCuts==1)++end;
            if(end-i<3){while(i<end)drawFruit(g.fruits[i++],g.time);continue;}
            std::array<Sprite,25> batch;UINT n=0;
            dc->SetTransform(Mat::Identity());
            for(;i<end;i++){
                const auto& f=g.fruits[i];if(f.age<0||!visible(f.pos,f.size))continue;
                UINT x=(f.kind%3)*cell,y=(f.kind/3)*cell;
                batch[n++]={box({},100,100),D2D1::RectU(x,y,x+cell,y+cell),D2D1::ColorF(0xffffff),poseMatrix(f.pose(g.time))};
                if(n==batch.size()){submitSprites(atlas.Get(),batch.data(),n);n=0;}
            }
            submitSprites(atlas.Get(),batch.data(),n);
        }
    }
    void drawHalf(const Piece& p){
        const uint32_t rind[]={0x4d9834,0xef8829,0xddb21d,0xc62e48,0x74318c,0xcd2271,0x9c8e33,0xd03558,0x3a3242,0x6e4025,0xc99527,0x3788a9,0x8653aa,0x5d2b88};
        V n=perp(p.tangent)*float(p.side),longAxis=p.tangent*175;
        V vertices[]={p.cut-longAxis,p.cut+longAxis,p.cut+longAxis+n*190,p.cut-longAxis+n*190};
        auto half=poly(vertices,4);clip(half.Get());
        ComPtr<ID2D1PathGeometry> second;
        if(p.recutSide){V t=p.recutDir*175,n2=perp(p.recutDir)*float(p.recutSide)*190;V v[]={p.recutAt-t,p.recutAt+t,p.recutAt+t+n2,p.recutAt-t+n2};second=poly(v,4);clip(second.Get());}
        fruitBitmap(p.kind);clip(skins[p.kind].Get());
        float span=p.max-p.min;
        if(span>2){
            V a=p.cut+p.tangent*p.min,b=p.cut+p.tangent*p.max;float depth=span*.28f,rim=std::min(2.5f,span*.075f);
            auto outer=face(a,b,n,depth);clip(outer.Get());dc->FillGeometry(outer.Get(),ink(rind[p.kind]));
            auto pith=face(a+p.tangent*rim*.45f,b-p.tangent*rim*.45f,n,depth*.92f);dc->FillGeometry(pith.Get(),ink(0xffefd0));
            auto inside=face(a+p.tangent*rim+n*.55f,b-p.tangent*rim+n*.55f,n,depth*.80f);dc->FillGeometry(inside.Get(),ink(flesh[p.kind]));clip(inside.Get());
            auto at=[&](float x,float y){return a+p.tangent*x+n*y;};
            if(p.kind==Tangerine||p.kind==Lemon){
                V center=at(span*.50f,depth*.10f);for(int j=1;j<8;j++)line(center,at(span*j/8,depth*1.1f),0xffefc3,1.15f);
                ellipse(center,1.9f,1.9f,0xfff3d0);
            }else if(p.kind==Apple||p.kind==Plum){
                ellipse(at(span*.5f,depth*.38f),span*.14f,depth*.26f,0xe3ad70);
                if(p.kind==Plum)ellipse(at(span*.5f,depth*.42f),span*.105f,depth*.20f,seedColor[p.kind]);
                else for(int i=-1;i<=1;i++)ellipse(at(span*(.5f+i*.07f),depth*(.3f+.11f*std::abs(i))),1.35f,2.0f,seedColor[p.kind]);
            }else if(p.kind==Banana){
                for(int j=1;j<=3;j++)line(at(span*j/4,depth*.15f),at(span*j/4+.5f,depth*.65f),0xd0ac66,.8f,.6f);
            }else if(p.kind==Eggplant){
                for(int j=1;j<8;j++)ellipse(at(span*j/8.f,depth*(.26f+.21f*(j%2))),.85f,1.45f,seedColor[Eggplant],.84f);
            }else if(p.kind!=Coconut){
                int rows=p.kind==Dragon?3:2,count=p.kind==Dragon?11:7;
                for(int r=0;r<rows;r++)for(int j=1;j<=count;j++){float x=span*(j+(r%2)*.4f)/(count+1);ellipse(at(x,depth*(.23f+r*.22f)),p.kind==Dragon?.7f:1.4f,p.kind==Dragon?.7f:1.f,seedColor[p.kind]);}
            }
            unclip();line(a,b,0xfff1d0,.9f,.8f);unclip();
        }
        if(p.recutSide){
            V a=p.recutAt+p.recutDir*p.recutMin,b=p.recutAt+p.recutDir*p.recutMax,n2=perp(p.recutDir)*float(p.recutSide);
            float depth=(p.recutMax-p.recutMin)*.23f;
            auto edge=face(a,b,n2,depth);dc->FillGeometry(edge.Get(),ink(0xffefd0));
            auto inside=face(a+p.recutDir,b-p.recutDir,n2,depth*.78f);dc->FillGeometry(inside.Get(),ink(flesh[p.kind]));line(a,b,0xfff7de,.8f,.9f);
        }
        unclip();if(second)unclip();unclip();
    }
    void prepareHalves(const Game& g){
        for(auto it=halves.begin();it!=halves.end();){if(std::none_of(g.pieces.begin(),g.pieces.end(),[&](const Piece& p){return p.id==it->first;}))it=halves.erase(it);else ++it;}
        for(const auto& p:g.pieces)if(p.type==Half&&!halves.count(p.id))halves.emplace(p.id,bake(UINT(clamp(std::ceil(std::max(p.pose.sx,p.pose.sy)*100/32)*32,128,224)),[&]{drawHalf(p);}));
    }
    void drawPieces(const Game& g){
        for(const auto& p:g.pieces){
            if(!visible(p.pose.pos,std::max(p.pose.sx,p.pose.sy)*(p.type==Shell?142.f:72.f)))continue;
            Pose pose=p.shownPose();
            if(p.type==Shell){pose.sx*=1-.35f*ease(p.age/.46f);pose.sy*=1-.10f*ease(p.age/.6f);}
            dc->SetTransform(poseMatrix(pose,p.pivot));float a=clamp((p.life-p.age)*5,0,1);
            if(p.type==Shell)artCell(durianArt.Get(),p.sector+1,4,256,a);
            else bitmap(p.type==Half?halves.at(p.id).Get():pod.Get(),box({},100,100),a);
        }
    }
    // Bake small screen decals and sword images once. Alpha, tint, pose remain live.
    ComPtr<ID2D1Bitmap1> makeMarkAtlas(){
        return bake(256,[&]{
            dc->SetTransform(Mat::Identity());
            V shadow[]={{3,16},{49,20},{109,25},{189,20},{253,16},{151,9},{70,11}};
            auto rim=poly(shadow,7);dc->FillGeometry(rim.Get(),ink(0x100d13,.88f));
            V edge[]={{4,16},{63,17},{117,21},{190,17},{252,16},{151,11},{91,13}};
            auto scar=poly(edge,7);dc->FillGeometry(scar.Get(),ink(0x050509,.98f));
            line({18,19},{112,24},0xf0e5e5,1.4f,.38f);
            line({112,24},{240,18},0xf0e5e5,1.1f,.27f);
            for(int tile=0;tile<4;tile++){
                V c{32.f+tile*64,64};V pts[12];
                uint32_t seed=0x976d321u+uint32_t(tile)*0x9e3779b9u;
                for(int i=0;i<12;i++){
                    float a=i*2*Pi/12,r=.56f+.42f*((seed>>(i*2))&3)/3.f;
                    pts[i]=c+V{std::cos(a)*24*r,std::sin(a)*16*r};
                }
                auto shape=poly(pts,12);dc->FillGeometry(shape.Get(),ink(0xffffff));
                for(int i=0;i<3;i++){V p=c+V{float(i*8-9),(i%2?1.f:-1.f)*(20.f+i*3)};ellipse(p,2.8f+i*.7f,1.8f+i*.5f,0xffffff,.9f);}
            }
            // A tapered, high-contrast cel; color comes from the live rank palette.
            V halo[]={{3,128},{91,115},{253,128},{161,141}};
            V blade[]={{3,128},{111,123},{253,128},{141,133}};
            V core[]={{6,128},{111,126.4f},{250,128},{141,129.6f}};
            auto h=poly(halo,4),b=poly(blade,4),c=poly(core,4);
            dc->FillGeometry(h.Get(),ink(0xffffff,.18f));dc->FillGeometry(b.Get(),ink(0xffffff,.56f));dc->FillGeometry(c.Get(),ink(0xffffff,.98f));
        });
    }
    void makeSpeedCels(){
        // Nine cached vector paths, three color layers per cel. Rasterize at the output size.
        for(int frame=0;frame<3;frame++){
            std::array<ComPtr<ID2D1GeometrySink>,3> sinks;
            for(int c=0;c<3;c++){
                check(factory->CreatePathGeometry(&speedCels[frame][c]),"speed cel");
                check(speedCels[frame][c]->Open(&sinks[c]),"speed sink");
            }
            uint32_t seed=0x8f12b70u+uint32_t(frame)*0x9e3779b9u;
            auto rnd=[&]{seed=seed*1664525u+1013904223u;return float(seed>>8)/16777216.f;};
            for(int side=0;side<4;side++){
                int count=side%2?27:40;
                for(int i=0;i<count;i++){
                    float u=4+376*(i+.13f+.74f*rnd())/count;
                    V p=side==0?V{u,0}:side==1?V{384,u}:side==2?V{u,384}:V{0,u};
                    V d=V{192,192}-p,n=perp(norm(d));
                    float reach=.11f+.29f*rnd(),w=.14f+1.65f*rnd()*rnd()+(i%7==0?.95f:0.f);
                    auto& s=sinks[i%5==0?0:i%3==0?1:2];
                    s->BeginFigure(point(p-n*w),D2D1_FIGURE_BEGIN_FILLED);
                    s->AddLine(point(p+d*reach));s->AddLine(point(p+n*w));
                    s->EndFigure(D2D1_FIGURE_END_CLOSED);
                }
            }
            for(auto& s:sinks)check(s->Close(),"speed close");
        }
    }
    void drawSpeedLines(const Game& g){
        if(!motionAllowed||!speedCels[0][0])return;
        float opacity=clamp((1-g.worldRate())/.70f,0,1)*.85f;
        if(opacity<.01f)return;
        int frame=int(g.time*12.f)%3;
        dc->SetTransform(Mat::Scale(g.width/384.f,g.height/384.f)*world());
        constexpr uint32_t colors[]={0x88e2ff,0x1458df,0x2998ff};
        for(int i=0;i<3;i++)dc->FillGeometry(speedCels[frame][i].Get(),ink(colors[i],opacity));
        dc->SetTransform(world());
    }
    void drawMarks(const Game& g){
        dc->SetTransform(world());
        if(spriteBatch){
            std::array<Sprite,MarkCap> sprites;UINT count=0;
            for(const auto& m:g.marks){
                float fade=clamp(1-(g.time-m.born)/(m.scar?ScarLife:StainLife),0,1);fade*=fade;
                V d=m.dir;Mat transform(d.x,d.y,-d.y,d.x,m.pos.x-m.pos.x*d.x+m.pos.y*d.y,m.pos.y-m.pos.x*d.y-m.pos.y*d.x);
                if(m.scar){
                    float h=clamp(g.shortSide()*.0145f,9.7f,21.3f);
                    sprites[count++]={box(m.pos-V{m.size*.5f,h*.5f},m.size,h),D2D1::RectU(0,0,256,32),D2D1::ColorF(0xffffff,std::sqrt(fade)*.92f),transform};
                }
                else{UINT x=(m.seed%4)*64;sprites[count++]={box(m.pos-V{m.size*1.33f,m.size*1.33f},m.size*2.66f,m.size*2.66f),D2D1::RectU(x,32,x+64,96),D2D1::ColorF(m.color,fade*.21f),transform};}
            }
            submitSprites(markAtlas.Get(),sprites.data(),count);return;
        }
        for(const auto& m:g.marks){
            float fade=clamp(1-(g.time-m.born)/(m.scar?ScarLife:StainLife),0,1);fade*=fade;
            if(m.scar){
                V d=m.dir,n=perp(d),a=m.pos-d*m.size*.5f,b=m.pos+d*m.size*.5f;
                float h=clamp(g.shortSide()*.0145f,9.7f,21.3f)/32.f;
                V edge[]={a,m.pos-d*m.size*.30f+n*4*h,m.pos-d*m.size*.07f+n*9*h,b,m.pos+d*m.size*.09f-n*7*h,m.pos-d*m.size*.22f-n*5*h};
                auto shadow=poly(edge,6);dc->FillGeometry(shadow.Get(),ink(0x100d13,std::sqrt(fade)*.85f));
                line(a+n*2*h,b+n*2*h,0x08080c,3*h,std::sqrt(fade)*.8f);
            }else{
                V n=perp(m.dir);V pts[12];
                for(int i=0;i<12;i++){
                    float a=i*2*Pi/12,r=.56f+.42f*((m.seed>>(i*2))&3)/3.f;
                    pts[i]=m.pos+m.dir*(std::cos(a)*m.size*r)+n*(std::sin(a)*m.size*r*.55f);
                }
                auto stain=poly(pts,12);dc->FillGeometry(stain.Get(),ink(m.color,fade*.21f));
                for(int i=0;i<3;i++){
                    float f=.9f+.33f*i;V p=m.pos+n*m.size*f*((m.seed>>i)&1?1.f:-1.f)+m.dir*m.size*(.25f*i-.2f);
                    float r=m.size*(.06f+.025f*i);ellipse(p,r*1.3f,r,m.color,fade*.18f);
                }
            }
        }
    }
    void drawTrail(const Game& g){
        if(g.trail.size()<2)return;
        const auto palette=stylePalette(g.rank());
        struct Sample{V p,n;float w;};
        struct Span{size_t first,end;V beginN,endN;bool join;};
        std::array<Sample,TrailCap*5> samples;std::array<Span,TrailCap*5> spans;
        size_t count=0,spanCount=0;
        float unit=clamp(g.shortSide()/900,.8f,1.25f)*(g.rank()==3?1.18f:g.rank()==2?1.09f:1.f);
        auto widthAt=[&](const TrailPoint& t){float life=clamp(1-(g.time-t.time)/t.life,0,1);return unit*(1.8f+12.f*clamp(t.speed/(g.shortSide()*1.8f),0,1)+(g.combo>=ComboRed?2.2f:g.combo>=ComboGold?1.1f:0.f))*std::sqrt(life);};
        auto limited=[](V v,float limit){float n=len2(v);return n>limit*limit?v*(limit/std::sqrt(n)):v;};
        for(size_t start=0;start<g.trail.size();){
            size_t end=start+1;while(end<g.trail.size()&&!g.trail[end].start)++end;
            if(end-start<2){start=end;continue;}
            size_t first=count;
            samples[count++]={g.trail[start].pos,{},.12f};
            float wa=widthAt(g.trail[start]);
            for(size_t i=start;i+1<end;i++){
                const auto& a=g.trail[i];const auto& b=g.trail[i+1];V d=b.pos-a.pos;
                float distance=len(d),wb=widthAt(b);
                if(distance<.03f){wa=wb;continue;}
                V before=g.trail[i>start?i-1:i].pos,after=g.trail[i+2<end?i+2:i+1].pos;
                V m0=limited((b.pos-before)*.5f,distance),m1=limited((after-a.pos)*.5f,distance);
                // Preserve a cusp instead of forcing an S-shaped overshoot at a 180-degree reversal.
                if(dot(m0,d)<0)m0=d*.35f;if(dot(m1,d)<0)m1=d*.35f;
                int steps=distance<7.f?1:distance<25.f?2:distance<75.f?3:4;
                for(int j=1;j<=steps;j++){
                    float t=float(j)/steps,t2=t*t,t3=t2*t;
                    V p=a.pos*(2*t3-3*t2+1)+m0*(t3-2*t2+t)+b.pos*(-2*t3+3*t2)+m1*(t3-t2);
                    float w=wa+(wb-wa)*t;
                    if(i==start)w*=std::min(1.f,t*2);
                    
                    samples[count++]={p,{},w};
                }
                wa=wb;
            }
            if(count-first<2){count=first;start=end;continue;}
            // A tapered anime blade is pointy over distance, not just in the last input sample.
            float head=0,tail=0;for(size_t i=count;i>first;--i){size_t k=i-1;if(k+1<count)head+=len(samples[k+1].p-samples[k].p);samples[k].w*=clamp(head/(26*unit),.018f,1.f);}
            for(size_t k=first;k<count;k++){if(k>first)tail+=len(samples[k].p-samples[k-1].p);samples[k].w*=clamp(tail/(20*unit),.035f,1.f);}
            auto addSpan=[&](size_t a,size_t b,bool join){
                V n0=perp(norm(samples[a+1].p-samples[a].p))*samples[a].w;
                V n1=perp(norm(samples[b-1].p-samples[b-2].p))*samples[b-1].w;
                spans[spanCount++]={a,b,n0,n1,join};
            };
            size_t sub=first;
            for(size_t i=first+1;i+1<count;i++){
                V a=samples[i].p-samples[i-1].p,b=samples[i+1].p-samples[i].p;
                if(len2(a)<.0009f||len2(b)<.0009f)continue;
                if(dot(norm(a),norm(b))<.30f){addSpan(sub,i+1,true);sub=i;}
                else samples[i].n=perp(norm(a+b))*samples[i].w;
            }
            addSpan(sub,count,false);start=end;
        }
        if(!spanCount)return;
        // Three ink/cel layers; normals computed once, not five times per vertex.
        // Same winding for blade outlines and cusp joins, so overlaps never cancel.
        static constexpr float widths[]={1.55f,1.f,.23f};
        static constexpr float opacity[]={.16f,.80f,1.f};
        float fade=clamp(1-(g.time-g.trail.back().time)/g.trail.back().life,0,1);
        std::array<D2D1_POINT_2F,TrailCap*10> vertices;
        for(int layer=0;layer<3;layer++){
            ComPtr<ID2D1PathGeometry> geom;check(factory->CreatePathGeometry(&geom),"blade path");
            ComPtr<ID2D1GeometrySink> s;check(geom->Open(&s),"blade sink");s->SetFillMode(D2D1_FILL_MODE_WINDING);
            for(size_t k=0;k<spanCount;k++){
                auto r=spans[k];float scale=widths[layer];
                auto at=[&](size_t i,float side){
                    V n=i==r.first?r.beginN:i+1==r.end?r.endN:samples[i].n;
                    return point(samples[i].p+n*(side*scale));
                };
                s->BeginFigure(at(r.first,-1),D2D1_FIGURE_BEGIN_FILLED);
                UINT n=0;
                for(size_t i=r.first+1;i<r.end;i++)vertices[n++]=at(i,-1);
                for(size_t i=r.end;i>r.first;--i)vertices[n++]=at(i-1,1);
                s->AddLines(vertices.data(),n);s->EndFigure(D2D1_FIGURE_END_CLOSED);
                if(r.join){
                    V p=samples[r.end-1].p;float radius=samples[r.end-1].w*scale;
                    constexpr V ring[]={{1,0},{.7071f,.7071f},{0,1},{-.7071f,.7071f},{-1,0},{-.7071f,-.7071f},{0,-1},{.7071f,-.7071f}};
                    s->BeginFigure(point(p+ring[0]*radius),D2D1_FIGURE_BEGIN_FILLED);
                    for(int i=1;i<8;i++)vertices[i-1]=point(p+ring[i]*radius);s->AddLines(vertices.data(),7);
                    s->EndFigure(D2D1_FIGURE_END_CLOSED);
                }
            }
            check(s->Close(),"blade close");
            dc->FillGeometry(geom.Get(),ink(layer==2?palette.core:layer==1?palette.body:palette.halo,opacity[layer]*fade));
        }
    }
    ComPtr<ID2D1Bitmap1> makeParticleAtlas(){
        Pixels p;p.w=320;p.h=64;p.data.resize(size_t(p.w)*p.h*4);
        for(int tile=0;tile<5;tile++)for(int y=0;y<64;y++)for(int x=0;x<64;x++){
            float u=(x-31.5f)/31.5f,v=(y-31.5f)/31.5f,r=std::sqrt(u*u+v*v);
            float a=0,shade=1;
            if(tile==0){
                float body=clamp((1-u*u-v*v)*5,0,1);a=body*(.24f+.76f*clamp((u+1)*.5f,0,1));
                shade=.78f+.22f*std::exp(-v*v*10);
            }else if(tile==1){
                a=clamp((1-u*u-v*v)*8,0,1);
                shade=.57f+.30f*clamp(1-r,0,1)+.42f*std::exp(-((u+.28f)*(u+.28f)+(v+.32f)*(v+.32f))*14);
            }else if(tile==2){
                a=std::pow(clamp(1-r,0,1),1.7f)*(.74f+.26f*std::sin(x*.45f+y*.32f));
            }else if(tile==3){
                a=std::pow(clamp(1-r,0,1),2.2f);
            }else{
                float sx=std::abs(u),sy=std::abs(v);
                float star=std::max(std::pow(clamp(1-sx,0,1),1.8f)*std::exp(-sy*sy*240),std::pow(clamp(1-sy,0,1),1.8f)*std::exp(-sx*sx*240));
                a=clamp(star*.91f+std::pow(clamp(1-r,0,1),3)*.62f,0,1);
            }
            int i=(y*p.w+tile*64+x)*4;BYTE q=BYTE(clamp(shade,0,1)*a*255);
            p.data[i]=p.data[i+1]=p.data[i+2]=q;p.data[i+3]=BYTE(a*255);
        }
        return gpu(p);
    }
    void drawParticles(const Game& g){
        if(!spriteBatch||g.particles.empty())return;
        std::array<Sprite,360> sprites;UINT count=0;
        auto add=[&](int tile,D2D1_RECT_F dest,uint32_t c,float opacity,Mat m=Mat::Identity()){
            if(count>=sprites.size())return;
            sprites[count++]={dest,D2D1::RectU(UINT(tile*64),0,UINT((tile+1)*64),64),D2D1::ColorF(c,clamp(opacity,0,1)),m};
        };
        for(const auto& p:g.particles){
            if(!visible(p.pos,std::max(24.f,p.radius*3)))continue;
            float a=clamp(p.life/p.total,0,1),r=p.radius;
            if(p.type==Smoke){add(2,box(p.pos-V{r,r},r*2,r*2),0x514d5a,a*.72f);continue;}
            if(p.type==Seed){
                add(1,box(p.pos-V{r*.76f,r},r*1.52f,r*2),p.color,a,Mat::Rotation(p.angle*180/Pi,point(p.pos)));
                if(p.angle<1.2f){float s=r*3.3f;add(4,box(p.pos-V{s*.5f,s*.5f},s,s),0xffebd2,a*.84f);}
                continue;
            }
            if(p.type==Ember){float s=r*2.9f;add(3,box(p.pos-V{s*.5f,s*.5f},s,s),0xffbd51,a);continue;}
            bool liquid=p.type==Splash;
            float speed=len(p.vel),length=std::max(r*1.4f,std::min(liquid?36.f:15.f,speed*(liquid?.046f:.028f))),wide=std::max(1.4f,r*(liquid?1.60f:1.38f));
            V dir=speed>0?p.vel*(1/speed):V{1,0};
            Mat m(dir.x,dir.y,-dir.y,dir.x,p.pos.x-p.pos.x*dir.x+p.pos.y*dir.y,p.pos.y-p.pos.x*dir.y-p.pos.y*dir.x);
            add(0,box(p.pos-V{length,wide*.5f},length+wide*.7f,wide),p.color,a,m);
            if(liquid)add(0,box(p.pos-V{length*.47f,wide*.15f},length*.60f,wide*.30f),0xffe3e1,a*.72f,m);
        }
        submitSprites(particleAtlas.Get(),sprites.data(),count);
    }
    void drawEchoes(const Game& g){
        if(!motionAllowed)return;
        std::array<Sprite,StrikeCap*2> sprites;UINT count=0;
        auto palette=stylePalette(g.rank());
        for(const auto& s:g.strikes){
            if(!s.echo||g.time>=s.echoEnd||hero(s.kind))continue;
            float age=g.time-s.time,phase=s.releaseAt?g.time-s.releaseAt:-1;
            float flash=phase>=0?clamp(1-phase/ReleaseFlash,0,1):0;
            float fade=s.releaseAt&&phase>=0?flash:clamp((s.echoEnd-g.time)/.14f,0,1);
            float length=s.size*(1.40f+.55f*flash),height=s.size*(.08f+.12f*flash);
            float opacity=fade*(phase>=0?.95f:.47f+.16f*clamp(1-age/.16f,0,1));
            V d{std::cos(s.angle),std::sin(s.angle)};Mat m(d.x,d.y,-d.y,d.x,s.pos.x-s.pos.x*d.x+s.pos.y*d.y,s.pos.y-s.pos.x*d.y-s.pos.y*d.x);
            if(spriteBatch){
                sprites[count++]={box(s.pos-V{length*.5f,height*.5f},length,height),D2D1::RectU(0,112,256,144),D2D1::ColorF(palette.body,opacity),m};
                if(flash>0)sprites[count++]={box(s.pos-V{length*.5f,height*.12f},length,height*.24f),D2D1::RectU(0,112,256,144),D2D1::ColorF(0xffffff,flash*.95f),m};
            }else line(s.pos-d*length*.5f,s.pos+d*length*.5f,palette.body,2+flash*4,opacity);
        }
        if(spriteBatch)submitSprites(markAtlas.Get(),sprites.data(),count);
    }
    void drawEffects(const Game& g){
        dc->SetTransform(world());drawTrail(g);
        // Fast alchemy keeps its separate violet motion cue.
        if(motionAllowed&&g.worldRate()>1.02f){
            float alpha=clamp((g.worldRate()-1)*.9f,0,.55f);
            for(int i=0;i<6;i++){
                float x=g.width*(.09f+.164f*i),l=g.shortSide()*.055f;
                float y=14.f+4.f*std::sin(g.time*3+i);
                line({x,y},{x+l,y+2},0xc789fa,1.5f,alpha);
                line({g.width-x,g.height-y},{g.width-x-l,g.height-y-2},0xc789fa,1.5f,alpha);
            }
        }
        float awakening=g.time-g.blueAt;
        if(motionAllowed&&g.rank()==3&&awakening>=0&&awakening<.21f){
            float t=awakening<.130f?awakening:awakening-.130f;
            float life=clamp(1-t/.075f,0,1),unit=clamp(g.shortSide()/900,.8f,1.45f);
            if(life>0){V d=g.blueDir,n=perp(d),p{clamp(g.bluePos.x,24.f,g.width-24.f),clamp(g.bluePos.y,24.f,g.height-24.f)};
                float l=(awakening<.13f?74.f:116.f)*unit*(1+.28f*(1-life));
                V outer[]={p-d*l,p-n*(8*unit*life),p+d*l,p+n*(8*unit*life)};
                auto blade=poly(outer,4);dc->FillGeometry(blade.Get(),ink(0x58bfff,life*.82f));
                V core[]={p-d*l,p-n*(2.4f*unit*life),p+d*l,p+n*(2.4f*unit*life)};
                auto bright=poly(core,4);dc->FillGeometry(bright.Get(),ink(0xffffff,life*.95f));
                if(awakening>=.13f)for(float side:{-1.f,1.f})line(p-d*l*.55f+n*side*12*unit,p+d*l*.83f+n*side*20*unit,0x7bd8ff,2*unit,life*.80f);
            }
        }
        dc->SetTransform(actorsWorld);
        for(const auto& hit:g.strikes){
            if(hit.kind!=Pom&&hit.kind!=Durian&&hit.kind!=Coconut)continue;
            int frame=int((g.time-hit.time)*30);if(frame<0||frame>=32)continue;
            int base=hit.kind==Pom?0:hit.kind==Durian?32:64;
            float size=hit.size*(hit.kind==Pom?2.5f:1.8f);
            paddedCell(heroFx.Get(),base+frame,8,96,box(hit.pos-V{size*.5f,size*.5f},size,size),hit.kind==Pom?.42f:.90f);
            float age=g.time-hit.time;
            if(motionAllowed&&hit.kind==Pom&&age<.26f){
                float u=clamp(age/.26f,0,1),fall=(1-u)*(1-u);
                for(int i=0;i<9;i++){
                    float theta=i*2*Pi/9+hit.seed%100*.021f;V d{std::cos(theta),std::sin(theta)},n=perp(d);
                    float bend=(i%2?1.f:-1.f)*(.12f+.16f*u);
                    V p=hit.pos+d*hit.size*(.19f+u*.64f);float l=hit.size*(.16f+.22f*u),w=hit.size*.082f*fall;
                    V q=p+d*l*.55f+n*l*bend*.45f,end=p+d*l+n*l*bend;
                    // Rounded, curved liquid ribbons, with a smaller wet highlight.
                    uint32_t c=i%2?0xef4475:0xc71953;
                    line(p,q,c,std::max(1.f,w),fall*.90f);
                    line(q,end,c,std::max(1.f,w*.55f),fall*.86f);
                    line(mix(p,q,.25f)-n*w*.15f,q-n*w*.12f,0xffb7c9,std::max(1.f,w*.17f),fall*.78f);
                    ellipse(end,std::max(1.f,w*.29f),std::max(1.f,w*.29f),0xff9fb8,fall*.82f);
                }
            }
            if(motionAllowed&&hit.kind==Coconut&&age<.32f){
                float u=clamp(age/.32f,0,1),radius=hit.size*.32f+g.width*.55f*u;
                dc->DrawEllipse(D2D1::Ellipse(point(hit.pos),radius,radius),ink(0xffe7a0,(1-u)*(1-u)*.62f),2.2f+4.f*(1-u));
            }
        }
        if(spriteBatch)drawParticles(g);else for(const auto& p:g.particles){
            float a=clamp(p.life/p.total,0,1);
            if(p.type==Smoke){bitmap(smoke.Get(),box(p.pos-V{p.radius,p.radius},p.radius*2,p.radius*2),a*.72f);continue;}
            if(p.type==Seed){ellipse(p.pos,p.radius*.70f,p.radius,p.color,a);ellipse(p.pos+V{-p.radius*.2f,-p.radius*.3f},p.radius*.23f,p.radius*.25f,0xffe7d5,a*.9f);if(p.angle<1.2f){float s=p.radius*3.2f;bitmap(glint.Get(),box(p.pos-V{s*.5f,s*.5f},s,s),a*.72f);}continue;}
            if(p.type==Ember){ellipse(p.pos,p.radius,p.radius,0xffca63,a);continue;}
            bool liquid=p.type==Splash;V v=norm(p.vel);float l=std::min(liquid?35.f:14.f,len(p.vel)*(liquid?.046f:.026f));
            line(p.pos-v*l,p.pos,p.color,std::max(1.2f,p.radius*(liquid?1.4f:1.10f)),a);
            if(liquid)line(p.pos-v*l*.45f,p.pos,0xffe3e1,std::max(.8f,p.radius*.30f),a*.72f);
        }
        drawEchoes(g);
        for(const auto& s:g.strikes){
            float age=g.time-s.time;
            if(s.kind!=Bomb){if(!hero(s.kind)){
                V dir{std::cos(s.angle),std::sin(s.angle)};
                drawSlash(s.pos,s.size*(s.accent?1.30f:1.15f),dir,age);
                if(s.perfect&&age<.065f){
                    float a=1-age/.065f;V n=perp(dir);auto color=stylePalette(g.rank()).body;
                    float length=s.size*(.48f+age*3.4f);
                    V pts[]={s.pos-dir*length,s.pos-n*s.size*.032f,s.pos+dir*length,s.pos+n*s.size*.032f};
                    auto blade=poly(pts,4);dc->FillGeometry(blade.Get(),ink(0xffffff,a*.88f));
                    for(int i=0;i<4;i++){float side=i%2?1.f:-1.f;V start=s.pos+n*(side*s.size*(.07f+.042f*(i/2)))+dir*(i<2?-.24f:.16f)*s.size;
                        line(start,start+dir*(s.size*(.19f+age*1.6f))+n*(side*s.size*.045f),color,1.6f,a*.85f);}
                }
                if(s.accent&&age<.075f){float a=1-age/.075f;auto color=stylePalette(g.rank()).body;V n=perp(dir);
                    for(float sign:{-1.f,1.f})line(s.pos+n*(sign*s.size*.15f)-dir*(s.size*.22f),s.pos+n*(sign*s.size*.28f)+dir*(s.size*.58f),color,2.f,a*.75f);}
            }continue;}
            float life=clamp(1-age/.35f,0,1);if(life<=0)continue;
            constexpr uint32_t c=0xffa744;
            float sparkle=s.size*.22f*(1+age*.9f);if(age<.19f)bitmap(glint.Get(),box(s.pos-V{sparkle*.5f,sparkle*.5f},sparkle,sparkle),clamp(1-age/.19f,0,1));
            float r=s.size*(.14f+age*2.4f);dc->DrawEllipse(D2D1::Ellipse(point(s.pos),r,r),ink(c,life*.75f),4+life*3);bitmap(ember.Get(),box(s.pos-V{r,r},r*2,r*2),life*.55f);
            for(int i=0;i<16;i++){float a=(s.seed%360)*Pi/180+i*2.39996f;V v{std::cos(a),std::sin(a)},p=s.pos+v*(s.size*(.06f+age*.8f));line(p,p+v*(s.size*.055f*life+2),i%3==0?0xfff5d8:c,2.5f,life);}
        }

    }
    ComPtr<IDWriteTextLayout> layout(const std::wstring& s,IDWriteTextFormat* f){
        ComPtr<IDWriteTextLayout> out;check(write->CreateTextLayout(s.c_str(),UINT(s.size()),f,1000,100,&out),"text layout");return out;
    }
    void drawScore(const Game& g){
        if(oldScore!=g.displayScore()){oldScore=g.displayScore();scoreText=layout(std::to_wstring(oldScore),scoreFormat.Get());scoreText->GetMetrics(&scoreMetrics);}
        const auto& m=scoreMetrics;int rank=g.rank();bool doubleInk=rank>=2;const auto palette=stylePalette(rank);
        float age=g.time-g.lastScore,pulse=motionAllowed&&age>=0&&age<.24f?std::min(.42f,.10f+g.gain*.004f)*std::sin(Pi*age/.24f):0;
        float lossAge=g.time-g.breakAt;
        float dip=motionAllowed&&lossAge>=0&&lossAge<.28f?.075f*std::sin(Pi*lossAge/.28f):0;
        float base=clamp(g.shortSide()/900,.78f,1.45f),scale=base*(1+pulse-dip);
        float total=m.height;
        // Stable hit target includes the maximum score pulse, not a per-frame moving box.
        float halfW=std::min(g.width*.5f,std::max(32.f,m.width*base*.71f+23));
        float halfH=std::min(g.height*.5f,std::max(27.f,total*base*.71f+13));
        // Reserve a little room for the widest legal jackpot increment at the left edge.
        float minX=std::min(g.width*.5f,std::max(halfW,118.f-m.width*base*.5f));
        DWRITE_OVERHANG_METRICS sm{};scoreText->GetOverhangMetrics(&sm);
        // Anchor the default to the visible upper ink edge, not a percentage of the screen.
        float inkTop=std::max(0.f,total*.5f+sm.top+4.9f);
        float minY=std::min(g.height*.5f,std::max(halfH,42.f+(inkTop+1.3f)*base*1.42f));
        float margin=clamp(g.shortSide()*75.f/1440.f,50.f,90.f);
        float requestedY=hudPosition.y<0?margin+inkTop*base:g.height*hudPosition.y;
        V anchor{clamp(g.width*hudPosition.x,minX,g.width-halfW),clamp(requestedY,minY,g.height-halfH)};
        hudBounds={LONG(std::floor(anchor.x-halfW)),LONG(std::floor(anchor.y-halfH)),LONG(std::ceil(anchor.x+halfW)),LONG(std::ceil(anchor.y+halfH))};
        dc->SetTransform(Mat::Scale(scale,scale,point(anchor))*world());
        V p={anchor.x-m.width*.5f,anchor.y-total*.5f};
        // DMC-inspired double impression, kept legible over a bright or dark desktop.
        float echo=motionAllowed?1.f+3.f*pulse:1.f;
        V shadow=p+V{3.4f+echo,-2.5f-echo};
        if(doubleInk){
            for(V d:{V{-1.4f,0},V{1.4f,0},V{0,-1.4f},V{0,1.4f}})
                dc->DrawTextLayout(point(shadow+d),scoreText.Get(),ink(palette.halo,.83f));
            dc->DrawTextLayout(point(shadow),scoreText.Get(),ink(0x181622,.75f));
        }
        for(V d:{V{-1.5f,0},V{1.5f,0},V{0,-1.5f},V{0,1.5f}})
            dc->DrawTextLayout(point(p+d),scoreText.Get(),ink(0x211928,.88f));
        if(doubleInk)dc->DrawTextLayout(point(p+V{1.2f,1.8f}),scoreText.Get(),ink(palette.halo,.85f));
        dc->DrawTextLayout(point(p),scoreText.Get(),ink(palette.number,.97f));
        if(rank>=2){
            float y=anchor.y+total*.42f,x=anchor.x+m.width*.5f;
            V slashes[]={ {x-m.width*.39f,y},{x-5,y-2.1f},{x+4,y-2.1f},{x-4,y} };
            auto mark=poly(slashes,4);dc->FillGeometry(mark.Get(),ink(palette.body,.90f));
        }
        dc->SetTransform(world());
        float tickAge=g.time-g.lastJackpotTick;
        if(g.jackpotDelta>0&&tickAge>=0&&tickAge<.22f){
            if(oldBonus!=g.jackpotDelta){oldBonus=g.jackpotDelta;bonusText=layout(L"+"+std::to_wstring(oldBonus),bonusFormat.Get());}
            DWRITE_TEXT_METRICS bm{};bonusText->GetMetrics(&bm);
            float opacity=clamp((.22f-tickAge)/.10f,0,1);
            float pop=motionAllowed?1+.20f*std::sin(Pi*clamp(tickAge/.09f,0,1)):1;
            DWRITE_OVERHANG_METRICS bo{};bonusText->GetOverhangMetrics(&bo);
            // Align the actual ink edge, including the main score's animated offset outline.
            V edge=doubleInk?shadow:p;
            float outline=doubleInk?1.4f:1.5f;
            float mainRight=anchor.x+(edge.x+m.layoutWidth+sm.right+outline-anchor.x)*scale;
            float mainTop=anchor.y+(edge.y-sm.top-outline-anchor.y)*scale;
            float bonusRight=bm.layoutWidth+bo.right+1.f,bonusBottom=bm.layoutHeight+bo.bottom+2.f;
            float inkWidth=bonusRight+bo.left;
            float right=mainRight;
            // Only an unusually narrow work area can defeat the score's reserved inset.
            if(right<inkWidth*pop+1.f)right=inkWidth*pop+1.f;
            float bottom=std::max((bonusBottom+bo.top)*pop+1.f,mainTop-5.f-(motionAllowed?tickAge*42.f:0.f));
            V q{right-bonusRight,bottom-bonusBottom};
            dc->SetTransform(Mat::Scale(pop,pop,point({right,bottom}))*world());
            dc->DrawTextLayout(point(q+V{1,2}),bonusText.Get(),ink(0x4b1535,opacity));
            dc->DrawTextLayout(point(q),bonusText.Get(),ink(0xffdf80,opacity));dc->SetTransform(world());
        }
    }
    // Pixel faults are generated in physical screen coordinates: dark stuck columns,
    // adjacent RGB subpixels, thin highlights and wider translucent fault bands.
    void faultColumns(std::vector<DamageVisual::Stripe>& out,std::mt19937& r,float x,float y,float w,float h,bool severe){
        auto rnd=[&](float a,float b){return a+(b-a)*std::generate_canonical<float,24>(r);};
        if(h<1||w<1)return;
        static constexpr uint32_t palette[]={0xf33d92,0x4eea97,0x626cfb,0xa787e9,0xe5edbb,0x1b1329,0xb2d2eb};
        int count=severe?30+r()%42:7+r()%15;
        if(severe||r()%3==0)out.push_back({std::floor(x-w*.48f),y,h,std::max(1.f,w*rnd(.16f,.70f)),palette[r()%7],rnd(.12f,.35f)});
        for(int i=0;i<count;i++){
            float px=std::floor(x+rnd(-w*.5f,w*.5f));
            float a=rnd(.25f,.87f),lineW=(r()%10==0)?float(2+r()%3):1.f;
            if(r()%5==0){out.push_back({px,y,h,lineW+1,0x100c1b,rnd(.38f,.78f)});continue;}
            out.push_back({px,y,h,lineW,palette[r()%7],a});
            if(r()%5==0)out.push_back({px+lineW,y,h,1.f,palette[r()%5],a*.44f});
        }
    }
    void prepareDamage(const Game& g){
        if(damage.size()==g.impacts.size()&&(damage.empty()||damage.back().seed==g.impacts.back().seed)&&(!damage.size()||damageCommands||g.over())&&damageOrigin.x==origin.x&&damageOrigin.y==origin.y&&damageW==width&&damageH==height)return;
        damage.clear();damageCommands.Reset();overCached=false;lcd.Reset();endLines.clear();damageOrigin=origin;damageW=width;damageH=height;
        for(const auto& hit:g.impacts){
            std::mt19937 r(hit.seed);auto rnd=[&](float a,float b){return a+(b-a)*std::generate_canonical<float,24>(r);};
            DamageVisual d;d.seed=hit.seed;d.variant=r()%6;d.pos=hit.pos;d.size=g.shortSide()*rnd(.49f,.74f)*(1+.14f*(hit.strength-1));d.angle=rnd(-52,52);d.mirror=r()%2?1.f:-1.f;
            int groups=1+r()%3;
            for(int group=0;group<groups;group++){
                float center=d.pos.x+rnd(-d.size*.14f,d.size*.14f);bool down=r()%3!=0;
                float y=down?clamp(d.pos.y+rnd(-d.size*.055f,d.size*.055f),0,g.height):0;
                float bottom=down?g.height:clamp(d.pos.y+rnd(-d.size*.055f,d.size*.055f),0,g.height);
                faultColumns(d.lines,r,center,y,rnd(12,45)*hit.strength,std::max(0.f,bottom-y),false);
            }
            damage.push_back(std::move(d));
        }
        if(damage.empty()||g.over())return;
        // Damage is immutable between impacts. Record it once rather than submitting all
        // crack transforms and hundreds of column rectangles every frame.
        ComPtr<ID2D1Image> old;dc->GetTarget(&old);check(dc->CreateCommandList(&damageCommands),"damage command list");
        dc->SetTarget(damageCommands.Get());dc->BeginDraw();
        for(const auto& d:damage){
            dc->SetTransform(world());for(const auto& l:d.lines)rect({l.x,l.y},l.w,l.h,l.color,l.alpha);
            dc->SetTransform(Mat::Scale(d.mirror,1,point(d.pos))*Mat::Rotation(d.angle,point(d.pos))*world());
            bitmap(crackTex[d.variant].Get(),box(d.pos-V{d.size*.5f,d.size*.5f},d.size,d.size));
        }
        dc->SetTransform(Mat::Identity());check(dc->EndDraw(),"record damage");check(damageCommands->Close(),"seal damage");dc->SetTarget(old.Get());
    }
    void drawDamage(){
        if(damageCommands){dc->SetTransform(Mat::Identity());dc->DrawImage(damageCommands.Get());}
    }
    void drawOver(const Game& g,float age){
        uint32_t seedValue=g.impacts.empty()?1703:g.impacts.back().seed;
        if(!overCached||endSeed!=seedValue){
            endSeed=seedValue;overIndex=int(seedValue%4);lcd=gpu(decode(wic.Get(),210+overIndex));overCached=true;endLines.clear();
            std::mt19937 r(seedValue^0x438771u);
            // Seeded partial blackout/gray panels and dense clusters. Only vertical
            // faults are synthesized; the owner glass and LCD bleed remain artwork.
            int groups=5+r()%6;for(int i=0;i<groups;i++){
                float cx=float(r()%width),band=float(width)*(.025f+float(r()%100)*.0013f);
                float y=r()%3==0?0:float(r()%height)*.42f;
                faultColumns(endLines,r,cx,y,band,float(height)-y,true);
            }
        }
        dc->SetTransform(Mat::Identity());
        dc->Clear(D2D1::ColorF(0x171821,1.f));
        // Large dim panel blocks give the fractured image a real LCD substrate.
        float w=float(width),h=float(height);
        float split=w*(.28f+float(seedValue%47)/100);
        rect({0,0},split,h,(seedValue&4)?0x101015:0x424653,.82f);
        rect({split,0},w-split,h,(seedValue&4)?0x3b4150:0x08090d,.83f);
        for(auto& l:endLines)rect({l.x,l.y},l.w,l.h,l.color,l.alpha);
        float flipX=(seedValue&8)?-1.f:1.f,flipY=(seedValue&16)?-1.f:1.f;
        dc->SetTransform(Mat::Scale(flipX,flipY,D2D1::Point2F(w*.5f,h*.5f)));bitmap(lcd.Get(),box({},w,h));dc->SetTransform(Mat::Identity());
        if(age<.28f){float a=.42f*std::pow(1-clamp(age/.28f,0,1),2);rect({},w,h,0xffe9d1,a);if(!g.impacts.empty()){auto hit=g.impacts.back();float size=g.shortSide()*(hit.strength>=3?1.15f:.70f);V p=hit.pos+origin;bitmap(crackTex[hit.seed%6].Get(),box(p-V{size*.5f,size*.5f},size,size),1);}}
    }
    void drawWatermark(V area){
        float right=origin.x+area.x-44.f,top=origin.y+area.y-100.f;
        float x=std::max(8.f,right-std::max(waterTitleMetrics.width,waterSubMetrics.width));
        dc->SetTransform(Mat::Identity());
        dc->DrawTextLayout(D2D1::Point2F(x,top),waterTitle.Get(),ink(0xe2e2e5,.58f));
        dc->DrawTextLayout(D2D1::Point2F(x,top+29.f),waterSub.Get(),ink(0xe2e2e5,.52f));
    }
    Camera scene(const Game& g,float endAge,bool showScore=true){
        dc->Clear(D2D1::ColorF(0.f,0.f,0.f,0.f));dc->SetTransform(Mat::Identity());
        if(g.over()){drawOver(g,endAge);drawWatermark({g.width,g.height});return g.camera(false);}
        auto c=camera(g);actorsWorld=Mat::Scale(c.scale,c.scale,point(c.pivot))*Mat::Translation(c.offset.x,c.offset.y)*world();
        drawDamage();bool payout=g.jackpotPending||g.time-g.lastJackpotTick<.22f;
        drawSpeedLines(g);drawMarks(g);if(showScore&&!payout)drawScore(g);drawFruits(g);drawPieces(g);drawEffects(g);if(showScore&&payout)drawScore(g);
        dc->SetTransform(Mat::Identity());drawWatermark({g.width,g.height});return c;
    }
public:
    V hudPosition{.5f,HudDefaultY};
    RECT scoreArea()const{return hudBounds;}
    Camera lastSubmittedCamera()const{return submittedCamera;}
    Camera camera(const Game& g)const{return g.camera(motionAllowed!=FALSE);}
    ComPtr<IWICImagingFactory> wic;ComPtr<ID2D1DeviceContext> dc;
    Masks masks;UINT width,height;HANDLE latency=nullptr;std::wstring adapterName;
    Renderer(HWND hwnd,UINT w,UINT h,V workOrigin):origin(workOrigin),width(w),height(h){
        check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)),"WIC");
        auto atlasPixels=decode(wic.Get(),201);cell=atlasPixels.w/3;
        auto coconutPixels=decode(wic.Get(),204),durianPixels=decode(wic.Get(),203),bananaPixels=decode(wic.Get(),207),potionPixels=decode(wic.Get(),208),eggplantPixels=decode(wic.Get(),209);masks=getMasks(atlasPixels,coconutPixels,durianPixels,bananaPixels,potionPixels,eggplantPixels);SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&motionAllowed,0);
        D3D_FEATURE_LEVEL level;check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&d3d,&level,nullptr),"D3D11 hardware device");
        check(d3d.As(&dxgi),"DXGI device");ComPtr<IDXGIAdapter> adapter;check(dxgi->GetAdapter(&adapter),"GPU adapter");DXGI_ADAPTER_DESC desc={};adapter->GetDesc(&desc);adapterName=desc.Description;
        ComPtr<IDXGIFactory2> dxFactory;check(adapter->GetParent(IID_PPV_ARGS(&dxFactory)),"DXGI factory");
        DXGI_SWAP_CHAIN_DESC1 sd={};sd.Width=w;sd.Height=h;sd.Format=DXGI_FORMAT_B8G8R8A8_UNORM;sd.SampleDesc.Count=1;sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sd.BufferCount=2;sd.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;sd.Scaling=DXGI_SCALING_STRETCH;sd.AlphaMode=DXGI_ALPHA_MODE_PREMULTIPLIED;sd.Flags=DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
        check(dxFactory->CreateSwapChainForComposition(d3d.Get(),&sd,nullptr,&chain),"composition swap chain");check(chain.As(&chain2),"latency chain");check(chain2->SetMaximumFrameLatency(1),"frame queue limit");latency=chain2->GetFrameLatencyWaitableObject();if(!latency)throw std::runtime_error("Frame wait handle");
        check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()),"D2D factory");check(factory->CreateDevice(dxgi.Get(),&device),"D2D device");check(device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,&dc),"D2D context");
        ComPtr<IDXGISurface> surface;check(chain->GetBuffer(0,IID_PPV_ARGS(&surface)),"swap buffer");
        auto props=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET|D2D1_BITMAP_OPTIONS_CANNOT_DRAW,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        check(dc->CreateBitmapFromDxgiSurface(surface.Get(),&props,&back),"swap target");dc->SetTarget(back.Get());check(dc->CreateSolidColorBrush(D2D1::ColorF(0xffffff),&brush),"brush");
        D2D1_STROKE_STYLE_PROPERTIES stroke=D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND);check(factory->CreateStrokeStyle(stroke,nullptr,0,&rounded),"round pen");
        atlas=gpu(atlasPixels);pomFaces=gpu(decode(wic.Get(),202));durianArt=gpu(durianPixels);coconutArt=gpu(coconutPixels);bananaArt=gpu(bananaPixels);potionArt=gpu(potionPixels);eggplantArt=gpu(eggplantPixels);eggplantPixels.data.clear();eggplantPixels.data.shrink_to_fit();bananaPixels.data.clear();potionPixels.data.clear();heroFx=gpu(decode(wic.Get(),206));durianPixels.data.clear();durianPixels.data.shrink_to_fit();coconutPixels.data.clear();coconutPixels.data.shrink_to_fit();atlasPixels.data.clear();atlasPixels.data.shrink_to_fit();for(int i=0;i<KindCount;i++)if(i!=Bomb)skins[i]=trace(masks[i]);for(int i=0;i<6;i++){armorSkins[i]=trace(masks.durianParts[i+1]);crackTex[i]=gpu(decode(wic.Get(),220+i));}
        smoke=radial(0x514d5a,true);ember=radial(0xffb53c,false);glint=makeGlint();if(SUCCEEDED(dc.As(&batchDC))&&SUCCEEDED(batchDC->CreateSpriteBatch(&spriteBatch))){particleAtlas=makeParticleAtlas();markAtlas=makeMarkAtlas();}if(motionAllowed)makeSpeedCels();pod=bake(160,[&]{podArt({50,50},14,25);});
        check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(write.GetAddressOf())),"DirectWrite");
        check(write->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_BLACK,DWRITE_FONT_STYLE_ITALIC,DWRITE_FONT_STRETCH_NORMAL,62,L"vi-VN",&scoreFormat),"score font");
        check(write->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_BOLD,DWRITE_FONT_STYLE_ITALIC,DWRITE_FONT_STRETCH_NORMAL,30,L"vi-VN",&bonusFormat),"bonus font");
        check(write->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_LIGHT,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,24,L"en-US",&waterTitleFormat),"parody title font");
        check(write->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_LIGHT,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,19,L"en-US",&waterSubFormat),"parody subtitle font");
        waterTitle=layout(L"Activate... Just Kidding",waterTitleFormat.Get());
        waterSub=layout(L"From Linh Lan Bang with Love",waterSubFormat.Get());
        waterTitle->GetMetrics(&waterTitleMetrics);waterSub->GetMetrics(&waterSubMetrics);
        check(DCompositionCreateDevice(dxgi.Get(),IID_PPV_ARGS(&comp)),"DComp");check(comp->CreateTargetForHwnd(hwnd,TRUE,&target),"DComp target");check(comp->CreateVisual(&visual),"DComp visual");check(visual->SetContent(chain.Get()),"visual content");check(target->SetRoot(visual.Get()),"visual root");check(comp->Commit(),"DComp commit");
    }
    ~Renderer(){if(latency)CloseHandle(latency);}
    void trim(){halves.clear();lcd.Reset();damageCommands.Reset();overCached=false;ComPtr<IDXGIDevice3> d;if(SUCCEEDED(dxgi.As(&d)))d->Trim();}
    void render(const Game& g,float endAge=0,bool showScore=true){
        prepareDamage(g);if(!g.over())prepareHalves(g);
        dc->SetTarget(back.Get());dc->BeginDraw();auto rendered=scene(g,endAge,showScore);check(dc->EndDraw(),"render");check(chain->Present(1,0),"present");submittedCamera=rendered;
    }
    HRESULT statistics(DXGI_FRAME_STATISTICS* s){return chain->GetFrameStatistics(s);}
    void clearFrame(){dc->SetTarget(back.Get());dc->BeginDraw();dc->Clear(D2D1::ColorF(0.f,0.f,0.f,0.f));check(dc->EndDraw(),"clear frame");check(chain->Present(1,0),"clear present");}
    // Synthetic game-only readback, used by qualification. Never captures other apps.
    Pixels picture(const Game& g,UINT w,UINT h,float endAge=0,bool useBatch=true,bool showScore=true){
        ComPtr<ID2D1SpriteBatch> saved;if(!useBatch)saved=std::move(spriteBatch);
        UINT oldW=width,oldH=height;V oldOrigin=origin;origin={};width=w;height=h;prepareDamage(g);if(!g.over())prepareHalves(g);
        auto rt=blank(w,h);dc->SetTarget(rt.Get());dc->BeginDraw();scene(g,endAge,showScore);check(dc->EndDraw(),"picture");
        dc->SetTarget(back.Get());auto staging=blank(w,h,D2D1_BITMAP_OPTIONS_CPU_READ|D2D1_BITMAP_OPTIONS_CANNOT_DRAW);
        check(staging->CopyFromBitmap(nullptr,rt.Get(),nullptr),"picture copy");D2D1_MAPPED_RECT map={};check(staging->Map(D2D1_MAP_OPTIONS_READ,&map),"picture map");
        Pixels p;p.w=w;p.h=h;p.data.resize(size_t(w)*h*4);for(UINT y=0;y<h;y++)memcpy(p.data.data()+size_t(y)*w*4,map.bits+size_t(y)*map.pitch,w*4);check(staging->Unmap(),"picture unmap");width=oldW;height=oldH;origin=oldOrigin;if(!useBatch)spriteBatch=std::move(saved);return p;
    }
    void save(const Pixels& p,const wchar_t* path){
        ComPtr<IWICBitmap> bm;check(wic->CreateBitmapFromMemory(p.w,p.h,GUID_WICPixelFormat32bppPBGRA,p.w*4,UINT(p.data.size()),const_cast<BYTE*>(p.data.data()),&bm),"picture bitmap");
        ComPtr<IWICFormatConverter> converter;check(wic->CreateFormatConverter(&converter),"picture convert");
        check(converter->Initialize(bm.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom),"straight alpha");
        ComPtr<IWICStream> stream;check(wic->CreateStream(&stream),"picture stream");check(stream->InitializeFromFilename(path,GENERIC_WRITE),"picture file");
        ComPtr<IWICBitmapEncoder> encoder;check(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder),"PNG encoder");check(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache),"PNG init");
        ComPtr<IWICBitmapFrameEncode> frame;check(encoder->CreateNewFrame(&frame,nullptr),"PNG frame");check(frame->Initialize(nullptr),"PNG frame init");check(frame->SetSize(p.w,p.h),"PNG size");WICPixelFormatGUID fmt=GUID_WICPixelFormat32bppBGRA;check(frame->SetPixelFormat(&fmt),"PNG format");check(frame->WriteSource(converter.Get(),nullptr),"PNG data");check(frame->Commit(),"PNG frame commit");check(encoder->Commit(),"PNG commit");
    }
};
}
