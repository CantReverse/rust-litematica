#pragma once
#include "blueprint_core.h"
#include "building_piece.h"
#include "deployable_catalog.h"
#include <cstring>
#include <algorithm>
#include <set>
#include "strict_json.h"

namespace preview {
struct Planned { std::string id; blueprint::Piece piece; };
struct Blueprint { std::vector<Planned> pieces; std::string origin; blueprint::Vec3 footprintCenter; std::vector<Planned> deployables; };
struct Placement { blueprint::Vec3 position; blueprint::Quat rotation; };
enum class State { Missing,NeedsUpgrade,Complete,Ambiguous,Incorrect };
struct Match { State state=State::Missing; int observed=-1; };
static int role(const std::string& path){return building_piece::role(path);}
static blueprint::Quat yaw(double degrees) {
    const double half=degrees*3.14159265358979323846/360.0;
    return {0,std::sin(half),0,std::cos(half)};
}
static double angle(blueprint::Quat a,blueprint::Quat b) {
    a=blueprint::normalized(a); b=blueprint::normalized(b);
    const auto square=[](double x) { return x*x; };
    const double d=(std::min)(square(a.x-b.x)+square(a.y-b.y)+square(a.z-b.z)+square(a.w-b.w),
                              square(a.x+b.x)+square(a.y+b.y)+square(a.z+b.z)+square(a.w+b.w));
    return 4*std::asin((std::min)(1.0,std::sqrt(d)/2))*180.0/3.14159265358979323846;
}
static double orientationError(const blueprint::Piece& planned,const blueprint::Piece& observed) {
    double result=angle(planned.rotation,observed.rotation);
    if (building_piece::symmetry(role(planned.prefab))==4)
        for (unsigned n=1;n<4;++n) result=(std::min)(result,angle(blueprint::multiply(planned.rotation,yaw(n*90)),observed.rotation));
    return result;
}
static double distance(blueprint::Vec3 a,blueprint::Vec3 b) {
    const auto d=blueprint::subtract(a,b); return std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z);
}
static std::vector<double> numbers(const strict_json::Value& v,unsigned count) {
    if (v.kind!=strict_json::Value::Array||v.array.size()!=count) throw std::runtime_error("Wrong vector size");
    std::vector<double> result; for (const auto& n:v.array) result.push_back(strict_json::number(n)); return result;
}
static std::uint32_t integer(const strict_json::Value& v,std::uint32_t low,std::uint32_t high) {
    const double n=strict_json::number(v);
    if (n<low||n>high||n!=std::floor(n)) throw std::runtime_error("Invalid integral value");
    return static_cast<std::uint32_t>(n);
}
static Blueprint load(const std::string& text) {
    const auto root=strict_json::Parser(text).parse();
    const auto version=integer(root.get("version"),1,2);
    if(version==1)strict_json::fields(root,{"schema","version","validation_status","units","axes","quaternion_order","origin_piece","catalog_profile","scope","pieces"});
    else strict_json::fields(root,{"schema","version","validation_status","units","axes","quaternion_order","origin_piece","catalog_profile","scope","pieces","deployables"});
    if (strict_json::text(root.get("schema"))!="rust-litematica.blueprint"||
        strict_json::text(root.get("units"))!="metres"||strict_json::text(root.get("axes"))!="Unity X-right Y-up Z-forward"||
        strict_json::text(root.get("quaternion_order"))!="xyzw"||(strict_json::text(root.get("catalog_profile"))!="C1-U1-client-string-pool"&&strict_json::text(root.get("catalog_profile"))!="C2-U1-client-string-pool")||
        strict_json::text(root.get("validation_status"))!="experimental_pending_runtime_comparison") throw std::runtime_error("Unsupported blueprint version/conventions/profile");
    strict_json::text(root.get("scope"));
    const auto& pieces=root.get("pieces");
    if (pieces.kind!=strict_json::Value::Array||pieces.array.empty()||pieces.array.size()>2048) throw std::runtime_error("Blueprint requires 1 to 2048 pieces");
    Blueprint result; result.origin=strict_json::text(root.get("origin_piece"));
    std::set<std::string> ids; bool originFound=false; unsigned foundations=0;
    for (const auto& p:pieces.array) {
        strict_json::fields(p,{"id","prefab","numeric_prefab_id","grade","relative_position","relative_rotation"});
        Planned plan; plan.id=strict_json::text(p.get("id"));
        if (plan.id.empty()||plan.id.size()>64||!ids.insert(plan.id).second) throw std::runtime_error("Invalid/duplicate blueprint piece ID");
        for (unsigned char c:plan.id) if (!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.')) throw std::runtime_error("Unsupported piece ID characters");
        plan.piece.prefab=strict_json::text(p.get("prefab"));
        if (!blueprint::canonicalPath(plan.piece.prefab)||role(plan.piece.prefab)<0) throw std::runtime_error("Unsupported piece prefab: "+plan.piece.prefab);
        plan.piece.numericPrefab=integer(p.get("numeric_prefab_id"),1,0xFFFFFFFFu);
        plan.piece.grade=static_cast<int>(integer(p.get("grade"),0,4));
        const auto pos=numbers(p.get("relative_position"),3),q=numbers(p.get("relative_rotation"),4);
        plan.piece.position={pos[0],pos[1],pos[2]};
        if (std::abs(pos[0])>1000||std::abs(pos[1])>1000||std::abs(pos[2])>1000) throw std::runtime_error("Blueprint extent exceeds limit");
        plan.piece.rotation=blueprint::normalized({q[0],q[1],q[2],q[3]});
        if (plan.id==result.origin) {
            if (!building_piece::foundation(role(plan.piece.prefab))||distance(plan.piece.position,{})>1e-6||angle(plan.piece.rotation,{})>1e-5) throw std::runtime_error("Blueprint origin must be an identity foundation");
            originFound=true;
        }
        for (const auto& prior:result.pieces)
            if (prior.piece.prefab==plan.piece.prefab&&distance(prior.piece.position,plan.piece.position)<1e-6&&orientationError(prior.piece,plan.piece)<1e-5) throw std::runtime_error("Duplicate blueprint prefab/pose");
        if (building_piece::foundation(role(plan.piece.prefab))) { result.footprintCenter=blueprint::add(result.footprintCenter,plan.piece.position); ++foundations; }
        result.pieces.push_back(plan);
    }
    if (!originFound||!foundations) throw std::runtime_error("Blueprint origin foundation is absent");
    result.footprintCenter={result.footprintCenter.x/foundations,result.footprintCenter.y/foundations,result.footprintCenter.z/foundations};
    if(version==2) {
        const auto& entries=root.get("deployables");
        if(entries.kind!=strict_json::Value::Array||entries.array.size()>2048)throw std::runtime_error("Blueprint supports up to 2048 deployable placements");
        for(const auto& entry:entries.array) {
            strict_json::fields(entry,{"id","prefab","numeric_prefab_id","relative_position","relative_rotation"});
            Planned plan;plan.id=strict_json::text(entry.get("id"));
            if(plan.id.empty()||plan.id.size()>64||!ids.insert(plan.id).second)throw std::runtime_error("Invalid/duplicate deployable ID");
            for(unsigned char c:plan.id)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'))throw std::runtime_error("Unsupported deployable ID characters");
            auto& p=plan.piece;p.prefab=strict_json::text(entry.get("prefab"));p.numericPrefab=integer(entry.get("numeric_prefab_id"),1,0xFFFFFFFFu);
            const auto* definition=deployable_catalog::find(p.prefab);
            if(!definition||definition->prefabId!=p.numericPrefab)throw std::runtime_error("Unsupported deployable prefab or identity: "+p.prefab);
            const auto pos=numbers(entry.get("relative_position"),3),q=numbers(entry.get("relative_rotation"),4);
            p.position={pos[0],pos[1],pos[2]};p.rotation=blueprint::normalized({q[0],q[1],q[2],q[3]});
            if(std::abs(pos[0])>1000||std::abs(pos[1])>1000||std::abs(pos[2])>1000)throw std::runtime_error("Deployable extent exceeds limit");
            for(const auto& prior:result.deployables)if(prior.piece.prefab==p.prefab&&distance(prior.piece.position,p.position)<1e-6&&angle(prior.piece.rotation,p.rotation)<1e-5)throw std::runtime_error("Duplicate deployable prefab/pose");
            result.deployables.push_back(std::move(plan));
        }
    }
    return result;
}
static std::vector<blueprint::Piece> worldDeployables(const Blueprint& data,const Placement& anchor) {
    std::vector<blueprint::Piece> result;
    for(const auto& p:data.deployables){auto piece=p.piece;piece.position=blueprint::add(anchor.position,blueprint::rotate(anchor.rotation,piece.position));piece.rotation=blueprint::normalized(blueprint::multiply(anchor.rotation,piece.rotation));result.push_back(std::move(piece));}
    return result;
}
static std::vector<blueprint::Piece> world(const Blueprint& data,const Placement& anchor) {
    std::vector<blueprint::Piece> result;
    for (const auto& p:data.pieces) {
        auto piece=p.piece;
        piece.position=blueprint::add(anchor.position,blueprint::rotate(anchor.rotation,piece.position));
        piece.rotation=blueprint::normalized(blueprint::multiply(anchor.rotation,piece.rotation));
        result.push_back(piece);
    }
    return result;
}
static std::vector<Match> match(const std::vector<blueprint::Piece>& plans,const std::vector<blueprint::Piece>& observed) {
    std::vector<Match> result(plans.size()); std::vector<unsigned> usages(observed.size());
    std::vector<std::vector<std::size_t>> candidates(plans.size());
    for (std::size_t p=0;p<plans.size();++p) {
        for (std::size_t o=0;o<observed.size();++o) {
            if (plans[p].prefab!=observed[o].prefab||plans[p].numericPrefab!=observed[o].numericPrefab||
                distance(plans[p].position,observed[o].position)>0.08||orientationError(plans[p],observed[o])>1.0) continue;
            candidates[p].push_back(o); ++usages[o];
        }
    }
    for (std::size_t p=0;p<plans.size();++p) {
        if (candidates[p].empty()) {
            // Only classify supported blocks at the same socket and of the same
            // structural family. Nearby unrelated pieces are not conflicts.
            for (std::size_t o=0;o<observed.size();++o) {
                const int a=role(plans[p].prefab),b=role(observed[o].prefab);
                const bool sameFamily=building_piece::family(a)==building_piece::family(b);
                if (b<0||!sameFamily||distance(plans[p].position,observed[o].position)>0.08) continue;
                if(result[p].observed>=0){result[p].state=State::Ambiguous;break;}
                result[p]={State::Incorrect,static_cast<int>(o)};
            }
            continue;
        }
        const auto o=candidates[p].front(); result[p].observed=static_cast<int>(o);
        result[p].state=candidates[p].size()!=1||usages[o]!=1?State::Ambiguous:
            observed[o].grade>=plans[p].grade?State::Complete:State::NeedsUpgrade;
    }
    return result;
}
}
