#include "user_settings.h"
#include <filesystem>
#include <iostream>
#include <source_location>

static user_settings::Values customized(){
    user_settings::Values v;v.ui={1210,765,4,false,false,77.25f,"My \"base\" \\ caf\xc3\xa9","Expansion"};
    v.mode=2;v.assistance=false;v.guides=false;v.delay=73;v.pause=91;v.confirmation=700;v.cooldown=200;v.transparency=81;
    v.ui.nearby=true;v.ui.sectionGap=.22f;
    v.keys[construction_keys::Menu]=construction_keys::Ctrl|VK_INSERT;v.keys[construction_keys::Follow]='J';return v;
}
int main(int argc,char** argv){
    unsigned failures=0;const auto check=[&](bool ok,std::source_location at=std::source_location::current()){if(!ok){++failures;std::cout<<"FAIL line="<<at.line()<<'\n';}};
    namespace fs=std::filesystem;
    if(argc>1){
        const std::wstring directory=L"settings-test-output/restart/";fs::create_directories(directory);user_settings::load(directory);
        if(std::string(argv[1])=="--write"){user_settings::apply(customized());user_settings::requestSave();user_settings::flush();check(!user_settings::dirty.load()&&!user_settings::saveFailed.load());}
        else {check(user_settings::loaded.load()&&user_settings::snapshot()==customized());check(construction_controls::commands.load()==0&&construction_controls::modeRequest.load()==-1);}
        std::cout<<"Separate-process settings "<<argv[1]<<": failures="<<failures<<'\n';return failures?1:0;
    }
    const std::wstring directory=L"settings-test-output/core/";fs::create_directories(directory);
    for(const auto name:{L"config.cfg",L"config.cfg.tmp",L"keybinds.cfg",L"display.cfg",L"retry.cfg"})fs::remove(directory+name);
    // Import actual old file formats, including a custom binding.
    construction_keys::load(directory+L"keybinds.cfg");check(construction_keys::assign(construction_keys::Follow,'J'));check(construction_keys::save());
    ghost_settings::load(directory+L"display.cfg");ghost_settings::setTransparency(73);check(ghost_settings::save());
    retry_settings::load(directory+L"retry.cfg");retry_settings::setConfirmation(500);retry_settings::setCooldown(100);check(retry_settings::save());
    user_settings::load(directory);check(!user_settings::loaded.load()&&!user_settings::loadFailed.load()&&user_settings::dirty.load());
    auto migrated=user_settings::snapshot();check(migrated.transparency==73&&migrated.confirmation==500&&migrated.cooldown==100&&migrated.keys[construction_keys::Follow]=='J');
    user_settings::flush(true);user_settings::Values fromDisk;check(user_settings::read(directory+L"config.cfg",fromDisk)&&fromDisk==migrated);
    // Full profile overrides legacy files and loads without posting UI commands.
    auto expected=customized();user_settings::apply(expected);user_settings::requestSave();user_settings::flush();user_settings::apply({});user_settings::load(directory);
    check(user_settings::snapshot()==expected&&user_settings::loaded.load()&&construction_controls::commands.load()==0);
    check(user_settings::encode(expected).find("position")==std::string::npos);
    user_settings::Values parsed;const auto text=user_settings::encode(expected);check(user_settings::decode(text,parsed)&&parsed==expected);
    auto legacy=text.substr(0,text.find("capture_nearby"));legacy.replace(legacy.find("Config.v2"),9,"Config.v1");
    auto oldExpected=expected;oldExpected.ui.nearby=false;oldExpected.ui.sectionGap=.35f;check(user_settings::decode(legacy,parsed)&&parsed==oldExpected);parsed=expected;
    for(const auto& invalid:{text+"extra 1\n",text.substr(0,text.find("capture_section_gap")),std::string(65537,'x')})check(!user_settings::decode(invalid,parsed)&&parsed==expected);
    auto badGap=expected;badGap.ui.sectionGap=0;check(!user_settings::valid(badGap));
    for(const auto& pair:std::array<std::pair<std::string,std::string>,6>{{{"assistance 0","assistance 2"},{"menu_size 1210 765","menu_size -1 765"},{"retry_cooldown_ms 200","retry_cooldown_ms 0"},{"capture_radius 77.25","capture_radius nan"},{"construction_mode 2","construction_mode 3"},{"page 4","page 6"}}}){
        auto invalid=text;invalid.replace(invalid.find(pair.first),pair.first.size(),pair.second);check(!user_settings::decode(invalid,parsed)&&parsed==expected);
    }
    auto bad=expected;bad.keys[construction_keys::Follow]=bad.keys[construction_keys::Menu];check(!user_settings::valid(bad));bad=expected;bad.ui.radius=std::numeric_limits<float>::infinity();check(!user_settings::valid(bad));
    // Debounce slider changes, then flush even an immediate final change at unload.
    const auto tick=GetTickCount64()+2000;construction_controls::setDelay(333);user_settings::flush(false,tick);user_settings::flush(false,tick+499);
    check(user_settings::read(directory+L"config.cfg",fromDisk)&&fromDisk.delay==73&&user_settings::dirty.load());
    user_settings::flush(false,tick+500);check(user_settings::read(directory+L"config.cfg",fromDisk)&&fromDisk.delay==333&&!user_settings::dirty.load());
    construction_controls::setPiecePause(444);user_settings::flush(true,tick+501);check(user_settings::read(directory+L"config.cfg",fromDisk)&&fromDisk.pause==444);
    // Failed atomic replacement retains the last valid file and retries later.
    HANDLE held=CreateFileW((directory+L"config.cfg").c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);check(held!=INVALID_HANDLE_VALUE);
    ghost_settings::setTransparency(12);user_settings::flush(true,tick+502);check(user_settings::saveFailed.load()&&user_settings::dirty.load());
    check(user_settings::read(directory+L"config.cfg",fromDisk)&&fromDisk.transparency==81);if(held!=INVALID_HANDLE_VALUE)CloseHandle(held);
    user_settings::flush(false,tick+2000);check(!user_settings::saveFailed.load()&&!user_settings::dirty.load()&&user_settings::read(directory+L"config.cfg",fromDisk)&&fromDisk.transparency==12);
    // An unreadable config is retained until explicitly replaced, even on unload.
    {std::ofstream file(directory+L"config.cfg",std::ios::trunc);file<<"unreadable original";}
    user_settings::load(directory);check(user_settings::loadFailed.load()&&!user_settings::loaded.load());user_settings::flush(true);
    {std::ifstream file(directory+L"config.cfg");std::string contents;std::getline(file,contents);check(contents=="unreadable original");}
    user_settings::requestSave();user_settings::flush();check(!user_settings::loadFailed.load()&&!user_settings::saveFailed.load()&&user_settings::read(directory+L"config.cfg",fromDisk));
    // Pending mode requests are captured even if unload occurs before consumption.
    construction_controls::setMode(1);user_settings::flush(true);check(user_settings::read(directory+L"config.cfg",fromDisk)&&fromDisk.mode==1);
    std::cout<<"Legacy migration, complete preference/keybind roundtrip, strict validation, no position/actions, debounce/final flush, atomic failure/retry and unreadable-file recovery: failures="<<failures<<'\n';
    return failures?1:0;
}
