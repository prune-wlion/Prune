#pragma once
#include "nest_play_api.h"

// Each study is sampled directly at its six-second phase. The same function
// supplies the live pose, the one native orbiting hand and optional solid props.
namespace prune::world {
namespace prune_props {
using namespace sculpt;
using Color=uint32_t;
constexpr Color ivory=0xffe8ca,wood=0xc38557,oak=0x804756,apricot=0xf7b25e,
                berry=0x965a8d,coral=0xef8d8d,jade=0x609d88,sky=0x75a4c9,
                brass=0xe7ad58,plum=0x63426a,cream=0xfff3df,sea=0x428583;
inline float unitTime(float t,float a,float b){return std::clamp((t-a)/(b-a),0.f,1.f);}
inline float arc(float x){return 4*x*(1-x);}
inline V mix(V a,V b,float t){return a+(b-a)*t;}
inline V wheel(float r,float a){return {r*std::cos(a),r*std::sin(a),0};}
inline float tail(float t,float from,float w=54,float drag=13){
    float a=std::max(0.f,t-from);
    return std::sin(a*w)*std::exp(-drag*a);
}
struct Act {
    Play& v;
    sculpt::Mesh* m;
    const float t,w,dir;
    const size_t first;
    V grip{31,-42,14},origin{38,0,14};
    float lean=0,raise=0,roll=0,squash=0,smile=0,wide=0;
    explicit Act(Play& a):v(a),m(a.mesh),t(a.u),w(a.w),
        dir(a.x<a.s.furniture[Rug].gx()-16?-1.f:1.f),first(count()){}
    size_t count()const{return m?m->vertices.size():0;}
    float at(float a,float b)const{return step(t,a,b);}
    float hit(float a,float b,float c)const{return bump(t,a,b,c);}
    void eye(V target,float amount=1){
        float x=std::clamp(target.x/34,-1.f,1.f)*amount*dir*w;
        float y=std::clamp((-target.y-28)/37,-1.f,1.f)*amount*w;
        v.b.gazeX+=x*.66f;v.b.gazeY+=y*.71f;
        v.b.yaw+=.30f*x;v.b.pitch+=.14f*y;
    }
    void oval(V o,V size,Color c,V angles={},int slices=14){
        if(m)m->ellipsoid(o,size,{c},angles,slices,std::max(6,slices/2));
    }
    void bead(V o,float r,Color c){oval(o,{r,r,r},c,{},12);}
    void rod(V a,V b,float r,Color c){if(m)m->rod(a,b,r,{c},9);}
    void box(V o,V size,float r,Color c){if(m)cube::block(*m,o,size,r,c);}
    void ring(V o,float r,float thick,Color c,V angles={},int n=24){
        if(!m)return;
        std::vector<V> path;path.reserve(n+1);
        for(int j=0;j<=n;++j)path.push_back(o+rotate(wheel(r,tau*j/n),angles));
        m->tube(path,thick,{c},7);
    }
    void fold(V a,V b,V c,Color dye){
        if(!m)return;
        V n=unit(cross(b-a,c-a));
        if(n.z<0)n=-n;
        auto j=m->add(a,n,{dye});m->add(b,n,{dye});m->add(c,n,{dye});
        m->tri(j,j+1,j+2);
    }
    void move(size_t j,V o,V r){
        if(!m)return;
        const V a=rotate({1,0,0},r),b=rotate({0,1,0},r),c=rotate({0,0,1},r);
        auto spin=[&](V q){return a*q.x+b*q.y+c*q.z;};
        for(;j<count();++j){
            auto& e=m->vertices[j];e.p=o+spin(e.p);e.n=spin(e.n);
        }
    }
    void finish(){
        auto& b=v.b;
        b.sway+=std::clamp(lean,-11.f,11.f)*w*dir/v.h;
        b.roll+=roll*w*dir;b.bend+=.009f*lean*w*dir;
        b.stretch+=squash*w;b.lift+=raise*w/v.h;
        b.eyeWide+=w*wide;
        b.curl-=(1+b.curl)*w*smile;b.eyeOpen*=1-.97f*w*smile;
        // Cancel the satellite's shader-space follow-through at contact.
        // Flat props rest on the local nap or the floorboards beyond the rug.
        // Translate rigid groups as a whole so their joints stay intact.
        const float dx=(v.x+dir*origin.x-v.s.furniture[Rug].gx())/131.f;
        const float dz=(v.z+origin.z-4)/100;
        const float ground=origin.y>=-8?412-3*(1-step(dx*dx+dz*dz,.54f,1))-v.y:0;
        float k=2/v.h;
        auto& h=v.hand;
        h.x+=(grip.x*dir*k-.52f*b.sway-b.bend-h.x)*w;
        h.y+=(-1-(grip.y+ground)*k-2*b.lift-1.25f*b.stretch-h.y)*w;
        h.z+=(grip.z*k-h.z)*w;
        if(m)for(auto j=first;j<count();++j){
            auto& e=m->vertices[j];
            V a=mix(origin,e.p,w);
            e.p={v.x+a.x*dir,v.y+a.y+ground,v.z+a.z};e.n.x*=dir;
        }
    }

