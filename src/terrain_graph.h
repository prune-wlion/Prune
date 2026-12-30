#pragma once
#include "terrain_types.h"

namespace prune::terrain {
class Graph {
public:
    std::vector<Surface> surfaces, occluded;
    std::vector<Step> links; // Geometric contacts, before pet-specific clearance and jump tests.

    void build(const Snapshot& snapshot);
    // Physically possible direct ledge crossings, not all-pairs graph edges.
    std::vector<Step> exits(int from,Point foot,const Ability& pet)const;
    Route plan(int from, Point start, int to, Point goal, const Ability& ability) const;

private:
    std::vector<Box> bounds_;
};
}
