#include "PWGv3SandboxGameMode.h"
#include "Camera/CameraActor.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "InputAction.h"
#include "HAL/PlatformOutputDevices.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "MoverComponent.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformProcess.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonSerializer.h"
#include "Net/UnrealNetwork.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogPWGv3Sandbox, Log, All);
static const TCHAR* MapPackage = TEXT("/AST_PWGv3/Maps/L_PWGv3_Sandbox");
static const TCHAR* PawnClassPath = TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C");
static const TCHAR* GIClassPath = TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C");
static FString Canonical(FString Path)
{
    Path = FPaths::ConvertRelativePathToFull(Path);
    FPaths::NormalizeDirectoryName(Path);
    FPaths::CollapseRelativeDirectories(Path);
    return Path;
}
static FString Arg(const TCHAR* Key)
{
    FString Value;
    FParse::Value(FCommandLine::Get(), Key, Value);
    return Value;
}
static bool SafeToken(const FString& S)
{
    if (S.IsEmpty() || S.Len() > 80) return false;
    for (TCHAR C : S)
        if (!((C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') ||
              (C >= '0' && C <= '9') || C == '-' || C == '_')) return false;
    return true;
}
static bool NoReparse(FString Path)
{
#if PLATFORM_WINDOWS
    Path = Canonical(Path);
    while (!Path.IsEmpty())
    {
        const DWORD Attr = ::GetFileAttributesW(*Path);
        if (Attr != INVALID_FILE_ATTRIBUTES && (Attr & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
        const FString Parent = FPaths::GetPath(Path);
        if (Parent == Path || Parent.IsEmpty()) break;
        Path = Parent;
    }
    return true;
#else
    return false;
#endif
}
static bool IsInsideRole(const FString& Path, const FString& Root)
{
    return Canonical(Path).StartsWith(Canonical(Root) + TEXT("/"), ESearchCase::IgnoreCase) && NoReparse(Path);
}
static bool AtomicJson(const FString& Dir, const FString& Name, const TSharedPtr<FJsonObject>& Object)
{
    FString Out;
    auto Writer = TJsonWriterFactory<>::Create(&Out);
    if (!FJsonSerializer::Serialize(Object, Writer)) return false;
    if (!IFileManager::Get().DirectoryExists(*Dir) || !NoReparse(Dir)) return false;
    const FString Dest = Dir / Name, Temp = Dest + TEXT(".tmp");
    if (!NoReparse(Dest) || !NoReparse(Temp)) return false;
    if (!FFileHelper::SaveStringToFile(Out, *Temp, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return false;
#if PLATFORM_WINDOWS
    // Unlike IFileManager::Move(replace=true), do not unlink the destination before rename.
    // If a reader has denied delete sharing the old complete snapshot stays available.
    return ::MoveFileExW(*Temp, *Dest, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return false;
#endif
}
static bool IsLegacyDiagnostic()
{
    return FParse::Param(FCommandLine::Get(), TEXT("PWGv3DiagnosticA"));
}
static bool IsSandboxMap(const UWorld* World)
{
    if (!World || !World->IsGameWorld()) return false;
    const FString Package = World->GetOutermost()->GetName();
    return FPackageName::GetLongPackagePath(Package) == TEXT("/AST_PWGv3/Maps") &&
        UWorld::RemovePIEPrefix(FPackageName::GetShortName(Package)) == TEXT("L_PWGv3_Sandbox");
}
bool APWGv3SandboxGameMode::IsIsolatedSandbox(const UWorld* World, FString& Reason)
{
    if (!IsSandboxMap(World)) { Reason = TEXT("wrong_map"); return false; }
    if (!FParse::Param(FCommandLine::Get(), TEXT("PWGv3Sandbox"))) { Reason = TEXT("missing_opt_in"); return false; }
    // C deliberately denies PIE until a separately isolated editor process is proven.
    if (World->WorldType == EWorldType::PIE) { Reason = TEXT("PIE_not_authorized"); return false; }
    const FString Expected = Arg(TEXT("PWGv3ExpectedSavedDir="));
    const FString Run = Arg(TEXT("PWGv3Run=")), Role = Arg(TEXT("PWGv3Role="));
    if (Expected.IsEmpty() || !SafeToken(Run) || !SafeToken(Role)) { Reason = TEXT("invalid_run_root_role"); return false; }
    const FString Base = Canonical(FPaths::ProjectDir() / TEXT("Saved/ChatGPT/PWGv3/GP-010") / Run);
    const FString Actual = Canonical(FPaths::ProjectSavedDir());
    bool bAllowed = false;
    if (IsLegacyDiagnostic())
        bAllowed = Actual.Equals(Canonical(Base / TEXT("GP-010-A/isolated") / Role / TEXT("Saved")), ESearchCase::IgnoreCase);
    else if (Role == TEXT("standalone") || Role == TEXT("host") || Role == TEXT("client"))
    {
        for (int32 Attempt = 1; Attempt <= 99; ++Attempt)
            if (Actual.Equals(Canonical(Base / TEXT("GP-010-B/roles") / Role / FString::FromInt(Attempt) / TEXT("Saved")), ESearchCase::IgnoreCase))
            { bAllowed = true; break; }
    }
    if (!bAllowed || !Actual.Equals(Canonical(Expected), ESearchCase::IgnoreCase) || !NoReparse(Actual))
    { Reason = TEXT("save_root_mismatch_or_reparse"); return false; }
    if (!IsLegacyDiagnostic())
    {
        const FString Evidence = Arg(TEXT("PWGv3Evidence="));
        if (Evidence.IsEmpty() || !Canonical(Evidence).Equals(Canonical(FPaths::GetPath(Actual) / TEXT("bridge")), ESearchCase::IgnoreCase) || !NoReparse(Evidence))
        { Reason = TEXT("bridge_root_mismatch"); return false; }
        if (!World->GetGameInstance() || World->GetGameInstance()->GetClass()->GetPathName() != GIClassPath)
        { Reason = TEXT("wrong_game_instance"); return false; }
    }
    Reason = TEXT("ok");
    return true;
}
static bool PhysicalProbe()
{
    const FString Slot = TEXT("PWGv3CProbe_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString File = FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Slot + TEXT(".sav"));
    if (!NoReparse(File) || IFileManager::Get().FileExists(*File)) return false;
    auto* Save = Cast<UPWGv3ProbeSaveGame>(UGameplayStatics::CreateSaveGameObject(UPWGv3ProbeSaveGame::StaticClass()));
    if (!Save) return false;
    Save->Payload = Slot;
    const bool bSaved = UGameplayStatics::SaveGameToSlot(Save, Slot, 0);
    const int64 Bytes = IFileManager::Get().FileSize(*File);
    const auto* Loaded = Cast<UPWGv3ProbeSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
    const bool bLoaded = Loaded && Loaded->Payload == Slot;
    const bool bDeleted = UGameplayStatics::DeleteGameInSlot(Slot, 0);
    const bool bOK = bSaved && Bytes > 0 && bLoaded && bDeleted && !IFileManager::Get().FileExists(*File);
    UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_PHYSICAL_PROBE ok=%d bytes=%lld file=%s"), bOK, Bytes, *Canonical(File));
    return bOK;
}
static int32 LegacyActors(UWorld* World)
{
    int32 Count = 0;
    for (TActorIterator<AActor> It(World); It; ++It)
        for (UClass* C = It->GetClass(); C; C = C->GetSuperClass())
            if (C->GetName() == TEXT("PWGv2Generator") || C->GetName() == TEXT("POIGenerator") ||
                C->GetName() == TEXT("PWGGameMode") || C->GetName() == TEXT("PWGPlayerController")) { ++Count; break; }
    return Count;
}
static void ConstrainPawn(APawn* Pawn)
{
    if (auto* Mover = Pawn ? Pawn->FindComponentByClass<UMoverComponent>() : nullptr)
    {
        FPlanarConstraint Plane;
        Plane.bConstrainToPlane = true;
        Plane.PlaneConstraintNormal = FVector(0,1,0);
        Plane.PlaneConstraintOrigin = FVector::ZeroVector;
        Mover->SetPlanarConstraint(Plane);
    }
}
void APWGv3SandboxPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(APWGv3SandboxPlayerState, ConnectionId);
    DOREPLIFETIME(APWGv3SandboxPlayerState, PawnEpoch);
}
void APWGv3SandboxGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(APWGv3SandboxGameState, bFixtureReady);
    DOREPLIFETIME(APWGv3SandboxGameState, EffectiveSeed);
    DOREPLIFETIME(APWGv3SandboxGameState, EffectiveScenario);
    DOREPLIFETIME(APWGv3SandboxGameState, ReadyEpoch);
}
bool APWGv3SandboxGameState::BeginFixtureReset()
{
    FString Reason;
    if (!HasAuthority() || !bFixtureReady || bResetPending ||
        !APWGv3SandboxGameMode::IsIsolatedSandbox(GetWorld(), Reason)) return false;
    bFixtureReady = false;
    bResetPending = true;
    ForceNetUpdate();
    return true;
}
bool APWGv3SandboxGameState::CommitFixtureReady(int32 Seed, const FString& Scenario)
{
    FString Reason;
    if (!HasAuthority() || !SafeToken(Scenario) || (bEverCommitted && !bResetPending) ||
        !APWGv3SandboxGameMode::IsIsolatedSandbox(GetWorld(), Reason)) return false;
    EffectiveSeed = Seed;
    EffectiveScenario = Scenario;
    if (bEverCommitted) ++ReadyEpoch;
    bEverCommitted = true;
    bResetPending = false;
    bFixtureReady = true;
    ForceNetUpdate();
    return true;
}
bool APWGv3SandboxController::RecordWriterObservation(bool bLegacyActive, const TArray<FString>& PhysicalWriterPaths)
{
    FString Reason;
    bWriterObservationValid = false;
    bLegacyWritersActive = true;
    ObservedWriterPaths.Reset();
    PublishedReadyEpoch = INDEX_NONE;
    if (!IsLocalController() || !APWGv3SandboxGameMode::IsIsolatedSandbox(GetWorld(), Reason) ||
        PhysicalWriterPaths.IsEmpty()) return false;
    const FString Root = FPaths::GetPath(Canonical(FPaths::ProjectSavedDir()));
    for (const FString& Path : PhysicalWriterPaths)
    {
        if (!IsInsideRole(Path, Root) || (!IFileManager::Get().FileExists(*Path) &&
            !IFileManager::Get().DirectoryExists(*Path))) return false;
        ObservedWriterPaths.AddUnique(Canonical(Path));
    }
    bLegacyWritersActive = bLegacyActive;
    bWriterObservationValid = true;
    return true;
}
APWGv3SandboxController::APWGv3SandboxController()
{
    bAutoManageActiveCameraTarget = false;
    PrimaryActorTick.bCanEverTick = true;
}
void APWGv3SandboxController::BeginPlay()
{
    Super::BeginPlay();
    FString Reason;
    if (!APWGv3SandboxGameMode::IsIsolatedSandbox(GetWorld(), Reason)) return;
    if (IsLocalController())
    {
        SetInputMode(FInputModeGameOnly());
        SetControlRotation(FRotator(0,-90,0));
        AttachFixtureCamera();
        if (GetNetMode() == NM_Client) bClientProbe = PhysicalProbe();
    }
}
void APWGv3SandboxController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    FString Reason;
    if (!APWGv3SandboxGameMode::IsIsolatedSandbox(GetWorld(), Reason)) return;
    ConstrainPawn(InPawn);
    if (auto* PS = GetPlayerState<APWGv3SandboxPlayerState>())
    {
        if (PS->ConnectionId.IsEmpty()) PS->ConnectionId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
        ++PS->PawnEpoch;
        PS->ForceNetUpdate();
    }
    SetControlRotation(FRotator(0,-90,0));
    UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_POSSESS pawn=%s authority=%d"), *GetNameSafe(InPawn), HasAuthority());
}
void APWGv3SandboxController::AcknowledgePossession(APawn* InPawn)
{
    Super::AcknowledgePossession(InPawn);
    FString Reason;
    if (!APWGv3SandboxGameMode::IsIsolatedSandbox(GetWorld(), Reason)) return;
    ConstrainPawn(InPawn);
    AttachFixtureCamera();
}
void APWGv3SandboxController::OnUnPossess()
{
    UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_UNPOSSESS pawn=%s"), *GetNameSafe(GetPawn()));
    bLoggedReady = false;
    bPilotReadyPublished = false;
    PublishedReadyEpoch = INDEX_NONE;
    Super::OnUnPossess();
}
void APWGv3SandboxController::AttachFixtureCamera()
{
    FString Reason;
    if (!IsLocalController() || !APWGv3SandboxGameMode::IsIsolatedSandbox(GetWorld(), Reason)) return;
    for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
        if (It->ActorHasTag(TEXT("PWGv3FixtureCamera")))
        {
            SetViewTarget(*It);
            UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_CAMERA_READY camera=%s"), *It->GetName());
            return;
        }
    UE_LOG(LogPWGv3Sandbox, Error, TEXT("PWGv3_CAMERA_MISSING"));
}
static TSharedPtr<FJsonObject> VectorJson(const FVector& V)
{
    auto J = MakeShared<FJsonObject>();
    J->SetNumberField(TEXT("x"), V.X); J->SetNumberField(TEXT("y"), V.Y); J->SetNumberField(TEXT("z"), V.Z);
    return J;
}
static FString NetRoleName(const AActor* A)
{
    return A ? UEnum::GetValueAsString(A->GetLocalRole()) : TEXT("none");
}
void APWGv3SandboxController::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!IsLocalController() || IsLegacyDiagnostic()) return;
    SampleTime += DeltaSeconds;
    if (SampleTime < 0.075f) return;
    SampleTime = 0;
    FString Reason;
    if (!APWGv3SandboxGameMode::IsIsolatedSandbox(GetWorld(), Reason)) return;
    APawn* P = GetPawn();
    auto* PS = GetPlayerState<APWGv3SandboxPlayerState>();
    auto* M = P ? P->FindComponentByClass<UCharacterMoverComponent>() : nullptr;
    auto* C = P ? P->FindComponentByClass<UCapsuleComponent>() : nullptr;
    auto* Sub = GetLocalPlayer() ? GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    const auto* IMC1 = FindObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_Sandbox.IMC_Sandbox"));
    const auto* IMC2 = FindObject<UInputMappingContext>(nullptr, TEXT("/AST_StateManager/Inputs/IMC_AST.IMC_AST"));
    const bool bMappings = Sub && IMC1 && IMC2 && Sub->HasMappingContext(IMC1) && Sub->HasMappingContext(IMC2);
    const bool bPossessed = P && P->GetController() == this && PS && !PS->ConnectionId.IsEmpty();
    // Pawn input component is not an actor component in all BP lifecycle paths:
    // use actual Pawn InputComponent rather than merely the controller's bindings.
    const auto* EI = P ? Cast<UEnhancedInputComponent>(P->InputComponent) : nullptr;
    TArray<TSharedPtr<FJsonValue>> BoundActions;
    if (EI)
        for (const auto& Binding : EI->GetActionEventBindings())
            if (Binding && Binding->GetAction())
                BoundActions.Add(MakeShared<FJsonValueString>(Binding->GetAction()->GetPathName()));
    const bool bEnabled = bPossessed && bMappings && EI && !BoundActions.IsEmpty() &&
        !IsMoveInputIgnored() && !P->IsActorBeingDestroyed();
    const auto* GS = GetWorld()->GetGameState<APWGv3SandboxGameState>();
    const bool bProbe = GetNetMode() == NM_Client ? bClientProbe :
        (GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>() && GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>()->IsGateOpen());
    if (bEnabled && bProbe && M && C && !bLoggedReady)
    {
        bLoggedReady = true;
        UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_C_INPUT_READY pawn=%s id=%s mode=%s"), *P->GetClass()->GetPathName(), *PS->ConnectionId, *M->GetMovementModeName().ToString());
    }
    if (!PS || PS->ConnectionId.IsEmpty()) return;
    auto J = MakeShared<FJsonObject>();
    J->SetNumberField(TEXT("version"), 1);
    J->SetNumberField(TEXT("pid"), FPlatformProcess::GetCurrentProcessId());
    J->SetStringField(TEXT("run_id"), Arg(TEXT("PWGv3Run=")));
    J->SetStringField(TEXT("role"), Arg(TEXT("PWGv3Role=")));
    J->SetStringField(TEXT("nonce"), Arg(TEXT("PWGv3Nonce=")));
    J->SetStringField(TEXT("map"), MapPackage);
    J->SetStringField(TEXT("commit"), Arg(TEXT("PWGv3Commit=")));
    J->SetStringField(TEXT("build_id"), Arg(TEXT("PWGv3Build=")));
    // Fixed A fixture has no procedural seed; F owns effective seed/scenario.
    J->SetStringField(TEXT("scenario"), GS && GS->bFixtureReady ? GS->EffectiveScenario : TEXT("GP010A_Control"));
    if (GS && GS->bFixtureReady) J->SetNumberField(TEXT("seed"), GS->EffectiveSeed);
    else J->SetField(TEXT("seed"), MakeShared<FJsonValueNull>());
    J->SetStringField(TEXT("utc"), FDateTime::UtcNow().ToIso8601());
    J->SetNumberField(TEXT("seq"), ++Sequence);
    J->SetStringField(TEXT("phase"), bPossessed && M && C ? TEXT("gameplay") : TEXT("unpossessed"));
    J->SetBoolField(TEXT("possessed"), bPossessed);
    J->SetBoolField(TEXT("input_enabled"), bEnabled);
    J->SetStringField(TEXT("player_id"), PS->ConnectionId);
    J->SetStringField(TEXT("pawn_id"), bPossessed ? PS->ConnectionId + TEXT(":") + FString::FromInt(PS->PawnEpoch) : FString());
    J->SetNumberField(TEXT("ready_epoch"), GS ? GS->ReadyEpoch : 0);
    auto State = MakeShared<FJsonObject>();
    if (P && M && C)
    {
        State->SetObjectField(TEXT("position_cm"), VectorJson(P->GetActorLocation()));
        State->SetObjectField(TEXT("velocity_cm_s"), VectorJson(M->GetVelocity()));
        State->SetBoolField(TEXT("grounded"), M->IsOnGround());
        State->SetStringField(TEXT("movement_state"), M->GetMovementModeName().ToString());
        State->SetNumberField(TEXT("capsule_radius_cm"), C->GetScaledCapsuleRadius());
        State->SetNumberField(TEXT("capsule_half_height_cm"), C->GetScaledCapsuleHalfHeight());
        State->SetStringField(TEXT("net_role"), NetRoleName(P));
        State->SetBoolField(TEXT("authority"), P->HasAuthority());
        State->SetBoolField(TEXT("plane_enabled"), M->GetPlanarConstraint().bConstrainToPlane);
        State->SetStringField(TEXT("pawn_class"), P->GetClass()->GetPathName());
        TArray<USkeletalMeshComponent*> Meshes;
        P->GetComponents(Meshes);
        TArray<TSharedPtr<FJsonValue>> AnimInstances;
        for (const auto* Mesh : Meshes)
            if (const auto* Anim = Mesh->GetAnimInstance())
                AnimInstances.Add(MakeShared<FJsonValueString>(Anim->GetClass()->GetPathName()));
        State->SetArrayField(TEXT("anim_instances"), AnimInstances);
    }
    State->SetArrayField(TEXT("bound_actions"), BoundActions);
    State->SetBoolField(TEXT("physical_probe"), bProbe);
    State->SetBoolField(TEXT("imc_active"), bMappings);
    State->SetStringField(TEXT("game_instance"), GetWorld()->GetGameInstance()->GetClass()->GetPathName());
    State->SetNumberField(TEXT("legacy_actor_count"), LegacyActors(GetWorld()));
    TArray<TSharedPtr<FJsonValue>> Peers;
    for (TActorIterator<APawn> It(GetWorld()); It; ++It)
        if (auto* Peer = It->GetPlayerState<APWGv3SandboxPlayerState>())
        {
            auto V = MakeShared<FJsonObject>();
            V->SetStringField(TEXT("player_id"), Peer->ConnectionId);
            V->SetObjectField(TEXT("position_cm"), VectorJson(It->GetActorLocation()));
            V->SetStringField(TEXT("net_role"), NetRoleName(*It));
            Peers.Add(MakeShared<FJsonValueObject>(V));
        }
    State->SetArrayField(TEXT("peers"), Peers);
    J->SetObjectField(TEXT("state"), State);
    const FString Dir = Canonical(Arg(TEXT("PWGv3Evidence=")));
    AtomicJson(Dir, TEXT("state.json"), J);
    const FString Saved = Canonical(FPaths::ProjectSavedDir()), Root = FPaths::GetPath(Saved);
    const FString ActualLog = Canonical(FPlatformOutputDevices::GetAbsoluteLogFilename());
    const bool bLocalReady = bEnabled && bProbe && M && C && LegacyActors(GetWorld()) == 0 &&
        IsInsideRole(ActualLog, Root) && IFileManager::Get().FileExists(*ActualLog);
    if (!bLocalReady)
    {
        bPilotReadyPublished = false;
        PublishedReadyEpoch = INDEX_NONE;
        return;
    }
    J->SetStringField(TEXT("actual_user_dir"), Root);
    J->SetStringField(TEXT("actual_saved_dir"), Saved);
    J->SetStringField(TEXT("actual_log"), ActualLog);
    if (!bPilotReadyPublished)
    {
        J->SetStringField(TEXT("kind"), TEXT("c_input_ready"));
        if (bWriterObservationValid) J->SetBoolField(TEXT("legacy_writers_active"), bLegacyWritersActive);
        else J->SetField(TEXT("legacy_writers_active"), MakeShared<FJsonValueNull>());
        bPilotReadyPublished = AtomicJson(Dir, TEXT("c-input-ready.json"), J);
    }
    if (GS && GS->bFixtureReady && bWriterObservationValid && !bLegacyWritersActive &&
        PublishedReadyEpoch != GS->ReadyEpoch)
    {
        // F supplies actual applied scenario; D supplies actual observed writer paths.
        // External B2 approval still belongs solely to the conductor.
        TArray<TSharedPtr<FJsonValue>> Paths;
        for (const FString& Path : ObservedWriterPaths)
            if (IsInsideRole(Path, Root) && (IFileManager::Get().FileExists(*Path) || IFileManager::Get().DirectoryExists(*Path)))
                Paths.Add(MakeShared<FJsonValueString>(Path));
        if (Paths.Num() != ObservedWriterPaths.Num() || Paths.IsEmpty()) return;
        J->SetStringField(TEXT("kind"), TEXT("input_ready"));
        J->SetBoolField(TEXT("legacy_writers_active"), false);
        J->SetArrayField(TEXT("writer_paths"), Paths);
        if (AtomicJson(Dir, TEXT("input-ready.json"), J)) PublishedReadyEpoch = GS->ReadyEpoch;
    }
}
APWGv3SandboxGameMode::APWGv3SandboxGameMode()
{
    DefaultPawnClass = nullptr;
    SpectatorClass = nullptr;
    PlayerControllerClass = APWGv3SandboxController::StaticClass();
    PlayerStateClass = APWGv3SandboxPlayerState::StaticClass();
    GameStateClass = APWGv3SandboxGameState::StaticClass();
    bStartPlayersAsSpectators = false;
}
void APWGv3SandboxGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    FString Reason;
    bGateOpen = IsIsolatedSandbox(GetWorld(), Reason);
    if (bGateOpen && !IsLegacyDiagnostic())
    {
        const FString ProcessRole = Arg(TEXT("PWGv3Role="));
        if (ProcessRole == TEXT("client")) { bGateOpen = false; Reason = TEXT("client_cannot_host"); }
        else if ((ProcessRole == TEXT("host")) != UGameplayStatics::HasOption(Options, TEXT("listen")))
        { bGateOpen = false; Reason = TEXT("role_net_mode_mismatch"); }
        else if (!PhysicalProbe()) { bGateOpen = false; Reason = TEXT("physical_probe_failed"); }
        else
        {
            DefaultPawnClass = LoadClass<APawn>(nullptr, PawnClassPath);
            if (!DefaultPawnClass) { bGateOpen = false; Reason = TEXT("AST_pawn_class_missing"); }
        }
    }
    if (!bGateOpen)
    {
        ErrorMessage = FString::Printf(TEXT("PWGv3 denied: %s"), *Reason);
        UE_LOG(LogPWGv3Sandbox, Error, TEXT("PWGv3_GATE_DENIED reason=%s"), *Reason);
        return;
    }
    Super::InitGame(MapName, Options, ErrorMessage);
    UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_GATE_OPEN saved=%s map=%s pawn=%s"), *Canonical(FPaths::ProjectSavedDir()), *MapName, *GetNameSafe(DefaultPawnClass));
}
void APWGv3SandboxGameMode::RestartPlayer(AController* NewPlayer)
{
    if (bGateOpen && DefaultPawnClass && LegacyActors(GetWorld()) == 0) Super::RestartPlayer(NewPlayer);
}
AActor* APWGv3SandboxGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
    for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
    {
        if (It->PlayerStartTag != TEXT("PWGv3_P1") && It->PlayerStartTag != TEXT("PWGv3_P2")) continue;
        bool bUsed = false;
        for (TActorIterator<APawn> P(GetWorld()); P; ++P)
            if (FVector::DistSquared(P->GetActorLocation(), It->GetActorLocation()) < FMath::Square(140.0)) { bUsed = true; break; }
        if (!bUsed) return *It;
    }
    return nullptr;
}
APawn* APWGv3SandboxGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& Transform)
{
    if (!bGateOpen || FMath::Abs(Transform.GetLocation().Y) > 0.01 || !DefaultPawnClass) return nullptr;
    APawn* Pawn = Super::SpawnDefaultPawnAtTransform_Implementation(NewPlayer, Transform);
    ConstrainPawn(Pawn);
    return Pawn;
}
void APWGv3SandboxGameMode::PostLogin(APlayerController* NewPlayer)
{
    if (!bGateOpen) return;
    Super::PostLogin(NewPlayer);
    if (auto* PC = Cast<APWGv3SandboxController>(NewPlayer)) PC->AttachFixtureCamera();
}
void APWGv3SandboxGameMode::StartPlay()
{
    if (!bGateOpen) return;
    const int32 Count = LegacyActors(GetWorld());
    if (Count)
    {
        bGateOpen = false;
        UE_LOG(LogPWGv3Sandbox, Error, TEXT("PWGv3_GATE_DENIED legacy_actor_count=%d"), Count);
        return;
    }
    Super::StartPlay();
    UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_WORLD_READY legacy_actor_count=0 persistence=ephemeral"));
}
