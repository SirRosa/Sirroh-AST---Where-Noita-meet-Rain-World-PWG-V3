#include "Persistence/PWGv3SandboxPersistence.h"
#include "Persistence/PWGv3WriterCommitEvidence.h"
#include "HAL/PlatformProcess.h"
#include "PWGv3SandboxGameMode.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include <cmath>
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace P = PWGv3Persistence;
DEFINE_LOG_CATEGORY_STATIC(LogPWGv3Persistence, Log, All);

namespace
{
FString ReadArg(const TCHAR* Key)
{
    FString Value;
    FParse::Value(FCommandLine::Get(), Key, Value);
    return Value;
}
std::string Narrow(const FString& Value) { return std::string(TCHAR_TO_UTF8(*Value)); }
std::string Id(const FGuid& Value) { return Narrow(Value.ToString(EGuidFormats::Digits).ToLower()); }
P::fs::path NativePath(FString Value)
{
    Value = FPaths::ConvertRelativePathToFull(Value);
    FPaths::NormalizeDirectoryName(Value);
#if PLATFORM_WINDOWS
    return P::fs::path(*Value).lexically_normal();
#else
    return P::fs::path(Narrow(Value)).lexically_normal();
#endif
}
FString DisplayPath(const P::fs::path& Path)
{
#if PLATFORM_WINDOWS
    return FString(Path.c_str());
#else
    return FString(UTF8_TO_TCHAR(Path.c_str()));
#endif
}
bool LocalPhysicalPolicy(const P::fs::path& Path)
{
#if PLATFORM_WINDOWS
    // Native persistence is restricted to fixed local volumes. Reject UNC,
    // reparse points (including junctions), inaccessible paths and other errors.
    if (!Path.has_root_name() || ::GetDriveTypeW(Path.root_path().c_str()) != DRIVE_FIXED)
        return false;
    const DWORD Attr = ::GetFileAttributesW(Path.c_str());
    if (Attr == INVALID_FILE_ATTRIBUTES)
    {
        const DWORD Error = ::GetLastError();
        return Error == ERROR_FILE_NOT_FOUND || Error == ERROR_PATH_NOT_FOUND;
    }
    return !(Attr & FILE_ATTRIBUTE_REPARSE_POINT);
#else
    return false; // production adapter intentionally Windows-only until verified
#endif
}
// An observation of the actual operator and fixture, not a supervisor attestation.
struct FWriterFixtureContext
{
    FString Connection, World, Session, Commit, Build, Scenario;
    int32 PawnEpoch=0, ReadyEpoch=INDEX_NONE, Seed=0;
    bool Same(const FWriterFixtureContext& B) const
    {
        return Connection==B.Connection && World==B.World && Session==B.Session &&
            Commit==B.Commit && Build==B.Build && Scenario==B.Scenario &&
            PawnEpoch==B.PawnEpoch && ReadyEpoch==B.ReadyEpoch && Seed==B.Seed;
    }
    TSharedPtr<FJsonObject> Json() const
    {
        auto J=MakeShared<FJsonObject>();
        J->SetStringField(TEXT("kind"),TEXT("host_save"));
        J->SetNumberField(TEXT("pid"),FPlatformProcess::GetCurrentProcessId());
        J->SetStringField(TEXT("connection_id"),Connection);
        J->SetStringField(TEXT("world_id"),World);
        J->SetStringField(TEXT("session_id"),Session);
        J->SetStringField(TEXT("commit"),Commit);
        J->SetStringField(TEXT("build_id"),Build);
        J->SetStringField(TEXT("scenario"),Scenario);
        J->SetNumberField(TEXT("seed"),Seed);
        J->SetNumberField(TEXT("pawn_epoch"),PawnEpoch);
        J->SetNumberField(TEXT("ready_epoch"),ReadyEpoch);
        return J;
    }
};
bool CaptureWriterFixture(const APWGv3SandboxGameMode& Owner,
                          const APWGv3SandboxController& Operator,FWriterFixtureContext& Out)
{
    const auto* W=Owner.GetWorld();
    const auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
    const auto* PS=Operator.GetPlayerState<APWGv3SandboxPlayerState>();
    const APawn* Pawn=Operator.GetPawn();
    if(!GS||!GS->bFixtureReady||!GS->bPersistenceEnabled||!PS||PS->PawnEpoch<=0||
       GS->ReadyEpoch<0||!Pawn||Pawn->GetController()!=&Operator||!Pawn->HasAuthority()||
       !Operator.HasAuthority()||!Operator.IsLocalController()||
       !P::ValidId(Narrow(PS->ConnectionId.ToLower()))||
       !P::ValidId(Narrow(GS->WorldId.ToLower()))||!P::ValidId(Narrow(GS->SessionId.ToLower())))
        return false;
    Out.Connection=PS->ConnectionId;Out.World=GS->WorldId;Out.Session=GS->SessionId;
    Out.PawnEpoch=PS->PawnEpoch;Out.ReadyEpoch=GS->ReadyEpoch;
    Out.Seed=GS->EffectiveSeed;Out.Scenario=GS->EffectiveScenario;
    Out.Commit=ReadArg(TEXT("PWGv3Commit="));Out.Build=ReadArg(TEXT("PWGv3Build="));
    return P::SafeToken(Narrow(Out.Commit))&&P::SafeToken(Narrow(Out.Build));
}
double MonoMs() { return FPlatformTime::Seconds() * 1000.0; }
struct FBusyScope
{
    explicit FBusyScope(bool& InBusy) : Busy(InBusy) { Busy = true; }
    ~FBusyScope() { Busy = false; }
    bool& Busy;
};
bool ToMm(double Cm, std::int64_t& Out)
{
    if (!std::isfinite(Cm) || std::abs(Cm) > P::PositionLimitMm / 10.0) return false;
    Out = std::llround(Cm * 10.0);
    return true;
}
}

