// Renders through the same device, mesh, materials and alpha path as the pet.
#include "renderer.h"
#include "motion.h"
#include "model.h"
#include "octopus.h"
#include "bean_motion.h"
#include "bounce.h"
#include <windows.h>
#include "focus.h"
#include <objidl.h>
#include <gdiplus.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <cmath>
#include <string>
using namespace prune;
using Microsoft::WRL::ComPtr;
static void check(HRESULT hr) {
    if (FAILED(hr)) throw std::runtime_error("PNG encoder failure");
}
struct Canvas {
    int w,h;
    std::vector<uint32_t> data;
    Canvas(int width,int height):w(width),h(height),data(w*h) {}
    void blit(const Frame& src,int cx,int cy,uint32_t background=0,int minY=0,int endY=0) {
        for (int y=0;y<src.height;y++) for(int x=0;x<src.width;x++) {
            int px=cx+x-src.cx,py=cy+y-src.cy;
            if (px<0||py<minY||px>=w||py>=(endY?endY:h)) continue;
            uint32_t c=src.pixels[y*src.width+x],alpha=c>>24;
            if (!alpha) continue;
            uint32_t rgb=(background?255u:alpha)<<24;
            for (int i=0;i<24;i+=8) {
                unsigned channel=(c>>i)&255;
                if (channel>alpha) throw std::runtime_error("Not premultiplied");
                if (background) channel+=(((background>>i)&255)*(255-alpha)+127)/255;
                else channel=(channel*255+alpha/2)/alpha;
                rgb|=channel<<i;
            }
            data[py*w+px]=rgb;
        }
    }
    void save(const wchar_t* path) {
        ComPtr<IWICImagingFactory> factory;
        check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
        ComPtr<IWICStream> stream;
        check(factory->CreateStream(&stream));
        check(stream->InitializeFromFilename(path,GENERIC_WRITE));
        ComPtr<IWICBitmapEncoder> encoder;
        check(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder));
        check(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
        ComPtr<IWICBitmapFrameEncode> frame;
        check(encoder->CreateNewFrame(&frame,nullptr));
        check(frame->Initialize(nullptr));
        check(frame->SetSize(w,h));
        WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;
        check(frame->SetPixelFormat(&format));
        check(frame->WritePixels(h,w*4,w*h*4,reinterpret_cast<BYTE*>(data.data())));
        check(frame->Commit()); check(encoder->Commit());
    }
};

