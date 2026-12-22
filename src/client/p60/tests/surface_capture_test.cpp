#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include "socket_fixture.generated.h"
#include <iostream>
#include <source_location>
int main(){
    unsigned failures=0;const auto check=[&](bool ok,std::source_location at=std::source_location::current()){if(!ok){++failures;std::cout<<"FAIL line="<<at.line()<<'\n';}};
    const auto rejected=[&](auto call){try{call();return false;}catch(const std::exception&){return true;}};
    const auto began=std::chrono::steady_clock::now();
    for(int role=0;role<20;++role){
        blueprint::Piece p{building_piece::definitions[role].path,static_cast<std::uint32_t>(50000+role),0,{}, {0,0,0,1}};
        socket_catalog::knownRoles[p.numericPrefab]=role;
        const auto center=silent_upgrade::point(p);const auto& mesh=model_mesh::all()[role*5];
        const blueprint::Vec3 eye{mesh.high.x+1,center.y,0};
        blueprint::Piece pillar{building_piece::definitions[building_piece::WallFrame].path,919059809,2,{eye.x/2,center.y-1.5,-1.425},{0,0,0,1}};
        const std::vector<blueprint::Piece> world{p,pillar};
        check(!placement_preflight::clear(eye,center,world,0));
        blueprint::Vec3 aim;check(silent_upgrade::surfaceTarget(p,eye,world,0,aim)&&preview::distance(eye,aim)<=3&&placement_preflight::clear(eye,aim,world,0));
        auto desired=p;desired.grade=2;
        check(silent_upgrade::select({desired},{{preview::State::NeedsUpgrade,0}},eye,world,{70000,70008})==0);
        check(placement_preflight::attachmentRay(desired,eye,center,{pillar},static_cast<std::size_t>(-1),aim));
        check(placement_preflight::clear(eye,aim,{pillar}));
        if(role!=building_piece::TriangleFoundation)check(upgrade_surface::onModel(p,aim));
        // A full screen still blocks alternate faces; no obstacle is skipped.
        std::vector<blueprint::Piece> screen{p};
        for(int y=-1;y<=1;++y)for(int z=-1;z<=1;++z)screen.push_back({building_piece::definitions[building_piece::Wall].path,2194854973,2,{eye.x-.4,center.y-1.5+y*3.,z*3.},{0,0,0,1}});
        check(!silent_upgrade::surfaceTarget(p,eye,screen,0,aim));
        for(int grade=0;grade<5;++grade){
            p.grade=grade;std::vector<blueprint::Vec3> points;upgrade_surface::appendSurfaces(points,p,eye,3);check(!points.empty());
            const auto stride=(std::max)(std::size_t(1),points.size()/12);
            for(std::size_t n=0;n<points.size();n+=stride)check(upgrade_surface::onModel(p,points[n])&&preview::distance(eye,points[n])<=3);
        }
    }
    std::cout<<"All 20 roles/five grades: alternate upgrade and attachment surfaces, actual mesh membership, full-screen rejection; elapsed_ms="<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count()<<'\n';
    auto catalog=liveFixture();for(unsigned i=0;i<20;++i)catalog.definitions[1000+i]=65536+i*8;
    const blueprint::Piece foundation{building_piece::definitions[0].path,72949757,2,{}, {0,0,0,1}};
    const blueprint::Piece wall{building_piece::definitions[1].path,2194854973,2,{0,0,1.5},preview::yaw(90)};
    const blueprint::Piece floor{building_piece::definitions[3].path,916411076,2,{0,3,0},{0,0,0,1}};
    std::vector<blueprint::Piece> world{foundation,wall,floor};
    for(auto p:{foundation,wall,floor}){p.position=blueprint::add(p.position,{.2,.2,.2});world.push_back(p);}
    for(int n=1;n<=3;++n){auto p=foundation;p.position={.2+n*3,.2,.2};world.push_back(p);}
    auto unrelated=foundation;unrelated.position={0,0,3.8};world.push_back(unrelated);
    std::vector<U> ids;for(std::size_t n=0;n<world.size();++n)ids.push_back(70000+n*8);
    const blueprint::Vec3 eye{-1,1.6,-1};
    const auto choose=[&](bool nearby,double gap=.35,double radius=4){return extraction_preview::select(world,ids,eye,catalog,true,radius,nullptr,0,{}, {},nearby,gap);};
    const auto strict=choose(false);check(strict.pieces->size()==3&&strict.sections==1);
    const auto joined=choose(true);check(joined.pieces->size()==9&&joined.sections==2&&joined.nearby);
    check(socket_catalog::attachments(world[3],{foundation},{ids[0]},catalog).empty());
    const auto* tc=deployable_catalog::find("assets/prefabs/deployable/tool cupboard/cupboard.tool.deployed.prefab");check(tc!=nullptr);
    if(tc){
        const std::vector<blueprint::Piece> deployables{{tc->path,tc->prefabId,-1,{-1,0,-1},{0,0,0,1}},{tc->path,tc->prefabId,-1,{.8,.2,.8},{0,0,0,1}}};
        const std::vector<U> deployableIds{80000,80008};
        const auto all=extraction_preview::select(world,ids,eye,catalog,true,4,nullptr,0,deployables,deployableIds,true,.35);
        check(all.deployables->size()==2);extraction_preview::verify(all,world,ids,catalog,deployables,deployableIds);
        const auto one=extraction_preview::select(world,ids,eye,catalog,true,4,nullptr,0,deployables,deployableIds,false,.35);check(one.deployables->size()==1);
        const auto saved=preview::load(blueprint::encode(*all.pieces,"C2-U1-client-string-pool",*all.deployables));check(saved.deployables.size()==2);
    }
    check(std::find(joined.objects.begin(),joined.objects.end(),ids.back())==joined.objects.end());
    check(choose(true,.1).pieces->size()==3);check(choose(true,.2).pieces->size()==9);
    // Full connected sections survive a small contact-search radius.
    check(joined.extent.x>4&&joined.pieces->size()==9);
    extraction_preview::verify(joined,world,ids,catalog);
    const auto portable=preview::load(blueprint::encode(*joined.pieces,"C2-U1-client-string-pool"));
    unsigned offset=0;for(const auto& p:portable.pieces)offset+=std::abs(p.piece.position.y-.2)<1e-6;check(offset==5);
    for(double angle:{37.,121.,253.}){
        const auto q=preview::yaw(angle);auto moved=world;for(auto& p:moved){p.position=blueprint::add({42,5,-23},blueprint::rotate(q,p.position));p.rotation=blueprint::multiply(q,p.rotation);}
        const auto view=blueprint::add({42,5,-23},blueprint::rotate(q,eye));
        const auto result=extraction_preview::select(moved,ids,view,catalog,true,4,nullptr,0,{}, {},true,.35);check(result.pieces->size()==9&&result.sections==2);extraction_preview::verify(result,moved,ids,catalog);
    }
    auto changed=world;changed[3].position.y+=.5;check(rejected([&]{extraction_preview::verify(joined,changed,ids,catalog);}));
    auto arriving=foundation;arriving.position={0,.1,0};changed=world;changed.push_back(arriving);auto moreIds=ids;moreIds.push_back(90000);check(rejected([&]{extraction_preview::verify(joined,changed,moreIds,catalog);}));
    check(rejected([&]{choose(true,1.1);}));check(rejected([&]{choose(true,std::numeric_limits<double>::quiet_NaN());}));
    std::filesystem::create_directories(L"floorstack-test");base_project::save(L"floorstack-test/offset.blueprint.json",blueprint::encode(*joined.pieces,"C2-U1-client-string-pool"));check(base_project::read(L"floorstack-test/offset.blueprint.json").project.stages[0].blueprint.pieces.size()==9);
    std::cout<<"All-piece alternate surfaces and floorstack capture: strict/nearby sections, gap/radius limits, full component closure, exact offset roundtrip, rotated anchors, stale/arriving-piece refusal: failures="<<failures<<'\n';return failures?1:0;
}
