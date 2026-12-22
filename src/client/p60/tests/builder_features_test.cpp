#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#define RUST_MENU_TEST_INPUT
#include "validator.cpp"
#include <iostream>
#include <source_location>
static int inputStep=0;
static void testInput(drizzy::UiInput& input){input.keyCtrl=inputStep==1;input.SetKey(drizzy::Key::A,inputStep==1);input.SetKey(drizzy::Key::Enter,inputStep==3);if(inputStep==2)input.AddCharactersUtf8("-123.5");}
static silent_foundation::NativePlacement* __fastcall biasedTerrain(silent_foundation::NativePlacement* out,U,const silent_foundation::Target* t,U){auto p=silent_foundation::vec(t->position);auto q=preview::yaw(silent_foundation::heading(t->rayDirection)+t->rotation.y+180);p=blueprint::add(p,blueprint::rotate(q,{0,0,.25}));out->position[0]=static_cast<float>(p.x);out->position[1]=static_cast<float>(p.y);out->position[2]=static_cast<float>(p.z);out->rotation[0]=static_cast<float>(q.x);out->rotation[1]=static_cast<float>(q.y);out->rotation[2]=static_cast<float>(q.z);out->rotation[3]=static_cast<float>(q.w);return out;}
int main(){unsigned failures=0;auto check=[&](bool ok,std::source_location where=std::source_location::current()){if(!ok){++failures;std::cout<<"FAIL "<<where.line()<<"\n";}};
    const auto library=blueprint_library::scan(L"../../../blueprints");check(library->error.empty()&&library->entries.size()>=2);bool found=false;
    for(const auto& e:library->entries){check(e.error.empty()&&!e.thumbnail.empty());if(e.path.filename()==L"default-2x2.blueprint.json"){found=true;check(e.pieces==16&&e.foundations==4);}for(const auto& face:e.thumbnail)for(auto v:face.points)check(std::isfinite(v.x)&&std::isfinite(v.y)&&v.x>=0&&v.x<=300&&v.y>=0&&v.y<=190);}check(found);
    // Hiding foundations must not alter stored pieces, framing, or visible
    // geometry. Opaque faces need far-to-near ordering and finite shading.
    auto thumbnailBase=blueprint_library::read(L"../../../blueprints/default-2x2.blueprint.json");
    const auto originalCount=thumbnailBase.pieces.size();auto noFoundations=thumbnailBase;
    std::erase_if(noFoundations.pieces,[](const auto& p){return building_piece::foundation(preview::role(p.piece.prefab));});
    const auto completePreview=blueprint_library::thumbnail(thumbnailBase),trimmedPreview=blueprint_library::thumbnail(noFoundations);
    check(thumbnailBase.pieces.size()==originalCount&&completePreview.size()==trimmedPreview.size()&&!completePreview.empty());
    for(std::size_t i=0;i<completePreview.size();++i){
        check(i==0||completePreview[i-1].depth<=completePreview[i].depth);
        check(std::isfinite(completePreview[i].shade)&&completePreview[i].shade>=.66f&&completePreview[i].shade<=1.0f);
        check(completePreview[i].points.size()==trimmedPreview[i].points.size());
        for(std::size_t j=0;j<completePreview[i].points.size();++j){check(completePreview[i].points[j].x==trimmedPreview[i].points[j].x&&completePreview[i].points[j].y==trimmedPreview[i].points[j].y);}
    }
    auto foundationOnly=thumbnailBase;std::erase_if(foundationOnly.pieces,[](const auto& p){return !building_piece::foundation(preview::role(p.piece.prefab));});
    check(!foundationOnly.pieces.empty()&&blueprint_library::thumbnail(foundationOnly).empty());
    check(preview::world({},{}).empty());
    std::filesystem::create_directory(L"library-test");std::filesystem::copy_file(L"../../../blueprints/default-2x2.blueprint.json",L"library-test/valid.json",std::filesystem::copy_options::overwrite_existing);{std::ofstream f("library-test/invalid.json");f<<"{bad";}const auto mixed=blueprint_library::scan(L"library-test");check(mixed->entries.size()==2&&mixed->entries[0].error.size()>0&&mixed->entries[1].pieces==16);
    using namespace construction_keys;reset();check(defaults[Menu]==VK_INSERT&&defaults[Lock]==VK_NUMPAD2&&matches(Menu,VK_INSERT,0)&&!matches(Menu,VK_F10,0));
    for(int i=0;i<Count;++i){check(valid(defaults[i]));check((defaults[i]&255)<VK_F1||(defaults[i]&255)>VK_F24);for(int j=0;j<i;++j)check(!conflict(i,defaults[i],j,defaults[j]));}
    check(label(VK_NUMPAD7)=="Num 7"&&label(Ctrl|VK_DIVIDE)=="Ctrl+Num /"&&label(VK_ADD)=="Num +");
    check(assign(Assist,'Q'));check(matches(Assist,'Q',Shift)&&matches(Assist,'Q',Ctrl|Shift));check(!assign(Lock,Ctrl|'Q'));check(!assign(Follow,VK_INSERT));capturing.store(Rotate);check(capture(VK_ESCAPE,0)&&capturing.load()==-1);capturing.store(Export);check(capture('P',Ctrl)&&bindings[Export].load()==(Ctrl|'P'));capturing.store(Export);check(capture(VK_BACK,0)&&bindings[Export].load()==0);
    settingsPath=L"keybinds-test.cfg";check(save());reset();check(load(settingsPath)&&bindings[Assist].load()=='Q');{std::ofstream f("keybinds-invalid-test.cfg");f<<"bad";}check(!load(L"keybinds-invalid-test.cfg")&&bindings[Assist].load()=='Q');reset();dirty.store(false);settingsPath.clear();
    {std::ofstream f("keybinds-legacy-test.cfg");f<<"RustLitematica.Keys.v1\n";for(int i=0;i<Count;++i)f<<i<<' '<<legacyDefaults[i]<<'\n';}
    check(load(L"keybinds-legacy-test.cfg")&&dirty.load());for(int i=0;i<Count;++i)check(bindings[i].load()==defaults[i]);
    check(save());dirty.store(false);check(load(settingsPath)&&!dirty.load()&&bindings[Menu].load()==VK_INSERT);
    {std::ofstream f("keybinds-custom-legacy-test.cfg");f<<"RustLitematica.Keys.v1\n";for(int i=0;i<Count;++i)f<<i<<' '<<(i==Assist?'Q':legacyDefaults[i])<<'\n';}
    check(load(L"keybinds-custom-legacy-test.cfg")&&!dirty.load()&&bindings[Menu].load()==VK_F10&&bindings[Assist].load()=='Q');
    reset();dirty.store(false);settingsPath.clear();
    // The display preference is independent of keybinds and construction state.
    std::filesystem::remove(L"display-preference-test.cfg");
    check(ghost_settings::transparency.load()==55);check(ghost_settings::setTransparency(90));check(!ghost_settings::setTransparency(91)&&!ghost_settings::setTransparency(-1));
    check(!ghost_settings::load(L"display-preference-test.cfg"));ghost_settings::flush(true);check(!ghost_settings::dirty.load()&&!ghost_settings::saveFailed.load());
    ghost_settings::setTransparency(0);check(ghost_settings::load(L"display-preference-test.cfg")&&ghost_settings::transparency.load()==90);
    for(const auto* text:{"RustLitematica.Display.v1\n-1\n","RustLitematica.Display.v1\n91\n","RustLitematica.Display.v1\n25 extra\n","bad\n55\n"}){
        {std::ofstream f("display-invalid-test.cfg");f<<text;}check(!ghost_settings::load(L"display-invalid-test.cfg")&&ghost_settings::transparency.load()==90);
    }
    ghost_settings::settingsPath=L"nonexistent-display-directory/display.cfg";ghost_settings::setTransparency(55);ghost_settings::flush(true);check(ghost_settings::dirty.load()&&ghost_settings::saveFailed.load());
    ghost_settings::settingsPath=L"display-preference-test.cfg";ghost_settings::flush(true);check(!ghost_settings::dirty.load()&&!ghost_settings::saveFailed.load());
    // Retry preferences are versioned, bounded and saved atomically beside
    // the DLL; rejected files never partially apply either value.
    std::filesystem::remove(L"retry-preference-test.cfg");
    check(retry_settings::confirmationMs.load()==3000&&retry_settings::cooldownMs.load()==1000);
    check(!retry_settings::load(L"retry-preference-test.cfg"));
    retry_settings::setConfirmation(1500);retry_settings::setCooldown(250);retry_settings::flush(true);
    check(!retry_settings::dirty.load()&&!retry_settings::saveFailed.load());
    retry_settings::reset();check(retry_settings::load(L"retry-preference-test.cfg")&&retry_settings::confirmationMs.load()==1500&&retry_settings::cooldownMs.load()==250);
    for(const auto* text:{"RustLitematica.Retry.v1\n499 250\n","RustLitematica.Retry.v1\n10001 250\n","RustLitematica.Retry.v1\n500 99\n","RustLitematica.Retry.v1\n500 5001\n","RustLitematica.Retry.v1\n500\n","RustLitematica.Retry.v1\n500 100 extra\n","RustLitematica.Retry.v1\n500 999999999999999\n","bad\n500 100\n"}){
        {std::ofstream f("retry-invalid-test.cfg");f<<text;}
        check(!retry_settings::load(L"retry-invalid-test.cfg")&&retry_settings::confirmationMs.load()==1500&&retry_settings::cooldownMs.load()==250);
    }
    retry_settings::settingsPath=L"nonexistent-retry-directory/retry.cfg";retry_settings::reset();retry_settings::flush(true);
    check(retry_settings::dirty.load()&&retry_settings::saveFailed.load());
    retry_settings::settingsPath=L"retry-preference-test.cfg";retry_settings::flush(true);check(!retry_settings::dirty.load()&&!retry_settings::saveFailed.load());
    blueprint::Piece square;square.prefab=building_piece::definitions[0].path;square.numericPrefab=72949757;square.rotation=preview::yaw(37);
    check(!placement_preflight::foundationClearOfPlayer(square,{0,1.6,0}));check(!placement_preflight::foundationClearOfPlayer(square,blueprint::add(blueprint::rotate(square.rotation,{1.7,0,0}),{0,1.6,0})));check(placement_preflight::foundationClearOfPlayer(square,{3,1.6,0}));check(placement_preflight::foundationClearOfPlayer(square,{0,5,0}));
    auto triangle=square;triangle.prefab=building_piece::definitions[4].path;triangle.numericPrefab=3234260181;triangle.rotation={};check(!placement_preflight::foundationClearOfPlayer(triangle,{0,1.6,1}));check(placement_preflight::foundationClearOfPlayer(triangle,{1.7,1.6,2.4}));
    auto target=silent_foundation::makeTarget(triangle,{2,1.6,-1},{{},0,true});check(silent_foundation::terrainPose(target,triangle,{2,1.6,-1},0,0,biasedTerrain)==0);silent_foundation::NativePlacement pose{};biasedTerrain(&pose,0,&target,0);check(silent_foundation::poseMatches(pose,triangle));
    drizzy::FontAtlas atlas;auto* font=builder_ui::addFont(atlas);check(font&&atlas.Build());construction_menu::Menu menu;menu.initialize(font);menu.testInput=&testInput;construction_menu::Snapshot state;state.hasBlueprint=false;state.library=library;state.stage="Choose a blueprint";construction_menu::open(true);construction_menu::buttons.store(0);
    auto frame=[&](){menu.frame(state,1280,1000);};auto click=[&](drizzy::Rect r){menu.cursor={(r.min.x+r.max.x)/2,(r.min.y+r.max.y)/2};construction_menu::buttons.store(1);frame();construction_menu::buttons.store(0);frame();};frame();check(menu.tab==1&&menu.galleryRects.size()==library->entries.size());check(blueprint_library::take().empty());click(menu.galleryRects[0]);click(menu.useBlueprintRect);auto events=blueprint_library::take();check(events.size()==1&&events[0].kind==blueprint_library::EventKind::Select&&events[0].path==library->entries[0].path);
    state.hasBlueprint=true;state.activeName="test";state.position={10,2,30};state.yaw=45;click(menu.tabRects[2]);check(menu.editPosition[0]==10&&menu.editYaw==45);click(menu.xRect);inputStep=1;frame();inputStep=2;frame();inputStep=3;frame();inputStep=0;frame();check(std::abs(menu.editPosition[0]+123.5f)<.001f);menu.editYaw=135;click(menu.applyTransformRect);events=blueprint_library::take();check(events.size()==1&&events[0].kind==blueprint_library::EventKind::Transform&&events[0].position.x==-123.5&&events[0].yaw==135);
    const auto oldEpoch=construction_controls::epoch.load();const auto oldCommands=construction_controls::commands.load();
    const auto slider=menu.transparencyRect;menu.cursor={slider.min.x+2,(slider.min.y+slider.max.y)/2};construction_menu::buttons.store(1);frame();check(ghost_settings::transparency.load()==0);
    menu.cursor.x=slider.max.x-2;frame();construction_menu::buttons.store(0);frame();check(ghost_settings::transparency.load()==90);
    check(construction_controls::epoch.load()==oldEpoch&&construction_controls::commands.load()==oldCommands&&blueprint_library::take().empty());
    click(menu.transparencyResetRect);check(ghost_settings::transparency.load()==55);ghost_settings::flush(true);
    click(menu.tabRects[0]);
    const auto drag=[&](drizzy::Rect r){menu.cursor={r.min.x+1,(r.min.y+r.max.y)/2};construction_menu::buttons.store(1);frame();construction_menu::buttons.store(0);frame();};
    drag(menu.confirmationRect);check(retry_settings::confirmationMs.load()==500);
    click(menu.confirmationMinusRect);check(retry_settings::confirmationMs.load()==500);
    click(menu.confirmationPlusRect);check(retry_settings::confirmationMs.load()==600);
    auto retry=menu.retryRect;click({{retry.max.x-1,retry.min.y},{retry.max.x-1,retry.max.y}});check(retry_settings::cooldownMs.load()==5000);
    click(menu.retryPlusRect);check(retry_settings::cooldownMs.load()==5000);
    click(menu.retryMinusRect);check(retry_settings::cooldownMs.load()==4900);
    drag(menu.retryRect);check(retry_settings::cooldownMs.load()==100&&retry_settings::confirmationMs.load()==600);
    auto confirmation=menu.confirmationRect;click({{confirmation.max.x-1,confirmation.min.y},{confirmation.max.x-1,confirmation.max.y}});check(retry_settings::confirmationMs.load()==10000);
    click(menu.retryResetRect);check(retry_settings::confirmationMs.load()==3000&&retry_settings::cooldownMs.load()==1000);
    check(construction_controls::epoch.load()==oldEpoch&&construction_controls::commands.load()==oldCommands&&blueprint_library::take().empty());
    retry_settings::flush(true);
    click(menu.tabRects[3]);click(menu.keyRects[Menu]);check(capturing.load()==Menu);capture(VK_F11,0);check(bindings[Menu].load()==VK_F11);reset();dirty.store(false);click(menu.closeRect);check(!construction_controls::menuOpen.load());
    std::cout<<"Retry timing sliders/steps/reset and saved preference validation/recovery; ghost transparency, construction-command isolation, foundation-free library geometry, Insert/numpad defaults, keybind migration, placement and typed transform UI: failures="<<failures<<"\n";return failures?1:0;
}
