#pragma once
#include "capture.h"
#include "config.h"
#include "placement.h"
#include <array>
#include <memory>
#include <vector>

namespace prune {
class Ripple {
public:
    Ripple();
    ~Ripple();
    Ripple(const Ripple&)=delete;
    Ripple& operator=(const Ripple&)=delete;

    void screens(const std::vector<Monitor>& monitors);
    void hit(int x,int floor,int height,bool zy,float strength);
    void tick(float dt);
    // Unscaled physical pixels, positive down. Source-specific so that a pet
    // can follow its own impact and respond separately to its partner.
    float dent(int x,int floor,bool fromZy) const;
    float wave(int x,int floor,bool fromZy) const;
    float sample(int x,int floor,bool fromZy) const;
    float constrained(int x,int floor,float distance) const;
    bool active() const { return count_!=0; }
    void reset();
    void hide();
    bool record() { return capture_.open(L"Ripple"); }
    void present(HWND owner,bool topmost,bool verify,const BeatOptions& options,
                 const std::vector<Monitor>& monitors);
private:
    struct Pulse {
        int x,floor,height;
        bool zy;
        float strength,age;
    };
    struct Track {
        Monitor area;
        int below;
        bool contains(int x,int floor) const {
            return floor==area.bottom && x>=area.left && x<area.right;
        }
    };
    struct Layer;
    struct Field;
    struct Span { int left,right; };
    struct Offset { float local,travel; };
    static constexpr int capacity=24;
    std::array<Pulse,capacity> hits_{};
    int count_=0;
    std::vector<Track> tracks_;
    std::vector<std::unique_ptr<Layer>> layers_;
    FrameCapture capture_;
    const Track* find(int x,int floor) const;
    Offset offset(int x,int floor,bool zy) const;
    int spans(const Track& track,const BeatOptions& options,Span* spans) const;
    bool paint(uint32_t* pixels,int stride,int left,int width,int up,int down,
               const Track& track,const BeatOptions& options) const;
    friend struct RippleCheck;
};
}
