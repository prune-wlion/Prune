#pragma once
#include "sketch.h"

namespace prune::sketch::plum {
using namespace sculpt;
inline constexpr const char* titles[50]={
    "反风小电扇","吐司帽","被灯啄了一下","倒数的火箭","发条盒开花",
    "快门比我快","冰淇淋比我高","小磁铁起重机","茶壶打喷嚏","鸭子弹射座",
    "浇出一把伞","蘑菇挤蘑菇","贝壳里的月亮","缸里的跳水冠军","牵一朵蒲公英",
    "小雨云跟屁虫","毛虫的翅膀","向日葵不看太阳","滚成雪伙伴","拔出一串萝卜",
    "最后一块多米诺","全中保龄球","套环套到自己","回旋球拍","一锤敲响",
    "弹簧跳板","放飞小风筝","倒扣的杯塔","小鼓震上天","一轮车打滑",
    "礼帽里的长耳朵","书页升起城堡","打开一扇蓝门","缎带变成蝴蝶结","灯泡放走萤火虫",
    "钓起一弯月亮","圆环里的行星","折纸船下水","罐里一只水母","布谷钟睡过头",
    "牙膏挤太多","削出一圈木花","香蕉开花","抽错一块砖","打翻蜂蜜罐",
    "辣椒熏红脸","捅了小蜂窝","借住蜗牛壳","拉不断的奶酪","礼炮开反了"
};

namespace detail {
constexpr Material milk{0xfff2d6,1,Snow},salt{0xfffbf3,1,Snow},plum{0x69426c},
    berry{0xaa6898},blush{0xffa5ab},rose{0xe5627b},poppy{0xea805b},butter{0xffd475},
    brass{0xe7a750,1,Metal},sky{0x79aacf},teal{0x438883},mint{0x8ed4bd},
    leaf{0x81b768},lilac{0xb79ed3},ink{0x47354e},wood{0xc07d56},glow{0xffdc82,1,Glow};
using M=sculpt::Mesh;
using C=sculpt::Material;
inline V mix(V a,V b,float t){return a+(b-a)*t;}
inline float run(float t,float a,float b){return std::clamp((t-a)/(b-a),0.f,1.f);}
inline V toss(V a,V b,float t,float apex){return mix(a,b,t)+V{0,-4*apex*t*(1-t),0};}
inline float wobble(float t,float start,float span,float swings=1.75f){
    const auto u=run(t,start,start+span);
    return std::sin(swings*tau*u)*(1-u)*(1-u);
}
inline void turn(M& m,size_t start,V pos,V r={},float size=1){
    const V x=rotate({1,0,0},r),y=rotate({0,1,0},r),z=rotate({0,0,1},r);
    auto rot=[&](V v){return x*v.x+y*v.y+z*v.z;};
    for(size_t i=start;i<m.vertices.size();++i){
        auto& v=m.vertices[i];v.p=pos+rot(v.p)*size;v.n=rot(v.n);
    }
}
inline void ball(M& m,V c,float r,C ink){m.ellipsoid(c,{r,r,r},ink,{},14,8);}
inline void oval(M& m,V c,V r,C ink,float a=0){m.ellipsoid(c,r,ink,{0,0,a},18,10);}
inline void box(M& m,V c,V r,C mat,float a=0){
    const size_t from=m.vertices.size();
    const float k=std::min({r.x,r.y,r.z})*.48f;
    if(k<.01f)return;
    // Rounded cuboid, six faces with true constant-radius bevels. The
    // diagonal strips share normals at a face's boundary.
    V ax[3]={{1,0,0},{0,1,0},{0,0,1}};
    float e[3]={r.x,r.y,r.z};
    constexpr int N=6;
    for(int i=0;i<3;++i)for(float f:{1.f,-1.f}){
        const int j=(i+1)%3,l=(i+2)%3;
        auto position=[&](int n,int b){
            const float edge=e[b];
            const float u=std::min(n,N-1-n)*.5f;
            return std::copysign(edge-k*u,n<N/2?-1.f:1.f);
        };
        for(int y=0;y<N;++y)for(int x=0;x<N;++x){
            const float vx=position(x,j)*f,vy=position(y,l);
            const float ix=std::clamp(vx,k-e[j],e[j]-k),iy=std::clamp(vy,k-e[l],e[l]-k);
            const auto n=unit(ax[i]*(f*k)+ax[j]*(vx-ix)+ax[l]*(vy-iy));
            auto pt=ax[i]*(f*(e[i]-k))+ax[j]*ix+ax[l]*iy+n*k;
            auto v=m.add(pt,n,mat);
            if(x&&y)m.quad(v-N-1,v-N,v,v-1);
        }
    }
    turn(m,from,c,{0,0,a});
}
inline void hoop(M& m,V c,float r,float thick,C ink,V rot={}){
    std::vector<V> line;
    for(int k=0;k<=30;++k){
        float a=k*tau/30;
        line.push_back(c+rotate({r*std::cos(a),r*std::sin(a),0},rot));
    }
    m.tube(line,thick,ink,8);
}
inline void arc(M& m,V a,V b,V c,float r,C mat){
    std::vector<V> path;
    for(int i=0;i<=14;++i){auto u=i/14.f;path.push_back(mix(mix(a,b,u),mix(b,c,u),u));}
    m.tube(path,r,mat,8);
}
inline void taper(M& m,V top,float h,float a,float b,C mat,int n=24){
    if(h<=0)return;
    auto p=m.add(top,{0,-1,0},mat),q=m.add(top+V{0,h,0},{0,1,0},mat);
    for(int i=0;i<n;++i){
        float theta=i*tau/n;
        V u{std::cos(theta),0,std::sin(theta)},norm=unit(u+V{0,(a-b)/h,0});
        auto v=m.add(top+u*a,norm,mat);
        m.add(top+u*b+V{0,h,0},norm,mat);
        m.add(top+u*a,{0,-1,0},mat);m.add(top+u*b+V{0,h,0},{0,1,0},mat);
        auto w=p+2+4*((i+1)%n);
        m.quad(v,v+1,w+1,w);m.tri(p,v+2,w+2);m.tri(q,w+3,v+3);
    }
}
inline void daisy(M& m,V c,float r,C color,float t=0){
    if(r<=.05f)return;
    for(int i=0;i<6;i++){
        const float a=t+tau*i/6;
        oval(m,c+rotateZ({0,-.56f*r,0},a),{.282f*r,.46f*r,.24f*r},color,a);
    }
    ball(m,c+V{0,0,.20f*r},r*.32f,butter);
}
struct Beat {
    Stage& s;
    M& m;
    Pose& p;
    const float t;
    explicit Beat(Stage& stage):s(stage),m(stage.m),p(stage.p),t(s.u){}
    float go(float a,float b)const{return step(t,a,b);}
    float hit(float a,float b,float c)const{return bump(t,a,b,c);}
    float hold(float a,float b,float c,float d)const{return gate(t,a,b,c,d);}
    void grip(V c,float release=.69f,float arrival=.16f){
        s.touch(c.x,c.y,c.z,hold(.01f,arrival,release,release+.18f));
    }
    // A soft push, a held contact, then release the same plunger.
    float key(V base,float travel=11,float when=.26f){
        float u=hold(when-.086f,when,when+.05f,when+.151f);
        base.x=std::min(base.x,68.f);base.y=std::max(base.y,-110.f);
        V c=base+V{0,travel*u,0};
        m.rod(c,base+V{0,travel+5,0},3.4f,plum);
        oval(m,c,{10,4,8},rose);
        grip(c+V{0,-14-std::min(16.f,116+base.y)*hit(.01f,.087f,when-.086f),0},when+.16f);
        return u;
    }
    void play(V focus,float push,float recoil,float joy,float jump=0){
        const float a=std::clamp(focus.x/61.f,-1.f,1.f),b=std::clamp((-50-focus.y)/63.f,-1.f,1.f);
        p.gazeX=a;p.gazeY=b;p.yaw=.59f*a;p.pitch=.213f*b-.12f*push;
        p.roll=-.24f*push+.28f*recoil-.09f*a;
        p.sway=.033f*(push-recoil);p.stretch=-.123f*push+.086f*recoil-.053f*joy;
        p.eyeWide=1+.15f*recoil;p.eyeOpen=std::clamp(1-.54f*push+.25f*recoil-.86f*joy,.14f,1.27f);
        p.curl=-joy;p.lift=.168f*jump;
    }
    void base(V c,V r,C mat){box(m,c,r,mat);}
};

inline void mechanisms(Beat& b){
    auto& m=b.m;auto& p=b.p;const float t=b.t;
    switch(b.s.id){
    case 0:{ // Crank the fan. A knitted cap goes sailing off the crown.
        box(m,{96,-7,0},{31,6,15},teal);
        m.rod({100,-10,0},{100,-75,0},5,mint);
        const float push=b.key({70,-27,7});
        ball(m,{100,-76,0},15,teal);
        const float start=b.go(.28f,.60f),spin=15*start+9*b.go(.48f,.94f);
        for(int k=0;k<4;++k){
            float a=k*pi*.5f+spin;
            m.ellipsoid(V{100,-76,13}+rotateZ({0,-21,0},a),{12,18,5},k%2?mint:sky,{0,.46f,a-.27f});
        }
        ball(m,{100,-76,20},10,butter);
        float wind=b.hold(.28f,.54f,.72f,.96f);
        b.play({100,-77,0},push,wind,b.hit(.76f,.84f,.97f));
        p.roll+=.17f*wind;p.eyeOpen=1-.75f*wind;
        auto k=m.vertices.size();
        oval(m,{0,-7,0},{25,16,25},rose);
        oval(m,{0,0,0},{28,6,27},blush);ball(m,{0,-22,0},8,milk);
        float f=run(t,.46f,.85f);
        turn(m,k,toss({-12*wind,-95-98*p.stretch,0},{-62,-29,0},f,71),{0,0,-pi*1.45f*f});
        break;}
    case 1:{ // A slice is first pushed into the slot, then becomes a hat.
        box(m,{102,-27,7},{34,26,17},rose);
        box(m,{102,-52,7},{26,3,8},ink);
        float arm=b.hold(.13f,.3f,.39f,.44f);
        m.rod({66,-48,8},{66,-14,8},3,plum);
        V lever{66,-47+31*arm,15};oval(m,lever,{9,4,7},butter);
        b.grip(lever+V{0,-14,0},.42f);
        auto k=m.vertices.size();
        box(m,{0,0,0},{17,17,5},wood);
        oval(m,{0,-13,0},{21,10,6},wood);
        box(m,{0,0,4},{14,14,2},butter);oval(m,{0,-13,4},{17,8,3},butter);
        box(m,{1,-1,6},{7,6,2},milk,.26f);
        float f=run(t,.41f,.73f),land=b.hit(.7f,.746f,.83f);
        V bread=toss({102,-35,7},{0,-111,4},f,80);
        if(t<.41f)bread.y=-62+27*arm;
        b.play(bread,arm+land,b.hit(.4f,.5f,.66f),b.hold(.8f,.85f,.91f,.97f));
        bread.y-=97*p.stretch*f*f;
        turn(m,k,bread,{0,0,pi*2.5f*f+.24f*wobble(t,.73f,.22f)});
        break;}
    case 2:{ // One articulated reading lamp, weighted hinges on common pivots.
        oval(m,{100,-7,0},{31,6,16},plum);
        const float down=b.key({72,-26,11}),peck=b.hit(.34f,.54f,.73f);
        V foot{103,-11,0},joint{113-26*peck,-86,0},head{65-50*peck,-126+12*peck,0};
        m.rod(foot,joint,5,brass);m.rod(joint,head,5,plum);ball(m,joint,9,rose);
        const float recoil=b.hit(.54f,.62f,.81f);
        b.play(head,down+.8f*b.hit(.49f,.56f,.62f),recoil,b.hit(.77f,.85f,.97f));
        auto k=m.vertices.size();
        taper(m,{0,-17,0},25,10,27,teal);ball(m,{},12,glow);
        hoop(m,{0,8,0},27,2.5f,mint,{pi/2,0,0});ball(m,{0,-18,0},5,butter);
        turn(m,k,head,{0,0,.62f-.50f*peck+.26f*wobble(t,.54f,.36f)});
        break;}
    case 3:{ // A toy rocket fires, sputters and lands right back in its stand.
        box(m,{97,-6,1},{38,5,20},sky);
        float launch=b.key({66,-26,20}),f=run(t,.32f,.81f);
        float jump=4*f*(1-f),smoke=b.hold(.28f,.38f,.80f,.93f);
        for(int i=0;i<5;i++){
            float u=std::fmod(t*3+i*.2f,1.f);
            ball(m,{96+(i%2?1:-1)*(11+19*u),-18-11*u,15},smoke*(10-6*u),milk);
        }
        auto k=m.vertices.size();
        box(m,{0,3,0},{14,25,14},butter);
        taper(m,{0,-43,0},22,1,17,rose);
        oval(m,{0,-2,13},{9,9,4},sky);hoop(m,{0,-2,16},8,2,brass);
        for(float s:{-1.f,1.f})oval(m,{s*15,20,0},{7,16,6},rose,-s*.39f);
        oval(m,{0,30+11*jump,0},{9,18*jump,8},glow);
        V r{99+10*jump*std::sin(t*16),-46-87*jump,4};
        turn(m,k,r,{0,0,.20f*jump*std::sin(t*20)});
        b.play(r,launch+b.hit(.78f,.82f,.89f),jump,b.hit(.84f,.91f,.98f),b.hit(.29f,.39f,.49f));
        break;}
    case 4:{ // Turn the winding key and duck when the daisy springs out.
        box(m,{99,-26,0},{32,25,22},lilac);
        box(m,{99,-29,20},{7,21,4},berry);
        const float u=b.go(.14f,.43f),spin=-tau*u;
        V end={68+11*std::cos(spin),-34+11*std::sin(spin),33};
        m.rod({68,-34,23},end,4,brass);ball(m,end,6,butter);
        b.grip(end+V{-11,0,10},.43f);
        const float open=b.go(.42f,.53f);
        float theta=1.604f*open-.132f*wobble(t,.53f,.20f);
        box(m,V{129,-52,0}+rotateZ({-31,0,0},theta),{32,5,24},berry,theta);
        const float grow=b.go(.46f,.61f);
        V c={99-28*grow+17*wobble(t,.58f,.4f),-29-86*grow-24*wobble(t,.53f,.4f),0};
        std::vector<V> spring;
        for(int i=0;i<=44;i++){
            float v=i/44.f;
            spring.push_back(mix({99,-32,0},c,v)+V{10*std::cos(4*tau*v),0,9*std::sin(4*tau*v)});
        }
        m.tube(spring,2.5f,mint);
        daisy(m,c,32*grow,milk,spin+6*grow);
        b.play(c,b.hit(.31f,.42f,.54f),b.hit(.46f,.55f,.7f),b.hit(.7f,.82f,.97f),b.hit(.49f,.59f,.7f));
        break;}
    case 5:{ // A mechanical camera blinks first, its bellows extend.
        V base{96,-64,0};
        for(int a:{-1,1})m.rod(base,{96.f+24*a,-3,1},3,wood);
        float button=b.key({75,-118,12},8),click=b.hit(.24f,.30f,.44f);
        box(m,{97,-81,0},{33,23,15},teal);
        box(m,{111,-106,1},{12,7,6},plum);
        for(int i=0;i<4;i++){
            float z=16+i*(3+5*click);
            m.rod({99,-81,z},{99,-81,z+4+5*click},17-i*.6f,i%2?ink:plum,20);
        }
        oval(m,{99,-81,28+20*click},{14,14,8},sky);
        hoop(m,{99,-81,31+20*click},14,2,brass);
        float flash=b.hit(.27f,.32f,.405f);
        oval(m,{111,-106,11},{9+8*flash,5+10*flash,6},glow);
        b.play({90,-80,0},button,b.hit(.30f,.42f,.60f),b.hold(.12f,.17f,.26f,.31f)+b.hit(.69f,.81f,.94f));
        p.eyeOpen*=1-.86f*flash;
        // A paperless instant camera extrudes a sculpted little plum token.
        if(t>.43f){
            const float e=b.go(.43f,.73f);
            box(m,{95,-61+16*e,21},{17,18*e,3},milk);
            oval(m,{95,-61+15*e,25},{9*e,11*e,2},berry);
            oval(m,{100,-61+5*e,26},{5*e,3*e,1},leaf,-.7f);
        }
        break;}
    case 6:{ // A dispenser keeps running well after its lever is released.
        const float down=b.key({70,-40,10},12),fill=b.go(.25f,.75f);
        box(m,{95,-8,0},{35,7,18},berry);
        m.rod({122,-9,-14},{122,-154,-14},7,lilac);
        box(m,{100,-145,-5},{32,18,16},blush);
        taper(m,{91,-132,0},15,12,4,milk);
        taper(m,{91,-49,0},35,18,9,brass);
        hoop(m,{91,-48,0},18,3,butter,{pi/2,0,0});
        for(int i=0;i<4;++i){
            float u=step(fill,.24f*i,.24f*i+.25f);
            oval(m,{91+4*i*fill,-52-16.f*i,1},{(22-i)*u,13*u,18*u},i%2?blush:milk,-.14f*i);
        }
        float flow=b.hold(.22f,.29f,.68f,.77f);
        oval(m,{91,-118+35*(1-fill),0},{5*flow,38*(1-fill)*flow,5*flow},milk);
        float drop=run(t,.74f,.91f);
        ball(m,toss({91,-118,0},{71,-61,28},drop,13),8*b.go(.68f,.76f),rose);
        b.play({91,-47-65*fill,0},down,b.hit(.5f,.73f,.9f),b.hit(.79f,.89f,.98f));
        break;}
    case 7:{ // Counterweighted magnetic jib actually picks up and stacks a cube.
        box(m,{92,-6,0},{41,5,14},teal);
        m.rod({126,-10,-8},{126,-128,-8},6,brass);
        box(m,{94,-122,-3},{38,6,7},teal);
        float wind=b.go(.15f,.38f),move=b.go(.44f,.66f),drop=b.go(.66f,.76f);
        float angle=wind*tau;
        V c{63,-55,19},knob=c+rotateZ({0,-15,0},angle);
        m.rod({63,-8,3},c,4,mint);
        m.rod(c,knob,4,brass);ball(m,knob,5,plum);b.grip(knob+V{-10,0,11},.42f);
        V hook{78+32*move,-40-40*wind+16*drop-22*b.go(.8f,.92f),1};
        m.rod({hook.x,-119,1},hook,2,ink);
        box(m,hook,{12,5,9},rose);
        box(m,{110,-23,0},{12,12,11},sky);
        box(m,{hook.x,-23-40*wind+16*drop,0},{12,12,11},butter);
        b.play(hook,b.hit(.15f,.35f,.48f),b.hit(.49f,.63f,.76f),b.hit(.75f,.84f,.98f));
        break;}
    case 8:{ // Squeeze the bellows; the kettle lid lifts on a puff of steam.
        const float pump=b.hit(.12f,.23f,.33f)+b.hit(.32f,.43f,.53f);
        V key{66,-37+19*pump,22};
        for(int i=0;i<4;++i)oval(m,mix({66,-8,22},key,i/3.f),{14,7-3*pump,10},i%2?rose:blush);
        b.grip(key+V{0,-16,0},.55f);
        const float puff=b.hold(.44f,.55f,.76f,.89f);
        oval(m,{103,-32,0},{29,29,21},sky);
        arc(m,{79,-37,0},{56,-62,0},{61,-75,0},6,sky);
        arc(m,{119,-53,0},{153,-33,0},{120,-14,0},4,plum);
        float f=run(t,.49f,.81f);
        V lid=toss({103,-60,0},{103,-60,0},f,51);
        oval(m,lid,{20,6,16},teal,.52f*puff*std::sin(t*31));
        ball(m,lid+V{0,-6,0},7,brass);oval(m,{103,-5,0},{19,4,12},teal);
        for(int i=0;i<5;++i){
            float a=run(t,.42f+i*.046f,.69f+i*.055f);
            ball(m,{62-63*a,-75-74*a+13*std::sin(float(i)),2},(11+i)*std::sin(a*pi),milk);
        }
        b.play({63-56*puff,-72-60*puff,0},pump,b.hit(.42f,.56f,.68f),b.hit(.76f,.86f,.98f));
        break;}
    case 9:{
        const float push=b.go(.17f,.31f),swing=b.go(.36f,.43f);
        V base{94,-27,10};
        float theta=.31f*push-.84f*swing+.23f*wobble(t,.43f,.29f);
        taper(m,{94,-28,10},27,4,19,teal);
        box(m,base,{40,4,10},butter,theta);
        V pad=base+rotateZ({-34,-14,0},theta);
        b.grip(pad,.44f);
        const float fly=run(t,.412f,.79f);
        auto duck=toss(base+rotateZ({25,-15,0},-.438f),{0,-107,3},fly,60);
        if(t<.412f)duck=base+rotateZ({25,-15,0},theta);
        b.play(duck,push*(1-swing),b.hit(.36f,.43f,.64f),b.hit(.80f,.9f,.98f));
        duck.y-=99*p.stretch*fly;
        auto k=m.vertices.size();
        oval(m,{0,0,0},{16,11,11},butter);ball(m,{-9,-12,0},9,butter);
        oval(m,{-18,-11,2},{6,3,4},poppy);ball(m,{-12,-14,8},1.8f,ink);
        oval(m,{4,0,9},{9,5,4},brass,-.28f);
        turn(m,k,duck,{0,0,-tau*fly});
        break;}
    }
}

inline void pot(M& m,float x,float size,C clay){
    taper(m,{x,-size-2,0},size+1,size*.85f,size*.63f,clay);
    oval(m,{x,-size-2,0},{size*.8f,3,size*.79f},wood);
    hoop(m,{x,-size-2,0},size*.87f,size*.128f,clay,{pi*.5f,0,0});
}
inline void butterfly(M& m,V c,float size,float beat){
    if(size<.04f)return;
    auto k=m.vertices.size();
    for(float s:{-1.f,1.f}){
        auto j=m.vertices.size();
        oval(m,{s*15,-9,0},{15,22,5},rose,s*.61f);
        oval(m,{s*12,10,0},{12,14,5},blush,-s*.46f);
        oval(m,{s*19,-15,5},{6,6,2},butter);
        turn(m,j,{},{0,-s*(.43f+.87f*std::sin(beat)),0});
    }
    oval(m,{0,0,3},{4,17,6},plum);
    turn(m,k,c,{0,0,.21f*std::cos(beat*.37f)},size);
}
inline void garden(Beat& b){
    auto& m=b.m;auto& p=b.p;const float t=b.t;
    switch(b.s.id){
    case 10:{ // A tiny watering can and a huge leaf that bends to shelter the fruit.
        pot(m,98,26,poppy);
        float tip=b.hold(.18f,.28f,.37f,.48f),away=b.go(.42f,.61f);
        V can{65-93*away,-90-26*away,28+35*away};float angle=.84f*tip;
        auto j=m.vertices.size();
        box(m,{0,0,0},{16,13,10},sky);hoop(m,{-18,0,0},9,3,teal);
        m.rod({8,6,0},{28,-14,0},5,sky);turn(m,j,can,{0,0,angle},1-away);
        b.grip(can+rotateZ({-19,1,11},angle),.55f);
        for(int i=0;i<3;++i){
            float u=run(t,.255f+.043f*i,.40f+.043f*i);
            oval(m,{95,-78+48*u*u,17},{4*std::sin(u*pi),7,4},sky);
        }
        float leafing=b.go(.46f,.76f),a=b.go(.57f,.86f);
        V cap{98-81*a,-31-104*leafing,0};
        arc(m,{98,-28,0},{106,-35-126*leafing,0},cap,4,teal);
        oval(m,{91,-41-26*leafing,0},{19*leafing,8,9},leaf,.45f);
        for(int i=-1;i<=1;++i)oval(m,cap+V{30*a*i,9*a*std::abs(i),7.f-i*i*4},
            {27*a,15*a,21*a},i==0?mint:leaf,.43f*i);
        b.play(cap,tip,b.hit(.52f,.73f,.84f),b.hit(.79f,.91f,1));break;}
    case 11:{ // Compress a purple mushroom and the opposite cap pops up.
        oval(m,{94,-10,0},{42,9,22},leaf);
        float press=b.hold(.14f,.24f,.34f,.45f),grow=b.go(.23f,.42f),mini=b.go(.49f,.63f);
        for(int i=0;i<3;i++){
            float x=i==0?70.f:i==1?111.f:91.f;
            float h=i==0?43-25*press:i==1?6+78*grow+25*wobble(t,.4f,.28f):6+40*mini;
            float r=i==0?20:i==1?8+21*grow:4+15*mini;
            float z=i==2?24.f:i?-8.f:4.f;
            oval(m,{x,-15-h/2,z},{r*.43f,h/2+4,r*.44f},milk);
            oval(m,{x,-14-h,z},{r,r*.57f,r*.84f},i==2?butter:i==1?rose:berry);
            for(float s:{-1.f,1.f})ball(m,{x+s*.35f*r,-17-h,z+.74f*r},r*.17f,salt);
        }
        b.grip({67,-78+25*press,5},.28f);
        b.play({105,-24-76*grow,0},press,b.hit(.29f,.43f,.62f),b.hit(.57f,.73f,.94f),b.hit(.33f,.43f,.52f));break;}
    case 12:{
        float open=b.go(.18f,.39f)-b.go(.72f,.81f);
        for(bool top:{false,true}){
            auto j=m.vertices.size();
            for(int i=-3;i<=3;i++){
                float a=i*.225f;
                m.ellipsoid({std::sin(a)*22,0,std::cos(a)*22},{10,8,26},i%2?blush:rose,{0,a,0});
            }
            turn(m,j,{94,top?-20.f:-9.f,-23},{top?1.64f*open:0,0,0});
        }
        auto f=run(t,.40f,.70f);
        const V pearl=toss({94,-29,4},{52,-82,38},f,83);
        float show=b.go(.25f,.37f);ball(m,pearl,14*show,milk);ball(m,pearl+V{-5,-4,12},3*show,salt);
        b.grip(mix(V{66,-25-29*open,22-23*open},{52,-59,38},b.go(.39f,.59f)),.82f);
        b.play(pearl,b.hit(.10f,.20f,.28f),b.hit(.44f,.56f,.7f),b.hit(.75f,.85f,.98f));break;}
    case 13:{
        const float knock=b.hit(.14f,.26f,.38f),u=run(t,.30f,.81f);
        oval(m,{97,-32,-1},{39,30,16},sky);
        oval(m,{97,-28,7},{37,25,8},mint);
        hoop(m,{97,-55,0},34,3,teal,{1.35f,0,0});oval(m,{97,-5,0},{26,4,16},mint);
        b.grip({54+3*knock,-47,16},.33f);
        V fish=toss({111,-28,17},{82,-29,17},u,118);
        auto j=m.vertices.size();
        oval(m,{0,0,0},{16,11,9},poppy);ball(m,{-7,-2,8},2.8f,plum);
        for(float a:{-1.f,1.f})oval(m,{16,5*a,0},{9,5,4},butter,.7f*a);
        turn(m,j,fish,{0,0,pi*(.36f- .72f*u)*std::sin(pi*u)});
        for(int i=-1;i<=1;++i){
            float v=run(t,.76f,.94f);
            ball(m,toss({93,-49,17},{95.f+28*i,-53,17},v,36-13.f*i*i),5*std::sin(pi*v),sky);
        }
        b.play(fish,knock,b.hit(.35f,.53f,.71f),b.hit(.71f,.85f,.96f));break;}
    case 14:{
        float pull=b.hold(.15f,.35f,.38f,.54f),fly=b.go(.39f,.88f);
        V c{95-32*pull,-83+19*pull,0};
        arc(m,{94,-3,0},{100,-60,0},c,3,teal);
        oval(m,{90,-10,0},{22,8,10},leaf,-.27f);
        ball(m,c,9,butter);
        for(int i=0;i<10;++i){
            const float a=i*tau/10;
            V tip=c+rotateZ({22,0,0},a);
            if(i>=2){
                const float d=step(t,.38f+.022f*i,.69f+.023f*i);
                tip=mix(V{63,-64,0}+rotateZ({22,0,0},a),tip,1-b.go(.38f,.42f));
                tip=mix(tip,{-59+float(20*i),-153+15*std::sin(a*3),-16},d);
                if(t<=.38f)tip=c+rotateZ({22,0,0},a);
                m.rod(mix(c,tip+V{8,15,0},step(t,.38f,.50f)),tip,1.25f,mint);
            }else m.rod(c,tip,1.25f,mint);
            ball(m,tip,7.8f,milk);
        }
        b.grip(c+V{-32+6*pull,0,5},.39f);
        b.play(mix(c,{0,-150,0},fly),pull,b.hit(.4f,.52f,.66f),fly);break;}
    case 15:{
        float nudge=b.hit(.1f,.23f,.34f),follow=b.go(.24f,.51f);
        V cloud{88-94*follow,-137+6*nudge,2};
        for(int i=-1;i<=1;i++)ball(m,cloud+V{float(26*i),i?9.f:0,0},i?17:24,i?sky:mint);
        b.grip({62-94*follow,-103+6*nudge,5},.26f);
        float shower=b.hold(.39f,.55f,.73f,.85f);
        for(int i=0;i<10;++i){
            float f=run(t,.32f+i*.042f,.49f+i*.042f);
            const auto x=cloud.x+24*std::sin(i*5.f);
            oval(m,{x,-118+f*f*78,36+18*f},{3*std::sin(f*pi),7,3},sky);
        }
        oval(m,{0,-2,37},{45*follow,1.8f,10},sky);
        b.play(cloud,nudge+shower,b.hit(.30f,.43f,.55f),0);
        p.curl=.8f*shower;p.roll+=.4f*shower;break;}
    case 16:{
        float curl=b.go(.18f,.37f),burst=b.go(.49f,.65f),fly=b.go(.63f,.91f);
        oval(m,{94,-12,0},{42,9,14},leaf,-.10f);
        for(int i=0;i<5;i++){
            auto c=mix({69+i*11.f,-24-6*std::sin(t*12+i*1.f),0},{97,-35-i*9.f,0},curl);
            ball(m,c,(1-burst)*11,i%2?mint:teal);
        }
        b.grip({56+12*curl,-34,12},.34f);
        float bud=b.hold(.3f,.41f,.52f,.66f);
        oval(m,{95,-51,0},{20*bud,34*bud,19*bud},butter);
        V wing{97-97*fly,-51-84*burst-13*std::sin(t*33)*burst,6};
        butterfly(m,wing,burst,t*44);
        b.play(wing,b.hit(.12f,.19f,.32f),burst-fly,fly);break;}
    case 17:{
        pot(m,105,26,sky);
        float wave=std::sin(t*13)*b.hold(.18f,.31f,.73f,.89f);
        V c{91+14*wave,-102-12*wave,0};
        arc(m,{105,-27,0},{115,-60,0},c,4,teal);
        oval(m,{88,-58,0},{19,8,9},leaf,.52f);
        daisy(m,c,35,butter,.8f*wave+t);
        oval(m,c+V{-3,3,12},{16,16,7},wood);
        V cue=c+V{-38,4,7};
        b.grip(cue,.8f);b.play(c,.75f*std::abs(wave),b.hit(.3f,.47f,.68f),b.hit(.73f,.85f,.99f));break;}
    case 18:{
        float roll=b.go(.11f,.43f),throwUp=run(t,.47f,.76f);
        ball(m,{101,-29,0},28,salt);
        V c=toss({71,-19,29},{100,-73,1},throwUp,75);
        if(t<.47f)c={53+18*roll,-10-9*roll,29};
        float size=8+9*roll;
        ball(m,c,size,milk);
        b.grip(mix({c.x-15,c.y-10,c.z+17},{50,-82,35},b.go(.47f,.58f)),.48f);
        float face=b.go(.75f,.81f);
        for(float a:{-1.f,1.f})ball(m,{100+a*6,-77,16},2.6f*face,plum);
        oval(m,{96,-72,17},{8*face,3,3},poppy);
        oval(m,{101,-55,0},{23,6,20},rose);
        box(m,{115,-40,19},{5,13,3},rose,-.2f);
        b.play(c,roll*(1-b.go(.42f,.54f)),b.hit(.45f,.57f,.72f),b.hit(.75f,.88f,.97f));break;}
    case 19:{
        float strain=b.hold(.14f,.34f,.41f,.49f),pop=b.go(.41f,.59f);
        oval(m,{84,-10,-2},{44,9,23},wood);
        V top{75-10*strain,-18-6*strain-110*pop,0};
        for(int i=0;i<3;++i){
            float growth=std::clamp((110*pop-37*i)/37.f,0.f,1.f);
            if(growth<=0)continue;
            auto k=m.vertices.size();
            taper(m,{0,0,0},37,13,2,poppy);
            oval(m,{0,1,0},{13,6,13},poppy);
            for(int j:{-1,1})oval(m,{j*5.f,-7,0},{5,11,4},leaf,j*.58f);
            turn(m,k,top+V{0,i*37.f,0},{0,0,.10f*wobble(t,.55f,.36f)},growth);
        }
        for(float a:{-1.f,1.f})oval(m,top+V{a*8,-14,0},{7,18,7},teal,a*.49f);
        b.grip({top.x-12,top.y-10+10*pop,14},.74f);
        b.play(top,strain,b.hit(.42f,.61f,.78f),b.hit(.74f,.87f,.99f),b.hit(.43f,.56f,.69f));break;}
    }
}

inline void stunts(Beat& b){
    auto& m=b.m;auto& p=b.p;const float t=b.t;
    switch(b.s.id){
    case 20:{ // A weighted last domino stands itself up and resets the line.
        for(int i=0;i<4;i++){
            const float a=b.hold(.24f+i*.077f,.40f+i*.077f,.68f-i*.032f,.88f-i*.032f);
            float angle=(i==3?1.46f:1.02f)*a;
            float h=42-5.f*i;
            auto j=m.vertices.size();
            box(m,{-4,-h/2,0},{4,h/2,10},i%2?teal:blush);
            for(int j=0;j<2;++j)ball(m,{-4,-h+7+9.f*j,9},2.7f,milk);
            turn(m,j,{71+14.f*i,-1,0},{0,0,angle});
        }
        b.grip({53+14*b.hit(.12f,.285f,.52f),-31,1},.38f);
        b.play({94,-23,0},b.hit(.13f,.26f,.38f),b.hit(.61f,.76f,.86f),b.hit(.8f,.91f,.99f));break;}
    case 21:{
        float roll=b.go(.135f,.31f);
        b.grip({30+38*roll,-15-28*(1-roll),58-45*roll},.34f);
        for(int i=0;i<3;++i){
            const float f=run(t,.303f+i*.056f,.65f+i*.07f);
            auto k=m.vertices.size();
            oval(m,{0,-12,0},{8,13,8},milk);
            oval(m,{0,-26,0},{5,13,5},milk);
            ball(m,{0,-38,0},7,milk);oval(m,{0,-30,0},{6,4,6},rose);
            const float a=(i?1:-1)*pi*.5f*f;
            const V pivot{83+17.f*i+(i?-21:-6)*f,
                          -1-(8*std::sin(f*pi*.5f))-(46+i*15)*4*f*(1-f),5-10.f*i};
            turn(m,k,pivot,{0,0,a+(i==1?tau:0)*f});
        }
        b.play({108,-19-70*b.hit(.32f,.46f,.7f),0},b.hit(.15f,.24f,.34f),b.hit(.34f,.54f,.71f),
               b.hit(.62f,.79f,.95f),b.hit(.5f,.64f,.75f));break;}
    case 22:{ // Rubber hoop strikes the peg and drops round the crown.
        oval(m,{111,-7,0},{24,6,15},sky);
        m.rod({111,-6,0},{111,-82,0},6,teal);
        ball(m,{111,-81,0},11,butter);
        auto u=run(t,.18f,.42f),v=run(t,.42f,.79f);
        V ring=u<1?toss({51,-56,53},{83,-91,0},u,34):toss({83,-91,0},{0,-101,0},v,47);
        b.play(ring,b.hit(.13f,.20f,.36f),b.hit(.43f,.54f,.76f),b.hit(.82f,.9f,.99f));
        ring.y-=p.stretch*v*94;
        hoop(m,ring,32,5,rose,{.41f+.91f*b.go(.49f,.73f),0,-.28f*std::sin(pi*u)});
        b.grip({58,-35-23*u,54},.21f);break;}
    case 23:{
        auto j=m.vertices.size();
        float first=b.hit(.12f,.24f,.36f),again=b.hit(.53f,.645f,.74f);
        V grip{58,-37-20*(first+again),33};
        m.rod({0,0,0},{31,0,0},6,wood);
        oval(m,{44,0,0},{26,6,20},rose);oval(m,{44,-4,0},{25,4,19},blush);
        turn(m,j,grip,{.21f,0,.29f-.42f*(first+again)});
        b.grip(grip+V{-2,8,9},.92f);
        float u=run(t,.24f,.645f),v=run(t,.645f,.879f);
        V drop=u<1?toss({103,-79,33},{103,-79,33},u,78):toss({103,-79,33},{126,-12,63},v,31);
        if(t<.24f)drop.y=-77-43*(1-u)*(1-b.go(.05f,.24f));
        ball(m,drop,10,butter);
        b.play(drop,first+again,b.hit(.28f,.4f,.55f),b.hit(.79f,.87f,.99f));break;}
    case 24:{
        box(m,{92,-8,0},{34,7,17},berry);box(m,{112,-81,0},{11,73,8},teal);
        for(int i=0;i<5;++i)box(m,{112,-38-21.f*i,9},{i%2?5.f:8.f,2,2},milk);
        const float strike=b.hit(.15f,.32f,.51f),u=run(t,.32f,.85f);
        const float high=4*u*(1-u);
        oval(m,{112,-25-105*high,13},{17,9,9},rose);
        auto k=m.vertices.size();taper(m,{0,-12,0},24,10,22,brass);ball(m,{0,11,0},8,butter);
        turn(m,k,{111,-156,4},{0,0,.39f*wobble(t,.55f,.37f,3)});
        V handle{54,-79+38*strike,33};
        m.rod(handle,{79,handle.y,12},5,wood);
        box(m,{79,handle.y,12},{14,19,12},sky);
        box(m,{78,-18,9},{13,5,11},poppy);
        b.grip(handle,.92f);
        b.play({112,-30-111*high,0},strike,b.hit(.48f,.57f,.72f),b.hit(.75f,.87f,.97f),b.hit(.51f,.59f,.69f));break;}
    case 25:{
        const float bend=b.hold(.14f,.31f,.34f,.413f),jump=run(t,.373f,.77f);
        float y=-58+34*bend+17*wobble(t,.77f,.2f);
        box(m,{96,-6,0},{36,5,15},teal);
        std::vector<V> spring;
        for(int j=0;j<=45;++j){
            float f=j/45.f;
            spring.push_back({95+17*std::cos(tau*4*f),-10+(y+14)*f,11*std::sin(tau*4*f)});
        }
        m.tube(spring,3,brass);
        box(m,{93,y,0},{35,5,17},mint);
        V fruit{101+15*std::sin(pi*jump),y-20-87*4*jump*(1-jump),3};
        auto k=m.vertices.size();
        oval(m,{},{17,16,15},rose);
        for(int i:{-1,1})oval(m,{i*7.f,-14,0},{12,6,6},leaf,-i*.4f);
        turn(m,k,fruit,{0,0,tau*jump});
        b.grip({65,y-15,1},.368f);
        b.play(fruit,bend,b.hit(.37f,.53f,.72f),b.hit(.78f,.89f,.98f));break;}
    case 26:{
        float rise=b.go(.16f,.48f),tug=b.hit(.54f,.71f,.90f);
        V hub{61,-39-33*rise+22*tug,20};
        m.rod(hub-V{0,0,13},hub+V{0,0,13},8,wood);
        for(int i:{-1,1})oval(m,hub+V{0,0,i*10.f},{12,12,3},butter);
        b.grip(hub+V{0,0,23},.92f);
        V kite{109-116*tug,-56-85*rise-12*tug,-8};
        arc(m,hub+V{4,-5,0},mix(hub,kite,.52f)+V{22,4,0},kite,1.2f,teal);
        auto k=m.vertices.size();
        box(m,{0,0,0},{22,22,4},poppy,pi/4);
        box(m,{0,0,5},{11,11,3},butter,pi/4);
        m.rod({0,25,0},{-9,44,0},2,teal);
        for(float side:{-1.f,1.f})oval(m,{-9+side*6,42,0},{8,4,4},sky,-side*.65f);
        turn(m,k,kite,{0,0,.18f*std::sin(21*t)});
        b.play(kite,tug,b.hit(.35f,.48f,.63f),b.hit(.76f,.9f,.98f));break;}
    case 27:{
        float out=b.go(.14f,.35f);
        b.grip({60,-17,14+40*out},.34f);
        for(int i=0;i<6;++i){
            int level=i<3?0:i<5?1:2;
            float f=run(t,.32f+.10f*level,.67f+.09f*level);
            auto c=V{68+28.f*(i==5?1:(i>=3?i-2.5f:float(i))),-15-29.f*level,0};
            float spin=0;
            if(i==0)c={68,-15,14+40*out};
            if(level){
                spin=(i==4?1:-1)*pi*.5f*f;
                c=toss(c,{i==4?126.f:i==3?85.f:62.f,-16,72.f+(i-3)*24},f,14);
            }
            auto j=m.vertices.size();
            taper(m,{0,-14,0},27,10,14,i%3==0?berry:i%3==1?blush:sky);
            hoop(m,{0,11,0},13,2,milk,{pi*.5f,0,0});
            turn(m,j,c,{0,0,spin});
        }
        b.play({101,-72+44*out,0},.7f*out,b.hit(.32f,.51f,.84f),0);break;}
    case 28:{
        auto hit=b.hit(.10f,.23f,.36f)+b.hit(.38f,.50f,.64f)+b.hit(.64f,.76f,.88f);
        taper(m,{95,-48,0},45,32,27,rose);
        oval(m,{95,-49,0},{34,7,32},milk);
        for(float i:{-1.f,0.f,1.f})m.rod({95+21*i,-42,23},{95-14*i,-7,23},2,butter);
        hoop(m,{95,-6,0},28,3,brass,{pi*.5f,0,0});
        V grip{58,-105+33*hit,24};
        V end{80,grip.y+5,12};
        m.rod(grip,end,4,wood);ball(m,end,11,butter);b.grip(grip,.92f);
        for(int i=0;i<3;++i){
            const float f=run(t,.23f+i*.265f,.458f+i*.255f);
            float scale=std::sin(pi*f);
            if(scale>.01f)hoop(m,{105,-59-78*f,0},28*scale,3*scale,i%2?mint:brass,{1.2f,0,.25f});
        }
        b.play(end,hit,.55f*(1-hit),b.hit(.83f,.92f,.98f));break;}
    case 29:{
        const float push=b.hit(.09f,.23f,.38f),roll=b.go(.22f,.66f);
        V axle{83+22*roll,-32,0};
        hoop(m,axle,26,5,teal);
        for(int i=0;i<3;i++){
            auto v=rotateZ({25,0,0},i*pi/3+roll*.72f);m.rod(axle-v,axle+v,2.7f,mint);
        }
        ball(m,axle,8,brass);
        V pole=rotateZ({0,-69,0},.12f-roll*1.12f+.26f*wobble(t,.67f,.28f));
        m.rod(axle,axle+pole,4,brass);
        oval(m,axle+pole,{19,8,8},rose,.12f-roll*1.12f);
        V grip{48+10*push,-42,15};
        b.grip(grip,.3f);b.play(axle+pole,push,b.hit(.50f,.66f,.72f),b.hit(.77f,.85f,.94f));break;}
    }
}

inline void magic(Beat& b){
    auto& m=b.m;const float t=b.t;
    switch(b.s.id){
    case 30:{ // The ear resists the hand, then the whole rabbit pops up.
        V rim{90,-55,0};
        taper(m,rim,54,32,26,ink);
        taper(m,rim+V{0,5,0},13,32.1f,30.9f,rose);
        oval(m,rim,{45,6,39},plum);
        oval(m,rim+V{0,-2,0},{28,5,27},ink);
        float lift=b.hold(.21f,.48f,.74f,.9f),pop=b.go(.4f,.5f)-b.go(.74f,.82f);
        float kick=wobble(t,.49f,.25f);
        V head=rim+V{0,-3-20*pop-9*kick,2};
        if(pop>.001f){
            auto start=m.vertices.size();
            oval(m,{},{26,23,20},milk);
            for(float j:{-1.f,1.f})oval(m,{j*10,-1,18},{2.7f,4.1f,3},ink);
            oval(m,{0,5,20},{4,3,3},blush);
            turn(m,start,head,{0,0,kick*.27f},pop);
        }
        for(float j:{-1.f,1.f}){
            float e=j<0?lift:b.hold(.34f,.53f,.72f,.85f);
            float a=j*(.16f+.38f*b.hit(.29f,.42f,.57f)+kick*.42f);
            V base=head+V{j*11,-11*pop,0},tip=base+rotateZ({0,-10-36*e,0},a);
            oval(m,mix(base,tip,.5f),{9,8+18*e,8},milk,a);
            oval(m,mix(base,tip,.58f)+V{0,0,6},{4,4+14*e,3},blush,a);
            if(j<0)b.grip(tip+V{-12,-7,5},.43f);
        }
        b.play(head,b.hit(.18f,.39f,.51f),b.hit(.44f,.52f,.68f),b.hit(.63f,.74f,.91f),b.hit(.46f,.54f,.67f));
        break;
    }
    case 31:{ // The book cover becomes the drawbridge.
        float open=b.hold(.17f,.42f,.74f,.95f);
        box(m,{91,-7,4},{41,5,24},rose);
        box(m,{91,-13,4},{39,4,22},milk);
        auto k=m.vertices.size();
        box(m,{0,-5,22},{41,3,23},berry);
        box(m,{0,-4,23},{31,4,15},lilac);
        turn(m,k,{91,-15,-18},{pi*open*.945f,0,0});
        // The leaf turns out over the page crease.
        for(int i=-1;i<=1;i++){
            float grow=b.hold(.35f+.05f*i,.54f+.058f*i,.69f+.04f*i,.836f+.02f*i);
            if(grow<=.001f)continue;
            float rise=std::min(1.f,grow)*(i?53:88);
            V c{91+25.f*i,-17-rise,i?-7.f:3.f};
            box(m,c+V{0,rise*.5f,0},{i?10.f:15.f,rise*.5f,10},i?milk:blush);
            taper(m,c-V{0,23*grow,0},23*grow,1,i?15:20,i?teal:berry);
            if(!i){
                m.rod(c+V{0,-21*grow,0},c+V{0,-41*grow,0},1.6f,brass);
                box(m,c+V{10*grow,-36*grow,0},{10*grow,5*grow,1.8f},rose);
                oval(m,{91,-17-9*grow,14},{7*grow,14*grow,4*grow},plum);
            }
            oval(m,c+V{0,12*grow,10},{3*grow,6*grow,2*grow},plum);
        }
        b.grip(V{62,-15,-18}+rotateX({0,-17,42},pi*open*.945f),.36f);
        b.play({91,-35-72*open,0},b.hit(.13f,.21f,.31f),b.hit(.43f,.59f,.7f),b.hit(.68f,.78f,.9f));
        break;
    }
    case 32:{ // A blue closet door admits a toy engine that coasts right by.
        float open=b.hold(.17f,.37f,.74f,.91f);
        V hinge{121,-56,-23};
        box(m,{91,-57,-38},{35,55,6},teal);
        box(m,{91,-52,-30},{28,50,4},ink);
        auto k=m.vertices.size();
        box(m,{-30,0,0},{30,54,4},sky);
        box(m,{-30,-18,4},{21,24,2},mint);
        ball(m,{-56,1,9},6,brass);
        float angle=1.54f*open;
        turn(m,k,hinge,{0,angle,0});
        V knob=hinge+rotate({-56,1,9},{0,angle,0});
        b.grip(knob+V{-10,0,8},.222f);
        float travel=b.go(.31f,.72f);
        V train{91-138*b.go(.44f,.72f),-21,5+64*b.go(.31f,.48f)};
        float size=b.hold(.31f,.444f,.73f,.916f);
        if(size>.001f){
            auto j=m.vertices.size();
            box(m,{0,0,0},{29,8,15},poppy);
            box(m,{12,-19,0},{13,14,14},butter);
            box(m,{12,-34,0},{17,4,18},rose);
            box(m,{10,-20,14},{6,7,2},teal);
            taper(m,{-16,-27,0},21,8,5,teal);
            for(int d:{-1,1}){
                V axle{16.f*d,10,14};
                ball(m,axle,10,plum);
                m.rod(axle+V{0,0,9},axle+V{0,0,9}+rotateZ({0,-7,0},-14*travel),2,milk);
            }
            turn(m,j,train,{0,1.45f*(1-b.go(.374f,.51f)),0},size);
            for(int n=0;n<3;n++){
                float f=run(t,.456f+.064f*n,.68f+.075f*n);
                if(f>0&&f<1)ball(m,train+V{-16+51*f,-26-64*f,0},11*std::sin(pi*f),milk);
            }
        }
        b.play(train,b.hit(.145f,.25f,.36f),b.hit(.35f,.48f,.7f),b.hit(.71f,.82f,.95f),b.hit(.534f,.61f,.72f));
        break;
    }
    case 33:{ // A tug at the knot draws two loose ends into puffed loops.
        float lift=b.go(.2f,.49f),knot=b.go(.35f,.6f),twirl=b.go(.60f,.79f);
        V c=mix({66,-22,60},{62,-95,56},lift);
        c=mix(c,{0,-107,14},twirl)+V{0,-22*std::sin(pi*twirl)+6*wobble(t,.79f,.2f),0};
        auto k=m.vertices.size();
        for(float j:{-1.f,1.f}){
            V end{j*(41-19*knot),13+19*knot,-1};
            std::vector<V> points;
            for(int i=0;i<=24;i++){
                float q=i/24.f,a=tau*q;
                V loop{j*(4+17*(1-std::cos(a))),-14*std::sin(a)-10*(1-std::cos(a)),4*std::sin(a)};
                V loose{j*(4+28*q),-10*std::sin(a)-20*q,0};
                points.push_back(mix(loose,loop,knot));
            }
            m.tube(points,6,rose,10);
            arc(m,{},end*.42f+V{-j*11,5,0},end,5,poppy);
        }
        ball(m,{0,-2,4},11,butter);
        turn(m,k,c,{0,0,-.16f*lift+.36f*std::sin(pi*twirl)});
        b.grip(c+V{0,-3,23},.8f);
        b.play(c,b.hit(.3f,.48f,.61f),b.hit(.71f,.78f,.85f),b.hit(.79f,.865f,.98f));
        break;
    }
    case 34:{
        float on=b.go(.21f,.31f),dark=b.go(.39f,.68f);
        box(m,{88,-12,0},{39,10,26},teal);
        b.key({60,-40,23},10);
        for(int i=0;i<3;i++)oval(m,{99,-27.f-i*7,-6},{14,5,14},i==1?brass:wood);
        float gleam=on*(1-dark);
        V bulb{99,-75,-6};
        oval(m,bulb,{36,38,36},C{0xffdb89,.26f+.61f*gleam,Glow});
        arc(m,{89,-42,14},{99,-99,52},{109,-42,14},2.6f,brass);
        for(int i=0;i<5;i++){
            float f=run(t,.337f+.043f*i,.79f+.036f*i);
            V c=toss(bulb,{-72.f+43*i,-59-19.f*(i%3),30},f,77-10.f*(i%3));
            float a=t*52+i*1.4f,size=std::max(.02f,std::sin(f*pi));
            c.y+=7*size*std::sin(a*.4f);
            if(f>0&&f<1){
                ball(m,c,8*size,glow);
                for(float j:{-1.f,1.f})oval(m,c+V{j*6*size,-6*size,0},{5*size,10*size,3*size},milk,j*(.74f+.53f*std::sin(a)));
            }
        }
        b.play({99-148*dark,-71-48*dark,0},b.hit(.14f,.24f,.36f),b.hit(.27f,.4f,.6f),b.hit(.57f,.76f,.93f));
        break;
    }
    case 35:{ // Line goes taut. The moon breaks the surface, dripping.
        float pull=b.go(.339f,.6f),slip=b.go(.71f,.86f);
        V hand{56,-53-27*pull+22*slip,24};
        V tip{110-24*pull,-95-64*pull+48*slip,8};
        b.grip(hand,.92f);
        arc(m,hand,{84,-123-34*pull+29*slip,15},tip,3.5f,wood);
        V hook{106-16*pull+9*std::sin(t*14)*pull,-14-102*pull+71*slip,7};
        m.rod(tip,hook,1.6f,brass);
        for(int i=0;i<3;i++)oval(m,{79+16.f*i,-10-4*std::cos(i+t*23),0},{22,5,18},i%2?mint:sky);
        float size=b.hold(.362f,.538f,.8f,.88f);
        if(size>.001f){
            auto k=m.vertices.size();
            std::vector<V> path;
            for(int i=0;i<=24;i++){
                float a=(-.4f+.78f*i/24)*tau;
                path.push_back({-22*std::cos(a),20*std::sin(a),0});
            }
            for(int i=1;i<=24;i++)m.rod(path[i-1],path[i],1+9*std::sin(pi*(i-.5f)/24),glow,12);
            turn(m,k,hook+V{0,22*size,0},{0,0,.39f*std::sin(18*t)},size);
            for(int i=0;i<4;i++){
                float q=run(t,.48f+i*.045f,.65f+i*.042f);
                if(q>0&&q<1)oval(m,mix(hook+V{11.f*i-16,25,0},{74.f+15*i,-10,0},q*q),{3,7,3},mint);
            }
        }
        b.play(hook,b.hit(.248f,.396f,.548f),b.hit(.46f,.61f,.76f),b.hit(.75f,.86f,.963f));
        break;
    }
    case 36:{
        float throwRing=b.go(.24f,.52f),birth=b.go(.428f,.638f);
        V c=mix({64,-55,42},{87,-106,0},throwRing);
        float r=21+29*birth;
        V rot{1.21f*throwRing,0,.28f*std::sin(11*t)};
        hoop(m,c,r,4,brass,rot);
        b.grip(c+rotate({-r,0,0},rot)+V{0,0,12},.241f);
        if(birth>.001f){
            auto k=m.vertices.size();
            oval(m,{},{34,32,34},lilac);
            oval(m,{0,-9,0},{33,17,33},berry);
            oval(m,{0,-19,0},{27,11,27},blush);
            turn(m,k,c,{0,0,.3f*std::sin(11*t)},birth);
            float a=tau*run(t,.49f,.93f);
            V orbiter=c+rotate({r*std::cos(a),r*std::sin(a),0},rot);
            ball(m,orbiter,7*birth,milk);
        }
        b.play(c,b.hit(.12f,.242f,.356f),b.hit(.474f,.608f,.72f),b.hit(.684f,.825f,.932f));
        break;
    }
    case 37:{ // Three hinged triangular folds make a sail. Hull rocks as it lands.

        float open=b.go(.22f,.49f),release=run(t,.54f,.735f);
        V boat=mix({76,-31,25},{76,-80,25},open);
        boat=boat+V{20*release,49*release*release+5*wobble(t,.74f,.22f),0};
        for(int i=0;i<4;i++)oval(m,{68+15.f*i,-8-3*std::sin(t*16+i),2},{20,5,17},i%2?sky:mint);
        auto k=m.vertices.size();
        taper(m,{0,-2,0},18,38,19,milk,5);
        for(float j:{-1.f,1.f}){
            auto n=m.vertices.size();
            taper(m,{0,-43,0},42,1,22,j>0?rose:sky,3);
            turn(m,n,{j*13,-1,0},{0,0,j*(1-open)*1.04f});
        }
        turn(m,k,boat,{0,0,.26f*wobble(t,.735f,.26f)+.064f*std::sin(15*t)});
        V hand=boat+V{-14,-16-33*open,0};
        b.grip(hand,.54f);
        b.play(boat,b.hit(.13f,.24f,.36f),b.hit(.677f,.726f,.8f),b.hit(.734f,.85f,.958f));
        break;
    }
    case 38:{
        V mouth{93,-64,0};
        float release=b.go(.224f,.39f);
        oval(m,{93,-36,0},{36,34,33},C{0x85dce5,.38f});
        hoop(m,mouth,23,4,mint,{1.52f,0,0});
        V cork=mix({93,-70,0},{54,-110,40},release);
        float k=1-b.go(.469f,.62f);
        if(k>.001f)taper(m,cork-V{0,7*k,0},14*k,30*k,25*k,wood);
        b.grip(cork+V{-25*k-10,0,6},.53f);
        float up=b.go(.394f,.66f);
        V bell{93+11*std::sin(16*t)*up,-36-92*up+7*std::sin(28*t),12};
        auto n=m.vertices.size();
        float pulse=std::sin(28*t);
        for(int i=-2;i<=2;i++){
            float dx=8.f*i;
            arc(m,{dx,0,0},{dx+15*pulse,17,0},{dx-10*pulse,42,0},2.75f,i%2?blush:rose);
        }
        oval(m,{},{28+4*pulse,23-3*pulse,21},blush);
        oval(m,{0,9,0},{32+4*pulse,9,22},rose);
        for(float j:{-1.f,1.f})oval(m,{j*8,-2,20},{2,4,2},plum);
        turn(m,n,bell,{0,0,.24f*up*std::cos(16*t)},.5f+.5f*b.go(.446f,.64f));
        b.play(bell,b.hit(.16f,.28f,.374f),b.hit(.411f,.533f,.68f),b.hit(.705f,.845f,.94f));
        break;
    }
    case 39:{
        box(m,{94,-59,0},{34,40,19},wood);
        for(float j:{-1.f,1.f})box(m,{94+20*j,-107,0},{26,5,23},rose,j*.49f);
        float swing=std::sin(27*t);
        V chain{64,-12,16};
        chain.y-=14*(1-b.hold(.17f,.26f,.29f,.41f));
        m.rod({64,-53,16},chain,2,brass);
        b.grip(chain,.324f);
        V pendulum{91+13*swing,-10-4*swing*swing,0};
        m.rod({94,-41,0},pendulum,2.5f,brass);
        ball(m,pendulum,9,butter);
        oval(m,{94,-51,20},{21,21,4},milk);
        for(int i=0;i<2;i++){
            float a=-.78f+1.54f*i+tau*(i?1:.083f)*b.go(.28f,.58f);
            m.rod({94,-51,25},V{94,-51,25}+rotateZ({0,-16,0},a),2.7f,plum);
        }
        float peep=b.hit(.406f,.474f,.53f)+b.hit(.552f,.634f,.712f)+b.hit(.715f,.801f,.91f);
        box(m,{94,-87,20},{17,14,2},ink);
        V bird{94-9*peep,-87-8*peep,23+23*peep};
        if(peep>.001f){
            oval(m,bird,{20*peep,18*peep,16*peep},butter);
            oval(m,bird+V{-5*peep,2,15*peep},{12*peep,4*peep,5*peep},poppy);
            ball(m,bird+V{0,-5*peep,15*peep},3.f*peep,ink);
        }
        b.play(bird,b.hit(.145f,.245f,.372f),peep,b.hit(.78f,.87f,.956f),peep*.66f);
        break;
    }
    }
}
inline void bee(M& m,V c,float phase,float size){
    if(size<.01f)return;
    auto start=m.vertices.size();
    for(float j:{-1.f,1.f})
        oval(m,{j*4,-8,0},{4,9,4},milk,.76f*j*std::sin(phase));
    oval(m,{},{11,8,8},butter);
    oval(m,{3,0,0},{3,8.5f,8},plum);
    ball(m,{-8,0,0},6,ink);
    ball(m,{-9,-1,6},1.5f,milk);
    turn(m,start,c,{0,0,.15f*std::sin(phase*.25f)},size);
}
inline void pranks(Beat& b){
    auto& m=b.m;auto& p=b.p;const float t=b.t;
    switch(b.s.id){
    case 40:{ // A rolling squeeze becomes a giant two-curl toothpaste moustache.
        float press=b.go(.173f,.407f),foam=b.go(.32f,.568f),settle=b.go(.568f,.709f);
        oval(m,{89,-19+9*press,7},{43,18-9*press,17},sky);
        box(m,{130,-18+8*press,7},{4,15-8*press,15},teal);
        box(m,{57,-23,12},{11,11,12},milk);
        taper(m,{57,-41,12},14,7,10,mint);
        b.grip({68,-43+14*press,30},.436f);
        V c=mix({57,-41,12},{0,-34,56},foam);
        c.y-=45*std::sin(pi*foam);
        c.y+=5*wobble(t,.565f,.24f);
        if(foam>.001f&&settle<.999f){
            V tip{57,-42,12};
            arc(m,mix(tip,c,settle),mix((tip+c)*.5f+V{6,-30*foam,0},c,settle),c,6*(1-settle),milk);
        }
        if(foam>.001f)for(float j:{-1.f,1.f}){
            V end=c+V{34*j,-4-13*settle+j*6*wobble(t,.61f,.26f),0}*foam;
            oval(m,c+V{13*j,0,0}*foam,V{17,10,8}*foam,milk,j*.27f);
            arc(m,c+V{15*j,1,0}*foam,c+V{35*j,15,0}*foam,end,5*foam,milk);
            ball(m,end,5*foam,mint);
        }
        b.play(c,b.hit(.125f,.34f,.47f),b.hit(.44f,.596f,.76f),b.hit(.72f,.83f,.96f));
        break;
    }
    case 41:{
        float insert=b.go(.15f,.46f),wind=b.go(.27f,.685f),angle=wind*5*pi;
        V top{65,-116+30*insert,18};
        box(m,{78,-24,6},{34,23,22},teal);
        box(m,{78,-22,28},{24,14,4},mint);
        oval(m,{65,-48,18},{13,4,10},plum);
        taper(m,top,67,10,10,butter,6);
        oval(m,top+V{0,8,0},{11,8,11},rose);
        m.rod(top+V{7*std::sin(angle),15,7*std::cos(angle)},top+V{7*std::sin(angle),64-29*insert,7*std::cos(angle)},2,poppy);
        b.grip(top+V{0,-11,0},.684f);
        float pop=run(t,.656f,.816f);
        if(wind>.01f){
            auto k=m.vertices.size();
            std::vector<V> curl;
            for(int i=0;i<=54;i++){
                float a=wind*i/54.f;
                curl.push_back({(13+7*a)*std::sin(6*pi*a),-73*a,18*std::cos(6*pi*a)});
            }
            m.tube(curl,5,poppy,10);
            turn(m,k,toss({99,-38,22},{111,-10,27},pop,57),{0,0,.18f+.23f*std::sin(31*t)},1-.28f*pop);
        }
        b.play(top,b.hit(.162f,.382f,.531f),b.hit(.605f,.698f,.819f),b.hit(.76f,.89f,.98f));
        break;
    }
    case 42:{
        float peel=b.go(.22f,.453f),bud=b.go(.409f,.633f);
        V root{87,-16,2};
        oval(m,root,{16,15,14},leaf);
        for(int i=0;i<4;i++){
            float a=i*pi*.5f;
            auto k=m.vertices.size();
            float q=i==2?peel:b.go(.314f+.021f*i,.593f+.02f*i);
            V tip{2+40*q,-82+69*q,0};
            V mid{11+27*q,-53-9*q,0};
            arc(m,{},mid,tip,9,butter);
            ball(m,tip,6.8f,wood);
            turn(m,k,root,{0,a,0});
            if(i==2)b.grip({std::min(68.f,root.x-tip.x-17),root.y+tip.y,10},.48f);
        }
        if(bud>.001f){
            V bloom=root+V{-16*std::sin(12*t)*bud,-117*bud,0};
            arc(m,root,{109,-62*bud-16,0},bloom,4,leaf);
            daisy(m,bloom,32*bud,blush,t*5);
            oval(m,mix(root,bloom,.44f)+V{16*bud,0,0},{20*bud,9*bud,7*bud},mint,-.59f);
        }
        b.play({70,-90-46*bud,2},b.hit(.16f,.33f,.483f),b.hit(.441f,.593f,.71f),b.hit(.613f,.793f,.947f));
        break;
    }
    case 43:{ // Three upper courses lose their left support as the block comes out.
        constexpr C colors[]={rose,butter,sky};
        float out=b.go(.165f,.47f),waver=wobble(t,.423f,.232f);
        for(int row=0;row<5;row++)for(int col=0;col<2;col++){
            V c{71+37.f*col,-10-19.f*row,12};
            float a=0;
            if(row==1&&!col){
                c=c+V{-43*out,-5*out,58*out};
                b.grip(c+V{-17,-4,14},.65f);
            }else if(row>1){
                int no=(row-2)*2+col;
                float fall=run(t,.457f+.029f*no,.665f+.038f*no);
                float x[]={7,114,-28,82,40,110};
                float y[]={-13,-45,-12,-13,-14,-13};
                float twist[]={-.156f,.22f,.02f,.14f,-.175f,.07f};
                V goal{x[no],y[no],col?70.f:82.f};
                c.x+=2*(row-1)*waver-7*(row-1)*b.go(.41f,.61f);
                c=mix(c,goal,fall*fall);
                c.y-=5*std::abs(wobble(t,.665f+.038f*no,.131f,1.125f));
                a=twist[no]*fall-1.18f*std::sin(pi*fall)+.1f*waver;
            }
            box(m,c,{18,9,13},colors[(row+col)%3],a);
        }
        b.play({90-100*out,-66+52*b.go(.51f,.72f),0},b.hit(.15f,.326f,.447f),b.hit(.468f,.649f,.805f),0,b.hit(.575f,.691f,.838f));
        p.irritation=b.hit(.705f,.821f,.948f);
        break;
    }
    case 44:{
        float shove=b.hold(.157f,.342f,.407f,.592f),tip=b.go(.329f,.52f);
        V center{100-12*tip,-35-3*tip,4};
        float angle=1.42f*tip+.143f*wobble(t,.52f,.23f);
        auto k=m.vertices.size();
        oval(m,{},{32,34,29},brass);
        oval(m,{},{33,15,30},milk);
        taper(m,{0,-40,0},23,21,23,butter);
        hoop(m,{0,-40,0},22,4,wood,{1.57f,0,0});
        oval(m,{0,-41,0},{19,3,17},poppy);
        // Tip towards the hand over the left edge of a low foot.
        turn(m,k,center,{0,0,-angle});
        V pivot=center+rotateZ({0,-40,0},-angle);
        b.grip({68-6*shove,-77-9*shove,10},.34f);
        float syrup=b.go(.456f,.661f);
        if(syrup>.001f){
            V spill=mix(pivot,{16,-6,53},syrup);
            arc(m,pivot,pivot+V{-23*syrup,5*syrup,52*syrup},spill,6*syrup,brass);
            oval(m,spill,{31*syrup,5*syrup,24*syrup},butter);
        }
        b.play(pivot,b.hit(.111f,.283f,.388f),b.hit(.342f,.546f,.713f),0);
        p.eyeOpen*=1-.67f*b.hit(.575f,.725f,.862f);
        break;
    }
    case 45:{
        float taste=b.go(.245f,.46f),heat=b.hold(.423f,.568f,.716f,.861f),gone=b.go(.52f,.713f);
        V c=toss({86,-35,4},{18,-33,58},taste,26);
        c=c+V{74*gone,10*gone-72*std::sin(pi*gone),0};
        auto k=m.vertices.size();
        for(int i=0;i<12;i++){
            float a=i/11.f;
            ball(m,{41*a-19,18*a*a,0},13-11*a,rose);
        }
        arc(m,{-19,0,0},{-29,-17,0},{-40,-7,0},4,teal);
        turn(m,k,c,{0,0,-.29f-.15f*taste+gone*tau});
        b.grip(c+V{-26,-12,15},.472f);
        if(heat>.01f){
            for(float j:{-1.f,1.f}){
                oval(m,{j*25,-37,43},{12*heat,7*heat,3*heat},blush);
                for(int i=0;i<3;i++){
                    float f=run(t,.469f+i*.057f,.708f+i*.048f);
                    if(f<=0||f>=1)continue;
                    V puff{j*(21+26*f),-91-70*f,1};
                    ball(m,puff,16*std::sin(pi*f),milk);
                    ball(m,puff+V{12*j,8,0},9*std::sin(pi*f),milk);
                }
            }
        }
        b.play(c,b.hit(.33f,.457f,.531f),b.hit(.448f,.551f,.663f),0,b.hit(.48f,.568f,.681f));
        p.eyeOpen*=1-.9f*heat;p.mouth=.11f*taste*(1-gone);
        break;
    }
    case 46:{
        float hit=b.hit(.18f,.296f,.357f),shake=wobble(t,.292f,.389f);
        V c{95+10*shake,-42,0};
        for(int i=-2;i<=2;i++)
            oval(m,c+V{0,14.f*i,0},{38-4.f*i*i,13,28-3.f*i*i},i%2?brass:butter);
        oval(m,c+V{-17,1,25},{12,15,6},wood);
        oval(m,c+V{-19,2,29},{10,12,5},ink);
        b.grip(c+V{-45-8*(1-hit),-6,13},.335f);
        float swarm=b.go(.39f,.661f);
        for(int i=0;i<3;i++){
            float f=run(t,.326f+.058f*i,.808f+.06f*i);
            if(f<=0||f>=1)continue;
            float a=tau*f;
            V q={78-132*std::sin(pi*f),-39-85*std::sin(pi*f)+24*std::sin(2*a),49*std::cos(a)};
            bee(m,q,74*t+i,std::min(1.f,4*std::sin(pi*f)));
        }
        b.play({81-141*swarm,-56-44*swarm,0},hit,b.hit(.321f,.551f,.763f),0,b.hit(.5f,.634f,.781f));
        p.roll+=.41f*std::sin(18*t)*b.hold(.38f,.49f,.76f,.92f);
        p.eyeWide+=.215f*b.hold(.4f,.57f,.78f,.89f);
        break;
    }
    case 47:{
        float roll=b.go(.218f,.461f),carry=b.go(.472f,.738f),peek=b.go(.706f,.879f);
        V shell=mix({93,-46,0},{65,-57,58},roll);
        shell.y-=7*std::sin(pi*roll);
        shell=toss(shell,{0,-57,95},carry,59);
        shell.y-=57*peek;
        float a=-1.81f*roll+1.89f*carry-.28f*peek;
        auto k=m.vertices.size();
        oval(m,{},{41,43,39},poppy);
        std::vector<V> line;
        for(int i=0;i<=42;i++){
            float q=i/42.f;
            line.push_back({q*32*std::cos(q*10),q*32*std::sin(q*10),39-14*q*q});
        }
        m.tube(line,4,milk,8);
        oval(m,{-23,20,6},{24,17,29},butter,-.59f);
        turn(m,k,shell,{0,0,a});
        b.grip(shell+rotateZ({-33,-18,15},a),.297f);
        b.play(shell,b.hit(.217f,.379f,.567f),b.hit(.614f,.708f,.794f),b.hit(.76f,.84f,.928f));
        p.stretch-=.124f*b.hit(.668f,.727f,.792f);
        break;
    }
    case 48:{
        float lift=b.go(.225f,.512f),pull=b.go(.466f,.713f),snap=b.go(.717f,.831f);
        V slice=mix({75,-24,6},{66,-103,37},lift)+V{-65*pull,-7*pull+67*snap,24*pull};
        oval(m,{93,-9,6},{46,8,42},milk);
        oval(m,{93,-17,6},{40,8,36},wood);
        oval(m,{93,-21,6},{37,6,34},butter);
        for(int i=0;i<4;i++)oval(m,{95+22*std::cos(i*1.57f),-26,6+20*std::sin(i*1.57f)},{8,3,6},rose);
        if(lift>.001f)for(int i=0;i<3;i++){
            V a{71+13.f*i,-22,3},e=slice+V{10.f*i-10,3,0};
            float delay=i*.021f,release=b.go(.675f+delay,.797f+delay);
            if(release<1){
                V slouch=mix(a,e,release);
                arc(m,slouch,mix(a,e,.46f+.54f*release)+V{6*std::sin(24*t+i),9*lift*(1-release),0},e,3.5f-1.35f*pull,butter);
            }
        }
        auto k=m.vertices.size();
        taper(m,{},10,24,24,butter,3);
        oval(m,{-10,0,0},{7,9,23},wood);
        for(float d:{-1.f,1.f})oval(m,{0,-1,10*d},{6,4,6},rose);
        turn(m,k,slice,{-.732f,0,-.294f*pull});
        b.grip(slice+V{-10,-12,12},.876f);
        b.play(slice,b.hit(.197f,.306f,.418f)+b.hit(.482f,.667f,.752f),b.hit(.682f,.77f,.912f),b.hit(.806f,.888f,.972f));
        break;
    }
    case 49:{
        float turnBack=b.go(.217f,.476f),fuse=b.hit(.317f,.458f,.54f),kick=wobble(t,.509f,.267f);
        V c{91+13*kick,-38,0};
        for(float j:{-1.f,1.f}){
            V wheel=c+V{18*j,17,10};
            ball(m,wheel,19,plum);
            ball(m,wheel+V{0,0,17},8,brass);
        }
        auto k=m.vertices.size();
        taper(m,{0,-41,0},65,19,13,teal);
        taper(m,{0,-42,0},12,22,22,brass);
        box(m,{0,16,0},{16,10,15},wood);
        float angle=.84f-1.824f*turnBack+.24f*kick;
        turn(m,k,c,{0,0,angle});
        m.rod(c+V{-18,13,21},c+V{-31,-1,23},3.1f,brass);
        b.grip(c+V{-31,-10,27},.322f);
        if(fuse>.001f)ball(m,c+V{-24,-8,26},7*fuse,glow);
        V end=c+rotateZ({0,-42,0},angle);
        for(int i=0;i<16;i++){
            float q=run(t,.501f+i*.004f,.8f+.01f*i);
            if(q<=0||q>=1)continue;
            V dest{-75+10.f*i,-7,7.f*i-7};
            V f=toss(end,dest,q,75+39*std::sin(23.f*i));
            box(m,f,{4,7,1.6f},i%3==0?mint:i%3==1?rose:butter,11*q+i*.3f);
        }
        b.play(end,b.hit(.166f,.274f,.402f),b.hit(.484f,.574f,.783f),b.hit(.738f,.824f,.957f),b.hit(.482f,.57f,.68f));
        break;
    }
    }
}
} // namespace detail
inline void act(Stage& s){
    detail::Beat beat(s);
    if(s.id<10)detail::mechanisms(beat);
    else if(s.id<20)detail::garden(beat);
    else if(s.id<30)detail::stunts(beat);
    else if(s.id<40)detail::magic(beat);
    else if(s.id<50)detail::pranks(beat);
}
} // namespace prune::sketch::plum
