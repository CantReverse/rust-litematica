#pragma once
#include "construction_controls.h"
#include "ghost_settings.h"
#include "user_settings.h"
#include "drizzy/ui.h"
#include "blueprint_library.h"
#include "preview_turntable.h"
#include "ui_theme.h"
#include <array>
#include <algorithm>
#include <string>

namespace construction_menu {
struct Snapshot {
    construction_controls::Mode mode=construction_controls::Mode::Build;
    unsigned total=0,complete=0,upgrades=0,incorrect=0;
    bool locked=false,visible=true,worldReady=false,upgradeReady=false;
    std::string stage="Waiting for client observations";
    bool hasBlueprint=true,busy=false;std::string activeName;
    blueprint::Vec3 position;double yaw=0;
    std::shared_ptr<const blueprint_library::Collection> library;
    std::shared_ptr<const base_project::Project> project;std::size_t selectedStage=0;bool placementOverview=false;
    std::shared_ptr<const std::vector<blueprint::Piece>> extraction;
    blueprint::Vec3 extractionExtent;bool extractionConnected=true,extractionProjectOrigin=false;
    bool extractionNearby=false;double extractionRadius=30,extractionGap=.35;
    std::string extractionMessage,projectMessage;
    std::shared_ptr<const std::vector<blueprint::Piece>> extractionDeployables;
};
inline std::mutex textMutex;inline std::vector<uint32_t> characters;
inline std::atomic<int> requestedPage{-1};
inline std::atomic<bool> wantsText{false},rawKeyboard{false};
static void character(uint32_t c){if(c>=32){std::lock_guard<std::mutex> lock(textMutex);if(characters.size()<256)characters.push_back(c);}}
inline std::atomic<int> deltaX{0},deltaY{0},absoluteX{-1},absoluteY{-1};
inline std::atomic<int> wheel{0};
inline std::atomic<unsigned> buttons{0},heldUponOpen{0};
inline std::atomic<bool> rawMouse{false};
static void open(bool value) {
    if(value&&!construction_controls::menuOpen.load()) {
        unsigned held=0;const int keys[]{VK_LBUTTON,VK_RBUTTON,VK_MBUTTON};
        for(unsigned i=0;i<3;++i)if(GetAsyncKeyState(keys[i])&0x8000)held|=1u<<i;
        heldUponOpen.store(held);buttons.store(0);deltaX.store(0);deltaY.store(0);absoluteX.store(-1);absoluteY.store(-1);rawMouse.store(false);
        rawKeyboard.store(false);std::lock_guard<std::mutex> lock(textMutex);characters.clear();
    }
    if(!value){construction_keys::capturing.store(-1);wantsText.store(false);}
    construction_controls::setOpen(value);
}
static void button(unsigned i,bool down){if(down)buttons.fetch_or(1u<<i);else buttons.fetch_and(~(1u<<i));}
static bool handle(HWND hwnd,UINT message,WPARAM w,LPARAM l) {
    if(GetForegroundWindow()!=hwnd)return false;
    // Reserve the menu hotkey even while closed; GetAsyncKeyState still lets
    // the worker detect its edge without also activating a Rust binding.
    if((message==WM_KEYDOWN||message==WM_SYSKEYDOWN)&&construction_keys::capturing.load()>=0&&construction_controls::menuOpen.load()){construction_keys::capture(static_cast<int>(w),construction_keys::modifiers());return true;}
    if((message==WM_KEYDOWN||message==WM_SYSKEYDOWN||message==WM_KEYUP||message==WM_SYSKEYUP)&&construction_keys::matches(construction_keys::Menu,static_cast<int>(w),construction_keys::modifiers()))return true;
    if(message==WM_INPUT) {
        RAWINPUT input{};UINT size=sizeof(input);
        if(GetRawInputData(reinterpret_cast<HRAWINPUT>(l),RID_INPUT,&input,&size,sizeof(RAWINPUTHEADER))==static_cast<UINT>(-1))return false;
        if(input.header.dwType==RIM_TYPEKEYBOARD&&construction_controls::menuOpen.load()&&construction_keys::capturing.load()>=0&&(input.data.keyboard.Flags&RI_KEY_BREAK)==0){construction_keys::capture(input.data.keyboard.VKey,construction_keys::modifiers());if(GET_RAWINPUT_CODE_WPARAM(w)==RIM_INPUT)DefWindowProcW(hwnd,message,w,l);return true;}
        if(input.header.dwType==RIM_TYPEKEYBOARD&&construction_keys::matches(construction_keys::Menu,input.data.keyboard.VKey,construction_keys::modifiers())){if(GET_RAWINPUT_CODE_WPARAM(w)==RIM_INPUT)DefWindowProcW(hwnd,message,w,l);return true;}
        if(!construction_controls::menuOpen.load())return false;
        bool consume=false;
        if(input.header.dwType==RIM_TYPEMOUSE) {
            rawMouse.store(true);const auto& mouse=input.data.mouse;
            if(mouse.usFlags&MOUSE_MOVE_ABSOLUTE){absoluteX.store(mouse.lLastX);absoluteY.store(mouse.lLastY);}
            else {absoluteX.store(-1);absoluteY.store(-1);deltaX.fetch_add(mouse.lLastX);deltaY.fetch_add(mouse.lLastY);}
            const USHORT downs[]{RI_MOUSE_LEFT_BUTTON_DOWN,RI_MOUSE_RIGHT_BUTTON_DOWN,RI_MOUSE_MIDDLE_BUTTON_DOWN};
            const USHORT ups[]{RI_MOUSE_LEFT_BUTTON_UP,RI_MOUSE_RIGHT_BUTTON_UP,RI_MOUSE_MIDDLE_BUTTON_UP};
            bool releaseOld=false;
            if(mouse.usButtonFlags&RI_MOUSE_WHEEL)wheel.fetch_add(static_cast<short>(mouse.usButtonData));
            for(unsigned i=0;i<3;++i){if(mouse.usButtonFlags&downs[i])button(i,true);if(mouse.usButtonFlags&ups[i]){button(i,false);releaseOld|=(heldUponOpen.fetch_and(~(1u<<i))&(1u<<i))!=0;}}
            consume=!releaseOld;
        }else if(input.header.dwType==RIM_TYPEKEYBOARD){consume=(input.data.keyboard.Flags&RI_KEY_BREAK)==0;if(consume&&wantsText.load()){rawKeyboard.store(true);BYTE keys[256]{};for(int i=0;i<256;++i)if(GetAsyncKeyState(i)&0x8000)keys[i]=128;wchar_t text[8]{};const int n=ToUnicodeEx(input.data.keyboard.VKey,input.data.keyboard.MakeCode,keys,text,8,4,GetKeyboardLayout(0));for(int i=0;i<n;++i)character(text[i]);}}
        if(consume&&GET_RAWINPUT_CODE_WPARAM(w)==RIM_INPUT)DefWindowProcW(hwnd,message,w,l);
        return consume;
    }
    if(!construction_controls::menuOpen.load())return false;
    switch(message) {
    case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:button(0,true);return true;
    case WM_RBUTTONDOWN:case WM_RBUTTONDBLCLK:button(1,true);return true;
    case WM_MBUTTONDOWN:case WM_MBUTTONDBLCLK:button(2,true);return true;
    case WM_LBUTTONUP:button(0,false);return false;
    case WM_RBUTTONUP:button(1,false);return false;
    case WM_MBUTTONUP:button(2,false);return false;
    case WM_MOUSEMOVE:
        if(!rawMouse.load()){absoluteX.store(static_cast<short>(LOWORD(l)));absoluteY.store(static_cast<short>(HIWORD(l)));}
        return true;
    case WM_MOUSEWHEEL:if(!rawMouse.load())wheel.fetch_add(GET_WHEEL_DELTA_WPARAM(w));return true;
    case WM_CHAR:case WM_SYSCHAR:if(!rawKeyboard.load())character(static_cast<uint32_t>(w));return true;
    case WM_MOUSEHWHEEL:case WM_KEYDOWN:case WM_SYSKEYDOWN:return true;
    default:return false; // Preserve releases/focus/window lifecycle for Rust.
    }
}
struct Menu {
    drizzy::Ui ui;drizzy::Vec2 cursor{100,200};bool wasOpen=false;
    std::array<drizzy::Rect,3> modeRects{};
    drizzy::Rect unloadRect{},closeRect{},saveConfigRect{},configStatusRect{},delayRect{},minusRect{},plusRect{},pauseRect{},pauseMinusRect{},pausePlusRect{};
    drizzy::Vec2 windowPos{},windowSize{940,800};bool compact=false;ULONGLONG frameTick=0;
    int tab=0,selectedBlueprint=0;std::array<drizzy::Rect,6> tabRects{};
    std::vector<drizzy::Rect> galleryRects;drizzy::Rect useBlueprintRect{},applyTransformRect{};
    std::vector<drizzy::TextureId> modelThumbnails;
    std::vector<drizzy::Rect> previewRects;
    std::shared_ptr<const blueprint_library::Collection> previewLibrary;
    preview_turntable::Motion previewMotion;int hoveredPreview=-1,galleryColumns=1;
    void syncPreviews(const Snapshot& state){if(previewLibrary!=state.library){previewLibrary=state.library;previewMotion.reset(state.library?state.library->entries.size():0);hoveredPreview=-1;}}
    bool twoColumns()const{return ui.GetContentRegionAvail().x>=620;}
    float timingWidth(float buttonsWidth)const{return (std::max)(140.0f,ui.GetContentRegionAvail().x-buttonsWidth-34);}
    void nextControl(float required){if(ui.GetCursorScreenPos().x+ui.GetContentRegionAvail().x-ui.GetItemRectMax().x>=required+ui.Style().itemSpacing.x)ui.SameLine();}
    void quiet(std::string_view value){ui.PushStyleColor(drizzy::UiColor::Text,builder_ui::muted);ui.TextWrapped(value);ui.PopStyleColor();}
    drizzy::Rect xRect{};
    drizzy::Rect transparencyRect{},transparencyResetRect{};
    drizzy::Rect retryRect{},confirmationRect{},retryResetRect{},retryStatusRect{},retryMinusRect{},retryPlusRect{},confirmationMinusRect{},confirmationPlusRect{};
    bool captureConnected=true,captureAtProject=true,captureNearby=false;float captureRadius=30,captureGap=.35f;drizzy::Rect nearbyRect{},sectionGapRect{},captureRadiusRect{};
    std::string projectTitle="New base",stageTitle="Starter";
    drizzy::Rect extractionPreviewRect{},extractionCancelRect{},saveProjectRect{},appendStageRect{};
    std::vector<drizzy::Rect> stageRects;
#ifdef RUST_MENU_TEST_INPUT
    void(*testInput)(drizzy::UiInput&)=nullptr;
#endif
    std::array<drizzy::Rect,construction_keys::Count> keyRects{};
    bool editInitialized=false;float editPosition[3]{},editYaw=0;std::string editingName;
    static drizzy::Rect rect(drizzy::Ui& ui){return {ui.GetItemRectMin(),ui.GetItemRectMax()};}
    void captureEvent(blueprint_library::EventKind kind) {
        blueprint_library::Event e{kind,{},{},0};e.name=projectTitle;e.stageName=stageTitle;e.connected=captureConnected;e.projectOrigin=captureAtProject;e.radius=captureRadius;e.nearby=captureConnected&&captureNearby;e.sectionGap=captureGap;blueprint_library::post(std::move(e));
    }
#include "construction_views.inl"
    void initialize(drizzy::Font* font) {
        builder_ui::apply(ui,font);const auto saved=user_settings::ui();
        windowSize={static_cast<float>(saved.width),static_cast<float>(saved.height)};
        if(user_settings::loaded.load())tab=saved.page;
        captureConnected=saved.connected;captureAtProject=saved.projectOrigin;captureRadius=saved.radius;projectTitle=saved.baseName;stageTitle=saved.stageName;captureNearby=saved.nearby;captureGap=saved.sectionGap;
    }
    const drizzy::DrawData& frame(const Snapshot& state,float width,float height,double elapsed=-1) {
        const auto now=GetTickCount64();if(elapsed<0)elapsed=frameTick?static_cast<double>(now-frameTick)/1000:0;frameTick=now;
        auto& input=ui.Input();input.displaySize={width,height};input.deltaTime=static_cast<float>((std::clamp)(elapsed,.001,.1));
        syncPreviews(state);hoveredPreview=-1;
        const bool opened=construction_controls::menuOpen.load();
        if(opened&&!wasOpen){cursor={100,220};if(!state.hasBlueprint&&!user_settings::loaded.load())tab=1;}
        wasOpen=opened;
        const int ax=absoluteX.exchange(-1),ay=absoluteY.exchange(-1);
        if(ax>=0&&ay>=0){if(rawMouse.load())cursor={static_cast<float>(ax)*width/65535,static_cast<float>(ay)*height/65535};else cursor={static_cast<float>(ax),static_cast<float>(ay)};}
        cursor.x=(std::clamp)(cursor.x+static_cast<float>(deltaX.exchange(0)),0.0f,width-1);
        cursor.y=(std::clamp)(cursor.y+static_cast<float>(deltaY.exchange(0)),0.0f,height-1);
        input.mousePos=opened?cursor:drizzy::Vec2{-1e30f,-1e30f};
        input.mouseWheel=opened?static_cast<float>(wheel.exchange(0))/120:0;
        const unsigned down=buttons.load();for(unsigned i=0;i<3;++i)input.mouseDown[i]=opened&&(down&(1u<<i));
        const int keys[]{VK_TAB,VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,VK_PRIOR,VK_NEXT,VK_HOME,VK_END,VK_INSERT,VK_DELETE,VK_BACK,VK_SPACE,VK_RETURN,VK_ESCAPE,'A','C','V','X','Y','Z'};
        for(unsigned i=0;i<std::size(keys);++i)input.SetKey(static_cast<drizzy::Key>(i),opened&&(GetAsyncKeyState(keys[i])&0x8000)!=0);
        input.keyCtrl=(GetAsyncKeyState(VK_CONTROL)&0x8000)!=0;input.keyShift=(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0;input.keyAlt=(GetAsyncKeyState(VK_MENU)&0x8000)!=0;
        {std::lock_guard<std::mutex> lock(textMutex);input.characters.swap(characters);characters.clear();}
#ifdef RUST_MENU_TEST_INPUT
        if(testInput)testInput(input);
#endif
        const drizzy::Vec2 minimum{(std::min)(680.0f,width-16),(std::min)(560.0f,height-16)};
        const drizzy::Vec2 fitted{(std::clamp)(windowSize.x,minimum.x,width-16),(std::clamp)(windowSize.y,minimum.y,height-16)};
        compact=fitted.y<720||fitted.x<860;
        ui.Style().windowPadding=compact?drizzy::Vec2{18,12}:drizzy::Vec2{20,18};
        ui.Style().itemSpacing={10,compact?6.0f:8.0f};
        ui.Style().framePadding=compact?drizzy::Vec2{10,5}:drizzy::Vec2{12,8};
        ui.NewFrame();
        if(opened) {
            ui.SetNextWindowPos({(std::min)(28.0f,width-fitted.x),(std::min)(76.0f,height-fitted.y)},drizzy::Cond::FirstUseEver);
            ui.SetNextWindowSize(fitted,windowSize.x!=fitted.x||windowSize.y!=fitted.y?drizzy::Cond::Always:drizzy::Cond::FirstUseEver);
            if(windowPos.x<0||windowPos.y<0||windowPos.x+fitted.x>width||windowPos.y+fitted.y>height)
                ui.SetNextWindowPos({(std::clamp)(windowPos.x,0.0f,width-fitted.x),(std::clamp)(windowPos.y,0.0f,height-fitted.y)},drizzy::Cond::Always);
            const auto priorMinimum=ui.Style().windowMinSize;ui.Style().windowMinSize=minimum;
            const bool visible=ui.Begin("Rust Litematica",nullptr,drizzy::WindowFlags::NoCollapse|drizzy::WindowFlags::NoSavedSettings|drizzy::WindowFlags::NoScrollbar);
            ui.Style().windowMinSize=priorMinimum;windowPos=ui.GetWindowPos();windowSize=ui.GetWindowSize();
            if(visible) {
                if(const int page=requestedPage.exchange(-1);page>=0&&page<6)tab=page;
                const float bodyHeight=(std::max)(200.0f,ui.GetContentRegionAvail().y-52);
                ui.PushStyleColor(drizzy::UiColor::ChildBg,builder_ui::sidebar);
                ui.PushStyleVar(drizzy::UiStyleVar::WindowPadding,{12,14});
                if(ui.BeginChild("Navigation",{windowSize.x<860?170.0f:190.0f,bodyHeight},false))navigation(state);
                ui.EndChild();ui.PopStyleVar();ui.PopStyleColor();ui.SameLine(0,12);
                const std::string pageId="Page##"+std::to_string(tab);
                if(ui.BeginChild(pageId,{0,bodyHeight},false)){
                    if(tab==1)gallery(state);else if(tab==2)transform(state);else if(tab==3)keybinds();
                    else if(tab==4)extraction(state);else if(tab==5)stages(state);else build(state);
                }ui.EndChild();
                ui.Dummy({0,2});
                if(ui.Button("Close menu",{150,34}))open(false);closeRect=rect(ui);ui.SameLine();
                if(ui.Button("Save config",{110,34}))user_settings::requestSave();saveConfigRect=rect(ui);
                if(ui.IsItemHovered())ui.SetTooltip(user_settings::help());
                ui.SameLine();ui.AlignTextToFramePadding();
                ui.TextColored(user_settings::saveFailed.load()||user_settings::loadFailed.load()?builder_ui::warning:builder_ui::muted,builder_ui::fit(*ui.Style().font,user_settings::status(),15,windowSize.x-480));configStatusRect=rect(ui);
                if(ui.IsItemHovered())ui.SetTooltip(user_settings::help());
                ui.SameLine(windowSize.x-174);
                ui.PushStyleColor(drizzy::UiColor::Button,builder_ui::background);
                ui.PushStyleColor(drizzy::UiColor::Text,builder_ui::muted);
                if(ui.Button("Unload overlay",{130,34}))construction_controls::command(construction_controls::Unload);unloadRect=rect(ui);ui.PopStyleColor(2);
            }
            ui.End();
            user_settings::updateUi({static_cast<int>(std::lround(windowSize.x)),static_cast<int>(std::lround(windowSize.y)),tab,captureConnected,captureAtProject,captureRadius,projectTitle,stageTitle,captureNearby,captureGap});
        }
        previewMotion.advance(opened&&tab==1?hoveredPreview:-1,elapsed);
        const auto& data=ui.Render();wantsText.store(opened&&ui.Output().wantTextInput);return data;
    }
};
}
