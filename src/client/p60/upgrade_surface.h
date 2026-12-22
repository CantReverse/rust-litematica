#pragma once
#include "model_mesh.h"
#include <mutex>

namespace upgrade_surface {
struct Face {blueprint::Vec3 a,b,c;};
inline double dot(blueprint::Vec3 a,blueprint::Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline blueprint::Vec3 scaled(blueprint::Vec3 a,double n){return {a.x*n,a.y*n,a.z*n};}
// Closest point on the actual triangle, including its edges. Never project
// onto an enclosing box: its empty corners are not foundation surfaces.
inline blueprint::Vec3 closest(const Face& f,blueprint::Vec3 p){
    const auto ab=blueprint::subtract(f.b,f.a),ac=blueprint::subtract(f.c,f.a),ap=blueprint::subtract(p,f.a);
    const double d1=dot(ab,ap),d2=dot(ac,ap);if(d1<=0&&d2<=0)return f.a;
    const auto bp=blueprint::subtract(p,f.b);const double d3=dot(ab,bp),d4=dot(ac,bp);if(d3>=0&&d4<=d3)return f.b;
    const double vc=d1*d4-d3*d2;if(vc<=0&&d1>=0&&d3<=0)return blueprint::add(f.a,scaled(ab,d1/(d1-d3)));
    const auto cp=blueprint::subtract(p,f.c);const double d5=dot(ab,cp),d6=dot(ac,cp);if(d6>=0&&d5<=d6)return f.c;
    const double vb=d5*d2-d1*d6;if(vb<=0&&d2>=0&&d6<=0)return blueprint::add(f.a,scaled(ac,d2/(d2-d6)));
    const double va=d3*d6-d5*d4;if(va<=0&&(d4-d3)>=0&&(d5-d6)>=0)return blueprint::add(f.b,scaled(blueprint::subtract(f.c,f.b),(d4-d3)/((d4-d3)+(d5-d6))));
    const double inverse=1/(va+vb+vc);return blueprint::add(f.a,blueprint::add(scaled(ab,vb*inverse),scaled(ac,vc*inverse)));
}
inline const std::vector<Face>& facets(int role,int grade){
    static std::array<std::vector<Face>,100> cache;static std::array<std::once_flag,100> once;
    static const std::vector<Face> empty;
    if(role<0||role>=20||grade<0||grade>4)return empty;
    const auto index=static_cast<std::size_t>(role*5+grade);
    std::call_once(once[index],[&]{
        const auto meshes=model_mesh::all();if(index>=meshes.size())return;const auto& mesh=meshes[index];
        for(std::size_t n=0;n+2<mesh.indices.size();n+=3){
            const Face f{mesh.vertices[mesh.indices[n]],mesh.vertices[mesh.indices[n+1]],mesh.vertices[mesh.indices[n+2]]};
            const auto ab=blueprint::subtract(f.b,f.a),ac=blueprint::subtract(f.c,f.a);
            const blueprint::Vec3 normal{ab.y*ac.z-ab.z*ac.y,ab.z*ac.x-ab.x*ac.z,ab.x*ac.y-ab.y*ac.x};
            if(dot(normal,normal)>1e-16)cache[index].push_back(f);
        }
    });return cache[index];
}
inline bool onModel(const blueprint::Piece& piece,blueprint::Vec3 world){
    if(!blueprint::finite(world))return false;
    const auto local=blueprint::rotate(blueprint::inverse(piece.rotation),blueprint::subtract(world,piece.position));
    for(const auto& face:facets(preview::role(piece.prefab),piece.grade))if(preview::distance(local,closest(face,local))<.0001)return true;
    return false;
}
inline void appendSurfaces(std::vector<blueprint::Vec3>& points,const blueprint::Piece& piece,blueprint::Vec3 eye,double maximum){
    if(!blueprint::finite(eye)||!blueprint::finite(piece.position)||!blueprint::finite(piece.rotation))return;
    const auto local=blueprint::rotate(blueprint::inverse(piece.rotation),blueprint::subtract(eye,piece.position));
    for(const auto& face:facets(preview::role(piece.prefab),piece.grade)){
        const auto center=scaled(blueprint::add(face.a,blueprint::add(face.b,face.c)),1./3);
        // Actual surfaces on every face, including rims/openings. The corner
        // samples stay inside each facet instead of extending into empty bounds.
        for(const auto v:{closest(face,local),center,blueprint::add(scaled(face.a,.85),scaled(center,.15)),blueprint::add(scaled(face.b,.85),scaled(center,.15)),blueprint::add(scaled(face.c,.85),scaled(center,.15))}){
            const auto world=blueprint::add(piece.position,blueprint::rotate(piece.rotation,v));
            if(blueprint::finite(world)&&preview::distance(world,eye)<=maximum)points.push_back(world);
        }
    }
}
inline const std::array<std::vector<Face>,5>& triangleSides(){
    static const auto faces=[](){
        std::array<std::vector<Face>,5> result;const auto meshes=model_mesh::all();
        for(int grade=0;grade<5;++grade){
            const auto index=static_cast<std::size_t>(building_piece::TriangleFoundation*5+grade);if(index>=meshes.size())continue;
            const auto& mesh=meshes[index];
            for(std::size_t n=0;n+2<mesh.indices.size();n+=3){
                const Face f{mesh.vertices[mesh.indices[n]],mesh.vertices[mesh.indices[n+1]],mesh.vertices[mesh.indices[n+2]]};
                const auto ab=blueprint::subtract(f.b,f.a),ac=blueprint::subtract(f.c,f.a);
                const blueprint::Vec3 normal{ab.y*ac.z-ab.z*ac.y,ab.z*ac.x-ab.x*ac.z,ab.x*ac.y-ab.y*ac.x};
                const double length=std::sqrt(dot(normal,normal));
                // Side facets on the current grade, including twig beams and
                // supports. Top/underside planes are handled by the old samples.
                if(std::isfinite(length)&&length>1e-8&&std::abs(normal.y)<=length*.75&&(f.a.y+f.b.y+f.c.y)/3<0)
                    result[grade].push_back(f);
            }
        }return result;
    }();return faces;
}
inline void appendTriangleSides(std::vector<blueprint::Vec3>& points,const blueprint::Piece& piece,blueprint::Vec3 eye){
    if(preview::role(piece.prefab)!=building_piece::TriangleFoundation||piece.grade<0||piece.grade>4||!blueprint::finite(eye))return;
    const auto local=blueprint::rotate(blueprint::inverse(piece.rotation),blueprint::subtract(eye,piece.position));
    // Try the player's level and several heights below the wall's base. Each
    // query is projected onto a real mesh facet; only points within 3 m survive.
    const double heights[]{(std::clamp)(local.y,-2.8,-.18),-.18,-.65,-1.5};
    for(const auto& face:triangleSides()[piece.grade]){
        for(unsigned n=0;n<std::size(heights);++n){
            if(n&&std::abs(heights[n]-heights[0])<1e-6)continue;
            const auto localPoint=closest(face,{local.x,heights[n],local.z});if(localPoint.y>=-.04)continue;
            const auto world=blueprint::add(piece.position,blueprint::rotate(piece.rotation,localPoint));
            if(blueprint::finite(world)&&preview::distance(world,eye)<=3)points.push_back(world);
        }
    }
}
}