    void domino(){
        origin={15,0,32};
        constexpr Color dyes[]={berry,coral,apricot,jade,sky,plum};
        float strike=hit(.13f,.247f,.4f);
        // Solve from the free end. Restrict each tile's leading corner
        // against its neighbour's moving back plane (pitch 12, 4 x 20 tile).
        // This gives the upright neighbour time to fall clear of the tip.
        float next=0;
        for(int j=5;j>=0;--j){
            float start=.215f+j*.075f;
            float fall=unitTime(t,start,start+.136f);
            float angle=fall*fall*pi*.5f;
            if(j!=5)angle=std::min(angle,next+std::asin((12*std::cos(next)-4)/20));
            next=angle;
            size_t a=count();
            box({-2,-10,0},{2,10,5.4f},1.6f,dyes[j]);
            for(int n=0;n<=j%3;++n)bead({-2,-15+3.f*n,5.25f},.93f,ivory);
            move(a,{-7+12.f*j,0,34},{0,0,angle});
        }
        float watch=at(.24f,.69f);
        grip={-23+9*strike+31*watch,-18-11*watch,34};
        lean=-5+4*strike+10*watch;roll=.09f-.21f*watch;
        squash=-.10f*strike+.08f*tail(t,.68f);smile=hit(.68f,.78f,.94f);
        eye({-9+61*watch,-11,0});
    }

    void compass(){
        V o{37,-25,16};
        float a=-pi*.68f+3.5f*at(.18f,.52f)-2.54f*at(.60f,.81f);
        grip=o+wheel(20,a)+V{0,0,12};
        float needle=a-.24f*hit(.16f,.28f,.49f)+.49f*tail(t,.49f)+.25f*tail(t,.81f);
        oval({37,-3,16},{13,3,8},wood);
        rod({37,-3,16},o,2.5f,brass);
        oval(o,{16,16,3.2f},ivory,{},24);
        ring(o,16,1.7f,brass);
        for(int j=0;j<8;++j)bead(o+wheel(12,pi*.25f*j)+V{0,0,2},j%2?.77f:1.21f,plum);
        auto k=count();
        for(float d:{-1.f,1.f})oval({6*d,0,0},{7,2.3f,1.4f},d>0?coral:sky);
        bead({},2.6f,brass);move(k,o+V{0,0,4},{0,0,needle});
        eye(grip);roll=.10f*std::sin(needle);wide=.2f*hit(.42f,.54f,.7f);
        lean=3*std::sin(needle);
    }

    void orrery(){
        V o{2,-80,1};origin={39,-4,0};
        float ang=tau*2.33f*at(.12f,.88f);
        oval({43,-3,2},{14,3,9},wood);rod({43,-3,2},{43,-80,2},1.8f,brass);
        rod({43,-80,2},o,1.2f,brass);
        bead(o,9,apricot);
        for(int j=0;j<2;++j){
            float r=19+12.f*j;
            V tilt{j?1.20f:1.07f,0,j?-.16f:.23f};
            float phase=ang*(j?-.74f:1.32f)+1.4f*j;
            V q=o+rotate(wheel(r,phase),tilt);
            ring(o,r,.73f,brass,tilt,36);
            bead(q,j?6.f:4.2f,j?sky:coral);
            if(j){
                ring(q,8,.94f,ivory,{1.12f,0,.17f});
                eye(q);
            }
        }
        V hub{43,-39,4},lever=hub+wheel(9,ang);
        oval(hub,{11,11,3},sea);
        rod(hub+V{0,0,4},lever+V{0,0,4},1.65f,brass);
        rod(lever,lever+V{0,0,10},1.91f,wood);
        grip=lever+V{0,0,12};
        roll=.12f*std::sin(ang*.74f);lean=-roll*45;wide=.18f;
    }

