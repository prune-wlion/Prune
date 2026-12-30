#include "secret.h"

namespace prune {
namespace {
using namespace sculpt;
using sculpt::Mesh;
constexpr Material cream{0xfff0d7,1,Snow},plum{0x6a305d};
constexpr Material sprout{0x9ebc26,1,Lime},light{0x9ebc26,1,Glow},film{0xfff0d7,1,Glass};

// Sculpt a single closed surface from a sphere. Every meridian shares its
// poles and seam. Recompute the normals after rounding and folding the form.
template<class Shape>
void sculpted(Mesh& m,Material ink,int slices,int rings,Shape shape) {
    const size_t base=m.vertices.size(),start=m.indices.size();
    m.ellipsoid({},{1,1,1},ink,{},slices,rings);
    for(size_t i=base;i<m.vertices.size();++i) {
        auto& v=m.vertices[i];
        v.p=shape(v.p);
        v.n={};
    }
    for(size_t i=start;i<m.indices.size();i+=3) {
        auto& a=m.vertices[m.indices[i]];
        auto& b=m.vertices[m.indices[i+1]];
        auto& c=m.vertices[m.indices[i+2]];
        V n=cross(b.p-a.p,c.p-a.p);
        a.n=a.n+n;b.n=b.n+n;c.n=c.n+n;
    }
    for(size_t i=base;i<m.vertices.size();++i)m.vertices[i].n=unit(m.vertices[i].n);
}

void place(Mesh& m,size_t first,V center,V angles,float size) {
    for(size_t i=first;i<m.vertices.size();++i) {
        auto& v=m.vertices[i];
        v.p=center+rotate(v.p,angles)*size;
        v.n=rotate(v.n,angles);
    }
}

void leaf(Mesh& m,float t,const SecretStage& s) {
    float size=gate(t,.06f,.45f,4.92f,5.43f);
    if(size<.025f)return;
    auto first=m.vertices.size();
    // Curled blade folded about a soft midrib, with no line painted on top.
    sculpted(m,sprout,40,30,[](V q) {
        float a=q.z,b=q.x,full=1-.19f*a-.39f*a*a;
        float rib=1/(1+46*b*b);
        return V{23*a,14.6f*b*full-4.5f*a-2.1f*a*a,
                 (5.2f+1.8f*rib)*q.y*full+4.4f*(1-a*a)-5.7f*b*b+3.2f*a*b-2.2f*rib};
    });
    float down=step(t,.28f,2.43f),up=step(t,3.38f,5.08f);
    float tap=bump(t,2.36f,2.54f,2.94f);
    float x=82+141*step(t,.31f,2.43f)+22*std::sin(5*t)*(1-step(t,1.8f,2.48f))
              +43*step(t,3.4f,5.18f)-3*tap;
    x+=(s.zx-223)*down;
    float top=s.zy-.5f*s.zh;
    float y=22+std::min(0.f,top-95)*(1-down)+(top-31)*down-61*up+.094f*s.zh*tap;
    float z=3+(1-down)*(38+18*std::sin(t*3.1f))+64*up;
    float settle=step(t,2.21f,2.53f)*(1-step(t,2.53f,3.13f));
    V turn={-.76f+tau*(1-down)+5.3f*up+.14f*settle,.57f*std::sin(3*t)*(1-down)+.63f*std::sin(5*up),
            .09f+.73f*std::sin(5*t)*(1-down)+4.6f*up+.16f*settle*std::sin(20*(t-2.4f))};
    place(m,first,{x,y,z},turn,size*(1+down*(std::clamp(s.zh/82,.42f,1.36f)-1)));
    // Touch the actual crown even with independently sized pets.
    float contact=gate(t,2.15f,2.43f,3.39f,3.84f);
    if(contact>0) {
        float bottom=-1e6f;
        for(size_t i=first;i<m.vertices.size();++i){
            V a=m.vertices[i].p;
            float dx=a.x-s.zx;
            bottom=std::max(bottom,a.y-(dx*dx+a.z*a.z)/s.zh);
        }
        float dy=contact*(top+s.zh*.094f*tap+.72f-bottom);
        for(size_t i=first;i<m.vertices.size();++i)m.vertices[i].p.y+=dy;
    }
}

void bubble(Mesh& m,float t,V mouth) {
    if(t<.62f||t>4.14f)return;
    const float slide=step(t,1.67f,2.28f),rise=step(t,1.73f,3.13f),age=t-3.13f;
    const float radius=4.2f*step(t,.62f,.84f)+15.3f*step(t,.77f,1.76f)+15.5f*rise;
    const float r=radius*(1-step(t,3.13f,3.26f));
    const float small=.23f+.04f*std::sin(5*t);
    const float offset=1.14f+.04f*std::sin(3*t);
    const float seal=step(t,1.71f,2.03f);
    const float recoil=seal*.12f*std::sin(15*(t-1.98f))*std::exp(-4*std::max(0.f,t-2));
    const float squeeze=.045f*std::sin(8*t)*(1-rise)+.10f*bump(t,2.93f,3.11f,3.26f)+recoil;
    const V turn={.13f*std::sin(4*t),.40f-.58f*slide,
                  -.31f+.17f*step(t,1.13f,1.75f)+slide*(-.46f+.14f*std::sin(3*t))};
    // The little lobe's outer pole is the point of contact on zy. Keep it
    // pinned to the moving mouth as the film grows outwards, below the eyes.
    const V pole=rotate({(offset+small)*(1+squeeze)*radius,0,0},turn);
    const V pinned=mouth-pole;
    // Clear the cheek before rising. The free bubble no longer inherits
    // head movement, and keeps its centre while the film bursts.
    V center={pinned.x*(1-slide)+(153-8*rise)*slide,
              (pinned.y*(1-slide)+134*slide)*(1-rise)+48*rise,
              (pinned.z*(1-slide)+64*slide)*(1-rise)+99*rise};
    if(r>.15f) {
        auto first=m.vertices.size();
        // Join the two lobes through a soft neck. A single continuous film
        // avoids internal silhouettes where transparent surfaces would cross.
        sculpted(m,film,32,48,[&](V q) {
            float x=(1+q.z)*.5f*(1+offset+small)-1;
            float a=1-x*x,b=small*small-(x-offset)*(x-offset);
            float ring=std::max(.00001f,1-q.z*q.z);
            float area=.5f*(a+b+std::sqrt((a-b)*(a-b)+.019f*ring));
            float width=std::sqrt(std::max(0.f,area)/ring);
            // Surface tension closes the neck after detachment. Keep one
            // medial axis while the free sphere wobbles back to rest.
            x+=(q.z-x)*seal;
            width+=(1-width)*seal;
            return V{x*(1+squeeze),q.x*width*(.9f+.1f*seal-squeeze),q.y*width*(.92f+.08f*seal)};
        });
        place(m,first,center,turn,r);
    }
    // Four little pearls carry the release of tension, then fall away.
    for(int i=0;i<4;++i) {
        float f=age/(.66f+.085f*i),a=.57f+i*pi*.5f;
        float size=(5.5f-.55f*i)*gate(f,0,.14f,.42f,1);
        if(size<.15f)continue;
        V ray={std::cos(a),std::sin(a),.35f*std::sin(2*a)};
        V p=center+ray*(25+34*f-8*f*f)+V{0,48*f*f,0};
        m.ellipsoid(p,V{1,.95f,1}*size,film,{},14,9);
    }
}

void paperPlane(Mesh& m,float t) {
    float size=gate(t,.08f,.46f,4.92f,5.37f);
    if(size<.025f)return;
    float a=(t-.37f)*1.86f,s=std::sin(a),c=std::cos(a);
    V center={155-102*c,44+17*std::sin(2*a),101+31*s};
    V forward=unit({102*s,34*std::cos(2*a),31*c});
    V side=unit(cross({0,0,1},forward)),up=cross(forward,side);
    // A little angle of attack, with roll lagging the turning impulse.
    float bank=.84f*std::cos(a-.22f)+.19f*std::sin(3*a)+tau*step(t,2.39f,3.54f);
    V lateral=side*std::cos(bank)+up*std::sin(bank),normal=cross(forward,lateral);
    // The tail notch, folded valley and lifted wing edges all belong to the
    // same ivory volume. The rounded section wraps under both wings.
    sculpted(m,cream,36,56,[&](V q) {
        float u=q.z,w=(std::sqrt(u*u+.0144f)-.12f)/.88717f;
        float y=21.5f*u;
        float x=6-26*w+21*q.y*std::sqrt((1-.84f*w)/(1+.82f*w));
        float crease=std::exp(-38*u*u);
        float z=(3.2f+2.1f*crease)*q.x+7*u*u-.22f*(27-x)*crease;
        return center+(forward*x+lateral*y+normal*z)*size;
    });
}

void firefly(Mesh& m,float t) {
    float size=gate(t,.05f,.47f,4.88f,5.32f);
    if(size<.025f)return;
    auto first=m.vertices.size();
    // A soft amber-green lantern under a little matte thorax. The wings
    // rotate around their roots, with their tips trailing each stroke.
    float pulse=.5f+.5f*std::sin(5.9f*t);
    sculpted(m,light,30,22,[&](V q) {
        float full=9.f+.70f*pulse+1.3f*q.y;
        return V{q.x*full,4+10.4f*q.y,q.z*full+1.4f*q.y*q.y};
    });
    m.ellipsoid({0,-3,1.2f},{8.1f,6.9f,7.6f},plum,{},24,16);
    float flap=24*t;
    for(int side:{-1,1}) {
        V tilt={.64f*std::sin(flap),.16f*side,side*(1.04f+.33f*std::cos(flap))};
        V root={side*3.4f,-4.5f,-1.25f};
        sculpted(m,cream,20,16,[&](V q){
            float chord=1-.25f*q.y;
            return root+rotate({5.8f*chord*q.x,9.8f*q.y-7.1f,
                                3.25f*chord*q.z+2.7f*q.y*q.y*std::sin(flap)},tilt);
        });
    }
    V body={161+81*std::sin(1.7f*t),53+25*std::cos(2.17f*t),85+12*std::sin(2.14f*t)};
    V turn={.24f*std::sin(3*t),.42f*std::sin(2.17f*t),.59f*std::cos(1.7f*t-.21f)};
    place(m,first,body,turn,size);
}

void umbrella(Mesh& m,float t,const SecretStage& s) {
    float open=gate(t,1.39f,2.07f,4.43f,5.15f);
    float size=gate(t,1.25f,1.65f,4.91f,5.36f);
    float snap=bump(t,1.88f,2.09f,2.33f)-.36f*bump(t,2.33f,2.48f,2.72f);
    float span=std::max(185.f,s.zx-97+.56f*s.zh+41);
    float radius=11+(.52f*span-11)*open+3.4f*snap,depth=32*open-3.5f*snap;
    float crown=10+19*(1-open);
    float reach=gate(t,1.5f,2.36f,4.61f,5.23f);
    V grip={136+12*reach,121-3*reach,12};
    float tilt=.08f*open;
    float shaft=89+std::max(0.f,86-s.zy+.5f*s.zh)*open;
    V turn={tilt,.07f*std::sin(2.44f*t),open*(.028f*std::sin(t*3)+.049f*snap)};
    V origin=grip-rotate({-18,shaft,0},turn)*size;
    float overhang=.5f*(span-213)*open;
    origin.x+=overhang*size;
    auto arch=[](float y2) {
        return (std::sqrt(1.12f)-std::sqrt(.12f+y2))/(std::sqrt(1.12f)-std::sqrt(.12f));
    };
    // Sparse ivory water beads disappear at the curved canopy.
    for(int i=0;i<8;++i) {
        float u=std::fmod(t*1.36f+i*.382f,1.f);
        float fall=.58f*u+.42f*u*u;
        float x=32+38*i-8*u+(s.zx-223)*(i/7.f),y=5+99*fall-std::max(0.f,86-s.zy+.5f*s.zh),z=origin.z+51*std::sin(1.43f*i);
        float dx=x-origin.x,dz=z-origin.z;
        float rho=std::sqrt(dx*dx+dz*dz)/std::max(.01f,size*radius);
        float stop=101;
        if(rho<1) {
            float y2=1-rho*rho;
            stop=origin.y+size*(depth*arch(y2)-crown*std::sqrt(y2))-tilt*dz;
        }
        float r=(i%2?3.5f:2.85f)*gate(t,0,.43f,3.47f,4.46f)*step(u,0,.11f)*(1-step(y,stop-6,stop));
        if(r>.13f)m.ellipsoid({x,y,z},V{.91f,1+.62f*u,.91f}*r,cream,{0,0,.1f},16,10);
    }
    if(size<.025f)return;
    auto first=m.vertices.size();
    // One plush dome with a rolled lip. Six soft lobes echo the hem of zy.
    constexpr Material sky{0x79bce8},ivory{0xfffaf0,1,Snow};
    const size_t panelStart=m.indices.size();
    sculpted(m,sky,64,34,[&](V q) {
        float h=q.z,r2=1-h*h;
        float lobes=r2*r2*r2*std::cos(6*std::atan2(q.y,q.x));
        float span=radius*(1+.017f*open*lobes);
        float y=depth*arch(h*h)+h*(crown+12*open*r2*r2)+3.8f*open*lobes;
        return V{q.y*span,y,q.x*span};
    });
    // Four ivory bands follow the meridians over the rolled lip to the
    // underside. Split only boundary vertices, keeping their smooth normals
    // but giving each side a solid colour in both the shader and OBJ.
    std::vector<uint32_t> seam(m.vertices.size()-first,0);
    for(size_t k=panelStart;k<m.indices.size();k+=3) {
        V p=m.vertices[m.indices[k]].p+m.vertices[m.indices[k+1]].p+m.vertices[m.indices[k+2]].p;
        int sector=int(std::floor(std::atan2(p.x,p.z)*64/tau)+64)%16;
        Material mat=sector>=5&&sector<11?ivory:sky;
        for(int j=0;j<3;++j) {
            auto& index=m.indices[k+j];
            auto& twin=seam[index-first];
            auto& v=m.vertices[index];
            if(!twin) {v.mat=mat;twin=1;}
            else if(v.mat.rgb!=mat.rgb) {
                if(twin==1)twin=m.add(v.p,v.n,mat);
                index=twin;
            }
        }
    }
    // The shaft unfolds about a fixed crook resting against Prune's flank.
    // A shallow hub and eight tension ribs support the rolled cloth.
    m.ellipsoid({0,-crown+.7f,0},{5.2f,4.8f,5.2f},plum,{},18,12);
    if(open>.025f) for(int j=0;j<8;++j){
        float angle=j*pi/4;
        V rim={std::sin(angle)*.79f*radius,depth*.47f+crown*.20f,std::cos(angle)*.79f*radius};
        m.rod({0,31,0},rim,1.25f*open,plum,10);
    }
    V delta=rotateY(rotateZ({-overhang,0,0},-turn.z),-turn.y);
    delta=rotateX(delta,-turn.x);
    std::vector<V> hook{{0,4,0},{0,31,0},V{0,shaft-18,0}+delta};
    for(int i=0;i<=16;++i) {
        float a=pi*i/16;
        hook.push_back(V{9*(std::cos(a)-1),shaft+9*std::sin(a),0}+delta);
    }
    m.tube(hook,3.6f,plum,14);
    m.ellipsoid(hook.back(),{4.55f,5.5f,4.55f},plum,{},16,10);
    place(m,first,origin,turn,size);
}
} // namespace

void sculptNature(sculpt::Mesh& out,int id,float t,sculpt::V mouth,const SecretStage& s) {
    if(!(t>0 && t<5.5f))return;
    switch(id) {
    case 5: leaf(out,t,s);break;
    case 6: bubble(out,t,mouth);break;
    case 8: paperPlane(out,t);break;
    case 9: firefly(out,t);break;
    case 12: umbrella(out,t,s);break;
    }
}
} // namespace prune
