// GP-020-D candidate: portable shared frame coordinator; one owner per world.
#pragma once
#include "World32.h"
#include <map>
#include <optional>
namespace d32 {
struct Input{Key pawn{};float targetX=0,jump=0;bool active=false;std::optional<AcceptedTraversalFrame> traversal;bool operator==(const Input&)const=default;};
inline bool validTraversalInput(const Input& in,uint64_t domainTick){
    return !in.traversal||validAcceptedTraversal(*in.traversal,in.pawn,domainTick);
}
// Local native tick is not the global domain tick after authority reseed.
inline bool appendInputCommands(const Input& in,uint64_t domainTick,uint64_t localTick,std::vector<Command>& out){
    if(!validTraversalInput(in,domainTick))return false;
    out.push_back({Command::Drive,in.pawn,in.targetX,{},{},in.active});
    out.push_back({Command::Jump,in.pawn,in.jump});
    if(in.traversal){
        Command c{};c.type=Command::Traversal;c.key=in.pawn;c.action=in.traversal->state;c.domainTick=domainTick;
        if(in.traversal->drive){c.traversal=*in.traversal->drive;c.traversal.command.tick=localTick;}
        out.push_back(std::move(c));
    }
    return true;
}
struct Frame{uint64_t epoch=0,tick=0,revision=0;std::vector<Input> inputs;std::vector<Command> mutations;};
namespace p3 { class RigBoundary; class DesignedRigBoundary; }
namespace terrain { class Boundary; class JointBoundary; class JointRuntime; }
namespace topology { class AuthorityReceipt; }
class Session{
    friend class topology::AuthorityReceipt;
    friend class Coordinator;
    friend class terrain::JointBoundary;
    friend class terrain::JointRuntime;
    friend class terrain::Boundary; // isolated GP030 consumer candidate
    friend class p3::RigBoundary; // offline same-world boundary candidate
    friend class p3::DesignedRigBoundary; // separate authored SP occupation; no legacy fixture changes
    World& world;uint64_t epoch;std::vector<Key> players;std::deque<Frame> journal;
    uint64_t confirmed=0;bool failed=false,sealed=false;size_t maxFrames=120;
    // One structural occupation, inside the existing Session, not a second
    // roster or world. Only RigBoundary publishes/clears at successful CAS.
    struct StructuralOccupation {
        const p3::RigBoundary* owner=nullptr;
        uint64_t player=0,generation=0,sequence=0;
        std::array<Key,3> links{};
        std::array<Key,2> joints{};
        bool limited=false;
        const terrain::JointRuntime* attachedOwner=nullptr;
        bool pendingAttached=false;
        const p3::DesignedRigBoundary* designedOwner=nullptr; // dedicated SP only
    };
    std::optional<StructuralOccupation> rigOccupation_;
    bool permitsFrame(const p3::RigBoundary* owner)const noexcept{
        if(!rigOccupation_)return owner==nullptr;
        if(rigOccupation_->attachedOwner)return owner==nullptr;
        if(!rigOccupation_->owner)return false;
        return owner?owner==rigOccupation_->owner:!rigOccupation_->limited;
    }
    // Single native-admission owner. Retain the protected historical interval
    // after ACK: rollback must not insert motion before actual activation.
    std::optional<Key> admittedKey;
    std::optional<uint64_t> activatedAt;
    bool admissionPending()const noexcept{return admittedKey&&!activatedAt;}
    bool admissionPending(Key k)const noexcept{return admissionPending()&&*admittedKey==k;}
    bool dormantAt(Key k,uint64_t tick)const noexcept{return admittedKey&&*admittedKey==k&&(!activatedAt||tick<=*activatedAt);}
    bool activateJoined(Key k){
        if(!healthy()||!admissionPending(k)||!world.bindingValid(k)||std::find(players.begin(),players.end(),k)==players.end())return false;
        activatedAt=world.tick();return true;
    }
    bool valid(const Frame& f)const{
        if(f.epoch!=epoch||f.inputs.size()!=players.size()||f.mutations.size()>48)return false;
        const auto actions=std::count_if(f.inputs.begin(),f.inputs.end(),[](const auto& i){return i.traversal.has_value();});
        if(f.mutations.size()+2*f.inputs.size()+size_t(actions)>64)return false;
        for(size_t i=0;i<players.size();++i){auto& in=f.inputs[i];if(in.pawn!=players[i]||!std::isfinite(in.targetX)||std::abs(in.targetX)>1000||!std::isfinite(in.jump)||in.jump<0||in.jump>700||!validTraversalInput(in,f.tick))return false;}
        for(const auto& in:f.inputs)if(dormantAt(in.pawn,f.tick)&&in!=Input{in.pawn,0,0,false})return false;
        return std::all_of(f.mutations.begin(),f.mutations.end(),[](auto& c){return c.type==Command::Remove||c.type==Command::StaticBox||c.type==Command::DynamicCircle||c.type==Command::ResizePawnCapsule;});
    }
    bool apply(const Frame& f,std::vector<DriveSample>* samples=nullptr,std::vector<PairSample>* probes=nullptr){
        if(f.revision!=world.rev())return false;
        std::vector<Command> c=f.mutations;
        for(const auto& in:f.inputs)if(!appendInputCommands(in,f.tick,world.tick()+1,c))return false;
        if(!world.step(f.tick,c,samples,probes)||!world.capture()){failed=true;return false;}return true;
    }
public:
    Session(World& w,uint64_t e,std::vector<Key> p):world(w),epoch(e),players(std::move(p)){
        std::sort(players.begin(),players.end(),[](auto a,auto b){return a.id<b.id;});
        if(players.empty()||players.size()>8||std::adjacent_find(players.begin(),players.end())!=players.end())throw std::invalid_argument("players");
        for(auto k:players)if(k.epoch!=epoch||!world.valid(k))throw std::invalid_argument("player key");
        if(!world.capture())throw std::runtime_error("initial snapshot");
    }
    bool healthy()const{return !failed&&!sealed&&world.healthy();}
    bool closed()const{return sealed;}
    bool structuralOccupied()const noexcept{return rigOccupation_.has_value();}
    bool attachedPending()const noexcept{return rigOccupation_&&rigOccupation_->attachedOwner&&rigOccupation_->pendingAttached;}
    bool attachedOccupied()const noexcept{return rigOccupation_&&rigOccupation_->attachedOwner;}
    bool rigOccupied()const noexcept{return rigOccupation_&&!rigOccupation_->attachedOwner;}
    bool limitedRig()const noexcept{return rigOccupation_&&rigOccupation_->limited;}
    bool advance(Frame f,std::vector<DriveSample>* samples=nullptr,std::vector<PairSample>* probes=nullptr){
        return advanceFrame(std::move(f),samples,probes,nullptr);
    }
private:
    bool advanceFrame(Frame f,std::vector<DriveSample>* samples,std::vector<PairSample>* probes,
                      const p3::RigBoundary* owner){
        if(!healthy()||!permitsFrame(owner)||(rigOccupation_&&!f.mutations.empty())||
           (attachedPending()&&std::any_of(f.inputs.begin(),f.inputs.end(),[](const auto& i){
                return i.targetX!=0||i.jump!=0||i.active||i.traversal.has_value();}))||
           f.tick!=world.tick()+1)return false;
        std::sort(f.inputs.begin(),f.inputs.end(),[](auto a,auto b){return a.pawn.id<b.pawn.id;});
        if(!valid(f)||!apply(f,samples,probes))return false;
        journal.push_back(std::move(f));while(!journal.empty()&&(journal.size()>maxFrames||journal.front().tick<=world.oldestFrame()))journal.pop_front();return true;
    }
public:
    // Authority-only bounded correction of one recorded player intent. No replay across
    // confirmed frames or expired history, no transport of native snapshots/handles.
    bool correct(uint64_t tick,Input input,std::vector<uint64_t>* replayHashes=nullptr){
        if(!healthy()||limitedRig()||attachedPending()||tick<=confirmed||tick==0||tick-1<world.oldestFrame()||dormantAt(input.pawn,tick))return false;
        auto it=std::find_if(journal.begin(),journal.end(),[&](auto& f){return f.tick==tick;});if(it==journal.end())return false;
        auto modified=*it;auto in=std::find_if(modified.inputs.begin(),modified.inputs.end(),[&](auto& x){return x.pawn==input.pawn;});if(in==modified.inputs.end())return false;
        *in=input;if(!valid(modified))return false;
        if(!world.restore(tick-1)){failed=true;return false;}
        *it=std::move(modified);
        if(replayHashes)replayHashes->clear();
        for(;it!=journal.end();++it){if(!apply(*it)){failed=true;return false;}if(replayHashes)replayHashes->push_back(world.stateHash());}
        return true;
    }
    std::vector<Event> confirm(uint64_t t){return confirmFrame(t,nullptr);}
private:
    std::vector<Event> confirmFrame(uint64_t t,const p3::RigBoundary* owner){
        if(!permitsFrame(owner)||sealed||t<confirmed||t>world.tick())throw std::invalid_argument("confirm");
        auto e=world.confirm(t);confirmed=t;return e;
    }
public:
    bool retire(uint64_t at,const std::vector<Key>& keys,std::vector<Event>& events){
        if(!healthy()||structuralOccupied()||at!=world.tick()||keys.empty()||keys.size()>=players.size())return false;
        return retireMembers(at,keys,events);
    }
private:
    // Distinct from legacy retire(): only the currently owning, finalized
    // Attached runtime may authorize its exact remote slot at a boundary.
    // No permission for rig retirement, join, reset or generic mutations.
    bool attachedPhysicalValid(Key host={},Key remote={})const{
        if(!attachedOccupied())return false;
        const auto& o=*rigOccupation_;
        const bool detached=o.links[0]==Key{}&&o.joints[0]==Key{};
        if(!detached&&(!o.links[0].id||!o.joints[0].id))return false;
        for(size_t i=detached?1:0;i<o.links.size();++i)
            if(o.links[i]==host||o.links[i]==remote||!world.bindingValid(o.links[i]))return false;
        for(size_t i=detached?1:0;i<o.joints.size();++i)
            if(o.joints[i]==host||o.joints[i]==remote||!world.bindingValid(o.joints[i]))return false;
        return true;
    }
    bool canRetireAttachedRemote(const terrain::JointRuntime* owner,Key host,Key remote,bool pendingOnly=false)const{
        return owner&&healthy()&&attachedOccupied()&&!attachedPending()&&
            rigOccupation_->attachedOwner==owner&&!rigOccupation_->owner&&
            (pendingOnly?admissionPending(remote):!admissionPending())&&
            host!=remote&&host.epoch==epoch&&remote.epoch==epoch&&players.size()==2&&
            std::find(players.begin(),players.end(),host)!=players.end()&&
            std::find(players.begin(),players.end(),remote)!=players.end()&&
            world.rev()<std::numeric_limits<uint64_t>::max()&&
            world.detachedPawnForRetirement(host)&&world.detachedPawnForRetirement(remote)&&
            attachedPhysicalValid(host,remote);
    }
    bool retireAttachedRemote(uint64_t at,const terrain::JointRuntime* owner,Key host,Key remote,
                              const std::vector<Key>& keys,std::vector<Event>& events,bool pendingOnly=false){
        if(at!=world.tick()||keys.size()!=1||keys.front()!=remote||!canRetireAttachedRemote(owner,host,remote,pendingOnly))return false;
        const auto revision=world.rev(),high=world.highWater();
        try{
            if(!retireMembers(at,keys,events)||world.tick()!=at||world.rev()!=revision+1||world.highWater()!=high||
               players.size()!=1||players.front()!=host||!world.bindingValid(host)||world.valid(remote)||
               !attachedPhysicalValid(host,remote)){
                failed=true;return false;
            }
            return true;
        }catch(...){failed=true;return false;}
    }
    // Existing native removal + roster/history rebase shared by both paths.
    bool retireMembers(uint64_t at,const std::vector<Key>& keys,std::vector<Event>& events){
        if(admissionPending()&&(keys.size()!=1||keys.front()!=*admittedKey))return false;
        for(auto k:keys)if(std::find(players.begin(),players.end(),k)==players.end())return false;
        if(!world.retirePawns(at,keys,events)){if(!world.healthy())failed=true;return false;}
        std::erase_if(players,[&](auto k){return std::find(keys.begin(),keys.end(),k)!=keys.end();});
        if(admittedKey&&std::find(keys.begin(),keys.end(),*admittedKey)!=keys.end()){admittedKey.reset();activatedAt.reset();}
        confirmed=at;journal.clear();return true;
    }
    // A finalized Attached owner may add only its one independent remote
    // capsule, using the existing canonical-field permit and dormant fence.
    bool joinAttachedRemote(uint64_t at,const terrain::JointRuntime* owner,Key host,Key retired,
                            const PawnAdmission& a,std::vector<Event>& events,const TerrainJoinPermit& permit){
        if(!owner||!healthy()||!attachedOccupied()||attachedPending()||
           rigOccupation_->attachedOwner!=owner||rigOccupation_->owner||admissionPending()||
           at!=world.tick()||players.size()!=1||players.front()!=host||
           host.epoch!=epoch||retired.epoch!=epoch||a.key.epoch!=epoch||host==retired||a.key==retired||
           world.valid(retired)||world.highWater()>=std::numeric_limits<uint64_t>::max()||
           a.key.id!=world.highWater()+1||world.rev()>=std::numeric_limits<uint64_t>::max()||
           !world.detachedPawnForRetirement(host)||
           !std::all_of(rigOccupation_->links.begin(),rigOccupation_->links.end(),[&](Key k){return world.bindingValid(k);})||
           !std::all_of(rigOccupation_->joints.begin(),rigOccupation_->joints.end(),[&](Key k){return world.bindingValid(k);}))return false;
        const auto revision=world.rev();
        // Allocation failure before native mutation is a clean rejection.
        try{players.reserve(2);}catch(...){return false;}
        try{
            // The actual postconditions participate in the same-world transaction.
            if(!world.joinAttachedPawn(at,a,events,permit,[&](){
                return world.tick()==at&&world.rev()==revision+1&&world.highWater()==a.key.id&&
                   world.detachedPawnForRetirement(host)&&world.detachedPawnForRetirement(a.key)&&!world.valid(retired)&&
                   std::all_of(rigOccupation_->links.begin(),rigOccupation_->links.end(),[&](Key k){return world.bindingValid(k);})&&
                   std::all_of(rigOccupation_->joints.begin(),rigOccupation_->joints.end(),[&](Key k){return world.bindingValid(k);});
            })){if(!world.healthy())failed=true;return false;}
            players.push_back(a.key); // strictly higher than every previous key
            admittedKey=a.key;activatedAt.reset();confirmed=at;journal.clear();
            return true;
        }catch(...){failed=true;return false;}
    }
public:
    bool join(uint64_t at,const PawnAdmission& a,std::vector<Event>& events,const TerrainJoinPermit* permit=nullptr){
        if(!healthy()||structuralOccupied()||admissionPending()||at!=world.tick()||players.size()>=8||a.key.epoch!=epoch||
            std::find(players.begin(),players.end(),a.key)!=players.end())return false;
        if(!world.joinPawn(at,a,events,permit)){if(!world.healthy())failed=true;return false;}
        players.push_back(a.key);std::sort(players.begin(),players.end(),[](auto l,auto r){return l.id<r.id;});
        admittedKey=permit?std::optional<Key>(a.key):std::nullopt;activatedAt.reset();
        confirmed=at;journal.clear();return true;
    }
    const std::vector<Key>& members()const{return players;}
    // An authorized fixture reset seals this session at the last completed
    // common frame. No integration step and no reuse of its command journal.
    bool seal(uint64_t at,std::vector<Event>& events){
        if(!healthy()||structuralOccupied()||at!=world.tick())return false;
        return sealCompleted(at,events);
    }
private:
    // Terminal reset of the exact finalized Attached owner only. Do not
    // detach, clear occupation, or enable the ordinary structural operations.
    bool sealAttachedForReset(const terrain::JointRuntime* owner,uint64_t at,std::vector<Event>& events){
        if(!owner||!healthy()||at!=world.tick()||admissionPending()||players.size()!=2||
           !rigOccupation_||rigOccupation_->owner||rigOccupation_->attachedOwner!=owner||
           rigOccupation_->pendingAttached)return false;
        return sealCompleted(at,events);
    }
    bool sealCompleted(uint64_t at,std::vector<Event>& events){
        events=confirm(at);
        journal.clear();admittedKey.reset();activatedAt.reset();sealed=true;
        return true;
    }
public:
    uint64_t confirmedTick()const{return confirmed;}
    bool recordedInput(uint64_t t,Key pawn,Input& out)const{for(auto& f:journal)if(f.tick==t)for(auto& i:f.inputs)if(i.pawn==pawn){out=i;return true;}return false;}
    uint64_t tick()const{return world.tick();}
    uint64_t rev()const{return world.rev();}
    uint64_t hash()const{return world.stateHash();}
};
}
