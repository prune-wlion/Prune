#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

// Shared timing and premultiplied-alpha compositing for the native popups
// and the controls embedded in Side Nest. No timers run on a settled menu.
namespace prune::menus {
inline float unit(float x){return std::clamp(x,0.f,1.f);}
inline float ease(float t){t=unit(t);return t*t*(3-2*t);}
inline float out(float t){t=1-unit(t);return 1-t*t*t;}
inline float mix(float a,float b,float t){return a+(b-a)*t;}
inline float step(float t,bool on,float dt,float in,float back){
    return unit(t+dt*(on?1/in:-1/back));
}
struct Reveal {
    float phase=0;
    bool motion(bool visible)const{return phase!=(visible?1.f:0.f);}
    void advance(bool visible,float dt){
        // Reversal uses the phase already on screen. An idle wake cannot
        // consume an entire entrance in one frame.
        phase=step(phase,visible,std::clamp(dt,0.f,.032f),.212f,.148f);
    }
    float opacity()const{return ease(phase);}
    float spread()const{return out(phase);}
};
struct Track {
    float from=0,to=0,t=1;
    float value()const{return mix(from,to,ease(t));}
    void set(float v,bool snap=false){
        if(snap){from=to=v;t=1;}
        else if(v!=to){from=value();to=v;t=0;}
    }
    bool advance(float dt){
        if(t>=1)return false;
        t=unit(t+dt/.165f);
        return true;
    }
};
// Grid-fitting centres some YaHei horizontal strokes between two rows.
// Align the type baseline to the pixel centre after the DPI transform.
inline float baseline(Gdiplus::Graphics& g,const Gdiplus::Font& font,float y){
    Gdiplus::FontFamily family;
    if(font.GetFamily(&family)!=Gdiplus::Ok)return y;
    int style=font.GetStyle();
    float em=family.GetEmHeight(style);
    Gdiplus::Matrix m;float e[6];
    if(em<=0||g.GetTransform(&m)!=Gdiplus::Ok||m.GetElements(e)!=Gdiplus::Ok||e[3]<=0)return y;
    float base=font.GetSize()*(family.GetCellAscent(style)-.5f*family.GetLineSpacing(style))/em;
    float v=(y+base)*e[3]+e[5];
    return y+(std::floor(v)+.5f-v)/e[3];
}
// GDI+ colour matrices convert every pixel to straight alpha and back. Keep
// all channels premultiplied instead, including during a page crossfade.
struct Layer {
    int w,h;
    std::vector<DWORD> data;
    Gdiplus::Bitmap bitmap;
    Layer(int x,int y):w(x),h(y),data(x*y),
        bitmap(w,h,w*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(data.data())){}
};
using Image=std::unique_ptr<Layer>;
inline Image layer(int w,int h){return std::make_unique<Layer>(w,h);}
constexpr DWORD rb=0x00ff00ff,half=0x00800080;
inline DWORD fade(DWORD pixel,unsigned t){
    DWORD x=((pixel&rb)*t+half)>>8;
    DWORD y=((pixel>>8)&rb)*t+half;
    return (x&rb)|(y&~rb);
}
inline DWORD lerp32(DWORD a,DWORD b,unsigned t){
    DWORD x=((a&rb)*(256-t)+(b&rb)*t+half)>>8;
    DWORD y=((a>>8)&rb)*(256-t)+((b>>8)&rb)*t+half;
    return (x&rb)|(y&~rb);
}
// Composite a glyph plane onto the room or popup. Only the short reveal
// uses bilinear sampling. At rest every screen pixel maps to one texel.
inline void over(DWORD* dest,int w,int h,const Layer* src,float x,float y,float opacity=1,float z=1,int pad=0){
    if(!src||opacity<=0)return;
    int a=int(std::lround(256*unit(opacity)));
    if(!a)return;
    bool resample=z<.99998f;
    int ox=int(std::lround(x)),oy=int(std::lround(y));
    int left=std::max(pad,ox),right=std::min(w-pad,ox+int(std::lround(z*src->w)));
    int top=std::max(pad,oy),bottom=std::min(h-pad,oy+int(std::lround(z*src->h)));
    if(left>=right||top>=bottom)return;
    auto stamp=[a](DWORD& dst,DWORD c){
        if(!c)return;
        if(a<256)c=fade(c,a);
        unsigned alpha=c>>24;
        if(alpha==255||!dst)dst=c;
        else dst=c+fade(dst,256-alpha-(alpha>>7));
    };
    if(!resample){
        for(int j=top;j<bottom;++j){
            const DWORD* in=src->data.data()+(j-oy)*src->w+left-ox;
            DWORD* row=dest+j*w+left;
            for(int i=0;i<right-left;++i)stamp(row[i],in[i]);
        }
        return;
    }
    auto sample=[z](float value,int count){
        return std::clamp(int(((value+.5f)/z-.5f)*256),0,256*(count-1)-1);
    };
    std::vector<int> offsets(right-left);
    for(int i=left;i<right;++i)offsets[i-left]=sample(i-x,src->w);
    for(int j=top;j<bottom;++j){
        int sy=sample(j-y,src->h);
        const DWORD* u=src->data.data()+(sy>>8)*src->w;
        const DWORD* v=u+src->w;
        DWORD* row=dest+j*w+left;
        for(int sx:offsets){
            const int k=sx>>8;
            DWORD hi=lerp32(u[k],u[k+1],sx&255),lo=lerp32(v[k],v[k+1],sx&255);
            stamp(*row++,lerp32(hi,lo,sy&255));
        }
    }
}
} // namespace prune::menus
