#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
static std::pair<blueprint::Vec3,blueprint::Vec3> bounds(int role) {
    blueprint::Vec3 low{1e9,1e9,1e9},high{-1e9,-1e9,-1e9};
    for(auto v:guide_mesh::get(role).vertices){low.x=(std::min)(low.x,v.x);low.y=(std::min)(low.y,v.y);low.z=(std::min)(low.z,v.z);high.x=(std::max)(high.x,v.x);high.y=(std::max)(high.y,v.y);high.z=(std::max)(high.z,v.z);}
    return {low,high};
}
int main() {
    unsigned failures=0;auto check=[&](bool value){failures+=!value;};
    const auto fixture=preview_app::file(L"custom-26.blueprint.json");auto plans=preview::world(fixture,{});check(plans.size()==26);
    const preview::Placement anchor{{21,5,-14},preview::yaw(73)};auto placed=preview::world(fixture,anchor);
    auto reimport=preview::load(blueprint::encode(placed,"C2-U1-client-string-pool"));auto roundtrip=preview::world(reimport,anchor);
    for(std::size_t i=0;i<plans.size();++i){check(preview::distance(placed[i].position,roundtrip[i].position)<1e-6);check(preview::angle(placed[i].rotation,roundtrip[i].rotation)<0.001);}
    // Asset coordinates, not guessed centred slabs: triangle positive Z,
    // ramp edge pivot along X, roofs full 3m rise, spiral stairs 1.5m rise.
    for(int r:{4,9,11}){const auto [lo,hi]=bounds(r);check(lo.z>-.001&&hi.z>2.59&&hi.z<2.61);}
    const auto [rlo,rhi]=bounds(15);check(rlo.x>-.01&&rhi.x>2.99&&rhi.x<3.01&&rlo.y<-.7&&rhi.y<.81);
    for(int r:{12,13})check(bounds(r).second.y>3.24);
    for(int r:{18,19})check(std::abs(bounds(r).second.y-1.5)<.001);
    for(int r=0;r<20;++r){const auto& m=guide_mesh::get(r);check(!m.vertices.empty()&&!m.ends.empty());unsigned start=0;for(auto end:m.ends){check(end>start+2&&end<=m.indices.size());for(auto n=start;n<end;++n)check(m.indices[n]<m.vertices.size()&&blueprint::finite(m.vertices[m.indices[n]]));start=end;}check(start==m.indices.size());}
    check(socket_catalog::excludedSocket(0,0)&&socket_catalog::excludedSocket(5,1)&&!socket_catalog::excludedSocket(5,0));
    ghost_geometry::Matrix view{};view[0]=.075;view[4]=0;view[8]=-.025;view[12]=.2;view[1]=.025;view[5]=.13;view[9]=.025;view[13]=-.35;view[10]=.003;view[15]=1;
    std::vector<preview::Match> states(plans.size());auto faces=ghost_geometry::scene(plans,states,view,1280,900,15);check(!faces.empty());
    unsigned selected=0;for(const auto& face:faces){selected+=face.selected;for(auto p:face.points)check(std::isfinite(p.x)&&std::isfinite(p.y));}check(selected>0);
    unsigned foundationTops=0,foundationSides=0;for(const auto& face:faces)if(face.foundation){const auto s=ghost_geometry::style(face);if(face.foundationTop){++foundationTops;check(s.width==3&&s.lineAlpha>=240&&s.fillAlpha>=55);}else{++foundationSides;check(s.fillAlpha==6&&s.lineAlpha==45);}}
    unsigned markedFoundations=0;for(const auto& p:plans){const auto single=ghost_geometry::scene({p},{{}},view,1280,900);const bool top=std::any_of(single.begin(),single.end(),[](const auto& face){return face.foundationTop;});if(building_piece::foundation(preview::role(p.prefab))){check(top);++markedFoundations;}else check(!top);}check(markedFoundations==5&&foundationTops>=5&&foundationSides>5);
    ghost_geometry::Face marked;marked.foundation=marked.foundationTop=true;marked.state=preview::State::Incorrect;auto style=ghost_geometry::style(marked);check(style.red==255&&style.green==45);marked.state=preview::State::NeedsUpgrade;style=ghost_geometry::style(marked);check(style.red==255&&style.green==185);marked.selected=true;style=ghost_geometry::style(marked);check(style.green==255&&style.red==90);
    auto completed=preview::match(plans,plans);check(ghost_geometry::scene(plans,completed,view,1280,900).empty());
    Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;check(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok);
    {preview_app::Canvas canvas;check(canvas.resize(1280,900));preview_app::paint(nullptr,canvas,{},faces,L"P42 | Foundation tops: bold blue rims | Foundation sides: faint\nRed = incorrect | Orange = upgrade | Green = selected action\nUser's 26-piece design; completed pieces still disappear\nOffline geometry check; live placement requires the user test");
     UINT count=0,size=0;Gdiplus::GetImageEncodersSize(&count,&size);std::vector<BYTE> buffer(size);auto* codecs=reinterpret_cast<Gdiplus::ImageCodecInfo*>(buffer.data());Gdiplus::GetImageEncoders(count,size,codecs);bool saved=false;
     Gdiplus::Bitmap bitmap(1280,900,1280*4,PixelFormat32bppPARGB,static_cast<BYTE*>(canvas.bits));for(UINT i=0;i<count;++i)if(!std::wcscmp(codecs[i].MimeType,L"image/png"))saved=bitmap.Save(L"custom-26-render-check.png",&codecs[i].Clsid,nullptr)==Gdiplus::Ok;check(saved);}
    Gdiplus::GdiplusShutdown(token);
    const auto start=std::chrono::steady_clock::now();for(unsigned i=0;i<100;++i)faces=ghost_geometry::scene(plans,states,view,1280,900);
    const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/100;
    std::cout<<"User 26-piece pose roundtrip, actual mesh coordinates, clipped render, completion hiding, foundation top styling and status colors: failures="<<failures<<" foundations="<<markedFoundations<<" top_polygons="<<foundationTops<<" faces="<<faces.size()<<" geometry_avg_ms="<<ms<<"\n";return failures?1:0;
}
