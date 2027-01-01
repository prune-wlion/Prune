#include "terrain_graph.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>
#include <utility>

namespace prune::terrain {
namespace {
bool valid(Box r) { return r.left<r.right && r.top<r.bottom; }

Box available(const Display& d) {
    Box r=d.screen;
    if (d.autoHide) return r;
    if (valid(d.work)) {
        r.left=std::max(r.left,d.work.left);
        r.top=std::max(r.top,d.work.top);
        r.right=std::min(r.right,d.work.right);
        r.bottom=std::min(r.bottom,d.work.bottom);
    }
    const auto bar=d.taskbar;
    if (valid(bar) && bar.left<=r.left && bar.right>=r.right) {
        if (bar.bottom>=r.bottom && bar.top>r.top) r.bottom=std::min(r.bottom,bar.top);
        if (bar.top<=r.top && bar.bottom<r.bottom) r.top=std::max(r.top,bar.bottom);
    } else if (valid(bar) && bar.top<=r.top && bar.bottom>=r.bottom) {
        if (bar.left<=r.left && bar.right<r.right) r.left=std::max(r.left,bar.right);
        if (bar.right>=r.right && bar.left>r.left) r.right=std::min(r.right,bar.left);
    }
    return r;
}

// Split an edge once at the union of the Z-ordered masks. The samples on
// right/bottom edges lie one pixel inside the exclusive Win32 rectangle.
using Interval=std::pair<int,int>;
void split(Graph& graph, int display, const WindowInfo& w, Kind kind, int line,
           int lo, int hi, std::vector<Interval>& masks) {
    const bool wall=vertical(kind);
    auto emit=[&](int a, int b, bool hidden) {
        if (a>=b) return;
        Point p{double(a),double(line)}, q{double(b),double(line)};
        if (wall) { std::swap(p.x,p.y); std::swap(q.x,q.y); }
        auto& out=hidden ? graph.occluded : graph.surfaces;
        // Never turn a sliver exposed by another window into a foothold.
        if (!hidden && w.interior!=Interior::None && b-a<24) return;
        out.push_back({w.hwnd,w.generation,display,kind,p,q,!horizontal(kind),{},w.interior,w.host,w.retiring});
    };
    std::sort(masks.begin(),masks.end());
    int first=lo,last=lo;
    for (auto [a,b]:masks) {
        a=std::max(a,lo); b=std::min(b,hi);
        if (a>=b) continue;
        if (a>last) {
            emit(first,last,true);
            emit(last,a,false);
            first=a;
        }
        last=std::max(last,b);
    }
    emit(first,last,true);
    emit(last,hi,false);
}

bool same(Point p, Point q) { return p.x==q.x && p.y==q.y; }
double normalX(Kind k) { return k==Kind::Left || k==Kind::ScreenRight ? -1 : 1; }

// Sweep each visible internal rail downwards. Every x belongs to at most
// one landing. Even a sliver too short to stand on consumes its interval,
// so a path can never skip it and claim a second layer of support.
void descentLanes(Graph& graph,int from,const Snapshot& scene){
    const auto& rail=graph.surfaces[from];
    if(rail.kind!=Kind::Shelf||!rail.host||rail.interior==Interior::None)return;
    struct Layer { int id; double top,left,right; };
    std::vector<Layer> layers;
    auto mask=[&](Box b){
        if(b.bottom>rail.a.y&&b.left<rail.b.x&&b.right>rail.a.x)
            layers.push_back({-1,double(b.top),double(b.left),double(b.right)});
    };
    bool live=false;
    for(const auto& w:scene.windows){
        if(w.hwnd==rail.host){live=w.eligible;break;}
        if(w.hwnd==rail.hwnd){for(auto b:w.masks)mask(b);}
        else if(w.occludes&&!w.eligible)mask(w.rect);
    }
    if(!live)return;
    for(int j=0;j<int(graph.surfaces.size());++j){
        const auto& s=graph.surfaces[j];
        if(j==from||s.display!=rail.display||!horizontal(s.kind)||s.a.y<rail.a.y||
           s.a.x>=rail.b.x||s.b.x<=rail.a.x)continue;
        if(s.a.y==rail.a.y&&s.interior!=Interior::None)continue;
        layers.push_back({s.a.y==rail.a.y?-1:j,s.a.y,s.a.x,s.b.x});
    }
    std::sort(layers.begin(),layers.end(),[](const Layer& a,const Layer& b){
        return a.top!=b.top?a.top<b.top:a.id<b.id;
    });
    std::vector<std::pair<double,double>> open{{rail.a.x,rail.b.x}},next;
    for(const auto& l:layers){
        next.clear();
        for(auto [left,right]:open){
            const double lo=std::max(l.left,left),hi=std::min(l.right,right);
            if(lo>=hi){next.emplace_back(left,right);continue;}
            if(l.id>=0)graph.descents.push_back({from,l.id,lo,hi});
            if(lo>left)next.emplace_back(left,lo);
            if(hi<right)next.emplace_back(hi,right);
        }
        open.swap(next);
        if(open.empty())break;
    }
}

// A thin vertical divider can end at the same physical corner as a
// horizontal divider even when their accessibility tokens differ. Allow
// rolling around the thickness of a shared edge, never across empty space.
bool joint(const Surface& rail,const Surface& wall,Point end,const Snapshot& scene){
    if(!rail.host||rail.host!=wall.host||rail.hwnd==wall.hwnd||
       rail.display!=wall.display||rail.interior==Interior::None||
       wall.interior==Interior::None)return false;
    const double thickness=std::clamp(scene.displays[rail.display].dpi/48.,2.,5.);
    const double dx=(wall.a.x-end.x)*normalX(wall.kind);
    if(dx<0||wall.a.y<end.y||std::hypot(dx,wall.a.y-end.y)>thickness)return false;
    const bool left=wall.kind==Kind::Left;
    auto masks=[&](Box b){
        return b.left<=std::max(end.x,wall.a.x)&&b.right>std::min(end.x,wall.a.x)&&
               b.top<=wall.a.y&&b.bottom>end.y;
    };
    bool top=false,side=false;
    for(const auto& w:scene.windows){
        if(w.hwnd==rail.host)return w.eligible&&top&&side;
        if(w.hwnd==rail.hwnd||w.hwnd==wall.hwnd){
            if(std::any_of(w.masks.begin(),w.masks.end(),masks))return false;
            if(w.hwnd==rail.hwnd)
                top=w.generation==rail.generation&&(left?w.rect.left:w.rect.right)==end.x&&
                    wall.a.y<=w.rect.bottom;
            else side=w.generation==wall.generation&&w.rect.top==wall.a.y&&
                      w.rect.left<=end.x&&w.rect.right>=end.x;
        }else if(w.occludes&&masks(w.rect))return false;
    }
    return false;
}

void contact(Graph& graph, int i, int j,const Snapshot& scene) {
    if (vertical(graph.surfaces[i].kind) && !vertical(graph.surfaces[j].kind)) std::swap(i,j);
    auto& a=graph.surfaces[i];
    auto& b=graph.surfaces[j];
    Point p;
    Move move;
    if (vertical(a.kind)==vertical(b.kind)) {
        if (a.kind!=b.kind && !(horizontal(a.kind)&&horizontal(b.kind))) return;
        if (same(a.b,b.a)) p=a.b;
        else if (same(a.a,b.b)) p=a.a;
        else return;
        move=horizontal(a.kind) ? Move::Walk : Move::Climb;
    } else {
        if(a.kind==Kind::Shelf&&a.host&&a.host==b.host&&a.a.y<=b.a.y){
            const Point end=b.kind==Kind::Left?a.a:a.b;
            if(joint(a,b,end,scene)){
                a.adjacent.push_back(j);b.adjacent.push_back(i);
                graph.links.push_back({Move::Corner,i,j,end,b.a,0,false,true});
                graph.links.push_back({Move::Corner,j,i,b.a,end,0,false,true});
                return;
            }
        }
        // Reach from an exterior side round the thin frame to the *actual*
        // end of an internal lip. Never bridge a cut made by another window.
        if(a.kind==Kind::Under&&(a.interior==Interior::Toolbar||a.interior==Interior::Marked)&&a.host&&
           b.hwnd==a.host&&b.interior==Interior::None&&a.display==b.display&&
           a.a.y>b.a.y&&a.a.y<b.b.y){
            const bool left=b.kind==Kind::Left;
            const Point end=left?a.a:a.b;
            const double gap=(b.a.x-end.x)*(left?-1.:1.);
            if(gap<0||gap>std::clamp(scene.displays[a.display].dpi/32.,2.,9.))return;
            bool real=false;
            for(auto& w:scene.windows){
                if(w.hwnd==a.hwnd&&w.generation==a.generation){
                    real=(left?w.rect.left:w.rect.right)==end.x;
                    break;
                }
                if(w.occludes&&w.rect.top<=end.y&&w.rect.bottom>=end.y&&
                   w.rect.right>std::min(end.x,b.a.x)&&w.rect.left<std::max(end.x,b.a.x))return;
            }
            if(!real)return;
            const Point wall{b.a.x,end.y};
            a.adjacent.push_back(j);b.adjacent.push_back(i);
            graph.links.push_back({Move::Corner,i,j,end,wall,0,false,true});
            graph.links.push_back({Move::Corner,j,i,wall,end,0,false,true});
            return;
        }
        p={b.a.x,a.a.y};
        if (p.x<a.a.x || p.x>a.b.x || p.y<b.a.y || p.y>b.b.y) return;
        // Only a real window corner can be rounded outside its frame.
        // Interior turns (e.g. floor to screen wall) need room on the wall's free side.
        const bool outside=a.kind==Kind::Under ? p.y==b.b.y : p.y==b.a.y;
        if (outside) {
            if (!a.hwnd || a.hwnd!=b.hwnd || (normalX(b.kind)<0 ? p.x!=a.a.x : p.x!=a.b.x)) return;
        } else if (normalX(b.kind)<0 ? p.x==a.a.x : p.x==a.b.x) return;
        move=Move::Corner;
    }
    a.adjacent.push_back(j);
    b.adjacent.push_back(i);
    graph.links.push_back({move,i,j,p,p});
    graph.links.push_back({move,j,i,p,p});
}
}

bool Graph::stacked(int upper,int lower)const{
    if(upper<0||lower<0||upper==lower||std::max(upper,lower)>=int(monitors_.size()))return false;
    const auto& a=monitors_[upper];
    const auto& b=monitors_[lower];
    return !a.fullscreen&&!b.fullscreen&&a.screen.bottom==b.screen.top&&
           std::min(a.work.right,b.work.right)>std::max(a.work.left,b.work.left);
}
double Graph::scale(int from,int to)const{
    return double(std::max(1,monitors_[to].dpi))/std::max(1,monitors_[from].dpi);
}
void Graph::build(const Snapshot& snapshot) {
    monitors_=snapshot.displays;
    surfaces.clear();
    occluded.clear();
    links.clear();
    descents.clear();
    bounds_.clear();
    for (const auto& d:snapshot.displays) bounds_.push_back(available(d));
    std::vector<Interval> masks;
    for (int i=0; i<int(bounds_.size()); ++i) {
        const auto area=bounds_[i];
        if (!valid(area)) continue;
        masks.clear();
        split(*this,i,{},Kind::Floor,area.bottom,area.left,area.right,masks);
        if (snapshot.displays[i].fullscreen) continue;
        for (Kind k:{Kind::ScreenLeft,Kind::ScreenRight}) {
            const int x=k==Kind::ScreenLeft ? area.left : area.right;
            masks.clear();
            for (const auto& next:bounds_) {
                if ((k==Kind::ScreenLeft ? next.right : next.left)==x)
                    masks.emplace_back(next.top,next.bottom);
            }
            split(*this,i,{},k,x,area.top,area.bottom,masks);
        }
        const auto& windows=snapshot.windows;
        for (size_t z=0; z<windows.size(); ++z) {
            const auto& w=windows[z];
            const auto r=w.rect;
            if (!w.eligible || !valid(r)) continue;
            auto edge=[&](Kind k, int line) {
                const bool wall=vertical(k);
                if (line<=(wall ? area.left : area.top) || line>=(wall ? area.right : area.bottom)) return;
                const int lo=wall ? std::max(area.top,r.top) : std::max(area.left,r.left);
                const int hi=wall ? std::min(area.bottom,r.bottom) : std::min(area.right,r.right);
                if (lo>=hi) return;
                const int sample=line-(k==Kind::Right || k==Kind::Under);
                masks.clear();
                auto mask=[&](Box m) {
                    if (wall && sample>=m.left && sample<m.right) masks.emplace_back(m.top,m.bottom);
                    if (!wall && sample>=m.top && sample<m.bottom) masks.emplace_back(m.left,m.right);
                };
                for (size_t j=0; j<z; ++j) if(windows[j].occludes)mask(windows[j].rect);
                for (const auto& m:w.masks)mask(m);
                split(*this,i,w,k,line,lo,hi,masks);
            };
            const bool outer=w.interior==Interior::None;
            if(outer || (w.edges&Rail))edge(Kind::Shelf,r.top);
            if(outer || (w.edges&West))edge(Kind::Left,r.left);
            if(outer || (w.edges&East))edge(Kind::Right,r.right);
            if(outer || (w.edges&Lip))edge(Kind::Under,r.bottom);
        }
    }
    for (int i=0; i<int(surfaces.size()); ++i){
        descentLanes(*this,i,snapshot);
        for (int j=i+1; j<int(surfaces.size()); ++j) contact(*this,i,j,snapshot);
    }
}

namespace {
struct Span {
    double lo=1,hi=0;
    bool valid() const { return hi>=lo; }
    bool has(double x) const { return x>=lo && x<=hi; }
    double near(double x) const { return std::clamp(x,lo,hi); }
};

bool enabled(Kind kind, const Ability& a) {
    if (horizontal(kind)) return true;
    if (!a.zy || a.climb<=0) return false;
    if (kind==Kind::Under) return a.underside;
    return (kind==Kind::Left || kind==Kind::Right) ? a.sides : a.screen;
}

// Surface endpoints stay in physical pixels. Only the body and its margins
// scale with the actor. A display seam can be crossed without a dead strip.
Span clearance(const Surface& s, const std::vector<Box>& screens, double r) {
    auto b=screens[s.display];
    if (vertical(s.kind)) {
        const double x=s.a.x+normalX(s.kind)*2*r;
        if (x<b.left || x>b.right) return {};
        return {std::max(s.a.y,b.top+r),std::min(s.b.y,b.bottom-r)};
    }
    const double y=s.a.y+(s.kind==Kind::Under ? 2*r : -2*r);
    if (y<b.top || y>b.bottom) return {};
    double left=b.left+r,right=b.right-r;
    for (auto other:screens) {
        if (std::min(y,s.a.y)<other.top || std::max(y,s.a.y)>other.bottom) continue;
        if (other.right==b.left) left=b.left;
        if (other.left==b.right) right=b.right;
    }
    return {std::max(s.a.x,left),std::min(s.b.x,right)};
}

double distance(Point a, Point b) { return std::abs(a.x-b.x)+std::abs(a.y-b.y); }

struct Planner {
    const Graph& graph;
    const std::vector<Surface>& surfaces;
    const std::vector<Box>& screens;
    const Ability& pet;
    const double radius, fatigue;
    std::vector<Span> spans;
    std::vector<int> levels,walls;
    std::vector<Step> edges;
    std::vector<std::vector<int>> outgoing;