    void glider(){
        // Closed out-and-back banking arc. The green hand stays at the
        // launch point until it has to swing up to catch the wing again.
        origin={29,-44,12};
        float launch=hit(.11f,.19f,.26f),flight=at(.20f,.79f),a=flight*tau;
        V plane{35*std::cos(a)+16*std::sin(a),-61-20*(1-std::cos(a))-12*std::sin(a)+6*launch,
                20+7*std::sin(a)};
        float catchIt=hit(.75f,.79f,.90f);
        auto j=count();
        V nose{20,0,0},keel{-11,7,0},tail{-14,0,0};
        for(float d:{-1.f,1.f}){
            V wing{-13,-1,16*d},root{-13,0,3*d};
            fold(nose,root,wing,d>0?ivory:sky);
            fold(nose,keel,root,d>0?apricot:coral);
            fold(keel,tail,root,wood);
            rod(root,wing,.63f,d>0?sky:ivory);
            rod(nose,wing,.62f,d>0?sky:ivory);
            rod(nose,root,.54f,wood);
        }
        rod(nose,keel,.84f,sky);
        move(j,plane,{.44f*std::sin(a),-.38f*std::sin(a),-.33f-a});
        float fly=gate(t,.20f,.34f,.69f,.79f);
        grip=mix(plane+V{0,8,0},{24,-35,18},fly);
        eye(plane);lean=4*launch-7*std::sin(a*.5f)+4*catchIt;
        squash=-.09f*(launch+catchIt)+.07f*hit(.2f,.29f,.4f);
        smile=.9f*hit(.79f,.86f,.96f);
    }

    void sail(){
        V centre{16,-7,37};origin=centre;
        oval({16,-4,37},{40,4,14},sea,{},24);
        oval(centre,{38,1.9f,13},sky,{},24);
        float e=at(.23f,.58f)-at(.59f,.88f),a=2*e-1;
        float drive=hit(.16f,.25f,.36f);
        V keel=centre+V{20*a,-3+std::sin(7*pi*t),0};
        auto k=count();
        oval({},{15,5,6},coral);
        oval({0,-3,0},{15.4f,2,6.3f},ivory);
        rod({-2,0,0},{-2,-28,0},1.1f,wood);
        fold({-1,-26,0},{-1,-7,0},{12,-7,2},cream);
        fold({-4,-21,0},{-4,-7,0},{-12,-7,-2},brass);
        move(k,keel,{0,.19f*std::sin(5*t),.17f*std::sin(7*pi*t)+.15f*drive});
        grip={-31+8*drive+13*e,-23+10*drive,37};
        eye(keel);lean=4*a;roll=-.087f*a;squash=-.07f*drive;
    }

    void yoyo(){
        float q=3*unitTime(t,.14f,.86f),cyc=q-std::floor(q);
        float fall=.5f-.5f*std::cos(tau*cyc);
        float snap=std::sin(tau*cyc),wind=40*fall;
        grip={37+4*snap,-55-3*std::sin(tau*cyc),10};
        V disc=grip+V{-5*snap,14+31*fall,0};
        rod(grip,disc,.82f,oak);
        for(float d:{-1.f,1.f})oval(disc+V{0,0,4*d},{9,9,2.8f},berry);
        rod(disc+V{0,0,-3},disc+V{0,0,5},3,brass);
        oval(disc+V{0,0,6},{6.5f,6.5f,1.3f},ivory);
        bead(disc+wheel(3.7f,wind)+V{0,0,7.3f},1.6f,coral);
        eye(disc);lean=3-3*snap;roll=.075f*snap;squash=.05f-.11f*fall;
    }

