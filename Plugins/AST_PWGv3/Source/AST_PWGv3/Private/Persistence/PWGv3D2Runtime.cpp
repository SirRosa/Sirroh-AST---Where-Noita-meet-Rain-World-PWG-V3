#include "Persistence/PWGv3D2Runtime.h"
#include "Instrumentation/ManualR3Witness.h"
#include "Physics2D/PWGv3DynamicPlayground.h"
#include "Components/CapsuleComponent.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include <bcrypt.h>
#endif
#include <cmath>

namespace P=PWGv3Persistence;
namespace F=PWGv3Fixture;
DEFINE_LOG_CATEGORY_STATIC(LogPWGv3D2, Log, All);
namespace {
FString Arg(const TCHAR* Key) { FString S; FParse::Value(FCommandLine::Get(),Key,S); return S; }
std::string Narrow(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }
FString Wide(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
FString GuidText(const FGuid& G) { return G.ToString(EGuidFormats::Digits).ToLower(); }
bool ParseId(const FString& Text, FGuid& Out)
{
    return P::ValidId(Narrow(Text)) && FGuid::ParseExact(Text,EGuidFormats::Digits,Out);
}
bool SafePrivatePath(FString Path)
{
#if PLATFORM_WINDOWS
    Path=FPaths::ConvertRelativePathToFull(Path);
    FPaths::NormalizeDirectoryName(Path);
    if(!FPaths::CollapseRelativeDirectories(Path)) return false;
    while(!Path.IsEmpty()) {
        DWORD A=::GetFileAttributesW(*Path);
        if(A==INVALID_FILE_ATTRIBUTES) {
            DWORD E=::GetLastError();
            if(E!=ERROR_FILE_NOT_FOUND && E!=ERROR_PATH_NOT_FOUND) return false;
        } else if(A&FILE_ATTRIBUTE_REPARSE_POINT) return false;
        FString Parent=FPaths::GetPath(Path);
        if(Parent.IsEmpty()||Parent==Path) break;
        Path=Parent;
    }
    return true;
#else
    return false;
#endif
}
bool WriteReply(const FString& Dir,int32 Seq,const TSharedPtr<FJsonObject>& J)
{
    FString Text; auto W=TJsonWriterFactory<>::Create(&Text);
    if(!FJsonSerializer::Serialize(J,W)) return false;
    const FString Stem=FString::Printf(TEXT("reply-%d"),Seq);
    const FString Dest=Dir/(Stem+TEXT(".json")),Temp=Dir/(Stem+TEXT(".pending"));
    if(!SafePrivatePath(Dest)||!SafePrivatePath(Temp)) return false;
    // Never replace a file a reader may still have open. A retry republishes
    // exactly the retained result, never re-executes the consumed command.
    if(IFileManager::Get().FileExists(*Dest)) return false;
    if(!FFileHelper::SaveStringToFile(Text,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return false;
#if PLATFORM_WINDOWS
    return ::MoveFileExW(*Temp,*Dest,MOVEFILE_WRITE_THROUGH)!=0;
#else
    return false;
#endif
}
bool Int32Field(const FJsonObject& J,const TCHAR* Key,int32& Out)
{
    double V=0;
    if(!J.TryGetNumberField(Key,V)||!FMath::IsFinite(V)||V<MIN_int32||V>MAX_int32||V!=std::floor(V)) return false;
    Out=static_cast<int32>(V); return true;
}
// UE 5.8 Windows inherits the generic SHA256 stub, which asserts at runtime.
bool SHA256(const TArray<uint8>& Bytes,FString& Out)
{
#if PLATFORM_WINDOWS
    BCRYPT_ALG_HANDLE Algorithm=nullptr;
    if(BCryptOpenAlgorithmProvider(&Algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
    uint8 Digest[32]={};
    const NTSTATUS Status=BCryptHash(Algorithm,nullptr,0,const_cast<PUCHAR>(Bytes.GetData()),
        static_cast<ULONG>(Bytes.Num()),Digest,sizeof(Digest));
    BCryptCloseAlgorithmProvider(Algorithm,0);
    if(Status<0)return false;
    Out=BytesToHex(Digest,sizeof(Digest)).ToLower();
    return true;
#else
    return false;
#endif
}
bool ReadHex(const FString& Hex,TArray<uint8>& Out)
{
    if(Hex.IsEmpty()||Hex.Len()%2||Hex.Len()>int32(P::MaxBytes*2)) return false;
    auto N=[](TCHAR C)->int32 { if(C>='0'&&C<='9')return C-'0';if(C>='a'&&C<='f')return C-'a'+10;return -1; };
    for(int32 I=0;I<Hex.Len();I+=2) {
        const int32 A=N(Hex[I]),B=N(Hex[I+1]); if(A<0||B<0)return false; Out.Add(uint8((A<<4)|B));
    }
    return true;
}
}

FPWGv3D2Runtime::FPWGv3D2Runtime(APWGv3SandboxGameMode& InOwner):Owner(InOwner)
{
    bPilot=FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2Pilot"));
    FString Saved=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
    FPaths::NormalizeDirectoryName(Saved);
    PrivateDir=FPaths::GetPath(Saved)/TEXT("d2-private");
}
bool FPWGv3D2Runtime::Context() const
{
    FString Reason;
    return IsInGameThread() && Owner.HasAuthority() && Owner.IsGateOpen() &&
        Owner.GetWorld() && Owner.GetWorld()->GetAuthGameMode()==&Owner &&
        (Owner.GetNetMode()==NM_Standalone||Owner.GetNetMode()==NM_ListenServer) &&
        APWGv3SandboxGameMode::IsIsolatedSandbox(Owner.GetWorld(),Reason);
}
APWGv3SandboxController* FPWGv3D2Runtime::LocalOperator() const
{
    for(auto It=Owner.GetWorld()->GetPlayerControllerIterator();It;++It)
        if(auto* PC=Cast<APWGv3SandboxController>(It->Get()))
            if(PC->HasAuthority()&&PC->IsLocalController()&&PC->GetPawn()&&PC->GetPawn()->GetController()==PC)
                return PC;
    return nullptr;
}
APWGv3SandboxController* FPWGv3D2Runtime::FindPeer(const FString& Connection) const
{
    if(!P::ValidId(Narrow(Connection.ToLower())))return nullptr;
    for(auto It=Owner.GetWorld()->GetPlayerControllerIterator();It;++It)
        if(auto* PC=Cast<APWGv3SandboxController>(It->Get()))
            if(auto* PS=PC->GetPlayerState<APWGv3SandboxPlayerState>())
                if(PC->HasAuthority()&&PC->GetPawn()&&PS->ConnectionId.Equals(Connection,ESearchCase::IgnoreCase))
                    return PC;
    return nullptr;
}
P::Status FPWGv3D2Runtime::Init(const FGuid& World)
{
    if(!Context())return P::Status::Denied;
    if(Persistence)return P::Status::Conflict;
    auto D=MakeUnique<FPWGv3SandboxPersistence>(Owner);
    const auto Result=D->Initialize(World);
    if(Result!=P::Status::Ok)return Result;
    Persistence=MoveTemp(D);
    FPWGv3FixtureLifecycle L;
    L.Prepare=[this](const FRequest& R,const FSnapshot* S){return Prepare(R,S);};
    L.Quiesce=[this](){return Quiesce();};
    L.ApplyAndObserve=[this](const FRequest& R,const FSnapshot* S){return Apply(R,S);};
    L.FinishAndObserve=[this](){return Finish();};
    L.Rollback=[this](){return Rollback();};
    L.GatherServerPlayers=[this](std::vector<FPlayer>& Out){return Gather(Out);};
    L.ResetStarted=[this](const FString& Id,double Time){
        if(!ResetId.IsEmpty())WriteResetEvent(ResetId,TEXT("reset_failed"),Time,TEXT("SUPERSEDED"));
        ResetId=Id;ResetReadyEpoch=INDEX_NONE;
        if(!WriteResetEvent(Id,TEXT("reset_request"),Time))ResetId.Reset();
    };
    L.FixtureCommitted=[this](const FString& Id,int32 Epoch,double){
        if(Id==ResetId)ResetReadyEpoch=Epoch;
    };
    L.ResetFailed=[this](const FString& Id,F::Status,double Time){
        if(Id==ResetId){WriteResetEvent(Id,TEXT("reset_failed"),Time,TEXT("FAIL"));ResetId.Reset();ResetReadyEpoch=INDEX_NONE;}
    };
    Service=MakeUnique<FPWGv3SandboxPanelService>(Owner,*Persistence,MoveTemp(L));
    if(auto* GS=Owner.GetWorld()->GetGameState<APWGv3SandboxGameState>()) {
        GS->WorldId=GuidText(World);GS->SessionId=GuidText(Persistence->GetSessionId());
        GS->bPersistenceEnabled=Persistence->IsEnabled();GS->ForceNetUpdate();
    }
    UE_LOG(LogPWGv3D2,Display,TEXT("D2_INITIALIZED enabled=%d"),Persistence->IsEnabled());
    return P::Status::Ok;
}
void FPWGv3D2Runtime::Tick()
{
    if(!Context())return;
    const double Now=FPlatformTime::Seconds();
    if(Now<NextPoll)return;NextPoll=Now+.1;
    CheckResetReady();
    if(bPilot) { ProcessCommand(); return; }
    // Normal ephemeral Sandbox has no diagnostic channel and no implicit save.
    // Persistent test mode requires explicit broker, not a random profile guess.
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3Persistence")))return;
    if(!bAutoInitAttempted) { bAutoInitAttempted=true;Init(FGuid::NewGuid()); }
    if(Service&&!bInitialAttempted)
        if(auto* PC=LocalOperator()) {
            const bool bManualR3=PWGv3ManualR3::Requested();
            if(bManualR3) {
                // Use the ordinary native fixture transaction once both actual
                // players possess pawns. No private command or pose injection.
                auto* W=Owner.GetWorld();
                const auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
                if(!GS||W->GetNetMode()!=NM_ListenServer||GS->PlayerArray.Num()!=2)return;
                int32 Possessed=0;
                for(auto It=W->GetPlayerControllerIterator();It;++It) {
                    const auto* Peer=Cast<APWGv3SandboxController>(It->Get());
                    if(!Peer||!Peer->GetPawn()||Peer->GetPawn()->GetController()!=Peer)return;
                    ++Possessed;
                }
                if(Possessed!=2)return;
            }
            const bool bStepCourse=PWGv3ManualR3::StepCourseRequested();
            if(bStepCourse){
                auto* W=Owner.GetWorld();
                const auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
                const bool MP=APWGv3DynamicPlayground::TraversalNPProtocolRequested()==11;
                if(!GS||(MP?(W->GetNetMode()!=NM_ListenServer||GS->PlayerArray.Num()!=2):
                             (W->GetNetMode()!=NM_Standalone||GS->PlayerArray.Num()!=1))||
                   !PC->GetPawn()||PC->GetPawn()->GetController()!=PC)return;
                if(MP){
                    int32 Possessed=0;
                    for(auto It=W->GetPlayerControllerIterator();It;++It){
                        const auto* Peer=Cast<APWGv3SandboxController>(It->Get());
                        if(!Peer||!Peer->GetPawn()||Peer->GetPawn()->GetController()!=Peer)return;
                        ++Possessed;
                    }
                    if(Possessed!=2)return;
                }
            }
            bInitialAttempted=true;FRequest R;
            if(bManualR3||bStepCourse){R.StartX=bStepCourse&&APWGv3DynamicPlayground::TraversalNPProtocolRequested()==11?-550:-400;R.StartZ=126;}
            FString Scenario=Arg(TEXT("PWGv3Scenario="));
            if(!Scenario.IsEmpty()) {
                auto V=F::ParseScenario(Narrow(Scenario));if(!V)return;R.Scene=*V;
            }
            FParse::Value(FCommandLine::Get(),TEXT("PWGv3Seed="),R.Seed);
            const auto S=Service->Reset(*PC,R);
            UE_LOG(LogPWGv3D2,Display,TEXT("D2_INITIAL_FIXTURE status=%d"),int32(S));
        }
}
bool FPWGv3D2Runtime::WriteResetEvent(const FString& Id,const TCHAR* Event,double Time,const TCHAR* Status)
{
    if(!Context())return false;
    const FString Bridge=Arg(TEXT("PWGv3Evidence=")),File=Bridge/TEXT("lifecycle.jsonl");
    if(!SafePrivatePath(Bridge)||!SafePrivatePath(File)||!IFileManager::Get().DirectoryExists(*Bridge))return false;
    auto J=MakeShared<FJsonObject>();
    J->SetNumberField(TEXT("version"),1);
    J->SetStringField(TEXT("run_id"),Arg(TEXT("PWGv3Run=")));
    J->SetStringField(TEXT("role"),Arg(TEXT("PWGv3Role=")));
    J->SetStringField(TEXT("nonce"),Arg(TEXT("PWGv3Nonce=")));
    J->SetStringField(TEXT("operation_id"),Id);
    J->SetStringField(TEXT("operation"),TEXT("reset"));
    J->SetStringField(TEXT("event"),Event);
    J->SetStringField(TEXT("utc"),FDateTime::UtcNow().ToIso8601());
    J->SetNumberField(TEXT("mono_ms"),Time);
    if(Status)J->SetStringField(TEXT("status"),Status);
    FString Line;auto W=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Line);
    if(!FJsonSerializer::Serialize(J,W))return false;
    Line+=TEXT("\n");
    return FFileHelper::SaveStringToFile(Line,*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append);
}
void FPWGv3D2Runtime::CheckResetReady()
{
    if(ResetId.IsEmpty()||ResetReadyEpoch==INDEX_NONE)return;
    const auto* GS=Owner.GetWorld()->GetGameState<APWGv3SandboxGameState>();
    auto* PC=LocalOperator();
    const auto* PS=PC?PC->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
    if(!GS||!GS->bFixtureReady||GS->ReadyEpoch!=ResetReadyEpoch||!PS||PC->IsMoveInputIgnored())return;
    // Do not infer input-ready from F commit. C must actually have published
    // full observed readiness for this precise process and possession epoch.
    const FString File=Arg(TEXT("PWGv3Evidence="))/TEXT("input-ready.json");
    if(!SafePrivatePath(File))return;
    FString Text;
    if(!FFileHelper::LoadFileToString(Text,*File))return;
    TSharedPtr<FJsonObject> J;
    if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),J)||!J.IsValid())return;
    FString Kind,Run,Nonce,Connection;int32 Pid=0,Epoch=0,PawnEpoch=0;bool Possessed=false,Enabled=false;
    if(!J->TryGetStringField(TEXT("kind"),Kind)||Kind!=TEXT("input_ready")||
       !J->TryGetStringField(TEXT("run_id"),Run)||Run!=Arg(TEXT("PWGv3Run="))||
       !J->TryGetStringField(TEXT("nonce"),Nonce)||Nonce!=Arg(TEXT("PWGv3Nonce="))||
       !J->TryGetStringField(TEXT("player_id"),Connection)||Connection!=PS->ConnectionId||
       !Int32Field(*J,TEXT("pid"),Pid)||uint32(Pid)!=FPlatformProcess::GetCurrentProcessId()||
       !Int32Field(*J,TEXT("ready_epoch"),Epoch)||Epoch!=ResetReadyEpoch||
       !Int32Field(*J,TEXT("pawn_epoch"),PawnEpoch)||PawnEpoch!=PS->PawnEpoch||
       !J->TryGetBoolField(TEXT("possessed"),Possessed)||!Possessed||
       !J->TryGetBoolField(TEXT("input_enabled"),Enabled)||!Enabled)return;
    if(WriteResetEvent(ResetId,TEXT("input_ready"),FPlatformTime::Seconds()*1000.0,TEXT("PASS"))) {
        ResetId.Reset();ResetReadyEpoch=INDEX_NONE;
    }
}
bool FPWGv3D2Runtime::Capture(APWGv3SandboxController& PC,FPlayer& Out) const
{
    if(!Persistence||Persistence->Resolve(PC,Out)!=P::Status::Ok||!PC.GetPawn())return false;
    const auto* PS=PC.GetPlayerState<APWGv3SandboxPlayerState>();
    if(!PS)return false;
    const FVector Pos=PC.GetPawn()->GetActorLocation();
    if(Pos.ContainsNaN()||FMath::Abs(Pos.Y)>1.0||
       FMath::Abs(Pos.X)>P::PositionLimitMm/10.0||FMath::Abs(Pos.Z)>P::PositionLimitMm/10.0)return false;
    Out.Xmm=std::llround(Pos.X*10.0);Out.Zmm=std::llround(Pos.Z*10.0);Out.Marker=PS->PersistenceMarker;
    return true;
}
bool FPWGv3D2Runtime::Gather(std::vector<FPlayer>& Out)
{
    for(auto It=Owner.GetWorld()->GetPlayerControllerIterator();It;++It) {
        auto* PC=Cast<APWGv3SandboxController>(It->Get());FPlayer Record;
        if(!PC||!Capture(*PC,Record))return false;
        Cache[Record.ProfileId]=Record;
    }
    Out.clear();for(const auto& V:Cache)Out.push_back(V.second);
    return !Out.empty();
}
void FPWGv3D2Runtime::Logout(AController* Exiting)
{
    if(!Persistence)return;
    if(auto* PC=Cast<APWGv3SandboxController>(Exiting)) {
        FPlayer Record;if(Capture(*PC,Record))Cache[Record.ProfileId]=Record;
        Persistence->Unbind(*PC);
    }
}
bool FPWGv3D2Runtime::Clearance(const FPeer& Peer,const FTransform& Target,bool bIgnoreAll) const
{
    auto* PC=Peer.PC.Get();const APawn* Pawn=PC?PC->GetPawn():nullptr;
    const auto* C=Pawn?Pawn->FindComponentByClass<UCapsuleComponent>():nullptr;
    if(!C)return false;
    const FVector L=Target.GetLocation();
    if(L.ContainsNaN()||FMath::Abs(L.Y)>0.01)return false;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(PWGv3D2_Spawn),false,Pawn);
    if(bIgnoreAll)for(const auto& Other:TransactionPeers)
        if(Other.PC.IsValid()&&Other.PC->GetPawn())Q.AddIgnoredActor(Other.PC->GetPawn());
    const float Radius=C->GetScaledCapsuleRadius()-.5f,Half=C->GetScaledCapsuleHalfHeight()-.5f;
    if(Radius<=0||Half<Radius)return false;
    return !Owner.GetWorld()->OverlapBlockingTestByChannel(L,Target.GetRotation(),C->GetCollisionObjectType(),
        FCollisionShape::MakeCapsule(Radius,Half),Q,FCollisionResponseParams(C->GetCollisionResponseToChannels()));
}
bool FPWGv3D2Runtime::Prepare(const FRequest& R,const FSnapshot* Restore)
{
    TransactionPeers.Reset();OldCache=Cache;
    auto* Operator=LocalOperator();if(!Operator)return false;
    for(auto It=Owner.GetWorld()->GetPlayerControllerIterator();It;++It) {
        auto* PC=Cast<APWGv3SandboxController>(It->Get());APawn* Pawn=PC?PC->GetPawn():nullptr;
        auto* PS=PC?PC->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
        if(!PC||!Pawn||!PS||!Pawn->HasAuthority()||Pawn->GetController()!=PC||
           !Pawn->FindComponentByClass<UCharacterMoverComponent>()||!Pawn->FindComponentByClass<UCapsuleComponent>()||
           PC->IsMoveInputIgnored()||PC->IsLookInputIgnored())return false;
        FPeer V;V.PC=PC;V.Old=Pawn->GetActorTransform();V.Target=V.Old;
        V.OldMarker=PS->PersistenceMarker;V.TargetMarker=0;
        FVector Target(R.StartX+(PC==Operator?0:200),0,R.StartZ);
        if(Restore) {
            FPlayer Identity;if(Persistence->Resolve(*PC,Identity)!=P::Status::Ok)return false;
            auto Found=std::find_if(Restore->Players.begin(),Restore->Players.end(),[&](const FPlayer& P){return P.ProfileId==Identity.ProfileId&&P.PersistentPlayerId==Identity.PersistentPlayerId;});
            if(Found==Restore->Players.end())return false;
            Target=FVector(Found->Xmm/10.0,0,Found->Zmm/10.0);V.TargetMarker=Found->Marker;
        }
        V.Target.SetLocation(Target);
        // Initial placement and the native fixture reset must agree on each role.
        if(!Restore&&!Owner.ResolveIntegratedTerrainSpawn(PC,V.Target))return false;
        TransactionPeers.Add(V);
    }
    if(TransactionPeers.Num()<1||TransactionPeers.Num()>2)return false;
    if(TransactionPeers.Num()==2 && FVector::Dist(TransactionPeers[0].Target.GetLocation(),TransactionPeers[1].Target.GetLocation())<140.0)return false;
    return true;
}
bool FPWGv3D2Runtime::Quiesce()
{
    for(auto& Peer:TransactionPeers) {
        auto* PC=Peer.PC.Get();if(!PC||!PC->GetPawn())return false;
        Peer.bMoveIgnored=PC->IsMoveInputIgnored();Peer.bLookIgnored=PC->IsLookInputIgnored();
        PC->SetIgnoreMoveInput(true);PC->SetIgnoreLookInput(true);Peer.bQuiesced=true;
    }
    return true;
}
bool FPWGv3D2Runtime::Respawn(APWGv3SandboxController& PC,const FTransform& Target)
{
    if(APawn* Old=PC.GetPawn()) { PC.UnPossess();if(!Old->Destroy())return false; }
    Owner.RestartPlayerAtTransform(&PC,Target);
    APawn* Pawn=PC.GetPawn();
    return Pawn&&Pawn->HasAuthority()&&Pawn->GetController()==&PC&&
        Pawn->GetActorLocation().Equals(Target.GetLocation(),1.0)&&
        Pawn->FindComponentByClass<UCharacterMoverComponent>()!=nullptr;
}
bool FPWGv3D2Runtime::Apply(const FRequest&,const FSnapshot* Restore)
{
    for(const auto& Peer:TransactionPeers)if(!Clearance(Peer,Peer.Target,true))return false;
    // Retire actual AST pawns, then use C2 spawn/possession (never teleport a live Mover).
    for(auto& Peer:TransactionPeers) {
        auto* PC=Peer.PC.Get();if(!PC||!PC->GetPawn())return false;
        APawn* Old=PC->GetPawn();PC->UnPossess();if(!Old->Destroy())return false;
    }
    for(auto& Peer:TransactionPeers) {
        auto* PC=Peer.PC.Get();if(!PC||!Respawn(*PC,Peer.Target))return false;
        auto* PS=PC->GetPlayerState<APWGv3SandboxPlayerState>();if(!PS)return false;
        PS->PersistenceMarker=Peer.TargetMarker;PS->ForceNetUpdate();
    }
    if(Restore) { Cache.clear();for(const auto& Record:Restore->Players)Cache[Record.ProfileId]=Record; }
    else for(auto& V:Cache)V.second.Marker=0;
    return true;
}
bool FPWGv3D2Runtime::Finish()
{
    for(auto& Peer:TransactionPeers) {
        auto* PC=Peer.PC.Get();if(!PC||!PC->GetPawn())return false;
        if(Peer.bQuiesced) { PC->SetIgnoreMoveInput(false);PC->SetIgnoreLookInput(false);Peer.bQuiesced=false; }
        if(PC->IsMoveInputIgnored()||PC->IsLookInputIgnored())return false;
    }
    return true;
}
bool FPWGv3D2Runtime::Rollback()
{
    bool Ok=true;Cache=OldCache;
    for(auto& Peer:TransactionPeers) {
        auto* PC=Peer.PC.Get();if(!PC){Ok=false;continue;}
        if(APawn* Pawn=PC->GetPawn()) { PC->UnPossess();Ok=Pawn->Destroy()&&Ok; }
    }
    for(auto& Peer:TransactionPeers) {
        auto* PC=Peer.PC.Get();if(!PC){Ok=false;continue;}
        Ok=Respawn(*PC,Peer.Old)&&Ok;
        if(auto* PS=PC->GetPlayerState<APWGv3SandboxPlayerState>()){PS->PersistenceMarker=Peer.OldMarker;PS->ForceNetUpdate();}
        else Ok=false;
        if(Peer.bQuiesced){PC->SetIgnoreMoveInput(false);PC->SetIgnoreLookInput(false);Peer.bQuiesced=false;}
    }
    return Ok;
}
void FPWGv3D2Runtime::Shutdown()
{
    if(!ResetId.IsEmpty())WriteResetEvent(ResetId,TEXT("reset_failed"),FPlatformTime::Seconds()*1000.0,TEXT("NOT_READY"));
    ResetId.Reset();ResetReadyEpoch=INDEX_NONE;
    if(Service){Service->Shutdown();Service.Reset();}
    Persistence.Reset();TransactionPeers.Reset();
}

