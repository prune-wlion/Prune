#include "nest_reach.h"
#include "room_space.h"
#include "little_world.h"
#include "nest_cube.h"
#include "door_gestures.h"
#include "nest_prune.h"
#include "nest_zy.h"
#include "nest_duo.h"
#include "nest_extra.h"
#include <cstring>
#include "vine_model.h"
#include <shlobj.h>
#include <shellapi.h>
namespace prune::world {
using namespace gfx;
using std::wstring;
using std::to_wstring;
namespace {
constexpr int widths[]={77,30,24,63,126,22,39,36,33,29};
constexpr int heights[]={85,24,75,31,4,80,277,44,28,26};
int furnishing(const State& s,float x,float y){
    float best=1e4;int index=-1;
    for(int i=0;i<FurnCount;++i){
        auto f=s.furniture[i];auto t=NestCamera(s).plane(x,y,anchorDepth(i));
        float dx=std::abs(t.x-f.gx()),dy=baseHeight(i)-t.y;
        if(i==Rug&&s.pitch>.05f){
            auto hit=NestCamera(s).floor(x,y);
            if(std::hypot((hit.x-f.gx())/130,hit.y/100)<1){best=92;index=Rug;}
        }
        if(i!=Rug&&(s.pitch>.8f||std::abs(s.yaw)>1.2f)){
            auto c=NestCamera(s).project(f.gx(),baseHeight(i)-heights[i]*.45f,anchorDepth(i));
            auto d=std::hypot(x-c.x,y-c.y);
            if(d<best&&d<22+.25f*widths[i]){best=d;index=i;}
            continue;
        }
        float d=dx+std::abs(dy-heights[i]*.45f)+(i==Rug?45:0);
        if(i==Cushion&&dy<13&&dy>=0)d-=12;
        if(dx<=widths[i]+4&&dy>=(i==Rug?-13:-6)&&dy<=heights[i]+8&&d<best){index=i;best=d;}
    }
    return index;
}
int toy(const State& s,float x,float y){
    float best=11;int index=-1;
    for(int j=0;j<ToyCount;++j){
        if(s.pet[0].toy==j||s.pet[1].toy==j)continue;
        auto p=toyHome(s,j);int anchor=toyStorage(s,j);
        p=NestCamera(s).project(p.x,p.y+412-s.furniture[anchor].y(),space::rackDepth(s,j));
        float d=std::hypot(p.x-x,p.y-y);
        if(d<best){best=d;index=j;}
    }
    return index;
}
}
bool Engine::init(HWND parent,Renderer& renderer,life::Life& context,bool verify,Monitor m){
    if(enabled)return true;
    test=verify;main=&renderer;lives=&context;layout(s,0);
    stage.share(renderer);porchStage.share(renderer);plantStage.share(renderer);petals.stage.share(renderer);pendant.stage.share(renderer);
    PWSTR root=nullptr;
    if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&root))){
        auto dir=std::filesystem::path(root)/L"Prune"/(verify?L"verify-world":L"world");
        if(verify)if(auto* slot=_wgetenv(L"PRUNE_WORLD_TEST_SLOT"))dir+=L"-"+to_wstring(wcstoul(slot,nullptr,10));
        CoTaskMemFree(root);
        if(!storage.load(s,context,dir,verify))tell(storage.status(),12);
    }
    // Legacy records contain a row but not a depth. Recover a supported
    // floor position before rendering the first frame of a restored room.
    for(int i:{0,1})if(s.pet[i].site==Inside){
        auto& a=s.pet[i];
        if(tierAt(a.y)==0){
            a.worldY=178;a.x=std::clamp(a.x,49.f,142.f);a.depth=space::loft;
            if(i&&s.pet[0].site==Inside&&s.pet[0].worldY==178&&std::abs(a.x-s.pet[0].x)<56){
                s.pet[0].x=61;a.x=128;
            }
        }else{
            auto safe=space::landing(s,i,{a.x,tierAt(a.y)==2?110.f:space::aisle});
            a.x=safe.x;a.depth=safe.y;
        }
    }
    clock.read(s);
    if(!n.init(s,parent,verify))return false;
    enabled=true;
    n.fit(m);n.paint=[this](gd::Graphics& g,int v){paint(g,v);};
    n.input=[this](Pointer p,float x,float y){press(p,x,y);};
    n.cancel=[this]{pointerRelease();};n.moved=[this]{save();};n.wake=wake;
    return true;
}
void Engine::save(){
    if(!enabled||!storage.writable())return;
    if(backOutside){
        auto stored=s;
        for(int i:{0,1})if(backOutside&(1u<<i))stored.pet[i].site=Desktop;
        if(!storage.save(stored,*lives))tell(storage.status());
    }else if(!storage.save(s,*lives))tell(storage.status());
    timeSave=s.time+45;
}
void Engine::shelter(bool on){
    if(!enabled||sheltered==on)return;
    sheltered=on;n.dirty=true;
    if(!on){
        // Use the ordinary walking and door motors to leave, one at a time.
        leaveAt=s.time+2.4;
        clockAt=0;
        return;
    }
    if(n.hwnd&&GetCapture()==n.hwnd)ReleaseCapture();
    if(n.shortcutReady){
        if(!test)UnregisterHotKey(n.hwnd,208);
        n.shortcutReady=false;n.hotkey=-1;
    }
    pointerRelease();endGreet();
    if(panel.shown)setPage(House);
    manual=0;s.invitation=s.inviter=0;s.inviteTime=0;
    openDoor=n.edgeReach=0;n.peeking=false;
    n.yawRate=n.pitchRate=0;
    for(int i:{0,1}){
        auto& a=s.pet[i];
        if(a.site==Desktop||a.site==Returning||a.site==Leaving)backOutside|=1u<<i;
        a.intent=0;pending[i]=-1;transit.route[i].reset();
        if(a.site==Inside)continue; // keep the real bed, toy and sleep pose
        // No desktop path is safe over a foreground game. Transfer off-camera
        // to two collision-tested points on the shared rug, with no visit event.
        auto foot=space::landing(s,i,{i?250.f:177.f,space::aisle});
        a.site=Inside;a.x=foot.x;a.depth=foot.y;a.y=floorY(2);a.worldY=412;
        a.action=Idle;a.pose={};a.phase=a.weight=0;
        a.play=a.toy=a.furniture=-1;a.toyScale=0;
        response[i]={};touch[i]=0;
    }
}
void Engine::close(){
    if(!enabled)return;
    save();pendant.close();petals.close();n.close();enabled=false;
}
void Engine::reset(){
    if(!enabled||sheltered)return;
    backOutside=0;
    pointerRelease();pending[0]=pending[1]=-1;
    for(int i:{0,1}){s.pet[i].site=Desktop;s.pet[i].intent=0;transit.route[i].reset();}
    manual=0;
}
void Engine::setPage(int p){
    page=p;
    if(p==Options)panel.configure();else panel.hide();
    n.editLock=panel.visible();
    n.dirty=true;
}
void Engine::tell(wstring word,float d){toast=std::move(word);toastUntil=s.time+d;n.dirty=true;}
void Engine::go(int mask,bool inside){
    if(sheltered)return;
    backOutside&=~unsigned(mask);
    for(int i:{0,1})if(mask&(1<<i)){
        auto& a=s.pet[i];
        if(a.site==Leaving){
            // Still on room supports. Retrace the pull in the same motor.
            transit.route[i].recall=inside;
        }else if(inside?a.site==Desktop:a.site==Inside){
            a.intent=inside?1:-1;manual|=1<<i;
        }
    }
}
void Engine::invite(bool accepted){
    life.respond(s,accepted);
    setPage(House);n.set(accepted?2:0);
}
int Engine::reserved()const{
    if(!enabled)return 0;
    return (s.pet[0].site!=Desktop?1:0)|(s.pet[1].site!=Desktop?2:0);
}
bool Engine::hot()const{
    return enabled&&!muted&&!halt&&(n.drawer.moving(s)||n.turning()||n.bodyDrag||greeting.id>=0||s.pet[0].site==Entering||s.pet[1].site==Entering||
        s.pet[0].site==Returning||s.pet[1].site==Returning);
}
int Engine::fps()const{
    if(!enabled||muted)return 0;
    if(panel.moving()||n.drawer.moving(s)||n.turning()||n.bodyDrag||n.edgeReach>0||room.feedback.active()||n.responding()||petals.reacting()||petals.active()||(!n.pull.shed&&n.pull.growth<1))return n.refresh;
    if(n.drawer.level==0&&greeting.id<0)
        return n.pull.visible()?std::min(90,n.refresh):halt?12:20;
    if(halt)return 0;
    if(n.drawer.level==2){
        if(page==Options)return 30;
        if(!hidden(0)&&!hidden(1)&&s.weather==Clear&&s.weatherPower<=.01f)return s.prefs.quality==0?24:60;
        return s.prefs.quality==0?30:s.prefs.quality==1?std::min(90,n.refresh):n.refresh;
    }
    return greeting.id>=0?std::min(90,n.refresh):0;
}
void Engine::endGreet(){
    auto& g=greeting;
    if(g.id>=0){n.dirty=true;n.edgeReach=0;n.peeking=false;}
    g.id=-1;g.age=g.swing=0;
    g.waiting=0;g.forced=false;
}
bool Engine::startGreet(int id,bool forced){
    if(id<0||id>=doorCount||n.drawer.level||n.drawer.moving(s)||n.turning()||(forced&&!test))return false;
    int mask=1+doorGroup(id);
    for(auto& route:transit.route)if(route.atEdge())return false;
    for(int i:{0,1})if((mask&(1<<i))&&s.pet[i].site!=Inside)return false;
    auto& g=greeting;
    g.look={};g.id=id;g.forced=forced;g.waiting=0;g.age=0;g.swing=n.edgeReach=0;
    pinkDoor=mask==2||zyFirst(id); // first to peek in each duet
    int dip=mask==3?std::max(n.residentDip[0],n.residentDip[1]):n.residentDip[mask-1];
    n.leaf=n.doorAt(mask!=1,MulDiv(dip,n.screen.dpi,96));
    n.peeking=true;
    n.dirty=true;if(wake)wake();
    return true;
}
void Engine::greet(float dt){
    auto& g=greeting;
    if(n.drawer.level||n.drawer.moving(s)||n.turning()||n.pressed||
       (!g.forced&&(s.focus||s.fullscreen||!s.autonomous||!s.prefs.autoDoor||!s.prefs.frequency))){
        endGreet();return;
    }
    if(s.invitation&&!previousInvitation&&!s.busy&&s.time>=n.drawer.cool&&g.id<0){
        g.waiting=s.inviter;g.deadline=s.time+16;
        go(g.waiting,true);
    }
    if(g.waiting){
        int ready=0;
        for(int i:{0,1})if(g.waiting&(1<<i)){
            auto& a=s.pet[i];
            if(a.site!=Inside||a.action==Sleep)continue;
            life.peek(s,i);
            if(a.action==Beckon){ready|=1<<i;life.holdDoor(i);}
        }
        if(s.busy||s.time>=g.deadline)g.waiting=0;
        else if(ready==g.waiting){
            int group=ready-1;
            // Draw without replacement, with no immediate repeat across cycles.
            auto& bag=g.bag[group];
            if(!bag)bag=(1u<<15)-1;
            if(!g.seed)g.seed=lives->seed|1;
            int action=0;
            do{
                g.seed^=g.seed<<13;g.seed^=g.seed>>17;g.seed^=g.seed<<5;
                action=int(g.seed%15);
            }while(!(bag&(1u<<action))||g.last[group]==action);
            bag&=~(1u<<action);g.last[group]=action;
            startGreet(doorSlot(group,action),false);
        }
    }
    if(g.id<0)return;
    int mask=1+doorGroup(g.id);
    for(int i:{0,1})if(mask&(1<<i)){
        if(s.pet[i].site!=Inside||(!g.forced&&s.pet[i].action!=Beckon)){endGreet();return;}
        life.holdDoor(i);
    }
    g.age+=dt;
    POINT mouse{};
    if(!test&&n.leaf.rise>0&&GetCursorPos(&mouse)){
        const auto& door=n.leaf;
        const float xx=(mouse.x-door.edge)*door.out/door.rise-.25f;
        const float yy=(door.base-mouse.y)/door.rise-.53f;
        g.look.sample(g.age,std::hypot(xx,yy),yy*2,dt);
        // A meeting of eyes makes the visitor linger for a moment.
        if(g.age>1.95f&&g.age<4.7f)g.age-=.24f*g.look.attention*dt;
    }
    if(g.age>=7.2f){
        if(!g.forced)for(int i:{0,1})if(mask&(1<<i))
            lives->remember(i,mask==3?"一起从门口探头":"打开小门看了看",2,.028f);
        endGreet();return;
    }
    float t=std::min(g.age,7.2f-g.age);
    n.edgeReach=smooth(t/.52f);
    g.swing=doorMotion::peek(g.age,7.2f);
}
void Engine::tick(float dt,Monitor m,bool focused,bool busy,bool full,bool automatic,bool pause){
    if(!enabled)return;
    if(sheltered){
        halt=muted=true;s.fullscreen=true;s.roomObscured=true;
        s.autonomous=false;s.busy=true;
        return;
    }
    halt=pause;
    if(!halt)s.time+=dt;
    if(!toast.empty()&&s.time>=toastUntil){toast.clear();n.dirty=true;}
    s.focus=focused;
    s.fullscreen=full;
    s.busy=busy||backOutside!=0;
    s.autonomous=automatic&&!pause&&!backOutside;
    if(s.time>=clockAt){
        auto oldPhase=s.phase;
        if(!test||clockAt==0)clock.read(s);
        else s.phase=Clock::phase(s.hour);
        if(s.phase!=oldPhase)n.dirty=true;
        clockAt=s.time+15;
    }
    s.open=n.drawer.level==2;
    s.roomObscured=!n.revealed||n.drawer.moving(s)||n.view!=2||page!=House||panel.visible();
    muted=s.prefs.fullscreen&&full;
    if(panel.size.advance(std::clamp(dt,0.f,.032f))){
        n.dirty=panel.stale=panel.contentsDirty=true;
    }
    n.fit(m,panel.size.t<1?panel.size.value():0.f);n.shortcut();
    if(s.time>=timeSave)save();
    if(!n.drawer.level&&n.drawer.width<gripWidth+1){
        if(panel.shown)setPage(House);
    }
    if(pause||muted){endGreet();return;}
    if(backOutside&&!busy&&!focused&&!full&&s.time>=leaveAt&&!n.drawer.moving(s)&&!n.bodyDrag){
        // A new drag or command overrides an automatic post-game departure.
        int i=(backOutside&2)?1:0;
        backOutside&=~(1u<<i);
        if(s.pet[i].site==Inside&&!s.pet[i].intent)go(1<<i,false);
        leaveAt=s.time+1.6;
    }
    for(float& f:touch)f=std::max(0.f,f-dt);
    simulation+=dt;
    if(n.drawer.level||n.drawer.moving(s)||simulation>=.15||s.invitation||manual){
        while(simulation>.0001){
            float q=float(std::min(simulation,.18));simulation-=q;
            life.tick(s,*lives,q);
            notice.tick(q,s);
            for(int i:{0,1}){
                const auto& pet=s.pet[i];const auto& peer=s.pet[1-i];
                bool nearPeer=peer.site==Inside&&std::abs(pet.worldY-peer.worldY)<50&&
                    std::hypot(pet.x-peer.x,pet.depth-peer.depth)<145;
                bool idle=s.autonomous&&!s.busy&&!s.focus&&pet.site==Inside&&!pet.intent&&pet.toy<0&&
                    (pet.action==Idle||pet.action==Wait||pet.action==Lounge)&&touch[i]<=0&&
                    s.weather==Clear&&!notice.watching(i,s)&&std::abs(n.inertia)<.09f;
                feelings[i].tick(q,i,*lives,idle,peer.x<pet.x?-1:1,nearPeer,peer.action==Sleep,
                    float(std::fmod(s.time*.97,6.283185)),s.hour,&feelings[1-i]);
            }
        }
    }
    greet(dt);
    previousInvitation=s.invitation;
    for(int i:{0,1}){
        auto& a=s.pet[i];
        if(!a.intent)continue;
        const bool in=a.intent>0;bool user=(manual&(1<<i));
        if(!user&&in&&n.floating()&&s.time<transit.blockedUntil[i]){a.intent=0;continue;}
        if(!user&&(s.busy||s.focus||!s.autonomous||(!s.prefs.autoDoor&&!s.open))){a.intent=0;continue;}
        if((in&&a.site==Desktop)||(!in&&a.site==Inside)){
            transit.route[i].reset();
            a.site=in?Approach:Leaving;
            if(in)lives->remember(i,"动身回家",i,.012f);
        }
        a.intent=0;manual&=~(1<<i);
    }
}
void Engine::advance(float dt,int i,Placement& p,int dip,Monitor m,terrain::Ride& r,const terrain::Snapshot& data,const terrain::Graph& g,const terrain::Options& o){
    auto& a=s.pet[i];auto previous=a.site;
    transit.advance(i,s,n,dt,p,dip,m,r,data,g,o);
    if(a.site!=previous){
        if(a.site==Inside||a.site==Desktop)timeSave=s.time+1;
        if(a.site==Inside&&previous!=Leaving){
            response[i]={};response[i].arrive=.46f;
        }
        if(a.site==Inside&&pending[i]>=0){
            int f=pending[i];pending[i]=-1;
            life.use(s,i,f>=FurnCount?-1:f,f>=FurnCount?f-FurnCount:-1);
        }
        if(a.site==Inside&&previous!=Leaving&&s.pet[1-i].site==Inside&&s.pet[i].visits<=1)
            s.emit(Together,3,L"第一次一起回家",L"两个脚步声，先后停在同一扇门前。");
        n.dirty=true;
    }
}
void Engine::present(float dt){
    if(!enabled)return;
    if(sheltered){
        n.update(0,true,false,0);
        pendant.hide();petals.tick(n,0,true);
        return;
    }
    const bool active=n.drawer.level||n.drawer.moving(s)||hidden(0)||hidden(1)||s.weather!=Clear||s.weatherPower>.01f;
    if(!halt&&!muted)react(dt);
    if(panel.tick(dt))n.dirty=true;
    n.editLock=panel.visible()||carry>=0;
    float target=0;bool passing=false,tracked=false;
    int owner=-1;
    for(int i:{0,1}){
        const auto& a=s.pet[i];auto& j=transit.route[i];
        if(j.atEdge()){
            owner=i;target=j.swing;passing=tracked=true;
            break;
        }
        if(a.site==Entering&&!j.dropped){
            owner=i;target=j.swing;passing=tracked=true;
            break;
        }
        // The follower can have already taken its turn this frame when
        // the other pet reaches Inside. Preserve the last shared angle.
        if(a.site==Approach&&j.queued&&j.courtesy>0&&s.pet[1-i].site==Inside){
            owner=i;target=j.courtesy;passing=tracked=true;
            break;
        }
        if(n.view&&(a.site==Returning||(a.site==Leaving&&(j.stage==Journey::Unlatch||j.swing>0)))){
            owner=i;target=a.site==Returning?1.f:j.swing;passing=tracked=true;
            break;
        }
    }
    if(!halt){
        if(owner>=0&&greeting.id<0&&openDoor<.02f)pinkDoor=owner==1;
        if(greeting.id<0&&!passing&&n.edgeReach>0){
            n.edgeReach=std::max(0.f,n.edgeReach-5*dt);n.dirty=true;
        }
        // A second easing filter here would detach the handle and the
        // folds from the physical leaf. Use the motion solver's angle.
        if(tracked||(!n.view&&!passing))openDoor=target;
        else openDoor=doorMotion::settle(openDoor,dt);
    }
    if(!halt){
        // Only the drawer can move the suspension point. The door and
        // the visitors are behind this plane and exert no torque here.
        float speed=n.inertia;
        bailRate+=std::clamp((speed-lastVelocity)*3.8f,-1.5f,1.5f);
        lastVelocity=speed;
        if(!n.pull.shed){bail=0;bailRate=0;}
        for(float t=std::min(.12f,dt);t>0;){
            float d=std::min(.008f,t);
            bailRate-=(145*std::sin(bail)+7.1f*bailRate)*d;
            bail=std::clamp(bail+bailRate*d,-.14f,.14f);t-=d;
        }
    }
    auto& touch=room.feedback;
    if(touch.active()){touch.age+=dt;n.dirty=true;}
    touch.drag=n.weightX*std::cos(s.yaw);touch.drop=n.weightY;
    n.freezeVine=halt;
    n.update(dt,muted,!halt&&(active||greeting.id>=0||n.edgeReach>0),fps());
    const float click=n.strike>0?std::sin((.66f-n.strike)*22)*std::exp(-5.6f*(.66f-n.strike)):0;
    float angle=bail+(n.leftDock()?1:-1)*.42f*n.weightX+.09f*n.weightY+.55f*click;
    pendant.update(n,angle,dt);
    for(int i:{0,1})if(hidden(i)){
        auto& shape=sampled[i];
        float x=n.left-n.inset()+shape.point.x*n.scale,y=n.origin+shape.point.y*n.scale;
        bool visible=n.view&&x>=n.left&&x<=n.left+n.visibleWidth&&n.revealed;
        auto& body=petals.pet[i];
        body.update(x,y,visible?shape.height*n.scale:0,i,true);
        body.rx=shape.width*n.scale*.5f;
    }
    petals.tick(n,dt,muted);
    if(petals.reacting())n.dirty=true;
    if(!s.events.empty()){
        timeSave=std::min(timeSave,s.time+1);
        s.events.clear();
    }
    if(muted||(!n.drawer.level&&!n.drawer.moving(s))){
        animation+=dt;
        if(animation>=4&&shellKey!=-1){
            room.discard();shell={};foreground={};furnitureScene={};shellKey=-1;
        }
    }else animation=0;
}
void Engine::settings(int action){
    using M=NestMenu;
    auto& o=s.prefs;
    if(action==M::Outside||action==M::Close||action==M::Stow){
        setPage(House);
        if(action==M::Stow)n.set(0);
        return;
    }
    if(action==M::Language){ui::language.toggle();n.dirty=true;return;}
    if(action==M::Configure){setPage(Options);return;}
    if(action==M::Smaller||action==M::Larger){
        o.width=std::clamp(o.width+(action==M::Smaller?-32:32),320,600);
        if(n.drawer.level==2&&!n.drawer.held){
            n.drawer.width=float(o.width);n.drawer.velocity=0;
        }
    }else if(action>=M::Never&&action<=M::Frequent){
        o.frequency=action-M::Never;o.autoDoor=o.frequency!=0;
    }else if(action>=M::Power&&action<=M::Fine){
        o.quality=action-M::Power;
    }else if(action==M::Full)o.fullscreen=!o.fullscreen;
    else return;
    panel.values(o);n.dirty=true;save();
}
void Engine::pointerRelease(){
    panel.clearPointer();
    if(carry>=0){
        if(carrying&&transfer)transfer(carry,3,0,0);
        carry=-1;carrying=false;
    }
}
int Engine::hit(float x,float y)const{
    NestCamera cam(s);
    int selected=-1;float nearest=-1000;
    for(int i:{0,1})if(hidden(i)){
        auto& a=s.pet[i];float y0=a.worldY-(i?22.5f:27);
        auto center=cam.project(a.x,y0,a.depth);
        float z=cam.cy*(cam.c*a.depth-cam.d*(a.x-216))-cam.sy*(y0-216);
        if(z>nearest&&std::hypot(center.x-x,center.y-y)<32*cam.k/(1-cam.p*z)){
            selected=i;nearest=z;
        }
    }
    return selected;
}
bool Engine::drop(int i,int px,int py,int cx,int cy,int height){
    if(!enabled||muted||halt||page!=House||n.view!=2||n.drawer.level!=2)return false;
    const float x=(px-n.left)/n.scale,y=(py-n.origin)/n.scale;
    if(x<=0||x>=W||y<=0||y>=H||std::hypot(x-std::clamp(x,33.f,W-33),y-std::clamp(y,33.f,H-33))>33)return false;
    setPage(House);who=i;
    auto& a=s.pet[i];a.site=Entering;a.intent=0;a.action=0;
    manual&=~(1<<i);
    int k=toy(s,x,y);
    pending[i]=k>=0?FurnCount+k:furnishing(s,x,y);
    auto& j=transit.route[i];j.reset();j.dropped=true;j.raise=true;
    int place=pending[i]>=FurnCount?toyStorage(s,k):pending[i];
    NestCamera cam(s);
    auto floor=cam.floor(x,y);
    float depth=place>=0?anchorDepth(place):std::clamp(floor.y,-158.f,151.f);
    auto loc=cam.plane(x,y,depth);
    float landing=loc.x;
    if(s.pitch>.8f||std::abs(std::cos(s.yaw))<.35f)
        landing=place>=0?s.furniture[place].gx():floor.x;
    j.landingX=std::clamp(landing,42.f,W-42);
    j.landingDepth=depth;
    j.landingY=floorY(place==Bed?0:depth>=90?2:1);
    if(place==Bed){
        const float mid=s.furniture[Bed].gx();
        float side=i?1.f:-1.f;
        const auto& other=s.pet[1-i];
        if(other.site==Inside&&other.worldY<200)side=other.x<mid?1.f:-1.f;
        j.landingX=std::clamp(mid+side*32.f,45.f,147.f);
        j.landingDepth=space::loft;
    }else{
        auto safe=space::landing(s,i,{j.landingX,j.landingDepth});
        j.landingX=safe.x;j.landingDepth=safe.y;
    }
    j.fromX=float(cx);j.fromY=float(cy);j.startH=float(height);
    j.scale=.26f+.19f*std::clamp((j.landingY-y)/240.f,0.f,1.f);
    n.dirty=true;return true;
}
void Engine::press(Pointer what,float x,float y){
    if(sheltered)return;
    if(what==Dismiss||what==Shortcut){
        pointerRelease();
        if(what==Dismiss&&panel.shown){setPage(House);return;}
        if(n.drawer.level==2){setPage(House);n.set(0);}return;
    }
    if(what==Right){
        if(carry>=0)return;
        if(n.view<2){
            if(s.invitation)invite(false);
            return;
        }
        if(panel.shown){setPage(House);return;}
        int i=hit(x,y);
        if(i>=0&&menu){
            menu(i,{n.left+std::lround(x*n.scale),n.origin+std::lround(y*n.scale)});
            return;
        }
        panel.open(x,y,s.prefs);n.editLock=true;n.corner=-1;
        return;
    }
    if(panel.shown){
        int id=panel.hit(n,x,y);
        if(what==Press)panel.down=id;
        if(what==MovePointer||what==Press)panel.point(id);
        if(what==Release)settings(panel.release(id));
        return;
    }
    if(panel.visible())return; // the fading sheet still owns its hit area
    if(what==Press){
        if(n.view!=2)return;
        if(page==House&&!halt){
            carry=hit(x,y);grabX=x;grabY=y;carrying=false;
            if(carry>=0)who=carry;
        }
        return;
    }
    if(what==MovePointer||what==Release){
        if(carry>=0&&transfer){
            int px=int(std::lround(n.left+x*n.scale)),py=int(std::lround(n.origin+y*n.scale));
            if(!carrying&&std::hypot(x-grabX,y-grabY)>=4)
                carrying=transfer(carry,0,px,py);
            if(carrying)transfer(carry,what==Release?2:1,px,py);
            if(what==Release){
                if(!carrying){who=carry;touch[who]=.72f;lives->remember(who,"在家被轻轻摸了摸",2,.06f);}
                carry=-1;carrying=false;
            }
            return;
        }
        if(what==MovePointer)return;
    }
    if(what!=Release)return;
    if(n.axis==1&&s.invitation&&n.drawer.level==2){invite(true);return;}
    if(n.view<2)return;
    if(page!=House)return;
    if(room.tap(s,x,y,shell,furnitureScene,foreground)){
        n.dirty=true;
        // A radio knob or a photo in front of a shelf wins its own ray.
        if(notice.hear(room.feedback,s))return;
    }
    int k=toy(s,x,y),f=furnishing(s,x,y);
    auto pane=NestCamera(s).plane(x,y,-210);
    float wx=std::max(0.f,std::abs(pane.x-235)-20),wy=std::max(0.f,std::abs(pane.y-163)-40);
    if(k<0&&f<0&&wx*wx+wy*wy<3600)f=Cushion;
    if(k<0&&f<0)return;
    if(!hidden(who)&&hidden(1-who))who=1-who;
    if(s.pet[who].site==Inside)life.use(s,who,k>=0?-1:f,k);
}
// All offsets are pose-space. Feet keep their world anchor through a drag,
// a change in direction or the soft stop at either end of the drawer.
void Engine::react(float dt){
    for(int i:{0,1}){
        auto& r=response[i];auto& a=s.pet[i];
        if(!hidden(i)){r={};ceiling[i]={};continue;}
        r.arrive=std::max(0.f,r.arrive-dt);
        auto pos=NestCamera(s).project(a.x,a.worldY-(i?25:28),a.depth);
        float dx=n.cursor.x-pos.x,dy=pos.y-n.cursor.y;
        bool watching=n.view==2&&!n.drawer.moving(s)&&!panel.visible()&&page==House&&
            a.action!=Sleep&&a.action!=Travel&&a.action!=Stride&&a.toy<0&&a.site==Inside;
        float close=watching?smooth((189-std::hypot(dx,dy))/131.f)*smooth(float(1.8+n.cursorAt-s.time)):0.f;
        ceiling[i].sample(s,i,dt,close,watching&&!n.turning()&&touch[i]<=0&&!notice.watching(i,s));
        auto damp=[dt](float& value,float goal,float hz){value+=(goal-value)*(1-std::exp(-dt*hz));};
        damp(r.attention,close,i?14:9);
        damp(r.lookX,close*std::clamp(dx/60,-1.f,1.f),i?13:9);
        damp(r.lookY,close*std::clamp(dy/50,-1.f,1.f),i?13:9);
        damp(r.pressure,carry==i&&!carrying?1.f:0.f,carry==i?24.f:12.f);
        damp(r.hand,n.inertia,7.5f);
    }
}
NestActor Engine::body(int i,Pose& b){
    auto& a=s.pet[i];b=a.pose;
    float h=i?45.f:54.f,x=a.x,y=a.worldY;
    auto& r=response[i];
    float sw=(n.inertia+n.weightX)*(a.action==Sleep?.24f:a.toy>=0?.34f:.9f);
    b.sway+=.033f*sw;b.roll-=.093f*sw;b.bend+=.16f*sw;
    if(i)b.lag+=.52f*(n.inertia-r.hand);
    else b.orbAngle-=r.hand*.34f;
    float responseGain=a.action==Sleep?.18f:a.toy>=0?.39f:1.f;
    float vx=n.weightX*responseGain,vy=n.weightY*responseGain;
    float shock=std::min(1.f,std::hypot(vx,vy));
    b.stretch-=(i?.14f:.092f)*vy+.052f*shock;
    b.eyeWide+=shock*(i?.24f:.14f);b.pitch-=vy*.15f;
    b.gazeY-=.5f*vy;b.yaw-=.28f*vx;
    if(i){
        b.tapLeft-=.61f*shock+.25f*vx;b.tapRight-=.61f*shock-.25f*vx;
        b.lag+=.52f*vy+.15f*vx;b.tuck+=.07f*shock;b.mouth+=.48f*shock;
    }else if(a.toy<0){
        b.orbPulse+=.18f*shock;b.orbRadius+=.14f*shock;
    }
    if(r.arrive>0){
        float t=.46f-r.arrive,q=std::sin(t*19)*std::exp(-t*8);
        b.stretch-=q*(i?.17f:.12f);
        if(i){b.lag+=q*.70f;b.tapLeft+=.21f*q;b.tapRight+=.21f*q;}
        else b.orbAngle+=q*.36f;
    }
    b.eyeWide+=.055f*r.attention;
    b.gazeX=std::clamp(b.gazeX+.68f*r.lookX,-1.f,1.f);
    b.gazeY=std::clamp(b.gazeY+.60f*r.lookY,-1.f,1.f);
    b.yaw+=.19f*r.lookX;b.pitch+=.085f*r.lookY;
    b.stretch-=r.pressure*.105f;b.sway+=.017f*r.lookX;
    if(touch[i]>0){
        float u=1-touch[i]/.72f;
        float w=std::sin(u*3.14159f),pat=std::sin(u*6.28318f)*std::exp(-u);
        b.curl-=(1+b.curl)*w;b.eyeOpen*=1-.97f*w;
        b.stretch+=.1f*pat;
        b.lift+=std::max(0.f,pat)*.085f;
        if(i){b.tapLeft+=.47f*pat;b.tapRight-=.31f*pat;b.lag-=.32f*pat;}
        else {b.orbAngle+=.83f*w;b.orbPulse+=.18f*w;}
    }
    float phase=float(std::fmod(s.time*.97,6.283185))+b.orbAngle;
    OrbPoint hand=Orbit::at(phase);
    hand.x*=1+b.orbRadius;hand.y*=1+b.orbRadius;
    if(!i&&a.toy<0){
        hand.x+=.16f*r.hand+.15f*r.lookX+.65f*vx;
        hand.y+=.11f*r.lookY-.58f*vy;
    }
    if(!i&&a.toy<0)life.hand(s,hand);
    FaceRig lids;
    if(a.site==Inside&&a.toy<0&&a.play<0&&touch[i]<=0&&
       (a.action==Idle||a.action==Wait||a.action==Lounge))
        lids=feelings[i].take.apply(i,b,hand);
    if(touch[i]<=0){
        notice.look(s,i,b,lids,&hand);
        ceiling[i].apply(s,i,b,hand);
    }
    stage.eyelids(i,lids);
    if(a.site==Inside)petals.pet[i].react(i,b,hand,a.toy>=0,a.action==Sleep);
    float depth=a.depth;
    if(a.site==Inside&&a.play>=0&&(a.action==CozySolo||a.action==CozyPair)){
        float u=a.phase;
        Play p{s,i,a.play,u,smooth(u/.13f)*smooth((1-u)/.13f),h,x,y,depth,b,hand,&foreground};
        playScore(p);
        x=p.x;y=p.y;depth=p.z;
    }
    if(!i){
        b.lift-=main->floorGap(b);
        if(a.toy>=0){
            Person rendered=a;rendered.x=x;rendered.worldY=y;rendered.depth=depth;
            reach::carry(rendered,b,hand);
        }
    }
    auto& j=transit.route[i];
    if(!i&&(Transit::onThreshold(a)||(a.site==Leaving&&j.stage==Journey::Unlatch))){
        // Handoff from the desktop hand to the actual knob in room space.
        // Undo the character shader's elastic offset while gripping it.
        const bool leaving=a.site==Leaving;
        float hold=leaving?smooth(j.t/.23f)*(1-smooth((j.t-.72f)/.27f)):1-smooth((j.t-.69f)/.29f);
        if(!leaving&&j.courtesy>0){
            // Stay on the handle through the nod, then tuck the ball back
            // into the moving orbit before indoor control takes over.
            float pass=j.courtesy/Journey::heldOpen*smooth((j.t-.51f)/.18f);
            hold=std::max(hold,pass*(1-smooth((j.t-.77f)/.22f)));
        }
        float wrap=leaving?1.f:smooth((j.t-.105f)/.26f);
        const auto contact=RoomDoor(leaving?j.landingX:j.fromX).knob(j.swing,wrap);
        float dx=contact.x-x,dz=contact.y-depth;
        hand.x+=(2*dx/h-.52f*b.sway-b.bend-hand.x)*hold;
        hand.y+=(2*(y-.5f*h-RoomDoor::knobY)/h-2*b.lift-1.25f*b.stretch-hand.y)*hold;
        hand.z+=(2*dz/h-hand.z)*hold;
    }
    const bool walk=a.site==Leaving||Transit::onThreshold(a);
    return {&b,hand,x,y-h*.5f,depth,h,float(std::fmod(s.time,400.)),
            walk?j.gait:life.gait(i),walk?j.stride:life.stride(i),Transit::onThreshold(a)?j.mount:i?reach::side(a)*reach::wall(a)*1.57079633f:0.f};
}
// The porch and the stem are independent depth spaces. Use premultiplied
// source-over only where they actually overlap. A wider visitor crop must
// never stretch the stem or change its desktop anchor.
void Engine::drawVine(float travel,bool visiting){
    auto& p=n.pull;
    int side=n.surface.width,w=n.visibleWidth;
    int strip=std::min(side,int(std::ceil(104*n.dragUnit)));
    bool left=n.leftDock();
    int exposed=int(std::lround(n.drawer.width*n.dragUnit)),extra=std::max(0,w-exposed);
    int room=n.view?int(256*smooth(travel/52)):0;
    int opacity=p.shed?256-int(256*sculpt::step(travel,22,52)):256;
    vine::build(leafMesh,p,float(s.prefs.width),travel,p.shed);
    const auto& pic=plantStage.sculpted(leafMesh,strip,side,strip/n.dragUnit,float(s.prefs.width),left?1:-1);
    for(int y=0;y<side;++y){
        BYTE* row=n.surface.pixels+(side*y+n.inset())*4;
        if(!visiting&&extra&&room)std::memmove(row+(left?0:extra*4),row+(left?extra*4:0),exposed*4);
        for(int u=0;u<std::min(w,strip);++u){
            int x=left?u:w-1-u;
            if(!p.visible()&&travel==0&&u>=exposed){
                if(!visiting)std::memset(row+4*x,0,4);
                continue;
            }
            auto dst=row+4*x;
            auto src=reinterpret_cast<const BYTE*>(pic.pixels+y*strip+(left?u:strip-1-u));
            // Door and residents occupy the rear plane. The stem, petals
            // and pull stay at the work-area edge in front of the hinge.
            int back=visiting?256:u<exposed?room:0;
            int behind=back*(255-((src[3]*opacity)>>8))/255;
            for(int c=0;c<4;++c)dst[c]=BYTE((opacity*src[c]+behind*dst[c])>>8);
        }
    }
    if(!n.view&&!visiting&&p.ready()&&!n.pressed){
        const auto face=p.plane(p.turn());
        int cx=int(std::round(p.x*n.dragUnit)),cy=int(std::round(p.y*n.dragUnit));
        if(!left)cx=w-cx;
        int r=int(std::ceil(VinePull::margin*n.dragUnit));
        for(int v=std::max(0,cy-r);v<std::min(side,cy+r+1);++v)
            for(int u=std::max(0,cx-r);u<std::min(w,cx+r+1);++u)
                if(face.contains((left?u:w-u)/n.dragUnit-p.x,v/n.dragUnit-p.y)){
                    auto& a=n.surface.pixels[(v*side+n.inset()+u)*4+3];if(!a)a=1;
                }
    }
}
void Engine::drawHome(gd::Graphics& g){
    const int side=n.surface.width;
    bool left=n.leftDock();
    const bool edge=n.view==0;
    auto& pixels=n.surface.pixels;
    const float travel=std::max(0.f,n.drawer.width-gripWidth);
    float reveal=edge?0.f:smooth(travel/52.f);
    const bool full=n.drawer.width>=s.prefs.width-.01f;
    NestActor actors[2];
    Pose pose[2];
    auto pet=[&](int i)->NestActor*{return hidden(i)?&actors[i]:nullptr;};
    if(reveal>0){
        ++roomDraws;
        int key=(int(s.phase)*3+s.prefs.theme)*3+s.prefs.wallpaper;
        key=key*2+int(left);
        key=key*3+s.prefs.layout;
        if(shellKey!=key){
            shellKey=key;
            room.shell(shell,s);
            cube::foundation(shell,s);
            ++generation;
        }
        room.model(furnitureScene,s,false);
        cube::rug(furnitureScene,s);
        cube::entry(furnitureScene,s,openDoor,pinkDoor,n.flowers,n.weightX);
        room.model(foreground,s,true);
        room.respond(furnitureScene,foreground);
        // Use the rendered pose and actual action offsets, including the
        // perspective divide and squash. Keep the last sample on crop-only frames.
        NestCamera lens(s);
        for(int i:{0,1})if(hidden(i)){
            auto& actor=actors[i];actor=body(i,pose[i]);
            auto& b=pose[i];
            float y=actor.y-actor.height*(b.lift+.45f*b.stretch);
            float x=actor.x+actor.height*(.21f*b.sway+.16f*b.bend);
            float dz=lens.cy*(lens.c*actor.z-lens.d*(x-216))-lens.sy*(y-216);
            float h=actor.height*lens.k/(1-lens.p*dz);
            float w=h*(i?1.22f:.89f);
            float stretch=std::clamp(1+b.stretch,.72f,1.3f);
            float turn=std::sin(b.roll+b.wallTurn+actor.surfaceTurn);
            float sh=h*stretch,sw=w/std::sqrt(stretch);
            sampled[i]={lens.project(x,y,actor.z),sw+(sh-sw)*turn*turn,sh+(sw-sh)*turn*turn};
        }
        float scale=NestCamera(s).k;
        int resolution=main->software()?std::min(n.renderSide,380):n.renderSide;
        auto& frame=stage.nest(shell,furnitureScene,foreground,resolution,s.yaw,scale,pet(0),pet(1),generation,s.pitch);
        if(resolution==side)std::memcpy(pixels,frame.pixels,side*side*4);
        else{
            gd::Bitmap bm(resolution,resolution,resolution*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(frame.pixels));
            g.SetCompositingMode(gd::CompositingModeSourceCopy);
            if(panel.size.t<1)g.SetInterpolationMode(gd::InterpolationModeBilinear);
            g.DrawImage(&bm,0.f,0.f,W,H);g.Flush();
            g.SetCompositingMode(gd::CompositingModeSourceOver);
        }
    }
    const bool visiting=n.edgeReach>0||n.peeking;
    if(reveal<1&&visiting){
        leafMesh.clear();
        auto& greet=greeting;
        const float boundary=left?W-n.visibleWidth/n.scale:n.visibleWidth/n.scale;
        const float d=left?1.f:-1.f;
        const float swing=std::max(greet.swing,openDoor);
        // Exactly one mesh swings about the jamb. Nothing is drawn in
        // the plane of the doorframe, including behind the two residents.
        const auto lens=cube::edgeDoor(leafMesh,s,n.leaf,boundary,swing,n.scale,pinkDoor);
        NestActor visitors[2]{};
        if(edge&&greet.id>=0&&swing>0){
            float u=std::clamp((greet.age-.7f)/5.8f,0.f,1.f);
            for(int i:{0,1})if((doorGroup(greet.id)+1)&(1<<i)){
                auto track=doorPose(greet.id,i,u,d);
                greet.look.play(track,i,d);
                auto& b=pose[i];b=track.pose;
                if(!i)b.lift-=main->floorGap(b);
                const float rise=n.leaf.rise/n.scale,h=track.height*rise;
                float jamb=boundary+d*std::min(6*n.dragUnit/n.scale,.08f*rise);
                // Support is behind the foreground vine. The toe of the
                // turning door is not used as a coordinate or a platform.
                visitors[i]={&b,track.hand,jamb+d*track.center*rise,410-track.above*rise,
                             5+track.depth*rise,h,float(std::fmod(s.time,400.)),0,0};
            }
        }
        auto& f=porchStage.nest(porch,leafMesh,empty,side,0,1,
            visitors[0].pose?&visitors[0]:nullptr,visitors[1].pose?&visitors[1]:nullptr,1,0,&lens);
        // At a grazing angle the finite bevel and the two knobs would
        // otherwise pop into view as soon as swing changes from zero.
        const float visibility=smooth(swing/.078f);
        if(reveal==0&&visibility>=1)std::memcpy(pixels,f.pixels,side*side*4);
        else {
            int mix=int((1-reveal)*visibility*256);
            auto src=reinterpret_cast<const BYTE*>(f.pixels);
            int base=int(reveal*256);
            for(int j=0;j<side*side*4;++j)pixels[j]=BYTE((pixels[j]*base+src[j]*mix)>>8);
        }
    }
    if(reveal<1)drawVine(travel,visiting);
    if(!full)return;
    if(page==House&&!panel.visible()&&n.corner>=0&&!n.rotating){
        const int j=n.corner;
        auto pt=NestCamera(s).project((j&1)?410:22,(j&2)?410:22,(j&2)?163:-205);
        float x=pt.x,y=pt.y;
        dot(g,x,y,13,0xba51394a);
        gd::Pen pen(gd::Color(0xfff9eccc),1.45f);g.DrawArc(&pen,x-6,y-6,12.f,12.f,-68.f,284.f);
        line(g,x-5,y-5,x-1,y-5,1.3f,0xfff9eccc);line(g,x-5,y-5,x-6,y-1,1.3f,0xfff9eccc);
    }
}
void Engine::paint(gd::Graphics& g,int view){
    // Draw directly onto a cleared, per-pixel-alpha surface. Only the model
    // defines the room outline and the see-through window.
    drawHome(g);
    if(view==0)return;
    if(panel.visible()){
        panel.draw(g,n,s.phase==Midnight);
    }else if(s.time<toastUntil&&!toast.empty()){
        box(g,37,12,358,34,17,0xef432f46);
        text(g,toast,42,12,348,34,14,sand);
    }
}
}
