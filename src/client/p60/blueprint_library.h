#pragma once
#include "ghost_geometry.h"
#include "model_scene.h"
#include "base_project.h"
#include <filesystem>
#include <memory>
#include <fstream>
#include <mutex>

namespace blueprint_library {
namespace fs=std::filesystem;
static std::string utf8(const std::wstring& s){const int n=WideCharToMultiByte(CP_UTF8,0,s.data(),static_cast<int>(s.size()),nullptr,0,nullptr,nullptr);std::string out(n,'\0');if(n)WideCharToMultiByte(CP_UTF8,0,s.data(),static_cast<int>(s.size()),out.data(),n,nullptr,nullptr);return out;}
static preview::Blueprint read(const fs::path& path){return base_project::read(path).project.stages.back().blueprint;}
struct ThumbnailFace {std::vector<ghost_geometry::Vertex> points;double depth=0;float shade=1;};
struct Entry {fs::path path;std::string title,error;unsigned pieces=0,foundations=0,stages=1,deployables=0;bool staged=false;std::vector<ThumbnailFace> thumbnail;std::vector<model_scene::Instance> models;};
struct Collection {fs::path directory;std::vector<Entry> entries;std::string error;};
static std::vector<ThumbnailFace> thumbnail(const preview::Blueprint& b) {
    auto pieces=preview::world(b,{});
    // Library-only visibility. Do not mutate the blueprint or in-world guides.
    std::erase_if(pieces,[](const auto& p){return building_piece::foundation(preview::role(p.prefab));});
    if(pieces.size()>512)pieces.resize(512);
    double left=1e30,right=-1e30,top=1e30,bottom=-1e30;
    const auto project=[](blueprint::Vec3 p){return blueprint::Vec3{(p.x-p.z)*.707106781,(p.x+p.z)*.40824829-p.y*.81649658,(p.x+p.z+p.y)*.577350269};};
    for(const auto& p:pieces)for(auto v:guide_mesh::get(preview::role(p.prefab)).vertices){const auto q=project(blueprint::add(p.position,blueprint::rotate(p.rotation,v)));left=(std::min)(left,q.x);right=(std::max)(right,q.x);top=(std::min)(top,q.y);bottom=(std::max)(bottom,q.y);}
    if(!std::isfinite(left)||left>right)return {};
    const double scale=(std::min)(280.0/(std::max)(1.0,right-left),170.0/(std::max)(1.0,bottom-top));std::vector<ThumbnailFace> faces;
    for(const auto& p:pieces){
        const auto& mesh=guide_mesh::get(preview::role(p.prefab));unsigned start=0;
        for(auto end:mesh.ends){
            ThumbnailFace f;std::vector<blueprint::Vec3> vertices;
            for(unsigned i=start;i<end;++i){
                const auto world=blueprint::add(p.position,blueprint::rotate(p.rotation,mesh.vertices[mesh.indices[i]]));
                vertices.push_back(world);const auto q=project(world);
                f.points.push_back({150+(q.x-(left+right)/2)*scale,95+(q.y-(top+bottom)/2)*scale});f.depth+=q.z;
            }
            start=end;if(vertices.size()<3)continue;
            const auto a=blueprint::subtract(vertices[1],vertices[0]),c=blueprint::subtract(vertices[2],vertices[0]);
            const blueprint::Vec3 n{a.y*c.z-a.z*c.y,a.z*c.x-a.x*c.z,a.x*c.y-a.y*c.x};
            const double length=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);
            if(length>1e-9)f.shade=static_cast<float>(.66+(.10*std::abs(n.x)+.26*std::abs(n.y)+.02*std::abs(n.z))/length);
            f.depth/=f.points.size();faces.push_back(std::move(f));
        }
    }
    // Camera faces the positive diagonal: draw distant faces first so opaque
    // surfaces hide the internal structure instead of building a wire tangle.
    std::stable_sort(faces.begin(),faces.end(),[](const auto& a,const auto& c){return a.depth<c.depth;});return faces;
}
static std::shared_ptr<const Collection> scan(const fs::path& directory){auto c=std::make_shared<Collection>();c->directory=directory;try{std::vector<fs::path> paths;for(const auto& e:fs::directory_iterator(directory))if(e.is_regular_file()&&!e.is_symlink()&&e.path().extension()==L".json")paths.push_back(e.path());std::sort(paths.begin(),paths.end());std::uintmax_t total=0;for(const auto& p:paths){if(c->entries.size()>=128){c->error="Showing the first 128 JSON files";break;}Entry e;e.path=p;e.title=utf8(p.filename().wstring());try{const auto n=fs::file_size(p);total+=n;if(total>64*1024*1024){c->error="Library scan reached its 64 MiB budget";break;}auto document=base_project::read(p);e.staged=document.staged;if(e.staged)e.title=document.project.name;e.stages=static_cast<unsigned>(document.project.stages.size());const auto& b=document.project.stages.back().blueprint;e.pieces=static_cast<unsigned>(b.pieces.size());e.deployables=static_cast<unsigned>(b.deployables.size());for(const auto& piece:b.pieces)e.foundations+=building_piece::foundation(preview::role(piece.piece.prefab));e.thumbnail=thumbnail(b);e.models=model_scene::thumbnail(b);}catch(const std::exception& error){e.error=error.what();}c->entries.push_back(std::move(e));}}catch(const std::exception& error){c->error=error.what();}return c;}
enum class EventKind {Select,Refresh,Clear,Transform,ExtractPreview,ExtractCancel,SavePlain,SaveProject,AppendStage,SelectStage};
struct Event {EventKind kind;fs::path path;blueprint::Vec3 position;double yaw=0;std::string name,stageName;bool connected=true,projectOrigin=true;double radius=30;std::size_t stageIndex=0;bool nearby=false;double sectionGap=.35;};
inline std::mutex eventMutex;inline std::vector<Event> events;
static void post(Event e){std::lock_guard<std::mutex> lock(eventMutex);if(events.size()<32)events.push_back(std::move(e));}
static std::vector<Event> take(){std::lock_guard<std::mutex> lock(eventMutex);std::vector<Event> result;result.swap(events);return result;}
}


