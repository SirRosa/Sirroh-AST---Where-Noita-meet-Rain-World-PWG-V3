# CP75: exact composition of CP72/74 and CP73, disposable CI only.
from pathlib import Path
import subprocess,sys
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D")
tools=Path("Tools/GP-020/D")
out=Path(sys.argv[1]);h=Path(sys.argv[2]);rig=Path(sys.argv[3])
def pin(p,expected):
    got=subprocess.check_output(["git","hash-object",str(p)],text=True).strip()
    if got!=expected:raise SystemExit(f"pin mismatch {p}: {got} != {expected}")
def rep(s,old,new,n=1):
    if s.count(old)!=n:raise SystemExit(f"anchor count {s.count(old)} != {n}: {old[:130]}")
    return s.replace(old,new)
def read(rel):p=base/rel;return p,p.read_text(encoding="utf-8")
def save(p,s):p.write_bytes(s.encode("utf-8"))
pin(tools/"J3AttachedResidentReview/prepare.py","1284eca4ae1f530296947789de8b7b4700595006")
pin(tools/"J3AttachedResidentReview/review.cpp","998eabcb777321c300a983671a0392891ce73ef9")
pin(tools/"J3RigOccupationReview/prepare.py","8db401c909cf449620480fef9e4e6d3be190450c")
pin(h/"NativeCandidate/Presentation32.h","fe742043f0c6d0b3c0f07b372e44e6ddb7f792a5")
p=base/"GP020Terrain/JointRuntime32.h"
pin(p,"7f97d2bddae5d247cd6103cf90c1532acd2702f0")
original=p.read_bytes()
subprocess.check_call([sys.executable,str(tools/"J3AttachedResidentReview/prepare.py"),str(out),str(h)])
attached=p.read_bytes()
p.write_bytes(original) # only exact shared overlap; CP73 checks original pin
subprocess.check_call([sys.executable,str(tools/"J3RigOccupationReview/prepare.py"),str(rig)])
# Independently verify the CP73 overlapping result is EXACTLY its two
# reviewed substitutions on the common preimage. Reconcile explicitly.
def joint73(s):
    s=rep(s,"if(!healthy()||!bundle())return false;\n        if(!request_)return true;","if(!healthy()||!bundle()||!clock_||clock_->structuralOccupied())return false;\n        if(!request_)return true;")
    return rep(s,"if(clock_->admissionPending())return {j::Code::Busy,{}};","if(clock_->admissionPending()||clock_->structuralOccupied())return {j::Code::Busy,{}};")
if p.read_bytes()!=joint73(original.decode("utf-8")).encode("utf-8"):raise SystemExit("unreviewed JointRuntime overlap")
save(p,joint73(attached.decode("utf-8")))

# One shared structural occupation discriminant. H is fixed roster and
# attached-only. Active rig and H cannot coexist yet. This is intentionally
# a restriction of the offline candidate, not final mixed topology support.
p,s=read("GP020D32/Session32.h")
s=rep(s,"namespace terrain { class Boundary; class JointBoundary; }","namespace terrain { class Boundary; class JointBoundary; class JointRuntime; }")
s=rep(s,"    friend class terrain::JointBoundary;","    friend class terrain::JointBoundary;\n    friend class terrain::JointRuntime;")
s=rep(s,"struct RigOccupation {","struct StructuralOccupation {")
s=rep(s,"        bool limited=false;\n    };","        bool limited=false;\n        const terrain::JointRuntime* attachedOwner=nullptr;\n    };")
s=rep(s,"std::optional<RigOccupation> rigOccupation_;","std::optional<StructuralOccupation> rigOccupation_;")
s=rep(s,"        if(!rigOccupation_->owner)return false;","        if(rigOccupation_->attachedOwner)return owner==nullptr;\n        if(!rigOccupation_->owner)return false;")
s=rep(s,"    bool limitedRig()const noexcept", "    bool attachedOccupied()const noexcept{return rigOccupation_&&rigOccupation_->attachedOwner;}\n    bool rigOccupied()const noexcept{return rigOccupation_&&!rigOccupation_->attachedOwner;}\n    bool limitedRig()const noexcept")
save(p,s)

p,s=read("GP020D32/Coordinator32.h")
s=rep(s,"namespace terrain { class Boundary; class JointBoundary;","namespace terrain { class Boundary; class JointBoundary; class JointRuntime;")
s=rep(s,"    friend class terrain::JointBoundary;","    friend class terrain::JointBoundary;\n    friend class terrain::JointRuntime;")
s=rep(s,"    bool peerOwnerClaimed_=false;","    bool peerOwnerClaimed_=false;\n    bool jointRuntimeClaimed_=false;")
s=rep(s,"return healthy()&&!nativeOwnerClaimed&&!peerOwnerClaimed_&&!admissionPending()","return healthy()&&!nativeOwnerClaimed&&!peerOwnerClaimed_&&!jointRuntimeClaimed_&&!admissionPending()")
s=rep(s,"    bool structuralOccupied()const noexcept{return session.structuralOccupied();}", """    bool structuralOccupied()const noexcept{return session.structuralOccupied();}
    bool rigOccupied()const noexcept{return session.rigOccupied();}
    bool attachedOccupied()const noexcept{return session.attachedOccupied();}""")