    Planner(const Graph& g, const std::vector<Box>& boxes, const Ability& a)
        :graph(g),surfaces(g.surfaces),screens(boxes),pet(a),
         radius(.505*a.height),fatigue(1-std::clamp(a.energy,0.,1.)),outgoing(surfaces.size()) {
        spans.reserve(surfaces.size());
        for (auto& s:surfaces) {
            if (!enabled(s.kind,a) || s.length()<radius*.7) spans.push_back({});
            else spans.push_back(clearance(s,screens,radius));
        }
    }
    Point project(int i, Point p) const {
        const auto& s=surfaces[i];
        if (vertical(s.kind)) return {s.a.x,spans[i].near(p.y)};
        return {spans[i].near(p.x),s.a.y};
    }
    Point center(int i, Point p) const {
        Kind kind=surfaces[i].kind;
        if (vertical(kind)) p.x+=normalX(kind)*radius;
        else p.y+=kind==Kind::Under ? radius : -radius;
        return p;
    }
    Span landing(int i, bool seam=false) const {
        const auto& s=surfaces[i];
        const double margin=seam ? radius : s.kind==Kind::Floor ? 0 : .32*pet.height;
        return {std::max(spans[i].lo,s.a.x+margin),std::min(spans[i].hi,s.b.x-margin)};
    }
    void add(Step e) {
        if(surfaces[e.to].retiring)return;
        outgoing[e.from].push_back(int(edges.size()));
        edges.push_back(e);
    }
    void pair(Step e) {
        if (!same(project(e.from,e.start),e.start) || !same(project(e.to,e.end),e.end)) return;
        add(e);
        add({e.move,e.to,e.from,e.end,e.start,0,false,e.lipTurn});
    }

