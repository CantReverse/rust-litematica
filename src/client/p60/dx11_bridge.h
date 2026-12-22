#pragma once
#include "drizzy/overlay_d3d11.h"
#include "drizzy/font.h"
#include <mutex>
#include <atomic>
#include <chrono>

#include "callback_gate.h"
#include "construction_menu.h"
#include "model_renderer.h"
#include "game_ui_visibility.h"
#include "ui_layer_hook.h"
#include "ui_layer_profile.h"
#include "ui_layer_surface.h"

namespace dx11_bridge {
using PresentFn=HRESULT (STDMETHODCALLTYPE*)(IDXGISwapChain*,UINT,UINT);
using ResizeFn=HRESULT (STDMETHODCALLTYPE*)(IDXGISwapChain*,UINT,UINT,UINT,DXGI_FORMAT,UINT);
struct Slot {
    void** address=nullptr;void* original=nullptr;void* replacement=nullptr;CallbackGate gate;
    bool install(void* object,unsigned index,void* fn) {
        address=&(*reinterpret_cast<void***>(object))[index];
        original=*address;if(!gate.create(original,fn)){address=nullptr;return false;}replacement=gate.code;
        DWORD protection=0;if(!VirtualProtect(address,sizeof(void*),PAGE_READWRITE,&protection)){gate.disable();address=nullptr;return false;}
        const bool installed=InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(address),replacement,original)==original;
        DWORD ignored=0;VirtualProtect(address,sizeof(void*),protection,&ignored);
        if(!installed){gate.disable();address=nullptr;}return installed;
    }
    void remove() {
        gate.disable();
        if(!address){gate.drain();return;}DWORD protection=0;
        if(VirtualProtect(address,sizeof(void*),PAGE_READWRITE,&protection)) {
            // Do not overwrite a hook another component installed after ours.
            InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(address),original,replacement);
            DWORD ignored=0;VirtualProtect(address,sizeof(void*),protection,&ignored);
        }
        gate.drain();
    }
};
struct Packet {std::vector<blueprint::Piece> pieces;std::vector<preview::Match> matches;std::string status;construction_menu::Snapshot menu;ULONGLONG tick=0;bool visible=false;int selected=-1;std::vector<blueprint::Piece> deployables;std::shared_ptr<const std::vector<model_scene::Instance>> occluders;ULONGLONG occluderTick=0;};
static std::mutex packetMutex,renderMutex;
static Packet packet;
static Slot presentSlot,resizeSlot;
static std::atomic<bool> enabled{false};
static HWND target=nullptr;
static U gameBase=0,unityBase=0;
static drizzy::overlay::D3D11Overlay renderer;
static drizzy::FontAtlas atlas;
static drizzy::Font* font=nullptr;
static drizzy::DrawList list;
static construction_menu::Menu menu;
static model_renderer::Renderer models;
static model_renderer::Target worldModels;
static model_renderer::Target worldOcclusion;
static ui_layer_surface::Painter worldPainter;
static unsigned screenWidth=0,screenHeight=0,layerFrames=0,layerRejected=0;
static bool worldDrawn=false;
static std::vector<model_renderer::Target> libraryModels;
static std::vector<preview_turntable::Bounds> libraryBounds;
static std::vector<double> libraryAngles;
static unsigned libraryRenders=0;
static std::shared_ptr<const blueprint_library::Collection> modelLibrary;
static ID3D11Device* modelLibraryDevice=nullptr;
static frame_continuity::Camera recent;
static unsigned frames=0,failed=0,cameraMissing=0;
static double cpuTotal=0,cpuMax=0;
static ULONGLONG logTick=0;
static drizzy::Color color(preview::State state,unsigned alpha) {
    switch(state) {
    case preview::State::Incorrect:return drizzy::Rgba(255,45,45,alpha);
    case preview::State::NeedsUpgrade:return drizzy::Rgba(255,185,45,alpha);
    case preview::State::Ambiguous:return drizzy::Rgba(244,80,220,alpha);
    default:return drizzy::Rgba(50,215,255,alpha);
    }
}
static ghost_geometry::Style guideStyle(const ghost_geometry::Face& face){
    auto s=ghost_geometry::style(face);
    if(!face.extraction){
        if(face.selected){s.fillAlpha=110;s.lineAlpha=255;s.width=4;}
        else {const auto opacity=ghost_settings::opacity();s.fillAlpha=static_cast<unsigned>(s.fillAlpha*opacity/.72f);s.lineAlpha=static_cast<unsigned>(s.lineAlpha*opacity);}
    }
    return s;
}
static void record(const std::vector<ghost_geometry::Face>& faces,int width,int height,const std::string& status,ID3D11ShaderResourceView* modelImage=nullptr) {
    list.Reset({0,0,static_cast<float>(width),static_cast<float>(height)});
    if(modelImage)list.AddImage(reinterpret_cast<drizzy::TextureId>(modelImage),{{0,0},{static_cast<float>(width),static_cast<float>(height)}});
    for(const auto& face:faces) {
        if(modelImage)continue;
        std::vector<drizzy::Vec2> points;points.reserve(face.points.size());
        for(const auto& p:face.points)points.push_back({static_cast<float>(p.x),static_cast<float>(p.y)});
        const auto s=guideStyle(face);
        list.AddConvexPolyFilled(points.data(),static_cast<uint32_t>(points.size()),drizzy::Rgba(s.red,s.green,s.blue,s.fillAlpha));
        list.AddPolyline(points.data(),static_cast<uint32_t>(points.size()),drizzy::Rgba(s.red,s.green,s.blue,s.lineAlpha),s.width,true);
    }
    // CPU-only diagnostic views retain their rim. Production model rendering
    // gets every visible edge from depth-tested surfaces and selection masks.
    for(const auto& face:faces)if(!modelImage&&face.foundationTop){std::vector<drizzy::Vec2> points;for(auto p:face.points)points.push_back({static_cast<float>(p.x),static_cast<float>(p.y)});const auto s=guideStyle(face);list.AddPolyline(points.data(),static_cast<uint32_t>(points.size()),drizzy::Rgba(s.red,s.green,s.blue,s.lineAlpha),s.width,true);}
    if(font)builder_ui::status(list,*font,width,height,status);
}
// Deployables are render-only data, kept outside construction plans/matches.
// Capture uses its reviewed world selection; loaded designs use anchor-relative
// placements already transformed by the worker for the current stage.
static std::vector<ghost_geometry::Face> worldScene(const Packet& current,const ghost_geometry::Matrix& matrix,int width,int height) {
    if(!current.visible)return {};
    if(current.menu.extraction) {
        auto faces=ghost_geometry::extractionScene(*current.menu.extraction,matrix,width,height);
        if(current.menu.extractionDeployables)ghost_geometry::deployableBounds(faces,*current.menu.extractionDeployables,matrix,width,height);
        return faces;
    }
    auto faces=ghost_geometry::scene(current.pieces,current.matches,matrix,width,height,current.selected);
    ghost_geometry::deployableBounds(faces,current.deployables,matrix,width,height);
    return faces;
}
static std::vector<model_scene::Instance> modelScene(const Packet& current){
    std::vector<model_scene::Instance> result;if(!current.visible)return result;
    const bool capture=static_cast<bool>(current.menu.extraction);
    const auto attach=[&](model_scene::Instance& marker,unsigned identity){
        if(!identity||!current.occluders)return;
        const auto& real=*current.occluders;
        const auto at=std::lower_bound(real.begin(),real.end(),identity,[](const auto& i,unsigned value){return i.identity<value;});
        if(at==real.end()||at->identity!=identity)return;
        marker.mesh=at->mesh;marker.position=at->position;marker.rotation=at->rotation;marker.identity=at->identity;
    };
    const auto attachCapture=[&](model_scene::Instance& marker){
        if(!current.occluders)return;unsigned identity=0;
        for(const auto& real:*current.occluders)if(real.mesh==marker.mesh&&preview::distance(real.position,marker.position)<.0001&&preview::angle(real.rotation,marker.rotation)<.001){
            if(identity)return;identity=real.identity;
        }
        attach(marker,identity);
    };
    const auto& buildings=capture?*current.menu.extraction:current.pieces;
    for(std::size_t n=0;n<buildings.size();++n){
        const auto state=capture?preview::State::Missing:current.matches.at(n).state;if(state==preview::State::Complete)continue;
        auto marker=model_scene::instance(buildings[n],state,capture?n==0:static_cast<int>(n)==current.selected,capture);
        if(capture)attachCapture(marker);
        else if((state==preview::State::NeedsUpgrade||state==preview::State::Incorrect)&&current.matches[n].observed>=0)
            attach(marker,static_cast<unsigned>(current.matches[n].observed)+1);
        result.push_back(marker);
    }
    const std::vector<blueprint::Piece> empty;
    const auto& items=capture?(current.menu.extractionDeployables?*current.menu.extractionDeployables:empty):current.deployables;
    for(const auto& p:items){
        // Placed deployables remain visible as the real game object. This is
        // render-only matching; it never creates a deployable action or plan.
        const int mesh=model_mesh::index(p);
        const bool placed=!capture&&current.occluders&&std::any_of(current.occluders->begin(),current.occluders->end(),[&](const auto& real){return real.mesh==mesh&&preview::distance(real.position,p.position)<.12&&preview::angle(real.rotation,p.rotation)<5;});
        if(!placed){auto marker=model_scene::instance(p,preview::State::Missing,false,capture);if(capture)attachCapture(marker);result.push_back(marker);}
    }
    return result;
}
static std::shared_ptr<const std::vector<model_scene::Instance>> occluderScene(const std::vector<blueprint::Piece>& buildings,const std::vector<blueprint::Piece>& deployables){
    auto result=std::make_shared<std::vector<model_scene::Instance>>();result->reserve(buildings.size()+deployables.size());
    unsigned identity=0;
    // Identity follows the observation index even when an unsupported mesh is
    // skipped. Match.observed and this mask come from the same scanner frame.
    for(const auto* source:{&buildings,&deployables})for(const auto& p:*source){auto i=model_scene::instance(p,preview::State::Complete,false,false,true);i.identity=++identity;if(i.mesh>=0)result->push_back(i);}
    return result;
}
static bool worldReady(const Packet& current,ULONGLONG now){return current.occluders&&frame_continuity::worldFresh(true,current.occluderTick,now);}
static bool prepareLibrary(ID3D11Device* device,construction_menu::Menu& ui,const construction_menu::Snapshot& state){
    ui.syncPreviews(state);
    if(modelLibrary!=state.library||modelLibraryDevice!=device){
        modelLibrary=state.library;modelLibraryDevice=device;libraryModels.clear();libraryBounds.clear();libraryAngles.clear();
        if(modelLibrary){libraryModels.resize(modelLibrary->entries.size());libraryAngles.assign(libraryModels.size(),-1000);for(const auto& entry:modelLibrary->entries)libraryBounds.emplace_back(entry.models);}
    }
    ui.modelThumbnails.assign(libraryModels.size(),drizzy::kNoTexture);bool ok=true;
    for(std::size_t n=0;n<libraryModels.size();++n){
        const auto& scene=modelLibrary->entries[n].models;auto& image=libraryModels[n];if(scene.empty())continue;
        const double angle=ui.previewMotion.angles[n];
        // About 30 redraws/second for the hovered base; all other previews
        // reuse their last image. Keep its depth/target views across frames.
        if(!image.srv||std::abs(std::remainder(angle-libraryAngles[n],360.0))>=.55){
            if(models.render(device,scene,libraryBounds[n].matrix(angle),600,380,image)){libraryAngles[n]=angle;++libraryRenders;}
            else{ok=false;image={};}
        }
        if(ui.previewMotion.hovered!=static_cast<int>(n)||!construction_controls::menuOpen.load()||ui.tab!=1){image.depth.Reset();image.depthSrv.Reset();image.dsv.Reset();image.rtv.Reset();}
        if(image.srv)ui.modelThumbnails[n]=reinterpret_cast<drizzy::TextureId>(image.srv.Get());
    }
    return ok;
}
// Called by Unity's graphics-thread plugin event before the display UI pass.
// This draws into the current UI destination, which can be an intermediate
// surface. Present is reserved for this tool's own configuration menu.
static void drawWorld() {
    if(!enabled.load()||GetForegroundWindow()!=target||worldDrawn||!renderer.Device())return;
    Packet current;{std::lock_guard<std::mutex> lock(packetMutex);current=packet;}
    if(!current.visible||GetTickCount64()-current.tick>250)return;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;renderer.Device()->GetImmediateContext(&context);
    ui_layer_surface::Surface surface;
    if(!ui_layer_surface::inspect(context.Get(),screenWidth,screenHeight,surface)){++layerRejected;return;}
    const auto start=std::chrono::steady_clock::now();
    const int width=static_cast<int>(surface.width),height=static_cast<int>(surface.height);
    camera_candidate::Frame camera;std::string error;
    const bool prior=diagnostic::silent;diagnostic::silent=true;
    const bool fresh=camera_candidate::frame(gameBase,unityBase,camera,error);diagnostic::silent=prior;
    bool valid=fresh;if(fresh)recent.accept(camera,GetTickCount64());else valid=recent.fallback(error,GetTickCount64(),camera);
    if(!valid)++cameraMissing;
    ID3D11ShaderResourceView* modelImage=nullptr;
    if(valid){
        ghost_geometry::Matrix view{},projection{};for(unsigned i=0;i<16;++i){view[i]=camera.matrices.view[i];projection[i]=camera.matrices.projection[i];}
        const auto matrix=ghost_geometry::multiply(projection,view);const auto scene=modelScene(current);
        if(worldReady(current,GetTickCount64())&&models.render(renderer.Device(),*current.occluders,matrix,width,height,worldOcclusion,nullptr,true)&&
           models.render(renderer.Device(),scene,matrix,width,height,worldModels,worldOcclusion.depthSrv.Get(),false,static_cast<bool>(current.menu.extraction),worldOcclusion.identitySrv.Get()))modelImage=worldModels.srv.Get();
        else{++failed;current.status="Waiting for current world occlusion\nInsert menu | End stops preview";}
    }
    record({},width,height,valid?current.status:"Waiting for a stable camera sample\nInsert menu | End stops preview",modelImage);
    const drizzy::DrawList* lists[]{&list};const drizzy::DrawData data{lists,1,{static_cast<float>(width),static_cast<float>(height)}};
    if(!worldPainter.paint(renderer.Device(),renderer.Renderer(),surface,data)){++failed;return;}
    worldDrawn=true;++layerFrames;
    const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    ++frames;cpuTotal+=ms;cpuMax=(std::max)(cpuMax,ms);
}
static void worldEvent(){
    if(!enabled.load())return;std::lock_guard<std::mutex> lock(renderMutex);
    if(enabled.load())try{drawWorld();}catch(...){++failed;}
}
static void draw(IDXGISwapChain* swap) {
    DXGI_SWAP_CHAIN_DESC desc{};if(FAILED(swap->GetDesc(&desc))||desc.OutputWindow!=target)return;
    // No back-buffer reference survives this function, preserving resize.
    Microsoft::WRL::ComPtr<ID3D11Texture2D> buffer;if(FAILED(swap->GetBuffer(0,IID_PPV_ARGS(&buffer)))){++failed;return;}
    D3D11_TEXTURE2D_DESC dimensions{};buffer->GetDesc(&dimensions);buffer.Reset();
    screenWidth=dimensions.Width;screenHeight=dimensions.Height;worldDrawn=false;
    if(!renderer.Initialize(swap)){++failed;return;}
    if(GetForegroundWindow()==target&&construction_controls::menuOpen.load()){
        Packet current;{std::lock_guard<std::mutex> lock(packetMutex);current=packet;}
        if(GetTickCount64()-current.tick>250)current.menu.stage="Waiting for live client observations";
        if(!prepareLibrary(renderer.Device(),menu,current.menu))++failed;
        if(!renderer.Render(swap,menu.frame(current.menu,static_cast<float>(screenWidth),static_cast<float>(screenHeight))))++failed;
    }
    if(GetTickCount64()-logTick>=5000){
        diagnostic::printf("[UI LAYER] queued=%u events=%u world_frames=%u target_rejected=%u failures=%u camera_missing=%u cpu_avg_ms=%.3f cpu_max_ms=%.3f\n",ui_layer_hook::queued.load(),ui_layer_hook::executed.load(),layerFrames,layerRejected,failed,cameraMissing,frames?cpuTotal/frames:0,cpuMax);
        frames=failed=cameraMissing=layerFrames=layerRejected=0;cpuTotal=cpuMax=0;logTick=GetTickCount64();
    }
}
static HRESULT STDMETHODCALLTYPE present(IDXGISwapChain* swap,UINT interval,UINT flags) {
    if(enabled.load()&&!(flags&DXGI_PRESENT_TEST)) {
        std::lock_guard<std::mutex> lock(renderMutex);
        if(enabled.load())try{draw(swap);}catch(...){++failed;}
    }
    return reinterpret_cast<PresentFn>(presentSlot.original)(swap,interval,flags);
}
static HRESULT STDMETHODCALLTYPE resize(IDXGISwapChain* swap,UINT count,UINT width,UINT height,DXGI_FORMAT format,UINT flags) {
    std::lock_guard<std::mutex> lock(renderMutex);
    if(enabled.load()){renderer.OnResizeBuffers();worldModels={};worldOcclusion={};worldPainter.reset();screenWidth=screenHeight=0;}
    return reinterpret_cast<ResizeFn>(resizeSlot.original)(swap,count,width,height,format,flags);
}
static void publish(std::vector<blueprint::Piece> pieces,std::vector<preview::Match> matches,const std::wstring& status,bool visible,int selected=-1,const construction_menu::Snapshot& menuState={},std::vector<blueprint::Piece> deployables={},std::shared_ptr<const std::vector<model_scene::Instance>> occluders={},ULONGLONG occluderTick=0) {
    Packet next;next.pieces=std::move(pieces);next.matches=std::move(matches);const int bytes=WideCharToMultiByte(CP_UTF8,0,status.data(),static_cast<int>(status.size()),nullptr,0,nullptr,nullptr);next.status.resize(bytes);if(bytes)WideCharToMultiByte(CP_UTF8,0,status.data(),static_cast<int>(status.size()),next.status.data(),bytes,nullptr,nullptr);next.selected=selected;next.visible=visible;next.tick=GetTickCount64();
    next.menu=menuState;next.deployables=std::move(deployables);next.occluders=std::move(occluders);next.occluderTick=occluderTick;std::lock_guard<std::mutex> lock(packetMutex);packet=std::move(next);
}
static void hide(){std::lock_guard<std::mutex> lock(packetMutex);packet.visible=false;}
static bool start(HWND window,U base,U unity) {
    if(!ui_layer_profile::guard(unity))return false;
    target=window;gameBase=base;unityBase=unity;
    font=builder_ui::addFont(atlas);if(!font||!atlas.Build())return false;
    menu.initialize(font);
    renderer.SetDeviceCallback([](drizzy::d3d11::Renderer& r){atlas.SetTexture(r.CreateTexture(atlas.Width(),atlas.Height(),atlas.Pixels()));});
    HWND dummy=CreateWindowExW(0,L"STATIC",L"",WS_POPUP,0,0,16,16,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    DXGI_SWAP_CHAIN_DESC desc{};desc.BufferCount=1;desc.BufferDesc.Width=desc.BufferDesc.Height=16;
    desc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.OutputWindow=dummy;desc.SampleDesc.Count=1;desc.Windowed=TRUE;
    Microsoft::WRL::ComPtr<IDXGISwapChain> swap;Microsoft::WRL::ComPtr<ID3D11Device> device;Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    HRESULT hr=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&desc,&swap,&device,nullptr,&context);
    if(FAILED(hr)){DestroyWindow(dummy);return false;}
    const bool ok=presentSlot.install(swap.Get(),8,reinterpret_cast<void*>(&present))&&resizeSlot.install(swap.Get(),13,reinterpret_cast<void*>(&resize))&&
        ui_layer_hook::start(reinterpret_cast<void**>(unity+ui_layer_profile::canvasSlot),reinterpret_cast<void*>(unity+ui_layer_profile::canvasEntry),reinterpret_cast<ui_layer_hook::QueueFn>(unity+ui_layer_profile::queueEntry),&worldEvent);
    if(!ok){ui_layer_hook::stop();presentSlot.remove();resizeSlot.remove();}
    DestroyWindow(dummy);logTick=GetTickCount64();enabled.store(ok);
    return ok;
}
static void stop() {
    enabled.store(false);ui_layer_hook::stop();presentSlot.remove();resizeSlot.remove();
    std::lock_guard<std::mutex> lock(renderMutex);menu.modelThumbnails.clear();libraryModels.clear();libraryBounds.clear();libraryAngles.clear();modelLibrary.reset();modelLibraryDevice=nullptr;worldModels={};worldOcclusion={};worldPainter.reset();screenWidth=screenHeight=0;worldDrawn=false;models.reset();renderer.Shutdown();recent.clear();hide();{std::lock_guard<std::mutex> packetLock(packetMutex);packet.occluders.reset();}
}
}
