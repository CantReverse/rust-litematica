#pragma once
#include "blueprint_core.h"
#include <algorithm>
#include <array>
#include <set>
#include <tuple>
#include "client_string_pool.h"
#include "deployable_catalog.h"

namespace capture_test {
struct Handle { U data=0; std::uint64_t id=0; };
struct Access { U hierarchy=0; std::int32_t index=-1; std::uint32_t padding=0; };
struct Trs { float position[4]{}; float rotation[4]{}; float scale[4]{}; };
static_assert(sizeof(Handle)==16 && sizeof(Access)==16 && sizeof(Trs)==48,"C1/U1 candidate layout");
struct PoseRead { Handle handle; Access access; U trs=0, parents=0; std::int32_t parent=-2; Trs local; };
struct Record { U object=0,klass=0; blueprint::Piece piece; PoseRead pose; std::string error,mappingSource; };
struct Snapshot { Collection collection; std::vector<Record> records; std::string error; unsigned scanned=0, observedBuildings=0, outsideRadius=0; U local=0; blueprint::Vec3 center; std::vector<Record> deployables;std::string deployableError; };
static constexpr unsigned scanLimit=16384;
static constexpr double selectionRadius=10.0;
static constexpr unsigned expectedPieces=16;
static int fixtureRole(const std::string& path) {
    if (path=="assets/prefabs/building core/foundation/foundation.prefab") return 0;
    if (path=="assets/prefabs/building core/wall/wall.prefab") return 1;
    if (path=="assets/prefabs/building core/wall.doorway/wall.doorway.prefab") return 2;
    if (path=="assets/prefabs/building core/floor/floor.prefab") return 3;
    return -1;
}
static auto pieceOrder(const Record& r) {
    const auto q=blueprint::normalized(r.piece.rotation);
    const auto p=r.piece.position;
    return std::make_tuple(fixtureRole(r.piece.prefab),p.x,p.y,p.z,q.x,q.y,q.z,q.w,r.piece.numericPrefab);
}
static bool duplicatePose(const Record& a,const Record& b) {
    const auto qa=blueprint::normalized(a.piece.rotation),qb=blueprint::normalized(b.piece.rotation);
    const auto d=blueprint::subtract(a.piece.position,b.piece.position);
    const double same=std::pow(qa.x-qb.x,2)+std::pow(qa.y-qb.y,2)+std::pow(qa.z-qb.z,2)+std::pow(qa.w-qb.w,2);
    const double opposite=std::pow(qa.x+qb.x,2)+std::pow(qa.y+qb.y,2)+std::pow(qa.z+qb.z,2)+std::pow(qa.w+qb.w,2);
    return a.piece.prefab==b.piece.prefab && d.x*d.x+d.y*d.y+d.z*d.z<1e-12 && (std::min)(same,opposite)<1e-12;
}

static bool readRootPose(U object,PoseRead& p,std::string& error) {
    U pending=0;
    if (!read(object+0x90,p.handle)||!pointer(p.handle.data)||!p.handle.id||
        !read(p.handle.data,p.access)||!pointer(p.access.hierarchy)||
        p.access.index<0||p.access.index>=65536) { error="TRANSFORM_HANDLE_UNAVAILABLE"; return false; }
    if (!read(p.access.hierarchy,pending)||pending) { error="TRANSFORM_SYNC_PENDING"; return false; }
    if (!read(p.access.hierarchy+0x18,p.trs)||!pointer(p.trs)||
        !read(p.access.hierarchy+0x20,p.parents)||!pointer(p.parents)||
        !read(p.parents+U(p.access.index)*4,p.parent)||
        !read(p.trs+U(p.access.index)*48,p.local)) { error="TRANSFORM_DATA_UNAVAILABLE"; return false; }
    if (p.parent!=-1) { error="PARENTED_TRANSFORM_UNSUPPORTED"; return false; }
    blueprint::Vec3 pos{p.local.position[0],p.local.position[1],p.local.position[2]};
    blueprint::Quat q{p.local.rotation[0],p.local.rotation[1],p.local.rotation[2],p.local.rotation[3]};
    if (!blueprint::finite(pos)||std::abs(pos.x)>100000||std::abs(pos.y)>100000||std::abs(pos.z)>100000||
        !blueprint::finite(q)||blueprint::norm2(q)<0.99||blueprint::norm2(q)>1.01) { error="INVALID_POSE"; return false; }
    for (unsigned i=0;i<3;++i) if (!std::isfinite(p.local.scale[i])||std::abs(p.local.scale[i]-1.0f)>0.0001f) { error="NONUNIT_SCALE_UNSUPPORTED"; return false; }
    Handle h; Access a; U t=0,parents=0,afterPending=0; std::int32_t parent=-2; Trs again;
    if (!read(object+0x90,h)||!read(h.data,a)||!read(a.hierarchy,afterPending)||
        !read(a.hierarchy+0x18,t)||!read(a.hierarchy+0x20,parents)||
        !read(parents+U(a.index)*4,parent)||!read(t+U(a.index)*48,again)||
        h.data!=p.handle.data||h.id!=p.handle.id||a.hierarchy!=p.access.hierarchy||a.index!=p.access.index||
        t!=p.trs||parents!=p.parents||parent!=p.parent||afterPending||std::memcmp(&again,&p.local,sizeof(again))) {
        error="TRANSFORM_CHANGED_DURING_READ"; return false;
    }
    return true;
}
static bool cachedPrefab(U object,std::string& path) {
    U s=0,k=0,n=0,ns=0; std::int32_t length=0;
    if (!read(object+0x48,s)||!s||!read(s,k)||!read(k+0x10,n)||!read(k+0x18,ns)||
        !read(s+0x10,length)||length<1||length>1024) return false;
    char name[7]{}, space[7]{}; SIZE_T got=0;
    if (!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(n),name,sizeof(name),&got)||got!=sizeof(name)||std::strcmp(name,"String")) return false;
    if (!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ns),space,sizeof(space),&got)||got!=sizeof(space)||std::strcmp(space,"System")) return false;
    std::vector<wchar_t> chars(static_cast<std::size_t>(length));
    if (!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(s+0x14),chars.data(),chars.size()*2,&got)||got!=chars.size()*2) return false;
    path.clear();
    for (wchar_t c:chars) { if (c<32||c>=127) return false; path.push_back(static_cast<char>(c)); }
    U after=0; std::int32_t lenAgain=0;
    return read(object+0x48,after)&&after==s&&read(s+0x10,lenAgain)&&lenAgain==length&&blueprint::canonicalPath(path);
}
static bool codeProbe(U base,U rva,const std::vector<unsigned char>& expected,const char* label) {
    std::vector<unsigned char> actual(expected.size()); SIZE_T copied=0;
    const bool ok=ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(base+rva),actual.data(),actual.size(),&copied)&&copied==actual.size()&&actual==expected;
    diagnostic::printf("[%s] mapped code probe %s\n",ok?"CODE MATCH":"STOP",label); return ok;
}
static bool profiles(U& base,U& unity) {
    base=reinterpret_cast<U>(GetModuleHandleW(L"GameAssembly.dll")); unity=reinterpret_cast<U>(GetModuleHandleW(L"UnityPlayer.dll"));
    if (!base||!unity) { diagnostic::puts("[NOT READY] GameAssembly and UnityPlayer must be loaded."); return false; }
    IMAGE_DOS_HEADER dos{}; IMAGE_NT_HEADERS64 nt{};
    if (!read(base,dos)||dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<0||dos.e_lfanew>0x100000||
        !read(base+dos.e_lfanew,nt)||nt.Signature!=IMAGE_NT_SIGNATURE||nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64||
        nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC||nt.FileHeader.TimeDateStamp!=expectedTimestamp||nt.OptionalHeader.SizeOfImage!=expectedImageSize||!exactDiskProfile(reinterpret_cast<HMODULE>(base))) return false;
    wchar_t path[32768]{}; const DWORD size=GetModuleFileNameW(reinterpret_cast<HMODULE>(unity),path,32768);
    if (!size||size>=32768||!fileHashMatches(path,"E316E6E03B28AD83C78D35D596BC52DD8462DE6DB25B399949E3EBFF72920404","UnityPlayer")) return false;
    // These instruction spans contain no relocated absolute addresses.
    if (!codeProbe(base,0x6183c63,{0x8b,0x49,0x54,0x33,0xd2,0xe8,0xd3,0xb6,0xcd,0x00},"prefabID to cached prefab lookup")||
        !codeProbe(base,0x61852da,{0x48,0x8d,0xba,0x90,0x00,0x00,0x00,0x33,0xc0,0x0f,0x10,0x07,0x48,0x8b,0xd9,0x48,0x89,0x44,0x24,0x20,0x33,0xd2,0x89,0x44,0x24,0x28,0x48,0x8d,0x4c,0x24,0x30,0x0f,0x29,0x44,0x24,0x30,0xe8,0x8d,0x15,0x33,0x08,0x48,0x8b,0x05,0xde,0x4c,0x52,0x0b,0x48,0x85,0xc0,0x75,0x18,0x48,0x8d,0x0d,0x9a,0x14,0xc2,0x08,0xe8,0x25,0x95,0x6a,0xfa,0x48,0x85,0xc0,0x74,0x30,0x48,0x89,0x05,0xc1,0x4c,0x52,0x0b},"entity cached TransformHandle and local-position accessor")||
        !codeProbe(unity,0xD1714,{0x0f,0x10,0x08,0x8b,0x40,0x08,0x48,0x8d,0x14,0x40,0x66,0x48,0x0f,0x7e,0xc8,0x48,0x03,0xd2,0x48,0x8b,0x48,0x18},"local transform array")||
        !codeProbe(unity,0x670F1A,{0x8b,0x50,0x08,0x4c,0x8b,0x00,0x48,0x8d,0x0c,0x52,0x4d,0x8b,0x48,0x18,0x48,0x03,0xc9,0x4d,0x8b,0x50,0x20},"transform parent array")) return false;
    if (!codeProbe(base,0x6e5f3c8,{0x48,0x8b,0x05,0x39,0x49,0x37,0x0a,0x48,0x8b,0x88,0xb8,0x00,0x00,0x00,0x48,0x8b,0x89,0xb0,0x00,0x00,0x00},"prefab uint to client pool dictionary")||
        !codeProbe(base,0x82afe79,{0x48,0x63,0xc3,0x48,0x8d,0x0c,0x40,0x44,0x39,0x64,0xcf,0x20},"client dictionary entry stride and hash")||
        !codeProbe(base,0x82afe92,{0x8b,0x6c,0xcf,0x28},"client dictionary uint key")||
        !codeProbe(base,0x82cb769,{0x48,0x98,0x48,0x83,0xc0,0x02,0x83,0x3d,0x2a,0x82,0x39,0x09,0x00,0x48,0x8d,0x04,0x40,0x48,0x8b,0x0c,0xc1},"client dictionary reference value")) return false;
    if (!codeProbe(base,0x6e5e1b7,{0x48,0x8b,0x88,0xb8,0x00,0x00,0x00,0x44,0x38,0x79,0x68,0x0f,0x85,0x90,0x03},"client pool initialization read")) return false;
    if (!codeProbe(base,0x6e5e50d,{0x48,0x8b,0x88,0xb8,0x00,0x00,0x00,0xc6,0x41,0x68,0x01},"client pool initialization write")) return false;
    if (!codeProbe(base,0x6e5e1dc,{0x48,0x8b,0x0d,0x75,0x32,0x3a,0x0a,0xe8,0x48,0x2c,0xa1,0xf9},"client pool dictionary class allocation")) return false;
    if (!codeProbe(base,0x6183c74,{0x48,0x89,0x43,0x48},"entity prefab cache field")) return false;
    // This reader uses root local TRS arrays, not a lazy engine world-position call.
    // The C2 local-position accessor above verifies the handle field; the
    // unchanged Unity probes verify the hierarchy arrays read below.
    diagnostic::puts("[TRANSFORM LAYOUT] C2 handle/local-position and U1 hierarchy probes matched; live pose validation pending.");
    return true;
}
static void selectNearby(Snapshot& s) {
    s.observedBuildings=static_cast<unsigned>(s.records.size());
    std::vector<Record> selected;
    for (const auto& r:s.records) {
        // A failed pose cannot establish whether the piece is inside the radius.
        // Reject it explicitly, including unsupported records outside the fixture.
        if (!r.error.empty()) { if (s.error.empty()) s.error="BUILDING_RECORD_UNAVAILABLE"; selected.push_back(r); continue; }
        const auto d=blueprint::subtract(r.piece.position,s.center);
        if (d.x*d.x+d.y*d.y+d.z*d.z<=selectionRadius*selectionRadius) selected.push_back(r);
        else ++s.outsideRadius;
    }
    s.records=std::move(selected);
    if (!s.error.empty()) return;
    if (s.records.size()!=expectedPieces) { s.error="EXPECTED_16_BUILDING_BLOCKS_WITHIN_10_METRES"; return; }
    std::array<unsigned,4> roles{};
    for (const auto& r:s.records) {
        const int role=fixtureRole(r.piece.prefab);
        if (role<0) { s.error="LARGE_FIXTURE_PREFAB_UNSUPPORTED"; return; }
        ++roles[static_cast<unsigned>(role)];
    }
    if (roles[0]!=4 || roles[1]+roles[2]!=8 || roles[3]!=4) {
        s.error="EXPECTED_4_FOUNDATIONS_8_WALLS_OR_DOORWAYS_4_FLOORS"; return;
    }
    for (std::size_t i=0;i<s.records.size();++i) for (std::size_t j=0;j<i;++j) {
        if (duplicatePose(s.records[i],s.records[j])) { s.error="DUPLICATE_PREFAB_POSE"; return; }
    }
    // World-pose order makes repeated prefabs independent of entity-list order.
    // The first (lowest XYZ) square foundation anchors the portable frame.
    std::sort(s.records.begin(),s.records.end(),[](const Record& a,const Record& b) { return pieceOrder(a)<pieceOrder(b); });
}
// Deployables use only the already-verified BaseEntity identity/cache/root
// transform fields. Never read BuildingBlock's grade from a deployable.
static Record readDeployable(U entity,U klass,std::uint32_t prefab,const client_pool::Table& pool) {
    Record r;r.object=entity;r.klass=klass;r.piece.numericPrefab=prefab;
    const auto* definition=deployable_catalog::find(prefab);
    if(!definition){r.error="DEPLOYABLE_NOT_ALLOWLISTED";return r;}
    if(!client_pool::resolve(pool,entity,prefab,r.piece.prefab,r.mappingSource,r.error))return r;
    if(r.piece.prefab!=definition->path){r.error="DEPLOYABLE_PREFAB_IDENTITY_MISMATCH";return r;}
    if(!readRootPose(entity,r.pose,r.error))return r;
    r.piece.position={r.pose.local.position[0],r.pose.local.position[1],r.pose.local.position[2]};
    r.piece.rotation={r.pose.local.rotation[0],r.pose.local.rotation[1],r.pose.local.rotation[2],r.pose.local.rotation[3]};
    U afterClass=0;std::uint32_t afterPrefab=0;
    if(!read(entity,afterClass)||!read(entity+0x54,afterPrefab)||afterClass!=klass||afterPrefab!=prefab)r.error="DEPLOYABLE_CHANGED_DURING_READ";
    return r;
}
static Snapshot scan(U base) {
    Snapshot s; U playerType=0,localClass=0,localFields=0,entityClass=0,entityFields=0,realm=0,dictionary=0,buildingType=0;
    if (!read(base+0x111B4FD8,playerType)||!pointer(playerType)||
        !staticFields(base,0x11131CA0,localClass,localFields,"local-player holder")||
        !wrapper(localFields,0x218,realmDecode,s.local,"local-player")||!isPlayer(s.local,playerType)) { s.error="LOCAL_PLAYER_UNAVAILABLE"; return s; }
    PoseRead playerPose; std::string playerError;
    if (!readRootPose(s.local,playerPose,playerError)) { s.error="LOCAL_PLAYER_POSE_"+playerError; return s; }
    s.center={playerPose.local.position[0],playerPose.local.position[1],playerPose.local.position[2]};
    if (!read(base+0x1123E660,buildingType)||!pointer(buildingType)||
        !staticFields(base,0x11209710,entityClass,entityFields,"entity holder")||
        !wrapper(entityFields,0x18,realmDecode,realm,"entity realm")||
        !wrapper(realm,0x18,listDecode,dictionary,"entity dictionary")||!readCollection(dictionary,s.collection)) { s.error="ENTITY_COLLECTION_UNAVAILABLE"; return s; }
    if (s.collection.count>static_cast<std::int32_t>(scanLimit)) { s.error="ENTITY_SCAN_CAPPED"; return s; }
    client_pool::Table pool;
    if (!client_pool::snapshot(base,pool,s.error)) return s;
    diagnostic::printf("[CLIENT STRING POOL] reachable=%zu buckets=%zu entries_capacity=%zu; bounded repeated read\n",pool.values.size(),pool.bucketData.size(),pool.entryData.size());
    std::set<U> unique; bool foundLocal=false;
    std::vector<U> entities(static_cast<std::size_t>(s.collection.count));
    if(!copyLocal(s.collection.array+0x20,entities.data(),entities.size()*sizeof(U))){s.error="ENTITY_ARRAY_UNREADABLE";return s;}
    std::unordered_map<U,bool> buildingClasses;
    for (std::int32_t i=0;i<s.collection.count;++i) {
        U entity=entities[static_cast<std::size_t>(i)],klass=0; char name[160]{};
        if (!entity||!read(entity,klass)||!pointer(klass)||!unique.insert(entity).second) { s.error="ENTITY_SCAN_UNREADABLE_EMPTY_OR_DUPLICATE"; return s; }
        ++s.scanned; foundLocal=foundLocal||entity==s.local;
        bool inheritsBuilding=false;
        const auto known=buildingClasses.find(klass);
        if(known!=buildingClasses.end())inheritsBuilding=known->second;
        else {U parent=klass;
            for (unsigned depth=0;parent&&depth<32;++depth) { if (parent==buildingType) { inheritsBuilding=true; break; } if (!read(parent+0x58,parent)) { s.error="CLASS_PARENT_UNAVAILABLE"; return s; } }
            buildingClasses.emplace(klass,inheritsBuilding);
        }
        if (!inheritsBuilding) {
#ifdef RUST_PREVIEW_APP
            std::uint32_t prefab=0;
            if(!read(entity+0x54,prefab))s.deployableError="DEPLOYABLE_IDENTITY_UNAVAILABLE";
            else if(deployable_catalog::find(prefab)) {
                auto r=readDeployable(entity,klass,prefab,pool);
                if(!r.error.empty())s.deployableError=r.error;
                s.deployables.push_back(std::move(r));
            }
#endif
            continue;
        }
        U namedClass=0;
        if(!readClassName(entity,namedClass,name)||namedClass!=klass){s.error="BUILDING_CLASS_CHANGED";return s;}
        Record r; r.object=entity; r.klass=klass;
        if (klass!=buildingType||std::strcmp(name,"BuildingBlock")) r.error="BUILDING_SUBCLASS_UNSUPPORTED";
        if (!read(entity+0x54,r.piece.numericPrefab)||!read(entity+0x358,r.piece.grade)) r.error="PREFAB_OR_GRADE_UNAVAILABLE";
        else if (!r.piece.numericPrefab||r.piece.grade<0||r.piece.grade>4) r.error="PREFAB_OR_GRADE_INVALID";
        std::string mappingError;
        if (!client_pool::resolve(pool,entity,r.piece.numericPrefab,r.piece.prefab,r.mappingSource,mappingError)&&r.error.empty()) r.error=mappingError;
        std::string poseError;
        if (!readRootPose(entity,r.pose,poseError)&&r.error.empty()) r.error=poseError;
        r.piece.position={r.pose.local.position[0],r.pose.local.position[1],r.pose.local.position[2]};
        r.piece.rotation={r.pose.local.rotation[0],r.pose.local.rotation[1],r.pose.local.rotation[2],r.pose.local.rotation[3]};
        U afterClass=0; std::uint32_t prefabAgain=0; std::int32_t gradeAgain=-1;
        if (!read(entity,afterClass)||!read(entity+0x54,prefabAgain)||!read(entity+0x358,gradeAgain)||afterClass!=klass||prefabAgain!=r.piece.numericPrefab||gradeAgain!=r.piece.grade) r.error="IDENTITY_CHANGED_DURING_READ";
        s.records.push_back(r);
    }
    Collection after;
    std::vector<U> entitiesAfter(entities.size());
    if(!copyLocal(s.collection.array+0x20,entitiesAfter.data(),entitiesAfter.size()*sizeof(U))||entitiesAfter!=entities)s.error="ENTITY_ARRAY_CHANGED_DURING_READ";
    if (!readCollection(dictionary,after)||after.list!=s.collection.list||after.array!=s.collection.array||after.count!=s.collection.count||after.capacity!=s.collection.capacity||!foundLocal) s.error="COLLECTION_CHANGED_OR_LOCAL_ABSENT";
#ifndef RUST_PREVIEW_APP
    selectNearby(s);
#endif
    return s;
}
static bool stable(const Snapshot& a,const Snapshot& b) {
    if (!a.error.empty()||!b.error.empty()||a.local!=b.local||a.records.size()!=expectedPieces||b.records.size()!=expectedPieces) return false;
    for (unsigned i=0;i<expectedPieces;++i) {
        const auto& x=a.records[i]; const auto& y=b.records[i];
        if (!x.error.empty()||!y.error.empty()||x.object!=y.object||x.klass!=y.klass||
            x.piece.numericPrefab!=y.piece.numericPrefab||x.piece.grade!=y.piece.grade||x.piece.prefab!=y.piece.prefab||x.mappingSource!=y.mappingSource||
            x.pose.handle.data!=y.pose.handle.data||x.pose.handle.id!=y.pose.handle.id||
            x.pose.access.hierarchy!=y.pose.access.hierarchy||x.pose.access.index!=y.pose.access.index||
            x.pose.trs!=y.pose.trs||x.pose.parents!=y.pose.parents||std::memcmp(&x.pose.local,&y.pose.local,sizeof(Trs))) return false;
    }
    return true;
}
static std::wstring outputStem() {
    HMODULE module=nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&outputStem),&module)) throw std::runtime_error("DLL path unavailable");
    wchar_t path[32768]{}; const DWORD n=GetModuleFileNameW(module,path,32768);
    if (!n||n>=32768) throw std::runtime_error("DLL path unavailable");
    std::wstring directory(path,n); const auto slash=directory.find_last_of(L"\\/");
    if (slash==std::wstring::npos) throw std::runtime_error("DLL directory unavailable");
    directory.resize(slash+1); directory+=L"captures";
    if (!CreateDirectoryW(directory.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS) throw std::runtime_error("capture directory unavailable");
    SYSTEMTIME utc{}; GetSystemTime(&utc); wchar_t suffix[180]{};
    swprintf_s(suffix,L"\\fixture-%04u%02u%02uT%02u%02u%02u%03uZ-p%lu-%llu",utc.wYear,utc.wMonth,utc.wDay,utc.wHour,utc.wMinute,utc.wSecond,utc.wMilliseconds,GetCurrentProcessId(),static_cast<unsigned long long>(GetTickCount64()));
    return directory+suffix;
}
static void save(const std::wstring& path,const std::string& data) {
    const std::wstring temporary=path+L".partial";
    HANDLE f=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (f==INVALID_HANDLE_VALUE) throw std::runtime_error("cannot create capture file");
    DWORD written=0;
    const bool ok=data.size()<0xFFFFFFFFu&&WriteFile(f,data.data(),static_cast<DWORD>(data.size()),&written,nullptr)&&written==data.size()&&FlushFileBuffers(f);
    CloseHandle(f);
    if (!ok||!MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH)) { DeleteFileW(temporary.c_str()); throw std::runtime_error("cannot complete capture file"); }
}
static std::string receipt(const Snapshot& s,const std::wstring& stem,bool accepted) {
    // outputStem generates this basename entirely from ASCII digits and literals.
    std::string runName;
    for (std::size_t i=stem.find_last_of(L"\\")+1;i<stem.size();++i) runName.push_back(static_cast<char>(stem[i]));
    std::ostringstream o; o.imbue(std::locale::classic()); o<<std::setprecision(17);
    o<<"{\"schema\":\"rust-litematica.client-capture-test\",\"version\":2,\"source\":\"live client memory; no server input\",\"profile\":\"C1-U1\",\"test_revision\":\"v6r4\",\"adapter_gate\":"<<(accepted?"true":"false")<<",\"error\":"<<blueprint::quote(s.error)<<",\"scanned\":"<<s.scanned<<",\"entity_count\":"<<s.collection.count<<",\"scan_limit\":"<<scanLimit<<",\"selection\":{\"method\":\"client local-player root pose radius\",\"center\":";
    blueprint::vec(o,s.center);
    o<<",\"radius_metres\":"<<selectionRadius<<",\"observed_building_records\":"<<s.observedBuildings<<",\"outside_radius\":"<<s.outsideRadius<<"},\"privilege_context\":\"not inferred; record separately\",\"limitations\":\"16-piece flat 2x2 fixture contract; 10m radius; streamed root transforms; grade only; deployables excluded; non-atomic reads; pending independent comparison\",\"pieces\":[";
    for (std::size_t i=0;i<s.records.size();++i) {
        const auto& r=s.records[i]; if (i) o<<',';
        o<<"{\"id\":\"piece-"<<std::setw(3)<<std::setfill('0')<<i+1<<"\",\"numeric_prefab_id\":"<<r.piece.numericPrefab<<",\"prefab\":"<<blueprint::quote(r.piece.prefab)<<",\"mapping_source\":"<<blueprint::quote(r.mappingSource)<<",\"grade\":"<<r.piece.grade<<",\"error\":"<<blueprint::quote(r.error)<<",\"parent_index\":"<<r.pose.parent;
        if (r.error.empty()) { o<<",\"world_position\":"; blueprint::vec(o,r.piece.position); o<<",\"world_rotation\":"; blueprint::quat(o,r.piece.rotation); }
        o<<'}';
    }
    o<<"],\"blueprint_written\":"<<(accepted?"true":"false")<<",\"run_name\":"<<blueprint::quote(runName)<<"}\n";
    return o.str();
}
static int run() {
    diagnostic::puts("\n=== Rust client capture test v6r4 (C1-U1; 2x2 flat-roof fixture) ===");
    if (ValidatorSelfTest()) { diagnostic::puts("[STOP] baseline reader self-test failed."); return 1; }
    U base=0,unity=0;
    if (!profiles(base,unity)) { diagnostic::puts("[CAPTURE BLOCKED] exact client profile/code/binding guard failed."); return 2; }
    Snapshot a=scan(base); Sleep(100); Snapshot b=scan(base);
    bool accepted=stable(a,b);
    if (!accepted&&b.error.empty()) b.error="INCOMPLETE_OR_CHANGED_CAPTURE";
    diagnostic::printf("[CAPTURE SCAN] first=%u/%d second=%u/%d building_records=%zu limit=%u\n",a.scanned,a.collection.count,b.scanned,b.collection.count,b.records.size(),scanLimit);
    diagnostic::printf("[CAPTURE SELECTION] center=(%.6f,%.6f,%.6f) radius=%.1fm observed_buildings=%u outside_radius=%u selected=%zu\n",b.center.x,b.center.y,b.center.z,selectionRadius,b.observedBuildings,b.outsideRadius,b.records.size());
    for (const auto& r:b.records) diagnostic::printf("[CAPTURE PIECE] prefab_id=%u grade=%d prefab=%s pos=(%.6f,%.6f,%.6f) q=(%.6f,%.6f,%.6f,%.6f) parent=%d status=%s\n",r.piece.numericPrefab,r.piece.grade,r.piece.prefab.c_str(),r.piece.position.x,r.piece.position.y,r.piece.position.z,r.piece.rotation.x,r.piece.rotation.y,r.piece.rotation.z,r.piece.rotation.w,r.pose.parent,r.error.empty()?"CANDIDATE_READ_OK":r.error.c_str());
    for (const auto& r:b.records) diagnostic::printf("[PREFAB SOURCE] prefab_id=%u source=%s\n",r.piece.numericPrefab,r.mappingSource.c_str());
    try {
        const std::wstring stem=outputStem();
        if (accepted) {
            std::vector<blueprint::Piece> pieces; for (const auto& r:b.records) pieces.push_back(r.piece);
            save(stem+L".blueprint.json",blueprint::encode(pieces,"C1-U1-client-string-pool"));
            diagnostic::printf("[BLUEPRINT WRITTEN] %ls.blueprint.json\n",stem.c_str());
        }
        save(stem+L".receipt.json",receipt(b,stem,accepted));
        diagnostic::printf("[CAPTURE RECEIPT] %ls.receipt.json\n",stem.c_str());
    } catch (const std::exception& e) { diagnostic::printf("[CAPTURE BLOCKED] %s\n",e.what()); return 5; }
    diagnostic::puts(accepted?"[CAPTURE ADAPTER GATE] accepted 16 stable client records; independent runtime comparison still required.":"[CAPTURE BLOCKED] no blueprint exported; review the receipt errors.");
    diagnostic::puts("[SCOPE] Admin access is allowed for development. Ordinary-player operation and restart coverage are separate unproven acceptance gates.");
    return accepted?0:1;
}
}
