#pragma once
#include "world_types.h"
#include <filesystem>
#include <string>

namespace prune::life { struct Life; }

namespace prune::world {
// The caller chooses a dedicated directory for each verification instance.
class WorldSave {
    std::filesystem::path root;
    std::string lastGood;
    std::wstring notice;
    bool ready=false;
public:
    WorldSave()=default;
    WorldSave(const WorldSave&)=delete;
    WorldSave& operator=(const WorldSave&)=delete;
    bool load(State& world, life::Life& lives, const std::filesystem::path& folder, bool verify=false);
    bool save(const State& world, const life::Life& lives);
    bool writable() const{return ready;}
    const std::wstring& status() const{return notice;}
};
}
