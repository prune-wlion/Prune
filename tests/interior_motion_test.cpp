// Full motor, scheduling and projection, with controlled synthetic supports.
#include "exploration.h"
#include "interior_terrain.h"
#include <cassert>
#include <chrono>
#include <cmath>
#include <iostream>
using namespace prune;
using namespace prune::terrain;

struct Lab {
    Snapshot s{{{{0,0,1600,1000},{0,0,1600,960},{0,960,1600,1000},96}},
               {{11,101,{250,665,860,704},{},true,false,Interior::Toolbar,88,Rail},
                {12,102,{828,317,835,665},{},true,false,Interior::Divider,88,West|East},
                {88,98,{130,130,1120,895},L"test"}}};
    Graph graph;
    Options o;
    Character p,z;
    Friendship pair;
    life::Life minds{1432};
    life::Context w{p,z,pair};
    Exploration explore;
    double dt;
    Lab(int hz):dt(1./hz){
        z.little=true;z.pos.crawler(true);
        graph.build(s);
        for(int i:{0,1}){
            auto& pos=w[i].pos;
            pos.screens({{0,0,1600,960,96}});pos.gravity(true);pos.restore(600+i*320,940,60,true);
        }
    }
    Ride& place(int i,Point at){
        auto& r=explore[i];
        assert(r.place(w[i].pos,s,graph,nearest(graph,at),at));
        assert(r.foot.interior!=Interior::None);
        return r;
    }
    void refresh(int i,bool allow=true){
        Graph old=graph;
        graph.build(s);
        explore[i].refresh(w[i].pos,s,graph,o,&old,dt,allow);
    }
    Pose frame(int i,bool active=true){
        auto& r=explore[i];
        r.tick(dt,w[i].pos,s,graph,o,active);
        w[i].pos.tick(float(dt));
        Pose pose;
        r.shape(pose,0,0);
        assert(std::isfinite(r.x+r.y+pose.stretch+pose.gazeX));
        return pose;
    }
};

static void rollTest(int hz){
    float peak=0;
    for(int k=0;k<24;++k){
        Lab l(hz);
        auto& r=l.place(0,{k%2?699.:407.,665});
        bool touched=false;
        OrbPoint before=Orbit::at(k*.29f);
        for(int n=1;n<=hz*2;++n){
            auto pose=l.frame(0);
            auto orb=Orbit::at(k*.29f+n*.72f/hz);
            r.hand(orb,&pose);
            const auto x=orb.x+pose.bend+.52f*pose.sway;
            const auto y=orb.y+1.25f*pose.stretch+2*pose.lift;
            const auto bottom=y-orbRadius*(1+pose.orbPulse);
            assert(bottom>=-1.011f);
            assert(std::hypot(x,y,orb.z)>1.055f);
            if(orb.z>.5f){
                // Approximate projected eye centres. A hand passing in
                // front should clear both eyes, even from the far side.
                for(float side:{-1.f,1.f}){
                    const float ex=.205f*side+.9f*pose.yaw;
                    assert(std::hypot(x-ex,y-.16f-pose.pitch)>.365f);
                }
            }
            if(r.inquiry.t>.76&&r.inquiry.t<.97){
                touched=true;
                assert(std::abs(bottom+1.01f)<.001f);
                assert(std::abs(x)>1.11f&&x*r.inquiry.side>0);
            }
            peak=std::max(peak,hz*std::hypot(orb.x-before.x,orb.y-before.y,orb.z-before.z));
            before=orb;
        }
        assert(touched&&!r.interiorActing());
        for(int n=0;n<hz*11;++n){l.frame(0);assert(!r.interiorActing());}
    }
    std::cout<<"orb peak model units/s "<<peak<<std::endl;
    assert(peak<25);
}

static void motion(int hz){
    Lab l(hz);
    auto& z=l.place(1,{828,500});
    bool first=false,second=false;
    for(int n=0;n<2*hz;++n){
        auto pose=l.frame(1);
        if(pose.tapRight>.56f&&pose.tapLeft<-.25f)first=true;
        if(first&&pose.tapLeft>.44f&&pose.tapRight<-.23f)second=true;
        assert(std::abs(z.x+z.h*.505-828)<.001&&std::abs(z.y-500)<.001);
    }
    assert(first&&second);
    auto& b=l.s.windows[1].rect;
    b.top=467;l.refresh(1);
    assert(z.retreats==1&&z.escaping&&z.y==500);
    for(int n=0;n<2*hz;++n)l.frame(1);
    assert(z.bound&&z.y>535);
    l.s.windows[1].eligible=false;l.refresh(1);
    assert(z.freefall);
    for(int n=0;n<4*hz;++n)l.frame(1);
    assert(!z.freefall&&z.foot.owner!=12);
}

static void changes(int hz){
    Lab l(hz);
    auto& p=l.place(0,{477,665});
    for(int j=0;j<hz;++j){l.frame(0,false);assert(!p.interiorActing());}
    auto& w=l.s.windows[0];
    // The right-docked contact stays still as the host grows from the
    // opposite sides. Do not misread the moving origin as local reflow.
    const double oldY=p.y;
    l.s.windows.back().rect.left-=180;l.refresh(0);
    l.s.windows.back().rect.top-=165;l.refresh(0);
    assert(p.bound&&!p.flight()&&p.x==477&&p.y==oldY);
    w.rect.left=410;l.refresh(0);
    assert(p.x==477);
    for(int j=0;j<hz/4;++j){
        w.rect.top-=3;w.rect.bottom-=3;l.refresh(0);
        l.frame(0);assert(std::abs(p.y+p.h*.505-w.rect.top)<.001);
    }
    assert(p.inquiry.load>.2);
    for(int j=0;j<hz;++j)l.frame(0);
    assert(!p.interiorActing());
    const double before=p.y;
    w.rect.top-=230;w.rect.bottom-=230;l.refresh(0);
    assert(p.freefall&&p.y==before);
    for(int j=0;j<4*hz;++j)l.frame(0);
    assert(!p.bound&&l.p.pos.grounded());
}

