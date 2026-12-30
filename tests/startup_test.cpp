#include "../src/startup.h"
#include <windows.h>
#include <shlobj.h>
#include <wrl/client.h>
#include <cassert>
#include <cstdio>
#include <string>

namespace {
void checkLink(const std::wstring& path,bool changeArgs) {
    Microsoft::WRL::ComPtr<IShellLinkW> link;
    Microsoft::WRL::ComPtr<IPersistFile> file;
    assert(SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(link.GetAddressOf()))));
    assert(SUCCEEDED(link.As(&file)));
    assert(SUCCEEDED(file->Load(path.c_str(),STGM_READ)));
    wchar_t exe[MAX_PATH]{},target[MAX_PATH]{},dir[MAX_PATH]{},args[64]{};
    assert(GetModuleFileNameW(nullptr,exe,MAX_PATH));
    assert(link->GetPath(target,MAX_PATH,nullptr,SLGP_RAWPATH)==S_OK);
    assert(link->GetWorkingDirectory(dir,MAX_PATH)==S_OK);
    assert(link->GetArguments(args,64)==S_OK);
    assert(std::wstring(exe)==target);
    assert(std::wstring(exe).substr(0,std::wstring(exe).rfind(L'\\'))==dir);
    assert(std::wstring(args)==(changeArgs?L"--startup":L"--foreign"));
    if(changeArgs) {
        assert(SUCCEEDED(link->SetArguments(L"--foreign")));
        assert(SUCCEEDED(file->Save(path.c_str(),TRUE)));
    }
}
}

int main() {
    PWSTR root=nullptr;
    assert(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&root)));
    const auto path=std::wstring(root)+L"\\Prune\\verify-startup\\Prune.lnk";
    CoTaskMemFree(root);
    assert(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES);
    assert(!prune::startupEnabled(true));
    prune::enableFirstRunStartup(true);
    assert(GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES);
    assert(prune::startupEnabled(true));
    assert(prune::setStartup(true,true));
    assert(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)==S_OK);
    assert(prune::startupEnabled(true));
    assert(prune::setStartup(false,true));
    assert(prune::setStartup(false,true));
    assert(!prune::startupEnabled(true));
    assert(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)==S_FALSE);
    CoUninitialize();
    CoUninitialize();

    // Even a valid shortcut pointing at our own binary may belong to another task.
    assert(CoInitializeEx(nullptr,COINIT_MULTITHREADED)==S_OK);
    assert(prune::setStartup(true,true));
    checkLink(path,true);
    prune::enableFirstRunStartup(true);
    assert(!prune::startupEnabled(true));
    assert(!prune::setStartup(true,true));
    assert(!prune::setStartup(false,true));
    checkLink(path,false);
    assert(DeleteFileW(path.c_str()));
    CoUninitialize();
    std::puts("Startup: isolated toggle, COM lifetime and filename conflict passed");
}
