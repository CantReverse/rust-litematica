#pragma once
static unsigned dx11Test() {
    using Microsoft::WRL::ComPtr;
    // This primitive color check predates configurable transparency. Give it
    // an explicit opacity instead of assuming the product's default setting.
    const int priorTransparency=ghost_settings::transparency.exchange(0);
    HWND window=CreateWindowExW(0,L"STATIC",L"DX11 regression",WS_POPUP,0,0,256,256,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    DXGI_SWAP_CHAIN_DESC desc{};desc.BufferCount=1;desc.BufferDesc.Width=desc.BufferDesc.Height=256;
    desc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.OutputWindow=window;desc.SampleDesc.Count=1;desc.Windowed=TRUE;
    ComPtr<IDXGISwapChain> swap;ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;
    if(FAILED(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&desc,&swap,&device,nullptr,&context))) {DestroyWindow(window);ghost_settings::transparency.store(priorTransparency);return 1;}
    unsigned failures=0;
    drizzy::overlay::D3D11Overlay overlay;
    for(unsigned iteration=0;iteration<2;++iteration) {
        ComPtr<ID3D11Texture2D> buffer;swap->GetBuffer(0,IID_PPV_ARGS(&buffer));
        ComPtr<ID3D11RenderTargetView> rtv;device->CreateRenderTargetView(buffer.Get(),nullptr,&rtv);
        const float clear[]{0,0,0,1};context->ClearRenderTargetView(rtv.Get(),clear);
        context->OMSetRenderTargets(1,rtv.GetAddressOf(),nullptr);
        D3D11_VIEWPORT vp{0,0,123,124,0,1};context->RSSetViewports(1,&vp);
        ghost_geometry::Face face;face.state=preview::State::Incorrect;
        face.points={{128,128},{240,128},{240,240},{128,240}};
        ghost_geometry::Face foundation;foundation.foundation=foundation.foundationTop=true;foundation.points={{16,156},{100,156},{100,240},{16,240}};
        dx11_bridge::record({face,foundation},256,256,"");
        const drizzy::DrawList* lists[]{&dx11_bridge::list};drizzy::DrawData data{lists,1,{256,256}};
        failures+=!overlay.Render(swap.Get(),data);
        D3D11_VIEWPORT restored{};UINT count=1;context->RSGetViewports(&count,&restored);
        failures+=restored.Width!=123||restored.Height!=124;
        ComPtr<ID3D11RenderTargetView> saved;context->OMGetRenderTargets(1,&saved,nullptr);failures+=saved.Get()!=rtv.Get();saved.Reset();
        D3D11_TEXTURE2D_DESC stagingDesc{};buffer->GetDesc(&stagingDesc);stagingDesc.Usage=D3D11_USAGE_STAGING;
        stagingDesc.BindFlags=0;stagingDesc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;stagingDesc.MiscFlags=0;
        ComPtr<ID3D11Texture2D> staging;device->CreateTexture2D(&stagingDesc,nullptr,&staging);
        if(!staging){++failures;}else {
            context->CopyResource(staging.Get(),buffer.Get());D3D11_MAPPED_SUBRESOURCE map{};
            if(FAILED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&map)))++failures;
            else {const auto* pixel=static_cast<unsigned char*>(map.pData)+180*map.RowPitch+180*4;
                failures+=pixel[0]<=pixel[1]||pixel[0]<10;
                const auto* topPixel=static_cast<unsigned char*>(map.pData)+200*map.RowPitch+50*4;
                failures+=topPixel[2]<=topPixel[0]+10||topPixel[2]<40;
                context->Unmap(staging.Get(),0);}
        }
        context->OMSetRenderTargets(0,nullptr,nullptr);rtv.Reset();buffer.Reset();staging.Reset();
        overlay.OnResizeBuffers();failures+=FAILED(swap->ResizeBuffers(1,256,256,DXGI_FORMAT_UNKNOWN,0));
    }
    // Exercise the exact slot replacement/restoration mechanism without game reads.
    void* before=(*reinterpret_cast<void***>(swap.Get()))[8];
    failures+=!dx11_bridge::presentSlot.install(swap.Get(),8,reinterpret_cast<void*>(&dx11_bridge::present));
    failures+=FAILED(swap->Present(0,DXGI_PRESENT_TEST));
    dx11_bridge::presentSlot.remove();
    failures+=(*reinterpret_cast<void***>(swap.Get()))[8]!=before;
    overlay.Shutdown();context->ClearState();context.Reset();swap.Reset();device.Reset();DestroyWindow(window);
    ghost_settings::transparency.store(priorTransparency);
    std::cout<<"DX11 GPU red polygon/readback, state restoration, resize, hook forwarding/restoration: "<<(failures?"FAIL":"PASS")<<"\n";
    return failures;
}
