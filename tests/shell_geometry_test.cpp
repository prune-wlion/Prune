#include "shell_layout.h"
#include "interior_terrain.h"
#include "terrain_graph.h"
#include <cassert>
#include <iostream>
#include <algorithm>
using namespace prune::terrain;
namespace {
ShellLayout media(){
    // One large work area with separate left and right window controls.
    return {{0,0,2560,1528},{{19,13,197,62},{2423,13,2471,62},{1,73,2560,1528}},
            {{1,73,1991,1528},{1989,73,2560,1531}},{{2202,13,2251,62}}};
}
ShellLayout editor(){
    return {{0,0,2560,1528},
       {{0,52,2561,59},{0,1483,2561,1490},{0,0,2561,53},{0,52,2561,1487},{0,1486,2561,1529}},
       {{72,52,78,1487},{327,52,333,1487},{1696,52,1703,1487},
        {0,52,72,1487},{72,52,327,1487},{327,52,1697,1487},{1696,52,2561,1487}},{{2355,0,2560,51}}};
}
Snapshot table(const ShellLayout& layout,int dpi=144){
    InteriorFrame f;f.client=layout.client;
    shellParts(layout,dpi,f.parts);
    Snapshot s;
    s.displays.push_back({layout.client,layout.client,{},dpi});
    InteriorTracks tracker;
    std::uint64_t seq=0;
    tracker.accept(f,dpi,seq);tracker.append(s.windows,1,f.client);
    assert(s.windows.empty());
    tracker.accept(f,dpi,seq);tracker.append(s.windows,1,f.client);
    s.windows.push_back({1,1,f.client,{},true,true});
    return s;
}
int count(const Graph& g,Kind kind){
    return int(std::count_if(g.surfaces.begin(),g.surfaces.end(),[&](auto& e){return e.host==1&&e.kind==kind;}));
}
void test(const ShellLayout& layout,bool code,int dpi=144){
    Graph g;
    auto s=table(layout,dpi);
    g.build(s);
    assert(count(g,Kind::Left)==(code?3:1)&&count(g,Kind::Right)==(code?3:1));
    assert(count(g,Kind::Shelf)==int(code)&&count(g,Kind::Under)==1);
    const auto f=std::find_if(g.surfaces.begin(),g.surfaces.end(),[](auto& e){return e.kind==Kind::Floor;});
    assert(f!=g.surfaces.end());
    int from=int(f-g.surfaces.begin());
    Point foot{(f->a.x+f->b.x)/2,f->a.y};
    for(auto& e:g.surfaces)if(e.host==1){
        int to=int(&e-g.surfaces.data());
        Point q{(e.a.x+e.b.x)/2,(e.a.y+e.b.y)/2};
        Ability z;z.height=39*dpi/96.;z.zy=true;
        assert(!g.plan(from,foot,to,q,z).steps.empty());
        assert(!g.plan(to,q,from,foot,z).steps.empty());
        if(!horizontal(e.kind)){
            z.zy=false;assert(g.plan(from,foot,to,q,z).steps.empty());
        }
    }
}
void insetMedia(){
    // The left dock and the upper-right control are deliberately incomplete
    // evidence. Only the header/body pair defines a horizontal support.
    ShellLayout src{{0,0,2560,1528},
        {{97,1,2560,114},{97,114,2560,1529},{97,112,776,1529},{96,112,2561,1529}},
        {},{{0,89,97,464},{0,720,53,1133},{2400,19,2449,67}}};
    for(int dpi:{96,120,144,192,288}){
        auto m=src;
        auto x=[&](int n){return (n*dpi+72)/144-3011;};
        auto y=[&](int n){return (n*dpi+72)/144-490;};
        auto project=[&](Box& b){b={x(b.left),y(b.top),x(b.right),y(b.bottom)};};
        project(m.client);
        for(auto group:{&m.bands,&m.covers})for(auto& b:*group)project(b);
        for(int pass=0;pass<2;++pass){
            Graph graph;
            graph.build(table(m,dpi));
            assert(count(graph,Kind::Shelf)==1&&count(graph,Kind::Under)==1);
            for(auto& surface:graph.surfaces)if(surface.host==1){
                assert(surface.a.x==x(776)&&surface.b.x==x(2560));
                assert(surface.a.y==y(114)+(surface.kind==Kind::Under));
            }
            std::reverse(m.bands.begin(),m.bands.end());
        }
    }
    auto m=src;m.covers.reserve(6);m.covers.push_back({1250,50,1480,125});
    Graph g;g.build(table(m));assert(count(g,Kind::Shelf)==2);
    for(auto& e:g.surfaces)if(e.host==1)assert(e.a.x>=1480||e.b.x<=1250);
    m.covers.push_back({776,113,1300,114});
    m.covers.push_back({1475,114,2560,119});
    assert(table(m).windows.size()==1); // union of masks
    m=src;m.bands.resize(1);assert(table(m).windows.size()==1);
    m=src;m.bands[0].left+=10;assert(table(m).windows.size()==1);
    m=src;m.bands[0].bottom-=10;assert(table(m).windows.size()==1);
    m=src;m.bands[0].top+=12;assert(table(m).windows.size()==1);
    m=src;for(auto& b:m.bands)b.right-=48;
    assert(table(m).windows.size()==1); // floating block away from both sides
    m=src;m.bands.push_back({97,1,2560,128});m.bands.push_back({97,128,2560,1528});
    assert(table(m).windows.size()==1); // equally plausible conflicting joints
    std::cout<<"PASS inset media header, two contact rows, masks, competing layouts and 96-288 DPI\n";
}
void trackCapacity(){
    InteriorFrame frame;
    frame.client={0,0,2560,1528};
    InteriorTracks tracker;
    std::uint64_t serial=0;
    for(int i=0;i<42;++i){
        int x=100+i*55;
        frame.parts.push_back({Window(i+1),InteriorKind::Separator,{x,128,x+3,1430},false,{}});
    }
    for(int i=0;i<7;++i)frame.parts.push_back({Window(120+i),InteriorKind::Seam,
                                     {320,290+i*158,724,291+i*158},false,{}});
    tracker.accept(frame,144,serial);
    assert(tracker.pending());
    tracker.accept(frame,144,serial);
    assert(!tracker.pending()&&tracker.tracks.size()==32&&serial==32);
    assert(std::count_if(tracker.tracks.begin(),tracker.tracks.end(),
               [](auto& t){return t.kind==InteriorKind::Seam;})==7);
    for(int i=0;i<32;++i){
        std::reverse(frame.parts.begin(),frame.parts.end());
        tracker.accept(frame,144,serial);
    }
    assert(serial==32);
    frame.parts.erase(frame.parts.begin());
    tracker.accept(frame,144,serial);
    assert(tracker.pending()&&serial==32);
    tracker.accept(frame,144,serial);
    assert(!tracker.pending()&&tracker.tracks.size()==32&&serial==33);
    std::cout<<"PASS 32 tracks, both axes, stable leases under overflow, two samples for replacement\n";
}
void nested(){
    auto seams=[](ShellSection s){
        std::vector<InteriorPart> result;
        sectionParts(s,96,4096,result);
        return result;
    };
    // A narrow side-by-side panel meets the ceiling of two lower panels.
    // The vertical and horizontal meeting points are measured separately.
    ShellSection pane{{0,0,900,700},{{0,0,235,700},{235,0,900,376},{235,376,900,700}},{},{}};
    auto out=seams(pane);
    assert(out.size()==3);
    auto middle=std::find_if(out.begin(),out.end(),[](auto& p){return p.rect.top==376&&p.rect.height()==1;});
    assert(middle!=out.end()&&middle->rect.left==235&&middle->rect.right==900);
    auto cut=pane;cut.covers={{290,331,340,376}};
    assert(seams(cut).front().masks.size()==1);
    cut=pane;cut.areas.erase(cut.areas.begin());
    assert(seams(cut).empty()); // no actual structure at the inner endpoint
    cut=pane;cut.areas[2].top+=6;
    out=seams(cut);
    assert(std::none_of(out.begin(),out.end(),[](auto& p){return p.rect.height()==1;}));
    cut.areas.push_back({235,376,900,382}); // measured sash in the gap
    out=seams(cut);
    assert(std::any_of(out.begin(),out.end(),[](auto& p){return p.rect.height()==6&&p.rect.top==376;}));
    ShellSection tiers{{0,0,400,850},{{0,0,400,170},{0,170,400,310},{0,310,400,850}},{},{}};
    assert(seams(tiers).size()==2);
    // A large unrelated sibling group must not suppress both joints.
    for(int i=0;i<23;++i)tiers.areas.push_back({20+i*13,17,31+i*13,37});
    assert(seams(tiers).size()==2);
    for(int i=0;i<47;++i)tiers.covers.push_back({46,20+i,51,22+i});
    assert(seams(tiers).size()==2);
    tiers.areas={{0,0,400,280},{0,280,400,560},{0,560,400,840}};
    assert(seams(tiers).empty()); // repeating geometries are ambiguous
    tiers.areas={{0,44,400,850}};
    tiers.tools={{0,0,400,44}};
    assert(seams(tiers).size()==1);
    tiers.tools[0].right-=30;
    assert(seams(tiers).empty());
    ShellLayout direct{{0,-34,900,700},{{0,-34,900,0},pane.parent},pane.areas,{}};
    Graph g;
    g.build(table(direct,96));
    assert(count(g,Kind::Shelf)==1&&count(g,Kind::Under)==2&&count(g,Kind::Left)==2);
    std::cout<<"PASS nested T, thin real sash, grouped rows, local coverage and unsupported floating edges\n";
}
void layers(){
    ShellLayout src{{0,0,1540,916},{{0,0,1540,31},{0,31,1540,67},{0,67,1540,112},
                    {0,112,1540,916}}, {},{}};
    for(int i=0;i<11;++i)src.columns.push_back({140*i,112,140*(i+1),916});
    for(int i=0;i<40;++i)src.covers.push_back({54,184+i*6,67,187+i*6});
    for(int dpi:{96,120,144,192,288,384}){
        auto m=src;
        auto coord=[&](int n){return (n*dpi+48)/96;};
        auto project=[&](Box& r){r={coord(r.left)-500,coord(r.top)-700,coord(r.right)-500,coord(r.bottom)-700};};
        project(m.client);
        for(auto g:{&m.columns,&m.bands,&m.covers})for(auto& r:*g)project(r);
        Graph g;g.build(table(m,dpi));
        assert(count(g,Kind::Left)==10&&count(g,Kind::Under)==3&&count(g,Kind::Shelf)==2);
        std::reverse(m.bands.begin(),m.bands.end());
        g.build(table(m,dpi));assert(count(g,Kind::Shelf)==2);
    }
    src.bands[0].bottom-=6;
    assert(table(src,96).windows.size()==1);
    std::cout<<"PASS layered headers, eleven columns, unrelated masks, 96-384 DPI and missing contacts\n";
}
void browsers(){
    BrowserLayout b{{0,0,2560,1528},{{0,60,2560,120}},{{0,0,2354,62}},
             {{0,122,2560,1528},{0,121,2560,1528},{0,120,2560,1528},{0,120,2560,122}},
             {{2353,0,2560,60},{0,122,2560,1528}},{}};
    auto parts=[](const BrowserLayout& l){
        std::vector<InteriorPart> out;browserParts(l,144,out);return out;
    };
    for(int i=0;i<4;++i){
        auto out=parts(b);
        assert(out.size()==1&&out.front().kind==InteriorKind::BrowserJoint);
        const auto r=out.front().rect;
        assert(r.top==120&&r.bottom==122&&r.left==0&&r.right==2560);
        std::rotate(b.panels.begin(),b.panels.begin()+1,b.panels.end());
    }
    auto x=b;x.tools.clear();assert(parts(x).empty());
    x=b;x.panels.clear();assert(parts(x).empty());
    x=b;x.tools.front().bottom=110;assert(parts(x).empty());
    x=b;x.covers.push_back({0,115,2560,124});assert(parts(x).empty());
    x=b;x.covers.push_back({407,115,590,133});
    assert(parts(x).size()==1&&parts(x)[0].masks.size()==1);
    x=b;x.covers.clear();
    x.sections={{{0,122,2560,1528},{{0,122,1910,1528},{1910,122,2560,1528}}, {},{}}};
    auto p=parts(x);
    assert(p.size()==2&&p.back().rect.left==1910&&p.back().kind==InteriorKind::Seam);
    x=b;x.tabs={{0,60,267,1528}};x.panels={{267,121,2560,1528}};x.tools={{267,60,2560,121}};
    assert(parts(x).size()==2);
    std::cout<<"PASS browser wrapper, renderer jitter, toolbar-viewport contacts, tabs, masks and dock\n";
}
void panels(){
    auto m=media();
    m.sections.push_back({m.columns.back(),{{1989,73,2560,149},{1989,148,2560,1531},
                                             {1989,73,2560,84},{1989,73,2560,84}}, {}, {}});
    auto v=editor();
    v.sections={
        {v.columns[4],{{91,53,240,102},{73,101,325,1480}},{{245,53,320,102}},{}},
        {v.columns[5],{{330,1071,1700,1077},{327,52,1697,1071},{327,1071,1697,1487}}, {}, {}},
        {v.columns[6],{{2475,53,2548,102},{1703,101,2552,1480}},
                      {{1703,53,1893,102},{2052,53,2476,102}}, {}}
    };
    const auto panel=v.sections[2].areas[1];
    v.bands.push_back(panel); // same measured renderer as the dock
    Graph g;
    g.build(table(m));
    assert(count(g,Kind::Shelf)==1&&count(g,Kind::Under)==2);
    for(auto& e:g.surfaces)if(e.kind==Kind::Shelf){
        assert(e.a.x==1989&&e.b.x==2560&&e.a.y==148);
    }
    auto s=table(v);
    assert(s.windows.size()==9); // 3 extra seams, host, 5 previously known parts
    g.build(s);
    auto has=[&](int y,int lo,int hi){
        return std::any_of(g.surfaces.begin(),g.surfaces.end(),[&](auto& e){
            return e.kind==Kind::Shelf&&e.a.y==y&&e.a.x>=lo&&e.b.x<=hi;
        });
    };
    assert(has(101,73,325)&&has(101,1703,2552)&&has(1071,330,1697));
    v.bands.back().top-=1; // an actual overlay now cuts across the right edge
    g.build(table(v));
    assert(has(101,73,325)&&!has(101,1703,2552));
    v.sections[0].tools.clear();
    v.sections[1].areas[1].bottom-=10;
    g.build(table(v));
    assert(!has(101,73,325)&&!has(1071,330,1697));
    m.sections.front().covers={{2000,130,2180,169}};
    g.build(table(m));
    for(auto& e:g.surfaces)if(e.kind==Kind::Shelf)assert(e.a.x>=2180);
    m.sections.front().areas[0].bottom-=12;
    g.build(table(m));assert(count(g,Kind::Shelf)==0);
    m=media();m.columns.push_back({1910,73,2150,1528});
    g.build(table(m));assert(!count(g,Kind::Left)); // ambiguous overlapping column
    v=editor();v.columns.back().left+=20;
    g.build(table(v));assert(count(g,Kind::Left)==2); // another gap does not erase sound joints
    std::cout<<"PASS verified column headers, shell split panels, overlays and local loss\n";
}
}
int main(){
    const Box dock{1696,100,2561,1487};
    for(int y:{1310,1249,1219,1380}){
        const Box group{1715,y,2542,1468};
        auto seam=dockRail(dock,group,group,144);
        assert(seam.top==y&&seam.bottom==y+1&&seam.left==1715&&seam.right==2542);
        auto shifted=group;shifted.top+=2;
        assert(!dockRail(dock,group,shifted,144).width());
        assert(!dockRail(dock,group,{},144).width());
    }
    const Box negative{-1400,-760,-500,680},inset{-1376,400,-524,650};
    assert(dockRail(negative,inset,inset,192).top==400);
    assert(!dockRail(negative,negative,negative,192).width());
    assert(!dockRail(negative,inset,inset,96).width());
    insetMedia();
    trackCapacity();
    nested();
    layers();
    browsers();
    panels();
    test(media(),false);test(editor(),true);
    for(int dpi:{96,120,144,192}){
        auto m=media();
        auto project=[&](Box& r){
            auto x=[&](int p){return (p*dpi+72)/144-3510;};
            auto y=[&](int p){return (p*dpi+72)/144-370;};
            r={x(r.left),y(r.top),x(r.right),y(r.bottom)};
        };
        project(m.client);
        for(auto group:{&m.bands,&m.columns,&m.covers})for(auto& r:*group)project(r);
        test(m,false,dpi);
    }
    auto m=media();
    m.bands={{1,73,2560,1528},{0,0,2560,31}};
    assert(table(m).windows.size()==1); // lone banner
    m=media();m.columns.pop_back();
    assert(table(m).windows.size()==2); // no corroborating column
    m=media();m.columns[0].right-=24;
    assert(table(m).windows.size()==2);
    m=media();m.covers.push_back(m.client);
    assert(table(m).windows.size()==1);
    auto v=editor();v.columns.push_back({0,1480,2560,1528});
    Graph g;g.build(table(v));assert(!count(g,Kind::Shelf));
    v=editor();v.covers.push_back({0,1480,470,1528});
    g.build(table(v));assert(count(g,Kind::Shelf)==1);
    for(auto& e:g.surfaces)if(e.kind==Kind::Shelf)assert(e.a.x==470);
    std::cout<<"PASS verified shell groups, seams, masks, unsupported content, negative display, 96-192 DPI, two-way zy routes\n";
}
