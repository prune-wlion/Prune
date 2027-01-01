#include "playground.h"
#include <algorithm>
#include <cmath>

namespace prune::terrain {
namespace {
constexpr double pi=3.141592653589793;
double smooth(double t){t=std::clamp(t,0.,1.);return t*t*(3-2*t);}
// Before a very short wall drop the last pad is still bearing weight.
// Give it time to peel away during the existing look-down pause. Negative
// time is before release. Neither gravity nor the landing point is edited.
constexpr double dropPause=.29;
constexpr double peekDuration=2.40;
// Ordinary departures cross a side endpoint. Only a planned internal
// descent can have both foot contacts at the exact same x.
bool frontDrop(const Step& e){
    return e.move==Move::Drop&&e.start.x==e.end.x&&e.end.y>e.start.y;
}
double wallDrop(Kind wall,double flight,double time){
    const double span=std::max(dropPause,flight*.5);
    return angle(wall)*smooth((std::min(span,flight)-time)/span);
}
double pulse(double t,double start,double peak,double end){
    return smooth((t-start)/(peak-start))*smooth((end-t)/(end-peak));
}
double distance(Point a,Point b){return std::hypot(a.x-b.x,a.y-b.y);}
Point mix(Point a,Point b,double t){return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t};}
Point clampPoint(const Surface& s,Point p){
    return {std::clamp(p.x,s.a.x,s.b.x),std::clamp(p.y,s.a.y,s.b.y)};
}
Pin pin(const Snapshot& scene,const Surface& s,Point at){
    Pin p{s.hwnd,s.generation,s.kind,at,scene.displays[s.display].work,s.display};
    if(s.hwnd)for(const auto& w:scene.windows)if(w.hwnd==s.hwnd){p.bounds=w.rect;break;}
    p.interior=s.interior;p.host=s.host;
    if(p.host)for(const auto& w:scene.windows)if(w.hwnd==p.host){
        p.hostFrame=w.rect;p.hostGeneration=w.generation;break;
    }
    return p;
}
int resolve(Pin& p,const Snapshot& scene,const Graph& graph,bool* sliding=nullptr){
    if(p.owner){
        const auto& windows=scene.windows;
        auto w=std::find_if(windows.begin(),windows.end(),[&](const WindowInfo& w){
            return w.hwnd==p.owner&&w.generation==p.generation&&w.eligible;
        });
        if(w==windows.end())return -1;
        const Box b=w->rect;
        int dx=p.kind==Kind::Right?b.right-p.bounds.right:b.left-p.bounds.left;
        int dy=p.kind==Kind::Under?b.bottom-p.bounds.bottom:b.top-p.bounds.top;
        if(p.interior!=Interior::None){
            if(w->host!=p.host||w->interior!=p.interior)return -1;
            // A split pane may be resized from either end. Follow its normal
            // but keep the local foothold when a divider eats into the span.
            int tx=0,ty=0;
            bool rigid=false;
            if(p.host){
                const auto host=std::find_if(windows.begin(),windows.end(),[&](const WindowInfo& item){
                    return item.hwnd==p.host&&item.generation==p.hostGeneration&&item.eligible;
                });
                if(host==windows.end())return -1;
                const auto frame=host->rect;
                const bool sameW=frame.width()==p.hostFrame.width(),sameH=frame.height()==p.hostFrame.height();
                if(sameW)tx=frame.left-p.hostFrame.left;
                if(sameH)ty=frame.top-p.hostFrame.top;
                // A verified scrolling card carries its side grips along
                // the wall too. A dragged splitter moves only on its normal.
                // Use the same two-DIP endpoint tolerance as the observer.
                const int dpi=p.display>=0&&p.display<int(scene.displays.size())?scene.displays[p.display].dpi:96;
                const int slack=p.interior==Interior::Panel?0:std::clamp(int(std::lround(dpi/48.)),2,8);
                const bool normal=vertical(p.kind)?
                    std::max(std::abs(dy-ty),std::abs(b.bottom-p.bounds.bottom-ty))<=slack:
                    std::max(std::abs(dx-tx),std::abs(b.right-p.bounds.right-tx))<=slack;
                rigid=w->sliding&&sameW&&sameH&&
                      std::abs(b.width()-p.bounds.width())<=slack&&
                      std::abs(b.height()-p.bounds.height())<=slack&&
                      (p.interior==Interior::Card||p.interior==Interior::Panel||p.interior==Interior::Popup||
                       (p.interior==Interior::Divider&&normal));
                if(rigid&&p.interior==Interior::Divider){
                    if(vertical(p.kind))dy=ty;
                    else dx=tx;
                }
                p.hostFrame=frame;
            }
            if(sliding)*sliding=rigid;
            if(!rigid){
                if(vertical(p.kind)){if(b.height()!=p.bounds.height())dy=ty;}
                else if(b.width()!=p.bounds.width())dx=tx;
            }
        }
        p.point.x+=dx;p.point.y+=dy;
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

// A horizontal rail advancing into a clinging octopus can be dangerous
// before it reaches the attachment line. Compare visible fragments in
// wall coordinates so dragging the whole host never counts as a threat.
double wallRefuge(const Surface& wall,Point at,Point was,double h,
                  const Graph& graph,const Graph& previous){
    const bool right=wall.kind==Kind::Right;
    auto front=[&](const Surface& s){
        if(s.host!=wall.host||s.hwnd==wall.hwnd||s.display!=wall.display||
           (s.kind!=Kind::Shelf&&s.kind!=Kind::Under))return false;
        const double near=right?s.a.x-at.x:at.x-s.b.x;
        const double far=right?s.b.x-at.x:at.x-s.a.x;
        return far>.10*h&&near<1.85*h;
    };
    const double lo=wall.a.y+.79*h,hi=wall.b.y-.79*h;
    if(lo>=hi)return at.y;
    double closest=1.65*h,sign=0;
    for(const auto& rail:graph.surfaces){
        const double d=rail.a.y-at.y;
        if(!front(rail)||std::abs(d)>=closest)continue;
        const auto before=std::find_if(previous.surfaces.begin(),previous.surfaces.end(),[&](const Surface& b){
            return b.hwnd==rail.hwnd&&b.generation==rail.generation&&b.kind==rail.kind&&
                   b.host==wall.host&&b.display==wall.display;
        });
        if(before==previous.surfaces.end())continue;
        const double oldD=before->a.y-was.y;
        const double gap=right?rail.a.x-at.x:at.x-rail.b.x;
        const double oldGap=right?before->a.x-was.x:was.x-before->b.x;
        const bool closingY=std::abs(oldD)>std::abs(d)+.5;
        const bool closingX=oldGap>gap+.5&&gap>=-.5*h&&std::abs(d)<.90*h;
        if(!closingY&&!closingX)continue;
        closest=std::abs(d);sign=oldD>=0?-1:1;
    }
    if(!sign)return at.y;
    // Reserve a full stride and room for the leading lobe. Don't escape
    // through a second ledge, a clipped endpoint or the other wall face.
    const double target=std::clamp(at.y+sign*1.04*h,lo,hi);
    if((target-at.y)*sign<.29*h||closest+std::abs(target-at.y)<.89*h)return at.y;
    for(const auto& rail:graph.surfaces)
        if(front(rail)&&(rail.a.y-at.y)*sign>0&&(rail.a.y-target)*sign<.83*h)return at.y;
    return target;
}
// Validate the whole swept volume, not just the pixel where one pad
// touches. During the turn the wide hem passes below the crown.
bool roomForGrip(const Snapshot& scene,const Surface& s,Point at,double h){
    if(!s.host||s.interior==Interior::None)return false;
    const double span=.91*h,depth=1.65*h;
    const bool lip=s.kind==Kind::Under;
    if(lip?(at.x-s.a.x<span||s.b.x-at.x<span):(at.y-s.a.y<span||s.b.y-at.y<span))return false;
    double left=at.x-span,right=at.x+span,top=at.y-span,bottom=at.y+span;
    if(lip){top=at.y;bottom=at.y+depth;}
    else if(s.kind==Kind::Left){left=at.x-depth;right=at.x;}
    else {left=at.x;right=at.x+depth;}
    auto fits=[&](Box b){return left>=b.left&&right<=b.right&&top>=b.top&&bottom<=b.bottom;};
    auto blocked=[&](Box b){return left<b.right&&right>b.left&&top<b.bottom&&bottom>b.top;};
    if(!fits(scene.displays[s.display].work))return false;
    // Only the owner and its published contacts can be trusted, and only
    // while the owner is live. A window covering the swinging body is an
    // obstruction even if the actual line remains completely visible.
    bool own=false;
    for(const auto& w:scene.windows){
        if(w.hwnd==s.host)return own&&w.eligible&&fits(w.rect);
        if(w.hwnd==s.hwnd){
            if(!w.eligible||w.generation!=s.generation||w.host!=s.host||
               std::any_of(w.masks.begin(),w.masks.end(),blocked))return false;
            own=true;
        }else if((w.occludes||w.host==s.host)&&blocked(w.rect))return false;
    }
    return false;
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
            energy,o.sides,o.underside,o.screen,!zy&&o.enabled,tempo};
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
void Ride::resetCard(){
    cardRun=cardLag=cardSpeed=confirm=0;cardDirection=0;afterScroll={};
}
void Ride::cancel(Placement& p){
    p.unbind();stop();
    bound=arrived=freefall=false;surface=-1;turn=tilt=age=look=rollDistance=carryX=carryY=0;
    grip={};brace=alert=balance=swaySpeed=watch=slide=0;escaping=false;
    inquiry={};studies.reset();perch=unwind=0;
    letGo=fatigue=changeGrip=unload=probe=returnLook=0;
    resetCard();
    reason="任务栏";
}
void Ride::release(const char* why){
    if(!flight()){
        vx+=carryX;vy+=carryY;
    }
    grip={};alert=slide=0;escaping=false;
    perch=0;unwind=zy&&foot.host?turn:0;
    inquiry.pending=inquiry.crossed=false;
    letGo=inquiry.peek=inquiry.shy=inquiry.seenFor=inquiry.signalling=0;
    resetCard();
    probe=returnLook=0;
    reason=why;freefall=true;surface=-1;stop();retry=1.5;airTime=0;
    carryX=carryY=0;
}
void Ride::attach(int index,Point p,const Snapshot& scene,const Graph& graph){
    const auto& s=graph.surfaces[index];
    if(zy&&gripping()&&horizontal(s.kind)&&fatigue>.35)unload=1.08;
    letGo=0;
    if(foot.owner!=s.hwnd||foot.kind!=s.kind)resetCard();
    surface=index;bound=true;freefall=false;alert=0;grip={};
    unwind=0;
    foot=pin(scene,s,clampPoint(s,p));
    inquiry.pending=s.interior!=Interior::None;inquiry.peek=0;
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
    return follow(pos,scene,graph,std::move(r),a);
}
bool Ride::follow(Placement& pos,const Snapshot& scene,const Graph& graph,Route&& r,const Ability& a){
    if(r.steps.empty()||pos.dragging())return false;
    const int from=r.steps.front().from,index=r.steps.back().to;
    if(from!=support(pos,graph)||index<0||index>=int(graph.surfaces.size()))return false;
    if(!bound&&!place(pos,scene,graph,from,r.steps.front().start))return false;
    stop();path=std::move(r.steps);tempo=a.tempo;
    goal=pin(scene,graph.surfaces[index],path.back().end);
    inquiry.crossed=goal.interior!=Interior::None&&goal.kind==Kind::Shelf&&
        (foot.kind==Kind::Floor||foot.host==goal.host)&&
        (foot.owner!=goal.owner||(zy&&vertical(foot.kind)));
    g=a.gravity;arrived=false;
    if(move()==3||move()==4)hold=move()==3?.15:dropPause;
    // Finish emerging before the first step, even on a cursor retreat.
    if(inquiry.peek>0)hold=std::max(hold,.23);
    age=0;reason="沿可见边行进";publish(pos);
    return true;
}
void Ride::refresh(Placement& pos,const Snapshot& scene,const Graph& graph,const Options& o,const Graph* previous,double supportDt,bool allowRetreat){
    if(!bound||freefall)return;
    if(!pos.projected()){cancel(pos);return;}
    const Point old=foot.point;
    const Box oldFrame=foot.hostFrame;
    const int windowWidth=foot.bounds.width();
    const auto oldWidth=previous&&surface>=0&&surface<int(previous->surfaces.size())?
        previous->surfaces[surface].length():foot.bounds.width();
    // Validate the new contact before moving the body, the route or the
    // last real pin. A lost support releases at the old position.
    auto anchor=foot;
    int contact=surface;
    bool sliding=false,cardScroll=false;
    if(!flight()&&(contact=resolve(anchor,scene,graph,&sliding))<0){
        lost("支撑关闭、遮挡或移出可见区");return;
    }
    const double dx=anchor.point.x-old.x,dy=anchor.point.y-old.y;
    if(!flight()&&anchor.interior!=Interior::None){
        const auto& frame=anchor.hostFrame;
        const double localX=dx-(frame.width()==oldFrame.width()?frame.left-oldFrame.left:0);
        const double localY=dy-(frame.height()==oldFrame.height()?frame.top-oldFrame.top:0);
        if(!sliding&&std::hypot(localX,localY)>1.15*h){
            lost("面板收起 · 重新落脚");return;
        }
        if(anchor.interior==Interior::Divider)studies.transport(localX,localY,turn,h);
        if(anchor.interior==Interior::Card&&sliding&&horizontal(foot.kind)&&localY!=0){
            cardScroll=true;
            const double signedRun=localY/std::max(1,h);
            const int dir=signedRun>0?1:-1;
            // A one-pixel correction at the end of a scroll must not
            // flip the glance. Count each leg in the host's local frame.
            if(confirm>0)afterScroll={};
            const int threshold=std::max(10,int(std::ceil(.30*h)));
            if(dir!=cardDirection){
                if(cardDirection&&afterScroll.travel>=threshold/3)cardSpeed+=cardDirection*2.6;
                afterScroll.travel=0;
            }
            if(std::abs(localX)<=2){
                afterScroll.travel=std::uint16_t(std::min(threshold,int(afterScroll.travel)+
                                                         int(std::lround(std::abs(localY)))));
                if(afterScroll.travel>=threshold){
                    if(afterScroll.direction==-dir)afterScroll.reversed=true;
                    afterScroll.direction=std::int8_t(dir);
                }
            }else afterScroll={};
            cardDirection=dir;cardRun=std::clamp(signedRun/std::clamp(supportDt>0?supportDt:changeTime,.005,.12),-6.,6.);
            confirm=0;
        }else if(anchor.interior==Interior::Card&&(dx||dy)){
            // Window transport and dragging a panel sideways do not
            // restart the page's settling timer.
            resetCard();
        }
    }
    if(!flight()&&graph.surfaces[contact].retiring&&
       (!previous||surface<0||surface>=int(previous->surfaces.size())||!previous->surfaces[surface].retiring)){
        // Keep only the loaded strand. End old errands, then leave from
        // this precise foothold via a verified route, or let gravity take over.
        if(move()==2&&elapsed>0){lost("转角离开前台");return;}
        foot=anchor;surface=contact;stop();inquiry.pending=false;inquiry.crossed=false;
        perch=0;look=.52;
        if(horizontal(foot.kind)&&allowRetreat){
            for(int pass=0;pass<2;++pass)for(int j=0;j<int(graph.surfaces.size());++j){
                auto& e=graph.surfaces[j];
                if(e.retiring||e.display!=foot.display||!horizontal(e.kind)||
                   (pass==0?e.hwnd!=foot.host:e.kind!=Kind::Floor)||
                   x<e.a.x+.53*h||x>e.b.x-.53*h)continue;
                const auto a=ability(pos,o);
                auto escape=graph.plan(surface,foot.point,j,{x,e.a.y},a);
                if(escape.steps.empty()||escape.cost>1.70)continue;
                if(follow(pos,scene,graph,std::move(escape),a)){
                    escaping=true;hold=std::max(.20,hold);reason="离开面板 · 退回窗沿";return;
                }
            }
        }
        hold=.54;reason="面板退到后台 · 看一眼下方";publish(pos);return;
    }
    // Reindex an unchanged route when unrelated windows change Z order.
    // Never restart a corner while the skirt is pivoting around it.
    bool translated=false;
    if(previous&&routing()){
        // Local paths can include several climbs and a pivot. Translate
        // the route only if every remaining contact moved as one unit.
        auto shifted=[&](Point p){return Point{p.x+dx,p.y+dy};};
        auto remap=[&](int& index,Point enter,Point leave){
            if(index<0||index>=int(previous->surfaces.size()))return false;
            const auto& before=previous->surfaces[index];
            if((dx||dy)&&(before.hwnd!=foot.owner||before.generation!=foot.generation))return false;
            for(int j=0;j<int(graph.surfaces.size());++j){
                const auto& s=graph.surfaces[j];
                if(s.hwnd!=before.hwnd||s.generation!=before.generation||s.kind!=before.kind||
                   s.retiring!=before.retiring||s.interior!=before.interior||s.host!=before.host||s.display!=before.display)continue;
                // The far end of a moving card may scroll out of view during
                // a turn. The entire remaining stride must still belong to
                // a single exposed fragment, including the pivot itself.
                auto visible=[&](Point p){p=shifted(p);return distance(p,clampPoint(s,p))<.01;};
                const bool local=sliding&&s.hwnd==foot.owner&&s.interior==Interior::Card&&
                                 s.length()>=.36*h&&visible(enter)&&visible(leave);
                if(local||(distance(s.a,shifted(before.a))<.01&&distance(s.b,shifted(before.b))<.01)){
                    index=j;return true;
                }
            }
            return false;
        };
        bool intact=true;
        for(size_t k=cursor;k<path.size();++k){
            auto& step=path[k];
            const bool along=step.from==step.to;
            const Point enter=along&&k==cursor?foot.point:step.start;
            if(((dx||dy)&&(step.move==Move::Jump||step.move==Move::Drop))||
               !remap(step.from,enter,along?step.end:enter)||
               !remap(step.to,along?enter:step.end,step.end)){intact=false;break;}
            if(frontDrop(step)&&graph.surfaces[step.from].display==graph.surfaces[step.to].display&&std::none_of(graph.descents.begin(),graph.descents.end(),[&](const Graph::Descent& lane){
                return lane.from==step.from&&lane.to==step.to&&
                       step.start.x>lane.left&&step.start.x<lane.right;
            })){intact=false;break;}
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
            if(!dx&&!dy){foot=anchor;return;}
            for(size_t k=cursor;k<path.size();++k){
                path[k].start=shifted(path[k].start);
                path[k].end=shifted(path[k].end);
            }
            goal=pin(scene,graph.surfaces[path.back().to],path.back().end);
            translated=true;
        }
    }
    if(flight()){
        // A new layer below takes the landing. The planned release is
        // deliberate, so don't grab the very strip that was just let go.
        if(routing()&&frontDrop(path[cursor]))release("下方改变 · 就近落地");
        else lost("航线改变 · 按惯性落地");
        return;
    }
    // An interrupted turn or two-grip transfer has no standing pose
    // at the instantaneous body centre. Fall with its current momentum
    // instead of snapping back to the preceding pin.
    if(!translated&&routing()&&elapsed>0&&
       (move()==2||(move()==1&&path[cursor].from!=path[cursor].to))){
        lost("转角改变 · 重新抓取");return;
    }
    const Box work=scene.displays[anchor.display].work;
    const auto next=center(anchor.kind,anchor.point,h);
    if(next.y-.5*h<work.top||next.y+.5*h>work.bottom+.5||
       next.x<work.left||next.x>work.right){
        release("可用空间不足");return;
    }
    foot=anchor;surface=contact;
    // Balance first. A moving thumbnail should carry an idle pet instead
    // of causing the autonomous planner to start a drop mid-scroll.
    if(cardScroll&&!routing()&&!reroute)
        hold=std::max(hold,.26);
    const double dt=std::clamp(supportDt>0?supportDt:changeTime,.003,.12);
    if(dx||dy||cardScroll){
        carryX=std::clamp(dx/dt,-9.*h,9.*h);
        carryY=std::clamp(dy/dt,-10.*h,10.*h);
        changeTime=0;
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
    if(allowRetreat&&o.autonomous&&zy&&edge.host&&vertical(edge.kind)&&previous&&
       !routing()&&!reroute&&!escaping&&hold<=0&&slide<=0&&inquiry.yieldPause<=0){
        const auto target=wallRefuge(edge,foot.point,old,h,graph,*previous);
        if(std::abs(target-y)>.01&&route(pos,scene,graph,surface,{edge.a.x,target},o)){
            inquiry.yieldPause=2.35;inquiry.cooldown=std::max(2.35,inquiry.cooldown);
            escaping=true;++retreats;reason="横沿靠近 · 往旁边挪";return;
        }
    }
    if(allowRetreat&&o.autonomous&&zy&&vertical(edge.kind)&&edge.interior!=Interior::None&&
       edge.length()<oldWidth-.5&&edge.length()>1.3*h&&!escaping&&move()!=2){
        const double space=std::min(edge.b.y-y,y-edge.a.y);
        const double inset=std::min(.45*edge.length(),1.28*h);
        const double target=std::clamp(y,edge.a.y+inset,edge.b.y-inset);
        if(space<.74*h&&std::abs(target-y)>.09*h&&
           route(pos,scene,graph,surface,{edge.a.x,target},o)){
            escaping=true;++retreats;reason="分隔线变短 · 往里抓";return;
        }
    }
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
        if(elapsed==0){
            // Careful steps near a pointer or a receding edge. On a
            // deliberate trip, shorten travel time, not the stopping arc.
            const double careful=step.move==Move::Walk?a.speed:a.climb;
            pace=escaping||inquiry.courtesy>0?careful:travelSpeed(from,a);
        }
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
        if(distance(step.start,step.end)<.1||step.lipTurn){
            // Pivot around a convex corner. The leading foot lets go while
            // its neighbour remains on the edge until the new grip takes load.
            const auto pivot=mix(step.start,step.end,u);
            x=pivot.x-.505*h*std::sin(turn);
            y=pivot.y-.505*h*std::cos(turn);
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
        if(step.move==Move::Drop&&vertical(from.kind)&&horizontal(to.kind))
            turn=wallDrop(from.kind,duration,elapsed);
        else turn=angle(from.kind)*(1-smooth(f*2))+angle(to.kind)*smooth(f*2-1);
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
        if(move()==3||move()==4)hold=move()==3?.15:dropPause;
        // Even when descending another layer immediately, let this
        // landing absorb the weight before the next look down begins.
        if(frontDrop(step)&&routing()&&frontDrop(path[cursor]))hold+=.135;
        if(!routing()){
            escaping=false;reason="到达 · 观察";arrived=true;look=1.45;hold=.12;age=0;
        }
    }
}
void Ride::yieldTo(Point pointer){
    if(!routing()||flight()||!foot.host)return;
    auto& q=inquiry;
    q.cursorAt=pointer;q.courtesy=1.24;q.pending=q.crossed=false;
    q.cooldown=std::max(3.,q.cooldown);
    q.lookAway();
    // A short weight shift, then the same continuous walk or climb.
    hold=std::max(hold,zy?.105:.085);
}
void Ride::feel(double dt,const Graph& graph,bool expressive){
    auto& q=inquiry;
    const bool attached=!flight()&&foot.interior!=Interior::None&&surface>=0&&surface<int(graph.surfaces.size());
    q.signalling=std::max(0.,q.signalling-dt);
    const bool idle=attached&&expressive&&!routing()&&!reroute&&!escaping&&!slide;
    const bool attentive=idle&&foot.interior==Interior::Card&&foot.kind==Kind::Shelf&&
        !graph.surfaces[surface].retiring&&!grip.duration&&!watch&&!probe&&!returnLook&&!unload&&
        !q.peek&&!q.t&&!q.concern&&!q.courtesy&&!q.ack&&!q.glance&&!q.signalling;
    if(!attentive){confirm=0;afterScroll={};}
    if(cardDirection&&changeTime>.09){
        // The settling threshold usually falls inside a frame. Charge
        // only the overshoot to keep the glance in time at low refresh rates.
        if(afterScroll.direction)confirm=std::max(0.,.71-(changeTime-.09));
        cardDirection=0;cardRun=0;
    }else confirm=std::max(0.,confirm-dt);
    if(!confirm&&!cardDirection)afterScroll={};
    if(afterScroll.direction)q.pending=false; // one reaction to this landing
    for(double left=std::min(dt,.2);left>0;left-=.009){
        const double d=std::min(.009,left);
        cardSpeed+=(124*(cardRun/6-cardLag)-14*cardSpeed)*d;
        cardLag+=cardSpeed*d;
    }
    q.cooldown=std::max(0.,q.cooldown-dt);q.rest=std::max(0.,q.rest-dt);
    q.yieldPause=std::max(0.,q.yieldPause-dt);
    if(q.courtesy>0){
        q.courtesy=std::max(0.,q.courtesy-dt);
        if(routing()&&attached)q.courtesy=std::max(.35,q.courtesy);
    }
    q.ack=std::max(0.,q.ack-dt);
    if(q.ack>0&&(!expressive||!attached||routing())){
        // Preserve the envelope on interruption, including the delayed
        // reply. A not-yet-started nod should not flash on cancellation.
        q.ack=std::max(0.,std::min({q.ack,.20,1.04-q.ack}));
    }
    // Resolve the pull in the local frame of a moving splitter. Compress on
    // push, trail on retreat. Keep the lower lobe/body planted in both cases.
    const double pressure=attached?std::clamp(-(carryX*std::sin(turn)+carryY*std::cos(turn))/(5.*h),-1.,1.):0;
    for(double left=std::min(dt,.2);left>0;left-=.01){
        const double d=std::min(.01,left);
        q.velocity+=(225*(pressure-q.load)-18*q.velocity)*d;
        q.load+=q.velocity*d;
    }
    const bool reactive=idle&&foot.interior==Interior::Divider&&q.ack<=0&&q.concern<=0&&
                        q.glance<=0&&q.courtesy<=0;
    float clearSide=1;
    if(reactive){
        const auto& edge=graph.surfaces[surface];
        if(vertical(edge.kind))clearSide=(y-edge.a.y>edge.b.y-y?-1.f:1.f)*(turn>0?-1.f:1.f);
        else clearSide=(x-edge.a.x>edge.b.x-x?-1.f:1.f)*(edge.kind==Kind::Under?-1.f:1.f);
    }
    studies.follow(dt,reactive,clearSide);
    q.glance=std::max(0.,q.glance-dt);
    if(!idle)q.lookAway();
    // Only a broad, exposed top can hide the body. Leave enough space
    // for the native skirt and the orbiting hand on either side.
    const bool cover=attached&&foot.host&&foot.interior==Interior::Card&&foot.kind==Kind::Shelf&&
                     foot.bounds.height()>=.71*h&&x-graph.surfaces[surface].a.x>=.76*h&&
                     graph.surfaces[surface].b.x-x>=.76*h;
    if(q.peek>0){
        if(!idle||!cover||q.concern>0||q.fade<1)q.fade=std::max(0.,q.fade-dt/.21);
        // Hide the bean a little longer if a watching plum actually catches
        // the first peek. Wait is bounded even if the gaze is held.
        const bool caught=zy&&q.watched&&q.peek>.96&&q.peek<1.41&&q.seenFor<1.02;
        if(caught)q.seenFor+=dt;
        q.shy=std::clamp(q.shy+(caught?1:-1)*dt/.34,0.,1.);
        if(!caught)q.peek+=dt*(zy?(q.peek<.68?1.:q.peek<1.62?.86:1.04):1.);
        if(q.peek>=peekDuration||q.fade<=0)q.peek=q.seenFor=q.shy=0;
    }
    if(q.pending&&age>.18&&!routing()){
        q.pending=false;
        if(cover&&!(zy&&q.crossed&&cursor&&path[cursor-1].move==Move::Corner)&&idle&&q.peekRest<=0&&q.ack<=0&&q.concern<=0&&q.courtesy<=0&&q.glance<=0&&
           q.t<=0&&!studies.moving()&&age<1.1){
            const auto& edge=graph.surfaces[surface];
            q.side=x-edge.a.x>edge.b.x-x?-1:1;
            q.peek=.001;q.peekRest=zy?25.:33.;q.fade=1;q.crossed=false;
            q.cooldown=std::max(q.cooldown,5.);look=0;
            reason="躲到卡片后面 · 探头看看";
        }else if(idle&&!studies.moving()&&q.cooldown<=0&&q.glance<=0&&age<1.1&&std::abs(q.load)<.38){
            const auto& edge=graph.surfaces[surface];
            const bool wall=vertical(edge.kind);
            const double a=wall?y-edge.a.y:x-edge.a.x,b=wall?edge.b.y-y:edge.b.x-x;
            if(std::max(a,b)>(zy?.61:.82)*h){
                q.motif=studies.arrival(zy,edge,std::min(a,b),h,q.crossed);
                q.t=.001;q.fade=1;q.cooldown=zy?7:10;q.bearing=0;
                // +X on a left wall points upward in screen coordinates.
                q.side=(b>=a?1:-1)*(wall?(turn>0?-1:1):(edge.kind==Kind::Under?-1:1));
            }
        }
    }
    if(q.t<=0)return;
    bool clear=idle;
    if(clear&&!zy){
        const auto& edge=graph.surfaces[surface];
        clear=(q.side>0?edge.b.x-x:x-edge.a.x)>.81*h;
    }
    if(!clear||q.fade<1||q.concern>0||studies.moving()||std::abs(q.load)>.6)
        q.fade=std::max(0.,q.fade-dt/(zy?.21:.39));
    q.t+=dt;
    if(q.t>(zy?1.56:1.71)||q.fade<=0)q.t=0;
}
void Ride::tick(double dt,Placement& pos,const Snapshot& scene,const Graph& graph,const Options& o,bool expressive){
    hit=rollDistance=0;
    age+=dt;changeTime+=dt;
    probe=std::max(0.,probe-dt);
    returnLook=std::max(0.,returnLook-dt);
    unload=std::max(0.,unload-dt);
    if(zy&&gripping()&&!routing()){
        changeGrip+=dt*(3.7+6.2*fatigue);
        if(letGo>0){
            letGo=std::max(0.,letGo-dt);
            if(letGo<=0)release("下方没有回程 · 松开触手");
        }
    }else letGo=0;
    inquiry.peekRest=std::max(0.,inquiry.peekRest-dt);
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
    if(!freefall&&!routing()&&surface>=0&&graph.surfaces[surface].retiring&&hold<=0)release("离开后台面板");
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
    if(zy&&!flight()&&vertical(foot.kind)&&move()!=2){
        // If the lower platform disappears while looking down, take
        // the weight back on both pads, without snapping to the wall.
        const bool stepping=move()==int(Move::Drop)&&horizontal(graph.surfaces[path[cursor].to].kind);
        const double target=stepping?wallDrop(foot.kind,path[cursor].duration,-std::max(0.,hold-dt)):
                                     angle(foot.kind);
        turn+=std::clamp(target-turn,-8.2*dt,8.2*dt);
    }
    if(hold>0)hold=std::max(0.,hold-dt);
    else if(freefall){
        if(grip.duration)recover(dt,scene,graph,o);
        else falling(dt,scene,graph,o);
    }
    else if(routing()&&dt>0)advance(dt,pos,scene,graph,o);
    if(perch>0&&!routing()&&!freefall){
        perch=gripping()?std::max(0.,perch-dt):0.;
        if(perch<=0&&gripping()&&!reroute){
            // Only once after a manual catch. A detached horizontal lip
            // often has no usable corner. Do not patrol it indefinitely.
            int ground=-1;
            if(o.autonomous)for(int j=0;j<int(graph.surfaces.size());++j){
                const auto& s=graph.surfaces[j];
                if(s.kind==Kind::Floor&&s.display==foot.display){ground=j;break;}
            }
            if(ground<0||graph.plan(surface,foot.point,ground,{x,graph.surfaces[ground].a.y},
                                   ability(pos,o)).steps.empty())release("没有回程 · 松开触手");
        }
    }
    if(foot.interior!=Interior::None||interiorActing()||inquiry.rest>0||inquiry.cooldown>0||
       std::abs(inquiry.load)+std::abs(inquiry.velocity)>.0001)
        feel(dt,graph,expressive&&o.autonomous);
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
        if(s.retiring||!s.hwnd||!valid(s.kind,o)||s.length()<.72*h)continue;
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
            if(vy<0||s.kind!=Kind::Shelf||std::abs(x-at.x)<.045*h||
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

bool Ride::catchInterior(Placement& pos,const Snapshot& scene,const Graph& graph,const Options& o,
                         const Placement* companion){
    if(!o.enabled||bound||pos.projected()||pos.dragging()||pos.thrown()||pos.clingSide()||
       pos.grounded()||std::hypot(pos.vx(),pos.vy())>1.55*pos.height())return false;
    const Point start{double(pos.x()),double(pos.y())};
    const double size=pos.height();
    const Surface* edge=nullptr;
    Point contact{};
    double best=1e10;
    for(const auto& s:graph.surfaces){
        if(s.retiring||!s.host||!valid(s.kind,o)||s.display<0||s.display>=int(scene.displays.size())||
           (o.avoidFullscreen&&scene.displays[s.display].fullscreen))continue;
        // Releasing with the lower half already straddling a card misses
        // the ordinary falling sweep. Settle only where the centre itself
        // is over a confirmed visible shelf. Never pull across a gutter.
        if(s.kind==Kind::Shelf&&s.interior==Interior::Card){
            const double below=start.y+.505*size-s.a.y;
            if(below<-.01*size||below>.52*size||s.length()<.60*size||
               start.x<s.a.x||start.x>s.b.x||s.a.y-size<scene.displays[s.display].work.top)continue;
            Point at{start.x,s.a.y};
            auto c=center(s.kind,at,size);
            if(companion&&distance(c,{double(companion->x()),double(companion->y())})<
                .47*(size+companion->height()))continue;
            if(std::abs(below)<best){edge=&s;contact=at;best=std::abs(below);}
            continue;
        }
        const bool lip=s.kind==Kind::Under;
        if(!zy||(!lip&&s.kind!=Kind::Left&&s.kind!=Kind::Right))continue;
        auto at=clampPoint(s,start);
        const double normal=lip?start.y-at.y:(start.x-at.x)*(s.kind==Kind::Left?-1:1);
        if(normal<(lip?.44:.49)*size||normal>.735*size||!roomForGrip(scene,s,at,size))continue;
        const auto c=center(s.kind,at,size);
        if(companion&&distance(c,{double(companion->x()),double(companion->y())})<
           .80*size+.58*companion->height())continue;
        const double score=distance(start,c);
        if(score<best){edge=&s;contact=at;best=score;}
    }
    if(!edge)return false;
    const bool lip=edge->kind==Kind::Under;
    cancel(pos);h=pos.height();x=start.x;y=start.y;vx=pos.vx();vy=pos.vy();
    g=20.*h*o.gravity*.01;bound=freefall=true;hit=airTime=0;
    foot=pin(scene,*edge,contact);
    const bool settling=edge->kind==Kind::Shelf;
    grip={foot,{x-contact.x,y-contact.y},{vx,vy},0,settling?.185:lip?.525:.355,0,true};
    reason=settling?"轻放 · 落稳":lip?"摸到下沿 · 翻身抓紧":"摸到侧沿 · 贴住";
    publish(pos);
    return true;
}

bool Ride::recover(double dt,const Snapshot& scene,const Graph& graph,const Options& o){
    const auto prev=grip.pin.point;
    auto letGo=[&](){
        if(grip.manual)unwind=turn;
        grip={};alert=0;reason="支点失效 · 松开";return false;
    };
    bool sliding=false;
    int j=resolve(grip.pin,scene,graph,&sliding);
    const bool settling=grip.manual&&grip.pin.kind==Kind::Shelf;
    if(j<0||!valid(grip.pin.kind,o)||(!sliding&&distance(prev,grip.pin.point)>.6*h)||
       (grip.manual&&!settling&&!roomForGrip(scene,graph.surfaces[j],grip.pin.point,h)))return letGo();
    const auto& s=graph.surfaces[j];
    const auto base=grip.pin.point;
    const bool left=grip.offset.x<0;
    Point end=base;
    if(!settling){
        if(zy)end.y=std::min(end.y+(grip.manual?.065:.36)*h,s.b.y);
        else end.x+=left?.285*h:-.285*h;
    }
    if(distance(end,clampPoint(s,end))>.01)return letGo();
    const auto c=center(s.kind,end,h);
    const auto& d=scene.displays[s.display];
    if(!d.work.contains(c.x,c.y)||c.y-.5*h<d.work.top||c.y+.5*h>d.work.bottom||
       (d.fullscreen&&o.avoidFullscreen))return letGo();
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
    if(grip.manual&&!settling){
        // The outer native lobe is wider than the upright body. Move the
        // centre around its support as the hem rolls into contact. The
        // projected radius comes from the lobe centres in octopus.cpp.
        const double a=angle(s.kind),delta=turn-a;
        const double tangent=std::abs(std::sin(delta));
        const double lobe=.5*(.914*tangent+.585*std::cos(delta)+.408);
        // The pad spreads when taking load. Reserve this thickness, then
        // smoothly give it back as the second pad plants on the same line.
        const double spread=s.kind==Kind::Under?
            .036*tangent*tangent+.055*pulse(u,.52,.71,.94):
            .021*tangent*tangent+.042*pulse(u,.52,.66,.895);
        // First lean the crown against the strip. The rolling contact
        // transfers to the leading pad at about a third of the half turn.
        const bool lip=s.kind==Kind::Under;
        const double crown=lip?.505-.049*smooth(turn/.42)+.049*smooth((turn-.47)/.59):.505;
        const double radius=h*std::max(crown,lobe+spread);
        const double current=(base.x-x)*std::sin(a)+(base.y-y)*std::cos(a);
        const double extra=(radius-current)*(radius>current?smooth(u/.167):
                                             lip?smooth(u/.25)*smooth((.55-u)/.14):0);
        x-=std::sin(a)*extra;y-=std::cos(a)*extra;
        if(s.kind==Kind::Under)x+=.092*h*std::sin(pi*k);
    }
    handAt=base;if(!zy)brace=smooth(grip.elapsed/.087);
    if(dt>0){vx=(x-beforeX)/dt;vy=(y-beforeY)/dt;}
    if(u>=1){
        const bool gentle=grip.manual;
        attach(j,end,scene,graph);
        if(gentle)perch=2.18;else ++saves;
        hit=gentle?.78:2.;hold=.23;look=1;age=0;retry=.7;slide=zy&&vertical(s.kind)?(gentle?.32:1):0;
        reason=settling?"轻放 · 落稳":zy?"吸附 · 抓稳":"绿球撑回窗台";
    }
    return true;
}

void Ride::hand(OrbPoint& orb,const Pose* pose)const{
    if(zy)return;
    const auto& q=inquiry;
    if(probe>0||(q.peek>0&&q.peek<1.37)){
        const double w=probe>0?pulse(probe,.04,.55,1.02):pulse(q.peek,.20,.70,1.37)*smooth(q.fade);
        const double side=probe>0?probeSide:q.side;
        // Swing round the near side rather than through the fruit.
        orb.x+=float((side*1.14-orb.x)*w);
        orb.z+=float((.72-orb.z)*w+2.8*w*(1-w));
        orb.y+=float(((probe>0?.24:1.53)-orb.y)*w);
    }
    if(h<=0)return;
    if(q.t>0){
        // Bring the hand around the fruit instead of interpolating through
        // it. Unwrap the angle as the normal orbit crosses its rear seam.
        const double a=std::atan2(orb.z,q.side*orb.x);
        q.bearing+=std::remainder(a-q.bearing,2*pi);
        const double t=q.t,u=smooth((t-.03)/.59)*smooth((1.71-t)/.63)*smooth(q.fade);
        const double roll=pulse(t,.68,.92,1.16);
        const double aim=.47-.13*roll,reach=1.22+.155*roll;
        // On a front crossing, clear the brow before descending. Reserve
        // the upper arc for the front only; a rear approach stays low.
        const double v=u+.89*u*(1-u)*smooth((q.bearing-.7)/1.3);
        const double bearing=q.bearing+(aim-q.bearing)*v;
        const double radius=(1-u)*std::hypot(orb.x,orb.z)+u*reach;
        const double dx=pose?pose->bend+.52*pose->sway:0.;
        const double dy=pose?1.25*pose->stretch+2*pose->lift:0.;
        // Account for the deformation applied by the vertex shader so the
        // ball rolls on the very same line that supports the plum.
        orb.x=float(q.side*radius*std::cos(bearing)-dx*u);
        orb.z=float(radius*std::sin(bearing));
        const double y=(1-u)*orb.y+u*(-1.01+orbRadius*(1+(pose?pose->orbPulse:0))-dy)
                   +.26*std::sin(pi*u)+.06*pulse(t,.62,.68,.75);
        const double high=smooth(u/.18)*smooth((.94-u)/.38)*smooth((q.bearing-.60)/.95);
        orb.y=float(y+std::max(0.,.665-y)*high);
    }
    if(brace<=0)return;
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

// Track a real broken support. Follow the companion's fall and release
// the lean on the actual landing, including an early catch on another lip.
bool Ride::witnessFall(double dt,const Ride& other,const Placement& peer,bool quiet){
    auto& q=inquiry;
    const bool idle=bound&&foot.host&&!flight()&&!routing()&&!reroute&&!quiet;
    const bool start=idle&&other.freefall&&other.alert>0&&other.airTime<.16&&
        other.foot.host==foot.host&&q.settle<=0&&std::hypot(x-other.x,y-other.y)<3.15*(h+other.h);
    if(start){
        q.watching={other.x,other.y};q.concern=1.4;q.settle=5.5;
        q.lookAway();q.pending=false;reason="看着同伴落地";
    }
    q.settle=std::max(0.,q.settle-dt);
    if(q.concern<=0)return false;
    if(!idle)q.concern=std::min({q.concern,.36,(1.4-q.concern)*1.42});
    else{
        const double follow=-std::expm1(-17*dt);
        q.watching=mix(q.watching,{double(peer.x()),double(peer.y())},follow);
        if(!other.freefall&&q.concern<1.10)q.concern=std::min(q.concern,.56);
    }
    q.concern=std::max(0.,q.concern-dt);
    return start;
}

float Ride::conceal()const{
    if(!bound||flight()||foot.interior!=Interior::Card||foot.kind!=Kind::Shelf||inquiry.peek<=0)return 0;
    const double t=inquiry.peek;
    // Duck, show the eyes briefly, draw back, then climb all the way up.
    // Even at the lowest point the crown remains visible and clickable.
    const double duck=.65*smooth((t-.13)/.46)*smooth((2.26-t)/.55);
    const double eyes=.31*smooth((t-.76)/.30)*smooth((1.60-t)/.28);
    return float((duck-eyes*(1-smooth(inquiry.shy)))*smooth(inquiry.fade));
}

void Ride::inquiryPose(Pose& p)const{
    const auto& q=inquiry;
    const float load=float(q.load);
    p.stretch-=load*(zy?.080f:.058f);
    p.eyeOpen-=std::max(0.f,load)*.19f;
    if(zy){
        p.lag-=.29f*load;
        p.tapLeft-=.3f*std::abs(load);p.tapRight-=.27f*std::abs(load);
    }else p.orbAngle+=.18f*load;
    if(foot.interior==Interior::Card&&foot.kind==Kind::Shelf){
        const float moving=float(std::clamp(-cardLag,-1.,1.));
        const float up=std::max(0.f,moving);
        // Look in the last sustained direction. After a genuine reversal,
        // a smaller second glance checks the other end of the travelled path.
        const float direction=-float(afterScroll.direction);
        const float check=float(pulse(confirm,.15,.43,.69));
        const float back=afterScroll.reversed?float(pulse(confirm,.015,.145,.275)):0;
        const float glance=direction*(check-.45f*back);
        p.gazeY+=.66f*glance-.64f*up;
        p.pitch+=.14f*glance-.09f*moving;
        p.eyeOpen+=.16f*check-.075f*back;
        if(zy){
            p.stretch-=.062f*up;
            p.tapLeft-=.39f*up;p.tapRight-=.28f*up;p.lag+=.28f*moving;
            const float lead=float(pulse(confirm,.20,.39,.60));
            const float trail=float(pulse(confirm,.025,.23,.44));
            (direction>0?p.tapLeft:p.tapRight)+=.45f*lead-.13f*trail;
            (direction>0?p.tapRight:p.tapLeft)+=.31f*trail-.14f*lead;
            p.stretch+=.025f*(lead-.65f*trail);
        }else{
            const float follow=float(pulse(confirm,.055,.30,.58));
            p.orbAngle+=.46f*moving+.33f*direction*(follow-.35f*back);
            p.orbRadius+=.10f*std::abs(moving);p.orbPulse+=.085f*check;
        }
    }
    if(zy&&q.signalling>0){
        const float pat=float(pulse(q.signalling,.38,.53,.69)+pulse(q.signalling,.04,.20,.35));
        const bool left=q.friendAt.x<x;
        (left?p.tapLeft:p.tapRight)+=.91f*pat;
        (left?p.tapRight:p.tapLeft)-=.42f*pat;
        p.lag-=.29f*pat;p.stretch-=.046f*pat;
    }
    studies.balance(p,zy,q.t>0?1.f-float(smooth(q.fade)):1.f);
    if(q.peek>0){
        const double t=q.peek;
        auto beat=[&](double a,double b,double c){return float(pulse(t,a,b,c)*smooth(q.fade));};
        const float down=beat(0,.23,.55),rise=beat(.73,1.02,1.49),push=beat(1.62,1.85,2.12);
        const float settle=beat(2.10,2.24,peekDuration),side=float(q.side);
        const float glance=side*(beat(.67,1.04,1.34)-beat(1.15,1.40,1.66));
        p.gazeX+=.84f*glance;p.gazeY+=.49f*rise-.65f*down;
        p.yaw+=.28f*glance;p.bend+=.074f*glance;
        p.stretch+=.065f*rise+.044f*push-.092f*down-.066f*settle;
        p.eyeOpen+=.23f*rise-.56f*down-.35f*settle;
        if(zy){
            (side<0?p.tapLeft:p.tapRight)+=.67f*push-.47f*down;
            (side<0?p.tapRight:p.tapLeft)+=.55f*rise-.46f*push;
            p.lag+=.29f*down-.23f*push;
            const float shy=float(smooth(q.shy));
            p.eyeOpen*=1-.9f*shy;p.stretch-=.05f*shy;p.bend-=.07f*side*shy;
        }else{
            p.orbAngle+=side*(.36f*down-.47f*push);
            p.orbRadius-=.11f*float(conceal());
        }
    }
    if(q.t>0){
        const double t=q.t;
        auto beat=[&](double a,double b,double c){return float(pulse(t,a,b,c)*smooth(q.fade));};
        const float lean=beat(0,.54,1.53),side=float(q.side);
        p.gazeX+=side*.74f*lean;p.gazeY-=.58f*lean;
        if(zy){
            // Feel the seam with the leading fold. The opposite lobe takes
            // the weight before each lift. All motion uses the native skirt.
            const float tryGrip=beat(.12,.35,.58),holdGrip=beat(.49,.63,.88);
            const float trade=beat(.70,.91,1.11),settle=beat(1.03,1.17,1.50);
            float& lead=q.side>0?p.tapRight:p.tapLeft;
            float& trail=q.side>0?p.tapLeft:p.tapRight;
            lead+=.92f*tryGrip-.61f*holdGrip-.47f*trade;
            trail+=.71f*trade-.49f*tryGrip-.46f*settle;
            p.bend+=side*(.095f*holdGrip-.053f*tryGrip+.035f*settle);
            p.lag+=.29f*tryGrip-.25f*holdGrip+.19f*trade;
            p.stretch+=.044f*tryGrip-.067f*holdGrip+.03f*trade-.047f*settle;
            p.eyeOpen+=.15f*tryGrip-.27f*settle;
        }else{
            const float test=beat(.42,.63,.81),reach=beat(.66,.92,1.44);
            p.yaw+=side*(.20f*lean+.14f*reach);
            p.bend+=side*(.039f*test+.064f*reach);
            p.pitch-=.105f*lean;p.stretch-=.044f*test+.025f*reach;
            p.orbPulse-=.067f*test;p.eyeOpen+=.11f*lean-.16f*test;
        }
        RailStudies::add(p,zy,q.motif,float(t),side,float(smooth(q.fade)));
    }
    if(q.courtesy>0&&q.concern<=0){
        // Tuck in before passing the cursor. The screen-space bearing is
        // re-evaluated through the stride, even on the opposite wall.
        const double dx=q.cursorAt.x-x,dy=y-q.cursorAt.y;
        const double d=std::max(.30*h,std::hypot(dx,dy));
        const float nx=float((dx*std::cos(turn)+dy*std::sin(turn))/d);
        const float ny=float((dy*std::cos(turn)-dx*std::sin(turn))/d);
        const float gather=float(pulse(q.courtesy,.87,1.13,1.24));
        const float check=float(pulse(q.courtesy,0,.19,.35));
        const float u=float(smooth((1.24-q.courtesy)/.15)*smooth(q.courtesy/.26));
        p.gazeX+=(nx-p.gazeX)*(.54f*u+.35f*check);
        p.gazeY+=(ny-p.gazeY)*(.54f*u+.35f*check);
        p.bend+=nx*(.05f*check-.07f*gather);
        p.stretch-=.074f*gather;
        p.eyeOpen+=.17f*gather-.23f*check;
        if(zy){
            p.lag+=.24f*gather;
            p.tapLeft+=(.09f+.55f*nx)*gather;
            p.tapRight+=(.09f-.55f*nx)*gather;
        }else{
            p.orbAngle-=nx*.27f*u;
            p.orbRadius-=.064f*u;
        }
    }
    if(q.concern>0){
        const double dx=q.watching.x-x,dy=y-q.watching.y;
        const double dist=std::max(.55*h,std::hypot(dx,dy));
        const float near=float((dx*std::cos(turn)+dy*std::sin(turn))/dist);
        const float down=float((dy*std::cos(turn)-dx*std::sin(turn))/dist);
        const float u=float(smooth((1.4-q.concern)/.25)*smooth(q.concern/.36));
        const float flinch=float(pulse(q.concern,.99,1.23,1.4))*u;
        p.gazeX+=(near-p.gazeX)*u;p.gazeY+=(down-p.gazeY)*u;
        p.pitch+=.18f*u*down;p.yaw+=.33f*u*near;
        p.bend+=.109f*u*near;p.eyeOpen+=.35f*flinch-.19f*float(pulse(q.concern,.14,.28,.41));
        p.stretch+=.072f*flinch-.048f*u;
        if(zy){
            (near<0?p.tapLeft:p.tapRight)+=.69f*u;
            (near<0?p.tapRight:p.tapLeft)-=.58f*u;p.lag-=.31f*flinch;
        }else{p.orbAngle+=.48f*near*u;p.orbRadius+=.09f*flinch;}
    }else if(q.ack>0){
        const double dx=q.friendAt.x-x,dy=y-q.friendAt.y;
        const auto dist=std::max(.5*h,std::hypot(dx,dy));
        const float across=float((dx*std::cos(turn)+dy*std::sin(turn))/dist);
        const float up=float((dy*std::cos(turn)-dx*std::sin(turn))/dist);
        const float sign=across<0?-1.f:1.f;
        const float u=float(smooth((1.04-q.ack)/.20)*smooth(q.ack/.20));
        const float nod=float(pulse(q.ack,.18,.48,.78));
        p.gazeX+=(.84f*across-p.gazeX)*u;
        p.yaw+=.19f*across*u;
        if(q.answer>0){
            // Success: zy relaxes the skirt, the plum answers with a small
            // nod. Offset by the response delay rather than a shared loop.
            p.stretch-=.060f*nod;p.pitch-=.115f*nod;
            p.eyeOpen*=1-.86f*nod;p.curl-=.88f*nod;
            if(zy){p.lag+=.23f*nod;p.bend+=sign*.049f*nod;}
            else {p.orbPulse+=.10f*nod;p.orbAngle+=.19f*u;}
        }else if(zy){
            // No safe way back: keep the opposite short fold on the rail.
            const float wave=float(pulse(q.ack,.15,.57,.96));
            (sign<0?p.tapLeft:p.tapRight)+=.95f*wave;
            (sign<0?p.tapRight:p.tapLeft)-=.61f*wave;
            p.bend-=sign*.085f*wave;p.gazeY+=.79f*up*u;
            p.pitch+=.16f*wave*up;p.lag-=.22f*nod;
        }else{
            p.gazeY+=.72f*up*u;p.pitch+=.14f*up*u;
            p.eyeOpen*=1-.44f*nod;p.orbRadius-=.061f*u;
        }
    }
    if(q.glance>0&&q.concern<=0){
        // A companion is in world space. Rotate the gaze into local space
        // before blending; a sideways octopus has a different up vector.
        const double dx=q.friendAt.x-x,dy=y-q.friendAt.y;
        const double d=std::max(.5*h,std::hypot(dx,dy));
        const float u=float(smooth(q.glance/.24)*smooth((1.25-q.glance)/.22));
        const float nx=float((dx*std::cos(turn)+dy*std::sin(turn))/d);
        const float ny=float((dy*std::cos(turn)-dx*std::sin(turn))/d);
        p.gazeX+=(nx-p.gazeX)*u;p.gazeY+=(ny-p.gazeY)*u;
        p.yaw+=.21f*nx*u;p.bend+=.059f*nx*u;p.eyeOpen+=.13f*u;
        if(zy)(nx<0?p.tapLeft:p.tapRight)+=.71f*float(pulse(q.glance,.24,.64,1.06));
        else p.orbAngle+=.29f*u*ny;
    }
}

// Sweep against visible horizontal fragments only on descent. No window
// interior is treated as solid, so a body can pass the sill on its way up.
void Ride::falling(double dt,const Snapshot& scene,const Graph& graph,const Options& o){
    g=(zy?20.:22.)*h*o.gravity*.01;
    double turnTime=.39;
    if(std::abs(unwind)>.001&&airTime<turnTime&&g>0){
        // A second strip directly below can intercept the roll. Fold in
        // time for its first contact, without changing the fall itself.
        for(const auto& edge:graph.surfaces){
            if(!horizontal(edge.kind)||edge.display!=foot.display)continue;
            const double gap=edge.a.y-.505*h-y;
            if(gap<0)continue;
            const double t=(std::sqrt(vy*vy+2*g*gap)-vy)/g;
            if(t+airTime>=turnTime)continue;
            const auto at=x+vx*(-std::expm1(-.42*t)/.42);
            if(at>=edge.a.x&&at<=edge.b.x)turnTime=std::max(.14,t+airTime);
        }
    }
    while(dt>1e-7&&freefall){
        const double t=std::min(1./120,dt);dt-=t;airTime+=t;
        if(alert>0){
            alert=std::max(0.,alert-t);
            if(grab(scene,graph,o)){recover(t+dt,scene,graph,o);return;}
        }
        const double prevY=y,prevX=x;
        if(std::abs(unwind)>.001)turn=std::copysign(std::min(std::abs(turn),
            std::abs(unwind)*(1-smooth(airTime/turnTime))),unwind);
        else turn*=std::exp(-t*9);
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
            if(s.retiring||!horizontal(s.kind)||s.display!=display||line>y||line>=best)continue;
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
    if(probe>0){
        const float probeWeight=float(pulse(probe,.05,.56,1.02));
        p.gazeX+=float(probeSide)*.78f*probeWeight;
        p.bend+=float(probeSide)*.09f*probeWeight;
        p.eyeOpen+=.21f*probeWeight;
    }
    if(!bound)return;
    if(returnLook>0&&!routing()){
        const float glance=float(-probeSide*pulse(returnLook,.04,.57,1.12));
        p.yaw+=.39f*glance;p.gazeX+=.81f*glance;p.bend+=.075f*glance;
    }
    if(zy&&unload>0&&!gripping()&&!flight()){
        const float flop=float(pulse(unload,.015,.74,1.08));
        p.stretch-=.13f*flop;p.eyeOpen*=1-.82f*flop;p.lag+=.24f*flop;
    }
    const float weight=float(std::clamp(balance,-1.,1.));
    p.bend+=weight*(zy?.115f:.062f);
    p.roll+=weight*(zy?.068f:.125f);
    p.gazeX-=weight*.57f;
    if(foot.interior==Interior::None)p.stretch-=float(.042*std::min(1.,std::abs(carryY)/(7*h)));
    if(escaping){p.gazeX+=vx<0?-.52f:.52f;p.gazeY-=.24f;}
    if(watch>0){
        p.gazeX+=float(std::clamp((peerX-x)/h,-.72,.72)*smooth(watch/.25));
        p.gazeY-=float(.78*smooth(watch/.25));p.pitch-=.13f;
    }
    if(grip.manual&&grip.duration&&grip.pin.kind==Kind::Shelf){
        float settle=float(std::sin(pi*grip.elapsed/grip.duration));
        p.stretch-=(zy?.085f:.065f)*settle;
        p.gazeY-=.51f*settle;
        if(zy)p.tapLeft=p.tapRight=-.36f*settle;
    }else if(grip.manual&&grip.duration){
        const double u=grip.elapsed/grip.duration;
        const float reach=float(pulse(u,.02,.35,.73)),latch=float(pulse(u,.46,.78,1));
        const float side=grip.pin.kind==Kind::Right?-1:1;
        float& front=side>0?p.tapRight:p.tapLeft;
        float& back=side>0?p.tapLeft:p.tapRight;
        front-=.49f*latch;back+=.72f*reach-.43f*latch;
        p.bend+=side*(.051f*reach-.046f*latch);
        p.stretch-=.055f*reach+.032f*latch;
        p.eyeOpen+=.22f*reach-.19f*latch;
        p.lag+=.28f*reach-.19f*latch;p.gazeY+=.57f*reach;
    }else if(alert>0||grip.duration){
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
        const float warning=letGo>0?float(smooth((.46-letGo)/.42)):0.f;
        if(!routing()&&(fatigue>.34||letGo>0)){
            const float strain=float(smooth((fatigue-.34)/.43));
            const float sag=std::max(warning,float(smooth((fatigue-.77)/.22)));
            const float trade=float(std::sin(changeGrip))*strain;
            p.tapLeft+=.60f*trade-.25f*sag;
            p.tapRight-=.60f*trade+.25f*sag;
            p.lag+=.23f*trade+.21f*sag;
            p.stretch+=.083f*sag;
            p.gazeY-=float(.87*std::cos(turn))*sag;
            p.eyeOpen-=.31f*strain-.21f*sag;
        }
        if(move()==2){
            const float test=float(pulse(elapsed,.01,.12,.26));
            (turn<0?p.tapRight:p.tapLeft)+=.71f*test;
            p.bend+=float(std::sin(turn))*.073f*test;
        }
        const float gripLoad=float(std::clamp(std::abs(carryX)/(5*h)+slide,0.,1.));
        p.tapLeft+=.32f*gripLoad;p.tapRight+=.36f*gripLoad;
        p.bend+=float(.038*slide*std::sin(turn));
        p.lag=std::clamp(p.lag+.40f*pull*weight+.17f*gripLoad,-1.f,1.f);
        p.stretch+=strength*(-.038f+.039f*pull*pace);
        p.bend-=.021f*weight*float(std::cos(stride-.37));
        p.gazeX=std::clamp(float(-std::sin(turn)*(vy/h*.55+(!routing()?.8*std::max(double(warning),smooth((fatigue-.77)/.22)):0.))+std::cos(turn)*vx/h*.44),-1.f,1.f);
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
    }else if(move()==4&&hold>0&&(!routing()||!frontDrop(path[cursor]))){
        const float peek=float(std::sin(pi*std::min(1.,hold/dropPause)));
        p.pitch-=.17f*peek;
        p.gazeX-=float(std::sin(turn))*.75f*peek;
        p.gazeY-=float(std::cos(turn))*.75f*peek;
    }
    if(zy&&routing()&&vertical(foot.kind)&&(move()==1||move()==4)){
        const bool rolling=move()==4;
        const size_t next=cursor+(rolling?0:1);
        if(next<path.size()&&path[next].move==Move::Drop){
            // Transfer load to the lower pad. Keep the wide skirt above
            // the floor even on the last half-stride before release.
            const float s=float(std::abs(std::sin(turn))),c=float(std::cos(turn));
            const float tuck=2*s*c;
            const float down=.501f+.172f*s+tuck*(.162f*s+.012f-.052f*c);
            p.lift+=std::max(0.f,down-float((path[next].end.y-y)/h));
            if(rolling){
                // The loaded outer lobe swings around the corner rather
                // than through it. Offsets affect only the soft body;
                // the physical support and the flight arc stay intact.
                const float reach=.5f*(.914f*c+.585f*s+.408f)+.035f*c*c+.055f*tuck;
                const float clear=float(smooth(std::abs(turn)/.51)*smooth((.42-(y-foot.point.y)/h)/.35));
                p.sway-=std::copysign(std::max(0.f,reach-.505f)*clear,float(turn));
                (turn>0?p.tapLeft:p.tapRight)+=.44f*tuck;
                (turn>0?p.tapRight:p.tapLeft)-=.49f*tuck;
                p.stretch-=.064f*tuck;p.lag+=.16f*tuck;
            }
        }
    }
    if(move()==3&&elapsed>0){
        const float launch=float(smooth(elapsed/.052)*(1-smooth((elapsed-.052)/.123)));
        p.stretch+=.087f*launch-.032f*float(1-smooth(elapsed/.042));
        p.gazeX+=.37f*float(std::tanh(vx/h));
    }
    // Tip over the front of a horizontal rail, with no fictitious sideways
    // velocity. The fruit leads with its orbiting hand. zy alternates
    // pressure across the native hem before letting both sides go.
    const bool queued=routing()&&frontDrop(path[cursor]);
    const double contact=hold-(queued?dropPause:0.);
    const bool over=queued&&contact<=0;
    const bool landing=cursor>0&&contact>0&&horizontal(foot.kind)&&frontDrop(path[cursor-1]);
    if(over||landing){
        const float loaded=over?float(smooth(1-hold/dropPause)):1.f;
        const float f=over?float(smooth(elapsed/path[cursor].duration)):1.f;
        const float recover=landing?float(smooth(1-contact/(routing()?.135:.12))):0.f;
        const float lean=loaded*(1-recover);
        const float press=float(pulse(loaded,0,.68,1));
        const float land=float(pulse(recover,0,.36,1));
        p.pitch-=(zy?.115f+.156f*f:.18f+.287f*f)*lean;
        p.gazeY-=.73f*lean*(1-.85f*f);
        p.stretch+=.047f*std::sin(float(pi)*f)-(zy?.093f:.072f)*press-.054f*land;
        p.eyeOpen+=.12f*lean-.26f*land;
        if(zy){
            p.tapLeft+=.38f*press-.24f*land;
            p.tapRight+=.39f*float(pulse(f,0,.25,.85))-.27f*press;
            p.lag+=.22f*lean-.33f*land;
        }else{
            p.orbAngle-=.38f*lean*(1-.6f*f);
            p.orbRadius+=.065f*press-.036f*land;
        }
    }
    if(routing()&&goal.interior!=Interior::None&&cursor+1==path.size()&&move()!=2){
        // Read the last body-length of the approach in contact space. Look
        // for the ledge before touching it, without steering in midair.
        const auto& step=path[cursor];
        const auto aim=center(goal.kind,step.end,h);
        const auto distanceLeft=distance(aim,{x,y})/h;
        const auto interest=float(pulse(distanceLeft,0.,.61,2.4)*smooth(elapsed/.12));
        if(interest>0){
            const double dx=step.end.x-x,dy=y-step.end.y;
            const auto d=std::max(.5*h,std::hypot(dx,dy));
            p.gazeX+=(float((dx*std::cos(turn)+dy*std::sin(turn))/d)-p.gazeX)*interest;
            p.gazeY+=(float((dy*std::cos(turn)-dx*std::sin(turn))/d)-p.gazeY)*interest;
            p.eyeOpen+=.115f*interest;
            if(!zy)p.orbRadius-=.10f*interest;
        }
    }
    p.stretch+=float(.043*tilt*std::sin(22*(.11-(landing?contact:hold))));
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
    if(interiorActing())inquiryPose(p);
}

// Bridge legacy drag/throw motion into terrain physics without claiming a
// scripted jump belonging to Friendship, a prop, or a pointer performance.
void Ride::catchShelf(Placement& p,double oldX,double oldY,const Snapshot& scene,
                      const Graph& graph,const Options& o){
    if(bound||p.dragging()||p.clingSide()||p.projected()||!o.enabled||p.vy()<0||p.y()<oldY)return;
    const double r=.505*p.height(),dy=p.y()-oldY;
    int candidate=-1; double first=1e12;
    for(int i=0;i<int(graph.surfaces.size());++i){
        const auto& s=graph.surfaces[i];if(s.retiring||s.kind!=Kind::Shelf)continue;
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

