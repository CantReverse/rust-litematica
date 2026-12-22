#include "callback_gate.h"
using Fn=std::uint64_t(*)(std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t);
static CallbackGate gate;static Fn forward=nullptr;
static std::uint64_t callback(std::uint64_t a,std::uint64_t b,std::uint64_t c,std::uint64_t d,std::uint64_t e,std::uint64_t f){return forward(a,b,c,d,e,f)+1000;}
extern "C" __declspec(dllexport) void* CreateProbe(Fn original){forward=original;return gate.create(reinterpret_cast<void*>(original),reinterpret_cast<void*>(&callback))?gate.code:nullptr;}
extern "C" __declspec(dllexport) void StopProbe(){gate.disable();gate.drain();}
using Fn7=std::uint64_t(*)(std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t,std::uint64_t);
static Fn7 forward7=nullptr;
static std::uint64_t callback7(std::uint64_t a,std::uint64_t b,std::uint64_t c,std::uint64_t d,std::uint64_t e,std::uint64_t f,std::uint64_t g){return forward7(a,b,c,d,e,f,g)+1000;}
extern "C" __declspec(dllexport) void* CreateProbe7(Fn7 original){forward7=original;return gate.create(reinterpret_cast<void*>(original),reinterpret_cast<void*>(&callback7),nullptr,7,0x9ee0)?gate.code:nullptr;}
