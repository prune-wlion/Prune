#include "menu.h"
#include "ui_strings.h"
#include "language_switch.h"
#include "menu_motion.h"
#include "side_nest.h"
#include "model.h"
#include "config.h"
#include "terrain_apps.h"
#include "focus.h"
#include "startup.h"
#include <windowsx.h>
#include <shellscalingapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace prune {
namespace {
using namespace Gdiplus;
using Ink=ARGB;
using Box=RectF;
constexpr wchar_t menuClass[]=L"Prune.Menu";
constexpr float width=228, rowHeight=31;
// Every page belongs to its opener. Use separate colours for text on a
// selected control and text on the panel, including the numeric editor.
struct Palette {
    Ink text, muted, accent, timer, surface, rule, field;
    Ink rim, disabled, hover, pressed, preset, header, secondary;
    Ink highlight, selection, track, halo, activeHover, off, onAccent, offThumb;
};
constexpr Palette pruneMenu{
    0xfffaf6f4,0xffc6b9ca,0xfff2a497,0xfff2a497,0xff2a2330,0xff49404e,0xff211c27,
    0xff534758,0xff998b9e,0xff423649,0xff564051,0xff39303f,0xff392f40,0xff3b3141,
    0xff382f40,0xff78515b,0xff68586e,0x4df2a497,0xffffb9ab,0xff65596c,0xff2a2330,0xfffaf6f4
};
constexpr Palette zyMenu{
    0xff502636,0xff805064,0xffad415f,0xffa43557,0xffffe8ec,0xffeac2cc,0xfffff8f9,
    0xffddadba,0xff987282,0xffffd7df,0xfff2bdca,0xfffff7f8,0xfffff6f8,0xfffff6f8,
    0xffffdbe2,0xfff8bbcb,0xffd5a1b0,0x38ad415f,0xff902c4e,0xffa77a89,0xfffffbfc,0xfffffbfc
};

// Public values mirror the commands accepted by app.cpp. Negative values
// stay local to the popup and are never dispatched to the owner.
enum Command {
    Top=101, Pause, Pass, Center, Follow, Quit, Reset, Gravity, Roam=112,
    Back=-1, Close=-2, Timer=-3, Options=-7,
    Sizes=-8, Minus=-9, Plus=-10, Edit=-11, Start=-12, Cancel=-13,
    BeatPage=-14, Effects=-15, Tuning=-16, ResetBeat=-17, SizeTrack=-18, RestoreSize=-19,
    Login=-20, FlagBase=-30, SelectBase=-40, TrackBase=-50,
    TerrainPage=-51, Climbing=-52, Movement=-53, ExcludeApps=-54, ExcludeWindows=-55,
    ShowTerrain=-56, ResetMovement=-57, PreviousList=-58, NextList=-59,
    InteriorWindows=-60, RevokeInterior=-61, AutoInterior=-62, ContrastEdges=-63,
    TerrainFlagBase=-70, TerrainTrackBase=-80, ExcludeBase=-90,
    DrawRailBase=-100, ClearRailsBase=-110, Language=-120
};
enum Icon { None, Watch, Pair, Spark, Hand, Pin, Bars, Play, Power,
            Gaze, Swirl, Crosshair, Sliders, Drop, ResetArrow,
            Leaf, Sphere, Arrow, Stop, Step, Pulse, Keyboard, Mouse, Ripple, Chrono, Sunrise,
            Hills, Stairs, Apps, Panes, Grid, Home, MonitorIcon, Side, Under, Edges, Ledge };
enum Type { Row, Switch, Preset, Head, Key, Input, Primary, Secondary, Segments, Slider, Exclusion, RailTool };
constexpr int presets[]={32,36,40,44, 48,52,56,60, 64,72,80,88, 96,104,112,128, 144,160,192,220};

struct Toggle { const wchar_t* name; Icon icon; bool BeatOptions::*member; };
struct Measure { const wchar_t* name; int BeatOptions::*member; };
constexpr Toggle flags[]={
    {L"开启互动",Pulse,&BeatOptions::enabled},{L"键盘",Keyboard,&BeatOptions::keyboard},
    {L"鼠标",Mouse,&BeatOptions::mouse},{L"身体律动",Swirl,&BeatOptions::body},
    {L"绿球加速",Sphere,&BeatOptions::orbit},{L"触手拍击",Step,&BeatOptions::tap},
    {L"边缘下陷",Drop,&BeatOptions::dent},{L"波纹传播",Ripple,&BeatOptions::waves},
    {L"接触微光",Spark,&BeatOptions::glow},{L"双宠回应",Pair,&BeatOptions::duet}
};
constexpr Measure selections[]={
    {L"回应方式",&BeatOptions::mode},{L"平时强度",&BeatOptions::intensity},
    {L"专注强度",&BeatOptions::focus}
};
constexpr Measure tracks[]={
    {L"动作幅度",&BeatOptions::motion},{L"绿球转速",&BeatOptions::speed},
    {L"拍击力度",&BeatOptions::force},{L"下陷深度",&BeatOptions::depth},
    {L"波动强度",&BeatOptions::ripple},{L"互动灵敏度",&BeatOptions::sensitivity}
};
struct TerrainToggle { const wchar_t* name; Icon icon; bool terrain::Options::*member; };
struct TerrainMeasure { const wchar_t* name; int terrain::Options::*member; };
constexpr TerrainToggle terrainFlags[]={
    {L"开启桌面探索",Hills,&terrain::Options::enabled},
    {L"自主探索",Leaf,&terrain::Options::autonomous},
    {L"游戏或全屏时回家",MonitorIcon,&terrain::Options::avoidFullscreen},
    {L"窗口侧边",Side,&terrain::Options::sides},
    {L"窗口底边",Under,&terrain::Options::underside},
    {L"屏幕侧边",Edges,&terrain::Options::screen}
};
constexpr TerrainMeasure terrainTracks[]={
    {L"运动速度",&terrain::Options::speed},{L"跳跃力度",&terrain::Options::jump},
    {L"重力",&terrain::Options::gravity},{L"回弹力度",&terrain::Options::bounce},
    {L"zy 攀爬速度",&terrain::Options::climb}
};
constexpr int appRows=8,windowRows=6,interiorRows=5,terrainIncrement=5;
constexpr float interiorHeight=56, interiorTop=115;
bool drawRailTool(int id){return id>=DrawRailBase&&id<DrawRailBase+interiorRows;}
bool clearRailTool(int id){return id>=ClearRailsBase&&id<ClearRailsBase+interiorRows;}
constexpr const wchar_t* modes[]={L"同步",L"交替",L"自由"};
constexpr const wchar_t* strengths[]={L"安静",L"标准",L"活泼"};
constexpr float trackLeft=20,trackRight=208,segmentX=77.5f,segmentWidth=45;
bool flag(int id) {return id>=FlagBase&&id<FlagBase+int(std::size(flags));}
bool segment(int id) {return id>=SelectBase&&id<SelectBase+int(std::size(selections));}
bool slider(int id) {return id>=TrackBase&&id<TrackBase+int(std::size(tracks));}
bool terrainFlag(int id) {return id>=TerrainFlagBase&&id<TerrainFlagBase+int(std::size(terrainFlags));}
bool terrainSlider(int id) {return id>=TerrainTrackBase&&id<TerrainTrackBase+int(std::size(terrainTracks));}
bool draggable(int id) {return id==SizeTrack||slider(id)||terrainSlider(id);}
bool listMenu(int id) {return id==ExcludeApps||id==ExcludeWindows||id==InteriorWindows;}
struct Range { int low,high,step; };
Range sliderRange(int id) {
    if(id==SizeTrack)return {minSize,maxSize,1};
    if(terrainSlider(id))return {minTerrainPercent,maxTerrainPercent,terrainIncrement};
    return {BeatOptions::minimum,BeatOptions::maximum,BeatOptions::increment};
}

bool subpage(int id) {
    return id==Timer||id==Options||id==Sizes||id==BeatPage||id==Effects||id==Tuning||
           id==TerrainPage||id==Climbing||id==Movement||listMenu(id);
}

struct Item {
    Box box;
    int id;
    std::wstring name, hint;
    Icon icon;
    Type type;
    bool checked, enabled;
};

void rounded(GraphicsPath& path, Box b, float radius) {
    const float d=2*radius, r=b.X+b.Width-d, t=b.Y+b.Height-d;
    path.AddArc(b.X,b.Y,d,d,180,90); path.AddArc(r,b.Y,d,d,270,90);
    path.AddArc(r,t,d,d,0,90); path.AddArc(b.X,t,d,d,90,90);
    path.CloseFigure();
}

// All menu glyphs are strokes, including checks and arrows. No dependency
// on the current Windows icon font, language pack, or emoji renderer.
struct Art {
    Graphics& g;
    ui::Caption captions;
    void tile(Box b,float r,Ink ink) {
        GraphicsPath path; rounded(path,b,r);
        SolidBrush brush(ink);g.FillPath(&brush,&path);
    }
    void outline(Box b,float r,Ink ink,float weight=1) {
        GraphicsPath path;rounded(path,b,r);
        Pen pen(ink,weight);g.DrawPath(&pen,&path);
    }
    void disk(float x,float y,float r,Ink c) {
        SolidBrush brush(c);g.FillEllipse(&brush,x-r,y-r,r*2,r*2);
    }
    void line(float x,float y,float u,float v,Ink c,float w=1) {
        Pen pen(c,w);pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawLine(&pen,x,y,u,v);
    }
    void text(const std::wstring& s,float x,float y,float size,Ink ink,
              StringAlignment align=StringAlignmentNear,bool bold=false,bool latin=false) {
        latin|=captions.en();
        Font font(latin?(bold?L"Segoe UI Semibold":L"Segoe UI"):L"Microsoft YaHei UI",
                  size,bold&&!latin?FontStyleBold:FontStyleRegular,UnitPixel);
        StringFormat fmt(StringFormat::GenericTypographic());
        fmt.SetAlignment(align);fmt.SetLineAlignment(StringAlignmentCenter);
        fmt.SetFormatFlags(StringFormatFlagsNoWrap);
        SolidBrush brush(captions.tint(ink));
        g.DrawString(ui::caption(s,captions.en()),-1,&font,PointF(x,menus::baseline(g,font,y)),&fmt,&brush);
    }
    void clipped(const std::wstring& s,Box bounds,float size,Ink ink,bool appName=false) {
        Font font(L"Microsoft YaHei UI",size,FontStyleRegular,UnitPixel);
        StringFormat fmt(StringFormat::GenericTypographic());
        fmt.SetLineAlignment(StringAlignmentCenter);
        fmt.SetFormatFlags(StringFormatFlagsNoWrap);
        fmt.SetTrimming(StringTrimmingEllipsisPath);
        SolidBrush brush(captions.tint(ink));
        g.DrawString(appName?s.c_str():ui::caption(s,captions.en()),-1,&font,bounds,&fmt,&brush);
    }
    void logo(bool zy) {
        if (zy) {
            for (int i=-1;i<=1;++i) disk(24.f+i*6,26.8f,4.2f,0xffe58292);
            disk(24,21,9.8f,0xfff6a0aa);
            disk(26.3f,14.2f,.86f,0xffd66b7b);
            disk(29.2f,15.7f,1.55f,0xffd66b7b);
            disk(30.6f,17.7f,.82f,0xffd66b7b);
            for (int i:{-1,1}) tile(Box(22.9f+3.5f*i,19,2.2f,4.1f),1.1f,0xff6a3b57);
        } else {
            auto state=g.Save(); g.TranslateTransform(23,22);
            GraphicsPath p;
            p.AddBezier(0.f,-11.f,5.f,-11.f,9.8f,-5.f,9.8f,1.f);
            p.AddBezier(9.8f,1.f,9.8f,7.f,5.f,11.f,0.f,11.f);
            p.AddBezier(0.f,11.f,-5.f,11.f,-9.8f,7.f,-9.8f,1.f);
            p.AddBezier(-9.8f,1.f,-9.8f,-5.f,-5.f,-11.f,0.f,-11.f);
            LinearGradientBrush shade(PointF(-2,-11),PointF(2,11),Color(0xffb879b2),Color(0xff713077));
            g.FillPath(&shade,&p);g.SetClip(&p);
            PointF corner[]={{-13,-12},{3,14},{-13,14}};
            SolidBrush blush(0xffb34185);g.FillPolygon(&blush,corner,3);
            for(int i:{-1,1}) tile(Box(-1.05f+i*2.6f,-3.6f,2.1f,3.8f),1.05f,0xffffefd8);
            g.Restore(state);disk(34,12,2.45f*orbScale,0xffc5d478);
        }
    }
    void icon(Icon which,float cx,float cy,Ink color) {
        auto state=g.Save();g.TranslateTransform(cx,cy);
        Pen p(color,1.35f);p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        p.SetLineJoin(LineJoinRound);
        auto edge=[&](float a,float b,float c,float d){g.DrawLine(&p,a,b,c,d);};
        auto ring=[&](float x,float y,float r){g.DrawEllipse(&p,x-r,y-r,2*r,2*r);};
        auto arc=[&](float x,float y,float r,float start,float sweep){
            g.DrawArc(&p,x-r,y-r,r*2,r*2,start,sweep);
        };
        auto path=[&](std::initializer_list<PointF> v){g.DrawLines(&p,v.begin(),int(v.size()));};
        switch(which) {
        case Watch: ring(0,0,6.4f);path({{0,-3.5f},{0,.2f},{2.8f,2}});break;
        case Chrono:
            ring(0,1.25f,5.55f);edge(-1.8f,-7,1.8f,-7);edge(0,-7,0,-4.3f);
            edge(4,-2.8f,5.5f,-4.3f);edge(0,1.25f,2.2f,-1.1f);break;
        case Sunrise:
            arc(0,3,4.25f,180,180);edge(-7.2f,3,7.2f,3);edge(-4.4f,6,4.4f,6);
            edge(0,-6.1f,0,-4);for(int i:{-1,1})edge(i*6.5f,-3.6f,i*5,-2.1f);break;
        case Pair: ring(-2.4f,-2.4f,3);arc(-2.4f,7,5.1f,190,160);
            arc(2,-2.6f,2.8f,-60,130);arc(2,6.6f,5.2f,-67,58);break;
        case Spark:
            path({{-6,1},{-2.1f,-.6f},{-.4f,-5.6f},{1.4f,-.6f},{5.2f,1},
                  {1.4f,2.7f},{-.4f,6.7f},{-2.1f,2.7f},{-6,1}});
            edge(5,-7,5,-4);edge(3.5f,-5.5f,6.5f,-5.5f);break;
        case Hand: path({{-5,-6},{-4,5},{-.5f,1.8f},{2.3f,6},{4.7f,4.6f},
                         {2,-.1f},{6,-1.3f},{-5,-6}});break;
        case Pin: path({{-1,-6},{6,1},{3,1.1f},{.6f,3.6f},{.3f,6},
                       {-6,-.3f},{-3.6f,-.6f},{-1.1f,-3},{-1,-6}});
            edge(-3,3,-6.5f,6.5f);break;
        case Bars: for(int i:{-1,1}) tile(Box(i*2.85f-1.13f,-5.3f,2.26f,10.6f),1,color);break;
        case Play:path({{-4,-5.3f},{5,0},{-4,5.3f},{-4,-5.3f}});break;
        case Power:arc(0,.7f,5.9f,-54,288);edge(0,-6.8f,0,.3f);break;
        case Gaze:g.DrawBezier(&p,-7.f,0.f,-3.f,-6.4f,3.f,-6.4f,7.f,0.f);
            g.DrawBezier(&p,-7.f,0.f,-3.f,6.4f,3.f,6.4f,7.f,0.f);ring(0,0,1.9f);break;
        case Swirl:g.DrawEllipse(&p,-6.6f,-3.4f,13.2f,6.8f);
            path({{-2,-6},{1,-3.5f},{-2,-1}});break;
        case Crosshair: ring(0,0,4.85f);for(int i=0;i<4;i++){edge(0,4,0,7);g.RotateTransform(90);}break;
        case Sliders: for(int i:{-1,1}) {
            edge(-6.5f,i*3.2f,i*2-1.9f,i*3.2f);
            edge(i*2+1.9f,i*3.2f,6.5f,i*3.2f);ring(i*2,i*3.2f,1.9f);
        }break;
        case Drop: edge(0,-6.6f,0,2);path({{-3.8f,-1.5f},{0,2.4f},{3.8f,-1.5f}});edge(-6,6,6,6);break;
        case ResetArrow:arc(0,0,5.75f,-145,289);path({{-5,-6.2f},{-5,-2},{-.8f,-2}});break;
        case Leaf: g.DrawBezier(&p,-4,4,-8,-5,1,-6,5,-6);
            g.DrawBezier(&p,5,-6,6,0,4,7,-4,4);edge(-6,6,1,-1);break;
        case Sphere:ring(0,0,3);arc(0,0,6.55f,31,208);disk(4.9f,-4.45f,1.8f,color);break;
        case Arrow:path({{1,-4},{-3,0},{1,4}});break;
        case Stop:outline(Box(-4.9f,-4.9f,9.8f,9.8f),2,color,1.4f);break;
        case Step:arc(0,0,6,145,248);edge(-6,6,6,6);break;
        case Pulse: for(int i=-2;i<=2;++i) {
            const float h=i==0?6.2f:std::abs(i)==1?3.7f:1.15f;
            edge(3.25f*i,-h,3.25f*i,h);
        }break;
        case Keyboard: outline(Box(-7.3f,-4.9f,14.6f,9.8f),2,color,1.25f);
            for(int i=-1;i<=1;++i)disk(i*3.65f,-1.5f,.84f,color);
            edge(-3.5f,1.8f,3.5f,1.8f);break;
        case Mouse: outline(Box(-4.75f,-6.8f,9.5f,13.6f),4.75f,color,1.35f);
            edge(0,-3.5f,0,-1.3f);break;
        case Ripple: ring(0,0,6.5f);ring(0,0,3.4f);disk(0,0,1,color);break;
        case Hills: path({{-7,5},{-1.7f,-5.5f},{1.5f,.8f},{3.9f,-2.2f},{7,5},{-7,5}});
            disk(4,-5.6f,1.2f,color);break;
        case Stairs: path({{-7,5},{-3,5},{-3,0},{2,0},{2,-5},{7,-5}});break;
        case Apps:
            for(int i:{-1,1})for(int j:{-1,1})
                outline(Box(i*3.8f-2.45f,j*3.8f-2.45f,4.9f,4.9f),1.2f,color,1.25f);
            break;
        case Panes: outline(Box(-6.7f,-5.7f,10.5f,8.5f),1.6f,color,1.25f);
            path({{6.8f,-2.6f},{6.8f,5.8f},{-3.7f,5.8f}});break;
        case Grid: outline(Box(-6,-6,12,12),2,color,1.2f);
            for(int i:{-1,1}){edge(i*2,-6,i*2,6);edge(-6,i*2,6,i*2);}break;
        case Home: path({{-7,-.5f},{0,-6.3f},{7,-.5f}});
            path({{-5,-2},{-5,5.5f},{5,5.5f},{5,-2}});edge(0,5.5f,0,1.8f);break;
        case MonitorIcon: outline(Box(-7,-5.8f,14,9.2f),1.8f,color,1.3f);
            edge(0,3.4f,0,6);edge(-3,6,3,6);break;
        case Side: case Under: outline(Box(-5,-5,10,9),1.5f,color,1.2f);
            if(which==Side)edge(7.5f,-4,7.5f,3);else edge(-4,6.6f,4,6.6f);break;
        case Edges: for(int i:{-1,1})path({{i*3.f,-5},{i*6.f,-5},{i*6.f,5},{i*3.f,5}});break;
        case Ledge: outline(Box(-7,-5.8f,14,11.6f),2,color,1.25f);
            edge(-6.5f,-2.2f,6.5f,-2.2f);edge(-2.5f,-2.2f,-2.5f,5.4f);
            disk(2,1.7f,1.55f,color);break;
        default:break;
        }
        g.Restore(state);
    }
};

struct Popup {
    const Config& cfg;
    const Focus& timer;
    const Stopwatch& watch;
    BeatOptions beat;
    const std::function<void(const BeatOptions&)>& onBeat;
    TerrainMenu desktop;
    terrain::Options exploration;
    terrain::AppList apps;
    struct Grant {
        menus::Track toggle,discovery,caption,marked;
        terrain::Survey status=terrain::Survey::Off;
        std::wstring previous,current;
        unsigned found=0,kinds=0,rails=0;
        bool blocked=false,automatic=false;
    } grants[interiorRows];
    menus::Track autoToggle,contrastToggle,legend;
    int drawIndex=-1;
    size_t grantsTotal=0;
    int listPage=0;
    bool debug;
    bool little, tray, saveFailed, verify;
    const Palette& theme;
    HWND window=nullptr;
    std::vector<Item> items;
    std::vector<float> lines;
    std::wstring title,digits;
    const int minutes;
    int page=0,hot=0,key=0,pressed=0,result=0;
    ULONGLONG restoredUntil=0;
    bool done=false,editing=false,selected=false,blink=true,invalid=false;
    float height=0,scale=1,entryTop=0;
    POINT origin{};
    LONG workTop=0,bottom=0,rootHeight=0;
    world::WindowPixels surface;
    // PrintWindow cannot read a DWM-cloaked ULW. Only an isolated --verify
    // instance publishes this process's own submitted alpha surface.
    struct Output {
        HANDLE section=nullptr;
        LONG* frame=nullptr;
        ~Output(){if(frame)UnmapViewOfFile(frame);if(section)CloseHandle(section);}
        void publish(const world::WindowPixels& src,int x,int y){
            constexpr DWORD maxPixels=4096*1536;
            if(!section){
                section=FrameCapture::create(L"Menu",24+maxPixels*4);
                if(section)frame=static_cast<LONG*>(MapViewOfFile(section,FILE_MAP_WRITE,0,0,0));
            }
            if(!frame||DWORD(src.width*src.height)>maxPixels)return;
            InterlockedIncrement(frame);
            frame[1]=src.width;frame[2]=src.height;frame[3]=x;frame[4]=y;frame[5]=2;
            std::memcpy(frame+6,src.pixels,src.width*src.height*4);
            InterlockedIncrement(frame);
        }
    } output;
    menus::Image ink,leaving;
    menus::Reveal reveal;
    ui::Caption captions;
    float languageHover=0,languagePress=0;
    float slide=1,sourceHeight=0,direction=1,pivotX=0,pivotY=0;
    bool closing=false,damaged=true,region=false;
    double lastFrame=0;
    size_t caret=0;

