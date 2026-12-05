#pragma once
#include <windows.h>
#include <array>
#include <atomic>
#include <string>
#include <fstream>
#include <sstream>
#include <mutex>

namespace construction_keys {
enum Action {Menu,Follow,Lock,Snap,Rotate,RotateBack,Mode,Import,Visibility,Diagnostics,Unload,Assist,Left,Right,Forward,Back,Raise,Lower,Export,Count};
inline constexpr int Ctrl=256,Shift=512,Alt=1024;
inline constexpr std::array<int,Count> legacyDefaults{VK_F10,VK_F4,VK_INSERT,VK_F2,Ctrl|'R',Ctrl|Shift|'R',VK_HOME,VK_F8,VK_F9,VK_F6,VK_END,'E',VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,VK_PRIOR,VK_NEXT,0};
inline constexpr std::array<int,Count> defaults{VK_INSERT,VK_NUMPAD1,VK_NUMPAD2,VK_NUMPAD3,VK_NUMPAD6,VK_NUMPAD4,VK_NUMPAD5,VK_NUMPAD7,VK_NUMPAD8,VK_NUMPAD9,VK_END,'E',VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,VK_PRIOR,VK_NEXT,0};
inline constexpr const char* names[]{"Open / close menu","Follow view","Lock / unlock","Snap to foundation","Rotate clockwise","Rotate counterclockwise","Cycle construction mode","Browse JSON","Show / hide ghosts","Diagnostics","Unload DLL","Hold for construction","Move left","Move right","Move forward","Move back","Raise blueprint","Lower blueprint","Export nearby base"};
inline std::array<std::atomic<int>,Count> bindings{};
inline std::atomic<int> capturing{-1};inline std::atomic<unsigned> revision{0};inline std::atomic<bool> dirty{false};
inline std::mutex mutex;inline std::string notice;inline std::wstring settingsPath;
struct Initialize {Initialize(){for(int i=0;i<Count;++i)bindings[i].store(defaults[i]);}};
inline Initialize initialized;
static int modifiers(){return ((GetAsyncKeyState(VK_CONTROL)&0x8000)?Ctrl:0)|((GetAsyncKeyState(VK_SHIFT)&0x8000)?Shift:0)|((GetAsyncKeyState(VK_MENU)&0x8000)?Alt:0);}
static bool valid(int b){const int k=b&255;return b==0||(b>=0&&b<2048&&k>=VK_BACK&&k<=254&&k!=VK_SHIFT&&k!=VK_CONTROL&&k!=VK_MENU&&k!=VK_LSHIFT&&k!=VK_RSHIFT&&k!=VK_LCONTROL&&k!=VK_RCONTROL&&k!=VK_LMENU&&k!=VK_RMENU);}
static bool relaxed(int a){return a==Assist||(a>=Left&&a<=Lower);}
static bool conflict(int a,int x,int b,int y){if(!x||!y||(x&255)!=(y&255))return false;const int xm=x&~255,ym=y&~255;return relaxed(a)?relaxed(b)||(ym&xm)==xm:relaxed(b)?(xm&ym)==ym:xm==ym;}
static bool matches(Action a,int key,int mods){const int b=bindings[a].load();if(!b||(b&255)!=key)return false;const int need=b&~255;return a==Assist||a==Left||a==Right||a==Forward||a==Back||a==Raise||a==Lower?(mods&need)==need:mods==need;}
static bool held(Action a){const int b=bindings[a].load();return b&&(GetAsyncKeyState(b&255)&0x8000)&&matches(a,b&255,modifiers());}
static std::string label(int b){if(!b)return "Unbound";std::string s;if(b&Ctrl)s+="Ctrl+";if(b&Shift)s+="Shift+";if(b&Alt)s+="Alt+";char text[80]{};const int key=b&255;
    if(key>=VK_NUMPAD0&&key<=VK_NUMPAD9)return s+"Num "+std::to_string(key-VK_NUMPAD0);
    switch(key){case VK_ADD:return s+"Num +";case VK_SUBTRACT:return s+"Num -";case VK_MULTIPLY:return s+"Num *";case VK_DIVIDE:return s+"Num /";case VK_DECIMAL:return s+"Num .";default:break;}
    unsigned scan=MapVirtualKeyW(key,MAPVK_VK_TO_VSC);if(key==VK_LEFT||key==VK_RIGHT||key==VK_UP||key==VK_DOWN||key==VK_INSERT||key==VK_DELETE||key==VK_PRIOR||key==VK_NEXT||key==VK_HOME||key==VK_END)scan|=256;GetKeyNameTextA(static_cast<LONG>(scan<<16),text,80);return s+(text[0]?text:std::to_string(key));}
static bool assign(int a,int b){std::lock_guard<std::mutex> guard(mutex);if(a<0||a>=Count||!valid(b))return false;for(int i=0;i<Count;++i)if(i!=a&&conflict(a,b,i,bindings[i].load())){notice="Conflicts with "+std::string(names[i]);return false;}bindings[a].store(b);notice="Bound "+std::string(names[a])+" to "+label(b);dirty.store(true);revision.fetch_add(1);return true;}
static void reset(){std::lock_guard<std::mutex> guard(mutex);for(int i=0;i<Count;++i)bindings[i].store(defaults[i]);capturing.store(-1);dirty.store(true);revision.fetch_add(1);}
static bool capture(int key,int mods){const int a=capturing.load();if(a<0)return false;if(key==VK_ESCAPE){capturing.store(-1);return true;}if(key==VK_SHIFT||key==VK_CONTROL||key==VK_MENU||key==VK_LSHIFT||key==VK_RSHIFT||key==VK_LCONTROL||key==VK_RCONTROL||key==VK_LMENU||key==VK_RMENU)return true;if(assign(a,key==VK_BACK?0:key|mods))capturing.store(-1);return true;}
struct Frame {std::array<bool,Count> down{},pressed{};void poll(bool focused){for(int i=0;i<Count;++i){const bool value=focused&&held(static_cast<Action>(i));pressed[i]=value&&!down[i];down[i]=value;}}};
static bool load(const std::wstring& path){settingsPath=path;std::ifstream f(path);if(!f)return false;std::string magic;std::getline(f,magic);if(magic!="RustLitematica.Keys.v1")return false;std::array<int,Count> next{};for(int i=0;i<Count;++i){int index=-1,b=-1;if(!(f>>index>>b)||index!=i||!valid(b))return false;for(int j=0;j<i;++j)if(conflict(i,b,j,next[j]))return false;next[i]=b;}std::string extra;if(f>>extra)return false;
    // Upgrade only the exact former default layout. User customizations remain
    // authoritative, and Restore defaults explicitly adopts the new mapping.
    if(next==legacyDefaults){next=defaults;dirty.store(true);}
    for(int i=0;i<Count;++i)bindings[i].store(next[i]);revision.fetch_add(1);return true;}
static bool save(){if(settingsPath.empty())return false;const auto temp=settingsPath+L".tmp";std::ofstream f(temp,std::ios::trunc);f<<"RustLitematica.Keys.v1\n";for(int i=0;i<Count;++i)f<<i<<' '<<bindings[i].load()<<'\n';f.close();return f&&MoveFileExW(temp.c_str(),settingsPath.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);}
}
