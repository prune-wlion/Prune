#pragma once
#include "world_types.h"
#include "sculpt.h"

// Architectural colours are baked on geometry when the shell changes.
// The contact finish receives real shadows without the grey cast on the
// side facing away from the key. Nothing here depends on the orbit lens.
namespace prune::world::finish {
using namespace sculpt;
using Dye=uint32_t;
struct Wash { Dye cream, painted, flax, border; };
inline Wash palette(const State& s){
    constexpr Wash theme[]={
        {0xffe7be,0x85a491,0xf4cb92,0x528173},
        {0xffded4,0xac92aa,0xeeaf91,0x775879},
        {0xffedcd,0x76a7a6,0xe9bc83,0x426e73}
    };
    return theme[std::clamp(s.prefs.theme,0,2)];
}
inline Dye mix(Dye a,Dye b,float t){
    t=std::clamp(t,0.f,1.f);
    Dye result=0;
    for(int k:{0,8,16})result|=Dye(float((a>>k)&255)*(1-t)+float((b>>k)&255)*t+.5f)<<k;
    return result;
}
inline Dye hour(Phase phase,Dye pigment){
    if(phase==Midnight)return mix(pigment,0x34294e,.55f);
    if(phase==Dusk)return mix(pigment,0xc8645c,.22f);
    if(phase==Dawn)return mix(pigment,0xffb07f,.11f);
    return pigment;
}
inline float fall(float a){return std::exp(-a*a);}
inline Dye plaster(const State& s,float z,float y,bool door){
    auto w=palette(s);
    const bool night=s.phase==Midnight;
    float rim=std::min({y-11,204-std::abs(z),293-y});
    float window=fall((z+170)/117)*fall((y-148)/113)+.64f*fall((z-176)/97)*fall((y-145)/104);
    float shade=door?fall((z+80)/55)*fall((y-147)/56)
                    :fall((std::hypot(y-118,z-35)-56)/13);
    float lamp=door?fall((z-36)/60)*fall((y-223)/59):0;
    auto c=hour(s.phase,mix(w.cream,w.painted,.13f+.23f*step(y,20,245)));
    c=mix(c,night?0x585985:0xfff3cc,.46f*window);
    c=mix(c,0x763c40,.22f*step(rim,40,0)+.15f*shade);
    return mix(c,0xffcc75,(night?.86f:.48f)*lamp);
}
// Fine brush variation coming through a chalk paint finish. The small
// rounded lips occur at the joins rather than shadowing the entire board.
inline Dye panel(const State& s,float u,float v,int board){
    auto w=palette(s);
    const float edge=std::min(u,1-u);
    const float sheen=.08f+.037f*std::cos(2.45f*board)+.034f*std::sin(6*u+.9f*v+board);
    Dye c=mix(w.painted,w.cream,sheen+.22f*step(u,.12f,.01f));
    return hour(s.phase,mix(c,w.border,.41f*step(edge,.11f,0)+.48f*step(v,.19f,0)+.44f*step(v,.75f,1)));
}
inline void side(sculpt::Mesh& m,const State& s,bool right,bool door){
    float dir=right?-1.f:1.f,x=right?416.75f:15.25f;
    V n={dir,0,0};
    for(int row=0;row<=28;++row){
        float y=14+(door?251:278)*row/28.f;
        for(int j=0;j<=40;++j){
            float z=-203+406*j/40.f;
            auto k=m.add({x,y,z},n,{plaster(s,z,y,door),1,Contact});
            if(j&&row)m.quad(k-42,k-41,k,k-1);
        }
    }
    if(door)for(auto range:{std::pair<float,float>{-203,-21},{93,203}}){
        for(int row=0;row<=3;++row){
            float y=265+row*9.f;
            for(int j=0;j<=18;++j){
                float z=range.first+(range.second-range.first)*j/18;
                auto k=m.add({x,y,z},n,{plaster(s,z,y,true),1,Contact});
                if(j&&row)m.quad(k-20,k-19,k,k-1);
            }
        }
    }
}
inline void wainscot(sculpt::Mesh& m,const State& s,V origin,V along,V inward,float span,int count){
    constexpr float curve[]={0,.035f,.14f,.57f,.92f,.97f,1};
    for(int i=0;i<count;++i)for(int row=0;row<=7;++row)for(int col=0;col<7;++col){
        float u=curve[col],v=row/7.f;
        float relief=1.08f*step(std::min(u,1-u),0,.08f);
        auto at=origin+along*((i+u)*span/count)+inward*relief+V{0,120*v,0};
        auto k=m.add(at,inward,{panel(s,u,v,i),1,Contact});
        if(row&&col)m.quad(k-8,k-7,k,k-1);
    }
}
inline void plank(sculpt::Mesh& m,const State& s,float lo,float hi,float z,int row,Dye wood){
    // A thin contact shadow at the walls, skylight under the windows and
    // a little amber return from the loft. Each board has its own grain.
    constexpr float cross[]={-21.5f,-20.6f,-17.f,-11.f,-3.f,4.f,9.f,14.f,20.4f,21.5f};
    for(int i=0;i<=24;++i)for(int j=0;j<10;++j){
        float x=lo+(hi-lo)*i/24.f,d=z+cross[j];
        float rim=std::min({x-15,417-x,204-std::abs(d)});
        float beam=fall((x-226+d*.24f)/114)*fall((d+124)/105);
        float knots=.024f*std::cos(.042f*x+row+cross[j]*.65f)+.029f*std::sin(.6f*cross[j]+row);
        auto c=mix(wood,0xffdc97,.12f+knots+.12f*std::sin(2.87f*row)+beam*(s.phase==Midnight?.1f:.48f));
        c=mix(c,0x794d52,.41f*step(rim,51,5)+.15f*fall((x-72)/90)*fall((d+102)/85));
        if(s.phase==Midnight||s.phase==Dusk){
            float warm=fall((x-s.furniture[Lamp].gx())/52)*fall((d-164)/50);
            float moon=fall((x-243)/78)*fall((d+142)/72);
            c=mix(c,0xf8b065,.55f*warm);
            c=mix(c,s.phase==Midnight?0xada9e1:0xfbb984,.33f*moon);
        }
        float lip=j==0||j==9||i==0||i==24?1.f:0.f;
        if(lip)c=mix(c,0x7e4939,.29f);
        auto k=m.add({x,411.9f+.54f*lip,d},{0,-1,0},{c,1,Contact});
        if(i&&j)m.quad(k-11,k-10,k,k-1);
    }
}
} // namespace prune::world::finish
