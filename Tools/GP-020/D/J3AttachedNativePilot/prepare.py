# CP82: exact isolated native activation source proposal. Never execute in live project.
from pathlib import Path
import subprocess,sys
tools=Path("Tools/GP-020/D")
base=Path("Plugins/AST_PWGv3/Source/AST_PWGv3")
phys=base/"Private/Physics2D"
out=Path(sys.argv[1]);h=Path(sys.argv[2]);rig=Path(sys.argv[3])
def pin(p,sha):
    if subprocess.check_output(["git","hash-object",str(p)],text=True).strip()!=sha:raise SystemExit(f"pin mismatch {p}")
def rep(s,a,b,n=1):
    if s.count(a)!=n:raise SystemExit(f"anchor {s.count(a)} != {n}: {a[:160]}")
    return s.replace(a,b)
def read(rel,sha=None):
    p=base/rel
    if sha:pin(p,sha)
    return p,p.read_text(encoding="utf-8")
def save(p,s):p.write_bytes(s.encode("utf-8"))
pin(tools/"J3AttachedFixtureReview/prepare.py","92a58f224f53a547af1ed8a12cf692cd43656945")
subprocess.check_call([sys.executable,str(tools/"J3AttachedFixtureReview/prepare.py"),*sys.argv[1:]])
# Entire initial geometry is independently pinned, not just the anchor run.
p,s=read("Private/Physics2D/GP020Terrain/J3ClientDomain32.h")
s=rep(s,"uint64_t semanticFeature=0; // independently admitted, never wire segment ID","uint64_t semanticFeature=0; // independently admitted, never wire segment ID\n    std::optional<j::Digest> fixedContent;")
s=rep(s,"if(!semanticFeature||!wire::stampValid(p,wire::Profile::Attached)||!topology::valid(s)||",
      "if((fixedContent&&(p.geometry.transaction!=1||p.geometry.digest!=*fixedContent))||\n           !semanticFeature||!wire::stampValid(p,wire::Profile::Attached)||!topology::valid(s)||")
save(p,s)
p,s=read("Private/Physics2D/GP020Terrain/J3AttachedAgreement32.h")
s=rep(s,"        return authored;","        authored.fixedContent=content->id.digest;\n        return authored;")
s=rep(s,"if(!local||local->binding!=a.binding||channel.world!=a.world","if(!local||local->binding!=a.binding||(a.fixedContent&&a.fixedContent!=local->fixedContent)||channel.world!=a.world")
save(p,s)
p,s=read("Private/Physics2D/GP020Terrain/JointRuntime32.h")
s=rep(s,"    bool initialReady()const noexcept","    j::ContentLease initialContent()const noexcept{return initialReady()?content_:j::ContentLease{};}\n    bool initialReady()const noexcept")
s=rep(s,"            auto next=std::make_shared<const j3::AttachedAdmission>(std::move(desired));",
      "            if(desired.fixedContent&&*desired.fixedContent!=id.digest)return false;\n            desired.fixedContent=id.digest;\n            auto next=std::make_shared<const j3::AttachedAdmission>(std::move(desired));")
s=rep(s,"    const j3::AttachedAdmission* reservedAttached()const noexcept{return pendingAttached_?pendingAttached_->contract.get():nullptr;}",
      "    const j3::AttachedAdmission* reservedAttached()const noexcept{return pendingAttached_?pendingAttached_->contract.get():nullptr;}\n    const j3::AttachedAdmission* selectedAttached()const noexcept{return attachedProfile_?attachedProfile_.get():reservedAttached();}\n    bool attachedDisplayReady()const noexcept{return pendingAttached_&&boundary_&&bool(boundary_->activeForGameplay());}")
save(p,s)
# H-owned exact native presentation and shape-query inputs. Copy only pinned files.
hd=phys/"GP020HybridPendulum";hd.mkdir(parents=True,exist_ok=True)
for rel,sha in [
 ("HybridPendulum.h","19bb95d49fcb642a33d6cae0d02aa64403e39210"),
 ("StageFootprint32.h","9366f8f5d1e6e50bf0d43a04304751f1453f2338"),
 ("NativeCandidate/Presentation32.h","fe742043f0c6d0b3c0f07b372e44e6ddb7f792a5"),
 ("NativeCandidate/GP020HybridPendulumPresentation.h","3a060d3b7d933ca34b4553423c9b9316449c117e"),
 ("NativeCandidate/GP020HybridPendulumPresentation.cpp","da51637fcb89374fe2bc7339e963951eec098c60")]:
    src=h/rel;pin(src,sha);target=hd/src.name
    if target.exists():raise SystemExit(f"unexpected existing H file {target}")
    data=src.read_bytes()
    if src.name=="HybridPendulum.h":data=rep(data.decode("utf-8"),'#include "JointedSeed32.h"','#include "../GP020Topology/JointedSeed32.h"').encode("utf-8")
    target.write_bytes(data)
