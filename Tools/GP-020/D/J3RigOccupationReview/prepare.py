# CP73: exact disposable review overlay, never import to production.
from pathlib import Path
import subprocess
import sys
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D")
rig=Path(sys.argv[1]) / base
def pin(p,expected):
    got=subprocess.check_output(["git","hash-object",str(p)],text=True).strip()
    if got!=expected: raise SystemExit(f"preimage {p}: {got} != {expected}")
def rep(s,old,new,n=1):
    if s.count(old)!=n: raise SystemExit(f"unexpected anchor count {s.count(old)} != {n}: {old[:120]}")
    return s.replace(old,new)
def read(rel,sha):
    p=base/rel;pin(p,sha);return p,p.read_text(encoding="utf-8")
def save(p,s):p.write_bytes(s.encode("utf-8"))
def imported(rel,sha,old=None):
    if old:pin(base/rel,old)
    elif (base/rel).exists():raise SystemExit(f"expected absent: {rel}")
    p=rig/rel;pin(p,sha);return base/rel,p.read_text(encoding="utf-8")

p,s=read("GP020D32/Session32.h","f4d49f3dd08501150346b464e72cfcd4a1653a0c")
s=rep(s,"    uint64_t confirmed=0;bool failed=false,sealed=false;size_t maxFrames=120;", """    uint64_t confirmed=0;bool failed=false,sealed=false;size_t maxFrames=120;
    // One structural occupation, inside the existing Session, not a second
    // roster or world. Only RigBoundary publishes/clears at successful CAS.
    struct RigOccupation {
        const p3::RigBoundary* owner=nullptr;
        uint64_t player=0,generation=0,sequence=0;
        std::array<Key,3> links{};
        std::array<Key,2> joints{};
        bool limited=false;
    };
    std::optional<RigOccupation> rigOccupation_;
    bool permitsFrame(const p3::RigBoundary* owner)const noexcept{
        if(!rigOccupation_)return owner==nullptr;
        if(!rigOccupation_->owner)return false;
        return owner?owner==rigOccupation_->owner:!rigOccupation_->limited;
    }""")
s=rep(s,"    bool advance(Frame f,std::vector<DriveSample>* samples=nullptr,std::vector<PairSample>* probes=nullptr){\n        if(!healthy()||f.tick!=world.tick()+1)return false;", """    bool structuralOccupied()const noexcept{return rigOccupation_.has_value();}
    bool limitedRig()const noexcept{return rigOccupation_&&rigOccupation_->limited;}
    bool advance(Frame f,std::vector<DriveSample>* samples=nullptr,std::vector<PairSample>* probes=nullptr){
        return advanceFrame(std::move(f),samples,probes,nullptr);
    }
private:
    bool advanceFrame(Frame f,std::vector<DriveSample>* samples,std::vector<PairSample>* probes,
                      const p3::RigBoundary* owner){
        if(!healthy()||!permitsFrame(owner)||(rigOccupation_&&!f.mutations.empty())||
           f.tick!=world.tick()+1)return false;""")
s=rep(s,"    // Authority-only bounded correction", "public:\n    // Authority-only bounded correction")
s=rep(s,"if(!healthy()||tick<=confirmed", "if(!healthy()||limitedRig()||tick<=confirmed")
s=rep(s,'    std::vector<Event> confirm(uint64_t t){if(sealed||t<confirmed||t>world.tick())throw std::invalid_argument("confirm");auto e=world.confirm(t);confirmed=t;return e;}', '''    std::vector<Event> confirm(uint64_t t){return confirmFrame(t,nullptr);}
private:
    std::vector<Event> confirmFrame(uint64_t t,const p3::RigBoundary* owner){
        if(!permitsFrame(owner)||sealed||t<confirmed||t>world.tick())throw std::invalid_argument("confirm");
        auto e=world.confirm(t);confirmed=t;return e;
    }
public:''')
s=rep(s,"if(!healthy()||at!=world.tick()||keys.empty()", "if(!healthy()||structuralOccupied()||at!=world.tick()||keys.empty()")
s=rep(s,"if(!healthy()||admissionPending()||at!=world.tick()", "if(!healthy()||structuralOccupied()||admissionPending()||at!=world.tick()")
s=rep(s,"if(!healthy()||at!=world.tick())return false;\n        events=confirm(at);","if(!healthy()||structuralOccupied()||at!=world.tick())return false;\n        events=confirm(at);")
save(p,s)

