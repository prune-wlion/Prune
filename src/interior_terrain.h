#pragma once
#include "interior_sensor.h"

namespace prune::terrain {
// The input is a bounded geometry sample, never a retained UIA element.
// Tracks are relative to client origin so moving a host is synchronous.
struct InteriorTracks {
    // Per client, after masks, accessibility mirrors and overlapping
    // panel edges have been dealt with. Keep graph work bounded.
    static constexpr std::size_t base=32;
    static constexpr std::size_t capacity=base+visualCardLimit+2*visualSeamsPerAxis;
    struct Track {
        Window slot=0,token=0;
        Window direct=0;
        Box bounds;
        Interior type=Interior::None;
        unsigned edges=0;
        bool native=false;
        std::vector<Box> masks;
        InteriorKind kind=InteriorKind::Toolbar;
        bool dragging=false; // live, client-relative divider drag, cleared by accept()
        bool supplemental=false; // geometric fallback, behind structural evidence
        unsigned clipped=0; // sides outside the measured portion of a card
        int dx=0,dy=0; // last verified client-relative translation
        Contour contour{};
        std::uint64_t missingSince=0;
        bool holdOnly=false; // obscured by a pet, requires a confirmed predecessor
        bool edgeOnly=false; // one intervening scan proved a single card edge
        int gapDy=0; // observed neighbour displacement during a gap, never applied to a missing rail
    };
    std::vector<Track> tracks;
    Box client{};
    FootWatch watch(Window first,Window second)const;
    bool pending()const;
    void accept(const InteriorFrame&,int dpi,std::uint64_t& serial,bool reuseMotion=false);
    // Fast contrast samples carry no evidence about the lifetime of HWND
    // or accessibility controls. Reconcile only measured supports.
    bool acceptMotion(const InteriorFrame&,int dpi,std::uint64_t& serial);
    // Fast resize path. Only confirmed child HWNDs freshly checked by the
    // caller are eligible. Rectangles and masks are absolute screen pixels.
    // Returns whether the published scene needs recomposition.
    bool resizeClient(Box absoluteClient,int dpi,const std::vector<InteriorPart>& verified);
    void append(std::vector<WindowInfo>&,Window host,Box absoluteClient)const;
};
}
