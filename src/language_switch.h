#pragma once
#include "menu_motion.h"
#include "ui_language.h"

namespace prune::menus {
// A single reversible control. Both language codes stay legible while
// the panel captions cross through zero opacity at the midpoint.
inline void languageSwitch(Gdiplus::Graphics& g,float x,float y,float w,float h,
                           float phase,float hover,float press,
                           DWORD base,DWORD accent,DWORD muted,DWORD on){
    using namespace Gdiplus;
    auto pill=[&](float left,float top,float width,float height,DWORD ink){
        GraphicsPath p;
        p.AddArc(left,top,height,height,90.f,180.f);
        p.AddArc(left+width-height,top,height,height,270.f,180.f);
        p.CloseFigure();
        SolidBrush brush(ink);g.FillPath(&brush,&p);
    };
    const float t=ease(phase),stretch=4*t*(1-t),gap=(w-4)*.5f;
    const float cy=y+h*.5f;
    h+=1.25f*hover-2*press;
    pill(x,cy-h*.5f,w,h,lerp32(base,accent,unsigned(hover*22)));
    const float cx=x+2+gap*(.5f+t),sw=gap+stretch*6-press*2,sh=h-4-stretch;
    pill(cx-sw*.5f,cy-sh*.5f,sw,sh,accent);
    Font font(L"Segoe UI Semibold",11.4f,FontStyleRegular,UnitPixel);
    StringFormat f(StringFormat::GenericTypographic());
    f.SetAlignment(StringAlignmentCenter);f.SetLineAlignment(StringAlignmentCenter);
    for(int i=0;i<2;++i){
        SolidBrush brush(lerp32(muted,on,unsigned(256*(i?t:1-t))));
        g.DrawString(i?L"EN":L"CN",-1,&font,PointF(x+2+gap*(.5f+i),baseline(g,font,cy)),&f,&brush);
    }
}
} // namespace prune::menus
