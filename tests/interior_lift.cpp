// One stationary, non-activating HWND with one *virtual* UIA separator.
// No child window exists for Prune to track with GetWindowRect.
#include <windows.h>
#include <uiautomation.h>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <initializer_list>

namespace {
constexpr UINT lift=WM_APP+201, reads=lift+1, sensitive=lift+2, record=lift+3;
constexpr int width=920,height=500;
HWND root;
LONG pos=320,boxes=0,privateRequests=0,lateBox=0;
decltype(&UiaHostProviderFromHwnd) host;
decltype(&UiaReturnRawElementProvider) provide;

// Recording mode publishes our own GDI back buffer. The collector cannot
// see windows covering the stage or any part of the surrounding desktop.
struct Buffer {
    HANDLE section=nullptr;
    HDC dc=nullptr;
    HBITMAP image=nullptr,old=nullptr;
    bool resizing=false;
    bool open(){
        if(dc)return true;
        wchar_t key[80];
        std::swprintf(key,80,L"Local\\Prune.Verify.Lift.%lu",GetCurrentProcessId());
        section=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,width*height*4,key);
        if(!section||GetLastError()==ERROR_ALREADY_EXISTS)return false;
        BITMAPINFO bi{};auto& h=bi.bmiHeader;
        h.biSize=sizeof(h);h.biWidth=width;h.biHeight=-height;h.biPlanes=1;h.biBitCount=32;
        void* pixels=nullptr;
        image=CreateDIBSection(nullptr,&bi,DIB_RGB_COLORS,&pixels,section,0);
        if(!image)return false;
        dc=CreateCompatibleDC(nullptr);
        if(!dc)return false;
        old=HBITMAP(SelectObject(dc,image));paint();
        return true;
    }
    void paint(){
        auto rect=[&](int x,int y,int w,int h,COLORREF color){
            RECT r{x,y,x+w,y+h};
            SetDCBrushColor(dc,color);
            FillRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));
        };
        auto label=[&](int x,int y,const wchar_t* text,int px,int weight,COLORREF color){
            auto font=CreateFontW(-px,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
            auto base=SelectObject(dc,font);
            SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
            TextOutW(dc,x,y,text,lstrlenW(text));SelectObject(dc,base);DeleteObject(font);
        };
        const COLORREF plum=RGB(79,62,93),dim=RGB(126,113,137);
        rect(0,0,width,height,RGB(245,242,248));
        label(32,22,L"Prune",20,FW_BOLD,plum);
        label(116,25,L"UIA 虚拟分隔线",16,FW_NORMAL,dim);
        label(712,25,L"自建测试窗口   /   无子窗口",14,FW_NORMAL,dim);
        if(pos>=0){
            rect(0,pos+4,width,height-pos-4,RGB(228,222,236));
            rect(32,pos,width-64,4,resizing?RGB(119,93,149):RGB(160,147,176));
            label(32,pos+22,L"终端",16,FW_BOLD,plum);
            label(96,pos+23,L"输出       调试控制台",15,FW_NORMAL,dim);
            label(32,pos+61,L">",20,FW_BOLD,plum);
            rect(56,pos+67,2,16,dim);
            if(resizing){
                rect(440,pos-5,40,14,plum);
                for(int y:{-1,4})rect(450,pos+y,20,1,RGB(254,244,255));
            }
        }else label(32,64,L"终端面板已关闭",16,FW_NORMAL,dim);
        GdiFlush();
    }
    ~Buffer(){
        if(dc){SelectObject(dc,old);DeleteDC(dc);}
        if(image)DeleteObject(image);
        if(section)CloseHandle(section);
    }
} buffer;

