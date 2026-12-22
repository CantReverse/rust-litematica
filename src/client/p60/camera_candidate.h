#pragma once
#include "camera_profile.generated.h"
#include "camera_inputs.generated.h"
#include "nonjittered_profile.generated.h"

namespace camera_candidate {
struct Matrices { float view[16]{}, projection[16]{}; };
struct Frame { U native=0, managed=0,handle=0; Matrices matrices; float viewport[4]{}; blueprint::Vec3 position,forward; unsigned projectionSource=0; };
static bool supportedViewport(const float (&rect)[4]) {
    for(float n:rect)if(!std::isfinite(n))return false;
    // A zero-origin, uniformly scaled render viewport is stretched to the
    // full display surface by upscaling. Off-centre/cropped viewports remain unsupported.
    return std::abs(rect[0])<=0.001f&&std::abs(rect[1])<=0.001f&&rect[2]>=0.2f&&rect[2]<=1.001f&&
        rect[3]>=0.2f&&rect[3]<=1.001f&&std::abs(rect[2]-rect[3])<0.01f*(std::max)(rect[2],rect[3]);
}
static bool viewportGuard(U unity) {
    return capture_test::codeProbe(unity,0x799F6,{0x0f,0x10,0xab,0x1c,0x04,0x00,0x00},"native camera normalized viewport read");
}
static bool nonJitteredProjection(U camera,float (&projection)[16],bool& explicitValue,std::string& error) {
    std::uint8_t enabled=0,after=0;float again[16]{};
    if(!read(camera+0x546,enabled)){error="CAMERA_NONJITTERED_FLAG_UNREADABLE";return false;}
    explicitValue=enabled!=0;
    if(!enabled)return true;
    if(!read(camera+0x748,projection)||!read(camera+0x748,again)||!read(camera+0x546,after)||!after||
        std::memcmp(projection,again,sizeof(again))){error="CAMERA_NONJITTERED_PROJECTION_CHANGED";return false;}
    return true;
}
struct Entry { std::uint32_t hash=0,padding=0,key=0,padding2=0; U value=0; };
struct Component { std::uint32_t type=0,padding=0; U value=0; };
static bool activeGuard(U unity) {
    return capture_test::codeProbe(unity,0x2D7C50,{0x80,0x79,0x28,0x00,0x0f,0x95,0xc0,0xc3},"camera active predicate");
}
static bool cleanProjection(U camera,float (&projection)[16]) {
    std::uint8_t dirty=1; float again[16]{};
    if (!read(camera+0x500,dirty)||dirty||!read(camera+0xB0,projection)||!read(camera+0xB0,again)||
        !read(camera+0x500,dirty)||dirty||std::memcmp(projection,again,sizeof(again))) return false;
    return true;
}
static_assert(sizeof(Entry)==24 && sizeof(Component)==16,"Native candidate strides");
static std::uint32_t tagHash(std::uint32_t key) {
    const auto a=key*0x1001u+0x7ED55D16u;
    const auto b=(a>>19)^a^0xC761C23Cu;
    const auto c=b*0x21u+0x165667B1u;
    const auto d=(c-0x2C5D9B94u)^(c<<9);
    const auto e=d*9u+0xFD7046C5u;
    return (e>>16)^e^0xB55A4F09u;
}
static bool tag(U unity,U& sentinel,std::string& error) {
    U map=0,table=0; std::uint32_t mask=0;
    if (!read(unity+0x221D038,map)||!pointer(map)||!read(map,table)||!pointer(table)||!read(map+8,mask)||
        mask<8||mask>524280||(mask&7)||(((mask>>3)+1)&(mask>>3))) { error="CAMERA_TAG_MAP_UNAVAILABLE"; return false; }
    const auto hash=tagHash(5),signature=hash&0xFFFFFFFCu;
    auto slot=hash&mask; std::uint32_t step=8;
    bool found=false;
    for (unsigned n=0;n<=mask/8;++n) {
        Entry entry;
        if (!read(table+U(slot)*3,entry)) { error="CAMERA_TAG_ENTRY_UNREADABLE"; return false; }
        if (entry.hash==signature && entry.key==5) { sentinel=entry.value; found=true; break; }
        if (entry.hash==0xFFFFFFFFu) break;
        slot=(slot+step)&mask; step+=8;
    }
    U afterMap=0,afterTable=0; std::uint32_t afterMask=0;
    if (!read(unity+0x221D038,afterMap)||!read(map,afterTable)||!read(map+8,afterMask)||
        afterMap!=map||afterTable!=table||afterMask!=mask) { error="CAMERA_TAG_MAP_CHANGED"; return false; }
    if (!found||!pointer(sentinel)) { error="MAIN_CAMERA_TAG_UNAVAILABLE"; return false; }
    return true;
}
static bool matricesValid(const Matrices& m) {
    for (float v:m.view) if (!std::isfinite(v)||std::abs(v)>100000) return false;
    for (float v:m.projection) if (!std::isfinite(v)||std::abs(v)>100000) return false;
    const auto& v=m.view; const auto& p=m.projection;
    if (std::abs(v[3])>0.001||std::abs(v[7])>0.001||std::abs(v[11])>0.001||std::abs(v[15]-1)>0.001) return false;
    for (unsigned row=0;row<3;++row) {
        const double n=double(v[row])*v[row]+double(v[row+4])*v[row+4]+double(v[row+8])*v[row+8];
        if (std::abs(n-1)>0.01) return false;
        for (unsigned other=0;other<row;++other)
            if (std::abs(double(v[row])*v[other]+double(v[row+4])*v[other+4]+double(v[row+8])*v[other+8])>0.01) return false;
    }
    return p[0]>0 && p[5]>0 && p[0]<100 && p[5]<100 && std::abs(p[11]+1)<0.001 &&
        std::abs(p[15])<0.001 && p[10]<-0.99f && p[14]<0;
}
static bool transformPose(U transform,blueprint::Vec3& position,blueprint::Quat& rotation,std::string& error) {
    capture_test::Access access,again; U fence=0,trs=0,parents=0;
    if (!read(transform+0x28,access)||!pointer(access.hierarchy)||access.index<0||access.index>=65536||
        !read(access.hierarchy,fence)||fence||!read(access.hierarchy+0x18,trs)||!pointer(trs)||
        !read(access.hierarchy+0x20,parents)||!pointer(parents)) { error="CAMERA_TRANSFORM_PENDING_OR_UNAVAILABLE"; return false; }
    struct Sample { std::int32_t index,parent; capture_test::Trs trs; };
    std::vector<Sample> chain; std::set<std::int32_t> visited; auto index=access.index;
    position={}; rotation={};
    while (index!=-1) {
        if (chain.size()>=64||index<0||index>=65536||!visited.insert(index).second) { error="CAMERA_TRANSFORM_CHAIN_INVALID"; return false; }
        Sample s{}; s.index=index;
        if (!read(trs+U(index)*48,s.trs)||!read(parents+U(index)*4,s.parent)) { error="CAMERA_TRANSFORM_CHAIN_UNREADABLE"; return false; }
        blueprint::Vec3 p{s.trs.position[0],s.trs.position[1],s.trs.position[2]};
        blueprint::Quat q{s.trs.rotation[0],s.trs.rotation[1],s.trs.rotation[2],s.trs.rotation[3]};
        if (!blueprint::finite(p)||std::abs(p.x)>100000||std::abs(p.y)>100000||std::abs(p.z)>100000||
            !blueprint::finite(q)||blueprint::norm2(q)<0.99||blueprint::norm2(q)>1.01) { error="CAMERA_TRANSFORM_INVALID_POSE"; return false; }
        for (unsigned axis=0;axis<3;++axis) if (!std::isfinite(s.trs.scale[axis])||std::abs(s.trs.scale[axis]-1)>0.0001) { error="CAMERA_TRANSFORM_NONUNIT_SCALE"; return false; }
        position=blueprint::add(p,blueprint::rotate(q,position));
        rotation=blueprint::normalized(blueprint::multiply(q,rotation));
        chain.push_back(s); index=s.parent;
    }
    for (const auto& s:chain) {
        capture_test::Trs after{}; std::int32_t parent=-2;
        if (!read(trs+U(s.index)*48,after)||!read(parents+U(s.index)*4,parent)||parent!=s.parent||std::memcmp(&after,&s.trs,sizeof(after))) { error="CAMERA_TRANSFORM_CHANGED"; return false; }
    }
    U afterTrs=0,afterParents=0;
    if (!read(transform+0x28,again)||std::memcmp(&access,&again,sizeof(access))||!read(access.hierarchy,fence)||fence||
        !read(access.hierarchy+0x18,afterTrs)||!read(access.hierarchy+0x20,afterParents)||afterTrs!=trs||afterParents!=parents) { error="CAMERA_TRANSFORM_HEADER_CHANGED"; return false; }
    return true;
}
static void calculateMatrices(blueprint::Vec3 position,blueprint::Quat rotation,float fov,float aspect,float nearClip,float farClip,Matrices& m) {
    m={}; const auto right=blueprint::rotate(rotation,{1,0,0}),up=blueprint::rotate(rotation,{0,1,0}),back=blueprint::rotate(rotation,{0,0,-1});
    const blueprint::Vec3 axes[]{right,up,back};
    for (unsigned row=0;row<3;++row) {
        m.view[row]=static_cast<float>(axes[row].x); m.view[row+4]=static_cast<float>(axes[row].y); m.view[row+8]=static_cast<float>(axes[row].z);
        m.view[row+12]=static_cast<float>(-axes[row].x*position.x-axes[row].y*position.y-axes[row].z*position.z);
    }
    m.view[15]=1; const float cot=static_cast<float>(1/std::tan(double(fov)*3.14159265358979323846/360));
    m.projection[0]=cot/aspect; m.projection[5]=cot; m.projection[10]=(nearClip+farClip)/(nearClip-farClip);
    m.projection[11]=-1; m.projection[14]=2*nearClip*farClip/(nearClip-farClip);
}
static bool inputFrame(U unity,Frame& result,std::string& error) {
    U owner=0,components=0,transform=0; std::uint64_t count=0; std::uint32_t first=0,length=0;
    if (!read(result.native+0x20,owner)||!pointer(owner)||!read(owner+0x20,components)||!pointer(components)||
        !read(owner+0x30,count)||count>256||!read(unity+0x20FCBC0,first)||!read(unity+0x20FCBC4,length)||!length||length>128) { error="CAMERA_TRANSFORM_COMPONENTS_UNAVAILABLE"; return false; }
    for (std::uint64_t i=0;i<count;++i) {
        Component c; if (!read(components+i*16,c)) { error="CAMERA_TRANSFORM_COMPONENT_UNREADABLE"; return false; }
        if (c.type-first<length) { if (transform||!pointer(c.value)) { error="CAMERA_TRANSFORM_NOT_UNIQUE"; return false; } transform=c.value; }
    }
    if (!transform) { error="CAMERA_TRANSFORM_ABSENT"; return false; }
    struct Lens { float fov=0,nearClip=0,farClip=0,aspect=0; std::int32_t mode=0,eye=0; std::uint8_t ortho=0; };
    const auto lensRead=[&](Lens& l) { return read(result.native+0x170,l.fov)&&read(result.native+0x454,l.nearClip)&&read(result.native+0x458,l.farClip)&&
        read(result.native+0x4E0,l.aspect)&&read(result.native+0x504,l.mode)&&read(result.native+0x528,l.eye)&&read(result.native+0x513,l.ortho); };
    Lens lens,after; float viewportAgain[4]{};
    if (!lensRead(lens)||!read(result.native+0x41C,result.viewport)) { error="CAMERA_LENS_UNREADABLE"; return false; }
    diagnostic::printf("[CAMERA INPUTS] mode=%d ortho=%u eye=%d fov=%.3f aspect=%.6f near=%.6f far=%.3f\n",lens.mode,lens.ortho,lens.eye,lens.fov,lens.aspect,lens.nearClip,lens.farClip);
    float cachedProjection[16]{};
    bool useNonJitteredProjection=false;
    if(!nonJitteredProjection(result.native,cachedProjection,useNonJitteredProjection,error))return false;
    const bool useCachedProjection=!useNonJitteredProjection&&cleanProjection(result.native,cachedProjection);
    const bool directProjection=useNonJitteredProjection||useCachedProjection;
    U xr=0;
    if (!read(unity+0x221D5C0,xr)) { error="CAMERA_XR_CONTEXT_UNREADABLE"; return false; }
    if ((!directProjection&&lens.mode!=1)||lens.ortho||(!directProjection&&xr&&(lens.eye==1||lens.eye==8))||!std::isfinite(lens.fov)||lens.fov<10||lens.fov>170||
        !std::isfinite(lens.aspect)||lens.aspect<0.1||lens.aspect>10||!std::isfinite(lens.nearClip)||lens.nearClip<=0||
        !std::isfinite(lens.farClip)||lens.farClip<=lens.nearClip||lens.farClip>100000) { error="CAMERA_LENS_MODE_UNSUPPORTED_OR_INVALID"; return false; }
    blueprint::Quat rotation;
    if (!transformPose(transform,result.position,rotation,error)) return false;
    U ownerAgain=0,componentsAgain=0; std::uint64_t countAgain=0;
    if (!lensRead(after)||(!directProjection&&(lens.fov!=after.fov||lens.nearClip!=after.nearClip||lens.farClip!=after.farClip||lens.aspect!=after.aspect||lens.mode!=after.mode||lens.eye!=after.eye))||lens.ortho!=after.ortho||!read(result.native+0x41C,viewportAgain)||std::memcmp(result.viewport,viewportAgain,sizeof(viewportAgain))||
        !read(result.native+0x20,ownerAgain)||ownerAgain!=owner||!read(owner+0x20,componentsAgain)||componentsAgain!=components||!read(owner+0x30,countAgain)||countAgain!=count) { error="CAMERA_INPUTS_CHANGED"; return false; }
    if (!supportedViewport(result.viewport)) {
        char detail[192]{};sprintf_s(detail,"CAMERA_VIEWPORT_UNSUPPORTED rect=(%.6f,%.6f,%.6f,%.6f)",result.viewport[0],result.viewport[1],result.viewport[2],result.viewport[3]);
        error=detail;return false;
    }
    calculateMatrices(result.position,rotation,lens.fov,lens.aspect,lens.nearClip,lens.farClip,result.matrices);
    if (directProjection) {
        float afterProjection[16]{};
        bool stillNonJittered=false;
        if(useNonJitteredProjection) {
            if(!nonJitteredProjection(result.native,afterProjection,stillNonJittered,error)||!stillNonJittered||std::memcmp(cachedProjection,afterProjection,sizeof(cachedProjection))){error="CAMERA_NONJITTERED_PROJECTION_CHANGED";return false;}
        }else if (!cleanProjection(result.native,afterProjection)||std::memcmp(cachedProjection,afterProjection,sizeof(cachedProjection))) { error="CAMERA_PROJECTION_CHANGED"; return false; }
        std::memcpy(result.matrices.projection,cachedProjection,sizeof(cachedProjection));
    }
    result.projectionSource=useNonJitteredProjection?2:useCachedProjection?1:0;
    diagnostic::printf("[CAMERA PROJECTION] source=%s xr_context=%s\n",useNonJitteredProjection?"explicit non-jittered native matrix":useCachedProjection?"stable clean native cache":"locally calculated perspective",xr?"present":"absent");
    result.forward=blueprint::rotate(rotation,{0,0,1});
    if (!matricesValid(result.matrices)) { error="CAMERA_CALCULATED_MATRIX_INVALID"; return false; }
    return true;
}
// Action reach/rays need the current pose, not a stable rendering projection.
// Keep the same camera identity and transform reread fences while FOV, DLSS
// matrices or the sprint camera animation are changing.
static bool inputPosition(U unity,Frame& result,std::string& error) {
    U owner=0,components=0,transform=0;std::uint64_t count=0;std::uint32_t first=0,length=0;
    if(!read(result.native+0x20,owner)||!pointer(owner)||!read(owner+0x20,components)||!pointer(components)||!read(owner+0x30,count)||count>256||!read(unity+0x20FCBC0,first)||!read(unity+0x20FCBC4,length)||!length||length>128){error="CAMERA_TRANSFORM_COMPONENTS_UNAVAILABLE";return false;}
    for(std::uint64_t i=0;i<count;++i){Component c;if(!read(components+i*16,c)){error="CAMERA_TRANSFORM_COMPONENT_UNREADABLE";return false;}if(c.type-first<length){if(transform||!pointer(c.value)){error="CAMERA_TRANSFORM_NOT_UNIQUE";return false;}transform=c.value;}}
    blueprint::Quat rotation;if(!transform||!transformPose(transform,result.position,rotation,error))return false;
    U afterOwner=0,afterComponents=0;std::uint64_t afterCount=0;
    if(!read(result.native+0x20,afterOwner)||afterOwner!=owner||!read(owner+0x20,afterComponents)||afterComponents!=components||!read(owner+0x30,afterCount)||afterCount!=count){error="CAMERA_INPUTS_CHANGED";return false;}
    result.forward=blueprint::rotate(rotation,{0,0,1});return true;
}
static bool frame(U base,U unity,Frame& result,std::string& error,bool poseOnly=false) {
    U sentinel=0; if (!tag(unity,sentinel,error)) return false;
    std::uint32_t firstType=0,typeCount=0;
    if (!read(unity+0x20FE1C0,firstType)||!read(unity+0x20FE1C4,typeCount)||!typeCount||typeCount>128) {
        error="CAMERA_NATIVE_TYPE_RANGE_UNINITIALIZED"; return false;
    }
    U cameraClass=0,node=0;
    if (!read(base+0x111D1410,cameraClass)||!pointer(cameraClass)||!read(sentinel+8,node)) {
        error="CAMERA_CLASS_OR_LIST_UNAVAILABLE"; return false;
    }
    std::set<U> visited,candidates;
    for (unsigned count=0;node!=sentinel;++count) {
        if (count>=256||!pointer(node)||!visited.insert(node).second) { error="CAMERA_LIST_CYCLE_OR_CAP"; return false; }
        U gameObject=0,components=0,next=0; std::uint64_t length=0;
        if (!read(node+0x10,gameObject)||!pointer(gameObject)||!read(gameObject+0x20,components)||!pointer(components)||
            !read(gameObject+0x30,length)||length>256||!read(node+8,next)) { error="CAMERA_COMPONENT_LIST_UNAVAILABLE"; return false; }
        for (std::uint64_t i=0;i<length;++i) {
            Component c;
            if (!read(components+i*16,c)) { error="CAMERA_COMPONENT_UNREADABLE"; return false; }
            if (c.type-firstType<typeCount) {
                if (!pointer(c.value)||!candidates.insert(c.value).second) { error="CAMERA_COMPONENT_INVALID_OR_DUPLICATE"; return false; }
            }
        }
        U componentsAgain=0; std::uint64_t lengthAgain=0;
        if (!read(gameObject+0x20,componentsAgain)||!read(gameObject+0x30,lengthAgain)||componentsAgain!=components||lengthAgain!=length) {
            error="CAMERA_COMPONENT_LIST_CHANGED"; return false;
        }
        node=next;
    }
    if (candidates.size()!=1) { error="CAMERA_CANDIDATES_NOT_UNIQUE_count_"+std::to_string(candidates.size()); return false; }
    result.native=*candidates.begin();
    U activeVtable=0,activePredicate=0; std::uint8_t active=0;
    if (!read(result.native,activeVtable)||!read(activeVtable+0xC8,activePredicate)||activePredicate!=unity+0x2D7C50||
        !read(result.native+0x28,active)||!active) { error="CAMERA_NOT_ACTIVE_OR_PREDICATE_MISMATCH"; return false; }
    U managedClass=0,nativeAgain=0; char className[160]{};
    if (!read(result.native+0x18,result.handle)||!resolveHandle(result.handle,result.managed)||!pointer(result.managed)||
        !readClassName(result.managed,managedClass,className)||managedClass!=cameraClass||std::strcmp(className,"Camera")||
        !read(result.managed+0x10,nativeAgain)||nativeAgain!=result.native) {
        error="CAMERA_WRAPPER_AND_NATIVE_IDENTITY_UNCONFIRMED"; return false;
    }
    U vtable=0,predicate=0; std::uint8_t projectionDirty=0,viewDirty=0;
    read(result.native,vtable); read(vtable+0xC8,predicate);
    read(result.native+0x500,projectionDirty); read(result.native+0x502,viewDirty);
    diagnostic::printf("[CAMERA IDENTITY] handle_kind=%s native=%p active_predicate_rva=0x%llX projection_dirty=%u view_dirty=%u\n",(result.handle&1)?"odd":"even",reinterpret_cast<void*>(result.native),static_cast<unsigned long long>(predicate-unity),projectionDirty,viewDirty);
    if (!(poseOnly?inputPosition(unity,result,error):inputFrame(unity,result,error))) return false;
    U sentinelAgain=0,handleAgain=0,backAgain=0;
    if (!tag(unity,sentinelAgain,error)||sentinelAgain!=sentinel||!read(result.native+0x28,active)||!active||!read(result.native+0x18,handleAgain)||handleAgain!=result.handle||
        !read(result.managed+0x10,backAgain)||backAgain!=result.native) { error="CAMERA_IDENTITY_CHANGED"; return false; }
    return true;
}

static int diagnostic() {
    diagnostic::puts("\n=== Rust preview camera research p4 (C1-U1; clean projection and transform view) ===");
    U base=0,unity=0;
    if (!capture_test::profiles(base,unity)||!camera_profile::guard(unity)||!camera_profile::c1guard(base)||!camera_inputs::guard(unity)||!activeGuard(unity)) return 2;
    Frame camera; std::string error;
    if (!frame(base,unity,camera,error)) { diagnostic::printf("[CAMERA BLOCKED] %s\n",error.c_str()); return 1; }
    U vtable=0,predicate=0;
    read(camera.native,vtable); read(vtable+0xC8,predicate);
    diagnostic::printf("[CAMERA CANDIDATE] decoded handle/wrapper/native class linkage passed; handle_kind=%s native=%p active_predicate_rva=0x%llX\n",(camera.handle&1)?"odd":"even",reinterpret_cast<void*>(camera.native),static_cast<unsigned long long>(predicate-unity));
    diagnostic::printf("[CAMERA] pos=(%.6f,%.6f,%.6f) forward=(%.6f,%.6f,%.6f) aspect=%.6f viewport=(%.3f,%.3f,%.3f,%.3f)\n",camera.position.x,camera.position.y,camera.position.z,camera.forward.x,camera.forward.y,camera.forward.z,camera.matrices.projection[5]/camera.matrices.projection[0],camera.viewport[0],camera.viewport[1],camera.viewport[2],camera.viewport[3]);
    for (unsigned i=0;i<4;++i) diagnostic::printf("[CAMERA MATRIX] view_row%u=(%.6f,%.6f,%.6f,%.6f) projection_row%u=(%.6f,%.6f,%.6f,%.6f)\n",i,camera.matrices.view[i],camera.matrices.view[i+4],camera.matrices.view[i+8],camera.matrices.view[i+12],i,camera.matrices.projection[i],camera.matrices.projection[i+4],camera.matrices.projection[i+8],camera.matrices.projection[i+12]);
    diagnostic::puts("[CAMERA SCOPE] Transform view calculated locally; projection source reported above. Active flag read using code-checked predicate. Visual alignment remains unvalidated. No engine functions were invoked.");
    return 0;
}
}
