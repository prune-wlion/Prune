#pragma once
#include <vector>
#include <cstdint>
#include <string>

namespace prune::terrain {
using Window=std::uintptr_t;
struct Point { double x=0,y=0; };
struct Box {
    int left=0,top=0,right=0,bottom=0;
    int width()const{return right-left;}
    int height()const{return bottom-top;}
    bool contains(double x,double y)const{return x>=left&&x<right&&y>=top&&y<bottom;}
};
struct Display {
    Box screen,work,taskbar;
    int dpi=96;
    bool autoHide=false,fullscreen=false;
};
struct WindowInfo {
    Window hwnd=0;
    std::uint64_t generation=0;
    Box rect;
    std::wstring app;
    bool eligible=true,occludes=true;
};
struct Snapshot {
    std::vector<Display> displays;
    std::vector<WindowInfo> windows; // front to back
    std::uint64_t revision=0;
};
struct Options {
    bool enabled=true,autonomous=true,sides=true,underside=true,screen=true,avoidFullscreen=true;
    int speed=100,jump=100,gravity=100,bounce=100,climb=100; // percentages 50-150
    std::wstring excluded; // semicolon separated exe names
};
enum class Kind { Floor, Shelf, Left, Right, Under, ScreenLeft, ScreenRight };
inline bool horizontal(Kind k){return k==Kind::Floor||k==Kind::Shelf;}
inline bool vertical(Kind k){return k==Kind::Left||k==Kind::Right||k==Kind::ScreenLeft||k==Kind::ScreenRight;}
struct Surface {
    Window hwnd=0;
    std::uint64_t generation=0;
    int display=0;
    Kind kind=Kind::Floor;
    Point a,b; // increasing coordinates, physical pixels
    bool climbable=false;
    double length()const{return b.x-a.x+b.y-a.y;}
    std::vector<int> adjacent;
};
enum class Move { Walk, Climb, Corner, Jump, Drop };
struct Step {
    Move move=Move::Walk;
    int from=-1,to=-1;
    Point start,end; // contact points on surfaces
    double duration=0; // ballistic duration s for Jump and Drop
    bool lever=false; // an extra push against the sill, never an impulse in midair
};
struct Ability {
    bool zy=false;
    double height=56,speed=105,climb=64,gravity=1350,jump=600,energy=1; // px, s, energy 0..1
    bool sides=true,underside=true,screen=true;
    bool lever=false;
};
struct Route {std::vector<Step> steps; double cost=0;std::string reason;};
}