    // Solve the descending root for every one-way platform. A time sample
    // loop could miss a narrow intervening ledge or an airborne return to
    // the takeoff platform.
    bool clearArc(Point a, Point b, double up, double time, int origin, int destination) const {
        if (origin!=destination&&!graph.stacked(origin,destination)&&!graph.stacked(destination,origin)) {
            // The bottom of a monitor can be above the next monitor's
            // taskbar. Clear the higher work-area edge before crossing.
            const auto src=screens[origin], dst=screens[destination];
            const double x=src.right==dst.left ? src.right : src.left;
            if (a.x==b.x) return false;
            const double t=time*(x-a.x)/(b.x-a.x);
            const double foot=a.y-up*t+.5*pet.gravity*t*t+radius;
            if (t<0 || t>time || foot>std::min(src.bottom,dst.bottom)+1e-6) return false;
        }
        const double peak=a.y+radius-up*up/(2*pet.gravity);
        auto first=std::lower_bound(levels.begin(),levels.end(),peak-1e-6,
            [&](int id,double y){return surfaces[id].a.y<y;});
        const double left=std::min(a.x,b.x),right=std::max(a.x,b.x);
        for (auto it=first;it!=levels.end();++it) {
            const auto& s=surfaces[*it];
            // All edges at the intended touchdown time are equivalent.
            if (s.a.y-radius>=b.y-1e-9) break;
            if (s.a.x>right || s.b.x<left) continue;
            const double disc=up*up+2*pet.gravity*(s.a.y-radius-a.y);
            if (disc<0) continue;
            const double t=(up+std::sqrt(disc))/pet.gravity;
            if (t<1e-6 || t>=time-1e-6) continue;
            const double x=a.x+(b.x-a.x)*t/time;
            if (x>=s.a.x && x<=s.b.x) return false;
        }
        return true;
    }
    void flight(int i, Point p, int j, Point q, bool allowJump=true) {
        const Point a=center(i,p), b=center(j,q);
        const int origin=surfaces[i].display, destination=surfaces[j].display;
        const bool stacked=graph.stacked(origin,destination)||graph.stacked(destination,origin);
        const int ceiling=stacked?std::min(screens[origin].top,screens[destination].top):
                                  std::max(screens[origin].top,screens[destination].top);
        const double rise=a.y-b.y,g=pet.gravity;
        const double travel=std::abs(a.x-b.x)/std::min(6*pet.height,3*pet.speed);
        // Reject impossible candidates before constructing their arcs.
        // Past the apex at maximum launch speed, the earliest horizontal
        // arrival already gives an upper bound on the reachable height.
        const double limit=allowJump?pet.jump*(pet.lever&&!pet.zy?1.115:1.):0.;
        if(2*g*rise>limit*limit+1e-5||
           (travel*g>limit&&rise>(limit-.5*g*travel)*travel+1e-6))return;
        if (rise<0) {
            const double fall=std::sqrt(-2*rise/g);
            if (a.y-radius>=ceiling && fall>=travel && clearArc(a,b,0,fall,origin,destination)) {
                add({Move::Drop,i,j,p,q,fall});
                return;
            }
        }
        if (!allowJump || pet.energy<.08 || pet.jump<=0) return;
        const double headroom=std::max(0.,a.y-radius-ceiling);
        // A rested plum can preload the orb against a real, supported
        // launch point. The extra impulse still has to clear the very
        // same ceilings and intervening ledges as an ordinary flight.
        const auto& src=surfaces[i];
        const bool push=pet.lever&&!pet.zy&&pet.energy>=.38&&horizontal(src.kind)
            &&src.length()>=pet.height && p.x>=src.a.x && p.x<=src.b.x;
        const double maxUp=std::min(pet.jump*(push?1.115:1.),std::sqrt(2*g*headroom));
        if (maxUp<=0 || maxUp*maxUp<2*g*rise) return;
        auto jump=[&](double spare){
            const double up=std::min(maxUp,std::sqrt(2*g*(std::max(0.,rise)+spare*pet.height)));
            const double time=std::max(travel,(up+std::sqrt(std::max(0.,up*up-2*g*rise)))/g);
            if(time<=0)return false;
            const double launch=rise/time+.5*g*time;
            if(launch>maxUp+1e-6||!clearArc(a,b,launch,time,origin,destination))return false;
            add({Move::Jump,i,j,p,q,time,launch>pet.jump+1e-6});
            return true;
        };
        // On closely stacked inner rails a full arc can be intercepted
        // by the next strip. Try a softer launch, swept against every sill.
        if(!jump(.45)&&rise>0&&surfaces[j].host&&horizontal(surfaces[j].kind))jump(.09);
    }

