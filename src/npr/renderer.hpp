#pragma once
#include "stage.hpp"
#include "npr_shader.hpp"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <cstddef>
#include <cstdio>
#include <string>

namespace paw::npr {
using Microsoft::WRL::ComPtr;
class Renderer {
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<ID3D11VertexShader> vs,groundVS;
    ComPtr<ID3D11PixelShader> ps,groundPS;
    ComPtr<ID3D11InputLayout> layout;
    struct Uniforms {View view;float blink,attention,gazeX,gazeY;Shadows shadows;};
    Stage stage;
    Surface surface;
    ComPtr<ID3D11Buffer> vertices,skin,indices,camera;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11Texture2D> output,msaa;
    ComPtr<ID3D11RenderTargetView> target;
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
            PAINT_ID(Eye) PAINT_ID(Nose) PAINT_ID(Whisker) PAINT_ID(Tail) PAINT_ID(Prop)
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
    UINT sampleCount() const {return samples;}
    Renderer(ID3D11Device* device,ID3D11Texture2D* destination,UINT maxSamples=4)
      :output(destination) {
        device->GetImmediateContext(&ctx);
        D3D11_TEXTURE2D_DESC d{};
        output->GetDesc(&d);
        viewport={0,0,float(d.Width),float(d.Height),0,1};
        for(UINT n:{4u,2u}){
            UINT colorLevels=0,depthLevels=0;
            if(n<=maxSamples &&
               SUCCEEDED(device->CheckMultisampleQualityLevels(d.Format,n,&colorLevels)) && colorLevels &&
               SUCCEEDED(device->CheckMultisampleQualityLevels(DXGI_FORMAT_D24_UNORM_S8_UINT,n,&depthLevels)) &&
               depthLevels) {samples=n;break;}
        }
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
        auto vertex=compile("vsMain","vs_4_0"),pixel=compile("psMain","ps_4_0");
        require(device->CreateVertexShader(vertex->GetBufferPointer(),vertex->GetBufferSize(),nullptr,&vs));
        require(device->CreatePixelShader(pixel->GetBufferPointer(),pixel->GetBufferSize(),nullptr,&ps));
        const D3D11_INPUT_ELEMENT_DESC format[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,offsetof(Vertex,p),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"POSITION",1,DXGI_FORMAT_R32G32B32_FLOAT,1,offsetof(SurfacePoint,p),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,1,offsetof(SurfacePoint,n),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32B32_FLOAT,0,offsetof(Vertex,u),D3D11_INPUT_PER_VERTEX_DATA,0}};
        require(device->CreateInputLayout(format,4,vertex->GetBufferPointer(),vertex->GetBufferSize(),&layout));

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
        static_assert(offsetof(Uniforms,shadows)==32 && sizeof(Uniforms)==112);
        buffer(D3D11_BIND_CONSTANT_BUFFER,sizeof(Uniforms),nullptr,&camera);
        D3D11_RASTERIZER_DESC rs{};
        rs.FillMode=D3D11_FILL_SOLID;rs.CullMode=D3D11_CULL_BACK;
        rs.FrontCounterClockwise=TRUE;rs.DepthClipEnable=TRUE;
        rs.MultisampleEnable=samples>1;
        require(device->CreateRasterizerState(&rs,&raster));
    }
    void draw(const View& view,const Posture& pose={}) {
        deform(stage.cat,pose,surface);
        submit(view,pose,Shadows(view,pose),UINT(stage.cat.indices.size()));
    }
    void draw(float angle,const Scene& scene) {
        auto view=Stage::camera(angle,scene);
        auto shadows=stage.compose(view,scene,surface);
        submit(view,scene.pose,shadows,count);
    }
private:
    void submit(const View& view,const Posture& pose,Shadows shadows,UINT elements) {
        D3D11_BOX region{0,0,0,UINT(surface.size()*sizeof(SurfacePoint)),1,1};
        ctx->UpdateSubresource(skin.Get(),0,&region,surface.data(),0,0);
        const float clear[4]{};
        ctx->ClearRenderTargetView(target.Get(),clear);
        ctx->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH,1.f,0);
        ctx->OMSetRenderTargets(1,target.GetAddressOf(),depth.Get());
        ctx->RSSetViewports(1,&viewport);
        ctx->RSSetState(raster.Get());
        const Uniforms uniforms{view,pose.blink,pose.attention,pose.gazeX,pose.gazeY,shadows};
        ctx->UpdateSubresource(camera.Get(),0,nullptr,&uniforms,0,0);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->IASetInputLayout(nullptr);
        ctx->VSSetConstantBuffers(0,1,camera.GetAddressOf());
        ctx->PSSetConstantBuffers(0,1,camera.GetAddressOf());
        ctx->VSSetShader(groundVS.Get(),nullptr,0);
        ctx->PSSetShader(groundPS.Get(),nullptr,0);
        ctx->Draw(3,0);
        UINT strides[]={sizeof(Vertex),sizeof(SurfacePoint)},offsets[]={0,0};
        ID3D11Buffer* streams[]={vertices.Get(),skin.Get()};
        ctx->IASetInputLayout(layout.Get());
        ctx->IASetVertexBuffers(0,2,streams,strides,offsets);
        ctx->IASetIndexBuffer(indices.Get(),DXGI_FORMAT_R32_UINT,0);
        ctx->VSSetShader(vs.Get(),nullptr,0);
        ctx->PSSetShader(ps.Get(),nullptr,0);
        ctx->DrawIndexed(elements,0,0);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        if(msaa) ctx->ResolveSubresource(output.Get(),0,msaa.Get(),0,DXGI_FORMAT_B8G8R8A8_UNORM);
    }
};
} // namespace paw::npr
