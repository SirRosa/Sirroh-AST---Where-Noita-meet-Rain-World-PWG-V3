# CP77: isolated exact native seam proposal. No live project execution.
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
def read(rel,sha=None):
    p=base/rel
    if sha:pin(p,sha)
    return p,p.read_text(encoding="utf-8")
def save(p,s):p.write_bytes(s.encode("utf-8"))
pin(tools/"J3ComposedReview/prepare.py","851f579936644bd739d59f1ef7502ecb93913fc0")
subprocess.check_call([sys.executable,str(tools/"J3ComposedReview/prepare.py"),str(out),str(h),str(rig)])
p=base/"GP020Terrain/J3FixedProfile32.h"
if p.exists():raise SystemExit("new profile seam path already exists")
p.write_bytes((tools/"J3NativeProfileReview/FixedProfile32.h").read_bytes())

p,s=read("GP020Terrain/J3ReplicaDomain32.h")
s=rep(s,"    j::Code inspectField(", """    bool matchesCommittedAuthority(const wire::Packet& packet,const Roster& roster)const{
        return healthy()&&closure_&&active_->admits(packet,roster,*closure_);
    }
    j::Code inspectField(""")
# Reject mismatched attached packet before the existing suspend (which
# otherwise closes the current ready field even for a bad first packet).
s=rep(s,"        if(busy())return j::Code::Busy;\n        suspend();","""        if(busy())return j::Code::Busy;
        if(active_->profile()==wire::Profile::Attached){
            try{
                if(!v||!v->bound()||topologyBytes.empty()||topologyBytes.size()>wire::FixedAttachedMax)return j::Code::Invalid;
                auto p=wire::decode(topologyBytes,wire::Profile::Attached);
                auto candidate=GeometryClosure::deriveVerified(v->bound());
                if(!p||!candidate||!active_->admits(*p,roster,*candidate))return j::Code::Stale;
                // Fixed attached geometry only. A different transaction is
                // not authorized even when the wire shape looks plausible.
                if(closure_&&closure_->stamp()!=candidate->stamp())return j::Code::Stale;
            }catch(...){return j::Code::Invalid;}
        }
        suspend();""")
save(p,s)

# Authority-side registry composition is based on the independently
# admitted immutable group, not a received packet or caller-invented keys.
p,s=read("GP020Terrain/JointRuntime32.h")
s=rep(s,"    void stop()noexcept{fail();}", """    wire::Profile selectedProfile()const noexcept{return attachedProfile_?wire::Profile::Attached:wire::Profile::Legacy;}
    std::optional<wire::Packet> captureSelected(topology::Registry base,uint64_t player,const j3::Roster& roster)const{
        if(!attachedProfile_)return capture(std::move(base),player);
        if(base.bodies.size()!=roster.size()||!base.groups.empty()||!base.joints.empty())return {};
        for(const auto& r:roster)
            if(std::count(base.bodies.begin(),base.bodies.end(),r.capsule)!=1)return {};
        const auto& g=attachedProfile_->group;
        base.bodies.insert(base.bodies.end(),g.bodies.begin(),g.bodies.end());
        base.joints.assign(g.joints.begin(),g.joints.end());
        base.groups.push_back(g);
        return captureAttached(std::move(base),player,roster,selectedProfile(),selectedProfile());
    }
    void stop()noexcept{fail();}""")
save(p,s)

# Native UE source proposal. Existing default construction remains legacy;
# selected attached context must come from a future reviewed handshake.
p,s=read("GP020Terrain/J3ReplicaUE.h","69ac76989b2004ba9ceaa7514469b292c2b13a7e")
s=rep(s,'#include "J3CutoverReceipt32.h"','#include "J3CutoverReceipt32.h"\n#include "J3FixedProfile32.h"')
s=rep(s,"    const F::j3wire::Identity Identity;","    const F::j3wire::Identity Identity;\n    const C::FixedProfile Contract;")
s=rep(s,"uint16_t Bottom,uint16_t Thickness,uint16_t Half,bool FaultInitial=false,bool FaultDelta=false):\n        Channel(ChannelId),Identity(std::move(Id)),Assembly(ChannelId),Cutover(ChannelId),bFaultInitial(FaultInitial),bFaultDelta(FaultDelta){", """uint16_t Bottom,uint16_t Thickness,uint16_t Half,bool FaultInitial=false,bool FaultDelta=false,
             std::shared_ptr<const C::AttachedAdmission> Attached={},d32::wire::Profile Selected=d32::wire::Profile::Legacy,
             d32::wire::Profile Peer=d32::wire::Profile::Legacy):
        Channel(ChannelId),Identity(std::move(Id)),Contract(ChannelId,std::move(Attached),Selected,Peer),Assembly(ChannelId),
        Cutover(ChannelId,Contract.attached(),Selected,Peer),bFaultInitial(FaultInitial),bFaultDelta(FaultDelta){""")
