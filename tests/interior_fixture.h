#pragma once
// Real Win32 and UI Automation fixtures, hosted in a second instance of this
// executable. Only fixture handles reach the sensor. No focus or injected input.
#include "interior_sensor.h"
#include <windows.h>
#include <uiautomation.h>
#include <commctrl.h>
#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <chrono>
#include <cstdlib>

using namespace prune::terrain;
namespace {
struct Fixture {
    HWND root,toolbar,band,mask,divider,sidebar,uiToolbar,extra[3];
    LONG ready,types,names,values,patterns,slow;
};
Fixture* fixture=nullptr;
decltype(&UiaHostProviderFromHwnd) host;
decltype(&UiaReturnRawElementProvider) send;
class Item final:public IRawElementProviderSimple {
    HWND hwnd;
    LONG refs=1;
public:
    explicit Item(HWND h):hwnd(h){}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        *out=nullptr;
        if(id!=__uuidof(IUnknown)&&id!=__uuidof(IRawElementProviderSimple))return E_NOINTERFACE;
        *out=static_cast<IRawElementProviderSimple*>(this);
        AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {return InterlockedIncrement(&refs);}
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG remaining=InterlockedDecrement(&refs);
        if(!remaining)delete this;
        return remaining;
    }
    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* out) override {
        *out=ProviderOptions_ServerSideProvider;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** out) override {
        return host(hwnd,out);
    }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID,IUnknown** out) override {
        InterlockedIncrement(&fixture->patterns);*out=nullptr;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID id,VARIANT* out) override {
        *out={};
        if(id==UIA_NamePropertyId)InterlockedIncrement(&fixture->names);
        if(id==UIA_ValueValuePropertyId)InterlockedIncrement(&fixture->values);
        if(id==UIA_ControlTypePropertyId){
            InterlockedIncrement(&fixture->types);
            if(InterlockedExchange(&fixture->slow,0)==1)Sleep(230);
            out->vt=VT_I4;out->lVal=GetDlgCtrlID(hwnd);
        }
        return S_OK;
    }
};
LRESULT CALLBACK fixtureProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_APP+13&&w==fixture->root){
        static HWND palette=nullptr,menu=nullptr;
        if(wp==1){
            if(!palette)palette=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"",WS_POPUP,
                0,0,180,170,w,nullptr,GetModuleHandleW(nullptr),nullptr);
            assert(palette&&SetWindowPos(palette,HWND_BOTTOM,345+int(lp),195+int(lp),180,170,
                                        SWP_NOACTIVATE|SWP_SHOWWINDOW));
            return LRESULT(palette);
        }
        if(wp==2){
            if(!menu)menu=CreateWindowExW(0,L"OwnedGeometryFixture",L"",WS_CHILD,
                 325,107,151,124,w,HMENU(INT_PTR(UIA_MenuControlTypeId)),GetModuleHandleW(nullptr),nullptr);
            assert(menu&&SetWindowPos(menu,HWND_TOP,0,0,0,0,
                   SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW));
            return LRESULT(menu);
        }
        if(palette)ShowWindow(palette,SW_HIDE);
        if(menu)ShowWindow(menu,SW_HIDE);
        return 0;
    }
    if(msg==WM_GETOBJECT&&LONG(lp)==UiaRootObjectId&&w!=fixture->root&&GetDlgCtrlID(w)>0){
        auto provider=new Item(w);
        auto result=send(w,wp,lp,provider);
        provider->Release();
        return result;
    }
    if(msg==WM_APP+1){
        ShowWindow(fixture->band,SW_HIDE);
        ShowWindow(fixture->mask,SW_HIDE);
        SetWindowPos(fixture->divider,nullptr,200,116,6,230,SWP_NOACTIVATE|SWP_NOZORDER);
        return 0;
    }
    if(msg==WM_APP+2){
        // A control clipped at the client boundary must not invent a new edge.
        SetWindowPos(fixture->toolbar,nullptr,-70,25,570,35,SWP_NOACTIVATE|SWP_NOZORDER);
        return 0;
    }
    if(msg==WM_APP+3){
        SetWindowPos(fixture->toolbar,nullptr,10,25,570,35,SWP_NOACTIVATE|SWP_NOZORDER);
        for(int i=0;i<64;++i){
            HWND sibling=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|WS_VISIBLE,
                i,385,1,2,w,nullptr,GetModuleHandleW(nullptr),nullptr);
            assert(sibling);
        }
        return 0;
    }
    if(msg==WM_APP+4){
        for(HWND item:{fixture->sidebar,fixture->divider,fixture->uiToolbar,fixture->band,fixture->mask})
            ShowWindow(item,wp?SW_SHOWNOACTIVATE:SW_HIDE);
        return 0;
    }
    if(msg==WM_APP+5){
        SetWindowPos(fixture->divider,nullptr,210+int(wp),116,6,280,SWP_NOACTIVATE|SWP_NOZORDER);
        return 0;
    }
    if(msg==WM_APP+6){
        SetWindowPos(w,nullptr,123+int(wp),124+int(lp),0,0,SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOSIZE);
        return 0;
    }
    if(msg==WM_APP+7){
        if(!wp)ShowWindow(w,SW_HIDE);
        else {
            constexpr UINT flags=SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE;
            SetWindowPos(w,HWND_BOTTOM,0,0,0,0,flags|SWP_SHOWWINDOW);
            for(auto extra:fixture->extra)SetWindowPos(extra,HWND_BOTTOM,0,0,0,0,flags);
        }
        return 0;
    }
    if(msg==WM_APP+8){DestroyWindow(fixture->extra[2]);return 0;}
    if(msg==WM_APP+10){
        SetWindowPos(w,nullptr,0,0,620+int(wp),410,SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOMOVE);
        SetWindowPos(fixture->band,nullptr,10,65,570+int(wp),30,SWP_NOACTIVATE|SWP_NOZORDER);
        return 0;
    }
    if(msg==WM_APP+11){
        SetWindowPos(fixture->mask,HWND_TOP,10+int(wp),25,100,35,SWP_NOACTIVATE);
        return 0;
    }
    if(msg==WM_APP+12){
        auto bar=CreateWindowExW(0,STATUSCLASSNAMEW,L"",WS_CHILD|WS_VISIBLE|CCS_NORESIZE|CCS_NOPARENTALIGN,
             0,380,620,30,w,nullptr,GetModuleHandleW(nullptr),nullptr);
        assert(bar&&SetWindowPos(bar,HWND_TOP,0,380,620,30,SWP_NOACTIVATE));
        return 0;
    }
    if(msg==WM_APP+9){
        // Change only these fixtures' relative order, always behind user windows.
        constexpr UINT flags=SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE;
        if(wp)SetWindowPos(w,HWND_BOTTOM,0,0,0,0,flags);
        else for(auto extra:fixture->extra)SetWindowPos(extra,HWND_BOTTOM,0,0,0,0,flags);
        return 0;
    }
    if(msg==WM_TIMER|| (msg==WM_DESTROY&&w==fixture->root)){PostQuitMessage(0);return 0;}
    return DefWindowProcW(w,msg,wp,lp);
}
void serve(bool desktop){
    assert(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    HMODULE uia=LoadLibraryExW(L"UIAutomationCore.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    assert(uia);
    host=(decltype(host))(void*)GetProcAddress(uia,"UiaHostProviderFromHwnd");
    send=(decltype(send))(void*)GetProcAddress(uia,"UiaReturnRawElementProvider");
    assert(host&&send);
    INITCOMMONCONTROLSEX init{sizeof(init),ICC_BAR_CLASSES|ICC_COOL_CLASSES};
    assert(InitCommonControlsEx(&init));
    WNDCLASSW wc{};wc.hInstance=GetModuleHandle(nullptr);wc.lpfnWndProc=fixtureProc;
    wc.lpszClassName=L"OwnedGeometryFixture";assert(RegisterClassW(&wc));
    fixture->root=CreateWindowExW(desktop?0:WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,L"",WS_POPUP,
        123,124,620,410,nullptr,nullptr,wc.hInstance,nullptr);
    assert(fixture->root);
    auto child=[&](LPCWSTR cls,int id,int x,int y,int width,int height){
        auto w=CreateWindowExW(0,cls,L"",WS_CHILD|WS_VISIBLE|CCS_NORESIZE|CCS_NOPARENTALIGN,
             x,y,width,height,fixture->root,HMENU(INT_PTR(id)),wc.hInstance,nullptr);
        assert(w&&SetWindowPos(w,HWND_TOP,x,y,width,height,SWP_NOACTIVATE));
        return w;
    };
    fixture->toolbar=child(TOOLBARCLASSNAMEW,1,10,25,570,35);
    fixture->band=child(REBARCLASSNAMEW,2,10,65,570,30);
    fixture->mask=child(L"STATIC",3,10,25,100,35);
    fixture->sidebar=child(wc.lpszClassName,UIA_PaneControlTypeId,desktop?0:10,116,desktop?196:140,desktop?280:230);
    fixture->divider=child(wc.lpszClassName,UIA_SeparatorControlTypeId,desktop?210:150,116,6,desktop?280:230);
    child(wc.lpszClassName,UIA_ThumbControlTypeId,230,250,340,7);
    fixture->uiToolbar=child(wc.lpszClassName,UIA_ToolBarControlTypeId,230,265,340,28);
    child(wc.lpszClassName,UIA_EditControlTypeId,230,300,340,28);
    SetWindowPos(fixture->root,HWND_BOTTOM,0,0,0,0,
                 SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE);
    if(desktop)for(int i=0;i<3;++i){
        auto w=CreateWindowExW(0,wc.lpszClassName,L"",WS_POPUP,
            10,25+146*i,340,134,nullptr,nullptr,wc.hInstance,nullptr);
        assert(w);
        fixture->extra[i]=w;
        auto bar=CreateWindowExW(0,TOOLBARCLASSNAMEW,L"",WS_CHILD|WS_VISIBLE|CCS_NORESIZE|CCS_NOPARENTALIGN,
                                 10,45,310,34,w,nullptr,wc.hInstance,nullptr);
        assert(bar&&SetWindowPos(bar,HWND_TOP,10,45,310,34,SWP_NOACTIVATE));
        SetWindowPos(w,HWND_BOTTOM,0,0,0,0,SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE);
    }
    // Only the optional 20-cycle desktop run can outlive the 30 s orphan
    // guard. Individual assertions and per-operation deadlines stay unchanged.
    const UINT watchdog=desktop?(std::getenv("PRUNE_RESIZE_STRESS")?90000u:30000u):10000u;
    SetTimer(fixture->root,1,watchdog,nullptr);
    InterlockedExchange(&fixture->ready,1);
    MSG message;
    while(GetMessageW(&message,nullptr,0,0)>0){TranslateMessage(&message);DispatchMessageW(&message);}
    if(IsWindow(fixture->root))DestroyWindow(fixture->root);
    CoUninitialize();
}
int fixtureMain(int argc,char** argv,bool desktop,void (*run)(DWORD)){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
    HANDLE mapping=argc==2?HANDLE(std::stoull(argv[1])):
        CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(Fixture),nullptr);
    assert(mapping);
    fixture=static_cast<Fixture*>(MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,sizeof(Fixture)));
    assert(fixture);
    if(argc==2){serve(desktop);return 0;}
    wchar_t path[MAX_PATH]{};
    assert(GetModuleFileNameW(nullptr,path,MAX_PATH));
    std::wstring cmd=L"\""+std::wstring(path)+L"\" "+std::to_wstring(UINT_PTR(mapping));
    STARTUPINFOW si{};si.cb=sizeof(si);
    PROCESS_INFORMATION proc{};
    assert(CreateProcessW(path,cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&proc));
    auto start=GetTickCount64();
    while(!fixture->ready&&GetTickCount64()-start<2000)Sleep(1);
    assert(fixture->ready);
    run(proc.dwProcessId);
    PostMessageW(fixture->root,WM_CLOSE,0,0);
    assert(WaitForSingleObject(proc.hProcess,3000)==WAIT_OBJECT_0);
    CloseHandle(proc.hThread);CloseHandle(proc.hProcess);
    UnmapViewOfFile(fixture);CloseHandle(mapping);
    return 0;
}
}
