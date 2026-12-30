// Geometry before any policy, animation or Windows dependency.
#include "interior_terrain.h"
#include "terrain_graph.h"
#include <cassert>
#include <iostream>
#include <algorithm>
#include <cmath>
#include <limits>
using namespace prune::terrain;
static void checkDpi(int dpi){
    const int scale=dpi/96;
    auto px=[&](int n){return n*scale;};
    auto area=[&](int x,int y,int w,int h){
        return Box{px(x-1120),px(y+42),px(x+w-1120),px(y+h+42)};
    };
    InteriorFrame frame;
    frame.client=area(0,0,1000,710);
    frame.parts={
        {1,InteriorKind::Toolbar,area(262,408,580,32),true,{area(430,408,120,32)},10},
        {2,InteriorKind::Toolbar,area(262,408,580,32),false,{}},
        {3,InteriorKind::Separator,area(202,64,6,584),false,{}},
        {4,InteriorKind::Pane,area(0,64,202,584),false,{}},
        {5,InteriorKind::Thumb,area(225,536,750,6),false,{}},
        {6,InteriorKind::Pane,area(225,542,750,168),false,{}},
        {7,InteriorKind::Pane,area(0,0,1000,710),false,{}},   // whole client
        {8,InteriorKind::Thumb,area(730,32,7,276),false,{}}, // no associated dock
        {9,InteriorKind::Separator,area(120,24,2,30),false,{}}, // icon separator
        {10,InteriorKind::Pane,area(510,36,196,128),false,{}}, // free-standing box
        {11,InteriorKind::Toolbar,area(-10,12,190,40),true,{}} // partly outside
    };
    InteriorTracks tracks;
    std::uint64_t serial=0;
    auto emit=[&]{
        std::vector<WindowInfo> w;
        tracks.append(w,18,frame.client);return w;
    };
    tracks.accept(frame,dpi,serial);
    assert(tracks.pending()&&emit().empty());
    tracks.accept(frame,dpi,serial);
    auto pubs=emit();
    assert(!tracks.pending()&&pubs.size()==4);
    assert(pubs[0].host==18&&pubs[0].edges==(Rail|West|East|Lip));
    assert(pubs[1].edges==(West|East)&&pubs[2].edges==(Rail|Lip));
    assert(pubs[3].edges==Rail);
    for(auto& p:pubs)assert(!p.occludes&&p.hwnd&&p.generation);
    Box screen=area(-50,-42,1150,850);
    Snapshot scene{{{screen,screen,{},dpi}},{{42,11,area(330,380,60,100),L"mask",false,true}}};
    for(auto& w:pubs)scene.windows.push_back(w);
    scene.windows.push_back({18,12,frame.client,L"host"});
    Graph graph;graph.build(scene);
    int cuts=0,parts=0;
    for(auto& e:graph.surfaces){
        if(e.hwnd!=pubs[0].hwnd||e.kind!=Kind::Shelf)continue;
        ++parts;
        assert(e.interior==Interior::Toolbar&&e.host==18);
        for(const auto& b:{area(330,380,60,100),area(430,408,120,32)})
            assert(e.b.x<=b.left||e.a.x>=b.right);
    }
    for(auto& cut:graph.occluded)if(cut.hwnd==pubs[0].hwnd&&cut.kind==Kind::Shelf)++cuts;
    assert(cuts==2&&parts==3);
    // Window/control identity, local translations and sudden reflow.
    const auto key=pubs[0].hwnd;
    frame.parts[0].rect=frame.parts[1].rect=area(262,397,580,32);
    tracks.accept(frame,dpi,serial);assert(emit()[0].hwnd==key);
    frame.parts[0].masks.clear();
    frame.parts[0].direct=0;frame.parts[0].moving=10;
    tracks.accept(frame,dpi,serial);assert(emit()[0].hwnd==key);
    frame.parts[0].moving=0;frame.parts[0].direct=10;
    frame.parts[0].rect=frame.parts[1].rect=area(262,180,580,32);
    tracks.accept(frame,dpi,serial);assert(tracks.pending()&&emit().size()==3);
    tracks.accept(frame,dpi,serial);assert(emit()[0].hwnd!=key);
    frame.parts[0].direct=11;
    tracks.accept(frame,dpi,serial);assert(tracks.pending()&&emit().size()==3);
    frame.parts.clear();
    tracks.accept(frame,dpi,serial);assert(emit().empty());
}
struct Lab {
    InteriorTracks tracks;
    InteriorFrame frame;
    std::uint64_t counter=0;
    int dpi;
    explicit Lab(int n=96):dpi(n){frame.client=area(0,0,1000,710);}
    Box area(int x,int y,int width,int height)const{
        auto px=[&](int n){return int(std::lround(n*dpi/96.));};
        return {px(x-1200),px(y-290),px(x+width-1200),px(y+height-290)};
    }
    void update(bool reuseMotion=false){tracks.accept(frame,dpi,counter,reuseMotion);}
    bool motion(){return tracks.acceptMotion(frame,dpi,counter);}
    void publish(){update();update();}
    std::vector<WindowInfo> list()const{
        std::vector<WindowInfo> out;
        tracks.append(out,77,frame.client);
        return out;
    }
    Window at(int x,int y)const{
        for(const auto& w:list())if(w.rect.left==x&&w.rect.top==y)return w.hwnd;
        return 0;
    }
};
static void status(int dpi){
    Lab a(dpi);
    auto status=[&](int x,int y,int w,int h){return InteriorPart{12,InteriorKind::Status,
        a.area(x,y,w,h),true,{},12};};
    for(auto part:{status(10,240,970,26),status(600,685,400,25),status(0,644,1000,66),
                   status(10,701,990,9),status(-2,680,1000,30),status(10,683,960,30)}){
        a.frame.parts={part};
        a.publish();assert(a.list().empty());
    }
    // Exercise a native status bar, a UIA mirror and a partially covering
    // sibling. Only the upper, unmasked edge is suitable for a foothold.
    auto bar=status(5,680,990,26);
    const auto cut=a.area(584,671,100,39);
    bar.masks={cut};
    a.frame.parts={InteriorPart{99,InteriorKind::Status,bar.rect,false,{}},bar};
    a.update();assert(a.list().empty());
    a.update();
    auto result=a.list();
    assert(result.size()==1&&result[0].interior==Interior::Panel&&result[0].edges==Rail);
    assert(a.tracks.tracks[0].kind==InteriorKind::Status&&a.tracks.tracks[0].direct==12);
    const auto screen=a.area(-20,-30,1100,950);
    Graph graph;graph.build({{{screen,screen,{},dpi}},result});
    int edges=0;
    for(const auto& edge:graph.surfaces)if(edge.interior!=Interior::None){
        assert(edge.kind==Kind::Shelf&&edge.a.y==bar.rect.top);
        assert(edge.b.x<=cut.left||edge.a.x>=cut.right);
        ++edges;
    }
    assert(edges==2);
    const Window token=result[0].hwnd;
    a.frame.timedOut=true;
    a.update();assert(a.list().empty()&&!a.tracks.pending());
    a.frame.timedOut=false;
    a.update();assert(a.list().empty()&&a.tracks.pending());
    a.update();assert(a.list()[0].hwnd!=token);
    // A provider that recycles a child handle for a different control
    // cannot inherit the old lease solely from its location.
    a.frame.parts={bar};a.frame.parts[0].kind=InteriorKind::Toolbar;
    a.update();assert(a.list().empty()&&a.tracks.pending());
    a.update();assert(a.list()[0].interior==Interior::Toolbar);
}
static void reorder(){
    Lab a;
    const auto lower=a.area(142,239,615,25),upper=a.area(142,209,615,25);
    a.frame.parts={{1,InteriorKind::Toolbar,upper,false,{}},{2,InteriorKind::Toolbar,lower,false,{}}};
    a.publish();
    const Window first=a.at(upper.left,upper.top),second=a.at(lower.left,lower.top);
    assert(first&&second&&first!=second);
    std::swap(a.frame.parts[0].rect,a.frame.parts[1].rect);
    a.update();assert(a.at(upper.left,upper.top)==first&&a.at(lower.left,lower.top)==second);
    a.frame.parts[0].id=33;
    a.frame.parts[1].id=34;
    a.update();assert(a.at(upper.left,upper.top)==first&&a.at(lower.left,lower.top)==second);
    // A lone new strip exactly between both previous rails is ambiguous.
    // Wait for confirmation instead of dragging either occupant to it.
    a.frame.parts={{33,InteriorKind::Toolbar,a.area(142,224,615,25),false,{}}};
    a.update();assert(a.list().empty());
    a.update();assert(a.list()[0].hwnd!=first&&a.list()[0].hwnd!=second);

    // Two child HWNDs cross while UIA also swaps their traversal order.
    // Known handles win over the nearest virtual geometry in this case.
    a.frame.parts={{4,InteriorKind::Toolbar,upper,false,{},401},
                   {5,InteriorKind::Toolbar,lower,false,{},402}};
    a.publish();
    const auto one=a.at(upper.left,upper.top),two=a.at(lower.left,lower.top);
    assert(one&&two&&one!=two);
    std::swap(a.frame.parts[0].direct,a.frame.parts[1].direct);
    a.update();assert(a.at(lower.left,lower.top)==one&&a.at(upper.left,upper.top)==two);
    a.frame.parts[0].moving=402;a.frame.parts[0].direct=0;
    a.frame.parts[0].masks={a.area(146,200,110,42)};
    a.update();assert(!a.at(upper.left,upper.top)&&a.at(lower.left,lower.top)==one);

    // Repeated UIA reorders with one-pixel rounding drift. More than one
    // neighbour fits the normal motion bound at every sample.
    Lab b;
    for(int n=0;n<8;++n)b.frame.parts.push_back({Window(n+1),InteriorKind::Separator,
                                            b.area(228+36*n,75,5,490),false,{}});
    b.publish();
    const auto originals=b.list();
    assert(originals.size()==8);
    for(int i=0;i<512;++i){
        for(int n=0;n<8;++n){
            b.frame.parts[n].id=1+(n+3*i)%8;
            b.frame.parts[n].rect=b.area(228+36*n+(i+n)%3-1,75,5,490);
        }
        b.update();
        assert(b.list().size()==8&&b.counter==8);
        for(int n=0;n<8;++n){
            const Box r=b.frame.parts[n].rect;
            assert(b.at(r.left,r.top)==originals[n].hwnd);
        }
    }
    b.frame.parts.resize(1);
    b.frame.parts[0].rect=b.area(636,75,5,490);
    b.update();assert(b.list().empty()); // implausible jump
    b.update();assert(b.list()[0].hwnd!=originals[0].hwnd);
}
static void resize(){
    Lab a;
    auto fills=[&](int width,int left,int dx,int dy){
        auto r=[&](int x,int y,int w,int h){return a.area(x+left,y,w,h);};
        a.frame.client=r(0,0,width,710+dy);
        a.frame.parts={{1,InteriorKind::Pane,r(width-210-dx,70,210+dx,570+dy),false,{},90},
                       {2,InteriorKind::Status,r(0,684+dy,width,26),true,{},91},
                       {3,InteriorKind::Separator,r(280,70,8,560+dy),false,{},92}};
    };
    fills(1000,0,0,0);
    a.frame.parts.push_back({4,InteriorKind::Toolbar,a.area(0,20,600,32),false,{}});
    a.publish();
    auto item=[&](Window child){
        for(const auto& t:a.tracks.tracks)if(t.direct==child)return t.token;
        return Window(0);
    };
    const auto panel=item(90),bar=item(91),divider=item(92);
    assert(a.list().size()==4&&panel&&bar&&divider);
    auto refresh=[&]{return a.tracks.resizeClient(a.frame.client,a.dpi,a.frame.parts);};
    fills(1018,0,4,10);
    assert(refresh()&&a.list().size()==3&&!refresh()); // drops the unverified virtual toolbar
    assert(panel==item(90)&&bar==item(91)&&divider==item(92));
    assert(a.at(a.frame.parts[0].rect.left,a.frame.parts[0].rect.top)==panel);
    for(int i=0;i<120;++i){
        fills(1018+2*i,0,4+i/3,10+i);
        assert(refresh()==(i>0));
        assert(panel==item(90)&&bar==item(91)&&divider==item(92));
    }
    // Resize from the left. A stationary right dock remains usable
    // while an unrelated divider travelling 180 px relinquishes contact.
    fills(1436,-180,43,129);
    assert(refresh()&&panel==item(90)&&bar==item(91)&&!item(92));
    a.frame.parts[1].masks={a.area(230,810,110,29)};
    assert(refresh()&&!refresh());
    assert(a.list()[0].masks.size()==1);
    a.frame.parts[0].direct=122;
    assert(refresh()&&!item(90)&&!item(122)&&bar==item(91));
    a.frame.parts.push_back(a.frame.parts[1]); // contradictory verification
    assert(refresh()&&a.list().empty());
    assert(!refresh()); // cannot reacquire anything on the fast path alone
}
static void structuralSeams(){
    for(int dpi:{96,120,144,192}){
        Lab win(dpi);
        win.frame.parts={{7,InteriorKind::Pane,win.area(0,610,1000,100),false,{},77}};
        win.publish();
        assert(win.list().size()==1);
        auto token=win.list()[0].hwnd;
        win.frame.parts={{8,InteriorKind::Seam,win.area(0,598,1000,1),false,{}},
                         {7,InteriorKind::Pane,win.area(0,598,1000,112),false,{},77}};
        win.update();
        assert(win.list().size()==1&&win.list()[0].hwnd==token&&win.list()[0].interior==Interior::Panel);
    }
    Lab a;
    a.frame.parts={{1,InteriorKind::Pane,a.area(190,92,270,510),false,{}},
                   {2,InteriorKind::Thumb,a.area(460,94,7,417),false,{}}};
    a.publish();assert(a.list().empty()); // scrollbar against a floating content rectangle
    a.frame.parts[0].rect=a.area(0,92,220,510);
    a.frame.parts[1].rect=a.area(220,94,7,417);
    a.publish();
    auto out=a.list();assert(out.size()==2&&out[0].interior==Interior::Divider&&out[1].edges==Rail);
    a.frame.parts.erase(a.frame.parts.begin()+1);
    a.update();assert(a.list().size()==1&&a.list()[0].hwnd==out[1].hwnd);
    assert(a.list()[0].edges==(Rail|East)); // top rail still exists
    a.frame.parts[0].rect=a.area(0,92,220,510);
    a.frame.parts[0].masks={{8,5,4,42}};
    a.update();assert(a.list().empty()); // reject malformed provider data
    a.frame.parts[0].masks.clear();
    a.frame.parts[0].rect.left=std::numeric_limits<int>::min();
    a.publish();assert(a.list().empty());
}
static void localDocks(int dpi){
    Lab a(dpi);
    a.frame.parts={{1,InteriorKind::Toolbar,a.area(0,22,42,600),false,{}},
                   {2,InteriorKind::Toolbar,a.area(950,40,50,410),true,{}},
                   {3,InteriorKind::Toolbar,a.area(392,40,50,430),false,{}}, // floating palette
                   {4,InteriorKind::Toolbar,a.area(0,40,8,430),false,{}}, // too thin
                   {5,InteriorKind::Seam,a.area(72,130,168,2),false,{}},
                   {6,InteriorKind::Separator,a.area(72,170,168,2),false,{}}, // no sibling proof
                   {7,InteriorKind::Seam,a.area(72,200,64,2),false,{}},
                   {8,InteriorKind::Seam,a.area(72,235,48,2),false,{}},
                   {9,InteriorKind::Toolbar,a.area(187,280,88,26),false,{}},
                   {10,InteriorKind::Toolbar,a.area(287,280,58,26),false,{}},
                   {11,InteriorKind::Pane,a.area(0,186,35,410),false,{}}};
    a.publish();
    const auto w=a.list();
    assert(w.size()==6);
    assert(w[0].edges==West&&w[1].edges==East);
    assert(w[2].interior==Interior::Divider&&w[2].edges==(Rail|Lip));
    assert(w[3].interior==Interior::Divider&&w[3].edges==(Rail|Lip));
    assert(w[4].interior==Interior::Toolbar&&w[4].edges==(Rail|Lip|East|West));
    assert(w[5].interior==Interior::Panel&&w[5].edges==East);
    // Numerous siblings in other panes consume no mask slots here. A
    // duplicate mask should not invalidate the entire structural edge.
    const auto rail=a.frame.parts[6];
    a.frame.parts={rail};
    for(int i=0;i<60;++i){
        a.frame.parts[0].masks.push_back(a.area(720,280+i,8,3));
        a.frame.parts[0].masks.push_back(a.area(74,193,12,18));
    }
    a.publish();assert(a.list().size()==1&&a.list()[0].masks.size()==1);
    a.frame.parts[0].masks.push_back(rail.rect);
    a.update();assert(a.list().empty());
}
static void lift(int dpi){
    Lab a(dpi);
    const Box original=a.area(190,490,530,3);
    const Box target=a.area(190,142,530,3);
    auto seam=InteriorPart{34,InteriorKind::Seam,original,false,{}};
    auto supplement=seam;
    supplement.id=88;supplement.supplemental=true;
    supplement.rect.left+=23;supplement.rect.right-=37;
    supplement.rect.top-=3;supplement.rect.bottom-=3;
    // Reversed provider order and a shorter, offset duplicate cannot
    // publish another rail on the masked section of a real divider.
    seam.masks={a.area(347,478,98,35)};
    a.frame.parts={supplement,seam};
    a.publish();assert(a.list().size()==1&&a.list()[0].masks.size()==1);
    assert(a.tracks.tracks[0].slot==34&&!a.tracks.tracks[0].supplemental);
    auto key=a.list()[0].hwnd;
    a.frame.parts={seam};a.frame.parts[0].masks.clear();a.update();
    auto& moving=a.tracks.tracks[0];
    moving.dragging=true;moving.bounds.top+=target.top-original.top;moving.bounds.bottom+=target.top-original.top;
    assert(a.list().size()==1&&a.list()[0].sliding&&a.list()[0].hwnd==key);
    // Sibling ordinals can be regenerated when the column relayout ends.
    a.frame.parts[0].rect=target;a.frame.parts[0].id=234;
    a.frame.parts[0].rect.top+=2;a.frame.parts[0].rect.bottom+=2;
    a.update();assert(a.list().size()==1&&a.list()[0].hwnd==key&&!a.list()[0].sliding);
    // A new split in the old slot after closing the dragged one isn't
    // the same ledge. Do not revive it until two fresh confirmations.
    a.tracks.tracks[0].dragging=true;a.frame.parts[0].rect=original;
    a.update();assert(a.list().empty());
    a.update();assert(a.list().size()==1&&a.list()[0].hwnd!=key);
    a.tracks.tracks[0].dragging=true;a.frame.parts.clear();
    a.update();assert(a.list().empty()&&!a.tracks.pending());
    // A measured extension of the divider may survive beyond its endpoint,
    // never on the portion already covered by the semantic source.
    supplement.rect.right+=int(130*dpi/96.);
    a.frame.parts={supplement,seam};a.publish();
    auto out=a.list();assert(out.size()==2&&out[1].masks.size()==1);
    assert(out[1].masks[0].right==original.right);
    a.frame.parts={{18,InteriorKind::BrowserJoint,a.area(240,417,82,2),false,{}},
                   {19,InteriorKind::BrowserJoint,a.area(470,270,3,180),false,{}}};
    a.publish();out=a.list();
    assert(out.size()==1&&out[0].interior==Interior::Toolbar&&out[0].edges==(Rail|Lip));
}
static InteriorPart visual(Window id,Box r,InteriorKind kind=InteriorKind::Card){
    InteriorPart p{id,kind,r,false,{}};
    p.supplemental=true;
    return p;
}
static void scrolling(int dpi){
    Lab a(dpi);
    const auto bar=InteriorPart{11,InteriorKind::Toolbar,a.area(16,22,885,35),true,{},22};
    const auto fixed=visual(14,a.area(42,84,815,1),InteriorKind::Seam);
    auto row=[&](int n,int dy){return a.area(150,204+124*n+dy,295,105);};
    auto page=[&](int dy){
        return std::vector<InteriorPart>{fixed,visual(40,row(2,dy)),visual(42,row(0,dy)),visual(41,row(1,dy)),
            visual(43,a.area(562,520+dy,244,1),InteriorKind::Seam)};
    };
    a.frame.parts=page(0);a.frame.parts.push_back(bar);
    a.update();
    a.update(true); // UIA completed but reused the original scan
    assert(a.list().size()==1&&a.list().front().interior==Interior::Toolbar);
    a.frame.parts=page(0);
    assert(a.motion()&&!a.motion());
    const auto before=a.list();
    assert(before.size()==6);
    for(const auto& w:before)if(w.interior==Interior::Card)assert(w.edges==(West|East|Rail|Lip));
    // Travel over half a row. Nearest-position matching would transfer
    // each rider to its neighbour, despite the other matching displacements.
    a.frame.parts=page(-86);
    std::swap(a.frame.parts[1].id,a.frame.parts[3].id);
    std::reverse(a.frame.parts.begin(),a.frame.parts.end());
    assert(a.motion());
    auto verify=[&](){
        auto out=a.list();assert(out.size()==before.size());
        for(const auto& p:before){
            auto it=std::find_if(out.begin(),out.end(),[&](const WindowInfo& w){return w.hwnd==p.hwnd;});
            assert(it!=out.end()&&it->rect.left==p.rect.left);
            const bool moving=p.rect.top>=row(0,0).top;
            assert(it->sliding==moving);
            assert(std::abs(it->rect.top-p.rect.top+(moving?86*dpi/96.:0))<=1);
        }
    };
    verify();
    a.frame.parts.push_back(bar);
    a.update(true);verify(); // no rewind or loss of the verified motion flag
    a.frame.parts.pop_back();
    assert(a.motion()&&!a.motion());
    for(auto& w:a.list())assert(!w.sliding);
    a.frame.parts.clear();
    assert(a.motion()&&a.list().size()==1&&a.list()[0].hwnd==before[0].hwnd);
    // A fast sample cannot confirm or renew a pending structural control.
    Lab pending(dpi);pending.frame.parts={bar};pending.update();
    pending.frame.parts=page(0);pending.motion();pending.motion();
    assert(pending.tracks.pending()&&pending.list().size()==5);
    pending.frame.timedOut=true;pending.motion();
    assert(pending.tracks.pending()&&pending.list().empty());
}
static void croppedCards(int dpi){
    Lab a(dpi);
    auto card=[&](int y){return visual(31,a.area(111,y,308,210));};
    a.frame.parts={card(146)};a.publish();
    const auto key=a.list().at(0).hwnd;
    for(int y:{98,64,0,-42,20,82}){
        auto c=card(y);
        const Box whole=c.rect;
        auto& b=c.rect;
        b.top=a.area(0,110,10,10).top;
        c.masks={{b.left,b.top,b.right,b.top+1}};
        a.frame.parts={c};a.motion();
        auto out=a.list();
        assert(out.size()==1&&out[0].hwnd==key&&out[0].sliding);
        assert(out[0].edges==(West|East|Lip)&&std::abs(out[0].rect.top-whole.top)<=1);
        Graph graph;
        const Box screen=a.area(-100,-100,1200,950);
        graph.build({{{screen,screen,{},dpi}},out});
        int count=0;
        for(auto& s:graph.surfaces)if(s.hwnd==key){
            assert(s.a.y>b.top&&s.kind!=Kind::Shelf);++count;
        }
        assert(count==3);
    }
    a.frame.parts={card(144)};a.motion();
    assert(a.list().size()==1&&a.list()[0].hwnd==key&&a.list()[0].edges==(Rail|Lip|West|East));
    a.frame.parts.front().masks={a.frame.parts.front().rect};
    a.motion();assert(a.list().empty());
    // A clipped outline and its matching seams cannot cover a virtual
    // divider's protected interval.
    a.frame.parts={card(180),{8,InteriorKind::Seam,a.area(100,180,260,1),false,{a.area(160,171,103,20)}}};
    a.publish();
    auto out=a.list();assert(out.size()==2&&out[1].masks.size()==1);
    assert(out[1].masks[0].right==a.frame.parts[1].rect.right);
}
static void ambiguityAndDropout(){
    Lab a;
    auto card=[&](int y){return visual(91,a.area(250,y,250,120));};
    auto lower=card(357);lower.id=92;
    a.frame.parts={card(209),lower};a.publish();
    a.frame.parts={card(283)};a.motion();assert(a.list().empty()); // either old row could match
    a.motion();assert(a.list().size()==1&&a.counter==3);
    a.frame.parts={card(89)};a.motion();assert(a.list().empty()); // jump to a different row
    a.motion();const auto key=a.list().front().hwnd;
    a.frame.parts={card(116)};a.motion();
    a.frame.parts={visual(100,a.area(260,145,232,1),InteriorKind::Seam)};a.motion();
    auto out=a.list();
    assert(out.size()==1&&out[0].hwnd==key&&out[0].edges==Rail&&out[0].masks.size()==2);
    a.update(true);
    assert(a.list().size()==1&&a.list()[0].hwnd==key&&a.list()[0].sliding);
    a.frame.parts={card(167)};a.motion();assert(a.list().front().hwnd==key);
    a.frame.parts.clear();a.motion();assert(a.list().empty()); // no measured edge, no contact
    a.frame.parts={card(200)};a.motion();assert(a.list().empty());
    a.motion();assert(a.list().front().hwnd!=key);

    Lab b;
    auto line=visual(31,b.area(270,187,380,1),InteriorKind::Seam);
    b.frame.parts={line};b.publish();
    const auto first=b.list().front().hwnd;
    auto joint=line;joint.id=93;joint.supplemental=false;
    line.rect.top+=51;line.rect.bottom+=51;
    b.frame.parts={joint,line};b.update();
    assert(b.list().size()==1&&b.list()[0].hwnd==first);
    b.update();assert(b.list().size()==2&&b.list()[1].hwnd!=first);
}
static void popups(int dpi){
    Lab a(dpi);
    auto menu=[&](int x,int y){return InteriorPart{19,InteriorKind::Popup,a.area(x,y,270,180),false,{}};};
    auto below=visual(89,a.area(150,210,615,306));
    a.frame.parts={below};a.publish();
    const auto key=a.list().front().hwnd;
    a.frame.parts.push_back(menu(230,150));
    a.update();
    assert(a.list().size()==1&&a.list().front().masks.size()==1); // mask before first foothold
    a.update();auto out=a.list();
    assert(out.size()==2&&out[1].hwnd==key&&out[0].interior==Interior::Popup);
    auto popup=out[0].hwnd;
    a.frame.parts[1]=menu(330,225);
    a.update();out=a.list();
    assert(out.size()==2&&out[0].hwnd==popup&&out[0].sliding);
    assert(out[1].hwnd==key&&!out[1].sliding);
    a.frame.parts.pop_back();a.motion();assert(a.list().size()==2);
    a.update();assert(a.list().size()==1&&a.list().front().masks.empty());
    auto floating=visual(31,a.area(245,244,615,306));
    a.frame.parts={floating};a.motion();
    assert(a.list().size()==1&&a.list().front().hwnd==key&&a.list().front().sliding);
    a.frame.parts.front().rect=a.area(245,244,320,105);a.motion();assert(a.list().empty());
}
int main(){
    checkDpi(96);checkDpi(192);
    for(int dpi:{96,120,144,168,192,288,384}){status(dpi);localDocks(dpi);lift(dpi);}
    reorder();resize();structuralSeams();
    for(int dpi:{96,120,144,168,192,288,384}){scrolling(dpi);croppedCards(dpi);popups(dpi);}
    ambiguityAndDropout();
    std::cout<<"PASS interior geometry: 96-384 DPI, stable UIA reorder, docking, status rails, masks, timeout, resize, scrolling cards, popups"<<std::endl;
}