static void dividerDrag(int hz){
    for(int actor:{0,1})for(bool wall:{false,true}){
        if(wall&&!actor)continue;
        Lab l(hz);
        const WindowInfo host=l.s.windows.back();
        InteriorTracks tracks;
        InteriorFrame f;f.client=host.rect;
        f.parts={{331,InteriorKind::Seam,wall?Box{828,245,831,756}:Box{265,665,815,668},false,{}}};
        std::uint64_t serial=0;
        auto sample=[&]{tracks.accept(f,96,serial);};
        auto compose=[&]{
            l.s.windows.clear();tracks.append(l.s.windows,host.hwnd,f.client);
            l.s.windows.push_back(host);
        };
        sample();sample();compose();l.graph.build(l.s);
        auto& r=l.place(actor,wall?Point{828,450}:Point{496,665});
        const auto key=r.foot.owner;
        const auto pos=r.foot.point;
        const auto start=tracks.tracks[0].bounds;
        for(int dy:{-1,-12,-98,-189,-168,-59,-125,-337,-154,-6}){
            auto& t=tracks.tracks[0];t.dragging=true;t.bounds=start;
            if(wall){t.bounds.left+=dy;t.bounds.right+=dy;}
            else{t.bounds.top+=dy;t.bounds.bottom+=dy;}
            compose();l.refresh(actor);l.frame(actor,false);
            assert(r.bound&&!r.freefall&&r.foot.owner==key);
            assert(r.foot.point.x==pos.x+(wall?dy:0)&&r.foot.point.y==pos.y+(wall?0:dy));
            assert(std::abs((wall?r.x:r.y)+.505*r.h-(wall?pos.x:pos.y)-dy)<.001);
        }
        sample();compose();l.refresh(actor);
        assert(!l.s.windows[0].sliding&&r.foot.owner==key&&r.bound&&!r.freefall);
        const double x=r.x,y=r.y;
        // Even an active drag must not keep a contact hidden by a new
        // higher window, nor pull the pet to the nearest exposed fragment.
        tracks.tracks[0].dragging=true;compose();
        l.s.windows.insert(l.s.windows.begin(),{44,555,wall?Box{710,380,842,540}:Box{439,556,571,790},L"test"});
        l.refresh(actor);assert(r.freefall&&r.x==x&&r.y==y);
    }
    Lab l(hz);
    auto& w=l.s.windows.front();w.interior=Interior::Divider;w.sliding=true;
    auto& r=l.place(0,{477,665});
    w.rect.top-=150;w.rect.bottom-=150;w.rect.left+=33;w.rect.right+=33;
    l.refresh(0);assert(r.freefall); // tangential jump is a relayout
}

