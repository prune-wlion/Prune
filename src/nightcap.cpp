#include "night.h"
#include <array>

namespace prune {
namespace {
using namespace sculpt;
constexpr Material blue{0x5887d7,1,Plush},mulberry{0x725585,1,Plush},oat{0xfff2df,1,Plush},
                   starlight{0xffde88,1,Snow},rose{0xffadb1,1,Snow},plum{0x623250};

// Each section joins two opposite points on the hem or crown. Their tangent
// gradually turns through a half-circle along the draped tip. The front half
// of each ellipse also defines the support surface for the raised stitching.
struct Section {V a,b;float depth;};
constexpr Section keys[]={
    {{-.938f,-.130f,0},{.938f,-.130f,0},54},
    {{-.880f,-.411f,0},{.908f,-.256f,0},52},
    {{-.680f,-.665f,0},{.868f,-.385f,0},46},
    {{-.361f,-.866f,0},{.814f,-.500f,0},38},
    {{ .043f,-.972f,0},{.806f,-.569f,0},29},
    {{ .412f,-.959f,0},{.842f,-.616f,0},20},
    {{ .737f,-.888f,0},{.892f,-.623f,0},14},
    {{ .996f,-.770f,0},{.961f,-.586f,0},9},
    {{1.147f,-.570f,0},{1.035f,-.512f,0},6},
    {{1.191f,-.414f,0},{1.109f,-.401f,0},4}
};
constexpr int rows=4*(int(std::size(keys))-1);
using Shell=std::array<Section,rows+1>;

void knit(sculpt::Mesh& m,const Shell& shell,Material yarn) {
    constexpr int count=48;
    const uint32_t base=uint32_t(m.vertices.size());
    for(int j=0;j<=rows;++j) {
        const auto& q=shell[j];
        const uint32_t start=base+j*count;
        for(int i=0;i<count;++i) {
            const float a=tau*i/count,s=.5f+.5f*std::cos(a);
            Material shade=yarn;
            const float seam=1-step(float(j),3,7);
            const float pocket=step(s,.62f,.99f)*bump(float(j),4,15,24);
            const float dim=.23f*seam+.14f*pocket;
            auto channel=[&](int bit,float k){return uint32_t(((yarn.rgb>>bit)&255)*(1-k*dim))<<bit;};
            shade.rgb=channel(16,1.08f)|channel(8,1.16f)|channel(0,.82f);
            m.add(q.a*(1-s)+q.b*s+V{0,0,9+q.depth*std::sin(a)},{},shade);
            const auto a0=start+i,a1=start+(i+1)%count;
            if(j)m.quad(a0-count,a1-count,a1,a0);
        }
    }
    for(int j:{0,rows}) {
        const auto& q=shell[j];
        const auto end=m.add((q.a+q.b)*.5f+V{0,0,9},{},yarn);
        for(int i=0;i<count;++i) {
            const uint32_t a=base+j*count+i,b=base+j*count+(i+1)%count;
            if(j)m.tri(end,a,b);else m.tri(end,b,a);
        }
    }
}

// The turned-back cuff is one closed elliptical torus. Its lower centre
// is the attachment point at the forehead and never follows the pom-pom.
void cuff(sculpt::Mesh& m,float w,float h) {
    constexpr int count=60,round=16;
    const auto base=uint32_t(m.vertices.size());
    for(int i=0;i<count;++i) {
        const float u=tau*i/count,c=std::cos(u),s=std::sin(u);
        const uint32_t a=base+i*round,b=base+(i+1)%count*round;
        for(int j=0;j<round;++j) {
            const float v=tau*j/round,f=std::cos(v);
            const int next=(j+1)%round;
            m.add({w*c*(.914f+.086f*f),h*(.125f*(std::sin(v)-1)-.055f*s*s),
                   9+(51+9*f)*s},{},oat);
            m.quad(a+j,a+next,b+next,b+j);
        }
    }
}

float cloth(const Shell& shell,V v) {
    // Locate a point on the elliptical front without a UV texture or a
    // separate camera-facing plane. Only the unfolded side carries a motif.
    auto distance=[&](int i) {
        const auto& q=shell[i];
        return cross(q.b-q.a,v-q.a).z/length(q.b-q.a);
    };
    int lo=0,hi=24;
    while(hi-lo>1) {
        const int mid=(hi+lo)/2;
        if(distance(mid)>0)hi=mid;else lo=mid;
    }
    const float a=distance(lo),b=distance(hi);
    const float t=std::clamp(-a/(b-a),0.f,1.f);
    auto z=[&](const Section& q) {
        const V span=q.b-q.a;
        const float u=2*dot(v-q.a,span)/dot(span,span)-1;
        return q.depth*std::sqrt(std::max(0.f,1-u*u));
    };
    return 9+z(shell[lo])*(1-t)+z(shell[hi])*t;
}

// A raised badge has a softly rolled edge and a closed back sunk into
// the fabric. Use the same projection for its eye stitches.
template<size_t N>
void badge(sculpt::Mesh& m,const Shell& shell,const std::array<V,N>& outline,
           V origin,float radius,float turn,Material mat,V pivot={}) {
    auto point=[&](V xy,float z) {
        V q=origin+rotateZ(xy*radius,turn);
        q.z=cloth(shell,q)+z;
        return m.add(q,{},mat);
    };
    const auto back=point(pivot,-2),front=point(pivot,2.42f);
    constexpr float profile[][2]={{.93f,-1.9f},{1,.1f},{.94f,1.29f},{.73f,2.05f},{.36f,2.34f}};
    for(int j=0;j<int(std::size(profile));++j) {
        const auto start=uint32_t(m.vertices.size());
        for(uint32_t i=0;i<N;++i) {
            const auto a=point(pivot+(outline[i]-pivot)*profile[j][0],profile[j][1]);
            const auto b=start+uint32_t((i+1)%N);
            if(j)m.quad(a-N,b-N,b,a);else m.tri(back,b,a);
            if(j+1==int(std::size(profile)))m.tri(front,a,b);
        }
    }
}

void star(sculpt::Mesh& m,const Shell& shell,V origin,float radius,float turn) {
    V corner[10];
    for(int i=0;i<10;++i)
        corner[i]=rotateZ({0,i%2?-.471f:-1.13f,0},i*pi/5);
    std::array<V,30> edge;
    for(int i=0;i<10;++i) {
        const float w=i%2?.10f:.18f;
        const V a=corner[(i+9)%10],b=corner[i],c=corner[(i+1)%10];
        edge[3*i]=b+(a-b)*w;
        edge[3*i+1]=b+(a+c-b*2)*(.25f*w);
        edge[3*i+2]=b+(c-b)*w;
    }
    badge(m,shell,edge,origin,radius,turn,starlight);
}

void motif(sculpt::Mesh& m,const Shell& shell,V origin,float radius,float turn) {
    // A single embroidered scalloped silhouette. Both dark stitches lie on
    // the same curved surface as the pink yarn, including near the shoulders.
    std::array<V,36> shape;
    for(int i=0;i<=16;++i) {
        float a=pi*i/16;
        shape[i]={-.837f*std::cos(a),.066f-.898f*std::sin(a),0};
    }
    constexpr V heel[]={{.945f,.171f,0},{1,.321f,0},{.97f,.46f,0},{.845f,.582f,0},
                        {.69f,.598f,0},{.50f,.434f,0},{.43f,.578f,0},{.272f,.649f,0},{.12f,.602f,0}};
    // Four folded lobes, with a notch on the centre line.
    for(int i=0;i<9;++i) {
        shape[17+i]=heel[i];shape[35-i]={-heel[i].x,heel[i].y,0};
    }
    shape[26]={0,.449f,0};
    std::array<V,72> edge;
    for(int i=0;i<36;++i) {
        const V p=shape[i],q=shape[(i+1)%36];
        edge[2*i]=p*.75f+q*.25f;
        edge[2*i+1]=p*.25f+q*.75f;
    }
    badge(m,shell,edge,origin,radius,turn,rose,{0,-.41f,0});
    for(int side:{-1,1}) {
        const auto start=m.vertices.size();
        m.ellipsoid({.275f*side,-.087f,0},{.101f,.196f,.84f},plum,{},12,7);
        for(auto i=start;i<m.vertices.size();++i) {
            auto& v=m.vertices[i];
            const V p=origin+rotateZ({v.p.x*radius,v.p.y*radius,0},turn);
            v.p={p.x,p.y,cloth(shell,p)+2.42f+v.p.z};
            v.n={};
        }
    }
}
} // namespace

void nightcap(sculpt::Mesh& m,bool shared,float cx,float brimY,float halfWidth,
              float reveal,float flop,float tilt) {
    using namespace sculpt;
    if(!(reveal>.001f&&halfWidth>0)||!std::isfinite(halfWidth+cx+brimY+reveal+flop+tilt))return;
    const float w=halfWidth,h=std::min(shared?96.f:62.f,w*(shared?.835f:1.287f));
    const float swing=std::clamp(flop,-1.f,1.f),scale=std::min(1.f,reveal);
    const auto first=m.vertices.size(),indices=m.indices.size();
    Shell shell;
    for(int i=0;i<=rows;++i) {
        const int j=i/4;
        const auto& a=keys[std::max(0,j-1)];
        const auto& b=keys[j];
        const auto& c=keys[std::min(rows/4,j+1)];
        const auto& d=keys[std::min(rows/4,j+2)];
        const float t=(i%4)*.25f,u=t*t;
        const auto curve=[&](auto aa,auto bb,auto cc,auto dd) {
            return bb+((cc-aa)*t+(aa*2-bb*5+cc*4-dd)*u+(bb*3-aa-cc*3+dd)*(u*t))*.5f;
        };
        auto& s=shell[i];
        s={curve(a.a,b.a,c.a,d.a),curve(a.b,b.b,c.b,d.b),curve(a.depth,b.depth,c.depth,d.depth)};
        for(auto p:{&s.a,&s.b}){p->x*=w;p->y*=h;}
    }
    knit(m,shell,shared?mulberry:blue);
    if(shared) {
        motif(m,shell,{-.489f*w,-.452f*h,0},.163f*h,-.18f);
        motif(m,shell,{ .010f*w,-.596f*h,0},.213f*h,.04f);
        motif(m,shell,{ .506f*w,-.456f*h,0},.166f*h,.22f);
    } else {
        star(m,shell,{-.502f*w,-.447f*h,0},.132f*h,-.19f);
        star(m,shell,{ .024f*w,-.617f*h,0},.176f*h,.13f);
        star(m,shell,{ .520f*w,-.437f*h,0},.126f*h,.43f);
    }
    const float r=h*(shared?.143f:.171f);
    const auto pomStart=m.vertices.size();
    m.ellipsoid({1.15f*w,-.343f*h,9},{r,1.025f*r,r},oat,{},24,14);
    for(auto i=pomStart;i<m.vertices.size();++i)m.vertices[i].n={};
    const auto seam=m.vertices.size();
    cuff(m,w,h);
    for(auto i=first;i<m.vertices.size();++i) {
        auto& p=m.vertices[i].p;
        if(i<seam) {
            if(i<pomStart) {
                // Cloth draws into the turned seam. The embroidery follows
                // each crease and the tension of the fabric beneath it.
                const float u=p.x/w,v=-p.y/h;
                const float gather=gate(v,.12f,.26f,.32f,.64f)*(1-step(u,.52f,.86f));
                p.z+=(p.z-9)*.074f*gather*std::sin(19.f*u+2.9f*v);
                p.y+=h*.036f*step(u,.05f,.94f)*step(v,.29f,.51f);
            }
            const float d=i>=pomStart?.68f:std::max(0.f,p.x/w-.47f);
            p.x+=swing*.112f*w*d*d;
            p.y-=swing*.155f*h*d*d;
        }
        if(shared)p.x=-p.x;
    }
    for(size_t i=indices;i<m.indices.size();i+=3) {
        if(shared)std::swap(m.indices[i],m.indices[i+1]);
        auto& a=m.vertices[m.indices[i]],&b=m.vertices[m.indices[i+1]],&c=m.vertices[m.indices[i+2]];
        const V n=cross(b.p-a.p,c.p-a.p);
        a.n=a.n+n;b.n=b.n+n;c.n=c.n+n;
    }
    for(auto i=first;i<m.vertices.size();++i) {
        auto& v=m.vertices[i];
        v.p=V{cx,brimY,0}+rotateZ(v.p,tilt)*scale;
        v.n=rotateZ(unit(v.n),tilt);
    }
}
void bedCap(sculpt::Mesh& mesh,const Night::Track& bed,float cx,float floor,
            const Night::Rest& p,const Night::Rest& z){
    using namespace sculpt;
    const bool both=bed.shared();
    const float distance=std::abs(z.x-p.x);
    const float extent=.5f*(distance+.5f*(1.12f*z.height+.91f*p.height));
    const float width=both?std::clamp(extent+12.f,72.f,132.f):48.f;
    const float seated=bed.enter(.25f,1.61f);
    const float level=both?.5f*(p.brow()+z.brow()):z.brow();
    const float tilt=both?.046f*bed.side*bed.wobble()+.1f*(1-seated)*bed.side:
        .048f*(1-seated)*bed.side+.018f*bed.wobble()*(1-bed.enter(1.61f,2.49f));
    const float travel=(1-seated)*(both?bed.side*distance*.41f:26.f)+
                       (both?-bed.side*bed.wobble()*4.6f:
                        seated*(z.x-cx+z.pose.sway*z.height-.70f));
    const float y=floor-level+45*(1-seated)-22*bed.pulse(.35f,1.03f,1.69f)+20*bed.out;
    const auto start=mesh.vertices.size();
    nightcap(mesh,both,cx+travel,y,width,bed.reveal(),bed.wobble(),tilt);
    if(!both||distance<1)return;
    // The knit brim has two independent contact heights. Drape it
    // between the crowns and use the inverse transpose for normals.
    const float amount=seated*bed.reveal();
    for(size_t k=start;k<mesh.vertices.size();++k){
        auto& v=mesh.vertices[k];
        const float u=std::clamp((v.p.x-p.x)/(z.x-p.x),0.f,1.f);
        const float gap=4*u*(1-u);
        const float sag=5.f*gap*gap;
        const float dh=(p.brow()-z.brow());
        const float delta=amount*((u*u*(3-2*u)-.5f)*dh+sag);
        const float slope=amount*(6*u*(1-u)*dh+40*gap*(1-2*u))/(z.x-p.x);
        v.p.y+=delta;
        v.n=unit({v.n.x-slope*v.n.y,v.n.y,v.n.z});
    }
    for(auto guest:{&p,&z})if(guest->rise>.5f){
        // A low rolled fold under the smaller partner has broad contact
        // patches at the floor and under the feet, not a rounded pedestal.
        const auto base=mesh.vertices.size();
        const float h=.5f*(guest->rise+std::min(guest->rise*.8f,4.5f));
        mesh.ellipsoid({guest->x,floor-h,0},{guest->height*.69f+5.f,h,34.f},mulberry,{},32,16);
        for(auto i=base;i<mesh.vertices.size();++i){
            auto& v=mesh.vertices[i];
            const float t=(v.p.y-floor+h)/h;
            v.p.y=floor+h*(t*(1.39f-.39f*t*t)-1);
            v.n=unit({v.n.x,v.n.y/(1.39f-1.17f*t*t),v.n.z});
        }
    }
}
} // namespace prune
