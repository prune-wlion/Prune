#include "sculpt.h"

namespace prune {
namespace {
using namespace sculpt;
constexpr Material cream{0xfff0d7,1,Matte};
constexpr Material coral{0xf49ba1,1,Matte};
constexpr Material bolt{0xfff4ac,1,Glow};

// Each soft shape has a single skin, continuous around every cross-section
// and closed at both ends. Recover normals from the deformed surface so
// the light follows the bends and the rounded ends without a hard seam.
template<class Surface>
void skin(Mesh& mesh,int rows,int columns,Material material,Surface at) {
    const auto first=mesh.add(at(0,0),{},material);
    auto row=[=](int i){return first+1+(i-1)*columns;};
    for(int i=1;i<rows;++i) for(int j=0;j<columns;++j)
        mesh.add(at(pi*i/rows,tau*j/columns),{},material);
    const auto last=mesh.add(at(pi,0),{},material);
    auto point=[&](uint32_t index){return mesh.vertices[index].p;};
    auto ring=[&](int i,int j){return i<=0?first:i>=rows?last:row(i)+j;};
    V top{},bottom{};
    for(int i=1;i<rows;++i) for(int j=0;j<columns;++j) {
        const int next=(j+1)%columns;
        const auto a=row(i)+j,b=row(i)+next;
        V across=point(b)-point(row(i)+(j+columns-1)%columns);
        V along=point(ring(i+1,j))-point(ring(i-1,j));
        mesh.vertices[a].n=unit(cross(along,across));
        if(i==1) {
            mesh.tri(first,a,b);
            top=top+cross(point(a)-point(first),point(b)-point(first));
        } else mesh.quad(a-columns,a,b,b-columns);
        if(i==rows-1) {
            mesh.tri(last,b,a);
            bottom=bottom+cross(point(b)-point(last),point(a)-point(last));
        }
    }
    mesh.vertices[first].n=unit(top);
    mesh.vertices[last].n=unit(bottom);
}

// A rounded star grows out of a sphere. The lobes are strongest at its
// equator and disappear gradually towards the centre of each cheek.
void star(Mesh& mesh,V center,float size,V angles,int points,Material material) {
    if(size<.32f)return;
    skin(mesh,20,points*12,material,[=](float a,float b) {
        float s=std::sin(a),lobe=std::cos(points*b);
        float r=s*(.765f+s*s*(.235f*lobe-.047f*(1-lobe*lobe)));
        V v{r*std::sin(b),-r*std::cos(b),(.67f+.09f*s*s*lobe)*std::cos(a)};
        return center+rotate(v*size,angles);
    });
}

void electricity(Mesh& mesh,float t) {
    float charge=gate(t,1.01f,1.71f,1.80f,2.03f);
    float zap=gate(t,1.74f,1.96f,2.74f,3.32f);
    float scale=.27f*charge+zap*(1+.066f*std::sin(23*t));
    if(scale<.035f)return;
    float jitter=zap*std::sin(31*t);
    // The discharge makes two short passes, with the second one weaker.
    float pass=bump(t,1.86f,2.10f,2.29f)-.77f*bump(t,2.29f,2.51f,2.77f);
    V center{158+1.8f*jitter+15*pass,105-9*zap+1.3f*std::sin(17*t),19+6*std::sin(9*t)};
    V tilt{.18f*std::sin(8*t),.37f*std::cos(13*t),-.075f+.085f*jitter+.76f*pass};
    // Offset elliptical slices in opposite directions to form the two
    // elbows of a short, solid bolt. The tips are rounded like Prune.
    skin(mesh,50,20,bolt,[=](float a,float b) {
        const float y=-std::cos(a);
        const float shift=15.6f*std::tanh(6.2f*y)-24*y;
        V v{shift+7.6f*std::sin(a)*std::cos(b),21*y,4*std::sin(4*y)+7.3f*std::sin(a)*std::sin(b)};
        return center+rotate(v*scale,tilt);
    });
}

void whirl(Mesh& mesh,float t) {
    const float grow=gate(t,.78f,1.42f,3.05f,3.91f);
    if(grow<.035f)return;
    const float head=tau*(2*step(t,.89f,3.54f)+.10f*t);
    const float sweep=tau*(.13f+1.17f*grow);
    // A single full-bodied loop. Its lower end trails behind, and the
    // tilted section rolls from the outside edge towards the front.
    skin(mesh,88,16,cream,[=](float a,float b) {
        const float u=.5f*(1-std::cos(a));
        const float angle=head-sweep*(1-u);
        const float r=50+13*u+7*(1-grow);
        V radial{std::sin(angle),0,std::cos(angle)};
        V center={97,151-50*u+9*radial.z+5*radial.x-26*step(t,2.95f,3.91f),0};
        float roll=.38f*std::sin(angle+.53f*t);
        V vertical{0,1,0};
        V wide=vertical*std::cos(roll)+radial*std::sin(roll);
        V narrow=radial*std::cos(roll)-vertical*std::sin(roll);
        float size=std::sin(a)*grow*(.87f+.30f*u);
        return center+radial*r+(narrow*(5.3f*std::cos(b))+wide*(6.6f*std::sin(b)))*size;
    });
}

void constellation(Mesh& mesh,float t,float gap) {
    constexpr V nodes[]={{63,55,65},{110,21,44},{143,46,33},
                         {196,29,57},{212,64,79},{256,47,63}};
    V previous{};
    for(int i=0;i<6;++i) {
        float at=.39f+.65f*i;
        float phase=t*2.6f+.86f*i;
        V node=nodes[i]+V{1.8f*std::cos(phase),2.1f*std::sin(phase),3*std::cos(phase)};
        node.x+=gap*i/5;
        float chime=bump(t,at-.05f,at+.24f,at+.53f)+.68f*bump(t,4.45f-.072f*i,4.59f-.072f*i,4.8f-.072f*i);
        node.y-=6*chime;
        float end=5.36f-.05f*i;
        if(i) {
            // Small round beads appear in sequence on a shallow hanging arc.
            for(int j=1;j<=2;++j) {
                float u=j/3.f;
                float start=at-.66f+.50f*u;
                float radius=2.06f*gate(t,start,start+.12f,end-.26f,end);
                if(radius<.15f)continue;
                V p=previous+(node-previous)*u+V{0,4.4f,3*std::sin(phase)}*(4*u*(1-u));
                mesh.ellipsoid(p,{radius,radius,radius},coral,{},12,8);
            }
        }
        float size=(10.7f+2.8f*bump(t,at,at+.22f,at+.48f))*gate(t,at-.14f,at+.08f,end-.32f,end);
        V turn{.29f*std::cos(phase),.37f*std::sin(phase),.18f*std::sin(phase)+.13f*(i%2)+.48f*chime};
        star(mesh,node,size,turn,4,cream);
        previous=node;
    }
}

void wand(Mesh& mesh,float t) {
    const float show=gate(t,.11f,.56f,4.91f,5.38f);
    if(show<.035f)return;
    const float cast=bump(t,.62f,1.54f,1.94f)+bump(t,2.93f,3.5f,3.94f);
    const float cock=bump(t,.33f,.66f,1.04f)+bump(t,2.57f,2.94f,3.22f);
    V turn{-.13f+.14f*std::sin(3*t),.26f*std::sin(4.3f*t),
           .23f+.71f*cast-.23f*cock+.047f*std::sin(5*t)};
    V base{136+3*cast,130+3*cast,15};
    float flex=4*(bump(t,1.43f,1.60f,1.84f)+bump(t,3.38f,3.57f,3.77f))-
               2*(bump(t,1.79f,1.94f,2.22f)+bump(t,3.74f,3.91f,4.2f));
    // One cream capsule disappearing into the soft primrose star. The small
    // change in volume on each tap carries the spell without extra particles.
    skin(mesh,22,16,cream,[=](float a,float b) {
        float y=-23*std::cos(a);
        float cap=std::max(0.f,std::abs(y)-18.6f);
        float r=std::sqrt(std::max(0.f,4.4f*4.4f-cap*cap));
        float u=(23-y)/46;
        r*=1+.29f*bump(u,.01f,.14f,.32f)+.13f*bump(u,.54f,.7f,.93f);
        return base+rotate(V{r*std::cos(b)+flex*u*u,y-18.6f,r*std::sin(b)}*show,turn);
    });
    V center=base+rotate({flex*show,-43*show,0},turn);
    turn.z+=.18f*flex;
    star(mesh,center,(19+2.2f*cast)*show,turn,5,{0xffdc75,1,Matte});
}
} // namespace

void sculptTricks(sculpt::Mesh& out,int id,float t,float gap) {
    if(!(t>0&&t<5.5f))return;
    switch(id) {
    case 7: electricity(out,t);break;
    case 10: whirl(out,t);break;
    case 13: constellation(out,t,gap);break;
    case 14: wand(out,t);break;
    }
}
} // namespace prune
