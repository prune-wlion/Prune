#pragma once
#include "nest_play_api.h"
#include "octopus.h"

namespace prune::world::zy_room {
using sculpt::V;
using sculpt::pi;
using sculpt::tau;
using sculpt::rotateZ;
using sculpt::rotateY;
using sculpt::step;
using sculpt::bump;
using sculpt::gate;
using RGB=uint32_t;
constexpr RGB plum=0x674568,pink=0xe99394,apricot=0xf5ac76,gold=0xfadb8b,
              pine=0x558978,mint=0x95c9a3,cream=0xffefd5,sky=0x86c4d6,
              lake=0x467c9c,wood=0xbf8059,lilac=0xb397cb,berry=0xa36483;

// Local axes are the room axes. Props and the pose share a single 45-unit
// foot origin and the same clock. Only new vertices are transformed.
struct Solo {
    Play& v;
    Pose& b;
    sculpt::Mesh* m;
    const float t,w,k;
    const V foot;
    const size_t start;
    V pivot{};
    explicit Solo(Play& p):v(p),b(p.b),m(p.mesh),t(p.u),w(p.w),k(p.h/45),
        foot{p.x,p.y,p.z},start(m?m->vertices.size():0){}

    float hit(float a,float h,float d)const{return bump(t,a,h,d);}
    float hold(float a,float b,float c,float d)const{return gate(t,a,b,c,d);}
    float tail(float at,float speed=70,float loss=13)const{
        float u=std::max(0.f,t-at);return std::sin(u*speed)*std::exp(-loss*u);
    }
    void move(float dx,float up,float dz=0){
        v.x+=dx*k*w;v.y-=up*k*w;v.z+=dz*k*w;
    }
    void look(float x,float up){
        b.gazeX+=w*x;b.gazeY+=w*up;b.yaw+=w*.28f*x;b.pitch+=w*.18f*up;
    }
    void blink(float a,float curl=-1){
        float f=std::clamp(a*w,0.f,1.f);
        b.eyeOpen*=1-.98f*f;b.curl+=(curl-b.curl)*f;
    }
    void lean(float x){
        b.roll-=w*.225f*x;b.bend+=w*.064f*x;
    }
    void press(float power){
        b.stretch-=w*.14f*power;
        b.lag+=w*.41f*power;
    }
    void fold(float amount){
        b.rub+=w*amount;b.dab+=w*.55f*std::abs(amount);
        (amount<0?b.tapLeft:b.tapRight)+=w*.69f*std::abs(amount);
    }
    float hop(float a,float d,float height){
        float h=std::clamp((t-a)/(d-a),0.f,1.f),arc=4*h*(1-h);
        float down=hit(a-.064f,a-.014f,a+.018f),land=hit(d-.01f,d+.02f,d+.082f);
        press(down-.57f*arc+land-.3f*tail(d+.045f));
        b.tapLeft+=.41f*arc*w;b.tapRight+=.32f*arc*w;
        move(0,height*arc);return arc;
    }
    void oval(V c,V r,RGB color,V rot={},sculpt::Finish finish=sculpt::Matte,float alpha=1){
        if(m)m->ellipsoid(c,r,{color,alpha,finish},rot,r.x>8?18:12,r.x>8?10:7);
    }
    void bead(V p,float r,RGB color){oval(p,{r,r,r},color);}
    void stick(V a,V c,float r,RGB color,int sides=9){
        if(m)m->rod(a,c,r,{color},sides);
    }
    void box(V c,V r,float bevel,RGB color,float tilt=0){
        if(!m)return;
        auto i=m->vertices.size();
        cube::block(*m,c,r,bevel,color);
        if(tilt)for(;i<m->vertices.size();++i){
            auto& e=m->vertices[i];e.p=c+rotateZ(e.p-c,tilt);e.n=rotateZ(e.n,tilt);
        }
    }
    template<class Curve>
    void thread(int count,float r,RGB color,Curve curve){
        if(!m||r<=.02f)return;
        std::vector<V> p;p.reserve(count+1);
        for(int i=0;i<=count;++i)p.push_back(curve(float(i)/count));
        m->tube(p,r,{color},7);
    }
    void hoop(V p,float a,float r,RGB color,bool flat=false){
        thread(24,r,color,[&](float u){
            float x=a*std::cos(tau*u),y=a*std::sin(tau*u);
            return p+(flat?V{x,0,y}:V{x,y,0});
        });
    }
    void finish(){
        if(!m)return;
        // The small prop unfolds at its contact point. Preserve all earlier meshes.
        float scale=.13f+.87f*w;
        float shade=v.s.phase==Midnight?.35f:v.s.phase==Dusk?.17f:v.s.phase==Dawn?.1f:0;
        for(size_t i=start;i<m->vertices.size();++i){
            auto& a=m->vertices[i];
            a.p=foot+(pivot+(a.p-pivot)*scale)*k;
            a.mat.alpha*=step(w,0,.55f);
            if(shade&&a.mat.finish!=sculpt::Glow){
                auto c=a.mat.rgb;
                auto target=v.s.phase==Midnight?0x38254du:0xf6aa82u;
                auto mix=[&](int bit){return unsigned(((c>>bit)&255)*(1-shade)+((target>>bit)&255)*shade)<<bit;};
                a.mat.rgb=mix(16)|mix(8)|mix(0);
            }
        }
    }

