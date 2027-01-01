// No window, capture, live input or installed profile. Use the production
// reservation bits and both real movement controllers in both directions.
#ifdef NDEBUG
#error "Enable assertions for the independence checks"
#endif
#include "life_lab.h"
#include <cassert>
#include <cstdio>

using namespace prune;
using namespace prune::life;
namespace {
constexpr float dt=1.f/60;
void advance(Context w,Life& brain,int frames){
    for(int k=0;k<frames;++k){
        brain.tick(dt,w);
        for(int i:{0,1})if(!(w.reserved&(1u<<i))){
            w[i].pos.tick(dt);
            w[i].motion.quiet(true);
            w[i].motion.tick(dt,0,0,false,0,0);
        }
    }
}
void walk(Lab& room,int i){
    auto w=room.world();
    room.brain.schedule(w,i,S(signals::PeekAhead),Walk);
    room.brain.move(w,i,w[i].pos.x()+(i?220:-220),2.2f);
    assert(room.brain.m[i].node.walk&&w[i].pos.moving());
}
void occupation(int i,bool grab){
    Lab room(3231);
    auto w=room.world();auto& b=room.brain;
    const int j=1-i;
    walk(room,j);
    b.schedule(w,i,S(signals::Daydream),Relax);
    auto& free=b.m[j];auto& taken=b.m[i];
    const auto start=w[j].pos.x(),id=free.node.id;
    const auto memory=free.memory.size();
    const auto random=free.random;
    const auto wait=free.wait;
    const int deferred=free.deferred;
    const unsigned bit=1u<<i;
    if(grab){
        b.interruptActors(w,bit,"pointer");
        w[i].pos.grab(w[i].pos.x(),w[i].pos.y());
    }
    w.reserved=bit;
    if(!grab)b.interruptActors(w,bit,"door");
    assert(free.node.id==id&&free.random==random&&free.wait==wait&&free.deferred==deferred);
    assert(taken.node.id<0&&taken.recall("中断",b.now)>0);
    const float cooldown=taken.wait;
    advance(w,b,21);
    assert(free.node.id==id&&free.node.walk&&free.memory.size()==memory);
    assert(w[j].pos.moving()&&std::abs(w[j].pos.x()-start)>4);
    assert(taken.wait==cooldown&&taken.node.id<0&&b.stats.interruptions==1);
    // Exercise fresh decisions during a long hold, not just inertia.
    advance(w,b,60*34);
    assert(b.stats.completions>=2&&taken.node.id<0&&taken.wait==cooldown);
    assert(!free.recall("中断",b.now)&&!w.pair());
    if(grab)w[i].pos.release(1.f);
}
void personalProp(int owner){
    Lab room(440);
    auto& b=room.brain;auto w=room.world();
    assert(b.request(w,owner,Use));
    const auto item=b.prop.item;
    b.schedule(w,1-owner,S(signals::Survey),Explore);
    w.reserved=1u<<(1-owner);
    advance(w,b,120);
    assert(b.link.goal==Use&&b.link.step==Inspect&&b.prop.item==item);
    assert(b.prop.present&&b.prop.owner==owner&&b.m[1-owner].node.id<0);
    assert(!b.m[owner].recall("中断",b.now));
    advance(w,b,60*20);
    assert(b.stats.objects[item]==1&&b.stats.completions>=1);
    // Conversely, touching the owner releases the prop but not the observer.
    Lab other(441);
    auto& life=other.brain;auto ctx=other.world();
    assert(life.request(ctx,owner,Use));
    life.schedule(ctx,1-owner,S(signals::Survey),Explore);
    life.interruptActors(ctx,1u<<owner,"owner");
    assert(!life.link.active()&&life.prop.item<0&&life.m[1-owner].node.id==S(signals::Survey));
}
void invitations(int lead){
    Lab room;
    auto w=room.world();auto& b=room.brain;
    walk(room,1-lead);
    assert(b.request(w,lead,Meet)&&b.link.step==Asking);
    b.interruptActors(w,1u<<lead,"unanswered");
    assert(!b.link.active()&&w[1-lead].pos.moving()&&b.m[1-lead].node.walk);
    assert(!b.m[1-lead].recall("中断",b.now));
    Lab pair;
    for(auto& m:pair.brain.m)m.needs={.95f,.93f,.90f,.91f,.90f,.08f};
    pair.brain.bond={.81f,.90f,.83f,.02f};
    pair.inject("borrow",0);
    for(int count=0;count<60*30&&pair.brain.link.step!=Catching;++count)pair.tick(dt);
    auto& both=pair.brain;
    assert(both.link.step==Catching&&both.prop.orb());
    both.interruptActors(pair.world(),1u<<lead,"shared");
    assert(!both.active()&&!both.prop.present&&both.prop.item<0);
    assert(both.stats.reclaimed==1&&both.stats.interruptions==1);
}
void patience(int lead){
    Lab room;
    auto w=room.world();auto& b=room.brain;
    int other=1-lead;
    w[other].motion.perform(Action::Rest);
    b.schedule(w,other,S(signals::EnjoyQuiet),Relax,13.f);
    assert(b.request(w,lead,Help));
    for(int k=0;k<60*11&&b.link.active();++k)room.tick(dt);
    assert(b.stats.timeouts==0&&!b.link.active()&&b.prop.item<0);
    assert(b.m[other].node.id==S(signals::EnjoyQuiet)&&b.m[other].node.t>0&&b.m[other].node.t<1);
    assert(w[other].motion.action()==Action::Rest&&!b.m[other].recall("中断",b.now));
    assert(b.m[lead].recall("轻声收手",b.now)>0);
}
void pauses(int i){
    Lab room;
    auto w=room.world();auto& b=room.brain;
    const int j=1-i;
    b.pauses.scene[0]={3,1,.2f,2.f,0};
    b.pauses.scene[1]={32,-1,.2f,2.f,0};
    w.reserved=1u<<i;
    advance(w,b,16);
    assert(!b.pauses.scene[i].active()&&b.pauses.scene[j].age>.4f);
    b.pauses.scene[0]={47,1,.2f,2.f,0};
    b.pauses.scene[1]={47,-1,.2f,2.f,0};
    advance(w,b,1);
    assert(!b.pauses.scene[0].active()&&!b.pauses.scene[1].active());
    b.schedule(w,j,S(signals::Survey),Explore);
    w.focus=true;advance(w,b,1);assert(!b.active());
    w.focus=false;
    w[j].requestSleep();
    advance(w,b,60);
    assert(w[j].asleep()&&!w[j].pos.moving()&&b.m[j].node.id<0);
}
}
int main(){
    for(int i:{0,1}){
        occupation(i,true);occupation(i,false);
        personalProp(i);
        invitations(i);
        patience(i);
        pauses(i);
    }
    std::puts("PASS both directions: held pointer, portal, independent walking/replanning, solo prop, pending invitation, patience, shared orb, gestures, focus, sleep");
}
