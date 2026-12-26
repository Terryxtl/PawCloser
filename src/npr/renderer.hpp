#pragma once
#include "stage.hpp"
#include "npr_shader.hpp"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <string>

namespace paw::npr {
using Microsoft::WRL::ComPtr;
class Renderer {
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<ID3D11VertexShader> vs,groundVS;
    ComPtr<ID3D11PixelShader> ps,groundPS,holdPS;
    ComPtr<ID3D11InputLayout> layout;
    struct Uniforms {
        View view;
        float blink,attention,gazeX,gazeY;
        // The floor is one opaque pass, so both cats shade it together.
        Shadows::Spot spots[10];
        float litPads[4]{};
        float jaw=0,green=0,pupil=0,spark=0;
        float wide=0,smile=0,wink=0,cross=0;
        Fur fur;
        Shadows::Spot hooks[2];
    };
    Stage stage;
    Surface surface,guest;
    // Soft tissue of the cat at the desk and of the one that takes over.
    Flesh loose{stage.cat},visitor{stage.cat};
    Flesh::Governor governor;
    Extent covered=Extent::whole();
    int owner=-1;
    // The second stream lives only for the length of a shift change.
    ComPtr<ID3D11Buffer> vertices,skin,guestSkin,indices,camera;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11Texture2D> output,msaa;
    // A second picture shares the depth buffer and the resolve source.
    ID3D11Texture2D* into=nullptr;
    ComPtr<ID3D11RenderTargetView> target,direct;
    ComPtr<ID3D11DepthStencilView> depth;
    D3D11_VIEWPORT viewport{};
    UINT count=0,samples=1;
    static void require(HRESULT hr) { if(FAILED(hr)) throw hr; }
    static ComPtr<ID3DBlob> compile(const char* entry,const char* profile) {
        // Generate paint constants from the mesh enum rather than maintaining
        // a second set of numeric IDs in the shader.
        const std::string source=
#define PAINT_ID(x) "static const int " #x "=" + std::to_string(x) + ";\n" +
            PAINT_ID(Foreleg) PAINT_ID(Hindleg) PAINT_ID(Head) PAINT_ID(Bib) PAINT_ID(Ear)
            PAINT_ID(Eye) PAINT_ID(Nose) PAINT_ID(Whisker) PAINT_ID(Tail) PAINT_ID(Tongue)
            PAINT_ID(Prop)
            PAINT_ID(Solid) PAINT_ID(Tabby) PAINT_ID(Patched) PAINT_ID(Rosettes) PAINT_ID(Points)
#undef PAINT_ID
            "static const float viewDepth=" + std::to_string(View::depth) + ";\n" + shader;
        ComPtr<ID3DBlob> code,errors;
        HRESULT hr=D3DCompile(source.data(),source.size(),"turntable",nullptr,nullptr,
                              entry,profile,D3DCOMPILE_ENABLE_STRICTNESS,0,&code,&errors);
        if(errors) {
            auto message=static_cast<const char*>(errors->GetBufferPointer());
            OutputDebugStringA(message);
            std::fputs(message,stderr);
        }
        require(hr);
        return code;
    }
public:
    // Opaque chroma key background instead of a transparent one.
    bool green=false;
    UINT sampleCount() const {return samples;}
    // Columns used by the last picture of the desk.
    const Extent& extent() const {return covered;}
    Renderer(ID3D11Device* device,ID3D11Texture2D* destination,UINT maxSamples=4,
             const Board& keys=Board::compact())
      :stage(keys) {
        device->GetImmediateContext(&ctx);
        D3D11_TEXTURE2D_DESC d{};
        destination->GetDesc(&d);
        for(UINT n:{4u,2u}){
            UINT colorLevels=0,depthLevels=0;
            if(n<=maxSamples &&
               SUCCEEDED(device->CheckMultisampleQualityLevels(d.Format,n,&colorLevels)) && colorLevels &&
               SUCCEEDED(device->CheckMultisampleQualityLevels(DXGI_FORMAT_D24_UNORM_S8_UINT,n,&depthLevels)) &&
               depthLevels) {samples=n;break;}
        }
        attach(destination);
        auto vertex=compile("vsMain","vs_4_0"),pixel=compile("psMain","ps_4_0");
        require(device->CreateVertexShader(vertex->GetBufferPointer(),vertex->GetBufferSize(),nullptr,&vs));
        require(device->CreatePixelShader(pixel->GetBufferPointer(),pixel->GetBufferSize(),nullptr,&ps));
        const D3D11_INPUT_ELEMENT_DESC format[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,offsetof(Vertex,p),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"POSITION",1,DXGI_FORMAT_R32G32B32_FLOAT,1,offsetof(SurfacePoint,p),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,1,offsetof(SurfacePoint,n),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32B32_FLOAT,0,offsetof(Vertex,u),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"BLENDWEIGHT",0,DXGI_FORMAT_R32_FLOAT,1,offsetof(SurfacePoint,seam),D3D11_INPUT_PER_VERTEX_DATA,0}};
        require(device->CreateInputLayout(format,5,vertex->GetBufferPointer(),vertex->GetBufferSize(),&layout));

