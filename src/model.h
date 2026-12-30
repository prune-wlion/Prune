#pragma once
#include <vector>
#include <cstdint>
namespace prune {
struct Pose;
struct FaceRig;

// One model unit = half the frontal height. +Z points towards the viewer.
struct Vertex {
    float x, y, z, nx, ny, nz, eye;
};
struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
};
// Upright resting pose. Leaning is always transient, driven by Motion.
constexpr float tilt = 0.f;
constexpr float offsetX = 0.f, offsetY = 0.f;
constexpr float plane[] = {1.f, .765f, .103f, .609f};
Mesh makeBody();
Mesh makeEyes();
constexpr float orbX=1.09f, orbY=.79f, orbZ=.22f;
constexpr float orbScale=1.25f;
constexpr float orbRadius=.166f*orbScale;
Mesh makeOrb();
void shapeEyes(Mesh &eyes, const Pose &p);
void shapeEyes(Mesh&,const Pose&,const FaceRig&);
}
