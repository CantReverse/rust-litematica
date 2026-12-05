#pragma once
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <unordered_map>
#include <limits>
#include "keybinds.h"
#include "retry_settings.h"

namespace construction_controls {
enum class Mode {Build,Upgrade,Combined};
static const char* name(Mode m){return m==Mode::Build?"BUILD":m==Mode::Upgrade?"UPGRADE":"BUILD + UPGRADE";}
enum Command:unsigned {Import=1,Follow=2,Snap=4,Lock=8,Rotate=16,Reverse=32,Visibility=64,Diagnostics=128,Unload=256,Export=512};
inline std::atomic<bool> menuOpen{false},assistance{true};
inline std::atomic<unsigned> commands{0},epoch{0};
inline std::atomic<int> modeRequest{-1},handoffMs{200},piecePauseMs{0};
struct Completion {unsigned serial=0;int index=-1;ULONGLONG tick=0;};
// Worker-thread scheduling only. Unsent refusals yield briefly. An unconfirmed
// submission also requires a new client snapshot after the timeout; selection
// and dispatch still recheck the current match, reach, obstruction and identity.
struct RetryWindow {
    std::unordered_map<int,ULONGLONG> until;
    std::unordered_map<int,ULONGLONG> freshAfter;
    ULONGLONG observedTick=0;
    void observe(ULONGLONG tick){if(tick>observedTick)observedTick=tick;}
    bool blocked(int index,ULONGLONG now)const {
        const auto it=until.find(index),fresh=freshAfter.find(index);
        return (it!=until.end()&&now<it->second)||(fresh!=freshAfter.end()&&observedTick<=fresh->second);
    }
    int defer(int index,ULONGLONG now){const int delay=retry_settings::cooldownMs.load();if(index>=0){until[index]=now+delay;freshAfter.erase(index);}return delay;}
    int recheck(int index,ULONGLONG now){const int delay=retry_settings::cooldownMs.load();if(index>=0){until[index]=now+delay;freshAfter[index]=now;}return delay;}
    void clear(){until.clear();freshAfter.clear();observedTick=0;}
};
static bool paused(){return menuOpen.load()||!assistance.load()||construction_keys::held(construction_keys::Menu);}
static void command(unsigned value){commands.fetch_or(value);epoch.fetch_add(1);}
static void setMode(int value){if(value>=0&&value<=2){modeRequest.store(value);epoch.fetch_add(1);}}
static void setOpen(bool value){if(menuOpen.exchange(value)!=value)epoch.fetch_add(1);}
static void setAssistance(bool value){if(assistance.exchange(value)!=value)epoch.fetch_add(1);}
static void setDelay(int value){if(value>=1&&value<=1000&&handoffMs.exchange(value)!=value)epoch.fetch_add(1);}
static void setPiecePause(int value){if(value>=0&&value<=1000&&piecePauseMs.exchange(value)!=value)epoch.fetch_add(1);}
}
