#pragma once
#include "motion.h"
#include "orbit.h"
#include <cmath>
#include <algorithm>

namespace prune::flourish {
// Each strip has its own timing. The last third includes the reaction, not a hold on frame one.
inline constexpr const char* names[]={
    "绿点量身高","慢悠悠拨钟","捂住一只眼","小陀螺急刹","果核点头礼","藏到身后","托住下巴","给自己揉肩","接住瞌睡","指挥三拍",
    "裙边波浪","左右数触手","装成一枚饼","吸气憋笑","触地听声","偷偷伸个懒腰","打喷嚏","把自己拧干","犹豫的招手","缩成小山",
    "点名答到","一高一低","藏球猜边","慢镜子快镜子","传一个哈欠","假装不认识","预备没出发","追着绿点转","敲暗号","靠近说晚安"
};
inline constexpr float timings[]={3.6f,4.2f,3.2f,3.8f,3.3f,4,3.8f,4.5f,4.1f,3.9f,
    3.3f,4.6f,3.7f,3.4f,4,4.2f,3.1f,3.7f,4.3f,3.8f,
    4.2f,4,4.8f,4.4f,5,4.6f,3.7f,4.7f,4.2f,4.8f};
inline float ease(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
struct Beats {
    float t;
    float ramp(float a,float b)const{return ease((t-a)/(b-a));}
    float hold(float a,float b,float c,float d)const{return ramp(a,b)*(1-ramp(c,d));}
    float operator()(float a,float b,float c)const{return hold(a,b,b,c);}
};
inline Pose desktop(int id,bool zy,float t,int sign,int dir){
    Pose p;
    float u=t/timings[id],s=id>=20?float(dir):float(sign);
    Beats b{u};
    const float ready=b(.015f,.15f,.25f),a=b(.14f,.3f,.48f),c=b(.38f,.53f,.67f),
        d=b(.56f,.7f,.9f),finish=b(.74f,.86f,.985f),stay=b.hold(.08f,.26f,.69f,.91f);
    float smile=0,down=0,tip=0;
    p.gazeX=.38f*s*b.hold(.02f,.11f,.68f,.85f);
    switch(id){
    case 0:p.orbAngle=s*1.8f*stay;p.orbRadius=.24f*a-.12f*d;p.gazeY=.9f*stay;
        p.stretch=.14f*c-.06f*ready;p.pitch=.17f*a;smile=finish;break;
    case 1:tip=a-c+d;p.orbAngle=2.1f*tip;p.gazeX=tip;p.roll=-.18f*tip;p.orbPulse=.7f*d;break;
    case 2:p.orbRadius=-.32f*stay;p.orbAngle=-1.3f*s*stay;p.yaw=-.55f*s*a;
        p.roll=.21f*s*c;down=a+.75f*d;p.gazeY=-.5f*c;break;
    case 3:p.yaw=s*(1.1f*a-.48f*c+.19f*d);p.orbAngle=s*(6.283185f*b.ramp(.17f,.57f)+.57f*c-.18f*d);
        p.stretch=.07f*a-.1f*c;p.gazeX=-s*d;smile=finish;break;
    case 4:p.pitch=.13f*ready-.35f*a-.19f*d;p.stretch=-.12f*a-.05f*d;
        p.orbRadius=.21f*a;down=a+d;break;
    case 5:p.yaw=s*(.82f*a-.48f*d);p.orbAngle=-2.42f*s*stay;p.gazeX=-s*c;
        p.eyeWide+=.33f*c;p.bend=.14f*s*d;smile=finish;break;
    case 6:p.orbRadius=-.24f*stay;p.orbAngle=2.2f*stay;p.pitch=-.23f*stay;
        p.roll=s*.22f*c;p.gazeY=.7f*c;down=.62f*stay;break;
    case 7:tip=std::sin(24*u)*stay;p.orbAngle=1.55f*s*stay+.25f*tip;
        p.orbPulse=.48f*std::abs(tip);p.roll=s*.13f*stay;p.stretch=.046f*tip;smile=stay;break;
    case 8:p.pitch=-.35f*stay+.38f*d;p.orbAngle=1.53f*c;p.stretch=-.11f*c+.14f*d;
        p.eyeWide+=.42f*d;down=stay*(1-d);break;
    case 9:tip=a-.58f*c+1.15f*d;p.orbAngle=s*2.3f*tip;p.pitch=.16f*tip;
        p.roll=.14f*s*tip;p.stretch=-.08f*d;smile=finish;break;
    case 10:p.tapLeft=a-.65f*c+.6f*d;p.tapRight=c-.52f*d;
        p.bend=.14f*(c-a);p.lag=.165f*(a-d);smile=d;break;
    case 11:p.tapLeft=a+.7f*b(.31f,.4f,.48f);p.tapRight=d+.62f*finish;
        p.gazeX=-a-c+d+finish;p.pitch=-.19f*stay;p.roll=.15f*(a-d);break;
    case 12:p.stretch=-.21f*stay+.09f*finish;p.tuck=.42f*stay;p.tapLeft=p.tapRight=-.65f*stay;
        p.eyeWide+=.27f*finish;down=stay;break;
    case 13:p.stretch=.135f*a-.075f*c;p.mouth=.76f*a;
        p.bend=.07f*std::sin(45*u)*d;p.tapLeft=.73f*c;smile=c+d;break;
    case 14:p.bend=.25f*s*stay;p.roll=-.26f*s*stay;p.stretch=-.12f*stay;
        p.pitch=-.14f*a;p.tapRight=.82f*c;p.gazeX=-s*d;down=.52f*c;break;
    case 15:p.tapLeft=b.hold(.03f,.22f,.45f,.62f);p.tapRight=b.hold(.25f,.44f,.65f,.81f);
        p.stretch=.14f*stay-.075f*d;p.roll=.13f*(a-d);down=stay;break;
    case 16:p.stretch=.13f*a-.205f*c+.085f*d;p.pitch=.22f*a-.29f*c;p.mouth=a;
        p.tapLeft=.78f*d;p.tapRight=.73f*b(.59f,.75f,.91f);down=c;p.eyeWide+=.3f*finish;break;
    case 17:tip=std::sin(20*u)*stay;p.yaw=.71f*tip;p.stretch=-.084f*stay;
        p.tapLeft=.52f*tip;p.tapRight=-p.tapLeft;p.lag=-.21f*tip;down=.68f*d;break;
    case 18:p.tuck=.62f*a;p.tapRight=.31f*c+.94f*d;p.bend=.15f*s*d;
        p.yaw=.46f*s*c;p.gazeX=-s*a+s*d;smile=finish;break;
    case 19:p.tuck=.7f*stay;p.stretch=.15f*stay-.1f*finish;p.pitch=.13f*a;
        p.gazeY=-.95f*c;p.tapLeft=-.58f*c;p.tapRight=.63f*d;break;
    case 20:if(!zy){p.orbAngle=s*(a+.65f*c);p.pitch=-.19f*a;smile=d;}
        else{p.tapLeft=d;p.stretch=.15f*d-.065f*c;p.eyeWide+=.21f*c;p.pitch=-.17f*finish;}break;
    case 21:tip=(a-c+d)*(zy?-1.f:1.f);p.stretch=.139f*tip;p.pitch=-.16f*tip;
        p.tapLeft=.68f*c;p.orbRadius=.21f*tip;smile=finish;break;
    case 22:if(!zy){p.yaw=-.65f*s*a;p.orbAngle=2.63f*s*b.hold(.12f,.31f,.59f,.72f);p.orbPulse=.75f*d;}
        else{p.gazeX=s*(stay-1.6f*c);p.tapLeft=.65f*c;p.tapRight=.89f*d;p.eyeWide+=.33f*d;}break;
    case 23:tip=std::sin(11*(u-(zy?.075f:0))*(1+u))*stay;p.roll=.18f*s*tip;
        p.yaw=.29f*s*tip;p.bend=.08f*s*tip;p.orbAngle=tip;smile=finish;break;
    case 24:tip=zy?a:d;p.mouth=zy?tip:0;p.pitch=.27f*tip;p.stretch=.105f*tip-.08f*(zy?c:finish);
        p.orbRadius=-.21f*d;down=tip+.44f*finish;break;
    case 25:tip=zy?a+.7f*d:c;p.yaw=s*(1.18f*tip-.59f*stay);p.roll=.12f*s*tip;
        p.gazeX=s*(tip-.55f*ready);smile=finish;break;
    case 26:p.stretch=-.15f*a+.08f*(zy?c:d);p.bend=.16f*s*a;p.yaw=-.49f*s*c;
        p.tapRight=.82f*c;p.orbAngle=1.7f*s*d;p.eyeWide+=.23f*c;smile=finish;break;
    case 27:tip=std::sin(14*u)*stay;p.orbAngle=2.05f*tip;p.gazeY=tip;
        p.roll=s*(zy?.23f:-.1f)*tip;p.pitch=.19f*tip;p.tapLeft=.78f*d;break;
    case 28:if(zy){p.tapLeft=a+d;p.tapRight=c;p.stretch=-.066f*(a+c+d);}
        else{p.orbPulse=c+finish;p.orbAngle=-.9f*c+1.45f*finish;p.pitch=-.15f*(c+finish);}break;
    case 29:p.bend=s*(zy?.1f:.07f)*stay;p.yaw=.56f*s*stay;p.roll=-.13f*s*(zy?c:a);
        p.orbRadius=-.24f*stay;p.tuck=.37f*d;down=zy?d:c;smile=finish;break;
    }
    p.eyeOpen=1-.94f*std::min(1.f,down+smile);p.curl=std::clamp(down-smile,-1.f,1.f);
    p.tuck=zy?.09f*p.tuck:0.f; // Keep the skirt spread on the floor.
    p.eyeOpen=std::max(.172f,p.eyeOpen);
    p.orbPulse*=.17f;
    return p;
}

// Steer the hand around the fruit to a precise action point. Blend with
// a still-moving orbit on release and preserve a minimum surface radius.
inline void aimHand(OrbPoint& ball,int id,float seconds,float length,float toward,float x,float y){
    const float u=seconds/length;
    Beats b{u};
    float beat=b(.18f,.32f,.5f),answer=b(.45f,.59f,.74f),last=b(.64f,.73f,.88f);
    float weight=b.hold(.018f,.26f,.694f,.982f);
    OrbPoint target;
    switch(id){
    case 90:target={.55f-.54f*answer,1.03f+.17f*answer,.42f};break;
    case 92:target={.28f-.12f*beat,.18f+.24f*last,1.14f};break;
    case 94:target={.88f,.18f-.51f*beat-.34f*last,.84f};break;
    case 96:target={.12f+.18f*answer,-.6f+.1f*last,1.04f};break;
    case 97:target={-.87f,.38f+.21f*std::sin(24*u),.77f};break;
    case 98:target={.44f,-.61f+.53f*last,.95f};break;
    case 99:target={.83f*std::sin(12*u),.36f-.58f*(beat+last),1.04f};break;
    case 110:target={toward*(1.09f+.12f*beat),.62f-.54f*beat,.53f};break;
    case 117:target={toward*.93f,.75f*std::sin(14*u),.85f};break;
    case 118:target={toward*.98f,.22f-.61f*(answer+last),.74f};break;
    case 120:target={.9f*x,.58f+.53f*y,1.01f};break;
    case 127:target={.92f*std::sin(21*u),-.49f,1.01f};break;
    case 140:case 145:target={.92f*x,.87f*y+.2f,.93f};weight*=1-.42f*last;break;
    default:return;
    }
    // Divert around the crown when returning from the far side. Avoid an
    // antipodal lerp even as the regular hand orbit passes behind the back.
    float arch=std::max(0.f,-ball.z)*weight*(1-weight)*3.6f;
    ball.x+=(target.x-ball.x)*weight;
    ball.y+=(target.y-ball.y)*weight+arch;
    ball.z+=(target.z-ball.z)*weight;
    float r=std::sqrt(ball.x*ball.x+ball.y*ball.y+ball.z*ball.z);
    float pad=1+weight*(1-weight)*4*std::max(0.f,1.16f/std::max(.28f,r)-1);
    ball.x*=pad;ball.y*=pad;ball.z*=pad;
}

// Two additional replies to each pointer gesture. Aim is already filtered in the input layer.
inline Pose reply(int id,bool zy,float t,int direction,int toward,float x,float y){
    Pose p; Beats b{t/2.65f};
    float hold=b.hold(.03f,.19f,.68f,.94f),a=b(.07f,.29f,.47f),m=b(.31f,.5f,.69f),
        c=b(.51f,.72f,.94f),tail=b(.76f,.85f,.985f),s=float(direction),d=float(toward);
    float wave=std::sin(21*b.t)*hold,soft=0;
    p.gazeX=x*hold;p.gazeY=y*hold;p.yaw=.3f*p.gazeX;p.pitch=.14f*p.gazeY;
    switch(id){
    case 0:p.orbRadius=.21f*a;p.orbAngle=1.65f*x*hold;p.stretch=.11f*m-.065f*c;break;
    case 1:p.roll=-.24f*x*a;p.yaw+=.64f*x*m;p.orbAngle=-2*x*c;soft=tail;break;
    case 2:p.pitch-=.24f*a;p.roll=.14f*wave;p.orbRadius=-.22f*m;soft=c;break;
    case 3:p.roll=-.22f*s*a;p.stretch=-.14f*a+.09f*m;p.orbAngle=s*(2*m-.7f*c);break;
    case 4:p.stretch=-.095f*(a+c);p.pitch=.19f*m;p.orbPulse=a+c;p.orbAngle=1.35f*m;break;
    case 5:p.stretch=-.13f*a;p.bend=.12f*x*m;p.gazeY=.88f*c;p.orbRadius=-.31f*c;soft=m;break;
    case 6:p.yaw-=.63f*x*hold;p.roll=.22f*x*c;p.gazeX=-x*m;p.orbPulse=c;break;
    case 7:p.orbAngle=1.43f*wave;p.gazeX=wave;p.pitch=-.24f*c;p.stretch=.084f*a;break;
    case 8:p.yaw+=.99f*s*m;p.pitch=.24f*tail;p.orbRadius=-.22f*a;soft=a;break;
    case 9:p.roll=s*(.17f*a-.29f*m+.13f*c);p.orbAngle=-1.85f*s*m;p.orbPulse=tail;soft=c;break;
    case 10:p.tapLeft=a;p.tapRight=m;p.stretch=.13f*c;p.gazeY=.92f*c;break;
    case 11:p.bend=-.15f*x*a;p.tuck=.64f*m;p.tapLeft=(1-x)*.48f*c;p.tapRight=(1+x)*.48f*c;break;
    case 12:p.tapLeft=wave*.8f;p.tapRight=-p.tapLeft;p.roll=.12f*wave;soft=c;break;
    case 13:p.stretch=-.16f*a+.11f*m;p.bend=.18f*s*m;p.gazeX=s*c;p.tapRight=.87f*tail;break;
    case 14:p.tapLeft=p.tapRight=-.67f*a+.88f*m;p.mouth=.7f*m;p.stretch=.09f*m;soft=c;break;
    case 15:p.bend=.11f*wave;p.tapLeft=.68f*c;p.tapRight=.73f*tail;p.pitch+=.13f*m;break;
    case 16:p.yaw+=.59f*x*a;p.tapRight=.76f*m;p.roll=-.17f*x*c;p.eyeWide+=.31f*tail;break;
    case 17:p.stretch=.09f*a-.15f*hold;p.tuck=.65f*c;p.gazeY=-.91f*m;soft=a;break;
    case 18:p.tapLeft=a;p.tapRight=c;p.yaw-=s*.9f*m;p.roll=.19f*s*a;p.lag=.18f*c;break;
    case 19:p.mouth=a;p.pitch+=.19f*a-.25f*m;p.stretch=-.175f*m+.095f*c;soft=m;break;
    case 20:p.bend=d*.13f*(zy?a:c);p.orbAngle=1.44f*a;p.tapLeft=.91f*c;soft=m;break;
    case 21:p.roll=d*.21f*(zy?m:a);p.gazeX=d*c;p.tapRight=.86f*tail;p.orbPulse=m;break;
    case 22:p.stretch=(zy?-1:1)*.11f*wave;p.pitch+=.14f*wave;p.orbAngle=wave;soft=tail;break;
    case 23:p.yaw+=s*.65f*(zy?c:a);p.tapLeft=.71f*c;p.orbAngle=1.92f*s*m;p.gazeX=-s*tail;break;
    case 24:p.stretch=-.14f*(zy?a:m);p.orbPulse=c;p.tapRight=c;p.tapLeft=tail;soft=c;break;
    case 25:p.pitch+=.16f*(zy?m:c);p.orbRadius=.24f*a;p.tapLeft=.8f*m;p.gazeY=.92f*hold;break;
    case 26:p.yaw-=.6f*d*(zy?c:a);p.bend=.14f*d*m;p.tapRight=.94f*c;p.roll=.12f*d*tail;break;
    case 27:p.roll=d*.18f*wave;p.gazeX=d*m;p.tuck=.55f*c;p.orbAngle=-1.44f*a;soft=c;break;
    case 28:p.stretch=-.15f*(zy?m:a)+.09f*c;p.orbAngle=s*2*c;p.gazeY=.92f*tail;p.mouth=.66f*c;break;
    case 29:p.roll=d*.14f*(zy?c:m);p.tapLeft=a;p.tapRight=m;p.orbPulse=c;p.orbRadius=.17f*tail;soft=tail;break;
    }
    p.eyeOpen=1-.93f*soft;p.curl=-soft;
    p.tuck=zy?.09f*p.tuck:0.f; // Keep the skirt spread on the floor.
    p.eyeOpen=std::max(.172f,p.eyeOpen);
    p.orbPulse*=.17f;
    return p;
}
}
