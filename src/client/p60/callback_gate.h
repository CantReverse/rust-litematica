#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>

// Windows x64 gateway for integer/pointer signatures (6 or 7 args).
// The gateway and its unwind information outlive the DLL, so a thread that read
// the old vtable pointer before removal can still forward to DXGI after unload.
// Retained allocation: 8 KiB per installed slot, released by process termination.
struct CallbackGate {
    struct alignas(8) Data {void* original;void* volatile callback;volatile LONG64 active;};
    unsigned char* code=nullptr;Data* data=nullptr;
    bool create(void* original,void* callback,void* preferred=nullptr,unsigned arguments=6,unsigned entryBias=0) {
        if((arguments!=6&&arguments!=7)||entryBias>65440)return false;
        const SIZE_T executableSize=entryBias?65536:4096,allocationSize=executableSize+4096;
        auto* allocation=static_cast<unsigned char*>(VirtualAlloc(preferred,allocationSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
        if(!allocation)return false;
        code=allocation+entryBias;
        data=reinterpret_cast<Data*>(allocation+executableSize);data->original=original;data->callback=callback;data->active=0;
        const unsigned char instructions[]={
            0x48,0x83,0xEC,0x38,                         // sub rsp,56: shadow+2 stack args+alignment
            0x49,0xBB,0,0,0,0,0,0,0,0,                // mov r11,data
            0xF0,0x49,0xFF,0x43,0x10,                 // lock inc [r11+16]
            0x49,0x8B,0x43,0x08,                      // mov rax,[r11+8]
            0x48,0x85,0xC0,                           // test rax,rax
            0x49,0x0F,0x44,0x03,                      // cmovz rax,[r11]: original after disable
            0x4C,0x8B,0x54,0x24,0x60,                 // arg5 from original stack
            0x4C,0x89,0x54,0x24,0x20,
            0x4C,0x8B,0x54,0x24,0x68,                 // arg6 from original stack
            0x4C,0x89,0x54,0x24,0x28,
            0xFF,0xD0,                                // call rax
            0x49,0xBB,0,0,0,0,0,0,0,0,                // reload volatile r11
            0xF0,0x49,0xFF,0x4B,0x10,                 // lock dec [r11+16]
            0x48,0x83,0xC4,0x38,0xC3                  // add rsp,56; ret
        };
        const unsigned char seventh[]{0x4c,0x8b,0x54,0x24,0x70,0x4c,0x89,0x54,0x24,0x30};
        const unsigned extra=arguments==7?sizeof(seventh):0;
        std::memcpy(code,instructions,50);
        if(extra)std::memcpy(code+50,seventh,sizeof(seventh));
        std::memcpy(code+50+extra,instructions+50,sizeof(instructions)-50);
        std::memcpy(code+6,&data,8);std::memcpy(code+54+extra,&data,8);
        // UNWIND_INFO: version1, prologue4, one UWOP_ALLOC_SMALL(56).
        const unsigned char unwind[]{1,4,1,0,4,0x62,0,0};std::memcpy(allocation+executableSize+128,unwind,sizeof(unwind));
        auto* function=reinterpret_cast<RUNTIME_FUNCTION*>(allocation+executableSize+144);
        function->BeginAddress=entryBias;function->EndAddress=entryBias+sizeof(instructions)+extra;function->UnwindData=static_cast<DWORD>(executableSize)+128;
        DWORD old=0;
        if(!VirtualProtect(allocation,executableSize,PAGE_EXECUTE_READ,&old)) {VirtualFree(allocation,0,MEM_RELEASE);code=nullptr;data=nullptr;return false;}
        if(!RtlAddFunctionTable(function,1,reinterpret_cast<DWORD64>(allocation))) {VirtualFree(allocation,0,MEM_RELEASE);code=nullptr;data=nullptr;return false;}
        FlushInstructionCache(GetCurrentProcess(),code,sizeof(instructions)+extra);return true;
    }
    void disable(){if(data)InterlockedExchangePointer(&data->callback,nullptr);}
    void drain(){if(data)while(InterlockedCompareExchange64(&data->active,0,0)!=0)Sleep(1);}
};
