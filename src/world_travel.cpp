#include "room_space.h"
#include "world_travel.h"
#include "nest_camera.h"
namespace prune::world {
namespace {
constexpr float floor=412,doorDepth=36;
// Same top landing and rung clearance as the indoor movement system.
constexpr float ladderX=60,loftDepth=space::loft,ladderDepth=space::ladder,aisle=space::aisle;
constexpr float threshold(const Point& entry){return entry.x>W/2?W-8:8;}
float ground(float y){return y==floorY(0)?floorY(0):floor;}

// The desktop window is anchored at its center. Match its feet to the
// projected floor contact and its height to the same lens used in the room.
float heightAt(int i,const Nest& n,const NestCamera& cam,float x,float y,float z){
    float h=i?45.f:54.f;
    if(n.view==2){
        float depth=cam.cy*(cam.c*z-cam.d*(x-216))-cam.sy*(y-h*.5f-216);
        h*=cam.k/(1-cam.p*depth);
    }
    return std::max(20.f,h*n.scale);
}
void arrive(State& s,int i,Journey& j){
    auto& a=s.pet[i];
    a.site=Inside;a.pose={};a.action=0;a.phase=a.weight=0;
    a.toy=a.furniture=-1;a.toyScale=0;
    ++a.visits;
    if(a.visits==1)s.emit(Visit,1<<i,i?L"zy 第一次回家":L"Prune 第一次回家",i?L"小触手摸了摸门框，溜进了小屋。":L"小绿点拉开门，Prune 一跃进了家。");
    j.reset();
}
void steps(Person& a,Journey& j,int i,float stride,float direction,float effort){
    j.gait=direction*effort;
    j.stride+=stride*.175f;
    a.pose={};
    a.pose.gazeX=.6f*j.gait;
    a.pose.stretch=.023f*std::sin(j.stride)*effort;
    if(i){
        a.pose.tapLeft=.23f*std::sin(j.stride)*j.gait;
        a.pose.tapRight=-a.pose.tapLeft;
        a.pose.bend=.07f*j.gait;a.pose.lag=.14f*std::cos(j.stride)*j.gait;
    }else{
        a.pose.roll=j.roll;
        a.pose.orbAngle=.18f*j.gait;
    }
}
// The camera hand-off happens during motion. In the room the plum
// finishes its arc on the floor, while zy swings around the free end
// of the panel. Room X/Z share the pivot and the angle of cube::entry.
float closing(float t);
// Torsion and a soft latch. The carried mass slows the hinge. Only the
// angle changes after adhesion, never the position along the door.
float loadedReturn(float t){
    t=std::clamp(t,0.f,1.f);
    constexpr float damp=1.37f,w=2.13f;
    const float theta=std::exp(-damp*t)*(std::cos(w*t)+damp/w*std::sin(w*t));
    return std::clamp(theta*(1-smooth((t-.78f)/.22f)),0.f,1.f);
}
struct Hold {
    float x,y,z,angle;
};
Hold gripOnPanel(float hinge,float swing,float along,float wrap){
    RoomDoor leaf(hinge);
    float arm=swing*RoomDoor::turn+wrap;
    auto rim=leaf.point(swing,along,0);
    return {rim.x-leaf.dir*25.5f*std::cos(arm),368,
            rim.y+25.5f*std::sin(arm),leaf.dir*(arm-3.14159265f)};
}
bool finishInRoom(Person& a,Journey& j,int i,float dt){
    float& t=j.t;
    t=std::min(1.f,t+dt/(i?2.86f:1.57f));
    const float dir=j.landingX>216?-1.f:1.f;
    a.pose={};a.y=door.y;
    if(!i){
        // The open leaf sweeps a 114-unit radius. Land, coast around
        // that radius, then roll back once the path is clear.
        float flight=std::min(t/.075f,1.f),stop=std::min(t/.38f,1.f);
        float coast=stop*(2-stop),back=smooth((t-.69f)/.31f);
        j.gait=dir*(1-stop-4*back*(1-back));
        a.x=j.fromX+dir*(109*coast-65*back);
        a.worldY=floor-18*(1-flight)*(1+.30f*flight);
        a.depth=doorDepth+50*(smooth(stop)-back);
        float impact=std::clamp((t-.075f)/.16f,0.f,1.f);
        float press=std::sin(3.14159265f*impact);
        a.pose.stretch=-.13f*press;a.pose.eyeOpen-=.52f*press;
        a.pose.roll=dir*(-.28f*std::sin(3.14159265f*stop)+.18f*std::sin(3.14159265f*back));
        a.pose.gazeX=dir*(.5f-.99f*smooth(t/.44f))*(1-smooth((t-.66f)/.34f));
        j.swing=doorMotion::shut((t-.39f)/.30f);
    }else{
        // One pair of folds rounds the rim before the mass of the body
        // loads the inner face. Release only after it has swept inside.
        float close=std::clamp((t-.235f)/.55f,0.f,1.f);
        j.swing=loadedReturn(close);
        float wrap=1.570796327f*(1+smooth(t/.15f));
        float along=110-38*smooth((t-.085f)/.115f);
        auto hold=gripOnPanel(j.fromX,j.swing,along,wrap);
        float release=smooth((t-.806f)/.16f);
        float drop=std::clamp((t-.816f)/.096f,0.f,1.f);
        a.x=hold.x+(j.landingX-hold.x)*release;
        a.depth=hold.z+(doorDepth-hold.z)*release;
        a.worldY=hold.y+(floor-hold.y)*drop*drop;
        j.gait=dir*(1-smooth(t/.175f));j.stride+=dt*7*std::abs(j.gait);
        j.mount=hold.angle*(1-release);
        a.pose.wallTurn=-dir*1.570796327f*(1-release);
        const float load=std::sin(3.14159265f*close),seat=std::sin(3.14159265f*std::clamp((t-.156f)/.095f,0.f,1.f));
        a.pose.stretch=-.078f*seat-.10f*std::sin(3.14159265f*std::clamp((t-.912f)/.088f,0.f,1.f));
        a.pose.lag=.29f*load;
        a.pose.eyeOpen-=.65f*seat+.44f*std::sin(3.14159265f*std::clamp((t-.754f)/.089f,0.f,1.f));
        a.pose.gazeX=-dir*(.4f+.29f*load)*(1-release);
        a.pose.tapLeft=-.28f*(1-release);
        a.pose.tapRight=-.27f*(1-smooth((t-.79f)/.083f));
    }
    if(t>=1){a.x=j.landingX;a.worldY=floor;a.depth=doorDepth;}
    return t>=1;
}
// Pull from the clear aisle, stepping back as the free end sweeps past.
// A resident on the loft or merely walking nearby cannot open this door.
// Both bodies stay in front of the moving contact until it clears them.
bool unlatch(Person& a,Journey& j,int i,float dt){
    const RoomDoor leaf(j.landingX);
    const float old=a.x;
    j.t=std::min(1.f,j.t+dt/(i?1.20f:1.12f));
    const float u=j.t;
    j.swing=doorMotion::open((u-.24f)/.68f);
    const float swing=std::sin(RoomDoor::turn*j.swing);
    const float load=std::sin(j.swing*3.14159265f);
    a.x=j.fromX+leaf.dir*(i?96.f:101.f)*swing;
    a.depth=aisle;a.y=door.y;a.worldY=floor;
    float stride=std::abs(a.x-old);
    j.roll=i?0:-leaf.dir*.29f*load;
    steps(a,j,i,stride,leaf.dir,load);
    float grip=smooth(u/.24f)*(1-smooth((u-.69f)/.31f));
    a.pose.gazeX=-leaf.dir*(.49f+.32f*grip);
    a.pose.gazeY=.34f*grip;
    a.pose.stretch-=.076f*grip+.035f*load;
    if(i){
        a.pose.dab=.55f*grip;a.pose.rub=-leaf.dir*.68f*grip;
        a.pose.bend-=.085f*leaf.dir*grip;a.pose.lag=.24f*load;
    }else a.pose.sway-=.064f*leaf.dir*grip;
    return u>=1;
}
// Departures walk along the solid interior floor up to the opening.
bool throughDoor(Person& a,Journey& j,int i,float dt){
    const float old=a.x,span=j.landingX-j.fromX;
    j.t=std::min(1.f,j.t+dt/(i?.55f:.5f));
    a.x=j.fromX+span*smooth(j.t);
    a.y=door.y;a.worldY=floor;a.depth=doorDepth;
    const float effort=4*j.t*(1-j.t);
    // Coast to an upright rest rather than snapping the fruit upright.
    j.roll=-span/26.f*smooth(j.t)*(1-smooth((j.t-.60f)/.40f));
    steps(a,j,i,std::abs(a.x-old),std::copysign(1.f,span),effort);
    a.pose.stretch-=.072f*std::sin(3.141593f*std::min(1.f,j.t*3.5f));
    return j.t>=1;
}
// Leave the seat or upper sleeping deck before moving horizontally. The
// storage tier stays logical; in the front view both ground tiers share Y.
bool dismount(Person& a,Journey& j,float dt){
    if(j.t==0){
        j.fromY=a.worldY;j.landingY=a.y;j.startDepth=a.depth;
    }
    const bool loft=j.fromY<=floorY(0)+1&&j.landingY<=floorY(0)+1;
    const float height=loft?floorY(0):floor;
    const float z=loft?loftDepth:(j.fromY<408?aisle:j.startDepth);
    const float dist=std::hypot(height-j.fromY,z-j.startDepth);
    j.t=std::min(1.f,j.t+dt/(.08f+dist/185.f));
    float v=smooth(j.t);
    a.depth=j.startDepth+(z-j.startDepth)*v;
    a.y=j.landingY+((loft?floorY(0):door.y)-j.landingY)*v;
    a.worldY=j.fromY+(height-j.fromY)*v;
    a.pose.stretch=.058f*std::min(1.f,dist/76)*std::sin(3.141593f*v);
    if(j.t<1)return false;
    j.t=0;j.stage=loft?Journey::WalkLoft:Journey::WalkFloor;
    return true;
}
bool walkTo(Person& a,Journey& j,int i,float targetX,float targetZ,float dt){
    const float x=targetX-a.x,z=targetZ-a.depth,dist=std::hypot(x,z);
    float limit=std::min(i?155.f:204.f,std::sqrt(2.f*680.f*dist));
    j.speed=std::min(limit,j.speed+dt*670);
    float step=std::min(dist,j.speed*dt);
    float dx=dist>0?step*x/dist:0;
    a.x+=dx;
    if(dist>0)a.depth+=step*z/dist;
    float sign=std::copysign(1.f,x);
    j.roll=std::remainder(j.roll-dx/26.f,6.283185f);
    if(dist<34)j.roll*=std::exp(-14.f*dt);
    steps(a,j,i,step,sign,std::min(j.speed/150,1.f));
    a.pose.gazeY=.28f*z/std::max(1.f,dist);
    if(dist-step>.05f)return false;
    a.x=targetX;a.depth=targetZ;
    j.speed=j.gait=j.roll=0;
    return true;
}
void descend(Person& a,Journey& j,int i,float dt){
    const float prev=a.worldY;
    j.t=std::min(1.f,j.t+dt/(i?1.62f:1.35f));
    const float v=smooth(j.t),effort=4*j.t*(1-j.t);
    a.y=floorY(0)+(door.y-floorY(0))*v;
    a.worldY=floorY(0)+(floor-floorY(0))*smooth((j.t-.18f)/.82f);
    a.depth=loftDepth+(ladderDepth-loftDepth)*smooth(j.t/.24f);
    steps(a,j,i,a.worldY-prev,1,effort);
    a.pose.pitch=.19f*effort;a.pose.gazeX=0;a.pose.gazeY=-.45f*effort;
    if(!i)a.pose.roll=.12f*effort*std::sin(j.stride);
    if(j.t>=1){j.stage=Journey::WalkFloor;j.t=0;}
}
// The work-area edge is a vertical portal, with no horizontal support.
// X is measured out from the hinge towards the desktop. The forward and
// reverse arcs solve the same constant-acceleration trajectory. The apex
// is just inside the projected leaf, not on its lower edge.
struct EdgeArc {
    float start,finish,peak,top,curve,duration;
    EdgeArc(float x,float y,float base,float h,float dpi){
        start=x;finish=-.59f*h;peak=std::min(.48f*h,x*.32f);
        top=std::min(base-.725f*h,y-.54f*h);
        float up=y-top,run=std::max(1.f,start-peak);
        curve=up/(run*run);
        duration=(start-finish)*std::max(std::sqrt(2*up/(1820*dpi))/run,1/(12*h));
    }
    Point at(float t)const{
        float x=start+(finish-start)*t;
        return {x,top+curve*(x-peak)*(x-peak)};
    }
};
// Release from maximum displacement with no residual drive. Closed form
// of a damped torsion spring, terminated at the first hit of the stop.
// The brake rounds the small remaining velocity at the latch.
float closing(float t){
    if(t>=1)return 0;
    constexpr float decay=3.2f;
    const float w=2.504f;
    float a=std::exp(-decay*t)*(std::cos(w*t)+(decay/w)*std::sin(w*t));
    return std::clamp(a*(1-smooth((t-.86f)/.14f)),0.f,1.f);
}
void placeHand(Journey& j,float reach,float x,float y,float h){
    const auto& frame=j.leaf;
    auto knob=frame.knob(j.swing);
    const float sx=x-frame.out*.545f*h,sy=y-.395f*h;
    const float lift=4*reach*(1-reach);
    j.hand={sx+(knob.x-sx)*reach+frame.out*lift*h*.15f,
            sy+(knob.y-sy)*reach-lift*.33f*h};
    j.handOut=reach>0;
}
void doorStart(Journey& j,Nest& n,int i,float height,float x,float y,bool enter){
    j.leaf=n.leaf=n.doorAt(i!=0,height);
    j.startH=height;j.fromX=x;j.fromY=y;j.t=0;
    j.stage=enter?(i?Journey::Grip:Journey::Pull):Journey::OpenLeaf;
    j.anchor=j.leaf.out*(x-j.leaf.edge);
    j.swing=j.charge=j.airborne=j.wrap=j.cling=j.orbitMix=0;
    j.handOut=false;
    if(!enter&&i)j.cling=1;
    n.dirty=true;
}
// Position of the octopus around the free edge of the door. Its short
// folds remain planted while its centre of mass sweeps around that edge
// from the outer face to the inner face. No stretch of the pet's height.
Point onLeaf(const Journey& j,float turn){
    float h=j.startH;
    float normal=std::cos(turn*3.14159265f);
    return {j.leaf.tip(j.swing)+h*(.48f*normal-.10f*turn),
            j.leaf.base-h*(.615f+.075f*std::sin(3.14159265f*turn))};
}
bool edgeStep(Journey& j,int i,bool enter,Nest& n,float dt,Placement& p){
    using J=Journey;
    const auto& frame=j.leaf;
    const float h=j.startH;
    n.leaf=frame;
    float& t=j.t;
    const auto next=[&](J::Step to){j.stage=to;t=0;};
    const auto advance=[&](float time){t=std::min(1.f,t+dt/time);};
    const float x0=j.anchor,y0=j.fromY;
    float x=x0,y=y0;
    bool done=false;
    // Walking to the edge, climbing the wall and gripping the leaf all
    // meet at this point. The leaf stays shut until the upper folds hold.
    const float grip=.48f*h,held=frame.base-.615f*h;
    const float foot=y0-.12f*h,climb=foot-held;
    const float liftTime=.46f+std::abs(climb)/std::max(210*n.dpi,3.25f*h);
    const float walkTime=.32f+std::abs(x0-grip)/std::max(284*n.dpi,3.f*h);
    const float stride=std::max(4.f,std::abs(climb)*8.6f/h);
    const EdgeArc arc(x0,y0,frame.base,h,n.dpi);
    if(enter&&!i){
        // Prune uses one hand throughout. It holds the knob outside while
        // the body passes under the arch, then draws the door shut last.
        if(j.stage==J::Pull){
            advance(.92f+.24f*std::min(2.f,std::hypot(x0,climb)/(360*n.dpi)));
            j.orbitMix=smooth(t/.16f);
            float reach=smooth((t-.16f)/.39f);
            j.swing=doorMotion::open((t-.55f)/.45f);
            placeHand(j,reach,j.fromX,y0,h);
            if(t>=1)next(J::Crouch);
        }else if(j.stage==J::Crouch){
            advance(.34f);
            j.charge=smooth(t/.88f);
            if(t>=1)next(J::Leap);
        }else if(j.stage==J::Leap){
            advance(arc.duration);
            auto q=arc.at(t);x=q.x;y=q.y;
            j.charge=1-smooth(t/.16f);
            j.airborne=std::sin(3.14159265f*t);
            if(t>=1)next(J::CloseLeaf);
        }else{
            advance(.53f);
            auto q=arc.at(1);x=q.x;y=q.y;
            j.swing=doorMotion::shut((t-.05f)/.88f);
            j.hand=frame.knob(j.swing);j.handOut=t<.95f;
            done=t>=1;
        }
    }else if(enter){
        if(j.stage==J::Grip){
            advance(walkTime);
            x=x0+(grip-x0)*smooth(t);
            j.cling=smooth((t-.46f)/.54f);
            y=y0+(foot-y0)*j.cling;
            j.stride=std::abs(x-x0)*.18f/n.dpi;
            if(t>=1){j.startDepth=j.stride;next(J::Climb);}
        }else if(j.stage==J::Climb){
            advance(liftTime);
            float v=smooth(t);
            j.stride=j.startDepth+v*stride;
            x=grip;
            y=foot-climb*v+.018f*h*std::sin(j.stride*2)*std::sin(3.14159f*t);
            if(t>=1)next(J::Mantle);
        }else if(j.stage==J::Mantle){
            advance(1.43f);
            j.swing=doorMotion::open((t-.068f)/.421f);
            j.wrap=smooth((t-.49f)/.424f);
            auto q=frame.passenger(j.swing,j.wrap,h);
            const float f=smooth((t-.46f)/.18f);
            x=(frame.tip(j.swing)+grip)*(1-f)+q.x*f;
            y=(held+.042f*h*std::sin(3.14159265f*t))*(1-f)+q.y*f;
            j.mount=frame.out*(EdgeDoor::turn*j.swing-3.14159265f*j.wrap)*f;
            if(t>=1)next(J::CloseLeaf);
        }else{
            advance(1.86f);
            j.swing=loadedReturn(t);
            j.wrap=1;
            auto q=frame.passenger(j.swing,1,h);x=q.x;y=q.y;
            j.mount=frame.out*(EdgeDoor::turn*j.swing-3.14159265f);
            done=t>=1;
        }
    }else if(!i){
        if(j.stage==J::OpenLeaf){
            advance(.6f);
            j.swing=doorMotion::open((t-.21f)/.79f);
            auto q=arc.at(1);x=q.x;y=q.y;
            j.hand=frame.knob(j.swing);j.handOut=true;
            j.orbitMix=1;
            if(t>=1)next(J::HopOut);
        }else if(j.stage==J::HopOut){
            advance(arc.duration);
            auto q=arc.at(1-t);x=q.x;y=q.y;
            j.airborne=std::sin(3.14159265f*t);
            // Start closing only when the trailing side clears the panel.
            float clear=std::clamp((frame.span+.51f*h-arc.finish)/(x0-arc.finish),.15f,.94f);
            j.wrap=std::max(0.f,(t-clear)*arc.duration);
            j.swing=doorMotion::shut(j.wrap/.42f);
            placeHand(j,1-smooth((j.wrap-.105f)/.36f),frame.x(x),y,h);
            if(t>=1)next(J::Land);
        }else{
            advance(.78f);
            j.wrap+=dt;
            j.swing=doorMotion::shut(j.wrap/.42f);
            placeHand(j,1-smooth((j.wrap-.105f)/.36f),frame.x(x),y,h);
            j.orbitMix=1-smooth((j.wrap-.465f)/.30f);
            done=t>=1;
        }
    }else{
        if(j.stage==J::OpenLeaf){
            advance(.89f);
            j.swing=doorMotion::open((t-.17f)/.83f);
            j.wrap=1-smooth((t-.17f)/.65f);
            auto q=onLeaf(j,j.wrap);x=q.x;y=q.y;
            if(t>=1)next(J::CloseLeaf);
        }else if(j.stage==J::CloseLeaf){
            advance(.78f);
            j.swing=closing(t);
            x=frame.tip(j.swing)+grip;
            y=held+.04f*h*std::sin(3.14159265f*t);
            if(t>=1)next(J::SlideDown);
        }else if(j.stage==J::SlideDown){
            advance(liftTime*.8f);
            float v=smooth(t);
            j.stride=v*stride;
            x=grip;y=held+climb*v;
            if(t>=1)next(J::Land);
        }else{
            advance(walkTime);
            j.cling=1-smooth(t/.70f);
            x=grip+(x0-grip)*smooth(t);
            y=y0+(foot-y0)*j.cling;
            j.stride=stride+(x-grip)*.18f/n.dpi;
            done=t>=1;
        }
    }
    if(!n.view&&!n.drawer.moving(*n.state)){
        float reserve=1;
        if(j.stage==J::Pull)reserve=smooth((t-.36f)/.19f);
        if(j.stage==J::Grip)reserve=0;
        if(j.stage==J::Climb)reserve=smooth((t-.77f)/.23f);
        if(j.stage==J::OpenLeaf)reserve=smooth(t/.17f);
        if(j.stage==J::SlideDown||j.stage==J::Land)
            reserve=j.swing>0?1:std::max(0.f,n.edgeReach-dt*5);
        if(n.edgeReach!=reserve)n.dirty=true;
        n.edgeReach=reserve;
    }
    p.project(frame.x(x),y,0,0,int(h),false,true,false,0,900);
    return done;
}
void edgePose(const Journey& j,int i,bool enter,Pose& p,OrbPoint& orb){
    using J=Journey;
    const float d=-j.leaf.out,u=j.t,hump=std::sin(3.14159265f*u);
    if(!i){
        float contact=j.orbitMix;
        const float chord=std::abs(d*1.09f-orb.x);
        orb.x+=(d*1.09f-orb.x)*contact;
        orb.y+=(.79f-orb.y)*contact+chord*.36f*4*contact*(1-contact);
        orb.z+=(.55f-orb.z)*contact;
        float look=enter?1.f:1.f-(j.stage==J::Land?smooth(u):0.f);
        p.gazeX=d*(enter?.67f:-.53f)*look;
        p.gazeY=(enter?.67f:-.56f)*look;
        if(j.stage==J::Pull){
            p.roll=-.085f*d*hump;p.eyeWide+=.14f*hump;
            p.gazeY*=smooth(u/.47f);
        }
        // The mesh is scaled about its bottom, so a crouch needs no
        // extra downward displacement. Release into a free-flight roll.
        p.stretch=-.235f*j.charge+.108f*j.airborne;
        p.sway=-.044f*d*j.charge;
        p.roll-=d*(enter?.42f:-.36f)*j.airborne;
        if(j.stage==J::Land){
            float give=std::sin(3.14159265f*std::min(1.f,u*1.85f));
            p.stretch=-.175f*give+.035f*std::sin(3.14159265f*smooth((u-.54f)/.46f));
            p.eyeOpen-=.68f*give;
        }
    }else{
        float hold=j.cling,step=std::sin(j.stride);
        bool pull=j.stage==J::Mantle||j.stage==J::CloseLeaf||j.stage==J::OpenLeaf;
        float tension=pull?std::sin(3.14159265f*j.swing):0.f;
        float away=j.stage==J::Land?smooth(u):0.f;
        p.wallTurn=d*hold*1.5707963f;
        // Upper and lower lobes take turns on the wall, then both
        // contract on the moving plank. Keep the rooted surface at -1.
        float tap=pull?0.f:.75f;
        p.tapLeft=hold*(tap*std::max(0.f,step)-.205f-.18f*tension);
        p.tapRight=hold*(tap*std::max(0.f,-step)-.205f-.18f*tension);
        p.stretch=hold*((pull?-.035f:-.04f+.04f*step)+.055f*tension);
        p.lag=hold*(pull?.48f*tension:.37f*step);
        p.bend=hold*(pull?.07f*tension:.06f*std::cos(j.stride));
        p.eyeWide+=.16f*tension;
        p.gazeX=d*(.49f+.22f*hold)*(1-away);
        p.gazeY=(enter?.34f:-.34f)*(1-away);
        p.yaw=-d*j.wrap*.83f;
        if(enter&&(j.stage==J::Mantle||j.stage==J::CloseLeaf)){
            const float seal=j.stage==J::Mantle?std::sin(3.14159265f*std::clamp((u-.77f)/.23f,0.f,1.f)):0;
            const float ride=j.stage==J::CloseLeaf?std::sin(3.14159265f*u):0;
            p.gazeY=.34f-.75f*j.wrap;p.eyeOpen-=.77f*seal;
            p.tapLeft-=.15f*j.wrap;p.tapRight-=.13f*j.wrap;
            p.stretch-=.09f*seal+.033f*ride;
            p.lag-=.18f*seal;p.bend+=d*.065f*ride;
            p.yaw=-d*.22f*j.wrap;p.eyeWide+=.18f*ride;
        }
        if(j.stage==J::Land)p.stretch-=.076f*hump*(1-hold);
    }
}
// Meet the fully expanded 3D room in mid-motion. The same camera is
// used on both sides of the transfer, including an overhead view.
bool comeHome(Journey& j,int i,Nest& n,State& s,float dt,Placement& p){
    using J=Journey;
    const float dir=n.leftDock()?-1.f:1.f;
    float& t=j.t;
    const float hinge=threshold(doorFor(s));
    const auto cam=NestCamera(s);
    auto screen=[&](float x,float y,float z){
        auto pt=cam.project(x,y,z);
        return Point{n.left-n.inset()+pt.x*n.scale,n.origin+pt.y*n.scale};
    };
    const float h=j.startH,y0=j.fromY,x0=j.fromX;
    auto advance=[&](float seconds){t=std::min(1.f,t+dt/seconds);};
    auto next=[&](J::Step stage){j.stage=stage;t=0;};
    float x=x0,y=y0,size=h;
    if(!i){
        if(j.stage==J::Pull){
            advance(1.18f+.16f*std::min(j.scale,4.f));
            j.swing=doorMotion::open((t-.55f)/.45f);
            j.orbitMix=smooth(t/.16f);
        }else if(j.stage==J::Crouch){
            advance(.34f);j.charge=smooth(t/.88f);
        }else{
            // Match the centre of the projected plum 18 units above the
            // floor, rather than ending the jump on the doorframe.
            const auto end=screen(hinge,floor-18-27,doorDepth);
            const float destH=heightAt(i,n,cam,hinge,floor-18,doorDepth);
            float up=std::max(0.f,y0-end.y)+.28f*h;
            float sum=std::sqrt(up)+std::sqrt(std::max(0.f,up+end.y-y0));
            advance(std::max(.42f,sum*std::sqrt(2/(1780*n.dpi))));
            j.charge=1-smooth(t/.14f);
            x=x0+(end.x-x0)*t;
            y=y0+(end.y-y0)*t-sum*sum*t*(1-t);
            size=h+(destH-h)*smooth(t);
        }
        const auto contact=RoomDoor(hinge).knob(j.swing);
        const auto tip=screen(contact.x,RoomDoor::knobY,contact.y);
        float reach=j.stage==J::Pull?smooth((t-.16f)/.39f):1.f;
        float bow=4*reach*(1-reach);
        float sx=x0+dir*.545f*h,sy=y0-.395f*h;
        j.hand={sx+(tip.x-sx)*reach-dir*bow*.2f*h,sy+(tip.y-sy)*reach-.38f*h*bow};
        j.handOut=reach>0;
        if(j.stage==J::Pull&&t>=1)next(J::Crouch);
        else if(j.stage==J::Crouch&&t>=1)next(J::Leap);
    }else{
        const auto initial=gripOnPanel(hinge,0,76,0);
        auto first=screen(initial.x,initial.y-22.5f,initial.z);
        const float rail=first.x+dir*.48f*heightAt(1,n,cam,initial.x,initial.y,initial.z);
        float gripX=rail-dir*h*.48f;
        if(j.stage==J::Grip){
            advance(.42f+std::abs(gripX-x0)/(310*n.dpi));
            x=x0+(gripX-x0)*smooth(t);
            j.cling=smooth((t-.52f)/.48f);
            y-=.12f*h*j.cling;
            j.stride=std::abs(x-x0)*.18f/n.dpi;
            if(t>=1){j.startDepth=j.stride;next(J::Climb);}
        }else if(j.stage==J::Climb){
            float distance=y0-.12f*h-first.y;
            advance(.62f+std::abs(distance)/(215*n.dpi));
            float f=smooth(t);
            j.stride=j.startDepth+f*std::max(6.28f,std::abs(distance)*8.8f/h);
            y=y0-.12f*h-distance*f+.018f*h*std::sin(j.stride*2)*std::sin(3.14159f*t);
            size=h+(heightAt(1,n,cam,initial.x,initial.y,initial.z)-h)*f;
            x=rail-dir*.48f*size;
            if(t>=1)next(J::Mantle);
        }else{
            advance(.96f);
            j.swing=doorMotion::open(t/.74f);
            float reach=smooth((t-.35f)/.42f);
            float wrap=1.570796327f*smooth((t-.68f)/.32f);
            auto hold=gripOnPanel(hinge,j.swing,76+34*reach,wrap);
            auto q=screen(hold.x,hold.y-22.5f,hold.z);
            x=q.x;y=q.y;
            size=heightAt(1,n,cam,hold.x,hold.y,hold.z);
            j.wrap=smooth((t-.24f)/.72f);
        }
    }
    // If the user moves the room, follow at a bounded speed. Never
    // switch renderers until the projected positions actually agree.
    float dist=std::hypot(x-p.x(),y-p.y());
    float f=std::min(1.f,std::max(4.f,dt*2900*n.dpi)/std::max(1.f,dist));
    p.project(p.x()+(x-p.x())*f,p.y()+(y-p.y())*f,0,0,
              std::max(20,int(std::lround(size))),false,true,false,0,900);
    return (j.stage==J::Leap||j.stage==J::Mantle)&&j.t>=1&&f==1;
}
} 
int Transit::target(int i,Monitor m,const Nest& n,int h){
    // Allocate two independent landing footprints, including the other
    // resident's chosen size. zy stays closest to the wall when stowed.
    const bool room=n.drawer.level==2;
    int mate=MulDiv(n.residentDip[1-i],m.dpi,96);
    int nearSlot=std::max(h,int(12*n.dpi+.8f*h));
    int farSlot=std::max(mate,int(12*n.dpi+.8f*mate))+int(.82f*h+.83f*mate+10*n.dpi);
    // Leave room for the parabolic approach. On a high door we need a
    // longer run so the fruit is near its apex throughout the aperture.
    float drop=std::max(0.f,m.bottom-n.origin-410*n.scale);
    int runway=int(std::max(3.4f*h,.48f*h+std::sqrt(3.75f*h*(drop+.3f*h))));
    int offset=room?(i?farSlot:nearSlot):(i?nearSlot:std::max(farSlot,runway));
    int edge=n.leftDock()?(room?n.rect.x+n.rect.w:m.left):(room?n.rect.x:m.right);
    return std::clamp(edge+(n.leftDock()?offset:-offset),m.left+h,m.right-h);
}
void Transit::advance(int i,State& s,Nest& n,float dt,Placement& p,int dip,Monitor primary,
             terrain::Ride& r,const terrain::Snapshot& data,const terrain::Graph& map,const terrain::Options& options){
    auto& a=s.pet[i];auto& j=route[i];const auto entrance=doorFor(s);
    const int h=MulDiv(dip,primary.dpi,96);
    const int dest=target(i,primary,n,h);
    if(a.site==Desktop||a.site==Inside)return;
    const auto& peer=s.pet[1-i];
    const auto& other=route[1-i];
    const bool occupied=peer.site==Entering||peer.site==Returning||
        (peer.site==Leaving&&(other.atEdge()||other.stage==Journey::Unlatch||
                              other.stage==Journey::WalkOut||other.swing>0));
    j.total+=dt;
    auto defer=[&]{
        if(a.site==Entering)p.unbind();
        a.site=Desktop;a.action=a.intent=0;a.pose={};
        j.reset();blockedUntil[i]=s.time+13;
        n.dirty=true;
    };
    if(a.site==Entering&&!j.dropped&&!onThreshold(a)&&!j.limited&&(n.floating()||n.bodyDrag)){
        defer();return;
    }
    if(a.site==Entering&&!j.dropped&&!onThreshold(a)&&j.limited){
        auto pt=n.port();
        bool support=!j.ledge;
        for(const auto& floor:map.surfaces)if(floor.hwnd==j.ledge&&floor.generation==j.generation&&
            terrain::horizontal(floor.kind)&&std::abs(floor.a.y-j.takeoff.y)<2.1&&
            floor.a.x<=j.takeoff.x&&floor.b.x>=j.takeoff.x)support=true;
        const bool launched=j.stage==Journey::Leap||j.stage==Journey::Climb||j.stage==Journey::Mantle;
        if((!launched&&!support)||!n.floating()||n.drawer.moving(s)||
            std::hypot(pt.x-j.portal.x,pt.y-j.portal.y)>.29f*j.startH){
            defer();return;
        }
    }
    if(a.site==Entering&&j.dropped)a.action=0;
    if(onThreshold(a)){
        if(finishInRoom(a,j,i,dt))arrive(s,i,j);
        return;
    }
    if(a.site==Approach){
        // Finish a jump before taking over. Ground travel is still driven by
        // the standard desktop motors or the existing terrain graph.
        if(j.hasGoal&&!r.flight()&&r.move()!=2&&r.move()!=1){
            auto gate=n.port();
            if(std::hypot(gate.x-j.approachGate.x,gate.y-j.approachGate.y)>.3f*h){
                if(r.routing()||r.reroute)r.stop();
                j.hasGoal=false;
            }
        }
        if(r.bound)r.tick(dt,p,data,map,options);
        if(j.total>(n.floating()?25:38)&&!r.flight()&&r.move()!=2){
            if(r.bound)r.stop();
            defer();return;
        }
        if(r.flight()||r.routing()||r.reroute||p.dragging()||(r.bound&&r.hold>0))return;
        if(n.bodyDrag||n.drawer.moving(s)||n.turning())return;
        j.approachGate=n.port();j.hasGoal=true;
        if(n.floating()){
            // There is no invisible elevator under a detached room. Only a
            // reachable, visible piece of terrain can host the last step.
            if(!r.bound&&(p.moving()||!p.grounded()))return;
            const auto gate=n.port();
            const auto ability=r.ability(p,options);
            float size=float(p.height()),dir=n.leftDock()?1.f:-1.f;
            const terrain::Doorway portal{{gate.x,gate.y},int(dir),false};
            float start=gate.x+dir*size*(i?.56f:1.32f);
            int from=r.support(p,map);
            int choice=-2;
            float best=1.e8f;
            auto consider=[&](int k,double lo,double hi,double y){
                auto contact=portal.contact(ability,lo,hi,y,k>=0?map.surfaces[k].kind:terrain::Kind::Floor);
                if(!contact)return;
                float x=float(contact->x);
                float score=std::abs(x-start)+.23f*std::abs(float(y)-gate.y);
                if(k!=from&&k>=0){
                    if(from<0||from>=int(map.surfaces.size()))return;
                    terrain::Point here=r.bound?r.foot.point:terrain::Point{double(p.x()),map.surfaces[from].a.y};
                    auto trial=map.plan(from,here,k,{x,y},ability);
                    if(!trial.reason.empty()||trial.steps.empty())return;
                    score+=100+float(trial.cost);
                }
                if(score<best){best=score;choice=k;j.takeoff={x,float(y)};}
            };
            if(options.enabled)for(int k=0;k<int(map.surfaces.size());++k){
                const auto& surface=map.surfaces[k];
                if(options.avoidFullscreen&&data.displays[surface.display].fullscreen)continue;
                if(terrain::horizontal(surface.kind))consider(k,surface.a.x,surface.b.x,surface.a.y);
            }
            if((!options.enabled||map.surfaces.empty())&&!r.bound&&
                p.x()>=primary.left&&p.x()<primary.right)
                consider(-1,primary.left,primary.right,primary.bottom);
            if(choice==-2){
                // Wait for a moving window to bridge the last span. This
                // is a look from the existing support, not a scripted lift.
                if(j.total<1.35){
                    if(r.bound){r.watch=.37;r.peerX=gate.x;r.reason="门口还差一点";}
                    return;
                }
                defer();return;
            }
            if((choice>=0&&choice!=from)||std::abs(p.x()-j.takeoff.x)>4){
                if(choice>=0){
                    if(!r.route(p,data,map,choice,{j.takeoff.x,j.takeoff.y},options))defer();
                }else if(i)p.walkTo(int(j.takeoff.x),2.3f);
                else p.rollTo(int(j.takeoff.x));
                return;
            }
            if(std::abs(p.y()+.505f*size-j.takeoff.y)>3){defer();return;}
            j.limited=true;j.portal=gate;
            if(choice>=0){j.ledge=map.surfaces[choice].hwnd;j.generation=map.surfaces[choice].generation;}
        }else{
            if(!r.bound&&(p.moving()||!p.grounded()))return;
            bool same=p.x()>=primary.left&&p.x()<primary.right&&p.y()>=primary.top&&p.y()<primary.bottom;
            if((r.bound||!same)&&options.enabled&&!map.surfaces.empty()){
                int k=terrain::nearest(map,{double(dest),double(primary.bottom)},3);
                if(k>=0&&r.route(p,data,map,k,{double(dest),double(primary.bottom)},options))return;
                if(r.bound){r.release("窗沿变动，落地后回家");return;}
            }
            // Never substitute the door animation for a failed route
            // across a disconnected display or an unsupported platform.
            if(!same||r.bound){defer();return;}
            if(std::abs(p.x()-dest)>3&&p.grounded()){
                if(i)p.walkTo(dest,4.8f);else p.rollTo(dest);
                if(!p.moving()&&std::abs(p.x()-dest)>3)defer();
                return;
            }
        }
        if(n.drawer.moving(s))return;
        if(n.turning()||n.peeking||occupied)return;
        if(r.bound)r.cancel(p);
        j.t=0;j.fromX=float(p.x());j.fromY=float(p.y());j.startH=float(p.height());
        j.scale=std::clamp(std::hypot(n.port().x-j.fromX,n.port().y-j.fromY)/560.f,.72f,6.5f);
        a.site=Entering;a.action=0;j.raise=true;j.stage=i?Journey::Grip:Journey::Pull;
        if(!n.view)doorStart(j,n,i,j.startH,j.fromX,j.fromY,true);
    }
    if(a.site==Leaving){
        a.pose={};a.action=0;a.toyScale=0;a.toy=a.furniture=-1;
        if(j.stage==Journey::Stand&&!dismount(a,j,dt))return;
        if(j.stage==Journey::WalkLoft){
            if(walkTo(a,j,i,ladderX,loftDepth,dt))j.stage=Journey::Descend;
            return;
        }
        if(j.stage==Journey::Descend){descend(a,j,i,dt);return;}
        if(j.stage==Journey::Unlatch){
            if(!n.view||j.landingX!=threshold(entrance))j.swing=0;
            else if(!unlatch(a,j,i,dt))return;
            j.stage=Journey::WalkFloor;j.t=0;
            return;
        }
        if(j.stage==Journey::WalkFloor){
            if(occupied)return;
            space::Floor map(s,i);
            if(!n.view||j.landingX!=threshold(entrance))j.swing=0;
            const bool pull=n.view==2&&j.swing<1;
            const float depth=pull?aisle:doorDepth;
            auto waypoint=map.waypoint({a.x,a.depth},{entrance.x,depth});
            if(!walkTo(a,j,i,waypoint.x,waypoint.y,dt)||n.drawer.moving(s))return;
            if(std::hypot(a.x-entrance.x,a.depth-depth)>.25f)return;
            if(n.peeking)return;
            if(pull){
                j.stage=Journey::Unlatch;j.t=0;j.fromX=a.x;j.landingX=threshold(entrance);
                return;
            }
            if(n.view==2){
                j.stage=Journey::WalkOut;j.t=0;j.fromX=a.x;j.landingX=threshold(entrance);
                return;
            }
        }else{
            if(!throughDoor(a,j,i,dt)||n.drawer.moving(s))return;
            if(threshold(entrance)!=j.landingX){j.stage=Journey::WalkFloor;return;}
        }
        a.site=Returning;j.t=0;j.raise=true;j.scale=.95f;
        j.goal=dest;
        if(!n.view){
            doorStart(j,n,i,float(h),float(dest),primary.bottom-std::ceil(.505f*h),false);
        }else{
            auto u=n.port();
            j.startH=heightAt(i,n,NestCamera(s),a.x,a.worldY,a.depth);
            j.fromX=u.x;j.fromY=u.y-j.startH*.5f;
        }
    }
    if(!crossing(a))return;
    const bool enter=a.site==Entering;
    if(j.atEdge()){
        if(!edgeStep(j,i,enter,n,dt,p))return;
        if(enter){
            a.x=entrance.x;a.y=door.y;a.worldY=floor;a.depth=doorDepth;
            arrive(s,i,j);
        }else{
            a.site=Desktop;p.restore(j.goal,primary.bottom-1,dip,true);
            a.pose={};a.intent=0;j.reset();
        }
        n.dirty=true;return;
    }
    NestCamera cam(s);
    const float x=j.dropped?j.landingX:threshold(entrance);
    const float y=j.dropped?ground(j.landingY):floor;
    const float z=j.dropped?j.landingDepth:doorDepth;
    Point u=n.port();
    if(j.dropped){
        const auto pt=cam.project(x,y,z);
        u={n.left-n.inset()+pt.x*n.scale,n.origin+pt.y*n.scale};
    }
    if(enter&&!j.dropped){
        if(!comeHome(j,i,n,s,dt,p))return;
        j.stage=Journey::WalkIn;j.fromX=x;j.landingX=entrance.x;j.t=0;
        j.handOut=false;a.action=-1;
        finishInRoom(a,j,i,0);
        n.dirty=true;return;
    }
    if(!enter&&n.floating()&&options.enabled&&!map.surfaces.empty()){
        // Cross the threshold while still in contact with the house.
        // From release onward no camera/door transform can steer the pet.
        const int dir=n.leftDock()?1:-1;
        j.t=std::min(1.f,j.t+dt/(i?.36f:.29f));
        const float k=smooth(j.t);
        const int full=std::max(20,int(std::round(j.startH+(h-j.startH)*k)));
        const float px=u.x+dir*(i?.43f:.55f)*full*k;
        const float py=u.y-.505f*full;
        p.project(px,py,0,0,full,false,true,false,0,900);
        if(j.t<1||n.drawer.moving(s))return;
        r.depart(p,{px,py},h,dir,map,data,options);
        a.site=Desktop;a.pose={};a.intent=0;j.reset();n.dirty=true;return;
    }
    const float endH=enter?heightAt(i,n,cam,x,y,z):h;
    const float endX=enter?u.x:j.goal;
    const float endY=enter?u.y-endH*.5f:float(primary.bottom-std::ceil(.505f*h));
    j.t=std::min(1.f,j.t+dt/j.scale);
    float f=smooth(j.t),lift=std::sin(3.14159265f*f);
    const float xr=j.fromX+(endX-j.fromX)*f;
    const float yr=j.fromY+(endY-j.fromY)*f-(j.dropped?0.f:std::clamp(std::abs(endY-j.fromY)*.19f,20.f,78.f))*lift;
    p.project(xr,yr,0,0,std::max(20,int(std::round(j.startH+(endH-j.startH)*f))),false,true,false,0,900);
    if(j.t<1||n.drawer.moving(s))return;
    if(enter){
        p.project(endX,endY,0,0,std::max(20,int(std::round(endH))),false,false,false,0,900);
        a.x=x;
        a.y=j.landingY;a.worldY=y;a.depth=z;
        a.pose={};a.phase=a.weight=0;
        arrive(s,i,j);
        return;
    }else{
        a.site=Desktop;p.restore(j.goal,primary.bottom-1,dip,true);
        a.pose={};a.intent=0;
    }
    j.reset();
}
void Transit::pose(int i,const State& s,Pose& p,OrbPoint& orb)const{
    auto& a=s.pet[i];if(!crossing(a))return;
    float u=route[i].t,am=std::sin(u*3.14159265f),d=a.site==Entering?1.f:-1.f;
    if(doorFor(s).x>W/2)d=-d;
    p={};
    const auto& j=route[i];
    if(j.atEdge()){edgePose(j,i,a.site==Entering,p,orb);return;}
    if(a.site==Entering&&!j.dropped){
        p.gazeX=d*.62f;p.gazeY=.63f;
        if(!i){
            orb.x+=(d*1.09f-orb.x)*j.orbitMix;orb.y+=(.79f-orb.y)*j.orbitMix;
            orb.z+=(.55f-orb.z)*j.orbitMix;
            p.stretch=-.24f*j.charge;
            p.sway=-.06f*d*j.charge;
            if(j.stage==Journey::Pull){
                p.roll=-d*.12f*am;p.gazeY=.33f+.58f*am;
                p.eyeWide+=.1f*am;
            }else if(j.stage==Journey::Leap){
                p.stretch+=.16f*std::sin(3.14159f*std::min(1.f,u*2));
                p.roll=-.34f*d*am;
                p.gazeY=.65f-1.11f*u;
            }
        }else{
            float wave=std::sin(j.stride),grip=j.cling;
            p.wallTurn=d*grip*(1-2*j.wrap)*1.5707963f;
            p.tapLeft=grip*(.81f*std::max(0.f,wave)-.27f);
            p.tapRight=grip*(.81f*std::max(0.f,-wave)-.27f);
            p.stretch=grip*(-.052f+.052f*wave);
            p.lag=grip*.39f*wave;p.bend=.058f*grip*std::cos(j.stride);
            p.gazeX=d*(.44f+.26f*grip);p.gazeY=.43f*(1-grip);
            if(j.stage==Journey::Mantle){p.dab=.7f*am;p.rub=am*d;p.gazeY-=.73f*am;}
        }
        return;
    }
    if(route[i].dropped){p.stretch=.09f*am-.12f*std::pow(std::sin(3.14159f*std::max(0.f,(u-.72f)/.28f)),2);p.gazeY=-.42f*am;p.lag=-am*.24f;return;}
    p.eyeOpen=1-.23f*am;p.gazeX=d*.52f;p.stretch=.13f*am;
    if(i){
        p.bend=.23f*d*am;p.stretch-=.08f*am;p.lag=-.42f*am;
        p.tapRight=d>0?.82f*am:-.26f*am;p.tapLeft=d<0?.82f*am:-.28f*am;
        p.rub=d*am;p.dab=am*.64f;p.roll=-.21f*am*d;
        if(j.cling>0){
            float cling=smooth(u/.22f)*smooth((1-u)/.23f);
            p.wallTurn=-d*cling*1.5707963f;
            p.tapLeft=.42f*cling*std::sin(18*u);p.tapRight=-p.tapLeft;
            p.gazeY=-.56f*cling;
        }
    }else{
        p.roll=-.38f*am*d;p.sway=d*.06f*am;
        const float m=smooth(std::min(u,1-u)*6);
        orb.x+=(d*(1.64f+.35f*am)-orb.x)*m;orb.y+=(.42f-orb.y)*m;orb.z+=.64f*m;
    }
}
}
