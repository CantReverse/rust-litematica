#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <source_location>
#include <iostream>

int main(){
    unsigned failures=0;const auto check=[&](bool ok,std::source_location at=std::source_location::current()){if(!ok){++failures;std::cout<<"FAIL line="<<at.line()<<"\n";}};
    check(game_ui_visibility::gameplay(1,1,0));
    for(unsigned requested:{0u,1u,2u})for(unsigned effective:{0u,1u,2u})for(unsigned flags:{0u,1u,2u,4u})check(game_ui_visibility::gameplay(requested,effective,flags)==(requested==1&&effective==1&&flags==0));
    // The production guard/read path, including changed-build and unreadable
    // state refusal, without calling or modifying any Unity function.
    std::vector<unsigned char> unity(0x221D1A0+8);unsigned cursor[3]{1,1,0};
    const unsigned char getter[]{0x48,0x8b,0x05,0xc9,0x87,0x16,0x02,0x8b,0x40,0x20,0xc3};
    std::memcpy(unity.data()+0xB49D0,getter,sizeof(getter));
    U manager=reinterpret_cast<U>(cursor)-0x20;std::memcpy(unity.data()+0x221D1A0,&manager,8);
    const U base=reinterpret_cast<U>(unity.data());check(game_ui_visibility::guard(base));check(game_ui_visibility::gameplay(base));
    cursor[0]=cursor[1]=0;check(!game_ui_visibility::gameplay(base));cursor[0]=cursor[1]=1;cursor[2]=1;check(!game_ui_visibility::gameplay(base));
    manager=0;std::memcpy(unity.data()+0x221D1A0,&manager,8);check(!game_ui_visibility::gameplay(base));unity[0xB49D0]=0;check(!game_ui_visibility::guard(base));
    blueprint::Piece wall{building_piece::definitions[1].path,0,2,{},{}},tc{deployable_catalog::definitions[0].path,deployable_catalog::definitions[0].prefabId,-1,{},{}};
    auto real=dx11_bridge::occluderScene({wall},{tc});check(real->size()==2&&(*real)[0].layer==0&&(*real)[1].layer==0);
    dx11_bridge::Packet packet;packet.visible=true;packet.deployables={tc};packet.occluders=real;packet.occluderTick=100;
    check(dx11_bridge::modelScene(packet).empty());packet.deployables[0].position.x=.5;check(dx11_bridge::modelScene(packet).size()==1);
    check(dx11_bridge::worldReady(packet,1300));check(!dx11_bridge::worldReady(packet,1301));check(!dx11_bridge::worldReady(packet,99));packet.occluders.reset();check(!dx11_bridge::worldReady(packet,100));
    model_renderer::ComPtr<ID3D11Device> device;model_renderer::ComPtr<ID3D11DeviceContext> context;
    check(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context)));if(!device)return 2;
    model_renderer::Renderer renderer;model_renderer::Target occlusion,ghost;
    ghost_geometry::Matrix view{};view[8]=-.58;view[5]=.58;view[2]=-.3;view[13]=-.87;view[15]=1;
    const auto readback=[&](const model_renderer::Target& t){
        D3D11_TEXTURE2D_DESC d{};t.color->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;model_renderer::ComPtr<ID3D11Texture2D> staging;check(SUCCEEDED(device->CreateTexture2D(&d,nullptr,&staging)));std::vector<unsigned char> pixels(t.width*t.height*4);context->CopyResource(staging.Get(),t.color.Get());D3D11_MAPPED_SUBRESOURCE m{};
        if(SUCCEEDED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&m))){for(unsigned y=0;y<t.height;++y)std::memcpy(pixels.data()+y*t.width*4,static_cast<const unsigned char*>(m.pData)+y*m.RowPitch,t.width*4);context->Unmap(staging.Get(),0);}else check(false);return pixels;
    };
    const auto count=[](const auto& pixels){unsigned n=0;for(std::size_t i=3;i<pixels.size();i+=4)n+=pixels[i]!=0;return n;};
    const auto draw=[&](std::vector<model_scene::Instance> objects,model_scene::Instance target,bool capture=false,unsigned w=400,unsigned h=400){
        check(renderer.render(device.Get(),objects,view,w,h,occlusion,nullptr,true));
        check(renderer.render(device.Get(),{target},view,w,h,ghost,occlusion.depthSrv.Get(),false,capture));return readback(ghost);
    };
    for(bool selected:{false,true}){
        const auto target=model_scene::instance(wall,preview::State::Missing,selected);
        check(renderer.render(device.Get(),{target},view,400,400,ghost));const auto plain=readback(ghost);const unsigned area=count(plain);check(area>30000);
        auto front=model_scene::instance(wall,preview::State::Complete,false,false,true);front.position.x=2;
        auto back=front;back.position.x=-2;
        check(count(draw({front},target))==0);check(draw({back},target)==plain);check(draw({},target)==plain);
        auto partial=front;partial.position.z=1.5;const auto clipped=draw({partial},target);check(count(clipped)>1000&&count(clipped)<area-1000);
        // No surface or two-tone selection border may leak onto the foreground
        // object's interior, even when only part of the ghost is visible.
        for(unsigned y=40;y<350;++y)for(unsigned x=5;x<190;++x)check(clipped[(y*400+x)*4+3]==0);
        check(count(draw({front},target,false,640,360))==0);
        auto same=model_scene::instance(wall,preview::State::Complete,false,false,true);check(count(draw({same},target))==0);
        const auto captured=model_scene::instance(wall,preview::State::Missing,false,true);check(count(draw({same},captured,true))>30000);
        // A new empty depth pass clears a previously occupied image; resizing
        // and library renders cannot retain old world occluders.
        check(draw({},target)==plain);
        check(renderer.render(device.Get(),{target},view,400,400,ghost));check(readback(ghost)==plain);
    }
    // Every supported building role/grade and deployable can mask its own
    // original silhouette, including authored alpha cutouts in twig meshes.
    for(int mesh=0;mesh<144;++mesh){
        model_scene::Instance item;item.mesh=mesh;const auto matrix=model_scene::fit({item},128,128);
        check(renderer.render(device.Get(),{item},matrix,128,128,occlusion,nullptr,true));
        check(renderer.render(device.Get(),{item},matrix,128,128,ghost,occlusion.depthSrv.Get()));check(count(readback(ghost))==0);
    }
    // A twig wall's open areas must reveal the ghost behind it. Compare the
    // depth mask with its independently rendered opaque silhouette pixelwise.
    auto twig=model_scene::instance(wall,preview::State::Complete,false,false,true);twig.mesh=5;twig.position.x=2;
    const auto background=model_scene::instance(wall);
    check(renderer.render(device.Get(),{twig},view,400,400,ghost));const auto twigPixels=readback(ghost);
    check(renderer.render(device.Get(),{background},view,400,400,ghost));const auto behindTwig=readback(ghost);
    const auto throughTwig=draw({twig},background);unsigned holes=0,blocked=0;
    for(std::size_t p=3;p<behindTwig.size();p+=4)if(behindTwig[p]){
        if(!twigPixels[p]){check(throughTwig[p]==behindTwig[p]);++holes;}
        else{check(throughTwig[p]==0);++blocked;}
    }
    check(holes>1000&&blocked>1000);
    // Reviewable native GPU comparison. The opaque scene here is a controlled
    // stand-in for the existing game frame, composited with the real ghost RT.
    Gdiplus::GdiplusStartupInput gdip;ULONG_PTR token=0;check(Gdiplus::GdiplusStartup(&token,&gdip,nullptr)==Gdiplus::Ok);
    {
        constexpr unsigned sheetWidth=1200,sheetHeight=880;std::vector<BYTE> sheet(sheetWidth*sheetHeight*4,255);
        model_renderer::Target realColor;
        for(unsigned column=0;column<3;++column){
            auto target=model_scene::instance(wall,preview::State::Missing,true);target.mesh=8;
            auto object=model_scene::instance(wall,preview::State::Complete,false,false,true);object.position.x=2;object.position.z=1.5;
            if(column){const auto* d=deployable_catalog::find(column==1?"assets/prefabs/deployable/tool cupboard/cupboard.tool.deployed.prefab":"assets/prefabs/deployable/furnace/furnace.prefab");check(d!=nullptr);if(d)object=model_scene::instance({d->path,d->prefabId,-1,{2,0,0},preview::yaw(90)},preview::State::Complete,false,false,true);}
            check(renderer.render(device.Get(),{object},view,400,400,realColor));const auto opaque=readback(realColor);
            for(unsigned row=0;row<2;++row){
                std::vector<unsigned char> overlay;
                if(row)overlay=draw({object},target);else{check(renderer.render(device.Get(),{target},view,400,400,ghost));overlay=readback(ghost);}
                for(unsigned y=0;y<400;++y)for(unsigned x=0;x<400;++x){
                    const auto p=(y*400+x)*4;const auto out=((row*440+y+40)*sheetWidth+column*400+x)*4;
                    const float a=overlay[p+3]/255.f,b=opaque[p+3]/255.f;
                    for(unsigned k=0;k<3;++k)sheet[out+2-k]=static_cast<BYTE>(overlay[p+k]*a+(opaque[p+k]*b+26*(1-b))*(1-a));
                }
            }
        }
        Gdiplus::Bitmap bitmap(sheetWidth,sheetHeight,sheetWidth*4,PixelFormat32bppARGB,sheet.data());Gdiplus::Graphics graphics(&bitmap);
        Gdiplus::Font label(L"Segoe UI",14);Gdiplus::SolidBrush brush(Gdiplus::Color(255,25,25,25));
        const wchar_t* names[]{L"Real stone wall",L"Real cupboard",L"Real furnace"};
        for(unsigned row=0;row<2;++row)for(unsigned col=0;col<3;++col){const std::wstring labelText=std::wstring(row?L"AFTER | ":L"BEFORE | ")+names[col];graphics.DrawString(labelText.c_str(),-1,&label,Gdiplus::PointF(static_cast<float>(col*400+16),static_cast<float>(row*440+8)),&brush);}
        UINT encoderCount=0,bytes=0;Gdiplus::GetImageEncodersSize(&encoderCount,&bytes);std::vector<BYTE> codecs(bytes);auto* encoders=reinterpret_cast<Gdiplus::ImageCodecInfo*>(codecs.data());Gdiplus::GetImageEncoders(encoderCount,bytes,encoders);CLSID png{};
        for(UINT i=0;i<encoderCount;++i)if(!std::wcscmp(encoders[i].MimeType,L"image/png"))png=encoders[i].Clsid;
        check(bitmap.Save(L"occlusion-before-after.png",&png)==Gdiplus::Ok);
    }
    Gdiplus::GdiplusShutdown(token);
    std::vector<model_scene::Instance> many(4097,model_scene::instance(wall));
    check(renderer.render(device.Get(),many,view,128,128,occlusion,nullptr,true));
    check(!renderer.render(device.Get(),many,view,128,128,ghost));
    many.resize(16384,model_scene::instance(wall));check(renderer.render(device.Get(),many,view,128,128,occlusion,nullptr,true));
    many.resize(16385);check(!renderer.render(device.Get(),many,view,128,128,occlusion,nullptr,true));
    const D3D11_VIEWPORT sentinel{3,5,81,93,.2f,.8f};context->RSSetViewports(1,&sentinel);context->OMSetRenderTargets(1,ghost.rtv.GetAddressOf(),ghost.dsv.Get());
    check(renderer.render(device.Get(),{},view,400,400,occlusion,nullptr,true));
    D3D11_VIEWPORT after{};UINT n=1;context->RSGetViewports(&n,&after);check(std::memcmp(&sentinel,&after,sizeof(after))==0);
    model_renderer::ComPtr<ID3D11DepthStencilView> restored;context->OMGetRenderTargets(0,nullptr,&restored);check(restored.Get()==ghost.dsv.Get());context->OMSetRenderTargets(0,nullptr,nullptr);
    std::cout<<"Inventory cursor-state transitions/guards, stale-world refusal, placed deployables, foreground/background/coplanar occlusion, partial target borders, capture highlighting, all 144 original silhouettes, resize/clear/library isolation and caller state: failures="<<failures<<"\n";
    return failures?1:0;
}
