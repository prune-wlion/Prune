// Exercise the real Win32 Side Nest, graph and motors using synthetic monitor
// and support geometry. No window from another process is inspected or moved.
#include "world_travel.h"
#include "nest_camera.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <algorithm>

namespace {
using namespace prune;
using namespace prune::world;
constexpr float dt=1.f/60;
struct Trial {
    State state;
    Transit transit;
    Nest nest;
    Monitor primary;
    Placement pos;
    terrain::Options opts;
    terrain::Snapshot snap;
    terrain::Graph graph;
    terrain::Ride ride;
    int actor,dip,requestedView;
    bool changed=false,entered=false,returned=false,travelled=false,signedDisplay=false,fallen=false;
    float largestStep=0,largestHomeStep=0;
    int beats=0,handFrames=0,climbFrames=0;
    float swing=0,reach=0,effort=0,climbDistance=0;
    bool handBeforeOpening=false;
    int pulled=0,carried=0,departing=0;
    float previousSwing=1;
    // Check the public physical channels as well as the sequence. A
    // progress field alone cannot prove that a moving hand or foot arrived.
    void observe(const Journey& j,int previousY){
        constexpr Journey::Step beatsFor[2][4]={
            {Journey::Pull,Journey::Crouch,Journey::Leap,Journey::CloseLeaf},
            {Journey::Grip,Journey::Climb,Journey::Mantle,Journey::CloseLeaf}
        };
        if(beats<4&&j.stage==beatsFor[actor][beats])++beats;
        if(beats)assert(j.stage==beatsFor[actor][beats-1]);
        assert(j.swing>=0&&j.swing<=1&&j.charge>=0&&j.charge<=1&&j.cling>=0&&j.cling<=1);
        swing=std::max(swing,j.swing);
        if(actor){
            effort=std::max(effort,j.cling);
            if(j.stage==Journey::Climb){
                ++climbFrames;
                climbDistance+=std::max(0,previousY-pos.y());
            }
        }else{
            effort=std::max(effort,j.charge);
            if(j.handOut){
                assert(std::isfinite(j.hand.x)&&std::isfinite(j.hand.y));
                ++handFrames;
                handBeforeOpening|=j.stage==Journey::Pull&&j.swing<.05f;
                reach=std::max(reach,std::hypot(j.hand.x-pos.x(),j.hand.y-pos.y()));
            }
        }
    }
    int stepCount=0,activeTransfer=0;
    int enteringSteps=0,exitSteps=0,ladderSteps=0;
    float entryGait=0;
    float sill() const{return nest.leftDock()?424.f:8.f;}
    Point foot(float x,float y,float z) const{
        return nest.rect.toScreen(NestCamera(state).project(x,y,z));
    }
    explicit Trial(int i,int dpi,int opened,bool left=false,float yaw=0,float pitch=0,int size=0,int width=432):primary{0,0,2200,1220,dpi},ride(i!=0),actor(i),dip(size?size:(i?46:58)),requestedView(opened){
        assert(opened==0||opened==2);
        layout(state,0);
        state.prefs.width=width;
        nest.residentDip[actor]=dip;
        state.prefs.docking=state.prefs.lastDock=left?-1:1;
        assert(nest.init(state,nullptr,true));
        nest.fit(primary);nest.set(opened,false);
        state.yaw=yaw*radian;state.pitch=pitch*radian;
        nest.drawer.width=nest.drawer.goal(state.prefs);
        nest.update(dt,false,false);
        assert(nest.view==opened&&nest.revealed&&nest.surface.pixels);
        assert(left?nest.left==primary.left:nest.left+nest.visibleWidth==primary.right);
        if(opened==2){
            assert(nest.surface.width==nest.rect.w&&nest.surface.height==nest.rect.h);
            auto corner=nest.rect.toScreen({0,0}),end=nest.rect.toScreen({W,H});
            assert(corner.x==nest.left&&corner.y==nest.origin);
            assert(std::abs(end.x-nest.left-nest.visibleWidth)<.51f&&std::abs(end.y-nest.origin-nest.surface.height)<.51f);
            const auto hinge=foot(sill(),412,36);
            assert(std::hypot(hinge.x-nest.port().x,hinge.y-nest.port().y)<1.01);
        }else{
            assert(nest.drawer.width==gripWidth);
            auto entrance=nest.port();
            float x=nest.left-nest.inset()+(left?W-4:4)*nest.scale;
            assert(std::abs(entrance.x-x)<.51f&&std::abs(entrance.y-nest.origin-410*nest.scale)<.01f);
            assert(entrance.x>=nest.left&&entrance.x<=nest.left+nest.visibleWidth);
            assert(entrance.y>=nest.origin&&entrance.y<=nest.origin+nest.surface.height);
        }
        pos.screens({primary,{-1400,-160,0,1220,96}});
        // Keep every DPI fixture away from its landing approach. At 192 DPI
        // the right-side zy destination is x=1139, within the arrival radius.
        pos.crawler(actor!=0);pos.gravity(true);pos.restore(1000,1219,dip,true);
        snap.displays={{{0,0,2200,1280},{0,0,2200,1220},{0,1220,2200,1280},dpi},
                       {{-1400,-160,0,1280},{-1400,-160,0,1220},{-1400,1220,0,1280},96}};
        snap.windows={{31,1,{400,1000,1180,1180},L"terrain-fixture"},
                      {32,2,{-1350,1020,-170,1120},L"west-fixture"}};
        graph.build(snap);
    }
    void floating(){
        auto& a=state.pet[actor];
        state.prefs.docking=0;state.prefs.floatX=50;state.prefs.floatY=18;
        nest.fit(primary);nest.update(dt,false,false);
        a.site=Approach;
        for(int k=0;k<30*60;++k)step();
        assert(a.site==Desktop&&!ride.bound&&transit.blockedUntil[actor]>0);
        // Move the door to a real landing strip, then remove the support.
        state.prefs.floatY=71;nest.fit(primary);nest.update(dt,false,false);
        auto gate=nest.port();
        snap.windows[0].rect.top=int(std::round(gate.y+14));
        graph.build(snap);
        int index=terrain::nearest(graph,{gate.x-dip,double(snap.windows[0].rect.top)},3);
        assert(index>=0);
        assert(ride.place(pos,snap,graph,index,{gate.x-dip,graph.surfaces[index].a.y}));
        a.site=Approach;
        for(int k=0;k<400&&a.site==Approach;++k)step();
        assert(a.site==Entering&&transit.route[actor].limited);
        auto saved=snap;snap.windows.clear();graph.build(snap);step();
        assert(a.site==Desktop);
        snap=saved;graph.build(snap);
        assert(ride.place(pos,snap,graph,index,{gate.x-dip,graph.surfaces[index].a.y}));
        a.site=Approach;
        for(int k=0;k<1200&&a.site!=Inside;++k)step();
        assert(a.site==Inside);
        a.site=Leaving;
        for(int k=0;k<1200&&a.site!=Desktop;++k){
            state.time+=dt;
            if(nest.dirty)nest.update(dt,false,false);
            transit.advance(actor,state,nest,dt,pos,dip,primary,ride,snap,graph,opts);
        }
        assert(a.site==Desktop&&ride.bound&&ride.freefall);
        for(int k=0;k<250&&ride.freefall;++k)ride.tick(dt,pos,snap,graph,opts);
        assert(!ride.freefall&&ride.foot.owner==31&&ride.foot.kind==terrain::Kind::Shelf);
        puts("PASS unreachable suspended room, interrupted ledge, supported entry and ballistic exit onto shelf");
    }
    void step(){
        auto& a=state.pet[actor];auto phase=a.site;
        int oldX=pos.x(),oldY=pos.y();
        float homeX=a.x,homeY=a.worldY,homeDepth=a.depth;
        bool crossingDoor=Transit::onThreshold(a);
        state.time+=dt;
        if(nest.drawer.moving(state)||nest.dirty||nest.edgeReach>0)nest.update(dt,false,false);
        transit.advance(actor,state,nest,dt,pos,dip,primary,ride,snap,graph,opts);
        // Ordinary travel must never change the user's drawer state.
        assert(nest.view==requestedView&&nest.drawer.level==requestedView);
        assert(!nest.drawer.moving(state));
        if(!Transit::home(a))pos.tick(dt);
        if(phase==Approach||phase==Entering||phase==Returning){
            float shift=std::hypot(float(pos.x()-oldX),float(pos.y()-oldY));
            largestStep=std::max(largestStep,shift);
            if(phase==Approach&&shift>0)travelled=true;
            assert(shift<95); // rejects a one-frame monitor or portal jump
        }
        assert(!(Transit::crossing(a)&&Transit::home(a)));
        if(Transit::onThreshold(a)){
            assert(Transit::home(a)&&!Transit::crossing(a)&&a.visits==0);
            auto& j=transit.route[actor];
            assert(a.worldY<=412&&a.worldY>=367&&a.y==door.y);
            assert(j.stage==Journey::WalkIn&&!j.handOut&&j.swing>=0&&j.swing<=1);
            if(!enteringSteps){
                assert(beats==3&&a.worldY<400&&j.swing>.99f);
                ++beats;
                auto projected=foot(a.x,a.worldY-(actor?22.5f:27.f),a.depth);
                // Both renderers must project the same centre at handoff.
                assert(std::hypot(projected.x-pos.x(),projected.y-pos.y())<.8f);
            }
            if(!actor){
                assert(a.depth>=36&&a.depth<=86&&std::abs(a.x-sill())<=109.01f);
                if(j.swing<.99f&&j.swing>.01f)
                    assert(a.worldY==412&&std::hypot(a.x-sill(),a.depth+21)>145);
            }else{
                assert(std::abs(a.x-sill())<=136.f&&std::abs(a.depth)<=68);
                assert(std::isfinite(j.mount));
                if(j.t<.8f)assert(std::abs(a.pose.wallTurn)>1.55f);
                if(j.t>.21f&&j.t<.8f){
                    RoomDoor panel(sill());
                    auto grip=panel.point(j.swing,72,0);
                    float angle=RoomDoor::turn*j.swing;
                    assert(std::abs(a.x-grip.x-panel.dir*25.5f*std::cos(angle))<.002f);
                    assert(std::abs(a.depth-grip.y+25.5f*std::sin(angle))<.002f);
                    assert(std::abs(a.worldY-368)<.001f);
                }
            }
            ++enteringSteps;
            entryGait=std::max(entryGait,std::abs(transit.route[actor].gait));
        }
        if(crossingDoor){
            float step=std::hypot(a.x-homeX,a.worldY-homeY,a.depth-homeDepth);
            assert(step<(actor?11.f:8.f));
        }
        if(phase==Leaving){
            float shift=std::hypot(a.x-homeX,a.worldY-homeY,a.depth-homeDepth);
            largestHomeStep=std::max(largestHomeStep,shift);
            assert(shift<9&&a.worldY<=412.01f);
            if(transit.route[actor].stage==Journey::Descend){
                assert(a.x==60&&a.depth>=-43.01f&&a.depth<=-.99f&&a.worldY>=178);
                ++ladderSteps;
            }
            if(transit.route[actor].stage==Journey::WalkOut){
                assert(a.worldY==412&&a.depth==36);
                ++exitSteps;
            }
            if(a.site==Returning){
                auto& j=transit.route[actor];
                if(nest.view==2){
                    assert(std::abs(j.fromX-nest.port().x)<1&&std::abs(j.fromY+j.startH*.5f-nest.port().y)<1);
                    assert(a.x==sill()&&a.depth==36&&a.worldY==412);
                }else assert(j.atEdge()&&j.stage==Journey::OpenLeaf);
            }
        }
        if(Transit::crossing(a)){
            ++activeTransfer;
            entered|=a.site==Entering;
            returned|=a.site==Returning;
            Pose pose{};OrbPoint ball{};
            transit.pose(actor,state,pose,ball);
            assert(std::isfinite(pose.roll)&&std::isfinite(ball.x)&&pos.height()>15);
            const auto& route=transit.route[actor];
            if(!requestedView){
                auto& l=route.leaf;
                float h=float(MulDiv(dip,primary.dpi,96));
                assert(route.atEdge()&&route.stage!=Journey::Settle);
                assert(pos.height()==h&&l.rise>=1.15f*h&&l.rise<=1.50f*h);
                assert(l.span>=1.15f*h&&l.span<=1.5f*h);
                float x=l.out*(pos.x()-l.edge);
                if(a.site==Returning)++departing;
                if(route.stage==Journey::CloseLeaf&&a.site==Entering){
                    assert(route.swing<=previousSwing+.0001f);
                    previousSwing=route.swing;
                    if(actor){
                        assert(route.wrap==1);
                        auto socket=l.passenger(route.swing,1,h);
                        assert(std::abs(x-socket.x)<.61f&&std::abs(pos.y()-socket.y)<.61f);
                        assert(std::abs(route.mount-l.out*(EdgeDoor::turn*route.swing-3.14159265f))<.0002f);
                        if(route.swing>.08f&&route.swing<.96f)++carried;
                        assert(route.cling==1&&std::abs(pose.wallTurn)>1.5f);
                    }else{
                        assert(x<=-.5f*h);
                        Point handle=l.knob(route.swing);
                        if(route.swing>.01f){
                            assert(route.handOut&&std::hypot(route.hand.x-handle.x,route.hand.y-handle.y)<.01f);
                            ++pulled;
                        }
                    }
                }
                if(!actor&&route.stage==Journey::Leap&&std::abs(x)<h*.46f)
                    assert(pos.y()<l.base-.50f*h&&pos.y()>l.base-l.rise+.50f*h);
            }
            if(a.site==Entering&&!route.dropped)observe(route,oldY);
        }
        fallen|=ride.freefall;
        if(pos.x()<0)signedDisplay=true;
        ++stepCount;
        assert(std::isfinite(pos.vx())&&std::isfinite(pos.vy()));
    }
    void manual(float x,float correction=0,float tier=door.y,float depth=0){
        auto& a=state.pet[actor];auto& j=transit.route[actor];
        assert(nest.view==2&&a.site==Desktop);
        const float worldY=tier==floorY(0)?178.f:412.f;
        const auto release=foot(x,worldY-64,depth);
        pos.grab(pos.x(),pos.y());
        pos.drag(int(std::round(release.x)),int(std::round(release.y)),.34f);
        pos.release(.25f);
        // Supply the same inputs as the host on a release inside the room.
        // Test the transfer motor independently from the app's hit testing.
        auto local=NestCamera(state).plane((pos.x()-nest.rect.x)/nest.rect.scale,
                                           (pos.y()-nest.rect.y)/nest.rect.scale,depth);
        const float localX=local.x;
        assert(std::abs(localX-x)<2);
        const float landingX=localX+correction;
        assert(std::abs(landingX-sill())>40);
        if(correction){
            auto& other=state.pet[1-actor];
            other.site=Inside;other.x=localX;other.y=door.y;
        }
        a.site=Entering;j.dropped=true;j.raise=true;j.landingX=landingX;
        j.landingY=tier;j.landingDepth=depth;
        j.scale=.26f+.19f*std::clamp((worldY-local.y)/240.f,0.f,1.f);
        j.fromX=float(pos.x());j.fromY=float(pos.y());j.startH=float(pos.height());
        auto target=foot(landingX,worldY,depth);
        bool stretched=false,compressed=false;
        while(a.site!=Inside&&stepCount<60){
            const int previousX=pos.x(),previousY=pos.y();
            step();
            assert(pos.y()>=previousY);
            if(!correction&&!state.yaw&&!state.pitch)assert(pos.x()==previousX);
            if(correction)assert((pos.x()-previousX)*correction>=0);
            assert(std::abs(pos.x()-target.x)<=std::abs(previousX-target.x)+.01f);
            if(a.site==Entering){
                Pose pose{};OrbPoint orb{};transit.pose(actor,state,pose,orb);
                stretched|=pose.stretch>.06f;
                compressed|=pose.stretch<-.04f;
            }
        }
        assert(entered&&a.site==Inside&&a.visits==1&&a.x==landingX&&a.y==tier);
        assert(enteringSteps==0&&beats==0&&a.worldY==worldY&&a.depth==depth);
        if(correction)assert(std::abs(a.x-state.pet[1-actor].x)>=61.99f);
        assert(stretched&&compressed&&activeTransfer>10);
        auto feet=foot(a.x,a.worldY,a.depth);
        assert(std::abs(feet.x-pos.x())<1&&std::abs(feet.y-pos.y()-pos.height()*.5f)<1.1f);
        assert(!j.dropped&&j.landingX==0&&j.landingDepth==0&&j.t==0&&j.total==0);
        // A subsequent departure must walk to the actual hinge. The previous
        // drop column must never be reused as a second exit.
        a.site=Leaving;
        while(a.site!=Desktop&&stepCount<60*14){
            step();
            if(a.site==Returning)assert(a.x==sill()&&a.y==door.y);
        }
        assert(returned&&a.site==Desktop&&pos.grounded()&&!pos.projected());
        assert(exitSteps>=28&&exitSteps<=36);
        if(worldY==178)assert(ladderSteps>75);
        else assert(ladderSteps==0);
        std::printf("PASS %s dpi %d manual x %.1f -> %.1f, floor %.0f depth %.0f, yaw %.0f pitch %.0f, compression and %d exit steps\n",
                    actor?"zy":"Prune",primary.dpi,localX,landingX,worldY,depth,state.yaw/radian,state.pitch/radian,exitSteps);
    }
    void run(int start,bool close){
        auto& a=state.pet[actor];
        if(start){
            const terrain::Point pt=start==1?terrain::Point{1020,1000}:terrain::Point{-240,1020};
            const int where=terrain::nearest(graph,pt);
            assert(where>=0&&ride.place(pos,snap,graph,where,pt));
        }
        a.site=Approach;
        while(stepCount<60*60&&a.site!=Inside){
            if(close&&!changed&&stepCount==7){
                auto before=graph;
                snap.windows.erase(snap.windows.begin()+(start-1));
                graph.build(snap);
                ride.refresh(pos,snap,graph,opts,&before,dt);
                changed=true;
            }
            step();
        }
        if(close)assert(changed&&fallen);
        // A floor handoff that re-plans the last zero-length step every
        // frame will stall until the 20s fallback, even at the doorway.
        assert((stepCount-enteringSteps-activeTransfer)*dt<18); // Approach before the newly timed contact sequence
        assert(activeTransfer*dt<9); // bound planted climb or reach, preload and jump separately
        assert(entered&&travelled&&a.site==Inside&&a.visits==1);
        assert(a.x==doorFor(state).x&&a.y==door.y&&a.depth==36&&a.worldY==412&&activeTransfer>15);
        if(nest.view==2)assert(enteringSteps>=(actor?170:93)&&enteringSteps<=(actor?174:96)&&entryGait>.9f);
        else assert(!enteringSteps);
        if(requestedView==2)assert(enteringSteps>0);
        else{
            assert(nest.leaf.out*(pos.x()-nest.leaf.edge)<-.50f*pos.height());
            assert(previousSwing<.01f&&(actor?carried>=50:pulled>=17));
        }
        if(start==2)assert(signedDisplay);
        assert(!ride.bound&&beats==4&&swing>.90f&&effort>.70f);
        if(actor)assert(climbFrames>3&&climbDistance>10*nest.dpi);
        else assert(handBeforeOpening&&handFrames>3&&reach>15*nest.dpi);
        if(requestedView==0){
            assert(nest.drawer.width==gripWidth&&nest.view==0&&nest.edgeReach>.99f);
            // The host decays this reveal after arrival. Until then, its
            // geometry is part of the closed entry, outside drawer.width.
            assert(nest.visibleWidth>int(gripWidth*nest.dragUnit));
            auto q=nest.port();
            assert(q.x>=nest.left&&q.x<=nest.left+nest.visibleWidth);
        }
        // Start the return from a seat at the far end of the shared floor.
        a.site=Leaving;a.x=nest.leftDock()?90:W-90;a.y=door.y-15;
        a.worldY=397;a.depth=-122;
        const int entryTicks=stepCount;
        while(stepCount<entryTicks+60*25&&a.site!=Desktop)step();
        assert(returned&&a.site==Desktop&&pos.grounded()&&!pos.projected());
        assert(pos.height()==MulDiv(dip,primary.dpi,96));
        const int target=transit.target(actor,primary,nest,pos.height());
        assert(std::abs(pos.x()-target)<=1&&pos.y()==pos.floorY());
        assert(transit.route[actor].t==0&&transit.route[actor].total==0);
        if(nest.view==2)assert(exitSteps>=28&&exitSteps<=36);
        else assert(!exitSteps&&nest.drawer.width==gripWidth&&departing>40);
        std::printf("PASS %s dpi %d start %s%s view %d sill %.0f yaw %.0f pitch %.0f beats %d effort %.2f reach/climb %.1f door frames %d/%d enter %.2fs leave %.2fs max step %.1f physical px / %.1f room units\n",
                    actor?"zy":"Prune",primary.dpi,start==0?"floor":start==1?"window":"negative-x monitor",
                    close?" (closed)":"",nest.view,sill(),state.yaw/radian,state.pitch/radian,beats,effort,actor?climbDistance:reach,enteringSteps,exitSteps,entryTicks*dt,(stepCount-entryTicks)*dt,largestStep,largestHomeStep);
    }
};
}
int main(){
    std::setvbuf(stdout,nullptr,_IONBF,0);
    SetEnvironmentVariableW(L"PRUNE_OFFSCREEN",L"1");
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR key=0;
    assert(Gdiplus::GdiplusStartup(&key,&input,nullptr)==Gdiplus::Ok);
    for(int i:{0,1}){
        Trial(i,96,2).floating();
        for(int dpi:{96,120,144,192})Trial(i,dpi,2).run(0,false);
        for(int dpi:{96,120,144,192})Trial(i,dpi,2).manual(i?314.5f:215.f);
        Trial(i,144,2).manual(i?351.f:93.f,i?-62.f:62.f);
        Trial(i,144,2,true,-36,23).run(0,false);
        Trial(i,120,2,false,39).run(0,false);
        Trial(i,144,2,true,0,90).run(0,false);
        Trial(i,144,2,false,-90,0).run(0,false);
        Trial(i,144,2,true,27,18).manual(102,0,178,-111);
        Trial(i,120,2,false,-32,24).manual(262,0,388,135);
        Trial(i,144,0).run(1,false);
        Trial(i,120,0,true).run(0,false);
        for(bool left:{true,false}){
            Trial(i,96,0,left,0,0,32,600).run(0,false);
            Trial(i,144,0,left,0,0,i?39:48,432).run(0,false);
            Trial(i,192,0,left,0,0,220,320).run(0,false);
        }
        Trial(i,144,0).run(1,true);
        Trial(i,144,2).run(2,false);
        Trial(i,144,2).run(2,true);
    }
    Gdiplus::GdiplusShutdown(key);
}

