#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>

// Real native renderer snapshots at each supported test viewport, without a game process.
int main(int argc,char** argv) {
    const unsigned width=argc>1?static_cast<unsigned>(std::stoul(argv[1])):1280;
    const unsigned height=argc>2?static_cast<unsigned>(std::stoul(argv[2])):900;
    if(width<800||height<600||width>3840||height>2160)return 2;
    using Microsoft::WRL::ComPtr;
    unsigned failures=0;
    const auto check=[&](bool ok,const char* what){if(!ok){++failures;std::cerr<<what<<"\n";}};
    drizzy::FontAtlas atlas;auto* font=builder_ui::addFont(atlas);if(!font||!atlas.Build())return 3;
    construction_menu::Menu menu;menu.initialize(font);construction_menu::Snapshot state;
    if(argc>4)menu.windowSize={std::stof(argv[3]),std::stof(argv[4])};
    const std::string viewportName=std::to_string(width)+"x"+std::to_string(height)+(argc>4?"-panel"+std::string(argv[3])+"x"+argv[4]:"");
    const auto base=preview_app::file(L"input.blueprint.json");auto starter=base;starter.pieces.resize(4);
    state.library=blueprint_library::scan(L"../../../blueprints");
    state.total=16;state.complete=6;state.upgrades=4;state.upgradeReady=true;state.locked=true;state.worldReady=true;
    state.activeName="Stone 2x2";state.stage="New piece confirmed. Waiting for its saved-grade upgrade.";
    state.position={-120.5,4.25,40};state.yaw=90;
    state.project=std::make_shared<base_project::Project>(base_project::Project{"Stone 2x2",{{"Starter",starter},{"Full base",base}}});
    state.extraction=std::make_shared<const std::vector<blueprint::Piece>>(preview::world(base,{}));
    state.extractionExtent={6,3,6};state.extractionProjectOrigin=true;
    state.extractionMessage="16 pieces highlighted. Review the selected building before saving.";
    construction_controls::setOpen(true);construction_menu::buttons.store(0);
    HWND window=CreateWindowExW(0,L"STATIC",L"P54 UI snapshot",WS_POPUP,0,0,static_cast<int>(width),static_cast<int>(height),nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    DXGI_SWAP_CHAIN_DESC desc{};desc.BufferCount=1;desc.BufferDesc.Width=width;desc.BufferDesc.Height=height;
    desc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.OutputWindow=window;desc.SampleDesc.Count=1;desc.Windowed=TRUE;
    ComPtr<IDXGISwapChain> swap;ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;
    if(FAILED(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&desc,&swap,&device,nullptr,&context)))return 4;
    drizzy::overlay::D3D11Overlay overlay;
    overlay.SetDeviceCallback([&](drizzy::d3d11::Renderer& r){atlas.SetTexture(r.CreateTexture(atlas.Width(),atlas.Height(),atlas.Pixels()));});
    if(!overlay.Initialize(swap.Get()))return 5;
    ComPtr<ID3D11Texture2D> buffer;swap->GetBuffer(0,IID_PPV_ARGS(&buffer));
    ComPtr<ID3D11RenderTargetView> rtv;device->CreateRenderTargetView(buffer.Get(),nullptr,&rtv);
    D3D11_TEXTURE2D_DESC sd{};buffer->GetDesc(&sd);sd.Usage=D3D11_USAGE_STAGING;sd.BindFlags=0;sd.CPUAccessFlags=D3D11_CPU_ACCESS_READ;sd.MiscFlags=0;
    ComPtr<ID3D11Texture2D> staging;device->CreateTexture2D(&sd,nullptr,&staging);if(!staging)return 6;
    Gdiplus::GdiplusStartupInput gdip;ULONG_PTR token=0;if(Gdiplus::GdiplusStartup(&token,&gdip,nullptr)!=Gdiplus::Ok)return 7;
    UINT count=0,bytes=0;Gdiplus::GetImageEncodersSize(&count,&bytes);std::vector<BYTE> codecs(bytes);
    auto* encoders=reinterpret_cast<Gdiplus::ImageCodecInfo*>(codecs.data());Gdiplus::GetImageEncoders(count,bytes,encoders);CLSID png{};
    for(UINT i=0;i<count;++i)if(!std::wcscmp(encoders[i].MimeType,L"image/png"))png=encoders[i].Clsid;
    std::filesystem::create_directories(L".impeccable/review");
    const auto contained=[&](drizzy::Rect r){return r.min.x>=0&&r.min.y>=0&&r.max.x<=width&&r.max.y<=height&&r.max.x>r.min.x;};
    const auto capture=[&](const char* name,bool hud=false,int world=0,bool keepCursor=false){
        check(dx11_bridge::prepareLibrary(device.Get(),menu,state),"Library model textures render");
        if(!keepCursor)menu.cursor={static_cast<float>(width)-5,static_cast<float>(height)-5};
        for(int i=0;i<3;++i){menu.frame(state,static_cast<float>(width),static_cast<float>(height),1.0/60);check(dx11_bridge::prepareLibrary(device.Get(),menu,state),"Animated library texture update");}
        const float clear[]{.065f,.078f,.075f,1};context->ClearRenderTargetView(rtv.Get(),clear);
        if(world){
            ghost_geometry::Matrix matrix{};matrix[0]=.08;matrix[8]=-.08;matrix[1]=.04;matrix[5]=.15;matrix[9]=.04;matrix[10]=.001;matrix[15]=1;
            dx11_bridge::Packet packet;packet.visible=true;
            if(world==1){packet.menu=state;}
            else {
                const auto saved=base_project::read(L"saved-tc-repro.blueprint.json").project.stages.back().blueprint;
                const preview::Placement anchor{{},preview::yaw(25)};
                dx11_bridge::publish(preview::world(saved,anchor),std::vector<preview::Match>(saved.pieces.size()),L"Loaded base",true,-1,{},preview::worldDeployables(saved,anchor));
                {std::lock_guard<std::mutex> lock(dx11_bridge::packetMutex);packet=dx11_bridge::packet;}
                if(world==3)for(auto& m:packet.matches)m.state=preview::State::Complete;
                double left=1e30,right=-1e30,top=1e30,bottom=-1e30;
                const auto bound=[&](blueprint::Vec3 p){const double x=(p.x-p.z)*.70710678,y=(p.x+p.z)*.40824829-p.y*.81649658;left=(std::min)(left,x);right=(std::max)(right,x);top=(std::min)(top,y);bottom=(std::max)(bottom,y);};
                for(const auto& p:packet.pieces)for(auto v:guide_mesh::get(preview::role(p.prefab)).vertices)bound(blueprint::add(p.position,blueprint::rotate(p.rotation,v)));
                for(const auto& p:packet.deployables){const auto* d=deployable_catalog::find(p.prefab);for(unsigned i=0;i<8;++i){const blueprint::Vec3 v{d->center.x+(i&1?d->extent.x:-d->extent.x),d->center.y+(i&2?d->extent.y:-d->extent.y),d->center.z+(i&4?d->extent.z:-d->extent.z)};bound(blueprint::add(p.position,blueprint::rotate(p.rotation,v)));}}
                const double scale=(std::min)(width*.8/(right-left),height*.68/(bottom-top)),sx=2*scale/width,sy=2*scale/height;
                matrix={};matrix[0]=.70710678*sx;matrix[8]=-.70710678*sx;matrix[1]=-.40824829*sy;matrix[5]=.81649658*sy;matrix[9]=-.40824829*sy;matrix[10]=.0001;matrix[12]=-(left+right)/2*sx;matrix[13]=(top+bottom)/2*sy-.15;matrix[15]=1;
            }
            auto faces=dx11_bridge::worldScene(packet,matrix,static_cast<int>(width),static_cast<int>(height));
            check(std::count_if(faces.begin(),faces.end(),[](const auto& f){return f.deployable;})>0,"Deployables reach the production ghost renderer");
            if(world==4){
                packet.pieces.clear();packet.matches.clear();packet.deployables.clear();
                const char* paths[]{"assets/prefabs/deployable/tool cupboard/cupboard.tool.deployed.prefab","assets/prefabs/deployable/furnace/furnace.prefab","assets/prefabs/deployable/tier 2 workbench/workbench2.deployed.prefab","assets/prefabs/deployable/large wood storage/box.wooden.large.prefab","assets/prefabs/deployable/woodenbox/woodbox_deployed.prefab","assets/prefabs/misc/decor_dlc/storagebarrel/storage_barrel_b.prefab"};
                unsigned n=0;for(const auto* path:paths){const auto* d=deployable_catalog::find(path);check(d!=nullptr,"Model gallery prefab exists");if(d)packet.deployables.push_back({d->path,d->prefabId,-1,{static_cast<double>(n%3)*3,0,static_cast<double>(n/3)*3},preview::yaw(0)});++n;}
            }
            auto scene=dx11_bridge::modelScene(packet);matrix=model_scene::fit(scene,static_cast<int>(width),static_cast<int>(height),.70,-.16);
            if(world==5||world==6){
                for(int row=0;row<2;++row)for(int grade=0;grade<5;++grade){blueprint::Piece p{building_piece::definitions[1].path,0,grade,{grade*3.8,row*3.8,0},preview::yaw(row?90:-90)};scene.push_back(model_scene::instance(p));}
                scene.erase(scene.begin(),scene.end()-10);
                if(world==6)for(auto& item:scene){item.color[3]=1;item.accent=0;}
                matrix={};const double sx=.9/9.1,sy=sx*width/height;matrix[0]=sx;matrix[5]=sy;matrix[10]=-.1;matrix[12]=-7.6*sx;matrix[13]=-3.4*sy-.08;matrix[15]=1;
            }
            if(world>=7){
                scene.clear();ghost_settings::setTransparency(world==7?0:world==9?90:55);
                for(int column=0;column<3;++column){blueprint::Piece p{building_piece::definitions[1].path,0,2,{column*3.8,0,0},preview::yaw(90)};scene.push_back(model_scene::instance(p,world==10?preview::State::NeedsUpgrade:preview::State::Missing,column==1));}
                matrix={};const double sx=.9/5.7,sy=sx*width/height;matrix[0]=sx;matrix[5]=sy;matrix[10]=-.1;matrix[12]=-3.8*sx;matrix[13]=-1.5*sy-.1;matrix[15]=1;
            }
            check(dx11_bridge::models.render(device.Get(),scene,matrix,width,height,dx11_bridge::worldModels),"Actual models render");
            faces=dx11_bridge::worldScene(packet,matrix,static_cast<int>(width),static_cast<int>(height));
            std::erase_if(faces,[](const auto& f){return !f.foundationTop;});if(world>=5)faces.clear();
            const std::string focusStatus="GHOST TRANSPARENCY | "+std::to_string(ghost_settings::transparency.load())+"%\nCenter: active "+(world==10?"upgrade":"placement")+" target | Bright green fill and outline\nAdjust in Placement | Library previews stay opaque";
            dx11_bridge::font=font;dx11_bridge::record(faces,static_cast<int>(width),static_cast<int>(height),world>=7?focusStatus:world>=5?"MATERIAL GUIDE | Twig / Wood / Stone / Metal / HQM\nTop: soft side | Bottom: hard side\nOriginal game textures, material slots and UVs":world==4?"DEPLOYABLE MODELS | Current installed client geometry\nTC, furnace, workbench, large box, small box and storage barrel\nGhost shading | Place manually":world==1?"CAPTURE PREVIEW | 16 building pieces + 4 deployables\nGame materials | Blue bands: deployables | Green: origin\nDeployables: save position and rotation only | No automatic placement":"SAVED BASE PREVIEW | 2x2 bunker\nBlue bands mark the saved TC and 6 other deployables\nDeployables follow the base position and rotation | Place manually",dx11_bridge::worldModels.srv.Get());
            const drizzy::DrawList* lists[]{&dx11_bridge::list};const drizzy::DrawData data{lists,1,{static_cast<float>(width),static_cast<float>(height)}};
            check(overlay.Render(swap.Get(),data),"Deployable bounds render");dx11_bridge::font=nullptr;
        }else if(hud){
            dx11_bridge::font=font;dx11_bridge::record({},static_cast<int>(width),static_cast<int>(height),"Blueprint 16 pieces | LOCKED | Complete 6 | Wrong 0 | Upgrade 4\nInsert menu | Choose a blueprint in Library | Keybinds and Transform in menu\nBUILD + UPGRADE | Waiting for saved-grade confirmation | Hold E | GREEN target 7\nBold foundation rims mark floor level | Client observations stable");
            const drizzy::DrawList* lists[]{&dx11_bridge::list};const drizzy::DrawData data{lists,1,{static_cast<float>(width),static_cast<float>(height)}};
            check(overlay.Render(swap.Get(),data),"HUD render");dx11_bridge::font=nullptr;
        }else check(overlay.Render(swap.Get(),menu.frame(state,static_cast<float>(width),static_cast<float>(height))),"Menu render");
        check(contained(menu.closeRect)&&contained(menu.unloadRect),"Footer must remain reachable");
        for(auto r:menu.tabRects)check(contained(r),"Navigation must remain reachable");
        context->CopyResource(staging.Get(),buffer.Get());D3D11_MAPPED_SUBRESOURCE mapped{};
        if(FAILED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped))){++failures;return;}
        std::vector<BYTE> pixels(width*height*4);
        unsigned bluePixels=0;
        for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){
            const auto* from=static_cast<const BYTE*>(mapped.pData)+y*mapped.RowPitch+x*4;auto* to=pixels.data()+(y*width+x)*4;
            to[0]=from[2];to[1]=from[1];to[2]=from[0];to[3]=255;
            if(world&&from[2]>90&&from[2]>from[0]*1.6&&from[2]>from[1]*1.1)++bluePixels;
        }
        if(world&&world<5)check(bluePixels>100,"Blue deployable guides must survive native GPU readback");
        context->Unmap(staging.Get(),0);
        const auto path=std::filesystem::path(".impeccable/review")/(viewportName+"-"+name+".png");
        Gdiplus::Bitmap bitmap(static_cast<int>(width),static_cast<int>(height),static_cast<int>(width)*4,PixelFormat32bppARGB,pixels.data());
        check(bitmap.Save(path.c_str(),&png,nullptr)==Gdiplus::Ok,"Save PNG");
    };
    const char* pages[]{"build","library","placement","keybinds","capture","stages"};
    for(int i=0;i<6;++i){menu.tab=i;capture(pages[i]);}
    {
        const auto original=state;menu.tab=4;menu.captureNearby=true;state.extractionNearby=true;
        const auto stacked=base_project::read(L"floorstack-test/offset.blueprint.json").project.stages.front().blueprint;
        state.extraction=std::make_shared<const std::vector<blueprint::Piece>>(preview::world(stacked,{}));state.extractionDeployables.reset();state.extractionMessage="2 sections included. Review all highlights before saving; nearby structures may be included.";
        capture("capture-floorstacked");check(contained(menu.nearbyRect)&&contained(menu.sectionGapRect)&&contained(menu.captureRadiusRect),"Nearby-section controls fit the menu");
        state.extractionNearby=false;capture("capture-options-changed");menu.captureNearby=false;state=original;
    }
    menu.tab=0;user_settings::saveFailed.store(true);capture("config-save-error");
    check(contained(menu.saveConfigRect)&&contained(menu.configStatusRect)&&menu.configStatusRect.max.x<menu.unloadRect.min.x,"Save config and error status remain accessible");
    user_settings::saveFailed.store(false);user_settings::loadFailed.store(true);capture("config-load-error");user_settings::loadFailed.store(false);
    menu.tab=1;capture("library-hover-start");
    if(!menu.previewRects.empty()){
        const auto r=menu.previewRects.front();menu.cursor={(r.min.x+r.max.x)/2,(r.min.y+r.max.y)/2};
        for(int n=0;n<180;++n)menu.frame(state,static_cast<float>(width),static_cast<float>(height),1.0/60);
        check(menu.previewMotion.hovered==0&&menu.previewMotion.angles[0]>53,"Visible preview turns while hovered");capture("library-hover-3s",false,0,true);
    }
    menu.tab=0;
    if(menu.windowSize.x<900){
        menu.frame(state,static_cast<float>(width),static_cast<float>(height));menu.cursor={menu.windowPos.x+menu.windowSize.x-100,menu.windowPos.y+200};construction_menu::wheel.store(-1200);menu.frame(state,static_cast<float>(width),static_cast<float>(height));capture("build-scrolled");
    }
    menu.tab=0;retry_settings::setConfirmation(500);retry_settings::setCooldown(100);capture("retry-minimum");
    check(contained(menu.confirmationRect)&&contained(menu.retryRect)&&contained(menu.retryResetRect),"Retry timing controls remain on screen");
    retry_settings::setConfirmation(10000);retry_settings::setCooldown(5000);retry_settings::saveFailed.store(true);capture("retry-maximum-save-error");
    check(contained(menu.retryStatusRect),"Retry save error remains visible beside the reset control");
    check(menu.windowSize.x<900||(std::abs(menu.confirmationRect.min.y-menu.retryRect.min.y)<1&&std::abs(menu.delayRect.min.y-menu.pauseRect.min.y)<1),"Timing columns align");
    retry_settings::reset();retry_settings::saveFailed.store(false);
    const auto originalLibrary=state.library;auto foundationLibrary=std::make_shared<blueprint_library::Collection>();
    auto captureItems=std::make_shared<std::vector<blueprint::Piece>>();
    const char* capturePaths[]{"assets/prefabs/deployable/tool cupboard/cupboard.tool.deployed.prefab","assets/prefabs/deployable/furnace/furnace.prefab","assets/prefabs/deployable/tier 2 workbench/workbench2.deployed.prefab","assets/prefabs/misc/decor_dlc/storagebarrel/storage_barrel_b.prefab"};
    const blueprint::Vec3 capturePositions[]{{-.8,.15,-.8},{.8,.15,.7},{3,.15,0},{0,1.6,3}};unsigned itemIndex=0;
    for(const auto path:capturePaths){const auto* d=deployable_catalog::find(path);captureItems->push_back({d->path,d->prefabId,-1,capturePositions[itemIndex++],{}});}
    state.extractionDeployables=captureItems;state.extractionMessage="Review material surfaces, blue deployable models, and the green origin. Deployables save their position and rotation only.";menu.tab=4;capture("capture-deployables");
    capture("deployable-bounds",false,true);
    capture("saved-base-deployables",false,2);capture("saved-deployables-only",false,3);
    capture("actual-deployable-models",false,4);
    capture("material-ghosts",false,5);capture("material-previews",false,6);
    capture("ghost-solid",false,7);capture("ghost-default",false,8);capture("ghost-faint",false,9);capture("upgrade-target",false,10);ghost_settings::setTransparency(55);
    state.library=blueprint_library::scan(L"deployable-test");menu.selectedBlueprint=0;menu.tab=1;capture("library-deployables");state.library=originalLibrary;
    blueprint_library::Entry foundationEntry;foundationEntry.title="Foundation-only layout";foundationEntry.pieces=4;foundationEntry.foundations=4;
    foundationLibrary->entries.push_back(std::move(foundationEntry));state.library=foundationLibrary;menu.tab=1;capture("library-foundations-only");state.library=originalLibrary;
    state.hasBlueprint=false;state.project.reset();state.extraction.reset();state.extractionMessage.clear();menu.tab=4;capture("capture-empty");
    state.library=std::make_shared<blueprint_library::Collection>();menu.tab=1;capture("library-empty");
    menu.tab=0;capture("build-empty");
    menu.cursor={menu.windowPos.x+menu.windowSize.x-100,menu.windowPos.y+200};menu.frame(state,static_cast<float>(width),static_cast<float>(height));construction_menu::wheel.store(-1200);menu.frame(state,static_cast<float>(width),static_cast<float>(height));
    capture("build-empty-scrolled");check(contained(menu.retryRect)&&contained(menu.confirmationRect),"Empty Build page scroll exposes retry controls");
    menu.tab=5;capture("stages-empty");
    state.hasBlueprint=true;state.busy=true;menu.tab=2;menu.editPosition[0]=std::numeric_limits<float>::infinity();capture("placement-invalid");
    menu.tab=0;capture("hud",true);
    Gdiplus::GdiplusShutdown(token);overlay.Shutdown();context->ClearState();DestroyWindow(window);
    std::cout<<width<<"x"<<height<<" native snapshots and reachable navigation/footer: failures="<<failures<<"\n";
    return failures?1:0;
}
