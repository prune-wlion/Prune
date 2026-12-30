#pragma once
#include "terrain_types.h"
#include <memory>

namespace prune {
// Non-modal, per-window edge selection. All returned boxes are half-open
// physical screen pixels. Only the overlay receives the drag.
class RailPicker {
public:
    RailPicker();
    ~RailPicker();
    RailPicker(const RailPicker&)=delete;
    RailPicker& operator=(const RailPicker&)=delete;
    bool begin(terrain::Window root,bool pink);
    void cancel();
    bool active()const;
    void tick(double now);
    bool take(terrain::Window& root,terrain::Box& screen,unsigned* dpi=nullptr);
private:
    struct State;
    std::unique_ptr<State> state_;
};
}
