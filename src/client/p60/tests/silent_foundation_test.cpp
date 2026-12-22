#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
using namespace silent_foundation;
static unsigned dispatched=0;
static unsigned forwardedCalls=0;
static unsigned char senderRaw[144]{};
static U __fastcall fakeSender(U a,U b,U c,U d,U e,U f){++forwardedCalls;std::memcpy(senderRaw,reinterpret_cast<void*>(e),144);return a+b+c+d+e+f;}
static int fakeInvoke(const Request*){++dispatched;return 1;}
static U ownedA=0,ownedB=0;
static U __fastcall fakeOwner(U actor,U){return actor==ownedA||actor==ownedB?90000:90008;}
static LRESULT CALLBACK originalWindow(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_APP+1)return static_cast<LRESULT>(w+3*l+17);return DefWindowProcW(h,m,w,l);}
int main(){
    unsigned errors=0;
    blueprint::Piece piece;piece.numericPrefab=72949757;piece.prefab="assets/prefabs/building core/foundation/foundation.prefab";
    useProfileGeometry(false);
    bool unguardedRejected=false;try{makeTarget(piece,{1,2,1},calibration);}catch(const std::exception&){unguardedRejected=true;}
    errors+=calibration.ready||!unguardedRejected;
    useProfileGeometry(true);const Calibration c=calibration;
    piece.position={10,2,12};piece.rotation=preview::yaw(90);
    const auto t=makeTarget(piece,{10,3.5,10},c);
    errors+=!closeVec(t.position,{10,2,12})||t.entity!=0||t.socket!=0||t.onTerrain!=1||t.normal.y!=1;
    errors+=std::abs(std::remainder(heading(t.rayDirection)+c.socketYaw+t.rotation.y-yaw(piece.rotation),360.0))>0.0001;
    unsigned char payload[144]{};U klass=123;
    std::memcpy(payload,&klass,8);std::memcpy(payload+20,&t.rotation,12);std::memcpy(payload+32,&t.onTerrain,4);
    std::memcpy(payload+48,&t.rayOrigin,12);std::memcpy(payload+60,&t.rayDirection,12);std::memcpy(payload+104,&t.position,12);
    const std::uint32_t id=72949757;std::memcpy(payload+116,&id,4);std::memcpy(payload+120,&t.normal,12);
    errors+=!payloadMatches(payload,t,klass);
    // Every observed scalar/pose field is independently fenced, including
    // creative flags, parent/socket IDs and ray/rotation.
    for(unsigned offset:{0u,16u,20u,32u,36u,44u,48u,60u,72u,76u,104u,116u,120u,136u}){
        auto broken=std::array<unsigned char,144>{};std::memcpy(broken.data(),payload,144);
        if(offset==20||offset==48||offset==60||offset==104||offset==120){float v=word<float>(broken.data(),offset)+1;std::memcpy(broken.data()+offset,&v,4);}
        else if(offset==16)broken[offset]=2;else broken[offset]^=1;
        errors+=payloadMatches(broken.data(),t,klass);
    }
    // The diagonal corner is independently selectable without adjacent blocks.
    auto second=piece;second.position={13,2,15};
    const auto diagonal=makeTarget(second,{13,3.5,13},c);errors+=diagonal.entity!=0||diagonal.socket!=0||!closeVec(diagonal.position,{13,2,15});
    bool rejected=false;try{makeTarget(second,{30,30,30},c);}catch(const std::exception&){rejected=true;}errors+=!rejected;
    // P19 geometry is independent of the old reference and preserves a common
    // blueprint height at arbitrary yaw, including disconnected corners.
    bootstrap.position={-10000,-10000,-10000};
    for(double degrees:{-179.0,-75.0,0.0,37.0,90.0,179.0}) {
        auto turned=piece;turned.rotation=preview::yaw(degrees);
        const auto target=makeTarget(turned,{10,3.5,10},calibration);
        errors+=!closeVec(target.position,vec(turned.position))||target.entity||target.socket;
        errors+=std::abs(std::remainder(heading(target.rayDirection)+target.rotation.y-degrees,360.0))>0.0001;
    }
    // Canceled requests cannot remain queued or be silently retried.
    queued.store(true);result.store(0);cancel();errors+=queued.load()||result.load()!=-2;
    queued.store(false);result.store(0);cancel();errors+=result.load()!=0;
    // Unrelated ordinary requests are forwarded even without a silent session.
    submitting=false;errors+=!filter(0,0,0,0);
    submitting=true;errors+=filter(0,0,0,0);submitting=false;
    // Exercise the real observer/filter/original sender chain, not just the
    // mathematical predicate. Generated mismatches must never reach sender.
    alignas(8) unsigned char receiver[0x320]{},stringClass[0x20]{},string[0x40]{};
    const char stringType[]="String";U className=reinterpret_cast<U>(stringType),classPointer=reinterpret_cast<U>(stringClass);
    std::memcpy(stringClass+0x10,&className,8);std::memcpy(string,&classPointer,8);
    const std::int32_t count=7;std::memcpy(string+0x10,&count,4);const wchar_t name[]=L"DoPlace";std::memcpy(string+0x14,name,14);
    bootstrap.planner=reinterpret_cast<U>(receiver);bootstrap.thread=GetCurrentThreadId();bootstrap.payloadClass=klass;expected=t;
    activeBinding=bootstrap;
    placement_trace::submissionFilter=&filter;placement_trace::automationActive=[](){return submitting;};
    if(!placement_trace::hooks[5].gate.create(reinterpret_cast<void*>(&fakeSender),nullptr))return 5;
    const U action=reinterpret_cast<U>(string),message=reinterpret_cast<U>(payload);
    submitting=true;
    construction_controls::setOpen(true);errors+=filter(5,bootstrap.planner,action,message);
    submitting=false;errors+=!filter(5,bootstrap.planner,action,message);submitting=true;
    construction_controls::setOpen(false);
    errors+=placement_trace::observe<5>(bootstrap.planner,0,0,action,message,0)!=bootstrap.planner+action+message||forwardedCalls!=1;
    payload[32]=0;
    errors+=placement_trace::observe<5>(bootstrap.planner,0,0,action,message,0)!=0||forwardedCalls!=1;
    submitting=false;
    errors+=placement_trace::observe<5>(bootstrap.planner,0,0,action,message,0)!=bootstrap.planner+action+message||forwardedCalls!=2;
    const auto& first=placement_trace::slots[0].value;const auto& blocked=placement_trace::slots[1].value;
    errors+=!first.forwarded||!first.automatic||blocked.forwarded||!blocked.automatic;
    // Facing an ordinary snap surface must produce the same independent target
    // as looking away. Exercise the real filter -> observer -> sender chain.
    payload[32]=1;payload[72]=1;std::memset(payload+80,0x5A,24);
    auto snapped=std::array<unsigned char,144>{};std::memcpy(snapped.data(),payload,144);
    submitting=true;
    errors+=placement_trace::observe<5>(bootstrap.planner,0,0,action,message,0)!=bootstrap.planner+action+message||forwardedCalls!=3;
    errors+=payload[72]!=0||!payloadMatches(payload,t,klass)||!payloadMatches(senderRaw,t,klass);
    for(unsigned i=0;i<144;++i)errors+=(i==72||(i>=80&&i<104))?payload[i]!=0:payload[i]!=snapped[i];
    const auto& facing=placement_trace::slots[3].value;
    errors+=!facing.forwarded||!facing.automatic||!facing.previewSnapCleared||facing.builderRaw[72]!=1||facing.raw[72]!=0;
    // Optional preview context cannot hide a wrong prefab, ray or permission.
    for(unsigned offset:{0u,16u,20u,32u,36u,44u,48u,60u,76u,104u,116u,120u,136u}){
        std::memcpy(payload,snapped.data(),144);
        if(offset==20||offset==48||offset==60||offset==104||offset==120){float v=word<float>(payload,offset)+1;std::memcpy(payload+offset,&v,4);}
        else if(offset==16)payload[offset]=2;else payload[offset]^=1;
        auto invalid=std::array<unsigned char,144>{};std::memcpy(invalid.data(),payload,144);
        errors+=filter(5,bootstrap.planner,action,message)||std::memcmp(payload,invalid.data(),144)!=0;
    }
    std::memcpy(payload,snapped.data(),144);payload[72]=2;
    errors+=filter(5,bootstrap.planner,action,message)||payload[72]!=2;
    // Manual placement keeps the game's snap pose byte-for-byte.
    std::memcpy(payload,snapped.data(),144);submitting=false;
    errors+=placement_trace::observe<5>(bootstrap.planner,0,0,action,message,0)!=bootstrap.planner+action+message||forwardedCalls!=4;
    errors+=std::memcmp(payload,snapped.data(),144)!=0||std::memcmp(senderRaw,snapped.data(),144)!=0||placement_trace::slots[4].value.previewSnapCleared;
    payload[72]=0;std::memset(payload+80,0,24);
    payload[16]=1;errors+=!payloadMatches(payload,t,klass);payload[16]=0; // ordinary sprint/Shift boolean is preserved.
    // Fresh-session native allocator metadata, with no ordinary trace or F2.
    // The client's name may be obfuscated; a server-like name is not identity.
    alignas(8) unsigned char payloadType[256]{},decoyType[256]{},nodes[7][256]{};
    const char typeName[]="%client_obfuscated_message",decoyName[]="CreateBuilding";
    U typeNamePtr=reinterpret_cast<U>(typeName),payloadTypePtr=reinterpret_cast<U>(payloadType),decoyPtr=reinterpret_cast<U>(decoyType),decoyNamePtr=reinterpret_cast<U>(decoyName);
    std::memcpy(payloadType+16,&typeNamePtr,8);std::memcpy(decoyType+16,&decoyNamePtr,8);
    void* reserved=VirtualAlloc(nullptr,0x11200000,MEM_RESERVE,PAGE_READWRITE);if(!reserved)return 11;
    imageBase=reinterpret_cast<U>(reserved);
    if(!VirtualAlloc(reinterpret_cast<void*>((imageBase+0x1113B878)&~U(4095)),4096,MEM_COMMIT,PAGE_READWRITE))return 12;
    U chain[8]{};for(unsigned i=0;i<7;++i)chain[i]=reinterpret_cast<U>(nodes[i]);chain[7]=payloadTypePtr;
    const unsigned offsets[]={0x38,0x10,0x20,0xC0,0x58,0x38,8};
    std::memcpy(reinterpret_cast<void*>(imageBase+0x1113B878),chain,8);
    for(unsigned i=0;i<7;++i)std::memcpy(nodes[i]+offsets[i],chain+i+1,8);
    U entry=imageBase+messagePoolRva;std::memcpy(nodes[0],&entry,8);entry=imageBase+messageNewRva;std::memcpy(nodes[5],&entry,8);
    U resolved=0;errors+=!builderPayloadClass(imageBase,resolved)||resolved!=payloadTypePtr;
    std::memcpy(payload,&payloadTypePtr,8);activeBinding.payloadClass=0;submitting=true;
    const unsigned beforeFresh=forwardedCalls;
    errors+=placement_trace::observe<5>(bootstrap.planner,0,0,action,message,0)!=bootstrap.planner+action+message||forwardedCalls!=beforeFresh+1;
    // Wrong class, even with a familiar name, cannot reach the sender.
    std::memcpy(payload,&decoyPtr,8);errors+=filter(5,bootstrap.planner,action,message);
    std::memcpy(payload,&payloadTypePtr,8);
    // Lazy/missing contexts and changed native entries fail closed; recovery
    // works on the next request, without changing blueprint or learning a class.
    for(unsigned i=0;i<7;++i){U zero=0;std::memcpy(nodes[i]+offsets[i],&zero,8);errors+=filter(5,bootstrap.planner,action,message);std::memcpy(nodes[i]+offsets[i],chain+i+1,8);}
    entry=imageBase+messageNewRva+1;std::memcpy(nodes[5],&entry,8);errors+=filter(5,bootstrap.planner,action,message);
    entry=imageBase+messageNewRva;std::memcpy(nodes[5],&entry,8);
    errors+=!filter(5,bootstrap.planner,action,message);
    // Retain target field fences on the metadata-resolved fresh path too.
    payload[116]^=1;errors+=filter(5,bootstrap.planner,action,message);payload[116]^=1;
    submitting=false;VirtualFree(reserved,0,MEM_RELEASE);imageBase=0;
    std::memcpy(payload,&klass,8);activeBinding.payloadClass=klass;
    // Dispatch accepts only the attested thread and current, held input.
    Request r;r.tick=100;r.binding.thread=42;enabled.store(true);
    errors+=dispatch(r,42,true,true,150,fakeInvoke)!=1||dispatched!=1;
    for(int wrong=0;wrong<5;++wrong)errors+=dispatch(r,wrong==0?41:42,wrong!=1,wrong!=2,wrong==3?301:wrong==4?99:150,fakeInvoke)!=-2;
    errors+=dispatched!=1;
    r.binding.thread=0;errors+=dispatch(r,0,true,true,150,fakeInvoke)!=-2;
    // Multiple owned Planners include deployable tools. Resolve construction
    // capability independently of the currently selected piece or old pointer.
    alignas(8) unsigned char actors[3][0x358]{},definition[0x120]{},array[0x40]{},buildArray[0x40]{},deployArray[0x28]{},prefabs[4][0x60]{},deployPrefab[0x60]{};
    Bootstrap binding;binding.planner=90000;binding.klass=reinterpret_cast<U>(stringClass);binding.construction=reinterpret_cast<U>(definition);
    std::memcpy(definition+0x88,&id,4);
    U length=4;std::memcpy(buildArray+24,&length,8);length=1;std::memcpy(deployArray+24,&length,8);
    const std::uint32_t ids[]={72949757,2194854973,803699375,916411076};
    for(unsigned i=0;i<4;++i){U object=reinterpret_cast<U>(prefabs[i]);std::memcpy(prefabs[i]+84,&ids[i],4);std::memcpy(buildArray+32+8*i,&object,8);}
    const std::uint32_t deployId=2476970476;std::memcpy(deployPrefab+84,&deployId,4);U object=reinterpret_cast<U>(deployPrefab);std::memcpy(deployArray+32,&object,8);
    U buildPointer=reinterpret_cast<U>(buildArray),deployPointer=reinterpret_cast<U>(deployArray);
    for(unsigned i=0;i<3;++i){U actor=reinterpret_cast<U>(actors[i]);std::memcpy(actors[i],&binding.klass,8);std::memcpy(actors[i]+0x318,&binding.construction,8);std::memcpy(actors[i]+0x350,&buildPointer,8);std::memcpy(array+0x20+8*i,&actor,8);}
    Collection collection;collection.array=reinterpret_cast<U>(array);collection.count=3;U selected=0;
    ownedA=reinterpret_cast<U>(actors[1]);ownedB=0;
    std::uint32_t deployedFlags=1024,storedFlags=64;std::memcpy(actors[1]+0x1C8,&deployedFlags,4);
    errors+=ownedPlanner(collection,binding,90000,fakeOwner,selected)!=0||selected!=ownedA;
    ownedB=reinterpret_cast<U>(actors[2]);std::memcpy(actors[2]+0x350,&deployPointer,8);
    errors+=ownedPlanner(collection,binding,90000,fakeOwner,selected)!=0||selected!=ownedA;
    // Selecting a floor on the real building plan does not invalidate identity.
    U otherSelection=123;std::memcpy(actors[1]+0x318,&otherSelection,8);
    for(auto requested:ids)errors+=ownedPlanner(collection,binding,90000,fakeOwner,selected,requested)!=0||selected!=ownedA;
    // Two compatible owned plans: inventory copy no longer blocks the deployed
    // plan. The stale captured pointer is deliberately the inventory copy.
    binding.planner=ownedA;std::memcpy(actors[2]+0x350,&buildPointer,8);
    binding.planner=ownedB;std::memcpy(actors[2]+0x1C8,&storedFlags,4);
    errors+=ownedPlanner(collection,binding,90000,fakeOwner,selected)!=0||selected!=ownedA;
    // Equipment changes are followed; never prefer the last captured pointer.
    std::memcpy(actors[1]+0x1C8,&storedFlags,4);std::memcpy(actors[2]+0x1C8,&deployedFlags,4);
    errors+=ownedPlanner(collection,binding,90000,fakeOwner,selected)!=0||selected!=ownedB;
    std::memcpy(actors[2]+0x1C8,&storedFlags,4);
    errors+=ownedPlanner(collection,binding,90000,fakeOwner,selected)!=-7||selected!=0;
    // Genuine deployment ambiguity still blocks both compatible plans.
    std::memcpy(actors[1]+0x1C8,&deployedFlags,4);std::memcpy(actors[2]+0x1C8,&deployedFlags,4);
    errors+=ownedPlanner(collection,binding,90000,fakeOwner,selected)!=-8||selected!=0;
    ownedA=ownedB=0;errors+=ownedPlanner(collection,binding,90000,fakeOwner,selected)!=-7||selected!=0;
    // A newer ordinary trace refreshes the binding without invalidating the
    // build-specific geometry; generated/stale/wrong-thread requests cannot.
    placement_trace::Record ordinary;ordinary.site=5;ordinary.thread=42;ordinary.tick=200;ordinary.definitionId=id;
    ordinary.receiver=reinterpret_cast<U>(actors[1]);ordinary.receiverClass=binding.klass;ordinary.construction=binding.construction;
    ordinary.payloadClass=reinterpret_cast<U>(stringClass);ordinary.payloadReadable=true;
    wcscpy_s(ordinary.action,L"DoPlace");payload[32]=1;std::memcpy(payload,&ordinary.payloadClass,8);std::memcpy(ordinary.raw,payload,144);
    bootstrap={};bootstrap.tick=100;calibration.ready=true;queued.store(true);result.store(0);
    errors+=!acceptOrdinary(ordinary,42)||bootstrap.planner!=ordinary.receiver||bootstrap.tick!=200||!calibration.ready||queued.load()||result.load()!=-2;
    errors+=acceptOrdinary(ordinary,42);
    ordinary.tick=201;ordinary.automatic=true;errors+=acceptOrdinary(ordinary,42);ordinary.automatic=false;
    errors+=acceptOrdinary(ordinary,41);
    ordinary.raw[32]=0;errors+=acceptOrdinary(ordinary,42);ordinary.raw[32]=1;
    ordinary.forwarded=false;errors+=acceptOrdinary(ordinary,42);ordinary.forwarded=true;
    errors+=bootstrap.tick!=200;
    // A real observed sloped-ground normal is valid for binding, but generated
    // target payloads still require the expected up normal.
    const Vec slope{-0.062110759f,0.993711412f,-0.093166135f};
    std::memcpy(ordinary.raw+120,&slope,12);
    errors+=!acceptOrdinary(ordinary,42)||bootstrap.tick!=201||!calibration.ready;
    errors+=plainTerrain(ordinary.raw);
    ordinary.tick=202;const Vec invalidNormal{0,0,0};std::memcpy(ordinary.raw+120,&invalidNormal,12);
    errors+=acceptOrdinary(ordinary,42);
    // Request validation retains its own binding even after the worker refreshes.
    errors+=activeBinding.planner!=reinterpret_cast<U>(receiver)||activeBinding.thread!=GetCurrentThreadId();
    waiting=-1;pressUsed=false;enabled.store(true);calibration.ready=true;catalog.ready=true;
    errors+=hint(false,true,true,true,false,1).find(L"Insert")==std::wstring::npos;
    errors+=hint(true,true,true,true,false,-1).find(L"closer")==std::wstring::npos;
    // A real hidden Win32 window exercises four-argument forwarding,
    // ownership restoration and a late call through the retained gateway.
    WNDCLASSW wc{};wc.lpfnWndProc=originalWindow;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"SilentFoundationP42Test";
    if(!RegisterClassW(&wc))return 2;
    HWND hwnd=CreateWindowW(wc.lpszClassName,L"",0,0,0,0,0,nullptr,nullptr,wc.hInstance,nullptr);if(!hwnd)return 3;
    if(!installWindow(hwnd))return 4;
    errors+=SendMessageW(hwnd,WM_APP+1,2,4)!=31;
    // Exercise the real update/queue path with a locked, free anchor, NO world
    // foundations and a deliberately absent old reference. Do not pump the
    // queued native call in this synthetic host; inspect then cancel it.
    bootstrap.thread=GetCurrentThreadId();bootstrap.position={-10000,-10000,-10000};
    waiting=-1;pressUsed=false;result.store(0);useProfileGeometry(true);catalog.definitions[72949757]=reinterpret_cast<U>(definition);
    preview::Match missing;missing.state=preview::State::Missing;
    // The same E hold can begin out of range and enter range. No request or
    // failure latch may be produced while only the target distance is invalid.
    failedUntilRelease=false;confirmedTick=0;
    update(true,true,0,{piece},{missing},{},{30,3.5,30},90000);
    errors+=queued.load()||waiting!=-1||pressUsed||failedUntilRelease;
    update(true,true,0,{piece},{missing},{},{10,3.5,10},90000);
    errors+=!queued.load()||waiting!=0||!closeVec(pending.target.position,vec(piece.position))||pending.target.entity||pending.target.socket;
    cancel();errors+=queued.load();
    update(true,false,-1,{piece},{missing},{},{10,3.5,10},90000);
    errors+=waiting!=-1||pressUsed||failedUntilRelease;
    // A last-moment reach failure is unsent and can resume after the cooldown
    // with E still held. Native pose/identity failures retain their guard.
    waiting=0;pressUsed=true;result.store(-13);
    update(true,false,-1,{piece},{missing},{},{30,3.5,30},90000);
    errors+=waiting!=-1||pressUsed||failedUntilRelease;
    errors+=!retries.blocked(0,GetTickCount64())||retries.blocked(1,GetTickCount64());
    retries.until[0]=GetTickCount64()-1;
    update(true,true,0,{piece},{missing},{},{10,3.5,10},90000);
    errors+=!queued.load()||waiting!=0||pressUsed==false;
    cancel();update(false,false,-1,{}, {},{}, {},0);
    // Unknown server outcomes require a cooldown AND a later world snapshot.
    // The same physical E hold resumes only when reach and obstruction pass.
    retry_settings::setConfirmation(10000);retry_settings::setCooldown(250);
    waiting=0;waitingPiece=piece;pressUsed=true;sentTick=GetTickCount64()-3001;result.store(0);
    update(true,false,-1,{piece},{missing},{},{10,3.5,10},90000);
    errors+=waiting!=0||!pressUsed||retries.blocked(0,GetTickCount64());
    retry_settings::setConfirmation(500);sentTick=GetTickCount64()-501;
    update(true,false,-1,{piece},{missing},{},{10,3.5,10},90000);
    errors+=waiting!=-1||pressUsed||failedUntilRelease||!retries.blocked(0,GetTickCount64())||retries.blocked(1,GetTickCount64());
    errors+=retries.until.at(0)-retries.freshAfter.at(0)!=250;
    update(true,true,0,{piece},{missing},{},{10,3.5,10},90000);errors+=queued.load()||waiting!=-1;
    retries.until[0]=GetTickCount64()-1;
    update(true,true,0,{piece},{missing},{},{10,3.5,10},90000);errors+=queued.load()||waiting!=-1; // Old snapshot cannot retry.
    retries.observe(retries.freshAfter.at(0)+1);
    update(true,true,0,{piece},{missing},{},{30,3.5,30},90000);errors+=queued.load()||waiting!=-1; // Still out of reach.
    blueprint::Piece blockingWall{building_piece::definitions[building_piece::Wall].path,2194854973,2,{10,2,11},preview::yaw(90)};
    update(true,true,0,{piece},{missing},{blockingWall},{10,3.5,10},90000,{80000});errors+=queued.load()||waiting!=-1;
    // A late replicated success removes the placement candidate entirely.
    update(true,true,0,{piece},preview::match({piece},{piece}),{piece},{10,3.5,10},90000,{80000});errors+=queued.load()||waiting!=-1;
    update(true,true,0,{piece},{missing},{},{10,3.5,10},90000);errors+=!queued.load()||waiting!=0||!pressUsed;
    const auto retryQueued=queueTick;
    update(true,true,0,{piece},{missing},{},{10,3.5,10},90000);errors+=queueTick!=retryQueued||waiting!=0; // One request at a time.
    cancel();update(false,false,-1,{}, {},{}, {},0);errors+=retries.blocked(0,GetTickCount64());
    retry_settings::reset();
    {
        auto prior=catalog;
        blueprint::Piece triangle{building_piece::definitions[building_piece::TriangleFoundation].path,3234260181,2,{10,2,12},{0,0,0,1}};
        auto support=piece;support.position={8.5,2,12};support.rotation={0,0,0,1};
        socket_catalog::knownRoles[triangle.numericPrefab]=building_piece::TriangleFoundation;
        catalog.sockets.clear();catalog.definitions[triangle.numericPrefab]=reinterpret_cast<U>(definition);
        socket_catalog::Socket female,male;female.object=90000;female.female=1;female.male=1;female.maleDummy=1;male.object=90008;male.male=1;male.female=1;female.type=male.type=2;female.position={1.5,0,0};
        catalog.sockets[support.numericPrefab]={female};catalog.sockets[triangle.numericPrefab]={male};
        catalog.terrain[triangle.numericPrefab]={};
        // Actual worker queue chooses a socket when the support exists.
        update(true,true,0,{triangle},{missing},{support},{10,3.5,11},90000,{70000});
        errors+=!queued.load()||waiting!=0||pending.attachments.size()!=1||pending.attachments[0].entity!=70000;
        cancel();update(false,false,-1,{}, {},{}, {},0);
        // No support is needed for the independent terrain path.
        update(true,true,0,{triangle},{missing},{},{10,3.5,11},90000);
        errors+=!queued.load()||waiting!=0||!pending.attachments.empty()||pending.target.onTerrain!=1;
        cancel();update(false,false,-1,{}, {},{}, {},0);
        // The same held key resumes after an unsent equipment wait.
        waiting=0;pressUsed=true;result.store(-7);update(true,false,-1,{}, {},{}, {},0);
        errors+=failedUntilRelease||pressUsed||waiting!=-1||!equipmentWait;
        retries.until[0]=GetTickCount64()-1;
        update(true,true,0,{triangle},{missing},{support},{10,3.5,11},90000,{70000});
        errors+=!queued.load()||waiting!=0;
        cancel();update(false,false,-1,{}, {},{}, {},0);catalog=prior;
    }
    auto late=reinterpret_cast<WNDPROC>(windowGate.code);stop();
    errors+=GetWindowLongPtrW(hwnd,GWLP_WNDPROC)!=reinterpret_cast<LONG_PTR>(&originalWindow)||late(hwnd,WM_APP+1,2,4)!=31;
    DestroyWindow(hwnd);UnregisterClassW(wc.lpszClassName,wc.hInstance);
    std::cout<<"Held-E recovery after unconfirmed placement: cooldown/new-scan gates, range/wall checks, late-success suppression and one request at a time; generated requests, native geometry/payload guards, dispatch and unload: failures="<<errors<<"\n";
    return errors?1:0;
}
