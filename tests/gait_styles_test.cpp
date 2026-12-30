#include "../src/gait_styles.h"
#include "../src/octopus.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <string>

using namespace prune;
namespace {
constexpr int count=GaitStyles::count;
constexpr float tau=6.28318531f;
bool close(float a,float b){return std::abs(a-b)<.00001f;}

void selector(){
    for(bool little:{false,true}){
        life::Mind mind;
        mind.traits=little?std::array<float,5>{.86f,.39f,.91f,.89f,.77f}:
                           std::array<float,5>{.33f,.91f,.44f,.60f,.14f};
        mind.needs={.78f,.72f,.67f,.52f,.75f,.21f};
        GaitStyles g;
        std::set<int> seen;
        int selected[100]{};
        for(int trip=0;trip<100;trip++){
            mind.random=0xc0ffeeu+trip;
            const unsigned before=mind.random;
            g.tick(.03f,little,2,mind,trip%3==0,trip%7==0);
            selected[trip]=g.id();
            assert(selected[trip]>=-1&&selected[trip]<count);
            seen.insert(g.id());
            for(int j=std::max(0,trip-5);j<trip;j++)assert(selected[trip]!=selected[j]);
            for(int j=1;j<=60;j++){
                g.tick(1.f/60,little,2,mind,j%2,j%3==0);
                assert(g.id()==selected[trip]);
            }
            g.tick(.40f,little,0,mind);
            assert(g.id()==-1&&mind.random==before);
            Pose p;
            assert(!g.apply(p,2));
            assert(g.drive(.9f,2)==.9f);
        }
        assert(seen.size()==count+1);
        // Social, cautious and tired journeys should have different first choices.
        int wave=0,careful=0,yawn=0;
        for(unsigned seed=1;seed<401;seed++){
            mind.needs={.55f,.50f,.51f,.49f,.50f,.46f};
            mind.random=seed*0x9e3779b9u;
            GaitStyles a,b,c;
            a.tick(.01f,little,1.2f,mind,true);
            b.tick(.01f,little,1.2f,mind,false,true);
            mind.needs[life::Energy]=.03f;
            mind.needs[life::Quiet]=.93f;
            c.tick(.01f,little,1.2f,mind);
            wave+=a.id()==7||a.id()==8||a.id()==17;
            careful+=b.id()==2||b.id()==4||b.id()==12||b.id()==16;
            yawn+=c.id()==5;
        }
        assert(wave>270&&careful>280&&yawn>190);
        std::printf("%s | 100 trips include %d styles and the base gait | social %d, cautious %d, tired %d of 400 each\n",
                    little?"zy":"Prune",count,wave,careful,yawn);
    }
}

void mirrorAndLoop(){
    std::set<std::string> names;
    int pairs=0;
    for(bool little:{false,true})for(int id=0;id<count;id++){
        assert(names.insert(GaitStyles::name(little,id)).second);
        for(int k=0;k<120;k++){
            const float u=k/120.f,stride=u*4*tau;
            auto right=GaitStyles::preview(little,id,u,1);
            auto left=GaitStyles::preview(little,id,u,-1);
            Pose p,q;
            assert(right.apply(p,stride,1,.8f));
            assert(left.apply(q,stride,1,-.8f));
            assert(close(p.yaw,-q.yaw)&&close(p.pitch,q.pitch)&&close(p.roll,-q.roll));
            assert(close(p.gazeX,-q.gazeX)&&close(p.gazeY,q.gazeY)&&close(p.bend,-q.bend));
            assert(close(p.tapLeft,q.tapRight)&&close(p.tapRight,q.tapLeft));
            assert(close(p.rub,-q.rub)&&close(p.dab,q.dab));
            assert(close(p.eyeOpen,q.eyeOpen)&&p.eyeOpen>0&&p.eyeOpen<=1.48f);
            assert(close(p.eyeWide,q.eyeWide)&&close(p.stretch,q.stretch));
            assert(!p.sway&&!q.sway&&!p.lift&&!q.lift&&p.wallTurn==0&&p.contactLeft==0&&p.contactRight==0);
            assert(little||(!p.roll&&!p.rub&&!p.dab&&!p.tapLeft&&!p.tapRight));
            assert(!little||(!p.orbPulse&&std::abs(p.stretch)<.07f));
            const float drive=right.drive(1,stride);
            assert(drive>.35f&&drive<=1&&close(drive,-left.drive(-1,stride)));
            Pose occupied;
            occupied.lift=.12f;occupied.sway=-.3f;occupied.eyeOpen=0;
            occupied.rub=.3f;occupied.dab=.4f;occupied.contactLeft=.71f;
            right.apply(occupied,stride);
            assert(!occupied.eyeOpen&&occupied.lift==.12f&&occupied.sway==-.3f);
            assert(occupied.rub==.3f&&occupied.dab==.4f&&occupied.contactLeft==.71f);
            ++pairs;
        }
        Pose start,end;
        OrbPoint a,b;
        const auto rise=GaitStyles::preview(little,id,.000001f);
        const auto fall=GaitStyles::preview(little,id,.999999f);
        rise.apply(start,.1f);fall.apply(end,.1f);
        rise.hand(a);fall.hand(b);
        for(auto f:{&Pose::gazeX,&Pose::gazeY,&Pose::eyeOpen,&Pose::eyeWide,&Pose::lag,&Pose::rub,&Pose::dab,
                    &Pose::bend,&Pose::roll,&Pose::stretch,&Pose::yaw,&Pose::pitch,&Pose::orbPulse,
                    &Pose::tapLeft,&Pose::tapRight,&Pose::curl,&Pose::tuck})
            assert(std::abs(start.*f-end.*f)<.0001f);
        assert(std::hypot(a.x-b.x,a.y-b.y,a.z-b.z)<.0001f);
    }
    std::printf("PASS %d mirrored phase pairs | blink, roll and existing contacts retained | all loops continuous\n",pairs);
}

// Ignore the eyes, gaze and head turn. Remove each channel's static offset,
// then check that a phase shift and uniform rescaling cannot reproduce
// another score's moving body, hand or lobe tracks.
void motionTracks(){
    constexpr int samples=48;
    using Track=std::array<float,12>;
    std::array<std::array<Track,samples>,count> tracks{};
    for(bool little:{false,true}){
        for(int id=0;id<count;id++){
            auto& cycle=tracks[id];
            Track mean{};
            for(int i=0;i<samples;i++){
                const float u=float(i)/samples,stride=u*3*tau;
                auto score=GaitStyles::preview(little,id,u);
                Pose p;
                OrbPoint h;
                score.apply(p,stride);
                score.hand(h);
                cycle[i]={10*p.bend,10*p.stretch,5*p.roll,h.x,h.y,h.z,p.tapLeft,p.tapRight,
                          p.rub,p.dab,p.lag,score.drive(1,stride)};
                for(size_t k=0;k<mean.size();k++)mean[k]+=cycle[i][k]/samples;
            }
            float power=0;
            for(auto& pose:cycle)for(size_t k=0;k<mean.size();k++){
                pose[k]-=mean[k];
                power+=pose[k]*pose[k];
            }
            assert(power>1.f);
            for(auto& pose:cycle)for(float& value:pose)value/=std::sqrt(power);
        }
        float closest=0;
        for(int a=0;a<count;a++)for(int b=0;b<a;b++)for(int shift=0;shift<samples;shift++){
            float dot=0;
            for(int i=0;i<samples;i++)for(size_t k=0;k<tracks[a][i].size();k++)
                dot+=tracks[a][i][k]*tracks[b][(i+shift)%samples][k];
            closest=std::max(closest,std::abs(dot));
        }
        assert(closest<.99f);
        std::printf("PASS %s | %d movement pairs, %d phase shifts | highest absolute correlation %.4f\n",
                    little?"zy":"Prune",count*(count-1)/2,samples,closest);
    }
}

void orbTests(){
    float low=1,edge=0,radius=9;
    int poses=0;
    for(int id=0;id<count;id++)for(int d:{-1,1})for(int j=0;j<24;j++)for(int k=0;k<=12;k++){
        const auto walk=GaitStyles::preview(false,id,j/24.f,d,k/12.f);
        Pose p;walk.apply(p,0);
        for(int i=0;i<32;i++){
            OrbPoint hand=Orbit::at(tau*i/32);
            walk.hand(hand);
            const float x=hand.x+p.bend,y=hand.y+1.25f*p.stretch,r=orbRadius*(1+p.orbPulse);
            // Reserve the difference in support height during a side roll.
            low=std::min(low,y-r-.14f);
            edge=std::max(edge,std::abs(x)+r);
            radius=std::min(radius,std::hypot(x,y,hand.z));
            assert(y+r<1.9f&&std::abs(hand.z)+r<2.f);
            ++poses;
        }
    }
    assert(low>-1&&edge<1.62f&&radius>1.02f);
    std::printf("PASS %d hand blends | lower edge %.3f | horizontal extent %.3f | minimum centre distance %.3f half-heights\n",
                poses,low,edge,radius);
}

void meshTests(){
    Character zy;
    zy.little=true;
    auto m=makeOctopus();
    const auto rest=m;
    int frames=0;
    float highest=-2,lowest=0;
    for(int id=0;id<count;id++)for(int side:{-1,1})for(int k=0;k<32;k++){
        const auto g=GaitStyles::preview(true,id,k/32.f,side);
        zy.stride=tau*float((5*k+id)%32)/32;
        zy.gait=side*(k%3==0?.36f:1.f);
        Pose p=zy.pose();
        g.apply(p,zy.stride);
        const float gait=g.drive(zy.gait,zy.stride);
        shapeOctopus(m,p,k/16.f,.38f,gait,zy.stride);
        assert(m.indices==rest.indices&&m.vertices.size()==rest.vertices.size());
        float bottom=1;
        for(const auto& v:m.vertices){
            assert(std::isfinite(v.x+v.y+v.z));
            assert(std::abs(v.nx*v.nx+v.ny*v.ny+v.nz*v.nz-1)<.0001f);
            bottom=std::min(bottom,v.y);
        }
        for(size_t i=0;i<m.indices.size();i+=3){
            const auto& a=m.vertices[m.indices[i]];
            const auto& b=m.vertices[m.indices[i+1]];
            const auto& c=m.vertices[m.indices[i+2]];
            float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
            float u=c.x-a.x,v=c.y-a.y,w=c.z-a.z;
            // The raised sector still has outward-facing triangles.
            float facing=(y*w-z*v)*a.nx+(z*u-x*w)*a.ny+(x*v-y*u)*a.nz;
            assert(facing>0);
        }
        highest=std::max(highest,bottom);
        lowest=std::min(lowest,bottom);
        ++frames;
    }
    assert(highest<-.98f&&lowest>=-1.001f);
    std::printf("PASS %d native zy meshes | topology, winding, unit normals | floor range %.5f to %.5f\n",frames,lowest,highest);
}

void reversals(){
    int frames=0;
    for(bool little:{false,true})for(int hz:{30,60,144})for(int seed=1;seed<32;seed++){
        life::Mind m;
        m.random=seed;m.needs.fill(.58f);m.traits.fill(.44f);
        GaitStyles g;
        Pose last{};
        const float dt=1.f/hz;
        for(int i=0;i<3*hz;i++){
            const float time=i*dt;
            g.tick(dt,little,time<1?2.2f:time<2?-2.2f:0.f,m);
            Pose p;
            g.apply(p,time*2*tau);
            assert(std::abs(p.yaw-last.yaw)<7*dt);
            assert(std::abs(p.stretch-last.stretch)<1.25f*dt);
            assert(!p.lift&&!p.sway);
            if(time>=2.4f)assert(g.id()==-1&&!p.bend&&p.eyeOpen==1);
            last=p;
            ++frames;
        }
    }
    std::printf("PASS %d live direction and stop samples at 30, 60, 144 Hz\n",frames);
}
}
int main(){
    selector();
    mirrorAndLoop();
    motionTracks();
    orbTests();
    meshTests();
    reversals();
}