struct Element final : IRawElementProviderSimple,IRawElementProviderFragment,IRawElementProviderFragmentRoot {
    const bool bar;
    LONG refs=1; // lifetime owned by the fixture, including retained UIA references
    explicit Element(bool child):bar(child){}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
        *out=nullptr;
        if(id==__uuidof(IUnknown)||id==__uuidof(IRawElementProviderSimple))*out=static_cast<IRawElementProviderSimple*>(this);
        if(id==__uuidof(IRawElementProviderFragment))*out=static_cast<IRawElementProviderFragment*>(this);
        if(id==__uuidof(IRawElementProviderFragmentRoot)&&!bar)*out=static_cast<IRawElementProviderFragmentRoot*>(this);
        if(!*out)return E_NOINTERFACE;
        AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return InterlockedIncrement(&refs);}
    ULONG STDMETHODCALLTYPE Release()override{return InterlockedDecrement(&refs);}
    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* v)override{
        *v=ProviderOptions_ServerSideProvider;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID,IUnknown** out)override{*out=nullptr;return S_OK;}
    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID id,VARIANT* out)override{
        *out={};
        if(id==UIA_NamePropertyId||id==UIA_ValueValuePropertyId)InterlockedIncrement(&privateRequests);
        if(id==UIA_ControlTypePropertyId){
            out->vt=VT_I4;out->lVal=bar?UIA_SeparatorControlTypeId:UIA_WindowControlTypeId;
        }else if(id==UIA_IsOffscreenPropertyId){
            out->vt=VT_BOOL;out->boolVal=bar&&pos<0?VARIANT_TRUE:VARIANT_FALSE;
        }else if(id==UIA_IsControlElementPropertyId||id==UIA_IsContentElementPropertyId){
            out->vt=VT_BOOL;out->boolVal=VARIANT_TRUE;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** out)override{
        *out=nullptr;return bar?S_OK:host(root,out);
    }
    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY** out)override{
        *out=nullptr;
        if(!bar)return S_OK;
        *out=SafeArrayCreateVector(VT_I4,0,2);
        if(!*out)return E_OUTOFMEMORY;
        LONG ids[]={UiaAppendRuntimeId,1};
        for(LONG i=0;i<2;++i)SafeArrayPutElement(*out,&i,&ids[i]);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect* out)override{
        RECT b{};GetClientRect(root,&b);MapWindowPoints(root,nullptr,reinterpret_cast<POINT*>(&b),2);
        if(bar){
            InterlockedIncrement(&boxes);
            if(auto delay=InterlockedExchange(&lateBox,0))Sleep(delay);
            *out={double(b.left+32),double(b.top+pos),width-64.,4.};
        }else *out={double(b.left),double(b.top),double(b.right-b.left),double(b.bottom-b.top)};
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection direction,IRawElementProviderFragment** out)override;
    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY** out)override{*out=nullptr;return S_OK;}
    HRESULT STDMETHODCALLTYPE SetFocus()override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot** out)override;
    HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double,double,IRawElementProviderFragment** out)override{
        *out=nullptr;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetFocus(IRawElementProviderFragment** out)override{*out=nullptr;return S_OK;}
};
Element window(false),separator(true);
HRESULT Element::get_FragmentRoot(IRawElementProviderFragmentRoot** out){
    *out=&window;window.AddRef();return S_OK;
}
HRESULT Element::Navigate(NavigateDirection direction,IRawElementProviderFragment** out){
    *out=nullptr;
    if(bar&&direction==NavigateDirection_Parent)*out=&window;
    if(!bar&&pos>=0&&(direction==NavigateDirection_FirstChild||direction==NavigateDirection_LastChild))
        *out=&separator;
    if(*out)(*out)->AddRef();
    return S_OK;
}
LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_GETOBJECT&&LONG(lp)==UiaRootObjectId)return provide(w,wp,lp,&window);
    if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATEANDEAT;
    if(msg==WM_NCHITTEST)return HTTRANSPARENT;
    if(msg==lift){
        if(lp>=height||lp< -1)return 0;
        InterlockedExchange(&pos,LONG(lp));
        if(wp&12)InterlockedExchange(&lateBox,wp&8?550:195);
        if(buffer.dc){buffer.resizing=wp&2;buffer.paint();}
        if(wp&1)NotifyWinEvent(pos<0?EVENT_OBJECT_HIDE:EVENT_OBJECT_LOCATIONCHANGE,w,OBJID_CLIENT,CHILDID_SELF);
        InvalidateRect(w,nullptr,FALSE);return 1;
    }
    if(msg==reads)return boxes;
    if(msg==sensitive)return privateRequests;
    if(msg==record)return buffer.open();
    if(msg==WM_PAINT){
        PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);
        if(buffer.dc){
            BitBlt(dc,0,0,width,height,buffer.dc,0,0,SRCCOPY);
            EndPaint(w,&ps);return 0;
        }
        RECT area{0,0,width,height};FillRect(dc,&area,GetSysColorBrush(COLOR_WINDOW));
        if(pos>=0){RECT line{32,pos,width-32,pos+4};FillRect(dc,&line,GetSysColorBrush(COLOR_BTNSHADOW));}
        EndPaint(w,&ps);return 0;
    }
    if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}
    return DefWindowProcW(w,msg,wp,lp);
}
}
int main(int argc,char** argv){
    if(argc!=3)return 1;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 2;
    auto dll=LoadLibraryExW(L"UIAutomationCore.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    host=(decltype(host))(void*)GetProcAddress(dll,"UiaHostProviderFromHwnd");
    provide=(decltype(provide))(void*)GetProcAddress(dll,"UiaReturnRawElementProvider");
    if(!host||!provide)return 3;
    WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpfnWndProc=proc;wc.lpszClassName=L"Prune.Playground.Panels";
    if(!RegisterClassW(&wc))return 4;
    root=CreateWindowExW(0,wc.lpszClassName,L"",WS_POPUP|WS_CLIPCHILDREN,
        std::atoi(argv[1]),std::atoi(argv[2]),width,height,nullptr,nullptr,wc.hInstance,nullptr);
    if(!root||!SetWindowPos(root,HWND_BOTTOM,0,0,0,0,SWP_SHOWWINDOW|SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE))
        return 5;
    std::printf("%llu\n",static_cast<unsigned long long>(reinterpret_cast<UINT_PTR>(root)));
    std::fflush(stdout);
    MSG message{};
    while(GetMessageW(&message,nullptr,0,0)>0)DispatchMessageW(&message);
    provide(root,0,0,nullptr);CoUninitialize();
}
