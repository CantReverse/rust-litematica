#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
int main(){
    unsigned failures=0;auto check=[&](bool value){failures+=!value;};
    std::vector<blueprint::Piece> pieces;std::vector<U> ids;
    for(unsigned i=0;i<std::size(building_piece::definitions);++i){
        blueprint::Piece p;p.prefab=building_piece::definitions[i].path;p.numericPrefab=i==0?72949757:i==1?2194854973:i==2?803699375:i==3?916411076:i==4?3234260181:100000+i;p.grade=2;p.position={double(i%5)*4,0,double(i/5)*4};
        socket_catalog::knownRoles[p.numericPrefab]=i;check(preview::role(p.prefab)==static_cast<int>(i)&&socket_catalog::supported(p.numericPrefab));pieces.push_back(p);ids.push_back(70000+i*8);
    }
    const auto encoded=blueprint::encode(pieces,"C2-U1-client-string-pool");const auto imported=preview::load(encoded);check(imported.pieces.size()==20);
    auto observed=preview::world(imported,{});auto states=preview::match(pieces,observed);for(const auto& s:states)check(s.state==preview::State::Complete);
    observed[7].grade=0;states=preview::match(pieces,observed);check(states[7].state==preview::State::NeedsUpgrade);observed[7].prefab=pieces[1].prefab;observed[7].numericPrefab=pieces[1].numericPrefab;states=preview::match(pieces,observed);check(states[7].state==preview::State::Incorrect);
    auto triangleOrigin=pieces[4];triangleOrigin.position={};const auto triangle=preview::load(blueprint::encode({triangleOrigin},"C2-U1-client-string-pool"));check(triangle.pieces.size()==1);
    check(preview::role("assets/prefabs/building core/wall/wall.stone.prefab")==-1);
    check(preview::orientationError(triangleOrigin,blueprint::Piece{triangleOrigin.prefab,triangleOrigin.numericPrefab,2,{},preview::yaw(120)})>1);
    ghost_geometry::Matrix matrix{};matrix[0]=0.03;matrix[5]=0.06;matrix[10]=0.001;matrix[15]=1;unsigned faces=0;
    for(const auto& p:pieces){const auto geometry=ghost_geometry::scene({p},{{}},matrix,1280,900);check(!geometry.empty());faces+=static_cast<unsigned>(geometry.size());}
    // Every attached piece uses socket metadata, including ramps, triangle
    // floor frames and stairs; incompatible/dummy sockets are excluded.
    for(unsigned i=1;i<pieces.size();++i){if(i==4)continue;
        socket_catalog::Catalog c;c.ready=true;auto desired=pieces[i];desired.position={0,0,0};
        socket_catalog::Socket female,male;female.object=90000;female.female=1;male.object=90008;male.male=1;female.type=male.type=1+i%18;female.rotationDegrees=male.rotationDegrees=90;
        c.sockets[pieces[0].numericPrefab]={female};c.sockets[desired.numericPrefab]={male};c.definitions[desired.numericPrefab]=91000;
        check(!socket_catalog::attachments(desired,{pieces[0]},{70000},c).empty());
        c.sockets[desired.numericPrefab][0].type=19;check(socket_catalog::attachments(desired,{pieces[0]},{70000},c).empty());
        c.sockets[desired.numericPrefab][0]=male;c.sockets[desired.numericPrefab][0].maleDummy=1;check(socket_catalog::attachments(desired,{pieces[0]},{70000},c).empty());
    }
    silent_foundation::Calibration calibration{{0.1,0.2,0.3},-30,true};triangleOrigin.rotation=preview::yaw(90);
    const auto target=silent_foundation::makeTarget(triangleOrigin,{1,1.6,-1},calibration);
    check(preview::distance(silent_foundation::vec(target.position),blueprint::rotate(triangleOrigin.rotation,calibration.socketOffset))<1e-6);
    const auto resultYaw=silent_foundation::heading(target.rayDirection)+target.rotation.y+calibration.socketYaw;
    check(preview::angle(preview::yaw(resultYaw),triangleOrigin.rotation)<0.001);
    // A triangle joined to an existing square must use its foundation socket,
    // rather than claiming to be an independent terrain hit at the shared edge.
    auto square=pieces[0];square.position={};
    auto joined=pieces[4];joined.position={1.5,0,0};joined.rotation={0,0,0,1};
    socket_catalog::Catalog joins;joins.ready=true;
    socket_catalog::Socket female,male;female.object=90000;female.female=1;female.type=male.type=2;male.object=90008;male.male=1;
    female.position={1.5,0,0};joins.sockets[square.numericPrefab]={female};joins.sockets[joined.numericPrefab]={male};joins.definitions[joined.numericPrefab]=91000;
    auto candidates=socket_catalog::attachments(joined,{square},{70000},joins);
    check(candidates.size()==1&&candidates[0].entity==70000&&candidates[0].point.x==1.5);
    check(socket_catalog::reachableDistance(joined,{1.5,1.6,-1},{square},{70000},joins)>0);
    // Removing the support keeps free placement available. No F2 anchor is used.
    check(socket_catalog::attachments(joined,{}, {},joins).empty());
    check(socket_catalog::reachableDistance(joined,{1.5,1.6,-1},{}, {},joins)>0);
    // If a join exists but its socket cannot be reached, do not silently
    // fall back to a terrain request with a different meaning.
    check(socket_catalog::reachableDistance(joined,{10,1.6,-1},{square},{70000},joins)<0);
    const auto selected=preview_app::exportPieces(pieces,{0,1.6,0});check(!selected.empty()&&building_piece::foundation(preview::role(selected.front().prefab)));
    bool rejected=false;try{preview_app::exportPieces({pieces[1]},{0,0,0});}catch(...){rejected=true;}check(rejected);
    check(!socket_catalog::supported(0xffffffff));
    std::cout<<"20-piece import/matching/grade/conflict, triangle origin/terrain target, all guide geometry, generalized socket compatibility and nearby export: failures="<<failures<<" faces="<<faces<<"\n";return failures?1:0;
}
