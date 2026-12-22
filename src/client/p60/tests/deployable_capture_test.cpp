#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include "socket_fixture.generated.h"
#include <iostream>
#include <source_location>

int main(){
    unsigned failures=0;const auto check=[&](bool ok,std::source_location at=std::source_location::current()){if(!ok){++failures;std::cout<<"FAIL line="<<at.line()<<"\n";}};
    const auto rejected=[](auto call){try{call();return false;}catch(const std::exception&){return true;}};
    auto catalog=liveFixture();for(unsigned i=0;i<20;++i)catalog.definitions[1000+i]=65536+i*8;
    const blueprint::Piece foundation{building_piece::definitions[0].path,72949757,0,{}, {}};
    auto other=foundation;other.position={6,0,0};
    const std::vector<blueprint::Piece> blocks{foundation,other};const std::vector<U> blockIds{100000,100008};
    const auto& box=*deployable_catalog::find("assets/prefabs/deployable/woodenbox/woodbox_deployed.prefab");
    const auto deploy=[&](const deployable_catalog::Definition& d,blueprint::Vec3 pos){return blueprint::Piece{d.path,d.prefabId,-1,pos,preview::yaw(30)};};
    std::vector<blueprint::Piece> items{deploy(box,{0,.15,0}),deploy(box,{6,.15,0}),deploy(box,{3,.15,0}),deploy(box,{0,1.65,0})};
    std::vector<U> itemIds{200000,200008,200016,200024};
    auto selected=extraction_preview::select(blocks,blockIds,{0,1.6,0},catalog,true,30,nullptr,0,items,itemIds);
    check(selected.pieces->size()==1&&selected.deployables->size()==2&&selected.deployableObjects==std::vector<U>({200000,200024}));
    auto radius=extraction_preview::select(blocks,blockIds,{0,1.6,0},catalog,false,10,nullptr,0,items,itemIds);
    check(radius.pieces->size()==2&&radius.deployables->size()==4);
    extraction_preview::verify(selected,blocks,blockIds,catalog,items,itemIds);
    auto moved=items;moved[0].position.x+=.1;check(rejected([&]{extraction_preview::verify(selected,blocks,blockIds,catalog,moved,itemIds);}));
    auto removed=items;removed.pop_back();auto removedIds=itemIds;removedIds.pop_back();check(rejected([&]{extraction_preview::verify(selected,blocks,blockIds,catalog,removed,removedIds);}));
    auto added=items;added.push_back(deploy(box,{.5,.2,0}));auto addedIds=itemIds;addedIds.push_back(200032);check(rejected([&]{extraction_preview::verify(selected,blocks,blockIds,catalog,added,addedIds);}));
    auto ignored=items;ignored.push_back({"assets/bundled/prefabs/radtown/loot_barrel_1.prefab",1,-1,{0,1,0},{}});auto ignoredIds=itemIds;ignoredIds.push_back(200040);
    check(extraction_preview::same(selected,extraction_preview::select(blocks,blockIds,{0,1.6,0},catalog,true,30,nullptr,0,ignored,ignoredIds)));
    check(!deployable_catalog::find("assets/prefabs/deployable/woodenbox/woodbox_deployed.corpse.prefab"));
    check(!deployable_catalog::find("assets/prefabs/deployable/liquidbarrel/waterbarrel.prefab"));
    auto wrong=items;wrong[0].numericPrefab=1;check(rejected([&]{extraction_preview::select(blocks,blockIds,{},catalog,false,10,nullptr,0,wrong,itemIds);}));
    check(rejected([&]{extraction_preview::select(blocks,blockIds,{},catalog,false,10,nullptr,0,items,{1});}));
    // Full path/ID allowlist, pose preservation and a separate action-free list.
    std::vector<blueprint::Piece> all;unsigned number=0;
    for(const auto& d:deployable_catalog::definitions){all.push_back(deploy(d,{double(number++),.2,1}));check(deployable_catalog::find(d.prefabId)==&d&&preview::role(d.path)==-1);}
    const auto encoded=blueprint::encode({foundation},"C2-U1-client-string-pool",all);auto loaded=preview::load(encoded);
    check(loaded.pieces.size()==1&&loaded.deployables.size()==all.size()&&preview::world(loaded,{}).size()==1);
    const auto json=strict_json::Parser(encoded).parse();check(json.get("version").number==2);
    for(const auto& entry:json.get("deployables").array)check(!entry.object.contains("skin")&&!entry.object.contains("skin_id")&&!entry.object.contains("grade")&&!entry.object.contains("contents"));
    const preview::Placement anchor{{42,9,-18},preview::yaw(90)};const auto transformed=preview::worldDeployables(loaded,anchor);
    for(std::size_t i=0;i<all.size();++i){check(preview::distance(transformed[i].position,blueprint::add(anchor.position,blueprint::rotate(anchor.rotation,all[i].position)))<1e-6);check(preview::angle(transformed[i].rotation,blueprint::multiply(anchor.rotation,all[i].rotation))<1e-5);}
    auto unknown=all;unknown[0].prefab="assets/prefabs/deployable/sleeping bag/sleepingbag_leather_deployed.prefab";
    check(rejected([&]{preview::load(blueprint::encode({foundation},"C2-U1-client-string-pool",unknown));}));
    auto duplicate=all;duplicate.push_back(all.front());check(rejected([&]{preview::load(blueprint::encode({foundation},"C2-U1-client-string-pool",duplicate));}));
    check(preview::load(blueprint::encode({foundation},"C2-U1-client-string-pool")).deployables.empty());
    base_project::Project project{"Capture test",{{"Starter",loaded}}};auto next=loaded;next.deployables[0].piece.position.x+=2;
    project=base_project::append(project,"Rearranged storage",next);const auto projectJson=base_project::encode(project);const auto decoded=base_project::decode(projectJson);
    check(decoded.project.stages.size()==2&&decoded.project.stages[1].blueprint.deployables.size()==all.size());
    std::filesystem::create_directory("deployable-test");base_project::save(L"deployable-test/capture.base.json",projectJson);
    const auto library=blueprint_library::scan(L"deployable-test");check(library->entries.size()==1&&library->entries[0].error.empty()&&library->entries[0].pieces==1&&library->entries[0].deployables==all.size());
    // Translation and rotation of the source building cannot change membership.
    auto turnedBlocks=blocks,turnedItems=items;
    for(auto* list:{&turnedBlocks,&turnedItems})for(auto& p:*list){p.position=blueprint::add(anchor.position,blueprint::rotate(anchor.rotation,p.position));p.rotation=blueprint::multiply(anchor.rotation,p.rotation);}
    const auto turned=extraction_preview::select(turnedBlocks,blockIds,anchor.position,catalog,true,30,nullptr,0,turnedItems,itemIds);check(turned.deployableObjects==selected.deployableObjects);
    const auto triangle=extraction_preview::footprint(building_piece::TriangleFoundation);check(triangle.size()>=3);check(!extraction_preview::above({100,.2,100},triangle));
    check(extraction_preview::above({0,.2,0},triangle));check(!extraction_preview::above({1.4,.2,1.4},triangle));
    // Read a minimal BaseEntity ending at a guard page: no BuildingBlock grade
    // or skin/inventory fields exist in this fixture.
    auto memory=static_cast<unsigned char*>(VirtualAlloc(nullptr,8192,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));check(memory!=nullptr);
    if(memory){DWORD old=0;check(VirtualProtect(memory+4096,4096,PAGE_NOACCESS,&old)!=0);auto entity=memory+4096-0xA0;
        alignas(16) unsigned char klass[0x80]{},stringClass[0x30]{},managed[2048]{},hierarchy[0x30]{};
        const auto put=[](void* target,const auto& value){std::memcpy(target,&value,sizeof(value));};
        const char name[]="String",space[]="System";put(stringClass+0x10,reinterpret_cast<U>(name));put(stringClass+0x18,reinterpret_cast<U>(space));put(managed,reinterpret_cast<U>(stringClass));
        const std::string path=box.path;const std::int32_t length=static_cast<std::int32_t>(path.size());put(managed+0x10,length);
        for(std::size_t i=0;i<path.size();++i){const wchar_t c=path[i];put(managed+0x14+2*i,c);}
        capture_test::Trs trs{};trs.position[0]=1;trs.position[1]=.2f;trs.rotation[3]=1;for(unsigned i=0;i<3;++i)trs.scale[i]=1;
        std::int32_t parent=-1;put(hierarchy+0x18,reinterpret_cast<U>(&trs));put(hierarchy+0x20,reinterpret_cast<U>(&parent));
        capture_test::Access access{reinterpret_cast<U>(hierarchy),0,0};capture_test::Handle handle{reinterpret_cast<U>(&access),99};
        put(entity,reinterpret_cast<U>(klass));put(entity+0x54,box.prefabId);put(entity+0x90,handle);
        client_pool::Table pool;pool.values[box.prefabId]=reinterpret_cast<U>(managed);
        auto record=capture_test::readDeployable(reinterpret_cast<U>(entity),reinterpret_cast<U>(klass),box.prefabId,pool);
        check(record.error.empty()&&record.piece.grade==-1&&record.piece.prefab==box.path&&record.piece.position.x==1);
        parent=0;check(capture_test::readDeployable(reinterpret_cast<U>(entity),reinterpret_cast<U>(klass),box.prefabId,pool).error=="PARENTED_TRANSFORM_UNSUPPORTED");parent=-1;
        capture_test::Snapshot a,b;a.local=b.local=1;a.deployables=b.deployables={record};check(preview_app::sameDeployables(a,b));b.deployables[0].piece.position.x+=1;check(!preview_app::sameDeployables(a,b));
        VirtualFree(memory,0,MEM_RELEASE);
    }
    ghost_geometry::Matrix matrix{};matrix[0]=matrix[5]=.1;matrix[10]=.001;matrix[15]=1;std::vector<ghost_geometry::Face> faces;
    ghost_geometry::deployableBounds(faces,*selected.deployables,matrix,1280,900);check(!faces.empty());for(const auto& face:faces){check(face.deployable&&ghost_geometry::style(face).blue==255);for(auto p:face.points)check(std::isfinite(p.x)&&std::isfinite(p.y));}
    std::cout<<"Deployable allowlist, guarded entity reader, connected/radius selection, stale refusal, local pose roundtrip, v1/v2/staged storage, bounds and build-queue isolation: failures="<<failures<<"\n";
    return failures?1:0;
}
