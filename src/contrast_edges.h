#pragma once
#include "interior_sensor.h"
#include <windows.h>
#include <dwmapi.h>
#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstdint>
#include <vector>

// An optional local complement for painted splitters and card outlines.
// Only the foreground client, only widely separated scan lines. No OCR,
// window copies or storage.
// The two perpendicular sweeps never coexist in memory.
namespace prune::terrain::contrast {
using Pixel=std::uint32_t;
constexpr Pixel missing=0xff123456;
struct Boundary {
    Box box;
    int score;
    bool wall;
    // Distance from each measured end through adjacent pet-only samples.
    // These pixels provide no evidence for a new support.
    int hiddenLo=0,hiddenHi=0;
    bool held=false;
};
inline int distance(Pixel a,Pixel b){
    return std::max({std::abs(int(a&255)-int(b&255)),std::abs(int((a>>8)&255)-int((b>>8)&255)),
                     std::abs(int((a>>16)&255)-int((b>>16)&255))});
}
struct Samples {
    const Pixel* data;
    int steps,span,depth;
    bool wall;
    const std::vector<Box>* overlays=nullptr;
    bool petGap(int row,int j)const{
        if(!overlays||at(row,j)!=missing)return false;
        for(const auto& r:*overlays)
            if(wall?r.contains(row,j):r.contains(j,row))return true;
        return false;
    }
    Pixel at(int row,int j)const{return data[wall?j*depth+row:row*steps+j];}
    int center(int j)const{return (2*j+1)*span/(2*steps);}
};
struct Vote {
    Pixel ink=0;
    int quality=0;
    Pixel outside[2]={missing,missing};
};
// A seam needs stable material on both sides. Parallel text strokes,
// noisy photographs, isolated glyphs and soft gradients tend to fail this.
inline Vote edge(const Samples& s,int y,int i){
    const Pixel a=s.at(y-1,i),b=s.at(y,i);
    if(a==b||a==missing||b==missing)return {};
    int jump=distance(a,b);
    const auto l=s.at(y-4,i),r=s.at(y+4,i),next=s.at(y+1,i);
    if(l==missing||r==missing||next==missing)return {};
    Vote v;
    // A card only needs stable material OUTSIDE the edge. A photo, shadow
    // or a hairline followed by a second jump can occupy the inside.
    const auto prev=s.at(y-2,i);
    const int before=distance(l,a),after=distance(r,b);
    // Some tool palettes are distinguished only by a fine outline or
    // a few levels of contrast. For weak steps require flat material on
    // both sides. A narrow rim must lead BACK to the same flat material.
    const bool flatLeft=prev!=missing&&before<=1&&distance(prev,a)<=1;
    const bool flatRight=after<=1&&distance(next,b)<=1;
    // At fractional zoom a two-DIP outline can occupy four pixels
    // (faint shoulder, two solid pixels, faint shoulder). Confirm the
    // matching inner pair and both exterior flanks before accepting it.
    const bool softEnd=jump<=3&&s.at(y-5,i)!=missing&&s.at(y-3,i)!=missing&&
        distance(l,a)<=1&&distance(b,s.at(y-5,i))<=1&&
        prev!=missing&&distance(prev,s.at(y-3,i))<=1&&distance(b,prev)>=6;
    const bool leading=flatLeft&&distance(r,a)<=1;
    const bool trailing=flatRight&&(distance(l,b)<=1||softEnd);
    // At 200% a two-DIP stroke fills the whole four-pixel flank.
    // Don't choose its inner lip as the top of a second, inset object.
    const bool innerStart=flatRight&&flatLeft&&jump>=6&&s.at(y-5,i)!=missing&&distance(s.at(y-5,i),b)<=1;
    const bool innerEnd=flatLeft&&flatRight&&jump>=6&&s.at(y+5,i)!=missing&&distance(s.at(y+5,i),a)<=1;
    // Fractional scale can split the step across two neighbouring pixels.
    // Use the full step only from a stable flank, never along a smooth ramp.
    if(flatLeft&&(leading||distance(next,r)<=1))jump=std::max(jump,distance(a,next));
    if(flatRight&&prev!=missing&&(trailing||distance(prev,l)<=1))jump=std::max(jump,distance(prev,b));
    if(jump<3)return {};
    if(jump<5&&!(flatLeft&&flatRight)&&!leading&&!trailing&&
       !(flatLeft&&distance(next,r)<=1)&&!(flatRight&&distance(prev,l)<=1&&prev!=missing))return {};
    const int tolerance=jump>=14?12:4;
    if(!innerStart&&before<=tolerance&&prev!=missing&&distance(prev,a)<=4&&
       (distance(r,a)>=3||(jump>=6&&leading)))v.outside[0]=a;
    if(!innerEnd&&after<=tolerance&&distance(next,b)<=4&&
       (distance(l,b)>=3||(jump>=6&&trailing)))v.outside[1]=b;
    if(before>4)return v;
    bool ridge=leading||(distance(a,next)<=3&&distance(a,r)<=5);
    // A hairline can separate two *different* fills. Require both
    // neighbours beyond it to be flat, not just the two end samples.
    if(!ridge&&after>4&&prev!=missing&&distance(a,prev)<=3&&distance(next,r)<=3&&
       distance(b,next)>4&&distance(s.at(y+2,i),r)<=3&&s.at(y+2,i)!=missing)
        ridge=true;
    if(!ridge&&after>4){
        // Two to four physical pixels of divider at fractional display scales.
        const Pixel back=s.at(y+3,i);
        if(back==missing||distance(next,b)>4||distance(r,a)>6||
           (distance(back,r)>4&&distance(back,b)>4))return v;
        ridge=true;
    }
    v.ink=b;
    v.quality=std::min(50,jump)+(ridge?13:4);
    return v;
}

// Retain only locations of supported transitions between sweeps. A single
// horizontal profile can contain several disjoint cards in the same row.
constexpr int samplesMax=96;
inline int sampleCount(int span,int dpi){
    return std::min(samplesMax,span/std::max(10,MulDiv(12,dpi,96)));
}
using Hits=std::bitset<samplesMax>;
constexpr int profileLimit=128;
using Pairs=std::bitset<profileLimit>;
struct Profile {
    int pos;
    Hits hits,pet;
    Pairs mates;
};
struct Axis {
    int steps=0,span=0;
    std::vector<Profile> start,finish;
    // A thin return to the same background, masked only by this app.
    // Preserve individual hits here; ordinary profiles need adjacent hits.
    struct Stroke {int pos;Hits hits,pet;};
    std::vector<Stroke> masked;
    int center(int i)const{return (2*i+1)*span/(2*steps);}
    int index(int x)const{return std::clamp((x*steps+(span-1)/2)/span,0,steps);}
    void measure(const Samples& s,int y,const std::array<Vote,96>& votes){
        steps=s.steps;span=s.span;
        for(int side:{0,1}){
            auto& list=side?finish:start;
            Profile p{y,{},{},{}};
            // A pair of neighbours must agree about the exterior colour.
            // Isolated strong jumps inside an image carry no weight.
            for(int i=1;i<steps;++i){
                const Pixel prev=votes[i-1].outside[side],curr=votes[i].outside[side];
                if(prev!=missing&&curr!=missing&&distance(prev,curr)<=7){
                    p.hits.set(i-1);p.hits.set(i);
                }
            }
            if(p.hits.count()<3)continue;
            if(s.overlays&&!s.overlays->empty())for(int i=0;i<steps;++i)
                if(s.petGap(y,i)||s.petGap(y-1,i)||s.petGap(y-4,i)||s.petGap(y+4,i))p.pet.set(i);
            list.push_back(p);
        }
    }
    void pair(const Samples& s,int dpi){
        // Fine repeated textures can alias into rectangles on a sparse grid.
        // Discard regularly repeated strokes too close to be separate cards.
        const int pitch=MulDiv(56,dpi,96);
        for(auto list:{&start,&finish}){
            // A busy banner can emit many weak transitions before the
            // first real row. Select across the whole visible axis.
            if(list->size()>profileLimit){
                auto cut=list->begin()+profileLimit;
                std::nth_element(list->begin(),cut,list->end(),[](const Profile& a,const Profile& b){
                    const auto n=a.hits.count(),m=b.hits.count();
                    return n==m?a.pos<b.pos:n>m;
                });
                list->erase(cut,list->end());
                std::sort(list->begin(),list->end(),[](const Profile& a,const Profile& b){return a.pos<b.pos;});
            }
            Pairs repeated;
            for(std::size_t i=0;i<list->size();++i){
                const auto& p=(*list)[i];
                for(std::size_t j=i+1;j<list->size();++j){
                    const int gap=(*list)[j].pos-p.pos;
                    if(gap*2>=pitch)break;
                    if(gap<5||p.hits!=(*list)[j].hits)continue;
                    for(std::size_t k=j+1;k<list->size()&&(*list)[k].pos<=p.pos+2*gap;++k)
                        if((*list)[k].pos==p.pos+2*gap&&(*list)[k].hits==p.hits)
                            repeated.set(i).set(j).set(k);
                }
            }
            for(std::size_t i=0;i<list->size();++i)if(repeated[i])(*list)[i].hits.reset();
            list->erase(std::remove_if(list->begin(),list->end(),
                [](const Profile& p){return p.hits.none();}),list->end());
        }
        // Pair edges that both face the surrounding page. This separates
        // a card's outline from an inset picture. Compare here while this
        // one sweep is still available, then discard all colours.
        for(auto& p:finish)for(std::size_t j=0;j<start.size();++j){
            if(p.pos-start[j].pos<pitch)break;
            const auto both=start[j].hits&p.hits;
            if(both.count()<3)continue;
            int agree=0;
            for(int i=0;i<steps&&agree<3;++i)if(both[i]&&
                distance(s.at(start[j].pos-1,i),s.at(p.pos,i))<=10)++agree;
            if(agree>=3)p.mates.set(j);
        }
    }
};
struct Outlines {
    Axis horizontal,vertical;
    std::vector<Box> own;
    // Transient row change masks. Discarded when this scan ends. Used
    // only to break ties between measured rectangles of the same size.
    std::vector<Hits> transitions,across;
    Contour contour(Box box)const{
        Contour key{};
        const auto& x=horizontal;
        if(!x.steps||box.top<0||box.height()<35||box.bottom>int(transitions.size())||across.size()!=transitions.size())return key;
        const int left=x.index(box.left),right=x.index(box.right);
        if(right-left<4)return key;
        Hits inside;inside.set();inside=(inside<<left)&(inside>>(inside.size()-right));
        for(int j=0;j<6;++j){
            // Anchor half the bands at each end for fractional scroll.
            int y=j<3?box.top+(j+1)*box.height()/7:box.bottom-(6-j)*box.height()/7;
            unsigned code=0,total=0;
            for(int k=-4;k<=4;++k){
                const unsigned n=(inside&transitions[y+k]).count()+
                    7*(inside&(inside<<1)&across[y+k]).count();
                code=code*13+n;total+=n;
            }
            if(total>=5)key[j]=std::uint16_t(1+code%65534);
        }
        return key;
    }
};
// Equally spaced sampling may land on a row of separate short strokes.
// Check for a common far edge using only the existing sparse strip.
// A hairline has one thickness. A panel normally continues past the band.
inline bool uniformDepth(const Samples& s,int pos,const std::array<Vote,96>& votes,
                         int first,int last,int count){
    const int limit=std::min(16,s.depth-1-pos);
    std::array<int,17> histogram{};
    for(int j=first;j<=last;++j){
        if(!votes[j].quality||distance(votes[first].ink,votes[j].ink)>8)continue;
        const auto bg=s.at(pos-1,j);
        int k=1;
        for(;k<limit;++k)if(distance(bg,s.at(pos+k,j))<=1)break;
        ++histogram[k];
    }
    int peak=0;
    for(int j=1;j<=limit;++j)peak=std::max(peak,histogram[j]+histogram[j-1]);
    return peak*5>=count*4;
}
inline void find(const Samples& s,int dpi,std::vector<Boundary>& lines,Outlines* outlines=nullptr){
    if(s.steps<8||s.steps>96||s.span<100||s.depth<22)return;
    // The horizontal sweep runs first. Its raw candidates must not
    // exhaust the perpendicular sweep before filtering and deduplication.
    const auto start=lines.size();
    const int minWidth=std::max(MulDiv(s.wall?122:106,dpi,96),s.span/7);
    const int gap=std::max(1,s.steps/28);
    const int local=MulDiv(s.wall?120:108,dpi,96);
    const int minimum=std::max(6,(std::min(local,minWidth)*s.steps+s.span-1)/s.span);
    std::array<Vote,samplesMax> votes{};
    if(outlines&&!s.wall){outlines->transitions.assign(s.depth,{});outlines->across.assign(s.depth,{});}
    for(int y=std::max(6,MulDiv(9,dpi,96));y<s.depth-6;++y){
        int possible=0,changes=0;
        for(int i=0;i<s.steps;++i){
            votes[i]=edge(s,y,i);possible+=votes[i].quality>0;
            if(outlines&&!s.wall){
                const auto a=s.at(y-1,i),b=s.at(y,i);
                if(a!=missing&&b!=missing&&distance(a,b)>=(i%2?20:72))outlines->transitions[y].set(i);
                if(i&&b!=missing&&s.at(y,i-1)!=missing&&distance(s.at(y,i-1),b)>=(i%2?21:51))
                    outlines->across[y].set(i);
            }
            changes+=votes[i].outside[0]!=missing||votes[i].outside[1]!=missing;
        }
        if(outlines&&changes>=3)(s.wall?outlines->vertical:outlines->horizontal).measure(s,y,votes);
        if(possible>=2&&outlines&&s.overlays&&!s.overlays->empty()){
            auto& strokes=(s.wall?outlines->vertical:outlines->horizontal).masked;
            if(strokes.size()<profileLimit&&std::any_of(s.overlays->begin(),s.overlays->end(),[&](Box r){
                return s.wall?y+4>=r.left&&y-4<r.right:y+4>=r.top&&y-4<r.bottom;
            })){
                Axis::Stroke row{y,{},{}};
                for(int i=0;i<s.steps;++i){
                    if(s.petGap(y,i)||s.petGap(y-4,i)||s.petGap(y+4,i))row.pet.set(i);
                    else if(votes[i].quality>=22&&distance(s.at(y-1,i),s.at(y+4,i))<=2)
                        row.hits.set(i);
                }
                if(row.pet.any()&&row.hits.count()>=2)strokes.push_back(row);
            }
        }
        if(possible<minimum)continue;
        for(int from=0;from+minimum<=s.steps;){
            if(!votes[from].quality){++from;continue;}
            int n=1,end=from,sum=votes[from].quality;
            // An overlay belonging to Prune may hide a few sampling
            // columns. No vote comes from masked pixels. Bound the bridge
            // and still require real votes on both sides of the gap.
            auto hidden=[&](int i){return s.petGap(y,i)||s.petGap(y-4,i)||s.petGap(y+4,i);};
            int obscured=0,bridged=0;
            for(int i=from+1;i<s.steps&&i<=end+gap+obscured+1;++i){
                if(!votes[i].quality&&obscured<std::max(10,s.steps/5)&&hidden(i)){
                    ++obscured;continue;
                }
                if(votes[i].quality&&distance(votes[i].ink,votes[from].ink)<=8){
                    end=i;bridged+=obscured;obscured=0;++n;sum+=votes[i].quality;
                }
            }
            const int width=s.center(end)-s.center(from);
            // The pet's own transparent HWND is deliberately clipped. Count
            // only gaps bounded by two real hits, and still require at least
            // half of the span and the usual minimum count to be visible.
            const int extent=end-from+1,visible=extent-bridged;
            // Long, nearly uniform lines can be very subtle on dark themes.
            // A short feature must have higher contrast.
            const bool stable=n*2>=extent&&(n*4>=3*visible||
                (width>s.span/2&&n*3>=2*visible&&sum>=22*n));
            const bool compact=width>=local&&n>=7&&n==visible&&sum>=n*22;
            if(n>=minimum&&stable&&(width>=minWidth||compact)&&
               (width>=s.span/3||sum>=n*15)&&uniformDepth(s,y,votes,from,end,n)){
                const int lo=from?s.center(from):0;
                const int hi=end+1==s.steps?s.span:s.center(end)+1;
                Box box=s.wall?Box{y,lo,y+1,hi}:Box{lo,y,hi,y+1};
                int a=from,b=end;
                while(a>0&&hidden(a-1))--a;
                while(b+1<s.steps&&hidden(b+1))++b;
                if(lines.size()-start<256)lines.push_back({box,100*extent/s.steps+sum/n,s.wall,
                    lo-(a?s.center(a):0),(b+1==s.steps?s.span:s.center(b)+1)-hi});
            }
            from=n>=minimum?end+1:from+1;
        }
    }
    if(outlines)(s.wall?outlines->vertical:outlines->horizontal).pair(s,dpi);
}
struct Span {
    Hits inside,beyond;
    Span(int from,int end,int steps){
        inside.set();
        inside=(inside<<from)&(inside>>(inside.size()-end));
        if(from>0)beyond.set(from-1);
        if(end<steps)beyond.set(end);
    }
    bool covers(const Profile& p)const{
        const auto n=(p.hits&inside).count(),visible=(inside&~p.pet).count();
        return (n>=3||(n==2&&visible<=3&&inside.count()>=5))&&n*5>=visible*3;
    }
    bool concealed(const Profile& p)const{
        // A pet overlay can leave only a single sampling column on each
        // side. This is not a vote. Only an existing track can use it.
        return (inside&p.pet).count()*2>=inside.count()&&inside.count()>=4;
    }
    int strength(const Profile& p)const{
        return int(100*(inside&p.hits).count()/std::max<std::size_t>(1,(inside&~p.pet).count()));
    }
    bool anchored(const Profile& a,const Profile& b)const{
        // Avoid pairing a caption, a sticky header or the previous row's
        // duration strip with a picture whose sides start much later.
        const Hits proof=(a.hits|a.pet|b.hits|b.pet)&inside;
        return (proof&(inside&~(inside<<3))).any()&&(proof&(inside&~(inside>>3))).any();
    }
    bool supported(const Profile& p)const{
        return covers(p)&&(p.hits&beyond).none();
    }
};

// A gap can lie entirely between two sampled columns. The perpendicular
// sweep still measures its two edges at full resolution. Keep evidence
// local to the interval, so a gutter in a lower row never cuts a wide hero
// tile above it. A continuation alone is NOT evidence for another cell.
struct Gutters {
    struct Gap {int a,b; Hits proof;};
    std::vector<Gap> gaps;
    int pitch;
    Gutters(const Axis& sides,const Axis& cross,int minimum):pitch((cross.span+cross.steps-1)/cross.steps){
        for(const auto& end:sides.finish)for(const auto& begin:sides.start){
            const int gap=begin.pos-end.pos;
            if(gap>=minimum)break;
            if(gap<4)continue;
            Hits evidence=end.hits&begin.hits;
            if(evidence.count()>=3)gaps.push_back({end.pos,begin.pos,evidence});
        }
    }
    bool validate(Span& width,int left,int right,const Hits& depth,int minimum,int& budget)const{
        const auto need=std::max<std::size_t>(3,(depth.count()+1)/2);
        for(auto& gap:gaps){
            if(--budget<0)return false;
            if(gap.a>right+2)break;
            if(gap.b<left-2||(gap.proof&depth).count()<need)continue;
            // A short rule inside a larger box (a meter or a header
            // underline) leaves material at one or both ends. Unlike a
            // true gutter it must not bisect the surrounding platform.
            const auto crossing=gap.proof&depth;
            if(crossing.count()*4<depth.count()*3&&
               ((crossing&(depth&~(depth<<2))).none()||
                (crossing&(depth&~(depth>>2))).none()))continue;
            if(gap.a-left>=minimum&&right-gap.b>=minimum)return false;
            if(gap.b-gap.a>pitch+2)continue;
            if(std::abs(gap.b-left)<=2)width.beyond&=~(width.inside>>1);
            if(std::abs(gap.a-right)<=2)width.beyond&=~(width.inside<<1);
        }
        return true;
    }
};
struct Card {
    Box box;
    bool openTop,openBottom;
    bool holdOnly=false;
};
inline std::vector<Card> cards(const Outlines& outlines,int dpi){
    const auto& x=outlines.horizontal;
    const auto& y=outlines.vertical;
    const int width=MulDiv(86,dpi,96),height=MulDiv(56,dpi,96);
    std::vector<Card> result;
    if(!x.steps||!y.steps)return result;
    struct Proposal {Card card;int score;bool needsPeer;};
    std::vector<Proposal> proposals;
    const Gutters columns(y,x,width),rows(x,y,height);
    // Dense stripes / checkerboards must not monopolise the foreground
    // sensor. Abandon ambiguous cards, retaining the independent seams.
    int trials=150000,checks=250000;
    const int stub=MulDiv(28,dpi,96);
    for(std::size_t j=0;j<y.start.size();++j)for(const Profile& right:y.finish){
        if(trials<0||checks<0)return {};
        const auto& left=y.start[j];
        if(!right.mates[j]||right.pos-left.pos<width)continue;
        const auto both=left.hits&right.hits;
        if(both.count()<3)continue;
        Span across(x.index(left.pos),x.index(right.pos),x.steps);
        // Pair only horizontal strokes that actually cover this column.
        // Constraining both axes keeps gutters and nearby rows separate.
        auto add=[&](int top,int bottom,const Profile* upper,const Profile* lower){
            if(--trials<0||checks<0)return false;
            const bool shortTop=bottom-top<height;
            if(shortTop&&(!upper||lower||bottom-top<stub))return false;
            const bool openTop=!upper,openBottom=!lower;
            Span along(y.index(top),y.index(bottom),y.steps);
            if(shortTop){
                // An overlay can leave the top of a thumbnail unobstructed
                // but hide one side a short way down. Require the top and
                // consecutive paired sides, plus a complete peer (below).
                const auto seen=both&along.inside;
                if(!(seen&(seen>>1)).any()||seen.count()*2<along.inside.count()||
                   !across.anchored(*upper,*upper)||!across.covers(*upper))return false;
            }else if(!along.covers(left)||!along.covers(right)||(both&along.inside).count()<3)return false;
            if(!along.anchored(left,right))return false;
            const bool obscuredTop=upper&&!across.covers(*upper);
            const bool obscuredBottom=lower&&!across.covers(*lower);
            const bool holdOnly=obscuredTop||obscuredBottom;
            if(holdOnly&&(!upper||!lower))return false;
            if(obscuredTop&&(!across.concealed(*upper)||
                             (upper->hits&~across.inside).count()<4))return false;
            // A large pet may cover the lower edge as well during a
            // scroll. Require matching peer rows and BOTH measured sides.
            // This evidence can carry a rider, never create a new rail.
            if(obscuredBottom&&(!across.concealed(*lower)||
                    (upper->hits&lower->hits&~across.inside).count()<6||
                    (both&along.inside).count()*4<along.inside.count()*3))return false;
            // A caption band interrupting BOTH walls separates two rows.
            // Never use the previous row as the missing edge of the next.
            Hits absent=along.inside&~(left.hits|right.hits|left.pet|right.pet);
            if((absent&(absent>>1)&(absent>>2)&(along.inside<<2)&(along.inside>>4)).any())return false;
            auto local=across;
            if(!columns.validate(local,left.pos,right.pos,along.inside,width,checks)||
               !rows.validate(along,top,bottom,across.inside,height,checks))return false;
            const int spill=int(((left.hits|right.hits)&along.beyond).count());
            // When a popup hides just one side, the other wall continues.
            // End BOTH sides where the shared evidence ends.
            const bool partial=shortTop||(spill&&openBottom);
            if(spill&&openTop)return false;
            // A popup cut can imitate a lower edge across most of the
            // cell. If a wall continues, a true bottom must meet both
            // corners independently of the upper outline.
            if(spill&&lower&&!across.anchored(*lower,*lower))return false;
            if(partial&&(!across.anchored(*upper,*upper)||holdOnly))return false;
            if((upper&&!obscuredTop&&!local.supported(*upper))||
               (lower&&!obscuredBottom&&!local.supported(*lower)))return false;
            int confidence=along.strength(left)+along.strength(right)-28*spill;
            if(upper)confidence+=obscuredTop?60:across.strength(*upper);
            if(lower)confidence+=obscuredBottom?60:across.strength(*lower);
            if(upper&&lower){
                if(!across.anchored(*upper,*lower))return false;
                confidence+=140;
            }
            if(proposals.size()<512)
                proposals.push_back({{{left.pos,top,right.pos,bottom},openTop,openBottom,holdOnly},confidence,partial});
            return true;
        };
        // Scrolling can hide one horizontal edge behind the viewport or a
        // sticky header. End at the last *observed* pair of wall samples.
        auto clipped=[&](const Profile& p,int step){
            const int pos=p.pos;
            int last=-1,gap=0;
            const int begin=y.index(pos)-(step<0);
            for(int i=begin;i>=0&&i<y.steps;i+=step){
                if(both[i]){last=y.center(i);gap=0;}
                else if(!left.pet[i]&&!right.pet[i]&&++gap>(last<0?3:1))break;
            }
            if(last<0)return;
            if(step>0)add(pos,last+1,&p,nullptr);
            else add(last,pos,nullptr,&p);
        };
        std::vector<const Profile*> ends;
        for(auto& bottom:x.finish)if(across.covers(bottom)||across.concealed(bottom))ends.push_back(&bottom);
        for(std::size_t i=0;i<x.start.size();++i){
            const auto& top=x.start[i];
            if(!across.covers(top)&&!across.concealed(top))continue;
            bool full=false;
            for(auto* bottom:ends)if(bottom->mates[i]&&add(top.pos,bottom->pos,&top,bottom))full=true;
            if(!full)clipped(top,1);
        }
        for(auto* bottom:ends)clipped(*bottom,-1);
    }
    // Compare the best vertical fit first. Within one row walk in from
    // the outer left boundary to its first closing side. Inset artwork
    // and the reverse side of a thin border are competing explanations,
    // not two extra platforms.
    std::stable_sort(proposals.begin(),proposals.end(),[](const auto& a,const auto& b){
        const auto r=a.card.box,s=b.card.box;
        if(r.top!=s.top)return r.top<s.top;
        if(r.bottom!=s.bottom)return r.bottom<s.bottom;
        if(r.left!=s.left)return r.left<s.left;
        return r.right<s.right;
    });
    int last=-1;
    Box row{};
    for(auto& p:proposals){
        const auto b=p.card.box;
        if(row.top!=b.top||row.bottom!=b.bottom){row=b;last=-1;}
        if(p.card.openTop||p.card.openBottom)continue;
        if(b.left<last)p.score-=110;
        else last=b.right;
    }
    std::stable_sort(proposals.begin(),proposals.end(),[](const Proposal& a,const Proposal& b){
        const bool cut=a.card.openTop||a.card.openBottom;
        if(cut!=(b.card.openTop||b.card.openBottom))return !cut;
        if(!cut)return a.score>b.score;
        // A truncated outline has only one horizontal anchor. Walk in
        // from its outermost side, taking the first matching opposite wall.
        const auto r=a.card.box,s=b.card.box;
        if(r.left!=s.left)return r.left<s.left;
        if(r.right!=s.right)return r.right<s.right;
        return r.height()>s.height();
    });
    for(const auto& candidate:proposals){
        const auto r=candidate.card.box;
        if(candidate.needsPeer&&std::none_of(result.begin(),result.end(),[&](const Card& peer){
            auto b=peer.box;
            return !peer.openTop&&!peer.openBottom&&!peer.holdOnly&&
                b.left==r.left&&b.right==r.right&&(b.bottom<=r.top||b.top>=r.bottom);
        }))continue;
        if(std::none_of(result.begin(),result.end(),[&](const Card& panel){
            const auto b=panel.box;
            return r.left<b.right&&r.right>b.left&&r.top<b.bottom&&r.bottom>b.top;
        }))result.push_back(candidate.card);
        if(result.size()>=visualCardLimit)break;
    }
    return result;
}
// A wheel burst may reuse recently verified X extents. Re-measure all
// visible Y anchors. A missing/ambiguous pair, resize or new occluder
// requests a second perpendicular sweep in this very same sample.
inline bool followRows(const Axis& x,const InteriorFrame& prior,int dpi,
                       std::vector<Card>& panels,std::vector<Boundary>& walls){
    if(prior.parts.empty()||!x.steps)return false;
    const auto c=prior.client;
    if(c.width()!=x.span)return false;
    for(const auto& part:prior.parts){
        if(!part.supplemental)continue;
        auto b=part.rect;
        const bool upper=!part.masks.empty()&&part.masks[0].top==b.top;
        const bool lower=!part.masks.empty()&&part.masks[0].bottom==b.bottom;
        b.left-=c.left;b.right-=c.left;b.top-=c.top;b.bottom-=c.top;
        if(part.kind==InteriorKind::Seam){
            if(b.height()>b.width())walls.push_back({b,1000,true});
            continue;
        }
        if(part.kind!=InteriorKind::Card||part.masks.size()>1||b.width()<1||b.left<0||b.right>x.span)return false;
        Span across(x.index(b.left),x.index(b.right),x.steps);
        int best=MulDiv(121,dpi,96),runner=best+5,delta=0;
        auto consider=[&](int change){
            if(std::abs(change)<best){runner=best;best=std::abs(change);delta=change;}
            else if(change!=delta)runner=std::min(runner,std::abs(change));
        };
        if(upper){
            for(auto& p:x.finish)if(across.supported(p))consider(p.pos-b.bottom);
        }else for(std::size_t i=0;i<x.start.size();++i){
            const auto& p=x.start[i];
            if(!across.supported(p))continue;
            if(lower||std::any_of(x.finish.begin(),x.finish.end(),[&](const auto& q){
                return q.mates[i]&&q.pos-p.pos==b.height()&&across.supported(q);
            }))consider(p.pos-b.top);
        }
        if(best>=MulDiv(121,dpi,96)||runner<=best+2)return false;
        if(!upper)b.top+=delta;
        if(!lower)b.bottom+=delta;
        if(b.top<0||b.bottom>c.height()||b.height()<MulDiv(56,dpi,96))return false;
        for(auto& panel:panels){
            auto a=panel.box;
            if(a.left<b.right&&a.right>b.left&&a.top<b.bottom&&a.bottom>b.top)return false;
        }
        panels.push_back({b,upper,lower});
    }
    return true;
}
// The compositor can advance between the two sparse StretchBlts. For an
// occupied column remeasure top AND bottom in the first exposure. The old
// width is a search window, never evidence of another unobserved platform.
// These alternatives are only for matching an existing occupant.
inline void locateFoot(const Outlines& out,FootWatch::Slot& pin,Box r,int dpi){
    const auto& x=out.horizontal;
    if(std::count_if(pin.contour.begin(),pin.contour.end(),[](unsigned c){return c!=0;})<3)return;
    // Scan only displacements proposed by a fresh upper OR lower edge.
    // Subpixel scaling can round the height differently by one pixel.
    const int distance=MulDiv(440,dpi,96);
    int best=0,runner=0,offset=0;
    auto test=[&](int shift){
        if(std::abs(shift)>distance)return;
        Box b{r.left,r.top+shift,r.right,r.bottom+shift};
        auto key=out.contour(b);
        unsigned first=0;
        bool varied=false;
        int same=0;
        for(unsigned k=0;k<key.size();++k)if(key[k]&&key[k]==pin.contour[k]){
            if(first&&first!=key[k])varied=true;
            first=key[k];++same;
        }
        if(!varied||same<3)return;
        if(same>best){
            if(std::abs(shift-offset)>2)runner=best;
            best=same;offset=shift;
        }else if(std::abs(shift-offset)>2)runner=std::max(runner,same);
    };
    for(const auto& p:x.start)if(p.pos>=r.top-distance&&p.pos<=r.top+distance)test(p.pos-r.top);
    for(const auto& p:x.finish)if(p.pos>=r.bottom-distance&&p.pos<=r.bottom+distance)test(p.pos-r.bottom);
    if(best>runner){pin.located=true;pin.dy=offset;}
}
inline void followFeet(const Outlines& out,InteriorFrame& f,int dpi,
                       int dx,int dy,std::vector<Card>& panels){
    const auto& x=out.horizontal;
    if(!x.steps||!f.watch.active())return;
    const int slack=std::max(2,MulDiv(2,dpi,96));
    for(auto& pin:f.watch.slots){
        if(!pin.token||pin.seam)continue;
        auto r=pin.box;
        r.left-=dx;r.right-=dx;r.top-=dy;r.bottom-=dy;
        if(r.left<0||r.right>x.span||r.height()<MulDiv(56,dpi,96))continue;
        locateFoot(out,pin,r,dpi);
        Span lane(x.index(r.left),x.index(r.right),x.steps);
        for(size_t i=0;i<x.start.size();++i){
            const auto& top=x.start[i];
            if(std::abs(top.pos-r.top)>MulDiv(440,dpi,96))continue;
            const bool shown=lane.covers(top);
            if(!shown&&!lane.concealed(top))continue;
            const Profile* best=nullptr;
            int fit=slack+1;
            for(const auto& end:x.finish){
                const int delta=std::abs(end.pos-top.pos-r.height());
                if(delta>=fit||!end.mates[i])continue;
                const bool base=lane.covers(end);
                if(!base&&!lane.concealed(end))continue;
                if(!lane.anchored(top,end))continue;
                // A pet can hide a stroke. A peer pair at the same Y
                // must then corroborate it. A blank slot cannot vote.
                if((!shown||!base)&&(top.hits&end.hits&~lane.inside).count()<4)continue;
                if(!shown&&!base){
                    // A quick scroll can put both lips behind the same pet.
                    // The perpendicular sweep may already contain a
                    // different frame. Require several tiles' worth of
                    // simultaneous paired spans on this very row.
                    const auto both=top.hits&end.hits&~lane.inside;
                    if(both.count()<std::max<std::size_t>(10,lane.inside.count()*2)||
                       (both&(both>>1)&(both>>2)).count()<6)continue;
                }
                best=&end;fit=delta;
            }
            if(!best)continue;
            const Box b{r.left,top.pos,r.right,best->pos};
            Box screen{b.left+dx+f.client.left,b.top+dy+f.client.top,
                       b.right+dx+f.client.left,b.bottom+dy+f.client.top};
            if(std::any_of(f.covers.begin(),f.covers.end(),[&](const auto& c){
                return c.left<screen.right&&c.right>screen.left&&c.top<=screen.top&&c.bottom>screen.top;
            }))continue;
            // Adjacent pets can hide both gutters. Split a spurious
            // envelope only on a unique contour or a strongly supported
            // matching row with a visible edge in the occupied column.
            const bool identified=pin.located&&std::abs(top.pos-r.top-pin.dy)<=slack;
            const bool row=(shown||lane.covers(*best))&&
                (top.hits&best->hits&~lane.inside).count()>=2*lane.inside.count();
            if(identified||row){
                panels.erase(std::remove_if(panels.begin(),panels.end(),[&](const Card& p){
                    const auto q=p.box;
                    if(q.left>b.left+slack||q.right<b.right-slack)return false;
                    if(p.openTop||p.openBottom)
                        return (row&&(identified||q.width()>=2*b.width())&&q.top<b.bottom&&b.top<q.bottom)||
                               std::abs(q.bottom-b.top)<=slack||std::abs(q.top-b.bottom)<=slack||
                               (p.openBottom&&std::abs(q.top-b.top)<=slack)||
                               (p.openTop&&std::abs(q.bottom-b.bottom)<=slack)||
                               (std::abs(q.left-b.left)<=slack&&std::abs(q.right-b.right)<=slack&&
                                std::min(q.bottom,b.bottom)>std::max(q.top,b.top));
                    return (q.width()>b.width()+slack||q.height()>b.height()+slack)&&
                        q.top<=b.top+slack&&q.bottom>=b.bottom-slack&&
                        (std::abs(q.top-b.top)<=slack||std::abs(q.bottom-b.bottom)<=slack);
                }),panels.end());
            }
            // Keep normal two-axis evidence and do not replace a different
            // card or a wide banner that has moved into this column.
            if(std::any_of(panels.begin(),panels.end(),[&](const auto& p){
                const auto a=p.box;
                if(a.left>=b.right||b.left>=a.right||a.top>=b.bottom||b.top>=a.bottom)return false;
                return a.left!=b.left||a.right!=b.right||
                    (!p.openTop&&!p.openBottom&&std::abs(a.top-b.top)<=slack&&
                     std::abs(a.bottom-b.bottom)<=slack);
            }))continue;
            panels.erase(std::remove_if(panels.begin(),panels.end(),[&](const auto& p){
                auto a=p.box;
                return a.left==b.left&&a.right==b.right&&a.top<b.bottom&&b.top<a.bottom;
            }),panels.end());
            if(panels.size()<visualCardLimit)panels.push_back({b,false,false,true});
        }
    }
}
// A large rider can hide most of a short divider. Recover a narrow
// stroke only inside its previously occupied span. The two transitions
// must agree on every visible sample, including a measured endpoint.
// Use only sparse geometry from this frame, never a stored image.
inline void followSeams(const Outlines& out,const InteriorFrame& frame,int dpi,int dx,int dy,
                        std::vector<Boundary>& lines){
    for(const auto& pin:frame.watch.slots){
        if(!pin.token||!pin.seam)continue;
        auto b=pin.box;
        b.left-=dx;b.right-=dx;b.top-=dy;b.bottom-=dy;
        const bool wall=b.height()>b.width();
        const auto& axis=wall?out.vertical:out.horizontal;
        const int left=wall?b.top:b.left,right=wall?b.bottom:b.right;
        if(!axis.steps||left<0||right>axis.span)continue;
        const Span lane(axis.index(left),axis.index(right),axis.steps);
        const int pos=wall?b.left:b.top;
        for(const auto& row:axis.masked){
            if(std::abs(row.pos-pos)>MulDiv(192,dpi,96))continue;
            const auto seen=lane.inside&~row.pet;
            if(seen==lane.inside||seen.count()<2||(seen&row.hits)!=seen||
               (lane.beyond&row.hits).any())continue;
            if((seen&(lane.inside&~(lane.inside<<1))).none()&&
               (seen&(lane.inside&~(lane.inside>>1))).none())continue;
            const Box rect=wall?Box{row.pos,left,row.pos+1,right}:Box{left,row.pos,right,row.pos+1};
            if(std::any_of(frame.covers.begin(),frame.covers.end(),[&](Box cover){
                return cover.left<rect.right+dx+frame.client.left&&cover.right>rect.left+dx+frame.client.left&&
                       cover.top<rect.bottom+dy+frame.client.top&&cover.bottom>rect.top+dy+frame.client.top;
            }))continue;
            lines.push_back({rect,0,wall,0,0,true});
        }
    }
}
inline void append(std::vector<Boundary>& lines,InteriorFrame& frame,int dpi,
                   const Outlines& outlines={},int dx=0,int dy=0,const std::vector<Card>* measured=nullptr){
    std::stable_sort(lines.begin(),lines.end(),[](auto& a,auto& b){return a.score>b.score;});
    const auto c=frame.client;
    if(frame.watch.active())frame.watch.own=outlines.own;
    auto panels=measured?*measured:cards(outlines,dpi);
    followFeet(outlines,frame,dpi,dx,dy,panels);
    Window id=Window(13)<<(sizeof(Window)*8-4);
    static_assert(2*visualSeamsPerAxis<=256);
    Window cardId=id+256; // keep seam slots independent of card count
    for(auto& panel:panels){
        auto& r=panel.box;
        r.left+=dx;r.right+=dx;r.top+=dy;r.bottom+=dy;
        Box a{r.left+c.left,r.top+c.top,r.right+c.left,r.bottom+c.top};
        InteriorPart part{++cardId,InteriorKind::Card,a,false,{}};
        part.supplemental=true;
        part.holdOnly=panel.holdOnly;
        if(!panel.openTop&&!panel.openBottom)
            part.contour=outlines.contour({r.left-dx,r.top-dy,r.right-dx,r.bottom-dy});
        if(panel.openTop)part.masks.push_back({a.left,a.top,a.right,a.top+1});
        if(panel.openBottom)part.masks.push_back({a.left,a.bottom-1,a.right,a.bottom});
        frame.parts.push_back(std::move(part));
    }
    std::vector<Boundary> saved;
    std::size_t used[2]{};
    const int tolerance=MulDiv(15,dpi,96);
    followSeams(outlines,frame,dpi,dx,dy,lines);
    for(auto l:lines){
        if(used[l.wall]>=visualSeamsPerAxis)continue;
        auto& r=l.box;
        r.left+=dx;r.right+=dx;r.top+=dy;r.bottom+=dy;
        if(r.left<0||r.top<0||r.right>c.width()||r.bottom>c.height())continue;
        if(!l.wall&&r.top<MulDiv(31,dpi,96))continue;
        // Close to an end, the pet can cover the last samples entirely.
        // Recover only an occupied line, with the opposite end still
        // measured and no extension beyond the pet's own clipped region.
        if(l.hiddenLo||l.hiddenHi)for(const auto& pin:frame.watch.slots){
            const auto b=pin.box;
            if(!pin.token||!pin.seam||l.wall!=(b.height()>b.width()))continue;
            if((l.wall?r.left:r.top)!=(l.wall?b.left:b.top))continue;
            int& lo=l.wall?r.top:r.left;
            int& hi=l.wall?r.bottom:r.right;
            const int left=l.wall?b.top:b.left,right=l.wall?b.bottom:b.right;
            if((hi-lo)*2<right-left)continue;
            if(hi==right&&lo>left&&lo-left<=l.hiddenLo)lo=left;
            if(lo==left&&hi<right&&right-hi<=l.hiddenHi)hi=right;
        }
        // The perimeter supersedes its shorter seam fragments as well as
        // straight seams inside the photo or caption.
        if(std::any_of(panels.begin(),panels.end(),[&](const Card& panel){
            auto b=panel.box;
            // A clipped wall ends at the last supporting sample. A parallel
            // seam may extend half a sample farther to the viewport edge.
            const int margin=l.wall?std::max(3,MulDiv(25,dpi,96)):3;
            return r.left>=b.left-3&&r.right<=b.right+3&&
                r.top>=b.top-(panel.openTop?margin:3)&&r.bottom<=b.bottom+(panel.openBottom?margin:3);
        }))continue;
        // Two aligned cards may fall within the gap tolerance for a
        // single long seam. Keep the real gutter between them open.
        if(std::count_if(panels.begin(),panels.end(),[&](const Card& panel){
            const auto b=panel.box;
            if(l.wall)return (std::abs(r.left-b.left)<=2||std::abs(r.left-b.right)<=2)&&
                             std::min(r.bottom,b.bottom)-std::max(r.top,b.top)>24;
            return (std::abs(r.top-b.top)<=2||std::abs(r.top-b.bottom)<=2)&&
                   std::min(r.right,b.right)-std::max(r.left,b.left)>24;
        })>1)continue;
        bool duplicate=false;
        for(auto& q:saved)if(l.wall==q.wall){
            auto b=q.box;
            if(l.wall?std::abs(r.left-b.left)<tolerance&&r.top<b.bottom&&b.top<r.bottom:
                      std::abs(r.top-b.top)<tolerance&&r.left<b.right&&b.left<r.right){duplicate=true;break;}
        }
        if(!duplicate){saved.push_back(l);++used[l.wall];}
    }
    std::sort(saved.begin(),saved.end(),[](auto& a,auto& b){
        if(a.wall!=b.wall)return a.wall<b.wall;
        if(a.box.top!=b.box.top)return a.box.top<b.box.top;
        return a.box.left<b.box.left;
    });
    for(auto l:saved){
        Box a=l.box;
        a.left+=c.left;a.right+=c.left;a.top+=c.top;a.bottom+=c.top;
        InteriorPart part{++id,InteriorKind::Seam,a,false,{}};
        part.supplemental=true;
        part.holdOnly=l.held;
        frame.parts.push_back(std::move(part));
    }
}

// Exclude the bounds of every preceding top-level window, including other
// windows of the same application and our own overlay. Round outward in the
// reduced coordinate system so a neighbouring covered pixel is never voted.
struct Occlusion {
    HWND root;
    Box c;
    bool found=false,invalid=false;
    std::vector<Box> covers,own;
    static BOOL CALLBACK visit(HWND w,LPARAM l){
        auto& o=*reinterpret_cast<Occlusion*>(l);
        if(w==o.root){o.found=true;return FALSE;}
        if(!IsWindowVisible(w)||IsIconic(w))return TRUE;
        DWORD cloak=0;
        if(SUCCEEDED(DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloak,sizeof(cloak)))&&cloak)return TRUE;
        RECT r{};
        if(!GetWindowRect(w,&r)){o.invalid=true;return FALSE;}
        if(r.left>=o.c.right||r.right<=o.c.left||r.top>=o.c.bottom||r.bottom<=o.c.top)return TRUE;
        if(o.covers.size()>=96){o.invalid=true;return FALSE;}
        o.covers.push_back({int(r.left),int(r.top),int(r.right),int(r.bottom)});
        DWORD pid=0;
        if(GetWindowThreadProcessId(w,&pid)&&pid==GetCurrentProcessId())o.own.push_back(o.covers.back());
        return TRUE;
    }
};
inline bool sweep(HDC screen,const Occlusion& cut,int dpi,bool wall,std::vector<Boundary>& out,Outlines& outlines){
    const auto c=cut.c;
    const int span=wall?c.height():c.width(),depth=wall?c.width():c.height();
    int steps=sampleCount(span,dpi);
    if(steps<8)return true;
    const int w=wall?depth:steps,h=wall?steps:depth;
    BITMAPINFO info{};
    auto& b=info.bmiHeader;
    b.biSize=sizeof(b); b.biWidth=w;b.biHeight=-h;b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;
    HDC dc=CreateCompatibleDC(screen);
    if(!dc)return false;
    void* bits=nullptr;
    auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!bmp||!bits){if(bmp)DeleteObject(bmp);DeleteDC(dc);return false;}
    auto old=SelectObject(dc,bmp);
    auto buffer=static_cast<Pixel*>(bits);
    std::fill_n(buffer,w*h,missing);
    bool ok=old&&SetStretchBltMode(dc,COLORONCOLOR);
    for(const auto& r:cut.covers){
        int x=std::max(0,r.left-c.left),y=std::max(0,r.top-c.top);
        int u=std::min(c.width(),r.right-c.left),v=std::min(c.height(),r.bottom-c.top);
        if(ExcludeClipRect(dc,x*w/c.width(),y*h/c.height(),(u*w+c.width()-1)/c.width(),
                           (v*h+c.height()-1)/c.height())==ERROR)ok=false;
    }
    // No full-resolution intermediary. Each sweep samples only every
    // 12 DIP or coarser (at most 96 lines) along one axis, keeping single-pixel detail along the other.
    ok=ok&&GetForegroundWindow()==cut.root&&
       StretchBlt(dc,0,0,w,h,screen,c.left,c.top,c.width(),c.height(),SRCCOPY)&&GdiFlush();
    std::vector<Box> hidden;
    for(const auto& r:cut.own){
        hidden.push_back({std::max(0,r.left-c.left)*w/c.width(),std::max(0,r.top-c.top)*h/c.height(),
                     (std::min(c.width(),r.right-c.left)*w+c.width()-1)/c.width(),
                     (std::min(c.height(),r.bottom-c.top)*h+c.height()-1)/c.height()});
    }
    if(!wall)outlines.own=cut.own;
    if(ok&&GetForegroundWindow()==cut.root)find({buffer,steps,span,depth,wall,&hidden},dpi,out,&outlines);
    else ok=false;
    SecureZeroMemory(bits,std::size_t(w)*h*sizeof(Pixel));
    SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
    return ok;
}
template<class StillAllowed>
inline void collect(InteriorFrame& frame,HWND root,StillAllowed current,const InteriorFrame* prior=nullptr){
    auto c=frame.client;
    if(!current()||GetForegroundWindow()!=root||c.width()<160||c.height()<100||
       c.width()>8192||c.height()>8192)return;
    DWORD guard=0;
    if(GetWindowDisplayAffinity(root,&guard)&&guard!=WDA_NONE)return;
    // Do not analyse outside the monitor, borderless full-screen games,
    // or a protected desktop. Work on a clipped copy of the client bounds.
    MONITORINFO info{sizeof(MONITORINFO),{},{},0};
    if(!GetMonitorInfoW(MonitorFromWindow(root,MONITOR_DEFAULTTONULL),&info))return;
    auto r=info.rcMonitor;
    if(c.left<=r.left&&c.right>=r.right&&c.top<=r.top&&c.bottom>=r.bottom&&
       !(GetWindowLongW(root,GWL_STYLE)&WS_CAPTION))return;
    c={std::max<int>(c.left,r.left),std::max<int>(c.top,r.top),
       std::min<int>(c.right,r.right),std::min<int>(c.bottom,r.bottom)};
    if(c.width()<160||c.height()<100)return;
    Occlusion cut{root,c,false,false,{}, {}};
    EnumWindows(Occlusion::visit,reinterpret_cast<LPARAM>(&cut));
    if(!cut.found||cut.invalid||!current())return;
    // Static app overlays may remain for an entire session. They are
    // excluded on every sweep. A change to their geometry, not the mere
    // presence of one, invalidates the last perpendicular measurement.
    auto equal=[](Box a,Box b){
        return a.left==b.left&&a.top==b.top&&a.right==b.right&&a.bottom==b.bottom;
    };
    if(prior||frame.watch.active())for(const auto& b:cut.covers)
        if(std::none_of(cut.own.begin(),cut.own.end(),[&](Box p){return equal(p,b);}))
            frame.covers.push_back(b);
    HDC screen=GetDC(nullptr);if(!screen)return;
    std::vector<Boundary> out;
    Outlines outlines;
    const int dpi=std::clamp(int(GetDpiForWindow(root)),72,384);
    bool ok=sweep(screen,cut,dpi,false,out,outlines)&&current();
    std::vector<Card> measured;
    std::vector<Boundary> walls;
    if(ok&&prior&&prior->root==frame.root&&prior->generation==frame.generation&&
       prior->pid==frame.pid&&frame.sampledMs-prior->sampledMs<=100&&
       std::equal(frame.covers.begin(),frame.covers.end(),prior->covers.begin(),prior->covers.end(),equal)&&
       c.left==prior->client.left&&c.top==prior->client.top&&
       c.right==prior->client.right&&c.bottom==prior->client.bottom&&
       c.left==frame.client.left&&c.top==frame.client.top&&c.right==frame.client.right&&c.bottom==frame.client.bottom&&
       followRows(outlines.horizontal,*prior,dpi,measured,walls)){
        out.insert(out.end(),walls.begin(),walls.end());
        frame.rowsOnly=true;
    }else if(ok)ok=sweep(screen,cut,dpi,true,out,outlines);
    ReleaseDC(nullptr,screen);
    if(!ok||!current())return;
    const auto original=frame.parts.size();
    append(out,frame,dpi,outlines,c.left-frame.client.left,c.top-frame.client.top,frame.rowsOnly?&measured:nullptr);
    if(!current())frame.parts.resize(original);
}
}
