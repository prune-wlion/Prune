#pragma once
#include "playthings.h"

namespace prune::life::toy {
// Return vertices as offsets in actual desktop pixels. Projection to the
// local effect surface is deliberately separate so it can be tested offscreen.
inline void build(sculpt::Mesh& mesh,const Possession& p,float phase){
    sculptLifeProp(mesh,p.item,p.age,p.item==0&&p.rotor>=0?p.rotor:phase);
    const auto r=angles(p);
    const auto x=sculpt::rotate({1,0,0},r),y=sculpt::rotate({0,1,0},r),z=sculpt::rotate({0,0,1},r);
    auto rotate=[&](V v){return x*v.x+y*v.y+z*v.z;};
    float low=-1e6f;
    for(auto& v:mesh.vertices){
        v.p=rotate(v.p)*(.01f*p.size);
        v.n=rotate(v.n);
        // The loose strand bends against the floor. It cannot lever the
        // whole ball of wool upwards like a rigid peg on every revolution.
        if(p.item==2&&v.p.y>.415f*p.size){
            float excess=v.p.y-.415f*p.size;
            v.p.y=.415f*p.size+.025f*p.size*std::tanh(excess/(.025f*p.size));
            v.p.x+=std::copysign(.56f*excess,v.p.x);
        }
        low=std::max(low,v.p.y);
    }
    if(!p.orb()){
        float dy=(p.floor-p.above-p.y-low);
        if(p.grip>0)dy=std::min(dy,dy*(1-p.grip));
        for(auto& v:mesh.vertices)v.p.y+=dy;
    }
}
// Integrate the lower silhouette into a compact, diffuse patch of contact.
// It narrows below a spindle, matches a book's width and vanishes in flight.
inline void shadeFoot(sculpt::Mesh& m,float floor,float pixel,float size){
    using namespace sculpt;
    if(size<=0||m.vertices.empty())return;
    float x0=1e6f,x1=-1e6f,bottom=-1e6f;
    for(auto& v:m.vertices)bottom=std::max(bottom,v.p.y);
    const float height=std::max(0.f,floor-bottom)/size;
    if(height>.55f)return;
    for(auto& v:m.vertices)if(bottom-v.p.y<size*.14f){
        x0=std::min(x0,v.p.x);x1=std::max(x1,v.p.x);
    }
    float cx=.5f*(x0+x1)+.14f*size*height;
    float rx=.57f*(x1-x0)+size*(.095f+.14f*height);
    float ry=std::max(.088f*size,1.28f*pixel);
    float strength=.27f*(1-step(height,0,.55f));
    constexpr int N=24;
    unsigned start=unsigned(m.vertices.size());
    for(int j=0;j<4;j++)for(int i=0;i<N;i++){
        float r=j/3.f,u=i*tau/N;
        auto k=m.add({cx+rx*r*std::cos(u),floor-.44f*ry+ry*r*std::sin(u),-178},{0,0,1},
                     {0x341d3b,strength*(1-r*r)*(1-r*r),sculpt::Contact});
        auto next=start+j*N+(i+1)%N;
        if(j)m.quad(k-N,k,next,next-N);
    }
}
}
