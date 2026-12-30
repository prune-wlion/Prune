// Geometry-only laboratory. This file is never linked into Prune.exe.
// Accept only explicitly constructed children in this process. Never ask
// a control or accessibility provider for its value, caption or children.
#include <windows.h>
#include <commctrl.h>
#include <cassert>
#include <iostream>
#include <vector>
#include <string_view>
namespace {
struct Rail {HWND owner;RECT rect;};
std::vector<Rail> survey(HWND root){
    std::vector<Rail> out;
    DWORD pid=0;
    GetWindowThreadProcessId(root,&pid);
    if(pid!=GetCurrentProcessId()||!IsWindowVisible(root)||IsIconic(root))return out;
    RECT client{};GetClientRect(root,&client);
    MapWindowPoints(root,nullptr,reinterpret_cast<POINT*>(&client),2);
    for(auto child=GetWindow(root,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)){
        if(!IsWindowVisible(child))continue;
        wchar_t kind[80]{};
        if(!GetClassNameW(child,kind,80))continue;
        if(std::wstring_view(kind)!=TOOLBARCLASSNAMEW&&std::wstring_view(kind)!=REBARCLASSNAMEW)continue;
        RECT b{},check{};
        if(!GetWindowRect(child,&b)||b.right-b.left<128||b.bottom-b.top<12||b.bottom-b.top>94||
           !IntersectRect(&check,&client,&b)||!EqualRect(&check,&b))continue;
        bool clear=true;
        for(auto above=GetWindow(root,GW_CHILD);above&&above!=child;above=GetWindow(above,GW_HWNDNEXT)){
            RECT mask{},common{};
            if(IsWindowVisible(above)&&GetWindowRect(above,&mask)&&IntersectRect(&common,&mask,&b)){
                clear=false;break;
            }
        }
        if(clear)out.push_back({child,b});
    }
    return out;
}
}
int main(){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    INITCOMMONCONTROLSEX init{sizeof(init),ICC_BAR_CLASSES|ICC_COOL_CLASSES};
    assert(InitCommonControlsEx(&init));
    auto module=GetModuleHandleW(nullptr);
    HWND pane=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",nullptr,
        WS_POPUP|WS_CLIPCHILDREN,160,160,550,400,nullptr,nullptr,module,nullptr);
    auto child=[&](LPCWSTR cls,int top){
        HWND w=CreateWindowExW(0,cls,nullptr,WS_CHILD|WS_VISIBLE|CCS_NORESIZE|CCS_NOPARENTALIGN,
            15,top,505,32,pane,nullptr,module,nullptr);
        assert(w);return w;
    };
    assert(pane);
    auto bar=child(TOOLBARCLASSNAMEW,85),rebar=child(REBARCLASSNAMEW,154);
    child(L"STATIC",235);
    auto move=[](HWND w,HWND order,int x,int y,int width,int h){
        assert(SetWindowPos(w,order,x,y,width,h,SWP_NOACTIVATE|SWP_SHOWWINDOW));
    };
    move(pane,HWND_BOTTOM,160,160,550,400);
    move(bar,HWND_TOP,15,85,505,32);move(rebar,HWND_TOP,15,154,505,32);
    auto found=survey(pane);assert(found.size()==2&&found[0].rect.top==314);
    HWND mask=child(L"STATIC",80);
    move(mask,HWND_TOP,10,80,100,60);
    auto visible=survey(pane);assert(visible.size()==1&&visible[0].owner==rebar);
    ShowWindow(mask,SW_HIDE);
    move(bar,HWND_TOP,15,85,80,32);assert(survey(pane).size()==1);
    ShowWindow(rebar,SW_HIDE);assert(survey(pane).empty());
    DestroyWindow(pane);
    std::cout<<"PASS process-local geometry experiment: toolbar and rebar, overlapping sibling, undersized, hidden and unsupported controls\n";
}