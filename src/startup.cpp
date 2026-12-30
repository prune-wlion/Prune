#include "startup.h"
#include <windows.h>
#include <shlobj.h>
#include <wrl/client.h>
#include <cwchar>
#include <string>

namespace prune {
namespace {
using Microsoft::WRL::ComPtr;
constexpr wchar_t arguments[]=L"--startup";
constexpr wchar_t description[]=L"Prune 桌面宠物";

struct Apartment {
    HRESULT result=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    ~Apartment() { if(SUCCEEDED(result)) CoUninitialize(); }
};

struct Link {
    ComPtr<IShellLinkW> shell;
    ComPtr<IPersistFile> file;
    bool create() {
        return SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,
                                          IID_PPV_ARGS(shell.GetAddressOf())))&&
               SUCCEEDED(shell.As(&file));
    }
};

enum class State {Missing,Active,Moved,Unavailable};
struct Startup {
    Apartment apartment;
    std::wstring exe,folder,path;

    State inspect(bool verify,bool create) {
        if(FAILED(apartment.result)&&apartment.result!=RPC_E_CHANGED_MODE) return State::Unavailable;
        wchar_t module[MAX_PATH];
        DWORD n=GetModuleFileNameW(nullptr,module,MAX_PATH);
        if(!n||n>=MAX_PATH) return State::Unavailable;
        exe.assign(module,n);
        PWSTR root=nullptr;
        if(FAILED(SHGetKnownFolderPath(verify?FOLDERID_LocalAppData:FOLDERID_Startup,
                                      create?KF_FLAG_CREATE:KF_FLAG_DEFAULT,nullptr,&root))) return State::Unavailable;
        folder=root;
        CoTaskMemFree(root);
        if(verify) {
            folder+=L"\\Prune\\verify-startup";
            if(create) {
                int result=SHCreateDirectoryExW(nullptr,folder.c_str(),nullptr);
                if(result!=ERROR_SUCCESS&&result!=ERROR_ALREADY_EXISTS) return State::Unavailable;
            }
        }
        path=folder+L"\\Prune.lnk";
        DWORD mode=GetFileAttributesW(path.c_str());
        if(mode==INVALID_FILE_ATTRIBUTES) {
            DWORD err=GetLastError();
            return err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND?State::Missing:State::Unavailable;
        }
        if(mode&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) return State::Unavailable;
        Link link;
        wchar_t target[MAX_PATH]{},args[64]{},label[128]{};
        if(!link.create()||FAILED(link.file->Load(path.c_str(),STGM_READ))||
           link.shell->GetPath(target,MAX_PATH,nullptr,SLGP_RAWPATH)!=S_OK||
           FAILED(link.shell->GetArguments(args,64))||std::wcscmp(args,arguments)!=0)
            return State::Unavailable;
        if(CompareStringOrdinal(target,-1,exe.c_str(),-1,TRUE)==CSTR_EQUAL) return State::Active;
        // A portable copy may have moved. Only migrate an explicitly marked Prune link.
        auto name=std::wcsrchr(target,L'\\');
        return name&&_wcsicmp(name+1,L"Prune.exe")==0&&
               SUCCEEDED(link.shell->GetDescription(label,128))&&std::wcscmp(label,description)==0
               ?State::Moved:State::Unavailable;
    }
    bool install(bool replace) const {
        Link link;
        if(!link.create()||FAILED(link.shell->SetPath(exe.c_str()))||
           FAILED(link.shell->SetArguments(arguments))||
           FAILED(link.shell->SetWorkingDirectory(exe.substr(0,exe.rfind(L'\\')).c_str()))||
           FAILED(link.shell->SetDescription(description))) return false;
        wchar_t tmp[MAX_PATH];
        if(!GetTempFileNameW(folder.c_str(),L"prn",0,tmp)) return false;
        if(SUCCEEDED(link.file->Save(tmp,FALSE))&&
           MoveFileExW(tmp,path.c_str(),replace?MOVEFILE_REPLACE_EXISTING:0)) return true;
        DeleteFileW(tmp);
        return false;
    }
};
}

void enableFirstRunStartup(bool verify) {
    // Only a manual menu action can move an existing shortcut to another copy.
    Startup entry;
    if(entry.inspect(verify,true)==State::Missing) entry.install(false);
}
bool startupEnabled(bool verify) {
    return Startup{}.inspect(verify,false)==State::Active;
}
bool setStartup(bool enabled,bool verify) {
    Startup entry;
    const State state=entry.inspect(verify,enabled);
    if(state==State::Unavailable) return false;
    if(enabled) return state==State::Active||entry.install(state==State::Moved);
    return state==State::Missing||DeleteFileW(entry.path.c_str())!=FALSE;
}
} // namespace prune
