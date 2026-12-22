#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
#include <source_location>

int main(){
    unsigned failures=0;const auto check=[&](bool ok,std::source_location at=std::source_location::current()){if(!ok){++failures;std::cout<<"FAIL line="<<at.line()<<"\n";}};
    check(model_mesh::all().size()==144);
    for(const auto& m:model_mesh::all()){
        check(!m.vertices.empty()&&m.indices.size()>=24&&m.indices.size()%3==0);
        for(const auto& v:m.vertices)check(blueprint::finite(v));
        for(auto i:m.indices)check(i<m.vertices.size());
    }
    for(const auto& d:building_piece::definitions)for(int g=0;g<5;++g){blueprint::Piece p{d.path,0,g,{},{}};check(model_mesh::index(p)==static_cast<int>(d.role)*5+g&&model_mesh::find(p));}
    for(const auto& d:deployable_catalog::definitions)check(model_mesh::find({d.path,d.prefabId,-1,{},{}}));
    check(!model_mesh::find({"not-an-asset",0,-1,{},{}}));
    const auto saved=base_project::read(L"saved-tc-repro.blueprint.json").project.stages.back().blueprint;
    const auto packet=[&](preview::Placement anchor){dx11_bridge::Packet p;p.visible=true;p.pieces=preview::world(saved,anchor);p.matches.resize(p.pieces.size());p.deployables=preview::worldDeployables(saved,anchor);return p;};
    auto current=packet({});auto full=dx11_bridge::modelScene(current);check(full.size()==saved.pieces.size()+7);
    const auto thumb=model_scene::thumbnail(saved);check(std::count_if(thumb.begin(),thumb.end(),[](auto i){return i.mesh>=100;})==7);
    check(std::none_of(thumb.begin(),thumb.end(),[](auto i){return i.mesh<100&&building_piece::foundation(i.mesh/5);}));
    auto noFoundation=saved;std::erase_if(noFoundation.pieces,[](auto p){return building_piece::foundation(preview::role(p.piece.prefab));});
    check(thumb.size()==model_scene::thumbnail(noFoundation).size());
    for(auto& m:current.matches)m.state=preview::State::Complete;
    auto manual=dx11_bridge::modelScene(current);check(manual.size()==7&&std::all_of(manual.begin(),manual.end(),[](auto i){return i.mesh>=100;}));
    current.menu.extraction=std::make_shared<const std::vector<blueprint::Piece>>();current.menu.extractionDeployables=std::make_shared<const std::vector<blueprint::Piece>>(std::vector<blueprint::Piece>{current.deployables.front()});check(dx11_bridge::modelScene(current).size()==1);
    current.menu.extractionDeployables.reset();check(dx11_bridge::modelScene(current).empty());current.visible=false;check(dx11_bridge::modelScene(current).empty());
    const preview::Placement anchor{{42,8,-33},preview::yaw(195)};const auto moved=dx11_bridge::modelScene(packet(anchor));
    for(std::size_t n=0;n<full.size();++n){check(preview::distance(moved[n].position,blueprint::add(anchor.position,blueprint::rotate(anchor.rotation,full[n].position)))<1e-6);check(preview::angle(moved[n].rotation,blueprint::multiply(anchor.rotation,full[n].rotation))<1e-5);}
    auto starter=saved;starter.deployables.clear();base_project::Project project{"Model stages",{{"Starter",starter},{"Full",saved}}};stage_placement::Selection stage;stage.load(project);
    const auto stageModels=[&](){const auto& b=project.stages[stage.index].blueprint;dx11_bridge::publish(preview::world(b,{}),std::vector<preview::Match>(b.pieces.size()),L"Stage",true,-1,{},preview::worldDeployables(b,{}));return dx11_bridge::modelScene(dx11_bridge::packet);};
    auto overview=stageModels();check(std::count_if(overview.begin(),overview.end(),[](auto i){return i.mesh>=100;})==7);check(stage.confirm(true));auto startStage=stageModels();check(std::none_of(startStage.begin(),startStage.end(),[](auto i){return i.mesh>=100;}));stage.index=1;check(stageModels().size()==full.size());
    dx11_bridge::publish({}, {}, L"Clear",false);check(dx11_bridge::modelScene(dx11_bridge::packet).empty());
    model_renderer::ComPtr<ID3D11Device> device;model_renderer::ComPtr<ID3D11DeviceContext> context;
    check(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context)));if(!device)return 2;
    model_renderer::Renderer renderer;model_renderer::Target target;
    const auto readback=[&](const model_renderer::Target& t){
        D3D11_TEXTURE2D_DESC d{};t.color->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;model_renderer::ComPtr<ID3D11Texture2D> staging;check(SUCCEEDED(device->CreateTexture2D(&d,nullptr,&staging)));std::vector<unsigned char> pixels(t.width*t.height*4);context->CopyResource(staging.Get(),t.color.Get());D3D11_MAPPED_SUBRESOURCE mapped{};
        if(SUCCEEDED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped))){for(unsigned y=0;y<t.height;++y)std::memcpy(pixels.data()+y*t.width*4,static_cast<const unsigned char*>(mapped.pData)+y*mapped.RowPitch,t.width*4);context->Unmap(staging.Get(),0);}else check(false);return pixels;
    };
    if(!renderer.initialize(device.Get())){std::cout<<renderer.error<<"\n";return 2;}
    // Every catalog entry must produce a nonempty GPU silhouette.
    for(int index=0;index<144;++index){model_scene::Instance item;item.mesh=index;std::vector<model_scene::Instance> one{item};check(renderer.render(device.Get(),one,model_scene::fit(one,128,128),128,128,target));const auto pixels=readback(target);unsigned covered=0;for(std::size_t n=3;n<pixels.size();n+=4)covered+=pixels[n]>0;check(covered>30);}
    check(model_mesh::materials().size()==90&&model_mesh::textures().size()==253);
    for(const auto& m:model_mesh::all()){
        check(!m.groups.empty());for(const auto& g:m.groups)check(g.material<model_mesh::materials().size()&&g.first+g.count<=m.indices.size());
        for(const auto& v:m.vertices)check(std::isfinite(v.u)&&std::isfinite(v.v)&&std::isfinite(v.tx)&&std::isfinite(v.ty)&&std::isfinite(v.tz));
    }
    // Each original atlas is sampled through its mesh UVs on both sides.
    const auto wallView=[](bool soft){ghost_geometry::Matrix v{};v[8]=soft?.58:-.58;v[5]=.58;v[2]=soft?.3:-.3;v[13]=-.87;v[15]=1;return v;};
    for(bool opaqueView:{false,true}){
        std::vector<std::vector<unsigned char>> gradePixels;
        for(int grade=0;grade<5;++grade){
            blueprint::Piece wall{building_piece::definitions[1].path,0,grade,{},{}};
            auto item=model_scene::instance(wall,preview::State::Missing,false,false,opaqueView);
            check(renderer.render(device.Get(),{item},wallView(false),400,400,target));const auto hard=readback(target);gradePixels.push_back(hard);
            check(renderer.render(device.Get(),{item},wallView(true),400,400,target));const auto soft=readback(target);
            unsigned different=0,covered=0;double sum=0,squares=0;
            for(std::size_t n=0;n<hard.size();n+=4)if(hard[n+3]&&soft[n+3]){double delta=0;for(unsigned k=0;k<3;++k)delta+=std::abs(static_cast<int>(hard[n+k])-soft[n+k]);different+=delta>30;const double y=(hard[n]+hard[n+1]+hard[n+2])/3.;sum+=y;squares+=y*y;++covered;}
            check(covered>30000&&different>10000&&squares/covered-std::pow(sum/covered,2)>50);
            // A moved and rotated blueprint retains the same texture features.
            // Directional illumination may change, so compare normalized color.
            item.rotation=preview::yaw(180);item.position={40,7,-30};auto camera=wallView(false);
            camera[12]=-.58*30;camera[13]=-.87-.58*7;camera[14]=.3*40;
            check(renderer.render(device.Get(),{item},camera,400,400,target));const auto rotatedPixels=readback(target);double chromaError=0;unsigned samples=0;
            for(std::size_t n=0;n<soft.size();n+=4)if(soft[n+3]&&rotatedPixels[n+3]){const double a=soft[n]+soft[n+1]+soft[n+2],b=rotatedPixels[n]+rotatedPixels[n+1]+rotatedPixels[n+2];if(a>60&&b>60){for(unsigned k=0;k<3;++k)chromaError+=std::abs(soft[n+k]/a-rotatedPixels[n+k]/b);++samples;}}
            check(samples>10000&&chromaError/samples<.06);
        }
        for(std::size_t a=0;a<gradePixels.size();++a)for(std::size_t b=a+1;b<gradePixels.size();++b){unsigned differences=0;for(std::size_t n=0;n<gradePixels[a].size();n+=4){unsigned d=0;for(unsigned k=0;k<3;++k)d+=std::abs(static_cast<int>(gradePixels[a][n+k])-gradePixels[b][n+k]);differences+=d>30;}check(differences>10000);}
    }
    for(auto state:{preview::State::Incorrect,preview::State::NeedsUpgrade,preview::State::Ambiguous,preview::State::Missing}){
        const bool selected=state==preview::State::Missing;
        auto item=model_scene::instance({building_piece::definitions[1].path,0,2,{},{}},state,selected);
        check(item.accent>0&&renderer.render(device.Get(),{item},wallView(false),400,400,target));
        const auto colored=readback(target);unsigned bands=0;
        for(std::size_t n=0;n<colored.size();n+=4){const auto r=colored[n],g=colored[n+1],b=colored[n+2];
            if(selected)bands+=g>r*1.6&&g>b*1.6;
            else if(state==preview::State::Incorrect)bands+=r>g*1.6&&r>b*1.6;
            else if(state==preview::State::NeedsUpgrade)bands+=r>g*1.1&&g>b*1.8;
            else bands+=r>g*1.6&&b>g*1.6;
        }
        check(bands>200);
    }
    // Opacity changes only placement ghosts; selection remains legible at both
    // extremes, with an actual silhouette outline rather than triangle edges.
    const blueprint::Piece wall{building_piece::definitions[1].path,0,2,{},{}};
    const auto captureBefore=model_scene::instance(wall,preview::State::Missing,false,true);
    std::vector<unsigned char> selectedAtSolid;
    for(int transparency:{0,55,90}){
        ghost_settings::setTransparency(transparency);
        const auto plain=model_scene::instance(wall);check(renderer.render(device.Get(),{plain},wallView(false),400,400,target));const auto faint=readback(target);
        const int expected=static_cast<int>(std::lround((100-transparency)*2.55));unsigned covered=0;
        for(std::size_t n=3;n<faint.size();n+=4)if(faint[n]){check(std::abs(static_cast<int>(faint[n])-expected)<=1);++covered;}check(covered>30000);
        for(auto state:{preview::State::Missing,preview::State::NeedsUpgrade}){
            const auto active=model_scene::instance(wall,state,true);check(renderer.render(device.Get(),{active},wallView(false),400,400,target));const auto focused=readback(target);
            unsigned outlinePixels=0,greenSurface=0,darkBorder=0;
            for(std::size_t n=0;n<focused.size();n+=4){
                if(faint[n+3]){greenSurface+=focused[n+1]>focused[n]*1.3&&focused[n+1]>focused[n+2]*1.3;check(focused[n+3]>=239);}
                else if(focused[n+3]){outlinePixels+=focused[n+1]>200&&focused[n+3]==255;darkBorder+=focused[n+1]<40;}
            }
            check(outlinePixels>1000&&darkBorder>1000&&greenSurface>20000);
            if(transparency==0&&state==preview::State::Missing)selectedAtSolid=focused;
            if(state==preview::State::Missing)check(focused==selectedAtSolid);
        }
        const auto captureAfter=model_scene::instance(wall,preview::State::Missing,false,true);check(captureAfter.color==captureBefore.color&&captureAfter.focus==0);
        for(const auto& item:model_scene::thumbnail(saved))check(item.color[3]==1&&item.focus==0);
    }
    ghost_settings::setTransparency(55);
    // Exact caller pipeline state is restored after model rendering.
    const D3D11_VIEWPORT sentinel{7,9,93,95,.2f,.8f};context->RSSetViewports(1,&sentinel);context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    check(renderer.render(device.Get(),{model_scene::instance(wall,preview::State::Missing,true)},wallView(false),640,480,target));
    D3D11_VIEWPORT restored{};UINT count=1;context->RSGetViewports(&count,&restored);check(count==1&&std::memcmp(&sentinel,&restored,sizeof(sentinel))==0);
    D3D11_PRIMITIVE_TOPOLOGY topology{};context->IAGetPrimitiveTopology(&topology);check(topology==D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    model_renderer::Target sentinelTarget;check(renderer.target(sentinelTarget,64,64));context->OMSetRenderTargets(1,sentinelTarget.rtv.GetAddressOf(),sentinelTarget.dsv.Get());
    check(renderer.render(device.Get(),manual,model_scene::fit(manual,640,480),640,480,target));model_renderer::ComPtr<ID3D11RenderTargetView> restoredRtv;model_renderer::ComPtr<ID3D11DepthStencilView> restoredDsv;context->OMGetRenderTargets(1,&restoredRtv,&restoredDsv);check(restoredRtv.Get()==sentinelTarget.rtv.Get()&&restoredDsv.Get()==sentinelTarget.dsv.Get());context->OMSetRenderTargets(0,nullptr,nullptr);
    auto pixels=readback(target);const auto original=pixels;
    auto reversed=manual;std::reverse(reversed.begin(),reversed.end());check(renderer.render(device.Get(),reversed,model_scene::fit(manual,640,480),640,480,target));check(readback(target)==original);
    // Depth-buffered thumbnail surfaces are opaque; foundations remain hidden.
    check(renderer.render(device.Get(),thumb,model_scene::fit(thumb,600,380),600,380,target));pixels=readback(target);unsigned opaque=0;for(std::size_t n=3;n<pixels.size();n+=4){check(pixels[n]==0||pixels[n]==255);opaque+=pixels[n]==255;}check(opaque>1000);
    // Cache reinitialization and resized targets retain geometry.
    renderer.reset();check(renderer.render(device.Get(),manual,model_scene::fit(manual,640,480),640,480,target));check(readback(target)==original);
    check(renderer.render(device.Get(),{},model_scene::fit({},320,240),320,240,target));pixels=readback(target);check(std::all_of(pixels.begin(),pixels.end(),[](auto v){return v==0;}));
    std::vector<model_scene::Instance> many;for(int n=0;n<2048;++n){auto i=full.front();i.position={static_cast<double>(n%64)*3,0,static_cast<double>(n/64)*3};many.push_back(i);}
    auto fit=model_scene::fit(many,1280,900);check(renderer.render(device.Get(),many,fit,1280,900,target));
    const auto start=std::chrono::steady_clock::now();for(int frame=0;frame<60;++frame)check(renderer.render(device.Get(),many,fit,1280,900,target));
    const auto cpu=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/60;check(renderer.lastInstances==2048&&renderer.lastDrawCalls==model_mesh::all()[many.front().mesh].groups.size());
    many.resize(4097);check(!renderer.render(device.Get(),many,fit,1280,900,target));
    std::cout<<"0/55/90 percent transparency, persistent target opacity/tint and two-tone silhouette outline for placement and upgrade; unchanged opaque library and capture; original textures/UVs, all 144 models, saved TC, depth order, context restoration, resize/cache recovery and 2048 instances: failures="<<failures<<" submission_avg_ms="<<cpu<<"\n";
    return failures?1:0;
}
