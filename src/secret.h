#pragma once
#include "motion.h"
#include "orbit.h"
#include "sculpt.h"
namespace prune {
void secretPose(int id,float seconds,bool little,int toward,Pose& pose,bool wipe=false,bool orb=true);
sculpt::V facePoint(const Pose& p,float height,float x,float y,int side);
// Unreflected stage units. Each body has its own centre and resting height.
struct SecretStage {float px=97,py=127,ph=100,zx=223,zy=136,zh=82;};
void sculptScene(sculpt::Mesh& out,int id,float t,bool wipe=false,bool orb=true,OrbPoint point={},
                 const sculpt::V* mouth=nullptr,const SecretStage* stage=nullptr);
inline bool directingOrb(float t){return t>=3.25f&&t<=8.93f;}
}