        auto& mesh=stage.batch;
        count=UINT(mesh.indices.size());
        auto buffer=[&](UINT bind,UINT size,const void* data,ID3D11Buffer** result){
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth=size;desc.BindFlags=bind;
            desc.Usage=data?D3D11_USAGE_IMMUTABLE:D3D11_USAGE_DEFAULT;
            D3D11_SUBRESOURCE_DATA init{data,0,0};
            require(device->CreateBuffer(&desc,data?&init:nullptr,result));
        };
        buffer(D3D11_BIND_VERTEX_BUFFER,UINT(mesh.vertices.size()*sizeof(Vertex)),mesh.vertices.data(),&vertices);
        buffer(D3D11_BIND_VERTEX_BUFFER,UINT(mesh.vertices.size()*sizeof(SurfacePoint)),nullptr,&skin);
        buffer(D3D11_BIND_INDEX_BUFFER,UINT(count*sizeof(uint32_t)),mesh.indices.data(),&indices);
        auto floorVertex=compile("vsGround","vs_4_0"),floorPixel=compile("psGround","ps_4_0");
        require(device->CreateVertexShader(floorVertex->GetBufferPointer(),floorVertex->GetBufferSize(),
                                           nullptr,&groundVS));
        require(device->CreatePixelShader(floorPixel->GetBufferPointer(),floorPixel->GetBufferSize(),
                                          nullptr,&groundPS));
        auto hold=compile("psHold","ps_4_0");
        require(device->CreatePixelShader(hold->GetBufferPointer(),hold->GetBufferSize(),nullptr,&holdPS));
        static_assert(offsetof(Uniforms,spots)==32 && offsetof(Uniforms,wide)==224 && offsetof(Uniforms,fur)==240 &&
                      offsetof(Uniforms,hooks)==352 && sizeof(Uniforms)==384);
        buffer(D3D11_BIND_CONSTANT_BUFFER,sizeof(Uniforms),nullptr,&camera);
        D3D11_RASTERIZER_DESC rs{};
        rs.FillMode=D3D11_FILL_SOLID;rs.CullMode=D3D11_CULL_BACK;
        rs.FrontCounterClockwise=TRUE;rs.DepthClipEnable=TRUE;
        rs.MultisampleEnable=samples>1;
        require(device->CreateRasterizerState(&rs,&raster));
    }
    // Let go of the destination, so that its swap chain can be resized.
    void detach() {
        output.Reset();msaa.Reset();target.Reset();direct.Reset();depth.Reset();
        ctx->ClearState();
        ctx->Flush();
    }
    // Draw into another destination of any size on the same device.
    void attach(ID3D11Texture2D* destination) {
        ComPtr<ID3D11Device> device;
        ctx->GetDevice(&device);
        output=destination;
        D3D11_TEXTURE2D_DESC d{};
        output->GetDesc(&d);
        viewport={0,0,float(d.Width),float(d.Height),0,1};
        d.SampleDesc={samples,0};
        d.MiscFlags=0;
        d.BindFlags=D3D11_BIND_RENDER_TARGET;
        if(samples>1) require(device->CreateTexture2D(&d,nullptr,&msaa));
        require(device->CreateRenderTargetView(msaa?msaa.Get():destination,nullptr,&target));
        d.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;
        d.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        ComPtr<ID3D11Texture2D> z;
        require(device->CreateTexture2D(&d,nullptr,&z));
        require(device->CreateDepthStencilView(z.Get(),nullptr,&depth));
    }
    void draw(const View& view,const Posture& pose={},int cat=0) {
        stage.dress(cat,pose,{},0,surface,rig);
        begin();
        submit(uniforms(view,pose,cat,Shadows(view,pose)));
        part(0,stage.cat.indices.size());
        finish();
    }
    // Draws into another picture of the same size when one is given.
    void draw(float angle,const Scene& scene,const Shot& shot={},ID3D11Texture2D* picture=nullptr) {
        auto view=Stage::camera(angle,scene,shot);
        into=picture;
        const bool pair=scene.guest.cat>=0;
        if(pair) prepareGuest();
        else if(guestSkin) {guestSkin.Reset();Surface{}.swap(guest);}
        Shadows second(view,{});
        if(owner!=scene.cat) {
            std::swap(loose,visitor);
            owner=scene.cat;
        }
        loose.detail=visitor.detail=governor.detail();
        const auto before=std::chrono::steady_clock::now();
        auto shadows=stage.compose(view,scene,surface,&guest,&second,&loose,&visitor,shot);
        if(!picture) covered=stage.extent(view,scene,surface,guest,shadows,shot);
        governor.frame(std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-before).count());
        begin();
        auto constants=uniforms(view,scene.pose,scene.cat,shadows,pair?&second:nullptr);
        for(int i=0;i<2;i++) {
            if(scene.deck.hit[i].pad>=0) constants.litPads[i]=float(Console::litBase+scene.deck.hit[i].pad);
        }
        submit(constants);
        const size_t whole=count,desk=stage.deskAt(),bar=stage.barAt(),heart=stage.heartAt();
        if(shot.layer!=Shot::Cat && !Stage::peeks(scene,shot)) {
            part(shot.empty?desk:0,bar);
            if(!shot.empty) part(heart,whole);
        } else if(!shot.empty) {
            ctx->PSSetShader(holdPS.Get(),nullptr,0);
            if(scene.perched) part(bar,heart);
            else part(desk,bar);
            ctx->PSSetShader(ps.Get(),nullptr,0);
            part(0,desk);
            part(heart,whole);
        }
        if(pair) {
            ctx->UpdateSubresource(guestSkin.Get(),0,nullptr,guest.data(),0,0);
            constants=uniforms(view,scene.guest.pose,scene.guest.cat,shadows);
            ctx->UpdateSubresource(camera.Get(),0,nullptr,&constants,0,0);
            bindMesh(guestSkin.Get());
            ctx->DrawIndexed(UINT(stage.cat.indices.size()),0,0);
        }
        finish();
    }
    // Create the second stream while the incoming cat is still out of view.
    void prepareGuest() {
        if(guestSkin) return;
        ComPtr<ID3D11Device> device;
        ctx->GetDevice(&device);
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth=UINT(stage.cat.vertices.size()*sizeof(SurfacePoint));
        desc.BindFlags=D3D11_BIND_VERTEX_BUFFER;
        require(device->CreateBuffer(&desc,nullptr,&guestSkin));
    }
    bool holdsGuest() const {return guestSkin!=nullptr;}
