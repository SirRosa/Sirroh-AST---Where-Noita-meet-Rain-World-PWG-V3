// GP-020 P1: one rational 60 Hz domain, independent of pawn callback count/order.
// Native frame numbers are NP output frames, not wall time or truncated StepMS.
#pragma once
#include "Session32.h"
#include <map>
#include <optional>
namespace d32 {
enum class SubmitResult {Accepted,Duplicate,Conflict,Late,Future,Unknown,Invalid,Closed};
struct UsedInput{Input input{};int64_t nativeFrame=-1;bool missing=true;};
namespace p3 { class RigBoundary; class DesignedRigBoundary; }
namespace terrain { class Boundary; class JointBoundary; class JointRuntime; namespace j3 { class PeerBinding; template<class Handle> class NativeJoinOwner; } }
namespace topology { class AuthorityReceipt; }
class Coordinator {
    friend class topology::AuthorityReceipt;
    friend class terrain::j3::JoinAdmission;
    friend class terrain::j3::PeerBinding;
    template<class Handle> friend class terrain::j3::NativeJoinOwner;
    friend class terrain::JointBoundary;
    friend class terrain::JointRuntime;
    friend class terrain::Boundary; // isolated GP030 consumer candidate
    friend class p3::RigBoundary; // offline same-world boundary candidate
    friend class p3::DesignedRigBoundary; // separate authored SP occupation; no legacy fixture changes
    Session& session;
    const uint64_t epoch;
    const int64_t firstNative;
    int64_t resetContinuationNative=-1;
    static constexpr int64_t FutureWindow=2;
    std::map<int64_t,std::vector<Input>> inbox;
    std::vector<Key> departures;
    struct AttachedDeparture{
        const terrain::JointRuntime* owner;
        Key host,remote;
        uint64_t frame,revision;
        bool pendingOnly=false;
    };
    std::optional<AttachedDeparture> attachedDeparture_;
    std::vector<UsedInput> used;
    uint64_t missingCount=0;
    bool closed=false,nativeOwnerClaimed=false;
    // Epoch claim mirrors the existing PeerBinding owner lifetime. Never
    // release this claim to admit an incompatible offline rig.
    bool peerOwnerClaimed_=false;
    bool jointRuntimeClaimed_=false;
    bool rigBoundaryStable(const p3::RigBoundary* actor)const noexcept{
        return healthy()&&!nativeOwnerClaimed&&!peerOwnerClaimed_&&!jointRuntimeClaimed_&&!admissionPending()&&departures.empty()&&
               (!session.rigOccupation_||session.rigOccupation_->owner==actor);
    }
    bool member(Key k)const{return std::find(session.members().begin(),session.members().end(),k)!=session.members().end();}
    bool activateJoined(Key k){
        return healthy()&&member(k)&&departures.empty()&&session.activateJoined(k);
    }
    void discard(Key k){for(auto& [f,inputs]:inbox)std::erase_if(inputs,[&](auto& i){return i.pawn==k;});}
    // Private future JointRuntime call site: host/remote must come from
    // authenticated Membership/actual native logout, not a received key.
    // Do NOT wire QueueLogout until the HostOnly receipt path is ready.
    bool queueAttachedRemoteRetire(const terrain::JointRuntime& owner,Key host,Key remote){
        if(!healthy()||nativeOwnerClaimed||peerOwnerClaimed_||attachedDeparture_||!departures.empty()||
           !session.canRetireAttachedRemote(&owner,host,remote))return false;
        departures.push_back(remote);
        attachedDeparture_=AttachedDeparture{&owner,host,remote,session.tick(),session.rev()};
        return true;
    }
    // Exact pending key only, with the original Attached owner retained.
    // No activateJoined workaround or permission for generic structural retire.
    bool queueAttachedJoiningRetire(const terrain::JointRuntime& owner,Key host,Key remote){
        if(!healthy()||nativeOwnerClaimed||peerOwnerClaimed_||attachedDeparture_||!departures.empty()||
           !session.canRetireAttachedRemote(&owner,host,remote,true))return false;
        departures.push_back(remote);
        attachedDeparture_=AttachedDeparture{&owner,host,remote,session.tick(),session.rev(),true};
        return true;
    }
    // JoinAdmission alone can construct the synchronous TerrainJoinPermit.
    // No new clock, no queued input for the freshly allocated dormant key.
    bool joinAttachedRemote(const terrain::JointRuntime& owner,Key host,Key retired,
                            const PawnAdmission& a,std::vector<Event>& events,const TerrainJoinPermit& permit){
        if(!healthy()||nativeOwnerClaimed||peerOwnerClaimed_||attachedDeparture_||!departures.empty()||
           !session.joinAttachedRemote(session.tick(),&owner,host,retired,a,events,permit))return false;
        discard(retired);discard(a.key);used.clear();return true;
    }
public:
    Coordinator(Session& s,uint64_t e,int64_t first):session(s),epoch(e),firstNative(first){
        if(first<0||first>std::numeric_limits<int32_t>::max()||!s.healthy()||s.tick()!=0||s.members().empty()||s.members().front().epoch!=e)throw std::invalid_argument("domain origin");
    }
    int64_t nextNative()const{return resetContinuationNative<0?firstNative+int64_t(session.tick()):resetContinuationNative+int64_t(session.tick())-1;}
    uint64_t tick()const{return session.tick();}
    int64_t origin()const{return firstNative;}
    bool healthy()const{return !closed&&session.healthy();}
    uint64_t missing()const{return missingCount;}
    const std::vector<UsedInput>& lastUsed()const{return used;}
    bool admissionPending(Key k)const noexcept{return session.admissionPending(k);}
    bool admissionPending()const noexcept{return session.admissionPending();}
    // For future topology/rig owner transitions: no membership boundary may
    // be interleaved with an uninstalled native join or queued retirement.
    bool structuralOccupied()const noexcept{return session.structuralOccupied();}
    bool rigOccupied()const noexcept{return session.rigOccupied();}
    bool attachedOccupied()const noexcept{return session.attachedOccupied();}
    bool attachedPending()const noexcept{return session.attachedPending();}
    bool topologyStable()const noexcept{return healthy()&&!structuralOccupied()&&!admissionPending()&&departures.empty();}
    // Commands are immutable once accepted; same duplicate is idempotent.
    // A conflicting duplicate is rejected without replacing the first command.
    SubmitResult submit(int64_t f,Input in){
        if(nativeOwnerClaimed)return SubmitResult::Unknown;
        return submitOwned(f,in);
    }
private:
    // Only the exact native membership owner may route commands after
    // claiming this coordinator. Existing non-pilot v3 path is unchanged.
    SubmitResult submitOwned(int64_t f,Input in){
        if(!healthy())return SubmitResult::Closed;
        if(attachedPending()&&(in.targetX!=0||in.jump!=0||in.active||in.traversal))return SubmitResult::Invalid;
        if(!member(in.pawn)||admissionPending(in.pawn)||std::find(departures.begin(),departures.end(),in.pawn)!=departures.end())return SubmitResult::Unknown;
        if(!std::isfinite(in.targetX)||std::abs(in.targetX)>1000||!std::isfinite(in.jump)||in.jump<0||in.jump>700)return SubmitResult::Invalid;
        if(f<nextNative())return SubmitResult::Late;
        if(f-nextNative()>FutureWindow)return SubmitResult::Future;
        if(!validTraversalInput(in,session.tick()+1+uint64_t(f-nextNative())))return SubmitResult::Invalid;
        auto& v=inbox[f];auto it=std::find_if(v.begin(),v.end(),[&](auto& x){return x.pawn==in.pawn;});
        if(it!=v.end())return *it==in?SubmitResult::Duplicate:SubmitResult::Conflict;
        v.push_back(in);return SubmitResult::Accepted;
    }
public:
    bool queueRetire(Key k){
        if(!healthy()||structuralOccupied()||!member(k)||(admissionPending()&&!admissionPending(k)))return false;
        if(std::find(departures.begin(),departures.end(),k)!=departures.end())return true;
        if(departures.size()+1>=session.members().size())return false;
        departures.push_back(k);return true;
    }
    // Authorized admission at a completed boundary. Call only from the
    // domain owner, with actual validated source pose/identity. History is rebased.
    bool join(const PawnAdmission& a,std::vector<Event>& events,const TerrainJoinPermit* permit=nullptr){
        if(!topologyStable()||!session.join(session.tick(),a,events,permit))return false;
        used.clear();return true;
    }
    // The global NP service calls this once per fixed output frame AFTER
    // Mover submission, even when zero pawn callbacks occurred. Neutral is
    // the explicit missing-command policy (no stale jump / unbounded hold).
    // No implicit skip/catch-up; duplicate or discontinuous clock is rejected.
    bool advance(int64_t native,std::vector<Event>& lifecycleEvents,
                 std::vector<DriveSample>* samples=nullptr,std::vector<PairSample>* probes=nullptr){
        return advanceFrame(native,lifecycleEvents,samples,probes,nullptr);
    }
    // Ordinary capsule stance only; structural owners retain their own paths.
    bool advanceWithStance(int64_t native,std::vector<Event>& lifecycleEvents,
                           const std::vector<Command>& stance,std::vector<DriveSample>* samples,
                           std::vector<PairSample>* probes){
        if(!topologyStable()||nativeOwnerClaimed||peerOwnerClaimed_||jointRuntimeClaimed_||
           !std::all_of(stance.begin(),stance.end(),[&](const auto& c){
               return c.type==Command::ResizePawnCapsule&&member(c.key);
           }))return false;
        return advanceFrame(native,lifecycleEvents,samples,probes,nullptr,&stance);
    }
private:
    bool advanceFrame(int64_t native,std::vector<Event>& lifecycleEvents,
                      std::vector<DriveSample>* samples,std::vector<PairSample>* probes,
                      const p3::RigBoundary* owner,const std::vector<Command>* stance=nullptr){
        if(!healthy()||!session.permitsFrame(owner)||native!=nextNative()||
           (structuralOccupied()&&!departures.empty()&&!attachedDeparture_))return false;
        if(attachedDeparture_&&(departures.size()!=1||departures.front()!=attachedDeparture_->remote))return false;
        if(!departures.empty()){
            if(attachedDeparture_){
                const auto& d=*attachedDeparture_;
                if(owner||!d.owner||d.frame!=session.tick()||d.revision!=session.rev()||
                   !session.retireAttachedRemote(session.tick(),d.owner,d.host,d.remote,departures,lifecycleEvents,d.pendingOnly))return false;
            }else if(!session.retire(session.tick(),departures,lifecycleEvents))return false;
            for(auto k:departures)discard(k);
            if(probes)std::erase_if(*probes,[&](auto& p){return std::find(departures.begin(),departures.end(),p.a)!=departures.end()||std::find(departures.begin(),departures.end(),p.b)!=departures.end();});
            departures.clear();attachedDeparture_.reset();
        }
        Frame f{epoch,session.tick()+1,session.rev()};
        if(stance)f.mutations=*stance;
        std::vector<UsedInput> nextUsed;
        const auto it=inbox.find(native);
        for(auto k:session.members()){
            Input in{k,0,0,false};bool absent=true;
            if(it!=inbox.end()){
                auto v=std::find_if(it->second.begin(),it->second.end(),[&](auto& x){return x.pawn==k;});
                if(v!=it->second.end()){in=*v;absent=false;}
            }
            // The common authority clock cannot deadlock the world when an
            // active pawn misses an accepted traversal interval. Journal a
            // neutral terminal frame; never reuse yesterday's support motor.
            auto previous=session.world.traversalAction(k);
            if(previous&&previous->ticket.active&&!in.traversal){
                in.targetX=0;in.jump=0;in.active=false;
                auto applied=in;
                applied.traversal=abortTraversal(*previous,f.tick);
                f.inputs.push_back(std::move(applied));
                // No fabricated remote input/command timestamp; the completed
                // action is captured separately by AuthorityReceipt.
            }else f.inputs.push_back(in);
            nextUsed.push_back({in,absent?-1:native,absent});
        }
        if(!session.advanceFrame(std::move(f),samples,probes,owner))return false;
        inbox.erase(native);used=std::move(nextUsed);
        for(auto& u:used)missingCount+=u.missing;
        return true;
    }
public:
    bool seal(std::vector<Event>& events){
        if(!healthy()||!session.seal(session.tick(),events))return false;
        closeSealed();return true;
    }
private:
    // JointRuntime is the existing friend/owner. No public occupied-clock
    // reset escape hatch and no release of its terminal epoch claim.
    bool sealAttachedForReset(const terrain::JointRuntime* owner,std::vector<Event>& events){
        if(!healthy()||!jointRuntimeClaimed_||nativeOwnerClaimed||peerOwnerClaimed_||
           admissionPending()||attachedDeparture_||!departures.empty()||
           !session.sealAttachedForReset(owner,session.tick(),events))return false;
        closeSealed();return true;
    }
    // Only the occupied Attached owner can bridge the one frozen bootstrap tick.
    // The logical origin remains immutable; no skipped logical ticks or old commands.
    bool resumeAttachedReset(const terrain::JointRuntime* owner,uint64_t e,int64_t origin,int64_t physical){
        if(!owner||!healthy()||epoch!=e||firstNative!=origin||session.tick()!=1||resetContinuationNative>=0||
           physical<=nextNative()||physical>=std::numeric_limits<int32_t>::max()||!jointRuntimeClaimed_||
           !session.attachedOccupied()||session.rigOccupation_->attachedOwner!=owner||admissionPending()||
           attachedDeparture_||!departures.empty()||!inbox.empty())return false;
        resetContinuationNative=physical;return true;
    }
    void closeSealed(){inbox.clear();departures.clear();attachedDeparture_.reset();used.clear();closed=true;}
};
}
