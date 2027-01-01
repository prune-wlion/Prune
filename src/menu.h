#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstddef>
#include <functional>
#include "terrain_types.h"

namespace prune {
struct Config;
struct BeatOptions;
class Focus;
class Stopwatch;
inline constexpr int ResetTerrainPosition=136, GameStay=137;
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
    // Session permissions are separate from persistent app exclusions. An
    // offer refers to one real top-level HWND and its captured generation.
    std::function<bool(const terrain::WindowInfo&)> interior;
    std::function<void(const terrain::WindowInfo&,bool)> setInterior;
    std::function<void()> clearInterior;
    // Session-wide, including other pages and currently hidden windows.
    std::function<std::size_t()> interiorCount;
    // Passive count from the last published terrain, never a fresh survey.
    std::function<unsigned(const terrain::WindowInfo&)> interiorFound;
    std::function<terrain::Survey(const terrain::WindowInfo&)> survey;
    std::function<unsigned(const terrain::WindowInfo&)> edgeKinds;
    // Marking starts after the popup gives up both focus and capture.
    std::function<void(const terrain::WindowInfo&)> drawRail;
    std::function<void(const terrain::WindowInfo&)> clearRails;
    std::function<unsigned(const terrain::WindowInfo&)> railCount;
    std::function<bool(HWND,const terrain::WindowInfo*)> preview{};
    std::function<bool(const terrain::WindowInfo&)> automatic{};
    bool gameStay=false,fromTray=false;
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
