// RIG-owned read-only policy boundary for the existing D32 world.
// No new world, filters, contacts, bodies, IDs, solver step or owner permit.
#pragma once
#include "RigPlan32.h"
#include <optional>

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
class RigPolicyBoundary final{
    static bool validMaterial(const b2SurfaceMaterial& m){
        return std::isfinite(m.friction)&&m.friction>=0&&
            std::isfinite(m.restitution)&&m.restitution>=0&&
            std::isfinite(m.rollingResistance)&&m.rollingResistance>=0&&
            std::isfinite(m.tangentSpeed);
    }
public:
    // Called synchronously by the existing owner after its completed
    // boundary identity checks. No wire/remote-supplied policy authority.
    static std::optional<RigD32PolicySnapshot> read(const World& world,const State& member){
        if(!world.healthy()||!validState(member)||member.owner!=Owner::Capsule||
           member.stamp.epoch!=world.epoch||member.stamp.tick!=world.frame||!world.frame||
           member.stamp.revision!=world.revision||member.high!=world.high||
           world.intents.size()!=1||world.intents[0].pawn!=member.capsule)
            return {};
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
