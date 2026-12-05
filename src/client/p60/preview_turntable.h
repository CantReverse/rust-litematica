#pragma once
#include "model_scene.h"
#include <vector>
#include <cmath>

namespace preview_turntable {
inline constexpr double degreesPerSecond=18.0;
struct Motion {
    std::vector<double> angles;
    int hovered=-1;
    void reset(std::size_t count){angles.assign(count,0);hovered=-1;}
    void advance(int index,double seconds){
        hovered=index;
        // Hidden/paused frames never fast-forward the preview on return.
        if(index>=0&&static_cast<std::size_t>(index)<angles.size()&&seconds>0&&seconds<=.25)
            angles[index]=std::fmod(angles[index]+degreesPerSecond*seconds,360.0);
    }
};
// A fixed orbit envelope avoids zooming or bobbing as a rectangular base turns.
// This camera affects library images only; blueprint instances remain untouched.
struct Bounds {
    blueprint::Vec3 center{};double radius=.1,upLow=1e30,upHigh=-1e30,depthLow=1e30,depthHigh=-1e30;bool valid=false;
    explicit Bounds(const std::vector<model_scene::Instance>& scene){
        blueprint::Vec3 low{1e30,1e30,1e30},high{-1e30,-1e30,-1e30};
        std::vector<blueprint::Vec3> corners;corners.reserve(scene.size()*8);
        for(const auto& i:scene)if(i.mesh>=0&&static_cast<std::size_t>(i.mesh)<model_mesh::all().size()){
            const auto& mesh=model_mesh::all()[i.mesh];
            for(unsigned n=0;n<8;++n){
                const blueprint::Vec3 v{n&1?mesh.high.x:mesh.low.x,n&2?mesh.high.y:mesh.low.y,n&4?mesh.high.z:mesh.low.z};
                const auto p=blueprint::add(i.position,blueprint::rotate(i.rotation,v));
                corners.push_back(p);
                low={(std::min)(low.x,p.x),(std::min)(low.y,p.y),(std::min)(low.z,p.z)};
                high={(std::max)(high.x,p.x),(std::max)(high.y,p.y),(std::max)(high.z,p.z)};
            }
        }
        if(low.x>high.x)return;
        valid=true;center={(low.x+high.x)/2,(low.y+high.y)/2,(low.z+high.z)/2};
        // Bound the orbit of actual mesh corners, instead of empty corners
        // of the entire base's bounding box. This keeps irregular bases large.
        for(const auto p:corners){
            const double r=std::hypot(p.x-center.x,p.z-center.z),y=p.y-center.y;radius=(std::max)(radius,r);
            upLow=(std::min)(upLow,y*.816496581-r*.577350269);upHigh=(std::max)(upHigh,y*.816496581+r*.577350269);
            depthLow=(std::min)(depthLow,-y*.577350269-r*.816496581);depthHigh=(std::max)(depthHigh,-y*.577350269+r*.816496581);
        }
    }
    ghost_geometry::Matrix matrix(double degrees,int width=600,int height=380)const{
        ghost_geometry::Matrix m{};m[15]=1;if(!valid||width<=0||height<=0)return m;
        const double angle=degrees*3.14159265358979323846/180,c=std::cos(angle),s=std::sin(angle);
        const double scale=(std::min)(width*.90/(2*radius),height*.90/(std::max)(.1,upHigh-upLow));
        const double sx=2*scale/width,sy=2*scale/height,sz=1.8/(std::max)(.1,depthHigh-depthLow);
        m[0]=.707106781*(c+s)*sx;m[8]=.707106781*(s-c)*sx;
        m[1]=-.40824829*(c-s)*sy;m[5]=.816496581*sy;m[9]=-.40824829*(s+c)*sy;
        m[2]=-.577350269*(c-s)*sz;m[6]=-.577350269*sz;m[10]=-.577350269*(s+c)*sz;
        m[12]=-(m[0]*center.x+m[8]*center.z);m[13]=-(m[1]*center.x+m[5]*center.y+m[9]*center.z)-(upLow+upHigh)*.5*sy;
        m[14]=-(m[2]*center.x+m[6]*center.y+m[10]*center.z)-(depthLow+depthHigh)*.5*sz;return m;
    }
};
}
