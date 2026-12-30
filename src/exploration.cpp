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
bool clearLane(const Graph& graph,const Route& proposed,const std::vector<Lane>& busy,double gap){
    for(const auto& s:proposed.steps)for(const auto& other:busy){
        if(other.surface!=s.from&&other.surface!=s.to)continue;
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
                                   "静处歇脚","跟随同伴","探头看看","回到任务栏","倒挂探险","新路连通","照看倒挂的同伴","沿侧面探路"};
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
    if(first){opportunity=0;notice=0;}
    std::vector<std::uint64_t> next;
    double nearest=1e10;
    for(const auto& step:graph.exits(support,here,ability)){
        const auto& dest=graph.surfaces[step.to];
        next.push_back(dest.generation);
        if(first||cooldown>0||step.move!=Move::Jump||
           std::find(reachable.begin(),reachable.end(),dest.generation)!=reachable.end())continue;
        double distance=std::abs(step.end.x-here.x)+.5*std::abs(step.end.y-here.y);
        if(distance<nearest){nearest=distance;opportunity=dest.generation;}
    }
    if(nearest<1e10){
        notice=4.2;cooldown=8;++discoveries;
        delay=std::min(delay,.55);
    }
    if(std::find(next.begin(),next.end(),opportunity)==next.end())notice=0;
    reachable.swap(next);
}