p,s=read("GP020D32/Coordinator32.h","edafc52a26a67973659260b5f16e57c9fd70f700")
s=rep(s,"namespace j3 { template<class Handle> class NativeJoinOwner; }","namespace j3 { class PeerBinding; template<class Handle> class NativeJoinOwner; }")
s=rep(s,"    friend class terrain::j3::JoinAdmission;","    friend class terrain::j3::JoinAdmission;\n    friend class terrain::j3::PeerBinding;")
s=rep(s,"    bool closed=false,nativeOwnerClaimed=false;","""    bool closed=false,nativeOwnerClaimed=false;
    // Epoch claim mirrors the existing PeerBinding owner lifetime. Never
    // release this claim to admit an incompatible offline rig.
    bool peerOwnerClaimed_=false;
    bool rigBoundaryStable(const p3::RigBoundary* actor)const noexcept{
        return healthy()&&!nativeOwnerClaimed&&!peerOwnerClaimed_&&!admissionPending()&&departures.empty()&&
               (!session.rigOccupation_||session.rigOccupation_->owner==actor);
    }""")
s=rep(s,"    bool topologyStable()const noexcept{return healthy()&&!admissionPending()&&departures.empty();}", """    bool structuralOccupied()const noexcept{return session.structuralOccupied();}
    bool topologyStable()const noexcept{return healthy()&&!structuralOccupied()&&!admissionPending()&&departures.empty();}""")
s=rep(s,"if(!healthy()||!member(k)||(admissionPending()&&!admissionPending(k)))return false;", "if(!healthy()||structuralOccupied()||!member(k)||(admissionPending()&&!admissionPending(k)))return false;")
s=rep(s,"        if(!healthy()||native!=nextNative())return false;\n        if(!departures.empty()){", """        return advanceFrame(native,lifecycleEvents,samples,probes,nullptr);
    }
private:
    bool advanceFrame(int64_t native,std::vector<Event>& lifecycleEvents,
                      std::vector<DriveSample>* samples,std::vector<PairSample>* probes,
                      const p3::RigBoundary* owner){
        if(!healthy()||!session.permitsFrame(owner)||native!=nextNative()||
           (structuralOccupied()&&!departures.empty()))return false;
        if(!departures.empty()){""")
s=rep(s,"if(!session.advance(std::move(f),samples,probes))return false;", "if(!session.advanceFrame(std::move(f),samples,probes,owner))return false;")
s=rep(s,"    bool seal(std::vector<Event>& events){","public:\n    bool seal(std::vector<Event>& events){")
save(p,s)

# Exact eligible RIG delta only, not experimental get-up or whole branch.
p,s=imported("GP020P3/ActiveRig32.h","db6b64597f490942ee34d1a02d06ae432e3bbdaf");save(p,s)
p,s=imported("GP020P3/RigPlan32.h","aed7916657004922bf169b2dd31f9f17dae76ea5","79efe4cc9bd055f03974dab2c6b520665c8b64bc");save(p,s)
p,s=imported("GP020P3/RigBoundary32.h","7facd5fd6399c22b12e1091a508d0790c1bb3c3e","11f7a03bb09b0d73c9bb0a4ca1be5a7c504f7597")
s=rep(s,"if(!clock.healthy()||!clock.departures.empty()||w.history.empty()||w.history.back().frame!=w.frame||","if(!clock.rigBoundaryStable(this)||w.history.empty()||w.history.back().frame!=w.frame||")
s=rep(s,"        if(state.owner==Owner::Capsule)return w.intentFor(state.capsule)&&w.bindingValid(state.capsule)&&","        if(state.owner==Owner::Capsule)return !session.rigOccupation_&&w.intentFor(state.capsule)&&w.bindingValid(state.capsule)&&")
s=rep(s,"        for(auto k:state.links)if(!w.bindingValid(k)||w.intentFor(k))return false;","""        const auto& claim=session.rigOccupation_;
        if(!claim||claim->owner!=this||claim->player!=state.stamp.player||
           claim->generation!=state.stamp.pawnGeneration||claim->sequence!=state.stamp.sequence||
           claim->links!=state.links||claim->joints!=state.joints)return false;
        for(auto k:state.links)if(!w.bindingValid(k)||w.intentFor(k))return false;""")
