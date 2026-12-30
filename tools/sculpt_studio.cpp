// Run from Prune after linking with the same renderer and prop objects as Prune.
// No pet windows are created. Each OBJ and its three views share one live mesh.
#include "renderer.h"
#include "secret.h"
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using prune::Renderer;
using prune::sculptScene;
using namespace prune::sculpt;
namespace gd=Gdiplus;

struct Entry {
    int id;
    float t;
    const char* file;
    const wchar_t* title;
};
constexpr Entry catalog[]={
    {5,1.83f,"leaf",L"落叶"},
    {6,2.96f,"bubble",L"肥皂泡"},
    {7,2.31f,"spark",L"静电火花"},
    {8,1.18f,"plane",L"纸飞机"},
    {9,2.39f,"fireflies",L"萤火虫"},
    {10,2.18f,"whirl",L"旋风"},
    {11,2.21f,"ink",L"墨滴"},
    {12,2.63f,"umbrella",L"雨伞与雨滴"},
    {13,4.04f,"stars",L"星座"},
    {14,2.18f,"wand",L"魔法棒"},
    {-1,3.47f,"dust",L"切磋白尘"}
};

struct Bounds {
    V lo{1e6f,1e6f,1e6f},hi{-1e6f,-1e6f,-1e6f};
    explicit Bounds(const Mesh& mesh) {
        for(const auto& v:mesh.vertices) {
            for(auto axis:{&V::x,&V::y,&V::z}) {
                lo.*axis=std::min(lo.*axis,v.p.*axis);
                hi.*axis=std::max(hi.*axis,v.p.*axis);
            }
        }
    }
    V center() const {return (lo+hi)*.5f;}
    V extent() const {return hi-lo;}
};

void checkMesh(const Mesh& mesh,const Entry& e) {
    if(mesh.vertices.empty()||mesh.indices.empty()||mesh.indices.size()%3)
        throw std::runtime_error(std::string("Missing triangle mesh for ")+e.file);
    for(auto k:mesh.indices)if(k>=mesh.vertices.size())throw std::runtime_error("Bad index");
    for(const auto& v:mesh.vertices)
        if(!std::isfinite(length(v.p)+length(v.n))||std::abs(length(v.n)-1)>.01f)
            throw std::runtime_error(std::string("Bad position or normal for ")+e.file);
}

void material(std::ostream& out,Material m,size_t number) {
    // Approximate the GPU finishes with portable Wavefront material fields.
    bool glass=m.finish==Glass,glow=m.finish==Glow;
    float reflect=glass?.88f:m.finish==Metal?.64f:m.finish==Satin?.28f:.09f;
    auto linear=[](int c) {
        float s=(c&255)/255.f;
        return s<.04045f?s/12.92f:std::pow((s+.055f)/1.055f,2.4f);
    };
    float r=linear(m.rgb>>16),g=linear(m.rgb>>8),b=linear(m.rgb);
    out<<"newmtl tint_"<<number<<"\nKd "<<r<<' '<<g<<' '<<b
       <<"\nKs "<<reflect<<' '<<reflect<<' '<<reflect
       <<"\nNs "<<(glass?128:m.finish==Metal?72:24)
       <<"\nd "<<m.alpha*(glass?.39f:1.f)<<"\nillum "<<(glass?4:2)<<'\n';
    if(glass)out<<"Ni 1.333\n";
    if(glow)out<<"Ke "<<.44f*r<<' '<<.44f*g<<' '<<.44f*b<<'\n';
    out<<'\n';
}

