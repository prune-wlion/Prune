// Native, cloaked layered window and real D3D room. Messages are sent only
// to this test's own HWND. Screen coordinates follow the simulated work area.
#include "side_nest.h"
#include "room.h"
#include "renderer.h"
#include "nest_cube.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace prune;
using namespace prune::world;

namespace {
void pin(){
    for(int h:{320,432,600}){
        VinePull v;
        for(int i=0;i<301;++i){
            float dt=i%11?.009f:.04f;
            v.tick(dt,i%60<31?3.f:44.f,i%100<55?7.f:h-10.f,float(h),false);
            assert(v.y==h*.5f&&v.x==20.f&&v.tilt()<=VinePull::limit+.00001f);
            auto face=v.plane(v.turn());
            assert(std::abs(sculpt::length(face.normal)-1)<.00001f);
            assert(std::abs(sculpt::dot(face.right,face.down))<.00001f);
            if(v.ready()){
                assert(v.hit(v.x,v.y)&&!v.hit(v.x,v.y+17));
                for(int j=0;j<16;++j){
                    float a=sculpt::tau*j/16;
                    auto axis=face.right*std::cos(a)+face.down*std::sin(a);
                    assert(v.hit(v.x+15*axis.x,v.y+15*axis.y));
                    assert(!v.hit(v.x+16.5f*axis.x,v.y+16.5f*axis.y));
                }
            }
            assert(vine::stem(h*.5f,float(h),v.age).x==VinePull::pin);
        }
        v.unfold(.01f,19,true);assert(!v.opening&&!v.shed);
        v.unfold(.01f,20,true);
        for(int i=0;i<63;++i)v.unfold(.012f,44+i*.2f,true);
        assert(v.opening==1&&v.shed&&v.mount==VinePull::hangTime);
        v.unfold(.01f,0,false);assert(!v.shed&&v.growth<.1f);
        v.unfold(.38f,0,false);assert(v.growth==1);
    }
    puts("PASS locked tilt and projected hits, one shed per stroke, recovery at 320, 432 and 600 DIP");
}
void bounds(){
    State s;s.prefs.width=600;
    for(auto area:{Monitor{0,0,2560,1528,96},Monitor{-1366,-210,0,466,144},
                   Monitor{500,-40,3100,215,192}}){
        for(int anchor:{0,50,100}){
            s.prefs.doorY=anchor;
            Bounds b;b.fit(area.left,area.top,area.right,area.bottom,area.dpi,s);
            const float fit=std::min({float(area.right-area.left-8)/W,float(area.bottom-area.top-8)/H,
                                      float(s.prefs.width)*area.dpi/(96*W)});
            assert(std::abs(b.scale-fit)<1e-5f);
            assert(b.x>=area.left+8&&b.x+b.w==area.right&&b.h<=area.bottom-area.top-8);
            assert(b.y==area.top+(area.bottom-area.top-b.h)*anchor/100);
            auto start=b.toScreen({0,0}),end=b.toScreen({W,H});
            assert(start.x==b.x&&start.y==b.y);
            assert(std::abs(end.x-area.right)<=.51f&&std::abs(end.y-b.y-b.h)<=.51f);
        }
    }
    puts("PASS unobstructed 432 x 432 layout, width/height clamps and negative monitor coordinates");
}

void drawer(){
    Monitor area{0,0,2560,1528,144};
    constexpr float dt=1.f/60;
    State s;layout(s,0);
    Renderer source;source.init();
    Nest n;Room room;
    assert(n.init(s,nullptr,true));n.fit(area);
    // A private, unnamed mapping exercises the row stride used for the
    // visible crop without contacting any running instance.
    n.output=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,24+2560*1536*4,nullptr);
    assert(n.output);
    n.mapping=static_cast<LONG*>(MapViewOfFile(n.output,FILE_MAP_WRITE,0,0,0));assert(n.mapping);
    int moved=0,roomFrames=0;
    n.moved=[&]{++moved;};
    sculpt::Mesh shell,models,front;
    room.shell(shell,s);cube::foundation(shell,s);
    room.model(models,s,false);cube::rug(models,s);
    room.model(front,s,true);
    n.paint=[&](Gdiplus::Graphics& g,int){
        assert(n.surface.width==n.rect.w&&n.surface.height==n.rect.h);
        auto& img=source.nest(shell,models,front,n.rect.w,s.yaw,NestCamera(s).k,nullptr,nullptr,1,s.pitch);
        ::memcpy(n.surface.pixels,img.pixels,n.rect.w*n.rect.h*4);++roomFrames;
        // Keep one room-space marker inside the leftmost sliver. A second
        // marker exercises the far edge of the DIB even while it is cropped.
        gfx::box(g,0,91,7,29,0,0xff35a672);
        gfx::box(g,W-35,199,20,29,0,0xff607eb0);
    };
    n.input=[&](Pointer what,float,float){if(what==Dismiss)n.set(0);};
    auto frame=[&]{
        s.time+=dt;n.fit(area);n.update(dt,false,false);
        RECT r{};assert(GetWindowRect(n.hwnd,&r));
        assert(r.left==n.left&&r.top==n.origin);
        if(n.bodyDrag){
            assert(n.axis==3&&n.visibleWidth==n.rect.w&&n.view==2);
            assert(n.left==n.dragLeft&&n.origin==n.dragTop);
        }else {
            if(r.right!=area.right||n.origin!=n.rect.y)
                fprintf(stderr,"gap=%ld origin=%d want=%d dock=%d width=%.3f at %.3f held=%d\n",
                    r.right-area.right,n.origin,n.rect.y,s.prefs.docking,n.drawer.width,s.time,n.drawer.held);
            assert(r.right==area.right&&n.origin==n.rect.y);
        }
        assert(r.top>=area.top&&r.bottom<=area.bottom&&r.left>=area.left);
        int expected=n.cropWidth();
        assert((n.view==0||n.view==2)&&(n.drawer.level==0||n.drawer.level==2));
        assert(n.visibleWidth==expected&&r.right-r.left==expected);
        assert(n.surface.height==n.rect.h&&r.bottom-r.top==n.rect.h);
        assert(n.scale==n.rect.scale&&n.surface.width==n.rect.w);
        const auto* pixels=reinterpret_cast<const unsigned*>(n.surface.pixels);
        auto marker=[&](float x,float y){
            return pixels[int(y*n.scale)*n.surface.width+int(x*n.scale)];
        };
        assert(marker(3,104)==0xff35a672&&marker(W-24,212)==0xff607eb0);
        assert(n.mapping[1]==n.visibleWidth&&n.mapping[2]==n.rect.h&&n.mapping[4]==n.origin);
        auto published=reinterpret_cast<const unsigned*>(n.mapping+6);
        assert(int(3*n.scale)<expected);
        assert(published[int(104*n.scale)*expected+int(3*n.scale)]==marker(3,104));
        const int row=n.rect.h/3;
        assert(published[row*expected+expected-1]==pixels[row*n.rect.w+expected-1]);
    };
    auto settle=[&](int v){
        for(int j=0;j<150;++j){
            frame();
            if(!n.drawer.moving(s)&&!n.turning()&&!n.pull.visible())break;
        }
        assert(!n.drawer.moving(s)&&!n.turning()&&n.drawer.level==v&&n.view==v);
        if(v==2){
            assert(n.surface.width==n.rect.w&&n.surface.height==n.rect.h&&roomFrames);
            auto hinge=n.port();
            assert(std::abs(hinge.x-n.left-8*n.scale)<.01f);
            assert(std::abs(hinge.y-n.origin-412*n.scale)<.01f);
            auto pixels=reinterpret_cast<const unsigned*>(n.surface.pixels);
            // The central glazing admits light. Count the rendered room
            // across the whole footprint rather than sampling its window.
            const int areaPixels=n.surface.width*n.surface.height;
            int covered=0;
            for(int j=0;j<areaPixels;++j)covered+=(pixels[j]>>24)>0;
            assert(covered>areaPixels*.82&&covered<areaPixels);
        }else{
            assert(v==0&&n.drawer.goal(s.prefs)==gripWidth);
            assert(n.visibleWidth==int(std::lround(gripWidth*n.rect.w/s.prefs.width)));
            auto hinge=n.port();
            assert(std::abs(hinge.x-n.left-4*n.scale)<=.51f);
            assert(std::abs(hinge.y-n.origin-410*n.scale)<.01f);
        }
    };
    int x=0,y=0;
    auto press=[&]{
        int px=int(std::lround(4*n.scale)),py=int(std::lround(216*n.scale));
        if(!n.drawer.level){
            n.sample={area.right-int(std::lround(20*n.dragUnit)),n.origin+py};
            for(int j=0;j<17;++j)frame();
            px=n.visibleWidth-int(std::lround(n.pull.x*n.dragUnit));
            assert(n.pull.progress==1&&n.ringHit(px,py));
            n.sample={-100000,-100000};
        }
        assert(px<n.visibleWidth&&py<n.surface.height);
        x=n.left+px;y=n.origin+py;
        SendMessageW(n.hwnd,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(px,py));
        assert(n.drawer.held&&n.pressed);
    };
    auto move=[&](int dx,int dy){
        SendMessageW(n.hwnd,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x+dx-n.left,y+dy-n.origin));
        frame();
    };
    auto release=[&](int dx,int dy){
        SendMessageW(n.hwnd,WM_LBUTTONUP,0,MAKELPARAM(x+dx-n.left,y+dy-n.origin));
        assert(!n.drawer.held&&!n.pressed);
    };
    settle(0);
    SendMessageW(n.hwnd,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(3,245));
    assert(!n.pressed&&!n.drawer.held);
    press();release(0,0);settle(0);
    // Lock to the vertical axis even if the pointer drifts horizontally.
    press();move(-1,-21);move(-165,-2500);release(-165,-2500);settle(0);
    assert(moved==1&&s.prefs.doorY==0&&n.origin==area.top);
    press();move(2,2510);release(2,2510);settle(0);
    assert(moved==2&&s.prefs.doorY==100&&n.origin+n.surface.height==area.bottom);
    const int half=-(area.bottom-area.top-n.rect.h)/2;
    press();move(0,half);release(0,half);settle(0);
    assert(moved==3&&s.prefs.doorY==50);
    puts("PASS vertical drag locks the axis, clamps both endpoints, persists on release and stays closed");
    press();move(-27,0);release(-27,0);settle(0); // 18 DIP
    press();move(-30,0);release(-30,0);settle(2); // 20 DIP
    assert(moved==3&&s.prefs.doorY==50);
    press();move(27,0);release(27,0);settle(2);
    press();move(30,0);release(30,0);settle(0);
    const auto original=n.surface.image;
    int top=n.origin;
    press();move(-315,0);move(-525,-177);
    assert(n.view==2&&n.visibleWidth<n.rect.w&&n.origin==top);
    assert(n.scale==n.rect.scale&&std::abs(n.drawer.width-(gripWidth+350))<.01f);
    release(-525,-177);settle(2);
    assert(n.surface.image==original&&n.origin==top&&s.prefs.doorY==50);
    puts("PASS 20 DIP horizontal grip opens or retracts fully; partial reveal clips without rescaling the room");
    n.update(.05,true,true);assert(!IsWindowVisible(n.hwnd));
    settle(2);assert(IsWindowVisible(n.hwnd));
    SendMessageW(n.hwnd,WM_KEYDOWN,VK_ESCAPE,0);settle(0);
    press();move(-85,0);release(-85,0);settle(2);
    s.time+=120;frame();
    assert(n.view==2&&n.drawer.level==2);
    // Exercise both controls on a captured corner, in the actual HWND.
    // Positive screen Y is downward, therefore it increases elevation.
    constexpr int grip=18;
    SendMessageW(n.hwnd,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(grip,grip));
    assert(n.pressed&&n.rotating&&!n.drawer.held);
    auto orbit=[&](int dx,int dy,float yaw,float pitch){
        int px=grip+int(std::lround(dx*n.scale)),py=grip+int(std::lround(dy*n.scale));
        SendMessageW(n.hwnd,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(px,py));
        assert(std::abs(s.yaw/radian-yaw)<.01f&&std::abs(s.pitch/radian-pitch)<.01f);
        auto hinge=NestCamera(s).project(8,412,36);
        auto contact=n.port();
        assert(std::abs(n.left+hinge.x*n.scale-contact.x)<.01f);
        assert(std::abs(n.origin+hinge.y*n.scale-contact.y)<.01f);
    };
    orbit(100,0,30,0);
    orbit(100,100,30,32);
    orbit(0,100,0,32);
    orbit(350,300,105,90);
    orbit(-350,-60,-105,0);
    orbit(700,110,-150,35.2f);
    orbit(-700,0,150,0);
    orbit(2600,120,60,38.4f);
    orbit(0,300,0,90);
    SendMessageW(n.hwnd,WM_LBUTTONUP,0,MAKELPARAM(grip,grip+int(300*n.scale)));
    assert(!n.pressed&&!n.rotating);
    SendMessageW(n.hwnd,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(grip,grip));
    settle(2);assert(s.pitch==0&&s.yaw==0);
    press();release(0,0);settle(0);
    puts("PASS continuous yaw past two revolutions, independent pitch, drag-only opening, fullscreen hide/restore and Escape");

    // A high DPI secondary work area may constrain the room by either
    // dimension. Drawer widths are fractions of the fitted room in each case.
    for(auto secondary:{Monitor{-1650,-318,-210,502,144},Monitor{-2440,-990,-40,-620,192}}){
        area=secondary;s.prefs.width=600;s.prefs.doorY=69;
        settle(0);
        top=n.origin;
        auto image=n.surface.image;
        assert(n.left<0&&n.origin<0);
        for(int view:{2,0}){
            n.set(view);settle(view);
            assert(n.origin==top&&n.surface.image==image);
        }
        press();
        // Exercise only the sliding crop here. Full reveal transfers the
        // capture to the floating room, which is checked independently below.
        for(int dx:{-65,-115,-n.rect.w/2,-n.rect.w*4/5,-n.rect.w/3,-90}){
            SendMessageW(n.hwnd,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x+dx-n.left,y-n.origin+16));
            frame();
            assert(n.origin==top&&n.surface.image==image&&s.prefs.doorY==69);
        }
        release(-90,16);settle(2);n.set(0);settle(0);
    }
    puts("PASS signed secondary work areas, constant Y and height, fitted scale, retained DIB through full and closed positions");

    // endMove chooses the monitor under the room centre. Use the actual
    // monitor of this test HWND for the release so the centre is unambiguous.
    MONITORINFO info{sizeof(info),{},{},0};
    assert(GetMonitorInfoW(MonitorFromWindow(n.hwnd,MONITOR_DEFAULTTONEAREST),&info));
    auto rc=info.rcWork;
    area={rc.left,rc.top,rc.right,rc.bottom,96};
    s.prefs.width=320;s.prefs.doorY=50;settle(0);
    const int initial=n.left;
    const int centre=area.left+(area.right-area.left-n.rect.w)/2;
    const int overshoot=centre-initial;
    auto dib=n.surface.image;
    press();move(-n.rect.w/2,0);
    assert(n.drawer.held&&!n.bodyDrag&&n.visibleWidth<n.rect.w);
    move(overshoot,0);
    assert(n.bodyDrag&&!n.drawer.held&&n.pressed&&GetCapture()==n.hwnd);
    assert(n.left==centre&&n.visibleWidth==n.rect.w&&n.surface.image==dib);
    int low=n.origin,dy=std::min(12,area.bottom-n.rect.h-n.origin);
    move(overshoot,dy);
    assert(n.left==centre&&n.origin==low+dy&&n.surface.image==dib);
    release(overshoot,dy);
    assert(n.floating()&&!n.bodyDrag&&n.drawer.level==2);
    puts("PASS continuous grip-to-room drag, full DIB follows the pointer, release detaches");
}
}

int main(){
    SetEnvironmentVariableW(L"PRUNE_OFFSCREEN",L"1");
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Gdiplus::GdiplusStartupInput in;ULONG_PTR token=0;
    assert(Gdiplus::GdiplusStartup(&token,&in,nullptr)==Gdiplus::Ok);
    pin();bounds();drawer();
    Gdiplus::GdiplusShutdown(token);
}

