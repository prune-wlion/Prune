#pragma once
#include "capture.h"
#include "renderer.h"
#include "night.h"

namespace prune {
namespace platform {struct Frame;}
namespace life { struct Possession; }
namespace sketch { struct Director; }
// One reusable, non-interactive layer. Never creates a window in idle mode.
class Effect {
    HWND win_=nullptr;
    FrameCapture capture_;
    Renderer scene_;
    sculpt::Mesh mesh_;
    bool shared_=false;
    int last_=-1,id_=-2,side_=0;
    bool onTop_=false;
    POINT origin_{};
    bool setup(HWND owner,bool top,bool verify,Renderer& source,const wchar_t* name);
    void upload(const Frame& f,POINT dst,bool verify);
public:
    ~Effect();
    bool record(const wchar_t* channel=L"Effect"){return capture_.open(channel);}
    void bedtime(HWND owner,bool top,bool verify,const Night::Track& bed,Blocker p,Blocker z,int frame);
    void present(HWND owner,int x,int floor,int height,bool top,bool verify,
                 int id,float seconds,int side,Blocker prune,Blocker zy,bool wipe,bool orb);
    void life(HWND owner,bool top,bool verify,Blocker p,Blocker z,const life::Possession& prop,float phase);
    void onShelf(HWND,bool,bool,Blocker,Blocker,const platform::Frame&);
    void play(HWND owner,bool top,bool verify,Blocker p,Blocker z,const sketch::Director& show);
    bool visible()const{return last_>=0;}
    bool behind(HWND front)const;
    void slide(int dx,int dy){
        if(win_&&last_>=0&&SetWindowPos(win_,nullptr,origin_.x+dx,origin_.y+dy,0,0,
                                       SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE)){
            origin_.x+=dx;origin_.y+=dy;
        }
    }
    void hide();
};
}
