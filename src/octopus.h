#pragma once
#include "model.h"

namespace prune {
inline constexpr float zyMouthY=-.19f;
inline constexpr float zyMouthZ=.9204f; // crown at x=0, y=zyMouthY
inline constexpr float zyTapX=.51f; // pressed lobe centre, in resting body heights
// A continuous body with a scalloped skirt and two conforming eye surfaces.
Mesh makeOctopus();
void shapeOctopus(Mesh&,const Pose&,float,float,float,float,const FaceRig&);
// gait is signed travel intensity. stride advances with ground distance
// in either direction, with longer strokes during fast travel.
void shapeOctopus(Mesh& mesh, const Pose& p, float time, float excitement,
                  float gait=0, float stride=0);
}
