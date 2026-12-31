#pragma once
#include "side_nest.h"
#include "ui_language.h"
#include "menu_motion.h"

namespace prune::world {
// Room-space pointer input and physical-pixel text meet here. The 3-D scene
// can run at reduced resolution without ever downsampling a menu glyph.
struct NestMenu {
    enum Target { Outside=-1,Paper,Configure,Stow,Close,Smaller,Larger,
                  Never,Sometimes,Often,Frequent,Power,Normal,Fine,Full,Language,Count };
    static constexpr float smallW=238,smallH=94,panelW=326,panelH=260;
    static constexpr float start=116,span=190,row0=86,pitch=47;
    struct Layout {
        float scale,x,y;
        float cx,cy;
    };
    mutable menus::Image card,pages[2],paper;
    mutable bool contentsDirty=true;
    mutable bool stale=true,cachedNight=false,cachedLeft=false;
    mutable int cachedWidth=0;
    mutable float cachedScale=0;
    ui::Caption captions;
    menus::Reveal reveal;
    menus::Track freq,quality,fullscreen,size;
    menus::Track anchorX,anchorY;
    float expand=0,hover[Count]{},weight[Count]{};
    int hot=Paper,down=Paper;
    bool shown=false,options=false;
    bool visible()const{return shown||reveal.phase>0;}
    bool moving()const{
        if(size.t<1||reveal.motion(shown))return true;
        if(!shown)return false;
        if(captions.moving()||anchorX.t<1||anchorY.t<1||expand!=(options?1:0)||freq.t<1||quality.t<1||fullscreen.t<1)return true;
        for(int i=1;i<Count;++i)
            if(hover[i]!=float(i==hot)||weight[i]!=float(i==hot&&i==down))return true;
        return false;
    }
    Layout layout(const Nest& n)const{
        const float k=std::min(n.dpi,float(n.rect.w)/(panelW+20));
        float w=n.rect.w/k,h=n.rect.h/k;
        return {k,std::clamp(anchorX.value()*w-16.f,10.f,w-smallW-10),std::clamp(anchorY.value()*h-23.f,10.f,h-smallH-10),
                (w-panelW)*.5f,(h-panelH)*.5f};
    }
    void clearPointer(){down=hot=Paper;}
    void values(const Settings& o,bool snap=false){
        size.set(float(o.width),snap&&size.t>=1);
        freq.set(float(o.autoDoor?o.frequency:0),snap);
        quality.set(float(o.quality),snap);
        fullscreen.set(float(o.fullscreen),snap);
    }
    void open(float x,float y,const Settings& o){
        anchorX.set(x/W,reveal.phase==0);
        anchorY.set(y/H,reveal.phase==0);
        if(reveal.phase==0){
            captions={};contentsDirty=true;
            expand=0;
            values(o,true);
        }
        shown=true;options=false;stale=true;clearPointer();
    }
    void configure(){shown=options=true;clearPointer();}
    void hide(){shown=false;clearPointer();}
    bool tick(float dt){
        if(!moving())return false;
        dt=std::clamp(dt,0.f,.032f);
        reveal.advance(shown,dt);
        if(shown){
            if(captions.advance())stale=contentsDirty=true;
            anchorX.advance(dt);anchorY.advance(dt);
            if(expand!=(options?1:0))stale=true;
            expand=menus::step(expand,options,dt,.242f,.192f);
        }
        if(!shown){
            // Keep the pressed frame intact while dismissing. The whole
            // surface is fading and does not need new glyphs or highlights.
            if(!visible()){
                expand=0;options=false;card.reset();pages[0].reset();pages[1].reset();
                for(int i=1;i<Count;++i)hover[i]=weight[i]=0;
            }
            return true;
        }
        if(freq.t<1||quality.t<1||fullscreen.t<1)contentsDirty=stale=true;
        freq.advance(dt);quality.advance(dt);fullscreen.advance(dt);
        for(int i=1;i<Count;++i){
            if(hover[i]!=float(i==hot)||weight[i]!=float(i==hot&&i==down))contentsDirty=stale=true;
            hover[i]=menus::step(hover[i],i==hot,dt,.096f,.130f);
            weight[i]=menus::step(weight[i],i==hot&&i==down,dt,.055f,.108f);
        }
        return true;
    }
    int hit(const Nest& n,float u,float v)const{
        if(options&&expand<.80f)return Paper; // Ignore the second click of a double-click.
        auto l=layout(n);
        float x=u*n.scale/l.scale-(options?l.cx:l.x);
        float y=v*n.scale/l.scale-(options?l.cy:l.y);
        if(x<0||y<0||x>=(options?panelW:smallW)||y>=(options?panelH:smallH))return Outside;
        if(options?(x>=190&&x<270&&y>=14&&y<46):(x>=151&&x<229&&y>=11&&y<42))return Language;
        if(!options){
            if(x<5||x>=smallW-5||y<5||y>=smallH-5)return Paper;
            return y<smallH*.5f?Configure:Stow;
        }
        if(x>panelW-51&&y>9&&y<51)return Close;
        if(y<row0-20||y>row0+3*pitch+20)return Paper;
        int i=int(std::round((y-row0)/pitch));
        if(std::abs(y-row0-i*pitch)>19)return Paper;
        if(i==3&&x>=15&&x<=panelW-15)return Full;
        if(x<start||x>=start+span)return Paper;
        float t=(x-start)/span;
        if(i==0){
            if(x<start+40&&n.state->prefs.width>320)return Smaller;
            if(x>start+span-40&&n.state->prefs.width<600)return Larger;
        }
        if(i==1)return Never+std::min(3,int(t*4));
        if(i==2)return Power+std::min(2,int(t*3));
        return Paper;
    }
    void point(int id){
        hot=std::max(0,id);
        SetCursor(LoadCursorW(nullptr,hot?IDC_HAND:IDC_ARROW));
    }
    int release(int id){
        int fire=down==id?id:Paper;
        down=Paper;point(id);
        return fire;
    }
    void draw(Gdiplus::Graphics& g,const Nest& n,bool night)const;
};
} // namespace prune::world
