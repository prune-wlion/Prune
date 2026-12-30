#pragma once
#include "terrain_types.h"
#include <algorithm>
#include <cmath>
#include <optional>
namespace prune::terrain {
// A terminal link in physical pixels. The projected sill is *not* solid.
// Only a walkable fragment outside the entrance can host a pre-launch pin.
// direction points away from the house. Zero means no known destination.
struct Doorway {
    Point sill{};
    int direction=0;
    bool docked=false;

    std::optional<Point> contact(const Ability& pet,double lo,double hi,double y,Kind kind)const{
        if(!direction||!horizontal(kind)||pet.height<=0||pet.gravity<=0)return {};
        if(docked){
            if(kind!=Kind::Floor||std::abs(y-sill.y)>1.||sill.x<lo||sill.x>hi)return {};
            return sill;
        }
        const double h=pet.height,rise=y-sill.y;
        const double reach=pet.zy?.71*h:std::min(2.35*h,pet.jump*pet.jump/(2*pet.gravity));
        const double margin=(pet.zy?.59:.46)*h;
        if(rise<-.23*h||rise>reach||hi-lo<2*margin)return {};
        const double x=std::clamp(sill.x+direction*h*(pet.zy?.56:1.32),lo+margin,hi-margin);
        const double run=(x-sill.x)*direction;
        if(run<.27*h||run>(pet.zy?.83:2.12)*h)return {};
        return Point{x,y};
    }
};
}