struct ScrollLab:Lab {
    int actor;
    ScrollLab(int hz,int i,int height=60):Lab(hz),actor(i){
        s.windows.erase(s.windows.begin()+1);
        auto& card=s.windows.front();
        card.interior=Interior::Card;card.rect={250,470,860,640};card.sliding=true;
        graph.build(s);
        w[i].pos.restore(540,940,height,true);
        place(i,{540,470});
    }
    void step(int dy,int host=0){
        auto& card=s.windows.front().rect;
        card.top+=dy+host;card.bottom+=dy+host;
        s.windows.back().rect.top+=host;s.windows.back().rect.bottom+=host;
        refresh(actor);frame(actor);
        auto& r=explore[actor];
        assert(!r.flight()&&r.bound&&r.foot.owner==11&&r.foot.point.y==card.top);
    }
};
static void afterScroll(int hz){
    for(int i:{0,1})for(int height:{32,60,138})for(int dir:{-1,1})for(bool reverse:{false,true}){
        ScrollLab l(hz,i,height);
        auto& r=l.explore[i];
        const int travel=height*2/3;
        auto leg=[&](int distance){
            const int frames=hz/10;
            for(int j=0;j<frames;++j)l.step(distance*(j+1)/frames-distance*j/frames);
        };
        if(reverse)leg(-dir*travel);
        leg(dir*travel);
        l.step(-dir); // a rounding correction cannot change the last substantial direction
        assert(!r.confirm&&r.afterScroll.direction==dir&&r.afterScroll.reversed==reverse);
        const auto foot=r.foot.point;
        double peak=0,back=0,hand=0,lead=0,trail=0,eyesAt=0,handAt=0;
        for(int n=0;n<2*hz;++n){
            const auto pose=l.frame(i);
            assert(r.foot.point.x==foot.x&&r.foot.point.y==foot.y&&r.bound&&!r.flight());
            // Compare with the same spring and physical contact, removing
            // only the attention pose. The orbit trails the eye movement.
            auto still=r;still.confirm=0;still.afterScroll={};
            Pose base;still.shape(base,0,0);
            const double gaze=-dir*(pose.gazeY-base.gazeY);
            const double elapsed=(n+2)*l.dt; // includes the correction frame
            if(gaze>peak){peak=gaze;eyesAt=elapsed;}
            back=std::max(back,-gaze);
            const double orb=-dir*(pose.orbAngle-base.orbAngle);
            if(orb>hand){hand=orb;handAt=elapsed;}
            double a=pose.tapLeft-base.tapLeft,b=pose.tapRight-base.tapRight;
            if(dir>0)std::swap(a,b);
            lead=std::max(lead,a);trail=std::max(trail,b);
        }
        assert(peak>.64&&std::abs(eyesAt-.37)<=l.dt&&(reverse?back>.27:back<.001));
        if(i)assert(lead>.40&&trail>.27&&!hand);
        else assert(hand>.27&&handAt>eyesAt+.07&&handAt<eyesAt+.19&&!lead&&!trail);
        assert(!r.confirm&&!r.afterScroll.direction&&!r.interiorActing());
    }
    for(int i:{0,1})for(int mode=0;mode<9;++mode){
        ScrollLab l(hz,i);auto& r=l.explore[i];r.inquiry.pending=false;
        if(mode==0)for(int j=0;j<hz;++j)l.step(j%2?1:-1);
        if(mode==1)l.step(0,-52); // moving the whole window
        if(mode==2){l.s.windows[0].sliding=false;l.step(-27);}
        if(mode>=3){
            l.step(48);
            for(int n=0;n<hz/4;++n)l.frame(i);
            assert(r.confirm>0);
            if(mode==3)l.frame(i,false);
            if(mode==4){l.w[i].pos.grab(540,480);l.frame(i);assert(!r.bound);}
            if(mode==5)r.release("test");
            if(mode==6){l.o.autonomous=false;l.frame(i);}
            if(mode>=7){
                l.w.both=true;l.w.reserved=1u<<(1-i);
                if(mode==7)l.w.focus=true;
                else l.w[i].motion.perform(Action::Sleep);
                l.explore.update(l.dt,l.minds,l.w,l.s,l.graph,l.o);
            }
        }
        for(int n=0;n<hz;++n){
            assert(!r.confirm&&!r.afterScroll.direction);
            l.frame(i);
        }
    }
}

static void releaseAt(Placement& pos,int x,int y,bool flick=false){
    pos.grab(pos.x(),pos.y());pos.drag(x,y,.04f);
    pos.release(flick?0.f:1.f);
}

static void gripManual(int hz,Kind kind,bool interrupt){
    Lab l(hz);
    l.s.windows[0].edges|=Lip;
    l.graph.build(l.s);
    auto& actor=l.z.pos;auto& z=l.explore.z;
    const bool lip=kind==Kind::Under;
    const int x=lip?470:kind==Kind::Left?795:868,y=lip?738:459;
    releaseAt(actor,x,y);
    assert(z.catchInterior(actor,l.s,l.graph,l.o,&l.p.pos));
    assert(z.grip.manual&&z.x==x&&z.y==y&&z.turn==0&&z.foot.kind==kind);
    bool attached=false;
    for(int n=0;n<5*hz;++n){
        const auto before=Point{z.x,z.y};const auto turn=z.turn;
        if(interrupt&&n==hz/4){
            l.s.windows[lip?0:1].eligible=false;l.refresh(1);
        }
        auto pose=l.frame(1);
        if(z.gripping()){
            attached=true;
            assert(z.foot.kind==kind&&!z.grip.manual&&z.brace==0);
            assert(std::abs(pose.wallTurn-angle(kind))<.001);
            const auto c=center(kind,z.foot.point,z.h);
            assert(std::hypot(z.x-c.x,z.y-c.y)<.01);
        }
        if(z.grip.manual||z.gripping()){
            assert(std::abs(z.turn-turn)<10*l.dt);
            assert(std::hypot(before.x-z.x,before.y-z.y)<5.5*z.h*l.dt);
        }
    }
    assert(attached!=interrupt);
    if(lip||interrupt)assert(!z.gripping()&&!z.freefall&&z.foot.kind!=Kind::Under);
}

static void noCatch(){
    for(int mode=0;mode<13;++mode){
        Lab l(60);
        auto& actor=l.z.pos;auto& z=l.explore.z;
        auto& strip=l.s.windows[0];strip.edges|=Lip;
        int x=470,y=738;
        switch(mode){
            case 0:l.o.underside=false;break;
            case 1:l.o.sides=false;x=795;y=459;break;
            case 2:strip.masks={strip.rect};break;
            case 3:strip.host=0;strip.interior=Interior::None;break;
            case 4:x=262;break; // not enough adjacent room for the pads
            case 5:y=790;break; // no magnetic attraction at a distance
            case 6:y=671;break; // wrong side of the lip
            case 7:l.s.windows.back().rect.bottom=768;break;
            case 8:l.s.windows.insert(l.s.windows.begin(),{75,25,{424,758,641,892},{}});break;
            case 9:releaseAt(l.p.pos,481,750);break;
            case 10:l.o.enabled=false;break;
            case 11:break; // user flick
            case 12:l.s.displays[0].fullscreen=true;break;
        }
        l.graph.build(l.s);releaseAt(actor,x,y,mode==11);
        const float speed=actor.vx();
        assert(!z.catchInterior(actor,l.s,l.graph,l.o,&l.p.pos));
        assert(!z.bound&&!actor.projected()&&actor.vx()==speed);
        if(mode==11)assert(actor.thrown());
    }
    Lab l(60);l.s.windows[0].edges|=Lip;l.graph.build(l.s);
    releaseAt(l.p.pos,470,738);
    assert(!l.explore.p.catchInterior(l.p.pos,l.s,l.graph,l.o));
}

