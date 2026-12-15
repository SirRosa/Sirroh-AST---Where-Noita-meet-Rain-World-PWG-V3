// A2 initial pair bridge. One pre-Login native reservation is carried through
// actual engine spawn and adopted by the existing FPWGv3DynamicWorld. This
// is not live-domain catch-up, a second JoinOwner, or production auth.
#pragma once
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
#include "J3DeveloperGrantsUE.h"
#include "Components/CapsuleComponent.h"
#include "J3DeveloperLoginHandoff32.h"
#include "J3ProductJoinPin32.h"
#include "J3ScaledFixtureUE.h"
#include "WorldField/Visual/SceneModeUE.h"
#include "WorldField/Visual/ShowcaseField.h"
#include "WorldField/Persistence/F5Journal.h"
namespace PWGv3J3UE {
namespace J3DevNative=d32::terrain::j3;
inline std::optional<Dev::Scope> InitialDeveloperScope(const APWGv3SandboxGameMode& GM){
    if(!IsDeveloperAdmissionEnabled(GM))return {};
    const FString Cmd(FCommandLine::Get());
    // CP04 actual initial runtime rejects NP10 with F5. Do not admit
    // a controller for a product combination that cannot start yet.
    // Revisit this exact guard when MAIN implements NP10+F5.
    if(!Cmd.Contains(TEXT("PWGv3GP031F5Root="))||Cmd.Contains(TEXT("PWGv3GP031F5Replay="))||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050Tool"))||
       APWGv3DynamicPlayground::TraversalNPProtocolRequested()!=9)return {};
    const auto* GS=GM.GetWorld()->GetGameState<APWGv3SandboxGameState>();
    if(!GS||GS->ReadyEpoch<0||!GS->bFixtureReady||GS->bPersistenceEnabled)return {};
    int32 WorldId=0;
    if(!FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1WorldId="),WorldId)||WorldId<=0)return {};
    const auto Side=LocalScaledSide();if(!Side||!*Side)return {};
    namespace F=pwg::field;
    F::Config Config;Config.world=uint64_t(WorldId);Config.generatorVersion=1;
    Config.generatorHash=0x4a314632;Config.seed=uint64_t(uint32(GS->EffectiveSeed));
    const auto Active=SelectFixture(Config,*Side);if(!Active)return {};
    if(PWGv3Visual::ShowcaseRequested()){
        if(!PWGv3Visual::ShowcaseScope()||!F::visual::showcase::admitted(Config,*Active))return {};
        Config.generatorHash=F::visual::ShowcaseGeneratorHash;
    }
    const auto Registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    const uint64_t Epoch=uint64_t(GS->ReadyEpoch)+1;
    const F::a2::j3wire::Identity Identity{Config,Registry,Epoch,Epoch,{{0,0},1,2},*Active,true};
    const auto Profile=J3DevNative::gp050profile::make(Identity,APWGv3DynamicPlayground::TraversalNPProtocolRequested(),F::a2::f5::format(Identity));
    const FTCHARToUTF8 Session(*GS->SessionId);
    if(!Profile)return {};
    Dev::Scope S{Dev::Exact(std::string_view(Session.Get(),size_t(Session.Length()))),Epoch,*Profile};
    return S.valid()?std::optional<Dev::Scope>(S):std::nullopt;
}
class FDeveloperInitialLoginUE final {
    using Handoff=Dev::LoginHandoff<FWeakNativeObject>;
    TWeakObjectPtr<APWGv3SandboxGameMode> GM;
    TSharedPtr<FDeveloperGrantRegistry> Grants;
    FNativeRegistry Native; // sole native registry for this Developer epoch
    const Dev::Scope Scope;
    std::optional<J3DevNative::PeerConnection> HostId;
    std::optional<FNativeObjects> HostObjects;
    std::unique_ptr<Handoff> Pending; // carries existing native row, no new allocation of identity
    bool bIgnoreOwned=false,bEverPublished=false,bAdopted=false,bClosed=false;
    // This is the existing Membership's exact pin, not a second reservation.
    std::optional<J3DevNative::ProductJoinPin> LivePin;
    bool bLiveRetiring=false,bLiveGrantConsumed=false,bLiveOwnerPublished=false,bLiveGameplayReleased=false;
    FDeveloperInitialLoginUE(APWGv3SandboxGameMode& Owner,Dev::Scope S,TSharedPtr<FDeveloperGrantRegistry> G):
        GM(&Owner),Grants(MoveTemp(G)),Native(S.domainEpoch,64,J3DevNative::DeveloperNativePolicy{}),Scope(std::move(S)){}
    bool Context()const{
        const auto* Owner=GM.Get();
        // Full isolated path/config validation was done at Open and is
        // repeated by Grants at reserve/attach/publication. No filesystem
        // probes or profile hashing in the common gameplay tick.
        auto* W=Owner?Owner->GetWorld():nullptr;
        if(bClosed||!IsInGameThread()||!Owner||!Owner->HasAuthority()||!Owner->IsGateOpen()||
           !W||W->GetAuthGameMode()!=Owner||Owner->GetNetMode()!=NM_ListenServer)return false;
        const auto* GS=W->GetGameState<APWGv3SandboxGameState>();
        if(!GS||!GS->bFixtureReady||GS->bPersistenceEnabled||GS->ReadyEpoch<0||
           uint64_t(GS->ReadyEpoch)+1!=Scope.domainEpoch)return false;
        const FTCHARToUTF8 Session(*GS->SessionId);
        return Dev::Exact(std::string_view(Session.Get(),size_t(Session.Length())))==Scope.session;
    }
    bool HostMatches()const{
        if(!HostId||!HostObjects)return false;
        auto* PC=Cast<APWGv3SandboxController>(HostObjects->controller.Object.Get());
        const auto Actual=PC?ObserveNativePossession(*PC):std::nullopt;
        return Actual&&*Actual==*HostObjects&&Native.observe(*HostId,*Actual).has_value();
    }
    APWGv3SandboxController* Controller()const{
        return Pending&&Pending->controller()?Cast<APWGv3SandboxController>(Pending->controller()->Object.Get()):nullptr;
    }
    UNetConnection* Connection()const{
        return Pending?Cast<UNetConnection>(Pending->ticket().channel.Object.Get()):nullptr;
    }
    std::optional<FNativeObjects> RemoteActual()const{
        auto* PC=Controller();return PC?ObserveNativePossession(*PC):std::nullopt;
    }
    void ReleaseIgnore(){
        if(bIgnoreOwned){if(auto* PC=Controller()){PC->SetIgnoreMoveInput(false);PC->SetIgnoreLookInput(false);}bIgnoreOwned=false;}
    }
    // Before publication failure consumes the exact row. Once the sole
    // runtime adopted it, no reuse of the initial path in this epoch.
    bool CancelExact(const FWeakNativeObject& Channel){
        if(LivePin)return false; // active-domain cancellation must visit existing owner first
        if(!Pending||!Pending->exactChannel(Channel)||Pending->stage()==Dev::LoginStage::Cancelled||
           Pending->stage()==Dev::LoginStage::Published)return false;
        const auto& T=Pending->ticket();const auto& R=Pending->reservation();
        if(!Native.close(R,Channel)){bClosed=true;return false;}
        Grants->Revoke(T,Channel);
        if(!Pending->cancel(R,Channel)){bClosed=true;return false;}
        // Keep quarantine until normal engine disconnect; do not unlock a
        // live rejected pawn in the interval before cleanup.
        bIgnoreOwned=false;
        if(bAdopted)bClosed=true;
        Pending.reset();
        return true;
    }
public:
    static TSharedPtr<FDeveloperInitialLoginUE> Open(APWGv3SandboxGameMode& Owner){
        auto S=InitialDeveloperScope(Owner);if(!S)return {};
        const auto* GS=Owner.GetWorld()->GetGameState<APWGv3SandboxGameState>();
        const auto* P=APWGv3DynamicPlayground::Find(Owner.GetWorld());
        if(!GS||GS->PlayerArray.Num()!=1||(P&&P->IsActive()))return {};
        APWGv3SandboxController* Local=nullptr;
        for(auto It=Owner.GetWorld()->GetPlayerControllerIterator();It;++It){
            auto* PC=Cast<APWGv3SandboxController>(It->Get());
            if(!PC||!PC->IsLocalController()||Local)return {};
            Local=PC;
        }
        if(!Local)return {};
        auto G=FDeveloperGrantRegistry::Open(Owner,*S);if(!G)return {};
        TSharedPtr<FDeveloperInitialLoginUE> Out=MakeShareable(new FDeveloperInitialLoginUE(Owner,*S,MoveTemp(G)));
        Out->HostObjects=ObserveNativePossession(*Local);
        Out->HostId=Out->Grants->ReserveNativeHost(Out->Native,*Local);
        if(!Out->HostObjects||!Out->HostId||!Out->HostMatches())return {};
        FString Profile;for(auto B:S->profile)Profile+=FString::Printf(TEXT("%02x"),uint32(B));
        UE_LOG(LogTemp,Display,TEXT("GP050_DEV_SCOPE session=%s domain=%llu profile=%s"),*GS->SessionId,(unsigned long long)S->domainEpoch,*Profile);
        return Out;
    }
    // Native owner fact, not operator permission. No URL, log, IPC, or
    // external caller identity is accepted as evidence of lifecycle.
    struct FOperatorOwnerObservation {
        Dev::Scope scope;
        Dev::Lifecycle lifecycle;
        uint64_t nativeRevision=0,fieldRevision=0;
        bool initial=false;
    };
    std::optional<FOperatorOwnerObservation> ObserveOperatorOwner(
            const J3DevNative::PeerPrincipal& Principal,Dev::Kind Kind)const{
        if(!Context()||!HostMatches()||!Grants||Pending||LivePin||bLiveRetiring||
           Principal.issuer!=Dev::DeveloperIssuer||Principal.subject<=DeveloperHostSubject||
           Scope.profile[16]!=9)return {};
        const auto* Owner=GM.Get();
        if(!Owner||!IsDeveloperAdmissionEnabled(*Owner)||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050J2Host"))||
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3DeveloperAllowLAN")))return {};
        const auto ActualScope=InitialDeveloperScope(*Owner);
        if(!ActualScope||*ActualScope!=Scope)return {};
        const auto* GS=Owner->GetWorld()->GetGameState<APWGv3SandboxGameState>();
        if(!GS||GS->PlayerArray.Num()!=1)return {};
        const auto* P=APWGv3DynamicPlayground::Find(Owner->GetWorld());
        // Before initial publication there is no J2 runtime owner yet.
        // After publication only the existing exact product slot can qualify.
        const bool Initial=!bEverPublished&&!bAdopted&&(!P||!P->IsActive());
        if(!Initial&&(!P||!P->J2OperatorOwnerReady(*this)))return {};
        if(Initial&&Kind!=Dev::Kind::JoinNew)return {};
        const auto Life=Native.developerLifecycle<Dev::Lifecycle>(Principal,true);
        if(!Life.slotAvailable)return {};
        if(Kind==Dev::Kind::JoinNew){
            if(Life.state!=Dev::Life::NeverAdmitted||Life.lastPawnGeneration)return {};
        }else if(Kind==Dev::Kind::ReconnectExisting){
            if(Life.state!=Dev::Life::Retired||!Life.lastPawnGeneration)return {};
        }else return {};
        const auto field=Initial?0:P->J2OperatorFieldRevision(*this);
        if(!Initial&&!field)return {};
        return FOperatorOwnerObservation{Scope,Life,Native.operatorRevision(),field,Initial};
    }
    std::optional<FOperatorOwnerObservation> SelectOperatorOwner(Dev::Kind Kind)const{
        if(Kind!=Dev::Kind::JoinNew&&Kind!=Dev::Kind::ReconnectExisting)return {};
        const auto principal=Native.operatorPrincipal(Kind==Dev::Kind::ReconnectExisting);
        return principal?ObserveOperatorOwner(*principal,Kind):std::nullopt;
    }
    bool OperatorLedgerCompatible(const J3DevNative::PeerPrincipal& Principal,Dev::Kind Kind,
            std::optional<std::string_view> Baseline,std::string_view Proposed)const{
        return ObserveOperatorOwner(Principal,Kind).has_value()&&
            Grants->OperatorDocumentCompatible(Scope,Baseline)&&
            Grants->OperatorDocumentCompatible(Scope,Proposed);
    }
    bool Preflight(const FString& Options)const{
        if(!Context()||!HostMatches()||Pending||bAdopted||bEverPublished)return false;
        auto Selection=ParseDeveloperOptions(Options);return Selection&&Selection->profile==Scope.profile;
    }
    bool TryReserve(UNetConnection& Conn,const FString& Options){
        if(!Preflight(Options))return false;
        const auto B=Grants->TryBind(Conn,Options,Scope,[&](const J3DevNative::PeerPrincipal& Principal){
            // Initial bootstrap has no previous published remote. Active
            // membership lifecycle is not inferred by this adapter.
            return Dev::Lifecycle{Principal,Dev::Life::NeverAdmitted,0,true};
        });
        if(B.code!=Dev::BindCode::Fresh||!B.ticket)return false;
        const auto Id=Grants->ReserveNative(Native,*B.ticket,Conn);
        if(!Id){Grants->Revoke(*B.ticket,B.ticket->channel);return false;}
        try{
            Pending=std::make_unique<Handoff>(*B.ticket,*Id,Dev::LoginMode::InitialPair,Id->incarnation,Id->incarnation,Dev::Clock::now());
        }catch(...){Native.close(*Id,B.ticket->channel);Grants->Revoke(*B.ticket,B.ticket->channel);return false;}
        UE_LOG(LogTemp,Display,TEXT("GP050_DEV_RESERVED source=Developer connection=%llu principal=%llu generation=%llu"),(unsigned long long)Id->incarnation,(unsigned long long)Id->principal.subject,(unsigned long long)Pending->generation());
        return true;
    }
    bool RecordController(UNetConnection& Conn,APWGv3SandboxController& PC){
        if(!Context()||!Pending||!PC.HasAuthority()||PC.GetPawn()||
           PC.GetWorld()!=GM->GetWorld()||(PC.GetNetConnection()&&PC.GetNetConnection()!=&Conn)||
           !Grants->AdmissionLive(Pending->ticket(),Conn)||
           !Pending->recordController(Pending->reservation(),FWeakNativeObject(&Conn),FWeakNativeObject(&PC),Dev::Clock::now()))return false;
        if(LivePin){
            // New engine PlayerState starts at epoch zero even when the
            // principal's previous logical pawn generation is retired.
            // Use the existing reservation before the one actual OnPossess
            // increment; never accept a client generation or rewind a PS.
            auto* PS=PC.GetPlayerState<APWGv3SandboxPlayerState>();
            if(!PS||PS->PawnEpoch!=0||!LivePin->generation||LivePin->generation>uint64_t(MAX_int32))return false;
            PS->PawnEpoch=int32(LivePin->generation-1);PS->ForceNetUpdate();
        }
        PC.SetIgnoreMoveInput(true);PC.SetIgnoreLookInput(true);bIgnoreOwned=true;return true;
    }
    bool SpawnAllowed(APWGv3SandboxController& PC){
        auto* Conn=PC.GetNetConnection();
        return Context()&&Pending&&Conn&&(!LivePin||Dev::Clock::now()<LivePin->deadline)&&!PC.IsLocalController()&&Pending->spawnAllowed(FWeakNativeObject(Conn),FWeakNativeObject(&PC),Dev::Clock::now())&&
            Grants->AdmissionLive(Pending->ticket(),*Conn);
    }
    // Initial authorized possession must be spawned on the same trusted
    // fixture height as the actual host, not the legacy map PlayerStart Z.
    // Keep the selected PlayerStart X/rotation and the exact reservation;
    // no teleport, respawn, client coordinate or admission relaxation.
    std::optional<FTransform> InitialSpawnTransform(APWGv3SandboxController& PC,const FTransform& Proposed){
        if(LivePin||!SpawnAllowed(PC)||PC.GetPawn()||!HostMatches())return {};
        const auto* Host=Cast<APWGv3SandboxController>(HostObjects->controller.Object.Get());
        const auto* Pawn=Host?Host->GetPawn().Get():nullptr;
        const auto* Capsule=Pawn?Pawn->FindComponentByClass<UCapsuleComponent>():nullptr;
        if(!Capsule)return {};
        const auto Start=Proposed.GetLocation(),Reference=Capsule->GetComponentLocation();
        const double Radius=Capsule->GetScaledCapsuleRadius(),Half=Capsule->GetScaledCapsuleHalfHeight();
        if(Start.ContainsNaN()||Reference.ContainsNaN()||!FMath::IsFinite(Radius)||!FMath::IsFinite(Half)||
           Radius<=0||Half<Radius||FMath::Abs(Start.Y)>.01||FMath::Abs(Reference.Y)>.01||
           FMath::Abs(Start.X-Reference.X)<2*Radius+1||FMath::Abs(Start.X)+Radius>=1280||
           Reference.Z-Half<30||Reference.Z-Half>130)return {};
        FTransform Target=Proposed;Target.SetLocation(FVector(Start.X,0,Reference.Z));
        UE_LOG(LogTemp,Display,TEXT("GP050_DEV_INITIAL_SPAWN x=%.3f old_z=%.3f z=%.3f host_foot=%.3f"),
            Start.X,Start.Z,Reference.Z,Reference.Z-Half);
        return Target;
    }
    bool Attach(APWGv3SandboxController& PC){
        if(LivePin||!SpawnAllowed(PC)||!bIgnoreOwned||!PC.IsMoveInputIgnored()||!PC.IsLookInputIgnored())return false;
        const auto Actual=ObserveNativePossession(PC);auto* Conn=PC.GetNetConnection();
        if(!Actual||!Conn)return false;
        const auto Proof=Native.attach(Pending->reservation(),*Actual);
        if(!Proof||!Pending->recordAttachment(Pending->reservation(),*Actual,*Proof,Dev::Clock::now())||
           !Grants->Consume(Pending->ticket(),*Conn))return false;
        UE_LOG(LogTemp,Display,TEXT("GP050_DEV_ATTACHED connection=%llu native_pawn=%llu"),(unsigned long long)Proof->connection.incarnation,(unsigned long long)Proof->pawn);
        return true;
    }
    bool PairReady()const{
        if(!Context()||!HostMatches()||!Pending||Pending->stage()!=Dev::LoginStage::Attached)return false;
        const auto Actual=RemoteActual();auto* Conn=Connection();
        return Actual&&Conn&&Pending->objects()&&*Pending->objects()==*Actual&&Native.observe(Pending->reservation(),*Actual).has_value()&&
            Grants->LiveWithoutReload(Pending->ticket(),*Conn);
    }
    bool AdoptInitial(){
        if(bAdopted||!PairReady())return false;
        const auto Actual=RemoteActual();auto* Conn=Connection();
        if(!Actual||!Conn||!Grants->AdmissionLive(Pending->ticket(),*Conn)||!Pending->handToOwner(Pending->reservation(),*Actual))return false;
        bAdopted=true;return true;
    }
    bool MatchesProfile(const Dev::Profile& P)const noexcept{return Scope.profile==P;}
    // Called at the existing initial pair publication barrier, not on
    // receipt of an unverified Ready RPC. Live-domain K50-B is separate.
    bool PublishInitial(){
        if(bEverPublished)return true;
        if(!bAdopted||!PairReady())return false;
        const auto Actual=RemoteActual();auto* Conn=Connection();
        if(!Actual||!Conn||!Grants->AdmissionLive(Pending->ticket(),*Conn)||
           !Native.canPublishDeveloper(Pending->reservation(),*Actual)||
           !Pending->published(Pending->reservation(),*Actual)||
           !Native.publishDeveloper(Pending->reservation(),*Actual))return false;
        bEverPublished=true;ReleaseIgnore();
        UE_LOG(LogTemp,Display,TEXT("GP050_DEV_INITIAL_PUBLISHED connection=%llu"),(unsigned long long)Pending->reservation().incarnation);
        return true;
    }
    bool Published()const noexcept{return bEverPublished&&!bClosed;}
    // MAIN calls this only from its existing HostOnly owner, after actual
    // Membership::finish. A closed network row is not a retired principal.
    bool ConfirmPublishedRetirement(const J3DevNative::PeerConnection& Id,const FWeakNativeObject& Channel){
        if(!Pending||Pending->reservation()!=Id||!Pending->exactChannel(Channel)||
           Pending->stage()!=Dev::LoginStage::Published||
           !Native.confirmDeveloperRetired(Id,Channel))return false;
        Pending.reset();LivePin.reset();bLiveRetiring=false;bLiveGrantConsumed=false;bLiveOwnerPublished=false;bLiveGameplayReleased=false;return true;
    }
    const std::optional<J3DevNative::ProductJoinPin>& ActivePin()const noexcept{return LivePin;}
    const Handoff* ActiveHandoff()const noexcept{return Pending.get();}
    // Read-only observation by the same native runtime. No second registry.
    const FNativeRegistry& NativeRegistry()const noexcept{return Native;}
    // ownerFree is freshly observed from JoinAdmission::productSlotFree,
    // never from player count alone. Existing host and epoch are pinned.
    bool PreflightLive(const FString& Options,bool ownerFree)const{
        if(!ownerFree||!Published()||!Context()||!HostMatches()||Pending||LivePin||bLiveRetiring)return false;
        auto S=ParseDeveloperOptions(Options);return S&&S->profile==Scope.profile;
    }
    template<class Reserve,class Cancel>
    bool TryReserveLive(UNetConnection& Conn,const FString& Options,bool ownerFree,Reserve&& reserve,Cancel&& cancel){
        if(!PreflightLive(Options,ownerFree))return false;
        auto B=Grants->TryBind(Conn,Options,Scope,[&](const J3DevNative::PeerPrincipal& P){
            return Native.developerLifecycle<Dev::Lifecycle>(P,ownerFree);
        });
        if(B.code!=Dev::BindCode::Fresh||!B.ticket)return false;
        auto Id=Grants->ReserveNative(Native,*B.ticket,Conn);
        if(!Id){Grants->Revoke(*B.ticket,B.ticket->channel);return false;}
        auto Pin=reserve(Native,*Id,B.ticket->channel); // actual existing Membership pre-Super::Login
        if(!Pin||Pin->connection!=*Id||!Pin->serial||!Pin->generation){
            if(Pin)cancel(*Pin);
            Native.close(*Id,B.ticket->channel);Grants->Revoke(*B.ticket,B.ticket->channel);return false;
        }
        try{
            Pending=std::make_unique<Handoff>(*B.ticket,*Id,Dev::LoginMode::LiveDomain,
                Pin->serial,Pin->generation,Dev::Clock::now());
        }catch(...){cancel(*Pin);Native.close(*Id,B.ticket->channel);Grants->Revoke(*B.ticket,B.ticket->channel);return false;}
        LivePin=*Pin;bLiveRetiring=false;bLiveGrantConsumed=false;bLiveOwnerPublished=false;bLiveGameplayReleased=false;
        UE_LOG(LogTemp,Display,TEXT("GP050_J2_LOGIN_RESERVED serial=%llu generation=%llu connection=%llu kind=%d"),
            (unsigned long long)Pin->serial,(unsigned long long)Pin->generation,(unsigned long long)Id->incarnation,int(B.ticket->kind));
        return true;
    }
    template<class Bind>
    bool AttachLive(APWGv3SandboxController& PC,Bind&& bind){
        const auto Fail=[](const TCHAR* Reason){UE_LOG(LogTemp,Display,TEXT("GP050_J2_ATTACH_DENY reason=%s"),Reason);return false;};
        if(!LivePin||bLiveRetiring||!SpawnAllowed(PC))return Fail(TEXT("reservation"));
        if(!bIgnoreOwned||!PC.IsMoveInputIgnored()||!PC.IsLookInputIgnored())return Fail(TEXT("input_quarantine"));
        const auto Actual=ObserveNativePossession(PC);auto* Conn=PC.GetNetConnection();
        auto* Pawn=PC.GetPawn().Get();
        if(!Actual||!Conn||!Pawn||!Pawn->GetActorEnableCollision())return Fail(TEXT("native_possession_or_collision"));
        // Transfer the exact quarantine to MAIN's existing Attached-style
        // owner; only it restores collision at the common native boundary.
        Pawn->SetActorEnableCollision(false);
        const auto Proof=Native.attach(Pending->reservation(),*Actual);
        if(!Proof)return Fail(TEXT("native_registry"));
        if(!Pending->recordAttachment(Pending->reservation(),*Actual,*Proof,Dev::Clock::now()))return Fail(TEXT("handoff_attachment"));
        if(!Grants->AdmissionLive(Pending->ticket(),*Conn))return Fail(TEXT("grant_liveness"));
        if(!bind(*LivePin,Native,*Actual,*Proof))return Fail(TEXT("owner_binding"));
        if(!Pending->handToOwner(Pending->reservation(),*Actual))return Fail(TEXT("handoff_owner"));
        return true; // grant still Bound, not consumed, no gameplay rights
    }
    bool LiveExact(const J3DevNative::ProductJoinPin& Pin,const J3DevNative::PeerPossession& Proof)const{
        if(!LivePin||*LivePin!=Pin||bLiveRetiring||bLiveOwnerPublished||!Pending||!Context()||!HostMatches()||
           Dev::Clock::now()>=Pin.deadline)return false;
        const auto Actual=RemoteActual();auto* Conn=Connection();
        return Actual&&Conn&&Pending->pendingActivation(Pin.connection,*Actual)&&
            Native.observe(Pin.connection,*Actual)==Proof&&
            Grants->LiveWithoutReload(Pending->ticket(),*Conn);
    }
    // Publish the exact D grant/row at the irreversible owner barrier.
    // The existing owner must preflight B and actual native output first.
    // Publication is NOT gameplay activation: AP has not yet received B.
    template<class Commit>
    J3DevNative::ProductPublishResult ConsumeLiveAtBarrier(const J3DevNative::ProductJoinPin& Pin,
            const J3DevNative::PeerPossession& Proof,Commit&& commitOwner){
        using Result=J3DevNative::ProductPublishResult;
        if(bLiveGrantConsumed||!LiveExact(Pin,Proof))return Result::Rejected;
        const auto Actual=RemoteActual();auto* Conn=Connection();
        if(!Actual||!Conn||!Native.canPublishDeveloper(Pin.connection,*Actual)||
           !Grants->AdmissionLive(Pending->ticket(),*Conn)||
           !Grants->Consume(Pending->ticket(),*Conn))return Result::Rejected;
        bLiveGrantConsumed=true;
        const auto ResultOfCommit=commitOwner(Pin,Proof);
        if(ResultOfCommit==Result::Rejected)return Result::Rejected;
        bLiveOwnerPublished=true; // sticky even if registry publication fails
        if(!Native.publishDeveloper(Pin.connection,*Actual)||!Pending->published(Pin.connection,*Actual)){
            bClosed=true;return Result::PublishedRetire;
        }
        // Keep both input ignores and collision quarantine. The real AP NP
        // witness and existing Coordinator activation must precede release.
        UE_LOG(LogTemp,Display,TEXT("GP050_J2_LOGIN_PUBLISHED serial=%llu connection=%llu quarantined=1"),(unsigned long long)Pin.serial,(unsigned long long)Pin.connection.incarnation);
        return ResultOfCommit;
    }
    template<class Finish>
    bool ReleaseLiveAtAlignment(const J3DevNative::ProductJoinPin& Pin,const J3DevNative::PeerPossession& Proof,
                                Finish&& finishOwner){
        if(!LivePin||*LivePin!=Pin||!bLiveOwnerPublished||!bLiveGrantConsumed||bLiveGameplayReleased||
           bLiveRetiring||!Context()||!HostMatches()||!Pending||Pending->stage()!=Dev::LoginStage::Published||
           Dev::Clock::now()>=Pin.deadline||!bIgnoreOwned)return false;
        const auto Actual=RemoteActual();auto* Conn=Connection();auto* PC=Controller();auto* Pawn=PC?PC->GetPawn().Get():nullptr;
        if(!Actual||!Conn||Conn->IsClosingOrClosed()||!PC||!Pawn||Pawn->GetActorEnableCollision()||
           !PC->IsMoveInputIgnored()||!PC->IsLookInputIgnored()||
           Native.observe(Pin.connection,*Actual)!=Proof)return false;
        // Exact owner callback verifies authenticated AP receipt against
        // actual server NP writer and finishes B/Coordinator on this tick.
        if(!finishOwner(Pin,Proof))return false;
        bLiveGameplayReleased=true;
        ReleaseIgnore();if(IsValid(Pawn))Pawn->SetActorEnableCollision(true);
        UE_LOG(LogTemp,Display,TEXT("GP050_J2_LOGIN_ACTIVATED serial=%llu connection=%llu"),(unsigned long long)Pin.serial,(unsigned long long)Pin.connection.incarnation);
        return true;
    }
    // Owner returns true only after exact pre-body cancel or after queueing
    // native retirement. If deferred, keep the same pin until verified finish.
    template<class Cancel>
    bool CancelLive(const J3DevNative::ProductJoinPin& Pin,const FWeakNativeObject& Channel,Cancel&& cancelOwner){
        if(!LivePin||*LivePin!=Pin||!Pending||!Pending->exactChannel(Channel)||
           Pending->stage()==Dev::LoginStage::Published||bLiveOwnerPublished||bLiveRetiring)return false;
        // 0=refused, 1=pre-body cleaned, 2=retirement queued.
        const int Result=cancelOwner(Pin);
        if(Result!=1&&Result!=2)return false;
        Native.close(Pin.connection,Channel);Grants->Revoke(Pending->ticket(),Channel);
        Pending->cancel(Pin.connection,Channel);bIgnoreOwned=false;
        bLiveRetiring=Result==2;
        if(!bLiveRetiring){Pending.reset();LivePin.reset();bLiveGrantConsumed=false;bLiveOwnerPublished=false;bLiveGameplayReleased=false;}
        return true;
    }
    bool FinishCancelledLive(const J3DevNative::ProductJoinPin& Pin){
        if(!bLiveRetiring||!LivePin||*LivePin!=Pin||!Pending||Pending->stage()!=Dev::LoginStage::Cancelled)return false;
        Pending.reset();LivePin.reset();bLiveRetiring=false;bLiveGrantConsumed=false;bLiveOwnerPublished=false;bLiveGameplayReleased=false;return true;
    }
    bool PublishedLiveNeedsRetirement()const{
        if(!LivePin||!bLiveOwnerPublished||bLiveRetiring||bLiveGameplayReleased)return false;
        auto* Conn=Connection();
        return bClosed||!Conn||Conn->IsClosingOrClosed()||!Context()||!HostMatches()||
            Dev::Clock::now()>=LivePin->deadline;
    }
    bool LiveNeedsCancellation()const{
        if(!LivePin||bLiveRetiring||bLiveOwnerPublished||!Pending||Pending->stage()==Dev::LoginStage::Published)return false;
        auto* Conn=Connection();
        return !Conn||Conn->IsClosingOrClosed()||!Context()||!HostMatches()||
            Dev::Clock::now()>=LivePin->deadline||!Grants->LiveWithoutReload(Pending->ticket(),*Conn);
    }
    std::optional<J3DevNative::PeerPossession> GameplayIdentity(APWGv3SandboxController& PC)const{
        if(!Published()||!Context())return {};
        const auto Actual=ObserveNativePossession(PC);if(!Actual)return {};
        if(PC.IsLocalController())return HostId?Native.observe(*HostId,*Actual):std::nullopt;
        return Pending&&Pending->stage()==Dev::LoginStage::Published&&(!LivePin||bLiveGameplayReleased)?Native.observe(Pending->reservation(),*Actual):std::nullopt;
    }
    void Abort(UNetConnection& Conn){CancelExact(FWeakNativeObject(&Conn));}
    bool OwnsController(const APWGv3SandboxController& PC)const{
        return Pending&&Pending->controller()&&*Pending->controller()==FWeakNativeObject(const_cast<APWGv3SandboxController*>(&PC));
    }
    void RejectController(APWGv3SandboxController& PC){
        if(!Pending||!Pending->controller()||*Pending->controller()!=FWeakNativeObject(&PC))return;
        auto* Conn=Connection();const auto Ch=Pending->ticket().channel;
        CancelExact(Ch);if(Conn&&!Conn->IsClosingOrClosed())Conn->Close();
    }
    void Logout(AController& PC){
        if(Pending&&Pending->controller()&&*Pending->controller()==FWeakNativeObject(&PC)){
            const auto Ch=Pending->ticket().channel;
            if(Pending->stage()==Dev::LoginStage::Published||bLiveOwnerPublished){
                // The existing GameMode logout event still performs actual
                // solver/member retirement; this only revokes exact identity.
                Native.close(Pending->reservation(),Ch);Grants->Revoke(Pending->ticket(),Ch);
            }else if(!LivePin)CancelExact(Ch); // live owner handles exact cancel/retirement
        }else if(HostObjects&&HostObjects->controller==FWeakNativeObject(&PC)){
            if(HostId)Native.close(*HostId,HostObjects->connection);bClosed=true;Grants->Close();
        }
    }
    void Poll(){
        if(LivePin||!Pending||Pending->stage()==Dev::LoginStage::Published)return;
        auto* Conn=Connection();
        if(!Conn||Conn->IsClosingOrClosed()||!Context()||!HostMatches()||
           Pending->spawnExpired(Dev::Clock::now())||!Grants->LiveWithoutReload(Pending->ticket(),*Conn)){
            const auto Ch=Pending->ticket().channel;CancelExact(Ch);
            if(Conn&&!Conn->IsClosingOrClosed())Conn->Close();
        }
    }
    void Close(){
        if(Pending&&Pending->stage()!=Dev::LoginStage::Published)CancelExact(Pending->ticket().channel);
        Grants->Close();bClosed=true;
    }
};
}
#endif