    Popup(const Config& c,const Focus& f,const Stopwatch& sw,bool zy,bool t,bool failed,int lastMinutes,bool testing,
          const std::function<void(const BeatOptions&)>& change,const TerrainMenu& terrainMenu)
        :cfg(c),timer(f),watch(sw),beat(c.beat),onBeat(change),desktop(terrainMenu),
         exploration(c.terrain),apps(terrain::appList(exploration.excluded)),debug(desktop.debug),
         little(zy),tray(t),saveFailed(failed),verify(testing),
         theme(zy?zyMenu:pruneMenu),minutes(std::clamp(lastMinutes,1,720)) {}

    int clockState() const {return little?watch.state():timer.state();}
    static double now() {
        using namespace std::chrono;
        return duration<double>(steady_clock::now().time_since_epoch()).count();
    }
    int currentSize() const {return little?cfg.zyDip:cfg.dip;}
    int originalSize() const {return little?defaultZySize:defaultSize;}
    int sizeBase() const {return little?2000:200;}
    int lower() const {return page==Sizes?minSize:1;}
    int upper() const {return page==Sizes?maxSize:720;}
    int listRows() const {return page==ExcludeApps?appRows:page==InteriorWindows?interiorRows:windowRows;}
    int listSize() const {return int(page==ExcludeApps?apps.size():desktop.snapshot.windows.size());}
    int listPages() const {return (listSize()+listRows()-1)/listRows();}
    bool offerInterior() const {
        return desktop.interior&&desktop.setInterior&&desktop.clearInterior&&desktop.interiorCount&&
               exploration.enabled&&cfg.gravity;
    }
    void syncGrants(bool snap=false) {
        const auto count=desktop.interiorCount();
        autoToggle.set(exploration.autoInterior?1.f:0.f,snap);
        contrastToggle.set(exploration.contrastEdges?1.f:0.f,snap);
        if(snap)legend.set(0,true);
        for(auto& item:items) {
            if(item.id==RevokeInterior)item.enabled=count!=0||exploration.autoInterior;
            else if(item.type==RailTool){
                // Items are ordered grant, draw, clear for each row. The two
                // tools never share a hit box with the authorization toggle.
                const bool draw=drawRailTool(item.id);
                const auto& s=grants[item.id-(draw?DrawRailBase:ClearRailsBase)];
                item.enabled=s.toggle.to>0&&(draw?
                    desktop.drawRail&&s.status!=terrain::Survey::Waiting&&s.status!=terrain::Survey::Covered:
                    desktop.clearRails&&s.rails);
            } else if(item.type==Exclusion) {
                int slot=item.id-ExcludeBase;
                auto& state=grants[slot];
                const auto& w=desktop.snapshot.windows[listPage*interiorRows+slot];
                bool on=desktop.interior(w);
                const bool automatic=on&&desktop.automatic&&desktop.automatic(w);
                unsigned found=on&&desktop.interiorFound?desktop.interiorFound(w):0;
                using Status=terrain::Survey;
                auto status=!on?Status::Off:desktop.survey?desktop.survey(w):found?Status::Ready:Status::Checking;
                unsigned kinds=found&&desktop.edgeKinds?desktop.edgeKinds(w):0;
                unsigned rails=on&&desktop.railCount?desktop.railCount(w):0;
                if(snap)state.blocked=!item.enabled;
                item.enabled=on||!state.blocked;
                if(snap||on!=item.checked||(on&&(found!=state.found||automatic!=state.automatic))||status!=state.status||
                   kinds!=state.kinds||rails!=state.rails) {
                    state.status=status;state.kinds=kinds;
                    auto label=item.hint;
                    switch(status){
                    case Status::Checking:label=L"正在确认内沿…";break;
                    case Status::Slow:label=L"响应慢，自动重试";break;
                    case Status::Waiting:label=L"窗口暂不可见";break;
                    case Status::Covered:label=L"请先露出窗口";break;
                    case Status::OutsideOnly:label=rails?L"仅手绘内沿":L"仅外框，可画边";break;
                    case Status::Incomplete:label=L"仅获部分结构";break;
                    case Status::Opaque:label=rails?L"仅手绘内沿":L"未提供内沿";break;
                    case Status::Ready:
                        if(!found)label=L"内沿暂时不可用";
                        else if(kinds){
                            label.clear();
                            auto add=[&](const wchar_t* name){if(!label.empty())label+=L" · ";label+=name;};
                            if(kinds&terrain::Rail)add(ui::language.english?L"Top":L"上沿");
                            if(kinds&(terrain::West|terrain::East))add(ui::language.english?L"Side":L"侧边");
                            if(kinds&terrain::Lip)add(ui::language.english?L"Base":L"下沿");
                        }
                        break;
                    default:break;
                    }
                    if(snap||label!=state.current){
                        state.previous=state.current;state.current=std::move(label);
                        state.caption.set(0,true);state.caption.set(1,snap);
                    }
                    state.toggle.set(on?1.f:0.f,snap);
                    state.marked.set(rails?1.f:0.f,snap);
                    state.rails=rails;
                    if(snap||on) {
                        state.automatic=automatic;
                        state.discovery.set(found>0?1.f:0.f,snap);
                        state.found=found;
                    }
                    item.checked=on;
                    redraw();
                }
            }
            if(!item.enabled) {
                if(hot==item.id)hot=0;
                if(key==item.id)key=0;
            }
        }
        if(grantsTotal!=count){grantsTotal=count;redraw();}
    }
    void composeList(float& y) {
        const bool byApp=page==ExcludeApps,consent=page==InteriorWindows;
        title=byApp?L"排除应用":consent?L"探索窗口内部":L"排除窗口";
        if(consent){
            items.push_back({Box(7,45,width-14,24),AutoInterior,L"自动跟随前台窗口",L"",Ledge,
                             Switch,false,bool(desktop.change)});
            items.push_back({Box(7,69,width-14,24),ContrastEdges,L"可见长线补识别",L"",Gaze,
                             Switch,false,bool(desktop.change)});
            y=interiorTop;
        }else y+=26;
        const int start=listPage*listRows(),count=std::min(listRows(),listSize()-start);
        const float row=byApp?rowHeight:consent?interiorHeight:44;
        if(!count) {
            items.push_back({Box(7,y,width-14,row),0,byApp?L"暂无可选应用":L"暂无可选窗口",
                             L"",None,Row,false,false});
            y+=row;
        }
        auto app=apps.begin();
        if(byApp)std::advance(app,start);
        for(int i=0;i<count;++i) {
            Item item{Box(7,y,width-14,consent?27:row),ExcludeBase+i,L"",L"",None,Exclusion,false,true};
            if(byApp) {
                item.name=app->first;
                item.checked=app->second;
                ++app;
            } else {
                const auto& w=desktop.snapshot.windows[start+i];
                const auto& r=w.rect;
                item.name=std::to_wstring(start+i+1)+L".  "+(w.app.empty()?(ui::language.english?L"Unknown app":L"未知应用"):w.app);
                item.hint=std::to_wstring(r.left)+L", "+std::to_wstring(r.top)+L"   ·   "+
                          std::to_wstring(r.width())+L" × "+std::to_wstring(r.height());
                auto found=apps.find(w.app);
                const bool inherited=found!=apps.end()&&found->second;
                const bool excluded=desktop.excluded&&desktop.excluded(w);
                if(inherited)item.hint=L"已排除整个应用";
                if(consent) {
                    item.name=w.app;
                    if(!lstrcmpiW(w.app.c_str(),L"Code.exe"))item.name=L"VS Code";
                    if(!lstrcmpiW(w.app.c_str(),L"msedge.exe"))item.name=L"Microsoft Edge";
                    if(!lstrcmpiW(w.app.c_str(),L"chrome.exe"))item.name=L"Chrome";
                    if(w.app.empty())item.name=(ui::language.english?L"Unknown app":L"未知应用");
                    if(!inherited)item.hint=(ui::language.english?L"Window ":L"窗口 ")+std::to_wstring(start+i+1)+L"    "+std::to_wstring(r.width())+L" × "+std::to_wstring(r.height());
                    if(!inherited&&excluded)item.hint=L"已排除此窗口";
                    else if(w.app.empty())item.hint=L"无法确认应用";
                    item.enabled=!inherited&&!excluded&&!w.app.empty();
                } else {
                    item.enabled=!inherited&&bool(desktop.setExcluded);
                    item.checked=inherited||excluded;
                }
            }
            if(consent&&item.name.size()>4&&!lstrcmpiW(item.name.c_str()+item.name.size()-4,L".exe"))
                item.name.resize(item.name.size()-4);
            items.push_back(std::move(item));
            if(consent){
                items.push_back({Box(116,y+28,52,24),DrawRailBase+i,L"画边",L"",None,RailTool,false,false});
                items.push_back({Box(171,y+28,44,24),ClearRailsBase+i,L"清除",L"",None,RailTool,false,false});
            }
            y+=row;
        }
        if(listPages()>1) {
            // Keep the navigation buttons stationary, including on the last page.
            y+=row*(listRows()-count)+6;
            items.push_back({Box(16,y,60,30),PreviousList,L"上一页",L"",None,Secondary,false,listPage>0});
            items.push_back({Box(152,y,60,30),NextList,L"下一页",L"",None,Secondary,false,listPage+1<listPages()});
            y+=36;
        }
        if(consent) {
            lines.push_back(y+2);
            items.push_back({Box(133,y+8,79,29),RevokeInterior,L"全部撤销",L"",None,Secondary,false,false});
            y+=40;
            syncGrants(true);
        }
    }

