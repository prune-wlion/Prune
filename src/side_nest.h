#pragma once
#include "world_clock.h"
#include "vine_pull.h"
#include "edge_door.h"
#include "placement.h"
#include "capture.h"
#include <objidl.h>
#include <gdiplus.h>
#include <functional>
namespace prune::world {
namespace gfx {
namespace gd=Gdiplus;
using Ink=unsigned;
constexpr Ink ink=0xff443347,muted=0xff7c6970,green=0xff426854,sand=0xfffff9ef,peach=0xfff4b195,plum=0xff613b60;
void box(gd::Graphics&,float x,float y,float w,float h,float r,Ink fill,Ink edge=0,float stroke=1);
void line(gd::Graphics&,float x,float y,float xx,float yy,float w,Ink color);
void dot(gd::Graphics&,float x,float y,float radius,Ink color);
void text(gd::Graphics&,std::wstring s,float x,float y,float w,float h,float size,Ink color=ink,bool bold=false,int align=1);
void leaf(gd::Graphics&,float x,float y,float size,Ink color);
void setup(gd::Graphics&);
}
enum Pointer { Press, MovePointer, Release, Wheel, Right, Dismiss, Shortcut };
struct WindowPixels{
    int width=0,height=0;
    HDC dc=nullptr;
    HGDIOBJ old=nullptr;
    HBITMAP image=nullptr;
    BYTE* pixels=nullptr;
    ~WindowPixels();
    void clear();
    bool reserve(int w,int h);
    bool submit(HWND w,int left,int top,BYTE opacity=255,int cropWidth=0,int source=0);
};
struct Nest {
    HWND hwnd=nullptr;
    Bounds rect;
    Drawer drawer;
    VinePull pull;
    POINT sample{-100000,-100000}; // virtual desktop pointer in --verify only
    bool freezeVine=false;
    float strike=0,weightX=0,weightY=0,rateX=0,rateY=0,oldVX=0,oldVY=0;
    float flowers=0,pluck=0,heldAge=0;
    unsigned shedFrame=0;
    bool stripped=false;
    bool responding()const{return strike>0||std::abs(weightX)+std::abs(weightY)+std::abs(rateX)+std::abs(rateY)>.004f;}
    void dynamics(float dt,int x,int y);
    bool ringHit(int px,int py)const{
        return !drawer.level&&!drawer.held&&!edgeReach&&!peeking&&
            pull.hit((leftDock()?px:visibleWidth-px)/dragUnit,py/dragUnit);
    }
    int cropWidth()const{
        return std::clamp(int(std::lround((drawer.width+pull.apron(drawer.width))*dragUnit)),1,rect.w);
    }
    WindowPixels surface;
    State* state=nullptr;
    std::function<void(Pointer,float,float)> input;
    std::function<void()> wake;
    std::function<void(Gdiplus::Graphics&,int)> paint;
    std::function<void()> cancel;
    bool verify=false,dirty=true,revealed=false,pressed=false,escape=false,hidden=false;
    int axis=0,startY=0,startTop=0,pixelY=0,pixelHint=-1;
    float inertia=0,swayRate=0,priorWidth=gripWidth;
    double lastSlide=0,cursorAt=-20;
    Point cursor,cursorDrag;
    // Physical desktop coordinates. Drag deltas remain global as the HWND moves.
    Monitor screen{};
    bool petMenuOpen=false,editLock=false,bodyDrag=false,rotating=false,turned=false,returning=false;
    int hintLeft=0,hintTop=0,xPercent=-1,yPercent=-1;
    int startLeft=0,grabPX=0,grabPY=0,dragLeft=0,dragTop=0;
    int slideFrom=0,slideTo=0,orbitX=0,orbitY=0,corner=-1,queued=-1;
    float snap=0,yawRate=0,orbitYaw=0,recentAngle=0,goalYaw=0;
    float orbitPitch=0,pitchRate=0,edgeReach=0;
    double lastOrbit=0,resetAt=0;
    bool leftDock()const{return state&&(state->prefs.docking?state->prefs.docking:state->prefs.lastDock)<0;}
    int inset()const{return leftDock()?surface.width-visibleWidth:0;}
    bool floating()const{return state&&!state->prefs.docking;}
    bool turning()const;
    void endMove(bool cancelled=false);
    void turn(float dt);
    void fold(int value,bool user);
    void resetAngle(float degrees=0);
    int cornerAt(float x,float y)const;
    void followDrag();
    std::function<void()> moved;
    bool shortcutReady=false;
    float dpi=1;
    int right=0,top=0,bottom=0,hotkey=-1;
    int view=0,left=0,origin=0,visibleWidth=0,refresh=60;
    float dragUnit=1;
    int residentDip[2]={48,39};
    EdgeDoor leaf;
    bool peeking=false;
    EdgeDoor doorAt(bool zy,float height)const{
        return EdgeDoor::make(leftDock(),leftDock()?screen.left:screen.right,
                              origin+410*scale,height,zy,rect.w);
    }
    double nextPaint=0,rateCheck=-1;
    bool haveFrame=false,wasSliding=false;
    float scale=1;
    double last=-1;
    HANDLE output=nullptr;
    LONG* mapping=nullptr;
    ~Nest();
    bool init(State&,HWND parent,bool test);
    void close();
    void shortcut();
    int renderSide=0;
    void fit(Monitor m,float visualWidth=0);
    void set(int level,bool user=true);
    Point port()const;
    void update(float dt,bool suppress,bool motion,int hz=60);
    bool enableCapture();
    void publish();
    static LRESULT CALLBACK proc(HWND,UINT,WPARAM,LPARAM);
};
}