s=rep(s,"bool publish(State s,std::vector<Key> caps,Key retired,std::vector<Event>& events){","bool publish(State s,std::vector<Key> caps,Key retired,std::vector<Event>& events,bool limited=false){")
s=rep(s,"clock.used.clear();s.high=w.high;s.stamp.tick=w.frame;s.stamp.revision=w.revision;state=s;events.swap(out);","""clock.used.clear();s.high=w.high;s.stamp.tick=w.frame;s.stamp.revision=w.revision;
        // Fixed-size occupation publication is in the existing no-fail
        // barrier, after all fallible snapshot/allocation operations.
        if(s.owner==Owner::Rig)session.rigOccupation_=Session::RigOccupation{this,
            s.stamp.player,s.stamp.pawnGeneration,s.stamp.sequence,s.links,s.joints,limited};
        else session.rigOccupation_.reset();
        state=s;events.swap(out);""")
s=rep(s,"    std::optional<State> member()const{return ready()?std::optional<State>(observed()):std::nullopt;}","""    RigBoundary(const RigBoundary&)=delete;
    RigBoundary& operator=(const RigBoundary&)=delete;
    RigBoundary(RigBoundary&&)=delete;
    RigBoundary& operator=(RigBoundary&&)=delete;
    ~RigBoundary()noexcept{
        // References must outlive the boundary. Destruction with occupied
        // state is terminal, never silent ownership transfer or deletion.
        if(session.rigOccupation_&&session.rigOccupation_->owner==this){
            session.rigOccupation_->owner=nullptr;
            session.failed=true;w.poisoned=true;
        }
    }
    std::optional<State> member()const{return ready()?std::optional<State>(observed()):std::nullopt;}""")
s=rep(s,"if(!publish(p->after,std::move(caps),s->capsule,events))return rollback(*before);","if(!publish(p->after,std::move(caps),s->capsule,events,profile==EntryProfile::StandingFixture))return rollback(*before);")
s=rep(s,"!authority||!s||!parts||s->owner!=Owner::Rig||cmd.completed!=s->stamp||","!authority||!s||!parts||s->owner!=Owner::Rig||!session.limitedRig()||cmd.completed!=s->stamp||")
s=rep(s,"if(!clock.advance(clock.nextNative(),events,nullptr,probes)){","if(!clock.advanceFrame(clock.nextNative(),events,nullptr,probes,this)){")
s=rep(s,"auto confirmed=session.confirm(w.frame);","auto confirmed=session.confirmFrame(w.frame,this);")
s=rep(s,"    bool recoverCapsule(const Stamp& expected", """    // Explicit owner-controlled no-drive tick for the limited offline
    // fixture; the same confirmed barrier, no unjournaled ownerless advance.
    bool advancePassive(const Stamp& expected,bool authority,std::vector<Event>& events){
        auto s=member();
        if(!authority||!s||s->owner!=Owner::Rig||s->stamp!=expected||!session.limitedRig()||
           session.confirmed!=w.frame||w.confirmed!=w.frame)return false;
        try{
            if(!clock.advanceFrame(clock.nextNative(),events,nullptr,nullptr,this)){
                session.failed=true;w.poisoned=true;return false;
            }
            auto confirmed=session.confirmFrame(w.frame,this);
            while(w.history.size()>1){w.bytes-=w.history.front().bytes();w.history.pop_front();}
            std::erase_if(w.history.back().pending,[&](auto e){return e.frame<=w.frame;});
            session.journal.clear();events.swap(confirmed);return true;
        }catch(...){session.failed=true;w.poisoned=true;return false;}
    }
    bool recoverCapsule(const Stamp& expected""")
save(p,s)

# Prohibit unsupported limited rig publication even if a caller fabricates a
# passive-looking registry. Legacy passive receipt remains explicitly scoped.
p,s=read("GP020Topology/AuthorityReceipt32.h","b2204a70a3189b7d838d3bf5875656f33db08266")
s=rep(s,"if(!clock.healthy()||!clock.departures.empty()||w.history.empty()","if(!clock.healthy()||session.limitedRig()||!clock.departures.empty()||w.history.empty()")
save(p,s)

