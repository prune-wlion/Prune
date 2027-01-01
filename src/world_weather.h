#pragma once
#include "world_types.h"
#include <cmath>

namespace prune::world {
// Shared focus of attention in a pane, in fractions of its half-width and
// half-height, with Y down. The renderer applies weatherPower separately.
struct WeatherCue {float u=0,v=0,strength=0;};
inline WeatherCue weatherCue(const State& s,double lag=0){
    constexpr double period[]={1,2.26,4.42,4.14,5.06,5.7,8.4,5.2,9.84};
    if(s.weather< Rain||s.weather>Moonlight)return {};
    const double clock=(s.time-lag)/period[s.weather];
    const float n=float(clock-std::floor(clock));
    constexpr float tau=6.28318530718f;
    auto ramp=[](float u){u=std::clamp(u,0.f,1.f);return u*u*(3-2*u);};
    const auto gate=[&](float end){return ramp(n/.075f)*ramp((end-n)/.12f);};
    const float a=tau*n;
    switch(s.weather){
    case Rain:return {.39f-.55f*n,-.72f+1.51f*n*n,gate(.99f)};
    case Wind:return {.8f-1.6f*n,-.26f+.41f*n+.19f*std::sin(a),gate(1)};
    case Leaves:return {.64f-1.26f*n+.12f*std::sin(2*a),-.62f+1.37f*n-.1f*std::sin(a),gate(1)};
    case Snow:return {-.24f+.20f*std::sin(2*a-.4f),-.74f+1.53f*n,gate(1)};
    case Shooting:{
        const float f=ramp(n/.41f);
        return {.54f-1.26f*f,-.57f+.86f*f,gate(.445f)};
    }
    case Rainbow:return {-.74f*std::cos(a),.36f-.9f*std::abs(std::sin(a)),.81f+.19f*std::sin(a)};
    case Fireflies:return {.64f*std::sin(a),.14f+.32f*std::sin(2*a-.72f),.23f+.77f*ramp(.5f+.5f*std::cos(2*a))};
    case Moonlight:return {.22f+.09f*std::sin(a),-.44f+.04f*std::cos(a),.75f+.22f*std::sin(a)};
    default:return {};
    }
}
// The star crosses the arch first. The porthole catches a shorter,
// delayed glint. Sampling the same clock for trail and pupils keeps
// reactions continuous across a camera turn.
inline WeatherCue paneCue(const State& s,bool round,double lag=0){
    if(!round||s.weather!=Shooting)return weatherCue(s,lag);
    auto cue=weatherCue(s,lag+1.16);
    cue.u=cue.u*.69f-.08f;cue.v=cue.v*.56f+.11f;
    cue.strength*=.73f;
    return cue;
}
} // namespace prune::world
