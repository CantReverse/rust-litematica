#pragma once
#include <windows.h>
#include <atomic>
#include <fstream>
#include <string>

namespace retry_settings {
inline constexpr int minCooldown=100,maxCooldown=5000,defaultCooldown=1000;
inline constexpr int minConfirmation=500,maxConfirmation=10000,defaultConfirmation=3000;
inline std::atomic<int> cooldownMs{defaultCooldown},confirmationMs{defaultConfirmation};
inline std::atomic<bool> dirty{false},saveFailed{false};
inline std::atomic<ULONGLONG> changedAt{0};
inline std::wstring settingsPath;
inline ULONGLONG lastAttempt=0; // Worker thread only.
inline bool set(std::atomic<int>& setting,int value,int minimum,int maximum){
    if(value<minimum||value>maximum)return false;
    if(setting.exchange(value)!=value){changedAt.store(GetTickCount64());dirty.store(true);}
    return true;
}
inline bool setCooldown(int value){return set(cooldownMs,value,minCooldown,maxCooldown);}
inline bool setConfirmation(int value){return set(confirmationMs,value,minConfirmation,maxConfirmation);}
inline void reset(){setCooldown(defaultCooldown);setConfirmation(defaultConfirmation);}
inline bool expired(ULONGLONG sent,ULONGLONG now){return sent&&now>=sent&&now-sent>=static_cast<ULONGLONG>(confirmationMs.load());}
inline bool load(const std::wstring& path){
    settingsPath=path;std::ifstream file(path);std::string magic,extra;int confirmation=0,cooldown=0;
    if(!std::getline(file,magic)||magic!="RustLitematica.Retry.v1"||!(file>>confirmation>>cooldown)||
       confirmation<minConfirmation||confirmation>maxConfirmation||cooldown<minCooldown||cooldown>maxCooldown||(file>>extra))return false;
    confirmationMs.store(confirmation);cooldownMs.store(cooldown);dirty.store(false);saveFailed.store(false);return true;
}
inline bool save(){
    if(settingsPath.empty())return false;
    const auto temp=settingsPath+L".tmp";std::ofstream file(temp,std::ios::trunc);
    file<<"RustLitematica.Retry.v1\n"<<confirmationMs.load()<<' '<<cooldownMs.load()<<'\n';file.close();
    return file&&MoveFileExW(temp.c_str(),settingsPath.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
inline void flush(bool force=false){
    const auto now=GetTickCount64();
    if(!dirty.load()||(!force&&(now-changedAt.load()<500||now-lastAttempt<1000)))return;
    if(!dirty.exchange(false))return;
    lastAttempt=now;const bool ok=save();saveFailed.store(!ok);if(!ok)dirty.store(true);
}
}
