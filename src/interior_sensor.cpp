#include "interior_sensor.h"
#include "shell_geometry.h"
#include "shell_layout.h"
#include <windows.h>
#include <commctrl.h>
#include "contrast_edges.h"
#include <uiautomation.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cwchar>
#include <limits>
#include <mutex>
#include <system_error>
#include <thread>

namespace prune::terrain {
namespace {
using Microsoft::WRL::ComPtr;
using Clock=std::chrono::steady_clock;
using Element=ComPtr<IUIAutomationElement>;
// Full-client layout shells do not consume a semantic level. Native
// wrappers can host several independent groups and use no provider calls.
constexpr unsigned maxDepth=5,maxWrappers=9,maxNodes=96,maxNative=160;
constexpr Window uiFlag=Window(1)<<(sizeof(Window)*8-1);
// A path of one-based sibling slots has sum <= maxNodes. Its cumulative
// sums are a strictly increasing subset. Rank that subset by size, then
// by its combinatorial index. Unlike a fixed-width bit pack, this fits
// all fourteen levels and survives unrelated branches expanding/collapsing.
constexpr Window choose(unsigned n,unsigned k){
    if(k>n)return 0;
    Window value=1;
    for(unsigned i=1;i<=k;++i)value=value*(n-i+1)/i;
    return value;
}
constexpr Window pathLimit(){
    Window size=1;
    for(unsigned i=1;i<=maxDepth+maxWrappers;++i)size+=choose(maxNodes,i);
    return size;
}
static_assert(pathLimit()<(uiFlag>>8)); // 3 category bits, 6 bits for seam serials

struct Request {
    Window root;
    DWORD pid;
    std::uint64_t generation,epoch;
    bool uia;
    Window foregroundGuard;
    bool contrast=false,motionOnly=false;
    FootWatch watch{};
    HWND handle()const{return reinterpret_cast<HWND>(root);}
};
bool foreground(Window root,Window guard){
    return !guard||(root==guard&&GetForegroundWindow()==reinterpret_cast<HWND>(guard));
}
void discard(InteriorFrame& frame){
    // Keep the request identity and cost. Neither fallback tracks nor
    // stale metadata may be reused after losing foreground ownership.
    frame.client={};
    frame.parts.clear();frame.fallback.clear();frame.covers.clear();frame.watch={};
    frame.incomplete=frame.opaque=frame.timedOut=false;
}
bool owns(HWND w,DWORD pid){
    DWORD owner=0;
    return pid&&GetWindowThreadProcessId(w,&owner)&&pid==owner;
}
bool valid(HWND w,DWORD pid){
    return w&&owns(w,pid)&&GetAncestor(w,GA_ROOT)==w&&IsWindowVisible(w)&&!IsIconic(w);
}
bool same(Box a,Box b){
    return a.left==b.left&&a.top==b.top&&a.right==b.right&&a.bottom==b.bottom;
}
bool samePixelBox(Box a,Box b){
    // UIA rounds the two physical endpoints independently. Do not extend
    // a rail beyond its ancestor or accept a genuinely clipped control.
    return std::abs(a.left-b.left)<=1&&std::abs(a.right-b.right)<=1&&
           std::abs(a.top-b.top)<=1&&std::abs(a.bottom-b.bottom)<=1;
}
Box overlap(Box a,Box b){
    return {std::max(a.left,b.left),std::max(a.top,b.top),
            std::min(a.right,b.right),std::min(a.bottom,b.bottom)};
}
bool ok(Box b){
    constexpr int limit=1<<23;
    return b.left<b.right&&b.top<b.bottom&&b.left>-limit&&b.top>-limit&&
           b.right<limit&&b.bottom<limit;
}
Box box(const RECT& r){return {int(r.left),int(r.top),int(r.right),int(r.bottom)};}
Box client(HWND w){
    RECT r{};
    if(!GetClientRect(w,&r))return {};
    SetLastError(0);
    if(!MapWindowPoints(w,nullptr,reinterpret_cast<POINT*>(&r),2)&&GetLastError())return {};
    return box(r);
}
// Compositor-only child in Chromium on Windows. It can belong to another
// process. It is never navigated, queried for content or used as a surface.
// Require the actual direct HWND, all three styles and full physical coverage.
bool backingLayer(HWND root,HWND w,Box area){
    if(!w||GetParent(w)!=root||GetAncestor(w,GA_ROOT)!=root)return false;
    constexpr auto flags=WS_EX_TRANSPARENT|WS_EX_LAYERED;
    if((GetWindowLongW(w,GWL_EXSTYLE)&flags)!=flags||
       !(GetWindowLongW(w,GWL_STYLE)&WS_DISABLED))return false;
    wchar_t cls[64]{};
    RECT r{};
    return GetClassNameW(w,cls,64)&&!lstrcmpW(cls,L"Intermediate D3D Window")&&
           GetWindowRect(w,&r)&&same(overlap(box(r),area),area);
}

// The raw HWND tree has no semantic type. Stay in known layout hosts and
// let UIA verify any custom shell's role before descending. In particular
// an edit, list or browser renderer may host HWNDs of its own.
bool nativeShell(const wchar_t* type){
    for(auto host:{L"#32770",L"MDIClient",L"SysPager"})
        if(!lstrcmpiW(type,host))return true;
    return false;
}
bool controlClass(const wchar_t* type,const wchar_t* base){
    if(!lstrcmpiW(type,base))return true;
    // WinForms registers a copy of an actual common-control class. Do not
    // match its generic Window.* host, nor an arbitrary substring.
    constexpr wchar_t prefix[]=L"WindowsForms10.";
    constexpr size_t length=sizeof(prefix)/sizeof(wchar_t)-1;
    const auto n=wcslen(base);
    return !_wcsnicmp(type,prefix,length)&&!_wcsnicmp(type+length,base,n)&&
           !_wcsnicmp(type+length+n,L".app.",5);
}
bool contentRoot(HWND root){
    // An editor HWND normally sits under a layout window. If the editor
    // itself is top level, do not even start native child enumeration.
    wchar_t type[128]{};
    if(!GetClassNameW(root,type,128))return true;
    for(auto cls:{L"EDIT",L"LISTBOX",L"COMBOBOX",WC_LISTVIEWW,WC_TREEVIEWW,
                  L"Internet Explorer_Server",L"Scintilla",L"Chrome_RenderWidgetHostHWND"})
        if(controlClass(type,cls))return true;
    return !_wcsnicmp(type,L"RichEdit",8)||!_wcsnicmp(type,L"WindowsForms10.RichEdit",23);
}

// Keep a single MTA on the worker. No provider interfaces survive an individual
// sample. COM is never initialized when the caller chooses HWND-only acquisition.
struct Automation {
    bool initialized=false;
    // Successful grant tickets only, no handles or UIA objects. Each new
    // grant and the first retry after a timeout get a longer cold-start
    // allowance. The worker still makes exactly one survey per request.
    // Cache eviction affects the next request's time budget only.
    std::array<std::uint64_t,64> warm{};
    unsigned next=0;
    std::uint64_t epoch=0;
    std::chrono::milliseconds allowance(const Request& req){
        if(epoch!=req.epoch){warm={};epoch=req.epoch;}
        if(!req.uia)return std::chrono::milliseconds(90);
        const bool known=req.generation&&std::find(warm.begin(),warm.end(),req.generation)!=warm.end();
        return std::chrono::milliseconds(known?130:175);
    }
    void completed(const Request& req,bool good){
        if(!req.uia||!req.generation)return;
        auto found=std::find(warm.begin(),warm.end(),req.generation);
        if(!good){if(found!=warm.end())*found=0;return;}
        if(found==warm.end())warm[next++%warm.size()]=req.generation;
    }
    ComPtr<IUIAutomation2> api;
    ComPtr<IUIAutomationTreeWalker> walk;
    ComPtr<IUIAutomationCacheRequest> cache;
    ~Automation(){
        cache.Reset(); walk.Reset(); api.Reset();
        if(initialized)CoUninitialize();
    }
    bool initialize(){
        if(!initialized)initialized=SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
        return initialized;
    }
    bool create(){
        if(cache)return true;
        if(!initialize())return false;
        walk.Reset();api.Reset();
        ComPtr<IUIAutomationCacheRequest> req;
        if(FAILED(CoCreateInstance(__uuidof(CUIAutomation8),nullptr,CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&api)))||
           FAILED(api->put_ConnectionTimeout(85))||FAILED(api->put_TransactionTimeout(100))||
           FAILED(api->get_RawViewWalker(&walk))||FAILED(api->CreateCacheRequest(&req))||
           FAILED(req->put_TreeScope(TreeScope_Element)))return false;
        // Live element references are needed only to step the raw walker one
        // node at a time. Never issue a subtree/FindAll request or a live getter.
        // ProcessId is solely an ownership guard, not an item identity.
        for(auto id:{UIA_ProcessIdPropertyId,UIA_NativeWindowHandlePropertyId,UIA_ControlTypePropertyId,
                     UIA_BoundingRectanglePropertyId,UIA_IsOffscreenPropertyId})
            if(FAILED(req->AddProperty(id)))return false;
        cache=std::move(req);
        return true;
    }
};
struct Node {
    Window id=0;
    unsigned pathSum=0;
    Box rect;
    bool candidate=false,descend=false,wrapperLeaf=false;
    bool grouping=false,tabs=false;
    InteriorKind kind=InteriorKind::Toolbar;
    Element element;
};
struct Sample {
    const Request& req;
    const std::atomic<std::uint64_t>& epoch;
    Automation& automation;
    InteriorFrame frame{};
    Clock::time_point start=Clock::now();
    std::chrono::milliseconds budget=automation.allowance(req);
    unsigned nativeCount=0,uiaCount=0;
    bool compositor=false,contentShell=false,layoutChanged=false;
    mutable bool lostForeground=false;
    bool ownsForeground()const{
        // Latch a loss even when the original window regains focus before
        // the provider unwinds or a second (fallback) pass is considered.
        if(!lostForeground&&!foreground(req.root,req.foregroundGuard))lostForeground=true;
        return !lostForeground;
    }
    bool current()const{
        return !frame.timedOut&&req.epoch==epoch.load()&&Clock::now()-start<budget&&
               ownsForeground()&&valid(req.handle(),req.pid);
    }
    bool provider(HRESULT hr){
        if(hr==HRESULT(UIA_E_TIMEOUT)||hr==HRESULT_FROM_WIN32(ERROR_TIMEOUT)||hr==RPC_E_TIMEOUT)
            frame.timedOut=true;
        else if(FAILED(hr))frame.incomplete=true;
        return SUCCEEDED(hr);
    }
    bool nativeChildren(HWND parent,Box clip,std::vector<Node>& children){
        unsigned siblings=0;
        for(HWND w=GetWindow(parent,GW_CHILD);w;w=GetWindow(w,GW_HWNDNEXT)){
            if(++siblings>maxNodes||++nativeCount>maxNative||!current()||GetParent(w)!=parent)return false;
            if(!IsWindowVisible(w))continue;
            RECT r{};
            if(!GetWindowRect(w,&r))return false;
            Node node;
            node.id=reinterpret_cast<Window>(w);
            node.rect=overlap(clip,box(r));
            if(!ok(node.rect))continue;
            if(parent==req.handle()&&same(clip,node.rect)&&backingLayer(parent,w,clip)){
                compositor=true;
                continue;
            }
            // A foreign child can occlude a sibling, never become a surface.
            if(owns(w,req.pid)&&GetAncestor(w,GA_ROOT)==req.handle()){
                wchar_t type[64]{};
                if(GetClassNameW(w,type,64)){
                    bool status=controlClass(type,STATUSCLASSNAMEW);
                    bool rule=false;
                    if(controlClass(type,L"STATIC")){
                        const auto style=GetWindowLongW(w,GWL_STYLE)&SS_TYPEMASK;
                        rule=(style==SS_ETCHEDHORZ&&node.rect.width()>node.rect.height())||
                             (style==SS_ETCHEDVERT&&node.rect.height()>node.rect.width());
                    }
                    node.candidate=same(node.rect,box(r))&&
                        (status||rule||controlClass(type,TOOLBARCLASSNAMEW)||
                         controlClass(type,REBARCLASSNAMEW)||controlClass(type,WC_HEADERW));
                    if(status)node.kind=InteriorKind::Status;
                    if(rule)node.kind=InteriorKind::Separator;
                    node.descend=!node.candidate&&nativeShell(type);
                }
            }
            children.push_back(std::move(node));
        }
        return true;
    }
    bool automationChildren(IUIAutomationElement* parent,Window path,unsigned prefix,unsigned level,Box clip,
                            std::vector<Node>& children){
        auto& ui=automation;
        if(!current())return false;
        Element el;
        if(!provider(ui.walk->GetFirstChildElementBuildCache(parent,ui.cache.Get(),&el)))return false;
        unsigned slot=0;
        while(el){
            if(++uiaCount>maxNodes||!current())return false;
            int pid=0;
            CONTROLTYPEID type=0;
            BOOL hidden=TRUE;
            RECT r{};
            if(FAILED(el->get_CachedProcessId(&pid))||FAILED(el->get_CachedIsOffscreen(&hidden))||
               FAILED(el->get_CachedBoundingRectangle(&r))||FAILED(el->get_CachedControlType(&type)))
                return false; // unknown sibling coverage
            Node node;
            node.rect=overlap(clip,box(r));
            // Some renderers expose an empty Document alongside a full-size
            // Pane. Both the empty and visible Document are hard stops.
            if(!hidden&&DWORD(pid)==req.pid&&samePixelBox(clip,frame.client)&&
               (type==UIA_DocumentControlTypeId||
                (type==UIA_PaneControlTypeId&&ok(node.rect)&&samePixelBox(node.rect,clip))))
                contentShell=true;
            // A raw sibling path is a hint, not a persistent UIA identifier.
            // It stays constant while a divider is being dragged.
            node.pathSum=prefix+(++slot);
            node.id=path+choose(maxNodes,level-1)+choose(node.pathSum-1,level);
            UIA_HWND layer{};
            const bool backing=!path&&!hidden&&type==UIA_PaneControlTypeId&&same(node.rect,clip)&&
                el->get_CachedNativeWindowHandle(&layer)==S_OK&&
                backingLayer(req.handle(),reinterpret_cast<HWND>(layer),clip);
            if(backing)compositor=true;
            if(!hidden&&!backing&&ok(node.rect)){
                if(DWORD(pid)==req.pid){
                    const bool whole=ok(box(r))&&samePixelBox(node.rect,box(r));
                    switch(type){
                    case UIA_StatusBarControlTypeId:node.kind=InteriorKind::Status;node.candidate=true;break;
                    case UIA_MenuControlTypeId:node.kind=InteriorKind::Popup;node.candidate=true;break;
                    case UIA_MenuBarControlTypeId:
                    case UIA_AppBarControlTypeId:
                    case UIA_HeaderControlTypeId:
                    case UIA_ToolBarControlTypeId:node.kind=InteriorKind::Toolbar;node.candidate=true;break;
                    case UIA_PaneControlTypeId:node.kind=InteriorKind::Pane;node.candidate=node.descend=true;break;
                    case UIA_SeparatorControlTypeId:node.kind=InteriorKind::Separator;node.candidate=true;break;
                    case UIA_ThumbControlTypeId:node.kind=InteriorKind::Thumb;node.candidate=true;break;
                    case UIA_TabControlTypeId:node.tabs=whole;break; // header evidence only, never read tab items
                    case UIA_GroupControlTypeId:node.descend=true;node.grouping=whole;break;
                    default:break; // never enter documents, edit fields, lists or custom content
                    }
                    node.candidate&=whole;
                }
                node.element=el;
                children.push_back(std::move(node));
            }
            Element next;
            if(!current()||!provider(ui.walk->GetNextSiblingElementBuildCache(el.Get(),ui.cache.Get(),&next)))
                return false;
            el=std::move(next);
        }
        return true;
    }
    void scan(HWND parent,IUIAutomationElement* provider,Window path,Box clip,
              const std::vector<Box>& inherited,unsigned depth,unsigned wrappers=0,unsigned pathSum=0){
        const bool native=parent!=nullptr;
        if(!current()||!ok(clip))return;
        if(native?nativeCount>=maxNative:uiaCount>=maxNodes){frame.incomplete=true;return;}
        std::vector<Node> nodes;
        const bool complete=native?nativeChildren(parent,clip,nodes):
                                   automationChildren(provider,path,pathSum,depth+wrappers,clip,nodes);
        if(!complete){
            if(!frame.timedOut)frame.incomplete=true;
            return;
        }
        // Some browser chrome uses several client-sized virtual layout
        // panes in parallel. Only a confirmed empty virtual peer exactly
        // matching the client can be ignored. Keep all HWNDs, clipped
        // peers, documents and failed lookups as occluders.
        if(compositor&&!native&&wrappers&&nodes.size()>1&&same(clip,frame.client)){
            for(auto& n:nodes){
                if(!n.candidate||!n.descend||!same(n.rect,clip)||!current()||uiaCount>=maxNodes)continue;
                UIA_HWND hwnd{};
                if(n.element->get_CachedNativeWindowHandle(&hwnd)!=S_OK||hwnd)continue;
                Element child;
                ++uiaCount;
                const auto hr=automation.walk->GetFirstChildElementBuildCache(n.element.Get(),automation.cache.Get(),&child);
                n.wrapperLeaf=this->provider(hr)&&hr==S_OK&&!child;
            }
        }
        // A split view may publish two sibling Panes without a Separator
        // control. Use only this complete group (no extra UIA requests).
        // Covers include unknown siblings, including foreign processes.
        if(!native&&nodes.size()>=2){
            ShellSection section{clip,{},{},{}};
            for(auto m:inherited)if(ok(overlap(m,clip)))section.covers.push_back(m);
            bool pane=false;
            const int dpi=int(GetDpiForWindow(req.handle()));
            auto pairedGroup=[&](Box group){
                const int tol=std::clamp((dpi+47)/48,2,6);
                return std::any_of(nodes.begin(),nodes.end(),[&](const Node& other){
                    if(!other.candidate||other.kind!=InteriorKind::Pane||other.wrapperLeaf)return false;
                    auto r=other.rect;
                    if(group.width()>=clip.width()-2&&
                       (std::abs(group.top-r.bottom)<=tol||std::abs(group.bottom-r.top)<=tol))return true;
                    return group.height()>=clip.height()-2&&
                           (std::abs(group.left-r.right)<=tol||std::abs(group.right-r.left)<=tol);
                });
            };
            for(auto& n:nodes){
                if(n.wrapperLeaf)continue;
                if(n.candidate&&n.kind==InteriorKind::Pane&&!samePixelBox(n.rect,clip)){
                    pane=true;
                    section.areas.push_back(n.rect);
                }else if(n.grouping&&!samePixelBox(n.rect,clip)&&pairedGroup(n.rect))
                    section.areas.push_back(n.rect);
                else if(n.tabs||(n.candidate&&n.kind==InteriorKind::Toolbar))section.tools.push_back(n.rect);
                else section.covers.push_back(n.rect);
            }
            // A group or tab strip never yields a stand-alone surface.
            if(pane&&(section.areas.size()>=2||!section.tools.empty())){
                // Keep pair-derived slot hints separate from UIA slots,
                // shell layouts and all direct HWND identifiers.
                constexpr Window key=Window(5)<<(sizeof(Window)*8-3);
                sectionParts(section,dpi,key|(path<<6),frame.parts);
            }
        }
        // Finish every member and mask of this sibling group before using
        // the remaining budget on deeper, optional structural refinements.
        struct Branch {const Node& child;bool wrapper;std::vector<Box> masks;};
        std::vector<Branch> nested;
        for(const auto& n:nodes){
            if(!current())return;
            if(n.wrapperLeaf)continue;
            const bool shell=!native&&n.descend&&
                samePixelBox(n.rect,clip)&&samePixelBox(clip,frame.client);
            const bool wrapper=shell&&wrappers<maxWrappers;
            const bool deeper=n.descend&&(depth<maxDepth||wrapper);
            if(shell&&!deeper)frame.incomplete=true;
            if((!n.candidate||wrapper)&&!deeper)continue;
            std::vector<Box> masks;
            for(auto m:inherited)if(ok(overlap(m,n.rect)))masks.push_back(m);
            for(const auto& sibling:nodes){
                if(&sibling==&n){
                    if(native)break;
                    continue;
                }
                // A menu is raised above the backing pane it opens on.
                // Other menus can still obscure this one. Do not walk items.
                if(n.kind==InteriorKind::Popup&&sibling.kind!=InteriorKind::Popup&&
                   same(n.rect,overlap(sibling.rect,n.rect)))continue;
                if(!sibling.wrapperLeaf&&ok(overlap(sibling.rect,n.rect)))masks.push_back(sibling.rect);
            }
            if(!native&&std::any_of(masks.begin(),masks.end(),[&](const auto& m){
                return same(n.rect,overlap(m,n.rect));
            }))continue;
            if(n.candidate&&!shell){
                auto dup=std::find_if(frame.parts.begin(),frame.parts.end(),[&](const auto& p){
                    return p.native&&same(p.rect,n.rect);
                });
                if(native||dup==frame.parts.end()){
                    frame.parts.push_back({native?n.id:(uiFlag|n.id),n.kind,n.rect,native,masks});
                    // The provider may have no HWND, or return the root for
                    // virtual children. Only an exact, direct match qualifies.
                    if(depth==1&&!wrappers){
                        UIA_HWND handle{};
                        if(!native)n.element->get_CachedNativeWindowHandle(&handle);
                        HWND w=native?reinterpret_cast<HWND>(n.id):reinterpret_cast<HWND>(handle);
                        RECT r{};
                        if(w&&owns(w,req.pid)&&GetParent(w)==req.handle()&&GetWindowRect(w,&r)){
                            const auto currentBox=box(r);
                            auto& p=frame.parts.back();
                            if(same(n.rect,currentBox))p.direct=reinterpret_cast<Window>(w);
                            else if(n.rect.width()==currentBox.width()&&n.rect.height()==currentBox.height()&&
                                    std::abs(n.rect.left-currentBox.left)<=24&&std::abs(n.rect.top-currentBox.top)<=24)
                                p.moving=reinterpret_cast<Window>(w);
                        }
                        // Direct native rails were read once during enumeration
                        // and once above. A mismatch is a resize in flight,
                        // not a new virtual rail with a different identity.
                        if(native&&!frame.parts.back().direct)layoutChanged=true;
                    }
                }
            }
            if(deeper)nested.push_back({n,wrapper,std::move(masks)});
        }
        for(const auto& branch:nested){
            if(!current())return;
            const auto& n=branch.child;
            if(native){
                auto w=reinterpret_cast<HWND>(n.id);
                if(owns(w,req.pid)&&GetAncestor(w,GA_ROOT)==req.handle()&&GetWindow(w,GW_CHILD))
                    scan(w,nullptr,0,overlap(n.rect,client(w)),branch.masks,depth+1);
            }else{
                if(Clock::now()-start>=budget-std::chrono::milliseconds(18)){
                    frame.incomplete=true;
                    return;
                }
                scan(nullptr,n.element.Get(),n.id,n.rect,branch.masks,
                     depth+!branch.wrapper,wrappers+branch.wrapper,n.pathSum);
            }
        }
    }
    InteriorFrame run(const InteriorFrame& prior){
        frame.root=req.root; frame.pid=req.pid; frame.generation=req.generation;
        frame.sampledMs=GetTickCount64();
        frame.requestedUIA=req.uia;
        size_t nativeSize=0;
        bool blockedRoot=true;
        if(current()){
            frame.client=client(req.handle());
            const bool blocked=contentRoot(req.handle());
            blockedRoot=blocked;
            if(!blocked&&!req.motionOnly)scan(req.handle(),nullptr,0,frame.client,{},1);
            else contentShell=true;
            if(current())nativeSize=frame.parts.size();
            if(!blocked&&req.uia&&ok(frame.client)&&current()){
                // A successful MSAA shell survey never needs UIA creation.
                // Reserve enough time for column seams on these two hosts
                // only. All other providers keep the original latency limit.
                bool shell=false;
                if(frame.parts.empty()&&shellGeometryTarget(req.handle(),req.pid)&&current()){
                    // Include a margin for a frame under heavy compositor load.
                    // A partial pass can lose the inner divider before the
                    // right dock. Keep the 375 ms publication deadline.
                    budget+=std::chrono::milliseconds(135);
                    if(automation.initialize()&&current()){
                        shell=collectShellGeometry(frame,req.handle(),[&]{return current();},
                            [&]{return Clock::now()-start<budget-std::chrono::milliseconds(24);});
                    }
                }
                if(!shell&&current()&&!automation.create())frame.incomplete=true;
                else if(!shell&&current()){
                    Element el;
                    int pid=0;
                    CONTROLTYPEID rootType=0;
                    if(provider(automation.api->ElementFromHandleBuildCache(
                        req.handle(),automation.cache.Get(),&el))&&el&&
                        SUCCEEDED(el->get_CachedProcessId(&pid))&&DWORD(pid)==req.pid&&
                        SUCCEEDED(el->get_CachedControlType(&rootType))){
                        if(rootType==UIA_WindowControlTypeId||rootType==UIA_PaneControlTypeId||
                           rootType==UIA_GroupControlTypeId)
                            scan(nullptr,el.Get(),0,frame.client,{},1);
                        else contentShell=true;
                    }
                    else if(!frame.timedOut)frame.incomplete=true;
                }
            }
        }
        auto elapsed=Clock::now()-start;
        frame.timedOut|=elapsed>=budget;
        const bool consistent=!layoutChanged&&req.epoch==epoch.load()&&ownsForeground()&&
                              valid(req.handle(),req.pid)&&same(frame.client,client(req.handle()));
        // An invalid survey must not masquerade as an empty client when
        // the window returns to its starting size before the reply is read.
        if(!consistent)discard(frame);
        if(frame.timedOut){
            frame.incomplete=false; // report only one failure reason
            frame.opaque=false;
            // No failed UIA provider can create a platform. The consumer
            // must recheck HWND ownership and bounds before using this.
            if(nativeSize&&frame.parts.size()>=nativeSize){
                frame.parts.resize(nativeSize);
                frame.fallback=std::move(frame.parts);
            }
            frame.parts.clear();
        }
        automation.completed(req,consistent&&!frame.timedOut&&!frame.incomplete);
        if(consistent&&contentShell&&!frame.timedOut&&!frame.incomplete){
            // Ignore the small, top-aligned caption button group when
            // describing a renderer shell. Never manufacture an edge for it.
            const auto c=frame.client;
            frame.opaque=std::all_of(frame.parts.begin(),frame.parts.end(),[&](const auto& p){
                const auto r=p.rect;
                return p.kind==InteriorKind::Pane&&r.top<=c.top+1&&
                       (r.right>=c.right-1||r.left<=c.left+1)&&
                       r.height()*10<c.height()&&r.width()*3<c.width();
            });
        }
        if(consistent&&req.contrast&&!blockedRoot&&elapsed<std::chrono::milliseconds(330)){
            auto permitted=[&]{
                return req.epoch==epoch.load()&&ownsForeground()&&valid(req.handle(),req.pid)&&
                       same(frame.client,client(req.handle()))&&Clock::now()-start<std::chrono::milliseconds(345);
            };
            // No stale pixels or COM objects cross the worker boundary.
            frame.watch=req.watch;
            contrast::collect(frame,req.handle(),permitted,req.motionOnly?&prior:nullptr);
            if(lostForeground)discard(frame);
            else if(frame.timedOut){
                for(auto& p:frame.parts)if(p.supplemental)frame.fallback.push_back(std::move(p));
                frame.parts.clear();
            }
            elapsed=Clock::now()-start;
        }
        frame.elapsedUs=unsigned(std::min<long long>(std::chrono::duration_cast<
            std::chrono::microseconds>(elapsed).count(),std::numeric_limits<unsigned>::max()));
        return std::move(frame);
    }
};
}

