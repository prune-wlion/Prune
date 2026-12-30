#include "model.h"
#include "lid_rig.h"
#include "motion.h"
#include <cmath>
#include <algorithm>

namespace prune {
namespace {
constexpr int slices=112, stacks=76, spokes=48, rings=8;
constexpr float pi=3.14159265f, r=.859f, h=1.f, taper=.122f;

// x²+z² = profile(y). Its analytic gradient also defines the eyelid surface.
float profile(float y) {
    float v=y/h, a=r*(1-taper*v);
    return a*a*(1-v*v);
}
Vertex point(float x, float y, float z, float eye=0) {
    float v=y/h, a=r*(1-taper*v);
    float ny=a/h * (r*taper*(1-v*v) + a*v);
    float inv=1/std::sqrt(x*x+ny*ny+z*z);
    return {x,y,z,x*inv,ny*inv,z*inv,eye};
}
void triangle(Mesh& m,int a,int b,int c) {
    for (int i:{a,b,c}) m.indices.push_back(static_cast<uint16_t>(i));
}
}

Mesh makeBody() {
    Mesh m;
    m.vertices.push_back(point(0,-h,0));
    for (int i=1;i<stacks;i++) {
        float y=h*std::sin(pi*(float(i)/stacks-.5f)), radius=std::sqrt(profile(y));
        for (int j=0;j<slices;j++) {
            float t=j*(2*pi/slices);
            m.vertices.push_back(point(radius*std::sin(t),y,radius*std::cos(t)));
        }
    }
    int top=int(m.vertices.size());
    m.vertices.push_back(point(0,h,0));
    for (int j=0;j<slices;j++) {
        int a=j+1, b=(j+1)%slices+1;
        triangle(m,0,b,a);
        for (int i=1;i<stacks-1;i++) {
            triangle(m,a,b,a+slices);
            triangle(m,b,b+slices,a+slices);
            a+=slices; b+=slices;
        }
        triangle(m,a,b,top);
    }
    return m;
}

Mesh makeOrb() {
    Mesh m;
    constexpr int lat=22, lon=36;
    auto add=[&](float x,float y,float z) {
        m.vertices.push_back({orbX+orbRadius*x,orbY+orbRadius*y,orbZ+orbRadius*z,x,y,z,2});
    };
    add(0,-1,0);
    for (int i=1;i<lat;i++) {
        float l=pi*(float(i)/lat-.5f);
        for (int j=0;j<lon;j++) {
            float t=j*(2*pi/lon);
            add(std::cos(l)*std::sin(t),std::sin(l),std::cos(l)*std::cos(t));
        }
    }
    int top=int(m.vertices.size());
    add(0,1,0);
    for (int j=0;j<lon;j++) {
        int a=1+j,b=1+(j+1)%lon;
        triangle(m,0,b,a);
        for (int i=1;i<lat-1;i++) {
            triangle(m,a,b,a+lon); triangle(m,b,b+lon,a+lon);
            a+=lon; b+=lon;
        }
        triangle(m,a,b,top);
    }
    return m;
}

Mesh makeEyes() {
    Mesh m;
    for (int e=0;e<2;e++) {
        int base=int(m.vertices.size());
        m.vertices.push_back({0,0,0,0,0,1,1});
        for (int i=1;i<=rings;i++) {
            for (int j=0;j<spokes;j++) {
                float t=j*(2*pi/spokes), d=float(i)/rings;
                m.vertices.push_back({d*std::cos(t),d*std::sin(t),0,0,0,1,1});
            }
        }
        for (int j=0;j<spokes;j++) {
            int a=base+j+1, b=base+(j+1)%spokes+1;
            triangle(m,base,a,b);
            for (int i=1;i<rings;i++) {
                triangle(m,a,a+spokes,b); triangle(m,b,a+spokes,b+spokes);
                a+=spokes; b+=spokes;
            }
        }
    }
    return m;
}

void shapeEyes(Mesh &eyes,const Pose &p) {shapeEyes(eyes,p,{});}
void shapeEyes(Mesh &eyes,const Pose &p,const FaceRig& rig) {
    static const Mesh discs=makeEyes();
    for (int e=0;e<2;e++) {
        int count=1+rings*spokes;
        float cx=(e?.205f:-.205f)+p.gazeX*.047f, cy=.161f+p.gazeY*.037f;
        float w=.103f*p.eyeWide, b=.158f*std::max(.067f,p.eyeOpen);
        for (int i=e*count;i<(e+1)*count;i++) {
            const auto& uv=discs.vertices[i];
            float u=uv.x,v=uv.y, d=std::max(0.f,1-u*u-v*v);
            float x=cx+w*u;
            // Closed lids follow a gentle arc. Taper the ends and keep the
            // central span thick enough to read on a small high-DPI desktop.
            float curvature=.013f*(1-p.eyeOpen)+.073f*p.curl;
            float y=cy+b*v*(1-.19f*u*u*std::abs(p.curl))+curvature*(u*u-.30f);
            if(rig.weight>0)rig.deform(false,e,u,v,p,x,y);
            float z=std::sqrt(profile(y)-x*x);
            auto a=point(x,y,z,1);
            // Very low, smoothly domed caps. At the rim they follow the body.
            float dome=.015f*std::max(.12f,p.eyeOpen);
            a.x+=a.nx*(.002f+dome*d); a.y+=a.ny*(.002f+dome*d);
            a.z+=a.nz*(.002f+dome*d);
            a.nx+=2*dome*u/w; a.ny+=2*dome*v/b;
            eyes.vertices[i]=a;
        }
    }
}
}
