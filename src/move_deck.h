#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace prune {
// Every autonomous performance has exactly one ticket. Neither enabling an
// option nor hiding zy resets the other tickets or rerolls the remaining bag.
struct MoveDeck {
    enum Index { Plum=0, Bean=15, Together=30, PlumFace=45, BeanFace=55, Prop=65,
        Chase=80, Greet, Recall, Visit, Peek, Mirror, Duet, Rally, Spar, Roam,
        RestBoth, SleepBoth, Jump, Roll, PlumRest, PlumJoy, PlumShy, PlumDeadpan,
        BeanRest, BeanJoy, BeanShy, BeanDeadpan, PlumNap, BeanNap, TwinCap, Extra, Count=Extra+30 };
    std::array<bool,Count> played{};
    int previous=-1;
    static int cast(int n) {
        if(n>=Extra)return 1+(n-Extra)/10;
        if(n==PlumNap||n<Bean || (n>=PlumFace&&n<BeanFace) || n==Roam || (n>=Jump&&n<BeanRest))return 1;
        if(n<Together || (n>=BeanFace&&n<Prop) || (n>=BeanRest&&n<=BeanDeadpan)||n==BeanNap)return 2;
        return 3;
    }
    static bool eligible(int n,bool pair,bool green,bool canNap=true){
        return (pair||cast(n)==1)&&(green||n!=Rally)&&(canNap||n>=Extra||(n!=SleepBoth&&n<PlumNap));
    }
    int take(unsigned& state,bool pair,bool green,bool canNap=true) {
        int choices[Count],count=0;
        for(int pass=0;pass<2&&!count;++pass) {
            for(int i=0;i<Count;++i)if(eligible(i,pair,green,canNap)){
                if(pass)played[i]=false;
                if(!played[i]&&(!pass||previous!=i)) choices[count++]=i;
            }
        }
        // Rejection sampling avoids rounding bias for non-power-of-two counts.
        const uint32_t bound=0xffffffffu-(0xffffffffu%count);
        uint32_t r;
        if(!state)state=0x31415926u;
        do {
            state^=state<<13;state^=state>>17;state^=state<<5;
            r=state-1;
        }while(r>=bound);
        previous=choices[r%count];
        played[previous]=true;
        return previous;
    }
};
}
