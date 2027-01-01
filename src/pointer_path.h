#pragma once
#include <algorithm>
#include <cmath>

namespace prune {
// Coordinates expire with the current pass. Only geometry relative to a pet
// is sampled, never a system-wide history of pointer positions or buttons.
struct PointerPath {
    struct Mark {float x=0,y=0,h=1;bool ready=false;};
    float strength=0;
    struct Local {
        float previous=0,energy=0;
        bool sampled=false;
        int edge=0,brush=0,reversals=0;
        float edgeY=0,crossing=0,brushing=0,angle=0,arc=0,turning=0;
        bool ring=false;
        int trace(float x,float y,float dt,int pet) {
            if(sampled&&dt>0)energy=std::max(energy*std::exp(-dt*4.6f),
                std::min(1.f,std::abs(x-previous)/(.001f+13*dt)));
            sampled=true;previous=x;
            const float rad=std::hypot(x,y-.67f);
            const float a=std::atan2(.67f-y,x);
            if(rad>=.245f&&rad<=.92f) {
                if(ring) {
                    float delta=std::remainder(a-angle,6.2831853f);
                    if(std::abs(delta)>1.45f||turning>2.8f){arc=turning=0;}
                    else if(std::abs(delta)>.002f){
                        if(arc*delta<0&&std::abs(delta)>.12f)arc=turning=0;
                        arc+=delta;
                        if(std::abs(arc)>5.43f)return 15+2*pet+(arc<0);
                    }
                }
                angle=a;ring=true;turning+=dt;
            }else {ring=false;arc=turning=0;}
            if((brushing-=dt)<0)brush=reversals=0;
            if((crossing-=dt)<0||std::abs(y-edgeY)>.22f)edge=0;
            // A rub stays within the face. A fly-by must go right across it.
            if(std::abs(x)<.50f && y>-.16f&&y<.69f) {
                int next=x<-.13f?-1:x>.13f?1:0;
                if(next&&next!=brush) {
                    if(brush&&++reversals>=3)return pet*5+4;
                    brush=next;brushing=.63f;
                }
            }else if(std::abs(x)>.60f)brush=reversals=0;
            if(y>-.22f&&y<.61f&&std::abs(x)>.58f&&std::abs(x)<1.7f){
                int next=x>0?1:-1;
                // A straight pass at eye height can subtend more than
                // 90 degrees around the centre of a head circle. Test its
                // vertical excursion instead of rejecting it by arc alone.
                if(next==-edge)return pet*5+3;
                edge=next;edgeY=y;crossing=.32f;
            }
            return -1;
        }
    } local[2];
    int region=-1,visit=0,visits=0,wide=0;
    float dwell=0,route=0,above=0,cross=0;
    float dwellX=0,dwellY=0,still=0,dropX=0;
    float lastX=0,lastY=0,restX=0,restY=0;
    bool initialized=false,armed=false;
    int direction=1;
    int scan(float dt,float x,float y,Mark plum,Mark bean,bool pair) {
        if(dt>.24f||(!plum.ready&&!bean.ready)){*this={};return -1;}
        const float h=plum.ready&&bean.ready?std::min(plum.h,bean.h):(plum.ready?plum.h:bean.h);
        if(!initialized) {
            initialized=true;lastX=x;lastY=y;restX=x;restY=y;
        }
        const float delta=std::hypot(x-lastX,y-lastY);
        if(delta>0)still=0;
        else if((still+=dt)>1.1f) {
            // A pet walking under a parked pointer is not a user gesture.
            *this={};initialized=true;lastX=restX=x;lastY=restY=y;
            return -1;
        }
        if(std::hypot(x-restX,y-restY)>.045f*h)armed=true;
        const float dx=x-lastX;
        lastX=x;lastY=y;
        if((route-=dt)<=0)visit=visits=0;
        if((cross-=dt)<=0)wide=0;
        above=std::max(above-dt,0.f);
        int candidate=-1;
        float nearest=10;
        int signal=-1;
        bool circling=false;
        for(int i=0;i<2;i++) {
            const auto& m=i?bean:plum;
            if(!m.ready){local[i]={};continue;}
            float u=(x-m.x)/m.h,v=(m.y-y)/m.h;
            int id=local[i].trace(u,v,dt,i);
            if(id>=0)strength=local[i].energy;
            if(id>=15||signal<0)signal=id;
            circling|=std::abs(local[i].arc)>1.35f;
            float dist=std::hypot(u,v);
            if(dist<nearest){
                int zone=std::abs(u)<.42f&&v>=.35f&&v<.91f?0:
                    std::abs(u)>=.32f&&std::abs(u)<1.03f&&v>-.23f&&v<.38f?1:
                    std::abs(u)<(i?.69f:.48f)&&v<=-.23f&&v>-.54f?2:-1;
                if(zone>=0){candidate=5*i+zone;nearest=dist;}
            }
        }
        if(pair&&plum.ready&&bean.ready) {
            const float dir=bean.x>plum.x?1.f:-1.f;
            float mid=.5f*(plum.x+bean.x+dir*(.44f*plum.h-.64f*bean.h));
            float top=std::min(plum.y-.5f*plum.h,bean.y-.5f*bean.h);
            float floor=std::max(plum.y+.5f*plum.h,bean.y+.5f*bean.h);
            float high=(top-y)/h,low=(floor-y)/h;
            float sep=std::abs(plum.x-bean.x);
            if(sep>.385f*plum.h+.57f*bean.h&&sep<2.65f*(plum.h+bean.h)){
                bool middle=std::abs(x-mid)<std::clamp(.15f*sep,.14f*h,.36f*h);
                if(above>0&&std::abs(x-dropX)>.18f*h)above=0;
                if(middle&&high>.25f&&high<1.3f){
                    candidate=11;
                    if(above<=0)dropX=x;
                    above=.42f;
                }else if(middle&&low>.12f&&low<.85f){
                    candidate=10;
                    if(above>0&&low<.67f&&signal<15)signal=12;
                }
                if(high>.46f&&high<1.46f) {
                    int edge=x<std::min(plum.x,bean.x)-.33f*h?-1:x>std::max(plum.x,bean.x)+.33f*h?1:0;
                    if(edge&&edge==-wide&&signal<15)signal=14;
                    if(edge){cross=.94f;wide=edge;}
                }
                const auto face=[&](const Mark& a){return std::abs(x-a.x)<a.h*.31f&&std::abs(y-a.y)<.28f*a.h;};
                int now=face(plum)?1:face(bean)?2:0;
                if(now&&now!=visit){
                    visit=now;route=.87f;
                    if(++visits==3&&signal<15)signal=13;
                }
            }
        }else {visit=visits=wide=0;above=0;}
        if(candidate!=region||std::hypot(x-dwellX,y-dwellY)>.11f*h) {
            dwell=0;region=candidate;dwellX=x;dwellY=y;
        }
        else dwell+=dt;
        if(!armed)return -1;
        if(signal<0&&candidate>=0&&dwell>.54f)signal=candidate;
        if(signal>=0) {
            const bool sweep=signal==3||signal==8||signal==14;
            if(circling&&signal<15&&delta>.02f*h&&!sweep&&signal!=12)return -1;
            const auto& m=signal>=5&&signal<10?bean:plum;
            direction=sweep?(dx>0?1:-1):(x>m.x?1:-1);
            return signal;
        }
        return -1;
    }
};

// Click codes use releases on the two pet windows only. Motion/drag, a
// missed beat or a completed trick clears the sequence. 0 = plum, 1 = zy.
struct TapCode {
    unsigned order=0,heads=0;
    int count=0;
    double last=0;
    int tap(double now,bool bean,bool head,bool both) {
        if(now-last>1.36||now<last)*this={};
        last=now;
        order=((order<<1)|unsigned(bean))&15;
        heads=((heads<<1)|unsigned(head))&7;
        count=std::min(4,count+1);
        int result=-1;
        if(count>=3&&heads==7&&((order&7)==0||(order&7)==7))result=19+int(bean);
        if(count==4&&both){
            constexpr unsigned patterns[]={6,9,3,12}; // PZZP, ZPPZ, PPZZ, ZZPP
            for(int i=0;i<4;++i)if(order==patterns[i])result=21+i;
        }
        if(result>=0)*this={};
        return result;
    }
};
}