    void gyro(){
        V hub{39,-26,9};
        float a=at(.27f,.86f),tilt=.58f*std::sin(4*pi*a);
        float spin=16*pi*(1-std::pow(1-a,2));
        oval({39,-3,9},{11,3,10},wood);
        rod({39,-1,9},hub,2.7f,brass);
        ring(hub,18,1.9f,brass,{0,tilt,0});
        ring(hub,13,1.43f,sea,{spin*.32f,tilt,0});
        auto j=count();
        rod({0,-11,0},{0,11,0},1.5f,brass);
        oval({},{10,6,10},sky);
        bead({0,0,9},2.4f,ivory);bead({0,-10,0},3,coral);
        move(j,hub,{.74f,spin,tilt});
        float twist=hit(.15f,.275f,.43f);
        grip=hub+V{-10+20*twist,-25+10*twist,9};
        eye(grip);lean=3*twist-4*tilt;roll=tilt*.2f;squash=-.08f*twist;
    }

    void stack(){
        origin={21,0,32};
        Color stones[]={sea,sky,coral};
        float wobble=tail(t,.33f)+tail(t,.58f)+tail(t,.83f);
        for(int i=0;i<3;++i){
            float from=.135f+i*.25f;
            float lift=at(from,from+.19f);
            V q=mix({i*26.f-35,-5,36},{39,-5-i*9.f,16},lift);
            q.y-=arc(lift)*(14+i*4);
            q.x+=wobble*lift*(i+1);
            oval(q,{14-i*2.f,5,10.f-i},stones[i],{0,.17f*i,.05f*wobble},20);
            if(!i)grip=q+V{0,-9,0};
            else grip=mix(grip,q+V{0,-9,0},at(from-.078f,from));
        }
        eye(grip);lean=.13f*grip.x;roll=-lean*.026f;
        squash=-.014f*std::max(0.f,grip.y+24);smile=hit(.82f,.875f,.96f);
    }

    void abacus(){
        origin={32,0,32};
        for(float x:{9.f,57.f})box({x,-12,32},{2,12,3},1.65f,wood);
        box({33,-1.8f,32},{26,1.8f,4},1.8f,wood);
        box({33,-22.2f,32},{26,1.8f,4},1.8f,wood);
        float beat=0;
        for(int row=0;row<2;++row){
            float side=row?-1.f:1.f,y=-16+8.f*row;
            rod({10,y,32},{56,y,32},.88f,brass);
            float slide=0;
            for(int i=0;i<3;++i){
                float moment=.15f+.39f*row+i*.089f;
                slide+=at(moment,moment+.075f)/3;
                beat+=hit(moment,moment+.055f,moment+.081f);
            }
            float x=33+side*(-10+20*slide);
            for(int j=-1;j<=1;++j)oval({x+j*7.f,y,32},{3,3.6f,4},j==0?ivory:row?coral:sea);
            grip=mix(grip,{x-side*13,y,37},row?at(.406f,.536f):1);
        }
        eye(grip);squash=-.044f*beat;lean=(grip.x-32)*.087f;roll=-lean*.03f;
        smile=hit(.79f,.86f,.97f);
    }

    void dishes(){
        origin={0,0,1};
        float shift=at(.21f,.45f)-at(.55f,.8f);
        for(int i=0;i<2;++i){
            const float side=i?1.f:-1.f;
            V tip{side*40,-52-i*7.f,4};
            oval({tip.x,-2.5f,4},{9,2.5f,8},wood);
            rod({tip.x,-3,4},tip,1.65f,brass);
            const float f=at(.13f+.31f*i,.86f);
            float a=tau*(i?5:7)*f;
            auto k=count();
            oval({},{17,2.4f,17},i?coral:sky);
            oval({0,-1,0},{14,2,14},ivory);
            bead(rotateY({11,-2,0},a),2,brass);
            move(k,tip,{.2f*std::sin(a),0,.2f*std::cos(a)});
        }
        grip={-37+74*shift,-60-7*shift-17*arc(shift),10};
        eye(grip);lean=.15f*grip.x;roll=-.023f*lean;wide=.24f*arc(shift);
    }

