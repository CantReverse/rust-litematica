#include <windows.h>
#include <atomic>
#include <thread>
#include <vector>
#include <iostream>
#include <cstdint>
#include <fstream>
#include <string>
using Fn=std::uint64_t(*)(std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t);
static std::uint64_t original(std::uint64_t a,std::uint64_t b,std::uint64_t c,std::uint64_t d,std::uint64_t e,std::uint64_t f){return a+2*b+3*c+4*d+5*e+6*f;}
using Fn7=std::uint64_t(*)(std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t);
static std::uint64_t original7(std::uint64_t a,std::uint64_t b,std::uint64_t c,std::uint64_t d,std::uint64_t e,std::uint64_t f,std::uint64_t g){return original(a,b,c,d,e,f)+7*g;}
int main() {
    std::atomic<unsigned> errors{0};std::atomic<unsigned long long> calls{0};
    for(unsigned cycle=0;cycle<20;++cycle) {
        HMODULE dll=LoadLibraryW(L"gate_probe.dll");if(!dll)return 2;
        auto create=reinterpret_cast<void*(*)(Fn)>(GetProcAddress(dll,"CreateProbe"));
        auto stop=reinterpret_cast<void(*)()>(GetProcAddress(dll,"StopProbe"));
        auto gate=reinterpret_cast<Fn>(create(original));if(!gate)return 3;
        errors+=gate(1,2,3,4,5,6)!=1091;
        std::atomic<bool> quit{false};std::vector<std::thread> threads;
        for(unsigned i=0;i<4;++i)threads.emplace_back([&]{while(!quit){auto result=gate(1,2,3,4,5,6);if(result!=91&&result!=1091)++errors;++calls;}});
        Sleep(10);stop();FreeLibrary(dll);
        errors+=GetModuleHandleW(L"gate_probe.dll")!=nullptr;
        // Retained entry points are deliberately invoked after physical unload.
        for(unsigned i=0;i<1000;++i)errors+=gate(1,2,3,4,5,6)!=91;
        Sleep(5);quit=true;for(auto& thread:threads)thread.join();
    }
    for(unsigned cycle=0;cycle<10;++cycle){
        HMODULE dll=LoadLibraryW(L"gate_probe.dll");if(!dll)return 6;
        auto create=reinterpret_cast<void*(*)(Fn7)>(GetProcAddress(dll,"CreateProbe7"));auto stop=reinterpret_cast<void(*)()>(GetProcAddress(dll,"StopProbe"));
        auto gate=reinterpret_cast<Fn7>(create(original7));if(!gate)return 7;
        errors+=gate(1,2,3,4,5,6,7)!=1140;
        std::atomic<bool> quit{false};std::vector<std::thread> threads;
        for(unsigned i=0;i<4;++i)threads.emplace_back([&]{while(!quit){const auto value=gate(1,2,3,4,5,6,7);if(value!=140&&value!=1140)++errors;++calls;}});
        Sleep(10);stop();FreeLibrary(dll);errors+=GetModuleHandleW(L"gate_probe.dll")!=nullptr;
        for(unsigned i=0;i<1000;++i)errors+=gate(1,2,3,4,5,6,7)!=140;
        quit=true;for(auto& thread:threads)thread.join();
    }
    SetEnvironmentVariableW(L"RUST_VALIDATOR_MANUAL",L"1");
    for(unsigned i=0;i<5;++i) {
        HMODULE actual=LoadLibraryW(L"RustSilentBuildC2U1P60.dll");if(!actual)return 4;
        auto check=reinterpret_cast<int(*)()>(GetProcAddress(actual,"PreviewRuntimeSelfTest"));
        errors+=!check||check()!=0;FreeLibrary(actual);
        errors+=GetModuleHandleW(L"RustSilentBuildC2U1P60.dll")!=nullptr;
    }
    // No Rust modules in this host: startup must fail closed, then exercise
    // the real worker's FreeLibraryAndExitThread path and detach receipt.
    SetEnvironmentVariableW(L"RUST_VALIDATOR_MANUAL",nullptr);
    if(!LoadLibraryW(L"RustSilentBuildC2U1P60.dll"))return 5;
    for(unsigned i=0;i<100 && GetModuleHandleW(L"RustSilentBuildC2U1P60.dll");++i)Sleep(50);
    errors+=GetModuleHandleW(L"RustSilentBuildC2U1P60.dll")!=nullptr;
    std::ifstream receipt("RustSilentBuildC2U1P60.dll.unload.txt");
    const std::string result((std::istreambuf_iterator<char>(receipt)),std::istreambuf_iterator<char>());
    errors+=result.find("PASS: Windows delivered DLL_PROCESS_DETACH for dynamic unload.")==std::string::npos;
    std::cout<<"20 six-argument and 10 biased seven-argument load/active-call/drain/unload cycles, 4 concurrent callers; calls="<<calls<<" errors="<<errors<<"; 5 actual preview DLL runtime/load/unload cycles; real worker unload and receipt checked\n";
    return errors?1:0;
}