p,s=read("GP020Terrain/J3PeerBinding32.h","ae24c3aef80023b6dbfca301b26d97a572edf9a5")
s=rep(s,"if(!generationLimit_||m.remote().generation>generationLimit_", "if(clock_.structuralOccupied()||clock_.peerOwnerClaimed_||!generationLimit_||m.remote().generation>generationLimit_")
s=rep(s,"        runtime_.peerBindingClaimed_=true;","        runtime_.peerBindingClaimed_=true;clock_.peerOwnerClaimed_=true;")
s=rep(s,"if(!runtimeValid()||membership_.phase()!=MembershipPhase::HostOnly||active_||pending_||","if(!runtimeValid()||clock_.structuralOccupied()||membership_.phase()!=MembershipPhase::HostOnly||active_||pending_||")
s=rep(s,"if(!runtimeValid()||membership_.phase()!=MembershipPhase::HostOnly||!pendingLive(now)||pending_->native||","if(!runtimeValid()||clock_.structuralOccupied()||membership_.phase()!=MembershipPhase::HostOnly||!pendingLive(now)||pending_->native||")
save(p,s)

p,s=read("GP020Terrain/J3NativeJoinOwner32.h","9e6ff8f969b5f6aba4b1afde713b3b93d3481793")
s=rep(s,"if(removal_.nativeOwnerClaimed_||clock_.nativeOwnerClaimed||!clock_.inbox.empty())","if(clock_.structuralOccupied()||clock_.peerOwnerClaimed_||removal_.nativeOwnerClaimed_||clock_.nativeOwnerClaimed||!clock_.inbox.empty())")
s=rep(s,"if(capabilityClaimed_)return {};\n        directPolicyUsed_=true;","if(capabilityClaimed_||clock_.structuralOccupied())return {};\n        directPolicyUsed_=true;")
s=rep(s,"if(!hostMatches(actualHost))return {};\n        auto id=registry_.reserve(proof);","if(!hostMatches(actualHost)||clock_.structuralOccupied())return {};\n        auto id=registry_.reserve(proof);")
s=rep(s,"if(!hostMatches(actualHost)||!remote_||remote_->id!=id||!binding_->pendingFor(id))return JoinResult::Rejected;","if(!hostMatches(actualHost)||clock_.structuralOccupied()||!remote_||remote_->id!=id||!binding_->pendingFor(id))return JoinResult::Rejected;")
save(p,s)

p,s=read("GP020Terrain/J3Membership32.h","39f022bdce82f140bdbc54cc6bfeb4795d45c409")
s=rep(s,"if(!runtime.ownsClock(clock)||!isRemote(player,generation,key))return false;","if(!runtime.ownsClock(clock)||clock.structuralOccupied()||!isRemote(player,generation,key))return false;")
save(p,s)

p,s=read("GP020Terrain/J3JoinAdmission32.h","d733f09a41adea4a3d9b16cbc583576fca5a2198")
s=rep(s,"if(m.phase_!=MembershipPhase::Joining||!m.joining_||!runtime.ownsClock(clock))return false;","if(m.phase_!=MembershipPhase::Joining||!m.joining_||!runtime.ownsClock(clock)||clock.structuralOccupied())return false;")
save(p,s)

p,s=read("GP020Terrain/JointRuntime32.h","7f97d2bddae5d247cd6103cf90c1532acd2702f0")
s=rep(s,"if(!healthy()||!bundle())return false;\n        if(!request_)return true;","if(!healthy()||!bundle()||!clock_||clock_->structuralOccupied())return false;\n        if(!request_)return true;")
s=rep(s,"if(clock_->admissionPending())return {j::Code::Busy,{}};","if(clock_->admissionPending()||clock_->structuralOccupied())return {j::Code::Busy,{}};")
save(p,s)

p,s=read("GP020Terrain/TerrainBoundary32.h","e789210f2b754d761ef42f6610469de4866b68f6")
s=rep(s,"if(!ready()||!next||!job||job<=generation", "if(clock.structuralOccupied()||!ready()||!next||!job||job<=generation")
save(p,s)

# JointBoundary owns existing CAS. Guard its existing ready check, while
# read-only committed feature and occupancy access stays available.
p,s=read("GP020Terrain/JointBoundary32.h","7e44c95e45aabc19f8e9c6e3db4c63e32cdbcea7")
s=rep(s,"return !closed&&!staging&&clock.healthy()&&w.frame!=UINT64_MAX", "return !closed&&!staging&&clock.healthy()&&!clock.structuralOccupied()&&w.frame!=UINT64_MAX")
save(p,s)
print("CP73_EXACT_RIG_OCCUPATION_OVERLAY_READY")
