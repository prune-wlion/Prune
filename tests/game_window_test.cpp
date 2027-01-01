// Optional, interactive Windows station only. Run in a private desktop that
// is never switched to the screen. No changes to real application windows.
#include "game_presence.h"
#include <cassert>
#include <cstdio>
#include <string>

namespace {
constexpr UINT sizeTest=WM_APP+52;
LRESULT CALLBACK sample(HWND w,UINT msg,WPARAM code,LPARAM arg){
    if(msg!=sizeTest)return DefWindowProcW(w,msg,code,arg);
    RECT frame{}; // exercise the physical primary monitor
    frame.right=GetSystemMetrics(SM_CXSCREEN);frame.bottom=GetSystemMetrics(SM_CYSCREEN);
    if(code==3){ShowWindow(w,SW_MINIMIZE);return 1;}
    if(IsZoomed(w))ShowWindow(w,SW_RESTORE);
    if(code==4){ShowWindow(w,SW_HIDE);return 1;}
    SetWindowLongW(w,GWL_STYLE,code==2?WS_OVERLAPPEDWINDOW:WS_POPUP);
    SetWindowPos(w,nullptr,0,0,frame.right,frame.bottom-(code==1?120:0),
        SWP_FRAMECHANGED|SWP_NOZORDER|SWP_SHOWWINDOW);
    if(code==2)ShowWindow(w,SW_MAXIMIZE);
    return 1;
}
int fixture(){
    WNDCLASSW c{};c.lpfnWndProc=sample;c.lpszClassName=L"UnityWndClass";
    c.hInstance=GetModuleHandleW(nullptr);
    if(!RegisterClassW(&c))return 2;
    HWND w=CreateWindowW(c.lpszClassName,L"",WS_POPUP,0,0,24,24,nullptr,nullptr,c.hInstance,nullptr);
    if(!w)return 3;
    MSG m{};
    SetTimer(w,7436,14000,nullptr);
    while(GetMessageW(&m,nullptr,0,0)>0){
        if(m.message==WM_CLOSE||(m.message==WM_TIMER&&m.wParam==7436))break;
        DispatchMessageW(&m);
    }
    DestroyWindow(w);
    return m.message==WM_CLOSE?0:5;
}
}
int main(int argc,char**){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(argc==2){
        wchar_t desktopName[128]{};DWORD size=0;
        if(!GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()),UOI_NAME,
                                      desktopName,sizeof desktopName,&size)||
           std::wstring(desktopName).find(L"PrunePresenceTest-")!=0)return 4;
        return fixture();
    }
    auto name=L"PrunePresenceTest-"+std::to_wstring(GetCurrentProcessId());
    auto base=GetThreadDesktop(GetCurrentThreadId());
    HDESK desktop=CreateDesktopW(name.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);
    if(!desktop||!SetThreadDesktop(desktop)){printf("Desktop unavailable %lu\n",GetLastError());return 2;}
    wchar_t exe[MAX_PATH]{};
    assert(GetModuleFileNameW(nullptr,exe,MAX_PATH)>0);
    STARTUPINFOW startup{};startup.cb=sizeof startup;startup.lpDesktop=name.data();
    PROCESS_INFORMATION process{};
    std::wstring args=L"test --fixture";
    assert(CreateProcessW(exe,args.data(),nullptr,nullptr,false,CREATE_NO_WINDOW,
                          nullptr,nullptr,&startup,&process));
    HWND w=nullptr;
    for(int n=0;n<120&&!w;++n){Sleep(15);w=FindWindowW(L"UnityWndClass",nullptr);}
    DWORD pid=0;
    if(!w||!GetWindowThreadProcessId(w,&pid)||pid!=process.dwProcessId){
        printf("Fixture unavailable, error %lu\n",GetLastError());return 3;
    }
    bool ok=true;
    prune::GamePresence tracker;
    double now=0;
    // Pass no foreground window, like starting while a chat overlay owns focus.
    ok&=!tracker.findPlayer(now,nullptr);
    for(int code:{0,1,2,0,3,4}){
        DWORD_PTR ret=0;
        if(!SendMessageTimeoutW(w,sizeTest,code,0,SMTO_ABORTIFHUNG,2000,&ret)||!ret){printf("msg %d failed %lu\n",code,GetLastError());ok=false;break;}
        Sleep(75);
        bool seen=prune::GamePresence::covers(w);
        printf("private window mode=%d fullscreen=%d\n",code,seen);
        ok&=seen==(code==0);
        now+=2;
        const bool tracked=tracker.findPlayer(now,nullptr);
        printf("player tracked without focus=%d, same PID=%d\n",tracked,tracker.game.pid==pid);
        ok&=tracked==(code!=4);
        if(tracked){
            ok&=tracker.game.pid==pid;
            now+=60;
            ok&=tracker.findPlayer(now,nullptr);
        }
        if(code==1){
            prune::GamePresence fresh;
            ok&=fresh.findPlayer(now,nullptr)&&fresh.game.handle==w;
            ok&=!fresh.poll(now+.1,false,false,false,0)&&!fresh.game.handle;
        }
    }
    PostMessageW(w,WM_CLOSE,0,0);
    ok&=WaitForSingleObject(process.hProcess,3000)==WAIT_OBJECT_0;
    DWORD status=0;ok&=GetExitCodeProcess(process.hProcess,&status)&&status==0;
    ok&=!prune::GamePresence::covers(w)&&!tracker.findPlayer(now+2,nullptr);
    CloseHandle(process.hThread);CloseHandle(process.hProcess);
    SetThreadDesktop(base);CloseDesktop(desktop);
    return ok?0:1;
}
