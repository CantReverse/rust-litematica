#pragma once
#include <cmath>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <locale>
#include <stdexcept>
#include <cstdint>

// Portable data and mathematics only: no process pointers or memory offsets.
namespace blueprint {
struct Vec3 { double x=0, y=0, z=0; };
struct Quat { double x=0, y=0, z=0, w=1; };
struct Piece { std::string prefab; std::uint32_t numericPrefab=0; int grade=-1; Vec3 position; Quat rotation; };
inline bool finite(Vec3 v) { return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z); }
inline bool finite(Quat q) { return std::isfinite(q.x)&&std::isfinite(q.y)&&std::isfinite(q.z)&&std::isfinite(q.w); }
inline double norm2(Quat q) { return q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w; }
inline Quat normalized(Quat q) {
    const double n=norm2(q);
    if (!finite(q)||n<0.99||n>1.01) throw std::runtime_error("invalid quaternion");
    const double s=1.0/std::sqrt(n);
    q={q.x*s,q.y*s,q.z*s,q.w*s};
    if (q.w<0 || (q.w==0 && (q.x<0 || (q.x==0 && (q.y<0 || (q.y==0 && q.z<0)))))) q={-q.x,-q.y,-q.z,-q.w};
    return q;
}
inline Quat multiply(Quat a,Quat b) { return {a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w,a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z}; }
inline Quat inverse(Quat q) { q=normalized(q); return {-q.x,-q.y,-q.z,q.w}; }
inline Vec3 add(Vec3 a,Vec3 b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline Vec3 subtract(Vec3 a,Vec3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline Vec3 rotate(Quat q,Vec3 v) {
    q=normalized(q);
    const Quat r=multiply(multiply(q,{v.x,v.y,v.z,0}),{-q.x,-q.y,-q.z,q.w});
    return {r.x,r.y,r.z};
}
inline Piece relative(const Piece& p,const Piece& origin) {
    if (!finite(p.position)||!finite(origin.position)) throw std::runtime_error("invalid position");
    Piece r=p; r.position=rotate(inverse(origin.rotation),subtract(p.position,origin.position));
    r.rotation=normalized(multiply(inverse(origin.rotation),normalized(p.rotation))); return r;
}
inline std::string quote(const std::string& s) {
    std::ostringstream o; o<<'"';
    for (unsigned char c:s) {
        if (c=='"'||c=='\\') o<<'\\'<<static_cast<char>(c);
        else if (c<32) o<<"\\u00"<<std::hex<<std::setw(2)<<std::setfill('0')<<static_cast<unsigned>(c)<<std::dec;
        else o<<static_cast<char>(c);
    }
    o<<'"'; return o.str();
}
inline void vec(std::ostream& o,Vec3 v) { o<<'['<<v.x<<','<<v.y<<','<<v.z<<']'; }
inline void quat(std::ostream& o,Quat q) { o<<'['<<q.x<<','<<q.y<<','<<q.z<<','<<q.w<<']'; }
inline bool canonicalPath(const std::string& s) {
    if (s.size()<15 || s.size()>1024 || s.compare(0,7,"assets/") || s.compare(s.size()-7,7,".prefab")) return false;
    if (s.find("//")!=std::string::npos || s.find("..")!=std::string::npos) return false;
    for (unsigned char c:s) if (c<32 || c>=127 || c=='\\') return false;
    return true;
}
inline std::string encode(const std::vector<Piece>& world,const std::string& profile,const std::vector<Piece>& deployables={}) {
    if (world.empty()) throw std::runtime_error("empty selection");
    std::ostringstream o; o.imbue(std::locale::classic()); o<<std::setprecision(17);
    o<<"{\"schema\":\"rust-litematica.blueprint\",\"version\":"<<(deployables.empty()?1:2)<<",\"validation_status\":\"experimental_pending_runtime_comparison\",\"units\":\"metres\",\"axes\":\"Unity X-right Y-up Z-forward\",\"quaternion_order\":\"xyzw\",\"origin_piece\":\"piece-001\",\"catalog_profile\":"<<quote(profile)<<",\"scope\":\"Client-visible building blocks and allowlisted deployable placements; no skins or contents; deployables are capture-only\",\"pieces\":[";
    for (std::size_t i=0;i<world.size();++i) {
        const auto& p=world[i];
        if (!canonicalPath(p.prefab)||!p.numericPrefab||p.grade<0||p.grade>4) throw std::runtime_error("invalid piece identity or grade");
        const Piece r=relative(p,world.front());
        if (i) o<<',';
        o<<"{\"id\":\"piece-"<<std::setw(3)<<std::setfill('0')<<i+1<<"\",\"prefab\":"<<quote(p.prefab)<<",\"numeric_prefab_id\":"<<p.numericPrefab<<",\"grade\":"<<p.grade<<",\"relative_position\":";
        vec(o,r.position); o<<",\"relative_rotation\":"; quat(o,r.rotation); o<<'}';
    }
    o<<']';
    if(!deployables.empty()) {
        if(deployables.size()>2048)throw std::runtime_error("Deployable selection exceeds 2048 placements");
        o<<",\"deployables\":[";
        for(std::size_t i=0;i<deployables.size();++i) {
            const auto& p=deployables[i];
            if(!canonicalPath(p.prefab)||!p.numericPrefab||p.grade!=-1)throw std::runtime_error("Invalid capture-only deployable identity");
            const auto r=relative(p,world.front());if(i)o<<',';
            o<<"{\"id\":\"deployable-"<<std::setw(3)<<std::setfill('0')<<i+1<<"\",\"prefab\":"<<quote(p.prefab)<<",\"numeric_prefab_id\":"<<p.numericPrefab<<",\"relative_position\":";
            vec(o,r.position);o<<",\"relative_rotation\":";quat(o,r.rotation);o<<'}';
        }
        o<<']';
    }
    o<<"}\n"; return o.str();
}
}
