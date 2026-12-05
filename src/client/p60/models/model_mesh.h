#pragma once
#include "preview_core.h"
#include <span>

namespace model_mesh {
struct Vertex {float x,y,z,nx,ny,nz,tx,ty,tz,tw,u,v,u2,v2,r,g,b,a;operator blueprint::Vec3() const{return {x,y,z};}};
struct Group {std::uint32_t first,count,material;};
struct Material {std::uint32_t textures[4];float uv[4],color[4],surface[4],flags[4];};
struct Texture {std::uint32_t width,height,mips,format;std::span<const std::byte> data;};
struct Mesh {std::span<const Vertex> vertices;std::span<const std::uint32_t> indices;blueprint::Vec3 low,high;const char* source;std::span<const Group> groups;};
std::span<const Mesh> all();
std::span<const Material> materials();
std::span<const Texture> textures();
inline int index(const blueprint::Piece& p){
    const int role=building_piece::role(p.prefab);
    if(role>=0)return role*5+(std::clamp)(p.grade,0,4);
    for(std::size_t i=0;i<deployable_catalog::definitions.size();++i)if(p.prefab==deployable_catalog::definitions[i].path)return 100+static_cast<int>(i);
    return -1;
}
inline const Mesh* find(const blueprint::Piece& p){const int i=index(p);return i>=0&&static_cast<std::size_t>(i)<all().size()?&all()[i]:nullptr;}
}
