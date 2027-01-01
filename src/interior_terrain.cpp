#include "interior_terrain.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <tuple>

namespace prune::terrain {
namespace {
Box shift(Box r,int dx,int dy){return {r.left+dx,r.top+dy,r.right+dx,r.bottom+dy};}
int difference(Box a,Box b){
    return std::max({std::abs(a.left-b.left),std::abs(a.right-b.right),
                     std::abs(a.top-b.top),std::abs(a.bottom-b.bottom)});
}
bool touches(Box a,Box b){
    return a.top<b.bottom&&a.bottom>b.top&&a.left<b.right&&a.right>b.left;
}
bool valid(Box b){
    constexpr int limit=1<<23;
    return b.left<b.right&&b.top<b.bottom&&b.left>-limit&&b.top>-limit&&
           b.right<limit&&b.bottom<limit;
}
bool within(Box r,Box c){
    return valid(r)&&r.left>=c.left&&r.right<=c.right&&r.top>=c.top&&r.bottom<=c.bottom;
}
unsigned dock(Box r,Box c,double scale){
    if(!within(r,c))return 0;
    // A generic Pane may be a document. Only use a narrow side dock
    // or a shallow dock at the bottom of its client.
    const double seam=12*scale;
    const bool left=r.left-c.left<=seam,right=c.right-r.right<=seam;
    if(left!=right&&r.height()>=std::max(124*scale,.43*c.height())&&
       r.width()>=32*scale&&r.width()<=.43*c.width()){
        unsigned edges=left?East:West;
        if(r.top-c.top>=48*scale&&r.width()>=76*scale)edges|=Rail;
        return edges;
    }
    if(c.bottom-r.bottom<=seam&&r.height()>=52*scale&&r.height()<.46*c.height()&&
       r.width()>=std::max(154*scale,.48*c.width()))return Rail;
    return 0;
}
using Track=InteriorTracks::Track;
bool structure(const InteriorPart& part,const InteriorFrame& frame,double scale,Track& t) {
    const Box c=frame.client,r=part.rect;
    if(!part.id||!within(r,c)||part.masks.size()>192)return false;
    const int width=r.width(),height=r.height();
    t.kind=part.kind;t.contour=part.contour;
    t.supplemental=part.supplemental;
    if(t.supplemental&&((part.kind!=InteriorKind::Seam&&part.kind!=InteriorKind::Card)||
                       part.native||part.direct||part.moving))return false;
    t.slot=part.id;t.direct=part.direct;t.native=part.native;t.bounds=shift(r,-c.left,-c.top);
    const double seam=12*scale;
    const bool left=r.left-c.left<=seam,right=c.right-r.right<=seam;
    const bool bottom=c.bottom-r.bottom<=seam;
    if(part.kind==InteriorKind::Card||part.kind==InteriorKind::Popup){
        const bool card=part.kind==InteriorKind::Card;
        const bool topOnly=card&&t.supplemental&&height<std::lround(56*scale)&&
            part.masks.size()==1&&part.masks[0].left==r.left&&part.masks[0].right==r.right&&
            part.masks[0].top==r.bottom-1&&part.masks[0].bottom==r.bottom;
        if(width<std::lround((card?86:64)*scale)||height<std::lround((topOnly?28:card?56:30)*scale)||
           (left&&right&&bottom&&r.top-c.top<=seam))return false;
        t.type=card?Interior::Card:Interior::Popup;
        if(r.top>c.top)t.edges|=Rail;
        if(!topOnly){
            if(r.bottom<c.bottom)t.edges|=Lip;
            if(r.left>c.left)t.edges|=West;
            if(r.right<c.right)t.edges|=East;
        }
    }else if(part.kind==InteriorKind::Toolbar){
        t.type=Interior::Toolbar;
        if(height>width){
            // A real, docked vertical toolbar can support a grip along
            // its inner side. Floating palettes and icon clusters cannot.
            if(left==right||width<16*scale||width>96*scale||
               height<std::max({96*scale,3.*width,.18*c.height()}))return false;
            t.edges=left?East:West;
        }else{
            if(height<12*scale||height>100*scale||width<std::max(76*scale,2.5*height))return false;
            if(r.top-c.top>=seam)t.edges|=Rail;
            if(!bottom)t.edges|=Lip;
            if(height>=24*scale){
                if(!left)t.edges|=West;
                if(!right)t.edges|=East;
            }
        }
    }else if(part.kind==InteriorKind::Status){
        // A window-wide status bar offers just its upper edge. A small
        // status message in the content area is never a platform.
        if(!bottom||r.top-c.top<seam||height<12*scale||height>54*scale||
           width<std::max(160*scale,.55*c.width()))return false;
        t.type=Interior::Panel;t.edges=Rail;
    }else if(part.kind==InteriorKind::Pane){
        t.edges=dock(r,c,scale);
        t.type=Interior::Panel;
    }else if(part.kind==InteriorKind::Separator||part.kind==InteriorKind::Thumb||
             part.kind==InteriorKind::Seam||part.kind==InteriorKind::BrowserJoint){
        const bool v=height>width;
        const bool browser=part.kind==InteriorKind::BrowserJoint;
        if(browser&&v)return false;
        const double length=v?height:width,thickness=v?width:height;
        // A verified local seam may span only one column of a wide host.
        // An uncorroborated separator still needs the stronger global test.
        const auto minimum=(part.kind==InteriorKind::Seam||browser)?56*scale:std::max(128*scale,.31*(v?c.height():c.width()));
        if(thickness>18*scale||length<minimum||
           length<10*thickness)return false;
        if(v?(left||right):(bottom||r.top-c.top<seam))return false;
        // A thumb alone might just be a scrollbar. Require a matching
        // container on one side as structural evidence.
        if(part.kind==InteriorKind::Thumb){
            bool aligned=false;
            for(const auto& p:frame.parts)if(p.kind==InteriorKind::Pane&&p.id&&p.id!=part.id){
                const auto b=p.rect;
                const unsigned edges=dock(b,c,scale);
                if(!(edges&(v?West|East:Rail)))continue;
                int overlap=v?std::min(b.bottom,r.bottom)-std::max(b.top,r.top):
                              std::min(b.right,r.right)-std::max(b.left,r.left);
                int gap=v?((edges&East)?b.right-r.left:r.right-b.left):r.bottom-b.top;
                if(std::abs(gap)<=2*scale&&overlap>=.8*length){aligned=true;break;}
            }
            if(!aligned)return false;
        }
        t.edges=v?West|East:Rail|Lip;
        t.type=browser?Interior::Toolbar:Interior::Divider;
    }
    for(Box m:part.masks){
        if(!valid(m))return false;
        if(!touches(r,m))continue;
        if(within(r,m))return false;
        if(t.type==Interior::Card){
            // A scan truncated by a viewport may prove three sides. A
            // one-pixel cut on the fourth side is not a measured ledge.
            if(m.left<=r.left&&m.right>=r.right){
                if(m.top<=r.top)t.clipped|=Rail;
                if(m.bottom>=r.bottom)t.clipped|=Lip;
            }
            if(m.top<=r.top&&m.bottom>=r.bottom){
                if(m.left<=r.left)t.clipped|=West;
                if(m.right>=r.right)t.clipped|=East;
            }
            t.edges&=~t.clipped;
        }
        const auto cut=shift(m,-c.left,-c.top);
        if(std::any_of(t.masks.begin(),t.masks.end(),[&](Box b){return within(cut,b);}))continue;
        t.masks.erase(std::remove_if(t.masks.begin(),t.masks.end(),
            [&](Box b){return within(b,cut);}),t.masks.end());
        t.masks.push_back(cut);
    }
    return t.edges!=0&&t.masks.size()<=32;
}
// Contrast measurements can describe a shorter portion of a real control,
// including a portion hidden by the provider's sibling masks. Yield to the
// structural edge on the shared interval, even where it is not walkable.
bool trimMirror(Track& t,const Track& first,double scale){
    const Box a=t.bounds,b=first.bounds;
    const double tol=std::max(3.,2*scale);
    if(t.type==Interior::Card){
        // Apply the structural interval only on the coincident side. A
        // divider crossing the middle of a card does not replace the box.
        auto trim=[&](unsigned side,bool wall,int line,Box cut){
            if(!(t.edges&side)||cut.width()<=0||cut.height()<=0)return;
            const bool same=wall?
                (((first.edges&West)&&std::abs(line-b.left)<=tol)||((first.edges&East)&&std::abs(line-b.right)<=tol)):
                (((first.edges&Rail)&&std::abs(line-b.top)<=tol)||((first.edges&Lip)&&std::abs(line-b.bottom)<=tol));
            if(!same)return;
            if((wall?cut.height()==a.height():cut.width()==a.width()))t.edges&=~side;
            else t.masks.push_back(cut);
        };
        const int x=std::max(a.left,b.left),y=std::max(a.top,b.top);
        const int u=std::min(a.right,b.right),v=std::min(a.bottom,b.bottom);
        trim(Rail,false,a.top,{x,a.top,u,a.top+1});
        trim(Lip,false,a.bottom,{x,a.bottom-1,u,a.bottom});
        trim(West,true,a.left,{a.left,y,a.left+1,v});
        trim(East,true,a.right,{a.right-1,y,a.right,v});
        return t.edges!=0&&t.masks.size()<=32;
    }
    const bool wall=t.edges&(West|East);
    const unsigned occupied=first.edges|first.clipped;
    auto close=[&](int p){return wall?(p>=a.left-tol&&p<=a.right+tol):
                                      (p>=a.top-tol&&p<=a.bottom+tol);};
    if(wall?!(((occupied&West)&&close(b.left))||((occupied&East)&&close(b.right))):
             !(((occupied&Rail)&&close(b.top))||((occupied&Lip)&&close(b.bottom))))return true;
    Box m=wall?Box{a.left,std::max(a.top,b.top),a.right,std::min(a.bottom,b.bottom)}:
               Box{std::max(a.left,b.left),a.top,std::min(a.right,b.right),a.bottom};
    if(m.width()<=0||m.height()<=0)return true;
    const int remain=wall?std::max(m.top-a.top,a.bottom-m.bottom):std::max(m.left-a.left,a.right-m.right);
    if(remain<24||t.masks.size()>=32)return false;
    t.masks.push_back(m);
    return true;
}
std::vector<Track> structures(const InteriorFrame& f,double scale,const std::vector<Track>& previous,
                              bool motionOnly=false){
    std::vector<Track> next;
    if(motionOnly)for(const auto& t:previous)if(!t.supplemental)next.push_back(t);
    if(f.timedOut||!valid(f.client))return next;
    next.reserve(std::min(InteriorTracks::capacity,next.size()+f.parts.size()));
    std::size_t cards=0,seams[2]{};
    // Native rails take precedence over UIA mirrors. A genuine splitter
    // supersedes a coincident panel edge so the solver sees one contact.
    for(int pass=motionOnly?3:0;pass<5;++pass)for(auto& part:f.parts){
        const int priority=part.supplemental?(part.kind==InteriorKind::Card?3:4):
                           part.native?0:part.kind==InteriorKind::Pane?2:1;
        if(priority!=pass)continue;
        Track t;
        if(!structure(part,f,scale,t))continue;
        // A narrower gap between two panes can make the provider emit an
        // extra inferred seam exactly on a real bottom dock. Keep the
        // verified HWND and its contact through that layout transition.
        if(part.kind==InteriorKind::Seam&&!part.supplemental&&!part.direct&&
           (t.edges&Rail)&&t.masks.empty()&&std::any_of(f.parts.begin(),f.parts.end(),[&](const auto& p){
                if(p.kind!=InteriorKind::Pane||!p.direct||p.supplemental||p.moving||
                   !p.masks.empty()||p.rect.bottom!=f.client.bottom||
                   p.rect.top!=part.rect.top||p.rect.left!=part.rect.left||
                   p.rect.right!=part.rect.right)return false;
                Track dock;
                return structure(p,f,scale,dock)&&(dock.edges&Rail);
           }))continue;
        if(part.holdOnly){
            t.holdOnly=true;
            if(!t.supplemental||!t.masks.empty())continue;
            const auto r=t.bounds;
            if(t.kind==InteriorKind::Seam){
                if(std::none_of(f.watch.slots.begin(),f.watch.slots.end(),[&](const auto& p){
                    return p.token&&p.seam&&((t.edges&Rail)?
                        p.box.left==r.left&&p.box.right==r.right:p.box.top==r.top&&p.box.bottom==r.bottom);
                }))continue;
            }else if(t.type!=Interior::Card||std::none_of(previous.begin(),previous.end(),[&](const Track& p){
                return p.token&&p.supplemental&&p.type==Interior::Card&&!p.clipped&&
                    p.bounds.left==r.left&&p.bounds.right==r.right&&
                    std::abs(p.bounds.height()-r.height())<=2*scale&&
                    std::abs(p.bounds.top-r.top)<=440*scale;
            }))continue;
        }
        // Cached UIA and direct HWND reads are not atomic. A moving
        // candidate may retain an established identity, never acquire one.
        if(part.moving&&!part.direct){
            auto old=std::find_if(previous.begin(),previous.end(),[&](const Track& p){
                return p.token&&p.direct==part.moving&&p.kind==t.kind&&t.masks.empty()&&
                    p.bounds.width()==t.bounds.width()&&p.bounds.height()==t.bounds.height();
            });
            if(old==previous.end())continue;
            t.direct=old->direct;
        }
        const auto r=t.bounds;
        for(auto& first:next){
            if((t.slot==first.slot&&t.supplemental==first.supplemental)||(t.direct&&t.direct==first.direct)||
               difference(r,first.bounds)<=2*scale){t.edges=0;break;}
            if(t.supplemental&&!trimMirror(t,first,scale)){t.edges=0;break;}
            const auto b=first.bounds;
            if(t.type==Interior::Panel&&first.type==Interior::Divider){
                if(std::min(r.bottom,b.bottom)-std::max(r.top,b.top)>.7*r.height()){
                    if(std::abs(r.right-b.left)<=3*scale)t.edges&=~East;
                    if(std::abs(r.left-b.right)<=3*scale)t.edges&=~West;
                }
                if(std::min(r.right,b.right)-std::max(r.left,b.left)>.7*r.width()&&
                   std::abs(r.top-b.bottom)<=3*scale)t.edges&=~Rail;
            }
        }
        if(!t.edges)continue;
        // Visual passes follow structural passes. Only surviving, distinct
        // geometry consumes a slot. Bound motion-only samples here too.
        if(t.supplemental){
            const bool card=t.type==Interior::Card;
            auto& count=card?cards:seams[bool(t.edges&(West|East))];
            if(count>=(card?visualCardLimit:visualSeamsPerAxis))continue;
            ++count;
        }
        next.push_back(std::move(t));
    }
    const auto structural=next.size()-cards-seams[0]-seams[1];
    if(structural>InteriorTracks::base){
        // Never let a reordered provider evict the whole visible layout.
        // Prefer contacts already observed, then direct and explicit
        // evidence. Keep a share for each axis, even when all the long
        // splitters precede the horizontal panel joints in traversal order.
        auto rank=[&](const Track& a){
            bool seen=std::any_of(previous.begin(),previous.end(),[&](const Track& b){
                return a.kind==b.kind&&a.native==b.native&&a.direct==b.direct&&(a.edges&b.edges)&&
                       (!a.native||a.slot==b.slot)&&difference(a.bounds,b.bounds)<=2*scale;
            });
            const auto r=a.bounds;
            return std::make_tuple(!seen,!a.direct,!a.native,a.kind==InteriorKind::Pane,
                -std::max(r.width(),r.height()),r.top,r.left,a.slot);
        };
        using Score=decltype(rank(next.front()));
        std::vector<std::pair<Score,std::size_t>> order;
        for(std::size_t i=0;i<structural;++i)order.emplace_back(rank(next[i]),i);
        std::sort(order.begin(),order.end());
        std::vector<bool> keep(structural);
        std::size_t count=0,axes[2]={};
        for(auto& entry:order){
            const auto i=entry.second;
            auto& used=axes[bool(next[i].edges&(Rail|Lip))];
            if(used<InteriorTracks::base/4){++used;++count;keep[i]=true;}
        }
        for(auto& entry:order)if(!keep[entry.second]&&count<InteriorTracks::base){keep[entry.second]=true;++count;}
        std::vector<Track> selected;
        selected.reserve(InteriorTracks::base+next.size()-structural);
        for(std::size_t i=0;i<next.size();++i)
            if(i>=structural||keep[i])selected.push_back(std::move(next[i]));
        return selected;
    }
    return next;
}

// UIA traversal slots can move to another control when siblings are inserted
// or reordered. Match virtual controls only by a mutual, unambiguous nearest
// rectangle. A different slot can inherit only a stationary contact. Native
// handles and verified direct children take precedence over traversal order.
const Track* nearest(const Track& a,const std::vector<Track>& list){
    const Track* best=nullptr;
    int shortest=std::numeric_limits<int>::max();
    for(const auto& b:list){
        if(a.kind!=b.kind||a.native!=b.native||a.direct!=b.direct||!(a.edges&b.edges))continue;
        if(a.native&&a.slot!=b.slot)continue;
        const int delta=difference(a.bounds,b.bounds);
        if(delta==shortest)best=nullptr;
        else if(delta<shortest){shortest=delta;best=&b;}
    }
    return best;
}
bool continuous(const Track& old,const Track& t,Box from,Box to,double scale){
    const Box a=old.bounds,b=t.bounds;
    if(old.dragging){
        // During the gesture the verified splitter already followed the
        // pointer. Reconcile only a small residual on the same axis. A
        // recycled ordinal, a different span or a collapsed panel must
        // never carry the rider across the client on the release frame.
        if(from.width()!=to.width()||from.height()!=to.height()||old.edges!=t.edges)return false;
        const auto slack=std::max(3.,2*scale);
        const bool wall=t.edges&(West|East);
        const int tangent=wall?std::max(std::abs(a.top-b.top),std::abs(a.bottom-b.bottom)):
                               std::max(std::abs(a.left-b.left),std::abs(a.right-b.right));
        if(tangent>slack||difference(a,b)>((old.slot==t.slot)?24*scale:slack))return false;
        return old.token!=0;
    }
    if(old.supplemental!=t.supplemental)return difference(a,b)<=std::max(3.,2*scale);
    if(!old.token||(!t.direct&&old.slot!=t.slot))return difference(a,b)<=2*scale;
    const double limit=(t.native?76:46)*scale;
    // A dock growing with its client is not a jump. Check the motion of
    // the occupied edge in screen space during resize, and guard against
    // unrelated layout changes on the orthogonal axis as well.
    const unsigned edges=old.edges&t.edges;
    auto safe=[&](int delta,int growth,int origin,bool follows){
        if(!growth)return std::abs(delta)<=limit;
        if(follows&&std::abs(delta+origin)>limit)return false;
        return std::min(std::abs(delta),std::abs(delta-growth))<=limit;
    };
    const int dw=to.width()-from.width(),dh=to.height()-from.height();
    const int dx=to.left-from.left,dy=to.top-from.top;
    return safe(b.left-a.left,dw,dx,(edges&West)||a.width()==b.width())&&
           safe(b.right-a.right,dw,dx,edges&East)&&
           safe(b.top-a.top,dh,dy,(edges&Rail)||a.height()==b.height())&&
           safe(b.bottom-a.bottom,dh,dy,edges&Lip);
}

Window issue(std::uint64_t& serial){
    return (Window(1)<<(sizeof(Window)*8-1))|(++serial);
}
bool mobile(const Track& t){
    return t.supplemental||t.type==Interior::Card||t.type==Interior::Popup;
}

// The contrast scanner assigns new ordinals from top to bottom each time.
// Rectangles must agree in shape, not in ordinal. Only a measured opposite
// edge can establish how far a card moved when one side leaves the viewport.
struct Translation {
    std::size_t from,to;
    int dx=0,dy=0,votes=0;
    int distance()const{return std::max(std::abs(dx),std::abs(dy));}
};
// Parallel separators often generate thousands of possible pairings but
// only a few distinct displacement vectors. Count nearby votes once per
// vector. A vote sharing either endpoint is not independent evidence.
void voteForMotion(std::vector<Translation>& candidates,const std::vector<Track>& next,double scale){
    std::vector<Translation*> moving;
    for(auto& d:candidates)if(d.distance()&&next[d.to].supplemental)moving.push_back(&d);
    if(moving.size()<2)return;
    std::sort(moving.begin(),moving.end(),[](const auto* a,const auto* b){
        return std::tie(a->dx,a->dy)<std::tie(b->dx,b->dy);
    });
    const int tol=int(2*scale);
    for(auto first=moving.begin();first!=moving.end();){
        const auto& d=**first;
        std::array<int,InteriorTracks::capacity> from{},to{};
        int nearby=0;
        for(int x=d.dx-tol;x<=d.dx+tol;++x){
            auto it=std::lower_bound(moving.begin(),moving.end(),std::pair{x,d.dy-tol},
                [](const auto* p,const auto& v){return std::pair{p->dx,p->dy}<v;});
            for(;it!=moving.end()&&(*it)->dx==x&&(*it)->dy<=d.dy+tol;++it){
                ++nearby;++from[(*it)->from];++to[(*it)->to];
            }
        }
        do{
            auto& pair=**first;
            // Each (from,to) occurs once and was subtracted twice.
            pair.votes+=nearby-from[pair.from]-to[pair.to]+1;
            ++first;
        }while(first!=moving.end()&&(*first)->dx==d.dx&&(*first)->dy==d.dy);
    }
}
// A contact must win unambiguously at both endpoints. Keep the two
// nearest distances at the best score, including equal-distance ties.
struct Preference {
    int votes=-1,best=0,second=0;
    void consider(const Translation& d){
        if(d.votes>votes){
            votes=d.votes;best=d.distance();second=std::numeric_limits<int>::max();
        }else if(d.votes==votes){
            second=std::min(second,std::max(best,d.distance()));
            best=std::min(best,d.distance());
        }
    }
    bool accepts(const Translation& d,double scale)const{
        return d.votes==votes&&d.distance()==best&&second>best+std::max(3*scale,best/3.);
    }
};
bool translation(const Track& old,const Track& t,double scale,Translation& d){
    if(t.holdOnly&&!old.token)return false;
    if(t.kind!=old.kind||t.supplemental!=old.supplemental||t.native!=old.native||
       t.direct!=old.direct||(t.native&&t.slot!=old.slot)||!(t.edges&old.edges))return false;
    const Box a=old.bounds,b=t.bounds;
    const int slack=std::max(2,int(std::lround(2*scale)));
    if(old.dragging)return continuous(old,t,{},{},scale);
    if(!old.token&&(!t.supplemental||t.type!=Interior::Card))return difference(a,b)<=slack;
    if(t.type==Interior::Divider){
        // A painted seam can move in its normal direction. A clipped or
        // reflowing tangent does not authorize dragging a pet sideways.
        if(t.edges&Rail){
            if(std::max(std::abs(b.left-a.left),std::abs(b.right-a.right))>slack)return false;
            d.dy=b.top-a.top;
        }else{
            if(std::max(std::abs(b.top-a.top),std::abs(b.bottom-a.bottom))>slack)return false;
            d.dx=b.left-a.left;
        }
    }else{
        const unsigned clipped=t.clipped|old.clipped;
        if((clipped&(Rail|Lip))==(Rail|Lip)||(clipped&(West|East))==(West|East))return false;
        // Clipping can only shorten the observed dimension.
        if(b.width()>a.width()+slack&&!(old.clipped&(West|East)))return false;
        if(b.height()>a.height()+slack&&!(old.clipped&(Rail|Lip)))return false;
        if(a.width()>b.width()+slack&&!(t.clipped&(West|East)))return false;
        if(a.height()>b.height()+slack&&!(t.clipped&(Rail|Lip)))return false;
        d.dx=(clipped&West)?b.right-a.right:b.left-a.left;
        d.dy=(clipped&Rail)?b.bottom-a.bottom:b.top-a.top;
    }
    return d.distance()<=192*scale||
           (t.supplemental&&t.type==Interior::Card&&d.dx==0&&d.distance()<=440*scale);
}

// Keep the original coordinate system for contacts on a partially clipped
// card, but explicitly mask every pixel outside the new observation.
void restoreExtent(Track& t,const Track& old){
    const Box b=t.bounds;
    Box& r=t.bounds;
    if((t.clipped&Rail)&&b.height()<old.bounds.height()){
        r.top=r.bottom-old.bounds.height();
        t.masks.push_back({r.left,r.top,r.right,b.top});
    }
    if((t.clipped&Lip)&&b.height()<old.bounds.height()){
        r.bottom=r.top+old.bounds.height();
        t.masks.push_back({r.left,b.bottom,r.right,r.bottom});
    }
    if((t.clipped&West)&&b.width()<old.bounds.width()){
        r.left=r.right-old.bounds.width();
        t.masks.push_back({r.left,r.top,b.left,r.bottom});
    }
    if((t.clipped&East)&&b.width()<old.bounds.width()){
        r.right=r.left+old.bounds.width();
        t.masks.push_back({b.right,r.top,r.right,r.bottom});
    }
}

// A rider can hide the only distinctive bands in a whole column. Accept
// the offset of two identified cards in that column, or of two neighbours
// in the adjacent column of the same grid. Require the other row to have
// a matching measurement on *both* sides of the gutter. Distant sidebars
// and independently moving columns must never cast a deciding vote.
int columnShift(std::size_t rider,const std::vector<Track>& previous,const std::vector<Track>& next,
                const std::vector<Translation>& observed,const std::vector<Translation>& candidates,
                const std::array<bool,InteriorTracks::capacity>& follows,double scale){
    if(observed.size()<2)return 0;
    const auto& old=previous[rider];
    const Box a=shift(old.bounds,0,old.gapDy);
    const double tol=2*scale;
    auto aligned=[&](Box p,Box q){
        return std::max(std::abs(p.left-q.left),std::abs(p.right-q.right))<=tol;
    };
    auto level=[&](Box p,Box q){
        return std::max(std::abs(p.top-q.top),std::abs(p.bottom-q.bottom))<=tol;
    };
    auto adjacent=[&](Box p,Box q){
        const int gutter=std::max(p.left-q.right,q.left-p.right);
        return std::abs(p.width()-q.width())<=tol&&gutter>=0&&gutter<=p.width()/2;
    };
    // Two independent panes can have identically spaced rows. If every
    // box on this side has stayed put, evidence across the gutter alone
    // cannot justify taking a stationary rider along with the other pane.
    auto here=[&](const Track& t){
        return t.supplemental&&t.type==Interior::Card&&aligned(a,t.bounds);
    };
    auto stationary=std::count_if(candidates.begin(),candidates.end(),[&](const auto& d){
        return !d.distance()&&here(previous[d.from]);
    });
    const bool changed=stationary!=std::count_if(previous.begin(),previous.end(),here)||
                       stationary!=std::count_if(next.begin(),next.end(),here);
    // The same peer can be checked against several other rows. Resolve
    // its opposite tile just once, even in a full 200-structure frame.
    std::array<signed char,InteriorTracks::capacity> pairs{};
    auto paired=[&](const Translation& peer){
        auto& result=pairs[peer.from];
        if(result)return result>0;
        const auto other=previous[peer.from].bounds;
        const bool found=std::any_of(candidates.begin(),candidates.end(),[&](const auto& d){
            if(d.from==rider||d.dx||follows[d.from]||next[d.to].token||std::abs(d.dy-peer.dy)>tol)return false;
            const auto& tile=previous[d.from];
            // A newly entered tile can corroborate geometry on its second
            // exposure. A provisional hold or a missing edge never can.
            return !tile.missingSince&&!tile.edgeOnly&&(!tile.holdOnly||tile.token)&&
                   here(tile)&&level(other,tile.bounds);
        });
        result=found?1:-1;
        return found;
    };
    int dy=0;
    for(const auto& row:observed){
        const auto& neighbour=previous[row.from];
        const auto b=neighbour.bounds;
        const bool column=aligned(a,b);
        const bool together=old.dy&&neighbour.dy&&!old.dx&&(old.dy<0)==(neighbour.dy<0)&&
                            std::abs(old.dy-neighbour.dy)<=tol;
        if(!column&&((!changed&&(!together||std::abs(old.dy)<=tol))||!adjacent(a,b)))continue;
        for(const auto& peer:observed){
            if(peer.from==row.from)continue;
            const auto c=previous[peer.from].bounds;
            const bool parallel=aligned(b,c);
            // One missing neighbour in a three-column grid can leave a
            // staggered pair. Require a shared motion history and an
            // independent measured pair across the first gutter.
            if(!parallel&&(column||!together||!changed||!adjacent(b,c)||
                          !level(a,c)||level(a,b)||!paired(row)))continue;
            if(std::abs(row.dy-peer.dy)>tol)return 0;
            if(!column&&parallel){
                // With the neighbouring tile itself hidden, require two
                // pairs bracketing this row. At a viewport boundary both
                // pairs can be on one side if they also moved with the
                // rider in the previous sample.
                if(!level(a,b)){
                    const bool bracket=b.bottom<=a.top&&c.top>=a.bottom;
                    const bool shared=together&&std::abs(previous[peer.from].dy-old.dy)<=tol;
                    if(!changed||(!bracket&&!shared)||!paired(row))continue;
                }
                if(!paired(peer))continue;
            }
            if(dy&&std::abs(dy-row.dy)>tol)return 0;
            dy=row.dy;
        }
    }
    return dy;
}
using Shifts=std::array<int,InteriorTracks::capacity>;
bool roomForCard(const std::vector<Track>& next){
    return std::count_if(next.begin(),next.end(),[](const Track& t){
        return t.supplemental&&t.type==Interior::Card;
    })<int(visualCardLimit);
}
bool foreignCover(const InteriorFrame& f,Box box){
    const Box screen=shift(box,f.client.left,f.client.top);
    return std::any_of(f.covers.begin(),f.covers.end(),[&](Box b){return touches(b,screen);});
}

// If a passing overlay spoils the rectangle test for one sweep, an actual
// line in that sweep can still prove the occupied card edge. Never predict
// a contact from velocity alone or use a line shared by two possible cards.
void recoverEdges(const std::vector<Track>& previous,std::vector<Track>& next,double scale,
                  const InteriorFrame& f,const Shifts& shifts){
    struct Edge {std::size_t from,to;unsigned side;int dy;};
    std::vector<Edge> edges;
    for(std::size_t i=0;i<previous.size();++i){
        const auto& old=previous[i];
        if(old.type!=Interior::Card||!old.supplemental||!old.token||old.missingSince||
           old.dx||old.edgeOnly||!old.masks.empty())continue;
        if(std::any_of(next.begin(),next.end(),[&](const Track& n){return n.token==old.token;}))continue;
        const Box a=old.bounds;
        auto pin=std::find_if(f.watch.slots.begin(),f.watch.slots.end(),[&](const auto& p){
            return p.token==old.token&&p.located&&!p.seam&&!difference(p.box,a);
        });
        const bool located=pin!=f.watch.slots.end();
        const int verified=located?pin->dy:shifts[i];
        if(!located&&!verified&&!old.dy)continue;
        for(std::size_t j=0;j<next.size();++j){
            const auto& line=next[j];
            if(line.token||!line.supplemental||line.kind!=InteriorKind::Seam||
               !(line.edges&Rail)||!line.masks.empty())continue;
            const Box b=line.bounds;
            if(std::max(std::abs(a.left-b.left),std::abs(a.right-b.right))>22*scale||
               foreignCover(f,b))continue;
            for(unsigned side:{Rail,Lip}){
                if(!(old.edges&side))continue;
                const int dy=side==Rail?b.top-a.top:b.bottom-a.bottom;
                if(std::abs(dy)>96*scale)continue;
                if(located||verified){
                    if(side!=Rail||std::abs(dy-verified)>2*scale)continue;
                }else if(dy*old.dy<0||std::abs(dy-old.dy)>40*scale)continue;
                edges.push_back({i,j,side,dy});
            }
        }
    }
    for(const auto& e:edges){
        if(!roomForCard(next))break;
        if(std::count_if(edges.begin(),edges.end(),[&](const Edge& m){return m.from==e.from||m.to==e.to;})!=1)
            continue;
        const auto& old=previous[e.from];
        auto& t=next[e.to];
        const Box line=t.bounds;
        t.type=Interior::Card;t.kind=InteriorKind::Card;t.token=old.token;
        t.bounds=shift(old.bounds,0,e.dy);t.edges=e.side;t.dy=e.dy;t.edgeOnly=true;
        const Box b=t.bounds;
        if(b.left<line.left)t.masks.push_back({b.left,b.top,line.left,b.bottom});
        if(b.right>line.right)t.masks.push_back({line.right,b.top,b.right,b.bottom});
    }
}

void match(const std::vector<Track>& previous,std::vector<Track>& next,Box from,Box to,
           double scale,std::uint64_t& serial,bool motionOnly,bool reuseMotion,const InteriorFrame& f,
           Shifts& shifts){
    const auto& watch=f.watch;
    constexpr auto capacity=InteriorTracks::capacity;
    std::array<bool,capacity> fixedOld{},fixedNew{};
    std::vector<Translation> candidates;
    const bool sameSize=from.width()==to.width()&&from.height()==to.height();
    for(std::size_t j=0;j<next.size();++j){
        auto& t=next[j];
        if(motionOnly&&!t.supplemental)continue;
        if(t.supplemental&&reuseMotion&&t.kind==InteriorKind::Seam&&t.masks.empty()){
            // A full survey reusing the identical scan is not a second
            // dropout. Retain the same measured edge and endpoint masks.
            auto edge=std::find_if(previous.begin(),previous.end(),[&](const Track& old){
                return old.edgeOnly&&old.slot==t.slot;
            });
            if(edge!=previous.end()&&roomForCard(next)){t=*edge;continue;}
        }
        if(!mobile(t)||(!motionOnly&&t.kind==InteriorKind::Seam&&!t.holdOnly)){
            const auto* old=nearest(t,previous);
            if(old&&(!mobile(t)||!old->supplemental)&&nearest(*old,next)==&t&&continuous(*old,t,from,to,scale)){
                // A stationary visual/structural handoff consumes this
                // token too. No moving neighbour may also acquire it.
                fixedOld[old-previous.data()]=true;
                t.token=old->token?old->token:issue(serial);
                continue;
            }
            if(!mobile(t))continue;
        }
        if(!sameSize)continue;
        for(std::size_t i=0;i<previous.size();++i){
            const auto gap=previous[i].missingSince;
            if(gap&&(f.sampledMs<gap||f.sampledMs-gap>=90))continue;
            Translation d{i,j};
            if(!translation(previous[i],t,scale,d))continue;
            candidates.push_back(d);
        }
    }
    // Preserve a unique occupied-column match even if only one thumbnail
    // is in view. A clipped or covered top is not a substitute landing.
    if(!reuseMotion&&sameSize)for(const auto& pin:watch.slots){
        if(!pin.token||!pin.located)continue;
        auto was=std::find_if(previous.begin(),previous.end(),[&](const Track& a){
            return a.token==pin.token&&difference(a.bounds,pin.box)==0;
        });
        if(was==previous.end())continue;
        const auto index=std::size_t(was-previous.begin());
        auto expected=shift(pin.box,0,pin.dy);
        auto fits=[&](const Translation& d){
            return d.from==index&&!d.dx&&std::abs(d.dy-pin.dy)<=2*scale&&
                   difference(next[d.to].bounds,expected)<=2*scale;
        };
        auto found=std::find_if(candidates.begin(),candidates.end(),fits);
        const auto dest=found!=candidates.end()&&std::count_if(candidates.begin(),candidates.end(),fits)==1?
            found->to:capacity;
        // Keep this pair in the vote. Other cards in the column can be
        // occluded by the very pet that furnished this reliable offset.
        if(dest<capacity)found->votes=int(capacity)*int(capacity);
        candidates.erase(std::remove_if(candidates.begin(),candidates.end(),[&](const auto& d){
            return (d.from==index)!=(d.to==dest);
        }),candidates.end());
    }
    // Repeated rows can exchange places without changing a single box.
    // Use distinctive transition counts at the same relative height only
    // when the correspondence is mutual AND at least two cards agree.
    // Do not move sticky chrome or a still card on a wheel delta alone.
    std::array<int,capacity> sources{},targets{};
    std::vector<const Translation*> distinct;
    for(auto& d:candidates){
        auto& t=next[d.to];auto& old=previous[d.from];
        if(!t.supplemental||t.type!=Interior::Card||d.dx||!old.token)continue;
        int same=0;unsigned first=0;bool varied=false;
        for(unsigned i=0;i<t.contour.size();++i){
            auto n=t.contour[i];
            if(!n||n!=old.contour[i])continue;
            if(first&&first!=n)varied=true;
            first=n;++same;
        }
        if(varied&&same>=3){distinct.push_back(&d);++sources[d.from];++targets[d.to];}
    }
    std::array<bool,capacity> follows{},arrives{};
    std::vector<Translation> observed;
    for(auto d:distinct){
        if(sources[d->from]!=1||targets[d->to]!=1)continue;
        if(d->dy&&std::none_of(distinct.begin(),distinct.end(),[&](auto p){
            return p!=d&&sources[p->from]==1&&targets[p->to]==1&&std::abs(p->dy-d->dy)<=2*scale;
        }))continue;
        follows[d->from]=arrives[d->to]=true;
        if(d->dy)observed.push_back(*d);
        auto& old=previous[d->from];auto& now=next[d->to];
        now.token=old.token;now.dx=reuseMotion?old.dx:d->dx;now.dy=reuseMotion?old.dy:d->dy;
    }
    // A full-row scroll may leave a look-alike at exactly the old Y.
    // Check the two watched contacts before locking stationary candidates.
    if(!reuseMotion&&sameSize)for(const auto& pin:watch.slots){
        if(!pin.token||pin.seam||pin.located)continue;
        auto was=std::find_if(previous.begin(),previous.end(),[&](const Track& a){
            return a.token==pin.token&&a.supplemental&&a.type==Interior::Card&&
                   !a.clipped&&!a.edgeOnly&&!difference(a.bounds,pin.box);
        });
        if(was==previous.end())continue;
        const auto index=std::size_t(was-previous.begin());
        if(follows[index])continue;
        const int dy=columnShift(index,previous,next,observed,candidates,follows,scale);
        if(!dy)continue;
        shifts[index]=dy;
        const int expected=was->gapDy+dy;
        for(auto& d:candidates)if(d.from==index&&!d.dx&&std::abs(d.dy-expected)<=2*scale)
            d.votes=std::max(d.votes,2*int(capacity));
        candidates.erase(std::remove_if(candidates.begin(),candidates.end(),[&](const auto& d){
            return d.from==index&&!d.dx&&std::abs(d.dy-expected)>2*scale;
        }),candidates.end());
    }
    // An occupied thumbnail often loses half its own contour to the
    // transparent pet window. Require two distinct neighbours moving in
    // its row/column, and a real measured destination of the right shape.
    // A stationary separator or a pinned sidebar is not a member.
    for(auto& d:candidates){
        auto& t=next[d.to];
        if(!d.dy||d.dx||!t.supplemental||t.type!=Interior::Card||
           follows[d.from]||arrives[d.to])continue;
        const auto a=previous[d.from].bounds;
        unsigned row=0,column=0,grid=0;
        for(const auto& v:observed)if(std::abs(d.dy-v.dy)<=2*scale){
            const auto b=previous[v.from].bounds;
            if(std::abs(a.top-b.top)<=2*scale&&std::abs(a.bottom-b.bottom)<=2*scale)++row;
            if(std::abs(a.left-b.left)<=2*scale&&std::abs(a.right-b.right)<=2*scale)++column;
            if(std::abs(a.width()-b.width())<=2*scale&&std::abs(a.height()-b.height())<=2*scale)++grid;
        }
        // Near a sticky header only the row below may be complete.
        // One confirmed vertical neighbour plus a second equal-sized
        // tile moving with it can disambiguate the two possible rows.
        const bool carried=column&&grid>=2&&std::any_of(watch.slots.begin(),watch.slots.end(),
            [&](const auto& p){return p.token&&p.token==previous[d.from].token;});
        if(row>=2||column>=2||carried)
            d.votes=std::max(d.votes,int(row+column)*int(capacity));
    }
    candidates.erase(std::remove_if(candidates.begin(),candidates.end(),[&](const Translation& d){
        return follows[d.from]||arrives[d.to]||(!d.votes&&d.distance()>192*scale);
    }),candidates.end());
    std::array<bool,capacity> flowOld{},flowNew{};
    for(const auto& d:candidates)if(d.votes)flowOld[d.from]=flowNew[d.to]=true;
    for(auto& d:candidates)if(!d.distance()&&!flowOld[d.from]&&!flowNew[d.to])
        fixedOld[d.from]=fixedNew[d.to]=true;
    // Stationary browser chrome is not a vote for scrolling. For repeated
    // rows, prefer displacement confirmed by another independent pair. A
    // tie between similarly close neighbours must not transfer the rider.
    candidates.erase(std::remove_if(candidates.begin(),candidates.end(),[&](const Translation& d){
        return d.distance()&&(fixedOld[d.from]||fixedNew[d.to]);
    }),candidates.end());
    voteForMotion(candidates,next,scale);
    std::array<Preference,capacity> outgoing{},incoming{};
    for(const auto& d:candidates){
        outgoing[d.from].consider(d);
        incoming[d.to].consider(d);
    }
    for(const auto& d:candidates){
        const auto& old=previous[d.from];
        auto& t=next[d.to];
        // A newly exposed neighbouring rule can have exactly the same
        // width as the one under the pet. Never carry a rider across a
        // row on that evidence alone. A verified drag, coherent page
        // motion or a continuing measured displacement can still travel.
        if(t.supplemental&&t.kind==InteriorKind::Seam&&!old.dragging&&!d.votes&&d.distance()>14*scale){
            const int delta=d.dx?d.dx:d.dy,last=d.dx?old.dx:old.dy;
            if(!last||(last<0)!=(delta<0)||std::abs(delta-last)>8*scale)continue;
        }
        if(!d.votes&&!t.direct&&d.distance()>120*scale)continue;
        if(!old.token&&d.distance()>2*scale&&!d.votes)continue;
        if(!outgoing[d.from].accepts(d,scale)||!incoming[d.to].accepts(d,scale))continue;
        if(t.clipped)restoreExtent(t,old);
        if(t.masks.size()>32)continue;
        const bool reused=t.supplemental&&reuseMotion;
        t.token=(old.token||reused)?old.token:issue(serial);
        t.dx=reused?old.dx:d.dx;t.dy=reused?old.dy:d.dy;
    }
    if(sameSize&&!reuseMotion)recoverEdges(previous,next,scale,f,shifts);
}
// During a reversal the two pet windows can briefly cover an entire
// divider together. Only follow measured motion shared by two independent
// separators of the same column. Never extrapolate from a wheel event.
bool coveredDivider(Box r,const std::vector<Track>& next,Box client,
                    const InteriorFrame& f,double scale,int& dy){
    if(f.watch.own.empty())return false;
    int count=0;
    for(const auto& t:next){
        if(!t.token||t.kind!=InteriorKind::Seam||!t.supplemental||t.missingSince||
           t.bounds.left!=r.left||t.bounds.right!=r.right||!(t.edges&Rail))continue;
        if(std::abs(t.dy)>45*scale||(count&&std::abs(t.dy-dy)>2*scale))return false;
        dy=t.dy;++count;
    }
    if(count<2)return false;
    const Box contact=shift(r,client.left,client.top+dy);
    if(!within(contact,client))return false;
    for(const auto& p:f.covers)if(touches(p,contact))return false;
    for(const auto& t:next)if(touches(t.bounds,shift(r,0,dy)))return false;
    // Match the conservative outward rounding of sparse samples.
    const int pad=std::max(int(12*scale),(client.width()+95)/96);
    int right=contact.left;
    for(;;){
        int end=right;
        for(auto p:f.watch.own)if(p.top<=contact.top+4&&p.bottom>contact.top-4&&p.left<=right+pad)
            end=std::max(end,p.right+pad);
        if(end==right)return false;
        if(end>=contact.right)return true;
        right=end;
    }
}
// A single incomplete scan can bridge for up to 90 ms. A measured
// departure, clipping or foreign occlusion still releases the rider.
void bridgeGap(const std::vector<Track>& previous,std::vector<Track>& next,
               Box client,const InteriorFrame& f,double scale,const Shifts& shifts,bool reuseMotion=false){
    if(!f.sampledMs||f.timedOut||difference(client,f.client)||!f.watch.active())return;
    for(const auto& pin:f.watch.slots){
        if(!pin.token||next.size()>=InteriorTracks::capacity)continue;
        if(std::any_of(next.begin(),next.end(),[&](const Track& t){return t.token==pin.token;}))continue;
        auto old=std::find_if(previous.begin(),previous.end(),[&](const Track& t){
            return t.token==pin.token&&t.supplemental&&(pin.seam?t.kind==InteriorKind::Seam:t.type==Interior::Card)&&
                (t.edges&Rail)&&!t.edgeOnly&&!t.clipped&&t.masks.empty()&&
                (!difference(t.bounds,pin.box)||(pin.seam&&reuseMotion&&t.missingSince));
        });
        if(old==previous.end()||(pin.located&&pin.dy))continue;
        const auto start=old->missingSince?old->missingSince:f.sampledMs;
        if(f.sampledMs<start||f.sampledMs-start>=90)continue;
        if(pin.seam){
            if(std::count_if(next.begin(),next.end(),[](const Track& t){
                return t.supplemental&&t.kind==InteriorKind::Seam&&(t.edges&Rail);
            })>=int(visualSeamsPerAxis))continue;
            int dy=0;
            if(!coveredDivider(pin.box,next,client,f,scale,dy))continue;
            // A late structural reply reuses the same measured scan.
            // Apply its offset to the sampled pin exactly once.
            const auto target=shift(pin.box,0,dy);
            if(reuseMotion&&old->missingSince&&difference(old->bounds,target))continue;
            auto& hold=next.emplace_back(*old);
            hold.bounds=target;
            hold.missingSince=start;hold.dy=dy;hold.edges=Rail;
            continue;
        }
        if(!roomForCard(next))continue;
        const auto r=pin.box;
        // Check both viewport boundaries, including the first sample of
        // a reversal. Do not advance a held rail with an inferred offset.
        // Keep that offset only to disambiguate the next real measurement.
        const auto outside=[&](int dy){return r.top+dy<=0||r.top+dy>=client.height();};
        const int gapDy=old->gapDy+shifts[old-previous.begin()];
        if(outside(gapDy))continue;
        if(!reuseMotion&&!gapDy&&outside(old->dy)&&
           std::any_of(next.begin(),next.end(),[&](const Track& t){
               return t.token&&t.supplemental&&t.type==Interior::Card&&!t.missingSince&&
                      t.bounds.left==r.left&&t.bounds.right==r.right&&outside(t.dy)&&t.dy*old->dy>0;
           }))continue;
        const Box contact{r.left,r.top,r.right,r.top+1};
        const auto target=shift(contact,0,gapDy);
        if(foreignCover(f,contact)||foreignCover(f,target))continue;
        if(std::any_of(next.begin(),next.end(),[&](const Track& t){
            return (t.type==Interior::Popup||t.type==Interior::Card)&&
                   (touches(t.bounds,contact)||touches(t.bounds,target));
        }))continue;
        auto& hold=next.emplace_back(*old);
        hold.missingSince=start;hold.edges=Rail;hold.dx=hold.dy=0;hold.gapDy=gapDy;
    }
}
bool sameLayout(const std::vector<Track>& a,const std::vector<Track>& b){
    return std::equal(a.begin(),a.end(),b.begin(),b.end(),[](const Track& x,const Track& y){
        return x.token==y.token&&x.type==y.type&&x.edges==y.edges&&difference(x.bounds,y.bounds)==0&&
               x.dragging==y.dragging&&bool(x.dx||x.dy)==bool(y.dx||y.dy)&&
               std::equal(x.masks.begin(),x.masks.end(),y.masks.begin(),y.masks.end(),
                          [](Box r,Box s){return difference(r,s)==0;});
    });
}
}
FootWatch InteriorTracks::watch(Window first,Window second)const{
    FootWatch result;
    for(const auto& t:tracks){
        if(!t.token||!t.supplemental||(t.token!=first&&t.token!=second))continue;
        const bool seam=t.kind==InteriorKind::Seam&&t.masks.empty();
        if(!seam&&(t.type!=Interior::Card||!(t.edges&Rail)))continue;
        auto& slot=result.slots[t.token==first?0:1];
        slot={t.token,t.bounds,t.contour};
        slot.seam=seam;
    }
    return result;
}
bool InteriorTracks::pending()const{
    for(auto& t:tracks)if(!t.token)return true;
    return false;
}
void InteriorTracks::accept(const InteriorFrame& f,int dpi,std::uint64_t& serial,bool reuseMotion) {
    const double scale=std::clamp(dpi/96.,.75,4.);
    auto next=structures(f,scale,tracks);
    Shifts shifts{};
    match(tracks,next,client,f.client,scale,serial,false,reuseMotion,f,shifts);
    bridgeGap(tracks,next,client,f,scale,shifts,reuseMotion);
    client=valid(f.client)?f.client:Box{};
    tracks=std::move(next);
}
bool InteriorTracks::acceptMotion(const InteriorFrame& f,int dpi,std::uint64_t& serial){
    if(!valid(f.client)||(valid(client)&&difference(client,f.client)))return false;
    const double scale=std::clamp(dpi/96.,.75,4.);
    auto next=structures(f,scale,tracks,true);
    Shifts shifts{};
    match(tracks,next,client,f.client,scale,serial,true,false,f,shifts);
    bridgeGap(tracks,next,client,f,scale,shifts);
    const bool changed=!sameLayout(next,tracks);
    tracks=std::move(next);
    client=f.client;
    return changed;
}
bool InteriorTracks::resizeClient(Box c,int dpi,const std::vector<InteriorPart>& verified){
    InteriorFrame f;
    f.client=c;
    for(const auto& old:tracks){
        if(!old.token||!old.direct)continue;
        const InteriorPart* found=nullptr;
        for(const auto& p:verified)if(p.direct==old.direct){
            if(found){found=nullptr;break;}
            found=&p;
        }
        if(found)f.parts.push_back({old.slot,old.kind,found->rect,old.native,found->masks,old.direct});
    }
    const double scale=std::clamp(dpi/96.,.75,4.);
    auto next=structures(f,scale,tracks);
    for(auto& t:next){
        const auto* old=nearest(t,tracks);
        if(!old||!continuous(*old,t,client,c,scale))continue;
        t.edges&=old->edges; // no new footholds without a full sibling survey
        t.token=old->token;
    }
    next.erase(std::remove_if(next.begin(),next.end(),[](const Track& t){return !t.token;}),next.end());
    const bool changed=!valid(c)||difference(c,client)!=0||!sameLayout(next,tracks);
    client=valid(c)?c:Box{};
    tracks=std::move(next);
    return changed;
}
void InteriorTracks::append(std::vector<WindowInfo>& out,Window host,Box c)const{
    if(!valid(c)||c.width()!=client.width()||c.height()!=client.height())return;
    for(const auto& t:tracks)if(t.token){
        WindowInfo item{t.token,std::uint64_t(t.token),shift(t.bounds,c.left,c.top),{},true,false,t.type,host,t.edges};
        item.sliding=(t.dragging&&t.type==Interior::Divider)||t.dx||t.dy;
        for(Box m:t.masks)item.masks.push_back(shift(m,c.left,c.top));
        // A verified menu obscures both measured and structural supports
        // underneath, including on its first observation before publication.
        if(t.type!=Interior::Popup)for(const auto& p:tracks)
            if(p.type==Interior::Popup&&touches(p.bounds,t.bounds))
                item.masks.push_back(shift(p.bounds,c.left,c.top));
        out.push_back(std::move(item));
    }
}
}
