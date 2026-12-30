#pragma once
#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace prune::sculpt {
// Mesh space is measured in hundredths of Prune's resting height.
// Positive axes point right, down, and towards the viewer, respectively.
constexpr float pi=3.14159265359f,tau=2*pi;
struct V{float x,y,z;};
inline V operator+(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline V operator-(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline V operator-(V a){return {-a.x,-a.y,-a.z};}
inline V operator*(V a,float s){return {a.x*s,a.y*s,a.z*s};}
inline V operator*(float s,V a){return a*s;}
inline V operator/(V a,float s){return a*(1/s);}
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float length(V a){return std::sqrt(dot(a,a));}
inline V unit(V a){float s=length(a);return s>1e-8f?a/s:V{0,0,1};}
inline V rotateX(V a,float r){float c=std::cos(r),s=std::sin(r);return {a.x,a.y*c-a.z*s,a.y*s+a.z*c};}
inline V rotateY(V a,float r){float c=std::cos(r),s=std::sin(r);return {a.x*c+a.z*s,a.y,a.z*c-a.x*s};}
inline V rotateZ(V a,float r){float c=std::cos(r),s=std::sin(r);return {a.x*c-a.y*s,a.y*c+a.x*s,a.z};}
inline V rotate(V a,V r){return rotateZ(rotateY(rotateX(a,r.x),r.y),r.z);}
inline float step(float t,float a,float b){float u=std::clamp((t-a)/(b-a),0.f,1.f);return u*u*(3-2*u);}
inline float gate(float t,float a,float b,float c,float d){return step(t,a,b)*(1-step(t,c,d));}
inline float bump(float t,float a,float b,float c){return gate(t,a,b,b,c);}
enum Finish{Matte,Snow,Satin,Glass,Glow,Ink,Metal,Lime,Plush,Contact,DoorPanel};
struct Material{uint32_t rgb;float alpha=1;Finish finish=Matte;};
struct Vertex{V p,n;Material mat;};
struct Mesh{
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    void clear(){vertices.clear();indices.clear();}
    uint32_t add(V p,V n,Material mat){
        auto idx=uint32_t(vertices.size());
        vertices.push_back({p,n,mat});return idx;
    }
    void tri(uint32_t a,uint32_t b,uint32_t c){
        indices.push_back(a);indices.push_back(b);indices.push_back(c);
    }
    void quad(uint32_t a,uint32_t b,uint32_t c,uint32_t d){
        tri(a,b,c);tri(c,d,a);
    }
    void ellipsoid(V center,V radii,Material mat,V angles={},int slices=20,int rings=12){
        if(mat.alpha<=0||radii.x<=0||radii.y<=0||radii.z<=0||slices<3||rings<2)return;
        V dir=rotate({0,0,1},angles);
        auto top=add(center+dir*radii.z,dir,mat),low=add(center-dir*radii.z,-dir,mat);
        for(int j=1;j<rings;++j){
            float b=pi*j/rings,z=std::cos(b),r=std::sin(b);
            for(int i=0;i<slices;++i){
                float a=tau*i/slices,x=r*std::cos(a),y=r*std::sin(a);
                V v={radii.x*x,radii.y*y,radii.z*z};
                V n=unit({x/radii.x,y/radii.y,z/radii.z});
                auto k=add(center+rotate(v,angles),rotate(n,angles),mat);
                auto next=i+1==slices?k+1-slices:k+1;
                if(j==1)tri(top,k,next);
                else quad(k-slices,k,next,next-slices);
                if(j==rings-1)tri(k,low,next);
            }
        }
    }
    // A parallel-transport frame prevents twists where an animated curve
    // crosses one of the coordinate axes. Separate cap normals keep rims crisp.
    void tube(const std::vector<V>& path,float radius,Material mat,int sides=10){
        if(radius<=0||mat.alpha<=0||sides<3||path.size()<2)return;
        V u{};
        uint32_t prev=0;
        for(size_t j=0;j<path.size();++j){
            auto a=path[j];
            V tangent=unit(path[std::min(j+1,path.size()-1)]-path[j?j-1:0]);
            if(!j||std::abs(dot(tangent,u))>.999f)
                u=unit(cross(tangent,std::abs(tangent.y)<.94f?V{0,1,0}:V{1,0,0}));
            else u=unit(u-tangent*dot(tangent,u));
            auto v=cross(tangent,u);
            auto start=uint32_t(vertices.size());
            for(int i=0;i<sides;++i){
                float r=tau*i/sides;
                V n=u*std::cos(r)+v*std::sin(r);
                add(a+n*radius,n,mat);
                int next=(i+1)%sides;
                if(j)quad(prev+i,prev+next,start+next,start+i);
            }
            if(!j||j+1==path.size()){
                auto n=j?tangent:-tangent;
                auto cap=add(a,n,mat);
                for(int i=0;i<sides;++i){
                    auto k=add(vertices[start+i].p,n,mat);
                    auto next=cap+1+(i+1)%sides;
                    if(j)tri(cap,k,next);else tri(cap,next,k);
                }
            }
            prev=start;
        }
    }
    void rod(V a,V b,float radius,Material mat,int sides=10){
        if(length(b-a)>.0001f)tube({a,b},radius,mat,sides);
    }
};
}
