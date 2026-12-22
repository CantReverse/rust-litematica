#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include "socket_fixture.generated.h"
#include <iostream>
#include <source_location>
int main(){
    unsigned failures=0;const auto check=[&](bool ok,std::source_location at=std::source_location::current()){if(!ok){++failures;std::cout<<"FAIL line="<<at.line()<<"\n";}};
    const auto rejected=[&](auto call){try{call();return false;}catch(const std::exception&){return true;}};
    auto catalog=liveFixture();for(unsigned i=0;i<20;++i)catalog.definitions[1000+i]=65536+i*8;
    blueprint::Piece square{building_piece::definitions[0].path,72949757,0,{}, {0,0,0,1}};
    std::vector<blueprint::Piece> large;std::vector<U> ids;
    for(unsigned z=0;z<24;++z)for(unsigned x=0;x<25;++x){auto p=square;p.position={x*3.0,0,z*3.0};large.push_back(p);ids.push_back(100000+ids.size()*8);}
    const auto before=GetTickCount64();auto capture=extraction_preview::select(large,ids,{0,1.6,0},catalog);
    check(capture.pieces->size()==600&&capture.extent.x==72&&capture.extent.z==69&&capture.objects[0]==ids[0]);
    check(preview::load(blueprint::encode(*capture.pieces,"C2-U1-client-string-pool")).pieces.size()==600);
    extraction_preview::verify(capture,large,ids,catalog);
    auto disconnected=square;disconnected.position={.6,0,.6};large.push_back(disconnected);ids.push_back(200000);
    auto selection=extraction_preview::select(large,ids,{0,1.6,0},catalog);check(selection.pieces->size()==600);extraction_preview::verify(capture,large,ids,catalog);
    auto radius=extraction_preview::select(large,ids,{0,1.6,0},catalog,false,5);check(radius.pieces->size()<600&&std::find(radius.objects.begin(),radius.objects.end(),200000)!=radius.objects.end());
    auto changed=large;changed[0].grade=1;check(rejected([&]{extraction_preview::verify(capture,changed,ids,catalog);}));
    auto added=square;added.position={75,0,0};large.push_back(added);ids.push_back(200008);check(rejected([&]{extraction_preview::verify(capture,large,ids,catalog);}));
    check(rejected([&]{extraction_preview::select(large,ids,{-100,1.6,0},catalog);}));
    auto partial=catalog;partial.definitions.clear();check(rejected([&]{extraction_preview::select(large,ids,{0,1.6,0},partial);}));
    check(extraction_preview::select(large,ids,{0,1.6,0},partial,false,5).active);
    {
        std::vector<blueprint::Piece> limitWorld;std::vector<U> limitIds;
        for(unsigned i=0;i<2049;++i){auto p=square;p.position={double(i%46)*3,0,double(i/46)*3};limitWorld.push_back(p);limitIds.push_back(400000+i*8);}
        check(rejected([&]{extraction_preview::select(limitWorld,limitIds,{0,1.6,0},catalog);}));
        limitWorld.pop_back();limitIds.pop_back();check(extraction_preview::select(limitWorld,limitIds,{0,1.6,0},catalog).pieces->size()==2048);
    }
    auto fixture=preview_app::file(L"input.blueprint.json");auto complete=preview::world(fixture,{});
    std::vector<U> objectIds;for(std::size_t i=0;i<complete.size();++i)objectIds.push_back(300000+i*8);
    // Recorded foundation/wall/doorway/floor sockets form the whole16-piece
    // fixture; radius is a seed search only, not an export cutoff.
    auto whole=extraction_preview::select(complete,objectIds,{0,1.6,0},catalog);check(whole.pieces->size()==16);
    preview::Placement frame{{40,4,-20},preview::yaw(90)};auto turned=complete;
    for(auto& p:turned){p.position=blueprint::add(frame.position,blueprint::rotate(frame.rotation,p.position));p.rotation=blueprint::multiply(frame.rotation,p.rotation);}
    auto aligned=extraction_preview::select(turned,objectIds,frame.position,catalog,true,30,&frame,square.numericPrefab);check(aligned.projectOrigin&&aligned.pieces->size()==16&&preview::angle(aligned.origin.rotation,frame.rotation)<1e-6);
    auto misaligned=frame;misaligned.position.x+=.02;check(rejected([&]{extraction_preview::select(turned,objectIds,frame.position,catalog,true,30,&misaligned,square.numericPrefab);}));
    std::vector<blueprint::Piece> starterPieces(complete.begin(),complete.begin()+4),expansionPieces(complete.begin(),complete.begin()+12);
    for(auto& p:starterPieces)p.grade=0;for(auto& p:expansionPieces)p.grade=1;
    const auto blueprint=[&](const auto& pieces){return preview::load(blueprint::encode(pieces,"C2-U1-client-string-pool"));};
    base_project::Project project{"Cumulative test",{{"Starter",blueprint(starterPieces)}}};
    project=base_project::append(project,"Expansion 1",blueprint(expansionPieces));project=base_project::append(project,"Full base",blueprint(complete));
    const auto encoded=base_project::encode(project);const auto decoded=base_project::decode(encoded);check(decoded.staged&&decoded.project.stages.size()==3&&decoded.project.stages[0].blueprint.pieces.size()==4&&decoded.project.stages[2].blueprint.pieces.size()==16);
    check(!base_project::decode(blueprint::encode(complete,"C2-U1-client-string-pool")).staged);
    check(rejected([&]{base_project::append(project,"Full base",blueprint(complete));}));
    check(rejected([&]{base_project::append(project,"Downgrade",blueprint(expansionPieces));}));
    auto missing=complete;missing.pop_back();check(rejected([&]{base_project::append(project,"Incomplete",blueprint(missing));}));
    auto shifted=complete;shifted[4].position.x+=1;check(rejected([&]{base_project::append(project,"Moved",blueprint(shifted));}));
    auto wrongOrigin=starterPieces;wrongOrigin[0].prefab=building_piece::definitions[4].path;wrongOrigin[0].numericPrefab=3234260181;check(rejected([&]{base_project::cumulative(blueprint(starterPieces),blueprint(wrongOrigin));}));
    const auto current=preview::world(project.stages[0].blueprint,frame);
    const auto target=preview::world(project.stages[2].blueprint,frame);const auto states=preview::match(target,current);unsigned missingCount=0,upgrades=0;for(auto m:states){missingCount+=m.state==preview::State::Missing;upgrades+=m.state==preview::State::NeedsUpgrade;}check(missingCount==12&&upgrades==4);
    check(preview::distance(current[0].position,target[0].position)<1e-8&&preview::angle(current[0].rotation,target[0].rotation)<1e-7);
    const auto same=preview::match(current,current);for(auto m:same)check(m.state==preview::State::Complete);
    std::filesystem::create_directory(L"extraction-test");base_project::save(L"extraction-test/project.base.json",encoded);check(base_project::read(L"extraction-test/project.base.json").project.stages.size()==3);
    const auto library=blueprint_library::scan(L"extraction-test");check(library->entries.size()==1&&library->entries[0].staged&&library->entries[0].title==project.name&&library->entries[0].stages==3&&library->entries[0].pieces==16&&!library->entries[0].thumbnail.empty());
    check(rejected([&]{base_project::save(L"extraction-test",encoded);}));check(std::filesystem::is_directory(L"extraction-test"));
    check(base_project::read(L"extraction-test/project.base.json").project.stages.size()==3);
    auto tooMany=project;for(unsigned i=0;i<14;++i)tooMany.stages.push_back({"Extra"+std::to_string(i),blueprint(complete)});check(rejected([&]{base_project::encode(tooMany);}));
    std::cout<<"Connected600-piece grid beyond15m ("<<GetTickCount64()-before<<"ms including storage/stage tests), disconnected/radius selection, stale snapshot refusal,16-piece socket closure, common origin, cumulative grades/stages, legacy import and atomic save: failures="<<failures<<"\n";
    return failures?1:0;
}