static void lowCatch(int hz){
    // A manual catch is still welcome with autonomy off. Rest for a
    // moment, then roll out before touching the very next lower strip.
    Lab l(hz);
    l.o.autonomous=false;
    l.s.windows[0].edges=Lip;
    l.s.windows[1]={12,102,{250,804,860,834},{},true,false,Interior::Toolbar,88,Rail};
    l.graph.build(l.s);
    auto& actor=l.z.pos;auto& z=l.explore.z;
    releaseAt(actor,470,738);
    assert(z.catchInterior(actor,l.s,l.graph,l.o,&l.p.pos));
    int held=0;
    for(int n=0;n<4*hz;++n){
        const double before=z.turn;
        l.explore.update(l.dt,l.minds,l.w,l.s,l.graph,l.o);
        actor.tick(l.dt);
        if(z.gripping())++held;
        assert(std::abs(z.turn-before)<20*l.dt);
    }
    assert(held>2*hz&&held<2.4*hz);
    assert(z.bound&&!z.freefall&&z.foot.owner==12&&!z.turn);
}

// Reproduce the 43 px gap measured below a resized browser at 150% DPI.
// At 48 DIP only 6.64 physical pixels remain after the body's clearance.
static void wallLanding(int hz,int dip,bool right,bool abort){
    Lab l(hz);
    l.s.displays={{{0,0,2560,1600},{0,0,2560,1528},{0,1528,2560,1600},144}};
    const int left=right?24:1017,edge=right?1543:1017;
    l.s.windows={{11,101,{left+2,84,left+1517,135},{},true,false,Interior::Toolbar,88,Lip},
                 {88,98,{left,15,left+1519,1485},L"test"}};
    l.graph.build(l.s);
    auto& actor=l.z.pos;auto& z=l.explore.z;
    actor.screens({{0,0,2560,1528,144}});actor.restore(860,1500,dip,true);
    const Point start{double(edge),1485},goal{right?1280.:1250.,1528};
    assert(z.place(actor,l.s,l.graph,nearest(l.graph,start),start));
    assert(z.h==dip*3/2&&vertical(z.foot.kind));
    assert(z.route(actor,l.s,l.graph,nearest(l.graph,goal),goal,l.o));
    assert(z.move()==int(Move::Drop));
    const double begin=z.turn,baseX=z.x,baseY=z.y;
    double peak=0;
    bool shifted=false,fall=false,cancelled=false,cleared=false;
    for(int n=0;n<7*hz;++n){
        const double before=z.turn;
        if(abort&&!cancelled&&shifted){z.stop();cancelled=true;}
        auto pose=l.frame(1);
        assert(std::abs(z.turn-before)<.35&&std::abs(pose.wallTurn-z.turn)<.002);
        peak=std::max(peak,std::abs(z.turn-before));
        if(z.move()==int(Move::Drop)){
            assert(std::abs(pose.sway)<.34f&&pose.lift>=0&&pose.lift<.19f);
            if(dip==48&&!shifted)assert(pose.lift>.04f);
            cleared|=(right?pose.sway:-pose.sway)>.23f;
            if(z.flight()){
                fall=true;
                assert(std::abs(z.y-baseY-.5*z.g*z.elapsed*z.elapsed)<.01);
            }else if(std::abs(begin-z.turn)>.09){
                shifted=true;
                assert(z.x==baseX&&z.y==baseY);
            }
        }
        if(!abort&&z.legs[int(Move::Drop)]&&z.move()==int(Move::Walk))break;
        if(cancelled&&n>hz)break;
    }
    assert(shifted);
    if(abort){assert(cancelled&&!fall&&z.gripping()&&z.turn==begin);return;}
    assert(cleared&&fall&&z.legs[int(Move::Drop)]==1&&z.move()==int(Move::Walk));
    assert(z.turn==0&&std::abs(z.y-(1528-.505*z.h))<.01);
    if(right)std::cout<<hz<<"Hz "<<dip<<" DIP wall drop peak "<<peak<<" rad/frame\n";
}

static void lipPivot(int hz,bool right,bool reverse){
    Lab l(hz);
    l.s.windows[0].rect={100,170,900,220};l.s.windows[0].edges=Lip;
    l.s.windows.back().rect={98,80,902,910};l.s.windows[1].eligible=false;
    l.graph.build(l.s);
    Point a{right?900.:100.,220},b{right?902.:98.,220};
    if(reverse)std::swap(a,b);
    auto& z=l.explore.z;
    const int from=nearest(l.graph,a),to=nearest(l.graph,b);
    assert(z.place(l.z.pos,l.s,l.graph,from,a));
    z.path={{Move::Corner,from,to,a,b,0,false,true}};
    for(int n=0;n<hz&&z.routing();++n){
        const auto before=Point{z.x,z.y};
        const auto turn=z.turn;
        l.frame(1);
        assert(std::hypot(z.x-before.x,z.y-before.y)<3.1*z.h*l.dt);
        assert(std::abs(std::remainder(z.turn-turn,6.283185307))<5.1*l.dt);
        // The soft skirt must roll across the actual inset, even mid-turn.
        const double tipX=z.x+.505*z.h*std::sin(z.turn);
        const double tipY=z.y+.505*z.h*std::cos(z.turn);
        assert(std::abs(tipY-220)<.01&&tipX>=std::min(a.x,b.x)-.01&&tipX<=std::max(a.x,b.x)+.01);
    }
    assert(!z.routing()&&z.surface==to);
}