    void compose(int next) {
        page=next; items.clear(); lines.clear();
        hot=key=pressed=0; editing=selected=invalid=false;
        float y=49;
        lines.push_back(43);
        auto add=[&](int id,Icon ic,std::wstring name,Type type=Row,bool checked=false,
                     std::wstring hint=L"",bool enabled=true) {
            items.push_back({Box(7,y,width-14,rowHeight),id,name,hint,ic,type,checked,enabled});
            y+=rowHeight;
        };
        auto button=[&](int id,Box rect,Type type,std::wstring label=L"") {
            items.push_back({rect,id,label,L"",None,type,false,true});
        };
        auto divider=[&] { lines.push_back(y+5);y+=10; };
        switch(page) {
        case 0:
            title=little?L"zy":L"prune";
            if(desktop.fromTray||desktop.gameStay)
                add(GameStay,Home,L"游戏时留在家",Switch,desktop.gameStay);
            if(cfg.pass)add(Pass,Hand,L"恢复鼠标交互");
            if(little) add(Timer,Chrono,watch.state()==2?L"计时已暂停":L"计时");
            else add(Timer,Watch,timer.active()?(timer.state()==2?L"计时已暂停":
                    timer.rest()?L"休息中":L"专注中"):L"专注与休息");
            add(BeatPage,Pulse,L"敲击互动",Row,false,
                !beat.enabled?L"关闭":!beat.keyboard&&!beat.mouse?L"未启用输入":modes[beat.mode]);
            divider();
            add(Roam,Leaf,L"自主玩耍",Switch,cfg.roam);
            add(Top,Pin,L"保持置顶",Switch,cfg.topmost);
            add(Pause,cfg.paused?Play:Bars,cfg.paused?L"继续动画":L"暂停动画");
            add(Options,Sliders,L"交互与设置");
            divider();
            if(saveFailed)add(0,None,L"设置保存失败，请检查目录",Row,false,L"",false);
            add(Quit,Power,L"退出 Prune");
            button(Language,Box(137,8,80,27),Head);
            break;
        case BeatPage:
            title=L"敲击互动";
            for(int i=0;i<3;++i) add(FlagBase+i,flags[i].icon,flags[i].name,Switch);
            divider();
            for(int i=0;i<int(std::size(selections));++i) {
                button(SelectBase+i,Box(7,y,width-14,34),Segments,
                       selections[i].name);
                y+=34;
            }
            divider();
            add(Effects,Spark,L"互动效果");
            add(Tuning,Sliders,L"互动细调");
            divider();
            add(ResetBeat,ResetArrow,L"恢复互动默认设置");
            y+=30;
            break;
        case Effects:
            title=L"互动效果";
            for(int i=3;i<int(std::size(flags));++i) add(FlagBase+i,flags[i].icon,flags[i].name,Switch);
            y+=30;
            break;
        case Tuning:
            title=L"互动细调";
            for(int i=0;i<int(std::size(tracks));++i) {
                button(TrackBase+i,Box(7,y,width-14,47),Slider,tracks[i].name);
                y+=47;
            }
            y+=30;
            break;
        case Options:
            title=L"交互与设置";
            add(Gravity,Drop,L"重力与反弹",Switch,cfg.gravity);
            add(Follow,Gaze,L"看向附近鼠标",Switch,cfg.follow);
            add(Pass,Hand,L"鼠标穿透",Switch,cfg.pass,tray?L"托盘恢复":L"托盘不可用",tray);
            divider();
            add(Center,Crosshair,L"移到屏幕中央");
            add(Sizes,Sliders,little?L"zy 的大小":L"prune 的大小",Row,false,std::to_wstring(currentSize()));
            add(Login,Sunrise,L"开机自启动",Switch,startupEnabled(verify));
            add(TerrainPage,Hills,L"桌面探索",Row,false,exploration.enabled?L"开启":L"关闭");
            divider();
            add(GameStay,Home,L"游戏时留在家",Switch,desktop.gameStay,
                tray||verify?L"托盘恢复":L"托盘不可用",tray||verify);
            add(Reset,ResetArrow,L"重置外观与交互");
            break;
        case TerrainPage:
            title=L"桌面探索";
            for(int i=0;i<3;++i)add(TerrainFlagBase+i,terrainFlags[i].icon,terrainFlags[i].name,Switch);
            divider();
            add(Climbing,Stairs,L"zy 的攀爬范围",Row,false,
                std::to_wstring(exploration.sides+exploration.underside+exploration.screen)+L" / 3");
            add(Movement,Sliders,L"运动参数");
            add(ExcludeApps,Apps,L"排除应用",Row,false,L"长期");
            add(ExcludeWindows,Panes,L"排除窗口",Row,false,L"临时");
            divider();
            add(ShowTerrain,Grid,L"地形调试层",Switch,false,L"本次",bool(desktop.showDebug));
            add(ResetTerrainPosition,Home,L"返回默认桌面位置",Row,false,L"两只一起");
            if(offerInterior()) {
                items.push_back({Box(7,y,width-14,30),InteriorWindows,L"探索窗口内部",
                                 exploration.autoInterior?L"自动":L"手动",Ledge,Row,false,true});
                if(exploration.autonomous&&!cfg.roam)items[1].hint=L"需自主玩耍";
            }
            y+=30;
            break;
        case Climbing:
            title=L"zy 的攀爬范围";
            for(int i=3;i<int(std::size(terrainFlags));++i)
                add(TerrainFlagBase+i,terrainFlags[i].icon,terrainFlags[i].name,Switch);
            y+=30;
            break;
        case Movement:
            title=L"运动参数";
            for(int i=0;i<int(std::size(terrainTracks));++i) {
                button(TerrainTrackBase+i,Box(7,y,width-14,47),Slider,terrainTracks[i].name);
                y+=47;
            }
            divider();
            add(ResetMovement,ResetArrow,L"恢复运动默认值");
            y+=30;
            break;
        case ExcludeApps:case ExcludeWindows:case InteriorWindows:composeList(y);break;
        case Sizes: {
            title=little?L"zy 的大小":L"prune 的大小";
            y+=29;
            for(int i=0;i<int(std::size(presets));++i) {
                button(sizeBase()+presets[i],Box(16+50.f*(i%4),y,46,25),Preset,std::to_wstring(presets[i]));
                if(i%4==3)y+=30;
            }
            divider();
            entryTop=y;
            y+=32;
            button(Minus,Box(16,y,36,36),Key);
            button(Edit,Box(59,y,110,36),Input);
            button(Plus,Box(176,y,36,36),Key);
            y+=39;
            button(SizeTrack,Box(8,y,width-16,32),Slider);
            y+=38;
            button(RestoreSize,Box(16,y,84,33),Secondary,(ui::language.english?L"Reset ":L"默认 ")+std::to_wstring(originalSize()));
            button(Start,Box(108,y,104,33),Primary,L"应用大小");
            y+=40;
            break;
        }
        case Timer:
            if(little) {
                title=L"计时";
                y+=49;
                if(watch.active()) {
                    button(EndWatch,Box(16,y,78,33),Secondary,L"结束");
                    button(PauseWatch,Box(101,y,111,33),Primary,watch.state()==2?L"继续计时":L"暂停计时");
                } else button(StartWatch,Box(16,y,width-32,33),Primary,L"开始计时");
                y+=40;
                break;
            }
            title=L"专注与休息";
            if(timer.active()) {
                const bool paused=timer.state()==2;
                add(PauseFocus,paused?Play:Bars,paused?L"继续计时":L"暂停计时");
                add(EndFocus,Stop,L"结束计时");divider();
            }
            add(Focus25,Watch,L"专注 25 分钟");
            add(Focus45,Watch,L"专注 45 分钟");
            add(Break5,Leaf,L"休息 5 分钟");
            divider();
            entryTop=y;
            y+=34;
            button(Minus,Box(16,y,36,36),Key);
            button(Edit,Box(59,y,110,36),Input);
            button(Plus,Box(176,y,36,36),Key);
            y+=48;
            button(Cancel,Box(16,y,73,33),Secondary,L"取消");
            button(Start,Box(96,y,116,33),Primary,L"开始专注");
            y+=40;
            break;
        }
        if(page) {
            button(Back,Box(9,7,29,29),Head);
            button(Close,Box(width-38,7,29,29),Head);
        }
        height=y+8;
    }
    int value() const {
        int result=0;
        for(wchar_t c:digits) result=10*result+c-L'0';
        return result;
    }
    int sliderValue(int id) const {
        if(id==SizeTrack)return std::clamp(value(),minSize,maxSize);
        if(terrainSlider(id))return exploration.*terrainTracks[id-TerrainTrackBase].member;
        return beat.*tracks[id-TrackBase].member;
    }
    bool checked(const Item& item) const {
        if(flag(item.id))return beat.*flags[item.id-FlagBase].member;
        if(terrainFlag(item.id))return exploration.*terrainFlags[item.id-TerrainFlagBase].member;
        if(item.id==AutoInterior)return exploration.autoInterior;
        if(item.id==ContrastEdges)return exploration.contrastEdges;
        if(item.id==ShowTerrain)return debug;
        return item.checked;
    }
    // Show the window's position on a miniature desktop. The outline is
    // made from display and window rectangles alone, never window contents.
    void locator(Art& art,int slot,float y,Ink ink) const {
        const auto& r=desktop.snapshot.windows[listPage*interiorRows+slot].rect;
        const auto& screens=desktop.snapshot.displays;
        if(screens.empty()){art.icon(Ledge,28,y,ink);return;}
        auto bounds=screens.front().screen;
        for(const auto& d:screens){
            bounds.left=std::min(bounds.left,d.screen.left);
            bounds.right=std::max(bounds.right,d.screen.right);
            bounds.top=std::min(bounds.top,d.screen.top);
            bounds.bottom=std::max(bounds.bottom,d.screen.bottom);
        }
        float unit=std::min(26.f/std::max(1,bounds.width()),17.f/std::max(1,bounds.height()));
        float x0=28-.5f*bounds.width()*unit,y0=y-.5f*bounds.height()*unit;
        for(const auto& d:screens){
            const auto& s=d.screen;
            art.outline(Box(x0+(s.left-bounds.left)*unit,y0+(s.top-bounds.top)*unit,
                            std::max(2.f,s.width()*unit),std::max(2.f,s.height()*unit)),1,theme.track,.9f);
            int l=std::max(r.left,s.left),t=std::max(r.top,s.top);
            int w=std::min(r.right,s.right)-l,h=std::min(r.bottom,s.bottom)-t;
            if(w>0&&h>0)art.tile(Box(x0+(l-bounds.left)*unit+1,y0+(t-bounds.top)*unit+1,
                                    std::max(2.f,w*unit-2),std::max(2.f,h*unit-2)),1,ink);
        }
    }
    int hit(LPARAM lp) const {
        float x=GET_X_LPARAM(lp)/scale,y=GET_Y_LPARAM(lp)/scale;
        for(auto& item:items) if(item.enabled&&item.box.Contains(x,y)) return item.id;
        return 0;
    }
    void paintItem(Art& art,const Item& item) const {
        int id=item.id;
        auto b=item.box;
        float x=b.X+.5f*b.Width,y=b.Y+.5f*b.Height;
        bool over=(id&&id==hot)||(id&&id==key);
        const Ink fg=!item.enabled?theme.disabled:theme.text;
        const Ink accent=!item.enabled?theme.rule:(page==Timer||id==Timer)?theme.timer:theme.accent;
        const Ink hover=pressed==id?theme.pressed:theme.hover;
        if(item.type==RailTool){
            const bool draw=drawRailTool(id);
            const Grant& state=grants[id-(draw?DrawRailBase:ClearRailsBase)];
            const float t=draw?state.toggle.value():state.marked.value();
            if(t<=0)return;
            const auto base=menus::lerp32(theme.surface,theme.highlight,unsigned(state.toggle.value()*170));
            const auto mix=[&](Ink end){return menus::lerp32(base,end,unsigned(t*256));};
            const auto ink=mix(!item.enabled?theme.disabled:draw?theme.accent:theme.muted);
            const float dy=3*(1-t);
            b.Y+=dy;
            y+=dy;
            art.tile(b,7,mix(over?hover:draw?theme.field:base));
            if(key==id)art.outline(b,7,theme.text);
            if(draw){
                // The tip glides along the same edge the owner can trace.
                const float start=b.X+7,tip=start+3*t;
                art.line(start,y+5,start+10*t,y+5,ink,1.15f);
                art.line(tip,y+2,tip+6,y-4,ink,2.35f);
                art.line(tip-1.1f,y+3.1f,tip,y+2,ink);
            }
            art.text(item.name,x+(draw?7.f:0),y,11.3f,ink,StringAlignmentCenter,draw);
            return;
        }
        if(item.type==Segments) {
            const int selectedIndex=beat.*selections[id-SelectBase].member;
            art.text(item.name,17,y,item.name.size()>4?11.4f:12.7f,fg);
            art.tile(Box(segmentX,y-13,segmentWidth*3,26),7,over?hover:theme.field);
            for(int i=0;i<3;++i) {
                const float left=segmentX+i*segmentWidth;
                const bool chosen=i==selectedIndex;
                if(chosen) art.tile(Box(left+1.7f,y-11.3f,segmentWidth-3.4f,22.6f),5.5f,accent);
                art.text((id==SelectBase?modes:strengths)[i],left+segmentWidth*.5f,y,12,
                         chosen?theme.onAccent:over?theme.text:theme.muted,StringAlignmentCenter,chosen);
            }
            return;
        }
        if(item.type==Preset) {
            const bool chosen=id==sizeBase()+currentSize();
            art.tile(b,6,chosen?accent:over?hover:theme.preset);
            if(over&&chosen)art.outline(b,6,theme.text);
            art.text(item.name,x,y,13,chosen?theme.onAccent:theme.text,StringAlignmentCenter,chosen,true);
            return;
        }
        if(item.type==Slider) {
            const bool sizing=id==SizeTrack;
            const int n=sliderValue(id);
            const auto range=sliderRange(id);
            const float unit=(trackRight-trackLeft)/(range.high-range.low);
            const float knob=trackLeft+(n-range.low)*unit;
            const float normal=trackLeft+((sizing?currentSize():100)-range.low)*unit;
            const float base=sizing?y:b.Y+33;
            if(!sizing) {
                if(over)art.tile(Box(b.X,b.Y+.5f,b.Width,b.Height-1),7,theme.highlight);
                art.text(item.name,17,b.Y+13,12.9f,fg);
                art.text(std::to_wstring(n)+L"%",211,b.Y+13,12.6f,n==100&&!over?theme.muted:theme.accent,
                         StringAlignmentFar,true,true);
            }
            art.line(trackLeft,base,trackRight,base,theme.track,3.4f);
            art.line(trackLeft,base,knob,base,accent,3.4f);
            art.line(normal,base-3.2f,normal,base+3.2f,theme.muted,1.1f);
            if(over)art.disk(knob,base,8,theme.halo);
            art.disk(knob,base,5.6f,theme.surface);
            art.disk(knob,base,4.3f,over?theme.text:accent);
            return;
        }
        if(item.type==Head) {
            if(id==Language){
                menus::languageSwitch(art.g,b.X,b.Y,b.Width,b.Height,captions.position,
                    menus::ease(languageHover),menus::ease(languagePress),
                    theme.header,theme.accent,theme.text,theme.onAccent);
                return;
            }
            if(over)art.tile(b,7,hover);
            if(id==Back) art.icon(Arrow,x,y,theme.text);
            else if(id==Close) {
                art.line(x-3.6f,y-3.6f,x+3.6f,y+3.6f,theme.muted,1.35f);
                art.line(x+3.6f,y-3.6f,x-3.6f,y+3.6f,theme.muted,1.35f);
            }
            return;
        }
        if(item.type==Input) {
            art.tile(b,7,theme.field);
            art.outline(b,7,(editing||invalid)?theme.accent:over?theme.muted:theme.rule,editing?1.4f:1.f);
            const float start=x-digits.size()*5.5f;
            if(editing&&selected) art.tile(Box(start-2,b.Y+5,b.Width-2*(start-b.X)+4,26),3,theme.selection);
            for(size_t i=0;i<digits.size();++i)
                art.text(digits.substr(i,1),start+5.5f+i*11,y-.7f,18.5f,fg,StringAlignmentCenter,true,true);
            if(editing&&!selected&&blink) art.line(start+11*caret,y-10,start+11*caret,y+10,accent,1.25f);
            return;
        }
        if(item.type==Key||item.type==Primary||item.type==Secondary) {
            const bool start=item.type==Primary;
            art.tile(b,7,start?(over?theme.activeHover:accent):over?hover:theme.secondary);
            if(item.type==Key) {
                art.line(x-5,y,x+5,y,fg,1.5f);
                if(id==Plus) art.line(x,y-5,x,y+5,fg,1.5f);
            } else art.text(item.name,x,y,id==RevokeInterior?12:13,start?theme.onAccent:fg,StringAlignmentCenter,start);
            if(over&&key==id)art.outline(b,7,theme.text);
            return;
        }
        if(item.type==Exclusion&&page==InteriorWindows){
            const auto amount=grants[id-ExcludeBase].toggle.value();
            if(amount>0)art.tile(Box(b.X,b.Y,b.Width,interiorHeight-1),8,
                menus::lerp32(theme.surface,theme.highlight,unsigned(amount*170)));
        }
        if(over) art.tile(Box(b.X,b.Y+.5f,b.Width,b.Height-1),7,hover);
        if(item.icon!=None) art.icon(item.icon,25,y,!item.enabled?fg:
                                      over||id==Timer||id==Focus25?accent:theme.muted);
        if(item.type==Exclusion) {
            if(page==InteriorWindows) {
                int slot=id-ExcludeBase;
                const auto& state=grants[slot];
                float t=state.toggle.value();
                float discovered=std::max(state.discovery.value(),state.marked.value());
                const auto ink=menus::lerp32(theme.muted,theme.accent,unsigned(discovered*t*256));
                locator(art,slot,y+10*(1-t),item.enabled?ink:theme.off);
                const float held=(state.rails?57.f:36.f)+(state.automatic?31.f:0.f);
                if(t>0&&desktop.interiorFound) {
                    auto label=state.rails?(captions.en()?L"Drawn ":L"手绘 ")+std::to_wstring(state.rails)+L"/6":
                        state.found?std::to_wstring(state.found)+(captions.en()?L" total":L" 处"):
                        state.status==terrain::Survey::Checking?L"···":L"—";
                    if(state.automatic)label=state.found||state.rails?(captions.en()?L"Auto · ":L"自动 · ")+label:L"自动";
                    auto tint=menus::lerp32(over?hover:theme.surface,ink,unsigned(t*256));
                    art.text(label,178,y+3-3*t,10.5f,tint,StringAlignmentFar);
                }
                art.clipped(item.name,Box(48,b.Y+3*(1-t),134-t*held,b.Height),12.7f,fg,true);
                const auto k=state.caption.value();
                const float left=48-32*t,top=b.Y+27+3*t;
                if(k<.5f)art.clipped(state.previous,Box(left,top-5*k,164-66*t,20),10.85f,
                    menus::lerp32(theme.muted,theme.surface,unsigned(512*k)));
                else art.clipped(state.current,Box(left,top+5*(1-k),164-66*t,20),10.85f,
                    menus::lerp32(theme.surface,theme.muted,unsigned(512*(k-.5f))));
            } else if(item.hint.empty())art.clipped(item.name,Box(17,b.Y,161,b.Height),12.9f,fg,true);
            else {
                art.clipped(item.name,Box(17,b.Y+2,161,21),12.7f,fg,true);
                art.clipped(item.hint,Box(17,b.Y+22,161,19),11.3f,theme.muted);
            }
        } else art.text(item.name,item.icon==None?19:44,y,13.3f,fg);
        const bool arrow=subpage(id);
        if(arrow) {
            art.line(width-25,y-3.5f,width-21.5f,y,theme.muted,1.27f);
            art.line(width-21.5f,y,width-25,y+3.5f,theme.muted,1.27f);
        }
        if(item.type==Switch||item.type==Exclusion) {
            const bool on=checked(item);
            float t=id==AutoInterior?autoToggle.value():id==ContrastEdges?contrastToggle.value():
                page==InteriorWindows?grants[id-ExcludeBase].toggle.value():float(on);
            auto mix=[t](Ink a,Ink b){return menus::lerp32(a,b,unsigned(t*256));};
            const bool blocked=!item.enabled&&page==InteriorWindows;
            art.tile(Box(width-42,y-6.7f,24,13.4f),6.7f,mix(blocked?theme.rule:theme.off,accent));
            art.disk(width-35.2f+10.4f*t,y,4.65f,mix(blocked?theme.disabled:theme.offThumb,theme.onAccent));
            if(item.type==Exclusion)return;
        }
        if(little&&id==Timer&&watch.active()) {
            const auto label=watch.label(now());
            art.text(label,width-38,y,label.size()>8?11.5f:13.3f,theme.timer,StringAlignmentFar,true,true);
        } else if(!little&&(id==Timer||id==PauseFocus)&&timer.active()) {
            art.text(timer.label(now()),width-(arrow?38:19),y,13.3f,theme.accent,StringAlignmentFar,true,true);
        } else if(!item.hint.empty()) {
            float right=width-(arrow?38:item.type==Switch?52:19);
            art.text(item.hint,right,y,11.25f,!item.enabled?fg:theme.muted,StringAlignmentFar);
        }
    }
    int pixels(float dips) const {return int(std::lround(dips*scale));}
    void raster() {
        // Only rasterise glyphs on a content change. Movement, opacity and
        // navigation reuse native-resolution, transparent foregrounds.
        int w=pixels(width),h=pixels(height);
        if(!ink||ink->h!=h)ink=menus::layer(w,h);
        {
            Graphics g(&ink->bitmap);
            g.Clear(Color(0));
            g.ScaleTransform(scale,scale);
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            g.SetTextRenderingHint(TextRenderingHintAntiAlias);
            Art art{g,captions};
            if(!page) art.logo(little);
            art.text(title,43,21.5f,page?14.f:16.f,theme.text,StringAlignmentNear,true,!page);
            for(float y:lines) art.line(16,y,width-16,y,theme.rule,.8f);
            if(page==Sizes) {
                art.text(L"常用尺寸",16,61,12.6f,theme.text);
                art.text(L"点选即应用",width-16,61,11.5f,theme.muted,StringAlignmentFar);
                art.text(L"精细调整",16,entryTop+14,12.6f,theme.text);
                art.text(invalid?L"请输入 32–220":L"32–220",width-16,entryTop+14,
                         11.5f,invalid?theme.accent:theme.muted,StringAlignmentFar,true,!invalid);
            } else if(page==Timer&&little) {
                const wchar_t* status=watch.state()==2?L"已暂停":watch.active()?L"计时中":L"正计时";
                art.icon(Chrono,24,71,theme.timer);
                art.text(status,40,71,12.7f,theme.muted);
                art.text(watch.label(now()),width-17,70,19,theme.timer,StringAlignmentFar,true,true);
            } else if(page==Timer) {
                art.text(L"自定义专注",16,entryTop+15,12.6f,theme.text);
                art.text(invalid?L"请输入 1–720 分钟":L"1–720 分钟",width-16,entryTop+15,
                         11.5f,invalid?theme.accent:theme.muted,StringAlignmentFar);
            }
            if(page==BeatPage||page==Effects||page==Tuning) {
                const bool reset=restoredUntil>GetTickCount64();
                const wchar_t* hint=reset?L"互动已恢复默认设置":
                    !beat.enabled?L"互动已关闭，开启后应用调整":
                    !beat.keyboard&&!beat.mouse?L"请开启键盘或鼠标互动":
                    page==BeatPage?L"仅在本机响应，不记录输入内容":
                    page==Effects?L"每项效果都可独立开关":L"拖动或滚轮调整，每格 5%";
                art.text(hint,width*.5f,height-21,11.5f,reset?theme.accent:theme.muted,StringAlignmentCenter);
            }
            if((page==TerrainPage&&!offerInterior())||page==Climbing||page==Movement) {
                const bool reset=restoredUntil>GetTickCount64();
                const wchar_t* hint=reset?L"运动参数已恢复默认值":
                    page==Movement?L"拖动或滚轮调整，每格 5%":
                    page==Climbing?L"关闭攀爬后，zy 仍可行走和跳跃":
                    !exploration.enabled?L"探索已关闭，保留各项设置":
                    !cfg.gravity?L"探索需要开启「重力与反弹」":
                    exploration.autonomous&&!cfg.roam?L"自主探索还需开启「自主玩耍」":
                    L"prune 和 zy 共用这些设置";
                art.text(hint,width*.5f,height-21,11.5f,reset?theme.accent:theme.muted,StringAlignmentCenter);
            }
            if(listMenu(page)) {
                if(page==InteriorWindows) {
                    // Share one line between the privacy note and the colour
                    // key. Keep the window list stationary as previews change.
                    const float t=legend.value();
                    if(t<.5f) {
                        const bool automatic=(key?key:hot)==AutoInterior;
                        const auto note=automatic?(exploration.autoInterior?
                            L"可单独关闭窗口探索或排除应用":L"手动选择要探索的窗口"):
                            exploration.contrastEdges?L"仅在本机稀疏采样前台窗口像素":
                            L"仅使用窗口几何，不采样像素";
                        art.text(note,16,103-4*t,11.3f,
                            menus::lerp32(theme.muted,theme.surface,unsigned(512*t)));
                    } else {
                        const float y=103+4*(1-t);
                        auto tint=[&](Ink c){return menus::lerp32(theme.surface,c,unsigned(512*(t-.5f)));};
                        art.text(L"悬停预览",16,y,11.3f,tint(theme.muted));
                        art.line(76,y,87,y,tint(little?0xff318976:0xff77edc1),2.4f);
                        art.text(L"站立",92,y,11.3f,tint(theme.text));
                        art.line(128,y,139,y,tint(little?0xff9653a0:0xffeabaff),2.4f);
                        art.text(L"攀爬或悬挂",144,y,11.3f,tint(theme.text));
                    }
                    art.text(captions.en()?L"Active "+std::to_wstring(grantsTotal):L"已开启 "+std::to_wstring(grantsTotal)+L" 个窗口",16,height-25.5f,12,
                             grantsTotal?theme.accent:theme.muted);
                } else art.text(page==ExcludeApps?L"开启后排除该应用的所有窗口":L"按前后顺序排列，窗口关闭即失效",
                                16,60,11.5f,theme.muted);
                if(listPages()>1)
                    art.text(std::to_wstring(listPage+1)+L" / "+std::to_wstring(listPages()),
                             width*.5f,height-(page==InteriorWindows?69:29),12,theme.muted,StringAlignmentCenter,false,true);
            }
            for(const auto& item:items) paintItem(art,item);
        }
        damaged=false;
    }
    bool overLanguage()const{return hot==Language||key==Language;}
    bool moving() const {
        if(captions.moving()||languageHover!=float(overLanguage())||languagePress!=float(pressed==Language))return true;
        if(page==InteriorWindows&&(autoToggle.t<1||contrastToggle.t<1||legend.t<1))return true;
        if(page==InteriorWindows)for(const auto& grant:grants)
            if(grant.toggle.t<1||grant.discovery.t<1||grant.caption.t<1||grant.marked.t<1)return true;
        return reveal.motion(!closing)||slide<1;
    }
    float currentHeight() const {return menus::mix(sourceHeight,height,menus::ease(slide));}
    void foreground(DWORD* dst,int w,int h,float x=0,float y=0,float z=1){
        float t=menus::ease(slide),dx=direction*14*scale*z;
        menus::over(dst,w,h,leaving.get(),x-dx*t,y,1-menus::ease(slide/.70f),z,2);
        menus::over(dst,w,h,ink.get(),x+dx*(1-t),y,menus::ease((slide-.18f)/.82f),z,2);
    }
    void rememberPage(bool back){
        // Back/forward can be pressed while a previous transition is in flight.
        // Start the next one at the *visible* height and foreground.
        if(!moving())lastFrame=now();
        sourceHeight=currentHeight();
        if(slide<1){
            auto live=menus::layer(pixels(width),pixels(sourceHeight));
            foreground(live->data.data(),live->w,live->h);
            leaving=std::move(live);
        }else leaving=std::move(ink);
        slide=0;direction=back?-1:1;
        if(region){SetWindowRgn(window,nullptr,FALSE);region=false;}
    }
    bool submit(){
        int w=pixels(width),h=pixels(currentHeight());
        if(!surface.reserve(w,h))return false;
        if(damaged||!ink)raster();
        const float z=menus::mix(.938f,1,reveal.spread());
        const float x=(1-z)*pivotX*w,y=(1-z)*pivotY*h;
        {
            Bitmap frame(w,h,w*4,PixelFormat32bppPARGB,surface.pixels);
            Graphics g(&frame);
            g.Clear(Color(0));
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            g.SetInterpolationMode(InterpolationModeBilinear);
            g.SetPixelOffsetMode(PixelOffsetModeHalf);
            g.TranslateTransform(x,y);
            g.ScaleTransform(z,z);
            GraphicsPath path;
            rounded(path,Box(.5f,.5f,w-1.f,h-1.f),11*scale);
            SolidBrush bg(Color(theme.surface));
            g.FillPath(&bg,&path);
            Pen rim(Color(theme.rim),.9f*scale);
            g.DrawPath(&rim,&path);
        }
        foreground(reinterpret_cast<DWORD*>(surface.pixels),w,h,x,y,z);
        // Fade the panel as a single layer, including its outline and glyphs.
        // The verifier reads exactly these same premultiplied pixels.
        unsigned factor=unsigned(std::lround(256*reveal.opacity()));
        if(factor<256){
            auto* p=reinterpret_cast<DWORD*>(surface.pixels);
            for(int k=0;k<w*h;++k)p[k]=menus::fade(p[k],factor);
        }
        LONG top=std::clamp(origin.y+std::lround(pivotY*(rootHeight-h)),workTop,std::max(workTop,bottom-h));
        if(!surface.submit(window,origin.x,top))return false;
        if(verify)output.publish(surface,origin.x,top);
        if(!region&&slide==1){
            int d=pixels(23);
            HRGN clip=CreateRoundRectRgn(0,0,w+1,h+1,d,d);
            if(clip){region=SetWindowRgn(window,clip,FALSE)!=0;if(!region)DeleteObject(clip);}
        }
        return true;
    }
    void advance(){
        const double stamp=now();
        const float dt=float(std::clamp(stamp-lastFrame,0.,.032));
        if(!damaged&&(!moving()||dt<.006f))return;
        lastFrame=stamp;
        damaged|=captions.advance();
        if(languageHover!=float(overLanguage())||languagePress!=float(pressed==Language)){
            languageHover=menus::step(languageHover,overLanguage(),dt,.105f,.15f);
            languagePress=menus::step(languagePress,pressed==Language,dt,.055f,.13f);
            damaged=true;
        }
        if(page==InteriorWindows){
            damaged|=autoToggle.advance(dt);
            damaged|=contrastToggle.advance(dt);
            damaged|=legend.advance(dt);
        }
        if(page==InteriorWindows)for(auto& grant:grants) {
            damaged|=grant.toggle.advance(dt);
            damaged|=grant.discovery.advance(dt);
            damaged|=grant.caption.advance(dt);
            damaged|=grant.marked.advance(dt);
        }
        reveal.advance(!closing,dt);
        slide=menus::unit(slide+dt/.176f);
        if(slide==1)leaving.reset();
        if(!submit()){result=0;done=true;return;}
        if(closing&&reveal.phase==0)done=true;
    }

