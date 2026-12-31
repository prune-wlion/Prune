#pragma once
#include "terrain_graph.h"
#include <windows.h>
#include <array>

namespace prune::terrain {
std::string englishReason(const std::string& reason);
struct Marker {
    Point center,goal;
    std::vector<Step> path;
    std::string reason;
    bool target=false; double gravity=1100;
    bool catching=false; Point contact{};
};

// A passive, nonactivating diagnostic window per monitor. All coordinates
// supplied to this painter are physical desktop coordinates, including negatives.
class View {
    std::vector<HWND> layers_;
    double next_=0;
public:
    bool enabled=false;
    ~View(){close();}
    void close();
    void show(HWND owner,const Snapshot&, const Graph&,const std::array<Marker,2>&,
              double now,bool test=false);
};
}