s=rep(s,"Channel.player,std::move(Renderer),false,true);","Channel.player,std::move(Renderer),false,true,Contract.attached(),Contract.profile(),Contract.profile());")
s=rep(s,"    void CloseMembership()noexcept{Close();}","    const C::FixedProfile& ProfileContract()const noexcept{return Contract;}\n    void CloseMembership()noexcept{Close();}")
s=rep(s,"        auto p=d32::wire::decode(Bytes);\n        if(!p||p->geometry.world!=Channel.world||p->geometry.fieldEpoch!=Channel.fieldEpoch||\n           p->seed.epoch!=Channel.domainEpoch||!C::matchesRoster(p->seed,Roster,Channel.player))return false;", """        auto p=Contract.decode(Bytes,Roster);
        if(!p)return false;
        if(Contract.attached()&&Bound()&&!Domain->matchesCommittedAuthority(*p,Roster))return false;""")
s=rep(s,"        if(admission==Admit::New){\n            if(Header.index!=0||!Recovery.start(Header.id.serial))return S::Rejected;", """        if(admission==Admit::New){
            if(Contract.attached()&&!Contract.acceptsFirst(Header,Receipt,Roster))return S::Conflict;
            if(Header.index!=0||!Recovery.start(Header.id.serial))return S::Rejected;""")
s=rep(s,"auto p=d32::wire::decode(Bytes);","auto p=Contract.decode(Bytes,Roster);",2)
save(p,s)

# Authority wrapper has no actual profile negotiation in the present RPC.
# Refuse attached explicitly BEFORE ClientJ3Admission (no invented handshake).
# A future exact reviewed admission/ready contract must replace that refusal.
p,s=read("GP020Terrain/J3AuthorityUE.h","e42644fd5960fa69549aec3d0f7b1e304d5dac8b")
s=rep(s,'#include "J3CutoverReceipt32.h"','#include "J3CutoverReceipt32.h"\n#include "J3FixedProfile32.h"')
s=rep(s,"    const FPWGv3J3Admission Admission;","    const FPWGv3J3Admission Admission;\n    const d32::wire::Profile Profile;")
s=rep(s,"FAuthorityPeer(APWGv3SandboxController& PC,FPWGv3J3Admission A):Admission(std::move(A)),Owner(&PC),NativeOwner(ObserveNativePossession(PC)){", """FAuthorityPeer(APWGv3SandboxController& PC,FPWGv3J3Admission A,d32::wire::Profile Selected=d32::wire::Profile::Legacy):
        Admission(std::move(A)),Profile(Selected),Owner(&PC),NativeOwner(ObserveNativePossession(PC)){""")
s=rep(s,"if(!Admission.Valid()||!Owns(PC))","if(Profile!=d32::wire::Profile::Legacy||!Admission.Valid()||!Owns(PC))")
s=rep(s,"auto topology=d32::wire::encode(*receipt);","auto topology=d32::wire::encode(*receipt,Profile);")
save(p,s)

# Existing native client constructor accepts explicit independent owner
# context, but no current caller selects attached. All old calls stay v3.
p,s=read("GP020D32/Runtime32.inl","d70d69b29695a727428433d492af2f8382b142f2")
s=rep(s,"TSharedPtr<d32::terrain::j3::ExactReceiptInbox> ExactInbox=MakeShared<d32::terrain::j3::ExactReceiptInbox>();","TSharedPtr<d32::terrain::j3::ExactReceiptInbox> ExactInbox;")
s=rep(s,"FPWGv3J3Client(APWGv3DynamicPlayground& World,APWGv3SandboxController& PC,FPWGv3J3Admission A):","""FPWGv3J3Client(APWGv3DynamicPlayground& World,APWGv3SandboxController& PC,FPWGv3J3Admission A,
                  std::shared_ptr<const d32::terrain::j3::AttachedAdmission> Attached={},
                  d32::wire::Profile Selected=d32::wire::Profile::Legacy,d32::wire::Profile Peer=d32::wire::Profile::Legacy):""")
s=rep(s,'FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3FaultDeltaPart")));','FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3FaultDeltaPart")),std::move(Attached),Selected,Peer);\n        ExactInbox=MakeShared<d32::terrain::j3::ExactReceiptInbox>(Selected,Peer);')
s=rep(s,"M.GetOwner()!=LocalPawn.Get()||Prior.ProtocolVersion!=3||","M.GetOwner()!=LocalPawn.Get()||Prior.ProtocolVersion!=Replica->ProfileContract().protocol()||")
s=rep(s,"        const auto Packet=d32::wire::decode(bytes);if(!Packet)return Result::Rejected;", """        const auto Packet=Replica->ProfileContract().decodeNP(bytes,Prior.ProtocolVersion,
            {Prior.Epoch,Prior.Frame,Prior.Revision,Prior.GeometryRevision,Prior.NativeOrigin,Prior.OwnId,Prior.bAuthorityBundle},*roster);
        if(!Packet)return Result::Rejected;""")
