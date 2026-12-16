// Offline GP-020 topology candidate. Frozen topology; no new production wire format.
// Reuses the existing World32 solver and snapshot implementation; no second solver per player.
#pragma once
#include "../GP020D32/Session32.h"
#include <memory>
#include "WorldField/J3TransportLimits.h"
#include <optional>
#include <set>
#include <map>

namespace d32::topology {
namespace transport=pwg::j3transport;
enum class Shape:uint8_t { StaticBox, Box, Circle, Capsule, RidePlatform };
enum class Assembly:uint8_t { NativePendulum, PassiveRig, HybridPendulum, DetachedHybridPendulum };
struct Segment { Key key{}; XZ a{},b{}; bool oneSided=false; XZ ghostBefore{},ghostAfter{}; float friction=.7f; };
struct Body {
    Key key{}; Shape shape=Shape::Box; XZ half{}; float mass=0,friction=0;
    bool lock=false,noContacts=false; Pose pose{};
};
// Immutable owner descriptor. Geometry alone never grants traversal.
struct NativeObjectOwnerRecord {
    Key key{}; Shape shape=Shape::Box; XZ half{};
    uint64_t shapeRevision=0,ledgeCapabilities=0;
    bool operator==(const NativeObjectOwnerRecord& o)const{
        return key==o.key&&shape==o.shape&&half.x==o.half.x&&half.z==o.half.z&&
            shapeRevision==o.shapeRevision&&ledgeCapabilities==o.ledgeCapabilities;
    }
};
struct Joint { Key key{},a{},b{}; XZ localA{},localB{}; };
struct Group {
    uint64_t id=0; Assembly kind=Assembly::NativePendulum;
    std::array<Key,3> bodies{}; std::array<Key,2> joints{};
};
// Exact one-way loss of the mount. The rod, payload and lower hinge retain IDs.
inline std::optional<Group> detachedHybrid(const Group& g){
    if(g.kind!=Assembly::HybridPendulum||!g.id||
       !g.bodies[0].id||!g.bodies[1].id||!g.bodies[2].id||
       !g.joints[0].id||!g.joints[1].id)return {};
    auto out=g;out.kind=Assembly::DetachedHybridPendulum;
    out.bodies[0]={};out.joints[0]={};return out;
}
inline bool sameGroup(const Group& a,const Group& b){
    return a.id==b.id&&a.kind==b.kind&&a.bodies==b.bodies&&a.joints==b.joints;
}
struct Member {
    uint64_t player=0,generation=0; Key capsule{}; uint64_t rig=0;
    Input last{}; uint64_t lastCommand=0;std::optional<tr::ActionState> action;
};
struct Seed {
    uint64_t epoch=0,frame=0,revision=0,geometryRevision=0,originId=0,high=0,ownPlayer=0;
    int64_t nativeOrigin=-1;
    std::vector<Segment> segments;
    std::vector<Body> bodies;
    std::vector<Joint> joints;
    std::vector<Group> groups;
    std::vector<Member> members;
    transport::Profile transportProfile=transport::Profile::Legacy;
    std::vector<NativeObjectOwnerRecord> objectOwners;
};
inline bool bounded(XZ v,float limit=10000){return finite(v)&&std::hypot(v.x,v.z)<=limit;}
inline bool motion(const Pose& p){return bounded(p.p)&&bounded(p.v)&&std::isfinite(p.angle)&&std::isfinite(p.omega)&&std::abs(p.angle)<=3.142f&&std::abs(p.omega)<=100;}
inline bool zero(XZ x){return x.x==0&&x.z==0;}
inline bool validInput(const Input& i,Key k){return i.pawn==k&&std::isfinite(i.targetX)&&std::abs(i.targetX)<=1000&&std::isfinite(i.jump)&&i.jump>=0&&i.jump<=700;}
inline bool valid(const Seed& s){
    constexpr uint64_t MaxNative=uint64_t(std::numeric_limits<int32_t>::max());
    if(!transport::valid(s.transportProfile)||!s.epoch||!s.revision||!s.geometryRevision||!s.originId||!s.ownPlayer||
       s.nativeOrigin<0||s.frame>=MaxNative||uint64_t(s.nativeOrigin)>MaxNative-s.frame||
       s.segments.empty()||s.segments.size()>(s.transportProfile==transport::Profile::Scaled?512u:128u)||s.bodies.empty()||s.bodies.size()>64||
       s.joints.size()>32||s.groups.size()>8||s.members.empty()||s.members.size()>8)return false;
    std::set<uint64_t> all;
    auto take=[&](Key k,uint64_t& prev){if(k.epoch!=s.epoch||k.id<=prev||k.id>s.high||k.id==std::numeric_limits<uint64_t>::max()||!all.insert(k.id).second)return false;prev=k.id;return true;};
    uint64_t prev=0;
    for(const auto& x:s.segments){
        if(!take(x.key,prev)||!bounded(x.a)||!bounded(x.b)||std::hypot(x.a.x-x.b.x,x.a.z-x.b.z)<1||
           !std::isfinite(x.friction)||x.friction<0||x.friction>2)return false;
        if(x.oneSided){
            if(!bounded(x.ghostBefore)||!bounded(x.ghostAfter)||std::hypot(x.ghostBefore.x-x.a.x,x.ghostBefore.z-x.a.z)<1||
               std::hypot(x.ghostAfter.x-x.b.x,x.ghostAfter.z-x.b.z)<1)return false;
        }else if(!zero(x.ghostBefore)||!zero(x.ghostAfter))return false;
    }
    prev=0;
    std::map<uint64_t,const Body*> bodies;
    for(const auto& b:s.bodies){
        if(!take(b.key,prev)||!motion(b.pose)||!finite(b.half)||b.half.x<1||b.half.z<1||
           b.half.x>1000||b.half.z>1000||!std::isfinite(b.mass)||b.mass<0||b.mass>500||
           !std::isfinite(b.friction)||b.friction<0||b.friction>2)return false;
        switch(b.shape){
        case Shape::StaticBox:if(b.mass!=0||!b.lock||!zero(b.pose.v)||b.pose.angle!=0||b.pose.omega!=0)return false;break;
        case Shape::Box:if(b.mass<=0||(b.lock&&b.pose.omega!=0))return false;break;
        case Shape::Circle:if(b.mass<=0||b.half.x!=b.half.z||b.lock||b.noContacts||b.friction!=0)return false;break;
        case Shape::RidePlatform:if(b.mass!=0||!b.lock||b.noContacts||b.friction!=.25f||b.half.x!=cm(meters(ride32::half)).x||b.half.z!=cm(meters(ride32::half)).z||b.pose.angle!=0||b.pose.omega!=0||!ride32::poseValid(b.pose.p,b.pose.v)||s.objectOwners.size()!=1||s.objectOwners.front().key!=b.key||s.objectOwners.front().shape!=b.shape||s.objectOwners.front().ledgeCapabilities)return false;break;
        case Shape::Capsule:if(b.mass<=0||!b.lock||b.noContacts||b.friction!=0||b.half.z-b.half.x<1||b.pose.angle!=0||b.pose.omega!=0)return false;break;
        default:return false;
        }
        bodies.emplace(b.key.id,&b);
    }
    auto body=[&](Key k)->const Body*{auto i=bodies.find(k.id);return k.epoch==s.epoch&&i!=bodies.end()?i->second:nullptr;};
    prev=0;
    std::map<uint64_t,const Joint*> joints;
    for(const auto& j:s.joints){
        if(!take(j.key,prev)||j.a==j.b||!body(j.a)||!body(j.b)||j.a.id>=j.key.id||j.b.id>=j.key.id||
           !bounded(j.localA,2000)||!bounded(j.localB,2000))return false;
        const auto* a=body(j.a);const auto* b=body(j.b);
        if(a->shape==Shape::Capsule||b->shape==Shape::Capsule)return false;
        // Incoming authority pose must carry a plausible joint closure, not disconnected endpoints.
        auto anchor=[](const Pose& p,XZ local){const float c=std::cos(p.angle),z=std::sin(p.angle);return XZ{p.p.x+c*local.x-z*local.z,p.p.z+z*local.x+c*local.z};};
        const auto aa=anchor(a->pose,j.localA),bb=anchor(b->pose,j.localB);
        if(std::hypot(aa.x-bb.x,aa.z-bb.z)>5.f)return false;
        joints.emplace(j.key.id,&j);
    }
    std::set<uint64_t> groupBodies,groupJoints,rigs;
    prev=0;
    for(const auto& g:s.groups){
        if(!g.id||g.id<=prev)return false;prev=g.id;
        std::array<const Body*,3> bs{};
        const bool detached=g.kind==Assembly::DetachedHybridPendulum;
        if(detached&&(g.bodies[0]!=Key{}||g.joints[0]!=Key{}))return false;
        const size_t start=detached?1:0;
        for(size_t i=start;i<3;++i){bs[i]=body(g.bodies[i]);if(!bs[i]||!groupBodies.insert(g.bodies[i].id).second)return false;}
        for(size_t i=start;i<2;++i){
            auto j=joints.find(g.joints[i].id);
            if(g.joints[i].epoch!=s.epoch||j==joints.end()||!groupJoints.insert(g.joints[i].id).second||
               j->second->a!=g.bodies[i]||j->second->b!=g.bodies[i+1])return false;
        }
        if(g.kind==Assembly::NativePendulum){
            if(bs[0]->shape!=Shape::StaticBox||!bs[0]->noContacts||bs[1]->shape!=Shape::Box||bs[1]->lock||!bs[1]->noContacts||
               bs[2]->shape!=Shape::Box||bs[2]->lock||bs[2]->noContacts)return false;
        }else if(g.kind==Assembly::HybridPendulum){
            if(bs[0]->shape!=Shape::StaticBox||!bs[0]->noContacts||bs[1]->shape!=Shape::Box||bs[1]->lock||bs[1]->noContacts||
               bs[2]->shape!=Shape::Box||bs[2]->lock||bs[2]->noContacts)return false;
        }else if(detached){
            if(bs[1]->shape!=Shape::Box||bs[1]->lock||bs[1]->noContacts||
               bs[2]->shape!=Shape::Box||bs[2]->lock||bs[2]->noContacts)return false;
        }else if(g.kind==Assembly::PassiveRig){
            rigs.insert(g.id);
            for(auto* b:bs)if(b->shape!=Shape::Box||b->lock||b->noContacts)return false;
        }else return false;
    }
    if(groupJoints.size()!=s.joints.size())return false; // no unowned joint
    prev=0;bool own=false;std::set<uint64_t> capsules,claimedRigs;
    for(const auto& m:s.members){
        if(!m.player||m.player<=prev||!m.generation||m.lastCommand>s.frame)return false;prev=m.player;
        if(m.rig){
            if(m.capsule!=Key{}||!rigs.contains(m.rig)||!claimedRigs.insert(m.rig).second||m.last!=Input{}||m.lastCommand||m.action)return false;
        }else{
            auto* b=body(m.capsule);
            if(!b||b->shape!=Shape::Capsule||groupBodies.contains(m.capsule.id)||!capsules.insert(m.capsule.id).second||!validInput(m.last,m.capsule)||!validTraversalInput(m.last,m.lastCommand))return false;
            if(m.action&&(!validActionState(*m.action,m.capsule,s.frame)||
               m.action->ticket.plan.scope.pawn!=m.player||m.action->ticket.plan.scope.pawnEpoch!=m.generation))return false;
            if(m.last.traversal&&(!m.action||m.lastCommand!=s.frame||
               m.last.traversal->state.ticket.plan.scope.pawn!=m.player||
               m.last.traversal->state.ticket.plan.scope.pawnEpoch!=m.generation))return false;
        }
        own|=m.player==s.ownPlayer;
    }
    if(!own||claimedRigs!=rigs)return false;
    for(auto& b:s.bodies)if(b.shape==Shape::Capsule&&!capsules.contains(b.key.id))return false;
    // Hidden non-contact bodies outside declared assemblies could silently alter topology.
    for(auto& b:s.bodies)if(b.noContacts&&!groupBodies.contains(b.key.id))return false;
    // Empty remains the legacy topology contract. Once owner records are
    // present, every non-member body must be accounted for, with exact
    // native dimensions and an immutable key/revision/capability identity.
    if(!s.objectOwners.empty()){
        if(!s.groups.empty()||!s.joints.empty()||s.objectOwners.size()>64||
           s.objectOwners.size()+capsules.size()!=s.bodies.size())return false;
        uint64_t previousOwner=0;
        for(const auto& o:s.objectOwners){
            const auto* b=body(o.key);
            if(!b||o.key.id<=previousOwner||!o.shapeRevision||b->noContacts||
               capsules.contains(o.key.id)||b->shape!=o.shape||
               b->half.x!=o.half.x||b->half.z!=o.half.z||
               (o.shape!=Shape::Box&&o.shape!=Shape::StaticBox&&o.shape!=Shape::Circle&&o.shape!=Shape::RidePlatform)||
               (o.shape==Shape::Circle&&o.ledgeCapabilities))return false;
            previousOwner=o.key.id;
        }
    }
    return true;
}
// Experimental sidecar for the *local* cold reconstruction contract.
// Not serialized by the existing production topology/J3 transport.
struct ContinuousDomainState {
    uint64_t epoch=0,frame=0,geometryRevision=0;
    std::vector<std::pair<Key,ContinuousStepState>> plans;
};
class FrozenDomain {
    friend class AuthorityReceipt; // detached native readback only
    std::unique_ptr<World> world;
    Seed initial;
    bool failed=false;
    struct ReceiptFrame {Seed seed;std::vector<std::pair<Key,ContactView>> contacts;std::optional<ContinuousDomainState> steps;};
    std::deque<ReceiptFrame> receipts;
    static constexpr size_t Frames=61, Budget=8*1024*1024;
    FrozenDomain()=default;
    static ContinuousDomainState stepSidecar(const Seed& seed,const World& world){
        ContinuousDomainState out{seed.epoch,seed.frame,seed.geometryRevision,{}};
        for(const auto& m:seed.members)if(!m.rig)out.plans.emplace_back(m.capsule,world.continuousStep(m.capsule));
        std::sort(out.plans.begin(),out.plans.end(),[](const auto& a,const auto& b){return a.first.id<b.first.id;});
        return out;
    }
public:
    FrozenDomain(const FrozenDomain&)=delete;FrozenDomain& operator=(const FrozenDomain&)=delete;
    // Build complete replacement first. ID order includes joints and later
    // admitted pawns, so creation order need not match category order.
    static std::unique_ptr<FrozenDomain> fromAuthority(const Seed& seed,const ContinuousDomainState* experimentalSteps=nullptr){
        if(!valid(seed))return {};
        if(experimentalSteps&&(experimentalSteps->epoch!=seed.epoch||experimentalSteps->frame!=seed.frame||
           experimentalSteps->geometryRevision!=seed.geometryRevision||
           experimentalSteps->plans.size()!=size_t(std::count_if(seed.members.begin(),seed.members.end(),[](const auto& m){return !m.rig;}))))return {};
        auto out=std::unique_ptr<FrozenDomain>(new FrozenDomain);
        auto w=std::make_unique<World>(seed.epoch,4,Budget,Frames,experimentalSteps!=nullptr);
        size_t si=0,bi=0,ji=0;
        while(si<seed.segments.size()||bi<seed.bodies.size()||ji<seed.joints.size()){
            const auto sid=si<seed.segments.size()?seed.segments[si].key.id:std::numeric_limits<uint64_t>::max();
            const auto bid=bi<seed.bodies.size()?seed.bodies[bi].key.id:std::numeric_limits<uint64_t>::max();
            const auto jid=ji<seed.joints.size()?seed.joints[ji].key.id:std::numeric_limits<uint64_t>::max();
            // Max uint64_t sentinel is reserved by validator below at admission.
            if(sid<bid&&sid<jid){auto& x=seed.segments[si++];if(!(x.oneSided?w->chainSegment(x.key,x.ghostBefore,x.a,x.b,x.ghostAfter,x.friction):w->segment(x.key,x.a,x.b,x.friction)))return {};}
            else if(bid<jid){const auto& b=seed.bodies[bi++];bool ok=false;
                switch(b.shape){
                case Shape::StaticBox:case Shape::Box:ok=w->box(b.key,b.pose.p,b.half,b.mass,b.lock,b.friction,b.noContacts);break;
                case Shape::Circle:ok=w->circle(b.key,b.pose.p,b.half.x,b.mass);break;
                case Shape::RidePlatform:ok=w->movingPlatform(b.key,b.pose.p,b.pose.v);break;
                case Shape::Capsule:ok=w->capsule(b.key,b.pose.p,b.half.x,b.half.z,b.mass);break;
                }
                const bool exactOwnerRotation=std::any_of(seed.objectOwners.begin(),seed.objectOwners.end(),[&](const auto& owner){return owner.key==b.key;});
                if(!ok||(b.shape!=Shape::StaticBox&&b.shape!=Shape::RidePlatform&&!w->initialMotion(b.key,b.pose.v,b.pose.angle,b.pose.omega,exactOwnerRotation)))return {};
            }else if(jid!=std::numeric_limits<uint64_t>::max()){
                const auto& j=seed.joints[ji++];if(!w->hinge(j.key,j.a,j.b,j.localA,j.localB))return {};
            }else return {};
        }
        for(const auto& m:seed.members)if(!m.rig&&(!w->setPawn(m.capsule)||!w->seedJumpHeld(m.capsule,m.last.jump>0)||
           (m.action&&!w->seedTraversalAction(m.capsule,*m.action,seed.frame))))return {};
        if(experimentalSteps){
            uint64_t previous=0;
            for(const auto& [key,plan]:experimentalSteps->plans){
                const auto m=std::find_if(seed.members.begin(),seed.members.end(),[&](const auto& x){return !x.rig&&x.capsule==key;});
                if(key.id<=previous||m==seed.members.end())return {};
                previous=key.id;
                if(!plan.phase){if(plan!=ContinuousStepState{})return {};continue;}
                if(!m->last.active||m->last.jump>0||m->action||m->last.traversal||
                   m->last.targetX*plan.dir<=0||!plan.geometry||!w->seedContinuousStep(key,plan))return {};
            }
        }
        if(!w->capture())return {};
        out->world=std::move(w);out->initial=seed;out->receipts.push_back({seed,{}});
        if(experimentalSteps)out->receipts.back().steps=stepSidecar(seed,*out->world);
        return out;
    }
    const Seed& receipt()const{return receipts.back().seed;}
    const Seed* receiptAt(uint64_t frame)const noexcept{
        auto i=std::find_if(receipts.begin(),receipts.end(),[&](const auto& x){return x.seed.frame==frame;});
        return failed||i==receipts.end()?nullptr:&i->seed;
    }
    ContactView ground(Key key)const{return failed?ContactView{}:world->ground(key);}
    bool beamEntryRay(Key pawn,Key beam,XZ start,XZ delta)const{
        return !failed&&world->beamEntryRay(pawn,beam,start,delta);
    }
    // Contact is captured from the actual completed native interval, not
    // inferred from a cold receipt or reconstructed from a future pose.
    std::optional<ContactView> groundAt(Key key,uint64_t frame)const noexcept{
        if(failed)return {};
        const auto i=std::find_if(receipts.begin(),receipts.end(),[&](const auto& x){return x.seed.frame==frame;});
        if(i==receipts.end())return {};
        const auto c=std::find_if(i->contacts.begin(),i->contacts.end(),[&](const auto& x){return x.first==key;});
        return c==i->contacts.end()?std::nullopt:std::optional<ContactView>(c->second);
    }

