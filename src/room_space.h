#pragma once
#include "nest_camera.h"
#include <limits>

namespace prune::world::space {
// All tests are in physical room coordinates. Point.y is depth in the floor plan.
// Y increases downward. Pads, the rug and the mattress have a walkable top;
// the other objects have a solid footprint at every intersecting height.
struct Box {
    float l,r,back,front,top,bottom;
    int owner;
    bool inside(Point p)const{return p.x>l&&p.x<r&&p.y>back&&p.y<front;}
    bool crosses(Point a,Point b)const{
        float start=0,end=1;
        auto slab=[&](float x,float d,float lo,float hi){
            if(std::abs(d)<.0001f)return x>lo&&x<hi;
            float u=(lo-x)/d,v=(hi-x)/d;
            start=std::max(start,std::min(u,v));end=std::min(end,std::max(u,v));
            return start<end;
        };
        return slab(a.x,b.x-a.x,l,r)&&slab(a.y,b.y-a.y,back,front);
    }
};
inline float distance(Point a,Point b){return std::hypot(a.x-b.x,a.y-b.y);}
inline float radius(int i){return i?28.f:24.f;}
constexpr float aisle=63,loft=-43,ladder=-1;
constexpr float supportZ[FurnCount]={-97,12,106,12,aisle,-71,-97,113,118,12};
constexpr float supportY[FurnCount]={153,402,412,397,409,412,412,412,412,400};
inline float rackDepth(int toy){
    int st=toyStorage(toy);
    return st==Shelf?anchorDepth(st)+9:st==Desk&&toy==Flower?anchorDepth(st)-9:anchorDepth(st);
}
inline float rackDepth(const State& s,int toy){
    return s.keepsakes.where(toy)>=0?99.f:rackDepth(toy);
}
inline float sizeAtRest(int toy){return toy<3?.72f:toy<9?.86f:.78f;}
struct Floor {
    std::array<Box,18> box{};
    int count=0,hard=0;
    float wall=0;
    explicit Floor(const State& s,int i,float feet=412){
        const float pad=radius(i)+1;
        wall=16+pad;
        auto add=[&](int id,float x,float z,float w,float d,float top,float bottom=412){
            if(feet<=top||feet-(i?45:54)>=bottom)return;
            box[count++]={x-w-pad,x+w+pad,z-d-pad,z+d+pad,top,bottom,id};
        };
        auto model=[&](int id,float w,float d,float top){
            add(id,s.furniture[id].gx(),anchorDepth(id),w,d,top);
        };
        model(Lamp,26,19,355);model(Plant,21,20,338);
        model(Desk,39,17,372);model(Chest,41,25,372);
        model(Shelf,41,24,94);
        add(-2,60,-38,26,6,175);
        add(-3,89,-133,71,60,177);
        add(-4,242,-188,76,24,331);
        add(-5,94,-127,82,85,176,187);
        add(-6,90,-125,68,54,266,300);
        hard=count;
        for(int k:{Sofa,Cushion,Pouf})
            add(k,s.furniture[k].gx(),k==Sofa?-1.f:0.f,
                k==Sofa?60.f:27.f,k==Sofa?31.f:24.f,384);
    }
    bool free(Point pt)const{
        if(pt.x<wall||pt.x>W-wall||pt.y < -125||pt.y>174)return false;
        for(int k=0;k<count;++k)if(box[k].inside(pt))return false;
        return true;
    }
    // Project a drop or a migrated save onto the nearest clear support, including
    // concave junctions where the closest edge of one volume is inside another.
    Point nearest(Point pt)const{
        if(free(pt))return pt;
        Point best{std::clamp(pt.x,wall,W-wall),aisle};
        float cost=std::numeric_limits<float>::max();
        auto tryAt=[&](float x,float z){
            Point p{std::clamp(x,wall,W-wall),std::clamp(z,-125.f,174.f)};
            float score=(p.x-pt.x)*(p.x-pt.x)+(p.y-pt.y)*(p.y-pt.y);
            if(score<cost&&free(p)){best=p;cost=score;}
        };
        tryAt(pt.x,pt.y);
        for(int k=0;k<count;++k){
            const auto& b=box[k];
            for(float x:{b.l-.25f,b.r+.25f}){
                tryAt(x,pt.y);
                for(int j=0;j<count;++j)for(float z:{box[j].back-.25f,box[j].front+.25f})tryAt(x,z);
            }
            for(float z:{b.back-.25f,b.front+.25f})tryAt(pt.x,z);
        }
        return best;
    }
    bool clear(Point a,Point b)const{
        for(int k=0;k<count;++k)if(!box[k].inside(a)&&box[k].crosses(a,b))return false;
        return true;
    }
    // Shortest unobstructed path through expanded box corners. Run once at a
    // decision point, never per pixel or per render. A stop is an interruptible
    // turn, so the next segment can respond to a newly occupied aisle.
    Point next(Point a,Point dest)const{
        if(clear(a,dest))return dest;
        constexpr int N=2+18*4;
        std::array<Point,N> p{a,dest};
        int n=2;
        for(int j=0;j<count;++j){
            const auto& b=box[j];
            for(float x:{b.l-.6f,b.r+.6f})for(float z:{b.back-.6f,b.front+.6f}){
                Point v{x,z};
                if(free(v)&&distance(v,a)>.1f)p[n++]=v;
            }
        }
        float cost[N];int via[N]{};bool done[N]{};
        std::fill_n(cost,n,1.e8f);cost[0]=0;
        for(int j=0;j<n;++j){
            int u=-1;
            for(int i=0;i<n;i++)if(!done[i]&&(u<0||cost[i]<cost[u]))u=i;
            if(u<0||cost[u]>=1.e8f)break;
            if(u==1){while(via[u])u=via[u];return p[u];}
            done[u]=true;
            for(int v=1;v<n;v++)if(!done[v]){
                float value=cost[u]+distance(p[u],p[v]);
                if(value<cost[v]&&clear(p[u],p[v])){via[v]=u;cost[v]=value;}
            }
        }
        return a;
    }
    Point waypoint(Point a,Point dest,const Person* other=nullptr,Point reserved={}){
        dest=nearest(dest);
        if(other){
            int count0=count;
            auto reserve=[&](float x,float z){
                Box body{x-52,x+52,z-52,z+52,other->worldY-45,other->worldY,-7};
                if(!body.inside(a)&&!body.inside(dest))box[count++]=body;
            };
            if(other->worldY>357||other->furniture==Shelf)reserve(other->x,other->furniture==Shelf?supportZ[Shelf]:other->depth);
            if(reserved.x>0)reserve(reserved.x,reserved.y);
            auto turn=next(a,dest);
            if(distance(turn,a)<.1f){
                // A guest blocking the entire aisle can be passed on the
                // rounded cushions. Only their soft top is traversable.
                Floor alternate=*this;
                for(int k=count0;k<count;++k)alternate.box[hard+k-count0]=box[k];
                alternate.count=hard+count-count0;
                turn=alternate.next(a,dest);
            }
            count=count0;
            if(distance(turn,a)>.1f)return turn;
        }
        return next(a,dest);
    }
};
// Contact height on the three soft volumes. Approach the seat with a
// rounded ramp and leave the far lip only after the body has cleared it.
inline float onPad(const State& s,float x,float z){
    float lift=0;
    for(int k:{Sofa,Cushion,Pouf}){
        float dx=std::max(0.f,std::abs(x-s.furniture[k].gx())-(k==Sofa?52.f:20.f));
        float dz=std::max(0.f,std::abs(z)-(k==Sofa?23.f:17.f));
        float d=std::clamp(std::hypot(dx,dz)/30.f,0.f,1.f);
        float height=(k==Sofa?18.f:k==Cushion?14.f:12.f)+10*std::clamp(-z/17.f,0.f,1.f);
        lift=std::max(lift,height*(1-d*d*(3-2*d)));
    }
    return lift;
}
// Plane used for manual drops and releases after crossing the doorway.
inline Point landing(const State& s,int i,Point requested){
    Floor map(s,i);
    Point p=map.nearest(requested);
    const auto& q=s.pet[1-i];
    if(q.site==Inside&&q.worldY>365&&distance(p,{q.x,q.depth})<58){
        map.box[map.count++]={q.x-58,q.x+58,q.depth-58,q.depth+58,q.worldY-54,q.worldY,-7};
        p=map.nearest(p);
    }
    return p;
}
}

