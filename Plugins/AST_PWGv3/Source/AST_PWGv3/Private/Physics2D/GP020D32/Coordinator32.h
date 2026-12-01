// GP-020 P1: one rational 60 Hz domain, independent of pawn callback count/order.
// Native frame numbers are NP output frames, not wall time or truncated StepMS.
#pragma once
#include "Session32.h"
#include <map>
#include <optional>
namespace d32 {
enum class SubmitResult {Accepted,Duplicate,Conflict,Late,Future,Unknown,Invalid,Closed};
struct UsedInput{Input input{};int64_t nativeFrame=-1;bool missing=true;};
namespace p3 { class RigBoundary; }
namespace terrain { class Boundary; class JointBoundary; namespace j3 { template<class Handle> class NativeJoinOwner; } }
namespace topology { class AuthorityReceipt; }
class Coordinator {
    friend class topology::AuthorityReceipt;
    friend class terrain::j3::JoinAdmission;
    template<class Handle> friend class terrain::j3::NativeJoinOwner;
    friend class terrain::JointBoundary;
    friend class terrain::Boundary; // isolated GP030 consumer candidate
    friend class p3::RigBoundary; // offline same-world boundary candidate
    Session& session;
    const uint64_t epoch;
    const int64_t firstNative;
    static constexpr int64_t FutureWindow=2;
    std::map<int64_t,std::vector<Input>> inbox;
    std::vector<Key> departures;
    std::vector<UsedInput> used;
    uint64_t missingCount=0;
    bool closed=false,nativeOwnerClaimed=false;
    bool member(Key k)const{return std::find(session.members().begin(),session.members().end(),k)!=session.members().end();}
    bool activateJoined(Key k){
        return healthy()&&member(k)&&departures.empty()&&session.activateJoined(k);
    }
    void discard(Key k){for(auto& [f,inputs]:inbox)std::erase_if(inputs,[&](auto& i){return i.pawn==k;});}
public:
    Coordinator(Session& s,uint64_t e,int64_t first):session(s),epoch(e),firstNative(first){
        if(first<0||first>std::numeric_limits<int32_t>::max()||!s.healthy()||s.tick()!=0||s.members().empty()||s.members().front().epoch!=e)throw std::invalid_argument("domain origin");
    }
    int64_t nextNative()const{return firstNative+int64_t(session.tick());}
    uint64_t tick()const{return session.tick();}
    int64_t origin()const{return firstNative;}
    bool healthy()const{return !closed&&session.healthy();}
    uint64_t missing()const{return missingCount;}
    const std::vector<UsedInput>& lastUsed()const{return used;}
    bool admissionPending(Key k)const noexcept{return session.admissionPending(k);}
    bool admissionPending()const noexcept{return session.admissionPending();}
    // For future topology/rig owner transitions: no membership boundary may
    // be interleaved with an uninstalled native join or queued retirement.
    bool topologyStable()const noexcept{return healthy()&&!admissionPending()&&departures.empty();}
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
        if(!member(in.pawn)||admissionPending(in.pawn)||std::find(departures.begin(),departures.end(),in.pawn)!=departures.end())return SubmitResult::Unknown;
        if(!std::isfinite(in.targetX)||std::abs(in.targetX)>1000||!std::isfinite(in.jump)||in.jump<0||in.jump>700)return SubmitResult::Invalid;
        if(f<nextNative())return SubmitResult::Late;
        if(f-nextNative()>FutureWindow)return SubmitResult::Future;
        auto& v=inbox[f];auto it=std::find_if(v.begin(),v.end(),[&](auto& x){return x.pawn==in.pawn;});
        if(it!=v.end())return *it==in?SubmitResult::Duplicate:SubmitResult::Conflict;
        v.push_back(in);return SubmitResult::Accepted;
    }
public:
    bool queueRetire(Key k){
        if(!healthy()||!member(k)||(admissionPending()&&!admissionPending(k)))return false;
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
        if(!healthy()||native!=nextNative())return false;
        if(!departures.empty()){
            if(!session.retire(session.tick(),departures,lifecycleEvents))return false;
            for(auto k:departures)discard(k);
            if(probes)std::erase_if(*probes,[&](auto& p){return std::find(departures.begin(),departures.end(),p.a)!=departures.end()||std::find(departures.begin(),departures.end(),p.b)!=departures.end();});
            departures.clear();
        }
        Frame f{epoch,session.tick()+1,session.rev()};
        std::vector<UsedInput> nextUsed;
        const auto it=inbox.find(native);
        for(auto k:session.members()){
            Input in{k,0,0,false};bool absent=true;
            if(it!=inbox.end()){
                auto v=std::find_if(it->second.begin(),it->second.end(),[&](auto& x){return x.pawn==k;});
                if(v!=it->second.end()){in=*v;absent=false;}
            }
            f.inputs.push_back(in);nextUsed.push_back({in,absent?-1:native,absent});
        }
        if(!session.advance(std::move(f),samples,probes))return false;
        inbox.erase(native);used=std::move(nextUsed);
        for(auto& u:used)missingCount+=u.missing;
        return true;
    }
    bool seal(std::vector<Event>& events){
        if(!healthy()||!session.seal(session.tick(),events))return false;
        inbox.clear();departures.clear();used.clear();closed=true;return true;
    }
};
}
