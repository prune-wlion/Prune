#include "world_memory.h"
#include "life.h"
#include <iostream>
#include <cassert>
#include <filesystem>
using namespace prune;
using namespace prune::world;
int wmain(int argc,wchar_t** argv){
    assert(argc==3);
    const std::filesystem::path root=argv[1];
    assert(root.filename().wstring().find(L"verify-world-")==0);
    State s{};layout(s,0);
    life::Life l(67231);
    WorldSave data;
    assert(data.load(s,l,root,true));
    if(std::wstring(argv[2])==L"create"){
        assert(std::filesystem::is_empty(root));
        l.bond={.92f,.87f,.76f,.056f};
        l.now=12;
        l.remember(0,"AuditReturn",1,.02f,"AuditOK");
        l.remember(1,"AuditShare",0,.03f,"AuditOK");
        s.pet[0].likes[Lamp]=.74f;
        assert(data.save(s,l));
    }
    int n=0;
    for(auto& a:l.m)for(auto& e:a.memory)if(e.result=="AuditOK")++n;
    std::cout<<"test memories="<<n<<" bond="<<l.bond[0]<<","<<l.bond[1]<<","<<l.bond[2]<<" lamp="<<s.pet[0].likes[Lamp]<<"\n";
    return 0;
}