    void chimes(){
        origin={0,-72,-10};
        float sweep=at(.17f,.71f);
        float hitForce=0;
        for(float d:{-42.f,42.f}){
            rod({d,0,-6},{d,-94,-6},1.5f,wood);
            oval({d,-2,-6},{7,2.1f,8},brass);
        }
        rod({-44,-94,-6},{44,-94,-6},2,brass);
        for(int j=0;j<4;++j){
            float x=-26+17.5f*j;
            float t0=.17f+.54f*(.23f+.18f*j);
            float click=tail(t,t0,43,8);hitForce+=click;
            auto k=count();float end=26-2.f*j;
            rod({},{0,9,0},.7f,oak);
            rod({0,9,0},{0,end,0},3,j%2?coral:brass);
            bead({0,end,0},3.1f,ivory);
            move(k,{x,-94,-6},{.15f*click,0,-.55f*click});
        }
        grip={-38+76*sweep,-68-6*sweep,0};
        eye(grip);squash=.044f*hitForce;lean=.13f*grip.x;roll=-.02f*lean;
        smile=hit(.68f,.8f,.95f);
    }

    void mirror(){
        V o{40,-33,9};
        float check=at(.26f,.46f)-at(.64f,.78f),peek=std::sin(tau*check);
        float angle=.19f+.57f*check;
        oval({40,-3,9},{12,3,9},wood);rod({40,-3,9},o,2.6f,brass);
        auto k=count();
        oval({},{16,20,3},brass,{},24);
        oval({0,0,1.8f},{14,18,2.2f},0xbde5e8,{},24);
        oval({-4+3*check,-6,3.65f},{1.85f,8,.42f},cream,{0,0,.43f});
        oval({2+3*check,-9,3.32f},{.92f,4,.51f},cream,{0,0,.41f});
        move(k,o,{0,-angle,-.09f});
        grip=o+rotate({15,0,2},{0,-angle,-.09f})+V{5,0,1};
        lean=6*check+4*peek;roll=.19f*peek-.06f;eye(o);
        wide=.27f*hit(.38f,.48f,.57f);smile=hit(.59f,.68f,.79f);
        squash=.064f*std::sin(2*pi*check);
    }

    void study(){
        V leaf{36,-4,23};
        oval(leaf,{17,4,10},jade,{0,.2f,0});
        float shift=at(.11f,.51f)-at(.58f,.89f);
        float angle=-.27f+.39f*shift;
        V beetle{32+8*shift,-11,22};
        oval(beetle,{5,4,4},coral);
        bead(beetle+V{4,-1,1},2.75f,plum);
        for(int i:{-1,1})bead(beetle+V{2.f*i,-2,3},1,oak);
        V glass=beetle+V{-7,-3,12}*(1-shift)+V{2,-5,10};
        auto k=count();
        ring({},13,1.8f,brass);
        if(m)m->ellipsoid({},{12.5f,12.5f,3},{0x9bdeef,.29f,Glass});
        rod({9,-9,0},{20,-20,0},2.55f,wood);
        oval({-6,-5,2.55f},{1,4,.41f},cream,{0,0,.56f});
        move(k,glass,{-.25f,.21f,angle});
        grip=glass+rotate({19,-19,0},{-.25f,.21f,angle});
        eye(beetle);lean=4+4*shift;roll=-.11f*shift;wide=.35f*shift;
        squash=-.11f*shift;
    }

    void lighthouse(){
        origin={40,0,15};
        float turn=at(.22f,.88f)*tau*2.6f;
        float flash=std::pow(.5f+.5f*std::cos(turn),9.f);
        oval({40,-4,15},{17,4,14},sea);
        for(int i=0;i<4;++i){
            float y=-5-9.f*i;
            rod({40,y,15},{40,y-9,15},12-i*1.38f,i%2?coral:ivory);
        }
        oval({40,-42,15},{14,2,14},oak);
        rod({40,-43,15},{40,-58,15},6.5f,brass);
        V o{40,-50,15};V glow=rotateY({-7,0,0},turn);
        if(m)m->ellipsoid(o+glow,{5,5,5},{0xffdf8c,1,Glow});
        oval({40,-58,15},{10,4,10},sea);bead({40,-63,15},3,brass);
        float push=hit(.12f,.24f,.38f);
        grip={27+6*push,-43-4*push,25};
        eye(o);lean=-6*flash;roll=.095f*flash;
        smile=.82f*flash;squash=-.092f*flash;
    }

