#pragma once
#include "model_renderer.h"
#include "drizzy/backend_d3d11.h"

namespace ui_layer_surface {
using Microsoft::WRL::ComPtr;
struct Surface {
    ComPtr<ID3D11RenderTargetView> rtv;
    unsigned width=0,height=0;
    drizzy::ColorEncoding encoding=drizzy::ColorEncoding::Srgb;
};
inline bool inspect(ID3D11DeviceContext* context,unsigned screenWidth,unsigned screenHeight,Surface& out){
    out={};if(!context||!screenWidth||!screenHeight)return false;
    ComPtr<ID3D11RenderTargetView> views[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT];ID3D11RenderTargetView* raw[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
    context->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT,raw,nullptr);
    for(unsigned n=0;n<D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT;++n)views[n].Attach(raw[n]);
    if(!views[0])return false;for(unsigned n=1;n<D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT;++n)if(views[n])return false;
    ComPtr<ID3D11Resource> resource;views[0]->GetResource(&resource);ComPtr<ID3D11Texture2D> texture;if(FAILED(resource.As(&texture)))return false;
    D3D11_TEXTURE2D_DESC desc{};texture->GetDesc(&desc);D3D11_RENDER_TARGET_VIEW_DESC view{};views[0]->GetDesc(&view);
    if(desc.ArraySize!=1||(view.ViewDimension!=D3D11_RTV_DIMENSION_TEXTURE2D&&view.ViewDimension!=D3D11_RTV_DIMENSION_TEXTURE2DMS))return false;
    const unsigned mip=view.ViewDimension==D3D11_RTV_DIMENSION_TEXTURE2D?view.Texture2D.MipSlice:0;
    const unsigned width=(std::max)(1u,desc.Width>>mip),height=(std::max)(1u,desc.Height>>mip);
    const double sx=double(width)/screenWidth,sy=double(height)/screenHeight;
    if(width<64||height<64||width>16384||height>16384||sx<.2||sx>4||std::abs(sx-sy)>.01*(std::max)(sx,sy))return false;
    switch(view.Format){
    case DXGI_FORMAT_R8G8B8A8_UNORM:case DXGI_FORMAT_B8G8R8A8_UNORM:case DXGI_FORMAT_B8G8R8X8_UNORM:break;
    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB:case DXGI_FORMAT_R16G16B16A16_FLOAT:out.encoding=drizzy::ColorEncoding::SrgbLinear;break;
    default:return false;
    }
    out.rtv=views[0];out.width=width;out.height=height;return true;
}
class Painter {
    ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext1> context;ComPtr<ID3DDeviceContextState> isolated;
public:
    void reset(){isolated.Reset();context.Reset();device.Reset();}
    bool initialize(ID3D11Device* input){
        if(device.Get()==input&&isolated)return true;reset();if(!input)return false;
        ComPtr<ID3D11Device1> d;ComPtr<ID3D11DeviceContext> c;input->GetImmediateContext(&c);if(FAILED(input->QueryInterface(IID_PPV_ARGS(&d)))||FAILED(c.As(&context)))return false;
        const auto level=input->GetFeatureLevel();if(FAILED(d->CreateDeviceContextState(input->GetCreationFlags()&D3D11_CREATE_DEVICE_SINGLETHREADED,&level,1,D3D11_SDK_VERSION,__uuidof(ID3D11Device),nullptr,&isolated))){reset();return false;}device=input;return true;
    }
    bool paint(ID3D11Device* input,drizzy::d3d11::Renderer& renderer,const Surface& target,const drizzy::DrawData& data){
        if(!target.rtv||!initialize(input))return false;
        model_renderer::StateScope scope(context.Get(),isolated);context->OMSetRenderTargets(1,target.rtv.GetAddressOf(),nullptr);
        drizzy::d3d11::RenderParams params;params.colorEncoding=target.encoding;auto frame=data;frame.displaySize={static_cast<float>(target.width),static_cast<float>(target.height)};
        renderer.Render(frame,params);return true;
    }
};
}
