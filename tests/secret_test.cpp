// Offline tests. No desktop windows, timers or input.
#include "../src/friends.h"
#include "../src/secret.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace {
using namespace prune;
using F=Friendship;
using Deck=MoveDeck;
constexpr float dt=1.f/60.f;
constexpr int count=F::secretCount;
constexpr int ink=11,orbEnding=111;
float duration(int id) { return id==ink?9.6f:5.5f; }
static_assert(count==15&&Deck::Chase-Deck::Prop==count&&F::Secret==12&&F::Spar==11);
int current=-1;
float seconds=0;
#define CHECK(expr) do { if(!(expr)) throw std::runtime_error(#expr); } while(false)

void frequency() {
    // Props share the same draw as every other idle action. Each prop
    // must be eligible even on draw one, and occurs exactly once per deck.
    std::array<int,Deck::Count> totals{};
    bool first[count]{},consecutive=false;
    for(unsigned seed=1;seed<=128;++seed) {
        F f;
        f.rng=2654435761u*seed;
        int previous=-1;
        for(int bag=0;bag<20;++bag) {
            std::array<bool,Deck::Count> seen{};
            int props=0;
            for(int draw=0;draw<Deck::Count;++draw) {
                current=f.deck.take(f.rng,true,true);
                CHECK(current>=0&&current<Deck::Count&&current!=previous&&!seen[current]);
                if(current>=Deck::Prop&&current<Deck::Chase) {
                    ++props;
                    if(!draw)first[current-Deck::Prop]=true;
                    consecutive|=previous>=Deck::Prop&&previous<Deck::Chase;
                }
                ++totals[current];
                seen[current]=true;
                previous=current;
            }
            CHECK(props==count&&seen==f.deck.played);
        }
    }
    for(int n:totals)CHECK(n==2560);
    for(bool drawn:first)CHECK(drawn);
    CHECK(consecutive);
    std::printf("PASS: 2560 complete decks of %d equal tickets; all 15 props drawn first and consecutive props allowed.\n",
                int(Deck::Count));
}

struct Pair {
    F f;
    Character p,q;
    explicit Pair(int dir=1) {
        q.little=true;q.pos.crawler(true);
        for(Character* a:{&p,&q}) {
            a->motion=Motion(a->little?37:71);
            a->pos.screens({{0,0,1920,1080,96},{1920,0,3840,1080,96}});
            a->pos.gravity(true);
            a->pos.restore(920+(a->little?dir*290:0),1079,a->dip(100),true);
        }
    }
    void step(bool automatic=true,bool allowed=false,bool busy=false,
              bool both=true,bool gravity=true,bool green=true) {
        f.tick(dt,p,q,both,gravity,automatic,allowed,busy,green);
        for(Character* a:{&p,&q}) {
            a->pos.tick(dt);
            a->motion.quiet(true);
            a->motion.tick(dt,0,0,false,0,0);
            a->beanTick(dt,false,false,f.scene!=F::Free);
        }
    }
    void prepare(int request,bool green=true) {
        const int id=request==orbEnding?ink:request;
        f.preview=request;
        f.requestSoon();
        for(int i=0;i<480&&f.stage!=2;++i) step(true,false,false,true,true,green);
        CHECK(f.scene==F::Secret&&f.stage==2&&f.secret==id);
        if(id==ink) CHECK(f.orbWipe==(request==orbEnding&&green));
        CHECK(f.preview==-1&&!f.queued&&f.games==1&&f.deck.previous==-1);
        CHECK(std::abs(std::abs(p.pos.x()-q.pos.x())-F::secretGap(p,q))<=1);
    }
};