p,s=read("Private/Physics2D/GP020Terrain/J3AttachedFixture32.h")
s=rep(s,'#include "StageFootprint32.h"','#include "../GP020HybridPendulum/StageFootprint32.h"')
save(p,s)
# Existing controller channel, explicitly versioned additional RPC only for
# fixed attached opt-in. No client-supplied identity or arbitrary descriptor.
p,s=read("Public/PWGv3J3Transport.h","f8c43d1f1323e5833dc58d572ac49ce57236150b")
s=rep(s,"USTRUCT()\nstruct FPWGv3J3Part", """// Bounded 32-byte agreement; legacy RPC and part serialization unchanged.
USTRUCT()
struct FPWGv3J3AttachedOffer
{
    GENERATED_BODY()
    UPROPERTY() FPWGv3J3Admission Admission;
    UPROPERTY() uint8 Protocol=5;
    UPROPERTY() uint64 D0=0;
    UPROPERTY() uint64 D1=0;
    UPROPERTY() uint64 D2=0;
    UPROPERTY() uint64 D3=0;
    bool Valid()const{return Admission.Valid()&&Protocol==5&&(D0||D1||D2||D3);}
    bool operator==(const FPWGv3J3AttachedOffer& O)const{return Admission==O.Admission&&Protocol==O.Protocol&&D0==O.D0&&D1==O.D1&&D2==O.D2&&D3==O.D3;}
};
USTRUCT()
struct FPWGv3J3Part""")
save(p,s)
p,s=read("Public/PWGv3SandboxGameMode.h","bf7daa20d6e7dc9ed46780278dbb8cfd43c1cec9")
s=rep(s,"    UFUNCTION(Client, Reliable) void ClientJ3Admission(const FPWGv3J3Admission& Admission);","    UFUNCTION(Client, Reliable) void ClientJ3Admission(const FPWGv3J3Admission& Admission);\n    UFUNCTION(Client, Reliable) void ClientJ3AttachedAdmission(const FPWGv3J3AttachedOffer& Offer);\n    UFUNCTION(Server, Reliable) void ServerJ3AttachedReady(const FPWGv3J3AttachedOffer& Offer);")
s=rep(s,"    TOptional<FPWGv3J3Admission> J3PendingAdmission;","    TOptional<FPWGv3J3Admission> J3PendingAdmission;\n    TOptional<FPWGv3J3AttachedOffer> J3PendingAttached;")
save(p,s)
p,s=read("Private/Physics2D/PWGv3DynamicPlayground.h","ddb25c7a884c3b8bfc2208c1497082006c2986e6")
s=rep(s,"    static bool J3Requested();","    static bool J3Requested();\n    static bool J3AttachedRequested();")
s=rep(s,"    bool AcceptJ3Admission(APWGv3SandboxController& Controller,const FPWGv3J3Admission& Admission);","    bool AcceptJ3Admission(APWGv3SandboxController& Controller,const FPWGv3J3Admission& Admission);\n    bool AcceptJ3AttachedAdmission(APWGv3SandboxController& Controller,const FPWGv3J3AttachedOffer& Offer);\n    bool J3AttachedReady(APWGv3SandboxController& Controller,const FPWGv3J3AttachedOffer& Offer);")
save(p,s)
p,s=read("Private/PWGv3SandboxGameMode.cpp","f2396e458e835d1153eb6e97aac178d071465e8a")
s=rep(s,"bJ3AdmissionAccepted=false;J3PendingAdmission.Reset();","bJ3AdmissionAccepted=false;J3PendingAdmission.Reset();J3PendingAttached.Reset();")
s=rep(s,"void APWGv3SandboxController::ClientJ3Admission_Implementation(const FPWGv3J3Admission& Admission)\n{","""void APWGv3SandboxController::ClientJ3AttachedAdmission_Implementation(const FPWGv3J3AttachedOffer& Offer)
{
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!CanRunController(GetWorld())||!Offer.Valid())return;
    if(J3PendingAdmission.IsSet()||(J3PendingAttached.IsSet()&&!(J3PendingAttached.GetValue()==Offer))){
        FPlatformMisc::RequestExitWithStatus(false,43,TEXT("J3H"));return;
    }
    J3PendingAttached=Offer;
}
void APWGv3SandboxController::ServerJ3AttachedReady_Implementation(const FPWGv3J3AttachedOffer& Offer)
{
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!CanRunController(GetWorld())||!Offer.Valid())return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3AttachedReady(*this,Offer);
}
void APWGv3SandboxController::ClientJ3Admission_Implementation(const FPWGv3J3Admission& Admission)
{
    if(APWGv3DynamicPlayground::J3AttachedRequested())return; // never downgrade""")