void exportObj(const Mesh& mesh,const Entry& e) {
    const std::string path=std::string("assets/props/")+e.file;
    std::ofstream obj(path+".obj"),mtl(path+".mtl");
    obj.exceptions(std::ios::badbit|std::ios::failbit);
    mtl.exceptions(std::ios::badbit|std::ios::failbit);
    obj<<std::setprecision(9)<<"# Prune prop. Y up, +Z toward viewer, 1 unit = Prune height.\n"
       <<"# scene "<<e.id<<"  time "<<e.t<<" s\nmtllib "<<e.file<<".mtl\no "<<e.file<<'\n';
    V center=Bounds(mesh).center();
    for(const auto& v:mesh.vertices) {
        auto p=(v.p-center)*.01f;
        obj<<"v "<<p.x<<' '<<-p.y<<' '<<p.z<<'\n';
    }
    for(const auto& v:mesh.vertices)obj<<"vn "<<v.n.x<<' '<<-v.n.y<<' '<<v.n.z<<'\n';
    std::vector<Material> palette;
    size_t active=0;
    for(size_t k=0;k<mesh.indices.size();k+=3) {
        uint32_t a=mesh.indices[k],b=mesh.indices[k+1],c=mesh.indices[k+2];
        const auto& x=mesh.vertices[a];
        const auto& y=mesh.vertices[b];
        const auto& z=mesh.vertices[c];
        // OBJ attaches one material per face. Use the majority vertex tint.
        Material m=y.mat.rgb==z.mat.rgb?y.mat:x.mat;
        size_t index=0;
        while(index<palette.size()) {
            auto q=palette[index];
            if(q.rgb==m.rgb&&q.finish==m.finish&&std::abs(q.alpha-m.alpha)<.003f)break;
            ++index;
        }
        if(index==palette.size()) {
            palette.push_back(m);
            material(mtl,m,index+1);
        }
        if(active!=index+1)obj<<"usemtl tint_"<<(active=index+1)<<'\n';
        // Reflect Y to convert from screen space. Reverse winding as well.
        if(dot(cross(y.p-x.p,z.p-x.p),x.n+y.n+z.n)>=0)std::swap(b,c);
        obj<<"f";
        for(auto i:{a,b,c})obj<<' '<<i+1<<"//"<<i+1;
        obj<<'\n';
    }
    obj.close();mtl.close();
}

constexpr int width=1664,rowH=236,header=218,height=header+rowH*std::size(catalog)+54;
constexpr int imageW=400,imageH=212;
constexpr int columns[]={544,966,1388};
constexpr uint32_t white=0xfffaf6ef,muted=0xffc1b9ca,peach=0xfff5afa1;
void label(gd::Graphics& g,const std::wstring& s,float x,float y,float size,
           uint32_t ink,bool center=false,bool latin=false,bool bold=false) {
    gd::Font font(latin?(bold?L"Segoe UI Semibold":L"Segoe UI"):L"Microsoft YaHei UI",size,
                  bold&&!latin?gd::FontStyleBold:gd::FontStyleRegular,gd::UnitPixel);
    gd::SolidBrush brush{gd::Color(ink)};
    gd::StringFormat fmt(gd::StringFormat::GenericTypographic());
    fmt.SetLineAlignment(gd::StringAlignmentCenter);
    fmt.SetAlignment(center?gd::StringAlignmentCenter:gd::StringAlignmentNear);
    fmt.SetFormatFlags(gd::StringFormatFlagsNoWrap);
    g.DrawString(s.c_str(),-1,&font,gd::PointF(x,y),&fmt,&brush);
}

