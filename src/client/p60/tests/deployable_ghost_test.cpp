#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
#include <source_location>

int main(){
    unsigned failures=0;const auto check=[&](bool ok,std::source_location at=std::source_location::current()){if(!ok){++failures;std::cout<<"FAIL line="<<at.line()<<"\n";}};
    const auto saved=base_project::read(L"saved-tc-repro.blueprint.json").project.stages.back().blueprint;
    const auto tc=std::find_if(saved.deployables.begin(),saved.deployables.end(),[](const auto& p){return deployable_catalog::find(p.piece.prefab)->kind==deployable_catalog::Kind::ToolCupboard;});
    check(tc!=saved.deployables.end()&&saved.deployables.size()==7);
    if(tc==saved.deployables.end())return 2;
    std::filesystem::create_directory("ghost-test");
    base_project::save(L"ghost-test/saved.blueprint.json",base_project::encodeBlueprint(saved));
    const auto loaded=base_project::read(L"ghost-test/saved.blueprint.json").project.stages.back().blueprint;
    const auto tcIndex=static_cast<std::size_t>(tc-saved.deployables.begin());
    const auto snapshot=[](){std::lock_guard<std::mutex> lock(dx11_bridge::packetMutex);return dx11_bridge::packet;};
    const auto publish=[&](const preview::Blueprint& b,const preview::Placement& anchor,bool complete=false){
        auto plans=preview::world(b,anchor);std::vector<preview::Match> matches(plans.size());if(complete)for(auto& m:matches)m.state=preview::State::Complete;
        dx11_bridge::publish(std::move(plans),std::move(matches),L"Saved base",true,-1,{},preview::worldDeployables(b,anchor));return snapshot();
    };
    const auto matrixAt=[](blueprint::Vec3 origin){ghost_geometry::Matrix m{};m[0]=.04;m[8]=-.04;m[1]=.02;m[5]=.07;m[9]=.02;m[10]=.0001;m[15]=1;m[12]=-m[0]*origin.x-m[8]*origin.z;m[13]=-m[1]*origin.x-m[5]*origin.y-m[9]*origin.z;m[14]=-m[10]*origin.z;return m;};
    const auto deployableFaces=[](const auto& faces){return std::count_if(faces.begin(),faces.end(),[](const auto& f){return f.deployable;});};
    const auto containsFace=[](const auto& faces,const ghost_geometry::Face& expected){return std::any_of(faces.begin(),faces.end(),[&](const auto& actual){if(!actual.deployable||actual.points.size()!=expected.points.size())return false;for(std::size_t i=0;i<actual.points.size();++i)if(std::abs(actual.points[i].x-expected.points[i].x)>1e-6||std::abs(actual.points[i].y-expected.points[i].y)>1e-6)return false;return true;});};
    const preview::Placement placements[]{{},{{6,2,-4},preview::yaw(90)},{{42,8,-33},preview::yaw(195)}};
    for(const auto& anchor:placements){
        const auto packet=publish(loaded,anchor);const auto m=matrixAt(anchor.position);
        check(!packet.menu.extraction&&packet.deployables.size()==7&&packet.pieces.size()==loaded.pieces.size()&&packet.matches.size()==packet.pieces.size());
        const auto& tcWorld=packet.deployables[tcIndex];
        check(preview::distance(tcWorld.position,blueprint::add(anchor.position,blueprint::rotate(anchor.rotation,tc->piece.position)))<1e-6);
        check(preview::angle(tcWorld.rotation,blueprint::multiply(anchor.rotation,tc->piece.rotation))<1e-5);
        const auto faces=dx11_bridge::worldScene(packet,m,1280,900);check(deployableFaces(faces)==42);
        std::vector<ghost_geometry::Face> tcFaces;ghost_geometry::deployableBounds(tcFaces,{tcWorld},m,1280,900);check(tcFaces.size()==6);
        for(const auto& face:tcFaces)check(containsFace(faces,face));
        for(const auto& p:packet.pieces)check(preview::role(p.prefab)>=0);
        const auto complete=dx11_bridge::worldScene(publish(loaded,anchor,true),m,1280,900);
        check(complete.size()==42&&deployableFaces(complete)==42); // Manual guides remain after the building is complete.
    }
    // A staged import starts with the full site, then switches to Starter.
    auto starter=loaded;starter.deployables.clear();base_project::Project project{"TC stage regression",{{"Starter",starter},{"Full base",loaded}}};
    const auto decoded=base_project::decode(base_project::encode(project));stage_placement::Selection stage;stage.load(decoded.project);
    check(publish(decoded.project.stages[stage.index].blueprint,{}).deployables.size()==7);
    check(stage.confirm(true));check(publish(decoded.project.stages[stage.index].blueprint,{}).deployables.empty());
    stage.index=1;check(publish(decoded.project.stages[stage.index].blueprint,{}).deployables.size()==7);
    // The reviewed capture must replace the loaded design's manual guides.
    auto capturePacket=publish(loaded,{});capturePacket.menu.extraction=std::make_shared<const std::vector<blueprint::Piece>>(preview::world(loaded,{}));
    auto capturedTc=tc->piece;capturedTc.position.x+=2;
    capturePacket.menu.extractionDeployables=std::make_shared<const std::vector<blueprint::Piece>>(std::vector<blueprint::Piece>{capturedTc});
    check(deployableFaces(dx11_bridge::worldScene(capturePacket,matrixAt({}),1280,900))==6);
    capturePacket.menu.extractionDeployables.reset();check(deployableFaces(dx11_bridge::worldScene(capturePacket,matrixAt({}),1280,900))==0);
    dx11_bridge::hide();check(dx11_bridge::worldScene(snapshot(),matrixAt({}),1280,900).empty());
    const auto legacy=preview_app::file(L"input.blueprint.json");check(publish(legacy,{}).deployables.empty());
    check(deployableFaces(dx11_bridge::worldScene(snapshot(),matrixAt({}),1280,900))==0);
    dx11_bridge::publish({}, {}, L"Cleared",false);check(snapshot().deployables.empty()&&dx11_bridge::worldScene(snapshot(),matrixAt({}),1280,900).empty());
    std::cout<<"Actual saved TC roundtrip, render packet, translated/rotated bounds, complete buildings, stage switching, capture override, visibility and clear; building plans stay isolated: failures="<<failures<<"\n";
    return failures?1:0;
}
