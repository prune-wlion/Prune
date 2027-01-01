#include "world_memory.h"
#include "life.h"
#include <windows.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <type_traits>

namespace prune::world {
namespace {
namespace fs=std::filesystem;
using Bytes=std::string;
using Path=fs::path;
using i64=std::int64_t;
using u32=std::uint32_t;
constexpr u32 schema=7;
constexpr size_t maxRecord=256*1024;
constexpr char worldID[]="PRUNEWLD";
constexpr int reservedWords=6; // Historical padding keeps the history fields aligned.
static_assert(sizeof(int)==4 && sizeof(float)==4 && sizeof(double)==8);
static_assert(sizeof(unsigned)==sizeof(u32));

// Windows x64 little-endian scalars, no object representations or pointers.
struct Writer {
    Bytes data;
    template<class T> void put(T value) {
        static_assert(std::is_arithmetic_v<T>);
        data.append(reinterpret_cast<const char*>(&value),sizeof value);
    }
    void flag(bool on){put<std::uint8_t>(on);}
    void text(const Bytes& value){put<u32>(u32(value.size()));data+=value;}
    template<class A> void list(const A& values){for(auto n:values)put(n);}
};
struct Reader {
    std::string_view in;
    bool ok=true;
    template<class T> T get(){
        static_assert(std::is_arithmetic_v<T>);
        T n{};
        if(in.size()<sizeof n){ok=false;return n;}
        std::memcpy(&n,in.data(),sizeof n);in.remove_prefix(sizeof n);
        if constexpr(std::is_floating_point_v<T>) if(!std::isfinite(n)){ok=false;return 0;}
        return n;
    }
    template<class T> T between(T lo,T hi){
        T n=get<T>();if(n<lo||n>hi){ok=false;return lo;}return n;
    }
    int number(int lo,int hi){return between<int>(lo,hi);}
    bool flag(){return between<std::uint8_t>(0,1)!=0;}
    float norm(){return between<float>(0,1);}
    Bytes text(size_t limit){
        size_t n=get<u32>();
        if(n>limit||n>in.size()){ok=false;return {};}
        Bytes s(in.substr(0,n));in.remove_prefix(n);return s;
    }
    bool done() const{return ok&&in.empty();}
};
bool validUtf8(const Bytes& text) {
    return !text.empty()&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),int(text.size()),nullptr,0)>0;
}
u32 checksum(std::string_view payload) {
    // Detect accidental truncation or corruption of a local snapshot.
    u32 value=2166136261u;
    for(unsigned char b:payload)value=(value^b)*16777619u;
    return value;
}
Bytes envelope(const char* id,u32 version,const Writer& payload){
    Writer file;
    file.data.append(id,8);file.put(version);file.put<u32>(u32(payload.data.size()));
    file.put(checksum(payload.data));file.data+=payload.data;
    return file.data;
}
enum class Read {Absent,Ok,Damaged,Future};
Read readRecord(const Path& path,const char* id,u32 maxVersion,Bytes& data,u32& version){
    std::error_code ec;
    if(!fs::exists(path,ec))return ec?Read::Damaged:Read::Absent;
    std::ifstream stream(path,std::ios::binary);
    char prefix[20];
    if(!stream.read(prefix,20)||std::memcmp(prefix,id,8)!=0)return Read::Damaged;
    Reader hdr{std::string_view(prefix+8,12)};
    version=hdr.get<u32>();
    if(version>maxVersion)return Read::Future;
    auto size=hdr.get<u32>(),expected=hdr.get<u32>();
    if(!version||size>maxRecord)return Read::Damaged;
    data.resize(size);
    if(!stream.read(data.data(),size)||stream.peek()!=EOF||checksum(data)!=expected)return Read::Damaged;
    return Read::Ok;
}
bool writeAtomic(const Path& path,const Bytes& bytes) {
    if(bytes.size()>maxRecord+20)return false;
    auto tmp=path;tmp+=L".pending";
    HANDLE fd=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(fd==INVALID_HANDLE_VALUE)return false;
    DWORD count=0;
    bool ok=WriteFile(fd,bytes.data(),DWORD(bytes.size()),&count,nullptr)&&
        count==bytes.size()&&FlushFileBuffers(fd);
    CloseHandle(fd);
    // A reader may briefly keep the old file open without FILE_SHARE_DELETE.
    // Keep the flushed temp file intact and retry only the atomic replace.
    DWORD error=GetLastError();
    if(ok)for(int attempt=0;attempt<4;++attempt){
        if(attempt)Sleep(1u<<attempt);
        if(MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING))return true;
        error=GetLastError();
        if(error!=ERROR_SHARING_VIOLATION&&error!=ERROR_ACCESS_DENIED&&error!=ERROR_LOCK_VIOLATION)break;
    }
    DeleteFileW(tmp.c_str());
    SetLastError(error);
    return false;
}
bool directory(const Path& where){
    std::error_code ec;
    return !where.empty()&&(fs::create_directories(where,ec)||fs::is_directory(where,ec));
}
// v7 kept six unused words before the story counters. The tagged payload
// fits there so older readers still load the complete history. Untagged
// legacy padding has no meaning, including non-zero bytes from v1-v6.
using Notes=std::array<u32,reservedWords>;
void writeNotes(Writer& w,const State& s,const life::Life& l){
    const auto& k=s.keepsakes;
    Notes words{};
    words[0]=(s.souvenirDue?1u<<29:0u)|(k.flourish>=1.84f?1u<<28:0u)|(k.watered&0xffffffu)|((k.carers&3u)<<24)|((k.party&3u)<<26);
    for(int j:{0,1})if(k.spot[j].toy>=0){
        const auto& a=k.spot[j];
        words[1]|=u32(a.toy+1+(a.seen<<4))<<(6*j);
    }
    for(int i=0;i<40;++i){
        unsigned bit=i*3;
        u32 value=l.m[i/20].toyLikes[i%20]&7;
        words[2+bit/32]|=value<<(bit%32);
        if(bit%32>29)words[3+bit/32]|=value>>(32-bit%32);
    }
    if(std::any_of(words.begin(),words.end(),[](u32 v){return v!=0;}))words[1]|=0x486d7000u;
    w.list(words);
}
void readNotes(Reader& r,State& s,life::Life& l,u32 version){
    Notes words{};
    for(auto& word:words)word=r.get<u32>();
    s.keepsakes={};s.souvenirDue=false;
    for(auto& mind:l.m)mind.toyLikes.fill(0);
    if(version<7||(words[1]&0xfffff000u)!=0x486d7000u)return;
    auto& k=s.keepsakes;
    k.watered=words[0]&0xffffff;k.carers=(words[0]>>24)&3;k.party=(words[0]>>26)&3;
    if(words[0]&(1u<<28))k.flourish=2.8f;
    s.souvenirDue=k.party!=3&&(words[0]&(1u<<29));
    if(k.watered>10000000||(!k.watered&&k.carers))r.ok=false;
    for(int j:{0,1}){
        int v=(words[1]>>(6*j))&63;
        int toy=(v&15)-1;
        if(toy>=ToyCount||k.where(toy)>=0){r.ok=false;return;}
        k.spot[j]={toy,v>>4};
    }
    for(int i=0;i<40;++i){
        unsigned bit=i*3;
        u32 value=words[2+bit/32]>>(bit%32);
        if(bit%32>29)value|=words[3+bit/32]<<(32-bit%32);
        l.m[i/20].toyLikes[i%20]=value&7;
    }
}
void saveCore(Writer& w,const State& s,const life::Life& l) {
    w.put<i64>(std::time(nullptr));
    const auto& p=s.prefs;
    for(int n:{p.width,p.doorY,p.theme,p.layout,p.frequency,p.environment,p.quality,p.hotkey})w.put(n);
    w.flag(p.autoDoor);w.flag(p.focusQuiet);w.flag(p.fullscreen);
    for(const auto& f:s.furniture){w.put(f.x);w.put(f.tier);}
    for(const auto& who:s.pet){
        // Restart only from an occupied side, never mid-flight or with an orphaned toy lock.
        w.flag(who.site==Inside||who.site==Leaving);
        w.put(std::clamp(who.x,0.f,W));w.put(std::clamp(who.y,0.f,H));
        w.list(who.likes);w.list(who.favorites);w.list(who.habits);w.put(who.visits);
    }
    w.put(s.responses);
    writeNotes(w,s,l);
    w.list(s.stories);
    w.put(s.firstDay);w.put(s.lastDay);
}
double loadCore(Reader& r,State& s,life::Life& l,u32 version){
    const i64 saved=r.between<i64>(0,32503680000LL);
    auto& p=s.prefs;
    // Fields missing from a predecessor must use fresh defaults, including
    // monitor and dock, even when loading into an already-used State.
    p=Settings{};
    s.yaw=s.pitch=0;
    if(version<5){
        // Validate dimensions using the writer's limits, even when replacing
        // the old coordinates. They cannot be reinterpreted as pod positions.
        if(version<3)r.number(360,420);else r.number(720,1440);
    }else p.width=r.number(320,600);
    p.doorY=r.number(0,100);p.theme=r.number(0,2);p.layout=r.number(0,2);
    p.frequency=r.number(0,3);p.environment=r.number(0,2);p.quality=r.number(0,2);p.hotkey=r.number(0,2);
    p.autoDoor=r.flag();p.focusQuiet=r.flag();p.fullscreen=r.flag();
    for(auto& f:s.furniture){f.x=r.between<float>(0,version<5?384.f:W);f.tier=r.number(0,2);}
    if(version<6)layout(s,p.layout);
    else {
        // Upgrade only exact historical factory positions. Preserve overrides.
        constexpr int plants[]={112,115,114};
        if(s.furniture[Plant].x==plants[p.layout])s.furniture[Plant].x+=32;
        if(p.layout==2)for(int k:{Sofa,Shelf,Chest,Cushion}){
            int old=k==Sofa?204:k==Shelf?379:k==Chest?377:115;
            if(s.furniture[k].x==old)s.furniture[k].x=k==Sofa?212:k==Shelf?374:k==Chest?372:121;
        }
    }
    for(auto& who:s.pet){
        who={};who.site=r.flag()?Inside:Desktop;
        if(version<6){
            r.between<float>(0,version<3?384.f:version<5?1152.f:432.f);
            r.between<float>(0,version<3?600.f:version<5?300.f:704.f);
            who.x=who.site==Inside?W*.5f:doorFor(s).x;
            who.y=floorY(1);
        }else{
            who.x=r.between<float>(0,W);who.y=r.between<float>(0,H);
            // Release any seat, jump or climb at the nearest supported height.
            if(who.site==Inside)who.y=floorY(tierAt(who.y));
        }
        for(auto& x:who.likes)x=r.norm();
        for(auto& x:who.favorites)x=r.norm();
        for(auto& x:who.habits)x=r.norm();
        who.visits=r.get<unsigned>();
    }
    if(version<6&&s.pet[0].site==Inside&&s.pet[1].site==Inside){
        s.pet[0].x-=36;s.pet[1].x+=36;
    }
    s.responses=r.number(-5,5);
    readNotes(r,s,l,version);
    for(auto& x:s.stories)x=r.get<unsigned>();
    s.firstDay=r.between<i64>(0,10000000);s.lastDay=r.between<i64>(0,10000000);
    return std::clamp<double>(std::time(nullptr)-saved,0,8*3600);
}