    void platforms(int i, int j, Point start, Point goal) {
        const auto& a=surfaces[i];
        const auto& b=surfaces[j];
        if (a.a.y==b.a.y && a.b.x>=b.a.x && b.b.x>=a.a.x) return;
        const bool seam=a.display!=b.display;
        if (seam) {
            const auto l=screens[a.display],r=screens[b.display];
            const bool down=graph.stacked(a.display,b.display);
            if(down||graph.stacked(b.display,a.display)){
                if((down?a:b).kind!=Kind::Floor||!spans[i].valid()||!spans[j].valid())return;
                const double margin=radius*std::max(1.,graph.scale(a.display,b.display));
                if(b.a.y-2*margin<r.top||a.a.y-2*radius<l.top)return;
                const Span channel{std::max(a.a.x,b.a.x)+margin,std::min(a.b.x,b.b.x)-margin};
                if(!channel.valid())return;
                // A straight downward transfer uses an exposed one-way floor,
                // never encounters hidden desktop pixels or skips lower ledges.
                // Refuse a one-way expedition if the reverse impulse is impossible.
                const double dy=std::abs(b.a.y-a.a.y);
                const double impulse=pet.jump*((pet.lever&&!pet.zy&&pet.energy>=.38)?1.115:1.);
                if(2*pet.gravity*dy>impulse*impulse*std::min(1.,graph.scale(a.display,b.display)))return;
                const double x=channel.near(down?start.x:goal.x);
                flight(i,{x,a.a.y},j,{x,b.a.y},!down);
                return;
            }
            if (l.right!=r.left && r.right!=l.left) return;
            if (std::min(l.bottom,r.bottom)-std::max(l.top,r.top)<2*radius) return;
        }
        const auto src=landing(i,seam), dst=landing(j,seam);
        if (!dst.valid()) return;
        if (a.a.y<b.a.y) {
            // A drop starts at a genuine exposed end and travels outward.
            for (int sign:{-1,1}) {
                double x=sign<0 ? a.a.x : a.b.x;
                if (!spans[i].has(x)) continue;
                const double target=dst.near(x+sign*radius);
                if ((target-x)*sign<=0) continue;
                const bool continues=std::any_of(a.adjacent.begin(),a.adjacent.end(),[&](int id) {
                    const auto& s=surfaces[id];
                    return horizontal(s.kind) && (sign<0 ? s.b.x==x : s.a.x==x);
                });
                if (!continues) flight(i,{x,a.a.y},j,{target,b.a.y});
            }
            return;
        }
        if (!src.valid()) return;
        if (src.hi<dst.lo || dst.hi<src.lo) {
            const bool right=src.hi<dst.lo;
            flight(i,{right ? src.hi : src.lo,a.a.y},j,{right ? dst.lo : dst.hi,b.a.y});
            return;
        }
        if (a.a.y==b.a.y) return;
        const Span overlap{std::max(src.lo,dst.lo),std::min(src.hi,dst.hi)};
        std::array<double,4> options{overlap.lo,overlap.hi,overlap.near(start.x),overlap.near(goal.x)};
        std::sort(options.begin(),options.end());
        for (size_t n=0;n<options.size();++n)
            if (!n || options[n]!=options[n-1]) flight(i,{options[n],a.a.y},j,{options[n],b.a.y});
    }