void FPWGv3D2Runtime::ProcessCommand()
{
    // Private local supervisor channel: fixed path, not network RPC or user-chosen
    // path. Supervisor must create protected DACL before process launch, bind
    // command to actual PID/run/nonce and independently authenticate principal.
    // Same local Windows user is the trusted operator, not a security boundary.
    if(PendingReply.IsValid()) {
        if(WriteReply(PrivateDir,ReplySequence,PendingReply)) {
            PendingReply.Reset();ReplyRetries=0;
        } else {
            if(++ReplyRetries==1||ReplyRetries%100==0)
                UE_LOG(LogPWGv3D2,Error,TEXT("D2 private reply pending seq=%d retries=%d"),ReplySequence,ReplyRetries);
        }
        return;
    }
    const FString Path=PrivateDir/TEXT("request.json");
    auto& FM=IFileManager::Get();
    if(!SafePrivatePath(PrivateDir)||!SafePrivatePath(Path)||!FM.DirectoryExists(*PrivateDir)||!FM.FileExists(*Path))return;
    const int64 Size=FM.FileSize(*Path);if(Size<=0||Size>160000)return;
    FString Text;if(!FFileHelper::LoadFileToString(Text,*Path))return;
    TSharedPtr<FJsonObject> J;
    const bool Parsed=FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),J)&&J.IsValid();
    if(!FM.Delete(*Path,false,false,true))return; // consume before executing
    if(!Parsed)return;
    FString Run,Nonce,Op;int32 Version=0,Pid=0,Seq=0;
    if(!Int32Field(*J,TEXT("version"),Version)||Version!=1||
       !Int32Field(*J,TEXT("pid"),Pid)||uint32(Pid)!=FPlatformProcess::GetCurrentProcessId()||
       !Int32Field(*J,TEXT("seq"),Seq)||Seq<=LastCommand||
       !J->TryGetStringField(TEXT("run_id"),Run)||Run!=Arg(TEXT("PWGv3Run="))||
       !J->TryGetStringField(TEXT("nonce"),Nonce)||Nonce!=Arg(TEXT("PWGv3Nonce="))||
       !J->TryGetStringField(TEXT("op"),Op))return;
    LastCommand=Seq;
    auto Reply=MakeShared<FJsonObject>();
    Reply->SetNumberField(TEXT("seq"),Seq);Reply->SetStringField(TEXT("op"),Op);
    Reply->SetNumberField(TEXT("pid"),Pid);
    P::Status S=P::Status::Denied;
    auto* Operator=LocalOperator();
    if(Op==TEXT("init")) {
        FString World;FGuid Id;
        S=J->TryGetStringField(TEXT("world_id"),World)&&ParseId(World,Id)?Init(Id):P::Status::BadId;
    } else if(Persistence&&Service&&Operator) {
        FString Connection;J->TryGetStringField(TEXT("connection_id"),Connection);
        auto* PC=FindPeer(Connection);
        if(Op==TEXT("issue")&&PC) {
            FString Token,Profile,Player;FGuid A,B;
            S=J->TryGetStringField(TEXT("token"),Token)&&J->TryGetStringField(TEXT("profile_id"),Profile)&&
                J->TryGetStringField(TEXT("persistent_player_id"),Player)&&ParseId(Profile,A)&&ParseId(Player,B)?
                Persistence->IssueBindingGrant(*PC,Token,A,B):P::Status::BadId;
        } else if(Op==TEXT("redeem")&&PC) {
            FString Token;S=J->TryGetStringField(TEXT("token"),Token)?Persistence->RedeemBindingGrant(*PC,Token):P::Status::BadId;
            FPlayer Record;
            if(S==P::Status::Ok&&Persistence->Resolve(*PC,Record)==P::Status::Ok) {
                auto* PS=PC->GetPlayerState<APWGv3SandboxPlayerState>();
                PS->ProfileId=Wide(Record.ProfileId);PS->PersistentPlayerId=Wide(Record.PersistentPlayerId);
                const auto Old=Cache.find(Record.ProfileId);
                if(Old!=Cache.end()&&!bImportedUnapplied) {
                    FPeer Peer;Peer.PC=PC;Peer.Target=PC->GetPawn()->GetActorTransform();
                    Peer.Target.SetLocation(FVector(Old->second.Xmm/10.0,0,Old->second.Zmm/10.0));
                    if(!Clearance(Peer,Peer.Target,false)||!Respawn(*PC,Peer.Target))S=P::Status::NotReady;
                    PS->PersistenceMarker=Old->second.Marker;
                }
                PS->ForceNetUpdate();
                if(Old==Cache.end()&&Capture(*PC,Record))Cache[Record.ProfileId]=Record;
            }
        } else if(Op==TEXT("mark")&&PC) {
            int32 Marker=0;FPlayer Record;
            if(Int32Field(*J,TEXT("marker"),Marker)&&Persistence->Resolve(*PC,Record)==P::Status::Ok) {
                auto* PS=PC->GetPlayerState<APWGv3SandboxPlayerState>();PS->PersistenceMarker=Marker;PS->ForceNetUpdate();S=P::Status::Ok;
            } else S=P::Status::BadData;
        } else if(Op==TEXT("reset")) {
            FRequest R;FString Scene;
            if(Int32Field(*J,TEXT("seed"),R.Seed)&&Int32Field(*J,TEXT("x"),R.StartX)&&
                Int32Field(*J,TEXT("z"),R.StartZ)&&J->TryGetStringField(TEXT("scenario"),Scene)) {
                auto V=F::ParseScenario(Narrow(Scene));
                if(V){R.Scene=*V;const auto Result=Service->Reset(*Operator,R);S=Result==F::Status::Ok?P::Status::Ok:P::Status::NotReady;
                    Reply->SetNumberField(TEXT("fixture_status"),int32(Result));}
                else S=P::Status::BadData;
            } else S=P::Status::BadData;
#if !UE_BUILD_SHIPPING
        } else if(Op==TEXT("gp040_np10_activate")||Op==TEXT("gp040_np10_remove")||
                  Op==TEXT("gp040_np9_activate")||Op==TEXT("gp040_np9_remove")) {
            // Non-UI integration probe: same private local supervisor, existing
            // writer receipt and real authority activation; no simulated input,
            // no extra RPC, no change to the production F9 path.
            auto* W=Owner.GetWorld();
            const auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
            const auto* GM=W?W->GetAuthGameMode<APWGv3SandboxGameMode>():nullptr;
            auto* Playground=W?APWGv3DynamicPlayground::Find(W):nullptr;
            const bool bNP10=Op==TEXT("gp040_np10_activate")||Op==TEXT("gp040_np10_remove");
            const bool bActivate=Op==TEXT("gp040_np10_activate")||Op==TEXT("gp040_np9_activate");
            const uint8 TestProtocol=bNP10?10:9;
            const TCHAR* TestOptIn=bNP10?TEXT("PWGv3GP040NP10NativeTest"):TEXT("PWGv3GP040NP9NativeTest");
            if(FParse::Param(FCommandLine::Get(),TestOptIn)&&
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))&&
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))&&
               Arg(TEXT("PWGv3Role="))==TEXT("host")&&W&&W->GetNetMode()==NM_ListenServer&&
               Operator->HasAuthority()&&Operator->IsLocalController()&&Operator->GetWorld()==W&&
               Operator->J3LocalWriterReady()&&GS&&GS->bFixtureReady&&!GS->bPersistenceEnabled&&
               GS->PlayerArray.Num()==2&&GM&&GM->IsGateOpen()&&
               APWGv3DynamicPlayground::J3Requested()&&
               APWGv3DynamicPlayground::TraversalNPProtocolRequested()==TestProtocol&&
               Playground&&!Playground->IsReference()){
                if(bActivate&&!Playground->IsActive()){
                    S=Playground->Activate()?P::Status::Ok:P::Status::NotReady;
                    if(bNP10){UE_LOG(LogPWGv3D2,Display,TEXT("GP040_NP10_NATIVE_TEST_ACTIVATE accepted=%d"),int32(S==P::Status::Ok));}
                    else{UE_LOG(LogPWGv3D2,Display,TEXT("GP040_NP9_NATIVE_TEST_ACTIVATE accepted=%d"),int32(S==P::Status::Ok));}
                }else if(!bActivate&&Playground->IsActive()){
                    S=Operator->RequestLocalJ3Removal()?P::Status::Ok:P::Status::NotReady;
                    if(bNP10){UE_LOG(LogPWGv3D2,Display,TEXT("GP040_NP10_NATIVE_TEST_REMOVE accepted=%d"),int32(S==P::Status::Ok));}
                    else{UE_LOG(LogPWGv3D2,Display,TEXT("GP040_NP9_NATIVE_TEST_REMOVE accepted=%d"),int32(S==P::Status::Ok));}
                }
            }
