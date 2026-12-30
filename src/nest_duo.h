#pragma once
#include "nest_play_api.h"

namespace prune::world::duet {
using namespace sculpt;
using Paint=uint32_t;
constexpr Paint honey=0xe6a75d,cream=0xffefcb,berry=0x904f73,coral=0xf09688,
    sage=0x73a691,lilac=0xae93c2,blue=0x6585ae,ink=0x58455d,lemon=0xffda7e;
// Local theatre coordinates are measured up from the common patch of rug.
// The meshes are owned once by the lead. Both actors sample the same contacts.
struct Stage {
    Play& p;
    const float t,w,cx,cy,cz,side;
    sculpt::Mesh* m;
    V tip{0,28,19};
    float squash=0,blink=0,happy=0,look=0,up=0,tilt=0,fold=0,reach=0;
    explicit Stage(Play& v):p(v),t(v.u),w(v.w),
        cx((v.s.pet[0].x+v.s.pet[1].x)*.5f),cy(std::min(v.s.pet[0].worldY,v.s.pet[1].worldY)),
        cz((v.s.pet[0].depth+v.s.pet[1].depth)*.5f),side(v.actor?-1.f:1.f),
        m(v.actor?nullptr:v.mesh){}
    V pt(V a)const{return {cx+a.x,cy-a.y,cz+a.z};}
    float hit(float a,float b,float c)const{return bump(t,a,b,c);}
    float at(float a,float b)const{return step(t,a,b);}
    float wave(float a,float b,float c,float d)const{return gate(t,a,b,c,d);}
    float ring(float after,float speed=51)const{
        float f=std::max(0.f,t-after);return std::sin(f*speed)*std::exp(-f*14);
    }
    void oval(V a,V r,Paint c,float twist=0,Finish finish=Matte){
        if(m)m->ellipsoid(pt(a),r,{c,1,finish},{0,0,twist},16,10);
    }
    void bead(V a,float r,Paint c){oval(a,{r,r,r},c);}
    void bar(V a,V b,float r,Paint c){if(m)m->rod(pt(a),pt(b),r,{c},9);}
    void block(V a,V r,Paint c,float angle=0){
        if(!m)return;
        const auto start=m->vertices.size();
        cube::block(*m,pt(a),r,1.85f,c);
        if(!angle)return;
        for(auto j=start;j<m->vertices.size();++j){
            auto& f=m->vertices[j];f.p=pt(a)+rotateZ(f.p-pt(a),-angle);f.n=rotateZ(f.n,-angle);
        }
    }
    void petals(V a,float r,float angle,Paint c){
        for(int j=0;j<5;++j){
            float f=j*tau/5+angle;
            oval({a.x+r*.59f*std::sin(f),a.y+r*.59f*std::cos(f),a.z},{r*.29f,r*.54f,r*.24f},c,f);
        }
        bead(a+V{0,0,2},r*.37f,honey);
    }
    void cord(V a,V b,float slack,float radius,Paint c){
        if(!m)return;
        std::vector<V> line;
        for(int j=0;j<=16;++j){
            float u=j/16.f;
            line.push_back(pt(a+(b-a)*u+V{0,-slack*4*u*(1-u),0}));
        }
        m->tube(line,radius,{c},7);
    }
    void press(float x,float y,float z=23){tip={x,y,z};reach=1;}
    void leap(float start,float duration,float height){
        float f=std::clamp((t-start)/duration,0.f,1.f);
        p.y-=height*4*f*(1-f)*w;
        squash+=.14f*hit(start-.082f,start-.025f,start+.024f)+.16f*hit(start+duration-.012f,start+duration+.027f,start+duration+.098f)-.09f*std::sin(pi*f);
    }
    void draw(){
        auto base=m?m->vertices.size():0;
        const bool zy=p.actor;
        const float a=hit(.14f,.23f,.32f),b=hit(.31f,.4f,.51f),c=hit(.49f,.59f,.68f),d=hit(.69f,.76f,.86f);
        const float beat=zy?b+d:a+c,reply=zy?a+c:b+d;
        look=side*.58f;
        switch(p.id){
        case 40:{ // The green hand draws a bridge. zy sends it back with the left fold.
            float f=wave(.17f,.40f,.49f,.73f);
            float h=19+4*f*(1-f)*34;
            press(-15+31*f,h,15);
            up=(h-30)/32;fold=wave(.31f,.40f,.47f,.56f);
            squash=.14f*(zy?b:d)+.06f*reply;happy=d;
            break;}
        case 41:{ // One nod too many
            float small=zy?b:a;
            float deep=zy?hit(.58f,.68f,.75f):c;
            tilt=side*(.24f*small+.67f*deep-.17f*ring(zy?.72f:.65f));
            squash=.13f*deep;blink=small+deep;
            p.x+=side*(3*small+5*deep);up=-.7f*deep;
            happy=wave(.72f,.77f,.84f,.92f);break;}
        case 42:{ // See-saw, rotate deck about the fulcrum, do not slide the feet
            float angle=.255f*std::sin(7*pi*(t-.13f))*wave(.1f,.22f,.76f,.89f);
            float top=23+(-side*36)*std::tan(angle);
            p.y-=top*w;tilt=-.76f*angle;
            block({0,20,0},{65,3,22},honey,angle);
            oval({0,9,0},{13,10,18},berry);
            for(int j:{-1,1})bead({j*60.f,20+j*60*std::sin(angle),19},3,j>0?coral:lilac);
            squash=.1f*std::max(0.f,side*angle/.255f);happy=.83f*beat;break;}
        case 43:{ // Two noses press a soft cushion; the filling rises
            float squeeze=wave(.16f,.28f,.36f,.46f)+wave(.49f,.61f,.68f,.81f);
            oval({0,12+3*squeeze,12},{14-5*squeeze,14+4*squeeze,15},coral,0,Plush);
            bead({0,12,27},3.3f,cream);
            p.x+=side*4*squeeze;tilt=.26f*side*squeeze;
            press(-14+5*squeeze,14,18);fold=squeeze;squash=.12f*squeeze;
            blink=squeeze;happy=d;break;}
        case 44:{ // Raise a little shelter, let three drops roll off the canopy
            float lift=wave(.09f,.25f,.75f,.9f);
            float y=16+60*lift;
            bar({0,8,17},{0,y,17},1.8f,ink);
            oval({0,y,17},{8+61*lift,12,25},blue);
            for(int j=-2;j<=2;++j)oval({j*24*lift,y-2,31},{4+9*lift,6,9},j%2?cream:blue);
            bead({0,y+12,17},3,honey);
            for(int j=0;j<3;++j){
                float r=step(t,.26f+.1f*j,.51f+.1f*j);
                bead({(j%2?1:-1)*(16+59*r),y+16-13*r*r,19},3*std::sin(pi*r),0x9ecbdc);
            }
            press(-4,22+10*lift,21);up=.8f*lift;fold=b+d;happy=c;break;}
        case 45:{ // Wind a music-box dancer together
            oval({0,7,27},{19,7,13},berry);
            bar({-22,8,26},{23,8,26},1.8f,honey);
            float phi=(at(.17f,.33f)+at(.37f,.53f))*pi+4*pi*at(.47f,.86f);
            bar({0,10,27},{0,29,27},2,cream);
            for(int j:{-1,1}){
                V end{j*14*std::cos(phi),27,j*14*std::sin(phi)+27};
                bar({0,27,27},end,1.4f,honey);bead(end,4,j==1?lilac:coral);
            }
            press(-21,9+5*a,29);fold=b;look=std::cos(phi)*.56f;tilt=.14f*look;break;}
        case 46:{ // Shared stretch carried by a cloth ribbon
            float pull=wave(.11f,.33f,.40f,.49f)+wave(.52f,.67f,.75f,.87f);
            float load=ring(.405f)+ring(.755f);
            p.x-=side*pull*8;tilt=-side*(.27f*pull+.15f*load);
            cord({-15-9*pull,22,20},{15+9*pull,15,20},12*(1-pull)+3*load,2.3f,berry);
            press(-15-9*pull,22,20);fold=.9f*pull;
            squash=.14f*load;blink=b+d;break;}
        case 47:{ // A surprise box opens, closes, opens again
            float lid=wave(.16f,.23f,.36f,.43f)+wave(.49f,.56f,.77f,.83f);
            block({0,9,20},{15,9,13},sage);block({0,19+19*lid,20},{16,3,14},cream,.23f*lid);
            block({0,9,33},{2,9,.7f},honey);
            petals({0,16+12*lid,24},8*lid,4*lid,coral);
            if(zy)leap(.54f,.18f,24);
            else leap(.22f,.16f,14);
            press(-14,19+19*lid,23);tilt=-side*.28f*lid;fold=.91f*c;happy=d;break;}
        case 48:{ // Take turns chasing the pool of a pocket lamp
            float q=at(.19f,.35f)-at(.49f,.78f),x=-32+64*q;
            oval({x,2,35},{14,1.6f,9},lemon,0,Glow);
            bar({-9,41,22},{-9+10*q,33,24},4,berry);
            oval({-9+10*q,32,24},{5,3,4},lemon,0,Glow);
            press(-12,42,20);look=(x*.021f);up=-.91f;
            fold=wave(.24f,.34f,.54f,.7f);squash=.11f*beat;
            if(zy)leap(.28f,.16f,9);
            break;}
        case 49:{ // Following a tiny firefly. Their gazes cross and part
            float x=57*std::sin(4*pi*t),y=68+19*std::sin(6*pi*t);
            V bug{x,y,14+9*std::cos(6*pi*t)};
            oval(bug,{4,4,4},lemon,0,Glow);
            for(int j:{-1,1})oval(bug+V{5.f*j,3,0},{4,2,2},cream,.58f*j*std::cos(54*pi*t));
            look=std::clamp((x+side*36)/38,-1.f,1.f);up=.91f;
            tilt=-.17f*look;fold=a+d;blink=c;break;}
        case 50:{ // Carry a miniature moon on a soft hammock
            float swing=std::sin(5*pi*t)*.88f;
            float x=10*swing,y=37+7*swing*swing;
            cord({-34,55,13},{34,55,13},27,1.75f,sage);
            oval({x,y,13},{10,10,10},lemon,.25f*swing,Glow);
            press(-34,54,13);fold=1;look=.4f*side+.38f*swing;
            tilt=.14f*swing;up=.4f;blink=wave(.58f,.68f,.82f,.9f);break;}
        case 51:{ // First a high five, then two at once
            float f=hit(.14f,.32f,.46f)+hit(.48f,.57f,.66f)+hit(.64f,.72f,.83f);
            press(-16+22*f,48-27*f,18);
            fold=f;tilt=side*.24f*f;p.x+=side*4*f;
            squash=.14f*(ring(.32f)+ring(.57f)+ring(.72f));happy=c+d;break;}
        case 52:{ // One rolls a hoop, the other spins it back
            float r=wave(.16f,.40f,.52f,.77f),x=-34+68*r;
            auto rim=[&](float angle){return V{x+14*std::cos(angle),16+14*std::sin(angle),36};};
            for(int j=0;j<24;++j)bar(rim(j*tau/24),rim((j+1)*tau/24),2.1f,blue);
            bead(rim(-x/14),3,lemon);press(-27+9*a,12,36);fold=b;
            look=x/45;up=-.5f;tilt=side*beat*.24f;break;}
        case 53:{ // Wind across a shared pool moves a bubble raft
            float r=wave(.18f,.43f,.57f,.82f);
            float x=-30+60*r,heeled=.21f*std::sin(r*tau);
            oval({0,2,35},{52,2,16},0x8fc3c7);
            oval({x,9,35},{16,6,9},berry,heeled);
            for(int j=0;j<3;++j)bead({x+6.f*(j-1),15.f+(j==1?4.f:0),35},j==1?6:4,cream);
            press(-43+15*a,13,38);fold=c;
            if(zy)p.b.mouth+=.84f*c;
            tilt=side*.23f*beat;look=x/44;break;}
        case 54:{ // Turn pages from opposite sides
            block({0,3,31},{28,3,16},berry);block({0,7,31},{26,2,15},cream);
            float f=pi*wave(.19f,.4f,.53f,.76f);
            block({-12*std::cos(f),9+12*std::sin(f),31},{12,.74f,14},0xffe3a8,-f);
            press(-21*std::cos(f),13+20*std::sin(f),31);
            fold=wave(.4f,.54f,.66f,.77f);up=-.81f;tilt=side*(.15f+.16f*beat);
            happy=d;break;}
        case 55:{ // Hide beneath a daisy, then swap the hat
            float f=wave(.2f,.39f,.55f,.79f);
            float x=-36+72*f,y=57-9*f+34*4*f*(1-f);
            oval({x,y,0},{25,5,18},lemon);
            petals({x,y+6,6},10,t*3,cream);
            press(x-14,y+2,15);
            fold=b+c;up=.84f;
            tilt=.19f*std::sin(6*pi*t);happy=zy?b:d;break;}
        case 56:{ // A slow duet of bows under a paper garland
            for(int j=0;j<5;++j){
                float f=step(t,.12f+j*.082f,.28f+j*.082f);
                float x=-48+24.f*j,y=59+7.f*std::abs(j-2)+3*std::sin(4*pi*t+j);
                if(j)bar({x-24,59+7.f*std::abs(j-3)+3*std::sin(4*pi*t+j-1),3},{x,y,3},.85f,ink);
                petals({x,y,4},7*f,t+j,j%2?coral:lemon);
            }
            press(-48,73+3*std::sin(4*pi*t),3);
            fold=1;look=std::sin(4*pi*t);up=.76f;happy=c+d;break;}
        case 57:{ // Juggling a soft plum-shaped bean bag
            float r=wave(.15f,.39f,.51f,.76f),y=17+212*r*(1-r);
            float x=-21+42*r;
            oval({x,y,29},{10,10-2*(b+d),9},lilac,0,Plush);
            oval({x+3,y+10,30},{5,2,3},sage,.64f);
            press(-21,8+6*a,30);fold=b+c;
            up=(y-29)*.022f;squash=.15f*(zy?b:d);
            if(zy)leap(.47f,.16f,12);else leap(.11f,.16f,13);
            break;}
        case 58:{ // One sneeze sets off another, a falling leaf gives the game away
            float f=at(.11f,.80f);
            V leaf{-47+94*f,79-67*f+48*f*(1-f)*std::sin(4*pi*f),28};
            oval(leaf,{10,4,3},sage,8*f);
            float sneeze=zy?hit(.52f,.61f,.7f):hit(.18f,.26f,.32f);
            p.b.eyeWide+=.27f*reply;
            tilt=side*(.39f*sneeze-.2f*ring(zy?.61f:.26f));p.x+=4*side*sneeze;
            squash=.18f*sneeze;blink=sneeze;fold=c;look=leaf.x/51;up=(leaf.y-30)/62;
            press(-28,23+30*a,24);happy=d;break;}
        case 59:{ // Ring both ends of a floor bell. The dome rocks after impact
            float waver=ring(.24f)-ring(.41f)+ring(.60f)-ring(.76f);
            float x=waver*5;
            block({0,4,24},{19,4,12},ink);
            oval({x,12,24},{15,11,10},honey,-waver*.19f,Satin);
            bead({x*2,23,24},4,cream);
            press(-20+14*beat,24,23);fold=b+d;tilt=side*.19f*beat;
            squash=.12f*beat;blink=reply*.55f;happy=d;break;}
        }
        if(m&&w<1)for(size_t k=base;k<m->vertices.size();++k){
            auto& v=m->vertices[k];
            V anchor={cx,cy,cz+15};
            v.p=anchor+(v.p-anchor)*std::max(.0001f,w);
        }
        auto& pose=p.b;
        pose.stretch-=squash*w;
        pose.roll-=tilt*w;
        pose.gazeX+=(std::clamp(look,-1.f,1.f)-pose.gazeX)*w;
        pose.gazeY+=(std::clamp(up,-1.f,1.f)-pose.gazeY)*w;
        pose.yaw+=(look*.47f-pose.yaw)*w;pose.pitch+=.18f*up*w;
        pose.eyeOpen*=1-.96f*std::clamp(blink+happy,0.f,1.f)*w;
        pose.curl+=std::clamp(blink-happy,-1.f,1.f)*w;
        if(zy){
            pose.tapLeft+=.88f*fold*w;pose.tapRight-=.26f*fold*w;
            pose.rub-=.81f*fold*w;pose.dab+=.57f*fold*w;
            pose.lag+=.36f*tilt*w;pose.bend+=.093f*fold*w;
        }else if(reach){
            V hand=pt(tip)-V{p.x,p.y-p.h*.5f,p.z};
            float blend=reach*w;
            p.hand.x+=(hand.x*2/p.h-p.hand.x)*blend;
            p.hand.y+=(-hand.y*2/p.h-p.hand.y)*blend;
            p.hand.z+=(hand.z*2/p.h-p.hand.z)*blend;
        }
    }
};
}
namespace prune::world {
inline void nestDuo(Play& v){
    if(v.w<=0||v.id<40||v.id>=60)return;
    duet::Stage stage(v);stage.draw();
}
}

