#pragma once
#include "upgrade_code.generated.h"
#include "upgrade_surface.h"

namespace silent_upgrade {
using Sender=U(__fastcall*)(U,U,U,U,U,U,U);
struct Record {ULONGLONG tick=0;DWORD thread=0;unsigned site=0;U object=0,network=0,skin=0;std::uint32_t prefab=0;int before=-1,grade=-1;bool automatic=false,forwarded=false;};
struct Slot {Record record;std::atomic<bool> ready{false};};
struct Request {blueprint::Piece desired,observed;blueprint::Vec3 eye;U object=0,network=0,local=0;unsigned site=0;DWORD thread=0;ULONGLONG tick=0;int index=-1;};
inline std::array<placement_trace::Hook,std::size(specs)> hooks;
inline std::array<Slot,64> slots;inline std::atomic<unsigned> sequence{0};inline unsigned consumed=0;
inline std::array<std::atomic<unsigned>,std::size(specs)> observerHits{};
struct UnknownRecord {U args[7]{};wchar_t action[97]{};DWORD thread=0;};
struct UnknownSlot {UnknownRecord record;std::atomic<bool> reserved{false},ready{false};};
inline std::array<UnknownSlot,std::size(specs)> unknownSlots;
inline std::array<bool,std::size(specs)> unknownConsumed{};
inline U base=0;inline HWND window=nullptr;inline UINT message=0;inline std::wstring directory;
inline std::atomic<bool> enabled{false},queued{false};inline std::atomic<int> result{0};inline std::atomic<DWORD> fault{0};
inline std::mutex mutex;inline Request pending;
inline bool bindingReady=false,failedUntilRelease=false;inline unsigned bindingSite=0;
// C2-U1 site 8 was observed and confirmed for all supported fixture pieces in
// P27-P29. Its full code and patched call ownership are checked at startup.
inline constexpr unsigned verifiedSite=8;
inline DWORD bindingThread=0;inline int waiting=-1;inline Request waitingRequest;inline ULONGLONG sentTick=0,queueTick=0,nextTick=0;
// Replication is the pacing fence; Combined adds the user's handoff delay.
inline constexpr ULONGLONG confirmedSpacingMs=0;
inline construction_controls::RetryWindow retries;
inline construction_controls::Completion completion;
inline thread_local bool submitting=false,forwarded=false;inline thread_local Request active;

static bool networkId(U object,U& network) {U net=0;return read(object+0x88,net)&&pointer(net)&&read(net+32,network)&&network!=0;}
static bool identity(U object,std::uint32_t& prefab,int& grade,U& network) {
    U expected=0,klass=0;return read(base+0x1123E660,expected)&&pointer(expected)&&read(object,klass)&&klass==expected&&
        read(object+0x54,prefab)&&socket_catalog::supported(prefab)&&read(object+0x358,grade)&&grade>=0&&grade<=4&&networkId(object,network);
}
static blueprint::Vec3 point(const blueprint::Piece& p) {auto v=p.position;const int role=preview::role(p.prefab);v.y+=building_piece::family(role)==1?building_piece::height(role)/2:role>=building_piece::Steps?1.5:0.05;return v;}
static std::vector<blueprint::Vec3> reachPoints(const blueprint::Piece& p,blueprint::Vec3 eye) {
    if(preview::role(p.prefab)!=building_piece::TriangleFoundation){std::vector<blueprint::Vec3> points{point(p)};upgrade_surface::appendSurfaces(points,p,eye,3);return points;}
    // The triangle root is the midpoint of its joined edge, often behind a
    // wall. Retain the top samples, then try the current grade's actual side
    // facets below the walls. All candidates retain the same 3 m reach check.
    const blueprint::Vec3 a{-1.5,.05,0},b{1.5,.05,0},c{0,.05,2.598076211},center{0,.05,.866025404};
    const auto local=blueprint::rotate(blueprint::inverse(p.rotation),blueprint::subtract(eye,p.position));
    const auto edge=[&](auto x,auto y){const auto d=blueprint::subtract(y,x);const double t=(std::clamp)(((local.x-x.x)*d.x+(local.z-x.z)*d.z)/(d.x*d.x+d.z*d.z),0.0,1.0);return blueprint::add(x,{d.x*t,0,d.z*t});};
    const auto cross=[](auto x,auto y,auto z){return (y.x-x.x)*(z.z-x.z)-(y.z-x.z)*(z.x-x.x);};
    blueprint::Vec3 closest{local.x,.05,local.z};
    if(cross(a,b,local)<0||cross(b,c,local)<0||cross(c,a,local)<0) {
        closest=edge(a,b);
        for(auto candidate:{edge(b,c),edge(c,a)})if(preview::distance(candidate,local)<preview::distance(closest,local))closest=candidate;
    }
    const auto inset=[&](blueprint::Vec3 v)->blueprint::Vec3{return {v.x*.9+center.x*.1,.05,v.z*.9+center.z*.1};};
    std::vector<blueprint::Vec3> points;
    for(auto v:{inset(closest),center,inset(a),inset(b),inset(c)})points.push_back(blueprint::add(p.position,blueprint::rotate(p.rotation,v)));
    upgrade_surface::appendTriangleSides(points,p,eye);
    return points;
}
static bool surfaceTarget(const blueprint::Piece& p,blueprint::Vec3 eye,const std::vector<blueprint::Piece>& world,std::size_t self,blueprint::Vec3& target){
    if(!blueprint::finite(eye))return false;
    // Keep the common clear-center path cheap; alternate faces are needed only
    // when that point is out of reach or hidden behind another observed block.
    const auto center=point(p);if(preview::role(p.prefab)!=building_piece::TriangleFoundation&&preview::distance(center,eye)<=3&&placement_preflight::clear(eye,center,world,self)){target=center;return true;}
    auto points=reachPoints(p,eye);
    std::erase_if(points,[&](auto v){return !blueprint::finite(v)||preview::distance(v,eye)>3;});
    std::sort(points.begin(),points.end(),[&](auto a,auto b){return preview::distance(a,eye)<preview::distance(b,eye);});
    for(const auto v:points)if(preview::distance(v,eye)<=3&&placement_preflight::clear(eye,v,world,self)){target=v;return true;}
    return false;
}
static bool inReach(const blueprint::Piece& p,blueprint::Vec3 eye) {
    if(!blueprint::finite(eye))return false;
    for(auto v:reachPoints(p,eye)){const double d=preview::distance(v,eye);if(std::isfinite(d)&&d<=3)return true;}
    return false;
}
static void triangleWait(const blueprint::Piece& p,blueprint::Vec3 eye,const char* reason) {
    if(preview::role(p.prefab)!=building_piece::TriangleFoundation)return;
    static ULONGLONG next=0;const auto now=GetTickCount64();if(now<next)return;next=now+2000;
    double closest=1e9;for(auto v:reachPoints(p,eye))closest=(std::min)(closest,preview::distance(v,eye));
    diagnostic::printf("[UPGRADE TRIANGLE WAIT] reason=%s root_m=%.3f surface_m=%.3f local_limit_m=3.000\n",reason,preview::distance(point(p),eye),closest);
}
static int select(const std::vector<blueprint::Piece>& plans,const std::vector<preview::Match>& matches,blueprint::Vec3 eye,const std::vector<blueprint::Piece>& world,const std::vector<U>& objects,int indexOffset=0) {
    if(plans.size()!=matches.size()||world.size()!=objects.size())return -1;
    int best=-1;double score=1e9;
    for(std::size_t i=0;i<plans.size();++i) {
        const auto& m=matches[i];if(retries.blocked(static_cast<int>(i)+indexOffset,GetTickCount64())||m.state!=preview::State::NeedsUpgrade||m.observed<0||static_cast<std::size_t>(m.observed)>=world.size())continue;
        const auto& p=plans[i];const auto& observed=world[m.observed];
        if(!socket_catalog::supported(p.numericPrefab)||p.grade<1||p.grade>4||observed.numericPrefab!=p.numericPrefab||observed.grade<0||observed.grade>=p.grade||!objects[m.observed]||preview::distance(observed.position,p.position)>0.04||preview::orientationError(observed,p)>1){triangleWait(p,eye,"identity_or_saved_pose");continue;}
        blueprint::Vec3 target;
        if(!surfaceTarget(observed,eye,world,static_cast<std::size_t>(m.observed),target)){triangleWait(observed,eye,inReach(observed,eye)?"surface_occluded":"out_of_reach");continue;}
        const double distance=preview::distance(target,eye);
        const double value=distance+(building_piece::foundation(preview::role(p.prefab))?0:preview::role(p.prefab)==3?20:10);
        if(value<score){score=value;best=static_cast<int>(i);}
    }return best;
}
static bool confirmed(const Request& r,const std::vector<blueprint::Piece>& world,const std::vector<U>& objects) {
    if(world.size()!=objects.size())return false;
    U network=0;if(!networkId(r.object,network)||network!=r.network)return false;
    for(std::size_t i=0;i<world.size();++i)if(objects[i]==r.object&&world[i].numericPrefab==r.desired.numericPrefab&&world[i].grade>=r.desired.grade&&
        preview::distance(world[i].position,r.desired.position)<0.04&&preview::orientationError(world[i],r.desired)<1)return true;
    return false;
}
// The two native caller shapes use the same grade/skin meanings: either
// this,action,int32,uint64,MethodInfo or this,target,byte,action,int32,uint64,MethodInfo.
static bool arguments(unsigned site,U a,U b,U c,U d,U e,U f,U g,const Request& r) {
    if(site>=std::size(specs)||site!=r.site||a!=r.object)return false;
    U action=specs[site].targetArguments?d:b;wchar_t name[97]{};placement_trace::managedName(action,name);
    if(std::wcscmp(name,L"DoUpgradeToGrade"))return false;
    const int grade=static_cast<int>(static_cast<std::uint32_t>(specs[site].targetArguments?e:c));
    const U skin=specs[site].targetArguments?f:d;
    if(grade!=r.desired.grade||skin!=0)return false;
    return specs[site].targetArguments?(b==0&&c==0&&g==0):e==0;
}
template<unsigned site> static U __fastcall observe(U a,U b,U c,U d,U e,U f,U g) {
    observerHits[site].fetch_add(1,std::memory_order_relaxed);
    const bool automatic=submitting;U action=specs[site].targetArguments?d:b;wchar_t name[97]{};placement_trace::managedName(action,name);
    const bool namedUpgrade=std::wcscmp(name,L"DoUpgradeToGrade")==0;
    bool allow=true;
    if(automatic){U network=0;std::uint32_t prefab=0;int grade=-1;allow=!construction_controls::paused()&&GetCurrentThreadId()==active.thread&&arguments(site,a,b,c,d,e,f,g,active)&&
        identity(a,prefab,grade,network)&&network==active.network&&prefab==active.desired.numericPrefab&&grade==active.observed.grade;
        if(allow)forwarded=true;else result.store(-5);
    }
    if(namedUpgrade) {
        const unsigned at=sequence.fetch_add(1,std::memory_order_relaxed);
        if(at<slots.size()){auto& r=slots[at].record;r.tick=GetTickCount64();r.thread=GetCurrentThreadId();r.site=site;r.object=a;r.automatic=automatic;r.forwarded=allow;
            r.grade=static_cast<int>(static_cast<std::uint32_t>(specs[site].targetArguments?e:c));r.skin=specs[site].targetArguments?f:d;
            identity(a,r.prefab,r.before,r.network);slots[at].ready.store(true,std::memory_order_release);}
    }else if(!unknownSlots[site].reserved.exchange(true,std::memory_order_acq_rel)) {
        // Keep one bounded diagnostic per site even under concurrent callers;
        // unknown action names never choose or change the verified caller.
        auto& r=unknownSlots[site].record;r.args[0]=a;r.args[1]=b;r.args[2]=c;r.args[3]=d;r.args[4]=e;r.args[5]=f;r.args[6]=g;
        std::memcpy(r.action,name,sizeof(name));r.thread=GetCurrentThreadId();unknownSlots[site].ready.store(true,std::memory_order_release);
    }
    if(!allow)return 0;
    return reinterpret_cast<Sender>(hooks[site].gate.data->original)(a,b,c,d,e,f,g);
}
static void drain(const std::vector<blueprint::Piece>&,const std::vector<U>&,ULONGLONG) {
    for(unsigned i=0;i<unknownSlots.size();++i)if(!unknownConsumed[i]&&unknownSlots[i].ready.load(std::memory_order_acquire)) {
        const auto& r=unknownSlots[i].record;
        diagnostic::printf("[UPGRADE OBSERVER] site=%u entry=0x%llX thread=%lu action=\"%ls\" named_upgrade=NO args=(%llX,%llX,%llX,%llX,%llX,%llX,%llX); ordinary request forwarded unchanged\n",i,specs[i].entry,r.thread,r.action,r.args[0],r.args[1],r.args[2],r.args[3],r.args[4],r.args[5],r.args[6]);unknownConsumed[i]=true;
    }
    while(consumed<slots.size()&&slots[consumed].ready.load(std::memory_order_acquire)) {
        const auto& r=slots[consumed].record;
        diagnostic::printf("[UPGRADE TRACE] sequence=%u site=%u thread=%lu object=%p network=%llu prefab=%u before=%d requested=%d skin=%llu automatic=%s forwarded=%s\n",consumed+1,r.site,r.thread,reinterpret_cast<void*>(r.object),r.network,r.prefab,r.before,r.grade,r.skin,r.automatic?"YES":"NO",r.forwarded?"YES":"NO");
        std::ostringstream text;text<<"{\"schema\":\"rust-litematica.upgrade-trace\",\"profile\":\"C2-U1\",\"pid\":"<<GetCurrentProcessId()<<",\"site\":"<<r.site<<",\"entry_rva\":"<<specs[r.site].entry<<",\"thread\":"<<r.thread<<",\"tick\":"<<r.tick<<",\"object\":"<<r.object<<",\"network_id\":"<<r.network<<",\"prefab\":"<<r.prefab<<",\"before_grade\":"<<r.before<<",\"requested_grade\":"<<r.grade<<",\"skin\":"<<r.skin<<",\"automatic\":"<<(r.automatic?"true":"false")<<",\"forwarded\":"<<(r.forwarded?"true":"false")<<"}\n";
        const auto path=directory+L"upgrade-trace-p"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(r.tick)+L"-"+std::to_wstring(consumed+1)+L".json";std::ofstream stream(path,std::ios::binary);stream<<text.str();stream.close();
        if(stream)diagnostic::printf("[UPGRADE TRACE FILE] %ls\n",path.c_str());
        ++consumed;
    }
}
static void cancel(){if(queued.exchange(false))result.store(-2);}
// Exact copied callback 0x1CFD2B0 reads only +0x30 (parent), parent+0x20
// (BuildingBlock), +0x18 (skin), and +0x10 (grade) from its menu context.
// It extracts those four values before the first eligibility call; neither
// context address escapes or is passed to an engine/managed function. These
// stack argument frames are therefore private ABI storage, not game objects.
struct MenuParentArguments {U reserved[4]{};U block=0;};
struct MenuArguments {U reserved[2]{};int grade=0;unsigned padding=0;U skin=0;U unused[2]{};MenuParentArguments* parent=nullptr;};
static_assert(offsetof(MenuParentArguments,block)==0x20&&offsetof(MenuArguments,grade)==0x10&&offsetof(MenuArguments,skin)==0x18&&offsetof(MenuArguments,parent)==0x30);
static void callNative(U entry,bool menuContext,const Request& r) {
    if(menuContext) {
        MenuParentArguments parent;parent.block=r.object;
        MenuArguments context;context.grade=r.desired.grade;context.skin=0;context.parent=&parent;
        using MenuUpgrade=void(__fastcall*)(const MenuArguments*,U,U);
        reinterpret_cast<MenuUpgrade>(entry)(&context,r.local,0);
    }else {
        using Upgrade=void(__fastcall*)(U,int,U,U,U);
        reinterpret_cast<Upgrade>(entry)(r.object,r.desired.grade,0,r.local,0);
    }
}
static bool callerOwned(unsigned site) {
    if(site>=std::size(specs))return false;
    const auto& hook=hooks[site];unsigned char current[16]{};
    if(!hook.installed||!copyLocal(hook.block,current,16)||std::memcmp(current,hook.replacement,16))return false;
    const auto& spec=specs[site];std::vector<unsigned char> body(spec.size);
    if(!copyLocal(base+spec.entry,body.data(),body.size()))return false;
    for(std::size_t i=0;i<body.size();++i){const U address=base+spec.entry+i;const auto expected=address>=hook.block&&address<hook.block+16?hook.replacement[address-hook.block]:spec.body[i];if(body[i]!=expected)return false;}
    return true;
}
static bool bindVerifiedCaller() {
    bindingReady=false;bindingThread=0;
    DWORD pid=0;const DWORD thread=window?GetWindowThreadProcessId(window,&pid):0;
    const auto& spec=specs[verifiedSite];
    if(!thread||pid!=GetCurrentProcessId()||!spec.menuContext||spec.targetArguments||spec.entry!=0x1CFD2B0||spec.hook.sender!=0x7049EE0||!callerOwned(verifiedSite))return false;
    bindingSite=verifiedSite;bindingThread=thread;bindingReady=true;
    return true;
}
static int invoke(const Request& original) {
    auto r=original;
    if(action_origin::configured()&&!action_origin::position(r.eye))return -2;
    if(!bindingReady||r.site!=bindingSite||r.thread!=bindingThread)return -2;
    if(r.site>=std::size(specs)||r.desired.grade<1||r.desired.grade>4||r.local==0||!inReach(r.observed,r.eye))return -2;
    U network=0,localClass=0,holder=0,fields=0,currentLocal=0;int grade=-1;std::uint32_t prefab=0;Collection entities;
    if(!identity(r.object,prefab,grade,network)||network!=r.network||prefab!=r.desired.numericPrefab||grade!=r.observed.grade||grade>=r.desired.grade||
        !read(base+0x111B4FD8,localClass)||!isPlayer(r.local,localClass)||
        !staticFields(base,0x11131CA0,holder,fields,"upgrade dedicated local holder")||!wrapper(fields,0x218,realmDecode,currentLocal,"upgrade dedicated local player")||currentLocal!=r.local||
        !silent_foundation::entityCollection(entities))return -3;
    bool present=false;for(int i=0;i<entities.count;++i){U object=0;if(!read(entities.array+32+static_cast<U>(i)*8,object))return -3;present|=object==r.object;}if(!present)return -3;
    capture_test::PoseRead pose;std::string error;if(!capture_test::readRootPose(r.object,pose,error))return -3;
    auto observed=r.observed;observed.position={pose.local.position[0],pose.local.position[1],pose.local.position[2]};observed.rotation={pose.local.rotation[0],pose.local.rotation[1],pose.local.rotation[2],pose.local.rotation[3]};
    if(preview::distance(observed.position,r.desired.position)>0.04||preview::orientationError(observed,r.desired)>1)return -3;
    // Recheck the complete caller and our exact sender hook before each action.
    if(!callerOwned(r.site))return -3;
    active=r;forwarded=false;submitting=true;
    callNative(base+specs[r.site].entry,specs[r.site].menuContext,r);
    submitting=false;return forwarded?1:-4;
}
static int guardedInvoke(const Request* r){__try{return invoke(*r);}__except(EXCEPTION_EXECUTE_HANDLER){submitting=false;fault.store(GetExceptionCode());return -6;}}
static bool dispatch(UINT incoming) {
    if(incoming!=message)return false;
    Request r;{std::lock_guard<std::mutex> lock(mutex);r=pending;}
    if(!enabled.load()||!queued.exchange(false))return true;
    const auto now=GetTickCount64();
    if(construction_controls::paused()||GetCurrentThreadId()!=r.thread||GetForegroundWindow()!=window||!construction_keys::held(construction_keys::Assist)||now<r.tick||now-r.tick>200)result.store(-2);
    else result.store(guardedInvoke(&r));return true;
}
static bool guard() {
    for(const auto& s:specs)if(!capture_test::codeProbe(base,s.entry,std::vector<unsigned char>(s.body,s.body+s.size),"upgrade native caller"))return false;
    return capture_test::codeProbe(base,typedSenderRva,std::vector<unsigned char>(std::begin(typedSenderCode),std::end(typedSenderCode)),"upgrade Int32/UInt64 sender")&&
        capture_test::codeProbe(base,additionalSenderRva0,std::vector<unsigned char>(std::begin(additionalSenderCode0),std::end(additionalSenderCode0)),"upgrade scalar sender variant 0")&&
        capture_test::codeProbe(base,additionalSenderRva1,std::vector<unsigned char>(std::begin(additionalSenderCode1),std::end(additionalSenderCode1)),"upgrade scalar sender variant 1");
}
static void disable(){enabled.store(false);cancel();silent_foundation::additionalMessage.store(nullptr);}
static void stop(){disable();for(auto& hook:hooks)hook.disable();for(auto& hook:hooks)if(!hook.restore())diagnostic::puts("[UPGRADE WARNING] Call-site ownership changed; retained forwarding gate remains valid");for(auto& hook:hooks)hook.gate.drain();drain({}, {},0);}
struct Session {~Session(){disable();silent_foundation::stop();stop();}};
static bool start(U image,HWND hwnd,const std::wstring& path) {
    base=image;window=hwnd;directory=path;message=RegisterWindowMessageW(L"RustLitematica.SilentUpgrade.P42");
    if(!message||!guard())return false;
    const Sender callbacks[]{observe<0>,observe<1>,observe<2>,observe<3>,observe<4>,observe<5>,observe<6>,observe<7>,observe<8>};
    static_assert(std::size(callbacks)==std::size(specs));
    for(unsigned i=0;i<hooks.size();++i)if(!hooks[i].install(base,specs[i].hook,reinterpret_cast<void*>(callbacks[i]),7)){stop();diagnostic::puts("[UPGRADE BLOCKED] Guarded observer installation failed");return false;}
    if(!bindVerifiedCaller()){stop();diagnostic::puts("[UPGRADE BLOCKED] Verified native caller or current game window thread unavailable");return false;}
    enabled.store(true);silent_foundation::additionalMessage.store(&dispatch);
    diagnostic::printf("[UPGRADE READY] verified C2-U1 native caller bound automatically; site=%u entry=0x%llX thread=%lu; no manual upgrade test required\n",bindingSite,specs[bindingSite].entry,bindingThread);return true;
}
static const char* phase() {
    if(!enabled.load())return "DISABLED";
    if(!bindingReady)return "BINDING_UNAVAILABLE";
    if(failedUntilRelease)return "PAUSED_RELEASE_E";
    if(waiting>=0)return "AWAITING_REPLICATION";
    return "READY";
}
static void status() {
    diagnostic::printf("[UPGRADE STATUS] phase=%s binding_ready=%s pending=%d queued=%s recorded=%u confirmed_spacing_ms=%llu\n",phase(),bindingReady?"YES":"NO",waiting,queued.load()?"YES":"NO",sequence.load(),confirmedSpacingMs);
    for(unsigned i=0;i<observerHits.size();++i)diagnostic::printf("[UPGRADE OBSERVER STATUS] site=%u entry=0x%llX hits=%u menu_callback=%s\n",i,specs[i].entry,observerHits[i].load(),specs[i].menuContext?"YES":"NO");
}
static std::wstring hint(int selected) {
    if(!enabled.load())return L"Upgrade sender unavailable; check console";
    if(!bindingReady)return L"Verified upgrade binding unavailable; check console";
    if(failedUntilRelease)return L"Upgrade paused; release E and check console";
    if(waiting>=0)return L"Waiting for replicated grade";
    if(selected<0)return L"Move near a correctly placed piece below its saved grade";
    return L"Hold E: saved grade, skin 0; view unchanged";
}
static void update(bool held,bool allowed,int selected,const std::vector<blueprint::Piece>& plans,const std::vector<preview::Match>& matches,const std::vector<blueprint::Piece>& world,blueprint::Vec3 eye,U local,const std::vector<U>& objects) {
    const int done=result.exchange(0);const auto now=GetTickCount64();
    if(done==1){sentTick=now;diagnostic::printf("[UPGRADE SUBMITTED] index=%d requested_grade=%d skin=0; awaiting replicated grade\n",waiting,waitingRequest.desired.grade);}
    else if(done==-2||done==-4){const int cooldown=retries.defer(waiting,now);diagnostic::printf("[UPGRADE DEFERRED] index=%d code=%d unsent; retry_ms=%d; other reachable pieces may proceed\n",waiting,done,cooldown);waiting=-1;sentTick=0;nextTick=now;}
    else if(done<0){waiting=-1;sentTick=0;failedUntilRelease=true;if(done==-6)enabled.store(false);diagnostic::printf("[UPGRADE BLOCKED] code=%d exception=0x%08lX; native eligibility/identity/request check failed; release E\n",done,fault.load());}
    if(waiting>=0&&sentTick&&confirmed(waitingRequest,world,objects)){diagnostic::printf("[UPGRADE CONFIRMED] index=%d saved_grade=%d replicated grade reached; next_pause_ms=%llu view unchanged\n",waiting,waitingRequest.desired.grade,confirmedSpacingMs);completion={completion.serial+1,waiting,now};waiting=-1;sentTick=0;nextTick=now+confirmedSpacingMs;}
    else if(waiting>=0&&retry_settings::expired(sentTick,now)){const int cooldown=retries.recheck(waiting,now);diagnostic::printf("[UPGRADE UNCONFIRMED] index=%d confirmation_ms=%d retry_ms=%d after fresh client scan and reach/obstruction checks; keep holding E; other reachable pieces may proceed\n",waiting,retry_settings::confirmationMs.load(),cooldown);waiting=-1;sentTick=0;}
    else if(waiting>=0&&!sentTick&&now-queueTick>1000){cancel();waiting=-1;failedUntilRelease=true;diagnostic::puts("[UPGRADE BLOCKED] Dispatch timeout; release E");}
    if(!held){failedUntilRelease=false;cancel();retries.clear();return;}
    if(!allowed||!enabled.load()){cancel();return;}
    if(!bindingReady||failedUntilRelease||waiting>=0||queued.load()||now<nextTick||selected<0||retries.blocked(selected,now)||static_cast<std::size_t>(selected)>=plans.size()||plans.size()!=matches.size()||world.size()!=objects.size())return;
    const auto& m=matches[selected];if(m.state!=preview::State::NeedsUpgrade||m.observed<0||static_cast<std::size_t>(m.observed)>=world.size())return;
    Request r;r.desired=plans[selected];r.observed=world[m.observed];r.eye=eye;r.object=objects[m.observed];r.local=local;r.site=bindingSite;r.thread=bindingThread;r.tick=now;r.index=selected;
    blueprint::Vec3 target;
    if(r.desired.grade<1||r.desired.grade>4||r.observed.grade>=r.desired.grade||!surfaceTarget(r.observed,eye,world,static_cast<std::size_t>(m.observed),target)||!networkId(r.object,r.network))return;
    {std::lock_guard<std::mutex> lock(mutex);pending=r;}waitingRequest=r;waiting=selected;queueTick=now;sentTick=0;queued.store(true);
    diagnostic::printf("[UPGRADE QUEUED] index=%d prefab=%u current_grade=%d saved_grade=%d skin=0 view_unchanged=YES\n",selected,r.desired.numericPrefab,r.observed.grade,r.desired.grade);
    if(preview::role(r.observed.prefab)==building_piece::TriangleFoundation){const auto localPoint=blueprint::rotate(blueprint::inverse(r.observed.rotation),blueprint::subtract(target,r.observed.position));diagnostic::printf("[UPGRADE TRIANGLE TARGET] index=%d face=%s surface_m=%.3f local_y=%.3f\n",selected,localPoint.y<-.04?"side":"top",preview::distance(target,eye),localPoint.y);}
    if(!PostMessageW(window,message,0,0)){cancel();diagnostic::puts("[UPGRADE WAIT] Window dispatch unavailable");}
}
}
