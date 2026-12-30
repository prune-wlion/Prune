// Independent private desktop. Call the picker's own window procedure with
// fixture coordinates only. No SwitchDesktop, SendInput or external window.
#include "mark_rail.h"
#include <windows.h>
#include <shellscalingapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <string>
using namespace prune;
using namespace prune::terrain;
namespace {
constexpr int W=756,H=426;
constexpr int X=74,Y=84;
#ifdef PRUNE_MARK_CAPTURE
Gdiplus::Bitmap* preview=nullptr;
void paper(Gdiplus::Bitmap& b){
    preview=&b;
    Gdiplus::Graphics g(&b);g.Clear(Gdiplus::Color(0xfffaf7f4));
    Gdiplus::SolidBrush surface(0xffe6dee8);
    g.FillRectangle(&surface,0,181,W,47);
    g.FillRectangle(&surface,524,0,5,H);
}
void save(const wchar_t* path){
    const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    assert(preview&&preview->Save(path,&png,nullptr)==Gdiplus::Ok);
    preview=nullptr;
}
#endif
HWND testWindow(int x,int y,int w,int h){
    HWND hwnd=CreateWindowExW(WS_EX_NOACTIVATE,L"STATIC",L"",WS_POPUP,
                             x,y,w,h,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(hwnd);
    assert(SetWindowPos(hwnd,HWND_TOP,x,y,w,h,SWP_SHOWWINDOW|SWP_NOACTIVATE));
    return hwnd;
}
HWND picker(){
    HWND hit=FindWindowW(L"Prune.RailPicker",nullptr);
    assert(hit&&GetWindowThreadProcessId(hit,nullptr)==GetCurrentThreadId());
    return hit;
}
void event(UINT msg,int x=0,int y=0){
    HWND hit=picker();
    auto proc=reinterpret_cast<WNDPROC>(GetWindowLongPtrW(hit,GWLP_WNDPROC));
    CallWindowProcW(proc,hit,msg,msg==WM_KEYDOWN?VK_ESCAPE:msg==WM_MOUSEMOVE?MK_LBUTTON:0,
                    MAKELPARAM(x,y));
}
void run(){
    auto host=testWindow(X,Y,W,H);
    const Window id=Window(host);
    const HWND focus=GetForegroundWindow();
    UINT dx=96,dy=96;
    GetDpiForMonitor(MonitorFromWindow(host,MONITOR_DEFAULTTONEAREST),MDT_EFFECTIVE_DPI,&dx,&dy);
    RailPicker mark;
    Window got=0;Box line{};
    auto begin=[&](bool pink=false){
        assert(mark.begin(id,pink)&&mark.active());
        assert(GetForegroundWindow()==focus);
        assert(GetWindowLongW(picker(),GWL_EXSTYLE)&WS_EX_NOACTIVATE);
        assert(!(GetWindowLongW(picker(),GWL_EXSTYLE)&WS_EX_TRANSPARENT));
        mark.tick(1);mark.tick(1.3);
        assert(!mark.take(got,line));
    };
    auto check=[&](int x,int y,int w,int h){
        unsigned inputDpi=0;
        assert(mark.take(got,line,&inputDpi)&&got==id&&!mark.take(got,line));
        assert(inputDpi==std::clamp(dx,72u,384u));
        assert(line.left==X+x&&line.top==Y+y&&line.width()==w&&line.height()==h);
        assert(!IsWindowVisible(picker())&&!GetCapture());
        mark.tick(1.45);assert(mark.active()); // fading but no longer taking input
        mark.tick(1.7);assert(!mark.active());
        assert(GetForegroundWindow()==focus);
    };
    assert(!mark.begin(0,false));
#ifdef PRUNE_MARK_CAPTURE
    Gdiplus::Bitmap example(W,H,PixelFormat32bppPARGB);
    paper(example);
#endif
    begin();
#ifdef PRUNE_MARK_CAPTURE
    save(L"build/mark3/start.png");
    paper(example);
#endif
    event(WM_LBUTTONDOWN,W-5,181);
    event(WM_MOUSEMOVE,4,177);mark.tick(1.35);
#ifdef PRUNE_MARK_CAPTURE
    save(L"build/mark3/horizontal.png");
#endif
    event(WM_LBUTTONUP,4,177);check(0,181,W,1);
    begin(true);
    event(WM_LBUTTONDOWN,524,H-5);
    event(WM_MOUSEMOVE,460,H-19);mark.tick(1.31);
    event(WM_MOUSEMOVE,530,4);
#ifdef PRUNE_MARK_CAPTURE
    paper(example);
#endif
    mark.tick(1.36);
#ifdef PRUNE_MARK_CAPTURE
    save(L"build/mark3/vertical.png");
#endif
    event(WM_LBUTTONUP,530,4);check(524,0,1,H);
    std::cout<<"PASS horizontal and vertical lock, reverse drags, snap and single consumption, DPI "<<dx<<"\n";
    begin();
    int minimum=int(std::ceil(56*dx/96.));
    event(WM_LBUTTONDOWN,140,190);event(WM_LBUTTONUP,140+minimum-2,189);
    assert(mark.active()&&!mark.take(got,line)&&!GetCapture());
    event(WM_LBUTTONDOWN,140,190);event(WM_LBUTTONUP,140+minimum-1,192);
    check(140,190,minimum,1);

    auto cover=testWindow(X+321,Y,35,H);
    begin();
    HRGN mask=CreateRectRgn(0,0,0,0);
    assert(GetWindowRgn(picker(),mask)>NULLREGION);
    assert(PtInRegion(mask,20,187)&&!PtInRegion(mask,332,187));DeleteObject(mask);
    event(WM_LBUTTONDOWN,8,187);event(WM_LBUTTONUP,555,187);
    assert(!mark.take(got,line));
    event(WM_LBUTTONDOWN,64,187);event(WM_LBUTTONUP,310,187);
    check(64,187,247,1);
    DestroyWindow(cover);
    begin();
    event(WM_LBUTTONDOWN,20,50);
    cover=testWindow(X+280,Y+40,90,60);
    event(WM_LBUTTONUP,600,50);
    assert(!mark.take(got,line));
    mark.cancel();DestroyWindow(cover);
    cover=testWindow(X,Y,3,H);
    begin();event(WM_LBUTTONDOWN,6,90);event(WM_LBUTTONUP,402,90);
    check(6,90,397,1); // do not snap across a covering window
    DestroyWindow(cover);
    cover=testWindow(X,Y,W,H);
    assert(!mark.begin(id,false)&&!mark.active());
    DestroyWindow(cover);
    auto left=testWindow(X,Y,W/2,H);
    auto right=testWindow(X+W/2,Y,W-W/2,H);
    assert(!mark.begin(id,true)&&!mark.active()); // full cover by two hosts
    assert(mark.begin(Window(left),true));
    event(WM_LBUTTONDOWN,20,60);
    assert(mark.begin(Window(right),false)&&!GetCapture());
    event(WM_LBUTTONDOWN,36,50);event(WM_LBUTTONUP,294,50);
    assert(mark.take(got,line)&&got==Window(right)&&line.left==X+W/2+36&&line.top==Y+50);
    mark.cancel();DestroyWindow(left);DestroyWindow(right);
    std::cout<<"PASS minimum DIP length, higher window, live obstruction and no snap across occlusion\n";
    begin();event(WM_LBUTTONDOWN,84,51);event(WM_KEYDOWN);
    assert(!GetCapture()&&!mark.take(got,line));mark.tick(2);assert(!mark.active());
    begin();event(WM_RBUTTONUP);mark.tick(2);assert(!mark.active()&&!mark.take(got,line));
    begin();mark.tick(30);mark.tick(31);assert(!mark.active());
    DWORD gd=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    DWORD ui=GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS);
    for(int n=0;n<16;n++){
        begin(n%2);event(WM_LBUTTONDOWN,28,65);
        event(WM_MOUSEMOVE,464,66);mark.tick(1.35);mark.cancel();
    }
    assert(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<=gd);
    assert(GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS)<=ui);
    begin();event(WM_LBUTTONDOWN,20,28);
    SetWindowPos(host,nullptr,X,Y,W-60,H,SWP_NOACTIVATE|SWP_NOZORDER);
    event(WM_LBUTTONUP,532,28);assert(!mark.take(got,line));mark.cancel();
    begin();DestroyWindow(host);mark.tick(3);mark.tick(4);
    assert(!mark.active()&&!GetCapture());
    assert(!FindWindowW(L"Prune.RailPicker",nullptr));
    std::cout<<"PASS right button, escape, timeout, resize, destroy, release, no activation and 16 cleanup cycles\n";
}
}
#ifdef PRUNE_MARK_CAPTURE
namespace prune {
void saveMarkInk(const void* pixels,int stride,int w,int h,int x,int y,BYTE alpha){
    if(!preview||alpha!=255)return;
    Gdiplus::Bitmap src(w,h,stride,PixelFormat32bppPARGB,(BYTE*)pixels);
    Gdiplus::Graphics g(preview);g.DrawImage(&src,x-X,y-Y,w,h);
}
}
#endif
int main(int argc,char**){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(argc==2){
        wchar_t name[128]{};DWORD n=0;
        assert(GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()),UOI_NAME,name,sizeof(name),&n));
        assert(std::wstring(name).find(L"PruneMarkTest_")==0);
        Gdiplus::GdiplusStartupInput settings;ULONG_PTR gdip=0;
        assert(Gdiplus::GdiplusStartup(&gdip,&settings,nullptr)==Gdiplus::Ok);
        run();
        Gdiplus::GdiplusShutdown(gdip);
        return 0;
    }
    std::wstring name=L"PruneMarkTest_"+std::to_wstring(GetCurrentProcessId());
    auto desk=CreateDesktopW(name.c_str(),nullptr,nullptr,0,DESKTOP_READOBJECTS|DESKTOP_WRITEOBJECTS|
        DESKTOP_ENUMERATE|DESKTOP_CREATEWINDOW,nullptr);
    assert(desk);
    wchar_t exe[MAX_PATH];assert(GetModuleFileNameW(nullptr,exe,MAX_PATH));
    auto cmd=L"\""+std::wstring(exe)+L"\" fixture";
    STARTUPINFOW si{};si.cb=sizeof(si);si.lpDesktop=name.data();
    PROCESS_INFORMATION pi{};
    assert(CreateProcessW(exe,cmd.data(),nullptr,nullptr,TRUE,0,nullptr,nullptr,&si,&pi));
    DWORD wait=WaitForSingleObject(pi.hProcess,15000),code=1;
    assert(wait==WAIT_OBJECT_0&&GetExitCodeProcess(pi.hProcess,&code));
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);CloseDesktop(desk);
    return int(code);
}