void renderSample(Renderer& engine,Pose p,int size,int w,int h,const wchar_t* path,bool orb=false) {
    const auto& src=engine.render(p,size,orb);
    Canvas canvas(w,h);
    canvas.blit(src,w/2,h/2);
    canvas.save(path);
    int partial=0,solid=0;
    for (int y=0;y<src.height;y++) for(int x=0;x<src.width;x++) {
        int alpha=src.alpha(x,y);
        if (alpha==255) solid++;
        else if (alpha) partial++;
    }
    if (solid<size*size*.42||partial<.65*size) throw std::runtime_error("Silhouette or MSAA failure");
    std::wprintf(L"%ls  solid=%d  partial=%d\n",path,solid,partial);
}
void exportMesh() {
    FILE* file=std::fopen("build/rest.bin","wb");
    if (!file) throw std::runtime_error("Missing build directory");
    float header[]={tilt,offsetX,offsetY,plane[0],plane[1],plane[2],plane[3]};
    std::fwrite(header,sizeof header,1,file);
    Mesh eyes=makeEyes(); shapeEyes(eyes,Pose{});
    for (auto& mesh:{makeBody(),eyes,makeOrb()}) {
        uint32_t counts[]={uint32_t(mesh.vertices.size()),uint32_t(mesh.indices.size())};
        std::fwrite(counts,sizeof counts,1,file);
        std::fwrite(mesh.vertices.data(),sizeof(Vertex),counts[0],file);
        std::fwrite(mesh.indices.data(),2,counts[1],file);
    }
    std::fclose(file);
    auto m=makeOctopus();
    file=std::fopen("build/zy.bin","wb");
    if (!file) throw std::runtime_error("Cannot write zy mesh");
    uint32_t totals[]={uint32_t(m.vertices.size()),uint32_t(m.indices.size())};
    std::fwrite(totals,sizeof totals,1,file);
    std::fwrite(m.vertices.data(),sizeof(Vertex),totals[0],file);
    std::fwrite(m.indices.data(),2,totals[1],file);
    std::fclose(file);
}
int main(int argc,char** argv) try {
    check(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED));
    Renderer engine;
    bool warp=argc>1 && std::string(argv[1])=="--warp";
    engine.init(warp);
    std::wprintf(L"Adapter: %ls (%dx MSAA)\n",engine.adapter(),engine.samples());
    Pose p;
    if(warp) {
        renderSample(engine,p,218,199,226,L"verification/warp.png");
        return 0;
    }
    exportMesh();
    Gdiplus::GdiplusStartupInput init;
    ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok) throw std::runtime_error("GDI+ failed");
    {
        Dial dial{1,.48f,false,L"12:59"};
        auto pixels=drawFocus(804,120,dial,1.f,1);
        Frame panel{804,120,402,60,nullptr,pixels.data()};
        Canvas preview(804,120);
        preview.blit(panel,402,60);
        preview.save(L"verification/focus.png");
    }
    Renderer pal;
    pal.share(engine);
    Canvas friendView(544,416);
    friendView.blit(pal.octopus(p,360,0,0),272,208);
    friendView.save(L"verification/zy.png");
    Canvas views(1264,248);
    for(int k=0;k<4;k++) {
        Pose a;float angles[]={0,-1.57079633f,3.14159265f,-.78539816f};a.yaw=angles[k];
        views.blit(pal.octopus(a,208,0,0),158+k*316,124);
    }
    views.save(L"verification/bean/views.png");
    Canvas scale(590,272);
    for(int j=0;j<2;j++){
        uint32_t color=j?0xff2e2331:0xfff6f1ec;
        std::fill_n(scale.data.begin()+j*136*590,136*590,color);
        int i=0;
        for(int size:{32,48,64,96,120}) {
            int centers[]={34,103,195,315,480};
            scale.blit(pal.octopus(p,size,0,0),centers[i++],j*136+68,color,j*136,(j+1)*136);
        }
    }
    scale.save(L"verification/bean/sizes.png");
    Canvas expressions(1220,510);
    const auto background=0xfff8f4f1u;
    std::fill(expressions.data.begin(),expressions.data.end(),background);
    for(int id=0;id<10;id++) {
        auto pose=beanPortrait(id);
        expressions.blit(pal.octopus(pose,154,0,0),122+244*(id%5),112+255*(id/5),background);
    }
    {
        Gdiplus::Bitmap surface(expressions.w,expressions.h,4*expressions.w,PixelFormat32bppARGB,
                                reinterpret_cast<BYTE*>(expressions.data.data()));
        Gdiplus::Graphics g(&surface);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        Gdiplus::Font font(L"Microsoft YaHei UI",19,Gdiplus::FontStyleRegular,Gdiplus::UnitPixel);
        Gdiplus::SolidBrush ink(Gdiplus::Color(255,93,63,79));
        Gdiplus::StringFormat format;
        format.SetAlignment(Gdiplus::StringAlignmentCenter);
        const wchar_t* names[]={L"待机",L"开心",L"好奇",L"倾听",L"专注",L"睡觉",L"惊讶",L"疲惫",L"害羞",L"放松"};
        for(int i=0;i<10;i++){
            Gdiplus::PointF where(122.f+244*(i%5),205.f+255*(i/5));
            g.DrawString(names[i],-1,&font,where,&format,&ink);
        }
    }
    Gdiplus::GdiplusShutdown(token);
    expressions.save(L"verification/bean/expressions.png");
    Canvas pair(680,352);
    p.yaw=.36f;p.gazeX=.5f;p.gazeY=-.22f;p.roll=-.095f;
    pair.blit(engine.render(p,280,true,Orbit::at(2.68f)),188,178);
    p.yaw=-.34f;p.gazeX=-.8f;p.gazeY=.34f;p.roll=.09f;
    pair.blit(pal.octopus(p,230,.4f,.95f),492,203);
    pair.save(L"verification/friends.png");
    p=Pose{};