s=rep(s,"void APWGv3SandboxController::ServerJ3Ready_Implementation(int32 Epoch)\n{","void APWGv3SandboxController::ServerJ3Ready_Implementation(int32 Epoch)\n{\n    if(APWGv3DynamicPlayground::J3AttachedRequested())return;")
s=rep(s,"    // E1: observe every active capture frame; revalidate the isolation gate at each request poll.","""    if(APWGv3DynamicPlayground::J3AttachedRequested()&&!HasAuthority()&&GetNetMode()==NM_Client&&
       CanRunController(GetWorld())&&J3PendingAttached.IsSet()&&!bJ3AdmissionAccepted){
        if(auto* P=APWGv3DynamicPlayground::Find(GetWorld());P&&P->AcceptJ3AttachedAdmission(*this,J3PendingAttached.GetValue())){
            bJ3AdmissionAccepted=true;ServerJ3AttachedReady(J3PendingAttached.GetValue());
        }
    }
    // E1: observe every active capture frame; revalidate the isolation gate at each request poll.""")
save(p,s)
# Keep all admission offer/ready state in the existing FAuthorityPeer.
p,s=read("Private/Physics2D/GP020Terrain/J3AuthorityUE.h")
s=rep(s,'#include "J3FixedProfile32.h"','#include "J3FixedProfile32.h"\n#include "J3AttachedAgreement32.h"')
s=rep(s,"namespace PWGv3J3UE {\nclass FAuthorityPeer","""namespace PWGv3J3UE {
inline FPWGv3J3AttachedOffer MakeAttachedOffer(const FPWGv3J3Admission& A,const d32::terrain::j3::AttachedAgreement& G){
    FPWGv3J3AttachedOffer O;O.Admission=A;O.Protocol=G.protocol;
    uint64* Words[]={&O.D0,&O.D1,&O.D2,&O.D3};
    for(size_t i=0;i<32;++i)*Words[i/8]|=uint64(G.contract[i])<<((i%8)*8);
    return O;
}
class FAuthorityPeer""")
s=rep(s,"    const d32::wire::Profile Profile;","    const d32::wire::Profile Profile;\n    const std::optional<FPWGv3J3AttachedOffer> AttachedOffer;")
s=rep(s,"d32::wire::Profile Selected=d32::wire::Profile::Legacy):\n        Admission(std::move(A)),Profile(Selected),Owner(&PC),NativeOwner(ObserveNativePossession(PC)){",
      """d32::wire::Profile Selected=d32::wire::Profile::Legacy,std::optional<FPWGv3J3AttachedOffer> Offer={}):
        Admission(std::move(A)),Profile(Selected),AttachedOffer(std::move(Offer)),Owner(&PC),NativeOwner(ObserveNativePossession(PC)){""")
s=rep(s,"if(Profile!=d32::wire::Profile::Legacy||!Admission.Valid()||!Owns(PC))","if(!Admission.Valid()||!Owns(PC)||\n           (Profile==d32::wire::Profile::Attached?(!AttachedOffer||!AttachedOffer->Valid()||!(AttachedOffer->Admission==Admission)):Profile!=d32::wire::Profile::Legacy||bool(AttachedOffer)))")
s=rep(s,"if(!Owns(PC)||!bAdmissionSent||Epoch!=Admission.Epoch)return false;","if(Profile!=d32::wire::Profile::Legacy||!Owns(PC)||!bAdmissionSent||Epoch!=Admission.Epoch)return false;")
s=rep(s,"    bool AckPart(APWGv3SandboxController& PC","""    bool ReadyAttached(APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Echo){
        if(Profile!=d32::wire::Profile::Attached||!AttachedOffer||!Owns(PC)||!bAdmissionSent||!(Echo==*AttachedOffer))return false;
        bReady=true;UE_LOG(LogTemp,Display,TEXT("J3H_READY player=%d epoch=%d protocol=5"),Admission.Recipient,Admission.Epoch);return true;
    }
    bool AttachedReady()const noexcept{return Profile==d32::wire::Profile::Attached&&bReady&&!bClosed;}
    bool AckPart(APWGv3SandboxController& PC""")
s=rep(s,"const pwg::j1::BoundLease& B,Capture&& CaptureCurrent){","const pwg::j1::BoundLease& B,Capture&& CaptureCurrent,bool CanPublish=true){")
s=rep(s,"            PC->ClientJ3Admission(Admission);bAdmissionSent=true;","""            if(AttachedOffer)PC->ClientJ3AttachedAdmission(*AttachedOffer);else PC->ClientJ3Admission(Admission);
            bAdmissionSent=true;""")
