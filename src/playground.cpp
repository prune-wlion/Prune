#include "playground.h"
#include <algorithm>
#include <cmath>

namespace prune::terrain {
namespace {
constexpr double pi=3.141592653589793;
double smooth(double t){t=std::clamp(t,0.,1.);return t*t*(3-2*t);}
double distance(Point a,Point b){return std::hypot(a.x-b.x,a.y-b.y);}
Point mix(Point a,Point b,double t){return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t};}
Point clampPoint(const Surface& s,Point p){
    return {std::clamp(p.x,s.a.x,s.b.x),std::clamp(p.y,s.a.y,s.b.y)};
}
Pin pin(const Snapshot& scene,const Surface& s,Point at){
    Pin p{s.hwnd,s.generation,s.kind,at,scene.displays[s.display].work,s.display};
    if(s.hwnd)for(const auto& w:scene.windows)if(w.hwnd==s.hwnd){p.bounds=w.rect;break;}
    return p;
}
int resolve(Pin& p,const Snapshot& scene,const Graph& graph){
    if(p.owner){
        const auto& windows=scene.windows;
        auto w=std::find_if(windows.begin(),windows.end(),[&](const WindowInfo& w){
            return w.hwnd==p.owner&&w.generation==p.generation&&w.eligible;
        });
        if(w==windows.end())return -1;
        const Box b=w->rect;
        p.point.x+=p.kind==Kind::Right?b.right-p.bounds.right:b.left-p.bounds.left;
        p.point.y+=p.kind==Kind::Under?b.bottom-p.bounds.bottom:b.top-p.bounds.top;
        p.bounds=b;
    }
    for(int i=0;i<int(graph.surfaces.size());++i){
        const auto& s=graph.surfaces[i];
        if(s.hwnd!=p.owner||s.generation!=p.generation||s.kind!=p.kind)continue;
        if(!p.owner&&s.display!=p.display)continue;
        if(distance(clampPoint(s,p.point),p.point)<.01){p.display=s.display;return i;}
    }
    return -1;
}
}
int nearest(const Graph& graph,Point p,double limit){
    int found=-1;
    for(int i=0;i<int(graph.surfaces.size());++i){
        const auto& s=graph.surfaces[i];
        const double d=distance(p,clampPoint(s,p));
        if(d<limit){limit=d;found=i;}
    }
    return found;
}
double angle(Kind k){
    if(k==Kind::Under)return pi;
    if(!vertical(k))return 0;
    return k==Kind::Left||k==Kind::ScreenRight?pi*.5:-pi*.5;
}
Point center(Kind k,Point p,double h){
    const double a=angle(k),r=.505*h;
    return {p.x-r*std::sin(a),p.y-r*std::cos(a)};
}
bool valid(Kind k,const Options& o){
    if(horizontal(k))return true;
    if(k==Kind::Under)return o.underside;
    return k==Kind::Left||k==Kind::Right?o.sides:o.screen;
}
bool Ride::flight()const{return freefall||(routing()&&(move()==3||move()==4)&&elapsed>0);}
Ability Ride::ability(const Placement& pos,const Options& o,double energy)const{
    double size=pos.height();
    return {zy,size,(zy?1.87:2.67)*size*o.speed*.01,1.42*size*o.climb*.01,
            (zy?20.:22.)*size*o.gravity*.01,(zy?10.8:16.4)*size*o.jump*.01,
            energy,o.sides,o.underside,o.screen,!zy&&o.enabled};
}
int Ride::support(const Placement& pos,const Graph& graph)const{
    if(bound)return flight()?-1:surface;
    if(!pos.grounded())return -1;
    return nearest(graph,{double(pos.x()),pos.y()+std::ceil(.505*pos.height())},2.1);
}
void Ride::stop(){
    path.clear();cursor=0;elapsed=hold=0;reroute=false;
    escaping=false;
    if(!freefall)vx=vy=0;
}
void Ride::cancel(Placement& p){
    p.unbind();stop();
    bound=arrived=freefall=false;surface=-1;turn=tilt=age=look=rollDistance=carryX=carryY=0;
    grip={};brace=alert=balance=swaySpeed=watch=slide=0;escaping=false;
    reason="任务栏";
}
void Ride::release(const char* why){
    if(!flight()){
        vx+=carryX;vy+=carryY;
    }
    grip={};alert=slide=0;escaping=false;
    reason=why;freefall=true;surface=-1;stop();retry=1.5;airTime=0;
    carryX=carryY=0;
}
void Ride::attach(int index,Point p,const Snapshot& scene,const Graph& graph){
    const auto& s=graph.surfaces[index];
    surface=index;bound=true;freefall=false;alert=0;grip={};
    foot=pin(scene,s,clampPoint(s,p));
    const Point c=center(foot.kind,foot.point,h);
    x=c.x;y=c.y;turn=angle(s.kind);
    vx=vy=0;
}
void Ride::publish(Placement& p){
    p.project(x,y,vx,vy,h,!flight(),routing()||freefall||hold>0||gripping(),
              !zy&&move()==0, float(hit),g);
}
bool Ride::place(Placement& pos,const Snapshot& scene,const Graph& graph,int index,Point pt){
    if(index<0||index>=int(graph.surfaces.size())||pos.dragging())return false;
    auto& s=graph.surfaces[index];
    if(!horizontal(s.kind)&&!zy)return false;
    cancel(pos);pos.freeze();h=pos.heightAt(pt.x,pt.y-1);
    g=h*(zy?20:22);hit=0;
    attach(index,pt,scene,graph);publish(pos);reason="稳定支撑";
    return true;
}
bool Ride::route(Placement& pos,const Snapshot& scene,const Graph& graph,int index,Point pt,const Options& o,double energy){
    const int from=support(pos,graph);
    if(from<0||index<0||index>=int(graph.surfaces.size())||pos.dragging())return false;
    const auto a=ability(pos,o,energy);
    const Point start=bound?foot.point:Point{double(pos.x()),graph.surfaces[from].a.y};
    Route r=graph.plan(from,start,index,pt,a);
    if(r.steps.empty()||!r.reason.empty()){
        reason="路线不可用 · "+r.reason;retry=3.5;++failures;return false;
    }
    if(!bound&&!place(pos,scene,graph,from,start))return false;
    stop();path=std::move(r.steps);
    goal=pin(scene,graph.surfaces[index],path.back().end);
    g=a.gravity;arrived=false;
    if(move()==3||move()==4)hold=move()==3?.15:.29;
    age=0;reason="沿可见边行进";publish(pos);
    return true;
}
void Ride::refresh(Placement& pos,const Snapshot& scene,const Graph& graph,const Options& o,const Graph* previous,double supportDt,bool allowRetreat){
    if(!bound||freefall)return;
    if(!pos.projected()){cancel(pos);return;}
    const Point old=foot.point;
    const int windowWidth=foot.bounds.width();
    const auto oldWidth=previous&&surface>=0&&surface<int(previous->surfaces.size())?
        previous->surfaces[surface].length():foot.bounds.width();
    // Reindex an unchanged route when unrelated windows change Z order.
    // Never restart a corner while the skirt is pivoting around it.
    bool translated=false;
    if(previous&&routing()){
        // Local paths can include several climbs and a pivot. Translate
        // the route only if every remaining contact moved as one unit.
        auto anchor=foot;
        if(foot.owner&&!flight()&&resolve(anchor,scene,graph)<0){
            lost("支撑关闭、遮挡或移出可见区");return;
        }
        const double tx=anchor.point.x-old.x,ty=anchor.point.y-old.y;
        auto shifted=[&](Point p){return Point{p.x+tx,p.y+ty};};
        auto remap=[&](int& index){
            if(index<0||index>=int(previous->surfaces.size()))return false;
            const auto& before=previous->surfaces[index];
            if((tx||ty)&&(before.hwnd!=foot.owner||before.generation!=foot.generation))return false;
            for(int j=0;j<int(graph.surfaces.size());++j){
                const auto& s=graph.surfaces[j];
                if(s.hwnd==before.hwnd&&s.generation==before.generation&&s.kind==before.kind&&
                   s.display==before.display&&distance(s.a,shifted(before.a))<.01&&distance(s.b,shifted(before.b))<.01){
                    index=j;return true;
                }
            }
            return false;
        };
        bool intact=true;
        for(size_t k=cursor;k<path.size();++k){
            auto& step=path[k];
            if(((tx||ty)&&(step.move==Move::Jump||step.move==Move::Drop))||
               !remap(step.from)||!remap(step.to)){intact=false;break;}
            if(step.move!=Move::Jump&&step.move!=Move::Drop)continue;
            // Even if both endpoints remain in place, a third shelf can now
            // intercept the descending leg. Recompute the first contact.
            const auto u=center(graph.surfaces[step.from].kind,step.start,h);
            const auto v=center(graph.surfaces[step.to].kind,step.end,h);
            const double t=step.duration,up=(u.y-v.y)/t+.5*g*t;
            for(const auto& s:graph.surfaces){
                if(!horizontal(s.kind))continue;
                const double disc=up*up+2*g*(s.a.y-.505*h-u.y);
                if(disc<0)continue;
                const double hitAt=(up+std::sqrt(disc))/g;
                if(hitAt<=(k==cursor?elapsed:0.)+1e-5||hitAt>=t-1e-5)continue;
                const double at=u.x+(v.x-u.x)*hitAt/t;
                if(at>=s.a.x&&at<=s.b.x){intact=false;break;}
            }
            if(!intact)break;
        }
        if(intact){
            surface=path[cursor].from;
            if(!tx&&!ty)return;
            for(size_t k=cursor;k<path.size();++k){
                path[k].start=shifted(path[k].start);
                path[k].end=shifted(path[k].end);
            }
            goal=pin(scene,graph.surfaces[path.back().to],path.back().end);
            translated=true;
        }
    }
    if(flight()){
        lost("航线改变 · 按惯性落地");return;
    }
    surface=resolve(foot,scene,graph);
    if(surface<0){lost("支撑关闭、遮挡或移出可见区");return;}
    const double dx=foot.point.x-old.x,dy=foot.point.y-old.y;
    // An interrupted turn or two-grip transfer has no standing pose
    // at the instantaneous body centre. Fall with its current momentum
    // instead of snapping back to the preceding pin.
    if(!translated&&routing()&&elapsed>0&&
       (move()==2||(move()==1&&path[cursor].from!=path[cursor].to))){
        lost("转角改变 · 重新抓取");return;
    }
    const double dt=std::clamp(supportDt>0?supportDt:changeTime,.003,.12);
    if(dx||dy){
        carryX=std::clamp(dx/dt,-9.*h,9.*h);
        carryY=std::clamp(dy/dt,-10.*h,10.*h);
        changeTime=0;
    }
    const Box work=scene.displays[foot.display].work;
    const auto next=center(foot.kind,foot.point,h);
    if(next.y-.5*h<work.top||next.y+.5*h>work.bottom+.5||
       next.x<work.left||next.x>work.right){
        release("可用空间不足");return;
    }
    x+=dx;y+=dy;
    h=pos.heightAt(x,y);
    if(move()!=2){
        auto c=center(foot.kind,foot.point,h);x=c.x;y=c.y;
    }
    // An eroding visible interval is not a rigid translation. Start a
    // real walk before the centre loses support. Do not restart its ease-in
    // on every WM_SIZING, and do not project an already lost foot back in.
    const auto& edge=graph.surfaces[surface];
    if(allowRetreat&&o.autonomous&&edge.kind==Kind::Shelf&&edge.length()<oldWidth-.5&&(foot.bounds.width()<windowWidth||!routing())&&move()!=2){
        const double room=std::min(edge.b.x-x,x-edge.a.x);
        const double erosion=std::clamp((oldWidth-edge.length())/dt,0.,2.*h);
        const double inset=std::min(.47*edge.length(),1.42*h+.53*erosion);
        if(room<.88*h&&edge.length()>.46*h&&!escaping){
            const double target=std::clamp(x,edge.a.x+inset,edge.b.x-inset);
            if(std::abs(target-x)>.09*h&&route(pos,scene,graph,surface,{target,edge.a.y},o)){
                escaping=true;++retreats;reason="窗沿变窄 · 往里挪";return;
            }
        }
    }
    if(!translated&&(routing()||reroute)){
        if(move()==2){
            // Reacquire the old contact before proposing a new corner.
            turn=angle(foot.kind);x=next.x;y=next.y;
        }
        const auto target=resolve(goal,scene,graph);
        // A local stride is measured in the support's coordinates. Preserve
        // its phase only if the remaining segment is still fully traversable.
        if(target==surface&&cursor+1==path.size()&&foot.owner&&
           (move()==int(Move::Walk)||move()==int(Move::Climb))){
            auto& step=path[cursor];
            const Point end{step.end.x+dx,step.end.y+dy};
            if(distance(end,goal.point)<.01){
                step.from=step.to=surface;
                step.start.x+=dx;step.start.y+=dy;step.end=end;
                publish(pos);return;
            }
        }
        stop();
        escaping=false;
        if(target>=0){reroute=true;retry=.13;reason="等待地形稳定";}
        else {++failures;reason="目标消失";retry=2;}
    }
    publish(pos);
}
void Ride::advance(double dt,Placement& pos,const Snapshot& scene,const Graph& graph,const Options& o){
    const auto& step=path[cursor];
    const auto& to=graph.surfaces[step.to];
    const auto& from=graph.surfaces[step.from];
    const auto a=ability(pos,o);
    const auto before=Point{x,y};
    bool done=false;
    if(step.move==Move::Walk||step.move==Move::Climb){
        if(elapsed==0)pace=step.move==Move::Walk?a.speed:a.climb;
        const double speed=pace;
        const double len=distance(step.start,step.end);
        const double ramp=std::min(.17,len/speed),duration=len/speed+ramp;
        const double t=elapsed=std::min(duration,elapsed+dt);
        double moved=len;
        if(t<duration){
            if(t<ramp)moved=.5*speed*t*t/ramp;
            else if(t>duration-ramp)moved=len-.5*speed*(duration-t)*(duration-t)/ramp;
            else moved=speed*(t-.5*ramp);
        }
        const auto moving=mix(step.start,step.end,len>0?moved/len:1.);
        // During a short two-lobe transfer the old pin remains the load
        // bearer until the new grip has closed, never a point in the gap.
        foot.point=step.move==Move::Climb&&step.from!=step.to?step.start:moving;
        // Blend the physical size across a shared seam, keeping feet on
        // the work-area line and changing geometry in small, even steps.
        if(from.kind==Kind::Floor||from.kind==Kind::Shelf){
            const auto& m=scene.displays[from.display].work;
            int desired=pos.heightAt(std::clamp(foot.point.x,double(m.left),double(m.right-1)),foot.point.y-1);
            const auto beforeH=h;
            for(auto& d:scene.displays){
                if(d.work.bottom!=m.bottom||d.work.top>foot.point.y-desired)continue;
                if(d.work.right!=m.left&&d.work.left!=m.right)continue;
                const double border=d.work.right==m.left?m.left:m.right;
                const int other=pos.heightAt(d.work.right==m.left?border-1:border,foot.point.y-1);
                const double blend=.5*(1-smooth(std::abs(foot.point.x-border)/std::max(other,desired)));
                desired=int(std::lround(desired+(other-desired)*blend));
            }
            if(std::abs(beforeH-desired)>=2||len-moved<1)h=desired;
        }
        const Point c=center(from.kind,moving,h);
        x=c.x;y=c.y;vx=(x-before.x)/dt;vy=(y-before.y)/dt;
        if(step.move==Move::Walk)rollDistance+=x-before.x;
        done=t>=duration;
    }
    if(step.move==Move::Corner){
        const double duration=.48/std::sqrt(o.climb*.01);
        const double u=smooth((elapsed+=dt)/duration);
        const double start=angle(from.kind);
        turn=start+std::remainder(angle(to.kind)-start,2*pi)*u;
        if(distance(step.start,step.end)<.1){
            // Pivot around a convex corner. The leading foot lets go while
            // its neighbour remains on the edge until the new grip takes load.
            x=step.start.x-.505*h*std::sin(turn);
            y=step.start.y-.505*h*std::cos(turn);
        }else{
            auto c=mix(center(from.kind,step.start,h),center(to.kind,step.end,h),u);
            x=c.x;y=c.y;
        }
        vx=(x-before.x)/dt;vy=(y-before.y)/dt;
        done=elapsed>=duration;
    }
    if(step.move==Move::Jump||step.move==Move::Drop){
        const Point u=center(from.kind,step.start,h),v=center(to.kind,step.end,h);
        const double duration=std::max(.001,step.duration);
        elapsed=std::min(duration,elapsed+dt);
        const double f=elapsed/duration;
        const auto c=mix(u,v,f);
        x=c.x;y=c.y-.5*g*elapsed*(duration-elapsed);
        vx=(v.x-u.x)/duration;vy=(v.y-u.y)/duration+g*(elapsed-.5*duration);
        turn=angle(from.kind)*(1-smooth(f*2))+angle(to.kind)*smooth(f*2-1);
        done=f>=1;
        if(done){
            hit=std::max(0.,vy/h);++landings;
            hold=.135;
            tilt=std::min(1.,hit/8)*o.bounce*.01;
        }
    }
    if(done){
        if(step.lever)++pushes;
        if(step.move==Move::Climb&&step.from!=step.to&&from.hwnd!=to.hwnd)++transfers;
        ++legs[int(step.move)];++cursor;elapsed=0;
        if(step.move!=Move::Walk||!routing())h=pos.heightAt(step.end.x,step.end.y-1);
        if(from.display!=to.display)g=(zy?20.:22.)*h*o.gravity*.01;
        attach(step.to,step.end,scene,graph);
        if(move()==3||move()==4)hold=move()==3?.15:.29;
        if(!routing()){
            escaping=false;reason="到达 · 观察";arrived=true;look=1.45;hold=.12;age=0;
        }
    }
}
void Ride::tick(double dt,Placement& pos,const Snapshot& scene,const Graph& graph,const Options& o){
    hit=rollDistance=0;
    age+=dt;changeTime+=dt;
    tilt*=std::exp(-dt*9.);
    if(changeTime>.06){carryX*=std::exp(-18*dt);carryY*=std::exp(-18*dt);}
    retry=std::max(0.,retry-dt);look=std::max(0.,look-dt);
    if(!bound)return;
    if(!pos.projected()||pos.dragging()||!o.enabled){cancel(pos);return;}
    // Damped load transfer in support space. Use small substeps for
    // slow desktops so the soft body never accumulates unstable energy.
    const double load=std::clamp(-carryX/(6.*h),-1.,1.);
    for(double left=std::min(dt,.20);left>0;left-=.01){
        const double d=std::min(left,.01);
        swaySpeed+=(205*(load-balance)-22*swaySpeed)*d;
        balance+=swaySpeed*d;
    }
    watch=std::max(0.,watch-dt);
    if(!zy){
        const bool pushing=move()==3&&hold>0&&path[cursor].lever;
        if(pushing){
            const auto& step=path[cursor];
            const auto& sill=graph.surfaces[step.from];
            handAt={std::clamp(step.start.x+(step.end.x>=x?-.37:.37)*h,sill.a.x,sill.b.x),step.start.y};
            brace=std::max(brace,smooth((.15-hold)/.11));
        }else if(!grip.duration)brace=std::max(0.,brace-dt*4.6);
    }
    if(!freefall&&!valid(foot.kind,o))release("攀爬已禁用");
    if(reroute&&retry<=0){
        reroute=false;
        int to=resolve(goal,scene,graph);
        if(to>=0&&route(pos,scene,graph,to,goal.point,o))++replans;
    }
    if(freefall&&scene.displays.empty()){cancel(pos);return;}
    if(slide>0&&!freefall&&zy&&vertical(foot.kind)&&!routing()){
        // Friction bleeds off downward speed as the trailing lobes attach.
        const double dy=.83*h*slide*slide*dt;
        foot.point.y=std::min(graph.surfaces[surface].b.y,foot.point.y+dy);
        y=foot.point.y;slide=std::max(0.,slide-dt/.29);
    }else slide=0;
    if(hold>0)hold=std::max(0.,hold-dt);
    else if(freefall){
        if(grip.duration)recover(dt,scene,graph,o);
        else falling(dt,scene,graph,o);
    }
    else if(routing()&&dt>0)advance(dt,pos,scene,graph,o);
    if(!routing()&&!reroute&&!freefall&&foot.kind==Kind::Floor&&hold<=0){
        publish(pos);pos.unbind();bound=false;surface=-1;return;
    }
    publish(pos);
}