    // 20. An actual corrugated bellows between two moving maple cheeks.
    void concertina(){
        float q=step(t,.11f,.86f),a=tau*(2.65f*q+.35f*q*q);
        float open=.5f-.5f*std::cos(a),sway=std::sin(a*.5f);
        float span=10+8*open,lift=1.25f*open,tilt=.096f*sway;
        b.tapLeft+=w*(.52f*open+.26f*sway);b.tapRight+=w*(.52f*open-.26f*sway);
        lean(.62f*sway);press(.66f*(.5f-open));blink(hold(.37f,.47f,.67f,.76f));
        look(.28f*sway,-.4f);
        V c={0,-9.3f-lift,29};pivot=c;
        auto at=[&](float x,float y,float z){return c+rotateZ({x,y,z},tilt);};
        if(!m)return;
        for(int i=0;i<=12;++i){
            float x=span*(i/6.f-1),a=i%2?4.95f:6.7f;
            for(int j=0;j<10;++j){
                float theta=tau*j/10;
                V n={0,std::cos(theta),std::sin(theta)};
                auto id=m->add(at(x,a*n.y,a*n.z),rotateZ(n,tilt),{i%2?plum:lilac});
                if(i){auto k=j==9?id-9:id+1;m->quad(id-10,k-10,k,id);}
            }
        }
        for(int side:{-1,1}){
            float x=side*(span+2.4f);
            box(at(x,0,-2),{3,6.9f,10},2,wood,tilt);
            for(int i:{-1,0,1})bead(at(x,3.8f*i,8),1.1f,cream);
            stick(at(x,0,-9),at(side*19,-1,-11),2,plum);
        }
    }
    // 21. The cord clears the crown on the backswing and passes below
    // the feet only on the airborne part of a parabolic jump.
    void rope(){
        float phase=std::clamp((t-.17f)/.22f,0.f,3.f);
        float angle=tau*(phase-.5f)-.5f*pi*(1-hold(.105f,.17f,.83f,.905f));
        for(int i=0;i<3;++i){
            float a=.17f+.22f*i;
            hop(a+.056f,a+.164f,36);
        }
        float h=(v.y-foot.y)/k-13;
        float turn=std::sin(angle),under=std::cos(angle);
        b.tapLeft+=.31f*w*turn;b.tapRight+=.31f*w*turn;
        look(.13f*turn,-.28f*under);blink(hit(.825f,.9f,.99f));
        pivot={0,-11,5};
        for(int side:{-1,1}){
            stick({side*24.f,h+3,8},{side*33.f,h,4},2.1f,plum);
            bead({side*33.f,h,4},2.3f,gold);
        }
        thread(32,1.22f,sky,[&](float u){
            float r=std::sin(pi*u),x=-std::cos(pi*u);
            return V{(33+11*r)*x,h+44*under*r,4+44*turn*r};
        });
    }
    // 22. Wind the key twice. A short wheel run consumes the spring.
    void duck(){
        float a=hit(.09f,.16f,.25f),bump2=hit(.235f,.31f,.39f);
        float wind=step(t,.105f,.18f)+step(t,.25f,.33f);
        float roll=hold(.355f,.59f,.67f,.91f);
        float dist=23*roll,rattle=std::sin(dist*.49f);
        fold(.8f*(a+bump2));press(.48f*(a+bump2));
        move(7*hold(.47f,.73f,.82f,.97f),0);
        look(.64f+.31f*roll,-.55f);lean(.68f-.52f*roll);
        blink(hit(.655f,.715f,.79f));
        V c{34+dist,-9-.56f*rattle,14};pivot=c;
        oval(c,{12,6,7},gold);
        V head=c+V{7,-7-.9f*rattle,0};
        bead(head,6.9f,gold);bead(head+V{3,-1,5.6f},1.2f,plum);
        oval(head+V{7,1,1},{4,2,3.2f},apricot);
        oval(c+V{-2,0,5},{6,3.4f,2.7f},cream,{0,0,-.3f+.22f*rattle});
        V key=c+V{-6,-9,0};
        stick(key,c+V{-5,-2,0},1,wood);
        V axis=rotateY({2.5f,0,0},pi*(wind-2*step(t,.36f,.6f)));
        for(int side:{-1,1}){
            bead(key+axis*float(side),2.2f,wood);
            V hub{c.x+side*5.8f,-3.5f,18};
            stick(hub,hub+V{0,0,3},3.5f,pine,14);
            stick(hub-V{0,0,10},hub-V{0,0,7},3.5f,pine,14);
            bead(hub+rotateZ({1.7f,0,3},dist/3.5f),.87f,cream);
        }
    }
    // 23. Two squeezes extend a stalk, the third pops a daisy open.
    void daisy(){
        float pump=0,grow=0;
        for(float a:{.13f,.30f,.47f}){
            pump+=hit(a-.06f,a,a+.081f);
            grow+=step(t,a,a+.16f)/3;
        }
        float bloom=hold(.48f,.625f,.79f,.97f);
        grow*=1-step(t,.835f,.97f);
        float leanX=5*tail(.515f,49,8)-2*grow;
        look(.68f,-.6f+1.15f*grow);lean(.7f-pump*.34f-.95f*bloom);
        fold(hold(.04f,.13f,.49f,.58f)*.52f);press(pump*.77f);
        b.eyeWide+=.36f*hit(.49f,.59f,.72f);blink(hit(.74f,.79f,.89f));
        pivot={30,-2,23};
        V pot{34,-7,21},base{34,-11,21},tip{34+leanX,-11-35*grow,21};
        stick(pot+V{0,7,0},base,9,apricot,18);hoop(base,9,1.7f,cream,true);
        oval(base,{8,1,8},wood);
        oval({23,-4+2*pump,23},{5,4-2*pump,5},mint);
        if(grow<.002f)return;
        thread(10,1.3f*grow,pine,[&](float u){return base+(tip-base)*u+V{3*grow*std::sin(pi*u),0,0};});
        for(int s:{-1,1})
            oval(base+(tip-base)*(.38f+.1f*s)+V{3+s*5*grow,-3*grow,0},
                 V{7,3,2}*grow,mint,{0,0,s*-.65f});
        for(int i=0;i<6;++i){
            auto a=tau*i/6+.36f*bloom;
            oval(tip+rotateZ({8*bloom,0,0},a),{6.4f*bloom,3.6f*bloom,2.25f*bloom},
                 cream,{0,0,a});
        }
        bead(tip+V{0,0,2},4*grow,gold);
    }
    // 24. Cup the wide ear of a nautilus against the left side, listen,
    // flinch at a loud wave, then let it roll gently back to the rug.
    void nautilus(){
        float hear=hold(.12f,.31f,.69f,.9f);
        float startle=hit(.435f,.498f,.63f);
        float nod=hit(.32f,.4f,.48f)+hit(.552f,.635f,.72f);
        move(5*startle,0);
        fold(-.91f*hear);lean(-.6f+.95f*startle);look(-.61f*(1-hear),-.55f*(1-hear));
        b.pitch+=.16f*nod;b.eyeWide+=.36f*startle;b.stretch+=.13f*startle;
        blink(.95f*nod,1);
        V c{-39+7*hear-3*startle,-11-12*hear-1.4f*startle,9-3*hear};
        pivot=c;
        float angle=-.74f*(1-hear)+.31f*startle;
        oval(c,{10,10.8f,6.8f},apricot,{0,0,angle});
        oval(c+rotateZ({6,4,-1},angle),{5.9f,4.6f,7},cream,{0,0,angle});
        thread(31,1.05f,cream,[&](float a){
            float f=1+7.8f*a;
            return c+rotateZ({f,0,6.9f-3.8f*a*a},angle+tau*1.45f*a);
        });
    }
    // 25. The bubble grows on the actual mouth plane, then drifts free.
    // Reach it at the top of a short jump. The shell collapses into droplets.
    void bubble(){
        float inhale=hit(.03f,.12f,.205f),exhale=hold(.13f,.17f,.36f,.42f);
        float drift=step(t,.36f,.58f),rise=step(t,.418f,.641f);
        float pop=step(t,.622f,.661f),shrink=1-pop;
        float fly=hop(.538f,.737f,26);
        press(-.63f*inhale+.34f*exhale);
        move(9*drift*(1-step(t,.77f,.94f)),0);
        b.mouth+=w*.91f*exhale;fold(.85f*fly);
        look(.77f*drift,.76f*rise);blink(hit(.613f,.67f,.8f));
        float size=13*step(t,.145f,.361f);
        V c{49*drift,-22.5f*(1+zyMouthY)-27*rise,22.5f*zyMouthZ+size-14*drift};
        pivot=c;
        float r=size*shrink;
        if(r>.04f){
            oval(c,{r,r*(1+.055f*std::sin(55*t)),r},sky,{},sculpt::Glass,.52f);
            oval(c+V{-.43f,-.58f,.69f}*r,V{.13f,.24f,.11f}*r,cream,{0,0,.75f});
        }
        if(t>.62f&&t<.813f){
            float u=(t-.62f)/.193f;
            for(int i=0;i<6;++i){
                V d=rotateZ({10+14*u,0,0},tau*i/6+.24f);
                bead({49+d.x,-45+d.y+19*u*u,20+i*1.3f},1.9f*(1-u),i%2?sky:cream);
            }
        }
    }
    // 26. A hollow mould packs a little castle, then slides up and off.
    void castle(){
        float lift=hold(.355f,.56f,.73f,.93f);
        float tap=hit(.1f,.168f,.222f)+hit(.232f,.298f,.37f);
        float flag=hold(.571f,.64f,.732f,.778f);
        float q=hold(.471f,.583f,.741f,.817f);
        move(5*q,0);press(tap*.78f-.53f*lift);fold(-.92f*lift);
        look(-.74f,-.55f+.81f*flag);lean(-.38f+.84f*lift);
        blink(hit(.602f,.686f,.76f));
        V c{-40,-2,18};pivot=c;
        // Stonework is uncovered only as the rim moves past it.
        float reveal=step(lift,0,.73f);
        if(reveal>.002f){
            box(c+V{0,2-7*reveal,0},{9,7*reveal,7},1.4f,gold);
            V door=c+V{0,2-3*reveal,7};
            box(door,{2.5f,3*reveal,.6f},.42f,wood);
            for(int j:{-1,0,1})box(c+V{6.7f*j,2-15*reveal,0},{2,2*reveal,7},1,gold);
            if(flag>.01f){
                V point=c+V{-5,-15-11*flag,0};
                stick(point,c+V{-5,-14,0},.77f,wood);
                box(point+V{3.6f,1.4f,0},{4.3f,2.55f*flag,.85f},.5f,pink,-.17f);
            }
        }
        V rim=c+V{17.2f*q,.64f-17.1f*lift,5.5f*q};
        float height=11.35f-2*tap;
        // A ring, lid and fluted staves leave the underside open.
        V top=rim+V{0,-height,0};
        for(int j=0;j<16;++j){
            V side=rotateY({10.65f,0,0},tau*j/16);
            stick(top+side,rim+side,2.15f,j%2?sky:lake,8);
        }
        hoop(rim,11.5f,1.3f,cream,true);
        stick(top,top+V{0,2,0},11.6f,sky,18);
    }
    // 27. The leaf balances on the moving crown. Droplets run to the low
    // edge, then fall on a ballistic path as zy deliberately switches sides.
    void dew(){
        float beat=std::sin((t-.13f)*tau*2.35f);
        float tilt=.26f*beat*w;
        float nod=hit(.27f,.35f,.46f)+hit(.68f,.78f,.85f);
        b.roll-=tilt;b.bend+=.025f*beat*w;press(.28f*nod);
        look(-.78f*beat,.86f);blink(hit(.43f,.489f,.58f)+hit(.804f,.859f,.944f));
        V c{21*std::sin(tilt),-46.6f+1.8f*nod,0};pivot=c;
        oval(c,{30,2.8f,20},pine,{.11f,0,tilt});
        for(float side:{-1.f,1.f}){
            oval(c+rotateZ({side*10,-1.2f,0},tilt),{19,2.3f,17},mint,{.13f,0,tilt-.045f*side});
            thread(12,.62f,pine,[&](float a){
                return c+rotateZ({side*26*a,-3.67f+2*a*a,0},tilt);
            });
        }
        stick(c,c+rotateZ({-3,-8,1},tilt),1.35f,pine);
        for(int i=0;i<3;++i){
            float edge=.13f+(.25f+.5f*i)/2.35f;
            float p=std::clamp(1+(t-edge)/.173f,0.f,1.f),side=i%2?-1.f:1.f;
            float f=std::clamp((t-edge)/.124f,0.f,1.f);
            float size=3.2f*step(p,0,.32f)*(1-step(f,.82f,1));
            V d=c+rotateZ({side*27*p*p,-6+2*p*p,4},tilt);
            if(f>0){
                float nodAtEdge=bump(edge,.27f,.35f,.46f)+bump(edge,.68f,.78f,.85f);
                d=V{side*21*std::sin(.26f),-46.6f+1.8f*nodAtEdge,0}
                 +rotateZ({side*27,-4,4},.26f*side);
                d.x+=side*14*f;d.y+=(-d.y-1)*f*f;
            }
            bead(d,size,sky);
            if(size>.4f)bead(d+V{-.39f,-.55f,.7f}*size,.27f*size,cream);
        }
    }
    // 28. A toy bee on a tapered coil. A second tap interrupts the first ring-down.
    void springBee(){
        float hitA=hit(.12f,.222f,.262f),hitB=hit(.516f,.603f,.64f);
        float kick=hitA+hitB;
        float swing=tail(.245f,54,9)+tail(.619f,54,10);
        float stretch=tail(.245f,75,9)+tail(.619f,75,9);
        float surprised=hit(.253f,.307f,.45f)+hit(.635f,.7f,.851f);
        lean(.76f*kick-.88f*surprised);
        press(kick*.85f);fold(.56f*(hit(.085f,.15f,.24f)+hit(.46f,.536f,.625f)));
        b.eyeWide+=.37f*surprised;look(.79f,.55f*stretch-.26f*kick);
        V base{36,-4,15};pivot=base;
        box(base+V{-3,1,0},{14,3,8},2.6f,wood);
        oval({23,-7+2*kick,17},{5,3-kick,6},gold);
        V top=base+V{11*swing,-22+9*kick-12*stretch,0};
        thread(60,.94f,lake,[&](float p){
            float a=tau*4*p;
            return base+(top-base)*p+V{(1-p* .45f)*4*std::cos(a),0,4*std::sin(a)};
        });
        V c=top+V{0,-4.8f,0};float angle=.35f*swing;
        oval(c,{10,6.7f,6.7f},gold,{0,0,angle});
        for(int i:{-1,1}){
            oval(c+rotateZ({3.65f*i,0,0},angle),{1.75f,6.7f,6.65f},plum,{0,0,angle});
            oval(c+V{2,-7,3.5f*i},{4.4f,5.7f,2.5f},cream,{.64f*i+.25f*swing,0,.39f});
        }
        bead(c+rotateZ({-7,-1,4.1f},angle),1.32f,plum);
    }
    // 29. A wool ball rolls out against an attached strand. Tension pulls
    // it back. Rolling angle follows travelled distance, including reversal.
    void yarn(){
        float d=hold(.18f,.53f,.58f,.779f)+.17f*hit(.78f,.846f,.951f);
        float pull=hit(.507f,.61f,.714f),tap=hit(.125f,.198f,.27f);
        // Roll away from the nearest foreground furniture, including after editing.
        float sign=foot.x-v.s.furniture[Desk].gx()<v.s.furniture[Chest].gx()-foot.x?1.f:-1.f;
        look(sign*(.6f+.4f*d),-.59f);
        fold(sign*.77f*pull);press(.47f*tap+.68f*hit(.753f,.79f,.854f));
        lean(sign*(.76f*tap-.79f*pull));move(sign*(3*tap-5*pull),0);
        V c{sign*(34+26*d),-10.9f,18+6*d};pivot={sign*29,-6,18};
        float rotation=sign*26*d/10.9f;
        oval(c,{10.2f,10.2f,10.2f},lilac,{},sculpt::Plush);
        for(int i:{-1,0,1}){
            float y=i*3.4f;
            thread(24,.82f,berry,[&](float f){
                float r=std::sqrt(100-y*y);
                return c+rotateZ({r*std::cos(f*tau),y,r*std::sin(f*tau)},rotation+.73f);
            });
        }
        V tip{sign*(21-5*pull),-6-7*pull,18};
        thread(19,1.02f,lilac,[&](float f){
            float a=(1-d)*std::sin(pi*f);
            return c+(tip-c)*f+V{0,5*a,10*a*std::sin(tau*f)};
        });
        blink(hit(.805f,.874f,.947f));
    }
    // 30. One continuous pass on a curved rail. The trailing carriage
    // samples an earlier point on the same track, with a hinged coupler.
    void rail(){
        float travel=step(t,.19f,.83f);
        auto track=[](float x){return V{x,-4.1f,38-.0048f*x*x};};
        float x=-31+80*travel;
        look(.88f*(2*travel-1),-.67f);lean(.56f*(2*travel-1));
        float whistle=hit(.095f,.172f,.275f)+hit(.705f,.79f,.894f);
        press(.63f*whistle);b.mouth+=w*.56f*whistle;
        fold(-.58f*hit(.104f,.173f,.267f)+.58f*hit(.7f,.783f,.91f));
        pivot={0,-2,36};
        thread(24,1.1f,wood,[&](float q){return track(124*q-62)+V{0,3,0};});
        V c=track(x),car=track(x-23);
        stick(c,car,1.15f,wood);
        box(car+V{0,-4,0},{8.5f,3,6},1.6f,pink);
        for(int side:{-1,1})bead(car+V{side*3.6f,-8,0},3.5f,gold);
        box(c+V{0,-4,0},{11,2,6},1.2f,pine);
        stick(c+V{-5,-9,0},c+V{10,-9,0},4.6f,lake,14);
        box(c+V{-6,-10,0},{5.1f,5,5.5f},1.9f,sky);
        box(c+V{-6,-14.5f,0},{6.3f,1.7f,6.3f},1.2f,lake);
        bead(c+V{-6,-10.5f,5},2.6f,cream);
        stick(c+V{6,-10,0},c+V{6,-15,0},2.1f,plum);
        for(auto hub:{c,car})for(int i:{-1,1}){
            V p=hub+V{5.5f*i,0,5};
            stick(p-V{0,0,10},p-V{0,0,12},3.6f,plum,13);
            stick(p,p+V{0,0,2},3.6f,plum,13);
            bead(p+rotateZ({1.7f,0,2},x/3.6f),1.04f,gold);
        }
        for(int i=0;i<3;++i){
            float a=std::clamp((t-.255f-i*.113f)*3.8f,0.f,1.f);
            float old=-31+80*step(t-a/3.8f,.19f,.83f);
            bead(track(old)+V{6-10*a,-15-24*a,0},4*std::sin(pi*a),cream);
        }
    }
    // 31. Two breaths separate the seed heads. Each seed trails its canopy.
    void seeds(){
        float breath=hit(.21f,.304f,.39f)+hit(.397f,.487f,.63f);
        float draw=hold(.075f,.216f,.573f,.778f);
        fold(.88f*draw);press(.73f*breath-.34f*draw);b.mouth+=.93f*breath*w;
        lean(.53f*draw-.81f*breath);look(.72f,.62f*step(t,.47f,.76f));
        blink(hit(.46f,.5f,.583f)+hit(.75f,.804f,.886f));
        V base{24,-8-5*draw,15},c=base+V{14-8*draw+4*breath,-18,2};pivot=base;
        stick(base,c,1.1f,pine);bead(c,3,gold);
        for(int i=0;i<9;++i){
            float sep=.271f+.021f*i+(i>4?.084f:0);
            float q=step(t,sep,.79f+.017f*i);
            V away=rotateZ({8,0,0},tau*i/9);
            V head=c+away+V{(24+3.f*(i%4))*q,(-15-8.f*(i%5))*q,(i-4)*2.f*q};
            V stem=head-away*(1-q)+V{-2,6,0}*q;
            float r=1-step(q,.74f,1);
            stick(head,stem,.57f*r,cream);
            oval(head,V{3.65f,2.5f,3}*r,cream,{0,0,pi*.5f+tau*i/9+.46f*q},sculpt::Plush);
        }
    }
    // 32. The glass stays on a brass foot. The snow has inertia after the tap.
    void globe(){
        float shake=hit(.154f,.222f,.31f)+hit(.345f,.428f,.51f);
        float r=tail(.213f,64,16)+tail(.42f,80,17);
        float swirl=hold(.205f,.382f,.58f,.88f);
        lean(-.69f*shake);look(-.71f,.49f*swirl-.5f);fold(-.62f*shake);
        press(.26f*shake);blink(hit(.714f,.798f,.911f),1);
        V c{-37+1.7f*r,-19,20};pivot={-37,-5,20};
        stick({-37,0,20},{-37,-5,20},12.7f,wood,18);
        hoop({-37,-5,20},11.6f,1.4f,gold,true);
        oval(c+V{0,10,0},{10,2.6f,9},cream);
        for(int i=0;i<3;++i)oval(c+V{0,6-4.f*i,0},{7.f-1.6f*i,4.5f,6.f-i},pine);
        bead(c+V{0,-7,0},2.1f,gold);
        for(int i=0;i<13;++i){
            float a=i*2.4f+step(t,.2f,.86f)*tau*(1+.23f*(i%4));
            float y=8.5f-swirl*(7+10*std::abs(std::sin(i*1.37f+5*t)));
            bead(c+V{9*std::cos(a),y,9*std::sin(a)},.95f,cream);
        }
        oval(c,{15,15,15},sky,{},sculpt::Glass,.22f);
        oval(c+V{-7,-8,9.8f},{1.25f,3.1f,1.1f},cream,{0,0,.7f});
    }
    // 33. Roll a curved balance board on the rug without sliding its feet.
    void board(){
        float hinge=hold(.11f,.234f,.76f,.90f);
        float a=.188f*hinge*std::sin(tau*(t*2.35f+.13f));
        float slide=8*a;
        move(slide+3*std::sin(a),11.4f,0);b.wallTurn-=w*a;
        lean(-5*a);b.tapLeft-=3.6f*a*w;b.tapRight+=3.6f*a*w;
        look(3*a,-.62f*hinge);b.eyeWide+=.27f*hit(.35f,.407f,.51f);
        blink(hit(.815f,.89f,.98f));
        pivot={0,0,0};
        V c{slide,-8,0},p=c+rotateZ({0,-1.5f,0},a);
        box(p,{38,2.3f,25},2.1f,mint,a);
        stick(c+V{0,0,-17},c+V{0,0,20},8,wood,24);
        stick(c+V{0,0,19},c+V{0,0,21},5.6f,cream,16);
        bead(c+rotateZ({2.8f,0,21},a),1.6f,plum);
    }
    // 34. A short, uneven rhythm. Each wooden tongue rattles separately.
    void marimba(){
        constexpr int score[]={0,1,3,2,3,0,3};
        float key[4]{},side=0,power=0;
        for(int i=0;i<7;++i){
            int j=score[i];
            float at=.154f+i*.098f+(i>4?.079f:0);
            float strike=hit(at-.021f,at,at+.046f);
            key[j]+=2.1f*strike-.84f*tail(at+.012f,136,32);
            float prep=hit(at-.078f,at-.029f,at);
            (j<2?b.tapLeft:b.tapRight)+=w*(prep*.93f-.52f*strike);
            side+=(j<2?-1:1)*hit(at-.09f,at-.02f,at+.064f);
            power+=strike;
        }
        lean(.54f*side);look(.61f*side,-.6f);press(.64f*power);
        blink(hit(.6f,.666f,.75f)+hit(.83f,.89f,.98f));
        pivot={0,-2,27};
        box({0,-2,28},{22,2,6},1.75f,wood);
        constexpr RGB colors[]={pink,gold,mint,sky};
        for(int i=0;i<4;++i){
            V c{-15+10.f*i,-7+key[i],28};
            box(c,{4.7f,2.3f,10.f-i},1.5f,colors[i]);
            bead(c+V{0,-2,6.f-i},1,wood);
        }
    }
    // 35. A paper lantern telescopes out from a compact base. Its
    // handle lags behind the last rib, then settles against the lid.
    void lantern(){
        float extend=hold(.18f,.42f,.69f,.86f);
        float light=hold(.27f,.47f,.7f,.832f);
        float ring=tail(.41f,51,10);
        float tug=hit(.12f,.273f,.46f)+hit(.654f,.768f,.846f);
        look(-.72f,.76f*extend-.56f);lean(-.77f*tug+.35f*light);
        fold(-.88f*tug);press(.56f*tug-.35f*extend);
        blink(hit(.364f,.416f,.526f)+hit(.683f,.753f,.858f),1);
        V p{-34,-4,18};pivot=p;
        float rise=6+23*extend+3*ring;
        stick(p,p+V{0,4,0},10.1f,plum,16);
        for(int i=0;i<7;++i){
            float u=(i+.5f)/7,r=8+4*std::sin(pi*u);
            oval(p+V{0,-rise*u,0},{r,rise*.13f,r},apricot,{},sculpt::Satin);
        }
        V c=p+V{0,-rise,0};
        stick(c,c+V{0,-2,0},9.8f,plum,16);
        thread(18,1.1f,wood,[&](float a){
            return c+sculpt::rotateX({9*std::cos(pi*a),-10*std::sin(pi*a),0},.53f*ring);
        });
        oval(p+V{0,-rise*.49f,11.78f},{3.4f,3.4f,1.6f},gold,{},sculpt::Glow,light);
    }
    // 36. A folding fan opens on one rivet. The outer sticks lag on reversal.
    void fan(){
        float open=hold(.13f,.31f,.69f,.885f);
        float gust=std::sin(31*t)*open;
        lean(-.55f*gust);look(.66f*(1-open),-.29f);
        fold(.65f+.18f*gust);press(.34f*gust);blink(.96f*hold(.3f,.44f,.618f,.745f),1);
        V axle{23,-9,23};pivot=axle;
        bead(axle,2.8f,gold);
        auto edge=[&](float f,float length){
            float a=.47f+(f-.5f)*(.18f+2.21f*open);
            float fold=(int(std::round(f*10))%2?1.f:-1.f)*open*length*.059f;
            return axle+sculpt::rotateY(rotateZ({0,-length,fold},a),.55f*gust-.18f);
        };
        for(int i=0;i<=10;++i){
            float u=i*.1f;
            V end=edge(u,25);
            stick(axle,end,.71f,wood);
            if(i==10||!m)continue;
            V a=edge(u,9),c=edge(u+.1f,9),d=edge(u+.1f,24);
            V n=sculpt::unit(sculpt::cross(end-a,c-a));
            sculpt::Material mat{i%2?mint:pine};
            auto first=m->add(a,n,mat);m->add(end,n,mat);m->add(d,n,mat);m->add(c,n,mat);
            m->quad(first,first+1,first+2,first+3);
            stick(end,d,.75f,cream);
        }
    }
    // 37. A pair of hinged wings rests on the crown. zy freezes, then ducks.
    void butterfly(){
        float perch=hold(.102f,.392f,.621f,.91f),lift=1-perch;
        float flap=(.19f+.73f*lift)*std::sin(72*t);
        float duck=hit(.696f,.784f,.884f);
        float x=39*(1-step(t,.1f,.4f))-44*step(t,.62f,.95f);
        look(x/48,.96f);b.eyeWide+=.36f*perch;
        press(duck);blink(hit(.682f,.763f,.88f));
        V c{x,-48-17*lift-6*std::sin(t*28)*lift,12*lift};pivot=c;
        stick(c+V{0,-5,0},c+V{0,3,0},1.12f,plum);
        for(int i:{-1,1}){
            float a=i*(.41f+flap);
            oval(c+rotateY({i*6.f,-3,0},a),{7,5,1.6f},sky,{0,a,-.43f*i});
            oval(c+rotateY({i*4.8f,1.8f,0},a),{4.6f,3,1.5f},lilac,{0,a,.27f*i});
        }
    }
    // 38. Tilt a brass telescope up around the fork as the tube extends.
    void telescope(){
        float gaze=hold(.125f,.36f,.68f,.864f);
        float aim=.41f*gaze+.16f*hit(.377f,.477f,.624f)-.17f*hit(.62f,.717f,.813f);
        move(6*gaze,0);fold(.6f*gaze);lean(.55f*gaze);
        look(.81f,.26f*gaze);b.yaw+=.42f*gaze*w;
        b.eyeWide+=.37f*hit(.341f,.485f,.64f);
        blink(hit(.661f,.733f,.828f),1);
        V c{36,-30,12};pivot={33,-4,12};
        for(int i:{-1,1})stick({36+9.f*i,-.7f,12+7.f*i},c,1.48f,wood);
        stick({36,-1,2},c,1.38f,wood);
        V axis{std::cos(aim),-std::sin(aim),0};
        V lensEnd=c+axis*(14+12*gaze);
        stick(c-axis*13,c+axis*10,4.7f,lake,16);
        stick(c+axis*8,lensEnd,3.7f,gold,16);
        stick(lensEnd-axis*3,lensEnd,5.9f,plum,16);
        stick(lensEnd,lensEnd+axis*.72f,4.7f,sky,16);
        stick(c-axis*17,c-axis*10,5.2f,plum,14);
        bead(c+V{0,1,4.4f},2.67f,gold);
    }
    // 39. Three cushions flatten in succession, then rise on the release.
    // Shift the highest one latest, amplifying the soft stack's inertia.
    void stack(){
        float right=hit(.075f,.22f,.486f),left=hit(.318f,.537f,.7f);
        float wobble=right-left+.52f*tail(.689f,36,8);
        float crouch=hit(.64f,.717f,.806f);
        move(8*wobble,0);lean(-.78f*wobble);
        press(.93f*crouch-.52f*tail(.754f,47,12));
        look(-.82f*wobble,.79f);
        b.tapLeft+=.74f*w*wobble;b.tapRight-=.74f*w*wobble;
        blink(hit(.698f,.758f,.809f));
        V top{4*wobble,-43.f-45*b.stretch,0};
        pivot=top;
        constexpr RGB fabric[]={pine,lilac,gold};
        for(int i=0;i<3;++i){
            float delay=.021f*i;
            float bank=hit(.075f+delay,.22f+delay,.486f+delay)
                      -hit(.318f+delay,.537f+delay,.7f+delay)+.64f*tail(.689f+delay,36,8);
            float squash=hit(.64f+delay,.725f+delay,.81f+delay);
            float rx=21-i*2+1.7f*squash,ry=6.5f-2*squash;
            V c=top+V{-4*bank,-ry,0};
            oval(c,{rx,ry,rx*.69f},fabric[i],{0,0,.17f*bank},sculpt::Plush);
            thread(24,.64f,cream,[&](float a){
                return c+rotateZ({rx*std::cos(a*tau),0,.69f*rx*std::sin(a*tau)},.17f*bank);
            });
            top=c+V{0,-ry+1.95f,0};
        }
    }
};
} // namespace prune::world::zy_room

namespace prune::world {
inline void zySolo(Play& v){
    if(v.actor!=1||v.id<20||v.id>=40||v.w<=0)return;
    zy_room::Solo play(v);
    switch(v.id){
        case 20:play.concertina();break;
        case 21:play.rope();break;
        case 22:play.duck();break;
        case 23:play.daisy();break;
        case 24:play.nautilus();break;
        case 25:play.bubble();break;
        case 26:play.castle();break;
        case 27:play.dew();break;
        case 28:play.springBee();break;
        case 29:play.yarn();break;
        case 30:play.rail();break;
        case 31:play.seeds();break;
        case 32:play.globe();break;
        case 33:play.board();break;
        case 34:play.marimba();break;
        case 35:play.lantern();break;
        case 36:play.fan();break;
        case 37:play.butterfly();break;
        case 38:play.telescope();break;
        case 39:play.stack();break;
    }
    play.finish();
}
}
