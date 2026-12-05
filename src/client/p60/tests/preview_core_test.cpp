#include "ghost_geometry.h"
#include <fstream>
#include <iostream>

static std::string readFile(const char* path) {
    std::ifstream f(path,std::ios::binary); if (!f) throw std::runtime_error("Test blueprint file unavailable");
    return {std::istreambuf_iterator<char>(f),{}};
}
int main(int argc,char** argv) {
    try {
        if (argc!=2) throw std::runtime_error("Expected actual blueprint path");
        unsigned failures=0;
        const auto source=readFile(argv[1]); const auto data=preview::load(source);
        failures+=data.pieces.size()!=16;
        const preview::Placement anchor{{30,2,-12},preview::yaw(73)};
        const auto plans=preview::world(data,anchor);
        auto existing=plans;
        for (const auto& m:preview::match(plans,existing)) failures+=m.state!=preview::State::Complete;
        existing[3].grade=0;
        failures+=preview::match(plans,existing)[3].state!=preview::State::NeedsUpgrade;
        existing[3].grade=4;
        failures+=preview::match(plans,existing)[3].state!=preview::State::Complete;
        existing=plans; existing[5].position.x+=0.2;
        failures+=preview::match(plans,existing)[5].state!=preview::State::Missing;
        existing=plans; existing[5].rotation=blueprint::multiply(existing[5].rotation,preview::yaw(180));
        // A wall on the correct socket with the wrong orientation is an incorrect piece in P60.
        failures+=preview::match(plans,existing)[5].state!=preview::State::Incorrect;
        existing=plans; existing[0].rotation=blueprint::multiply(existing[0].rotation,preview::yaw(90));
        failures+=preview::match(plans,existing)[0].state!=preview::State::Complete;
        existing=plans; existing.push_back(plans[0]);
        failures+=preview::match(plans,existing)[0].state!=preview::State::Ambiguous;
        auto twoPlans=std::vector<blueprint::Piece>{plans[0],plans[0]}; twoPlans[1].position.x+=0.03;
        const auto conflicts=preview::match(twoPlans,{plans[0]});
        failures+=conflicts[0].state!=preview::State::Ambiguous||conflicts[1].state!=preview::State::Ambiguous;
        for (const std::string malformed:{"{}","{\"x\":1,\"x\":2}","[NaN]","[1e999]","[01]","[1.]","true false","\"\\uD800\""}) {
            try { preview::load(malformed); ++failures; } catch (const std::runtime_error&) {}
        }
        auto bad=source; const auto at=bad.find("\"id\":\"piece-002\"");
        if (at==std::string::npos) throw std::runtime_error("Fixture ID unavailable");
        bad.replace(at,std::strlen("\"id\":\"piece-002\""),"\"id\":\"piece-001\"");
        try { preview::load(bad); ++failures; } catch (const std::runtime_error&) {}
        ghost_geometry::Matrix identity{}; for (unsigned i=0;i<4;++i) identity[i*5]=1;
        const auto point=ghost_geometry::project(identity,{0.5,-0.25,0});
        failures+=point.x!=0.5||point.y!=-0.25||point.w!=1;
        failures+=!ghost_geometry::clip({{0,0,0,-1},{1,0,0,-1},{0,1,0,-1}}).empty();
        const auto crossing=ghost_geometry::clip({{-2,0,0,1},{0,0.5,0,1},{0,-0.5,0,1}});
        failures+=crossing.size()<3;
        for (const auto& v:crossing) failures+=v.x<-v.w-1e-10||v.x>v.w+1e-10;
        auto allDone=preview::match(plans,plans);
        failures+=!ghost_geometry::scene(plans,allDone,identity,800,600).empty();
        std::cout<<"Blueprint import, transforms, matching and clipping completed with "<<failures<<" failures.\n";
        return failures?1:0;
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
