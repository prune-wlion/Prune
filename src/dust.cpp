#include "dust.h"
#include "friends.h"
#include <algorithm>
#include <cmath>

namespace prune {
namespace {
using sculpt::V;
using sculpt::unit;
using sculpt::step;
using sculpt::gate;
using sculpt::bump;
constexpr auto& hits=PartnerGesture::strikes;

// Radial displacement and its directional derivative on a single closed
// surface. Broad lobes blend into each other without intersecting shells.
struct Billow {
    V axis;
    float height,spread;
};
struct Profile {
    float fourth=0;
    V gradient{};
    void merge(V d,const Billow& b) {
        const float u=1-(1-dot(d,b.axis))*b.spread;
        if(u<=0)return;
        const float value=b.height*u*u;
        // A fourth-power norm rounds the creases symmetrically. Each
        // direction has compact support and a zero derivative at its edge.
        const float cube=value*value*value;
        fourth+=value*cube;
        gradient=gradient+b.axis*(2*b.height*u*b.spread*cube);
    }
};

struct Cloud {
    Billow lobes[19];
    V axisX,axisY,axisZ;
    float weight;

    Cloud(float turn,float phase,float detail):weight(detail) {
        // A rolling asymmetric crown, with broader folds over the front and
        // back. The spacing and heights breathe independently during a turn.
        const V angle={.64f*std::sin(.77f*phase),.48f*std::cos(.65f*phase),turn};
        axisX=rotate({1,0,0},angle);
        axisY=rotate({0,1,0},angle);
        axisZ=cross(axisX,axisY);
        int i=0;
        for(int ring=0;ring<3;++ring) {
            const int count=ring==0?7:5;
            for(int j=0;j<count;++j,++i) {
                float a=sculpt::tau*j/count+.39f*ring;
                float cycle=phase+i*2.4f;
                float lon=a+.085f*std::cos(a*3.0f+.5f*phase)+.04f*std::sin(cycle);
                float lat=(ring==0?0.f:ring==1?.70f:-.70f)+.12f*std::cos(cycle*.86f);
                V dir={std::cos(lon)*std::cos(lat),std::sin(lon)*std::cos(lat),std::sin(lat)};
                float height=(ring==0?.49f:.43f)+.067f*std::sin(cycle);
                lobes[i]={dir,height,(ring==0?3.32f:2.91f)+.30f*std::cos(cycle)};
            }
        }
        lobes[17]={unit({.14f,-.10f,1}),.41f+.05f*std::sin(phase),2.80f};
        lobes[18]={unit({-.14f,.10f,-1}),.43f,2.79f};
    }

    V spin(V v)const { return axisX*v.x+axisY*v.y+axisZ*v.z; }

