#pragma once
#include "model_scene.h"
#include "model_shader.h"
#include <d3d11_1.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

namespace model_renderer {
using Microsoft::WRL::ComPtr;
struct Target {
    ComPtr<ID3D11Texture2D> color,depth;
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<ID3D11DepthStencilView> dsv;
    ComPtr<ID3D11ShaderResourceView> srv;
    ComPtr<ID3D11ShaderResourceView> depthSrv;
    ComPtr<ID3D11Texture2D> identity;
    ComPtr<ID3D11RenderTargetView> identityRtv;
    ComPtr<ID3D11ShaderResourceView> identitySrv;
    ComPtr<ID3D11Texture2D> surface,selection;
    ComPtr<ID3D11RenderTargetView> surfaceRtv,selectionRtv;
    ComPtr<ID3D11ShaderResourceView> surfaceSrv,selectionSrv;
    unsigned width=0,height=0;
};
// An isolated D3D11.1 context state preserves the entire caller pipeline,
// including dynamic shader linkage, vertex buffers, UAVs and render targets.
struct StateScope {
    ID3D11DeviceContext1* context;ComPtr<ID3DDeviceContextState>& isolated;ComPtr<ID3DDeviceContextState> saved;
    StateScope(ID3D11DeviceContext1* c,ComPtr<ID3DDeviceContextState>& s):context(c),isolated(s){context->SwapDeviceContextState(isolated.Get(),&saved);}
    ~StateScope(){context->OMSetRenderTargets(0,nullptr,nullptr);context->SwapDeviceContextState(saved.Get(),isolated.ReleaseAndGetAddressOf());}
};
class Renderer {
    struct Range {UINT count,first;INT base;};
    struct GPUInstance {float position[4],rotation[4],color[4],surface[4];};
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext1> context;
    ComPtr<ID3DDeviceContextState> isolated;
    ComPtr<ID3D11VertexShader> vs;ComPtr<ID3D11PixelShader> ps,depthPs;
    ComPtr<ID3D11VertexShader> outlineVs;ComPtr<ID3D11PixelShader> outlinePs;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11Buffer> vertices,indices,instances,constants,materialConstants,visibilityConstants;
    ComPtr<ID3D11SamplerState> sampler;
    std::vector<ComPtr<ID3D11ShaderResourceView>> textureViews;
    ComPtr<ID3D11ShaderResourceView> whiteTexture,neutralNormal;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11DepthStencilState> depthState;
    std::vector<Range> ranges;
public:
    std::string error;
    unsigned lastInstances=0,lastDrawCalls=0;
    void reset(){device.Reset();context.Reset();isolated.Reset();vs.Reset();ps.Reset();depthPs.Reset();outlineVs.Reset();outlinePs.Reset();layout.Reset();vertices.Reset();indices.Reset();instances.Reset();constants.Reset();materialConstants.Reset();visibilityConstants.Reset();sampler.Reset();textureViews.clear();whiteTexture.Reset();neutralNormal.Reset();raster.Reset();depthState.Reset();ranges.clear();}
    bool initialize(ID3D11Device* input){
        if(input==device.Get()&&vs)return true;
        reset();if(!input)return false;device=input;
        ComPtr<ID3D11Device1> d1;ComPtr<ID3D11DeviceContext> caller;device->GetImmediateContext(&caller);
        if(FAILED(device.As(&d1))||FAILED(caller.As(&context))){error="D3D11.1 context unavailable";reset();return false;}
        const auto level=device->GetFeatureLevel();
        if(FAILED(d1->CreateDeviceContextState(device->GetCreationFlags()&D3D11_CREATE_DEVICE_SINGLETHREADED,&level,1,D3D11_SDK_VERSION,__uuidof(ID3D11Device),nullptr,&isolated))){error="Cannot isolate model renderer state";reset();return false;}
        ComPtr<ID3DBlob> v,p,diagnostics;
        const auto compile=[&](const char* entry,const char* profile,ComPtr<ID3DBlob>& blob){const HRESULT hr=D3DCompile(materialShader,sizeof(materialShader),"embedded-model-shader",nullptr,nullptr,entry,profile,D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&blob,&diagnostics);if(FAILED(hr)){error=diagnostics?std::string(static_cast<const char*>(diagnostics->GetBufferPointer()),diagnostics->GetBufferSize()):"Model shader compilation failed";return false;}return true;};
        if(!compile("VSMain","vs_5_0",v)||!compile("PSMain","ps_5_0",p)){reset();return false;}
        const D3D11_INPUT_ELEMENT_DESC elements[]{
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TANGENT",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,40,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",1,DXGI_FORMAT_R32G32_FLOAT,0,48,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,56,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"POSITION",1,DXGI_FORMAT_R32G32B32A32_FLOAT,1,0,D3D11_INPUT_PER_INSTANCE_DATA,1},
            {"TEXCOORD",2,DXGI_FORMAT_R32G32B32A32_FLOAT,1,16,D3D11_INPUT_PER_INSTANCE_DATA,1},
            {"COLOR",1,DXGI_FORMAT_R32G32B32A32_FLOAT,1,32,D3D11_INPUT_PER_INSTANCE_DATA,1},
            {"TEXCOORD",3,DXGI_FORMAT_R32G32B32A32_FLOAT,1,48,D3D11_INPUT_PER_INSTANCE_DATA,1}};
        bool ok=SUCCEEDED(device->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vs))&&SUCCEEDED(device->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&ps))&&SUCCEEDED(device->CreateInputLayout(elements,10,v->GetBufferPointer(),v->GetBufferSize(),&layout));
        ComPtr<ID3DBlob> dp;if(!compile("PSDepth","ps_5_0",dp)){reset();return false;}
        ok=ok&&SUCCEEDED(device->CreatePixelShader(dp->GetBufferPointer(),dp->GetBufferSize(),nullptr,&depthPs));
        ComPtr<ID3DBlob> ov,op;
        if(FAILED(D3DCompile(outlineShader,sizeof(outlineShader),"target-outline",nullptr,nullptr,"VSMain","vs_5_0",D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&ov,&diagnostics))||
           FAILED(D3DCompile(outlineShader,sizeof(outlineShader),"target-outline",nullptr,nullptr,"PSMain","ps_5_0",D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&op,&diagnostics))){error=diagnostics?std::string(static_cast<const char*>(diagnostics->GetBufferPointer()),diagnostics->GetBufferSize()):"Cannot compile target outline";reset();return false;}
        ok=ok&&SUCCEEDED(device->CreateVertexShader(ov->GetBufferPointer(),ov->GetBufferSize(),nullptr,&outlineVs))&&SUCCEEDED(device->CreatePixelShader(op->GetBufferPointer(),op->GetBufferSize(),nullptr,&outlinePs));
        if(model_mesh::all().size()!=144){error="Embedded model/texture catalog unavailable";reset();return false;}
        std::vector<model_mesh::Vertex> vv;std::vector<std::uint32_t> ii;
        for(const auto& m:model_mesh::all()){
            ranges.push_back({static_cast<UINT>(m.indices.size()),static_cast<UINT>(ii.size()),static_cast<INT>(vv.size())});
            vv.insert(vv.end(),m.vertices.begin(),m.vertices.end());ii.insert(ii.end(),m.indices.begin(),m.indices.end());
        }
        const auto immutable=[&](const void* data,UINT bytes,UINT bind,ComPtr<ID3D11Buffer>& buffer){D3D11_BUFFER_DESC d{};d.ByteWidth=bytes;d.Usage=D3D11_USAGE_IMMUTABLE;d.BindFlags=bind;D3D11_SUBRESOURCE_DATA init{data,0,0};return SUCCEEDED(device->CreateBuffer(&d,&init,&buffer));};
        ok=ok&&immutable(vv.data(),static_cast<UINT>(vv.size()*sizeof(vv[0])),D3D11_BIND_VERTEX_BUFFER,vertices)&&immutable(ii.data(),static_cast<UINT>(ii.size()*sizeof(ii[0])),D3D11_BIND_INDEX_BUFFER,indices);
        D3D11_BUFFER_DESC d{};d.ByteWidth=16384*sizeof(GPUInstance);d.Usage=D3D11_USAGE_DYNAMIC;d.BindFlags=D3D11_BIND_VERTEX_BUFFER;d.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;ok=ok&&SUCCEEDED(device->CreateBuffer(&d,nullptr,&instances));
        d.ByteWidth=64;d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;ok=ok&&SUCCEEDED(device->CreateBuffer(&d,nullptr,&constants))&&SUCCEEDED(device->CreateBuffer(&d,nullptr,&materialConstants));
        d.ByteWidth=16;ok=ok&&SUCCEEDED(device->CreateBuffer(&d,nullptr,&visibilityConstants));
        D3D11_SAMPLER_DESC sd{};sd.Filter=D3D11_FILTER_ANISOTROPIC;sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;sd.MaxAnisotropy=8;sd.MaxLOD=D3D11_FLOAT32_MAX;sd.ComparisonFunc=D3D11_COMPARISON_NEVER;
        ok=ok&&SUCCEEDED(device->CreateSamplerState(&sd,&sampler));
        const auto solid=[&](std::uint32_t rgba,ComPtr<ID3D11ShaderResourceView>& view){D3D11_TEXTURE2D_DESC td{};td.Width=td.Height=td.MipLevels=td.ArraySize=td.SampleDesc.Count=1;td.Format=DXGI_FORMAT_R8G8B8A8_UNORM;td.Usage=D3D11_USAGE_IMMUTABLE;td.BindFlags=D3D11_BIND_SHADER_RESOURCE;D3D11_SUBRESOURCE_DATA data{&rgba,4,4};ComPtr<ID3D11Texture2D> t;return SUCCEEDED(device->CreateTexture2D(&td,&data,&t))&&SUCCEEDED(device->CreateShaderResourceView(t.Get(),nullptr,&view));};
        ok=ok&&solid(0xffffffffu,whiteTexture)&&solid(0x80ff80ffu,neutralNormal);textureViews.resize(model_mesh::textures().size());
        D3D11_RASTERIZER_DESC r{};r.FillMode=D3D11_FILL_SOLID;r.CullMode=D3D11_CULL_NONE;r.DepthClipEnable=TRUE;ok=ok&&SUCCEEDED(device->CreateRasterizerState(&r,&raster));
        D3D11_DEPTH_STENCIL_DESC ds{};ds.DepthEnable=TRUE;ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;ds.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;ok=ok&&SUCCEEDED(device->CreateDepthStencilState(&ds,&depthState));
        if(!ok){error="Cannot allocate model renderer resources";reset();}else error.clear();return ok;
    }
    ID3D11ShaderResourceView* texture(std::uint32_t index,unsigned slot){
        if(index==0xffffffffu)return slot==1?neutralNormal.Get():whiteTexture.Get();
        if(index>=textureViews.size())return nullptr;
        auto& view=textureViews[index];if(view)return view.Get();
        const auto& t=model_mesh::textures()[index];std::vector<D3D11_SUBRESOURCE_DATA> levels;std::size_t offset=0;
        const bool rgba=t.format==28||t.format==29;
        const unsigned block=t.format==71||t.format==72||t.format==80?8:16;
        unsigned w=t.width,h=t.height;
        for(unsigned mip=0;mip<t.mips;++mip){
            const unsigned pitch=rgba?w*4:((w+3)/4)*block,rows=rgba?h:(h+3)/4;const auto bytes=static_cast<std::size_t>(pitch)*rows;
            if(offset>t.data.size()||bytes>t.data.size()-offset){error="Invalid embedded texture mip chain";return nullptr;}
            levels.push_back({t.data.data()+offset,pitch,static_cast<UINT>(bytes)});offset+=bytes;w=(std::max)(1u,w/2);h=(std::max)(1u,h/2);
        }
        D3D11_TEXTURE2D_DESC td{};td.Width=t.width;td.Height=t.height;td.MipLevels=t.mips;td.ArraySize=td.SampleDesc.Count=1;td.Format=static_cast<DXGI_FORMAT>(t.format);td.Usage=D3D11_USAGE_IMMUTABLE;td.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        ComPtr<ID3D11Texture2D> image;if(FAILED(device->CreateTexture2D(&td,levels.data(),&image))||FAILED(device->CreateShaderResourceView(image.Get(),nullptr,&view))){error="Cannot allocate game texture";return nullptr;}
        return view.Get();
    }
    bool target(Target& t,unsigned width,unsigned height){
        if(t.width==width&&t.height==height&&t.color&&t.rtv&&t.dsv){ComPtr<ID3D11Device> d;t.color->GetDevice(&d);if(d.Get()==device.Get())return true;}
        t={};if(!width||!height||width>16384||height>16384)return false;
        D3D11_TEXTURE2D_DESC d{};d.Width=width;d.Height=height;d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
        if(FAILED(device->CreateTexture2D(&d,nullptr,&t.color))||FAILED(device->CreateRenderTargetView(t.color.Get(),nullptr,&t.rtv))||FAILED(device->CreateShaderResourceView(t.color.Get(),nullptr,&t.srv)))return false;
        d.Format=DXGI_FORMAT_R32_TYPELESS;d.BindFlags=D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE;
        D3D11_DEPTH_STENCIL_VIEW_DESC ds{};ds.Format=DXGI_FORMAT_D32_FLOAT;ds.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
        D3D11_SHADER_RESOURCE_VIEW_DESC sr{};sr.Format=DXGI_FORMAT_R32_FLOAT;sr.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;sr.Texture2D.MipLevels=1;
        if(FAILED(device->CreateTexture2D(&d,nullptr,&t.depth))||FAILED(device->CreateDepthStencilView(t.depth.Get(),&ds,&t.dsv))||FAILED(device->CreateShaderResourceView(t.depth.Get(),&sr,&t.depthSrv)))return false;
        t.width=width;t.height=height;return true;
    }
    bool render(ID3D11Device* input,const std::vector<model_scene::Instance>& source,const ghost_geometry::Matrix& matrix,unsigned width,unsigned height,Target& t,ID3D11ShaderResourceView* occlusion=nullptr,bool depthOnly=false,bool capture=false,ID3D11ShaderResourceView* identities=nullptr){
        lastInstances=lastDrawCalls=0;
        if(source.size()>(depthOnly?16384u:4096u)){error="Model instance budget exceeded";return false;}
        if(!initialize(input)||!target(t,width,height))return false;
        if(depthOnly&&!t.identitySrv){
            D3D11_TEXTURE2D_DESC d{};d.Width=width;d.Height=height;d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;d.Format=DXGI_FORMAT_R32_UINT;d.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
            if(FAILED(device->CreateTexture2D(&d,nullptr,&t.identity))||FAILED(device->CreateRenderTargetView(t.identity.Get(),nullptr,&t.identityRtv))||FAILED(device->CreateShaderResourceView(t.identity.Get(),nullptr,&t.identitySrv))){error="Cannot allocate world surface identities";return false;}
        }
        std::vector<model_scene::Instance> ordered=source;
        std::erase_if(ordered,[&](const auto& i){return i.mesh<0||static_cast<std::size_t>(i.mesh)>=ranges.size();});
        const bool outline=!depthOnly&&std::any_of(ordered.begin(),ordered.end(),[](const auto& i){return i.focus>.5f;});
        if(outline&&!t.selectionSrv){
            t.surface.Reset();t.surfaceRtv.Reset();t.surfaceSrv.Reset();t.selection.Reset();t.selectionRtv.Reset();t.selectionSrv.Reset();
            D3D11_TEXTURE2D_DESC desc{};desc.Width=width;desc.Height=height;desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
            bool ok=SUCCEEDED(device->CreateTexture2D(&desc,nullptr,&t.surface))&&SUCCEEDED(device->CreateRenderTargetView(t.surface.Get(),nullptr,&t.surfaceRtv))&&SUCCEEDED(device->CreateShaderResourceView(t.surface.Get(),nullptr,&t.surfaceSrv));
            desc.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;ok=ok&&SUCCEEDED(device->CreateTexture2D(&desc,nullptr,&t.selection))&&SUCCEEDED(device->CreateRenderTargetView(t.selection.Get(),nullptr,&t.selectionRtv))&&SUCCEEDED(device->CreateShaderResourceView(t.selection.Get(),nullptr,&t.selectionSrv));
            if(!ok){error="Cannot allocate target outline";return false;}
        }
        std::stable_sort(ordered.begin(),ordered.end(),[](const auto& a,const auto& b){return a.layer!=b.layer?a.layer<b.layer:a.mesh<b.mesh;});
        StateScope scope(context.Get(),isolated);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if(FAILED(context->Map(constants.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped)))return false;
        auto* camera=static_cast<float*>(mapped.pData);for(unsigned k=0;k<16;++k)camera[k]=static_cast<float>(matrix[k]);context->Unmap(constants.Get(),0);
        if(FAILED(context->Map(visibilityConstants.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped)))return false;
        const float visibility[]{1.f/width,1.f/height,occlusion?(identities?2.f:1.f):0.f,(capture&&!identities)?0.000002f:-0.0000001f};
        std::memcpy(mapped.pData,visibility,sizeof(visibility));context->Unmap(visibilityConstants.Get(),0);
        context->PSSetConstantBuffers(2,1,visibilityConstants.GetAddressOf());context->PSSetShaderResources(4,1,&occlusion);
        context->PSSetShaderResources(5,1,&identities);
        if(!ordered.empty()){
            if(FAILED(context->Map(instances.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped)))return false;
            auto* dst=static_cast<GPUInstance*>(mapped.pData);
            for(const auto& i:ordered){
                *dst={{static_cast<float>(i.position.x),static_cast<float>(i.position.y),static_cast<float>(i.position.z),1},
                    {static_cast<float>(i.rotation.x),static_cast<float>(i.rotation.y),static_cast<float>(i.rotation.z),static_cast<float>(i.rotation.w)},
                    {i.color[0],i.color[1],i.color[2],i.color[3]}, {i.accent,i.focus,static_cast<float>(i.identity),0}};++dst;
            }
            context->Unmap(instances.Get(),0);
        }
        const float clear[]{0,0,0,0};context->ClearRenderTargetView(t.rtv.Get(),clear);
        context->ClearDepthStencilView(t.dsv.Get(),D3D11_CLEAR_DEPTH,1,0);
        if(depthOnly){context->ClearRenderTargetView(t.identityRtv.Get(),clear);context->OMSetRenderTargets(1,t.identityRtv.GetAddressOf(),t.dsv.Get());}
        else if(outline){context->ClearRenderTargetView(t.surfaceRtv.Get(),clear);context->ClearRenderTargetView(t.selectionRtv.Get(),clear);ID3D11RenderTargetView* rtvs[]{t.surfaceRtv.Get(),t.selectionRtv.Get()};context->OMSetRenderTargets(2,rtvs,t.dsv.Get());}
        else context->OMSetRenderTargets(1,t.rtv.GetAddressOf(),t.dsv.Get());
        context->OMSetDepthStencilState(depthState.Get(),0);context->OMSetBlendState(nullptr,nullptr,0xffffffff);
        const D3D11_VIEWPORT vp{0,0,static_cast<float>(width),static_cast<float>(height),0,1};context->RSSetViewports(1,&vp);context->RSSetState(raster.Get());
        context->IASetInputLayout(layout.Get());context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ID3D11Buffer* buffers[]{vertices.Get(),instances.Get()};const UINT strides[]{sizeof(model_mesh::Vertex),sizeof(GPUInstance)},offsets[]{0,0};context->IASetVertexBuffers(0,2,buffers,strides,offsets);context->IASetIndexBuffer(indices.Get(),DXGI_FORMAT_R32_UINT,0);
        context->VSSetShader(vs.Get(),nullptr,0);context->VSSetConstantBuffers(0,1,constants.GetAddressOf());context->PSSetShader(depthOnly?depthPs.Get():ps.Get(),nullptr,0);context->PSSetConstantBuffers(1,1,materialConstants.GetAddressOf());context->PSSetSamplers(0,1,sampler.GetAddressOf());context->GSSetShader(nullptr,nullptr,0);context->HSSetShader(nullptr,nullptr,0);context->DSSetShader(nullptr,nullptr,0);
        unsigned priorLayer=~0u;
        for(std::size_t start=0;start<ordered.size();){
            const auto& item=ordered[start];if(!depthOnly&&item.layer!=priorLayer){context->ClearDepthStencilView(t.dsv.Get(),D3D11_CLEAR_DEPTH,1,0);priorLayer=item.layer;}
            auto end=start+1;while(end<ordered.size()&&ordered[end].layer==item.layer&&ordered[end].mesh==item.mesh)++end;
            const auto& range=ranges[item.mesh];
            for(const auto& group:model_mesh::all()[item.mesh].groups){
                const auto& material=model_mesh::materials()[group.material];ID3D11ShaderResourceView* views[4]{};
                for(unsigned k=0;k<4;++k){views[k]=texture(material.textures[k],k);if(!views[k])return false;}
                if(FAILED(context->Map(materialConstants.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped)))return false;
                std::memcpy(mapped.pData,material.uv,64);context->Unmap(materialConstants.Get(),0);context->PSSetShaderResources(0,4,views);
                context->DrawIndexedInstanced(group.count,static_cast<UINT>(end-start),range.first+group.first,range.base,static_cast<UINT>(start));++lastDrawCalls;
            }
            start=end;
        }
        if(outline){
            context->OMSetRenderTargets(1,t.rtv.GetAddressOf(),nullptr);
            context->IASetInputLayout(nullptr);context->VSSetShader(outlineVs.Get(),nullptr,0);context->PSSetShader(outlinePs.Get(),nullptr,0);
            ID3D11ShaderResourceView* views[]{t.surfaceSrv.Get(),t.selectionSrv.Get()};context->PSSetShaderResources(0,2,views);context->Draw(3,0);++lastDrawCalls;
            ID3D11ShaderResourceView* empty[]{nullptr,nullptr};context->PSSetShaderResources(0,2,empty);
        }
        lastInstances=static_cast<unsigned>(ordered.size());return true;
    }
};
}
