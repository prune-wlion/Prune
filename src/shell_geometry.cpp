#include "shell_geometry.h"
#include "shell_layout.h"
#include <oleacc.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cwchar>
#include <string_view>

namespace prune::terrain {
namespace {
using Microsoft::WRL::ComPtr;
using Node=ComPtr<IAccessible>;
bool valid(Box b){return b.right>b.left&&b.bottom>b.top;}
Box clip(Box a,Box b){
    return {std::max(a.left,b.left),std::max(a.top,b.top),
            std::min(a.right,b.right),std::min(a.bottom,b.bottom)};
}
bool close(int x,int y,int margin){return std::abs(x-y)<=margin;}
bool across(Box r,Box c,int tol){return close(r.left,c.left,tol)&&close(r.right,c.right,tol);}
bool entire(Box r,Box c,int tol){return across(r,c,tol)&&close(r.top,c.top,tol)&&close(r.bottom,c.bottom,tol);}

}

bool shellGeometryTarget(HWND root,DWORD pid,bool* editor,bool* browser){
    wchar_t cls[96]{};
    if(!GetClassNameW(root,cls,96)||lstrcmpW(cls,L"Chrome_WidgetWin_1"))return false;
    HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!h)return false;
    wchar_t image[1024]{},path[1024]{};
    DWORD n=1024;
    const bool ok=QueryFullProcessImageNameW(h,0,image,&n);
    CloseHandle(h);
    if(!ok||n<4||image[1]!=L':')return false;
    // Resolve DOS aliases locally. Never issue a shell / network lookup.
    if(wcschr(image,L'~')){
        wchar_t drive[]{image[0],L':',L'\\',0};
        if(GetDriveTypeW(drive)!=DRIVE_FIXED)return false;
        const DWORD length=GetLongPathNameW(image,path,1024);
        if(!length||length>=1024)return false;
    }
    auto leaf=wcsrchr(path[0]?path:image,L'\\');
    if(!leaf)return false;
    ++leaf;
    if(editor)*editor=!lstrcmpiW(leaf,L"Code.exe");
    if(browser)*browser=false;
    for(const auto* app:{L"msedge.exe",L"chrome.exe",L"chromium.exe",L"brave.exe",
                         L"opera.exe",L"vivaldi.exe",L"QQBrowser.exe",L"360chrome.exe",L"360chromeX.exe"}){
        if(!lstrcmpiW(leaf,app)){
            if(browser)*browser=true;
            return true;
        }
    }
    return !lstrcmpiW(leaf,L"Code.exe")||!lstrcmpiW(leaf,L"哔哩哔哩.exe")||!lstrcmpiW(leaf,L"bilibili.exe");
}

