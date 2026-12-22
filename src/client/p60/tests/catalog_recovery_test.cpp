#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
struct Heap {
    std::vector<std::unique_ptr<unsigned char[]>> allocations;
    U alloc(std::size_t n){auto p=std::make_unique<unsigned char[]>(n);const auto at=reinterpret_cast<U>(p.get());allocations.push_back(std::move(p));return at;}
    template<class T>void put(U p,std::size_t offset,T v){std::memcpy(reinterpret_cast<void*>(p+offset),&v,sizeof(v));}
    U klass(const char* name){const U k=alloc(4096);put(k,16,reinterpret_cast<U>(name));return k;}
    U array(const void* data,std::size_t count,std::size_t stride){U a=alloc(32+count*stride);put(a,24,static_cast<U>(count));if(count)std::memcpy(reinterpret_cast<void*>(a+32),data,count*stride);return a;}
    U dict(U k,const std::vector<socket_catalog::Entry>& entries){U d=alloc(48);const int head=entries.empty()?0:1;put(d,0,k);put(d,16,array(&head,1,4));put(d,24,array(entries.data(),entries.size(),24));return d;}
};
int main(){
    unsigned failures=0;auto check=[&](bool ok){failures+=!ok;};Heap h;
    const U dictClass=h.klass("Dictionary`2"),listClass=h.klass("List`1"),stringClass=h.klass("String"),constructionClass=h.klass("Construction"),socketClass=h.klass("ConstructionSocket"),terrainClass=h.klass("Socket_Terrain");
    h.put(stringClass,24,reinterpret_cast<U>("System"));
    auto text=[&](const std::string& s){U a=h.alloc(24+s.size()*2);h.put(a,0,stringClass);h.put(a,16,static_cast<int>(s.size()));for(std::size_t i=0;i<s.size();++i)h.put(a,20+2*i,static_cast<wchar_t>(s[i]));return a;};
    const std::wstring socketName=L"foundation.triangle/sockets/wall\u2013female/1";
    const U unicodeName=h.alloc(24+socketName.size()*2);h.put(unicodeName,0,stringClass);h.put(unicodeName,16,static_cast<int>(socketName.size()));std::memcpy(reinterpret_cast<void*>(unicodeName+20),socketName.data(),socketName.size()*2);
    std::string decoded;const std::string utf8="foundation.triangle/sockets/wall\xe2\x80\x93" "female/1";
    check(socket_catalog::text(unicodeName,decoded)&&decoded==utf8);
    auto list=[&](const std::vector<U>& refs){const U l=h.alloc(32);h.put(l,0,listClass);h.put(l,16,h.array(refs.data(),refs.size(),8));h.put(l,24,static_cast<int>(refs.size()));return l;};
    auto socket=[&](int type,int block,bool valid){const U s=h.alloc(320);h.put(s,0,socketClass);h.put(s,168,static_cast<unsigned char>(1));h.put(s,264,type);h.put(s,268,block);if(valid){h.put(s,200,1.0f);h.put(s,240,text("fixture/socket"));}return s;};
    const std::uint32_t ids[]{72949757u,2194854973u,870964632u};const int roles[]{0,1,13};std::vector<socket_catalog::Entry> prefabs,poolEntries;
    for(unsigned i=0;i<3;++i){
        const U definition=h.alloc(352);h.put(definition,0,constructionClass);h.put(definition,136,ids[i]);h.put(definition,0x12C,4.0f);h.put(definition,0x130,1.0f);
        std::vector<U> attrs{definition};
        if(i==0){const U t=h.alloc(256);h.put(t,0,terrainClass);h.put(t,200,1.0f);attrs.push_back(t);attrs.push_back(socket(0,0,false));attrs.push_back(socket(5,1,false));}
        else {const auto s=socket(5,0,i!=2);if(i==1)h.put(s,240,unicodeName);attrs.push_back(s);}
        const U c=h.alloc(40);h.put(c,24,h.dict(dictClass,{{1,-1,1,list(attrs)}}));prefabs.push_back({1,i==2?-1:static_cast<int>(i+1),ids[i],c});poolEntries.push_back({1,i==2?-1:static_cast<int>(i+1),ids[i],text(building_piece::definitions[roles[i]].path)});
    }
    const U base=reinterpret_cast<U>(VirtualAlloc(nullptr,0x11210000,MEM_RESERVE,PAGE_NOACCESS));check(base!=0);if(!base)return 1;
    for(U rva:{U(0x11195F38),U(0x111ACA88),U(0x111D3D08),U(0x11201458),U(0x111C30B8)})check(VirtualAlloc(reinterpret_cast<void*>((base+rva)&~U(4095)),4096,MEM_COMMIT,PAGE_READWRITE)!=nullptr);
    const U holder=h.alloc(256),fields=h.alloc(256),library=h.alloc(48);h.put(base,0x11195F38,holder);h.put(holder,184,fields);h.put(fields,16,library);h.put(library,16,h.dict(dictClass,prefabs));h.put(base,0x111ACA88,socketClass);
    const U poolType=h.alloc(256),poolFields=h.alloc(256);h.put(base,0x111D3D08,poolType);h.put(poolType,184,poolFields);h.put(poolFields,0x68,static_cast<unsigned char>(1));h.put(poolFields,0xB0,h.dict(dictClass,poolEntries));h.put(base,0x11201458,dictClass);
    auto result=socket_catalog::snapshot(base);
    if(!result.ready)std::cout<<"Catalog error="<<result.error<<"\n";
    check(result.ready&&result.error.empty()&&result.definitions.size()==2&&result.paths.size()==2);
    check(result.definitions.contains(ids[0])&&result.definitions.contains(ids[1])&&!result.definitions.contains(ids[2]));
    check(result.rejected.size()==1&&result.rejected.contains(ids[2])&&!result.terrain.contains(ids[2])&&!result.sockets.contains(ids[2])&&!result.limits.contains(ids[2]));
    check(result.terrain.contains(ids[0])&&result.sockets.at(ids[0]).empty()&&result.sockets.at(ids[1]).size()==1);
    check(result.sockets.at(ids[1])[0].name==utf8);
    // Reproduce fresh-process metadata usage tokens: valid live attributes
    // are identified by their active native method, not the lazy slot value.
    h.put(base,0x111ACA88,U(0x32000001));h.put(socketClass,0x138+101*16,base+0x3E4B700);h.put(socketClass,0x138+101*16+8,h.alloc(64));
    auto fresh=socket_catalog::snapshot(base);check(fresh.ready&&fresh.definitions.size()==2&&fresh.sockets.at(ids[1]).size()==1);
    h.put(socketClass,0x138+101*16,U(1));auto badMethod=socket_catalog::snapshot(base);check(!badMethod.definitions.contains(ids[1]));
    h.put(socketClass,0x138+101*16,base+0x3E4B700);auto recovered=socket_catalog::snapshot(base);check(recovered.ready&&recovered.definitions.contains(ids[1]));
    const U plannerType=h.klass("Planner");h.put(base,0x111C30B8,plannerType);HWND window=CreateWindowExW(0,L"STATIC",L"binding test",WS_POPUP,0,0,16,16,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    silent_foundation::Bootstrap binding;check(window&&silent_foundation::currentBinding(base,window,binding)&&binding.thread==GetCurrentThreadId()&&binding.klass==plannerType&&binding.payloadClass==0&&binding.planner==0);DestroyWindow(window);
    // Reject malformed UTF-16, rather than silently normalizing its identity.
    h.put(unicodeName,20,wchar_t(0xD800));check(!socket_catalog::text(unicodeName,decoded));
    // A corrupt shared dictionary still blocks the entire observation.
    h.put(library,16,U(1));auto corrupt=socket_catalog::snapshot(base);check(!corrupt.ready);
    VirtualFree(reinterpret_cast<void*>(base),0,MEM_RELEASE);
    std::cout<<"Real catalog reader: unused uninitialized/Boat sockets ignored; bad active prefab isolated; good terrain/walls retained; corrupt shared dictionary refused: failures="<<failures<<"\n";return failures?1:0;
}
