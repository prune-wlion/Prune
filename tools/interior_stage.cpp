// Only loaded into the recorder. It serves the geometry of its OWN Win32
// panes to the separate Prune process, never opens another application.
#include "../tests/interior_fixture.h"
namespace {
extern "C" __declspec(dllexport) LRESULT provide(HWND window,WPARAM wp,LPARAM lp){
    static Fixture stage{};
    if(!fixture){
        fixture=&stage;
        auto mod=LoadLibraryExW(L"UIAutomationCore.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!mod)return 0;
        host=(decltype(host))(void*)GetProcAddress(mod,"UiaHostProviderFromHwnd");
        send=(decltype(send))(void*)GetProcAddress(mod,"UiaReturnRawElementProvider");
    }
    DWORD pid=0;
    if(!GetWindowThreadProcessId(window,&pid)||pid!=GetCurrentProcessId()||
       !host||!send||LONG(lp)!=UiaRootObjectId||GetDlgCtrlID(window)<=0)return 0;
    return fixtureProc(window,WM_GETOBJECT,wp,lp);
}
extern "C" __declspec(dllexport) int requested(int i){
    if(!fixture)return 0;
    return i?fixture->types:fixture->names+fixture->values+fixture->patterns;
}
}
