#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <functional>
#include "terrain_types.h"

namespace prune {
struct Config;
struct BeatOptions;
class Focus;
class Stopwatch;
inline constexpr int ResetTerrainPosition=136;
// Keep a stable list while the popup pumps animation and desktop events.
// The owner supplies only candidate windows and checks their generation
// again before applying a per-window exclusion.
struct TerrainMenu {
    terrain::Snapshot snapshot;
    bool debug=false;
    std::function<void(const terrain::Options&)> change;
    std::function<void(bool)> showDebug;
    std::function<bool(const terrain::WindowInfo&)> excluded;
    std::function<void(const terrain::WindowInfo&,bool)> setExcluded;
    std::function<terrain::Snapshot()> fetch;
};
// Called on the owner thread. pump advances the normal animation clock
// and returns the timeout in milliseconds until the next update.
// Return 0 on dismissal, an app command, 200 + Prune DIP, 2000 + zy DIP,
// or 10000 + minutes.
int showMenu(HWND owner, POINT at, const Config& cfg, const Focus& focus, const Stopwatch& watch,
             bool little, bool tray, bool saveFailed, int minutes, bool verify,
             const std::function<DWORD()>& pump,
             const std::function<void(const BeatOptions&)>& onBeat,
             const TerrainMenu& terrainMenu={},RECT actorBounds={});

} // namespace prune