s=rep(s,"const auto Encoded=d32::wire::encode({Packet->geometry,*Next});","const auto Encoded=Replica->ProfileContract().prediction(*Packet,*Next,*roster);")
# Authority remains legacy only until pre-start actual negotiation. No
# MakeSeed/StepDomain publication of an unnegotiated attached owner.
s=rep(s,"    bool JointInteractive()const{\n        if(!Joint||!Joint->interactive())return false;","""    bool JointInteractive()const{
        if(!Joint||!Joint->interactive()||Joint->selectedProfile()!=d32::wire::Profile::Legacy)return false;""")
s=rep(s,"        if(Joint&&bJ3){\n            auto R=AuthorityRegistry();if(!R)return false;","""        if(Joint&&bJ3){
            if(Joint->selectedProfile()!=d32::wire::Profile::Legacy)return false;
            auto R=AuthorityRegistry();if(!R)return false;""")
save(p,s)

# NP syntactic outer version and bounded serialization. The number 5 is
# provisional and only used on the disposable review. This code never
# admits a native owner from packet contents or the outer protocol field.
p,s=read("PWGv3PlanarMode.cpp","bac2dd20bb26f7f22ee50de1566bd4a345a12541")
s=rep(s,'#include "Physics2D/GP020Terrain/J3ExactReceipt32.h"','#include "Physics2D/GP020Terrain/J3ExactReceipt32.h"\n#include "Physics2D/GP020Terrain/J3FixedProfile32.h"')
s=rep(s,"    if(ProtocolVersion==3){\n        if(!APWGv3DynamicPlayground::J3Requested()", """    if(const auto Profile=d32::terrain::j3::npProfile(ProtocolVersion)){
        if(!APWGv3DynamicPlayground::J3Requested()""")
s=rep(s,"size_t(J3Topology.Num())>d32::wire::MaxPacket","size_t(J3Topology.Num())>d32::wire::profileCap(*Profile)")
start="        auto p=d32::wire::decode(std::span<const uint8_t>(J3Topology.GetData(),size_t(J3Topology.Num())));"
end="        });\n    }\n#endif\n    if(!J3Topology.IsEmpty())return false;"
if s.count(start)!=1 or s.count(end)!=1:raise SystemExit("valid block anchor")
i=s.index(start);k=s.index(end,i)
s=s[:i]+"""        return d32::terrain::j3::npSyntax(std::span<const uint8_t>(J3Topology.GetData(),size_t(J3Topology.Num())),ProtocolVersion,
            {Epoch,Frame,Revision,GeometryRevision,NativeOrigin,OwnId,bAuthorityBundle});
    }
#endif
    if(!J3Topology.IsEmpty())return false;"""+s[k+len(end):]
s=rep(s,"if(ProtocolVersion!=2&&ProtocolVersion!=3){","if(ProtocolVersion!=2&&ProtocolVersion!=3&&ProtocolVersion!=5){")
s=rep(s,"    if(ProtocolVersion==3){\n#if PWGV3_WITH_BOX2D32","""    if(ProtocolVersion==3||ProtocolVersion==5){
#if PWGV3_WITH_BOX2D32
        const auto Profile=d32::terrain::j3::npProfile(ProtocolVersion);
        if(!Profile){bOutSuccess=false;return false;}""")
s=rep(s,"Bytes>d32::wire::MaxPacket","Bytes>d32::wire::profileCap(*Profile)")
s=rep(s,"if(ProtocolVersion==3||A.ProtocolVersion==3){","if(ProtocolVersion==3||ProtocolVersion==5||A.ProtocolVersion==3||A.ProtocolVersion==5){")
s=rep(s,"if(A.ProtocolVersion==3&&A.bAuthorityBundle","if((A.ProtocolVersion==3||A.ProtocolVersion==5)&&A.bAuthorityBundle")
s=rep(s,"const bool bEligible=ProtocolVersion==3&&A.ProtocolVersion==3&&!bAuthorityBundle&&A.bAuthorityBundle;","const bool bEligible=(ProtocolVersion==3||ProtocolVersion==5)&&ProtocolVersion==A.ProtocolVersion&&!bAuthorityBundle&&A.bAuthorityBundle;")
s=rep(s,"(D32Prior&&D32Prior->ProtocolVersion!=3)||","(D32Prior&&D32Prior->ProtocolVersion!=3&&D32Prior->ProtocolVersion!=5)||")
save(p,s)
p,s=read("PWGv3DynamicPlayground.cpp","9bb28666a4f64811899b3a8f419e7be5d30ee2fa")
s=rep(s,"if(Prior.ProtocolVersion!=3)return Result::Rejected;","if(Prior.ProtocolVersion!=3&&Prior.ProtocolVersion!=5)return Result::Rejected;")
save(p,s)
print("CP77_EXACT_NATIVE_PROFILE_SOURCE_PROPOSAL_READY")
