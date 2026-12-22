#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include "socket_fixture.generated.h"
#include "triangle_socket_fixture.generated.h"
#include <iostream>
#include <source_location>
int main(){
    unsigned failures=0;const auto check=[&](bool ok,std::source_location at=std::source_location::current()){if(!ok){++failures;std::cout<<"FAIL line="<<at.line()<<"\n";}};
    const auto project=base_project::read(L"staged-repro.base.json").project;
    stage_placement::Selection stage;stage.load(project);check(stage.overview&&stage.index==project.stages.size()-1);
    check(project.stages[stage.index].blueprint.pieces.size()==91);
    check(!stage.confirm(false)&&stage.overview&&stage.index==1);
    const preview::Placement anchor{{-56.154190,5.405190,-74.369913},preview::yaw(79)};const auto before=anchor;
    check(stage.confirm(true)&&!stage.overview&&stage.index==0);check(project.stages[stage.index].blueprint.pieces.size()==29);
    check(preview::distance(anchor.position,before.position)==0&&preview::angle(anchor.rotation,before.rotation)<1e-6);
    stage.index=1;check(!stage.confirm(true)&&stage.index==1);check(!stage.confirm(false)&&stage.index==1);
    stage.load(project);check(stage.overview&&stage.index==1);stage.clear();check(!stage.overview&&stage.index==0);
    base_project::Project one{"Single",{project.stages[0]}};stage.load(one);check(!stage.overview&&stage.index==0&&!stage.confirm(true));
    auto catalog=liveFixture();addTriangleFixture(catalog);catalog.definitions[3234260181]=65536;
    const auto plans=preview::world(project.stages.back().blueprint,{});
    const auto starterWorld=preview::world(project.stages.front().blueprint,{});std::vector<U> starterIds(starterWorld.size());for(std::size_t i=0;i<starterIds.size();++i)starterIds[i]=90000+i*8;
    std::vector<blueprint::Piece> squares;std::vector<U> ids;for(const auto& p:plans)if(preview::role(p.prefab)==building_piece::Foundation){squares.push_back(p);ids.push_back(80000+ids.size()*8);}
    unsigned repaired=0;
    for(std::size_t i=0;i<plans.size();++i)if(preview::role(plans[i].prefab)==building_piece::TriangleFoundation){
        auto joins=socket_catalog::attachments(plans[i],squares,ids,catalog);unsigned reachable=0,clear=0,foot=0,starterReach=0;
        for(int a=0;a<24;++a){const double t=a*3.14159265358979323846/12;const auto eye=blueprint::add(plans[i].position,{3*std::cos(t),1.6,3*std::sin(t)});foot+=placement_preflight::foundationClearOfPlayer(plans[i],eye);clear+=placement_preflight::clear(eye,plans[i].position,squares);reachable+=socket_catalog::reachableDistance(plans[i],eye,squares,ids,catalog)>=0;}
        unsigned oldReach=0;const auto liveJoins=socket_catalog::attachments(plans[i],starterWorld,starterIds,catalog);
        for(int a=0;a<24;++a){const double t=a*3.14159265358979323846/12;const auto eye=blueprint::add(plans[i].position,{3*std::cos(t),1.6,3*std::sin(t)});starterReach+=socket_catalog::reachableDistance(plans[i],eye,starterWorld,starterIds,catalog)>=0;
            bool old=false;for(const auto& join:liveJoins){const auto support=static_cast<std::size_t>(std::find(starterIds.begin(),starterIds.end(),join.entity)-starterIds.begin());old|=socket_catalog::inReach(eye,join.point)&&placement_preflight::foundationClearOfPlayer(plans[i],eye)&&placement_preflight::clear(eye,join.point,starterWorld,support);}oldReach+=old;
        }
        const auto prior=preview::match({plans[i]},starterWorld);
        if(prior[0].state==preview::State::Missing){check(oldReach==0&&starterReach>0&&!liveJoins.empty());++repaired;}
        std::cout<<"Triangle index="<<i<<" old_root_rays="<<oldReach<<" visible_surface_rays="<<starterReach<<"\n";
    }
    check(repaired==6);
    // A native attachment stays at its genuine socket and inside the old4m
    // reach. A visible point cannot extend socket reach through a wall.
    const auto& triangle=plans[4];const auto joins=socket_catalog::attachments(triangle,starterWorld,starterIds,catalog);check(!joins.empty());
    bool queuedSurface=false;
    for(int a=0;a<24&&!queuedSurface;++a){const double t=a*3.14159265358979323846/12;const auto eye=blueprint::add(triangle.position,{3*std::cos(t),1.6,3*std::sin(t)});if(socket_catalog::reachableDistance(triangle,eye,starterWorld,starterIds,catalog)<0)continue;
        auto& native=silent_foundation::catalog;native=catalog;silent_foundation::enabled.store(true);silent_foundation::useProfileGeometry(true);silent_foundation::bootstrap.thread=GetCurrentThreadId();
        HWND window=CreateWindowExW(0,L"STATIC",L"Triangle queue test",WS_POPUP,0,0,10,10,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);check(window!=nullptr);silent_foundation::window=window;silent_foundation::messageId=WM_APP+19;
        silent_foundation::update(true,true,0,{triangle},{{preview::State::Missing,-1}},starterWorld,eye,65536,starterIds);
        check(silent_foundation::queued.load());for(const auto& candidate:silent_foundation::pending.attachments){check(candidate.surfaceRay&&placement_preflight::triangleSurfacePoint(triangle,candidate.rayPoint));check(preview::distance(candidate.rayPoint,candidate.point)>.1);check(socket_catalog::inReach(eye,candidate.point));queuedSurface=true;}
        silent_foundation::cancel();silent_foundation::waiting=-1;silent_foundation::result.store(0);silent_foundation::pressUsed=false;silent_foundation::window=nullptr;DestroyWindow(window);
    }
    check(queuedSurface);check(socket_catalog::reachableDistance(triangle,blueprint::add(triangle.position,{8,1.6,0}),starterWorld,starterIds,catalog)<0);
    blueprint::Vec3 aim;check(!placement_preflight::triangleSurfacePoint(triangle,triangle.position));check(!placement_preflight::triangleSurfacePoint(triangle,blueprint::add(triangle.position,{20,.05,20})));
    auto blocker=triangle;blocker.prefab=building_piece::definitions[1].path;blocker.numericPrefab=2194854973;blocker.position=blueprint::add(triangle.position,blueprint::rotate(triangle.rotation,{1.7,0,.866025404}));
    const auto blockedEye=blueprint::add(triangle.position,blueprint::rotate(triangle.rotation,{3.5,1.6,.866025404}));
    check(!placement_preflight::attachmentRay(triangle,blockedEye,triangle.position,{blocker},static_cast<std::size_t>(-1),aim));
    auto wall=starterWorld[0];wall.prefab=building_piece::definitions[1].path;wall.numericPrefab=2194854973;wall.position=triangle.position;wall.rotation=triangle.rotation;
    const auto eye=blueprint::add(wall.position,blueprint::rotate(wall.rotation,{2,1.6,0}));check(!placement_preflight::attachmentRay(wall,eye,wall.position,{wall},static_cast<std::size_t>(-1),aim));
    silent_foundation::NativePlacement wrong{};wrong.position[0]=static_cast<float>(triangle.position.x+1);wrong.position[1]=static_cast<float>(triangle.position.y);wrong.position[2]=static_cast<float>(triangle.position.z);wrong.rotation[3]=1;check(!silent_foundation::poseMatches(wrong,triangle));
    std::cout<<"Final-stage positioning, one-time Starter handoff, unchanged anchor, six actual expansion triangle root-wall regressions, surface-ray worker queue, reach and pose fences: failures="<<failures<<"\n";return failures?1:0;
}
