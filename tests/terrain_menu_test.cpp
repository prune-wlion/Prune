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
    assert(!old.missingFile());
    assert(old.saved&&old.x==-880&&old.y==73&&old.zyDip==52&&old.beat.speed==165);
    assert(old.terrain.enabled&&old.terrain.autonomous&&old.terrain.avoidFullscreen&&old.terrain.autoInterior);
    assert(old.terrain.contrastEdges); // Legacy INI without a contrast preference.
    assert(old.terrain.sides&&old.terrain.underside&&old.terrain.screen&&old.terrain.excluded.empty());
    auto& t=old.terrain;
    t.enabled=t.autonomous=t.sides=t.underside=t.screen=t.avoidFullscreen=t.autoInterior=t.contrastEdges=false;
    t.speed=75;t.jump=150;t.gravity=50;t.bounce=110;t.climb=135;
    terrain::AppList list;
    for(int i=0;i<55;++i)list.emplace(L"测试 程序 "+std::to_wstring(i)+L".exe",true);
    t.excluded=terrain::excludedApps(list);
    assert(old.save());
    Config saved;
    saved.loadFile(file,false);
    const auto& s=saved.terrain;
    assert(!s.enabled&&!s.autonomous&&!s.sides&&!s.underside&&!s.screen&&!s.avoidFullscreen&&!s.autoInterior);
    assert(!s.contrastEdges);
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
    assert(!malformed.missingFile());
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
    Config first;
    assert(!first.missingFile());
    first.loadFile(file,false);
    assert(first.missingFile());
    assert(first.save()&&!first.missingFile());
    Config returning;
    returning.loadFile(file,false);
    assert(!returning.missingFile());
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
    // Capture only the test popup's premultiplied DIB.
    void capture(const wchar_t* file)const{
        auto r=bounds();
        BITMAPINFO bi{};auto& h=bi.bmiHeader;
        h.biSize=sizeof(h);h.biWidth=r.right;h.biHeight=-r.bottom;h.biPlanes=1;h.biBitCount=32;
        void* pixels=nullptr;
        auto dc=CreateCompatibleDC(nullptr);
        auto image=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
        assert(image&&dc);
        auto old=SelectObject(dc,image);
        SendMessageW(window,WM_PRINTCLIENT,WPARAM(dc),PRF_CLIENT);GdiFlush();
        {
            Gdiplus::Bitmap bitmap(r.right,r.bottom,4*r.right,PixelFormat32bppPARGB,(BYTE*)pixels);
            CLSID png{};
            assert(SUCCEEDED(CLSIDFromString(L"{557cf406-1a04-11d3-9a73-0000f81ef32e}",&png)));
            assert(bitmap.Save(file,&png,nullptr)==Gdiplus::Ok);
        }
        SelectObject(dc,old);DeleteObject(image);DeleteDC(dc);
    }
};

