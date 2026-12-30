// Per-second histograms, no artificial reunions or periodically hidden pets.
#include "life_lab.h"
#include <cstdio>
#include <algorithm>
#include <cassert>
#include <cstring>
using namespace prune::life;
int main(int argc,char** argv){
    const bool compare=argc==2&&!std::strcmp(argv[1],"--baseline");
    for(int width:{1440,2560,3840}){
        for(int variant=0;variant<3;variant++){
            const bool solo=variant==2;
            const int length=6*3600;
            int count[2][10]{},mid[2]{},edge[2]{},away[2]{},onWall=0;
            for(unsigned seed:{52u,334u,61536u}){
                Lab l(seed);
                l.both=!solo;
                for(int i:{0,1}){
                    auto& pos=l.world()[i].pos;
                    int h=(i?39:48)*(width==3840?2:1);
                    pos.screens({{0,0,width,1080,96}});
                    const bool left=i==(variant%2);
                    pos.restore(left?0:width-1,1080,h,true);
                    pos.restore(left?pos.minX():pos.maxX(),pos.floorY(),h,true);
                }
                int dwell[2]{};
                for(int sec=0;sec<length;sec++){
                    l.advance(1);
                    onWall+=!solo&&l.z.pos.clingSide()!=0;
                    for(int i=0;i<=int(!solo);i++){
                        auto& p=l.world()[i].pos;
                        float u=float(p.x()-p.minX())/std::max(1,p.maxX()-p.minX());
                        count[i][std::clamp(int(10*u),0,9)]++;
                        mid[i]+=(u>=.25f&&u<=.75f);
                        bool outer=u<=.1f||u>=.9f;
                        edge[i]+=outer;
                        if(outer)away[i]=std::max(away[i],++dwell[i]);else dwell[i]=0;
                    }
                }
            }
            for(int i=0;i<=int(!solo);i++){
                float ratio=100.f/(3*length);
                std::printf("screen %d %s %s | outer %.2f%% middle %.2f%% longest %ds wall %ds |",width,
                  solo?"solo":variant?"zy-left":"zy-right",i?"zy":"Prune",edge[i]*ratio,mid[i]*ratio,away[i],i?onWall:0);
                for(int n:count[i])std::printf(" %.1f",n*ratio);
                std::puts("");std::fflush(stdout);
                if(!compare){
                    assert(mid[i]*ratio>28 && edge[i]*ratio<33);
                    assert(away[i]<360);
                    if(i)assert(onWall>0);
                }
            }
        }
    }
}
