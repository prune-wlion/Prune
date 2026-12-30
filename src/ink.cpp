#include "secret.h"
#include <cmath>
#include <algorithm>
namespace prune {
using namespace sculpt;
namespace {
struct Beat {
    float t;
    float hit(float a,float b,float c)const{return bump(t,a,b,c);}
    float hold(float a,float b,float c,float d)const{return gate(t,a,b,c,d);}
    float aim()const{return hold(.82f,1.61f,2.62f,3.23f);}
    float wipe()const{return std::clamp((t-5.91f)/1.96f,0.f,1.f);}
    float floorHit()const{return hit(4.135f,4.31f,4.71f)+hit(4.755f,4.91f,5.34f);}
};
}
void inkPose(float t,bool little,int toward,Pose& p,bool wipe,bool orb){
    if(t<=0||t>=9.6f)return;
    const Beat b{t};
    float blast=b.hold(1.81f,2.03f,2.36f,2.89f);
    float startle=b.hit(2.22f,2.39f,2.83f);
    float angry=b.hold(2.62f,3.1f,5.54f,6.41f);
    float wipeTime=b.hold(5.36f,5.92f,7.84f,8.52f);
    // The first pass eases off before the same foot presses in again.
    float help=wipe?0:wipeTime;
    float sweep=b.hit(5.38f,6.02f,6.66f)+b.hit(6.67f,7.08f,7.85f);
    float recoil=orb?b.floorHit():b.hit(3.47f,4.23f,5.21f)*.63f;
    float order=orb?b.hit(3.85f,4.18f,4.56f)+b.hit(4.56f,4.8f,5.25f):b.hit(3.36f,3.87f,4.55f);
    float relief=b.hold(8.12f,8.56f,8.92f,9.36f);
    Pose q;
    if(little){
        float aim=b.aim(),inhale=b.hit(.55f,1.56f,1.99f);
        float guilty=b.hold(2.71f,3.27f,3.72f,4.21f);
        float rub=help*(.18f+.81f*sweep);
        q.rub=toward*rub;
        q.dab=help*(1-.23f*b.hit(6.47f,6.68f,6.99f));
        float watch=orb?b.hold(3.18f,3.92f,4.91f,5.6f):0;
        q.mouth=.98f*b.hold(1.56f,1.84f,2.30f,2.63f);
        q.yaw=toward*(.33f+.30f*aim-.27f*guilty-.10f*help);
        q.pitch=.095f*inhale+.016f*blast+.14f*watch-.105f*guilty;
        q.bend=toward*(-.047f*inhale-.049f*blast+.053f*help+.011f*rub);
        q.stretch=.095f*inhale-.087f*blast-.067f*guilty-.16f*recoil+.034f*rub;
        q.roll=toward*(.083f*blast+.10f*guilty-.048f*help+.101f*rub);
        q.lag=.32f*blast-.30f*recoil+.17f*rub;
        q.gazeY=.22f-.12f*aim+.74f*watch-.62f*guilty-.31f*help;
        q.gazeX=toward*(.61f+.15f*aim-1.34f*guilty+.12f*help);
        float shut=std::max({blast,recoil,relief});
        q.eyeOpen=1+.25f*guilty+.15f*watch-.78f*shut-.16f*help-.14f*rub;
        q.eyeWide=1+.11f*shut;
        q.curl=.93f*(blast+recoil)-.9f*relief;
    }else{
        float assess=b.hit(2.45f,2.84f,3.37f);
        float splat=b.hit(2.27f,2.51f,3.04f);
        float grimace=b.hold(5.61f,6.15f,7.54f,8.12f);
        q.yaw=toward*(.36f-.46f*splat+.124f*angry+(wipe?-.43f:.364f)*wipeTime+.079f*sweep*help);
        q.pitch=-.32f*assess+.095f*splat-.094f*angry-.086f*wipeTime-.102f*help;
        q.roll=toward*(.23f*splat-.103f*order+(wipe?.035f*wipeTime*std::sin(tau*3*b.wipe()):-(.11f-.04f*sweep)*help));
        q.sway=toward*(-.121f*splat+.062f*order+(.042f+.014f*sweep)*help);
        q.bend=toward*(-.05f*splat+.05f*order);
        q.stretch=.105f*startle-.12f*b.hit(2.44f,2.68f,3.16f)-.085f*order-.052f*grimace;
        q.gazeX=toward*(.62f-.68f*assess+.30f*angry-.59f*wipeTime);
        q.gazeY=-.19f-.69f*assess+.37f*order-.46f*wipeTime;
        q.eyeOpen=1+.4f*startle-.73f*b.hit(2.43f,2.57f,2.83f)-.62f*angry-.77f*grimace-.70f*relief;
        q.eyeWide=1+.21f*startle+.19f*angry+.12f*grimace;
        q.irritation=angry;
        q.curl=.83f*grimace-.93f*relief;
    }
    q.eyeOpen=std::clamp(q.eyeOpen,.18f,1.46f);
    float u=b.hold(0,.42f,9.13f,9.6f);
    for(auto field:{&Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::sway,&Pose::lift,&Pose::bend,
                    &Pose::stretch,&Pose::gazeX,&Pose::gazeY,&Pose::eyeOpen,&Pose::eyeWide,
                    &Pose::curl,&Pose::tuck,&Pose::lag,&Pose::mouth,&Pose::rub,&Pose::dab,&Pose::irritation})
        p.*field+=u*(q.*field-p.*field);
}
namespace {
using Model=sculpt::Mesh;
V blend(V a,V b,float t){return a+(b-a)*t;}
// Project a point attached to the plum's skin using the animated pose used
// in prune.hlsl. This also works when the two actors swap places.
struct Skin {
    Pose p;
    V surface(float x,float y,float thickness=0)const{
        float r=.859f*(1-.122f*y);
        float z=std::sqrt(std::max(.001f,r*r*(1-y*y)-x*x));
        V v=rotateZ(rotateX(rotateY({x,y,z},p.yaw),-p.pitch),p.roll);
        float u=(v.y+1)*.5f,s=1+p.stretch;
        float k=50/std::sqrt(s);
        return {97+k*v.x+100*(u*u*p.bend+p.sway),
                177-100*(u*s+p.lift),k*v.z+thickness};
    }
    V normal(float x,float y)const{
        V c=surface(x,y);
        return unit(cross(surface(x,y+.003f)-c,surface(x+.003f,y)-c));
    }
};
V clothUV(float u){
    return {.116f+.238f*std::sin(6*pi*u),-.032f-.588f*u,0};
}
V cloth(const Skin& skin,float u,float thick){
    auto uv=clothUV(u);
    return skin.surface(uv.x,uv.y,thick);
}
// Stage units use Prune's height as 100, model units use 2.
constexpr float greenRadius=50*orbRadius;
constexpr Material black{0x12111c,1,Ink};
void stain(Model& mesh,const Skin& skin,float x,float y,float radius,float seed,
           float scale,float wipe,bool ball){
    if(scale<=0||wipe>=1)return;
    // This raised deposit is skinned to the fruit. Clear only the triangles
    // swept by the tool, in fruit-local space, so turning never shifts a mark.
    float r=radius*scale;
    if(r<.009f)return;
    constexpr int n=64,layers=14;
    auto start=mesh.vertices.size(),first=mesh.indices.size();
    // A convex meniscus whose rim sinks into the peel. Calculate normals
    // from the wet surface itself so the highlight runs over each droplet.
    auto pos=[&](float u,float v,float amount){
        float h=(.85f+std::min(2.85f,19*r))*std::sqrt(std::max(0.f,1-amount*amount));
        V n=skin.normal(u,v);
        return mesh.add(skin.surface(u,v)+n*(h-.33f),{},black);
    };
    auto center=pos(x,y,0);
    for(int j=1;j<=layers;++j){
        float d=std::sin(.5f*pi*j/layers);
        for(int i=0;i<n;++i){
            float a=tau*i/n;
            float rr=r*d*(1+.16f*std::sin(3*a+seed)+.079f*std::sin(5*a));
            uint32_t k=pos(x+rr*std::cos(a),y+.91f*rr*std::sin(a),d);
            uint32_t next=(i+1==n?k+1-n:k+1);
            if(j==1)mesh.tri(center,next,k);
            else mesh.quad(k-n,next-n,next,k);
        }
    }
    for(size_t i=first;i<mesh.indices.size();i+=3){
        auto& a=mesh.vertices[mesh.indices[i]];
        auto& b=mesh.vertices[mesh.indices[i+1]];
        auto& c=mesh.vertices[mesh.indices[i+2]];
        V n=cross(b.p-a.p,c.p-a.p);
        a.n=a.n+n;b.n=b.n+n;c.n=c.n+n;
    }
    for(size_t i=start;i<mesh.vertices.size();++i) mesh.vertices[i].n=unit(mesh.vertices[i].n);
    if(wipe>0){
        V path[86];int count=int(wipe*84)+1;
        for(int i=0;i<=count;++i){
            float u=std::min(wipe,float(i)/84);
            if(ball)path[i]=cloth(skin,u,1.3f);
            else{
                // Two short, overlapping strokes as Prune turns its cheek.
                float down=step(u,.04f,.38f)-step(u,.38f,.60f)+step(u,.60f,.99f);
                float across=step(u,.27f,.60f);
                path[i]=skin.surface(.322f-.43f*across-.038f*down+.24f*across*down,
                                     -.025f-.49f*down,1.3f);
            }
        }
        size_t write=first;
        for(size_t i=first;i<mesh.indices.size();i+=3){
            V c=(mesh.vertices[mesh.indices[i]].p+mesh.vertices[mesh.indices[i+1]].p+
                 mesh.vertices[mesh.indices[i+2]].p)/3;
            bool removed=false;
            for(int k=0;k<=count;++k){
                V d=path[k]-c;
                if(dot(d,d)<(ball?(greenRadius+1)*(greenRadius+1):108.f)){removed=true;break;}
            }
            if(!removed)for(int k=0;k<3;++k)mesh.indices[write++]=mesh.indices[i+k];
        }
        mesh.indices.resize(write);
        if(write==first)mesh.vertices.resize(start);
    }
}
void ricochet(Model& mesh,const Skin& skin,Beat b,bool wipe,OrbPoint point,const SecretStage& stage){
    if(!directingOrb(b.t))return;
    const Pose& p=skin.p;
    V orbit={97+50*point.x+26*p.sway+50*p.bend,127-50*point.y-100*p.lift-62.5f*p.stretch,50*point.z};
    // Two ballistic impacts. Sample the compression at the instant of
    // impact, with the same independent crown height as zy's actual mesh.
    auto contact=[&](float t,float x){
        Pose z;
        inkPose(t,true,-1,z,wipe,true);
        return V{stage.zx+x*stage.zh,stage.zy-(.5f+z.stretch-.035f)*stage.zh-greenRadius,
                 .12f*stage.zh};
    };
    const V tap1=contact(4.17f,-.125f),tap2=contact(4.79f,.073f);
    V first={93,std::min(41.f,tap1.y-31),38},second={stage.zx+.27f*stage.zh,tap1.y-48,tap1.z+9};
    const V exit={160,std::min(61.f,tap2.y-24),52};
    auto flight=[&](V from,V to,float a,float d,float height){
        float u=std::clamp((b.t-a)/(d-a),0.f,1.f);
        V v=blend(from,to,u);
        v.y-=4*height*u*(1-u);
        return v;
    };
    V c=blend(orbit,first,b.hit(3.25f,3.83f,10));
    if(b.t>=3.83f)c=flight(first,tap1,3.83f,4.17f,25);
    if(b.t>4.17f)c=flight(tap1,second,4.17f,4.52f,13);
    if(b.t>4.52f)c=flight(second,tap2,4.52f,4.79f,11);
    if(b.t>4.79f)c=flight(tap2,exit,4.79f,5.27f,15);
    if(b.t>5.27f){
        if(wipe){
            c=blend(exit,cloth(skin,b.wipe(),greenRadius+.9f),step(b.t,5.27f,5.91f));
            c=blend(c,orbit,step(b.t,7.87f,8.93f));
        }else c=blend(exit,orbit,step(b.t,5.27f,6.14f));
    }
    // Reuse the exact orbiting model with the matching lime material.
    static const auto ball=makeOrb();
    auto start=static_cast<uint32_t>(mesh.vertices.size());
    for(auto& v:ball.vertices){
        V local{v.x-orbX,orbY-v.y,v.z-orbZ};
        mesh.add(c+local*50,{v.nx,-v.ny,v.nz},{0x8cb011,1,Lime});
    }
    for(size_t i=0;i<ball.indices.size();i+=3)
        mesh.tri(start+ball.indices[i],start+ball.indices[i+2],start+ball.indices[i+1]);
}
}
void sculptInk(sculpt::Mesh& out,float t,bool wipe,bool orb,OrbPoint point,V mouth,const SecretStage& stage){
    if(t<=0||t>=9.6f)return;
    Beat b{t};
    Skin skin{};
    inkPose(t,false,1,skin.p,wipe,orb);
    // A curved water jet pinches off at its tail. Rings are orthogonal to
    // the trajectory, and its two poles are shared by all meridians.
    const V from=mouth+V{0,0,.9f};
    const V target=skin.surface(.146f,-.225f,2);
    auto path=[&](float u){return blend(from,target,u)+V{0,-8.f,6}*(4*u*(1-u));};
    float tip=std::clamp((t-1.88f)/.43f,0.f,1.f),tail=std::clamp((t-2.155f)/.43f,0.f,1.f);
    if(tip-tail>.008f){
        constexpr int n=20,steps=24;
        float scale=step(tip-tail,0,.19f);
        auto point=[&](float a,float theta){
            float d=(1-std::cos(a))*.5f,u=tail+(tip-tail)*d;
            V tng=unit(path(u+.005f)-path(u-.005f));
            V axis=unit(cross(tng,{0,0,1})),v=cross(tng,axis);
            float r=scale*std::sin(a)*(3.8f+5.7f*std::pow(d,4.f)+.38f*std::cos(8*d));
            return path(u)+(axis*std::cos(theta)+v*std::sin(theta))*r;
        };
        auto base=out.add(path(tail),unit(path(tail-.01f)-path(tail)),black);
        auto end=out.add(path(tip),unit(path(tip+.01f)-path(tip)),black);
        for(int j=1;j<steps;++j)for(int i=0;i<n;++i){
            float a=pi*j/steps,r=tau*i/n;
            V dn=point(a,r+.05f)-point(a,r-.05f);
            V ds=point(a+.015f,r)-point(a-.015f,r);
            auto k=out.add(point(a,r),unit(cross(dn,ds)),black);
            auto next=i==n-1?k+1-n:k+1;
            if(j==1)out.tri(base,next,k);
            else out.quad(k-n,next-n,next,k);
            if(j==steps-1)out.tri(k,next,end);
        }
    }
    for(int i=0;i<2;++i){
        float u=(t-2.18f-.083f*i)/.45f;
        if(u<=0||u>=1)continue;
        float r=(3.4f-.85f*i)*gate(u,0,.12f,.85f,1);
        if(r<.045f)continue;
        V c=path(u)+V{0,(i?4.f:-4.f)*std::sin(u*pi),0};
        out.ellipsoid(c,{1.25f*r,r,r},black,{0,0,.6f-u*.91f},16,10);
    }
    if(t>=2.25f&&t<7.90f){
        float u=b.wipe();
        stain(out,skin,.147f,-.264f,.258f,2,step(t,2.28f,2.58f),u,wipe);
        stain(out,skin,-.159f,-.122f,.071f,1,step(t,2.41f,2.69f),u,wipe);
        stain(out,skin,.355f,-.088f,.055f,3,step(t,2.39f,2.62f),u,wipe);
        stain(out,skin,.005f,-.499f,.061f,2,step(t,2.49f,2.87f),u,wipe);
    }
    if(orb)ricochet(out,skin,b,wipe,point,stage);
}
}