// Lift a toolbar, then widen the adjacent side panel. Sample at 10 Hz as
// the geometry observer does, while running the actor at independent rates.
static void wallRefuge(int hz,bool right,bool allow){
    Lab l(hz);
    const int start=right?435:428;
    auto& rail=l.s.windows[0];auto& wall=l.s.windows[1];
    wall.rect={428,184,435,606};
    const int left=right?start+108:start-108-240;
    rail.rect={left,452,left+240,496};rail.edges=Rail|Lip;
    l.graph.build(l.s);
    auto& z=l.place(1,{double(start),338});
    int last=-1;
    for(int n=0;n<5*hz;++n){
        const double t=double(n)/hz;
        auto ease=[](double t){t=std::clamp(t,0.,1.);return t*t*(3-2*t);};
        if(int(t*10)!=last){
            last=int(t*10);
            const int lift=int(99*ease((t-.15)/1.7));
            const int shift=int(84*ease((t-1.96)/1.7))*(right?1:-1);
            rail.rect.top=452-lift;rail.rect.bottom=496-lift;
            wall.rect.left=428+shift;wall.rect.right=435+shift;
            l.refresh(1,allow);
        }
        auto before=z.y;
        l.frame(1);
        assert(std::abs(before-z.y)<=1.44*z.h/hz+.01);
        assert(z.foot.owner==12&&!z.freefall);
        const auto x=right?wall.rect.right:wall.rect.left;
        assert(std::abs(z.foot.point.x-x)<.01);
        if(allow&&std::abs(z.foot.point.x-start)>108-z.h)
            assert(z.y+.75*z.h<rail.rect.top);
    }
    if(allow)assert(z.retreats==1&&!z.routing()&&z.y<296);
    else assert(!z.retreats&&z.y==338);
}

static void unobstructed(int hz){
    for(int mode:{0,1,2,3}){
        Lab l(hz);
        auto& rail=l.s.windows[0];
        rail.rect=mode==1?Box{400,590,740,622}:Box{849,590,1050,622};
        if(mode==2)rail.host=470;
        l.graph.build(l.s);
        auto& z=l.place(1,{835,547});
        if(mode==0){
            // Rigid host translation.
            for(auto& w:l.s.windows){
                w.rect.top-=10;w.rect.bottom-=10;
                w.rect.left-=14;w.rect.right-=14;
            }
        }else{
            rail.rect.top-=22;rail.rect.bottom-=22;
            if(mode==3)rail.masks.push_back(rail.rect);
        }
        l.refresh(1);l.frame(1);
        assert(z.bound&&!z.routing()&&z.retreats==0);
    }
}

static void concern(int hz){
    for(int eye:{0,1})for(bool quiet:{false,true}){
        Lab l(hz);auto& p=l.place(0,{626,665});auto& z=l.place(1,{828,479});
        Ride& sitter=eye?z:p;
        Ride& falling=eye?p:z;
        auto& peer=l.w[1-eye].pos;
        falling.release("test");falling.alert=.3;
        assert(sitter.witnessFall(l.dt,falling,peer,quiet)!=quiet);
        for(int j=0;j<hz*2;++j){
            l.frame(1-eye);
            assert(!sitter.witnessFall(l.dt,falling,peer,quiet));
            if(j==hz/5){
                Pose sample{};
                sitter.shape(sample,0,0);
                if(!quiet)assert(std::hypot(sample.gazeX,sample.gazeY)>.5);
            }
        }
        assert(sitter.inquiry.concern==0);
    }
}

static void notice(int hz){
    Lab l(hz);
    auto& p=l.place(0,{626,665});
    auto& z=l.place(1,{828,479});
    for(auto& a:l.explore.agent)a.delay=10;
    int greet=0;
    for(int j=0;j<hz*5;++j){
        l.explore.update(l.dt,l.minds,l.w,l.s,l.graph,l.o);
        if(p.inquiry.glance>0&&z.inquiry.glance>0){
            Pose eye;
            p.shape(eye,0,0);
            if(eye.gazeY>.2f&&eye.gazeX>.3f)++greet;
        }
    }
    assert(greet>hz/5&&l.minds.m[0].memory.size()==1&&l.minds.m[1].memory.size()==1);
    assert(!p.interiorActing()&&!z.interiorActing());
}

static void choose(int hz){
    for(int i:{0,1})for(float activity:{.02f,.95f}){
        Lab l(hz);
        l.s.windows[0].rect={204,860,975,890};
        l.s.windows[1].rect.bottom=886;
        l.s.windows[0].eligible=!i;
        l.graph.build(l.s);
        auto& r=l.explore[i];
        l.w[i].pos.restore(763,960,60,true);
        l.minds.activity=activity;
        for(int n:{life::Curiosity,life::Play,life::Energy})l.minds.m[i].needs[n]=1;
        l.explore.choose(i,l.minds,l.w,l.s,l.graph,l.o);
        if(activity>.5f){assert(r.goal.interior==Interior::None);continue;}
        assert(r.goal.owner==(i?12u:11u));
        assert(l.explore.agent[i].aim==(i?Aim::ClingSeam:Aim::FeelRail));
        for(int n=0;n<hz*12&&r.routing();++n)l.frame(i);
        assert(r.bound&&r.arrived&&r.foot.owner==r.goal.owner);
        l.s.windows[i].masks.push_back(l.s.windows[i].rect);
        l.refresh(i);
        assert(r.freefall);
    }
}

