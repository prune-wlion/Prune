#pragma once
#include "world_types.h"
#include <cmath>
#include <ctime>
namespace prune::world {
struct Clock {
    static Phase phase(int h){return h>=5&&h<9?Dawn:h>=9&&h<17?Day:h>=17&&h<21?Dusk:Midnight;}
    void set(State& s,std::tm t){
        s.hour=t.tm_hour;s.minute=t.tm_min;s.phase=phase(s.hour);
        // Days from a fixed March epoch. A DST change never counts as an anniversary.
        int year=t.tm_year+1900-(t.tm_mon<2);
        int m=(t.tm_mon+10)%12;
        auto day=365*year+year/4-year/100+year/400+(153*m+2)/5+t.tm_mday;
        if(!s.firstDay)s.firstDay=day;
        if(s.lastDay<day&&day>s.firstDay){
            int n=int(day-s.firstDay);
            if(n==1||n==7||n==30||n%100==0||n%365==0)
                s.emit(Milestone,3,L"相伴 "+std::to_wstring(n)+L" 天",L"小屋的日历又翻过了一页。");
        }
        if(day>s.lastDay){
            // If the room stayed shut during one or several milestones, save
            // a single opportunity. Do not queue a backlog of old ceremonies.
            const int before=int(std::max<std::int64_t>(0,s.lastDay-s.firstDay));
            const int now=int(day-s.firstDay);
            if(!s.souvenirDue)s.keepsakes.party=0;
            if((before<1&&now>=1)||(before<7&&now>=7)||(before<30&&now>=30)||
               before/100<now/100||before/365<now/365)s.souvenirDue=true;
            s.keepsakes.ceremony[0]=s.keepsakes.ceremony[1]=0;
        }
        s.lastDay=std::max<std::int64_t>(s.lastDay,day);
    }
    void read(State& s){auto now=std::time(nullptr);std::tm t{};localtime_s(&t,&now);set(s,t);}
};
inline float smooth(float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
inline constexpr float gripWidth=12;
struct Drawer {
    int level=0; // 0 docked, 2 room (persist original numbers)
    float width=gripWidth,velocity=0,initial=gripWidth,dragX=0;
    bool held=false,dragged=false;
    double cool=0;
    float goal(const Settings& o)const{return level==2?float(o.width):gripWidth;}
    void set(int value,double now,bool user=true){
        level=value==2?2:0;
        if(user)cool=now+85;
    }
    void begin(float x){held=true;dragged=false;dragX=x;initial=width;velocity=0;}
    void drag(float x,const Settings& o){
        if(!held)return;
        if(std::abs(x-dragX)>3)dragged=true;
        if(dragged)width=std::clamp(initial+dragX-x,gripWidth,float(o.width));
    }
    void release(double now,const Settings& o){
        if(!held)return;
        held=false;
        // A tap may close an open room. Only an inward pull on the
        // extended ring can open a stowed room.
        int result=0;
        if(dragged)result=initial<=gripWidth+1?(width-initial>=20?2:0):
            initial>=o.width-1?(initial-width>=20?0:2):(width>(gripWidth+o.width)*.5f?2:0);
        set(result,now);
    }
    bool tick(float dt,const State& s){
        if(held)return false;
        // Exact solution of a critically damped spring for irregular frame times.
        float target=goal(s.prefs),v=velocity,x=width-target;
        if(!x&&!v)return false;
        float k=v+20*x,d=std::exp(-20*dt);
        width=target+(x+k*dt)*d;velocity=(v-20*k*dt)*d;
        if(std::abs(width-target)<.12f&&std::abs(velocity)<3){width=target;velocity=0;}
        return true;
    }
    bool moving(const State& s)const{return held||width!=goal(s.prefs)||velocity!=0;}
};
struct Bounds {
    int x=0,y=0,w=0,h=0;
    float scale=1;
    // Partial opening reveals a clipped slice. The room stays the same physical size.
    void fit(int l,int t,int r,int b,int dpi,const State& s,float visualWidth=0){
        float k=dpi/96.f;
        scale=std::min({(r-l-8.f)/W,(b-t-8.f)/H,(visualWidth>0?visualWidth:s.prefs.width)*k/W});
        scale=std::max(.25f,scale);w=int(std::round(W*scale));h=int(std::round(H*scale));
        auto& p=s.prefs;
        x=p.docking<0?l:p.docking>0?r-w:l+(r-l-w)*p.floatX/100;
        y=t+(b-t-h)*(p.docking?p.doorY:p.floatY)/100;
    }
    Point toScreen(Point p)const{return {x+p.x*scale,y+p.y*scale};}
};
}
