#include "pointer_path.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace prune;

namespace {
using Mark=PointerPath::Mark;
struct P {float x,y;};
struct Replay {
    int hz;
    Mark plum,bean;
    bool pair;
    PointerPath path{};
    int result=-1, direction=0;
    P point{};
    Replay(int fps,int h,int k,int side,bool both=true)
        :hz(fps),plum{-530.f,380.f-h*.5f,float(h),true},
         bean{-530.f+side*std::round(1.23f*(h+k)),380.f-k*.5f,float(k),both},pair(both){}
    static P at(Mark m,float u,float v){return {m.x+u*m.h,m.y-v*m.h};}
    void read(P pt){
        point=pt;
        if(result>=0)return;
        result=path.scan(1.f/hz,std::round(pt.x),std::round(pt.y),plum,bean,pair);
        direction=path.direction;
    }
    void move(P target,float duration) {
        const int frames=std::max(1,int(std::round(hz*duration)));
        const P start=point;
        for(int f=1;f<=frames;f++) {
            const float u=float(f)/frames;
            read({start.x+(target.x-start.x)*u,start.y+(target.y-start.y)*u});
        }
    }
    void park(float seconds){move(point,seconds);}
    void perform(int id,int dir){
        const Mark pet=(id>=5&&id<10)||(id==17||id==18)?bean:plum;
        auto near=[&](float x,float y){return at(pet,x,y);};
        if(id<10){
            switch(id%5){
            case 0:read(near(0,1.43f));move(near(0,.53f),.31f);park(.68f);break;
            case 1:read(near(1.43f*dir,0));move(near(.64f*dir,.09f),.27f);park(.68f);break;
            case 2:read(near(.36f,-.11f));move(near(0,-.36f),.28f);park(.68f);break;
            case 3:read(near(-1.1f*dir,.09f));move(near(1.1f*dir,.09f),.33f);break;
            case 4:
                read(near(-.30f*dir,.12f));
                for(int n=0;n<3;n++)move(near((n==1?-.30f:.30f)*dir,.12f),.27f);
                break;
            }
        }else if(id<15){
            float mid=.5f*(plum.x+bean.x+(bean.x>plum.x?1:-1)*(.44f*plum.h-.64f*bean.h));
            float high=380-std::max(plum.h,bean.h),h=std::min(plum.h,bean.h);
            const P gap={mid,380-.46f*h},summit={mid,high-.73f*h};
            switch(id){
            case 10:read({mid+.48f*h*dir,gap.y});move(gap,.22f);park(.70f);break;
            case 11:read({mid,high-1.5f*h});move(summit,.22f);park(.69f);break;
            case 12:read(summit);move(gap,.34f);break;
            case 13:
                read(near(0,0));move(at(bean,0,0),.49f);move(at(plum,0,0),.49f);break;
            case 14:{
                const float wide=std::abs(plum.x-bean.x)*.5f+.65f*h;
                const float center=(plum.x+bean.x)*.5f;
                read({center-dir*wide,summit.y});move({center+dir*wide,summit.y},.79f);break;
            }
            }
        }else{
            const int n=hz*3/2;
            for(int f=0;f<=n;f++){
                const float a=(dir==1?0.f:2.19f)+(id%2?-1:1)*6.28318531f*f/n;
                read(near(.49f*std::cos(a),.67f+.49f*std::sin(a)));
            }
        }
    }
};
int errors=0;
void check(const Replay& r,int expected) {
    if(r.result==expected)return;
    if(errors++<35)std::fprintf(stderr,"at %d Hz, %.0f/%.0f, zy on %s: expected %d, got %d (arc %.2f %.2f)\n",
          r.hz,r.plum.h,r.bean.h,r.plum.x<r.bean.x?"right":"left",expected,r.result,r.path.local[0].arc,r.path.local[1].arc);
}
}
int main(){
    int paths=0;
    for(int hz:{30,60})for(int side:{-1,1})for(int dir:{-1,1})
    for(auto size:{std::array<int,2>{32,32},{64,52},{144,96},{54,91}})for(int id=0;id<19;id++){
        Replay r(hz,size[0],size[1],side);
        r.perform(id,dir);
        check(r,id);
        if(r.result==id&&(id==3||id==8||id==14))assert(r.direction==dir);
        ++paths;
    }
    // Deliberate circular strokes, including smaller and wider rings.
    for(int hz:{30,60})for(int side:{-1,1})for(int id=15;id<=18;id++)
    for(int h:{32,95})for(float r:{.31f,.71f,.82f})for(float seconds:{.78f,2.35f}){
        Replay run(hz,h,h,side);
        const auto m=id>=17?run.bean:run.plum;
        int frames=int(seconds*hz);
        for(int f=0;f<=frames;f++){
            const float a=(id%2?-1:1)*6.28318531f*f/frames+.41f;
            run.read(Replay::at(m,r*std::cos(a),.67f+r*std::sin(a)));
        }
        check(run,id);++paths;
    }
    for(int hz:{30,60})for(int side:{-1,1})for(int h:{32,112}){
        // Approach, but do not dwell. A slow swipe must not count as a
        // hover simply because the per-frame movement was small.
        Replay slow(hz,h,h,side);
        slow.read(Replay::at(slow.plum,-.47f,.53f));
        slow.move(Replay::at(slow.plum,.47f,.53f),1.66f);
        check(slow,-1);
        // Half a circle, a single pass across the face and a non-horizontal
        // pass across the fly-by band must not trigger any tricks.
        Replay arc(hz,h,h,side);
        for(int i=0;i<=hz;i++){
            float a=3.14159265f*i/hz;
            arc.read(Replay::at(arc.plum,.52f*std::cos(a),.67f+.52f*std::sin(a)));
        }
        check(arc,-1);
        Replay rub(hz,h,h,side);
        rub.read(Replay::at(rub.bean,.31f,0));
        rub.move(Replay::at(rub.bean,-.30f,0),.17f);
        rub.move(Replay::at(rub.bean,.31f,0),.17f);
        check(rub,-1);
        Replay slant(hz,h,h,side);
        slant.read(Replay::at(slant.plum,-.77f,-.12f));
        slant.move(Replay::at(slant.plum,.77f,.55f),.24f);
        check(slant,-1);
        // Stationary on startup, stationary after completing an interaction
        // and a pet wandering up to an idle cursor.
        Replay still(hz,h,h,side);
        still.read(Replay::at(still.plum,0,.46f));still.park(31);check(still,-1);
        still.perform(8,1);check(still,8);
        still.result=-1;still.path={};still.park(12);check(still,-1);
        Replay idle(hz,h,h,side);
        idle.read(Replay::at(idle.plum,-side*3.f,0));
        idle.move(Replay::at(idle.plum,-side*2.f,0),.18f);
        idle.park(31);
        for(int i=0;i<hz*3;i++){
            idle.plum.x-=side*float(h)/(2*hz);
            idle.read(idle.point);
        }
        idle.park(4);check(idle,-1);
        // A missing partner, suspended frames and unavailable characters
        // break stale gestures and stop pair-specific triggers.
        Replay solo(hz,h,h,side,false);solo.perform(14,1);check(solo,-1);
        Replay reset(hz,h,h,side);
        reset.read(Replay::at(reset.plum,-.78f,.13f));
        assert(reset.path.scan(.30f,0,0,reset.plum,reset.bean,true)==-1);
        reset.read(Replay::at(reset.plum,.80f,.13f));check(reset,-1);
        assert(reset.path.scan(.03f,0,0,{}, {},false)==-1);
        assert(!reset.path.initialized&&!reset.path.armed);
        // Swap the lead on the three-visit exchange.
        Replay other(hz,h,h,side);other.read(Replay::at(other.bean,0,0));
        other.move(Replay::at(other.plum,0,0),.52f);
        other.move(Replay::at(other.bean,0,0),.57f);
        check(other,13);
        paths+=9;
    }
    // Two single-pet and four paired tap codes. Check every possible
    // four-pet pattern with non-head clicks so triples cannot mask it.
    for(bool little:{false,true}){
        TapCode taps;
        assert(taps.tap(7.2,little,true,true)==-1);
        assert(taps.tap(7.37,little,true,true)==-1);
        assert(taps.tap(7.59,little,true,true)==19+int(little));
        assert(taps.count==0&&taps.order==0&&taps.heads==0);
        assert(taps.tap(8.1,little,false,true)==-1);
        assert(taps.tap(8.3,little,true,true)==-1);
        assert(taps.tap(8.5,little,true,true)==-1);
        assert(taps.tap(10.2,little,true,true)==-1);
        assert(taps.tap(10.4,little,true,true)==-1);
        assert(taps.tap(9.1,little,true,true)==-1);
    }
    for(bool pair:{false,true})for(int code=0;code<16;code++){
        TapCode taps;
        for(int i=0;i<4;i++){
            int id=taps.tap(20+i*.31,((code>>(3-i))&1)!=0,false,pair);
            int expected=-1;
            if(pair&&i==3){
                if(code==6)expected=21;
                if(code==9)expected=22;
                if(code==3)expected=23;
                if(code==12)expected=24;
            }
            assert(id==expected);
        }
    }
    // Standing side by side is common at the end of a paired scene.
    for(int hz:{30,60})for(int h:{32,96})for(int side:{-1,1})for(int dir:{-1,1}){
        for(int id:{10,11,12,13,14,15,16,17,18}){
            Replay r(hz,h,h,side);
            r.bean.x=r.plum.x+side*std::round(1.21f*h);
            r.perform(id,dir);check(r,id);++paths;
        }
        // Hidden or unavailable partners contribute no scale to the active
        // pet's hover threshold. A one-pixel tremor should not restart it.
        Replay jitter(hz,h,h,side,false);jitter.bean={};
        jitter.read(Replay::at(jitter.plum,.33f,1.1f));
        jitter.move(Replay::at(jitter.plum,0,.48f),.23f);
        for(int i=0;i<hz;i++)jitter.read(Replay::at(jitter.plum,(i&1)?0:1.f/h,.48f));
        check(jitter,0);++paths;
    }
    if(errors){std::fprintf(stderr,"%d unexpected paths\n",errors);return 1;}
    std::printf("PASS %d continuous mouse paths at 30 and 60 Hz, 15 proximity gestures, 10 tricks, parked and interrupted paths.\n",paths);
}