namespace {
struct Children {
    std::array<VARIANT,32> items{};
    ~Children(){for(auto& v:items)VariantClear(&v);}
};
struct Reader {
    HWND root;
    DWORD pid;
    const std::function<bool()>& live;
    ShellLayout layout;
    int tol,remaining=96;
    bool entered=false;
    VARIANT self{};
    struct Column {Box rect;Node element;};
    std::vector<Column> columns{},docks{};
    bool current()const{
        DWORD owner=0;
        return live()&&GetWindowThreadProcessId(root,&owner)&&owner==pid;
    }
    bool bounds(IAccessible* obj,Box& b){
        long x=0,y=0,w=0,h=0;
        if(!current()||obj->accLocation(&x,&y,&w,&h,self)!=S_OK)return false;
        constexpr int lim=1<<23;
        if(x<=-lim||y<=-lim||x>=lim||y>=lim||w<0||h<0||w>=lim||h>=lim)return false;
        b={int(x),int(y),int(x+w),int(y+h)};
        return true;
    }
    // Browsers host their toolbar, split view and vertical tabs *outside*
    // the web document. Enter only structural roles. Documents, toolbars,
    // tab strips, controls and foreign children are always terminal.
    bool chrome(IAccessible* obj,int level,Box parent,BrowserLayout& out,ShellSection* owner=nullptr){
        if(level>14||!current()||--remaining<0)return false;
        VARIANT v{};
        const bool state=obj->get_accState(self,&v)==S_OK&&v.vt==VT_I4;
        const bool hidden=state&&(v.lVal&(STATE_SYSTEM_INVISIBLE|STATE_SYSTEM_OFFSCREEN));
        VariantClear(&v);
        if(hidden)return true;
        if(!state||!current())return false;
        const long role=obj->get_accRole(self,&v)==S_OK&&v.vt==VT_I4?v.lVal:0;
        VariantClear(&v);
        Box r{};
        if(!role||!bounds(obj,r)){
            // An inaccessible renderer bridge masks only its own containing
            // region. It must never invalidate a verified row above it.
            out.covers.push_back(parent);
            return current();
        }
        r=clip(parent,r);
        if(!valid(r))return true;
        if(role==ROLE_SYSTEM_TOOLBAR){out.tools.push_back(r);return true;}
        if(role==ROLE_SYSTEM_PAGETABLIST){out.tabs.push_back(r);return true;}
        if(role==ROLE_SYSTEM_DOCUMENT){
            out.panels.push_back(r);
            if(owner&&!entire(r,parent,tol))owner->areas.push_back(r);
            return true;
        }
        const bool container=role==ROLE_SYSTEM_CLIENT||role==ROLE_SYSTEM_PANE||
            role==ROLE_SYSTEM_APPLICATION||role==ROLE_SYSTEM_WINDOW||role==ROLE_SYSTEM_GROUPING;
        if(!container&&role!=ROLE_SYSTEM_SEPARATOR){
            out.covers.push_back(r);
            return true;
        }
        if(!entire(r,parent,tol)){
            out.panels.push_back(r);
            if(owner)owner->areas.push_back(r);
        }
        if(!container||r.width()<12||r.height()<12)return true;
        long count=0;
        if(!current()||obj->get_accChildCount(&count)!=S_OK||count<0||count>32||count>remaining)
            return false;
        if(!count)return true;
        Children kids;long read=0;
        if(!current()||AccessibleChildren(obj,0,count,kids.items.data(),&read)!=S_OK||read!=count)return false;
        ShellSection local{r,{},{},{}};
        for(int i=0;i<count;++i){
            auto& item=kids.items[i];
            Node child;
            if(!current()||item.vt!=VT_DISPATCH||!item.pdispVal||
               FAILED(item.pdispVal->QueryInterface(IID_PPV_ARGS(&child)))||!child||
               !chrome(child.Get(),level+1,r,out,&local))return false;
        }
        if(local.areas.size()>1)out.sections.push_back(std::move(local));
        return true;
    }
    // Acquire only the outer structure first. A column is eligible for
    // bounded refinement only after neighbouring columns corroborate it.
    bool walk(IAccessible* obj,int level,bool inShell,Box region,int bandsDeep){
        if(level>20||!current()||--remaining<0)return false;
        VARIANT value{};
        HRESULT hr=obj->get_accRole(self,&value);
        const long role=hr==S_OK&&value.vt==VT_I4?value.lVal:0;
        VariantClear(&value);
        if(!role)return false;
        if(role==ROLE_SYSTEM_CLIENT&&level&&!inShell){
            // Chromium's inactive renderer bridge has no geometry (S_FALSE).
            // A missing rectangle alone is never evidence of transparency.
            VARIANT state{};
            const bool hidden=current()&&obj->get_accState(self,&state)==S_OK&&state.vt==VT_I4&&
                (state.lVal&STATE_SYSTEM_INVISIBLE);
            VariantClear(&state);
            if(hidden)return true;
        }
        bool first=false;
        if(!inShell){
            if(role==ROLE_SYSTEM_DOCUMENT){
                Box r{};
                if(!bounds(obj,r))return false;
                if(!valid(clip(r,layout.client)))return true;
                if(entered||!entire(r,layout.client,tol))return false;
                entered=first=inShell=true;
            }else{
                Box r{};
                if(!bounds(obj,r))return false;
                if(!valid(clip(r,layout.client)))return true;
                if((role!=ROLE_SYSTEM_PANE&&role!=ROLE_SYSTEM_WINDOW&&role!=ROLE_SYSTEM_CLIENT&&
                    role!=ROLE_SYSTEM_APPLICATION&&role!=ROLE_SYSTEM_GROUPING)||
                   !entire(r,layout.client,tol)){
                    layout.covers.push_back(r);
                    return true;
                }
            }
        }else{
            if(role!=ROLE_SYSTEM_GROUPING&&role!=ROLE_SYSTEM_PANE&&role!=ROLE_SYSTEM_APPLICATION){
                // A sibling can cover a structural edge, even though we never
                // request its value, name, children, selection or text.
                Box b{};
                if(!bounds(obj,b))return false;
                if(valid(clip(b,region)))layout.covers.push_back(b);
                return true;
            }
            Box b{};
            if(!bounds(obj,b))return false;
            if(!valid(clip(b,region)))return true;
            if(!entire(b,region,tol)){
                const auto c=layout.client;
                if(!bandsDeep&&across(b,c,tol)&&b.height()>=.57*c.height()&&
                   b.top>=c.top-tol&&b.bottom<=c.bottom+tol){
                    layout.bands.push_back(b);region=b;++bandsDeep;
                }else{
                    if(!bandsDeep){
                        layout.bands.push_back(b);
                        if(docks.size()<4&&b.height()>.52*c.height()&&b.width()<.64*c.width()&&
                           (b.left<c.left+12*tol||b.right>c.right-12*tol))
                            docks.push_back({b,Node(obj)});
                    }
                    else {
                        layout.columns.push_back(b);
                        if(columns.size()<16&&b.width()>=56&&b.width()<region.width()-tol&&
                           close(b.top,region.top,tol)&&close(b.bottom,region.bottom,tol))
                            columns.push_back({b,Node(obj)});
                    }
                    return true;
                }
            }
        }
        long n=0;
        if(!current()||FAILED(obj->get_accChildCount(&n))||n<0||n>32||n>remaining)return false;
        if(first&&n!=1)return false;
        if(!n)return true;
        Children kids;long read=0;
        if(!current()||AccessibleChildren(obj,0,n,kids.items.data(),&read)!=S_OK||read!=n)return false;
        for(int i=0;i<n;++i){
            auto& v=kids.items[i];
            if(v.vt==VT_I4)return false;
            Node child;
            if(v.vt!=VT_DISPATCH||!v.pdispVal||!current()||
               FAILED(v.pdispVal->QueryInterface(IID_PPV_ARGS(&child)))||!child||
               !walk(child.Get(),level+1,inShell,region,bandsDeep))return false;
        }
        return true;
    }
    // Hit only the margins of a corroborated editor side dock. The hit must
    // itself be a structural group. Never query the descendants, parent,
    // name, value or text of a hit (including a text or edit element).
    Box margin(IAccessible* host,int x,int y){
        if(!current()||--remaining<0)return {};
        VARIANT result{};
        Node pane;
        if(host->accHitTest(x,y,&result)==S_OK&&result.vt==VT_DISPATCH&&result.pdispVal&&current())
            result.pdispVal->QueryInterface(IID_PPV_ARGS(&pane));
        VariantClear(&result);
        if(!pane||!current())return {};
        VARIANT role{};
        const bool group=pane->get_accRole(self,&role)==S_OK&&role.vt==VT_I4&&
                         (role.lVal==ROLE_SYSTEM_GROUPING||role.lVal==ROLE_SYSTEM_PANE);
        VariantClear(&role);
        Box b{};
        if(!group||!bounds(pane.Get(),b)||x<b.left||x>=b.right||y<b.top||y>=b.bottom)return {};
        return b;
    }
    // A layout host may contain several coextensive wrappers (one for
    // sashes, one for panels). Never walk into a smaller region, toolbox,
    // document, editor, list or item. Unknown siblings can only obstruct.
    bool layer(IAccessible* obj,ShellSection& s,int depth,const std::function<bool()>& optional){
        auto ready=[&]{return (!optional||optional())&&current();};
        long n=0;
        if(!ready()||obj->get_accChildCount(&n)!=S_OK||n<0||n>24||n>remaining)return false;
        if(!n)return true;
        Children kids;long read=0;
        if(!ready()||AccessibleChildren(obj,0,n,kids.items.data(),&read)!=S_OK||read!=n)return false;
        for(int i=0;i<n;++i){
            auto& v=kids.items[i];
            Node child;
            if(--remaining<0||!ready()||v.vt!=VT_DISPATCH||!v.pdispVal||
               FAILED(v.pdispVal->QueryInterface(IID_PPV_ARGS(&child)))||!child)return false;
            VARIANT role{};
            auto hr=child->get_accRole(self,&role);
            const long kind=hr==S_OK&&role.vt==VT_I4?role.lVal:0;
            VariantClear(&role);
            Box b{};
            if(!kind||!ready())return false;
            if(!bounds(child.Get(),b)){
                // A disabled secondary action strip may have no location.
                // Only an explicit hidden/offscreen flag proves it harmless.
                VARIANT state{};
                bool hidden=ready()&&child->get_accState(self,&state)==S_OK&&state.vt==VT_I4&&
                    (state.lVal&(STATE_SYSTEM_INVISIBLE|STATE_SYSTEM_OFFSCREEN));
                VariantClear(&state);
                if(hidden)continue;
                return false;
            }
            if(!valid(clip(b,s.parent)))continue;
            if(kind==ROLE_SYSTEM_GROUPING||kind==ROLE_SYSTEM_PANE){
                if(entire(b,s.parent,tol)){
                    if(depth>=4||n>6||!layer(child.Get(),s,depth+1,optional))return false;
                }else s.areas.push_back(b);
            }else if(kind==ROLE_SYSTEM_TOOLBAR||kind==ROLE_SYSTEM_PAGETABLIST)s.tools.push_back(b);
            else s.covers.push_back(b);
        }
        return true;
    }
};
}

