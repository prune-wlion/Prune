#pragma once
#include "world_types.h"
#include <cmath>

namespace prune::world {
constexpr float radian=.0174532925199433f;
inline float anchorDepth(int i){
    return i==Shelf?-152.f:i==Bed?-111.f:i==Plant?-50.f:i==Desk?168.f:i==Chest?170.f:i==Lamp?164.f:0.f;
}
inline float baseHeight(int id){return id==Bed?178.f:412.f;}
// Independent azimuth and elevation, horizontal orthographic at rest.
// Keep in sync with the physical lens in renderer.cpp and nest.hlsli.
struct NestCamera {
    float c,d,p,k,cy,sy;
    explicit NestCamera(const State& s):c(std::cos(s.yaw)),d(std::sin(s.yaw)){
        float t=std::clamp(std::max(std::abs(s.yaw),s.pitch)/.610865f,0.f,1.f);
        float u=t*t*(3-2*t);
        cy=std::cos(s.pitch);sy=std::sin(s.pitch);p=u/1750;
        // Fit the vertices of the open-sided box, including the front plinth.
        float span=216;
        for(float x:{-216.f,216.f})for(float z:{-216.f,216.f})for(float y:{-216.f,216.f}){
            float zz=c*z-d*x;
            span=std::max(span,std::max(std::abs(c*x+d*z),std::abs(cy*y+sy*zz))/(1-p*(cy*zz-sy*y)));
        }
        k=216/span;
    }
    Point project(float x,float y,float z)const{
        x-=216;y-=216;
        float zz=c*z-d*x,m=k/(1-p*(cy*zz-sy*y));
        return {216+m*(c*x+d*z),216+m*(cy*y+sy*zz)};
    }
    bool beam(float x,float y)const{
        auto close=[&](Point a,Point b){
            float dx=b.x-a.x,dy=b.y-a.y,r=std::hypot(dx,dy);
            if(r<35)return false;
            float t=((x-a.x)*dx+(y-a.y)*dy)/(r*r);
            return t>=0&&t<=1&&std::hypot(x-a.x-t*dx,y-a.y-t*dy)<=16;
        };
        float side=d>0?424:8;
        // Only a visible upper wall rail can start a move. Include the
        // fourth wall when viewed from behind, and both in a top-down view.
        const float headroom=.23f*(1-cy);
        return (c*cy+headroom>-.025f&&close(project(40,10,-205),project(392,10,-205)))||
               (-c*cy+headroom>-.025f&&close(project(40,10,207),project(392,10,207)))||
               close(project(side,10,-165),project(side,10,169))||
               close(project(40,422,-208),project(392,422,-208))||
               close(project(40,422,208),project(392,422,208));
    }
    // Intersect a screen ray with a plane parallel to the back wall.
    Point plane(float x,float y,float z)const{
        x=(x-216)/k;y=(y-216)/k;
        float d0=1-p*cy*c*z;
        float a=c-x*p*cy*d,b=-x*p*sy,ex=x*d0-d*z;
        float e=-sy*d-y*p*cy*d,f=cy-y*p*sy,ey=y*d0-sy*c*z;
        float det=a*f-b*e;
        // A view parallel to the requested plane has no unique intersection.
        if(std::abs(det)<.0001f)return {-10000,-10000};
        return {216+(ex*f-b*ey)/det,216+(a*ey-ex*e)/det};
    }
    Point floor(float x,float y)const{
        if(sy<.015f){
            if(std::abs(c)>.25f)return {plane(x,y,0).x,0};
            return {216,(x-216)/(k*d)};
        }
        x=(x-216)/k;y=(y-216)/k;
        float div=sy+y*p*cy;
        if(div<.001f)return {216,0};
        float z=(y*(1+p*sy*196)-cy*196)/div;
        float u=x*(1-p*(cy*z-sy*196));
        return {216+c*u-d*z,d*u+c*z};
    }
};
}
