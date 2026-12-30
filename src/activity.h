#pragma once
#include "config.h"
#include <windows.h>

namespace prune {
// Only an activity category crosses this boundary. No hooks, hotkeys,
// translation to characters, device IDs, pointer positions or key values.
enum class Activity { None, Key, Click, Wheel };
class ActivitySource {
    unsigned mask_=0;
    static bool route(HWND target,USHORT usage) {
        RAWINPUTDEVICE device{1,usage,target?DWORD(RIDEV_INPUTSINK):DWORD(RIDEV_REMOVE),target};
        return RegisterRawInputDevices(&device,1,sizeof device)!=FALSE;
    }
public:
    unsigned mask() const {return mask_;}
    void listen(HWND target,const BeatOptions& b) {
        const unsigned wanted=b.enabled&&target ? unsigned(b.keyboard)+2*unsigned(b.mouse) : 0;
        for(unsigned flag:{1u,2u}) {
            if((mask_^wanted)&flag) {
                if(route((wanted&flag)?target:nullptr,flag==1?6:2)) mask_^=flag;
            }
        }
    }
    void stop(){listen(nullptr,{});}
    ~ActivitySource(){stop();}
    static Activity classify(const RAWINPUT& r) {
        if(r.header.dwType==RIM_TYPEKEYBOARD)
            return r.data.keyboard.Flags&RI_KEY_BREAK?Activity::None:Activity::Key;
        if(r.header.dwType!=RIM_TYPEMOUSE)return Activity::None;
        const auto flags=r.data.mouse.usButtonFlags;
        if(flags&(RI_MOUSE_BUTTON_1_DOWN|RI_MOUSE_BUTTON_2_DOWN|RI_MOUSE_BUTTON_3_DOWN|
                  RI_MOUSE_BUTTON_4_DOWN|RI_MOUSE_BUTTON_5_DOWN))return Activity::Click;
        return flags&(RI_MOUSE_WHEEL|RI_MOUSE_HWHEEL)?Activity::Wheel:Activity::None;
    }
    static Activity read(LPARAM data) {
        RAWINPUT packet{};
        UINT size=sizeof packet;
        const UINT bytes=GetRawInputData(reinterpret_cast<HRAWINPUT>(data),RID_INPUT,&packet,&size,sizeof(RAWINPUTHEADER));
        Activity a=Activity::None;
        if(bytes!=UINT(-1)&&bytes>=sizeof(RAWINPUTHEADER)&&bytes==packet.header.dwSize)
            a=classify(packet);
        SecureZeroMemory(&packet,sizeof packet);
        return a;
    }
};
}