void Ride::depart(Placement& p,Point start,int height,int direction,const Graph& graph,
                  const Snapshot& scene,const Options& o){
    cancel(p);p.freeze();h=height;bound=true;foot={};x=start.x;y=start.y;
    g=(zy?20.:22.)*h*o.gravity*.01;
    vy=-(zy?.47:2.8)*h;
    for(const auto& display:scene.displays)if(display.work.contains(x,y))
        vy=-std::min(-vy,std::sqrt(2*g*std::max(0.,y-.505*h-display.work.top)));
    vx=direction*h*(zy?.59:1.23);
    // Prefer a visible, reachable sill just outside the opening. Predict
    // the horizontal drag used by falling(). A nearer intervening ledge
    // always wins the actual sweep, even if the target vanishes mid-hop.
    double best=1e10;
    for(const auto& s:graph.surfaces){
        if(s.kind!=Kind::Shelf||s.length()<1.15*h||s.a.y<y+.5*h)continue;
        if(o.avoidFullscreen&&scene.displays[s.display].fullscreen)continue;
        const double time=(std::sqrt(vy*vy+2*g*std::max(0.,s.a.y-y-.505*h))-vy)/g;
        if(time<.01)continue;
        const double target=std::clamp(x+direction*.53*h,s.a.x+.48*h,s.b.x-.48*h);
        const double speed=(target-x)*.42/(-std::expm1(-.42*time));
        if(speed*direction<0||std::abs(speed)>(zy?1.9:3.6)*h*o.speed*.01)continue;
        const double score=time+.061*std::abs(speed)/h;
        if(score<best){vx=speed;best=score;}
    }
    release("出门 · 寻找落脚处");
    publish(p);
}

