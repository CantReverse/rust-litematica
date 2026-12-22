#pragma once
#include <array>
#include <intrin.h>
#include "callback_gate.h"
#include "trace_sites.generated.h"

namespace placement_trace {
using Sender=U(__fastcall*)(U,U,U,U,U,U);
static int foundationCandidate(const std::vector<blueprint::Piece>& plans,const std::vector<preview::Match>& matches,blueprint::Vec3 eye) {
    if(plans.size()!=matches.size()||!blueprint::finite(eye))return -1;
    int result=-1;double nearest=4.0;
    for(std::size_t i=0;i<plans.size();++i)if(preview::role(plans[i].prefab)==0&&matches[i].state==preview::State::Missing) {
        const double distance=preview::distance(eye,plans[i].position);
        if(distance>=0.2&&distance<nearest){nearest=distance;result=static_cast<int>(i);}
    }
    return result; // Distance is a diagnostic heuristic; terrain validity is unresolved.
}
struct Hook {
    CallbackGate gate;U block=0,call=0;alignas(16) unsigned char original[16]{},replacement[16]{};bool installed=false;
    static bool exchange(U address,const unsigned char* expected,const unsigned char* desired) {
        if(address&15)return false;
        alignas(16) LONG64 compare[2]{},next[2]{};
        std::memcpy(compare,expected,16);std::memcpy(next,desired,16);
        DWORD protection=0;
        if(!VirtualProtect(reinterpret_cast<void*>(address),16,PAGE_EXECUTE_READWRITE,&protection))return false;
        const bool ok=_InterlockedCompareExchange128(reinterpret_cast<volatile LONG64*>(address),next[1],next[0],compare)!=0;
        DWORD ignored=0;const bool restored=VirtualProtect(reinterpret_cast<void*>(address),16,protection,&ignored)!=FALSE;
        if(ok)FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(address),16);
        // A failed protection restoration leaves a valid patch, so retain its ownership.
        if(!restored)diagnostic::puts("[TRACE WARNING] Page protection restoration failed");
        return ok;
    }
    bool install(U base,const Spec& spec,void* callback,unsigned arguments=6) {
        block=base+spec.block;call=base+spec.call;
        if((block&15)||call+4<block||call+5>block+16||call>block+11||!IsProcessorFeaturePresent(PF_COMPARE_EXCHANGE128))return false;
        if(!copyLocal(block,original,16)||std::memcmp(original,spec.original,16))return false;
        unsigned char originalCall[5]{};std::int32_t oldRelative=0;
        if(!copyLocal(call,originalCall,5)||originalCall[0]!=0xe8)return false;
        std::memcpy(&oldRelative,originalCall+1,4);
        if(static_cast<U>(static_cast<std::int64_t>(call+5)+oldRelative)!=base+spec.sender)return false;
        // If a call straddles the atomic 16-byte block, leave its leading bytes
        // intact. A congruent gateway address makes those displacement bytes
        // identical; only the tail in this owned block is exchanged atomically.
        const unsigned prefix=call<block?static_cast<unsigned>(block-call):0;
        const unsigned bias=prefix?static_cast<unsigned>((base+spec.sender)&65535):0;
        const U prefixMask=prefix>1?(U(1)<<(8*(prefix-1)))-1:0;
        const U centre=call&~U(65535);
        for(U step=65536;step<0x70000000&&!gate.code;step+=65536) {
            for(unsigned side=0;side<2&&!gate.code;++side) {
                if(side&&centre<=step)continue;
                const U hint=side?centre-step:centre+step;
                MEMORY_BASIC_INFORMATION info{};
                if(((hint+bias)^(base+spec.sender))&prefixMask)continue;
                if(!VirtualQuery(reinterpret_cast<void*>(hint),&info,sizeof(info))||info.State!=MEM_FREE||info.RegionSize<(bias?69632:8192))continue;
                gate.create(reinterpret_cast<void*>(base+spec.sender),callback,reinterpret_cast<void*>(hint),arguments,bias);
            }
        }
        if(!gate.code)return false;
        const auto displacement=static_cast<std::int64_t>(reinterpret_cast<U>(gate.code))-static_cast<std::int64_t>(call+5);
        if(displacement<INT32_MIN||displacement>INT32_MAX){gate.disable();return false;}
        unsigned char nextCall[5]{0xe8};const auto relative=static_cast<std::int32_t>(displacement);std::memcpy(nextCall+1,&relative,4);
        std::memcpy(replacement,original,16);
        for(unsigned i=0;i<5;++i){if(call+i<block){if(nextCall[i]!=originalCall[i]){gate.disable();return false;}}else replacement[call+i-block]=nextCall[i];}
        installed=exchange(block,original,replacement);
        if(!installed)gate.disable();
        return installed;
    }
    void disable(){gate.disable();}
    bool restore(){if(!installed)return true;const bool ok=exchange(block,replacement,original);installed=false;return ok;}
};
struct Record {
    ULONGLONG tick=0;DWORD thread=0;unsigned site=0;U receiver=0,receiverClass=0,construction=0,constructionClass=0,name=0,payload=0,payloadClass=0;
    U args[6]{};std::uint32_t definitionId=0;bool payloadReadable=false,forwarded=true,automatic=false;
    bool previewSnapCleared=false;
    wchar_t action[97]{};unsigned char raw[144]{},builderRaw[144]{};
};
struct Slot { Record value;std::atomic<bool> ready{false}; };
inline std::array<Hook,7> hooks;
inline std::array<Slot,64> slots;
inline std::atomic<unsigned> sequence{0};inline unsigned consumed=0;inline std::wstring directory;
inline bool (*submissionFilter)(unsigned,U,U,U)=nullptr;
inline bool (*automationActive)()=nullptr;
inline void (*recordConsumer)(const Record&)=nullptr;

