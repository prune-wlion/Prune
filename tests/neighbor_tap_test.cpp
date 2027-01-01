#include "neighbor_tap.h"
#include <cassert>
#include <cstdio>
#include <cmath>
using namespace prune;
using reaction::NeighborTap;
int main(){
    unsigned samples=0,visits=0;
    float peak=0,high=0,low=0,wide=0,largestStep=0;
    for(int rate:{24,30,60,90,120,144,240})for(int phase=0;phase<24;++phase)
    for(int side:{-1,1})for(int carry:{0,1})for(float hp:{32.f,48.f,96.f,220.f})
    for(float hz:{32.f,39.f,96.f,220.f})for(float sy:{-.88f,-.2f,.3f,.96f}){
        NeighborTap gesture;
        const float dt=1.f/rate,dx=side*(.597f*hp+.666f*hz),dy=-sy*hp*.5f-.147f*hz;
        bool last=false;
        int seen=0;
        OrbPoint prev;
        for(int i=0;i<=rate*2;++i){
            const float t=i*dt;
            gesture.tick(dt,true,true,true,carry,dx,dy,hp,hz);
            if(gesture.visible()&&!last)++seen;
            const float start=phase*.2617994f+t*.81f;
            OrbPoint ball=Orbit::at(start),other;
            Pose p,z;
            p.stretch=carry?-.01f:.055f;
            gesture.shape(false,p,ball);
            gesture.shape(true,z,other);
            const float px=ball.x+.52f*p.sway+p.bend;
            const float py=ball.y+2*p.lift+1.25f*p.stretch;
            if(i)largestStep=std::max(largestStep,std::hypot(prev.x-px,prev.y-py)*rate);
            prev={px,py,ball.z};
            peak=std::max(peak,side>0?z.tapLeft:z.tapRight);
            assert(std::isfinite(px+py+ball.z));
            assert(std::abs(side>0?z.tapRight:z.tapLeft)<.001f);
            if(gesture.met() && gesture.age<.68f) {
                assert(std::abs(std::abs(px)-gesture.tx)<.02f);
                assert(std::abs(py-gesture.ty)<.12f);
                assert(ball.z>.73f);
            }
            float radius=orbRadius*(1+p.orbPulse);
            high=std::max(high,py+radius);
            low=std::min(low,py-radius);
            wide=std::max(wide,std::abs(px)+radius);
            last=gesture.visible();++samples;
        }
        assert(seen==1&&!gesture.visible()&&gesture.offered);
        for(int i=0;i<rate*2;++i)gesture.tick(dt,true,true,true,carry,dx,dy,hp,hz);
        assert(!gesture.visible());
        gesture.tick(dt,true,false,false,carry,dx,dy,hp,hz);
        assert(!gesture.offered);
        ++visits;
    }
    printf("%u frames, %u approaches. Top %.4f bottom %.4f width %.4f; peak speed %.3f\n",samples,visits,high,low,wide,largestStep);
    fflush(stdout);
    assert(peak>.82f&&high<1.9f&&low>-1.5f&&wide<1.62f);
    for(int hz:{24,60,144})for(int stop=0;stop<hz*2;stop+=2){
        NeighborTap g;
        for(int i=0;i<stop;++i)g.tick(1.f/hz,true,true,true,false,117,0,100,80);
        // Passing through on the way elsewhere must never arm a greeting.
        for(int i=0;i<hz;++i)g.tick(1.f/hz,true,true,false,false,-117,0,100,80);
        assert(!g.visible());
        for(int i=0;i<hz;++i)g.tick(1.f/hz,false,true,true,false,117,0,100,80);
        assert(!g.visible());
    }
    puts("PASS near fold, single tap, release, reversal and unavailable host");
}
