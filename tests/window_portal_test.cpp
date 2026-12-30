// Offscreen D3D11 readback. No screenshots or desktop windows.
#include "nest_camera.h"
#include "renderer.h"
#include <cassert>
#include <cmath>
#include <iostream>

using namespace prune;
using namespace prune::world;
namespace {
using sculpt::Mesh;
struct Pane {
    unsigned group;
    float x,y,sign;
    float z()const{return 214*sign;}
    sculpt::Material marker()const{return {(group<<24)|0x1ce34au,1,sculpt::Contact};}
    // Independent geometric oracle, in the physical opening plane. The
    // arch has a short flat crown and two small lower corner radii.
    bool contains(Point p)const{
        const float dx=std::abs(p.x-x),dy=std::abs(p.y-y);
        if(group==9)return dx*dx+dy*dy<=78*78;
        const float r=p.y<y?74.f:8.f;
        const float a=std::max(0.f,dx-76+r),b=std::max(0.f,dy-103.5f+r);
        return a*a+b*b<=r*r;
    }
};
constexpr Pane panes[]={{8,238,166.5f,-1},{9,216,151,1}};
struct View {
    State s;
    NestCamera camera;
    int size;
    static State angle(Pane p,float degrees,float elevation){
        State state;
        state.yaw=(p.group==8?degrees:std::copysign(180.f,degrees)-degrees)*radian;
        state.pitch=elevation*radian;
        return state;
    }
    View(Pane p,float turn,float elevation,int pixels):
        s(angle(p,turn,elevation)),camera(s),size(pixels){}
    const Frame& render(Renderer& renderer,const Mesh& objects)const{
        Mesh empty;
        return renderer.nest(empty,objects,empty,size,s.yaw,camera.k,nullptr,nullptr,1,s.pitch);
    }
    bool inPane(Pane p,int x,int y)const{
        // D3D coverage is multisampled. A pixel partly covered by a
        // triangle can legitimately straddle the aperture by half a pixel.
        const float scale=W/size;
        auto inside=[&](float a,float b){
            return p.contains(camera.plane((x+a)*scale,(y+b)*scale,p.z()));
        };
        return inside(.5f,.5f)||inside(0,0)||inside(0,1)||inside(1,0)||inside(1,1);
    }
};

// A solid wider than either window. Any missing, rectangular or screen-
// aligned mask leaks into transparent pixels with the room shell absent.
void aperture(Renderer& renderer,Pane p,int pixels){
    Mesh solid,lip;
    solid.ellipsoid({p.x,p.y,327*p.sign},{325,330,62},p.marker(),{},48,24);
    // The distant ellipsoid runs off the canvas at grazing angles. A second
    // volume just behind the glass still overlaps the projected opening.
    lip.ellipsoid({p.x,p.y,221*p.sign},{180,165,4},p.marker(),{},48,24);
    int views=0,covered=0,grazing=0;
    int side[3]{},top[2]{};
    for(float tilt:{0.f,26.f,70.f,89.9f,90.f})
    for(float turn:{0.f,-32.f,32.f,-78.f,78.f,89.9f,-89.9f,90.f,-90.f,90.1f,135.f,180.f}){
        View view(p,turn,tilt,pixels);
        const bool oblique=std::abs(turn)>=78||tilt>=70;
        const auto& f=view.render(renderer,oblique?lip:solid);
        assert(f.pixels&&f.width==pixels&&f.height==pixels);
        int count=0,leaked=0,missing=0,opacity=0;
        const bool broad=std::abs(turn)<=32&&tilt<=26;
        for(int y=0;y<pixels;++y)for(int x=0;x<pixels;++x){
            const int alpha=f.alpha(x,y);
            if(alpha){
                ++count;opacity+=alpha;
                if(!view.inPane(p,x,y))++leaked;
            }
            // Broadside projections must actually fill the visible middle
            // of the hole. An all-discard shader must never pass this test.
            if(broad&&alpha<240){
                const auto q=view.camera.plane((x+.5f)*W/pixels,(y+.5f)*H/pixels,p.z());
                if(p.contains({p.x+1.06f*(q.x-p.x),p.y+1.06f*(q.y-p.y)}))++missing;
            }
        }
        // With perspective the eye is still between the two windows at
        // 90 degrees. Its distance to the wall, not yaw alone, decides
        // when a pane is genuinely facing away from the viewer.
        const bool reversed=p.sign*view.camera.c*view.camera.cy>214*view.camera.p;
        if(leaked||missing||(reversed&&count))
            std::cerr<<"group "<<p.group<<" turn "<<turn<<" pitch "<<tilt<<" px "<<pixels
                     <<" visible "<<count<<" leaks "<<leaked<<" missing "<<missing<<std::endl;
        assert(!leaked&&!missing);
        if(reversed)assert(!count);
        if(broad)assert(count>4500);
        ++views;covered+=count;
        if(oblique)grazing+=count;
        if(!tilt&&turn>89&&turn<91)side[turn<90?0:turn==90?1:2]=opacity;
        if(!turn&&tilt>89)top[tilt==90]=opacity;
    }
    assert(grazing>0);
    auto continuous=[](int a,int b){
        return a>255*500&&std::abs(a-b)<.1f*a;
    };
    assert(continuous(side[0],side[1])&&continuous(side[1],side[2])&&continuous(top[0],top[1]));
    std::cout<<"PASS group "<<p.group<<", "<<pixels<<"px, "<<views<<" views, "
             <<covered<<" covered pixels ("<<grazing<<" oblique), none outside physical aperture\n";
}

Point centroid(const Frame& frame){
    double sumX=0,sumY=0,mass=0;
    for(int y=0;y<frame.height;++y)for(int x=0;x<frame.width;++x){
        const auto pixel=frame.pixels[frame.width*y+x];
        const int a=pixel>>24;
        if(!a)continue;
        if(a>240)assert(((pixel>>8)&255)>185&&((pixel>>16)&255)<70);
        sumX+=(x+.5)*a;sumY+=(y+.5)*a;mass+=a;
    }
    assert(mass>45*255);
    return {float(sumX/mass)*W/frame.width,float(sumY/mass)*H/frame.height};
}
void parallax(Renderer& renderer,Pane p,int pixels){
    for(float turn:{0.f,-18.f,18.f}){
        View view(p,turn,turn?8.f:0.f,pixels);
        auto sample=[&](float depth){
            Mesh marker;
            marker.ellipsoid({p.x,p.y,depth*p.sign},{10,10,10},p.marker(),{},40,20);
            auto seen=centroid(view.render(renderer,marker));
            auto expected=view.camera.project(p.x,p.y,depth*p.sign);
            assert(std::hypot(seen.x-expected.x,seen.y-expected.y)<.45f);
            return seen;
        };
        const auto nearPoint=sample(265),farPoint=sample(350);
        float shift=farPoint.x-nearPoint.x;
        if(turn==0)assert(std::abs(shift)<.15f);
        else{
            assert(shift*p.sign*(turn>0?1:-1)>13);
            assert(std::abs(farPoint.y-nearPoint.y)>4);
        }
        std::cout<<"group "<<p.group<<" turn "<<turn<<" shift "<<shift<<" logical units\n";
    }
}
void occlusion(Renderer& renderer,Pane p){
    View view(p,0,0,432);
    const auto q=view.camera.project(p.x,p.y,p.z());
    for(bool nearFirst:{false,true}){
        Mesh m;
        auto beam=[&]{
            m.ellipsoid({p.x,p.y,191*p.sign},{8,49,7},{0xec2259,1,sculpt::Contact});
        };
        if(nearFirst)beam();
        m.ellipsoid({p.x,p.y,295*p.sign},{43,43,31},p.marker());
        if(!nearFirst)beam();
        const auto& f=view.render(renderer,m);
        const int x=int(q.x),y=int(q.y);
        auto red=[&](int dx){return (f.pixels[(x+dx)+y*f.width]>>16)&255;};
        assert(f.alpha(x,y)==255&&red(0)>195);
        for(int dx:{-19,19})assert(f.alpha(x+dx,y)==255&&red(dx)<70);
    }
    std::cout<<"PASS interior beam occludes outside sphere in both submission orders\n";
}
void glass(Renderer& renderer,Pane p){
    View view(p,0,0,432);
    const auto q=view.camera.project(p.x,p.y,p.z());
    const int x=int(q.x),y=int(q.y);
    Mesh m;
    // In the room the translucent base colour is submitted before the
    // scenery. Its backing must not hide opaque geometry behind the glass.
    const unsigned wall=p.group==8?1:6;
    auto glassVertex=[&](float u,float v){
        return m.add({p.x+u,p.y+v,p.z()},{0,0,-p.sign},
                     {(wall<<24)|0xe82246u,.73f,sculpt::Contact});
    };
    const auto a=glassVertex(-44,-44),b=glassVertex(44,-44);
    const auto c=glassVertex(44,44),d=glassVertex(-44,44);
    m.quad(a,b,c,d);
    const int glassAlpha=view.render(renderer,m).alpha(x,y);
    assert(glassAlpha>=185&&glassAlpha<=187);
    m.ellipsoid({p.x,p.y,350*p.sign},{18,18,18},p.marker());
    const auto& f=view.render(renderer,m);
    assert(f.alpha(x,y)==255&&((f.pixels[x+y*f.width]>>8)&255)>200);
    // The same tagged object is invalid if it crosses inside the wall.
    m.clear();
    m.ellipsoid({p.x,p.y,180*p.sign},{18,18,18},p.marker());
    const auto& interior=view.render(renderer,m);
    for(int i=0;i<interior.height*interior.width;++i)assert(!interior.pixels[i]);
    std::cout<<"PASS sky seen through glass and exterior group excluded from interior\n";
}
void verify(bool software){
    Renderer renderer;renderer.init(software);
    std::cout<<(renderer.software()?"WARP":"hardware")<<" MSAA "<<renderer.samples()<<std::endl;
    for(auto pane:panes){
        for(int size:{432,648}){
            aperture(renderer,pane,size);parallax(renderer,pane,size);
        }
        occlusion(renderer,pane);glass(renderer,pane);
    }
}
}
int main(){
    verify(false);
    verify(true);
}
