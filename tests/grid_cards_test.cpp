// Never give the detector the actual cell pitch, number of rows, DOM or app.
// Sample procedurally painted content at the production sparse resolution.
#include "contrast_edges.h"
#include "interior_terrain.h"
#include "playground.h"
#include <cassert>
#include <cstdio>
#include <set>

using namespace prune;
using namespace prune::terrain;
using namespace contrast;

namespace {
struct Board {
    int dpi=96,columns=6,rows=4,gutter=7,caption=48,radius=9,offset=0;
    int tile=198,rise=112,phase=0;
    bool dark=false;
    Box pet{},covered{};
    int w()const{return 89+columns*(tile+gutter);}
    int h()const{return 114+rows*(rise+caption);}
    Box rect(int i,int j)const{
        const int left=32+phase+i*(tile+gutter);
        const int top=98-offset+j*(rise+caption);
        return {left,top,left+tile,top+rise};
    }
    Pixel paint(int x,int y)const{
        const Pixel paper=dark?0x17181a:0xffffff;
        if(covered.contains(x,y))return paper;
        const int i=(x-phase-32)/(tile+gutter),j=(y-98+offset)/(rise+caption);
        if(i<0||j<0||i>=columns||j>=rows)return paper;
        auto r=rect(i,j);
        if(y>=r.bottom+8&&y<r.bottom+caption-16&&x>=r.left&&x<r.right-25&&
           (x-r.left)%14<3&&(y-r.bottom)%17<10)return 0x727884;
        if(!r.contains(x,y))return paper;
        int dx=std::max(0,radius-std::min(x-r.left,r.right-1-x));
        int dy=std::max(0,radius-std::min(y-r.top,r.bottom-1-y));
        if(dx*dx+dy*dy>radius*radius)return paper;
        if(y>=r.bottom-14)return 0x31323f;
        unsigned q=unsigned(x)*9417521u^unsigned(y+offset)*374761393u;
        q=(q^(q>>13))*1274126177u;
        return (q&0x9f9f9f)+0x303030;
    }
    InteriorFrame frame()const{
        const int W=w(),H=h();
        std::vector<Boundary> seams;
        Outlines outlines;
        for(bool wall:{false,true}){
            int length=wall?H:W,depth=wall?W:H;
            const int steps=sampleCount(length,dpi);
            const int a=wall?depth:steps,b=wall?steps:depth;
            std::vector<Pixel> strip(steps*depth);
            std::vector<Box> own;
            if(pet.width())own.push_back({pet.left*a/W,pet.top*b/H,(pet.right*a+W-1)/W,(pet.bottom*b+H-1)/H});
            Samples s{strip.data(),steps,length,depth,wall,&own};
            for(int j=0;j<steps;++j)for(int i=0;i<depth;++i){
                const int x=wall?i:j,y=wall?j:i;
                strip[y*a+x]=!own.empty()&&own[0].contains(x,y)?missing:
                    wall?paint(i,s.center(j)):paint(s.center(j),i);
            }
            find(s,dpi,seams,&outlines);
        }
        InteriorFrame f;f.client={0,0,W,H};
        append(seams,f,dpi,outlines);
        return f;
    }
    Snapshot scene(const InteriorTracks& tracks)const{
        Box c{0,0,w(),h()};
        Snapshot s{{{c,c,{},dpi}},{}};
        tracks.append(s.windows,88,c);
        s.windows.push_back({88,99,c,L"fixture"});
        return s;
    }
};
int check(const Board& b,const Graph& graph){
    int count=0;
    for(int j=0;j<b.rows;++j)for(int i=0;i<b.columns;++i){
        const Box r=b.rect(i,j);
        for(auto& surf:graph.surfaces)if(surf.kind==Kind::Shelf&&surf.interior==Interior::Card&&
            surf.a.x==r.left&&surf.b.x==r.right&&surf.a.y==r.top){++count;break;}
    }
    return count;
}
void twoPossibleRows(){
    InteriorTracks t;
    std::uint64_t serial=0;
    auto scan=[](bool scrolled){
        InteriorFrame f;f.client={0,0,1100,700};f.sampledMs=scrolled?1050:1000;
        for(int x:{90,360})for(int y:{68,260,490}){
            if(scrolled&&y==68)continue;
            int top=y-(scrolled?100:0);
            InteriorPart part{Window(x+y),InteriorKind::Card,{x,top,x+204,top+115},false,{}};
            part.supplemental=true;
            part.holdOnly=scrolled&&y==260;
            // The only unmasked contours are in the last row.
            if(y==490)part.contour={std::uint16_t(x),std::uint16_t(x+1),std::uint16_t(x+2),0,0,0};
            f.parts.push_back(part);
        }
        return f;
    };
    auto initial=scan(false);t.accept(initial,96,serial);t.acceptMotion(initial,96,serial);
    Window first=0,second=0;
    for(auto& a:t.tracks)if(a.bounds.top==260)(a.bounds.left==90?first:second)=a.token;
    assert(first&&second);
    auto moved=scan(true);moved.watch=t.watch(first,second);
    t.acceptMotion(moved,96,serial);
    for(auto& slot:t.watch(first,second).slots)assert(slot.token&&slot.box.top==160);
    puts("PASS occupied row keeps identity when a disappearing look-alike is closer and only the lower row is clear");
}
void viewportExit(){
    // The 32-DIP pet still fits at y=33. Scrolling by 100 more pixels
    // takes its rail out of view. A brief dropout must not pin it at 33.
    auto row=[](int top){
        InteriorFrame f;f.client={0,0,1000,860};f.sampledMs=1000;
        for(int y:{top,top+240,top+480})if(y>=0){
            InteriorPart part{Window(y+500),InteriorKind::Card,{60,y,274,y+121},false,{}};
            part.supplemental=true;f.parts.push_back(part);
        }
        return f;
    };
    InteriorTracks t;
    std::uint64_t serial=0;
    auto a=row(133);t.accept(a,96,serial);t.acceptMotion(a,96,serial);
    Window token=0;
    for(auto& card:t.tracks)if(card.bounds.top==133)token=card.token;
    assert(token);
    auto b=row(33);b.watch=t.watch(token,0);
    t.acceptMotion(b,96,serial);
    assert(t.watch(token,0).slots[0].box.top==33);
    auto c=row(-67);c.watch=t.watch(token,0);c.sampledMs=1025;
    t.acceptMotion(c,96,serial);
    assert(!t.watch(token,0).active());
    puts("PASS small rider releases immediately on confirmed viewport exit");
}
void interrupted(){
    std::uint64_t serial=42;
    Board b;
    InteriorTracks stable;
    auto f=b.frame();
    stable.accept(f,96,serial);stable.acceptMotion(f,96,serial);
    auto r=b.rect(2,2);
    Window token=0;
    for(auto& t:stable.tracks)if(t.type==Interior::Card&&t.bounds.left==r.left&&t.bounds.top==r.top)
        token=t.token;
    assert(token);
    InteriorFrame gap;gap.client=f.client;gap.sampledMs=1000;gap.watch=stable.watch(token,token);
    auto seq=stable;
    seq.acceptMotion(gap,96,serial);
    assert(seq.tracks.size()==1&&seq.tracks[0].token==token&&seq.tracks[0].edges==Rail);
    seq.accept(gap,96,serial,true);
    assert(seq.tracks.size()==1&&seq.tracks[0].missingSince==1000);
    auto expired=seq;
    gap.sampledMs=1091;
    expired.acceptMotion(gap,96,serial);
    assert(expired.tracks.empty());
    b.offset=46;
    auto moved=b.frame();moved.sampledMs=1040;moved.watch=seq.watch(token,0);
    seq.acceptMotion(moved,96,serial);
    assert(seq.watch(token,0).slots[0].box.top==r.top-46);
    gap.covers.push_back(r);
    seq=stable;seq.acceptMotion(gap,96,serial);assert(seq.tracks.empty());
    gap.covers.clear();gap.watch.slots[0].located=true;gap.watch.slots[0].dy=-55;
    seq=stable;seq.acceptMotion(gap,96,serial);assert(seq.tracks.empty());
    puts("PASS occupied contact survives missing exposure, reattaches, expires, releases on cover or departure");
}
void layouts(){
    int hits=0,expected=0,bridges=0;
    for(int dpi:{96,120,144,192})for(int gap:{6,10,15,22})for(int phase:{0,7,14}){
        Board b;b.dpi=dpi;b.phase=phase;
        b.tile=MulDiv(198,dpi,96);b.rise=MulDiv(112,dpi,96);
        b.gutter=MulDiv(gap,dpi,96);b.radius=MulDiv(phase+2,dpi,96);b.dark=phase%2;
        b.caption=MulDiv(52,dpi,96);
        auto f=b.frame();
        InteriorTracks tracks;
        std::uint64_t serial=57;
        tracks.accept(f,b.dpi,serial);
        for(auto& t:tracks.tracks)assert(!t.token);
        tracks.acceptMotion(f,b.dpi,serial);
        Graph graph;
        graph.build(b.scene(tracks));
        hits+=check(b,graph);expected+=b.columns*b.rows;
        for(auto& surf:graph.surfaces)if(surf.kind==Kind::Shelf&&surf.interior!=Interior::None&&
            surf.length()>b.tile+1)++bridges;
    }
    std::printf("grid %d/%d exact shelves, %d bridges\n",hits,expected,bridges);
    assert(hits==expected&&bridges==0);
}
void occluded(){
    Board b;
    auto r=b.rect(3,1);
    for(int remain:{46,81,0,12}){
        b.covered={r.left+(remain?68:0),r.top+remain,r.right,r.bottom};
        auto f=b.frame();
        InteriorTracks tracks;std::uint64_t serial=1;
        tracks.accept(f,96,serial);tracks.acceptMotion(f,96,serial);
        bool top=false;
        for(auto& t:tracks.tracks)if(t.token&&t.type==Interior::Card&&
            t.bounds.left==r.left&&t.bounds.top==r.top&&t.bounds.right==r.right){
            assert((t.edges&Rail)&&!(t.edges&Lip)&&t.bounds.bottom<=r.top+remain);
            if(remain<56)assert(t.edges==Rail);
            top=true;
        }
        assert(top==(remain>=46));
    }
}
void occupants(){
    Board b;b.columns=8;b.rows=6;
    auto q=b.rect(6,3);
    InteriorTracks tracks;
    std::uint64_t serial=1;
    auto f=b.frame();
    tracks.accept(f,96,serial);tracks.acceptMotion(f,96,serial);
    auto s=b.scene(tracks);
    Graph g;g.build(s);
    assert(check(b,g)==48);
    Point foot{(q.left+q.right)*.5,double(q.top)};
    int j=nearest(g,foot);
    assert(j>=0&&g.surfaces[j].interior==Interior::Card);
    const Window token=g.surfaces[j].hwnd;
    for(bool zy:{false,true})for(int overlap:{0,9,26}){
        Ride rider(zy);Placement p;p.crawler(zy);p.screens({{0,0,b.w(),b.h(),96}});
        p.gravity(true);p.restore(int(foot.x),q.top-30+overlap,60,true);
        p.grab(p.x(),p.y());p.release(.3f);
        assert(rider.catchInterior(p,s,g,{}));
        for(int i=0;i<32;++i)rider.tick(1./120,p,s,g,{},true);
        assert(rider.bound&&!rider.flight()&&rider.foot.owner==token);
    }
    Ride riders[2]{Ride(false),Ride(true)};
    Placement bodies[2];
    for(int i=0;i<2;++i){
        auto& p=bodies[i];p.crawler(i);p.screens({{0,0,b.w(),b.h(),96}});
        p.gravity(true);p.restore(int(foot.x),q.top-70,60,true);
        assert(riders[i].place(p,s,g,j,foot));
    }
    for(int delta:{0,6,13,20,28,17,9,0,160,0,92,46,0}){
        b.offset=delta;
        b.pet={q.left+37,q.top-100-delta,q.right-37,q.top+23-delta};
        tracks.acceptMotion(b.frame(),96,serial);
        auto old=g;s=b.scene(tracks);g.build(s);
        std::set<Window> ids;
        for(auto& t:tracks.tracks)if(t.token)assert(ids.insert(t.token).second);
        for(int i=0;i<2;++i){
            auto& r=riders[i];
            r.refresh(bodies[i],s,g,{},&old,1./30);
            assert(r.bound&&!r.flight()&&r.foot.owner==token&&std::abs(r.foot.point.y-q.top+delta)<1);
        }
    }
    // Both borders can be masked by the same large pet. This must
    // preserve the existing owner but can never grant a new one.
    b.pet={q.left+28,q.top-6,q.right-28,q.bottom+6};
    auto masked=b.frame();
    assert(std::any_of(masked.parts.begin(),masked.parts.end(),[&](const auto& part){
        return part.rect.left==q.left&&part.rect.top==q.top&&part.holdOnly;
    }));
    InteriorTracks fresh;
    fresh.accept(masked,96,serial);fresh.acceptMotion(masked,96,serial);
    for(auto& t:fresh.tracks)assert(!t.token||t.bounds.left!=q.left||t.bounds.top!=q.top);
    tracks.acceptMotion(masked,96,serial);
    assert(std::any_of(tracks.tracks.begin(),tracks.tracks.end(),[&](const auto& t){
        return t.token==token&&t.bounds.left==q.left&&t.bounds.top==q.top;
    }));
    b.covered=q;
    tracks.acceptMotion(b.frame(),96,serial);
    for(auto& t:tracks.tracks)assert(t.token!=token);
    // No stale support when the media disappears, even with pets in front.
    b.rows=0;
    InteriorFrame clear;clear.client=f.client;
    tracks.acceptMotion(clear,96,serial);
    assert(tracks.tracks.empty());
}
}
int main(){viewportExit();twoPossibleRows();interrupted();layouts();occluded();occupants();}