s=rep(s,"        if(!bReady)return now<Deadline;","        if(!bReady)return now<Deadline;\n        if(!CanPublish)return now<Deadline;")
save(p,s)
# Owner/clock integration. Actual legacy path unchanged when opt-in absent.
p,s=read("Private/Physics2D/GP020D32/Runtime32.inl")
s=rep(s,'#include "Physics2D/GP020Terrain/J3Membership32.h"','#include "Physics2D/GP020Terrain/J3Membership32.h"\n#include "Physics2D/GP020Terrain/J3AttachedFixture32.h"\n#include "Physics2D/GP020HybridPendulum/GP020HybridPendulumPresentation.h"\n#include "Engine/StaticMesh.h"')
s=rep(s,"    bool bJ3=false;","""    bool bJ3=false,bAttached=false;
    std::optional<d32::terrain::j3::AuthoredAttachedFixture> AttachedFixture;
    std::unique_ptr<PWGv3Hybrid::FPresentation> HPresentation;
    bool HSeedPublished=false;""")
s=rep(s,"~FPWGv3DynamicWorld(){if(auto* A=Pendulum.Get();","~FPWGv3DynamicWorld(){if(HPresentation)HPresentation->Shutdown();if(auto* A=Pendulum.Get();")
s=rep(s,"        bJ3=APWGv3DynamicPlayground::J3Requested();","        bJ3=APWGv3DynamicPlayground::J3Requested();bAttached=APWGv3DynamicPlayground::J3AttachedRequested();")
s=rep(s,"        auto Chunks=F::a2::j1prep::fixture(C,*Registry,Epoch,uint16_t(Bottom),uint16_t(Thickness),7,42);","""        d32::terrain::j3::AttachedFixtureSpec Spec;Spec.floorBottom=uint16_t(Bottom);Spec.floorThickness=uint16_t(Thickness);
        auto Chunks=bAttached?d32::terrain::j3::authoredAttachedChunks(C,*Registry,Epoch,Spec):
            F::a2::j1prep::fixture(C,*Registry,Epoch,uint16_t(Bottom),uint16_t(Thickness),7,42);
        if(Chunks.size()!=12)return false;""")
s=rep(s,"if(!Joint||!Joint->interactive()||Joint->selectedProfile()!=d32::wire::Profile::Legacy)return false;","if(!Joint||!Joint->interactive()||Joint->selectedProfile()!=(bAttached?d32::wire::Profile::Attached:d32::wire::Profile::Legacy))return false;")
s=rep(s,"        if(!J3Peer)J3Peer=std::make_unique<PWGv3J3UE::FAuthorityPeer>(*Remote,A);","""        if(!J3Peer){
            if(bAttached){
                const auto* Expected=Joint->selectedAttached();if(!Expected||!Expected->fixedContent)return false;
                const auto& M=A.Recipient==A.First.Player?A.First:A.Second;
                d32::terrain::j3::TransferId Channel{uint64_t(A.World),Epoch,Epoch,uint64_t(M.Player),uint64_t(M.Generation),0,0};
                auto G=d32::terrain::j3::attachedAgreement(Channel,*Expected,J3Roster(),Active->bound->source);
                if(!G)return false;
                J3Peer=std::make_unique<PWGv3J3UE::FAuthorityPeer>(*Remote,A,d32::wire::Profile::Attached,PWGv3J3UE::MakeAttachedOffer(A,*G));
            }else J3Peer=std::make_unique<PWGv3J3UE::FAuthorityPeer>(*Remote,A);
        }""")
s=rep(s,"        if(!J3RemovalGate)J3RemovalGate=std::make_unique<d32::terrain::j3::RemovalAuthority>(*Joint,J3Roster(),J1FloorBottom,J1FloorThickness,J1RemovalHalf);\n        return J3Peer->Pump(Active->bound,[&](uint64_t Recipient)->std::optional<d32::wire::Packet>{\n            auto R=AuthorityRegistry();return R?Joint->capture(std::move(*R),Recipient):std::nullopt;\n        });","""        if(!bAttached&&!J3RemovalGate)J3RemovalGate=std::make_unique<d32::terrain::j3::RemovalAuthority>(*Joint,J3Roster(),J1FloorBottom,J1FloorThickness,J1RemovalHalf);
        if(bAttached&&Clock->attachedPending()&&J3Peer->AttachedReady()&&Joint->attachedDisplayReady()){
            auto R=AuthorityRegistry();std::vector<d32::Event> Events;
            if(!R||!Joint->finalizeAttached(std::move(*R),uint64_t(A.Recipient),J3Roster(),Events))return false;
            UE_LOG(LogGP020C,Display,TEXT("J3H_FINALIZED frame=%llu epoch=%llu"),(unsigned long long)Clock->tick(),(unsigned long long)Epoch);
        }
        return J3Peer->Pump(Active->bound,[&](uint64_t Recipient)->std::optional<d32::wire::Packet>{
            auto R=AuthorityRegistry();return R?(bAttached?Joint->captureSelected(std::move(*R),Recipient,J3Roster()):Joint->capture(std::move(*R),Recipient)):std::nullopt;
        },!bAttached||!Clock->attachedPending());""")
