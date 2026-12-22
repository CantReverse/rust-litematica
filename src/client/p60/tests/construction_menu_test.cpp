#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
#include <source_location>
int run() {
    using Microsoft::WRL::ComPtr;unsigned failures=0;auto check=[&](bool b,std::source_location at=std::source_location::current()){failures+=!b;if(!b)std::cout<<"FAIL line="<<at.line()<<"\n";};
    drizzy::FontAtlas atlas;auto* font=builder_ui::addFont(atlas);if(!font||!atlas.Build())return 2;
    construction_menu::Menu menu;menu.initialize(font);construction_menu::Snapshot state;
    state.total=16;state.complete=6;state.upgrades=4;state.upgradeReady=true;state.locked=true;state.worldReady=true;
    state.stage="New piece confirmed. Brief pause before its saved-grade upgrade.";
    construction_controls::setOpen(true);construction_menu::buttons.store(0);
    check(menu.frame(state,1280,900).TotalPrimCount()>100);
    const auto target=menu.modeRects[2];menu.cursor={(target.min.x+target.max.x)/2,(target.min.y+target.max.y)/2};
    construction_menu::buttons.store(1);menu.frame(state,1280,900);
    construction_menu::buttons.store(0);menu.frame(state,1280,900);
    check(construction_controls::modeRequest.exchange(-1)==2);state.mode=construction_controls::Mode::Combined;
    auto click=[&](drizzy::Rect r){menu.cursor={(r.min.x+r.max.x)/2,(r.min.y+r.max.y)/2};construction_menu::buttons.store(1);menu.frame(state,1280,900);construction_menu::buttons.store(0);menu.frame(state,1280,900);};
    // Exercise real toolkit dragging, including persistence after closing.
    const auto initial=menu.windowPos;menu.cursor={initial.x+150,initial.y+12};menu.frame(state,1280,900);
    construction_menu::buttons.store(1);menu.frame(state,1280,900);
    menu.cursor.x+=120;menu.cursor.y-=50;menu.frame(state,1280,900);
    construction_menu::buttons.store(0);menu.frame(state,1280,900);
    check(std::abs(menu.windowPos.x-initial.x-120)<0.1f&&std::abs(menu.windowPos.y-initial.y+50)<0.1f);
    const auto dragged=menu.windowPos;construction_menu::open(false);menu.frame(state,1280,900);
    construction_menu::open(true);menu.frame(state,1280,900);
    check(std::abs(menu.windowPos.x-dragged.x)<0.1f&&std::abs(menu.windowPos.y-dragged.y)<0.1f);
    // Fine adjustment makes every integer in the requested range selectable.
    click(menu.plusRect);check(construction_controls::handoffMs.load()==201);
    click(menu.minusRect);check(construction_controls::handoffMs.load()==200);
    auto sliderClick=[&](float x){const auto r=menu.delayRect;click({{x,r.min.y},{x,r.max.y}});};
    sliderClick(menu.delayRect.min.x+1);check(construction_controls::handoffMs.load()==1);
    click(menu.minusRect);check(construction_controls::handoffMs.load()==1);
    sliderClick(menu.delayRect.max.x-1);check(construction_controls::handoffMs.load()==1000);
    click(menu.plusRect);check(construction_controls::handoffMs.load()==1000);
    construction_controls::setDelay(200);menu.frame(state,1280,900);
    click(menu.pausePlusRect);check(construction_controls::piecePauseMs.load()==1);
    click(menu.pauseMinusRect);check(construction_controls::piecePauseMs.load()==0);
    const auto pause=menu.pauseRect;
    click({{pause.max.x-1,pause.min.y},{pause.max.x-1,pause.max.y}});check(construction_controls::piecePauseMs.load()==1000);
    click(menu.pausePlusRect);check(construction_controls::piecePauseMs.load()==1000);
    click({{pause.min.x+1,pause.min.y},{pause.min.x+1,pause.max.y}});check(construction_controls::piecePauseMs.load()==0);
    click(menu.pauseMinusRect);check(construction_controls::piecePauseMs.load()==0);
    check(construction_controls::handoffMs.load()==200); // the sliders are independent.
    HWND window=CreateWindowExW(0,L"STATIC",L"Menu GPU regression",WS_POPUP,0,0,1280,900,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    check(!construction_menu::handle(window,WM_LBUTTONDOWN,0,0)); // Hidden/unfocused surfaces never consume user input.
    DXGI_SWAP_CHAIN_DESC desc{};desc.BufferCount=1;desc.BufferDesc.Width=1280;desc.BufferDesc.Height=900;
    desc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.OutputWindow=window;desc.SampleDesc.Count=1;desc.Windowed=TRUE;
    ComPtr<IDXGISwapChain> swap;ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;
    if(FAILED(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&desc,&swap,&device,nullptr,&context)))return 3;
    drizzy::overlay::D3D11Overlay overlay;overlay.SetDeviceCallback([&](drizzy::d3d11::Renderer& r){atlas.SetTexture(r.CreateTexture(atlas.Width(),atlas.Height(),atlas.Pixels()));});
    check(overlay.Initialize(swap.Get()));ComPtr<ID3D11Texture2D> buffer;swap->GetBuffer(0,IID_PPV_ARGS(&buffer));
    ComPtr<ID3D11RenderTargetView> rtv;device->CreateRenderTargetView(buffer.Get(),nullptr,&rtv);const float clear[]{0.08f,0.11f,0.15f,1};context->ClearRenderTargetView(rtv.Get(),clear);
    check(overlay.Render(swap.Get(),menu.frame(state,1280,900)));
    D3D11_TEXTURE2D_DESC stagingDesc{};buffer->GetDesc(&stagingDesc);stagingDesc.Usage=D3D11_USAGE_STAGING;stagingDesc.BindFlags=0;stagingDesc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;stagingDesc.MiscFlags=0;
    ComPtr<ID3D11Texture2D> staging;device->CreateTexture2D(&stagingDesc,nullptr,&staging);if(!staging)return 4;
    context->CopyResource(staging.Get(),buffer.Get());D3D11_MAPPED_SUBRESOURCE mapped{};if(FAILED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped)))return 5;
    std::vector<BYTE> pixels(1280*900*4);unsigned lightPixels=0;
    for(unsigned y=0;y<900;++y)for(unsigned x=0;x<1280;++x){const auto* from=static_cast<const BYTE*>(mapped.pData)+y*mapped.RowPitch+x*4;auto* to=pixels.data()+(y*1280+x)*4;to[0]=from[2];to[1]=from[1];to[2]=from[0];to[3]=255;if(x<475&&y>155&&from[0]>180&&from[1]>180&&from[2]>180)++lightPixels;}
    context->Unmap(staging.Get(),0);check(lightPixels>1000);
    Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok)return 6;
    {UINT count=0,size=0;Gdiplus::GetImageEncodersSize(&count,&size);std::vector<BYTE> codecs(size);auto* encoders=reinterpret_cast<Gdiplus::ImageCodecInfo*>(codecs.data());Gdiplus::GetImageEncoders(count,size,encoders);Gdiplus::Bitmap bitmap(1280,900,1280*4,PixelFormat32bppARGB,pixels.data());bool saved=false;for(UINT i=0;i<count;++i)if(!std::wcscmp(encoders[i].MimeType,L"image/png")){saved=bitmap.Save(L"menu-render-check.png",&encoders[i].Clsid,nullptr)==Gdiplus::Ok;break;}check(saved);}
    const auto screenshot=[&](const wchar_t* path,bool capture=false){context->ClearRenderTargetView(rtv.Get(),clear);const drizzy::DrawList* lists[]{&dx11_bridge::list};const drizzy::DrawData captured{lists,1,{1280,900}};check(overlay.Render(swap.Get(),capture?captured:menu.frame(state,1280,900)));context->CopyResource(staging.Get(),buffer.Get());D3D11_MAPPED_SUBRESOURCE image{};if(FAILED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&image))){check(false);return;}for(unsigned y=0;y<900;++y)for(unsigned x=0;x<1280;++x){const auto* from=static_cast<const BYTE*>(image.pData)+y*image.RowPitch+x*4;auto* to=pixels.data()+(y*1280+x)*4;to[0]=from[2];to[1]=from[1];to[2]=from[0];to[3]=255;}context->Unmap(staging.Get(),0);UINT count=0,size=0;Gdiplus::GetImageEncodersSize(&count,&size);std::vector<BYTE> codecs(size);auto* encoders=reinterpret_cast<Gdiplus::ImageCodecInfo*>(codecs.data());Gdiplus::GetImageEncoders(count,size,encoders);Gdiplus::Bitmap bitmap(1280,900,1280*4,PixelFormat32bppARGB,pixels.data());bool saved=false;for(UINT i=0;i<count;++i)if(!std::wcscmp(encoders[i].MimeType,L"image/png")){saved=bitmap.Save(path,&encoders[i].Clsid,nullptr)==Gdiplus::Ok;break;}check(saved);};
    state.library=blueprint_library::scan(L"../../../blueprints");state.hasBlueprint=false;menu.tab=1;screenshot(L"menu-library-check.png");
    state.hasBlueprint=true;state.activeName="newtest.blueprint.json";state.position={-120.5,4.25,40};state.yaw=90;menu.tab=2;menu.editInitialized=false;screenshot(L"menu-transform-check.png");
    menu.tab=3;screenshot(L"menu-keybinds-check.png");
    auto base=preview_app::file(L"input.blueprint.json");auto starter=base;starter.pieces.resize(4);state.project=std::make_shared<base_project::Project>(base_project::Project{"Menu base",{{"Starter",starter},{"Full base",base}}});state.selectedStage=0;
    state.extraction=std::make_shared<const std::vector<blueprint::Piece>>(preview::world(base,{}));state.extractionExtent={6,3,6};state.extractionProjectOrigin=true;state.extractionMessage="16 pieces highlighted. Review the selected building before saving.";
    menu.tab=4;screenshot(L"menu-extraction-check.png");click(menu.extractionPreviewRect);auto captureEvents=blueprint_library::take();check(captureEvents.size()==1&&captureEvents[0].kind==blueprint_library::EventKind::ExtractPreview&&captureEvents[0].connected);
    menu.tab=5;screenshot(L"menu-stages-check.png");check(menu.stageRects.size()==2);click(menu.stageRects[1]);auto stageEvents=blueprint_library::take();check(stageEvents.size()==1&&stageEvents[0].kind==blueprint_library::EventKind::SelectStage&&stageEvents[0].stageIndex==1);
    state.placementOverview=true;state.selectedStage=1;state.projectMessage="Showing the final stage to check the entire site. Lock or snap the location to begin Starter.";screenshot(L"menu-site-preview-check.png");click(menu.stageRects[0]);check(blueprint_library::take().empty());state.placementOverview=false;
    ghost_geometry::Matrix captureMatrix{};captureMatrix[0]=.08;captureMatrix[8]=-.08;captureMatrix[1]=.04;captureMatrix[5]=.15;captureMatrix[9]=.04;captureMatrix[10]=.001;captureMatrix[15]=1;
    const auto captureFaces=ghost_geometry::extractionScene(*state.extraction,captureMatrix,1280,900);check(!captureFaces.empty());
    dx11_bridge::font=font;dx11_bridge::record(captureFaces,1280,900,"EXTRACTION PREVIEW | 16 highlighted pieces\nYellow: selected pieces | Green: origin foundation\nSave selection or save a new staged base in the Extraction tab");
    screenshot(L"extraction-highlight-check.png",true);unsigned yellow=0,green=0;
    for(unsigned i=0;i<1280*900;++i){const auto* pixel=pixels.data()+i*4;yellow+=pixel[2]>150&&pixel[1]>100&&pixel[0]<100;green+=pixel[1]>150&&pixel[2]<130&&pixel[0]<130;}
    check(yellow>100&&green>100);dx11_bridge::font=nullptr;
    menu.tab=0;menu.frame(state,1280,900);
    Gdiplus::GdiplusShutdown(token);
    click(menu.unloadRect);check((construction_controls::commands.exchange(0)&construction_controls::Unload)!=0);check(construction_controls::commands.load()==0);
    click(menu.closeRect);check(!construction_controls::menuOpen.load());check(menu.frame(state,1280,900).TotalPrimCount()==0);
    overlay.OnResizeBuffers();rtv.Reset();buffer.Reset();staging.Reset();context->ClearState();check(SUCCEEDED(swap->ResizeBuffers(1,1280,900,DXGI_FORMAT_UNKNOWN,0)));overlay.Shutdown();context.Reset();swap.Reset();device.Reset();DestroyWindow(window);
    std::cout<<"Drizzy menu GPU/readback, dragging/reopen persistence, real delay endpoints/fine adjustment, mode click, close/unload delivery and resize: failures="<<failures<<" light_pixels="<<lightPixels<<"\n";
    return failures?1:0;
}
int main(){try{return run();}catch(const std::exception& e){std::cerr<<"Menu regression exception: "<<e.what()<<"\n";return 7;}}