void Ride::lost(const char* why){
    release(why);
    alert=zy?.43:.31;
}

bool Ride::grab(const Snapshot& scene,const Graph& graph,const Options& o){
    if(vy<-.6*h||vy>(zy?7.8:5.6)*h||std::abs(vx)>5*h)return false;
    int chosen=-1;
    Point contact{};
    double best=1e10;
    for(int i=0;i<int(graph.surfaces.size());++i){
        const auto& s=graph.surfaces[i];
        if(!s.hwnd||!valid(s.kind,o)||s.length()<.72*h)continue;
        const auto& d=scene.displays[s.display];
        if(o.avoidFullscreen&&d.fullscreen)continue;
        Point at=clampPoint(s,{x,y});
        const auto c=center(s.kind,at,h);
        if(c.y-.51*h<d.work.top||c.y+.51*h>d.work.bottom||
           c.x-.42*h<d.work.left||c.x+.42*h>d.work.right)continue;
        if(zy){
            // The approaching side must face the skirt. Do not reach
            // through a window or turn an upright fall into a ceiling grab.
            if(!vertical(s.kind))continue;
            double side=(x-at.x)*(s.kind==Kind::Left?-1:1);
            if(side<.33*h||side>.615*h||at.y<y-.08*h||at.y>y+.30*h||s.b.y-at.y<.31*h)continue;
        }else{
            // A projected landing is already safe. The hand is only used
            // for a missed edge within the size of the normal orbit.
            if(s.hwnd==foot.owner&&s.generation==foot.generation&&
               std::any_of(graph.occluded.begin(),graph.occluded.end(),[&](const Surface& cut){
                   return cut.kind==Kind::Shelf&&cut.hwnd==s.hwnd&&cut.a.x<=x&&cut.b.x>=x;
               }))continue;
            if(s.kind!=Kind::Shelf||std::abs(x-at.x)<.045*h||
               at.y<y+.22*h||at.y>y+.59*h||std::hypot(at.x-x,at.y-y)>.72*h)continue;
            if(std::abs(vx)>2.7*h&&(at.x-x)*vx<0)continue;
        }
        const double score=distance({x,y},c);
        if(score<best){best=score;chosen=i;contact=at;}
    }
    if(chosen<0)return false;
    const auto& s=graph.surfaces[chosen];
    grip={pin(scene,s,contact),{x-contact.x,y-contact.y},{vx,vy},0,zy?.235:.345,turn};
    handAt=contact;
    reason=zy?"抓住侧沿 · 缓冲":"绿球扣住窗沿";
    return true;
}

