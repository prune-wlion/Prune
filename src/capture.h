#pragma once
#include <windows.h>
#include <dwmapi.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwchar>

namespace prune {
// Optional background verification. Keep native layered-window submission,
// while omitting test windows from the final desktop composition.
inline bool backgroundTest(bool verify) {
    wchar_t v[2]{};
    return verify && GetEnvironmentVariableW(L"PRUNE_OFFSCREEN",v,2)==1 && v[0]==L'1';
}
inline void omitFromDesktop(HWND w) {
    BOOL on=TRUE;
    DwmSetWindowAttribute(w,DWMWA_CLOAK,&on,sizeof(on));
}
// Optional --verify output. The single UI thread publishes only its own
// top-down, tightly packed, premultiplied BGRA foreground, never the desktop.
class FrameCapture {
    static constexpr int maxWidth=2048,maxHeight=512;
    struct Snapshot {
        volatile LONG generation;
        LONG width,height;
        uint32_t pixels[maxWidth*maxHeight];
    };
    static_assert(sizeof(Snapshot)==12+2048*512*4);
    HANDLE mapping_=nullptr;
    Snapshot* frame_=nullptr;
    unsigned used_=0;

public:
    static HANDLE create(const wchar_t* channel,DWORD bytes=sizeof(Snapshot)) noexcept {
        // Grant only this user's SID read access to the named section. The
        // creator retains its initial write handle. No handles are inherited.
        HANDLE token=nullptr;
        if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token)) return nullptr;
        alignas(TOKEN_USER) BYTE user[sizeof(TOKEN_USER)+SECURITY_MAX_SID_SIZE];
        DWORD size=0;
        BOOL ok=GetTokenInformation(token,TokenUser,user,sizeof user,&size);
        CloseHandle(token);
        if(!ok) return nullptr;
        alignas(DWORD) BYTE aclSpace[sizeof(ACL)+sizeof(ACCESS_ALLOWED_ACE)+SECURITY_MAX_SID_SIZE];
        auto acl=reinterpret_cast<ACL*>(aclSpace);
        SECURITY_DESCRIPTOR sd{};
        if(!InitializeAcl(acl,sizeof aclSpace,ACL_REVISION) ||
           !AddAccessAllowedAce(acl,ACL_REVISION,FILE_MAP_READ,reinterpret_cast<TOKEN_USER*>(user)->User.Sid) ||
           !InitializeSecurityDescriptor(&sd,SECURITY_DESCRIPTOR_REVISION) ||
           !SetSecurityDescriptorDacl(&sd,TRUE,acl,FALSE)) return nullptr;
        SECURITY_ATTRIBUTES sa{sizeof sa,&sd,FALSE};
        wchar_t name[64];
        std::swprintf(name,64,L"Local\\Prune.%ls.Frame.%lu",channel,GetCurrentProcessId());
        HANDLE section=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,
                                          bytes,name);
        // Never publish into a section that another process created.
        if(section && GetLastError()==ERROR_ALREADY_EXISTS) {
            CloseHandle(section);
            return nullptr;
        }
        return section;
    }

public:
    FrameCapture()=default;
    FrameCapture(const FrameCapture&)=delete;
    FrameCapture& operator=(const FrameCapture&)=delete;
    ~FrameCapture() {
        hide();
        if(frame_) UnmapViewOfFile(frame_);
        if(mapping_) CloseHandle(mapping_);
    }

    bool open(const wchar_t* channel=L"Focus") noexcept {
        if(frame_) return true;
        mapping_=create(channel);
        if(!mapping_) return false;
        // A newly created page-file backed mapping starts zero-filled.
        frame_=static_cast<Snapshot*>(MapViewOfFile(mapping_,FILE_MAP_WRITE,0,0,sizeof(Snapshot)));
        if(frame_) return true;
        CloseHandle(mapping_);
        mapping_=nullptr;
        return false;
    }

    void hide() noexcept {
        if(!used_) return;
        InterlockedIncrement(&frame_->generation);
        frame_->width=frame_->height=0;
        std::memset(frame_->pixels,0,used_);
        used_=0;
        InterlockedIncrement(&frame_->generation);
    }

    void write(const uint32_t* pixels,int w,int height,float alpha) noexcept {
        if(!frame_) return;
        if(!pixels || w<=0 || w>maxWidth || height<=0 || height>maxWidth || w*height>maxWidth*maxHeight ||
           !std::isfinite(alpha)) {
            hide();
            return;
        }
        // Match BLENDFUNCTION::SourceConstantAlpha, including byte rounding.
        const unsigned opacity=alpha>=1?255:alpha<=0?0:unsigned(std::lround(255*alpha));
        const unsigned bytes=unsigned(w*height)*4;
        // Full fences bracket the write. Readers must see the same even
        // generation before and after copying both dimensions and pixels.
        InterlockedIncrement(&frame_->generation);
        frame_->width=w;
        frame_->height=height;
        if(opacity==255) {
            std::memcpy(frame_->pixels,pixels,bytes);
        } else {
            auto dst=reinterpret_cast<BYTE*>(frame_->pixels);
            auto src=reinterpret_cast<const BYTE*>(pixels);
            for(unsigned i=0;i<bytes;++i) dst[i]=BYTE((src[i]*opacity+127)/255);
        }
        if(bytes<used_) std::memset(reinterpret_cast<BYTE*>(frame_->pixels)+bytes,0,used_-bytes);
        used_=bytes;
        InterlockedIncrement(&frame_->generation);
    }
};
} // namespace prune
