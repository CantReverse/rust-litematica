#pragma once
#include "preview_core.h"
#include "upgrade_surface.h"
namespace placement_preflight {
// Conservative local-player footprint, not engine collision approval.
inline bool foundationClearOfPlayer(const blueprint::Piece& p,blueprint::Vec3 eye) {
    const int role=preview::role(p.prefab);if(!building_piece::foundation(role))return true;
    if(!blueprint::finite(eye))return false;
    const auto v=blueprint::rotate(blueprint::inverse(p.rotation),blueprint::subtract(eye,p.position));
    if(v.y<-.3||v.y>2.7)return true;
    constexpr double margin=.35;
    if(role==building_piece::Foundation)return std::abs(v.x)>1.5+margin||std::abs(v.z)>1.5+margin;
    const blueprint::Vec3 a{-1.5,0,0},b{1.5,0,0},c{0,0,2.598076211};
    const auto cross=[](auto p0,auto p1,auto q){return (p1.x-p0.x)*(q.z-p0.z)-(p1.z-p0.z)*(q.x-p0.x);};
    if(cross(a,b,v)>=0&&cross(b,c,v)>=0&&cross(c,a,v)>=0)return false;
    const auto edge=[&](auto p0,auto p1){const double x=p1.x-p0.x,z=p1.z-p0.z,t=(std::clamp)(((v.x-p0.x)*x+(v.z-p0.z)*z)/(x*x+z*z),0.0,1.0);return std::hypot(v.x-p0.x-t*x,v.z-p0.z-t*z);};
    return (std::min)({edge(a,b),edge(b,c),edge(c,a)})>margin;
}
// Geometric rejection checks on observed BuildingBlocks, not engine approval.
inline bool supported(const blueprint::Piece& target,const std::vector<blueprint::Piece>& observed) {
    const int kind=preview::role(target.prefab);
    for(const auto& p:observed) {
        if(preview::role(p.prefab)!=0)continue;
        const auto local=blueprint::rotate(blueprint::inverse(p.rotation),blueprint::subtract(target.position,p.position));
        if(std::abs(local.y)>0.08)continue;
        const double edge=kind==0?3.0:1.5;
        const bool onEdge=(std::abs(std::abs(local.x)-edge)<0.08&&std::abs(local.z)<0.08)||
                          (std::abs(std::abs(local.z)-edge)<0.08&&std::abs(local.x)<0.08);
        if(!onEdge)continue;
        if(kind==0&&preview::orientationError(target,p)<1.0)return true;
        if(kind==1||kind==2) {
            const auto normal=blueprint::rotate(blueprint::multiply(blueprint::inverse(p.rotation),target.rotation),{1,0,0});
            if(std::abs(std::abs(normal.x*local.x+normal.z*local.z)-1.5)<0.02)return true;
        }
    }
    return false;
}
inline bool boxHit(blueprint::Vec3 a,blueprint::Vec3 b,blueprint::Vec3 low,blueprint::Vec3 high) {
    double enter=0.01,leave=0.99;
    const double av[]={a.x,a.y,a.z},bv[]={b.x,b.y,b.z},lo[]={low.x,low.y,low.z},hi[]={high.x,high.y,high.z};
    for(int i=0;i<3;++i) {
        const double d=bv[i]-av[i];
        if(std::abs(d)<1e-9){if(av[i]<lo[i]||av[i]>hi[i])return false;}
        else {double x=(lo[i]-av[i])/d,y=(hi[i]-av[i])/d;if(x>y)std::swap(x,y);enter=(std::max)(enter,x);leave=(std::min)(leave,y);if(enter>leave)return false;}
    }
    return true;
}
inline bool clear(blueprint::Vec3 eye,blueprint::Vec3 aim,const std::vector<blueprint::Piece>& observed,std::size_t support=static_cast<std::size_t>(-1)) {
    for(std::size_t i=0;i<observed.size();++i) {
        // A ray aimed at a real attachment socket may terminate on its own
        // supporting block. All other observed blocks still obstruct it.
        if(i==support)continue;
        const auto& p=observed[i];
        const auto inv=blueprint::inverse(p.rotation);
        const auto a=blueprint::rotate(inv,blueprint::subtract(eye,p.position)),b=blueprint::rotate(inv,blueprint::subtract(aim,p.position));
        for(const auto& box:building_piece::boxes(preview::role(p.prefab)))if(boxHit(a,b,box.low,box.high))return false;
    }
    return true;
}
// The joined-edge root can be inside an existing wall although the new
// triangle's top is visible from outside. Use points strictly on that future
// top for the ray, while retaining the genuine socket as the attachment and
// reach target. This never approves engine collision or server placement.
inline bool triangleSurfacePoint(const blueprint::Piece& p,blueprint::Vec3 point) {
    if(preview::role(p.prefab)!=building_piece::TriangleFoundation||!blueprint::finite(point))return false;
    const auto v=blueprint::rotate(blueprint::inverse(p.rotation),blueprint::subtract(point,p.position));
    return std::abs(v.y-.05)<.0001&&v.z>0&&v.z<2.598076211&&std::abs(v.x)<1.5-v.z/1.7320508076;
}
inline bool modelRay(const blueprint::Piece& p,blueprint::Vec3 eye,const std::vector<blueprint::Piece>& observed,std::size_t support,blueprint::Vec3& aim){
    auto twig=p;twig.grade=0;std::vector<blueprint::Vec3> points;upgrade_surface::appendSurfaces(points,twig,eye,4);
    std::sort(points.begin(),points.end(),[&](auto a,auto b){return preview::distance(a,eye)<preview::distance(b,eye);});
    for(const auto target:points)if(clear(eye,target,observed,support)){aim=target;return true;}return false;
}
inline bool attachmentRay(const blueprint::Piece& p,blueprint::Vec3 eye,blueprint::Vec3 socket,
                          const std::vector<blueprint::Piece>& observed,std::size_t support,blueprint::Vec3& aim) {
    aim=socket;if(clear(eye,socket,observed,support))return true;
    if(preview::role(p.prefab)!=building_piece::TriangleFoundation)return modelRay(p,eye,observed,support,aim);
    constexpr blueprint::Vec3 center{0,.05,.866025404};
    constexpr blueprint::Vec3 corners[]={{-1.5,.05,0},{1.5,.05,0},{0,.05,2.598076211},{0,.05,0},{-.75,.05,1.2990381055},{.75,.05,1.2990381055}};
    std::vector<blueprint::Vec3> points{center};
    for(const auto corner:corners)points.push_back(blueprint::add(center,blueprint::Vec3{(corner.x-center.x)*.8,0,(corner.z-center.z)*.8}));
    for(const auto local:points){const auto target=blueprint::add(p.position,blueprint::rotate(p.rotation,local));if(triangleSurfacePoint(p,target)&&clear(eye,target,observed,support)){aim=target;return true;}}
    return modelRay(p,eye,observed,support,aim);
}
}