    void shape(sculpt::Vertex& v,V center,V radii)const {
        V d=v.p;
        Profile p;
        for(const auto& lobe:lobes)p.merge(d,lobe);
        float h=std::sqrt(std::sqrt(p.fourth));
        float radius=.955f+weight*(h-.285f);
        V q=spin(d)*radius;
        v.p=center+V{q.x*radii.x,q.y*radii.y,q.z*radii.z};
        // Remove the radial component of the derivative and apply the
        // inverse transpose of the squeeze, keeping the normals continuous.
        V slope=(p.gradient-d*dot(d,p.gradient))/std::max(h*h*h,1.e-7f);
        V normal=spin(d-slope*(weight/radius));
        v.n=unit({normal.x/radii.x,normal.y/radii.y,normal.z/radii.z});
        // Subtle occlusion only in the valleys. The Snow shader lights the rim.
        unsigned occlusion=unsigned(19*weight*(1-step(h,.12f,.34f))+.5f);
        v.mat.rgb=0xffffff-occlusion*0x010100-(occlusion/2);
    }
};

void cloud(sculpt::Mesh& out,V center,V radii,float turn,float phase,
           float opacity,float detail,int slices) {
    if(opacity<.006f)return;
    const auto first=out.vertices.size();
    out.ellipsoid({}, {1,1,1}, {0xffffff,opacity,sculpt::Snow}, {},slices,slices/2);
    Cloud cloud(turn,phase,detail);
    float bottom=167;
    for(size_t k=first;k<out.vertices.size();++k) {
        auto& v=out.vertices[k];
        cloud.shape(v,center,radii);
        bottom=std::max(bottom,v.p.y);
    }
    if(bottom>167){
        // Keep the crown's momentum instead of bouncing the whole cloud up
        // when a single lobe rolls onto the floor. Compress lower folds and
        // push a little volume sideways. Transform normals with the bend.
        float crush=std::min((bottom-167)*.72f,.30f*radii.y);
        float rise=bottom-167-crush;
        float depth=bottom-center.y;
        for(size_t k=first;k<out.vertices.size();++k){
            auto& v=out.vertices[k];
            V d=v.p-center;
            float u=std::max(0.f,d.y/depth);
            float widen=.24f*crush/depth;
            float spread=1+widen*u*u;
            float dy=1-2*crush*u/depth;
            float dx=2*widen*u/depth;
            float nx=v.n.x/spread,nz=v.n.z/spread;
            v.p=v.p+V{d.x*(spread-1),-rise-crush*u*u,d.z*(spread-1)};
            v.n=unit({nx,(v.n.y-dx*(d.x*nx+d.z*nz))/dy,nz});
        }
    }
}

// Break a few lobes free at contact, then a second group in the wake.
// The arcs alternate with the attacker. Each has a separate time of
// release, radius, direction and life so the gaps keep opening unevenly.
struct Arc {
    float delay,x,y,r,life,bend;
};
constexpr Arc spray[]={
    {.000f,  95,-51,15.0f,.67f, 13},
    {.016f,-104, 21,11.5f,.58f,-10},
    {.040f, -37,-91, 9.0f,.62f,-14},
    {.078f, 106, 18, 7.0f,.52f,  9},
    {.107f, -84,-59,13.0f,.69f, 15},
    {.155f,  24,-85,10.5f,.58f, 14},
    {.198f, -98,-18, 6.5f,.51f,-13},
    {.216f,  76,-73, 7.5f,.55f, -8},
    {.265f, 108, -9,12.0f,.54f, 10},
    {.291f, -49,-64, 8.5f,.48f, -9}
};

void scatter(sculpt::Mesh& out,int hit,float age) {
    if(age<=0||age>.88f)return;
    const bool early=hit<3,last=hit==10;
    const int count=early?4:last?10:7;
    const float side=hit%2?-1.f:1.f;
    for(int j=0;j<count;++j) {
        const Arc& a=spray[j];
        const float phase=hit*2.37f+j*3.73f;
        const float life=a.life*(early?.72f:1)+.027f*std::sin(phase);
        const float f=(age-a.delay)/life;
        if(f<=0||f>=1)continue;
        // Most of the separation happens in the first third of the flight.
        // Travel in depth as well as in projection, rolling off the crest
        // before the final unhurried rise and loss of volume.
        float u=1-(1-f)*(1-f)*(1-.46f*f);
        float arc=4*u*(1-u);
        float dx=side*(a.x+5*std::sin(phase*1.35f));
        float dy=a.y+9*std::cos(phase*.81f);
        const float reach=early?.62f:1;
        const float start=early?.15f:hit==3?.10f:last?.26f:.47f;
        float travel=reach*(start+(1-start)*u);
        float tilt=side*a.bend*arc*reach;
        V at={127+dx*travel-dy*.009f*tilt,
              (early?131.f:123.f)+dy*travel+dx*.009f*tilt-11*f*f,
              63+10*std::cos(phase+f*2.4f)+(j%2?-17.f:13.f)*arc};
        float scale=(early?.71f:last?1.1f:1)+.095f*std::sin(phase);
        float r=a.r*scale*(.13f+.87f*gate(f,0,.20f,.36f,1));
        float alpha=gate(f,0,.10f,.56f,1);
        float spin=phase+side*(2.1f*u+f*1.43f);
        cloud(out,at,{r*1.08f,r*(.80f+.19f*u),r*.92f},spin,
              phase+4.6f*f,alpha,.54f,26);
    }
}
}

void sculptDust(sculpt::Mesh& out,float t) {
    if(!(t>hits[0]-.025f&&t<hits[10]+.88f))return;
    for(int i=0;i<3;++i) {
        float age=t-hits[i];
        const float duration=i==2?.345f:.45f;
        if(age<-.025f||age>duration)continue;
        float side=i%2?-1:1;
        float f=age/duration;
        float alpha=gate(age,-.025f,.03f,.15f,duration);
        float r=(20+i*1.5f)*(.21f+.79f*gate(age,-.025f,.094f,.105f,duration));
        V at={126+side*f*13,(i==1?137.f:129.f)-25*f,62+4*f};
        cloud(out,at,{r*1.12f,r*(.76f+.21f*f),r*.91f},
              side*(1.92f*f+.41f*i),i+3*f,alpha,.84f,40);
    }

    // The fourth impact grows straight into the wrestling cloud. Its crown
    // rolls around two axes, squashes on contact, then recovers with a lift.
    float age=t-hits[3],end=t-hits[10];
    if(age>-.025f&&end<.52f) {
        float push=0,lean=0,loft=0;
        for(int i=4;i<=10;++i) {
            float dt=t-hits[i];
            float hit=bump(dt,-.06f,.038f,.19f);
            push+=hit;
            lean+=(i%2?-1:1)*hit;
            loft+=bump(dt,.041f,.164f,.29f);
        }
        float grow=step(age,-.025f,.34f),release=step(end,.045f,.52f);
        float size=(.08f+.92f*grow)*(1-.79f*release);
        float phase=age*4.43f;
        V at={126+grow*(6*std::sin(phase*2.48f)+5*lean),
              136-grow*(13-2.1f*push+4*loft)-27*release,62+4*std::sin(phase)};
        V radii={(64+8*push-4*loft)*size,(42-5*push+4*loft)*size,(34+4*push)*size};
        cloud(out,at,radii,age*3.18f+.14f*std::sin(phase*4),phase,
              step(age,-.025f,.047f)*(1-step(end,.055f,.52f)),1,80);
    }
    for(int i=0;i<11;++i)scatter(out,i,t-hits[i]);
}
} // namespace prune
