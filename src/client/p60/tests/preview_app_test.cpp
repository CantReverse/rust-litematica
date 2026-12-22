#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
#include "dx11_test.h"
int main() {
    const auto data=preview_app::file(L"input.blueprint.json");
    const auto plans=preview::world(data,{});
    auto states=preview::match(plans,plans);unsigned failures=dx11Test();

    // Reference vectors evaluated from current-v2 runtime-approved.json.
    failures+=realmDecode(0x00000000u)!=0xB2BD8D97u||listDecode(0x00000000u)!=0x5EBD4653u;
    failures+=realmDecode(0x00000001u)!=0xB2B58D97u||listDecode(0x00000001u)!=0x5EBD4633u;
    failures+=realmDecode(0xFFFFFFFFu)!=0xB2E58D97u||listDecode(0xFFFFFFFFu)!=0x5EBD4673u;
    failures+=realmDecode(0x67676767u)!=0xE6A14AE4u||listDecode(0x67676767u)!=0x69AA517Cu;
    failures+=realmDecode(0x12345678u)!=0x5EFC1EFCu||listDecode(0x12345678u)!=0x0347B751u;
    failures+=realmDecode(0xDEADBEEFu)!=0x2A62C4B1u||listDecode(0xDEADBEEFu)!=0x7474A06Fu;
    failures+=realmDecode(0x80000000u)!=0xB2B98D97u||listDecode(0x80000000u)!=0x5EBD4643u;
    for(std::uint32_t value: {0u,1u,0xffffffffu,0x67676767u,0xdeadbeefu}) failures+=realmDecode(realmEncode(value))!=value||listDecode(listEncode(value))!=value;
    U value=0,expectedValue=1234567;
    failures+=!read(reinterpret_cast<U>(&expectedValue),value)||value!=expectedValue;
    failures+=read(U(1),value)||read(U(0),value);
    void* inaccessible=VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_NOACCESS);
    if(!inaccessible)++failures;
    else {failures+=read(reinterpret_cast<U>(inaccessible),value);VirtualFree(inaccessible,0,MEM_RELEASE);}
    const auto beginReads=std::chrono::steady_clock::now();
    for(unsigned i=0;i<100000;++i)failures+=!read(reinterpret_cast<U>(&expectedValue),value)||value!=expectedValue;
    const double localMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-beginReads).count();
    const auto beginRpm=std::chrono::steady_clock::now();
    for(unsigned i=0;i<100000;++i){SIZE_T bytes=0;failures+=!ReadProcessMemory(GetCurrentProcess(),&expectedValue,&value,sizeof(value),&bytes)||bytes!=sizeof(value)||value!=expectedValue;}
    const double rpmMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-beginRpm).count();
    std::cout<<"100000 scalar reads: guarded local="<<localMs<<"ms ReadProcessMemory="<<rpmMs<<"ms (synthetic, not live scan timing)\n";
    for(const auto& door:plans)if(preview::role(door.prefab)==2) {
        auto wrong=door;wrong.prefab="assets/prefabs/building core/wall/wall.prefab";wrong.numericPrefab=2194854973u;
        failures+=preview::match({door},{wrong})[0].state!=preview::State::Incorrect;
        auto reversed=door;reversed.rotation=blueprint::multiply(door.rotation,preview::yaw(180));
        failures+=preview::match({door},{reversed})[0].state!=preview::State::Incorrect;
        wrong.position.x+=0.2;
        failures+=preview::match({door},{wrong})[0].state!=preview::State::Missing;
        auto twig=door;twig.grade=0;
        failures+=preview::match({door},{twig})[0].state!=preview::State::NeedsUpgrade;
        failures+=preview::match({door},{door})[0].state!=preview::State::Complete;
        failures+=preview::match({door},{reversed,reversed})[0].state!=preview::State::Ambiguous;
    }
    float viewport[4]{0,0,1,1};failures+=!camera_candidate::supportedViewport(viewport);
    viewport[2]=viewport[3]=2.0f/3;failures+=!camera_candidate::supportedViewport(viewport);
    viewport[2]=viewport[3]=1.0f/3;failures+=!camera_candidate::supportedViewport(viewport);
    viewport[2]=0.5f;failures+=camera_candidate::supportedViewport(viewport);
    viewport[2]=viewport[3]=0.5f;viewport[0]=0.1f;failures+=camera_candidate::supportedViewport(viewport);
    viewport[0]=0;viewport[2]=0;failures+=camera_candidate::supportedViewport(viewport);
    std::array<unsigned char,0x790> nativeCamera{};float stableProjection[16]{};
    camera_candidate::Matrices expected;camera_candidate::calculateMatrices({},{},90,16.0f/9,0.05f,2500,expected);
    std::memcpy(nativeCamera.data()+0x748,expected.projection,sizeof(expected.projection));nativeCamera[0x546]=1;
    bool explicitProjection=false;std::string projectionError;
    for(unsigned i=0;i<32;++i) {
        auto jittered=expected;jittered.projection[8]=static_cast<float>(i)*0.0001f;jittered.projection[9]=-static_cast<float>(i)*0.00005f;
        std::memcpy(nativeCamera.data()+0xB0,jittered.projection,sizeof(jittered.projection));
        failures+=!camera_candidate::nonJitteredProjection(reinterpret_cast<U>(nativeCamera.data()),stableProjection,explicitProjection,projectionError)||!explicitProjection||std::memcmp(stableProjection,expected.projection,sizeof(stableProjection));
    }
    nativeCamera[0x546]=0;failures+=!camera_candidate::nonJitteredProjection(reinterpret_cast<U>(nativeCamera.data()),stableProjection,explicitProjection,projectionError)||explicitProjection;
    frame_continuity::Camera continuity;camera_candidate::Frame sample,held;sample.position={1,2,3};
    failures+=continuity.fallback("CAMERA_INPUTS_CHANGED",1000,held);
    continuity.accept(sample,1000);
    failures+=!continuity.fallback("CAMERA_INPUTS_CHANGED",1150,held)||held.position.x!=1;
    failures+=continuity.fallback("CAMERA_INPUTS_CHANGED",1151,held);
    continuity.accept(sample,2000);
    failures+=continuity.fallback("CAMERA_WRAPPER_AND_NATIVE_IDENTITY_UNCONFIRMED",2001,held);
    failures+=continuity.fallback("CAMERA_INPUTS_CHANGED",2002,held);
    continuity.accept(sample,3000);continuity.clear();failures+=continuity.fallback("CAMERA_INPUTS_CHANGED",3001,held);
    failures+=!frame_continuity::worldFresh(true,1000,2200)||frame_continuity::worldFresh(true,1000,2201)||frame_continuity::worldFresh(false,1000,1100);
    for(const auto& s:states)failures+=s.state!=preview::State::Complete;
    for(const auto& wall:plans)if(preview::role(wall.prefab)==1||preview::role(wall.prefab)==2) {
        const blueprint::Piece* nearest=nullptr;double distance=100;
        for(const auto& p:plans)if(preview::role(p.prefab)==0){const auto d=preview::distance(wall.position,p.position);if(d<distance){nearest=&p;distance=d;}}
        const auto normal=blueprint::rotate(wall.rotation,{1,0,0}),offset=blueprint::subtract(wall.position,nearest->position);
        failures+=std::abs(distance-1.5)>0.001||std::abs(std::abs(normal.x*offset.x+normal.z*offset.z)-1.5)>0.001;
    }
    capture_test::Snapshot a,b;a.local=b.local=123;
    for(std::size_t i=0;i<plans.size();++i){capture_test::Record r;r.object=i+1;r.klass=456;r.piece=plans[i];a.records.push_back(r);b.records.push_back(r);}
    failures+=!preview_app::sameWorld(a,b);b.records[0].piece.grade=0;failures+=preview_app::sameWorld(a,b);b=a;b.error="incomplete";failures+=preview_app::sameWorld(a,b);
    camera_candidate::Matrices camera;
    auto rotation=blueprint::multiply(preview::yaw(-38),{std::sin(14*3.14159265358979323846/180),0,0,std::cos(14*3.14159265358979323846/180)});
    camera_candidate::calculateMatrices({8,7,-10},rotation,70,16.0f/9,0.05f,2500,camera);
    ghost_geometry::Matrix view{},projection{};for(unsigned i=0;i<16;++i){view[i]=camera.view[i];projection[i]=camera.projection[i];}
    std::vector<preview::Match> missing(plans.size());missing[0].state=preview::State::NeedsUpgrade;
    const auto faces=ghost_geometry::scene(plans,missing,ghost_geometry::multiply(projection,view),1280,720);
    failures+=faces.empty();
    const auto highlighted=ghost_geometry::scene(plans,missing,ghost_geometry::multiply(projection,view),1280,720,0);
    const auto onlyTarget=ghost_geometry::scene({plans[0]},{missing[0]},ghost_geometry::multiply(projection,view),1280,720);
    failures+=std::count_if(highlighted.begin(),highlighted.end(),[](const auto& face){return face.selected;})!=static_cast<std::ptrdiff_t>(onlyTarget.size());
    failures+=onlyTarget.empty();
    for(const auto& face:faces)failures+=face.selected;
    Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;failures+=Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok;
    {
        preview_app::Canvas canvas;failures+=!canvas.resize(1280,720);
        preview_app::paint(nullptr,canvas,{},faces,L"Blueprint 16 pieces | POSITIONING | Complete 0 | Upgrade 1\nF4 follow   Arrows move   PgUp/PgDn height   R rotate\nInsert lock   F2 snap   F8 JSON   F9 visibility   End unload\nSynthetic render check; live camera alignment remains untested");
        const auto* pixels=static_cast<const std::uint32_t*>(canvas.bits);unsigned alpha=0;
        failures+=(pixels[20*1280+20]>>24)<180;
        for(unsigned i=0;i<1280*720;++i)alpha+=(pixels[i]>>24)!=0;
        failures+=alpha<10000;
        preview_app::Canvas second;failures+=!second.resize(1280,720);
        const auto retained=pixels[20*1280+20];
        preview_app::paint(nullptr,second,{}, {},L"Waiting for a stable camera sample");
        failures+=pixels[20*1280+20]!=retained;
        UINT count=0,size=0;Gdiplus::GetImageEncodersSize(&count,&size);std::vector<BYTE> buffer(size);
        auto* encoders=reinterpret_cast<Gdiplus::ImageCodecInfo*>(buffer.data());Gdiplus::GetImageEncoders(count,size,encoders);
        Gdiplus::Bitmap bitmap(1280,720,1280*4,PixelFormat32bppPARGB,static_cast<BYTE*>(canvas.bits));bool saved=false;
        for(UINT i=0;i<count;++i)if(!std::wcscmp(encoders[i].MimeType,L"image/png")){saved=bitmap.Save(L"preview-render-check.png",&encoders[i].Clsid,nullptr)==Gdiplus::Ok;break;}
        failures+=!saved;std::cout<<"Rendered faces="<<faces.size()<<" nonzero alpha pixels="<<alpha<<"\n";
    }
    Gdiplus::GdiplusShutdown(token);std::cout<<"Preview import/matching/scan rejection/GDI alpha render: "<<(failures?"FAIL":"PASS")<<" (synthetic)\n";return failures?1:0;
}
