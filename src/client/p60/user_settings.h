#pragma once
#include "construction_controls.h"
#include "ghost_settings.h"
#include <cmath>
#include <iomanip>
#include <locale>
#include <mutex>
#include <sstream>

// The render/input threads publish preferences in memory. Only the worker
// loads/writes files, so dragging a slider or resizing never blocks rendering.
namespace user_settings {
struct UiValues {
    int width=940,height=800,page=1;
    bool connected=true,projectOrigin=true;
    float radius=30;
    std::string baseName="New base",stageName="Starter";
    bool nearby=false;float sectionGap=.35f;
    bool operator==(const UiValues&)const=default;
};
struct Values {
    UiValues ui;
    int mode=0,delay=200,pause=0,confirmation=3000,cooldown=1000,transparency=55;
    bool assistance=true,guides=true;
    std::array<int,construction_keys::Count> keys=construction_keys::defaults;
    bool operator==(const Values&)const=default;
};
inline std::mutex uiMutex;
inline UiValues uiValues;
inline std::atomic<int> mode{0};
inline std::atomic<bool> guides{true},loaded{false},dirty{false},saveFailed{false},loadFailed{false},saveRequested{false};
inline std::wstring settingsPath; // Worker only; initialized before hooks start.
inline Values observed;
inline ULONGLONG changedAt=0,lastAttempt=0;
inline UiValues ui(){std::lock_guard<std::mutex> lock(uiMutex);return uiValues;}
inline void updateUi(const UiValues& value){std::lock_guard<std::mutex> lock(uiMutex);if(uiValues!=value){uiValues=value;dirty.store(true);}}
inline Values snapshot(){
    Values v;v.ui=ui();const int requested=construction_controls::modeRequest.load();v.mode=requested>=0?requested:mode.load();
    v.assistance=construction_controls::assistance.load();v.guides=guides.load();
    v.delay=construction_controls::handoffMs.load();v.pause=construction_controls::piecePauseMs.load();
    v.confirmation=retry_settings::confirmationMs.load();v.cooldown=retry_settings::cooldownMs.load();v.transparency=ghost_settings::transparency.load();
    std::lock_guard<std::mutex> lock(construction_keys::mutex);for(int i=0;i<construction_keys::Count;++i)v.keys[i]=construction_keys::bindings[i].load();
    return v;
}
inline bool valid(const Values& v){
    if(v.ui.width<320||v.ui.width>16384||v.ui.height<240||v.ui.height>16384||v.ui.page<0||v.ui.page>=6||
       !std::isfinite(v.ui.radius)||v.ui.radius<1||v.ui.radius>200||v.ui.baseName.size()>4096||v.ui.stageName.size()>4096||
       !std::isfinite(v.ui.sectionGap)||v.ui.sectionGap<.05f||v.ui.sectionGap>1||v.mode<0||v.mode>2||v.delay<1||v.delay>1000||v.pause<0||v.pause>1000||v.transparency<0||v.transparency>90||
       v.confirmation<retry_settings::minConfirmation||v.confirmation>retry_settings::maxConfirmation||
       v.cooldown<retry_settings::minCooldown||v.cooldown>retry_settings::maxCooldown)return false;
    for(int i=0;i<construction_keys::Count;++i){if(!construction_keys::valid(v.keys[i]))return false;for(int j=0;j<i;++j)if(construction_keys::conflict(i,v.keys[i],j,v.keys[j]))return false;}
    return true;
}
inline std::string encode(const Values& v){
    std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(9);
    out<<"RustLitematica.Config.v2\nmenu_size "<<v.ui.width<<' '<<v.ui.height<<"\npage "<<v.ui.page
       <<"\nconstruction_mode "<<v.mode<<"\nassistance "<<v.assistance<<"\nshow_guides "<<v.guides
       <<"\nplace_to_upgrade_ms "<<v.delay<<"\nbetween_pieces_ms "<<v.pause
       <<"\nconfirmation_ms "<<v.confirmation<<"\nretry_cooldown_ms "<<v.cooldown<<"\nghost_transparency "<<v.transparency
       <<"\ncapture_connected "<<v.ui.connected<<"\ncapture_project_origin "<<v.ui.projectOrigin<<"\ncapture_radius "<<v.ui.radius
       <<"\nbase_name "<<std::quoted(v.ui.baseName)<<"\nstage_name "<<std::quoted(v.ui.stageName)<<"\nkeybinds "<<construction_keys::Count<<'\n';
    for(int i=0;i<construction_keys::Count;++i)out<<i<<' '<<v.keys[i]<<'\n';out<<"capture_nearby "<<v.ui.nearby<<"\ncapture_section_gap "<<v.ui.sectionGap<<'\n';return out.str();
}
inline bool decode(const std::string& text,Values& output){
    if(text.size()>65536)return false;
    std::istringstream in(text);in.imbue(std::locale::classic());std::string name;Values v;
    const auto field=[&](const char* expected){return static_cast<bool>(in>>name)&&name==expected;};
    const auto flag=[&](bool& value){int n=-1;if(!(in>>n)||(n!=0&&n!=1))return false;value=n!=0;return true;};
    if(!std::getline(in,name)||(name!="RustLitematica.Config.v1"&&name!="RustLitematica.Config.v2"))return false;
    const bool extended=name=="RustLitematica.Config.v2";
    if(!field("menu_size")||!(in>>v.ui.width>>v.ui.height)||
       !field("page")||!(in>>v.ui.page)||!field("construction_mode")||!(in>>v.mode)||
       !field("assistance")||!flag(v.assistance)||!field("show_guides")||!flag(v.guides)||
       !field("place_to_upgrade_ms")||!(in>>v.delay)||!field("between_pieces_ms")||!(in>>v.pause)||
       !field("confirmation_ms")||!(in>>v.confirmation)||!field("retry_cooldown_ms")||!(in>>v.cooldown)||
       !field("ghost_transparency")||!(in>>v.transparency)||!field("capture_connected")||!flag(v.ui.connected)||
       !field("capture_project_origin")||!flag(v.ui.projectOrigin)||!field("capture_radius")||!(in>>v.ui.radius)||
       !field("base_name")||!(in>>std::quoted(v.ui.baseName))||!field("stage_name")||!(in>>std::quoted(v.ui.stageName)))return false;
    int count=0;if(!field("keybinds")||!(in>>count)||count!=construction_keys::Count)return false;
    for(int i=0;i<count;++i){int index=-1;if(!(in>>index>>v.keys[i])||index!=i)return false;}
    if(extended&&(!field("capture_nearby")||!flag(v.ui.nearby)||!field("capture_section_gap")||!(in>>v.ui.sectionGap)))return false;
    if((in>>name)||!valid(v))return false;output=std::move(v);return true;
}
inline bool read(const std::wstring& path,Values& output){
    std::ifstream file(path,std::ios::binary|std::ios::ate);if(!file)return false;
    const auto size=file.tellg();if(size<=0||size>65536)return false;
    std::string text(static_cast<std::size_t>(size),'\0');file.seekg(0);file.read(text.data(),size);
    // Accept Windows line endings in hand-edited configs as well.
    if(const auto end=text.find('\n');end!=std::string::npos&&end&&text[end-1]=='\r')text.erase(end-1,1);
    return file&&decode(text,output);
}
inline void apply(const Values& v){ // Startup only, before input/render hooks.
    {std::lock_guard<std::mutex> lock(uiMutex);uiValues=v.ui;}
    mode.store(v.mode);guides.store(v.guides);construction_controls::modeRequest.store(-1);
    construction_controls::assistance.store(v.assistance);construction_controls::handoffMs.store(v.delay);construction_controls::piecePauseMs.store(v.pause);
    retry_settings::confirmationMs.store(v.confirmation);retry_settings::cooldownMs.store(v.cooldown);ghost_settings::transparency.store(v.transparency);
    {std::lock_guard<std::mutex> lock(construction_keys::mutex);for(int i=0;i<construction_keys::Count;++i)construction_keys::bindings[i].store(v.keys[i]);}
    construction_keys::revision.fetch_add(1);
}
inline void load(const std::wstring& directory){
    apply(Values{});
    // Import earlier versions once. A valid unified config takes precedence.
    construction_keys::load(directory+L"keybinds.cfg");ghost_settings::load(directory+L"display.cfg");retry_settings::load(directory+L"retry.cfg");
    settingsPath=directory+L"config.cfg";Values saved;const bool ok=read(settingsPath,saved);
    const DWORD attributes=GetFileAttributesW(settingsPath.c_str()),error=GetLastError();
    const bool missing=attributes==INVALID_FILE_ATTRIBUTES&&(error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND);
    if(ok)apply(saved);
    loaded.store(ok);loadFailed.store(!ok&&!missing);saveFailed.store(false);saveRequested.store(false);
    observed=snapshot();dirty.store(!ok);changedAt=GetTickCount64();lastAttempt=0;
}
inline bool write(const Values& v){
    if(settingsPath.empty()||!valid(v))return false;
    const auto temp=settingsPath+L".tmp";std::ofstream file(temp,std::ios::binary|std::ios::trunc);
    const auto text=encode(v);file.write(text.data(),static_cast<std::streamsize>(text.size()));file.close();
    return file&&MoveFileExW(temp.c_str(),settingsPath.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
inline void requestSave(){saveRequested.store(true);}
inline void flush(bool force=false,ULONGLONG now=GetTickCount64()){
    if(settingsPath.empty())return;
    const auto current=snapshot();if(current!=observed){observed=current;changedAt=now;dirty.store(true);}
    const bool requested=saveRequested.exchange(false);
    // Preserve an unreadable file until the user explicitly chooses Save config.
    if(loadFailed.load()&&!requested)return;
    if(requested)loadFailed.store(false);
    if(!dirty.load()&&!requested)return;
    if(!force&&!requested&&(now-changedAt<500||now-lastAttempt<1000))return;
    lastAttempt=now;const bool ok=write(current);saveFailed.store(!ok);
    ghost_settings::saveFailed.store(!ok);retry_settings::saveFailed.store(!ok);
    dirty.store(!ok||snapshot()!=current);
}
inline const char* status(){return loadFailed.load()?"Config unreadable":saveFailed.load()?"Save failed":dirty.load()||saveRequested.load()?"Saving...":"Saved automatically";}
inline const char* help(){return loadFailed.load()?"Could not read config.cfg. Using previous settings or defaults. Save config replaces the unreadable file.":saveFailed.load()?"Could not write config.cfg beside the DLL. Check folder permissions or free space. Changes remain active; saving will retry.":"Settings save automatically to config.cfg beside the DLL. Save config writes now. Menu size is remembered; its position resets on load. Drag an edge or corner to resize.";}
}