Box dockRail(Box host,Box left,Box right,int dpi){
    const double scale=std::clamp(dpi/96.,.75,4.);
    const auto insetL=left.left-host.left,insetR=host.right-left.right;
    const int gap=host.bottom-left.bottom;
    if(!valid(host)||!valid(left)||!entire(left,right,0)||left.width()<.78*host.width()||
       left.width()<135*scale||left.height()<37*scale||left.height()>.49*host.height()||
       left.top<host.top+.43*host.height()||insetL<2*scale||insetR<2*scale||
       insetL>20*scale||insetR>20*scale||std::abs(insetL-insetR)>3*scale||
       gap<2*scale||gap>52*scale)return {};
    return {left.left,left.top,left.right,left.top+1};
}

// A measured boundary has two sides even when the app reports no explicit
// splitter. Use the actual sash where present. Otherwise the half-open
// terrain representation needs one pixel at the shared coordinate.
void sectionParts(const ShellSection& s,int dpi,Window prefix,std::vector<InteriorPart>& out){
    const auto c=s.parent;
    const double scale=std::clamp(dpi/96.,.75,4.);
    const int tol=std::clamp(int(std::ceil(scale*2)),2,6);
    if(!valid(c)||s.areas.empty()||s.areas.size()+s.tools.size()>96||s.covers.size()>192)return;
    unsigned serial=0;
    auto emit=[&](Box seam,const Box* a,const Box* b,bool vertical,bool heading){
        std::vector<Box> masks;
        auto cover=[&](Box other){
            // A junction is visible only if both faces are visible. A
            // sibling ending exactly at the contact can hide its first
            // pixel, even when the provider models the line as zero-width.
            if(!heading){
                if(vertical&&other.right==seam.left)++other.right;
                if(!vertical&&other.bottom==seam.top)++other.bottom;
            }
            const auto cut=clip(other,seam);
            if(valid(cut))masks.push_back(cut);
        };
        // A thin, full-span sash at exactly this seam is part of its
        // geometry. A floating widget or another pane always masks it.
        const Box* sash=nullptr;
        if(!heading)for(auto& r:s.areas){
            if(&r==a||&r==b||!valid(r))continue;
            if(vertical?(r.width()<=9*scale&&close(r.top,seam.top,tol)&&close(r.bottom,seam.bottom,tol)&&
                         r.left<=seam.left+tol&&r.right>=seam.left-tol):
                        (r.height()<=9*scale&&across(r,seam,tol)&&r.top<=seam.top+tol&&r.bottom>=seam.top-tol)){
                if(sash)return;
                sash=&r;
            }
        }
        if(sash)seam=clip(*sash,c);
        if(!valid(seam))return;
        for(const auto& r:s.areas)if(&r!=a && &r!=b && &r!=sash)cover(r);
        for(auto r:s.tools)if(!heading||!close(r.bottom,seam.top,tol))cover(r);
        for(auto r:s.covers){
            // A renderer host can also be reported at the application
            // root. Its upper edge is the very same verified panel edge.
            // A one-pixel displacement invalidates that equivalence.
            if(heading&&a&&entire(r,*a,0))continue;
            cover(r);
        }
        if(masks.size()>32||std::any_of(masks.begin(),masks.end(),[&](Box m){return entire(m,seam,0);}))return;
        if(serial<63)out.push_back({prefix|(++serial),InteriorKind::Seam,seam,false,std::move(masks)});
    };
    // Inspect both axes in the same local coordinates. A T-junction can
    // terminate on a sibling, never in empty space. For a nested split,
    // every transverse endpoint needs a parent edge or a measured abutter.
    for(bool vertical:{false,true}){
        auto axes=[&](Box r){return vertical?Box{r.top,r.left,r.bottom,r.right}:r;};
        const auto p=axes(c);
        const auto minimum=(vertical?28:20)*scale;
        auto inside=[&](Box r){
            return valid(r)&&r.left>=p.left-tol&&r.right<=p.right+tol&&
                   r.top>=p.top-tol&&r.bottom<=p.bottom+tol&&r.height()>=minimum;
        };
        for(auto& first:s.areas)for(auto& second:s.areas){
            const Box a=axes(first),b=axes(second);
            if(!inside(a)||!inside(b)||b.top<a.bottom-tol||b.top>a.bottom+9*scale)continue;
            const int lo=std::max({a.left,b.left,p.left}),hi=std::min({a.right,b.right,p.right});
            if(hi-lo<56*scale)continue;
            const bool full=across(a,p,tol)&&across(b,p,tol);
            bool left=close(lo,p.left,tol),right=close(hi,p.right,tol);
            bool joined=close(a.bottom,b.top,tol),larger=b.bottom-a.top>=.55*p.height();
            bool repeat=false;
            for(const auto& other:s.areas){
                if(&other==&first||&other==&second)continue;
                const Box r=axes(other);
                if(!valid(r))continue;
                if(close(r.left,lo,tol)&&close(r.right,hi,tol)&&r.height()<=9*scale&&
                   close(r.top,a.bottom,tol)&&close(r.bottom,b.top,tol))joined=true;
                if(!inside(r))continue;
                if(r.top<=b.top+tol&&r.bottom>=a.bottom-tol&&r.width()>=28*scale){
                    left|=close(r.right,lo,tol);
                    right|=close(r.left,hi,tol);
                }
                if(!across(r,a,tol)||!across(r,b,tol))continue;
                if(close(a.height(),b.height(),tol)&&close(b.height(),r.height(),tol)&&
                   (close(a.top,r.bottom,tol)||close(b.bottom,r.top,tol)))repeat=true;
                // Three or more stacked groups can each be smaller than
                // half a column. Require an actual third face completing
                // the chain, not a guessed row height.
                if((close(a.top,r.bottom,tol)&&close(r.top,p.top,tol))||
                   (close(b.bottom,r.top,tol)&&close(r.bottom,p.bottom,tol)))larger=true;
            }
            if(!joined||!larger||repeat||!left||!right)continue;
            if(!full&&(!close(a.top,p.top,tol)||!close(b.bottom,p.bottom,tol)))continue;
            emit(axes({lo,b.top,hi,b.top+1}),&first,&second,vertical,false);
        }
    }
    // A measured toolbar/tab strip must span the panel or have a
    // disjoint aligned peer above a panel reaching the opposite end.
    const int inset=int(std::ceil(8*scale));
    for(auto& body:s.areas){
        if(!across(body,c,inset)||!close(body.bottom,c.bottom,inset)||body.height()<.56*c.height()||
           body.top-c.top<16*scale||body.top-c.top>86*scale)continue;
        auto header=[&](Box r){
            return close(r.top,c.top,tol)&&close(r.bottom,body.top,tol)&&r.width()>=24*scale&&
                   r.left>=c.left-tol&&r.right<=c.right+tol;
        };
        for(auto& tool:s.tools){
            if(!header(tool))continue;
            auto peer=[&](const Box& r){
                return &r!=&tool&&header(r)&&(r.right<=tool.left+tol||tool.right<=r.left+tol)&&
                       r.width()+tool.width()>=.42*c.width();
            };
            const auto other=std::find_if(s.areas.begin(),s.areas.end(),peer);
            if(!across(tool,body,tol)&&other==s.areas.end()&&!std::any_of(s.tools.begin(),s.tools.end(),peer))continue;
            emit({std::max(body.left,c.left),body.top,std::min(body.right,c.right),body.top+1},
                 &body,other==s.areas.end()?nullptr:&*other,false,true);
            break;
        }
    }
}

