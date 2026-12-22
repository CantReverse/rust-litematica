#pragma once
#include "socket_catalog.h"
#include <unordered_map>
#include <numeric>
#include <memory>
#include "guide_mesh.generated.h"

namespace extraction_preview {
struct Selection {
    bool active=false,connected=true,projectOrigin=false;double radius=30;
    std::uint64_t seed=0;blueprint::Piece origin;std::vector<std::uint64_t> objects;
    std::shared_ptr<const std::vector<blueprint::Piece>> pieces;
    blueprint::Vec3 extent;ULONGLONG tick=0;
    std::vector<std::uint64_t> deployableObjects;
    std::shared_ptr<const std::vector<blueprint::Piece>> deployables;
    bool nearby=false;double sectionGap=.35;unsigned sections=1;
};
struct Cell {int x,y,z;bool operator==(const Cell&)const=default;};
struct Hash {std::size_t operator()(Cell c)const{return std::hash<int>{}(c.x)^(std::hash<int>{}(c.y)<<1)^(std::hash<int>{}(c.z)<<2);}};
static Cell cell(blueprint::Vec3 p){return {static_cast<int>(std::floor(p.x/.08)),static_cast<int>(std::floor(p.y/.08)),static_cast<int>(std::floor(p.z/.08))};}
struct End {std::size_t piece;const socket_catalog::Socket* socket;blueprint::Vec3 position;};
// Passive geometry, not a placement candidate: two existing foundation
// receiving faces may touch even when their outgoing roles are dummy. That
// contact still belongs in the extraction preview; the builder is unchanged.
static bool contact(const socket_catalog::Socket& s){return (s.male&&!s.maleDummy)||(s.female&&!s.femaleDummy);}
static bool floorRole(int role){return role==building_piece::Floor||role==building_piece::TriangleFloor||role==building_piece::FloorFrame||role==building_piece::TriangleFloorFrame;}
// Full-wall floor-female/3 and /4 occur at half height in the recorded
// client catalog, with femaleDummy=1. They cannot place a new floor, but an
// existing jump-up floor can remain connected there after its temporary
// half-wall is destroyed. This passive rule never changes placement filters.
static bool receiver(const socket_catalog::Socket& s,int role){return s.female&&(!s.femaleDummy||(building_piece::family(role)==1&&s.type==2&&s.block==0));}
static bool connection(const socket_catalog::Socket& source,const socket_catalog::Socket& target,int sourceRole) {
    return source.type==target.type&&source.block==target.block&&source.group==target.group&&(!target.femaleDummy||floorRole(sourceRole));
}
// Connected capture associates a deployable with the closest floor beneath
// its root, using the floor's actual convex footprint. This does not create
// placement sockets or construction candidates. Radius mode also covers
// furnaces/storage placed on terrain outside the floor footprint.
static bool supportRole(int role){return building_piece::foundation(role)||floorRole(role);}
static std::vector<blueprint::Vec3> footprint(int role) {
    std::vector<blueprint::Vec3> points(guide_mesh::get(role).vertices.begin(),guide_mesh::get(role).vertices.end());
    std::sort(points.begin(),points.end(),[](auto a,auto b){return a.x==b.x?a.z<b.z:a.x<b.x;});
    points.erase(std::unique(points.begin(),points.end(),[](auto a,auto b){return a.x==b.x&&a.z==b.z;}),points.end());
    const auto cross=[](auto a,auto b,auto c){return (b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);};
    std::vector<blueprint::Vec3> hull;
    for(auto p:points){while(hull.size()>1&&cross(hull[hull.size()-2],hull.back(),p)<=0)hull.pop_back();hull.push_back(p);}
    const auto lower=hull.size();
    for(auto i=points.rbegin()+1;i!=points.rend();++i){while(hull.size()>lower&&cross(hull[hull.size()-2],hull.back(),*i)<=0)hull.pop_back();hull.push_back(*i);}
    if(!hull.empty())hull.pop_back();return hull;
}
static bool above(blueprint::Vec3 p,const std::vector<blueprint::Vec3>& hull) {
    if(hull.size()<3||p.y<-.35||p.y>3.25)return false;
    for(std::size_t i=0;i<hull.size();++i){const auto a=hull[i],b=hull[(i+1)%hull.size()];const double cross=(b.x-a.x)*(p.z-a.z)-(b.z-a.z)*(p.x-a.x);if(cross<-.02)return false;}
    return true;
}
// Capture-only contact between the actual convex floor footprints. This joins
// selected components for export; it never creates construction/support sockets.
struct Surface {std::size_t piece;std::vector<blueprint::Vec3> polygon;blueprint::Vec3 low,high;};
static double edgeDistance(blueprint::Vec3 p,blueprint::Vec3 a,blueprint::Vec3 b){
    const double x=b.x-a.x,z=b.z-a.z,length=x*x+z*z;if(length<1e-16)return std::hypot(p.x-a.x,p.z-a.z);
    const double t=(std::clamp)(((p.x-a.x)*x+(p.z-a.z)*z)/length,0.,1.);return std::hypot(p.x-a.x-t*x,p.z-a.z-t*z);
}
static bool inside(blueprint::Vec3 p,const std::vector<blueprint::Vec3>& polygon){
    if(polygon.size()<3)return false;for(std::size_t i=0;i<polygon.size();++i){const auto a=polygon[i],b=polygon[(i+1)%polygon.size()];if((b.x-a.x)*(p.z-a.z)-(b.z-a.z)*(p.x-a.x)<-1e-6)return false;}return true;
}
static double surfaceGap(const Surface& a,const Surface& b){
    double horizontal=1e30;
    for(const auto p:a.polygon){if(inside(p,b.polygon)){horizontal=0;break;}for(std::size_t i=0;i<b.polygon.size();++i)horizontal=(std::min)(horizontal,edgeDistance(p,b.polygon[i],b.polygon[(i+1)%b.polygon.size()]));}
    for(const auto p:b.polygon){if(inside(p,a.polygon)){horizontal=0;break;}for(std::size_t i=0;i<a.polygon.size();++i)horizontal=(std::min)(horizontal,edgeDistance(p,a.polygon[i],a.polygon[(i+1)%a.polygon.size()]));}
    // Crossing edges can overlap without either polygon containing a vertex.
    const auto cross=[](auto p,auto q,auto r){return (q.x-p.x)*(r.z-p.z)-(q.z-p.z)*(r.x-p.x);};
    for(std::size_t i=0;i<a.polygon.size()&&horizontal>0;++i)for(std::size_t j=0;j<b.polygon.size();++j){const auto p=a.polygon[i],q=a.polygon[(i+1)%a.polygon.size()],r=b.polygon[j],s=b.polygon[(j+1)%b.polygon.size()];if(cross(p,q,r)*cross(p,q,s)<0&&cross(r,s,p)*cross(r,s,q)<0){horizontal=0;break;}}
    const double vertical=(std::max)({0.,a.low.y-b.high.y,b.low.y-a.high.y});return std::hypot(horizontal,vertical);
}
static void selectDeployables(Selection& out,const std::vector<blueprint::Piece>& world,const std::vector<std::uint64_t>& objects,const std::vector<blueprint::Piece>& deployables,const std::vector<std::uint64_t>& ids) {
    if(deployables.size()!=ids.size()||deployables.size()>16384)throw std::runtime_error("Deployable observations unavailable or outside limits");
    std::vector<std::size_t> selected;std::size_t comparisons=0;
    const std::set<std::uint64_t> included(out.objects.begin(),out.objects.end());
    std::array<std::vector<blueprint::Vec3>,20> footprints;
    for(int role=0;role<20;++role)if(supportRole(role))footprints[role]=footprint(role);
    for(std::size_t d=0;d<deployables.size();++d) {
        const auto& p=deployables[d];const auto* definition=deployable_catalog::find(p.prefab);
        if(!definition)continue;
        if(!ids[d]||definition->prefabId!=p.numericPrefab||p.grade!=-1||!blueprint::finite(p.position))throw std::runtime_error("Invalid deployable observation");
        blueprint::normalized(p.rotation);
        bool include=!out.connected&&preview::distance(p.position,out.origin.position)<=out.radius;
        if(out.connected) {
            double closest=1e30;std::uint64_t supporting=0;bool ambiguous=false;
            for(std::size_t b=0;b<world.size();++b) {
                const int role=preview::role(world[b].prefab);if(!supportRole(role))continue;
                if(++comparisons>20000000)throw std::runtime_error("Deployable association budget exceeded; use a smaller radius selection");
                const auto local=blueprint::rotate(blueprint::inverse(world[b].rotation),blueprint::subtract(p.position,world[b].position));
                if(!above(local,footprints[role]))continue;
                const double distance=std::abs(local.y);
                if(distance<closest-.001){closest=distance;supporting=objects[b];ambiguous=false;}
                else if(std::abs(distance-closest)<=.001&&included.contains(supporting)!=included.contains(objects[b]))ambiguous=true;
            }
            include=!ambiguous&&included.contains(supporting);
        }
        if(include)selected.push_back(d);
    }
    if(selected.size()>2048)throw std::runtime_error("Selection exceeds 2048 deployables; narrow the selection. Nothing was truncated or saved.");
    std::sort(selected.begin(),selected.end(),[&](auto a,auto b){return ids[a]<ids[b];});
    auto captured=std::make_shared<std::vector<blueprint::Piece>>();std::set<std::uint64_t> unique;
    for(auto i:selected){if(!unique.insert(ids[i]).second)throw std::runtime_error("Duplicate deployable client object");captured->push_back(deployables[i]);out.deployableObjects.push_back(ids[i]);}
    out.deployables=std::move(captured);
}
static Selection select(const std::vector<blueprint::Piece>& world,const std::vector<std::uint64_t>& objects,blueprint::Vec3 eye,const socket_catalog::Catalog& catalog,bool connected=true,double radius=30,const preview::Placement* origin=nullptr,std::uint32_t originPrefab=0,const std::vector<blueprint::Piece>& deployables={},const std::vector<std::uint64_t>& deployableObjects={},bool nearby=false,double sectionGap=.35) {
    if(world.empty()||world.size()!=objects.size()||world.size()>16384||!blueprint::finite(eye)||!std::isfinite(radius)||radius<1||radius>200)throw std::runtime_error("Extraction input unavailable or outside limits");
    if(!std::isfinite(sectionGap)||sectionGap<.05||sectionGap>1)throw std::runtime_error("Section gap must be between 0.05 and 1 metre");
    std::size_t seed=world.size();double nearest=origin?.08:15.0;
    for(std::size_t i=0;i<world.size();++i)if(building_piece::foundation(preview::role(world[i].prefab))&&(!origin||world[i].numericPrefab==originPrefab)) {
        const double d=preview::distance(world[i].position,origin?origin->position:eye);
        if(d<nearest&&(!origin||preview::orientationError(world[i],blueprint::Piece{world[i].prefab,world[i].numericPrefab,world[i].grade,origin->position,origin->rotation})<1)){nearest=d;seed=i;}
    }
    if(seed==world.size())throw std::runtime_error(origin?"Align and lock this project at its original foundation before previewing the next stage":"No visible foundation within 15m; move closer to the base");
    std::vector<std::size_t> roots(world.size());std::iota(roots.begin(),roots.end(),0);
    const auto find=[&](std::size_t i){while(roots[i]!=i){roots[i]=roots[roots[i]];i=roots[i];}return i;};
    if(connected) {
        if(!catalog.ready||catalog.definitions.size()<20)throw std::runtime_error("Complete client socket catalog required for connected extraction; retry or use radius selection");
        std::unordered_map<Cell,std::vector<End>,Hash> receiving;std::size_t budget=0,comparisons=0;
        for(std::size_t i=0;i<world.size();++i)if(const auto table=catalog.sockets.find(world[i].numericPrefab);table!=catalog.sockets.end())for(const auto& s:table->second)if(receiver(s,preview::role(world[i].prefab))){const auto p=blueprint::add(world[i].position,blueprint::rotate(world[i].rotation,s.position));receiving[cell(p)].push_back({i,&s,p});if(++budget>1000000)throw std::runtime_error("Visible socket budget exceeded");}
        for(std::size_t i=0;i<world.size();++i)if(const auto table=catalog.sockets.find(world[i].numericPrefab);table!=catalog.sockets.end())for(const auto& s:table->second)if(contact(s)){
            const auto p=blueprint::add(world[i].position,blueprint::rotate(world[i].rotation,s.position));const auto key=cell(p);
            for(int x=-1;x<=1;++x)for(int y=-1;y<=1;++y)for(int z=-1;z<=1;++z)if(const auto bin=receiving.find({key.x+x,key.y+y,key.z+z});bin!=receiving.end())for(const auto& other:bin->second){if(++comparisons>20000000)throw std::runtime_error("Visible socket contact budget exceeded; narrow extraction");if(other.piece!=i&&connection(s,*other.socket,preview::role(world[i].prefab))&&preview::distance(p,other.position)<.04){const auto a=find(i),b=find(other.piece);if(a!=b)roots[b]=a;}}
        }
    }
    std::vector<std::size_t> socketRoots;for(std::size_t i=0;i<world.size();++i)socketRoots.push_back(find(i));
    if(connected&&nearby){
        std::vector<Surface> surfaces;
        for(std::size_t i=0;i<world.size();++i){const auto& p=world[i];const int role=preview::role(p.prefab);if(!supportRole(role)||preview::distance(p.position,world[seed].position)>radius)continue;
            Surface s{i,{},p.position,p.position};
            for(auto v:footprint(role)){v.y=0;const auto point=blueprint::add(p.position,blueprint::rotate(p.rotation,v));s.polygon.push_back(point);s.low={(std::min)(s.low.x,point.x),(std::min)(s.low.y,point.y),(std::min)(s.low.z,point.z)};s.high={(std::max)(s.high.x,point.x),(std::max)(s.high.y,point.y),(std::max)(s.high.z,point.z)};}
            if(s.polygon.size()>=3)surfaces.push_back(std::move(s));
        }
        std::sort(surfaces.begin(),surfaces.end(),[](const auto& a,const auto& b){return a.low.x<b.low.x;});std::size_t budget=0;
        for(std::size_t i=0;i<surfaces.size();++i)for(std::size_t j=i+1;j<surfaces.size()&&surfaces[j].low.x<=surfaces[i].high.x+sectionGap;++j){
            const auto& a=surfaces[i];const auto& b=surfaces[j];if(find(a.piece)==find(b.piece)||a.low.y>b.high.y+sectionGap||b.low.y>a.high.y+sectionGap||a.low.z>b.high.z+sectionGap||b.low.z>a.high.z+sectionGap)continue;
            if(++budget>2000000)throw std::runtime_error("Nearby section contact budget exceeded; reduce the search radius");
            if(surfaceGap(a,b)<=sectionGap+.000001){const auto x=find(a.piece),y=find(b.piece);if(x!=y)roots[y]=x;}
        }
    }
    Selection out;out.active=true;out.connected=connected;out.nearby=connected&&nearby;out.sectionGap=sectionGap;out.radius=radius;out.projectOrigin=origin!=nullptr;out.seed=objects[seed];out.origin=world[seed];out.tick=GetTickCount64();
    if(origin){if(preview::distance(world[seed].position,origin->position)>.001)throw std::runtime_error("Snap the project origin to its original foundation before capturing a stage");out.origin.position=origin->position;out.origin.rotation=origin->rotation;}
    std::vector<std::size_t> indices{seed};const auto root=find(seed);
    for(std::size_t i=0;i<world.size();++i)if(i!=seed&&preview::role(world[i].prefab)>=0&&(connected?find(i)==root:preview::distance(world[i].position,world[seed].position)<=radius))indices.push_back(i);
    if(indices.size()>2048)throw std::runtime_error("Selection exceeds 2048 pieces; narrow the selection. Nothing was truncated or saved.");
    std::set<std::size_t> sections;for(const auto i:indices)sections.insert(socketRoots[i]);out.sections=static_cast<unsigned>(sections.size());
    std::sort(indices.begin()+1,indices.end(),[&](auto a,auto b){return objects[a]<objects[b];});
    auto pieces=std::make_shared<std::vector<blueprint::Piece>>();blueprint::Vec3 low=world[seed].position,high=low;
    for(auto i:indices){if(!objects[i])throw std::runtime_error("Selection has an invalid client object");pieces->push_back(i==seed?out.origin:world[i]);out.objects.push_back(objects[i]);const auto p=world[i].position;low={(std::min)(low.x,p.x),(std::min)(low.y,p.y),(std::min)(low.z,p.z)};high={(std::max)(high.x,p.x),(std::max)(high.y,p.y),(std::max)(high.z,p.z)};}
    out.extent=blueprint::subtract(high,low);out.pieces=pieces;
    selectDeployables(out,world,objects,deployables,deployableObjects);
    preview::load(blueprint::encode(*pieces,"C2-U1-client-string-pool",*out.deployables));return out;
}
static bool same(const Selection& a,const Selection& b) {
    if(a.deployableObjects!=b.deployableObjects||static_cast<bool>(a.deployables)!=static_cast<bool>(b.deployables))return false;
    if(a.deployables){if(a.deployables->size()!=b.deployables->size())return false;for(std::size_t i=0;i<a.deployables->size();++i){const auto& x=(*a.deployables)[i];const auto& y=(*b.deployables)[i];if(x.prefab!=y.prefab||x.numericPrefab!=y.numericPrefab||preview::distance(x.position,y.position)>.0001||preview::angle(x.rotation,y.rotation)>.001)return false;}}
    if(!a.active||!b.active||a.seed!=b.seed||a.objects!=b.objects||!a.pieces||!b.pieces||a.pieces->size()!=b.pieces->size())return false;
    for(std::size_t i=0;i<a.pieces->size();++i){const auto& x=(*a.pieces)[i];const auto& y=(*b.pieces)[i];if(x.prefab!=y.prefab||x.numericPrefab!=y.numericPrefab||x.grade!=y.grade||preview::distance(x.position,y.position)>.0001||preview::angle(x.rotation,y.rotation)>.001)return false;}return true;
}
static void verify(const Selection& selected,const std::vector<blueprint::Piece>& world,const std::vector<std::uint64_t>& objects,const socket_catalog::Catalog& catalog,const std::vector<blueprint::Piece>& deployables={},const std::vector<std::uint64_t>& deployableObjects={}) {
    const preview::Placement origin{selected.origin.position,selected.origin.rotation};
    const auto current=select(world,objects,selected.origin.position,catalog,selected.connected,selected.radius,&origin,selected.origin.numericPrefab,deployables,deployableObjects,selected.nearby,selected.sectionGap);
    if(!same(selected,current))throw std::runtime_error("Selection changed or more pieces streamed in. Refresh extraction preview and review the highlights before saving.");
}
}