    void wall(int i, int j,bool leavingWall) {
        const auto& a=surfaces[i];
        const auto& b=surfaces[j];
        const double dir=normalX(b.kind), x=b.a.x+dir*radius, y=a.a.y-radius;
        if (spans[i].has(x) && spans[j].has(y)) {
            if(leavingWall)add({Move::Corner,j,i,{b.a.x,y},{x,a.a.y}});
            else add({Move::Corner,i,j,{x,a.a.y},{b.a.x,y}});
            return;
        }
        if (!b.hwnd || spans[j].lo>=y) return;
        auto takeoff=landing(i);
        if (!takeoff.valid()) return;
        const double px=takeoff.near(x);
        if ((px-x)*dir<0) return;
        Point ground{px,a.a.y}, grab{b.a.x,std::min(y,spans[j].hi)};
        if(leavingWall)flight(j,grab,i,ground,false);
        else flight(i,ground,j,grab);
    }

    void indexLevels(){
        // Keep even the smallest fragments in the collision index. Restrict
        // each sweep to the band between the apex and the landing point.
        for (int i=0;i<int(surfaces.size());++i){
            if (horizontal(surfaces[i].kind)) levels.push_back(i);
            else if(vertical(surfaces[i].kind)&&spans[i].valid())walls.push_back(i);
        }
        std::sort(levels.begin(),levels.end(),[&](int a,int b){return surfaces[a].a.y<surfaces[b].a.y;});
    }
    void connect(Point start) {
        indexLevels();
        for(const auto& lane:graph.descents){
            const int i=lane.from,j=lane.to;
            if(!spans[i].valid()||!spans[j].valid())continue;
            const auto src=spans[i],dst=landing(j);
            const Span safe{std::max({src.lo,dst.lo,lane.left+1}),
                            std::min({src.hi,dst.hi,lane.right-1})};
            if(!safe.valid())continue;
            const double x=safe.near(start.x);
            flight(i,{x,surfaces[i].a.y},j,{x,surfaces[j].a.y},false);
        }
        // External turns pivot about one point. For internal turns both
        // contacts are a radius away from the corner and the center stays put.
        for (auto e:graph.links) {
            if (!spans[e.from].valid() || !spans[e.to].valid()) continue;
            if (e.move!=Move::Corner) {
                if (e.from<e.to) pair(e);
                continue;
            }
            const auto& a=surfaces[e.from];
            const auto& b=surfaces[e.to];
            if (vertical(a.kind)) continue;
            if(e.lipTurn){
                if(pet.zy&&pet.sides&&(a.kind!=Kind::Under||pet.underside)&&
                   distance(e.start,e.end)<=.15*pet.height&&
                   b.b.y-e.end.y>=radius&&spans[e.from].hi-spans[e.from].lo>=1.6*radius)pair(e);
                continue;
            }
            if (a.kind==Kind::Under && e.start.y!=b.b.y)
                pair({Move::Corner,e.from,e.to,{b.a.x+normalX(b.kind)*radius,a.a.y},{b.a.x,a.a.y+radius}});
            else if (a.kind==Kind::Under || e.start.y==b.a.y) pair(e);
        }
    }
    // Only construct expensive ballistic links for surfaces reached by
    // this search. An unrelated window must not cost a full path search.
    void expand(int i,Point start,Point goal) {
        const auto& source=surfaces[i];
        if(vertical(source.kind)){
            for(int j:levels)if(spans[j].valid()&&surfaces[j].display==source.display)
                wall(j,i,true);
            // Adjacent native pads can span a small stagger, never an
            // occluded strip of their own window.
            if(!source.hwnd||!pet.sides)return;
            for(int j:walls){
                const auto& target=surfaces[j];
                if(source.kind!=target.kind||source.hwnd==target.hwnd||
                   source.display!=target.display)continue;
                const bool down=source.a.y<target.a.y;
                const auto& a=down?source:target;
                const auto& b=down?target:source;
                const double dy=b.a.y-a.b.y,dx=std::abs(b.a.x-a.b.x);
                if(dy<0||dy+dx<.01||dy+dx>.40*pet.height||dx>.17*pet.height)continue;
                const bool blocked=std::any_of(graph.occluded.begin(),graph.occluded.end(),[&](const Surface& m){
                    return m.kind==a.kind&&m.display==a.display&&std::abs(m.a.x-a.a.x)<.18*pet.height
                        &&m.b.y>a.b.y&&m.a.y<b.a.y;
                });
                if(!blocked&&same(project(down?i:j,a.b),a.b)&&same(project(down?j:i,b.a),b.a))
                    add({Move::Climb,i,j,down?a.b:b.a,down?b.a:a.b});
            }
            return;
        }
        if(!horizontal(source.kind))return;
        const double push=pet.jump*(pet.lever&&!pet.zy?1.115:1.);
        const double reach=push*push/(2*pet.gravity);
        for(int j:levels)if(i!=j&&spans[j].valid()&&source.a.y-surfaces[j].a.y<=reach+1e-6)
            platforms(i,j,start,goal);
        for(int j:walls)if(surfaces[j].display==source.display)wall(i,j,false);
    }