bool Ride::recover(double dt,const Snapshot& scene,const Graph& graph,const Options& o){
    const auto prev=grip.pin.point;
    int j=resolve(grip.pin,scene,graph);
    if(j<0||!valid(grip.pin.kind,o)||distance(prev,grip.pin.point)>.6*h){
        grip={};alert=0;reason="支点失效 · 松开";return false;
    }
    const auto& s=graph.surfaces[j];
    const auto base=grip.pin.point;
    const bool left=grip.offset.x<0;
    Point end=base;
    if(zy)end.y=std::min(end.y+.36*h,s.b.y);
    else end.x+=left?.285*h:-.285*h;
    if(distance(end,clampPoint(s,end))>.01){grip={};alert=0;return false;}
    const auto c=center(s.kind,end,h);
    const auto& d=scene.displays[s.display];
    if(!d.work.contains(c.x,c.y)||c.y-.5*h<d.work.top||c.y+.5*h>d.work.bottom||
       (d.fullscreen&&o.avoidFullscreen)){grip={};alert=0;return false;}
    grip.elapsed=std::min(grip.duration,grip.elapsed+dt);
    const double u=grip.elapsed/grip.duration;
    // The hand has to reach the lip *before* the centre starts rising.
    // Retain the incoming velocity, then tension the body around the pin.
    const double k=zy?smooth(u):smooth((u-.18)/.82);
    const double tail=grip.elapsed*(1-u)*(1-u);
    const double beforeX=x,beforeY=y;
    x=base.x+grip.offset.x*(1-k)+(c.x-base.x)*k+grip.speed.x*tail;
    y=base.y+grip.offset.y*(1-k)+(c.y-base.y)*k+grip.speed.y*tail;
    if(!zy)y+=h*(.037*std::sin(pi*smooth(u/.37))-.102*std::sin(pi*k));
    turn=grip.startTurn+std::remainder(angle(s.kind)-grip.startTurn,2*pi)*k;
    handAt=base;brace=smooth(grip.elapsed/.087);
    if(dt>0){vx=(x-beforeX)/dt;vy=(y-beforeY)/dt;}
    if(u>=1){
        attach(j,end,scene,graph);++saves;
        hit=2.;hold=.23;look=1;age=0;retry=.7;slide=zy?1:0;
        reason=zy?"吸附 · 抓稳":"绿球撑回窗台";
    }
    return true;
}

