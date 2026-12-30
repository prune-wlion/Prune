#pragma once
#include <windows.h>
#include <functional>
#include "interior_sensor.h"

namespace prune::terrain {
// Geometric boundaries of desktop application chrome only. Uses the same
// worker lifetime, cancellation ticket and per-window grant as the UIA reader.
bool shellGeometryTarget(HWND root,DWORD pid,bool* editor=nullptr,bool* browser=nullptr);
bool collectShellGeometry(InteriorFrame& frame, HWND root, const std::function<bool()>& current,
                          const std::function<bool()>& optional={});
}