#endif
        } else if(Op==TEXT("save")||Op==TEXT("load")||Op==TEXT("peer_save")) {
            if(Op==TEXT("peer_save")&&(!PC||PC->IsLocalController()))S=P::Status::Denied;
            else {
                const auto Result=Op==TEXT("load")?Service->Load(*Operator):Service->Save(Op==TEXT("peer_save")?*PC:*Operator);
                S=Result.Storage.Code;Reply->SetNumberField(TEXT("bytes"),double(Result.Storage.Bytes));
                Reply->SetNumberField(TEXT("duration_ms"),Result.DurationMs);
                Reply->SetBoolField(TEXT("lifecycle_complete"),Result.bLifecycleComplete);
                if(Op==TEXT("load")&&S==P::Status::Ok)bImportedUnapplied=false;
            }
        } else if(Op==TEXT("import")) {
            FString Hex,Expected,SourceSession;TArray<uint8> Bytes;
            FString Hash;
            FSnapshot Snapshot;
            if(!J->TryGetStringField(TEXT("bytes_hex"),Hex)||!J->TryGetStringField(TEXT("sha256"),Expected)||
               !J->TryGetStringField(TEXT("source_session"),SourceSession)||!ReadHex(Hex,Bytes)||
               !SHA256(Bytes,Hash)||
               !Hash.Equals(Expected,ESearchCase::IgnoreCase))S=P::Status::Denied;
            else {
                const auto Decoded=P::Decode(std::string(reinterpret_cast<const char*>(Bytes.GetData()),Bytes.Num()),Snapshot);
                if(Decoded!=P::Status::Ok)S=Decoded;
                else if(Snapshot.SessionId!=Narrow(SourceSession))S=P::Status::Denied;
                else {
                    const auto Result=Persistence->ImportVerified(Bytes);S=Result.Code;
                    if(S==P::Status::Ok){Cache.clear();for(const auto& Record:Snapshot.Players)Cache[Record.ProfileId]=Record;bImportedUnapplied=true;}
                    Reply->SetNumberField(TEXT("bytes"),double(Result.Bytes));
                }
            }
        }
    }
    Reply->SetStringField(TEXT("status"),Wide(P::StatusName(S)));
    if(Service)Reply->SetStringField(TEXT("panel_status"),Service->LastStatus());
    if(auto* GS=Owner.GetWorld()->GetGameState<APWGv3SandboxGameState>()){
        Reply->SetStringField(TEXT("world_id"),GS->WorldId);Reply->SetStringField(TEXT("session_id"),GS->SessionId);
        Reply->SetBoolField(TEXT("fixture_ready"),GS->bFixtureReady);Reply->SetNumberField(TEXT("ready_epoch"),GS->ReadyEpoch);
    }
    ReplySequence=Seq;
    PendingReply=Reply;
    if(WriteReply(PrivateDir,ReplySequence,PendingReply))PendingReply.Reset();
    else UE_LOG(LogPWGv3D2,Warning,TEXT("D2 private reply retained seq=%d"),ReplySequence);
}
