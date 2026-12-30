#pragma once
#include "nest_cube.h"
#include "room.h"

namespace prune::world::workshop {
using namespace sculpt;
using Pigment=uint32_t;
constexpr Pigment pearl=0xffebce,rose=0xe58a87,moss=0x739d86,grape=0x815884,
                  honey=0xf3b455,blue=0x6493aa,wood=0xb37259,slate=0x574365;
// Pivot lies on the supporting surface. +Z is the front of an object in local space.
struct Maker {
    sculpt::Mesh& m;
    V o;
    float scale=1,turn=0;
    V pt(V a)const{return o+rotateY(a*scale,turn);}
    void oval(V a,V radius,Pigment color,float angle=0,Finish finish=Matte){
        // Rotate the normals along with each piece when mounted on a side wall.
        size_t first=m.vertices.size();
        m.ellipsoid(pt(a),radius*scale,{color,1,finish},{0,0,angle},12,7);
        if(turn){
            V pivot=pt(a);
            for(size_t k=first;k<m.vertices.size();++k){
                auto& v=m.vertices[k];v.p=pivot+rotateY(v.p-pivot,turn);v.n=rotateY(v.n,turn);
            }
        }
    }
    void bead(V a,float r,Pigment col,Finish f=Matte){oval(a,{r,r,r},col,0,f);}
    void link(V a,V b,float radius,Pigment col){m.rod(pt(a),pt(b),radius*scale,{col},8);}
    void wheel(V a,float r,float thick,Pigment col){
        std::vector<V> curve;curve.reserve(21);
        for(int i=0;i<=20;++i)curve.push_back(pt(a+rotateZ({0,r,0},i*tau/20)));
        m.tube(curve,thick*scale,{col},6);
    }
};
// Permanent wind-up pieces. Nothing on the rug or the door's swept volume.
// All parts use the room's normal ray picker and depth material group.
inline void display(sculpt::Mesh& m,const State& s,const Room::Feedback& tap){
    const bool right=doorFor(s).x>216;
    float dx=right?-1.f:1.f;
    const V place[]={{209,269.5f,-181},{231,269.5f,-184},{253,269.5f,-182},
        {184,352.5f,-184},{135,239,184},{166,239,182},{225,239,184},{262,239,184},
        {216+dx*(-185),154,76},{216+dx*(-185),154,116}};
    auto start=m.vertices.size();
    cube::block(m,{216-dx*187,157,96},{15,3,42},2.6f,0xd6996d);
    cube::section(m,start,right?3:2);
    const float time=float(std::fmod(s.time,4096.));
    for(int i=0;i<10;++i){
        auto first=m.vertices.size();
        V o=place[i];
        Maker k{m,o,i<3?.83f:1.f,i<4?0.f:i<8?pi:dx*pi*.5f};
        float h=tap.influence(o.x,o.y-12,o.z,26)*tap.impulse();
        float drift=.065f*std::sin(time*(1.31f+i*.073f)+i*2.4f);
        float a=drift+.21f*tap.drag+.71f*h;
        // Wind and special light change the mechanism, including when nobody is playing.
        float wind=1+(s.weather==Wind?.75f*s.weatherPower:0);
        V pin={0,-16,0};
        k.oval({0,-2,0},{10,2,7},i%3?wood:moss);
        switch(i){
        case 0:{ // brass spindle and five silk sails
            k.link({0,-2,0},pin,1,wood);
            for(int j=0;j<5;++j){
                float v=wind*(.83f*std::sin(.73f*time)+.38f*std::sin(1.46f*time))+a*3+tau*j/5;
                k.oval(pin+rotateZ({0,-6,1},v),{3.35f,5.7f,1.3f},j%2?rose:pearl,v+.25f);
            }
            k.bead(pin+V{0,0,3},2.35f,honey);break;
        }
        case 1:{ // wobbling, weighted acorn
            V root={0,-3,0};float bend=.23f*std::sin(time*1.6f)+a;
            k.oval(root+rotateZ({0,-7,0},bend),{6,7.3f,6},honey,bend);
            k.oval(root+rotateZ({0,-11,0},bend),{7.2f,4,7},wood,bend);
            k.oval(root+rotateZ({3,-16,0},bend),{5,2,2},moss,bend-.42f);break;
        }
        case 2:{ // brass orbit, two satellites
            k.wheel({0,-13,0},10,1.15f,honey);
            float v=1.25f*std::sin(time*.71f)+a*3;
            V d=rotateZ({0,-8,0},v),center{0,-13,0};
            k.link(center-d,center+d,.68f,wood);
            k.bead(center,4.1f,grape);k.bead(center+d,2.9f,blue);k.bead(center-d,2.18f,rose);break;
        }
        case 3:{ // tabletop lighthouse and turning reflector
            k.oval({0,-10,0},{7,10,7},blue);
            k.oval({0,-17,0},{7.6f,2.2f,7.6f},pearl);
            k.oval({0,-21,0},{5,4.8f,5},honey,0,Glow);
            float v=std::sin(time*.96f)+a*2;
            k.bead({4*std::sin(v),-21,4*std::cos(v)},2,pearl,Glow);
            k.oval({0,-25,0},{7,3.2f,7},rose);break;
        }
        case 4:{ // wind-up bluebird
            V root={0,-10,0};float bob=a+.09f*std::sin(2.6f*time);
            k.oval(root,{10,8,7},blue,bob);
            V head=root+rotateZ({-6,-7,0},bob);
            k.bead(head,6,blue);k.bead(head+V{-1,-1,5},1,slate);
            k.oval(head+V{-5,1,0},{4,2,2},honey);
            k.oval(root+V{3,0,5},{7,4,2},pearl,-.55f+2*bob);break;
        }
        case 5:{ // bell flower, swinging clapper
            k.link({0,-3,0},{0,-26,0},1.3f,moss);
            V root={0,-27,0},center=root+rotateZ({0,7,2},a);
            k.oval(center,{7,6,6},rose,a);
            k.oval(root+rotateZ({0,11,2},a),{9,2.4f,8},pearl,a);
            k.bead(root+rotateZ({0,15,2},-a),2.64f,honey);break;
        }
        case 6:{ // miniature balance
            k.link({0,-3,0},pin,1.5f,wood);
            V v=rotateZ({11,0,0},a+.16f*std::sin(1.63f*time));
            k.link(pin-v,pin+v,1.3f,honey);k.bead(pin,2.7f,wood);
            for(int d:{-1,1})k.bead(pin+d*v,4.3f,d>0?grape:rose);
            break;
        }
        case 7:{ // folded fan
            for(int j=-3;j<=3;++j){
                float turn=j*(.25f+.74f*drift+.09f*h);
                k.oval(V{0,-4,0}+rotateZ({0,-10,0},turn),{3.7f,11,1.15f},j%2?pearl:moss,turn);
            }
            k.bead({0,-5,2},3.2f,honey);break;
        }
        case 8:{ // counterweighted sandglass
            k.wheel(pin,13,1.2f,wood);
            float t=pi*step(std::sin(.64f*time),-.2f,.2f)+a;
            for(int d:{-1,1}){
                k.oval(pin+rotateZ({0,6.f*d,0},t),{6.7f,6.4f,5},d>0?honey:pearl,t);
                k.oval(pin+rotateZ({0,11.f*d,0},t),{7,1.7f,6},grape,t);
            }break;
        }
        case 9:{ // three soft reeds
            for(int d=-1;d<=1;++d){
                V v=rotateZ({6.6f*d,d?-19.f:-26.f,0},a*(1-.18f*d));
                k.link({0,-3,0},v,.91f,moss);
                k.oval(v,{3.5f,6,3},d?rose:honey,a+.3f*d);
            }
            k.oval({0,-6,0},{7,5.7f,6},pearl);break;
        }
        }
        cube::section(m,first,i<4?1:i<8?6:right?3:2);
    }
}
}