bool shellParts(const ShellLayout& s,int dpi,std::vector<InteriorPart>& out){
    const Box c=s.client;
    const double scale=std::clamp(dpi/96.,.75,4.);
    const int tol=std::clamp(int(std::ceil(scale*2)),2,6);
    if(c.width()<210*scale||c.height()<160*scale)return false;
    Box body{};
    for(auto b:s.bands){
        if(!across(b,c,tol)||b.height()<.57*c.height()||b.top<c.top-tol||b.bottom>c.bottom+tol)continue;
        if(valid(body)&&!entire(body,b,tol))return false;
        body=clip(b,c);
    }
    if(!valid(body)){
        // Some media layouts leave a permanent navigation strip outside
        // BOTH the header and the body. A body alone is not evidence of a
        // ledge. Require one measured joint, anchored to the opposite side.
        // Preserve the measured inset. Do not invent a vertical wall there.
        Box joint{},upper{},lower{};
        int best=2;
        bool ambiguous=false;
        for(auto a:s.bands){
            if(!close(a.top,c.top,tol)||a.height()<14*scale||a.height()>98*scale||
               a.width()<.72*c.width()||a.left<c.left-tol||a.right>c.right+tol)continue;
            const int inset=std::max(a.left-c.left,c.right-a.right);
            if(std::min(a.left-c.left,c.right-a.right)>tol||inset<16*scale||inset>192*scale)continue;
            for(auto b:s.bands){
                if(!across(a,b,tol)||!close(b.bottom,c.bottom,tol)||b.height()<.57*c.height()||
                   !close(a.bottom,b.top,1))continue;
                const Box edge{std::max({c.left,a.left,b.left}),b.top,
                               std::min({c.right,a.right,b.right}),b.top+1};
                if(!valid(edge)||edge.top<c.top||edge.bottom>c.bottom)continue;
                const int delta=std::abs(a.bottom-b.top);
                if(delta>best)continue;
                if(delta==best&&!entire(edge,joint,0)){ambiguous=true;continue;}
                if(delta<best)ambiguous=false;
                best=delta;
                joint=edge;upper=a;lower=b;
            }
        }
        if(ambiguous||!valid(joint))return false;
        std::vector<Box> blockers;
        // Check both contact rows. A panel that projects over the junction
        // cuts only the actually obscured interval, even when it spans the
        // whole height of the lower area.
        auto mask=[&](Box m){
            if(m.top>=joint.bottom||m.bottom<=joint.top-1)return;
            Box cut{std::max(joint.left,m.left),joint.top,std::min(joint.right,m.right),joint.bottom};
            if(valid(cut))blockers.push_back(cut);
        };
        for(auto m:s.covers)mask(m);
        for(auto m:s.columns)mask(m);
        for(auto m:s.bands)if(!entire(m,upper,tol)&&!entire(m,lower,tol))mask(m);
        if(blockers.size()>32)return false;
        std::sort(blockers.begin(),blockers.end(),[](Box a,Box b){return a.left<b.left;});
        int end=joint.left,visible=0;
        for(auto cut:blockers){
            visible=std::max(visible,cut.left-end);
            end=std::max(end,cut.right);
        }
        if(std::max(visible,joint.right-end)<24)return false;
        constexpr Window shellKey=Window(3)<<(sizeof(Window)*8-2);
        out.push_back({shellKey|3,InteriorKind::Seam,joint,false,std::move(blockers)});
        return true;
    }
    const int top=body.top-c.top,bottom=c.bottom-body.bottom;
    // A two- or three-deck title / navigation / tools area needs a
    // complete, unambiguous chain of measured rows all the way down to
    // the body. Never fill a gap or cut an enclosing rectangle into rows.
    std::vector<Box> decks;
    for(auto b:s.bands)if(across(b,c,tol)&&b.height()>=14*scale&&b.height()<=98*scale&&
            b.top>=c.top-tol&&b.bottom<=body.top+tol)
        decks.push_back(clip(b,c));
    std::sort(decks.begin(),decks.end(),[](Box a,Box b){return a.top!=b.top?a.top<b.top:a.bottom<b.bottom;});
    decks.erase(std::unique(decks.begin(),decks.end(),[](Box a,Box b){return entire(a,b,0);}),decks.end());
    bool layered=decks.size()>=2&&decks.size()<=5&&close(decks.front().top,c.top,tol)&&
                 close(decks.back().bottom,body.top,tol);
    for(std::size_t i=1;i<decks.size();++i)layered&=close(decks[i-1].bottom,decks[i].top,tol);
    bool header=false,footer=false,left=false,right=false;
    auto masks=s.covers;
    for(auto b:s.bands){
        if(entire(b,body,tol))continue;
        if(layered&&std::any_of(decks.begin(),decks.end(),[&](Box row){return entire(b,row,tol);}))continue;
        if(across(b,c,tol)&&close(b.top,c.top,tol)&&close(b.bottom,body.top,tol)){header=true;continue;}
        if(across(b,c,tol)&&close(b.bottom,c.bottom,tol)&&close(b.top,body.bottom,tol)){footer=true;continue;}
        if(!layered&&b.top>=c.top-tol&&b.bottom<=body.top+tol&&b.height()>=.25*top){
            left|=b.left<c.left+.28*c.width()&&b.right<=c.left+.5*c.width();
            right|=b.right>c.right-.28*c.width()&&b.left>=c.left+.5*c.width();
            continue;
        }
        // Matching horizontal sashes sit on top of row boundaries.
        if(across(b,c,tol)&&b.height()<=9*scale&&
           ((b.top<=body.top+tol&&b.bottom>=body.top-tol)||
            (b.top<=body.bottom+tol&&b.bottom>=body.bottom-tol)))continue;
        if(valid(clip(b,c)))masks.push_back(b);
    }
    const auto original=out.size();
    auto add=[&](unsigned ordinal,InteriorKind kind,Box r){
        std::vector<Box> blockers;
        for(auto m:masks){
            auto cut=clip(r,m);if(!valid(cut))continue;
            if(entire(r,cut,0))return;
            blockers.push_back(cut);
        }
        constexpr Window shellKey=Window(3)<<(sizeof(Window)*8-2);
        if(blockers.size()<=32)out.push_back({shellKey|ordinal,kind,r,false,std::move(blockers)});
    };
    // A real toolbar row, or two groups flanking the measured body boundary.
    // Never synthesize any boundary using a typical toolbar height or ratio.
    const bool cap=top>=14*scale&&top<=98*scale&&(header||(left&&right));
    const bool base=bottom>=12*scale&&bottom<=54*scale&&footer;
    if(!cap&&!base&&!layered)return false;

    // A seam must be corroborated by two distinct, complementary column
    // rectangles. A standalone narrow rectangle could be a scrollbar.
    std::vector<Box> columns;
    const auto bodyCovers=masks;
    bool partial=false;
    for(auto b:s.columns){
        if(!close(b.top,body.top,tol)||!close(b.bottom,body.bottom,tol)||b.left<c.left-tol||b.right>c.right+tol){
            if(valid(clip(b,body))){
                masks.push_back(b);
                partial|=b.height()>=20*scale&&b.width()>=28*scale;
            }
            continue;
        }
        if(b.width()>=28*scale&&b.width()<body.width()-tol)columns.push_back(b);
    }
    if(layered)for(unsigned i=0;i<decks.size();++i)add(4+i,InteriorKind::Toolbar,decks[i]);
    if(cap)add(1,InteriorKind::Toolbar,{body.left,c.top,body.right,body.top});
    if(base)add(2,InteriorKind::Status,{body.left,body.bottom,body.right,c.bottom});
    std::sort(columns.begin(),columns.end(),[](Box a,Box b){return a.left<b.left;});
    if(columns.size()>=2&&columns.size()<=16){
        // A gap elsewhere must not invalidate an independently verified
        // meeting of two panels. Reject ambiguous overlapping columns.
        for(std::size_t i=1;i<columns.size();++i){
            if(!close(columns[i-1].right,columns[i].left,tol))continue;
            const int left=columns[i-1].left,right=columns[i].right;
            if(!close(left,body.left,tol)&&!close(right,body.right,tol)&&
               (i==1||!close(columns[i-2].right,left,tol)))continue;
            int x=(columns[i-1].right+columns[i].left)/2;
            bool ambiguous=false;
            for(std::size_t j=0;j<columns.size();++j)if(j!=i&&j!=i-1&&
               columns[j].left<x&&columns[j].right>x)ambiguous=true;
            if(ambiguous)continue;
            add(16+unsigned(i),InteriorKind::Separator,{x,body.top,x+1,body.bottom});
        }
        for(std::size_t i=0;i<columns.size();++i){
            const auto& column=columns[i];
            auto attached=[&](const InteriorPart& p){
                return p.kind==InteriorKind::Separator&&
                       (close(p.rect.left,column.left,tol)||close(p.rect.left,column.right,tol));
            };
            if(!std::any_of(out.begin()+original,out.end(),attached))continue;
            for(const auto& section:s.sections){
                if(!entire(section.parent,column,tol))continue;
                auto local=section;
                local.parent=clip(column,body);
                for(auto m:masks)if(valid(clip(m,column)))local.covers.push_back(m);
                constexpr Window shellKey=Window(3)<<(sizeof(Window)*8-2);
                sectionParts(local,dpi,shellKey|(Window(i+2)<<6),out);
                break;
            }
        }
    }
    // A horizontal split can be a direct sibling of an unsplit side dock,
    // with no wrapper for the main column. Retain masks for the enclosing
    // toolbar, but compare those siblings as real surfaces in their own
    // parent. Keep the original identity for already proven full columns.
    if(partial&&s.columns.size()>=2){
        std::vector<InteriorPart> extra;
        constexpr Window shellKey=Window(3)<<(sizeof(Window)*8-2);
        sectionParts({body,s.columns,{},bodyCovers},dpi,shellKey|64,extra);
        for(auto& part:extra){
            const auto b=part.rect;
            const bool same=std::any_of(out.begin()+original,out.end(),[&](const auto& p){
                return p.kind==InteriorKind::Separator&&entire(p.rect,b,tol);
            });
            if(!same)out.push_back(std::move(part));
        }
    }
    return out.size()>original;
}

