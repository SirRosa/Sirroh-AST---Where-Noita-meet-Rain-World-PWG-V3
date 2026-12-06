// RIG-owned read-only policy boundary for the existing D32 world.
// No new world, filters, contacts, bodies, IDs, solver step or owner permit.
#pragma once
#include "RigPlan32.h"
#include <optional>
#include <string_view>

namespace d32::p3 {
enum class RigPairRule : uint8_t {
    RequireSuppression, // explicit original policy exclusion; preserve it
    PendingActivePolicy // never permission to create/enable contact
};
enum RigRuleReason : uint32_t {
    AssetDisabled=1u<<0, JointDisabled=1u<<1, ShapeFilterNone=1u<<2,
    CaptureShapeNotEligible=1u<<3, CaptureProbe=1u<<4,
    D32MaskExcludesEveryShape=1u<<5
};
struct RigPairDecision{
    RigPairRule rule=RigPairRule::PendingActivePolicy;
    uint32_t reasons=0;
};
inline RigPairDecision originalRigRule(bool assetAllows,bool jointAllows,bool filterBlocks,
                                       bool capturedEligible,bool capturedProbe){
    uint32_t why=0;
    if(!assetAllows)why|=AssetDisabled;
    if(!jointAllows)why|=JointDisabled;
    if(!filterBlocks)why|=ShapeFilterNone;
    if(!capturedEligible)why|=CaptureShapeNotEligible;
    if(capturedProbe)why|=CaptureProbe;
    // GT kinematic/current sim/probe flags are evidence, not the future
    // dynamic-state decision. Preserve only explicit declared exclusions.
    constexpr uint32_t declared=AssetDisabled|JointDisabled|ShapeFilterNone;
    return {(why&declared)?RigPairRule::RequireSuppression:RigPairRule::PendingActivePolicy,why};
}
inline bool nativeMasksPermit(b2Filter a,b2Filter b){
    // Exact Box2D 3.2 group precedence, then mutual mask/category test.
    if(a.groupIndex!=0&&a.groupIndex==b.groupIndex)return a.groupIndex>0;
    return (a.categoryBits&b.maskBits)!=0&&(b.categoryBits&a.maskBits)!=0;
}
inline RigPairDecision againstUnmappedRig(b2Filter existing){
    // This is the one filter exclusion independent of all future rig
    // category/mask choices. A nonzero group may override a zero mask.
    if(existing.maskBits==0&&existing.groupIndex==0)
        return {RigPairRule::RequireSuppression,D32MaskExcludesEveryShape};
    return {};
}
struct RigD32BodyPolicy{
    Key key{};b2Filter filter{};b2SurfaceMaterial material{};
    b2BodyType type=b2_staticBody;b2ShapeType shapeType=b2_circleShape;
    bool enabled=false,sensor=false;
    // Present capsule policy only, not a future limb's policy.
    bool capsuleMasksPermit=false,capsuleJointSuppresses=false;
    RigPairDecision everyProspectiveRigShape{};
};
struct RigD32JointPolicy{
    Key key{},a{},b{};
    b2JointType type{};
    bool collideConnected=false;
};
struct RigD32PolicySnapshot{
    Stamp stamp{};Key capsule{};
    uint64_t highWater=0,worldStateHash=0;
    std::vector<RigD32BodyPolicy> bodies;
    std::vector<RigD32JointPolicy> joints;
    // No readable callback/authoritative active-rig category mapping in
    // current D32. These observations cannot certify positive pair policy.
};
// Temporary, disabled native readback only. These fixed rosters are not
// State, StructuralOccupation, wire records or authority admission.
struct DisabledRigBodyProbe{
    int32_t body=-1,shape=-1;
    uint32_t sourceHandle=0;
    b2Vec2 center{};
    std::array<b2Vec2,8> core{};
    int count=0;
    float radius=0,mass=0,inertia=0,friction=0,restitution=0;
    b2Filter filter{};
};
struct DisabledRigJointProbe{
    int32_t index=-1,a=-1,b=-1;
    bool source=false,mapped=false,limit=false;
    b2Transform localA{},localB{};
    float lower=0,upper=0;
};
struct DisabledRigShapeReceipt{
    bool read=false;
    b2ShapeType type=b2_circleShape;
    b2SurfaceMaterial material{};
    b2Filter filter{};
    b2MassData mass{};
};
struct DisabledRigJointReceipt{
    bool read=false,limit=false;
    b2Transform localA{},localB{};
    float lower=0,upper=0;
};
struct DisabledRigReceipt{
    bool started=false,restored=false,fatal=false;
    int shapes=0,jointSources=0,mapped=0,joints=0,firstIndex=-1;
    const char* gap="D32_DISABLED_NOT_STARTED";
    uint64_t beforeHash=0,afterHash=0;
    std::array<DisabledRigShapeReceipt,23> shapeRows{};
    std::array<DisabledRigJointReceipt,22> jointRows{};
};
class RigPolicyBoundary final{
    static bool vecEqual(b2Vec2 a,b2Vec2 b){return a.x==b.x&&a.y==b.y;}
    static bool vecFinite(b2Vec2 a){return std::isfinite(a.x)&&std::isfinite(a.y);}
    static bool transformEqual(b2Transform a,b2Transform b){
        return vecEqual(a.p,b.p)&&a.q.c==b.q.c&&a.q.s==b.q.s;
    }
    static bool filterEqual(b2Filter a,b2Filter b){
        return a.categoryBits==b.categoryBits&&a.maskBits==b.maskBits&&a.groupIndex==b.groupIndex;
    }
    static bool pointsEqual(const b2Vec2* a,const b2Vec2* b,int n){
        // Native hull may reorder vertices, but must not remove or invent
        // a projected float vertex. Both sets have the same size.
        for(int i=0;i<n;++i){int found=0;for(int j=0;j<n;++j)found+=vecEqual(a[i],b[j]);if(found!=1)return false;}
        return true;
    }
    static bool validMaterial(const b2SurfaceMaterial& m){
        return std::isfinite(m.friction)&&m.friction>=0&&
            std::isfinite(m.restitution)&&m.restitution>=0&&
            std::isfinite(m.rollingResistance)&&m.rollingResistance>=0&&
            std::isfinite(m.tangentSpeed);
    }
public:
    // Invoke only synchronously at the existing SP authority completed
    // boundary, immediately after read(). Neither this API nor the receipt
    // can admit contacts, retire the capsule, step or publish topology.
    // The owner must stop the domain on a fatal rollback result.
    static DisabledRigReceipt probeDisabled(World& world,const State& member,
        const RigD32PolicySnapshot& captured,const std::array<DisabledRigBodyProbe,23>& bodies,
        const std::array<DisabledRigJointProbe,22>& joints){
        DisabledRigReceipt result;
        std::vector<uint8_t> image;
        std::array<b2Polygon,23> polygons{};
        std::array<b2BodyId,23> ids{};
        uint64_t used=0;
        size_t historyCount=0,historyBytes=0;
        uint64_t confirmed=0;
        b2BodyId originalCapsule=b2_nullBodyId;
        Pose capBefore{};
        auto fail=[&](const char* gap,int index=-1){result.gap=gap;result.firstIndex=index;return result;};
        try{
            const auto actual=read(world,member);
            if(!actual||actual->stamp!=captured.stamp||actual->capsule!=captured.capsule||
               actual->highWater!=captured.highWater||actual->worldStateHash!=captured.worldStateHash||
               world.history.empty()||world.history.back().frame!=world.frame||
               world.history.back().revision!=world.revision)
                return fail("D32_DISABLED_STALE_BOUNDARY");
            for(const auto& b:actual->bodies)used|=b.filter.categoryBits;
            for(size_t i=0;i<bodies.size();++i){
                const auto& b=bodies[i];const auto f=b.filter;
                if(b.body!=int32_t(i)||b.shape<0||!b.sourceHandle||!vecFinite(b.center)||
                   b.count<1||b.count>8||!std::isfinite(b.radius)||b.radius<0||
                   (b.count<3&&b.radius<=0)||!std::isfinite(b.mass)||b.mass<=0||
                   !std::isfinite(b.inertia)||b.inertia<=0||
                   !std::isfinite(b.friction)||b.friction<0||!std::isfinite(b.restitution)||
                   b.restitution<0||b.restitution>1||!f.categoryBits||
                   (f.categoryBits&(f.categoryBits-1))||(used&f.categoryBits)||f.maskBits||f.groupIndex)
                    return fail("D32_DISABLED_BODY_PREFLIGHT",int(i));
                used|=f.categoryBits;
                for(int j=0;j<b.count;++j){
                    if(!vecFinite(b.core[j]))return fail("D32_DISABLED_CORE_NONFINITE",int(i));
                    for(int k=0;k<j;++k)if(vecEqual(b.core[k],b.core[j]))return fail("D32_DISABLED_CORE_DUPLICATE",int(i));
                }
                if(b.count>=3){
                    const auto hull=b2ComputeHull(b.core.data(),b.count);
                    if(hull.count!=b.count||!pointsEqual(b.core.data(),hull.points,b.count))
                        return fail("D32_DISABLED_NATIVE_HULL_LOSS",int(i));
                    polygons[i]=b2MakePolygon(&hull,b.radius);
                    if(polygons[i].count!=b.count||polygons[i].radius!=b.radius||
                       !pointsEqual(b.core.data(),polygons[i].vertices,b.count))
                        return fail("D32_DISABLED_NATIVE_POLYGON_LOSS",int(i));
                }
            }
            for(size_t i=0;i<joints.size();++i){
                const auto& j=joints[i];
                if(j.index!=int32_t(i)||!j.source||j.a<0||j.b<0||j.a>=23||j.b>=23||j.a==j.b)
                    return fail("D32_DISABLED_JOINT_SOURCE_IDENTITY",int(i));
                for(size_t k=0;k<i;++k)
                    if((j.a==joints[k].a&&j.b==joints[k].b)||(j.a==joints[k].b&&j.b==joints[k].a))
                        return fail("D32_DISABLED_JOINT_DUPLICATE_PAIR",int(i));
                ++result.jointSources;
                if(!j.mapped)continue; // No substitute hinge for coupled/oblique Chaos joints.
                ++result.mapped;
                if(!vecFinite(j.localA.p)||!vecFinite(j.localB.p)||
                   !std::isfinite(j.localA.q.c)||!std::isfinite(j.localA.q.s)||
                   !std::isfinite(j.localB.q.c)||!std::isfinite(j.localB.q.s)||
                   !std::isfinite(j.lower)||!std::isfinite(j.upper)||j.lower>j.upper||
                   j.lower<-.99f*3.14159265358979323846f||j.upper>.99f*3.14159265358979323846f)
                    return fail("D32_DISABLED_JOINT_GEOMETRY",int(i));
            }
            // Never mutate the app Record/Intent/history or session membership.
            // Bound temporary memory; this is not a second world.
            const int n=b2World_GetSnapshot(world.w,nullptr,0);
            if(n<=0||size_t(n)>world.limit/2)return fail("D32_DISABLED_SNAPSHOT_BUDGET");
            image.resize(size_t(n));
            if(b2World_GetSnapshot(world.w,image.data(),n)!=n)return fail("D32_DISABLED_SNAPSHOT_READ");
            historyCount=world.history.size();historyBytes=world.bytes;confirmed=world.confirmed;
            originalCapsule=world.nativeBody(member.capsule);capBefore=world.pose(member.capsule);
            result.beforeHash=actual->worldStateHash;
        }catch(...){return fail("D32_DISABLED_PREFLIGHT_EXCEPTION");}
        // No fallible step can escape this block without restore. Disabled
        // bodies plus zero masks/groups mean no contact is ever enabled.
        // Velocities/drive semantics are deliberately NOT transferred.
        result.started=true;result.gap="D32_DISABLED_NATIVE_READBACK";
        const auto initial=b2World_GetCounters(world.w);
        try{
            for(size_t i=0;i<bodies.size();++i){
                result.firstIndex=int(i);
                const auto& b=bodies[i];
                auto bd=b2DefaultBodyDef();bd.type=b2_dynamicBody;
                bd.position=b.center;bd.isEnabled=false;bd.enableSleep=false;bd.isAwake=false;
                bd.enableContactRecycling=false;
                const auto id=b2CreateBody(world.w,&bd);ids[i]=id;
                if(!b2Body_IsValid(id)||b2Body_IsEnabled(id))throw std::runtime_error("D32_DISABLED_BODY_CREATE");
                auto sd=b2DefaultShapeDef();sd.filter=b.filter;sd.material.friction=b.friction;
                sd.material.restitution=b.restitution;sd.density=0;sd.updateBodyMass=false;
                sd.enableContactEvents=false;sd.enableSensorEvents=false;sd.enableHitEvents=false;
                sd.enablePreSolveEvents=false;sd.enableCustomFiltering=false;
                b2ShapeId shape=b2_nullShapeId;
                const auto type=b.count==1?b2_circleShape:(b.count==2?b2_capsuleShape:b2_polygonShape);
                if(type==b2_circleShape){const b2Circle g{b.core[0],b.radius};shape=b2CreateCircleShape(id,&sd,&g);}
                else if(type==b2_capsuleShape){const b2Capsule g{b.core[0],b.core[1],b.radius};shape=b2CreateCapsuleShape(id,&sd,&g);}
                else shape=b2CreatePolygonShape(id,&sd,&polygons[i]);
                if(!b2Shape_IsValid(shape)||b2Shape_GetType(shape)!=type||
                   !B2_ID_EQUALS(b2Shape_GetBody(shape),id)||b2Body_GetShapeCount(id)!=1||
                   b2Shape_IsSensor(shape)||b2Body_GetContactCapacity(id)!=0)
                    throw std::runtime_error("D32_DISABLED_SHAPE_CREATE_OR_TYPE");
                bool geom=false;
                if(type==b2_circleShape){const auto g=b2Shape_GetCircle(shape);geom=g.radius==b.radius&&vecEqual(g.center,b.core[0]);}
                else if(type==b2_capsuleShape){const auto g=b2Shape_GetCapsule(shape);const b2Vec2 pts[]{g.center1,g.center2};geom=g.radius==b.radius&&pointsEqual(b.core.data(),pts,2);}
                else {const auto g=b2Shape_GetPolygon(shape);geom=g.count==b.count&&g.radius==b.radius&&pointsEqual(b.core.data(),g.vertices,b.count);}
                b2MassData mass{};mass.mass=b.mass;mass.center={0,0};mass.rotationalInertia=b.inertia;
                b2Body_SetMassData(id,mass);
                auto& row=result.shapeRows[i];row.type=b2Shape_GetType(shape);
                row.material=b2Shape_GetSurfaceMaterial(shape);row.filter=b2Shape_GetFilter(shape);row.mass=b2Body_GetMassData(id);
                const auto position=b2Body_GetPosition(id);
                if(!geom||!vecEqual(position,b.center)||b2Body_IsEnabled(id)||
                   !filterEqual(row.filter,b.filter)||row.material.friction!=b.friction||
                   row.material.restitution!=b.restitution||row.mass.mass!=b.mass||
                   row.mass.rotationalInertia!=b.inertia||!vecEqual(row.mass.center,{0,0}))
                    throw std::runtime_error("D32_DISABLED_SHAPE_NATIVE_READBACK_MISMATCH");
                row.read=true;++result.shapes;
            }
            for(size_t i=0;i<joints.size();++i){
                const auto& j=joints[i];if(!j.mapped)continue;
                result.firstIndex=int(i);
                auto jd=b2DefaultRevoluteJointDef();jd.base.bodyIdA=ids[j.a];jd.base.bodyIdB=ids[j.b];
                jd.base.localFrameA=j.localA;jd.base.localFrameB=j.localB;
                jd.base.collideConnected=false;jd.enableLimit=j.limit;
                jd.lowerAngle=j.lower;jd.upperAngle=j.upper;jd.enableMotor=false;jd.enableSpring=false;
                const auto id=b2CreateRevoluteJoint(world.w,&jd);
                if(!b2Joint_IsValid(id)||b2Joint_GetType(id)!=b2_revoluteJoint||
                   !B2_ID_EQUALS(b2Joint_GetBodyA(id),ids[j.a])||!B2_ID_EQUALS(b2Joint_GetBodyB(id),ids[j.b])||
                   b2Joint_GetCollideConnected(id)||b2RevoluteJoint_IsMotorEnabled(id)||b2RevoluteJoint_IsSpringEnabled(id)||
                   b2Body_IsEnabled(ids[j.a])||b2Body_IsEnabled(ids[j.b]))
                    throw std::runtime_error("D32_DISABLED_JOINT_CREATE");
                auto& row=result.jointRows[i];row.localA=b2Joint_GetLocalFrameA(id);row.localB=b2Joint_GetLocalFrameB(id);
                row.limit=b2RevoluteJoint_IsLimitEnabled(id);
                row.lower=b2RevoluteJoint_GetLowerLimit(id);row.upper=b2RevoluteJoint_GetUpperLimit(id);
                if(!transformEqual(row.localA,j.localA)||!transformEqual(row.localB,j.localB)||
                   row.limit!=j.limit||(j.limit&&(row.lower!=j.lower||row.upper!=j.upper)))
                    throw std::runtime_error("D32_DISABLED_JOINT_NATIVE_READBACK_MISMATCH");
                row.read=true;++result.joints;
            }
            const auto end=b2World_GetCounters(world.w);
            if(end.bodyCount!=initial.bodyCount+result.shapes||end.shapeCount!=initial.shapeCount+result.shapes||
               end.jointCount!=initial.jointCount+result.joints)
                throw std::runtime_error("D32_DISABLED_NATIVE_COUNTER_MISMATCH");
            result.firstIndex=-1;
            if(result.mapped!=22){
                for(size_t i=0;i<joints.size();++i)if(!joints[i].mapped){result.firstIndex=int(i);break;}
                result.gap="D32_DISABLED_UNMAPPED_JOINTS_NOT_CREATED";
            }else result.gap="D32_DISABLED_GEOMETRY_READ_ONLY_NOT_ADMISSION";
        }catch(const std::exception& e){
            // Preserve stable, literal diagnostic names without retaining an
            // exception-owned pointer beyond catch.
            const char* why=e.what();
            if(std::string_view(why)=="D32_DISABLED_BODY_CREATE")result.gap="D32_DISABLED_BODY_CREATE";
            else if(std::string_view(why)=="D32_DISABLED_SHAPE_CREATE_OR_TYPE")result.gap="D32_DISABLED_SHAPE_CREATE_OR_TYPE";
            else if(std::string_view(why)=="D32_DISABLED_SHAPE_NATIVE_READBACK_MISMATCH")result.gap="D32_DISABLED_SHAPE_NATIVE_READBACK_MISMATCH";
            else if(std::string_view(why)=="D32_DISABLED_JOINT_CREATE")result.gap="D32_DISABLED_JOINT_CREATE";
            else if(std::string_view(why)=="D32_DISABLED_JOINT_NATIVE_READBACK_MISMATCH")result.gap="D32_DISABLED_JOINT_NATIVE_READBACK_MISMATCH";
            else if(std::string_view(why)=="D32_DISABLED_NATIVE_COUNTER_MISMATCH")result.gap="D32_DISABLED_NATIVE_COUNTER_MISMATCH";
            else result.gap="D32_DISABLED_STAGE_EXCEPTION";
        }catch(...){result.gap="D32_DISABLED_STAGE_EXCEPTION";}
        // Restore even on the first failure. User data is cleared by native
        // restore; rebind all existing records before any gameplay proceeds.
        try{
            if(!b2World_RestoreFromSnapshot(world.w,image.data(),int(image.size())))
                throw std::runtime_error("restore");
            world.rebind();
            result.afterHash=world.stateHash();
            const auto capAfter=world.pose(member.capsule);
            const auto actual=read(world,member);
            const auto final=b2World_GetCounters(world.w);
            if(!actual||actual->worldStateHash!=result.beforeHash||
               actual->stamp!=captured.stamp||actual->capsule!=captured.capsule||
               actual->highWater!=captured.highWater||result.afterHash!=result.beforeHash||
               world.history.size()!=historyCount||world.bytes!=historyBytes||world.confirmed!=confirmed||
               !B2_ID_EQUALS(originalCapsule,world.nativeBody(member.capsule))||
               capBefore.p.x!=capAfter.p.x||capBefore.p.z!=capAfter.p.z||
               capBefore.v.x!=capAfter.v.x||capBefore.v.z!=capAfter.v.z||
               capBefore.angle!=capAfter.angle||capBefore.omega!=capAfter.omega||
               final.bodyCount!=initial.bodyCount||final.shapeCount!=initial.shapeCount||final.jointCount!=initial.jointCount)
                throw std::runtime_error("restore invariant");
            result.restored=true;
        }catch(...){
            world.poisoned=true;result.fatal=true;result.gap="D32_DISABLED_ROLLBACK_FATAL";
        }
        return result;
    }
    // Called synchronously by the existing owner after its completed
    // boundary identity checks. No wire/remote-supplied policy authority.
    static std::optional<RigD32PolicySnapshot> read(const World& world,const State& member,
        const std::vector<Key>* exactMixedRoster=nullptr){
        if(!world.healthy()||!validState(member)||member.owner!=Owner::Capsule||
           member.stamp.epoch!=world.epoch||member.stamp.tick!=world.frame||!world.frame||
           member.stamp.revision!=world.revision||member.high!=world.high)return {};
        if(!exactMixedRoster){
            if(world.intents.size()!=1||world.intents[0].pawn!=member.capsule)return {};
        }else{
            // Read-only policy capture; the caller must still hold the
            // exact native lease at the actual structural entry.
            const auto& R=*exactMixedRoster;
            if(R.size()!=2||R[0].id>=R[1].id||world.intents.size()!=2||
               std::count(R.begin(),R.end(),member.capsule)!=1)return {};
            for(size_t i=0;i<2;++i){
                if(R[i].epoch!=world.epoch||world.intents[i].pawn!=R[i]||
                   !world.detachedPawnForRetirement(R[i])||
                   !b2Body_IsEnabled(world.nativeBody(R[i])))return {};
            }
        }
        const auto* cap=world.find(member.capsule);
        if(!cap||!b2Body_IsValid(cap->body)||!b2Shape_IsValid(cap->shape)||
           !world.bindingValid(member.capsule)||b2Shape_GetType(cap->shape)!=b2_capsuleShape||
           b2Body_GetType(cap->body)!=b2_dynamicBody||!b2Body_IsEnabled(cap->body)||
           b2Shape_IsSensor(cap->shape)||b2Body_GetShapeCount(cap->body)!=1||
           !B2_ID_EQUALS(b2Shape_GetBody(cap->shape),cap->body)||
           !b2Body_GetMotionLocks(cap->body).angularZ)return {};
        const auto counters=b2World_GetCounters(world.w);
        if(counters.bodyCount<1||counters.shapeCount!=counters.bodyCount||
           counters.jointCount<0||size_t(counters.bodyCount)+size_t(counters.jointCount)!=world.records.size())return {};
        RigD32PolicySnapshot out;out.stamp=member.stamp;out.capsule=member.capsule;
        out.highWater=world.high;out.worldStateHash=world.stateHash();
        const auto capFilter=b2Shape_GetFilter(cap->shape);
        for(const auto& r:world.records){
            if(r.key.epoch!=world.epoch||!r.key.id||r.key.id>world.high)return {};
            if(B2_IS_NON_NULL(r.body)){
                if(!b2Body_IsValid(r.body)||!b2Shape_IsValid(r.shape)||B2_IS_NON_NULL(r.joint)||
                   b2Body_GetShapeCount(r.body)!=1||!B2_ID_EQUALS(b2Shape_GetBody(r.shape),r.body)||
                   !world.bindingValid(r.key))return {};
                RigD32BodyPolicy b;b.key=r.key;b.type=b2Body_GetType(r.body);
                b.shapeType=b2Shape_GetType(r.shape);b.enabled=b2Body_IsEnabled(r.body);
                b.sensor=b2Shape_IsSensor(r.shape);b.filter=b2Shape_GetFilter(r.shape);
                b.material=b2Shape_GetSurfaceMaterial(r.shape);
                if(!validMaterial(b.material))return {};
                b.capsuleMasksPermit=r.key!=member.capsule&&nativeMasksPermit(capFilter,b.filter);
                // Current capsule will not be part of the future environment.
                if(r.key!=member.capsule)b.everyProspectiveRigShape=againstUnmappedRig(b.filter);
                out.bodies.push_back(b);
            }else{
                if(B2_IS_NON_NULL(r.shape)||!b2Joint_IsValid(r.joint)||!world.bindingValid(r.key)||
                   r.a==r.b)return {};
                const auto* a=world.find(r.a);const auto* b=world.find(r.b);
                if(!a||!b||!b2Body_IsValid(a->body)||!b2Body_IsValid(b->body)||
                   !B2_ID_EQUALS(b2Joint_GetBodyA(r.joint),a->body)||
                   !B2_ID_EQUALS(b2Joint_GetBodyB(r.joint),b->body))return {};
                RigD32JointPolicy j;j.key=r.key;j.a=r.a;j.b=r.b;
                j.type=b2Joint_GetType(r.joint);j.collideConnected=b2Joint_GetCollideConnected(r.joint);
                out.joints.push_back(j);
            }
        }
        if(out.bodies.size()!=size_t(counters.bodyCount)||out.joints.size()!=size_t(counters.jointCount))return {};
        auto ordered=[](const auto& a,const auto& b){return a.key.id<b.key.id;};
        std::sort(out.bodies.begin(),out.bodies.end(),ordered);
        std::sort(out.joints.begin(),out.joints.end(),ordered);
        // Keep capsule's actual connected-joint exclusions distinct from
        // any prospective new rig topology. No invented constraint mapping.
        for(const auto& j:out.joints){
            if(j.collideConnected)continue;
            Key other{};
            if(j.a==member.capsule)other=j.b;
            else if(j.b==member.capsule)other=j.a;
            else continue;
            auto it=std::find_if(out.bodies.begin(),out.bodies.end(),[&](const auto& b){return b.key==other;});
            if(it==out.bodies.end())return {};
            it->capsuleJointSuppresses=true;
        }
        if(world.frame!=member.stamp.tick||world.revision!=member.stamp.revision||
           world.high!=out.highWater||world.stateHash()!=out.worldStateHash)return {};
        return out;
    }
};
} // namespace d32::p3
