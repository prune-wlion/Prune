#include "renderer.h"
#include "edge_door.h"
#include "lid_rig.h"
#include "motion.h"
#include "model.h"
#include "octopus.h"
#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <stdexcept>
#include <cmath>
#include <cstring>
#include <algorithm>
#include "vs.h"
#include "ps.h"
#include "propVS.h"
#include "propPS.h"
#include "receiverPS.h"
#include "casterPS.h"

namespace prune {
using Microsoft::WRL::ComPtr;
namespace {
void check(HRESULT hr) {
    if (FAILED(hr)) {
        char message[48];
        std::snprintf(message,sizeof(message),"Direct3D error 0x%08lx",static_cast<unsigned long>(hr));
        throw std::runtime_error(message);
    }
}
constexpr auto format=DXGI_FORMAT_B8G8R8A8_UNORM;
constexpr auto depthFmt=DXGI_FORMAT_D24_UNORM_S8_UINT;
struct Uniforms { float spin[4],body[4],move[4],screen[4],seam[4],center[4],satellite[4],expression[4],pulse[4],lightView[4],mount[4]; };
}

struct Renderer::State {
    FaceRig faces[2]{};
    ComPtr<ID3D11Device> gpu;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11RasterizerState> rasterizer;
    ComPtr<ID3D11Buffer> bodyVB,eyeVB,orbVB,bodyIB,eyeIB,orbIB,constants;
    ComPtr<ID3D11Buffer> friendVB,friendIB;
    Mesh zy;
    ComPtr<ID3D11VertexShader> solidVertex;
    ComPtr<ID3D11PixelShader> solidPixel;
    ComPtr<ID3D11PixelShader> receiver,caster;
    ComPtr<ID3D11ShaderResourceView> lightMap;
    ComPtr<ID3D11DepthStencilView> lightTarget;
    ComPtr<ID3D11SamplerState> lightSampler;
    static constexpr UINT lightSize=384;
    ComPtr<ID3D11InputLayout> solidLayout;
    ComPtr<ID3D11RasterizerState> twoSided;
    ComPtr<ID3D11Buffer> solidVB,solidIB,stageBuffer;
    size_t vc=0,ic=0;
    ComPtr<ID3D11Texture2D> color,depth,resolved,readback;
    ComPtr<ID3D11RenderTargetView> target;
    ComPtr<ID3D11DepthStencilView> zbuf;
    DXGI_ADAPTER_DESC info{};
    bool warp=false;
    UINT msaa=1;
    struct Batch {
        ComPtr<ID3D11Buffer> vb,ib;
        size_t vertices=0,indices=0;
        UINT count=0;
    };
    struct Camera {
        float lens[4],depthScale[4],actor[4],door[4],lightBox[4];
    };
    static constexpr UINT nestSize=768;
    ComPtr<ID3D11Buffer> camera;
    ComPtr<ID3D11ShaderResourceView> nestMap;
    ComPtr<ID3D11DepthStencilView> nestKey;
    ComPtr<ID3D11SamplerState> nestFilter;
    ComPtr<ID3D11BlendState> premult;
    Batch shell,objects,foreground;
    unsigned revision=0;
    bool cached=false,shellCasts=false;
    Frame frame;
    bool deferRead=false,pendingRead=false;
    int currentSize=0;
    Mesh eyes=makeEyes();
    struct Ring { float y, radius; };
    std::vector<Ring> outline;
    UINT indexCount=0,orbCount=0;
    HBITMAP dib=nullptr;
    HGDIOBJ oldBitmap=nullptr;
    ~State() {
        if (frame.dc) {
            SelectObject(HDC(frame.dc),oldBitmap);
            DeleteDC(HDC(frame.dc));
        }
        if (dib) DeleteObject(dib);
    }
    void buffer(ID3D11Buffer** out,const void* data,size_t bytes,UINT usage) {
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth=UINT(bytes);
        desc.BindFlags=usage;
        desc.Usage=data?D3D11_USAGE_IMMUTABLE:D3D11_USAGE_DYNAMIC;
        if (!data) desc.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        D3D11_SUBRESOURCE_DATA init{data,0,0};
        check(gpu->CreateBuffer(&desc,data?&init:nullptr,out));
    }
    void upload(ID3D11Buffer* dst,const void* data,size_t bytes) {
        D3D11_MAPPED_SUBRESOURCE map{};
        check(ctx->Map(dst,0,D3D11_MAP_WRITE_DISCARD,0,&map));
        std::memcpy(map.pData,data,bytes);
        ctx->Unmap(dst,0);
    }
    void init(bool software) {
        auto create=[&](D3D_DRIVER_TYPE driver) {
            return D3D11CreateDevice(nullptr,driver,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                 nullptr,0,D3D11_SDK_VERSION,&gpu,nullptr,&ctx);
        };
        warp=software||FAILED(create(D3D_DRIVER_TYPE_HARDWARE));
        if (warp) check(create(D3D_DRIVER_TYPE_WARP));
        ComPtr<IDXGIDevice> dev;
        ComPtr<IDXGIAdapter> adapter;
        check(gpu.As(&dev)); check(dev->GetAdapter(&adapter)); check(adapter->GetDesc(&info));
        for (UINT samples:{4u,2u}) {
            UINT c=0,d=0;
            if (SUCCEEDED(gpu->CheckMultisampleQualityLevels(format,samples,&c)) && c &&
                SUCCEEDED(gpu->CheckMultisampleQualityLevels(depthFmt,samples,&d)) && d) {
                msaa=samples; break;
            }
        }
        check(gpu->CreateVertexShader(PruneVS,sizeof(PruneVS),nullptr,&vs));
        check(gpu->CreatePixelShader(PrunePS,sizeof(PrunePS),nullptr,&ps));
        D3D11_INPUT_ELEMENT_DESC elements[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0}};
        check(gpu->CreateInputLayout(elements,3,PruneVS,sizeof(PruneVS),&layout));
        D3D11_RASTERIZER_DESC desc{};
        desc.FillMode=D3D11_FILL_SOLID;
        desc.CullMode=D3D11_CULL_BACK; desc.FrontCounterClockwise=TRUE;
        desc.DepthClipEnable=TRUE; desc.MultisampleEnable=TRUE;
        check(gpu->CreateRasterizerState(&desc,&rasterizer));
        Mesh body=makeBody();
        // A meridian gives the lower support point for every spin angle.
        // Reuse the model's rings without measuring the eyes or the orbiting ball.
        for(const auto& v : body.vertices) {
            if(outline.empty() || outline.back().y!=v.y)
                outline.push_back({v.y,std::hypot(v.x,v.z)});
        }
        indexCount=UINT(body.indices.size());
        buffer(&bodyVB,body.vertices.data(),body.vertices.size()*sizeof(Vertex),D3D11_BIND_VERTEX_BUFFER);
        buffer(&bodyIB,body.indices.data(),body.indices.size()*2,D3D11_BIND_INDEX_BUFFER);
        buffer(&eyeVB,nullptr,eyes.vertices.size()*sizeof(Vertex),D3D11_BIND_VERTEX_BUFFER);
        buffer(&eyeIB,eyes.indices.data(),eyes.indices.size()*2,D3D11_BIND_INDEX_BUFFER);
        Mesh orb=makeOrb();
        orbCount=UINT(orb.indices.size());
        buffer(&orbVB,orb.vertices.data(),orb.vertices.size()*sizeof(Vertex),D3D11_BIND_VERTEX_BUFFER);
        buffer(&orbIB,orb.indices.data(),orb.indices.size()*2,D3D11_BIND_INDEX_BUFFER);
        buffer(&constants,nullptr,sizeof(Uniforms),D3D11_BIND_CONSTANT_BUFFER);
    }
    void share(const State& src) {
        gpu=src.gpu; ctx=src.ctx; vs=src.vs; ps=src.ps; layout=src.layout;
        rasterizer=src.rasterizer; constants=src.constants;
        orbVB=src.orbVB;orbIB=src.orbIB;orbCount=src.orbCount;
        // The home view is a second camera on the same fruit geometry.
        bodyVB=src.bodyVB;bodyIB=src.bodyIB;eyeIB=src.eyeIB;
        indexCount=src.indexCount;outline=src.outline;
        msaa=src.msaa; warp=src.warp; info=src.info;
    }
    void bind() {
        ctx->IASetInputLayout(layout.Get());
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vs.Get(),nullptr,0);
        ctx->PSSetShader(ps.Get(),nullptr,0);
        ctx->VSSetConstantBuffers(0,1,constants.GetAddressOf());
        ctx->RSSetState(rasterizer.Get());
    }
    void resize(int size,int customWidth=0,int customHeight=0) {
        int x=int(std::ceil(.81*size)), y=int(std::ceil(.95*size));
        int w=x*2,h=y+int(std::ceil(.75*size));
        if(customWidth){w=customWidth;h=customHeight;x=w/2;y=h/2;}
        if (!frame.dc) frame.dc=CreateCompatibleDC(nullptr);
        BITMAPINFO bi{};
        bi.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB,0,0,0,0,0};
        void* pixels=nullptr;
        HBITMAP next=CreateDIBSection(HDC(frame.dc),&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
        if (!frame.dc||!next||!pixels) throw std::runtime_error("DIB allocation failed");
        auto previous=SelectObject(HDC(frame.dc),next);
        if (dib) DeleteObject(dib); else oldBitmap=previous;
        dib=next;
        frame={w,h,x,y,frame.dc,static_cast<uint32_t*>(pixels)};
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        target.Reset(); zbuf.Reset(); color.Reset(); depth.Reset(); resolved.Reset(); readback.Reset();
        D3D11_TEXTURE2D_DESC tex{};
        tex.Width=w; tex.Height=h; tex.MipLevels=tex.ArraySize=1;
        tex.Format=format; tex.SampleDesc.Count=msaa; tex.BindFlags=D3D11_BIND_RENDER_TARGET;
        check(gpu->CreateTexture2D(&tex,nullptr,&color));
        check(gpu->CreateRenderTargetView(color.Get(),nullptr,&target));
        tex.Format=depthFmt; tex.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        check(gpu->CreateTexture2D(&tex,nullptr,&depth));
        check(gpu->CreateDepthStencilView(depth.Get(),nullptr,&zbuf));
        tex.Format=format; tex.SampleDesc.Count=1; tex.BindFlags=0;
        if (msaa>1) check(gpu->CreateTexture2D(&tex,nullptr,&resolved));
        tex.Usage=D3D11_USAGE_STAGING; tex.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        check(gpu->CreateTexture2D(&tex,nullptr,&readback));
        currentSize=size;
    }
    void draw(ID3D11Buffer* vb, ID3D11Buffer* ib, UINT count) {
        UINT stride=sizeof(Vertex),start=0;
        ctx->IASetVertexBuffers(0,1,&vb,&stride,&start);
        ctx->IASetIndexBuffer(ib,DXGI_FORMAT_R16_UINT,0);
        ctx->DrawIndexed(count,0,0);
    }
    void poseData(const Pose& p,OrbPoint point,float size,float cx,float cy,const float* light=nullptr,float mount=0){
        float roll=tilt+p.roll,sy=1+p.stretch;
        float dx=std::cos(roll)*offsetX-std::sin(roll)*offsetY;
        float dy=std::sin(roll)*offsetX+std::cos(roll)*offsetY;
        Uniforms data={
            {std::sin(p.yaw),std::cos(p.yaw),std::sin(p.pitch),std::cos(p.pitch)},
            {std::sin(roll),std::cos(roll),sy,1/std::sqrt(sy)},
            {2*p.sway,2*p.lift,2*p.bend,.19f*p.dent},
            {size/frame.width,size/frame.height,p.dentX,p.dentY},
            {plane[0],plane[1],plane[2],plane[3]},
            {dx,dy,2*cx/frame.width-1,1.f-2.f*cy/frame.height},
            {point.x-orbX,point.y-orbY,point.z-orbZ,p.tuck},
            {p.mouth,zyMouthY,std::sin(p.wallTurn),std::cos(p.wallTurn)},
            {orbX,orbY,orbZ,p.orbPulse},{},{std::sin(mount),std::cos(mount),0,0}
        };
        if(light)std::memcpy(data.lightView,light,sizeof(data.lightView));
        upload(constants.Get(),&data,sizeof(data));
    }
    void prepareOctopus(const Pose& p,float time,float excitement,float gait,float stride){
        if (!friendVB) {
            zy=makeOctopus();
            buffer(&friendVB,nullptr,zy.vertices.size()*sizeof(Vertex),D3D11_BIND_VERTEX_BUFFER);
            buffer(&friendIB,zy.indices.data(),zy.indices.size()*2,D3D11_BIND_INDEX_BUFFER);
        }
        shapeOctopus(zy,p,time,excitement,gait,stride,faces[1]);
        faces[1]=FaceRig{};
        upload(friendVB.Get(),zy.vertices.data(),zy.vertices.size()*sizeof(Vertex));
    }
    void prepareEyes(const Pose& p){
        shapeEyes(eyes,p,faces[0]);
        faces[0]=FaceRig{};
        if(p.irritation>0){
            // Tilt only the temporary eyelid caps. Keep the new points
            // on the original plum surface and leave the asset untouched.
            size_t count=eyes.vertices.size()/2;
            for(size_t i=0;i<2*count;++i){
                auto& v=eyes.vertices[i];
                float sign=i<count?-1.f:1.f;
                float cx=sign*.205f+p.gazeX*.047f;
                float dy=(v.x-cx)*sign*.59f*p.irritation;
                v.y+=dy;
                v.z-=dy*v.ny/std::max(.2f,v.nz);
            }
        }
        if(!eyeVB)buffer(&eyeVB,nullptr,eyes.vertices.size()*sizeof(Vertex),D3D11_BIND_VERTEX_BUFFER);
        upload(eyeVB.Get(),eyes.vertices.data(),eyes.vertices.size()*sizeof(Vertex));
    }
    void render(const Pose& p,int size,bool orb,OrbPoint point,float time=-1,float excitement=0,
                float gait=0,float stride=0,State* other=nullptr,const Blocker* partner=nullptr,float mount=0) {
        if (size!=currentSize) resize(size);
        faces[time>=0].fit(float(size),p);
        bind();
        ctx->OMSetRenderTargets(1,target.GetAddressOf(),zbuf.Get());
        D3D11_VIEWPORT vp{0,0,float(frame.width),float(frame.height),0,1};
        ctx->RSSetViewports(1,&vp);
        const float blank[4]={};
        ctx->ClearRenderTargetView(target.Get(),blank);
        ctx->ClearDepthStencilView(zbuf.Get(),D3D11_CLEAR_DEPTH,1,0);
        if(other&&partner){
            // During the rub, keep hidden folds behind the fruit even though
            // zy has its own layered window. Both passes use the same Z units.
            ctx->OMSetRenderTargets(0,nullptr,zbuf.Get());
            ctx->PSSetShader(nullptr,nullptr,0);
            poseData(*partner->pose,partner->point,partner->height,partner->cx+frame.cx,partner->cy+frame.cy);
            draw(other->bodyVB.Get(),other->bodyIB.Get(),other->indexCount);
            draw(other->eyeVB.Get(),other->eyeIB.Get(),UINT(other->eyes.indices.size()));
            ctx->OMSetRenderTargets(1,target.GetAddressOf(),zbuf.Get());
            ctx->PSSetShader(ps.Get(),nullptr,0);
            float range=size/partner->height;
            vp.MinDepth=.5f-.5f*range;vp.MaxDepth=.5f+.5f*range;
            ctx->RSSetViewports(1,&vp);
        }
        poseData(p,point,float(size),float(frame.cx),float(frame.cy),nullptr,mount);
        if (time==-2) draw(orbVB.Get(),orbIB.Get(),orbCount);
        else if (time>=0) {
            prepareOctopus(p,time,excitement,gait,stride);
            draw(friendVB.Get(),friendIB.Get(),UINT(zy.indices.size()));
        } else {
            prepareEyes(p);
            draw(bodyVB.Get(),bodyIB.Get(),indexCount);
            draw(eyeVB.Get(),eyeIB.Get(),UINT(eyes.indices.size()));
            if (orb) draw(orbVB.Get(),orbIB.Get(),orbCount);
        }
        read();
    }
    void read(){
        if (msaa>1) ctx->ResolveSubresource(resolved.Get(),0,color.Get(),0,format);
        ctx->CopyResource(readback.Get(),msaa>1?resolved.Get():color.Get());
        pendingRead=true;
        if(!deferRead)finishRead();
        deferRead=false;
    }
    void finishRead(){
        if(!pendingRead)return;
        pendingRead=false;
        D3D11_MAPPED_SUBRESOURCE map{};
        check(ctx->Map(readback.Get(),0,D3D11_MAP_READ,0,&map));
        if(map.RowPitch==4u*frame.width)
            std::memcpy(frame.pixels,map.pData,size_t(map.RowPitch)*frame.height);
        else for (int j=0;j<frame.height;j++) {
            std::memcpy(frame.pixels+j*frame.width,static_cast<BYTE*>(map.pData)+j*map.RowPitch,4*frame.width);
        }
        ctx->Unmap(readback.Get(),0);
    }
    void makeShadow(UINT size,ID3D11DepthStencilView** depthOut,ID3D11ShaderResourceView** mapOut){
        D3D11_TEXTURE2D_DESC map{};
        map.Width=map.Height=size;map.MipLevels=map.ArraySize=1;
        map.SampleDesc.Count=1;map.Format=DXGI_FORMAT_R16_TYPELESS;
        map.BindFlags=D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE;
        ComPtr<ID3D11Texture2D> shadow;
        check(gpu->CreateTexture2D(&map,nullptr,&shadow));
        D3D11_DEPTH_STENCIL_VIEW_DESC dst{};
        dst.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
        dst.Format=DXGI_FORMAT_D16_UNORM;
        check(gpu->CreateDepthStencilView(shadow.Get(),&dst,depthOut));
        D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.Format=DXGI_FORMAT_R16_UNORM;
        srv.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;
        srv.Texture2D.MipLevels=1;
        check(gpu->CreateShaderResourceView(shadow.Get(),&srv,mapOut));
    }
    void stageInit(){
        static_assert(sizeof(sculpt::Vertex)==36);
        check(gpu->CreateVertexShader(propVS,sizeof(propVS),nullptr,&solidVertex));
        check(gpu->CreatePixelShader(propPS,sizeof(propPS),nullptr,&solidPixel));
        D3D11_INPUT_ELEMENT_DESC elements[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"COLOR",0,DXGI_FORMAT_R32_UINT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32_FLOAT,0,28,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",1,DXGI_FORMAT_R32_UINT,0,32,D3D11_INPUT_PER_VERTEX_DATA,0}};
        check(gpu->CreateInputLayout(elements,5,propVS,sizeof(propVS),&solidLayout));
        D3D11_RASTERIZER_DESC desc{};
        desc.FillMode=D3D11_FILL_SOLID;desc.CullMode=D3D11_CULL_NONE;
        desc.DepthClipEnable=desc.MultisampleEnable=TRUE;
        check(gpu->CreateRasterizerState(&desc,&twoSided));
        buffer(&stageBuffer,nullptr,64,D3D11_BIND_CONSTANT_BUFFER);
        check(gpu->CreatePixelShader(receiverPS,sizeof(receiverPS),nullptr,&receiver));
        check(gpu->CreatePixelShader(casterPS,sizeof(casterPS),nullptr,&caster));
        makeShadow(lightSize,&lightTarget,&lightMap);
        D3D11_SAMPLER_DESC filter{};
        filter.Filter=D3D11_FILTER_MIN_MAG_MIP_POINT;
        filter.AddressU=filter.AddressV=filter.AddressW=D3D11_TEXTURE_ADDRESS_BORDER;
        filter.BorderColor[0]=1;filter.MaxLOD=D3D11_FLOAT32_MAX;
        check(gpu->CreateSamplerState(&filter,&lightSampler));
    }
    void setupCamera(){
        if(!stageBuffer)stageInit();
        makeShadow(nestSize,&nestKey,&nestMap);
        D3D11_SAMPLER_DESC sd{};
        sd.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
        sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_BORDER;
        sd.BorderColor[0]=1;sd.MaxLOD=D3D11_FLOAT32_MAX;
        sd.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;
        check(gpu->CreateSamplerState(&sd,&nestFilter));
        D3D11_BLEND_DESC bd{};
        auto& blend=bd.RenderTarget[0];
        blend.BlendEnable=TRUE;
        blend.SrcBlend=blend.SrcBlendAlpha=D3D11_BLEND_ONE;
        blend.DestBlend=blend.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;
        blend.BlendOp=blend.BlendOpAlpha=D3D11_BLEND_OP_ADD;
        blend.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
        check(gpu->CreateBlendState(&bd,&premult));
        buffer(&camera,nullptr,sizeof(Camera),D3D11_BIND_CONSTANT_BUFFER);
    }
    void stream(ComPtr<ID3D11Buffer>& dst,size_t& capacity,const void* src,size_t bytes,UINT flags){
        if(bytes>capacity){
            dst.Reset();capacity=0;
            size_t required=std::max<size_t>(4096,bytes+bytes/3);
            buffer(&dst,nullptr,required,flags);capacity=required;
        }
        upload(dst.Get(),src,bytes);
    }
    void batch(Batch& dst,const sculpt::Mesh& src,bool fixed){
        dst.count=UINT(src.indices.size());
        if(!dst.count)return;
        const size_t vb=src.vertices.size()*sizeof(sculpt::Vertex),ib=src.indices.size()*sizeof(uint32_t);
        if(fixed){
            dst.vb.Reset();dst.ib.Reset();
            buffer(&dst.vb,src.vertices.data(),vb,D3D11_BIND_VERTEX_BUFFER);
            buffer(&dst.ib,src.indices.data(),ib,D3D11_BIND_INDEX_BUFFER);
        }else{
            stream(dst.vb,dst.vertices,src.vertices.data(),vb,D3D11_BIND_VERTEX_BUFFER);
            stream(dst.ib,dst.indices,src.indices.data(),ib,D3D11_BIND_INDEX_BUFFER);
        }
    }
    void draw(const Batch& b){
        if(!b.count)return;
        UINT stride=sizeof(sculpt::Vertex),offset=0;
        ctx->IASetVertexBuffers(0,1,b.vb.GetAddressOf(),&stride,&offset);
        ctx->IASetIndexBuffer(b.ib.Get(),DXGI_FORMAT_R32_UINT,0);
        ctx->DrawIndexed(b.count,0,0);
    }
    void nest(const sculpt::Mesh& room,const sculpt::Mesh& furniture,const sculpt::Mesh& front,
              int pixels,float yaw,float zoom,const NestActor* p,const NestActor* z,unsigned version,float pitch,
              const world::DoorLens* door){
        if(!camera)setupCamera();
        if(pixels!=frame.width||pixels!=frame.height)resize(0,pixels,pixels);
        if(!cached||revision!=version){
            batch(shell,room,true);
            shellCasts=std::any_of(room.vertices.begin(),room.vertices.end(),[](const sculpt::Vertex& v){
                auto m=v.mat;
                return m.alpha>=.6f&&m.finish!=sculpt::Contact&&m.finish!=sculpt::Glass&&
                       m.finish!=sculpt::Glow&&m.finish!=sculpt::Ink;
            });
            revision=version;cached=true;
        }
        batch(objects,furniture,false);batch(foreground,front,false);
        if(p&&p->pose)faces[0].fit(p->height*zoom*pixels/432.f,*p->pose);
        if(z&&z->pose)faces[1].fit(z->height*zoom*pixels/432.f,*z->pose);
        if(p&&p->pose)prepareEyes(*p->pose);
        if(z&&z->pose)prepareOctopus(*z->pose,z->seconds,.24f,z->gait,z->stride);
        // Yaw and pitch are independent. The larger displacement alone
        // controls how fast the level orthographic lens gains perspective.
        const float t=std::clamp(std::max(std::abs(yaw),pitch)/.610865f,0.f,1.f);
        const float u=t*t*(3-2*t);
        Camera view={{std::cos(yaw),std::sin(yaw),zoom/216.f,2},
                     {u/1750.f,warp?1.f:0.f,std::cos(pitch),std::sin(pitch)},{},{},{216,216,736,world::RoomDoor::width}};
        if(door&&door->span>0){
            view.door[0]=door->x;view.door[1]=door->y;
            view.door[2]=door->z;view.door[3]=door->invFocus();
            // Keep the key centred on the hinge for the whole swing. The
            // leaf and its hardware cover the same texel range at every DPI.
            view.lightBox[0]=door->x;view.lightBox[1]=door->y;
            view.lightBox[2]=3.75f*door->span+14;view.lightBox[3]=door->span;
        }

        // Other windows share the immediate context. Never leave a room lens,
        // premultiplied blending, or a shadow resource bound across frames.
        struct Reset {
            ID3D11DeviceContext* ctx;
            ~Reset(){
                ID3D11Buffer* nullBuffer=nullptr;
                ID3D11ShaderResourceView* nullMap=nullptr;
                ID3D11SamplerState* nullFilter=nullptr;
                ctx->VSSetConstantBuffers(2,1,&nullBuffer);
                ctx->PSSetConstantBuffers(2,1,&nullBuffer);
                ctx->PSSetShaderResources(1,1,&nullMap);
                ctx->PSSetSamplers(1,1,&nullFilter);
                ctx->OMSetBlendState(nullptr,nullptr,~0u);
            }
        } reset{ctx.Get()};
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetConstantBuffers(2,1,camera.GetAddressOf());
        ctx->PSSetConstantBuffers(2,1,camera.GetAddressOf());
        auto solid=[&](bool shadow){
            upload(camera.Get(),&view,sizeof(view));
            ctx->IASetInputLayout(solidLayout.Get());
            ctx->RSSetState(twoSided.Get());
            ctx->VSSetShader(solidVertex.Get(),nullptr,0);
            ctx->PSSetShader(shadow?caster.Get():solidPixel.Get(),nullptr,0);
        };
        auto actor=[&](const NestActor* a,bool little,bool shadow){
            if(!a||!a->pose||a->height<=0)return;
            view.actor[0]=a->x;view.actor[1]=a->y;view.actor[2]=a->z;view.actor[3]=a->height*.5f;
            upload(camera.Get(),&view,sizeof(view));
            poseData(*a->pose,a->orb,a->height,a->x,a->y,nullptr,a->surfaceTurn);
            if(little)draw(friendVB.Get(),friendIB.Get(),UINT(zy.indices.size()));
            else{
                draw(bodyVB.Get(),bodyIB.Get(),indexCount);
                if(!shadow)draw(eyeVB.Get(),eyeIB.Get(),UINT(eyes.indices.size()));
                draw(orbVB.Get(),orbIB.Get(),orbCount);
            }
        };
        auto residents=[&](bool shadow){
            if(!p&&!z)return;
            bind();
            if(shadow)ctx->PSSetShader(nullptr,nullptr,0);
            actor(p,false,shadow);actor(z,true,shadow);
        };
        // Stream each deformed mesh once. Both the light and the camera see
        // those identical vertices, including hand, gaze and soft-body gait.
        D3D11_VIEWPORT key{0,0,float(nestSize),float(nestSize),0,1};
        ctx->OMSetRenderTargets(0,nullptr,nestKey.Get());
        ctx->ClearDepthStencilView(nestKey.Get(),D3D11_CLEAR_DEPTH,1,0);
        ctx->RSSetViewports(1,&key);
        solid(true);
        if(shellCasts)draw(shell);
        draw(objects);draw(foreground);
        residents(true);
        view.lens[3]=1;
        D3D11_VIEWPORT vp{0,0,float(pixels),float(pixels),0,1};
        const float clear[4]{};
        ctx->OMSetRenderTargets(1,target.GetAddressOf(),zbuf.Get());
        ctx->OMSetBlendState(premult.Get(),nullptr,~0u);
        ctx->ClearRenderTargetView(target.Get(),clear);
        ctx->ClearDepthStencilView(zbuf.Get(),D3D11_CLEAR_DEPTH,1,0);
        ctx->RSSetViewports(1,&vp);
        ctx->PSSetShaderResources(1,1,nestMap.GetAddressOf());
        ctx->PSSetSamplers(1,1,nestFilter.GetAddressOf());
        solid(false);
        draw(shell);draw(objects);
        residents(false);
        if(foreground.count){
            if(p||z)solid(false);
            draw(foreground);
        }
        read();
    }
    void sculpture(const sculpt::Mesh& m,int w,int h,float width,float height,int side,
                   State* primary,const Blocker* a,State* buddy,const Blocker* b,float floor){
        if(!stageBuffer)stageInit();
        if(w!=frame.width||h!=frame.height)resize(0,w,h);
        bind();
        D3D11_VIEWPORT vp{0,0,float(w),float(h),0,1};
        ctx->RSSetViewports(1,&vp);
        const float blank[4]={};
        ctx->ClearRenderTargetView(target.Get(),blank);
        ctx->ClearDepthStencilView(zbuf.Get(),D3D11_CLEAR_DEPTH,1,0);
        if(m.indices.empty()){read();return;}
        // Both key and camera use the same mesh, depth units and projected
        // scale. The crop leaves room for the beam outside the small window.
        float lx=1/(width+96),ly=1/(height+135),sx=.52f,sy=.86f;
        float pitch=std::max(width+96,height+135)/lightSize;
        float stage[]={2/width,2/height,1,float(side),lx,ly,sx,sy,
                       width/w,height/h,.5f*width,.5f*height,
                       floor,std::max(.81f,1.38f*pitch),1.9f*pitch,0};
        ctx->VSSetConstantBuffers(1,1,stageBuffer.GetAddressOf());
        ctx->PSSetConstantBuffers(1,1,stageBuffer.GetAddressOf());
        ctx->PSSetSamplers(0,1,lightSampler.GetAddressOf());
        D3D11_VIEWPORT key{0,0,float(lightSize),float(lightSize),0,1};
        auto bodyPass=[&](State* source,const Blocker* obj,bool cast){
            if(!source||!obj||obj->height<=0)return;
            // Map the original pet vertex shader's depth into stage units
            // with the viewport rather than duplicating its deformation math.
            float range=obj->height*width/w/(2*400*.24f);
            auto maskVp=cast?key:vp;
            maskVp.MinDepth=.5f-.5f*range;maskVp.MaxDepth=.5f+.5f*range;
            ctx->RSSetViewports(1,&maskVp);
            float dz=obj->height*width/w;
            float shear[]={width*lx,height*ly,sx*lx*dz,-sy*ly*dz};
            poseData(*obj->pose,obj->point,obj->height,obj->cx,obj->cy,cast?shear:nullptr);
            if(obj->little){
                if(source->friendVB)draw(source->friendVB.Get(),source->friendIB.Get(),UINT(source->zy.indices.size()));
            }else{
                draw(source->bodyVB.Get(),source->bodyIB.Get(),source->indexCount);
                draw(source->eyeVB.Get(),source->eyeIB.Get(),UINT(source->eyes.indices.size()));
                if(obj->orb)draw(source->orbVB.Get(),source->orbIB.Get(),source->orbCount);
            }
        };
        upload(stageBuffer.Get(),stage,sizeof(stage));
        stream(solidVB,vc,m.vertices.data(),m.vertices.size()*sizeof(sculpt::Vertex),D3D11_BIND_VERTEX_BUFFER);
        stream(solidIB,ic,m.indices.data(),m.indices.size()*4,D3D11_BIND_INDEX_BUFFER);
        auto solids=[&](ID3D11PixelShader* shader){
            ctx->RSSetState(twoSided.Get());
            ctx->IASetInputLayout(solidLayout.Get());
            ctx->VSSetShader(solidVertex.Get(),nullptr,0);
            ctx->PSSetShader(shader,nullptr,0);
            UINT stride=sizeof(sculpt::Vertex),offset=0;
            ctx->IASetVertexBuffers(0,1,solidVB.GetAddressOf(),&stride,&offset);
            ctx->IASetIndexBuffer(solidIB.Get(),DXGI_FORMAT_R32_UINT,0);
            ctx->DrawIndexed(UINT(m.indices.size()),0,0);
        };
        ID3D11ShaderResourceView* none=nullptr;
        ctx->OMSetRenderTargets(0,nullptr,lightTarget.Get());
        ctx->ClearDepthStencilView(lightTarget.Get(),D3D11_CLEAR_DEPTH,1,0);
        ctx->RSSetViewports(1,&key);
        solids(caster.Get());
        if(a||b){
            // Avoid double darkening the native bodies. At this point only
            // props have been added to the light map. Draw their projected
            // shadow as a premultiplied overlay and keep the real pet depths.
            bind();ctx->PSSetShader(receiver.Get(),nullptr,0);
            ctx->OMSetRenderTargets(1,target.GetAddressOf(),zbuf.Get());
            ctx->PSSetShaderResources(0,1,lightMap.GetAddressOf());
            bodyPass(primary,a,false);bodyPass(buddy,b,false);
            ctx->PSSetShaderResources(0,1,&none);
            ctx->OMSetRenderTargets(0,nullptr,lightTarget.Get());
            ctx->PSSetShader(nullptr,nullptr,0);
            bodyPass(primary,a,true);bodyPass(buddy,b,true);
        }
        stage[2]=0;
        upload(stageBuffer.Get(),stage,sizeof(stage));
        ctx->OMSetRenderTargets(1,target.GetAddressOf(),zbuf.Get());
        ctx->RSSetViewports(1,&vp);
        ctx->PSSetShaderResources(0,1,lightMap.GetAddressOf());
        solids(solidPixel.Get());
        ctx->PSSetShaderResources(0,1,&none);
        read();
    }
};
Renderer::Renderer()=default;
Renderer::~Renderer()=default;
void Renderer::eyelids(bool little,const FaceRig& rig){ s->faces[little]=rig; }
void Renderer::init(bool warp) {
    s=std::make_unique<State>();
    try { s->init(warp); }
    catch (...) {
        if (warp||s->warp) throw;
        s=std::make_unique<State>(); s->init(true);
    }
}
const Frame& Renderer::render(const Pose &pose,int size,bool orb, OrbPoint point) {
    s->render(pose,size,orb,point);
    return s->frame;
}
void Renderer::share(Renderer& primary) {
    s=std::make_unique<State>();
    s->share(*primary.s);
}
const Frame& Renderer::octopus(const Pose &pose,int size,float t,float excitement,float gait,float stride,const Blocker* nearFruit) {
    s->render(pose,size,false,{},t,excitement,gait,stride,nearFruit?nearFruit->renderer->s.get():nullptr,nearFruit);
    return s->frame;
}
const Frame& Renderer::attached(const Pose& p,int size,float t,float excitement,float mount){
    s->render(p,size,false,{},t,excitement,0,0,nullptr,nullptr,mount);
    return s->frame;
}
const Frame& Renderer::ball(int size,const Blocker* front) {
    // The hand is still holding the brass knob as Prune passes it.
    // Use the same body depth prepass as the two-pet contact renderer.
    s->render(Pose{},size,true,{0,0,front?-1.32f:0.f},-2,0,0,0,
              front?front->renderer->s.get():nullptr,front);
    return s->frame;
}
const Frame& Renderer::sculpted(const sculpt::Mesh& m,int width,int height,float spanX,float spanY,
                                int side,const Blocker* a,const Blocker* b,float floor){
    if((a&&s->gpu.Get()!=a->renderer->s->gpu.Get())||
       (b&&s->gpu.Get()!=b->renderer->s->gpu.Get()))share(*(a?a:b)->renderer);
    s->sculpture(m,width,height,spanX,spanY,side,a?a->renderer->s.get():nullptr,a,
                  b?b->renderer->s.get():nullptr,b,floor);
    return s->frame;
}
const Frame& Renderer::nest(const sculpt::Mesh& shell,const sculpt::Mesh& furnishings,const sculpt::Mesh& front,
                            int pixels,float yaw,float zoom,const NestActor* p,const NestActor* z,unsigned revision,float pitch,
                            const world::DoorLens* door){
    s->nest(shell,furnishings,front,std::max(pixels,1),yaw,zoom,p,z,revision,pitch,door);
    return s->frame;
}
float Renderer::floorGap(const Pose& p) const {
    const float axial=std::cos(p.pitch)*std::cos(tilt+p.roll);
    const float radial=std::sqrt(std::max(0.f,1-axial*axial));
    float bottom=0;
    for(const auto& ring : s->outline)
        bottom=std::min(bottom,axial*ring.y-radial*ring.radius);
    return .5f*(1+bottom)*(1+p.stretch);
}
void Renderer::deferNextRead(){s->deferRead=true;}
const Frame& Renderer::finishRead(){s->finishRead();return s->frame;}
const Frame& Renderer::frame() const { return s->frame; }
bool Renderer::software() const { return s->warp; }
int Renderer::samples() const { return s->msaa; }
const wchar_t* Renderer::adapter() const { return s->info.Description; }
}
