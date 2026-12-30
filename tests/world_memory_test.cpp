// Independent save-format harness, isolated from the installed instance.
#include "world_memory.h"
#include "life.h"
#include "config.h"
#include <windows.h>
#include <cstring>
#include <ctime>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <stdexcept>

namespace {
using namespace prune;
using namespace prune::world;
namespace fs=std::filesystem;
using Path=fs::path;
using Bytes=std::string;
const Path out="verification/world/memory";
void require(bool ok,const char* msg){
    if(!ok)throw std::runtime_error(msg);
}
Bytes read(const Path& name){
    std::ifstream f(name,std::ios::binary);require(f.good(),"expected file");
    return Bytes(std::istreambuf_iterator<char>(f),{});
}
void write(const Path& name,const Bytes& bytes){
    std::ofstream f(name,std::ios::binary);f<<bytes;
    require(f.good(),"write fixture");
}
void seal(Bytes& file){
    std::uint32_t h=2166136261u,n=std::uint32_t(file.size()-20);
    for(size_t j=20;j<file.size();++j)h=(h^static_cast<unsigned char>(file[j]))*16777619u;
    std::memcpy(file.data()+12,&n,4);std::memcpy(file.data()+16,&h,4);
}
void stateTests(const Path& base){
    State s{};layout(s,0);life::Life life(67231);
    const Path root=base/L"家园";
    fs::create_directories(root);
    const auto file=root/L"world.bin",backup=root/L"world.prev";
    Bytes settings="[Prune]\r\nversion=5\r\nsize=48\r\nzysize=39\r\nminutes=85\r\nterraingravity=117\r\n";
    write(base/L"settings.ini",settings);
    Config old;old.loadFile((base/L"settings.ini").wstring(),false);
    require(old.dip==48&&old.zyDip==39&&old.customMinutes==85&&old.terrain.gravity==117,"load legacy 1.91");
    WorldSave a;
    require(a.load(s,life,root,true)&&a.writable()&&fs::is_empty(root),"first load");
    layout(s,2);s.prefs.theme=1;s.prefs.width=518;s.prefs.frequency=3;
    s.prefs.autoDoor=false;s.prefs.hotkey=2;s.prefs.doorY=41;s.prefs.wallpaper=1;
    s.prefs.fullscreen=false;s.prefs.focusQuiet=false;s.prefs.environment=0;s.prefs.quality=2;
    s.responses=-4;s.stories[12]=543;
    s.firstDay=738200;s.lastDay=738255;
    s.pet[0].site=Inside;s.pet[0].x=308.5f;s.pet[0].y=312;s.pet[0].furniture=Sofa;s.pet[0].toy=Drum;
    s.pet[1].site=Approach;s.pet[1].visits=321;
    s.pet[0].likes[Lamp]=.7f;s.pet[1].favorites[Book]=.6f;s.pet[1].habits[Dusk]=.321f;
    s.furniture[Bed]={105.2f,0};
    life.now=82;life.bond={.92f,.87f,.76f,.56f};
    for(int i=0;i<32;++i)life.remember(0,"归还绿球",1,.01f,"一起玩");
    life.remember(1,"被捉弄",0,-.16f);
    life.m[1].needs[life::Energy]=.23f;
    life.m[1].ready[life::Joke]=life.now+20;
    life.m[1].frequency[life::Meet]=5;
    life.m[1].last[2]=life.now-5;
    life.pulled[17]=true;life.used[35]=true;
    require(a.save(s,life),"first save");
    require(read(base/L"settings.ini")==settings,"legacy ini untouched");
    auto good=read(file);
    State r{};life::Life saved(812);
    WorldSave reset;
    require(reset.load(r,saved,root,true),"reopen");
    require(r.prefs.layout==2&&r.prefs.theme==1&&r.prefs.width==518&&
            r.prefs.frequency==3&&r.responses==-4&&!r.prefs.autoDoor&&!r.prefs.focusQuiet&&
            !r.prefs.fullscreen&&r.prefs.hotkey==2&&r.prefs.doorY==41&&r.prefs.wallpaper==1&&
            r.prefs.quality==2&&r.prefs.environment==0&&r.furniture[Bed].x==105.2f&&r.furniture[Bed].tier==0,
            "restore layout, custom placement, settings");
    require(r.pet[0].site==Inside&&r.pet[0].x==308.5f&&r.pet[0].y==floorY(1)&&
            r.pet[1].site==Desktop&&r.pet[0].furniture==-1&&r.pet[0].toy==-1&&
            r.pet[1].visits==321&&r.pet[1].favorites[Book]==.6f&&r.pet[1].habits[Dusk]==.321f&&
            r.pet[0].likes[Lamp]==.7f&&r.stories[12]==543&&
            r.firstDay==738200&&r.lastDay==738255,"restore memories, no active locks");
    require(saved.m[0].memory.size()==16&&saved.m[0].memory.front().cause==17&&
            saved.m[0].memory.back().result=="一起玩"&&saved.m[1].recall("被捉弄",saved.now)>.85f&&
            saved.bond[0]==.92f&&saved.pulled[17]&&saved.used[35]&&
            saved.m[1].ready[life::Joke]>=16&&saved.m[1].last[2]<=-5&&saved.m[1].frequency[life::Meet]>4&&
            saved.m[1].random==life.m[1].random,"restore both minds, decks, relative timestamps and cooldowns");
    std::cout<<"PASS 1.91 legacy configuration retained; restart restored residents, preferences, layout, dates, stories, both minds, bond and events\n";
    constexpr size_t core=8+8*4+3+FurnCount*8+2*(1+2*4+(FurnCount+ToyCount+4)*4+4)+4+(6+24)*4+16;
    constexpr size_t reserved=20+core-(6+24)*4-16;
    require(good.substr(reserved,24)==Bytes(24,0),"reserved words must be zero");
    auto prior=good;
    for(size_t i=0;i<24;++i)prior[reserved+i]=char(167+i);
    seal(prior);write(file,prior);
    const auto other=root/L"earlier"/L"untouched.bin";
    fs::create_directories(other.parent_path());
    write(other,"user data");
    require(reset.load(r,saved,root,true)&&r.responses==-4&&r.stories[12]==543&&r.firstDay==738200&&
            r.lastDay==738255&&r.prefs.wallpaper==1&&saved.m[0].memory.size()==16&&
            saved.bond[life::Trust]==.87f,"ignore reserved values without shifting history");
    require(reset.save(r,saved)&&read(backup)==prior&&read(file).substr(reserved,24)==Bytes(24,0)&&
            read(other)=="user data","rewrite reserved bytes, retain prior snapshot and unrelated data");
    std::cout<<"PASS previous nonzero reserved bytes ignored; unchanged history offsets, exact backup, unrelated files preserved\n";
    Bytes away=good;
    std::int64_t oldTime=std::time(nullptr)-86400*365;
    std::memcpy(away.data()+20,&oldTime,8);seal(away);
    write(file,away);
    require(reset.load(r,saved,root,true),"offline return");
    require(saved.m[1].recall("被捉弄",saved.now)<1e-6&&saved.m[1].needs[life::Energy]>.9f&&
            saved.bond[life::Friction]<.01f&&saved.bond[life::Trust]==.87f&&
            saved.m[1].ready[life::Joke]==saved.now&&saved.m[1].last[2]==saved.now-5-8*3600&&
            r.pet[1].favorites[Book]==.6f&&r.stories[12]==543,"offline cap and non-punitive recovery");
    oldTime=std::time(nullptr)+3600;
    std::memcpy(away.data()+20,&oldTime,8);seal(away);write(file,away);
    require(reset.load(r,saved,root,true)&&saved.m[1].needs[life::Energy]==.23f,
            "no negative advancement after clock rollback");
    std::cout<<"PASS bounded offline recovery (one year, clock rollback), no reduced trust or invented rewards\n";

    require(good[8]==7&&W==432&&H==432&&s.furniture[Bed].gx()==105.2f&&
            floorY(0)==178&&floorY(1)==327&&floorY(2)==388,"square room coordinates");
    for(int width:{320,432,600}){
        for(int tier=0;tier<3;++tier){
            s.prefs.width=width;s.furniture[Cushion]={394.f,tier};
            s.pet[0].y=floorY(tier)-15.f;s.pet[1].site=Leaving;
            s.pet[1].x=142.f;s.pet[1].y=floorY((tier+1)%3)+10.f;
            require(reset.save(s,life)&&reset.load(r,saved,root,true)&&r.prefs.width==width&&
                    r.furniture[Cushion].gx()==394.f&&r.furniture[Cushion].y()==floorY(tier)&&
                    r.pet[0].x==308.5f&&r.pet[0].y==floorY(tier)&&r.pet[1].site==Inside&&
                    r.pet[1].x==142.f&&r.pet[1].y==floorY((tier+1)%3),"absolute X and supported restart height");
        }
    }
    for(int width:{319,601}){
        s.prefs.width=width;
        require(!reset.save(s,life),"reject pod width outside 320..600 DIP");
    }
    s.prefs.width=432;
    std::cout<<"PASS schema 7 square room 432 x 432, absolute furniture coordinates, supported resident heights on three floors and width limits 320..600 DIP\n";
    for(int y=0;y<=100;++y){
        for(int wall:{0,1,2}){
            s.prefs.doorY=y;s.prefs.wallpaper=wall;
            s.prefs.docking=wall-1;
            s.prefs.lastDock=wall==1?(y%2?1:-1):wall-1;
            s.prefs.floatX=100-y;s.prefs.floatY=y;
            s.prefs.monitorX=wall==2?2560:-1792;s.prefs.monitorY=y-70;
            s.prefs.cameraYaw=y%79-39;
            if(!reset.save(s,life)){
                auto error=GetLastError();
                std::cerr<<"door="<<y<<" wallpaper="<<wall<<" error="<<error<<"\n";
                throw std::runtime_error("save wallpaper and door position");
            }
            r.prefs.wallpaper=(wall+1)%3;r.prefs.doorY=-1;
            r.yaw=.4f;r.prefs.cameraYaw=23;
            require(reset.load(r,saved,root,true)&&r.prefs.doorY==y&&r.prefs.wallpaper==wall&&
                    r.prefs.layout==2&&r.prefs.theme==1&&saved.m[0].memory.size()==16,
                    "restore wallpaper separately from layout and material");
            require(r.prefs.docking==wall-1&&r.prefs.lastDock==s.prefs.lastDock&&
                    r.prefs.floatX==100-y&&r.prefs.floatY==y&&
                    r.prefs.monitorX==s.prefs.monitorX&&r.prefs.monitorY==y-70&&
                    r.prefs.cameraYaw==0&&r.yaw==0&&
                    doorFor(r).x==(s.prefs.lastDock<0?380.f:52.f)&&doorFor(r).y==327,
                    "restore dock, floating position, previous dock, signed monitor and door");
        }
    }
    const auto healthy=read(file),previous=read(backup);
    for(int y:{-1,101}){
        s.prefs.doorY=y;
        require(!reset.save(s,life)&&read(file)==healthy&&read(backup)==previous,"invalid door never committed");
    }
    s.prefs.doorY=41;s.prefs.wallpaper=3;
    require(!reset.save(s,life)&&read(file)==healthy&&read(backup)==previous,"invalid wallpaper never committed");
    s.prefs.wallpaper=0;
    const auto validPrefs=s.prefs;
    for(int v:{-2,2,256}){
        s.prefs.docking=v;require(!reset.save(s,life),"reject bad dock");s.prefs=validPrefs;
    }
    for(int v:{-2,0,2,256}){
        s.prefs.lastDock=v;require(!reset.save(s,life),"reject bad previous dock");s.prefs=validPrefs;
    }
    for(int v:{-1,101}){
        s.prefs.floatX=v;require(!reset.save(s,life),"reject bad floating x");s.prefs=validPrefs;
        s.prefs.floatY=v;require(!reset.save(s,life),"reject bad floating y");s.prefs=validPrefs;
    }
    require(read(file)==healthy&&read(backup)==previous,"invalid placement never committed");
    std::cout<<"PASS schema 7 save and reload of 303 combinations (left, floating, right; signed monitor point; door and floating percentages 0..100; transient yaw returns to zero; all wallpapers); invalid writes preserved both snapshots\n";

    // Build all predecessor formats with their original coordinate ranges.
    constexpr size_t furniture=20+8+8*4+3,first=furniture+FurnCount*8;
    constexpr size_t second=first+1+8+(FurnCount+ToyCount+4)*4+4;
    constexpr size_t placementBytes=6*4;
    constexpr size_t extraBytes=(life::count-life::added)*17;
    auto v6=prior;
    v6.erase(v6.size()-placementBytes-4-extraBytes,extraBytes);
    v6[8]=6;seal(v6);write(file,v6);
    life::Life restored(725);restored.used.back()=true;
    require(reset.load(r,restored,root,true)&&restored.used[35]&&!restored.used.back()&&
            restored.m[0].memory.size()==16&&restored.m[1].random==life.m[1].random,"v6 import");
    restored.used.back()=true;restored.m[0].last.back()=restored.now-27;
    require(reset.save(r,restored)&&read(backup)==v6&&reset.load(r,saved,root,true)&&saved.used.back()&&
            saved.m[0].last.back()<=saved.now-27&&saved.m[0].last.back()>saved.now-32,"v7 additional tickets and timestamps");
    for(int version:{1,2,3,4,5}){
        for(int id:{0,1,2}){
            const bool both=id!=1;
            auto legacy=v6;
            auto assign=[&](size_t at,auto value){std::memcpy(legacy.data()+at,&value,sizeof value);};
            assign(8,version);
            assign(28,version<=2?388:version<=4?1215:508);
            assign(40,id);
            // No legacy arrangement should leak into the new defaults.
            for(int i=0;i<FurnCount;++i){
                assign(furniture+i*8,35.25f+i*29.f);assign(furniture+i*8+4,i%3);
            }
            assign(first+1,version<=2?76.f:version<=4?976.f:410.f);
            assign(first+5,version<=2?365.f:version<=4?230.f:652.f);
            legacy[second]=char(both);
            assign(second+1,version<=2?305.f:version<=4?1119.f:175.f);
            assign(second+5,version<=2?560.f:version<=4?254.f:704.f);
            if(version==1)legacy.resize(20+core);
            else legacy.resize(legacy.size()-placementBytes-(version<4?4:0));
            seal(legacy);write(file,legacy);
            life::Life recovered(812);
            State expected;layout(expected,id);
            r.prefs.wallpaper=0;r.prefs.docking=0;r.prefs.lastDock=-1;
            r.prefs.floatX=4;r.prefs.floatY=11;r.prefs.monitorX=-2310;r.prefs.monitorY=100;
            r.prefs.cameraYaw=-39;
            int width=version==5?508:432;
            require(reset.load(r,recovered,root,true)&&r.prefs.width==width&&r.prefs.layout==id&&
                    r.prefs.theme==1&&r.prefs.wallpaper==(version>=4?1:2)&&r.prefs.doorY==41&&
                    r.prefs.frequency==3&&!r.prefs.autoDoor&&!r.prefs.fullscreen&&r.prefs.hotkey==2&&
                    r.responses==-4&&r.firstDay==738200&&r.lastDay==738255&&r.stories[12]==543&&
                    r.pet[0].likes[Lamp]==.7f&&r.pet[1].favorites[Book]==.6f&&
                    r.pet[1].habits[Dusk]==.321f&&r.pet[1].visits==321,"legacy settings and history");
            require(r.prefs.docking==1&&r.prefs.lastDock==1&&r.prefs.floatX==50&&r.prefs.floatY==50&&
                    r.prefs.monitorX==0&&r.prefs.monitorY==0&&r.prefs.cameraYaw==0,
                    "fresh placement and camera defaults for earlier versions");
            for(int i=0;i<FurnCount;++i)
                require(r.furniture[i].x==expected.furniture[i].x&&r.furniture[i].tier==expected.furniture[i].tier,
                        "restore corresponding square furniture defaults");
            require(r.pet[0].site==Inside&&r.pet[0].y==327&&r.pet[0].x==(both?180.f:216.f)&&
                    r.pet[1].site==(both?Inside:Desktop)&&(!both||(r.pet[1].x==252&&r.pet[1].y==327)),
                    "safe middle floor placement for one or two residents");
            if(version==1)require(recovered.m[0].memory.empty(),"v1 has no short-term state");
            else require(recovered.m[0].memory.size()==16&&recovered.bond[0]==.92f&&
                         recovered.m[1].random==life.m[1].random&&recovered.used[35],"keep bond and events");
            require(reset.save(r,recovered)&&read(backup)==legacy&&read(file)[8]==7&&
                    read(file).substr(reserved,24)==Bytes(24,0),"exact old backup and v6 resave");
            require(reset.load(r,saved,root,true)&&r.prefs.width==width&&r.prefs.layout==id&&
                    r.pet[0].x==(both?180.f:216.f)&&r.stories[12]==543&&
                    r.prefs.wallpaper==(version>=4?1:2),"reopen migrated schema 7");
        }
    }
    std::cout<<"PASS schemas 1..5 x layouts 0..2 and v6 to v7, new placement defaults, reset old geometry, separated middle-floor arrivals, preserve v5 width, preferences, histories and exact previous snapshots\n";
    r.prefs.width=540;
    require(reset.save(r,saved),"rotating backup");
    auto broken=read(file);broken[29]^=0x41;write(file,broken);
    require(reset.load(r,saved,root,true)&&r.prefs.width==508&&!reset.status().empty(),"checksum fallback");
    require(reset.save(r,saved)&&read(backup)[8]==7,"recovered backup stays healthy");
    Bytes future=good;future[8]=9;write(file,future);
    require(!reset.load(r,saved,root,true)&&!reset.writable()&&!reset.save(r,saved)&&read(file)==future,
            "future state protected");
    write(backup,"x");write(file,"xx");r.prefs.width=569;
    require(!reset.load(r,saved,root,true)&&r.prefs.width==569&&!reset.save(r,saved)&&read(file)=="xx","truncated files retained");
    Bytes invalid=good;invalid[28]=0;invalid[29]=0;seal(invalid);write(file,invalid);
    require(!reset.load(r,saved,root,true)&&r.prefs.width==569,"reject invalid settings before assignment");
    for(int value:{-1,3,256}){
        invalid=good;std::memcpy(invalid.data()+invalid.size()-placementBytes-4,&value,4);seal(invalid);write(file,invalid);
        require(!reset.load(r,saved,root,true)&&!reset.writable()&&r.prefs.width==569&&read(file)==invalid,
                "validate entire wallpaper field before narrowing to a byte");
    }
    for(int value:{-1,101}){
        invalid=good;std::memcpy(invalid.data()+32,&value,4);seal(invalid);write(file,invalid);
        require(!reset.load(r,saved,root,true)&&!reset.writable()&&r.prefs.width==569&&read(file)==invalid,
                "reject out-of-range door with valid checksum");
    }
    for(int field=0;field<4;++field){
        int bad[]={-2,101,-1,0};
        invalid=good;
        std::memcpy(invalid.data()+invalid.size()-placementBytes+field*4,bad+field,4);
        seal(invalid);write(file,invalid);
        require(!reset.load(r,saved,root,true)&&!reset.writable()&&r.prefs.width==569&&read(file)==invalid,
                "reject out-of-range placement even with valid checksum");
    }
    invalid=good.substr(0,good.size()-1);seal(invalid);write(file,invalid);
    require(!reset.load(r,saved,root,true)&&r.prefs.width==569,"missing final byte of monitor Y");
    require(!reset.load(r,saved,base/L"settings.ini",true),"fail closed on non-directory");
    std::cout<<"PASS previous version preserved, torn writes, damaged payload, bad ranges and future versions protected\n";
}
}

int main(){
    int code=0;
    try{
        fs::create_directories(out);
        auto path=out/(L"check-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
        require(fs::create_directory(path),"private test folder");
        stateTests(path);
        // Only remove a fresh, process-local test directory.
        auto root=fs::canonical(out),test=fs::canonical(path);
        require(test.parent_path()==root&&test.filename()==path.filename(),"isolated workspace path");
        fs::remove_all(test);
    }catch(const std::exception& e){
        std::cerr<<"FAIL "<<e.what()<<"\n";code=1;
    }
    return code;
}
