#pragma once
#include "preview_core.h"
#include <array>
#include "guide_mesh.generated.h"

namespace ghost_geometry {
using Matrix=std::array<double,16>;
struct Clip { double x=0,y=0,z=0,w=1; };
struct Vertex { double x=0,y=0; };
struct Face { std::vector<Vertex> points; double depth=0; preview::State state=preview::State::Missing; bool selected=false,foundation=false,foundationTop=false,extraction=false,deployable=false; };
struct Style { unsigned red=50,green=215,blue=255,fillAlpha=24,lineAlpha=155;float width=1.2f; };
static Style style(const Face& face) {
    Style s;
    switch(face.state){case preview::State::Incorrect:s.red=255;s.green=45;s.blue=45;break;case preview::State::NeedsUpgrade:s.red=255;s.green=185;s.blue=45;break;case preview::State::Ambiguous:s.red=244;s.green=80;s.blue=220;break;default:break;}
    if(face.foundation){s.fillAlpha=6;s.lineAlpha=45;}
    if(face.foundationTop){s.fillAlpha=55;s.lineAlpha=245;s.width=3.0f;if(face.state==preview::State::Missing){s.red=105;s.green=165;s.blue=255;}}
    if(face.extraction){s.red=255;s.green=220;s.blue=50;s.fillAlpha=32;s.lineAlpha=245;s.width=face.foundationTop?3.0f:2.0f;}
    if(face.deployable){s.red=80;s.green=185;s.blue=255;s.fillAlpha=20;s.lineAlpha=235;s.width=2.0f;}
    if(face.selected){s.red=90;s.green=255;s.blue=90;s.fillAlpha=65;s.lineAlpha=255;s.width=3.0f;}
    return s;
}
static Matrix multiply(const Matrix& a,const Matrix& b) {
    Matrix m{};
    for (unsigned col=0;col<4;++col) for (unsigned row=0;row<4;++row)
        for (unsigned k=0;k<4;++k) m[col*4+row]+=a[k*4+row]*b[col*4+k];
    return m;
}
static Clip project(const Matrix& m,blueprint::Vec3 p) {
    return {m[0]*p.x+m[4]*p.y+m[8]*p.z+m[12],m[1]*p.x+m[5]*p.y+m[9]*p.z+m[13],
            m[2]*p.x+m[6]*p.y+m[10]*p.z+m[14],m[3]*p.x+m[7]*p.y+m[11]*p.z+m[15]};
}
static double plane(const Clip& p,unsigned index) {
    switch (index) {
    case 0:return p.w-0.05; case 1:return p.x+p.w; case 2:return p.w-p.x;
    case 3:return p.y+p.w; case 4:return p.w-p.y; case 5:return p.z+p.w; default:return p.w-p.z;
    }
}
static std::vector<Clip> clip(std::vector<Clip> points) {
    for (unsigned p=0;p<7&&!points.empty();++p) {
        std::vector<Clip> next;
        auto a=points.back(); double da=plane(a,p);
        for (const auto& b:points) {
            const double db=plane(b,p);
            if ((da>=0)!=(db>=0)) {
                const double t=da/(da-db);
                next.push_back({a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t,a.w+(b.w-a.w)*t});
            }
            if (db>=0) next.push_back(b);
            a=b; da=db;
        }
        points=std::move(next);
    }
    return points;
}
static void box(std::vector<Face>& faces,const blueprint::Piece& piece,blueprint::Vec3 low,blueprint::Vec3 high,
                const Matrix& matrix,int width,int height,preview::State state) {
    std::array<Clip,8> vertices;
    for (unsigned i=0;i<8;++i) {
        const blueprint::Vec3 local{i&1?high.x:low.x,i&2?high.y:low.y,i&4?high.z:low.z};
        vertices[i]=project(matrix,blueprint::add(piece.position,blueprint::rotate(piece.rotation,local)));
    }
    static constexpr unsigned orders[6][4]={{0,1,3,2},{4,6,7,5},{0,4,5,1},{2,3,7,6},{0,2,6,4},{1,5,7,3}};
    for (const auto& order:orders) {
        auto polygon=clip({vertices[order[0]],vertices[order[1]],vertices[order[2]],vertices[order[3]]});
        if (polygon.size()<3) continue;
        Face face; face.state=state;
        for (const auto& p:polygon) {
            face.points.push_back({(p.x/p.w+1)*width/2,(1-p.y/p.w)*height/2});
            face.depth+=p.z/p.w;
        }
        face.depth/=polygon.size(); faces.push_back(std::move(face));
    }
}
static void polygon(std::vector<Face>& faces,const blueprint::Piece& p,const std::vector<blueprint::Vec3>& points,const Matrix& matrix,int width,int height,preview::State state) {
    std::vector<Clip> vertices;for(auto point:points)vertices.push_back(project(matrix,blueprint::add(p.position,blueprint::rotate(p.rotation,point))));
    auto clipped=clip(std::move(vertices));if(clipped.size()<3)return;Face face;face.state=state;
    for(const auto& v:clipped){face.points.push_back({(v.x/v.w+1)*width/2,(1-v.y/v.w)*height/2});face.depth+=v.z/v.w;}
    face.depth/=clipped.size();faces.push_back(std::move(face));
}
static void prism(std::vector<Face>& faces,const blueprint::Piece& p,const std::vector<blueprint::Vec3>& footprint,double thickness,const Matrix& matrix,int width,int height,preview::State state) {
    auto top=footprint;for(auto& v:top)v.y+=thickness;polygon(faces,p,footprint,matrix,width,height,state);polygon(faces,p,top,matrix,width,height,state);
    for(std::size_t i=0;i<top.size();++i){const auto j=(i+1)%top.size();polygon(faces,p,{footprint[i],footprint[j],top[j],top[i]},matrix,width,height,state);}
}
static std::vector<Face> scene(const std::vector<blueprint::Piece>& plans,const std::vector<preview::Match>& states,
                                 const Matrix& matrix,int width,int height,int selected=-1) {
    if (plans.size()!=states.size()) throw std::runtime_error("Preview state count mismatch");
    std::vector<Face> faces;
    for (std::size_t i=0;i<plans.size();++i) {
        if (states[i].state==preview::State::Complete) continue;
        const auto& p=plans[i]; const auto state=states[i].state;
        const auto firstFace=faces.size();
        const auto& mesh=guide_mesh::get(preview::role(p.prefab));unsigned start=0;
        for(const auto end:mesh.ends) {
            std::vector<blueprint::Vec3> points;points.reserve(end-start);
            for(auto n=start;n<end;++n)points.push_back(mesh.vertices[mesh.indices[n]]);
            const auto first=faces.size();polygon(faces,p,points,matrix,width,height,state);
            if(first!=faces.size()&&building_piece::foundation(preview::role(p.prefab))){faces.back().foundation=true;faces.back().foundationTop=std::all_of(points.begin(),points.end(),[](auto v){return v.y>0.09;});}
            start=end;
        }
        if(static_cast<int>(i)==selected)for(auto n=firstFace;n<faces.size();++n)faces[n].selected=true;
    }
    std::sort(faces.begin(),faces.end(),[](const Face& a,const Face& b) { return a.depth>b.depth; });
    return faces;
}
static std::vector<Face> extractionScene(const std::vector<blueprint::Piece>& pieces,const Matrix& matrix,int width,int height){const std::vector<preview::Match> states(pieces.size());auto faces=scene(pieces,states,matrix,width,height,0);for(auto& f:faces)f.extraction=true;return faces;}
static void deployableBounds(std::vector<Face>& faces,const std::vector<blueprint::Piece>& pieces,const Matrix& matrix,int width,int height) {
    for(const auto& p:pieces)if(const auto* d=deployable_catalog::find(p.prefab)) {
        const auto start=faces.size();box(faces,p,blueprint::subtract(d->center,d->extent),blueprint::add(d->center,d->extent),matrix,width,height,preview::State::Missing);
        for(auto i=start;i<faces.size();++i)faces[i].deployable=true;
    }
    std::sort(faces.begin(),faces.end(),[](const auto& a,const auto& b){return a.depth>b.depth;});
}
}
