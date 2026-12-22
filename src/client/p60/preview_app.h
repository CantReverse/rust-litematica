#pragma once
#include "ghost_geometry.h"
#include <objidl.h>
#include <gdiplus.h>
#include <commdlg.h>
#include <fstream>
#include <thread>
#include <mutex>
#include <chrono>
#include "frame_continuity.h"
#include "dx11_bridge.h"
#include "auto_aim.h"
#include "placement_trace.h"
#include "silent_foundation.h"
#include "silent_upgrade.h"
#include "construction_workflow.h"
#include "extraction_preview.h"
#include "stage_placement.h"

namespace preview_app {
static int runtimeSelfTest() {
    std::mutex mutex;unsigned count=0;std::vector<std::thread> threads;
    for(unsigned i=0;i<4;++i)threads.emplace_back([&](){for(unsigned n=0;n<10000;++n){std::lock_guard<std::mutex> lock(mutex);++count;}});
    for(auto& thread:threads)thread.join();
    return count==40000?0:1;
}
struct Quiet { Quiet(){diagnostic::silent=true;} ~Quiet(){diagnostic::silent=false;} };
static bool sameWorld(capture_test::Snapshot& a,capture_test::Snapshot& b) {
    if (!a.error.empty()||!b.error.empty()||a.local!=b.local||a.records.size()!=b.records.size()) return false;
    const auto order=[](const auto& x,const auto& y){return x.object<y.object;};
    std::sort(a.records.begin(),a.records.end(),order); std::sort(b.records.begin(),b.records.end(),order);
    for (std::size_t i=0;i<a.records.size();++i) {
        const auto& x=a.records[i]; const auto& y=b.records[i];
        if (!x.error.empty()||!y.error.empty()||x.object!=y.object||x.klass!=y.klass||x.piece.numericPrefab!=y.piece.numericPrefab||
            x.piece.grade!=y.piece.grade||x.piece.prefab!=y.piece.prefab||preview::distance(x.piece.position,y.piece.position)>0.0001||
            preview::angle(x.piece.rotation,y.piece.rotation)>0.001) return false;
    }
    return true;
}
static bool sameDeployables(capture_test::Snapshot& a,capture_test::Snapshot& b) {
    if(!a.error.empty()||!b.error.empty()||!a.deployableError.empty()||!b.deployableError.empty()||a.local!=b.local||a.deployables.size()!=b.deployables.size())return false;
    const auto order=[](const auto& x,const auto& y){return x.object<y.object;};std::sort(a.deployables.begin(),a.deployables.end(),order);std::sort(b.deployables.begin(),b.deployables.end(),order);
    for(std::size_t i=0;i<a.deployables.size();++i){const auto& x=a.deployables[i];const auto& y=b.deployables[i];if(!x.error.empty()||!y.error.empty()||x.object!=y.object||x.klass!=y.klass||x.piece.prefab!=y.piece.prefab||x.piece.numericPrefab!=y.piece.numericPrefab||preview::distance(x.piece.position,y.piece.position)>.0001||preview::angle(x.piece.rotation,y.piece.rotation)>.001)return false;}
    return true;
}
struct World { std::shared_ptr<const std::vector<model_scene::Instance>> occluders;std::mutex mutex; std::vector<blueprint::Piece> pieces;std::vector<U> objects; U local=0;bool ready=false; std::string error="Waiting for client scan"; ULONGLONG tick=0; std::vector<blueprint::Piece> deployables;std::vector<U> deployableObjects;bool deployablesReady=false;std::string deployableError; };
static void poll(U base,World& world,const std::atomic<bool>& stop) {
    Quiet quiet;ULONGLONG logTick=0;
    while (!stop.load()) {
        const auto scanStart=std::chrono::steady_clock::now();
        try {
            auto a=capture_test::scan(base),b=capture_test::scan(base);
            const bool valid=sameWorld(a,b);
            const bool deployablesValid=valid&&sameDeployables(a,b);
            const double scanMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-scanStart).count();
            if(GetTickCount64()-logTick>=5000){diagnostic::silent=false;diagnostic::printf("[WORLD SCAN] pair_ms=%.2f entities=%u buildings=%zu accepted=%s error=%s\n",scanMs,b.scanned,b.records.size(),valid?"YES":"NO",valid?"none":!a.error.empty()?a.error.c_str():!b.error.empty()?b.error.c_str():"records changed or unreadable");diagnostic::silent=true;logTick=GetTickCount64();}
            std::lock_guard<std::mutex> lock(world.mutex);
            world.error=valid?"":!a.error.empty()?a.error:!b.error.empty()?b.error:"World changed during scan";
            world.deployablesReady=deployablesValid;world.deployableError=deployablesValid?"":!a.deployableError.empty()?a.deployableError:!b.deployableError.empty()?b.deployableError:"Deployable observations changed; refresh after the scene settles";
            if(deployablesValid){world.deployables.clear();world.deployableObjects.clear();for(const auto& r:b.deployables){world.deployables.push_back(r.piece);world.deployableObjects.push_back(r.object);}}
            if (valid) {
                world.pieces.clear();world.objects.clear(); world.local=b.local;world.ready=true; world.tick=GetTickCount64();
                for (const auto& r:b.records){world.pieces.push_back(r.piece);world.objects.push_back(r.object);}
                world.occluders=deployablesValid?dx11_bridge::occluderScene(world.pieces,world.deployables):nullptr;
            }
        } catch (...) { std::lock_guard<std::mutex> lock(world.mutex); world.error="Client scan exception";world.deployablesReady=false;world.deployableError="Client scan exception"; }
        for (unsigned i=0;i<4&&!stop.load();++i) Sleep(25);
    }
}
static preview::Blueprint file(const std::wstring& path) {
    std::ifstream stream(path,std::ios::binary|std::ios::ate);
    if (!stream) throw std::runtime_error("Cannot open blueprint JSON");
    const auto length=stream.tellg();
    if (length<=0||length>2*1024*1024) throw std::runtime_error("Blueprint file exceeds 2 MiB or is empty");
    std::string text(static_cast<std::size_t>(length),'\0'); stream.seekg(0); stream.read(&text[0],length);
    if (!stream) throw std::runtime_error("Incomplete blueprint file read");
    return preview::load(text);
}
// Legacy radius fixture helper. Interactive export uses reviewed extraction.
static std::vector<blueprint::Piece> exportPieces(const std::vector<blueprint::Piece>& world,blueprint::Vec3 center) {
    std::vector<blueprint::Piece> pieces;const blueprint::Piece* origin=nullptr;double nearest=15;
    for(const auto& p:world)if(preview::role(p.prefab)>=0&&preview::distance(p.position,center)<=15){
        pieces.push_back(p);if(building_piece::foundation(preview::role(p.prefab))&&preview::distance(p.position,center)<nearest){nearest=preview::distance(p.position,center);origin=&p;}
    }
    if(!origin||pieces.empty()||pieces.size()>512)throw std::runtime_error("Nearby capture needs a foundation and 1-512 pieces within 15m");
    const auto first=std::find_if(pieces.begin(),pieces.end(),[&](const auto& p){return p.numericPrefab==origin->numericPrefab&&preview::distance(p.position,origin->position)<1e-6&&preview::angle(p.rotation,origin->rotation)<1e-5;});
    if(first==pieces.end())throw std::runtime_error("Capture origin unavailable");std::iter_swap(pieces.begin(),first);return pieces;
}
static LRESULT CALLBACK procedure(HWND hwnd,UINT message,WPARAM w,LPARAM l) {
    if (message==WM_NCHITTEST) return HTTRANSPARENT;
    if (message==WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(hwnd,message,w,l);
}
struct WindowSearch { HWND hwnd=nullptr; long long area=0; };
static BOOL CALLBACK findWindow(HWND hwnd,LPARAM parameter) {
    DWORD pid=0; GetWindowThreadProcessId(hwnd,&pid);
    if (pid!=GetCurrentProcessId()||!IsWindowVisible(hwnd)||GetWindow(hwnd,GW_OWNER)) return TRUE;
    wchar_t name[128]{}; GetClassNameW(hwnd,name,128);
    if (!std::wcscmp(name,L"RustBlueprintGuideP14")||!std::wcscmp(name,L"ConsoleWindowClass")) return TRUE;
    RECT r{}; GetClientRect(hwnd,&r); const long long area=static_cast<long long>(r.right)*r.bottom;
    auto& result=*reinterpret_cast<WindowSearch*>(parameter);
    if (r.right>=640&&r.bottom>=360&&area>result.area) { result.hwnd=hwnd; result.area=area; }
    return TRUE;
}
struct Canvas {
    HDC dc=nullptr; HBITMAP bitmap=nullptr; HGDIOBJ old=nullptr; void* bits=nullptr; int width=0,height=0;
    ~Canvas(){clear();}
    void clear(){if(dc&&old)SelectObject(dc,old); if(bitmap)DeleteObject(bitmap); if(dc)DeleteDC(dc); dc=nullptr;bitmap=nullptr;old=nullptr;bits=nullptr;width=height=0;}
    bool resize(int w,int h) {
        if (width==w&&height==h) return true;
        clear(); if (w<=0||h<=0||w>7680||h>4320) return false;
        dc=CreateCompatibleDC(nullptr); BITMAPINFO info{}; info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if (!dc||!bitmap||!bits) {clear();return false;} old=SelectObject(dc,bitmap);width=w;height=h;return true;
    }
};
struct DisplayStatistics { unsigned shown=0,hidden=0,paintFailures=0; DWORD paintError=0; };
static DisplayStatistics displayStatistics;
static void visibility(HWND hwnd,bool visible) {
    if ((IsWindowVisible(hwnd)!=FALSE)==visible) return;
    if(visible)++displayStatistics.shown;else ++displayStatistics.hidden;
    ShowWindow(hwnd,visible?SW_SHOWNOACTIVATE:SW_HIDE);
    if (visible) SetWindowPos(hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
}
static bool paint(HWND hwnd,Canvas& canvas,POINT position,const std::vector<ghost_geometry::Face>& faces,const std::wstring& status) {
    Gdiplus::Bitmap surface(canvas.width,canvas.height,canvas.width*4,PixelFormat32bppPARGB,static_cast<BYTE*>(canvas.bits));
    {
        Gdiplus::Graphics g(&surface); g.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);g.Clear(Gdiplus::Color(0,0,0,0));
        g.SetCompositingMode(Gdiplus::CompositingModeSourceOver);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        for (const auto& face:faces) {
            std::vector<Gdiplus::PointF> points;for (const auto& p:face.points)points.emplace_back(static_cast<float>(p.x),static_cast<float>(p.y));
            const auto s=ghost_geometry::style(face);
            Gdiplus::SolidBrush brush(Gdiplus::Color(static_cast<BYTE>(s.fillAlpha),static_cast<BYTE>(s.red),static_cast<BYTE>(s.green),static_cast<BYTE>(s.blue)));Gdiplus::Pen pen(Gdiplus::Color(static_cast<BYTE>(s.lineAlpha),static_cast<BYTE>(s.red),static_cast<BYTE>(s.green),static_cast<BYTE>(s.blue)),s.width);
            g.FillPolygon(&brush,points.data(),static_cast<INT>(points.size()));g.DrawPolygon(&pen,points.data(),static_cast<INT>(points.size()));
        }
        for(const auto& face:faces)if(face.foundationTop){std::vector<Gdiplus::PointF> points;for(auto p:face.points)points.emplace_back(static_cast<float>(p.x),static_cast<float>(p.y));const auto s=ghost_geometry::style(face);Gdiplus::Pen rim(Gdiplus::Color(255,static_cast<BYTE>(s.red),static_cast<BYTE>(s.green),static_cast<BYTE>(s.blue)),s.width);g.DrawPolygon(&rim,points.data(),static_cast<INT>(points.size()));}
        Gdiplus::SolidBrush background(Gdiplus::Color(190,17,23,32));g.FillRectangle(&background,14,14,730,108);
        Gdiplus::FontFamily family(L"Segoe UI");Gdiplus::Font font(&family,14,Gdiplus::FontStyleRegular,Gdiplus::UnitPixel);
        Gdiplus::SolidBrush ink(Gdiplus::Color(255,230,238,246));Gdiplus::RectF bounds(24,22,710,96);
        g.DrawString(status.c_str(),-1,&font,bounds,nullptr,&ink);g.Flush(Gdiplus::FlushIntentionSync);
    }
    SIZE size{canvas.width,canvas.height};POINT source{};BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    const bool result=UpdateLayeredWindow(hwnd,nullptr,&position,&size,canvas.dc,&source,0,&blend,ULW_ALPHA)!=FALSE;
    if(!result){++displayStatistics.paintFailures;displayStatistics.paintError=GetLastError();}
    return result;
}
static int run() {
    diagnostic::puts("\n=== Rust blueprint builder p60 (C2-U1; stable placed-piece markers) ===");
    U base=0,unity=0;
    if (!capture_test::profiles(base,unity)||!camera_profile::guard(unity)||!camera_profile::c1guard(base)||!camera_inputs::guard(unity)||!camera_candidate::activeGuard(unity)||!nonjittered_profile::guard(unity)||!camera_candidate::viewportGuard(unity)) return 2;
    HMODULE instance=nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&procedure),&instance)) return 2;
    wchar_t modulePath[32768]{}; if (!GetModuleFileNameW(instance,modulePath,32768)) return 2;
    std::wstring directory=modulePath;directory.resize(directory.find_last_of(L"\\/")+1);
    preview::Blueprint blueprint;
    std::shared_ptr<const base_project::Project> activeProject;std::filesystem::path projectPath;stage_placement::Selection stageSelection;auto& selectedStage=stageSelection.index;
    extraction_preview::Selection capture;std::string captureMessage="Start a preview to highlight the pieces before saving.",projectMessage;
    user_settings::load(directory);
    diagnostic::printf("[CONFIG] %s; %ls; automatic save and Save config in the menu\n",user_settings::loaded.load()?"Loaded":user_settings::loadFailed.load()?"Unreadable; previous settings/defaults active":"Imported previous settings/defaults",user_settings::settingsPath.c_str());
    diagnostic::printf("[RETRY SETTINGS] confirmation_ms=%d cooldown_ms=%d; change in Build > Retry timing\n",retry_settings::confirmationMs.load(),retry_settings::cooldownMs.load());
    const auto libraryDirectory=(std::filesystem::path(directory)/L"../../../blueprints").lexically_normal();
    auto library=blueprint_library::scan(libraryDirectory);std::string activeName;
    diagnostic::printf("[BLUEPRINT LIBRARY] files=%zu folder=%ls; no blueprint loaded at startup\n",library->entries.size(),libraryDirectory.c_str());
    diagnostic::printf("[PREVIEW CONTROLS] %s opens the menu. See Keybinds for the active shortcuts; keep Num Lock on for numpad bindings.\n",construction_keys::label(construction_keys::bindings[construction_keys::Menu].load()).c_str());
    diagnostic::puts("[GUIDE GEOMETRY] 20 client prefab guide/placeholder meshes in root coordinates; original JSON poses preserved. No game-depth occlusion or skins.");
    diagnostic::puts("[PREVIEW SCOPE] Translucent construction guides. Matching starts when locked; lower grades retain amber ghosts; incorrect blocks are red. Windowed/borderless display required.");
    WindowSearch initial;EnumWindows(findWindow,reinterpret_cast<LPARAM>(&initial));
    if(!initial.hwnd||!dx11_bridge::start(initial.hwnd,base,unity)) {diagnostic::puts("[DX11 BLOCKED] Renderer setup failed");return 1;}
    diagnostic::puts("[DX11 READY] Drizzy DX11 Present rendering; End stops drawing and restores hooks. End drains callbacks and unloads the DLL.");
    if(!silent_foundation::guard(base)){dx11_bridge::stop();return 2;}
    if(!placement_trace::start(base,directory)){dx11_bridge::stop();return 2;}
    action_origin::imageBase=base;action_origin::unityBase=unity;
    placement_trace::Session traceSession;
    placement_trace::submissionFilter=&silent_foundation::filter;
    placement_trace::automationActive=[](){return silent_foundation::submitting;};
    silent_foundation::start(base,initial.hwnd,directory);
    placement_trace::recordConsumer=&silent_foundation::ordinaryRecord;
    silent_foundation::Session silentSession;
    silent_foundation::additionalInput.store(&construction_menu::handle);
    if(silent_foundation::enabled.load()&&!silent_upgrade::start(base,initial.hwnd,directory))diagnostic::puts("[UPGRADE BLOCKED] Upgrade mode unavailable; placement remains enabled");
    silent_upgrade::Session upgradeSession;
    World world;std::atomic<bool> stop{false};std::thread reader(poll,base,std::ref(world),std::cref(stop));
    Canvas buffers[2];unsigned bufferIndex=0;preview::Placement anchor;bool locked=false,follow=true,visible=user_settings::guides.load(),initialized=false;double yaw=0,heightOffset=0;
    bool down[256]{};construction_keys::Frame keyFrame;keyFrame.poll(false);unsigned keyRevision=construction_keys::revision.load();
    construction_menu::open(true);
    diagnostic::puts("[SILENT TEST] Lock the anchor in first-person view. Build menu: Place to upgrade 1-1000 ms; Between pieces 0-1000 ms. Use the configured mode and construction bindings; menu pauses actions. Keep holding E after a range/obstruction refusal: unconfirmed pieces are rechecked after a cooldown and a fresh client scan. Other reachable pieces may proceed. Identity/code failures still pause actions.");
    int aimTarget=-1;bool aimHeld=false,aimBlocked=false,resetWorkflow=false;preview::Placement aimAnchor{};
    using Mode=construction_controls::Mode;Mode mode=static_cast<Mode>(user_settings::mode.load()),armedMode=mode;
    construction_workflow::Coordinator workflow;construction_workflow::Decision decision;
    unsigned controlsEpoch=construction_controls::epoch.load();
    std::string lastError;ULONGLONG lastLog=0,lastActionStatus=0;unsigned lastComplete=0xFFFFFFFFu,lastUpgrades=0xFFFFFFFFu,lastIncorrect=0xFFFFFFFFu,lastAmbiguous=0xFFFFFFFFu;
    std::vector<preview::Match> cachedMatches;preview::Placement matchedAnchor;ULONGLONG matchedTick=0;bool matchedLocked=false,matchedReady=false;
    frame_continuity::Camera recentCamera;unsigned freshFrames=0,heldFrames=0,missingFrames=0;
    unsigned projectionSources[3]{};
    ULONGLONG latencyTotal=0,latencyMax=0;unsigned latencyCount=0;
    ULONGLONG statisticsTick=GetTickCount64();
    diagnostic::puts("[PREVIEW READY] Use Follow view to bring the base ahead of you, then Lock anchor for construction. Both are in Placement and Keybinds.");
    try {
        for (;;) {
            Canvas& canvas=buffers[bufferIndex];bufferIndex^=1;
            MSG message{};while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}
            WindowSearch search;EnumWindows(findWindow,reinterpret_cast<LPARAM>(&search));
            const bool focused=search.hwnd&&GetForegroundWindow()==search.hwnd;
            bool pressed[256]{};keyFrame.poll(focused);
            const int destinations[]{VK_F10,VK_F4,VK_INSERT,VK_F2,'R',0,VK_HOME,VK_F8,VK_F9,VK_F6,VK_END,'E',VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,VK_PRIOR,VK_NEXT,0};
            for(int i=0;i<construction_keys::Count;++i)if(destinations[i]){pressed[destinations[i]]=keyFrame.pressed[i];down[destinations[i]]=keyFrame.down[i];}
            if(construction_keys::revision.load()!=keyRevision){keyRevision=construction_keys::revision.load();construction_controls::epoch.fetch_add(1);for(auto& p:pressed)p=false;keyFrame.pressed.fill(false);}
            user_settings::flush();
            if(pressed[VK_F10]){construction_menu::open(!construction_controls::menuOpen.load());diagnostic::printf("[MENU] %s; actions paused while open\n",construction_controls::menuOpen.load()?"OPEN":"CLOSED");}
            if(construction_controls::menuOpen.load()) {
                for(int key=0;key<256;++key)if(key!=VK_F10&&(key!=VK_END||construction_menu::wantsText.load()||construction_keys::capturing.load()>=0))pressed[key]=false;
                if(construction_keys::capturing.load()>=0)pressed[VK_F10]=false;
            }
            const unsigned menuCommands=construction_controls::commands.exchange(0);
            if(menuCommands&construction_controls::Import)pressed[VK_F8]=true;
            if(menuCommands&construction_controls::Follow)pressed[VK_F4]=true;
            if(menuCommands&construction_controls::Snap)pressed[VK_F2]=true;
            if(menuCommands&construction_controls::Lock)pressed[VK_INSERT]=true;
            if(menuCommands&construction_controls::Visibility)pressed[VK_F9]=true;
            if(menuCommands&construction_controls::Diagnostics)pressed[VK_F6]=true;
            if(menuCommands&construction_controls::Unload)pressed[VK_END]=true;
            const int menuRotate=menuCommands&construction_controls::Reverse?-1:menuCommands&construction_controls::Rotate?1:!construction_controls::menuOpen.load()&&keyFrame.pressed[construction_keys::RotateBack]?-1:0;
            int modeRequest=construction_controls::modeRequest.exchange(-1);
            if(pressed[VK_HOME])modeRequest=(static_cast<int>(mode)+1)%3;
            if(modeRequest>=0&&modeRequest<=2&&modeRequest!=static_cast<int>(mode)) {
                mode=static_cast<Mode>(modeRequest);user_settings::mode.store(modeRequest);resetWorkflow=true;silent_foundation::cancel();silent_upgrade::cancel();if(down['E'])aimBlocked=true;
                diagnostic::printf("[ACTION MODE] %s; release E after changing mode\n",construction_controls::name(mode));
            }
            const unsigned epoch=construction_controls::epoch.load();
            if(epoch!=controlsEpoch){controlsEpoch=epoch;silent_foundation::cancel();silent_upgrade::cancel();if(down['E'])aimBlocked=true;}
            placement_trace::drainRecords();
            silent_foundation::refreshSession();
            if(pressed[VK_F6]){diagnostic::printf("[SILENT STATUS] enabled=%s geometry_verified=%s pending=%d queued=%s\n",silent_foundation::enabled.load()?"YES":"NO",silent_foundation::calibration.ready?"YES":"NO",silent_foundation::waiting,silent_foundation::queued.load()?"YES":"NO");silent_upgrade::status();}
            if(pressed[VK_END])break;
            if (!focused||IsIconic(search.hwnd)){silent_foundation::cancel();silent_upgrade::cancel();aimBlocked=true;dx11_bridge::hide();recentCamera.clear();Sleep(50);continue;}
            if(pressed[VK_F9]){visible=!visible;user_settings::guides.store(visible);}
            auto libraryEvents=blueprint_library::take();std::vector<blueprint_library::Event> captureEvents;
            for(auto& event:libraryEvents){
                if(event.kind>=blueprint_library::EventKind::ExtractPreview&&event.kind!=blueprint_library::EventKind::SelectStage){captureEvents.push_back(std::move(event));continue;}
                if(event.kind==blueprint_library::EventKind::Refresh){library=blueprint_library::scan(libraryDirectory);continue;}
                const bool busy=silent_foundation::waiting>=0||silent_upgrade::waiting>=0||silent_foundation::queued.load()||silent_upgrade::queued.load();
                if(busy){diagnostic::puts("[BLUEPRINT WAIT] Finish the active request before changing the blueprint");continue;}
                silent_foundation::cancel();silent_upgrade::cancel();aimBlocked=true;resetWorkflow=true;
                if(event.kind==blueprint_library::EventKind::Clear){capture={};activeProject.reset();projectPath.clear();stageSelection.clear();blueprint={};activeName.clear();initialized=false;locked=false;cachedMatches.clear();continue;}
                if(event.kind==blueprint_library::EventKind::Transform){if(!blueprint.pieces.empty()&&blueprint::finite(event.position)&&std::abs(event.position.x)<=100000&&std::abs(event.position.y)<=100000&&std::abs(event.position.z)<=100000&&std::isfinite(event.yaw)){anchor.position=event.position;yaw=std::remainder(event.yaw,360.0);anchor.rotation=preview::yaw(yaw);initialized=true;follow=false;locked=true;cachedMatches.clear();diagnostic::printf("[BLUEPRINT TRANSFORM] position=(%.3f,%.3f,%.3f) yaw=%.2f locked=YES\n",anchor.position.x,anchor.position.y,anchor.position.z,yaw);}continue;}
                if(event.kind==blueprint_library::EventKind::SelectStage){
                    if(stageSelection.overview){projectMessage="Full-base site preview: lock or snap the location to begin Starter before choosing construction stages.";continue;}
                    if(activeProject&&event.stageIndex<activeProject->stages.size()){
                        capture={};selectedStage=event.stageIndex;blueprint=activeProject->stages[selectedStage].blueprint;activeName=activeProject->name+" / "+activeProject->stages[selectedStage].name;cachedMatches.clear();
                        projectMessage="Selected "+activeProject->stages[selectedStage].name+"; common anchor retained. Release the action key before continuing.";
                        diagnostic::printf("[BASE STAGE] index=%zu name=%s pieces=%zu anchor_unchanged=YES\n",selectedStage,activeProject->stages[selectedStage].name.c_str(),blueprint.pieces.size());
                    }continue;
                }
                try{auto loaded=base_project::read(event.path);capture={};selectedStage=0;projectPath=loaded.staged?event.path:std::filesystem::path{};activeProject=loaded.staged?std::make_shared<base_project::Project>(std::move(loaded.project)):nullptr;stageSelection.clear();if(activeProject)stageSelection.load(*activeProject);blueprint=activeProject?activeProject->stages[selectedStage].blueprint:std::move(loaded.project.stages[0].blueprint);activeName=activeProject?activeProject->name+" / "+activeProject->stages[selectedStage].name:blueprint_library::utf8(event.path.filename().wstring());initialized=false;follow=true;locked=false;visible=user_settings::guides.load();cachedMatches.clear();projectMessage=stageSelection.overview?"Showing the final stage to check the entire site. Lock or snap the location to begin Starter.":"Stages share one anchor. Align the base, then lock it.";diagnostic::printf("[BLUEPRINT IMPORT] pieces=%zu stages=%zu file=%ls\n",blueprint.pieces.size(),activeProject?activeProject->stages.size():1,event.path.c_str());}catch(const std::exception& e){diagnostic::printf("[IMPORT REJECTED] %s\n",e.what());}
            }
            if(!construction_controls::menuOpen.load()&&keyFrame.pressed[construction_keys::Export])construction_controls::command(construction_controls::Export);
            if(pressed[VK_F8]) {
                if(silent_foundation::waiting>=0||silent_upgrade::waiting>=0||silent_foundation::queued.load()||silent_upgrade::queued.load()){diagnostic::puts("[BLUEPRINT WAIT] Active request; import postponed until it finishes");pressed[VK_F8]=false;}
            }
            if(pressed[VK_F8]) {
                silent_foundation::cancel();silent_upgrade::cancel();aimBlocked=true;resetWorkflow=true;
                wchar_t path[32768]{};OPENFILENAMEW dialog{};dialog.lStructSize=sizeof(dialog);dialog.hwndOwner=search.hwnd;dialog.lpstrFile=path;dialog.nMaxFile=32768;
                dialog.lpstrFilter=L"Blueprint JSON\0*.json\0\0";dialog.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
                if(GetOpenFileNameW(&dialog))blueprint_library::post({blueprint_library::EventKind::Select,std::filesystem::path(path),{},0});
            }
            const auto cameraStart=GetTickCount64();
            camera_candidate::Frame camera;std::string error;bool cameraReady=false;
            {Quiet quiet;for(unsigned attempt=0;attempt<8&&!cameraReady;++attempt){
                cameraReady=camera_candidate::frame(base,unity,camera,error);
                if(!cameraReady&&frame_continuity::transient(error)&&attempt<7)Sleep(1);
                else if(!cameraReady&&!frame_continuity::transient(error))break;
            }}
            camera_candidate::Frame actionCamera;const bool actionPoseReady=action_origin::sample(actionCamera);
            const bool liveCamera=actionPoseReady;
            if(cameraReady){recentCamera.accept(camera,GetTickCount64());++freshFrames;if(camera.projectionSource<3)++projectionSources[camera.projectionSource];}
            else if(recentCamera.fallback(error,GetTickCount64(),camera)){cameraReady=true;++heldFrames;}
            else ++missingFrames;
            if(actionPoseReady){camera.position=actionCamera.position;camera.forward=actionCamera.forward;cameraReady=true;}
            if(GetTickCount64()-statisticsTick>=5000){
                diagnostic::printf("[PREVIEW FRAMES] fresh=%u held=%u unavailable=%u projection_nonjittered=%u cached=%u calculated=%u (held camera limit=150ms)\n",freshFrames,heldFrames,missingFrames,projectionSources[2],projectionSources[1],projectionSources[0]);
                diagnostic::printf("[PREVIEW TIMING] control_update_avg_ms=%.1f max_ms=%llu frames=%u\n",latencyCount?static_cast<double>(latencyTotal)/latencyCount:0.0,latencyMax,latencyCount);
                latencyTotal=latencyMax=0;latencyCount=0;
                const auto& r=recentCamera.value.viewport;
                diagnostic::printf("[PREVIEW DISPLAY] viewport=(%.6f,%.6f,%.6f,%.6f) shown=%u hidden=%u present_failures=%u last_error=%lu\n",r[0],r[1],r[2],r[3],displayStatistics.shown,displayStatistics.hidden,displayStatistics.paintFailures,displayStatistics.paintError);
                freshFrames=heldFrames=missingFrames=0;for(auto& n:projectionSources)n=0;displayStatistics={};statisticsTick=GetTickCount64();
            }
            if (!cameraReady) {
                silent_foundation::cancel();silent_upgrade::cancel();
                for(auto& event:captureEvents)blueprint_library::post(std::move(event));
                if(error!=lastError&&GetTickCount64()-lastLog>1000){diagnostic::printf("[PREVIEW WAIT] %s\n",error.c_str());lastError=error;lastLog=GetTickCount64();}
                dx11_bridge::hide();
                Sleep(16);continue;
            }
            std::shared_ptr<const std::vector<model_scene::Instance>> observedOccluders;std::vector<blueprint::Piece> observed;std::vector<U> observedObjects;ULONGLONG worldTick=0;U local=0;bool worldReady=false;std::string worldError;
            {std::lock_guard<std::mutex> lock(world.mutex);observed=world.pieces;observedObjects=world.objects;observedOccluders=world.occluders;local=world.local;worldTick=world.tick;worldReady=frame_continuity::worldFresh(world.ready,world.tick,GetTickCount64());worldError=world.error;}
            if(worldReady){silent_foundation::retries.observe(worldTick);silent_upgrade::retries.observe(worldTick);}
            silent_upgrade::drain(observed,observedObjects,worldTick);
            if(menuCommands&construction_controls::Export){
                blueprint_library::Event event{blueprint_library::EventKind::ExtractPreview,{},{},0};const auto preferences=user_settings::ui();event.connected=preferences.connected;event.nearby=preferences.connected&&preferences.nearby;event.sectionGap=preferences.sectionGap;event.radius=preferences.radius;event.projectOrigin=activeProject&&locked;captureEvents.push_back(event);construction_menu::requestedPage.store(4);construction_menu::open(true);
            }
            for(const auto& event:captureEvents) {
                const bool busy=silent_foundation::waiting>=0||silent_upgrade::waiting>=0||silent_foundation::queued.load()||silent_upgrade::queued.load();
                if(busy){captureMessage="Finish the current action before extracting a base.";continue;}
                silent_foundation::cancel();silent_upgrade::cancel();aimBlocked=true;resetWorkflow=true;
                if(event.kind==blueprint_library::EventKind::ExtractCancel){capture={};captureMessage="Extraction ended. Release the action key before resuming construction.";continue;}
                try {
                    const auto verifyCapture=[&](){
                        if(!capture.active||!capture.pieces)throw std::runtime_error("Preview a selection before saving");
                        std::vector<blueprint::Piece> latest,deployables;std::vector<U> ids,deployableIds;ULONGLONG tick=0;bool ready=false;
                        {std::lock_guard<std::mutex> lock(world.mutex);latest=world.pieces;ids=world.objects;deployables=world.deployables;deployableIds=world.deployableObjects;tick=world.tick;ready=world.ready&&world.error.empty()&&world.deployablesReady;}
                        if(!ready||GetTickCount64()-tick>1500)throw std::runtime_error("Wait for a fresh stable client scan before saving");
                        extraction_preview::verify(capture,latest,ids,silent_foundation::catalog,deployables,deployableIds);
                    };
                    if(event.kind==blueprint_library::EventKind::ExtractPreview){
                        if(!worldReady||!liveCamera)throw std::runtime_error("Fresh client observations and player position required");
                        const bool projectOrigin=event.projectOrigin&&activeProject!=nullptr;
                        if(projectOrigin&&!locked)throw std::runtime_error("Lock this project at its original foundation before previewing an expansion");
                        std::vector<blueprint::Piece> latest,deployables;std::vector<U> ids,deployableIds;
                        {std::lock_guard<std::mutex> lock(world.mutex);if(!world.deployablesReady||!world.error.empty()||GetTickCount64()-world.tick>1500)throw std::runtime_error("Fresh stable deployable observations required: "+world.deployableError);latest=world.pieces;ids=world.objects;deployables=world.deployables;deployableIds=world.deployableObjects;}
                        capture=extraction_preview::select(latest,ids,camera.position,silent_foundation::catalog,event.connected,event.radius,projectOrigin?&anchor:nullptr,projectOrigin?base_project::origin(activeProject->stages.front().blueprint).numericPrefab:0,deployables,deployableIds,event.nearby,event.sectionGap);
                        visible=true;captureMessage="Review material surfaces, blue deployable bands, and the green origin. Deployables save their position and rotation only.";
                        if(capture.nearby)captureMessage=std::to_string(capture.sections)+" sections included. Review all highlights before saving; nearby structures may be included.";
                        diagnostic::printf("[EXTRACTION PREVIEW] pieces=%zu mode=%s sections=%u gap_m=%.2f origin_span=(%.1f,%.1f,%.1f) seed_search_m=15; client-visible scope only\n",capture.pieces->size(),capture.nearby?"floorstack-nearby":capture.connected?"connected":"radius",capture.sections,capture.sectionGap,capture.extent.x,capture.extent.y,capture.extent.z);continue;
                    }
                    verifyCapture();const auto encoded=blueprint::encode(*capture.pieces,"C2-U1-client-string-pool",*capture.deployables);const auto stage=preview::load(encoded);
                    const bool plain=event.kind==blueprint_library::EventKind::SavePlain,append=event.kind==blueprint_library::EventKind::AppendStage;
                    base_project::Project next;std::filesystem::path savePath;
                    if(append){
                        if(!activeProject||projectPath.empty()||!capture.projectOrigin||!locked||preview::distance(anchor.position,capture.origin.position)>.001||preview::orientationError((*capture.pieces)[0],blueprint::Piece{capture.origin.prefab,capture.origin.numericPrefab,capture.origin.grade,anchor.position,anchor.rotation})>1)throw std::runtime_error("Preview this expansion using the locked original project origin before appending");
                        next=base_project::append(*activeProject,event.stageName,stage);savePath=projectPath;
                    }else if(!plain){next={event.name,{{event.stageName,stage}}};base_project::validate(next);}
                    if(!append){
                        const auto proposed=libraryDirectory/(L"base-"+std::to_wstring(GetTickCount64())+(plain?L".blueprint.json":L".base.json"));wchar_t path[32768]{};wcscpy_s(path,proposed.c_str());OPENFILENAMEW dialog{};dialog.lStructSize=sizeof(dialog);dialog.hwndOwner=search.hwnd;dialog.lpstrFile=path;dialog.nMaxFile=32768;dialog.lpstrFilter=L"Base / Blueprint JSON\0*.json\0\0";dialog.lpstrDefExt=L"json";dialog.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_OVERWRITEPROMPT;
                        if(!GetSaveFileNameW(&dialog))continue;savePath=path;
                    }
                    verifyCapture();base_project::save(savePath,plain?encoded:base_project::encode(next));library=blueprint_library::scan(libraryDirectory);
                    if(!plain){activeProject=std::make_shared<base_project::Project>(std::move(next));projectPath=savePath;stageSelection.overview=false;selectedStage=activeProject->stages.size()-1;blueprint=activeProject->stages[selectedStage].blueprint;activeName=activeProject->name+" / "+activeProject->stages[selectedStage].name;anchor={capture.origin.position,capture.origin.rotation};yaw=2*std::atan2(anchor.rotation.y,anchor.rotation.w)*180/3.14159265358979323846;initialized=true;locked=true;follow=false;cachedMatches.clear();projectMessage="Saved cumulative stages. The common blueprint origin is unchanged.";}
                    captureMessage="Saved "+std::to_string(capture.pieces->size())+" building pieces and "+std::to_string(capture.deployables->size())+" deployable placements. Deployables are capture-only.";
                    diagnostic::printf("[EXTRACTION SAVED] pieces=%zu format=%s stages=%zu file=%ls\n",capture.pieces->size(),plain?"blueprint":"base-project",plain?1:activeProject->stages.size(),savePath.c_str());
                }catch(const std::exception& e){if(event.kind==blueprint_library::EventKind::ExtractPreview)capture={};captureMessage=e.what();diagnostic::printf("[EXTRACTION REJECTED] %s\n",e.what());}
            }
            const bool shift=(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0;const double step=shift?1.0:0.1;
            if(pressed[VK_F4]){follow=true;locked=false;resetWorkflow=true;}
            if(menuRotate || pressed['R']) {
                resetWorkflow=true;const double turn=locked?90.0:15.0;
                yaw=std::remainder(yaw+(menuRotate?menuRotate*turn:turn),360.0);
                anchor.rotation=preview::yaw(yaw);
                diagnostic::printf("[PLACEMENT] rotated yaw=%.1f pivot=(%.6f,%.6f,%.6f) locked=%s\n",yaw,anchor.position.x,anchor.position.y,anchor.position.z,locked?"YES":"NO");
            }
            if(!locked){if(pressed[VK_PRIOR])heightOffset+=step;if(pressed[VK_NEXT])heightOffset-=step;}
            if(follow||!initialized) {
                const auto localCenter=blueprint::rotate(preview::yaw(yaw),blueprint.footprintCenter);
                const double horizontal=std::sqrt(camera.forward.x*camera.forward.x+camera.forward.z*camera.forward.z);
                if(horizontal>0.05)anchor.position={camera.position.x+8*camera.forward.x/horizontal-localCenter.x,camera.position.y-1.6+heightOffset-localCenter.y,camera.position.z+8*camera.forward.z/horizontal-localCenter.z};
                anchor.rotation=preview::yaw(yaw);initialized=true;
            }
            if(!locked&&(pressed[VK_LEFT]||pressed[VK_RIGHT]||pressed[VK_UP]||pressed[VK_DOWN])) {
                follow=false;anchor.position.x+=(pressed[VK_RIGHT]?step:0)-(pressed[VK_LEFT]?step:0);anchor.position.z+=(pressed[VK_UP]?step:0)-(pressed[VK_DOWN]?step:0);
            }
            if(!locked&&!follow){anchor.rotation=preview::yaw(yaw);if(pressed[VK_PRIOR])anchor.position.y+=step;if(pressed[VK_NEXT])anchor.position.y-=step;}
            if(pressed[VK_F2]&&worldReady) {
                resetWorkflow=true;
                const blueprint::Piece* nearest=nullptr;double distance=20;
                const auto origin=std::find_if(blueprint.pieces.begin(),blueprint.pieces.end(),[&](const auto& p){return p.id==blueprint.origin;});
                for(const auto& p:observed)if(origin!=blueprint.pieces.end()&&p.prefab==origin->piece.prefab&&building_piece::foundation(preview::role(p.prefab))){const double d=preview::distance(p.position,camera.position);if(d<distance){distance=d;nearest=&p;}}
                if(nearest){anchor={nearest->position,nearest->rotation};yaw=2*std::atan2(anchor.rotation.y,anchor.rotation.w)*180/3.14159265358979323846;follow=false;locked=true;diagnostic::puts("[PLACEMENT] snapped and locked to matching foundation; use the rotation controls for 90-degree steps");}
            }
            if(pressed[VK_INSERT]){resetWorkflow=true;locked=!locked;follow=false;diagnostic::printf("[PLACEMENT] %s origin=(%.6f,%.6f,%.6f) control=Lock/unlock free placement\n",locked?"locked":"unlocked",anchor.position.x,anchor.position.y,anchor.position.z);}
            if(activeProject&&!capture.active&&stageSelection.confirm(locked)) {
                blueprint=activeProject->stages[selectedStage].blueprint;activeName=activeProject->name+" / "+activeProject->stages[selectedStage].name;
                cachedMatches.clear();resetWorkflow=true;aimBlocked=true;
                projectMessage="Site locked. Starter selected; common position and rotation retained. Release the action key before building.";
                diagnostic::printf("[BASE SITE CONFIRMED] stage=0 name=%s pieces=%zu anchor_unchanged=YES\n",activeProject->stages[0].name.c_str(),blueprint.pieces.size());
            }
            const auto plans=preview::world(blueprint,anchor);std::vector<preview::Match> matches(plans.size());
            if(cachedMatches.size()!=plans.size()||matchedTick!=worldTick||matchedLocked!=locked||matchedReady!=worldReady||
                preview::distance(matchedAnchor.position,anchor.position)>1e-8||preview::angle(matchedAnchor.rotation,anchor.rotation)>1e-7) {
                cachedMatches=locked&&worldReady?preview::match(plans,observed):std::vector<preview::Match>(plans.size());
                matchedTick=worldTick;matchedLocked=locked;matchedReady=worldReady;matchedAnchor=anchor;
            }
            matches=cachedMatches;
            const bool aimKey=down['E'];
            if(!aimKey){aimHeld=false;aimTarget=-1;aimBlocked=false;}
            const bool eligible=!capture.active&&!blueprint.pieces.empty()&&locked&&worldReady&&visible&&liveCamera&&!construction_controls::paused();
            if(aimKey&&!aimHeld){aimHeld=true;aimBlocked=!locked||!visible||construction_controls::paused();aimAnchor=anchor;armedMode=mode;}
            if(aimKey&&(!locked||!visible||construction_controls::paused()||mode!=armedMode||preview::distance(aimAnchor.position,anchor.position)>1e-8||preview::angle(aimAnchor.rotation,anchor.rotation)>1e-7))aimBlocked=true;
            const bool allowed=aimHeld&&!aimBlocked&&eligible&&!resetWorkflow;
            // Pump both result/confirmation paths before choosing another action.
            // A non-selected path keeps its failure latch until physical E release.
            silent_foundation::update(aimKey,allowed,-1,plans,matches,observed,camera.position,local,observedObjects);
            silent_upgrade::update(aimKey,allowed,-1,plans,matches,observed,camera.position,local,observedObjects);
            const bool busy=silent_foundation::waiting>=0||silent_upgrade::waiting>=0||silent_foundation::queued.load()||silent_upgrade::queued.load();
            if(aimKey&&GetTickCount64()-lastActionStatus>=3000){diagnostic::printf("[ACTION STATUS] mode=%s sprint_key=%s fresh_origin=%s world=%s allowed=%s busy=%s upgrade_phase=%s\n",construction_controls::name(mode),shift?"DOWN":"UP",actionPoseReady?"YES":"NO",worldReady?"YES":"NO",allowed?"YES":"NO",busy?"YES":"NO",silent_upgrade::phase());lastActionStatus=GetTickCount64();}
            if(resetWorkflow&&!busy){workflow.reset();silent_foundation::retries.clear();silent_upgrade::retries.clear();workflow.seenBuild=silent_foundation::completion.serial;workflow.seenUpgrade=silent_upgrade::completion.serial;resetWorkflow=false;}
            const unsigned previousBuild=workflow.seenBuild,previousUpgrade=workflow.seenUpgrade;
            workflow.completions(mode,silent_foundation::completion,silent_upgrade::completion,construction_controls::handoffMs.load(),construction_controls::piecePauseMs.load());
            if(mode==Mode::Combined&&workflow.seenBuild!=previousBuild)diagnostic::printf("[COMBINED STEP] placed=%d confirmed; handoff_pause_ms=%d before saved-grade upgrade\n",silent_foundation::completion.index,construction_controls::handoffMs.load());
            if(mode==Mode::Combined&&workflow.seenUpgrade!=previousUpgrade)diagnostic::printf("[COMBINED STEP] upgraded=%d confirmed; next_piece_pause_ms=%d\n",silent_upgrade::completion.index,construction_controls::piecePauseMs.load());
            const int buildTarget=eligible?socket_catalog::select(plans,matches,camera.position,observed,observedObjects,silent_foundation::catalog,&silent_foundation::retries):-1;
            const int upgradeTarget=eligible?silent_upgrade::select(plans,matches,camera.position,observed,observedObjects):-1;
            int preferredUpgrade=-1;
            if(eligible&&workflow.preferred>=0&&static_cast<std::size_t>(workflow.preferred)<plans.size()&&
               silent_upgrade::select({plans[workflow.preferred]},{matches[workflow.preferred]},camera.position,observed,observedObjects,workflow.preferred)==0)preferredUpgrade=workflow.preferred;
            const bool failed=mode==Mode::Build?silent_foundation::failedUntilRelease:mode==Mode::Upgrade?silent_upgrade::failedUntilRelease:silent_foundation::failedUntilRelease||silent_upgrade::failedUntilRelease;
            decision=workflow.choose(mode,buildTarget,upgradeTarget,preferredUpgrade,matches,silent_upgrade::enabled.load()&&silent_upgrade::bindingReady,busy,failed,eligible&&!resetWorkflow,GetTickCount64());
            const int selected=busy?(silent_foundation::waiting>=0?silent_foundation::waiting:silent_upgrade::waiting):decision.target;
            if(selected!=aimTarget){aimTarget=selected;if(aimKey)diagnostic::printf("[ACTION TARGET] mode=%s index=%d action=%s no steering\n",construction_controls::name(mode),selected,decision.action==construction_workflow::Action::Build?"PLACE":decision.action==construction_workflow::Action::Upgrade?"UPGRADE":"WAIT");}
            if(aimKey&&allowed&&!busy) {
                if(decision.action==construction_workflow::Action::Build)silent_foundation::update(true,true,decision.target,plans,matches,observed,camera.position,local,observedObjects);
                else if(decision.action==construction_workflow::Action::Upgrade)silent_upgrade::update(true,true,decision.target,plans,matches,observed,camera.position,local,observedObjects);
            }
            unsigned complete=0,upgrades=0,ambiguous=0,incorrect=0;
            for(const auto& m:matches){complete+=m.state==preview::State::Complete;upgrades+=m.state==preview::State::NeedsUpgrade;ambiguous+=m.state==preview::State::Ambiguous;incorrect+=m.state==preview::State::Incorrect;}
            if(complete!=lastComplete||upgrades!=lastUpgrades||incorrect!=lastIncorrect||ambiguous!=lastAmbiguous){diagnostic::printf("[PREVIEW PROGRESS] complete=%u/%zu upgrade=%u ambiguous=%u incorrect=%u world=%s\n",complete,plans.size(),upgrades,ambiguous,incorrect,worldReady?"stable":"pending");lastComplete=complete;lastUpgrades=upgrades;lastIncorrect=incorrect;lastAmbiguous=ambiguous;}
            RECT client{};GetClientRect(search.hwnd,&client);POINT position{};ClientToScreen(search.hwnd,&position);
            canvas.width=client.right;canvas.height=client.bottom;
            ghost_geometry::Matrix view{},projection{};for(unsigned i=0;i<16;++i){view[i]=camera.matrices.view[i];projection[i]=camera.matrices.projection[i];}
            auto guides=plans;
            for(std::size_t i=0;i<matches.size();++i)if(matches[i].state==preview::State::Incorrect&&matches[i].observed>=0)
                guides[i]=observed[static_cast<std::size_t>(matches[i].observed)];
            // Projection and GPU rendering happen on the Present thread with a fresh camera sample.
            std::wostringstream status;status<<L"Blueprint "<<plans.size()<<L" pieces | "<<(locked?L"LOCKED":follow?L"FOLLOWING":L"POSITIONING")<<L" | Complete "<<complete<<L" | Wrong "<<incorrect<<L" | Upgrade "<<upgrades<<L"\n";
            const auto menuLabel=construction_keys::label(construction_keys::bindings[construction_keys::Menu].load()),assistLabel=construction_keys::label(construction_keys::bindings[construction_keys::Assist].load());
            status<<std::wstring(menuLabel.begin(),menuLabel.end())<<L" menu | Choose a blueprint in Library | Keybinds and Transform in menu\n";
            const char* actionHint=aimBlocked&&aimKey?"Release the construction key after menu, mode or placement changes":decision.hint;
            const bool equipmentWait=silent_foundation::equipmentWait&&mode!=Mode::Upgrade&&silent_upgrade::waiting<0&&decision.action!=construction_workflow::Action::Upgrade;
            const int shownTarget=aimHeld&&!aimBlocked&&!equipmentWait?aimTarget:-1;
            if(equipmentWait&&locked)actionHint="Equip a building plan; keep holding the action key to resume placement";
            if(stageSelection.overview)actionHint="Full-base site preview: lock or snap this location to start building Starter";
            if(blueprint.pieces.empty())actionHint="Choose a blueprint in the Library tab";
            else if(locked&&!busy&&decision.action==construction_workflow::Action::None&&buildTarget<0&&upgradeTarget<0&&mode!=Mode::Upgrade)
                for(std::size_t i=0;i<plans.size();++i)if(matches[i].state==preview::State::Missing&&!placement_preflight::foundationClearOfPlayer(plans[i],camera.position)){actionHint="Step outside the foundation footprint; nearby clear tiles go first";break;}
            status<<construction_controls::name(mode)<<L" | "<<actionHint<<L" | Hold "<<std::wstring(assistLabel.begin(),assistLabel.end())<<L" | GREEN target "<<shownTarget<<L"\n";
            if(capture.active)status<<L"\nEXTRACTION PREVIEW: "<<capture.pieces->size()<<L" highlighted pieces | Client-visible selection only | Construction paused";
            else if(!blueprint.deployables.empty())status<<L"\nBlue: "<<blueprint.deployables.size()<<L" saved deployable guides | Place manually\n";
            status<<L"Original game materials | "<<(worldReady?L"Client observations stable":L"Client scan pending; ghosts retained");
            construction_menu::Snapshot menuState;menuState.mode=mode;menuState.total=static_cast<unsigned>(plans.size());menuState.complete=complete;menuState.upgrades=upgrades;menuState.incorrect=incorrect;
            menuState.locked=locked;menuState.visible=visible;menuState.worldReady=worldReady;menuState.upgradeReady=silent_upgrade::bindingReady&&silent_upgrade::enabled.load();menuState.stage=actionHint;
            menuState.project=activeProject;menuState.selectedStage=selectedStage;menuState.placementOverview=stageSelection.overview;menuState.projectMessage=projectMessage;menuState.extraction=capture.pieces;menuState.extractionExtent=capture.extent;menuState.extractionConnected=capture.connected;menuState.extractionProjectOrigin=capture.projectOrigin;menuState.extractionMessage=captureMessage;menuState.extractionNearby=capture.nearby;menuState.extractionRadius=capture.radius;menuState.extractionGap=capture.sectionGap;
            menuState.hasBlueprint=!blueprint.pieces.empty();menuState.activeName=activeName;menuState.position=anchor.position;menuState.yaw=yaw;menuState.library=library;menuState.busy=busy;
            menuState.extractionDeployables=capture.deployables;
            dx11_bridge::publish(std::move(guides),std::move(matches),status.str(),visible&&(!blueprint.pieces.empty()||capture.active),capture.active?-1:shownTarget,menuState,preview::worldDeployables(blueprint,anchor),worldReady?observedOccluders:nullptr,worldTick);
            const auto elapsed=GetTickCount64()-cameraStart;latencyTotal+=elapsed;latencyMax=(std::max)(latencyMax,elapsed);++latencyCount;
            Sleep(8);
        }
    }catch(const std::exception& e){diagnostic::printf("[PREVIEW STOP] %s\n",e.what());}
    silent_upgrade::disable();silent_foundation::stop();silent_upgrade::stop();placement_trace::stop();dx11_bridge::stop();user_settings::flush(true);stop.store(true);reader.join();
    diagnostic::puts("[PREVIEW CLOSED] Drawing stopped, hooks restored, reader stopped; callbacks drained; DLL can unload");return 0;
}
}
