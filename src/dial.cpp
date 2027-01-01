#include "focus.h"
#include <objidl.h>
#include <gdiplus.h>

namespace prune {
namespace {
using namespace Gdiplus;
using F=PointF;
using Path=GraphicsPath;
using Ink=unsigned;
constexpr float W=268,H=40;
constexpr Ink ivory=0xfffdf3dd,rose=0xffff9788,gold=0xffffce97;
float sat(float f){return std::clamp(f,0.f,1.f);}
Ink fade(Ink c,float q){return (c&0xffffff)|(unsigned((c>>24)*sat(q)+.5f)<<24);}
Ink mix(Ink a,Ink b,float q){
    Ink c=0;q=sat(q);
    for(int i=0;i<32;i+=8)c|=unsigned(((a>>i)&255)*(1-q)+((b>>i)&255)*q+.5f)<<i;
    return c;
}
struct Art {
    Graphics& g;
    const Dial& d;
    float intro;
    float frac() const {return sat(d.fraction)*intro;}
    const wchar_t* label() const {
        if(d.captions.en())return d.state==3?L"Done":d.state==2?L"Pause":d.rest?L"Rest":L"Focus";
        return d.state==3?L"完成":d.state==2?L"暂停":d.rest?L"休息":L"专注";
    }
    std::wstring num() const {
        return d.round<10?L"0"+std::to_wstring(d.round):std::to_wstring(d.round);
    }
    void text(const std::wstring& t,float x,float y,float em,Ink ink,bool cn=false,bool bold=false){
        if(cn){
            ink=d.captions.tint(ink);
            if(d.captions.en()){cn=false;em*=.90f;bold=false;}
        }
        if(!(ink>>24))return;
        StringFormat fmt(StringFormat::GenericTypographic());
        FontFamily family(cn?L"Microsoft YaHei UI":L"Segoe UI Semibold");
        FontFamily fallback(L"Segoe UI");
        auto f=family.IsAvailable()?&family:&fallback;
        Path p;p.AddString(t.c_str(),-1,f,cn&&bold?FontStyleBold:FontStyleRegular,em,F(0,0),&fmt);
        RectF r;p.GetBounds(&r);
        Matrix m;m.Translate(x-r.X-r.Width*.5f,y-r.Y-r.Height*.5f);p.Transform(&m);
        fill(p,ink);
    }
    void clock(float x,float y,float size,Ink c) {
        if(d.state==3){text(d.text,x,y,size*.73f,c,true,true);return;}
        if(d.stopwatch&&d.text.size()>=8){
            // The left edge stays fixed when hours appear. Use the same
            // digit and colon advances as the standard five-glyph clock.
            float cursor=x-1.3105f*size;
            for(wchar_t ch:d.text) {
                float advance=(ch==L':'?.281f:.585f)*size;
                text(std::wstring(1,ch),cursor+advance*.5f,y,size,c);
                cursor+=advance;
            }
            return;
        }
        if(d.text.size()==6){text(d.text,x,y,size*.89f,c);return;}
        if(d.text.size()!=5)return;
        // Reserve a fixed advance per digit to keep the colon stationary.
        for (int k=0;k<5;k++){
            float dx[]={-1.018f,-.433f,0,.433f,1.018f};
            text(d.text.substr(k,1),x+dx[k]*size,y,size,c);
        }
    }
    void fill(Path& p,Ink c) {SolidBrush b{Color(c)};g.FillPath(&b,&p);}
    void grad(Path& p,F a,F b,Ink c,Ink e) {
        LinearGradientBrush brush(a,b,Color(c),Color(e));
        brush.SetWrapMode(WrapModeTileFlipXY);g.FillPath(&brush,&p);
    }
    void stroke(Path& p,Ink c,float width=1){
        Pen b(Color(c),width);b.SetLineJoin(LineJoinRound);
        b.SetLineCap(LineCapRound,LineCapRound,DashCapRound);g.DrawPath(&b,&p);
    }
    void line(float x,float y,float u,float v,Ink c,float width=1){
        Path p;p.AddLine(x,y,u,v);stroke(p,c,width);
    }
    void oval(float x,float y,float rx,float ry,Ink c){
        SolidBrush b{Color(c)};g.FillEllipse(&b,x-rx,y-ry,rx*2,ry*2);
    }
    void dot(float x,float y,float r,Ink c){oval(x,y,r,r,c);}
    static void box(Path& p,float x,float y,float w,float h,float r) {
        float s=2*std::min({r,w*.5f,h*.5f});
        p.AddArc(x,y,s,s,180,90);p.AddArc(x+w-s,y,s,s,270,90);
        p.AddArc(x+w-s,y+h-s,s,s,0,90);p.AddArc(x,y+h-s,s,s,90,90);p.CloseFigure();
    }
    void tile(float x,float y,float w,float h,float r,Ink color){
        if(w<=.001f||h<=.001f)return;
        Path p;box(p,x,y,w,h,r);fill(p,color);
    }
    void petal(float x,float y,float len,float width,float angle,Ink ink) {
        auto s=g.Save();g.TranslateTransform(x,y);g.RotateTransform(angle);
        Path q;
        q.AddBezier(0.f,0.f,.35f*len,-.62f*width,.68f*len,-.45f*width,len,0.f);
        q.AddBezier(len,0.f,.64f*len,.59f*width,.23f*len,.55f*width,0.f,0.f);q.CloseFigure();
        fill(q,ink);g.Restore(s);
    }
    void star(float x,float y,float r,Ink ink) {
        Path p;
        for(int i=0;i<4;i++){
            float a=i*1.57079633f,u=std::cos(a)*r,v=std::sin(a)*r;
            p.AddBezier(x+u,y+v,x+u*.24f,y+v*.24f,x-v*.24f,y+u*.24f,x-v,y+u);
        }
        p.CloseFigure();fill(p,ink);
    }
    void controls(Ink c,Ink tint,Ink highlight) {
        float f=d.hover;
        if(f<=0||d.state==3)return;
        for(int i=1;i<=2;i++){
            float x=i==1?222:249;
            Ink fg=c;
            if(d.hot==i){fg=highlight;dot(x,20,d.pressed==i?9.2f:10.6f,fade(tint,f));}
            else dot(x,20,10.25f,fade(c,.12f*f));
            fg=fade(fg,f);
            if(i==2){
                line(x-3.1f,16.9f,x+3.1f,23.1f,fg,1.5f);line(x+3.1f,16.9f,x-3.1f,23.1f,fg,1.5f);
            }else if(d.state==2) {
                Path tri;F pts[]={{x-2.7f,15.6f},{x+4.7f,20},{x-2.7f,24.4f}};
                tri.AddPolygon(pts,3);fill(tri,fg);
            }else for(float u:{x-2.f,x+2.f})tile(u-1,16,2,8,1,fg);
        }
    }
    // A. Faceted metalwork, recessed status crest and a four-part enamel gauge.
    void hud() {
        Path p;
        F ring[]={{3,11},{11,3},{257,3},{265,11},{265,29},{257,37},{11,37},{3,29}};
        p.AddPolygon(ring,8);grad(p,F(0,3),F(0,37),0xf54b394c,0xf324192c);stroke(p,0xcbb78e76,.9f);
        auto saved=g.Save();g.TranslateTransform(20,20);g.RotateTransform(45);
        Path seal;box(seal,-9,-9,18,18,3);fill(seal,0xff261729);stroke(seal,0xffbd856f,.8f);g.Restore(saved);
        star(20,20,7,gold);star(20,20,3,rose);
        text(label(),49,15,11,ivory,true,true);line(68,11,68,19,0x65f6bcb0);
        text(L"S "+num(),87,15,10,0xffe1b797);
        float right=251-51*d.hover;
        clock(right-20,15,15.3f,ivory);
        float u=(right-37)/4;
        for(int i=0;i<4;i++){
            float x=37+i*u;
            tile(x,25,u-3,4.3f,1,0xff645263);
            tile(x,25,(u-3)*sat(frac()*4-i),4.3f,1,mix(i==3?gold:rose,0xffb1abbc,d.pause));
        }
        controls(ivory,rose,0xff301832);
    }
    // B. Suspended paper tab and engraved minute marks. Open negative space.
    void ticks() {
        float tail=263-55*d.hover;
        tile(4,6,63,28,14,0xfaf9f1df);
        clock(35,20,16.8f,0xff392239);
        tile(71,10,tail-71,20,6,0xec2f213b);
        for(int i=0;i<41;i++) {
            float x=78+i*(tail-85)/40;
            float h=(i%10==0)?12.f:i%5==0?9.8f:6.7f;
            float lit=sat(frac()*41-i);
            line(x,20-h*.5f,x,20+h*.5f,mix(0xff837288,d.rest?0xff93d5bb:rose,lit),1.85f);
        }
        if(d.state==2||d.state==3){
            tile(74,9,44,22,5,0xff30213c);text(label(),96,20,11,gold,true);
        }
        if(d.hover>0)tile(209,6,54,28,14,fade(0xf9312038,d.hover));
        controls(ivory,rose,0xff39203b);
    }
    // C. A pressed-paper flourish whose successive pairs of leaves carry time.
    void sprig() {
        Path p;
        p.AddBezier(3,20,8,6,23,3,48,5);p.AddBezier(48,5,121,10,211,0,251,6);
        p.AddBezier(251,6,273,9,267,37,247,35);p.AddBezier(247,35,205,33,57,38,26,35);
        p.AddBezier(26,35,15,34,7,30,3,20);p.CloseFigure();
        grad(p,F(0,4),F(0,36),0xfffdf4da,0xfbe5cdbd);stroke(p,0xda7b5653,.75f);
        float end=195-49*d.hover;
        auto stem=[](float q){return 20+2.5f*std::sin(6.283f*q);};
        text(label(),29,20,11,0xff512f49,true,true);
        for(int i=0;i<25;i++){
            float f=i/25.f,u=f+.04f,x=52+f*(end-52);
            Ink c=mix(0xffbcaaa1,0xff843451,sat(frac()*25-i));
            line(x,stem(f),52+u*(end-52),stem(u),c,.94f);
        }
        for(int i=0;i<14;i++){
            float f=i/14.f,x=52+f*(end-52);
            float k=sat(frac()*14-i);
            petal(x,stem(f),10,5.5f,-44,mix(0xffc8b6a7,0xff692548,k));
            petal(x+2,stem(f),8,5.5f,47,mix(0xffc9b8aa,0xffdb7860,k));
        }
        star(end+2,stem(1),5,0xff903656);
        clock(end+36,20,16,0xff49253a);
        controls(0xff4d2c44,0xff74425a,ivory);
    }
    // D. A tiny landscape with dusk moving across the water.
    void dusk() {
        Ink light=d.rest?0xff91d9c8:0xffff9a80;
        Ink accent=mix(light,0xffaaa1b4,d.pause);
        Path panel;box(panel,3,3,262,34,11);fill(panel,0xfa281f35);
        float right=262-55*d.hover;
        const float left=66;
        const float x=left+frac()*(right-left);
        Path sky;box(sky,left,6,right-left,28,8);
        auto state=g.Save();g.SetClip(&sky);
        grad(sky,F(0,5),F(0,33),0xff30284f,0xff9072a0);
        for(int j=0;j<18;j++) {
            float sx=left+4+float((j*41)%183);
            if(j%4==0)star(sx,10+(j*5)%9,1.6f,0xb3fff5d4);
            else dot(sx,10+(j*17)%10,.56f,0xacffdfd7);
        }
        auto warm=g.Save();
        g.SetClip(RectF(left,5,x-left,31),CombineModeIntersect);
        grad(sky,F(0,5),F(0,27),mix(0xff9b416b,0xff403c69,d.pause),accent);
        g.Restore(warm);
        dot(x,19,6.8f,0xffffe3af);
        Path coast;
        coast.AddBezier(60,18,90,14,94,25,124,22);
        coast.AddBezier(124,22,148,21,154,12,171,18);
        coast.AddBezier(171,18,207,32,222,14,265,17);
        coast.AddLine(265,17,265,42);coast.AddLine(265,42,60,42);coast.CloseFigure();
        fill(coast,0xb152385f);
        Path water;
        water.AddBezier(52,19,84,22,95,32,150,24);water.AddBezier(150,24,200,19,231,30,269,18);
        water.AddLine(269,18,269,40);water.AddLine(269,40,52,40);water.CloseFigure();
        fill(water,0xff39294c);
        for(int i=0;i<3;i++)line(x-6+2*i,26+2*i,x+6-i*2,26+2*i,0xdeffc590,.9f);
        g.Restore(state);
        clock(34,25,15.6f,ivory);
        text(label(),34,12,8.6f,accent,true,true);
        controls(ivory,accent,0xff261626);
    }
    // First study: a full-bleed sky and a horizon tied to the clock.
    void tide(int rev) {
        const bool rest=d.rest;
        float left=62,right=264-55*d.hover;
        float sun=left+10+(right-left-20)*frac();
        Ink zenith=mix(rest?0xff417682:0xff943f66,0xff625571,d.pause);
        Ink glow=mix(rest?0xff9ae0c7:0xffffaa7f,0xffb6a9b9,d.pause);
        Ink sunInk=rest?0xfff3ffdb:0xffffedb8;
        Path hull;box(hull,3,3,262,34,12);
        fill(hull,0xfb2a1d35);
        auto sea=g.Save();
        Path field;box(field,left,3,right-left,34,10);
        g.SetClip(&field);
        grad(field,F(0,3),F(0,26),0xff262143,0xff886387);
        Path warm;
        warm.AddLine(left,2.f,sun-8,2.f);
        warm.AddBezier(sun-8,2.f,sun-4,12.f,sun+9,10.f,sun+9,26.f);
        warm.AddLine(sun+9,26.f,left,26.f);warm.CloseFigure();
        grad(warm,F(0,2),F(0,24),zenith,glow);
        for(int i=0;i<12;i++){
            float sx=left+12+i*16;
            Ink c=fade(ivory,.84f*sat((sx-sun-7)/14));
            if(i%3==0)star(sx,8+(i*5)%9,1.65f,c);
            else dot(sx,10+(i*17)%9,.67f,c);
        }
        Path range;
        range.AddBezier(56,12,88,13,90,23,122,21);
        range.AddBezier(122,21,165,17,170,24,200,20);
        range.AddBezier(200,20,228,19,237,9,265,14);
        range.AddLine(265,14,265,39);range.AddLine(265,39,56,39);range.CloseFigure();
        fill(range,0x88412b58);
        dot(sun,19,7.2f,sunInk);
        Path surf;box(surf,53,23,220,18,1);
        grad(surf,F(0,23),F(0,38),0xff77527c,0xff2e2142);
        for(int j=0;j<4;j++)line(sun-9+2*j,24+2*j,sun+9-j*2,24+2*j,fade(sunInk,1-j*.18f),1);
        Path wave;wave.AddBezier(60,19,94,17,102,31,153,32);
        wave.AddBezier(153,32,221,33,244,19,268,18);
        wave.AddLine(268,18,268,39);wave.AddLine(268,39,60,39);wave.CloseFigure();
        fill(wave,0xfa2a1d35);
        g.Restore(sea);
        text(label(),32,12,10,glow,true,true);
        clock(32,26,15.8f,ivory);
        controls(ivory,glow,0xff34253b);
        (void)rev;
    }
    // Second study: one continuous panoramic field. The solar position is
    // linear in elapsed time; only its atmospheric falloff is nonlinear.
    void panorama(int rev) {
        float left=92, right=253-53*d.hover;
        const float sun=left+(right-left)*frac();
        const Ink night=0xff28203f;
        const Ink deep=mix(d.rest?0xff3d7581:0xff984265,0xff595172,d.pause);
        const Ink warm=mix(d.rest?0xff97e0c5:0xffffa582,0xffa496b1,d.pause);
        const Ink beam=mix(d.rest?0xffe5ffe7:0xffffe6a5,0xffe6deec,d.pause);
        Path frame;box(frame,3,3,262,34,12);
        auto s=g.Save();g.SetClip(&frame);
        grad(frame,F(0,3),F(0,27),deep,warm);
        auto haze=[&](float a,float b,Ink from,Ink to){
            Path p;box(p,0,0,W,H,1);
            LinearGradientBrush brush(F(0,0),F(W,0),Color(from),Color(to));
            Color cols[]={Color(from),Color(from),Color(to),Color(to)};
            float stops[]={0,sat(a/W),sat(b/W),1};
            stops[1]=std::max(.001f,stops[1]);stops[2]=std::min(.999f,stops[2]);
            brush.SetInterpolationColors(cols,stops,4);
            g.FillPath(&brush,&p);
        };
        haze(sun-12,sun+30,0x0028203f,night);
        for(int i=0;i<12;i++){
            float x=97+i*14;
            Ink c=fade(0xfffceacd,.82f*sat((x-sun-6)/25));
            if(i%3==1)star(x,9+(i*5)%7,2,c);
            else dot(x,9+(i*17)%8,.69f,c);
        }
        Path back;
        back.AddBezier(0,23,51,8,75,13,103,17);
        back.AddBezier(103,17,167,32,213,10,227,16);
        back.AddBezier(227,16,245,24,253,9,275,13);
        back.AddLine(275,13,275,42);back.AddLine(275,42,0,42);back.CloseFigure();
        fill(back,0x77523262);
        dot(sun,18,7.8f,beam);
        Path bay;box(bay,0,21,W,20,1);
        grad(bay,F(0,21),F(0,39),0xff946084,night);
        for(int i=0;i<4;i++){
            float w=9.f-2*i;
            line(sun-w,22+2.35f*i,sun+w,22+2.35f*i,fade(beam,1-i*.17f),1.18f);
        }
        Path front;
        front.AddBezier(0,9,97,5,102,42,184,30);
        front.AddBezier(184,30,243,20,238,32,275,17);
        front.AddLine(275,17,275,40);front.AddLine(275,40,0,40);front.CloseFigure();
        fill(front,0xff36233f);
        haze(62,98,0xff2b1f35,0x002b1f35);
        if(d.hover>0)haze(192,215,0x002b1f35,fade(0xff2b1f35,d.hover));
        g.Restore(s);
        text(label(),23,20,11,warm,true,true);
        clock(59,20,16.4f,ivory);
        controls(ivory,warm,0xff311f36);
        (void)rev;
    }
    // Prune / Tide. One coordinate drives both the sun and the reflected
    // progress line. Revealing commands never changes the clock or its scale.
    void tideMark(float x,float y,Ink tip,Ink base,float size) {
        auto m=g.Save();
        g.TranslateTransform(x,y);g.ScaleTransform(size,size);
        Path curl;
        curl.AddBezier(-6.f,-3.7f,-5.4f,8.f,6.4f,8.8f,6.4f,-.4f);
        curl.AddBezier(6.4f,-.4f,6.5f,-4.5f,.1f,-3.9f,1.3f,.3f);
        curl.AddBezier(1.3f,.3f,2.5f,-1.f,3.7f,-.7f,3.5f,.55f);
        curl.AddBezier(3.5f,.55f,2.4f,4.5f,-3.f,1.f,-6.f,-3.7f);
        fill(curl,base);
        petal(-1.6f,-1.3f,8.f,5.1f,-52,tip);
        g.Restore(m);
    }
    void daybreak(){
        const bool done=d.state==3,rest=d.rest;
        const float reveal=done?0.f:d.hover;
        const float a=100,b=252;
        float f=frac(),x=a+(b-a)*f;
        Ink accent=mix(rest?0xff8dddc7:0xffffa286,0xffc5b7d8,d.pause);
        Ink paper=mix(rest?0xffd6fff0:0xffffedbd,0xffe7e2fd,d.pause);
        Ink ink=0xff291e35;
        Ink top=mix(rest?0xff356679:0xff994564,0xff564867,d.pause);
        Ink horizon=mix(rest?0xff8ed6c1:0xffffad7d,0xff9787a8,d.pause);
        Path hull;box(hull,3,3,262,34,12);
        auto saved=g.Save();g.SetClip(&hull);
        grad(hull,F(0,2),F(0,24),top,horizon);
        auto veil=[&](float start,float end,Ink c,Ink e){
            LinearGradientBrush br(F(0,0),F(W,0),Color(c),Color(e));
            float stop[]={0,start/W,end/W,1};
            Color colors[]={Color(c),Color(c),Color(e),Color(e)};
            br.SetInterpolationColors(colors,stop,4);
            g.FillRectangle(&br,0.f,0.f,W,H);
        };
        // Material of the unelapsed portion. The two painted coastlines stay
        // attached to the desktop even as their colour changes with time.
        veil(x-13,std::min(W-1,x+26),0x00281f45,0xff30274d);
        for(int i=0;i<13;i++){
            float sx=101+i*12.6f;
            float lit=sat((sx-x-6)/20);
            float y=7.5f+(i*13)%8;
            if(i==2||i==7||i==11)star(sx,y,1.95f,fade(0xffffdeb6,lit));
            else dot(sx,y,i%3==0?.72f:.49f,fade(0xffffecdc,lit*.89f));
        }
        // Strands of high cloud, with a single upward taper.
        for(int j=0;j<4;j++){
            float xx=103+j*34,y=10+(j*7)%6;
            Ink cloud=fade(paper,.38f*sat((x-xx-14)/36));
            line(xx,y,xx+10+3*(j%2),y,cloud,.78f);
            line(xx+8,y-1.8f,xx+13,y-1.8f,cloud,.54f);
        }
        Path ridge;
        ridge.AddBezier(48,10,94,8,103,19,125,19);
        ridge.AddBezier(125,19,151,20,157,13,175,17);
        ridge.AddBezier(175,17,210,25,229,13,238,14);
        ridge.AddBezier(238,14,246,15,254,18,270,11);
        ridge.AddLine(270,11,270,35);ridge.AddLine(270,35,48,35);ridge.CloseFigure();
        fill(ridge,rest?0x60403663:0x66533261);
        Path headland;
        headland.AddBezier(66,15,105,11,130,28,180,20);
        headland.AddBezier(180,20,213,14,234,27,269,14);
        headland.AddLine(269,14,269,38);headland.AddLine(269,38,66,38);headland.CloseFigure();
        fill(headland,0x6d4d3058);
        float lift=done?d.finish:0;
        float sy=17.7f-lift*3;
        dot(x,sy,9,fade(paper,.11f));
        dot(x,sy,6.85f,paper);
        Path sea;box(sea,0,21,W,22,1);
        grad(sea,F(0,21),F(0,37),rest?0xff57738d:0xff915275,0xff3c284b);
        veil(x-5,std::min(x+22,267.f),0x002d2349,0xcf382844);
        line(a,21.6f,b,21.6f,0x64fff7e8,.77f);
        if(x>a+.1f)line(a,21.6f,x,21.6f,paper,1.18f);
        for(int i=1;i<4;i++){
            float at=a+(b-a)*i*.25f;
            if(std::abs(at-x)>9)line(at,20.4f,at,22.8f,fade(at<x?paper:ivory,.69f),.82f);
        }
        for(int i=0;i<4;i++){
            float hw=7.9f-i*1.86f,offset=i%2?-1.18f:.62f,y=23.6f+i*2.2f;
            line(x-hw+offset,y,x+hw+offset,y,fade(paper,.94f-i*.18f),1.04f);
        }
        // Plum-coloured foreground, curling back into the horizon.
        Path shore;
        shore.AddBezier(0,7,88,10,82,36,159,31);
        shore.AddBezier(159,31,200,28,213,38,272,26);
        shore.AddLine(272,26,272,43);shore.AddLine(272,43,0,43);shore.CloseFigure();
        fill(shore,0xfa30213c);
        veil(70,101,ink,0x00291e35);
        Path cove;
        cove.AddBezier(0,0,111,-6,56,34,141,38);
        cove.AddLine(141,38,0,41);cove.CloseFigure();
        fill(cove,ink);
        if(done){
            float glow=std::sin(3.14159265f*lift);
            star(x-13,13,3.7f*glow,fade(paper,glow));
            star(x-6,7.5f,2.4f*glow,fade(paper,glow));
            tideMark(x,sy,fade(ink,lift),fade(ink,lift),.72f);
        }
        if(reveal>0)veil(111,160,0x00291e35,fade(ink,reveal*.99f));
        g.Restore(saved);
        stroke(hull,0x507e586c,.75f);
        tideMark(16,20,paper,accent,1.02f);
        if(done){
            text(d.text,54,20,12,ivory,true,true);
        } else {
            text(label(),38,20,10.8f,accent,true,true);
            clock(71.4f,20,15.45f,ivory);
            if(reveal>0){
                if(!rest)text(d.captions.en()?L"Round "+std::to_wstring(d.round):L"第 "+std::to_wstring(d.round)+L" 轮",145,20,10.2f,fade(ivory,reveal),true);
                text(std::to_wstring(int(100*d.fraction))+L"%",187,20,11.5f,fade(0xffffdfc8,reveal));
                line(205,14,205,26,fade(0x5affdfdd,reveal));
            }
            controls(ivory,accent,ink);
        }
    }
    void tray() {
        if(d.hover<=0||d.state==3)return;
        auto s=g.Save();
        g.SetClip(RectF(207,4,58*d.hover,32));
        tile(209,7,54,26,13,fade(0xf9302737,d.hover));
        controls(0xfffaf6f4,0xfff7ac9b,0xff342432);g.Restore(s);
    }
    void wash() {
        float edge=4+202*frac();
        const Ink base=0xff36293d;
        const Ink active=mix(d.rest?0xffa7d3c6:0xffeba89e,0xffc8becd,d.pause);
        Path hull;box(hull,4,7,202,26,13);
        fill(hull,0xf8f6f3ef);
        auto s=g.Save();g.SetClip(&hull);
        Path fillArea;
        fillArea.AddLine(-5.f,0.f,edge+3,0.f);
        fillArea.AddBezier(edge+3,0.f,edge+4,24.f,edge-6,13.f,edge-2, 40.f);
        fillArea.AddLine(edge-2,40.f,-5.f,40.f);fillArea.CloseFigure();
        fill(fillArea,active);
        g.Restore(s);
        stroke(hull,0x453d3046,.65f);
        clock(105,20,14.2f,base);
        if(d.state==2)for(int i:{-1,1})tile(74+2*i,16.5f,1.6f,7,.8f,base);
        tray();
    }
    void linear() {
        const Ink base=0xf32b2331, paper=0xfffff8ef;
        const Ink active=mix(d.rest?0xffa6d6c9:0xffffac9a,0xffbbb2c0,d.pause);
        Path hull;box(hull,4,6,202,28,14);
        fill(hull,base);stroke(hull,0x557f7285,.6f);
        clock(35,20,14.5f,paper);
        tile(62,16.5f,131,7,3.5f,0x38fff3ed);
        tile(62,16.5f,131*frac(),7,3.5f,active);
        if(d.state==2)for(int i:{-1,1})tile(56+1.5f*i,17,1.2f,6,.6f,active);
        tray();
    }
    // Shipping layout. The diagonal is the single cut in Prune's skin,
    // rounded into a shallow curve. No handle, outline or animated texture.
    void minimal(){
        if(d.style==7){wash();return;}
        if(d.style==8){linear();return;}
        if(d.shift>0) g.TranslateTransform(d.shift,0);
        const bool zy=d.stopwatch;
        const Ink surface=zy?0xfafac0c6:0xf52a2330,paper=zy?0xff50243e:0xfffaf6f4;
        Ink coral=zy?mix(0xffab4266,0xff875b72,d.pause):
                     mix(d.rest?0xffa5d9cc:0xfff2a497,0xffb9afc0,d.pause);
        bool done=d.state==3;
        float progress=frac();
        Path hull;box(hull,4,7,202,26,13);
        fill(hull,surface);
        // The edge has a restrained specular response even on dark wallpaper.
        stroke(hull,zy?0x3565344c:0x33ded4df,.68f);
        constexpr float em=14.45f;
        clock(34,20,em,paper);
        const float extra=zy&&d.text.size()>=8?em*(.281f+.585f*(d.text.size()-6)):0.f;
        const float start=63+extra,end=194;
        auto s=g.Save();
        Path runway;box(runway,start,16,end-start,8,4);
        g.SetClip(&runway);
        fill(runway,zy?0x346d2547:0x35eee8ed);
        if(progress>0) {
            float edge=start+progress*(end-start);
            float lean=std::min(1.f,std::min(edge-start,end-edge)*.16f);
            float gap=lean*2;
            Path part;
            float trail=d.seam<0?start+(edge-start-4)*d.seam*d.seam:58.f;
            part.AddLine(trail,16.f,edge-2.25f*lean,16.f);
            part.AddBezier(edge-2.25f*lean,16.f,edge+1.7f*lean,17.f,
                           edge-1.7f*lean,23.f,edge+2.25f*lean,24.f);
            part.AddLine(edge+2.25f*lean,24.f,trail,24.f);part.CloseFigure();
            auto margin=g.Save();g.TranslateTransform(gap,0);fill(part,zy?0xfffac0c6:0xff312934);g.Restore(margin);
            grad(part,F(0,15),F(0,25),mix(coral,zy?0xffffebea:paper,.1f),coral);
        }
        if(d.seam!=0){
            float k=std::abs(d.seam);
            float x=d.seam<0?end-4:start+4;
            tile(x-3,17,6,6,3,fade(0xfffff3d8,k));
        }
        g.Restore(s);
        if(d.force>.001f){
            float x=d.touch,y=31.5f,spread=5+6*d.force;
            auto color=fade(zy?0xff924760:coral,.9f*d.force);
            // A small pair of traveling strokes. Nothing changes the time
            // fill, the digits or the input bounds.
            line(x-spread,y,x-2,y+2*d.force,color,1.4f);
            line(x+2,y+2*d.force,x+spread,y,color,1.4f);
            tile(x-1.75f,y-1+2*d.force,3.5f,3.5f,1.75f,color);
        }
        if(d.pause>.005f){
            // A stationary pause mark fits in the existing typographic gap.
            for(float xx:{55.f,58.3f})tile(xx+extra,16.8f,1.55f,6.4f,.77f,fade(coral,d.pause));
        }
        if(done) {
            float q=sat(d.finish*1.45f);
            if(q>0)line(122,19.8f,122+2.1f*q,19.8f+2.1f*q,0xff39283b,1.2f);
            if(q>.43f)line(124.1f,21.9f,124.1f+4.3f*(q-.43f)/.57f,21.9f-4.3f*(q-.43f)/.57f,0xff39283b,1.2f);
            return;
        }
        if(d.hover<=0)return;
        auto state=g.Save();
        g.SetClip(RectF(207,5,58*d.hover,30));
        tile(209,7,54,26,13,fade(surface,d.hover));
        for(int i=1;i<=2;i++){
            float x=i==1?222:249;
            Ink c=fade(paper,d.hover);
            if(d.hot==i) {
                dot(x,20,d.pressed==i?8.75f:10.f,fade(zy?0x90fff4ee:0x33fff4ee,d.hover));
                c=fade(i==1?coral:paper,d.hover);
            }
            if(i==2){
                line(x-3,17,x+3,23,c,1.45f);line(x-3,23,x+3,17,c,1.45f);
            }else if(d.state==2){
                Path tri;F pts[]={{x-2.8f,15.5f},{x+4.5f,20},{x-2.8f,24.5f}};
                tri.AddPolygon(pts,3);fill(tri,c);
            }else for(float u:{x-2.1f,x+2.1f})tile(u-1,15.8f,2,8.4f,1,c);
        }
        g.Restore(state);
    }
    void draw(){
        switch(d.style){
        case 0:hud();break;
        case 1:ticks();break;
        case 2:sprig();break;
        case 3:dusk();break;
        case 4:tide(4);break;
        case 5:panorama(5);break;
        case 6:daybreak();break;
        default:minimal();break;
        }
    }
};
}
std::vector<uint32_t> drawFocus(int w,int h,const Dial& d,float /*time*/,float unfold){
    const int ss=h<56?3:2;
    int width=w*ss,height=h*ss;
    std::vector<uint32_t> pixels(width*height),output(w*h);
    {
        Bitmap image(width,height,width*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(pixels.data()));
        Graphics g(&image);g.Clear(Color(0,0,0,0));
        g.ScaleTransform(width/W,height/H);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        Art{g,d,unfold}.draw();
        g.Flush(FlushIntentionSync);
    }
    for(int y=0;y<h;y++)for(int x=0;x<w;x++) {
        unsigned a=0,b=0;
        for(int j=0;j<ss;j++)for(int i=0;i<ss;i++){
            const uint32_t c=pixels[(y*ss+j)*width+x*ss+i];
            a+=c&0xff00ff;b+=(c>>8)&0xff00ff;
        }
        unsigned tot=ss*ss;
        auto mean=[=](unsigned c){return (((c&65535)+tot/2)/tot)|((((c>>16)+tot/2)/tot)<<16);};
        output[y*w+x]=mean(a)|(mean(b)<<8);
    }
    return output;
}
} // namespace prune
