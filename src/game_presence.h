#pragma once
#include "terrain_win.h"
#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <cwchar>

namespace prune {
// Check the foreground frame and known game window classes. No titles,
// executable paths, screen pixels or input contents are queried.
struct GamePresence {
    enum class Signal { None, Full, Switched, Closed };
    struct Window {
        HWND handle=nullptr;
        DWORD pid=0;
        bool valid()const{
            DWORD current=0;
            return handle&&GetWindowThreadProcessId(handle,&current)&&pid&&current==pid;
        }
    } last,game;
    bool automatic=false;
    double release=0,next=0,searchAt=0;
    static constexpr const wchar_t* engines[]={L"UnityWndClass",L"UnrealWindow",L"Valve001"};
    static bool player(HWND w,bool tracked=false){
        if(!w||!IsWindowVisible(w))return false;
        wchar_t cls[96]{};
        if(!GetClassNameW(w,cls,96))return false;
        bool engine=false;
        for(auto name:engines)if(!std::wcscmp(cls,name)){engine=true;break;}
        if(!engine)return false;
        const LONG style=GetWindowLongW(w,GWL_STYLE);
        const LONG ex=GetWindowLongW(w,GWL_EXSTYLE);
        if((style&WS_CHILD)||(ex&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE)))return false;
        DWORD pid=0;
        if(!GetWindowThreadProcessId(w,&pid)||pid==GetCurrentProcessId())return false;
        if(IsIconic(w))return tracked;
        DWORD cloak=0;
        if(SUCCEEDED(DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloak,sizeof cloak))&&cloak)return false;
        RECT area{};
        return GetClientRect(w,&area)&&area.right>=320&&area.bottom>=180;
    }
    bool findPlayer(double now,HWND front){
        // An overlay or a second monitor can take focus even before the first
        // sample. Keep the original game HWND, never the transient overlay.
        if(game.valid()&&player(game.handle,true))return true;
        const bool lost=game.handle!=nullptr;
        game={};
        HWND found=player(front)?front:nullptr;
        if(!found&&(lost||now>=searchAt)){
            searchAt=now+1.;
            // Targeted class queries also work when terrain sensing is off.
            for(auto cls:engines){
                HWND w=nullptr;
                for(int n=0;n<16;++n){
                    w=FindWindowExW(nullptr,w,cls,nullptr);
                    if(!w)break;
                    if(player(w)){found=w;break;}
                }
                if(found)break;
            }
        }
        if(!found)return false;
        game.handle=found;
        GetWindowThreadProcessId(found,&game.pid);
        return game.valid();
    }
    static bool covers(HWND w){
        if(!w||w==GetDesktopWindow()||w==GetShellWindow()||!IsWindowVisible(w)||IsIconic(w))return false;
        DWORD pid=0;
        if(!GetWindowThreadProcessId(w,&pid)||pid==GetCurrentProcessId())return false;
        wchar_t type[128]{};
        if(!GetClassNameW(w,type,128))return false;
        for(auto name:{L"Progman",L"WorkerW",L"Shell_TrayWnd",L"Shell_SecondaryTrayWnd",
                       L"MultitaskingViewFrame",L"TaskSwitcherWnd",L"#32768"})
            if(!std::wcscmp(type,name))return false;
        if(GetWindowLongW(w,GWL_EXSTYLE)&(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW))return false;
        DWORD cloak=0;
        if(SUCCEEDED(DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloak,sizeof cloak))&&cloak)return false;
        MONITORINFO info{};info.cbSize=sizeof info;
        if(!GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONULL),&info))return false;
        RECT r{};
        if(FAILED(DwmGetWindowAttribute(w,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof r))&&!GetWindowRect(w,&r))return false;
        const auto& b=info.rcMonitor;
        terrain::Display display{};
        display.screen={b.left,b.top,b.right,b.bottom};
        return terrain::fullscreenOn(display,{{r.left,r.top,r.right,r.bottom},true,false,
                         IsZoomed(w)!=FALSE,DWORD(GetWindowLongW(w,GWL_STYLE))});
    }
    Signal detect(double now){
        HWND w=GetForegroundWindow();
        if(findPlayer(now,w)){
            last=game;
            return Signal::Full;
        }
        QUERY_USER_NOTIFICATION_STATE state{};
        if(covers(w)||(SUCCEEDED(SHQueryUserNotificationState(&state))&&state==QUNS_RUNNING_D3D_FULL_SCREEN)){
            last={w,0};
            if(w)GetWindowThreadProcessId(w,&last.pid);
            return Signal::Full;
        }
        if(!automatic)return Signal::None;
        if(!last.valid())return Signal::Closed;
        // Clicking a chat window on another monitor does not end a game
        // which still fills its monitor. Only recheck the one known HWND.
        if(w!=last.handle&&covers(last.handle))return Signal::Full;
        return w!=last.handle||IsIconic(w)?Signal::Switched:Signal::None;
    }
    bool step(double now,Signal signal){
        if(signal==Signal::Full){
            automatic=true;
            release=0;
        }else if(automatic){
            // A short Alt-Tab, task switcher or lost focus should not start
            // an exit. A closed window releases the hold much sooner.
            double end=now+(signal==Signal::Switched?15.:signal==Signal::Closed?.55:1.3);
            if(!release||end<release)release=end;
            if(now>=release){automatic=false;release=0;last={};}
        }
        return automatic;
    }
    bool poll(double now,bool enabled,bool manual,bool verify,int sample){
        if(!enabled){automatic=false;game=last={};release=next=searchAt=0;}
        else if(now>=next){
            next=now+.25;
            step(now,!verify?detect(now):sample==1?Signal::Full:sample==2?Signal::Switched:
                        sample<0?Signal::Closed:Signal::None);
        }
        return manual||automatic;
    }
};
}
