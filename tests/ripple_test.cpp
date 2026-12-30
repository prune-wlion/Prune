#include "ripple.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>

namespace prune {
// No desktop, input, windows or real monitors are involved. Exercise the
// production field and its rasterizer on synthetic physical work areas.
struct RippleCheck {
    static constexpr int edge=800;
    static void displays(Ripple& r) {
        r.tracks_={{{-1600,0,0,edge,96},40},{{0,0,2560,edge,144},72},
                   {{2560,0,3840,edge,96},0},{{0,900,2560,1600,192},96}};
    }
    static void propagation() {
        Ripple r;
        displays(r);
        r.hit(400,edge,60,false,1);
        assert(r.active()&&r.sample(400,edge,false)==0);
        r.tick(.045f);
        float peak=r.dent(400,edge,false);
        assert(peak>5.55f&&peak<5.7f);
        assert(!r.wave(400,edge,false)&&!r.sample(400,edge,true));
        assert(!r.sample(400,1600,false)&&!r.sample(500,edge,false));
        assert(r.dent(386,edge,false)==r.dent(414,edge,false));
        // At 144 DPI and 60 px, front speed is 429.6 physical pixels/s.
        r.tick(.155f);
        assert(r.dent(400,edge,false)<0);
        assert(r.wave(486,edge,false)<-2.4f);
        assert(r.wave(456,edge,false)>1.7f);
        assert(r.sample(486,edge,false)==r.sample(314,edge,false));
        assert(!r.wave(572,edge,false));
        r.tick(.2f);
        assert(r.wave(572,edge,false)<-1.f&&std::abs(r.wave(486,edge,false))<.001f);
        r.tick(.2f);
        assert(!r.dent(400,edge,false));
        assert(r.wave(658,edge,false)<0&&r.wave(658,edge,false)>-.7f);
        r.tick(.30f);
        assert(!r.active()&&!r.sample(658,edge,false));
        for(int rate:{30,60,144}) {
            r.hit(400,edge,60,false,1);
            for(int n=0;n<rate/2;++n)r.tick(1.f/rate);
            Ripple other;
            displays(other);
            other.hit(400,edge,60,false,1);
            other.tick(.5f);
            for(int x=140;x<660;++x)
                assert(std::abs(r.sample(x,edge,false)-other.sample(x,edge,false))<.0002f);
            r.reset();
        }
    }
    static void isolation() {
        Ripple r;
        displays(r);
        r.hit(2800,edge,65,false,1); // no bottom taskbar
        r.hit(20,edge-1,65,false,1);
        r.hit(300,edge,40,true,std::numeric_limits<float>::quiet_NaN());
        assert(!r.active());
        r.hit(-8,edge,65,false,1);
        r.tick(.045f);
        assert(r.sample(-8,edge,false)>5&&!r.sample(0,edge,false));
        r.hit(24,edge,48,true,1);
        r.hit(24,1600,48,true,.5f);
        r.tick(.045f);
        assert(!r.sample(24,edge,false)&&!r.sample(-8,edge,true));
        assert(r.dent(24,1600,true)==.5f*r.dent(24,edge,true));
        Ripple::Span span[Ripple::capacity];
        BeatOptions o;
        assert(r.spans(r.tracks_[0],o,span)==1&&span[0].right==0);
        assert(r.spans(r.tracks_[1],o,span)==1&&span[0].left==0);
        r.hit(2430,edge,48,true,1);
        assert(r.spans(r.tracks_[1],o,span)==2&&span[0].right<span[1].left);
        o.dent=o.waves=o.glow=false;
        assert(!r.spans(r.tracks_[1],o,span));
        o.glow=true;
        assert(r.spans(r.tracks_[1],o,span)==2);
        o.enabled=false;
        assert(!r.spans(r.tracks_[1],o,span));
        r.reset();
        for(int i=0;i<1000;++i)r.hit(800,edge,80,false,1);
        r.tick(.045f);
        assert(r.count_==1&&r.sample(800,edge,false)<14);
        for(int i=0;i<1000;++i)r.hit(100+i,edge,80,i&1,1.6f);
        assert(r.count_==Ripple::capacity);
        r.tick(1.5f);
        assert(!r.active());
    }
    using Image=std::vector<uint32_t>;
    static constexpr int up=44,w=768;
    static Image frame(const Ripple& r,const BeatOptions& options) {
        Image pixels(2*w*up,0xabcdef01);
        r.paint(pixels.data(),w,0,w,up,up,r.tracks_[1],options);
        for(uint32_t p:pixels) {
            unsigned a=p>>24;
            for(int shift:{0,8,16})assert(((p>>shift)&255)<=a);
        }
        return pixels;
    }
    static float centre(const Image& img,int x) {
        float moment=0,weight=0;
        for(int y=0;y<up*2;++y) {
            float alpha=float(img[y*w+x]>>24);
            moment+=(y+.5f-up)*alpha;
            weight+=alpha;
        }
        return weight?moment/weight:0;
    }
    static unsigned alpha(const Image& a,int x) {
        unsigned sum=0;
        for(int y=0;y<2*up;++y)sum+=a[y*w+x]>>24;
        return sum;
    }
    static void paint() {
        Ripple r;
        displays(r);
        r.hit(298,edge,60,false,1);
        r.hit(470,edge,60,true,1);
        r.tick(.045f);
        BeatOptions o;
        auto full=frame(r,o);
        assert(centre(full,298)>4.5f&&centre(full,470)>4.5f);
        // The raised shoulders of the two dents just meet at the midpoint.
        assert(alpha(full,384)<.30f*alpha(full,298)&&alpha(full,298)>600);
        assert((full[(up+5)*w+298]&255)>((full[(up+5)*w+298]>>16)&255));
        assert((full[(up+5)*w+470]&255)<((full[(up+5)*w+470]>>16)&255));
        o.depth=50;
        assert(centre(frame(r,o),298)<.65f*centre(full,298));
        o.dent=false;
        auto light=frame(r,o);
        assert(std::abs(centre(light,298))<.75f&&alpha(light,298)>300);
        o.glow=false;
        assert(!alpha(frame(r,o),298));
        r.tick(.155f);
        auto both=frame(r,o);
        assert(centre(both,384)<-4.f);
        o.ripple=50;
        assert(centre(frame(r,o),384)>-3.2f);
        o.ripple=100;
        o.glow=true;
        auto glow=frame(r,o);
        o.duet=false;
        assert(alpha(frame(r,o),384)<alpha(glow,384));
        o.waves=false;
        assert(!alpha(frame(r,o),384));
        o.glow=false;
        assert(frame(r,o)==Image(2*w*up));
        o.dent=true;
        auto local=frame(r,o);
        assert(alpha(local,298)>0&&alpha(local,384)<.15f*alpha(local,298));
        // Tile boundaries must not change any pixel of the wave.
        o=BeatOptions{};
        o.dent=false;
        Image tiled(2*w*up);
        for(int i:{0,w/2})r.paint(tiled.data()+i,w,i,w/2,up,up,r.tracks_[1],o);
        assert(tiled==glow);
        for(int i=0;i<64;++i) {
            r.hit(290+i,edge,330,i&1,1.6f);
            r.tick(.008f);
            o.ripple=o.depth=200;
            frame(r,o);
        }
    }
    static void scaling() {
        for(int dpi:{96,120,144,192,240,288}) {
            Ripple r;
            int h=40*dpi/96;
            r.tracks_.push_back({{0,0,2560,edge,dpi},48*dpi/96});
            r.hit(1000,edge,h,false,1);
            r.tick(.045f);
            assert(std::abs(r.sample(1000,edge,false)/h-.094f)<.001f);
            int pad=int(std::ceil(29*dpi/96.f));
            Image img(2*pad*w);
            BeatOptions o;
            assert(r.paint(img.data(),w,1000-w/2,w,pad,pad,r.tracks_[0],o));
            for(int x=0;x<w;++x)
                assert(!img[x]&&!img[(2*pad-1)*w+x]);
            // When only local effects remain, no blank layer should be
            // submitted during the trailing lifetime of a disabled wave.
            r.tick(.5f);
            o.waves=false;
            Ripple::Span spans[Ripple::capacity];
            assert(!r.spans(r.tracks_[0],o,spans));
        }
    }
};
}
int main() {
    using prune::RippleCheck;
    RippleCheck::propagation();
    RippleCheck::isolation();
    RippleCheck::paint();
    RippleCheck::scaling();
    std::puts("PASS: elastic dent, two travelling fronts, decay, 30/60/144 Hz, monitor "
              "isolation, bounded input bursts, optical toggles and BGRA tile continuity.");
}
