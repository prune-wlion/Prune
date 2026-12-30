#pragma once
#include <windows.h>
#include <map>
#include <string>

namespace prune::terrain {
// Match basenames without regard to case. Delimiters and surrounding spaces
// are reserved by the ini format. Such windows can still be excluded individually.
inline bool validApp(const std::wstring& name) {
    if(name.empty()||name.size()>255||name.find_first_of(L"<>:\"/\\|?*;")!=std::wstring::npos)return false;
    if(name.front()==L' '||name.back()==L' '||name.back()==L'.')return false;
    for(wchar_t c:name)if(c<L' ')return false;
    return true;
}
struct AppOrder {
    bool operator()(const std::wstring& a,const std::wstring& b) const {
        return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_LESS_THAN;
    }
};
using AppList=std::map<std::wstring,bool,AppOrder>;
inline AppList appList(const std::wstring& names) {
    AppList result;
    for(size_t start=0;start<names.size();) {
        const auto end=names.find(L';',start);
        auto name=names.substr(start,end-start);
        name.erase(0,name.find_first_not_of(L" \t"));
        if(!name.empty())name.erase(name.find_last_not_of(L" \t")+1);
        if(validApp(name))result.emplace(name,true);
        if(end==std::wstring::npos)break;
        start=end+1;
    }
    return result;
}
inline std::wstring excludedApps(const AppList& apps) {
    std::wstring result;
    for(const auto& [name,excluded]:apps) if(excluded) {
        if(!result.empty())result+=L';';
        result+=name;
    }
    return result;
}
} // namespace prune::terrain