s=rep(s,"if(!bJ3||!JointInteractive()||!J3RemovalGate||!Controller.HasAuthority()||","if(bAttached||!bJ3||!JointInteractive()||!J3RemovalGate||!Controller.HasAuthority()||")
s=rep(s,"        Session=MakeUnique<d32::Session>(*Solver,Epoch,std::move(Keys));","""        if(bAttached){
            d32::terrain::j3::AttachedFixtureSpec Spec;Spec.floorBottom=J1FloorBottom;Spec.floorThickness=J1FloorThickness;
            AttachedFixture=d32::terrain::j3::authoredAttachedFixture(Joint->initialContent(),Spec,J3Roster());
            if(!AttachedFixture||!d32::terrain::j3::stageAuthoredAttached(*Solver,*AttachedFixture,J3Roster()))return false;
            auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
            if(!Mesh)return false;
            HPresentation=std::make_unique<PWGv3Hybrid::FPresentation>();
            if(!HPresentation->Prepare(Owner,*Mesh,AttachedFixture->descriptor,20.f))return false;
        }
        Session=MakeUnique<d32::Session>(*Solver,Epoch,std::move(Keys));""")
s=rep(s,"        if(Joint&&!Joint->attach(*Clock))return false;","""        if(Joint&&!Joint->attach(*Clock))return false;
        if(bAttached&&(!AttachedFixture||!Joint->reserveAttached(AttachedFixture->unbound,J3Roster(),
               d32::wire::Profile::Attached,d32::wire::Profile::Attached)))return false;""")
s=rep(s,"            if(!V)return; // unrelated controller, no authority to alter membership","""            if(!V)return; // unrelated controller, no authority to alter membership
            if(bAttached){if(J3Peer)J3Peer->Close();if(J3Members)J3Members->close();if(HPresentation)HPresentation->Shutdown();Joint->stop();return;}""")
s=rep(s,"if(Joint){auto Packet=Joint->capture(std::move(*R),uint64_t(Own.PlayerId));","if(Joint){auto Packet=bAttached?Joint->captureSelected(std::move(*R),uint64_t(Own.PlayerId),J3Roster()):Joint->capture(std::move(*R),uint64_t(Own.PlayerId));")
s=rep(s,"            if(Joint->selectedProfile()!=d32::wire::Profile::Legacy)return false;\n            auto R=AuthorityRegistry();if(!R)return false;\n            auto p=Joint->capture(std::move(*R),uint64_t(Own.PlayerId));\n            auto bytes=p?d32::wire::encode(*p):std::nullopt;",
      """            const auto Profile=Joint->selectedProfile();
            if(Profile!=(bAttached?d32::wire::Profile::Attached:d32::wire::Profile::Legacy)||(bAttached&&(!J3Peer||!J3Peer->AttachedReady()||Clock->attachedPending())))return false;
            auto R=AuthorityRegistry();if(!R)return false;
            auto p=bAttached?Joint->captureSelected(std::move(*R),uint64_t(Own.PlayerId),J3Roster()):Joint->capture(std::move(*R),uint64_t(Own.PlayerId));
            auto bytes=p?d32::wire::encode(*p,Profile):std::nullopt;""")
s=rep(s,"Seed.ProtocolVersion=3;Seed.Epoch=int32(p->seed.epoch);","Seed.ProtocolVersion=d32::terrain::j3::npProtocol(Profile);Seed.Epoch=int32(p->seed.epoch);")
s=rep(s,"        if((!Joint||bJ3)&&!MakeSeed(*Slot,Seed))return Reject(TEXT(\"seed\"));","""        // Pending attached uses the actual committed common pose and neutral
        // input, but no synthetic or legacy D32 receipt before agreement.
        if(bAttached&&Clock->attachedPending())return !HSeedPublished;
        if((!Joint||bJ3)&&!MakeSeed(*Slot,Seed))return Reject(TEXT("seed"));
        if(bAttached)HSeedPublished=true;""")
s=rep(s,"        for(auto& Pn:Pawns){\n            for(auto& O:Objects)","""        for(auto& Pn:Pawns){
            if(bAttached&&AttachedFixture){const auto& G=AttachedFixture->unbound.group;PairSamples.push_back({Pn.Key,G.bodies[1]});PairSamples.push_back({Pn.Key,G.bodies[2]});}
            for(auto& O:Objects)""")
s=rep(s,"        if(Joint){\n            const int32 Expected=bJ3","        if(Joint&&(!bAttached||!Clock->attachedPending())){\n            const int32 Expected=bJ3")
s=rep(s,"                auto Receipt=Joint->capture(std::move(*Registry),uint64_t(V.PlayerId));\n                auto Bytes=Receipt?d32::wire::encode(*Receipt):std::nullopt;","""                auto Receipt=bAttached?Joint->captureSelected(std::move(*Registry),uint64_t(V.PlayerId),J3Roster()):Joint->capture(std::move(*Registry),uint64_t(V.PlayerId));
                auto Bytes=Receipt?d32::wire::encode(*Receipt,Joint->selectedProfile()):std::nullopt;""")
