#pragma once
#include "terrain_types.h"
#include <memory>
#include <array>
#include <cstddef>

namespace prune::terrain {
// Per visible client. An independent seam is not a card perimeter or
// an accessibility control. Keep the scanner and tracker in agreement.
inline constexpr std::size_t visualSeamsPerAxis=60;
inline constexpr std::size_t visualCardLimit=48;

// A Seam is the shared edge of two verified adjacent layout regions.
// Its length is relative to the parent, not to the whole application.
enum class InteriorKind { Toolbar, Pane, Separator, Thumb, Status, Seam, BrowserJoint, Card, Popup };

// Six lossy counts of edge transitions in horizontal bands. No pixels,
// colour, text or device data. Only the current and preceding survey use it.
using Contour=std::array<std::uint16_t,6>;
struct InteriorPart {
    Window id=0; // HWND or high-bit traversal slot. Never pass a UIA slot to user32.
    InteriorKind kind=InteriorKind::Toolbar;
    Box rect;
    bool native=false;
    std::vector<Box> masks; // higher siblings, or all overlapping siblings for UIA
    Window direct=0; // verified, same-process direct child for motion updates
    Window moving=0; // same-sized HWND moved between the two geometry reads
    bool supplemental=false; // measured contrast boundaries, below structural evidence
    bool holdOnly=false; // top under a pet; only retain a verified matching rectangle
    Contour contour{};
};
// Client-relative bounds of proven contacts only. No DOM or wheel offset.
struct FootWatch {
    struct Slot {
        Window token=0;
        Box box{};
        Contour contour{};
        // Offset inferred from a unique set of bands in the same column.
        // Evidence can exclude a look-alike even when the top is hidden.
        bool located=false;
        int dy=0;
        bool seam=false;
    };
    std::array<Slot,2> slots{};
    // Excluded bounds only; no pixels. Never carried into a new request.
    std::vector<Box> own;
    bool active()const{return slots[0].token||slots[1].token;}
};
struct InteriorFrame {
    Window root=0;
    unsigned long pid=0;
    std::uint64_t generation=0,sampledMs=0; // GetTickCount64 at sample start
    Box client; // all boxes in physical screen coordinates
    std::vector<InteriorPart> parts;
    bool timedOut=false;
    unsigned elapsedUs=0;
    // Keep a complete native survey separate when a later accessibility
    // transaction times out. No partial UIA traversal crosses this boundary.
    std::vector<InteriorPart> fallback;
    bool requestedUIA=false;
    bool incomplete=false, opaque=false, rowsOnly=false;
    FootWatch watch{};
    std::vector<Box> covers{}; // transient, non-pet clipping rectangles for successive scroll probes
};

// One selected top-level window per request. No global search,
// subscriptions or periodic polling. No COM object leaves the worker.
class InteriorSensor {
public:
    InteriorSensor();
    ~InteriorSensor();
    InteriorSensor(const InteriorSensor&)=delete;
    InteriorSensor& operator=(const InteriorSensor&)=delete;
    // Automatic samples pass root again as foregroundGuard. Recheck ownership
    // between provider calls and on delivery. A lost guard returns an empty
    // client through poll() so callers can retire the outstanding ticket.
    bool request(Window root,unsigned long pid,std::uint64_t generation,bool allowUIA=true,
                 Window foregroundGuard=0,bool contrast=false,bool motionOnly=false,
                 const InteriorFrame* previous=nullptr,FootWatch watch={});
    bool ready()const;
    bool poll(InteriorFrame&);
    void reset(); // invalidate both published and in-flight samples
private:
    struct State;
    std::shared_ptr<State> state_;
};
}