void scheduling() {
    Pair a;
    auto& f=a.f;
    f.next=0;
    a.step(false,true);                 // automatic play off
    a.step(true,false);                 // test mode without a request
    a.step(true,true,true);             // busy / focus
    a.step(true,true,false,true,false); // gravity off
    a.q.motion.trigger(Action::Sleep);
    a.step(true,true);
    CHECK(f.games==0&&f.deck.previous==-1&&f.scene==F::Free);
    a.q.motion.trigger(Action::Idle);
    a.step(true,true,false,false); // Prune alone can play, but never draws a secret
    CHECK(f.scene!=F::Free&&f.games==1&&f.deck.previous==f.act&&Deck::cast(f.act)==1);
    f.stop(0);
    f.deck.played.fill(true);
    f.deck.played[Deck::Prop+6]=false;
    a.step(true,true);
    CHECK(f.scene==F::Secret&&f.secret==6&&f.act==Deck::Prop+6&&f.deck.played[f.act]);
    const auto old=f.deck;
    f.clicked(true);
    CHECK(f.scene==F::Free&&f.secret==-1);
    for(auto manual:{F::Rally,F::Greet,F::Chase,F::Mirror,F::Duet,F::Spar}) {
        f.start(manual,a.p,a.q,true);
        CHECK(f.scene==manual&&f.secret==-1&&f.deck.previous==old.previous&&f.deck.played==old.played);
    }
    for(int cause=0;cause<6;++cause) {
        Pair b;b.prepare(cause);
        if(cause==0)b.step(false);
        if(cause==1)b.step(true,false,false,false);
        if(cause==2)b.step(true,false,false,true,false);
        if(cause==3){b.q.motion.trigger(Action::Sleep);b.step();CHECK(b.q.asleep());}
        if(cause==4){b.q.pos.walkTo(1290,2);b.step();}
        if(cause==5){b.q.pos.restore(2250,1079,82,true);b.step();}
        CHECK(b.f.scene==F::Free&&b.f.secret==-1);
    }
    std::puts("PASS: eligibility, automatic selection, manual play and interruptions.");
}

void preview() {
    for(int slot=0;slot<=count+1;++slot) for(int dir:{-1,1}) {
        const bool green=slot!=count+1;
        current=slot>=count?ink:slot;
        Pair a(dir);a.prepare(slot>=count?orbEnding:current,green);
        const int start=F::secretGap(a.p,a.q),close=F::wipeGap(a.p,a.q);
        CHECK(start==126&&close==89);
        int frames=0;
        while(a.f.scene==F::Secret) {
            CHECK(a.f.stage==2&&a.f.secret==current&&F::side(a.p,a.q)==dir);
            CHECK(a.p.pos.grounded()&&a.q.pos.grounded()&&!a.p.pos.moving());
            int gap=std::abs(a.p.pos.x()-a.q.pos.x());
            if(current==ink&&!a.f.orbWipe){
                CHECK(gap>=close&&gap<=start);
                if(a.f.time>=5.91f&&a.f.time<8.40f)CHECK(gap==close);
                if(a.f.time>=9.54f)CHECK(gap==start);
            }else CHECK(!a.q.pos.moving()&&gap==start);
            CHECK(++frames<=duration(current)/dt+2);
            a.step(true,false,false,true,true,green);
        }
        CHECK(std::abs(frames*dt-duration(current))<.025f);
        CHECK(a.f.scene==F::Free&&a.f.secret==-1&&a.f.preview==-1);
        CHECK(a.f.games==1&&a.f.deck.previous==-1&&a.f.next>=15);
    }
    // Repeat the final draw in a deck: with the orb visible, alternate
    // endings. Hiding it must neither consume nor choose the orb ending.
    Pair automatic;
    for(int i=0;i<5;++i) {
        F& f=automatic.f;
        f.stop(0);
        f.deck.played.fill(true);
        f.deck.played[Deck::Prop+ink]=false;
        automatic.step(true,true,false,true,true,i!=1);
        CHECK(f.secret==ink&&f.orbWipe==(i==2||i==4));
    }
    std::puts("PASS: 34 queued previews, 5.5s/9.6s timing, alternate endings and hidden orb fallback.");
}

void independentSizes() {
    for(int dir:{-1,1}) for(int plum:{32,220}) for(int bean:{32,220}) {
        Pair a(dir);
        a.p.pos.restore(900,1079,plum,true);
        a.q.pos.restore(900+dir*395,1079,bean,true);
        current=ink;
        a.prepare(ink);
        const int start=std::lround(.56f*plum+.854f*bean);
        const int close=std::lround(.40f*plum+.598f*bean);
        CHECK(start>close&&F::secretGap(a.p,a.q)==start&&F::wipeGap(a.p,a.q)==close);
        int wipes=0;
        while(a.f.scene==F::Secret) {
            seconds=a.f.time;
            int distance=dir*(a.q.pos.x()-a.p.pos.x());
            CHECK(distance>=close&&distance<=start);
            CHECK(a.p.pos.grounded()&&a.q.pos.grounded()&&!a.p.pos.moving());
            if(seconds>6.10f&&seconds<8.40f) {
                CHECK(std::abs(distance-close)<=1);
                ++wipes;
            }
            if(seconds>9.54f) CHECK(std::abs(distance-start)<=1);
            CHECK(seconds<=9.61f);
            a.step();
        }
        CHECK(wipes>=136&&a.f.scene==F::Free);
    }
    std::puts("PASS: mirrored ink cleanup with independently sized 32/220 DIP pets, open and close distances.");
}

