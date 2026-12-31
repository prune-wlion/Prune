#include "config.h"
#include "terrain_apps.h"
#include <windows.h>
#include <shlobj.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
namespace prune {
namespace {
struct BeatFlag {
    const char* key;
    bool BeatOptions::*member;
};
struct BeatValue {
    const char* key;
    int BeatOptions::*member;
    int low=BeatOptions::minimum,high=BeatOptions::maximum;
};
constexpr BeatFlag beatFlags[]={
    {"beatenabled",&BeatOptions::enabled},{"beatkeyboard",&BeatOptions::keyboard},
    {"beatmouse",&BeatOptions::mouse},{"beatbody",&BeatOptions::body},
    {"beatorbit",&BeatOptions::orbit},{"beattap",&BeatOptions::tap},
    {"beatdent",&BeatOptions::dent},{"beatwaves",&BeatOptions::waves},
    {"beatglow",&BeatOptions::glow},{"beatduet",&BeatOptions::duet}
};
constexpr BeatValue beatValues[]={
    {"beatmode",&BeatOptions::mode,0,2},{"beatintensity",&BeatOptions::intensity,0,2},
    {"beatfocus",&BeatOptions::focus,0,2},{"beatmotion",&BeatOptions::motion},
    {"beatspeed",&BeatOptions::speed},{"beatforce",&BeatOptions::force},
    {"beatdepth",&BeatOptions::depth},{"beatripple",&BeatOptions::ripple},
    {"beatsensitivity",&BeatOptions::sensitivity}
};
struct TerrainFlag { const char* key; bool terrain::Options::*member; };
struct TerrainValue { const char* key; int terrain::Options::*member; };
constexpr TerrainFlag terrainFlags[]={
    {"terrainenabled",&terrain::Options::enabled},{"terrainautonomous",&terrain::Options::autonomous},
    {"terraincontrast",&terrain::Options::contrastEdges},
    {"terrainautointerior",&terrain::Options::autoInterior},
    {"terrainsides",&terrain::Options::sides},{"terrainunderside",&terrain::Options::underside},
    {"terrainscreen",&terrain::Options::screen},{"terrainavoidfullscreen",&terrain::Options::avoidFullscreen}
};
constexpr TerrainValue terrainValues[]={
    {"terrainspeed",&terrain::Options::speed},{"terrainjump",&terrain::Options::jump},
    {"terraingravity",&terrain::Options::gravity},{"terrainbounce",&terrain::Options::bounce},
    {"terrainclimb",&terrain::Options::climb}
};
constexpr char excludedKey[]="terrainexcluded=";
std::wstring readApps(const std::string& bytes) {
    if(bytes.empty())return {};
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),int(bytes.size()),nullptr,0);
    if(!n)return {};
    std::wstring names(n,L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),int(bytes.size()),names.data(),n);
    return terrain::excludedApps(terrain::appList(names));
}
bool writeApps(FILE* f,const std::wstring& names) {
    if(names.empty())return std::fprintf(f,"%s\r\n",excludedKey)>0;
    const int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,names.c_str(),-1,nullptr,0,nullptr,nullptr);
    if(!n)return false;
    std::string bytes(n,'\0');
    return WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,names.c_str(),-1,bytes.data(),n,nullptr,nullptr)
        &&std::fprintf(f,"%s%s\r\n",excludedKey,bytes.c_str())>0;
}
}
void Config::load(bool verify) {
    PWSTR root=nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&root))) return;
    std::wstring dir=std::wstring(root)+L"\\Prune";
    CoTaskMemFree(root);
    if (!CreateDirectoryW(dir.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS) return;
    loadFile(dir+(verify?L"\\verify.ini":L"\\settings.ini"),verify);
}
void Config::loadFile(const std::wstring& filename,bool verify) {
    path=filename;
    // An exclusion list can be much longer than the old 128-byte lines.
    std::ifstream f(std::filesystem::path(path),std::ios::binary);
    if (!f) return;
    bool hasX=false,hasY=false,legacy=true,mx=false,my=false,hasZySize=false;
    std::string line;
    char k[32]; int n;
    while (std::getline(f,line)) {
        if (line.compare(0,sizeof(excludedKey)-1,excludedKey)==0) {
            if(line.back()=='\r')line.pop_back();
            terrain.excluded=readApps(line.substr(sizeof(excludedKey)-1));
            continue;
        }
        if (std::sscanf(line.c_str(),"%31[a-z]=%d",k,&n)!=2) continue;
        if (!std::strncmp(k,"terrain",7)) {
            for(const auto& field:terrainFlags)
                if(!std::strcmp(k,field.key))terrain.*field.member=n!=0;
            for(const auto& field:terrainValues)
                if(!std::strcmp(k,field.key))terrain.*field.member=std::clamp(n,minTerrainPercent,maxTerrainPercent);
            continue;
        }
        if (!std::strncmp(k,"beat",4)) {
            for(const auto& field:beatFlags)
                if(!std::strcmp(k,field.key)) beat.*field.member=n!=0;
            for(const auto& field:beatValues)
                if(!std::strcmp(k,field.key)) beat.*field.member=std::clamp(n,field.low,field.high);
            continue;
        }
        if (!std::strcmp(k,"x")) { x=std::clamp(n,-1000000,1000000); hasX=true; }
        if (!std::strcmp(k,"y")) { y=std::clamp(n,-1000000,1000000); hasY=true; }
        if (!std::strcmp(k,"version")) legacy=n<2;
        if (!std::strcmp(k,"minutes")&&n>=1&&n<=720) customMinutes=n;
        if (!std::strcmp(k,"size")&&n>=minSize&&n<=maxSize) dip=n;
        if (!std::strcmp(k,"zysize")&&n>=minSize&&n<=maxSize) {zyDip=n;hasZySize=true;}
        if (!std::strcmp(k,"topmost")) topmost=n!=0;
        if (!std::strcmp(k,"english")) english=n==1;
        if (!std::strcmp(k,"paused")) paused=n!=0;
        if (!std::strcmp(k,"passthrough")) pass=n!=0;
        if (!std::strcmp(k,"follow")) follow=n!=0;
        if (!std::strcmp(k,"gravity")) gravity=n!=0;
        // These are now part of the two characters. Only the isolated
        // regression harness can exercise the old single-pet branches.
        if (verify&&!std::strcmp(k,"orb")) orb=n!=0;
        if (verify&&!std::strcmp(k,"zy")) friendVisible=n!=0;
        if (!std::strcmp(k,"roam")) roam=n!=0;
        if (verify&&!std::strcmp(k,"spin")) spin=n!=0;
        if (!std::strcmp(k,"mx")) {friendX=std::clamp(n,-1000000,1000000); mx=true;}
        if (!std::strcmp(k,"my")) {friendY=std::clamp(n,-1000000,1000000); my=true;}
    }
    saved=hasX&&hasY;
    friendSaved=mx&&my;
    if (legacy&&dip==128) dip=defaultSize;
    if (!hasZySize) zyDip=legacyZySize(dip);
}
bool Config::missingFile() const {
    // A legacy, malformed or unreadable profile still belongs to an existing user.
    return !path.empty() && GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES
        && GetLastError()==ERROR_FILE_NOT_FOUND;
}
bool Config::save() const {
    if (path.empty()) return false;
    auto tmp=path+L".tmp";
    FILE* f=_wfopen(tmp.c_str(),L"wb");
    if (!f) return false;
    bool ok=std::fprintf(f,"[Prune]\r\nversion=5\r\nx=%d\r\ny=%d\r\nsize=%d\r\nzysize=%d\r\ntopmost=%d\r\n"
          "paused=%d\r\npassthrough=%d\r\nfollow=%d\r\ngravity=%d\r\norb=%d\r\n"
          "zy=%d\r\nroam=%d\r\nspin=%d\r\nmx=%d\r\nmy=%d\r\nminutes=%d\r\n",
          x,y,dip,zyDip,topmost,paused,pass,follow,gravity,orb,friendVisible,roam,spin,friendX,friendY,customMinutes)>0;
    if(std::fprintf(f,"english=%d\r\n",int(english))<0)ok=false;
    for(const auto& field:beatFlags)
        if(std::fprintf(f,"%s=%d\r\n",field.key,int(beat.*field.member))<0) ok=false;
    for(const auto& field:beatValues)
        if(std::fprintf(f,"%s=%d\r\n",field.key,beat.*field.member)<0) ok=false;
    for(const auto& field:terrainFlags)
        if(std::fprintf(f,"%s=%d\r\n",field.key,int(terrain.*field.member))<0) ok=false;
    for(const auto& field:terrainValues)
        if(std::fprintf(f,"%s=%d\r\n",field.key,terrain.*field.member)<0) ok=false;
    if(!writeApps(f,terrain::excludedApps(terrain::appList(terrain.excluded))))ok=false;
    ok=std::fclose(f)==0&&ok;
    return ok&&MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
}
