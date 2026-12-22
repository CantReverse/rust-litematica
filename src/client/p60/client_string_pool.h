#pragma once
#include <unordered_map>

// C1-only read-only dictionary snapshot. No getter/init/engine call is invoked.
namespace client_pool {
struct Entry { std::int32_t hash=0, next=-1; std::uint32_t key=0, padding=0; U value=0; };
static_assert(sizeof(Entry)==24,"reviewed C1 uint/reference dictionary entry");
static constexpr unsigned arrayLimit=131072;
struct Table { U type=0, fields=0, dictionary=0, buckets=0, entries=0; std::vector<std::int32_t> bucketData; std::vector<Entry> entryData; std::unordered_map<std::uint32_t,U> values; };

static bool managedPath(U s,std::string& path) {
    U k=0,n=0,ns=0; std::int32_t length=0;
    if (!pointer(s)||!read(s,k)||!read(k+0x10,n)||!read(k+0x18,ns)||!read(s+0x10,length)||length<1||length>1024) return false;
    char name[7]{},space[7]{}; SIZE_T copied=0;
    if (!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(n),name,sizeof(name),&copied)||copied!=sizeof(name)||std::strcmp(name,"String")) return false;
    if (!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(ns),space,sizeof(space),&copied)||copied!=sizeof(space)||std::strcmp(space,"System")) return false;
    std::vector<wchar_t> chars(static_cast<std::size_t>(length)),again(chars.size());
    if (!ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(s+0x14),chars.data(),chars.size()*2,&copied)||copied!=chars.size()*2) return false;
    path.clear();
    for (wchar_t c:chars) { if (c<32||c>=127) return false; path.push_back(static_cast<char>(c)); }
    U classAfter=0; std::int32_t lengthAfter=0;
    return blueprint::canonicalPath(path)&&read(s,classAfter)&&classAfter==k&&read(s+0x10,lengthAfter)&&lengthAfter==length&&
        ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(s+0x14),again.data(),again.size()*2,&copied)&&copied==again.size()*2&&chars==again;
}
static bool index(Table& table,std::string& error) {
    if (table.bucketData.empty()||table.entryData.empty()||table.bucketData.size()>arrayLimit||table.entryData.size()>arrayLimit) { error="POOL_ARRAY_LIMIT_OR_EMPTY"; return false; }
    std::vector<bool> visited(table.entryData.size(),false); table.values.clear();
    for (std::int32_t head:table.bucketData) {
        if (head<0||static_cast<std::size_t>(head)>table.entryData.size()) { error="POOL_BUCKET_INDEX_INVALID"; return false; }
        std::int32_t at=head-1;
        while (at!=-1) {
            if (at<0||static_cast<std::size_t>(at)>=table.entryData.size()||visited[at]) { error="POOL_CHAIN_CYCLE_OR_INDEX_INVALID"; return false; }
            visited[at]=true; const auto& entry=table.entryData[at];
            if (entry.hash<0||!pointer(entry.value)||!table.values.emplace(entry.key,entry.value).second) { error="POOL_ENTRY_INVALID_OR_DUPLICATE_KEY"; return false; }
            at=entry.next;
        }
    }
    if (table.values.empty()) { error="POOL_HAS_NO_REACHABLE_ENTRIES"; return false; }
    return true;
}
template<class T> static bool readArray(U array,std::vector<T>& data) {
    U capacity=0; SIZE_T copied=0;
    if (!pointer(array)||!read(array+0x18,capacity)||!capacity||capacity>arrayLimit) return false;
    data.resize(static_cast<std::size_t>(capacity));
    return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(array+0x20),data.data(),data.size()*sizeof(T),&copied)&&copied==data.size()*sizeof(T);
}
static bool snapshot(U base,Table& t,std::string& error) {
    U expectedClass=0,actualClass=0; unsigned char initialized=0;
    if (!read(base+0x111D3D08,t.type)||!pointer(t.type)||!read(t.type+0xB8,t.fields)||!pointer(t.fields)||
        !read(t.fields+0x68,initialized)||initialized!=1) { error="CLIENT_STRING_POOL_NOT_INITIALIZED"; return false; }
    if (!read(t.fields+0xB0,t.dictionary)||!pointer(t.dictionary)||!read(base+0x11201458,expectedClass)||!pointer(expectedClass)||
        !read(t.dictionary,actualClass)||actualClass!=expectedClass||!read(t.dictionary+0x10,t.buckets)||!read(t.dictionary+0x18,t.entries)||
        !readArray(t.buckets,t.bucketData)||!readArray(t.entries,t.entryData)) { error="CLIENT_STRING_POOL_LAYOUT_UNAVAILABLE"; return false; }
    if (!index(t,error)) return false;
    U type=0,fields=0,dictionary=0,klass=0,buckets=0,entries=0; unsigned char initializedAgain=0;
    std::vector<std::int32_t> bucketsAgain; std::vector<Entry> entriesAgain;
    if (!read(base+0x111D3D08,type)||type!=t.type||!read(type+0xB8,fields)||fields!=t.fields||!read(fields+0x68,initializedAgain)||initializedAgain!=1||
        !read(fields+0xB0,dictionary)||dictionary!=t.dictionary||!read(dictionary,klass)||klass!=actualClass||
        !read(dictionary+0x10,buckets)||buckets!=t.buckets||!read(dictionary+0x18,entries)||entries!=t.entries||
        !readArray(buckets,bucketsAgain)||!readArray(entries,entriesAgain)||bucketsAgain!=t.bucketData||entriesAgain.size()!=t.entryData.size()||
        std::memcmp(entriesAgain.data(),t.entryData.data(),t.entryData.size()*sizeof(Entry))) { error="CLIENT_STRING_POOL_CHANGED_DURING_READ"; return false; }
    return true;
}
static bool resolve(const Table& t,U object,std::uint32_t prefab,std::string& path,std::string& source,std::string& error) {
    const auto found=t.values.find(prefab);
    if (!prefab||found==t.values.end()||!managedPath(found->second,path)) { error="PREFAB_MISSING_OR_INVALID_IN_CLIENT_POOL"; return false; }
    U cache=0;
    if (!read(object+0x48,cache)) { error="PREFAB_CACHE_UNREADABLE"; return false; }
    if (!cache) source="client string-pool; object cache empty";
    else {
        std::string cached;
        if (!managedPath(cache,cached)||cached!=path) { error="PREFAB_CACHE_AND_CLIENT_POOL_CONFLICT"; return false; }
        source="client string-pool; object cache agrees";
    }
    U cacheAfter=0;
    if (!read(object+0x48,cacheAfter)||cacheAfter!=cache) { error="PREFAB_CACHE_CHANGED_DURING_READ"; return false; }
    return true;
}
}
