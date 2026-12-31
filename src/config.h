#pragma once
#include "terrain_types.h"
#include <string>
namespace prune {
inline constexpr int minSize=32, maxSize=220, defaultSize=40;
inline constexpr int minTerrainPercent=50,maxTerrainPercent=150;
// Preserve the dimensions used by the two windows before independent sizing.
constexpr int legacyZySize(int dip) {
    const int scaled=(dip*82+50)/100;
    return scaled<minSize?minSize:scaled;
}
inline constexpr int defaultZySize=legacyZySize(defaultSize);
struct BeatOptions {
    bool enabled=true, keyboard=true, mouse=true;
    bool body=true, orbit=true, tap=true, dent=true, waves=true, glow=true, duet=true;
    int mode=2, intensity=1, focus=0;
    static constexpr int minimum=25, maximum=200, increment=5;
    int motion=100, speed=100, force=100, depth=100, ripple=100, sensitivity=100;
};
struct Config {
    int x=0, y=0, dip=defaultSize, zyDip=defaultZySize, customMinutes=25;
    bool english=false;
    bool saved=false, topmost=true, paused=false, pass=false, follow=true;
    bool gravity=true,orb=true;
    bool friendVisible=true,roam=true,spin=true;
    bool friendSaved=false;
    int friendX=0,friendY=0;
    BeatOptions beat;
    terrain::Options terrain;
    void load(bool verify);
    void loadFile(const std::wstring& filename,bool verify);
    bool missingFile() const;
    bool save() const;
private:
    std::wstring path;
};
}
