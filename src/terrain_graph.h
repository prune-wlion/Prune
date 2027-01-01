#pragma once
#include "terrain_types.h"

namespace prune::terrain {
// Interior ledges allow a quicker travelling gait. Ballistic launch speeds,
// user-selected gravity and ordinary window movement remain unchanged.
inline double travelSpeed(const Surface& surface,const Ability& pet){
    const bool inside=surface.interior!=Interior::None;
    if(!horizontal(surface.kind))return pet.tempo*pet.climb*(inside?1.22:1.);
    return pet.tempo*pet.speed*(inside?(pet.zy?1.30:1.38):1.);
}
class Graph {
public:
    std::vector<Surface> surfaces, occluded;
    std::vector<Step> links; // Geometric contacts, before pet-specific clearance and jump tests.
    // The first visible landing below each part of an internal rail.
    struct Descent { int from,to; double left,right; };
    std::vector<Descent> descents;

    void build(const Snapshot& snapshot);
    // Only the upper screen's floor can be crossed deliberately. Use
    // physical screen seams and keep both DPI-dependent body sizes inside.
    bool stacked(int upper,int lower)const;
    double scale(int from,int to)const;
    // Physically possible direct ledge crossings, not all-pairs graph edges.
    std::vector<Step> exits(int from,Point foot,const Ability& pet)const;
    Route plan(int from, Point start, int to, Point goal, const Ability& ability) const;

private:
    std::vector<Box> bounds_;
    std::vector<Display> monitors_;
};
}
