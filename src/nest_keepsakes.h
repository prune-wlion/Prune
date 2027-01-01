#pragma once
#include "nest_cube.h"
#include "room.h"
#include "world_life.h"

namespace prune::world::keepsakes {
using namespace sculpt;
using Solid=sculpt::Mesh;
using Color=uint32_t;
constexpr Color milk=0xffefcd, maple=0xe1a269, toast=0xb66b4c, walnut=0x894c46,
    brass=0xe8b35c, sage=0x649480, mist=0xa7c8ae, dusk=0x6e5377, tea=0xb65a5f, rose=0xe78183;
inline void place(Solid& m,size_t first,V pivot,float yaw=0,float roll=0,float scale=1){
    const V tilt{0,yaw,0};
    for(size_t i=first;i<m.vertices.size();++i){
        auto& v=m.vertices[i];
        v.p=pivot+rotate(rotateZ(v.p,roll),tilt)*scale;
        v.n=rotate(rotateZ(v.n,roll),tilt);
    }
}
inline void finishPart(Solid& m,size_t first,const State& s,unsigned section){
    for(size_t i=first;i<m.vertices.size();++i){
        auto& v=m.vertices[i];
        if(v.mat.finish!=Glow)v.mat.rgb=finish::mix(v.mat.rgb,finish::hour(s.phase,v.mat.rgb),.72f);
        v.mat.rgb|=section<<24;
    }
}
inline void dab(Solid& m,V center,V radii,Color color,float roll=0,Finish finish=Matte){
    m.ellipsoid(center,radii,{color,1,finish},{0,0,roll},12,7);
}
inline void ring(Solid& m,V center,float x,float y,float radius,Color color,int slices=24){
    std::vector<V> line;
    for(int j=0;j<=slices;++j){
        float a=j*tau/slices;
        line.push_back(center+V{x*std::cos(a),y*std::sin(a),0});
    }
    m.tube(line,radius,{color},7);
}
// Two cameos carved from a single front relief. The octopus has a fluted
// edge, the little plum its own leaf and pale eyes. No separate body parts.
inline void cameo(Solid& m,V center,bool zy,float scale,float turn){
    auto start=m.vertices.size();
    if(!zy){
        m.ellipsoid({0,0,0},{11,12.8f,3.1f},{0x67375d},{},22,12);
        dab(m,{3,-12,1},{5.2f,2.4f,1.3f},sage,-.63f);
        dab(m,{-4,-8,2},{2.2f,.84f,.6f},0xb789a6,-.48f);
    }else{
        constexpr int n=32;
        for(int j=0;j<=9;++j)for(int i=0;i<n;++i){
            float a=tau*i/n,y=-std::cos(pi*j/9),r=std::sin(pi*j/9);
            float x=std::sin(a)*r,z=std::cos(a)*r;
            float hem=step(y,.14f,.79f)*1.42f*std::cos(4*pi*x);
            auto k=m.add({12.7f*x*(1+.17f*y),10.6f*y+hem,3.2f*z},unit({x*.41f,y*.38f,z}),{rose});
            if(j){auto l=i?k-1:k+n-1;m.quad(l-n,k-n,k,l);}
        }
        dab(m,{4,-6,2.5f},{1.8f,1.3f,.8f},tea,.38f);
    }
    for(float d:{-1.f,1.f})dab(m,{3.9f*d,-.5f,3.1f},{1.27f,2.24f,.68f},zy?0x592c4b:milk);
    place(m,start,center,0,turn,scale);
}
inline void portrait(Solid& m,V center,unsigned mode,float scale,float tilt){
    auto start=m.vertices.size();
    m.tube({{-23,-19,1},{0,-35,1},{23,-19,1}},1.08f,{walnut},7);
    dab(m,{0,-35,2},{2.4f,2.4f,2.5f},brass);
    m.ellipsoid({0,0,1},{35,26,3},{toast},{},40,10);
    ring(m,{0,0,2.5f},33,24,2.5f,maple,42);
    ring(m,{0,0,3.5f},30,21,1.1f,brass,42);
    m.ellipsoid({0,0,3.4f},{30,21,1.36f},{0xffddb4},{},36,10);
    if(mode==2){
        cameo(m,{-10,1,5},false,.94f,.10f);
        cameo(m,{10,2,5},true,.87f,-.13f);
    }else cameo(m,{0,1,5},mode==1,1.17f,tilt);
    place(m,start,center,0,tilt,scale);
}
inline void sprig(Solid& m,V root,float size,float angle,Color a,Color b){
    auto first=m.vertices.size();
    m.tube({{0,0,0},{-1,-8,0},{3,-20,0}},.79f,{a},6);
    dab(m,{-5,-9,0},{3.5f,6.8f,.82f},a,-.83f);
    dab(m,{5.3f,-13,0},{3.8f,6.7f,.84f},b,.87f);
    dab(m,{3,-20,0},{3.3f,5.6f,.78f},a,.19f);
    place(m,first,root,0,angle,size);
}
inline void botanical(Solid& m,V center,float scale,float tilt){
    auto start=m.vertices.size();
    cube::block(m,{0,0,1},{19,24,2.1f},2,walnut);
    cube::block(m,{0,0,3},{16.5f,21.5f,1},.9f,milk);
    sprig(m,{-5,15,4.4f},1.05f,.25f,sage,mist);
    for(int i=0;i<5;++i){
        float a=tau*i/5;
        dab(m,V{1,-10,5}+rotateZ({0,-4,0},a),{2.67f,4,1},rose,a);
    }
    dab(m,{1,-10,6},{3,3,1.7f},brass);
    place(m,start,center,0,tilt,scale);
}
// The painted sky, three rolling ridges and the rising sun are separate
// layers set into a shallow timber shadow box.
inline void hills(Solid& m,V center,float scale,float tilt){
    auto first=m.vertices.size();
    cube::block(m,{0,0,1},{29,21,1.8f},1.7f,walnut);
    cube::block(m,{0,0,2.6f},{26.5f,18.5f,1.1f},1,0xf9d6ac);
    m.ellipsoid({7,-7,4},{7,7,1},{0xffa465},{},20,8);
    dab(m,{-11,-8,4},{7.5f,2.3f,.87f},milk);
    dab(m,{-10,-10,4},{3.4f,2.4f,.97f},milk);
    for(int layer=0;layer<3;++layer){
        Color ink=layer?layer==1?sage:0x426e72:mist;
        for(int i=0;i<=20;++i){
            float x=2.58f*i-25.8f;
            float crest=2+5*layer+5*std::sin(.083f*x-1.75f*layer);
            auto k=m.add({x,crest,4.4f+layer},{0,-.24f,.97f},{ink});
            m.add({x,18,4.4f+layer},{0,0,1},{ink});
            if(i)m.quad(k-2,k-1,k+1,k);
        }
    }
    for(float d:{-1.f,1.f}){
        cube::block(m,{d*27,0,4.6f},{1.68f,20,2.67f},1.4f,maple);
        cube::block(m,{0,d*19,4.6f},{28.8f,1.7f,2.67f},1.4f,maple);
    }
    place(m,first,center,0,tilt,scale);
}
inline void planter(Solid& m,V hook){
    auto start=m.vertices.size();
    for(float d:{-1.f,1.f})m.rod({0,0,0},{d*14,49,11},.9f,{maple},6);
    dab(m,{0,0,0},{3,3,3},brass);
    m.ellipsoid({0,50,12},{16,14,12},{rose},{},20,10);
    m.ellipsoid({0,43,12},{17,3.6f,13},{milk},{},18,8);
    sprig(m,{0,42,12},1.24f,-.33f,sage,mist);
    sprig(m,{8,43,12},.94f,.48f,mist,sage);
    std::vector<V> trail;
    for(int j=0;j<=21;++j){
        float u=j/21.f;
        V o{19*std::sin(std::min(1.f,3*u)*pi*.5f)+2.3f*std::sin(u*tau),
            41+46*u-7*std::sin(std::min(1.f,u*3.3f)*pi),17+3.1f*std::sin(pi*u)};
        trail.push_back(o);
        if(j%3==2){
            float side=j%2?-1.f:1.f;
            dab(m,o+V{side*3,3,0},{3.1f,6,2.2f},j%2?mist:sage,-.84f*side);
        }
    }
    m.tube(trail,1.02f,{sage},6);
    place(m,start,hook);
}
inline void letters(Solid& m,V root,float scale){
    auto start=m.vertices.size();
    cube::block(m,{0,0,4},{29,14,4},3,walnut);
    for(int j:{0,1}){
        auto first=m.vertices.size();
        cube::block(m,{0,0,0},{16.5f,11,1.25f},1,j?milk:mist);
        m.tube({{-15,-9,1.1f},{0,1,1.1f},{15,-9,1.1f}},.58f,{maple},6);
        dab(m,{0,1,1.5f},{3,3,1},tea);
        place(m,first,{j?7.f:-9.f,j?-12.f:-15.f,8+3.f*j},0,j?.08f:-.18f);
    }
    cube::block(m,{0,5,12},{29,10,3},3,maple);
    cube::block(m,{0,-3,14},{29,2.3f,2.2f},2,toast);
    for(int d:{-1,1}){
        dab(m,{d*23.f,4,15},{2,2,1},brass);
        cube::block(m,{d*27.f,4,7},{2,11,7},2,toast);
    }
    place(m,start,root,0,0,scale);
}
// Side-wall space has local +Z towards the room. Its entire contents
// follow the current hinge side and the physical cut used by the shader.
inline void sides(Solid& m,const State& s){
    for(bool right:{false,true}){
        bool entry=right==(doorFor(s).x>216);
        float sign=right?1.f:-1.f;
        auto start=m.vertices.size();
        auto wash=finish::palette(s);
        Color leaf=finish::mix(wash.cream,wash.painted,.52f);
        Color light=finish::mix(wash.cream,wash.painted,.34f);
        // Pairs of leaves pressed into the upper plaster. Leave space
        // around the clock, the brass lamp and the miniature gallery.
        for(int j=-3;j<=3;++j)for(int k=0;k<4;++k){
            float z=52.f*j+(k%2?17:0),y=59+62.f*k;
            if(!entry&&std::abs(z-35)<65&&y<198)continue;
            auto leafStart=m.vertices.size();
            sprig(m,{sign*z,y,.31f},.45f,(k+j)%2?.45f:-.5f,leaf,light);
            for(auto k=leafStart;k<m.vertices.size();++k)m.vertices[k].mat.finish=Contact;
        }
        if(entry){
            portrait(m,{-sign*43,114,1},2,1.52f,-.05f);
            hills(m,{-sign*124,72,.55f},.95f,.073f);
            letters(m,{sign*134,221,.3f},1.15f);
            // Key-hooks project straight from the tray. Fobs swing independently.
            for(float u:{-15.f,14.f})m.rod({sign*134+u,234,9},{sign*134+u,234,22},1.83f,{brass},8);
            // The smaller portrait hangs between the shelf and crown.
            botanical(m,{sign*94,85,0},.95f,-.082f);
        }else{
            hills(m,{-sign*70,100,.6f},1.35f,-.065f);
            planter(m,{sign*114,54,4});
            // A pocket scarf looped over the fixed model-boat shelf.
            cube::block(m,{sign*62,279,47},{10,2.1f,8},1.94f,rose);
            cube::block(m,{sign*62,297,56},{10,19,2.4f},2.3f,rose);
            for(float y:{305.f,311.f})cube::block(m,{sign*62,y,58},{10,1.35f,1},.94f,milk);
            for(int i=-2;i<=2;++i)m.rod({sign*62+4*i,314,56},{sign*62+4*i,321,56},1.23f,{rose},6);
        }
        place(m,start,{right?416.75f:15.25f,0,0},-sign*pi*.5f);
        finishPart(m,start,s,right?3:2);
    }
}

// Shallow pantry shelves stop well above the occupants and the desk.
// Local coordinates look directly into the circular window wall.
inline void pantry(Solid& m,const State& s){
    auto start=m.vertices.size();
    for(float x:{-65.f,65.f}){
        cube::block(m,{x,-20,14},{4.3f,25,15.5f},4,toast);
        m.rod({x,18,0},{x,3,25},2.63f,{walnut});
    }
    cube::block(m,{0,-20,2},{64,20,2},2,walnut);
    cube::block(m,{0,0,16},{73,4.2f,17},4,maple);
    cube::block(m,{0,-44,14},{72,3,16},3,maple);
    cube::block(m,{5,-21,13},{3,19,13},3,toast);
    // Folded linens, each with a pale return at its near end.
    for(int i=0;i<3;++i){
        float x=33.f-2*(i%2),y=-8.f-8*i;
        Color dye=i==0?sage:i==1?milk:rose;
        cube::block(m,{x,y,17},{21,4.35f,12},4,dye);
        cube::block(m,{x+12,y,29},{2,4,.75f},.7f,i==1?mist:milk);
    }
    for(int i=0;i<2;++i){
        float x=-46+27.f*i;
        Color dye=i?tea:brass;
        dab(m,{x,-15,18},{11,11.8f,10},dye);
        cube::block(m,{x,-22,18},{10.5f,5,10.5f},4, milk);
        cube::block(m,{x,-27,18},{10.1f,2.7f,10.1f},2.6f, i?rose:sage);
        dab(m,{x,-16,28},{4.7f,4.7f,1.4f},milk);
    }
    place(m,start,{232,337,202},pi);
    // Two framed studies to the sides of the porthole.
    auto first=m.vertices.size();
    botanical(m,{0,0,0},1.19f,.11f);
    place(m,first,{84,158,202},pi);
    first=m.vertices.size();
    hills(m,{0,0,0},1.1f,-.09f);
    place(m,first,{355,95,202},pi);
    finishPart(m,start,s,6);
}
inline void radio(Solid& m){
    // Enamel picnic radio under the loft. Its brass tuning knob is live.
    auto start=m.vertices.size();
    for(float x:{-16.f,16.f})cube::block(m,{x,-2,0},{4,2,7},1.7f,walnut);
    ring(m,{0,-30,-1},17,13,2.24f,toast);
    cube::block(m,{0,-18,0},{25,15,11},8,sage);
    cube::block(m,{0,-18,10.2f},{22.8f,12.7f,2},2,mist);
    dab(m,{-9,-18,12},{10,10,1},walnut);
    ring(m,{-9,-18,13},10,10,1.14f,brass);
    for(int i=-2;i<=2;++i){
        float h=std::sqrt(93.f-10*i*i);
        m.rod({-9-h,-18+3.f*i,13.4f},{-9+h,-18+3.f*i,13.4f},.7f,{maple},6);
    }
    cube::block(m,{11,-24,12.54f},{8.6f,2.8f,1},1,walnut);
    for(int j=0;j<5;++j){
        float x=5.f+3.1f*j;
        m.rod({x,-25,13.5f},{x,-23,13.5f},.52f,{milk},6);
    }
    place(m,start,{119,267,-97});
}
// A story stamp appears on each card when either resident has made
// the corresponding memory. Cards are pegged to a real suspended cord.
constexpr int memory[]={Find,Stargaze,Reunion,Sunrise,Peace};
inline V pin(int j){
    return {184+28.f*j,290+9*std::sin(j*pi*.25f),-180};
}
inline void line(Solid& m){
    auto end=pin(4);
    for(auto o:{pin(0),end}){
        m.rod({o.x,o.y,-213},o,1.2f,{brass},8);
        dab(m,o,{2.5f,2.5f,2.5f},maple);
    }
    m.tube({pin(0),pin(1),pin(2),pin(3),end},.83f,{toast},6);
}
inline void prints(Solid& m,const State& s,const Room::Feedback& tap,float t,float breeze){
    constexpr Color dyes[]={sage,dusk,rose,brass,tea};
    auto start=m.vertices.size();
    for(int j=0;j<5;++j){
        auto o=pin(j);
        float touch=tap.impulse()*tap.influence(o.x,o.y+10,o.z+1,25);
        float angle=.12f*std::sin(3.6f*j+1.3f)+.49f*touch+.23f*tap.drag;
        float lift=.08f+(.047f+.21f*breeze)*std::sin(1.63f*t+j*.56f);
        auto first=m.vertices.size();
        cube::block(m,{0,10,0},{10.5f,11.6f,.54f},.49f,milk);
        cube::block(m,{0,8.9f,.56f},{8.7f,8.6f,.26f},.24f,dyes[j]);
        // Small raised silhouettes on coloured card stock.
        if(j==0||j==2){
            bool pink=j==2;
            dab(m,{0,10,1},{5.5f,pink?4.9f:6.f,1.3f},pink?0xffb4a2:0x683458);
            if(!pink)dab(m,{2,4,1.75f},{3,1.63f,.8f},mist,-.56f);
            for(float x:{-1.8f,1.8f})dab(m,{x,10,2.27f},{.85f,1.3f,.5f},pink?walnut:milk);
        }else{
            dab(m,{-2,8,1},{4,4,.8f},milk);
            if(j==1)dab(m,{0,7,1.5f},{3.7f,3.8f,.8f},dusk);
            dab(m,{2,14,1},{6.7f,2.8f,.8f},j==3?sage:mist,.07f);
        }
        m.rod({0,-2,1.4f},{0,3,1.4f},1.55f,{maple},6);
        if(j==1){
            float sprout[2]{};
            for(int i:{0,1}){
                auto& k=s.keepsakes;
                float f=(k.party&(1<<i))?1.f:step(k.ceremony[i],.14f,.81f);
                sprout[i]=f;
                if(f>.004f){
                    float release=std::sin(f*pi);
                    dab(m,{9+(i?3.f:-3.f)*f+release*(i?5.f:-6.f),3+17*(1-f),2.6f+2*release},
                        {3.72f*f,1.86f*f,1.06f*f},i?sage:mist,(i?-.56f:.56f)*f);
                }
            }
            float bloom=step(std::min(sprout[0],sprout[1]),.46f,1.f);
            if(bloom>.01f){
                for(int j=0;j<5;++j){
                    float a=tau*j/5;
                    dab(m,{9+3.8f*bloom*std::sin(a),-.5f-3.8f*bloom*std::cos(a),3},
                        {2.56f*bloom,3*bloom,1.24f*bloom},j%2?0xffddb6:0xf4a09a,a);
                }
                dab(m,{9,-.5f,4.6f},{2.15f*bloom,2.15f*bloom,1.52f*bloom},0xffcb67);
            }
        }
        if(s.stories[memory[j]]){
            for(float side:{-1.f,1.f})
                dab(m,{5+side*1.3f,17.5f,1.7f},{1.7f,2.8f,1.3f},0xffcd65,side*.62f,Glow);
        }
        for(size_t k=first;k<m.vertices.size();++k){
            auto& v=m.vertices[k];
            v.p=o+rotateX(rotateZ(v.p,angle),lift);
            v.n=rotateX(rotateZ(v.n,angle),lift);
        }
    }
    finishPart(m,start,s,1);
}
inline void keys(Solid& m,const State& s,const Room::Feedback& tap,float t,float pull){
    bool right=doorFor(s).x>216;
    float dir=right?1.f:-1.f;
    auto start=m.vertices.size();
    for(float d:{-1.f,1.f}){
        V hook{216+dir*(200.75f-20),234,134+dir*(d<0?-15:14)};
        float amount=tap.influence(hook.x,hook.y+13,hook.z,30)*tap.impulse();
        float turn=(d*.79f+.17f)*amount+.21f*pull+.03f*std::sin(t*1.73f+d);
        auto first=m.vertices.size();
        ring(m,{0,5,0},5.2f,5.8f,1.2f,brass,16);
        if(d<0){
            m.rod({0,10,0},{0,29,0},1.74f,{brass},7);
            for(float y:{23.f,28.f})m.rod({0,y,0},{5,y,0},1.61f,{brass},7);
        }else{
            dab(m,{0,18,0},{7.5f,9,4},rose);
            dab(m,{3,10,2},{4,2,2},sage,-.6f);
        }
        place(m,first,hook,-dir*pi*.5f,turn);
    }
    finishPart(m,start,s,right?3:2);
}

// Tea tins and the kettle live on the top pantry shelf. The rounded
// handle, curved spout, cradle and board have their own depth.
inline void breakfast(Solid& m,const State& s){
    auto start=m.vertices.size();
    cube::block(m,{-41,-1,0},{20,1.8f,10.5f},1.7f,toast);
    m.ellipsoid({-41,-8,0},{16,8,9},{maple},{},20,11);
    for(int j=-1;j<=1;++j)
        m.ellipsoid({-41.f+j*7,-13.7f+1.2f*j*j,2.5f},{1.7f,1.8f,5.5f},{milk},{.27f,.47f,0},10,6);
    m.ellipsoid({0,-11,0},{14.2f,11.4f,11},{rose},{},24,12);
    ring(m,{13,-13,0},8,8,2.45f,rose);
    m.tube({{-10,-10,0},{-16,-13,0},{-20,-20,0},{-24,-21,0}},3.6f,{rose},10);
    dab(m,{0,-12,10.45f},{4,4,1.26f},milk);
    dab(m,{0,-12,11.66f},{1.87f,1.87f,1},brass);
    for(float x:{33.f,48.f}){
        cube::block(m,{x,-8,0},{6.5f,8.5f,7},4,x<38?sage:milk);
        cube::block(m,{x,-16.5f,0},{6.56f,2.3f,7},2,maple);
        dab(m,{x,-19,0},{2.5f,2.5f,2.5f},brass);
    }
    place(m,start,{232,290,186},pi);
    finishPart(m,start,s,6);
}
struct Knobs {
    unsigned station=0;
    bool dim=false;
    void tap(V hit){
        if(std::abs(hit.x-119)<26&&std::abs(hit.y-246)<22&&std::abs(hit.z+97)<19)
            station=(station+1)%4;
        if(std::abs(hit.x-106)<20&&std::abs(hit.y-210)<12&&std::abs(hit.z+126)<22)dim=!dim;
    }
};
inline void steam(Solid& m,V cup,float amount,float t){
    // Fine plumes with a wide, pale base and a dissolving tip. The
    // centreline is continuous as it drifts up from the mouth.
    for(int j=0;j<=9;++j){
        float u=j/9.f;
        float spread=u*u*amount;
        V center=cup+V{(2+4*spread)*std::sin(t*2.1f-5*u),-u*(13+amount*12),.8f*std::sin(t*1.8f-6*u)};
        float r=.62f+u*.65f;
        Material air{milk,(.37f+.43f*amount)*step(u,1,.25f),Glow};
        auto k=m.add(center-V{r,0,0},{0,0,1},air);
        m.add(center+V{r,0,0},{0,0,1},air);
        if(j)m.quad(k-2,k-1,k+1,k);
    }
}
inline void domestic(Solid& m,const State& s,const Room::Feedback& tap,const Knobs& knobs){
    float t=float(std::fmod(s.time,3600.));
    float breeze=s.weather==Wind?s.weatherPower:0;
    float swing=tap.impulse(),release=gate(tap.age,0,.18f,.29f,.73f);
    float welcome=0,listen=0,tea=0,tidy=0,quiet=0;
    for(auto& a:s.pet)if(a.site==Inside){
        float lift=std::sin(pi*a.phase)*a.weight;
        if(a.action==Beckon)welcome+=lift+.3f*std::sin(pi*a.phase);
        if(a.action==Listen||a.action==DrumBeat||a.action==Chime)listen+=std::sin(tau*3*a.phase)*lift;
        if(a.action==Lounge||a.action==Read||a.action==Comfort)tea+=lift;
        if(a.action==Sort||a.action==PutAway)tidy+=lift;
        if(a.action==Sleep)quiet=std::max(quiet,a.weight);
    }
    prints(m,s,tap,t,breeze);
    bool right=doorFor(s).x>216;
    float pull=tap.drag+welcome*std::sin(5*t)+2.4f*swing*tap.influence(right?402:30,215,134,52);
    keys(m,s,tap,t,pull);
    auto start=m.vertices.size();
    float turn=tap.influence(232,297,184,58)*swing;
    float hot=std::clamp(.85f*tea+release*tap.influence(232,288,184,64),0.f,1.f);
    dab(m,{232,269-4*turn-hot*3,186},{8.4f,2.8f,7.3f},milk,.28f*turn);
    dab(m,{232+1.5f*turn,265-4*turn-hot*3,186},{3.2f,3.3f,3.2f},brass);
    steam(m,{256,269,186},hot,t);
    finishPart(m,start,s,6);
    start=m.vertices.size();
    // The two drawers stop behind z=-155. Even with the 29-unit pad
    // around zy, the walkable floor starts one unit further forward.
    for(int d:{-1,1}){
        float x=242+d*30.5f;
        float touch=tap.influence(x,373,-168,39);
        float pull=std::min(1.f,tidy*.69f+release*touch);
        float z=-173+8*pull;
        cube::block(m,{x,373,z-10},{28,10,10},2.7f,toast);
        cube::block(m,{x,373,z},{28.3f,10.6f,3.65f},3.2f,maple);
        cube::block(m,{x,373,z+3.2f},{24.3f,7.7f,1.2f},1.14f,finish::mix(toast,maple,.52f));
        dab(m,{x,373,z+5.7f},{4.8f,3.6f,3.7f},brass,0,Satin);
    }
    for(auto cup:{V{262,337,-179},V{286,332,-186}}){
        float heat=std::clamp(.84f*tea+release*tap.influence(cup.x,cup.y,cup.z,23),0.f,1.f);
        steam(m,cup,heat,t+cup.x);
    }
    // The radio is a silent mechanical prop. The needle follows the
    // selector, and the residents' bell, shell and drum motions.
    constexpr Color lamps[]={milk,brass,rose,mist};
    float hit=tap.influence(119,247,-88,36);
    float station=std::clamp(float(knobs.station)+.51f*listen+.77f*swing*hit,-.26f,3.26f);
    float needle=124+4*station;
    m.rod({needle,241,-82},{needle,245,-82},1.09f,{lamps[knobs.station],1,Glow},7);
    dab(m,{130,255,-83},{6.1f,6.1f,3.5f},brass,0,Satin);
    V mark{130,255,-79.81f};
    m.rod(mark,mark+rotateZ({0,-4,0},station*1.45f-2.15f),.95f,{walnut},7);
    float pulse=.46f+.3f*std::sin(1.7f*t)+.24f*listen;
    dab(m,{115,247,-83},{1.65f,1.65f,1.45f},finish::mix(lamps[knobs.station],milk,pulse),0,Glow);
    Color glow=finish::mix(0xffd088,0xfff8bf,.65f+pulse*.29f);
    glow=finish::mix(glow,0xaf796c,knobs.dim?1.f:quiet*.57f);
    m.ellipsoid({106,211,-126},{10,9,10},{glow,1,Glow},{},20,10);
    finishPart(m,start,s,0);
}
} // namespace prune::world::keepsakes