s=rep(s,"                if(!Bytes)return false;\n                if(bJointChanged||Next%15==0){","""                if(!Bytes)return false;
                if(bAttached&&V.bLocal){
                    const auto& S=Receipt->seed;const auto* C=Joint->selectedAttached();
                    if(!C||!HPresentation||!HPresentation->Publish(S,{S.epoch,S.frame,S.revision,S.geometryRevision,S.originId,C->group.id,C->binding.generation,C->semanticFeature,S.ownPlayer,S.nativeOrigin},d32::topology::Assembly::HybridPendulum))return false;
                    if(Next%15==0)UE_LOG(LogGP020C,Display,TEXT("J3H_HOST_PRESENT frame=%llu group=%llu"),(unsigned long long)S.frame,(unsigned long long)C->group.id);
                }
                if(bJointChanged||Next%15==0){""")
# Client derives exact authored spec before allocation, never trusts receipt.
s=rep(s,"    bool bClosed=false;\n    static std::optional<FObservedRoster> Describe","""    bool bClosed=false;
    std::optional<FPWGv3J3AttachedOffer> AttachedOffer;
    std::optional<d32::terrain::j3::AuthoredAttachedFixture> AttachedFixture;
    TWeakObjectPtr<AActor> PresentationOwner;
    uint64_t HLastPresented=0,HLastPredicted=0;
    std::unique_ptr<PWGv3Hybrid::FPresentation> HPresentation;
    ~FPWGv3J3Client(){if(HPresentation)HPresentation->Shutdown();}
    static std::optional<FObservedRoster> Describe""")
s=rep(s,"d32::wire::Profile Selected=d32::wire::Profile::Legacy,d32::wire::Profile Peer=d32::wire::Profile::Legacy):","d32::wire::Profile Selected=d32::wire::Profile::Legacy,d32::wire::Profile Peer=d32::wire::Profile::Legacy,\n                  std::optional<FPWGv3J3AttachedOffer> Offer={}):")
s=rep(s,"        F::a2::j3wire::Identity Identity{Config,Registry,uint64_t(Admission.Epoch),uint64_t(Admission.Epoch),{{0,0},1,2}};","""        if(Offer){
            if(!APWGv3DynamicPlayground::J3AttachedRequested()||!Offer->Valid()||!(Offer->Admission==Admission)||Attached)throw std::invalid_argument("J3H offer");
            C::AttachedFixtureSpec Spec;Spec.floorBottom=uint16_t(Admission.Bottom);Spec.floorThickness=uint16_t(Admission.Thickness);
            auto Local=C::previewAttachedFixture(Config,Registry,uint64_t(Admission.Epoch),uint64_t(Admission.Epoch),Spec);
            AttachedFixture=C::authoredAttachedFixture(Local,Spec,Observed->Members);
            auto Expected=AttachedFixture?C::deriveInitialAttached(AttachedFixture->unbound,Local,Observed->Members):std::nullopt;
            auto G=Expected?C::attachedAgreement(Channel,*Expected,Observed->Members,Local):std::nullopt;
            if(!G||!(PWGv3J3UE::MakeAttachedOffer(Admission,*G)==*Offer)||
               !C::acceptAttachedAgreement(*G,*G,Observed->Members,Observed->Native))
                throw std::invalid_argument("J3H independent agreement mismatch");
            Attached=std::make_shared<const C::AttachedAdmission>(*Expected);Selected=Peer=d32::wire::Profile::Attached;AttachedOffer=Offer;
        }else if(APWGv3DynamicPlayground::J3AttachedRequested()||Selected!=d32::wire::Profile::Legacy||Attached)
            throw std::invalid_argument("J3H profile not independently agreed");
        F::a2::j3wire::Identity Identity{Config,Registry,uint64_t(Admission.Epoch),uint64_t(Admission.Epoch),{{0,0},1,2}};""")
s=rep(s,"        ExactInbox=MakeShared<d32::terrain::j3::ExactReceiptInbox>(Selected,Peer);","""        ExactInbox=MakeShared<d32::terrain::j3::ExactReceiptInbox>(Selected,Peer);
        PresentationOwner=&World;""")