static void managedName(U object,wchar_t (&output)[97]) {
    std::int32_t n=0;U klass=0,name=0;char type[7]{};
    if(!read(object,klass)||!read(klass+0x10,name)||!copyLocal(name,type,sizeof(type))||std::strcmp(type,"String")||
       !read(object+0x10,n)||n<0||n>96||!copyLocal(object+0x14,output,static_cast<SIZE_T>(n)*2)) {output[0]=0;return;}
    output[n]=0;
}
template<unsigned index> static U __fastcall observe(U a,U b,U c,U d,U e,U f) {
    const bool automatic=automationActive&&automationActive();
    unsigned char before[144]{};const bool beforeReadable=automatic&&copyLocal(e,before,sizeof(before));
    const bool allow=!submissionFilter||submissionFilter(index,a,d,e);
    const unsigned at=sequence.fetch_add(1,std::memory_order_relaxed);
    if(at<slots.size()) {
        auto& r=slots[at].value;r.tick=GetTickCount64();r.thread=GetCurrentThreadId();r.site=index;
        r.receiver=a;r.name=d;r.payload=e;r.forwarded=allow;r.automatic=automatic;r.args[0]=a;r.args[1]=b;r.args[2]=c;r.args[3]=d;r.args[4]=e;r.args[5]=f;
        read(a,r.receiverClass);read(a+0x318,r.construction);read(r.construction,r.constructionClass);read(r.construction+0x88,r.definitionId);
        managedName(d,r.action);r.payloadReadable=copyLocal(e,r.raw,sizeof(r.raw));if(r.payloadReadable)std::memcpy(&r.payloadClass,r.raw,8);
        if(beforeReadable){std::memcpy(r.builderRaw,before,sizeof(before));r.previewSnapCleared=allow&&before[72]==1&&r.payloadReadable&&r.raw[72]==0;}
        slots[at].ready.store(true,std::memory_order_release);
    }
    if(!allow)return 0;
    return reinterpret_cast<Sender>(hooks[index].gate.data->original)(a,b,c,d,e,f);
}
static std::string utf8(const wchar_t* value) {
    char result[512]{};const int n=WideCharToMultiByte(CP_UTF8,0,value,-1,result,sizeof(result),nullptr,nullptr);
    return n>0?std::string(result):std::string();
}
static void drainRecords() {
    while(consumed<slots.size()&&slots[consumed].ready.load(std::memory_order_acquire)) {
        const auto& r=slots[consumed].value;const std::string action=utf8(r.action);
        if(recordConsumer)recordConsumer(r);
        diagnostic::printf("[PLACEMENT TRACE] sequence=%u site=%u thread=%lu action=%s receiver=%p definition_candidate=%u payload=%p bytes=%s automatic=%s (%s)\n",consumed+1,r.site,r.thread,action.empty()?"<unreadable>":action.c_str(),reinterpret_cast<void*>(r.receiver),r.definitionId,reinterpret_cast<void*>(r.payload),r.payloadReadable?"144":"unreadable",r.automatic?"YES":"NO",r.forwarded?(r.previewSnapCleared?"forwarded; preview snap cleared":"forwarded unchanged"):"blocked before sender");
        std::ostringstream json;json<<"{\"schema\":\"rust-litematica.placement-trace\",\"profile\":\"C2-U1\",\"forwarded\":"<<(r.forwarded?"true":"false")<<",\"preview_snap_cleared\":"<<(r.previewSnapCleared?"true":"false")<<",\"forwarded_unchanged\":"<<(r.forwarded&&!r.previewSnapCleared?"true":"false")<<",\"automatic\":"<<(r.automatic?"true":"false")<<",\"sequence\":"<<consumed+1<<",\"site\":"<<r.site<<",\"call_rva\":"<<specs[r.site].call<<",\"thread\":"<<r.thread<<",\"tick\":"<<r.tick<<",\"action\":"<<blueprint::quote(action)<<",\"receiver\":"<<r.receiver<<",\"receiver_class\":"<<r.receiverClass<<",\"construction\":"<<r.construction<<",\"construction_class\":"<<r.constructionClass<<",\"definition_id_candidate\":"<<r.definitionId<<",\"payload\":"<<r.payload<<",\"payload_class\":"<<r.payloadClass<<",\"args\":[";
        for(unsigned i=0;i<6;++i){if(i)json<<',';json<<r.args[i];}json<<"],\"payload_readable\":"<<(r.payloadReadable?"true":"false")<<",\"raw_hex\":\"";
        static constexpr char hex[]="0123456789ABCDEF";for(unsigned char byte:r.raw)json<<hex[byte>>4]<<hex[byte&15];json<<"\"";
        if(r.automatic){json<<",\"builder_raw_hex\":\"";for(unsigned char byte:r.builderRaw)json<<hex[byte>>4]<<hex[byte&15];json<<"\"";}json<<"}\n";
        const std::wstring path=directory+L"placement-trace-p"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(r.tick)+L"-"+std::to_wstring(consumed+1)+L".json";
        std::ofstream stream(path,std::ios::binary);stream<<json.str();stream.close();
        if(stream)diagnostic::printf("[PLACEMENT TRACE FILE] %ls\n",path.c_str());else diagnostic::puts("[TRACE ERROR] Could not write trace file");
        ++consumed;
    }
}
static void stop() {
    for(auto& hook:hooks)hook.disable();
    for(auto& hook:hooks)if(!hook.restore())diagnostic::puts("[TRACE WARNING] Call-site ownership changed; retained forwarding gate remains valid");
    for(auto& hook:hooks)hook.gate.drain();drainRecords();
}
static bool start(U base,const std::wstring& path) {
    directory=path;
    const Sender callbacks[]{observe<0>,observe<1>,observe<2>,observe<3>,observe<4>,observe<5>,observe<6>};
    for(unsigned i=0;i<hooks.size();++i)if(!hooks[i].install(base,specs[i],reinterpret_cast<void*>(callbacks[i]))) {stop();diagnostic::puts("[TRACE BLOCKED] Exact call-site guard or gateway installation failed");return false;}
    diagnostic::puts("[TRACE READY] Recording up to 64 native submissions. Generated requests are checked before forwarding; ordinary requests remain unchanged.");
    return true;
}
struct Session { ~Session(){stop();} };
}
