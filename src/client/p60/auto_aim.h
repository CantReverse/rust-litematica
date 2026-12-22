#pragma once
#include "preview_core.h"
#include "placement_preflight.h"

// Input-only trial. No placement, upgrade, tool-selection or RPC calls.
namespace auto_aim {
inline blueprint::Vec3 point(const blueprint::Piece& p) {
    auto result=p.position;
    const int kind=preview::role(p.prefab);
    result.y+=(kind==1||kind==2)?1.5:0.05;
    return result;
}
inline int select(const std::vector<blueprint::Piece>& plans,
                  const std::vector<preview::Match>& matches,blueprint::Vec3 eye,const std::vector<blueprint::Piece>& observed={}) {
    if(plans.size()!=matches.size()||!blueprint::finite(eye))return -1;
    int chosen=-1;double best=1e9;
    for(std::size_t i=0;i<plans.size();++i) {
        if(matches[i].state!=preview::State::Missing)continue;
        const int kind=preview::role(plans[i].prefab);
        if(kind<0||kind>2)continue;
        const double distance=preview::distance(point(plans[i]),eye);
        // Candidate search radius only; not a server reach/LOS/placement approval.
        if(!std::isfinite(distance)||distance>4.0||distance<0.2)continue;
        if(!placement_preflight::supported(plans[i],observed)||!placement_preflight::clear(eye,point(plans[i]),observed))continue;
        const double score=distance+(kind==0?0:10);
        if(score<best){best=score;chosen=static_cast<int>(i);}
    }
    return chosen;
}
inline bool eligible(const blueprint::Piece& plan,const preview::Match& match,blueprint::Vec3 eye) {
    const double d=preview::distance(point(plan),eye);
    return match.state==preview::State::Missing&&preview::role(plan.prefab)>=0&&preview::role(plan.prefab)<=2&&std::isfinite(d)&&d>=0.2&&d<=4.0;
}
// Keep the current target while walking/turning, except when a foundation
// becomes available or the target is built, invalidated, or leaves the radius.
inline int next(int current,const std::vector<blueprint::Piece>& plans,const std::vector<preview::Match>& matches,blueprint::Vec3 eye,const std::vector<blueprint::Piece>& observed={}) {
    const int best=select(plans,matches,eye,observed);
    if(plans.size()!=matches.size())return -1;
    if(current<0||static_cast<std::size_t>(current)>=plans.size()||!eligible(plans[current],matches[current],eye)||!placement_preflight::supported(plans[current],observed)||!placement_preflight::clear(eye,point(plans[current]),observed))return best;
    if(best>=0&&preview::role(plans[best].prefab)==0&&preview::role(plans[current].prefab)!=0)return best;
    return current;
}
struct Error { double yaw=0,pitch=0;bool valid=false; };
inline Error error(blueprint::Vec3 eye,blueprint::Vec3 forward,blueprint::Vec3 target) {
    auto d=blueprint::subtract(target,eye);
    if(!blueprint::finite(d)||!blueprint::finite(forward)||preview::distance(eye,target)<0.2)return {};
    const double h=std::hypot(d.x,d.z),f=std::hypot(forward.x,forward.z);
    if(h<1e-5||f<1e-5)return {};
    constexpr double degrees=180.0/3.14159265358979323846;
    return {std::remainder((std::atan2(d.x,d.z)-std::atan2(forward.x,forward.z))*degrees,360.0),
        (std::atan2(d.y,h)-std::atan2(forward.y,f))*degrees,true};
}
inline long step(double degrees) {
    if(std::abs(degrees)<0.35)return 0;
    const double gain=std::abs(degrees)>10?1.2:0.6;
    return static_cast<long>(std::copysign((std::min)(24.0,(std::max)(1.0,std::abs(degrees)*gain)),degrees));
}
}
