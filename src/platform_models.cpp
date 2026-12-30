#include "platform_play.h"

namespace prune::platform {
using namespace sculpt;
namespace {
using Color=uint32_t;
constexpr Color P=0x9d72bc,Z=0xff928a,G=0x99c868,B=0x6eadd2,Y=0xffcc64,
    W=0xfff2ce,K=0x66405b,T=0x53b4a0,D=0x89634e,R=0xe75a62,L=0xc7a8f6;
struct Toy{
    sculpt::Mesh& m;
    void e(float x,float y,float a,float b,Color c,float angle=0,float z=0){
        m.ellipsoid({x,y,z},{a,b,std::min(a,b)*.76f},{c},{0,0,angle},14,8);
    }
    void l(float x,float y,float xx,float yy,float r,Color c,float z=0){
        m.rod({x,y,z},{xx,yy,z},r,{c},9);
    }
    void arc(float x,float y,float r,float w,Color c,float a=0,float b=tau,float z=0){
        std::vector<V> path;
        for(int i=0;i<=20;++i){
            float u=a+(b-a)*i/20.f;
            path.push_back({x+std::cos(u)*r,y+std::sin(u)*r,z});
        }
        m.tube(path,w,{c},8);
    }
    void fan(float x,float y,float r,int n,float spin,Color c,Color d,float z=0){
        for(int i=0;i<n;i++){
            float u=spin+tau*i/n;
            e(x+std::cos(u)*r*.58f,y+std::sin(u)*r*.58f,r*.57f,r*.23f,i%2?c:d,u,z);
        }
    }
    void star(float x,float y,float r,Color c,float phase=0,float z=0){
        fan(x,y,r,5,phase-pi/2,c,c,z);
        e(x,y,.55f*r,.55f*r,c,0,z);
    }
    void wheel(float x,float y,float r,float angle,Color c=K){
        arc(x,y,r*.81f,r*.19f,c,0,tau,7);
        fan(x,y,r*.72f,4,angle,W,Y,7);
        e(x,y,r*.31f,r*.31f,c,0,8);
    }
    void draw(int id,float t,float spin,float hit){
        float a=tau*spin,b=std::sin(a),v=std::sin(a*2),q=step(t,.21f,.69f),u=gate(t,.18f,.39f,.62f,.83f);
        switch(id){
#include "platform_models.inc"
        }
    }
};
}
void Frame::model(sculpt::Mesh& m)const{
    m.clear();
    if(radius<.004f)return;
    Toy{m}.draw(object,t,spin,press);
    float c=std::cos(angle),s=std::sin(angle),bottom=0;
    // Mirror the placement, not triangle winding. Keep the support plane
    // fixed even for tall models, rotating wheels and folding objects.
    for(auto& v:m.vertices){
        V p=v.p;
        v.p={(p.x*c-p.y*s)*radius,(p.x*s+p.y*c)*radius*(1-.084f*press),p.z*radius+46.f};
        V n=v.n;v.n={n.x*c-n.y*s,n.x*s+n.y*c,n.z};
        bottom=std::max(bottom,v.p.y);
    }
    // A raindrop reaching the sill must not lift the whole cloud.
    if(object==50)bottom=std::max(bottom,23.f*radius);
    for(auto& v:m.vertices)v.p.y+=radius*19-bottom;
    if(bar<0){
        // The contact patch contracts and lifts out as the toy leaves
        // the ledge. Its lower tangent is on the actual platform plane.
        float base=(floor-y)/unit,air=base-19*radius;
        float shadow=1-step(air,0,48);
        if(shadow>.01f)
            m.ellipsoid({0,base-1.6f,24},{radius*(9+9*shadow),1.6f,7},
                        {0x553643,.29f*shadow*weight,Contact},{},14,6);
    }
    if(object==81&&bar<0){
        float drop=std::min(35.f,6+26*bump(t,.36f,.51f,.67f));
        Toy{m}.l(0,-17*radius,0,-(17+drop)*radius,1.4f*radius,D,44);
    }
    if(object>=30&&object<40&&press>.05f){
        // Two short sympathetic vibrations after an instrument strike.
        Toy tool{m};
        for(float d:{-1.f,1.f}){
            float x=d*(23+7*press);
            tool.arc(x*radius,-radius*4,9*radius,1.9f*press*radius,Y,d>0?-.7f:pi-.7f,d>0?.7f:pi+.7f,45);
        }
    }
}
}