void saveLives(Writer& w,const life::Life& l){
    w.list(l.bond);w.put(l.seq);
    for(int i=0;i<life::added;++i)w.flag(l.used[i]);
    for(bool n:l.pulled)w.flag(n);
    for(const auto& a:l.m) {
        w.list(a.needs);w.put(a.random);w.put(a.napLock);
        for(double t:a.ready)w.put(std::max(0.,t-l.now));
        for(int i=0;i<life::added;++i)w.put(std::clamp(l.now-a.last[i],0.,600.));
        w.list(a.frequency);
        w.put<u32>(u32(a.memory.size()));
        for(const auto& m:a.memory){
            w.put(std::clamp(l.now-m.at,0.,86400.));w.text(m.what);w.text(m.result);
            w.put(m.from);w.put(m.to);w.put(m.change);w.put(m.weight);w.put(m.cause);
        }
    }
}
void loadLives(Reader& r,life::Life& l,double away){
    for(auto& n:l.bond)n=r.norm();
    l.seq=r.number(0,2000000000);
    l.bond[life::Friction]*=float(std::exp(-away/600));
    constexpr int entries=life::added;
    for(int i=0;i<entries;++i)l.used[i]=r.flag();
    for(auto& n:l.pulled)n=r.flag();
    for(auto& a:l.m){
        for(auto& n:a.needs)n=r.norm();
        a.random=r.between<unsigned>(1,UINT_MAX);
        a.napLock=std::max(0.f,r.between<float>(0,7200)-float(away));
        for(auto& n:a.ready)n=l.now+std::max(0.,r.between<double>(0,7200)-away);
        for(int i=0;i<entries;++i)a.last[i]=l.now-r.between<double>(0,600)-away;
        for(auto& n:a.frequency)n=r.between<float>(0,10000)*float(std::exp(-away/75));
        // Offline time restores reserves only. No simulated penalties or rewards.
        const float rest=float(1-std::exp(-away/4200));
        a.needs[life::Energy]+=std::max(0.f,.93f-a.needs[life::Energy])*rest;
        a.needs[life::Mood]+=std::max(0.f,.78f-a.needs[life::Mood])*rest;
        a.needs[life::Quiet]-=std::max(0.f,a.needs[life::Quiet]-.34f)*rest;
        auto count=r.between<u32>(0,16);
        a.memory.clear();
        for(u32 j=0;j<count;++j){
            life::Memory m{};
            m.at=l.now-away-r.between<double>(0,86400);
            m.what=r.text(1024);m.result=r.text(2048);m.from=r.number(-1,2);m.to=r.number(0,1);
            m.change=r.between<float>(-1,1);m.weight=r.between<float>(0,10);
            m.cause=r.number(0,2000000000);
            if(!validUtf8(m.what)||(!m.result.empty()&&!validUtf8(m.result)))r.ok=false;
            a.memory.push_back(std::move(m));
        }
    }
}
bool decode(const Bytes& payload,u32 version,State& s,life::Life& l){
    Reader r{payload};
    State candidate=s;
    life::Life recovered=l;
    double seconds=loadCore(r,candidate,recovered,version);
    if(version>=2)loadLives(r,recovered,seconds);
    // Extension after the v6 memory block keeps every previous behaviour ID stable.
    for(int i=life::added;i<life::count;++i){
        recovered.used[i]=version>=7&&r.flag();
        for(auto& a:recovered.m)a.last[i]=recovered.now-(version>=7?r.between<double>(0,600):600.)-seconds;
    }
    auto& p=candidate.prefs;
    p.wallpaper=version>=4?r.number(0,2):2;
    if(version>=6){
        p.docking=r.number(-1,1);
        p.floatX=r.number(0,100);p.floatY=r.number(0,100);
        p.lastDock=r.number(-1,1);
        if(p.lastDock==0)return false;
        // Signed physical pixels. MonitorFromPoint resolves missing screens.
        p.monitorX=r.get<int>();p.monitorY=r.get<int>();
    }
    if(!r.done())return false;
    s=std::move(candidate);l=std::move(recovered);
    return true;
}

} // namespace

