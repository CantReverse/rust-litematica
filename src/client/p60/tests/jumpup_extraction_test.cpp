#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include "socket_fixture.generated.h"
#include <iostream>
#include <source_location>
int main(){
    unsigned failures=0;const auto check=[&](bool ok,std::source_location at=std::source_location::current()){if(!ok){++failures;std::cout<<"FAIL line="<<at.line()<<"\n";}};
    auto catalog=liveFixture();for(unsigned i=0;i<20;++i)catalog.definitions[1000+i]=65536+i*8;
    const blueprint::Piece foundation{building_piece::definitions[0].path,72949757,2,{}, {0,0,0,1}};
    const blueprint::Piece wall{building_piece::definitions[1].path,2194854973,2,{0,0,1.5},preview::yaw(90)};
    const blueprint::Piece jump{building_piece::definitions[3].path,916411076,2,{0,1.5,0},{0,0,0,1}};
    auto neighbor=jump;neighbor.position.x=3;
    auto detached=jump;detached.position={0,1.5,-3.3};
    const std::vector<blueprint::Piece> world{foundation,wall,jump,neighbor,detached};const std::vector<U> objects{70000,70008,70016,70024,70032};
    auto captured=extraction_preview::select(world,objects,{0,1.6,0},catalog);
    std::cout<<"Captured foundation + full wall + half-height jump floor + floor neighbor (no temporary half wall): "<<captured.pieces->size()<<" expected=4\n";
    check(captured.pieces->size()==4);check(std::find(captured.objects.begin(),captured.objects.end(),objects[2])!=captured.objects.end());
    check(std::find(captured.objects.begin(),captured.objects.end(),objects[3])!=captured.objects.end());check(std::find(captured.objects.begin(),captured.objects.end(),objects[4])==captured.objects.end());
    // The catalog itself and native placement candidate rules must not change.
    unsigned halfHeightDummy=0;for(const auto& s:catalog.sockets.at(wall.numericPrefab))if(s.type==2&&s.female&&s.femaleDummy&&std::abs(s.position.y-1.5)<.001)++halfHeightDummy;
    check(halfHeightDummy==2);check(socket_catalog::attachments(jump,{foundation,wall},{70000,70008},catalog).empty());
    const auto portable=preview::load(blueprint::encode(*captured.pieces,"C2-U1-client-string-pool"));
    check(portable.pieces.size()==4);unsigned raised=0;for(const auto& p:portable.pieces)if(p.piece.numericPrefab==916411076){check(std::abs(p.piece.position.y-1.5)<1e-8&&p.piece.grade==2);++raised;}check(raised==2);
    extraction_preview::verify(captured,world,objects,catalog);
    base_project::save(L"jumpup-roundtrip.blueprint.json",blueprint::encode(*captured.pieces,"C2-U1-client-string-pool"));check(base_project::read(L"jumpup-roundtrip.blueprint.json").project.stages[0].blueprint.pieces.size()==4);
    for(double degrees:{37.0,90.0,173.0}){
        const auto q=preview::yaw(degrees);std::vector<blueprint::Piece> turned=world;
        for(auto& p:turned){p.position=blueprint::add({40,4,-20},blueprint::rotate(q,p.position));p.rotation=blueprint::multiply(q,p.rotation);}
        const auto view=blueprint::add({40,4,-20},blueprint::rotate(q,{0,1.6,0}));
        const auto result=extraction_preview::select(turned,objects,view,catalog);check(result.pieces->size()==4);extraction_preview::verify(result,turned,objects,catalog);
        const auto saved=preview::load(blueprint::encode(*result.pieces,"C2-U1-client-string-pool"));check(saved.pieces.size()==4);for(const auto& p:saved.pieces)if(p.piece.numericPrefab==916411076)check(std::abs(p.piece.position.y-1.5)<1e-8&&p.piece.grade==2);
    }
    // Neither proximity to wall geometry nor an unrelated dummy endpoint is
    // enough. Exact observed socket positions and discriminants are required.
    auto noSupport=catalog;for(auto& s:noSupport.sockets.at(wall.numericPrefab))if(s.femaleDummy)s.group=123;
    check(extraction_preview::select(world,objects,{0,1.6,0},noSupport).pieces->size()==2);
    auto wrongHeight=world;wrongHeight[2].position.y+=.2;wrongHeight[3].position.y+=.2;check(extraction_preview::select(wrongHeight,objects,{0,1.6,0},catalog).pieces->size()==2);
    const auto radius=extraction_preview::select(world,objects,{0,1.6,0},catalog,false,10);check(radius.pieces->size()==5);
    auto detachedWorld=world;detachedWorld.erase(detachedWorld.begin()+1);auto detachedIds=objects;detachedIds.erase(detachedIds.begin()+1);check(extraction_preview::select(detachedWorld,detachedIds,{0,1.6,0},catalog).pieces->size()==1);
    bool staleRejected=false;try{extraction_preview::verify(captured,detachedWorld,detachedIds,catalog);}catch(const std::exception&){staleRejected=true;}check(staleRejected);
    auto dummyWall=catalog.sockets.at(wall.numericPrefab)[0];dummyWall.female=1;dummyWall.femaleDummy=1;check(!extraction_preview::receiver(dummyWall,building_piece::Wall));
    const auto support=std::find_if(catalog.sockets.at(wall.numericPrefab).begin(),catalog.sockets.at(wall.numericPrefab).end(),[](const auto& s){return s.femaleDummy&&s.type==2;});check(support!=catalog.sockets.at(wall.numericPrefab).end());
    if(support!=catalog.sockets.at(wall.numericPrefab).end()){auto dummy=*support;check(!extraction_preview::receiver(dummy,building_piece::Floor));check(!extraction_preview::connection(dummy,dummy,building_piece::StairsL));}
    // Frame and triangle variants use the same passive floor-support rule;
    // these role fixtures do not promote any dummy socket for construction.
    for(int role:{building_piece::FloorFrame,building_piece::TriangleFloor,building_piece::TriangleFloorFrame}){
        auto c=catalog;auto p=jump;p.prefab=building_piece::definitions[role].path;p.numericPrefab=10000+role;
        c.sockets[p.numericPrefab]=c.sockets.at(jump.numericPrefab);
        const auto result=extraction_preview::select({foundation,wall,p},{70000,70008,70016},{0,1.6,0},c);check(result.pieces->size()==3);
    }
    std::cout<<"Jump-up extraction/save roundtrip, removed temporary support, rotated anchors, detached/height/discriminator/stale-selection negatives and unchanged placement filtering: failures="<<failures<<"\n";return failures?1:0;
}
