#include "model_mesh.h"
#include <windows.h>
#include <cstring>
#include <stdexcept>
// Read-only embedded catalog: original UVs, material slots and texture mips.
namespace model_mesh {
namespace {
struct Reader {
    const std::byte* data;std::size_t size,offset=0;
    template<class T> std::span<const T> take(std::size_t count){
        if(offset>size||count>(size-offset)/sizeof(T))throw std::runtime_error("Truncated model catalog");
        auto result=std::span<const T>(reinterpret_cast<const T*>(data+offset),count);offset+=count*sizeof(T);return result;
    }
    std::uint32_t integer(){return take<std::uint32_t>(1)[0];}
};
struct Catalog {std::vector<Mesh> meshes;std::span<const Material> materials;std::vector<Texture> textures;};
Catalog load(){
    try{
        static const int anchor=0;HMODULE module=nullptr;
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&anchor),&module))return {};
        const auto resource=FindResourceW(module,MAKEINTRESOURCEW(101),MAKEINTRESOURCEW(10));if(!resource)return {};
        const auto loaded=LoadResource(module,resource);const auto* bytes=static_cast<const std::byte*>(LockResource(loaded));const auto size=SizeofResource(module,resource);if(!bytes||size<20)return {};
        Reader r{bytes,size};const auto magic=r.take<char>(8);if(std::memcmp(magic.data(),"RLMAT050",8))return {};
        const auto meshCount=r.integer(),materialCount=r.integer(),textureCount=r.integer();if(meshCount!=144||!materialCount||materialCount>1024||textureCount>2048)return {};
        Catalog c;
        for(unsigned i=0;i<meshCount;++i){
            const auto vc=r.integer(),ic=r.integer(),gc=r.integer();if(vc>1000000||ic>3000000||gc>1024||ic%3)return {};
            const auto bounds=r.take<float>(6);const auto name=r.take<char>(r.integer());if(name.empty()||name.back()!=0)return {};
            auto vv=r.take<Vertex>(vc);auto ii=r.take<std::uint32_t>(ic);auto gg=r.take<Group>(gc);
            for(const auto& g:gg)if(g.first>ic||g.count>ic-g.first||g.material>=materialCount)return {};
            c.meshes.push_back({vv,ii,{bounds[0],bounds[1],bounds[2]},{bounds[3],bounds[4],bounds[5]},name.data(),gg});
        }
        c.materials=r.take<Material>(materialCount);
        for(const auto& m:c.materials)for(auto t:m.textures)if(t!=0xffffffffu&&t>=textureCount)return {};
        for(unsigned i=0;i<textureCount;++i){
            const auto w=r.integer(),h=r.integer(),mips=r.integer(),format=r.integer(),count=r.integer();
            if(!w||!h||w>16384||h>16384||!mips||mips>15)return {};
            auto payload=r.take<std::byte>(count);r.take<std::byte>((4-count%4)%4);c.textures.push_back({w,h,mips,format,payload});
        }
        if(r.offset!=size)return {};return c;
    }catch(...){return {};}
}
const Catalog& catalog(){static const Catalog c=load();return c;}
static_assert(sizeof(Vertex)==72&&sizeof(Group)==12&&sizeof(Material)==80);
}
std::span<const Mesh> all(){return catalog().meshes;}
std::span<const Material> materials(){return catalog().materials;}
std::span<const Texture> textures(){return catalog().textures;}
}
