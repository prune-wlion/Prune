#pragma once
#include "side_nest.h"
#include "renderer.h"
#include "vine_model.h"
#include "nest_camera.h"
#include <windowsx.h>

namespace prune::world {
// A separate little layered surface keeps the ring outside the 432-square
// projection. It preserves the household's coordinate system and alpha hit
// testing even on the edge of a monitor with a different scale.
struct Pendant {
    HWND window=nullptr;
    Renderer stage;
    WindowPixels dib;
    sculpt::Mesh mesh;
    LONG* mapping=nullptr;
    HANDLE output=nullptr;
    Nest* host=nullptr;
    float cx=0,cy=0,radius=0;
    int lastX=0,lastY=0,lastSize=0;
    bool shown=false,hingeLeft=false;
    float hinge=1;
    float savedAngle=99,savedTilt=99,savedAlpha=-1;
    ~Pendant(){close();}
    void close(){
        if(window&&IsWindow(window))DestroyWindow(window);
        if(mapping)UnmapViewOfFile(mapping);
        if(output)CloseHandle(output);
        window=nullptr;mapping=nullptr;output=nullptr;shown=false;dib.clear();
    }
    static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
        auto a=reinterpret_cast<Pendant*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            a=static_cast<Pendant*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            SetWindowLongPtrW(w,GWLP_USERDATA,LONG_PTR(a));
        }
        if(!a)return DefWindowProcW(w,msg,wp,lp);
        auto& n=*a->host;
        if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(msg==WM_NCHITTEST){
            float x=GET_X_LPARAM(lp)-a->lastX,y=GET_Y_LPARAM(lp)-a->lastY;
            return !n.editLock&&std::hypot(x-a->cx,y-a->cy)<a->radius?HTCLIENT:HTTRANSPARENT;
        }
        if(msg==WM_LBUTTONDOWN){
            if(n.drawer.level!=2||n.drawer.moving(*n.state)||n.editLock||n.pressed)return 0;
            n.grabPX=a->lastX+GET_X_LPARAM(lp);n.grabPY=a->lastY+GET_Y_LPARAM(lp);
            n.startLeft=n.dragLeft=n.left;n.startTop=n.dragTop=n.origin;
            n.pressed=n.bodyDrag=true;n.axis=0;n.corner=-1;n.strike=.66f;
            n.dirty=true;SetCapture(n.hwnd);if(n.wake)n.wake();
            return 0;
        }
        if(msg==WM_LBUTTONUP&&n.bodyDrag){
            return SendMessageW(n.hwnd,msg,wp,MAKELPARAM(a->lastX+GET_X_LPARAM(lp)-n.left,
                                                         a->lastY+GET_Y_LPARAM(lp)-n.origin));
        }
        return DefWindowProcW(w,msg,wp,lp);
    }
    bool ensure(Nest& n){
        if(window)return true;
        host=&n;
        WNDCLASSW cls{};cls.lpfnWndProc=proc;cls.hInstance=GetModuleHandleW(nullptr);
        cls.lpszClassName=L"Prune.VineBail";cls.hCursor=LoadCursorW(nullptr,IDC_HAND);
        if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
        window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TOPMOST,
            cls.lpszClassName,L"Prune.VineBail",WS_POPUP,0,0,1,1,n.hwnd,nullptr,cls.hInstance,this);
        if(window&&backgroundTest(n.verify))omitFromDesktop(window);
        return window!=nullptr;
    }
    LONG_PTR capture(Nest& n){
        if(!n.verify||!ensure(n))return 0;
        if(!mapping){
            if(!output)output=FrameCapture::create(L"Bail",24+4096*1536*4);
            if(output)mapping=static_cast<LONG*>(MapViewOfFile(output,FILE_MAP_WRITE,0,0,0));
        }
        return mapping?LONG_PTR(window):0;
    }
    void hide(){if(shown){ShowWindow(window,SW_HIDE);shown=false;}}
    void update(Nest& n,float angle,float dt){
        using namespace sculpt;
        auto& p=n.pull;
        const auto& s=*n.state;
        const float visible=step(std::cos(s.pitch)*std::cos(s.yaw),.987f,.999f);
        const float travel=n.drawer.width-gripWidth;
        float time=step(p.mount,0,VinePull::hangTime);
        if(!shown&&hinge>=1)hingeLeft=n.leftDock();
        if(hingeLeft!=n.leftDock()){
            hinge=std::max(0.f,hinge-std::min(.03f,dt)*7);
            if(hinge==0)hingeLeft=n.leftDock();
        }else hinge=std::min(1.f,hinge+std::min(.03f,dt)*6);
        const float returning=1-step(travel,.55f,18);
        float alpha=smooth(hinge)*visible*(1-returning)*(p.grasp+(1-p.grasp)*step(time,0,.37f));
        time*=1-returning;
        if(!n.revealed||!p.shed||alpha<.002f||!ensure(n)){hide();return;}
        const float d=hingeLeft?1.f:-1.f;
        const float k=n.scale;
        const float ledge=n.left+(hingeLeft?std::round(n.drawer.width*n.dragUnit):
                                  n.visibleWidth-std::round(n.drawer.width*n.dragUnit));
        auto edge=NestCamera(s).project(d<0?0:432,216,213);
        int size=int(std::ceil(82*k));
        int x=int(std::lround(ledge+(edge.x-(d<0?0:432))*k))-size/2;
        int y=n.origin+int(std::lround(edge.y*k))-size/2;
        if(shown&&size==lastSize&&alpha==savedAlpha&&std::abs(angle-savedAngle)<.0006f&&
           time==1&&savedTilt==1&&visible==1){
            if(x==lastX&&y==lastY)return;
            if(!SetWindowPos(window,nullptr,x,y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE))return;
        }else{
            if(!dib.reserve(size,size))return;
            mesh.clear();
            float units=n.dragUnit/k;
            float stretch=units+(1-units)*time;
            float turn=(pi*.5f+angle)*time;
            V axis={std::cos(turn),std::sin(turn),0};
            V root={-6*units*(1-time)-8*time,0,0},hook={root.x+(16.6f-root.x)*time,0,0};
            V center=hook+axis*(stretch*(14-1.1f*time));
            VinePull v=p;v.leanX=p.startX*(1-time);v.leanY=p.startY*(1-time);
            auto face=v.plane(p.grasp+(1-p.grasp)*time);
            if(time>.003f){
                std::vector<V> twig;
                for(int j=0;j<=16;++j){
                    float q=j/16.f;
                    twig.push_back(root+(hook-root)*q+V{0,-6*time*std::sin(pi*q),-.4f});
                }
                mesh.tube(twig,1.66f,{0x719362},9);
                vine::blade(mesh,{twig[6],9*time,3.4f*time,2.56f,.14f,0x89a973});
                vine::bloom(mesh,{twig[3]+V{0,0,2},5.2f*time,0,.25f,0,0xefd6cd,true});
            }
            mesh.ellipsoid(hook,{3,3,2.9f},{0xdca467,1,Satin},{},14,9);
            size_t start=mesh.vertices.size();
            vine::ring(mesh,{},face.right,face.down,turn+.31f*v.leanY/VinePull::limit);
            for(size_t j=start;j<mesh.vertices.size();++j)mesh.vertices[j].p=center+mesh.vertices[j].p*stretch;
            const float mid=.5f*size/k;
            for(auto& vertex:mesh.vertices)vertex.p=vertex.p+V{mid,mid,0};
            auto& f=stage.sculpted(mesh,size,size,size/k,size/k,d>0?1:-1);
            cx=size*.5f+d*center.x*k;cy=size*.5f+center.y*k;radius=16.2f*stretch*k;
            int opacity=std::lround(255*alpha);
            for(int j=0;j<size*size;++j){
                BYTE* dst=dib.pixels+4*j;
                auto src=reinterpret_cast<const BYTE*>(f.pixels+j);
                for(int c=0;c<4;++c)dst[c]=BYTE((src[c]*opacity+127)/255);
                if(alpha>.65f&&!dst[3]&&std::hypot(j%size-cx,j/size-cy)<radius)dst[3]=1;
            }
            if(!dib.submit(window,x,y,255))return;
            savedAngle=angle;savedTilt=time;lastSize=size;savedAlpha=alpha;
        }
        lastX=x;lastY=y;
        if(mapping&&size<=1024){
            InterlockedIncrement(mapping);mapping[1]=size;mapping[2]=size;
            mapping[3]=x;mapping[4]=y;mapping[5]=0;
            std::memcpy(mapping+6,dib.pixels,size*size*4);InterlockedIncrement(mapping);
        }
        if(!shown){ShowWindow(window,SW_SHOWNOACTIVATE);shown=true;}
    }
};
}
