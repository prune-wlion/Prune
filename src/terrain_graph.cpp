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
        out.push_back({w.hwnd,w.generation,display,kind,p,q,!horizontal(kind),{}});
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

void contact(Graph& graph, int i, int j) {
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

void Graph::build(const Snapshot& snapshot) {
    surfaces.clear();
    occluded.clear();
    links.clear();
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
                for (size_t j=0; j<z; ++j) {
                    if (!windows[j].occludes) continue;
                    const auto m=windows[j].rect;
                    if (wall && sample>=m.left && sample<m.right) masks.emplace_back(m.top,m.bottom);
                    if (!wall && sample>=m.top && sample<m.bottom) masks.emplace_back(m.left,m.right);
                }
                split(*this,i,w,k,line,lo,hi,masks);
            };
            edge(Kind::Shelf,r.top);
            edge(Kind::Left,r.left);
            edge(Kind::Right,r.right);
            edge(Kind::Under,r.bottom);
        }
    }
    for (int i=0; i<int(surfaces.size()); ++i)
        for (int j=i+1; j<int(surfaces.size()); ++j) contact(*this,i,j);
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
    std::vector<int> levels;
    std::vector<Step> edges;
    std::vector<std::vector<int>> outgoing;

    Planner(const Graph& g, const std::vector<Box>& boxes, const Ability& a)
        :graph(g),surfaces(g.surfaces),screens(boxes),pet(a),
         radius(.505*a.height),fatigue(1-std::clamp(a.energy,0.,1.)),outgoing(surfaces.size()) {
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
        outgoing[e.from].push_back(int(edges.size()));
        edges.push_back(e);
    }
    void pair(Step e) {
        if (!same(project(e.from,e.start),e.start) || !same(project(e.to,e.end),e.end)) return;
        add(e);
        add({e.move,e.to,e.from,e.end,e.start});
    }

    // Solve the descending root for every one-way platform. A time sample
    // loop could miss a narrow intervening ledge or an airborne return to
    // the takeoff platform.
    bool clearArc(Point a, Point b, double up, double time, int origin, int destination) const {
        if (origin!=destination) {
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
        for (auto it=first;it!=levels.end();++it) {
            const auto& s=surfaces[*it];
            if (s.a.y-radius>b.y) break;
            if (s.a.x>std::max(a.x,b.x) || s.b.x<std::min(a.x,b.x)) continue;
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
        const int ceiling=std::max(screens[origin].top,screens[destination].top);
        const double rise=a.y-b.y,g=pet.gravity;
        const double travel=std::abs(a.x-b.x)/std::min(6*pet.height,3*pet.speed);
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
        const double up=std::min(maxUp,std::sqrt(2*g*(std::max(0.,rise)+.45*pet.height)));
        const double time=std::max(travel,(up+std::sqrt(std::max(0.,up*up-2*g*rise)))/g);
        if (time<=0) return;
        const double launch=rise/time+.5*g*time;
        if (launch>maxUp+1e-6 || !clearArc(a,b,launch,time,origin,destination)) return;
        add({Move::Jump,i,j,p,q,time,launch>pet.jump+1e-6});
    }

    void platforms(int i, int j, Point start, Point goal) {
        const auto& a=surfaces[i];
        const auto& b=surfaces[j];
        if (a.a.y==b.a.y && a.b.x>=b.a.x && b.b.x>=a.a.x) return;
        const bool seam=a.display!=b.display;
        if (seam) {
            const auto l=screens[a.display],r=screens[b.display];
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

    void wall(int i, int j) {
        const auto& a=surfaces[i];
        const auto& b=surfaces[j];
        const double dir=normalX(b.kind), x=b.a.x+dir*radius, y=a.a.y-radius;
        if (spans[i].has(x) && spans[j].has(y)) {
            pair({Move::Corner,i,j,{x,a.a.y},{b.a.x,y}});
            return;
        }
        if (!b.hwnd || spans[j].lo>=y) return;
        auto takeoff=landing(i);
        if (!takeoff.valid()) return;
        const double px=takeoff.near(x);
        if ((px-x)*dir<0) return;
        Point ground{px,a.a.y}, grab{b.a.x,std::min(y,spans[j].hi)};
        flight(i,ground,j,grab);
        flight(j,grab,i,ground,false);
    }

    void indexLevels(){
        // Keep even the smallest fragments in the collision index. Restrict
        // each sweep to the band between the apex and the landing point.
        for (int i=0;i<int(surfaces.size());++i)
            if (horizontal(surfaces[i].kind)) levels.push_back(i);
        std::sort(levels.begin(),levels.end(),[&](int a,int b){return surfaces[a].a.y<surfaces[b].a.y;});
    }
    void connect(Point start, Point goal) {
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
            if (a.kind==Kind::Under && e.start.y!=b.b.y)
                pair({Move::Corner,e.from,e.to,{b.a.x+normalX(b.kind)*radius,a.a.y},{b.a.x,a.a.y+radius}});
            else if (a.kind==Kind::Under || e.start.y==b.a.y) pair(e);
        }
        // Two staggered walls can be gripped simultaneously by adjacent
        // lobes. Never span an occluded strip of the same window.
        if(pet.zy&&pet.sides)for(int i=0;i<int(surfaces.size());++i){
            const auto& a=surfaces[i];
            if(!a.hwnd||!vertical(a.kind)||!spans[i].valid())continue;
            for(int j=0;j<int(surfaces.size());++j){
                const auto& b=surfaces[j];
                if(a.kind!=b.kind||a.hwnd==b.hwnd||a.display!=b.display||!spans[j].valid())continue;
                const double dy=b.a.y-a.b.y,dx=std::abs(b.a.x-a.b.x);
                if(dy<0||dy+dx<.01||dy+dx>.40*pet.height||dx>.17*pet.height)continue;
                const bool blocked=std::any_of(graph.occluded.begin(),graph.occluded.end(),[&](const Surface& m){
                    return m.kind==a.kind&&m.display==a.display&&std::abs(m.a.x-a.a.x)<.18*pet.height
                        &&m.b.y>a.b.y&&m.a.y<b.a.y;
                });
                if(!blocked)pair({Move::Climb,i,j,a.b,b.a});
            }
        }
        indexLevels();
        for (int i:levels) {
            if (!spans[i].valid()) continue;
            for (int j=0; j<int(surfaces.size()); ++j) {
                if (i==j || !spans[j].valid()) continue;
                if (horizontal(surfaces[j].kind)) platforms(i,j,start,goal);
                else if (vertical(surfaces[j].kind) && surfaces[i].display==surfaces[j].display) wall(i,j);
            }
        }
    }

    Step along(int i, Point a, Point b) const {
        return {horizontal(surfaces[i].kind) ? Move::Walk : Move::Climb,i,i,a,b};
    }
    double cost(const Step& step) const {
        const double length=distance(step.start,step.end);
        switch (step.move) {
        case Move::Walk: return length/pet.speed;
        case Move::Climb: return length/pet.climb*(1+.55*fatigue);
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
        connect(start,goal);
        // Dijkstra states retain the arrival contact. Entering the same
        // platform from its two ends has different onward walking costs.
        const int source=int(edges.size());
        edges.push_back(along(from,start,start));
        const double infinity=std::numeric_limits<double>::infinity();
        std::vector<double> best(edges.size(),infinity);
        std::vector<int> parent(edges.size(),-1);
        using Entry=std::pair<double,int>;
        std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> pending;
        best[source]=0;
        pending.emplace(0,source);
        int finish=-1;
        double total=infinity;
        while (!pending.empty()) {
            auto [weight,id]=pending.top();
            pending.pop();
            if (weight>=total) break;
            if (weight!=best[id]) continue;
            const auto& prev=edges[id];
            if (prev.to==to) {
                const double finalCost=weight+cost(along(to,prev.end,goal));
                if (finalCost<total) { finish=id; total=finalCost; }
                continue;
            }
            for (int next:outgoing[prev.to]) {
                const auto& e=edges[next];
                if (e.to==prev.from) continue;
                const double trial=weight+cost(along(prev.to,prev.end,e.start))+cost(e);
                if (trial>=best[next]) continue;
                parent[next]=id;
                best[next]=trial;
                pending.emplace(trial,next);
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
    choices.indexLevels();
    for(int j:choices.levels){
        const auto& s=surfaces[j];
        if(j==from||!s.hwnd||s.hwnd==surfaces[from].hwnd||
           !choices.spans[j].valid()||s.length()<1.25*pet.height)continue;
        choices.platforms(from,j,foot,{(s.a.x+s.b.x)*.5,s.a.y});
    }
    return std::move(choices.edges);
}

Route Graph::plan(int from, Point start, int to, Point goal, const Ability& ability) const {
    const int count=int(surfaces.size());
    if (from<0 || from>=count || to<0 || to>=count || ability.height<=0 || ability.speed<=0 ||
        ability.gravity<=0 || !std::isfinite(start.x) || !std::isfinite(start.y) ||
        !std::isfinite(goal.x) || !std::isfinite(goal.y)) return {{},0,"invalid"};
    if (!enabled(surfaces[from].kind,ability) || !enabled(surfaces[to].kind,ability)) return {{},0,"disabled"};
    Planner planner(*this,bounds_,ability);
    if (!planner.spans[from].valid() || !planner.spans[to].valid()) return {{},0,"clearance"};
    return planner.search(from,start,to,goal);
}
}