save(p,s)

p,s=read("GP020P3/RigBoundary32.h")
s=rep(s,"Session::RigOccupation{this,","Session::StructuralOccupation{this,")
save(p,s)

p,s=read("GP020Terrain/JointBoundary32.h")
# CP73 had blocked all stepping while occupied. For H, the common clock
# must continue, but ANY geometry commit is unsupported until an exact
# detach/rebind barrier is implemented. Guard before poll/CAS.
s=rep(s,"clock.healthy()&&!clock.structuralOccupied()&&w.frame", "clock.healthy()&&!clock.rigOccupied()&&w.frame")
s=rep(s,"if(!ready()||native!=clock.nextNative())return {j::Code::Invalid};","if(!ready()||native!=clock.nextNative()||(clock.attachedOccupied()&&(candidate||render)))return {j::Code::Invalid};")
save(p,s)

p,s=read("GP020Terrain/JointRuntime32.h")
s=rep(s,"~JointRuntime(){if(request_)try{field_->cancel(*request_);}catch(...){}discard();}", """~JointRuntime(){
        if(clock_&&clock_->session.attachedOccupied()&&clock_->session.rigOccupation_->attachedOwner==this){
            // Runtime is destroyed before its referenced clock/session.
            // Terminal old epoch, never transfer or silently drop physical H.
            clock_->session.rigOccupation_->attachedOwner=nullptr;
            fail();
        }
        if(request_)try{field_->cancel(*request_);}catch(...){}discard();
    }""")
s=rep(s,"if(!initialReady()||clock.tick()!=0)return false;","if(!initialReady()||clock.tick()!=0||clock.jointRuntimeClaimed_||clock.structuralOccupied())return false;")
s=rep(s,"clock_=&clock;return true;","clock_=&clock;clock.jointRuntimeClaimed_=true;return true;")
s=rep(s,"        if(!healthy()||!boundary_)return {j::Code::Poisoned};\n        const bool candidate=", """        if(!healthy()||!boundary_)return {j::Code::Poisoned};
        if(attachedProfile_&&(!clock_->session.attachedOccupied()||
           clock_->session.rigOccupation_->attachedOwner!=this||
           support(attachedProfile_->feature,bundle())!=attachedProfile_->binding.anchorFeature||request_)){
            fail();return {j::Code::Poisoned};
        }
        const bool candidate=""")
s=rep(s,"        if(attachedProfile_||selected!=wire::Profile::Attached||!wire::compatibleProfile(selected,peer)||", """        // One-time startup only, after initial common field commit/display;
        // no adoption during gameplay, pending edit or existing peer owner.
        if(attachedProfile_||!clock_||clock_->tick()!=1||busy()||!interactive()||
           !clock_->topologyStable()||clock_->nativeOwnerClaimed||clock_->peerOwnerClaimed_||
           selected!=wire::Profile::Attached||!wire::compatibleProfile(selected,peer)||""")
s=rep(s,"        attachedProfile_=std::make_shared<const j3::AttachedAdmission>(admitted);return true;", """        try{
            auto next=std::make_shared<const j3::AttachedAdmission>(admitted);
            clock_->session.rigOccupation_=Session::StructuralOccupation{nullptr,0,admitted.binding.generation,
                admitted.group.id,admitted.group.bodies,admitted.group.joints,false,this};
            attachedProfile_=std::move(next);return true;
        }catch(...){return false;}""")
s=rep(s,"        if(!attachedProfile_||selected!=wire::Profile::Attached||!wire::compatibleProfile(selected,peer))return {};", """        if(!attachedProfile_||!clock_||!clock_->session.attachedOccupied()||
           clock_->session.rigOccupation_->attachedOwner!=this||
           selected!=wire::Profile::Attached||!wire::compatibleProfile(selected,peer))return {};""")
save(p,s)

# Consistent immutable H descriptor tolerance with actual B013 H2 projection.
p,s=read("GP020Terrain/J3ClientDomain32.h")
s=rep(s,"        auto near=[](float a,float b){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=.01f;};","        auto near=[](float a,float b){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=.001f;};")
s=rep(s,"    std::array<topology::Joint,2> joints;\n    bool descriptor","    std::array<topology::Joint,2> joints;\n    uint64_t semanticFeature=0; // independently admitted, never wire segment ID\n    bool descriptor")
s=rep(s,"if(!wire::stampValid(p,wire::Profile::Attached)||!topology::valid(s)||","if(!semanticFeature||!wire::stampValid(p,wire::Profile::Attached)||!topology::valid(s)||")
save(p,s)