FPWGv3SandboxPersistence::FPWGv3SandboxPersistence(APWGv3SandboxGameMode& InOwner)
    : Owner(InOwner) {}

bool FPWGv3SandboxPersistence::CheckContext() const
{
    if (!IsInGameThread() || !Owner.HasAuthority() || !Owner.IsGateOpen() ||
        !Owner.GetWorld() || Owner.GetWorld()->GetAuthGameMode() != &Owner ||
        FParse::Param(FCommandLine::Get(), TEXT("PWGv3DiagnosticA"))) return false;
    FString Reason;
    if (!APWGv3SandboxGameMode::IsIsolatedSandbox(Owner.GetWorld(), Reason)) return false;
    const FString Role = ReadArg(TEXT("PWGv3Role="));
    return (Role == TEXT("standalone") && Owner.GetNetMode() == NM_Standalone) ||
           (Role == TEXT("host") && Owner.GetNetMode() == NM_ListenServer);
}
FPWGv3SandboxPersistence::EStatus FPWGv3SandboxPersistence::Initialize(const FGuid& InWorldId)
{
    if (!CheckContext()) return EStatus::Denied;
    if (bInitialized) return EStatus::Conflict;
    WorldId = InWorldId;
    SessionId = FGuid::NewGuid();
    Root.Project = NativePath(FPaths::ProjectDir());
    Root.ActualSaved = NativePath(FPaths::ProjectSavedDir());
    Root.Run = Narrow(ReadArg(TEXT("PWGv3Run=")));
    Root.Role = Narrow(ReadArg(TEXT("PWGv3Role=")));
    Nonce = ReadArg(TEXT("PWGv3Nonce="));
    if (!P::SafeToken(Root.Run) || !P::SafeToken(Narrow(Nonce))) return EStatus::BadPath;
    // Derive the attempt from actual FPaths, not from an unverified CLI claim.
    for (unsigned Attempt = 1; Attempt <= 99; ++Attempt)
    {
        Root.Attempt = Attempt;
        if (P::ValidateRoot(Root, LocalPhysicalPolicy) == EStatus::Ok) break;
    }
    if (Root.Attempt > 99 || P::ValidateRoot(Root, LocalPhysicalPolicy) != EStatus::Ok)
        return EStatus::BadPath;
    const auto Bridge = Root.ActualSaved.parent_path() / "bridge";
    if (NativePath(ReadArg(TEXT("PWGv3Evidence="))) != Bridge ||
        !P::SafePhysical(Bridge, LocalPhysicalPolicy)) return EStatus::BadPath;
    std::error_code Error;
    if (!P::fs::is_directory(Bridge, Error) || Error) return EStatus::BadPath;
    bEnabled = FParse::Param(FCommandLine::Get(), TEXT("PWGv3Persistence"));
    const auto Result = Store.Open(P::Access::ServerInternal, bEnabled, Root,
                                  Id(WorldId), Id(SessionId), LocalPhysicalPolicy);
    bInitialized = Result == EStatus::Ok;
    return Result;
}
bool FPWGv3SandboxPersistence::IsServerPeer(const APWGv3SandboxController& PC) const
{
    return CheckContext() && bInitialized && PC.HasAuthority() && PC.GetWorld() == Owner.GetWorld() &&
        PC.GetPlayerState<APWGv3SandboxPlayerState>() != nullptr;
}
bool FPWGv3SandboxPersistence::IsOperator(const APWGv3SandboxController& PC) const
{
    // A remote controller has authority on the server too; locality is required.
    return IsServerPeer(PC) && PC.IsLocalController();
}
FPWGv3SandboxPersistence::EStatus FPWGv3SandboxPersistence::IssueBindingGrant(
    APWGv3SandboxController& PC, const FString& Token, const FGuid& ProfileId, const FGuid& PersistentPlayerId)
{
    if (!IsServerPeer(PC)) return EStatus::Denied;
    if (bBusy) return EStatus::Conflict;
    const auto* PS = PC.GetPlayerState<APWGv3SandboxPlayerState>();
    return Store.IssueGrant(P::Access::ServerInternal, Narrow(Token), Narrow(PS->ConnectionId.ToLower()),
                           Id(ProfileId), Id(PersistentPlayerId));
}
FPWGv3SandboxPersistence::EStatus FPWGv3SandboxPersistence::RedeemBindingGrant(
    APWGv3SandboxController& PC, const FString& Token)
{
    if (!IsServerPeer(PC)) return EStatus::Denied;
    if (bBusy) return EStatus::Conflict;
    return Store.RedeemGrant(P::Access::ServerInternal, Narrow(Token),
        Narrow(PC.GetPlayerState<APWGv3SandboxPlayerState>()->ConnectionId.ToLower()));
}
FPWGv3SandboxPersistence::EStatus FPWGv3SandboxPersistence::Unbind(APWGv3SandboxController& PC)
{
    if (!IsServerPeer(PC)) return EStatus::Denied;
    if (bBusy) return EStatus::Conflict;
    return Store.Unbind(P::Access::ServerInternal,
        Narrow(PC.GetPlayerState<APWGv3SandboxPlayerState>()->ConnectionId.ToLower()));
}
FPWGv3SandboxPersistence::EStatus FPWGv3SandboxPersistence::Resolve(
    APWGv3SandboxController& PC, FPlayer& Out) const
{
    if (!IsServerPeer(PC)) return EStatus::Denied;
    return Store.Resolve(P::Access::ServerInternal,
        Narrow(PC.GetPlayerState<APWGv3SandboxPlayerState>()->ConnectionId.ToLower()), Out);
}
P::Result FPWGv3SandboxPersistence::ImportVerified(const TArray<uint8>& Bytes)
{
    if (!CheckContext() || !bInitialized) return {EStatus::Denied};
    if (bBusy) return {EStatus::Conflict};
    if (Bytes.Num() <= 0 || static_cast<std::size_t>(Bytes.Num()) > P::MaxBytes)
        return {EStatus::BadData};
    FBusyScope Guard(bBusy);
    const auto Result = Store.ImportVerified(P::Access::ServerOperator,
        std::string(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num()));
    UE_LOG(LogPWGv3Persistence, Display, TEXT("PWGv3_D_IMPORT status=%s bytes=%llu"),
        UTF8_TO_TCHAR(P::StatusName(Result.Code)), static_cast<unsigned long long>(Result.Bytes));
    return Result;
}
FPWGv3SandboxPersistence::EStatus FPWGv3SandboxPersistence::ValidateFixtureRequest(
    const APWGv3SandboxController& Operator, int32 Seed, const FString& Scenario) const
{
    (void)Seed; // all int32 values valid at D layer, F owns scenario/seed semantic constraints
    if (!IsOperator(Operator)) return EStatus::Denied;
    if (bBusy) return EStatus::Conflict;
    return P::SafeToken(Narrow(Scenario)) ? EStatus::Ok : EStatus::BadData;
}
FPWGv3SandboxPersistence::EStatus FPWGv3SandboxPersistence::ObserveOnline(
    FSnapshot& Snapshot, bool bVerifyOnly) const
{
    const UWorld* World = Owner.GetWorld();
    if (!World) return EStatus::NotReady;
    const auto* GS = World->GetGameState<APWGv3SandboxGameState>();
    if (!GS || !GS->bFixtureReady) return EStatus::NotReady;
    if (bVerifyOnly)
    {
        if (Snapshot.Seed != GS->EffectiveSeed || Snapshot.Scenario != Narrow(GS->EffectiveScenario))
            return EStatus::BadData;
    }
    else
    {
        Snapshot.Seed = GS->EffectiveSeed;
        Snapshot.Scenario = Narrow(GS->EffectiveScenario);
    }
    unsigned Seen = 0;
    for (auto It = World->GetPlayerControllerIterator(); It; ++It)
    {
        auto* PC = Cast<APWGv3SandboxController>(It->Get());
        if (!PC || !IsServerPeer(*PC)) return EStatus::NotReady;
        const auto* PS = PC->GetPlayerState<APWGv3SandboxPlayerState>();
        const APawn* Pawn = PC->GetPawn();
        if (!Pawn || !Pawn->HasAuthority() || PS->PawnEpoch <= 0) return EStatus::NotReady;
        FPlayer Identity;
        const auto Status = Resolve(*PC, Identity);
        if (Status != EStatus::Ok) return Status;
        auto Record = std::find_if(Snapshot.Players.begin(), Snapshot.Players.end(),
            [&Identity](const FPlayer& P) { return P.ProfileId == Identity.ProfileId &&
                P.PersistentPlayerId == Identity.PersistentPlayerId; });
        if (Record == Snapshot.Players.end()) return EStatus::Conflict;
        const FVector Position = Pawn->GetActorLocation();
        std::int64_t X=0,Z=0;
        if (!std::isfinite(Position.Y) || std::abs(Position.Y) > 1.0 ||
            !ToMm(Position.X,X) || !ToMm(Position.Z,Z)) return EStatus::BadData;
        if (bVerifyOnly)
        {
            // 1 cm explicit readback tolerance. F/D2 must apply through correct
            // Mover/possession lifecycle, never use a per-tick teleport loop.
            if (std::abs(Record->Xmm-X)>10 || std::abs(Record->Zmm-Z)>10) return EStatus::BadData;
        }
        else { Record->Xmm=X; Record->Zmm=Z; }
        ++Seen;
    }
    return Seen > 0 ? EStatus::Ok : EStatus::NotReady;
}
bool FPWGv3SandboxPersistence::AppendLifecycle(
    const FString& OperationId, const TCHAR* Operation, const TCHAR* Event, double Time,
    const P::Result* Result, double DurationMs, const TSharedPtr<FJsonObject>& RoleEvidence) const
{
    if (!CheckContext() || !bInitialized || P::ValidateRoot(Root, LocalPhysicalPolicy)!=EStatus::Ok)
        return false;
    const auto Bridge = Root.ActualSaved.parent_path() / "bridge";
    const auto Path = Bridge / "lifecycle.jsonl";
    std::error_code Error;
    if (!P::SafePhysical(Path,LocalPhysicalPolicy) || !P::fs::is_directory(Bridge,Error) || Error)
        return false;
    if (!P::IsAbsent(Path) && (!P::fs::is_regular_file(Path,Error) || Error)) return false;
    const auto Json = MakeShared<FJsonObject>();
    Json->SetNumberField(TEXT("version"), 1);
    Json->SetStringField(TEXT("run_id"), UTF8_TO_TCHAR(Root.Run.c_str()));
    Json->SetStringField(TEXT("role"), UTF8_TO_TCHAR(Root.Role.c_str()));
    Json->SetStringField(TEXT("nonce"), Nonce);
    Json->SetStringField(TEXT("operation_id"), OperationId);
    Json->SetStringField(TEXT("operation"), Operation);
    Json->SetStringField(TEXT("event"), Event);
    Json->SetStringField(TEXT("utc"), FDateTime::UtcNow().ToIso8601());
    Json->SetNumberField(TEXT("mono_ms"), Time);
    if(RoleEvidence.IsValid()) Json->SetObjectField(TEXT("role_evidence"),RoleEvidence);
    if (Result)
    {
        Json->SetStringField(TEXT("status"), UTF8_TO_TCHAR(P::StatusName(Result->Code)));
        Json->SetNumberField(TEXT("duration_ms"), DurationMs);
        if (Result->Code==EStatus::Ok)
            Json->SetNumberField(TEXT("bytes"), static_cast<double>(Result->Bytes));
    }
    FString Line;
    auto Writer = TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Line);
    if (!FJsonSerializer::Serialize(Json, Writer)) return false;
    Line += TEXT("\n");
    return FFileHelper::SaveStringToFile(Line,*DisplayPath(Path),
        FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),FILEWRITE_Append);
}
FPWGv3SandboxPersistence::FOperation FPWGv3SandboxPersistence::Save(
    APWGv3SandboxController& Operator, std::vector<FPlayer> ServerPlayers, int32 FixtureMarker)
{
    FOperation Op;
    if (!IsOperator(Operator)) { Op.Storage.Code=EStatus::Denied; return Op; }
    if (bBusy) { Op.Storage.Code=EStatus::Conflict; return Op; }
    FBusyScope Guard(bBusy);
    const FString Key=FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower();
    const double Begin=MonoMs();
    const bool bObserve=Root.Role=="host"&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2RoleEvidence"));
    if(bObserve) RoleSaveMatch=nullptr; // a new authorized attempt invalidates the previous unused witness
    FWriterFixtureContext Before,After;
    TOptional<FSnapshot> CommittedSnapshot;
    const bool bCaptured=bObserve&&CaptureWriterFixture(Owner,Operator,Before)&&
        Narrow(Before.World.ToLower())==Id(WorldId)&&Narrow(Before.Session.ToLower())==Id(SessionId);
    bool bCommitReadback=false;
    const auto BeginEvidence=bCaptured?Before.Json():TSharedPtr<FJsonObject>();
    if (!AppendLifecycle(Key,TEXT("save"),TEXT("save_begin"),Begin,nullptr,0.0,BeginEvidence))
    { Op.Storage.Code=EStatus::IoError; return Op; }
    if (!bEnabled) Op.Storage.Code=EStatus::Disabled;
    else
    {
        FSnapshot S;
        S.WorldId=Id(WorldId); S.SessionId=Id(SessionId);
        S.FixtureMarker=FixtureMarker; S.Players=std::move(ServerPlayers);
        Op.Storage.Code=ObserveOnline(S,false);
        if (Op.Storage.Code==EStatus::Ok)
        {
            Op.Storage=Store.Save(P::Access::ServerOperator,S);
            if(bCaptured) {
                bCommitReadback=P::ObserveCommittedHostSave(Root,S,Op.Storage,LocalPhysicalPolicy);
                if(bCommitReadback) CommittedSnapshot=MoveTemp(S);
            }
        }
    }
    const double End=MonoMs();
    Op.DurationMs=End-Begin;
    auto EndEvidence=bCaptured?Before.Json():TSharedPtr<FJsonObject>();
    const bool bCurrent=bCaptured&&CaptureWriterFixture(Owner,Operator,After)&&Before.Same(After);
    if(EndEvidence.IsValid())
    {
        EndEvidence->SetBoolField(TEXT("fixture_current"),bCurrent);
        EndEvidence->SetBoolField(TEXT("commit_readback"),bCurrent&&bCommitReadback);
        if(bCurrent&&bCommitReadback)
            EndEvidence->SetStringField(TEXT("physical_file"),DisplayPath(Op.Storage.PhysicalFile));
    }
    Op.bLifecycleComplete=AppendLifecycle(Key,TEXT("save"),TEXT("save_end"),End,&Op.Storage,Op.DurationMs,EndEvidence);
    if (!Op.bLifecycleComplete) UE_LOG(LogPWGv3Persistence,Error,TEXT("Save result exists but lifecycle end failed"));
    if(Op.bLifecycleComplete&&bCurrent&&bCommitReadback&&CommittedSnapshot.IsSet())
    {
        RoleSaveMatch=[this,Before,Key,Snapshot=MoveTemp(CommittedSnapshot.GetValue()),Result=Op.Storage,End]
            (const APWGv3SandboxController& PC,const FString& OperationId,const FString& PhysicalFile)
        {
            FWriterFixtureContext Current;
            return IsOperator(PC)&&IsEnabled()&&OperationId==Key&&
                P::WriterReceiptFresh(End/1000.0,MonoMs()/1000.0)&&
                CaptureWriterFixture(Owner,PC,Current)&&Before.Same(Current)&&
                NativePath(PhysicalFile)==Result.PhysicalFile&&
                P::ObserveCommittedHostSave(Root,Snapshot,Result,LocalPhysicalPolicy);
        };
    }
    return Op;
}
bool FPWGv3SandboxPersistence::ConsumeRoleSaveEvidence(const APWGv3SandboxController& Operator,
    const FString& OperationId,const FString& PhysicalFile)
{
    if(!RoleSaveMatch||!RoleSaveMatch(Operator,OperationId,PhysicalFile))return false;
    RoleSaveMatch=nullptr;
    return true;
}
FPWGv3SandboxPersistence::FOperation FPWGv3SandboxPersistence::LoadAndApply(
    APWGv3SandboxController& Operator, TFunctionRef<bool(const FSnapshot&)> ApplyAndVerify)
{
    FOperation Op;
    if (!IsOperator(Operator)) { Op.Storage.Code=EStatus::Denied; return Op; }
    if (bBusy) { Op.Storage.Code=EStatus::Conflict; return Op; }
    FBusyScope Guard(bBusy);
    const FString Key=FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower();
    const double Begin=MonoMs();
    if (!AppendLifecycle(Key,TEXT("load"),TEXT("load_begin"),Begin))
    { Op.Storage.Code=EStatus::IoError; return Op; }
    FSnapshot S;
    Op.Storage=Store.Load(P::Access::ServerOperator,S);
    if (Op.Storage.Code==EStatus::Ok)
    {
        if (!ApplyAndVerify(S)) Op.Storage.Code=EStatus::NotReady;
        else Op.Storage.Code=ObserveOnline(S,true);
    }
    const double End=MonoMs();
    Op.DurationMs=End-Begin;
    Op.bLifecycleComplete=AppendLifecycle(Key,TEXT("load"),TEXT("load_end"),End,&Op.Storage,Op.DurationMs);
    if (!Op.bLifecycleComplete) UE_LOG(LogPWGv3Persistence,Error,TEXT("Load result exists but lifecycle end failed"));
    return Op;
}