    Step along(int i, Point a, Point b) const {
        return {horizontal(surfaces[i].kind) ? Move::Walk : Move::Climb,i,i,a,b};
    }
    double cost(const Step& step) const {
        const double length=distance(step.start,step.end);
        switch (step.move) {
        case Move::Walk: return length/travelSpeed(surfaces[step.from],pet);
        case Move::Climb: return length/travelSpeed(surfaces[step.from],pet)*(1+.55*fatigue);
        case Move::Corner: return .32+.2*fatigue;
        case Move::Drop: return step.duration+.18;
        case Move::Jump: return step.duration+.35+.9*fatigue+(step.lever?.33:0.);
        }
        return 0;
    }

    Route search(int from, Point start, int to, Point goal) {
        start=project(from,start);
        goal=project(to,goal);
        if (from==to) {
            Step step=along(from,start,goal);
            return {{step},cost(step),{}};
        }
        connect(start);
        std::vector<bool> expanded(surfaces.size());
        // Retain the arrival contact. Entering the same platform from
        // its two ends has different onward costs. The A* estimate uses
        // the fastest possible sideways or rising speed, no penalties.
        const auto aim=center(to,goal);
        const double across=std::max({3.2*pet.height,1.38*pet.speed,
                                      std::min(6*pet.height,3*pet.speed),1.22*pet.climb});
        const double up=std::max({3.2*pet.height,1.22*pet.climb,1.115*pet.jump});
        auto estimate=[&](const Step& e){
            const auto at=center(e.to,e.end);
            return std::max(std::abs(aim.x-at.x)/across,(at.y-aim.y)/up);
        };
        const int source=int(edges.size());
        edges.push_back(along(from,start,start));
        const double infinity=std::numeric_limits<double>::infinity();
        std::vector<double> best(edges.size(),infinity);
        std::vector<int> parent(edges.size(),-1);
        using Entry=std::pair<double,int>;
        std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> pending;
        best[source]=0;
        pending.emplace(estimate(edges[source]),source);
        int finish=-1;
        double total=infinity;
        while (!pending.empty()) {
            auto [lower,id]=pending.top();
            pending.pop();
            if (lower>=total) break;
            const double weight=best[id];
            const Step prev=edges[id]; // expanding a surface may reallocate edges
            if (lower!=weight+estimate(prev)) continue;
            if (prev.to==to) {
                const double finalCost=weight+cost(along(to,prev.end,goal));
                if (finalCost<total) { finish=id; total=finalCost; }
                continue;
            }
            if(!expanded[prev.to]){
                expand(prev.to,start,goal);
                expanded[prev.to]=true;
                best.resize(edges.size(),infinity);
                parent.resize(edges.size(),-1);
            }
            for (int next:outgoing[prev.to]) {
                const auto& e=edges[next];
                if (e.to==prev.from) continue;
                const double trial=weight+cost(along(prev.to,prev.end,e.start))+cost(e);
                if (trial>=best[next]) continue;
                parent[next]=id;
                best[next]=trial;
                pending.emplace(trial+estimate(e),next);
            }
        }
        if (finish<0) return {{},0,pet.energy<.08 ? "energy" : "unreachable"};
        Route result;
        result.cost=total;
        for (int id=finish; id>=0; id=parent[id]) {
            const auto& e=edges[id];
            if (!same(goal,e.end)) result.steps.push_back(along(e.to,e.end,goal));
            if (id!=source) result.steps.push_back(e);
            goal=e.start;
        }
        std::reverse(result.steps.begin(),result.steps.end());
        return result;
    }
};
}

std::vector<Step> Graph::exits(int from,Point foot,const Ability& pet)const{
    if(from<0||from>=int(surfaces.size())||!horizontal(surfaces[from].kind)||
       pet.height<=0||pet.gravity<=0||pet.speed<=0)return {};
    Planner choices(*this,bounds_,pet);
    if(!choices.spans[from].valid())return {};
    choices.connect(foot);
    if(pet.zy)for(int j:choices.walls)
        if(surfaces[j].hwnd&&surfaces[j].display==surfaces[from].display)
            choices.wall(from,j,false);
    std::vector<Step> exits;
    for(auto id:choices.outgoing[from]){
        auto e=choices.edges[id];
        if(e.move==Move::Walk||e.move==Move::Corner)exits.push_back(e);
    }
    choices.edges.clear();
    for(int j:choices.levels){
        const auto& s=surfaces[j];
        if(j==from||!s.hwnd||s.hwnd==surfaces[from].hwnd||
           !choices.spans[j].valid()||s.length()<1.25*pet.height)continue;
        choices.platforms(from,j,foot,{(s.a.x+s.b.x)*.5,s.a.y});
    }
    exits.insert(exits.end(),choices.edges.begin(),choices.edges.end());
    return exits;
}

Route Graph::plan(int from, Point start, int to, Point goal, const Ability& ability) const {
    const int count=int(surfaces.size());
    if (from<0 || from>=count || to<0 || to>=count || ability.height<=0 || ability.speed<=0 ||
        ability.gravity<=0 || !std::isfinite(start.x) || !std::isfinite(start.y) ||
        !std::isfinite(goal.x) || !std::isfinite(goal.y)) return {{},0,"invalid"};
    if (surfaces[to].retiring&&from!=to)return {{},0,"retiring"};
    if (!enabled(surfaces[from].kind,ability) || !enabled(surfaces[to].kind,ability)) return {{},0,"disabled"};
    Planner planner(*this,bounds_,ability);
    if (!planner.spans[from].valid() || !planner.spans[to].valid()) return {{},0,"clearance"};
    return planner.search(from,start,to,goal);
}
}
