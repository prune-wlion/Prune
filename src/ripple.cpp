#include "ripple.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace prune {
namespace {
constexpr float life=.88f;
constexpr int tile=2048;
float scaleOf(int dpi) { return std::clamp(dpi/96.f,1.f,5.f); }
float smooth(float x) {
    x=std::clamp(x,0.f,1.f);
    return x*x*(3-2*x);
}
// Compact smooth lobes: position, slope and curvature vanish at the edge.
float lobe(float x) {
    float k=std::max(0.f,1-x*x);
    return k*k*k;
}
bool enabled(const BeatOptions& o) { return o.enabled&&(o.dent||o.waves||o.glow); }
bool same(const Monitor& a,const Monitor& b) {
    return a.left==b.left&&a.right==b.right&&a.top==b.top&&a.bottom==b.bottom&&a.dpi==b.dpi;
}
struct Column {
    float offset=0,plum=0,pink=0,glow=0;
};
// White crest, tinted water, soft dark underside. Compose in premultiplied
// form so the same curved edge is legible on light and dark taskbars.
uint32_t shade(float y,float power,float coral,float glow,float overlap,float film) {
    const float body=lobe((y-.30f)*.52f)*power;
    const float bevel=lobe((y+.48f)*.89f)*power*(.62f+.22f*overlap);
    const float shade=lobe((y-1.25f)*.40f)*power*.48f;
    const float aura=lobe(y*.102f)*glow;
    const float base=body+(1-body)*(aura+(1-aura)*film);
    const float ink=(1-bevel)*(1-base)*shade;
    const float wash=(1-bevel)*base;
    const float a=ink+wash+bevel;
    auto channel=[&](float dark,float bright) {
        return unsigned(.5f+dark*ink+bright*wash+255*bevel);
    };
    return (unsigned(.5f+255*a)<<24)|(channel(72,152+101*coral)<<16)|
           (channel(30,85+41*coral+35*overlap)<<8)|channel(88,216-69*coral);
}
}

// Evaluate the spring and the travelling packet once per hit and frame.
// The exact same profiles drive the pet positions and the visible edge.
struct Ripple::Field {
    float x,invRadius,invUnit,front,peak,bend,flash,waveGain;
    bool zy;
    Field()=default;
    Field(const Pulse& hit,float dpi) {
        x=float(hit.x);
        zy=hit.zy;
        float h=float(hit.height),t=hit.age;
        float radius=std::min(.93f*h+5*dpi,450.f);
        float unit=std::min(.42f*h+19*dpi,112.f);
        invRadius=1/radius;
        invUnit=1/unit;
        front=8.0f*t;
        peak=std::min(h,142.f*dpi);
        const float kick=hit.strength*std::exp(-12.f*t);
        bend=1.91f*kick*std::sin(24.8f*t)*smooth((.49f-t)*10);
        flash=hit.strength*std::exp(-9.f*t)*smooth((.44f-t)*8);
        waveGain=hit.strength*smooth(t*18)*smooth((life-t)/life)*(1-.34f*t);
    }
    int reach(bool waves) const {
        return int(std::ceil(std::max(1.58f/invRadius,waves?7.65f/invUnit:0.f)))+1;
    }
    void at(float position,float& spring,float& wave,float& gleam,float& energy) const {
        float d=std::abs(position-x),r=d*invRadius;
        spring=bend*(lobe(r)-.16f*lobe((r-.99f)*1.78f));
        gleam=flash*lobe(r*.81f);
        float u=d*invUnit,delta=u-front;
        float envelope=waveGain*smooth((u-.12f)*1.62f);
        // Upward front followed by a trough and a smaller second crest.
        wave=envelope*(-lobe(delta*1.89f)+.73f*lobe((delta+.56f)*1.82f)
                       -.26f*lobe((delta+1.10f)*1.98f));
        energy=envelope*lobe((delta+.53f)*.68f);
    }
};

