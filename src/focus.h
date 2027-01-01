#pragma once
#include "capture.h"
#include "ui_language.h"
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <limits>
#include <string>
#include <vector>

namespace prune {
// The popup, floating controls and their owner dispatch the same commands.
enum TimerCommand {
    Focus25=120,Focus45,Break5,PauseFocus,EndFocus,
    PauseWatch=133,EndWatch,StartWatch
};

class Focus {
    int state_=0,duration_=0;
    double until_=0,paused_=0;
    unsigned round_=1,completed_=0;
    bool resting_=false;
    double remaining(double now) const {
        return state_==2?paused_:state_==1?std::max(0.,until_-now):0.;
    }
public:
    int length() const { return duration_/60; }
    int state() const { return state_; }
    bool active() const { return state_==1||state_==2; }
    bool rest() const { return resting_; }
    unsigned round() const { return round_; }
    int left(double now) const { return int(std::ceil(remaining(now))); }
    float fraction(double now) const {
        if(state_==3) return 1;
        if(!active()||!duration_) return 0;
        return float(std::clamp(1.-remaining(now)/duration_,0.,1.));
    }
    void start(int minutes,double now,bool isRest=false) {
        resting_=isRest;
        state_=1; duration_=60*minutes; until_=now+duration_;
        if(!rest()) round_=completed_+1;
    }
    void pause(double now) {
        if(state_==1) { paused_=remaining(now); state_=2; }
        else if(state_==2) { until_=now+paused_; state_=1; }
    }
    void cancel() { state_=0; }
    bool tick(double now) {
        if(state_==1&&now>=until_) {
            if(!rest()) ++completed_;
            state_=3; until_=now+12;
            return true;
        }
        if(state_==3&&now>=until_) cancel();
        return false;
    }
    std::wstring label(double now) const {
        if(state_==3) return ui::Caption{}.en()?(rest()?L"Break over":L"Done"):rest()?L"休息结束":L"专注完成";
        int s=left(now);
        wchar_t text[32];
        std::swprintf(text,32,L"%02d:%02d",s/60,s%60);
        return text;
    }
    // Only the --verify message handler can move the deadline.
    void seek(int seconds,double now) {
        if(!active()) return;
        int s=std::clamp(seconds,0,duration_);
        if(state_==2) paused_=s;
        else until_=now+s;
    }
    void shorten(double now) { if(state_==1) seek(1,now); }
};

// Uses the same monotonic clock as Focus. Keep fractional seconds through
// pauses so repeated starts and stops never lose part of the measured time.
class Stopwatch {
    int state_=0;
    double since_=0,banked_=0;
    double total(double now) const {
        return banked_+(state_==1?std::max(0.,now-since_):0.);
    }
public:
    int state() const { return state_; }
    bool active() const { return state_!=0; }
    void start(double now) { since_=now;banked_=0;state_=1; }
    void pause(double now) {
        if(state_==1) { banked_=total(now);state_=2; }
        else if(state_==2) { since_=now;state_=1; }
    }
    void cancel() { *this={}; }
    int elapsed(double now) const {
        return int(std::min(total(now),double(std::numeric_limits<int>::max())));
    }
    // A repeating minute sweep has no end time and never completes a round.
    float fraction(double now) const { return float(std::fmod(total(now),60.)/60.); }
    std::wstring label(double now) const {
        int s=elapsed(now);
        wchar_t text[32];
        if(s>=3600) std::swprintf(text,32,L"%02d:%02d:%02d",s/3600,s/60%60,s%60);
        else std::swprintf(text,32,L"%02d:%02d",s/60,s%60);
        return text;
    }
    void seek(int seconds,double now) {
        if(!active()) return;
        since_=now;
        banked_=std::max(0,seconds);
    }
};

struct Dial {
    float touch=0,force=0;
    int state=0;
    float fraction=0;
    bool rest=false;
    std::wstring text;
    int style=9;
    float hover=0,pause=0,finish=0,shift=0;
    int hot=0,pressed=0;
    unsigned round=1;
    bool stopwatch=false;
    float seam=0;
    ui::Caption captions;
};
std::vector<uint32_t> drawFocus(int w,int h,const Dial& value,float time,float unfold);

class Badge {
    HWND window=nullptr;
    WNDPROC original=nullptr;
    FrameCapture capture;
    Dial dial;
    float contactX=0,contactForce=0;
    int w=0,height=0,px=0,py=0,style=9,testDpi=0,down=0;
    POINT simulated{-1000,-1000};
    unsigned count=0;
    double previous=0,began=0,last=-1;
    float phase=0,hover=0,pause=0,finish=0,alpha=0;
    bool previousTop=false,visible=false,animating=false,clickable=false,testing=false;
    static LRESULT CALLBACK route(HWND bar,UINT msg,WPARAM wp,LPARAM lp);
    int hit(POINT p) const;
    void enableButtons(bool enabled);
    void release();
    bool create(HWND parent,bool stopwatch);
    bool present(POINT where,SIZE size,const Dial& value,float time);
    void update(HWND parent,Dial value,double now,int x,int y,int petHeight,
                bool top,bool pass,bool verify,const Badge* avoid);
public:
    ~Badge();
    bool moving() const { return animating; }
    bool open() const { return visible||animating; }
    int progress() const { return int(alpha*1000); }
    int width() const { return w; }
    bool playable() const {return visible&&alpha>.99f&&hover<.02f&&!down&&style==9;}
    float rim(float x)const {return px+(dial.shift+x)*w/268.f;}
    float sill()const {return py+33*height/40.f;}
    void respond(float x,float force){contactX=x;contactForce=force;}
    void design(int value) { style=value; }
    void dpi(int value) { testDpi=value; }
    void pointer(int x,int y) { simulated={x,y}; }
    unsigned frames() const { return count; }
    bool record(const wchar_t* channel=L"Focus") { return capture.open(channel); }
    void close();
    void show(void* parent,const Focus& timer,double now,int x,int y,int petHeight,
              bool top,bool pass,bool verify);
    void show(void* parent,const Stopwatch& timer,double now,int x,int y,int petHeight,
              bool top,bool pass,bool verify,const Badge& avoid);
};
}
