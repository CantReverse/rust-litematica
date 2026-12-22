#pragma once
#include <unordered_set>
#include "construction_controls.h"

// Passive reads of the current client prefab-attribute library. All pointers
// are session diagnostics, never portable blueprint identities.
namespace socket_catalog {
struct Entry { std::int32_t hash=0,next=-1;U key=0,value=0; };
static_assert(sizeof(Entry)==24);
struct Socket {
    U object=0,klass=0,group=0;std::string name;
    blueprint::Vec3 position;blueprint::Quat rotation;
    unsigned char male=0,maleDummy=0,female=0,femaleDummy=0;
    std::int32_t type=0,block=0,rotationDegrees=0,rotationOffset=0;
};
struct Limits {float minimum=0.2f,maximum=4;};
inline std::unordered_map<std::uint32_t,int> knownRoles{{72949757u,0},{2194854973u,1},{803699375u,2},{916411076u,3},{3234260181u,4}};
struct Catalog { std::unordered_map<std::uint32_t,std::vector<Socket>> sockets;std::unordered_map<std::uint32_t,U> definitions;std::unordered_map<std::uint32_t,Socket> terrain;std::unordered_map<std::uint32_t,Limits> limits;std::unordered_map<std::uint32_t,std::string> paths;std::unordered_map<std::uint32_t,std::string> rejected;bool ready=false;std::string error; };
static bool supported(std::uint32_t id){return knownRoles.contains(id);}
// None sockets and Boat attachment sockets are legitimate metadata, but are
// never candidates for BuildingBlock placement. Their unused pose/name caches
// need not be initialized; inspect the discriminants before reading those.
static bool excludedSocket(std::int32_t type,std::int32_t block){return type==0||block==1;}
static bool terrainFoundation(const blueprint::Piece& p){return building_piece::foundation(preview::role(p.prefab));}
static bool text(U object,std::string& value) {
    U klass=0;char name[160]{};std::int32_t count=0;
    if(!readClassName(object,klass,name)||std::strcmp(name,"String")||!read(object+16,count)||count<1||count>256)return false;
    std::vector<wchar_t> chars(static_cast<std::size_t>(count));if(!copyLocal(object+20,chars.data(),chars.size()*2))return false;
    // Some real client sockets contain an en dash (wall–female). Preserve
    // UTF-16 identity as UTF-8; ASCII rejection incorrectly removed triangles.
    for(auto ch:chars)if(ch<32||ch==127)return false;
    const int bytes=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,chars.data(),count,nullptr,0,nullptr,nullptr);if(bytes<1||bytes>1024)return false;
    value.resize(static_cast<std::size_t>(bytes));if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,chars.data(),count,value.data(),bytes,nullptr,nullptr)!=bytes)return false;
    U againClass=0;std::int32_t againCount=0;std::vector<wchar_t> again(chars.size());
    return read(object,againClass)&&againClass==klass&&read(object+16,againCount)&&againCount==count&&copyLocal(object+20,again.data(),again.size()*2)&&again==chars;
}
static bool array(U object,unsigned limit,std::vector<U>& values) {
    U count=0;if(!pointer(object)||!read(object+24,count)||count>limit)return false;
    values.resize(static_cast<std::size_t>(count));return count==0||copyLocal(object+32,values.data(),values.size()*8);
}
static bool dictionary(U object,unsigned limit,std::vector<Entry>& values) {
    U buckets=0,entries=0,bn=0,en=0,klass=0;char name[160]{};
    if(!readClassName(object,klass,name)||std::strcmp(name,"Dictionary`2")||!read(object+16,buckets)||!read(object+24,entries)||
       !read(buckets+24,bn)||!read(entries+24,en)||bn<1||en<1||bn>limit||en>limit)return false;
    std::vector<std::int32_t> heads(static_cast<std::size_t>(bn));std::vector<Entry> data(static_cast<std::size_t>(en));
    if(!copyLocal(buckets+32,heads.data(),heads.size()*4)||!copyLocal(entries+32,data.data(),data.size()*24))return false;
    std::vector<bool> seen(data.size());values.clear();
    for(auto head:heads){auto at=head-1;while(at!=-1){if(at<0||static_cast<std::size_t>(at)>=data.size()||seen[at])return false;seen[at]=true;
        const auto& e=data[at];if(e.hash<0||!pointer(e.value))return false;values.push_back(e);at=e.next;}}
    U ba=0,ea=0;if(!read(object+16,ba)||ba!=buckets||!read(object+24,ea)||ea!=entries)return false;
    std::vector<std::int32_t> again(heads.size());std::vector<Entry> againData(data.size());
    return copyLocal(buckets+32,again.data(),again.size()*4)&&again==heads&&copyLocal(entries+32,againData.data(),againData.size()*24)&&!std::memcmp(data.data(),againData.data(),data.size()*24);
}
static bool readSocket(U object,U expectedClass,Socket& s,std::string* error=nullptr) {
    struct Floats {float p[3],q[4];} pose{};static_assert(sizeof(Floats)==28);
    U name=0;unsigned char flags[4]{};std::int32_t fields[4]{};
    if(!read(object,s.klass)||s.klass!=expectedClass||!copyLocal(object+168,flags,4)||!copyLocal(object+176,&pose,sizeof(pose))||
       !read(object+240,name)||!text(name,s.name)||!read(object+248,s.group)||!copyLocal(object+264,fields,sizeof(fields))){if(error)*error="Socket identity/name/fields unreadable";return false;}
    for(auto flag:flags)if(flag>1){if(error)*error="Socket boolean flag invalid";return false;}
    s.object=object;s.male=flags[0];s.maleDummy=flags[1];s.female=flags[2];s.femaleDummy=flags[3];
    s.position={pose.p[0],pose.p[1],pose.p[2]};s.rotation={pose.q[0],pose.q[1],pose.q[2],pose.q[3]};
    s.type=fields[0];s.block=fields[1];s.rotationDegrees=fields[2];s.rotationOffset=fields[3];
    const double norm=std::sqrt(blueprint::norm2(s.rotation));
    const bool valid=blueprint::finite(s.position)&&preview::distance(s.position,{})<30&&std::isfinite(norm)&&std::abs(norm-1)<0.001&&s.type>=0&&s.type<=18&&(s.block==0||s.block==1);
    if(!valid&&error)*error="Socket invalid: name="+s.name+" type="+std::to_string(s.type)+" block="+std::to_string(s.block)+" quaternion_norm="+std::to_string(norm);
    return valid;
}
static bool same(const Socket& a,const Socket& b){return a.object==b.object&&a.klass==b.klass&&a.group==b.group&&a.name==b.name&&a.male==b.male&&a.maleDummy==b.maleDummy&&a.female==b.female&&a.femaleDummy==b.femaleDummy&&a.type==b.type&&a.block==b.block&&a.rotationDegrees==b.rotationDegrees&&a.rotationOffset==b.rotationOffset&&preview::distance(a.position,b.position)<1e-7&&preview::angle(a.rotation,b.rotation)<1e-5;}
static Catalog snapshot(U base) {
    Catalog c;U holder=0,fields=0,library=0,map=0,socketClass=0;
    if(!read(base+0x11195F38,holder)||!read(holder+184,fields)||!read(fields+16,library)||!read(library+16,map)||!read(base+0x111ACA88,socketClass)){c.error="Socket library unavailable";return c;}
    std::vector<Entry> prefabs;if(!dictionary(map,16384,prefabs)){c.error="Socket prefab dictionary changed/unreadable";return c;}
    client_pool::Table pool;if(!client_pool::snapshot(base,pool,c.error))return c;
    for(const auto& prefab:prefabs) {
        const auto id=static_cast<std::uint32_t>(prefab.key);std::string path;
        if(!pool.values.contains(id)||!client_pool::managedPath(pool.values.at(id),path)||preview::role(path)<0)continue;
        if(c.paths.contains(id)){c.error="Duplicate prefab library key";return c;}c.paths[id]=path;
        const auto parse=[&]()->bool {
        U container=prefab.value;
        U lists=0;if(!container||!read(container+24,lists)){c.error="Construction attributes missing";return false;}
        std::vector<Entry> types;if(!dictionary(lists,256,types)){c.error="Attribute type dictionary changed/unreadable";return false;}
        std::unordered_set<U> visited;
        for(const auto& e:types) {
            U arr=0,klass=0;std::int32_t count=0;char listName[160]{};
            if(!readClassName(e.value,klass,listName)||std::strcmp(listName,"List`1")||!read(e.value+16,arr)||!read(e.value+24,count)||count<0||count>256){c.error="Attribute list invalid";return false;}
            std::vector<U> objects;if(!array(arr,512,objects)||static_cast<std::size_t>(count)>objects.size()){c.error="Attribute array invalid";return false;}
            for(int i=0;i<count;++i){const U object=objects[i];if(!visited.insert(object).second)continue;char name[160]{};
                if(!readClassName(object,klass,name)){c.error="Attribute identity unreadable";return false;}
                if(!std::strcmp(name,"Construction")){std::uint32_t stored=0;Limits limit;if(!read(object+136,stored)||stored!=id||!read(object+0x12C,limit.maximum)||!read(object+0x130,limit.minimum)||!std::isfinite(limit.maximum)||!std::isfinite(limit.minimum)||limit.minimum<0||limit.maximum<=0||limit.maximum>10||limit.minimum>limit.maximum){c.error="Construction identity/range mismatch";return false;}if(c.definitions.contains(id)){c.error="Duplicate Construction";return false;}c.definitions[id]=object;c.limits[id]=limit;}
                if(klass==socketClass||!std::strcmp(name,"ConstructionSocket")){
                    // A metadata usage slot may still contain its unresolved
                    // token in a fresh process. Attest the actual attribute's
                    // active virtual method before using its class instead.
                    if(klass!=socketClass){U fn=0,method=0;if(!read(klass+0x138+101*16,fn)||fn!=base+0x3E4B700||!read(klass+0x138+101*16+8,method)||!pointer(method)){c.error="Unresolved socket class has no attested placement method";return false;}}
                    std::int32_t type=0,block=0;if(!read(object+264,type)||!read(object+268,block)||type<0||type>18||block<0||block>1){c.error="Socket discriminants invalid";return false;}if(!excludedSocket(type,block)){Socket s;if(!readSocket(object,klass,s,&c.error))return false;c.sockets[id].push_back(std::move(s));}}
                if(!std::strcmp(name,"Socket_Terrain")) {
                    struct Floats {float p[3],q[4];} pose{};Socket s;s.object=object;s.klass=klass;
                    if(!copyLocal(object+176,&pose,sizeof(pose))){c.error="Terrain socket pose unreadable";return false;}
                    s.position={pose.p[0],pose.p[1],pose.p[2]};s.rotation={pose.q[0],pose.q[1],pose.q[2],pose.q[3]};
                    if(!blueprint::finite(s.position)||preview::distance(s.position,{})>30||!blueprint::finite(s.rotation)||std::abs(blueprint::norm2(s.rotation)-1)>0.001){c.error="Terrain socket pose invalid";return false;}
                    c.terrain[id]=s;
                }
            }
        }
        if(!c.definitions.contains(id)||(c.sockets[id].empty()&&!c.terrain.contains(id))){c.error="Required construction/socket catalog empty: "+path;return false;}
        return true;
        };
        if(!parse()) {
            c.rejected[id]=path+": "+c.error;c.error.clear();
            c.paths.erase(id);c.sockets.erase(id);c.definitions.erase(id);c.terrain.erase(id);c.limits.erase(id);
        }
    }
    if(c.definitions.empty()){c.error="No supported building constructions";return c;}
    for(const auto& [id,path]:c.paths)knownRoles[id]=preview::role(path);
    c.ready=true;return c;
}
struct Attachment {U entity=0;blueprint::Piece parent;Socket female,male;blueprint::Vec3 point;blueprint::Quat orientation;bool surfaceRay=false;blueprint::Vec3 rayPoint;};
static std::vector<Attachment> attachments(const blueprint::Piece& desired,const std::vector<blueprint::Piece>& world,const std::vector<U>& objects,const Catalog& c) {
    std::vector<Attachment> result;if(!c.ready||world.size()!=objects.size()||!c.sockets.contains(desired.numericPrefab))return result;
    for(std::size_t i=0;i<world.size();++i){const auto& parent=world[i];const auto table=c.sockets.find(parent.numericPrefab);if(table==c.sockets.end())continue;
        // Flags are independent: real foundation receiving sockets are also
        // male (often maleDummy). Only the female role must be usable here.
        // Native ConstructionSocket matching handles dual-role sockets too.
        for(const auto& f:table->second)if(f.female&&!f.femaleDummy)
        for(const auto& m:c.sockets.at(desired.numericPrefab))if(m.male&&!m.maleDummy&&m.type==f.type&&m.block==f.block&&m.group==f.group){
            const auto point=blueprint::add(parent.position,blueprint::rotate(parent.rotation,f.position));
            // Foundation joins can reverse the two socket facings in native
            // code. Prefilter their position with the saved orientation, then
            // require the guarded native getter to verify the full root pose.
            if(terrainFoundation(desired)||preview::role(desired.prefab)>3){
                const auto position=blueprint::subtract(point,blueprint::rotate(desired.rotation,m.position));
                if(preview::distance(position,desired.position)<=0.04)result.push_back({objects[i],parent,f,m,point,desired.rotation});
                continue; // Native socket helper verifies pitched/rotated poses before submission.
            }
            const auto q=blueprint::multiply(blueprint::multiply(parent.rotation,f.rotation),blueprint::inverse(m.rotation));
            const auto position=blueprint::subtract(point,blueprint::rotate(q,m.position));auto predicted=desired;predicted.position=position;predicted.rotation=q;
            if(preview::distance(position,desired.position)>0.04)continue;
            // Wall soft-side turns are resolved by the native helper, as in
            // the confirmed fixture. Flat square floor seams remain strict.
            if(preview::role(desired.prefab)==building_piece::Floor&&preview::orientationError(predicted,desired)>1)continue;
            result.push_back({objects[i],parent,f,m,point,q});
        }
    }
    return result;
}
static bool inReach(blueprint::Vec3 eye,blueprint::Vec3 point) {
    const double distance=preview::distance(eye,point);
    return blueprint::finite(eye)&&blueprint::finite(point)&&std::isfinite(distance)&&distance>=0.2&&distance<=4;
}
static double reachableDistance(const blueprint::Piece& p,blueprint::Vec3 eye,const std::vector<blueprint::Piece>& world,const std::vector<U>& objects,const Catalog& c) {
    const auto reach=[&](blueprint::Vec3 point){const auto d=preview::distance(eye,point);const auto l=c.limits.find(p.numericPrefab);return l==c.limits.end()?inReach(eye,point):blueprint::finite(eye)&&blueprint::finite(point)&&d>=(std::max)(0.2f,l->second.minimum)&&d<=l->second.maximum;};
    if(terrainFoundation(p)&&!placement_preflight::foundationClearOfPlayer(p,eye))return -1;
    const auto joins=attachments(p,world,objects,c);
    // Adjacent foundations use the same compatible sockets as normal building.
    // Independent terrain placement remains available when no join exists.
    if(terrainFoundation(p)&&joins.empty()){const auto d=blueprint::subtract(p.position,eye);return reach(p.position)&&std::hypot(d.x,d.z)>=0.1&&placement_preflight::clear(eye,p.position,world)?preview::distance(eye,p.position):-1;}
    double best=1e9;
    for(const auto& a:joins) {
        const auto support=static_cast<std::size_t>(std::find(objects.begin(),objects.end(),a.entity)-objects.begin());
        blueprint::Vec3 rayPoint;
        if(reach(a.point)&&placement_preflight::attachmentRay(p,eye,a.point,world,support,rayPoint))best=(std::min)(best,preview::distance(eye,a.point));
    }
    return best==1e9?-1:best;
}
static int select(const std::vector<blueprint::Piece>& plans,const std::vector<preview::Match>& matches,blueprint::Vec3 eye,const std::vector<blueprint::Piece>& world,const std::vector<U>& objects,const Catalog& c,const construction_controls::RetryWindow* retries=nullptr) {
    if(plans.size()!=matches.size())return -1;int best=-1;double score=1e9;
    const auto now=GetTickCount64();
    for(std::size_t i=0;i<plans.size();++i){const auto& p=plans[i];if((retries&&retries->blocked(static_cast<int>(i),now))||matches[i].state!=preview::State::Missing||!supported(p.numericPrefab))continue;
        const double distance=reachableDistance(p,eye,world,objects,c);if(distance<0)continue;
        const double value=distance+building_piece::priority(preview::role(p.prefab));if(value<score){score=value;best=static_cast<int>(i);}
    }return best;
}
}
