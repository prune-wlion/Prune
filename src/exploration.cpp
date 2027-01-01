#include "exploration.h"
#include <algorithm>
#include <cmath>

namespace prune::terrain {
namespace {
// Reserve the swept area of supported segments, not just the goal. A
// route to a wall may first walk *across* the companion's landing strip.
// Reservations come from live paths, so release and rerouting remove them
// without a second clock or a persistent lock.
struct Lane {int surface;double lo,hi;};
std::vector<Lane> lanes(const Graph& graph,const Ride& ride,const Placement& pos){
    std::vector<Lane> spans;
    auto pin=[&](int j,Point a,Point b){
        if(j<0||j>=int(graph.surfaces.size())||graph.surfaces[j].kind==Kind::Floor)return;
        const bool wall=vertical(graph.surfaces[j].kind);
        double u=wall?a.y:a.x,v=wall?b.y:b.x;
        spans.push_back({j,std::min(u,v),std::max(u,v)});
    };
    if(!ride.bound||ride.freefall)return spans;
    if(!ride.flight())pin(ride.support(pos,graph),ride.foot.point,ride.foot.point);
    for(size_t k=ride.cursor;k<ride.path.size();++k){
        const auto& step=ride.path[k];
        if(step.from==step.to)pin(step.from,k==ride.cursor?ride.foot.point:step.start,step.end);
        else{
            if(k!=ride.cursor||!ride.flight())pin(step.from,step.start,step.start);
            pin(step.to,step.end,step.end);
        }
    }
    return spans;
}
bool clearLane(const Graph& graph,const Route& proposed,const std::vector<Lane>& busy,double h,double peerH){
    const double gap=.53*(h+peerH);
    for(const auto& s:proposed.steps)for(const auto& other:busy){
        if(other.surface!=s.from&&other.surface!=s.to){
            // Splitter and panel can be independent contacts at an elbow.
            // Reserve room for both bodies there, not just both pins.
            const auto& peer=graph.surfaces[other.surface];
            if(!peer.host)continue;
            auto swept=[&](int id,Point a,Point b){
                const auto& edge=graph.surfaces[id];
                if(edge.host!=peer.host)return false;
                Point c=peer.a,d=peer.a;
                if(vertical(peer.kind)){c.y=other.lo;d.y=other.hi;}
                else {c.x=other.lo;d.x=other.hi;}
                c=center(peer.kind,c,peerH);d=center(peer.kind,d,peerH);
                a=center(edge.kind,a,h);b=center(edge.kind,b,h);
                const double dx=std::max({0.,std::min(a.x,b.x)-d.x,c.x-std::max(a.x,b.x)});
                const double dy=std::max({0.,std::min(a.y,b.y)-d.y,c.y-std::max(a.y,b.y)});
                return dx*dx+dy*dy<gap*gap;
            };
            if(s.from==s.to?swept(s.from,s.start,s.end):
               swept(s.from,s.start,s.start)||swept(s.to,s.end,s.end))return false;
            continue;
        }
        bool wall=vertical(graph.surfaces[other.surface].kind);
        double x=wall?s.start.y:s.start.x,y=wall?s.end.y:s.end.x;
        if(s.from!=s.to){
            if(other.surface==s.from)y=x;
            else x=y;
        }
        if(std::max(x,y)>other.lo-gap&&std::min(x,y)<other.hi+gap)return false;
    }
    return true;
}
}
const char* describe(Aim a){
    constexpr const char* labels[]={"初探新窗","去更高处","巡视窗沿","跨屏散步","寻找同伴","在高处等候","试跳邻窗",
                                   "静处歇脚","跟随同伴","探头看看","回到任务栏","倒挂探险","新路连通","照看倒挂的同伴","沿侧面探路",
                                   "用绿球试试边沿","顺着分隔线攀爬","探探面板边沿",
                                   "去卡片上看看","沿卡片侧面攀爬","去浮层边沿看看"};
    return labels[int(a)];
}
void Explorer::sense(double dt,const Ride& ride,const Graph& graph,int support,Point here,const Ability& ability){
    rescan=std::max(0.,rescan-dt);notice=std::max(0.,notice-dt);cooldown=std::max(0.,cooldown-dt);
    if(support<0||support>=int(graph.surfaces.size())||ride.freefall)return;
    const auto& source=graph.surfaces[support];
    if(!horizontal(source.kind))return;
    const bool first=!surveyed||from!=source.hwnd||origin!=source.generation;
    if(!first&&(!dirty||rescan>0))return;
    rescan=.26;dirty=false;surveyed=true;
    from=source.hwnd;origin=source.generation;
    if(first){opportunity=0;notice=0;rejected.clear();}
    std::vector<std::uint64_t> next;
    std::vector<Exit> open;
    double nearest=1e10;
    for(const auto& step:graph.exits(support,here,ability)){
        const auto& dest=graph.surfaces[step.to];
        if(!dest.hwnd||dest.retiring)continue;
        next.push_back(dest.generation);
        if(step.move!=Move::Jump&&step.move!=Move::Walk&&step.move!=Move::Corner)continue;
        open.push_back({dest.hwnd,dest.generation,dest.kind,step.move});
        if(first||cooldown>0||std::find(paths.begin(),paths.end(),open.back())!=paths.end())continue;
        double distance=std::abs(step.end.x-here.x)+.5*std::abs(step.end.y-here.y);
        if(distance<nearest){
            nearest=distance;opportunity=dest.generation;connection=step.move;targetKind=dest.kind;
        }
    }
    if(nearest<1e10){
        notice=4.2;cooldown=8;++discoveries;rejected.clear();
        delay=std::min(delay,.55);
    }
    if(std::none_of(open.begin(),open.end(),[&](const Exit& e){
        return e.token==opportunity&&e.how==connection&&e.kind==targetKind;
    }))notice=0;
    paths.swap(open);
    reachable.swap(next);
}

void Exploration::reset(life::Context w){
    pass={};
    for(int i:{0,1}){
        (*this)[i].cancel(w[i].pos);
        agent[i]={};agent[i].delay=i?3:5;
    }
}
void Exploration::update(double dt,life::Life& lives,life::Context w,const Snapshot& s,
                         const Graph& graph,const Options& o,bool quiet){
    using namespace life;
    w.z.pos.allowScreenGrip(!o.enabled||o.screen);
    for(int i=0;i<=int(w.both);++i){
        if(w.reserved&(1u<<i))continue;
        Ride& r=(*this)[i];
        auto& a=agent[i];auto& m=lives.m[i];auto& pet=w[i];auto& pos=pet.pos;
        const bool paused=quiet||w.focus||!o.autonomous||!w.enabled||pet.wantsSleep();
        if(paused&&(r.routing()||r.reroute)&&!r.flight()&&r.move()!=2){
            r.stop();a.delay=2;
            if(r.gripping())r.release("放开触手");
        }
        if(!o.enabled){if(r.bound)r.cancel(pos);continue;}
        const bool manual=r.perch>0&&!quiet&&!w.focus&&!pet.wantsSleep();
        const double drive=m.initiative(lives.activity);
        // Resting on top recovers the skirt. Holding upside down costs
        // more than a vertical grip. Never unhook mid-step or during a catch.
        if(r.bound&&r.gripping()&&!r.flight()&&!r.freefall)
            a.gripLoad=std::min(1.,a.gripLoad+dt*(r.foot.kind==Kind::Under?1.35:1.)*
                (r.routing()?.46:1.)/(4.3+5.6*m.needs[Energy]+2.2*drive));
        else a.gripLoad=std::max(0.,a.gripLoad-dt*.40);
        if(i){
            r.fatigue=a.gripLoad;
            if(r.gripping()&&!r.routing()&&!manual&&!paused&&a.gripLoad>=.79&&a.gripLoad<1.)
                a.delay=std::max(a.delay,dt+.11);
        }
        if(r.bound&&r.gripping()&&!r.routing()&&!r.reroute&&!r.freefall&&
           ((paused&&!manual)||(!manual&&a.gripLoad>=1.)))r.release("收好触手，松开边沿");
        const bool expressive=!paused&&!w.busy&&m.node.id<0&&pet.motion.action()==Action::Idle&&
                              lives.activity<.76f&&!lives.link.active();
        // Returning to a familiar tool strip is often just a commute. Keep
        // tactile curiosity for new contacts, a fresh path or a long absence.
        if(r.inquiry.pending&&r.foot.host&&a.aim!=Aim::Crossing&&
           std::any_of(a.felt.begin(),a.felt.end(),[&](const Explorer::Seen& e){
               return e.window==r.foot.owner&&e.generation==r.foot.generation&&
                      lives.now-e.at<(i?46.:74.);
           }))r.inquiry.pending=false;
        const bool inspecting=r.inquiry.t>0||r.inquiry.peek>0;
        r.tick(dt,pos,s,graph,o,expressive);
        if(!inspecting&&(r.inquiry.t>0||r.inquiry.peek>0)){
            a.felt.push_back({r.foot.owner,r.foot.generation,lives.now});
            if(a.felt.size()>6)a.felt.pop_front();
            if(r.inquiry.peek>0)lives.remember(i,r.reason,i,.035f);
        }
        if(!std::isfinite(r.x)||!std::isfinite(r.y)||(r.freefall&&r.airTime>6)){
            r.cancel(pos);pos.center();r.reason="支撑异常 · 回到工作区";
        }
        if(r.arrived){
            if(a.aim==Aim::Crossing&&a.connection==Move::Walk)r.returnLook=1.12;
            r.arrived=false;
            if(r.foot.owner){
                a.seen.push_back({r.foot.owner,r.foot.generation,lives.now});
                if(a.seen.size()>12)a.seen.pop_front();
            }
            a.delay=r.bound&&r.foot.kind!=Kind::Floor?(r.gripping()?1.0:2.6+3.2*m.draw()):13+14*m.draw();
            if(r.foot.interior!=Interior::None&&r.gripping())a.delay=2.16;
            if(!paused&&lives.activity<.60f&&m.needs[Energy]>.25f){
                if(r.foot.interior!=Interior::None&&!r.gripping())
                    a.delay=std::max(1.85,a.delay*.60);
                if(r.foot.kind==Kind::Floor&&std::any_of(graph.surfaces.begin(),graph.surfaces.end(),
                   [&](const Surface& edge){return edge.host&&edge.display==r.foot.display;}))
                    a.delay*=.44;
            }
            a.delay*=1.50-.84*drive;
            if(r.gripping())a.delay*=1-.55*a.gripLoad;
            m.needs[Curiosity]=std::max(0.f,m.needs[Curiosity]-.13f);
            lives.remember(i,describe(a.aim),i,.028f);
            if(r.bound&&horizontal(r.foot.kind)){
                if(a.aim==Aim::Rest){
                    pet.motion.perform(Action::Rest);
                    m.needs[Quiet]*=.76f;m.needs[Energy]=std::min(1.f,m.needs[Energy]+.023f);
                    a.delay+=3.5;
                }
                if(pass.phase==Passage::None&&w.both&&!(w.reserved&(1u<<(1-i)))&&
                   std::abs(w[1-i].pos.y()-pos.y())<.6*pos.height()&&w.distance()<=1.6*w.gap()){
                    ++a.met;lives.alter(Closeness,.018f);
                    lives.remember(i,"在窗边会合",1-i,.072f);
                    lives.remember(1-i,"等到同伴",i,.038f);
                    m.needs[Social]*=.62f;lives.m[1-i].needs[Social]*=.72f;
                    if(!pet.wantsSleep())pet.motion.perform(Action::Happy);
                    a.delay+=1.6;
                }
            }
        }
        if(!paused&&!r.flight()&&!pos.dragging()){
            int index=r.support(pos,graph);
            if(index>=0&&index<int(graph.surfaces.size())){
                Point at=r.bound?r.foot.point:Point{double(pos.x()),graph.surfaces[index].a.y};
                a.sense(dt,r,graph,index,at,r.ability(pos,o,m.needs[Energy]));
            }
        }else {a.surveyed=false;a.notice=0;}
        // Watching is contingent on a shared *live* window, with opposite
        // normals. Neither pet is moved or frozen to stage the encounter.
        const bool witness=!i&&w.both&&!w.reserved&&!paused&&p.bound&&z.bound&&
            !p.routing()&&!p.flight()&&!z.flight()&&!z.routing()&&p.foot.owner&&
            p.foot.owner==z.foot.owner&&p.foot.generation==z.foot.generation&&
            p.foot.kind==Kind::Shelf&&z.foot.kind==Kind::Under&&
            std::abs(p.x-z.x)<4.4*p.h&&m.node.id<0&&p.age<12;
        if(witness){
            r.watch=.45;r.peerX=z.x;a.delay=std::max(a.delay,.45);a.aim=Aim::KeepWatch;
            if(!a.waiting){
                m.reason=r.reason=describe(a.aim);lives.remember(i,m.reason,1,.037f);
                lives.m[1].needs[Social]*=.94f;
            }
        }
        a.waiting=witness;
        // A brief, staggered look across an exposed junction. Both contacts
        // must still belong to the same live host. No pursuit, no warping.
        auto& other=(*this)[1-i];
        auto& q=r.inquiry;
        const bool nearby=expressive&&w.both&&!w.reserved&&r.bound&&other.bound&&
            !r.flight()&&!other.flight()&&!r.routing()&&!other.routing()&&r.foot.host&&
            r.foot.host==other.foot.host&&r.foot.owner!=other.foot.owner&&
            !w[1-i].wantsSleep()&&lives.m[1-i].node.id<0&&
            std::hypot(r.x-other.x,r.y-other.y)<2.65*(r.h+other.h);
        if(pass.phase!=Passage::None){
            a.delay=std::max(a.delay,.45);
        }else if(nearby){
            q.friendAt={other.x,other.y};
            if(!i&&q.rest<=0&&other.inquiry.rest<=0&&q.t<=0&&other.inquiry.t<=0&&
               q.peek<=0&&other.inquiry.peek<=0&&
               std::min(r.age,other.age)>.35&&std::min(r.age,other.age)<4&&lives.activity<.5f){
                // zy spots the plum first. Include a moment for the plum to
                // look back before choosing the next route.
                q.glance=1.48;other.inquiry.glance=1.25;
                q.rest=other.inquiry.rest=16;
                for(int k:{0,1}){
                    agent[k].delay=std::max(agent[k].delay,1.56);
                    lives.remember(k,"隔着面板打招呼",1-k,.035f);
                }
            }
        }else if(q.glance>0)q.lookAway();
        // Wait to see whether the scout finds a foothold before crowding
        // the jump. Never wait indefinitely for a pet trying to get home.
        if(expressive&&other.inquiry.crossed&&other.foot.host&&other.foot.host==r.foot.host&&
           !other.freefall&&other.age<4&&r.age<9&&other.goal.point.y<r.foot.point.y-.5*r.h)
            a.delay=std::max(a.delay,.35);
        if(r.inquiry.t>0||r.inquiry.peek>0||r.inquiry.ack>0||r.inquiry.courtesy>0||r.perch>0)
            a.delay=std::max(a.delay,dt+.13);
        if(!r.bound)a.away=0;else a.away+=dt;
        a.delay=std::max(0.,a.delay-dt);
        if(paused||a.delay>0||r.routing()||r.reroute||r.freefall||r.retry>0||r.hold>0||
           w.busy||lives.link.active()||w.f.scene!=Friendship::Free||w.f.queued||m.node.id>=0||
           pos.dragging()||!pos.grounded()||pet.bounce.spinning()||pet.motion.action()!=Action::Idle||
           (!r.bound&&pos.moving()))continue;
        if(!r.bound&&(m.needs[Energy]<.22f||m.deferred>=0||lives.activity>.81f))continue;
        choose(i,lives,w,s,graph,o);
    }
    relay(dt,lives,w,s,graph,o,w.enabled&&!quiet);
}
void Exploration::relay(double dt,life::Life& lives,life::Context w,const Snapshot& s,
                        const Graph& graph,const Options& o,bool active){
    using namespace life;
    pass.cooldown=std::max(0.,pass.cooldown-dt);
    const bool offering=pass.phase==Passage::None;
    auto asking=[](const Ride& scout){
        const auto& q=scout.inquiry;
        return q.crossed&&q.t>=.76&&q.t<=1.13&&q.fade>=.99;
    };
    const int li=offering?(asking(z)&&(!asking(p)||z.y<p.y)?1:0):pass.leader;
    const int gi=1-li;
    auto& scout=(*this)[li];auto& follower=(*this)[gi];
    auto& lead=scout.inquiry;auto& guest=follower.inquiry;
    if(offering&&(!lead.crossed||lead.t<.76||lead.t>1.13||lead.fade<.99))return;
    const bool ready=active&&o.enabled&&o.autonomous&&w.both&&w.green&&!w.reserved&&
        !w.focus&&!w.busy&&w.f.scene==Friendship::Free&&!lives.link.active()&&
        !w[li].wantsSleep()&&!w[gi].wantsSleep()&&!w[li].pos.dragging()&&!w[gi].pos.dragging()&&
        lives.m[0].node.id<0&&lives.m[1].node.id<0&&lives.activity<.68f&&
        scout.bound&&follower.bound&&!scout.flight()&&!scout.routing()&&!scout.reroute&&!follower.freefall&&
        lead.courtesy<=0&&guest.courtesy<=0&&guest.peek<=0&&scout.foot.host&&scout.foot.kind==Kind::Shelf&&
        scout.surface>=0&&scout.surface<int(graph.surfaces.size());
    if(offering){
        lead.crossed=false;
        if(!ready||pass.cooldown>0||follower.foot.host!=scout.foot.host||
           (follower.foot.kind!=Kind::Shelf&&!vertical(follower.foot.kind))||
           follower.foot.owner==scout.foot.owner||follower.routing()||follower.reroute||follower.slide>0||follower.hold>0||
           follower.foot.point.y-scout.foot.point.y<.53*follower.h||std::hypot(follower.x-scout.x,follower.y-scout.y)>3.3*(scout.h+follower.h)||
           std::max(agent[li].away,agent[gi].away)>25||lead.concern>0||guest.concern>0||
           w[gi].motion.action()!=Action::Idle)return;
        pass.leader=li;pass.phase=Passage::Call;pass.age=0;pass.host=scout.foot.host;
        pass.source=follower.foot.generation;pass.destination=scout.foot.generation;
        pass.cooldown=38;++pass.calls;
        lead.glance=1.25;guest.glance=1.43;
        if(li){follower.probe=.98;follower.probeSide=scout.x>=follower.x?1:-1;}
        lead.rest=guest.rest=18;lead.signalling=.69;guest.pending=false;
        scout.reason=li?"轻拍两下 · 等你跟上":"绿球试稳 · 回头招呼 zy";
        follower.reason=li?"绿球探一下 · 估量距离":"看看小李子找到的路";
        lives.say(li,scout.reason);
    }
    pass.age+=dt;
    auto finish=[&](int result){
        pass.phase=Passage::None;
        if(!result){
            lead.signalling=0;++pass.broken;lead.lookAway();guest.lookAway();
            if(ready)lives.remember(gi,"新路又变了",li,-.01f,"暂缓靠近");
            return;
        }
        const bool met=result>0;
        if(met){
            ++pass.joined;++agent[gi].met;
            lives.alter(Closeness,.012f);
            scout.reason=li?"找到了路 · 小李子跟上来了":"绿球领路 · 等到 zy";follower.reason=li?"跟上 zy":"沿着绿球找到同伴";
        }else{
            ++pass.declined;
            pass.cooldown=std::max(pass.cooldown,78.);
            scout.reason="留在窗沿 · 等一等";follower.reason="这次先不过去";
        }
        for(int i:{0,1}){
            auto& r=(*this)[i];
            r.inquiry.ack=i==gi?1.04:1.21;r.inquiry.answer=result;
            r.inquiry.pending=false;r.inquiry.lookAway();
            // A considered refusal lasts past the answering gesture. Recheck
            // the route in this pet's own time, not on the scout's next step.
            const auto& mind=lives.m[i];
            const double rethink=met?1.65:3.42+1.1*mind.traits[Patience]+.85*(1.-mind.initiative(lives.activity));
            agent[i].delay=std::max(agent[i].delay,rethink);
            lives.remember(i,r.reason,1-i,met?.06f:.012f,met?"会合":"隔空回应");
            if(met)lives.m[i].needs[Social]*=.68f;
        }
    };
    // Never bind a conversation to an index in a graph that can be rebuilt
    // between frames. Loss of either pin, pointer priority, or a new route
    // ends the invitation. Existing ballistic motion remains uninterrupted.
    if(!ready||scout.foot.host!=pass.host||scout.foot.generation!=pass.destination||
       pass.age>6.5){finish(0);return;}
    lead.friendAt={follower.x,follower.y};guest.friendAt={scout.x,scout.y};
    lead.glance=std::max(lead.glance,.31);
    if(pass.phase==Passage::Below){
        if(follower.foot.generation!=pass.source||follower.goal.generation!=pass.source||follower.escaping)finish(0);
        else if(!follower.routing()&&!follower.reroute)finish(-1);
        return;
    }
    if(pass.phase==Passage::Following){
        if(follower.routing()||follower.reroute){
            if(follower.goal.generation!=pass.destination||follower.escaping)finish(0);
            return;
        }
        const double d=std::hypot(follower.x-scout.x,follower.y-scout.y)/(scout.h+follower.h);
        finish(follower.foot.generation==pass.destination&&scout.surface==follower.surface&&d>.50&&d<.99?1:0);
        return;
    }
    if(follower.foot.generation!=pass.source||follower.routing()||follower.reroute||follower.surface<0||
       follower.surface>=int(graph.surfaces.size())){finish(0);return;}
    if(pass.age<.68)return;
    // The guest decides using its own energy, interests and trust. Each checks
    // its own jumping ability and return path independently of the scout.
    const auto& mind=lives.m[gi];
    const auto& needs=mind.needs;
    const double willing=.47*needs[Curiosity]+.38*needs[Social]+.21*lives.bond[Closeness]-
        .30*lives.bond[Friction]-.30*needs[Quiet]-.23*lives.activity;
    if(needs[Energy]<.30f||willing<.23){finish(-1);return;}
    const auto& edge=graph.surfaces[scout.surface];
    const double side=follower.x<scout.x?-1:1;
    const Point target{scout.x+side*.68*(scout.h+follower.h),edge.a.y};
    follower.tempo=std::clamp(.65+.36*mind.initiative(lives.activity)-.14*agent[gi].gripLoad,.58,1.);
    const auto ability=follower.ability(w[gi].pos,o,needs[Energy]);
    auto safe=[&](const Route& route){
        if(route.steps.empty()||route.cost>4.55)return false;
        for(const auto& step:route.steps){
            const auto& part=graph.surfaces[step.to];
            if(part.host!=pass.host||(o.avoidFullscreen&&s.displays[part.display].fullscreen))return false;
        }
        return clearLane(graph,route,lanes(graph,scout,w[li].pos),follower.h,scout.h);
    };
    Route visit;
    if(target.x>=edge.a.x+.70*follower.h&&target.x<=edge.b.x-.70*follower.h)
        visit=graph.plan(follower.surface,follower.foot.point,scout.surface,target,ability);
    if(!safe(visit)||
       !safe(graph.plan(scout.surface,target,follower.surface,follower.foot.point,ability))){
        // The invitation is still worth answering. If the higher ledge
        // cannot be reached safely, take a few real steps along the lower
        // one to wave up at the scout. Don't cross a gap or squeeze a rim.
        const auto& lower=graph.surfaces[follower.surface];
        if(lower.kind==Kind::Shelf&&lower.length()>1.64*follower.h){
            const double near=std::clamp(scout.x+side*.57*follower.h,lower.a.x+.80*follower.h,lower.b.x-.80*follower.h);
            Point lookout{follower.x+std::clamp(near-follower.x,-1.36*follower.h,1.36*follower.h),lower.a.y};
            if((follower.x-lookout.x)*side>.62*follower.h&&
               safe(graph.plan(follower.surface,follower.foot.point,follower.surface,lookout,ability))&&
               follower.route(w[gi].pos,s,graph,follower.surface,lookout,o,needs[Energy])){
                pass.phase=Passage::Below;
                guest.cooldown=std::max(guest.cooldown,4.);
                follower.reason=li?"走近一点 · 绿球挥手":"走近一点 · 在下方向你挥手";
                agent[gi].aim=Aim::Look;
                ++agent[gi].trips;
                return;
            }
        }
        finish(-1);return;
    }
    if(!follower.follow(w[gi].pos,s,graph,std::move(visit),ability)){finish(0);return;}
    pass.phase=Passage::Following;
    ++agent[gi].trips;agent[gi].aim=Aim::Follow;agent[gi].notice=0;
    guest.pending=false;guest.cooldown=std::max(guest.cooldown,5.);
    follower.reason="从这边过去 · 留好退路";
    lives.lastProgress=lives.now;
}
void Exploration::retrieve(life::Life& lives,life::Context w,const Snapshot& s,const Graph& graph,
                           const Options& o,int target,double x,unsigned available){
    if(!o.enabled||!o.autonomous||w.focus||!w.enabled||target<0||target>=int(graph.surfaces.size()))return;
    const auto& ledge=graph.surfaces[target];
    if(!horizontal(ledge.kind)||ledge.retiring||s.displays[ledge.display].fullscreen)return;
    const int first=w.p.pos.x()<w.z.pos.x()?0:1;
    for(int i:{first,1-first}){
        auto& rider=(*this)[i];auto& actor=w[i];
        if(!(available&(1u<<i))||w.reserved&(1u<<i)||actor.wantsSleep()||actor.pos.dragging()||
           rider.gripping()||rider.flight()||rider.routing()||lives.m[i].needs[life::Energy]<.19f)continue;
        const int from=rider.support(actor.pos,graph);
        const double h=actor.pos.height();
        if(from<0||ledge.length()<1.21*h||graph.surfaces[from].display!=ledge.display)continue;
        const auto ability=rider.ability(actor.pos,o,lives.m[i].needs[life::Energy]);
        const Point start=rider.bound?rider.foot.point:Point{double(actor.pos.x()),graph.surfaces[from].a.y};
        Point seat{std::clamp(x+(first==i?-.61:.61)*h,ledge.a.x+.57*h,ledge.b.x-.57*h),ledge.a.y};
        auto plan=graph.plan(from,start,target,seat,ability);
        const auto busy=lanes(graph,(*this)[1-i],w[1-i].pos);
        if(plan.steps.empty()||plan.cost>3.6||!clearLane(graph,plan,busy,h,w[1-i].pos.height()))continue;
        if(rider.follow(actor.pos,s,graph,std::move(plan),ability)){
            rider.reason="去下面捡掉落的小玩具";
            ++agent[i].trips;agent[i].aim=Aim::Follow;agent[i].delay=3;
            lives.remember(i,rider.reason,1-i,.025f);
        }
    }
}
void Exploration::choose(int i,life::Life& lives,life::Context w,const Snapshot& s,const Graph& graph,const Options& o){
    using namespace life;
    auto& a=agent[i];auto& m=lives.m[i];auto& pos=w[i].pos;
    auto& r=(*this)[i];auto& other=(*this)[1-i];
    const auto& v=m.needs;
    const int current=r.support(pos,graph);
    a.delay=r.bound?2.:5.+m.draw()*4;
    if(current<0||current>=int(graph.surfaces.size()))return;
    const auto& here=graph.surfaces[current];
    const double h=pos.height();
    const double drive=m.initiative(lives.activity);
    // Commit a comfortable cadence before planning. The gravity, launch
    // envelope and existing user settings remain physical limits.
    r.tempo=std::clamp(.65+.36*drive+.06*(a.notice>0)-.14*a.gripLoad,.58,1.);
    const auto ability=r.ability(pos,o,v[Energy]);
    const Point start=r.bound?r.foot.point:Point{double(pos.x()),here.a.y};
    const bool together=w.both&&!(w.reserved&(1u<<(1-i)));
    int companion=together?other.support(w[1-i].pos,graph):-1;
    const auto busy=together?lanes(graph,other,w[1-i].pos):std::vector<Lane>{};
    const bool following=together&&other.routing()&&!other.freefall;
    if(following)companion=other.path.back().to;
    const double nearX=following?other.goal.point.x:w[1-i].pos.x();
    const double urge=.63*v[Curiosity]+.27*m.traits[Interest]+.26*v[Energy]-.21*lives.activity;
    const double social=.75*v[Social]+.32*m.traits[Affection]+.23*lives.bond[Closeness]-
                         .28*lives.bond[Friction]-.24*m.recall("邀请被拒",lives.now);
    const double fatigue=std::max(0.,a.away-12.-12.*drive)/(14.+14.*drive);
    const double returnPull=fatigue+.97*(1.-drive)+.46*v[Quiet]+.73*a.gripLoad+
        .39*(together&&companion>=0&&companion<int(graph.surfaces.size())&&
             graph.surfaces[companion].kind==Kind::Floor)*v[Social];
    const bool home=r.bound&&returnPull>2.35+.62*drive+.32*(a.notice>0);
    // Decline the outing entirely. A tired pet can stay put even if the
    // other has just moved, then reconsider once its own needs change.
    if(!home&&!r.gripping()&&drive<.34&&a.notice<=0&&
       m.draw()<(.34-drive)*2.75){
        a.aim=Aim::Rest;a.delay=2.+3.8*m.traits[Patience];
        m.reason=r.reason=describe(a.aim);r.look=.55;
        m.needs[Energy]=std::min(1.f,m.needs[Energy]+.018f);
        m.needs[Quiet]*=.94f;
        return;
    }
    struct Option {int index;Point point;Aim aim;double score;};
    std::vector<Option> choices;
    const double personal=std::max(1.22*h,1.08*w.gap());
    for(int j=0;j<int(graph.surfaces.size());++j){
        const auto& edge=graph.surfaces[j];
        if(edge.retiring)continue;
        const bool wall=vertical(edge.kind)&&edge.hwnd;
        if(!horizontal(edge.kind)&&!(i&&(wall||edge.kind==Kind::Under)))continue;
        const bool slim=!i&&edge.interior!=Interior::None&&edge.kind==Kind::Shelf;
        if(edge.length()<(slim?1.08:1.25)*h||!valid(edge.kind,o))continue;
        if(o.avoidFullscreen&&s.displays[edge.display].fullscreen)continue;
        const bool floor=edge.kind==Kind::Floor,same=j==current,peer=j==companion;
        const bool inside=edge.interior!=Interior::None;
        const bool card=edge.interior==Interior::Card;
        // Don't send a companion wandering through a busy application.
        // Supported pets can still move out, retreat or fall normally.
        if(inside&&lives.activity>.65f)continue;
        if(home&&!floor)continue;
        if(floor&&same)continue;
        const auto b=s.displays[edge.display].work;
        if(edge.kind==Kind::Shelf&&edge.a.y-b.top<h*1.08)continue;
        bool fresh=edge.hwnd!=0&&!same;
        double recent=0;
        for(const auto& seen:a.seen)if(seen.window==edge.hwnd&&seen.generation==edge.generation){
            fresh=false;recent=std::max(recent,std::exp((seen.at-lives.now)/29.));
        }
        if(wall){
            if(home||v[Energy]<.24f||a.gripLoad>.78||fatigue>.85+.35*drive)continue;
            if(same){
                // A manual grip can turn into one exploratory climb.
                // Leave the return and the opt-out timer in the motor.
                if(!inside||a.aim==Aim::Patrol||edge.length()<3.1*h)continue;
                const double low=edge.a.y+.73*h,high=edge.b.y-.73*h;
                const double bias=high-start.y>start.y-low?1.:-1.;
                const double dest=std::clamp(start.y+bias*(1.9+.9*m.draw())*h,low,high);
                if(std::abs(dest-start.y)>1.04*h)
                    choices.push_back({j,{edge.a.x,dest},Aim::Patrol,.42+.59*urge});
                continue;
            }
            double y=edge.a.y+.56*h+(.25+.45*m.draw())*(edge.length()-1.12*h);
            if(inside)y=std::clamp(start.y+std::clamp(y-start.y,-4.8*h,4.8*h),
                                   edge.a.y+.56*h,edge.b.y-.56*h);
            const double cost=std::hypot(edge.a.x-start.x,y-start.y)/h;
            const double novelty=inside?.46*v[Curiosity]-.70*recent-.66*lives.activity:0;
            const auto aim=card?Aim::ClimbCard:inside?Aim::ClingSeam:Aim::Side;
            // A card offers a real corner. Let zy investigate its flank
            // even after the top of that same card is no longer novel.
            const double climb=card&&here.hwnd==edge.hwnd&&here.kind==Kind::Shelf?.72*v[Play]:0;
            const bool corner=a.notice>0&&edge.generation==a.opportunity&&edge.kind==a.targetKind&&
                              a.connection==Move::Corner;
            choices.push_back({j,{edge.a.x,y},corner?Aim::Crossing:aim,
                               urge+.28*v[Play]+.21*m.draw()-.021*cost+novelty+climb+(corner?1.32*urge+.25:0)});
            continue;
        }
        const double inset=card&&edge.kind==Kind::Shelf&&edge.length()>=1.66*h?.82:slim?.52:.59;
        double lo=edge.a.x+inset*h,hi=edge.b.x-inset*h;
        double x=lo+(hi-lo)*(.30+.4*m.draw());
        if(floor)x=std::clamp(start.x+(m.draw()-.5)*5*h,lo,hi);
        Aim aim=Aim::Leap;
        double value=urge+.29*v[Play]-.78*recent;
        if(floor){aim=Aim::Home;value=home?5:.10+.89*returnPull;}
        else if(edge.kind==Kind::Under){aim=Aim::Hang;value+=.08*m.traits[Mischief]-.16;}
        else if(fresh){aim=Aim::New;value+=.4;}
        else if(same){
            aim=Aim::Patrol;
            x=start.x<(lo+hi)/2?hi:lo;
            value=.47+.49*urge-.11*recent;
        }else if(edge.a.y<here.a.y-h){aim=Aim::Higher;value+=.34*v[Energy];}
        if(inside){
            // A full-width status strip is often thirty body lengths
            // across. Visit a local section rather than crawling from
            // one end of the monitor to the other on each decision.
            if(edge.kind==Kind::Shelf&&hi-lo>6*h){
                if(same)x=std::clamp(start.x+std::clamp(x-start.x,-5.4*h,5.4*h),lo,hi);
                else x=std::clamp(start.x+std::clamp(x-start.x,-1.8*h,1.8*h),lo,hi);
            }
            if(fresh&&edge.kind==Kind::Shelf){
                aim=card?Aim::VisitCard:edge.interior==Interior::Popup?Aim::VisitPopup:i?Aim::Balance:Aim::FeelRail;
                if(card||edge.interior==Interior::Popup)value+=.23*v[Play];
            }
            value+=(fresh?.31*v[Curiosity]:-.09)-.80*lives.activity;
            if(fresh&&std::find(a.reachable.begin(),a.reachable.end(),edge.generation)!=a.reachable.end())
                value+=.27*urge;
        }
        if(!same&&!floor&&edge.kind==Kind::Shelf&&v[Quiet]>.66f&&!peer){
            aim=Aim::Rest;value+=v[Quiet]*.37;
        }
        if(edge.display!=here.display){aim=Aim::Neighbour;value=urge+.36;}
        // Reserve the gap only while the companion has a committed
        // opposite crossing. A cancellation automatically frees the lane.
        if(following&&other.goal.owner==here.hwnd&&other.goal.generation==here.generation&&
           other.foot.owner==edge.hwnd&&other.foot.generation==edge.generation&&!same&&
           here.kind==Kind::Shelf&&edge.kind==Kind::Shelf)continue;
        const bool bridge=!home&&!same&&a.notice>0&&edge.kind==Kind::Shelf&&a.targetKind==edge.kind&&edge.generation==a.opportunity;
        if(bridge)x=std::clamp(start.x,lo,hi);
        if(peer&&horizontal(edge.kind)){
            double side=nearX<start.x?1:-1;
            if(nearX+side*personal<lo||nearX+side*personal>hi)side=-side;
            if(!home&&social+.18*following>.66+.21*(1-drive)&&(!same||std::abs(start.x-nearX)>2*personal)){
                x=std::clamp(nearX+side*personal,lo,hi);
                aim=following?Aim::Follow:Aim::Visit;
                value=.38+social+.26*following;
            }
            // If the companion blocks the approach, do not walk through
            // them to get to a mathematically valid empty seat beyond.
            if(bridge&&std::abs(x-nearX)<personal)x=std::clamp(start.x,lo,hi);
            if(std::abs(x-nearX)<personal*.88|| ((same||bridge)&&(x-nearX)*(start.x-nearX)<0))continue;
        }
        if(bridge){
            aim=Aim::Crossing;
            value+=1.32*urge+.25;
        }
        if(same&&std::abs(x-start.x)<.77*h)continue;
        const double distance=std::hypot(x-start.x,edge.a.y-start.y);
        choices.push_back({j,{x,edge.a.y},aim,value+.38*m.draw()-.012*distance/h});
    }
    std::sort(choices.begin(),choices.end(),[](auto a,auto b){return a.score>b.score;});
    Option best{-1,{},Aim::Look,r.bound?-10:.45};
    Route chosen;
    // A closed side door has a ground approach. A floating portal
    // can have several true approach ledges, or none at all.
    std::vector<std::pair<int,Point>> approaches;
    const auto& door=doorway[i];
    if(door.direction)for(int j=0;j<int(graph.surfaces.size());++j){
        const auto& edge=graph.surfaces[j];
        if(o.avoidFullscreen&&s.displays[edge.display].fullscreen)continue;
        if(auto contact=door.contact(ability,edge.a.x,edge.b.x,edge.a.y,edge.kind))
            approaches.push_back({j,*contact});
    }
    // Retry a new slice of the live ranked set. Only cache refusals, never
    // route steps or graph indices. A moved or recreated edge can re-enter.
    if(a.startingAt!=here.generation||a.startDisplay!=here.display||home)
        a.rejected.clear();
    a.startingAt=here.generation;a.startDisplay=here.display;a.checked=0;
    auto tried=[&](const Option& c){
        const auto& e=graph.surfaces[c.index];
        return std::any_of(a.rejected.begin(),a.rejected.end(),[&](const Explorer::Surveyed& t){
            return e.hwnd==t.owner&&e.generation==t.generation&&e.kind==t.kind&&
                e.a.x==t.a.x&&e.a.y==t.a.y&&e.b.x==t.b.x&&e.b.y==t.b.y;
        });
    };
    if(std::all_of(choices.begin(),choices.end(),tried))a.rejected.clear();
    bool more=false;
    for(auto c:choices){
        if(c.score<best.score)break;
        if(tried(c))continue;
        if(a.checked>=6){more=true;break;}
        const auto& target=graph.surfaces[c.index];
        a.rejected.push_back({target.hwnd,target.generation,target.kind,target.a,target.b});
        ++a.checked;
        auto plan=graph.plan(current,start,c.index,c.point,ability);
        if(plan.steps.empty()||!clearLane(graph,plan,busy,h,w[1-i].pos.height()))continue;
        // A soft preference for a way down. Do not commit to an
        // inaccessible cul-de-sac with a tired pet and no visible exit.
        const auto& land=graph.surfaces[c.index];
        if(c.index!=current&&land.kind!=Kind::Floor){
            int ground=-1;
            for(int n=0;n<int(graph.surfaces.size());++n)
                if(graph.surfaces[n].kind==Kind::Floor&&graph.surfaces[n].display==land.display){ground=n;break;}
            if(ground<0)continue;
            // Bound search effort even if a dozen small windows happen
            // to surround the same floating door. Actual entry rechecks
            // every opening and every support generation in Transit.
            Route back;
            for(size_t k=0;k<std::min<size_t>(2,approaches.size());++k){
                const auto& [to,at]=approaches[k];
                // A docked doorway is on the same continuous floor.
                // Check the nearest way down once, then add the walk.
                const bool shared=door.docked&&to==ground;
                const Point exit=shared?Point{c.point.x,at.y}:at;
                auto route=graph.plan(c.index,c.point,to,exit,ability);
                if(shared&&!route.steps.empty())route.cost+=std::abs(at.x-exit.x)/ability.speed;
                if(!route.steps.empty()&&(back.steps.empty()||route.cost<back.cost))back=std::move(route);
            }
            if(back.steps.empty()){
                if(!approaches.empty())c.score-=.23+.34*(1-v[Energy]);
                back=graph.plan(c.index,c.point,ground,{c.point.x,graph.surfaces[ground].a.y},ability);
            }
            if(back.steps.empty()){
                if(land.interior!=Interior::None||v[Energy]<.42f)continue;
                c.score-=.72;
            }
            else c.score-=.014*back.cost;
        }
        if(land.display!=here.display&&graph.stacked(here.display,land.display)){
            // Verify a real way back, including changes of size and gravity
            // on the lower monitor. A way to its own floor alone is not enough.
            auto back=ability;
            const double k=graph.scale(here.display,land.display);
            back.height*=k;back.speed*=k;back.climb*=k;back.gravity*=k;back.jump*=k;
            if(graph.plan(c.index,c.point,current,start,back).steps.empty())continue;
        }
        c.score-=plan.cost*(.020+.045*(1-drive));
        for(const auto& step:plan.steps){
            if(step.move==Move::Climb)c.score-=.21*a.gripLoad;
            if(step.move==Move::Jump)c.score+=.16*drive-.10*(1-v[Energy]);
            if(step.move==Move::Drop&&here.host&&c.aim!=Aim::Home)
                c.score+=.12*(v[Curiosity]+v[Play])-.11*v[Quiet];
        }
        if(c.score>best.score){best=c;chosen=std::move(plan);}
    }
    if(best.index>=0||!more||a.rejected.size()>graph.surfaces.size()+6)a.rejected.clear();
    if(a.notice<=0&&r.bound&&!home&&!r.gripping()&&r.age<9&&(!w.both||companion!=current)&&
       m.draw()<(here.host?.10:.24)){
        a.aim=w.both?Aim::Wait:Aim::Look;m.reason=r.reason=describe(a.aim);
        r.look=1.4;a.delay=2.7;
        return;
    }
    if(best.index>=0&&r.follow(pos,s,graph,std::move(chosen),ability)){
        ++a.trips;a.aim=best.aim;
        if(a.aim==Aim::Crossing){
            a.notice=0;r.probeSide=best.point.x>=start.x?1:-1;
        }
        m.reason=r.reason=describe(best.aim);lives.lastProgress=lives.now;
        lives.log(std::string(i?"zy · ":"Prune · ")+m.reason);
        lives.remember(i,"探索桌面",i,0,m.reason,.6f);
        ++lives.stats.selected[life::Explore];m.frequency[life::Explore]+=.4f;
    }else{
        ++a.misses;r.reason="暂无安全落脚点";
        if(more&&!home&&!r.gripping()&&!choices.empty()){
            a.delay=1.16;
            r.probe=1.02;r.probeSide=choices.front().point.x>=start.x?1:-1;
        }
        if(r.gripping()){
            if(!r.letGo)r.letGo=.46;
            a.delay=std::max(a.delay,.55);
        }else if(r.bound&&(home||a.gripLoad>.8))r.release("没有安全返程 · 自然落下");
    }
}
}