void Ride::hand(OrbPoint& orb)const{
    if(brace<=0||zy||h<=0)return;
    const float w=float(smooth(brace));
    // Follow the physical contact, then peel away tangentially. Clamp
    // reach during release even if a fast window travels off screen.
    const float dx=float(2*(handAt.x-x)/h);
    const float dy=float(2*(y-handAt.y)/h+.16);
    const float scale=1.f/std::max(1.f,std::hypot(dx,dy)/1.39f);
    orb.x+=(dx*scale-orb.x)*w;
    orb.y+=(dy*scale-orb.y)*w;
    orb.z+=(.68f-orb.z)*w+1.1f*w*(1-w);
}

// Sweep against visible horizontal fragments only on descent. No window
// interior is treated as solid, so a body can pass the sill on its way up.
void Ride::falling(double dt,const Snapshot& scene,const Graph& graph,const Options& o){
    g=(zy?20.:22.)*h*o.gravity*.01;
    while(dt>1e-7&&freefall){
        const double t=std::min(1./120,dt);dt-=t;airTime+=t;
        if(alert>0){
            alert=std::max(0.,alert-t);
            if(grab(scene,graph,o)){recover(t+dt,scene,graph,o);return;}
        }
        const double prevY=y,prevX=x;
        turn*=std::exp(-t*9);
        x+=vx*t;vx*=std::exp(-.42*t);
        y+=t*(vy+g*t*.5);vy+=g*t;
        const double r=.505*h;
        int display=-1;
        double closest=1e20;
        for(int i=0;i<int(scene.displays.size());++i){
            Box b=scene.displays[i].work;
            double d=std::hypot(std::max({b.left-x,0.,x-b.right}),std::max({b.top-y,0.,y-b.bottom}));
            if(d<closest){display=i;closest=d;}
        }
        if(display<0)break;
        const auto b=scene.displays[display].work;
        if(x<b.left||x>=b.right){x=std::clamp(x,b.left+r,b.right-r);vx*=-.25;}
        if(y<b.top+r){y=b.top+r;vy=std::abs(vy)*.28;}
        int found=-1;
        double best=1e20;
        if(y>=prevY||y>=b.bottom-r)for(int j=0;j<int(graph.surfaces.size());++j){
            const auto& s=graph.surfaces[j];const double line=s.a.y-r;
            if(!horizontal(s.kind)||s.display!=display||line>y||line>=best)continue;
            if(s.kind==Kind::Shelf&&(line<prevY-.0001||line-r<b.top||
               (airTime<.12&&s.hwnd==foot.owner&&std::abs(foot.point.y-s.a.y)<.01&&prevY>=line-.01&&vy<4*h)))continue;
            const double q=std::clamp((line-prevY)/std::max(.00001,y-prevY),0.,1.);
            const double at=prevX+(x-prevX)*q;
            if(at<s.a.x||at>s.b.x)continue;
            found=j;best=line;
        }
        if(found<0)continue;
        y=best;hit=std::max(hit,vy/h);++landings;
        const auto& s=graph.surfaces[found];
        const double rebound=std::min((zy?2.15:4.2)*h,vy*(zy?.13:.31)*o.bounce*.01);
        if(rebound>.93*h&&airTime<3.6){
            vy=-rebound;vx*=zy?.2:.52;
        }else{
            attach(found,{x,s.a.y},scene,graph);hold=.14;look=.9;age=0;
        }
    }
}
void Ride::shape(Pose& p,double stride,double gait)const{
    if(!bound)return;
    const float weight=float(std::clamp(balance,-1.,1.));
    p.bend+=weight*(zy?.115f:.062f);
    p.roll+=weight*(zy?.068f:.125f);
    p.gazeX-=weight*.57f;
    p.stretch-=float(.042*std::min(1.,std::abs(carryY)/(7*h)));
    if(escaping){p.gazeX+=vx<0?-.52f:.52f;p.gazeY-=.24f;}
    if(watch>0){
        p.gazeX+=float(std::clamp((peerX-x)/h,-.72,.72)*smooth(watch/.25));
        p.gazeY-=float(.78*smooth(watch/.25));p.pitch-=.13f;
    }
    if(alert>0||grip.duration){
        float reach=float(grip.duration?std::sin(pi*grip.elapsed/grip.duration):smooth(airTime/.07)*smooth(alert/.1));
        p.eyeOpen+=.23f*reach;
        p.stretch+=.098f*reach;
        p.gazeY-=.46f*reach;
        if(zy){p.tapLeft+=reach*.84f;p.tapRight+=reach*.59f;p.lag+=.29f*reach;}
        else p.orbAngle-=reach*.51f;
    }
    if(zy&&(gripping()||std::abs(turn)>.001)){
        const float strength=float(std::min(1.,std::abs(turn)*1.6));
        const float pull=float(std::sin(stride)),pace=float(std::abs(gait));
        const float weight=strength*pace;
        p.wallTurn=float(turn);p.sway=p.lift=0;
        p.roll*=1-strength;p.pitch*=1-strength;
        p.yaw=p.yaw*(1-strength)-.14f*std::sin(p.wallTurn);
        p.tapLeft+=weight*(.8f*std::max(0.f,pull)-.31f);
        p.tapRight+=weight*(.8f*std::max(0.f,-pull)-.31f);
        if(move()==1&&path[cursor].from!=path[cursor].to){
            const float shift=float(std::clamp(elapsed*3.6,0.,1.));
            const float gripChange=std::sin(float(pi)*shift);
            const bool leading=(turn>0)==(vy<0);
            (leading?p.tapRight:p.tapLeft)+=.43f*gripChange;
            (leading?p.tapLeft:p.tapRight)-=.36f*gripChange;
            p.bend+=.053f*gripChange*float(std::sin(turn));
        }
        const float gripLoad=float(std::clamp(std::abs(carryX)/(5*h)+slide,0.,1.));
        p.tapLeft+=.32f*gripLoad;p.tapRight+=.36f*gripLoad;
        p.bend+=float(.038*slide*std::sin(turn));
        p.lag=std::clamp(p.lag+.40f*pull*weight+.17f*gripLoad,-1.f,1.f);
        p.stretch+=strength*(-.038f+.039f*pull*pace);
        p.bend-=.021f*weight*float(std::cos(stride-.37));
        p.gazeX=std::clamp(float(-std::sin(turn)*vy/h*.55+std::cos(turn)*vx/h*.44),-1.f,1.f);
    }
    if(!zy){
        const double lag=std::clamp(-vx/h*.055,-.22,.22);
        p.orbAngle+=float(lag);p.orbRadius+=float(.045*std::min(1.,std::abs(vy/h)*.18));
    }
    if(move()==3&&hold>0){
        const float wind=float(smooth((.15-hold)/.092)*(.22+.78*smooth(hold/.057)));
        p.stretch-=(path[cursor].lever?.174f:.112f)*wind;
        p.gazeX+=float(std::clamp((path[cursor].end.x-x)/h,-.55,.55))*wind;
        p.gazeY+=.24f;
    }else if(move()==4&&hold>0){
        const float peek=float(std::sin(pi*std::min(1.,hold/.29)));
        p.pitch-=.17f*peek;p.gazeY-=.75f*peek;
    }
    if(move()==3&&elapsed>0){
        const float launch=float(smooth(elapsed/.052)*(1-smooth((elapsed-.052)/.123)));
        p.stretch+=.087f*launch-.032f*float(1-smooth(elapsed/.042));
        p.gazeX+=.37f*float(std::tanh(vx/h));
    }
    p.stretch+=float(.043*tilt*std::sin(22*(.11-hold)));
    if(!zy&&bound&&!flight()&&foot.kind==Kind::Shelf&&look>0&&age<.68&&std::abs(balance)<.12){
        const double near=std::min(foot.point.x-foot.bounds.left,foot.bounds.right-foot.point.x);
        const float feel=float((1-smooth((near/h-.35)/.45))*std::sin(pi*smooth(age/.68)));
        p.bend+=float(foot.point.x<(foot.bounds.left+foot.bounds.right)*.5?-1:1)*feel*.062f;
        p.gazeY-=feel*.29f;p.orbRadius+=feel*.069f;
    }
    if(look>0&&!routing()&&!freefall){
        const float u=float(std::sin(pi*std::min(1.,look/1.45)));
        p.gazeY-=.58f*u;p.pitch-=.11f*u;
        p.eyeOpen+=.08f*u;
    }
}

