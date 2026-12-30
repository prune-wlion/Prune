#include "life_props.h"
#include "model.h"
#include <array>
#include <initializer_list>
#include <iterator>

namespace prune {
const char* propName(int item) {
    static constexpr const char* names[]={
        "小风车","纸船","线团","铜铃","书本","放大镜","沙漏","积木","陀螺","花朵",
        "小鼓","木槌","贝壳","纸鹤","枫叶","许愿星","叠杯","信封","小灯","礼盒","绿球"};
    static_assert(std::size(names)==lifePropCount+1);
    return item>=0&&item<=lifePropCount?names[item]:"";
}

namespace {
using namespace sculpt;
using Solid=sculpt::Mesh;
constexpr Material cream{0xffefd8,1,Snow},porcelain{0xfdf8f7,1,Snow},
    honey{0xf6c579,1,Satin},wood{0xd79068},plum{0x71325f},blue{0x6799c9},
    rose{0xea8794},peach{0xffadb2},mint{0x7fc6b3},leaf{0x8daf64},
    saffron{0xffdc86,1,Glow},coral{0xdf596e};

// Rotate a complete part about its local origin. The same basis acts on
// positions and normals, including when several parts share a hinge.
void place(Solid& m,size_t first,V c,V angles) {
    const V x=rotate({1,0,0},angles),y=rotate({0,1,0},angles),z=rotate({0,0,1},angles);
    auto turn=[&](V v){return x*v.x+y*v.y+z*v.z;};
    for(size_t i=first;i<m.vertices.size();++i) {
        auto& v=m.vertices[i];v.p=c+turn(v.p);v.n=turn(v.n);
    }
}

template<class Shape>
void form(Solid& m,Material ink,int cols,int rows,Shape map) {
    const auto first=m.vertices.size(),start=m.indices.size();
    m.ellipsoid({},{1,1,1},ink,{},cols,rows);
    for(size_t i=first;i<m.vertices.size();++i) {
        auto& v=m.vertices[i];v.p=map(v.p);v.n={};
    }
    for(size_t i=start;i<m.indices.size();i+=3) {
        auto& a=m.vertices[m.indices[i]];
        auto& b=m.vertices[m.indices[i+1]];
        auto& c=m.vertices[m.indices[i+2]];
        const V n=cross(b.p-a.p,c.p-a.p);
        a.n=a.n+n;b.n=b.n+n;c.n=c.n+n;
    }
    for(size_t i=first;i<m.vertices.size();++i)m.vertices[i].n=unit(m.vertices[i].n);
}

// Rounded rectangular volumes from a sphere. A smooth norm avoids hard
// specular seams at the corners, including the spine of the book.
void block(Solid& m,V c,V r,Material ink,V turn={}) {
    const size_t first=m.vertices.size();
    m.ellipsoid({},{1,1,1},ink,{},24,14);
    for(size_t i=first;i<m.vertices.size();++i) {
        auto& v=m.vertices[i];
        auto q=v.p;
        auto eighth=[](float a){a*=a;a*=a;return a*a;};
        const float f=1/std::sqrt(std::sqrt(std::sqrt(eighth(q.x)+eighth(q.y)+eighth(q.z))));
        auto grad=[](float a){const float b=a*a;return b*b*b*a;};
        v.p={f*r.x*q.x,f*r.y*q.y,f*r.z*q.z};
        v.n=unit({grad(q.x)/r.x,grad(q.y)/r.y,grad(q.z)/r.z});
    }
    place(m,first,c,turn);
}

struct Ring {float y,r;};
void lathe(Solid& m,Material ink,std::initializer_list<Ring> outline,int n=28) {
    // The profile runs from the upper axis to the lower axis, including
    // an optional undercut. One shared vertex closes each pole.
    const Ring* profile=outline.begin();
    const int last=int(outline.size())-1;
    const auto top=m.add({0,profile[0].y,0},{0,-1,0},ink);
    for(int j=1;j<last;++j){
        const float dy=profile[j+1].y-profile[j-1].y;
        const float dr=profile[j+1].r-profile[j-1].r;
        for(int i=0;i<n;++i){
            const float a=tau*i/n,x=std::cos(a),z=std::sin(a);
            const auto k=m.add({profile[j].r*x,profile[j].y,profile[j].r*z},
                               unit({dy*x,-dr,dy*z}),ink);
            const auto next=i+1==n?k+1-n:k+1;
            if(j==1)m.tri(top,k,next);
            else m.quad(k-n,k,next,next-n);
        }
    }
    const auto end=m.add({0,profile[last].y,0},{0,1,0},ink);
    for(int i=0;i<n;++i)m.tri(end-n+i,end,end-n+(i+1)%n);
}

void ring(Solid& m,V c,float r,float tube,Material ink,V rot={}) {
    constexpr int steps=28,lanes=10;
    const auto base=uint32_t(m.vertices.size());
    for(int i=0;i<steps;i++){
        const float a=tau*i/steps;const V radial={std::cos(a),std::sin(a),0};
        for(int j=0;j<lanes;j++){
            const float b=tau*j/lanes;
            const V n=radial*std::cos(b)+V{0,0,std::sin(b)};
            m.add(radial*r+n*tube,n,ink);
            const int u=i*lanes,v=((i+1)%steps)*lanes,h=(j+1)%lanes;
            m.quad(base+u+j,base+v+j,base+v+h,base+u+h);
        }
    }
    place(m,base,c,rot);
}

// Paper is a folded solid. All three cut edges have their own normals.
void facet(Solid& m,V a,V b,V c,Material ink,float half=1.1f) {
    V normal=unit(cross(b-a,c-a)),off=normal*half;
    const V p[]={a,b,c};
    const auto first=uint32_t(m.vertices.size());
    for(int s:{1,-1})for(auto v:p)m.add(v+off*s,normal*float(s),ink);
    m.tri(first,first+1,first+2);m.tri(first+5,first+4,first+3);
    for(int i=0;i<3;i++){
        V u=p[i],v=p[(i+1)%3],n=unit(cross(v-u,normal));
        auto k=m.add(u+off,n,ink);
        m.add(u-off,n,ink);m.add(v-off,n,ink);m.add(v+off,n,ink);
        m.quad(k,k+1,k+2,k+3);
    }
}

void star(Solid& m,V c,float r,float depth,Material ink){
    // Five inflated lobes with rounded points, drawn as one closed shell.
    form(m,ink,60,14,[&](V q){
        float a=std::atan2(q.y,q.x)+.5f*pi;
        float v=std::cos(5*a),f=.79f+(.216f*v+.025f*(2*v*v-1))*(1-q.z*q.z);
        return c+V{q.x*r*f,q.y*r*f,q.z*depth};
    });
}

// The case, base or handle defines a fixed support frame. Only secondary
// parts move. The contact envelope starts at the actor's first touch, not
// at the start of every animation clip. A smaller impulse follows the first.
struct Press {
    float t,u;
    float pressure(float lag=0)const {
        return bump(u-lag,.44f,.505f,.61f)+.56f*bump(u-lag,.605f,.66f,.79f);
    }
    float swing(float lag=0)const {
        const auto wave=[](float a){
            if(a<=0)return 0.f;
            return 1.87f*std::sin(26*a)*std::exp(-7.4f*a);
        };
        float a=u-lag;
        return (wave(a-.47f)+.54f*wave(a-.635f))*gate(a,.47f,.50f,.79f,.91f);
    }
    float open()const {return gate(u,.425f,.63f,.735f,.98f);}
    // One integral turn, with a brief acceleration followed by a long coast.
    float turn()const {
        float a=std::clamp((u-.448f)/.548f,0.f,1.f),b=1-a;
        return tau*(1-b*b*b*b*(1+4*a));
    }
};
constexpr Material brass{0xd18f56,1,Satin},clay{0xc65f53},paper{0xfff4de},
    teal{0x418992},indigo{0x424e7d};
void bead(Solid& m,V at,float r,Material dye) {
    m.ellipsoid(at,{r,r,r},dye,{},14,10);
}
void band(Solid& m,float y,float r,float thickness,Material dye){
    ring(m,{0,y,0},r,thickness,dye,{pi*.5f,0,0});
}
void windmill(Solid& m,Press p){
    const V axle={-5,-12,1};
    const V foot={13,43,-9};
    m.rod(axle+V{0,0,-10},foot,4.4f,wood,16);
    m.rod({9,30,-9},foot,6,teal,16);bead(m,foot,6,teal);
    m.rod(axle+V{0,0,-14},axle+V{0,0,12},6,brass,16);
    const Material blades[]={rose,honey,mint,blue};
    for(int i=0;i<4;++i){
        auto first=m.vertices.size();
        // A cupped, twisted blade with a rolled free edge.
        form(m,blades[i],20,18,[](V q){
            float a=(q.z+1)*.5f,w=q.x*(.25f+.95f*a);
            return V{2+35*a,16*w-13*a,4*q.y+13*w*a+10*w*w};
        });
        place(m,first,axle,{0,0,i*pi*.5f+.28f+p.turn()});
    }
    m.ellipsoid(axle+V{0,0,8},{9,9,6},cream);
    bead(m,axle+V{0,0,12},4,brass);
    place(m,0,{},{-.13f,-.26f,0});
}

void boat(Solid& m,Press p){
    // Closed chine, keel and a separate inset deck seat the mast.
    form(m,blue,36,22,[](V q){
        return V{49*q.x,22+16*q.y-16*q.x*q.x,26*q.z*(1-.36f*q.y)};
    });
    m.ellipsoid({0,10,0},{42,6,23},teal);
    for(float side:{-1.f,1.f}){
        std::vector<V> lip;
        for(int i=0;i<=24;++i){
            float a=pi*i/24.f;
            lip.push_back({48*std::cos(a),6+5*std::sin(a),19*side*std::sin(a)});
        }
        m.tube(lip,3.5f,mint,10);
    }
    m.rod({-9,-46,0},{-9,13,0},3.2f,wood);
    bead(m,{-9,-46,0},3.3f,honey);
    // The pennant unfurls about the mast before the sail fills.
    auto flag=m.vertices.size();
    facet(m,{0,0,0},{0,12,0},{22,7,3},coral,2.2f);
    place(m,flag,{-9,-46,0},{0,-.92f+.88f*p.open(),0});
    for(float side:{-1.f,1.f}){
        float height=side<0?34:42;
        form(m,side<0?honey:porcelain,20,20,[&](V q){
            float a=.5f*(q.z+1),b=(1-a*a);
            float x=(side<0?30:42)*(.48f*(1-a)+.49f*q.x*b);
            return V{-9+side*x,8-height*a,side*5*q.y+(.16f+.36f*p.open()+.23f*p.swing())*x*b};
        });
    }
    place(m,0,{},{-.25f,.32f,0});
}

void yarn(Solid& m,Press p){
    constexpr Material wool{0xc65b81,1,Plush},thread{0xf597a1,1,Plush};
    m.ellipsoid({},{39,41,39},wool,{},32,20);
    // Two crossing bundles. Tuck every end into the wool. Keep the ground
    // tangent spherical even as the trailing strand bends behind the ball.
    for(int g=0;g<2;++g)for(int k=-2;k<=2;++k){
        float x=k*8.8f+(g?10:-10);
        std::vector<V> wrap;
        for(int j=0;j<=24;++j){
            float a=(j-12)*.138f;
            float r=std::sqrt(39*39-x*x)-7*step(std::abs(a),1.08f,1.58f);
            V v=rotateZ(rotateY({x,r*std::sin(a),r*std::cos(a)},g?.34f:-.34f),g?-.77f:.69f);
            if(g)v=v*.936f;
            wrap.push_back(v);
        }
        m.tube(wrap,3.75f,g?Material{0xe27a96,1,Plush}:thread,8);
    }
    std::vector<V> tail;
    for(int i=0;i<=22;++i){
        float a=i/22.f;
        tail.push_back({20+30*a,26+10*a+3*std::sin(pi*a)-11*a*a*std::max(0.f,p.swing(.047f)),
                        14+11*std::sin(tau*a)+6*a*p.swing(.039f)});
    }
    m.tube(tail,3.6f,thread);bead(m,tail.back(),3.6f,thread);
}

void bell(Solid& m,Press p){
    ring(m,{0,-35,0},10,4,brass);
    lathe(m,honey,{{-29,0},{-29,8},{-26,15},{-20,21},{-12,25},{5,27},
        {14,30},{21,37},{25,38},{27,36},{25,32},{16,27},{-7,22},{-15,16},{-18,0}});
    band(m,20,34,3.25f,brass);band(m,-17,22,2.4f,cream);
    // The clapper pivots inside the crown and passes behind the rim.
    // The inside of the skirt limits the bob to about 17 units of travel.
    float angle=.433f*std::tanh(1.8f*p.swing(.026f));
    V pivot={0,-14,0},clapper=pivot+rotateZ({0,41,0},angle);
    m.rod(pivot,clapper,3.6f,brass);bead(m,clapper,10,plum);
    place(m,0,{},{.45f,-.06f,0});
}

void book(Solid& m,Press p){
    // Two convex page blocks, exposed lower edges, and a sewn spine.
    m.rod({0,-32,-8},{0,32,-8},7.2f,indigo);
    for(float s:{-1.f,1.f}){
        auto first=m.vertices.size();
        block(m,{s*23,0,-7},{23.5f,34,4.8f},indigo);
        block(m,{s*22,0,2},{21,31,7.8f},paper);
        block(m,{s*22,0,1},{21.4f,31.5f,1.4f},honey);
        if(s<0)block(m,{-28,-14,10},{4.5f,18,1.8f},coral);
        place(m,first,{0,0,-5},{0,-s*.29f,0});
    }
    // A small leaf junction is uncovered as the sheet lifts.
    for(float s:{-1.f,1.f})
        m.ellipsoid({17+s*4,-2,10.75f},{4.8f,9,2},s>0?teal:mint,{0,-.29f,.57f*s});
    auto first=m.vertices.size();
    block(m,{20,0,0},{20,30,1.45f},porcelain);
    for(size_t i=first;i<m.vertices.size();++i){
        auto& v=m.vertices[i];float a=v.p.x/40;
        v.p.z+=(5+5*p.open())*std::sin(a*pi);
        v.n.x-=v.n.z*(5+5*p.open())*pi/40*std::cos(a*pi);
        v.n=unit(v.n);
    }
    place(m,first,{0,0,5},{0,-.31f-1.36f*p.open(),0});
    place(m,0,{},{.36f,.22f,0});
}

void glass(Solid& m,Press p){
    const V c={-10,-10,0},grip={36,36,0};
    m.rod({6,6,0},grip,8.2f,indigo,20);bead(m,grip,8.2f,indigo);
    m.rod({11,11,0},{19,19,0},9.2f,brass,20);
    auto head=m.vertices.size();
    ring(m,{0,0,-3},28,5.8f,teal);
    float focus=8*p.open();
    ring(m,{0,0,3},28,4.2f,indigo);
    ring(m,{0,0,6+focus*.5f},28,3.6f,teal);
    ring(m,{0,0,7+focus},28,4.7f,honey);
    m.ellipsoid({0,0,5+focus},{25.5f,25.5f,10},{0xb4e7ee,1,Glass},{},32,18);
    // Hinge through the collar. The handle and its resting end stay fixed.
    const V pivot={12,12,0},tilt={-.11f*p.swing(),.12f*p.swing(),0};
    place(m,head,pivot+rotate(c-pivot,tilt),tilt);
    place(m,0,{},{-.13f,.42f,0});
}


void hourglass(Solid& m,Press p){
    for(float s:{-1.f,1.f}){
        m.rod({0,s*35,0},{0,s*44,0},34,indigo,32);
        band(m,s*35,29,3,honey);
        m.rod({30*s,-36,0},{30*s,36,0},3,brass);
    }
    // The glass is a cutaway to keep falling sand readable at 16px.
    // Cone height cubed is proportional to volume. A level sand surface
    // descends above the funnel while a conical pile grows from below.
    float u=step(p.t,0,14),stream=1.5f+1.35f*p.pressure(.04f);
    float upper=29*std::cbrt(.94f-.88f*u),lower=29*std::cbrt(.06f+.88f*u);
    lathe(m,honey,{{-upper,0},{-upper,.76f*upper},{-1,2},{2,stream},
        {34-lower,stream},{35-lower,3},{35,.76f*lower},{35,0}});
    for(float s:{-1.f,1.f}) {
        std::vector<V> rim;
        for(int j=-12;j<=12;j++){
            float a=j/12.f;
            rim.push_back({s*(4+22*std::pow(std::abs(a),1.24f)),36*a,0});
        }
        m.tube(rim,2.15f,{0x98bbce},8);
        // Rear half of the chamber touches both the waist and the frame.
        auto first=m.vertices.size();
        form(m,{0xb3ddef,1,Glass},20,18,[](V q){
            float a=(q.z+1)*.5f,w=3+23*a;
            return V{w*q.x,36*a,-w*.45f+w*.47f*q.y};
        });
        if(s<0)place(m,first,{},{0,0,pi});
    }
    place(m,0,{},{-.18f,-.25f,0});
}

void cube(Solid& m,Press p){
    block(m,{},{34,34,34},blue);
    ring(m,{0,0,33},23,3,teal);
    star(m,{0,0,37-4*p.pressure()},23,7,cream);
    m.ellipsoid({-34,0,0},{4,16,16},honey);
    place(m,0,{},{-.34f,.54f,0});
}

void top(Solid& m,Press p){
    lathe(m,rose,{{-22,0},{-21,16},{-15,33},{-8,40},{-3,42},{3,39},{20,18},
                  {32,7},{40,4},{44,0}});
    m.rod({0,-41,0},{0,-19,0},6.5f,brass,16);bead(m,{0,-38,0},10,honey);
    band(m,-4,40,4,cream);band(m,27,11,2.8f,brass);
    for(int i=0;i<6;i++){
        float a=tau*i/6;
        bead(m,{32*std::cos(a),9,32*std::sin(a)},5,peach);
    }
    // Rotation about the actual spindle with the foot planted.
    const float spin=std::remainder(5*p.turn(),tau)+5.2f*(1-std::exp(-p.t*.83f));
    place(m,0,{},{0,spin,0});place(m,0,{},{-.245f,0,0});
}

void bloom(Solid& m,Press p){
    lathe(m,clay,{{19,0},{18,21},{20,23},{41,18},{45,15},{45,0}});
    band(m,20,22,3.5f,honey);
    m.ellipsoid({0,18,0},{20,5,20},plum);
    V stem={0,19,0},bud={-2+5*p.swing(.04f),-16,1};
    m.tube({stem,{4,5,0},bud},3.8f,leaf);
    m.ellipsoid({-11,8,1},{17,8,6},leaf,{0,0,.36f});
    m.ellipsoid({15,5,-1},{17,8,6},mint,{0,0,-.47f});
    auto first=m.vertices.size();
    for(int i=0;i<6;++i){
        float a=i*pi/3;
        float r=18+3*p.open();
        m.ellipsoid({r*std::cos(a),r*std::sin(a),0},{16,11,10},
                    i%2?rose:peach,{0,.54f-.48f*p.open(),a},16,10);
    }
    bead(m,{0,0,7},13,honey);
    place(m,first,bud,{-.12f+.29f*p.swing(.06f),.19f,.11f*p.swing()});
    place(m,0,{},{-.16f,.09f,0});
}

void drum(Solid& m,Press p){
    lathe(m,rose,{{-18,0},{-18,34},{-26,37},{-23,39},{25,39},{29,34},{29,0}});
    for(float y:{-26.f,27.f})band(m,y,39,4,honey);
    // Fixed tension ring, moving membrane centre, independent of the shell.
    const float dip=p.pressure()+.24f*p.swing(.02f);
    form(m,paper,36,18,[&](V q){
        float r=q.x*q.x+q.z*q.z;
        return V{38*q.x,-26+q.y*3+8*(1-r)*(1-r)*dip,38*q.z};
    });
    for(int i=0;i<16;++i){
        float a=tau*i/16,b=tau*(i+1)/16;
        float y=i%2?26:-26;
        m.rod({41*std::cos(a),y,41*std::sin(a)},{41*std::cos(b),-y,41*std::sin(b)},2.3f,cream);
    }
    place(m,0,{},{-.48f,.14f,0});
}

void mallet(Solid& m,Press p){
    m.rod({0,-22,0},{0,40,0},6.5f,wood,16);
    m.rod({0,13,0},{0,40,0},8,teal,16);bead(m,{0,40,0},8,teal);
    m.rod({-30,-18,0},{30,-18,0},17,honey,24);
    for(float s:{-1.f,1.f}) {
        m.rod({s*22,-18,0},{s*29,-18,0},19,brass,24);
        float depth=9-(s>0?2.7f*p.pressure():0);
        float radius=20*std::sqrt(9/depth);
        m.ellipsoid({s*(26+depth*.67f),-18,0},{depth,radius,radius},rose,{},24,16);
    }
    place(m,0,{},{-.12f,-.48f,.54f});
}

void shell(Solid& m,Press p){
    {
        auto start=m.vertices.size();
        form(m,peach,40,24,[](V q){
            float a=std::atan2(q.x,1.6f-q.y),rib=std::cos(25*a);
            return V{q.x*39*(1-.25f*q.y)*(1+.043f*rib),30*(q.y-1)*(1+.04f*rib),
                     q.z*7+2*rib*(1-q.y)+9*q.x*q.x};
        });
        place(m,start,{0,19,-19},{-.71f+.73f*p.open(),0,0});
    }
    m.rod({-12,18,-18},{12,18,-18},6,coral);
    form(m,rose,36,20,[](V q){
        float r=1+.067f*std::cos(12*std::atan2(q.x,q.z));
        return V{40*q.x*r,27+14*q.y,5+34*q.z*r};
    });
    m.ellipsoid({0,22,5},{34,9,27},cream);bead(m,{0,14,14},14,{0xffecd9,1,Satin});
    place(m,0,{},{-.1f,-.19f,0});
}

void crane(Solid& m,Press p){
    const V chest={17,3,0},tail={-21,1,0},keel={-2,27,0},neck={29,-28,0};
    for(float s:{-1.f,1.f}){
        V fold={-4,12,s*15},tip={-46,-12,0};
        facet(m,tip,tail,fold,rose,2);
        facet(m,tail,keel,fold,peach,2);
        facet(m,chest,fold,keel,coral,2);
        facet(m,chest,tail,fold,cream,2);
        facet(m,fold,chest,neck,cream,2);
        facet(m,fold,neck,{7,0,0},porcelain,2);
        // Rigid paper facets share the same hinge, then flex in sympathy.
        float a=.72f+.3f*p.swing(.045f);
        V wing={-22-13*s,4-45*std::sin(a),s*(11+45*std::cos(a))};
        facet(m,wing,tail,fold,s>0?blue:rose,2);
        facet(m,wing,fold,chest,s>0?cream:peach,2);
        facet(m,wing,tail,chest,s>0?cream:rose,2);
    }
    facet(m,neck,{25,-13,1},{46,-19,0},honey,2);
    place(m,0,{0,9,0},{-.32f,-.20f,0});
}


void maple(Solid& m,Press p){
    // Each fold springs back later towards the tip. Bend the whole blade
    // about the stalk without moving the hand socket or detaching a rib.
    m.tube({{1,7,0},{0,24,0},{-7,45,-1}},3.6f,wood);
    bead(m,{-7,45,-1},3.6f,wood);
    for(int j=-2;j<=2;++j){
        float h=33-4.5f*std::abs(j),lag=.015f*std::abs(j);
        const auto start=m.vertices.size();
        auto surface=[&](V q){
            float k=1-.19f*q.z-.38f*q.z*q.z,a=(q.z+1)*.5f;
            float curl=(11+10*p.swing(lag))*a*a;
            return V{15*q.x*k,-2*h*a+3*q.x*q.x,5*q.y*k+curl-9*q.x*q.x};
        };
        form(m,j==0?Material{0xeb8745}:std::abs(j)==1?Material{0xe97743}:clay,20,18,surface);
        std::vector<V> rib;
        for(int i=0;i<=14;++i){
            float z=-.92f+i*.112f;
            rib.push_back(surface({0,std::sqrt(1-z*z),z})+V{0,0,-.5f});
        }
        m.tube(rib,j==0?1.85f:1.4f,honey,8);
        place(m,start,{0,15,-2.f*std::abs(j)},{.13f*p.swing(lag),0,j*.77f});
    }
    place(m,0,{},{.1f,-.36f,-.12f});
}

void wish(Solid& m,Press p){
    // The cotton shell draws in at the centre. A delayed pulse travels
    // through the five tips while the two feet remain planted.
    star(m,{},49,23,{0xf9be59,1,Plush});
    for(auto& v:m.vertices){
        float loose=1-step(v.p.y,8,26),r=std::hypot(v.p.x,v.p.y);
        float squeeze=p.swing(.073f*r/50.f)*loose;
        float scale=1+.085f*squeeze;
        v.p.x*=scale;v.p.y*=scale;v.p.z*=1-.18f*squeeze;
        v.n=unit({v.n.x/scale,v.n.y/scale,v.n.z/(1-.18f*squeeze)});

    }
    // A piping cord runs along the true equator of the compressed shell.
    std::vector<V> stitch;
    for(int j=0;j<=60;j++)stitch.push_back(m.vertices[2+6*60+(j%60)].p);
    m.tube(stitch,1.65f,honey,8);
    place(m,0,{},{-.08f,-.32f,0});
}

void cups(Solid& m,Press p){
    // Deep interiors. Each smaller cup rests inside the one beneath it.
    for(int i=0;i<3;i++){
        const auto first=m.vertices.size();
        const Material colors[]={rose,cream,blue};
        float r=35-5*i;
        lathe(m,colors[i],{{13,0},{13,r-11},{10,r-8},{-17,r-4},{-19,r-3},{-19,r},
            {-17,r+1},{-14,r+1},{-12,r},{15,r-5},{18,r-9},{18,0}});
        float tilt=i*.068f*p.swing(.033f*i);
        V socket={0,41.f-i*20,0};
        V rotation={.045f*i*p.swing(.028f*i),0,tilt};
        place(m,first,socket-rotate({0,18,0},rotation),rotation);
    }
    place(m,0,{},{-.32f,.16f,0});
}

void envelope(Solid& m,Press p){
    // Both front folds are attached to the pocket. The seal travels with
    // the flap and the card slides only after its top edge clears the flap.
    block(m,{0,7,-6},{43,29,4.8f},cream);
    const V a={-43,-21,5},b={43,-21,5},c={-43,35,5},d={43,35,5};
    block(m,{0,19,4},{42,16,4},peach);
    for(float s:{-1.f,1.f})block(m,{s*41,8,0},{3,27,6},cream);
    facet(m,a,c,{10,9,9},paper,2.8f);
    facet(m,b,d,{-10,9,9},cream,2.8f);
    facet(m,c,d,{0,0,9},porcelain,2.8f);
    float slide=gate(p.u,.52f,.67f,.71f,.87f);
    block(m,{0,2-26*slide,1.5f},{37,22,2.1f},blue);
    star(m,{0,-11-26*slide,3},8,2,honey);
    auto first=m.vertices.size();
    facet(m,{-42,0,0},{42,0,0},{0,35,8},peach,2.6f);
    m.ellipsoid({0,26,10},{9,9,4},coral,{},16,10);
    place(m,first,{0,-21,7},{1.51f*p.open(),0,0});
    place(m,0,{},{.17f,.35f,0});
}

void lamp(Solid& m,Press p){
    // The bail swings around two pins. Neither the frame nor the base
    // rocks when the bail bounces. The light is local to the globe.
    auto first=m.vertices.size();std::vector<V> bail;
    for(int i=0;i<=20;i++){
        float a=pi*i/20;
        bail.push_back({24*std::cos(a),-30*std::sin(a),0});
    }
    m.tube(bail,3,brass);
    place(m,first,{0,-18,0},{.7f*p.swing(),0,0});
    auto globe=m.vertices.size();
    m.ellipsoid({0,7,0},{27,31,27},saffron,{},28,18);
    float light=gate(p.u,.465f,.54f,.76f,.96f);
    for(auto i=globe;i<m.vertices.size();++i){
        auto& v=m.vertices[i];float k=step(v.n.z,.4f,1.f);
        unsigned warm=unsigned(37*k+light*(47+18*k));
        v.mat.rgb=0xff9650+warm*256+warm;
    }
    lathe(m,indigo,{{-30,0},{-29,10},{-25,17},{-18,31},{-15,33},{-12,30},{-12,0}});
    lathe(m,indigo,{{28,0},{28,24},{31,29},{39,28},{43,22},{43,0}});
    for(float s:{-1.f,1.f}){
        bead(m,{24*s,-18,0},5,brass);
        m.tube({{27*s,-16,0},{31*s,2,0},{30*s,20,0},{22*s,32,0}},3,brass);
    }
    band(m,33,27,2.5f,honey);
    place(m,0,{},{-.13f,.36f,0});
}

void presentBox(Solid& m,Press p){
    // Hollow box and a rigid lid hinged at its back edge. The surprise
    // is secured to the floor by a spring, delayed until the lid opens.
    block(m,{0,37,0},{35,6,28},teal);
    for(float s:{-1.f,1.f}){
        block(m,{s*30,14,0},{5,25,28},teal);
        block(m,{0,14,s*24},{34,25,5},mint);
        block(m,{0,14,s*25},{7.5f,25.5f,5},cream);
    }
    auto first=m.vertices.size();
    block(m,{0,-7,30},{38,7,32},blue);
    block(m,{0,-7,30},{8.4f,7.8f,33},cream);
    for(float s:{-1.f,1.f}){
        auto start=m.vertices.size();
        ring(m,{},9,3.5f,rose);
        place(m,start,{s*11,-21,30},{0,.13f,-s*.49f});
    }
    bead(m,{0,-17,30},7.4f,coral);
    place(m,first,{0,-10,-28},{.74f*p.open(),0,0});
    float up=gate(p.u,.54f,.665f,.74f,.88f);
    float cap=10-28*up-3*p.swing(.085f);
    std::vector<V> coil;
    for(int i=0;i<=48;++i){
        float a=i/48.f;
        coil.push_back({5*std::sin(4*tau*a),33+(cap-33)*a,8+5*std::cos(4*tau*a)});
    }
    m.tube(coil,1.7f,brass,8);
    star(m,{0,cap,9},16,7,honey);
    place(m,0,{0,2,0},{-.16f,.38f,0});
}

void orb(Solid& m) {
    static const auto sphere=makeOrb();
    for(const auto& v:sphere.vertices){
        const V n={v.nx,-v.ny,v.nz};
        m.add(n*50,n,{0x95b113,1,Lime});
    }
    m.indices.assign(sphere.indices.begin(),sphere.indices.end());
}
}

void sculptLifeProp(sculpt::Mesh& m,int item,float t,float phase){
    m.clear();
    using Model=void(*)(Solid&,Press);
    constexpr Model models[]={windmill,boat,yarn,bell,book,glass,hourglass,cube,top,bloom,
                             drum,mallet,shell,crane,maple,wish,cups,envelope,lamp,presentBox};
    static_assert(std::size(models)==lifePropCount);
    if(item>=0&&item<lifePropCount)models[item](m,{t,std::clamp(phase,0.f,1.f)});
    if(item==lifePropCount)orb(m);
}

LifePropContact lifePropContact(int item,float,float){
    // Each model moves relative to a rigid handle, hinge or base. Derive
    // the exact supporting vertex once from that same post-camera mesh.
    // Keep the grip inside the tool's handle instead of chasing highlights.
    static const auto table=[](){
        std::array<LifePropContact,lifePropCount+1> data{};
        const sculpt::V sockets[]={
            {13,36,-10},{-36,13,13},{-36,8,12},{0,-39,-19},{-29,24,14},
            {28,32,-15},{-29,0,-7},{-41,6,3},{0,-36,10},{-19,28,5},
            {-39,7,-2},{-15,23,4},{-26,24,14},{-6,18,7},{-1,38,2},
            {-24,32,4},{-31,11,0},{-32,17,19},{-27,4,12},{-31,15,12},{-50,0,0}};
        static_assert(std::size(sockets)==data.size());
        Solid m;
        for(int i=0;i<=lifePropCount;++i){
            sculptLifeProp(m,i,0,0);
            auto& c=data[i];
            auto distance=[&](const auto& v){V d=v.p-sockets[i];return dot(d,d);};
            c.grip=std::min_element(m.vertices.begin(),m.vertices.end(),
                [&](const auto& a,const auto& b){return distance(a)<distance(b);})->p;
            c.bottom=std::max_element(m.vertices.begin(),m.vertices.end(),
                [](const auto& a,const auto& b){return a.p.y<b.p.y;})->p;
        }
        return data;
    }();
    return item<0||item>lifePropCount?LifePropContact{}:table[item];
}
} // namespace prune

