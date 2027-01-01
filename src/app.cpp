#include "config.h"
#include "ui_language.h"
#include "startup.h"
#include "motion.h"
#include "gait_styles.h"
#include "expression_score.h"
#include "placement.h"
#include "renderer.h"
#include "friends.h"
#include "performance.h"
#include "focus.h"
#include "menu.h"
#include "effect.h"
#include "platform_play.h"
#include "secret.h"
#include "sketch_director.h"
#include "beat.h"
#include "response_motion.h"
#include "neighbor_tap.h"
#include "ripple.h"
#include "octopus.h"
#include "life_lab.h"
#include "life_view.h"
#include "terrain_win.h"
#include "game_presence.h"
#include "rail_preview.h"
#include "mark_rail.h"
#include "terrain_view.h"
#include "exploration.h"
#include "little_world.h"
#include "nest_camera.h"
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cwchar>
#include <stdexcept>
#include <exception>

using namespace prune;
namespace {
constexpr wchar_t windowClass[]=L"Prune.Pet.1";
constexpr UINT trayEvent=WM_APP+1, restoreInput=WM_APP+2, meter=WM_APP+81;
constexpr UINT saveTimer=1, shellTimer=2;
enum Command {Top=101,Pause,Pass,Center,Follow,Quit,Reset,Gravity,Orb,Toss,
    Friend,Roam,Spin,Chase,Greet,SleepBoth,WakeBoth,Recall,Visit,
    Rally=125,Peek,RestBoth,Mirror=130,Duet,SizeBase=200,Play=500};
double seconds() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}
struct Clip { POINT client,screen; };
Clip coordinates(HWND w,LPARAM lp) {
    POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
    Clip c{pt,pt};
    ClientToScreen(w,&c.screen);
    return c;
}
BOOL CALLBACK readMonitor(HMONITOR monitor,HDC,LPRECT,LPARAM data) {
    MONITORINFO info{};
    info.cbSize=sizeof info;
    if (!GetMonitorInfoW(monitor,&info)) return TRUE;
    auto &screens=*reinterpret_cast<std::vector<Monitor>*>(data);
    const RECT& r=info.rcWork;
    UINT dx=96,dy=96;
    if (FAILED(GetDpiForMonitor(monitor,MDT_EFFECTIVE_DPI,&dx,&dy))) dx=96;
    Monitor m{int(r.left),int(r.top),int(r.right),int(r.bottom),int(dx)};
    if (info.dwFlags&MONITORINFOF_PRIMARY) screens.insert(screens.begin(),m);
    else screens.push_back(m);
    return TRUE;
}
// The edge may border another live display. Clip the two independent
// layered windows to the entrance plane as they cross into the room.
void clipAtDoor(const Frame& f,int x,const world::EdgeDoor& door,float recess=0){
    if(!door.span)return;
    const int cut=std::clamp(int(std::round(door.x(recess)))-x,0,f.width);
    const int first=door.out>0?0:cut,stop=door.out>0?cut:f.width;
    if(first==stop)return;
    for(int y=0;y<f.height;++y)
        std::fill(f.pixels+y*f.width+first,f.pixels+y*f.width+stop,0u);
}
struct Actor : Character {
    HWND hwnd=nullptr;
    Renderer gpu;
    FrameCapture liveFrames;
    Pose submitted;
    GroundRoll groundRoll;
    GaitStyles walks;
    faces::Actor feelings;
    bool groundStyle=false;
    OrbPoint ball;
    bool drawsBall=false,composed=false;
    Blocker mask() {
        return {&gpu,&submitted,float(drawnX),float(drawnY-seatRise),float(renderedSize),little,drawsBall,ball};
    }
    bool pressed=false,dragging=false,touchOrb=false;
    float contactWeight=0,contactSide=0;
    reaction::Touch finger;
    bool gathering=false;
    int landings=0,renderedSize=0,rearFrames=0;
    double lastMove=0,lastDraw=0;
    int drawnX=0,drawnY=0,seatRise=0;
    unsigned long frames=0;
    bool queuedLayer=false;
    int queuedCut=INT_MAX;
    const world::Journey* queuedPath=nullptr;
    POINT start{},last{};
    void present(const Config& cfg,bool passing=false,const Friendship* show=nullptr,int side=0,Actor* fruit=nullptr,
                 const world::Journey* path=nullptr,int hideBelow=INT_MAX,const platform::Frame* play=nullptr) {
        Pose p=show?submitted:pose();
        if(!show)ball=orbit.point();
        bool scene=show&&show->scene==Friendship::Secret&&show->stage==2;
        if(scene)secretPose(show->secret,show->time,little,side,p,show->orbWipe,cfg.orb);
        if(!little&&!scene) {
            p.roll+=groundRoll.value();
            if(pos.rolling())p.lift=0;
        }
        if(!little && !scene && cfg.gravity && (bounce.spinning()||groundRoll.value()!=0||composed) && !pos.dragging()) {
            // Roll changes the plum's effective height. Blend in the actual
            // support point at the floor without steering its rotation.
            const float gap=float(pos.floorY()-pos.y())/pos.height()+p.lift;
            const float contact=std::clamp(1-gap/.18f,0.f,1.f);
            if(contact>0) p.lift-=gpu.floorGap(p)*contact*contact*(3-2*contact);
        }
        if(play&&!little)play->fitOrb(p,ball);
        submitted=p;
        drawsBall=cfg.orb&&!passing&&!(scene&&show->secret==11&&directingOrb(show->time));
        if (std::cos(p.yaw)<-.5f) ++rearFrames;
        Blocker front{};
        const bool touch=little&&fruit&&scene&&show->secret==11&&!show->orbWipe&&show->time>=5.05f;
        if(touch){
            front=fruit->mask();
            front.cx-=pos.x();front.cy-=pos.y();
        }
        if(queuedLayer)gpu.deferNextRead();
        const auto& f=little&&path&&path->atEdge()&&path->mount!=0?
                        gpu.attached(p,pos.height(),clock,energy,path->mount):
                        little?gpu.octopus(p,pos.height(),clock,energy,groundStyle?walks.drive(gait,stride):gait,stride,touch?&front:nullptr):
                        gpu.render(p,pos.height(),drawsBall,ball);
        if(queuedLayer){queuedCut=hideBelow;queuedPath=path;return;}
        publish(f,path,hideBelow);
    }
    void finishLayer(){
        if(!queuedLayer)return;
        queuedLayer=false;
        publish(gpu.finishRead(),queuedPath,queuedCut);
        queuedPath=nullptr;
    }
    void publish(const Frame& f,const world::Journey* path,int hideBelow){
        SIZE dimensions{f.width,f.height};
        POINT dst{pos.x()-f.cx,pos.y()-seatRise-f.cy},src{};
        if(hideBelow!=INT_MAX){
            // The page is behind our layered window. Cut at the measured
            // card edge so hit testing and the visible silhouette agree.
            const int row=std::clamp(hideBelow-int(dst.y),0,f.height);
            std::fill(f.pixels+row*f.width,f.pixels+f.height*f.width,0u);
        }
        if(path&&path->atEdge()){
            // The plank swings behind the passing pet. Only the fixed
            // opening can hide it, never a moving cut down the door face.
            clipAtDoor(f,dst.x,path->leaf);
        }
        BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        if (!UpdateLayeredWindow(hwnd,nullptr,&dst,&dimensions,HDC(f.dc),&src,0,&blend,ULW_ALPHA))
            throw std::runtime_error("UpdateLayeredWindow failed");
        liveFrames.write(f.pixels,f.width,f.height,1);
        ++frames;renderedSize=pos.height();
        drawnX=pos.x();drawnY=pos.y();lastDraw=seconds();
    }
    bool shift(bool keepSeat=false) {
        if(!keepSeat)seatRise=0;
        const auto& f=gpu.frame();
        if(!SetWindowPos(hwnd,nullptr,pos.x()-f.cx,pos.y()-seatRise-f.cy,0,0,
                         SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE))return false;
        drawnX=pos.x();drawnY=pos.y();
        return true;
    }
    bool active() const {return finger.adapt>0||finger.charge>.001f||finger.pull>.002f||finger.after<.61f||feelings.take.active()||walks.id()>=0||pos.moving()||bounce.active()||motion.lively()||(little&&bean.active());}
    void animate(const Config& cfg,float dt,POINT pt,bool track,bool quiet,double now,bool game,const terrain::Ride& ride,bool crossing) {
        sleepTick();
        const float target=pressed&&!dragging&&!asleep()&&!cfg.paused?1.f:0.f;
        contactWeight+=(target-contactWeight)*-std::expm1(-(target?31.f:21.f)*dt);
        float oldSpeed=pos.vx();
        const int oldX=pos.x();
        const bool rolling=pos.rolling();
        pos.tick(dt);
        if(!little) {
            const float radius=rolling?.5f-gpu.floorGap(submitted):.5f;
            groundRoll.tick(dt,ride.bound?float(ride.rollDistance):rolling?pos.x()-oldX:0,float(pos.height()),radius,pos.rolling(),
                            !pos.grounded()||pos.dragging());
        }
        if (pos.impact()>0) ++landings;
        float h=float(pos.height()), x=0,y=0;
        bool nearby=false;
        if (track&&!pressed&&!asleep()) {
            x=(pt.x-pos.x())/(h*1.38f);y=(pos.y()-pt.y)/(h*1.38f);
            float dist=std::hypot(x,y);
            nearby=dist<2;
            float falloff=std::clamp(2.f-dist,0.f,1.f);
            x*=falloff;y*=falloff;
        }
        bool fresh=dragging&&now-lastMove<.1;
        finger.tick(dt,pressed,touchOrb,gathering,dragging,fresh?pos.vx()/h:0,fresh?pos.vy()/h:0);
        if(little)bean.heldEffort=dragging?std::max(finger.force,1-reaction::ease(finger.hold/.22f)):1;
        if (!little) {
            if (cfg.orb) orbit.tick(dt,asleep()||quiet,
                  pos.moving()||motion.action()==Action::Happy||motion.action()==Action::Click);
            auto ball=orbit.point();
            motion.orb(ball.x/orbX,ball.y,cfg.orb&&ball.inView()&&!quiet&&!game);
        } else {
            const int wall=pos.clingSide();
            float velocity=wall?-wall*pos.vy()/h:pos.grounded()?pos.vx()/h:0;
            if(ride.gripping())velocity=float((std::cos(ride.turn)*pos.vx()-std::sin(ride.turn)*pos.vy())/h);
            float target=std::clamp(velocity/1.18f,-1.f,1.f);
            if(wall)target*=pos.vy()>0?.28f:.93f;
            gait+=(target-gait)*(1-std::exp(-11*dt));
            if(pos.grounded()||wall){
                float speed=wall?std::abs(velocity)*(pos.vy()>0?.37f:1.f):
                    .5f*(std::abs(oldSpeed/h)+std::abs(velocity));
                // Lengthen the stroke on long trips rather than churning.
                float cycles=std::min(2.65f,speed/.88f);
                stride=std::fmod(stride+dt*6.2831853f*cycles,6.2831853f);
            }
            const float level=asleep()?.025f:quiet?.12f:motion.action()==Action::Happy?
                              .98f:motion.lively()?.5f:.32f;
            energy+=(level-energy)*(1-std::exp(-5*dt));
            energy=std::max(energy,catchBall);
            clock=std::fmod(clock+dt*(.5f+energy),10000.f);
        }
        // Intent selection lives above the motor layer. Breathing, gaze,
        // spontaneous sleep and blinks still keep their own clocks.
        motion.quiet(true);
        motion.tick(dt,x,y,nearby,fresh?pos.vx()/h:0,fresh?-pos.vy()/h:0);
        if(little) beanTick(dt,nearby,quiet,game);
        else sleepTick();
        if(crossing){bounce={};return;}
        bounce.spin(!little&&cfg.spin);
        bounce.tick(pos,cfg.gravity,dt,!little&&motion.action()==Action::Jump&&motion.pose().lift>0);
    }
};

