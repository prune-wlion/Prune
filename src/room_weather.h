#pragma once
#include "nest_cube.h"
#include "world_weather.h"
#include <cmath>

// Two outdoor worlds in room units, behind the corresponding physical panes.
// The GPU clips their rays at the true arch / circle, including grazing views.
namespace prune::world::glazing {
using namespace sculpt;
using Dye=std::uint32_t;

inline Dye tint(Dye a,Dye b,float f){
    if(f<=0)return a;
    if(f>=1)return b;
    // Interpolate red and blue together. Each channel has eight spare
    // bits, so the two weighted sums never carry into the next one.
    unsigned k=unsigned(256*f+.5f),j=256-k;
    constexpr unsigned rb=0xff00ff,g=0x00ff00;
    return ((((a&rb)*j+(b&rb)*k+0x800080u)>>8)&rb)|
           ((((a&g)*j+(b&g)*k+0x008000u)>>8)&g);
}
inline float cycle(double v){return float(v-std::floor(v));}
inline float sway(double v){return std::sin(float(std::remainder(v,6.283185307179586)));}
// A deterministic grain per air parcel. No per-frame RNG or period reset.
inline float grain(unsigned i){
    i=1664525u*i+1013904223u;
    i^=i>>16;i*=0x7feb352du;i^=i>>15;
    return float(i>>8)/16777216.f;
}

struct Pane {
    bool round;
    float x,y,w,h;
    unsigned section;
    V outside(float dx,float dy,float distance)const{
        return {x+dx,y+dy,(round?1.f:-1.f)*(214.f+distance)};
    }
    // Positive inside. Both arches have a real radius, including the small
    // lower corners. Allow for the chord error of the wooden moulding.
    float inset(float dx,float dy)const{
        float r=round?w:dy<0?74.f:8.f;
        float a=std::abs(dx)-w+r,b=std::abs(dy)-h+r;
        return r-std::sqrt(std::max(a,0.f)*std::max(a,0.f)+std::max(b,0.f)*std::max(b,0.f))
               -std::min(0.f,std::max(a,b))-.25f;
    }
};
constexpr Pane panes[]={{false,238,166.5f,76,103.5f,8},{true,216,151,78,78,9}};
inline void bloom(Mesh&,const Pane&,float,float,float,float,Dye,float);

struct Light {Dye zenith,horizon;float density;};
inline Light light(const State& s){
    bool night=s.phase==Midnight;
    switch(s.weather){
    case Rain:return night?Light{0x2f365c,0x746b90,.72f}:Light{0x5f7397,0xe2d6c3,.77f};
    case Snow:return night?Light{0x40456c,0x907f9f,.72f}:Light{0x7c9cc6,0xc3dce5,.76f};
    case Wind:return night?Light{0x393356,0x839478,.67f}:Light{0x7ebeb3,0xffecbf,.46f};
    case Leaves:return night?Light{0x42345e,0xae7771,.67f}:Light{0xba8996,0xffce8b,.49f};
    case Rainbow:return {0x659bb6,0xffefe1,.63f};
    case Fireflies:return {0x32305a,0x427978,.79f};
    case Shooting:return {0x262953,0x986e94,.82f};
    case Moonlight:return {0x35355d,0x8787bd,.8f};
    default:return night?Light{0x30294d,0x736893,.8f}:Light{0x806a9a,0xffc294,.49f};
    }
}
// A broad concave sky above the orbital bodies, not fitted to either rim.
inline void air(Mesh& m,const Pane& pane,const State& s,float power){
    auto sky=light(s);
    const bool night=s.phase==Midnight;
    const float wet=s.weather==Rain?power:s.weather==world::Snow?.86f*power:0;
    const Dye horizon=tint(night?0xcc7e91:0xffbc99,sky.horizon,wet);
    const Dye beam=tint(night?0x9499e9:0xffe5bb,night?0x777eb0:0xa8d7de,wet);
    float drift=.14f*sway(s.time*.21)+(pane.round?.21f:-.11f);
    for(int j=-13;j<=13;++j){
        float y=j*24.f,u=y/112.f;
        for(int i=-14;i<=14;++i){
            float x=22.f*i;
            float range=std::sqrt(x*x+y*y);
            float distance=236-108*step(range,0,420);
            float curve=.21f*std::sin(3*u+drift)-.26f*x/pane.w;
            float ray=step(std::abs(u+curve+drift),.58f,.02f);
            float edge=step(range,24,169);
            auto c=tint(night?0x211943:0x533976,sky.zenith,.77f*power);
            c=tint(c,horizon,step(u+curve,-.49f,.63f)*.78f);
            c=tint(c,beam,.39f*ray);
            c=tint(c,night?0x241739:0x614379,edge*.52f);
            c=tint(c,s.weather==Rain?0x748ba4:0x9cbad5,.45f*wet);
            float a=(night?.68f:.596f)+power*std::min(.12f,.17f*sky.density);
            auto v=m.add(pane.outside(x,y,distance),unit({-x,-y,pane.round?-340.f:340.f}),{c,a,Contact});
            if(i>-14&&j>-13)m.quad(v-30,v-29,v,v-1);
        }
    }
}
// Local +Z points back into the room. All three axes use the same units.
struct Orrery {
    Mesh& m;
    const Pane& p;
    const State& s;
    float power;
    float strength(Weather w)const{return s.weather==w?power:0.f;}
    V point(V q)const{return p.outside(q.x,q.y,-q.z);}
    unsigned vertex(V q,V n,Dye c,float a=1){
        return m.add(point(q),{n.x,n.y,p.round?-n.z:n.z},{c,a,Contact});
    }
    void body(V o,float r,bool plum,bool seed=false){
        int rows=seed?5:r<13?14:18,n=seed?8:r<13?24:30;
        Dye lit=seed?0xffeb9e:plum?0xd59bc2:0xffccb0;
        Dye mid=seed?0xf0b260:plum?0x965a98:0xef8c8d;
        Dye deep=seed?0xc48c69:plum?0x522f69:0xb85875;
        V sun=unit({p.round?.7f:-.7f,-1,.64f});
        const float phase=cycle(s.time*.031)*tau;
        const float snow=strength(world::Snow),glaze=strength(Rain);
        const float moon=plum?strength(Moonlight):0;
        const float flash=strength(Shooting)*weatherCue(s).strength;
        const V spec=unit({sun.x,-.96f,1.21f});
        struct Meridian {float x,z,ripple,frost;};
        Meridian rowsByAngle[31];
        for(int i=0;i<=n;++i){
            float t=tau*i/n;
            rowsByAngle[i]={std::cos(t),std::sin(t),plum||seed?0.f:std::cos(t*6+phase),
                            snow>0?.15f*std::cos(t*5+phase):0.f};
        }
        for(int j=0;j<=rows;++j){
            float a=pi*j/rows,k=std::sin(a),v=-std::cos(a);
            for(int i=0;i<=n;++i){
                auto d=rowsByAngle[i];
                V ray={k*d.x,v,k*d.z};
                float wave=d.ripple*step(v,-.25f,.6f);
                V q=ray;
                if(!seed){
                    q.y*=plum?1.065f:.86f;
                    if(plum){q.x*=1+.11f*v;q.z*=1+.11f*v;}
                    else {
                        // Radial ripples keep adjacent rings ordered. A Y
                        // displacement here folds the latitude at the poles.
                        float skirt=.26f*step(v,-.19f,.65f)+.138f*wave;
                        q.x*=1+skirt;
                        q.z*=1+skirt;
                    }
                }
                float l=dot(ray,sun);
                Dye c=tint(tint(deep,mid,step(l,-.54f,.42f)),lit,step(l,.18f,1));
                if(!seed){
                    float tide=plum?ray.y+.24f*ray.x+.12f*std::cos(6*ray.x+phase):
                                      ray.y-.15f*d.ripple-.19f;
                    float belt=step(tide,.06f,.18f);
                    c=tint(c,plum?0x573678:0xb84a75,.34f*belt);
                    c=tint(c,plum?0xffb6a3:0xffdaa1,.57f*step(std::abs(tide-.04f),.106f,0));
                    float glow=step(dot(ray,spec),.82f,1);
                    c=tint(c,0xffefc6,.38f*glow);
                    if(s.phase==Midnight)c=tint(c,0x442956,.19f*step(l,.3f,-.83f));
                    float cap=step(ray.y+d.frost,-.48f,-.67f)*snow;
                    q=q*(1+.13f*cap);
                    c=tint(c,tint(0xb5ccf3,0xfffcf2,step(l,-.3f,.64f)),cap);
                    c=tint(c,0x93c7df,glaze*(.24f+.34f*glow));
                    float sunlit=step(l,-.48f,.4f);
                    c=tint(c,tint(0x9f87c1,0xffefbf,sunlit),moon*.95f);
                    c=tint(c,0xffebb2,.22f*flash*sunlit);
                }
                c=tint(c,0xffdbb0,.36f*step(1-std::abs(ray.z),.48f,1));
                auto b=vertex(o+q*r,ray,c,1);
                if(i&&j)m.quad(b-n-2,b-n-1,b,b-1);
            }
        }
    }
    // Every sprig grows along the radial normal of the little foreground
    // moon. The arched stem and each petal occupy their own solid volume.
    void shoot(V root,V axis,V across,float len,float phase,bool coral){
        V depth=unit(cross(axis,across));
        float bend=.18f*sway(.93*s.time+phase)+.17f*strength(Wind);
        auto stem=[&](float t){
            return root+len*(axis*t+across*((.22f+bend)*t*t+.13f*std::sin(3.6f*t))+
                           depth*(.13f*t*std::sin(phase)));
        };
        std::vector<V> path;
        for(int i=0;i<=6;++i)path.push_back(point(stem(i/6.f)));
        m.tube(path,len*.058f,{coral?0xbd586du:0x638968u,1,Matte},6);
        for(int i=0;i<4;++i){
            float t=.34f+i*.19f;
            float d=i%2?1.f:-1.f;
            V v=unit(axis*.71f+across*(d+.28f*bend)+depth*(.33f*std::cos(i+phase)));
            petal(stem(t),v,unit(cross(depth,v)),len*(.50f-.047f*i),coral);
        }
        if(coral)body(stem(1),len*.18f,false,true);
    }
    void petal(V root,V axis,V wide,float len,bool coral){
        auto n=unit(cross(axis,wide));
        Dye shade=coral?0xbb4a76:0x35786a,glaze=coral?0xffae8e:0xc4e499;
        float season=strength(Leaves);
        for(int i=0;i<=7;++i){
            float u=.5f-.5f*std::cos(pi*i/7),b=std::sin(pi*u);
            float width=coral?std::sqrt(std::max(0.f,b))*(.25f+.14f*u):b*.28f;
            for(int j=0;j<=8;++j){
                float x=std::cos(tau*j/8),z=std::sin(tau*j/8);
                V q=root+len*(axis*u+wide*(width*x)+n*(.141f*b*z+.12f*u*u));
                auto normal=unit(axis*(u-.5f)+wide*(x*.64f)+n*z);
                float l=step(dot(normal,{-.24f,-.79f,.53f}),-.89f,1.f);
                auto tint1=tint(tint(shade,glaze,.26f*u+.72f*l),0xf28d4f,.86f*season);
                auto k=vertex(q,normal,tint(tint1,0xdcefff,strength(world::Snow)*l*.77f));
                if(i&&j)m.quad(k-10,k-9,k,k-1);
            }
        }
    }
    void beacon(V root,V up,V tangent){
        V z=unit(cross(up,tangent));
        float k=.12f*sway(.94*s.time);
        float light=.5f+.5f*sway(1.42*s.time);
        auto map=[&](float u,float h,float v){return root+up*h+tangent*u+z*v;};
        auto profile=[&](float h,float rad,float end,float r2,Dye a,Dye b){
            for(int i=0;i<2;++i)for(int j=0;j<=16;++j){
                float x=std::cos(j*tau/16),y=std::sin(j*tau/16),r=i?r2:rad;
                V n=unit(tangent*x+z*y+up*((rad-r2)/(end-h)));
                auto c=tint(a,b,step(dot(n,{-.56f,-.72f,.4f}),-.84f,.74f));
                auto t=vertex(map(x*r,i?end:h,y*r),n,c);
                if(i&&j)m.quad(t-18,t-17,t,t-1);
            }
        };
        profile(-1.4f,5.7f,2,5.2f,0x75475b,0xe3ad85);
        profile(2,4.5f,12,2.8f,0x944766,0xffae91);
        profile(11,4.5f,12.5f,4.9f,0x78475f,0xffde89);
        for(int i=0;i<4;++i){
            V offset=tangent*(3.28f*std::cos(i*pi*.5f))+z*(3.28f*std::sin(i*pi*.5f));
            m.rod(point(root+offset+up*12),point(root+offset+up*19),.46f,{0xb56961},6);
        }
        auto lamp=map(0,15.64f,0);
        m.ellipsoid(point(lamp),{2.6f,3+k,2.6f},{0xffeb9b,.99f,Glow},{},10,7);
        bloom(m,p,lamp.x,lamp.y,-lamp.z,9+light*3,0xffad57,
              (.13f+light*.21f)+(s.phase==Midnight?.36f:.17f*strength(Rain)));
        profile(18.5f,5.7f,21.8f,2.4f,tint(0x5c426e,0xa4a4c8,strength(world::Snow)),
                tint(0xd895aa,0xffffff,strength(world::Snow)));
        profile(21.8f,2.4f,22.6f,.3f,0x804565,0xeab084);
        body(map(0,23.1f,0),1.25f,false,true);
        petal(map(0,22.6f,0),unit(up*.5f+tangent),unit(up-tangent*.5f),6,false);
    }
    // Hardware around the orrery. Every point (including the hidden rear
    // hoops) shares a real pivot. The crescent is not attached to a camera.
    void hoop(V o,V u,V v,float r,float width,Dye c,int segments=24){
        std::vector<V> arc;
        arc.reserve(segments+1);
        for(int i=0;i<=segments;++i){
            float t=tau*i/segments;
            arc.push_back(point(o+r*(u*std::cos(t)+v*std::sin(t))));
        }
        m.tube(arc,width,{c,1,Matte},6);
    }
    void globe(V o,float r){
        float spin=tau*cycle(.088*s.time)+strength(Wind)*sway(1.93*s.time);
        const V x{1,0,0},y{0,1,0},z{0,0,1};
        hoop(o,x,y,r,.68f,0xffc77b,28);
        auto u=rotateY(x,spin),v=rotateZ(y,.37f);
        hoop(o,u,y,r*.81f,.54f,0xf09c83,24);
        hoop(o,rotateZ(x,.37f),z,r*.67f,.54f,0xffdd91,18);
        m.ellipsoid(point(o),{.29f*r,.29f*r,.29f*r},{0xffe49e,1,Glow},{},12,7);
        body(o+u*(r*.81f),1.54f,false,true);
        V seed=o+v*r;
        m.rod(point(o-v*r),point(seed),.47f,{0xffba73},6);
        body(o-v*r,1.16f,false,true);
    }
    void scope(V q,V up,V tangent){
        // A tilted seed cup holds a rotating sky dial on the garden side.
        m.ellipsoid(point(q+up*1.6f),{6.6f,2.6f,6.6f},{0xae697f},{},14,7);
        m.rod(point(q),point(q+up*7.8f),1.9f,{0xffbe8c});
        globe(q+up*15,10);
        for(float side:{-1.f,1.f})petal(q+up*2.f,unit(up+tangent*side),unit(up-tangent*side),9,false);
    }
    // A tiny seed launch tacks past a normally occluded part of the sky.
    // Its propeller, brass ribs, lamp and small hanging gondola have their
    // own depth and attachment points, so the opposite side is visible too.
    void launch(){
        float wind=strength(Wind);
        float drift=sway(.16*s.time);
        float heading=p.round?-1.f:1.f;
        float pitch=sway(.78*s.time)*.078f;
        V o{heading*(-101+14*drift),(p.round?14.f:3.f)+5*sway(.64*s.time),-126+14*sway(.21*s.time)};
        V x=rotateY(rotateZ({heading,0,0},pitch),.31f*drift);
        V y=rotateY(rotateZ({0,1,0},pitch),.31f*drift);
        V z=cross(x,y);
        auto at=[&](float a,float b,float c=0){return o+x*a+y*b+z*c;};
        for(int i=0;i<=18;++i){
            float u=-std::cos(pi*i/18),k=std::sin(pi*i/18),r=10.9f*k*(1+.16f*u);
            for(int j=0;j<=18;++j){
                float t=tau*j/18;
                V d=y*std::cos(t)+z*std::sin(t),n=unit(x*(.5f*u)+d*k);
                auto c=tint(p.round?0x50668d:0xb14f72,p.round?0x98ccb2:0xffad81,
                            step(dot(n,{-.26f,-.88f,.45f}),-.77f,.84f));
                c=tint(c,0xffebaa,.34f*step(std::cos(t*6),.38f,.97f));
                auto id=vertex(o+x*(20*u)+d*r,n,c);
                if(i&&j)m.quad(id-20,id-19,id,id-1);
            }
        }
        for(float d:{-1.f,1.f}){
            hoop(at(10*d,0),y,z,9.58f*(1+.08f*d),.57f,0xffce79,16);
            for(float side:{-1.f,1.f})
                m.rod(point(at(10*d,7,4*side)),point(at(6*d,15,2*side)),.49f,{0x955066},6);
            petal(at(-14,0),unit(-x+y*d),unit(x+y*d),12,p.round);
        }
        petal(at(2,-9),unit(x-y),unit(x+y),9,false);
        m.ellipsoid(point(at(0,15.7f)),{9.1f,3.94f,5.f},{0x925269},{0,0,pitch},14,7);
        for(int i=-1;i<2;++i)for(float d:{-1.f,1.f}){
            auto window=at(i*4.6f,15,d*(4.7f-.7f*std::abs(i)));
            m.ellipsoid(point(window),{1.33f,1.33f,1.32f},{0xffe89b,.94f,Glow},{},8,4);
        }
        m.rod(point(at(-17,0)),point(at(-24,0)),.84f,{0x975678},7);
        float spin=tau*cycle(.78*s.time)+.7f*wind*sway(1.7*s.time);
        for(int i=0;i<3;++i){
            float t=spin+tau*i/3;
            petal(at(-24,0),y*std::cos(t)+z*std::sin(t),x,6.5f,false);
        }
        body(at(-24,0),1.71f,false,true);
        body(at(19,0),2.15f,false,true);
    }
    void island(){
        float bob=sway(.54*s.time);
        V o{(p.round?-1.f:1.f)*(98+11*sway(.23*s.time)),64+4*bob,-106+7*bob};
        // The roots curl underneath, with a suspended seed at the last node.
        for(int j=-2;j<=2;++j){
            float a=float(j);
            m.ellipsoid(point(o+V{8*a,2*std::abs(a),2.4f*a*a}),
                        {11,8-std::abs(a),11},{j%2?0xbac7aeu:0xe6bdabu},{},11,6);
        }
        std::vector<V> roots;
        V tip{};
        for(int i=0;i<=22;++i){
            float u=i/22.f,t=8*u+.27f*bob;
            tip=o+V{15*(1-u)*std::cos(t),3+20*u,12*(1-u)*std::sin(t)};
            roots.push_back(point(tip));
        }
        m.tube(roots,.79f,{0x7c986a},6);
        body(tip,2.6f,false,true);
        for(float side:{-1.f,1.f})shoot(o+V{14*side,-1,0},unit({.19f*side,-1,0}),
                                      unit({1,.19f*side,0}),11+3*side,side,!p.round);
        if(p.round)beacon(o+V{0,-6,0},{0,-1,0},{1,0,0});
        else scope(o+V{0,-6,0},{0,-1,0},{1,0,0});
    }
    void limb(){
        const bool night=s.phase==Midnight;
        float r=p.round?45:51;
        V center={p.round?15.f:20.f,p.h*.64f+r,-r-14};
        // A complete little globe. Rotating the camera reveals the far
        // hemisphere and each plant's attachment to the ridged soil.
        constexpr int rows=24,n=46;
        for(int i=0;i<=rows;++i){
            float a=pi*i/rows,f=std::sin(a),v=-std::cos(a);
            for(int j=0;j<=n;++j){
                float lon=tau*j/n;
                V ray={f*std::cos(lon),v,f*std::sin(lon)};
                float land=a+.048f*f*std::sin(7*lon)+.05f*std::sin(3*lon);
                float band=step(land,.46f,.55f);
                auto top=tint(night?0x8b72ba:0xf3b497,0x85bcca,strength(Rain)*.75f);
                auto dirt=tint(night?0x392b66:0x7a4676,0xb1d1f1,strength(world::Snow)*.68f);
                auto c=tint(top,dirt,step(land,.06f,.83f));
                c=tint(c,0xf9c988,.73f*step(std::abs(land-.48f),.086f,0));
                c=tint(c,0x453460,.35f*step(ray.x,-.48f,.89f));
                c=tint(c,0xe6f3fd,(1-band)*strength(world::Snow));
                auto k=vertex(center+ray*(r+.84f*band),ray,c);
                if(i&&j)m.quad(k-n-2,k-n-1,k,k-1);
            }
        }
        for(int i=0;i<7;++i){
            float t=.51f+tau*i/7;
            float angle=(i==1?.18f:.44f)+.03f*std::cos(t*7);
            V up={std::sin(angle)*std::cos(t),-std::cos(angle),std::sin(angle)*std::sin(t)};
            V tangent=unit(cross({0,0,-1},up));
            auto root=center+up*(r-.17f);
            if(i==1){
                if(p.round)scope(root,up,tangent);else beacon(root,up,tangent);
            }
            else shoot(root,up,tangent,i%2?9:14,i*1.3f,i%2==0);
        }
    }
    void glimmers(){
        for(int i=0;i<88;++i){
            unsigned k=i+(p.round?307:257);
            float x=(grain(k)-.5f)*346;
            float y=(grain(k+120)-.5f)*253;
            auto o=p.outside(x,y,122+grain(k+146)*43);
            float pulse=.72f+.24f*sway(.7*s.time+3.25*k);
            float size=.55f+grain(k+89)*.84f;
            if(i%6==0){
                for(int j=0;j<2;++j)m.ellipsoid(o,{.53f,2.5f*size,.58f},
                    {0xffefb9,pulse,Contact},{0,0,1.57f*j},6,3);
            }else m.ellipsoid(o,{size,size,size},{0xffedcd,.69f*pulse,Contact},{},5,3);
        }
    }
    void sprout(V o,float r){
        float bend=(.063f+.26f*strength(Wind))*sway(2*s.time);
        V root=o+V{0,-r*.93f,0},fork=root+V{bend*r,-r*.19f,0};
        m.rod(point(root),point(fork),.69f,{0x6f5b48},8);
        for(float d:{-1.f,1.f}){
            auto axis=unit(V{d+bend,-.73f,.34f*d});
            auto wide=unit(cross(axis,{0,0,1}));
            petal(fork,axis,wide,r*(d<0?.66f:.91f),false);
        }
    }
    void planet(V o,float r,bool plum,bool primary){
        const float turn=(plum?-.41f:.29f)+sway(s.time*.56)*(.08f+.21f*strength(Wind));
        float phase=cycle(s.time*.14)*tau;
        const float wind=strength(Wind),rain=strength(Rain);
        auto orbit=[&](float t,float radius){
            V q=rotateX({radius*std::cos(t),radius*std::sin(t),0},1.22f);
            q.y+=wind*.26f*std::sin(3*t-phase);
            return o+rotateZ(q,turn)*r;
        };
        auto band=[&](float start){
            constexpr Dye colors[]={0xf38898,0xffbd6c,0xffef9d,0x86d6a9,0x77c4e2,0xb998d8};
            for(int i=0;i<=36;++i){
                float t=start+pi*i/36;
                float crest=.5f+.5f*std::cos(t*3-phase);
                float fade=step(std::abs(std::sin(t)),0,.44f);
                for(int j=0;j<6;++j){
                    float u=j/5.f;
                    float span=.24f+.22f*strength(Rainbow)+wind*(.21f*crest*fade-.19f*(1-fade));
                    V q=orbit(t,1.59f+(u-.5f)*span);
                    q.y+=(u-.5f)*wind*5*crest*fade;
                    auto c=tint(j==2?0xffdf99:plum?0xf5bca1:0xfdb6c2,colors[j],strength(Rainbow));
                    c=tint(c,0xc4e7fe,.83f*rain);
                    c=tint(c,0xafedd8,wind*.91f);
                    c=tint(c,0xfff9db,.91f*strength(world::Snow));
                    auto k=vertex(q,{0,-.83f,.56f},c,(j==0||j==5)?.43f:.91f);
                    if(i&&j)m.quad(k-7,k-6,k,k-1);
                }
            }
        };
        if(plum&&s.weather==Moonlight)bloom(m,p,o.x,o.y,-o.z,r*2.35f,0xffcc86,power*(.43f+.33f*weatherCue(s).strength));
        if(primary&&rain>0){
            // Drops gather at the lower limb, break away, then accelerate.
            for(int i=0;i<4;++i){
                float u=cycle(s.time*.66+.26*i),dx=(i-1.5f)*r*.32f;
                float dy=.92f*r+(p.round?19:38)*u*u;
                float x=o.x+dx-4*u,y=o.y+dy;
                float f=gate(u,0,.16f,.63f,1)*rain*step(p.inset(x,y),3,8);
                m.ellipsoid(point({x,y,o.z+3*u}),{1.46f,1.76f+u,1.46f},{0xbfe8ff,f,Contact},{0,0,.12f},9,5);
            }
        }
        if(primary)band(pi);
        body(o,r,plum);
        if(plum)sprout(o,r);
        if(primary){
            band(0);
            float spin=cycle(s.time*.067+(plum?.29f:.15f))*tau+.52f*wind*std::sin(phase);
            for(int i=0;i<3;++i){
                auto q=orbit(spin+i*tau/3,1.62f);
                if(s.weather==Fireflies)bloom(m,p,q.x,q.y,-q.z,9,0xffda63,power*.61f);
                if(!i){
                    // An orbiting seed in a tiny tilted brass cage.
                    float a=tau*cycle(s.time*.24);
                    hoop(q,rotateX({0,1,0},a),{1,0,0},r*.23f,.45f,0xffc975,14);
                    for(float d:{-1.f,1.f})petal(q+V{1.3f*d,0,0},unit({d,-.81f,0}),unit({.81f,d,0}),r*.29f,true);
                }
                body(q,r*(i?.075f:.153f),false,true);
            }
        }
    }
    void render(){
        float bob=sway(s.time*.69);
        glimmers();
        launch();
        island();
        if(p.round){
            planet({16+1.6f*bob,-32,-112},12,true,false);
            planet({-27,27+2*bob,-65},17,false,true);
        }else{
            planet({-31,22-2.4f*bob,-120},13,false,false);
            planet({29+1.6f*bob,-32+1.1f*bob,-78},19,true,true);
        }
        limb();
    }
};
inline void bead(Mesh& m,const Pane& p,float x,float y,float r,float a){
    a*=step(p.inset(x,y),1.5f*r,2.8f*r);
    if(a<.003f)return;
    m.ellipsoid(p.outside(x,y,3.3f),{r,1.36f*r,.66f*r},{0x486381,.69f*a,Contact},{},10,5);
    m.ellipsoid(p.outside(x,y+.24f*r,3.3f-.36f*r),{.85f*r,.90f*r,.42f*r},{0xc9e5ea,.78f*a,Contact},{},8,4);
    m.ellipsoid(p.outside(x-.27f*r,y-.47f*r,3.3f-.66f*r),{.34f*r,.39f*r,.15f*r},{0xfffbef,.96f*a,Contact},{},7,4);
}
inline void foldedLeaf(Mesh& m,const Pane& p,float x,float y,float scale,float angle,float fold,float a,Dye dye){
    if(a<.002f)return;
    auto base=m.vertices.size();
    for(int i=-5;i<=5;++i){
        float u=i/5.f,t=1-u*u;
        for(int j=-1;j<=1;++j){
            V d=rotateZ({u*scale,scale*t*(.16f+j*.46f*fold),0},angle);
            float z=28+2*scale+scale*(.18f*t*std::abs(j)-.46f*u);
            auto v=m.add(p.outside(x+d.x,y+d.y,z),unit({-.22f*u,.18f*j,p.round?-1.f:1.f}),
                {tint(dye,j<0?0xffdb82:0x743448,j<0?.51f:.21f),a,Contact});
            if(j>-1&&v>=base+3)m.quad(v-4,v-3,v,v-1);
        }
    }
}
inline void gust(Mesh& m,const Pane& p,const State& s,float power){
    bool wind=s.weather==Wind;
    for(int i=0;i<(wind?8:13);++i){
        unsigned k=i+(p.round?97:1);
        float u=cycle(s.time*(wind?.178:.111)*(.7f+.55f*grain(k))+grain(k+100));
        float spin=sway(1.95*s.time+k);
        float x=(wind?194:119)*(.5f-u)+(wind?0:106)*(grain(k+272)-.5f)+15*spin;
        float y=wind?(grain(k+72)-.5f)*p.h*1.7f-13*spin:(2*u-1)*(p.h+15)+7*spin;
        float r=3.3f+3.5f*grain(k+70);
        float a=.89f*power*step(std::abs(x),134,100)*gate(u,0,.09f,.91f,1);
        auto c=wind?tint(0x2e756e,0x6c9b48,grain(k+23)):tint(0xa4342a,0xe28927,grain(k+6));
        foldedLeaf(m,p,x,y,r,1.5f*spin,.63f+.34f*sway(3.1*s.time+k),a,c);
    }
    auto q=weatherCue(s);
    float x=q.u*p.w,y=q.v*p.h;
    foldedLeaf(m,p,x,y,9,.6f+sway(2.64*s.time),.78f+.2f*sway(3.92*s.time),
               power*q.strength*step(p.inset(x,y),10,16),wind?0x4d9c79:0xe56e37);
}
inline void crystal(Mesh& m,const Pane& p,float x,float y,float r,float spin,float a){
    if(a<.002f)return;
    for(int i=0;i<6;++i){
        V d=rotateZ({r,0,0},spin+pi*i/3);
        auto o=p.outside(x,y,18);
        m.ellipsoid(o+.48f*d,{r*.59f,r*.147f,.16f},{0xfffdf7,a,Contact},{0,0,spin+pi*i/3},7,4);
        if(r>4.5f)for(int j:{-1,1}){
            auto branch=rotateZ(d,.79f*j);
            m.ellipsoid(o+.54f*d+.17f*branch,{.245f*r,r*.09f,.12f},{0xfffdf7,a,Contact},{0,0,spin+pi*i/3+.79f*j},6,3);
        }
    }
}
inline void drift(Mesh& m,const Pane& p,float power){
    float r=p.round?p.w:8.f;
    for(int i=-34;i<=34;++i){
        float u=i/34.f,x=u*p.w*.89f;
        float e=std::max(0.f,std::abs(x)-p.w+r);
        float y=p.h-r+std::sqrt((r-.42f)*(r-.42f)-e*e);
        float wave=.5f+.5f*std::cos(8*u+(p.round?2.2f:0.f));
        float h=(4+6*wave+1.8f*std::sin(19*u))*(1-u*u)*power;
        for(int j=0;j<=3;++j){
            float t=j/3.f,z=5.9f-1.93f*std::sin(t*pi);
            Dye c=tint(0xfffbef,0xc0d4e9,t*t);
            auto k=m.add(p.outside(x,y-h*(1-t),z),{0,0,p.round?-1.f:1.f},{c,power*.95f,Contact});
            if(i>-34&&j)m.quad(k-5,k-4,k,k-1);
        }
    }
}
inline void flurry(Mesh& m,const Pane& pane,const State& s,float power){
    bool rain=s.weather==Rain;
    int count=rain?97:68;
    for(int i=0;i<count;++i){
        unsigned k=i+(pane.round?137:1);
        float seed=grain(k+701);
        float scale=.34f+.66f*grain(k+90);
        float depth=16.f+107.f*(1-step(scale,.34f,1));
        double rate=(rain?.99:.161)*(.58+.59*scale);
        float v=cycle(s.time*rate+grain(k+11));
        float gust=.22f+.054f*sway(s.time*.69);
        float y=(2*v-1)*(pane.h+9);
        float x=(seed-.5f)*249-y*gust+5*sway(s.time*.56+grain(k+4));
        if(!rain)x+=12*sway(1.58*s.time+k)+5*sway(.66*s.time+seed*5);
        float a=power*gate(v,0,.06f,.94f,1)*step(std::abs(x),149,109);
        if(a<.001f)continue;
        V o=pane.outside(x,y,depth);
        if(rain){
            m.ellipsoid(o,{1.04f*scale,5.9f*scale,.93f*scale},{0xf2faff,a*(.19f+.69f*scale),Contact},{0,0,gust},8,4);
        }else if(i%7==0){
            crystal(m,pane,x,y,4.5f*scale,.45f*sway(s.time+k),a*step(pane.inset(x,y),5,12));
        }else{
            m.ellipsoid(o,{2.48f*scale,2.42f*scale,2.46f*scale},{0xfff9f2,a*(.33f+.66f*scale),Contact},{},8,4);
        }
    }
    auto q=weatherCue(s);
    float x=q.u*pane.w,y=q.v*pane.h;
    if(rain){
        for(int i=0;i<11;++i){
            unsigned k=i+(pane.round?137:1);
            float u=cycle(.17*s.time+grain(k+111));
            float dy=19*step(u,.6f,.95f);
            bead(m,pane,136*(grain(k)-.5f),pane.h*1.5f*(grain(k+10)-.5f)+dy,.81f+1.16f*u,
                 power*gate(u,0,.16f,.72f,1));
        }
        bead(m,pane,x,y,2.68f,power*q.strength);
    }else{
        crystal(m,pane,x,y,6.5f,.7f*sway(s.time),power*q.strength*step(pane.inset(x,y),8,13));
        drift(m,pane,power);
    }
}
// The dome of scattered light shares its source's world-space centre.
// This keeps the halo attached during a yaw or an elevated view.
inline void bloom(Mesh& m,const Pane& p,float x,float y,float z,float r,Dye tint,float a){
    if(a<.003f||r<.2f)return;
    constexpr int n=14;
    for(int j=0;j<=4;++j){
        float t=1-j*.25f,d=z+.29f*r*t*t;
        for(int i=0;i<n;++i){
            float angle=tau*i/n;
            auto v=m.add(p.outside(x+r*t*std::cos(angle),y+r*t*std::sin(angle),d),{0,0,p.round?-1.f:1.f},
                         {tint,a*(1-t)*(1-t),Contact});
            auto k=i+1==n?v+1-n:v+1;
            if(j)m.quad(v-n,k-n,k,v);
        }
    }
}
inline void meteor(Mesh& m,const Pane& p,const State& s,float a,WeatherCue aim){
    if(a<.001f)return;
    auto x=aim.u*p.w,y=aim.v*p.h;
    V prev{};
    auto distance=[](float u){return 26.f+11.f*u;};
    for(int j=0;j<=17;++j){
        auto tail=paneCue(s,p.round,(p.round?.021:.033)*j);
        float f=1-j/17.f,r=1.78f*f*f+.09f;
        V o=p.outside(tail.u*p.w,tail.v*p.h,distance(tail.u));
        V axis=j?unit(o-prev):unit({1,-.89f,0});
        if(length(axis)<.1f)axis={1,0,0};
        V tall={-axis.y,axis.x,0};
        for(int i=-1;i<=1;++i){
            auto k=m.add(o+tall*(r*i)+V{0,0,(p.round?-.21f:.21f)*(1-std::abs(i))},
                 {0,0,p.round?-1.f:1.f},{i?0xffba89u:0xfff6dau,a*f*(i?.27f:1.f),Contact});
            if(j&&i>-1)m.quad(k-4,k-3,k,k-1);
        }
        prev=o;
    }
    bloom(m,p,x,y,distance(aim.u),13,0xffc697,a*.86f);
    m.ellipsoid(p.outside(x,y,distance(aim.u)),{2.67f,2.67f,2.67f},{0xfffbd7,a,Glow},{},12,6);
}
inline void firefly(Mesh& m,const Pane& p,float x,float y,float r,float a){
    if(a<.002f)return;
    float z=26+12*std::sin(x*.032f+y*.045f);
    bloom(m,p,x,y,z,5.6f*r,0xffd56b,.78f*a);
    m.ellipsoid(p.outside(x,y,z),{r,r,r},{0xfff1a1,a,Glow},{},9,5);
}
inline void evening(Mesh& m,const Pane& p,const State& s,float power){
    bool fire=s.weather==Fireflies;
    for(int i=0;i<(fire?12:35);++i){
        unsigned k=i+(p.round?59:1);
        float x=(grain(k+819)-.5f)*148;
        float y=(grain(k+54)-.5f)*p.h*1.9f;
        float f=.5f+.5f*sway(s.time*(.74+.054*i)+k*23.5);
        if(fire){
            x+=10*sway(.72*s.time+k)+5*sway(1.47*s.time+k);
            y=.62f*y+p.h*.13f+8*sway(s.time+.63*k);
        }
        float a=power*step(p.inset(x,y),4,12)*(.18f+.81f*f);
        if(a<.001f)continue;
        if(fire)firefly(m,p,x,y,.94f+f,a);
        else if(y<p.h*.37f){
            float r=.45f+.88f*grain(k+6);
            if(r>1.11f){
                bloom(m,p,x,y,148,6.f,0xffdb94,a*.58f);
                for(int j=0;j<2;++j)m.ellipsoid(p.outside(x,y,148),{r*.56f,r*2.14f,r*.55f},
                    {0xfff0c5,a,Contact},{0,0,j*pi*.5f},8,3);
            }else m.ellipsoid(p.outside(x,y,148),{r,r,r},{0xffedd5u,a,Glow},{},8,4);
        }
    }
    auto aim=paneCue(s,p.round);
    float x=aim.u*p.w,y=aim.v*p.h;
    float a=power*aim.strength;
    if(s.weather==Shooting)meteor(m,p,s,a,aim);
    else if(fire)firefly(m,p,x,y,2.57f,a);
}
inline void spectrum(Mesh& m,const Pane& p,const State& s,float power){
    constexpr Dye bands[]={0xefaf94,0xfc9481,0xffc46f,0xffed96,0x8ad9b3,0x7acade,0xbda9d3,0xe6c6e1};
    auto q=weatherCue(s);
    for(int i=0;i<=50;++i){
        float u=pi*i/50,dx=std::cos(u),dy=std::sin(u);
        for(int j=0;j<8;++j){
            float t=j/7.f,x=(1.12f*p.w-19*t)*dx,y=.60f*p.h-(1.14f*p.h-19*t)*dy;
            float a=power*(.49f+.34f*dy)*step(dy,0,.45f);
            float range=128+11*dy-4.8f*std::sin(t*pi);
            auto k=m.add(p.outside(x,y,range),{0,0,p.round?-1.f:1.f},{bands[j],(j==0||j==7)?0:a,Contact});
            if(i&&j)m.quad(k-9,k-8,k,k-1);
        }
    }
    bloom(m,p,q.u*p.w,q.v*p.h,132,23,0xfff8dd,power*.59f*q.strength);
}
inline void render(Mesh& m,const State& s){
    float power=std::clamp(s.weatherPower,0.f,1.f);
    if(s.weather==Clear)power=0;
    for(auto& p:panes){
        auto start=m.vertices.size();
        air(m,p,s,power);
        if(s.weather==Rainbow&&power>.001f)spectrum(m,p,s,power);
        Orrery{m,p,s,power}.render();
        if(power>.001f)switch(s.weather){
        case Rain:case world::Snow:case Wind:case Leaves:
            if(s.weather==Rain||s.weather==world::Snow)flurry(m,p,s,power);
            else gust(m,p,s,power);
            break;
        case Shooting:case Fireflies:case Moonlight:evening(m,p,s,power);break;
        default:break;
        }
        // props.hlsl shades Contact above .97 with the indoor shadow map.
        // Treat the whole transmitted scene as optical glass. Leaving a
        // margin also avoids threshold noise from MSAA interpolation.
        for(size_t j=start;j<m.vertices.size();++j){
            auto& mat=m.vertices[j].mat;
            if(mat.finish==Contact)mat.alpha=std::min(mat.alpha,.955f);
            mat.rgb=(mat.rgb&0xffffffu)|(p.section<<24);
        }
    }
}
} // namespace prune::world::glazing
