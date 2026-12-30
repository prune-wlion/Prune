#pragma once
#include "terrain_types.h"
#include <memory>

namespace prune::terrain {

// Physical frame and style of one top-level window after visibility filtering.
struct WindowPresentation {
    Box frame;
    bool foreground=false,shell=false,maximized=false;
    unsigned long style=0;
};
bool fullscreenOn(const Display&,const WindowPresentation&);

struct DesktopStats {
    std::uint64_t events=0,scans=0,changed=0,fallback=0,totalUs=0,maxUs=0;
    unsigned hooks=0;
    std::uint64_t tracked=0;
};

// Start, poll and stop on the same GUI thread. Windows delivers out-of-context
// notifications while that thread pumps messages. A timed scan covers missed events.
class Desktop {
public:
    Desktop();
    ~Desktop();
    Desktop(const Desktop&)=delete;
    Desktop& operator=(const Desktop&)=delete;
    bool start(); // false if any hook failed, polling remains available
    void stop();
    bool poll(const Options&,bool force=false);
    // Only current supports may wake the fast, position-only path.
    void watch(Window first,Window second);
    bool motionPending()const;
    const Snapshot& snapshot() const;
    const DesktopStats& stats() const;

    bool candidate(Window hwnd) const; // suitable before applying exclusions
    bool excluded(Window hwnd) const;  // individual exclusion, until destruction
    void exclude(Window hwnd,bool value=true,std::uint64_t generation=0);
    void clearExcluded();
    bool hasExclusions()const;
    void onlyProcess(unsigned long pid); // restrict test fixtures, 0 restores all
private:
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace prune::terrain