struct Pet : Actor {
    HICON icon=nullptr;
    UINT shellRestart=RegisterWindowMessageW(L"TaskbarCreated");
    Config cfg;
    Actor zy;
    Friendship friends;
    life::Life lives;
    sketch::Director sketches;
    life::View observer;
    terrain::Desktop desktop;
    RailPicker picker;
    terrain::WindowInfo markTarget{};
    terrain::Graph map,spare;
    double lastSupport[2]{},nextCarry=0;
    terrain::View terrainView;
    terrain::RailPreview railPreview;
    terrain::Exploration explore;
    struct Courtesy {double wait=0,next=0;bool nearby=false;} courtesy[2];
    bool observing=false,terrainProbe=false,fullscreen=false,monitorDirty=false,forceTerrain=false;
    GamePresence games;
    bool gameStay=false,manualStay=false;
    int gameSample=0;
    bool useTerrain()const{
        return !gameStay&&cfg.gravity&&cfg.terrain.enabled&&(!verify||terrainProbe);
    }
    void refreshTerrain(bool force=false){
        if(gameStay)return;
        bool enabled=useTerrain()||terrainView.enabled;
        if(!enabled&&!force){
            if(observing){
                // With terrain off, keep only the destroy listener lifetime
                // needed to expire temporary exclusions. No background scans.
                if(!menuOpen&&!desktop.hasExclusions()){desktop.stop();observing=false;}
                terrainView.close();fullscreen=false;
            }
            if(explore.p.bound||explore.z.bound)explore.reset(world());
            zy.pos.allowScreenGrip(true);
            return;
        }
        if(!observing){desktop.start();observing=true;force=true;}
        const bool rebuild=force||monitorDirty||forceTerrain;
        const auto active=useTerrain()&&!verify&&cfg.terrain.autoInterior?
            reinterpret_cast<terrain::Window>(GetForegroundWindow()):0;
        if(!desktop.poll(cfg.terrain,rebuild,active)&&!rebuild)return;
        monitorDirty=forceTerrain=false;
        const auto& s=desktop.snapshot();
        if(s.displays.empty())return;
        const bool avoid=useTerrain()&&cfg.terrain.avoidFullscreen&&
            std::any_of(s.displays.begin(),s.displays.end(),[&](auto& d){
                return d.fullscreen&&(d.screen.contains(pos.x(),pos.y())||d.screen.contains(zy.pos.x(),zy.pos.y()));
            });
        if(avoid&&!fullscreen)clearBeats();
        fullscreen=avoid;
        std::vector<Monitor> updated;
        for(auto& d:s.displays)updated.push_back({d.work.left,d.work.top,d.work.right,d.work.bottom,d.dpi});
        if(!std::equal(updated.begin(),updated.end(),displays.begin(),displays.end(),[](auto& a,auto& b){
            return a.left==b.left&&a.top==b.top&&a.right==b.right&&a.bottom==b.bottom&&a.dpi==b.dpi;
        })){
            displays=updated;
            pos.screens(displays);zy.pos.screens(displays);ripple.screens(displays);
        }
        auto& fresh=spare;
        if(cfg.terrain.avoidFullscreen)fresh.build(s);
        else{
            auto all=s;
            for(auto& d:all.displays)d.fullscreen=false;
            fresh.build(all);
        }
        const bool same=std::equal(map.surfaces.begin(),map.surfaces.end(),fresh.surfaces.begin(),fresh.surfaces.end(),
            [](auto& a,auto& b){
                return a.hwnd==b.hwnd&&a.generation==b.generation&&a.kind==b.kind&&a.display==b.display&&
                   a.a.x==b.a.x&&a.a.y==b.a.y&&a.b.x==b.b.x&&a.b.y==b.b.y;
            });
        std::swap(map,fresh);
        if(!same)for(auto& a:explore.agent)a.dirty=true;
        for(int i:{0,1}){
            Placement& at=i?zy.pos:pos;
            if(!useTerrain())explore[i].cancel(at);
            else if(!same||!at.projected()||(explore[i].bound&&explore[i].foot.owner)){
                auto& ride=explore[i];
                const auto before=ride.foot.point;
                const double now=seconds();
                const bool canMove=cfg.roam&&!cfg.paused&&!fullscreen&&!focus.active()&&
                    !(house.reserved()&(1<<i))&&!(i?zy:mainPet()).wantsSleep();
                ride.refresh(at,s,map,cfg.terrain,&fresh,now-lastSupport[i],canMove);
                if(ride.foot.point.x!=before.x||ride.foot.point.y!=before.y)lastSupport[i]=now;
            }
        }
    }
    terrain::Snapshot menuSnapshot(){
        if(verify&&!terrainProbe)return {};
        refreshTerrain(true);
        auto snapshot=desktop.snapshot();
        auto& list=snapshot.windows;
        list.erase(std::remove_if(list.begin(),list.end(),[&](const auto& w){
            return w.interior!=terrain::Interior::None||!desktop.candidate(w.hwnd);
        }),list.end());
        return snapshot;
    }
    TerrainMenu terrainMenu(bool pink,bool fromTray){
        return {{},terrainView.enabled,
            [this](const terrain::Options& value){
                const auto& before=cfg.terrain;
                forceTerrain|=before.avoidFullscreen!=value.avoidFullscreen||before.enabled!=value.enabled;
                const bool changed=before.climb!=value.climb||before.speed!=value.speed||before.jump!=value.jump||
                    before.gravity!=value.gravity||before.sides!=value.sides||before.screen!=value.screen||
                    before.underside!=value.underside;
                if(changed)for(int i:{0,1}){
                    auto& ride=explore[i];
                    if(!ride.routing()||ride.flight()||ride.move()==2)continue;
                    ride.stop();ride.reroute=true;ride.retry=.12;
                }
                if(!value.enabled)desktop.clearInterior();
                cfg.terrain=value;dirty();nextFrame=0;
            },
            [this](bool on){terrainView.enabled=on;nextFrame=0;},
            [this](const auto& w){return desktop.excluded(w.hwnd);},
            [this](const auto& w,bool on){desktop.exclude(w.hwnd,on,w.generation);nextFrame=0;},
            [this](){return menuSnapshot();},
            [this](const auto& w){return desktop.interior(w);},
            [this](const auto& w,bool on){
                if(!on||useTerrain())desktop.authorize(w,on);
                nextFrame=0;
            },
            [this](){desktop.clearInterior();nextFrame=0;},
            [this](){return desktop.interiorCount();},
            [this](const auto& w){
                unsigned count=0;
                for(const auto& part:desktop.snapshot().windows)if(part.host==w.hwnd&&part.interior!=terrain::Interior::Marked&&
                    std::any_of(map.surfaces.begin(),map.surfaces.end(),[&](auto& edge){return edge.hwnd==part.hwnd;}))++count;
                return count;
            },[this](const auto& w){return desktop.survey(w);},
            [this](const auto& w){
                unsigned mask=0;
                for(const auto& s:map.surfaces)if(s.host==w.hwnd&&s.interior!=terrain::Interior::Marked){
                    if(s.kind==terrain::Kind::Shelf)mask|=terrain::Rail;
                    else if(s.kind==terrain::Kind::Under)mask|=terrain::Lip;
                    else if(terrain::vertical(s.kind))mask|=terrain::West|terrain::East;
                }
                return mask;
            },[this,pink](const auto& w){
                if(useTerrain()&&!fullscreen&&desktop.interior(w)&&picker.begin(w.hwnd,pink)){
                    markTarget=w;nextFrame=0;
                }
            },[this](const auto& w){
                desktop.clearRails(w);nextFrame=0;
            },[this](const auto& w){return desktop.railCount(w);},
            [this](HWND menu,const terrain::WindowInfo* w){
                if(fullscreen||!useTerrain()){railPreview.close();return false;}
                return railPreview.draw(menu,w&&desktop.interior(*w)?w->hwnd:0,desktop.snapshot(),map,seconds(),verify);
            },[this](const auto& w){return desktop.automatic(w);},manualStay,fromTray};
    }
    void terrainOverlay(double now){
        if(!terrainView.enabled||fullscreen){terrainView.close();return;}
        std::array<terrain::Marker,2> marks;
        for(int i:{0,1}){
            auto& a=marks[i];auto& r=explore[i];auto& loc=i?zy.pos:pos;
            a.center={double(loc.x()),double(loc.y())};
            if(ui::language.english)
                a.reason=terrain::englishReason(r.reason)+" · Saves "+std::to_string(r.saves)+"  Retreats "+std::to_string(r.retreats)+
                    "  Replans "+std::to_string(r.replans)+"  New routes "+std::to_string(explore.agent[i].discoveries);
            else a.reason=r.reason+" · 自救 "+std::to_string(r.saves)+"  避让 "+std::to_string(r.retreats)+
                "  改道 "+std::to_string(r.replans)+"  新路 "+std::to_string(explore.agent[i].discoveries);
            if(r.grip.duration){a.catching=true;a.contact=r.grip.pin.point;}
            a.gravity=r.g;a.target=r.routing();a.goal=r.goal.point;
            if(a.target)a.path.assign(r.path.begin()+r.cursor,r.path.end());
        }
        terrainView.show(hwnd,desktop.snapshot(),map,marks,now,verify);
    }
    prune::world::Engine house;
    unsigned previousReserve=0;
    double checkScreen=0;
    bool presenting=false;
    unsigned heldMask() const {return (pressed?1u:0u)|(zy.pressed?2u:0u);}
    void takeControl(unsigned actors,const char* reason){
        // A manual two-pet scene can own travel outside the Life scheduler.
        // Preserve the other pet's gait when no such scene is running.
        const bool shared=friends.scene!=Friendship::Free&&friends.scene!=Friendship::Nap;
        lives.interruptActors(world(),actors,reason);
        if(shared)zy.pos.stopWalk();
        friends.stop();
        if(!show.active()||(show.cast(show.id)&actors))show.stop();
    }
    bool startHouse(){
        if(house.enabled)return true;
        if(displays.empty())return false;
        house.wake=[this]{
            if(house.n.drawer.held)nextFrame=std::min(nextFrame,lastFrame+1./house.n.refresh);
            else nextFrame=0;
        };
        house.menu=[this](int i,POINT pt){menu(pt,i?zy:mainPet());};
        house.transfer=[this](int i,int step,int x,int y){
            Actor& a=i?zy:mainPet();
            if(step==0){
                if(gameStay||held()||menuOpen||cfg.paused||measuring||!house.hidden(i))return false;
                house.backOutside&=~(1u<<i);
                auto& resident=house.s.pet[i];
                resident.site=prune::world::Desktop;resident.intent=0;resident.toy=resident.furniture=-1;
                resident.pose={};resident.action=0;resident.toyScale=0;
                house.pending[i]=-1;house.transit.route[i].reset();house.manual&=~(1<<i);
                house.timeSave=house.s.time+1;
                takeControl(1u<<i,"带回桌面");delayed=nullptr;
                explore[i].cancel(a.pos);
                a.pos.restore(x,y,i?cfg.zyDip:cfg.dip,true);
                a.pos.grab(x,y);a.pressed=a.dragging=true;
                a.start=a.last={x,y};a.lastMove=seconds();a.renderedSize=0;
                play(a,Action::Drag);
                SetWindowPos(a.hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
                nextFrame=0;return true;
            }
            if(step!=3)move(a,{x,y});
            if(step>=2)up(a,step==3);
            return true;
        };
        nextFrame=0;
        return house.init(hwnd,gpu,lives,verify,displays.front());
    }
    void worldTick(float dt,double now){
        if(!house.enabled||displays.empty())return;
        if(now>=checkScreen){
            checkScreen=now+.6;QUERY_USER_NOTIFICATION_STATE status{};
            presenting=!verify&&SUCCEEDED(SHQueryUserNotificationState(&status))&&
                 (status==QUNS_PRESENTATION_MODE||status==QUNS_RUNNING_D3D_FULL_SCREEN);
            if(!verify&&!desktop.snapshot().displays.empty())
                for(auto& d:desktop.snapshot().displays)if(d.fullscreen&&d.work.contains(displays.front().left,displays.front().top))presenting=true;
        }
        auto& s=house.s;
        bool busy=held()||menuOpen||lives.activity>.71f||show.active();
        Monitor host=displays.front();
        for(const auto& area:displays){
            auto& pref=s.prefs;
            if(pref.monitorX>=area.left&&pref.monitorX<area.right&&pref.monitorY>=area.top&&pref.monitorY<area.bottom){
                host=area;break;
            }
        }
        house.n.residentDip[0]=cfg.dip;
        house.n.residentDip[1]=cfg.zyDip;
        house.tick(dt,host,focus.active(),busy,fullscreen||presenting,cfg.roam,cfg.paused);
        for(int i:{0,1}){
            auto& gate=explore.doorway[i];gate={};
            if(!useTerrain()||house.muted||house.n.bodyDrag||house.n.turning()||house.n.drawer.moving(s))continue;
            const auto opening=house.n.port();
            gate.direction=house.n.leftDock()?1:-1;
            gate.docked=!house.n.floating();
            const int size=MulDiv(i?cfg.zyDip:cfg.dip,host.dpi,96);
            gate.sill=gate.docked?terrain::Point{double(prune::world::Transit::target(i,host,house.n,size)),double(host.bottom)}
                                 :terrain::Point{opening.x,opening.y};
        }
        auto mask=unsigned(house.reserved());
        const unsigned entering=mask&~previousReserve;
        if(entering){
            takeControl(entering,"动身回家");
            if(delayed&&(entering&(1u<<delayed->little)))delayed=nullptr;
            if((entering&1)||night.plum.shared())night.plum={};
            if(entering&2)night.bean={};
            night.finishing=0;
            for(int i:{0,1})if(entering&(1u<<i)){
                Actor& a=i?zy:mainPet();a.motion.trigger(Action::Idle);a.renderedSize=0;
                auto& r=explore[i];
                if(!r.flight()&&r.move()!=2&&r.move()!=1&&(r.routing()||r.reroute))r.stop();
                if(!a.pos.projected()&&a.pos.grounded()&&!a.pos.dragging())a.pos.freeze();
            }
        }
        if(!cfg.paused&&!house.muted){
            for(int i:{0,1}){
                Actor& a=i?zy:mainPet();auto& r=explore[i];
                if((mask&(1<<i))&&!a.pos.dragging()){
                    house.advance(dt,i,a.pos,i?cfg.zyDip:cfg.dip,host,r,desktop.snapshot(),map,cfg.terrain);
                    if(house.transit.route[i].raise){
                        house.transit.route[i].raise=false;
                        constexpr UINT flags=SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE;
                        // Cross on the camera side of the leaf. Only the
                        // fixed jamb may hide the body (see clipAtDoor).
                        SetWindowPos(a.hwnd,HWND_TOPMOST,0,0,0,0,flags);
                    }
                }
                if((previousReserve&(1<<i))&&!(mask&(1<<i))){
                    explore.agent[i].delay=4;a.renderedSize=0;
                    if(!cfg.topmost&&!a.pressed)SetWindowPos(a.hwnd,HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
                }
                if(!(house.seen&(1<<i))&&r.bound&&!r.flight()&&r.foot.owner){
                    house.seen|=1<<i;
                    s.emit(prune::world::Explore,1<<i,i?L"zy 爬上窗沿":L"Prune 的窗边散步",L"在桌面上找到一处可以停下来的新地方。");
                }
            }
        }
        previousReserve=mask;
    }
    void worldPresent(float dt){
        if(house.enabled){
            for(int i:{0,1}){
                auto& a=i?zy:mainPet();
                house.petals.pet[i].canCup=i&&!house.hidden(i)&&!a.asleep()&&!a.dragging&&
                    a.pos.grounded()&&!a.pos.moving()&&!explore[i].gripping()&&!friends.passing&&!focus.active();
                if(!house.hidden(i))house.petals.pet[i].update(float(a.pos.x()),float(a.pos.y()),
                    (!i||cfg.friendVisible)?float(a.pos.height()):0.f,i,false);
            }
            const bool wasVisible=house.n.revealed;
            house.present(dt);
            // A fullscreen pause can hide and re-show the nest halfway
            // through a crossing. Restore the stack once on that transition.
            if(!wasVisible&&house.n.revealed){
                constexpr UINT flags=SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE;
                for(int i:{0,1})if(house.transit.route[i].atEdge())
                    SetWindowPos(i?zy.hwnd:hwnd,HWND_TOPMOST,0,0,0,0,flags);
            }
        }
    }
    void home(){
        house.reset();
        cancelHeld();lives.interrupt(world(),"回到任务栏");friends.stop();show.stop();clearBeats();
        delayed=nullptr;taps=0;show.clicks={};show.path={};explore.reset(world());
        if(displays.empty())return;
        auto area=displays.front();
        const int gap=int(std::ceil((cfg.dip*.56+cfg.zyDip*.83)*area.dpi/96));
        const int x=area.right-int(std::ceil(.86*cfg.dip*area.dpi/96));
        for(int i:{0,1}){
            auto& a=i?zy:mainPet();
            a.pos.restore(std::max(area.left,x-i*gap),area.bottom-1,i?cfg.zyDip:cfg.dip,true);
            a.groundRoll={};a.bounce={};a.renderedSize=0;
        }
        dirty();nextFrame=0;
    }
    // Give a user reaching for the pet time to press before it steps aside.
    // Look first. Step aside only after a dwell, once per approach. Use the
    // same continuous walk/climb route as exploration, never teleport.
    void giveSpace(int i,double dt,double now,POINT pt,bool can){
        auto& r=explore[i];auto& c=courtesy[i];
        auto& a=i?zy:mainPet();
        if(!can||!r.bound||r.foot.interior==terrain::Interior::None||
           std::hypot(pt.x-r.x,pt.y-r.y)>1.38*r.h){
            c.nearby=false;c.wait=0;return;
        }
        if(c.nearby||r.routing()||r.reroute||r.flight()||r.hold>0||r.slide>0||r.surface<0||
           r.surface>=int(map.surfaces.size())||a.wantsSleep()||now<c.next)return;
        if(std::hypot(pt.x-r.x,pt.y-r.y)>.91*r.h){c.wait=0;return;}
        const double dwell=std::hypot(pt.x-r.x,pt.y-r.y)<.53*r.h?.92:.46;
        if((c.wait+=dt)<dwell)return;
        c.nearby=true;c.next=now+6;
        const auto& rail=map.surfaces[r.surface];
        const bool wall=terrain::vertical(rail.kind);
        const double v=wall?r.y:r.x,p=wall?pt.y:pt.x;
        const double lo=(wall?rail.a.y:rail.a.x)+.68*r.h,hi=(wall?rail.b.y:rail.b.x)-.68*r.h;
        if(hi<lo)return;
        const auto& peer=i?mainPet():zy;
        const double away=p>v?-1.:1.;
        for(double sign:{away,-away}){
            const auto dest=std::clamp(v+sign*1.52*r.h,lo,hi);
            if(std::abs(dest-p)<1.12*r.h||std::abs(dest-v)<.75*r.h)continue;
            auto goal=r.foot.point;
            (wall?goal.y:goal.x)=dest;
            const auto center=terrain::center(rail.kind,goal,r.h);
            if(cfg.friendVisible&&!house.hidden(1-i)&&
               std::hypot(peer.pos.x()-std::clamp(double(peer.pos.x()),std::min(r.x,center.x),std::max(r.x,center.x)),
                          peer.pos.y()-std::clamp(double(peer.pos.y()),std::min(r.y,center.y),std::max(r.y,center.y)))
                 <.60*(peer.pos.height()+r.h))continue;
            if(r.route(a.pos,desktop.snapshot(),map,r.surface,goal,cfg.terrain)){
                r.yieldTo({double(pt.x),double(pt.y)});
                r.reason=wall?"让开指针 · 换个吸附点":"让开指针 · 往旁边挪";
                explore.agent[i].delay=3;break;
            }
        }
    }
    void animateTerrain(float dt,POINT pt,bool track,bool quiet,double now,bool game){
        auto& s=desktop.snapshot();
        bool available=useTerrain()&&!map.surfaces.empty();
        if(available){
            for(int i=0;i<=int(cfg.friendVisible);++i)
                giveSpace(i,dt,now,pt,track&&!quiet&&!menuOpen&&!held()&&cfg.roam&&cfg.terrain.autonomous&&
                    !(house.reserved()&(1<<i))&&!sketches.plays(i)&&!lives.active()&&!show.active()&&friends.scene==Friendship::Free);
            // Keep the exact grip point between mouse-down and the drag
            // threshold. A click resumes the path. A drag takes it over.
            auto context=world();
            // A skit keeps its footing. Reserve only its performers in
            // exploration, not in the minds driving this same performance.
            for(int i:{0,1})if(sketches.plays(i))context.reserved|=1u<<i;
            for(int i:{0,1})if(stagePlay.playing(i))
                explore.agent[i].delay=std::max(explore.agent[i].delay,.36);
            // The bean can hide only from a nearby, visibly attentive plum.
            const auto& gaze=mainPet().submitted;
            const auto& b=explore.z;
            const double dx=b.x-pos.x(),dy=pos.y()-b.y;
            const double range=std::max(1.,std::hypot(dx,dy));
            explore.z.inquiry.watched=cfg.friendVisible&&b.bound&&!context.reserved&&!mainPet().asleep()&&
                gaze.eyeOpen>.32f&&range<4.2*pos.height()&&
                ((gaze.gazeX+gaze.yaw)*dx+gaze.gazeY*dy)>.24*range;
            if(terrainProbe&&!verifyAutoplay){
                for(int i:{0,1})if(!(context.reserved&(1u<<i)))explore[i].tick(dt,i?zy.pos:pos,s,map,cfg.terrain);
                explore.relay(dt,lives,context,s,map,cfg.terrain,!quiet&&!context.reserved);
            }else explore.update(dt,lives,context,s,map,cfg.terrain,fullscreen);
            for(int i:{0,1}){
                auto& a=i?zy:mainPet();
                const bool busy=quiet||held()||menuOpen||!cfg.friendVisible||house.reserved()||
                    !cfg.roam||!cfg.terrain.autonomous||sketches.plays(i)||lives.active()||show.active()||
                    a.wantsSleep()||lives.activity>.72f||friends.scene!=Friendship::Free;
                if(explore[i].witnessFall(dt,explore[1-i],(i?mainPet():zy).pos,busy)){
                    explore.agent[i].delay=std::max(explore.agent[i].delay,1.45);
                    lives.remember(i,"同伴脚下的面板收起了",1-i,-.012f);
                }
            }
        }
        auto living=world();
        const unsigned reservedForTravel=living.reserved;
        living.reserved|=unsigned(stagePlay.mask());
        lives.tick(dt,living);
        const unsigned unavailable=unsigned(house.reserved())|heldMask()|unsigned(stagePlay.mask());
        if(!unavailable)friends.tick(dt,*this,zy,cfg.friendVisible,cfg.gravity,cfg.roam,false,
                     focus.state()||held()||show.active()||now<attentionUntil||fullscreen,cfg.orb,test!=3);
        else for(int i=0;i<=int(cfg.friendVisible);++i)if(!(unavailable&(1u<<i))){
            auto& outdoor=i?zy:mainPet();
            outdoor.sleepTick();outdoor.gesture.fade(dt);
            if(outdoor.motion.rested()&&!focus.active()&&!fullscreen&&test!=3)
                outdoor.motion.trigger(Action::Wake);
        }
        if(!unavailable&&night.needsRoom(*this,zy,cfg.friendVisible,friends)&&!zy.wantsSleep()){
            const int side=Friendship::side(*this,zy);
            const int stop=pos.x()+side*Friendship::pillowGap(*this,zy);
            auto& r=explore.z;
            if(!r.bound)zy.pos.yieldToBed(side,stop);
            else if(!r.flight()&&r.foot.kind==terrain::Kind::Shelf&&r.move()!=2&&
                    side*(zy.pos.x()-stop)<0&&!r.routing()&&r.surface>=0&&!r.reroute){
                auto& ledge=map.surfaces[r.surface];
                double margin=.58*zy.pos.height();
                if(stop>=ledge.a.x+margin&&stop<=ledge.b.x-margin)
                    r.route(zy.pos,s,map,r.surface,{double(stop),ledge.a.y},cfg.terrain);
            }
        }
        game=game||lives.active()||(friends.scene!=Friendship::Free&&friends.scene!=Friendship::Legacy)||show.active();
        for(int i=0;i<=int(cfg.friendVisible);++i){
            Actor& a=i?zy:mainPet();
            if(house.hidden(i))continue;
            int x=a.pos.x(),y=a.pos.y();
            bool falling=!a.pos.grounded()&&!a.pos.dragging()&&!a.pos.projected();
            // The door sequence owns its own launch and landing. Feeding a
            // projected centre into Bounce would start an invisible second
            // spin and apply it on the first free desktop frame.
            a.animate(cfg,dt,pt,track,quiet,now,game||stagePlay.playing(i),explore[i],prune::world::Transit::crossing(house.s.pet[i]));
            if(available&&!(reservedForTravel&(1u<<i))&&falling&&friends.scene==Friendship::Free&&!lives.link.active()&&lives.m[i].node.id<0)
                explore[i].catchShelf(a.pos,x,y,s,map,cfg.terrain);
        }
    }
    int shelfCount()const{
        return int(std::count_if(map.surfaces.begin(),map.surfaces.end(),[](const auto& s){
            return s.kind==terrain::Kind::Shelf;
        }));
    }
    int localHour=12;
    double nextClock=0;
    life::Context world() {
        const unsigned occupied=unsigned(house.reserved())|heldMask()|unsigned(show.cast(show.id));
        return {*this,zy,friends,cfg.friendVisible,cfg.orb,
                cfg.gravity&&cfg.roam&&(!verify||verifyAutoplay),focus.active(),
                focus.state()==3||fullscreen,localHour,occupied};
    }
    Performance show;
    bool testPointer=false;
    POINT simulated{};
    Focus focus;
    Stopwatch watch;
    Effect effect,bedding[2];
    Night night;
    double doubleAt=0;
    Actor* delayed=nullptr;
    reaction::NeighborTap palm;
    reaction::Reply reply;
    reaction::Timed rhythm;
    bool soloBeat=false;
    float lastBeatGap=10;
    float brushX=0,brushY=0;
    bool barSight[2]{};
    int taps=0;
    double lastTap=0;
    bool lastLittle=false;
    FrameCapture ballFrames;
    Badge badge,watchBadge;
    HWND passingWindow=nullptr;
    Renderer ballRenderer;
    int passSize=0;
    bool passed=false,behind=false,helpFront=false,capOrdered=false;
    bool measuring=false;
    std::vector<Monitor> displays;
    bool verify=false, tray=false, modernTray=false, running=true, ready=false, saveFailed=false;
    bool menuOpen=false,verifyAutoplay=false;
    platform::Director stagePlay;
    bool transparent() const {return cfg.pass;}
    double restDue=0,nextFrame=0,lastFrame=0,playAt=0,attentionUntil=0;
    bool suspended=false;
    POINT pointer{};
    int test=0,playIndex=0,failures=0;
    Pet() { zy.little=true;zy.pos.crawler(true); }
    ActivitySource inputSource;
    Beats beats;
    Ripple ripple;
    bool testDevices=false;
    double inputAt=0;
    int latency=0;
    void listen() {
        if(gameStay){inputSource.stop();return;}
        auto devices=cfg.beat;
        // Geometry-only interior tracking also uses scroll pulses. The beat
        // switch still gates pet reactions below, independently of terrain.
        if(!verify&&useTerrain()&&(cfg.terrain.autoInterior||desktop.interiorCount())){
            devices.keyboard&=devices.enabled;
            devices.enabled=devices.mouse=true;
        }
        inputSource.listen((!verify||testDevices)&&!cfg.paused&&!suspended?hwnd:nullptr,devices);
    }
    void clearBeats() {
        beats.clear();reply={};soloBeat=false;ripple.reset();ripple.hide();
        renderedSize=zy.renderedSize=0;
        inputAt=0;
    }
    void options(const BeatOptions& value) {
        if(value.mode!=cfg.beat.mode || !value.enabled || (!value.keyboard&&!value.mouse))clearBeats();
        cfg.beat=value;
        listen();dirty();nextFrame=0;
    }
    unsigned performers() const {
        if(gameStay||cfg.paused||suspended||fullscreen||!cfg.beat.enabled||!ready||held()||
            friends.scene==Friendship::Secret||friends.scene==Friendship::Spar||
            (friends.scene==Friendship::Nap&&wantsSleep()&&zy.wantsSleep())||friends.passing)return 0;
        auto onBar=[&](const Actor& a){
            if(!cfg.gravity||house.hidden(a.little)||a.wantsSleep()||a.pos.clingSide()||
               a.pos.projected()||!a.pos.grounded()||a.pos.dragging()||a.bounce.spinning())return false;
            // floorY() is also defined for a window support. Never infer a
            // taskbar from that alone, nor from the bottom of a full display.
            const int x=a.pos.x(),y=floorAt(a);
            const auto& screens=desktop.snapshot().displays;
            if(useTerrain()&&!screens.empty()){
                for(auto& d:screens)if(x>=d.work.left&&x<d.work.right&&std::abs(y-d.work.bottom)<=2)
                    return !d.fullscreen&&d.screen.bottom>d.work.bottom&&
                        (d.taskbar.width()==0||std::abs(d.taskbar.top-d.work.bottom)<=2);
                return false;
            }
            MONITORINFO info{sizeof(MONITORINFO),{},{},0};
            auto monitor=MonitorFromPoint({x,y-1},MONITOR_DEFAULTTONULL);
            return monitor&&GetMonitorInfoW(monitor,&info)&&info.rcMonitor.bottom>info.rcWork.bottom&&
                   std::abs(y-info.rcWork.bottom)<=2;
        };
        return (onBar(*this)?1u:0u)|(cfg.friendVisible&&onBar(zy)?2u:0u);
    }
    bool trackPageDrag=false;
    POINT pagePointer{};
    double pageDragCheck=0;
    int pulse(Activity signal) {
        if(signal==Activity::None)return 0;
        if(!verify&&observing&&useTerrain()&&!fullscreen&&!menuOpen&&!held()&&
           (signal==Activity::Wheel||signal==Activity::Click)){
            desktop.pageActivity(signal==Activity::Wheel);
            if(signal==Activity::Click)trackPageDrag=GetCursorPos(&pagePointer)!=FALSE;
        }
        auto opts=cfg.beat;
        const int mask=beats.input(signal,opts,focus.active(),performers());
        if(!mask)return 0;
        reply={};
        soloBeat=(mask==1||mask==2)&&lastBeatGap>.41f;
        lastBeatGap=0;
        rhythm.key();
        lives.pulse();
        if((mask&1)&&!asleep())motion.engaged();
        if((mask&2)&&!zy.asleep())zy.motion.engaged();
        double now=seconds();
        if(verify&&!inputAt)inputAt=now;
        attentionUntil=now+1.25;
        // Wake the idle clock without ever repainting for each raw packet.
        nextFrame=std::min(nextFrame,std::max(now,lastFrame+(gpu.software()?.025:.008)));
        return mask;
    }
    static int floorAt(const Actor& a) {
        return a.pos.floorY()+int(std::ceil(.505*a.pos.height()));
    }
    static bool planted(const Actor& a) {
        return !a.pos.projected()&&a.pos.grounded()&&!a.pos.moving()&&!a.bounce.spinning()&&
               std::abs(a.pose().lift)<.012f;
    }
    void beatFrame(float dt) {
        BeatOptions o=cfg.beat;
        o.orbit&=cfg.orb;
        lastBeatGap+=dt;
        ripple.tick(dt);
        const bool partner=performers()==3&&o.duet&&o.waves&&o.ripple>0&&
            pos.sameScreen(zy.pos)&&planted(*this)&&planted(zy)&&floorAt(*this)==floorAt(zy);
        beats.tick(dt,o,performers(),orbit,[&](int side,float strength){
            if(!cfg.gravity||!(o.waves||o.dent||o.glow))return;
            const Actor& a=side?zy:mainPet();
            if(!planted(a))return;
            int x=a.pos.x();
            if(side&&o.tap)x+=int(std::lround(side*zyTapX*a.pos.height()));
            ripple.hit(x,floorAt(a),a.pos.height(),side!=0,strength);
            if(soloBeat&&lastBeatGap<.17f){
                reply.start(side?2:1,partner);
                soloBeat=false;
            }
        });
        const Actor& listener=reply.receiver?zy:mainPet();
        int side=(pos.x()<zy.pos.x()?-1:1)*(reply.receiver?1:-1);
        const int contactX=listener.pos.x()+int(side*(reply.receiver?zyTapX:.37f)*listener.pos.height());
        const int floor=floorAt(listener);
        float crest=partner&&reply.armed?ripple.wave(contactX,floor,!reply.receiver)*.01f*o.ripple:0;
        if(reply.tick(dt,partner&&(reply.receiver?o.tap:o.orbit),crest,side))
            ripple.hit(contactX,floor,listener.pos.height(),reply.receiver,.31f);
        if(cfg.friendVisible&&!pos.sameScreen(zy.pos))reply={};
    }
    void beatPose(Actor& a,Pose& p,OrbPoint& ball) {
        const auto& o=cfg.beat;
        if(!o.enabled||!(performers()&(a.little?2:1))||(!beats.active()&&!ripple.active()))return;
        const bool contact=cfg.gravity&&planted(a);
        const int x=a.pos.x(),y=floorAt(a),h=a.pos.height(),arm=int(std::lround(zyTapX*h));
        float echo=0,sink=0,l=0,r=0;
        if(contact&&ripple.active()) {
            auto local=[&](int point) {
                float offset=(o.dent?ripple.dent(point,y,a.little)*.01f*o.depth:0.f)+
                             (o.waves?ripple.wave(point,y,a.little)*.01f*o.ripple:0.f);
                if(o.duet&&o.waves&&pos.sameScreen(zy.pos))offset+=ripple.wave(point,y,!a.little)*.01f*o.ripple;
                // Compensate for the one-pixel safety margin on the taskbar
                // only during a hit. Use the same soft limit as the edge.
                const float pad=std::clamp(y-a.pos.y()-.5f*h,0.f,2.f);
                return (ripple.constrained(point,y,offset)+pad*std::min(1.f,std::abs(offset)*.6f))/h;
            };
            sink=local(x);
            if(a.little&&o.tap) {
                l=local(x-arm)-sink;r=local(x+arm)-sink;
            }
            if(o.duet&&o.waves&&pos.sameScreen(zy.pos)) {
                echo=ripple.wave(x,y,!a.little)*.01f*o.ripple/h;
                sink-=echo;
            }
        }
        beats.shape(p,ball,a.little,o,echo,sink,l,r,contact);
        if(reply.receiver==int(a.little)&&reply.age<.31f&&contact&&
           (a.little?o.tap:o.orbit))reply.shape(p,ball);
    }
    bool clippedHand=false;
    void drawPass() {
        auto& route=house.transit.route[0];
        const bool pulling=house.enabled&&route.handOut&&prune::world::Transit::crossing(house.s.pet[0])&&!house.muted;
        if((!friends.passing&&!pulling)||!cfg.orb||(!pulling&&!cfg.friendVisible)) {
            if(passed) { ShowWindow(passingWindow,SW_HIDE);ballFrames.hide(); }
            passed=false;
            return;
        }
        if (!passingWindow) {
            passingWindow=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,
                L"STATIC",L"Prune.Pass",WS_POPUP,0,0,1,1,hwnd,nullptr,GetModuleHandleW(nullptr),nullptr);
            if(!passingWindow) throw std::runtime_error("Cannot display the play ball");
            if(backgroundTest(verify)) omitFromDesktop(passingWindow);
        }
        const bool clip=pulling&&route.atEdge()&&std::abs(route.hand.x-route.leaf.edge)<.15f*pos.height();
        const int x=int(std::lround(pulling?route.hand.x:friends.ballX));
        const int y=int(std::lround(pulling?route.hand.y:friends.ballY));
        // An owned popup must stay above its owner. Mask the hand against
        // the actual plum mesh while it jumps in front of the latch.
        auto front=mask();
        front.cx-=x;front.cy-=y;
        const bool cover=pulling&&route.atEdge()&&
            (route.stage==world::Journey::Leap||route.stage==world::Journey::HopOut)&&
            std::abs(front.cx)<.75f*front.height&&std::abs(front.cy)<.75f*front.height;
        bool redraw=passSize!=pos.height()||clip||cover||clippedHand;
        clippedHand=clip||cover;
        if(redraw) {
            if(!passSize)ballRenderer.share(gpu);
            ballRenderer.ball(pos.height(),cover?&front:nullptr);passSize=pos.height();
        }
        const Frame& f=ballRenderer.frame();
        POINT dst{x-f.cx,y-f.cy},src{};
        if(clip)clipAtDoor(f,dst.x,route.leaf);
        if(redraw) {
            SIZE size{f.width,f.height};
            BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
            if(!UpdateLayeredWindow(passingWindow,nullptr,&dst,&size,HDC(f.dc),&src,0,&blend,ULW_ALPHA))
                throw std::runtime_error("Cannot paint ball");
        }
        if(redraw||!passed) ballFrames.write(f.pixels,f.width,f.height,1);
        SetWindowPos(passingWindow,HWND_TOP,dst.x,dst.y,0,0,
            SWP_NOACTIVATE|SWP_NOSIZE|SWP_SHOWWINDOW|SWP_NOOWNERZORDER|(passed?SWP_NOZORDER:0));
        passed=true;
    }
    Actor& mainPet() { return *this; }
    bool held() const { return pressed||zy.pressed; }
    void scan() {
        displays.clear();
        EnumDisplayMonitors(nullptr,nullptr,readMonitor,reinterpret_cast<LPARAM>(&displays));
        pos.screens(displays); zy.pos.screens(displays);
        ripple.screens(displays);
        nextFrame=0;
    }
    void save() {
        KillTimer(hwnd,saveTimer);
        cfg.x=pos.x();cfg.y=pos.y();
        cfg.friendX=zy.pos.x();cfg.friendY=zy.pos.y();
        cfg.english=ui::language.english;
        saveFailed=!cfg.save();
    }
    void dirty() { SetTimer(hwnd,saveTimer,650,nullptr); }
    void setStyle() {
        capOrdered=false;
        for (HWND w:{hwnd,zy.hwnd}) if (w) {
            auto old=GetWindowLongPtrW(w,GWL_EXSTYLE);
            auto ex=old;
            if ((transparent()&&tray)||measuring) ex|=WS_EX_TRANSPARENT;
            else ex&=~LONG_PTR(WS_EX_TRANSPARENT);
            if(ex!=old) SetWindowLongPtrW(w,GWL_EXSTYLE,ex);
            constexpr UINT flags=SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE;
            const bool above=cfg.topmost||house.transit.route[w==zy.hwnd].atEdge();
            SetWindowPos(w,above?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,
                         flags|(ex!=old?SWP_FRAMECHANGED:0));
            // A newly shown layered window can keep its original z band.
            // Retry only on an explicit style change, never on every frame.
            if (above&&!(GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_TOPMOST)) {
                SetWindowPos(w,HWND_NOTOPMOST,0,0,0,0,flags);
                SetWindowPos(w,HWND_TOPMOST,0,0,0,0,flags);
            }
        }
        nextFrame=0;
    }
    void syncLanguage(){
        if(cfg.english==ui::language.english)return;
        cfg.english=ui::language.english;
        dirty();
        if(tray)notify(true,true);
        nextFrame=0;
    }
    void notify(bool add,bool refresh=false) {
        NOTIFYICONDATAW ni{};
        ni.cbSize=sizeof ni; ni.hWnd=hwnd; ni.uID=1;
        if (!add) {
            KillTimer(hwnd,shellTimer);
            if (tray) Shell_NotifyIconW(NIM_DELETE,&ni);
            tray=false;
            return;
        }
        ni.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE|NIF_SHOWTIP;
        ni.hIcon=icon; ni.uCallbackMessage=trayEvent;
        lstrcpynW(ni.szTip,cfg.english?L"prune and zy  ·  Right-click for settings":L"prune 和 zy  ·  右键打开菜单",128);
        if(refresh){ni.uFlags=NIF_TIP|NIF_SHOWTIP;Shell_NotifyIconW(NIM_MODIFY,&ni);return;}
        tray=Shell_NotifyIconW(NIM_ADD,&ni)!=FALSE;
        if (tray) {
            ni.uVersion=NOTIFYICON_VERSION_4;
            modernTray=Shell_NotifyIconW(NIM_SETVERSION,&ni)!=FALSE;
            KillTimer(hwnd,shellTimer);
        } else {
            // Never leave a non-interactive window with no recovery control.
            cfg.pass=false;
            SetTimer(hwnd,shellTimer,4000,nullptr);
        }
        setStyle();
    }
    void gravity(bool on) {
        if(!on)desktop.clearInterior();
        cfg.gravity=on;
        pos.gravity(on);zy.pos.gravity(on);
    }
    void resetPair() {
        orbit=Orbit();groundRoll={};clearBeats();show={};night={};palm={};
        for (Actor* a:{&mainPet(),&zy}) {
            a->walks={};a->feelings={};a->groundStyle=false;
            a->motion=Motion();a->gesture={};a->resetBean();a->bounce=Bounce();a->look=a->cuddle=0;
            a->renderedSize=0;a->clock=0;a->upward=a->catchBall=a->tuck=a->gait=a->stride=0;
        }
        friends=Friendship();
        friends.rng^=unsigned(GetTickCount64());
    }
    void parkFriend() {
        if (displays.empty()) return;
        auto m=displays.front();
        for (auto area:displays)
            if (pos.x()>=area.left&&pos.x()<area.right&&pos.y()>=area.top&&pos.y()<area.bottom) m=area;
        int room=pos.x()<(m.left+m.right)/2?1:-1;
        int height=(cfg.zyDip*m.dpi+48)/96;
        int x=pos.x()+room*int(.55f*pos.height()+.83f*height);
        int y=pos.y()+(pos.height()-height)/2;
        zy.pos.restore(std::clamp(x,m.left+1,m.right-1),y,cfg.zyDip,true);
    }
    void showFriend(bool visible) {
        cfg.friendVisible=visible;
        if (!visible) {
            watchBadge.close(); // Only the display follows visibility. Keep the elapsed time.
            ShowWindow(zy.hwnd,SW_HIDE);night.bean={};if(night.plum.shared())night.plum={};
        }
        else {
            parkFriend();
            zy.motion=Motion();zy.resetBean();zy.bounce=Bounce();zy.renderedSize=0;
            zy.look=zy.cuddle=0;
        }
        nextFrame=0;
    }
    void play(Actor& a,Action which,float x=0,float y=0) {
        if (cfg.paused) return;
        if(which==Action::Sleep)a.requestSleep();
        else a.motion.trigger(which,x,y);
        lastFrame=seconds();nextFrame=0;
    }
    void playTogether(Friendship::Scene scene) {
        cfg.paused=false;
        zy.pos.stopWalk();
        if(!cfg.friendVisible)showFriend(true);
        gravity(true);
        if(!pos.sameScreen(zy.pos))parkFriend();
        motion.trigger(Action::Idle);zy.motion.trigger(Action::Idle);
        pos.freeze();zy.pos.freeze();
        friends.start(scene,*this,zy,true);
    }
    bool easterEgg(Actor& a) {
        if(pos.projected()||zy.pos.projected()||!cfg.friendVisible||focus.state()||a.touchOrb||asleep()||zy.asleep()||
           !pos.sameScreen(zy.pos)||!cfg.gravity||!pos.grounded()||!zy.pos.grounded()){
            taps=0;return false;
        }
        double now=seconds();
        taps=(now-lastTap<=1.25&&lastLittle!=a.little)?taps+1:1;
        lastTap=now;lastLittle=a.little;
        if(taps!=4)return false;
        taps=0;
        playTogether(Friendship::Spar);
        return true;
    }
    bool clickCode(Actor& a) {
        if(focus.state()||a.touchOrb||a.wantsSleep()||a.pos.moving()){
            show.clicks={};return false;
        }
        const bool duet=cfg.friendVisible&&!pos.projected()&&!zy.pos.projected()&&!wantsSleep()&&!zy.wantsSleep()&&
            pos.sameScreen(zy.pos)&&!pos.moving()&&!zy.pos.moving();
        int code=show.clicks.tap(seconds(),a.little,a.start.y<a.pos.y(),duet);
        if(code<0)return false;
        taps=0;
        a.motion.trigger(Action::Idle);
        if(code>=21)(a.little?mainPet():zy).motion.trigger(Action::Idle);
        show.begin(65+code,a.start.x>=a.pos.x()?1:-1);
        return true;
    }
    void down(Actor& a,POINT p) {
        delayed=nullptr;
        if (transparent()||held()||menuOpen||measuring) return;
        if(house.enabled&&house.reserved()&(1<<a.little)){
            house.pending[a.little]=-1;
            auto& resident=house.s.pet[a.little];resident.site=prune::world::Desktop;resident.intent=0;
            house.transit.route[a.little].reset();
            explore[a.little].cancel(a.pos);
        }
        takeControl(1u<<a.little,"被触碰");
        const auto& f=a.gpu.frame();
        int x=p.x-a.pos.x()+f.cx,y=p.y-a.pos.y()+a.seatRise+f.cy;
        uint32_t pixel=f.alpha(x,y)?f.pixels[y*f.width+x]:0;
        a.touchOrb=!a.little&&cfg.orb&&((pixel>>8)&255)>((pixel>>16)&255)&&(pixel&255)<((pixel>>8)&255);
        a.pressed=true;a.dragging=false;a.lastMove=seconds();
        a.start=a.last=p;
        float scale=2.f/std::max(1,a.pos.height());
        a.finger.begin((p.x-a.pos.x())*scale,(a.pos.y()-p.y)*scale);
        a.contactSide=std::clamp(2.f*(p.x-a.pos.x())/std::max(1,a.pos.height()),-1.f,1.f);
        if(!a.pos.projected())a.pos.grab(p.x,p.y);
        if(!backgroundTest(verify))SetCapture(a.hwnd);
        nextFrame=0;
    }
    void move(Actor& a,POINT p) {
        if (!a.pressed||(p.x==a.last.x&&p.y==a.last.y)) return;
        if (!a.dragging) {
            const int threshold=std::max(3,GetSystemMetricsForDpi(SM_CXDRAG,GetDpiForWindow(a.hwnd)));
            if (std::abs(p.x-a.start.x)<threshold&&std::abs(p.y-a.start.y)<threshold) return;
            taps=0;show.clicks={};delayed=nullptr;
            if(!a.pos.dragging())a.pos.grab(a.start.x,a.start.y);
            explore[a.little].cancel(a.pos);
            a.dragging=true;play(a,Action::Drag);
            if(house.enabled&&house.n.drawer.level==2)SetWindowPos(a.hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
        }
        double now=seconds();
        a.pos.drag(p.x,p.y,float(now-a.lastMove));a.lastMove=now;a.last=p;
        a.shift();
    }
    void up(Actor& a,bool cancel) {
        if (!a.pressed) return;
        bool moved=a.dragging;
        if(!cancel)lives.event(moved?"drag":"click",a.little);
        a.pressed=a.dragging=false;
        a.pos.release(cancel||cfg.paused?1.f:float(seconds()-a.lastMove));
        a.finger.release(!cancel&&moved&&a.touchOrb,a.pos.vx()/float(a.pos.height()),-a.pos.vy()/float(a.pos.height()));
        if (GetCapture()==a.hwnd) ReleaseCapture();
        float h=float(a.pos.height());
        if(cancel||moved)delayed=nullptr;
        if (moved) {
            if(!cancel&&house.drop(a.little,a.last.x,a.last.y,a.pos.x(),a.pos.y(),a.pos.height())){
                a.pos.freeze();a.motion.trigger(Action::Idle);nextFrame=0;return;
            }
            if(!cfg.topmost)SetWindowPos(a.hwnd,HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
            play(a,Action::Release,a.pos.vx()/h,-a.pos.vy()/h);
            const int actor=int(a.little);
            const Placement* peer=cfg.friendVisible&&!house.hidden(1-actor)?(actor?&pos:&zy.pos):nullptr;
            if(!cancel&&useTerrain()&&!cfg.paused&&!fullscreen&&!focus.active()&&
               !(house.reserved()&(1<<actor))&&!a.wantsSleep()&&
               explore[actor].catchInterior(a.pos,desktop.snapshot(),map,cfg.terrain,peer))
                explore.agent[actor].delay=2.3;
            dirty();
        } else if (!cancel&&!cfg.paused) {
            if(!explore[a.little].bound&&(clickCode(a)||easterEgg(a))){show.clicks={};delayed=nullptr;nextFrame=0;return;}
            if(delayed==&a){a.motion.trigger(Action::Click,a.contactSide,a.finger.up);nextFrame=0;return;}
            if (a.touchOrb&&!a.asleep()) play(a,Action::Happy);
            else play(a,Action::Click,2*(a.start.x-a.pos.x())/h,-2*(a.start.y-a.pos.y())/h);
            // A click may invite an idle listener, never overwrite a solo.
            const int listener=1-int(a.little);
            if (cfg.friendVisible&&!focus.active()&&world().ready(listener)&&
                lives.m[listener].node.id<0&&!lives.pauses.scene[listener].active())
                friends.clicked(a.little,a.touchOrb?Friendship::Orb:
                    a.little&&a.finger.up<-.23f?Friendship::Skirt:Friendship::Body);
        }
        nextFrame=0;
    }
    void cancelHeld() { up(*this,true); up(zy,true); }
    void command(UINT id,Actor* which=nullptr) {
        if (!id) return;
        if(id==GameStay){
            if(!manualStay&&!tray&&!verify)return;
            manualStay=!manualStay;nextFrame=0;
            return;
        }
        if(id==ResetTerrainPosition){if(!gameStay)home();return;}
        if(!verify&&(id==Orb||id==Spin||id==Friend))return;
        // The elapsed clock never changes the pets' activity or the focus session.
        if(id==StartWatch||id==PauseWatch||id==EndWatch) {
            if(id==StartWatch) {
                if(!cfg.friendVisible||watch.active())return;
                watch.start(seconds());
            } else if(id==PauseWatch) watch.pause(seconds());
            else watch.cancel();
            nextFrame=0;
            return;
        }
        const bool resizeZy=id>=2000+minSize&&id<=2000+maxSize;
        if((id>Duet&&id<SizeBase)||(id>610&&id<10001&&!resizeZy))return;
        if(id!=Top&&id!=Spin&&id!=Follow&&id!=Pass&&id!=Pause&&id!=PauseFocus&&id!=EndFocus)
            lives.interrupt(world(),id==Focus25||id==Focus45||id==Break5||id>=10001?"专注优先":"设置或用户操作");
        delayed=nullptr;show.path={};show.clicks={};
        if(id!=Top&&id!=Spin&&id!=Pause)show.stop();
        cancelHeld();
        Actor& who=which?*which:mainPet();
        taps=0;
        if((id==Mirror||id==Duet)&&focus.state())return;
        const bool custom=id>=10001&&id<=10720;
        if(custom) { cfg.customMinutes=int(id-10000);id=Focus25; }
        if(id>=601&&id<=610){
            cfg.paused=false;
            if(!cfg.friendVisible) showFriend(true);
            friends.stop();zy.pos.stopWalk();
            zy.beanExpression(int(id-601));
            listen();
            lastFrame=seconds();dirty();nextFrame=0;
            return;
        }
        if(id==Roam||id==Focus25||id==Focus45||id==Break5||id==SleepBoth||id==RestBoth) {
            if(pos.rolling())pos.freeze();
        }
        if(id==Pause||id==Friend||id==Gravity||id==SleepBoth||id==Center||id==Reset)clearBeats();
        switch(id) {
        case Mirror:case Duet:
            playTogether(id==Mirror?Friendship::Mirror:Friendship::Duet);break;
        case Top: cfg.topmost=!cfg.topmost;setStyle();break;
        case Pause:
            if(friends.scene==Friendship::Secret||friends.scene==Friendship::Spar){
                friends.stop();zy.pos.stopWalk();renderedSize=zy.renderedSize=0;
            }
            cfg.paused=!cfg.paused;break;
        case Pass: cfg.pass=tray&&!cfg.pass;setStyle();break;
        case Center: friends.stop();explore[who.little].cancel(who.pos);who.pos.center();cfg.pass=false;setStyle();break;
        case Follow: cfg.follow=!cfg.follow;break;
        case Gravity: friends.stop();explore.reset(world());gravity(!cfg.gravity);break;
        case Orb: cfg.orb=!cfg.orb;renderedSize=0;
            if((!cfg.orb&&friends.scene==Friendship::Rally)||friends.secret==11)friends.stop();
            break;
        case Friend: friends.stop();showFriend(!cfg.friendVisible);break;
        case Roam: cfg.roam=!cfg.roam;friends.stop(3);zy.pos.stopWalk();break;
        case Spin: cfg.spin=!cfg.spin;break;
        case Chase:case Greet:case SleepBoth:case WakeBoth:case Visit:case Recall:case Rally:case Peek:case RestBoth: {
            cfg.paused=false;
            zy.pos.stopWalk();
            if(id==Rally)cfg.orb=true;
            if(!cfg.friendVisible) showFriend(true);
            if (id==RestBoth) {
                friends.stop(18);
                play(*this,Action::Rest);play(zy,Action::Rest);
                break;
            }
            if (id==WakeBoth) {
                friends.stop();
                play(*this,Action::Wake);play(zy,Action::Wake);
                break;
            }
            if(id!=SleepBoth) {
                gravity(true);
                if(!pos.sameScreen(zy.pos)) {
                    if(id==Visit) {
                        int side=zy.pos.x()<(zy.pos.maxX()+zy.pos.minX())/2?1:-1;
                        int x=std::clamp(zy.pos.x()+side*zy.pos.height()*4,zy.pos.minX(),zy.pos.maxX());
                        pos.restore(x,zy.pos.floorY(),cfg.dip,true);
                    } else parkFriend();
                }
                motion.trigger(Action::Idle);zy.motion.trigger(Action::Idle);
                pos.freeze();zy.pos.freeze();
            }
            friends.start(id==Rally?Friendship::Rally:id==Peek?Friendship::Peek:
                          id==Chase?Friendship::Chase:(id==Greet||id==Visit)?Friendship::Greet:
                          id==Recall?Friendship::Recall:Friendship::Nap,*this,zy,true);
            if(id==Visit)friends.invite(*this,zy,true);
            break;
        }
        case Focus25:case Focus45:case Break5:
            friends.stop();zy.pos.stopWalk();focus.start(custom?cfg.customMinutes:id==Break5?5:id==Focus45?45:25,seconds(),id==Break5);
            if(!asleep()) motion.perform(Action::Idle);
            if(!zy.asleep()) zy.motion.perform(Action::Idle);
            break;
        case PauseFocus:focus.pause(seconds());break;
        case EndFocus:focus.cancel();break;
        case Toss: {
            if(explore[who.little].bound)explore[who.little].cancel(who.pos);
            cfg.paused=false;gravity(true);friends.stop();
            zy.pos.stopWalk();
            if(who.little) {
                if(who.wantsSleep())break;
                who.pos.walkTo(Friendship::beside(*this,zy,Friendship::gap(*this,zy)),2.5f);
                play(zy,Action::Happy);
                break;
            }
            float direction=who.pos.x()<(who.pos.minX()+who.pos.maxX())/2?1.f:-1.f;
            who.pos.bounce(direction);
            play(who,Action::Idle);
            if(cfg.friendVisible) friends.clicked(who.little);
            break;
        }
        case Quit: DestroyWindow(hwnd);return;
        case Reset:
            explore.reset(world());
            {auto keep=cfg.terrain.excluded;cfg.terrain={};cfg.terrain.excluded=std::move(keep);}
            desktop.clearInterior();terrainView.enabled=false;forceTerrain=true;
            // The shared command path already interrupted active actions.
            // Keep the residents' memories, relationship and habits when
            // resetting desktop preferences, including the next world save.
            cfg.beat={};
            cfg.dip=defaultSize;cfg.zyDip=defaultZySize;cfg.customMinutes=25;cfg.topmost=cfg.follow=true;cfg.paused=cfg.pass=false;
            cfg.orb=cfg.roam=cfg.spin=true;
            gravity(true);pos.restore(0,0,cfg.dip,false);
            showFriend(true);resetPair();setStyle();
            finger.adapt=zy.finger.adapt=.9f;break;
        default:
            if (resizeZy||(id>=SizeBase+minSize&&id<=SizeBase+maxSize)) {
                friends.stop();clearBeats();
                auto& ride=explore[resizeZy];
                auto& at=resizeZy?zy.pos:pos;
                int anchor=ride.bound&&!ride.flight()?ride.surface:-1;
                auto foot=ride.foot.point;
                if(ride.bound)ride.cancel(at);
                if(resizeZy){cfg.zyDip=int(id-2000);zy.pos.resize(cfg.zyDip);}
                else{cfg.dip=int(id-SizeBase);pos.resize(cfg.dip);groundRoll={};}
                if(anchor>=0)ride.place(at,desktop.snapshot(),map,anchor,foot);
            } else if (id>=Play&&id<=Play+unsigned(Action::Deadpan)) {
                friends.stop();cfg.paused=false;play(who,Action(id-Play));
            } else return;
        }
        listen();lastFrame=seconds();dirty();nextFrame=0;
    }
    void clocks(double now){
        auto anchor=[&](int i,Placement& p){
            if(!house.hidden(i))return POINT{p.x(),p.y()};
            const auto& a=house.s.pet[i];
            auto pt=house.n.port();
            if(house.n.view==2){
                auto q=prune::world::NestCamera(house.s).project(a.x,a.worldY-26,a.depth);
                pt={house.n.left+q.x*house.n.scale,house.n.origin+q.y*house.n.scale};
            }
            return POINT{LONG(pt.x),LONG(pt.y)};
        };
        auto one=anchor(0,pos),two=anchor(1,zy.pos);
        badge.show(hwnd,focus,now,one.x,one.y,pos.height(),cfg.topmost,cfg.pass,verify);
        if(cfg.friendVisible) watchBadge.show(zy.hwnd,watch,now,two.x,two.y,zy.pos.height(),
                                 cfg.topmost,cfg.pass,verify,badge);
    }
    void trackSupports(){
        auto owner=[&](int i)->terrain::Window{
            auto& r=explore[i];
            return !cfg.paused&&useTerrain()&&r.bound&&!r.flight()&&(!i||cfg.friendVisible)
                ?r.foot.owner:0;
        };
        desktop.watch(owner(0),owner(1));
    }
    // Move existing layered surfaces immediately. No pose tick, GPU readback
    // or timer reset for an ordinary translation of the supporting HWND.
    void followSupports(double now){
        refreshTerrain();
        bool shifted=false;
        for(int i=0;i<=int(cfg.friendVisible);++i){
            auto& r=explore[i];
            Actor& a=i?zy:mainPet();
            if(!r.bound)continue;
            if(r.freefall||a.renderedSize!=a.pos.height()){nextFrame=0;continue;}
            const int dx=a.pos.x()-a.drawnX,dy=a.pos.y()-a.drawnY;
            if((!dx&&!dy)||r.flight())continue;
            if(!a.shift(true)){nextFrame=0;continue;}
            bedding[i].slide(dx,dy);
            shifted=true;
        }
        if(shifted&&(badge.open()||watchBadge.open()))clocks(now);
    }
    struct MotionRate{
        HMONITOR display=nullptr;
        int hz=60;
        double expires=0;
        int at(const Placement& at,double now){
            auto current=MonitorFromPoint({at.x(),at.y()},MONITOR_DEFAULTTONEAREST);
            if(current!=display||now>=expires){
                display=current;expires=now+5;
                MONITORINFOEXW info{};info.cbSize=sizeof info;
                DEVMODEW mode{};mode.dmSize=sizeof mode;
                hz=GetMonitorInfoW(display,&info)&&EnumDisplaySettingsW(info.szDevice,ENUM_CURRENT_SETTINGS,&mode)
                    ?std::clamp(int(mode.dmDisplayFrequency),60,120):60;
            }
            return hz;
        }
    } refreshRate[2];
    // Both message loops service exactly the same animation clock and deadlines.
    std::exception_ptr frameError;
    bool dividerHeld=false;
    double recentResize=0;
    POINT lastResize{};
    double frameDelay() {
        double now=seconds();
        if(suspended)return 1e30;
        if(!verify&&observing&&useTerrain()&&!cfg.paused){
            if(trackPageDrag&&now>=pageDragCheck){
                pageDragCheck=now+.065;
                POINT at{};
                trackPageDrag=!held()&&!menuOpen&&!fullscreen&&desktop.interiorCount()&&
                    (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON)?VK_RBUTTON:VK_LBUTTON)&0x8000)&&
                    GetCursorPos(&at);
                if(trackPageDrag&&(at.x!=pagePointer.x||at.y!=pagePointer.y)){
                    desktop.pageActivity(false);
                    pagePointer=at;
                }
            }
            const bool riding=desktop.sliding()||desktop.ridingDivider();
            if(riding||dividerHeld){
                int key=GetSystemMetrics(SM_SWAPBUTTON)?VK_RBUTTON:VK_LBUTTON;
                CURSORINFO c{};c.cbSize=sizeof(c);
                const bool known=GetCursorInfo(&c)&&c.flags==CURSOR_SHOWING;
                const bool down=riding&&!held()&&!menuOpen&&!picker.active()&&
                    (GetAsyncKeyState(key)&0x8000)&&(known||desktop.sliding());
                if(!known&&down)GetCursorPos(&c.ptScreenPos);
                static const auto ns=LoadCursorW(nullptr,IDC_SIZENS),ew=LoadCursorW(nullptr,IDC_SIZEWE);
                const bool resize=known&&(c.hCursor==ns||c.hCursor==ew);
                const bool nearby=recentResize>now&&std::abs(lastResize.x-c.ptScreenPos.x)<12&&
                                  std::abs(lastResize.y-c.ptScreenPos.y)<12;
                desktop.dividerPointer(c.ptScreenPos.x,c.ptScreenPos.y,down,resize||nearby);
                if(!down&&resize){recentResize=now+.090;lastResize=c.ptScreenPos;}
                else if(!down&&!nearby)recentResize=0;
                dividerHeld=down;
            }
        }
        auto pending=[&]{return observing&&!cfg.paused&&useTerrain()&&desktop.motionPending();};
        if (nextFrame<=now||(pending()&&nextCarry<=now)) {
            try {
                if(pending()&&nextCarry<=now){
                    nextCarry=now+1./240;
                    followSupports(now);
                }
                if(nextFrame<=now){update(now);failures=0;}
                if(observing)trackSupports();
            } catch (...) {
                if (++failures>3) throw;
                queuedLayer=zy.queuedLayer=false;
                ready=false; gpu.init(failures>=2); zy.gpu.share(gpu); ready=true; renderedSize=zy.renderedSize=passSize=0; nextFrame=seconds()+.15;
            }
        }
        auto due=pending()?std::min(nextCarry,nextFrame):nextFrame;
        if(gameStay)return due-seconds();
        if(observing&&!cfg.paused&&desktop.followingPage())due=std::min(due,now+1./180);
        if(observing&&!cfg.paused&&(desktop.sliding()||recentResize>now))due=std::min(due,now+1./180);
        return due-seconds();
    }
    DWORD menuFrame() {
        syncLanguage();
        if(!running||frameError) return INFINITE;
        try {
            double delay=frameDelay();
            if(delay<=0) return 0;
            return delay>1e6?INFINITE:DWORD(std::ceil(delay*1000));
        } catch (...) {
            // Leave the native callback first. Recovery/reporting belongs in run().
            frameError=std::current_exception();
            PostMessageW(hwnd,WM_CANCELMODE,0,0);
            return INFINITE;
        }
    }
    void menu(POINT at,Actor& who,bool fromTray=false) {
        if (menuOpen) return;
        if(picker.active()){picker.cancel();markTarget={};}
        cancelHeld();
        RECT body{};
        if(!fromTray){
            int x=who.drawnX,y=who.drawnY-who.seatRise;
            int h=who.pos.height()/2,w=int(h*(who.little?1.36f:1.04f));
            if(house.hidden(who.little)){
                const auto& a=house.sampled[who.little];
                x=house.n.left+int(a.point.x*house.n.scale);y=house.n.origin+int(a.point.y*house.n.scale);
                h=int(.55f*a.height*house.n.scale);w=int(.55f*a.width*house.n.scale);
            }
            body={x-w,y-h,x+w,y+h};
        }
        house.n.petMenuOpen=menuOpen=true;
        int choice=showMenu(hwnd,at,cfg,focus,watch,who.little,tray,saveFailed,
                            cfg.customMinutes,verify,[this]{return menuFrame();},
                            [this](const BeatOptions& b){options(b);},terrainMenu(who.little,fromTray),body);
        railPreview.close();
        house.n.petMenuOpen=menuOpen=false;
        if (running) {
            PostMessageW(hwnd,WM_NULL,0,0);
            command(choice,&who);
            listen();
        }
    }
    void shelfMotion(float dt,bool both,double now){
        platform::Stage stage{};
        stage.geometry=&map;
        stage.enabled=cfg.roam&&cfg.gravity&&(!verify||verifyAutoplay)&&
            !held()&&(!menuOpen||stagePlay.active)&&!fullscreen&&!show.active()&&!sketches.active()&&
            !lives.prop.present&&!lives.link.active()&&friends.scene==Friendship::Free&&
            !friends.queued&&!beats.active()&&(!focus.active()||focus.state()==1);
        for(int i=0;i<=int(both);i++){
            Actor& a=i?zy:mainPet();
            auto& r=explore[i];
            auto& s=stage.seat[i];
            s.x=float(a.pos.x());s.h=float(a.pos.height());s.floor=a.pos.y()+s.h*.5f;
            s.left=a.pos.minX()-s.h*.5f;s.right=a.pos.maxX()+s.h*.5f;
            // Facial expressions already fade as the performance takes over.
            // Treating a blink as a body lock lets the earlier finisher
            // monopolize a shared shelf, especially after a simultaneous drop.
            s.ready=!(house.reserved()&(1<<i))&&!a.wantsSleep()&&!a.pressed&&!a.dragging&&
                !a.pos.moving()&&!a.pos.clingSide()&&!a.bounce.active()&&!a.gesture.amount&&
                !night.forActor(i).kind&&!r.routing()&&!r.freefall&&!r.gripping()&&!r.interiorActing()&&
                lives.m[i].node.id<0&&!lives.pauses.scene[i].active()&&
                (r.bound||a.pos.grounded())&&(i||cfg.orb);
            if(r.bound){
                if(r.surface<0||r.surface>=int(map.surfaces.size())){s.ready=false;continue;}
                auto& e=map.surfaces[r.surface];
                s.ready&=terrain::horizontal(e.kind)&&!r.reroute&&!e.retiring;
                s.support=uintptr_t(e.hwnd)^(uintptr_t(e.generation)<<1);
                s.left=float(e.a.x);s.right=float(e.b.x);
            }
        }
        // On arrival at an outside wall let zy weigh a climb before a
        // prop can reserve either participant and change the social context.
        // Interior shelves and clocks do not use this ground-level grace.
        if(stage.enabled&&!stagePlay.active&&both&&stage.seat[1].ready&&
           !zy.pos.projected()&&zy.pos.screenGrip()&&!focus.active()&&!watch.active()&&
           lives.climbDelay<=0&&lives.m[1].edgeSeconds<4.1f){
            auto& q=zy.pos;
            int room=std::min(q.x()-q.minX(),q.maxX()-q.x());
            if(room<.116f*(q.maxX()-q.minX()))stage.enabled=false;
        }
        if(focus.state()==1&&badge.playable())
            stage.bar[0]={badge.rim(4),badge.rim(206),badge.sill(),focus.fraction(now),focus.rest()?2:1};
        if(both&&watch.state()==1&&watchBadge.playable())
            stage.bar[1]={watchBadge.rim(4),watchBadge.rim(206),watchBadge.sill(),watch.fraction(now),3};
        if((focus.active()||watch.active())&&!stage.bar[0].kind&&!stage.bar[1].kind)stage.enabled=false;
        stagePlay.tick(dt,stage);
        if(stagePlay.recoverAt>=0&&cfg.terrain.autonomous&&stage.enabled){
            unsigned free=0;
            for(int i:{0,1})if(stage.seat[i].ready)free|=1u<<i;
            explore.retrieve(lives,world(),desktop.snapshot(),map,cfg.terrain,
                             stagePlay.recoverAt,stagePlay.frame.x,free);
        }
        // Micro-gestures can live inside a pause shorter than the orbit's
        // decay. A full platform performance still owns its original space.
        for(int i:{0,1}){
            const auto& bar=stage.bar[i];
            barSight[i]=bar.kind&&stage.seat[i].ready&&(performers()&(1u<<i))&&
                !menuOpen&&!stagePlay.active&&!show.active()&&!fullscreen;
        }
        rhythm.settle(dt,barSight[0]||barSight[1]);
        if(barSight[0]){
            const auto& bar=stage.bar[0];
            brushX=bar.left+(bar.right-bar.left)*(.295f+.64f*bar.progress);
            brushY=bar.bottom;
        }
        auto& f=stagePlay.frame;
        badge.respond(barSight[0]&&rhythm.glance>.01f?brushX:f.contact,
            barSight[0]?rhythm.glance*.4f:f.bar==0?f.strength:0);
        watchBadge.respond(f.contact,f.bar==1?f.strength:0);
    }
    void neighborGesture(float dt,bool both,bool quiet,double now){
        const bool carrying=dragging||zy.dragging;
        if(!carrying&&!palm.visible()&&!palm.offered){palm.stable=0;return;}
        const bool bean=carrying?zy.dragging:palm.byBean;
        const Actor& visitor=bean?zy:mainPet();
        const Actor& host=bean?mainPet():zy;
        const auto& ride=explore[!bean];
        const bool available=both&&cfg.orb&&!quiet&&!menuOpen&&!cfg.pass&&!house.reserved()&&
            !house.carrying&&!show.active()&&!sketches.active()&&!night.animating()&&!stagePlay.active&&
            !lives.link.active()&&!lives.prop.present&&friends.scene==Friendship::Free&&
            !friends.passing&&!beats.active()&&!(dragging&&touchOrb)&&pos.sameScreen(zy.pos)&&
            !night.forActor(0).kind&&!night.forActor(1).kind&&!asleep()&&!zy.asleep()&&
            !host.wantsSleep()&&!host.pos.moving()&&host.pos.grounded()&&!host.pos.clingSide()&&
            !ride.gripping()&&!ride.interiorActing()&&!ride.flight()&&lives.m[!bean].node.id<0&&
            host.motion.action()==Action::Idle;
        const bool still=carrying&&(palm.visible()||now-visitor.lastMove>.10);
        palm.tick(dt,available,carrying,still,bean,float(zy.pos.x()-pos.x()),float(zy.pos.y()-pos.y()),
                  float(pos.height()),float(zy.pos.height()));
    }
    void personalMotion(float dt,bool both,bool quiet) {
        const auto w=world();
        const bool together=both&&w.pair()&&w.distance()<int(3.7f*std::max(pos.height(),zy.pos.height()))&&
            std::abs(pos.y()-zy.pos.y())<std::max(pos.height(),zy.pos.height());
        for(int i:{0,1}){
            Actor& a=i?zy:mainPet();
            Actor& peer=i?mainPet():zy;
            const auto& mind=lives.m[i];
            const auto& ride=explore[i];
            const bool free=(i==0||both)&&!stagePlay.playing(i)&&!(w.reserved&(1u<<i))&&!a.wantsSleep()&&!a.pressed&&
                !a.dragging&&!a.pos.thrown()&&!a.pos.clingSide()&&a.pos.grounded()&&
                !night.forActor(i).kind&&!ride.gripping()&&!ride.flight()&&!ride.interiorActing()&&
                !friends.passing&&friends.scene==Friendship::Free&&!sketches.plays(i)&&
                !lives.pauses.scene[i].active()&&(!lives.prop.present||lives.prop.owner!=i);
            a.groundStyle=free&&(mind.node.id<0||mind.node.walk)&&!a.gesture.amount;
            const bool travel=a.groundStyle&&(a.pos.walking()||a.pos.rolling()||(ride.bound&&ride.move()==0));
            const float vx=ride.bound&&!i&&dt>0?float(ride.rollDistance/dt):float(a.pos.vx());
            float strideSpeed=travel?vx/std::max(1,a.pos.height()):0;
            a.walks.contact(dt,strideSpeed,i?a.stride:a.groundRoll.value(),together,peer.wantsSleep());
            a.walks.tick(dt,i,strideSpeed,mind,together,ride.bound||quiet);
            const bool gap=free&&w.enabled&&!quiet&&!a.pos.moving()&&a.walks.id()<0&&
                !a.gesture.amount&&!a.bounce.active()&&!beats.active()&&mind.node.id<0&&
                !lives.link.active()&&a.motion.action()==Action::Idle&&(!i||!a.bean.active());
            a.feelings.tick(dt,i,lives,gap,w.side(i),together,peer.asleep(),a.orbit.phase,
                            localHour,&peer.feelings,
                            faces::Actor::facing(a.submitted,peer.submitted,w.side(i)));
        }
    }
    void submit(Actor& a,bool both) {
        a.submitted=a.pose();a.ball=a.orbit.point();
        a.composed=show.apply(friends,*this,zy,a.little,pointer.x,pointer.y,a.submitted,a.ball);
        if(!a.composed)a.composed=sketches.apply(a.little,a.submitted,a.ball);
        if(!a.composed)a.composed=lives.pose(world(),a.little,a.submitted,a.ball);
        const auto& rest=night.forActor(a.little);
        a.seatRise=rest.support(a.pos.height(),a.little?pos.height():zy.pos.height());
        if(rest.kind){rest.apply(a.little,a.submitted,a.ball);a.composed=true;}
        const auto& ride=explore[a.little];
        const bool styled=a.groundStyle&&a.walks.apply(a.submitted,a.stride,1.f,a.groundRoll.value());
        if(styled)a.composed=true;
        if(!ride.bound&&ride.probe>0&&!a.composed&&!a.asleep()&&a.pos.grounded()){
            ride.shape(a.submitted,a.stride,a.gait);
            if(!a.little)ride.hand(a.ball,&a.submitted);
        }
        if(ride.bound&&!a.asleep()){
            ride.shape(a.submitted,a.stride,a.gait);
            if(!a.little){
                a.ball=Orbit::at(orbit.phase+a.submitted.orbAngle);
                a.ball.x*=1+a.submitted.orbRadius;
                a.ball.y*=1+a.submitted.orbRadius;
            }
        }
        if(styled&&!a.little)a.walks.hand(a.ball);
        FaceRig eyelids;
        if(!rest.kind&&!a.asleep()&&!a.dragging&&!(house.reserved()&(1<<a.little))&&
           !friends.passing&&!sketches.plays(a.little)&&!lives.prop.present&&!ride.gripping()&&
           !lives.link.active()&&!show.active()&&friends.scene==Friendship::Free){
            eyelids=a.feelings.take.apply(a.little,a.submitted,a.ball);
            if(cfg.orb&&feelings.signal>0&&!a.pressed&&lives.m[a.little].node.id<0){
                if(!a.little)feelings.invite(a.submitted,a.ball);
                else if(a.motion.action()==Action::Idle&&!a.pos.moving()&&!a.bean.active()){
                    float t=1.18f-feelings.signal;
                    float glance=reaction::arc(t,.19f,.51f,1.04f);
                    int side=-feelings.signalSide;
                    a.submitted.yaw+=(side*.39f-a.submitted.yaw)*glance;
                    a.submitted.gazeX+=(side*.86f-a.submitted.gazeX)*glance;
                }
                a.composed=true;
            }
            if(eyelids.weight>0)a.composed=true;
        }
        a.gpu.eyelids(a.little,eyelids);
        if(a.contactWeight>.002f&&!a.asleep()){
            const float w=a.contactWeight,side=a.contactSide*w;
            auto& pose=a.submitted;
            pose.gazeX+=.48f*side;
            if(a.touchOrb){
                pose.orbPulse+=.13f*w;pose.pitch+=.1f*w;
            }else{
                pose.stretch-=(a.little?.054f:.037f)*w;
                pose.bend-=(a.little?.047f:.033f)*side;
                pose.eyeOpen*=1-.16f*w;
                if(a.little){
                    pose.lag-=.20f*w;
                    pose.tapLeft-=.25f*(w-side);pose.tapRight-=.25f*(w+side);
                }
            }
        }
        beatPose(a,a.submitted,a.ball);
        if(ride.bound&&!a.little&&!a.asleep())ride.hand(a.ball,&a.submitted);
        if(a.motion.touchedAwake()){
            float t=a.motion.wakeAge(),d=float(a.motion.wakeSide());
            float check=reaction::arc(t,.09f,.48f,1.18f);
            if(!a.little&&cfg.orb)reaction::reach(a.ball,d*1.05f,.66f,1.06f,check);
            if(a.little&&rest.cap()){
                a.submitted.rub=d*.86f*check;a.submitted.dab=.61f*check;
            }
            a.composed=true;
        }
        if(stagePlay.playing(a.little)&&!a.dragging&&!a.asleep()&&!a.pressed&&!rest.kind){
            stagePlay.frame.apply(a.little,a.submitted,a.ball);
            a.composed=true;
        }
        if(!a.wantsSleep()&&!rest.kind&&!(house.reserved()&(1<<a.little))){
            auto& p=a.submitted;
            if(!a.pressed&&!a.dragging){
                rhythm.shape(a.little,p,a.ball);
                if(barSight[a.little]&&rhythm.glance>.001f){
                    float k=rhythm.glance;
                    p.gazeY+=.81f*k;p.pitch+=.095f*k;
                    if(a.little){p.eyeWide+=.1f*k;p.tapRight+=.28f*k;}
                    else{
                        float scale=2.f/std::max(1,pos.height());
                        float x=std::clamp((brushX-pos.x())*scale,-1.21f,1.21f);
                        float y=std::clamp((pos.y()-brushY)*scale-.19f,.78f,1.33f);
                        reaction::reach(a.ball,x,y,1.08f,k);p.gazeX+=x*.54f*k;
                    }
                }
                if(both&&friends.echo>0&&friends.lead!=a.little&&!focus.active()&&
                   pos.sameScreen(zy.pos)&&friends.scene==Friendship::Free&&!lives.link.active()&&
                   lives.m[a.little].node.id<0&&!lives.pauses.scene[a.little].active()){
                    float t=1.7f-friends.echo,attend=reaction::arc(t,0,.31f,1.48f);
                    if(friends.touch==Friendship::Orb){
                        auto point=orbit.point();
                        float seek=reaction::ease((.14f-point.z)/.82f)*attend;
                        p.roll+=.21f*seek*Friendship::side(*this,zy);
                        p.gazeY+=.72f*attend*point.y;p.gazeX+=.32f*point.x*attend;
                        p.eyeWide+=.18f*seek;
                    }else if(friends.touch==Friendship::Skirt){
                        float toward=reaction::arc(t,.45f,.83f,1.66f);
                        reaction::reach(a.ball,Friendship::side(*this,zy)*(.62f+.53f*toward),
                            .43f-.67f*toward,1.07f,std::max(toward,attend));
                        p.pitch-=.12f*attend;p.gazeY-=.41f*attend;
                    }
                }
            }
            a.finger.shape(a.little,a.dragging,p,a.ball);
            if(palm.visible()){palm.shape(a.little,p,a.ball);a.composed=true;}
        }
        house.transit.pose(a.little,house.s,a.submitted,a.ball);
        if(house.enabled&&house.s.pet[a.little].site==prune::world::Desktop)
            house.petals.pet[a.little].react(a.little,a.submitted,a.ball,a.dragging||friends.passing,a.asleep());
        const auto& path=house.transit.route[a.little];
        const int duck=ride.bound&&!a.asleep()&&!a.dragging&&!rest.kind&&!path.atEdge()?
            int(std::lround(ride.conceal()*a.pos.height())):0;
        a.seatRise-=duck;
        a.present(cfg,(!a.little&&path.handOut&&prune::world::Transit::crossing(house.s.pet[0]))||friends.passing||(lives.prop.orb()&&lives.prop.present),&friends,
             both&&pos.sameScreen(zy.pos)?Friendship::side(*this,zy)*(a.little?-1:1):0,this,&path,
             duck?int(std::lround(ride.foot.point.y)):INT_MAX,
             stagePlay.playing(a.little)&&!a.dragging&&!a.asleep()&&!rest.kind?&stagePlay.frame:nullptr);
    }
    bool animatingSupport(int i) const {
        const auto& r=i?explore.z:explore.p;
        return r.bound&&(r.routing()||r.freefall||r.slide>0||r.brace>0||
                         r.changeTime<.095||std::abs(r.balance)>.055||r.interiorActing());
    }
    void gameMode(double now){
        const bool requested=games.poll(now,cfg.terrain.avoidFullscreen,manualStay,verify,gameSample);
        if(gameStay==requested){
            if(gameStay){
                // Windows can restore a layered surface on shell/display changes.
                // Reassert shelter without re-entering or restarting the clocks.
                for(HWND w:{hwnd,zy.hwnd,house.n.hwnd,passingWindow})
                    if(w&&IsWindowVisible(w))ShowWindow(w,SW_HIDE);
            }
            return;
        }
        gameStay=requested;
        lastFrame=now;checkScreen=nextFrame=0;
        if(!requested){
            house.shelter(false);
            forceTerrain=true;listen();
            return;
        }
        // Suppress every visible layer before the off-camera transfer. Do
        // not play a route across a game or put a window over its controls.
        inputSource.stop();
        if(picker.active()){picker.cancel();markTarget={};}
        railPreview.close();terrainView.close();
        if(observing)desktop.watch(0,0);
        trackPageDrag=dividerHeld=false;recentResize=0;
        cancelHeld();delayed=nullptr;taps=0;
        takeControl(3,"游戏时回家");
        explore.reset(world());
        clearBeats();show.stop();show.clicks={};palm={};night={};
        sketches.cast=-1;stagePlay.active=stagePlay.loose=false;stagePlay.recoverAt=-1;
        effect.hide();bedding[0].hide();bedding[1].hide();capOrdered=false;
        badge.close();watchBadge.close();
        if(passed){ShowWindow(passingWindow,SW_HIDE);ballFrames.hide();passed=false;}
        for(auto* a:{&mainPet(),&zy}){
            ShowWindow(a->hwnd,SW_HIDE);
            a->pos.freeze();a->bounce={};a->groundRoll={};a->finger={};
            a->motion.trigger(Action::Idle);a->resetBean();a->renderedSize=0;
        }
        if(house.enabled){
            house.shelter(true);
            house.tick(0,displays.front(),focus.active(),true,true,false,true);
            house.present(0);
            previousReserve=house.reserved();
        }
    }
    bool tickFocus(double now){
        if(!focus.tick(now))return false;
        if(!focus.rest()){
            if(house.enabled)house.s.emit(prune::world::Focus,3,L"一起专注",L"完成了一轮专注，小屋也记住了今天的努力。");
            lives.event("finish",0);
        }
        return true;
    }
    void update(double now) {
        syncLanguage();
        gameMode(now);
        if(gameStay){
            tickFocus(now);
            lastFrame=now;nextFrame=now+.25;
            return;
        }
        if(show.preview>=0){lastFrame=now;nextFrame=now+.20;return;}
        float dt=std::clamp(float(now-lastFrame),0.f,.4f);
        lastFrame=now;
        refreshTerrain();
        if(picker.active()){
            if(!useTerrain()||fullscreen||!desktop.interior(markTarget))picker.cancel();
            else{
                picker.tick(now);
                terrain::Window owner{};terrain::Box line{};unsigned dpi=0;
                if(picker.take(owner,line,&dpi)&&owner==markTarget.hwnd&&desktop.addRail(markTarget,line,dpi))
                    refreshTerrain(true);
            }
            if(!picker.active())markTarget={};
        }
        if (held()&&!verify&&!house.carrying) {
            Actor& who=pressed?mainPet():zy;
            POINT p;
            if (GetCursorPos(&p)) move(who,p);
            int primary=GetSystemMetrics(SM_SWAPBUTTON)?VK_RBUTTON:VK_LBUTTON;
            if (!(GetAsyncKeyState(primary)&0x8000)) up(who,false);
        }
        if(delayed&&!held()&&now>=doubleAt) {
            Actor* target=delayed;delayed=nullptr;
            if(!show.active()&&!target->wantsSleep()&&!cfg.paused&&!focus.state())command(Toss,target);
        }
        worldTick(dt,now);
        if (tickFocus(now)) {
            bool show=!cfg.paused&&!held();
            if(show&&focus.rest()){
                rhythm.rest=0;
                for(int i=0;i<=int(cfg.friendVisible);++i){
                    auto& a=i?zy:mainPet();
                    if(house.hidden(i)){
                        if(house.s.pet[i].action!=prune::world::Sleep)house.touch[i]=.36f;
                    }else if(!a.wantsSleep())a.motion.engaged();
                }
            }else if(show){
                rhythm.finish=0;
                if(house.reserved()){
                    for(int i:{0,1}){
                        if(house.hidden(i)){
                            if(house.s.pet[i].action!=prune::world::Sleep)house.touch[i]=.72f;
                        }else if(!house.s.pet[i].site)(i?zy:mainPet()).motion.perform(Action::Happy);
                    }
                }else{
                    friends.start(Friendship::Celebrate,*this,zy,cfg.friendVisible);
                    friends.stage=-1;motion.trigger(Action::Idle);
                    if(cfg.beat.enabled&&cfg.beat.duet)beats.celebrate();
                }
            }
        }
        if (test==2&&now>=playAt) {
            constexpr Action sequence[]={Action::Click,Action::Jump,Action::Roll,Action::Shy,
                                         Action::Happy,Action::Click,Action::Deadpan,Action::Happy};
            play(*this,sequence[playIndex%8],.35f,.2f);
            if (cfg.friendVisible) play(zy,sequence[(playIndex+3)%8],-.22f,.21f);
            if (playIndex%4==0) pos.bounce(pos.x()<(pos.minX()+pos.maxX())/2?1:-1);
            if (playIndex%4==2&&cfg.friendVisible&&!zy.wantsSleep()) zy.pos.walkTo(zy.pos.x()<(zy.pos.minX()+zy.pos.maxX())/2?zy.pos.maxX():zy.pos.minX(),3.f);
            ++playIndex;playAt=now+1.05;
        }
        const bool both=cfg.friendVisible;
        if (!cfg.paused) {
            POINT pt{};
            bool track=cfg.follow&&!cfg.pass&&!held()&&(!asleep()||(both&&!zy.asleep()))&&
                (verify&&testPointer? (pt=simulated,true):(!test&&GetCursorPos(&pt)));
            if(track&&(pointer.x!=pt.x||pointer.y!=pt.y)) {
                auto close=[&](const Actor& a) {
                    return std::hypot(pt.x-a.pos.x(),pt.y-a.pos.y())<a.pos.height()*2.75;
                };
                if (close(*this)||(both&&close(zy))) attentionUntil=now+1.35;
                pointer=pt;
            }
            bool moving=pos.moving()||(both&&zy.pos.moving());
            bool quiet=focus.active()||fullscreen;
            bool pointerBefore=show.active();
            if(!house.reserved()||(show.active()&&!(show.cast(show.id)&house.reserved())))
                show.tick(dt,pt.x,pt.y,*this,zy,both,track&&!menuOpen&&!fullscreen,
                      held()||focus.state()||(friends.scene!=Friendship::Free&&friends.scene!=Friendship::Nap)||friends.queued);
            if(!pointerBefore&&show.active())for(int i:{0,1})if(show.cast(show.id)&(1<<i))lives.event("pointer",i);
            if(now>=nextClock){
                SYSTEMTIME local{};GetLocalTime(&local);
                localHour=verify?12:int(local.wHour);nextClock=now+30;
            }
            gathering=delayed==&mainPet();zy.gathering=delayed==&zy;
            rhythm.tick(dt,watch.state()==1,watch.elapsed(now));
            animateTerrain(dt,pt,track,quiet,now,false);
            night.conditions(lives,localHour,cfg.orb);
            night.tick(dt,*this,zy,both,friends,house.reserved());
            sketches.tick(lives,world());
            beatFrame(dt);
            shelfMotion(dt,both,now);
            personalMotion(dt,both,quiet);
            neighborGesture(dt,both,quiet,now);
            if (moving&&!(pos.moving()||(both&&zy.pos.moving()))) dirty();
        }
        if(!cfg.paused)ripple.present(hwnd,cfg.topmost,verify,cfg.beat,displays);
        // Share an absolute deadline across both sleepers. Reuse their depth
        // masks and bedding together if a fast companion asks for extra ticks.
        const double restStep=1./(gpu.software()?24:30);
        const bool restFrame=now+.002>=restDue;
        if(restFrame)restDue=(restDue>now-restStep*.65?restDue:now)+restStep;
        // The room has its own animation budget. Its snow, lamps and vines
        // should not push a quiet pair on the desktop to the room frame rate.
        // Keep the normal desktop idle cadence. Only the GPU submission can
        // be skipped. Movement, input, perception and physics still tick.
        const bool roomOnly=house.enabled&&house.n.drawer.level==2&&!house.reserved()&&
            !house.carrying&&!house.petals.reacting()&&!held()&&!palm.visible()&&
            !stagePlay.active&&!sketches.active()&&!show.active()&&!night.animating()&&
            !beats.active()&&!ripple.active()&&!lives.active()&&!lives.prop.present&&
            friends.scene==Friendship::Free&&friends.echo<=0&&!friends.passing&&
            rhythm.rest>=1.6f&&rhythm.hour>=.55f&&now>=attentionUntil;
        for (Actor* a:{&mainPet(),&zy}) {
            if (a->little&&!both) continue;
            if(house.hidden(a->little)){
                if(IsWindowVisible(a->hwnd))ShowWindow(a->hwnd,SW_HIDE);
                a->renderedSize=0;continue;
            }
            const bool sleeping=a->asleep()&&!a->active()&&!night.forActor(a->little).animating();
            // The travelling actor owns the high refresh budget. Its idle
            // companion can reuse the previous surface between pose updates.
            const bool passive=!palm.visible()&&!sketches.plays(a->little)&&!a->active()&&!a->pressed&&!animatingSupport(a->little)&&!show.active()&&!beats.active()&&
                !night.animating()&&!lives.active()&&friends.scene==Friendship::Free&&
                (a->little?pos.moving():(both&&zy.pos.moving()));
            const bool roomIdle=roomOnly&&!a->active()&&!a->pressed&&!a->gesture.amount&&
                !explore[a->little].bound&&explore[a->little].probe<=0;
            const bool refresh=!cfg.paused&&((sleeping||roomIdle)?restFrame:
                !passive||now-a->lastDraw>=1./60-.001);
            if (refresh||a->renderedSize!=a->pos.height()||(!a->little&&passed!=(friends.passing||house.transit.route[0].handOut))) {
                // Submit both GPU command streams before waiting for either
                // staging texture. Both still publish inside this same tick.
                a->queuedLayer=both&&!house.hidden(0)&&!house.hidden(1)&&
                    friends.scene!=Friendship::Secret&&!gpu.software();
                submit(*a,both);
            }
            else if(a->drawnX!=a->pos.x()||a->drawnY!=a->pos.y()) a->shift(true);
            if (!IsWindowVisible(a->hwnd)) ShowWindow(a->hwnd,SW_SHOWNOACTIVATE);
        }
        finishLayer();
        zy.finishLayer();
        if(verify&&inputAt>0) {
            latency=int(std::lround(1000000*(seconds()-inputAt)));
            inputAt=0;
        }
        if (friends.scene==Friendship::Peek&&!behind) {
            SetWindowPos(zy.hwnd,hwnd,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
            behind=true;
        } else if (friends.scene!=Friendship::Peek) behind=false;
        const bool helping=both&&friends.scene==Friendship::Secret&&friends.stage==2&&
                           friends.secret==11&&!friends.orbWipe;
        if(helping&&!helpFront)
            SetWindowPos(hwnd,zy.hwnd,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
        helpFront=helping;
        worldPresent(dt);
        drawPass();
        bedding[0].bedtime(hwnd,cfg.topmost,verify,night.plum,mask(),zy.mask(),int(frames));
        // The solo cap belongs to zy. Keep that pair behind the fruit
        // even when its cached sleeping pose outlives several rolling frames.
        bedding[1].bedtime(zy.hwnd,cfg.topmost,verify,night.bean,mask(),zy.mask(),int(zy.frames));
        if(!bedding[1].visible())capOrdered=false;
        else if(!capOrdered)capOrdered=bedding[1].behind(hwnd);
        if(both&&friends.stage==2&&(friends.scene==Friendship::Spar||
                                  (friends.scene==Friendship::Secret&&friends.secret>=5))) {
            effect.present(hwnd,(pos.x()+zy.pos.x())/2,pos.y()+pos.height()/2,pos.height(),
                           cfg.topmost,verify,friends.scene==Friendship::Spar?-1:friends.secret,
                           friends.time,Friendship::side(*this,zy),mask(),zy.mask(),friends.orbWipe,cfg.orb);
        } else if(sketches.active()){
            effect.play(hwnd,cfg.topmost,verify,house.hidden(0)?Blocker{}:mask(),
                        both&&!house.hidden(1)?zy.mask():Blocker{},sketches);
        } else if(lives.prop.present){
            const auto& item=lives.prop;
            effect.life(hwnd,cfg.topmost,verify,mask(),both?zy.mask():Blocker{},item,
                        lives.link.step==life::Using?item.u:0);
        } else if(stagePlay.active){
            effect.onShelf(hwnd,cfg.topmost,verify,mask(),both?zy.mask():Blocker{},stagePlay.frame);
        } else effect.hide();
        terrainOverlay(now);
        if(verify)observer.publish(now,lives,world());
        clocks(now);
        bool sleepingVisible=(!house.hidden(0)&&asleep())||(both&&!house.hidden(1)&&zy.asleep());
        bool playing=stagePlay.active||sketches.active()||night.animating()||show.active()||(friends.scene!=Friendship::Free&&friends.scene!=Friendship::Nap);
        bool fast=held()||(!cfg.paused&&palm.visible())||(!cfg.paused&&(rhythm.rest<1.6f||rhythm.hour<.55f||friends.echo>0))||(!cfg.paused&&((!house.hidden(0)&&active())||(both&&!house.hidden(1)&&zy.active())||playing||beats.active()||ripple.active()));
        int fps=fast?(gpu.software()?30:60):(sleepingVisible||focus.active())?(gpu.software()?24:30):
                cfg.orb?(gpu.software()?20:30):both?20:12;
        if(fullscreen&&!fast)fps=8;
        if(lives.active()&&!playing&&!held()&&!beats.active()&&!ripple.active()&&!pos.moving()&&
           (!both||!zy.pos.moving())&&!bounce.active()&&(!both||!zy.bounce.active())){
            // A slow look or nod needs fewer submissions than an airborne prop.
            const auto step=lives.link.step;
            const bool flight=lives.prop.present||step==life::Give||step==life::Returning||step==life::Lend||
                              step==life::Missing||step==life::Found||step==life::Catching;
            fps=gpu.software()?30:(flight||fast||lives.link.active())?60:30;
        }
        const bool showingClock=badge.open()||watchBadge.open();
        if(!cfg.paused&&!fullscreen&&!gpu.software()){
            for(int i=0;i<=int(both);++i){
                Actor& a=i?zy:mainPet();
                const auto& r=explore[i];
                const bool inMotion=r.bound?(!a.asleep()&&animatingSupport(i)):a.pos.moving();
                if(!house.hidden(i)&&(inMotion||a.dragging))fps=std::max(fps,refreshRate[i].at(a.pos,now));
            }
        }
        if(house.enabled){
            if(house.hidden(0)&&house.hidden(1)&&!house.n.drawer.level)fps=6;
            fps=std::max(fps,house.fps());
            if(house.hot())fps=std::max(fps,60);
        }
        if(picker.active()||badge.moving()||watchBadge.moving()) nextFrame=now+1./std::max(fps,60);
        else if(cfg.paused&&!held()) nextFrame=house.enabled?now+1./std::max(6,house.fps()):showingClock?now+1./16:1e30;
        else{
            const double step=1./(showingClock?std::max(16,fps):fps);
            // Keep the cadence when a timer wakes a little late. Never
            // issue a burst of catch-up renders after a genuine stall.
            const double slip=nextFrame>0&&fps>=24?std::clamp(now-nextFrame,0.,.24*step):0.;
            nextFrame=now+step-slip;
        }
        // An idle or paused renderer should not sleep through the start of
        // a game. At normal rates, sample on the next regular frame instead.
        if(cfg.terrain.avoidFullscreen)nextFrame=std::min(nextFrame,now+.25);
    }
    LRESULT probe(Actor& a,WPARAM code,LPARAM lp) {
        if(!verify) return 0;
        if(!code) return a.frames;
        if(code<=4) {
            show={};night={};delayed=nullptr;testPointer=false;
            test=code==4?0:int(code);playAt=0;playIndex=0;
            cfg.paused=false;friends.stop();motion=Motion(42);zy.motion=Motion(101);
            if(code==3) command(SleepBoth); // Same stop-walking and sleep transition as the menu.
            if(code==4&&measuring) {measuring=false;setStyle();}
            nextFrame=0;return 1;
        }
        switch (code) {
        case 394:return int(rhythm.glance*1000);
        case 395:return int(rhythm.rest*100);
        case 396:return int(rhythm.finish*100);
        case 397:return int(rhythm.hour*100);
        case 398:return int(a.finger.charge*1000);
        case 399:return int(a.finger.force*1000);
        case 400:return int(a.finger.pull*1000);
        case 401:return int(reply.weight()*1000);
        case 402:return int(friends.touch);
        case 407:return palm.visible()?1+int(1000*palm.age):0;
        case 408:
            if(lp< -1||lp>2||!house.enabled)return 0;
            gameSample=int(lp);games.next=nextFrame=0;return 1;
        case 409:return gameStay;
        case 410:return manualStay;
        case 411:return (IsWindowVisible(hwnd)?1:0)|(IsWindowVisible(zy.hwnd)?2:0)|
            (house.n.revealed?4:0)|(badge.open()?8:0)|(watchBadge.open()?16:0)|
            (bedding[0].visible()||bedding[1].visible()?32:0)|(effect.visible()||passed?64:0);
        case 412:return house.backOutside;
        case 413:return inputSource.mask();
        case 414:return house.sheltered;
        case 415:cfg.terrain.avoidFullscreen=lp!=0;games.next=nextFrame=0;return 1;
        case 404:return int(delayed!=nullptr);
        case 405:return int((barSight[0]?1:0)+(barSight[1]?2:0));
        case 406:
            // Test-only exclusion. Never expose actual window or application names.
            if(lp==1)cfg.terrain.excluded=L"PruneVerificationOnly.exe";
            return cfg.terrain.excluded==L"PruneVerificationOnly.exe";
        case 5: return int(a.motion.action());
        case 6: return (tray?1:0)|(cfg.pass?2:0)|(cfg.topmost?4:0)|(cfg.paused?8:0)
                        |(cfg.follow?16:0)|(saveFailed?32:0)|(a.pressed?64:0)|(a.pos.moving()?128:0);
        case 7: return a.pos.height();
        case 8: return a.pos.x();
        case 9: return a.pos.y();
        case 10: return a.gpu.frame().alpha(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
        case 11: return a.gpu.samples();
        case 12: return a.little?cfg.zyDip:cfg.dip;
        case 13: return int(displays.size());
        case 14: return int(a.motion.pose().dent*1000);
        case 15: return int(a.pose().eyeOpen*1000);
        case 16: return int(a.pose().gazeX*1000);
        case 17: return a.gpu.software();
        case 18: return int(menuOpen);
        case 19: return cfg.gravity;
        case 20: return cfg.orb;
        case 21: return a.pos.grounded();
        case 22: return a.landings;
        case 23: command(Reset);measuring=true;setStyle();return 1;
        case 24: return int(orbit.phase*1000);
        case 25: return cfg.friendVisible;
        case 26: return cfg.roam;
        case 27: return cfg.spin;
        case 28: return int(friends.scene);
        case 29: return a.bounce.spinning();
        case 30: return focus.left(seconds());
        case 31: return focus.state();
        case 32: return friends.games;
        case 33: focus.shorten(seconds());return 1;
        case 34: friends.requestSoon();attentionUntil=0;return 1;
        case 35: return a.rearFrames;
        case 36: return friends.handoffs;
        case 37: return friends.hiddenFrames;
        case 38: return int(std::abs(a.gait)*1000);
        case 39: return passed&&IsWindowVisible(passingWindow);
        case 40: return badge.progress();
        case 42: return badge.width();
        case 43: return badge.moving();
        case 44: badge.design(int(lp));nextFrame=0;return 1;
        case 45: badge.dpi(int(lp));nextFrame=0;return 1;
        case 46: focus.seek(int(lp),seconds());nextFrame=0;return 1;
        case 47: badge.pointer(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));nextFrame=0;return 1;
        case 48: return badge.frames();
        case 49: nextFrame=0;return badge.record();
        case 50:
            renderedSize=zy.renderedSize=passSize=0;
            nextFrame=0;
            return liveFrames.open(L"Body")&&zy.liveFrames.open(L"Zy")&&ballFrames.open(L"Ball");
        case 51: return zy.beanState();
        case 52: return focus.rest();
        case 53: return cfg.customMinutes;
        case 71:
            if(lp<0||(lp>=Friendship::secretCount&&lp!=111)||friends.scene!=Friendship::Free)return 0;
            friends.requestSoon();friends.preview=int(lp);attentionUntil=0;nextFrame=0;return 1;
        case 72: return friends.scene==Friendship::Secret?friends.secret:-1;
        case 73: return friends.stage;
        case 74: return int(friends.time*1000);
        case 75: return effect.record();
        case 76: verifyAutoplay=lp!=0;return 1; // real scheduler in an isolated test window
        case 77: return std::lround(100000+1000*a.submitted.yaw);
        case 78: return std::lround(100000+1000*a.submitted.roll);
        case 79: return std::lround(100000+1000*a.submitted.pitch);
        case 80: return std::lround(1000*a.motion.pose().lift);
        case 81: return 1+a.pos.clingSide();
        case 82: return a.pos.thrown();
        case 83: return friends.visitor;
        case 84: return std::lround(1000*a.submitted.wallTurn);
        case 85: return ripple.record();
        case 86: {
            // Foreground-only verification events carry no keyboard identity.
            RAWINPUT packet{};
            if(lp<1||lp>6)return 0;
            packet.header.dwType=(lp==1||lp==4)?RIM_TYPEKEYBOARD:RIM_TYPEMOUSE;
            if(lp==4)packet.data.keyboard.Flags=RI_KEY_BREAK;
            if(lp==2)packet.data.mouse.usButtonFlags=RI_MOUSE_LEFT_BUTTON_DOWN;
            if(lp==3)packet.data.mouse.usButtonFlags=RI_MOUSE_WHEEL;
            if(lp==5)packet.data.mouse.usButtonFlags=RI_MOUSE_RIGHT_BUTTON_UP;
            return pulse(ActivitySource::classify(packet));
        }
        case 87: { // Three selectors use a packed message only in isolated tests.
            if(lp<0||lp>26)return 0;
            BeatOptions b=cfg.beat;
            b.mode=lp%3;b.intensity=(lp/3)%3;b.focus=lp/9;
            options(b);return 1;
        }
        case 88: return std::lround(1000*beats.velocity());
        case 89: testDevices=lp==1;listen();return inputSource.mask();
        case 90: {
            const auto& b=cfg.beat;
            const int values[]={b.enabled,b.keyboard,b.mouse,b.body,b.orbit,b.tap,b.dent,b.waves,b.glow,
                 b.duet,b.mode,b.intensity,b.focus,b.motion,b.speed,b.force,b.depth,b.ripple,b.sensitivity};
            return lp>=0&&lp<19?values[lp]:-1;
        }
        case 91:return std::lround(10000+10000*a.submitted.stretch);
        case 92:return std::lround(1000+1000*a.submitted.tapLeft);
        case 93:return std::lround(1000+1000*a.submitted.tapRight);
        case 94:return std::lround(1000+1000*a.submitted.orbPulse);
        case 95:return ripple.active();
        case 96:return a.pos.rolling();
        case 97:return latency;
        case 98:return std::lround(10000+10000*a.submitted.lift);
        // These frame controls only exist behind the isolated --verify guard.
        case 100:
            if(lp< -1||lp>=Performance::total)return 0;
            show={};show.preview=int(lp);nextFrame=0;
            if(lp<0){lastFrame=seconds();return 1;}
            friends.stop();clearBeats();
            return std::lround(1000*Performance::duration(int(lp)));
        case 101:
            if(show.preview<0||lp<0)return 0;
            show.stamp=std::min(.001f*lp,Performance::duration(show.preview));
            orbit.phase=std::fmod(.72f*show.stamp,6.28318531f);
            zy.clock=.82f*show.stamp;
            submit(*this,true);submit(zy,true);return 1;
        case 102:return show.current(friends);
        case 103:
            testPointer=true;simulated={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            nextFrame=0;return 1;
        case 104:
            if(lp<0||lp>=MoveDeck::Count)return 0;
            friends.queuedAct=int(lp);friends.requestSoon();attentionUntil=0;return 1;
        case 105:return friends.act;
        case 106:return bedding[0].record(L"Bed")&&bedding[1].record(L"BlueCap");
        case 107:return int(night.forActor(a.little).kind);
        case 108:return std::lround(night.forActor(a.little).time*1000);
        case 109:return watch.state();
        case 110:return watch.elapsed(seconds());
        case 111:return watchBadge.progress();
        case 112:watchBadge.pointer(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));nextFrame=0;return 1;
        case 113:watch.seek(int(lp),seconds());nextFrame=0;return 1;
        case 114:nextFrame=0;return watchBadge.record(L"Stopwatch");
        case 115:watchBadge.dpi(int(lp));nextFrame=0;return 1;
        case 116:return watchBadge.frames();
        case 120:
            if(!lp){observer.close();return 1;}
            if(!observer.open())return 0;
            observer.publish(seconds(),lives,world());return 1;
        case 121:
            lives.interrupt(world(),"新情境");friends.stop();show={};night={};
            lives=life::Life(unsigned(lp));friends.rng=lives.seed;sketches={};
            verifyAutoplay=true;test=1;attentionUntil=0;nextFrame=0;return 1;
        case 122:
            if(lp<0||lp/1000>=12||lp%1000>100)return 0;
            lives.m[lp/6000].needs[lp/1000%6]=float(lp%1000)*.01f;return 1;
        case 123:
            if(lp<0||lp/100>1||lp%100<life::PlayTogether||lp%100>life::Concert)return 0;
            nextFrame=0;return lives.request(world(),lp/100,lp%100,true);
        case 124:lives.forceLose=lp!=0;return 1;
        case 125:return lives.link.step;
        case 126:return lives.m[lp==1].node.id+1;
        case 127:return lives.prop.item+1;
        case 128:return lives.stats.completions;
        case 129:return lives.stats.timeouts;
        case 130:{
            // Isolated verification only. Start the same activity at a
            // specified prop and player to compare two rendering passes.
            if(lp<0||lp>=2200||lp%100>=20||lp%1000>=200)return 0;
            int item=lp%100,i=(lp/100)%10,pair=lp/1000;
            lives.interrupt(world(),"切换样本");friends.stop();show={};night={};
            lives=life::Life(182603+item);verifyAutoplay=true;test=1;attentionUntil=0;
            int source=pair?1-i:i;
            lives.link.lead=source;lives.link.goal=pair?life::Share:life::Use;
            lives.link.accepted=true;lives.link.serial=++lives.seq;
            lives.prop.item=item;lives.prop.home=source;
            lives.prop.owner=pair==2?source:i;
            lives.m[1-i].wait=18;
            if(pair==2)lives.joint(world(),life::Open,signals::PropUnpack,signals::Curious);
            else{
                lives.link.step=pair?life::Give:life::Inspect;
                lives.advance(world());
            }
            lives.updateProp(world(),0);
            nextFrame=0;return lives.link.step==life::Using||lives.link.step==life::Open;
        }
        case 140:
            terrainProbe=true;verifyAutoplay=false;cfg.terrain={};test=1;
            gravity(true);cfg.paused=false;cfg.roam=true;measuring=true;setStyle();home();
            desktop.onlyProcess(DWORD(lp));refreshTerrain(true);nextFrame=0;return shelfCount();
        case 141:case 142:{
            terrain::Point point{double(GET_X_LPARAM(lp)),double(GET_Y_LPARAM(lp))};
            int target=terrain::nearest(map,point);
            if(!terrainProbe||target<0)return 0;
            auto& r=explore[a.little];nextFrame=0;
            if(code==141)return r.place(a.pos,desktop.snapshot(),map,target,point);
            return r.route(a.pos,desktop.snapshot(),map,target,point,cfg.terrain);
        }
        case 143:{
            auto& r=explore[a.little];
            return r.bound?(r.flight()?7:int(r.foot.kind)):a.pos.grounded()?0:7;
        }
        case 144:return explore[a.little].move();
        case 145:return desktop.snapshot().revision;
        case 146:return shelfCount();
        case 147:terrainView.enabled=lp!=0;nextFrame=0;return 1;
        case 148:verifyAutoplay=lp!=0;nextFrame=0;return 1;
        case 149:return desktop.stats().scans;
        case 150:return fullscreen;
        case 151:return explore.agent[a.little].trips;
        case 152:return explore.agent[a.little].met;
        case 153:return desktop.stats().tracked;
        case 300:return explore[a.little].saves;
        case 301:return explore[a.little].retreats;
        case 302:return explore[a.little].replans;
        case 303:return explore[a.little].pushes;
        case 304:return explore.agent[a.little].discoveries;
        case 305:return explore[a.little].grip.duration>0;
        case 306:return explore.agent[a.little].waiting;
        case 307:return int(explore.agent[a.little].aim);
        case 308:return explore[a.little].transfers;
        case 310:{
            if(!terrainProbe)return 0;
            if(!lp){desktop.clearInterior();nextFrame=0;return 1;}
            // Isolated recorder fixtures only. Never authorize arbitrary
            // applications through the verification message protocol.
            wchar_t cls[64]{};
            GetClassNameW(HWND(lp),cls,64);
            if(wcscmp(cls,L"Prune.Playground.Panels"))return 0;
            for(auto& window:desktop.snapshot().windows)
                if(window.hwnd==terrain::Window(lp))return desktop.authorize(window,true);
            return 0;
        }
        case 311:return std::count_if(map.surfaces.begin(),map.surfaces.end(),[](auto& s){
            return s.interior!=terrain::Interior::None;});
        case 312:return explore[a.little].bound&&!explore[a.little].flight()?int(explore[a.little].foot.interior):0;
        case 313:return (GetWindowLongPtrW(a.hwnd,GWL_EXSTYLE)&WS_EX_TRANSPARENT)!=0;
        case 314:return desktop.stats().samples;
        case 315:return desktop.stats().timeouts;
        case 316:return desktop.stats().probeUs;
        case 317:return int(1000*explore[a.little].inquiry.concern);
        case 318:return explore.pass.calls;
        case 319:return explore.pass.joined;
        case 320:return explore.pass.declined;
        case 321:return explore.pass.broken;
        case 323:case 325:
            if(!terrainProbe)return 0;
            desktop.dividerPointer(GET_X_LPARAM(lp),GET_Y_LPARAM(lp),lp!=0,code==323);
            return 1;
        case 324:return desktop.sliding();
        case 328:return a.feelings.take.id+1;
        case 329:return a.groundStyle?a.walks.id()+1:0;
        case 330:return int(night.forActor(a.little).style);
        case 331:return a.feelings.draws;
        case 326:return performers();
        case 327:return sketches.active()?1+sketches.cast*50+sketches.stage.id:0;
        case 322:{
            // Local release on the isolated geometry stage. Do not change
            // the pointer, capture input or send messages to another app.
            if(!terrainProbe||!a.little||held()||!desktop.interiorCount())return 0;
            auto& ride=explore.z;
            ride.cancel(a.pos);
            POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            a.pos.restore(pt.x,pt.y,cfg.zyDip,true);
            a.pos.grab(pt.x,pt.y);
            a.pressed=a.dragging=true;a.last=pt;a.lastMove=seconds()-.2;
            up(a,false);
            return ride.grip.manual;
        }
        case 160:return startHouse()&&house.n.enableCapture();
        // Test-only pointer samples exercise the same spring and hit target
        // as GetCursorPos without moving the user's cursor.
        case 220:house.n.sample={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};nextFrame=0;return 1;
        case 221:return int(std::lround(house.n.pull.progress*1000));
        case 222:return int(std::lround(house.n.pull.x*house.n.dragUnit));
        case 223:return int(std::lround(house.n.pull.y*house.n.dragUnit));
        case 224:return int(house.n.drawer.held);
        case 225:return house.roomDraws;
        case 226:return int(std::lround(house.n.pull.leanX*57295.77951f));
        case 227:return int(std::lround(house.n.pull.leanY*57295.77951f));
        case 228:return house.n.pull.opening;
        case 229:return int(house.petals.count());
        case 230:return house.petals.signature;
        case 231:return int(house.pinkDoor);
        case 232:return house.petals.capture(house.n);
        case 233:return house.petals.landed;
        case 234:return int(house.petals.emitted);
        case 235:return house.pendant.capture(house.n);
        case 236:return int(house.n.flowers*1000);
        case 237:return int(house.n.shedFrame);
        case 238:return int(house.n.weightX*1000);
        case 239:return int(house.n.weightY*1000);
        case 240:return int(house.n.strike*1000);
        case 241:return house.petals.pet[a.little].seen;
        case 242:return house.petals.pet[a.little].hits;
        case 243:return house.room.feedback.clicks;
        case 244:return house.n.pull.brushed;
        case 245:return int(house.n.drawer.width*1000);
        case 246:return int(house.panel.moving());
        case 247:return int(house.panel.reveal.opacity()*1000);
        case 248:return int(house.panel.expand*1000);
        case 249:return house.s.prefs.quality;
        case 250:return house.s.prefs.fullscreen;
        case 251:return house.s.prefs.frequency;
        case 252:return house.panel.hot;
        case 161:if(!house.enabled)return 0;house.n.set(int(lp));return 1;
        case 162:return house.n.drawer.level;
        case 163:return house.s.pet[a.little].site;
        case 164:return house.s.pet[a.little].action;
        case 171:if(!house.enabled||lp<0||lp>8)return 0;house.life.weather(house.s,prune::world::Weather(lp));return 1;
        case 172:if(lp<0||lp>23)return 0;house.s.hour=int(lp);house.s.phase=prune::world::Clock::phase(int(lp));return 1;
        case 174:return int(house.s.pet[a.little].visits);
        case 175:return house.page;
        case 176:return house.s.pet[a.little].toy+1;
        case 178:if(!house.enabled)return 0;house.s.inviter=3;house.s.invitation=1;house.s.inviteTime=12;house.n.drawer.cool=0;verifyAutoplay=true;return 1;
        case 179:return house.s.invitation;
        case 180:return int(house.s.weather);
        case 181:house.save();return 1;
        case 182:return int(house.s.pet[a.little].x);
        case 183:return int(house.s.pet[a.little].worldY);
        case 199:return house.s.prefs.docking;
        case 204:if(lp!=1&&lp!=2&&lp!=3)return 0;house.go(int(lp),true);return 1;
        case 205:return int(house.s.pet[a.little].action==-1&&house.s.pet[a.little].site==prune::world::Entering);
        case 206:return int(house.openDoor*1000);
        case 219:
            if(!house.enabled||lp<0||lp>=prune::world::ToyCount)return 0;
            house.life.use(house.s,a.little,-1,int(lp));return 1;
        case 218:if(lp<1||lp>3)return 0;house.go(int(lp),false);return 1;
        case 213:return int(house.transit.route[a.little].stage);
        case 214:return house.s.pet[a.little].play+1;
        case 215:return house.enabled&&house.life.perform(house.s,int(lp)-1);
        case 216:return int(house.s.pet[a.little].phase*1000);
        case 217:return int(house.transit.route[a.little].t*1000);
        case 200:return house.s.prefs.cameraYaw;
        case 201:return int(std::round(house.s.pitch*57295.77951));
        case 207:return house.enabled&&house.startGreet(int(lp)-1,true);
        case 208:return house.greeting.id+1;
        case 209:return int(house.greeting.age*1000);
        case 210:return int(house.n.edgeReach*1000);
        case 211:return house.greeting.waiting;
        case 202:return int(house.n.turning());
        case 203:return int(std::round(house.s.yaw*57295.77951));
        case 184:return house.s.prefs.theme;
        case 185:return house.s.prefs.layout;
        case 186:return house.s.prefs.width;
        case 194:return a.pos.moving();
        case 195:return int(house.hot());
        case 196:return house.fps();
        case 197:return int(house.carrying);
        case 198:return house.reserved();
        case 9301:return stagePlay.mask();
        case 9302:return stagePlay.active?stagePlay.play.group:-1;
        case 9303:return stagePlay.active?stagePlay.play.index:-1;
        case 190:return house.s.prefs.doorY;
        case 191:return house.s.prefs.wallpaper;
        case 192:return house.s.prefs.autoDoor;
        case 189:return lp>=0&&lp<10?int(house.s.furniture[lp].gx()):0;
        case 154:case 155:{
            // Exercise the real sleep stack and roll motor in the isolated verifier.
            if(night.bean.kind!=Night::Stars||!zy.asleep()||!pos.grounded()||a.little)return 0;
            const int x=zy.pos.x()+int(lp);
            if(x<pos.minX()||x>pos.maxX())return 0;
            if(code==154)pos.restore(x,pos.floorY(),cfg.dip,true);
            else pos.rollTo(x);
            nextFrame=0;
            return code==154||pos.rolling();
        }
        case 131:return std::lround(10000*lives.m[lives.link.lead].node.phase());
        case 99:return std::lround(10000+10000*(a.submitted.contactLeft+a.submitted.contactRight));

        }
        return 0;
    }
    LRESULT message(Actor& a,UINT msg,WPARAM wp,LPARAM lp) {
        if (msg==shellRestart&&ready&&!a.little) {tray=false;notify(true);return 0;}
        switch (msg) {
        case WM_INPUT:
            if(ready&&!verify&&!suspended&&inputSource.mask()&&!cfg.paused)
                pulse(ActivitySource::read(lp));
            break; // DefWindowProc releases the foreground input packet.
        case WM_ERASEBKGND: return 1;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_NCHITTEST: {
            if (!ready||transparent()||measuring) return HTTRANSPARENT;
            POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            if(cfg.gravity&&!explore[a.little].gripping()&&a.pos.grounded()&&p.y>=floorAt(a))return HTTRANSPARENT;
            ScreenToClient(a.hwnd,&p);
            return a.gpu.frame().alpha(p.x,p.y)>20?HTCLIENT:HTTRANSPARENT;
        }
        case WM_LBUTTONDOWN:down(a,coordinates(a.hwnd,lp).screen);return 0;
        case WM_LBUTTONDBLCLK:
            // Let a double-click be the middle of a longer code. A third
            // press cancels the pending bounce, never the OS click itself.
            if(!show.clicks.count&&cfg.gravity&&!cfg.paused&&!cfg.pass)command(Toss,&a);
            else {
                down(a,coordinates(a.hwnd,lp).screen);
                if(a.pressed&&cfg.gravity&&!cfg.paused&&!cfg.pass&&show.clicks.count==1){
                    delayed=&a;doubleAt=seconds()+.63;
                }
            }
            return 0;
        case WM_MOUSEMOVE:if(a.pressed) move(a,coordinates(a.hwnd,lp).screen);return 0;
        case WM_LBUTTONUP:if(a.pressed) {move(a,coordinates(a.hwnd,lp).screen);up(a,false);}return 0;
        case WM_CAPTURECHANGED:case WM_CANCELMODE:up(a,true);break;
        case WM_RBUTTONUP:if(!transparent()&&!measuring) menu(coordinates(a.hwnd,lp).screen,a);return 0;
        case WM_COMMAND:command(LOWORD(wp),&a);return 0;
        case trayEvent:
            if (modernTray&&(LOWORD(lp)==WM_LBUTTONUP||LOWORD(lp)==WM_RBUTTONUP)) return 0;
            if (!modernTray&&(LOWORD(lp)==NIN_SELECT||LOWORD(lp)==WM_CONTEXTMENU)) return 0;
            switch (LOWORD(lp)) {
            case NIN_SELECT: case NIN_KEYSELECT: case WM_LBUTTONUP:
                if (cfg.pass) { command(Pass); break; }
                [[fallthrough]];
            case WM_CONTEXTMENU: case WM_RBUTTONUP: {
                POINT p{}; GetCursorPos(&p); menu(p,*this,true); break;
            }}
            return 0;
        case restoreInput:
            if (cfg.pass) command(Pass);
            SetWindowPos(hwnd,cfg.topmost?HWND_TOPMOST:HWND_TOP,0,0,0,0,
                         SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
            return 0;
        case WM_WINDOWPOSCHANGED:
            if(!(reinterpret_cast<WINDOWPOS*>(lp)->flags&SWP_NOZORDER))capOrdered=false;
            break;
        case WM_DPICHANGED: case WM_DISPLAYCHANGE: case WM_SETTINGCHANGE:
            if (ready) {monitorDirty=true;scan(); dirty();}
            return 0;
        case WM_TIMER:
            if (wp==saveTimer) {if (!held()&&(cfg.paused||((house.hidden(0)||!pos.moving())&&(!cfg.friendVisible||house.hidden(1)||!zy.pos.moving())))) save();}
            else if (wp==shellTimer&&!tray) notify(true);
            return 0;
        case WM_POWERBROADCAST:
            suspended=wp==PBT_APMSUSPEND;
            listen();if(suspended)clearBeats();
            if (!suspended) { lastFrame=seconds(); nextFrame=0; }
            return TRUE;
        case meter:return probe(a,wp,lp);
        case WM_QUERYENDSESSION:if(ready){save();house.save();}return TRUE;
        case WM_ENDSESSION:if(wp&&running) DestroyWindow(hwnd);return 0;
        case WM_CLOSE:
            if (verify&&measuring) {DestroyWindow(hwnd);return 0;}
            if(a.little&&running) {
                if(!verify){PostMessageW(hwnd,WM_CLOSE,0,0);return 0;}
                cancelHeld();friends.stop();showFriend(false);dirty();return 0;
            }
            break;
        case WM_DESTROY:
            if(a.little) return 0;
            house.close();inputSource.stop();ripple.hide();terrainView.close();desktop.stop();
            running=false;
            if(ready) {notify(false);save();}
            watchBadge.close();badge.close();
            if (zy.hwnd&&IsWindow(zy.hwnd)) DestroyWindow(zy.hwnd);
            PostQuitMessage(0);return 0;
        }
        return DefWindowProcW(a.hwnd,msg,wp,lp);
    }
    static LRESULT CALLBACK route(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
        Pet* pet=reinterpret_cast<Pet*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if (msg==WM_NCCREATE) {
            pet=static_cast<Pet*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            if (!pet->hwnd) pet->hwnd=w;else pet->zy.hwnd=w;
            SetWindowLongPtrW(w,GWLP_USERDATA,LONG_PTR(pet));
        }
        if (pet) return pet->message(w==pet->hwnd?pet->mainPet():pet->zy,msg,wp,lp);
        return DefWindowProcW(w,msg,wp,lp);
    }
    void open(HINSTANCE instance) {
        lives=life::Life(verify?42u:unsigned(GetTickCount64())^GetCurrentProcessId());
        cfg.load(verify);ui::language.load(cfg.english);scan();gravity(cfg.gravity);
        pos.restore(cfg.x,cfg.y,cfg.dip,cfg.saved);
        if (cfg.friendSaved) zy.pos.restore(cfg.friendX,cfg.friendY,cfg.zyDip,true);
        else parkFriend();
        resetPair();gpu.init();zy.gpu.share(gpu);
        WNDCLASSEXW cls{};
        cls.cbSize=sizeof cls;cls.lpfnWndProc=route;cls.hInstance=instance;cls.style=CS_DBLCLKS;
        cls.hCursor=LoadCursorW(nullptr,IDC_HAND);
        cls.hIcon=icon=LoadIconW(instance,MAKEINTRESOURCEW(1));
        cls.lpszClassName=windowClass;
        if (!RegisterClassExW(&cls)) throw std::runtime_error("RegisterClassEx failed");
        for (Actor* a:{&mainPet(),&zy}) {
            const wchar_t* title=a->little?(verify?L"zy [test]":L"zy"):(verify?L"Prune [test]":L"Prune");
            if (!CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|
                    (cfg.topmost?WS_EX_TOPMOST:0),
                    windowClass,title,WS_POPUP,a->pos.x(),a->pos.y(),1,1,nullptr,nullptr,instance,this))
                throw std::runtime_error("CreateWindowEx failed");
            if(backgroundTest(verify)) omitFromDesktop(a->hwnd);
            if(!a->little||cfg.friendVisible) a->present(cfg);
        }
        ready=true;
        notify(true);
        if(!verify)startHouse();
        gameMode(seconds());
        listen();
        if(!gameStay){
            ShowWindow(hwnd,SW_SHOWNOACTIVATE);
            if(cfg.friendVisible)ShowWindow(zy.hwnd,SW_SHOWNOACTIVATE);
        }
        lastFrame=seconds();
    }
    void run() {
        HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                            TIMER_MODIFY_STATE|SYNCHRONIZE);
        while (running) {
            MSG msg;
            int budget=128;
            while (budget-->0&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
                if (msg.message==WM_QUIT) {running=false;break;}
                TranslateMessage(&msg); DispatchMessageW(&msg);
            }
            if (!running) break;
            if (frameError) std::rethrow_exception(frameError);
            const double delay=frameDelay();
            if (delay<=0) continue;
            bool precise=false;
            if (timer&&delay<.04) {
                LARGE_INTEGER due{};
                due.QuadPart=-std::max<LONGLONG>(1,LONGLONG(delay*1e7));
                precise=SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE)!=FALSE;
            }
            DWORD timeout=precise||delay>1e6?INFINITE:DWORD(std::ceil(delay*1000));
            MsgWaitForMultipleObjectsEx(precise?1:0,precise?&timer:nullptr,timeout,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        }
        if (timer) CloseHandle(timer);
    }
};
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int) {
    int argc=0;
    LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    bool live=argv&&argc==2&&std::wcscmp(argv[1],L"--verify-life")==0;
    bool verify=live||(argv&&argc==2&&std::wcscmp(argv[1],L"--verify")==0);
    bool login=argv&&argc==2&&std::wcscmp(argv[1],L"--startup")==0;
    bool lab=argv&&argc==2&&std::wcscmp(argv[1],L"--life-lab")==0;
    if (argv) LocalFree(argv);
    if(lab)return life::laboratory();
    HANDLE lock=CreateMutexW(nullptr,FALSE,verify?L"Local\\Prune.Pet.Verify.1":L"Local\\Prune.Pet.1");
    if (lock&&GetLastError()==ERROR_ALREADY_EXISTS) {
        HWND other=FindWindowW(windowClass,verify?L"Prune [test]":L"Prune");
        if (other&&!login) PostMessageW(other,restoreInput,0,0);
        CloseHandle(lock); return 0;
    }
    HRESULT ole=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    // Keep GDI+ alive across menu dismissal and creation of the first dial.
    Gdiplus::GdiplusStartupInput gdiplus;
    ULONG_PTR graphics=0;
    int code=1;
    if(Gdiplus::GdiplusStartup(&graphics,&gdiplus,nullptr)==Gdiplus::Ok) {
        code=0;
        Pet app;
        app.verify=verify;
        app.verifyAutoplay=live;
        try {
            app.open(instance);
            if(argc==1 && !verify && app.cfg.missingFile()) {
                // Record the first launch before offering the switch. An absent
                // shortcut on a later launch is a choice, even after a crash.
                app.save();
                if(!app.saveFailed) enableFirstRunStartup(false);
            }
            app.run();
        }
        catch (const std::exception& err) {
            if (IsWindow(app.hwnd)) DestroyWindow(app.hwnd);
            std::string details=err.what();
            std::wstring message=ui::language.english?L"Check the Windows graphics driver. Prune could not start.\n":L"Prune 无法显示，请检查 Windows 图形驱动。\n";
            message.append(details.begin(),details.end());
            if (!verify) MessageBoxW(nullptr,message.c_str(),L"Prune",MB_OK|MB_ICONERROR);
            code=1;
        }
    }
    if (graphics) Gdiplus::GdiplusShutdown(graphics);
    if (SUCCEEDED(ole)) CoUninitialize();
    if (lock) CloseHandle(lock);
    return code;
}