Ripple::Offset Ripple::offset(int x,int floor,bool zy) const {
    Offset sum{};
    const Track* track=find(x,floor);
    if(!tracks_.empty()&&(!track||!track->below)) return sum;
    float dpi=track?scaleOf(track->area.dpi):1.f;
    for(int i=0;i<count_;++i) {
        const auto& p=hits_[i];
        if(p.zy!=zy||floor!=p.floor||(track&&!track->contains(p.x,p.floor)))continue;
        Field f(p,dpi);
        float local,travel,glow,energy;
        f.at(float(x),local,travel,glow,energy);
        sum.local+=.094f*f.peak*local;
        sum.travel+=.053f*f.peak*travel;
    }
    return sum;
}
float Ripple::dent(int x,int floor,bool zy) const { return offset(x,floor,zy).local; }
float Ripple::wave(int x,int floor,bool zy) const { return offset(x,floor,zy).travel; }
float Ripple::sample(int x,int floor,bool zy) const {
    auto v=offset(x,floor,zy);
    return v.local+v.travel;
}
float Ripple::constrained(int x,int floor,float distance) const {
    const Track* track=find(x,floor);
    if(!track||!track->below)return 0;
    const float dpi=scaleOf(track->area.dpi);
    const float limit=std::max(2.f,std::min(float(std::ceil(29*dpi)),float(track->below))-4*dpi);
    const float q=distance/limit;
    return distance/std::sqrt(1+q*q);
}
const Ripple::Track* Ripple::find(int x,int floor) const {
    for(const auto& t:tracks_) if(t.contains(x,floor))return &t;
    return nullptr;
}
void Ripple::screens(const std::vector<Monitor>& monitors) {
    std::vector<Track> next;
    for(const auto& m:monitors) {
        POINT p{m.left+(m.right-m.left)/2,m.bottom-1};
        HMONITOR target=MonitorFromPoint(p,MONITOR_DEFAULTTONULL);
        MONITORINFO info{};
        info.cbSize=sizeof info;
        int below=0;
        if(target&&GetMonitorInfoW(target,&info)&&info.rcWork.bottom==m.bottom) {
            int space=info.rcMonitor.bottom-m.bottom;
            // Auto-hide may leave a one- or two-pixel activation strip.
            if(space>=int(9*scaleOf(m.dpi))) below=space;
        }
        next.push_back({m,below});
    }
    if(tracks_.size()!=next.size()||!std::equal(next.begin(),next.end(),tracks_.begin(),
       [](const Track& a,const Track& b){return same(a.area,b.area)&&a.below==b.below;})) {
        if(!tracks_.empty())reset();
        tracks_.swap(next);
    }
}
void Ripple::hit(int x,int floor,int height,bool zy,float strength) {
    if(height<=0||!std::isfinite(strength)||strength<=0)return;
    auto t=find(x,floor);
    if(!tracks_.empty()&&(!t||!t->below))return;
    strength=std::min(strength,1.8f);
    // Merge nearly simultaneous contacts instead of stacking a sustained
    // burst of input into one unbounded depression.
    for(int i=count_-1;i>=0&&hits_[i].age<.021f;--i) {
        auto& p=hits_[i];
        if(p.zy==zy&&p.x==x&&p.floor==floor&&p.height==height) {
            p.strength=std::min(1.8f,std::hypot(p.strength,strength));
            return;
        }
    }
    if(count_==capacity) {
        std::move(hits_.begin()+1,hits_.end(),hits_.begin());
        --count_;
    }
    hits_[count_++]={x,floor,height,zy,strength,0};
}
void Ripple::tick(float dt) {
    if(count_==0||!std::isfinite(dt)||dt<=0)return;
    int keep=0;
    for(int i=0;i<count_;++i) {
        Pulse p=hits_[i];
        p.age+=dt;
        if(p.age<life)hits_[keep++]=p;
    }
    count_=keep;
    if(!count_)hide();
}
int Ripple::spans(const Track& track,const BeatOptions& o,Span* out) const {
    if(!enabled(o)||!track.below)return 0;
    int n=0;
    for(int i=0;i<count_;++i) {
        auto& p=hits_[i];
        if(!track.contains(p.x,p.floor))continue;
        if(!o.waves&&p.age>=(o.dent?.49f:.44f))continue;
        int r=Field(p,scaleOf(track.area.dpi)).reach(o.waves);
        out[n++]={std::max(track.area.left,p.x-r),std::min(track.area.right,p.x+r+1)};
    }
    std::sort(out,out+n,[](Span a,Span b){return a.left<b.left;});
    int merged=0;
    for(int i=0;i<n;++i) {
        if(merged&&out[i].left<=out[merged-1].right)
            out[merged-1].right=std::max(out[merged-1].right,out[i].right);
        else out[merged++]=out[i];
    }
    return merged;
}
bool Ripple::paint(uint32_t* pixels,int stride,int left,int width,int up,int down,
                   const Track& track,const BeatOptions& o) const {
    std::array<Column,tile> columns{};
    const float dpi=scaleOf(track.area.dpi);
    const float depth=o.dent?.01f*o.depth:0.f;
    const float waves=o.waves?.01f*o.ripple:0.f;
    for(int i=0;i<count_;++i) {
        const auto& p=hits_[i];
        if(!track.contains(p.x,p.floor))continue;
        Field f(p,dpi);
        int r=f.reach(o.waves);
        int begin=std::max(0,p.x-left-r),end=std::min(width,p.x-left+r+1);
        for(int j=begin;j<end;++j) {
            float bend,wave,flash,energy;
            f.at(float(left+j),bend,wave,flash,energy);
            float light=o.glow?flash:0.f;
            auto& c=columns[j];
            c.offset+=f.peak*(.094f*depth*bend+.053f*waves*wave);
            float hue=depth*std::abs(bend)+waves*(.82f*std::abs(wave)+.58f*energy);
            (p.zy?c.pink:c.plum)+=hue+.27f*light;
            c.glow+=light;
        }
    }
    for(int row=0;row<up+down;++row)
        std::memset(pixels+row*stride,0,sizeof(uint32_t)*width);
    bool visible=false;
    for(int x=0;x<width;++x) {
        const auto& c=columns[x];
        float total=c.plum+c.pink;
        if(total<.004f)continue;
        float coral=c.pink/total;
        float mix=o.duet?4*coral*(1-coral):0;
        float power=total/(total+.34f);
        float halo=o.glow?.46f*c.glow/(.58f+c.glow):0;
        if(o.glow)halo+=.22f*mix*power;
        const float limit=std::max(2.f,std::min(up,down)-4*dpi);
        float ratio=c.offset/limit;
        float move=c.offset/std::sqrt(1+ratio*ratio);
        float centre=up-.5f+move;
        float size=dpi*(1+.15f*mix);
        float extent=(halo>.001f?10.f:4.f)*size;
        // A translucent bridge to the resting edge keeps large depressions
        // attached to the bar even when the contact glow is disabled.
        float mid=centre-.5f*move;
        float radius=.61f*std::abs(move)+size;
        float film=.22f*power*smooth(.31f*std::abs(move)/size);
        int first=std::max(0,int(std::min(centre-extent,mid-radius)));
        int last=std::min(up+down,int(std::max(centre+extent,mid+radius))+1);
        for(int y=first;y<last;++y) {
            pixels[y*stride+x]=shade((y-centre)/size,power,coral,halo,mix,
                                     film*lobe((y-mid)/radius));
        }
        visible=true;
    }
    return visible;
}

