#pragma once
#include "callback_gate.h"
#include <atomic>

namespace ui_layer_hook {
using CanvasFn=std::uintptr_t(__fastcall*)(unsigned);
using EventFn=void(__stdcall*)(int);
using QueueFn=void(__fastcall*)(EventFn,int);
struct PointerSlot {
    void** address=nullptr;void* original=nullptr;CallbackGate gate;
    bool install(void** at,void* expected,void* callback){
        if(!at||(reinterpret_cast<std::uintptr_t>(at)&7)||*at!=expected)return false;
        original=expected;if(!gate.create(expected,callback))return false;
        DWORD protection=0;if(!VirtualProtect(at,sizeof(void*),PAGE_READWRITE,&protection)){gate.disable();return false;}
        const bool ok=InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(at),gate.code,expected)==expected;
        DWORD ignored=0;VirtualProtect(at,sizeof(void*),protection,&ignored);
        if(ok)address=at;else gate.disable();return ok;
    }
    void disable(){gate.disable();}
    void restore(){
        if(!address)return;DWORD protection=0;
        if(VirtualProtect(address,sizeof(void*),PAGE_READWRITE,&protection)){
            InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(address),original,gate.code);
            DWORD ignored=0;VirtualProtect(address,sizeof(void*),protection,&ignored);
        }
        address=nullptr;
    }
};
inline PointerSlot canvas;
inline CallbackGate event;
inline QueueFn queue=nullptr;
inline void(*draw)()=nullptr;
inline std::atomic<bool> active{false};
inline std::atomic<unsigned> queued{0},executed{0};
inline constexpr int eventId=0x4c495445;
inline void __stdcall onEvent(int id){if(active.load()&&id==eventId){executed.fetch_add(1);if(draw)draw();}}
inline std::uintptr_t __fastcall onCanvas(unsigned display){
    if(active.load()&&display==0){queued.fetch_add(1);queue(reinterpret_cast<EventFn>(event.code),eventId);}
    return reinterpret_cast<CanvasFn>(canvas.original)(display);
}
inline void stop(){
    active.store(false);canvas.disable();event.disable();canvas.restore();canvas.gate.drain();event.drain();
    queue=nullptr;draw=nullptr;
}
inline bool start(void** slot,void* expected,QueueFn enqueue,void(*callback)()){
    if(active.load()||!enqueue||!callback)return false;
    // Queued engine events may run after this DLL unloads. Both the gateway
    // and its disabled destination must outlive the DLL. A retained leaf RET
    // has no DLL dependency, stack frame or unwind data.
    auto* noop=static_cast<unsigned char*>(VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!noop)return false;noop[0]=0xc3;DWORD old=0;
    if(!VirtualProtect(noop,4096,PAGE_EXECUTE_READ,&old)){VirtualFree(noop,0,MEM_RELEASE);return false;}
    FlushInstructionCache(GetCurrentProcess(),noop,1);
    if(!event.create(noop,reinterpret_cast<void*>(&onEvent))){VirtualFree(noop,0,MEM_RELEASE);return false;}
    queue=enqueue;draw=callback;queued.store(0);executed.store(0);
    if(!canvas.install(slot,expected,reinterpret_cast<void*>(&onCanvas))){stop();return false;}
    active.store(true);return true;
}
}
