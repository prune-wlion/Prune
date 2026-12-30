// Exercise a cloaked popup with synthetic window identities. The test writes
// only its own temporary ini and sends input directly to its own UI thread.
#include "config.h"
#include "focus.h"
#include "menu.h"
#include "terrain_apps.h"
#include <objidl.h>
#include <gdiplus.h>
#include <cassert>
#include <cstdio>
#include <set>

using namespace prune;
namespace {
void persistence() {
    wchar_t dir[MAX_PATH],file[MAX_PATH];
    assert(GetTempPathW(MAX_PATH,dir)&&GetTempFileNameW(dir,L"ptm",0,file));
    FILE* f=_wfopen(file,L"wb");
    assert(f);
    std::fputs("version=4\r\nsize=64\r\nx=-880\r\ny=73\r\nbeatspeed=165\r\n"
               "gravity=0\r\nroam=0\r\nminutes=67\r\n",f);
    assert(!std::fclose(f));
    Config old;
    old.loadFile(file,false);
    assert(old.saved&&old.x==-880&&old.y==73&&old.zyDip==52&&old.beat.speed==165);
    assert(old.terrain.enabled&&old.terrain.autonomous&&old.terrain.avoidFullscreen);
    assert(old.terrain.sides&&old.terrain.underside&&old.terrain.screen&&old.terrain.excluded.empty());
    auto& t=old.terrain;
    t.enabled=t.autonomous=t.sides=t.underside=t.screen=t.avoidFullscreen=false;
    t.speed=75;t.jump=150;t.gravity=50;t.bounce=110;t.climb=135;
    terrain::AppList list;
    for(int i=0;i<55;++i)list.emplace(L"测试 程序 "+std::to_wstring(i)+L".exe",true);
    t.excluded=terrain::excludedApps(list);
    assert(old.save());
    Config saved;
    saved.loadFile(file,false);
    const auto& s=saved.terrain;
    assert(!s.enabled&&!s.autonomous&&!s.sides&&!s.underside&&!s.screen&&!s.avoidFullscreen);
    assert(s.speed==75&&s.jump==150&&s.gravity==50&&s.bounce==110&&s.climb==135);
    assert(s.excluded==t.excluded&&saved.beat.speed==165&&saved.customMinutes==67);
    assert(!saved.gravity&&!saved.roam&&saved.zyDip==52);
    f=_wfopen(file,L"wb");
    assert(f);
    std::fputs("terrainspeed=-100\nterrainbounce=999\nterrainclimb=bad\n"
               "terrainexcluded= My App.exe ;my app.EXE; ;C:\\Apps\\bad.exe; 测试.exe \nsize=68\n",f);
    assert(!std::fclose(f));
    Config malformed;
    malformed.loadFile(file,false);
    assert(malformed.terrain.speed==50&&malformed.terrain.bounce==150&&malformed.terrain.climb==100);
    assert(malformed.terrain.excluded==L"My App.exe;测试.exe"&&malformed.dip==68);
    assert(!terrain::validApp(L"a;b.exe")&&!terrain::validApp(L"a\nb.exe"));
    assert(!terrain::validApp(std::wstring(256,L'x'))&&!terrain::validApp(L"other/bad.exe"));
    malformed.terrain.excluded=L"sample.exe;bad.exe\r\nsize=120";
    assert(malformed.save());
    Config clean;
    clean.loadFile(file,false);
    assert(clean.dip==68&&clean.terrain.excluded==L"sample.exe");
    assert(DeleteFileW(file));
}

struct Popup {
    HWND window=nullptr;
    static BOOL CALLBACK find(HWND w,LPARAM context) {
        wchar_t name[64]{};
        if(GetClassNameW(w,name,64)&&!std::wcscmp(name,L"Prune.Menu"))
            reinterpret_cast<Popup*>(context)->window=w;
        return TRUE;
    }
    RECT bounds() const {RECT r{};assert(GetClientRect(window,&r));return r;}
    void page(int height) const {
        const auto r=bounds();
        assert(std::abs(r.bottom-r.right*height/228.)<2);
        RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
    }
    void key(int vk) const {SendMessageW(window,WM_KEYDOWN,vk,1);}
    void mouse(UINT message,int x,int y) const {
        const auto scale=bounds().right/228.;
        SendMessageW(window,message,message==WM_LBUTTONDOWN?MK_LBUTTON:0,
                     MAKELPARAM(std::lround(x*scale),std::lround(y*scale)));
    }
    void click(int x,int y) const {
        mouse(WM_MOUSEMOVE,x,y);mouse(WM_LBUTTONDOWN,x,y);mouse(WM_LBUTTONUP,x,y);
    }
};

void interact(HWND owner,bool little) {
    Config cfg;
    cfg.terrain.excluded=L"Z.exe"; // A saved exclusion whose app is closed.
    TerrainMenu desktop;
    for(unsigned i=0;i<10;++i) {
        const std::wstring name=i==9?L"a.EXE":std::wstring(1,wchar_t(L'A'+i))+L".exe";
        desktop.snapshot.windows.push_back({i+1,100+i,{-640,24,340,600},name});
    }
    bool debug=false;
    std::set<terrain::Window> ignored;
    desktop.change=[&](const auto& t){cfg.terrain=t;};
    desktop.showDebug=[&](bool show){debug=show;};
    desktop.excluded=[&](const auto& w){return ignored.count(w.hwnd)>0;};
    desktop.setExcluded=[&](const auto& w,bool on) {
        assert(w.generation==99+w.hwnd);
        if(on)ignored.insert(w.hwnd);else ignored.erase(w.hwnd);
    };
    // Do not block the popup loop while the panel changes height. Advance
    // one input group after each corresponding page is fully submitted.
    int stage=0;
    auto pump=[&]() -> DWORD {
        Popup ui;
        EnumThreadWindows(GetCurrentThreadId(),Popup::find,reinterpret_cast<LPARAM>(&ui));
        assert(ui.window&&GetWindow(ui.window,GW_OWNER)==owner);
        if(SendMessageW(ui.window,WM_APP+90,0,0))return 8;
        const auto& t=cfg.terrain;
        switch(stage++){
        case 0:
            ui.page(294);
            if(little){SendMessageW(ui.window,WM_CHAR,L'g',0);++stage;}
            else ui.click(110,229);
            break;
        case 1:
            ui.page(325);ui.click(110,260);break;
        case 2:
            ui.page(386);
            ui.click(198,64);ui.click(198,95);ui.click(198,126);
            assert(!t.enabled&&!t.autonomous&&!t.avoidFullscreen);
            ui.click(198,64);
            ui.click(100,167);break;
        case 3:
            ui.page(180);
            ui.click(198,64);ui.click(198,95);ui.click(198,126);
            assert(t.enabled&&!t.sides&&!t.underside&&!t.screen);
            ui.key(VK_BACK);break;
        case 4:ui.page(386);ui.click(100,198);break;
        case 5:
            ui.page(363);
            ui.mouse(WM_LBUTTONDOWN,20,82);
            assert(t.speed==50);
            ui.mouse(WM_MOUSEMOVE,208,82);
            assert(t.speed==150);
            ui.mouse(WM_LBUTTONUP,114,82);
            SendMessageW(ui.window,WM_MOUSEWHEEL,MAKEWPARAM(0,WHEEL_DELTA),0);
            assert(t.speed==105);
            ui.key(VK_HOME);ui.key(VK_RIGHT);
            assert(t.speed==55);
            ui.key(VK_END);ui.key(VK_LEFT);
            for(int i=1;i<5;++i)ui.click(20+47*(i-1),82+47*i);
            assert(t.speed==145&&t.jump==50&&t.gravity==75&&t.bounce==100&&t.climb==125);
            ui.click(110,309);
            assert(t.speed==100&&t.jump==100&&t.gravity==100&&t.bounce==100&&t.climb==100);
            assert(!t.sides&&!t.autonomous&&!t.avoidFullscreen&&t.excluded==L"Z.exe");
            ui.key(VK_BACK);break;
        case 6:ui.click(110,229);break;
        case 7:
            ui.page(373);
            ui.click(198,90); // A.exe and a.EXE share one switch.
            assert(t.excluded==L"A.exe;Z.exe");
            ui.click(183,344);ui.page(373);
            ui.click(198,121);
            assert(t.excluded==L"A.exe");
            ui.key(VK_PRIOR);ui.key(VK_NEXT);
            ui.click(198,90);
            assert(t.excluded==L"A.exe;I.exe");
            ui.click(42,344);ui.click(198,90);
            assert(t.excluded==L"I.exe");
            ui.key(VK_BACK);break;
        case 8:ui.click(110,260);break;
        case 9:
            ui.page(389);
            ui.click(198,97);
            assert(ignored.count(1));
            SendMessageW(ui.window,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA),0);
            ui.click(198,185); // I.exe is already excluded for the whole app.
            assert(ignored.size()==1);
            ui.click(198,229); // Only the second A.exe window, on page two.
            assert(ignored.count(10));
            ui.key(VK_PRIOR);ui.click(198,97);
            assert(ignored.size()==1&&ignored.count(10)&&t.excluded==L"I.exe");
            ui.key(VK_BACK);break;
        case 10:
            ui.click(198,301);
            assert(debug);
            ui.key(VK_BACK);break;
        case 11:ui.page(325);ui.click(112,260);break;
        case 12:
            ui.click(198,301);
            assert(!debug);
            ui.click(112,332);break;
        default:assert(false);
        }
        return 1;
    };
    const int choice=showMenu(owner,{10,10},cfg,Focus{},Stopwatch{},little,true,false,25,true,pump,{},desktop);
    assert(choice==ResetTerrainPosition);
}
}

int main() {
    persistence();
    SetEnvironmentVariableW(L"PRUNE_OFFSCREEN",L"1");
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    ULONG_PTR token=0;
    Gdiplus::GdiplusStartupInput startup;
    assert(Gdiplus::GdiplusStartup(&token,&startup,nullptr)==Gdiplus::Ok);
    HWND owner=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(owner);
    interact(owner,false);
    interact(owner,true);
    DestroyWindow(owner);
    Gdiplus::GdiplusShutdown(token);
    std::puts("Terrain settings: isolated UTF-8 persistence, two popups, sliders, paging and exclusions passed");
}
