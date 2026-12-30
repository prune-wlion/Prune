#include "octopus.h"
#include "lid_rig.h"
#include "motion.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace prune {
namespace {
constexpr float pi=3.14159265358979f;
constexpr int around=152,rows=84;
constexpr int disks=40,layers=6;
constexpr int skin=2+around*(rows-1),eyeSize=1+disks*layers;
constexpr float rx=1.018f,rz=.930f,cy=-.08f;
struct V { float x,y,z; };
constexpr float sq(float a){return a*a;}
float clamp(float a){return std::clamp(a,0.f,1.f);}
float smooth(float a){a=clamp(a);return a*a*(3-2*a);}
Vertex vertex(V a,V b,int tag) {
    float f=1/std::sqrt(std::max(.000000001f,sq(b.x)+sq(b.y)+sq(b.z)));
    return {a.x,a.y,a.z,b.x*f,b.y*f,b.z*f,float(tag)};
}
// One smooth level set. The crown broadens into eight low folds at the hem.
// No internal caps or seams. The smooth minimum has continuous derivatives.
float join(float a,float b,float r){
    float x=std::max(0.f,r-std::abs(a-b));
    return std::min(a,b)-x*x/(4*r);
}
float field(float x,float y,float z) {
    x=std::abs(x);z=std::abs(z);
    float t=(y-cy)/(y>cy?1.f-cy:.765f);
    float crown=.91f*(std::sqrt(sq(x/rx)+sq(z/rz)+t*t)-1);
    float apron=.37f*(std::sqrt(sq((x-.367f)/.405f)+sq((y+.658f)/.342f)+sq((z-.718f)/.403f))-1);
    float side=.36f*(std::sqrt(sq((x-.914f)/.387f)+sq((y+.585f)/.329f)+sq((z-.300f)/.373f))-1);
    // Round the folds through both symmetry planes.
    if(x<.13f)apron=join(apron,.37f*(std::sqrt(sq((x+.367f)/.405f)+sq((y+.658f)/.342f)+sq((z-.718f)/.403f))-1),.132f);
    if(z<.13f)side=join(side,.36f*(std::sqrt(sq((x-.914f)/.387f)+sq((y+.585f)/.329f)+sq((z+.300f)/.373f))-1),.162f);
    return join(crown,join(apron,side,.164f),.225f);
}
Vertex surface(float theta,float lat) {
    V n={std::sin(theta)*std::sin(lat),std::cos(lat),std::cos(theta)*std::sin(lat)};
    auto sample=[&](float r){return V{r*n.x,-.266f+r*n.y,r*n.z};};
    float lo=0,hi=1.85f;
    for(int j=0;j<22;j++) {
        float r=.5f*(lo+hi);auto v=sample(r);
        if(field(v.x,v.y,v.z)<0)lo=r;else hi=r;
    }
    auto [x,y,z]=sample((lo+hi)*.5f);
    constexpr float h=.0012f;
    return vertex({x,y,z},{field(x+h,y,z)-field(x-h,y,z),
                            field(x,y+h,z)-field(x,y-h,z),
                            field(x,y,z+h)-field(x,y,z-h)},3);
}
void connect(Mesh& mesh,int base,int sides,int count,bool end) {
    auto tri=[&](int a,int b,int c){mesh.indices.push_back(uint16_t(a));mesh.indices.push_back(uint16_t(b));mesh.indices.push_back(uint16_t(c));};
    for(int i=0;i<sides;i++) {
        int a=base+1+i,b=base+1+(i+1)%sides;
        tri(base,a,b);
        for(int k=1;k<count;k++) {
            tri(a,a+sides,b);tri(a+sides,b+sides,b);
            a+=sides;b+=sides;
        }
        if(end) tri(a,base+1+sides*count,b);
    }
}
struct Base {
    std::array<Vertex,skin> v;
    std::array<float,skin> softness,foot;
    int firstFlex=0;
    std::vector<Vertex> combed;
    Base() {
        v[0]=surface(0,0);v[skin-1]=surface(0,pi);
        for(int j=1;j<rows;j++)for(int i=0;i<around;i++)
            v[1+(j-1)*around+i]=surface(2*pi*i/around,pi*j/rows);
        // Distribute samples along the underside, where a ray nearly tangent
        // to the hem gives a long, thin triangle. Project each relaxed point
        // back onto the same level set so no design detail is smoothed away.
        auto tmp=v;
        for(int pass=0;pass<13;pass++){
            for(int j=rows/2;j<rows-1;j++)for(int i=0;i<around;i++){
                int k=1+(j-1)*around+i;
                auto &a=v[k];auto &b=v[k-around];auto &c=v[k+around];
                auto &d=v[i?k-1:k+around-1];auto &e=v[i<around-1?k+1:k+1-around];
                float x=.24f*a.x+.19f*(b.x+c.x+d.x+e.x);
                float y=.24f*a.y+.19f*(b.y+c.y+d.y+e.y);
                float z=.24f*a.z+.19f*(b.z+c.z+d.z+e.z);
                constexpr float h=.001f;
                auto pt=vertex({x,y,z},{field(x+h,y,z)-field(x-h,y,z),
                                      field(x,y+h,z)-field(x,y-h,z),
                                      field(x,y,z+h)-field(x,y,z-h)},3);
                float f=field(x,y,z);
                pt.x-=f*pt.nx;pt.y-=f*pt.ny;pt.z-=f*pt.nz;
                tmp[k]=pt;
            }
            v=tmp;
        }
        // The wave is angular. Fade it out near the lower pole, where all
        // angles meet, so opposite phases never fold the underside.
        for(int i=0;i<skin;i++){
            float radial=std::sqrt(sq(v[i].x)+sq(v[i].z));
            softness[i]=smooth((-v[i].y-.08f)/.78f)*smooth(radial/.65f);
            foot[i]=softness[i]*smooth((-v[i].y-.24f)/.65f);
            // The undeformed crown is contiguous. Keep full rings for the
            // first row touched by either a rub, a tap or the travelling wave.
            if(!firstFlex&&i>0&&v[i].y<=.16f)firstFlex=1+((i-1)/around)*around;
        }
        combed.assign(v.begin(),v.begin()+firstFlex);
        for(int i=1;i<firstFlex;i++){
            auto& a=combed[i];
            float inv=1/std::sqrt(sq(a.nx)+sq(a.ny)+sq(a.nz));
            a.nx*=inv;a.ny*=inv;a.nz*=inv;
        }
    }
};
const Base& basis() {static Base b;return b;}
// Flex the two outer folds of the same closed skin. The small front and
// rear lobes retain their grip even when both outer folds are in the air.
void tap(Vertex& a,float amount,float contact) {
    const float side=a.x<0?-1.f:1.f;
    const float u=clamp((side*a.x-.49f)/.55f);
    const float v=clamp((.02f-a.y)/.82f);
    if(u==0||v==0||amount==0)return;
    const float x=smooth(u),y=smooth(v),w=x*y;
    const float dx=side*6*u*(1-u)*y/.55f,dy=-6*v*(1-v)*x/.82f;
    const float up=clamp(amount),press=clamp(-amount);
    // The pad reaches the surface early in the stroke, then spreads out.
    const float planted=smooth(press/.36f);
    const float out=side*(.034f*up+.063f*press+.017f*planted);
    const float rise=.316f*up-.125f*planted;
    const float spread=.037f*press+.035f*up;
    // The deformation is a weighted shear with soft expansion in depth.
    // Apply the inverse transpose of its Jacobian to the original normal.
    const float depth=1+spread*w;
    a.nz/=depth;
    const float tilt=(out*a.nx+rise*a.ny+spread*a.z*a.nz)/(1+out*dx+rise*dy);
    a.nx-=tilt*dx;a.ny-=tilt*dy;
    a.x+=out*w;a.y+=rise*w;a.z*=depth;
    if(press>0&&a.y<-.989f) {
        // Ease the pad into the floor. Its derivative stays positive so
        // the underside never folds back or degenerates into a flat cap.
        const float squash=std::exp((a.y+.989f)/.011f);
        a.y=-1+.011f*squash;
        a.ny/=squash;
    }
    if(planted&&contact!=0) {
        // Follow the local elastic surface, keeping the central feet still.
        const float s=clamp((side*a.x-.49f)/.435f);
        const float t=clamp((.02f-a.y)/.885f);
        const float shift=-2*std::clamp(contact,-.045f,.105f)*planted;
        const float xt=shift*smooth(t),ys=shift*smooth(s);
        a.y+=ys*smooth(t);
        a.ny/=1-ys*6*t*(1-t)/.885f;
        a.nx-=a.ny*xt*side*6*s*(1-s)/.435f;
    }
    const float inv=1/std::sqrt(sq(a.nx)+sq(a.ny)+sq(a.nz));
    a.nx*=inv;a.ny*=inv;a.nz*=inv;
}
void eyes(Vertex* o,const Pose& p,const FaceRig& rig) {
    float bend=std::clamp(p.curl,-1.f,1.f);
    float arc=std::abs(bend);
    float height=std::clamp(.163f*p.eyeOpen,.032f,.23f);
    float width=std::clamp(p.eyeWide,.76f,1.3f)*(.099f+.047f*arc);
    for(float side:{-1.f,1.f}) {
        auto point=[&](float u,float v) {
            // Morph the elliptical disc to a curved capsule. The arc is
            // symmetric in local u, so both lids always turn the same way.
            float t=u*(1+arc*.37f*(1-u*u));
            float x=side*.318f+.053f*p.gazeX+t*width;
            float radius=height*(1+.55f*arc*u*u);
            float y=.061f+.042f*p.gazeY+v*radius+bend*((bend<0?.104f:.064f)*t*t-.044f);
            // Only the caught expression pinches both eyes towards the centre.
            y+=.086f*side*t*p.irritation;
            if(rig.weight>0)rig.deform(true,side>0,u,v,p,x,y);
            float z=rz*std::sqrt(std::max(.001f,1-sq(x/rx)-sq((y-cy)/(1-cy))));
            *o++=vertex({x,y,z+.0065f},{x/sq(rx),(y-cy)/sq(1-cy),z/sq(rz)},5);
        };
        point(0,0);
        for(int k=1;k<=layers;k++)for(int i=0;i<disks;i++) {
            float a=2*pi*i/disks,r=float(k)/layers;
            point(r*std::cos(a),r*std::sin(a));
        }
    }
}
}
Mesh makeOctopus() {
    Mesh m;m.vertices.resize(skin+2*eyeSize);
    connect(m,0,around,rows-1,true);
    for(int j=0;j<2;j++) connect(m,skin+eyeSize*j,disks,layers,false);
    shapeOctopus(m,Pose{},0,0);
    return m;
}
void shapeOctopus(Mesh& mesh,const Pose& p,float time,float energy,float gait,float stride) {
    shapeOctopus(mesh,p,time,energy,gait,stride,{});
}
void shapeOctopus(Mesh& mesh,const Pose& p,float time,float energy,float gait,float stride,const FaceRig& rig) {
    const auto& rest=basis();
    const float strength=std::min(1.f,std::abs(gait));
    const float tapping=(1-strength)*(1-clamp(std::abs(p.rub)));
    struct Sector {float lift,drift,pulse,wave;};
    std::array<Sector,around> motion;
    for(int i=0;i<around;i++){
        float t=2*pi*i/around;
        // Opposite diagonal lobes brace while the other pair reach forward.
        // During stance, countertranslate against travel. A smooth lift starts
        // only on the recovery stroke, so at least one foot stays planted.
        const float phase=stride+1.65f*std::sin(2*t);
        float wave=std::cos(phase);
        float lift=.114f*strength*smooth((-wave-.035f)*1.05f);
        float drift=-.135f*gait*std::sin(phase)*(1+.36f*wave);
        float pulse=.012f*energy*std::sin(time*1.44f-3*t);
        motion[i]={lift,drift,pulse,wave};
    }
    std::copy_n(p.rub!=0?rest.combed.data():rest.v.data(),rest.firstFlex,mesh.vertices.begin());
    // Stream each ring contiguously instead of walking the mesh at
    // a 152-vertex stride for every angular sector.
    for(int row=rest.firstFlex;row<skin-1;row+=around){
        for(int i=0;i<around;i++){
            const int k=row+i;
            const auto& [lift,drift,pulse,wave]=motion[i];
            auto a=rest.v[k];float w=rest.softness[k];
            const float foot=rest.foot[k];
            a.x+=foot*drift+w*a.x*(pulse+.038f*p.lag);
            a.y+=foot*lift+w*(a.y+1)*(.102f*p.lag-pulse);
            a.z+=w*a.z*(pulse+.038f*p.lag-.03f*strength*wave);
            if(p.tapLeft!=0||p.tapRight!=0)
                tap(a,tapping*(a.x<0?p.tapLeft:p.tapRight),a.x<0?p.contactLeft:p.contactRight);
            if(p.rub!=0){
                // Bend a broad sector of the original hem. Two smooth shears
                // leave the far feet planted. Their inverse transposes keep
                // the normals continuous through the crown and both valleys.
                float side=p.rub<0?-1.f:1.f;
                float ax=clamp((a.x*side-.26f)/.78f);
                float ay=clamp((.16f-a.y)/.88f);
                float az=clamp((a.z+.54f)/.87f);
                float xx=smooth(ax),yy=smooth(ay),zz=smooth(az);
                float dx=side*6*ax*(1-ax)/.78f, dy=-6*ay*(1-ay)/.88f,dz=6*az*(1-az)/.87f;
                float push=.308f*p.dab;
                a.z+=push*xx*yy*zz;
                a.nz/=1+push*xx*yy*dz;
                a.nx-=push*dx*yy*zz*a.nz;
                a.ny-=push*xx*dy*zz*a.nz;
                az=clamp((a.z+.17f)/.70f);
                zz=smooth(az);dz=6*az*(1-az)/.70f;
                float raise=.387f*std::abs(p.rub);
                a.y+=raise*xx*yy*zz;
                a.ny/=1+raise*xx*dy*zz;
                a.nx-=raise*dx*yy*zz*a.ny;
                a.nz-=raise*xx*yy*dz*a.ny;
                float inv=1/std::sqrt(sq(a.nx)+sq(a.ny)+sq(a.nz));
                a.nx*=inv;a.ny*=inv;a.nz*=inv;
            }
            mesh.vertices[k]=a;
        }
    }
    mesh.vertices[skin-1]=rest.v[skin-1];
    eyes(mesh.vertices.data()+skin,p,rig);
}
} // namespace prune
