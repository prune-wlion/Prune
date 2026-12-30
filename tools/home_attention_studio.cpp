// Production room meshes, camera, hit testing and actor drawing. A controlled
// fixture keeps both residents seated so each receives the same three taps.
#include "little_world.h"
#include "nest_cube.h"
#include "nest_camera.h"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace prune;
using namespace prune::world;
int main(int argc,char** argv){
    if(argc!=2)return 1;
    Renderer primary;primary.init();
    Engine home;home.main=&primary;home.stage.share(primary);
    auto& s=home.s;layout(s,0);s.open=true;s.time=2.14;
    for(auto k:{Find,Reunion,Peace})s.stories[k]=1;
    for(int i:{0,1}){
        auto& a=s.pet[i];a.site=Inside;a.action=Lounge;
        a.x=s.furniture[Sofa].gx()+(i?29:-29);a.worldY=397;
        a.weight=1;a.furniture=Sofa;
    }
    auto& room=home.room;
    auto& shell=home.shell;
    auto& live=home.furnitureScene;
    auto& front=home.foreground;
    room.shell(shell,s);cube::foundation(shell,s);
    constexpr int size=720;
    std::vector<unsigned char> rgb(size*size*3);
    FILE* f=std::fopen(argv[1],"wb");
    if(!f)return 2;
    for(int k=0;k<360;++k){
        s.time+=1./30;
        auto step=[](float u){u=std::clamp(u,0.f,1.f);return u*u*(3-2*u);};
        float turn=step((k-213.f)/72.f)-step((k-299.f)/60.f);
        s.yaw=-.79f*turn;s.pitch=.44f*turn;
        auto& tap=room.feedback;
        tap.age+=1.f/30;
        home.notice.tick(1.f/30,s);
        for(int i:{0,1}){
            auto& a=s.pet[i];
            a.phase=.5f+.4f*std::sin(.93f*s.time+i);
            a.pose.stretch=.015f*std::sin(s.time*(i?2.6f:1.7f)+i);
        }
        live.clear();front.clear();
        room.model(live,s,false);cube::rug(live,s);cube::entry(live,s,0);
        room.model(front,s,true);
        NestCamera lens(s);
        if(k==15||k==86||k==156){
            auto q=k==15?lens.project(130,255,-82):k==86?lens.project(240,309,-179):lens.project(286,339,-186);
            if(!room.tap(s,q.x,q.y,shell,live,front)||!home.notice.hear(tap,s))return 3;
            std::printf("frame %d both=%d cue=%d\n",k,home.notice.actors,int(home.notice.cue));
            assert(home.notice.actors==3);
        }
        room.respond(live,front);
        Pose p,z;
        NestActor plum=home.body(0,p),bean=home.body(1,z);
        const auto& image=home.stage.nest(shell,live,front,size,s.yaw,lens.k,&plum,&bean,1,s.pitch);
        for(int j=0;j<size*size;++j){
            auto fg=image.pixels[j];
            for(int c=0;c<3;++c){
                unsigned bg=c==0?238:c==1?239:246;
                rgb[3*j+c]=std::min(255u,((fg>>(8*c))&255)+bg*(255-(fg>>24))/255);
            }
        }
        std::fwrite(rgb.data(),1,rgb.size(),f);
    }
    std::fclose(f);
}
