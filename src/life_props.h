#pragma once
#include "sculpt.h"

namespace prune {
// The orbital ball lives at the end of the table and is not a second toy.
inline constexpr int lifePropCount=20;
const char* propName(int item);
// Post-pose contacts, in the same local coordinates as sculptLifeProp.
// Grip is the tool socket. Bottom is its lowest point in the image plane.
// Mirror X with the geometry and scale both by the displayed size / 100.
struct LifePropContact { sculpt::V grip,bottom; };
LifePropContact lifePropContact(int item,float seconds,float phase);
// Output is centred on (0,0,0). The nominal diameter is 100 units, +Y down.
// size, ownership and the hand-off trajectory belong to the life controller.
void sculptLifeProp(sculpt::Mesh& mesh,int item,float seconds,float phase);
}