s=rep(s,"            bClosed=true;Replica->CloseMembership();ExactInbox.Reset();return false;","            bClosed=true;if(HPresentation)HPresentation->Shutdown();Replica->CloseMembership();ExactInbox.Reset();return false;")
s=rep(s,"        if(C==J::Poisoned){bClosed=true;Replica->CloseMembership();ExactInbox.Reset();return false;}","        if(C==J::Poisoned){bClosed=true;if(HPresentation)HPresentation->Shutdown();Replica->CloseMembership();ExactInbox.Reset();return false;}")
s=rep(s,"        return true;\n    }\n    Result Predict(UMoverComponent& M","""        if(AttachedFixture&&!Replica->Interactive()&&HPresentation){
            HPresentation->Shutdown();HPresentation.reset();HLastPresented=0;
        }
        if(AttachedFixture&&Replica->Interactive()){
            if(!HPresentation){
                auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));auto* Actor=PresentationOwner.Get();
                if(!Mesh||!Actor)return false;
                HPresentation=std::make_unique<PWGv3Hybrid::FPresentation>();
                if(!HPresentation->Prepare(*Actor,*Mesh,AttachedFixture->descriptor,20.f))return false;
            }
            auto Packet=Replica->VisualAuthority(*R);
            if(!Packet)return false;
            const auto& S=Packet->seed;const auto& A=Replica->ProfileContract().attached();
            if(!A||!HPresentation->Publish(S,{S.epoch,S.frame,S.revision,S.geometryRevision,S.originId,A->group.id,A->binding.generation,A->semanticFeature,S.ownPlayer,S.nativeOrigin},d32::topology::Assembly::HybridPendulum))return false;
            if(!HLastPresented||S.frame>=HLastPresented+15){
                HLastPresented=S.frame;
                UE_LOG(LogGP020C,Display,TEXT("J3H_CLIENT_PRESENT frame=%llu group=%llu"),(unsigned long long)S.frame,(unsigned long long)A->group.id);
            }
        }
        return true;
    }
    Result Predict(UMoverComponent& M""")
# Verify exact outer NP stamp BEFORE mutating authority watermark.
old="""        if(Prior.bAuthorityBundle&&!Replica->Authority(bytes,*roster))return Result::AwaitAuthority;
        if(!Replica->PresentationReady()||int64(Prior.NativeOrigin)+Prior.Frame!=Params.TimeStep.ServerFrame||
           Prior.LocalResyncTicks>0)return Result::AwaitAuthority;
        const auto Packet=Replica->ProfileContract().decodeNP(bytes,Prior.ProtocolVersion,
            {Prior.Epoch,Prior.Frame,Prior.Revision,Prior.GeometryRevision,Prior.NativeOrigin,Prior.OwnId,Prior.bAuthorityBundle},*roster);
        if(!Packet)return Result::Rejected;"""
new="""        const auto Packet=Replica->ProfileContract().decodeNP(bytes,Prior.ProtocolVersion,
            {Prior.Epoch,Prior.Frame,Prior.Revision,Prior.GeometryRevision,Prior.NativeOrigin,Prior.OwnId,Prior.bAuthorityBundle},*roster);
        if(!Packet)return Result::Rejected;
        if(Prior.bAuthorityBundle&&!Replica->Authority(bytes,*roster))return Result::AwaitAuthority;
        if(!Replica->PresentationReady()||int64(Prior.NativeOrigin)+Prior.Frame!=Params.TimeStep.ServerFrame||
           Prior.LocalResyncTicks>0)return Result::AwaitAuthority;"""
s=rep(s,old,new)
# Native telemetry distinguishes common authority body and actual local
# predicted body, not visual mesh or receipt copy. Pair using common frame.
s=rep(s,"                    if(Next%15==0)UE_LOG(LogGP020C,Display,TEXT(\"J3H_HOST_PRESENT frame=%llu group=%llu\"),(unsigned long long)S.frame,(unsigned long long)C->group.id);","""                    if(Next%15==0){
                        const auto RodPose=Solver->pose(C->group.bodies[1]),BobPose=Solver->pose(C->group.bodies[2]);
                        UE_LOG(LogGP020C,Display,TEXT("J3H_HOST_SOLVER epoch=%llu frame=%llu rod_x=%.6f rod_z=%.6f rod_a=%.6f bob_x=%.6f bob_z=%.6f bob_a=%.6f hinge_a_cm=%.6f hinge_b_cm=%.6f"),
                            (unsigned long long)S.epoch,(unsigned long long)S.frame,RodPose.p.x,RodPose.p.z,RodPose.angle,BobPose.p.x,BobPose.p.z,BobPose.angle,
                            Solver->jointErrorCm(C->group.joints[0]),Solver->jointErrorCm(C->group.joints[1]));
                        UE_LOG(LogGP020C,Display,TEXT("J3H_HOST_PRESENT frame=%llu group=%llu"),(unsigned long long)S.frame,(unsigned long long)C->group.id);
                    }""")