namespace {
// An owned popup would always be above its owner. Use a separate tool
// window and insert it just below the lower of the two same-thread pets.
HWND belowPets(HWND owner) {
    auto atom=GetClassLongPtrW(owner,GCW_ATOM);
    DWORD thread=GetCurrentThreadId();
    HWND w=owner;
    for(int i=0;i<64;++i) {
        w=GetWindow(w,GW_HWNDNEXT);
        if(!w)break;
        if(GetWindowThreadProcessId(w,nullptr)==thread&&GetClassLongPtrW(w,GCW_ATOM)==atom&&
           IsWindowVisible(w))return w;
    }
    return owner;
}
}

struct Ripple::Layer {
    HWND win=nullptr;
    HDC dc=nullptr;
    HBITMAP bitmap=nullptr;
    HGDIOBJ original=nullptr;
    uint32_t* bits=nullptr;
    int stride=0,rows=0;
    bool visible=false,top=false;
    std::vector<uint32_t> packed;
    ~Layer() {
        if(win&&IsWindow(win))DestroyWindow(win);
        if(original)SelectObject(dc,original);
        if(bitmap)DeleteObject(bitmap);
        if(dc)DeleteDC(dc);
    }
    void hide() {
        if(visible)ShowWindow(win,SW_HIDE);
        visible=false;
    }
    bool prepare(int width,int height) {
        if(width<=stride&&height<=rows)return true;
        if(!dc)dc=CreateCompatibleDC(nullptr);
        if(!dc)return false;
        int w=std::max(stride,(width+63)&~63);
        int h=std::max(rows,(height+15)&~15);
        BITMAPINFO info{};
        auto& hdr=info.bmiHeader;
        hdr.biSize=sizeof hdr;
        hdr.biWidth=w;
        hdr.biHeight=-h;
        hdr.biPlanes=1;
        hdr.biBitCount=32;
        hdr.biCompression=BI_RGB;
        void* data=nullptr;
        auto next=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&data,nullptr,0);
        if(!next)return false;
        auto old=SelectObject(dc,next);
        if(!old||old==HGDI_ERROR){DeleteObject(next);return false;}
        if(bitmap)DeleteObject(bitmap);
        else original=old;
        bits=static_cast<uint32_t*>(data);
        bitmap=next;
        stride=w;
        rows=h;
        return true;
    }
    bool submit(HWND owner,bool topmost,bool verify,POINT origin,int w,int h,
                bool primary,FrameCapture* capture) {
        if(!win) {
            win=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|
                WS_EX_TOOLWINDOW|(topmost?WS_EX_TOPMOST:0),L"STATIC",
                primary?L"Prune.Ripple":L"Prune.Ripple.Tile",WS_POPUP,
                origin.x,origin.y,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
            if(!win)return false;
            if(backgroundTest(verify))omitFromDesktop(win);
        }
        SIZE size{w,h};
        POINT src{};
        BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        if(!UpdateLayeredWindow(win,nullptr,&origin,&size,dc,&src,0,&blend,ULW_ALPHA))return false;
        if(!visible||topmost!=top) {
            constexpr UINT flags=SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_NOOWNERZORDER;
            if(bool(GetWindowLongPtrW(win,GWL_EXSTYLE)&WS_EX_TOPMOST)!=topmost)
                SetWindowPos(win,topmost?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,flags);
            if(!SetWindowPos(win,belowPets(owner),0,0,0,0,flags|SWP_SHOWWINDOW))return false;
            visible=true;
            top=topmost;
        }
        if(capture) {
            // The reusable DIB can be wider than the current submitted area.
            if(stride!=w) {
                packed.resize(w*h);
                for(int y=0;y<h;++y)
                    std::copy_n(bits+y*stride,w,packed.data()+y*w);
            }
            capture->write(stride==w?bits:packed.data(),w,h,1.f);
        }
        return true;
    }
};
Ripple::Ripple()=default;
Ripple::~Ripple()=default;
void Ripple::hide() {
    for(auto& l:layers_)l->hide();
    capture_.hide();
}
void Ripple::reset() { count_=0;hide(); }
void Ripple::present(HWND owner,bool topmost,bool verify,const BeatOptions& options,
                     const std::vector<Monitor>& monitors) {
    if(!active()||!enabled(options)||!owner){hide();return;}
    if(monitors.size()!=tracks_.size()||!std::equal(monitors.begin(),monitors.end(),tracks_.begin(),
       [](const Monitor& a,const Track& b){return same(a,b.area);}))screens(monitors);
    size_t live=0;
    for(const auto& track:tracks_) {
        Span spansHere[capacity];
        const int n=spans(track,options,spansHere);
        const int up=int(std::ceil(29*scaleOf(track.area.dpi)));
        const int down=std::min(up,track.below);
        for(int i=0;i<n;++i) {
            auto b=spansHere[i];
            for(int x=b.left;x<b.right;x+=tile) {
                if(live==layers_.size())layers_.push_back(std::make_unique<Layer>());
                auto& layer=*layers_[live];
                int w=std::min(b.right-x,tile),h=up+down;
                if(!layer.prepare(w,h))continue;
                if(!paint(layer.bits,layer.stride,x,w,up,down,track,options))continue;
                if(layer.submit(owner,topmost,verify,{x,track.area.bottom-up},w,h,
                                live==0,live==0&&verify?&capture_:nullptr))++live;
            }
        }
    }
    for(size_t i=live;i<layers_.size();++i)layers_[i]->hide();
    if(live==0)capture_.hide();
}
}