    uint64_t hash()const{return world->stateHash();}
    uint64_t stepPlanHash()const{return world->continuousPlanHash();}
    const ContinuousDomainState* experimentalStepsAt(uint64_t frame)const noexcept{
        const auto i=std::find_if(receipts.begin(),receipts.end(),[&](const auto& x){return x.seed.frame==frame;});
        return failed||i==receipts.end()||!i->steps?nullptr:&*i->steps;
    }
    std::optional<ContinuousFootPlan> experimentalFootPlan(Key pawn)const{
        return failed?std::nullopt:world->continuousFootPlan(pawn);
    }
    bool experimentalStaticFloor(Key pawn,float x,float& z,Key& surface)const{
        return !failed&&world->continuousStaticFloor(pawn,x,z,surface);
    }
    std::optional<ContinuousFootPlan> experimentalPresentedFootPlan(Key pawn,const ContinuousStepState& state,XZ center)const{
        return failed?std::nullopt:world->continuousPresentedFootPlan(pawn,state,center);
    }
    bool experimentalPresentedFloor(Key pawn,XZ center,float x,float& z,Key& surface)const{
        return !failed&&world->continuousPresentedFloor(pawn,center,x,z,surface);
    }
    bool binding(Key k)const{return world->bindingValid(k);}
    // Exact restored native terrain segment only. The caller must prove
    // canonical descriptor membership before obtaining the local anchor.
    std::optional<XZ> terrainLocalAnchor(Key k,XZ point)const{
        if(failed||!finite(point)||!world->bindingValid(k)||
           std::none_of(receipt().segments.begin(),receipt().segments.end(),[&](const auto& x){return x.key==k;}))return {};
        const auto body=world->nativeBody(k);
        if(!b2Body_IsValid(body)||b2Body_GetType(body)!=b2_staticBody)return {};
        const auto local=cm(b2Body_GetLocalPoint(body,meters(point)));
        return finite(local)?std::optional<XZ>(local):std::nullopt;
    }
    float jointError(Key k)const{return world->jointErrorCm(k);}
    PairContact contact(Key a,Key b)const{return world->pair(a,b);}
    size_t snapshotBytes()const{return world->historyBytes();}
    size_t frames()const{return receipts.size();}
    // All capsule commands supplied by the common owner, no invented remote
    // input. Passive rigs evolve with contacts and hinges only. No topology change
    // or active motor is silently interpreted as a primitive step.
    bool step(uint64_t next,std::vector<Input> inputs){
        const auto& old=receipt();
        if(failed||!world->healthy()||next!=old.frame+1||next>=uint64_t(std::numeric_limits<int32_t>::max())||
           uint64_t(old.nativeOrigin)>uint64_t(std::numeric_limits<int32_t>::max())-next)return false;
        std::sort(inputs.begin(),inputs.end(),[](auto& a,auto& b){return a.pawn.id<b.pawn.id;});
        std::vector<Key> caps;for(auto& m:old.members)if(!m.rig)caps.push_back(m.capsule);
        std::sort(caps.begin(),caps.end(),[](auto a,auto b){return a.id<b.id;});
        if(caps.size()!=inputs.size())return false;
        for(size_t i=0;i<caps.size();++i)if(!validInput(inputs[i],caps[i])||!validTraversalInput(inputs[i],next))return false;
        Seed s=old;s.frame=next;
        std::vector<Command> cmds;
        for(auto& in:inputs){
            if(!appendInputCommands(in,next,world->tick()+1,cmds))return false;
            auto m=std::find_if(s.members.begin(),s.members.end(),[&](const auto& x){return x.capsule==in.pawn;});
            if(in.traversal&&(in.traversal->state.ticket.plan.scope.pawn!=m->player||
               in.traversal->state.ticket.plan.scope.pawnEpoch!=m->generation))return false;
            m->last=in;m->lastCommand=next;
        }
        if(!world->step(world->tick()+1,cmds,nullptr,nullptr,world->tick()==0)||!world->capture()){failed=true;return false;}
        for(auto& b:s.bodies)b.pose=world->pose(b.key);
        for(auto& m:s.members)if(!m.rig)m.action=world->traversalAction(m.capsule);
        // Joint separation beyond the admission bound is a runtime failure, not
        // a reason to synthesize a more convenient seed.
        if(!valid(s)){failed=true;return false;}
        ReceiptFrame completed;completed.seed=std::move(s);
        if(receipts.back().steps)completed.steps=stepSidecar(completed.seed,*world);
        for(const auto& m:completed.seed.members)if(!m.rig)completed.contacts.emplace_back(m.capsule,world->ground(m.capsule));
        receipts.push_back(std::move(completed));
        while(receipts.size()>Frames||receipts.front().seed.frame<initial.frame+world->oldestFrame())receipts.pop_front();
        return true;
    }
    // Local exact restore (includes contacts/joints and user data rebinding).
    // No raw snapshot crosses the network. Topology changes require a fresh
    // authority receipt/barrier and are explicitly unsupported by this class.
    bool restore(uint64_t frame){
        auto it=std::find_if(receipts.begin(),receipts.end(),[&](const auto& s){return s.seed.frame==frame;});
        if(failed||it==receipts.end()||frame<initial.frame)return false;
        if(!world->restore(frame-initial.frame)){failed=true;return false;}
        const size_t count=size_t(std::distance(receipts.begin(),it))+1;
        while(receipts.size()>count)receipts.pop_back();
        return true;
    }
};
} // namespace d32::topology