void views(Renderer& gpu,gd::Graphics& g,const Mesh& mesh,int id,int y) {
    constexpr V turn[]={{0,0,0},{0,pi/3,0},{pi/4,0,0}};
    std::array<Mesh,3> angles;
    float px=1e6f;
    V center=Bounds(mesh).center();
    for(int j=0;j<3;++j) {
        auto& view=angles[j];
        view=mesh;
        for(auto& v:view.vertices) {
            v.p=rotate(v.p-center,turn[j]);
            v.n=rotate(v.n,turn[j]);
        }
        V extent=Bounds(view).extent();
        px=std::min({px,(imageW-42)/extent.x,(imageH-28)/extent.y});
    }
    float sx=id<0?260:320,sy=id<0?170:180;
    for(int j=0;j<3;++j) {
        auto& view=angles[j];
        V mid=Bounds(view).center();
        for(auto& v:view.vertices) {
            V p=v.p-mid;
            // The model keeps a single pixel scale across all three columns.
            v.p={sx*(.5f+p.x*px/imageW),sy*(.5f+p.y*px/imageH),p.z};
        }
        const auto& frame=gpu.sculpted(view,imageW*2,imageH*2,sx,sy,1);
        int visible=0;
        for(int i=0;i<frame.width*frame.height;++i)visible+=(frame.pixels[i]>>24)>8;
        if(visible<80)throw std::runtime_error("Empty prop render");
        gd::Bitmap pixels(frame.width,frame.height,frame.width*4,PixelFormat32bppPARGB,
                          reinterpret_cast<BYTE*>(frame.pixels));
        gd::Rect dest(columns[j]-imageW/2,y-imageH/2,imageW,imageH);
        if(g.DrawImage(&pixels,dest,0,0,frame.width,frame.height,gd::UnitPixel)!=gd::Ok)
            throw std::runtime_error("Could not composite model view");
    }
}

void gallery(Renderer& gpu) {
    gd::Bitmap page(width,height,PixelFormat32bppARGB);
    {
        gd::Graphics g(&page);
        g.Clear(gd::Color(0xff302b39));
        g.SetSmoothingMode(gd::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(gd::TextRenderingHintAntiAliasGridFit);
        g.SetInterpolationMode(gd::InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(gd::PixelOffsetModeHalf);
        label(g,L"Prune",72,83,61,white,false,true,true);
        label(g,L"三维道具",269,87,43,white,false,false,true);
        label(g,L"每行展示同一帧模型，三个视角等比例呈现",1092,91,24,muted);
        label(g,L"道具与三角面数",74,173,23,muted);
        const wchar_t* titles[]={L"正面",L"侧转 60°",L"仰视 45°"};
        for(int j=0;j<3;++j)label(g,titles[j],columns[j],173,24,white,true);
        gd::Pen rule(gd::Color(0xff504958),1);
        int i=0;
        for(auto e:catalog) {
            Mesh mesh;
            sculptScene(mesh,e.id,e.t,false,false);
            checkMesh(mesh,e);
            exportObj(mesh,e);
            std::printf("%s  %.2fs   %zu vertices   %zu triangles\n",e.file,e.t,
                        mesh.vertices.size(),mesh.indices.size()/3);
            int y=header+i*rowH;
            g.DrawLine(&rule,72,y,width-72,y);
            y+=rowH/2;
            std::wstring index=std::to_wstring(++i);
            label(g,index.size()<2?L"0"+index:index,74,y-19,24,peach,false,true,true);
            label(g,e.title,134,y-19,32,white,false,false,true);
            label(g,std::to_wstring(mesh.indices.size()/3)+L" 面",135,y+28,22,muted);
            views(gpu,g,mesh,e.id,y);
        }
        g.DrawLine(&rule,72,height-54,width-72,height-54);
    }
    constexpr CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    if(page.Save(L"verification/daily/models.png",&png,nullptr)!=gd::Ok)
        throw std::runtime_error("Could not save models.png");
}
}

int main(int argc,char** argv) try {
    std::filesystem::create_directories("assets/props");
    std::filesystem::create_directories("verification/daily");
    Renderer gpu;
    gpu.init(argc>1&&std::string(argv[1])=="--warp");
    gd::GdiplusStartupInput setup;
    ULONG_PTR token=0;
    if(gd::GdiplusStartup(&token,&setup,nullptr)!=gd::Ok)throw std::runtime_error("GDI+ init failed");
    gallery(gpu);
    gd::GdiplusShutdown(token);
    return 0;
} catch(const std::exception& err) {
    std::fprintf(stderr,"sculpt_studio: %s\n",err.what());
    return 1;
}
