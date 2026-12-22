#include "ui_layer_hook.h"
static std::atomic<unsigned> calls{0};
static void render(){calls.fetch_add(1);}
extern "C" __declspec(dllexport) bool BeginLayerProbe(void** slot,void* expected,ui_layer_hook::QueueFn queue){calls.store(0);return ui_layer_hook::start(slot,expected,queue,&render);}
extern "C" __declspec(dllexport) unsigned LayerProbeCalls(){return calls.load();}
extern "C" __declspec(dllexport) void StopLayerProbe(){ui_layer_hook::stop();}
BOOL WINAPI DllMain(HINSTANCE,DWORD,LPVOID){return TRUE;}