private:
    Skeleton rig;
    // Only the desk window is keyed. The other picture lies over the desktop.
    bool backdrop() const {return green && !into;}
    Uniforms uniforms(const View& view,const Posture& pose,int cat,const Shadows& shadows,
                      const Shadows* second=nullptr) const {
        Uniforms u{view,pose.blink,pose.attention,pose.gazeX,pose.gazeY,{},{},pose.jaw,backdrop()?1.f:0.f,pose.pupil,pose.eyes.spark,pose.eyes.wide,pose.eyes.smile,pose.eyes.wink,pose.eyes.cross,green?forGreenScreen(breeds[cat].fur):breeds[cat].fur,{}};
        for(int i=0;i<2;i++) u.hooks[i]=shadows.hook[i];
        for(int i=0;i<5;i++) {
            u.spots[i]=shadows.spot[i];
            u.spots[5+i]=second?second->spot[i]:Shadows::Spot{0,0,1,0};
        }
        return u;
    }
    void begin() {
        const float solid=backdrop()?1.f:0.f,clear[4]={0,solid,0,solid};
        ID3D11RenderTargetView* rtv=target.Get();
        if(into && !msaa) {
            // Without a resolve step the other picture needs its own view.
            ComPtr<ID3D11Device> device;
            ctx->GetDevice(&device);
            require(device->CreateRenderTargetView(into,nullptr,&direct));
            rtv=direct.Get();
        }
        ctx->ClearRenderTargetView(rtv,clear);
        ctx->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH,1.f,0);
        ctx->OMSetRenderTargets(1,&rtv,depth.Get());
        ctx->RSSetViewports(1,&viewport);
        ctx->RSSetState(raster.Get());
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetConstantBuffers(0,1,camera.GetAddressOf());
        ctx->PSSetConstantBuffers(0,1,camera.GetAddressOf());
    }
    void bindMesh(ID3D11Buffer* stream) {
        UINT strides[]={sizeof(Vertex),sizeof(SurfacePoint)},offsets[]={0,0};
        ID3D11Buffer* streams[]={vertices.Get(),stream};
        ctx->IASetVertexBuffers(0,2,streams,strides,offsets);
    }
    void part(size_t first,size_t last) {
        if(first<last) ctx->DrawIndexed(UINT(last-first),UINT(first),0);
    }
    void submit(const Uniforms& constants) {
        D3D11_BOX region{0,0,0,UINT(surface.size()*sizeof(SurfacePoint)),1,1};
        ctx->UpdateSubresource(skin.Get(),0,&region,surface.data(),0,0);
        ctx->UpdateSubresource(camera.Get(),0,nullptr,&constants,0,0);
        ctx->IASetInputLayout(nullptr);
        ctx->VSSetShader(groundVS.Get(),nullptr,0);
        ctx->PSSetShader(groundPS.Get(),nullptr,0);
        ctx->Draw(3,0);
        ctx->IASetInputLayout(layout.Get());
        bindMesh(skin.Get());
        ctx->IASetIndexBuffer(indices.Get(),DXGI_FORMAT_R32_UINT,0);
        ctx->VSSetShader(vs.Get(),nullptr,0);
        ctx->PSSetShader(ps.Get(),nullptr,0);
    }
    void finish() {
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        if(msaa) ctx->ResolveSubresource(into?into:output.Get(),0,msaa.Get(),0,DXGI_FORMAT_B8G8R8A8_UNORM);
        into=nullptr;direct.Reset();
    }
};
} // namespace paw::npr