void motion() {
    constexpr float Pose::* fields[]={&Pose::yaw,&Pose::pitch,&Pose::roll,&Pose::stretch,&Pose::lift,
        &Pose::sway,&Pose::bend,&Pose::eyeOpen,&Pose::eyeWide,&Pose::gazeX,&Pose::gazeY,
        &Pose::curl,&Pose::lag,&Pose::tuck,&Pose::mouth,&Pose::rub,&Pose::dab,&Pose::irritation};
    for(int slot=0;slot<=count+1;++slot) for(bool little:{false,true}) {
        const bool green=slot!=count+1;
        current=slot>=count?ink:slot;
        const bool wipe=slot==count;
        Pose prev;
        float change=0,opening=0,rub=0,dab=0;
        const int samples=int(std::lround(240*duration(current)));
        for(int n=0;n<=samples;++n) {
            seconds=n/240.f;
            Pose a,b;
            secretPose(current,seconds,little,1,a,wipe,green);
            secretPose(current,seconds,little,-1,b,wipe,green);
            for(auto field:fields) {
                bool flipped=field==&Pose::yaw||field==&Pose::roll||field==&Pose::sway||
                             field==&Pose::bend||field==&Pose::gazeX||field==&Pose::rub;
                CHECK(std::isfinite(a.*field)&&std::isfinite(b.*field));
                CHECK(std::abs(a.*field-(flipped?-1:1)*(b.*field))<.0001f);
                float step=a.*field-prev.*field;
                if(field==&Pose::yaw) step=std::remainder(step,6.2831853f);
                CHECK(std::abs(step)<.15f);
                change+=std::abs(step);
                if(n==0||n==samples) CHECK(a.*field==Pose{}.*field);
            }
            CHECK(a.lift>=0&&a.lift<.25f&&std::abs(a.sway)<.16f);
            CHECK(!little||(a.lift==0&&a.sway==0));
            CHECK(a.stretch>=-.20f&&a.stretch<=.13f&&a.tuck>=0&&a.tuck<=.50f);
            CHECK(a.eyeOpen>=.14f&&a.eyeOpen<=1.5f&&a.eyeWide>=.5f&&a.eyeWide<=1.4f);
            CHECK(std::abs(a.gazeX)<=1&&std::abs(a.gazeY)<=1);
            CHECK(std::abs(a.curl)<=1&&std::abs(a.lag)<=1);
            CHECK(a.mouth>=0&&a.mouth<=1&&std::abs(a.rub)<=1&&a.dab>=0&&a.dab<=1);
            if(current==6&&seconds>=.7f&&seconds<=1.67f)
                opening=std::max(opening,a.mouth);
            if(current==ink) {
                if(seconds>=1.88f&&seconds<2.15f)opening=std::max(opening,a.mouth);
                if(little&&!wipe) {
                    CHECK(a.rub>=0);
                    if(seconds>=5.91f&&seconds<=7.87f) {
                        rub=std::max(rub,a.rub);
                        dab=std::max(dab,a.dab);
                    }
                } else CHECK(a.rub==0&&a.dab==0);
            }
            prev=a;
        }
        if((current==6||current==ink)&&little)CHECK(opening>0);
        if(current==ink&&little&&!wipe)CHECK(rub>0&&dab>0);
        CHECK(change>1);
    }
    std::puts("PASS: 15 scenes, two roles, mirrored motion and continuity at 240 Hz.");
}

// A tilted card has depth along the camera axis too. Use three widely
// separated vertices to define an oblique plane and measure the thickness
// normal to it so a planar replacement also fails the geometry checks.
float thickness(const sculpt::Mesh& mesh) {
    using namespace sculpt;
    const V origin=mesh.vertices.front().p;
    V baseline{},area{};
    for(const auto& v:mesh.vertices) {
        V d=v.p-origin;
        if(dot(d,d)>dot(baseline,baseline)) baseline=d;
    }
    for(const auto& v:mesh.vertices) {
        V n=cross(baseline,v.p-origin);
        if(dot(n,n)>dot(area,area)) area=n;
    }
    CHECK(length(area)>0);
    const V axis=unit(area);
    float low=0,high=0;
    for(const auto& v:mesh.vertices) {
        float distance=dot(v.p-origin,axis);
        low=std::min(low,distance);
        high=std::max(high,distance);
    }
    return high-low;
}

