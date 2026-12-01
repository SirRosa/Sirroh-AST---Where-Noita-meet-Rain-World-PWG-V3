// Portable admission oracle, no UE classes, replication or production wire.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>
namespace role_review {
enum class Role : uint8_t { Authority, Proxy };
enum class Kind : uint8_t { Actor, Inert, Root, Trigger, Grip };
enum class Collision : uint8_t { None, Query, Physics };
enum class QueryUse : uint8_t { Inspect, LocalPredict, AuthorityCandidate };
enum class ClientActionPolicy : uint8_t { Unreviewed, AuthorityOnlyChildren, MirroredChildren };
// UE 5.8.1 CL56057345 has 64 collision channels. Never narrow masks
// or treat missing upper channels as Ignore. This remains a portable oracle.
using ChannelMask = uint64_t;
enum class FilterLayout : uint8_t { Unverified, UE58_Channel64 };
enum class FilterApplicability : uint8_t { Unverified, NonPrimitive, Primitive64 };
constexpr uint32_t ChannelCount=64;
constexpr ChannelMask AllChannels=~ChannelMask{0};
constexpr ChannelMask Pawn=ChannelMask{1}<<2, PhysicsBody=ChannelMask{1}<<5, Parkour=ChannelMask{1}<<17;
constexpr std::array<const char*,4> Directions{"back","front","right","left"};
struct Stamp {
    uint64_t epoch=0,revision=0,frame=0,owner=0;
    bool operator==(const Stamp&)const=default;
};
struct SpecPart {
    // Stable logical SCS slot, not process-local actor name or NetGUID.
    std::string slot,parent,exactClass,templateFingerprint;
    Kind kind=Kind::Inert;
    uint32_t objectChannel=0;
    ChannelMask blocks=0, overlaps=0;
    bool generateOverlap=false;
    // localAuthority is an observed UE actor role, not the domain authority.
    bool localAuthority=false;
    // Independently reviewed exact native class; do not infer applicability from slot name.
    FilterApplicability filters=FilterApplicability::Unverified;
    bool operator==(const SpecPart&)const=default;
};
struct ObservedPart {
    SpecPart identityAndFilter;
    Collision collision=Collision::None;
    bool nativeSim=false, nativeConstraint=false, movementWriter=false,
         nativeIntent=false, legacyCallback=false, registeredBeforeGuard=false;
    // Full observed configured response coverage, not inferred from a setter.
    // Actual effective per-shape/owner closure remains a separate Permit gate.
    ChannelMask observedChannels=0;
};
struct RoleSpec {
    Role role=Role::Authority;
    uint64_t version=0,owner=0;
    std::string approvedClass, immutablePolicyDigest;
    ClientActionPolicy clientActionPolicy=ClientActionPolicy::Unreviewed;
    std::vector<SpecPart> parts;
    FilterLayout filterLayout=FilterLayout::Unverified;
};
struct RoleObservation {
    Role role=Role::Authority;
    uint64_t version=0,owner=0;
    std::string actualClass, immutablePolicyDigest;
    std::vector<ObservedPart> parts;
    FilterLayout filterLayout=FilterLayout::Unverified;
};
// The external roles can intentionally differ, but each must exactly match its
// independently reviewed manifest. Local-authority parkour children never grant
// a remote peer authority over the gameplay body. A client omission is not
// inferred to be safe merely because native B001 observed it.
inline bool validSpec(const RoleSpec& s){
    if(s.filterLayout!=FilterLayout::UE58_Channel64||!s.version||!s.owner||s.approvedClass.empty()||s.immutablePolicyDigest.empty()||
       s.parts.empty()||s.parts.size()>128||
       (s.role!=Role::Authority&&s.role!=Role::Proxy)||
       (s.clientActionPolicy!=ClientActionPolicy::AuthorityOnlyChildren&&s.clientActionPolicy!=ClientActionPolicy::MirroredChildren))return false;
    std::set<std::string> seen,triggers,grips;size_t roots=0;std::set<std::string> top;
    for(const auto& p:s.parts){
        if(p.slot.empty()||p.exactClass.empty()||p.templateFingerprint.empty()||
           p.objectChannel>=ChannelCount||!seen.insert(p.slot).second||
           (p.blocks&p.overlaps))return false;
        if(p.filters!=FilterApplicability::NonPrimitive&&p.filters!=FilterApplicability::Primitive64)return false;
        if(p.filters==FilterApplicability::NonPrimitive&&(p.objectChannel||p.blocks||p.overlaps||p.generateOverlap))return false;
        if(p.kind==Kind::Actor&&p.filters!=FilterApplicability::NonPrimitive)return false;
        if((p.kind==Kind::Root||p.kind==Kind::Trigger||p.kind==Kind::Grip)&&p.filters!=FilterApplicability::Primitive64)return false;
        if(p.parent.empty()){
            if(p.kind!=Kind::Actor||(p.slot!="payload"&&p.slot!="pendulum")||
               !top.insert(p.slot).second||
               (p.slot=="payload"&&p.exactClass!=s.approvedClass))return false;
        }else if(p.parent==p.slot||!seen.contains(p.parent))return false;
        if(p.kind==Kind::Actor||p.kind==Kind::Inert){
            if(p.blocks||p.overlaps||p.generateOverlap)return false;
        }else if(p.kind==Kind::Root){
            ++roots;if(p.slot!="payload/root"||p.parent!="payload"||
                        (p.blocks&(Pawn|PhysicsBody))||p.overlaps||p.generateOverlap)return false;
        }else if(p.kind==Kind::Trigger){
            if(p.blocks||p.overlaps!=Pawn||!p.generateOverlap||p.parent!="payload"||
               !triggers.insert(p.slot).second)return false;
        }else if(p.kind==Kind::Grip){
            if(p.objectChannel!=17||p.blocks!=Parkour||p.overlaps||p.generateOverlap||
               !grips.insert(p.slot).second)return false;
        }else return false;
    }
    if(top!=std::set<std::string>{"payload","pendulum"}||roots!=1||triggers.size()!=4||grips.size()!=4)return false;
    auto mandatory=[&](const std::string& slot,const std::string& parent,Kind k){
        auto it=std::find_if(s.parts.begin(),s.parts.end(),[&](const SpecPart& p){return p.slot==slot;});
        return it!=s.parts.end()&&it->parent==parent&&it->kind==k;
    };
    for(auto n:{"anchor","rod","joint/anchor","joint/payload","link/0","link/1","link/2","link/3","link/4","link/5"})
        if(!mandatory(std::string("pendulum/")+n,"pendulum",Kind::Inert))return false;
    if(!mandatory("payload/traversal","payload",Kind::Inert))return false;
    for(auto d:Directions){
        if(!triggers.contains(std::string("payload/trigger/")+d)||
           !grips.contains(std::string("payload/parkour/")+d+"/grip"))return false;
        const std::string direction=d, park="payload/parkour/"+direction, child="payload/interaction/"+direction;
        if(!mandatory("payload/parkour-slot/"+direction,"payload",Kind::Inert)||
           !mandatory("payload/interaction-slot/"+direction,"payload",Kind::Inert)||
           !mandatory("payload/warp/"+direction,"payload",Kind::Inert)||
           !mandatory(park,"payload",Kind::Actor))return false;
        for(auto name:{"scene","spline","generated/0","generated/1"})
            if(!mandatory(park+"/"+name,park,Kind::Inert))return false;
        if(!mandatory(park+"/grip",park,Kind::Grip))return false;
        bool want=s.role==Role::Authority||s.clientActionPolicy==ClientActionPolicy::MirroredChildren;
        if(want){
            if(!mandatory(child,"payload",Kind::Actor))return false;
            for(auto name:{"scene","sphere","skeletal","staticmesh","widget"})
                if(!mandatory(child+"/"+name,child,Kind::Inert))return false;
        }else for(const auto& part:s.parts)
            if(part.slot==child||part.slot.starts_with(child+"/"))return false;
    }
    return true;
}
inline bool stageMatches(const RoleSpec& s,const RoleObservation& o){
    if(!validSpec(s)||s.filterLayout!=o.filterLayout||s.role!=o.role||s.version!=o.version||s.owner!=o.owner||
       s.approvedClass!=o.actualClass||s.immutablePolicyDigest!=o.immutablePolicyDigest||
       s.parts.size()!=o.parts.size())return false;
    // Canonical parent-first manifest; order is checked, never accepted on counts alone.
    for(size_t i=0;i<s.parts.size();++i){
        auto& p=o.parts[i];
        const auto required=s.parts[i].filters==FilterApplicability::Primitive64?AllChannels:ChannelMask{0};
        if(p.observedChannels!=required||!(p.identityAndFilter==s.parts[i])||p.collision!=Collision::None||
           p.nativeSim||p.nativeConstraint||p.movementWriter||p.nativeIntent||
           p.legacyCallback||p.registeredBeforeGuard)return false;
    }
    return true;
}
struct TrustedPhysical {
    uint64_t version=0,owner=0;
    std::string authorityReferenceDigest, exactShapeDigest, dampingLawDigest;
    bool fromAuthority=false, approvedMassFrame=false, approvedDrag=false;
    double rodMass=0,bobMass=0,rodI=0,bobI=0,rodCx=0,rodCz=0,bobCx=0,bobCz=0;
    bool operator==(const TrustedPhysical&)const=default;
};
inline bool validPhysical(const TrustedPhysical& p){
    if(!p.version||!p.owner||!p.fromAuthority||!p.approvedMassFrame||!p.approvedDrag||
       p.authorityReferenceDigest.empty()||p.exactShapeDigest.empty()||p.dampingLawDigest.empty())return false;
    for(double x:{p.rodMass,p.bobMass,p.rodI,p.bobI,p.rodCx,p.rodCz,p.bobCx,p.bobCz})
        if(!std::isfinite(x))return false;
    return p.rodMass>0&&p.bobMass>0&&p.rodI>0&&p.bobI>0;
}
struct Permit {
    bool userApproved=false, reviewedExactPatch=false, templateAndLiveClosure=false,
         canonicalQueriesOnly=false, historyOwnerInstalled=false;
    bool ready()const{return userApproved&&reviewedExactPatch&&templateAndLiveClosure&&canonicalQueriesOnly&&historyOwnerInstalled;}
};
struct Pair {
    Stamp stamp{};
    uint64_t sequence=0;
    std::array<double,6> rod{},bob{}; // candidate origin pose/COM velocity
    bool operator==(const Pair&)const=default;
};
enum class Publish { Denied, Accepted, Duplicate };
class Gate {
    const RoleSpec authority,proxy;
    const TrustedPhysical trusted;
    const Permit permit;
    const Stamp generation;
    bool admitted=false,retired=false;
    Pair pair{};
    bool hasPair=false;
public:
    Gate(RoleSpec a,RoleSpec c,TrustedPhysical p,Permit q,Stamp s):
        authority(std::move(a)),proxy(std::move(c)),trusted(std::move(p)),permit(q),generation(s){}
    bool stage(const RoleObservation& a,const RoleObservation& c,const TrustedPhysical& liveAuthority){
        if(admitted||retired||!permit.ready()||!validPhysical(trusted)||!validPhysical(liveAuthority)||
           !(liveAuthority==trusted)||!generation.epoch||!generation.revision||!generation.owner||
           authority.role!=Role::Authority||proxy.role!=Role::Proxy||authority.owner!=generation.owner||
           proxy.owner!=generation.owner||trusted.owner!=generation.owner||
           authority.version!=trusted.version||proxy.version!=trusted.version||
           authority.clientActionPolicy!=proxy.clientActionPolicy||
           !stageMatches(authority,a)||!stageMatches(proxy,c))return false;
        admitted=true;return true;
    }
    Publish publish(Role caller,const Pair& p){
        if(caller!=Role::Authority||!admitted||retired||!p.sequence||
           p.stamp.epoch!=generation.epoch||p.stamp.revision!=generation.revision||
           p.stamp.owner!=generation.owner||p.stamp.frame<generation.frame)return Publish::Denied;
        for(auto* q:{&p.rod,&p.bob})for(double v:*q)if(!std::isfinite(v))return Publish::Denied;
        if(hasPair){
            if(p==pair)return Publish::Duplicate;
            if(p.sequence<=pair.sequence||p.stamp.frame<=pair.stamp.frame)return Publish::Denied;
        }
        pair=p;hasPair=true;return Publish::Accepted;
    }
    bool query(Role role,const std::string& slot,Stamp requested,QueryUse use)const{
        if(!admitted||retired||!hasPair||!(requested==pair.stamp))return false;
        if(role!=Role::Authority&&role!=Role::Proxy)return false;
        if(use!=QueryUse::Inspect&&use!=QueryUse::LocalPredict&&use!=QueryUse::AuthorityCandidate)return false;
        if(use==QueryUse::AuthorityCandidate&&role!=Role::Authority)return false;
        // This authorizes only a candidate lookup, never an action or side effect.
        // Actual overlap dispatch and owner intent token validation remain integration gates.
        const auto& s=role==Role::Authority?authority:proxy;
        auto p=std::find_if(s.parts.begin(),s.parts.end(),[&](const auto& x){return x.slot==slot;});
        if(p==s.parts.end())return false;
        return p->kind==Kind::Root||p->kind==Kind::Trigger||p->kind==Kind::Grip;
    }
    bool retire(Role caller,Stamp loss){
        if(caller!=Role::Authority||!admitted||retired||!hasPair||
           loss.owner!=generation.owner||loss.epoch!=generation.epoch||
           loss.revision<=generation.revision||loss.frame<=pair.stamp.frame)return false;
        retired=true;hasPair=false;return true;
    }
};
}
