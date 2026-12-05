#pragma once
#include "preview_core.h"
#include <filesystem>
#include <fstream>

// Stages are ordinary cumulative blueprints. The action engines receive only
// the selected Blueprint and retain their original selection/dispatch logic.
namespace base_project {
struct Stage {std::string name;preview::Blueprint blueprint;};
struct Project {std::string name;std::vector<Stage> stages;};
struct Document {Project project;bool staged=false;};
static void name(const std::string& s){if(s.empty()||s.size()>96)throw std::runtime_error("Names require 1-96 UTF-8 bytes");for(unsigned char c:s)if(c<32||c==127)throw std::runtime_error("Control character in name");}
static std::string json(const strict_json::Value& v) {
    std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(17);
    switch(v.kind){
    case strict_json::Value::Null:return "null";
    case strict_json::Value::Boolean:return v.boolean?"true":"false";
    case strict_json::Value::Number:out<<v.number;return out.str();
    case strict_json::Value::String:return blueprint::quote(v.string);
    case strict_json::Value::Array:{out<<'[';bool comma=false;for(const auto& x:v.array){if(comma)out<<',';comma=true;out<<json(x);}out<<']';break;}
    case strict_json::Value::Object:{out<<'{';bool comma=false;for(const auto& [k,x]:v.object){if(comma)out<<',';comma=true;out<<blueprint::quote(k)<<':'<<json(x);}out<<'}';break;}
    }
    return out.str();
}
static const blueprint::Piece& origin(const preview::Blueprint& b){for(const auto& p:b.pieces)if(p.id==b.origin)return p.piece;throw std::runtime_error("Stage origin missing");}
static void cumulative(const preview::Blueprint& prior,const preview::Blueprint& next) {
    if(origin(prior).prefab!=origin(next).prefab||origin(prior).numericPrefab!=origin(next).numericPrefab)throw std::runtime_error("Stages must share the same origin foundation");
    const auto matches=preview::match(preview::world(prior,{}),preview::world(next,{}));
    for(const auto& m:matches)if(m.state!=preview::State::Complete)throw std::runtime_error("Next stage must retain all earlier pieces at their saved poses and at least their saved grades");
}
static void validate(const Project& p) {
    name(p.name);if(p.stages.empty()||p.stages.size()>16)throw std::runtime_error("A base supports 1-16 stages");
    std::set<std::string> names;std::size_t total=0;
    for(std::size_t i=0;i<p.stages.size();++i){const auto& s=p.stages[i];name(s.name);if(!names.insert(s.name).second)throw std::runtime_error("Stage names must be unique");total+=s.blueprint.pieces.size()+s.blueprint.deployables.size();if(total>8192)throw std::runtime_error("Base exceeds 8192 cumulative entries");if(i)cumulative(p.stages[i-1].blueprint,s.blueprint);}
}
static Project append(const Project& old,const std::string& title,const preview::Blueprint& blueprint){Project next=old;next.stages.push_back({title,blueprint});validate(next);return next;}
static Document decode(const std::string& text,const std::string& title="Blueprint") {
    const auto root=strict_json::Parser(text).parse();Document d;
    if(strict_json::text(root.get("schema"))=="rust-litematica.blueprint"){d.project={title,{{"Base",preview::load(text)}}};return d;}
    strict_json::fields(root,{"schema","version","name","stages"});
    if(strict_json::text(root.get("schema"))!="rust-litematica.base-project"||preview::integer(root.get("version"),1,1)!=1)throw std::runtime_error("Unsupported base project schema");
    d.staged=true;d.project.name=strict_json::text(root.get("name"));const auto& stages=root.get("stages");
    if(stages.kind!=strict_json::Value::Array||stages.array.empty()||stages.array.size()>16)throw std::runtime_error("A base supports 1-16 stages");
    for(const auto& s:stages.array){strict_json::fields(s,{"name","blueprint"});d.project.stages.push_back({strict_json::text(s.get("name")),preview::load(json(s.get("blueprint")))});}
    validate(d.project);return d;
}
static Document read(const std::filesystem::path& path) {
    std::ifstream f(path,std::ios::binary|std::ios::ate);if(!f)throw std::runtime_error("Cannot open base JSON");const auto n=f.tellg();if(n<1||n>16*1024*1024)throw std::runtime_error("Base JSON must be 1 byte to 16 MiB");std::string text(static_cast<std::size_t>(n),'\0');f.seekg(0);f.read(text.data(),n);if(!f)throw std::runtime_error("Incomplete base JSON read");return decode(text);
}
static std::string encodeBlueprint(const preview::Blueprint& b) {
    std::vector<blueprint::Piece> ordered;ordered.push_back(origin(b));for(const auto& p:b.pieces)if(p.id!=b.origin)ordered.push_back(p.piece);
    return blueprint::encode(ordered,"C2-U1-client-string-pool",preview::worldDeployables(b,{}));
}
static std::string encode(const Project& p) {
    validate(p);std::ostringstream out;out<<"{\"schema\":\"rust-litematica.base-project\",\"version\":1,\"name\":"<<blueprint::quote(p.name)<<",\"stages\":[";
    for(std::size_t i=0;i<p.stages.size();++i){if(i)out<<',';out<<"{\"name\":"<<blueprint::quote(p.stages[i].name)<<",\"blueprint\":"<<encodeBlueprint(p.stages[i].blueprint)<<'}';}out<<"]}\n";
    if(out.str().size()>16*1024*1024)throw std::runtime_error("Base project exceeds 16 MiB");return out.str();
}
static void save(const std::filesystem::path& path,const std::string& text) {
    auto temporary=path;temporary+=L".tmp-"+std::to_wstring(GetCurrentProcessId());
    {std::ofstream out(temporary,std::ios::binary|std::ios::trunc);out.write(text.data(),static_cast<std::streamsize>(text.size()));out.close();if(!out){DeleteFileW(temporary.c_str());throw std::runtime_error("Could not write base JSON");}}
    if(!MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){DeleteFileW(temporary.c_str());throw std::runtime_error("Could not replace base JSON; original file retained");}
}
}
