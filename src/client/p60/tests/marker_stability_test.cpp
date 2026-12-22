#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
#include <source_location>

int main(){
    unsigned failures=0;const auto check=[&](bool ok,std::source_location at=std::source_location::current()){if(!ok){++failures;std::cout<<"FAIL line="<<at.line()<<"\n";}};
    using Microsoft::WRL::ComPtr;ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;
    check(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context)));if(!device)return 2;
    model_renderer::Renderer renderer;model_renderer::Target mask,image;
    const auto pixels=[&](const model_renderer::Target& target){
        D3D11_TEXTURE2D_DESC d{};target.color->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;ComPtr<ID3D11Texture2D> staging;check(SUCCEEDED(device->CreateTexture2D(&d,nullptr,&staging)));context->CopyResource(staging.Get(),target.color.Get());D3D11_MAPPED_SUBRESOURCE m{};std::vector<BYTE> result(target.width*target.height*4);
        if(SUCCEEDED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&m))){for(unsigned y=0;y<target.height;++y)std::memcpy(result.data()+y*target.width*4,static_cast<BYTE*>(m.pData)+y*m.RowPitch,target.width*4);context->Unmap(staging.Get(),0);}else check(false);return result;
    };
    const auto area=[](const auto& data){unsigned n=0;for(std::size_t p=3;p<data.size();p+=4)n+=data[p]!=0;return n;};
    const auto render=[&](const std::vector<model_scene::Instance>& real,const std::vector<model_scene::Instance>& scene,const ghost_geometry::Matrix& matrix,unsigned w=192,unsigned h=144,bool identities=true,bool capture=false){
        check(renderer.render(device.Get(),real,matrix,w,h,mask,nullptr,true));
        check(renderer.render(device.Get(),scene,matrix,w,h,image,mask.depthSrv.Get(),false,capture,identities?mask.identitySrv.Get():nullptr));return pixels(image);
    };
    const auto packet=[&](blueprint::Piece actual,int grade=4,bool selected=false){
        dx11_bridge::Packet p;p.visible=true;auto plan=actual;plan.grade=grade;plan.position.x+=.0007;plan.position.y+=.00003;plan.rotation=blueprint::multiply(plan.rotation,preview::yaw(.02));
        p.pieces={plan};p.matches=preview::match(p.pieces,{actual});p.selected=selected?0:-1;p.occluders=dx11_bridge::occluderScene({actual},{});return p;
    };
    // Every upgradable grade/role uses the observed mesh and exact pose. The
    // identity mask must match an unobstructed reference pixel for pixel,
    // independent of grade thickness and projected depth precision.
    unsigned cases=0;
    for(const auto& d:building_piece::definitions)for(int grade=0;grade<4;++grade)for(bool selected:{false,true}){
        const blueprint::Piece actual{d.path,0,grade,{1750.337,43.1,-2820.793},preview::yaw(37.005)};
        const auto p=packet(actual,4,selected);check(p.matches[0].state==preview::State::NeedsUpgrade);const auto scene=dx11_bridge::modelScene(p);check(scene.size()==1);
        if(scene.empty())continue;const auto& marker=scene.front();check(marker.mesh==model_mesh::index(actual)&&marker.identity==1&&preview::distance(marker.position,actual.position)==0&&preview::angle(marker.rotation,actual.rotation)<1e-5);
        const auto matrix=model_scene::fit(scene,192,144);check(renderer.render(device.Get(),scene,matrix,192,144,image));const auto reference=pixels(image);check(area(reference)>20);
        const auto visible=render(*p.occluders,scene,matrix);check(visible==reference);++cases;
    }
    // Reproduce placed twig square/triangle floors and foundations, sweeping
    // the camera from overhead to grazing angles at a large world coordinate.
    unsigned frames=0,oldMissing=0;
    for(int role:{building_piece::Foundation,building_piece::Floor,building_piece::TriangleFoundation,building_piece::TriangleFloor}){
        const blueprint::Piece actual{building_piece::definitions[role].path,0,0,{1750.337,43.1,-2820.793},preview::yaw(37.005)};
        const auto p=packet(actual,2);const auto scene=dx11_bridge::modelScene(p);
        for(unsigned f=0;f<24;++f){
            const double height=.25+double(f)*.11,distance=3.8+std::sin(f*.17)*.2,yaw=37.005+std::sin(f*.23)*.1;
            const auto eye=blueprint::add(actual.position,blueprint::rotate(preview::yaw(yaw),{.0007*std::sin(f),height,-distance}));
            const double pitch=std::atan2(height,distance),half=pitch*.5;const auto rotation=blueprint::multiply(preview::yaw(yaw),{std::sin(half),0,0,std::cos(half)});
            camera_candidate::Matrices camera;camera_candidate::calculateMatrices(eye,rotation,75,4.f/3,.05f,2500,camera);ghost_geometry::Matrix view{},projection{};
            for(unsigned k=0;k<16;++k){view[k]=camera.view[k];projection[k]=camera.projection[k];}const auto matrix=ghost_geometry::multiply(projection,view);
            check(renderer.render(device.Get(),scene,matrix,256,192,image));const auto reference=pixels(image);check(area(reference)>100);
            const auto visible=render(*p.occluders,scene,matrix,256,192);check(visible==reference);
            const auto withoutIdentity=render(*p.occluders,scene,matrix,256,192,false);oldMissing+=area(reference)-area(withoutIdentity);++frames;
        }
    }
    check(oldMissing>10000); // The test actually exercises coplanar rejection.
    // Native visual comparison with four placed twig floors and a stone goal.
    // Composite against an opaque model render, standing in for the game frame.
    Gdiplus::GdiplusStartupInput gdip;ULONG_PTR token=0;check(Gdiplus::GdiplusStartup(&token,&gdip,nullptr)==Gdiplus::Ok);
    {
        std::vector<blueprint::Piece> actual,plans;
        for(unsigned n=0;n<4;++n){blueprint::Piece floor{building_piece::definitions[building_piece::Floor].path,0,0,{1750.337+(n%2)*3,43.1,-2820.793+(n/2)*3},{}};actual.push_back(floor);floor.grade=2;floor.position.y+=.00003;plans.push_back(floor);}
        dx11_bridge::Packet room;room.visible=true;room.pieces=plans;room.matches=preview::match(plans,actual);room.occluders=dx11_bridge::occluderScene(actual,{});const auto attached=dx11_bridge::modelScene(room);
        std::vector<model_scene::Instance> legacy;for(const auto& plan:plans)legacy.push_back(model_scene::instance(plan,preview::State::NeedsUpgrade));
        constexpr unsigned width=480,height=320,sheetWidth=960,sheetHeight=720;std::vector<BYTE> sheet(sheetWidth*sheetHeight*4,255);model_renderer::Target realImage;
        for(unsigned row=0;row<2;++row){
            const double eyeHeight=row?1.7:4.5,distance=7,pitch=std::atan2(eyeHeight,distance);camera_candidate::Matrices camera;
            camera_candidate::calculateMatrices({1751.837,43.1+eyeHeight,-2819.293-distance},{std::sin(pitch*.5),0,0,std::cos(pitch*.5)},75,1.5f,.05f,2500,camera);
            ghost_geometry::Matrix view{},projection{};for(unsigned k=0;k<16;++k){view[k]=camera.view[k];projection[k]=camera.projection[k];}const auto cameraMatrix=ghost_geometry::multiply(projection,view);
            check(renderer.render(device.Get(),*room.occluders,cameraMatrix,width,height,realImage));const auto base=pixels(realImage);
            for(unsigned col=0;col<2;++col){const auto overlay=render(*room.occluders,col?attached:legacy,cameraMatrix,width,height,col!=0);
                for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){const auto p=(y*width+x)*4,o=((row*360+y+40)*sheetWidth+col*width+x)*4;const float a=overlay[p+3]/255.f,b=base[p+3]/255.f;for(unsigned k=0;k<3;++k)sheet[o+2-k]=static_cast<BYTE>(overlay[p+k]*a+(base[p+k]*b+25*(1-b))*(1-a));}
            }
        }
        Gdiplus::Bitmap bitmap(sheetWidth,sheetHeight,sheetWidth*4,PixelFormat32bppARGB,sheet.data());Gdiplus::Graphics graphics(&bitmap);Gdiplus::Font label(L"Segoe UI",14);Gdiplus::SolidBrush brush(Gdiplus::Color(255,20,20,20));
        for(unsigned row=0;row<2;++row){graphics.DrawString(L"Before: desired-grade ghost on placed floor",-1,&label,Gdiplus::PointF(12,static_cast<float>(row*360+8)),&brush);graphics.DrawString(L"After: marker follows placed floor surface",-1,&label,Gdiplus::PointF(492,static_cast<float>(row*360+8)),&brush);}
        UINT count=0,bytes=0;Gdiplus::GetImageEncodersSize(&count,&bytes);std::vector<BYTE> codecs(bytes);auto* encoders=reinterpret_cast<Gdiplus::ImageCodecInfo*>(codecs.data());Gdiplus::GetImageEncoders(count,bytes,encoders);CLSID png{};for(UINT i=0;i<count;++i)if(!std::wcscmp(encoders[i].MimeType,L"image/png"))png=encoders[i].Clsid;check(bitmap.Save(L"marker-stability-check.png",&png)==Gdiplus::Ok);
    }
    Gdiplus::GdiplusShutdown(token);
    // Identity is scoped to an observation, not its prefab or grade. Another
    // piece still hides the marker, including its expanded selection border.
    blueprint::Piece wall{building_piece::definitions[1].path,0,2,{},{}};auto p=packet(wall,4,true);auto scene=dx11_bridge::modelScene(p);
    ghost_geometry::Matrix matrix{};matrix[8]=-.58;matrix[5]=.58;matrix[2]=-.3;matrix[13]=-.87;matrix[15]=1;
    auto objects=*p.occluders;auto front=objects.front();front.identity=2;front.position.x=2;objects.push_back(front);check(area(render(objects,scene,matrix))==0);
    front.position.x=.001;objects.back()=front;check(area(render(objects,scene,matrix))<2000);
    front.position.x=2;front.position.z=1.5;objects.back()=front;const auto partial=render(objects,scene,matrix,400,400);check(area(partial)>1000);
    for(unsigned y=40;y<350;++y)for(unsigned x=5;x<190;++x)check(partial[(y*400+x)*4+3]==0);
    // Missing pieces never acquire a self-surface exception.
    p.matches[0]={preview::State::Missing,-1};check(dx11_bridge::modelScene(p).front().identity==0);
    // Filtering unsupported meshes cannot shift Match.observed's identity.
    auto unknown=wall;unknown.prefab="unsupported";p.pieces={wall};p.matches={{preview::State::NeedsUpgrade,1}};p.occluders=dx11_bridge::occluderScene({unknown,wall},{});check(p.occluders->size()==1&&p.occluders->front().identity==2&&dx11_bridge::modelScene(p).front().identity==2);
    p.matches[0]={preview::State::Ambiguous,1};check(dx11_bridge::modelScene(p).front().identity==0);p.matches[0]={preview::State::Incorrect,1};check(dx11_bridge::modelScene(p).front().identity==2);p.matches[0]={preview::State::Complete,1};check(dx11_bridge::modelScene(p).empty());
    // Capture uses only one exact observed pose; duplicate poses stay ambiguous.
    p.menu.extraction=std::make_shared<const std::vector<blueprint::Piece>>(std::vector<blueprint::Piece>{wall});p.occluders=dx11_bridge::occluderScene({wall},{});scene=dx11_bridge::modelScene(p);check(scene.front().identity==1);check(area(render(*p.occluders,scene,matrix,400,400,true,true))>30000);
    p.occluders=dx11_bridge::occluderScene({wall,wall},{});check(dx11_bridge::modelScene(p).front().identity==0);
    // Refresh/reorder/resize must replace the old identity image, never reuse it.
    check(area(render({},scene,matrix,320,240))>1000);check(area(render(objects,scene,matrix,400,400))>1000);
    std::cout<<"Placed-marker observed geometry/pose and per-surface identities: cases="<<cases<<" moving_floor_frames="<<frames<<" old_missing_pixels="<<oldMissing<<"; foreign and millimetre-separated surfaces/borders remain occluded, ambiguous/missing/complete states and capture/filter/refresh/resize checked; failures="<<failures<<"\n";return failures?1:0;
}
