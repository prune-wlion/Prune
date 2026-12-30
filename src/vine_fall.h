#pragma once
#include "side_nest.h"
#include "vine_model.h"
#include "renderer.h"

namespace prune::world::vine {
// A short-lived, transparent desktop layer. Positions are on the monitor
// where each opening started. Detached objects never follow a moving HWND.
struct Scatter {
    // A swept ellipse follows the rendered body, even while the house is
    // moving. Response curves are shared by the desktop and indoor rigs.
    struct Resident {
        V last{},now{};
        float rx=0,ry=0;
        bool visible=false,inside=false;
        float watching=0,hit=0,lock=0,side=0,gaze=0;
        int seen=0,hits=0;
        bool bloom=false,canCup=false;
        float cupping=0,palm=0;
        unsigned catches=0;
        void update(float x,float y,float h,bool zy,bool indoor){
            V p{x,y,0};
            last=visible&&inside==indoor&&length(p-now)<h*3?now:p;
            visible=h>0;inside=indoor;now=p;
            rx=(zy?.594f:.432f)*h;ry=.497f*h;
        }
        void decay(float dt){
            cupping=std::max(0.f,cupping-dt);
            watching=std::max(0.f,watching-dt);
            hit=std::max(0.f,hit-dt);lock=std::max(0.f,lock-dt);
        }
        void react(bool zy,Pose& b,OrbPoint& orb,bool held,bool sleep=false)const{
            if(!visible||(!watching&&!hit&&!cupping))return;
            if(zy&&cupping&&!held&&!sleep){
                float raise=gate(.57f-cupping,0,.095f,.39f,.57f);
                float scoop=raise*palm;
                b.gazeX+=scoop*.84f;b.gazeY-=.61f*raise;
                b.roll+=.078f*scoop;b.bend+=.122f*scoop;b.stretch-=.054f*raise;
                (palm<0?b.tapLeft:b.tapRight)-=.87f*raise;
                b.lag+=.33f*scoop;
            }
            float t=.86f-hit;
            float notice=gate(.74f-watching,0,.12f,.38f,.74f)*(sleep?0:1);
            float startle=gate(t,0,.036f,.079f,.20f),flick=gate(t,.111f,.245f,.34f,.60f);
            float settle=gate(t,.23f,.4f,.48f,.77f);
            float bounce=hit>0?std::sin(19*t)*std::exp(-5*t)*step(hit,0,.15f):0;
            float power=sleep?.23f:1.f;
            if(!sleep){
                b.gazeX=std::clamp(b.gazeX+notice*gaze*.86f,-1.f,1.f);
                b.gazeY=std::clamp(b.gazeY+.87f*notice,-1.f,1.f);
                b.eyeWide+=notice*(zy?.27f:.14f);
                b.pitch+=notice*(zy?.16f:.11f);
                b.yaw+=notice*gaze*(zy?.32f:.19f);
                b.eyeOpen*=1-.92f*startle;
            }
            if(zy){
                b.stretch+=power*(.073f*notice-.135f*startle-.078f*bounce);
                b.lag+=power*(.8f*bounce+.18f*notice);
                b.bend+=power*side*(.22f*flick-.13f*settle);
                b.roll+=power*side*(.27f*flick-.14f*settle);
                b.mouth+=power*(.25f*notice+.52f*startle);
                b.tapLeft+=power*(.42f*notice+.69f*bounce);
                b.tapRight+=power*(.22f*notice-.63f*bounce);
                if(bloom&&!sleep){b.curl-=settle;b.eyeOpen*=1-.8f*settle;}
            }else{
                b.stretch-=power*(.08f*startle+.046f*bounce);
                b.roll+=power*(side*(.22f*flick-.17f*settle)-.11f*notice*gaze);
                b.bend+=power*side*.064f*bounce;
                if(!held&&!sleep){
                    float reach=std::max(.28f*notice,.91f*flick);
                    float sign=hit>0?side:gaze;
                    orb.x+=(sign*(bloom?.72f:1.06f)-orb.x)*reach;
                    orb.y+=((bloom?1.24f:.91f)-orb.y)*reach;orb.z+=(.74f-orb.z)*reach;
                    b.orbPulse+=.22f*flick;
                }
            }
        }
    } pet[2];
    bool reacting()const{
        for(auto& r:pet)if(r.watching>0||r.hit>0||r.cupping>0)return true;
        return false;
    }
    struct Flake {
        Sprig part;
        V pos{},angle{};
        float lag,drift,lift,spin,phase,period,terminal;
        float vx=0,vy=0,life=0,rest=0,alpha=1,size=1;
        bool free=false,touched=false;
        float kick=0,deflect=0,escape=0,coast=0;
        int contacts=0;
        float tucked=0,grasp=0;
    };
    struct Shower {
        Monitor screen;
        float edge,top,direction,unit,height,age=0,rail=0,prev=0;
        unsigned serial=0;
        bool frame=false;
        std::vector<Flake> parts;
    };
    std::vector<Shower> falls;
    unsigned seen=0,seed=0,emitted=0,trim=0,sequence=0;
    int signature=0,landed=0;
    Renderer stage;
    Mesh mesh;
    HWND window=nullptr;
    WindowPixels image;
    HANDLE output=nullptr;
    LONG* mapping=nullptr;
    ~Scatter(){close();}
    void close(){
        if(mapping)UnmapViewOfFile(mapping);
        if(output)CloseHandle(output);
        if(window&&IsWindow(window))DestroyWindow(window);
        mapping=nullptr;output=nullptr;window=nullptr;
        falls.clear();image.clear();
    }
    bool ensure(Nest& n){
        if(window)return true;
        window=CreateWindowExW(WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|
            WS_EX_LAYERED|WS_EX_TOPMOST,L"STATIC",L"Prune.Blossoms",WS_POPUP,0,0,1,1,
            n.hwnd,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(window&&backgroundTest(n.verify))omitFromDesktop(window);
        return window!=nullptr;
    }
    LONG_PTR capture(Nest& n){
        if(!n.verify||!ensure(n))return 0;
        if(!mapping){
            if(!output)output=FrameCapture::create(L"Bloom",24+4096*1536*4);
            if(!output)return 0;
            mapping=static_cast<LONG*>(MapViewOfFile(output,FILE_MAP_WRITE,0,0,0));
        }
        return mapping?LONG_PTR(window):0;
    }
    bool active()const{return !falls.empty();}
    size_t count()const{
        size_t k=0;
        for(const auto& q:falls)k+=q.parts.size();
        return k;
    }
    float random(){
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        return (seed>>8)*(1.f/16777216);
    }
    void detach(Nest& n,bool frame,bool brush=false){
        if(!seed){
            LARGE_INTEGER q;QueryPerformanceCounter(&q);
            seed=(q.LowPart^GetCurrentProcessId())|1;
        }
        Shower f{};
        f.screen=n.screen;f.unit=n.dragUnit;f.height=float(n.state->prefs.width);
        f.top=float(n.origin);f.direction=n.leftDock()?1.f:-1.f;
        f.edge=float(n.leftDock()?n.screen.left:n.screen.right);
        f.frame=frame;f.serial=++sequence;
        f.rail=f.prev=std::min(27.f,n.drawer.width-gripWidth);
        if(frame){
            f.edge=float(n.left-n.inset());f.direction=1;f.height=432;f.unit=n.scale;f.rail=f.prev=0;
        }
        const float wave=random(),breeze=random()*2-1;
        // A wave from one end, from the grip, or from two opposing tips.
        auto pieces=frame?garland(float(std::fmod(n.state->time,80.)),n.pluck):garden(f.height,n.pull.age);
        int pick=-1;
        if(brush){
            // Vary the gust, keep the centre blossom that holds the ring.
            auto& p=n.pull;
            auto slot=std::find_if(std::begin(p.buds),std::end(p.buds),[](const auto& b){return b.index<0;});
            if(slot==std::end(p.buds)){p.swept=0;return;}
            int count=int(pieces.size());
            for(int attempt=0;attempt<24&&pick<0;++attempt){
                int i=random()<.29f?count-5+int(5*random()):int((count-5)*random());
                if(i!=count-3&&p.sprout(i)==1)pick=i;
            }
            if(pick<0){p.swept=0;return;}
            *slot={pick,0};++p.brushed;++p.released;
            p.swept=0;p.threshold=73+random()*48;
            f.frame=true;f.rail=f.prev=0;
            n.dirty=true;
        }
        int index=-1;
        for(auto l:pieces){
            ++index;
            if(brush&&index!=pick)continue;
            if(!frame&&!brush){
                float size=n.pull.sprout(index);
                if(size<.05f)continue;
                l.length*=size;l.width*=size;
            }
            // Convert the attachment into a centre of mass exactly once.
            // No anchor correction is performed after release.
            V offset=l.flower?V{}:V{std::sin(l.angle)*l.length*.5f,std::cos(l.angle)*l.length*.5f,0};
            float y=l.p.y/f.height;
            float order=wave<.25f?y:wave<.5f?1-y:wave<.75f?std::abs(y*2-1):1-std::abs(y*2-1);
            Flake p{};
            p.part=l;p.part.p=p.part.p+offset;
            p.lag=.023f+.245f*order+.074f*random();
            p.drift=48*breeze+155*random()-60+(frame?std::clamp((l.p.x-216)*.53f,-112.f,112.f):0.f);
            p.lift=36+96*random();p.spin=(random()*2-1)*(l.flower?3.6f:5.1f);
            p.phase=random()*tau;p.period=3.2f+3.6f*random();
            p.terminal=(l.flower?245.f:295.f)+155*random();
            if(brush){
                p.lag=0;p.drift=82+random()*90;
                p.lift=-std::clamp(n.pull.direction*11.f,-142.f,119.f)+19.f;
                p.spin*=.76f;
            }
            f.parts.push_back(p);
        }
        emitted=unsigned(f.parts.size());landed=0;
        signature=int(seed&0x7fffffffu);falls.push_back(std::move(f));
    }
    // Leaves accelerate into a terminal descent with a crosswind. Contact
    // happens at the work-area floor, then one soft hop, settling and fade.
    void stepFall(Shower& f,const Nest& n,float dt){
        f.age+=dt;
        float target=n.drawer.width-gripWidth;
        if(!f.frame&&f.serial==sequence&&target>=f.rail){
            f.prev=f.rail;
            f.rail=std::min(target,f.rail+std::min(2100.f,540.f+6700*f.age)*dt);
        }else f.prev=f.rail;
        float wind=std::clamp((f.rail-f.prev)/std::max(.001f,dt),0.f,1000.f);
        for(auto& l:f.parts){
            auto& b=l.part;
            auto& p=l.pos;
            float t=f.age-l.lag;
            if(!l.free){
                float sh=step(f.age,0,l.lag);
                p={f.rail+b.p.x+1.55f*std::sin(34*f.age+l.phase)*sh,b.p.y,0};
                l.angle.z=.2f*sh*std::sin(34*f.age+l.phase);
                if(t<=0)continue;
                l.free=true;l.vx=l.drift+.21f*wind;l.vy=-l.lift;
            }
            float floor=(f.screen.bottom-f.top)/f.unit-(b.flower?b.length:b.width)-.8f;
            float minX=(f.direction>0?f.screen.left-f.edge:f.edge-f.screen.right)/f.unit;
            float extent=b.flower?b.length:std::max(4.f,b.length*.7f);
            float maxX=minX+(f.screen.right-f.screen.left)/f.unit-extent;
            minX+=extent;
            for(float left=std::min(dt,t);left>0;){
                float a=std::min(left,.011f);left-=a;l.life+=a;
                float phase=l.period*l.life+l.phase;
                // Only a glancing catch near a free outer lobe. Keep the
                // real falling mesh, so the same leaf can slide off again.
                auto& zy=pet[1];
                const float k=f.unit;
                if(l.tucked>0){
                    float rad=b.flower?b.length:.49f*b.length;
                    const float ratio=std::max(0.f,1-l.tucked/.46f);
                    const auto body=zy.last+(zy.now-zy.last)*(1-left/dt);
                    const float dx=f.direction*l.grasp*(zy.rx/k+rad)*(.99f+.08f*std::sin(pi*ratio));
                    V palm{(body.x-f.edge)*f.direction/k+dx,(body.y-f.top)/k+zy.ry/k*(.42f-.21f*std::sin(pi*ratio)),0};
                    if(zy.visible&&zy.canCup&&!zy.inside&&length(palm-p)<zy.ry/k*.84f&&
                        palm.x>minX&&palm.x<maxX&&palm.y<floor){
                        p=p+(palm-p)*(1-std::exp(-31*a));l.tucked-=a;
                        if(l.tucked>0)continue;
                    }
                    l.tucked=0;l.kick=.45f;l.vx=f.direction*l.grasp*115;l.vy=-55;l.deflect=f.direction*l.grasp;
                }
                if(!l.touched){
                    l.vy+=(l.terminal*(1+.15f*std::sin(phase))-l.vy)*(1-std::exp(-3.65f*a));
                    float wind=114*std::cos(phase)+.34f*l.drift;
                    float repel=step(l.kick,0,.38f);
                    // Fall clear of the head before the crosswind can
                    // reverse the deflection and set up another bounce.
                    float drift=step(l.coast,0,.45f);
                    wind=wind*(1-drift)+(l.deflect*70+33*std::cos(phase))*drift;
                    float slide=134+83*step(l.escape,0,.27f);
                    l.vx+=(wind*(1-repel)+l.deflect*slide*repel-l.vx)*(1-std::exp(-2.95f*a));
                }else{
                    l.rest+=a;l.vy+=1250*a;l.vx*=std::exp(-10*a);
                }
                V before=p;
                p.x+=a*l.vx;p.y+=a*l.vy;
                if(p.x<minX&&l.vx<0)l.vx*=-.44f;
                if(p.x>maxX&&l.vx>0)l.vx*=-.44f;
                p.x=std::clamp(p.x,minX,std::max(minX,maxX));
                l.kick=std::max(0.f,l.kick-a);
                l.escape=std::max(0.f,l.escape-a);
                l.coast=std::max(0.f,l.coast-a);
                for(int i:{0,1}){
                    auto& r=pet[i];
                    if(!r.visible||l.touched)continue;
                    float k=f.unit,d=f.direction;
                    float radius=(b.flower?b.length:.49f*b.length);
                    float rx=r.rx/k+radius,ry=r.ry/k+radius;
                    auto centre=[&](float frac){
                        auto q=r.last+(r.now-r.last)*frac;
                        return V{d*(q.x-f.edge)/k,(q.y-f.top)/k,0};
                    };
                    auto c=centre(1-left/dt),old=centre(std::max(0.f,1-(left+a)/dt));
                    auto norm=[&](V v){return V{v.x/rx,v.y/ry,0};};
                    V q=norm(before-old),delta=norm(p-c)-q;
                    if(!r.lock&&q.y<-.91f&&q.y>-4.3f&&std::abs(q.x)<2.55f&&l.vy>0){
                        r.watching=.74f;r.lock=.86f;++r.seen;
                        r.gaze=d*std::clamp(q.x,-1.f,1.f);
                    }
                    if(i==1&&r.canCup&&!r.inside&&!r.cupping&&!l.contacts&&l.vy>0&&
                       q.y<.40f&&q.y+delta.y>=.18f&&std::abs(q.x)>.988f&&std::abs(q.x)<1.15f&&
                       p.y+ry*.31f<floor&&p.x>minX+.10f*rx&&p.x<maxX-.10f*rx){
                        l.tucked=.46f;l.grasp=r.palm=(q.x>0?d:-d);
                        r.cupping=.57f;++r.catches;l.contacts|=2;l.spin*=.23f;
                        l.vx=l.vy=0;break;
                    }
                    float u=std::clamp(-dot(q,delta)/std::max(1.e-6f,dot(delta,delta)),0.f,1.f);
                    V nearest=q+delta*u;
                    if(dot(nearest,nearest)>1)continue;
                    if(dot(q,q)>1){
                        float discriminant=std::max(0.f,1-dot(nearest,nearest));
                        float root=std::max(0.f,u-std::sqrt(discriminant/std::max(1.e-6f,dot(delta,delta))));
                        nearest=q+delta*root;
                    }
                    V dir=length(nearest)<.01f?V{0,-1,0}:unit(nearest);
                    if(dir.y<-.65f&&std::abs(dir.x)<.12f)dir=unit({l.spin>0?.13f:-.13f,dir.y,0});
                    // Retain the unused tangential motion after first impact.
                    // Discarding it pins flakes between two close silhouettes.
                    V tangent{-dir.y,dir.x,0};
                    float stride=dot(norm(p-c)-dir,tangent);
                    dir=unit(dir+tangent*std::clamp(stride,-.35f,.35f));
                    p={c.x+dir.x*(rx+.25f),c.y+dir.y*(ry+.25f),0};
                    float sign=dir.x>=0?1.f:-1.f;
                    if((p.x<minX||p.x>maxX||p.y>floor)&&c.y+ry>floor){
                        sign=c.x<(maxX+minX)*.5f?1.f:-1.f;
                        p.x=c.x+sign*(rx+.4f);p.y=std::min(p.y,floor-.6f);
                    }
                    // When the two expanded silhouettes touch, independent
                    // pushes point back into the same crevice. Use their
                    // shared upper envelope and keep the release direction
                    // until the flake clears the second crown.
                    auto& mate=pet[1-i];
                    V other{d*(mate.now.x-f.edge)/k,(mate.now.y-f.top)/k,0};
                    float ox=mate.rx/k+radius,oy=mate.ry/k+radius;
                    float gap=std::abs(other.x-c.x);
                    bool between=mate.visible&&gap<rx+ox+2*radius&&std::abs(other.y-c.y)<.76f*(ry+oy)&&
                        (c.x-p.x)*(other.x-p.x)<0&&p.y<std::max(c.y,other.y)+.04f*ry;
                    bool below=p.y>=c.y&&(!mate.visible||p.y>=other.y||gap>rx+ox);
                    bool seam=!below&&between&&(std::abs(other.x-p.x)<ox+1.f||l.contacts);
                    bool wall=(sign<0&&c.x-rx<=minX)||(sign>0&&c.x+rx>=maxX);
                    if(seam){
                        auto ceiling=[&](V center,float w,float h){
                            float x=(p.x-center.x)/w;
                            if(std::abs(x)<1)p.y=std::min(p.y,center.y-h*std::sqrt(1-x*x)-.25f);
                        };
                        ceiling(c,rx,ry);ceiling(other,ox,oy);
                    }
                    bool returning=(l.contacts&(1<<i))&&l.kick<=0;
                    l.coast=1.38f;
                    if(below){
                        // Once past the widest point, slide down the flank.
                        // A new upward impulse here would hit the underside.
                        l.vy=std::max(48.f,l.vy);
                        l.vx=sign*std::min(42.f,std::abs(l.vx));
                        l.deflect=sign;
                        continue;
                    }
                    if((seam||wall||returning)&&!l.escape){
                        if(wall)sign=-sign;
                        else if(seam){
                            sign=other.x>c.x?1.f:-1.f;
                            if(other.y-oy<c.y-ry)sign=-sign;
                        }
                        float reach=seam?std::max(rx,ox)+gap*.56f:rx;
                        if(p.x+sign*reach>maxX)sign=-1;
                        if(p.x+sign*reach<minX)sign=1;
                        float top=seam?std::min(c.y-ry,other.y-oy):c.y-ry;
                        float rise=std::clamp(p.y-top+8.f,8.f,ry*1.55f);
                        // Compensate for air drag over the short upward arc.
                        l.vy=-std::sqrt(2*3.65f*l.terminal*rise)-2.9f*rise;
                        l.vx=sign*std::clamp(reach*2.9f,90.f,245.f);
                        l.spin=sign*3.4f;
                        l.deflect=sign;l.escape=.61f;l.kick=.85f;
                    }
                    if(l.kick<=0||!(l.contacts&(1<<i))){
                        if(!r.hit&&!(l.contacts&(1<<i))){
                            r.hit=.86f;r.side=sign*d;r.bloom=b.flower;
                            r.lock=.71f;++r.hits;
                        }
                        l.contacts|=1<<i;
                        if(l.escape>0)continue;
                        l.spin=std::clamp(l.spin+sign*(i?1.55f:2.65f),-7.f,7.f);
                        l.vy=-std::clamp(std::abs(l.vy)*.28f,31.f,116.f);
                        l.kick=.49f;
                    }
                    if(l.escape>0)continue;
                    l.deflect=sign;
                    l.vx=sign*std::max(i?105.f:129.f,std::abs(l.vx)*.75f);
                }
                if(p.y>=floor&&l.vy>0){
                    p.y=floor;
                    if(!l.touched){
                        l.vy*=-.16f;l.touched=true;
                        if(f.serial==sequence)++landed;
                    }else l.vy=0;
                }
            }
            const float h=step(l.life,0,.23f),phase=l.period*l.life+l.phase;
            const float flat=step(l.rest,0,.21f);
            float az=l.spin*(l.life-l.rest)+.69f*std::sin(phase)*h;
            if(!b.flower){
                float goal=b.angle-pi*.5f;
                az+=std::remainder(goal-az,pi)*flat;
            }
            l.angle={h*(.78f*std::sin(phase)+flat*.43f)*(1-.73f*flat),
                     h*(b.flower?.8f:1.4f)*std::cos(phase*.84f)*(1-flat),az};
            l.alpha=1-step(l.rest,.13f,.52f+.08f*std::cos(l.phase));
            l.size=.72f+.28f*l.alpha;
        }
        auto& v=f.parts;
        v.erase(std::remove_if(v.begin(),v.end(),[](const Flake& l){return l.alpha<=0;}),v.end());
    }

    // Batch real 3D geometry in small cells. No cached images, and no
    // full-screen D3D target or depth buffer for a handful of moving leaves.
    struct Cell { int x,y;unsigned opacity; };
    void render(Nest& n){
        if(!ensure(n))return;
        float unit=0;
        for(auto& f:falls)unit=std::max(unit,f.unit);
        int tile=int(std::ceil(39*unit))+4,cols=8;
        int rows=std::max(8,int((count()+falls.size()+7)/8));
        std::vector<Cell> cells;
        int x0=INT_MAX,y0=INT_MAX,x1=INT_MIN,y1=INT_MIN;
        mesh.clear();
        auto pack=[&](size_t index,const Shower& f,V pos,V angle,float scale,float fade){
            if(index==mesh.vertices.size()||fade<=0)return;
            int which=int(cells.size());
            float x=f.edge+f.direction*f.unit*pos.x,y=f.top+f.unit*pos.y;
            int left=int(std::round(x))-tile/2,top=int(std::round(y))-tile/2;
            V delta{tile*(which%cols)+x-left,tile*(which/cols)+y-top,0};
            for(size_t j=index;j<mesh.vertices.size();++j){
                auto& v=mesh.vertices[j];
                v.p=rotate(v.p,angle)*(scale*f.unit);
                v.n=rotate(v.n,angle);
                v.p.x*=f.direction;v.n.x*=f.direction;
                v.p=v.p+delta;
            }
            cells.push_back({left,top,unsigned(std::lround(255*fade))});
            x0=std::min(x0,left);x1=std::max(x1,left+tile);
            y0=std::min(y0,top);y1=std::max(y1,top+tile);
        };
        for(auto& f:falls){
            for(auto& l:f.parts){
                auto first=mesh.vertices.size();
                Sprig model=l.part;model.p={};
                V center{};
                if(!model.flower)center={std::sin(model.angle)*model.length*.5f,std::cos(model.angle)*model.length*.5f,0};
                model.p=-center;
                part(mesh,model);
                pack(first,f,l.pos,l.angle,l.size,l.alpha);
            }
        }
        if(cells.empty())return;
        // Use physical bounds of the source work area even across negative
        // monitor coordinates. Windows outside it must remain untouched.
        auto bounds=falls.front().screen;
        for(const auto& f:falls){
            bounds.left=std::min(bounds.left,f.screen.left);bounds.right=std::max(bounds.right,f.screen.right);
            bounds.top=std::min(bounds.top,f.screen.top);bounds.bottom=std::max(bounds.bottom,f.screen.bottom);
        }
        x0=std::max(bounds.left,x0);x1=std::min(bounds.right,x1);
        y0=std::max(bounds.top,y0);y1=std::min(bounds.bottom,y1);
        int w=x1-x0,h=y1-y0;
        if(w<=0||h<=0)return;
        if(w>image.width||h>image.height){
            if(!image.reserve(std::max(image.width,(w+127)&~127),std::max(image.height,(h+127)&~127)))return;
        }
        const auto& frame=stage.sculpted(mesh,tile*cols,tile*rows,float(tile*cols),float(tile*rows),1);
        std::memset(image.pixels,0,size_t(image.width)*h*4);
        for(int i=0;i<int(cells.size());++i){
            auto c=cells[i];
            for(int y=std::max(c.y,y0);y<std::min(c.y+tile,y1);++y){
                auto src=reinterpret_cast<const BYTE*>(frame.pixels+((i/cols)*tile+y-c.y)*frame.width+i%cols*tile);
                auto dst=image.pixels+4*(image.width*(y-y0));
                for(int x=std::max(c.x,x0);x<std::min(c.x+tile,x1);++x){
                    const auto s=src+4*(x-c.x);
                    if(!s[3])continue;
                    auto d=dst+4*(x-x0);
                    int inv=255-(s[3]*c.opacity+127)/255;
                    for(int j=0;j<4;++j)d[j]=BYTE((s[j]*c.opacity+d[j]*inv+127)/255);
                }
            }
        }
        POINT at{x0,y0},origin{};SIZE size{w,h};BLENDFUNCTION mix{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        if(!UpdateLayeredWindow(window,nullptr,&at,&size,image.dc,&origin,0,&mix,ULW_ALPHA))return;
        if(mapping&&size_t(w)*h<=4096*1536){
            InterlockedIncrement(mapping);
            mapping[1]=w;mapping[2]=h;mapping[3]=x0;mapping[4]=y0;mapping[5]=0;
            for(int y=0;y<h;++y)std::memcpy(mapping+6+w*y,image.pixels+image.width*y*4,w*4);
            InterlockedIncrement(mapping);
        }
        if(!IsWindowVisible(window))ShowWindow(window,SW_SHOWNOACTIVATE);
    }
    void tick(Nest& n,float dt,bool muted){
        if(!muted&&!n.view&&!n.pull.shed&&n.pull.released<4&&n.pull.swept>=n.pull.threshold)
            detach(n,false,true);
        if(!muted&&seen!=n.pull.opening){
            seen=n.pull.opening;detach(n,false);
        }
        if(!muted&&trim!=n.shedFrame){trim=n.shedFrame;detach(n,true);}
        for(auto& r:pet)r.decay(dt);
        if(!active())return;
        if(muted)falls.clear();
        for(auto& f:falls)stepFall(f,n,std::min(.1f,dt));
        falls.erase(std::remove_if(falls.begin(),falls.end(),[](const Shower& f){return f.parts.empty();}),falls.end());
        if(active())render(n);
        else{
            if(window)ShowWindow(window,SW_HIDE);
            image.clear();
        }
    }
};
}
