#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include "socket_fixture.generated.h"
#include "triangle_socket_fixture.generated.h"
#include <iostream>
#include <source_location>
int main() {
    unsigned errors=0;auto check=[&](bool ok,std::source_location at=std::source_location::current()){if(!ok){++errors;std::cout<<"FAIL line="<<at.line()<<"\n";}};
    // A valid decoy in slot 75 must not satisfy the normal slot-101 binding.
    alignas(8) unsigned char methodClass[0x900]{};U fn=0,metadata=0;
    const U testBase=0x180000000ULL,active=testBase+silent_foundation::socketPlacementRva,decoy=testBase+0x3e49810,method=reinterpret_cast<U>(methodClass);
    std::memcpy(methodClass+0x138+75*16,&decoy,8);std::memcpy(methodClass+0x138+75*16+8,&method,8);
    check(!silent_foundation::socketBinding(testBase,method,fn,metadata));
    std::memcpy(methodClass+0x138+101*16,&active,8);std::memcpy(methodClass+0x138+101*16+8,&method,8);
    check(silent_foundation::socketBinding(testBase,method,fn,metadata)&&fn==active&&metadata==method);
    std::memcpy(methodClass+0x138+101*16,&decoy,8);check(!silent_foundation::socketBinding(testBase,method,fn,metadata));
    auto fixture=liveFixture();auto b=preview_app::file(L"input.blueprint.json");auto plans=preview::world(b,{});
    {
        auto joinedFixture=fixture;addTriangleFixture(joinedFixture);
        const auto design=preview_app::file(L"triangle-repro.blueprint.json");
        const auto reproduction=preview::world(design,{{-97.250566,5.305189,-54.911173},preview::yaw(0)});
        const auto& square=reproduction[0];const auto& triangle=reproduction[20];
        auto joins=socket_catalog::attachments(triangle,{square},{80000},joinedFixture);
        check(joins.size()==1);
        if(!joins.empty()){
            check(joins[0].female.name=="foundation/sockets/foundation-mid/4");
            check(joins[0].female.male&&joins[0].female.female&&joins[0].female.maleDummy&&!joins[0].female.femaleDummy);
            check(joins[0].male.male&&!joins[0].male.maleDummy&&joins[0].male.female);
            check(joins[0].male.name=="foundation.triangle/sockets/foundation-mid/1");
        }
        // Reproduce the P38 filter on this actual-data fixture: it must remove
        // every join that exists in the user's design, rather than merely
        // passing another synthetic female-only test.
        auto old=joinedFixture;for(auto& s:old.sockets[square.numericPrefab])if(s.male)s.female=0;
        check(socket_catalog::attachments(triangle,{square},{80000},old).empty());
        auto invalid=joinedFixture;for(auto& s:invalid.sockets[square.numericPrefab])s.femaleDummy=1;
        check(socket_catalog::attachments(triangle,{square},{80000},invalid).empty());
        invalid=joinedFixture;for(auto& s:invalid.sockets[triangle.numericPrefab])s.maleDummy=1;
        check(socket_catalog::attachments(triangle,{square},{80000},invalid).empty());
        invalid=joinedFixture;for(auto& s:invalid.sockets[triangle.numericPrefab])s.group=1;
        check(socket_catalog::attachments(triangle,{square},{80000},invalid).empty());
        check(socket_catalog::attachments(triangle,{}, {},joinedFixture).empty());
        // Receivers may also be dual-role without maleDummy, and rotations of
        // the whole blueprint must not change the valid join identity.
        auto squareNeighbor=square;squareNeighbor.position.z+=3;
        check(!socket_catalog::attachments(squareNeighbor,{square},{80000},joinedFixture).empty());
        for(double degrees:{37.0,90.0,173.0}) {
            const auto q=preview::yaw(degrees);auto parent=square,child=triangle;
            parent.position=blueprint::rotate(q,parent.position);parent.rotation=blueprint::multiply(q,parent.rotation);
            child.position=blueprint::rotate(q,child.position);child.rotation=blueprint::multiply(q,child.rotation);
            check(socket_catalog::attachments(child,{parent},{80000},joinedFixture).size()==1);
        }
        std::cout<<"Captured square receiver flags +18 client triangle sockets + exact user blueprint: joins="<<joins.size()<<"; old filter=0; dummy/group negatives checked\n";
    }
    std::vector<blueprint::Piece> foundations,walls;std::vector<U> ids;
    for(const auto& p:plans)if(preview::role(p.prefab)==0){foundations.push_back(p);ids.push_back(65536+ids.size()*8);}
    check(foundations.size()==4);
    unsigned wallCases=0,roofCases=0;
    for(const auto& p:plans)if(preview::role(p.prefab)==1||preview::role(p.prefab)==2){
        const auto a=socket_catalog::attachments(p,foundations,ids,fixture);check(!a.empty());
        for(const auto& entry:a){check(entry.female.type==5&&entry.male.type==5&&entry.female.female&&!entry.female.femaleDummy&&entry.entity!=0);}
        walls.push_back(p);++wallCases;
    }
    check(wallCases==8);
    auto supports=foundations;supports.insert(supports.end(),walls.begin(),walls.end());std::vector<U> supportIds(supports.size());for(std::size_t i=0;i<supportIds.size();++i)supportIds[i]=70000+i*8;
    for(const auto& p:plans)if(preview::role(p.prefab)==3){
        check(socket_catalog::attachments(p,foundations,ids,fixture).empty());
        const auto a=socket_catalog::attachments(p,supports,supportIds,fixture);check(!a.empty());
        for(const auto& entry:a)check(entry.female.type==2&&entry.male.type==2&&!entry.male.maleDummy);
        auto shifted=p;shifted.position.y+=0.2;check(socket_catalog::attachments(shifted,supports,supportIds,fixture).empty());++roofCases;
    }
    check(roofCases==4);
    // Rotate the entire structure to prove sockets follow the common blueprint
    // transform rather than an axis-aligned adjacency guess.
    for(double degrees:{37.0,90.0,173.0}){
        auto turnedPlans=plans,turnedWorld=supports;const auto q=preview::yaw(degrees);
        for(auto& p:turnedPlans){p.position=blueprint::rotate(q,p.position);p.rotation=blueprint::multiply(q,p.rotation);}
        for(auto& p:turnedWorld){p.position=blueprint::rotate(q,p.position);p.rotation=blueprint::multiply(q,p.rotation);}
        for(const auto& p:turnedPlans)if(preview::role(p.prefab)>0)check(!socket_catalog::attachments(p,turnedWorld,supportIds,fixture).empty());
    }
    std::vector<preview::Match> states(plans.size());const auto eye=blueprint::add(b.footprintCenter,{0,1.6,0});
    auto selected=socket_catalog::select(plans,states,eye,{}, {},fixture);check(selected==-1); // body overlaps all four tiles at their common corner.
    selected=socket_catalog::select(plans,states,blueprint::add(eye,{-4,0,0}),{}, {},fixture);check(selected>=0&&preview::role(plans[selected].prefab)==0);
    for(std::size_t i=0;i<plans.size();++i)if(preview::role(plans[i].prefab)==0)states[i].state=preview::State::NeedsUpgrade;
    selected=socket_catalog::select(plans,states,eye,foundations,ids,fixture);check(selected>=0&&(preview::role(plans[selected].prefab)==1||preview::role(plans[selected].prefab)==2));
    for(std::size_t i=0;i<plans.size();++i)if(preview::role(plans[i].prefab)<3)states[i].state=preview::State::NeedsUpgrade;
    selected=socket_catalog::select(plans,states,eye,supports,supportIds,fixture);check(selected>=0&&preview::role(plans[selected].prefab)==3);
    check(socket_catalog::select(plans,states,eye,foundations,ids,fixture)==-1);
    check(socket_catalog::select(plans,states,{1000,1000,1000},supports,supportIds,fixture)==-1);
    // Wall-centre reach used to disagree with dispatch's bottom socket reach.
    // Keep E down and move across that boundary: it becomes selectable without
    // creating a fresh key edge or requiring another foundation/anchor.
    const auto reachWall=walls[0];
    const auto farEye=blueprint::add(reachWall.position,{3.8,1.6,0});
    auto wallCentre=reachWall.position;wallCentre.y+=1.5;
    check(preview::distance(farEye,wallCentre)<4);
    const auto nearEye=blueprint::add(reachWall.position,{3.4,1.6,0});
    std::vector<preview::Match> missingWall(1);
    check(socket_catalog::reachableDistance(reachWall,farEye,foundations,ids,fixture)<0);
    check(socket_catalog::select({reachWall},missingWall,farEye,foundations,ids,fixture)==-1);
    check(socket_catalog::select({reachWall},missingWall,nearEye,foundations,ids,fixture)==0);
    check(!socket_catalog::inReach({0,0,0},{4.001,0,0})&&socket_catalog::inReach({0,0,0},{4,0,0}));
    // The native result must match position and wall soft-side orientation.
    auto wall=walls[0];silent_foundation::NativePlacement native{};
    native.position[0]=static_cast<float>(wall.position.x);native.position[1]=static_cast<float>(wall.position.y);native.position[2]=static_cast<float>(wall.position.z);
    native.rotation[0]=static_cast<float>(wall.rotation.x);native.rotation[1]=static_cast<float>(wall.rotation.y);native.rotation[2]=static_cast<float>(wall.rotation.z);native.rotation[3]=static_cast<float>(wall.rotation.w);
    check(silent_foundation::poseMatches(native,wall));check(!silent_foundation::poseMatches({},wall));native.position[0]+=0.2f;check(!silent_foundation::poseMatches(native,wall));native.position[0]-=0.2f;
    const auto flipped=blueprint::multiply(wall.rotation,preview::yaw(180));native.rotation[1]=static_cast<float>(flipped.y);native.rotation[3]=static_cast<float>(flipped.w);check(!silent_foundation::poseMatches(native,wall));
    using namespace silent_foundation;
    Target world;world.onTerrain=0;world.position={11,4,13};world.rayOrigin={10,2,10};world.rayDirection={0,0,1};world.normal={0,0,0};world.rotation={0,180,0};
    auto parent=foundations[0];parent.position={10,1,10};parent.rotation=preview::yaw(90);const auto local=relativePayload(world,parent);
    check(closeVec(local.position,{-3,3,1})&&closeVec(local.rayOrigin,{0,1,0})&&closeVec(local.rayDirection,{-1,0,0})&&closeVec(local.rotation,world.rotation));
    unsigned char raw[144]{};U klass=123,network=456;std::uint32_t prefab=2194854973,socket=789;
    std::memcpy(raw,&klass,8);std::memcpy(raw+20,&local.rotation,12);std::memcpy(raw+48,&local.rayOrigin,12);std::memcpy(raw+60,&local.rayDirection,12);std::memcpy(raw+104,&local.position,12);std::memcpy(raw+120,&local.normal,12);std::memcpy(raw+76,&socket,4);std::memcpy(raw+116,&prefab,4);std::memcpy(raw+136,&network,8);
    check(payloadMatches(raw,local,klass,prefab,network,socket));check(!payloadMatches(raw,local,klass,prefab,network+1,socket));check(!payloadMatches(raw,local,klass,prefab+1,network,socket));check(!payloadMatches(raw,local,klass,prefab,network,socket+1));
    // Clear unrelated normal-preview snapping without touching an attached
    // wall/roof's actual parent/socket ID, relative ray or soft-side rotation.
    for(auto requested:{2194854973u,803699375u,916411076u}) {
        std::memcpy(raw+116,&requested,4);raw[72]=1;std::memset(raw+80,0x7F,24);
        check(independentPayload(raw,local,klass,requested,network,socket)&&raw[72]==0);
        check(payloadMatches(raw,local,klass,requested,network,socket));
        for(unsigned i=80;i<104;++i)check(raw[i]==0);
        raw[72]=1;raw[76]^=1;const auto wrong=word<std::uint32_t>(raw,76);
        check(!independentPayload(raw,local,klass,requested,network,socket)&&raw[72]==1&&word<std::uint32_t>(raw,76)==wrong);
        raw[76]^=1;
    }
    // Confirmation unlocks the next request; blocked/unconfirmed requests do not.
    waiting=0;waitingPiece=wall;sentTick=GetTickCount64();queueTick=sentTick;pressUsed=true;result.store(0);enabled.store(true);
    update(true,false,-1,{}, {},{wall},eye,0);check(waiting==-1&&!pressUsed&&!failedUntilRelease);
    result.store(-11);update(true,false,-1,{}, {},{},eye,0);check(failedUntilRelease);
    update(false,false,-1,{}, {},{},eye,0);check(!failedUntilRelease&&!pressUsed);
    pressUsed=true;waiting=1;result.store(-13);
    update(true,false,-1,{}, {},{},eye,0);check(!failedUntilRelease&&!pressUsed&&waiting==-1);
    pressUsed=true;waiting=1;result.store(-2);
    update(true,false,-1,{}, {},{},eye,0);check(!failedUntilRelease&&!pressUsed&&waiting==-1);
    // A temporarily holstered building plan is an unsent eligibility wait.
    // Keep holding the action key; after re-equipping, retry is permitted.
    pressUsed=true;waiting=1;result.store(-7);
    update(true,false,-1,{}, {},{},eye,0);check(!failedUntilRelease&&!pressUsed&&waiting==-1&&retries.blocked(1,GetTickCount64())&&equipmentWait);
    retries.until[1]=GetTickCount64()-1;check(!retries.blocked(1,GetTickCount64()));
    // A submitted wall that received no confirmation can become selectable
    // again without E release, but never from elapsed time or reach alone.
    retries.clear();waiting=0;waitingPiece=reachWall;sentTick=GetTickCount64()-3001;pressUsed=true;result.store(0);
    update(true,false,-1,{reachWall},missingWall,foundations,farEye,0,ids);
    check(waiting==-1&&!failedUntilRelease&&!pressUsed);
    retries.until[0]=GetTickCount64()-1;
    check(socket_catalog::select({reachWall},missingWall,nearEye,foundations,ids,fixture,&retries)==-1);
    retries.observe(retries.freshAfter.at(0)+1);
    check(socket_catalog::select({reachWall},missingWall,farEye,foundations,ids,fixture,&retries)==-1);
    check(socket_catalog::select({reachWall},missingWall,nearEye,foundations,ids,fixture,&retries)==0);
    update(false,false,-1,{}, {},{},eye,0);
    std::cout<<"Live socket fixture: walls="<<wallCases<<" flat-roof="<<roofCases<<"; transformed support, ordering, native-pose rejection, relative RPC, confirmation scheduling: failures="<<errors<<"\n";
    return errors?1:0;
}
