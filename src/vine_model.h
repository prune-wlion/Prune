#pragma once
#include "vine_pull.h"
#include "sculpt.h"

namespace prune::world::vine {
using namespace prune::sculpt;
using Mesh=sculpt::Mesh;
inline uint32_t pigment(uint32_t a,uint32_t b,float t){
    uint32_t out=0;
    for(int i:{0,8,16}){
        float c=(a>>i)&255;
        out|=uint32_t(.5f+c+(((b>>i)&255)-c)*t)<<i;
    }
    return out;
}

// A single set of parts for the living plant and the shed foliage. Each
// leaf has its own petiole, fold and midrib. Flowers face the desktop.
struct Sprig {
    V p;
    float length,width,angle,roll;
    uint32_t color;
    bool flower=false;
};
inline V stem(float y,float h,float age){
    float t=tau*age/120,q=.037f*y;
    float wind=.78f*std::sin(16*t-q)+.36f*std::sin(27*t-.6f*q+.9f);
    float root=gate(y,2,31,h-33,h)*step(std::abs(y-.5f*h),0,33);
    return {6+root*(1.14f*std::sin(.069f*y+.4f)+wind),y,.55f*std::sin(q)*root};
}
inline std::vector<Sprig> garden(float h,float age){
    std::vector<Sprig> pieces;
    float t=age*tau/120;
    constexpr uint32_t sage[]={0x67946b,0x83a56c,0x477d61,0x91aa72,0x65937a,0x749856,0x538670};
    for(int i=0;;++i){
        float y=4+i*13.9f+3.8f*std::sin(i*1.24f)+3.4f*std::sin(i*.62f);
        if(y>h-18)break;
        V base=stem(y,h,age);
        float q=.061f*y,breeze=.1f*std::sin(16*t-q)+.055f*std::sin(27*t+q*.8f);
        float sign=(i%2?1.f:-1.f)*(i%9==3?-1.f:1.f);
        for(int j=0;j<1+(i%5==1||i%5==3);++j){
            float d=j?-sign:sign;
            float span=d>0?gripWidth-base.x:base.x;
            float len=(j?7.4f:11.1f)+1.6f*std::sin(i*1.65f+j);
            float w=std::min((j?2.02f:2.67f)+.27f*std::sin(q),span*.53f);
            float a=d*std::clamp((span-2.12f)/len+.34f*breeze,.026f,.86f);
            V p=base+V{.44f*d,.94f+j*.62f,.42f+j};
            pieces.push_back({p,len,w,a,.29f*std::sin(15*t-q+3*j),sage[(i+3*j)%7]});
        }
    }
    pieces.push_back({stem(h-13,h,age),11.4f,2.68f,.12f*std::sin(16*t),-.1f,sage[0]});
    constexpr float places[]={.097f,.304f,.5f,.687f,.906f};
    constexpr uint32_t colors[]={0xf5d8cf,0xf9eed2,0xf0c1bf,0xe2cfdd,0xf9e0cc};
    for(int i=0;i<5;++i){
        float y=h*places[i],r=i==2?5.43f:i%2?4.05f:4.78f;
        float a=.17f*std::sin(16*t-.036f*y)+.63f*i;
        float x=i==2?VinePull::pin:6+(i%2?-.95f:.45f)+.42f*std::sin(16*t-y*.04f);
        pieces.push_back({{x,y,i==2?7.f:4.9f},r,0,a,0,colors[i],true});
    }
    return pieces;
}
inline void blade(Mesh& m,const Sprig& leaf){
    const V axis={std::sin(leaf.angle),std::cos(leaf.angle),0},side={axis.y,-axis.x,0};
    const float len=leaf.length;
    for(int j=0;j<=9;++j){
        float t=j/9.f,s=std::sin(t*pi),r=leaf.width*(.008f+std::pow(std::max(0.f,s),.71f)*(1.23f-.58f*t));
        for(int k=-3;k<=3;++k){
            float u=k/3.f,v=leaf.roll+.19f*t;
            V p=leaf.p+axis*(t*len)+side*(r*u*std::cos(v)+.027f*len*s);
            p.z+=.16f*len*s-r*(.28f*u*u+.16f*std::abs(u)+v*u);
            V n=unit(V{0,0,1}+side*(v+.67f*u)-axis*(.51f*std::cos(t*pi)));
            auto c=pigment(leaf.color,0xcddba1,(k==0?.24f:.04f)+.15f*t);
            auto a=m.add(p,n,{c,1,Matte});
            if(j&&k>-3)m.quad(a-8,a-7,a,a-1);
        }
    }
}
inline void bloom(Mesh& m,const Sprig& f){
    float r=f.length;
    for(int i=0;i<5;++i){
        float a=f.angle+tau*i/5;
        V axis={std::sin(a),-std::cos(a),0},side={-axis.y,axis.x,0};
        for(int j=0;j<=8;++j){
            float t=j/8.f,s=std::sin(pi*t);
            float w=(.007f+std::sqrt(std::max(0.f,s)))*(.28f+.22f*t);
            for(int k=-3;k<=3;++k){
                float u=k/3.f;
                V p=f.p+axis*(r*(.06f+.93f*t-.048f*std::exp(-8*u*u)*t*t))+side*(r*w*u);
                p.z+=r*(.24f*s+.07f*t-.18f*w*u*u+.10f*u*w);
                V n=unit(V{0,0,1}+side*(.62f*u-.16f)-axis*(.73f*std::cos(t*pi)));
                auto c=pigment(0xd09180,f.color,.38f+.62f*step(t,.02f,.74f));
                auto b=m.add(p,n,{c,1,Matte});
                if(j&&k>-3)m.quad(b-8,b-7,b,b-1);
            }
        }
    }
    m.ellipsoid(f.p+V{0,0,.19f*r},{.26f*r,.26f*r,.21f*r},{0xe7b267,1,Satin},{},12,7);
}
inline void part(Mesh& m,const Sprig& f){
    if(f.flower)bloom(m,f);else blade(m,f);
}
// This same little brass handle is suspended on the door and unfolded on
// the desktop. Light and the small enamel sprout reveal even modest tilt.
inline void ring(Mesh& m,V center,V across,V down,float roll,float opacity=1){
    V normal=unit(cross(across,down));
    constexpr int slices=48,around=10;
    for(int i=0;i<=slices;++i){
        float a=tau*i/slices;
        V dir=across*std::cos(a)+down*std::sin(a);
        for(int j=0;j<=around;++j){
            float b=tau*j/around;
            V n=dir*std::cos(b)+normal*std::sin(b);
            auto k=m.add(center+dir*VinePull::radius+n*1.86f,n,
                         {j<5?0xf6d394u:0xb37b48u,opacity,Satin});
            if(i&&j)m.quad(k-around-2,k-around-1,k,k-1);
        }
    }
    V radial=across*std::cos(roll)+down*std::sin(roll);
    V tangent=down*std::cos(roll)-across*std::sin(roll);
    V bud=center+radial*VinePull::radius+normal*1.33f;
    for(float d:{-1.f,1.f}){
        auto first=m.vertices.size();
        m.ellipsoid({.45f,d*3.96f,0},{1.69f,3.28f,1.48f},
                  {d<0?0x709964u:0x568674u,opacity,Satin},{0,0,-.42f*d},12,7);
        auto orient=[&](V a){return radial*a.x+tangent*a.y+normal*a.z;};
        for(size_t i=first;i<m.vertices.size();++i){
            auto& v=m.vertices[i];v.p=bud+orient(v.p);v.n=orient(v.n);
        }
    }
    m.ellipsoid(bud,{2.35f,2.35f,2.35f},{0xf4dfb7,opacity,Satin},{},14,8);
}
// Four independent runs around the rounded front rails. The sprigs are
// also the initial positions and orientations of the released geometries.
inline std::vector<Sprig> garland(float age,float growth){
    std::vector<Sprig> result;
    if(growth<=0)return result;
    result.reserve(104);
    constexpr uint32_t colors[]={0x729568,0x91af77,0x527e62,0x8aab76,0x658968};
    constexpr uint32_t flower[]={0xffdfcb,0xf0c3c2,0xf9e6c6,0xe0c5d7};
    for(int s=0;s<4;++s){
        auto at=[&](float d){return rotateZ({d-216,-208,0},s*pi*.5f)+V{216,216,217};};
        for(int j=0;j<20;++j){
            float q=s*20+j,d=27.f+19.05f*j+3*std::sin(q*1.41f);
            if((s&1)&&std::abs(d-216)<14)continue;
            float w=step(growth,.24f*(.5f+.5f*std::sin(.37f*q)),.87f+.1f*std::sin(.37f*q));
            if(w<.01f)continue;
            float rot=-s*pi*.5f,flow=.07f*std::sin(age*1.7f+q);
            float a=rot+((j+s)%3==0?-.98f:1.02f)+flow;
            V p=at(d);p.y+=.47f*std::sin(q);
            result.push_back({p,(10.5f+2.11f*std::cos(q))*w,3.55f*w,a,.26f*std::sin(.8f*q),colors[(s*3+j)%5]});
            if(j%4==1)result.push_back({p,8.3f*w,2.65f*w,rot-1.92f+flow,.07f,colors[(j+s+2)%5]});
            if((j+2*s)%5==1||j==19){
                auto b=at(d-3.1f);b.z+=3;
                result.push_back({b,(5.05f+.86f*std::sin(q))*w,0,rot+.24f*q+flow,0,flower[(j+s)%4],true});
            }
        }
    }
    return result;
}
inline void build(Mesh& m,const VinePull& pull,float h,float travel,bool shed){
    m.clear();
    const float show=pull.turn(),blend=step(travel,0,50);
    std::vector<V> path;
    auto rail=[&](float y){
        V p=stem(y,h,pull.age);
        // At the leading edge the stem sinks into the plait on the frame.
        p.x+=travel+blend*(12-8*h/432-p.x);
        return p;
    };
    int count=int(h/4);
    for(int j=0;j<=count;++j)path.push_back(rail(3+(h-6)*j/count));
    m.tube(path,.92f,{0x597e51},9);
    if(shed&&!pull.growth)return;
    if(show>0){
        float reveal=shed?1-step(travel,.55f,18):1;
        auto basis=pull.plane(show);
        V pivot=rail(h*.5f)+V{0,0,2.4f},center{travel+pull.x,h*.5f,3};
        float a=step(show,0,.67f)*reveal;
        m.rod(pivot,center-basis.right*VinePull::radius,1.4f,{0xc89055,a,Satin},9);
        float turn=.52f*pull.click();
        V down=basis.down*std::cos(turn)+basis.normal*std::sin(turn);
        ring(m,center,basis.right,down,.31f*pull.leanY/VinePull::limit*show+.47f*pull.click(),a);
    }
    int index=0;
    for(auto f:garden(h,pull.age)){
        V pin=rail(f.p.y-(f.flower?0:1.1f));
        f.p.x+=travel;
        float grow=pull.sprout(index++)*step(pull.growth,.24f*f.p.y/h,.74f+.24f*f.p.y/h);
        if(grow<=.003f)continue;
        f.p=pin+(f.p-pin)*grow;
        f.length*=grow;f.width*=grow;
        m.rod(pin,f.p,f.flower?.66f:.51f,{0x719159},7);
        part(m,f);
    }
}
}
