#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
#include <limits>
static blueprint::Vec3 currentEye{1,1.6,0};
static bool movingReader(camera_candidate::Frame& f){f.position=currentEye;return true;}
int main(){
    unsigned failures=0;auto check=[&](bool v){failures+=!v;};
    // The action pose reader succeeds with an invalid/changing lens because
    // it reads only the identity-checked transform path, not a projection.
    auto* unity=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x221E000,MEM_RESERVE,PAGE_READWRITE));if(!unity)return 2;
    if(!VirtualAlloc(unity+0x20FC000,4096,MEM_COMMIT,PAGE_READWRITE))return 3;
    const std::uint32_t first=20,length=1;std::memcpy(unity+0x20FCBC0,&first,4);std::memcpy(unity+0x20FCBC4,&length,4);
    alignas(8) unsigned char native[0x600]{},owner[0x50]{},transform[0x50]{},hierarchy[0x40]{};
    const U ownerPtr=reinterpret_cast<U>(owner),transformPtr=reinterpret_cast<U>(transform),hierarchyPtr=reinterpret_cast<U>(hierarchy);camera_candidate::Component component;component.type=20;component.value=transformPtr;
    U componentPtr=reinterpret_cast<U>(&component),count=1;std::memcpy(native+0x20,&ownerPtr,8);std::memcpy(owner+0x20,&componentPtr,8);std::memcpy(owner+0x30,&count,8);
    capture_test::Access access{};access.hierarchy=hierarchyPtr;access.index=0;std::memcpy(transform+0x28,&access,sizeof(access));
    capture_test::Trs trs{};trs.rotation[3]=1;for(unsigned i=0;i<3;++i)trs.scale[i]=1;std::int32_t parent=-1;
    U trsPtr=reinterpret_cast<U>(&trs),parentPtr=reinterpret_cast<U>(&parent);std::memcpy(hierarchy+0x18,&trsPtr,8);std::memcpy(hierarchy+0x20,&parentPtr,8);
    const float invalidFov=std::numeric_limits<float>::quiet_NaN();std::memcpy(native+0x170,&invalidFov,4);
    camera_candidate::Frame frame;frame.native=reinterpret_cast<U>(native);std::string error;
    for(float x:{0.0f,0.2f,0.5f,1.0f}){trs.position[0]=x;trs.position[1]=1.6f;check(camera_candidate::inputPosition(reinterpret_cast<U>(unity),frame,error));check(std::abs(frame.position.x-x)<1e-6);}
    action_origin::testReader=movingReader;blueprint::Vec3 eye;
    check(action_origin::position(eye)&&preview::distance(eye,currentEye)<1e-7);currentEye.x=2;check(action_origin::position(eye)&&eye.x==2);
    blueprint::Piece foundation;foundation.prefab=building_piece::definitions[0].path;foundation.numericPrefab=72949757;foundation.position={};foundation.grade=2;
    const auto before=silent_foundation::makeTarget(foundation,{1,1.6,0},{{},0,true}),after=silent_foundation::makeTarget(foundation,currentEye,{{},0,true});
    check(before.rayOrigin.x==1&&after.rayOrigin.x==2&&!silent_foundation::closeVec(before.rayDirection,after.rayDirection));
    const auto& mesh=*model_mesh::find(foundation);const auto furthest=*std::max_element(mesh.vertices.begin(),mesh.vertices.end(),[](auto a,auto b){return a.x<b.x;});
    check(silent_upgrade::inReach(foundation,{furthest.x+2.999999,furthest.y,furthest.z}));check(!silent_upgrade::inReach(foundation,{furthest.x+3.001,furthest.y,furthest.z}));
    silent_upgrade::enabled.store(true);silent_upgrade::result.store(-4);silent_upgrade::waiting=0;silent_upgrade::failedUntilRelease=false;
    silent_upgrade::update(true,false,-1,{}, {},{}, {},0,{});check(silent_upgrade::waiting==-1&&!silent_upgrade::failedUntilRelease&&silent_upgrade::retries.blocked(0,GetTickCount64())&&!silent_upgrade::retries.blocked(1,GetTickCount64()));
    action_origin::testReader=nullptr;VirtualFree(unity,0,MEM_RELEASE);
    std::cout<<"Moving pose with invalid lens, fresh dispatch-origin sampling and ray rebuilding, 3m upgrade boundary, unsent native eligibility retry without E release: failures="<<failures<<"\n";return failures?1:0;
}