bool browserParts(const BrowserLayout& layout,int dpi,std::vector<InteriorPart>& out){
    const auto c=layout.client;
    if(!valid(c)||layout.tools.empty()||layout.tools.size()+layout.panels.size()>128)return false;
    const double scale=std::clamp(dpi/96.,.75,4.);
    const int tol=std::clamp(int(std::ceil(scale*2)),2,6);
    constexpr Window key=(Window(3)<<(sizeof(Window)*8-2))|4096;
    const auto offset=out.size();
    unsigned ordinal=0;
    auto add=[&](Box r,InteriorKind kind){
        if(!valid(r)||!entire(clip(c,r),r,0)||ordinal>=63)return;
        std::vector<Box> cuts;
        auto cover=[&](Box b){
            auto m=clip(b,r);
            if(valid(m))cuts.push_back(m);
        };
        for(auto coverBox:layout.covers)cover(coverBox);
        for(auto b:layout.panels)if(b.top<r.top-tol&&b.bottom>r.bottom+tol&&!entire(clip(r,b),r,0))
            cover(b);
        if(cuts.size()>32||std::any_of(cuts.begin(),cuts.end(),[&](Box b){return entire(r,b,0);}))return;
        if(std::any_of(out.begin()+offset,out.end(),[&](const auto& p){return entire(p.rect,r,tol);}))return;
        out.push_back({key|(++ordinal),kind,r,false,std::move(cuts)});
    };
    // A toolbar meeting a separate, measured viewport has two usable
    // faces. Use the real separating strip when exposed by Chromium.
    // Never turn the page's top, a lone tab strip or the outer title
    // row into a shelf. The page is a terminal opaque rectangle.
    int bodyTop=c.bottom;
    for(auto tool:layout.tools){
        if(!entire(clip(c,tool),tool,0)||tool.height()<12*scale||tool.height()>98*scale||
           tool.width()<std::max(.45*c.width(),140*scale)||tool.top-c.top>222*scale)continue;
        if(!close(tool.left,c.left,tol)&&!close(tool.right,c.right,tol))continue;
        auto sorted=layout.panels;
        std::stable_sort(sorted.begin(),sorted.end(),[&](Box a,Box b){
            const auto da=std::abs(a.top-tool.bottom),db=std::abs(b.top-tool.bottom);
            return da!=db?da<db:a.width()>b.width();
        });
        std::vector<Box> contacts;
        for(auto body:sorted){
            if(!close(body.top,tool.bottom,tol)||body.height()<.45*c.height()||
               body.bottom<c.bottom-42*scale||body.top-c.top<22*scale)continue;
            const int x=std::max(tool.left,body.left),right=std::min(tool.right,body.right);
            if(right-x<96*scale||right-x<std::min(body.width(),tool.width())-tol)continue;
            if(std::any_of(contacts.begin(),contacts.end(),[&](Box b){
                return x<b.right&&right>b.left;
            }))continue;
            Box line{x,body.top,right,body.top+1};
            for(auto b:layout.panels){
                if(across(b,line,tol)&&b.top==line.top&&b.height()<=8*scale&&b.height()>line.height())
                    line.bottom=b.bottom;
            }
            add(line,InteriorKind::BrowserJoint);
            contacts.push_back(line);
            bodyTop=std::min(bodyTop,line.top);
        }
    }
    if(out.size()==offset)return false; // allow the generic UIA fallback
    // Keep actual upper browser toolbar contacts if they have enough
    // headroom. Ignore the tabs themselves, even in a maximized window.
    for(auto b:layout.tools){
        if(b.top-c.top<48*scale||b.height()<12*scale||b.height()>98*scale||b.bottom>bodyTop+tol||
           b.width()<std::max(.45*c.width(),140*scale))continue;
        if(close(b.bottom,bodyTop,tol))continue;
        add(b,InteriorKind::Toolbar);
    }
    for(auto b:layout.tabs){
        if(b.width()<28*scale||b.width()>.36*c.width()||b.height()<.55*c.height())continue;
        if(!close(b.left,c.left,tol)&&!close(b.right,c.right,tol))continue;
        for(auto pane:layout.panels){
            if(pane.top<bodyTop-tol||pane.bottom<c.bottom-42*scale||pane.height()<.45*c.height())continue;
            if(!close(pane.left,b.right,tol)&&!close(pane.right,b.left,tol))continue;
            const int x=close(pane.left,b.right,tol)?pane.left:b.left;
            add({x,std::max(pane.top,b.top),x+1,std::min(pane.bottom,b.bottom)},InteriorKind::Seam);
        }
    }
    // Split view, developer dock and sidebar partitions are retained only
    // when their actual layout siblings corroborate the join.
    for(auto section:layout.sections){
        if(section.parent.top<bodyTop-tol||section.parent.height()<.35*c.height())continue;
        for(auto b:layout.covers)if(valid(clip(b,section.parent)))section.covers.push_back(b);
        std::vector<InteriorPart> edges;
        sectionParts(section,dpi,64,edges);
        for(auto& part:edges){
            if(ordinal>=63||part.rect.top<bodyTop-tol)continue;
            if(std::any_of(out.begin()+offset,out.end(),[&](const auto& p){
                return entire(p.rect,part.rect,tol);
            }))continue;
            part.id=key|(++ordinal);
            out.push_back(std::move(part));
        }
    }
    return true;
}

