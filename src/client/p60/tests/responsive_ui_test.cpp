#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
#include <source_location>

int main(){
    unsigned failures=0;const auto check=[&](bool value,std::source_location at=std::source_location::current()){if(!value){++failures;std::cout<<"FAIL line="<<at.line()<<"\n";}};
    drizzy::FontAtlas atlas;auto* font=builder_ui::addFont(atlas);if(!font||!atlas.Build())return 2;
    construction_menu::Menu menu;menu.initialize(font);construction_menu::Snapshot state;
    state.library=blueprint_library::scan(L"../../../blueprints");state.activeName="Responsive test";state.upgradeReady=state.worldReady=true;
    construction_controls::setOpen(true);construction_menu::buttons.store(0);
    const auto frame=[&](double dt=.05){menu.frame(state,1600,1100,dt);};frame();frame();
    const auto resize=[&](drizzy::Vec2 size){
        for(int n=0;n<8;++n)frame(); // Separate native double-click-to-fit gestures.
        menu.cursor={menu.windowPos.x+menu.windowSize.x-3,menu.windowPos.y+menu.windowSize.y-3};frame();
        construction_menu::buttons.store(1);frame();
        menu.cursor={menu.windowPos.x+size.x-3,menu.windowPos.y+size.y-3};frame();
        construction_menu::buttons.store(0);frame();frame();
    };
    const auto onScreen=[&](drizzy::Rect r,float width,float height){return r.max.x>r.min.x&&r.min.x>=0&&r.min.y>=0&&r.max.x<=width&&r.max.y<=height;};
    const auto columns=[&](float width){menu.tab=1;resize({width,800});frame();return menu.galleryColumns;};
    check(columns(680)==1&&menu.windowSize.x==680);
    check(columns(940)==2&&menu.windowSize.x==940);
    check(columns(1320)>=3&&menu.windowSize.x==1320);
    menu.tab=0;frame();const float wideSlider=menu.delayRect.max.x-menu.delayRect.min.x;
    resize({680,560});check(menu.windowSize.x==680&&menu.windowSize.y==560);
    frame();check(menu.pauseRect.min.y>menu.delayRect.max.y);
    check(menu.delayRect.max.x-menu.delayRect.min.x!=wideSlider);
    for(int tab=0;tab<6;++tab){menu.tab=tab;frame();frame();check(onScreen(menu.closeRect,1600,1100)&&onScreen(menu.unloadRect,1600,1100));for(auto r:menu.tabRects)check(onScreen(r,1600,1100));}
    resize({200,200});check(menu.windowSize.x>=680&&menu.windowSize.y>=560);
    const auto remembered=menu.windowSize;construction_controls::setOpen(false);frame();construction_controls::setOpen(true);frame();check(menu.windowSize.x==remembered.x&&menu.windowSize.y==remembered.y);
    resize({1320,900});menu.frame(state,960,720,.05);menu.frame(state,960,720,.05);
    check(menu.windowPos.x+menu.windowSize.x<=960&&menu.windowPos.y+menu.windowSize.y<=720);
    check(onScreen(menu.closeRect,960,720)&&onScreen(menu.unloadRect,960,720));
    menu.frame(state,800,600,.05);menu.frame(state,800,600,.05);check(onScreen(menu.closeRect,800,600)&&onScreen(menu.unloadRect,800,600));
    frame();resize({940,800});menu.tab=1;frame();frame();check(menu.previewRects.size()>=2);
    if(menu.previewRects.size()<2)return 3;
    model_renderer::ComPtr<ID3D11Device> device;model_renderer::ComPtr<ID3D11DeviceContext> context;
    check(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context)));if(!device)return 4;
    check(dx11_bridge::prepareLibrary(device.Get(),menu,state));
    const auto readback=[&](const model_renderer::Target& target){
        D3D11_TEXTURE2D_DESC desc{};target.color->GetDesc(&desc);desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        model_renderer::ComPtr<ID3D11Texture2D> staging;check(SUCCEEDED(device->CreateTexture2D(&desc,nullptr,&staging)));
        std::vector<unsigned char> pixels(desc.Width*desc.Height*4);if(!staging)return pixels;
        context->CopyResource(staging.Get(),target.color.Get());D3D11_MAPPED_SUBRESOURCE mapped{};
        if(SUCCEEDED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped))){for(unsigned y=0;y<desc.Height;++y)std::memcpy(pixels.data()+y*desc.Width*4,static_cast<const unsigned char*>(mapped.pData)+y*mapped.RowPitch,desc.Width*4);context->Unmap(staging.Get(),0);}else check(false);return pixels;
    };
    const auto original=readback(dx11_bridge::libraryModels[0]),other=readback(dx11_bridge::libraryModels[1]);
    const auto hover=[&](int index){const auto r=menu.previewRects[index];menu.cursor={(r.min.x+r.max.x)/2,(r.min.y+r.max.y)/2};};
    menu.selectedBlueprint=1;hover(0);const auto renders=dx11_bridge::libraryRenders;
    for(int n=0;n<120;++n){frame(1.0/120);check(dx11_bridge::prepareLibrary(device.Get(),menu,state));}
    check(menu.previewMotion.hovered==0&&menu.selectedBlueprint==1&&menu.previewMotion.angles[0]>17.9&&menu.previewMotion.angles[0]<18.1);
    check(menu.previewMotion.angles[1]==0&&dx11_bridge::libraryRenders-renders<=31);
    check(readback(dx11_bridge::libraryModels[0])!=original&&readback(dx11_bridge::libraryModels[1])==other);
    const auto frozen=menu.previewMotion.angles[0];menu.cursor={1590,1090};frame();frame();check(menu.previewMotion.angles[0]==frozen&&menu.previewMotion.hovered==-1);
    const auto stoppedRenders=dx11_bridge::libraryRenders;check(dx11_bridge::prepareLibrary(device.Get(),menu,state));check(dx11_bridge::libraryRenders==stoppedRenders);
    hover(1);frame();check(menu.previewMotion.angles[0]==frozen&&menu.previewMotion.angles[1]>0);
    menu.tab=0;const auto second=menu.previewMotion.angles[1];frame();check(menu.previewMotion.angles[1]==second);
    construction_controls::setOpen(false);frame();check(menu.previewMotion.hovered==-1&&menu.previewMotion.angles[1]==second);
    construction_controls::setOpen(true);menu.tab=1;frame();hover(0);frame(30);check(menu.previewMotion.angles[0]==frozen); // Long pauses do not jump.
    const auto& scene=state.library->entries[0].models;const preview_turntable::Bounds bounds(scene);
    for(int angle=0;angle<360;angle+=15){const auto matrix=bounds.matrix(angle);
        for(const auto& item:scene){const auto& mesh=model_mesh::all()[item.mesh];for(unsigned n=0;n<8;++n){
            const blueprint::Vec3 corner{n&1?mesh.high.x:mesh.low.x,n&2?mesh.high.y:mesh.low.y,n&4?mesh.high.z:mesh.low.z};const auto p=blueprint::add(item.position,blueprint::rotate(item.rotation,corner));
            for(unsigned row=0;row<3;++row){const double value=matrix[row]*p.x+matrix[4+row]*p.y+matrix[8+row]*p.z+matrix[12+row];check(std::isfinite(value)&&std::abs(value)<=.901);}
        }}
    }
    auto empty=std::make_shared<blueprint_library::Collection>();state.library=empty;frame();check(dx11_bridge::prepareLibrary(device.Get(),menu,state)&&menu.previewMotion.angles.empty()&&menu.modelThumbnails.empty());
    check(construction_controls::commands.load()==0&&blueprint_library::take().empty());
    // Save through the real footer, then recreate the menu with persisted size
    // and capture preferences. Position is deliberately absent from the profile.
    const std::wstring directory=L"settings-test-output/ui/";std::filesystem::create_directories(directory);user_settings::load(directory);
    resize({1180,740});menu.tab=4;menu.captureConnected=true;menu.captureNearby=false;menu.captureAtProject=false;menu.captureRadius=86;menu.projectTitle="Remember this base";menu.stageTitle="Second floor";frame();
    const auto click=[&](drizzy::Rect r){menu.cursor={(r.min.x+r.max.x)/2,(r.min.y+r.max.y)/2};frame();construction_menu::buttons.store(1);frame();construction_menu::buttons.store(0);frame();};
    click(menu.nearbyRect);check(menu.captureNearby&&onScreen(menu.sectionGapRect,1600,1100));menu.captureGap=.42f;frame();click(menu.extractionPreviewRect);
    const auto captureEvents=blueprint_library::take();check(captureEvents.size()==1&&captureEvents[0].nearby&&std::abs(captureEvents[0].sectionGap-.42)<.001&&captureEvents[0].connected);
    menu.cursor={menu.windowPos.x+100,menu.windowPos.y+12};frame();construction_menu::buttons.store(1);frame();menu.cursor.x+=150;menu.cursor.y+=60;frame();construction_menu::buttons.store(0);frame();
    const auto moved=menu.windowPos;
    check(onScreen(menu.saveConfigRect,1600,1100)&&onScreen(menu.configStatusRect,1600,1100)&&menu.saveConfigRect.max.x<menu.configStatusRect.min.x&&menu.configStatusRect.max.x<menu.unloadRect.min.x);
    const auto r=menu.saveConfigRect;menu.cursor={(r.min.x+r.max.x)/2,(r.min.y+r.max.y)/2};frame();construction_menu::buttons.store(1);frame();construction_menu::buttons.store(0);frame();
    check(user_settings::saveRequested.load());user_settings::flush();check(!user_settings::dirty.load()&&!user_settings::saveFailed.load());
    user_settings::load(directory);construction_menu::Menu restored;restored.initialize(font);restored.frame(state,1600,1100,.05);restored.frame(state,1600,1100,.05);
    check(restored.windowSize.x==1180&&restored.windowSize.y==740&&restored.tab==4&&restored.captureRadius==86&&restored.captureConnected&&!restored.captureAtProject&&restored.projectTitle=="Remember this base"&&restored.stageTitle=="Second floor"&&restored.captureNearby&&std::abs(restored.captureGap-.42)<.001);
    check(restored.windowPos.x==28&&restored.windowPos.y==76&&(restored.windowPos.x!=moved.x||restored.windowPos.y!=moved.y));
    restored.frame(state,800,600,.05);restored.frame(state,800,600,.05);check(onScreen(restored.saveConfigRect,800,600)&&onScreen(restored.unloadRect,800,600));
    check(construction_controls::commands.load()==0&&blueprint_library::take().empty());
    std::cout<<"Native resize/reopen/viewport recovery, responsive controls, hover-only timed rotation/GPU cache, real Save config click, persisted size/capture values with reset position and no construction commands: failures="<<failures<<"\n";
    return failures?1:0;
}
