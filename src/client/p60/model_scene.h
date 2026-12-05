#pragma once
#include "model_mesh.h"
#include "ghost_geometry.h"
#include "model_surface.h"
#include "ghost_settings.h"

namespace model_scene {
struct Instance {int mesh=-1;blueprint::Vec3 position;blueprint::Quat rotation;std::array<float,4> color{.2f,.84f,1,.72f};unsigned layer=0;float accent=0;float focus=0;unsigned identity=0;};
inline Instance instance(const blueprint::Piece& p,preview::State state=preview::State::Missing,bool selected=false,bool capture=false,bool opaque=false){
    Instance i;i.mesh=model_mesh::index(p);i.position=p.position;i.rotation=blueprint::normalized(p.rotation);
    ghost_geometry::Face face;face.state=state;face.selected=selected;face.extraction=capture;face.deployable=i.mesh>=100;
    const auto s=ghost_geometry::style(face);i.color={s.red/255.f,s.green/255.f,s.blue/255.f,selected?.88f:face.deployable?.82f:.72f};
    i.accent=selected?1.f:face.deployable?.85f:capture?.65f:state==preview::State::Missing?0.f:.85f;
    i.layer=selected?2u:face.deployable?1u:0u;
    if(!capture){i.color[3]=selected?.94f:ghost_settings::opacity();i.focus=selected?1.f:0.f;}
    if(opaque){i.layer=0;i.accent=0;i.focus=0;i.color=face.deployable?std::array<float,4>{.45f,.72f,.87f,1}:std::array<float,4>{1,1,1,1};}
    return i;
}
inline std::vector<Instance> thumbnail(const preview::Blueprint& b){
    std::vector<Instance> result;unsigned buildings=0,deployables=0;
    for(const auto& p:b.pieces)if(!building_piece::foundation(preview::role(p.piece.prefab))&&buildings++<512)result.push_back(instance(p.piece,preview::State::Missing,false,false,true));
    for(const auto& p:b.deployables)if(deployables++<512)result.push_back(instance(p.piece,preview::State::Missing,false,false,true));
    return result;
}
inline ghost_geometry::Matrix fit(const std::vector<Instance>& instances,int width,int height,double padding=.90,double verticalOffset=0){
    double lo[3]{1e30,1e30,1e30},hi[3]{-1e30,-1e30,-1e30};
    for(const auto& i:instances)if(i.mesh>=0&&static_cast<std::size_t>(i.mesh)<model_mesh::all().size()){
        const auto& m=model_mesh::all()[i.mesh];
        for(unsigned n=0;n<8;++n){
            const blueprint::Vec3 v{n&1?m.high.x:m.low.x,n&2?m.high.y:m.low.y,n&4?m.high.z:m.low.z};
            const auto p=blueprint::add(i.position,blueprint::rotate(i.rotation,v));
            const double q[]{(p.x-p.z)*.707106781,p.y*.816496581-(p.x+p.z)*.40824829,-(p.x+p.y+p.z)*.577350269};
            for(unsigned k=0;k<3;++k){lo[k]=(std::min)(lo[k],q[k]);hi[k]=(std::max)(hi[k],q[k]);}
        }
    }
    ghost_geometry::Matrix m{};m[15]=1;if(lo[0]>hi[0])return m;
    const double scale=(std::min)(width*padding/(std::max)(.1,hi[0]-lo[0]),height*padding/(std::max)(.1,hi[1]-lo[1]));
    const double sx=2*scale/width,sy=2*scale/height,sz=1.8/(std::max)(.1,hi[2]-lo[2]);
    m[0]=.707106781*sx;m[8]=-.707106781*sx;m[1]=-.40824829*sy;m[5]=.816496581*sy;m[9]=-.40824829*sy;
    m[2]=m[6]=m[10]=-.577350269*sz;m[12]=-(lo[0]+hi[0])*.5*sx;m[13]=-(lo[1]+hi[1])*.5*sy+verticalOffset;m[14]=-(lo[2]+hi[2])*.5*sz;return m;
}
}
