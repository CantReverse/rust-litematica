#pragma once
#include <windows.h>
#include <atomic>
#include <fstream>
#include <string>

namespace ghost_settings {
inline constexpr int defaultTransparency=55;
inline std::atomic<int> transparency{defaultTransparency};
inline std::atomic<bool> dirty{false},saveFailed{false};
inline std::atomic<ULONGLONG> changedAt{0};
inline std::wstring settingsPath;
inline ULONGLONG lastAttempt=0; // Worker thread only.
inline float opacity(){return (100-transparency.load())*.01f;}
inline bool setTransparency(int value){
    if(value<0||value>90)return false;
    if(transparency.exchange(value)!=value){changedAt.store(GetTickCount64());dirty.store(true);}
    return true;
}
inline bool load(const std::wstring& path){
    settingsPath=path;std::ifstream file(path);std::string magic,extra;int value=-1;
    if(!std::getline(file,magic)||magic!="RustLitematica.Display.v1"||!(file>>value)||value<0||value>90||(file>>extra))return false;
    transparency.store(value);dirty.store(false);saveFailed.store(false);return true;
}
inline bool save(){
    if(settingsPath.empty())return false;
    const auto temp=settingsPath+L".tmp";std::ofstream file(temp,std::ios::trunc);
    file<<"RustLitematica.Display.v1\n"<<transparency.load()<<'\n';file.close();
    return file&&MoveFileExW(temp.c_str(),settingsPath.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
inline void flush(bool force=false){
    const auto now=GetTickCount64();
    if(!dirty.load()||(!force&&(now-changedAt.load()<500||now-lastAttempt<1000)))return;
    if(!dirty.exchange(false))return;
    lastAttempt=now;const bool ok=save();saveFailed.store(!ok);if(!ok)dirty.store(true);
}
}