void interact(HWND owner,bool little) {
    Config cfg;
    cfg.terrain.excluded=L"Z.exe"; // A saved exclusion whose app is closed.
    TerrainMenu desktop;
    for(unsigned i=0;i<10;++i) {
        const std::wstring name=i==9?L"a.EXE":std::wstring(1,wchar_t(L'A'+i))+L".exe";
        int left=-640+int(i)*130;
        desktop.snapshot.windows.push_back({i+1,100+i,{left,24,left+980,600},name});
    }
    terrain::WindowInfo synthetic{101,401,{0,20,450,62},L"A.exe"};
    synthetic.interior=terrain::Interior::Toolbar;
    desktop.snapshot.windows.insert(desktop.snapshot.windows.begin(),synthetic);
    desktop.snapshot.displays.push_back({{-1280,0,0,768},{-1280,0,0,740},{}});
    desktop.snapshot.displays.push_back({{0,0,1366,768},{0,0,1366,740},{}});
    int visits=0,changes=0,settings=0,revocations=0;
    desktop.fetch=[&](){
        auto sample=desktop.snapshot;
        if(++visits==3){
            sample.windows[1].app=little?L"哔哩哔哩.exe":L"Code.exe";
            sample.windows[2].app=L"msedge.exe";
            sample.windows[3].app=L"LongAppWindowRepresentation.exe";
            // Six pages, with only three real windows on the last page.
            for(unsigned i=11;i<=28;++i)
                sample.windows.push_back({i,99+i,{10,10,850,480},L"Shared.exe"});
        }
        return sample;
    };
    bool debug=false;
    std::set<terrain::Window> ignored,allowed;
    desktop.change=[&](const auto& t){++settings;cfg.terrain=t;};
    desktop.showDebug=[&](bool show){debug=show;};
    desktop.excluded=[&](const auto& w){return ignored.count(w.hwnd)>0;};
    desktop.setExcluded=[&](const auto& w,bool on) {
        assert(w.generation==99+w.hwnd);
        if(on)ignored.insert(w.hwnd);else ignored.erase(w.hwnd);
    };
    desktop.interior=[&](const auto& w){return allowed.count(w.hwnd)!=0;};
    desktop.setInterior=[&](const auto& w,bool on){
        assert(w.generation==99+w.hwnd&&!ignored.count(w.hwnd)&&w.hwnd!=9);
        ++changes;
        if(w.hwnd==3)return; // owner rejected a stale generation
        if(on)allowed.insert(w.hwnd);else allowed.erase(w.hwnd);
    };
    desktop.interiorCount=[&](){return allowed.size();};
    int beforeRevoke=-1;
    desktop.clearInterior=[&](){
        assert(!cfg.terrain.autoInterior&&settings==beforeRevoke+1);
        ++revocations;allowed.clear();
    };
    unsigned visible=0,rails=0,cleared=0;
    desktop.railCount=[&](const auto& w){assert(allowed.count(w.hwnd));return w.hwnd==1?rails:0u;};
    desktop.clearRails=[&](const auto& w){
        assert(w.hwnd==1&&w.generation==100&&allowed.count(1)&&rails);
        ++cleared;rails=0;
    };
    desktop.drawRail=[](const auto&){assert(false);};
    desktop.interiorFound=[&](const auto& w){assert(allowed.count(w.hwnd));return w.hwnd==1?visible:0u;};
    terrain::Survey survey=terrain::Survey::Checking;
    desktop.survey=[&](const auto& w){assert(allowed.count(w.hwnd));return survey;};
    desktop.edgeKinds=[&](const auto& w){
        assert(allowed.count(w.hwnd)&&visible);
        return unsigned(terrain::Rail|terrain::Lip|terrain::East);
    };
    // Do not block the popup loop while the panel changes height. Advance
    // one input group after each corresponding page is fully submitted.
    int stage=0;
    bool initial=true;
    int feedback=0,page=2;
    auto pump=[&]() -> DWORD {
        Popup ui;
        EnumThreadWindows(GetCurrentThreadId(),Popup::find,reinterpret_cast<LPARAM>(&ui));
        assert(ui.window&&GetWindow(ui.window,GW_OWNER)==owner);
        if(SendMessageW(ui.window,WM_APP+90,0,0))return 8;
        const auto& t=cfg.terrain;
        if(stage==12&&GetEnvironmentVariableW(L"PRUNE_CAPTURE_MENU",nullptr,0)){
            wchar_t file[96];
            CreateDirectoryW(L"build/menu4",nullptr);
            swprintf(file,96,L"build/menu4/menu-%d-%d-%u.png",int(little),int(survey),rails);
            ui.capture(file);
        }
        switch(stage++){
        case 0:
            ui.page(294);
            if(little){SendMessageW(ui.window,WM_CHAR,L'g',0);++stage;}
            else ui.click(110,229);
            break;
        case 1:
            ui.page(356);ui.click(110,260);break;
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
            ui.click(120,363);
            ui.click(195,135); // No click-through while the list slides in.
            ui.click(198,60); // The automatic switch is protected as well.
            ui.click(198,81);
            assert(!changes&&allowed.empty()&&t.autoInterior&&t.contrastEdges);
            break;
        case 11:
            ui.page(485);
            assert(visits==3&&allowed.empty()&&!changes);
            if(little){
                ui.key(VK_HOME);ui.key(VK_SPACE);
                SendMessageW(ui.window,WM_KEYDOWN,VK_SPACE,1|(1L<<30));
                assert(!t.autoInterior);
            }
            ui.click(142,155);ui.click(194,155); // No authorization via a hidden tool.
            assert(allowed.empty()&&!changes);
            ui.click(195,135);
            ui.click(142,155); // Drawing cannot start during the grant transition.
            assert(allowed.size()==1&&allowed.count(1)&&changes==1);
            assert(SendMessageW(ui.window,WM_APP+90,0,0));
            break;
        case 12:
            if(feedback<6){
                if(survey==terrain::Survey::Covered||survey==terrain::Survey::Waiting)ui.click(142,155);
                const terrain::Survey phases[]={terrain::Survey::Slow,terrain::Survey::Waiting,terrain::Survey::Covered,
                    terrain::Survey::Incomplete,terrain::Survey::Opaque,terrain::Survey::OutsideOnly};
                survey=phases[feedback++];
                SendMessageW(ui.window,WM_TIMER,1,0);
                assert(SendMessageW(ui.window,WM_APP+90,0,0));
                --stage;break;
            }
            if(initial&&!rails){
                rails=2; // Manual ledges are usable even if automatic discovery is empty.
                SendMessageW(ui.window,WM_TIMER,1,0);
                assert(SendMessageW(ui.window,WM_APP+90,0,0));
                --stage;break;
            }
            if(initial) {
                initial=false;
                survey=terrain::Survey::Ready;
                visible=2; // A newly available interior ledge.
                rails=3;
                SendMessageW(ui.window,WM_TIMER,1,0);
                assert(SendMessageW(ui.window,WM_APP+90,0,0));
                SendMessageW(ui.window,WM_KEYDOWN,VK_SPACE,1|(1L<<30));
                assert(changes==1);
                --stage;
                break;
            }
            if(rails){
                ui.click(194,155);ui.click(194,155);
                assert(!rails&&cleared==1&&changes==1&&allowed.count(1));
                --stage;break;
            }
            ui.click(195,241);ui.click(195,241); // Rejected, now disabled.
            assert(allowed.size()==1&&changes==2);
            ui.key(VK_NEXT);break;
        case 13:
            ui.page(485);
            ui.click(195,297);ui.click(195,353); // App- and window-level exclusions.
            assert(changes==2&&visits==3);
            ui.click(195,135);
            assert(allowed.size()==2&&allowed.count(6));
            break;
        case 14:
            ui.page(485);
            if(page==2){
                ui.click(195,185);ui.click(195,241);
                assert(allowed.size()==4&&allowed.count(8)&&changes==5);
                ui.click(195,135);
                assert(allowed.size()==3&&!allowed.count(6));
            }else{
                const int rows=page==6?3:5;
                for(int i=0;i<rows;++i){
                    ui.click(195,130+56*i);
                    assert(allowed.count(5*(page-1)+1+i));
                }
            }
            if(page<6){
                if(page==2)ui.click(184,413);
                else if(page==3)SendMessageW(ui.window,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA),0);
                else ui.key(VK_NEXT);
                ui.click(195,135); // ignore the row while the incoming page slides
                ++page;--stage;break;
            }
            assert(allowed.size()==21&&allowed.count(1)&&allowed.count(28)&&visits==3);
            ui.key(VK_NEXT); // stay on page six
            ui.click(195,241);
            assert(!allowed.count(28)&&allowed.size()==20);
            assert(t.autoInterior==!little);
            beforeRevoke=settings;
            ui.click(175,458);
            assert(allowed.empty()&&changes==25&&!t.autoInterior&&revocations==1);
            ui.key(VK_BACK);break;
        case 15:
            desktop.snapshot.windows.clear();
            allowed.insert(1); // Authorized window is now minimized.
            ui.click(120,363);
            break;
        case 16:
            ui.page(219);
            beforeRevoke=settings;
            ui.click(175,194);
            assert(allowed.empty()&&visits==4&&revocations==2&&!t.autoInterior);
            ui.click(198,60);
            assert(t.autoInterior&&allowed.empty()&&!t.sides&&t.excluded==L"I.exe");
            beforeRevoke=settings;
            ui.click(175,194); // No windows, but automatic following must still be revoked.
            assert(!t.autoInterior&&revocations==3&&allowed.empty());
            ui.click(175,194); // After revocation this button is inert.
            assert(revocations==3);
            ui.key(VK_BACK);
            break;
        case 17:
            ui.key(VK_BACK);break;
        case 18:ui.page(356);ui.click(112,260);break;
        case 19:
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
void follow(HWND owner,bool little){
    Config cfg;
    cfg.terrain.excluded=L"Photos.exe";
    TerrainMenu menu;
    menu.snapshot.displays.push_back({{0,0,1920,1080},{0,0,1920,1040},{}});
    auto& list=menu.snapshot.windows;
    list.push_back({1,111,{0,0,1920,1040},L"Code.exe"});
    list.push_back({2,112,{53,85,1080,708},L"哔哩哔哩.exe"});
    list.push_back({3,113,{846,140,1822,873},L"msedge.exe"});
    list.push_back({4,114,{264,69,889,500},L"Photos.exe"});
    list.push_back({5,115,{345,240,1694,946},L"Notes.exe"});
    bool declined=false;
    int changes=0,manual=0;
    auto automatic=[&](){return cfg.terrain.autoInterior&&!declined;};
    menu.change=[&](const auto& options){++changes;cfg.terrain=options;};
    menu.excluded=[](const auto& w){return w.hwnd==5;};
    menu.interior=[&](const auto& w){return w.hwnd==2||(w.hwnd==1&&automatic());};
    menu.automatic=[&](const auto& w){return w.hwnd==1&&automatic();};
    menu.interiorCount=[&](){return size_t(1+automatic());};
    menu.setInterior=[&](const auto& w,bool on){
        assert(w.hwnd==1&&w.generation==111&&!on&&automatic());
        ++manual;declined=true;
    };
    menu.clearInterior=[](){assert(false);};
    menu.interiorFound=[](const auto& w){return w.hwnd==1?3u:2u;};
    menu.edgeKinds=[](const auto& w){
        return unsigned(w.hwnd==1?terrain::Rail|terrain::East|terrain::Lip:terrain::Rail|terrain::West);
    };
    menu.preview=[](HWND,const terrain::WindowInfo*){return false;};
    menu.drawRail=[](const auto&){assert(false);};
    int stage=0;
    auto pump=[&]() -> DWORD {
        Popup ui;
        EnumThreadWindows(GetCurrentThreadId(),Popup::find,reinterpret_cast<LPARAM>(&ui));
        assert(ui.window);
        if(SendMessageW(ui.window,WM_APP+90,0,0))return 8;
        switch(stage++){
        case 0:SendMessageW(ui.window,WM_CHAR,L'g',0);break;
        case 1:ui.click(100,363);break;
        case 2:
            ui.page(443);
            assert(automatic()&&menu.interiorCount()==2&&cfg.terrain.contrastEdges);
            if(little) {
                ui.click(198,60);
                ui.key(VK_HOME);ui.key(VK_TAB);ui.key(VK_SPACE);
                SendMessageW(ui.window,WM_KEYDOWN,VK_SPACE,1|(1L<<30));
            }
            ui.mouse(WM_MOUSEMOVE,15,102);break;
        case 3:
            ui.page(443);
            assert(automatic()==!little&&menu.interiorCount()==size_t(little?1:2));
            assert(cfg.terrain.contrastEdges==!little);
            if(GetEnvironmentVariableW(L"PRUNE_CAPTURE_AUTO_MENU",nullptr,0)){
                CreateDirectoryW(L"build/menuAuto",nullptr);
                ui.capture(little?L"build/menuAuto/zy-manual.png":L"build/menuAuto/prune-auto.png");
            }
            if(GetEnvironmentVariableW(L"PRUNE_CAPTURE_CONTRAST_MENU",nullptr,0)){
                CreateDirectoryW(L"build/lift5",nullptr);
                ui.capture(little?L"build/lift5/zy-manual.png":L"build/lift5/prune-auto.png");
            }
            ui.click(198,81);
            assert(cfg.terrain.contrastEdges==little&&automatic()==!little&&!manual);
            if(little)ui.click(198,60);
            ui.mouse(WM_MOUSEMOVE,195,135);
            break;
        case 4:
            if(GetEnvironmentVariableW(L"PRUNE_CAPTURE_CONTRAST_MENU",nullptr,0))
                ui.capture(little?L"build/lift5/zy-hover.png":L"build/lift5/prune-hover.png");
            ui.click(195,297);ui.click(195,353);
            assert(!manual&&automatic());
            ui.click(195,135);
            assert(manual==1&&declined&&cfg.terrain.autoInterior&&menu.interiorCount()==1);
            ui.click(198,60);
            assert(!cfg.terrain.autoInterior&&menu.interiorCount()==1);
            break;
        case 5:
            ui.click(198,60);
            assert(cfg.terrain.autoInterior&&!automatic()&&menu.interiorCount()==1);
            assert(changes==(little?6:3)&&manual==1&&cfg.terrain.excluded==L"Photos.exe");
            assert(cfg.terrain.contrastEdges==little);
            ui.key(VK_ESCAPE);break;
        default:assert(false);
        }
        return 4;
    };
    assert(showMenu(owner,{20,20},cfg,Focus{},Stopwatch{},little,true,false,25,true,pump,{},menu)==0);
    assert(stage==6);
}
void mark(HWND owner,bool little,bool expire) {
    Config cfg;
    TerrainMenu menu;
    for(unsigned i=0;i<28;++i)
        menu.snapshot.windows.push_back({i+50,201+i,{10,10,850,480},L"Shared.exe"});
    bool authorized=true,invoked=false;
    menu.interior=[&](const auto& w){return w.hwnd<75||(authorized&&w.hwnd==76);};
    menu.interiorCount=[&](){return size_t(25+authorized);};
    menu.interiorFound=[&](const auto&){return little?0u:1u;};
    menu.survey=[&](const auto&){return little?terrain::Survey::Opaque:terrain::Survey::Ready;};
    menu.edgeKinds=[](const auto&){return unsigned(terrain::Lip);};
    menu.setInterior=[](const auto&,bool){assert(false);};
    menu.clearInterior=[](){assert(false);};
    menu.drawRail=[&](const auto& w){
        Popup ui;
        EnumThreadWindows(GetCurrentThreadId(),Popup::find,reinterpret_cast<LPARAM>(&ui));
        assert(!ui.window&&w.hwnd==76&&w.generation==227&&authorized&&!invoked);
        invoked=true;
    };
    int phase=0;
    auto pump=[&]() -> DWORD {
        Popup ui;
        EnumThreadWindows(GetCurrentThreadId(),Popup::find,reinterpret_cast<LPARAM>(&ui));
        assert(ui.window&&!invoked);
        if(SendMessageW(ui.window,WM_APP+90,0,0))return 8;
        switch(phase++){
        case 0:SendMessageW(ui.window,WM_CHAR,L'g',0);break;
        case 1:ui.click(100,363);break;
        case 2:for(int i=0;i<5;++i)ui.key(VK_NEXT);break;
        case 3:
            ui.page(485);
            ui.click(141,155); // Different, unauthorized row on the same page.
            if(little){ui.key(VK_HOME);ui.key(VK_TAB);ui.key(VK_TAB);ui.key(VK_SPACE);}
            else ui.click(141,211);
            authorized=!expire; // A close during fade-out invalidates the request.
            break;
        default:assert(false);
        }
        return 5;
    };
    assert(showMenu(owner,{20,20},cfg,Focus{},Stopwatch{},little,true,false,25,true,pump,{},menu)==0);
    assert(invoked==!expire);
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
    follow(owner,false);follow(owner,true);
    mark(owner,false,false);
    mark(owner,true,false);
    mark(owner,false,true);
    DestroyWindow(owner);
    Gdiplus::GdiplusShutdown(token);
    std::puts("Terrain settings: persistence, both menus, paging, exclusions and session consent passed");
}
