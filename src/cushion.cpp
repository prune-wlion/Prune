#include "night.h"
#include <array>

namespace prune {
namespace {
using namespace sculpt;

// Sagittal section of a single sewn shell. From the flat underside
// around the tall back, down into the seat, then over the front welt.
// Distances are depth towards the viewer and height above the desktop.
struct Section { float z,h; };
constexpr Section outline[]={
    {  0, 0},{-39, .2f},{-65, 4},{-79,19},{-86,48},{-83,75},
    {-71,86},{-60,81},{-56,64},{-52,45},{-43,29},{-27,21},
    { -4,20},{ 22,21},{ 41,28},{ 53,34},{ 64,34},{ 76,27},
    { 81,17},{ 73, 6},{ 56, 1},{ 35,.2f}
};
constexpr int knots=sizeof outline/sizeof outline[0],around=3*knots;
Section profile(float t) {
    const int i=int(t);
    const float f=t-i;
    auto curve=[&](float Section::*field) {
        const float a=outline[(i+knots-1)%knots].*field,b=outline[i].*field;
        const float c=outline[(i+1)%knots].*field,d=outline[(i+2)%knots].*field;
        return b+.5f*f*((c-a)+f*(2*a-5*b+4*c-d+f*(3*(b-c)+d-a)));
    };
    return {curve(&Section::z),curve(&Section::h)};
}

struct Pillow {
    bool shared;
    float cx,floor,width,rise,load,spring;
    const Night::Rest* guest[2];
    // Each lateral slice has its own stuffing profile. Bank the spare
    // filling at the shoulders and dip the seat under one or two sleepers.
    struct Slice {
        float u,round,back,dip,arm,pleat,nap,imprint,contact,seat,bank;
    };
    Slice section(float u)const{
        const float a=std::abs(u),u2=u*u;
        const float side=step(a,shared?.58f:.46f,.94f);
        const float dip=shared?1-.47f*(1-step(a,.02f,.31f)):1;
        const float back=shared?4.7f*std::sin(5.6f*u)-4*u-5.2f*std::cos(7*u):
                                 3*std::sin(4*u)-7*u-14+16*side;
        const float imprint=shared?bump(a,.0f,.373f,.825f):1-step(a,0,.85f);
        const float fold=std::sin((shared?20.f:14.f)*u+.6f)*(.4f+.6f*a);
        float pressure=0,seat=0,bank=0;
        for(auto actor:guest)if(actor){
            const float radius=std::max(18.f,actor->height*(actor==guest[0]?.51f:.60f));
            const float x=std::abs(cx+width*u-actor->x)/radius;
            const float weight=(1-step(x,.22f,1.16f))*step(load,.05f,.78f);
            if(weight>pressure){
                pressure=weight;
                seat=std::clamp(actor->feet(),10.f,37.f);
            }
            bank=std::max(bank,bump(x,.5f,1.f,1.6f)*load);
        }
        return {u,std::sqrt(std::max(0.f,1-u2*u2*u2)),back-3.4f*load*dip,
                load*dip*(1-side),side,fold,.27f*std::sin(81*u)+.16f*std::cos(119*u),imprint,
                pressure,seat,bank};
    }
    V point(const Slice& s,float t,Section p)const {
        const float back=gate(t,3,6,7,10);
        const float seat=gate(t,8,11,13,15);
        const float front=gate(t,12,15,17,20);
        const float side=gate(t,7,10,13,15);
        const float crest=back+.38f*front;
        float h=p.h+back*s.back+side*(shared?34:23)*s.arm-seat*(6.1f*s.dip+spring*1.35f);
        h+=front*(.75f*spring+.94f*s.arm+.68f*s.pleat);
        h-=gate(t,12,14,16,18)*s.imprint*(shared?1.3f+4.4f*load:2.7f+5.1f*load);
        h+=crest*(s.nap+.85f*s.pleat+1.3f*spring*s.u);
        if(!shared)h+=front*(.55f*s.arm+s.nap);
        // Stuffing displaced under each guest piles up around the shoulders.
        // The middle seam lifts when both guests sit down at different heights.
        h+=s.contact*seat*(s.seat-14.f);
        h+=s.bank*(7.2f*side+4.1f*front+3.4f*back)-s.contact*back*4;
        h+=gate(t,11,14,16,18)*(3.f*s.contact+2.f*s.arm);
        float z=p.z+front*(2.2f*load+1.5f*s.pleat)-back*(2.4f*s.dip-1.6f*s.pleat);
        z+=back*(9*s.arm-4*s.contact)+front*(3*s.contact-5*s.bank);
        // Roll the end panels up into the arms instead of attaching
        // separate bolsters. The top and bottom close at one pole per side.
        const float end=34;
        h=end+(h-end)*s.round;
        z=z*s.round;
        return {cx+width*s.u,floor-rise*std::max(0.f,h),z};
    }
    V surface(float u,float t)const { return point(section(u),t,profile(t)); }
};

// The outer shell and the padded embroidery are fully closed meshes.
// Reconstruct area-weighted normals after the current load has deformed them.
void normals(sculpt::Mesh& m,size_t start,size_t faces) {
    for(size_t i=start;i<m.vertices.size();i++)m.vertices[i].n={};
    for(size_t i=faces;i<m.indices.size();i+=3) {
        auto& a=m.vertices[m.indices[i]];
        auto& b=m.vertices[m.indices[i+1]];
        auto& c=m.vertices[m.indices[i+2]];
        V n=cross(b.p-a.p,c.p-a.p);
        a.n=a.n+n;b.n=b.n+n;c.n=c.n+n;
    }
    for(size_t i=start;i<m.vertices.size();i++)m.vertices[i].n=unit(m.vertices[i].n);
}

void shell(sculpt::Mesh& m,const Pillow& bag){
    constexpr int across=72;
    const Material cloth{bag.shared?0xead6e4u:0xffadc4u,1,Plush};
    const size_t start=m.vertices.size(),faces=m.indices.size();
    static const auto points=[]{
        std::array<Section,around> a{};
        for(int j=0;j<around;j++)a[j]=profile(j/3.f);
        return a;
    }();
    const auto left=m.add(bag.surface(-1,0),{},cloth);
    const auto right=m.add(bag.surface(1,0),{},cloth);
    for(int i=1;i<across;i++){
        const float u=std::sin(pi*(float(i)/across-.5f));
        const auto slice=bag.section(u);
        const auto row=uint32_t(m.vertices.size());
        for(int j=0;j<around;j++){
            const float t=j/3.f;
            const float occlusion=gate(t,7,10,13,15)*(.14f+.22f*slice.contact)+
                .068f*bump(t,18.6f,19.2f,19.8f)+.09f*bump(t,6.3f,7.f,7.8f);
            auto tint=[&](int bit,float k){return uint32_t(((cloth.rgb>>bit)&255)*(1-k*occlusion))<<bit;};
            m.add(bag.point(slice,t,points[j]),{},{tint(16,.81f)|tint(8,1.2f)|tint(0,.83f),1,Plush});
            const auto k=row+j,next=row+(j+1)%around;
            if(i==1)m.tri(left,k,next);
            else m.quad(k-around,k,next,next-around);
            if(i==across-1)m.tri(k,right,next);
        }
    }
    normals(m,start,faces);
}

// Shallow rolled piping kept on the same animated cross sections.
void piping(sculpt::Mesh& m,const Pillow& bag,float t,float radius,Material thread){
    std::vector<V> path;
    path.reserve(63);
    for(int i=-31;i<=31;i++){
        const float u=std::sin(i*.041f);
        path.push_back(bag.surface(u,t));
    }
    m.tube(path,radius*bag.rise,thread,7);
}

// Irregular piles around the two exposed crests give the pink cushion
// a soft silhouette even with the short fibres filtered out by the shader.
void fleece(sculpt::Mesh& m,const Pillow& bag,float t) {
    std::vector<V> row;
    row.reserve(113);
    for(int i=-56;i<=56;i++){
        const float u=std::sin(.021f*i);
        auto p=bag.surface(u,t);
        p.y+=bag.rise*(.29f*std::sin(1.54f*i)+.23f*std::sin(2.39f*i));
        row.push_back(p);
    }
    m.tube(row,.69f*bag.rise,{0xffb4c7,1,Plush},6);
}

// The plum and its two tiny eyes are reliefs on the curved front panel.
// Map their volume onto the actual section rather than a flat decal.
void applique(sculpt::Mesh& m,const Pillow& bag,float center,float size,float angle){
    const float c=std::cos(angle),s=std::sin(angle);
    const float horizontal=std::min(1.f,bag.width/115);
    auto sew=[&](float x,float y,float rx,float ry,float thick,float offset,
                 uint32_t rgb,bool fruit=false){
        const size_t start=m.vertices.size(),faces=m.indices.size();
        m.ellipsoid({},{1,1,1},{rgb,1,Plush},{},fruit?26:14,fruit?16:8);
        for(size_t k=start;k<m.vertices.size();k++){
            auto& v=m.vertices[k];
            V q=v.p;
            const float px=x+rx*q.x*(fruit?1+.14f*q.y:1);
            const float py=y+ry*q.y;
            const float u=center+(px*c-py*s)*size*horizontal/bag.width;
            const float t=17.87f+(py*c+px*s)*size*.091f;
            v.p=bag.surface(u,t);
            v.p.z+=offset+thick*q.z;
            if(fruit&&q.x-.77f*q.y<-.65f)v.mat.rgb=0x974a7cu;
        }
        normals(m,start,faces);
    };
    sew(0,0,8.95f,10.45f,1.38f,.78f,0x642957u,true);
    for(float side:{-1.f,1.f})sew(2.22f*side,-1.66f,1.27f,1.92f,.42f,2.24f,0xffefcf);
    sew(10.55f,-7.76f,2.35f,2.35f,.68f,.63f,0x9db84b);
}
}

static void cushionShell(sculpt::Mesh& mesh,bool shared,float cx,float floor,float halfWidth,
             float reveal,float weight,float wobble,const Night::Rest* a,const Night::Rest* b) {
    if(reveal<.016f||halfWidth<1)return;
    const float r=std::min(1.f,reveal);
    const float load=std::clamp(weight,0.f,1.f);
    const float spring=std::clamp(wobble,-1.f,1.f);
    const Pillow bag{shared,cx,floor,
        halfWidth*std::sqrt(r)*(.978f+.022f*load-.012f*spring),
        r*(1+.029f*spring),load,spring,{a,b}};
    shell(mesh,bag);
    const Material thread{shared?0xffeef2u:0xffd6d9u,1,Plush};
    piping(mesh,bag,6.94f,.84f,thread);
    piping(mesh,bag,19.21f,.65f,thread);
    if(!shared){
        fleece(mesh,bag,6.13f);
        fleece(mesh,bag,15.42f);
    }else{
        applique(mesh,bag,-.58f,.88f,-.25f);
        applique(mesh,bag,0,1.03f,.07f);
        applique(mesh,bag,.58f,.88f,.25f);
    }
}
void cushion(sculpt::Mesh& mesh,bool shared,float cx,float floor,float halfWidth,
             float reveal,float weight,float wobble) {
    cushionShell(mesh,shared,cx,floor,halfWidth,reveal,weight,wobble,nullptr,nullptr);
}

void bedCushion(sculpt::Mesh& mesh,const Night::Track& bed,float cx,float floor,
                const Night::Rest& p,const Night::Rest& z){
    const bool both=bed.shared();
    const float distance=std::abs(p.x-z.x);
    const float extent=.5f*(distance+.5f*(1.12f*z.height+.91f*p.height));
    const float tuck=both?0:bed.shoulder*50.f;
    const float width=both?std::clamp(extent+37.f,101.f,158.f):Friendship::pillowRadius*100.f-std::abs(tuck);
    const float pull=(1-bed.enter(.25f,1.61f))*bed.side*(both?-.39f*distance:-17.f);
    const auto start=mesh.vertices.size();
    cushionShell(mesh,both,cx+pull-tuck,floor,width,bed.reveal(),bed.weight(),bed.wobble(),&p,both?&z:nullptr);
    // Unroll the front toward the viewer as the sleepers lift their feet.
    const float depth=100.f*(1-bed.enter(.75f,1.54f)*(1-Night::Track::ramp(bed.out,.09f,.74f)));
    for(size_t k=start;k<mesh.vertices.size();++k)mesh.vertices[k].p.z-=depth;
}
} // namespace prune