#ifdef TEST_MOTION
    Canvas turns(5*142,164);
    Placement launch; Bounce spin;
    launch.gravity(true);
    launch.restore(320,3000,120,true);
    launch.bounce(1);
    float dt=launch.timeToLand()/120;
    int back=0;
    for(int n=0;n<=120;n++) {
        if (n>0) {launch.tick(dt);spin.tick(launch,true,dt);}
        Pose turn=spin.apply(Pose{});
        if (std::cos(turn.yaw)<-.5f) ++back;
        if (n%30==0) turns.blit(engine.render(turn,112,false),71+(n/30)*142,82);
    }
    if (back<12) throw std::runtime_error("No rear view");
    turns.save(L"verification/turn.png");
#endif
    renderSample(engine,p,218,199,226,L"verification/front.png");
    renderSample(engine,p,480,640,544,L"verification/large.png",true);
    renderSample(engine,p,120,158,130,L"verification/desktop.png",true);
    for (int s:{16,24,32,48,64,128,256}) {
        auto path=L"build/icon"+std::to_wstring(s)+L".png";
        renderSample(engine,p,s-(s>=64?4:2),s,s,path.c_str());
    }
    Canvas sizes(532,396);
    for (int k=0;k<2;k++) {
        uint32_t bg=k?0xff191826:0xfffaf8f3;
        int y=k*198;
        std::fill_n(sizes.data.begin()+y*532,198*532,bg);
        for (auto [x,size]:{std::pair{42,48},{130,80},{248,96},{410,160}}) {
            sizes.blit(engine.render(p,size),x,y+99,bg,y,y+198);
        }
    }
    sizes.save(L"verification/sizes.png");
    p.yaw=-.85f;p.pitch=.10f;
    renderSample(engine,p,320,428,356,L"verification/left.png",true);
    p.yaw=.81f;p.pitch=-.04f;
    renderSample(engine,p,320,428,356,L"verification/right.png",true);
#ifdef TEST_MOTION
    Canvas path(4*180,2*166);
    for(int j=0;j<8;j++) {
        float angle=j*.785398163f;
        OrbPoint at=Orbit::at(angle);
        const auto& frame=engine.render(Pose{},126,true,at);
        path.blit(frame,90+180*(j%4),90+166*(j/4));
        int green=0;
        for(int k=0;k<frame.width*frame.height;k++) {
            auto c=frame.pixels[k];
            if (((c>>8)&255)>((c>>16)&255)&&(c&255)<((c>>8)&255)) ++green;
        }
        if ((j==2&&green<280)||(j==6&&green!=0)) throw std::runtime_error("Orb depth test failed");
    }
    path.save(L"verification/orbit.png");
    std::wprintf(L"PASS: near orbital pass is visible, far pass is occluded by depth buffer.\n");
    Canvas poses(4*200,3*202);
    int i=0;
    for (auto [a,t]:{std::pair{Action::Idle,.15f},{Action::Click,.15f},{Action::Drag,.6f},
           {Action::Release,.19f},{Action::Jump,.44f},{Action::Roll,.65f},{Action::Rest,1.8f},
           {Action::Sleep,3.f},{Action::Wake,.54f},{Action::Happy,.37f},
           {Action::Shy,.68f},{Action::Deadpan,1.f}}) {
        Motion motion(42);
        if (a==Action::Wake) {motion.trigger(Action::Sleep); motion.tick(4,0,0,false,0,0);}
        if (a==Action::Release) {motion.trigger(Action::Drag); motion.tick(.6f,0,0,false,3,0);}
        motion.trigger(a,a==Action::Release?3.f:.11f,.23f);
        for (float dt=0;dt<t;dt+=.01f) motion.tick(.01f,0,0,false,3,1);
        poses.blit(engine.render(motion.pose(),140,true,Orbit::at(.84f*i)),100+(i%4)*200,119+(i/4)*202);
        if (a==Action::Sleep)
            renderSample(engine,motion.pose(),248,332,268,L"verification/sleep.png",true);
        ++i;
    }
    poses.save(L"verification/poses.png");
#endif
    CoUninitialize();
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"%s\n",e.what());
    return 1;
}
