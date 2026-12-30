#pragma once
#include "sketch.h"
#include "sketch_plum.h"

namespace prune::sketch::duo {
using namespace sculpt;
inline constexpr const char* titles[50]={
    "跷跷板飞鸭","甩绳掀翻了搭档","蹦床接错星","小云朵降落伞","手风琴夹扁了",
    "帽子逆风飞","快递在头顶开花","气球吹过头","一列毛虫","小火车抢跑",
    "爆米花火山","煎饼翻面翻远了","谁在吸面条","西瓜里面有棵树","蜡烛吹成了奶油冠",
    "呛人的柠檬","偷糖被抓包","水杯接力漏水","小鱼逃出冰块","烤串大逃亡",
    "一副眼镜分着戴","有条蛇想加入","转错了的魔术箱","水晶球里的流星雨","捉到自己的蝴蝶结",
    "鼓得太用力","水桶扣住了救兵","转盘把奖品甩了","两面锣夹住了花","积木的最后一块",
    "刚破壳就认错了","蒲扇赶不走的蜗牛","一顶帽子两朵花","池塘里的吻","升空前拆了篮子",
    "抢走眼镜的螃蟹","睡在叶子里的瓢虫","荡到头上的蜘蛛","一起推开一片海","蘑菇伞下还下雨",
    "捂不住的大铃铛","望远镜够着月亮","拔河分成了双冠军","吊车救小熊","拧出一根弹簧",
    "拉断的彩带桥","复印机多印了一份","围巾只有一条","时间倒着走","闭幕礼花捧成心",
};

namespace ensemble {
using namespace prune::sketch::plum::detail;
inline float arcH(float w){return 4*w*(1-w);}
inline void duck(M& m,V c,float a,float size=1){
    size_t n=m.vertices.size();
    oval(m,{0,4,0},{17,11,11},butter);
    ball(m,{7,-7,0},10,butter);
    oval(m,{16,-5,1},{7,3,5},poppy);
    ball(m,{10,-9,8},2.1f,ink);
    oval(m,{-5,4,9},{9,5,4},brass,.25f);
    turn(m,n,c,{0,0,a},size);
}
inline void star(M& m,V c,float radius,float a,C mat=butter){
    ball(m,c,.54f*radius,mat);
    for(int i=0;i<5;i++){
        float r=a+i*tau/5;
        oval(m,c+rotateZ({0,-.47f*radius,0},r),{.29f*radius,.59f*radius,.26f*radius},mat,r);
    }
}
inline void wheel(M& m,V c,float r,float a=0){
    oval(m,c,{r,r,r*.44f},ink);ball(m,c+V{0,0,.33f*r},r*.53f,milk);
    ball(m,c+rotateZ({r*.61f,0,r*.46f},a),.165f*r,butter);
}
inline void cloud(M& m,V c,float size){
    oval(m,c,{23*size,10*size,10*size},salt);
    ball(m,c+V{-8,-7,0}*size,10*size,salt);
    ball(m,c+V{6,-10,0}*size,12*size,salt);
}
inline void look(Pose& a,float x,float y,float k=1){
    a.gazeX=std::clamp(x/57,-1.f,1.f)*k;a.gazeY=std::clamp(y/65,-1.f,1.f)*k;
    a.yaw=.52f*a.gazeX;a.pitch=.20f*a.gazeY;
}
inline void emote(Pose& a,float wide,float pinch,float laugh){
    a.eyeOpen=std::clamp(1+.35f*wide-.97f*std::max(pinch,laugh),.08f,1.35f);
    a.eyeWide=1+.18f*wide;a.curl=-laugh+.51f*pinch;
}
struct Cast{
    Stage& s;M& m;Pose& p;Pose& z;
    float u,g,h,c;
    explicit Cast(Stage& stage):s(stage),m(s.m),p(s.p),z(s.z),u(s.u),g(s.gap),h(s.zh),c(.5f*g){}
    float f(float a,float b)const{return step(u,a,b);}
    float t(float a,float b)const{return run(u,a,b);}
    float b(float a,float mid,float end)const{return bump(u,a,mid,end);}
    float hold(float a,float i,float j,float end)const{return gate(u,a,i,j,end);}
    void hand(V q,float release=.76f){s.touch(q.x,q.y,q.z,hold(.01f,.13f,release,release+.165f));}
    void watch(V q){look(p,q.x,-q.y-50);look(z,q.x-g,-q.y-.5f*h);}
    void push(float press,float answer){
        p.roll-=.29f*press;p.sway+=.049f*press;p.stretch-=.14f*press;
        z.tapLeft+=answer;z.lag+=.72f*answer;z.roll+=.21f*answer;z.stretch-=.12f*answer;z.sway-=.046f*answer;
    }
    void flinch(float left,float right){
        p.sway-=.074f*left;p.roll+=.38f*left;p.stretch+=.11f*left;
        z.sway+=.075f*right;z.roll-=.35f*right;z.stretch+=.11f*right;
        z.tapRight+=right;z.mouth=right*.84f;
    }
    void play(){
        watch({c,-52,0});
        switch(s.id){
        case 0:{
            float press=f(.27f,.37f),land=b(.67f,.725f,.83f),d=17-34*press;
            V a{44,-27-d,59},e{g-40,-27+d,59};
            taper(m,{c,-25,59},25,5,20,teal);m.rod(a,e,6,wood);
            ball(m,{c,-27,66},8,butter);hand(a+V{0,-16,0},.46f);
            float r=t(.37f,.715f);
            V q=toss(e+V{0,-19,0},{g,-h-15+h*.18f*land,0},r,65);
            duck(m,q,tau*r+.35f*land);watch(q);
            push(b(.2f,.37f,.57f),0);z.stretch=-.18f*land;z.tapLeft=land;z.tapRight=land;
            emote(p,0,0,f(.68f,.78f));emote(z,b(.39f,.52f,.68f),land,0);
            break;
        }
        case 1:{
            float wave=t(.16f,.71f),breach=b(.6f,.72f,.83f);
            V a{26,-22+18*f(.745f,.85f)-56*b(.12f,.2f,.29f),68},e{g-25,-22-48*breach,68};
            std::vector<V> line;
            for(int i=0;i<=40;i++){
                float v=i/40.f,x=(v-wave)/.29f,peak=std::max(0.f,1-x*x);
                float shape=peak*std::min(1.f,arcH(v)*4)*arcH(wave);
                line.push_back(mix(a,e,v)+V{0,-86*shape,0});
            }
            m.tube(line,4,teal);hand(a,.83f);m.rod(e,e+V{0,16,0},6,poppy);
            watch({a.x+(e.x-a.x)*wave,-85*arcH(wave)-22,66});push(b(.2f,.31f,.5f),breach);
            z.lift=.23f*arcH(t(.59f,.83f));z.roll=.33f*breach;
            emote(p,0,0,f(.6f,.77f));emote(z,breach,0,0);break;
        }
        case 2:{
            float drop=t(.2f,.46f),sag=b(.428f,.493f,.546f),tossed=t(.496f,.756f),oops=b(.729f,.769f,.87f);
            V a{c-27,-33,58},e{c+27,-33,58};
            for(V v:{a,e})m.rod(v,{v.x,-4,v.z},5,rose);
            arc(m,a,{c,-33+32*sag,58},e,5,mint);
            V q=toss(mix({g-.48f*h,-31,47},{c,-53+16*sag,58},drop),{0,-116+13*oops,0},tossed,61);
            q.y-=85*arcH(drop);star(m,q,18,tau*(drop+tossed));watch(q);
            hand({std::min(64.f,c-35),-41,58},.55f);push(0,b(.11f,.23f,.38f));
            p.stretch=-.13f*oops;emote(p,b(.48f,.59f,.72f),oops,0);emote(z,0,0,f(.69f,.77f));break;
        }
        case 3:{
            float a=f(.22f,.72f),sag=b(.61f,.711f,.81f),tilt=.34f*std::sin(10*u)*(1-a);
            V q{c+18*std::sin(11*u)*(1-a),-108+a*77+12*sag,67};
            cloud(m,q,1.11f);V base=q+V{0,-50+26*sag,0};
            oval(m,base,{42-21*a,17-7*a,18},rose,tilt);
            for(float d:{-1.f,1.f})m.rod(q+V{d*11,0,0},base+rotateZ({d*(36-17*a),0,0},tilt),1.8f,ink);
            watch(q);hand({std::min(c-16,64.f),-12,65});push(f(.41f,.65f),f(.45f,.68f));
            emote(p,0,sag,f(.69f,.81f));emote(z,0,sag,f(.76f,.84f));break;
        }
        case 4:{
            float beat=.56f*b(.11f,.2f,.31f)+.91f*b(.28f,.41f,.55f)+b(.49f,.66f,.73f);
            float recoil=b(.66f,.774f,.93f);
            V a{38+19*beat,-24,69},e{g-35-18*beat,-24,69};
            for(int j=0;j<11;j++)box(m,mix(a,e,j*.1f),{(e.x-a.x)/19,15+beat*3+(j%2)*5.f,12},j%2?lilac:berry);
            for(V v:{a,e})box(m,v,{9,23,14},teal);
            for(int j=-2;j<=2;j++)box(m,a+V{0,j*8.f,14},{7,3,3},milk);
            hand(a+V{-19,0,0},.91f);push(beat,beat);flinch(recoil,recoil);
            emote(p,recoil,beat,0);emote(z,recoil,beat,0);break;
        }
        case 5:{
            float press=f(.15f,.28f),spin=(u-.14f)*19*press,air=t(.36f,.78f),hit=b(.75f,.79f,.91f);
            m.rod({g+38,0,65},{g+38,-57,65},4,wood);
            for(int i=0;i<5;i++){
                float a=spin+i*tau/5;V q=V{g+38,-57,65}+rotateZ({0,-19,0},a);
                oval(m,q,{10,19,6},i%2?mint:teal,a-.32f);
            }
            ball(m,{g+38,-57,73},8,butter);
            V v=toss({g,-h+2,0},{0,-99+hit*14,0},air,52);
            oval(m,v,{37,7,26},rose,.26f*std::sin(air*tau));oval(m,v+V{0,-9,0},{21,15,16},rose);
            daisy(m,v+V{9,-8,14},9,milk);
            watch(v);z.tapRight=press;z.mouth=b(.3f,.5f,.8f);p.stretch=-.14f*hit;
            hand({-35,-101+hit*14,15},.8f);emote(p,0,hit,f(.75f,.84f));break;
        }
        case 6:{
            float roll=f(.18f,.485f)-.85f*f(.56f,.847f),shake=b(.445f,.5f,.62f),returnHit=b(.79f,.85f,.93f);
            V q{34+(g-62)*roll,-20,65};box(m,q,{36,5,14},teal);
            for(float x:{-22.f,22.f})wheel(m,q+V{x,10,0},10,roll*g/10);
            V load=toss(q+V{0,-26,0},{g,-h-13,0},t(.48f,.79f),65);
            float opened=f(.79f,.87f);
            box(m,load,{18,13,14},poppy,-tau*f(.48f,.79f));
            box(m,load,{5,13.4f,15},milk,-tau*f(.48f,.79f));
            m.rod(load+V{0,-7,12},load+V{0,-8-31*opened,12},2,teal);
            daisy(m,load+V{0,-8-31*opened,12},18*opened,milk,opened*pi);watch(load);
            hand({-10+22*f(.1f,.19f),-24,65},.24f);
            push(b(.09f,.21f,.3f),shake);flinch(returnHit,shake);
            emote(p,returnHit,0,0);emote(z,0,b(.74f,.79f,.85f),0);break;
        }
        case 7:{
            float air=.41f*f(.14f,.31f)+.58f*f(.32f,.55f)-.87f*f(.62f,.718f);
            float r=14+54*air,shrink=f(.615f,.78f),x=c+(48-c)*shrink;
            V q{x,-r-6-62*shrink,72};
            oval(m,q,{r,r,r*.68f},sky);oval(m,q+V{0,0,1},{.38f*r,r+1,r*.69f},milk,.53f);
            arc(m,{g-27,-21,57},{c,-11,62},q+V{0,r,0},3,teal);
            z.mouth=.95f*air;z.stretch=.13f*air;
            hand({std::min(64.f,x-r-8),q.y,73});watch(q);flinch(air,.7f*air);
            emote(p,air,0,0);emote(z,0,0,f(.74f,.85f));break;
        }
        case 8:{
            float release=f(.12f,.79f),rise=f(.6f,.86f);
            for(int i=4;i>=0;i--){
                float phase=release*4*pi-i*.9f;
                V q{38+(g-62)*release-i*(8+12*release),-17-16*std::abs(std::sin(phase))-(i?0:32)*rise,66};
                ball(m,q,i?13:17,i%2?mint:leaf);
                if(!i){
                    for(float a:{-1.f,1.f}){
                        ball(m,q+V{6*a,-4,15},2.8f,ink);
                        m.rod(q+V{4*a,-12,0},q+V{10*a,-24,0},1.6f,ink);ball(m,q+V{10*a,-24,0},4,butter);
                    }
                    watch(q);
                }
            }
            hand({8,-26,74},.19f);flinch(0,rise);z.tapLeft=rise;p.curl=-rise;p.eyeOpen=1-.94f*rise;break;
        }
        case 9:{
            float w=f(.23f,.62f),brake=b(.565f,.645f,.76f);
            V a{32+(g-78)*w,-24,65};box(m,a,{32,14,15},rose);
            box(m,a+V{-16,-19,0},{14,14,14},teal);box(m,a+V{-16,-20,14},{8,7,3},milk);
            taper(m,a+V{18,-35,0},23,9,5,ink);
            for(int i=-1;i<=1;i++)wheel(m,a+V{i*21.f,14,10},10,g*w/10);
            for(int i=0;i<3;i++){
                float k=t(.21f+.11f*i,.65f+.1f*i);
                cloud(m,a+V{18-61*k,-39-81*k,0},.59f*arcH(k));
            }
            hand({-11,-24,64},.28f);watch(a);push(b(.14f,.26f,.4f),0);flinch(0,brake);
            z.tapLeft=brake;z.lift=.177f*arcH(t(.49f,.798f));emote(z,brake,0,0);break;
        }
        case 10:{
            taper(m,{c,-39,65},39,32,20,rose);
            for(int i=-2;i<=2;i++)m.rod({c+12*i,-38,93.f-2*i*i},{c+8*i,-1,84.f-1.6f*i*i},3,milk);
            oval(m,{c,-39,65},{35,7,31},milk);
            float d=f(.23f,.34f);hand({std::min(63.f,c-28),-44-29*(1-d),68},.4f);
            for(int i=0;i<8;i++){
                float k=t(.3f+.031f*i,.65f+.035f*i),x=(i%2?g:0)+float(i-4)*9;
                V q=toss({c,-42,66},{x,(i==0?-108.f:i==1?-h-9:-10.f),i<2?0.f:71.f},k,64+8*(i%4));
                cloud(m,q,(.34f+.19f*arcH(k))*step(k,0,.09f));
            }
            push(d-f(.3f,.49f),0);flinch(b(.3f,.49f,.68f),b(.37f,.53f,.74f));
            emote(p,0,b(.59f,.67f,.74f),0);emote(z,0,b(.63f,.71f,.8f),0);break;
        }
        case 11:{
            float flip=b(.17f,.31f,.46f),flight=t(.285f,.702f),hit=b(.66f,.71f,.86f);
            V pan{61,-27-34*flip,66},a=pan+V{-35,13*flip,0};
            m.rod(a,pan,6,wood);oval(m,pan,{31,7,26},ink,.41f*flip);
            V q=toss(pan+V{0,-10,0},{g,-h-6+.13f*h*hit,0},flight,49);
            oval(m,q,{33,7,27},brass,flight*tau);oval(m,q+rotateZ({0,-5,0},flight*tau),{27,4,19},butter,flight*tau);
            hand(a,.89f);watch(q);push(flip,0);z.stretch=-.13f*hit;z.tapLeft=hit;
            emote(p,f(.63f,.72f),0,0);emote(z,0,hit,f(.71f,.85f));break;
        }
        case 12:{
            float pull=f(.16f,.43f),gulp=f(.485f,.718f),blink=b(.635f,.76f,.89f);
            taper(m,{c,-27,68},27,36,21,sky);oval(m,{c,-27,68},{38,7,30},milk);
            V face{g-17,-h*.37f,49},a{22+27*gulp,-42-46*pull+68*gulp,70};
            m.rod(a,a+V{20,-7,0},3,wood);hand(a+V{-9,0,0},.87f);z.mouth=1-.82f*gulp;
            for(int i=-1;i<=1;i++){
                V root=a+V{17,5.f*i,0},tip=mix(root,face,gulp);
                arc(m,tip,mix(mix(root,face,.5f),{c,-18.f,64},1-pull+gulp*.48f),face,2.4f*(1-gulp),butter);
            }
            push(pull-gulp,0);flinch(blink,blink);emote(z,0,blink,0);break;
        }
        case 13:{
            float split=f(.3f,.495f),grow=f(.44f,.79f);
            for(float i:{-1.f,1.f}){
                V a{c+i*(12+34*split),-25,67};
                oval(m,a,{19,25,17},teal,i*split*.85f);
                oval(m,a+V{-i*6*split,0,8},{16*split,22*split,12},rose,i*split*.85f);
            }
            V seed{c,-6-99*grow,71};m.rod({c,-3,71},seed,4,leaf);
            for(float i:{-1.f,1.f})oval(m,seed+V{14*i,-6,0},{20*grow,9*grow,8*grow},mint,-.54f*i);
            watch(seed);hand({std::min(64.f,c-25-31*split),-21,73});push(b(.1f,.29f,.5f),b(.11f,.29f,.51f));
            flinch(grow,grow);break;
        }
        case 14:{
            float blow=f(.19f,.45f),over=t(.43f,.81f);
            taper(m,{c,-34,66},34,36,37,poppy);oval(m,{c,-33,66},{39,9,34},milk);
            m.rod({c,-31,66},{c,-69,66},6,sky);
            oval(m,{c-11*blow,-79,66},{7*(1-blow),14*(1-blow),6},butter,-blow);
            for(int i=-1;i<=1;i++){
                V q=toss({c+i*22.f,-42,82},{15.f*i,-108.f+std::abs(i)*4,3},over,78-9*i);
                ball(m,q,11,blush);
            }
            z.mouth=blow;push(0,b(.14f,.34f,.54f));p.roll=.22f*over;
            hand({48,-58+28*over,52});emote(p,0,b(.73f,.84f,.92f),0);emote(z,0,0,over);break;
        }
        case 15:{
            float press=b(.12f,.45f,.72f),drip=t(.42f,.73f);
            V q{std::min(61.f,c),-29+13*press,72};
            oval(m,q,{29+5*press,29-13*press,23},butter);oval(m,q+V{18,-18,0},{11,7,4},leaf,-.6f);
            hand(q+V{0,-40+13*press,0});push(press,0);
            for(int i=-1;i<=1;i++)ball(m,toss(q,{g-17,-h*.38f,56},drip,55+13*i),7*arcH(drip),butter);
            z.mouth=.83f*b(.4f,.64f,.82f);z.roll=.4f*std::sin(43*u)*f(.7f,.76f);
            emote(p,0,0,f(.71f,.8f));emote(z,0,f(.67f,.76f),0);break;
        }
        case 16:{
            float creep=f(.18f,.56f),snap=f(.61f,.82f),pull=creep-snap;
            V q{52+(g-81)*pull,-28-33*arcH(pull),67};
            for(float i:{1.f,-1.f})oval(m,q+V{i*24,0,0},{10,15,6},sky,i*.32f);
            ball(m,q,18,rose);oval(m,q+V{0,0,13},{7,18,6},milk,.47f);
            hand({19+18*pull,-29,69},.13f);push(0,pull);z.rub=-pull;
            look(p,-62.f+124*f(.39f,.52f),0);
            p.eyeOpen=.2f+1.1f*f(.42f,.53f);flinch(0,snap);emote(z,0,snap,0);break;
        }
        case 17:{
            float lean=f(.17f,.44f),empty=f(.43f,.76f),pour=lean-empty;
            V q{std::min(c,61.f),-18-77*lean+77*empty,69};
            auto n=m.vertices.size();taper(m,{0,-18,0},36,21,15,mint);oval(m,{0,-18,0},{21,5,17},milk);
            turn(m,n,q,{0,0,1.51f*pour});
            V target{g-30,-38,69};taper(m,target,38,21,15,berry);
            arc(m,q+rotateZ({16,-19,0},1.51f*pour),{c+24,-78,70},target,4*pour,sky);
            oval(m,{g-18,-5,72},{64*empty,5*empty,24},sky);hand(q+V{-22,0,0});watch(target);
            z.tapLeft=lean;z.lift=.24f*arcH(t(.5f,.82f));emote(z,empty,0,0);break;
        }
        case 18:{
            float melt=f(.14f,.48f),k=t(.49f,.8f);
            V q{c,-34,63};oval(m,{c,-6,63},{58*melt,6*melt,26},sky);
            V fish=toss(q+V{0,16*melt,0},{g-21,-18,68},k,108);
            oval(m,fish,{19,11,9},poppy,-.7f+1.4f*k);ball(m,fish+V{9,-3,9},3,ink);
            oval(m,fish+V{-19,-4,0},{8,13,4},rose);
            box(m,q+V{0,20*melt,0},{32,32-19*melt,25},{0x99dfef,.58f*(1-melt),Glass});
            hand(q+V{-31,0,12});watch(fish);push(melt-k,0);flinch(0,b(.52f,.77f,.86f));z.tapLeft=k;break;
        }
        case 19:{
            float flip=f(.2f,.52f),save=f(.66f,.81f);
            V a{13,-25-62*flip+53*save,66},end{g-22,-25-21*save,66};
            m.rod(a,end,4,wood);hand(a,.91f);
            for(int i=0;i<4;i++){
                float r=t(.35f+i*.055f,.66f+i*.054f);
                V v=toss(mix(a,end,.23f+.13f*i),{g+float(28*i-42),-15,68},r,31+6*i);
                ball(m,v,14,i%2?blush:mint);
            }
            push(flip-save,save);z.rub=-save;emote(p,save,0,0);emote(z,0,0,save);break;
        }
        case 20:{
            float up=f(.14f,.39f),sag=f(.51f,.74f);
            V a{8,-27-38*up+16*sag,62},e{g-7,-27-(h*.59f-27)*up+10*sag,64};
            float tilt=.27f*b(.38f,.61f,.89f);
            for(V q:{a,e}){hoop(m,q,22,4,ink,{0,tilt,0});oval(m,q,{21,21,3},{0x9fdbed,.25f,Glass});}
            arc(m,a+V{21,0,0},{c,-44-36*up+29*sag,64},e+V{-21,0,0},4,brass);
            hand(a+V{-30,0,0},.89f);z.tapLeft=up-sag;z.roll=tilt;
            p.pitch=-.21f*sag;emote(p,up-sag,0,sag);emote(z,.8f*up,0,0);break;
        }
        case 21:{
            V base{c,-45,64};taper(m,base,45,24,15,teal);oval(m,base,{29,6,23},butter);
            float grow=f(.22f,.56f),peek=f(.54f,.77f);
            std::vector<V> body;
            for(int j=0;j<=18;j++){
                float k=j/18.f;body.push_back(base+V{(13*std::sin(7*k+13*u)+peek*(g-31-c)*k)*k*grow,-93*k*grow+32*peek*k,0});
            }
            if(grow>.001f)m.tube(body,10,mint);
            V head=body.back();oval(m,head,{19*grow,15*grow,13},leaf);
            if(grow>.001f){ball(m,head+V{5,-3,12},3*grow,ink);m.rod(head+V{15,4,0},head+V{28*grow,7,0},2,rose);}
            hand({std::min(c-25,62.f),-43,62},.46f);watch(head);
            flinch(0,peek);p.roll=.27f*std::sin(13*u)*grow;z.tapLeft=peek;break;
        }
        case 22:{
            float tilt=f(.22f,.55f),open=f(.57f,.78f),up=b(.12f,.25f,.38f);
            V q{c,-31,68};auto start=m.vertices.size();
            box(m,{0,0,0},{42,31,20},berry);box(m,{0,0,21},{33,24,4},ink);
            for(float i:{-1.f,1.f})box(m,{i*(18+18*open),0,26},{18*(1-open),29,4},rose);
            star(m,{0,0,22},15,0,butter);turn(m,start,q,{0,tilt*tau,0});
            hand({std::min(c-39,58.f),-36,67},.34f);push(up,open);
            V crown=toss({c,-31,102},{g,-h-15,0},open,72);star(m,crown,21*step(open,0,.24f),open*pi,mint);
            emote(p,open,0,0);emote(z,0,0,open);break;
        }
        case 23:{
            float burst=f(.28f,.44f);
            taper(m,{c,-18,65},18,30,41,berry);
            ball(m,{c,-52,65},36,{0x9bcbe4,.42f,Glass});
            for(int i=-2;i<=2;i++){
                float v=t(.31f+.026f*i,.77f+.047f*i);
                V q=toss({c+9.f*i,-54,98},{c+i*(c+21)*.5f,-16,69},v,102-8*i);
                star(m,q,9+5*burst,7*v,i%2?butter:rose);
            }
            hand({std::min(64.f,c-33),-68,64},.4f);push(b(.15f,.29f,.48f),b(.21f,.33f,.45f));
            flinch(b(.37f,.54f,.7f),b(.39f,.58f,.75f));p.pitch=z.pitch=.27f*arcH(burst);break;
        }
        case 24:{
            float chase=t(.18f,.73f),fold=f(.63f,.75f),hit=b(.7f,.76f,.84f);
            V q=toss({21,-44,75},{g,-h+3+hit*9,4},chase,73);
            float angle=.78f*std::sin(39*u)*(1-fold);
            for(float d:{-1.f,1.f})oval(m,q+V{17*d,0,0},{16,19,9},rose,angle*d);
            ball(m,q+V{0,0,6},9,butter);watch(q);
            hand({16,-29-36*f(.1f,.23f),69},.232f);z.rub=-b(.29f,.48f,.658f);
            z.stretch=-.11f*hit;emote(z,0,hit,fold);emote(p,0,0,fold);break;
        }
        case 25:{
            float beat=b(.11f,.215f,.31f)+b(.32f,.447f,.55f)+b(.51f,.639f,.74f);
            V drum{c,-29,69};taper(m,drum,29,34,30,rose);oval(m,drum,{38,10-7*beat,25},milk);
            for(int i=0;i<3;i++){
                float launch=.205f+i*.217f,hop=t(launch,launch+.214f);
                float flying=arcH(hop);
                if(flying>.001f)hoop(m,drum+V{0,-7-(69+26*i)*hop,0},(23+28*hop),4*flying,i%2?sky:butter,{1,0,0});
            }
            hand({std::min(65.f,c-21),-62+22*beat,70});push(.74f*beat,beat);
            z.lift=.21f*arcH(t(.65f,.87f));p.lift=.22f*arcH(t(.639f,.81f));emote(p,0,beat,0);emote(z,0,beat,0);break;
        }
        case 26:{
            float v=t(.28f,.71f),impact=b(.65f,.72f,.81f);
            V q=toss({g-33,-25,69},{0,-85+12*impact,0},v,64);
            auto n=m.vertices.size();
            taper(m,{0,-24,0},48,36,25,sky);oval(m,{0,-24,0},{39,5,29},milk);
            arc(m,{-32,-20,0},{0,-95,0},{32,-20,0},3,teal);
            turn(m,n,q,{0,0,-pi*v});
            watch(q);push(0,b(.14f,.27f,.42f));hand({41,-86+12*impact,40},.88f);
            p.stretch=-.13f*impact;emote(p,0,impact,0);emote(z,0,0,f(.7f,.8f));break;
        }
        case 27:{
            float spin=3*tau*f(.18f,.745f),fly=t(.47f,.771f);
            V hub{c,-51,60};m.rod({c,-2,60},hub,6,wood);oval(m,hub,{46,46,7},teal);
            for(int i=0;i<6;i++){
                float angle=spin+i*tau/6;
                V q=hub+rotateZ({0,-31,13},angle);
                if(i==0)q=toss(q,{g-20,-19,67},fly,93);
                if(i==0)star(m,q,17,angle);else ball(m,q,9,i%2?milk:rose);
            }
            ball(m,hub+V{0,0,18},12,brass);
            hand({std::min(59.f,c-46),-77+59*f(.12f,.29f),65},.27f);
            push(b(.17f,.26f,.39f),fly);z.rub=-fly;emote(z,0,0,fly);break;
        }
        case 28:{
            float clap=b(.18f,.34f,.51f)+b(.53f,.687f,.87f);
            for(float i:{-1.f,1.f}){
                V q{c+i*(c-38-(c-16)*clap),-36,69};
                oval(m,q,{10,35,30},brass);ball(m,q+V{11*i,0,0},8,wood);
                if(i<0)hand(q+V{-23,0,0},.91f);
            }
            m.rod({c,-2,69},{c,-46,69},4,leaf);daisy(m,{c,-45,71},26-7*clap,blush,.5f*clap);
            push(clap,clap);z.rub=-clap;emote(p,0,clap,0);emote(z,0,clap,0);break;
        }
        case 29:{
            float a=f(.126f,.337f),e=f(.36f,.57f),tilt=f(.68f,.85f);
            box(m,{c,-16,69},{35,16,17},mint);
            V mid=mix({g-21,-16,68},{c,-48,68},a);mid.y-=54*arcH(a);
            box(m,mid,{23,16,18},rose);
            V q=mix({24,-17,69},{c,-82,69},e);q.y-=42*arcH(e);
            q=toss(q,{g-23,-17,69},tilt,23);box(m,q,{17,17,17},butter,tilt*pi);
            hand(q+V{-24,0,0},.611f);watch(q);z.rub=-a+e;flinch(0,tilt);emote(p,tilt,0,0);break;
        }

        case 30:{
            float crack=f(.25f,.42f),hatch=f(.32f,.54f),walk=f(.47f,.83f);
            for(float i:{-1.f,1.f})oval(m,{c+i*(9+28*crack),-34+19*crack-4*arcH(crack),68},{15,34,19},milk,i*crack*1.57f);
            V chick{c+(g-23-c)*walk,-16-73*arcH(hatch)-13*std::abs(std::sin(3*pi*walk)),75};
            ball(m,chick,16*hatch,butter);
            for(float i:{-1.f,1.f})ball(m,chick+V{6*i,-3,14},2.4f*hatch,ink);
            oval(m,chick+V{0,2,15},{6*hatch,3,4},poppy);oval(m,chick+V{0,-17,0},{4*hatch,7,5},rose,.43f);
            hand({std::min(c-18,61.f),-91+22*b(.1f,.23f,.33f),71},.34f);watch(chick);
            z.rub=-walk;emote(z,0,0,walk);p.eyeOpen=1-.69f*walk;break;
        }
        case 31:{
            float wave=std::sin(tau*3*f(.09f,.71f)),pushOn=f(.12f,.82f);
            V grip{45,-25,63},fan=grip+rotateZ({0,-51,0},.32f*wave);
            hand(grip,.83f);m.rod(grip,fan,4,wood);oval(m,fan,{22,31,5},mint,.45f*wave);
            V q{47+(g-91)*pushOn,-11,73};
            oval(m,q,{27,11,15},butter);ball(m,q+V{-6,-18,0},17,poppy);
            for(float i:{-1.f,1.f}){V eye=q+V{19+i*6,-22+5*wave,5};m.rod(q+V{18,-2,3},eye,2,wood);ball(m,eye,4,ink);}
            watch(q);p.roll=-.22f*wave;z.roll=-.26f*std::abs(wave);z.tapLeft=pushOn;emote(z,0,0,pushOn);break;
        }
        case 32:{
            float squeeze=b(.15f,.31f,.49f),grow=f(.3f,.63f),pop=t(.55f,.84f);
            taper(m,{c,-34,64},34,29,17,wood);oval(m,{c,-34,64},{32,6,25},berry);
            for(float i:{-1.f,1.f}){
                V blossom{c+22*i,-32-52*grow,66};
                m.rod({c,-32,66},blossom,3*grow,leaf);
                blossom=toss(blossom,{i<0?0:g,i<0?-107:-h-7,0},pop,47);
                daisy(m,blossom,25*grow,i<0?blush:butter,i*pop*pi);
            }
            hand({std::min(c-24,66.f),-58+20*squeeze,70},.42f);push(squeeze,squeeze);
            emote(p,0,0,pop);emote(z,0,0,pop);break;
        }
        case 33:{
            float throwB=t(.21f,.54f),leap=t(.42f,.83f),kiss=b(.56f,.65f,.79f);
            oval(m,{c,-6,70},{c*.77f,6,31},sky);
            V q=toss({34,-37,72},{c,-13,74},throwB,40);
            ball(m,q,8*(1-f(.49f,.57f)),butter);
            V fish=toss({c,-17,67},{c,-17,67},leap,h*.46f-13);
            fish.x+=(g-26-c)*arcH(leap);
            oval(m,fish,{22,15,12},poppy);oval(m,fish+V{-19,-4,0},{8,17,6},rose,-.42f);
            ball(m,fish+V{9,-5,13},3,ink);hoop(m,fish+V{21,2,4},4+3*kiss,2,rose);
            hand({18,-37,73},.21f);watch(fish);flinch(0,kiss);emote(p,0,0,kiss);emote(z,0,kiss,0);break;
        }
        case 34:{
            float air=f(.12f,.31f),up=f(.29f,.76f),drop=t(.46f,.63f);
            V sling{c,-17-58*up,62},basket=sling+V{0,58*up*drop,0};
            taper(m,basket+V{0,-15,0},32,23,18,wood);
            V bulb=sling+V{0,-69,0};
            for(float i:{-1.f,1.f})m.rod(sling+V{18*i,-11,0},bulb+V{18*i,0,0},2,ink);
            oval(m,bulb,{23+17*air,26+18*air,27},rose);oval(m,bulb,{11,27+18*air,28},milk);
            hand({std::min(65.f,c-24),-20-25*up,67},.47f);push(.7f*air,air);z.mouth=air;
            look(z,-50,72*up);look(p,49,-48*drop);emote(p,drop,0,0);break;
        }
        case 35:{
            float run=f(.14f,.48f),back=f(.55f,.84f);
            V q{44+(g-79)*(run-back),-16-3*std::abs(std::sin(9*pi*(run+back))),75};
            oval(m,q,{23,16,12},rose);
            for(float i:{-1.f,1.f}){
                m.rod(q+V{i*14,0,0},q+V{i*30,-15,0},4,poppy);ball(m,q+V{i*30,-15,0},10,poppy);ball(m,q+V{i*7,-7,9},3,ink);
            }
            V glasses=mix({g-12,-.58f*h,61},q+V{11,-28,9},f(.4f,.51f));
            for(float d:{-1.f,1.f})hoop(m,glasses+V{d*12,0,0},12,3,ink);
            watch(q);flinch(0,b(.45f,.57f,.72f));hand({12,-32,78},.84f);emote(p,0,0,back);break;
        }
        case 36:{
            float unfold=f(.15f,.46f),flutter=t(.45f,.81f);
            V q{c,-20,63};
            for(float i:{-1.f,1.f})oval(m,q+V{i*(17+18*unfold),-24*(1-unfold),0},{16,35,12},leaf,i*1.56f*unfold);
            V bug=toss({c,-32,70},{0,-110,0},flutter,66);
            ball(m,bug,15,rose);for(float i:{-1.f,1.f}){
                ball(m,bug+V{6*i,0,13},4,ink);
                oval(m,bug+V{17*i,0,0},{14*arcH(flutter),9,4},milk,i*std::sin(31*u));
            }
            hand({std::min(c-23,61.f),-43,70},.44f);watch(bug);push(unfold-flutter,unfold-flutter);
            emote(z,0,0,flutter);emote(p,flutter,0,0);break;
        }
        case 37:{
            float pull=f(.18f,.37f),angle=.6f*pull-1.32f*std::sin(10*(u-.37f))*f(.37f,.43f)*(1-f(.48f,.85f));
            V base{c,-162,72},q=base+rotateZ({0,77,0},angle);
            arc(m,{25,-42,75},{40,-205,73},base,4,wood);m.rod(base,q,1.8f,ink);
            for(float i:{-1.f,1.f})for(int j=-1;j<=1;j++)arc(m,q,q+V{22*i,-18+9.f*j,0},q+V{30*i,11.f*j,1},2.3f,berry);
            ball(m,q,16,berry);for(float i:{-1.f,1.f})ball(m,q+V{6*i,-3,14},4,milk);
            hand({25,-42,74},.9f);watch(q);flinch(f(.33f,.52f),b(.39f,.52f,.67f));break;
        }
        case 38:{
            float pull=f(.17f,.51f),k=t(.44f,.8f);
            for(float i:{-1.f,1.f}){
                V q{c+i*(14+(c-42)*pull),-37,74};
                oval(m,q,{22,37,10},sky,-i*.16f);
                cloud(m,q+V{0,-32,0},1);
            }
            V bath=toss({c,-17,67},{c,-17,67},k,120);
            oval(m,bath,{27*pull,17,15},teal);oval(m,bath+V{-23,-8,0},{17*pull,8,6},teal,.76f);
            ball(m,bath+V{12,-4,14},3*pull,milk);
            oval(m,bath+V{0,6,9},{18*pull,9,7},mint);
            for(float i:{-1.f,1.f})ball(m,bath+V{12*i,-29*arcH(k),0},6*arcH(k),sky);
            hand({std::min(c-22-(c-42)*pull,65.f),-30,77});watch(bath);
            push(pull-k,pull-k);emote(z,k,0,0);break;
        }
        case 39:{
            float grow=f(.16f,.43f);
            taper(m,{c,-5-104*grow,67},5+104*grow,9,15,milk);
            oval(m,{c,-6-109*grow,67},{(c*.68f+21)*grow,22*grow,19},poppy);
            for(int i=0;i<7;i++){
                float k=t(.39f+.044f*i,.61f+.044f*i);
                ball(m,{c+(i%2?1:-1)*(c-22),-98+88*k,71},8*arcH(k),sky);
            }
            hand({std::min(c-19,65.f),-20,70},.41f);push(grow-f(.51f,.72f),grow-f(.41f,.66f));
            emote(p,0,f(.54f,.64f),0);emote(z,0,f(.63f,.75f),0);break;
        }
        case 40:{
            float ring=wobble(u,.2f,.63f,3.45f),tilt=ring*.72f,block=f(.44f,.58f);
            for(float x:{c-39,c+39})m.rod({x,0,65},{x,-92,65},5,wood);
            m.rod({c-39,-92,65},{c+39,-92,65},6,wood);
            V top{c,-91,65};
            auto n=m.vertices.size();taper(m,{0,5,0},52,12,31,brass);oval(m,{0,57,0},{35,6,28},butter);
            ball(m,rotateZ({0,65,1},-tilt*.76f),10,ink);turn(m,n,top,{0,0,tilt});
            hand({std::min(c-31,64.f),-28-16*b(.1f,.21f,.36f),72},.32f);
            p.roll=-.31f*ring;z.roll=.36f*ring;z.tapLeft=z.tapRight=block;
            emote(z,0,block,0);emote(p,0,0,f(.57f,.71f));break;
        }
        case 41:{
            float out=f(.13f,.43f),in=f(.49f,.76f),pull=out-in;
            V a{44,-46,67},tip{76+(g-86)*pull,-63-55*pull,67};
            m.rod(a,tip,10,teal);
            for(float k:{0.f,.41f,.96f})m.rod(mix(a,tip,k),mix(a,tip,k+.1f),15,brass);
            V moon=mix({g-3,-143,67},tip+V{12,-14,0},f(.32f,.44f));
            ball(m,moon,22,butter);oval(m,moon+V{-7,-7,19},{6,5,3},brass);
            hand(a+V{0,19,0});watch(moon);push(pull,0);z.tapLeft=out;flinch(in,0);
            emote(z,0,0,in);break;
        }
        case 42:{
            float tug=f(.15f,.45f),snap=f(.49f,.67f);
            V a{47-23*tug,-25-21*tug,70},e{g-43+21*tug,-25-8*tug,70};
            for(int i:{0,1}){
                V end=i?e:a,q=mix({c,-31,69},end,snap*.59f);
                q.y-=88*arcH(snap);
                m.rod(end,q,5,i?sky:rose);
                hoop(m,q,17,5,brass);star(m,q,14,4*snap);
            }
            hand(a,.91f);z.rub=-.84f*tug;flinch(tug-snap,tug-snap);
            emote(p,0,0,snap);emote(z,0,0,snap);break;
        }
        case 43:{
            float lift=f(.12f,.32f),travel=f(.31f,.64f),land=f(.63f,.8f);
            float x=48+(g-81)*travel;
            m.rod({48,-151,60},{g-28,-151,60},5,teal);
            m.rod({48,0,60},{48,-151,60},6,wood);box(m,{x,-147,65},{15,9,8},rose);
            V bear{x,-25-67*(lift-land),76};
            m.rod({x,-143,65},bear+V{0,-15,0},2.5f,ink);
            ball(m,bear,24,brass);
            for(float i:{-1.f,1.f}){
                ball(m,bear+V{17*i,-21,0},10,brass);ball(m,bear+V{9*i,-6,21},3,ink);
            }
            oval(m,bear+V{0,7,21},{11,9,5},milk);
            wheel(m,{48,-27,71},18,12*lift-14*land);hand({48+17*std::sin(12*lift-14*land),-27,86});
            watch(bear);z.rub=-travel;emote(z,0,0,land);break;
        }
        case 44:{
            float press=f(.11f,.29f),release=f(.45f,.53f),pop=b(.49f,.559f,.82f);
            V pit{c,-23,70};box(m,pit+V{0,12,0},{34,11,17},teal);
            V top=pit+V{0,-43+25*press-48*release-52*pop,0};
            std::vector<V> spring;
            for(int i=0;i<=60;i++){
                float k=i/60.f;spring.push_back(mix(pit,top,k)+V{23*std::sin(10*pi*k),0,14*std::cos(10*pi*k)});
            }
            m.tube(spring,4,mint);oval(m,top,{35,10,22},rose);star(m,top+V{0,-19,0},17,8*press);
            hand({std::min(64.f,c-27),top.y-13,70},.43f);
            push(press-release,press-release);flinch(pop,pop);watch(top);break;
        }
        case 45:{
            float rise=f(.13f,.38f),rip=f(.55f,.74f),slide=t(.34f,.61f);
            V a{24,-24-56*rise+25*rip,73},e{g-23,-27,69};
            V knot=mix(a,e,.48f);
            for(V end:{a,e})arc(m,end,mix(end,knot,.5f)+V{0,11,0},mix(knot,end,rip),5,rose);
            V q=toss(mix(a,knot,slide)+V{0,-13,0},{c,-15,68},rip,17);
            wheel(m,q,15,slide*9);hand(a,.87f);z.tapLeft=rise-rip;
            watch(q);flinch(rip,rip);emote(z,0,rip,0);break;
        }
        case 46:{
            float paper=f(.21f,.48f),more=f(.48f,.84f);
            V base{c,-29,61};box(m,base,{38,29,21},teal);box(m,base+V{0,-5,23},{28,7,4},ink);
            for(float i:{0.f,1.f}){
                float k=i?more:paper;
                V print=base+V{(g-34-c+28*i)*k,-6+18*k-61*arcH(k),36};
                star(m,print,15*step(k,0,.38f),k*pi,i?butter:poppy);
            }
            box(m,base+V{0,-30,0},{42,6,22},mint);star(m,base+V{0,-49,4},16,.6f,poppy);
            hand({std::min(c-20,64.f),-76+9*b(.1f,.245f,.44f),68},.36f);
            push(b(.19f,.29f,.36f),b(.32f,.48f,.58f));z.tapRight=more;emote(z,more,0,0);break;
        }
        case 47:{
            float tug=b(.12f,.35f,.57f),pull=b(.45f,.62f,.82f),hug=f(.64f,.88f);
            V a{-25,-27-31*tug,66},e{g+28,-26-29*pull,66};
            std::vector<V> silk;
            for(int j=0;j<=24;j++){
                float k=j/24.f;
                silk.push_back(mix(a,e,k)+V{0,13*std::sin(tau*k)*(tug-pull)+12*arcH(k),0});
            }
            m.tube(silk,10,blush);for(int i=2;i<24;i+=4)m.rod(silk[i],silk[i+1],10.4f,milk);
            hand(a,.91f);z.tapRight=pull;push(.64f*hug+pull,tug+.6f*hug);
            emote(p,0,pull,hug);emote(z,0,tug,hug);break;
        }
        case 48:{
            float down=f(.125f,.43f),flip=f(.44f,.648f),after=f(.65f,.87f);
            V q{c,-55-24*arcH(flip),68};
            auto n=m.vertices.size();
            for(float side:{-1.f,1.f}){
                box(m,{0,48*side,0},{36,7,18},wood);
                V pile{0,36*side,0};float amount=side>0?down-after:1-down+after;
                oval(m,pile,{27*amount,8*amount,13},butter);
            }
            for(float i:{-1.f,1.f})m.tube({{30*i,-44,0},{3*i,0,0},{30*i,44,0}},3.5f,sky);
            m.rod({0,-32,0},{0,32,0},3*(arcH(down)+arcH(after)),butter);
            turn(m,n,q,{0,0,pi*flip});hand({std::min(65.f,c-32),-87+59*flip,69},.664f);
            push(b(.33f,.475f,.65f),b(.5f,.615f,.72f));z.roll=.42f*arcH(flip);emote(z,0,0,after);break;
        }
        case 49:{
            float lift=t(.23f,.49f),open=f(.46f,.75f),end=f(.73f,.91f);
            for(float i:{-1.f,1.f}){
                V q{c+i*(c-36),-21,69};taper(m,q+V{0,-19,0},40,13,19,teal);
                for(int j=0;j<10;j++){
                    float a=pi*j/10;
                    V heart{c+57*i*std::pow(std::sin(a),3.f),-111-3*(13*std::cos(a)-5*std::cos(2*a)-2*std::cos(3*a)-std::cos(4*a))+17*end,64};
                    V k=mix(mix(q,{c,-109,71},lift),heart,open);
                    ball(m,k,7.5f,i<0?blush:rose);
                }
            }
            hand({21,-56+24*b(.13f,.24f,.42f),63},.37f);push(b(.11f,.238f,.34f),b(.13f,.267f,.33f));
            p.pitch=z.pitch=.21f*lift;emote(p,0,0,end);emote(z,0,0,end);break;
        }
        }
    }
};
}
inline void act(Stage& s){ensemble::Cast(s).play();}
} // namespace prune::sketch::duo
