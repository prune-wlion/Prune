#include "sketch_director.h"
#include "sketch_plum.h"
#include "sketch_bean.h"
#include "sketch_duo.h"

namespace prune::sketch {
const char* title(int cast,int id){
    if(cast<0||cast>2||id<0||id>=count)return "";
    const auto* name=cast==0?plum::titles[id]:cast==1?bean::titles[id]:duo::titles[id];
    return name?name:"";
}
void perform(int cast,Stage& s){
    if(cast==0)plum::act(s);
    if(cast==1)bean::act(s);
    if(cast==2)duo::act(s);
}

int Director::pick(int group){
    auto& d=deck[group];
    if(d.used.all())d.used.reset();
    int best=-1;unsigned high=0;
    for(int i=0;i<count;i++)if(!d.used[i]&&i!=d.last){
        unsigned v=draw();
        if(best<0||v>high){best=i;high=v;}
    }
    d.last=best;d.used.set(best);return best;
}
void Director::tick(life::Life& brain,life::Context w){
    auto& book=brain.pauses;
    const int i=book.scene[0].active()?0:1;
    auto& moment=book.scene[i];
    const bool both=moment.active()&&moment.pair();
    const bool usable=moment.active()&&w.enabled&&!w.busy&&!w.focus&&!w.f.queued&&
        !brain.link.active()&&!brain.prop.present&&w.f.scene==Friendship::Free&&
        w.ready(i)&&brain.m[i].node.id<0&&(i||w.green)&&(!both||
        (w.pair()&&book.scene[1].active()&&w.ready(1)&&brain.m[1].node.id<0&&
         w.side(0)==moment.side));
    if(!usable){
        if(active())book.stop();
        cast=observed=-1;elapsed=-1;return;
    }
    const int group=both?2:i;
    const float h=float(w[i].pos.height());
    const float gap=both?100.f*w.distance()/h:0;
    const float zh=both?100.f*w.z.pos.height()/h:100;
    const bool start=observed!=moment.id||moment.age<elapsed;
    observed=moment.id;elapsed=moment.age;
    if(start){
        cast=-1;
        if(!random)random=(book.random^0xbc62d491u)|1u;
        if(moment.age>.18f||brain.now<until||brain.now<deck[group].due)return;
        const auto& pos=w[i].pos;
        side=moment.side;
        if(both){
            if(zh<62||zh>119||gap<105||gap>247||std::abs(pos.y()+h*.5f-w.z.pos.y()-w.z.pos.height()*.5f)>4)return;
        }else{
            // Keep the prop on the free side. A second resident can keep
            // walking or playing, without being recruited as a forced actor.
            if(w.pair()&&w.distance()<2.4f*h)side=-w.side(i);
            float space=side>0?pos.maxX()-pos.x():pos.x()-pos.minX();
            if(space<1.04f*h)return;
        }
        // Preserve smaller idle gestures between the larger events.
        if(deck[group].last>=0&&draw()%100>=(both?81u:67u))return;
        cast=group;sceneId=moment.id;
        int index=pick(group);
        float seconds=both?5.6f:4.8f;
        for(int a:{0,1})if(plays(a)){
            book.scene[a].duration=seconds;
            brain.m[a].wait=std::max(brain.m[a].wait,seconds+.18f);
        }
        until=brain.now+seconds+4.;
        deck[group].due=brain.now+seconds+(both?10:16)+draw()%9;
        stage.id=index;
        brain.log(life::Text(cast==2?"一起 · ":cast?"zy · ":"Prune · ")+title(group,index));
    }
    if(!active()||cast!=group||moment.id!=sceneId){cast=-1;return;}
    stage.reset(stage.id,moment.age/moment.duration,gap,zh);
    perform(cast,stage);
    hand=w.p.orbit.point();
    stage.finish(side,hand);
}
}