// Bridge legacy drag/throw motion into terrain physics without claiming a
// scripted jump belonging to Friendship, a prop, or a pointer performance.
void Ride::catchShelf(Placement& p,double oldX,double oldY,const Snapshot& scene,
                      const Graph& graph,const Options& o){
    if(bound||p.dragging()||p.clingSide()||p.projected()||!o.enabled||p.y()<oldY)return;
    const double r=.505*p.height(),dy=p.y()-oldY;
    int candidate=-1; double first=1e12;
    for(int i=0;i<int(graph.surfaces.size());++i){
        const auto& s=graph.surfaces[i];if(s.kind!=Kind::Shelf)continue;
        const double top=s.a.y-r;
        if(top<oldY-.51||top>p.y()+.5||top>=first||top-r<scene.displays[s.display].work.top)continue;
        const double u=std::clamp((top-oldY)/std::max(1.,dy),0.,1.);
        const double at=oldX+(p.x()-oldX)*u;
        if(at<s.a.x||at>s.b.x||s.length()<.36*p.height())continue;
        candidate=i;first=top;
    }
    const double incoming=p.vy(),speed=p.vx();
    if(candidate>=0&&incoming>=0&&place(p,scene,graph,candidate,{double(p.x()),first+r})){
        ++landings;hit=incoming/h;hold=.12;look=1.3;
        const double rebound=std::min((zy?2.1:3.7)*h,incoming*(zy?.14:.3)*o.bounce*.01);
        if(rebound>h){
            vx=speed*(zy?.23:.50);vy=-rebound;
            release("触地回弹");
        }
        publish(p);
    }
}
}

