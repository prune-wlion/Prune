#pragma once
#include <array>
#include <vector>
#include <string>
#include <cstdint>
#include <algorithm>
#include "motion.h"

namespace prune::world {
inline constexpr int playCount=90,playsPerGroup=30;
inline int playGroup(int id){return id<60?id/20:(id-60)/10;}
inline int playSlot(int group,int k){return k<20?20*group+k:60+group*10+k-20;}
enum Site { Desktop, Approach, Entering, Inside, Leaving, Returning };
enum Phase { Dawn, Day, Dusk, Midnight };
enum Weather { Clear, Rain, Wind, Leaves, Snow, Shooting, Rainbow, Fireflies, Moonlight };
enum Furnishing { Bed, Pouf, Lamp, Sofa, Rug, Plant, Shelf, Chest, Desk, Cushion, FurnCount };
enum Toy { Spindle, Kite, Bell, Book, Boat, Star, Umbrella, Shell, Cube, Drum, Flower, Lantern, ToyCount };
enum Event { Visit, Explore, Together, Discovery, Story, Decorate, Focus, Milestone, Gift, Environment, Goodbye };
struct Point {float x=0,y=0;};
constexpr float W=432,H=432;
constexpr Point door{52,327};
constexpr float floorY(int tier){return tier==0?178.f:tier==2?388.f:327.f;}
inline int tierAt(float y){return y<252?0:y<357?1:2;}
struct Furniture {
    float x=0; int tier=0;
    float gx()const{return x;}
    float y()const{return floorY(tier);}
};
inline int furnishingLevel(int f){
    return f==Bed?0:f==Lamp||f==Chest||f==Desk?2:1;
}
struct Settings {
    int cameraYaw=0;
    int docking=1,lastDock=1,floatX=50,floatY=50,monitorX=0,monitorY=0;
    int width=432,doorY=76,theme=0,layout=0,frequency=1,environment=1,quality=1,hotkey=0;
    bool autoDoor=true,focusQuiet=true,fullscreen=true;
    unsigned char wallpaper=2;
};
struct Person {
    Site site=Desktop;
    float x=door.x,y=door.y; // feet in the room, already includes seat height
    int furniture=-1,toy=-1,action=0,intent=0; // intent 1 home, -1 leave, consumed by host
    int play=-1; // living room vignette, transient
    float phase=0,weight=0; // action progress, interaction blend
    Pose pose{};
    float depth=0,worldY=412,propY=0,propZ=0; // physical support and held object coordinates
    std::array<float,FurnCount> likes{};
    std::array<float,ToyCount> favorites{};
    std::array<float,4> habits{};
    unsigned visits=0;
    float toyX=0,toyY=0,toyAngle=0,toyScale=0; // held item center, clockwise degrees, 0 hidden
};
struct Entry {
    Event kind=Visit; int actors=3; // bit mask, 1 Prune, 2 zy, 3 both
    std::wstring title,detail;
};
// The only persistent facts are dates, who cared for the plant, and
// which objects were left out. Offers, blending and cues are local to a visit.
struct Keepsakes {
    int watered=0,carers=0,party=0;
    struct LeftOut {int toy=-1,seen=0;};
    LeftOut spot[2]{};
    int where(int item)const{
        if(item>=0)for(int k:{0,1})if(spot[k].toy==item)return k;
        return -1;
    }
    float flourish=0,ceremony[2]{};
};
struct State {
    Person pet[2];
    Keepsakes keepsakes{};
    Settings prefs{};
    float yaw=0,pitch=0; // Independent orbit angles, in radians
    std::array<Furniture,FurnCount> furniture{};
    Phase phase=Day;
    Weather weather=Clear;
    float weatherPower=0;
    double time=0; // host seconds, monotonic since launch
    int hour=12,minute=0; // local time
    bool focus=false, busy=false, fullscreen=false, open=false,  editing=false, autonomous=true;
    bool souvenirDue=false,roomObscured=false;
    bool watchingRoom()const{return open&&!roomObscured&&!fullscreen&&!busy&&!focus&&!editing;}
    int invitation=0; // 1 when inviting the user to peek inside
    int inviter=0; // bit mask
    float inviteTime=0;
    int responses=0;
    std::array<unsigned,24> stories{};
    std::int64_t firstDay=0,lastDay=0; // local calendar day numbers, host maintained
    std::vector<Entry> events;
    void emit(Event kind,int mask,std::wstring title,std::wstring detail){
        if(events.size()<64)events.push_back({kind,mask,std::move(title),std::move(detail)});
    }
};
inline Point doorFor(const State& s){
    return {(s.prefs.docking==0?s.prefs.lastDock:s.prefs.docking)<0 ? W-door.x : door.x,door.y};
}
inline void layout(State& s,int id){
    s.prefs.layout=std::clamp(id,0,2);
    constexpr int centers[3][FurnCount]={
        {94,307,50,214,216,144,374,368,126,125},
        {100,125,58,221,220,147,372,354,132,306},
        {90,315,56,212,205,146,374,372,135,121}
    };
    for(int i=0;i<FurnCount;++i)s.furniture[i]={float(centers[s.prefs.layout][i]),furnishingLevel(i)};
}
inline int toyStorage(int toy){
    return toy<3?Chest:toy<9?Shelf:Desk;
}
inline int toyStorage(const State& s,int toy){
    return s.keepsakes.where(toy)>=0?Rug:toyStorage(toy);
}
inline Point toyHome(const State& s,int toy){
    int corner=s.keepsakes.where(toy);
    if(corner>=0)return {s.furniture[Rug].gx()+(corner?82.f:-82.f),s.furniture[Rug].y()-10};

    const auto& f=s.furniture[toyStorage(toy)];
    constexpr int dx[]={-23,0,23,-22,0,22,-22,0,22,-28,0,28};
    constexpr int rise[]={36,36,36,144,143,146,79,79,79,25,36,25};
    return {f.gx()+dx[toy],f.y()-rise[toy]};
}
inline const wchar_t* furnName(int i){
    constexpr const wchar_t* labels[]={L"月牙睡窝",L"珊瑚软墩",L"小夜灯",L"双人软窝",L"绒毯",L"窗台绿植",L"纪念角",L"玩具篮",L"绿球停靠处",L"窗边靠垫"};
    return i>=0&&i<FurnCount?labels[i]:L"";
}
inline const wchar_t* toyName(int i){
    constexpr const wchar_t* labels[]={L"陀螺",L"风筝",L"风铃",L"绘本",L"小船",L"星星",L"雨伞",L"贝壳",L"积木",L"手鼓",L"小花",L"提灯"};
    return i>=0&&i<ToyCount?labels[i]:L"";
}
}