s=rep(s,"        if(!Next||Next->frame!=uint64_t(Prior.Frame)+1)return Result::Rejected;","""        if(!Next||Next->frame!=uint64_t(Prior.Frame)+1)return Result::Rejected;
        if(AttachedFixture&&!Params.TimeStep.bIsResimulating&&Next->frame%15==0&&Next->frame>HLastPredicted){
            const auto& G=AttachedFixture->unbound.group;
            auto Rod=std::find_if(Next->bodies.begin(),Next->bodies.end(),[&](const auto& B){return B.key==G.bodies[1];});
            auto Bob=std::find_if(Next->bodies.begin(),Next->bodies.end(),[&](const auto& B){return B.key==G.bodies[2];});
            if(Rod==Next->bodies.end()||Bob==Next->bodies.end())return Result::Rejected;
            HLastPredicted=Next->frame;
            UE_LOG(LogGP020C,Display,TEXT("J3H_CLIENT_PREDICT epoch=%llu frame=%llu rod_x=%.6f rod_z=%.6f rod_a=%.6f bob_x=%.6f bob_z=%.6f bob_a=%.6f"),
                (unsigned long long)Next->epoch,(unsigned long long)Next->frame,Rod->pose.p.x,Rod->pose.p.z,Rod->pose.angle,Bob->pose.p.x,Bob->pose.p.z,Bob->pose.angle);
        }""")
save(p,s)
p,s=read("Private/Physics2D/GP020Terrain/J3ReplicaUE.h")
s=rep(s,"    uint64_t ConfirmedFrame()const noexcept","""    std::optional<d32::wire::Packet> VisualAuthority(const C::Roster& Roster)const{
        if(!Interactive()||Latest.empty())return {};
        auto p=Contract.decode(Latest,Roster);
        return p&&Domain->matchesCommittedAuthority(*p,Roster)?p:std::nullopt;
    }
    uint64_t ConfirmedFrame()const noexcept""")
save(p,s)
p,s=read("Private/Physics2D/PWGv3DynamicPlayground.cpp")
s=rep(s,"bool APWGv3DynamicPlayground::J1Interactive()const{","bool APWGv3DynamicPlayground::J3AttachedRequested(){return J3Requested()&&FParse::Param(FCommandLine::Get(),TEXT(\"PWGv3J3AttachedPilot\"));}\nbool APWGv3DynamicPlayground::J1Interactive()const{")
s=rep(s,"bool APWGv3DynamicPlayground::AcceptJ3Admission(APWGv3SandboxController& Controller,const FPWGv3J3Admission& Admission){","""bool APWGv3DynamicPlayground::AcceptJ3AttachedAdmission(APWGv3SandboxController& Controller,const FPWGv3J3AttachedOffer& Offer){
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||!J3AttachedRequested()||HasAuthority()||GetNetMode()!=NM_Client||
       Controller.GetWorld()!=GetWorld()||!Controller.J3LocalWriterReady()||!Offer.Valid())return false;
    if(J3Client)return J3Client->Owner.Get()==&Controller&&J3Client->AttachedOffer&&*J3Client->AttachedOffer==Offer&&J3Client->CurrentRoster().has_value();
    if(!FPWGv3J3Client::Describe(Controller,Offer.Admission))return false;
    try{J3Client=MakeShared<FPWGv3J3Client>(*this,Controller,Offer.Admission,nullptr,d32::wire::Profile::Legacy,d32::wire::Profile::Legacy,Offer);
        UE_LOG(LogGP020C,Display,TEXT("J3H_CLIENT_AGREEMENT epoch=%d player=%d protocol=5"),Offer.Admission.Epoch,Offer.Admission.Recipient);return true;}
    catch(const std::exception& E){UE_LOG(LogGP020C,Error,TEXT("J3H_ADMISSION_REFUSED %s"),UTF8_TO_TCHAR(E.what()));FPlatformMisc::RequestExitWithStatus(false,43,TEXT("J3H"));return false;}
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::J3AttachedReady(APWGv3SandboxController& Controller,const FPWGv3J3AttachedOffer& Offer){
#if PWGV3_WITH_BOX2D32
    return IsInGameThread()&&J3AttachedRequested()&&HasAuthority()&&bActive&&Physics&&Physics->J3Peer&&Physics->J3Peer->ReadyAttached(Controller,Offer);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::AcceptJ3Admission(APWGv3SandboxController& Controller,const FPWGv3J3Admission& Admission){
    if(J3AttachedRequested())return false;""")
save(p,s)
p,s=read("Private/Physics2D/PWGv3PlanarMode.cpp")
s=rep(s,"    if((!bJ1||bJ3)&&(bAuthorityWorld||bD32Prediction))Out.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FPWGv3D32SyncState>()=D32Seed;",
      """    if((!bJ1||bJ3)&&(bAuthorityWorld||bD32Prediction)){
        if(!D32Seed.Valid()){
            // Pending attached authority still commits real native pose, but
            // never creates an invalid seed or silently removes an old seed.
            if(!bAuthorityWorld||!APWGv3DynamicPlayground::J3AttachedRequested()||D32Prior){Deny(TEXT("j3h_invalid_seed"));return;}
        }else Out.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FPWGv3D32SyncState>()=D32Seed;
    }""")
save(p,s)
print("CP82_EXACT_NATIVE_PILOT_SOURCE_READY")
