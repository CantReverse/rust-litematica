#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
static placement_trace::Hook* testHook=nullptr;
static std::atomic<unsigned> calls{0};
static U __fastcall originalSix(U a,U b,U c,U d,U e,U f){return a+3*b+5*c+7*d+11*e+13*f+17;}
static U __fastcall callbackSix(U a,U b,U c,U d,U e,U f){++calls;return reinterpret_cast<placement_trace::Sender>(testHook->gate.data->original)(a,b,c,d,e,f);}
int main(){
    auto* memory=static_cast<unsigned char*>(VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!memory)return 2;
    std::memset(memory,0x90,4096);
    const unsigned char prepare[]{0x48,0x83,0xec,0x38,0x4c,0x8b,0x54,0x24,0x60,0x4c,0x89,0x54,0x24,0x20,0x4c,0x8b,0x54,0x24,0x68,0x4c,0x89,0x54,0x24,0x28};
    std::memcpy(memory,prepare,sizeof(prepare));memory[64]=0xE8;std::int32_t relative=256-69;std::memcpy(memory+65,&relative,4);
    const unsigned char finish[]{0x48,0x83,0xc4,0x38,0xc3};std::memcpy(memory+69,finish,sizeof(finish));
    memory[256]=0x48;memory[257]=0xb8;auto original=&originalSix;std::memcpy(memory+258,&original,8);memory[266]=0xff;memory[267]=0xe0;
    DWORD protection=0;if(!VirtualProtect(memory,4096,PAGE_EXECUTE_READ,&protection))return 3;FlushInstructionCache(GetCurrentProcess(),memory,4096);
    placement_trace::Spec spec{};spec.block=64;spec.call=64;spec.sender=256;std::memcpy(spec.original,memory+64,16);
    placement_trace::Hook hook;testHook=&hook;const U base=reinterpret_cast<U>(memory);auto invoke=reinterpret_cast<placement_trace::Sender>(memory);
    unsigned errors=invoke(1,2,3,4,5,6)!=originalSix(1,2,3,4,5,6);
    if(!hook.install(base,spec,reinterpret_cast<void*>(&callbackSix)))return 4;
    std::atomic<bool> done{false};std::atomic<unsigned> failures{0};std::vector<std::thread> workers;
    for(unsigned t=0;t<4;++t)workers.emplace_back([&](){while(!done.load())if(invoke(1,2,3,4,5,6)!=originalSix(1,2,3,4,5,6))++failures;});
    Sleep(100);hook.disable();errors+=!hook.restore();hook.gate.drain();done=true;for(auto& worker:workers)worker.join();errors+=failures.load();
    auto retained=reinterpret_cast<placement_trace::Sender>(hook.gate.code);errors+=retained(1,2,3,4,5,6)!=originalSix(1,2,3,4,5,6);
    errors+=std::memcmp(memory+64,spec.original,16)!=0||calls.load()==0;
    // Exercise the actual observer with a managed-string-shaped action and a
    // message-shaped buffer. Verify collection does not change the forwarded result.
    alignas(8) unsigned char receiver[0x320]{},construction[0x90]{},stringClass[0x20]{},string[0x40]{},payload[144]{};
    const char stringType[]="String";
    const U className=reinterpret_cast<U>(stringType),classPointer=reinterpret_cast<U>(stringClass),definition=reinterpret_cast<U>(construction);
    std::memcpy(stringClass+0x10,&className,8);std::memcpy(string,&classPointer,8);std::int32_t length=7;std::memcpy(string+0x10,&length,4);
    const wchar_t action[]=L"DoPlace";std::memcpy(string+0x14,action,14);std::memcpy(receiver+0x318,&definition,8);
    std::uint32_t prefab=72949757;std::memcpy(construction+0x88,&prefab,4);
    auto& observer=placement_trace::hooks[0];
    if(!observer.install(base,spec,reinterpret_cast<void*>(&placement_trace::observe<0>)))return 5;
    const U a=reinterpret_cast<U>(receiver),d=reinterpret_cast<U>(string),e=reinterpret_cast<U>(payload);
    errors+=invoke(a,0,0,d,e,0)!=originalSix(a,0,0,d,e,0);
    observer.disable();errors+=!observer.restore();observer.gate.drain();
    const auto& record=placement_trace::slots[0].value;
    errors+=!placement_trace::slots[0].ready.load()||std::wcscmp(record.action,L"DoPlace")!=0||record.receiver!=a||record.payload!=e||!record.payloadReadable||record.definitionId!=prefab;
    auto diagonal=blueprint::Piece{};diagonal.prefab="assets/prefabs/building core/foundation/foundation.prefab";diagonal.numericPrefab=prefab;
    auto second=diagonal;second.position={3,0,3};std::vector<blueprint::Piece> corners{diagonal,second};std::vector<preview::Match> states(2);
    for(auto& state:states)state.state=preview::State::Missing;
    errors+=placement_trace::foundationCandidate(corners,states,{1.5,1.5,1.5})!=0;
    states[0].state=preview::State::NeedsUpgrade;
    errors+=placement_trace::foundationCandidate(corners,states,{1.5,1.5,1.5})!=1;
    std::cout<<"Atomic call-site install/restore, six arguments, concurrent forwarding, retained gateway: callbacks="<<calls<<" failures="<<errors<<"\n";
    VirtualFree(memory,0,MEM_RELEASE);return errors?1:0;
}