void props() {
    using namespace sculpt;
    sculpt::Mesh m;
    for(int id:{0,1,2,3,4,count}) {
        sculptScene(m,id,2);
        CHECK(m.vertices.empty()&&m.indices.empty());
    }
    for(int slot=5;slot<=count;++slot) {
        current=slot==count?ink:slot;
        const bool wipe=slot==count;
        const int frames=int(std::lround(30*duration(current)));
        int visible=0,moving=0;
        float thickest=0,deepest=0;
        bool wrapped=false;
        V previous{};
        for(int i=0;i<=frames;++i) {
            seconds=i/30.f;
            sculptScene(m,current,seconds,wipe,true,Orbit::at(seconds*.74f));
            CHECK(m.indices.size()%3==0&&m.indices.empty()==m.vertices.empty());
            if(!i||i==frames) CHECK(m.indices.empty());
            if(m.indices.empty())continue;
            ++visible;
            float front=-1e5f,back=1e5f;
            V center{};
            for(const auto& v:m.vertices) {
                if(current==7)CHECK(v.mat.rgb==0xfff4ac&&v.mat.finish==Glow);
                if(current==6)CHECK(v.mat.finish==Glass); // bubble film, no separate nozzle
                CHECK(std::isfinite(v.p.x)&&std::isfinite(v.p.y)&&std::isfinite(v.p.z));
                CHECK(std::abs(length(v.n)-1)<.005f);
                CHECK(v.mat.alpha>=0&&v.mat.alpha<=1);
                front=std::max(front,v.p.z);
                back=std::min(back,v.p.z);
                center=center+v.p;
            }
            center=center/float(m.vertices.size());
            if(visible>1&&length(center-previous)>.01f) ++moving;
            previous=center;
            int sky=0,white=0,handle=0,primrose=0;
            for(size_t j=0;j<m.indices.size();j+=3) {
                const auto a=m.indices[j],b=m.indices[j+1],c=m.indices[j+2];
                CHECK(a<m.vertices.size()&&b<m.vertices.size()&&c<m.vertices.size());
                CHECK(a!=b&&b!=c&&c!=a);
                const auto& x=m.vertices[a];
                const auto& y=m.vertices[b];
                const auto& z=m.vertices[c];
                if(current==12||current==14) {
                    // Stripes must stay crisp over the moving canopy and rolled edge.
                    CHECK(x.mat.rgb==y.mat.rgb&&y.mat.rgb==z.mat.rgb);
                    sky+=x.mat.rgb==0x79bce8;
                    white+=x.mat.rgb==0xfffaf0;
                    handle+=x.mat.rgb==0xfff0d7;
                    primrose+=x.mat.rgb==0xffdc75;
                }
                V normal=cross(y.p-x.p,z.p-x.p);
                CHECK(length(normal)>1e-9f);
                CHECK(dot(normal,x.n+y.n+z.n)>0);
            }
            if(current==12&&seconds>=1.42f&&seconds<=5.15f)
                CHECK(white>0&&sky>white&&sky<3*white);
            if(current==14)CHECK(primrose>0&&handle>0&&3*(primrose+handle)==int(m.indices.size()));
            wrapped|=back<-45&&front>45;
            deepest=std::max(deepest,front-back);
            thickest=std::max(thickest,thickness(m));
        }
        CHECK(visible>=10&&moving>=5&&deepest>4&&thickest>1);
        if(current==10) CHECK(wrapped); // Vortex crosses in front of and behind Prune.
        std::printf("PASS: scene %d%s, %d mesh frames, Z span %.2f, thickness %.2f.\n",
                    current,wipe?" (orb)":"",visible,deepest,thickest);
    }
}