    void windmill(){
        float breathe=hit(.13f,.245f,.41f)+hit(.52f,.62f,.76f);
        V o{37+4*breathe,-57,13};
        grip=o+V{0,33,0};rod(o,grip,1.7f,wood);
        float a=0;
        for(float q:{.22f,.60f}){
            float d=unitTime(t,q,q+.42f);
            a+=tau*3.5f*(1-std::pow(1-d,2));
        }
        Color tint[]={sea,coral,brass,sky};
        for(int i=0;i<4;++i){
            auto k=count();
            fold({0,0,0},{-9,-18,2},{9,-19,-3},tint[i]);
            fold({0,0,0},{9,-19,-3},{7,-10,6},ivory);
            rod({-9,-18,2},{9,-19,-3},.72f,tint[i]);
            fold({0,0,0},{7,-10,6},{-5,-7,3},tint[i]);
            rod({0,0,0},{7,-10,6},.75f,tint[i]);
            move(k,o,{0,0,a+i*pi*.5f});
        }
        bead(o+V{0,0,3},4,brass);
        eye(o);lean=6*breathe-2;roll=-.12f*breathe;
        squash=-.105f*breathe+.075f*hit(.38f,.45f,.52f);
        smile=.65f*breathe;
    }

    void hat(){
        float put=at(.13f,.43f)-at(.76f,.93f);
        float tilt=.42f*std::sin(tau*at(.40f,.79f));
        lean=8*tilt;roll=-.36f*tilt;
        squash=-.093f*hit(.41f,.46f,.55f);
        float crown=-51-54*squash;
        V o{46*(1-put)+lean,crown+11*(1-put)-29*arc(put),6};
        origin=o;
        auto k=count();
        for(float side:{-1.f,1.f}){
            V a{-25,2,0},b{25,2,0},c{0,-23,0},d{0,2,17*side};
            fold(a,c,d,side>0?sky:ivory);fold(b,c,d,side>0?ivory:sky);
            fold(a,d,{-19,-6,8*side},brass);
            fold(b,d,{19,-6,8*side},brass);
        }
        ring({0,1,0},19,2.65f,ivory,{pi*.5f,0,0});
        move(k,o,{0,0,tilt*.35f-.34f*(1-put)});
        grip=o+V{18,-5,3};eye(o,.66f);
        wide=.21f*(1-put);smile=hit(.43f,.53f,.64f);
    }

    void bounce(){
        origin={0,0,0};
        float contact=hit(.12f,.22f,.29f)+hit(.46f,.535f,.60f)+hit(.74f,.80f,.87f);
        float hop=arc(unitTime(t,.23f,.515f))+.62f*arc(unitTime(t,.55f,.79f));
        float pad=-14+6*contact;
        box({0,-2,0},{26,2,16},1.9f,wood);
        for(float d:{-1.f,1.f}){
            if(!m)break;
            std::vector<V> spring;
            for(int j=0;j<=36;++j){
                float t0=j/36.f,a=tau*3*t0;
                spring.push_back({d*16+3*std::cos(a),-4+(pad+6)*t0,3*std::sin(a)});
            }
            m->tube(spring,1,{brass},7);
        }
        oval({0,pad,0},{28,4,20},berry,{},24);
        raise=4-pad+42*hop;roll=.14f*std::sin(5*pi*t)*hop;
        squash=-.20f*contact+.086f*hop;
        grip={31,-36-raise-10*hop,6};smile=.96f*hop;
        eye({0,-48-raise,0},.52f);
    }

    void beat(){
        float swing=.61f*std::sin(8*pi*t)*gate(t,.13f,.25f,.75f,.91f);
        float tick=std::pow(std::abs(swing)*1.64f,5);
        V pin{40,-11,12};
        box({40,-5,6},{16,5,9},3,wood);
        for(float d:{-1.f,1.f})rod({40+d*12,-7,6},{40+d*3,-48,6},3.6f,oak);
        rod({40,-7,6},{40,-48,6},3.4f,ivory);
        oval({40,-48,6},{6.7f,3.8f,4},oak);
        V arm=rotateZ({0,-39,0},swing);
        rod(pin,pin+arm,1.5f,brass);
        bead(pin,4.8f,brass);bead(pin+arm,3.5f,coral);
        V weight=pin+arm*(.44f+.34f*at(.24f,.61f));
        oval(weight,{5,4,3},sea,{0,0,swing});
        grip=mix(weight+V{0,0,8},{25,-38,16},at(.6f,.78f));
        eye(weight);lean=7*swing;roll=-.24f*swing;
        squash=-.084f*tick;
    }

