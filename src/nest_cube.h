#pragma once
#include "nest_camera.h"
#include "nest_finish.h"
#include "edge_door.h"
#include "vine_model.h"
#include "sculpt.h"

namespace prune::world::cube {
using namespace sculpt;
using Mesh=sculpt::Mesh;
using Color=uint32_t;
constexpr float thresholdZ=36,foot=412,half=216;
constexpr float archRadius=57,archSpring=326;
struct Wood{ Color side, floor, beam, dark, bright, mat, band, quilt; };
inline Wood timber(const State& s){
    constexpr Wood themes[]={
        {0xebc9a4,0xd6a07d,0xbf835b,0x81514d,0xffdfaf,0xc497b6,0xf8dece,0xb187ac},
        {0xc5adc7,0xb58e91,0x916e85,0x634662,0xf3cfba,0xa18cb7,0xf4dcc7,0x937799},
        {0xd6cfaf,0xc39471,0x91634d,0x5f504a,0xf3d9aa,0x87aaa2,0xfde3c7,0x77a093}
    };
    Wood w=themes[s.prefs.theme];
    if(s.phase==Midnight||s.phase==Dusk){
        float f=s.phase==Midnight?.53f:.92f;
        for(auto a:{&w.side,&w.floor,&w.beam,&w.dark,&w.bright,&w.mat,&w.band,&w.quilt}){
            auto c=*a;
            *a=unsigned((c>>16)*f+12)<<16|unsigned(((c>>8)&255)*f+5)<<8|unsigned((c&255)*f+(s.phase==Midnight?37:9));
        }
    }
    return w;
}
inline void block(Mesh& m,V center,V halfExtent,float r,Color color){
    float a[]={halfExtent.x,halfExtent.y,halfExtent.z};
    r=std::min({r,a[0]*.97f,a[1]*.97f,a[2]*.97f});
    for(int axis=0;axis<3;++axis)for(int sign:{-1,1}){
        float p[3]={};p[axis]=sign*a[axis];
        auto at=[&](int i,int idx){return (i<3?-1:1)*(a[idx]-r*.5f*std::min(i,5-i));};
        for(int row=0;row<6;++row)for(int col=0;col<6;++col){
            int b=(axis+1)%3,d=(axis+2)%3;
            p[b]=at(row,b);p[d]=at(col,d);
            auto plateau=[&](int j){return std::clamp(p[j],r-a[j],a[j]-r);};
            V base{plateau(0),plateau(1),plateau(2)};
            V n=unit(V{p[0],p[1],p[2]}-base);
            auto k=m.add(center+base+n*r,n,{color});
            if(row&&col)m.quad(k-7,k-6,k,k-1);
        }
    }
}
inline void rug(Mesh& m,const State& s){
    auto w=timber(s);auto x=s.furniture[Rug].gx();
    // One continuous tufted surface, bound with two rows of stitching.
    // The narrow bands keep the scallops visible even at desktop scale.
    struct Row {float radius,h,ruffle;Color dye;};
    Row rows[]={{1,412,1,w.quilt},{1,410.3f,1,w.quilt},{.97f,409.7f,1,w.mat},
        {.91f,409.5f,.9f,w.mat},{.90f,409.4f,.9f,w.band},{.875f,409.25f,.9f,w.band},
        {.87f,409.4f,.9f,w.quilt},{.83f,409.4f,.4f,w.quilt},{.8f,409,.4f,w.mat},
        {.66f,408.55f,1,w.mat},{.62f,408.4f,1,w.band},{.5f,408.5f,.4f,w.band},{0,408.3f,0,w.band}};
    constexpr int n=180;
    for(int i=0;i<int(std::size(rows));++i)for(int j=0;j<n;++j){
        float a=tau*j/n;
        auto row=rows[i];
        float r=row.radius+.022f*row.ruffle*std::cos(18*a);
        V p{x+131*r*std::cos(a),row.h,4+101*r*std::sin(a)};
        float rim=i<2?1.f:.03f;
        auto k=m.add(p,unit({rim*std::cos(a),-1,rim*std::sin(a)}),{row.dye,1,Plush});
        auto l=j?k-1:k+n-1;
        if(i)m.quad(k-n,l-n,l,k);
    }
    for(int j=0;j<36;++j){
        float a=tau*j/36,r=.943f+.022f*std::cos(18*a);
        V o{x+131*r*std::cos(a),409.6f,4+101*r*std::sin(a)};
        m.ellipsoid(o,{j%2?1.18f:2.68f,.72f,j%2?3.7f:2.48f},{w.band,1,Plush},{0,-a,0},8,4);
    }
}
// Coordinates here run along the side wall. Positive relief comes into
// the room. Both the wall clock and the pendulum share its mounting plane.
inline void trim(Mesh& m,const State& s,bool moving,bool right,float impulse=0){
    const bool door=right==(doorFor(s).x>216);
    const float dir=right?-1.f:1.f;
    auto at=[&](float z,float y,float h){return V{(right?418:14)+dir*h,y,z};};
    auto w=timber(s);
    const Color gold=0xe3ab5f,stem=0x53654a,leaf=0x809d66,peach=0xdb8773,navy=0x52587b,ivory=0xffedcf;
    auto leafAt=[&](float z,float y,float h,float side,float r,Color col){
        m.ellipsoid(at(z+side*r*.6f,y+r*.39f,h),{r*.28f,r*.59f,r}, {col},{side*-.54f,-side*.23f,.23f},12,8);
    };
    constexpr float center=35,top=117;
    if(moving){
        if(door)return;
        auto hand=[&](float angle,float length,float depth,float radius,Color ink){
            m.rod(at(center,top,depth),at(center-dir*length*std::sin(angle),top-length*std::cos(angle),depth),radius,{ink},12);
        };
        hand((s.hour+s.minute/60.f)*pi/6,21,21,2.6f,navy);
        hand(s.minute*pi/30.f,32,23,1.85f,w.dark);
        m.ellipsoid(at(center,top,25),{4,4,4},{gold});
        float z=center+10*impulse+8*std::sin(float(std::fmod(s.time,3.4))*tau/1.7f);
        m.rod(at(center,159,6),at(z,195,6),1.5f,{gold});
        m.ellipsoid(at(z,193,7),{4,10,10},{gold,1,Satin});
        return;
    }
    // A short vine on both sides, tied to the beam rather than the wallpaper.
    std::vector<V> twine;
    for(int j=0;j<=20;++j){
        float z=186-8.1f*j,y=19+18*std::sin(j*pi/20);
        twine.push_back(at(z,y,11));
        if(j%2==0)leafAt(z,y+2,13,j%4?-1:1,10,j%4?leaf:stem);
    }
    m.tube(twine,1.8f,{stem},7);
    twine.clear();
    for(int j=0;j<10;++j){
        float z=166+6*std::sin(j*.8f),y=24+12*j;
        twine.push_back(at(z,y,10));
        leafAt(z,y,12,j%2?1:-1,13-j*.65f,j%3?leaf:stem);
    }
    m.tube(twine,1.7f,{stem},7);
    if(door){
        // A pair of brass hooks and a warm lamp over the doorway.
        block(m,at(36,211,4),{4,10,21},3,w.beam);
        m.rod(at(36,206,6),at(36,206,32),3,{w.beam});
        m.ellipsoid(at(36,225,32),{11,15,11},{0xffcd72,1,Glow});
        m.ellipsoid(at(36,213,32),{16,7,16},{w.beam});
        for(float h:{216.f,236.f})m.ellipsoid(at(36,h,32),{12,2,12},{gold});
        return;
    }
    // Turned walnut case, ivory dial, enamel weights and leaf-shaped finial.
    m.ellipsoid(at(center,top,6),{11,57,57},{w.dark},{},48,24);
    m.ellipsoid(at(center,top,12),{7,51,51},{gold},{},48,24);
    m.ellipsoid(at(center,top,15),{5,46,46},{ivory},{},48,24);
    for(int j=0;j<12;++j){
        float a=j*pi/6,r=j%3?1.55f:2.9f;
        m.ellipsoid(at(center+39*std::sin(a),top-39*std::cos(a),19),{1.5f,r,r},{j%3?w.beam:w.dark},{},12,6);
    }
    leafAt(36,54,10,1,14,leaf);leafAt(35,52,10,-1,11,stem);
    // A single supported shelf. The sail is a curved, two-sided patch.
    block(m,at(50,284,26),{28,6,107},5,w.beam);
    for(float u:{-21.f,119.f})m.rod(at(u,315,1),at(u,288,39),4,{w.dark});
    m.ellipsoid(at(106,262,28),{16,17,18},{peach});
    m.ellipsoid(at(106,252,28),{17,4,19},{0xffba97});
    for(int j=-2;j<=2;++j){
        float z=106+j*7.f,y=217+4.f*j*j;
        m.rod(at(106,251,28),at(z,y+6,28+j),1.5f,{stem});
        leafAt(z,y,28+j,j<0?-1:1,13,j%2?leaf:stem);
    }
    m.ellipsoid(at(15,267,29),{13,11,37},{navy});
    block(m,at(15,259,29),{13,2.3f,36},2,ivory);
    m.rod(at(15,259,29),at(15,209,29),1.7f,{w.dark});
    for(int sign:{-1,1}){
        for(int row=0;row<=10;++row)for(int i=0;i<=8;++i){
            float u=i/8.f,v=row/10.f;
            float z=15+sign*(3+u*v*(sign>0?25:30)),y=255-(1-v)*(sign>0?31:43);
            unsigned k=m.add(at(z,y,29+4*std::sin(pi*u)*v),unit(V{dir,0,.48f*(2*u-1)}),{sign>0?peach:ivory});
            if(row&&i)m.quad(k-10,k-9,k,k-1);
        }
    }
}
// Each primitive belongs to just one section, shared by both render passes.
inline void section(Mesh& m,size_t start,unsigned group){
    for(size_t i=start;i<m.vertices.size();++i)m.vertices[i].mat.rgb=(m.vertices[i].mat.rgb&0xffffffu)|(group<<24);
}
inline void lip(Mesh& m,const State& s){
    size_t start=m.vertices.size();
    const bool dark=s.phase==Midnight;
    const Color plum=dark?0x455847:0x4c7058,base=dark?0x526952:0x88a47a,
        silk=dark?0x849272:0xafbb86,inside=dark?0x736651:0xd8ac81;
    // Continuous concentric arcs and a gently rolled bevel, no butt joints.
    struct Bead {float inset,z,normal;Color pigment;};
    Bead beads[]={{0,202,-1,plum},{0,210,-.84f,plum},{1,212,-.58f,base},
        {2.6f,213,-.08f,base},{3.4f,213.2f,0,silk},{4.5f,213.2f,0,silk},
        {5.5f,213.2f,0,base},{11,213.1f,.05f,base},{13,212,.39f,base},
        {14.8f,210,.68f,inside},{16,206,1,plum},{16,201,1,plum}};
    constexpr int n=4*21;
    for(int j=0;j<int(sizeof(beads)/sizeof(Bead));++j){
        auto b=beads[j];
        for(int k=0;k<n;++k){
            int corner=k/21;
            float angle=(corner+(k%21)/20.f)*pi*.5f;
            V aim={std::cos(angle),std::sin(angle),0};
            V centre={(corner==0||corner==3)?404.f:28.f,corner<2?404.f:28.f,b.z};
            auto v=m.add(centre+aim*(28-b.inset),unit(aim*(-b.normal)+V{0,0,std::sqrt(1-b.normal*b.normal)}),{b.pigment});
            if(j){auto l=k?v-1:v+n-1;m.quad(l-n,v-n,v,l);}
        }
    }
    // Two real woody runners plaited into the rounded front reveal. At
    // either dock their centreline meets the stem at the leading stile.
    std::vector<V> paths[2];
    for(int i=0;i<4;++i){
        V c={(i==0||i==3)?404.f:28.f,i<2?404.f:28.f,0};
        for(int j=0;j<84;++j){
            float a=(i+std::min(1.f,j/12.f))*pi*.5f;
            V radial={std::cos(a),std::sin(a),0},tangent={-radial.y,radial.x,0};
            float f=tau*(i+j/84.f)*3;
            V axis=c+radial*20+tangent*(376.f*std::max(0,j-12)/72);
            for(int strand:{0,1}){
                float angle=f+pi*strand;
                paths[strand].push_back(axis+radial*(2.3f*std::cos(angle))+V{0,0,213.74f+.76f*std::sin(angle)});
            }
        }
    }
    for(int i:{0,1}){
        paths[i].push_back(paths[i].front());
        m.tube(paths[i],i?.98f:1.38f,{i?silk:plum},8);
    }
    section(m,start,4);
}
// Inside of the fourth wall. Its aperture goes through the full panel and
// has its own reveal. Nothing here is fixed to the camera or the window.
inline void gardenWall(Mesh& m,const State& s,bool moving,float drag=0){
    size_t start=m.vertices.size();
    const auto w=timber(s);
    const bool night=s.phase==Midnight;
    constexpr float cx=216,cy=151,r=78;
    const Color bronze=0xd19858,brass=0xffcf76,leaves=0x829962,stem=0x49664c;
    if(!moving){
        // Radial strips sweep the four straight edges, including exact corners.
        // The double round-over is lathed into the jamb.
        auto rim=[&](float x,float y){
            V a{x-cx,y-cy,0},d=unit(a),o{cx,cy,0};
            auto vertex=[&](float f,float z,V n,Color pigment,Finish finish=Matte){
                m.add(o+d*f+V{0,0,z},unit(n),{pigment,1,finish});
            };
            float len=length(a);
            vertex(len,216,{0,0,1},w.side);
            vertex(r,216,{0,0,1},w.beam);
            vertex(r,214,-d,w.floor);
            vertex(r,200,-d,w.beam);
            vertex(r+1,197,-d-V{0,0,1},w.bright);
            vertex(r+3,196,{0,0,-1},brass);
            vertex(r+6,196,{0,0,-1},w.floor);
            vertex(r+10,197,d-V{0,0,1},w.beam);
            vertex(r+12,201,d,w.dark);
            // Bake the broad skylight and soft contact at the edge of
            // the recess into the wall itself. It rotates with the boards.
            constexpr unsigned divisions=14, stride=9+divisions+1;
            for(unsigned i=0;i<=divisions;++i){
                float u=i/float(divisions),dist=r+12+(len-r-12)*u;
                float px=cx+d.x*dist,py=cy+d.y*dist;
                float cove=std::min({px,432-px,py,412-py});
                float shade=.29f*(1-step(cove,10,51))+.16f*(1-step(dist,90,104));
                shade+=.22f*gate(py,242,250,250.1f,278)*(1-step(std::abs(px-cx),91,121));
                float light=.45f*(1-step(dist,90,176));
                auto channel=[&](unsigned k){
                    float base=(w.side>>k)&255,glow=(w.bright>>k)&255,umber=(w.dark>>k)&255;
                    return unsigned((base+(glow-base)*light)*(1-shade)+umber*shade)<<k;
                };
                vertex(dist,203,{0,0,-1},channel(16)|channel(8)|channel(0),Contact);
            }
            const auto k=unsigned(m.vertices.size());
            if(k>start+stride)for(unsigned j=k-stride+1;j<k;++j)m.quad(j-stride-1,j-stride,j,j-1);
        };
        for(int j=0;j<=48;++j)rim(9*j,0);
        for(int j=1;j<=48;++j)rim(432,412*j/48.f);
        for(int j=1;j<=48;++j)rim(432-9*j,412);
        for(int j=1;j<=48;++j)rim(0,412-412*j/48.f);
        // A translucent sky admits a little of the desktop behind the room.
        for(int j=0;j<=80;++j){
            float u=std::cos(pi*j/80),dx=78.1f*std::sin(pi*j/80);
            float v=.5f+.5f*u;
            Color a=night?0x4d4982:s.phase==Dusk?0xb589ae:0xa4ccd2;
            Color b=night?0xb493ab:s.phase==Dusk?0xffcc92:0xffe4ad;
            Color sky=0;
            for(int c:{0,8,16})sky|=unsigned(((a>>c)&255)*(1-v)+((b>>c)&255)*v)<<c;
            auto k=m.add({cx-dx,cy+u*78.1f,214},{0,0,-1},{sky,.78f,Contact});
            m.add({cx+dx,cy+u*78.1f,214},{0,0,-1},{sky,.78f,Contact});
            if(j)m.quad(k-2,k-1,k+1,k);
        }
        block(m,{cx,cy,204},{2.45f,78.5f,3},2,w.beam);
        block(m,{cx,cy+12,204},{78,2.45f,3},2,w.beam);
        // Two bowed muntins beneath the crown, echoing a pair of leaves.
        for(float d:{-1.f,1.f}){
            std::vector<V> arc;
            for(int i=0;i<=20;++i){
                float u=i/20.f;
                arc.push_back({cx+d*63*u,cy+12-58*u-14*std::sin(pi*u),205});
            }
            m.tube(arc,2.05f,{w.beam},10);
        }
        block(m,{216,8,207},{215,8,9},4.6f,w.beam);
        for(float x:{7.f,425.f})block(m,{x,207,208},{7,205,8},4,w.beam);
        // Shallow wainscot leaves the toy basket and the lamp clear.
        finish::wainscot(m,s,{14,292,202},{1,0,0},{0,0,-1},404,12);
        block(m,{216,290,201},{202,4,2.7f},2.5f,w.beam);
        block(m,{216,286,201},{202,1.35f,3},1.25f,w.bright);
        block(m,{216,405,201},{202,7,2.5f},2,w.beam);
        block(m,{216,246,186},{106,5,17},4,w.beam);
        block(m,{216,241,186},{108,2,17.5f},1.9f,w.bright);
        for(float x:{133.f,296.f})m.rod({x,267,200},{x,250,175},3.2f,{w.dark});
        // A small pot, one new shoot, and an old trailing stem.
        m.ellipsoid({306,225,186},{15,14.75f,14},{0xc97971,1,Satin});
        m.ellipsoid({306,216,186},{15.8f,4.4f,14.8f},{0xffb39a});
        for(int j=-1;j<=1;++j){
            V v={306+14.f*j,187+8.f*j*j,186-j*3.f};
            m.rod({306,214,186},v,1.28f,{stem});
            m.ellipsoid(v,{7,15,5},{j==1?stem:leaves},{0,.15f,j*.65f},16,9);
        }
        // Edge-to-edge garland secured by three pins, not floating near the glass.
        for(float d:{-1.f,1.f}){
            std::vector<V> vine;
            for(int i=0;i<=40;++i){
                float u=i/40.f;
                V p={216+d*188*u,14+(d<0?26:21)*std::sin(pi*u),191+3*std::sin(2*pi*u)};
                vine.push_back(p);
                if(i%4==1){
                    float size=.93f+.2f*std::sin(i*.94f+d);
                    m.ellipsoid(p+V{4*d,6,-2},V{5.6f,10,3.3f}*size,{i%8==1?leaves:stem},
                                {.11f,0,-d*(.54f+.41f*std::sin(i*.6f))},12,8);
                }
            }
            m.tube(vine,1.65f,{stem});
            m.rod({216+188*d,14,201},{216+188*d,14,190},2.35f,{bronze});
        }
        m.rod({216,14,201},{216,14,190},2.35f,{bronze});
        m.rod({65,14,203},{65,14,173},3.6f,{w.beam});
    }else{
        const float t=float(std::fmod(s.time,40.0))*tau/40;
        std::vector<V> arc;
        for(int i=0;i<=21;++i){
            float u=i/21.f;
            V v={306+40*std::sin(std::min(1.f,u*2.4f)*pi*.5f)+u*(3*std::sin(11*t+u*6)+4*std::sin(u*8)),
                 212+66*u-12*std::sin(2*pi*u),183-4*u};
            v.x+=11*drag*u*u;
            arc.push_back(v);
            if(i%3==1)m.ellipsoid(v+V{i%2?5.f:-5.f,5,-1},{5,9,3},{i%2?leaves:stem},{0,0,(i%2?-.84f:.84f)+.14f*std::sin(t*11+u*6)},12,8);
        }
        m.tube(arc,1.24f,{stem},8);
        // Mobile on a real swivel. Short plum and long coral pendants lag its beam.
        float tilt=.09f*std::sin(8*t)+.16f*drag;
        V pivot={65+10*drag,58-1.12f*drag*drag,174};
        m.rod({65,14,174},pivot,1.2f,{bronze});
        V beam={32*std::cos(tilt),32*std::sin(tilt),5*std::sin(7*t)};
        m.rod(pivot-beam,pivot+beam,2.1f,{bronze});
        m.ellipsoid(pivot,{4,4,4},{brass,1,Satin});
        for(float d:{-1.f,1.f}){
            V pin=pivot+beam*.87f*d,drop=pin+V{9*drag+4*std::sin(8*t-d),37+6*d,0};
            m.rod(pin,drop,1.05f,{bronze});
            m.ellipsoid(drop,{9,10,9},{d<0?0x915278u:0xe48483u,1,Satin});
            m.ellipsoid(drop+V{4,-10,0},{4,7,3},{leaves},{0,0,.88f},12,8);
            m.ellipsoid(drop+V{0,11,0},{2.4f,2.8f,2.4f},{brass});
        }
    }
    section(m,start,6);
}
// A real 432-unit base. At zero yaw the user sees the front fascia only.
// During a turn the near wall is cut away, as in an open dollhouse.
inline void foundation(Mesh& m,const State& s){
    auto w=timber(s);
    const auto floorStart=m.vertices.size();
    block(m,{216,424,0},{216,8,216},6,w.beam);
    block(m,{216,416,0},{215,3,215},2.7f,w.dark);
    for(int row=0;row<10;++row){
        float z=-193.5f+43*row;
        float split=64.f+((row*137)%294);
        for(int j:{0,1}){
            float lo=j?split:1.f,hi=j?431.f:split;
            finish::plank(m,s,lo,hi,z,row,w.floor);
        }
    }
    section(m,floorStart,5);
    // The active side always has a continuous upper beam and outside stile.
    for(bool right:{false,true}){
    const auto start=m.vertices.size();
    const bool entryRight=doorFor(s).x>216;
    float x=right?425.f:7.f,face=right?417.f:15.f;
    bool door=right==entryRight;
    trim(m,s,false,right);
    finish::side(m,s,right,door);
    if(!door){
        block(m,{x,206,0},{7,206,216},4,w.side);
    }else{
        block(m,{x,133,0},{7,133,216},4,w.side);
        constexpr float lo=thresholdZ-archRadius,hi=thresholdZ+archRadius;
        block(m,{x,337,(-216+lo)/2},{7,75,(216+lo)/2},2,w.side);
        block(m,{x,337,(216+hi)/2},{7,75,(216-hi)/2},2,w.side);
        // The cut-out extends through the wall; the jamb has an inside surface.
        for(int i=0;i<=48;++i){
            float a=pi*i/48,z=thresholdZ+archRadius*std::cos(a),h=archSpring-archRadius*std::sin(a);
            V n{right?-1.f:1.f,0,0},edge{0,std::sin(a),-std::cos(a)};
            auto k=m.add({face,264,z},n,{finish::plaster(s,z,264,true),1,Contact});
            m.add({face,h,z},n,{finish::plaster(s,z,h,true),1,Contact});m.add({face,h,z},edge,{w.dark});
            m.add({2*x-face,h,z},edge,{w.dark});
            if(i){m.quad(k-4,k-3,k+1,k);m.quad(k-2,k-1,k+3,k+2);}
        }
        std::vector<V> rail{{face,411,hi}};
        for(int i=0;i<=28;++i)rail.push_back({face,archSpring-archRadius*std::sin(pi*i/28),thresholdZ+archRadius*std::cos(pi*i/28)});
        rail.push_back({face,411,lo});
        m.tube(rail,6,{w.beam},12);
        block(m,{face,410,thresholdZ},{11,2,62},1.9f,w.dark);
    }
    auto panels=[&](float a,float b,int count){
        finish::wainscot(m,s,{face+(right?-.58f:.58f),292,a},{0,0,1},{right?-1.f:1.f,0,0},b-a,count);
        block(m,{face,290,(a+b)/2},{3.45f,4,(b-a)/2},2.5f,w.beam);
        block(m,{face,286,(a+b)/2},{3.85f,1.3f,(b-a)/2},1.26f,w.bright);
        block(m,{face,406,(a+b)/2},{3,6,(b-a)/2},2,w.beam);
    };
    if(door){panels(-205,-21,6);panels(93,208,4);}
    else panels(-205,208,13);
    block(m,{x,8,0},{8,8,216},6,w.beam);
    block(m,{x,206,208},{8,206,8},5,w.beam);
    section(m,start,right?3:2);
    }
    auto rear=m.vertices.size();
    block(m,{216,8,-205},{215,8,10},5,w.beam);
    for(float x:{7.f,425.f})block(m,{x,206,-205},{7,206,11},4,w.beam);
    section(m,rear,1);
    gardenWall(m,s,false);
    lip(m,s);
}
// A turned arch with a continuous rolled edge. Only the relief and latch
// move with it. The pendant belongs to the front runner of the house.
inline void doorLeaf(Mesh& m,const State&,float yaw,V hinge,float widthScale=1,float heightScale=1,
                     bool zy=false){
    auto begin=m.vertices.size();
    Color base=zy?0xe48b9bu:0x76518fu,glaze=zy?0xf3a8adu:0x946eabu;
    Color shade=zy?0xad5865u:0x50315eu,rim=zy?0xffdbbeu:0xe9c4dfu;
    // x points out of the plane. The lower corners and crown share the
    // same contour at every bevel station.
    auto contour=[](float x,float inset){
        std::vector<V> p;
        float r=57-inset,b=8-inset;
        for(int i=0;i<=36;++i)p.push_back({x,326-r*std::sin(pi*i/36),57-r*std::cos(pi*i/36)});
        for(int j:{1,-1})for(int i=0;i<=6;++i){
            float a=(i+3*(1-j))*pi/12;
            p.push_back({x,402+b*std::sin(a),57+j*49+b*std::cos(a)});
        }
        p.push_back(p.front());
        return p;
    };
    auto flank=contour(-1.25f,0);
    for(size_t j=0;j<flank.size();++j){
        V p=flank[j],t=flank[j?j-1:flank.size()-2]-flank[(j+1)%(flank.size()-1)];
        V normal=unit({0,t.z,-t.y});
        auto a=m.add(p,normal,{shade});m.add({1.25f,p.y,p.z},normal,{shade});
        if(j)m.quad(a-2,a-1,a+1,a);
    }
    for(float face:{-1.f,1.f}){
        for(int i=0;i<=5;++i){
            float a=i*pi/10;
            auto edge=contour(face*(1.25f+2.25f*std::sin(a)),2.25f*(1-std::cos(a)));
            for(size_t j=0;j<edge.size();++j){
                V t=edge[j?j-1:edge.size()-2]-edge[(j+1)%(edge.size()-1)];
                V n=unit({0,t.z,-t.y})*std::cos(a)+V{face*std::sin(a),0,0};
                auto v=m.add(edge[j],n,{vine::pigment(shade,glaze,i*.2f)});
                if(i&&j)m.quad(v-edge.size()-1,v-edge.size(),v,v-1);
            }
        }
        auto center=m.add({face*3.5f,343,57},{face,0,0},{base});
        for(unsigned j=center-unsigned(flank.size());j+1<center;++j)m.tri(center,j,j+1);
        m.tube(contour(3.53f*face,6),1.18f,{rim,1,Satin},8);

        // A little cameo pressed into the door. The octopus has a single
        // scalloped surface. The plum carries its signature small leaf.
        auto plaque=m.vertices.size();
        if(zy){
            for(int j=0;j<=22;++j){
                float a=tau*.5f*j/22,sy=-std::cos(a),r=std::sin(a);
                for(int i=0;i<=48;++i){
                    float b=tau*i/48,dx=r*std::sin(b),dz=r*std::cos(b);
                    float lobes=step(sy,.03f,.84f)*std::cos(4*pi*dx);
                    V p={22*dx*(1+.22f*sy),18*sy+2.25f*lobes,5*dz};
                    auto k=m.add(p,unit({dx*.3f,sy*.35f,dz}),{0xffd5c5});
                    if(i&&j)m.quad(k-50,k-49,k,k-1);
                }
            }
            for(int j:{0,1,2})m.ellipsoid({9.f+j*3,-12.f+2.35f*j,3.f},{1.75f,1.5f,1.2f},{0xd07887},{},10,6);
        }else{
            m.ellipsoid({0,1,0},{18.5f,21,5},{0x532956},{0,0,-.105f},30,18);
            m.ellipsoid({5,-20,1},{9,4,2.8f},{0xb4cd87},{0,0,-.55f},16,8);
        }
        for(float d:{-1.f,1.f})m.ellipsoid({6.65f*d,-1,4.64f},{2.04f,3.65f,1.08f},
                {zy?0x69344du:0xffead2u},{},14,8);
        for(size_t i=plaque;i<m.vertices.size();++i){
            auto& v=m.vertices[i];
            v.p={face*(3.78f+v.p.z),345+v.p.y-6,57+v.p.x};
            v.n={face*v.n.z,v.n.y,v.n.x};
        }
        m.ellipsoid({face*3.6f,362,97},{1.25f,6.8f,6.8f},{shade},{},16,9);
        m.ellipsoid({face*7,362,97},{4.6f,4.9f,4.9f},{0xf4c47d,1,Satin},{},16,9);
    }
    for(size_t j=begin;j<m.vertices.size();++j){
        auto& v=m.vertices[j];
        // Scale about the bottom hinge, before rotating. Keep the latch
        // and the two faces on the same axis even on a very small door.
        V p=v.p;
        v.p=rotateY({p.x*widthScale,410+(p.y-410)*heightScale,p.z*widthScale},yaw)+hinge;
        v.n=rotateY(unit({v.n.x,v.n.y*widthScale/heightScale,v.n.z}),yaw);
    }
}
inline void entry(Mesh& m,const State& s,float open,bool zy=false,float growth=1,float weight=0){
    gardenWall(m,s,true,weight*std::cos(s.yaw));
    if(growth>0&&std::cos(s.yaw)*std::cos(s.pitch)>.987f){
        auto trimStart=m.vertices.size();
        for(auto& f:vine::garland(float(std::fmod(s.time,80.)),growth))vine::part(m,f);
        section(m,trimStart,7);
    }
    for(bool right:{false,true}){
        auto start=m.vertices.size();
        if(right==(doorFor(s).x>216)){
            const RoomDoor leaf(right?424.f:8.f);
            doorLeaf(m,s,leaf.dir*open*RoomDoor::turn,{leaf.hingeX,RoomDoor::bottom-410,RoomDoor::hingeZ},
                     RoomDoor::width/114,RoomDoor::rise/141,zy);
        }
        else trim(m,s,true,right,weight*std::sin(s.yaw));
        section(m,start,right?3:2);
    }
}

// The entrance is flush to the edge, in the YZ plane. The hinge stays
// on the work-area boundary. Only the actual leaf turns into desktop X.
inline void edgeDoor(Mesh& m,const State& s,const EdgeDoor& door,float boundary,float amount,float scale,bool zy=false){
    if(amount<=0||door.span<=0)return;
    const auto start=m.vertices.size();
    const float z=-door.span/scale-5,mid=410-.5f*door.rise/scale;
    doorLeaf(m,s,door.out*EdgeDoor::turn*amount,{boundary,0,z},
             door.span/(114*scale),door.rise/(141*scale),zy);
    for(auto j=start;j<m.vertices.size();++j){
        auto& p=m.vertices[j].p;
        const float k=EdgeDoor::lens((p.z-z)*scale/door.span);
        p.x=boundary+(p.x-boundary)*k;
        p.y=mid+(p.y-mid)*k;
    }
}

}
