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
    std::uint64_t samples=0,timeouts=0,probeUs=0;
    unsigned contrastTracks=0; // current published foreground geometry only
    std::uint64_t motionSamples=0,motionUs=0,discardedMotion=0,rowSamples=0;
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
    // An active HWND opts the application into foreground-only discovery.
    // Geometry-only tools and unattended tests pass zero by default.
    bool poll(const Options&,bool force=false,Window active=0);
    // Only current supports may wake the fast, position-only path.
    void watch(Window first,Window second);
    bool motionPending()const;
    void pageActivity(bool wheel);
    bool followingPage()const;
    // Only armed on a confirmed visible separator carrying a pet.
    void dividerPointer(int x,int y,bool down,bool resizing);
    bool sliding()const;
    bool ridingDivider()const;
    const Snapshot& snapshot() const;
    const DesktopStats& stats() const;

    bool candidate(Window hwnd) const; // suitable before applying exclusions
    bool excluded(Window hwnd) const;  // individual exclusion, until destruction
    void exclude(Window hwnd,bool value=true,std::uint64_t generation=0);
    void clearExcluded();
    bool hasExclusions()const;
    bool interior(const WindowInfo&)const;
    bool automatic(const WindowInfo&)const;
    Survey survey(const WindowInfo&)const;
    bool authorize(const WindowInfo&,bool);
    // User-supplied contact strokes are bound to this grant and never persisted.
    bool addRail(const WindowInfo&,Box screen,unsigned inputDpi=0);
    void clearRails(const WindowInfo&);
    unsigned railCount(const WindowInfo&)const;
    void clearInterior();
    std::size_t interiorCount()const;
    void onlyProcess(unsigned long pid); // restrict test fixtures, 0 restores all
private:
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace prune::terrain