    void fish(){
        float flight=at(.18f,.56f)-at(.60f,.88f);
        float height=arc(flight);
        float course=.5f+.5f*std::cos(tau*t);
        V o{44-88*flight,-13-82*height,12};
        float splash=hit(.47f,.59f,.69f);
        V ringAt{0,-93,10};origin=ringAt;
        ring(ringAt,17,2,brass,{0,1.16f,0});
        grip=ringAt+V{0,16,1};
        for(float side:{-1.f,1.f})oval({44*side,-4-3*splash,12},{17,4+3*splash,12},sky);
        auto k=count();
        oval({},{13,7,7},coral);
        oval({-3,3,2},{9,4,5},apricot);
        float tail=.43f*std::sin(14*pi*t);
        for(float d:{-1.f,1.f}){
            oval({13,4*d,0},{6,3,2},apricot,{0,tail,d*.68f});
            bead({-7,-2,5.5f*d},1.6f,plum);
        }
        float direction=at(.51f,.64f);
        move(k,o,{0,pi*direction,.96f*(1-2*flight)*(1-2*direction)*std::sqrt(height)+.07f*course});
        eye(o);lean=(flight-.5f)*-14;roll=.26f*(flight-.5f);wide=.29f*height;
        squash=-.12f*splash;
    }

    void bowl(){
        origin={3,0,34};
        float run=unitTime(t,.235f,.60f);
        V ball{-28+73*run,-10,34};
        for(int j=0;j<3;++j){
            float fall=at(.515f+.063f*j,.66f+.069f*j);
            float side=j==0?0.f:j==1?-1.f:1.f;
            V pivot{36+10*std::abs(side)+7*fall,-1-6*arc(fall),34+side*(9+8*fall)};
            auto k=count();
            oval({0,-6,0},{5,7,5},ivory);rod({0,-8,0},{0,-17,0},2.7f,ivory);
            bead({0,-18,0},3.8f,ivory);
            rod({0,-12,0},{0,-15,0},3.4f,coral);
            pivot.y-=4*fall;
            move(k,pivot,{-.77f*side*fall,0,1.49f*fall});
        }
        float recoil=at(.535f,.77f);
        ball.x-=30*recoil;
        oval(ball,{10,10,10},sky,{},22);
        auto k=count();
        for(int j=0;j<3;++j)bead(wheel(3,tau*j/3)+V{0,0,9.3f},1.41f,plum);
        move(k,ball,{0,0,(ball.x+28)/10});
        float swing=hit(.14f,.29f,.56f);
        grip={-42+15*swing+28*at(.31f,.72f),-16-4*at(.35f,.69f),35};
        eye(ball);lean=-4+10*run;roll=-lean*.02f;
        squash=-.13f*swing;smile=hit(.69f,.80f,.96f);
    }
};
} // namespace prune_props

inline void pruneSolo(Play& v){
    if(v.w<=0)return;
    prune_props::Act a(v);
    switch(v.id){
    case 0:a.domino();break;
    case 1:a.compass();break;
    case 2:a.orrery();break;
    case 3:a.glider();break;
    case 4:a.sail();break;
    case 5:a.yoyo();break;
    case 6:a.gyro();break;
    case 7:a.stack();break;
    case 8:a.abacus();break;
    case 9:a.dishes();break;
    case 10:a.chimes();break;
    case 11:a.mirror();break;
    case 12:a.study();break;
    case 13:a.lighthouse();break;
    case 14:a.windmill();break;
    case 15:a.hat();break;
    case 16:a.bounce();break;
    case 17:a.beat();break;
    case 18:a.fish();break;
    case 19:a.bowl();break;
    default:return;
    }
    a.finish();
}
} // namespace prune::world

