// Optional integration test. Only copies into a new private sandbox.
#include "world_memory.h"
#include "life.h"
#include "config.h"
#include <cassert>
#include <fstream>
#include <filesystem>
#include <chrono>
#include <iostream>
namespace fs=std::filesystem;
using namespace prune;
using namespace prune::world;
std::string contents(const fs::path& p){
    std::ifstream f(p,std::ios::binary);assert(f.good());
    return std::string(std::istreambuf_iterator<char>(f),{});
}
int main(int argc,char** argv){
    if(argc!=2){std::cout<<"Usage: living_migration_test.exe <backup directory>\n";return 2;}
    fs::path original=argv[1];
    auto probe=fs::temp_directory_path()/("Prune-21-migration-"+std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(probe))return 3;
    for(auto f:{"world.bin","settings.ini"})fs::copy_file(original/f,probe/f);
    auto before=contents(probe/"world.bin");
    assert(before.size()>20&&before.at(8)==7);
    auto settings=(probe/"settings.ini").wstring();
    Config cfg;cfg.loadFile(settings,false);
    WorldSave save;State s{};layout(s,0);life::Life lives;
    assert(save.load(s,lives,probe)&&save.writable()&&save.status().empty());
    assert(save.save(s,lives)&&cfg.save());
    assert(contents(probe/"world.prev")==before);
    Config next;next.loadFile(settings,false);
    assert(cfg.dip==next.dip&&cfg.zyDip==next.zyDip&&cfg.customMinutes==next.customMinutes);
    assert(cfg.terrain.enabled==next.terrain.enabled&&cfg.terrain.gravity==next.terrain.gravity&&cfg.terrain.excluded==next.terrain.excluded);
    WorldSave reopen;State b{};layout(b,0);life::Life l;
    assert(reopen.load(b,l,probe)&&reopen.status().empty());
    assert(b.firstDay==s.firstDay&&b.prefs.docking==s.prefs.docking&&b.prefs.width==s.prefs.width);
    for(int i=0;i<2;++i)assert(s.pet[i].visits==b.pet[i].visits);
    assert(contents(original/"world.bin")==before);
    std::cout<<"PASS private 2.0 copy: schema 7 read / save / read; byte-exact world.prev; settings and world identity retained\n";
    for(auto f:{"world.bin","settings.ini","world.prev"})fs::remove(probe/f);
    fs::remove(probe);
}