static void courtesy(int hz,bool zy){
    Lab l(hz);
    auto& r=l.place(zy,zy?Point{828,451}:Point{470,665});
    Point to=r.foot.point;
    if(zy)to.y+=94;else to.x+=94;
    const auto initial=Point{r.x,r.y};
    assert(r.route(l.w[zy].pos,l.s,l.graph,r.surface,to,l.o));
    r.yieldTo({r.x-25,r.y-19});
    bool tucked=false,checked=false;
    for(int n=0;n<hz*3;++n){
        const auto prev=Point{r.x,r.y};
        auto pose=l.frame(zy);
        if(n<=hz/20)assert(initial.x==r.x&&initial.y==r.y);
        if(n<hz/4)tucked|=pose.stretch<-.052f;
        if(r.inquiry.courtesy>0&&r.inquiry.courtesy<=.25)
            checked|=pose.eyeOpen<.86f;
        assert(std::hypot(r.x-prev.x,r.y-prev.y)<2.71*r.h/hz);
        assert(!r.inquiry.t);
    }
    assert(tucked&&checked&&r.arrived&&r.inquiry.courtesy<=0);
}

enum class Result { Join, TooHigh, Tired, NoExit, Occluded, OtherHost, Focus };
static void passage(int hz,Result expected){
    Lab l(hz);
    auto& ai=l.explore;
    const int upper=expected==Result::TooHigh?492:657;
    l.s.windows[0].rect={260,789,886,828};
    // A real intervening window catches every return drop. The
    // invitation must not ask zy to leave the host or skip that sill.
    if(expected==Result::NoExit)
        l.s.windows.insert(l.s.windows.begin(),{133,881,{0,720,1600,752},L"other"});
    auto& ledge=l.s.windows[expected==Result::NoExit?2:1];
    ledge={12,102,{390,upper,768,upper+40},{},true,false,Interior::Toolbar,88,Rail|Lip|West|East};
    if(expected==Result::NoExit){
        ledge.rect.left=140;ledge.rect.right=1100;ledge.edges=Rail;
    }
    if(expected==Result::OtherHost)ledge.host=99;
    l.graph.build(l.s);
    l.w[0].pos.restore(500,940,86,true);l.w[1].pos.restore(450,940,72,true);
    auto& z=l.place(1,{455,789});
    for(int n=0;n<hz*2;++n)l.frame(1);
    auto& p=l.place(0,{635,789});
    if(expected==Result::Tired)l.minds.m[1].needs[life::Energy]=.15f;
    for(auto& a:ai.agent)a.delay=12;
    Point goal{635,double(upper)};
    assert(p.route(l.w[0].pos,l.s,l.graph,nearest(l.graph,goal),goal,l.o));
    bool interrupted=false,wave=false,smile=false,contact=false;
    for(int n=0;n<hz*6;++n){
        if(expected==Result::Focus&&p.inquiry.t>.37)l.w.focus=true;
        if(!interrupted&&expected==Result::Occluded&&z.flight()&&z.elapsed>.11){
            const auto old=l.graph;ledge.masks={ledge.rect};l.graph.build(l.s);
            auto before=Point{z.x,z.y};
            for(int i:{0,1})ai[i].refresh(l.w[i].pos,l.s,l.graph,l.o,&old,l.dt);
            assert(z.freefall&&z.x==before.x&&z.y==before.y);
            interrupted=true;
        }
        ai.update(l.dt,l.minds,l.w,l.s,l.graph,l.o);
        if(p.inquiry.t>.75)contact=true;
        if(ai.pass.calls)assert(contact);
        Pose pose;
        z.shape(pose,0,0);
        if(z.inquiry.ack>0){
            wave|=pose.tapRight>.72f&&pose.tapLeft<-.43f;
            smile|=pose.curl<-.68f;
        }
    }
    assert(ai.pass.phase==Exploration::Passage::None);
    if(expected==Result::OtherHost||expected==Result::Focus){
        assert(!ai.pass.calls&&!z.legs[int(Move::Jump)]);return;
    }
    assert(ai.pass.calls==1);
    if(expected==Result::Occluded){
        assert(interrupted&&ai.pass.broken==1&&!ai.pass.joined);
    }else if(expected==Result::Join){
        assert(ai.pass.joined==1&&smile&&z.foot.owner==12&&z.legs[int(Move::Jump)]==1);
        assert(std::abs(z.x-p.x)>.56*(z.h+p.h));
    }else{
        assert(ai.pass.declined==1&&wave&&z.foot.owner==11&&!z.legs[int(Move::Jump)]);
        if(expected==Result::Tired)assert(z.x==455);
        else assert(z.x>500&&z.legs[int(Move::Walk)]==1);
    }
}