    int parentPage=0;
    void place(POINT anchor,RECT body) {
        HMONITOR monitor=MonitorFromPoint(anchor,MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{}; info.cbSize=sizeof info;
        if(!GetMonitorInfoW(monitor,&info))
            info.rcWork={0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
        const RECT r=info.rcWork;
        UINT dx=96,dy=96;
        if(FAILED(GetDpiForMonitor(monitor,MDT_EFFECTIVE_DPI,&dx,&dy)))dx=96;
        // Child pages can now be taller than the compact home page. Keep
        // the same scale and shift just enough to clear the taskbar.
        bottom=r.bottom-3;
        constexpr float tallest=interiorTop+interiorRows*interiorHeight+90;
        scale=std::min({dx/96.f,(r.right-r.left-8)/width,(r.bottom-r.top-8)/tallest});
        const int w=int(std::lround(width*scale)),h=int(std::lround(height*scale));
        const int pad=int(3*scale);
        LONG left=anchor.x+w+pad<=r.right?anchor.x+pad:anchor.x-w-pad;
        LONG top=anchor.y+h+pad<=r.bottom?anchor.y+pad:anchor.y-h-pad;
        // Keep the face visible, particularly when the opener is sitting
        // right on the taskbar. Tray clicks do not have an actor rectangle.
        if(body.bottom>body.top){
            if(body.bottom+pad+h<=bottom)top=body.bottom+pad;
            else if(body.top-pad-h>=r.top+3)top=body.top-h-pad;
            else if(body.right+pad+w<=r.right-3)left=body.right+pad;
            else if(body.left-pad-w>=r.left+3)left=body.left-pad-w;
        }
        origin={std::clamp(left,r.left+3,r.right-w-3),std::clamp(top,r.top+3,r.bottom-h-3)};
        workTop=r.top+3;rootHeight=h;
        pivotX=menus::unit(float(anchor.x-origin.x)/w);
        pivotY=menus::unit(float(anchor.y-origin.y)/h);
    }
    void redraw() {damaged=true;}
    void go(int dest) {
        rememberPage(dest==parentPage||dest==0);
        parentPage=dest==Sizes&&page==Options?Options:
                   dest==Effects||dest==Tuning?BeatPage:
                   dest==TerrainPage?Options:
                   dest==Climbing||dest==Movement||listMenu(dest)?TerrainPage:0;
        listPage=0;
        // Refresh on entry only. Reordering a list as its windows change
        // could turn a click into consent for the wrong window.
        if(listMenu(dest)){
            if(desktop.fetch)desktop.snapshot=desktop.fetch();
            auto& windows=desktop.snapshot.windows;
            windows.erase(std::remove_if(windows.begin(),windows.end(),[](const auto& w){
                return w.interior!=terrain::Interior::None;
            }),windows.end());
            apps=terrain::appList(exploration.excluded);
            for(const auto& w:desktop.snapshot.windows)
                if(terrain::validApp(w.app))apps.emplace(w.app,false);
        }
        restoredUntil=0;
        if(dest==Sizes||(dest==Timer&&!little))digits=std::to_wstring(dest==Sizes?currentSize():minutes);
        compose(dest);
        redraw();
    }
    void refreshStatus() {
        if(page!=0&&page!=Timer)return;
        // A countdown can expire mid-input. Rebuild the rows
        // without losing the user's selection, caret or validation state.
        const bool editActive=editing,selectAll=selected,error=invalid;
        const int focus=key;
        const float oldHeight=height;
        compose(page);
        editing=editActive;selected=selectAll;invalid=error;
        for(const auto& item:items)if(item.enabled&&item.id==focus)key=focus;
        if(height!=oldHeight){
            float target=height;height=oldHeight;rememberPage(false);height=target;
        }
        redraw();
    }
    void finish(int id=0) {
        if(done||closing)return;
        result=id;closing=true;
        lastFrame=now();
        if(!reveal.phase)done=true;
        if(GetCapture()==window)ReleaseCapture();
        // Keep pumping both pets until the last transparent frame.
        PostMessageW(window,WM_NULL,0,0);
    }
    void edit(bool select) {
        editing=true;selected=select;blink=true;
        key=Edit;caret=digits.size();
        redraw();
    }
    void step(int delta) {
        digits=std::to_wstring(std::clamp(value()+delta,lower(),upper()));invalid=false;
        edit(true);
    }
    void changed(bool reset=false) {
        restoredUntil=reset?GetTickCount64()+1600:0;
        if(onBeat) onBeat(beat);
        redraw();
    }
    void terrainChanged(bool reset=false) {
        restoredUntil=reset?GetTickCount64()+1600:0;
        if(desktop.change)desktop.change(exploration);
        redraw();
    }
    void turnList(int delta) {
        const int dest=listPage+delta;
        if(!listMenu(page)||dest<0||dest>=listPages())return;
        if(page==InteriorWindows)rememberPage(delta<0);
        listPage=dest;
        compose(page);
        redraw();
    }
    void toggleEntry(int id) {
        const int index=listPage*listRows()+id-ExcludeBase;
        if(index>=listSize())return;
        for(auto& item:items)if(item.id==id&&item.enabled) {
            if(page==InteriorWindows) {
                // Never authorize from a click on a row still sliding in.
                if(slide<1||reveal.phase<1)return;
                const auto& w=desktop.snapshot.windows[index];
                // The owner may have followed a different foreground window
                // since the last timer tick. Do not invert a stale switch.
                if(item.checked!=desktop.interior(w)){syncGrants();return;}
                const bool grant=!item.checked;
                desktop.setInterior(w,grant);
                syncGrants();
                if(grant&&!item.checked){
                    item.hint=L"未授权，请重开菜单";
                    auto& state=grants[id-ExcludeBase];
                    state.blocked=true;
                    state.previous=state.current;
                    state.current=item.hint;
                    state.caption.set(0,true);
                    state.caption.set(1);
                    item.enabled=false;
                    hot=key=0;
                }
                redraw();
            } else if(page==ExcludeApps) {
                auto& app=std::next(apps.begin(),index)->second;
                app=!app;
                item.checked=app;
                exploration.excluded=terrain::excludedApps(apps);
                terrainChanged();
            } else {
                const auto& w=desktop.snapshot.windows[index];
                desktop.setExcluded(w,!item.checked);
                item.checked=desktop.excluded?desktop.excluded(w):!item.checked;
                redraw();
            }
            return;
        }
    }
    void adjust(int id,int n) {
        if(terrainSlider(id)) {
            int& setting=exploration.*terrainTracks[id-TerrainTrackBase].member;
            n=std::clamp(n,minTerrainPercent,maxTerrainPercent);
            if(setting!=n){setting=n;terrainChanged();}
            return;
        }
        const bool fine=slider(id);
        int& setting=beat.*(fine?tracks[id-TrackBase].member:selections[id-SelectBase].member);
        n=fine?std::clamp(n,BeatOptions::minimum,BeatOptions::maximum):std::clamp(n,0,2);
        if(setting==n)return;
        setting=n;
        changed();
    }
    void nudge(int id,int delta) {
        if(slider(id)||terrainSlider(id))adjust(id,sliderValue(id)+delta*sliderRange(id).step);
        if(segment(id)) adjust(id,beat.*selections[id-SelectBase].member+delta);
    }
    void dragTrack(float x) {
        const auto range=sliderRange(pressed);
        const int steps=(range.high-range.low)/range.step;
        const float u=std::clamp((x-trackLeft)/(trackRight-trackLeft),0.f,1.f);
        const int n=range.low+int(std::lround(u*steps))*range.step;
        if(pressed==SizeTrack) {
            digits=std::to_wstring(n);
            invalid=false;
            edit(true);
        } else adjust(pressed,n);
    }
    void activate(int id) {
        if(id==Language){ui::language.toggle();redraw();return;}
        if(page==InteriorWindows&&(drawRailTool(id)||clearRailTool(id))){
            if(slide<1||reveal.phase<1)return;
            const bool draw=drawRailTool(id);
            const int slot=id-(draw?DrawRailBase:ClearRailsBase);
            const int index=listPage*interiorRows+slot;
            if(index>=listSize())return;
            syncGrants();
            const auto& state=grants[slot];
            if(state.toggle.value()<1||(!draw&&state.marked.value()<1))return;
            if(std::none_of(items.begin(),items.end(),
               [id](const auto& item){return item.id==id&&item.enabled;}))return;
            if(draw){
                drawIndex=index;
                finish();
            }else{
                desktop.clearRails(desktop.snapshot.windows[index]);
                syncGrants();
            }
            return;
        }
        if(subpage(id)) {go(id);return;}
        if(terrainFlag(id)) {
            auto& value=exploration.*terrainFlags[id-TerrainFlagBase].member;
            value=!value;
            terrainChanged();
            if(page==TerrainPage) {
                const int selected=key,hovered=hot;
                compose(page);key=selected;hot=hovered;
            }
            return;
        }
        if(listMenu(page)&&id>=ExcludeBase&&id<ExcludeBase+listRows()) {
            toggleEntry(id);
            return;
        }
        if(flag(id)) {
            bool& value=beat.*flags[id-FlagBase].member;
            value=!value;
            changed();
            return;
        }
        if(segment(id)) {
            adjust(id,(beat.*selections[id-SelectBase].member+1)%3);
            return;
        }
        switch(id) {
        case 0:case Close:case Cancel:finish();break;
        case Back:go(parentPage);break;
        case PreviousList:turnList(-1);break;
        case NextList:turnList(1);break;
        case AutoInterior:case ContrastEdges:
            if(slide<1||reveal.phase<1||!desktop.change)break;
            if(id==AutoInterior)exploration.autoInterior=!exploration.autoInterior;
            else exploration.contrastEdges=!exploration.contrastEdges;
            terrainChanged();
            syncGrants();
            break;
        case RevokeInterior:
            if(slide<1||reveal.phase<1||(!exploration.autoInterior&&!desktop.interiorCount()))break;
            // Stop automatic discovery first, including when the current
            // foreground window is excluded and there are no grants yet.
            exploration.autoInterior=false;
            terrainChanged();
            desktop.clearInterior();
            syncGrants();
            redraw();
            break;
        case ShowTerrain:
            debug=!debug;
            if(desktop.showDebug)desktop.showDebug(debug);
            redraw();
            break;
        case ResetMovement:
            for(const auto& track:terrainTracks)exploration.*track.member=terrain::Options{}.*track.member;
            terrainChanged(true);
            break;
        case Login:
            for(auto& item:items) if(item.id==Login) {
                const bool ok=setStartup(!item.checked,verify);
                item.checked=startupEnabled(verify);
                item.hint=ok?L"":L"更改失败";
                redraw();
                break;
            }
            break;
        case ResetBeat:beat=BeatOptions{};changed(true);break;
        case Plus:step(1);break;
        case Minus:step(-1);break;
        case Edit:edit(true);break;
        case RestoreSize:finish(sizeBase()+originalSize());break;
        case SizeTrack:edit(true);break;
        case Start:
            if(invalid||value()<lower()||value()>upper()) {invalid=true;edit(true);}
            else finish((page==Sizes?sizeBase():10000)+value());
            break;
        default:if(id>0)finish(id);
        }
    }
    void navigate(int dir) {
        int n=int(items.size()),idx=dir>0?-1:0;
        for(int i=0;i<n;++i) if(items[i].id==(key?key:hot)) idx=i;
        for(int i=0;i<n;++i) {
            idx=(idx+dir+n)%n;
            if(!items[idx].enabled)continue;
            hot=0;key=items[idx].id;
            if(key==Edit)edit(true);else editing=selected=false;
            redraw();return;
        }
    }
    void erase(bool forward) {
        if(selected) {digits.clear();caret=0;}
        else if(forward) {if(caret<digits.size())digits.erase(caret,1);}
        else if(caret>0) digits.erase(--caret,1);
        selected=invalid=false;blink=true;redraw();
    }
    void keyboard(WPARAM vk) {
        const int id=key?key:hot;
        switch(vk) {
        case VK_ESCAPE:finish();return;
        case VK_PRIOR:case VK_NEXT:turnList(vk==VK_PRIOR?-1:1);return;
        case VK_TAB:navigate(GetKeyState(VK_SHIFT)<0?-1:1);return;
        case VK_RETURN:case VK_SPACE:
            if(editing||(page==Sizes&&!id))activate(Start);
            else if(id)activate(id);else navigate(1);
            return;
        case VK_UP:case VK_DOWN:
            if(editing)step(vk==VK_UP?1:-1);
            else navigate(vk==VK_UP?-1:1);
            return;
        case VK_HOME:case VK_END:
            if(editing){caret=vk==VK_HOME?0:digits.size();selected=false;blink=true;redraw();}
            else if(slider(id)||terrainSlider(id)||segment(id))adjust(id,vk==VK_HOME?0:sliderRange(id).high);
            else {hot=key=0;navigate(vk==VK_HOME?1:-1);}
            return;
        case VK_BACK:case VK_DELETE:
            if(editing)erase(vk==VK_DELETE);
            else if(page&&vk==VK_BACK)go(parentPage);
            return;
        case VK_LEFT:case VK_RIGHT:
            if(editing) {
                if(selected)caret=vk==VK_LEFT?0:digits.size();
                else if(vk==VK_LEFT&&caret>0)--caret;
                else if(vk==VK_RIGHT&&caret<digits.size())++caret;
                selected=false;blink=true;redraw();
            } else if(id==SizeTrack)step(vk==VK_LEFT?-1:1);
            else if(slider(id)||terrainSlider(id)||segment(id))nudge(id,vk==VK_LEFT?-1:1);
            else if(page&&vk==VK_LEFT)go(parentPage);
            else if(vk==VK_RIGHT&&subpage(id))go(id);
            return;
        }
    }
    void character(wchar_t c) {
        if(c==L'退'){finish(Quit);return;}
        if(c==L'\r'||c==L'\b'||c==27){keyboard(c);return;}
        if(c==1&&editing){edit(true);return;} // Ctrl+A
        if(!editing) {
            if(c==L'g'||c==L'G'){go(TerrainPage);return;}
            if(c==L'b'||c==L'B'){go(BeatPage);return;}
            if(c==L't'||c==L'T'){go(Timer);return;}
            if(!little&&(c==L'c'||c==L'C')){go(Timer);edit(true);return;}
        }
        if((page!=Sizes&&(page!=Timer||little))||c<32)return;
        if(c>=L'０'&&c<=L'９')c=wchar_t(c-L'０'+L'0');
        if(!editing)edit(true);
        if(c<L'0'||c>L'9'){invalid=true;edit(true);return;}
        if(selected){digits.clear();caret=0;selected=false;}
        if(digits.size()<4) {
            digits.insert(caret++,1,c);
            invalid=value()>upper();
        } else invalid=true;
        blink=true;redraw();
    }
    LRESULT message(UINT msg,WPARAM wp,LPARAM lp) {
        if(closing&&((msg>=WM_MOUSEFIRST&&msg<=WM_MOUSELAST)||
           (msg>=WM_KEYFIRST&&msg<=WM_KEYLAST)||msg==WM_TIMER))return 0;
        switch(msg) {
        case WM_APP+90:return verify?(moving()||damaged):0;
        case WM_PAINT:ValidateRect(window,nullptr);return 0;
        case WM_PRINT:case WM_PRINTCLIENT:
            if(surface.dc&&wp)BitBlt(HDC(wp),0,0,surface.width,surface.height,surface.dc,0,0,SRCCOPY);
            return 0;
        case WM_ERASEBKGND:return 1;
        case WM_DESTROY:done=true;return 0;
        case WM_DISPLAYCHANGE:case WM_CANCELMODE:case WM_CLOSE:
            finish();return 0;
        case WM_ACTIVATE:
            if(LOWORD(wp)==WA_INACTIVE)finish();
            return 0;
        case WM_CAPTURECHANGED:if(HWND(lp)!=window)finish();return 0;
        case WM_MOUSEMOVE: {
            if(draggable(pressed)) {dragTrack(GET_X_LPARAM(lp)/scale);return 0;}
            int id=hit(lp);
            SetCursor(LoadCursorW(nullptr,id==Edit?IDC_IBEAM:id?IDC_HAND:IDC_ARROW));
            if(hot!=id) {hot=id;if(!editing)key=0;redraw();}
            return 0;
        }
        case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:
            if(page==InteriorWindows&&(slide<1||reveal.phase<1)){pressed=0;return 0;}
            pressed=hit(lp);key=0;
            if(draggable(pressed)) {
                hot=pressed;
                dragTrack(GET_X_LPARAM(lp)/scale);
                redraw();
                return 0;
            }
            if(!pressed) {
                // A status caption or the space between the two tools is
                // passive. Never convert an imprecise tool tap to a revoke.
                if(page==InteriorWindows&&GET_X_LPARAM(lp)>=0&&GET_X_LPARAM(lp)<pixels(width)&&
                   GET_Y_LPARAM(lp)>=pixels(interiorTop)&&
                   GET_Y_LPARAM(lp)<pixels(interiorTop+interiorRows*interiorHeight)&&
                   GET_Y_LPARAM(lp)<pixels(height))return 0;
                for(auto& item:items)
                    if(!item.enabled&&item.box.Contains(GET_X_LPARAM(lp)/scale,GET_Y_LPARAM(lp)/scale))
                        return 0;
                finish();
            }
            else {hot=pressed;redraw();}
            return 0;
        case WM_LBUTTONUP:case WM_RBUTTONUP: {
            const int id=pressed;
            const float x=GET_X_LPARAM(lp)/scale;
            if(draggable(id)) dragTrack(x);
            pressed=0;
            if(segment(id)&&hit(lp)==id&&x>=segmentX)
                adjust(id,int((x-segmentX)/segmentWidth));
            else if(id&&!draggable(id)&&hit(lp)==id)activate(id);
            redraw();return 0;
        }
        case WM_MOUSEWHEEL:
            if((page==Sizes&&!pressed)||(page==Timer&&(editing||hot==Edit||hot==Minus||hot==Plus)))
                step(GET_WHEEL_DELTA_WPARAM(wp)>0?1:-1);
            else if(!pressed&&listMenu(page))turnList(GET_WHEEL_DELTA_WPARAM(wp)>0?-1:1);
            else if(!pressed)nudge(hot?hot:key,GET_WHEEL_DELTA_WPARAM(wp)>0?1:-1);
            return 0;
        case WM_KEYDOWN:
            if(page==InteriorWindows&&(wp==VK_RETURN||wp==VK_SPACE)&&(lp&(1L<<30)))return 0;
            keyboard(wp);return 0;
        case WM_CHAR:character(wchar_t(wp));return 0;
        case WM_TIMER:
            if(page==InteriorWindows)syncGrants();
            if(restoredUntil&&GetTickCount64()>=restoredUntil) {restoredUntil=0;redraw();}
            if(editing&&!selected)blink=!blink;
            if((editing&&!selected)||(clockState()==1&&(page==0||page==Timer)))redraw();
            return 0;
        }
        return DefWindowProcW(window,msg,wp,lp);
    }
    static LRESULT CALLBACK dispatch(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
        auto* self=reinterpret_cast<Popup*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(msg==WM_NCCREATE) {
            self=static_cast<Popup*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            self->window=w;
            SetWindowLongPtrW(w,GWLP_USERDATA,LONG_PTR(self));
        }
        return self?self->message(msg,wp,lp):DefWindowProcW(w,msg,wp,lp);
    }
    int show(HWND owner,POINT anchor,RECT body,bool background,const std::function<DWORD()>& pump) {
        WNDCLASSW wc{};
        wc.lpszClassName=menuClass;wc.hInstance=GetModuleHandleW(nullptr);
        wc.lpfnWndProc=dispatch;
        wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return 0;
        compose(0);place(anchor,body);
        HWND previous=GetForegroundWindow();
        if(!CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED,menuClass,L"Prune.Menu",WS_POPUP,
            origin.x,origin.y,1,1,owner,nullptr,wc.hInstance,this))return 0;
        // Install a transparent frame before the HWND can ever be seen.
        if(!submit()){DestroyWindow(window);return 0;}
        if(background) omitFromDesktop(window);
        ShowWindow(window,SW_SHOWNOACTIVATE);
        if(!background) {
            SetForegroundWindow(window);
            if(GetForegroundWindow()==window) SetFocus(window);
            SetCapture(window);
        }
        SetTimer(window,1,500,nullptr);
        UpdateWindow(window);
        HANDLE clock=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                             TIMER_MODIFY_STATE|SYNCHRONIZE);
        lastFrame=now();
        int state=clockState();
        auto alive=[&]{return !done&&IsWindow(window)&&IsWindow(owner);};
        while(alive()) {
            MSG msg{};
            // Bound each batch so continuous input cannot starve a frame.
            for(int n=0;n<64&&alive()&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);++n) {
                if(msg.message==WM_QUIT) {
                    PostQuitMessage(int(msg.wParam));
                    done=true;result=0;break;
                }
                if(msg.hwnd==owner&&msg.message==WM_CANCELMODE)finish();
                // Do not turn a keydown into a second command on the next page.
                if(msg.hwnd!=window||msg.message!=WM_KEYDOWN||msg.wParam>VK_SPACE)
                    TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if(!alive())break;
            DWORD delay=pump();
            if(!alive())break;
            if(desktop.preview) {
                const terrain::WindowInfo* target=nullptr;
                if(!closing&&page==InteriorWindows&&slide>=1) {
                    int id=key?key:hot;
                    int slot=id-(drawRailTool(id)?DrawRailBase:clearRailTool(id)?ClearRailsBase:ExcludeBase);
                    int index=listPage*interiorRows+slot;
                    if(slot>=0&&slot<interiorRows&&index<int(desktop.snapshot.windows.size()))
                        target=&desktop.snapshot.windows[index];
                }
                if(page==InteriorWindows&&!closing)legend.set(target?1.f:0.f);
                if(desktop.preview(window,target))delay=std::min<DWORD>(delay,16);
            }
            if(!closing&&clockState()!=state) {
                state=clockState();
                refreshStatus();
                if(!alive())break;
            }
            advance();
            if(!alive())break;
            // Schedule against submission time. A full redraw must not be
            // followed by an extra Windows coarse-timer tick.
            double until=std::max<DWORD>(delay,1)*.001;
            if(moving())until=std::min(until,lastFrame+1./120-now());
            if(until<=0)continue;
            bool precise=false;
            if(clock&&until<.04){
                LARGE_INTEGER due{};
                due.QuadPart=-std::max<LONGLONG>(1,LONGLONG(until*1e7));
                precise=SetWaitableTimer(clock,&due,0,nullptr,nullptr,FALSE)!=FALSE;
            }
            DWORD timeout=precise?INFINITE:DWORD(std::min<double>(INFINITE,std::ceil(until*1000)));
            if(MsgWaitForMultipleObjectsEx(precise?1:0,precise?&clock:nullptr,timeout,
                                          QS_ALLINPUT,MWMO_INPUTAVAILABLE)==WAIT_FAILED)break;
        }
        if(clock)CloseHandle(clock);
        done=true;
        if(GetCapture()==window)ReleaseCapture();
        if(GetForegroundWindow()==window&&previous&&IsWindow(previous))
            SetForegroundWindow(previous);
        if(IsWindow(window))DestroyWindow(window);
        if(drawIndex>=0&&closing&&reveal.phase==0&&IsWindow(owner)&&int(desktop.snapshot.windows.size())>drawIndex){
            const auto& target=desktop.snapshot.windows[drawIndex];
            if(desktop.interior(target))desktop.drawRail(target);
        }
        return result;
    }
};
} // namespace

int showMenu(HWND owner,POINT at,const Config& cfg,const Focus& timer,const Stopwatch& watch,
             bool little,bool tray,bool saveFailed,int minutes,
             bool verify,const std::function<DWORD()>& pump,
             const std::function<void(const BeatOptions&)>& onBeat,const TerrainMenu& terrainMenu,RECT actorBounds) {
    Popup popup(cfg,timer,watch,little,tray,saveFailed,minutes,verify,onBeat,terrainMenu);
    return popup.show(owner,at,actorBounds,backgroundTest(verify),pump);
}
} // namespace prune