void Exploration::reset(life::Context w){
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
        if(r.bound&&r.gripping()&&!r.routing()&&!r.reroute&&(paused||r.age>7))r.release("松开触手");
        r.tick(dt,pos,s,graph,o);
        if(!std::isfinite(r.x)||!std::isfinite(r.y)||(r.freefall&&r.airTime>6)){
            r.cancel(pos);pos.center();r.reason="支撑异常 · 回到工作区";
        }
        if(r.arrived){
            r.arrived=false;
            if(r.foot.owner){
                a.seen.push_back({r.foot.owner,r.foot.generation,lives.now});
                if(a.seen.size()>12)a.seen.pop_front();
            }
            a.delay=r.bound&&r.foot.kind!=Kind::Floor?(r.gripping()?1.0:2.6+3.2*m.draw()):13+14*m.draw();
            m.needs[Curiosity]=std::max(0.f,m.needs[Curiosity]-.13f);
            lives.remember(i,describe(a.aim),i,.028f);
            if(r.bound&&horizontal(r.foot.kind)){
                if(a.aim==Aim::Rest){
                    pet.motion.perform(Action::Rest);
                    m.needs[Quiet]*=.76f;m.needs[Energy]=std::min(1.f,m.needs[Energy]+.023f);
                    a.delay+=3.5;
                }
                if(w.both&&!(w.reserved&(1u<<(1-i)))&&std::abs(w[1-i].pos.y()-pos.y())<.6*pos.height()&&w.distance()<=1.6*w.gap()){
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
        if(!r.bound)a.away=0;else a.away+=dt;
        a.delay=std::max(0.,a.delay-dt);
        if(r.bound&&!paused&&a.away>60&&r.foot.kind==Kind::Shelf&&!r.freefall&&!r.flight()&&!r.routing()&&!w.busy){
            r.release("停留过久 · 返回工作区");a.delay=12;continue;
        }
        if(paused||a.delay>0||r.routing()||r.reroute||r.freefall||r.retry>0||r.hold>0||
           w.busy||lives.link.active()||w.f.scene!=Friendship::Free||w.f.queued||m.node.id>=0||
           pos.dragging()||!pos.grounded()||pet.bounce.spinning()||pet.motion.action()!=Action::Idle||
           (!r.bound&&pos.moving()))continue;
        if(!r.bound&&(m.needs[Energy]<.22f||m.deferred>=0||lives.activity>.81f))continue;
        choose(i,lives,w,s,graph,o);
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
    const auto ability=r.ability(pos,o,v[Energy]);
    const Point start=r.bound?r.foot.point:Point{double(pos.x()),here.a.y};
    const bool together=w.both&&!(w.reserved&(1u<<(1-i)));
    int companion=together?other.support(w[1-i].pos,graph):-1;
    const auto busy=together?lanes(graph,other,w[1-i].pos):std::vector<Lane>{};
    const double clearance=.53*(h+w[1-i].pos.height());
    const bool following=together&&other.routing()&&!other.freefall;
    if(following)companion=other.path.back().to;
    const double nearX=following?other.goal.point.x:w[1-i].pos.x();
    const double urge=.63*v[Curiosity]+.27*m.traits[Interest]+.26*v[Energy]-.21*lives.activity;
    const double social=.75*v[Social]+.32*m.traits[Affection]+.23*lives.bond[Closeness]-
                         .28*lives.bond[Friction]-.24*m.recall("邀请被拒",lives.now);
    const bool home=r.bound&&(a.away>30+12*m.traits[Interest]||v[Energy]<.18f);
    struct Option {int index;Point point;Aim aim;double score;};
    std::vector<Option> choices;
    const double personal=std::max(1.22*h,1.08*w.gap());
    for(int j=0;j<int(graph.surfaces.size());++j){
        const auto& edge=graph.surfaces[j];
        const bool wall=vertical(edge.kind)&&edge.hwnd;
        if(!horizontal(edge.kind)&&!(i&&(wall||edge.kind==Kind::Under)))continue;
        if(edge.length()<1.25*h||!valid(edge.kind,o))continue;
        if(o.avoidFullscreen&&s.displays[edge.display].fullscreen)continue;
        const bool floor=edge.kind==Kind::Floor,same=j==current,peer=j==companion;
        if(home&&!floor)continue;
        if(floor&&same)continue;
        const auto b=s.displays[edge.display].work;
        if(edge.kind==Kind::Shelf&&edge.a.y-b.top<h*1.08)continue;
        if(wall){
            if(same||home||v[Energy]<.24f||a.away>19)continue;
            const double y=edge.a.y+.56*h+(.25+.45*m.draw())*(edge.length()-1.12*h);
            const double cost=std::hypot(edge.a.x-start.x,y-start.y)/h;
            choices.push_back({j,{edge.a.x,y},Aim::Side,urge+.28*v[Play]+.21*m.draw()-.021*cost});
            continue;
        }
        double lo=edge.a.x+.59*h,hi=edge.b.x-.59*h;
        double x=lo+(hi-lo)*(.30+.4*m.draw());
        if(floor)x=std::clamp(start.x+(m.draw()-.5)*5*h,lo,hi);
        bool fresh=edge.hwnd!=0&&!same;
        double recent=0;
        for(const auto& seen:a.seen)if(seen.window==edge.hwnd&&seen.generation==edge.generation){
            fresh=false;recent=std::max(recent,std::exp((seen.at-lives.now)/29.));
        }
        Aim aim=Aim::Leap;
        double value=urge+.29*v[Play]-.78*recent;
        if(floor){aim=Aim::Home;value=home?5:.14+a.away/26;}
        else if(edge.kind==Kind::Under){aim=Aim::Hang;value+=.08*m.traits[Mischief]-.16;}
        else if(fresh){aim=Aim::New;value+=.4;}
        else if(same){
            aim=Aim::Patrol;
            x=start.x<(lo+hi)/2?hi:lo;
            value=.47+.49*urge-.11*recent;
        }else if(edge.a.y<here.a.y-h){aim=Aim::Higher;value+=.34*v[Energy];}
        if(!same&&!floor&&edge.kind==Kind::Shelf&&v[Quiet]>.66f&&!peer){
            aim=Aim::Rest;value+=v[Quiet]*.37;
        }
        if(edge.display!=here.display){aim=Aim::Neighbour;value=urge+.36;}
        // Reserve the gap only while the companion has a committed
        // opposite crossing. A cancellation automatically frees the lane.
        if(following&&other.goal.owner==here.hwnd&&other.goal.generation==here.generation&&
           other.foot.owner==edge.hwnd&&other.foot.generation==edge.generation&&!same&&
           here.kind==Kind::Shelf&&edge.kind==Kind::Shelf)continue;
        const bool bridge=!home&&!same&&a.notice>0&&edge.kind==Kind::Shelf&&edge.generation==a.opportunity;
        if(bridge)x=std::clamp(start.x,lo,hi);
        if(peer&&horizontal(edge.kind)){
            double side=nearX<start.x?1:-1;
            if(nearX+side*personal<lo||nearX+side*personal>hi)side=-side;
            if(!home&&(social>.63||following)&&(!same||std::abs(start.x-nearX)>2*personal)){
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
    int budget=0;
    for(auto c:choices){
        if(++budget>6||c.score<best.score)break;
        auto plan=graph.plan(current,start,c.index,c.point,ability);
        if(plan.steps.empty()||!clearLane(graph,plan,busy,clearance))continue;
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
                auto route=graph.plan(c.index,c.point,to,at,ability);
                if(!route.steps.empty()&&(back.steps.empty()||route.cost<back.cost))back=std::move(route);
            }
            if(back.steps.empty()){
                if(!approaches.empty())c.score-=.23+.34*(1-v[Energy]);
                back=graph.plan(c.index,c.point,ground,{c.point.x,graph.surfaces[ground].a.y},ability);
            }
            if(back.steps.empty()){if(v[Energy]<.42f)continue;c.score-=.72;}
            else c.score-=.014*back.cost;
        }
        c.score-=plan.cost*(.027+.028*(1-v[Energy]));
        if(c.score>best.score)best=c;
    }
    if(a.notice<=0&&r.bound&&!home&&!r.gripping()&&r.age<9&&(!w.both||companion!=current)&&m.draw()<.24){
        a.aim=w.both?Aim::Wait:Aim::Look;m.reason=r.reason=describe(a.aim);
        r.look=1.4;a.delay=2.7;
        if(w.both)agent[1-i].delay=std::min(agent[1-i].delay,1.6);
        return;
    }
    if(best.index>=0&&r.route(pos,s,graph,best.index,best.point,o,v[Energy])){
        ++a.trips;a.aim=best.aim;
        if(a.aim==Aim::Crossing)a.notice=0;
        m.reason=r.reason=describe(best.aim);lives.lastProgress=lives.now;
        lives.log(std::string(i?"zy · ":"Prune · ")+m.reason);
        lives.remember(i,"探索桌面",i,0,m.reason,.6f);
        ++lives.stats.selected[life::Explore];m.frequency[life::Explore]+=.4f;
    }else{
        ++a.misses;r.reason="暂无安全落脚点";
        if(r.bound&&(home||r.age>12||r.gripping()))r.release("没有安全返程 · 自然落下");
    }
}
}