struct InteriorSensor::State {
    std::atomic<std::uint64_t> epoch{1};
    std::mutex mutex;
    std::condition_variable wake;
    bool busy=false,ready=false,quit=false,started=false,queued=false;
    Request job{};
    InteriorFrame result,hint;
    Window resultGuard=0;

    static void worker(std::shared_ptr<State> state){
        SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        Automation automation;
        std::unique_lock<std::mutex> lock(state->mutex);
        while(true){
            if(!state->wake.wait_for(lock,std::chrono::seconds(12),[&]{return state->queued||state->quit;})){
                state->started=false;
                return; // release the MTA and UIA client when exploration is idle
            }
            if(state->quit)break;
            const auto job=state->job;
            auto prior=std::move(state->hint);
            state->job={};
            state->queued=false;
            state->busy=true;
            lock.unlock();
            // No shared locks across Win32, COM, or provider calls.
            auto frame=Sample{job,state->epoch,automation}.run(prior);
            lock.lock();
            state->busy=false;
            if(job.epoch==state->epoch.load()&&!state->quit){
                state->result=std::move(frame);
                state->resultGuard=job.foregroundGuard;
                state->ready=true;
            }
        }
    }
};
InteriorSensor::InteriorSensor():state_(std::make_shared<State>()){}
InteriorSensor::~InteriorSensor(){
    auto& state=*state_;
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        ++state.epoch;
        state.quit=true;
    }
    state.wake.notify_one();
}
void InteriorSensor::reset(){
    auto& state=*state_;
    std::lock_guard<std::mutex> lock(state.mutex);
    ++state.epoch;
    state.ready=state.queued=false;
    state.job={};
    state.result={};state.hint={};
    state.resultGuard=0;
}
bool InteriorSensor::ready()const{
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->ready;
}
bool InteriorSensor::request(Window root,unsigned long pid,std::uint64_t generation,bool allowUIA,
                             Window foregroundGuard,bool contrast,bool motionOnly,const InteriorFrame* previous,FootWatch watch){
    if(motionOnly&&(allowUIA||!contrast||foregroundGuard!=root))return false;
    if(!foreground(root,foregroundGuard)||!valid(reinterpret_cast<HWND>(root),pid))return false;
    auto& state=*state_;
    std::lock_guard<std::mutex> lock(state.mutex);
    if(state.busy||state.queued||state.ready)return false;
    if(!state.started){
        // Some accessibility providers may ignore COM timeouts. The one
        // worker owns its state until a blocked call unwinds, never the app.
        // While it is busy no requests queue up and no new worker is created.
        try {std::thread(State::worker,state_).detach();}
        catch(const std::system_error&){return false;}
        state.started=true;
    }
    state.job={root,pid,generation,state.epoch.load(),allowUIA,foregroundGuard,contrast&&foregroundGuard==root,motionOnly,watch};
    state.hint=motionOnly&&previous?*previous:InteriorFrame{};
    state.queued=true;
    state.wake.notify_one();
    return true;
}
bool InteriorSensor::poll(InteriorFrame& frame){
    auto& state=*state_;
    Window guard;
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        if(!state.ready)return false;
        state.ready=false;
        frame=std::move(state.result);
        guard=state.resultGuard;
        state.resultGuard=0;
        state.result={};
    }
    if(!foreground(frame.root,guard)||!valid(reinterpret_cast<HWND>(frame.root),frame.pid))discard(frame);
    return true;
}
}
