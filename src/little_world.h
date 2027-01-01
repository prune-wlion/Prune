#pragma once
#include "world_travel.h"
#include "world_memory.h"
#include "world_life.h"
#include "room.h"
#include "expression_score.h"
#include "home_attention.h"
#include "door_gestures.h"
#include "renderer.h"
#include "vine_fall.h"
#include "nest_handle.h"
#include "nest_menu.h"
namespace prune::world {
enum Page{House,Options=2};
struct Engine{
    State s;
    Nest n;
    WorldSave storage;
    Room room;
    Transit transit;
    WorldLife life;
    faces::Actor feelings[2];
    HomeAttention notice;
    CeilingLook ceiling[2];
    Renderer* main=nullptr;
    Renderer stage,porchStage,plantStage;
    vine::Scatter petals;
    Pendant pendant;
    struct BodySample { Point point{};float width=0,height=0; } sampled[2];
    bool pinkDoor=false;
    float bail=0,bailRate=0,lastVelocity=0;
    void drawVine(float travel,bool visiting);
    sculpt::Mesh shell,furnitureScene,foreground,porch,leafMesh,empty;
    unsigned generation=0,roomDraws=0;
    int shellKey=-1;
    float openDoor=0;
    life::Life* lives=nullptr;
    Clock clock;
    int page=House,who=0;
    NestMenu panel;
    bool carrying=false;
    int carry=-1;
    float grabX=0,grabY=0;
    int manual=0,seen=0;
    int pending[2]{-1,-1};
    bool enabled=false,saving=false,test=false,halt=false,muted=false;
    double timeSave=0,clockAt=0,toastUntil=0,simulation=0;
    float animation=0,touch[2]{};
    struct Response {
        float lookX=0,lookY=0,pressure=0,hand=0,arrive=0,attention=0;
    } response[2];
    struct Greeting {
        PeekLook look;
        int waiting=0,id=-1;
        int last[3]={-1,-1,-1};
        unsigned bag[3]={},seed=0;
        double deadline=0;
        float age=0,swing=0;
        bool forced=false;
    } greeting;
    void greet(float dt);
    bool startGreet(int id,bool forced);
    void endGreet();
    int previousInvitation=0;
    void react(float dt);
    std::wstring toast;
    std::function<void()> wake;
    std::function<void(int,POINT)> menu;
    std::function<bool(int,int,int,int)> transfer;
    bool drop(int i,int px,int py,int cx,int cy,int height);
    int hit(float x,float y)const;
    bool init(HWND,Renderer&,life::Life&,bool verify,Monitor);
    void save();
    void close();
    void setPage(int page);
    void go(int mask,bool inside);
    void tell(std::wstring label,float duration=2.7f);
    void tick(float dt,Monitor primary,bool focus,bool busy,bool fullscreen,bool automatic,bool paused);
    void advance(float dt,int i,Placement&,int dip,Monitor primary,terrain::Ride&,const terrain::Snapshot&,const terrain::Graph&,const terrain::Options&);
    void present(float dt);
    int reserved()const;
    bool hidden(int i)const{return enabled&&Transit::home(s.pet[i]);}
    bool hot()const;
    void press(Pointer what,float x,float y);
    void settings(int action);
    void paint(Gdiplus::Graphics&,int);
    NestActor body(int i,Pose& pose);
    void drawHome(Gdiplus::Graphics&);
    void invite(bool accepted);
    // Temporary shelter never becomes a permanent relocation in the save.
    bool sheltered=false;
    unsigned backOutside=0;
    double leaveAt=0;
    void shelter(bool on);
    void reset();
    void pointerRelease();
    int fps()const;
};
}
