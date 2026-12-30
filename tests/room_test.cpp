// Real 3D room geometry, real D3D shaders and native pets. No desktop capture.
#include "nest_cube.h"
#include "room.h"
#include "world_life.h"
#include "renderer.h"
#include <windows.h>
#include <gdiplus.h>
#include <cassert>
#include <cstdio>
#include <chrono>
#include <filesystem>
#include <array>

namespace {
using namespace prune;
using namespace prune::world;
namespace gd=Gdiplus;
using Clock=std::chrono::steady_clock;
using Mesh=sculpt::Mesh;

void check(const Mesh& m,bool hasDoor=false){
    assert(!m.indices.empty() && m.indices.size()%3==0);
    for(auto v:m.indices)assert(v<m.vertices.size());
    float x0=0,x1=432,y0=0,y1=432,z0=-216,z1=216;
    for(auto& v:m.vertices){
        auto o=v.p;
        assert(std::isfinite(o.x+o.y+o.z+v.n.x+v.n.y+v.n.z));
        auto group=v.mat.rgb>>24;
        if(group==8||group==9){
            const float depth=(group==9?1.f:-1.f)*o.z;
            assert(depth>214&&depth<=550);
            continue;
        }
        if(group==7){
            assert(o.x>=-3&&o.x<=435&&o.y>=-3&&o.y<=435&&o.z>210&&o.z<224);
            assert(std::min({o.x,432-o.x,o.y,432-o.y})<25);
            continue;
        }
        x0=std::min(x0,o.x); x1=std::max(x1,o.x);y0=std::min(y0,o.y); y1=std::max(y1,o.y);z0=std::min(z0,o.z); z1=std::max(z1,o.z);
    }
    // Knobs on a swinging door protrude four units beyond its outer face.
    assert(x0>=(hasDoor?-5.f:0.f)&&x1<=(hasDoor?437.f:432.f));
    assert(y0>=0&&y1<=432&&z0>=-216&&z1<=216);
}
void test(){
    std::filesystem::create_directories("verification/world/room");
    CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    State s;
    Room room;
    Renderer p;
    p.init();
    printf("D3D11 %s %dx MSAA\n",p.software()?"software":"hardware",p.samples());
    Mesh shell,props,front;
    unsigned revision=0;
    float opening=0;
    auto setActors=[&](bool nap,int mask=3){
        for(int i=0;i<2;++i){
            Person& a=s.pet[i];
            a=Person{};
            if(!(mask&(1<<i)))continue;
            a.site=Inside;
            a.furniture=nap?Bed:Sofa;
            a.x=s.furniture[a.furniture].gx()+(i?1:-1)*(nap?32:29);
            a.worldY=nap?153:397;
            a.depth=anchorDepth(a.furniture);
            a.action=nap?prune::world::Sleep:Lounge;
            a.weight=1;
            if(nap){a.pose.eyeOpen=0;a.pose.curl=1;a.pose.stretch=-.08f;}
            if(!i)a.pose.lift-=p.floorGap(a.pose);
        }
    };
    auto rebuild=[&]{
        room.shell(shell,s);
        check(shell);
        // Rear corners, full-height loft beams, ladder and window all exist
        // in the same geometry. There is no projection-dependent repositioning.
        for(float x:{0.f,432.f})for(float y:{0.f,412.f}){
            bool hit=false;
            for(auto& v:shell.vertices)hit|=v.p.x==x&&v.p.y==y&&v.p.z==-216;
            assert(hit);
        }
        cube::foundation(shell,s);
        revision++;
    };
    auto draw=[&](int size)->const Frame&{
        props.clear();front.clear();
        {
            room.model(props,s,false);
            room.model(front,s,true);
            cube::rug(props,s);
            cube::entry(props,s,opening);
        }
        NestActor actor[2];
        for(int i=0;i<2;++i){
            auto& a=s.pet[i];
            float h=i?45:54;
            actor[i]={&a.pose,Orbit::at(.23f),a.x,a.worldY-h*.5f,a.depth,h,float(s.time)};
        }
        return p.nest(shell,props,front,size,s.yaw,NestCamera(s).k,
                      s.pet[0].site==Inside?actor:nullptr,s.pet[1].site==Inside?actor+1:nullptr,revision,s.pitch);
    };
    auto save=[&](const wchar_t* file,int size=864){
        rebuild();
        const auto& f=draw(size);
        {
            check(props,true);
            if(!front.vertices.empty())check(front);
        }
        assert(f.width==size&&f.height==size);
        gd::Bitmap image(f.width,f.height,f.width*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(f.pixels));
        std::wstring path=L"verification/world/room/"+std::wstring(file)+L".png";
        if(image.Save(path.c_str(),&png,nullptr)!=gd::Ok)throw std::runtime_error("PNG encode failed");
    };
    layout(s,0);
    s.time=2;s.hour=10;s.minute=9;
    setActors(false);
    save(L"scene00");save(L"native",432);
    // A moving body is allowed to occult an individual ray. Measure the
    // remaining transmission over the actual projected aperture instead.
    auto glazing=[&](bool round){
        assert(s.weather==Clear);
        const NestCamera camera(s);
        std::vector<int> pixels;
        for(int dx=-55;dx<=55;dx+=2)for(int dy=-55;dy<=55;dy+=2){
            if(round&&dx*dx+dy*dy>55*55)continue;
            auto q=camera.project((round?216:238)+dx,(round?151:166.5f)+dy,round?214:-214);
            pixels.push_back(432*int(q.y)+int(q.x));
        }
        auto& clear=draw(432);
        std::vector<unsigned> base;
        int transmission=0;
        for(int i:pixels){
            int a=clear.alpha(i%432,i/432);
            assert(a>120);
            transmission+=a<(round?246:229);
            base.push_back(clear.pixels[i]);
        }
        s.weather=Rain;s.weatherPower=1;
        auto& overcast=draw(432);
        int changes=0;
        for(size_t i=0;i<pixels.size();++i)changes+=base[i]!=overcast.pixels[pixels[i]];
        s.weather=Clear;s.weatherPower=0;
        printf("%s pane transmission=%d/%zu weather delta=%d\n",round?"round":"arch",transmission,pixels.size(),changes);
        assert(transmission>int(pixels.size()*.42f));
        assert(changes>int(pixels.size()*.5f));
    };
    assert(p.frame().alpha(260,300)>248);
    assert(p.frame().alpha(238,189)>248);
    glazing(false);
    puts("PASS physical wall aperture and warm translucent glazing");
    room.model(props,s,false);
    const auto flatVertices=props.vertices;
    const auto flatCloth=front.vertices;
    s.pitch=26*radian;s.yaw=-39*radian;opening=.53f;
    save(L"scene01");save(L"native_left",432);
    s.yaw=39*radian;save(L"scene02");save(L"native_right",432);
    // The view alone changes, neither the contents nor the quilt are warped.
    auto same=[](const auto& a,const auto& b){
        assert(a.size()==b.size());
        for(size_t j=0;j<a.size();++j)assert(sculpt::length(a[j].p-b[j].p)<1.e-5f);
    };
    room.model(props,s,false);
    same(flatVertices,props.vertices);
    same(flatCloth,front.vertices);
    puts("PASS rotating the camera preserves physical furniture vertices");
    s.pitch=s.yaw=0;opening=0;
    s.phase=Midnight;s.weather=Fireflies;s.weatherPower=1;
    setActors(true);
    save(L"scene03");
    assert(!front.vertices.empty());
    for(auto& v:front.vertices)assert(v.p.y>=131&&v.p.y<=179&&v.p.z<0);
    s.pitch=24*radian;s.yaw=-33*radian;
    setActors(true,1);save(L"scene04");
    s.yaw=33*radian;
    setActors(true,2);save(L"scene05");
    for(int i=0;i<3;++i){
        layout(s,i);
        s.prefs.theme=i;s.prefs.wallpaper=i;
        s.phase=Day;s.pitch=s.yaw=0;
        setActors(false);
        s.weather=Clear;
        save(i==0?L"wallpaper0":i==1?L"wallpaper1":L"wallpaper2");
        s.phase=Phase(i);s.weather=Weather(4+i);
        s.pitch=23*radian;s.yaw=(i==1?-1:1)*(21+i*6)*radian;
        s.prefs.docking=i==1?1:-1;
        save(i==0?L"scene06":i==1?L"scene07":L"scene08");
    }
    layout(s,0);
    s.prefs.theme=0;s.weather=Rain;s.phase=Day;s.yaw=-35*radian;
    setActors(false);
    for(int j=0;j<2;++j){
        auto& a=s.pet[j];
        a.toy=j?Boat:Spindle;
        a.toyX=a.x+(j?30:-30);
        a.propY=365;a.propZ=30;a.toyScale=1;
    }
    save(L"scene09");
    assert(!front.vertices.empty());
    for(auto& v:front.vertices)if(v.p.z>0)assert(v.p.y>=340&&v.p.y<=390);
    s.pitch=s.yaw=0;save(L"toys");
    s.weather=Clear;setActors(false,0);save(L"model");
    auto fixedCloth=front.vertices.size();
    s.pet[0].site=Inside;s.pet[0].toyScale=1;
    for(int j=0;j<ToyCount;++j){
        auto& a=s.pet[0];
        a.toy=j;a.toyX=221;a.propY=316;a.propZ=80;
        a.toyY=-123; // Deliberately different from the physical coordinate.
        room.model(front,s,true);
        check(front);
        assert(front.vertices.size()>fixedCloth+12);
        for(auto k=fixedCloth;k<front.vertices.size();++k){
            auto v=front.vertices[k].p;
            assert(sculpt::length(v-sculpt::V{221,316,80})<23);
        }
    }
    puts("PASS all 12 held toys use world-space transforms");
    setActors(false);
    for(bool left:{false,true}){
        for(bool zy:{false,true})for(int size:{32,39,48,64,96}){
            const float boundary=left?0.f:432.f;
            auto leaf=EdgeDoor::make(left,boundary,410,size,zy,432);
            props.clear();cube::edgeDoor(props,s,leaf,boundary,1,1);
            check(props,true); // bevel spans both sides of the pivot
            float top=410,bottom=0,extent=0,base=0,crown=410;
            for(auto& v:props.vertices){
                top=std::min(top,v.p.y);bottom=std::max(bottom,v.p.y);
                extent=std::max(extent,(v.p.x-boundary)*leaf.out);
                const float mid=410-leaf.rise*.5f;
                const float rest=mid+(v.p.y-mid)/EdgeDoor::lens((v.p.z+leaf.span+5)/leaf.span);
                base=std::max(base,rest);crown=std::min(crown,rest);
            }
            assert(std::abs(base-410)<.01f&&std::abs(base-crown-leaf.rise)<.02f);
            assert(bottom-top>=1.35f*size-.02f&&bottom-top<1.5f*size);
            assert(extent>1.15f*size&&extent<1.5f*size);
        }
    }
    puts("PASS mirrored physical leaf size at 32, 39, 48, 64, 96");
    s.pitch=90*radian;save(L"ceiling");
    s.pitch=0;s.yaw=90*radian;save(L"east");
    s.yaw=-90*radian;save(L"west");
    s.pitch=43*radian;s.yaw=75*radian;save(L"high");
    s.pitch=28*radian;s.yaw=141*radian;save(L"rear");
    s.pitch=0;s.yaw=180*radian;save(L"back");
    int wallVertices=0;
    for(auto& v:shell.vertices)if((v.mat.rgb>>24)==6){
        ++wallVertices;
        assert(v.p.z>152&&v.p.z<=216.01f);
    }
    assert(wallVertices>2500);
    const auto& through=draw(432);
    assert(through.alpha(190,72)>240&&through.alpha(245,246)>240);
    assert(through.alpha(198,186)>140&&through.alpha(198,186)<246);
    glazing(true);
    s.phase=Midnight;save(L"moonroom",540);s.phase=Day;
    puts("PASS front wall, round glazing, mobile and return to level view");
    s.pitch=26*radian;
    room.discard();
    setActors(false);
    s.yaw=-38*radian;
    rebuild();
    draw(608);
    printf("Static vertices %zu, dynamic vertices %zu\n",shell.vertices.size(),props.vertices.size()+front.vertices.size());
    for(int mode=0;mode<2;++mode){
        std::array<double,100> frames{};
        for(double& elapsed:frames){
            if(mode)s.pet[0].weight=.5f+.5f*std::sin(s.time*6);
            s.time+=1./60;
            auto start=Clock::now();
            draw(608);
            elapsed=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        }
        std::sort(frames.begin(),frames.end());
        printf("608x608 %s p50 %.2f ms p95 %.2f ms\n",mode?"seat load":"ambient",frames[50],frames[94]);
    }
}
}
int main(){
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR key=0;
    if(Gdiplus::GdiplusStartup(&key,&input,nullptr)!=Gdiplus::Ok)return 2;
    setbuf(stdout,nullptr);
    test();
    Gdiplus::GdiplusShutdown(key);
}