// Optional long run. Change the top of the toolbar, shorten and then
// withdraw the vertical divider, restore both, repeat under Life's clock.
static void day(int hours){
    Lab l(30);
    auto& ai=l.explore;auto& w=l.w;auto& minds=l.minds;
    auto& s=l.s;auto& graph=l.graph;
    const auto dt=l.dt;
    s.windows[0].rect={175,849,975,879};
    s.windows[1].rect={827,410,835,879};
    if(hours>24)s.windows.insert(s.windows.begin()+2,
        WindowInfo{13,103,{285,720,761,756},{},true,false,Interior::Toolbar,88,Rail|Lip|West|East});
    graph.build(s);
    int anim[2]{},touch[2]{},grip[2]{},meet=0,away[2]{},maxAway[2]{},passAge=0;
    for(int t=0;t<30*3600*hours;++t){
        const int phase=t%720;
        if(phase==120||phase==380||phase==525||phase==690){
            s.windows[0].rect.top=phase==380?812:849;
            s.windows[0].rect.bottom=s.windows[0].rect.top+30;
            s.windows[1].rect.top=phase==120?453:410;
            s.windows[1].eligible=phase!=525;
            if(hours>24&&phase==525){
                auto& rail=s.windows[2];
                const int period=t/720;
                rail.eligible=period%4!=0;
                if(period%4==1){
                    ++rail.generation;
                    rail.rect.top=period%8==1?720:563;
                    rail.rect.bottom=rail.rect.top+36;
                }
            }
            auto old=graph;graph.build(s);
            for(int i:{0,1}){
                ai.agent[i].dirty=true;
                ai[i].refresh(w[i].pos,s,graph,l.o,&old,.1);
            }
        }
        w.hour=(t/108000+12)%24;
        w.focus=t%24600>=22200;
        if(t%239==0)minds.pulse();
        auto glance=ai.p.inquiry.glance;
        const double act[]={ai.p.inquiry.t,ai.z.inquiry.t};
        ai.update(dt,minds,w,s,graph,l.o);
        if(ai.pass.phase!=Exploration::Passage::None)assert(++passAge<30*7);else passAge=0;
        if(ai.p.inquiry.glance>0&&glance<=0)++meet;
        minds.tick(dt,w);l.pair.tick(dt,l.p,l.z,true,true,true,false,w.focus,true);
        for(int i:{0,1}){
            auto& a=w[i];auto& pos=a.pos;
            pos.tick(dt);a.motion.quiet(true);a.motion.tick(dt,0,0,false,0,0);
            if(i)a.beanTick(dt,false,w.focus,false);
            a.bounce.spin(!i);a.bounce.tick(pos,true,dt);
            assert(std::isfinite(pos.vx())&&std::isfinite(pos.vy()));
            assert(pos.y()<=965&&pos.y()>=0);
            auto& r=ai[i];
            if(r.bound){
                assert(r.flight()||(r.surface>=0&&r.surface<int(graph.surfaces.size())));
                maxAway[i]=std::max(maxAway[i],++away[i]);
                if(r.foot.interior!=Interior::None&&!r.flight()){++touch[i];if(r.gripping())++grip[i];}
                if(r.inquiry.t>0&&act[i]<=0)++anim[i];
            }else away[i]=0;
            assert(minds.m[i].memory.size()<=16);
        }
    }
    assert(meet>0&&!grip[0]&&grip[1]>0);
    for(int i:{0,1}){
        assert(anim[i]>20&&maxAway[i]<30*180);
        std::cout<<hours<<"h simulated "<<(i?"zy":"Prune")<<" probes "<<anim[i]<<" on controls "<<touch[i]/30.
                 <<"s, grip "<<grip[i]/30.<<"s, longest trip "<<maxAway[i]/30.<<"s, shared greetings "<<meet<<'\n';
    }
    if(hours>24){
        assert(ai.pass.joined&&ai.pass.declined);
        assert(ai.pass.calls==ai.pass.joined+ai.pass.declined+ai.pass.broken+
                              (ai.pass.phase!=Exploration::Passage::None));
        std::cout<<"autonomous calls "<<ai.pass.calls<<", joined "<<ai.pass.joined<<", declined "
                 <<ai.pass.declined<<", interrupted "<<ai.pass.broken<<'\n';
    }
}

