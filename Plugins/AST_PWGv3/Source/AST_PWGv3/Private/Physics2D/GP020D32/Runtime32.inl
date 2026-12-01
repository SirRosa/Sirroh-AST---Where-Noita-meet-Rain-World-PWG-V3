// Included only in opt-in 3.2 build by PWGv3DynamicPlayground.cpp.
// UE-specific integration source. Must be compiled/tested with actual 5.8.1 before acceptance.
#include "Physics2D/GP020D32/Coordinator32.h"
#include "Physics2D/GP020D32/Prediction32.h"
#include "Physics2D/GP020Topology/AuthorityReceipt32.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "Components/SceneComponent.h"
#include "WorldField/PWGv3J1RenderUE.h"
#include "Physics2D/GP020Terrain/JointContentDigest32.h"
#include "Physics2D/GP020Terrain/J2ViewportUE.h"
#include "Physics2D/GP020Terrain/J3AuthorityUE.h"
#include "Physics2D/GP020Terrain/J3ReplicaUE.h"
#include "Physics2D/GP020Terrain/J3ClientRosterObservation32.h"
#include "Physics2D/GP020Terrain/J3ExactReceipt32.h"
#include "Physics2D/GP020Terrain/J3RemovalAuthority32.h"
#include "Physics2D/GP020Terrain/J3Membership32.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "UObject/StructOnScope.h"
#include "Components/PrimitiveComponent.h"
namespace {
d32::XZ Plane32(FVector v){return {float(v.X),float(v.Z)};}
FVector Vector32(d32::XZ v){return {v.x,0,v.z};}
struct FPawn32{
    TWeakObjectPtr<APawn> Pawn;TWeakObjectPtr<APlayerState> PlayerState;TWeakObjectPtr<AController> Controller;
    std::optional<PWGv3J3UE::FNativeObjects> NativeIdentity;
    bool bLocal=false;d32::Key Key{};int32 PlayerId=INDEX_NONE,PawnEpoch=INDEX_NONE;
    float HX=0,HZ=0;int32 LastNativeFrame=INDEX_NONE;
    int64_t LastUsedNativeFrame=-1;uint64_t LastCommandFrame=0;bool bMissing=true;d32::Input Input{},LastApplied{};
    int32 CommittedFrame=INDEX_NONE;FVector CommittedPosition=FVector::ZeroVector;
};
struct FObject32{d32::Key Key{};float HX=0,HZ=0;bool bBall=false;};
// Strict reflected boundary: verify exact parameter count/type/name before invocation.
struct FCall32{
    UFunction* Fn;TUniquePtr<FStructOnScope> Args;
    explicit FCall32(AActor* A,const TCHAR* Name,int32 Count):Fn(A?A->FindFunction(FName(Name)):nullptr){
        if(Fn&&Fn->NumParms==Count&&CastField<FBoolProperty>(Fn->GetReturnProperty()))Args=MakeUnique<FStructOnScope>(Fn);
    }
    template<class P> P* Param(const TCHAR* Name){auto* F=Args?FindFProperty<P>(Fn,FName(Name)):nullptr;return F&&F->HasAnyPropertyFlags(CPF_Parm)&&!F->HasAnyPropertyFlags(CPF_ReturnParm)?F:nullptr;}
    bool Actor(const TCHAR* Name,AActor* V){auto* P=Param<FObjectPropertyBase>(Name);if(!P||!V||!V->IsA(P->PropertyClass))return false;P->SetObjectPropertyValue_InContainer(Args->GetStructMemory(),V);return true;}
    bool Int(const TCHAR* Name,int64 V){auto* P=Param<FInt64Property>(Name);if(!P)return false;P->SetPropertyValue_InContainer(Args->GetStructMemory(),V);return true;}
    bool Transform(const TCHAR* Name,const FTransform& V){auto* P=Param<FStructProperty>(Name);if(!P||P->Struct!=TBaseStructure<FTransform>::Get())return false;*P->ContainerPtrToValuePtr<FTransform>(Args->GetStructMemory())=V;return true;}
    bool Invoke(AActor* A){if(!Args||!IsValid(A))return false;A->ProcessEvent(Fn,Args->GetStructMemory());return CastFieldChecked<FBoolProperty>(Fn->GetReturnProperty())->GetPropertyValue_InContainer(Args->GetStructMemory());}
};
bool PreparedPayload32(AActor* A){
    FCall32 Ready(A,TEXT("IsExternalPlanarPayloadPrepared"),1);if(!Ready.Invoke(A)||A->IsReplicatingMovement()||!A->GetIsReplicated())return false;
    TArray<UPrimitiveComponent*> Parts;A->GetComponents(Parts);
    for(auto* P:Parts)if(P&&(P->IsSimulatingPhysics()||(P->GetCollisionEnabled()!=ECollisionEnabled::QueryOnly&&P->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)||(P->GetCollisionEnabled()==ECollisionEnabled::QueryOnly&&P->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Ignore)))return false;
    return Cast<UPrimitiveComponent>(A->GetRootComponent())!=nullptr;
}
bool Descriptor32(AActor* A,FVector& Extent,float& Mass){
    FCall32 D(A,TEXT("GetExternalPlanarBoxDescriptor"),3);
    auto* E=D.Param<FStructProperty>(TEXT("HalfExtentCm"));auto* M=D.Param<FFloatProperty>(TEXT("MassKg"));
    if(!E||E->Struct!=TBaseStructure<FVector>::Get()||!E->HasAnyPropertyFlags(CPF_OutParm)||!M||!M->HasAnyPropertyFlags(CPF_OutParm)||!D.Invoke(A))return false;
    Extent=*E->ContainerPtrToValuePtr<FVector>(D.Args->GetStructMemory());Mass=M->GetPropertyValue_InContainer(D.Args->GetStructMemory());
    return !Extent.ContainsNaN()&&Extent.X>=1&&Extent.Y>=1&&Extent.Z>=1&&Extent.X<150&&Extent.Z<200&&FMath::IsFinite(Mass)&&Mass>0&&Mass<=500;
}
}
struct FPWGv3DynamicWorld {
    TUniquePtr<d32::World> Solver;TUniquePtr<d32::Session> Session;TUniquePtr<d32::Coordinator> Clock;
    std::unique_ptr<d32::terrain::JointRuntime> Joint; // destroyed before Clock/Session/World
    std::unique_ptr<FJ2ViewportProbe> J2Viewport; // destroyed before Joint
    std::unique_ptr<PWGv3J3UE::FAuthorityPeer> J3Peer;
    std::unique_ptr<d32::terrain::j3::RemovalAuthority> J3RemovalGate;
    std::unique_ptr<d32::terrain::j3::Membership> J3Members;
    TWeakObjectPtr<APlayerState> J3DepartedState;
    bool bJ3=false;
    bool bJ2RejectNext=false,bJ2RejectionUsed=false;
    // Opt-in standalone diagnostic: hold the actual pre-removal support lease only until the next observed revision.
    std::shared_ptr<const d32::terrain::ActiveBundle> J2SupportLease;
    std::optional<d32::terrain::FeatureBinding> J2SupportFeature;
    d32::Key J2SupportPawn{};
    uint16_t J1FloorBottom=0,J1FloorThickness=0,J1RemovalHalf=0;
    uint64_t J1RequestId=0;
    TArray<FPawn32> Pawns;std::vector<d32::Key> PendingRetire;TArray<FObject32> Objects;std::vector<d32::Key> Terrain;
    std::vector<d32::DriveSample> DriveSamples;std::vector<d32::PairSample> PairSamples;
    uint64_t Epoch=0,NextId=0;bool bReplayDone=false;
    // Native asset activation is conditional on reviewed shared hook/payload capability.
    // No unsafe post-BeginPlay switch. Default scoped fixture uses solver primitives.
    TWeakObjectPtr<AActor> Pendulum,Payload;
    d32::Key Rod{},Bob{},HingeA{},HingeB{},Anchor{};
    bool bNativeRequested=false;uint64_t PoseSequence=0;FVector RodScale=FVector::OneVector,PayloadScale=FVector::OneVector;
    ~FPWGv3DynamicWorld(){if(auto* A=Pendulum.Get();IsValid(A)&&A->HasAuthority())A->Destroy();if(auto* A=Payload.Get();IsValid(A)&&A->HasAuthority())A->Destroy();}
    d32::Key NewKey(){return {Epoch,Joint?Solver->highWater()+1:++NextId};}
    bool PrepareJoint(APWGv3DynamicPlayground& Owner,const APWGv3SandboxGameState& GS){
        namespace F=pwg::field;namespace J=pwg::j1;
        bJ3=APWGv3DynamicPlayground::J3Requested();
        if(Joint||Solver||!Owner.HasAuthority()||
           (bJ3?(Owner.GetNetMode()!=NM_ListenServer||GS.PlayerArray.Num()!=2):(Owner.GetNetMode()!=NM_Standalone||GS.PlayerArray.Num()!=1))||GS.bPersistenceEnabled||
           !GS.bFixtureReady||GS.ReadyEpoch<0||FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32NativePendulum")))return false;
        int32 WorldId=0,Bottom=0,Thickness=0,Half=0;
        if(!FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1WorldId="),WorldId)||WorldId<=0||
           !FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1FloorBottom="),Bottom)||Bottom<=0||
           !FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1FloorThickness="),Thickness)||Thickness<=0||
           Bottom>=128||Thickness>=128||Bottom+Thickness>=128||
           !FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1RemovalHalfCells="),Half)||Half<6||Half>122||(bJ3&&Half*2*Thickness>512))return false;
        if(!Owner.GetRootComponent()){
            auto* Root=NewObject<USceneComponent>(&Owner,NAME_None,RF_Transient);
            if(!Root)return false;Owner.SetRootComponent(Root);Owner.AddInstanceComponent(Root);Root->RegisterComponent();
        }
        if(!Owner.GetRootComponent()->IsRegistered()||!Owner.GetActorLocation().IsNearlyZero(.01)||
           !Owner.GetActorQuat().IsIdentity()||!Owner.GetActorScale3D().Equals(FVector::OneVector))return false;
        if(!FJ2ViewportProbe::PrepareScene(Owner))return false;
        Epoch=uint64_t(GS.ReadyEpoch)+1;
        F::Config C;C.world=uint64_t(WorldId);C.generatorVersion=1;C.generatorHash=0x4a314632;C.seed=uint64_t(uint32(GS.EffectiveSeed));C.side=128;C.cellCmNumerator=10;
        auto Registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        if(!Registry)return false;
        auto Chunks=F::a2::j1prep::fixture(C,*Registry,Epoch,uint16_t(Bottom),uint16_t(Thickness),7,42);
        auto Field=F::a2::J1FieldOwner::create(C,Registry,std::move(Chunks),Epoch,PWGv3J1UE::CreateDispatcher(),false);
        auto Renderer=PWGv3J1UE::CreateRenderer(Owner);
        if(!Field||!Renderer)return false;
        auto Initial=Field->diagnosticRoot();
        Joint=std::make_unique<d32::terrain::JointRuntime>(std::move(Field),std::move(Renderer),Initial,
            [](const J::ContentView& V){return d32::terrain::digest::validateContent(V);});
        J1FloorBottom=uint16_t(Bottom);J1FloorThickness=uint16_t(Thickness);J1RemovalHalf=uint16_t(Half);
        J2Viewport=std::make_unique<FJ2ViewportProbe>(Owner,J1FloorBottom,J1FloorThickness,J1RemovalHalf);
        return Joint->begin(Epoch,Epoch,{{0,0},1,2});

    }
    bool PumpJoint(){
        if(!Joint||!J2Viewport)return false;
        Joint->pump();if(Joint->healthy())J2Viewport->Pump(*Joint);
        if(J2SupportFeature&&J2SupportLease&&Joint->interactive()){
            auto Current=Joint->bundle();
            if(Current&&Current!=J2SupportLease){
                const auto Old=*J2SupportFeature;
                const bool OldLeaseRejected=!Joint->support(Old.feature,J2SupportLease);
                const bool OldFeatureRejected=!Joint->support(Old.feature,Current);
                const bool OldKeyRetired=Solver&&!Solver->valid(Old.key);
                const bool NoStaleGround=Solver&&Solver->valid(J2SupportPawn)&&Solver->ground(J2SupportPawn).support!=Old.key;
                const bool Controls=!Current->features.empty()&&std::all_of(Current->features.begin(),Current->features.end(),[&](const auto& F){
                    auto Found=Joint->support(F.feature,Current);return Found&&*Found==F.key&&Solver->bindingValid(F.key);
                });
                const bool NextRevision=Current->bound->id.content.nextTx==J2SupportLease->bound->id.content.nextTx+1;
                UE_LOG(LogGP020C,Display,TEXT("J2_SUPPORT_AFTER old_tx=%llu tx=%llu old_key=%llu old_lease_rejected=%d old_feature_rejected=%d native_key_retired=%d no_stale_ground=%d current_controls=%d next_revision=%d"),
                    (unsigned long long)J2SupportLease->bound->id.content.nextTx,(unsigned long long)Current->bound->id.content.nextTx,
                    (unsigned long long)Old.key.id,int32(OldLeaseRejected),int32(OldFeatureRejected),int32(OldKeyRetired),int32(NoStaleGround),int32(Controls),int32(NextRevision));
                J2SupportFeature.reset();J2SupportLease.reset();J2SupportPawn={};
                if(!OldLeaseRejected||!OldFeatureRejected||!OldKeyRetired||!NoStaleGround||!Controls||!NextRevision){Joint->stop();return false;}
            }
        }
        return Joint->healthy();
    }
    bool J3NativeMatches(const FPawn32& V)const{
        auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
        if(!PC||!V.NativeIdentity)return false;
        const auto Actual=PWGv3J3UE::ObserveNativePossession(*PC);
        const auto* PS=PC->GetPlayerState<APWGv3SandboxPlayerState>();
        return Actual&&*Actual==*V.NativeIdentity&&PS&&PS==V.PlayerState.Get()&&
            PS->GetPlayerId()==V.PlayerId&&PS->PawnEpoch==V.PawnEpoch&&
            !PS->ConnectionId.IsEmpty()&&PC->IsLocalController()==V.bLocal;
    }
    bool JointInteractive()const{
        if(!Joint||!Joint->interactive())return false;
        if(!bJ3)return true;
        if(!J3Members)return false;
        using Phase=d32::terrain::j3::MembershipPhase;
        if(J3Members->phase()==Phase::HostOnly)return Pawns.Num()==1&&J3NativeMatches(Pawns[0]);
        if(J3Members->phase()!=Phase::Pair||Pawns.Num()!=2||!J3NativeMatches(Pawns[0])||!J3NativeMatches(Pawns[1]))return false;
        auto B=Joint->bundle();
        return B&&J3Peer&&J3Peer->Installed(B->bound->id.content.nextTx);
    }
    d32::terrain::j3::Roster J3Roster()const{
        d32::terrain::j3::Roster R{};
        if(Pawns.Num()!=2)return R;
        for(int32 I=0;I<2;++I){const auto& V=Pawns[I];R[size_t(I)]={uint64_t(V.PlayerId),uint64_t(V.PawnEpoch),V.Key,V.HX,V.HZ,80};}
        return R;
    }
    bool PumpJ3(const APWGv3SandboxGameState& GS){
        if(!bJ3)return true;
        if(!Joint||!Clock||!J3Members||!J3KnownPlayers(GS))return false;
        using Phase=d32::terrain::j3::MembershipPhase;
        if(J3Members->phase()==Phase::Departing||J3Members->phase()==Phase::HostOnly)return true;
        if(J3Members->phase()!=Phase::Pair||Pawns.Num()!=2||GS.PlayerArray.Num()!=2)return false;
        auto Active=Joint->bundle();if(!Active)return true; // first NP step pending
        FPWGv3J3Admission A;
        A.World=int32(Active->bound->id.content.request.world);A.Epoch=int32(Epoch);A.Seed=GS.EffectiveSeed;
        A.Bottom=J1FloorBottom;A.Thickness=J1FloorThickness;A.Half=J1RemovalHalf;
        APWGv3SandboxController* Remote=nullptr;
        for(int32 I=0;I<2;++I){
            const auto& V=Pawns[I];auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
            auto* PS=PC?PC->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
            if(!J3NativeMatches(V)||!PC||!PS||PS!=V.PlayerState.Get()||PS->PawnEpoch!=V.PawnEpoch||PS->ConnectionId.IsEmpty()||
               PS->GetPawn()!=V.Pawn.Get()||PC->GetPawn()!=V.Pawn.Get()||PC->IsLocalController()!=V.bLocal||
               V.Key.id>uint64_t(MAX_int64))return false;
            FPWGv3J3Member& M=I?A.Second:A.First;
            M.Player=V.PlayerId;M.Generation=V.PawnEpoch;M.Capsule=int64(V.Key.id);M.Radius=V.HX;M.Half=V.HZ;M.Mass=80;
            if(!V.bLocal){if(Remote)return false;Remote=PC;A.Recipient=V.PlayerId;}
        }
        if(!Remote||!A.Valid())return false;
        if(!J3Peer)J3Peer=std::make_unique<PWGv3J3UE::FAuthorityPeer>(*Remote,A);
        if(!J3Peer->Matches(*Remote,A))return false;
        if(!J3RemovalGate)J3RemovalGate=std::make_unique<d32::terrain::j3::RemovalAuthority>(*Joint,J3Roster(),J1FloorBottom,J1FloorThickness,J1RemovalHalf);
        return J3Peer->Pump(Active->bound,[&](uint64_t Recipient)->std::optional<d32::wire::Packet>{
            auto R=AuthorityRegistry();return R?Joint->capture(std::move(*R),Recipient):std::nullopt;
        });
    }
    bool RequestJ3Removal(APWGv3SandboxController& Controller,int64 Tx,int64 Tick,int64 Nonce){
        if(!bJ3||!JointInteractive()||!J3RemovalGate||!Controller.HasAuthority()||
           Tx<=0||Tick<=0||Nonce<=0)return false;
        const auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Controller.Get()==&Controller;});
        const auto* PS=Controller.GetPlayerState<APWGv3SandboxPlayerState>();
        if(!V||!J3NativeMatches(*V)||!PS||PS!=V->PlayerState.Get()||PS->PawnEpoch!=V->PawnEpoch||
           PS->GetPlayerId()!=V->PlayerId||PS->ConnectionId.IsEmpty()||
           Controller.GetPawn()!=V->Pawn.Get()||PS->GetPawn()!=V->Pawn.Get())return false;
        auto B=Joint->bundle();auto R=AuthorityRegistry();if(!B||!R)return false;
        const auto& id=B->bound->id.content.request;
        // Reuse the accepted J2 native support audit, but arm it only for
        // the actual authenticated J3 member and accepted server request.
        std::optional<d32::terrain::FeatureBinding> AuditFeature;
        const auto Ground=Solver->ground(V->Key);
        const auto I=std::find_if(B->features.begin(),B->features.end(),[&](const auto& F){return F.key==Ground.support;});
        if(I!=B->features.end()&&Joint->support(I->feature,B)==std::optional<d32::Key>(Ground.support)&&Solver->bindingValid(Ground.support))AuditFeature=*I;
        auto Reply=J3RemovalGate->submit({uint64_t(V->PlayerId),uint64_t(V->PawnEpoch),V->Key},
            {id.world,id.fieldEpoch,id.domainEpoch,uint64_t(Tx),uint64_t(Tick),uint64_t(Nonce)},std::move(*R));
        UE_LOG(LogGP020C,Display,TEXT("J3_SERVER_REMOVAL player=%d local=%d tx=%lld tick=%lld nonce=%lld status=%d request=%llu"),
            V->PlayerId,int32(V->bLocal),Tx,Tick,Nonce,int32(Reply.status),(unsigned long long)Reply.request);
        using Status=d32::terrain::j3::RemovalStatus;
        if(Reply.status==Status::Pending&&!J2SupportLease){
            if(!AuditFeature){Joint->stop();return false;}
            J2SupportLease=B;J2SupportFeature=*AuditFeature;J2SupportPawn=V->Key;
            UE_LOG(LogGP020C,Display,TEXT("J3_SUPPORT_BEFORE player=%d tx=%llu key=%llu resolved=1"),V->PlayerId,
                (unsigned long long)B->bound->id.content.nextTx,(unsigned long long)Ground.support.id);
        }
        return Reply.status==Status::Pending||Reply.status==Status::Committed;
    }
    bool RequestJointRemoval(AController* Controller){
        if(bJ3||!Joint||!Joint->interactive()||!Controller||!Clock||!Clock->healthy()||Joint->busy()||J1RequestId==UINT64_MAX)return false;
        const auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Controller.Get()==Controller&&X.bLocal;});
        auto Active=Joint->bundle();if(!V||V->PlayerId<=0||!Active)return false;
        auto Root=Active->bound->finalRoot;
        auto Pose=Solver->pose(V->Key);auto Ground=Solver->ground(V->Key);
        // Test removal only from actual support centered inside declared gap.
        if(!Ground.support.id||std::abs(Pose.p.x)+V->HX+1.>=double(J1RemovalHalf)*10.||std::abs(Pose.v.x)>3.)return false;
        pwg::j1::Request Req;Req.key=Active->bound->id.content.request;Req.key.id=J1RequestId+1;
        Req.authorityPlayer=uint64_t(V->PlayerId);Req.intentTick=Clock->tick();Req.baseTransaction=Root->transaction();
        for(int X=-1;X<=0;++X){
            pwg::field::Key K{X,0};auto It=Root->chunks().find(K);if(It==Root->chunks().end())return false;
            auto Ch=It->second;const uint16_t Begin=X<0?uint16_t(128-J1RemovalHalf):0,End=X<0?128:J1RemovalHalf;
            for(uint16_t Z=J1FloorBottom;Z<J1FloorBottom+J1FloorThickness;++Z)for(uint16_t I=Begin;I<End;++I){
                auto M=Ch->at(I,Z);auto* Mat=Root->registry().find(M);if(!Mat||!Mat->solid)return false;
                Req.cells.push_back({{K,I,Z},Ch->stamp(),M});
            }
        }
        std::optional<d32::terrain::FeatureBinding> AuditFeature;
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3J2SupportAudit"))){
            const auto I=std::find_if(Active->features.begin(),Active->features.end(),[&](const auto& F){return F.key==Ground.support;});
            if(I==Active->features.end())return false;
            const auto Resolved=Joint->support(I->feature,Active);
            const bool Valid=Resolved&&*Resolved==Ground.support&&Solver->bindingValid(Ground.support);
            UE_LOG(LogGP020C,Display,TEXT("J2_SUPPORT_BEFORE tx=%llu key=%llu resolved=%d"),(unsigned long long)Root->transaction(),(unsigned long long)Ground.support.id,int32(Valid));
            if(!Valid)return false;
            AuditFeature=*I;
        }
        auto Result=Joint->submit(Req);
        if(Result.code!=pwg::j1::Code::Pending)return false;
        if(AuditFeature){J2SupportLease=Active;J2SupportFeature=std::move(AuditFeature);J2SupportPawn=V->Key;}
        J1RequestId=Req.key.id;
        bJ2RejectNext=!bJ2RejectionUsed&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3J2RejectFirstRemoval"));
        return true;
    }
    bool SpawnBox(float X,float Z,float HX,float HZ,float Mass,bool Lock=true){
        auto K=NewKey();if(!Solver->box(K,{X,Z},{HX,HZ},Mass,Lock,.25f))return false;
        Objects.Add({K,HX,HZ,false});return true;
    }
    bool DescribePawn(APlayerState* PS,FPawn32& V,d32::PawnAdmission& Admission){
        auto* Pn=PS?PS->GetPawn():nullptr;auto* M=Pn?Pn->FindComponentByClass<UMoverComponent>():nullptr;auto* C=Pn?Pn->FindComponentByClass<UCapsuleComponent>():nullptr;
        const auto* SandboxPS=Cast<APWGv3SandboxPlayerState>(PS);
        if(!Pn||!M||!C||!SandboxPS||SandboxPS->PawnEpoch<=0||SandboxPS->ConnectionId.IsEmpty()||!Pn->HasAuthority()||!Pn->GetController()||M->IsBackendAsync()||C->IsSimulatingPhysics()||FMath::Abs(Pn->GetActorLocation().Y)>.1||!C->GetUpVector().Equals(FVector::UpVector,.001)||!PWGv3PhysicsRuntime::IsInstalled(*M))return false;
        const auto Mode=M->GetMovementModeName();if(Mode!=TEXT("Walking")&&Mode!=TEXT("Falling")&&Mode!=TEXT("Sliding"))return false;
        const auto* Native=M->GetSyncState().SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        if(!Native||Native->GetLocation_WorldSpace().ContainsNaN()||Native->GetVelocity_WorldSpace().ContainsNaN()||
            !Native->GetLocation_WorldSpace().Equals(C->GetComponentLocation(),.1)||!Native->GetVelocity_WorldSpace().Equals(M->GetVelocity(),.1)||FMath::Abs(Native->GetVelocity_WorldSpace().Y)>.1){
            UE_LOG(LogGP020C,Warning,TEXT("GP020D32_ACTIVATION_DENIED native_pose_or_identity pawn=%s epoch=%d sync_z=%.6f root_z=%.6f"),*GetNameSafe(Pn),SandboxPS->PawnEpoch,Native?Native->GetLocation_WorldSpace().Z:0.,C->GetComponentLocation().Z);return false;
        }
        V.Pawn=Pn;V.PlayerState=PS;V.Controller=Pn->GetController();V.bLocal=Pn->IsLocallyControlled();V.PlayerId=PS->GetPlayerId();V.PawnEpoch=SandboxPS->PawnEpoch;
        if(bJ3){
            auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
            if(!PC)return false;
            V.NativeIdentity=PWGv3J3UE::ObserveNativePossession(*PC);
            if(!J3NativeMatches(V))return false;
        }
        V.HX=C->GetScaledCapsuleRadius();V.HZ=C->GetScaledCapsuleHalfHeight();V.Key={Epoch,(Joint?Solver->highWater():NextId)+1};V.Input.pawn=V.LastApplied.pawn=V.Key;
        Admission={V.Key,Plane32(C->GetComponentLocation()),Plane32(Native->GetVelocity_WorldSpace()),V.HX,V.HZ,80};
        return true;
    }
    bool Init(APWGv3DynamicPlayground& Owner,const APWGv3SandboxGameState& GS,int32 FirstNative){
        Epoch=uint64_t(GS.ReadyEpoch)+1;Solver=MakeUnique<d32::World>(Epoch,4,16*1024*1024,121);
        if(Joint){
            if(!Joint->initialReady()||GS.bPersistenceEnabled||
               (bJ3?(Owner.GetNetMode()!=NM_ListenServer||GS.PlayerArray.Num()!=2):(Owner.GetNetMode()!=NM_Standalone||GS.PlayerArray.Num()!=1)))return false;
            // No legacy segments, startup ball, boxes or duplicate floor.
        }else{
            for(auto& S:P::SandboxFixture()){auto K=NewKey();if(!Solver->segment(K,{float(S.a.x),float(S.a.z)},{float(S.b.x),float(S.b.z)}))return false;Terrain.push_back(K);}
            if(!SpawnBox(-680,100,45,100,35)||!SpawnBox(-430,100,45,100,100)||!SpawnBox(-1555,100,45,100,100))return false;
            auto K=NewKey();if(!Solver->circle(K,{-1450,45},45,120)||!Solver->initialMotion(K,{500,0}))return false;
            Objects.Add({K,45,45,true});
        }
        TArray<APlayerState*> Players;for(const auto& PS:GS.PlayerArray)if(PS)Players.Add(PS.Get());
        Players.Sort([](const APlayerState& L,const APlayerState& R){return L.GetPlayerId()<R.GetPlayerId();});
        std::vector<d32::Key> Keys;
        for(auto* PS:Players){
            FPawn32 V;d32::PawnAdmission Admission;
            if(!DescribePawn(PS,V,Admission)||std::hypot(Admission.velocity.x,Admission.velocity.z)>3||
               Pawns.ContainsByPredicate([&](const FPawn32& X){return X.PlayerId==V.PlayerId;}))return false;
            if(!Solver->capsule(V.Key,Admission.position,V.HX,V.HZ,Admission.mass)||!Solver->setPawn(V.Key)||!Solver->initialMotion(V.Key,Admission.velocity))return false;
            if(Joint){
                const double Top=double(J1FloorBottom+J1FloorThickness)*10.;
                if(double(J1RemovalHalf)*10.<=V.HX+1.||Admission.position.z-V.HZ<Top||Admission.position.z-V.HZ>Top+100||
                   std::abs(Admission.position.x)+V.HX>=1280)return false; // actual spawn must fit declared floor
                UE_LOG(LogGP020C,Display,TEXT("J1_ACTUAL_ADMISSION radius_cm=%.3f half_cm=%.3f x=%.3f z=%.3f floor_top_cm=%.3f"),V.HX,V.HZ,Admission.position.x,Admission.position.z,Top);
            }else ++NextId;
            Pawns.Add(V);Keys.push_back(V.Key);
        }
        // Gate real native asset until approved bridge is present; never silently
        // substitute a derivative in a native acceptance run.
        bNativeRequested=FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32NativePendulum"));
        if(bNativeRequested&&(Joint||!PrepareNative(Owner)))return false;
        Session=MakeUnique<d32::Session>(*Solver,Epoch,std::move(Keys));
        Clock=MakeUnique<d32::Coordinator>(*Session,Epoch,FirstNative);
        if(Joint&&!Joint->attach(*Clock))return false;
        if(bJ3){
            if(Pawns.Num()!=2||Pawns[0].bLocal==Pawns[1].bLocal||
               !Cast<APWGv3SandboxController>(Pawns[0].Controller.Get())||!Cast<APWGv3SandboxController>(Pawns[1].Controller.Get()))return false;
            const auto roster=J3Roster();const int host=Pawns[0].bLocal?0:1;
            J3Members=std::make_unique<d32::terrain::j3::Membership>(roster[host],roster[1-host]);
        }
        UE_LOG(LogGP020C,Display,TEXT("GP020D32_DOMAIN_ORIGIN epoch=%llu first_native=%d rate_num=60 rate_den=1"),(unsigned long long)Epoch,FirstNative);
        return true;
    }
    // Authority logout only enqueues; the next domain-owned NP frame commits.
    void QueueLogout(AController* Exiting){
        if(!Exiting||!Clock)return;
        if(Joint){
            if(!bJ3){Joint->stop();return;}
            // APlayerController::Destroyed may already have destroyed its
            // pawn before AController::Destroyed broadcasts Logout. Compare
            // the original UObject index+serial, not a dereferenced weak
            // pointer or a self-asserted player ID from the departing actor.
            const TWeakObjectPtr<AController> Identity(Exiting);
            const auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Controller.HasSameIndexAndSerialNumber(Identity);});
            if(!V)return; // unrelated controller, no authority to alter membership
            if(!J3Members||V->bLocal){if(J3Members)J3Members->close();Joint->stop();return;}
            using Phase=d32::terrain::j3::MembershipPhase;
            if(J3Members->phase()==Phase::Departing)return; // duplicate event
            const bool hadPendingEdit=Joint->busy();
            if(!J3Members->begin(*Clock,*Joint,uint64_t(V->PlayerId),uint64_t(V->PawnEpoch),V->Key)){
                J3Members->close();Joint->stop();return;
            }
            J3DepartedState=V->PlayerState;
            if(J3Peer){J3Peer->Close();J3Peer.reset();}
            PendingRetire.push_back(V->Key);
            // Any uncommitted edit was explicitly cancelled before retirement.
            // A committed edit remains canonical; its departed-pawn diagnostic
            // cannot be completed, and must not stop the remaining player.
            if(hadPendingEdit||J2SupportPawn==V->Key){
                UE_LOG(LogGP020C,Display,TEXT("J3_MEMBERSHIP_SUPPORT_AUDIT_RETIRED pending_edit=%d"),int32(hadPendingEdit));
                J2SupportFeature.reset();J2SupportLease.reset();J2SupportPawn={};
            }
            UE_LOG(LogGP020C,Display,TEXT("J3_MEMBERSHIP_DEPARTING player=%d generation=%d frame=%llu cancelled_edit=%d"),
                V->PlayerId,V->PawnEpoch,(unsigned long long)Session->tick(),int32(hadPendingEdit));
            return;
        }
        auto* PS=Exiting->GetPlayerState<APlayerState>();
        auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Controller.Get()==Exiting&&(!PS||X.PlayerState.Get()==PS);});
        if(!V||std::find(PendingRetire.begin(),PendingRetire.end(),V->Key)!=PendingRetire.end())return;
        if(!Clock->queueRetire(V->Key)){UE_LOG(LogGP020C,Warning,TEXT("GP020D32_LOGOUT_REFUSED final_member_or_closed"));return;}
        PendingRetire.push_back(V->Key);
        UE_LOG(LogGP020C,Display,TEXT("GP020D32_LOGOUT_QUEUED player_id=%d frame=%llu"),V->PlayerId,(unsigned long long)Session->tick());
    }
    bool SealForFixtureReset(){
        if(!Clock||!Clock->healthy())return false;
        const auto At=Session->tick();std::vector<d32::Event> Events;
        if(!Clock->seal(Events))return false;
        UE_LOG(LogGP020C,Display,TEXT("GP020D32_RESET_SEAL epoch=%llu app_frame=%llu players=%d confirmed_events=%d"),(unsigned long long)Epoch,(unsigned long long)At,Pawns.Num(),int32(Events.size()));
        return true;
    }
    bool IsMember(APawn* Pawn)const{return Pawns.ContainsByPredicate([&](const FPawn32& V){return V.Pawn.Get()==Pawn;});}
    // Only run on the domain NP clock before Mover. A late arrival is held
    // unowned until its actual native pose and identity are valid; no guessed
    // spawn and no K or Chaos substitute. A departing member is never reused.
    bool J3KnownPlayers(const APWGv3SandboxGameState& GS)const{
        if(!J3Members)return false;
        using Phase=d32::terrain::j3::MembershipPhase;
        const auto phase=J3Members->phase();
        if(phase==Phase::Closed)return false;
        // Logout notification may precede PlayerArray removal. Only the exact
        // old PlayerState can linger; a different connection is not admitted.
        int host=0,remote=0;
        for(const auto& PS:GS.PlayerArray){
            if(!PS)return false;
            const auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.PlayerState.Get()==PS.Get();});
            if(V&&V->bLocal){++host;continue;}
            if((V&&!V->bLocal)||(phase!=Phase::Pair&&J3DepartedState.IsValid()&&J3DepartedState.Get()==PS.Get())){++remote;continue;}
            return false;
        }
        if(host!=1||remote>1)return false;
        return phase==Phase::Pair?(Pawns.Num()==2&&remote==1&&PendingRetire.empty()):
            phase==Phase::Departing?(Pawns.Num()==2&&PendingRetire.size()==1):(Pawns.Num()==1&&PendingRetire.empty());
    }
    bool AdmitReadyPlayers(const APWGv3SandboxGameState& GS){
        if(Joint)return bJ3?J3KnownPlayers(GS):PendingRetire.empty()&&GS.PlayerArray.Num()==Pawns.Num();
        if(!PendingRetire.empty())return true; // retirement barrier first
        TArray<APlayerState*> Players;for(const auto& PS:GS.PlayerArray)if(PS)Players.Add(PS.Get());
        Players.Sort([](const APlayerState& L,const APlayerState& R){return L.GetPlayerId()<R.GetPlayerId();});
        for(auto* PS:Players){
            if(Pawns.ContainsByPredicate([&](const FPawn32& V){return V.PlayerState.Get()==PS;}))continue;
            if(Pawns.Num()>=8||bNativeRequested)continue;
            FPawn32 V;d32::PawnAdmission Admission;
            if(!DescribePawn(PS,V,Admission)||Pawns.ContainsByPredicate([&](const FPawn32& X){return X.PlayerId==V.PlayerId;}))continue;
            std::vector<d32::Event> Events;
            if(!Clock->join(Admission,Events)){if(!Clock->healthy())return false;continue;}
            ++NextId;Pawns.Add(V);
            UE_LOG(LogGP020C,Display,TEXT("GP020D32_JOIN_BOUNDARY frame=%llu player_id=%d pawn_epoch=%d revision=%llu confirmed_events=%d"),(unsigned long long)Session->tick(),V.PlayerId,V.PawnEpoch,(unsigned long long)Session->rev(),int32(Events.size()));
        }
        return true;
    }
    // Existing primitive transport unchanged. Prepare real authority closure
    // before introducing a new wire version.
    std::optional<d32::topology::Registry> AuthorityRegistry(){
        d32::topology::Registry R;R.geometryRevision=1;R.originId=1;R.terrain=Terrain;
        for(const auto& O:Objects)R.bodies.push_back(O.Key);
        for(const auto& V:Pawns){
            if(V.PlayerId<=0||V.PawnEpoch<=0||(bJ3&&!J3NativeMatches(V)))return {};
            R.bodies.push_back(V.Key);
            R.members.push_back({uint64_t(V.PlayerId),uint64_t(V.PawnEpoch),V.Key,0,V.LastApplied,V.LastCommandFrame});
        }
        if(bNativeRequested){
            R.bodies.push_back(Anchor);R.joints={HingeA,HingeB};
            R.groups.push_back({Anchor.id,d32::topology::Assembly::NativePendulum,{Anchor,Rod,Bob},{HingeA,HingeB}});
        }
        return R;
    }
    std::optional<d32::topology::Seed> CaptureAuthorityReceipt(const FPawn32& Own){
        auto R=AuthorityRegistry();if(!Clock||Own.PlayerId<=0||!R)return {};
        if(Joint){auto Packet=Joint->capture(std::move(*R),uint64_t(Own.PlayerId));if(!Packet)return {};return std::move(Packet->seed);}
        return d32::topology::AuthorityReceipt::capture(*Clock,*R,uint64_t(Own.PlayerId));
    }
    bool MakeSeed(const FPawn32& Own,FPWGv3D32SyncState& Seed){
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3D4AuthorityReceiptProbe"))){
            auto Receipt=CaptureAuthorityReceipt(Own);
            if(!Receipt){UE_LOG(LogGP020C,Error,TEXT("GP020D4_AUTHORITY_RECEIPT_REJECTED"));return false;}
            UE_LOG(LogGP020C,Display,TEXT("GP020D4_AUTHORITY_RECEIPT frame=%llu revision=%llu player=%llu terrain=%d bodies=%d joints=%d members=%d"),Receipt->frame,Receipt->revision,Receipt->ownPlayer,int32(Receipt->segments.size()),int32(Receipt->bodies.size()),int32(Receipt->joints.size()),int32(Receipt->members.size()));
        }
        if(Joint&&bJ3){
            auto R=AuthorityRegistry();if(!R)return false;
            auto p=Joint->capture(std::move(*R),uint64_t(Own.PlayerId));
            auto bytes=p?d32::wire::encode(*p):std::nullopt;
            if(!bytes||p->seed.frame>uint64_t(MAX_int32)||p->seed.revision>uint64_t(MAX_int32)||
               p->seed.geometryRevision>uint64_t(MAX_int32)||Own.Key.id>uint64_t(MAX_int32))return false;
            Seed.ProtocolVersion=3;Seed.Epoch=int32(p->seed.epoch);Seed.Frame=int32(p->seed.frame);Seed.NativeOrigin=int32(p->seed.nativeOrigin);
            Seed.Revision=int32(p->seed.revision);Seed.GeometryRevision=int32(p->seed.geometryRevision);Seed.OwnId=int32(Own.Key.id);
            Seed.bAuthorityBundle=true;Seed.PendingTarget=Own.Input.targetX;Seed.PendingJump=Own.Input.jump;Seed.bPendingActive=Own.Input.active;
            Seed.J3Topology.Append(bytes->data(),int32(bytes->size()));return Seed.Valid();
        }
        if(Joint||bNativeRequested||Objects.Num()!=4||Pawns.Num()<1)return false; // primitive closure only; never cut native joints
        Seed.Epoch=int32(Epoch);Seed.Frame=int32(Session->tick());Seed.NativeOrigin=int32(Clock->origin());Seed.Revision=int32(Session->rev());Seed.OwnId=int32(Own.Key.id);Seed.GeometryRevision=1;Seed.bAuthorityBundle=true;
        Seed.PendingTarget=Own.Input.targetX;Seed.PendingJump=Own.Input.jump;Seed.bPendingActive=Own.Input.active;
        auto Fill=[&](d32::Key K,FPWGv3D32BodySeed& B){auto V=Solver->pose(K);B.Id=int32(K.id);B.Position=Vector32(V.p);B.Velocity=Vector32(V.v);B.Mass=b2Body_GetMass(Solver->nativeBody(K));B.Angle=V.angle;B.Omega=V.omega;};
        for(const auto& O:Objects){FPWGv3D32BodySeed B;Fill(O.Key,B);B.Kind=O.bBall?1:0;B.HX=O.HX;B.HZ=O.HZ;Seed.Bodies.Add(B);}
        for(const auto& V:Pawns){
            FPWGv3D32BodySeed B;Fill(V.Key,B);B.Kind=2;B.HX=V.HX;B.HZ=V.HZ;B.Target=V.LastApplied.targetX;B.Jump=V.LastApplied.jump;B.bActive=V.LastApplied.active;B.LastCommandFrame=int32(V.LastCommandFrame);Seed.Bodies.Add(B);}
        Seed.Bodies.Sort([](const auto& L,const auto& R){return L.Id<R.Id;});return Seed.Valid();
    }
    bool Resolve(UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,A::FResolvedTick& R,FPWGv3D32SyncState& Seed){
        auto* Pn=Cast<APawn>(M.GetOwner());auto* C=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
        const auto* S=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const int32 F=Params.TimeStep.ServerFrame;
        auto Reject=[&](const TCHAR* Why){UE_LOG(LogGP020C,Error,TEXT("GP020D32_RESOLVE_DENY reason=%s pawn=%s native_frame=%d step_ms=%.3f app_frame=%llu resim=%d"),Why,*GetNameSafe(Pn),F,Params.TimeStep.StepMs,(unsigned long long)(Session?Session->tick():0),int32(Params.TimeStep.bIsResimulating));return false;};
        const auto* CurrentGS=M.GetWorld()->GetGameState<APWGv3SandboxGameState>();
        if(!CurrentGS||!CurrentGS->bFixtureReady||uint64_t(CurrentGS->ReadyEpoch)+1!=Epoch)return Reject(TEXT("stale_fixture_epoch"));
        auto* Slot=Pawns.FindByPredicate([&](const FPawn32& V){return V.Pawn.Get()==Pn;});
        if(!Slot||!C||!S||!Clock||!Clock->healthy()||!Pn||!Pn->HasAuthority()||Params.TimeStep.bIsResimulating||F<0||int64_t(F)+1!=Clock->nextNative()||Session->tick()==0)return Reject(TEXT("context_or_native_clock"));
        const auto* PS=Pn->GetPlayerState<APWGv3SandboxPlayerState>();
        if(!PS||Slot->PlayerState.Get()!=PS||Slot->PawnEpoch!=PS->PawnEpoch||!FMath::IsNearlyEqual(Slot->HX,C->GetScaledCapsuleRadius(),.01f)||!FMath::IsNearlyEqual(Slot->HZ,C->GetScaledCapsuleHalfHeight(),.01f))return Reject(TEXT("owner_identity_or_shape"));
        if(bJ3&&!J3NativeMatches(*Slot))return Reject(TEXT("native_owner_incarnation"));
        // NP fixed tick floors 1000/60 to 16 integer ms for its Mover command.
        // Its real clock accumulates 16.6667 ms. No variable-dt tolerance.
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32FixedNP"))||Params.TimeStep.StepMs!=16.)return Reject(TEXT("not_fixed_np_60"));
        const FVector Pos=S->GetLocation_WorldSpace(),Intent=Params.ProposedMove.LinearVelocity;
        if(Pos.ContainsNaN()||Intent.ContainsNaN()||FMath::Abs(Pos.Y)>.1||!Pos.Equals(C->GetComponentLocation(),.1))return Reject(TEXT("pose_or_intent"));
        auto G=Solver->ground(Slot->Key);
        // Original GenerateMove owns proposed velocity. The adapter receives
        // support-relative intent; do not add support carry a second time.
        float Target=float(Intent.X);bool bActive=Params.ProposedMove.bHasDirIntent&&FMath::Abs(Params.ProposedMove.DirectionIntent.X)>.01;
        if(!bActive)Target=0;
        float Jump=G.support.id&&Intent.Z>50?float(Intent.Z):0;
        if(Joint&&!JointInteractive()){Target=0;Jump=0;bActive=false;}
        d32::Input In{Slot->Key,Target,Jump,bActive};
        // Mover sees the already committed current domain tick. Its AST
        // intent is for the next NP output frame, regardless of pawn order.
        const auto Status=Clock->submit(int64_t(F)+1,In);
        if(Status!=d32::SubmitResult::Accepted&&Status!=d32::SubmitResult::Duplicate)return Reject(TEXT("input_rejected"));
        Slot->LastNativeFrame=F;Slot->Input=In;
        const auto Pose=Solver->pose(Slot->Key);
        Slot->CommittedFrame=int32(Session->tick());Slot->CommittedPosition=Vector32(Pose.p);
        R.Start=A::ToPlane(Pos);R.Move.valid=true;R.Move.center={Pose.p.x,Pose.p.z};R.Move.velocity={Pose.v.x,Pose.v.z};R.Move.displacement=R.Move.center-R.Start;
        if(G.support.id&&G.nz>=MinGroundNormal){R.Move.ground.hit=true;R.Move.ground.key={G.support.id,uint32_t(Session->rev())};R.Move.ground.normal={G.nx,G.nz};R.Move.ground.point={G.point.x,G.point.z};R.Move.ground.bodyVelocity={G.pointVelocity.x,G.pointVelocity.z};}
        R.AngularVelocity=Params.ProposedMove.AngularVelocityDegrees;
        R.TargetRotation=UMovementUtils::ApplyAngularVelocityToRotator(S->GetOrientation_WorldSpace(),R.AngularVelocity,Params.TimeStep.StepMs*.001).Quaternion();
        R.TargetRotation=FRotationMatrix::MakeFromZX(FVector::UpVector,R.TargetRotation.GetForwardVector()).ToQuat();
        R.Substeps=4;R.Revision=int32(Session->rev());R.bReady=true;
        if((!Joint||bJ3)&&!MakeSeed(*Slot,Seed))return Reject(TEXT("seed")); // J2 standalone remains seed-free
        return true;
    }
    // Called by the independent authority-only NP model, before any Mover
    // model at the same fixed output frame. Actor Tick never advances physics.
    bool StepDomain(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        if(!Clock||!Clock->healthy()||int64_t(NativeFrame)!=Clock->nextNative()||!GS.bFixtureReady||uint64_t(GS.ReadyEpoch)+1!=Epoch||!AdmitReadyPlayers(GS))return false;
        const uint64_t Next=Session->tick()+1;
        for(auto& V:Pawns){
            if(std::find(PendingRetire.begin(),PendingRetire.end(),V.Key)!=PendingRetire.end())continue;
            auto* Pn=V.Pawn.Get();auto* M=Pn?Pn->FindComponentByClass<UMoverComponent>():nullptr;
            const auto* PS=Pn?Pn->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
            if(!Pn||!Pn->HasAuthority()||!Pn->GetController()||!M||!PS||PS!=V.PlayerState.Get()||PS->PawnEpoch!=V.PawnEpoch)return false;
            if(bJ3&&!J3NativeMatches(V))return false;
            const auto Mode=M->GetMovementModeName();
            if(Mode!=TEXT("Walking")&&Mode!=TEXT("Falling")&&Mode!=TEXT("Sliding"))return false; // explicit ownership gate; no dual solver
        }
        // Bounded fixture telemetry: ordered pair list, no per-pawn solver step.
        PairSamples.clear();
        for(auto& Pn:Pawns){
            for(auto& O:Objects)if(O.Key!=Rod)PairSamples.push_back({Pn.Key,O.Key});
            for(auto T:Terrain)PairSamples.push_back({Pn.Key,T});
        }
        for(int32 I=0;I<Pawns.Num();++I)for(int32 J=I+1;J<Pawns.Num();++J)PairSamples.push_back({Pawns[I].Key,Pawns[J].Key});
        for(auto& O:Objects)if(O.Key!=Rod)for(auto T:Terrain)PairSamples.push_back({O.Key,T});
        std::vector<d32::Event> MembershipEvents;
        bool bJointChanged=false;
        if(Joint){
            const bool Inject=bJ2RejectNext&&Joint->readyForCommit();
            auto Step=Joint->step(NativeFrame,MembershipEvents,&DriveSamples,&PairSamples,Inject);
            if(Inject){bJ2RejectNext=false;bJ2RejectionUsed=true;
                UE_LOG(LogGP020C,Display,TEXT("J2_NEGATIVE_REMOVAL frame=%llu code=%d committed=%d stepped=%d"),(unsigned long long)Next,int32(Step.code),int32(Step.committed),int32(Step.stepped));
                if(Step.committed||Step.code!=pwg::j1::Code::Invalid)return false;
            }
            if(!Step.stepped||!Joint->healthy())return false;
            auto Active=Joint->bundle();if(!Active)return false;
            Terrain=Active->keys;bJointChanged=Step.committed;
        }else if(!Clock->advance(NativeFrame,MembershipEvents,&DriveSamples,&PairSamples))return false;
        const bool bJ3Retiring=bJ3&&!PendingRetire.empty();
        if(bJ3Retiring&&(!J3Members||!J3Members->finish(*Clock,*Joint)))return false;
        if(!PendingRetire.empty()){
            Pawns.RemoveAll([&](const FPawn32& V){return std::find(PendingRetire.begin(),PendingRetire.end(),V.Key)!=PendingRetire.end();});
            PendingRetire.clear();
            UE_LOG(LogGP020C,Display,TEXT("GP020D32_LOGOUT_BOUNDARY frame=%llu revision=%llu players=%d confirmed_events=%d"),(unsigned long long)(Next-1),(unsigned long long)Session->rev(),Pawns.Num(),int32(MembershipEvents.size()));
        }
        int32 Missing=0;
        for(auto& V:Pawns){
            const auto& Used=Clock->lastUsed();auto It=std::find_if(Used.begin(),Used.end(),[&](const auto& U){return U.input.pawn==V.Key;});
            if(It==Used.end())return false;
            V.LastApplied=It->input;V.LastUsedNativeFrame=It->nativeFrame;V.bMissing=It->missing;Missing+=It->missing;
            if(!It->missing)V.LastCommandFrame=Next;
        }
        if(bJ3Retiring){
            if(Pawns.Num()!=1||!Pawns[0].bLocal)return false;
            if(!J3RemovalGate)J3RemovalGate=std::make_unique<d32::terrain::j3::RemovalAuthority>(*Joint,
                d32::terrain::j3::Roster{J3Members->host(),J3Members->remote()},J1FloorBottom,J1FloorThickness,J1RemovalHalf);
            auto Registry=AuthorityRegistry();const auto& Remote=J3Members->remote();
            if(!Registry||!J3RemovalGate->retire({Remote.player,Remote.generation,Remote.capsule},std::move(*Registry)))return false;
            UE_LOG(LogGP020C,Display,TEXT("J3_MEMBERSHIP_HOST_ONLY frame=%llu revision=%llu tx=%llu retired=%llu"),
                (unsigned long long)Next,(unsigned long long)Session->rev(),
                (unsigned long long)Joint->bundle()->bound->id.content.nextTx,(unsigned long long)Remote.capsule.id);
        }
        if(Joint){
            const int32 Expected=bJ3&&J3Members&&J3Members->phase()==d32::terrain::j3::MembershipPhase::Pair?2:1;
            if(Pawns.Num()!=Expected)return false;
            for(const auto& V:Pawns){
                auto Registry=AuthorityRegistry();if(!Registry||V.PlayerId<=0)return false;
                auto Receipt=Joint->capture(std::move(*Registry),uint64_t(V.PlayerId));
                auto Bytes=Receipt?d32::wire::encode(*Receipt):std::nullopt;
                if(!Bytes)return false;
                if(bJointChanged||Next%15==0){
                    if(bJ3){UE_LOG(LogGP020C,Display,TEXT("J3_AUTHORITY_RECEIPT player=%d frame=%llu geometry=%llu tx=%llu activation=%llu interactive=%d"),V.PlayerId,(unsigned long long)Next,(unsigned long long)Receipt->seed.geometryRevision,(unsigned long long)Receipt->geometry.transaction,(unsigned long long)Receipt->geometry.activationTick,int32(JointInteractive()));}
                    else {UE_LOG(LogGP020C,Display,TEXT("J1_AUTHORITY_RECEIPT frame=%llu geometry=%llu tx=%llu activation=%llu colliders=%d bytes=%d interactive=%d"),(unsigned long long)Next,(unsigned long long)Receipt->seed.geometryRevision,(unsigned long long)Receipt->geometry.transaction,(unsigned long long)Receipt->geometry.activationTick,int32(Terrain.size()),int32(Bytes->size()),int32(Joint->interactive()));}
                }
            }
        }
        UE_LOG(LogGP020C,Display,TEXT("GP020D32_COMMON frame=%llu native_frame=%d players=%d missing=%d total_missing=%llu"),(unsigned long long)Next,NativeFrame,Pawns.Num(),Missing,(unsigned long long)Clock->missing());
        for(auto& P:PairSamples)if(P.contact.points||P.contact.minSepCm<0)UE_LOG(LogGP020C,Display,TEXT("GP020D32_PAIR epoch=%llu frame=%llu a=%llu b=%llu points=%d impulse_ns=%.6f min_sep_cm=%.6f peak_b_cmps=%.6f"),(unsigned long long)Epoch,(unsigned long long)Next,(unsigned long long)P.a.id,(unsigned long long)P.b.id,P.contact.points,P.contact.impulse,P.contact.minSepCm,P.peakSpeedB);
        // Real owner journal replay probe, same inputs, no client-controlled correction.
        if(!Joint&&!bReplayDone&&Next==120&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32ReplayProbe"))){
            if(Session->confirmedTick()>=91){bReplayDone=true;UE_LOG(LogGP020C,Warning,TEXT("GP020D32_REPLAY_NOT_RUN membership_boundary"));}else{
            d32::Input Input;auto Before=Session->hash();std::vector<uint64_t> Hashes;
            if(!Session->recordedInput(91,Pawns[0].Key,Input)||!Session->correct(91,Input,&Hashes)||Hashes.size()!=30||Session->hash()!=Before)return false;
            bReplayDone=true;UE_LOG(LogGP020C,Display,TEXT("GP020D32_REPLAY frames=30 match=1 epoch=%llu frame=%llu"),(unsigned long long)Epoch,(unsigned long long)Next);
            }
        }
        if(Next>60&&Next-60>=Session->confirmedTick()){auto Events=Session->confirm(Next-60);if(!Events.empty())UE_LOG(LogGP020C,Display,TEXT("GP020D32_CONFIRMED events=%d through=%llu"),int32(Events.size()),(unsigned long long)(Next-60));}
        if(bNativeRequested&&(!Pendulum.IsValid()||!Payload.IsValid()||!PresentNative()))return false;
        return true;
    }
    void Publish(int32& Seq,int32& Bodies,int32& Contacts,TArray<FPWGv3DynamicSample>& Samples){
        Seq=int32(Session->tick());Samples.Reset();Contacts=0;
        auto Fill=[&](d32::Key Key,FPWGv3DynamicSample& S){auto P=Solver->pose(Key);S.Id=int32(Key.id);S.Position=Vector32(P.p);S.Velocity=Vector32(P.v);S.Angle=P.angle;S.AngularVelocity=P.omega;S.SnapshotSequence=Seq;S.WorldFrame=Seq;S.WorldRevision=int32(Session->rev());S.WorldEpoch=int32(Epoch);S.Mass=b2Body_GetMass(Solver->nativeBody(Key));if(Key==Rod)S.JointErrorCm=Solver->jointErrorCm(HingeA);if(Key==Bob)S.JointErrorCm=Solver->jointErrorCm(HingeB);auto G=Solver->ground(Key);S.SupportId=int32(G.support.id);
            for(auto& D:DriveSamples)if(D.pawn==Key){S.PeakForceN=FMath::Max(S.PeakForceN,FMath::Abs(D.impulse)*240.f);S.PeakBudgetN=FMath::Max(S.PeakBudgetN,D.budget);S.DriveApplied+=D.impulse;S.DriveBudget+=D.budget/240.f;}
            for(auto& Pair:PairSamples)if(Pair.a==Key||Pair.b==Key){S.Contacts+=Pair.contact.points;S.Impulse+=Pair.contact.impulse;S.MinSeparation=FMath::Min(S.MinSeparation,Pair.contact.minSepCm*.01f);if(Pair.b==Key)S.PeakSpeedCm=FMath::Max(S.PeakSpeedCm,Pair.peakSpeedB);}
        };
        for(auto& V:Objects){FPWGv3DynamicSample S;Fill(V.Key,S);S.HalfX=V.HX;S.HalfZ=V.HZ;S.bBall=V.bBall;Samples.Add(S);}
        for(auto& V:Pawns){FPWGv3DynamicSample S;Fill(V.Key,S);S.bPawn=true;S.PlayerId=V.PlayerId;S.bDriveIntent=V.LastApplied.active;S.TargetX=V.LastApplied.targetX*.01f;S.CommittedWorldFrame=V.CommittedFrame;S.NativeFrame=V.LastNativeFrame;S.CommittedPosition=V.CommittedPosition;Samples.Add(S);}
        Bodies=Samples.Num()+int32(Terrain.size())+(bNativeRequested?1:0);for(auto& P:PairSamples)Contacts+=P.contact.points;
    }
    // Conditional factory. The parent asset hook is NOT currently available/proven.
    // The following branch is deliberately unreachable without the reviewed exact
    // payload contract; no native default actor is spawned as a substitute.
    bool PrepareNative(APWGv3DynamicPlayground& Owner){
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32NativePayloadApproved"))){UE_LOG(LogGP020C,Error,TEXT("GP020D32_NATIVE_PAYLOAD_APPROVAL_REQUIRED"));return false;}
        auto* Cls=LoadClass<AActor>(nullptr,TEXT("/Game/POIKit/Underground/Actors/BP_Pendulum.BP_Pendulum_C"));
        if(!Cls||!Cls->FindFunctionByName(TEXT("ConfigureExternalPlanarPrepared"))||!Cls->FindFunctionByName(TEXT("PublishExternalPlanarPose"))){UE_LOG(LogGP020C,Error,TEXT("GP020D32_NATIVE_HOOK_NOT_APPLIED"));return false;}
        auto* Def=Cls->GetDefaultObject<AActor>();auto* PayloadProp=FindFProperty<FClassProperty>(Cls,TEXT("PayloadClass"));
        auto* LengthProp=FindFProperty<FFloatProperty>(Cls,TEXT("Length"));auto* SpeedProp=FindFProperty<FFloatProperty>(Cls,TEXT("InitialSpeed"));
        auto* MotorProp=FindFProperty<FBoolProperty>(Cls,TEXT("bTestMotor"));
        auto* PayloadClass=PayloadProp?Cast<UClass>(PayloadProp->GetObjectPropertyValue_InContainer(Def)):nullptr;
        if(!PayloadClass||!PayloadClass->FindFunctionByName(TEXT("PrepareExternalPlanarPayload"))||!PayloadClass->FindFunctionByName(TEXT("IsExternalPlanarPayloadPrepared"))||!PayloadClass->FindFunctionByName(TEXT("GetExternalPlanarBoxDescriptor"))){UE_LOG(LogGP020C,Error,TEXT("GP020D32_PAYLOAD_PREACTIVATION_MISSING"));return false;}
        if(!LengthProp||!SpeedProp||!MotorProp||MotorProp->GetPropertyValue_InContainer(Def))return false;
        float L=LengthProp->GetPropertyValue_InContainer(Def),Speed=SpeedProp->GetPropertyValue_InContainer(Def);
        if(!FMath::IsFinite(L)||L<100||L>1000||!FMath::IsFinite(Speed)||Speed<0||Speed>200)return false;
        const float X=-1050.f,Clearance=50.f;
        FTransform Initial(FQuat::Identity,FVector(X,0,500));
        auto* NativePayload=Owner.GetWorld()->SpawnActorDeferred<AActor>(PayloadClass,Initial,&Owner,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if(!NativePayload)return false;Payload=NativePayload;
        FCall32 Prepare(NativePayload,TEXT("PrepareExternalPlanarPayload"),1);
        FVector Extent;float Mass=0;
        if(!Prepare.Invoke(NativePayload)||!Descriptor32(NativePayload,Extent,Mass))return false;
        const float HX=float(Extent.X),HZ=float(Extent.Z),AnchorZ=L+2*HZ+Clearance;
        FTransform BobT(FQuat::Identity,FVector(X,0,HZ+Clearance));NativePayload->FinishSpawning(BobT);
        if(!IsValid(NativePayload)||!PreparedPayload32(NativePayload))return false;
        FVector AfterExtent;float AfterMass=0;auto* Body=Cast<UPrimitiveComponent>(NativePayload->GetRootComponent());
        if(!Body||!Descriptor32(NativePayload,AfterExtent,AfterMass)||!AfterExtent.Equals(Extent,.1)||!FMath::IsNearlyEqual(Mass,AfterMass,.01f)||
           !Body->Bounds.Origin.Equals(NativePayload->GetActorLocation(),1.)||!Body->Bounds.BoxExtent.Equals(Extent,1.)||
           !NativePayload->GetActorLocation().Equals(BobT.GetLocation(),.1))return false;
        PayloadScale=NativePayload->GetActorScale3D();
        // Atomic registration on the not-yet-active world. A failure destroys
        // the entire new solver/actors, never leaves an orphan body in live world.
        Anchor=NewKey();Rod=NewKey();Bob=NewKey();HingeA=NewKey();HingeB=NewKey();
        if(!Solver->box(Anchor,{X,AnchorZ},{5,5},0,true,0,true)||
           !Solver->box(Rod,{X,AnchorZ-L*.5f},{4,L*.5f},3,false,0,true)||
           !Solver->box(Bob,{X,HZ+Clearance},{HX,HZ},Mass,false,.25f)||
           !Solver->hinge(HingeA,Anchor,Rod,{0,0},{0,L*.5f})||
           !Solver->hinge(HingeB,Rod,Bob,{0,-L*.5f},{0,HZ})||
           !Solver->initialMotion(Rod,{Speed,0})||!Solver->initialMotion(Bob,{Speed,0}))return false;
        for(auto& Pn:Pawns)if(Solver->freshPair(Pn.Key,Bob)<-.1f)return false;
        for(auto& O:Objects)if(Solver->freshPair(O.Key,Bob)<-.1f)return false;
        for(auto T:Terrain)if(Solver->freshPair(Bob,T)<-.1f)return false;
        FTransform AnchorT(FQuat::Identity,FVector(X,0,AnchorZ));
        auto* Native=Owner.GetWorld()->SpawnActorDeferred<AActor>(Cls,AnchorT,&Owner,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if(!Native)return false;Pendulum=Native;
        FCall32 Configure(Native,TEXT("ConfigureExternalPlanarPrepared"),3);
        if(!Configure.Actor(TEXT("PreparedPayload"),NativePayload)||!Configure.Actor(TEXT("SolverOwner"),&Owner)||!Configure.Invoke(Native))return false;
        Native->FinishSpawning(AnchorT);
        if(!IsValid(Native)||!PreparedPayload32(NativePayload))return false;
        TArray<UStaticMeshComponent*> Meshes;Native->GetComponents(Meshes);bool Found=false;
        for(auto* M:Meshes)if(M&&M->GetFName()==TEXT("PhysicsRod")){if(M->IsSimulatingPhysics()||M->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)return false;RodScale=M->GetComponentTransform().GetScale3D();Found=true;}
        if(!Found)return false;
        Objects.Add({Rod,4,L*.5f,false});Objects.Add({Bob,HX,HZ,false});
        UE_LOG(LogGP020C,Display,TEXT("GP020D32_NATIVE_REGISTER rod=%llu bob=%llu mass=%.3f hx=%.3f hz=%.3f clearance=%.3f length=%.3f"),(unsigned long long)Rod.id,(unsigned long long)Bob.id,Mass,HX,HZ,Clearance,L);
        return true;
    }
    bool PresentNative(){
        auto* A=Pendulum.Get();auto* B=Payload.Get();
        if(!IsValid(A)||!IsValid(B)||!PreparedPayload32(B))return false;
        auto R=Solver->pose(Rod),P=Solver->pose(Bob);
        // Positive Box2D X/Z rotation maps to negative UE rotation about world Y.
        FTransform RT(FQuat(FVector(0,1,0),-R.angle),Vector32(R.p),RodScale);
        FTransform PT(FQuat(FVector(0,1,0),-P.angle),Vector32(P.p),PayloadScale);
        FCall32 Call(A,TEXT("PublishExternalPlanarPose"),7);
        return Call.Int(TEXT("Epoch"),int64(Epoch))&&Call.Int(TEXT("PairSequence"),int64(++PoseSequence))&&Call.Int(TEXT("SimFrame"),int64(Session->tick()))&&Call.Int(TEXT("Revision"),int64(Session->rev()))&&Call.Transform(TEXT("RodTransform"),RT)&&Call.Transform(TEXT("PayloadTransform"),PT)&&Call.Invoke(A);
    }
};

namespace {
// Frame-bound cold client reconstruction. No async actor sample is read,
// no authority mutation, no teleport, no extra substep, no shared cache.
// Only the local player's new command is known; remote intent is held from
// last completed frame, remote jumps are not invented. Full native snapshot
// transport/cache replay is still outside this scoped pilot.
EPWGv3D32PredictResult PredictPersistent32(d32::PredictionDomain& Domain,UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,const FPWGv3D32SyncState& Prior,A::FResolvedTick& R,FPWGv3D32SyncState& Seed){
    auto* C=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
    const auto* Sync=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
    using Result=EPWGv3D32PredictResult;
    if(!Prior.Valid()||!C||!Sync||!IsInGameThread()||M.GetOwner()->HasAuthority()||Params.TimeStep.StepMs!=16.)return Result::Rejected;
    if(int64(Prior.NativeOrigin)+Prior.Frame!=Params.TimeStep.ServerFrame)return Result::AwaitAuthority;
    const FVector Pos=Sync->GetLocation_WorldSpace(),Vel=Sync->GetVelocity_WorldSpace(),Intent=Params.ProposedMove.LinearVelocity;
    if(Pos.ContainsNaN()||Vel.ContainsNaN()||Intent.ContainsNaN()||FMath::Abs(Pos.Y)>.1)return Result::Rejected;
    if(!Pos.Equals(C->GetComponentLocation(),.1))return Result::Rejected; // cannot freeze an inconsistent native root
    d32::PredictionGeometry Geometry;Geometry.revision=uint64_t(Prior.GeometryRevision);
    uint64_t Id=0;
    for(const auto& S:P::SandboxFixture())Geometry.segments.push_back({++Id,{float(S.a.x),float(S.a.z)},{float(S.b.x),float(S.b.z)}});
    const d32::Key Own{uint64_t(Prior.Epoch),uint64_t(Prior.OwnId)};
    d32::PredictionSeed Input{uint64_t(Prior.Epoch),uint64_t(Prior.Frame),uint64_t(Prior.Revision),uint64_t(Prior.GeometryRevision),int64_t(Prior.NativeOrigin),Own};
    Input.pending={Own,Prior.PendingTarget,Prior.PendingJump,Prior.bPendingActive};
    Input.bodies.reserve(Prior.Bodies.Num());
    // Four stable fixture props precede all Pawns. Both peers must use the
    // exact pinned SandboxFixture. Reject partial closure or unknown native joints.
    if(Prior.Bodies.Num()<5)return Result::Rejected;
    for(int32 I=0;I<Prior.Bodies.Num();++I){
        const auto& B=Prior.Bodies[I];const d32::Key K{uint64_t(Prior.Epoch),uint64_t(B.Id)};const bool Local=K==Own;
        if(I<4){
            if(K.id!=Id+uint64_t(I)+1||B.Kind!=(I==3?1:0))return Result::Rejected;
        }else if(B.Kind!=2)return Result::Rejected;
        if(Local){
            if(!FMath::IsNearlyEqual(B.HX,C->GetScaledCapsuleRadius(),.01f)||!FMath::IsNearlyEqual(B.HZ,C->GetScaledCapsuleHalfHeight(),.01f))return Result::Rejected;
            if(!B.Position.Equals(Pos,.1)||!B.Velocity.Equals(Vel,.1))return Result::AwaitAuthority;
        }
        d32::PredictionBody Body{K,static_cast<d32::PredictionBody::Kind>(B.Kind),B.HX,B.HZ,B.Mass,{Plane32(B.Position),Plane32(B.Velocity),B.Angle,B.Omega}};
        if(B.Kind==2){Body.applied={K,B.Target,B.Jump,B.bActive};Body.lastCommand=uint64_t(B.LastCommandFrame);}
        Input.bodies.push_back(Body);
    }
    // Only the server-produced sync payload is marked authoritative; client
    // outputs clear it. Resimulation alone does not authorize an arbitrary seed.
    const double AlignStart=FPlatformTime::Seconds();
    const auto Alignment=Domain.align(Input,Geometry,Prior.bAuthorityBundle?d32::SeedOrigin::AuthorityCorrection:d32::SeedOrigin::LocalHistory);
    const double AlignUs=(FPlatformTime::Seconds()-AlignStart)*1e6;
    if(Alignment==d32::PredictionAlign::Rejected){
        UE_LOG(LogGP020C,Warning,TEXT("GP020D32_PREDICT_RESYNC_REQUIRED epoch=%d frame=%d revision=%d authority_bundle=%d"),Prior.Epoch,Prior.Frame,Prior.Revision,int32(Prior.bAuthorityBundle));return Result::AwaitAuthority;
    }
    d32::PredictionSeed Next;d32::ContactView G;
    const double StepStart=FPlatformTime::Seconds();
    if(!Domain.step(Input,Next,G))return Result::AwaitAuthority;
    const double StepUs=(FPlatformTime::Seconds()-StepStart)*1e6;
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3D4CostProbe")))
        UE_LOG(LogGP020C,Display,TEXT("GP020D4_COST phase=predict epoch=%d frame=%d native=%d resim=%d align=%d align_us=%.3f step_us=%.3f"),Prior.Epoch,int32(Next.frame),Params.TimeStep.ServerFrame,int32(Params.TimeStep.bIsResimulating),int32(Alignment),AlignUs,StepUs);
    const auto It=std::find_if(Next.bodies.begin(),Next.bodies.end(),[&](const auto& B){return B.key==Own;});
    if(It==Next.bodies.end())return Result::Rejected;
    const auto Pose=It->pose;
    R.Start=A::ToPlane(Pos);R.Move.valid=true;R.Move.center={Pose.p.x,Pose.p.z};R.Move.velocity={Pose.v.x,Pose.v.z};R.Move.displacement=R.Move.center-R.Start;
    if(G.support.id&&G.nz>=MinGroundNormal){R.Move.ground.hit=true;R.Move.ground.key={G.support.id,uint32_t(Prior.Revision)};R.Move.ground.normal={G.nx,G.nz};R.Move.ground.point={G.point.x,G.point.z};R.Move.ground.bodyVelocity={G.pointVelocity.x,G.pointVelocity.z};}
    R.AngularVelocity=Params.ProposedMove.AngularVelocityDegrees;
    R.TargetRotation=UMovementUtils::ApplyAngularVelocityToRotator(Sync->GetOrientation_WorldSpace(),R.AngularVelocity,Params.TimeStep.StepMs*.001).Quaternion();
    R.TargetRotation=FRotationMatrix::MakeFromZX(FVector::UpVector,R.TargetRotation.GetForwardVector()).ToQuat();R.Substeps=4;R.Revision=Prior.Revision;R.bReady=true;
    Seed=Prior;Seed.Frame=int32(Next.frame);Seed.bAuthorityBundle=false;Seed.LocalResyncTicks=0;Seed.bColdReseed=Alignment==d32::PredictionAlign::Reseeded;
    if(size_t(Seed.Bodies.Num())!=Next.bodies.size())return Result::Rejected;
    for(int32 I=0;I<Seed.Bodies.Num();++I){
        auto& B=Seed.Bodies[I];const auto& V=Next.bodies[size_t(I)];
        if(uint64_t(B.Id)!=V.key.id)return Result::Rejected;
        B.Position=Vector32(V.pose.p);B.Velocity=Vector32(V.pose.v);B.Angle=V.pose.angle;B.Omega=V.pose.omega;
        if(B.Kind==2){B.Target=V.applied.targetX;B.Jump=V.applied.jump;B.bActive=V.applied.active;B.LastCommandFrame=int32(V.lastCommand);}
    }
    Seed.bPendingActive=Params.ProposedMove.bHasDirIntent&&FMath::Abs(Params.ProposedMove.DirectionIntent.X)>.01;
    Seed.PendingTarget=Seed.bPendingActive?float(Intent.X):0;
    Seed.PendingJump=G.support.id&&Intent.Z>50?float(Intent.Z):0;
    const auto& Stats=Domain.metrics();
    if(Alignment!=d32::PredictionAlign::Reused||Params.TimeStep.ServerFrame%15==0)
        UE_LOG(LogGP020C,Display,TEXT("GP020D32_PREDICT_CACHE epoch=%d frame=%d native=%d align=%d steps=%llu rebuilds=%llu restores=%llu history_frames=%llu snapshot_bytes=%llu application_bytes=%llu native_bytes=%llu"),Seed.Epoch,Seed.Frame,Params.TimeStep.ServerFrame,int32(Alignment),(unsigned long long)Stats.steps,(unsigned long long)Stats.rebuilds,(unsigned long long)Stats.restores,(unsigned long long)Stats.historyFrames,(unsigned long long)Stats.snapshotBytes,(unsigned long long)Stats.applicationBytes,(unsigned long long)Stats.nativeBytes);
    return Seed.Valid()?Result::Solved:Result::Rejected;
}
}
// The only local J3 predicted world belongs to the actual autonomous pawn.
// Server membership is admitted independently of the NP physics payload and
// checked against real replicated PlayerStates and capsule descriptors.
struct FPWGv3J3Client {
    using Result=EPWGv3D32PredictResult;
    using Roster=d32::terrain::j3::Roster;
    using NativeRoster=d32::terrain::j3::ClientRosterObservation<PWGv3J3UE::FWeakNativeObject>;
    struct FObservedRoster { Roster Members{};NativeRoster Native{}; };
    const FPWGv3J3Admission Admission;
    TWeakObjectPtr<APWGv3SandboxController> Owner;
    TWeakObjectPtr<APawn> LocalPawn;
    NativeRoster NativePins;
    std::unique_ptr<PWGv3J3UE::FReplica> Replica;
    TSharedPtr<d32::terrain::j3::ExactReceiptInbox> ExactInbox=MakeShared<d32::terrain::j3::ExactReceiptInbox>();
    uint64_t ExactConfirmed=0;
    uint64_t AckedSerial=0,RequestedResyncSerial=0;
    bool bClosed=false;
    static std::optional<FObservedRoster> Describe(APWGv3SandboxController& PC,const FPWGv3J3Admission& A){
        if(!IsInGameThread()||!IsValid(&PC)||!IsValid(PC.GetWorld()))return {};
        const auto* GS=PC.GetWorld()->GetGameState<APWGv3SandboxGameState>();
        const auto* PS=PC.GetPlayerState<APWGv3SandboxPlayerState>();
        if(!A.Valid()||PC.GetNetMode()!=NM_Client||!PC.IsLocalController()||
           !GS||!GS->bFixtureReady||GS->bPersistenceEnabled||GS->PlayerArray.Num()!=2||
           int64(GS->ReadyEpoch)+1!=A.Epoch||GS->EffectiveSeed!=A.Seed||
           !PS||PS->GetPlayerId()!=A.Recipient||PS->ConnectionId.IsEmpty()||!PC.GetPawn()||
           PC.GetPawn()!=PS->GetPawn()||PC.GetPawn()->GetController()!=&PC||
           PC.GetPawn()->GetLocalRole()!=ROLE_AutonomousProxy)return {};
        int32 WorldId=0,B=0,T=0,H=0;
        if(!FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1WorldId="),WorldId)||WorldId!=A.World||
           !FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1FloorBottom="),B)||B!=A.Bottom||
           !FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1FloorThickness="),T)||T!=A.Thickness||
           !FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1RemovalHalfCells="),H)||H!=A.Half)return {};
        FObservedRoster R{};
        for(int32 I=0;I<2;++I){
            const auto& X=I?A.Second:A.First;
            APWGv3SandboxPlayerState* Member=nullptr;
            for(const auto& P:GS->PlayerArray)if(P&&P->GetPlayerId()==X.Player){if(Member)return {};Member=Cast<APWGv3SandboxPlayerState>(P.Get());}
            auto* Pawn=Member?Member->GetPawn():nullptr;
            const auto* Capsule=Pawn?Pawn->FindComponentByClass<UCapsuleComponent>():nullptr;
            const auto* Mover=Pawn?Pawn->FindComponentByClass<UMoverComponent>():nullptr;
            if(!IsValid(Member)||Member->PawnEpoch!=X.Generation||Member->ConnectionId.IsEmpty()||!IsValid(Pawn)||
               Member->GetWorld()!=PC.GetWorld()||Pawn->GetWorld()!=PC.GetWorld()||Pawn->GetPlayerState()!=Member||!Capsule||!Mover||
               Capsule->IsSimulatingPhysics()||!FMath::IsNearlyEqual(Capsule->GetScaledCapsuleRadius(),X.Radius,.01f)||
               !FMath::IsNearlyEqual(Capsule->GetScaledCapsuleHalfHeight(),X.Half,.01f)||X.Mass!=80.f||
               (X.Player==A.Recipient?(Pawn!=PC.GetPawn()||!PWGv3PhysicsRuntime::IsInstalled(*Mover)):Pawn==PC.GetPawn()))return {};
            R.Members[size_t(I)]={uint64_t(X.Player),uint64_t(X.Generation),{uint64_t(A.Epoch),uint64_t(X.Capsule)},X.Radius,X.Half,X.Mass};
            R.Native.members[size_t(I)]={uint64_t(Member->GetPlayerId()),uint64_t(Member->PawnEpoch),
                PWGv3J3UE::FWeakNativeObject(Member),PWGv3J3UE::FWeakNativeObject(Pawn),
                Pawn==PC.GetPawn()};
        }
        if(!R.Native.valid(uint64_t(A.Recipient)))return {};
        return R;
    }
    FPWGv3J3Client(APWGv3DynamicPlayground& World,APWGv3SandboxController& PC,FPWGv3J3Admission A):
        Admission(std::move(A)),Owner(&PC),LocalPawn(PC.GetPawn()){
        const auto Observed=Describe(PC,Admission);
        if(!Observed)throw std::invalid_argument("J3 actual client roster");
        NativePins=Observed->Native;
        namespace F=pwg::field;namespace C=d32::terrain::j3;
        F::Config Config;Config.world=uint64_t(Admission.World);Config.generatorVersion=1;Config.generatorHash=0x4a314632;
        Config.seed=uint64_t(uint32(Admission.Seed));Config.side=128;Config.cellCmNumerator=10;
        auto Registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        const auto& M=Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;
        C::TransferId Channel{uint64_t(Admission.World),uint64_t(Admission.Epoch),uint64_t(Admission.Epoch),uint64_t(M.Player),uint64_t(M.Generation),0,0};
        F::a2::j3wire::Identity Identity{Config,Registry,uint64_t(Admission.Epoch),uint64_t(Admission.Epoch),{{0,0},1,2}};
        Replica=std::make_unique<PWGv3J3UE::FReplica>(World,Channel,std::move(Identity),uint16_t(Admission.Bottom),uint16_t(Admission.Thickness),uint16_t(Admission.Half),
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3FaultInitialPart")),
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3FaultDeltaPart")));
    }
    std::optional<Roster> CurrentRoster()const{
        auto* PC=Owner.Get();
        if(bClosed||!PC||!PC->J3LocalWriterReady()||!LocalPawn.IsValid()||PC->GetPawn()!=LocalPawn.Get())return {};
        auto Observed=Describe(*PC,Admission);
        if(!Observed||!NativePins.matches(Observed->Native,uint64_t(Admission.Recipient)))return {};
        return Observed->Members;
    }
    bool Interactive()const{return Replica&&Replica->Interactive()&&bool(CurrentRoster());}
    bool RequestResync(){
        auto* PC=Owner.Get();const auto S=Replica->Serial();
        if(!PC||!S||S==RequestedResyncSerial||S>uint64_t(MAX_int64))return false;
        if(!Replica->PermitSnapshot())return false;
        RequestedResyncSerial=S;PC->ServerJ3Resync(int64(S));return true;
    }
    bool Part(APWGv3SandboxController& PC,const FPWGv3J3Part& P){
        namespace C=d32::terrain::j3;
        const auto& M=Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;
        auto R=CurrentRoster();
        if(Owner.Get()!=&PC||!R||!Replica->Healthy()||!P.HeaderValid(P.Payload.Num())||P.Digest.Num()!=32||!P.CutoverValid(P.Cutover.Num())||
           P.World!=Admission.World||P.Epoch!=Admission.Epoch||P.Recipient!=M.Player||P.Generation!=M.Generation)return false;
        C::PartHeader H{{uint64_t(P.World),uint64_t(P.Epoch),uint64_t(P.Epoch),uint64_t(P.Recipient),uint64_t(P.Generation),uint64_t(P.Serial),uint64_t(P.Transaction)},
            uint32_t(P.Total),P.Index,P.Count,{}};
        std::copy_n(P.Digest.GetData(),32,H.digest.begin());
        const auto S=Replica->Part(H,std::span<const uint8_t>(P.Payload.GetData(),size_t(P.Payload.Num())),
            std::span<const uint8_t>(P.Cutover.GetData(),size_t(P.Cutover.Num())),*R);
        if(S==C::PartStatus::Pending||S==C::PartStatus::Complete||S==C::PartStatus::Duplicate){
            PC.ServerJ3PartAck(P.Serial,P.Index);return true;
        }
        if(S==C::PartStatus::Stale)return true; // retired reliable parts drain without ACK or new allocation
        return RequestResync();
    }
    bool Pump(){
        auto R=CurrentRoster();auto* PC=Owner.Get();
        if(!R||!PC||!Replica->Healthy()){
            bClosed=true;Replica->CloseMembership();ExactInbox.Reset();return false;
        }
        using J=pwg::j1::Code;
        const auto C=Replica->Pump(*R);
        if(C==J::Poisoned){bClosed=true;Replica->CloseMembership();ExactInbox.Reset();return false;}
        if(C!=J::Ok&&C!=J::Pending&&C!=J::NotReady)return RequestResync();
        const auto S=Replica->InstalledSerial();auto Bound=Replica->Bound();
        if(S&&S>AckedSerial&&Bound){
            FString Digest;for(auto Byte:Bound->id.content.digest)Digest+=FString::Printf(TEXT("%02x"),uint32(Byte));
            UE_LOG(LogGP020C,Display,TEXT("J3_CLIENT_CONTENT tx=%llu digest=%s"),(unsigned long long)Bound->id.content.nextTx,*Digest);
            Replica->MarkInstalled();AckedSerial=S;PC->ServerJ3Installed(int64(S),int64(Bound->id.content.nextTx));
            UE_LOG(LogGP020C,Display,TEXT("J3_CLIENT_INSTALLED tx=%llu geometry=%llu activation=%llu serial=%llu"),
                (unsigned long long)Bound->id.content.nextTx,(unsigned long long)Bound->id.content.geometryRevision,
                (unsigned long long)Bound->id.activationTick,(unsigned long long)S);
        }
        return true;
    }
    Result Predict(UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,const FPWGv3D32SyncState& Prior,A::FResolvedTick& R,FPWGv3D32SyncState& Seed){
        auto roster=CurrentRoster();
        auto* C=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
        const auto* Sync=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        if(!roster||!C||!Sync||M.GetOwner()!=LocalPawn.Get()||Prior.ProtocolVersion!=3||
           Prior.Epoch!=Admission.Epoch||Params.TimeStep.StepMs!=16.)return Result::Rejected;
        const auto bytes=std::span<const uint8_t>(Prior.J3Topology.GetData(),size_t(Prior.J3Topology.Num()));
        // Feed authentic NP receipts while waiting for the field, before any
        // frame/pose checks for speculative motion. Never trust local history.
        if(Prior.bAuthorityBundle&&!Replica->Authority(bytes,*roster))return Result::AwaitAuthority;
        if(!Replica->PresentationReady()||int64(Prior.NativeOrigin)+Prior.Frame!=Params.TimeStep.ServerFrame||
           Prior.LocalResyncTicks>0)return Result::AwaitAuthority;
        const auto Packet=d32::wire::decode(bytes);if(!Packet)return Result::Rejected;
        const d32::Key Own{uint64_t(Prior.Epoch),uint64_t(Prior.OwnId)};
        const auto& ownMember=Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;
        if(Own.id!=uint64_t(ownMember.Capsule))return Result::Rejected;
        const auto Pos=Sync->GetLocation_WorldSpace(),Vel=Sync->GetVelocity_WorldSpace(),Intent=Params.ProposedMove.LinearVelocity;
        if(Pos.ContainsNaN()||Vel.ContainsNaN()||Intent.ContainsNaN()||FMath::Abs(Pos.Y)>.1||
           !Pos.Equals(C->GetComponentLocation(),.1))return Result::Rejected;
        const auto body=std::find_if(Packet->seed.bodies.begin(),Packet->seed.bodies.end(),[&](const auto& B){return B.key==Own;});
        if(body==Packet->seed.bodies.end()||!Vector32(body->pose.p).Equals(Pos,.1)||!Vector32(body->pose.v).Equals(Vel,.1))return Result::AwaitAuthority;
        if(!Replica->Align(bytes,*roster,Prior.bAuthorityBundle))return Result::AwaitAuthority;
        // Never advance the watermark during resimulation: a later observed
        // match must not invalidate earlier history the NP rollback is using.
        if(!Params.TimeStep.bIsResimulating&&!Prior.bAuthorityBundle){
            if(auto Observed=ExactInbox->takeThrough(uint64_t(Prior.Frame))){
                if(Replica->ConfirmExact(*Observed,*roster)){
                    ++ExactConfirmed;
                    if(ExactConfirmed==1||ExactConfirmed%60==0)
                        UE_LOG(LogGP020C,Display,TEXT("J3_EXACT_CONFIRMED count=%llu authority=%llu predicted=%d"),
                            (unsigned long long)ExactConfirmed,(unsigned long long)Replica->ConfirmedFrame(),Prior.Frame);
                }
            }
        }
        if(!Replica->Advance({Own,Prior.PendingTarget,Prior.PendingJump,Prior.bPendingActive},*roster))return Result::AwaitAuthority;
        const auto* Next=Replica->Gameplay(*roster);
        if(!Next||Next->frame!=uint64_t(Prior.Frame)+1)return Result::Rejected;
        const auto own=std::find_if(Next->bodies.begin(),Next->bodies.end(),[&](const auto& B){return B.key==Own;});
        if(own==Next->bodies.end())return Result::Rejected;
        const auto G=Replica->Ground(Own,*roster);const auto Pose=own->pose;
        R.Start=A::ToPlane(Pos);R.Move.valid=true;R.Move.center={Pose.p.x,Pose.p.z};R.Move.velocity={Pose.v.x,Pose.v.z};R.Move.displacement=R.Move.center-R.Start;
        if(G.support.id&&G.nz>=MinGroundNormal){R.Move.ground.hit=true;R.Move.ground.key={G.support.id,uint32_t(Next->revision)};R.Move.ground.normal={G.nx,G.nz};R.Move.ground.point={G.point.x,G.point.z};R.Move.ground.bodyVelocity={G.pointVelocity.x,G.pointVelocity.z};}
        R.AngularVelocity=Params.ProposedMove.AngularVelocityDegrees;
        R.TargetRotation=UMovementUtils::ApplyAngularVelocityToRotator(Sync->GetOrientation_WorldSpace(),R.AngularVelocity,Params.TimeStep.StepMs*.001).Quaternion();
        R.TargetRotation=FRotationMatrix::MakeFromZX(FVector::UpVector,R.TargetRotation.GetForwardVector()).ToQuat();
        R.Substeps=4;R.Revision=int32(Next->revision);R.bReady=true;
        const auto Encoded=d32::wire::encode({Packet->geometry,*Next});if(!Encoded)return Result::Rejected;
        Seed=Prior;Seed.Frame=int32(Next->frame);Seed.bAuthorityBundle=false;Seed.LocalResyncTicks=0;Seed.bColdReseed=false;
        Seed.J3LastAuthorityFrame=int32(Replica->ConfirmedFrame());Seed.J3ExactInbox=ExactInbox;
        Seed.J3Topology.Reset();Seed.J3Topology.Append(Encoded->data(),int32(Encoded->size()));
        Seed.bPendingActive=Params.ProposedMove.bHasDirIntent&&FMath::Abs(Params.ProposedMove.DirectionIntent.X)>.01;
        Seed.PendingTarget=Seed.bPendingActive?float(Intent.X):0;Seed.PendingJump=G.support.id&&Intent.Z>50?float(Intent.Z):0;
        return Seed.Valid()?Result::Solved:Result::Rejected;
    }
};
struct FPWGv3D32Prediction{
    d32::PredictionDomain Domain;
    TWeakObjectPtr<APawn> LocalPawn;
    int32 Epoch=INDEX_NONE;
};
