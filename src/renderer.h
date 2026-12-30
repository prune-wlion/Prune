#pragma once
#include <memory>
#include <cstdint>
#include "orbit.h"
#include "sculpt.h"

namespace prune {
namespace world { struct DoorLens; }
struct Pose;
struct FaceRig;
struct NestActor {
    const Pose* pose=nullptr;
    OrbPoint orb{};
    float x=0,y=0,z=0,height=0,seconds=0,gait=0,stride=0;
    float surfaceTurn=0; // after wall contact, for a moving 3D support
};
struct Frame {
    int width=0,height=0,cx=0,cy=0;
    void* dc=nullptr;
    uint32_t* pixels=nullptr; // premultiplied BGRA, top-down
    int alpha(int x,int y) const {
        return x<0||y<0||x>=width||y>=height||!pixels?0:int(pixels[y*width+x]>>24);
    }
};
class Renderer;
struct Blocker {
    Renderer* renderer;
    const Pose* pose;
    float cx,cy,height;
    bool little,orb;
    OrbPoint point;
};
class Renderer {
    struct State;
    std::unique_ptr<State> s;
public:
    Renderer();
    ~Renderer();
    void init(bool forceSoftware=false);
    void share(Renderer& primary);
    void eyelids(bool little,const FaceRig&);
    float floorGap(const Pose& pose) const;
    const Frame& render(const Pose& pose,int size,bool orb=true, OrbPoint point={});
    const Frame& octopus(const Pose& pose,int size,float seconds,float excitement,float gait=0,float stride=0,const Blocker* nearFruit=nullptr);
    const Frame& attached(const Pose&,int size,float seconds,float excitement,float mount);
    const Frame& ball(int size,const Blocker* front=nullptr);
    const Frame& sculpted(const sculpt::Mesh& m,int width,int height,float spanX,float spanY,
                          int side,const Blocker* a=nullptr,const Blocker* b=nullptr,float floor=-1);
    const Frame& nest(const sculpt::Mesh& shell,const sculpt::Mesh& furnishings,const sculpt::Mesh& front,
                      int pixels,float yaw,float zoom,const NestActor* p,const NestActor* z,unsigned revision,float pitch=0,
                      const world::DoorLens* door=nullptr);
    // One-shot overlap for independent layered windows. Consumers that
    // don't opt in (including the room, export and tests) stay synchronous.
    void deferNextRead();
    const Frame& finishRead();
    const Frame& frame() const;
    bool software() const;
    int samples() const;
    const wchar_t* adapter() const;
};
}
