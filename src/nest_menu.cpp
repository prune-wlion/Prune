#include "nest_menu.h"
#include "ui_strings.h"
#include "language_switch.h"

namespace prune::world {
namespace {
using namespace gfx;
using namespace Gdiplus;
using menus::ease;
using menus::mix;
struct Colors {
    Ink paper,ink,sub,muted,line,well,leaf,wash,press,active,on,trim,bud;
};
constexpr Colors day{
    0xfffffbf3,0xff312c33,0xff55534f,0xff938a87,0xffe5ddd1,0xfff0ece3,
    0xff3b694f,0xffe6efe2,0xffd8e6d5,0xff416c57,0xfffffff9,0xffd6c9b7,0xffc67a70
};
constexpr Colors dusk{
    0xff312d37,0xfffff6eb,0xffe3d9d5,0xffaea0aa,0xff514954,0xff453e49,
    0xffb7d9b2,0xff414d44,0xff4d5c50,0xffb3d6b1,0xff233b30,0xff665765,0xffefa49d
};
Ink blend(Ink a,Ink b,float t){
    Ink c=0xff000000;
    for(int i:{0,8,16})c|=Ink(std::lround(mix(float((a>>i)&255),float((b>>i)&255),t)))<<i;
    return c;
}
struct Art {
    const NestMenu& ui;
    const Colors& c;
    const Nest& n;
    Graphics& g;
    using M=NestMenu;
    float hover(int id)const{return ease(ui.hover[id]);}
    float push(int id)const{return ease(ui.weight[id]);}
    Ink fill(Ink base,int id)const{return blend(blend(base,c.wash,hover(id)),c.press,push(id));}
    void label(const std::wstring& t,float x,float y,float size,Ink color,bool bold=false,bool center=false,bool number=false){
        bool en=ui.captions.en();
        Font font(en&&!bold&&!number&&!en?L"Segoe UI":en||number?L"Segoe UI Semibold":L"Microsoft YaHei UI",size,
                  bold&&!number&&!en?FontStyleBold:FontStyleRegular,UnitPixel);
        StringFormat fmt(StringFormat::GenericTypographic());
        fmt.SetAlignment(center?StringAlignmentCenter:StringAlignmentNear);
        fmt.SetLineAlignment(StringAlignmentCenter);
        fmt.SetFormatFlags(StringFormatFlagsNoWrap);
        SolidBrush brush(ui.captions.tint(color));
        g.SetTextRenderingHint(TextRenderingHintAntiAlias);
        g.DrawString(prune::ui::caption(t,en),-1,&font,PointF(x,menus::baseline(g,font,y)),&fmt,&brush);
    }
    // The little sprout and rounded doorway echo the vine on the room.
    void home(float x,float y,float k){
        auto saved=g.Save();g.TranslateTransform(x,y);g.ScaleTransform(k,k);
        auto stroke=[&](float a,float b,float u,float v){line(g,a,b,u,v,1.55f,c.leaf);};
        stroke(-9,-.4f,0,-7.7f);stroke(0,-7.7f,9,-.4f);
        Pen pen(c.leaf,1.55f);
        pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        GraphicsPath p;
        p.AddLine(-7.f,0.f,-7.f,5.2f);p.AddArc(-7.f,3.8f,4.f,4.f,180.f,-90.f);
        p.AddLine(-5.f,7.8f,-2.4f,7.8f);p.AddArc(-2.4f,1.2f,4.8f,4.8f,180.f,180.f);
        p.AddLine(2.4f,3.6f,2.4f,7.8f);p.AddArc(3.f,3.8f,4.f,4.f,90.f,-90.f);
        p.AddLine(7.f,5.8f,7.f,0.f);g.DrawPath(&pen,&p);
        leaf(g,3.2f,-6.1f,4.8f,c.leaf);
        g.Restore(saved);
    }
    void dock(float x,float y){
        auto saved=g.Save();g.TranslateTransform(x,y);
        if(n.leftDock())g.ScaleTransform(-1,1);
        box(g,-8.4f,-7.3f,16.8f,14.6f,3,0,c.leaf,1.45f);
        line(g,4.2f,-6.7f,4.2f,6.7f,1.45f,c.leaf);
        float u=.8f*hover(M::Stow);
        line(g,-3+u,-3,u,0,1.6f,c.leaf);
        line(g,-3+u,3,u,0,1.6f,c.leaf);g.Restore(saved);
    }
    // The house and title never dissolve or double up. They travel with
    // the top-left corner while the second action yields to preferences.
    void heading(float t){
        menus::languageSwitch(g,mix(153,190,t),mix(13.5f,16.5f,t),mix(74,80,t),27,
            ui.captions.position,hover(M::Language),push(M::Language),c.well,c.active,c.sub,c.on);
        float dy=(1-t)*push(M::Configure);
        home(mix(27,33,t),mix(27.2f,31,t)+dy,mix(1,1.22f,t));
        if(t>0){
            float z=ease(t),x=20,y=35;
            for(int i=0;i<5;++i){
                float a=1.256637f*i;
                dot(g,x+2.55f*z*std::sin(a),y-2.55f*z*std::cos(a),1.85f*z,c.bud);
            }
            dot(g,x,y,1.45f*z,c.paper);
        }
        label(L"小屋设置",mix(48,55,t),mix(26.5f,30,t)+dy,mix(14.5f,16.5f,t),c.ink,true);
    }
    void quick(){
        for(int i:{M::Configure,M::Stow}){
            bool first=i==M::Configure;
            float y=first?26.5f:67.5f;
            box(g,6,y-19.5f,M::smallW-12,39,10,fill(c.paper,i));
            y+=push(i);
            if(!first){
                dock(27,y);label(L"收起小屋",48,y,14.5f,c.ink);
            }
            if(first){
                float x=132+1.6f*hover(i);
                line(g,x-2,y-4,x+2,y,1.5f,c.sub);
                line(g,x-2,y+4,x+2,y,1.5f,c.sub);
            }
        }
        line(g,17,47,M::smallW-17,47,.8f,c.line);
    }
    void segments(float y,const wchar_t* const* names,int count,float selection,int id){
        constexpr float x=M::start,w=M::span;
        float gap=(w-4)/count;
        box(g,x,y-17,w,34,11,c.well);
        auto labels=[&](Ink color){
            for(int i=0;i<count;++i)
                label(names[i],x+2+gap*(i+.5f),y+push(i+id)*.8f,13,color,false,true);
        };
        for(int i=0;i<count;++i)if(hover(id+i))
            box(g,x+2+i*gap,y-15,gap,30,9,fill(c.well,i+id));
        labels(c.sub);
        // A moving clip inverts the text only under the green thumb.
        // Even a rapid change from first to last keeps every label legible.
        float at=x+2+gap*selection;
        auto saved=g.Save();
        GraphicsPath pill;
        pill.AddArc(at,y-15,18.f,18.f,180.f,90.f);
        pill.AddArc(at+gap-18,y-15,18.f,18.f,270.f,90.f);
        pill.AddArc(at+gap-18,y-3,18.f,18.f,0.f,90.f);
        pill.AddArc(at,y-3,18.f,18.f,90.f,90.f);pill.CloseFigure();
        SolidBrush selected(c.active);g.FillPath(&selected,&pill);
        g.SetClip(&pill,CombineModeIntersect);labels(c.on);
        g.Restore(saved);
    }
    void settings(){
        constexpr float w=M::panelW,u=M::start,v=M::start+M::span;
        line(g,20,57,w-20,57,.8f,c.line);
        float b=w-33;
        box(g,b-15,15,30,30,15,fill(c.paper,M::Close));
        float r=4.8f-push(M::Close);
        line(g,b-r,30-r,b+r,30+r,1.6f,c.sub);
        line(g,b-r,30+r,b+r,30-r,1.6f,c.sub);
        static constexpr const wchar_t* rows[]={L"小屋大小",L"探头频率",L"动画质量",L"全屏时隐藏"};
        for(int j=0;j<4;++j)label(rows[j],21,M::row0+M::pitch*j,14,c.ink);
        float y=M::row0;
        box(g,u,y-17,M::span,34,11,c.well);
        for(int j:{M::Smaller,M::Larger}){
            bool plus=j==M::Larger;
            float mid=plus?v-20:u+20,dy=y+push(j);
            bool active=plus?n.state->prefs.width<600:n.state->prefs.width>320;
            if(active)box(g,mid-18,y-15,36,30,9,fill(c.paper,j));
            Ink tone=active?c.leaf:c.muted;
            line(g,mid-5,dy,mid+5,dy,1.65f,tone);
            if(plus)line(g,mid,dy-5,mid,dy+5,1.65f,tone);
        }
        label(std::to_wstring(int(std::lround(ui.size.value()))),u+M::span*.5f,y-.5f,15.4f,c.ink,true,true,true);
        static constexpr const wchar_t* freq[]={L"关闭",L"偶尔",L"适中",L"频繁"};
        static constexpr const wchar_t* qual[]={L"省电",L"均衡",L"细腻"};
        segments(y+M::pitch,freq,4,ui.freq.value(),M::Never);
        segments(y+2*M::pitch,qual,3,ui.quality.value(),M::Power);
        line(g,20,205,w-20,205,.8f,c.line);
        y+=3*M::pitch;
        const float t=ui.fullscreen.value(),p=push(M::Full);
        Ink track=blend(c.muted,c.active,t);
        if(hover(M::Full))box(g,v-48,y-16,52,32,16,fill(c.paper,M::Full));
        box(g,v-44,y-12,44,24,12,track);
        float center=v-32+t*20;
        dot(g,center,y+.85f,9.35f,0x31221822);
        dot(g,center,y,9.4f-.9f*p,0xfffffefa);
    }
};
}

void NestMenu::draw(Gdiplus::Graphics& root,const Nest& n,bool night)const{
    if(!reveal.phase)return;
    const auto l=layout(n);
    const float k=l.scale, t=1-std::pow(1-ease(expand),1.65f);
    const float w=mix(smallW,panelW,t),h=mix(smallH,panelH,t);
    const float x=mix(l.x,l.cx,t),y=mix(l.y,l.cy,t);
    const float pad=12;
    const int sw=int(std::ceil(k*(w+2*pad))),sh=int(std::ceil(k*(h+2*pad)));
    const auto& c=night?dusk:day;
    if(cachedNight!=night||k!=cachedScale)paper.reset();
    if(cachedNight!=night||k!=cachedScale||n.leftDock()!=cachedLeft||n.state->prefs.width!=cachedWidth){
        cachedNight=night;cachedScale=k;cachedLeft=n.leftDock();cachedWidth=n.state->prefs.width;
        contentsDirty=stale=true;
    }
    if(!card||card->w!=sw||card->h!=sh){
        card=menus::layer(sw,sh);
        stale=true;
    }
    if(stale){
        // Nine-slice the paper and the soft perimeter once per DPI/palette.
        // Stretch only flat spans, never type, corners or controls.
        const int edge=int(std::ceil(35*k)),size=2*edge+1;
        if(!paper){
            paper=menus::layer(size,size);
            Graphics g(&paper->bitmap);setup(g);g.Clear(Color(0));
            g.ScaleTransform(k,k);g.TranslateTransform(pad,pad);
            const float inner=size/k-2*pad;
            for(int j=10;j>=1;--j){
                float s=.86f*j;
                box(g,-s,3-s,inner+2*s,inner+2*s,17+s,(Ink(12-j)<<24)|0x0037252b);
            }
            box(g,0,0,inner,inner,17,c.paper,c.trim,.85f);
        }
        for(int j=0;j<sh;++j){
            const int srcY=j<edge?j:j>=sh-edge?size-sh+j:edge;
            const auto* strip=paper->data.data()+srcY*size;
            auto* dst=card->data.data()+sw*j;
            std::copy_n(strip,edge,dst);
            std::fill(dst+edge,dst+sw-edge,strip[edge]);
            std::copy_n(strip+edge+1,edge,dst+sw-edge);
        }
        if(contentsDirty){pages[0].reset();pages[1].reset();contentsDirty=false;}
        auto contents=[&](bool settings,float opacity){
            if(opacity<=0)return;
            // Cache two native-resolution text planes. Only the sheet
            // changes shape as the quick actions open into preferences.
            float a=settings?panelW:smallW,b=settings?panelH:smallH;
            auto& page=pages[settings];
            if(!page){
                page=menus::layer(int(std::ceil(k*a)),int(std::ceil(k*b)));
                Graphics sub(&page->bitmap);setup(sub);sub.Clear(Color(0));sub.ScaleTransform(k,k);
                Art art{*this,c,n,sub};
                if(settings)art.settings();else art.quick();
            }
            float z=settings?std::min(w/a,h/b):1;
            float x=pad+(settings?(w-a*z)*.5f:0),y=pad+(settings?(h-b*z)*.5f:0);
            menus::over(card->data.data(),sw,sh,page.get(),k*x,k*y,
                        opacity,z,int(std::lround((pad+5)*k)));
        };
        contents(false,1-ease(expand/.40f));
        contents(true,ease((expand-.46f)/.54f));
        Graphics title(&card->bitmap);setup(title);title.ScaleTransform(k,k);title.TranslateTransform(pad,pad);
        Art{*this,c,n,title}.heading(t);
        stale=false;
    }
    root.Flush(FlushIntentionSync);
    const float zoom=mix(mix(.92f,.96f,t),1,reveal.spread());
    float x0=std::round(k*(x-pad)),y0=std::round(k*(y-pad));
    const float u=mix(anchorX.value()*n.rect.w-x0,.5f*sw,t),v=mix(anchorY.value()*n.rect.h-y0,.5f*sh,t);
    menus::over(reinterpret_cast<DWORD*>(n.surface.pixels),n.surface.width,n.surface.height,card.get(),
                x0+u*(1-zoom),y0+v*(1-zoom),reveal.opacity(),zoom);
}
} // namespace prune::world