# Validate actual uniform-box mass properties at authority capture, for H
# only. Legacy capsule/rig numerical policy is not changed.
p,s=read("GP020Topology/AuthorityReceipt32.h")
s=rep(s,"                auto x=body(w,rec);if(!x)return {};s.bodies.push_back(*x);", """                auto x=body(w,rec);if(!x)return {};
                const bool hybrid=std::any_of(registry.groups.begin(),registry.groups.end(),[&](const auto& g){
                    return g.kind==Assembly::HybridPendulum&&std::find(g.bodies.begin(),g.bodies.end(),rec.key)!=g.bodies.end();});
                if(hybrid){
                    const auto center=b2Body_GetLocalCenter(rec.body);
                    if(!zeroVec(center))return {};
                    if(x->shape==Shape::Box){
                        const auto expected=x->mass*(x->half.x*x->half.x+x->half.z*x->half.z)/30000.f;
                        if(!near(b2Body_GetRotationalInertia(rec.body),expected,.001f))return {};
                    }
                }
                s.bodies.push_back(*x);""")
save(p,s)

# Fixed attached receipt cap fits the EXISTING transport envelope. Explicit
# known profile only, no format change to legacy and no dormant/reconnect
# admission. Existing CutoverReceipt/NP mailbox are reused, not duplicated.
p=base/"GP020Wire/TopologyWire32.h";s=p.read_text(encoding="utf-8")
s=rep(s,"inline constexpr size_t BindingBytes=24,MaxProfilePacket=MaxPacket+BindingBytes;", """inline constexpr size_t BindingBytes=24,MaxProfilePacket=MaxPacket+BindingBytes;
inline constexpr size_t FixedAttachedMax=HeaderBytes+128*SegmentBytes+5*BodyBytes+2*JointBytes+GroupBytes+2*MemberBytes+BindingBytes;
inline size_t profileCap(Profile profile){return profile==Profile::Legacy?MaxPacket:profile==Profile::Attached?FixedAttachedMax:0;}""")
s=rep(s,"p.seed.groups.front().kind!=topology::Assembly::HybridPendulum)return false;", "p.seed.groups.front().kind!=topology::Assembly::HybridPendulum||p.seed.bodies.size()!=5||p.seed.joints.size()!=2||p.seed.members.size()!=2)return false;")
s=rep(s,"w.b.size()>MaxPacket+extra","w.b.size()>profileCap(profile)")
s=rep(s,"b.size()>MaxPacket+extra","b.size()>profileCap(profile)")
save(p,s)

p=base/"GP020Terrain/J3ExactReceipt32.h";pin(p,"32d299d57a8cae3be960e6f242693b0b87352f16");s=p.read_text(encoding="utf-8")
s=rep(s,"    uint64_t frame_=0;","    const wire::Profile profile_;\n    uint64_t frame_=0;")
s=rep(s,"public:\n    // The UE caller","""public:
    explicit ExactReceiptInbox(wire::Profile selected=wire::Profile::Legacy,wire::Profile peer=wire::Profile::Legacy):
        profile_(selected){
        if(!wire::compatibleProfile(selected,peer))throw std::invalid_argument("receipt inbox profile");
    }
    // The UE caller""")
s=rep(s,"predicted.size()>wire::MaxPacket","predicted.size()>wire::profileCap(profile_)")
s=rep(s,"        try{wire::Bytes next(authority.begin(),authority.end());","""        try{
            // Legacy inbox also refuses an attached packet; exact legacy frame
            // comparison is unchanged, and actual local domain rechecks it.
            auto p=wire::decode(authority,profile_);
            if(!p||(profile_==wire::Profile::Attached&&p->seed.frame!=frame))return false;
            wire::Bytes next(authority.begin(),authority.end());""")
save(p,s)

p=base/"GP020Terrain/J3CutoverReceipt32.h";pin(p,"74a49f121d1135d9d2a2a9eeb52f74be0d5e079f");s=p.read_text(encoding="utf-8")
s=rep(s,"class CutoverReceipt final {","static_assert(wire::FixedAttachedMax<=CutoverReceiptMax);\nclass CutoverReceipt final {")
s=rep(s,"    const TransferId channel_;","    const TransferId channel_;\n    const wire::Profile profile_;\n    const std::shared_ptr<const AttachedAdmission> attached_;")
s=rep(s,"    explicit CutoverReceipt(TransferId channel):channel_(channel){}", """    explicit CutoverReceipt(TransferId channel,std::shared_ptr<const AttachedAdmission> attached={},
                            wire::Profile selected=wire::Profile::Legacy,wire::Profile peer=wire::Profile::Legacy):
        channel_(channel),profile_(selected),attached_(attached?std::make_shared<const AttachedAdmission>(*attached):nullptr){
        if(!wire::compatibleProfile(selected,peer)||bool(attached_)!=(selected==wire::Profile::Attached))
            throw std::invalid_argument("cutover receipt profile");
    }""")
s=rep(s,"auto p=wire::decode(receipt);","auto p=wire::decode(receipt,profile_);")
s=rep(s,"!matchesRoster(p->seed,roster,h.id.player)||","!(attached_?attached_->descriptor(*p,roster,h.id.player):matchesRoster(p->seed,roster,h.id.player))||")
save(p,s)
print("CP75_EXACT_COMPOSED_OVERLAY_READY")
