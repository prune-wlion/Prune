#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>

namespace prune::ui {
// All three popups and the always-on timer use one UI-thread clock.
// Capture the current position before reversing, even between frames.
struct Language {
    using Clock=std::chrono::steady_clock;
    bool english=false;
    float from=0;
    Clock::time_point start{};
    void load(bool en){english=en;from=float(en);}
    float position()const{
        if(from==float(english))return from;
        float t=std::chrono::duration<float>(Clock::now()-start).count()/.302f;
        return std::clamp(from+(english?t:-t),0.f,1.f);
    }
    void toggle(){
        from=position();start=Clock::now();english=!english;
    }
};
inline Language language;

struct Caption {
    float position=language.position();
    bool en()const{return position>=.5f;}
    bool moving()const{return position!=float(language.english);}
    bool advance(){
        if(!moving())return false;
        position=language.position();return true;
    }
    uint32_t tint(uint32_t color)const{
        const float a=std::min(1.f,std::abs(2*position-1)*1.16f);
        return (color&0xffffff)|(uint32_t(std::lround((color>>24)*a*a*(3-2*a)))<<24);
    }
};
} // namespace prune::ui