bool collectShellGeometry(InteriorFrame& f,HWND root,const std::function<bool()>& current,
                          const std::function<bool()>& optional){
    bool editor=false,browser=false;
    if(!f.parts.empty()||!current()||!shellGeometryTarget(root,f.pid,&editor,&browser))return false;
    const int dpi=GetDpiForWindow(root);
    Reader scan{root,f.pid,current,{f.client,{},{},{}},std::clamp((dpi+47)/48,2,6)};
    scan.self.vt=VT_I4;scan.self.lVal=CHILDID_SELF;
    Node client;
    if(!scan.current()||AccessibleObjectFromWindow(root,DWORD(OBJID_CLIENT),IID_PPV_ARGS(&client))!=S_OK||!client)return false;
    if(browser){
        BrowserLayout layout{};
        layout.client=f.client;
        if(!scan.chrome(client.Get(),0,f.client,layout)||!scan.current())return false;
        // Some builds expose the viewport as a renderer HWND rather than
        // an accessible panel. Use only its outer rectangle to corroborate
        // a real toolbar. Never enumerate descendants of a renderer.
        unsigned n=0;
        for(HWND w=GetWindow(root,GW_CHILD);w;w=GetWindow(w,GW_HWNDNEXT)){
            if(!scan.current()||++n>64||GetParent(w)!=root)return false;
            if(!IsWindowVisible(w))continue;
            RECT rect{};
            wchar_t name[72]{};
            if(!GetWindowRect(w,&rect)||!GetClassNameW(w,name,72))return false;
            Box r=clip(f.client,{rect.left,rect.top,rect.right,rect.bottom});
            if(!valid(r))continue;
            DWORD owner=0;
            if(!GetWindowThreadProcessId(w,&owner))return false;
            if(owner==f.pid&&!lstrcmpW(name,L"Chrome_RenderWidgetHostHWND")){
                layout.panels.push_back(r);
                continue;
            }
            constexpr auto flags=WS_EX_TRANSPARENT|WS_EX_LAYERED;
            if(GetAncestor(w,GA_ROOT)==root&&!lstrcmpW(name,L"Intermediate D3D Window")&&
               (GetWindowLongW(w,GWL_EXSTYLE)&flags)==flags&&
               (GetWindowLongW(w,GWL_STYLE)&WS_DISABLED)&&entire(r,f.client,0))continue;
            layout.covers.push_back(r);
        }
        return browserParts(layout,dpi,f.parts);
    }
    if(!scan.walk(client.Get(),0,false,f.client,0)||!scan.current()){
        f.incomplete|=scan.entered;
        return false;
    }
    if(!scan.entered)return false;
    const auto original=f.parts.size();
    if(!shellParts(scan.layout,dpi,f.parts))return false;
    // The complete outer pass always wins. Probe only columns proven to
    // share a seam, without borrowing nodes or time from the next sample.
    // Examine side docks before the often more deeply wrapped workspace.
    std::stable_sort(scan.columns.begin(),scan.columns.end(),[&](const auto& a,const auto& b){
        const auto rank=[&](const auto& col){
            if(col.rect.width()>.5*f.client.width())return 2;
            return close(col.rect.right,f.client.right,scan.tol)?0:1;
        };
        return rank(a)<rank(b);
    });
    for(const auto& col:scan.columns){
        if(scan.remaining<=0||(optional&&!optional())||!current())break;
        if(col.rect.width()<MulDiv(56,dpi,96)||!std::any_of(f.parts.begin()+original,f.parts.end(),[&](const auto& p){
            return p.kind==InteriorKind::Separator&&
                   (close(p.rect.left,col.rect.left,scan.tol)||close(p.rect.left,col.rect.right,scan.tol));
        }))continue;
        ShellSection section{col.rect,{},{},{}};
        if(scan.layer(col.element.Get(),section,0,optional)&&!section.areas.empty())
            scan.layout.sections.push_back(std::move(section));
    }
    if(!scan.layout.sections.empty()){
        f.parts.resize(original);
        if(!shellParts(scan.layout,dpi,f.parts))return false;
    }
    // A real webview can appear twice, as an attached side column's
    // content region and as a separate, exactly coincident host. Confirm
    // both and its header before admitting the lower panel's own outline.
    for(std::size_t index=0;editor&&index<scan.docks.size();++index){
        if(scan.remaining<2||!current()||(optional&&!optional()))break;
        const auto& dock=scan.docks[index];
        const auto c=dock.rect;
        if(std::count_if(scan.docks.begin(),scan.docks.end(),[&](const auto& d){
            return valid(clip(c,d.rect));
        })!=1)continue;
        bool verified=false;
        for(const auto& sec:scan.layout.sections){
            if((!close(sec.parent.right,f.client.right,scan.tol)&&
                !close(sec.parent.left,f.client.left,scan.tol))||sec.tools.empty())continue;
            for(auto area:sec.areas)if(entire(area,c,0))
                for(auto& part:f.parts)if(part.kind==InteriorKind::Seam&&part.rect.top==c.top&&
                    across(part.rect,c,scan.tol))verified=true;
        }
        if(!verified)continue;
        // DIP offsets only select query points. Neither coordinates nor
        // dimensions of the resulting platform are inferred from them.
        const auto offset=MulDiv(14,dpi,96),y=c.bottom-MulDiv(52,dpi,96);
        const auto first=scan.margin(dock.element.Get(),c.left+offset,y);
        if(!valid(first)||!current()||(optional&&!optional()))continue;
        const auto second=scan.margin(dock.element.Get(),c.right-offset,y);
        const auto line=dockRail(c,first,second,dpi);
        if(!valid(line))continue;
        auto masks=scan.layout.covers;
        for(auto b:scan.layout.bands)if(!entire(b,c,0)&&!entire(clip(b,c),c,scan.tol))masks.push_back(b);
        for(auto& sec:scan.layout.sections)for(auto b:sec.covers)if(!entire(b,c,0))masks.push_back(b);
        std::vector<Box> cuts;
        for(auto b:masks){
            auto hit=clip(line,b);
            if(valid(hit))cuts.push_back(hit);
        }
        constexpr Window shellKey=Window(3)<<(sizeof(Window)*8-2);
        if(cuts.size()<=32&&std::none_of(cuts.begin(),cuts.end(),[&](Box b){return entire(b,line,0);}))
            f.parts.push_back({shellKey|(32+index),InteriorKind::Seam,line,false,std::move(cuts)});
    }
    return true;
}
}
