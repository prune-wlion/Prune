#pragma once
#include "motion.h"
#include "orbit.h"
#include "sculpt.h"
#include "renderer.h"

namespace prune::sketch {
// A play is authored in a local stage with the soloist's feet at (0,0).
// In a duet Prune stands there, zy at (gap,0). No actor moves its support.
struct Stage {
    int id=0;
    float u=0,gap=160,zh=82;
    Pose p{},z{};
    sculpt::Mesh m;
    sculpt::V target{};
    float reach=0;
    int prev=-1,facing=1;
    float stamp=-1;
    sculpt::V palm{};
    void touch(float x,float y,float depth,float weight=1){
        target={x,y,depth};reach=std::clamp(weight,0.f,1.f);
    }
    void reset(int index,float phase,float separation=160,float zheight=82){
        id=index;u=phase;gap=separation;zh=zheight;
        p={};z={};target={};reach=0;m.clear();
    }
    static void mirror(Pose& a){
        a.yaw=-a.yaw;a.roll=-a.roll;a.sway=-a.sway;a.bend=-a.bend;
        a.rub=-a.rub;a.gazeX=-a.gazeX;a.dentX=-a.dentX;
        std::swap(a.tapLeft,a.tapRight);
    }
    // Call once, before the same pose is used for skin and prop z-buffer.
    void finish(int side,OrbPoint& ball){
        using namespace sculpt;
        const float blend=gate(u,0,.085f,.912f,1);
        auto fade=[&](Pose& a){
            if(side<0)mirror(a);
            const Pose rest{};
            for(auto key:{&Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::stretch,&Pose::lift,&Pose::sway,
                     &Pose::dent,&Pose::dentX,&Pose::dentY,&Pose::bend,&Pose::eyeOpen,&Pose::eyeWide,
                     &Pose::gazeX,&Pose::gazeY,&Pose::curl,&Pose::tuck,&Pose::mouth,&Pose::irritation,
                     &Pose::rub,&Pose::dab,&Pose::lag,&Pose::wallTurn,&Pose::tapLeft,&Pose::tapRight,
                     &Pose::orbPulse})a.*key=rest.*key+blend*(a.*key-rest.*key);
        };
        fade(p);fade(z);
        float k=reach*blend;
        if(k>0||prev==id){
            V start{ball.x,ball.y,ball.z};
            // Invert the orbital vertex shader's carrier offset so that
            // squash, a cheek dent or a jump cannot drag the grip away.
            V carrier{.52f*p.sway+p.bend,2*p.lift+1.25f*p.stretch,0};
            V b=start+carrier;
            V end{std::clamp(side*target.x,-68.f,68.f)/50, -1-std::clamp(target.y,-130.f,-12.f)/50,target.z/50};
            V q=b*(1-k)+end*k;
            V center{2*p.sway,2*p.lift+p.stretch,0};
            V d=q-center;
            // Arc over the crown when the hand must change hemispheres.
            float cut=std::clamp(1.2f-length(d),0.f,1.f);
            d.y+=cut*4*k*(1-k);
            if(length(d)<1.14f)d=unit(d)*1.14f;
            q=k>0?d+center:b;
            // A catch can begin on the opposite side of the body. Take
            // the arc around it instead of crossing a diameter in a frame.
            const float delta=u-stamp;
            if(id==prev&&side==facing&&delta>=0&&delta<.06f){
                const float travel=delta*(48.f+22.f*step(u,.88f,.98f));
                V stepTo=q-palm;
                if(length(stepTo)>travel){
                    q=palm+unit(stepTo)*travel;
                    if(length(q-center)<1.12f)q=center+unit(q-center)*1.12f;
                }
            }
            q.x=std::clamp(q.x,-1.36f,1.36f);
            q.y=std::clamp(q.y,-.76f,1.6f);
            palm=q;
            q=q-carrier;
            ball={q.x,q.y,q.z};
        }
        if(!k&&prev!=id)palm={ball.x,ball.y,ball.z};
        stamp=u;prev=id;facing=side;
        const float alpha=gate(u,0,.065f,.935f,1);
        if(alpha<1)for(auto& v:m.vertices)v.mat.alpha*=alpha;
    }
};
} // namespace prune::sketch