// Optional repeatable timing fixture. No OS window discovery or GPU work.
// Exercise both a nearby ledge and a trip across many unrelated windows.
static void mobility(){
    using Clock=std::chrono::steady_clock;
    for(auto grid:{std::pair{3,2},std::pair{8,5},std::pair{16,9}}){
        Lab l(60);auto& s=l.s;auto& g=l.graph;auto& ai=l.explore;
        const auto [cols,rows]=grid;
        const int width=250*cols,bottom=221*rows+120;
        s.displays={{{0,0,width,bottom+40},{0,0,width,bottom},{0,bottom,width,bottom+40},96}};
        s.windows.clear();
        for(int r=0;r<rows;++r)for(int c=0;c<cols;++c){
            const int id=1+r*cols+c,x=c*250+27,y=r*221+168;
            s.windows.push_back({Window(id),unsigned(id),{x,y,x+195,y+162},{}});
        }
        g.build(s);
        auto summary=[](std::vector<double> time){
            std::sort(time.begin(),time.end());
            std::cout<<" "<<time[time.size()/2]<<"/"<<time[(time.size()*95)/100];
        };
        for(int i:{0,1}){
            auto& pos=l.w[i].pos;pos.screens({{0,0,width,bottom,96}});
            pos.restore(108,bottom,64,true);
            auto ability=ai[i].ability(pos,l.o);
            std::vector<double> local,longTrip,decision;
            const int samples=24;
            int reached=0,nearby=0;
            for(int n=-2;n<samples;++n){
                const double x=108.+n;
                const Point foot{x,double(bottom)},adjacent{x,double(bottom-173)},
                    far{width-120.,168.};
                const int start=nearest(g,foot);
                for(auto target:{adjacent,far}){
                    const int to=nearest(g,target);
                    const auto before=Clock::now();
                    auto plan=g.plan(start,foot,to,target,ability);
                    double ms=std::chrono::duration<double,std::milli>(Clock::now()-before).count();
                    if(n<0)continue;
                    auto& out=target.y==far.y?longTrip:local;out.push_back(ms);
                    if(!plan.steps.empty())++reached;
                }
                ai[i].cancel(pos);pos.restore(int(x),bottom,64,true);
                auto begin=Clock::now();
                ai.choose(i,l.minds,l.w,s,g,l.o);
                const double ms=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
                if(n>=0){
                    decision.push_back(ms);
                    if(ai[i].routing())++nearby;
                }
            }
            ai[i].cancel(pos);
            std::cout<<cols*rows<<" windows "<<g.surfaces.size()<<" surfaces "<<(i?"zy":"Prune")
                <<" local/far/choose (p50/p95 ms)";
            summary(local);summary(longTrip);summary(decision);
            std::cout<<" routes "<<reached<<"/"<<2*samples<<" starts "<<nearby<<"/"<<samples<<std::endl;
        }
    }
}

static void railMobility(int hz){
    for(int actor:{0,1}){
        Lab l(hz);
        l.s.windows={
            {11,101,{0,845,1600,846},{},true,false,Interior::Marked,88,Rail},
            {12,102,{0,827,1600,828},{},true,false,Interior::Divider,88,Rail},
            {88,98,{0,0,1600,960},L"test"}};
        l.graph.build(l.s);
        auto& r=l.explore[actor];auto& pos=l.w[actor].pos;
        const Point here{563,960},there{563,845};
        assert(r.place(pos,l.s,l.graph,nearest(l.graph,here),here));
        assert(r.route(pos,l.s,l.graph,nearest(l.graph,there),there,l.o));
        assert(r.path.size()==1&&r.move()==int(Move::Jump));
        double highest=960;
        for(int i=0;i<2*hz&&r.routing();++i){
            l.frame(actor);highest=std::min(highest,r.y+.505*r.h);
        }
        assert(r.foot.owner==11&&highest>827&&highest<845);
        auto run=there;run.x+=4*r.h;
        assert(r.route(pos,l.s,l.graph,r.surface,run,l.o));
        int steps=0;
        double peak=0;
        while(r.routing()&&steps<3*hz){
            l.frame(actor);++steps;
            peak=std::max(peak,r.vx/r.h);
        }
        const double speed=actor?1.87*1.30:2.67*1.38;
        assert(std::abs(peak-speed)<1e-6&&std::abs(steps*l.dt-(4/speed+.17))<l.dt+.0001);
        assert(!r.routing()&&std::abs(r.x-run.x)<.001&&!r.vx);
    }
    Lab l(hz);l.s.windows[0].eligible=false;
    l.s.windows[1].edges=West;l.s.windows.back().rect={0,0,1600,960};l.graph.build(l.s);
    auto& r=l.place(1,{828,574});
    l.w.reserved=1;
    for(int n:{life::Curiosity,life::Play,life::Energy})l.minds.m[1].needs[n]=1;
    l.explore.choose(1,l.minds,l.w,l.s,l.graph,l.o);
    assert(r.routing()&&r.goal.owner==12&&r.goal.point.y<r.y-1.04*r.h);
    for(int t=0;t<3*hz&&r.routing();++t)l.frame(1);
    assert(r.gripping()&&r.arrived&&r.legs[int(Move::Climb)]==1);
}
int main(int argc,char** argv){
    if(argc==2&&std::string(argv[1])=="--mobility"){mobility();return 0;}
    noCatch();
    for(int hz:{30,60,144}){
        railMobility(hz);
        rollTest(hz);
        motion(hz);
        changes(hz);
        dividerDrag(hz);
        afterScroll(hz);
        for(auto side:{Kind::Left,Kind::Right,Kind::Under})for(bool lost:{false,true})
            gripManual(hz,side,lost);
        lowCatch(hz);
        for(int dip:{32,48})for(bool right:{false,true})for(bool abort:{false,true})
            wallLanding(hz,dip,right,abort);
        for(bool right:{false,true})for(bool reverse:{false,true})lipPivot(hz,right,reverse);
        notice(hz);
        concern(hz);
        choose(hz);
        for(bool zy:{false,true})courtesy(hz,zy);
        for(auto outcome:{Result::Join,Result::TooHigh,Result::Tired,Result::NoExit,
                          Result::Occluded,Result::OtherHost,Result::Focus})passage(hz,outcome);
        for(bool right:{false,true})for(bool allow:{false,true})wallRefuge(hz,right,allow);
        unobstructed(hz);
        std::cout<<"PASS "<<hz<<"Hz orb contact, native lobe pressure, yielding, load transfer, release, peer glance, route, occlusion, wall clearance, 7 invitation outcomes, manual lip/wall catch, low drop, corner pivots\n";
    }
    if(argc==2&&std::string(argv[1])=="--day")day(24);
    if(argc==2&&std::string(argv[1])=="--three-days")day(72);
    return 0;
}