bool WorldSave::load(State& s,life::Life& l,const Path& path,bool /*verify*/){
    ready=false;notice.clear();lastGood.clear();root=path;
    if(!directory(path)){
        notice=L"无法创建本地存档目录";return false;
    }
    bool damaged=false;
    for(auto file:{L"world.bin",L"world.prev"}){
        Bytes data;u32 version=0;
        auto result=readRecord(path/file,worldID,schema,data,version);
        if(result==Read::Future){notice=L"存档来自新版，已停止写入";return false;}
        if(result==Read::Absent)continue;
        if(result==Read::Ok&&decode(data,version,s,l)){
            Writer payload{data};lastGood=envelope(worldID,version,payload);
            ready=true;
            if(version<schema)notice=L"载入早期世界，保存时将保留备份";
            if(damaged||std::wstring_view(file)==L"world.prev")notice=L"已从上一份存档恢复";
            return true;
        }
        damaged=true;
    }
    if(damaged){notice=L"存档无法读取，已保留原文件";return false;}
    // 1.91 has settings.ini only. Config remains its sole owner.
    ready=true;return true;
}
bool WorldSave::save(const State& s,const life::Life& l){
    if(!ready)return false;
    Writer payload;
    saveCore(payload,s,l);saveLives(payload,l);
    for(int i=life::added;i<life::count;++i){
        payload.flag(l.used[i]);
        for(auto& a:l.m)payload.put(std::clamp(l.now-a.last[i],0.,600.));
    }
    const auto& p=s.prefs;
    payload.put<int>(p.wallpaper);
    // The camera is transient. Only the room's screen placement survives.
    for(int n:{p.docking,p.floatX,p.floatY,p.lastDock,p.monitorX,p.monitorY})payload.put(n);
    State testState;life::Life testLife;
    if(!decode(payload.data,schema,testState,testLife)){
        notice=L"状态校验失败，上次存档未变";return false;
    }
    auto data=envelope(worldID,schema,payload);
    if(!writeAtomic(root/L"world.prev",lastGood.empty()?data:lastGood)||
       !writeAtomic(root/L"world.bin",data)){
        notice=L"存档写入失败，已保留备份";return false;
    }
    lastGood=std::move(data);notice.clear();return true;
}
} // namespace prune::world