void mouthOrigins() {
    sculpt::Mesh m;
    for(int id:{6,ink}) for(int side:{1,-1}) for(int i=0;i<=10;++i) {
        current=id;
        seconds=id==6?.70f+.095f*i:1.94f+.02f*i;
        Pose zy;
        secretPose(id,seconds,true,-side,zy);
        CHECK(zy.mouth>0);
        // Compare the built-in preview and a mirrored, shifted live anchor.
        const auto mouth=side==1?facePoint(zy,82,223,136,side):facePoint(zy,80,220,137,side);
        sculptScene(m,id,seconds,false,true,{},side==1?nullptr:&mouth);
        CHECK(!m.vertices.empty());
        // The first vertex is the attached film pole or the jet base.
        const auto origin=mouth+sculpt::V{0,0,id==ink?.9f:0.f};
        CHECK(sculpt::length(m.vertices.front().p-origin)<.001f);
    }
    std::puts("PASS: bubble and ink originate at zy's moving mouth, preview and mirrored live anchor.");
}

void anchors() {
    // Use a non-integer screen offset and vary both sizes independently.
    // Uniform viewport scaling must commute with every rigid prop transform.
    using namespace sculpt;
    sculpt::Mesh m,zoom;
    for(float a:{32.f,64.f,220.f})for(float b:{32.f,82.f,220.f}){
        SecretStage stage{116.7f,400-.5f*a,a,116.7f+.56f*a+.854f*b,400-.5f*b,b};
        constexpr float k=1.75f;
        SecretStage larger{stage.px*k,stage.py*k,a*k,stage.zx*k,stage.zy*k,b*k};
        for(current=5;current<=14;++current)for(float t:{1.42f,2.02f,2.51f,3.12f,4.17f,4.79f}){
            seconds=t;
            sculptScene(m,current,t,false,true,{},nullptr,&stage);
            sculptScene(zoom,current,t,false,true,{},nullptr,&larger);
            CHECK(m.vertices.size()==zoom.vertices.size());
            for(size_t i=0;i<m.vertices.size();++i) {
                auto& v=m.vertices[i];
                CHECK(std::abs(length(v.n)-1)<.001f);
                CHECK(length(v.p*k-zoom.vertices[i].p)<.005f);
            }
            if((current==6&&t==1.42f)||(current==11&&t==2.02f)){
                Pose zy;
                secretPose(current,t,true,-1,zy);
                auto p=facePoint(zy,b,stage.zx,stage.zy,1);
                if(current==11)p.z+=a*.009f;
                CHECK(!m.vertices.empty()&&length(m.vertices.front().p-p)<.001f);
            }
            if(current==5&&t==3.12f) {
                float bottom=-1e6f;
                for(auto& v:m.vertices) {
                    float dx=v.p.x-stage.zx;
                    bottom=std::max(bottom,v.p.y-(dx*dx+v.p.z*v.p.z)/b);
                }
                CHECK(std::abs(bottom-(400-b))<.01f*a);
            }
        }
    }
    std::puts("PASS: independent prop anchors, 9 size pairs at 100/175% and fractional offsets.");
}

// The assisting lobe belongs to zy's own mesh. Inspect even vertices hidden
// by either pet, as a screenshot alone cannot rule out a second pink arm.
void wipeLayers() {
    using namespace sculpt;
    current=ink;
    sculpt::Mesh m;
    for(bool orb:{false,true}) for(bool requestedBall:{false,true}) {
        size_t wet=0;
        bool jet=false,partial=false;
        for(int frame=0;frame<=576;++frame) {
            seconds=frame/60.f;
            sculptScene(m,ink,seconds,requestedBall,orb,Orbit::at(seconds*.74f));
            for(const auto& v:m.vertices) {
                const bool stain=v.mat.finish==Ink&&v.mat.rgb==0x12111c;
                const bool ball=v.mat.finish==Lime&&v.mat.rgb==0x8cb011;
                CHECK(stain||(orb&&ball));
            }
            size_t mark=0;
            for(auto index:m.indices) {
                CHECK(index<m.vertices.size());
                if(m.vertices[index].mat.finish==Ink)++mark;
            }
            if(seconds<2.25f&&mark>0)jet=true;
            if(frame==330) { wet=mark;CHECK(wet>0); }
            if(frame>330&&mark>0&&mark<wet)partial=true;
            if(seconds>=8.f)CHECK(mark==0);
        }
        CHECK(jet&&partial);
    }
    std::puts("PASS: 2308 frames including spray, wipe and hidden-ball fallback, ink and optional lime only.");
}
}

int main() {
    try { frequency();scheduling();preview();independentSizes();motion();mouthOrigins();anchors();wipeLayers();props(); }
    catch(const std::exception& e) {
        std::fprintf(stderr,"Secret %d at %.4fs: %s\n",current,seconds,e.what());return 1;
    }
    return 0;
}
