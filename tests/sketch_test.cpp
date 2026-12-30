#include "sketch_director.h"
#include "life_lab.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <string>
#include <array>
#include <cmath>
using namespace prune;
namespace {
void verify(int limit){
    sketch::Director d;d.random=37631;
    std::set<std::string> titles;
    for(auto item:flair::catalogue)titles.emplace(item.name);
    sketch::Stage stage;
    using namespace sculpt;
    for(int group:{0,1,2}){
        size_t maxV=0;float ymax=-100,move=0,head=0,lowest=0;int samples=0,worst=0;
        std::set<int> cards;
        for(int j=0;j<50;++j)cards.insert(d.pick(group));
        assert(cards.size()==50);
        int last=d.deck[group].last;assert(d.pick(group)!=last);
        std::set<std::array<int,18>> shapes;
        for(int i=0;i<(group==2?limit:50);i++){
            auto name=sketch::title(group,i);
            assert(name&&*name);
            if(!titles.emplace(name).second){std::printf("duplicate %s\n",name);assert(false);}
            std::array<int,18> silhouette{};
            for(int mode=0;mode<3;++mode){
                V prior{};
                for(int j=0;j<=120;++j){
                    float u=j/120.f;
                    stage.reset(i,u,mode==0?105:mode==1?160:247,group==2?(mode==0?62.f:mode==1?82.f:119.f):100);
                    sketch::perform(group,stage);
                    OrbPoint ball=Orbit::at(3.1f*u+mode*2.094f);
                    stage.finish(mode==1?-1:1,ball);
                    assert(std::isfinite(ball.x+ball.y+ball.z+stage.p.lift+stage.z.stretch));
                    auto& p=stage.p;
                    V q{ball.x+.52f*p.sway+p.bend,ball.y+2*p.lift+1.25f*p.stretch,ball.z};
                    if(j&&length(q-prior)>move){move=length(q-prior);worst=i;}
                    lowest=std::min(lowest,q.y-orbRadius*(1+p.orbPulse));
                    prior=q;
                    if(!j||j==120)assert(!p.stretch&&!stage.z.stretch);
                    maxV=std::max(maxV,stage.m.vertices.size());
                    if(j%3==0){
                        for(auto k:stage.m.indices)assert(k<stage.m.vertices.size());
                        for(const auto& v:stage.m.vertices){
                            auto r=v.p;
                            assert(std::isfinite(r.x+r.y+r.z+v.n.x+v.n.y+v.n.z+v.mat.alpha));
                            assert(std::abs(r.x)<560&&std::abs(r.y)<410&&std::abs(r.z)<325);
                            if(v.mat.alpha>.1f)ymax=std::max(ymax,r.y);
                        }
                    }
                    head=std::max({head,p.lift+p.stretch,stage.z.lift+stage.z.stretch});
                    if(mode==1&&j%18==0&&j&&j<120){
                        auto n=(j/18-1)*3;
                        silhouette[n]=int(stage.m.vertices.size());
                        if(!stage.m.vertices.empty()){
                            auto& r=stage.m.vertices[stage.m.vertices.size()/2].p;
                            silhouette[n+1]=std::lround(r.x);silhouette[n+2]=std::lround(r.y);
                        }
                    }
                    ++samples;
                }
            }
            assert(silhouette!=decltype(silhouette){});
            assert(shapes.insert(silhouette).second);
        }
        std::printf("cast %d distinct %zu samples %d maxVerts %zu bottom %.2f crownChange %.2f maxOrbStep %.3f at %d minBall %.3f\n",
            group,shapes.size(),samples,maxV,ymax,head,move,worst,lowest);
        std::fflush(stdout);
        assert(maxV<16000&&ymax<=.05f&&head<.42f&&lowest>=-1.001f&&move<.69f);
    }
}
void autonomy(){
    life::Lab home(73889);
    sketch::Director d;
    int starts[3]{},ends[3]{},on=0;
    for(int k=0;k<2*3600*30;k++){
        home.tick(1.f/30);
        int old=d.cast;
        d.tick(home.brain,home.world());
        if(d.active()){
            if(d.cast!=old)starts[d.cast]++;
            assert(!home.brain.link.active()&&!home.brain.prop.present);
            if(k%3==0){Pose p;OrbPoint ball;assert(d.apply(d.owner(),p,ball));}
            ++on;
        }
        if(old>=0&&!d.active()&&d.stage.u>.95f)ends[old]++;
    }
    std::printf("2 h regular decisions / Prune %d of %d zy %d of %d duet %d of %d, %.1f s on stage\n",
        ends[0],starts[0],ends[1],starts[1],ends[2],starts[2],on/30.f);
    std::fflush(stdout);
    for(int n=0;n<3;++n)assert(ends[n]>0);
    for(int group=0;group<3;group++){
        life::Lab fixture(3107);
        auto& b=fixture.brain;
        auto w=fixture.world();
        int actor=group==1;
        auto& a=b.pauses.scene[actor];
        a={flair::idOf(group,0),1,0,2.4f,0};
        if(group==2){b.pauses.scene[1]=a;b.pauses.scene[1].side=-1;}
        sketch::Director play;
        play.tick(b,w);assert(play.active());
        w.reserved=1u<<actor;
        play.tick(b,w);assert(!play.active());
    }
}
}
int main(int argc,char** argv){
    verify(argc>1?std::atoi(argv[1]):50);
    if(argc==1||argc>2)autonomy();
}
