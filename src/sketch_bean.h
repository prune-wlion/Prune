#pragma once
#include "sketch.h"

namespace prune::sketch::bean {
using namespace sculpt;
inline constexpr const char* titles[50]={
    "谁拔得动谁","抽纸变头巾","耳机太紧了","轮胎变泳圈","闹钟翻个面",
    "拉开一袋海","抓娃娃抓到我","吸尘器打喷嚏","头盔被没收","拆掉自己的围巾",
    "小鸭认错妈妈","河豚打嗝","借走寄居蟹的房","甩不掉的海星","海胆也要梳头",
    "海狮的顶球课","花园鳗捉迷藏","带海水上岸","鲸鱼送来一桶水","夹住了不放",
    "风车还我一口气","帆船上岸了","纸哨卷回来","汽水瓶塞逃跑","风箱给我充气",
    "吹弯小号","螺旋桨起飞","一口气全倒","最后一根蜡烛","对雪人哈气",
    "把自己刷成蓝莓","陶罐长歪了","拧出一颗大螺丝","熨平小脾气","肥皂打滑",
    "偷偷量身高","拳套从哪来","发条拧过头","蝴蝶结太大了","工具箱开走了",
    "冒芽的花盆","假装潜水艇","孔雀开屏挠到痒","谁咬了我的灯","破壳太早了",
    "芭蕾转过头","纸箱机器人","消防演习","恐龙帽打哈欠","谢幕还想再看一眼",
};

// A little workshop for the soloist. Props use full volumes and revolve
// parts around their own pivots. The head and skirt stay in the actor mesh.
using M=Material;
constexpr M chalk{0xffefd8},plum{0x563855},water{0x68bdd0},lagoon{0x397b89},
            iris{0x9482c1},peach{0xe27d65},sun{0xf4bd59},lemon{0xffdb83},
            foam{0xd5f6f1},ash{0x4a4961},mint{0x86c9ad},blue{0x5476af},
            silk{0xeab1d9},copper{0xb87357},steel{0x9dacbd,1,Metal};
inline float sn(float x){return std::sin(x);}
inline float cs(float x){return std::cos(x);}
inline float arc(float v){return 4*v*(1-v);}
inline V mix(V a,V b,float f){return a+(b-a)*f;}
struct Kit{
    sculpt::Mesh& m;
    Pose& z;
    float u;
    float a(float l,float r)const{return step(u,l,r);}
    float b(float l,float c,float r)const{return bump(u,l,c,r);}
    float g(float l,float h,float i,float r)const{return gate(u,l,h,i,r);}
    void eye(float aim,float height=0){
        z.yaw+=aim*.47f;z.pitch+=height*.23f;z.gazeX=aim;z.gazeY=height;
    }
    void face(float surprise,float closed,float smile=0){
        z.eyeOpen=(1+.37f*surprise)*(1-.94f*closed);
        z.eyeWide=1+.22f*surprise;z.curl=closed*(.54f-1.51f*smile);
        z.mouth=.88f*surprise;
    }
    void grasp(float x,float p=1){
        z.rub=x;z.dab=std::abs(x)*p;
        (x>0?z.tapLeft:z.tapRight)-=.58f*std::abs(x);
        z.bend+=.12f*x;
    }
    float top()const{return -100*(1+z.stretch+z.lift)*(1-z.tuck);}
    float brow()const{return 50*z.bend+100*z.sway;}
    void ball(V p,V radii,M c,float roll=0){
        m.ellipsoid(p,radii,c,{0,0,roll},16,10);
    }
    void bead(V p,float r,M c){m.ellipsoid(p,{r,r,r},c,{},12,8);}
    void link(V p,V q,float r,M c){
        m.rod(p,q,r,c);bead(p,r,c);bead(q,r,c);
    }
    void curve(V x,V c,V y,float r,M mat){
        std::vector<V> path;
        for(int j=0;j<=15;++j){
            float t=j/15.f;path.push_back(mix(mix(x,c,t),mix(c,y,t),t));
        }
        m.tube(path,r,mat,8);
    }
    void ribbon(const std::vector<V>& path,V half,M mat){
        auto start=mark();m.tube(path,1,mat,10);
        for(unsigned i=start;i<mark();++i){
            auto& v=m.vertices[i];const V n=v.n;
            v.p=v.p-n+V{n.x*half.x,n.y*half.y,n.z*half.z};
            v.n=unit({n.x/half.x,n.y/half.y,n.z/half.z});
        }
    }
    void loop(V p,float rx,float ry,float r,M mat,float pitch=0,float lo=0,float hi=tau){
        std::vector<V> path;
        for(int j=0;j<=32;++j){
            float t=lo+(hi-lo)*j/32;path.push_back(p+rotateX({rx*cs(t),ry*sn(t),0},pitch));
        }
        m.tube(path,r,mat);
    }
    // Rounded cuboids via a superellipsoid. A single watertight surface
    // keeps broad planes clean even on very small projected objects.
    void pad(V p,V r,M mat,float roll=0){
        if(r.x<=0||r.y<=0||r.z<=0)return;
        constexpr int n=16,k=10;
        auto f=[](float x){return std::copysign(std::pow(std::abs(x),.38f),x);};
        auto q=[](float x){return x*std::pow(std::abs(x),.62f);};
        auto front=m.add(p+V{0,0,r.z},{0,0,1},mat);
        auto back=m.add(p-V{0,0,r.z},{0,0,-1},mat);
        for(int j=1;j<k;++j)for(int i=0;i<n;++i){
            float t=i*tau/n,l=j*pi/k,h=sn(l);
            V v{cs(t)*h,sn(t)*h,cs(l)};
            V pos{r.x*f(v.x),r.y*f(v.y),r.z*f(v.z)};
            V normal=unit({q(v.x)/r.x,q(v.y)/r.y,q(v.z)/r.z});
            auto x=m.add(p+rotateZ(pos,roll),rotateZ(normal,roll),mat);
            auto y=i+1==n?x+1-n:x+1;
            if(j==1)m.tri(front,x,y);else m.quad(x-n,x,y,y-n);
            if(j==k-1)m.tri(x,back,y);
        }
    }
    unsigned mark()const{return unsigned(m.vertices.size());}
    void turn(unsigned first,V pivot,V r,V travel={}){
        for(unsigned j=first;j<m.vertices.size();++j){
            auto& v=m.vertices[j];v.p=pivot+rotate(v.p-pivot,r)+travel;v.n=rotate(v.n,r);
        }
    }
    void ground(unsigned first,float lift=0){
        float y=-1000;
        for(unsigned j=first;j<m.vertices.size();++j)y=std::max(y,m.vertices[j].p.y);
        for(unsigned j=first;j<m.vertices.size();++j)m.vertices[j].p.y-=y+lift+.75f;
    }
    void splash(V center,float progress,int count=6,float reach=56){
        if(progress<=0||progress>=1)return;
        for(int j=0;j<count;++j){
            float f=j/float(count-1),r=(4.5f+2*sn(j*2.f))*sn(progress*pi);
            V p=center+V{reach*(2*f-1)*progress,-(reach*(.6f+.43f*sn(2.f+j*5)))*arc(progress),
                          5+12*sn(2.f*j)};
            ball(p,{r,1.33f*r,r},j%2?water:foam,.5f-f);
        }
    }
    void first(int id){
        switch(id){
        case 0:{ // A suction cup locked to a moving scalp. It finally comes off.
            float stick=g(.12f,.21f,.45f,.53f),pull=b(.24f,.44f,.56f),
                  pop=a(.465f,.775f),hop=a(.775f,.89f),land=b(.46f,.55f,.69f);
            z.stretch=.245f*pull-.24f*land-.12f*b(.12f,.21f,.29f);
            z.bend=.36f*sn((u-.22f)*36)*stick;z.lag=-.41f*pull+.52f*land;
            eye(.91f*pop,.86f*(1-pop));face(pull+.58f*b(.51f,.64f,.77f),land,.1f);
            V q=mix({brow(),top()+3-29*(1-a(.04f,.19f)),0},{92,-4,24},pop);
            q.y-=47*arc(pop)+13*arc(hop);q.x+=9*hop;
            auto k=mark();
            ball(q+V{0,-9,0},{26,12,25},peach);
            loop(q,26,23,3.4f,copper,pi*.5f);
            m.rod(q+V{0,-12,0},q+V{0,-42,0},5,sun);
            link(q+V{-13,-42,0},q+V{13,-42,0},5.3f,plum);
            turn(k,q,{0,0,.22f*stick*sn(u*36)+tau*pop});break;
        }
        case 1:{ // One tissue keeps unspooling and ends up wrapped across the forehead.
            float draw=a(.16f,.53f),wrap=a(.52f,.78f),drop=a(.74f,.84f);
            grasp(g(.09f,.22f,.49f,.59f));z.bend-=.45f*draw*(1-wrap);
            z.stretch=-.12f*b(.22f,.40f,.54f)+.15f*b(.45f,.57f,.68f);
            eye(1-draw,wrap);face(b(.44f,.56f,.68f),g(.71f,.79f,.84f,.89f),.14f);
            pad({96,-24,32},{37,22,26},lagoon);
            ball({96,-47,32},{24,2,9},plum);
            V base=mix({96,-47,32},{43,-80,20},wrap);
            V tip=mix({76,-58,45},{-44,-92+11*drop,43},draw);
            std::vector<V> sheet;
            for(int j=0;j<20;++j){
                float f=j/19.f;
                V p=mix(base,tip,f);p.y-=arc(f)*(52*arc(draw)+42*arc(wrap));
                p.z+=arc(f)*19;p.y+=2*cs(f*16)-7*arc(f)*wrap;sheet.push_back(p);
            }
            ribbon(sheet,{7,12,6},chalk);
            ball(tip+V{-3,8,0},{8,17,6},chalk,-.46f);break;
        }
        case 2:{ // The ear pads close, spring apart, and turn into two earmuffs on top.
            float on=a(.04f,.25f),pinch=g(.27f,.42f,.54f,.69f),off=a(.55f,.78f);
            z.stretch=.15f*pinch-.16f*b(.55f,.665f,.78f);
            z.tuck=.19f*pinch;z.tapLeft=z.tapRight=.84f*pinch;
            z.lift=.105f*arc(off);face(arc(off),pinch+.77f*b(.8f,.9f,.98f),.8f*off);
            eye(.25f*sn(23*u),off+.4f*(1-on));
            float w=52-13*pinch-33*off;
            V c{0,top()+41*on-32*(1-on)-55*off-18*arc(off),0};
            loop(c,w,50-23*off,5.3f,plum,0,pi,tau);
            for(int sign:{-1,1}){
                V d=c+V{w*sign,0,0};
                pad(d,{12+3*off,26-9*off,21},iris,.16f*sign);
                ball(d+V{5.f*sign,0,17},{7,15-6*off,4},lemon);
            }break;
        }
        case 3:{ // A rolling tyre caught on an edge tips over into a swimming ring.
            float roll=a(.03f,.32f),flip=a(.34f,.69f),sink=b(.61f,.74f,.87f);
            eye(1-flip,.72f*arc(flip)-.58f*flip);grasp(g(.22f,.32f,.39f,.56f));
            z.stretch=.11f*arc(flip)-.20f*sink;z.tapLeft=.71f*sink;z.lag=.65f*sink;
            face(arc(flip),g(.72f,.81f,.89f,.98f),1);
            V c{103-13*roll-90*flip,-46+12*flip-90*arc(flip),59-59*flip};
            float r=33+34*flip;
            auto k=mark();
            loop(c,r,r,12,blue);
            for(int j=0;j<4;++j){
                float q=j*pi/2;
                loop(c,r,r,12.6f,chalk,0,q-.26f,q+.26f);
            }
            turn(k,c,{1.37f*flip,0,-1.82f*roll*(1-flip)});break;
        }
        case 4:{ // A failed attempt to silence the alarm makes the clock stand on its bells.
            float ring=g(.03f,.12f,.42f,.52f),flip=a(.41f,.68f),hit=b(.33f,.42f,.52f);
            z.tapRight=.94f*b(.22f,.32f,.42f)-.95f*hit;z.bend=.25f*hit;
            z.stretch=-.18f*hit+.095f*arc(flip);z.lag=-.44f*hit;
            eye(.83f,-.4f+.9f*arc(flip));face(.75f*flip,.87f*ring,0);
            V c{92,-47,31};auto k=mark();
            ball(c,{34,34,18},peach);ball(c+V{0,0,6},{29,29,15},chalk);
            for(float side:{-1.f,1.f}){
                link(c+V{15*side,25,0},c+V{19*side,37,0},3.8f,plum);
                ball(c+V{23*side,-29,0},{15,10,12},sun,.56f*side);
            }
            float h=2-17*flip;
            link(c+V{0,0,22},c+V{21*cs(h),21*sn(h),22},2.8f,plum);
            link(c+V{0,0,22},c+V{-10,-11,22},3,plum);
            bead(c+V{0,0,25},4,copper);
            turn(k,c,{0,0,.19f*sn(111*u)*ring+pi*flip});
            ground(k,4*std::abs(sn(110*u))*ring+47*arc(flip));break;
        }
        case 5:{ // A zip opens from the fold and a wave spills from the pouch.
            float unzip=a(.16f,.41f),spill=a(.36f,.78f),foamUp=arc(spill);
            grasp(g(.08f,.19f,.36f,.44f));eye(.9f-.85f*spill,-.62f+.7f*foamUp);
            z.stretch=-.16f*b(.49f,.58f,.70f);z.bend-=.26f*foamUp;
            z.lift=.094f*b(.61f,.73f,.85f);face(foamUp,b(.56f,.63f,.72f),.32f);
            pad({91,-26,22},{37,25,24},iris);
            pad({91,-45,22},{36,5+7*unzip,18},iris);
            for(int j=0;j<8;++j)for(int side:{-1,1}){
                float open=step(unzip,j*.105f,j*.105f+.18f);
                pad({119-8.f*j,-49+side*(2+open*7),43},{3,2.4f,5},lemon);
            }
            loop({119-58*unzip,-41,55},6,10,2.8f,chalk);
            if(spill>0){
                ball({51-62*spill,-5,57},{5+79*spill,4,26},water);
                float x=91-128*spill;
                ball({x,-9-25*foamUp,64},{40*foamUp,32*foamUp,16*foamUp},water,.18f);
                curve({x+10,-15,71},{x-6,-86*foamUp-6,73},{x-32,-35*foamUp-6,73},13*foamUp,water);
                for(int j=0;j<4;++j)bead({x-30+9*j,-6-(40+11*sn(j*.71f))*foamUp,78},8*foamUp,foam);
                splash({x,-14,65},spill,4,36);
            }break;
        }
        case 6:{ // Claw tries to lift the octopus. The claw opens after one soft stretch.
            float down=g(.05f,.27f,.59f,.81f),grip=g(.25f,.36f,.52f,.63f);
            float tug=b(.36f,.53f,.66f),land=b(.55f,.66f,.78f);
            z.stretch=.18f*tug-.24f*land;z.lift=.102f*tug;z.lag=-.75f*tug+.48f*land;
            z.tapLeft=.92f*tug;z.tapRight=.83f*tug;eye(.53f*sn(33*u)*tug,down);
            face(down,land+.73f*b(.77f,.87f,.99f),1);
            V p{0,-171+57*down-26*tug,7};
            m.rod({0,-188,7},p,4,ash);pad(p,{21,13,18},sun);
            for(float d:{-1.f,1.f}){
                V elbow=p+V{d*(55-15*grip),25,4},jaw=p+V{d*(50-25*grip),55,19};
                link(p,elbow,5.4f,steel);link(elbow,jaw,5.4f,lagoon);bead(elbow,8,sun);
                pad(jaw,{9,12,10},plum,.43f*d);
            }break;
        }
        case 7:{ // A vacuum pulls in a dust bunny and then blows it onto the dome.
            float suck=g(.1f,.31f,.44f,.55f),in=a(.13f,.39f),out=a(.51f,.80f);
            z.bend=.39f*suck-.27f*arc(out);z.stretch=.12f*suck-.18f*b(.74f,.82f,.93f);
            z.rub=.93f*suck;z.dab=.84f*suck;eye(.86f*(1-out),out);face(b(.48f,.59f,.71f),.84f*out);
            pad({115,-32,7},{27,25,22},lagoon);bead({117,-15,30},13,plum);
            curve({119,-47,14},{110,-109,46},{77,-47,45},6,steel);
            pad({73,-42,49},{12,19,14},sun,.35f);
            V c=mix({32,-17,73},{67,-42,62},in);
            c=mix(c,{brow(),top()-7,6},out);c.y-=58*arc(out);
            float r=1-.80f*in*(1-out);
            for(int j=0;j<6;++j)bead(c+V{14*r*cs(j*1.047f),7*r*sn(j*1.047f),0},9*r,iris);
            break;
        }
        case 8:{ // A horseshoe magnet lifts a little colander off the head.
            float catchUp=a(.27f,.51f),fly=a(.53f,.78f),tow=b(.22f,.36f,.51f);
            z.stretch=.20f*tow-.19f*b(.4f,.50f,.61f);
            eye(fly,.88f-.67f*fly);face(catchUp*(1-fly),.84f*b(.74f,.87f,.96f),1);
            V cap=mix({0,top()-1,0},{0,-114,0},catchUp)+V{99*fly,91*fly,0};
            ball(cap,{40,22,37},steel);loop(cap,42,32,4,ash,pi/2);
            for(int j=-1;j<=1;++j)bead(cap+V{13.f*j,-11,32},3,plum);
            V c=cap+V{0,-43-13*(1-a(.03f,.28f))-77*a(.795f,.94f),7};
            m.rod({c.x,-189,7},c+V{0,-18,0},2,ash);
            loop(c,19,19,8,peach,0,pi,tau);
            for(float d:{-1.f,1.f}){
                link(c+V{d*19,0,0},c+V{d*19,20,0},8,peach);
                pad(c+V{d*19,23,0},{8,7,9},chalk);
            }break;
        }
        case 9:{ // Pull the loose end and unwind an entire scarf into a ball of yarn.
            float undo=a(.21f,.76f),snag=b(.13f,.25f,.40f),swallow=b(.70f,.77f,.88f);
            grasp(g(.11f,.22f,.66f,.75f));eye(.84f*undo,-.45f);
            z.stretch=.14f*snag-.18f*swallow;z.bend-=.32f*snag;
            face(undo,.86f*swallow);
            V c{91+7*undo,-18-18*undo,56};
            for(int j=0;j<3;++j){
                float end=step(undo,j*.31f,j*.31f+.36f);
                if(end<1)loop({0,-36+8.f*j,0},63,61,6,mint,.5f*pi,0,tau*(1-end));
            }
            curve({50,-31,25},{74,-72,56},c,3.7f*(1-a(.66f,.77f)),lagoon);
            auto k=mark();
            float r=17+18*undo;
            bead(c,r,mint);
            for(int j=-1;j<=1;++j)loop(c+V{r*.26f*j,0,0},r*(1-.04f*j*j),r*(1-.04f*j*j),2.6f,lagoon,1.10f+.32f*j);
            turn(k,c,{.2f,0,-11*undo});ground(k,9*arc(undo));break;
        }
        }
    }
    void duck(V p,float k){
        ball(p,{21*k,15*k,16*k},sun);
        bead(p+V{-8,-14,0}*k,14*k,lemon);
        bead(p+V{-13,-18,11}*k,2.9f*k,plum);
        ball(p+V{-22,-9,5}*k,{10*k,4.8f*k,6*k},peach);
        ball(p+V{8,1,12}*k,{12*k,7*k,5*k},lemon,-.36f);
    }
    void waves(V p,float w){
        if(w<.01f)return;
        ball(p,{w,3,26},water);
        loop(p+V{0,-2,0},w*.79f,19,1.6f,foam,pi/2);
    }
    void spikes(V p,float r,float l,M c){
        for(int j=0;j<12;++j){
            float t=j*tau/12;
            V d{cs(t),sn(t),0};
            ball(p+d*(r+.30f*l),{l,3,4},c,t);
        }
    }
    void second(int id){
        switch(id){
        case 10:{ // One whistle calls a whole brood of bath ducks.
            float meet=a(.1f,.4f),train=a(.39f,.83f),quack=b(.32f,.41f,.54f);
            eye(.89f*meet-.72f*train,-.57f);face(quack,.92f*train,1);
            z.mouth=.84f*quack;z.bend=.21f*quack;z.tapRight=.81f*quack;
            z.stretch=.125f*quack-.131f*train;
            for(int j=0;j<3;++j){
                float f=a(.27f+.04f*j,.48f+.04f*j);
                if(f>0&&f<1)loop({23+43*f,-40-21*f,56},4+6*f,6+9*f,2*sn(pi*f),water);
            }
            for(int j=0;j<3;++j){
                float f=step(u,.05f+.15f*j,.36f+.16f*j);
                float x=126-55*f-108*train+51.f*j*train;
                float h=f*(1.07f-.10f*j);
                if(f>0)duck({x,-18-6*std::abs(sn(14*f+6*train)),73+2.f*j},h);
            }break;
        }
        case 11:{ // A harmless puff answers with an enormous spiny silhouette.
            float air=g(.17f,.44f,.53f,.64f),jump=a(.53f,.84f),gulp=b(.28f,.37f,.51f);
            float r=18+19*air;
            eye(.99f,-.39f+arc(jump));face(arc(jump),b(.40f,.54f,.66f));
            z.mouth=air;z.stretch=.1f*gulp-.18f*b(.49f,.61f,.73f);
            z.bend=.25f*gulp-.39f*b(.38f,.52f,.68f);
            V c{79+18*air+6*jump,-r-6-12*air-84*arc(jump),31};
            auto k=mark();
            ball(c+V{r+4,0,0},{9,14,8},peach);
            spikes(c,r,2+10*air,sun);bead(c,r,lemon);
            bead(c+V{-.58f*r,-.18f*r,.83f*r},4,ash);
            ball(c+V{-.92f*r,4,7},{6,4,5},peach);
            turn(k,c,{0,0,-tau*jump});waves({92,-4,24},49);break;
        }
        case 12:{ // The shell lifts. Two stalk eyes chase the thief until it is returned.
            float steal=g(.19f,.4f,.63f,.8f),peek=g(.37f,.47f,.61f,.77f);
            grasp(steal);eye(.92f,-.65f+.73f*steal);
            z.stretch=.13f*steal-.12f*b(.41f,.52f,.61f);face(peek,b(.77f,.88f,.95f),1);
            V q{94,-12,21};
            ball(q,{25,10,16},peach);
            for(int j:{-1,1}){
                V p=q+V{10.f*j,-7-35*peek,11};
                m.rod(q,p,3.2f,peach);bead(p,7,peach);bead(p+V{-2,0,5},3.5f,ash);
            }
            q=q+V{-40*steal,-24-36*steal,30};
            bead(q,25,iris);std::vector<V> spiral;
            for(int j=0;j<43;++j){
                float r=2+.49f*j,t=.34f*j-1.8f*steal;
                spiral.push_back(q+V{r*cs(t),r*sn(t),std::sqrt(626-r*r)});
            }
            m.tube(spiral,3.4f,chalk);break;
        }
        case 13:{ // A spinning star catches one cheek, then crawls to the crown.
            float toss=a(.22f,.47f),peel=a(.57f,.8f),shake=g(.41f,.51f,.65f,.81f)*sn(68*u);
            grasp(b(.14f,.25f,.39f));eye(.84f*(1-toss),peel-.34f);face(toss-peel,.84f*peel,1);
            z.bend+=.22f*shake;z.stretch=-.15f*b(.39f,.48f,.56f);
            V p=mix({89,-32,21},{26,-53,57},toss);
            p=mix(p,{0,-111,9},peel);p.y-=58*arc(toss)+16*arc(peel);p.x+=8*shake;
            for(int j=0;j<5;++j){
                float t=j*tau/5+tau*toss+2*peel+.2f*shake;
                V d{cs(t),sn(t),0};
                ball(p+d*14,{18,8.7f,8},peach,t);bead(p+d*19+V{0,0,7},2.8f,lemon);
            }
            bead(p,13,peach);break;
        }
        case 14:{ // The comb picks up the spines and leaves a smooth little pebble.
            float grow=g(.24f,.43f,.53f,.60f),snatch=a(.53f,.76f),brush=a(.14f,.48f);
            eye(.9f,-.48f-.25f*snatch);grasp(g(.06f,.15f,.68f,.84f));face(snatch,.61f*grow);
            V p{100,-34-13*grow+7*snatch,15};bead(p,25,iris);
            for(float x:{-8.f,8.f})bead(p+V{x,1,24},3.5f,plum);
            V comb{67+19*brush-35*snatch,-68+6*brush+29*snatch,48};
            pad(comb,{33,6,6},lemon);
            for(int j=-3;j<=3;++j)link(comb+V{8.f*j,0,0},comb+V{8.f*j,15,0},2.3f,sun);
            spikes(mix(p,comb+V{0,10,13},snatch),21-11*snatch,9+7*grow,plum);break;
        }
        case 15:{ // Learn to balance a beach ball. It bounces twice and deflates.
            float in=a(.02f,.27f),j1=a(.27f,.54f),j2=a(.54f,.76f),flat=a(.76f,.9f);
            float hit=b(.2f,.27f,.38f)+b(.48f,.54f,.63f)+b(.7f,.76f,.85f);
            z.stretch=-.165f*hit+.10f*arc(j1);z.tapRight=.81f*hit;z.bend=.21f*sn(u*18);
            eye(.75f*(1-in),1-flat);face(flat,.68f*hit);
            V p{brow()+53*(1-in),top()-28+22*flat-24*(1-in)-18*arc(j1)-18*arc(j2),2};
            auto k=mark();bead(p,29,water);
            for(int j=0;j<3;++j)loop(p,28,28,4.3f,j?chalk:peach,j*pi/3);
            turn(k,p,{0,0,tau*(in+j1+j2)*.57f});
            for(unsigned j=k;j<mark();++j){
                auto& v=m.vertices[j];v.p.y=p.y+(v.p.y-p.y)*(1-.82f*flat);
            }break;
        }
        case 16:{ // Each time zy watches one burrow the other one opens.
            float left=g(.11f,.25f,.32f,.41f),right=g(.35f,.47f,.55f,.66f),
                  both=g(.64f,.76f,.85f,.97f);
            eye(right-left,-.26f+.9f*both);face(both,b(.54f,.62f,.69f));z.bend=.42f*(right-left);
            for(float side:{-1.f,1.f}){
                float f=(side<0?left:right)+both;
                V p{side*79,-9,32},q=p+V{-side*16*f,-89*f,0};
                if(f>0){
                    float e=step(f,0,.12f);
                    curve(p,p+V{side*19,-54*f,0},q,8*e,mint);bead(q,12*e,mint);
                    bead(q+V{-4*side,-2,9}*e,3.5f*e,plum);
                }
                ball(p,{19,8,14},sun);
            }break;
        }
        case 17:{ // The diving helmet contains its very own tide.
            float drop=a(.04f,.3f),fill=g(.27f,.53f,.69f,.91f);
            z.stretch=-.12f*b(.19f,.3f,.43f);eye(.35f*sn(u*21),fill);
            face(fill,.93f*b(.75f,.87f,.97f),1);z.mouth=fill;
            V p{0,-118+51*drop,0};
            pad({110,-46,-1},{19,40,18},lagoon);
            pad({110,-81,0},{12,10,10},sun);
            curve(p+V{59,-14,0},{95,-151,0},{111,-87,0},5.5f,ash);
            loop({110,-47,18},10,10,3,lemon);
            loop(p,65,59,7,sun);loop(p,55,49,3,copper);
            for(float j:{-1.f,1.f})pad(p+V{j*63,0,-5},{11,21,17},lagoon);
            ball(p,{58,53,64},{0x91dcfc,.22f,Glass});
            if(fill>0){
                ball(p+V{0,39-26*fill,63},{48,23*fill,7},{0x4ba8d3,.60f,Glass});
                for(int j=0;j<4;++j){
                    float t=std::fmod(4*u+.26f*j,1.f);
                    bead(p+V{29+6*sn(8*t),26-61*t,65},5*sn(pi*t)*fill,foam);
                }
            }break;
        }
        case 18:{ // Whale jet launches a bucket. It lands on zy upside down.
            float spray=g(.19f,.35f,.50f,.63f),air=a(.38f,.76f),impact=b(.7f,.78f,.87f);
            grasp(b(.08f,.19f,.27f));eye(1-air,arc(air));face(spray,impact+.56f*a(.8f,.91f));
            z.stretch=-.19f*impact;
            waves({92,-4,12},53);V p{92,-28-6*spray,19};
            ball(p,{34,27,22},blue);bead(p+V{-17,-1,20},4,plum);
            for(float d:{-1.f,1.f})ball(p+V{39+5*d,-7,0},{8,16,6},blue,d*.69f);
            V bottom=p+V{0,-22,0};link(bottom,bottom+V{0,-53*spray,0},7,water);
            V c=mix(bottom+V{0,-18-53*spray,1},{0,top()-11,1},air);c.y-=40*arc(air);
            auto k=mark();pad(c,{26,17,22},sun);loop(c+V{0,-16,0},27,22,4,copper,pi/2);
            turn(k,c,{0,0,-pi*air});splash({0,-85,45},a(.74f,.97f),5,51);break;
        }
        case 19:{ // The crab grabs a fold. A tug leaves the crab holding thin air.
            float take=g(.14f,.27f,.57f,.67f),pull=b(.24f,.51f,.67f),jump=a(.56f,.84f);
            grasp(take);z.bend-=.50f*pull;z.lag=-.53f*pull;z.lift=.144f*arc(jump);
            eye(.91f,-.46f);face(take,b(.67f,.81f,.94f),1);
            V c{103-15*take+7*jump,-21-35*arc(jump),38};
            for(float j:{-1.f,1.f})for(float f:{.65f,1.f})
                link(c+V{j*16,5,0},c+V{j*(32*f),16,0},3.5f,copper);
            ball(c,{23,17,15},peach);
            for(float j:{-1.f,1.f}){
                bead(c+V{j*8,-12,9},5,plum);
                V claw=c+V{j*26,-10,15};
                link(c,claw,4,copper);
                for(float d:{-1.f,1.f})ball(claw+V{j*6,d*(7-4*take),0},{12,6,8},peach,d*.42f);
            }break;
        }
        }
    }
    // Follow the native mouth shader. Objects can meet its surface but do
    // not provide a second lip, a nozzle on the body or an extra limb.
    V lips()const{
        V p=rotateX(rotateY({0,-.19f,.9204f},z.yaw),-z.pitch);
        float t=(p.y+1)*.5f,s=1+z.stretch,r=50/std::sqrt(s);
        return {r*p.x+100*(z.sway+t*t*z.bend),-100*(t*s+z.lift),r*p.z};
    }
    void puff(float f,float end=74){
        if(f<=0)return;
        V start=lips();
        for(int j=-1;j<=1;++j){
            float w=.51f+.21f*sn(36*u+j);
            V c=mix(start,{end,start.y-6+13*j,59},w);
            ball(c,{13*f,2.5f*f,3*f},j?water:foam,.25f*j-.09f);
        }
    }
    void third(int id){
        switch(id){
        case 20:{ // The fan returns its stored momentum.
            float blow=g(.13f,.24f,.43f,.52f),back=g(.52f,.67f,.83f,.93f);
            eye(1,.2f);face(.35f*back,back);z.mouth=blow;
            z.stretch=.17f*b(.05f,.14f,.25f)-.11f*blow;
            z.bend=.22f*blow-.48f*back;z.lag=.54f*back*sn(80*u);
            z.tapRight=back;z.tapLeft=-.7f*back;
            V p{105,-74,18};
            ball({105,-6,4},{24,5,17},lagoon);m.rod({105,-6,4},p,5,lagoon);
            for(int j=0;j<4;++j){
                float t=j*pi/2+18*a(.16f,.54f)-22*a(.51f,.94f);
                ball(p+V{19*cs(t),19*sn(t),6},{22,11,7},j%2?sun:peach,t+.37f);
            }
            bead(p+V{0,0,14},9,chalk);puff(blow+.84f*back,91);break;
        }
        case 21:{ // Beach the little sailboat; concealed wheels let it roll home.
            float sail=a(.21f,.49f),land=a(.49f,.69f),back=a(.67f,.91f);
            float blow=g(.12f,.21f,.35f,.46f);eye(1,-.38f);
            z.bend=.24f*blow-.29f*back;face(land,.88f*back,1);z.mouth=blow;
            puff(blow,73);
            waves({33,-4,35},47);
            V c{49+62*sail-72*back,-16-29*arc(land)-9*land,68};
            ball(c,{37,14,15},copper);link(c,c+V{0,-57,0},3,ash);
            std::vector<V> sailPath;
            for(int j=0;j<9;++j)sailPath.push_back(c+V{2+1.36f*j,-58+5.26f*j,3+5*blow});
            auto sailBase=mark();ribbon(sailPath,{13,4,5},lemon);
            for(unsigned j=sailBase;j<mark();++j){
                auto& q=m.vertices[j].p;
                float f=std::clamp((q.y-c.y+58)/42,.03f,1.f);
                q.x=c.x+2+(q.x-c.x-2-11*f)*f+11*f;
            }
            for(float d:{-1.f,1.f}){
                V p=c+V{d*21,6+9*land,12};
                bead(p,9*land,plum);bead(p+V{4*cs(16*back),4*sn(16*back),7},3*land,chalk);
            }break;
        }
        case 22:{ // The party blower curls backward and taps the brow.
            float air=g(.17f,.34f,.51f,.7f),whip=b(.54f,.67f,.8f);
            eye(.93f,.4f*whip);z.stretch=.11f*b(.07f,.16f,.25f)-.11f*air;
            face(.82f*air,.94f*b(.62f,.71f,.83f));z.mouth=1;
            auto p=lips();p.z+=6;
            V tip=p+V{28+64*air-45*whip,-7-air*8-34*whip,7};
            curve(p,mix(p,tip,.50f)+V{17*whip,-49*whip,0},tip,6.8f,sun);
            for(int j=1;j<=5;++j){
                float f=j/6.f;
                V center=mix(p,tip,f)+V{8.5f*whip,-24.5f*whip,0}*arc(f);
                ball(center,{3*air,6.7f*air,7*air},j%2?peach:chalk,.21f);
            }
            std::vector<V> coil;
            for(int j=0;j<28;++j){
                float t=j*.36f,r=(18-j*.54f)*(1-.77f*air);
                coil.push_back(tip+V{r*cs(t),r*sn(t)-13,0});
            }m.tube(coil,4.6f,peach);
            link(tip,coil[0],5,peach);break;
        }
        case 23:{ // Press a soda bottle until its cork ricochets off the crown.
            float press=g(.13f,.29f,.43f,.48f),fly=a(.41f,.63f),bounce=a(.63f,.87f);
            eye(.93f-fly-bounce,.87f*arc(fly));grasp(press);
            z.stretch=-.16f*press-.17f*b(.57f,.64f,.77f);
            face(b(.42f,.53f,.64f),b(.58f,.65f,.73f));z.lag=-.62f*press;
            V c{88,-32+6*press,38};
            pad(c,{26+6*press,30-6*press,25},lagoon);
            pad(c+V{0,-34,0},{11,16,12},water);
            loop(c+V{0,-46,0},13,13,4,chalk,pi/2);
            ball(c+V{0,0,23},{13,12,6},lemon);
            V cork=mix(c+V{0,-58,0},{0,top()-10,9},fly);
            cork=mix(cork,{-75,-17,17},bounce);cork.y-=64*arc(fly)+57*arc(bounce);
            pad(cork,{13,11,13},copper,tau*fly+3*1.57f*bounce);
            splash({88,-70,44},a(.43f,.76f),7,44);break;
        }
        case 24:{ // Every squeeze of a concertina makes zy rounder. A valve releases it.
            float press=g(.13f,.24f,.29f,.35f)+g(.39f,.48f,.53f,.59f)+g(.61f,.69f,.75f,.82f);
            float full=step(u,.16f,.72f)*(1-a(.72f,.85f)),vent=b(.71f,.78f,.93f);
            eye(1,-.38f);grasp(press);face(full,vent);
            z.mouth=vent;z.stretch=-.28f*full+.18f*vent;z.bend-=.28f*vent;
            z.lag=.7f*full;z.tapLeft=.92f*vent;
            for(int j=0;j<7;++j){
                V p{97,-9-(8-4*press)*j,36};
                pad(p,{(j==0||j==6)?32.f:27.f,6,20},(j==0||j==6)?copper:(j%2?iris:plum));
            }
            V valve={62,-31,40};
            link({76,-13,35},valve,4.7f,steel);
            pad(valve,{6,9,7},sun);
            puff(vent);break;
        }
        case 25:{ // The brass horn bends around and answers right next to the ear.
            float air=g(.14f,.29f,.53f,.62f),bend=a(.32f,.63f),loud=g(.57f,.65f,.78f,.9f);
            eye(.79f-.91f*bend,.46f*bend);face(bend,.97f*loud);z.mouth=1;
            z.stretch=-.19f*loud;z.bend=-.25f*loud;z.tapLeft=.94f*loud;
            V c=lips()+V{1,0,6},elbow{78,-47,52},bell{119-73*bend,-65-55*bend,36};
            curve(c,{58,-20,57},elbow,5,sun);
            loop({61,-27,56},21,11,4,lemon);
            for(int j=0;j<3;++j){
                float x=48+j*12.f;
                link({x,-23,56},{x,-50,56},3.2f,copper);
                pad({x,-51+4*air,58},{5,3,5},chalk);
            }
            curve(elbow,{87+59*bend,-58-60*bend,36},bell,7,sun);
            auto k=mark();
            for(int j=0;j<6;++j){
                float r=7+.56f*j*j;
                ball(bell+V{j*4.f,0,0},{4.3f,r,r},lemon);
            }
            auto l=mark();loop(bell+V{21,0,0},22,22,3,sun);
            ball(bell+V{21,0,0},{20,19,3},copper);
            turn(l,bell+V{21,0,0},{0,-pi/2,0});
            turn(k,bell,{0,-.8f,-.2f-3.7f*bend+.12f*sn(95*u)*air});break;
        }
        case 26:{ // A rotor lifts the cap instead of carrying the passenger.
            float spin=a(.13f,.85f),hop=b(.28f,.45f,.53f),detach=a(.44f,.82f);
            eye(.8f*detach,1);face(detach,b(.46f,.55f,.65f));
            z.lift=.16f*hop;z.stretch=.105f*hop-.21f*b(.46f,.54f,.66f);
            z.lag=-.64f*hop;z.tapRight=.77f*hop;
            V c=mix({0,top()+2,0},{100,-17,10},detach);c.y-=31*arc(detach);
            ball(c,{33,16,29},blue);link(c,c+V{0,-27,0},4,sun);
            for(float d:{-1.f,1.f}){
                float th=16*pi*spin;
                V p=c+V{25*d*cs(th),-29+4*d*sn(th),25*d*sn(th)};
                auto k=mark();ball(p,{25,5,10},peach);turn(k,p,{0,-th,0});
            }break;
        }
        case 27:{ // Air bowling. The last pin rocks upright again.
            float blow=g(.14f,.24f,.38f,.53f);
            eye(.89f,-.44f);z.bend=.24f*blow;z.stretch=.16f*b(.04f,.15f,.27f)-.11f*blow;
            face(b(.65f,.81f,.94f),b(.42f,.57f,.72f),1);z.mouth=blow;puff(blow,86);
            for(int j=2;j>=0;--j){
                V p{49+27.f*j,-25,69-28.f*j};auto k=mark();
                float f=a(.27f+j*.07f,.50f+j*.07f)-(j==2?a(.57f,.77f):0);
                ball(p+V{0,9,0},{12,18,12},chalk);
                link(p,p+V{0,-17,0},6,peach);bead(p+V{0,-21,0},9,chalk);
                turn(k,p,{0,0,1.50f*f});ground(k,5*arc(f));
            }break;
        }
        case 28:{ // Candles go out in a row, then relight from the other end.
            float air=g(.1f,.24f,.42f,.54f),back=a(.64f,.83f);
            z.bend=.27f*air-.36f*back;eye(.92f,back*.44f);face(back,b(.37f,.47f,.59f));
            z.mouth=std::max(air,back);puff(air);
            for(int j=0;j<3;++j){
                float h=38+12.f*j;
                V p{61+j*31.f,-h,63-19.f*j};
                link(p,{p.x,-11,p.z},10,j==1?iris:lagoon);
                m.rod(p,p+V{0,-18,0},2.6f,ash);
                float flame=1-a(.23f+.07f*j,.31f+.07f*j)+a(.75f-.09f*j,.83f-.09f*j);
                V fire=p+V{11*air,-24+4*air-.04f*j,0};
                ball(fire,{8*flame,15*flame,7*flame},sun,.85f*air);
                bead(fire+V{0,4,6},5*flame,lemon);
            }break;
        }
        case 29:{ // Warm breath melts the snowman, leaving its little nose on the ice.
            float air=g(.14f,.31f,.57f,.69f),melt=a(.29f,.71f),roll=a(.62f,.86f);
            eye(.98f,-.4f*melt);z.bend=.18f*air;face(melt,b(.17f,.34f,.53f));
            z.mouth=air;puff(air);waves({94,-4,14},48*melt);
            V p{95,-31+25*melt,18},head=p+V{0,-42+37*melt,0};
            ball(p,{29+6*melt,29-26*melt,26},foam);
            ball(head,{23,24-20*melt,22},chalk);
            for(float d:{-1.f,1.f})bead(head+V{8*d,-5,19},4*(1-melt),plum);
            V nose=mix(head+V{-9,3,20},{45,-9,69},roll);nose.y-=8*arc(roll);
            ball(nose,{13,6,7},peach,.4f+3*roll);
            pad(head+V{0,-25+17*melt,0},{20,9,17},blue,.21f*melt);break;
        }
        }
    }
    void fourth(int id){
        switch(id){
        case 30:{ // A paint roller leaves a cap of wet glaze. Shake it off.
            float paint=a(.17f,.51f),shake=g(.52f,.62f,.77f,.88f),tilt=sn(68*u)*shake;
            float coat=paint*(1-a(.67f,.85f));
            z.bend=.36f*tilt;z.stretch=-.12f*arc(paint);eye(.98f-1.3f*paint,.71f);
            face(paint-shake,shake);grasp(g(.08f,.18f,.53f,.61f));
            float back=a(.54f,.80f);
            V q{99-137*paint+133*back,-33-85*sn(pi*paint)-69*paint+76*back,6};
            V grip{63+18*back,-28+6*back,39};
            link(grip,grip+V{10,-13,0},6,copper);
            link(grip+V{10,-13,-11},q+V{31,0,0},3.7f,steel);
            m.rod(q+V{-27,0,0},q+V{27,0,0},16,blue,20);
            bead(q+V{29,0,0},6,sun);
            if(coat>0) {
                ball({brow(),top()+10,0},{39*coat,15,41*coat},blue);
                for(int j=-1;j<=1;++j)ball({brow()+19*j,top()+18,32},
                       {9*coat,13*coat,8*coat},blue);
            }
            splash({0,-89,29},a(.65f,.89f),6,74);break;
        }
        case 31:{ // On the potter's wheel the clay twirls up almost as high as zy.
            float spin=a(.04f,.82f),up=a(.14f,.48f),fall=a(.53f,.77f);
            grasp(g(.07f,.18f,.48f,.59f));eye(.98f,-.63f+up-.42f*fall);
            z.stretch+=.16f*up-.26f*fall;face(fall,b(.32f,.46f,.55f),1);
            ball({95,-10,18},{43,9,35},ash);
            for(int j=0;j<12;++j){
                float f=j/11.f,diameter=22+8*sn(f*tau)+6*fall;
                V p{94+21*fall*f*f,-20-j*(1+6*up-3*fall),18};
                ball(p,{diameter,9,diameter},j==9?chalk:copper);
                if(j%3==0)bead(p+V{diameter*cs(23*spin),0,diameter*sn(23*spin)},3.6f,lemon);
                if(j==11)ball(p+V{0,-7,0},{16,4,14},plum);
            }break;
        }
        case 32:{ // A service hatch screw unthreads like a spring and shoots out.
            float unwind=a(.15f,.52f),fly=a(.52f,.86f);
            grasp(g(.07f,.18f,.47f,.61f));z.bend+=.13f*sn(74*u)*(1-fly);
            eye(1-.98f*fly,-.5f+unwind);face(unwind,b(.56f,.65f,.75f));
            pad({95,-17,11},{39,16,24},lagoon);
            V q{95-29*arc(fly),-52-28*unwind-49*arc(fly)+42*fly,11};
            auto k=mark();
            m.rod(q,q+V{0,46,0},8,steel);
            for(int j=0;j<5;++j)ball(q+V{0,10+8.f*j,0},{12,4,12},ash,.24f);
            pad(q,{21,11,16},steel);pad(q+V{0,-2,14},{15,2.8f,3},plum,17*unwind);
            turn(k,q,{0,0,-pi*fly});break;
        }
        case 33:{ // A toy iron presses the soft body into a pancake, then a full recoil.
            float pass=g(.08f,.38f,.53f,.74f),press=g(.22f,.37f,.56f,.68f),pop=b(.63f,.71f,.86f);
            z.stretch=-.355f*press+.19f*pop;z.lag=.64f*press-.48f*pop;
            z.bend=-.21f*b(.18f,.31f,.4f);eye(1-pass,.8f);
            face(pop,.92f*press);z.irritation=a(.77f,.90f);
            V q{92*(1-pass),-9-72*arc(pass)-60*pass,22};
            pad(q,{48,7,24},steel);
            ball(q+V{4,-8,0},{39,14,22},water);
            loop(q+V{10,-17,0},21,20,5.7f,ash,0,pi,tau);
            for(int j=0;j<3;++j){
                float t=std::fmod(u*4+j*.33f,1.f);
                bead(q+V{-38,-9-42*t,3},11*sn(pi*t)*press,foam);
            }break;
        }
        case 34:{ // The bar slides under the skirt and skates out the other side.
            float rub=g(.11f,.22f,.43f,.53f),slip=a(.39f,.71f),jump=arc(slip);
            float panic=b(.55f,.7f,.85f);
            z.tapRight=rub*sn(71*u);z.lift=.163f*jump;z.stretch=.09f*jump-.23f*panic;
            z.bend=.21f*rub-.46f*panic;z.lag=.62f*jump;
            eye(.9f-1.8f*slip,-.5f);face(jump,.79f*panic);
            pad({74-146*slip-7*z.tapRight,-9,43-28*jump},{26,8,20},mint,.06f*rub);
            waves({0,-4,38},81*a(.13f,.54f));
            for(int j=0;j<8;++j){
                float t=step(u,.15f+j*.046f,.52f+j*.046f);
                bead({52+11*sn(4*j)-83*t,-13-62*t,61},10*sn(pi*t),foam);
            }break;
        }
        case 35:{ // A tiptoe stretch wins one mark before the tape snaps back.
            float up=g(.11f,.30f,.6f,.74f),cheat=g(.33f,.43f,.53f,.59f),snap=b(.6f,.70f,.77f);
            z.lift=.14f*cheat;z.stretch=.16f*cheat-.17f*snap;eye(.97f,.9f*up);
            face(snap,b(.36f,.48f,.56f),1);z.tapRight=.93f*snap;
            V base{78,-26,23};bead(base,25,sun);bead(base+V{0,0,19},11,plum);
            float h=87*up+30*cheat;
            pad(base+V{0,-h*.5f,0},{11,h*.5f+2,4},lemon);
            for(int j=1;j<=12;++j)if(h>10*j)
                pad(base+V{-4,-10.f*j,5},{(j%3)?4.f:8.f,1.35f,2},plum);
            pad(base+V{-31*up,-h,4},{12+32*up,5,9},blue);break;
        }
        case 36:{ // A boxing glove reaches the cheek and folds back into its own box.
            float arm=a(.11f,.29f),shoot=g(.33f,.41f,.51f,.72f);
            float hit=b(.36f,.45f,.61f),anger=a(.59f,.83f);
            grasp(b(.1f,.23f,.34f));z.bend-=.49f*hit;z.stretch=-.17f*hit;
            z.dent=.28f*hit;z.dentX=.83f;z.dentY=.1f;z.irritation=anger;
            eye(1,0);face(b(.29f,.37f,.46f),hit);
            pad({111,-32,21},{30,31,25},iris);
            bead({80,-39,26},10-5*arm,sun);
            V p{107-67*shoot,-42-12*shoot,48};
            std::vector<V> spring;
            for(int j=0;j<=52;++j){
                V c=mix(p+V{14,0,0},{119,-45,40},j/52.f);
                spring.push_back(c+V{0,11*sn(j*.56f),12*cs(j*.56f)});
            }
            m.tube(spring,3,steel);
            ball(p,{22,20,18},peach);bead(p+V{2,14,12},12,peach);
            pad(p+V{20,0,0},{7,20,18},chalk);
            pad(p+V{20,0,19},{5,9,2},copper);break;
        }
        case 37:{ // Turn a wind-up key: the toy is zy.
            float wind=a(.09f,.37f),drive=g(.36f,.42f,.77f,.88f);
            float t=3*tau*wind-4*tau*a(.37f,.85f),beat=drive*sn(55*u);
            z.tapLeft=beat;z.tapRight=-beat;z.bend=.21f*beat;
            z.stretch=.14f*std::abs(beat)-.26f*a(.77f,.94f);
            z.yaw=.49f*beat;z.eyeWide=1+.25f*drive;z.eyeOpen=1-.94f*a(.80f,.95f);
            z.curl=.82f*a(.79f,.94f);V p{44,-49+8*a(.79f,.94f),6};
            m.rod(p,p+V{34,0,0},6,sun);
            auto k=mark();
            for(float d:{-1.f,1.f})loop(p+V{40,18*d,0},14,16,5.4f,sun);
            turn(k,p,{t,0,0});break;
        }
        case 38:{ // A tiny machine sends out a bow so wide it hides the seamstress.
            float sew=g(.07f,.17f,.54f,.68f),wide=a(.27f,.66f),tie=a(.66f,.84f);
            z.tapRight=sew*sn(62*u);z.stretch=.13f*wide-.28f*tie;
            eye(.81f-wide,-.36f);face(wide,b(.16f,.26f,.38f),1);
            pad({101,-10,2},{42,9,20},lagoon);
            pad({122,-46,0},{15,38,14},water);pad({100,-76,0},{34,12,16},water);
            bead({127,-74,18},13,chalk);
            link({77,-77,7},{77,-23+7*z.tapRight,7},3.3f,ash);
            float r=wide-.49f*tie;
            V p{74*(1-wide),-23-35*wide+36*tie,69};
            for(float d:{-1.f,1.f})
                ball(p+V{d*34*r,0,0},{40*r,29*r,17*r},iris,d*.16f);
            bead(p,17*r,lemon);break;
        }
        case 39:{ // The toolbox sprouts a chimney and wheels and chugs away.
            float pop=a(.21f,.47f),drive=a(.49f,.86f),stop=b(.79f,.87f,.96f);
            grasp(b(.11f,.20f,.34f));eye(1-1.9f*drive,-.42f);face(pop,stop,1);
            V c{86-135*drive,-25-13*pop-2*sn(drive*19),68};
            pad(c,{40,21,19},peach);loop(c+V{14,-18,0},18,17,4,plum,0,pi,tau);
            pad(c+V{18,-22*pop,0},{16,19,16},sun);
            pad(c+V{-20,-28*pop,0},{8,15,9},ash);
            pad(c+V{-20,-42*pop,0},{12,5,10},ash);
            for(float d:{-1.f,1.f}){
                V p=c+V{24*d,22,16};
                bead(p,14*pop,plum);bead(p+V{6*cs(10*drive),6*sn(10*drive),12},4*pop,lemon);
            }
            for(int j=0;j<3;++j){
                float t=std::fmod(3*drive+j*.33f,1.f);
                bead(c+V{-19+47*t,-41-42*t,0},11*sn(t*pi)*pop,steel);
            }break;
        }
        }
    }
    // A soft seed-shaped blade, with its root at the pivot.
    void blade(V p,float l,float w,float angle,M c){
        ball(p+V{.5f*l*sn(angle),-.5f*l*cs(angle),0},{w,.51f*l,w*.56f},c,angle);
    }
    void fifth(int id){
        switch(id){
        case 40:{ // Hide under a terracotta pot until a telltale sprout appears.
            float hide=g(.06f,.28f,.62f,.83f),grow=a(.35f,.62f),peek=a(.63f,.84f);
            z.stretch=-.29f*hide;z.bend=.18f*hide*sn(40*u);eye(peek,1);
            face(peek,b(.24f,.34f,.46f));
            V p{brow(),top()-22+13*hide,1+15*hide};
            float wide=38+42*hide, deep=31+34*hide;
            // A hollow tapered pot. The skirt becomes a brim as it rises.
            for(int j=0;j<=28;++j){
                float t=tau*j/28;
                V d{cs(t),0,sn(t)},n=unit(d+V{0,-.39f,0});
                auto i=m.add(p+d*(wide-.39f*deep),n,copper);
                m.add(p+d*wide+V{0,deep,0},n,copper);
                if(j)m.quad(i-2,i-1,i+1,i);
            }
            ball(p,{wide-.39f*deep,5,wide-.39f*deep},copper);
            loop(p+V{0,deep,0},wide,wide,7,peach,pi/2);
            if(grow>0){
                V stem=p+V{0,-27*grow,0};
                m.rod(p,stem,3.5f,mint);
                blade(stem,27*grow,9*grow,-1.1f,mint);
                blade(stem,34*grow,11*grow,.82f,lagoon);
            }break;
        }
        case 41:{ // Periscope looks both ways. An unexpected leak turns the bow around.
            float dive=g(.16f,.36f,.57f,.76f),scope=g(.28f,.42f,.57f,.67f),leak=a(.5f,.87f);
            z.stretch=-.29f*dive;z.bend=.32f*b(.56f,.7f,.85f);z.lift=.06f*arc(leak);
            eye(cs(14*u)*scope,-.72f*dive);face(arc(leak),.81f*b(.2f,.34f,.52f));
            waves({11,-4,37},103);
            V c{0,-28+4*dive,53};
            ball(c,{75,27-4*dive,31},sun);
            for(int j=-1;j<=1;++j){
                V p=c+V{33.f*j,0,27-4.f*std::abs(j)};
                bead(p,13,copper);bead(p+V{0,0,5},10,blue);
            }
            V tip{26*cs(15*u),top()-14-31*scope,-16};
            link({0,top()+9,-16},{0,tip.y,-16},6,lagoon);link({0,tip.y,-16},tip,7,lagoon);
            bead(tip,9,water);splash({69,-11,63},leak,7,56);break;
        }
        case 42:{ // A peacock fan unfolds. Its own feathers tickle both cheeks.
            float open=g(.06f,.36f,.64f,.83f),tickle=g(.35f,.5f,.65f,.74f),sneeze=b(.62f,.73f,.86f);
            z.bend=.22f*sn(40*u)*tickle;z.stretch=.13f*open-.29f*sneeze;
            z.tapRight=z.tapLeft=.87f*sneeze;eye(.63f*sn(36*u)*tickle,.42f);
            face(sneeze,.87f*tickle,.19f);z.mouth=sneeze;
            for(int j=-4;j<=4;++j){
                float t=j*(.05f+.196f*open)+.07f*sn(30*u+j)*tickle;
                float r=85+60*open-8*std::abs(j);
                V c{0,-16,-37.f-std::abs(j)*4};
                blade(c,r,20,t,j%2?lagoon:mint);
                V p=c+V{(r-17)*sn(t),-(r-17)*cs(t),12};
                ball(p,{10,13,6},lemon,t);bead(p+V{0,0,4},8,blue);
            }
            splash({0,-31,61},a(.68f,.91f),4,64);break;
        }
        case 43:{ // Angler-fish disguise. A fish nips the lure and stretches the stem.
            float cast=a(.08f,.25f),tug=g(.31f,.47f,.56f,.71f),swim=g(.1f,.35f,.54f,.84f);
            z.bend=.36f*tug-.26f*b(.55f,.7f,.85f);
            z.stretch=.12f*tug-.15f*b(.6f,.69f,.82f);eye(.92f,.88f-.84f*tug);
            face(tug,.83f*b(.72f,.82f,.93f));
            V end{13+39*cast+32*tug,-93+22*tug,22};
            curve({brow(),top()+5,0},{20,-175,0},end,4,lagoon);
            bead(end,14-5*tug,{0xffd373,1,Glow});
            float y=arc(swim);V p=mix({101,-18,20},end+V{24,0,5},swim);p.y-=31*y;
            waves({99,-4,2},48);
            ball(p,{20,15,12},peach,.22f*y);ball(p+V{23,1,0},{7,12,6},sun);
            bead(p+V{-10,-4,10},3.5f,plum);break;
        }
        case 44:{ // Hatch, try the shell again, then wear the smaller half.
            float hatch=a(.15f,.4f),drop=a(.38f,.64f),again=b(.65f,.75f,.90f);
            z.stretch=-.22f+.31f*hatch-.22f*again;
            eye(.78f*drop,arc(hatch));face(arc(hatch),.98f*a(.65f,.83f),1);
            V p{0,-33+14*hatch,54};ball(p,{61,32-14*hatch,29},chalk);
            V lid{13*drop,-60-55*hatch-38*arc(hatch)-1*drop+21*again,58-56*hatch};
            float w=60-19*drop;
            ball(lid,{w,36-18*drop,43},chalk,.28f*drop);
            for(int j=-2;j<=2;++j){
                ball(p+V{20.f*j,-21+9*hatch+2.f*j*j,10},{12,19-5*hatch,15},chalk,j*.2f);
                ball(lid+V{j*w*.33f,24-12*drop,10},{13,12,13},chalk);
                bead(p+V{16.f*j,0,28-j*j*1.2f},4+2*cs(2.f*j),sun);
            }break;
        }
        case 45:{ // A spinning tutu slows down a beat later than its owner.
            float twirl=a(.18f,.65f),coast=a(.57f,.83f),dizzy=g(.61f,.71f,.83f,.97f);
            z.yaw=pi*(twirl-coast);z.lift=.115f*arc(twirl);z.stretch=.14f*arc(twirl)-.18f*arc(coast);
            z.bend=.33f*dizzy*sn(47*u);z.tapLeft=.9f*arc(coast);
            face(dizzy,.94f*arc(twirl),1);
            for(int j=0;j<14;++j){
                float t=tau*(j/14.f+twirl+.48f*coast);
                ball({59*cs(t),-25-100*z.lift+4*sn(4*t),59*sn(t)},{19,11,16},j%2?iris:silk,.31f*cs(t));
            }
            loop({brow(),top(),0},23,18,4,sun,pi/2);
            for(int j=-1;j<=1;++j)bead({brow()+16*j,top()-10+4*std::abs(j),12},7,j?sun:lemon);
            break;
        }
        case 46:{ // The cardboard robot overloads; the hatch opens and a real face peeks out.
            float box=g(.06f,.21f,.74f,.92f),signal=g(.19f,.29f,.46f,.62f),peek=a(.51f,.75f);
            float power=.5f+.5f*sn(33*u);
            z.stretch=-.12f*box+.089f*signal*power;
            eye(.72f*peek,0);face(peek,.94f*b(.72f,.83f,.97f),1);
            V c{0,-125+65*box,57};
            for(float d:{-1.f,1.f})pad(c+V{54*d,0,0},{11,41,14},copper);
            pad(c+V{0,-30,0},{53,12,14},sun);
            pad(c+V{0,31,0},{53,9,14},sun);
            link(c+V{0,-34,0},c+V{12*signal*sn(31*u),-56,0},3.5f,ash);
            bead(c+V{12*signal*sn(31*u),-56,0},8,peach);
            auto k=mark();
            pad(c,{49,23,8},lagoon);
            for(float d:{-1.f,1.f})ball(c+V{d*20,-2,8},{9,9+6*signal*power,5},lemon);
            turn(k,c+V{0,-21,0},{2.38f*peek,0,0});break;
        }
        case 47:{ // The first jet misses. The recoil sends a second jet onto the candle.
            float shoot=g(.16f,.25f,.36f,.42f)+g(.48f,.57f,.72f,.82f);
            float correct=a(.36f,.52f),out=a(.6f,.74f);
            z.bend=-.27f*shoot;z.stretch=-.14f*shoot;eye(1,-.48f);
            face(1-correct,b(.78f,.89f,.99f),1);z.mouth=shoot;
            V hat{brow(),top()+4,0};
            ball(hat,{36,23,26},peach);loop(hat,43,37,4,copper,pi/2);bead(hat+V{0,-13,25},8,lemon);
            pad({112,-21,22},{24,19,19},copper);
            for(int j=-1;j<=1;++j)
                ball({112+11.f*j,-57,25},{12*(1-out),(23+5*sn(42*u+j))*(1-out),9},j?peach:lemon,.21f*j);
            V lip=lips();
            if(shoot>0){
                V end=mix(lip,{112,-15-38*correct,42},shoot);
                curve(lip, mix(lip,end,.5f)+V{0,-37*correct,0},end,5*shoot,water);
                splash(end,shoot,4,21);
            }
            splash({110,-53,42},out,6,38);break;
        }
        case 48:{ // A costume dinosaur yawns so deeply it swallows the wearer.
            float close=g(.3f,.47f,.61f,.81f),bite=b(.39f,.5f,.68f);
            z.stretch=-.16f*close+.14f*b(.23f,.34f,.43f);
            eye(.62f*(1-close),.85f);face(1-close,bite);
            V head{3,-99+42*close,43};
            ball(head,{62,26,35},mint);
            for(float d:{-1.f,1.f}){
                bead(head+V{29*d,-18,19},14,foam);
                bead(head+V{29*d,-18,31},7,plum);
                bead(head+V{10*d,6,34},4,lagoon);
            }
            for(int j=-2;j<=2;++j)
                ball(head+V{21.f*j,21-2.f*j*j,22},{6,11,6},chalk);
            ball({0,-18-10*close,58},{59,16,29},mint);
            break;
        }
        case 49:{ // One final bow, the curtains shut, then a last peek through the gap.
            float shut=g(.26f,.5f,.65f,.83f),bow=b(.06f,.21f,.32f),reveal=b(.68f,.80f,.89f);
            z.bend=.28f*reveal;z.stretch=-.25f*bow+.1f*reveal;z.pitch=-.29f*bow;
            z.tapRight=.95f*reveal;z.tapLeft=-.60f*reveal;face(reveal,bow+b(.83f,.91f,.98f),1);
            link({-91,-139,81},{92,-139,81},5,sun);
            for(float d:{-1.f,1.f}){
                float w=27+65*shut;
                for(int j=0;j<6;++j){
                    float x=(86-w*j/6)*d;
                    V center{x,-72,81+4*cs(j*pi)};
                    pad(center,{8+5*shut,65+3*sn(j*2.f),9},j%2?iris:plum);
                    bead({x,-133,88},4.3f,lemon);
                }
            }break;
        }
        }
    }
};
inline void act(Stage& s){
    Kit k{s.m,s.z,s.u};
    if(s.id<10)k.first(s.id);
    else if(s.id<20)k.second(s.id);
    else if(s.id<30)k.third(s.id);
    else if(s.id<40)k.fourth(s.id);
    else k.fifth(s.id);
}
} // namespace prune::sketch::bean
