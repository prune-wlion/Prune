#include "contrast_edges.h"
#include "interior_terrain.h"
#include "playground.h"
#include <chrono>
#include <cassert>
#include <cstdio>
#include <random>

using namespace prune::terrain;
using namespace contrast;
namespace {
constexpr int w=1440,h=960;
const Box client{-1480,110,-40,1070};
InteriorFrame sample(const std::vector<Pixel>& image,int dpi,Box area=client,Box pet={},FootWatch watch={}){
    InteriorFrame result;
    result.client=area;
    result.watch=watch;
    const int w=area.width(),h=area.height();
    std::vector<Boundary> edges;
    Outlines outlines;
    for(bool wall:{false,true}){
        int length=wall?h:w,depth=wall?w:h;
        int n=sampleCount(length,dpi);
        std::vector<Pixel> strip(n*depth);
        const int sw=wall?depth:n,sh=wall?n:depth;
        std::vector<Box> own;
        if(pet.width()>0)own.push_back({pet.left*sw/w,pet.top*sh/h,
            (pet.right*sw+w-1)/w,(pet.bottom*sh+h-1)/h});
        Samples s{strip.data(),n,length,depth,wall,&own};
        for(int j=0;j<n;++j)for(int i=0;i<depth;++i){
            const int x=wall?i:j,y=wall?j:i;
            strip[y*sw+x]=!own.empty()&&own.front().contains(x,y)?missing:
                wall?image[s.center(j)*w+i]:image[i*w+s.center(j)];
        }
        find(s,dpi,edges,&outlines);
    }
    append(edges,result,dpi,outlines);
    return result;
}
// Artificial rounded rectangles, including an edge-to-edge noisy image,
// narrow strokes of a contrasting caption and a one-pixel perimeter.
void rounded(std::vector<Pixel>& p,int width,Box box,int radius,Pixel ink,Pixel fill,int photo=0){
    const int height=int(p.size())/width;
    std::mt19937 noise(51392);
    for(int y=std::max(0,box.top);y<std::min(height,box.bottom);++y)
        for(int x=box.left;x<box.right;++x){
            const int dx=std::min(x-box.left,box.right-x-1),dy=std::min(y-box.top,box.bottom-y-1);
            const int a=std::max(0,radius-dx),b=std::max(0,radius-dy);
            if(a*a+b*b>radius*radius)continue;
            Pixel q=a*a+b*b>(radius-1)*(radius-1)?ink:fill;
            if(photo&&dx>photo&&y<box.bottom-32)q=noise()&0xffffff;
            if(photo&&dx>32&&dy>9&&dy<28&&y>box.bottom-32&&x%12<3)q=0xdddddd;
            p[y*width+x]=q;
        }
}
void cardSuite(int dpi){
    constexpr int width=1705,height=1066;
    const Box area{-1911,87,-1911+width,87+height};
    std::vector<Pixel> p(width*height);
    auto locate=[&](Box wanted,const InteriorFrame& f){
        for(const auto& part:f.parts){
            if(!part.supplemental||part.kind!=InteriorKind::Card)continue;
            const Box r=part.rect;
            if(std::abs(r.left-area.left-wanted.left)>1||std::abs(r.right-area.left-wanted.right)>1)continue;
            if(wanted.top>=0&&std::abs(r.top-area.top-wanted.top)>1)continue;
            if(wanted.bottom<=height&&std::abs(r.bottom-area.top-wanted.bottom)>1)continue;
            if(wanted.top<0||wanted.bottom>height){
                assert(part.masks.size()==1);
                const auto m=part.masks.front();
                assert(m.width()==r.width()&&m.height()==1);
                assert(wanted.top<0?m.top==r.top:m.bottom==r.bottom);
            }else assert(part.masks.empty());
            return true;
        }
        std::fprintf(stderr,"missing box dpi %d (%d,%d - %d,%d), %zu parts\n",
            dpi,wanted.left,wanted.top,wanted.right,wanted.bottom,f.parts.size());
        for(auto& part:f.parts)std::fprintf(stderr,"%d: %d,%d - %d,%d\n",int(part.kind),
            part.rect.left-area.left,part.rect.top-area.top,part.rect.right-area.left,part.rect.bottom-area.top);
        return false;
    };
    for(int top:{299,287,126,-103,789}){
        std::fill(p.begin(),p.end(),0x101010);
        const Box boxes[]={{128,top,470,top+412},{502,top,1190,top+412},{1222,top,1564,top+412}};
        for(Box box:boxes)rounded(p,width,box,22,0x292929,0,box.width()>500?174:16);
        const auto f=sample(p,dpi,area);
        for(Box box:boxes)assert(locate(box,f));
        assert(f.parts.size()==3);
        if(top==299){
            auto lower=boxes[1];
            lower.top+=444;lower.bottom+=444;
            rounded(p,width,lower,22,0x292929,0,174);
            // A standing pet hides part of the photo's top border.
            auto covered=sample(p,dpi,area,{742,215,883,326});
            for(Box box:boxes)assert(locate(box,covered));
            assert(locate(lower,covered));
            assert(covered.parts.size()==4);
        }
    }
    // A low-contrast white menu, with a graduated shadow outside its edge.
    std::fill(p.begin(),p.end(),0xf8f8f8);
    const Box menu{1107,145,1489,612};
    for(int i=8;i>=1;--i){
        Pixel shadow=(232+2*i)*0x010101;
        rounded(p,width,{menu.left-i,menu.top-i,menu.right+i,menu.bottom+i},12+i,shadow,shadow);
    }
    rounded(p,width,menu,12,0xffffff,0xffffff);
    for(int y=menu.top+22;y<menu.bottom-14;y+=30)
        for(int x=menu.left+32;x<menu.right-140;x+=13)p[y*width+x]=0x111111;
    assert(locate(menu,sample(p,dpi,area)));
    // Interrupted portions of a faint edge can be recovered from its mates.
    std::fill(p.begin(),p.end(),0xf8f8f8);
    rounded(p,width,menu,12,0xffffff,0xffffff);
    for(int i=0;i<57;++i)p[menu.top*width+menu.left+117+i]=0xf8f8f8;
    assert(locate(menu,sample(p,dpi,area)));
    // A periodic pattern can alias into apparent corners at the sampling
    // pitch. Long bare rules may remain seams, but must not produce cards.
    for(int y=0;y<height;++y)for(int x=0;x<width;++x)
        p[y*width+x]=(x%16<6||y%17<6)?0xaaaaaa:0;
    for(auto& part:sample(p,dpi,area).parts)assert(part.kind==InteriorKind::Seam);
    std::printf("PASS %d DPI synthetic dark carousel, scroll clipping, light menu and broken edges\n",dpi);
}
void softRim(){
    // Fractional rasterisation leaves a 2,10,10,2 intensity profile.
    std::vector<Pixel> im(w*h,0x262626);
    for(int y=188;y<367;++y)for(int x=515;x<722;++x){
        const int d=std::min({x-515,721-x,y-188,366-y});
        if(d<4)im[y*w+x]=d==0||d==3?0x282828:0x303030;
    }
    const auto frame=sample(im,120);
    assert(std::any_of(frame.parts.begin(),frame.parts.end(),[](const auto& p){
        const auto b=p.rect;
        return p.kind==InteriorKind::Card&&b.left==client.left+515&&b.top==client.top+188&&
               b.right==client.left+722&&b.bottom==client.top+367;
    }));
    puts("PASS 125% faint symmetric rim, four outer edges");
}
void coveredSeam(){
    // Negative desktop origin. Two large riders briefly mask one whole
    // divider while the other two dividers continue to move.
    std::uint64_t serial=0;
    auto frame=[](int dy,bool missing,bool two=true){
        InteriorFrame f;f.client=client;f.sampledMs=1000;
        for(int top:{160,340,520}){
            if((top==340&&missing)||(top==520&&!two))continue;
            const int y=client.top+top+dy;
            InteriorPart part{Window(top),InteriorKind::Seam,{client.left+310,y,client.left+606,y+1},false,{}};
            part.supplemental=true;f.parts.push_back(part);
        }
        return f;
    };
    InteriorTracks stable;
    auto first=frame(0,false);
    stable.accept(first,96,serial);stable.acceptMotion(first,96,serial);
    Window id=0;
    for(const auto& t:stable.tracks)if(t.bounds.top==340)id=t.token;
    assert(id);
    auto occluded=[&](const InteriorTracks& t,int dy,bool two=true){
        auto f=frame(dy,true,two);
        f.watch=t.watch(id,0);
        f.watch.own={{client.left+300,client.top+200,client.left+475,client.top+400},
                     {client.left+475,client.top+300,client.left+626,client.top+500}};
        return f;
    };
    auto held=stable;
    auto firstMotion=occluded(held,17);
    held.acceptMotion(firstMotion,96,serial);
    assert(held.watch(id,0).slots[0].box.top==357);
    // A concurrent structural reply carries the very same motion frame.
    held.accept(firstMotion,96,serial,true);
    assert(held.watch(id,0).slots[0].box.top==357);
    auto restored=held,expired=held;
    auto back=frame(7,false);back.watch=held.watch(id,0);back.sampledMs=1029;
    restored.acceptMotion(back,96,serial);
    assert(restored.watch(id,0).slots[0].box.top==347);
    auto f=occluded(held,24);f.sampledMs=1091;
    expired.acceptMotion(f,96,serial);
    assert(!expired.watch(id,0).active());
    for(int i=0;i<4;++i){
        auto t=stable;
        auto gone=occluded(t,17,i!=0);
        if(i==1)gone.watch.own.clear();
        if(i==2)gone.covers.push_back({client.left+300,client.top+300,client.left+500,client.top+400});
        if(i==3){gone.parts[1].rect.top-=13;gone.parts[1].rect.bottom-=13;}
        t.acceptMotion(gone,96,serial);
        assert(!t.watch(id,0).active());
    }
    puts("PASS masked divider follows corroborated scroll only, expiry, reveal, foreign cover, inconsistent peers");
}
void fineRims(int dpi){
    std::vector<Pixel> im(w*h,0x242424);
    // No text, image or app identity, just an outline and a faint surface.
    for(int y=208;y<428;++y)for(int x=112;x<474;++x){
        if(std::min({x-112,473-x,y-208,427-y})<4)im[y*w+x]=0x2e2e2e;
        im[y*w+x+610]=0x282828;
    }
    for(int x=100;x<w-100;x++)im[664*w+x]=0x282828;
    auto view=sample(im,dpi);
    for(int left:{112,722})assert(std::any_of(view.parts.begin(),view.parts.end(),[&](const auto& part){
        return part.kind==InteriorKind::Card&&part.rect.left==client.left+left&&part.rect.top==client.top+208;
    }));
    assert(std::any_of(view.parts.begin(),view.parts.end(),[](const auto& part){
        return part.kind==InteriorKind::Seam&&part.rect.top==client.top+664;
    }));
    // Force the aliasing case: every sample lands on its own glyph.
    std::vector<Pixel> strip(96*330,0x161616);
    for(int j=0;j<96;++j)for(int k=0;k<5+(j%7);k++)strip[(98+k)*96+j]=0xcacaca;
    std::vector<Boundary> found;
    find({strip.data(),96,1440,330,false},dpi,found);
    assert(found.empty());
}
// Exercise the real scan, deduplication, confirmation, terrain graph and
// contact solver. Keep the two banks separate to avoid creating rectangles.
void seamCapacity(int dpi){
    const int scale=dpi/96;
    const Box rect{0,0,2800*scale,1500*scale};
    auto scan=[&](int nh,int nv){
        const int stride=rect.width();
        std::vector<Pixel> image(stride*rect.height(),0x151515);
        for(int i=0;i<nh;++i)for(int x=50*scale;x<1160*scale;++x)
            image[(80+20*i)*scale*stride+x]=0x454545;
        for(int i=0;i<nv;++i)for(int y=65*scale;y<1450*scale;++y)
            image[y*stride+(1360+20*i)*scale]=0x454545;
        auto frame=sample(image,dpi,rect);
        int h=0,v=0;
        for(const auto& p:frame.parts){
            assert(p.supplemental&&p.kind==InteriorKind::Seam);
            if(p.rect.height()>p.rect.width())++v;else ++h;
        }
        assert(h==std::min(nh,60)&&v==std::min(nv,60));
        return frame;
    };
    scan(65,4);
    scan(3,66);
    auto f=scan(65,66);
    InteriorTracks tracks;
    std::uint64_t serial=0;
    tracks.accept(f,dpi,serial);
    assert(tracks.pending());
    tracks.acceptMotion(f,dpi,serial);
    assert(!tracks.pending()&&serial==120);
    auto scene=[&](){
        Snapshot s{{{rect,rect,{},dpi}},{}};
        tracks.append(s.windows,56,rect);
        assert(s.windows.size()==120);
        s.windows.push_back({56,1,rect,L"fixture"});
        return s;
    };
    auto before=scene();
    Graph g;g.build(before);
    int top=-1,wall=-1,rails=0,walls=0;
    for(int i=0;i<int(g.surfaces.size());++i){
        const auto& s=g.surfaces[i];
        if(s.interior!=Interior::Divider)continue;
        if(s.kind==Kind::Shelf){++rails;if(s.a.y==(80+59*20)*scale)top=i;}
        if(s.kind==Kind::Left){++walls;if(s.a.x==(1360+59*20)*scale)wall=i;}
    }
    assert(rails==60&&walls==60&&top>=0&&wall>=0);
    Ride pets[2]{Ride(false),Ride(true)};
    prune::Placement bodies[2];
    for(int i=0;i<2;++i){
        auto& p=bodies[i];p.crawler(i);p.screens({{0,0,rect.width(),rect.height(),dpi}});
        p.gravity(true);p.restore(200,200,48,true);
        const int id=i?wall:top;
        auto a=g.surfaces[id].a;
        assert(pets[i].place(p,before,g,id,i?Point{a.x,500.*scale}:Point{500.*scale,a.y}));
    }
    auto shifted=f;
    for(auto& p:shifted.parts){
        auto& b=p.rect;
        if(b.width()>b.height()){b.top+=4*scale;b.bottom+=4*scale;}
        else {b.left+=4*scale;b.right+=4*scale;}
    }
    using Clock=std::chrono::steady_clock;
    const auto start=Clock::now();
    for(int step=0;step<21;++step){
        assert(tracks.acceptMotion(step%2?f:shifted,dpi,serial));
        assert(serial==120&&!tracks.pending());
    }
    auto us=std::chrono::duration<double,std::micro>(Clock::now()-start).count()/21;
    auto after=scene();
    Graph moved;moved.build(after);
    for(int i=0;i<2;++i){
        const auto token=pets[i].foot.owner;
        pets[i].refresh(bodies[i],after,moved,{},&g,1./30);
        assert(pets[i].bound&&!pets[i].flight()&&pets[i].foot.owner==token);
        const auto pt=pets[i].foot.point;
        assert(i?pt.x==(1360+59*20+4)*scale:pt.y==(80+59*20+4)*scale);
    }
    std::printf("PASS %d DPI 60 horizontal + 60 vertical, 60th contacts follow, mean tracking %.1f us\n",dpi,us);
    if(dpi!=96)return;
    // Even a flood of rejected horizontal candidates must not starve
    // the second sweep. The vertical test strip contains one real wall.
    std::vector<Boundary> crowded(256,{{0,4,1040,5},999,false});
    std::vector<Pixel> strip(96*440,0x101010);
    for(int row=0;row<96;++row)strip[row*440+272]=0x474747;
    find({strip.data(),96,1400,440,true},dpi,crowded);
    InteriorFrame onlyWall;onlyWall.client=rect;
    append(crowded,onlyWall,dpi);
    assert(onlyWall.parts.size()==1&&onlyWall.parts.front().rect.left==272);

    // A full native survey must not evict either axis or any of the 48 cards.
    f.client.bottom=3100;
    for(int i=0;i<40;++i)f.parts.push_back({Window(i+1),InteriorKind::Toolbar,
        {35,1560+34*i,560,1578+34*i},true,{}});
    for(int i=0;i<48;++i){
        int x=620+(i%8)*250,y=1600+(i/8)*200;
        f.parts.push_back({Window(100+i),InteriorKind::Card,{x,y,x+210,y+126},false,{}});
        f.parts.back().supplemental=true;
    }
    tracks.accept(f,dpi,serial);tracks.accept(f,dpi,serial);
    assert(tracks.tracks.size()==200&&!tracks.pending());
    const auto issued=serial;
    std::reverse(f.parts.begin(),f.parts.end());
    tracks.accept(f,dpi,serial);
    tracks.acceptMotion(f,dpi,serial);
    assert(serial==issued&&!tracks.pending());
    std::vector<WindowInfo> published;
    tracks.append(published,56,f.client);
    auto count=[&](Interior k){return std::count_if(published.begin(),published.end(),
        [=](const auto& w){return w.interior==k;});};
    assert(count(Interior::Toolbar)==32&&count(Interior::Card)==48&&count(Interior::Divider)==120);
    std::printf("PASS 200 contacts after overflow, reordering and motion refresh (32 + 48 + 60 + 60)\n");
}
// Stacked sections on a right-hand sidebar. The layered sprite excludes
// 5-6 columns out of 16-17. A previously hidden line used to inherit the
// rider when its neighbour vanished under the pet, and vice versa.
void sidebar(int dpi){
    auto px=[&](int n){return MulDiv(n,dpi,96);};
    const Box view{0,0,px(1707),px(1018)};
    const int a=px(445),b=px(555),left=px(1253),right=px(1549);
    const int x=px(1352),cy=px(48);
    const int pad=int(std::ceil(.81*cy)),up=int(std::ceil(.95*cy))+int(std::round(.505*cy));
    const int down=int(std::ceil(.75*cy))-int(std::round(.505*cy));
    std::vector<Pixel> image(view.width()*view.height(),0x0d1117);
    auto paint=[&](int delta,bool removed=false){
        std::fill(image.begin(),image.end(),0x0d1117);
        for(int row:{a,b,px(667),px(787)})if(!removed||row!=b)
            for(int j=left;j<right;++j)image[(row+delta)*view.width()+j]=0x30363d;
    };
    paint(0);
    auto scan=[&](int at,int y,FootWatch w={}){
        return sample(image,dpi,view,{at-pad,y-up,at+pad,y+down},w);
    };
    for(bool zy:{false,true}){
        paint(0);
        InteriorTracks t;
        std::uint64_t serial=0;
        auto initial=scan(x,a);
        t.accept(initial,dpi,serial);t.acceptMotion(initial,dpi,serial);
        auto scene=[&](){
            Snapshot s{{{view,view,{},dpi}},{}};
            t.append(s.windows,86,view);
            s.windows.push_back({86,11,view,L"fixture"});
            return s;
        };
        Snapshot s=scene();Graph g;g.build(s);
        Ride r(zy);prune::Placement body;body.crawler(zy);
        body.screens({{0,0,view.width(),view.height(),dpi}});
        body.gravity(true);body.restore(x,b-cy/2,48,true);
        const Point foot{double(x),double(b)};
        assert(r.place(body,s,g,nearest(g,foot),foot));
        const Window id=r.foot.owner;
        auto watch=[&](){return t.watch(zy?0:id,zy?id:0);};
        auto update=[&](InteriorFrame f,int i){
            f.sampledMs=1000+i*31;
            if(i%5)t.acceptMotion(f,dpi,serial);
            else t.accept(f,dpi,serial);
            const auto old=g;
            s=scene();g.build(s);
            r.refresh(body,s,g,{},&old,.031);
            r.tick(.01,body,s,g,{},false);
        };
        for(int i=0;i<18;++i){
            const int at=i<12?x:i%2?left+px(10):right-px(10);
            update(scan(at,int(r.foot.point.y),watch()),i);
            assert(r.bound&&!r.flight()&&r.foot.owner==id&&r.foot.point.y==b);
        }
        int frame=18;
        // Coherent scrolling can legitimately carry all four lines, even
        // more than half a row and on a reversal.
        for(int dy:{-12,-74,-70,-15,0}){
            paint(px(dy));
            update(scan(x,int(r.foot.point.y),watch()),frame++);
            assert(r.bound&&!r.flight()&&r.foot.owner==id&&r.foot.point.y==b+px(dy));
        }
        paint(0,true);
        update(scan(x,b,watch()),frame);
        assert(r.flight()&&r.foot.point.y==b);
    }
    // Even when neither flank can be measured, don't adopt an unrelated
    // separator. A completely new support needs its own confirmation.
    for(bool wall:{false,true}){
        InteriorFrame f;f.client=view;
        auto only=[&](int y){
            InteriorPart line{31,InteriorKind::Seam,
                wall?Box{y,px(220),y+1,px(510)}:Box{left,y,right,y+1},false,{}};
            line.supplemental=true;f.parts={line};
        };
        InteriorTracks t;std::uint64_t serial=0;
        only(b);t.accept(f,dpi,serial);t.acceptMotion(f,dpi,serial);
        const auto old=t.tracks.at(0).token;assert(old);
        only(a);t.acceptMotion(f,dpi,serial);
        assert(t.pending()&&t.tracks[0].token==0);
        t.acceptMotion(f,dpi,serial);assert(!t.pending()&&t.tracks[0].token!=old);
    }
    std::printf("PASS %d DPI sidebar: two riders, stationary, masked ends, real scrolling, removal and unmatched rows\n",dpi);
}
void suite(int dpi){
    std::vector<Pixel> im(w*h);
    for(auto bg:{0x111014u,0xf5f5f5u}){
        std::fill(im.begin(),im.end(),bg);
        assert(sample(im,dpi).parts.empty());
        // Fragmented glyph strokes and short dashes do not form a rail.
        for(int y=42;y<h-5;y+=24)for(int x=18;x<w-6;x+=13)
            for(int j=0;j<4;++j)im[(y+j)*w+x+j/2]=bg^0xfafafa;
        assert(sample(im,dpi).parts.empty());
        auto code=bg==0xf5f5f5?0xdddddd:0x202020;
        for(int y=42;y<920;y++)im[y*w+421]=code;
        for(int x=276;x<1310;++x)im[w*653+x]=code;
        for(int y=706;y<716;++y)for(int x=0;x<w;++x)im[y*w+x]=missing;
        auto a=sample(im,dpi);
        auto check=[&](const InteriorFrame& f,int y,bool vertical){
            for(auto& part:f.parts){
                auto b=part.rect;
                assert(part.supplemental&&part.kind==InteriorKind::Seam);
                if((vertical?b.height()>b.width():b.width()>b.height())&&
                    std::abs((vertical?b.left-client.left:b.top-client.top)-y)<=1)return true;
            }
            return false;
        };
        assert(check(a,653,false)&&check(a,421,true)&&!check(a,706,false));
        InteriorTracks t;
        std::uint64_t serial=0;
        auto active=[&]{int count=0;for(auto& p:t.tracks)count+=!!p.token;return count;};
        t.accept(a,dpi,serial);assert(!active());
        t.accept(a,dpi,serial);assert(active()>=2);
        // New frames without the line retire the old contact immediately.
        std::fill(im.begin(),im.end(),bg);
        for(int i=0;i<6;++i){
            for(int x=0;x<w;x++)im[(715+i)*w+x]=code;
            auto b=sample(im,dpi);
            assert(check(b,715,false));
            if(!i){t.accept(b,dpi,serial);assert(!active());}
            t.accept(b,dpi,serial);
            assert(active()==1);
        }
        std::fill(im.begin(),im.end(),missing);
        assert(sample(im,dpi).parts.empty());
        std::mt19937 rng(649335);
        for(int frame=0;frame<6;++frame){
            for(auto& q:im)q=rng()&0xffffff;
            assert(sample(im,dpi).parts.empty());
        }
    }
    // The foreground line must remain stable when a pet stands on it.
    std::vector<Pixel> scan(88*240,0x141414);
    std::vector<Box> pet{{29,112,39,126}};
    for(int i=0;i<88;++i)scan[120*88+i]=(i>=29&&i<39)?missing:0x464646;
    std::vector<Boundary> found;
    find({scan.data(),88,1440,240,false,&pet},dpi,found);
    assert(found.size()==1&&found[0].box.width()==1440);
    found.clear();
    find({scan.data(),88,1440,240,false},dpi,found);
    assert(found.size()==2);
    std::printf("PASS %d DPI negative client, sparse 1px and 6px rails, masks, low contrast, fragmented strokes, noise, confirmation, retirement\n",dpi);
}
}
int main(){softRim();coveredSeam();for(int dpi:{96,120,144,192,240}){sidebar(dpi);suite(dpi);cardSuite(dpi);if(dpi<=192)fineRims(dpi);if(dpi==96||dpi==192)seamCapacity(dpi);}}
