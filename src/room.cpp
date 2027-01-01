#include "room_space.h"
#include "room.h"
#include "room_weather.h"
#include "nest_workshop.h"
#include "nest_keepsakes.h"
#include "nest_cube.h"
#include "world_life.h"
#include "sculpt.h"
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace prune::world {
namespace {
using namespace sculpt;
using RGB24=std::uint32_t;
using Solid=sculpt::Mesh;
RGB24 blend(RGB24 a,RGB24 b,float t){
    t=std::clamp(t,0.f,1.f);
    RGB24 c=0;
    for(int i:{0,8,16})c|=RGB24((a>>i&255)*(1-t)+(b>>i&255)*t+.5f)<<i;
    return c;
}
struct Palette {
    RGB24 wall,trim,edge,sand,quilt,accent,sofa,deep,leaf,rug,ivory;
};
// Glazed pewter, linen, brushed brass, ivory stone and quiet botanical dyes.
// The chamber, toys and upholstery all share the same directional source.
constexpr Palette themes[]={
    {0xf4d6ad,0xffedc5,0x704656,0xe8b379,0x8963aa,0xe99591,0xb88fb5,0x678d68,0x95af6d,0xf1b8b8,0xffedd0},
    {0xead0cb,0xffdfd3,0x653a5c,0xedba93,0x735792,0xea969e,0xba86a4,0x488175,0x95b792,0xd9aac1,0xffe5c9},
    {0xe6d8af,0xfff2cd,0x66464b,0xedbb84,0x825f97,0xe89e78,0x80a69f,0x45816d,0x8fa95c,0xd4b9a2,0xffefd4}
};
constexpr RGB24 brass=0xd69c5b,gold=0xffdd8e;
RGB24 shade(int phase,RGB24 c){
    if(phase==Midnight)return blend(c,0x30274a,.36f);
    if(phase==Dusk)return blend(c,0xc55961,.17f);
    if(phase==Dawn)return blend(c,0xf6b083,.10f);
    return c;
}
// Local rotations are applied to surface normals as well as positions.
void move(sculpt::Mesh& m,size_t begin,V pivot,V angles,float scale=1){
    const V u=rotate({1,0,0},angles),v=rotate({0,1,0},angles),w=rotate({0,0,1},angles);
    auto turn=[&](V a){return a.x*u+a.y*v+a.z*w;};
    for(size_t j=begin;j<m.vertices.size();++j){
        auto& e=m.vertices[j];
        e.p=pivot+turn(e.p)*scale;
        e.n=turn(e.n);
    }
}
// Six patches share a continuous-radius fillet. Long mouldings retain
// planar faces even where one dimension is much longer than the other two.
void box(sculpt::Mesh& m,V c,V r,float bevel,Material ink,V turn={}){
    const auto start=m.vertices.size();
    const float b=std::min({bevel,r.x*.99f,r.y*.99f,r.z*.99f});
    const float extent[]={r.x,r.y,r.z};
    auto sample=[&](int axis,int i){
        return i<4?-extent[axis]+b*(i/3.f):extent[axis]-b*((7-i)/3.f);
    };
    for(int k=0;k<3;++k)for(float side:{-1.f,1.f}){
        int h=(k+1)%3,j=(k+2)%3;
        float a[3]{},o[3]{};
        a[k]=extent[k]*side;
        for(int row=0;row<8;++row){
            a[h]=sample(h,row);
            for(int col=0;col<8;++col){
                a[j]=sample(j,col);
                for(int e=0;e<3;++e)o[e]=std::clamp(a[e],b-extent[e],extent[e]-b);
                V anchor{o[0],o[1],o[2]};
                V n=unit(V{a[0],a[1],a[2]}-anchor);
                auto v=m.add(anchor+n*b,n,ink);
                if(row&&col)m.quad(v-9,v-8,v,v-1);
            }
        }
    }
    move(m,start,c,turn);
}
void vase(sculpt::Mesh& m,V c,float top,float low,float height,Material ink){
    constexpr int count=32;
    for(int j=0;j<6;++j){
        float radius[]={.01f,top-.85f,top,low,low-.85f,.01f};
        float y[]={-height,-height,-height+1,-1,0,0};
        for(int i=0;i<count;++i){
            float a=i*tau/count;
            V ray{std::cos(a),0,std::sin(a)};
            V n=(j<2?V{0,-1,0}:j>3?V{0,1,0}:unit(ray+V{0,(top-low)/height,0}));
            auto k=m.add(c+radius[j]*ray+V{0,y[j],0},n,ink);
            auto k2=i+1==count?k+1-count:k+1;
            if(j)m.quad(k-count,k2-count,k2,k);
        }
    }
}

// Closed circular moulding or piping, with an optional twist of the plane.
void hoop(Solid& m,V c,float a,float b,float radius,Material material,V rotation={}){
    std::vector<V> path;
    int n=std::clamp(int(a*1.8f),28,120);
    for(int j=0;j<=n;++j){
        float u=j*tau/n;
        path.push_back(c+rotate({a*std::cos(u),b*std::sin(u),0},rotation));
    }
    m.tube(path,radius,material,12);
}


// The same continuous surface sampler underlies fruit skins, the two-seat
// shell, the ceramic arches and the little drum. Closed seams share normals.
template<class Sample>
void skin(Solid& m,int sides,int rows,Material material,Sample sample){
    const auto first=m.vertices.size(),base=m.indices.size();
    for(int j=0;j<=rows;++j){
        float v=j/float(rows);
        for(int i=0;i<sides;++i){
            auto k=m.add(sample(i*tau/sides,v),{},material);
            auto next=i+1<sides?k+1:k+1-sides;
            if(j)m.quad(k-sides,next-sides,next,k);
        }
    }
    for(size_t i=base;i<m.indices.size();i+=3){
        auto &a=m.vertices[m.indices[i]],&b=m.vertices[m.indices[i+1]],&c=m.vertices[m.indices[i+2]];
        V n=cross(b.p-a.p,c.p-a.p);
        a.n=a.n+n;b.n=b.n+n;c.n=c.n+n;
    }
    for(size_t j=first;j<m.vertices.size();++j)m.vertices[j].n=unit(m.vertices[j].n);
}
float squircle(float a,float power){return std::copysign(std::pow(std::abs(a),power),a);}
float bell(float x){return std::exp(-x*x);}
float interp(float a,float b,float t){return a+(b-a)*t;}
struct Rib { V o; float w,depth; };
template<class Path>
void arch(Solid& m,int n,Material mat,Path path,float power=1){
    // Parallel-transport an elliptical section around the profile. Negative
    // image y is up. A weighted radius can taper a free end to a tiny bead.
    std::vector<Rib> ribs(n+1);
    for(int i=0;i<=n;++i)ribs[i]=path(i/float(n));
    bool closed=length(ribs.front().o-ribs.back().o)<.002f;
    if(closed)ribs.back()=ribs.front();
    auto first=m.vertices.size();
    skin(m,24,n,mat,[&](float a,float t){
        int j=int(std::round(n*t));
        auto& v=ribs[j];
        int next=j==n?(closed?1:n):j+1;
        int prev=j==0?(closed?n-1:0):j-1;
        auto h=unit(ribs[next].o-ribs[prev].o);
        V radial=unit(V{h.y,-h.x,0}),depth=unit(cross(h,radial));
        return v.o+radial*(v.w*squircle(std::cos(a),power))+depth*(v.depth*squircle(std::sin(a),power));
    });
    if(closed)for(int i=0;i<24;++i){
        auto& a=m.vertices[first+i];
        auto& b=m.vertices[first+n*24+i];
        a.n=b.n=unit(a.n+b.n);
    }
}
void petal(Solid& m,V base,V tip,float width,float bend,RGB24 dye){
    auto start=m.vertices.size();
    V stem=tip-base;
    float h=length(stem);
    skin(m,16,18,{dye},[&](float a,float t){
        float k=std::sin(pi*t);
        float x=(.78f+.35f*t)*std::sqrt(k>.00001f?k:0)*std::cos(a);
        float z=width*(.22f*k*std::sin(a)+.21f*std::abs(x)-.06f*x*x);
        return V{x*width+bend*k,-h*t,z+.09f*h*k};
    });
    move(m,start,base,{-std::asin(stem.z/h),0,std::atan2(stem.x,-stem.y)});
}
float seatLoad(const State& s,int seat){
    float total=0;
    for(auto& a:s.pet)if(a.site==Inside&&a.furniture==Sofa){
        float right=step(a.x-s.furniture[Sofa].gx(),-22,22);
        total+=a.weight*(seat==0?1-right:right);
    }
    return std::clamp(total,0.f,1.f);
}
float activity(const State& s,int id){
    if(id==Sofa)return seatLoad(s,0);
    if(id!=Bed&&id!=Pouf&&id!=Lamp&&id!=Plant&&id!=Cushion)return 0;
    float weight=0;
    for(const auto& a:s.pet)if(a.site==Inside&&a.furniture==id){
        float u=a.weight;
        if(id==Pouf&&a.action==BouncePouf)u*=.51f+.49f*std::cos(3*tau*a.phase);
        if(id==Lamp&&a.action==SwitchLamp)u*=step(a.phase,.35f,.54f);
        if(id==Plant&&a.action==TendPlant)u*=std::sin(a.phase*tau*2);
        if(std::abs(u)>std::abs(weight))weight=u;
    }
    if(id==Plant&&s.weather==Wind)weight+=s.weatherPower*std::sin(2.6f*float(s.time));
    return std::clamp(weight,-1.f,1.f);
}



// Common stuffed volumes. The fabric tucks towards the floor at the seam.
void cushion(Solid& m,V c,V r,RGB24 dye,float roll=0,float softness=.85f){
    size_t begin=m.vertices.size();
    skin(m,36,20,{dye,1,Plush},[&](float a,float t){
        float radius=squircle(std::sin(t*pi),softness);
        float x=squircle(std::cos(a),softness)*radius;
        float z=squircle(std::sin(a),softness)*radius;
        return V{r.x*x,r.y*squircle(std::cos(t*pi),softness)-x*x*.14f*r.y,r.z*z};
    });
    move(m,begin,c,{0,0,roll});
}


// Honey oak rails, shallow brass edges and velvet are all modelled in
// the same room-space camera. Colours are linearised by the prop shader.
constexpr RGB24 honey=0xd99760, maple=0xf1bb80, bark=0x925443, toffee=0xbc724c;
void timber(Solid& m,V o,V size,float b,RGB24 dye=honey,V turn={}){
    auto first=m.vertices.size();
    box(m,o,size,b,{dye},turn);
    for(size_t k=first;k<m.vertices.size();++k){
        auto& v=m.vertices[k];
        float ray=step(-v.n.y,-.4f,.8f);
        v.mat.rgb=blend(blend(dye,bark,.14f*(1-ray)),0xffde96,.28f*ray);
    }
}
void star(Solid& m,V o,float r,float turn,Material ink,float depth=.38f){
    auto first=m.vertices.size();
    skin(m,50,15,ink,[&](float a,float t){
        float z=-std::cos(t*pi),k=std::sin(t*pi);
        float size=k*r*(.764f+.216f*std::cos(5*a));
        return V{std::sin(a)*size,-std::cos(a)*size,r*z*depth};
    });
    move(m,first,o,{0,0,turn});
}
void leafPair(Solid& m,V o,float size,float phase,RGB24 a,RGB24 b){
    petal(m,o,o+rotateZ({-size*.77f,size*.6f,2},phase),.28f*size,1.4f,a);
    petal(m,o,o+rotateZ({size*.85f,size*.33f,3},phase),.26f*size,-.6f,b);
}
void vaseLeaves(Solid& m,V o,const Palette& p,float scale){
    auto first=m.vertices.size();
    vase(m,{0,0,0},17,12,22,{p.ivory});
    hoop(m,{0,-21,0},17,17,2,{p.rug},{pi*.5f,0,0});
    for(int i=-2;i<3;++i){
        V start={2.f*i,-20,0};
        float z=5.f*std::sin(i*2.f),r=i*.55f+.16f;
        V tip=start+rotateZ({0,-33+2.f*i*i,z},r);
        petal(m,start,tip,7+std::abs(i)*.6f,(i%2?2.4f:-3.5f),i%2?p.leaf:p.deep);
    }
    move(m,first,o,{},scale);
}
void tallyBooks(Solid& m,V base,int count,float scale,const Palette& p){
    auto first=m.vertices.size();
    RGB24 dyes[]={p.deep,p.accent,p.quilt,brass,p.sofa,p.leaf};
    for(int j=0;j<count;++j){
        float a=j==count-1?.26f:0,x=8.f*j+(j==count-1?4:0);
        float h=22+float((j*7+3)%13);
        box(m,{x,-h*.5f,0},{3.6f,h*.5f,7},1.5f,{dyes[j%6]}, {0,0,a});
        box(m,{x-a*(h*.5f-6),-6,7},{3,.83f,.61f},.51f,{p.ivory},{0,0,a});
    }
    move(m,first,base,{},scale);
}

// Shared meshes for the cabinet, the pet's grip and hand-offs.
void toy(Solid& m,int id,float seconds,float u){
    m.clear();
    constexpr RGB24 cream=0xffefcf,jade=0x71a999,rose=0xe38288,plum=0x78486d,blue=0x769ed4;
    auto fold=[&](V x,V y,V z,RGB24 ink){
        V n=unit(cross(y-x,z-x));if(n.z<0)n=-n;
        auto k=m.add(x,n,{ink});m.add(y,n,{ink});m.add(z,n,{ink});m.tri(k,k+1,k+2);
    };
    float pulse=std::sin(2*tau*u)*std::sin(pi*u);
    if(id==Spindle){
        // The crown is inlaid with three amber drops, making relative spin
        // legible even at 18 pixels. The copper toe is the last contact.
        constexpr RGB24 lilac=0xc999e4,violet=0x785990,amber=0xf0b24e;
        vase(m,{0,37,0},36,3,34,{violet});
        m.ellipsoid({0,39.3f,0},{4.4f,6,4.4f},{brass,1,Metal});
        m.ellipsoid({0,0,0},{43,15,43},{lilac,1,Satin},{},32,16);
        vase(m,{0,5,0},43,41,6,{0xffdeb0});
        m.ellipsoid({0,-13,0},{19,6,19},{violet});
        vase(m,{0,-14,0},8,6,24,{amber});
        m.ellipsoid({0,-39,0},{9,6,9},{amber});
        for(int k=0;k<3;++k){
            float phi=tau*k/3;
            V v={.0f,-11,30};
            m.ellipsoid(rotateY(v,phi),{3.5f,2.7f,6.7f},{0xffebcb},{.31f,phi,0},14,8);
        }
        float f=std::clamp((u-.17f)/.66f,0.f,1.f);
        move(m,0,{},{0,tau*14*f*(2-f),0});
        move(m,0,{},{-.205f,0,0});

    }else if(id==Kite){
        V top{0,-46,0},center{0,-14,19},tip{0,18,0};
        for(float sign:{-1.f,1.f}){
            V point{sign*33,-15,-4};
            fold(top,center,point,sign<0?rose:cream);
            fold(center,point,tip,sign<0?0xe9b380:plum);
        }
        m.tube({tip,{4,26,2},{8,29,4},{6,33,5},{-3+4*pulse,37,4},{-9+6*pulse,44,0}},2.8f,{plum});
        m.ellipsoid({4,30,5},{12,5,6},{rose},{0,0,.45f});
        move(m,0,{},{-.12f,.35f,.35f});
    }else if(id==Bell){
        hoop(m,{0,-30,0},10,13,4.8f,{gold});
        skin(m,28,16,{0xc192be},[](float a,float t){
            float r=37*std::sqrt(1-t*t)*(1-.28f*std::sin(pi*t));
            return V{r*std::cos(a),19-44*t,r*std::sin(a)};
        });
        m.ellipsoid({12*pulse,26,0},{11,15,12},{brass,1,Metal});
        hoop(m,{0,19,0},37,37,4.4f,{cream},{pi*.5f,0,0});
        move(m,0,{},{.13f,0,0});
    }else if(id==Book){
        for(float d:{-1.f,1.f}){
            float angle=d*(.44f+.18f*pulse);
            V tilt={0,angle,0};
            box(m,rotateY({21*d,1,-11},angle),{23,34,5},4.4f,{rose},tilt);
            box(m,rotateY({20*d,0,0},angle),{21,31,8},7,{cream},tilt);
        }
        box(m,{7,16,9},{4,20,2},2,{plum});
        move(m,0,{},{-.26f,.21f,0});
    }else if(id==Boat){
        V a{-45,4,0},b{45,4,0},c{0,22,24},d{-26,29,0},e{26,29,0};
        fold(a,b,c,0x8bc5ce);fold(a,d,c,blue);fold(b,c,e,0x507ca0);fold(c,d,e,blue);
        fold({-23,6,0},{15,5,3},{0,-39,2},cream);
        fold({24,5,1},{15,5,3},{0,-39,2},0xf9b087);
        move(m,0,{},{-.17f,-.2f,0});
    }else if(id==Star){
        skin(m,40,18,{gold,1,u>.42f&&u<.71f?Glow:Satin},[](float a,float t){
            float r=std::sin(pi*t)*(32+12*std::cos(4*a));
            return V{r*std::cos(a),18*std::cos(pi*t),r*std::sin(a)};
        });
        move(m,0,{},{pi*.5f,0,.16f});
    }else if(id==Umbrella){
        m.tube({{0,-32,0},{0,31,0},{-4,36,0},{-12,37,0},{-17,32,0},{-17,27,0}},4,{plum});
        skin(m,48,10,{blue},[](float a,float t){
            float r=42*std::cos(t*pi*.5f);
            return V{r*std::cos(a),6-34*std::sin(t*pi*.5f)+3*std::cos(8*a)*(1-t),r*std::sin(a)};
        });
        for(size_t i=m.vertices.size()-48*11;i<m.vertices.size();i+=48)
            for(int j=0;j<48;++j)if((j+3)%12<6)m.vertices[i+j].mat.rgb=cream;
        m.ellipsoid({0,-29,0},{6,8,6},{gold});
        move(m,0,{},{-.28f,0,.09f});
    }else if(id==Shell){
        arch(m,48,{0xffa08d},[](float t){
            float a=4.35f*tau*.5f*t+1.15f,r=3+28*t;
            return Rib{{r*std::cos(a),r*std::sin(a),13-21*t},6+10*t,12+7*t};
        });
        hoop(m,{-16,27,0},17,11,5,{cream},{.18f,.3f,.42f});
    }else if(id==Cube){
        box(m,{0,12,0},{32,20,32},12,{blue});
        box(m,{0,-18,0},{32,12,32},9,{jade});
        box(m,{0,-30,0},{15,8,15},5,{cream});
        move(m,0,{},{-.29f,u*tau+.53f,0});
    }else if(id==Drum){
        skin(m,28,14,{plum},[](float a,float t){
            float r=36-7*std::sin(pi*t);
            return V{r*std::cos(a),32-61*t,r*std::sin(a)};
        });
        m.ellipsoid({0,-29+3*pulse,0},{38,8,38},{cream});
        hoop(m,{0,-27,0},36,36,4,{rose},{pi*.5f,0,0});
        hoop(m,{0,29,0},36,36,4,{gold},{pi*.5f,0,0});
        move(m,0,{},{-.42f,0,0});
    }else if(id==Flower){
        V stem={0,16,0};
        m.rod({0,43,0},{0,-7,0},4,{jade});
        for(int i=-1;i<=1;++i){
            V tip={float(i)*32+5*pulse,-42+13.f*i*i,float(-i*i)*5};
            petal(m,{0,5,0},tip,15,0,i==0?0xf9b197:rose);
        }
        petal(m,{0,39,0},stem+V{26,-8,15},10,0,jade);
    }else if(id==Lantern){
        arch(m,42,{jade},[](float t){
            float a=t*tau;
            return Rib{{29*std::cos(a),37*std::sin(a),0},6,8};
        });
        float fire=.63f+.15f*std::sin(seconds*6)*std::sin(pi*u);
        m.ellipsoid({0,9,0},{17,19,18},{blend(brass,0xfff0aa,fire),1,Glow});
        m.rod({0,19,0},{0,34,0},10,{plum});
    }
}

// A single plush quilt wraps around the left and right sleepers independently.
// Five tiny padded stars are sewn onto its curved front in the same local
// coordinates. Their normals and locations follow the rise of the blanket.
void blanket(Solid& m,const Palette& p,float left,float right){
    size_t begin=m.vertices.size();
    RGB24 base=blend(p.quilt,p.ivory,.17f);
    auto sample=[&](float a,float x){
        float swell=std::sqrt(std::max(.0f,1-std::pow(x,8.f)));
        float l=left*std::exp(-std::pow((x+.478f)/.44f,4.f));
        float r=right*std::exp(-std::pow((x-.478f)/.44f,4.f));
        float rise=l+r-l*r;
        float roll=.5f-.5f*std::cos(a),lift=rise*roll;
        float y=-(13+1.6f*std::sin(4*x)+3*x*x)+11*swell*std::cos(a)-13.6f*lift;
        float z=34+13*swell*std::sin(a)-6*x*x;
        // As the sleeper settles, turn the lip in against the body. The
        // back moves more than the star-embroidered front of the quilt.
        z+=lift*(1.2f-12.2f*roll+1.8f*bell((roll-.88f)/.10f));
        return V{67*x,std::min(y,-.5f),z};
    };
    skin(m,40,70,{base,1,Plush},[&](float a,float t){return sample(a,-std::cos(t*pi));});
    for(size_t j=begin;j<m.vertices.size();++j){
        auto& v=m.vertices[j];
        float hem=step(-v.p.y,22,26);
        v.mat.rgb=blend(base,p.ivory,.49f*hem);
    }
    for(int j=-2;j<=2;++j){
        float x=.35f*j;
        float a=(j%2==0?1.81f:1.51f);
        V v=sample(a,x);v.z+=.65f;
        star(m,v,(j%2?3.3f:5.65f),.22f*j+.16f,{j%2?p.ivory:gold,1,Plush},.30f);
    }
}
void furnishing(Solid& m,int kind,const Palette& p,float use,const State& s){
    switch(kind){
    case Bed:{
        timber(m,{0,-3,-1},{74,6,43},5,maple);
        timber(m,{0,-28,-31},{72,21,5},4,honey);
        // On the return view the headboard carries the same moon and
        // stars as the front hem. Keep these behind both pillow seams.
        cube::block(m,{0,-28,-36.2f},{65,15,1.84f},1.7f,blend(p.quilt,p.accent,.34f));
        for(int j=-2;j<=2;++j){
            if(j)star(m,{23.f*j,-28,-38},j%2?4.8f:6.8f,.3f*j,{j%2?gold:p.ivory});
        }
        m.ellipsoid({0,-28,-38},{10.1f,10,2.6f},{gold},{},18,9);
        m.ellipsoid({-3.5f,-31,-39.5f},{8,8,2},{blend(p.quilt,p.accent,.34f)},{},18,9);
        for(int i:{-1,1}){
            timber(m,{70.f*i,-17,0},{5,14,39},4,honey);
            m.ellipsoid({70.f*i,-32,35},{5.6f,5.6f,5.6f},{maple});
        }
        cushion(m,{0,-18+use,1},{68,10,36},p.ivory,0,.5f);
        cushion(m,{-31,-34,-20},{31,16,12},p.ivory,-.11f,.64f);
        cushion(m,{31,-34,-20},{31,16,12},blend(p.ivory,p.accent,.27f),.12f,.64f);
        break;
    }
    case Sofa:{
        for(int i:{-1,1}){
            float load=i<0?use:seatLoad(s,1);
            cushion(m,{i*29.f,-9+load,0},{31+load,9-load,29},blend(p.quilt,p.ivory,i<0?.44f:.52f),i*.039f,.78f);
        }
        cushion(m,{0,-14,-21},{56,14,11},blend(p.quilt,p.rug,.31f),0,.67f);
        break;
    }
    case Lamp:{
        for(int j:{-1,1})timber(m,{j*15.f,-10,0},{3.6f,10,9},3,toffee,{0,0,j*.13f});
        timber(m,{0,-22,0},{26,4,19},3.4f,maple);
        vase(m,{0,-25,1},10,12,6,{honey});
        m.rod({0,-29,1},{0,-43,1},2.9f,{brass});
        m.ellipsoid({0,-33,1},{5,3,5},{gold});
        break;
    }
    case Plant:{
        vase(m,{0,0,0},18,13,25,{p.ivory});
        hoop(m,{0,-25,0},18,18,2.2f,{maple},{pi*.5f,0,0});
        break;
    }
    case Cushion:
        cushion(m,{0,-7+use,0},{27,7-use,21},p.quilt,-.08f,.8f);
        cushion(m,{-7,-14,-14},{21,14,10},blend(p.quilt,p.ivory,.4f),-.16f,.81f);
        break;
    case Pouf:
        cushion(m,{0,-6+use,0},{24+2*use,6-use,21},p.accent,.03f,.76f);
        cushion(m,{8,-12,-14},{15,12,9},blend(p.accent,p.ivory,.32f),.21f,.84f);
        break;
    case Chest:{
        // A dipped front lip allows the tiny objects to peek over it.
        skin(m,64,24,{maple},[](float a,float t){
            float r=.81f+.18f*std::sin(2*pi*t);
            float x=r*squircle(std::cos(a),.71f),z=r*squircle(std::sin(a),.68f);
            float h=(30-10*z)*(.5f-.5f*std::cos(tau*t));
            return V{41*x,-h,25*z};
        });
        cushion(m,{0,-18,-2},{35,9,17},p.quilt);
        star(m,{0,-13,25},6,.13f,{p.ivory});
        break;
    }
    case Desk:{
        for(float x:{-30.f,30.f})timber(m,{x,-4,0},{4,4,13},2.5f,toffee);
        timber(m,{0,-10,6},{38.5f,5,23},4,maple);
        // The low front trough gives the little boat a free lane, apart
        // from the journal, bud vase and the landing ring.
        timber(m,{0,-10,26},{36,5,9},4,honey);
        box(m,{0,-15.3f,24},{32,1.3f,8.5f},1.1f,{0x8fbfc3,1,Satin});
        vase(m,{0,-16,-10},5.7f,4.2f,10,{p.accent});
        // The empty ring meets WorldLife::hand at (0,-32,0). A closed
        // journal supports the bowl. Only the resident can supply the orb.
        box(m,{-1,-17,0},{16,2.5f,12},2,{p.ivory},{0,-.085f,0});
        box(m,{-1,-19.5f,0},{17,1,12.5f},.93f,{p.accent},{0,-.085f,0});
        box(m,{-1,-15.5f,0},{17,1,12.5f},.93f,{p.accent},{0,-.085f,0});
        cushion(m,{0,-23,0},{11,3.5f,10},p.deep);
        hoop(m,{0,-26,0},8,8,2.4f,{p.leaf},{pi*.5f,0,0});
        break;
    }
    case Shelf:{
        // Shelves are measured upwards from the real floor. Slots at
        // 132 and 66 align with the two interactive rows in toyHome().
        timber(m,{0,-159,-21},{39,159,5},4,bark);
        // Recessed damask in the toy compartments. Fade under each
        // shelf and in both corners. The six retrieval paths stay free.
        for(int slot=0;slot<2;++slot){
            float ledge=slot?-132.f:-231.f,span=slot?66.f:99.f;
            for(int row=0;row<=12;++row)for(int col=0;col<=10;++col){
                float v=row/12.f,u=col/10.f;
                float dark=.47f*step(v,.22f,0)+.26f*step(std::abs(2*u-1),.69f,1);
                RGB24 cloth=blend(p.quilt,p.sofa,.51f+.1f*std::cos(u*tau*3));
                auto k=m.add({68*u-34,ledge+span*v,-15.75f},{0,0,1},{blend(cloth,p.edge,dark),1,Plush});
                if(col&&row)m.quad(k-12,k-11,k,k-1);
            }
        }
        for(float y:{-178.f,-112.f}){
            for(int d:{-1,1}){
                float x=d*20.f;
                keepsakes::sprig(m,{x,y+9,-15},.61f,d*.71f,blend(p.rug,p.quilt,.45f),p.rug);
            }
            m.ellipsoid({0,y,-15},{2.6f,2.6f,1.52f},{gold},{},10,6);
        }
        for(int i:{-1,1})timber(m,{i*37.f,-159,0},{4,159,21},3.5f,honey);
        for(float y:{-314.f,-231.f,-132.f,-66.f,-8.f})timber(m,{0,y,0},{41,4,21},3.5f,maple);
        tallyBooks(m,{-26,-12,8},5,1.21f,p);
        // Copper grips and maple stiles stay clear of all six slots.
        for(float sign:{-1.f,1.f}){
            float x=sign*33.5f;
            timber(m,{x,-96,22},{2.4f,90,2.6f},2,honey);
            for(int j=0;j<8;j++){
                float y=-18-22.f*j;
                m.rod({x,y,24},{x-sign*6,y,24},1.65f,{brass},8);
                m.ellipsoid({x,y,25},{2.45f,2.45f,1.7f},{gold,1,Satin},{},9,6);
            }
        }
        for(float y:{-70.f,-136.f})for(float x:{-22.f,0.f,22.f}){
            m.ellipsoid({x,y-.65f,9},{10,.94f,9},{blend(p.quilt,p.ivory,.47f),1,Plush},{},16,7);
        }
        // One large handmade vase and faded books fill the upper recess.
        vaseLeaves(m,{-8,-235,-1},p,1.20f);
        tallyBooks(m,{11,-235,7},2,.94f,p);
        // An inlaid night garden on the reverse of the bookcase.
        timber(m,{0,-161,-27},{33,147,2.1f},2,honey);
        box(m,{0,-161,-29.2f},{29,142,1.6f},1.4f,{p.quilt});
        for(int j=0;j<5;++j){
            float sign=j%2?-1.f:1.f,h=-53-37.f*j;
            V a{0,h+10,-32},b{sign*17,h-11,-32};
            m.tube({a,{sign*13,h+3,-32},b},1.34f,{p.sand},8);
            petal(m,b,b+V{-sign*10,-15,-1},5,1.3f,blend(p.ivory,p.leaf,.63f));
            petal(m,b,b+V{sign*6,-10,-1},3.1f,1.3f,p.leaf);
            m.ellipsoid({sign*15,h+9,-32},{5.1f,6,1.9f},{j%2?p.accent:p.ivory},{},14,9);
        }
        m.rod({0,-23,-32},{0,-226,-32},1.4f,{p.sand},10);
        for(float h:{-252.f,-278.f})star(m,{h < -260?12.f:-12.f,h,-32},5,.28f,{gold});
        m.ellipsoid({5,-248,-32},{10,10,2},{p.ivory},{},24,10);
        m.ellipsoid({1,-251,-33},{8,8,2},{p.quilt},{},22,10);
        vaseLeaves(m,{-19,-318,0},p,.73f);
        box(m,{14,-336,0},{9,15,8},6,{0xffe090,1,Glow});
        for(float y:{-320.f,-351.f})timber(m,{14,y,0},{11,3,9},2,brass);
        hoop(m,{14,-355,0},6,6,1.4f,{brass});
        break;
    }
    }
}


RGB24 roomLight(const State& s,const Palette& p,float x,float y){
    float amber=bell((x-103)/64)*bell((y-206)/63)+.72f*bell((x-63)/52)*bell((y-77)/58);
    float shadeEdge=step(x,91,28)+step(x,336,408)+step(y,88,34);
    float skylight=bell((x-229)/141)*bell((y-128)/98);
    auto w=finish::palette(s);
    auto c=shade(s.phase,blend(w.cream,w.painted,.2f+.14f*step(y,26,270)));
    c=blend(c,p.wall,.17f);
    if(s.phase==Midnight)c=blend(c,0x5a4562,.53f);
    c=blend(c,0x774134,.16f*shadeEdge+.33f*bell((y-184)/38)*bell((x-86)/82));
    c=blend(c,s.phase==Midnight?0xafa4d1:0xffefc5,.52f*skylight);
    return blend(c,0xffce74,(s.phase==Midnight?.85f:.52f)*amber);
}
RGB24 sun(const State& s,float x,float y){
    auto high=s.phase==Midnight?0x474879u:s.phase==Dusk?0xbb90a9u:0xa8c9dc;
    auto horizon=s.phase==Midnight?0xd7a19cu:0xffe3b2u;
    return blend(blend(high,horizon,step(y,54,207)),0xfff5bc,.29f*bell((x-206)/55)*bell((y-132)/47));
}


void chamber(Solid& m,const State& s,const Palette& p){
    RGB24 wall=shade(s.phase,p.wall),edge=shade(s.phase,bark),frame=shade(s.phase,maple);
    int count=0;
    auto contour=[&](float left,float right,float top,float bottom,float z,float r,float low,
                     int surface,RGB24 tint,float side=0,float front=1){
        auto first=m.vertices.size();
        auto push=[&](float x,float y,float dx,float dy){
            Material mat{tint};
            float depth=z;
            if(surface==1)mat={roomLight(s,p,x,y),1,Contact};
            if(surface==3)mat={sun(s,x,y),.56f+.18f*step(y,53,218),Contact};
            auto n=m.add({x,y,depth},unit({side*dx,side*dy,front}),mat);
            if(count&&n>first)m.quad(n-count-1,n-count,n,n-1);
        };
        constexpr int n=37,k=41;
        auto corner=[&](float x,float y,float radius,float origin){
            for(int i=0;i<19;++i){
                float a=pi*.5f*(origin+i/19.f);
                float u=std::cos(a),v=std::sin(a);
                push(x+u*radius,y+v*radius,-u,-v);
            }
        };
        auto atY=[&](int i){return interp(top+r,bottom-low,i/float(k));};
        for(int i=0;i<n;++i)push(interp(left+r,right-r,i/float(n)),top,0,1);
        corner(right-r,top+r,r,-1);
        for(int i=0;i<k;++i)push(right,atY(i),-1,0);
        corner(right-low,bottom-low,low,0);
        for(int i=0;i<n;++i)push(interp(right-low,left+low,i/float(n)),bottom,0,-1);
        corner(left+low,bottom-low,low,1);
        for(int i=0;i<k;++i)push(left,atY(k-i),1,0);
        corner(left+r,top+r,r,2);
        if(count)m.quad(first-1,first-count,first,first+count-1);
        count=int(m.vertices.size()-first);
    };
    for(int i=0;i<=8;++i){
        float t=i/8.f;
        contour(238-76*t,238+76*t,166.5f-103.5f*t,166.5f+103.5f*t,-214,74*t,8*t,3,wall);
    }
    // A deep, rebated opening, never a screen-aligned picture.
    contour(162,314,63,270,-214,74,8,0,frame,1,.1f);
    contour(161,315,62,271,-204,75,9,0,frame,1,.25f);
    contour(157,319,58,275,-198,79,13,0,frame,.68f,.81f);
    contour(154,322,55,278,-197,82,16,0,frame,0,1);
    contour(151,325,52,281,-201,85,19,0,shade(s.phase,honey),-.83f,.51f);
    contour(151,325,52,281,-213,85,19,0,edge,-1,.05f);
    contour(151,325,52,281,-213,85,19,1,wall);
    for(int i=1;i<=32;++i){
        float t=i/32.f;
        contour(151-151*t,325+107*t,52-52*t,281+131*t,-213,85*(1-t),19*(1-t),1,wall);
    }
    contour(0,432,0,412,-216,0,0,0,wall,-1,.05f);
}

void curtains(Solid& m){
    V center={238,166.5f,-208};
    timber(m,center,{3,103.5f,3},2.6f,maple);
    timber(m,center,{76,3,3},2.6f,maple);
    timber(m,{238,275,-187},{92,5.5f,24},5,maple);
    m.rod({132,46,-177},{342,46,-177},3,{honey});
    for(float d:{-1.f,1.f}){
        m.ellipsoid({238+106*d,46,-177},{6.5f,6.5f,6.5f},{brass});
        box(m,{238+84*d,114,-163},{11,4.5f,5},4,{brass},{0,0,d*.18f});
        star(m,{238+82*d,115,-156},6,d*.22f,{gold});
        for(int j=0;j<4;++j)hoop(m,{238+d*(49+12*j),48,-177},3.4f,5,1.1f,{brass});
    }
}
void drapes(Solid& m,const Palette& p){
    for(float d:{-1.f,1.f}){
        auto begin=m.vertices.size();
        skin(m,40,36,{p.ivory,1,Plush},[&](float a,float t){
            float r=.13f+.87f*std::sqrt(std::max(0.f,1-std::pow(t*2-1,50.f)));
            float v=std::cos(a),z=std::sin(a);
            float tie=bell((t-.71f)*7.1f);
            float span=18+8*(1-t)-12*tie;
            float x=238+d*(72+15*std::sin(t*pi)-9*bell(t*3))+span*r*v;
            float y=279-232*t+3.7f*std::cos(v*9)*step(t,.12f,0);
            float folds=3.3f*std::cos(9*v+1.3f*t)*(1-.78f*tie);
            return V{x,y,-170-7*t+8*z*r+folds};
        });
        for(size_t i=begin;i<m.vertices.size();++i){
            auto& v=m.vertices[i];v.mat.rgb=blend(p.ivory,p.sand,.15f+.23f*step(v.p.z,-164,-179));
        }
    }
}
void vines(Solid& m,const Palette& p){
    for(float d:{-1.f,1.f}){
        std::vector<V> path;
        for(int i=0;i<=31;++i){
            float u=i/31.f;
            V v={216+d*(26+153*u),20+14*std::sin(pi*u)+3*std::cos(2*pi*u),-160};
            path.push_back(v);
            if(i%3==1)leafPair(m,v,11+4*std::sin(8*u),.54f*d*std::sin(3.4f*u),p.leaf,p.deep);
        }
        m.tube(path,1.3f,{p.deep});
        path.clear();
        for(int i=0;i<=20;++i){
            float u=i/20.f;
            V v={216+d*(170+5*std::sin(u*5)),23+(d<0?99:65)*u,-160};
            path.push_back(v);
            if(i%3==0)leafPair(m,v,13-3*u,u*.63f,p.leaf,p.deep);
        }
        m.tube(path,1.2f,{p.deep});
    }
}
void ladder(Solid& m){
    // Four straight mortised steps match the gait in WorldLife::Stride.
    // The rung centres are 26 units behind the climber's centre of mass.
    constexpr float x=60,z=-38;
    for(float d:{-1.f,1.f}){
        timber(m,{x+22*d,294,z},{4.35f,118,5},3.5f,honey);
        timber(m,{x+22*d,406,z},{4.65f,6,5.3f},3.5f,toffee);
    }
    for(int j=1;j<=4;++j){
        float y=412-j*58.5f;
        timber(m,{x,y,z},{19,3.5f,6.5f},2.9f,maple);
        for(float d:{-1.f,1.f})
            m.ellipsoid({x+22*d,y,z+5},{1.9f,1.9f,.85f},{brass,1,Satin},{},10,5);
    }
}

void readingCorner(Solid& m,const Palette& p){
    // A low upholstered nook under the books. Rolled fabric has a real
    // spiral end seen from the doorway, and an off-centre binding.
    timber(m,{87,405,-124},{50,7,31},5,toffee);
    cushion(m,{87,387,-123},{51,12,32},blend(p.sofa,p.ivory,.28f),0,.49f);
    cushion(m,{87,363,-147},{50,25,11},p.sofa,-.02f,.63f);
    auto first=m.vertices.size();
    m.ellipsoid({0,0,0},{14,14,28},{p.ivory,1,Plush},{},20,10);
    std::vector<V> edge;
    for(int j=0;j<=35;++j){
        float t=j/35.f,r=t*10,a=t*tau*1.47f;
        edge.push_back({r*std::cos(a),r*std::sin(a),28*std::sqrt(1-r*r/196)});
    }
    m.tube(edge,1.1f,{p.quilt,1,Plush},7);
    hoop(m,{0,0,-5},14,14,2.2f,{p.leaf});
    move(m,first,{67,365,-122},{.015f,.29f,.12f},.86f);
    cushion(m,{112,359,-131},{16,17,9},p.accent,.26f,.56f);
    star(m,{111,359,-122},7,.31f,{p.ivory,1,Plush});

    // A low tea chest. The two moving drawers project into the clear
    // strip behind the walkable floor, between the rigid side cheeks.
    timber(m,{242,377,-206},{68,17,4},3,bark);
    for(float x:{175.f,309.f})timber(m,{x,386,-188},{6,26,19},4,honey);
    timber(m,{242,357,-188},{76,4.5f,23},4,maple);
    timber(m,{242,389,-188},{66,4,20},3.8f,maple);
    timber(m,{242,373,-188},{2.4f,13,20},2,honey);
    // The loft's two drawers have faded at different rates.
    for(int side:{-1,1}){
        float x=92+side*30.f;
        timber(m,{x,288,-96},{29,9.8f,4},3.8f,side<0?p.sand:maple);
        m.ellipsoid({x,288,-91},{4.1f,3.4f,3.4f},{brass,1,Satin},{},12,8);
    }
    // Linen-bound book. Page motion is submitted separately.
    for(float side:{-1.f,1.f}){
        box(m,{228+11*side,350,-188},{12,2.7f,14},2,{p.quilt},{0,0,-.085f*side});
        box(m,{228+11*side,347,-188},{11.5f,2.4f,13},2,{p.ivory},{0,0,-.125f*side});
    }
    // The cup's handle and foot are joined to the ceramic volume.
    m.ellipsoid({286,351,-186},{16,2,13},{p.ivory},{},22,8);
    vase(m,{286,349,-186},10.5f,8,16,{p.deep});
    hoop(m,{286,333,-186},10,10,1.3f,{p.leaf},{pi*.5f,0,0});
    hoop(m,{297,341,-186},5,5,1.8f,{p.deep});
    m.ellipsoid({286,333,-186},{9,.45f,9},{0x834c3b},{},20,6);
    // The second cup is a squat one, placed with its handle turned in.
    m.ellipsoid({262,351,-179},{11,1.8f,10},{p.ivory},{},16,8);
    vase(m,{262,349,-179},7.5f,5.4f,11,{p.accent});
    hoop(m,{262,338,-179},7.3f,7.3f,1.25f,{p.ivory},{pi*.5f,0,0});
    hoop(m,{254,343,-179},3.5f,3.7f,1.46f,{p.accent});
    m.ellipsoid({262,338,-179},{6.7f,.4f,6.7f},{0x915335},{},16,6);


}
void relief(Solid& m,const Palette& p,const State& s){
    keepsakes::portrait(m,{104,76,-212},s.prefs.wallpaper,1.06f,.038f);
    keepsakes::line(m);
    for(int j:{0,1,6,7}){
        float x=29+53.f*j;
        auto c=blend(p.wall,p.leaf,.55f);
        keepsakes::sprig(m,{x,116.f-11*(j%2),-212},.56f,j%2?-.32f:.4f,c,p.trim);
    }
    timber(m,{216,290,-210},{202,3.8f,3},3,honey);
    timber(m,{216,286,-210},{202,1.6f,3.4f},1.5f,p.trim);
}

void objectLayer(Solid& room,const State& s){
    auto& p=themes[std::clamp(s.prefs.theme,0,2)];
    chamber(room,s,p);
    finish::wainscot(room,s,{14,292,-212},{1,0,0},{0,0,1},404,12);
    size_t first=room.vertices.size();
    relief(room,p,s);curtains(room);vines(room,p);
    size_t rear=room.vertices.size();
    ladder(room);
    // The loft beams extend from the rear structure to the top rung.
    for(float x:{29.f,153.f})for(float z:{-185.f,-81.f}){
        float post=x==153&&z==-185?128:x;
        timber(room,{post,297,z},{6,115,7},4,honey);
    }
    // Split return clears the full drop of the left curtain.
    timber(room,{94,181,-95},{82,5,61},4,honey);
    timber(room,{74,181,-181},{62,5,31},4,honey);
    timber(room,{60,180,-52},{27,5,13},4,maple);
    timber(room,{91,272,-123},{67,5,51},4,maple);
    timber(room,{91,287,-136},{64,12,36},4,honey);
    tallyBooks(room,{48,267,-94},5,.96f,p);
    readingCorner(room,p);
    keepsakes::radio(room);
    // An amber reading pendant tucked well inside the loft rail.
    room.rod({106,184,-126},{106,203,-126},1.65f,{brass},8);
    vase(room,{106,211,-126},6,18,11,{p.accent});
    hoop(room,{106,211,-126},17.7f,17.7f,1.92f,{p.trim},{pi*.5f,0,0});
    size_t ties=room.vertices.size();
    vaseLeaves(room,{278,270,-180},p,.51f);
    for(float x:{128.f,344.f})room.rod({x,46,-213},{x,46,-177},3,{brass});
    for(float x:{37.f,190.f,242.f,395.f})room.rod({x,23,-213},{x,23,-160},2,{p.deep});
    room.rod({59,17,-213},{59,17,-160},3,{brass});
    for(size_t k=first;k<room.vertices.size();++k){
        auto& v=room.vertices[k];
        if(v.mat.finish!=Glow)v.mat.rgb=shade(s.phase,v.mat.rgb);
    }
    for(size_t j=0;j<rear;++j)room.vertices[j].mat.rgb|=1u<<24;
    cube::section(room,ties,1);
    keepsakes::sides(room,s);
    keepsakes::pantry(room,s);
    keepsakes::breakfast(room,s);
}

void sculptFurniture(Solid& room,const Palette& p,const State& s,int i){
    auto& f=s.furniture[i];
    const float floor=baseHeight(i);
    size_t begin=room.vertices.size();
    furnishing(room,i,p,i==Plant||i==Lamp?0:activity(s,i),s);
    move(room,begin,{f.gx(),floor,anchorDepth(i)},{});
    for(size_t j=begin;j<room.vertices.size();++j){
        auto& v=room.vertices[j];
        if(v.mat.finish==Glow)continue;
        float ao=step(v.p.y,floor-18,floor);
        v.mat.rgb=blend(shade(s.phase,v.mat.rgb),p.edge,.1f*ao);
    }
}
struct Loose {size_t first,end;V pivot;};
void contents(Solid& room,Solid& model,const State& s,int storage,std::vector<Loose>& parts){
    for(int i=0;i<ToyCount;++i){
        if(toyStorage(s,i)!=storage)continue;
        if(std::any_of(std::begin(s.pet),std::end(s.pet),[&](auto& a){return a.site==Inside&&a.toy==i;}))continue;
        auto q=toyHome(s,i);
        toy(model,i,0,0);
        float scale=space::sizeAtRest(i)*.27f;
        uint32_t offset=uint32_t(room.vertices.size());
        for(auto v:model.vertices){
            v.p=V{q.x,412+q.y-s.furniture[storage].y(),space::rackDepth(i)}+v.p*scale;
            if(v.mat.finish!=Glow)v.mat.rgb=shade(s.phase,v.mat.rgb);
            room.vertices.push_back(v);
        }
        for(auto k:model.indices)room.indices.push_back(k+offset);
        parts.push_back({offset,room.vertices.size(),{q.x,412+q.y-s.furniture[storage].y(),space::rackDepth(i)}});
    }
}


// The supports are stationary. Each suspended part has its own inertia,
// with a slower return on fabric than on the rigid brass crossbar.
struct MotionResponse {
    struct Spring {
        float pos=0,v=0;
        void approach(float target,float dt,float hz,float damping){
            float w=tau*hz;
            for(float rem=dt;rem>0;){
                float h=std::min(rem,.012f);
                v+=h*(w*w*(target-pos)-2*damping*w*v);
                pos+=v*h;rem-=h;
            }
        }
    };
    Spring cloth[2],mobile,leaf,lantern;
    double last=-1;
    void update(const State& s){
        float dt=last<0?.12f:float(std::clamp(s.time-last,0.,.15));
        last=s.time;
        if(dt==0)return;
        float t=float(std::fmod(s.time,3600.0)),breeze=s.weather==Wind?s.weatherPower:0;
        auto wake=[&](float x,float z){
            float load=0;
            for(auto& a:s.pet)if(a.site==Inside){
                float dx=(a.x-x)/65,dz=(a.depth-z)/138;
                float near=bell(dx)*bell(dz);
                bool moving=a.action==Travel||a.action==Stride||a.action==Mount;
                load+=moving?-2*dx*near:.10f*near*std::sin(a.phase*tau);
            }
            return load;
        };
        for(int i=0;i<2;++i){
            float u=(.72f+.05f*i)*t-.8f*i;
            float gust=std::sin(u)+.41f*std::sin(2.3f*u);
            cloth[i].approach((1.55f+3.6f*breeze)*gust+3*wake(i?312:164,-160),dt,.61f,.66f);
        }
        mobile.approach((.14f+.22f*breeze)*std::sin(.93f*t)+.25f*wake(239,-154),dt,.49f,.37f);
        leaf.approach(wake(s.furniture[Plant].gx(),-50),dt,1.59f,.54f);
        lantern.approach(wake(101,-133),dt,.8f,.41f);
    }
};

void page(Solid& m,const State& s,float breeze,float push){
    float t=float(std::fmod(s.time,28.));
    float turn=step(t,1.4f,3.4f)*(1-step(t,15.4f,17.4f));
    // Head, spine and tail are a single closed sheet. Larger radii lag
    // a little behind the hinge during each turn.
    float speed=4*turn*(1-turn);
    float angle=.21f+(pi-.42f)*turn+std::clamp(push,-.13f,.13f);
    skin(m,18,15,{0xffefd0},[&](float a,float r){
        float u=std::cos(a),z=std::sin(a);
        float rad=21*r;
        float flutter=(.03f+.055f*breeze)*std::sin(t*2.6f-2*r);
        float theta=angle+r*r*(.36f*speed*(t<14?-1:1)+flutter);
        float b=.39f*squircle(u,.24f);
        return V{228+rad*std::cos(theta)+b*std::sin(theta),
                 345-rad*std::sin(theta)+b*std::cos(theta),
                 -188+12.7f*squircle(z,.29f)};
    });
}
void mobile(Solid& m,const Palette& p,float t,float angle){
    V hinge{238,46,-177};
    V centre=hinge+rotateZ({0,19,0},.42f*angle);
    m.rod(hinge,centre,1.08f,{brass},7);
    auto at=[&](float side){
        return centre+rotate({27*side,0,0},{0,.4f*angle,.45f*angle});
    };
    m.rod(at(-1),at(1),1.1f,{brass},8);
    for(int i:{-1,0,1}){
        V end=at(float(i));
        float weight=i==0?30.f:i<0?18.f:22.f;
        float d=.10f*std::sin(1.43f*t+.61f*i)-.42f*angle;
        V tip=end+rotateZ({0,weight,0},d);
        m.rod(end,tip, .66f,{brass},7);
        if(i==0){
            arch(m,20,{gold,1,Satin},[&](float u){
                float a=1.09f+4.15f*u;
                float r=4.1f*std::sin(pi*u);
                return Rib{tip+rotateZ({8*std::cos(a),10*std::sin(a),0},.4f+d),r,r};
            });
        }else if(i<0){
            m.ellipsoid(tip,{6.3f,7.2f,6.3f},{p.quilt,1,Satin},{0,0,d},16,9);
            petal(m,tip+V{0,-5,0},tip+V{8,-11,0},2.1f,1,p.leaf);
        }else{
            // A coral bell with a soft fluted rim balances the plum.
            skin(m,32,12,{p.accent,1,Satin},[&](float a,float v){
                float r=6.55f*std::sin(v*pi*.57f);
                float ripple=.7f*std::cos(7*a)*v*v;
                return tip+rotateZ({r*std::cos(a),-7+9*v+ripple,r*std::sin(a)},d);
            });
            m.ellipsoid(tip+V{-2*d,3,0},{2.45f,2.65f,2.45f},{gold,1,Satin},{},12,8);
            m.ellipsoid(tip+V{0,-7,0},{2,2,2},{brass},{},12,6);
        }
    }
}

// Dynamic details are rebuilt independently from the loft and furniture.
void ambient(Solid& m,const State& s,const MotionResponse& r,const Room::Feedback& motion){
    float tap=motion.impulse();
    auto& p=themes[std::clamp(s.prefs.theme,0,2)];
    float t=float(std::fmod(s.time,3600.));
    float breeze=s.weather==Wind?s.weatherPower:0;

    float strength=1+1.3f*breeze;
    bool night=s.phase==Midnight;
    float pulse=.5f+.5f*std::sin(.93f*t-.26f);
    size_t start=m.vertices.size();
    page(m,s,breeze,.13f*motion.drag+.09f*motion.drop+.14f*tap*motion.influence(228,345,-188,37));
    auto back=m.vertices.size();
    float tip=0;
    for(int actor=0;actor<2;actor++){
        const auto& a=s.pet[actor];
        if(a.site!=Inside)continue;
        float tug=a.action==PickUp||a.action==PutAway?std::sin(a.phase*tau)*a.weight:0;
        tip+=(actor?1.f:-1.f)*(.093f+.095f*tug);
    }
    mobile(m,p,t,r.mobile.pos+tip+.36f*motion.drag+.37f*tap*motion.influence(229,55,-170,88));
    auto backEnd=m.vertices.size();
    auto pendant=m.vertices.size();
    float angle=(.108f*std::sin(1.58f*t)+.031f*std::sin(2.2f*t))*strength+
                .11f*r.lantern.pos-.19f*motion.drag+.39f*tap*motion.influence(59,72,-160,34);
    V hinge={0,-55,0},fruit=hinge+rotateZ({0,55,0},angle);
    m.rod(hinge,fruit,1.25f,{brass});
    star(m,fruit,16,.11f+angle,{night?blend(0xffbf67,0xffe7a2,pulse):gold,1,Glow});
    move(m,pendant,{59,72,-160},{});
    auto plant=m.vertices.size();
    float reaction=activity(s,Plant)*.65f+r.leaf.pos*1.25f+1.52f*motion.drag;
    V base={0,-23,-1};
    auto leaf=[&](V tip,float k,float delay,float width,float bend,RGB24 dye){
        float phase=1.72f*t-delay;
        float sweep=.064f*std::sin(phase)*strength+.024f*std::sin(3.05f*t-delay)+.13f*reaction;
        petal(m,base,base+rotateZ(tip-base,sweep*k),width,bend,dye);
    };
    leaf({-20,-60,7},.86f,.9f,9,3.3f,p.deep);
    leaf({7,-74,-3},1,.24f,12.4f,-6,p.leaf);
    leaf({20,-53,9},1.2f,.55f,9,-3,blend(p.sofa,p.deep,.51f));
    auto& k=s.keepsakes;
    float unfurl=k.watered?1.f:0.f;
    for(auto& a:s.pet)if(a.site==Inside&&a.action==TendPlant)
        unfurl=std::max(unfurl,step(a.phase,.38f,.95f));
    if(unfurl>.001f){
        leaf({3+20*unfurl,-34-29*unfurl,-7},.94f,.42f,1+6*unfurl,-3.6f,p.leaf);
        if(k.watered&&s.lastDay>k.watered){
            float open=k.carers==3?step(k.flourish,.31f,1.84f):0;
            V bud={-8+1.9f*std::sin(1.61f*t)+reaction*2,-74,7};
            m.rod(base,bud,1.25f,{p.deep},7);
            for(int j=0;j<5;++j){
                float theta=j*tau/5;
                V offset=rotateZ({0,-1.72f-4.28f*open,0},theta);
                m.ellipsoid(bud+offset,{2+1.44f*open,3+2.61f*open,2.65f},{blend(0xe79691,0xffe2cf,open)},{0,0,theta},10,6);
            }
            m.ellipsoid(bud+V{0,0,2.6f},{2.54f,2.54f,2},{gold},{},10,6);
        }
    }
    move(m,plant,{s.furniture[Plant].gx(),412,-50},{});
    float warm=std::min(1.f,(night?.32f:.18f)+pulse*(night?.60f:.23f)+activity(s,Lamp)*.7f);
    float sway=.1f*std::sin(t*1.97f)*strength+.085f*r.leaf.pos;
    star(m,{s.furniture[Lamp].gx(),370,anchorDepth(Lamp)+1},14,sway,{blend(0xefae50,0xfff9c2,warm),1,Glow});
    for(size_t i=start;i<m.vertices.size();++i){
        auto& v=m.vertices[i];
        if(v.mat.finish!=Glow)v.mat.rgb=shade(s.phase,v.mat.rgb);
    } 
    // Two recessed chimes above the slots echo the owner and ring
    // in response to actual withdrawals and returns, not a repeating loop.
    for(int owner:{0,1}){
        auto& a=s.pet[owner];
        float force=0;
        if(a.site==Inside&&a.furniture==Shelf&&(a.action==PickUp||a.action==PutAway)){
            float u=std::max(0.f,a.phase-.42f);
            force=(owner?-.56f:.56f)*std::sin(u*34)*std::exp(-6*u);
        }
        float x=s.furniture[Shelf].gx()+(owner?11:-11);
        V pin{x,185,-146};
        force+=(-.4f-owner*.08f)*motion.drag+tap*motion.influence(x,205,-146,36)*.74f;
        V end=pin+rotateZ({0,owner?27.f:18.f,0},force);
        m.rod(pin,end,.72f,{brass},7);
        hoop(m,pin,2,2,.81f,{brass});
        if(owner){
            vase(m,end+V{0,4,0},6,2,8,{p.accent});
            m.ellipsoid(end+V{0,5,0},{1.95f,2.45f,2.f},{gold,1,Satin},{},11,7);
        }else{
            m.ellipsoid(end,{5.2f,6.3f,5.2f},{p.quilt,1,Satin},{},16,10);
            petal(m,end+V{0,-4,0},end+V{6,-10,0},2,1,p.leaf);
        }
    }
    for(auto j=back;j<backEnd;++j)m.vertices[j].mat.rgb|=1u<<24;
    for(auto j=pendant;j<plant;++j)m.vertices[j].mat.rgb|=1u<<24;
}

} // namespace
struct Room::Cache {
    Solid part;
    struct MeshCache { int key=-1;float x=-1;Solid shape;std::vector<Loose> parts; };
    std::array<MeshCache,FurnCount> models;
    MeshCache quilt,cloth;
    MotionResponse response;
    keepsakes::Knobs knobs;
    size_t firstRigid=0,endRigid=0;
    size_t firstSky=0,endSky=0;
};
void Room::shell(Solid& out,const State& s){
    out.clear();objectLayer(out,s);
}
static void appendSolid(Solid& dst,const Solid& src){
    uint32_t first=uint32_t(dst.vertices.size());
    dst.vertices.insert(dst.vertices.end(),src.vertices.begin(),src.vertices.end());
    for(auto k:src.indices)dst.indices.push_back(first+k);
}
void Room::model(Solid& out,const State& s,bool foreground){
    out.clear();
    auto& p=themes[std::clamp(s.prefs.theme,0,2)];
    if(foreground){
        float folds[2]{};
        for(int i=0;i<2;++i){
            auto& a=s.pet[i];
            if(a.site==Inside&&a.furniture==Bed&&a.action==Sleep)folds[i]=step(a.weight,.06f,.98f);
        }
        {
            auto& cached=data->quilt;
            int key=int(32*folds[0]+.5f)+33*(int(32*folds[1]+.5f)+33*(s.prefs.theme+3*int(s.phase)));
            if(cached.key!=key||cached.x!=s.furniture[Bed].gx()){
                auto& shape=cached.shape;shape.clear();
                blanket(shape,p,folds[0],folds[1]);
                move(shape,0,{s.furniture[Bed].gx(),178,-111},{});
                for(auto& v:shape.vertices)v.mat.rgb=shade(s.phase,v.mat.rgb);
                cached.key=key;cached.x=s.furniture[Bed].gx();
            }
            appendSolid(out,cached.shape);
        }
        for(auto& a:s.pet)if(a.site==Inside&&a.toy>=0&&a.toy<ToyCount&&a.toyScale>.002f){
            toy(data->part,a.toy,float(s.time),a.action==SpinTop+a.toy?a.phase:0);
            auto first=out.vertices.size();
            out.vertices.insert(out.vertices.end(),data->part.vertices.begin(),data->part.vertices.end());
            for(auto k:data->part.indices)out.indices.push_back(uint32_t(first)+k);
            move(out,first,{a.toyX,a.propY,a.propZ},{0,0,a.toyAngle*pi/180},.27f*a.toyScale);
            for(auto v=first;v<out.vertices.size();++v){
                auto& mat=out.vertices[v].mat;
                if(mat.finish!=Glow)mat.rgb=shade(s.phase,mat.rgb);
            }
        }
        return;
    }
    std::array<int,FurnCount> missing{};
    for(auto& a:s.pet)if(a.site==Inside&&a.toy>=0&&a.toy<ToyCount)missing[toyStorage(a.toy)]|=1<<a.toy;
    for(auto& corner:s.keepsakes.spot)if(corner.toy>=0){
        int item=corner.toy;
        missing[toyStorage(item)]|=1<<item;
        if(s.pet[0].toy==item||s.pet[1].toy==item)continue;
        toy(data->part,item,0,0);
        auto start=out.vertices.size();
        appendSolid(out,data->part);
        auto position=toyHome(s,item);
        move(out,start,{position.x,412+position.y-s.furniture[Rug].y(),space::rackDepth(s,item)}, {},
            .27f*space::sizeAtRest(item));
        for(auto j=start;j<out.vertices.size();++j){
            auto& mat=out.vertices[j].mat;
            if(mat.finish!=Glow)mat.rgb=shade(s.phase,mat.rgb);
        }
    }
    for(int i=0;i<FurnCount;++i){
        if(i==Rug)continue;
        int load=i==Plant||i==Lamp?0:int(std::round(16*activity(s,i)));
        int second=i==Sofa?int(std::round(16*seatLoad(s,1))):0;
        int key=missing[i]+4096*(load+17*(second+17*(s.prefs.theme+3*int(s.phase))));
        auto& cached=data->models[i];
        if(cached.key!=key||cached.x!=s.furniture[i].gx()){
            cached.key=key;cached.x=s.furniture[i].gx();
            auto& shape=cached.shape;shape.clear();
            sculptFurniture(shape,p,s,i);
            cached.parts.clear();
            if(i==Shelf||i==Chest||i==Desk)contents(shape,data->part,s,i,cached.parts);

        }
        size_t start=out.vertices.size();
        appendSolid(out,cached.shape);
        // Keep furniture feet planted. Fabrics shear gently, loose objects
        // rock independently around the contact with their shelf or basket.
        if(std::abs(feedback.drag)+std::abs(feedback.drop)>.001f){
            bool soft=i==Bed||i==Sofa||i==Cushion||i==Pouf;
            if(soft||i==Plant||i==Lamp){
                const float base=baseHeight(i);
                for(auto j=start;j<out.vertices.size();++j){
                    auto& v=out.vertices[j].p;
                    float factor=step(base-v.y,0,soft?22.f:55.f);
                    v.x+=feedback.drag*(soft?2.6f:1.7f)*factor;
                    if(soft)v.y+=1.35f*feedback.drop*factor;
                }
            }
            for(auto& item:cached.parts){
                float turn=(.074f+.043f*std::sin(item.pivot.x))*feedback.drag;
                for(auto j=start+item.first;j<start+item.end;++j){
                    auto& v=out.vertices[j];v.p=item.pivot+rotateZ(v.p-item.pivot,turn);
                    v.n=rotateZ(v.n,-turn);
                }
            }
        }
    }
    auto& r=data->response;r.update(s);
    auto& cloth=data->cloth;
    int key=s.prefs.theme+3*int(s.phase);
    if(cloth.key!=key){
        cloth.shape.clear();drapes(cloth.shape,p);
        for(auto& v:cloth.shape.vertices)v.mat.rgb=shade(s.phase,v.mat.rgb);
        cloth.key=key;
    }
    auto first=out.vertices.size();
    appendSolid(out,cloth.shape);
    // The gathered edge of each drape catches a little of the sky. A gust
    // lifts light from the moving folds, a passing star grazes one at a time.
    const auto cue=weatherCue(s);
    const auto sky=glazing::light(s);
    const bool glint=s.weather==Shooting||s.weather==Fireflies;
    const RGB24 reflection=glint?0xffe6a8:s.weather==Moonlight?0xccd3fc:
                           s.weather==Rainbow?0xffeca4:blend(sky.zenith,sky.horizon,.34f);
    const float overcast=s.weather==Rain?.32f:s.weather==world::Snow?.25f:.16f;
    const float wash=s.weather==Clear?0:overcast*std::clamp(s.weatherPower,0.f,1.f);
    for(size_t j=first;j<out.vertices.size();++j){
        auto& v=out.vertices[j];
        float u=std::max(0.f,(v.p.y-117.f)/165);
        float x=r.cloth[v.p.x>238].pos+12*feedback.drag;
        float z=std::abs(x)*.65f;
        v.p.x+=x*u*u;v.p.z+=z*u*u;
        v.n.y-=(v.n.x*x+v.n.z*z)*(2*u/165);
        if(wash>0){
            float ray=step(std::abs(v.p.x-238),114,58);
            float f=std::max(.16f,1-std::abs(v.p.y-166.5f-cue.v*92)/134.f);
            float light=glint?.21f+1.37f*cue.strength*f*(1+(v.p.x>238?cue.u:-cue.u)):.68f+.32f*f;
            v.mat.rgb=blend(v.mat.rgb,reflection,wash*ray*light);
        }
    }
    cube::section(out,first,1);
    data->firstSky=out.vertices.size();
    glazing::render(out,s);
    data->endSky=out.vertices.size();
    ambient(out,s,r,feedback);
    data->firstRigid=out.vertices.size();
    keepsakes::domestic(out,s,feedback,data->knobs);
    data->endRigid=out.vertices.size();
    const size_t additions=out.vertices.size();
    workshop::display(out,s,feedback);
    for(auto i=additions;i<out.vertices.size();++i){
        auto& mat=out.vertices[i].mat;
        if(mat.finish!=Glow)mat.rgb=(mat.rgb&0xff000000u)|shade(s.phase,mat.rgb&0xffffffu);
    }
}

// Ray/triangle picking is paid once on button release. Match the wall
// cutaway in props.hlsl, including rear and ceiling views.
bool Room::tap(const State& s,float px,float py,const Solid& fixed,const Solid& live,const Solid& front){
    NestCamera c(s);
    float x=(px-216)/c.k,y=(py-216)/c.k;
    auto unproject=[&](float depth){
        float k=1-c.p*depth,z=c.sy*y*k+c.cy*depth;
        return V{216+c.c*x*k-c.d*z,216+c.cy*y*k-c.sy*depth,c.d*x*k+c.c*z};
    };
    V origin=unproject(0),direction=(unproject(256)-origin)/256,hit{};
    float best=-540;
    float facing=c.c*c.cy,side=c.d*c.cy,head=.23f*(1-c.cy);
    float cut[]={-100,421-425*step(facing+head,-.18f,.04f),421-425*step(-side+head,.008f,.17f),
        421-425*step(side+head,.008f,.17f),-100,-100,421-425*step(-facing+head,-.18f,.04f)};
    for(const auto mesh:{&fixed,&live,&front}){
        for(size_t j=0;j+2<mesh->indices.size();j+=3){
            // A tap hits the physical pane or a mullion, not a distant cloud.
            if(mesh==&live&&mesh->indices[j]>=data->firstSky&&mesh->indices[j]<data->endSky)continue;
            const auto& v=mesh->vertices[mesh->indices[j]];
            auto group=v.mat.rgb>>24;
            if(v.mat.alpha<.15f||(group==4&&facing<.987f))continue;
            V a=v.p,b=mesh->vertices[mesh->indices[j+1]].p-a,d=mesh->vertices[mesh->indices[j+2]].p-a;
            V h=cross(direction,d);float det=dot(b,h);
            if(std::abs(det)<.00001f)continue;
            V r=origin-a;float u=dot(r,h)/det;
            if(u<0||u>1)continue;
            V q=cross(r,b);float w=dot(direction,q)/det;
            if(w<0||u+w>1)continue;
            float z=dot(d,q)/det;
            if(z<=best)continue;
            V p=origin+direction*z;
            if(group<7&&p.y<cut[group])continue;
            if(group==5&&p.z>218-18*step(facing,.987f,1))continue;
            hit=p;best=z;
        }
    }
    if(best<=-540)return false;
    data->knobs.tap(hit);feedback.station=data->knobs.station;
    feedback.x=hit.x;feedback.y=hit.y;feedback.z=hit.z;
    feedback.c=c.c;feedback.d=c.d;feedback.cy=c.cy;feedback.sy=c.sy;
    feedback.age=0;++feedback.clicks;
    return true;
}
void Room::respond(Solid& live,Solid& front)const{
    if(!feedback.active())return;
    auto& tap=feedback;
    const float impulse=tap.impulse();
    // Dimple the surface towards the object. A warm reflected highlight
    // expands from the point of contact and disappears with the rebound.
    for(auto m:{&live,&front})for(size_t i=0;i<m->vertices.size();++i){
        if(m==&live&&((i>=data->firstSky&&i<data->endSky)||(i>=data->firstRigid&&i<data->endRigid)))continue;
        auto& v=m->vertices[i];
        float w=tap.influence(v.p.x,v.p.y,v.p.z,34);
        if(w<=0)continue;
        float weight=w*w*impulse;
        v.p.y+=5.4f*weight;v.p.x-=1.85f*weight;
        auto& rgb=v.mat.rgb;
        rgb=(rgb&0xff000000)|blend(rgb,0xffe7bd,.64f*std::abs(weight));
    }
    float t=step(tap.age,0,.47f);
    float size=2.9f*std::sin(pi*std::sqrt(t));
    if(size>.05f)for(int j=0;j<3;++j){
        V offset=rotateZ({0,-7-13*t,0},(j-1)*.87f);
        const float depth=offset.y*tap.sy+6*tap.cy;
        V center={tap.x+tap.c*offset.x-tap.d*depth,tap.y+offset.y*tap.cy-6*tap.sy,
                  tap.z+tap.d*offset.x+tap.c*depth};
        front.ellipsoid(center,{size*.63f,size,size*.63f},{j==1?0xffedaaU:0xffd5b0U,1,Glow},{0,0,(j-1)*.87f},10,7);
    }
}

Room::Room():data(std::make_unique<Cache>()){}
Room::~Room()=default;
void Room::discard(){data=std::make_unique<Cache>();}
} // namespace prune::world

