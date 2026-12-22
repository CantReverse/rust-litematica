#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
#include <source_location>

namespace layer_test {
struct Command {ui_layer_hook::EventFn callback;int id;};
static std::vector<Command> commands;
static unsigned nativeCalls=0,worldCalls=0;static bool inventory=false;
static std::function<void()> drawWorld,drawUI;
static void __fastcall queue(ui_layer_hook::EventFn callback,int id){commands.push_back({callback,id});}
static void __stdcall uiEvent(int){if(drawUI)drawUI();}
static std::uintptr_t __fastcall original(unsigned display){++nativeCalls;queue(&uiEvent,static_cast<int>(display));return 0x12340000u+display;}
static void world(){++worldCalls;if(drawWorld)drawWorld();}
static void flush(){auto pending=std::move(commands);commands.clear();for(auto c:pending)c.callback(c.id);}
}
int main(){
    using namespace layer_test;using Microsoft::WRL::ComPtr;
    unsigned failures=0;const auto check=[&](bool ok,std::source_location at=std::source_location::current()){if(!ok){++failures;std::cout<<"FAIL line="<<at.line()<<"\n";}};
    // The actual callback slot queues our GPU event before forwarding Unity's
    // display callback. No inventory/cursor state enters the production hook.
    void* slot=reinterpret_cast<void*>(&original);check(ui_layer_hook::start(&slot,reinterpret_cast<void*>(&original),&queue,&world));
    check(reinterpret_cast<ui_layer_hook::CanvasFn>(slot)(1)==0x12340001u);check(commands.size()==1);flush();check(worldCalls==0);
    ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;
    check(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context)));if(!device)return 2;
    drizzy::d3d11::Renderer backend;check(backend.Init({device.Get(),context.Get()}));ui_layer_surface::Painter painter;
    model_renderer::Renderer models;model_renderer::Target target;
    check(models.initialize(device.Get())&&models.target(target,400,300));
    context->OMSetRenderTargets(1,target.rtv.GetAddressOf(),nullptr);
    ui_layer_surface::Surface surface;check(ui_layer_surface::inspect(context.Get(),800,600,surface));check(surface.width==400&&surface.height==300);
    drizzy::DrawList ghostList,uiList;ghostList.Reset({0,0,400,300});ghostList.AddRectFilled({{16,16},{384,284}},drizzy::Rgba(40,200,70,220));
    const drizzy::DrawList* ghostLists[]{&ghostList};drizzy::DrawData ghostData{ghostLists,1,{400,300}};
    drawWorld=[&]{check(painter.paint(device.Get(),backend,surface,ghostData));};
    drawUI=[&]{
        uiList.Reset({0,0,400,300});
        if(inventory){uiList.AddRectFilled({{100,30},{210,270}},drizzy::Rgba(35,35,40,255));uiList.AddRectFilled({{210,30},{310,270}},drizzy::Rgba(200,40,40,128));uiList.AddRectFilled({{115,55},{190,62}},drizzy::Rgba(240,240,240,255));}
        uiList.AddRectFilled({{345,8},{390,12}},drizzy::Rgba(220,220,230,255));
        const drizzy::DrawList* uiLists[]{&uiList};const drizzy::DrawData data{uiLists,1,{400,300}};check(painter.paint(device.Get(),backend,surface,data));
    };
    const auto readback=[&]{
        D3D11_TEXTURE2D_DESC d{};target.color->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;ComPtr<ID3D11Texture2D> staging;check(SUCCEEDED(device->CreateTexture2D(&d,nullptr,&staging)));context->CopyResource(staging.Get(),target.color.Get());D3D11_MAPPED_SUBRESOURCE map{};std::vector<unsigned char> pixels(400*300*4);
        if(SUCCEEDED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&map))){for(unsigned y=0;y<300;++y)std::memcpy(pixels.data()+y*400*4,static_cast<unsigned char*>(map.pData)+y*map.RowPitch,400*4);context->Unmap(staging.Get(),0);}else check(false);return pixels;
    };
    const float clear[]{.08f,.08f,.08f,1};
    const auto frame=[&](bool open){inventory=open;context->ClearRenderTargetView(target.rtv.Get(),clear);const auto before=worldCalls;check(reinterpret_cast<ui_layer_hook::CanvasFn>(slot)(0)==0x12340000u);check(commands.size()==2&&commands.front().callback==reinterpret_cast<ui_layer_hook::EventFn>(ui_layer_hook::event.code)&&commands.back().callback==&uiEvent);flush();check(worldCalls==before+1);return readback();};
    const auto closed=frame(false),opened=frame(true),closedAgain=frame(false);check(closed==closedAgain);
    const auto pixel=[](const auto& image,unsigned x,unsigned y){std::array<unsigned char,4> p{};std::memcpy(p.data(),image.data()+(y*400+x)*4,4);return p;};
    check(pixel(closed,40,120)==pixel(opened,40,120)); // world remains exposed
    check(pixel(opened,140,120)==std::array<unsigned char,4>{35,35,40,255});
    check(pixel(opened,140,58)==std::array<unsigned char,4>{240,240,240,255});
    const auto blend=pixel(opened,250,120),worldPixel=pixel(closed,250,120);check(blend[0]>worldPixel[0]&&blend[1]>70&&blend[1]<worldPixel[1]);
    check(pixel(opened,360,10)==pixel(closed,360,10));
    // Preserve the caller's render target, viewport, topology and SRV slots.
    const D3D11_VIEWPORT sentinel{4,7,123,142,.2f,.8f};context->RSSetViewports(1,&sentinel);context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP);context->PSSetShaderResources(7,1,target.srv.GetAddressOf());
    // Use an independent sentinel SRV to avoid binding the output as input.
    model_renderer::Target sample;check(models.target(sample,64,64));context->PSSetShaderResources(7,1,sample.srv.GetAddressOf());
    check(painter.paint(device.Get(),backend,surface,ghostData));D3D11_VIEWPORT after{};UINT count=1;context->RSGetViewports(&count,&after);check(std::memcmp(&after,&sentinel,sizeof(after))==0);
    D3D11_PRIMITIVE_TOPOLOGY topology{};context->IAGetPrimitiveTopology(&topology);check(topology==D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP);ComPtr<ID3D11RenderTargetView> rtv;context->OMGetRenderTargets(1,&rtv,nullptr);check(rtv.Get()==target.rtv.Get());ComPtr<ID3D11ShaderResourceView> srv;context->PSGetShaderResources(7,1,&srv);check(srv.Get()==sample.srv.Get());
    ui_layer_surface::Surface invalid;check(!ui_layer_surface::inspect(context.Get(),800,800,invalid));context->OMSetRenderTargets(0,nullptr,nullptr);check(!ui_layer_surface::inspect(context.Get(),800,600,invalid));
    context->OMSetRenderTargets(1,target.rtv.GetAddressOf(),nullptr);painter.reset();check(painter.paint(device.Get(),backend,surface,ghostData));
    // A saved function pointer and already-queued event remain safe after stop.
    auto saved=reinterpret_cast<ui_layer_hook::CanvasFn>(slot);saved(0);auto savedEvent=commands.front();const auto calls=worldCalls;ui_layer_hook::stop();check(slot==reinterpret_cast<void*>(&original));flush();savedEvent.callback(savedEvent.id);check(worldCalls==calls);check(saved(3)==0x12340003u);flush();
    drawWorld={};drawUI={};context->ClearState();surface={};painter.reset();backend.Shutdown();
    // Physical DLL unload with delayed queued events, and late callers that
    // had loaded the replaced native slot before its restoration.
    for(unsigned cycle=0;cycle<8;++cycle){
        HMODULE module=LoadLibraryW(L"build/Release/ui_layer_probe.dll");check(module!=nullptr);if(!module)break;
        auto begin=reinterpret_cast<bool(*)(void**,void*,ui_layer_hook::QueueFn)>(GetProcAddress(module,"BeginLayerProbe"));auto stop=reinterpret_cast<void(*)()>(GetProcAddress(module,"StopLayerProbe"));auto readCalls=reinterpret_cast<unsigned(*)()>(GetProcAddress(module,"LayerProbeCalls"));
        check(begin&&stop&&readCalls);if(!begin||!stop||!readCalls){FreeLibrary(module);break;}
        check(begin(&slot,reinterpret_cast<void*>(&original),&queue));saved=reinterpret_cast<ui_layer_hook::CanvasFn>(slot);saved(0);check(commands.size()==2);savedEvent=commands.front();check(readCalls()==0);flush();check(readCalls()==1);saved(0);stop();FreeLibrary(module);check(GetModuleHandleW(L"ui_layer_probe.dll")==nullptr);flush();for(unsigned i=0;i<1000;++i)savedEvent.callback(savedEvent.id);check(saved(2)==0x12340002u);flush();
    }
    // Save native GPU evidence: ghost present with closed screen, under opaque
    // inventory panel/text and translucent panel, then unchanged after closing.
    Gdiplus::GdiplusStartupInput gdip;ULONG_PTR token=0;check(Gdiplus::GdiplusStartup(&token,&gdip,nullptr)==Gdiplus::Ok);
    {std::vector<BYTE> sheet(1200*340*4,255);const std::vector<unsigned char>* images[]{&closed,&opened,&closedAgain};for(unsigned col=0;col<3;++col)for(unsigned y=0;y<300;++y)for(unsigned x=0;x<400;++x){const auto p=(y*400+x)*4,o=((y+40)*1200+col*400+x)*4;for(unsigned k=0;k<3;++k)sheet[o+k]=(*images[col])[p+2-k];}
        Gdiplus::Bitmap bitmap(1200,340,4800,PixelFormat32bppARGB,sheet.data());Gdiplus::Graphics graphics(&bitmap);Gdiplus::Font label(L"Segoe UI",14);Gdiplus::SolidBrush brush(Gdiplus::Color(255,20,20,20));const wchar_t* labels[]{L"Screen closed: world guide visible",L"Screen open: guide behind panels/text",L"Screen closed: same guide restored"};for(unsigned col=0;col<3;++col)graphics.DrawString(labels[col],-1,&label,Gdiplus::PointF(static_cast<float>(col*400+12),8),&brush);
        UINT n=0,bytes=0;Gdiplus::GetImageEncodersSize(&n,&bytes);std::vector<BYTE> codecs(bytes);auto* encoders=reinterpret_cast<Gdiplus::ImageCodecInfo*>(codecs.data());Gdiplus::GetImageEncoders(n,bytes,encoders);CLSID png{};for(UINT i=0;i<n;++i)if(!std::wcscmp(encoders[i].MimeType,L"image/png"))png=encoders[i].Clsid;check(bitmap.Save(L"ui-layer-check.png",&png)==Gdiplus::Ok);
    }Gdiplus::GdiplusShutdown(token);
    std::cout<<"Actual callback/queue order and forwarding, screen open/close without hiding, GPU opaque/text/translucent layering, scaled intermediate target, state restoration, invalid targets, and 8 physical DLL unloads with delayed events/late slot callers: failures="<<failures<<"\n";return failures?1:0;
}
