#pragma once
#include "silent_code.generated.h"
#include "socket_code.generated.h"
#include "terrain_code.generated.h"
#include "message_code.generated.h"
#include "socket_catalog.h"
#include "construction_controls.h"
#include "action_origin.h"

// Native construction trial: one in-flight request, on the thread observed
// performing an ordinary DoPlace in this process. Advance after replication.
namespace silent_foundation {
struct Vec { float x=0,y=0,z=0; };
struct Target {
    std::uint32_t valid=1;
    Vec rayOrigin,rayDirection;
    std::uint32_t padding=0;
    U entity=0,socket=0;
    std::uint32_t onTerrain=1;
    Vec position,normal{0,1,0},rotation;
    unsigned char tail[48]{};
};
static_assert(sizeof(Target)==136&&offsetof(Target,rayOrigin)==4&&offsetof(Target,entity)==32&&
    offsetof(Target,onTerrain)==48&&offsetof(Target,position)==52&&offsetof(Target,rotation)==76);
struct Context { U planner=0,owner=0; };
struct Bootstrap {
    U planner=0,klass=0,construction=0,payloadClass=0;
    DWORD thread=0;ULONGLONG tick=0;
    Vec position,ray,rotation;
};
struct Calibration { blueprint::Vec3 socketOffset;double socketYaw=0;bool ready=false; };
// C2-U1 square terrain foundation: P18 trace 5 measured a zero position
// offset and yaw -0.000013 degrees (float rounding). Generated traces 6-8,
// 10-13 were confirmed against replicated poses with entity/socket IDs zero.
// This geometry belongs to the guarded build/prefab, not a live reference
// foundation or the preview's F2/Insert anchor. See foundation-geometry-evidence.json.
static void useProfileGeometry(bool guarded);
struct Request { Target target;Bootstrap binding;blueprint::Piece desired;U local=0,definition=0;ULONGLONG tick=0;int index=-1;std::vector<socket_catalog::Attachment> attachments; };
inline std::mutex mutex;
inline Bootstrap bootstrap;
inline Calibration calibration;
inline Request pending;
inline U imageBase=0;
inline HWND window=nullptr;
inline CallbackGate windowGate;
inline UINT messageId=0;
inline std::atomic<bool(*)(UINT)> additionalMessage{nullptr};
inline std::atomic<bool(*)(HWND,UINT,WPARAM,LPARAM)> additionalInput{nullptr};
inline construction_controls::Completion completion;
inline std::atomic<bool> enabled{false},queued{false};
inline std::atomic<int> result{0}; // 1 forwarded, negatives blocked
inline std::atomic<DWORD> fault{0};
inline thread_local bool submitting=false;
inline thread_local bool forwarded=false;
inline thread_local bool filterSeen=false;
inline thread_local Target expected;
inline thread_local Bootstrap activeBinding;
inline thread_local std::uint32_t expectedPrefab=72949757;
inline thread_local U expectedEntity=0;
inline thread_local char expectedSocket[1025]{}; // UTF-8 socket identity; POD TLS is unload-safe.
inline socket_catalog::Catalog catalog;
inline int waiting=-1;inline ULONGLONG sentTick=0;
inline blueprint::Piece waitingPiece;
inline bool pressUsed=false;
inline ULONGLONG queueTick=0;
inline bool failedUntilRelease=false;
inline bool equipmentWait=false;
inline construction_controls::RetryWindow retries;
inline ULONGLONG confirmedTick=0;
static void useProfileGeometry(bool guarded) {
    calibration=guarded?Calibration{{0,0,0},0,true}:Calibration{};
}

static Vec vec(blueprint::Vec3 p){return {static_cast<float>(p.x),static_cast<float>(p.y),static_cast<float>(p.z)};}
static blueprint::Vec3 vec(Vec p){return {p.x,p.y,p.z};}
static double yaw(blueprint::Quat q){return std::remainder(2*std::atan2(q.y,q.w)*180/3.14159265358979323846,360.0);}
static double heading(Vec p){return std::atan2(p.x,p.z)*180/3.14159265358979323846;}
static bool closeVec(Vec a,Vec b){return preview::distance(vec(a),vec(b))<0.0001;}
template<class T> static T word(const unsigned char* bytes,std::size_t offset){T value{};std::memcpy(&value,bytes+offset,sizeof(value));return value;}
static bool rootTerrain(const unsigned char* raw) {
    return raw[16]==0&&word<std::uint32_t>(raw,32)==1&&word<std::uint32_t>(raw,36)==0&&
        word<std::uint32_t>(raw,44)==0&&raw[72]==0&&word<std::uint32_t>(raw,76)==0&&
        word<std::uint32_t>(raw,116)==72949757&&word<U>(raw,136)==0;
}
static bool ordinaryTerrain(const unsigned char* raw) {
    const Vec normal=word<Vec>(raw,120);
    const double norm=std::sqrt(normal.x*normal.x+normal.y*normal.y+normal.z*normal.z);
    return rootTerrain(raw)&&blueprint::finite(vec(normal))&&normal.y>0&&norm>0.99&&norm<1.01;
}
static bool plainTerrain(const unsigned char* raw) {
    return rootTerrain(raw)&&closeVec(word<Vec>(raw,120),{0,1,0});
}
static Target makeTarget(const blueprint::Piece& desired,blueprint::Vec3 eye,const Calibration& c) {
    if(!c.ready||!socket_catalog::terrainFoundation(desired)||!socket_catalog::knownRoles.contains(desired.numericPrefab)||socket_catalog::knownRoles.at(desired.numericPrefab)!=preview::role(desired.prefab)||
       !blueprint::finite(eye)||!blueprint::finite(desired.position)||std::abs(desired.rotation.x)>0.0001||std::abs(desired.rotation.z)>0.0001)
        throw std::runtime_error("Foundation terrain geometry unavailable or tilted");
    Target t;
    const auto point=blueprint::add(desired.position,blueprint::rotate(desired.rotation,c.socketOffset));
    const auto delta=blueprint::subtract(point,eye);const double length=preview::distance(point,eye);
    if(!socket_catalog::inReach(eye,point)||std::hypot(delta.x,delta.z)<0.1)throw std::runtime_error("Foundation request outside trial reach");
    t.position=vec(point);t.rayOrigin=vec(eye);t.rayDirection=vec(blueprint::Vec3{delta.x/length,delta.y/length,delta.z/length});
    t.rotation.y=static_cast<float>(std::remainder(yaw(desired.rotation)-heading(t.rayDirection)-c.socketYaw,360.0));
    return t;
}
static bool payloadMatches(const unsigned char* raw,const Target& t,U klass,std::uint32_t prefab=72949757,U entity=0,std::uint32_t socket=0) {
    return word<U>(raw,0)==klass&&raw[16]<=1&&word<std::uint32_t>(raw,32)==t.onTerrain&&word<std::uint32_t>(raw,36)==0&&word<std::uint32_t>(raw,44)==0&&
        raw[72]==0&&word<std::uint32_t>(raw,76)==socket&&word<std::uint32_t>(raw,116)==prefab&&word<U>(raw,136)==entity&&
        closeVec(word<Vec>(raw,120),t.normal)&&closeVec(word<Vec>(raw,48),t.rayOrigin)&&
        closeVec(word<Vec>(raw,60),t.rayDirection)&&closeVec(word<Vec>(raw,104),t.position)&&closeVec(word<Vec>(raw,20),t.rotation);
}
// The guarded native builder also copies the NORMAL plan's global preview
// snap flag/pose into its private pooled message (+72, +80..103). Looking at
// a snap surface can therefore contaminate an otherwise independent Target.
// Validate all other fields before clearing only this optional preview context.
// Do not change the global preview, parent/socket, ray, rotation or permissions.
static bool independentPayload(unsigned char* raw,const Target& target,U klass,
                               std::uint32_t prefab,U entity,std::uint32_t socket) {
    if(raw[72]>1)return false;
    unsigned char candidate[144];std::memcpy(candidate,raw,sizeof(candidate));
    candidate[72]=0;std::memset(candidate+80,0,24);
    if(!payloadMatches(candidate,target,klass,prefab,entity,socket))return false;
    if(raw[72]){raw[72]=0;std::memset(raw+80,0,24);}
    return true;
}
// The guarded builder loads Pool.Get<T>'s MethodInfo from +0x1113B878.
// Its allocator follows Get.rgctx[2] -> declaringClass.rgctx[11] to
// new<T>, whose rgctx[1] is the exact class used by its final cast.
// Resolve AFTER the synchronous builder allocates its message: lazy contexts
// are then initialized. Never assume the unobfuscated server type's name.
// See p36-pool-native.json and p42-generic-allocation-native.json.
static bool builderPayloadClass(U base,U& klass) {
    klass=0;
    auto walk=[&](std::array<U,8>& chain)->bool {
        return read(base+0x1113B878,chain[0])&&pointer(chain[0])&&
            read(chain[0]+0x38,chain[1])&&pointer(chain[1])&&
            read(chain[1]+0x10,chain[2])&&pointer(chain[2])&&
            read(chain[2]+0x20,chain[3])&&pointer(chain[3])&&
            read(chain[3]+0xC0,chain[4])&&pointer(chain[4])&&
            read(chain[4]+0x58,chain[5])&&pointer(chain[5])&&
            read(chain[5]+0x38,chain[6])&&pointer(chain[6])&&
            read(chain[6]+8,chain[7])&&pointer(chain[7]);
    };
    std::array<U,8> first{},second{};U poolEntry=0,newEntry=0;
    if(!base||!walk(first)||!read(first[0],poolEntry)||poolEntry!=base+messagePoolRva||
       !read(first[5],newEntry)||newEntry!=base+messageNewRva||!walk(second)||first!=second)return false;
    klass=first[7];return true;
}
// Ordinary requests always pass unchanged. Only our own synchronous builder
// invocation can clear unrelated preview snapping on its checked message.
static bool filter(unsigned site,U receiver,U action,U payload) {
    if(!submitting)return true;
    filterSeen=true;
    if(construction_controls::paused())return false;
    unsigned char raw[144]{};wchar_t name[97]{};
    placement_trace::managedName(action,name);
    std::uint32_t socket=0;
    if(expectedSocket[0]) {
        if(!copyLocal(payload,raw,sizeof(raw)))return false;
        socket=word<std::uint32_t>(raw,76);client_pool::Table pool;std::string error,value;
        if(!socket||!client_pool::snapshot(imageBase,pool,error)||!pool.values.contains(socket)||!socket_catalog::text(pool.values.at(socket),value)||value!=expectedSocket){result.store(-5);return false;}
    }
    if(site!=5||receiver!=activeBinding.planner||GetCurrentThreadId()!=activeBinding.thread||std::wcscmp(name,L"DoPlace")||
       !copyLocal(payload,raw,sizeof(raw))){result.store(-5);return false;}
    const bool previewSnapped=raw[72]!=0;
    U payloadClass=activeBinding.payloadClass;
    if(!payloadClass) {
        if(!builderPayloadClass(imageBase,payloadClass)||word<U>(raw,0)!=payloadClass) {
            char type[160]{};U actual=0;readClassName(payload,actual,type);
            diagnostic::printf("[SILENT MESSAGE IDENTITY BLOCKED] expected=%016llX actual=%016llX type=%s; native allocator metadata unavailable or different\n",payloadClass,actual,type);
            result.store(-5);return false;
        }
        static thread_local U reported=0;
        if(reported!=payloadClass){reported=payloadClass;diagnostic::printf("[SILENT MESSAGE IDENTITY] class=%016llX source=current native allocator; no ordinary placement required\n",payloadClass);}
    }
    if(!independentPayload(raw,expected,payloadClass,expectedPrefab,expectedEntity,socket)){
        diagnostic::printf("[SILENT PAYLOAD REJECTED] prefab=%u preview_snapped=%u; independent target mismatch\n",expectedPrefab,static_cast<unsigned>(previewSnapped));
        result.store(-5);return false;
    }
    if(previewSnapped) {
        // This object is the current builder's message, still owned by this
        // thread. It is sent synchronously, then returned by the native builder.
        std::memcpy(reinterpret_cast<void*>(payload+72),raw+72,1);
        std::memcpy(reinterpret_cast<void*>(payload+80),raw+80,24);
        unsigned char verified[144]{};
        if(!copyLocal(payload,verified,sizeof(verified))||std::memcmp(raw,verified,sizeof(raw))){result.store(-5);return false;}
        diagnostic::printf("[SILENT SNAP CONTEXT] prefab=%u cleared normal-preview snap on automatic request; target and view unchanged\n",expectedPrefab);
    }
    forwarded=true;return true;
}
using Owner=U(__fastcall*)(U,U);
static bool entityCollection(Collection& c) {
    U klass=0,fields=0,realm=0,dictionary=0;
    if(!staticFields(imageBase,0x11209710,klass,fields,"silent entity holder")||
       !wrapper(fields,0x18,realmDecode,realm,"silent realm")||!wrapper(realm,0x18,listDecode,dictionary,"silent dictionary")||
       !readCollection(dictionary,c)||c.count<1||c.count>16384)return false;
    return true;
}
static bool buildable(U planner,std::uint32_t desired);
// C2-U1 HeldEntity deployment getter 0x12A0FA0: flags >> 10 & 1.
// Ownership/capability alone also match spare plans kept in the inventory.
static bool deployed(U planner,bool& value){std::uint32_t flags=0;if(!read(planner+0x1C8,flags))return false;value=(flags&1024)!=0;return true;}
static int ownedPlanner(const Collection& c,const Bootstrap& b,U local,Owner owner,U& selected,std::uint32_t desired=72949757) {
    unsigned count=0,owned=0,unsupported=0,compatible=0;selected=0;
    for(std::int32_t i=0;i<c.count;++i) {
        U entity=0,klass=0;
        if(!read(c.array+0x20+static_cast<U>(i)*8,entity)||!read(entity,klass))return -10;
        if(klass!=b.klass)continue;
        if(owner(entity,0)!=local)continue;
        ++owned;
        // Deployable Planners share the same class and owner. Their allowed
        // construction list excludes building blocks. Selection itself may
        // change between wall/roof requests, so it is not an identity check.
        if(!buildable(entity,desired)){++unsupported;continue;}
        ++compatible;bool equipped=false;if(!deployed(entity,equipped))return -10;if(!equipped)continue;
        if(++count>1){selected=0;return -8;}
        selected=entity;
    }
    diagnostic::printf("[SILENT PLANNER MATCH] owned=%u incompatible=%u compatible=%u deployed=%u requested_prefab=%u\n",owned,unsupported,compatible,count,desired);
    return count==1?0:-7;
}
struct NativePlacement { float position[3]{},rotation[4]{};unsigned char tail[20]{}; };
static_assert(sizeof(NativePlacement)==48);
using SocketPlacement=NativePlacement*(__fastcall*)(NativePlacement*,U,const Target*,U);
static bool poseMatches(const NativePlacement& pose,const blueprint::Piece& desired) {
    auto predicted=desired;predicted.position={pose.position[0],pose.position[1],pose.position[2]};predicted.rotation={pose.rotation[0],pose.rotation[1],pose.rotation[2],pose.rotation[3]};
    return blueprint::finite(predicted.position)&&blueprint::finite(predicted.rotation)&&std::abs(blueprint::norm2(predicted.rotation)-1)<0.01&&
        preview::distance(predicted.position,desired.position)<0.04&&preview::orientationError(predicted,desired)<1;
}
static int terrainPose(Target& target,const blueprint::Piece& desired,blueprint::Vec3 eye,U object,U method,SocketPlacement trial) {
    bool fit=false;
    for(unsigned attempt=0;attempt<3;++attempt){NativePlacement predicted{};trial(&predicted,object,&target,method);
        if(poseMatches(predicted,desired)){fit=true;break;}
        blueprint::Quat q{predicted.rotation[0],predicted.rotation[1],predicted.rotation[2],predicted.rotation[3]};blueprint::Vec3 p{predicted.position[0],predicted.position[1],predicted.position[2]};
        if(!blueprint::finite(p)||!blueprint::finite(q)||std::abs(blueprint::norm2(q)-1)>.01)return -11;
        const auto corrected=blueprint::add(vec(target.position),blueprint::subtract(desired.position,p));const auto d=blueprint::subtract(corrected,eye);const double length=preview::distance(corrected,eye),oldHeading=heading(target.rayDirection);
        if(!socket_catalog::inReach(eye,corrected)||length<.1)return -13;
        target.position=vec(corrected);target.rayDirection=vec(blueprint::Vec3{d.x/length,d.y/length,d.z/length});target.rotation.y+=static_cast<float>(yaw(desired.rotation)-yaw(q)+oldHeading-heading(target.rayDirection));
    }
    if(!fit)return -11;
    return 0;
}
static Target relativePayload(Target t,const blueprint::Piece& parent) {
    const auto inverse=blueprint::inverse(parent.rotation);
    t.rayOrigin=vec(blueprint::rotate(inverse,blueprint::subtract(vec(t.rayOrigin),parent.position)));
    t.rayDirection=vec(blueprint::rotate(inverse,vec(t.rayDirection)));
    t.position=vec(blueprint::rotate(inverse,blueprint::subtract(vec(t.position),parent.position)));
    t.normal=vec(blueprint::rotate(inverse,vec(t.normal)));return t;
}
static bool buildable(U planner,std::uint32_t desired) {
    U array=0;if(!read(planner+0x350,array))return false;std::vector<U> values;if(!socket_catalog::array(array,128,values))return false;
    for(U entity:values){std::uint32_t id=0;if(read(entity+0x54,id)&&id==desired)return true;}return false;
}
static bool socketSkip(const socket_catalog::Attachment& a,const char* stage,const char* detail="none") {
    diagnostic::printf("[SILENT SOCKET CHECK] parent=%p socket=%s stage=%s detail=%s\n",reinterpret_cast<void*>(a.entity),a.female.name.c_str(),stage,detail);return true;
}
static bool socketBinding(U base,U klass,U& fn,U& metadata) {
    return read(klass+0x138+socketPlacementSlot*16,fn)&&fn==base+socketPlacementRva&&
        read(klass+0x138+socketPlacementSlot*16+8,metadata)&&pointer(metadata);
}
static int attachedTarget(const Request& r,const Collection& c,Target& t,U& network,blueprint::Piece& parent,std::string& name) {
    U socketClass=0,fn=0,metadata=0,buildingClass=0;
    bool outOfReach=false,inReach=false;
    if(r.attachments.empty()||!read(r.attachments.front().male.object,socketClass)||!socketBinding(imageBase,socketClass,fn,metadata)||!read(imageBase+0x1123E660,buildingClass))return -12;
    for(const auto& a:r.attachments) {
        bool present=false;for(int i=0;i<c.count;++i){U entity=0;if(!read(c.array+32+static_cast<U>(i)*8,entity))return -10;present|=entity==a.entity;}
        if(!present){socketSkip(a,"parent_not_in_collection");continue;}
        U klass=0,net=0;std::uint32_t prefab=0;capture_test::PoseRead pose;std::string error;
        if(!read(a.entity,klass)||klass!=buildingClass||!read(a.entity+0x54,prefab)||prefab!=a.parent.numericPrefab){socketSkip(a,"parent_identity");continue;}
        if(!capture_test::readRootPose(a.entity,pose,error)){socketSkip(a,"parent_pose",error.c_str());continue;}
        if(!read(a.entity+0x88,net)||!read(net+32,network)||network==0){socketSkip(a,"parent_network_id");continue;}
        parent=a.parent;parent.position={pose.local.position[0],pose.local.position[1],pose.local.position[2]};parent.rotation={pose.local.rotation[0],pose.local.rotation[1],pose.local.rotation[2],pose.local.rotation[3]};
        if(preview::distance(parent.position,a.parent.position)>0.0001||preview::angle(parent.rotation,a.parent.rotation)>0.001){socketSkip(a,"parent_pose_changed");continue;}
        socket_catalog::Socket f,m;
        if(!socket_catalog::readSocket(a.female.object,socketClass,f)||!socket_catalog::same(f,a.female)){socketSkip(a,"female_socket_changed_or_unreadable");continue;}
        if(!socket_catalog::readSocket(a.male.object,socketClass,m)||!socket_catalog::same(m,a.male)){socketSkip(a,"male_socket_changed_or_unreadable");continue;}
        t=r.target;t.entity=a.entity;t.socket=f.object;t.onTerrain=0;t.position=vec(a.point);t.normal={0,0,0};
        const auto rayPoint=a.surfaceRay?a.rayPoint:a.point;
        auto twig=r.desired;twig.grade=0;
        if(a.surfaceRay&&!placement_preflight::triangleSurfacePoint(r.desired,rayPoint)&&!upgrade_surface::onModel(twig,rayPoint)){socketSkip(a,"model_surface_point_invalid");continue;}
        const auto delta=blueprint::subtract(rayPoint,vec(t.rayOrigin));const auto distance=preview::distance(rayPoint,vec(t.rayOrigin));
        if(!socket_catalog::inReach(vec(t.rayOrigin),a.point)){outOfReach=true;socketSkip(a,"socket_out_of_reach");continue;}
        if(!std::isfinite(distance)||distance<.1){socketSkip(a,"ray_point_invalid");continue;}
        inReach=true;
        t.rayDirection=vec(blueprint::Vec3{delta.x/distance,delta.y/distance,delta.z/distance});
        if(a.surfaceRay)diagnostic::printf("[SILENT SURFACE RAY] prefab=%u surface=(%.6f,%.6f,%.6f) socket_m=%.3f; attachment and reach unchanged\n",r.desired.numericPrefab,rayPoint.x,rayPoint.y,rayPoint.z,preview::distance(a.point,vec(t.rayOrigin)));
        std::memcpy(reinterpret_cast<unsigned char*>(&t)+88,&r.local,8);
        const int rotationStep=a.male.rotationDegrees>=15&&a.male.rotationDegrees<=360?a.male.rotationDegrees:90;
        for(int rotationValue=0;rotationValue<360;rotationValue+=rotationStep) {
            const float rotation=static_cast<float>(rotationValue);
            t.rotation={0,rotation,0};NativePlacement predicted{};
            reinterpret_cast<SocketPlacement>(fn)(&predicted,m.object,&t,metadata);
            auto predictedPiece=r.desired;predictedPiece.position={predicted.position[0],predicted.position[1],predicted.position[2]};predictedPiece.rotation={predicted.rotation[0],predicted.rotation[1],predicted.rotation[2],predicted.rotation[3]};
            const double norm=blueprint::norm2(predictedPiece.rotation);
            diagnostic::printf("[SILENT SOCKET POSE] parent=%p socket=%s input_yaw=%.1f predicted=(%.6f,%.6f,%.6f) q=(%.6f,%.6f,%.6f,%.6f) norm2=%.6f position_error_m=%.6f angle_error_deg=%.6f\n",reinterpret_cast<void*>(a.entity),f.name.c_str(),rotation,predictedPiece.position.x,predictedPiece.position.y,predictedPiece.position.z,predictedPiece.rotation.x,predictedPiece.rotation.y,predictedPiece.rotation.z,predictedPiece.rotation.w,norm,preview::distance(predictedPiece.position,r.desired.position),std::isfinite(norm)&&norm>0.01?preview::orientationError(predictedPiece,r.desired):-1.0);
            if(poseMatches(predicted,r.desired)){name=f.name;diagnostic::printf("[SILENT SOCKET] prefab=%u parent_id=%llu socket=%s input_yaw=%.1f native_pose=matched\n",r.desired.numericPrefab,network,name.c_str(),rotation);return 0;}
        }
    }
    return outOfReach&&!inReach?-13:-11;
}
static int invoke(const Request& r) {
    auto eye=vec(r.target.rayOrigin);
    if(action_origin::configured()&&!action_origin::position(eye))return -13;
    Bootstrap b=r.binding;U definitionClass=0,plannerClass=0;Collection c;std::uint32_t id=0;float hold=0;
    if(!socket_catalog::supported(r.desired.numericPrefab)||!read(imageBase+0x111C30B8,plannerClass)||!entityCollection(c))return -10;
    U named=0;char className[160]{};
    // The class usage slot can still be an unresolved metadata token. The
    // bootstrap class then comes from actual Planner objects, not that token.
    if(readClassName(reinterpret_cast<U>(&plannerClass),named,className)&&!std::strcmp(className,"Planner")&&plannerClass!=b.klass)return -10;
    if(!readClassName(reinterpret_cast<U>(&b.klass),named,className)||named!=b.klass||std::strcmp(className,"Planner"))return -10;
    const Owner ownerGetter=reinterpret_cast<Owner>(imageBase+ownerGetterRva);
    U selected=0;const int found=ownedPlanner(c,b,r.local,ownerGetter,selected,r.desired.numericPrefab);if(found)return found;b.planner=selected;
    const U owner=ownerGetter(b.planner,0);if(!owner||owner!=r.local)return -4;
    char definitionName[160]{};
    if(!buildable(b.planner,r.desired.numericPrefab)||!pointer(r.definition)||!readClassName(r.definition,definitionClass,definitionName)||std::strcmp(definitionName,"Construction"))return -3;
    if(!read(r.definition+0x88,id)||id!=r.desired.numericPrefab||!read(r.definition+0x110,hold)||!std::isfinite(hold)||hold!=0)return -3;
    U current=0;if(!read(b.planner+0x318,current))return -3;
    if(current!=r.definition){using Select=void(__fastcall*)(U,U,U);reinterpret_cast<Select>(imageBase+selectConstructionRva)(b.planner,r.definition,0);}
    bool equipped=false;
    if(!read(b.planner+0x318,current)||current!=r.definition||ownerGetter(b.planner,0)!=r.local||!deployed(b.planner,equipped)||!equipped)return -3;
    b.construction=current;
    // Normal client placement selects Construction before querying its sockets.
    // This changes only the local plan selection; pose failure still sends no RPC.
    Target target=r.target;U network=0;blueprint::Piece parent;std::string socketName;
    if(socket_catalog::terrainFoundation(r.desired)&&r.attachments.empty()) {
        Calibration geometry=calibration;
        if(catalog.terrain.contains(r.desired.numericPrefab)){const auto& t=catalog.terrain.at(r.desired.numericPrefab);geometry={t.position,-yaw(t.rotation),true};}
        else if(r.desired.numericPrefab!=72949757)return -12;
        const auto terrainPoint=blueprint::add(r.desired.position,blueprint::rotate(r.desired.rotation,geometry.socketOffset));
        if(!socket_catalog::inReach(eye,terrainPoint)||!placement_preflight::foundationClearOfPlayer(r.desired,eye)||std::hypot(terrainPoint.x-eye.x,terrainPoint.z-eye.z)<0.1)return -13;
        target=makeTarget(r.desired,eye,geometry);
        if(r.desired.numericPrefab!=72949757){
            const auto terrain=catalog.terrain.find(r.desired.numericPrefab);U klass=0,fn=0,method=0;
            if(terrain==catalog.terrain.end()||!read(terrain->second.object,klass)||klass!=terrain->second.klass||!read(klass+0x138+socketPlacementSlot*16,fn)||fn!=imageBase+terrainPlacementRva||!read(klass+0x138+socketPlacementSlot*16+8,method)||!pointer(method))return -12;
            const int fit=terrainPose(target,r.desired,eye,terrain->second.object,method,reinterpret_cast<SocketPlacement>(fn));if(fit)return fit;
            diagnostic::printf("[SILENT TERRAIN POSE] prefab=%u native root pose matched\n",r.desired.numericPrefab);
        }
    }else {auto refreshed=r;refreshed.target.rayOrigin=vec(eye);const int fit=attachedTarget(refreshed,c,target,network,parent,socketName);if(fit)return fit;}
    activeBinding=b;expected=network?relativePayload(target,parent):target;expectedPrefab=r.desired.numericPrefab;expectedEntity=network;strncpy_s(expectedSocket,socketName.c_str(),_TRUNCATE);
    forwarded=false;filterSeen=false;submitting=true;Context context{b.planner,owner};
    diagnostic::printf("[SILENT PLANNER] current_owned=%p prefab=%u thread=%lu\n",reinterpret_cast<void*>(b.planner),id,GetCurrentThreadId());
    using Builder=void(__fastcall*)(U,const Target*,const Context*,U);
    reinterpret_cast<Builder>(imageBase+builderRva)(b.planner,&target,&context,0);
    submitting=false;return forwarded?1:filterSeen?-5:-14;
}
static int guardedInvoke(const Request* r) {
    __try {return invoke(*r);} __except(EXCEPTION_EXECUTE_HANDLER){submitting=false;fault.store(GetExceptionCode());return -6;}
}
using Invocation=int(*)(const Request*);
static int dispatch(const Request& r,DWORD thread,bool focused,bool held,ULONGLONG now,Invocation call=guardedInvoke) {
    if(!enabled.load()||!r.binding.thread||thread!=r.binding.thread||!focused||!held||now<r.tick||now-r.tick>200)return -2;
    return call(&r);
}
static LRESULT CALLBACK procedure(HWND hwnd,UINT message,WPARAM w,LPARAM l) {
    if(auto input=additionalInput.load();input&&input(hwnd,message,w,l))return 0;
    if(auto handler=additionalMessage.load();handler&&handler(message))return 0;
    if(message==messageId) {
        Request r;{std::lock_guard<std::mutex> lock(mutex);r=pending;}
        if(!enabled.load()||!queued.exchange(false))return 0;
        result.store(dispatch(r,GetCurrentThreadId(),GetForegroundWindow()==hwnd,construction_keys::held(construction_keys::Assist)&&!construction_controls::paused(),GetTickCount64()));return 0;
    }
    return reinterpret_cast<WNDPROC>(windowGate.data->original)(hwnd,message,w,l);
}
static std::string textFile(const std::wstring& path) {
    std::ifstream f(path,std::ios::binary|std::ios::ate);if(!f)throw std::runtime_error("Session trace not found");
    const auto n=f.tellg();if(n<1||n>32768)throw std::runtime_error("Invalid session trace size");
    std::string text(static_cast<std::size_t>(n),'\0');f.seekg(0);f.read(text.data(),n);if(!f)throw std::runtime_error("Incomplete trace");return text;
}
static void loadBootstrap(const std::wstring& directory) {
    const auto processText=textFile(directory+L"bootstrap.process.json");const auto process=strict_json::Parser(processText).parse();
    if(strict_json::number(process.get("pid"))!=GetCurrentProcessId())throw std::runtime_error("Trace belongs to another Rust process");
    const auto text=textFile(directory+L"bootstrap.trace.json");const auto trace=strict_json::Parser(text).parse();
    if(strict_json::text(trace.get("schema"))!="rust-litematica.placement-trace"||strict_json::text(trace.get("profile"))!="C2-U1"||
       strict_json::text(trace.get("action"))!="DoPlace"||strict_json::number(trace.get("site"))!=5)throw std::runtime_error("Unexpected trace path");
    const auto hex=strict_json::text(trace.get("raw_hex"));if(hex.size()!=288)throw std::runtime_error("Wrong trace payload size");
    unsigned char raw[144]{};for(unsigned i=0;i<144;++i){unsigned value=0;for(unsigned j=0;j<2;++j){const char ch=hex[2*i+j];if(ch>='0'&&ch<='9')value=16*value+ch-'0';else if(ch>='A'&&ch<='F')value=16*value+ch-'A'+10;else throw std::runtime_error("Invalid trace hex");}raw[i]=static_cast<unsigned char>(value);}
    if(!ordinaryTerrain(raw))throw std::runtime_error("Bootstrap is not an ordinary terrain foundation request");
    bootstrap.planner=static_cast<U>(strict_json::number(trace.get("receiver")));bootstrap.klass=static_cast<U>(strict_json::number(trace.get("receiver_class")));
    bootstrap.construction=static_cast<U>(strict_json::number(trace.get("construction")));bootstrap.payloadClass=word<U>(raw,0);
    bootstrap.thread=static_cast<DWORD>(strict_json::number(trace.get("thread")));bootstrap.tick=static_cast<ULONGLONG>(strict_json::number(trace.get("tick")));
    bootstrap.position=word<Vec>(raw,104);bootstrap.ray=word<Vec>(raw,60);bootstrap.rotation=word<Vec>(raw,20);
    if(GetTickCount64()<bootstrap.tick||GetWindowThreadProcessId(window,nullptr)!=bootstrap.thread)
        throw std::runtime_error("Window thread does not match the observed placement thread");
}
static bool acceptOrdinary(const placement_trace::Record& r,DWORD windowThread) {
    if(r.automatic||!r.forwarded||!r.payloadReadable||r.site!=5||r.thread!=windowThread||
       r.definitionId!=72949757||std::wcscmp(r.action,L"DoPlace")||!ordinaryTerrain(r.raw)||
       !pointer(r.receiver)||!pointer(r.receiverClass)||!pointer(r.construction)||!pointer(r.payloadClass)||word<U>(r.raw,0)!=r.payloadClass||
       r.tick<=bootstrap.tick)return false;
    Bootstrap b;b.planner=r.receiver;b.klass=r.receiverClass;b.construction=r.construction;b.payloadClass=r.payloadClass;
    b.thread=r.thread;b.tick=r.tick;b.position=word<Vec>(r.raw,104);b.ray=word<Vec>(r.raw,60);b.rotation=word<Vec>(r.raw,20);
    if(!blueprint::finite(vec(b.position))||!blueprint::finite(vec(b.ray))||!blueprint::finite(vec(b.rotation))||
       std::hypot(b.ray.x,b.ray.z)<0.1)return false;
    if(queued.exchange(false))result.store(-2);
    bootstrap=b;
    return true;
}
static void ordinaryRecord(const placement_trace::Record& r) {
    if(acceptOrdinary(r,GetWindowThreadProcessId(window,nullptr)))
        diagnostic::printf("[SILENT BIND] refreshed ordinary trace; planner=%p reference=(%.6f,%.6f,%.6f)\n",reinterpret_cast<void*>(bootstrap.planner),bootstrap.position.x,bootstrap.position.y,bootstrap.position.z);
}
static std::wstring hint(bool locked,bool worldReady,bool visible,bool cameraReady,bool paused,int selected) {
    if(!locked)return L"Lock preview with Insert before holding E";
    if(!worldReady)return L"Waiting for a fresh world scan";
    if(!visible)return L"Show preview with F9";
    if(!cameraReady)return L"Waiting for a fresh camera sample";
    if(paused)return L"Release E after changing the blueprint";
    if(!enabled.load())return L"Submission disabled; check console";
    if(!bootstrap.thread)return L"Waiting for automatic current-session binding";
    if(!calibration.ready)return L"Foundation geometry guard failed; check console";
    if(!catalog.ready)return L"Client socket catalog unavailable; check console";
    if(failedUntilRelease)return L"Attempt paused: release E and check console";
    if(waiting>=0)return L"Waiting for the placed piece";
    if(pressUsed)return L"Waiting for the current request";
    if(selected<0)return L"Move closer to a supported missing piece";
    return L"Hold E: foundations, walls, then flat roof";
}
static bool guard(U base) {
    const bool matched=capture_test::codeProbe(base,0x12A0FA0,{0x8b,0x81,0xc8,0x01,0x00,0x00,0xc1,0xe8,0x0a,0x24,0x01,0xc3},"HeldEntity deployed predicate")&&
        capture_test::codeProbe(base,messagePoolRva,std::vector<unsigned char>(std::begin(messagePoolCode),std::end(messagePoolCode)),"native placement message pool allocator")&&
        capture_test::codeProbe(base,messageNewRva,std::vector<unsigned char>(std::begin(messageNewCode),std::end(messageNewCode)),"native placement message generic class cast")&&
        capture_test::codeProbe(base,builderRva,std::vector<unsigned char>(std::begin(builderCode),std::end(builderCode)),"entire active terrain request builder")&&
        capture_test::codeProbe(base,terrainPlacementRva,std::vector<unsigned char>(std::begin(terrainPlacementCode),std::end(terrainPlacementCode)),"terrain socket root placement")&&
        capture_test::codeProbe(base,ownerGetterRva,std::vector<unsigned char>(std::begin(ownerGetterCode),std::end(ownerGetterCode)),"entire Planner owner getter")&&
        capture_test::codeProbe(base,selectConstructionRva,std::vector<unsigned char>(std::begin(selectConstructionCode),std::end(selectConstructionCode)),"native Planner construction selection")&&
        capture_test::codeProbe(base,socketPlacementRva,std::vector<unsigned char>(std::begin(socketPlacementCode),std::end(socketPlacementCode)),"native ConstructionSocket placement")&&
        capture_test::codeProbe(base,socketPlacementCallerRva,std::vector<unsigned char>(std::begin(socketPlacementCallerCode),std::end(socketPlacementCallerCode)),"Construction socket placement dispatch slot 101")&&
        capture_test::codeProbe(base,libraryLookupRva,std::vector<unsigned char>(std::begin(libraryLookupCode),std::end(libraryLookupCode)),"prefab library dictionary and container")&&
        capture_test::codeProbe(base,libraryTypesRva,std::vector<unsigned char>(std::begin(libraryTypesCode),std::end(libraryTypesCode)),"prefab attribute type dictionary")&&
        capture_test::codeProbe(base,socketInitializationRva,std::vector<unsigned char>(std::begin(socketInitializationCode),std::end(socketInitializationCode)),"socket cached pose initialization");
    useProfileGeometry(matched);return matched;
}
static bool installWindow(HWND hwnd) {
    window=hwnd;
    messageId=RegisterWindowMessageW(L"RustLitematica.SilentFoundation.P42");
    const auto original=GetWindowLongPtrW(hwnd,GWLP_WNDPROC);
    if(!messageId||!original||!windowGate.create(reinterpret_cast<void*>(original),reinterpret_cast<void*>(&procedure)))return false;
    SetLastError(0);const auto before=SetWindowLongPtrW(hwnd,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(windowGate.code));
    if(!before&&GetLastError()){windowGate.disable();return false;}
    if(before!=original){SetWindowLongPtrW(hwnd,GWLP_WNDPROC,before);windowGate.disable();windowGate.drain();return false;}
    enabled.store(true);
    return true;
}
static bool currentBinding(U base,HWND hwnd,Bootstrap& b) {
    DWORD pid=0;const DWORD thread=GetWindowThreadProcessId(hwnd,&pid);U klass=0,again=0;char name[160]{};
    if(!thread||pid!=GetCurrentProcessId()||!read(base+0x111C30B8,klass))return false;
    if(!readClassName(reinterpret_cast<U>(&klass),again,name)||again!=klass||std::strcmp(name,"Planner")){
        Collection c;if(!entityCollection(c))return false;klass=0;
        for(int i=0;i<c.count;++i){U object=0,type=0;char text[160]{};if(!read(c.array+32+static_cast<U>(i)*8,object))return false;if(!readClassName(object,type,text)||std::strcmp(text,"Planner"))continue;if(klass&&klass!=type)return false;klass=type;}
        if(!klass)return false;
    }
    b={};b.klass=klass;b.thread=thread;b.tick=GetTickCount64();return true;
}
inline ULONGLONG catalogTick=0;
static void refreshSession() {
    if(waiting>=0||queued.load()||GetTickCount64()-catalogTick<1000)return;
    catalogTick=GetTickCount64();
    if(!bootstrap.thread){Bootstrap b;if(currentBinding(imageBase,window,b)){bootstrap=b;diagnostic::printf("[SILENT BIND] current window thread=%lu; equipped owned Planner resolved per request; no manual placement required\n",b.thread);}}
    if(catalog.ready&&catalog.definitions.size()==20)return;
    auto next=socket_catalog::snapshot(imageBase);
    if(next.ready){const bool changed=next.definitions.size()!=catalog.definitions.size()||next.rejected!=catalog.rejected;catalog=std::move(next);if(changed)diagnostic::printf("[SILENT CATALOG REFRESH] definitions=%zu rejected=%zu\n",catalog.definitions.size(),catalog.rejected.size());}
}
static bool start(U base,HWND hwnd,const std::wstring& directory) {
    imageBase=base;window=hwnd;
    (void)directory;
    catalog=socket_catalog::snapshot(base);
    diagnostic::printf("[SILENT SOCKET BINDING] slot=%llu rva=0x%llX; ordinary Construction caller guarded\n",static_cast<unsigned long long>(socketPlacementSlot),static_cast<unsigned long long>(socketPlacementRva));
    diagnostic::printf("[SILENT CATALOG] ready=%s definitions=%zu supported_paths=20 error=%s\n",catalog.ready?"YES":"NO",catalog.definitions.size(),catalog.error.empty()?"none":catalog.error.c_str());
    for(const auto& [id,reason]:catalog.rejected)diagnostic::printf("[BUILD PIECE BLOCKED] prefab_id=%u %s\n",id,reason.c_str());
    if(catalog.ready)for(const auto& [id,path]:catalog.paths){const auto range=catalog.limits.at(id);diagnostic::printf("[BUILD PIECE] prefab_id=%u path=%s min_m=%.3f max_m=%.3f sockets=%zu terrain=%s\n",id,path.c_str(),range.minimum,range.maximum,catalog.sockets.at(id).size(),catalog.terrain.contains(id)?"YES":"NO");}
    bootstrap={};currentBinding(base,hwnd,bootstrap);
    if(!installWindow(hwnd)){diagnostic::puts("[SILENT BLOCKED] Could not install game-thread window dispatcher");return false;}
    diagnostic::printf("[SILENT BIND] pid=%lu thread=%lu automatic current-session binding; no saved process pointers or manual placement required\n",GetCurrentProcessId(),bootstrap.thread);
    diagnostic::printf("[SILENT GEOMETRY] profile=C2-U1 prefab_id=72949757 verified=%s socket_offset=(0,0,0) socket_yaw=0; no live reference foundation required\n",calibration.ready?"YES":"NO");
    diagnostic::puts("[SILENT READY] Hold E for all catalogued building-plan pieces; foundations first, then reachable supports/floors/roofs. Skin 0; no view steering.");
    return true;
}
static void cancel(){if(queued.exchange(false))result.store(-2);}
static void stop(){
    enabled.store(false);cancel();windowGate.disable();
    if(window&&windowGate.code&&GetWindowLongPtrW(window,GWLP_WNDPROC)==reinterpret_cast<LONG_PTR>(windowGate.code))
        SetWindowLongPtrW(window,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(windowGate.data->original));
    windowGate.drain();
    additionalInput.store(nullptr);
}
struct Session {~Session(){stop();}};
static const char* blockReason(int code) {
    switch(code){
    case -2:return "Request canceled, expired, unfocused or E released";
    case -3:return "Selected construction or hold-duration check failed";
    case -4:return "Planner owner changed";
    case -5:return "Native builder did not forward a matching DoPlace payload";
    case -6:return "Native exception; submission disabled";
    case -7:return "Equip a building plan that supports the requested construction";
    case -8:return "Multiple owned Planners are marked deployed; refusing ambiguous equipment state";
    case -10:return "Current Planner type or entity collection unreadable/mismatched";
    case -11:return "No unchanged in-reach socket produced the required native pose";
    case -12:return "ConstructionSocket virtual method binding mismatched";
    case -13:return "Attachment moved outside request reach; waiting to enter reach";
    case -14:return "Native placement did not produce a request yet; waiting for eligibility";
    default:return "Unknown dispatch result";
    }
}
static void update(bool held,bool allowed,int selected,const std::vector<blueprint::Piece>& plans,
                   const std::vector<preview::Match>& matches,const std::vector<blueprint::Piece>& world,blueprint::Vec3 eye,U local,const std::vector<U>& objects={}) {
    const int done=result.exchange(0);
    if(done==1){equipmentWait=false;diagnostic::printf("[SILENT SUBMITTED] index=%d; native DoPlace forwarded; awaiting replicated piece\n",waiting);sentTick=GetTickCount64();}
    else if(done==-13||done==-2||done==-14||done==-7){
        if(done==-7)equipmentWait=true;
        const int cooldown=retries.defer(waiting,GetTickCount64());
        diagnostic::printf("[SILENT WAIT] code=%d reason=%s retry_ms=%d; hold E to resume when eligible\n",done,blockReason(done),cooldown);
        waiting=-1;sentTick=0;pressUsed=false;confirmedTick=GetTickCount64();
    }
    else if(done<0){diagnostic::printf("[SILENT BLOCKED] code=%d reason=%s native_exception=0x%08lX; release E before next attempt\n",done,blockReason(done),fault.load());waiting=-1;sentTick=0;failedUntilRelease=true;if(done==-6)enabled.store(false);}
    if(waiting>=0&&!sentTick&&GetTickCount64()-queueTick>1000){cancel();waiting=-1;failedUntilRelease=true;diagnostic::puts("[SILENT BLOCKED] Dispatch timeout; release E before next attempt");}
    if(waiting>=0&&sentTick) {
        const auto match=preview::match({waitingPiece},world);
        if(match[0].state==preview::State::NeedsUpgrade||match[0].state==preview::State::Complete){diagnostic::printf("[SILENT CONFIRMED] index=%d prefab=%u replicated pose matches\n",waiting,waitingPiece.numericPrefab);completion={completion.serial+1,waiting,GetTickCount64()};waiting=-1;sentTick=0;pressUsed=false;confirmedTick=GetTickCount64();}
        else if(retry_settings::expired(sentTick,GetTickCount64())){const int cooldown=retries.recheck(waiting,GetTickCount64());diagnostic::printf("[SILENT UNCONFIRMED] index=%d confirmation_ms=%d retry_ms=%d after fresh client scan and reach/obstruction checks; keep holding E; other reachable pieces may proceed\n",waiting,retry_settings::confirmationMs.load(),cooldown);waiting=-1;sentTick=0;pressUsed=false;}
    }
    if(!held){pressUsed=false;failedUntilRelease=false;cancel();retries.clear();return;}
    if(!enabled.load()||!allowed){cancel();return;}
    if(failedUntilRelease||pressUsed||waiting>=0||selected<0||retries.blocked(selected,GetTickCount64())||static_cast<std::size_t>(selected)>=plans.size()||plans.size()!=matches.size()||matches[selected].state!=preview::State::Missing)return;
    // Selection can become stale while the worker or dispatch thread advances.
    // An unsent reach/support wait must not consume E or latch a failure.
    if(socket_catalog::reachableDistance(plans[selected],eye,world,objects,catalog)<0)return;
    pressUsed=true;
    if(!calibration.ready||!bootstrap.thread){
        diagnostic::puts(!calibration.ready?"[SILENT BLOCKED] Foundation geometry guard failed":"[SILENT WAIT] Current-session Planner type/window binding pending; will retry automatically");pressUsed=false;
        return;
    }
    try {
        Request r;r.binding=bootstrap;r.desired=plans[selected];r.local=local;r.tick=GetTickCount64();r.index=selected;
        if(!catalog.ready)throw std::runtime_error("Client construction catalog unavailable: "+catalog.error);
        if(!catalog.definitions.contains(r.desired.numericPrefab))throw std::runtime_error(catalog.rejected.contains(r.desired.numericPrefab)?catalog.rejected.at(r.desired.numericPrefab):"Requested piece is absent from client construction catalog");r.definition=catalog.definitions.at(r.desired.numericPrefab);
        if(catalog.paths.contains(r.desired.numericPrefab)&&catalog.paths.at(r.desired.numericPrefab)!=r.desired.prefab)throw std::runtime_error("Blueprint prefab ID/path conflicts with client catalog");
        r.attachments=socket_catalog::attachments(r.desired,world,objects,catalog);
        if(preview::role(r.desired.prefab)==building_piece::TriangleFoundation&&!r.attachments.empty()){
            // Keep only currently visible joins. The native helper still
            // verifies the complete desired root pose before any submission.
            std::vector<socket_catalog::Attachment> visible;
            for(auto a:r.attachments){const auto support=static_cast<std::size_t>(std::find(objects.begin(),objects.end(),a.entity)-objects.begin());blueprint::Vec3 aim;
                if(socket_catalog::inReach(eye,a.point)&&placement_preflight::attachmentRay(r.desired,eye,a.point,world,support,aim)){a.rayPoint=aim;a.surfaceRay=preview::distance(aim,a.point)>.0001;visible.push_back(std::move(a));}}
            if(visible.empty()){pressUsed=false;return;}r.attachments=std::move(visible);
        }
        if(socket_catalog::terrainFoundation(r.desired))diagnostic::printf("[SILENT FOUNDATION ROUTE] prefab=%u route=%s joins=%zu\n",r.desired.numericPrefab,r.attachments.empty()?"terrain":"socket",r.attachments.size());
        if(socket_catalog::terrainFoundation(r.desired)&&r.attachments.empty()){
            Calibration geometry=calibration;
            if(catalog.terrain.contains(r.desired.numericPrefab)){const auto& t=catalog.terrain.at(r.desired.numericPrefab);geometry={t.position,-yaw(t.rotation),true};}
            else if(r.desired.numericPrefab!=72949757)throw std::runtime_error("Triangle terrain socket unavailable");
            r.target=makeTarget(r.desired,eye,geometry);
        }
        else {r.target.rayOrigin=vec(eye);if(r.attachments.empty())throw std::runtime_error("No observed compatible attachment");}
        {std::lock_guard<std::mutex> lock(mutex);pending=r;}
        waiting=selected;waitingPiece=r.desired;sentTick=0;queueTick=r.tick;queued.store(true);
        diagnostic::printf("[SILENT QUEUED] index=%d prefab=%u desired=(%.6f,%.6f,%.6f) attachments=%zu view_unchanged=YES\n",selected,r.desired.numericPrefab,r.desired.position.x,r.desired.position.y,r.desired.position.z,r.attachments.size());
        if(!PostMessageW(window,messageId,0,0)){cancel();waiting=-1;diagnostic::puts("[SILENT BLOCKED] Window dispatch failed");}
    }catch(const std::exception& e){diagnostic::printf("[SILENT BLOCKED] %s\n",e.what());}
}
}
