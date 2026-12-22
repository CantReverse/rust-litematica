#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
#include <source_location>
using Fn7=U(__fastcall*)(U,U,U,U,U,U,U);
static std::atomic<unsigned> forwarded7{0};static std::atomic<U> seventh{0};
static U __fastcall original7(U a,U b,U c,U d,U e,U f,U g){++forwarded7;seventh=g;return a+2*b+3*c+4*d+5*e+6*f+7*g;}
static placement_trace::Hook* relayHook=nullptr;
static U __fastcall relay7(U a,U b,U c,U d,U e,U f,U g){return reinterpret_cast<Fn7>(relayHook->gate.data->original)(a,b,c,d,e,f,g);}
static LRESULT CALLBACK windowProcedure(HWND h,UINT m,WPARAM w,LPARAM l){return DefWindowProcW(h,m,w,l);}
static bool menuAllowed=false,menuReject=false;static U menuInputs[5]{},menuAction=0;static unsigned menuSends=0;
static bool __fastcall menuEligibility(U a,int b,U c,U d,U e){menuInputs[0]=a;menuInputs[1]=static_cast<U>(b);menuInputs[2]=c;menuInputs[3]=d;menuInputs[4]=e;return menuAllowed;}
static bool __fastcall menuBlocked(U,U){return menuReject;}
static void __fastcall menuCooldown(U){}
static U __fastcall menuDecode(U,U,U){return menuAction;}
static U __fastcall menuSender(U a,U b,U c,U d,U e){++menuSends;return original7(a,b,c,d,e,0,0);}
int main(){
    unsigned errors=0;auto check=[&](bool ok,std::source_location at=std::source_location::current()){if(!ok){++errors;std::cout<<"FAIL line="<<at.line()<<"\n";}};
    {
        auto triangle=blueprint::Piece{building_piece::definitions[building_piece::TriangleFoundation].path,3234260181,2,{}, {0,0,0,1}};
        socket_catalog::knownRoles[triangle.numericPrefab]=building_piece::TriangleFoundation;
        auto twig=triangle;twig.grade=0;
        blueprint::Piece edgeWall{building_piece::definitions[building_piece::Wall].path,2194854973,2,{},preview::yaw(90)};
        const blueprint::Vec3 eye{0,1.6,1.8};
        const preview::Match orange{preview::State::NeedsUpgrade,0};
        // A joined-edge root is occluded; the actual top remains visible.
        check(!placement_preflight::clear(eye,silent_upgrade::point(twig),{twig,edgeWall},0));
        check(silent_upgrade::select({triangle},{orange},eye,{twig,edgeWall},{70000,70008})==0);
        check(silent_upgrade::inReach(twig,{0,1.6,3.5}));
        check(!silent_upgrade::inReach(twig,{10,1.6,3.5}));
        check(silent_upgrade::select({triangle},{orange},{10,1.6,3.5},{twig},{70000})==-1);
        // Sample points must lie on the triangle, including near an empty
        // corner of its rectangular bounds. Rotation preserves that footprint.
        triangle.rotation=preview::yaw(73);triangle.position={12,2,-8};
        const auto nearEye=blueprint::add(triangle.position,blueprint::rotate(triangle.rotation,{1.4,1.6,2.5}));
        const auto points=silent_upgrade::reachPoints(triangle,nearEye);check(points.size()>5);
        for(std::size_t i=0;i<5;++i){const auto p=points[i];
            const auto local=blueprint::rotate(blueprint::inverse(triangle.rotation),blueprint::subtract(p,triangle.position));
            check(std::abs(local.y-.05)<1e-6&&local.z>=0&&local.z<=2.598077&&std::abs(local.x)<=1.5-local.z/1.7320508075688772+1e-6);
        }
        // Reproduce the screenshot: all three walls sit above the foundation
        // edges. Every old top sample is blocked, but the side remains exposed.
        triangle.position={};triangle.rotation={0,0,0,1};
        const std::array<blueprint::Piece,3> walls{{
            {edgeWall.prefab,edgeWall.numericPrefab,2,{0,0,0},preview::yaw(90)},
            {edgeWall.prefab,edgeWall.numericPrefab,2,{.75,0,1.2990381055},preview::yaw(-30)},
            {edgeWall.prefab,edgeWall.numericPrefab,2,{-.75,0,1.2990381055},preview::yaw(-150)}
        }};
        const blueprint::Vec3 outsideEye{1.8,.9,1.9};
        for(int observedGrade=0;observedGrade<4;++observedGrade){
            triangle.grade=observedGrade+1;twig=triangle;twig.grade=observedGrade;
            std::vector<blueprint::Piece> enclosed{twig,walls[0],walls[1],walls[2]};std::vector<U> ids{70000,70008,70016,70024};
            const auto candidates=silent_upgrade::reachPoints(twig,outsideEye);
            for(unsigned i=0;i<5;++i)check(!placement_preflight::clear(outsideEye,candidates[i],enclosed,0));
            blueprint::Vec3 target;check(silent_upgrade::surfaceTarget(twig,outsideEye,enclosed,0,target)&&target.y<-.04&&preview::distance(target,outsideEye)<=3);
            check(silent_upgrade::select({triangle},{orange},outsideEye,enclosed,ids)==0);
            std::cout<<"[TRIANGLE SIDE REPRO] observed_grade="<<observedGrade<<" blocked_top=5/5 side_candidates="<<candidates.size()-5<<" target_y="<<target.y<<" surface_m="<<preview::distance(target,outsideEye)<<"\n";
            // A separate screen spanning the rays, from below the foundation
            // to above eye level, must still block every exposed side.
            for(int n=-1;n<=1;++n){auto blocker=walls[1];blocker.position=blueprint::add(blocker.position,{.52-1.5*n,-2,.30+2.598076211*n});enclosed.push_back(blocker);ids.push_back(70032+8*(n+1));}
            check(silent_upgrade::select({triangle},{orange},outsideEye,enclosed,ids)==-1);
            // Original target/grade/pose fences are applied before side sampling.
            enclosed.resize(4);ids.resize(4);
            auto wrong=triangle;wrong.position.x+=.1;check(silent_upgrade::select({wrong},{orange},outsideEye,enclosed,ids)==-1);
            wrong=triangle;wrong.grade=observedGrade;check(silent_upgrade::select({wrong},{orange},outsideEye,enclosed,ids)==-1);
            check(silent_upgrade::select({triangle},{{preview::State::Ambiguous,0}},outsideEye,enclosed,ids)==-1);
            check(silent_upgrade::select({triangle},{orange},{20,.9,20},enclosed,ids)==-1);
            // Translation and yaw preserve both the target surface and blockers.
            for(double yaw:{37.,121.,253.}){
                const preview::Placement pose{{12,4,-8},preview::yaw(yaw)};
                const auto transform=[&](blueprint::Piece p){p.position=blueprint::add(pose.position,blueprint::rotate(pose.rotation,p.position));p.rotation=blueprint::multiply(pose.rotation,p.rotation);return p;};
                auto moved=enclosed;for(auto& p:moved)p=transform(p);const auto eyeWorld=blueprint::add(pose.position,blueprint::rotate(pose.rotation,outsideEye));
                check(silent_upgrade::select({transform(triangle)},{orange},eyeWorld,moved,ids)==0);
            }
        }
        const auto started=std::chrono::steady_clock::now();
        triangle.grade=2;twig=triangle;twig.grade=0;
        const std::vector<blueprint::Piece> performanceWorld{twig,walls[0],walls[1],walls[2]};
        for(int n=0;n<200;++n)check(silent_upgrade::select({triangle},{orange},outsideEye,performanceWorld,{70000,70008,70016,70024})==0);
        const double selectionMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count()/200;
        std::cout<<"[TRIANGLE SIDE TIMING] selection_avg_ms="<<selectionMs<<"\n";
        // Every added point belongs to an original side triangle of the
        // observed grade. Empty bounding-box corners cannot become hit points.
        for(int grade=0;grade<5;++grade){
            triangle.grade=grade;const auto& facets=upgrade_surface::triangleSides()[grade];check(!facets.empty());
            std::vector<blueprint::Vec3> side;upgrade_surface::appendTriangleSides(side,triangle,outsideEye);check(!side.empty());
            for(const auto v:side){bool onMesh=false;for(const auto& facet:facets)if(preview::distance(v,upgrade_surface::closest(facet,v))<1e-6){onMesh=true;break;}check(onMesh&&v.y<-.04&&preview::distance(v,outsideEye)<=3);}
        }
    }
    // Straddling calls are changed only within one aligned 16-byte atomic block.
    // Leading displacement bytes must remain identical, and all seven args
    // must survive concurrent forwarding and the retained late-call gateway.
    for(unsigned callOffset:{77u,78u}){
        auto* code=static_cast<unsigned char*>(VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!code)return 2;
        std::memset(code,0x90,4096);
        const unsigned char prepare[]{0x48,0x83,0xec,0x38,0x4c,0x8b,0x54,0x24,0x60,0x4c,0x89,0x54,0x24,0x20,0x4c,0x8b,0x54,0x24,0x68,0x4c,0x89,0x54,0x24,0x28,0x4c,0x8b,0x54,0x24,0x70,0x4c,0x89,0x54,0x24,0x30};
        std::memcpy(code,prepare,sizeof(prepare));code[callOffset]=0xe8;const auto displacement=static_cast<std::int32_t>(256-callOffset-5);std::memcpy(code+callOffset+1,&displacement,4);
        const unsigned char finish[]{0x48,0x83,0xc4,0x38,0xc3};std::memcpy(code+callOffset+5,finish,sizeof(finish));
        code[256]=0x48;code[257]=0xb8;auto original=&original7;std::memcpy(code+258,&original,8);code[266]=0xff;code[267]=0xe0;
        DWORD old=0;if(!VirtualProtect(code,4096,PAGE_EXECUTE_READ,&old))return 3;FlushInstructionCache(GetCurrentProcess(),code,4096);
        placement_trace::Spec spec{};spec.block=(callOffset+4)&~U(15);spec.call=callOffset;spec.sender=256;std::memcpy(spec.original,code+spec.block,16);
        placement_trace::Hook hook;relayHook=&hook;auto invoke=reinterpret_cast<Fn7>(code);
        check(invoke(1,2,3,4,5,6,7)==140&&seventh==7);
        if(!hook.install(reinterpret_cast<U>(code),spec,reinterpret_cast<void*>(&relay7),7))return 4;
        check(invoke(1,2,3,4,5,6,0x12345678)==91+7*U(0x12345678));
        std::atomic<bool> done{false};std::atomic<unsigned> faults{0};std::vector<std::thread> threads;
        for(unsigned i=0;i<4;++i)threads.emplace_back([&]{while(!done.load())if(invoke(1,2,3,4,5,6,7)!=140)++faults;});
        Sleep(30);hook.disable();check(hook.restore());hook.gate.drain();done=true;for(auto& t:threads)t.join();check(faults==0);
        check(reinterpret_cast<Fn7>(hook.gate.code)(1,2,3,4,5,6,7)==140&&std::memcmp(code+spec.block,spec.original,16)==0);
        VirtualFree(code,0,MEM_RELEASE);
    }
    // Sparse fake image/type slot and real managed-shaped objects exercise the
    // actual observer/filter/sender chain without any engine function call.
    auto* image=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x11240000,MEM_RESERVE,PAGE_READWRITE));if(!image)return 5;
    if(!VirtualAlloc(image+0x1123e000,4096,MEM_COMMIT,PAGE_READWRITE))return 6;
    using namespace silent_upgrade;base=reinterpret_cast<U>(image);
    alignas(8) unsigned char klass[32]{},object[0x360]{},net[40]{},stringClass[32]{},name[64]{};
    U objectClass=reinterpret_cast<U>(klass),networkObject=reinterpret_cast<U>(net),network=777;
    std::uint32_t prefab=72949757;int grade=0;
    std::memcpy(image+0x1123e660,&objectClass,8);std::memcpy(object,&objectClass,8);std::memcpy(object+0x54,&prefab,4);std::memcpy(object+0x88,&networkObject,8);std::memcpy(object+0x358,&grade,4);std::memcpy(net+32,&network,8);
    const char typeName[]="String";U textType=reinterpret_cast<U>(typeName),textClass=reinterpret_cast<U>(stringClass);std::memcpy(stringClass+16,&textType,8);std::memcpy(name,&textClass,8);
    const wchar_t action[]=L"DoUpgradeToGrade";const std::int32_t length=16;std::memcpy(name+16,&length,4);std::memcpy(name+20,action,32);
    U receiver=reinterpret_cast<U>(object),actionObject=reinterpret_cast<U>(name);
    check(hooks[0].gate.create(reinterpret_cast<void*>(&original7),nullptr,nullptr,7));check(hooks[1].gate.create(reinterpret_cast<void*>(&original7),nullptr,nullptr,7));
    Request r;r.object=receiver;r.network=network;r.desired.numericPrefab=prefab;r.desired.prefab="assets/prefabs/building core/foundation/foundation.prefab";r.desired.grade=2;r.observed=r.desired;r.observed.grade=0;r.thread=GetCurrentThreadId();r.site=1;
    active=r;submitting=true;
    const auto count=forwarded7.load();
    observe<1>(receiver,0,0,actionObject,2,0,0);check(forwarded7==count+1&&forwarded);
    observe<1>(receiver,0,0,actionObject,3,0,0);check(forwarded7==count+1);
    observe<1>(receiver,0,0,actionObject,2,123,0);check(forwarded7==count+1);
    observe<1>(receiver,0,0,actionObject,2,0,999);check(forwarded7==count+1);
    active.site=0;observe<0>(receiver,actionObject,2,0,0,0,0);check(forwarded7==count+2);
    // A normal request remains unchanged, including metadata/skin arguments.
    submitting=false;observe<1>(receiver,0,0,actionObject,1,0,0x11223344);check(forwarded7==count+3&&seventh==0x11223344);
    check(slots[0].record.automatic&&slots[0].record.forwarded&&!slots[1].record.forwarded);
    preview::Match match;match.state=preview::State::NeedsUpgrade;match.observed=0;
    std::vector<blueprint::Piece> world{r.observed};std::vector<U> objects{receiver};const blueprint::Vec3 eye{1,1.6,0};
    check(select({r.desired},{match},eye,world,objects)==0);check(select({r.desired},{match},{10,10,10},world,objects)==-1);
    auto bad=match;bad.state=preview::State::Incorrect;check(select({r.desired},{bad},eye,world,objects)==-1);
    auto shifted=world;shifted[0].position.x+=1;check(select({r.desired},{match},eye,shifted,objects)==-1);
    world[0].grade=1;check(!confirmed(r,world,objects));world[0].grade=2;check(confirmed(r,world,objects));
    network=778;std::memcpy(net+32,&network,8);check(!confirmed(r,world,objects));network=777;std::memcpy(net+32,&network,8);
    waiting=0;waitingRequest=r;sentTick=GetTickCount64();result.store(0);enabled.store(true);
    update(true,false,-1,{}, {},world,eye,0,objects);check(waiting==-1&&!failedUntilRelease);
    result.store(-5);update(true,false,-1,{}, {},world,eye,0,objects);check(failedUntilRelease);
    update(false,false,-1,{}, {},world,eye,0,objects);check(!failedUntilRelease);
    // A hidden window tests the real queue/hold/reach/cancellation lifecycle.
    WNDCLASSW wc{};wc.lpfnWndProc=windowProcedure;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"SilentUpgradeP42Test";if(!RegisterClassW(&wc))return 7;
    window=CreateWindowW(wc.lpszClassName,L"",0,0,0,0,0,nullptr,nullptr,wc.hInstance,nullptr);if(!window)return 8;
    message=RegisterWindowMessageW(L"SilentUpgradeP42Test.Dispatch");bindingReady=false;directory=L".\\upgrade-regression-traces\\";CreateDirectoryW(directory.c_str(),nullptr);world[0].grade=0;
    drain(world,objects,GetTickCount64()+1);check(!bindingReady); // Ordinary traces cannot enable or rebind actions.
    bindingReady=true;bindingSite=1;bindingThread=GetCurrentThreadId(); // Queue lifecycle fixture, without a real native caller.
    nextTick=0;world[0].grade=0;
    update(true,true,0,{r.desired},{match},world,{10,10,10},1,objects);check(!queued.load());
    update(true,true,0,{r.desired},{match},world,eye,1,objects);check(queued.load()&&waiting==0&&pending.desired.grade==2&&pending.network==777);
    cancel();update(false,false,-1,{}, {},world,eye,0,objects);check(!queued.load()&&waiting==-1);
    // Held E cannot queue another piece until the previous grade is replicated
    // before another can start. The second target is a different network
    // object, so confirmation of the first cannot complete the second.
    alignas(8) unsigned char nextObject[0x360]{},nextNet[40]{};std::memcpy(nextObject,object,sizeof(object));
    U nextNetworkObject=reinterpret_cast<U>(nextNet),nextNetwork=888;std::memcpy(nextObject+0x88,&nextNetworkObject,8);std::memcpy(nextNet+32,&nextNetwork,8);
    auto nextPlan=r.desired;nextPlan.position.x=3;auto nextObserved=nextPlan;nextObserved.grade=0;
    preview::Match completeMatch;completeMatch.state=preview::State::Complete;completeMatch.observed=0;auto nextMatch=match;nextMatch.observed=1;
    std::vector<blueprint::Piece> speedPlans{r.desired,nextPlan},speedWorld{r.desired,nextObserved};
    std::vector<preview::Match> speedMatches{completeMatch,nextMatch};std::vector<U> speedObjects{receiver,reinterpret_cast<U>(nextObject)};
    waiting=0;waitingRequest=r;sentTick=GetTickCount64();result.store(0);const auto confirmationStart=GetTickCount64();
    update(true,false,-1,speedPlans,speedMatches,speedWorld,eye,1,speedObjects);
    check(waiting==-1&&!queued.load()&&nextTick>=confirmationStart&&nextTick<=GetTickCount64());
    nextTick=GetTickCount64()-1;update(true,true,1,speedPlans,speedMatches,speedWorld,eye,1,speedObjects);
    check(queued.load()&&waiting==1&&pending.object==reinterpret_cast<U>(nextObject)&&pending.network==888);
    update(true,true,1,speedPlans,speedMatches,speedWorld,eye,1,speedObjects);check(waiting==1&&queued.load());
    cancel();update(false,false,-1,{}, {},world,eye,0,objects);check(waiting==-1&&!queued.load());
    // Native eligibility refusal is unsent: only that index yields.
    waiting=1;result.store(-4);update(true,false,-1,speedPlans,speedMatches,speedWorld,eye,1,speedObjects);
    check(!failedUntilRelease&&waiting==-1&&retries.blocked(1,GetTickCount64())&&!retries.blocked(0,GetTickCount64()));
    check(select({nextPlan},{nextMatch},eye,speedWorld,speedObjects,1)==-1); // preferred subset retains its real index.
    retries.clear();
    // An unconfirmed submission yields, then needs both the cooldown and a
    // fresh client observation. Moving into reach resumes the same E hold.
    retry_settings::setConfirmation(10000);retry_settings::setCooldown(250);
    waiting=0;waitingRequest=r;sentTick=GetTickCount64()-3001;result.store(0);
    update(true,false,-1,{r.desired},{match},world,eye,1,objects);
    check(waiting==0&&!retries.blocked(0,GetTickCount64()));
    retry_settings::setConfirmation(500);sentTick=GetTickCount64()-501;
    update(true,false,-1,{r.desired},{match},world,eye,1,objects);
    check(waiting==-1&&!failedUntilRelease&&retries.blocked(0,GetTickCount64())&&!retries.blocked(1,GetTickCount64()));
    check(retries.until.at(0)-retries.freshAfter.at(0)==250);
    update(true,true,0,{r.desired},{match},world,eye,1,objects);check(!queued.load()&&waiting==-1);
    retries.until[0]=GetTickCount64()-1;
    check(select({r.desired},{match},eye,world,objects)==-1);
    update(true,true,0,{r.desired},{match},world,eye,1,objects);check(!queued.load()&&waiting==-1);
    retries.observe(retries.freshAfter.at(0)+1);
    check(select({r.desired},{match},{10,10,10},world,objects)==-1);
    update(true,true,0,{r.desired},{match},world,{10,10,10},1,objects);check(!queued.load()&&waiting==-1);
    // A full screen between an exterior player and every reachable surface
    // must still refuse selection/queueing, even when another face is tried.
    const blueprint::Vec3 blockedEye{3,1.6,0};auto occludedWorld=world;auto occludedObjects=objects;
    for(int y=-1;y<=0;++y)for(int z=-1;z<=1;++z){occludedWorld.push_back({building_piece::definitions[building_piece::Wall].path,2194854973,2,{2,y*3.,z*3.},{0,0,0,1}});occludedObjects.push_back(70000+occludedObjects.size()*8);}
    const int obstructed=select({r.desired},{match},blockedEye,occludedWorld,occludedObjects);check(obstructed==-1);
    update(true,true,obstructed,{r.desired},{match},occludedWorld,blockedEye,1,occludedObjects);check(!queued.load()&&waiting==-1);
    auto lateWorld=world;lateWorld[0].grade=r.desired.grade;const auto lateMatch=preview::match({r.desired},lateWorld);
    check(select({r.desired},lateMatch,eye,lateWorld,objects)==-1);
    update(true,true,0,{r.desired},lateMatch,lateWorld,eye,1,objects);check(!queued.load()&&waiting==-1);
    const int recovered=select({r.desired},{match},eye,world,objects);check(recovered==0);
    update(true,true,recovered,{r.desired},{match},world,eye,1,objects);check(queued.load()&&waiting==0&&pending.network==777);
    const auto retryQueued=queueTick;update(true,true,recovered,{r.desired},{match},world,eye,1,objects);check(waiting==0&&queueTick==retryQueued);
    cancel();update(false,false,-1,{}, {},world,eye,0,objects);check(!retries.blocked(0,GetTickCount64()));
    retry_settings::reset();
    // Execute the exact SHA-audited nested menu callback, with only its engine
    // dependencies replaced by controlled stubs. This verifies the stack ABI
    // against native machine code, including eligibility refusal and the real
    // sender call/observer path; no Rust process or engine function is used.
    auto* menuImage=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x11700000,MEM_RESERVE,PAGE_READWRITE));if(!menuImage)return 9;
    const U menuBase=reinterpret_cast<U>(menuImage);
    for(U page:{U(0x1cfd000),U(0x1ca6000),U(0x1c95000),U(0x3423000),U(0x5e96000),U(0x7049000),U(0x1111d000),U(0x1123e000),U(0x1166c000)})
        if(!VirtualAlloc(menuImage+page,4096,MEM_COMMIT,PAGE_READWRITE))return 10;
    std::memcpy(menuImage+specs[8].entry,specs[8].body,specs[8].size);
    auto jump=[&](U rva,void* target){menuImage[rva]=0x48;menuImage[rva+1]=0xb8;std::memcpy(menuImage+rva+2,&target,8);menuImage[rva+10]=0xff;menuImage[rva+11]=0xe0;};
    jump(0x1ca60c0,reinterpret_cast<void*>(&menuEligibility));jump(0x1c95eb0,reinterpret_cast<void*>(&menuBlocked));jump(0x34239c0,reinterpret_cast<void*>(&menuCooldown));jump(0x5e96870,reinterpret_cast<void*>(&menuDecode));jump(0x7049ee0,reinterpret_cast<void*>(&menuSender));
    menuImage[0x1166c61d]=1;std::memcpy(menuImage+0x1123e660,&objectClass,8);menuAction=actionObject;
    for(U page:{U(0x1cfd000),U(0x1ca6000),U(0x1c95000),U(0x3423000),U(0x5e96000),U(0x7049000)}){DWORD old=0;if(!VirtualProtect(menuImage+page,4096,PAGE_EXECUTE_READ,&old))return 11;}
    FlushInstructionCache(GetCurrentProcess(),menuImage+specs[8].entry,specs[8].size);
    base=menuBase;r.site=8;r.local=0x12345678;r.desired.grade=1;world[0].grade=0;
    const auto coldCount=sequence.load();
    check(!bindVerifiedCaller()); // No owned sender hook: initialization refuses.
    check(hooks[8].install(base,specs[8].hook,reinterpret_cast<void*>(&observe<8>),7));
    // Bind before any ordinary upgrade. The current window supplies the game
    // thread, and the complete copied native caller supplies the fixed ABI.
    check(bindVerifiedCaller()&&bindingReady&&bindingSite==8&&bindingThread==GetCurrentThreadId());
    HWND validWindow=window;window=nullptr;check(!bindVerifiedCaller());window=validWindow;
    DWORD protection=0;check(VirtualProtect(menuImage+0x1cfd000,4096,PAGE_EXECUTE_READWRITE,&protection)!=0);
    menuImage[specs[8].entry]^=1;check(!bindVerifiedCaller());menuImage[specs[8].entry]^=1;
    DWORD ignored=0;check(VirtualProtect(menuImage+0x1cfd000,4096,protection,&ignored)!=0);
    FlushInstructionCache(GetCurrentProcess(),menuImage+specs[8].entry,specs[8].size);
    check(bindVerifiedCaller());nextTick=0;result.store(0);waiting=-1;
    update(true,true,0,{r.desired},{match},world,eye,r.local,objects);
    check(queued.load()&&waiting==0&&pending.site==8&&pending.thread==GetCurrentThreadId()&&sequence.load()==coldCount);
    cancel();update(false,false,-1,{}, {},world,eye,0,objects);check(!queued.load()&&waiting==-1);
    const auto beforeCount=sequence.load();submitting=false;menuAllowed=false;
    callNative(base+specs[8].entry,true,r);check(menuSends==0&&sequence.load()==beforeCount);
    check(menuInputs[0]==receiver&&menuInputs[1]==1&&menuInputs[2]==0&&menuInputs[3]==r.local&&menuInputs[4]==0);
    menuAllowed=true;callNative(base+specs[8].entry,true,r);check(menuSends==1&&sequence.load()==beforeCount+1);
    menuReject=true;callNative(base+specs[8].entry,true,r);check(menuSends==1);menuReject=false;
    drain(world,objects,GetTickCount64()+1);check(bindingReady&&bindingSite==8);
    world[0].grade=1;drain(world,objects,GetTickCount64()+1);check(bindingReady&&bindingSite==8);
    r.desired.grade=2;active=r;forwarded=false;submitting=true;callNative(base+specs[8].entry,true,r);
    check(menuSends==2&&forwarded&&menuInputs[1]==2&&slots[beforeCount+1].record.automatic&&slots[beforeCount+1].record.grade==2);
    active.desired.grade=3;callNative(base+specs[8].entry,true,r);check(menuSends==2&&result.load()==-5);
    submitting=false;
    // Unknown action names remain ordinary diagnostics and cannot change the
    // verified binding, even if another block's grade changes afterward.
    const wchar_t unknown[]=L"UnrecognizedRPC!";std::memcpy(name+20,unknown,32);
    const auto knownCount=sequence.load();callNative(base+specs[8].entry,true,r);
    check(menuSends==3&&sequence.load()==knownCount&&unknownSlots[8].ready.load()&&observerHits[8].load()==4);
    drain(world,objects,GetTickCount64()+1);check(bindingReady&&bindingSite==8);
    std::memcpy(name+20,action,32);active=r;submitting=true;
    construction_controls::setOpen(true);callNative(base+specs[8].entry,true,r);check(menuSends==3&&result.load()==-5);
    submitting=false;callNative(base+specs[8].entry,true,r);check(menuSends==4); // Ordinary requests remain untouched.
    construction_controls::setOpen(false);
    stop();VirtualFree(menuImage,0,MEM_RELEASE);
    DestroyWindow(window);UnregisterClassW(wc.lpszClassName,wc.hInstance);stop();VirtualFree(image,0,MEM_RELEASE);
    std::cout<<"Silent upgrade: enclosed triangle top refusal/exposed model-side selection across grades and rotations, true obstruction/range/grade/pose rejection, held-E retry, replication and native code/identity/ABI fences: failures="<<errors<<"\n";
    return errors?1:0;
}
