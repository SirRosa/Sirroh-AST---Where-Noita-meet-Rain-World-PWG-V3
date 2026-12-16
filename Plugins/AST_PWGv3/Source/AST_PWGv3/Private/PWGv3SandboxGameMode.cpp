#include "PWGv3SandboxGameMode.h"
#include "Instrumentation/ManualR3Witness.h"
#include "Physics2D/GP020Terrain/J3ScaledFixtureUE.h"
#include "WorldField/Plan/G6PairedSpawn.h"
#include "Physics2D/PWGv3PlanarMode.h"
#include "Physics2D/PWGv3DynamicPlayground.h"
#include "Traversal/NativeAstBlueprintBridge.h"
#include "Physics2D/GP020Terrain/J3DeveloperInitialLoginUE.h"
#include "HAL/IConsoleManager.h"
#include "Persistence/PWGv3D2Runtime.h"
#include "Persistence/PWGv3WriterCommitEvidence.h"
#include "SandboxPanel/PWGv3SandboxPanelService.h"
#include "SandboxPanel/PWGv3SandboxPanelHUD.h"
#include "SandboxPanel/PWGv3FixtureBlock.h"
#include "InputKeyEventArgs.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Animation/AnimInstance.h"
#include "InputAction.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include "HAL/PlatformOutputDevices.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedPlayerInput.h"
#include "MoverDataModelTypes.h"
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
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Components/InputComponent.h"
#include "TimerManager.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonSerializer.h"
#include "Net/UnrealNetwork.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Engine/NetDriver.h"
#include "Engine/NetConnection.h"
#include "DynamicRHI.h"
#include "Scalability.h"
#include "HAL/IConsoleManager.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "Misc/ScopeExit.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"
#include "UObject/StructOnScope.h"
#include "MovementMode.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include <bcrypt.h>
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
#include "Instrumentation/PWGv3Measurement.inl"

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
// The server gate is stricter than the path-only predicate (net mode, probe, class).
// On clients, never treat a server/standalone role flag as a local client context.
static bool CanRunController(const UWorld* World)
{
    FString Reason;
    if (!APWGv3SandboxGameMode::IsIsolatedSandbox(World, Reason)) return false;
    if (World->GetNetMode() == NM_Client) return !IsLegacyDiagnostic() && Arg(TEXT("PWGv3Role=")) == TEXT("client");
    const auto* GM = World->GetAuthGameMode<APWGv3SandboxGameMode>();
    return GM && GM->IsGateOpen();
}
static void RequestControlledDenyExit(const UWorld* World)
{
    // Do not quit an editor or unrelated world. UE initial travel cannot tolerate
    // a rejected local SpawnPlayActor, so complete only inert controller creation.
    if (World && World->WorldType == EWorldType::Game && FParse::Param(FCommandLine::Get(), TEXT("game")))
        FPlatformMisc::RequestExitWithStatus(false, 42, TEXT("PWGv3SandboxGateDenied"));
}
static bool RemoveBridgeFile(const FString& Dir, const TCHAR* Name)
{
    if (Dir.IsEmpty()) return true;
    const FString File = Dir / Name;
    if (!NoReparse(Dir) || !NoReparse(File)) return false;
    auto& FM = IFileManager::Get();
    return !FM.FileExists(*File) || FM.Delete(*File, false, false, true);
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
// Read-only locomotion evidence is available only in the explicitly opted-in harness.
static bool Fix001Diagnostic()
{
    return FParse::Param(FCommandLine::Get(), TEXT("PWGv3Fix001Diagnostic"));
}
static UActorComponent* Fix001StateManager(APawn* Pawn)
{
    if (!IsValid(Pawn) || Pawn->IsActorBeingDestroyed()) return nullptr;
    for (UActorComponent* Component : Pawn->GetComponents())
        if (IsValid(Component) && Component->ComponentHasTag(TEXT("StateManager"))) return Component;
    return nullptr;
}
static FString Fix001ReadProperty(const UObject* Object, const TCHAR* Name)
{
    if (!IsValid(Object)) return TEXT("missing_object");
    const FProperty* Property = FindFProperty<FProperty>(Object->GetClass(), FName(Name));
    if (!Property) return TEXT("missing_property");
    FString Value;
    Property->ExportText_InContainer(0, Value, Object, Object, const_cast<UObject*>(Object), PPF_None);
    return Value;
}
static FString Fix001Getter(UObject* Object, const TCHAR* Name)
{
    UFunction* Function = IsValid(Object) ? Object->FindFunction(FName(Name)) : nullptr;
    const FProperty* Result = Function ? Function->GetReturnProperty() : nullptr;
    if (!Result || Function->NumParms != 1 || !Function->HasAnyFunctionFlags(FUNC_BlueprintPure))
        return TEXT("missing_or_unsupported_getter");
    FStructOnScope Parameters(Function);
    Object->ProcessEvent(Function, Parameters.GetStructMemory());
    FString Value;
    Result->ExportTextItem_Direct(Value, Result->ContainerPtrToValuePtr<void>(Parameters.GetStructMemory()), nullptr, Object, PPF_None);
    return Value;
}
// Match the existing AST ownership contract: its StateManager caches local
// control during BeginPlay, which can run before the actual possession.
// Refresh that cache, not the gait, speed, animation or Mover input.
static void RefreshASTPossession(APawn* Pawn)
{
    UActorComponent* State = Fix001StateManager(Pawn);
    UFunction* Refresh = State ? State->FindFunction(TEXT("Set Local Controlled")) : nullptr;
    if (!Refresh || Refresh->NumParms != 0 || Refresh->ParmsSize != 0)
    {
        if (IsValid(Pawn) && !Pawn->IsActorBeingDestroyed())
            UE_LOG(LogPWGv3Sandbox, Warning, TEXT("FIX001_AST_OWNERSHIP_REFRESH_UNAVAILABLE pawn=%s"), *GetNameSafe(Pawn));
        return;
    }
    State->ProcessEvent(Refresh, nullptr);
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
        if (PWGv3PhysicsRuntime::IsRequested() && !IsLegacyDiagnostic() && CanRunController(Pawn->GetWorld()) &&
            !PWGv3PhysicsRuntime::Install(Pawn,*Mover))
        {
            UE_LOG(LogPWGv3Sandbox, Error, TEXT("GP020_INSTALL_FAILED pawn=%s"), *GetNameSafe(Pawn));
            RequestControlledDenyExit(Pawn->GetWorld());
        }
    }
}
void APWGv3SandboxPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(APWGv3SandboxPlayerState, ConnectionId);
    DOREPLIFETIME(APWGv3SandboxPlayerState, PawnEpoch);
    DOREPLIFETIME(APWGv3SandboxPlayerState, ProfileId);
    DOREPLIFETIME(APWGv3SandboxPlayerState, PersistentPlayerId);
    DOREPLIFETIME(APWGv3SandboxPlayerState, PersistenceMarker);
    DOREPLIFETIME(APWGv3SandboxPlayerState, PersistenceRequestStatus);
    DOREPLIFETIME_CONDITION(APWGv3SandboxPlayerState, D2RoleDeniedReceipt, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(APWGv3SandboxPlayerState, CosmeticPhase, COND_SkipOwner);
}
void APWGv3SandboxGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(APWGv3SandboxGameState, bFixtureReady);
    DOREPLIFETIME(APWGv3SandboxGameState, EffectiveSeed);
    DOREPLIFETIME(APWGv3SandboxGameState, EffectiveScenario);
    DOREPLIFETIME(APWGv3SandboxGameState, ReadyEpoch);
    DOREPLIFETIME(APWGv3SandboxGameState, WorldId);
    DOREPLIFETIME(APWGv3SandboxGameState, SessionId);
    DOREPLIFETIME(APWGv3SandboxGameState, bPersistenceEnabled);
    DOREPLIFETIME(APWGv3SandboxGameState, PhysicsFixtureStartMs);
    DOREPLIFETIME(APWGv3SandboxGameState, PhysicsDeniedRequests);
}
bool APWGv3SandboxGameState::BeginFixtureReset()
{
    FString Reason;
    if (!HasAuthority() || !bFixtureReady || bResetPending ||
        !APWGv3SandboxGameMode::IsIsolatedSandbox(GetWorld(), Reason)) return false;
#if PWGV3_WITH_BOX2D32
    if (FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32")) &&
        APWGv3DynamicPlayground::Requested() && !APWGv3DynamicPlayground::NativeOnly())
    {
        auto* Dynamic=APWGv3DynamicPlayground::Find(GetWorld());
        if (!Dynamic || !Dynamic->PrepareD32FixtureReset(*this)) return false;
    }
#endif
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
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2RoleEvidence"))&&!bAcceptingRoleWriterEvidence)
        return false;
    FString Reason;
    InvalidateReadiness(TEXT("writer_observation_changed"), false);
    bWriterObservationValid = false;
    bLegacyWritersActive = true;
    ObservedWriterPaths.Reset();
    if (!IsLocalController() || !CanRunController(GetWorld()) ||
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
    if (!CanRunController(GetWorld()))
    {
        if (GetNetMode() == NM_Client && IsLocalController())
        {
            UE_LOG(LogPWGv3Sandbox, Warning, TEXT("PWGv3_CLIENT_GATE_DENIED"));
            RequestControlledDenyExit(GetWorld());
        }
        return;
    }
    if (IsLocalController())
    {
        // Opt-in walking candidate only. The stock FootPlacement node
        // requires CharacterMovement to accept a terrain hit; our authored
        // pawn is Mover-based. Select its existing mutually exclusive
        // biped Control Rig path, not a second solver or global config edit.
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ManualR3"))&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepWalk"))&&
           APWGv3DynamicPlayground::R3PairRequested()){
            auto* Mode=IConsoleManager::Get().FindConsoleVariable(TEXT("DDCVar.FootPlacementMode"));
            const int32 Before=Mode?Mode->GetInt():INDEX_NONE;
            if(Mode)Mode->Set(2,ECVF_SetByCode);
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_WALK_IK_SELECT before=%d actual=%d"),Before,Mode?Mode->GetInt():INDEX_NONE);
        }
        // Ordinary temporal MP A/B only: isolate the original animation
        // foot-placement node from the separately verified GP050 floor solve.
        // Do not change production defaults, protected routes or movement.
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseSourceFootOff"))&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ContinuousStepMP"))&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseTemporal"))&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050FloorPose"))&&
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseMutation"))&&
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ManualR3"))&&
           GetNetMode()!=NM_Standalone)
        {
            auto* Mode=IConsoleManager::Get().FindConsoleVariable(TEXT("DDCVar.FootPlacementMode"));
            const int32 Before=Mode?Mode->GetInt():INDEX_NONE;
            if(Mode&&Before==1)Mode->Set(0,ECVF_SetByCode);
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_SOURCE_FOOT_TRIAL before=%d actual=%d net=%d"),Before,Mode?Mode->GetInt():INDEX_NONE,int32(GetNetMode()));
        }
        // Compare original AST locomotion branches in an isolated ordinary
        // temporal MP fixture; production defaults remain unchanged.
#if UE_BUILD_DEVELOPMENT
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseMotionMatching"))&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ContinuousStepMP"))&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseTemporal"))&&
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseMutation"))&&
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ManualR3"))&&
           GetNetMode()!=NM_Standalone)
        {
            auto* Setup=IConsoleManager::Get().FindConsoleVariable(TEXT("DDCvar.LocomotionSetupMover"));
            const int32 Before=Setup?Setup->GetInt():INDEX_NONE;
            if(Setup&&Before==1)Setup->Set(0,ECVF_SetByCode);
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_LOCOMOTION_BRANCH_TRIAL before=%d actual=%d net=%d"),Before,Setup?Setup->GetInt():INDEX_NONE,int32(GetNetMode()));
        }
#endif
        SetInputMode(FInputModeGameOnly());
        SetControlRotation(FRotator(0,-90,0));
        AttachFixtureCamera();
        if (GetNetMode() == NM_Client) bClientProbe = PhysicalProbe();
    }
}
void APWGv3SandboxController::SetControlRotation(const FRotator& NewRotation)
{
    // Sandbox has a fixed side camera and X/Z gameplay. UE restart and
    // pawn camera updates may otherwise restore the pawn's yaw (0/180).
    // Preserve all normal behavior outside the validated nonlegacy sandbox.
    if (!IsLegacyDiagnostic() && CanRunController(GetWorld()))
        Super::SetControlRotation(FRotator(0,-90,0));
    else
        Super::SetControlRotation(NewRotation);
}
void APWGv3SandboxController::OnPossess(APawn* InPawn)
{
    if (!CanRunController(GetWorld())) return;
    InvalidateReadiness(TEXT("possess"), true);
    Super::OnPossess(InPawn);
    if (!InPawn || GetPawn() != InPawn) return;
    if (!IsLegacyDiagnostic()) RefreshASTPossession(InPawn);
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
    if (!CanRunController(GetWorld())) return;
    Super::AcknowledgePossession(InPawn);
    if (!InPawn || GetPawn() != InPawn || InPawn->GetController() != this) return;
    if (!IsLegacyDiagnostic()) RefreshASTPossession(InPawn);
    ConstrainPawn(InPawn);
    AttachFixtureCamera();
}
void APWGv3SandboxController::OnUnPossess()
{
    UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_UNPOSSESS pawn=%s"), *GetNameSafe(GetPawn()));
    InvalidateReadiness(TEXT("unpossess"), true);
    APawn* PreviousPawn = GetPawn();
    const bool bRefreshAST = CanRunController(GetWorld()) && !IsLegacyDiagnostic();
    Super::OnUnPossess();
    if (bRefreshAST && IsValid(PreviousPawn) && PreviousPawn->GetController() != this)
        RefreshASTPossession(PreviousPawn);
}
void APWGv3SandboxController::SetPawn(APawn* InPawn)
{
    // OnRep_Pawn may already have assigned Pawn before calling this override.
    if (BridgePawn.Get() != InPawn)
    {
        InvalidateReadiness(TEXT("pawn_changed"), true);
        BridgePawn = InPawn;
    }
    Super::SetPawn(InPawn);
}
void APWGv3SandboxController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if(StepTemporalHandle.IsValid())FScreenshotRequest::OnScreenshotRequestProcessed().Remove(StepTemporalHandle);
    StepTemporalHandle.Reset();
    PWGv3E::End(this);
    CloseSandboxPanel();
    InvalidateReadiness(TEXT("teardown"), true);
    Super::EndPlay(EndPlayReason);
}
void APWGv3SandboxController::InvalidateReadiness(const TCHAR* Reason, bool bPossessionChanged)
{
    bLoggedReady = false;
    bPilotReadyPublished = false;
    PublishedReadyEpoch = INDEX_NONE;
    if (bPossessionChanged)
    {
        if(bJ3AdmissionAccepted&&APWGv3DynamicPlayground::J3Requested()){
            // Fixed membership J3 pilot: no silent reuse after possession change.
            bJ3R3AdmissionAccepted=false;J3PendingR3Offer.Reset();bJ3AdmissionAccepted=false;J3PendingAdmission.Reset();J3PendingAttached.Reset();J3PendingProductOffer.Reset();
        }
        bWriterObservationValid = false;
        bLegacyWritersActive = true;
        ObservedWriterPaths.Reset();
        ObservedWriterPawnEpoch = INDEX_NONE;
        ObservedWriterReadyEpoch = INDEX_NONE;
        bAwaitingPawnEpoch = LastReadyPawnEpoch > 0;
    }
    if (BridgeDir.IsEmpty()) return;
    const bool bPilotRemoved = RemoveBridgeFile(BridgeDir, TEXT("c-input-ready.json"));
    const bool bFullRemoved = RemoveBridgeFile(BridgeDir, TEXT("input-ready.json"));
    if (!bPilotRemoved || !bFullRemoved)
        UE_LOG(LogPWGv3Sandbox, Warning, TEXT("PWGv3_READY_REMOVE_RETRY reason=%s"), Reason);
    if (bPossessionChanged && LastState.IsValid())
    {
        // Publish inactive state immediately, not a stale gameplay sample until next Tick.
        LastState->SetStringField(TEXT("phase"), Reason);
        LastState->SetBoolField(TEXT("possessed"), false);
        LastState->SetBoolField(TEXT("input_enabled"), false);
        LastState->SetStringField(TEXT("pawn_id"), FString());
        LastState->SetNumberField(TEXT("seq"), ++Sequence);
        LastState->SetStringField(TEXT("utc"), FDateTime::UtcNow().ToIso8601());
        if (!AtomicJson(BridgeDir, TEXT("state.json"), LastState)) ++PublicationFailures;
    }
}
void APWGv3SandboxController::SetupInputComponent()
{
    Super::SetupInputComponent();
    // Only the explicit, isolated standalone C2 lifecycle pilot gets this key.
    // The test drives native UnPossess/Destroy/RestartPlayer, not a substitute pawn
    // or a fake gameplay action. No F reset, D save/load, or production binding.
    if (InputComponent && GetNetMode() == NM_Standalone &&
        FParse::Param(FCommandLine::Get(), TEXT("PWGv3C2LifecyclePilot")) && CanRunController(GetWorld()))
        InputComponent->BindKey(EKeys::F9, IE_Pressed, this, &APWGv3SandboxController::C2RespawnProbe);
}
void APWGv3SandboxController::RefreshSandboxPanel()
{
    auto* HUD = Cast<APWGv3SandboxPanelHUD>(GetHUD());
    if (!HUD) return;
    if (!CanRunController(GetWorld()) || IsLegacyDiagnostic() || !IsLocalController())
    {
        CloseSandboxPanel();
        return;
    }
    auto* GM = HasAuthority() ? GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>() : nullptr;
    HUD->AttachService(GM ? GM->GetPanelService() : nullptr);
}
void APWGv3SandboxController::CloseSandboxPanel()
{
    if (auto* HUD=Cast<APWGv3SandboxPanelHUD>(GetHUD()))
    {
        HUD->SetPanelVisible(false);
        HUD->AttachService(nullptr);
    }
    if (!bPanelOpen) return;
    bPanelOpen=false;
    if (IsLocalController())
    {
        FlushPressedKeys();
        bShowMouseCursor=bPanelOldCursor;
        SetInputMode(FInputModeGameOnly());
    }
}
bool APWGv3SandboxController::ScheduleGP020Fixture()
{
    if(!HasAuthority()||!IsLocalController()||!CanRunController(GetWorld())||
        !PWGv3PhysicsRuntime::IsProbeRequested()||!bWriterObservationValid||bPanelOpen)return false;
    auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    if(!GS||!GS->bFixtureReady||GS->PhysicsFixtureStartMs!=0||GS->PlayerArray.Num()!=2)return false;
    // One scoped mutation, both actual authoritative pawns on the flat
    // runway away from all changed edges. No client-authorized geometry.
    for(const auto& PS:GS->PlayerArray){
        const auto* P=PS?PS->GetPawn():nullptr;
        const auto* M=P?P->FindComponentByClass<UCharacterMoverComponent>():nullptr;
        if(!P||!P->HasAuthority()||!M||!M->IsOnGround()||
            P->GetActorLocation().X<-1250||P->GetActorLocation().X>-600||
            FMath::Abs(P->GetActorLocation().Y)>.1||M->GetVelocity().Size()>3.)return false;
    }
    const double Now=GS->GetServerWorldTimeSeconds()*1000.;
    if(!FMath::IsFinite(Now)||Now<0||Now>1000000000.)return false;
    // Bounded isolated loopback experiment: the autonomous variable-step
    // timeline was ~2.4 s ahead of the host's world clock after loading.
    // Publish the immutable event well before either prediction horizon.
    // This is a scoped lead-time budget, not arbitrary-latency support.
    GS->PhysicsFixtureStartMs=FMath::CeilToInt(Now+8000.);
    GS->ForceNetUpdate();
    UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP020_AUTH_EVENT start_ms=%d"),GS->PhysicsFixtureStartMs);
    return true;
}
void APWGv3SandboxController::ClientJ3AttachedAdmission_Implementation(const FPWGv3J3AttachedOffer& Offer)
{
    if(const auto* W=APWGv3DynamicPlayground::Find(GetWorld());W&&W->J3ResetBlocked()&&!W->CanReceiveJ3ResetOffer(*this,Offer))return;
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
    if(const auto* W=APWGv3DynamicPlayground::Find(GetWorld());W&&W->J3ResetBlocked())return;
    if(APWGv3DynamicPlayground::J3AttachedRequested()||APWGv3DynamicPlayground::TraversalNPRequested())return; // never downgrade
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::J3Requested()||!CanRunController(GetWorld())||!Admission.Valid())return;
    if(J3PendingAdmission.IsSet()&&!(J3PendingAdmission.GetValue()==Admission)){
        FPlatformMisc::RequestExitWithStatus(false,43,TEXT("J3"));return;
    }
    J3PendingAdmission=Admission;
}
void APWGv3SandboxController::ClientJ3TraversalAdmission_Implementation(const FPWGv3J3Admission& Admission,uint8 Protocol){
    if(APWGv3DynamicPlayground::GP050ProductRequested())return;
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::TraversalNPRequested()||Protocol!=APWGv3DynamicPlayground::TraversalNPProtocolRequested()||!CanRunController(GetWorld())||!Admission.Valid())return;
    if(const auto* W=APWGv3DynamicPlayground::Find(GetWorld());W&&W->J3ResetBlocked())return;
    if(J3PendingAdmission.IsSet()&&(!(J3PendingAdmission.GetValue()==Admission)||J3PendingTraversalProtocol!=Protocol))return;
    J3PendingTraversalProtocol=Protocol;J3PendingAdmission=Admission;
}
void APWGv3SandboxController::ServerJ3TraversalReady_Implementation(int32 Epoch,uint8 Protocol){
    if(APWGv3DynamicPlayground::GP050ProductRequested())return;
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::TraversalNPRequested()||Protocol!=APWGv3DynamicPlayground::TraversalNPProtocolRequested()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3Ready(*this,Epoch,Protocol);
}
void APWGv3SandboxController::ClientJ3ProductAdmission_Implementation(const FPWGv3J3Admission& Admission,uint8 Protocol,const FPWGv3J3ProductOffer& Offer){
    if(APWGv3DynamicPlayground::R3PairRequested())return;
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::GP050ProductRequested()||!APWGv3DynamicPlayground::TraversalNPRequested()||
       Protocol!=APWGv3DynamicPlayground::TraversalNPProtocolRequested()||!CanRunController(GetWorld())||!Admission.Valid())return;
    if(const auto* W=APWGv3DynamicPlayground::Find(GetWorld());W&&W->J3ResetBlocked())return;
    // One immutable offer per existing pending controller admission.
    if(J3PendingAdmission.IsSet())return;
    J3PendingTraversalProtocol=Protocol;J3PendingProductOffer=Offer;J3PendingAdmission=Admission;
}
void APWGv3SandboxController::ServerJ3ProductReady_Implementation(int32 Epoch,uint8 Protocol,const FPWGv3J3ProductOffer& Offer){
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::GP050ProductRequested()||!APWGv3DynamicPlayground::TraversalNPRequested()||
       Protocol!=APWGv3DynamicPlayground::TraversalNPProtocolRequested()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3Ready(*this,Epoch,Protocol,&Offer);
}
void APWGv3SandboxController::ClientJ3TraversalDependency_Implementation(const FPWGv3J3TraversalDependencyOffer& Offer){
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::TraversalNPRequested()||!CanRunController(GetWorld())||
       !bJ3AdmissionAccepted||J3PendingTraversalProtocol!=APWGv3DynamicPlayground::TraversalNPProtocolRequested()||!Offer.Valid())return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->ReceiveJ3TraversalDependency(*this,Offer);
}
void APWGv3SandboxController::ServerJ3TraversalDependencyAck_Implementation(const FPWGv3J3TraversalDependencyAck& Ack){
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::TraversalNPRequested()||!CanRunController(GetWorld())||!Ack.Valid())return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->AckJ3TraversalDependency(*this,Ack);
}
void APWGv3SandboxController::ClientJ3ResetClose_Implementation(const FPWGv3J3AttachedOffer& OldOffer,const FGuid& ResetId)
{
    // Same isolated owner channel; independent of writer/input readiness after closure.
    if(!IsLocalController()||HasAuthority()||GetNetMode()!=NM_Client||!CanRunController(GetWorld())||
       !APWGv3DynamicPlayground::J3AttachedRequested())return;
    auto* P=APWGv3DynamicPlayground::Find(GetWorld());
    if(!P||!P->CloseJ3ResetClient(*this,OldOffer,ResetId))return;
    bJ3R3AdmissionAccepted=false;J3PendingR3Offer.Reset();bJ3AdmissionAccepted=false;J3PendingAdmission.Reset();J3PendingAttached.Reset();J3PendingProductOffer.Reset();
    ServerJ3ResetClosed(OldOffer,ResetId);
}
void APWGv3SandboxController::ServerJ3ResetClosed_Implementation(const FPWGv3J3AttachedOffer& OldOffer,const FGuid& ResetId)
{
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||!CanRunController(GetWorld())||
       !APWGv3DynamicPlayground::J3AttachedRequested())return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->AckJ3ResetClosed(*this,OldOffer,ResetId);
}
void APWGv3SandboxController::ServerJ3ResetReady_Implementation(const FPWGv3J3AttachedOffer& Offer,const FGuid& ResetId){
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||!CanRunController(GetWorld()))return;
    if(auto* W=APWGv3DynamicPlayground::Find(GetWorld()))W->AckJ3ResetReady(*this,Offer,ResetId);
}
void APWGv3SandboxController::ServerJ3ResetPartAck_Implementation(const FGuid& ResetId,int32 Epoch,int64 Serial,uint16 Index){
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||!CanRunController(GetWorld()))return;
    if(auto* W=APWGv3DynamicPlayground::Find(GetWorld()))W->AckJ3ResetPart(*this,ResetId,Epoch,Serial,Index);
}
void APWGv3SandboxController::ServerJ3ResetInstalled_Implementation(const FPWGv3J3AttachedOffer& Offer,const FGuid& ResetId,int64 Serial,int64 Transaction,const TArray<uint8>& Field,const TArray<uint8>& Receipt){
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||!CanRunController(GetWorld())||Field.Num()!=32||Receipt.Num()!=32)return;
    if(auto* W=APWGv3DynamicPlayground::Find(GetWorld()))W->AckJ3ResetInstalled(*this,Offer,ResetId,Serial,Transaction,Field,Receipt);
}
void APWGv3SandboxController::ClientJ3ResetPrepareResume_Implementation(const FPWGv3J3ResetResumePoint& Point){
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||!CanRunController(GetWorld())||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!Point.Valid())return;
    if(auto* W=APWGv3DynamicPlayground::Find(GetWorld()))W->PrepareJ3ResetResume(*this,Point);
}
void APWGv3SandboxController::ServerJ3ResetResumePrepared_Implementation(const FPWGv3J3ResetResumePoint& Point){
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||!CanRunController(GetWorld())||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!Point.Valid())return;
    if(auto* W=APWGv3DynamicPlayground::Find(GetWorld()))W->AckJ3ResetResumePrepared(*this,Point);
}
void APWGv3SandboxController::ClientJ3ResetPrepareRelease_Implementation(const FPWGv3J3ResetResumePoint& Point){
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||!CanRunController(GetWorld())||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!Point.Valid())return;
    if(auto* W=APWGv3DynamicPlayground::Find(GetWorld()))W->PrepareJ3ResetRelease(*this,Point);
}
void APWGv3SandboxController::ServerJ3ResetReleaseAck_Implementation(const FPWGv3J3ResetResumePoint& Point){
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||!CanRunController(GetWorld())||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!Point.Valid())return;
    if(auto* W=APWGv3DynamicPlayground::Find(GetWorld()))W->AckJ3ResetRelease(*this,Point);
}
void APWGv3SandboxController::ClientJ3R3Offer_Implementation(const FPWGv3J3R3Offer& Offer){
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::R3PairRequested()||!CanRunController(GetWorld())||!Offer.Valid()||
       bJ3AdmissionAccepted||J3PendingAdmission.IsSet()||J3PendingAttached.IsSet())return;
    if(J3PendingR3Offer.IsSet()){if(!(J3PendingR3Offer.GetValue()==Offer))FPlatformMisc::RequestExitWithStatus(false,43,TEXT("R3Offer"));return;}
    J3PendingR3Offer=Offer;
}
void APWGv3SandboxController::ServerJ3R3Ready_Implementation(const FPWGv3J3R3Offer& Offer){
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::R3PairRequested()||!CanRunController(GetWorld())||!Offer.Valid())return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3R3Ready(*this,Offer);
}
void APWGv3SandboxController::ServerJ3R3Presented_Implementation(const FPWGv3J3R3Offer& Offer){
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::R3PairRequested()||!CanRunController(GetWorld())||!Offer.Valid())return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3R3Presented(*this,Offer);
}
void APWGv3SandboxController::ClientJ3R3PermitNeutral_Implementation(const FPWGv3J3R3Offer& Offer){
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::R3PairLiveRequested()||!CanRunController(GetWorld())||!Offer.Valid()||!bJ3R3AdmissionAccepted)return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3R3PermitNeutral(*this,Offer);
}
void APWGv3SandboxController::ServerJ3R3Aligned_Implementation(const FPWGv3J3R3Offer& Offer,const FPWGv3J3PreparedPairTag& Authority,const FPWGv3J3PreparedPairTag& Output){
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::R3PairLiveRequested()||!CanRunController(GetWorld())||!Offer.Valid()||
       !Authority.Valid()||!Output.Valid())return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3R3Aligned(*this,Offer,Authority,Output);
}
void APWGv3SandboxController::ClientJ3R3Activated_Implementation(const FPWGv3J3R3Offer& Offer,const FPWGv3J3PreparedPairTag& Authority,const FPWGv3J3PreparedPairTag& Output){
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::R3PairLiveRequested()||!CanRunController(GetWorld())||!Offer.Valid()||
       !Authority.Valid()||!Output.Valid()||!bJ3R3AdmissionAccepted)return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3R3Activated(*this,Offer,Authority,Output);
}
void APWGv3SandboxController::ClientJ3Part_Implementation(const FPWGv3J3Part& Part)
{
    if(const auto* W=APWGv3DynamicPlayground::Find(GetWorld());W&&W->J3ResetBlocked()&&!W->IsJ3ResetClientTransfer(*this,Part.Epoch))return;
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::J3Requested()||!CanRunController(GetWorld()))return;
    auto* P=APWGv3DynamicPlayground::Find(GetWorld());
    if(Part.bR3Checkpoint||APWGv3DynamicPlayground::R3PairRequested()){
        if(!APWGv3DynamicPlayground::R3PairRequested()||(!Part.bR3Checkpoint&&!APWGv3DynamicPlayground::R3PairLiveRequested())||
           !bJ3R3AdmissionAccepted||!P||!P->ReceiveJ3Part(*this,Part))
            FPlatformMisc::RequestExitWithStatus(false,43,TEXT("R3Part"));
        return;
    }
    if(!bJ3AdmissionAccepted||!P||!P->ReceiveJ3Part(*this,Part)){
        UE_LOG(LogPWGv3Sandbox,Error,TEXT("J3_CLIENT_PART_REFUSED serial=%lld index=%d"),Part.Serial,int32(Part.Index));
        if(P&&P->J3ResetBlocked()){P->FailJ3Reset(TEXT("snapshot_part_refused"));return;}
        FPlatformMisc::RequestExitWithStatus(false,43,TEXT("J3"));
    }
}
void APWGv3SandboxController::ClientJ3J2Offer_Implementation(const FPWGv3J3J2Offer& Offer){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    if(!IsInGameThread()||HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||!Offer.Valid()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J2ClientOffer(*this,Offer);
#endif
}
void APWGv3SandboxController::ServerJ3J2OfferAck_Implementation(const FPWGv3J3J2Offer& Offer){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    if(!IsInGameThread()||!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||!Offer.Valid()||!CanRunController(GetWorld())){
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_J2_ACK_DENY reason=rpc_scope"));return;
    }
    UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_J2_ACK_RPC serial=%lld"),Offer.Serial);
    auto* P=APWGv3DynamicPlayground::Find(GetWorld());
    if(!P||!P->J2HostOfferAck(*this,Offer))
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_J2_ACK_DENY reason=owner_dispatch"));
#endif
}
void APWGv3SandboxController::ServerJ3J2Aligned_Implementation(const FPWGv3J3J2Alignment& Alignment){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    if(!IsInGameThread()||!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||!Alignment.Valid()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J2HostAligned(*this,Alignment);
#endif
}
void APWGv3SandboxController::ClientJ3J2Released_Implementation(const FPWGv3J3J2Alignment& Alignment){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    if(!IsInGameThread()||HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||!Alignment.Valid()||!Alignment.ReleaseFrame||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J2ClientReleased(*this,Alignment);
#endif
}
void APWGv3SandboxController::ClientJ3J2Barrier_Implementation(const FPWGv3J3J2Control& Msg){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    if(!IsInGameThread()||HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||!Msg.Valid()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J2ClientBarrier(*this,Msg);
#endif
}
void APWGv3SandboxController::ServerJ3J2Control_Implementation(const FPWGv3J3J2Control& Msg){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    if(!IsInGameThread()||!HasAuthority()||IsLocalController()||!Msg.Valid()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J2HostControl(*this,Msg);
#endif
}
void APWGv3SandboxController::ClientJ3J2Fragment_Implementation(const FPWGv3J3J2Fragment& Fragment){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    if(!IsInGameThread()||HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !Fragment.HeaderValid(Fragment.Payload.Num())||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J2ClientFragment(*this,Fragment);
#endif
}
void APWGv3SandboxController::ClientJ3PreparedContract_Implementation(const FPWGv3J3PreparedContractOffer& Offer)
{
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->ReceiveJ3PreparedContract(*this,Offer);
}
void APWGv3SandboxController::ServerJ3PreparedContractReady_Implementation(int64 Serial)
{
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3PreparedContractReady(*this,Serial);
}
void APWGv3SandboxController::ServerJ3PreparedPresented_Implementation(int64 Serial)
{
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!CanRunController(GetWorld())||Serial<=0)return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3PreparedPresented(*this,Serial);
}
void APWGv3SandboxController::ClientJ3PreparedPair_Implementation(const FPWGv3J3PreparedPairOffer& Offer)
{
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->ReceiveJ3PreparedPair(*this,Offer);
}
void APWGv3SandboxController::ServerJ3PreparedPairStaged_Implementation(const FPWGv3J3PreparedPairTag& Tag)
{
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!CanRunController(GetWorld())||!Tag.Valid())return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3PreparedPairStaged(*this,Tag);
}
void APWGv3SandboxController::ClientJ3PreparedPairCommit_Implementation(const FPWGv3J3PreparedPairTag& Tag,int32 LiveFrame)
{
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!CanRunController(GetWorld())||!Tag.Valid()||LiveFrame<Tag.Frame)return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->PermitJ3PreparedPairCommit(*this,Tag,LiveFrame);
}
void APWGv3SandboxController::ServerJ3PreparedAligned_Implementation(const FPWGv3J3PreparedAlignedReceipt& Receipt)
{
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!CanRunController(GetWorld())||!Receipt.Valid())return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3PreparedAligned(*this,Receipt);
}
void APWGv3SandboxController::ClientJ3PreparedActivated_Implementation(const FPWGv3J3PreparedAlignedReceipt& Receipt)
{
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!CanRunController(GetWorld())||!Receipt.Valid())return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3PreparedActivated(*this,Receipt);
}
void APWGv3SandboxController::ClientJ3PreparedPart_Implementation(const FPWGv3J3PreparedPart& Part)
{
    if(HasAuthority()||!IsLocalController()||GetNetMode()!=NM_Client||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->ReceiveJ3PreparedPart(*this,Part);
}
void APWGv3SandboxController::ServerJ3PreparedPartAck_Implementation(int64 Serial,uint16 Index)
{
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::J3AttachedRequested()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3PreparedPartAck(*this,Serial,Index);
}
void APWGv3SandboxController::ServerJ3Ready_Implementation(int32 Epoch)
{
    if(APWGv3DynamicPlayground::J3AttachedRequested())return;
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::J3Requested()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3Ready(*this,Epoch);
}
void APWGv3SandboxController::ServerJ3PartAck_Implementation(int64 Serial,uint16 Index)
{
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::J3Requested()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3PartAck(*this,Serial,Index);
}
void APWGv3SandboxController::ServerJ3Installed_Implementation(int64 Serial,int64 Transaction)
{
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::J3Requested()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3Installed(*this,Serial,Transaction);
}
void APWGv3SandboxController::ServerJ3Resync_Implementation(int64 Serial)
{
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::J3Requested()||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J3Resync(*this,Serial);
}
void APWGv3SandboxController::ClientGP050ToolOutcome_Implementation(const FPWGv3GP050ToolOutcome& O)
{
    if(!IsInGameThread()||!IsLocalController()||!APWGv3DynamicPlayground::GP050ProductRequested()||
       !CanRunController(GetWorld())||O.Sequence<=0||O.Sequence>J3Nonce||O.Status>6)return;
    const auto* PS=GetPlayerState<APWGv3SandboxPlayerState>();
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    FGuid Session;
    if(!PS||!GS||!FGuid::Parse(GS->SessionId,Session)||Session!=O.Session||
       PS->PawnEpoch!=O.PawnGeneration||GS->ReadyEpoch<0)return;
    if(APWGv3DynamicPlayground::R3PairLiveRequested()){
        const auto* P=APWGv3DynamicPlayground::Find(GetWorld());
        if(!P||!P->GP050R3OutcomeDomainMatches(*this,O.DomainEpoch))return;
    }else if(O.DomainEpoch!=int64(GS->ReadyEpoch)+1)return;
    // Success is the server's receipt, never inferred from delivery or
    // a local prediction. Only this status may include a nonzero Tx.
    if(O.Status==1){
        if(!O.RequestId||!O.AcceptedTick||!O.Tx||!O.ActivationTick||
           O.Root.Len()!=64||O.Record.Len()!=64)return;
    }else if(O.Tx||O.ActivationTick||!O.Root.IsEmpty()||!O.Record.IsEmpty())return;
    UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_TOOL_OUTCOME seq=%lld status=%u request=%llu tx=%llu root=%s record=%s"),
        O.Sequence,unsigned(O.Status),(unsigned long long)O.RequestId,(unsigned long long)O.Tx,*O.Root,*O.Record);
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050R3FullAuto"))&&
       FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050R3PassageAuto"))&&
       FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))&&
       APWGv3DynamicPlayground::R3PairLiveRequested()&&PWGv3ManualR3::Requested()&&
       GetNetMode()==NM_Client&&R3AutoPhase==7&&O.Sequence==1&&O.Status==1&&O.RequestId==4&&O.Tx==5)
        bR3AutoToolAck=true;
#endif
}
void APWGv3SandboxController::ServerGP050Tool_Implementation(const FPWGv3GP050ToolRequest& Request)
{
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050Tool"))||!CanRunController(GetWorld()))return;
    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->GP050Tool(*this,Request);
}
void APWGv3SandboxController::ServerJ3Removal_Implementation(int64 Transaction,int64 Tick,int64 Nonce)
{
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050Tool")))return;
    if(!HasAuthority()||IsLocalController()||GetNetMode()!=NM_ListenServer||
       !APWGv3DynamicPlayground::J3Requested()||!CanRunController(GetWorld()))return;
    auto* P=APWGv3DynamicPlayground::Find(GetWorld());
    if(!P||!P->J3Removal(*this,Transaction,Tick,Nonce))
        UE_LOG(LogPWGv3Sandbox,Warning,TEXT("J3_REMOTE_INTENT_REFUSED"));
}
void APWGv3SandboxController::ServerGP020MutationProbe_Implementation()
{
    if(!HasAuthority()||IsLocalController()||bGP020DeniedOnce||!CanRunController(GetWorld())||
        !(PWGv3PhysicsRuntime::IsProbeRequested()||APWGv3DynamicPlayground::Requested()))return;
    auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    if(!GS||!GS->bFixtureReady)return;
    bGP020DeniedOnce=true;
    ++GS->PhysicsDeniedRequests;
    GS->ForceNetUpdate();
    UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP020_REMOTE_MUTATION_DENIED count=%d"),GS->PhysicsDeniedRequests);
}
bool APWGv3SandboxController::CanInitialRoleBootstrapPanel() const
{
    if(!IsInGameThread()||!HasAuthority()||!IsLocalController()||GetNetMode()!=NM_ListenServer||
       !CanRunController(GetWorld())||IsLegacyDiagnostic()||bWriterObservationValid||
       !APWGv3DynamicPlayground::J3Requested()||Arg(TEXT("PWGv3Role="))!=TEXT("host")||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2RoleBootstrap"))||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2RoleEvidence"))||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2WriterPilot"))||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2Pilot"))||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Persistence"))||
       Arg(TEXT("PWGv3Seed="))!=TEXT("847")||Arg(TEXT("PWGv3Scenario="))!=TEXT("GP010A_Control"))return false;
    auto* W=GetWorld();
    auto* GM=W?W->GetAuthGameMode<APWGv3SandboxGameMode>():nullptr;
    auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
    auto* Service=GM?GM->GetPanelService():nullptr;
    if(!GM||!GM->IsGateOpen()||!GS||!GS->bPersistenceEnabled||GS->ReadyEpoch!=0||
       !Service||!Service->IsPersistenceEnabled()||Service->IsBusy()||
       GS->PlayerArray.Num()!=2)return false;
    const auto Valid=[](const FString& S){return PWGv3Persistence::ValidId(std::string(TCHAR_TO_UTF8(*S)));};
    if(!Valid(GS->WorldId)||!Valid(GS->SessionId)||GS->WorldId==GS->SessionId)return false;
    TSet<FString> Ids;Ids.Add(GS->WorldId);Ids.Add(GS->SessionId);
    int32 Count=0,LocalCount=0;
    for(auto It=W->GetPlayerControllerIterator();It;++It)
    {
        const auto* PC=Cast<APWGv3SandboxController>(It->Get());
        const auto* PS=PC?PC->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
        const APawn* BootstrapPawn=PC?PC->GetPawn():nullptr;
        if(!PC||!PC->HasAuthority()||!PS||PS->PawnEpoch<=0||!BootstrapPawn||!BootstrapPawn->HasAuthority()||
           BootstrapPawn->GetController()!=PC)return false;
        // ConnectionId is emitted by FGuid as uppercase hex. D2 already
        // canonicalizes it at the persistence boundary; keep the native
        // identity unchanged and use the same canonical uniqueness check.
        const FString CanonicalConnection=PS->ConnectionId.ToLower();
        for(const FString* Id:{&CanonicalConnection,&PS->ProfileId,&PS->PersistentPlayerId})
        {
            if(!Valid(*Id)||Ids.Contains(*Id))return false;
            Ids.Add(*Id);
        }
        ++Count;
        if(PC->IsLocalController()){if(PC!=this)return false;++LocalCount;}
    }
    return Count==2&&LocalCount==1;
}
bool APWGv3SandboxController::PermitInitialRoleBootstrapHit(FName Box)
{
    if(!APWGv3DynamicPlayground::J1Requested())return true;
    const auto* J1=APWGv3DynamicPlayground::Find(GetWorld());
    if(J1&&J1->J1Interactive())return true;
    if(!bPanelOpen||!CanInitialRoleBootstrapPanel())return false;
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    if(!GS->bFixtureReady&&Box==FName(TEXT("Reset"))&&!bInitialRoleResetAttempted)
    {
        bInitialRoleResetAttempted=true; // attempt only; actual Reset remains authority/fixture gated
        return true;
    }
    if(GS->bFixtureReady&&GS->EffectiveSeed==847&&GS->EffectiveScenario==TEXT("GP010A_Control")&&
       bInitialRoleResetAttempted&&!bInitialRoleSaveAttempted&&Box==FName(TEXT("Save")))
    {
        bInitialRoleSaveAttempted=true; // no retry on failed native operation
        return true;
    }
    return false;
}
bool APWGv3SandboxController::RequestLocalJ3Removal(bool bAdjacent)
{
    // One ordinary owner operation, shared by F10 and the opt-in native test.
    // The existing controller owns nonce and stamp; callers supply neither.
    if(!IsInGameThread()||!IsLocalController()||IsLegacyDiagnostic()||!CanRunController(GetWorld())||
       bPanelOpen||!APWGv3DynamicPlayground::J3Requested())return false;
    auto* P=APWGv3DynamicPlayground::Find(GetWorld());
    int64 Tx=0,Tick=0;
    if(!J3LocalWriterReady()||!P||P->J3ResetBlocked()||J3Nonce==MAX_int64||!P->J3RemovalStamp(Tx,Tick)){
        UE_LOG(LogPWGv3Sandbox,Warning,TEXT("J3_REMOVAL_NOT_READY"));return false;
    }
    ++J3Nonce;
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050Tool"))){
        FPWGv3GP050ToolRequest Request;
        Request.Sequence=J3Nonce;
        if(!P->GP050BuildToolRequest(*this,Request,bAdjacent))return false;
#if UE_BUILD_DEVELOPMENT
        // Retry pilot reuses the exact sent packet under a real second F10.
        // No authority bypass: 10 identical deliveries and one altered payload.
        if(GetNetMode()==NM_Client&&APWGv3DynamicPlayground::GP050ProductRequested()&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050RetryPilot"))){
            if(!GP050RetryProbe.IsSet())GP050RetryProbe=Request;
            else if(!bGP050RetrySent){
                bGP050RetrySent=true;
                for(int32 N=0;N<10;++N)ServerGP050Tool(GP050RetryProbe.GetValue());
                auto Conflict=GP050RetryProbe.GetValue();Conflict.OffsetXmm=Conflict.OffsetXmm?0:1;
                ServerGP050Tool(Conflict);
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_RETRY_PILOT seq=%lld duplicates=10 conflicts=1"),Conflict.Sequence);
                return true;
            }
        }
        // Diagnostic client constructs malformed packets only; never alters
        // the authority validator, grants, lifecycle or world. Actual F10.
        if(GetNetMode()==NM_Client&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050D1NegativePilot"))){
            switch(Request.Sequence){
                case 3: Request.PawnGeneration=0; break;
                case 4: Request.DomainEpoch^=1; break;
                case 5: Request.ChunkX=MAX_int64; break;
                case 6: Request.CellZ=0; Request.OffsetZmm=1; break;
                default: break;
            }
        }
#endif
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_D1_INPUT seq=%lld local_authority=%d"),J3Nonce,HasAuthority());
        if(HasAuthority())return P->GP050Tool(*this,Request);
        if(GetNetMode()!=NM_Client)return false;
        ServerGP050Tool(Request);return true;
    }
    if(HasAuthority())return P->J3Removal(*this,Tx,Tick,J3Nonce);
    if(GetNetMode()!=NM_Client)return false;
    ServerJ3Removal(Tx,Tick,J3Nonce);return true;
}
bool APWGv3SandboxController::InputKey(const FInputKeyEventArgs& Params)
{
    const bool bH03Trace=IsLocalController()&&GetNetMode()==NM_Client&&APWGv3DynamicPlayground::J3Requested()&&
        Params.Key==EKeys::SpaceBar&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace"));
    auto H03Key=[&](const TCHAR* Gate){
        if(!bH03Trace)return;
        const auto* PS=GetPlayerState<APWGv3SandboxPlayerState>();
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("H03J_KEY player=%d generation=%d engine=%llu event=%d gate=%s"),
            PS?PS->GetPlayerId():-1,PS?PS->PawnEpoch:-1,(unsigned long long)GFrameCounter,int32(Params.Event),Gate);
    };
    H03Key(TEXT("received"));
    const bool bStanceTrace=IsLocalController()&&Params.Key==EKeys::C&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3INTStanceTrace"));
    if(bStanceTrace)
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("INT_STANCE_KEY event=%d engine=%llu panel=%d pawn=%s"),
            int32(Params.Event),(unsigned long long)GFrameCounter,int32(bPanelOpen),*GetNameSafe(GetPawn()));
    // The pilot uses the existing local physical-key diagnostic route, never RPC/Exec.
    if(Params.Key==EKeys::F7&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3ResetPilot"))&&
       IsLocalController()&&HasAuthority()&&GetNetMode()==NM_ListenServer){
        if(Params.Event==IE_Pressed){
            auto* P=APWGv3DynamicPlayground::Find(GetWorld());
            if(!CanRunController(GetWorld())||IsLegacyDiagnostic()||Arg(TEXT("PWGv3Role="))!=TEXT("host")||bPanelOpen||!P){
                UE_LOG(LogPWGv3Sandbox,Warning,TEXT("J3_RESET_PILOT_REFUSED reason=host_gate_panel_or_world"));
            }else{
                P->TryJ3ResetPilot(*this);
            }
        }
        return true;
    }
    if (!IsLocalController() || IsLegacyDiagnostic() || !CanRunController(GetWorld()))
        return Super::InputKey(Params);
    if(const auto* W=APWGv3DynamicPlayground::Find(GetWorld());W&&W->J3ResetBlocked())return true;
    if(APWGv3DynamicPlayground::J1Requested()&&Params.Key!=EKeys::F9){
        const auto* J1=APWGv3DynamicPlayground::Find(GetWorld());
        if(!J1||!J1->J1Interactive())
        {
            // Setup-only panel controls; never forward a pre-J1 gameplay key.
            // Closing an already-open panel remains safe even after a failure.
            const bool ClosePanel=bPanelOpen&&Params.Key==EKeys::F8&&
                FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2RoleBootstrap"));
            const bool SetupPanel=CanInitialRoleBootstrapPanel()&&!bInitialRoleSaveAttempted&&
                (Params.Key==EKeys::F8||(bPanelOpen&&Params.Key==EKeys::LeftMouseButton));
            if(!ClosePanel&&!SetupPanel){H03Key(TEXT("not_interactive"));return true;}
        }
    }
    if(Params.Key==EKeys::F6&&!bPanelOpen&&APWGv3DynamicPlayground::GP050ProductRequested()){
        if(Params.Event==IE_Pressed)RequestLocalJ3Removal(true);
        return true;
    }
    if((PWGv3PhysicsRuntime::IsProbeRequested()||APWGv3DynamicPlayground::Requested())&&!bPanelOpen&&
        (Params.Key==EKeys::F9||Params.Key==EKeys::F10)){
        if(Params.Event==IE_Pressed){
            if(Params.Key==EKeys::F9){
                if(HasAuthority()){
                    if(APWGv3DynamicPlayground::Requested()){
                        auto* P=APWGv3DynamicPlayground::Find(GetWorld());
                        if(!bWriterObservationValid||!P||(P->IsReference()?!P->SpawnNativeReference():!P->Activate()))UE_LOG(LogPWGv3Sandbox,Warning,TEXT("GP020C_ACTIVATION_REFUSED"));
                    }else if(!ScheduleGP020Fixture())UE_LOG(LogPWGv3Sandbox,Warning,TEXT("GP020_EVENT_REFUSED"));
                }else if(GetNetMode()==NM_Client&&bWriterObservationValid)ServerGP020MutationProbe();
            }else{
                if(APWGv3DynamicPlayground::J3Requested()){
                    RequestLocalJ3Removal();
                    return true;
                }
                if(APWGv3DynamicPlayground::J1Requested()){
                    auto* P=APWGv3DynamicPlayground::Find(GetWorld());
                    if(!HasAuthority()||!bWriterObservationValid||!P||!P->RequestJ1Removal(this))UE_LOG(LogPWGv3Sandbox,Warning,TEXT("J1_REMOVAL_REFUSED"));
                    return true;
                }
                if(APWGv3DynamicPlayground::NativeOnly()){
                    if(bWriterObservationValid)if(auto* CVar=IConsoleManager::Get().FindConsoleVariable(TEXT("DDCVar.CharacterPhysics.DefaultProfile"))){
                        const int32 Next=CVar->GetInt()==0?1:0;CVar->Set(Next,ECVF_SetByCode);
                        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP020C_NATIVE_PROFILE_CVAR requested=%d actual=%d"),Next,CVar->GetInt());
                    }
                    return true;
                }
                GP020FpsCap=GP020FpsCap==30?60:30;
                if(auto* CVar=IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"))){
                    CVar->Set(float(GP020FpsCap),ECVF_SetByCode);
                    UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP020_FRAME_CAP requested=%d actual=%.2f"),GP020FpsCap,CVar->GetFloat());
                }
            }
        }
        return true;
    }
    auto* HUD=Cast<APWGv3SandboxPanelHUD>(GetHUD());
    if (Params.Key==EKeys::F8)
    {
        if (Params.Event==IE_Pressed && HUD)
        {
            if (bPanelOpen) CloseSandboxPanel();
            else
            {
                RefreshSandboxPanel();
                if(CanInitialRoleBootstrapPanel())
                {
                    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
                    if(!GS->bFixtureReady)
                    {
                        PWGv3Fixture::Request Draft;
                        Draft.Seed=847;Draft.Scene=PWGv3Fixture::Scenario::Control;
                        Draft.StartX=-440;Draft.StartZ=126;
                        if(!HUD->SetDraftRequest(Draft))return true;
                    }
                }
                FlushPressedKeys();
                bPanelOldCursor=bShowMouseCursor;
                bPanelOpen=true;
                bShowMouseCursor=true;
                FInputModeGameAndUI Mode;
                Mode.SetHideCursorDuringCapture(false);
                Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
                SetInputMode(Mode);
                HUD->SetPanelVisible(true);
            }
            UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_F2_PANEL visible=%d"), bPanelOpen);
        }
        return true;
    }
    if (bPanelOpen)
    {
        // Route physical pointer only to F HUD, never PlayerInput or actor click.
        // Do not alter ignore-move stacks: D2 uses these during transactions.
        if (HUD && Params.Key==EKeys::LeftMouseButton &&
            (Params.Event==IE_Pressed || Params.Event==IE_DoubleClick))
        {
            // Slate emits IE_DoubleClick in place of the second press for
            // rapid clicks on the same button. HUD dispatch accepts Pressed.
            // Normalize exactly one event per physical down, never repeats.
            float X=0,Y=0;
            if (GetMousePosition(X,Y))
            {
                UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_F2_POINTER kind=%d x=%.1f y=%.1f"),int32(Params.Event),X,Y);
                HUD->UpdateAndDispatchHitBoxClickEvents(FVector2D(X,Y),IE_Pressed);
            }
        }
        H03Key(TEXT("panel"));
        return true;
    }
    H03Key(TEXT("forwarded"));
    const bool Result=Super::InputKey(Params);
    if(bStanceTrace)
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("INT_STANCE_KEY_FORWARDED event=%d engine=%llu consumed=%d"),
            int32(Params.Event),(unsigned long long)GFrameCounter,int32(Result));
    return Result;
}
void APWGv3SandboxController::StepCourseAutoRelease()
{
    // Stop only this isolated driver's actual EnhancedInput actions.
    // Continuous injection lives in the player subsystem, not OS key state.
    if(auto* Sub=GetLocalPlayer()?GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>():nullptr)
        if(const auto* IMC=FindObject<UInputMappingContext>(nullptr,TEXT("/Game/Input/IMC_Sandbox.IMC_Sandbox")))
            for(const auto& Mapping:IMC->GetMappings())
                if(Mapping.Action&&((StepAutoMoveKey.IsValid()&&Mapping.Key==StepAutoMoveKey&&Mapping.Action->GetFName()==TEXT("IA_Move"))||
                   (bStepAutoSprintDown&&Mapping.Key==StepAutoSprintKey&&Mapping.Action->GetFName()==TEXT("IA_Sprint"))))
                    Sub->StopContinuousInputInjectionForAction(Mapping.Action);
    StepAutoMoveKey=FKey();bStepAutoSprintDown=false;
}
void APWGv3SandboxController::TickStepCourseAuto(bool bGamePaused)
{
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32
    // A fixed in-process test using the engine's documented simulated-input
    // API (the same PlayerController/EnhancedInput path as gameplay). Never
    // operates on desktop windows, modifies permissions, or writes physics.
    const bool MP=APWGv3DynamicPlayground::TraversalNPProtocolRequested()==11;
    const bool bMutation=MP&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseMutation"));
    const bool bMutationOnly=bMutation&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseMutationOnly"));
    const bool bBasinMutationTrial=!MP&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinMutationTrial"));
    const bool bNativeEgressDescent=!MP&&!bBasinMutationTrial&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060GeneratedEgress"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060EgressWalk"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060EgressFromSpawn"));
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseAuto"))||
       !PWGv3ManualR3::StepCourseRequested()||!IsLocalController()||
       (MP?(GetNetMode()!=NM_ListenServer&&GetNetMode()!=NM_Client):(!HasAuthority()||GetNetMode()!=NM_Standalone))||
       (StepAutoPhase>=(bMutation?17:11)&&!(bNativeEgressDescent&&StepAutoPhase==17)))return;
    const bool bMPClient=MP&&GetNetMode()==NM_Client;
    const bool bTemporal=!bMutation&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseTemporal"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseCloseup"));
    const bool bUpperRoute=!MP&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060FreshSlice"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060WidePanorama"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060WideTraversal"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060UpperLink"));
    const bool bShapeTour=bUpperRoute&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060ShapeTour"));
    const bool bSeamTour=bUpperRoute&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060JoinedWindow"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060SectorPassage"));
    const bool bProceduralWalk=!MP&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060GeneratedRegion"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060GeneratedWalk"));
    auto Left=[&](){return bSeamTour?(StepAutoPhase==9):bShapeTour?(StepAutoPhase==3||StepAutoPhase==9):bUpperRoute?(StepAutoPhase==7):
                                MP?(bMPClient?(StepAutoPhase==5||StepAutoPhase==9):(StepAutoPhase==3||StepAutoPhase==7)):
                                (StepAutoPhase==3||StepAutoPhase==7);};
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    const auto* PS=GetPlayerState<APWGv3SandboxPlayerState>();
    APawn* P=GetPawn();
    auto* W=APWGv3DynamicPlayground::Find(GetWorld());
    const double Now=FPlatformTime::Seconds();
    const bool bMutationVisual=bMutationOnly&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050MutationVisualEvidence"));
    // Read-only on actual player pawns, including the closed terrain gate.
    if(bMutationVisual&&StepAutoPhase>=2&&GS&&GFrameCounter%10==0)
    {
        for(const auto& State:GS->PlayerArray)
        {
            const auto* Subject=State?State->GetPawn():nullptr;
            if(!Subject)continue;
            const USkinnedMeshComponent* Body=nullptr;
            const USkeletalMeshComponent* Pack=nullptr;
            for(auto* Component:Subject->GetComponents())
            {
                if(!Component)continue;
                if(Component->GetFName()==TEXT("Sirroh3DVisualMesh"))Body=Cast<USkinnedMeshComponent>(Component);
                if(Component->ComponentHasTag(TEXT("InventorySystem")))
                {
                    const auto* Property=FindFProperty<FObjectPropertyBase>(Component->GetClass(),TEXT("Backpack"));
                    if(Property)Pack=Cast<USkeletalMeshComponent>(Property->GetObjectPropertyValue_InContainer(Component));
                }
            }
            if(Body&&Pack)
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_MUTATION_PRESENTATION phase=%d render=%llu player=%d role=%d body=%d pack=%d attached=%d actor_hidden=%d skeletal=%d x=%.3f z=%.3f vx=%.3f"),
                    StepAutoPhase,GFrameCounter,State->GetPlayerId(),int32(Subject->GetLocalRole()),int32(Body->IsVisible()),int32(Pack->IsVisible()),
                    int32(Pack->GetAttachParent()==Body),int32(Subject->IsHidden()),int32(GEngine&&GEngine->GameViewport&&GEngine->GameViewport->EngineShowFlags.SkeletalMeshes),
                    Subject->GetActorLocation().X,Subject->GetActorLocation().Z,Subject->GetVelocity().X);
        }
    }
    auto Fail=[&](const TCHAR* Why){
        StepCourseAutoRelease();
        UE_LOG(LogPWGv3Sandbox,Error,TEXT("GP050_STEP_AUTO_RESULT complete=0 phase=%d reason=%s"),StepAutoPhase,Why);
        StepAutoPhase=bMutation?17:11;
        FPlatformMisc::RequestExitWithStatus(false,44,TEXT("GP050StepCourseAuto"));
    };
    const bool bReady=GS&&PS&&P&&W&&P->GetController()==this&&GS->PlayerArray.Num()==(MP?2:1)&&
        GS->bFixtureReady&&!GS->bPersistenceEnabled&&bPilotReadyPublished&&
        bWriterObservationValid&&!bLegacyWritersActive&&PublishedReadyEpoch==GS->ReadyEpoch&&
        ObservedWriterPawnEpoch==PS->PawnEpoch&&ObservedWriterReadyEpoch==GS->ReadyEpoch&&
        !bPanelOpen&&!IsMoveInputIgnored()&&!bGamePaused&&CanRunController(GetWorld());
    if(!bReady){
        // Only a real cutover may temporarily quarantine the unchanged
        // actual pawn. No movement input during the closed field gate.
        if(bMutation&&StepAutoPhase>=11&&StepAutoPhase<=14&&GS&&PS&&P&&W&&
           P->GetController()==this&&PS->PawnEpoch==StepAutoPawnEpoch&&
           GS->PlayerArray.Num()==2&&GS->bFixtureReady&&!GS->bPersistenceEnabled&&
           Now-StepAutoSince<90.)return;
        if(bBasinMutationTrial&&StepAutoPhase==7&&GS&&PS&&P&&W&&P->GetController()==this&&
           PS->PawnEpoch==StepAutoPawnEpoch&&GS->PlayerArray.Num()==1&&GS->bFixtureReady&&
           !GS->bPersistenceEnabled&&Now-StepAutoSince<6.)return;
        if(StepAutoPhase>1)Fail(TEXT("owner_or_readiness_changed"));
        return;
    }
    // Ordinary MP fixture only. Observe the actual UE connection budget
    // and pawn scheduling; do not write net speed, queues or actor rates.
    if(MP&&!bMutation&&GFrameCounter%10==0)
    {
        if(auto* Driver=GetWorld()->GetNetDriver())
        {
            auto ObserveConnection=[&](const UNetConnection* C)
            {
                if(!C||C->IsClosingOrClosed())return;
                const auto* Remote=C->PlayerController.Get();
                const auto* State=Remote?Remote->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_NET_BUDGET render=%llu phase=%d mode=%d peer=%d speed=%d queued=%d ready=%d in_bps=%d out_bps=%d in_total=%d out_total=%d lost_in=%d lost_out=%d tick_rate=%d"),
                    GFrameCounter,StepAutoPhase,int32(GetNetMode()),State?State->GetPlayerId():INDEX_NONE,
                    C->CurrentNetSpeed,C->QueuedBits,int32(C->IsNetReady()),C->InBytesPerSecond,C->OutBytesPerSecond,
                    C->InTotalBytes,C->OutTotalBytes,C->InTotalPacketsLost,C->OutTotalPacketsLost,Driver->GetNetServerMaxTickRate());
            };
            if(bMPClient)ObserveConnection(Driver->ServerConnection);
            else for(const auto& C:Driver->ClientConnections)ObserveConnection(C);
        }
        for(const APlayerState* State:GS->PlayerArray)
        {
            const auto* Subject=State?State->GetPawn():nullptr;
            if(!Subject)continue;
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_NET_PAWN render=%llu phase=%d player=%d role=%d hz=%.3f min_hz=%.3f replicated=%d vx=%.4f"),
                GFrameCounter,StepAutoPhase,State->GetPlayerId(),int32(Subject->GetLocalRole()),
                Subject->GetNetUpdateFrequency(),Subject->GetMinNetUpdateFrequency(),int32(Subject->GetIsReplicated()),Subject->GetVelocity().X);
        }
    }
    const double X=P->GetActorLocation().X,Speed=FMath::Abs(P->GetVelocity().X);
    auto Phase=[&](int32 Next){
        StepAutoPhase=Next;StepAutoSince=Now;StepAutoStartX=X;StepAutoPeakSpeed=0.;
        bStepAutoCaptureA=bStepAutoCaptureB=false;
        StepTemporalLocalCount=0;StepTemporalNext=0.;
        if(Next<=2){StepTemporalPeerRoute=3;StepTemporalRemoteCount=0;}
        // Preserve the peer arrival witnessed during a moving phase
        // through its following idle phase. Start a new latch only
        // for the next route.
        if(Next<=2||Next%2==1)bStepTemporalPeerArrived=false;
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_AUTO_PHASE phase=%d x=%.3f frame=%llu"),Next,X,GFrameCounter);
    };
    auto Key=[&](const FKey& K,EInputEvent Event){
        if(!K.IsValid())return;
        const bool Consumed=InputKey(FInputKeyEventArgs::CreateSimulated(K,Event,Event==IE_Released?0.f:1.f));
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_AUTO_INPUT phase=%d key=%s event=%d consumed=%d"),StepAutoPhase,*K.GetFName().ToString(),int32(Event),int32(Consumed));
    };
    // Preserve the actual authored key mapping and action modifiers/triggers.
    // Unlike a one-shot press, the engine-owned continuous action survives
    // window focus changes. No desktop automation and no direct motor input.
    auto StartMapped=[&](FKey K,FName Name,double Magnitude=1.){
        auto* Sub=GetLocalPlayer()?GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>():nullptr;
        const auto* IMC=FindObject<UInputMappingContext>(nullptr,TEXT("/Game/Input/IMC_Sandbox.IMC_Sandbox"));
        if(!Sub||!IMC||!Sub->HasMappingContext(IMC)||!K.IsValid())return false;
        const FEnhancedActionKeyMapping* Chosen=nullptr;
        for(const auto& Mapping:IMC->GetMappings()){
            if(!Mapping.Action||Mapping.Key!=K||Mapping.Action->GetFName()!=Name)continue;
            if(Chosen)return false;Chosen=&Mapping;
        }
        if(!Chosen)return false;
        TArray<UInputModifier*> Mods;TArray<UInputTrigger*> Triggers;
        for(const auto& M:Chosen->Modifiers)if(M)Mods.Add(M.Get());
        for(const auto& T:Chosen->Triggers)if(T)Triggers.Add(T.Get());
        Sub->StartContinuousInputInjectionForAction(Chosen->Action,FInputActionValue(Chosen->Action->ValueType,FVector(Magnitude,0,0)),Mods,Triggers);
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_AUTO_ACTION phase=%d key=%s action=%s mods=%d triggers=%d mode=continuous"),
            StepAutoPhase,*K.GetFName().ToString(),*Name.ToString(),Mods.Num(),Triggers.Num());
        return true;
    };
    auto Capture=[&](const TCHAR* Name){
        if(FScreenshotRequest::IsScreenshotRequested())return false;
        const FString Dir=FPaths::ProjectSavedDir()/TEXT("ChatGPT/StepCourseAuto");
        if(!IFileManager::Get().MakeDirectory(*Dir,true))return false;
        const FString File=Dir/FString::Printf(TEXT("phase-%02d-%s.png"),StepAutoPhase,Name);
        if(IFileManager::Get().FileExists(*File))return false;
        FScreenshotRequest::RequestScreenshot(File,false,false,false,FIntRect(),true);
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_AUTO_CAPTURE phase=%d x=%.3f file=%s"),StepAutoPhase,X,*File);
        return true;
    };
    if(bTemporal&&!StepTemporalHandle.IsValid()){
        StepTemporalHandle=FScreenshotRequest::OnScreenshotRequestProcessed().AddWeakLambda(this,[this](){
            if(StepTemporalPending.IsEmpty())return;
            const auto* Subject=StepTemporalSubject.Get();
            const auto* State=Subject?Subject->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
            const bool Saved=IFileManager::Get().FileExists(*StepTemporalPending);
            const auto Pos=Subject?Subject->GetActorLocation():FVector::ZeroVector;
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_TEMPORAL_DRAW phase=%d index=%d request=%llu draw=%llu time=%.6f player=%d generation=%d role=%d x=%.3f z=%.3f vx=%.3f saved=%d file=%s"),
                StepTemporalPhase,StepTemporalIndex,(unsigned long long)StepTemporalRequestFrame,(unsigned long long)GFrameCounter,
                FPlatformTime::Seconds(),State?State->GetPlayerId():INDEX_NONE,State?State->PawnEpoch:INDEX_NONE,
                Subject?int32(Subject->GetLocalRole()):0,Pos.X,Pos.Z,Subject?Subject->GetVelocity().X:0.,int32(Saved),*StepTemporalPending);
            StepTemporalPending.Reset();StepTemporalSubject.Reset();
        });
    }
    const bool bStartupEvidence=bTemporal&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StartupVisualEvidence"));
    if(StepAutoPhase==0){
        if(bStartupEvidence&&!bStepAutoCaptureA){bStepAutoCaptureA=Capture(TEXT("startup-before"));if(bStepAutoCaptureA)return;}
        // Wait for the original native clock prerequisites before sending F9.
        // Never alter or bypass any of the Activate admission checks.
        if(!MP&&!W->InitialStepCourseClockReady())return;
        if(!bMPClient&&W->J1Interactive()){Fail(TEXT("unexpected_prior_activation"));return;}
        const auto* IMC=FindObject<UInputMappingContext>(nullptr,TEXT("/Game/Input/IMC_Sandbox.IMC_Sandbox"));
        const auto* Sub=GetLocalPlayer()?GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>():nullptr;
        bool bA=false,bD=false;
        if(!IMC||!Sub||!Sub->HasMappingContext(IMC)){Fail(TEXT("missing_mapping_context"));return;}
        for(const auto& Mapping:IMC->GetMappings()){
            if(!Mapping.Action)continue;
            const auto Name=Mapping.Action->GetFName();
            if(Name==TEXT("IA_Move")){bA|=Mapping.Key==EKeys::A;bD|=Mapping.Key==EKeys::D;}
            if(Name==TEXT("IA_Sprint")&&!Mapping.Key.IsGamepadKey()&&!Mapping.Key.IsMouseButton()){
                if(!StepAutoSprintKey.IsValid()||Mapping.Key==EKeys::LeftShift)StepAutoSprintKey=Mapping.Key;
            }
        }
        if(!bA||!bD||!StepAutoSprintKey.IsValid()){Fail(TEXT("required_native_mapping_missing"));return;}
        StepAutoPawnEpoch=PS->PawnEpoch;
        Phase(1);
        if(!bMPClient){Key(EKeys::F9,IE_Pressed);Key(EKeys::F9,IE_Released);}
        return;
    }
    if(PS->PawnEpoch!=StepAutoPawnEpoch){Fail(TEXT("pawn_changed"));return;}
    if(StepAutoPhase==1){
        if(W->J1Interactive()){
            if(!MP&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060ManualCave"))&&
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060ManualReadyOnly"))&&
               FParse::Param(FCommandLine::Get(),TEXT("SirrohDeveloperNoSave"))){
                // F9 only opened the existing fixture. Do not send movement,
                // cut, screenshot input or any further auto-test commands.
                StepAutoPhase=11;
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_MANUAL_HANDOFF control=player_only timeout=0"));
            }else Phase(2);
            return;
        }
        if(bStartupEvidence&&!bStepAutoCaptureA)bStepAutoCaptureA=Capture(TEXT("startup-wait"));
        if(Now-StepAutoSince>(MP?300.:70.))Fail(TEXT("interactive_timeout"));
        return;
    }
    const bool bWideMode=!MP&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060FreshSlice"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060WidePanorama"));
    const bool bWideRoute=bWideMode&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060WideTraversal"));
    const bool bProceduralSmoke=!MP&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060FreshSlice"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060GeneratedRegion"));
    // The test receives the target measured from the selected terrain, not a
    // fixed authored point. Move through the ordinary input; observe the live pawn.
    double MouthTarget=0.,ArrivalTarget=0.,LandingTargetX=0.;
    const bool bGuidedEntranceTrial=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060GuidedEntranceTrial"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060Guided128"))&&
        FParse::Param(FCommandLine::Get(),TEXT("SirrohDeveloperNoSave"));
    const bool bEntranceWalk=bProceduralSmoke&&!bProceduralWalk&&
        (bGuidedEntranceTrial||FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060ValidateEntrance")))&&
        FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP060MouthX="),MouthTarget)&&
        FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP060ArrivalZ="),ArrivalTarget)&&
        (!bGuidedEntranceTrial||FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP060ArrivalX="),LandingTargetX))&&
        FMath::IsFinite(MouthTarget)&&FMath::IsFinite(ArrivalTarget)&&FMath::IsFinite(LandingTargetX)&&
        FMath::Abs(MouthTarget)<1200.&&FMath::Abs(LandingTargetX)<1200.&&ArrivalTarget>-900.&&ArrivalTarget<55.;
    if(!bGuidedEntranceTrial)LandingTargetX=MouthTarget;
    double EgressBeginX=0.,EgressBeginFloor=0.,EgressEndX=0.,EgressEndFloor=0.;
    const bool bGeneratedEgressWalk=bEntranceWalk&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060GeneratedEgress"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060EgressWalk"))&&
        FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP060EgressBeginX="),EgressBeginX)&&
        FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP060EgressBeginFloor="),EgressBeginFloor)&&
        FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP060EgressEndX="),EgressEndX)&&
        FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP060EgressEndFloor="),EgressEndFloor)&&
        FMath::IsFinite(EgressBeginX)&&FMath::IsFinite(EgressEndX)&&
        FMath::IsFinite(EgressBeginFloor)&&FMath::IsFinite(EgressEndFloor)&&
        FMath::Abs(EgressEndX-EgressBeginX)>=440.&&FMath::Abs(EgressEndX-EgressBeginX)<=1500.&&
        EgressEndFloor-EgressBeginFloor>=200.&&EgressEndFloor-EgressBeginFloor<=880.;
    const bool bEgressFromSpawn=bGeneratedEgressWalk&&bNativeEgressDescent;
    if(bEgressFromSpawn&&W->J1Interactive()&&StepAutoPhase==2&&Now-StepAutoSince>1.5&&Speed<5.){
        const auto* Cap=P->FindComponentByClass<UCapsuleComponent>();
        const auto* M=P->FindComponentByClass<UCharacterMoverComponent>();
        const double Foot=Cap?P->GetActorLocation().Z-Cap->GetScaledCapsuleHalfHeight():0.;
        if(!Cap||!M||M->GetMovementModeName()!=TEXT("Walking")||
           X<std::min(EgressBeginX,EgressEndX)||X>std::max(EgressBeginX,EgressEndX)||
           Foot<EgressBeginFloor-7.||Foot>=EgressEndFloor-7.){
            Fail(TEXT("egress_spawn_not_on_certified_corridor"));return;
        }
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_GENERATED_EGRESS_NATIVE_SPAWN x=%.3f foot=%.3f"),X,Foot);
        Phase(8);
    }
    if(bGeneratedEgressWalk&&W->J1Interactive()&&((StepAutoPhase>=8&&StepAutoPhase<=10)||(bEgressFromSpawn&&StepAutoPhase==17))){
        const auto* M=P->FindComponentByClass<UCharacterMoverComponent>();
        const auto* Cap=P->FindComponentByClass<UCapsuleComponent>();
        if(!M||!Cap){Fail(TEXT("egress_pawn_shape"));return;}
        const double Foot=P->GetActorLocation().Z-Cap->GetScaledCapsuleHalfHeight();
        const double Direction=EgressEndX>EgressBeginX?1.:-1.;
        const bool Standing=M->GetMovementModeName()==TEXT("Walking")&&FMath::Abs(P->GetVelocity().Z)<3.;
        const int32 Rise=FMath::RoundToInt((EgressEndFloor-EgressBeginFloor)/10.);
        const int32 Run=FMath::RoundToInt(FMath::Abs(EgressEndX-EgressBeginX)/10.);
        const int32 Tiers=(Rise+6)/7;
        if(StepAutoPhase==17){
            // Return on the same generated collision through the native move
            // action. Treat the observed lower resting point, not just
            // leaving the exterior tread, as the descent endpoint.
            const double Gap=Direction*(X-EgressBeginX);
            if(Gap<=32.&&Gap>=-55.&&Standing&&Speed<6.&&FMath::Abs(Foot-EgressBeginFloor)<=12.){
                StepCourseAutoRelease();
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_GENERATED_EGRESS_NATIVE_DESCENT x=%.3f foot=%.3f"),X,Foot);
                StepAutoPhase=11;FPlatformMisc::RequestExitWithStatus(false,0,TEXT("GP060GeneratedEgressRoundTrip"));return;
            }
            if(Now-StepAutoSince>14.){
                UE_LOG(LogPWGv3Sandbox,Warning,TEXT("GP060_GENERATED_EGRESS_NATIVE_DESCENT_STOP x=%.3f foot=%.3f gap=%.3f"),X,Foot,Gap);
                Fail(TEXT("egress_lower_endpoint_not_observed"));return;
            }
            // Short input pulses keep the ordinary downhill fall from
            // carrying the pawn across several usable landings in one leap.
            // Observe speed and release input; never write a velocity.
            const double Along=-Direction*P->GetVelocity().X;
            if((!Standing||Gap<=26.||Along>=108.)&&StepAutoMoveKey.IsValid()){
                StepCourseAutoRelease();return;
            }
            if(Standing&&Gap>26.&&Along>=-12.&&Along<78.&&!StepAutoMoveKey.IsValid()){
                StepAutoMoveKey=Direction>0.?EKeys::A:EKeys::D;
                if(!StartMapped(StepAutoMoveKey,TEXT("IA_Move"),.28))Fail(TEXT("egress_native_descent_input"));
            }
            return;
        }
        if(StepAutoPhase==8){
            if(!Standing){if(Now-StepAutoSince>2.)Fail(TEXT("egress_no_standing_pose"));return;}
            if(Foot>=EgressEndFloor-7.&&Direction*(X-EgressEndX)>=-10.){
                StepCourseAutoRelease();
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_GENERATED_EGRESS_NATIVE_RETURN x=%.3f foot=%.3f jumps=%d"),X,Foot,StepAutoEgressJumps);
                if(bEgressFromSpawn){Phase(17);return;}
                StepAutoPhase=11;FPlatformMisc::RequestExitWithStatus(false,0,TEXT("GP060GeneratedEgressRoute"));return;
            }
            if(Foot>=EgressEndFloor-7.){
                // Touch the actual outdoors endpoint, not merely the
                // start of the final tread under the neighbouring roof.
                if(!StepAutoMoveKey.IsValid()){
                    StepAutoMoveKey=Direction>0.?EKeys::D:EKeys::A;
                    if(!StartMapped(StepAutoMoveKey,TEXT("IA_Move"),.28)){Fail(TEXT("egress_exterior_input"));return;}
                }
                if(Now-StepAutoSince>3.)Fail(TEXT("egress_exterior_not_reached"));
                return;
            }
            if(StepAutoEgressJumps>=14||Foot<EgressBeginFloor-10.){Fail(TEXT("egress_tread_unreachable"));return;}
            const int32 Tier=FMath::Clamp(FMath::RoundToInt((Foot-EgressBeginFloor)*Tiers/(10.*Rise)),0,Tiers-1);
            const int32 NextCol=((Tier+1)*(Run+1)+Tiers)/(Tiers+1);
            StepAutoEgressGoalX=EgressBeginX+Direction*(NextCol*10.+24.);
            StepAutoEgressFromFloor=Foot;
            // Start the jump from the grounded run-up sample, not from rest
            // a full tread away. This only changes harness key timing.
            if(Direction*(StepAutoEgressGoalX-X)>78.){
                if(!StepAutoMoveKey.IsValid()){
                    StepAutoMoveKey=Direction>0.?EKeys::D:EKeys::A;
                    if(!StartMapped(StepAutoMoveKey,TEXT("IA_Move"),.32)){Fail(TEXT("egress_approach_input"));return;}
                }
                if(Now-StepAutoSince>3.)Fail(TEXT("egress_approach_timeout"));
                return;
            }
            StepCourseAutoRelease();Phase(9);++StepAutoEgressJumps;
            StepAutoMoveKey=Direction>0.?EKeys::D:EKeys::A;
            if(!StartMapped(StepAutoMoveKey,TEXT("IA_Move"),.35)){Fail(TEXT("egress_jump_input"));return;}
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_GENERATED_EGRESS_NATIVE_JUMP x=%.3f foot=%.3f target=%.3f"),X,Foot,StepAutoEgressGoalX);
            bStepAutoEgressSpace=true;Key(EKeys::SpaceBar,IE_Pressed);return;
        }
        if(StepAutoPhase==9){
            if(bStepAutoEgressSpace&&Now-StepAutoSince>.15){
                Key(EKeys::SpaceBar,IE_Released);bStepAutoEgressSpace=false;
            }
            if(Now-StepAutoSince>.22&&Direction*(X-StepAutoEgressGoalX)>=0.)StepCourseAutoRelease();
            if(Now-StepAutoSince>.45&&Standing&&Foot>StepAutoEgressFromFloor+34.){
                StepCourseAutoRelease();Phase(10);return;
            }
            if(Now-StepAutoSince>1.8){
                UE_LOG(LogPWGv3Sandbox,Warning,TEXT("GP060_GENERATED_EGRESS_NATIVE_STOP x=%.3f foot=%.3f from=%.3f target=%.3f"),X,Foot,StepAutoEgressFromFloor,StepAutoEgressGoalX);
                Fail(TEXT("egress_next_tread_not_reached"));
            }
            return;
        }
        if(Standing&&Speed<6.&&Now-StepAutoSince>.18){Phase(8);return;}
        if(Now-StepAutoSince>2.)Fail(TEXT("egress_could_not_settle"));
        return;
    }
    const bool bBasinRoundTrip=bEntranceWalk&&bGuidedEntranceTrial&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinAstLive"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060EntranceAstRoundTrip"));
    const bool bBasinBottomCatch=bEntranceWalk&&bGuidedEntranceTrial&&!bBasinRoundTrip&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinAstLive"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BottomCatch"));
    const bool bBasinCutThenCatch=(bBasinRoundTrip||bBasinBottomCatch)&&bBasinMutationTrial&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060EntranceAstAfterCut"));
    if(bBasinCutThenCatch&&W->J1Interactive()&&StepAutoPhase==2){
        if(Now-StepAutoSince<1.5||Speed>2.5||FMath::Abs(P->GetVelocity().Z)>2.5)return;
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_BASIN_MUTATION_INPUT x=%.3f z=%.3f"),X,P->GetActorLocation().Z);
        Phase(7);Key(EKeys::F10,IE_Pressed);Key(EKeys::F10,IE_Released);return;
    }
    if(bBasinCutThenCatch&&StepAutoPhase==7){
        if(W->J1Interactive()&&Now-StepAutoSince>1.5&&Speed<2.5&&
           FMath::Abs(P->GetVelocity().Z)<2.5&&FMath::Abs(P->GetActorLocation().Z-76.)<2.){
            Phase(3);StepAutoMoveKey=MouthTarget<X?EKeys::A:EKeys::D;
            if(!StartMapped(StepAutoMoveKey,TEXT("IA_Move"),.42))Fail(TEXT("postcut_entrance_move_mapping"));
        }else if(Now-StepAutoSince>9.)Fail(TEXT("new_terrain_support_not_released"));
        return;
    }
    if(bBasinBottomCatch&&W->J1Interactive()&&StepAutoPhase>=8&&StepAutoPhase<=10){
        const auto Pos=P->GetActorLocation();
        const auto Vel=P->GetVelocity();
        if(StepAutoPhase==8){
            // Exact grounded window from the native run-up trace and G4
            // arc coverage. If a render tick skips it, don't press from air.
            const auto* M=P->FindComponentByClass<UCharacterMoverComponent>();
            if(X<=1061.&&X>=1051.&&Vel.X<=-190.&&FMath::Abs(Vel.Z)<.25&&
               FMath::Abs(Pos.Z+694.0066)<.08&&M&&M->GetMovementModeName()==TEXT("Walking")){
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_BOTTOM_AST_JUMP x=%.3f z=%.3f vx=%.3f grounded=1"),X,Pos.Z,Vel.X);
                Phase(9);Key(EKeys::SpaceBar,IE_Pressed);
            }else if(Now-StepAutoSince>2.||X<1050.||Pos.Z< -695.)Fail(TEXT("bottom_grounded_window_not_observed"));
            return;
        }
        FPWGv3AstVisual Ast;
        if(W->NativeAstVisual(*P,Ast)&&Ast.bValid&&Ast.bAttached&&Ast.ParkourState==3){
            Key(EKeys::SpaceBar,IE_Released);StepCourseAutoRelease();
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_BOTTOM_AST_HELD x=%.3f z=%.3f sequence=%llu"),
                X,Pos.Z,(unsigned long long)Ast.WitnessSequence);
            StepAutoPhase=11;FPlatformMisc::RequestExitWithStatus(false,0,TEXT("GP060BottomCatch"));return;
        }
        if(StepAutoPhase==9&&Now-StepAutoSince>.28){
            Key(EKeys::SpaceBar,IE_Released);Phase(10);return;
        }
        if(StepAutoPhase==10&&Now-StepAutoSince>.42&&StepAutoMoveKey.IsValid())StepCourseAutoRelease();
        if(StepAutoPhase==10&&Now-StepAutoSince>2.2){
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_BOTTOM_AST_MISS x=%.3f z=%.3f vx=%.3f vz=%.3f"),X,Pos.Z,Vel.X,Vel.Z);
            Fail(TEXT("native_bottom_catch_not_observed"));
        }
        return;
    }
    if(bBasinRoundTrip&&W->J1Interactive()&&StepAutoPhase==5){
        if(Now-StepAutoSince<.15)return;
        Key(EKeys::SpaceBar,IE_Released);Phase(6);return;
    }
    if(bBasinRoundTrip&&W->J1Interactive()&&StepAutoPhase==6){
        const auto* M=P->FindComponentByClass<UCharacterMoverComponent>();
        const auto Z=P->GetActorLocation().Z;
        if(Now-StepAutoSince>.4&&M&&M->GetMovementModeName()==TEXT("Walking")&&
           X>=375.&&X<=565.&&Z>=-65.&&Z<=150.){
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_BASIN_AST_ROUNDTRIP shelf=1 x=%.3f z=%.3f"),X,Z);
            StepAutoPhase=11;FPlatformMisc::RequestExitWithStatus(false,0,TEXT("GP060BasinAstRoundTrip"));return;
        }
        if(Now-StepAutoSince>6.)Fail(TEXT("ast_roundtrip_shelf_not_reached"));
        return;
    }
    if(bEntranceWalk&&W->J1Interactive()&&StepAutoPhase>=2&&StepAutoPhase<=4){
        const auto Pos=P->GetActorLocation();
        const auto Vel=P->GetVelocity();
        const auto* M=P->FindComponentByClass<UCharacterMoverComponent>();
        if(StepAutoPhase==2){
            if(Now-StepAutoSince<1.5||Speed>5.||FMath::Abs(Vel.Z)>2.5)return;
            Phase(3);StepAutoMoveKey=MouthTarget<X?EKeys::A:EKeys::D;
            if(!StartMapped(StepAutoMoveKey,TEXT("IA_Move"),.42))Fail(TEXT("entrance_move_mapping"));
            return;
        }
        if(StepAutoPhase==3){
            const double SignedDistance=(MouthTarget-X)*(MouthTarget<StepAutoStartX?-1.:1.);
            if(SignedDistance<=5.|| (Vel.Z< -40.&&FMath::Abs(MouthTarget-X)<32.)){
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_ENTRANCE_INPUT_RELEASE x=%.2f z=%.2f vx=%.2f vz=%.2f"),X,Pos.Z,Vel.X,Vel.Z);
                StepCourseAutoRelease();Phase(4);return;
            }
            if(Now-StepAutoSince>15.){
                UE_LOG(LogPWGv3Sandbox,Warning,TEXT("GP060_ENTRANCE_APPROACH actual_x=%.2f target_x=%.2f actual_z=%.2f"),X,MouthTarget,Pos.Z);
                Fail(TEXT("entrance_approach_timeout"));
            }
            return;
        }
        if(bBasinRoundTrip){
            FPWGv3AstVisual Ast;
            if(W->NativeAstVisual(*P,Ast)&&Ast.bValid&&Ast.bAttached&&Ast.ParkourState==3){
                StepCourseAutoRelease();
                if(bBasinCutThenCatch){
                    UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_BASIN_AST_POSTCUT_HELD x=%.3f z=%.3f sequence=%llu"),
                        X,Pos.Z,(unsigned long long)Ast.WitnessSequence);
                    StepAutoPhase=11;FPlatformMisc::RequestExitWithStatus(false,0,TEXT("GP060PostCutCatch"));return;
                }
                Phase(5);
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_BASIN_AST_TEST_HELD x=%.3f z=%.3f sequence=%llu"),
                    X,Pos.Z,(unsigned long long)Ast.WitnessSequence);
                Key(EKeys::SpaceBar,IE_Pressed);return;
            }
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060EntranceSteer"))&&Vel.Z< -40.){
            // Ordinary player air steering only. No velocity write, snap,
            // collision filter, or manufactured landing.
            const double projected=X+Vel.X*.32;
            const double miss=LandingTargetX-projected;
            const FKey correction=bBasinRoundTrip?(Pos.Z< -95.?EKeys::A:EKeys::D):
                (FMath::Abs(miss)>24.?(miss<0.?EKeys::A:EKeys::D):FKey{});
            if(correction!=StepAutoMoveKey){
                StepCourseAutoRelease();StepAutoMoveKey=correction;
                if(correction.IsValid()&&!StartMapped(correction,TEXT("IA_Move"))){
                    Fail(TEXT("entrance_air_move_mapping"));return;
                }
            }
        }else if(StepAutoMoveKey.IsValid()){
            StepCourseAutoRelease();
        }
        if(Now-StepAutoSince>=1.2&&Speed<5.&&FMath::Abs(Vel.Z)<2.5&&
           M&&M->GetMovementModeName()==TEXT("Walking")&&
           FMath::Abs(Pos.X-LandingTargetX)<=75.&&FMath::Abs(Pos.Z-ArrivalTarget)<=24.){
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_ENTRANCE_WALK_RESULT complete=1 x=%.3f z=%.3f predicted_z=%.3f"),Pos.X,Pos.Z,ArrivalTarget);
            if(bGeneratedEgressWalk){Phase(8);return;}
            if(bBasinBottomCatch){
                Phase(8);StepAutoMoveKey=EKeys::A;
                if(!StartMapped(StepAutoMoveKey,TEXT("IA_Move")))Fail(TEXT("bottom_ascent_move_mapping"));
                return;
            }
            StepAutoPhase=11;FPlatformMisc::RequestExitWithStatus(false,0,TEXT("GP060EntranceWalk"));return;
        }
        if(Now-StepAutoSince>8.){
            UE_LOG(LogPWGv3Sandbox,Warning,TEXT("GP060_ENTRANCE_LANDING actual_x=%.2f target_x=%.2f actual_z=%.2f target_z=%.2f"),Pos.X,LandingTargetX,Pos.Z,ArrivalTarget);
            Fail(TEXT("entrance_landing_not_observed"));
        }
        return;
    }
    // Targeted compatibility probe on the changed generated field only.
    // The existing controller/stance owner receives normal C input; this
    // never changes capsule size, stance state or collision from the test.
    const bool bGeneratedEgressStance=!MP&&!bBasinMutationTrial&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060GeneratedEgress"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060EgressStanceProof"));
    if(bGeneratedEgressStance&&W->J1Interactive()&&StepAutoPhase>=2&&StepAutoPhase<=5){
        const auto* Cap=P->FindComponentByClass<UCapsuleComponent>();
        if(!Cap){
            if(StepAutoPhase==3||StepAutoPhase==5)Key(EKeys::C,IE_Released);
            Fail(TEXT("egress_stance_no_capsule"));return;
        }
        const double Half=Cap->GetScaledCapsuleHalfHeight();
        if(StepAutoPhase==2){
            if(Now-StepAutoSince<1.5||Speed>2.5)return;
            if(FMath::Abs(Half-86.)>1.){Fail(TEXT("egress_stance_initial_height"));return;}
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_EGRESS_STANCE_BEFORE half=%.3f"),Half);
            Phase(3);Key(EKeys::C,IE_Pressed);return;
        }
        if(StepAutoPhase==3){
            if(FMath::Abs(Half-60.)<=1.&&Now-StepAutoSince>.35){
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_EGRESS_STANCE_CROUCHED half=%.3f"),Half);
                Key(EKeys::C,IE_Released);Phase(4);return;
            }
            if(Now-StepAutoSince>3.){
                Key(EKeys::C,IE_Released);Fail(TEXT("egress_stance_crouch_not_observed"));
            }
            return;
        }
        if(StepAutoPhase==4){
            // The authored C action toggles on a press. Release the first
            // press before sending the second, just as a player would.
            if(Now-StepAutoSince>.35){Phase(5);Key(EKeys::C,IE_Pressed);}
            return;
        }
        if(Now-StepAutoSince>.15&&FMath::Abs(Half-86.)<=1.&&Speed<3.){
            Key(EKeys::C,IE_Released);
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_EGRESS_STANCE_RESTORED half=%.3f"),Half);
            StepAutoPhase=11;FPlatformMisc::RequestExitWithStatus(false,0,TEXT("GP060GeneratedEgressStance"));return;
        }
        if(Now-StepAutoSince>3.){
            Key(EKeys::C,IE_Released);Fail(TEXT("egress_stance_stand_not_restored"));
        }
        return;
    }
    // Bounded authority-only gameplay cut sample on the exact basin.
    // The test presses the original F10 and observes actual physics/Tx2.
    if(bProceduralSmoke&&bBasinMutationTrial){
        if(StepAutoPhase==2&&W->J1Interactive()){
            if(Now-StepAutoSince<1.5||Speed>2.5||FMath::Abs(P->GetVelocity().Z)>2.5)return;
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_BASIN_MUTATION_INPUT x=%.3f z=%.3f"),X,P->GetActorLocation().Z);
            Phase(7);Key(EKeys::F10,IE_Pressed);Key(EKeys::F10,IE_Released);return;
        }
        if(StepAutoPhase==7&&Now-StepAutoSince>6.){
            StepAutoPhase=11;FPlatformMisc::RequestExitWithStatus(false,0,TEXT("GP060BasinMutationObserve"));return;
        }
        return;
    }
    if(StepAutoPhase==2&&((bWideMode&&!bWideRoute)||(bProceduralSmoke&&!bProceduralWalk&&!bEntranceWalk))&&W->J1Interactive()){
        if(Now-StepAutoSince<1.5||Speed>5.||FMath::Abs(P->GetVelocity().Z)>2.5)return;
        const bool bPanorama=bProceduralSmoke&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060Guided128"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060Panorama"));
        if(bPanorama&&!bStepAutoCaptureA){
            auto* Cam=Cast<ACameraActor>(GetViewTarget());
            auto* Optics=Cam?Cam->GetCameraComponent():nullptr;
            UActorComponent* Layer=nullptr;
            for(auto* Component:W->GetComponents())if(Component&&Component->ComponentHasTag(TEXT("PWGv3GuidedPanorama"))){Layer=Component;break;}
            auto* Plane=Cast<USceneComponent>(Layer);
            if(!Plane||!Optics||!Cam->ActorHasTag(TEXT("PWGv3FixtureCamera"))){Fail(TEXT("guided_panorama_camera"));return;}
            const double TargetZ=Plane->GetComponentLocation().Z-315.;
            const bool bPrime=!Plane->IsVisible();
            Plane->SetHiddenInGame(false);Plane->SetVisibility(true);
            Cam->SetActorLocationAndRotation(FVector(0,2000,TargetZ),FRotator(0,-90,0));
            // The sandbox uses a vertically constrained orthographic view.
            // 2870 cm vertically yields about 5102 cm across a 16:9 frame.
            Optics->SetOrthoWidth(2870.f);
            if(bPrime){
                StepAutoSince=Now;
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_GUIDED_PANORAMA width_cm=5100 center_z=%.2f collision_unchanged=1"),TargetZ);
                return;
            }
        }
        if(!bStepAutoCaptureA){bStepAutoCaptureA=Capture(bPanorama?TEXT("guided-panorama"):bProceduralSmoke?TEXT("rule-generated-region"):TEXT("wide-landscape"));return;}
        if(FScreenshotRequest::IsScreenshotRequested())return;
        StepAutoPhase=11;
        if(bProceduralSmoke){
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_PROCEDURAL_NATIVE complete=1 x=%.3f z=%.3f"),X,P->GetActorLocation().Z);
        }else{
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_WIDE_NATIVE complete=1 x=%.3f z=%.3f"),X,P->GetActorLocation().Z);
        }
        FPlatformMisc::RequestExitWithStatus(false,0,TEXT("GP060WidePanorama"));return;
    }
    if(bMutationOnly&&StepAutoPhase==2&&W->J1Interactive()){
        // CP229 visual witness only: packaged diagnostic terrain is unlit,
        // but the authored skeletal materials need a real local light.
        // Keep the canonical projection and pixel gate intact for Tx2.
        if(bMutationVisual)
        {
            auto* Cam=Cast<ACameraActor>(GetViewTarget());
            if(!Cam||!Cam->ActorHasTag(TEXT("PWGv3FixtureCamera"))||!GEngine||!GEngine->GameViewport){Fail(TEXT("mutation_visual_camera"));return;}
            UDirectionalLightComponent* Fill=nullptr;
            for(auto* Component:Cam->GetComponents())
                if(Component&&Component->ComponentHasTag(TEXT("CP229MutationVisualFill")))
                    Fill=Cast<UDirectionalLightComponent>(Component);
            if(!Fill)
            {
                Fill=NewObject<UDirectionalLightComponent>(Cam,NAME_None,RF_Transient);
                if(!Fill){Fail(TEXT("mutation_visual_light"));return;}
                Fill->ComponentTags.Add(TEXT("CP229MutationVisualFill"));
                Cam->AddInstanceComponent(Fill);Fill->SetIsReplicated(false);
                Fill->SetupAttachment(Cam->GetRootComponent());
                Fill->SetMobility(EComponentMobility::Movable);Fill->SetCastShadows(false);
                Fill->SetIntensity(3.f);Fill->SetLightColor(FLinearColor::White);
                Fill->RegisterComponent();Fill->SetWorldRotation(FRotator(-25,-90,0));
                if(!Fill->IsRegistered()){Fail(TEXT("mutation_visual_register"));return;}
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_MUTATION_VISUAL_FILL render=%llu"),GFrameCounter);
            }
            if(Now-StepAutoSince>.65&&!bStepAutoCaptureA){bStepAutoCaptureA=Capture(TEXT("pre-mutation-ready"));return;}
            if(!bStepAutoCaptureA||FScreenshotRequest::IsScreenshotRequested())return;
        }
        if(Now-StepAutoSince<1.||Speed>2.5)return;
        // Already verified route evidence belongs to the previous trial.
        // This distinct trial starts on the canonical spawn floor and tests
        // only real mutation and post-release input, not a second route PASS.
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_MUTATION_ONLY_READY player=%d x=%.3f"),PS->GetPlayerId(),X);
        Phase(11);return;
    }
    if(bMutation&&StepAutoPhase>=11){
        int64 Tx=0,Tick=0;
        const bool Stamp=W->J3RemovalStamp(Tx,Tick);
        if(Now-StepAutoSince>90.){Fail(TEXT("mutation_timeout"));return;}
        if(StepAutoPhase==11&&bMPClient&&Stamp&&Tx==1){
            // Real RemovalAuthority requires the capsule inside the 240cm
            // seam and supported on its original 30cm top. Walk to -75cm,
            // then release; do not write pawn pose, speed, or field state.
            Phase(12);StepAutoMoveKey=EKeys::D;
            if(!StartMapped(StepAutoMoveKey,TEXT("IA_Move"))){Fail(TEXT("mutation_approach_input"));return;}
            return;
        }
        if(StepAutoPhase==12){
            if(!Stamp||Tx!=1){Fail(TEXT("mutation_approach_gate"));return;}
            if(X>=-75.){
                StepCourseAutoRelease();Phase(13);
            }else if(Now-StepAutoSince>20.)Fail(TEXT("mutation_approach_timeout"));
            return;
        }
        if(StepAutoPhase==13){
            if(!Stamp||Tx!=1){Fail(TEXT("mutation_request_gate"));return;}
            if(Now-StepAutoSince<1.0||Speed>2.5||FMath::Abs(P->GetVelocity().Z)>2.5)return;
            const auto* Capsule=P->FindComponentByClass<UCapsuleComponent>();
            if(!Capsule||FMath::Abs(X)+Capsule->GetScaledCapsuleRadius()+1.>=120.||
               FMath::Abs(P->GetActorLocation().Z-Capsule->GetScaledCapsuleHalfHeight()-30.)>1.8){
                Fail(TEXT("mutation_seam_position"));return;
            }
            if(bMutationVisual&&!bStepAutoCaptureA){bStepAutoCaptureA=Capture(TEXT("before-tool"));return;}
            if(bMutationVisual&&FScreenshotRequest::IsScreenshotRequested())return;
            Phase(14);
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_MP_MUTATION_INPUT tx=%lld tick=%lld player=%d x=%.3f z=%.3f"),
                Tx,Tick,PS->GetPlayerId(),X,P->GetActorLocation().Z);
            Key(EKeys::F10,IE_Pressed);Key(EKeys::F10,IE_Released);return;
        }
        if(StepAutoPhase==11||StepAutoPhase==14){
            if(!Stamp||Tx==1)return;
            if(Tx!=2||Tick<=0){Fail(TEXT("unexpected_mutation_transaction"));return;}
            if(bMPClient){
                // Removed real support: observe native fall after exact Tx2
                // release, not an impossible walk across the new hole.
                const auto* Capsule=P->FindComponentByClass<UCapsuleComponent>();
                if(!Capsule||FMath::Abs(P->GetActorLocation().Z-Capsule->GetScaledCapsuleHalfHeight()-10.)>2.||FMath::Abs(P->GetVelocity().Z)>2.5)return;
                Capture(TEXT("post-mutation-fall"));
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_MP_MUTATION_LANDED tx=%lld tick=%lld player=%d x=%.3f z=%.3f"),
                    Tx,Tick,PS->GetPlayerId(),X,P->GetActorLocation().Z);
            }
            Phase(15);StepAutoMoveKey=EKeys::A;
            if(!StartMapped(StepAutoMoveKey,TEXT("IA_Move"))){Fail(TEXT("mutation_motion_injection"));return;}
            return;
        }
        if(!Stamp||Tx!=2||!W->J1Interactive()){Fail(TEXT("mutation_postrelease_gate"));return;}
        if(StepAutoPhase==15){
            if(bMutationVisual&&Now-StepAutoSince>.15&&!bStepAutoCaptureA)
                bStepAutoCaptureA=Capture(TEXT("post-mutation-moving"));
            if(StepAutoStartX-X>=(bMPClient?30.:100.)){
                StepCourseAutoRelease();Phase(16);
            }else if(Now-StepAutoSince>20.)Fail(TEXT("mutation_motion_timeout"));
            return;
        }
        if(StepAutoPhase==16&&Speed<5.&&Now-StepAutoSince>=1.){
            Capture(TEXT("post-mutation-motion"));
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_MP_MUTATION_RESULT complete=1 tx=%lld tick=%lld player=%d x=%.3f z=%.3f moved=1"),
                Tx,Tick,PS->GetPlayerId(),X,P->GetActorLocation().Z);
            StepAutoPhase=17;return;
        }
        return;
    }
    if(!W->J1Interactive()){Fail(TEXT("world_not_interactive"));return;}
    // Diagnostic camera only after the actual terrain pixel/owner gate.
    // Keep the original orthographic orientation, input mapping and game state.
    if(MP&&bTemporal&&StepAutoPhase>=2&&StepAutoPhase<=9&&!bStepTemporalPeerArrived){
        const int32 Route=(StepAutoPhase%2)?StepAutoPhase:StepAutoPhase-1;
        const double PeerTarget=bMPClient?
            ((Route==3||Route==7)?-1100.:-550.):
            ((Route==3||Route==7)?1100.:-350.);
        for(const auto& State:GS->PlayerArray){
            const auto* Peer=State?State->GetPawn():nullptr;
            if(Peer&&Peer!=P&&FMath::Abs(Peer->GetActorLocation().X-PeerTarget)<100.){
                bStepTemporalPeerArrived=true;
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_TEMPORAL_PEER_ARRIVED route=%d phase=%d peer_x=%.3f"),Route,StepAutoPhase,Peer->GetActorLocation().X);
                break;
            }
        }
    }
    if(bTemporal&&bMPClient&&StepAutoPhase>=2){
        for(const auto& State:GS->PlayerArray){
            const auto* Peer=State?State->GetPawn():nullptr;
            if(!Peer||Peer==P||Peer->GetLocalRole()!=ROLE_SimulatedProxy)continue;
            const double PeerX=Peer->GetActorLocation().X;
            if(((StepTemporalPeerRoute==3||StepTemporalPeerRoute==7)&&PeerX<-1050.)||
               (StepTemporalPeerRoute==5&&PeerX>-600.)){
                StepTemporalPeerRoute+=2;StepTemporalRemoteCount=0;
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_TEMPORAL_PEER_ROUTE next=%d x=%.3f"),StepTemporalPeerRoute,PeerX);
            }
            break;
        }
    }
    double CaptureX=X;
    APawn* CapturePawn=P;
    bool bWatchRemote=false;
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseCloseup")))
    {
        auto* Camera=Cast<ACameraActor>(GetViewTarget());
        auto* C=Camera?Camera->GetCameraComponent():nullptr;
        if(!Camera||!C||!Camera->ActorHasTag(TEXT("PWGv3FixtureCamera"))){Fail(TEXT("closeup_camera_missing"));return;}
        const FVector Old=Camera->GetActorLocation();
        const bool bFirst=C->OrthoWidth>601.f;
        // The cooked game cannot use editor-only unlit debug shaders.
        // Illuminate the actual character in the normal Lit viewport,
        // with a local transient fill light after the Tx1 pixel gate.
        if(MP&&bFirst&&GEngine&&GEngine->GameViewport)
        {
            GEngine->GameViewport->SetViewMode(VMI_Unlit);
            if(GEngine->GameViewport->EngineShowFlags.Lighting)
            {
                auto* Fill=NewObject<UDirectionalLightComponent>(Camera,NAME_None,RF_Transient);
                if(!Fill){Fail(TEXT("closeup_light_create"));return;}
                Camera->AddInstanceComponent(Fill);Fill->SetIsReplicated(false);
                Fill->SetupAttachment(Camera->GetRootComponent());
                Fill->SetMobility(EComponentMobility::Movable);
                Fill->SetCastShadows(false);Fill->SetIntensity(3.f);
                Fill->SetLightColor(FLinearColor::White);
                Fill->RegisterComponent();
                Fill->SetWorldRotation(FRotator(-25,-90,0));
                if(!Fill->IsRegistered()){Fail(TEXT("closeup_light_register"));return;}
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_CLOSEUP_LIT_FILL intensity=3 lighting=1"));
            }
        }
        APawn* Watched=P;
        if(bMPClient&&(bTemporal?
           ((StepTemporalPeerRoute==3||StepTemporalPeerRoute==7)&&StepTemporalRemoteCount<8):
           (StepAutoPhase==3||StepAutoPhase==7))){
            for(const auto& State:GS->PlayerArray){
                auto* Peer=State?State->GetPawn():nullptr;
                if(!Peer||Peer==P||Peer->GetLocalRole()!=ROLE_SimulatedProxy)continue;
                const double PeerX=Peer->GetActorLocation().X;
                const bool PeerMoving=PeerX<-610.&&PeerX>-1090.&&Peer->GetVelocity().X<-30.;
                // Balance local and remote samples instead of waiting for
                // an unavailable remote clip. Missing evidence is reported,
                // never a reason to block the actual route.
                if(!bTemporal||(PeerMoving&&(StepTemporalLocalCount>=8||StepAutoPhase%2==0||StepTemporalRemoteCount<=StepTemporalLocalCount))){
                    Watched=Peer;bWatchRemote=true;
                }
                break;
            }
        }
        // Keep the intended subject on the viewport until the actual
        // screenshot processed callback; no cross-subject attribution.
        if(bTemporal&&!StepTemporalPending.IsEmpty()&&StepTemporalSubject.IsValid()){
            Watched=StepTemporalSubject.Get();bWatchRemote=Watched!=P;
        }
        CapturePawn=Watched;CaptureX=Watched->GetActorLocation().X;
        C->SetOrthoWidth(600.f);
        Camera->SetActorLocation(FVector(CaptureX,Old.Y,Watched->GetActorLocation().Z+20.),false);
        if(bFirst)UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_AUTO_CLOSEUP width=600 phase=%d x=%.3f"),StepAutoPhase,CaptureX);
    }
    const bool bIdle=StepAutoPhase%2==0;
    const bool bLeft=Left();
    const bool bValleyProbe=!MP&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060FreshSlice"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060SculptedProbe"));
    const double Target=bProceduralWalk?(bLeft?-900.:-170.):
        bSeamTour?(StepAutoPhase==3?1430.:StepAutoPhase==7?2990.:2155.):
        bShapeTour?(bLeft?-1450.:(StepAutoPhase==7?2155.:1430.)):
        bUpperRoute?((StepAutoPhase==5||StepAutoPhase==9)?2155.:1430.):
        bWideRoute?(bLeft?-1450.:1430.):bValleyProbe?(bLeft?-655.:635.):
        (MP?(bMPClient?(bLeft?-350.:1100.):(bLeft?-1100.:-550.)):(bLeft?-1100.:1100.));
    // The remote route label comes from observed endpoint crossings,
    // not from the local client's phase. Sampling never changes movement.
    if(bTemporal){
        int32& Count=bWatchRemote?StepTemporalRemoteCount:StepTemporalLocalCount;
        const int32 CapturePhase=bWatchRemote?StepTemporalPeerRoute:StepAutoPhase;
        const bool InRange=bWatchRemote?((CapturePhase==3||CapturePhase==7)&&CaptureX<-610.&&CaptureX>-1050.):
            (!bIdle&&FMath::Abs(X-StepAutoStartX)>60.&&FMath::Abs(X-Target)>35.);
        const bool Moving=bWatchRemote?CapturePawn->GetVelocity().X<-30.:
            CapturePawn->GetVelocity().X*(bLeft?-1.:1.)>30.;
        if(Count<8&&InRange&&Moving&&Now>=StepTemporalNext&&
           StepTemporalPending.IsEmpty()&&!FScreenshotRequest::IsScreenshotRequested()){
            const FString Dir=FPaths::ProjectSavedDir()/TEXT("ChatGPT/StepCourseAuto");
            if(!IFileManager::Get().MakeDirectory(*Dir,true)){Fail(TEXT("temporal_directory"));return;}
            const FString Name=FString::Printf(TEXT("phase-%02d-temporal-%s-%02d.png"),CapturePhase,bWatchRemote?TEXT("remote"):TEXT("local"),Count);
            const FString File=Dir/Name;
            if(IFileManager::Get().FileExists(*File)){Fail(TEXT("temporal_existing_capture"));return;}
            StepTemporalPending=File;StepTemporalSubject=CapturePawn;
            StepTemporalPhase=CapturePhase;StepTemporalIndex=Count;StepTemporalRequestFrame=GFrameCounter;
            StepTemporalNext=Now+.08;++Count;
            FScreenshotRequest::RequestScreenshot(File,false,false,false,FIntRect(),true);
        }
    }
    if(bIdle){
        if(bStartupEvidence&&StepAutoPhase==2&&Now-StepAutoSince>.35&&!bStepAutoCaptureA)bStepAutoCaptureA=Capture(TEXT("startup-ready"));
        if(!bTemporal&&Now-StepAutoSince>.35&&!bStepAutoCaptureA)bStepAutoCaptureA=Capture(TEXT("idle"));
        if(Now-StepAutoSince<1.0||Speed>5.||((bValleyProbe||bWideRoute||bProceduralWalk)&&FMath::Abs(P->GetVelocity().Z)>2.5)) {
            if(Now-StepAutoSince>5.)Fail(TEXT("not_stopped"));
            return;
        }
        if(bValleyProbe&&StepAutoPhase>=4){
            const double Height=P->GetActorLocation().Z;
            const bool bBelow=StepAutoPhase==6||StepAutoPhase==10;
            if((bBelow&&Height>=-205.)||(!bBelow&&Height<85.)){Fail(TEXT("valley_wrong_support_height"));return;}
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_VALLEY_STOP phase=%d underground=%d x=%.3f z=%.3f"),StepAutoPhase,int32(bBelow),X,Height);
        }
        if(bProceduralWalk&&StepAutoPhase>=4){
            const double Height=P->GetActorLocation().Z;
            const bool bFar=StepAutoPhase==4;
            const bool bAtStop=bFar?(X< -850.&&X> -1220.):(X> -220.&&X< -25.);
            if(!bAtStop||Height< -100.||Height>400.){Fail(TEXT("generated_surface_support"));return;}
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_GENERATED_WALK_STOP phase=%d x=%.3f z=%.3f"),StepAutoPhase,X,Height);
            if(StepAutoPhase==6){
                StepAutoPhase=11;
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_GENERATED_WALK_RESULT complete=1 routes=2"));
                FPlatformMisc::RequestExitWithStatus(false,0,TEXT("GP060GeneratedWalk"));return;
            }
        }else if(bSeamTour&&StepAutoPhase>=4){
            const double Height=P->GetActorLocation().Z;
            const bool bNeighbor=StepAutoPhase==8;
            const bool bAtStop=StepAutoPhase==4?(X>1350.&&X<1650.&&Height>120.&&Height<310.):
                bNeighbor?(X>2950.&&X<3390.&&Height>350.&&Height<580.):
                          (X>2010.&&X<2330.&&Height>385.&&Height<570.);
            if(!bAtStop){Fail(TEXT("sector_passage_support"));return;}
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_SECTOR_LINK_STOP phase=%d adjacent=%d x=%.3f z=%.3f"),
                StepAutoPhase,int32(bNeighbor),X,Height);
        }else if(bShapeTour&&StepAutoPhase>=4){
            const double Height=P->GetActorLocation().Z;
            const bool bWest=StepAutoPhase==4||StepAutoPhase==10;
            const bool bUpper=StepAutoPhase==8;
            const bool bAtStop=bWest?(X< -1390.&&X> -2150.&&Height>115.&&Height<340.):
                bUpper?(X>2110.&&X<2410.&&Height>390.&&Height<580.):
                       (X>1380.&&X<2150.&&Height>115.&&Height<340.);
            if(!bAtStop){Fail(TEXT("shape_tour_support"));return;}
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_SHAPE_TOUR_STOP phase=%d west=%d upper=%d x=%.3f z=%.3f"),
                StepAutoPhase,int32(bWest),int32(bUpper),X,Height);
        }else if(bUpperRoute&&StepAutoPhase>=4){
            const double Height=P->GetActorLocation().Z;
            const bool bUpper=StepAutoPhase==6||StepAutoPhase==10;
            if(bUpper?(Height<390.||Height>580.||X<2110.||X>2410.):
                      (Height<120.||Height>310.||X<1270.||X>1660.)){
                Fail(TEXT("upper_gallery_support"));return;
            }
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_UPPER_STOP phase=%d upper=%d x=%.3f z=%.3f"),StepAutoPhase,int32(bUpper),X,Height);
        }else if(bWideRoute&&StepAutoPhase>=4){
            const double Height=P->GetActorLocation().Z;
            const bool bEast=StepAutoPhase==6||StepAutoPhase==10;
            if(Height<115.||Height>340.||(bEast?(X<1380.||X>2150.):(X> -1390.||X< -2150.))){
                Fail(TEXT("wide_gallery_support"));return;
            }
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_WIDE_ROUTE_STOP phase=%d east=%d x=%.3f z=%.3f"),StepAutoPhase,int32(bEast),X,Height);
        }
        if(StepAutoPhase==10){
            if(bSeamTour){
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_SECTOR_LINK_RESULT complete=1 visited_neighbor=1 returned=1 x=%.3f"),X);
            }else if(bShapeTour){
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_SHAPE_TOUR_RESULT complete=1 west=2 east_lower=1 east_upper=1 x=%.3f"),X);
            }else if(bUpperRoute){
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_UPPER_RESULT complete=1 ascents=2 returns=1 x=%.3f"),X);
            }else if(bWideRoute){
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_WIDE_ROUTE_RESULT complete=1 west=2 east=2 x=%.3f"),X);
            }else if(bValleyProbe){
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_VALLEY_RESULT complete=1 descent=2 return=1 x=%.3f"),X);
            }else{
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_AUTO_RESULT complete=1 phase=10 x=%.3f"),X);
            }
            if(bMutation){
                // Restore the original independently verified J2 projection
                // before initiating Tx2. Never narrow during a pixel gate.
                auto* Cam=Cast<ACameraActor>(GetViewTarget());
                auto* Camera=Cam?Cam->GetCameraComponent():nullptr;
                if(!Cam||!Camera||!Cam->ActorHasTag(TEXT("PWGv3FixtureCamera"))){Fail(TEXT("mutation_camera"));return;}
                Camera->SetOrthoWidth(2680.f);
                Cam->SetActorLocationAndRotation(FVector(0,2000,440),FRotator(0,-90,0));
                Phase(11);return;
            }
            StepAutoPhase=11;
            // Keep the paired session alive until the owned launcher has both terminal receipts.
            if(!MP)FPlatformMisc::RequestExitWithStatus(false,0,TEXT("GP050StepCourseAuto"));
            return;
        }
        if(MP&&bTemporal&&!bStepTemporalPeerArrived){
            // Short diagnostic rendezvous only. A peer can pass the
            // endpoint before we stop or between replicated poses. Do
            // not turn incomplete screenshot coverage into a gameplay
            // failure. Actual input readiness above is unchanged.
            if(Now-StepAutoSince<5.)return;
            UE_LOG(LogPWGv3Sandbox,Warning,TEXT("GP050_STEP_TEMPORAL_PEER_MISSING phase=%d"),StepAutoPhase);
        }
        Phase(StepAutoPhase+1);
        const bool bStartLeft=Left();
        StepAutoMoveKey=bStartLeft?EKeys::A:EKeys::D;
        bStepAutoSprintDown=StepAutoPhase>=7&&!bValleyProbe&&!bWideRoute;
        if(bStepAutoSprintDown&&!StartMapped(StepAutoSprintKey,TEXT("IA_Sprint"))){Fail(TEXT("sprint_action_injection_failed"));return;}
        if(!StartMapped(StepAutoMoveKey,TEXT("IA_Move"))){Fail(TEXT("move_action_injection_failed"));return;}
        return;
    }
    StepAutoPeakSpeed=FMath::Max(StepAutoPeakSpeed,Speed);
    if(Now-StepAutoSince>3.&&((X-StepAutoStartX)*(bLeft?-1.:1.))<20.){Fail(TEXT("no_expected_motion"));return;}
    if(Now-StepAutoSince>(bWideRoute?70.:(MP?60.:35.))){Fail(TEXT("route_timeout"));return;}
    // Captures are additional evidence; they never replace actual position.
    if(!bTemporal&&bWatchRemote){
        if(!bStepAutoCaptureA&&CaptureX<-680.)bStepAutoCaptureA=Capture(TEXT("remote-moving-a"));
        if(!bStepAutoCaptureB&&CaptureX<-980.)bStepAutoCaptureB=Capture(TEXT("remote-moving-b"));
    }else if(!bTemporal){
        if(!bStepAutoCaptureA&&((bLeft&&X<-680.)||(!bLeft&&X>-250.)))bStepAutoCaptureA=Capture(TEXT("moving-a"));
        if(!bStepAutoCaptureB&&((bLeft&&X<-980.)||(!bLeft&&X>700.)))bStepAutoCaptureB=Capture(TEXT("moving-b"));
    }
    if((bLeft&&X<=Target)||(!bLeft&&X>=Target)){
        const bool bSprint=StepAutoPhase>=7&&!bValleyProbe&&!bWideRoute;
        const double Peak=StepAutoPeakSpeed;
        StepCourseAutoRelease();
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_AUTO_ROUTE phase=%d start=%.3f end=%.3f target=%.3f peak=%.3f sprint=%d"),StepAutoPhase,StepAutoStartX,X,Target,Peak,int32(bSprint));
        if(bSprint&&Peak<=200.){Fail(TEXT("sprint_speed_not_observed"));return;}
        Phase(StepAutoPhase+1);
    }
#endif
}
void APWGv3SandboxController::TickR3PassageAuto(bool bGamePaused)
{
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32
    // Passage-only by default. A separate opt-in full R3 fixture uses one
    // normal client F10 after both stable passages, never an authority write.
    const bool Full=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050R3FullAuto"))&&
        APWGv3DynamicPlayground::R3PairLiveRequested()&&APWGv3DynamicPlayground::GP050ProductRequested();
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050R3PassageAuto"))||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))||
       !PWGv3ManualR3::Requested()||!IsLocalController()||
       (GetNetMode()!=NM_ListenServer&&GetNetMode()!=NM_Client)||
       R3AutoPhase>=(Full?9:6))return;
    const bool Client=GetNetMode()==NM_Client;
    auto* P=GetPawn().Get();
    const auto* PS=GetPlayerState<APWGv3SandboxPlayerState>();
    const auto* GS=GetWorld()?GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
    auto* W=APWGv3DynamicPlayground::Find(GetWorld());
    const double Now=FPlatformTime::Seconds();
    if(Full&&R3AutoPhase==8){
        // The native Tx5 gate (and the AP owner ACK) already opened.
        // Leave time for actual render/durable markers; request normal UE
        // shutdown, with the host surviving the client's normal close.
        if(Now-R3AutoSince>=(Client?4.:9.)){
            R3AutoPhase=9;
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_R3_AUTO_NORMAL_EXIT role=%s tx=5"),Client?TEXT("client"):TEXT("host"));
            FPlatformMisc::RequestExitWithStatus(false,0,TEXT("GP050R3FullAuto"));
        }
        return;
    }
    auto Fail=[&](const TCHAR* Why){
        StepCourseAutoRelease();R3AutoPhase=Full?9:6;
        UE_LOG(LogPWGv3Sandbox,Error,TEXT("GP050_R3_AUTO_PASSAGE complete=0 reason=%s"),Why);
        FPlatformMisc::RequestExitWithStatus(false,44,TEXT("GP050R3PassageAuto"));
    };
    const bool Ready=P&&PS&&GS&&W&&P->GetController()==this&&GS->PlayerArray.Num()==2&&
        GS->bFixtureReady&&!GS->bPersistenceEnabled&&bPilotReadyPublished&&
        bWriterObservationValid&&!bLegacyWritersActive&&PublishedReadyEpoch==GS->ReadyEpoch&&
        ObservedWriterPawnEpoch==PS->PawnEpoch&&ObservedWriterReadyEpoch==GS->ReadyEpoch&&
        !bPanelOpen&&!IsMoveInputIgnored()&&!bGamePaused&&CanRunController(GetWorld());
    if(!Ready){
        if(Full&&R3AutoPhase>=6){
            if(Now-R3AutoSince>90.)Fail(TEXT("full_r3_readiness_timeout"));
        }else if(R3AutoPhase>=2)Fail(TEXT("owner_or_readiness_changed"));
        return;
    }
    const auto Pos=P->GetActorLocation();
    const auto Vel=P->GetVelocity();
    auto Walking=[](const APawn* Subject){
        const auto* M=Subject?Subject->FindComponentByClass<UCharacterMoverComponent>():nullptr;
        return M&&M->GetMovementModeName()==TEXT("Walking");
    };
    auto Lower=[&](const APawn* Subject){
        return Subject&&Walking(Subject)&&Subject->GetActorLocation().Z<-250.&&
            FMath::Abs(Subject->GetVelocity().Z)<2.5;
    };
    const APawn* Peer=nullptr;
    for(const APlayerState* State:GS->PlayerArray)if(State&&State->GetPawn()!=P)Peer=State->GetPawn();
    auto Phase=[&](int32 Next){
        R3AutoPhase=Next;R3AutoSince=Now;R3AutoStableSince=0.;
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_R3_AUTO_PHASE phase=%d player=%d x=%.3f z=%.3f"),Next,PS->GetPlayerId(),Pos.X,Pos.Z);
    };
    auto Move=[&](FKey Key){
        if(Key==StepAutoMoveKey)return true;
        StepCourseAutoRelease();
        if(!Key.IsValid())return true;
        auto* Sub=GetLocalPlayer()?GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>():nullptr;
        const auto* IMC=FindObject<UInputMappingContext>(nullptr,TEXT("/Game/Input/IMC_Sandbox.IMC_Sandbox"));
        if(!Sub||!IMC||!Sub->HasMappingContext(IMC))return false;
        const FEnhancedActionKeyMapping* Chosen=nullptr;
        for(const auto& Mapping:IMC->GetMappings()){
            if(!Mapping.Action||Mapping.Key!=Key||Mapping.Action->GetFName()!=TEXT("IA_Move"))continue;
            if(Chosen)return false;Chosen=&Mapping;
        }
        if(!Chosen)return false;
        TArray<UInputModifier*> Mods;TArray<UInputTrigger*> Triggers;
        for(const auto& M:Chosen->Modifiers)if(M)Mods.Add(M.Get());
        for(const auto& T:Chosen->Triggers)if(T)Triggers.Add(T.Get());
        Sub->StartContinuousInputInjectionForAction(Chosen->Action,FInputActionValue(Chosen->Action->ValueType,FVector(.5,0,0)),Mods,Triggers);
        StepAutoMoveKey=Key;
        return true;
    };
    if(R3AutoPhase==0){
        R3AutoPawnEpoch=PS->PawnEpoch;Phase(1);
        if(!Client){
            if(W->J1Interactive()){Fail(TEXT("unexpected_prior_activation"));return;}
            InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F9,IE_Pressed,1.f));
            InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F9,IE_Released,0.f));
        }
        return;
    }
    if(PS->PawnEpoch!=R3AutoPawnEpoch){Fail(TEXT("pawn_changed"));return;}
    int64 Tx=0,Tick=0;
    const bool Live=W->J3RemovalStamp(Tx,Tick)&&W->J1Interactive();
    if(Full&&R3AutoPhase>=6){
        if(Now-R3AutoSince>90.){Fail(TEXT("full_r3_successor_timeout"));return;}
        if(R3AutoPhase==6&&Client){
            if(!Live||Tx!=4||J3Nonce!=0){R3AutoStableSince=0.;return;}
            const bool Stable=Lower(P)&&Lower(Peer)&&Pos.X<-150.&&
                Peer->GetActorLocation().X>=100.&&Peer->GetActorLocation().X<=150.&&
                FMath::Abs(Vel.X)<.5&&FMath::Abs(Vel.Z)<.5&&
                FMath::Abs(Peer->GetVelocity().X)<.5&&FMath::Abs(Peer->GetVelocity().Z)<.5;
            if(!Stable){R3AutoStableSince=0.;return;}
            if(R3AutoStableSince==0.)R3AutoStableSince=Now;
            // Host phase5 already requires two stable seconds. Allow the
            // independent pre-mutation collector to observe both landings.
            if(Now-R3AutoStableSince<7.)return;
            bR3AutoToolAck=false;Phase(7);
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_R3_AUTO_SUCCESSOR_INPUT tx=%lld tick=%lld player=%d"),Tx,Tick,PS->GetPlayerId());
            InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F10,IE_Pressed,1.f));
            InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F10,IE_Released,0.f));
            return;
        }
        if(Live&&Tx==5&&((Client&&R3AutoPhase==7&&bR3AutoToolAck)||(!Client&&R3AutoPhase==6))){
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_R3_AUTO_SUCCESSOR_OBSERVED tx=5 role=%s ack=%d"),Client?TEXT("client"):TEXT("host"),int32(bR3AutoToolAck));
            Phase(8);
        }
        return;
    }
    if(R3AutoPhase==1){
        if(Now-R3AutoSince>300.){Fail(TEXT("live_pair_timeout"));return;}
        if(!Live)return;
        if(Tx!=4){Fail(TEXT("not_original_tx4"));return;}
        // Actual archived trial crossed client first, then host. Keep
        // host clear of the narrow aperture until the peer has landed.
        if(Client){
            // Preserve a genuine stationary live pair before the first
            // input, so independent CP37 identity samples can agree.
            const bool Settled=Walking(P)&&Peer&&Walking(Peer)&&
                Pos.Z>115.&&Peer->GetActorLocation().Z>115.&&
                FMath::Abs(Vel.X)<.5&&FMath::Abs(Vel.Z)<.5&&
                FMath::Abs(Peer->GetVelocity().X)<.5&&FMath::Abs(Peer->GetVelocity().Z)<.5;
            if(!Settled){R3AutoStableSince=0.;return;}
            if(R3AutoStableSince==0.)R3AutoStableSince=Now;
            if(Now-R3AutoStableSince>=5.)Phase(2);
        }else if(Lower(Peer)&&Peer->GetActorLocation().X<-100.)Phase(2);
        return;
    }
    if(!Live||Tx!=4){Fail(TEXT("live_tx4_changed"));return;}
    if(Now-R3AutoSince>60.){Fail(TEXT("passage_timeout"));return;}
    if(R3AutoPhase==2){
        // CP195 still entered the fall with vx=107..254 cm/s and the
        // host clipped the right lip. First brake on the intact slab,
        // then approach the aperture at a bounded horizontal speed.
        // Ordinary IA_Move only; no solver/pose/geometry changes.
        if(Pos.Z<115.8&&!Walking(P)){Phase(3);}
        else{
            const double PredictedStop=Pos.X+Vel.X*FMath::Abs(Vel.X)/1000.;
            FKey Key;
            if(Vel.X>75.)Key=EKeys::A;
            else if(Vel.X<45.)Key=EKeys::D;
            if(GFrameCounter%10==0)
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_R3_AUTO_APPROACH_BRAKE x=%.3f z=%.3f vx=%.3f predicted=%.3f direction=%d"),
                    Pos.X,Pos.Z,Vel.X,PredictedStop,Key==EKeys::D?1:Key==EKeys::A?-1:0);
            if(!Move(Key))Fail(TEXT("native_approach_input"));
            return;
        }
    }
    if(R3AutoPhase==3){
        if(Lower(P)){StepCourseAutoRelease();Phase(4);return;}
        if(Walking(P)&&Pos.Z>=100.){StepCourseAutoRelease();Phase(2);return;}
        // The archived aperture is [-60,20], center -20 cm. CP189
        // released input while carrying leftward velocity, touching -30.
        // Steer only via the same Enhanced Input action during the descent.
        // No pose, gravity, collision, native authority or proof changes.
        FKey Key;
        if(Pos.Z>-80.){
            // Actual CP195 airborne braking was about 120 cm/s^2.
            // Predict the stop using that observed scale, not ground
            // deceleration or a fixed quarter-second lookahead.
            const double PredictedX=Pos.X+Vel.X*FMath::Abs(Vel.X)/240.;
            if(PredictedX<-22.)Key=EKeys::D;
            else if(PredictedX>-18.)Key=EKeys::A;
            if(GFrameCounter%10==0)
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_R3_AUTO_AIR_STEER x=%.3f z=%.3f vx=%.3f predicted=%.3f direction=%d"),
                    Pos.X,Pos.Z,Vel.X,PredictedX,Key==EKeys::D?1:Key==EKeys::A?-1:0);
        }
        if(!Move(Key))Fail(TEXT("native_descent_input"));
        return;
    }
    if(R3AutoPhase==4){
        if(!Lower(P)){Fail(TEXT("lower_ground_lost"));return;}
        if(Client){
            if(Pos.X>-150.){if(!Move(EKeys::A))Fail(TEXT("native_clearance_input"));return;}
            StepCourseAutoRelease();Phase(5);return;
        }
        // CP191 actually coasted from x102 at vx345 to the slope at x214.
        // On the unchanged flat lower slab, x100..150 was observed at
        // z=-484.007. Brake early using only the ordinary movement action.
        // The stopping-distance estimate is controller guidance, not a
        // physics change or evidence of an actual stop.
        if(Pos.X>=100.&&Pos.X<=150.&&FMath::Abs(Vel.X)<.5){
            StepCourseAutoRelease();Phase(5);return;
        }
        const double PredictedStop=Pos.X+Vel.X*FMath::Abs(Vel.X)/1000.;
        FKey Key;
        if(PredictedStop<118.)Key=EKeys::D;
        else if(PredictedStop>132.)Key=EKeys::A;
        if(GFrameCounter%10==0)
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_R3_AUTO_LAND_BRAKE x=%.3f z=%.3f vx=%.3f predicted=%.3f direction=%d"),
                Pos.X,Pos.Z,Vel.X,PredictedStop,Key==EKeys::D?1:Key==EKeys::A?-1:0);
        if(!Move(Key))Fail(TEXT("native_clearance_input"));
        return;
    }
    if(R3AutoPhase==5){
        if(!Client&&(Pos.X<100.||Pos.X>150.||FMath::Abs(Vel.X)>=.5)){
            R3AutoStableSince=0.;Phase(4);return;
        }
        if(!Lower(P)||FMath::Abs(Vel.X)>=.5||FMath::Abs(Vel.Z)>=.5){R3AutoStableSince=0.;return;}
        if(R3AutoStableSince==0.)R3AutoStableSince=Now;
        if(Now-R3AutoStableSince<2.)return;
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_R3_AUTO_PASSAGE complete=1 player=%d x=%.3f z=%.3f tx=%lld tick=%lld"),PS->GetPlayerId(),Pos.X,Pos.Z,Tx,Tick);
        Phase(6); // Native landing witness only; CP37 observer must validate crossing.
    }
#endif
}
void APWGv3SandboxController::TickGP060ClimbSmoke(bool bGamePaused)
{
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    static const bool Requested=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060ClimbSmoke"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060IntegratedTerrain"))&&
        FParse::Param(FCommandLine::Get(),TEXT("SirrohDeveloperNoSave"))&&
        !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060ManualCave"))&&
        !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050Product"));
    // Either authentic participant may drive from the forward seed seat.
    // Host-only comparison separates the terrain query from AP input delivery.
    static const bool HostProbe=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060ClimbHost"));
    static const bool CatchOnly=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060CatchOnly"));
    static const bool EarlyBrake=CatchOnly&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060CatchEarly"));
    if(!Requested||HasAuthority()!=HostProbe||!IsLocalController()||
       GetNetMode()!=(HostProbe?NM_ListenServer:NM_Client)||GP060ClimbPhase==3)return;
    auto Key=[&](FKey K,bool Down){InputKey(FInputKeyEventArgs::CreateSimulated(K,Down?IE_Pressed:IE_Released,Down?1.f:0.f));};
    auto Move=[&](FKey K){
        if(K==GP060ClimbMove)return;
        auto* Sub=GetLocalPlayer()?GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>():nullptr;
        const auto* IMC=FindObject<UInputMappingContext>(nullptr,TEXT("/Game/Input/IMC_Sandbox.IMC_Sandbox"));
        if(!Sub||!IMC||!Sub->HasMappingContext(IMC))return;
        for(const auto& Mapping:IMC->GetMappings())if(Mapping.Action&&Mapping.Action->GetFName()==TEXT("IA_Move")&&
            GP060ClimbMove.IsValid()&&Mapping.Key==GP060ClimbMove)Sub->StopContinuousInputInjectionForAction(Mapping.Action);
        GP060ClimbMove=FKey();
        if(!K.IsValid())return;
        for(const auto& Mapping:IMC->GetMappings())if(Mapping.Action&&Mapping.Action->GetFName()==TEXT("IA_Move")&&Mapping.Key==K){
            TArray<UInputModifier*> Mods;TArray<UInputTrigger*> Triggers;
            for(const auto& M:Mapping.Modifiers)if(M)Mods.Add(M.Get());
            for(const auto& T:Mapping.Triggers)if(T)Triggers.Add(T.Get());
            Sub->StartContinuousInputInjectionForAction(Mapping.Action,FInputActionValue(Mapping.Action->ValueType,FVector(1.,0,0)),Mods,Triggers);
            GP060ClimbMove=K;break;
        }
    };
    const auto* World=APWGv3DynamicPlayground::Find(GetWorld());
    const auto* Subject=GetPawn().Get();
    const double Now=FPlatformTime::Seconds();
    if(bGP060ClimbJumpDown){Key(EKeys::SpaceBar,false);bGP060ClimbJumpDown=false;}
    if(bGamePaused||!World||!Subject||bPanelOpen||IsMoveInputIgnored()||!bWriterObservationValid||
       !World->J1Interactive()||!World->NativeAstInputAdmitted(*Subject)){
        Move(FKey());return;
    }
    const auto P=Subject->GetActorLocation(),V=Subject->GetVelocity();
    if(!GP060ClimbPhase){
        if(FMath::Abs(P.X+220.)>2.||FMath::Abs(P.Z-126.)>6.)return;
        GP060ClimbStart=Now;GP060ClimbJumpAt=Now+1.5;GP060ClimbPhase=1;
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_CLIMB_SMOKE begin x=%.3f z=%.3f"),P.X,P.Z);
    }
    if(Now-GP060ClimbStart>(CatchOnly?13.:24.)||P.Z<(CatchOnly?-735.:-780.)||
       (CatchOnly&&P.X>1080.)||(GP060ClimbPhase==2&&P.X<495.&&P.Z> -116.)){
        Move(FKey());GP060ClimbPhase=3;
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_CLIMB_SMOKE end x=%.3f z=%.3f elapsed=%.3f"),P.X,P.Z,Now-GP060ClimbStart);return;
    }
    // Catch-only verification brakes sooner and never jumps off the
    // sloped wall into the ungenerated side of the loaded cave.
    const bool CatchTurn=EarlyBrake?(P.X>=512.||(P.X>480.&&P.Z< -16.)):
        (P.X>=610.||(P.X>555.&&P.Z< -35.));
    if(GP060ClimbPhase==1&&(CatchOnly?CatchTurn:(P.X>=655.||(P.X>590.&&P.Z< -130.)))){
        GP060ClimbPhase=2;GP060ClimbJumpAt=Now+.25;
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_CLIMB_SMOKE reverse x=%.3f z=%.3f"),P.X,P.Z);
    }
    Move(GP060ClimbPhase==1?EKeys::D:EKeys::A);
    if(!CatchOnly&&Now>=GP060ClimbJumpAt&&FMath::Abs(V.Z)<30.&&
       (GP060ClimbPhase==2||FMath::Abs(V.X)<55.)){
        Key(EKeys::SpaceBar,true);bGP060ClimbJumpDown=true;GP060ClimbJumpAt=Now+.95;
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_CLIMB_SMOKE jump x=%.3f z=%.3f phase=%d"),P.X,P.Z,GP060ClimbPhase);
    }
#endif
}
void APWGv3SandboxController::PreProcessInput(const float DeltaTime,const bool bGamePaused)
{
    Super::PreProcessInput(DeltaTime,bGamePaused);
    PWGv3PhysicsRuntime::PlaceIntegratedAstProducerLast(GetPawn());
    TickStepCourseAuto(bGamePaused);
    TickR3PassageAuto(bGamePaused);
    TickGP060ClimbSmoke(bGamePaused);
}
void APWGv3SandboxController::PostProcessInput(const float DeltaTime,const bool bGamePaused)
{
    Super::PostProcessInput(DeltaTime,bGamePaused);
    if(IsLocalController()&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3INTStanceTrace"))){
        const auto* P=GetPawn().Get();
        const auto* M=P?P->FindComponentByClass<UCharacterMoverComponent>():nullptr;
        const auto* EP=Cast<UEnhancedPlayerInput>(PlayerInput);
        const auto* Sub=GetLocalPlayer()?GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>():nullptr;
        const auto* IA=FindObject<UInputAction>(nullptr,TEXT("/Game/Input/IA_Crouch.IA_Crouch"));
        const auto* Inst=EP&&IA?EP->FindActionInstanceData(IA):nullptr;
        if(IsInputKeyDown(EKeys::C)||(Inst&&Inst->GetTriggerEvent()!=ETriggerEvent::None)||GFrameCounter%30==0)
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("INT_STANCE_ACTION pawn=%s engine=%llu down=%d mapped=%d instance=%d event=%d value=%.6f want=%d crouching=%d handling=%d paused=%d"),
                *GetNameSafe(P),(unsigned long long)GFrameCounter,int32(IsInputKeyDown(EKeys::C)),
                Sub&&IA?int32(Sub->QueryKeysMappedToAction(IA).Contains(EKeys::C)):-1,int32(Inst!=nullptr),
                Inst?int32(Inst->GetTriggerEvent()):-1,Inst?Inst->GetValue().GetMagnitude():0.,
                M?int32(M->GetCrouchIntent()):-1,M?int32(M->IsCrouching()):-1,
                M?int32(M->GetHandleStanceChanges()):-1,int32(bGamePaused));
    }
    if(!IsLocalController()||GetNetMode()!=NM_Client||!APWGv3DynamicPlayground::J3Requested()||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace")))return;
    const auto* PS=GetPlayerState<APWGv3SandboxPlayerState>();
    const APawn* P=GetPawn().Get();
    const auto* EP=Cast<UEnhancedPlayerInput>(PlayerInput);
    const auto* Sub=GetLocalPlayer()?GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>():nullptr;
    const auto* IA=FindObject<UInputAction>(nullptr,TEXT("/Game/Input/IA_Jump.IA_Jump"));
    const auto* Inst=EP&&IA?EP->FindActionInstanceData(IA):nullptr;
    const auto* Prop=P?FindFProperty<FBoolProperty>(P->GetClass(),FName(TEXT("Jump_JustPressed"))):nullptr;
    UE_LOG(LogPWGv3Sandbox,Display,TEXT("H03J_ACTION player=%d generation=%d engine=%llu space=%d mapping=%d instance=%d event=%d value=%.6f bp_edge=%d paused=%d"),
        PS?PS->GetPlayerId():-1,PS?PS->PawnEpoch:-1,(unsigned long long)GFrameCounter,
        int32(IsInputKeyDown(EKeys::SpaceBar)),Sub&&IA?int32(Sub->QueryKeysMappedToAction(IA).Contains(EKeys::SpaceBar)):-1,
        int32(Inst!=nullptr),Inst?int32(Inst->GetTriggerEvent()):-1,Inst?Inst->GetValue().GetMagnitude():0.,
        Prop?int32(Prop->GetPropertyValue_InContainer(P)):-1,int32(bGamePaused));
}
void APWGv3SandboxController::C2RespawnProbe()
{
    if (!HasAuthority() || !IsLocalController() || GetNetMode() != NM_Standalone ||
        !FParse::Param(FCommandLine::Get(), TEXT("PWGv3C2LifecyclePilot")) ||
        !CanRunController(GetWorld()) || !GetPawn() || bC2RespawnPending) return;
    bC2RespawnPending = true;
    APawn* RetiringPawn = GetPawn();
    UnPossess();
    RetiringPawn->Destroy();
    UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_C2_RESPAWN_PENDING"));
    FTimerHandle Handle;
    GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
    {
        bC2RespawnPending = false;
        if (!CanRunController(GetWorld()) || GetPawn()) return;
        if (auto* GM = GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>())
        {
            GM->RestartPlayer(this);
            UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_C2_RESPAWN_COMPLETE pawn=%s"), *GetNameSafe(GetPawn()));
        }
    }), 1.0f, false);
}
void APWGv3SandboxController::AttachFixtureCamera()
{
    if (!IsLocalController() || !CanRunController(GetWorld())) return;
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
static FString D2RoleReceiptKey(const APWGv3SandboxPlayerState& PS,const APWGv3SandboxGameState& GS,
                                const FString& Kind,const FString& OperationId)
{
    const auto Key=PWGv3Persistence::WriterRoleReceiptKey(
        std::string(TCHAR_TO_UTF8(*Kind)),std::string(TCHAR_TO_UTF8(*OperationId)),
        std::string(TCHAR_TO_UTF8(*PS.ConnectionId.ToLower())),
        std::string(TCHAR_TO_UTF8(*GS.WorldId.ToLower())),
        std::string(TCHAR_TO_UTF8(*GS.SessionId.ToLower())),PS.PawnEpoch,GS.ReadyEpoch);
    return FString(UTF8_TO_TCHAR(Key.c_str()));
}
// Private supervisor attestation of actual scoped writer evidence. No automatic
// full-ready from CLI flags, no production approval, no network/Blueprint entry.
// The supervisor must observe the native physical probe, DEC-015 suppression,
// role isolation, known legacy writer absence, protected hashes and exact paths.
void APWGv3SandboxController::PollD2WriterObservation(const APWGv3SandboxPlayerState& PS,
    const APWGv3SandboxGameState& GS)
{
    if (!FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2WriterPilot")) ||
        !IsLocalController() || !CanRunController(GetWorld()) || !GS.bFixtureReady ||
        PS.PawnEpoch<=0 || LegacyActors(GetWorld())!=0) return;
    const double Now=FPlatformTime::Seconds();
    if(Now<NextWriterPoll)return;
    NextWriterPoll=Now+.25;
    const bool bRoleEvidence=FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2RoleEvidence"));
    // Time only a receipt that was actually replicated by the server, not a
    // supervisor's timestamp or the old replicated status string.
    if(bRoleEvidence&&GetNetMode()==NM_Client&&!PS.D2RoleDeniedReceipt.IsEmpty()&&
       !SeenRoleDenials.Contains(PS.D2RoleDeniedReceipt)&&SeenRoleDenials.Num()<64)
        SeenRoleDenials.Add(PS.D2RoleDeniedReceipt,Now);
    const FString Saved=Canonical(FPaths::ProjectSavedDir());
    const FString RoleRoot=FPaths::GetPath(Saved);
    const FString Dir=RoleRoot/TEXT("d2-private");
    const FString File=Dir/TEXT("writer-observation.json");
    auto& FM=IFileManager::Get();
    const int64 Size=FM.FileSize(*File);
    if(Size<=0||Size>8192||!NoReparse(File)||!IsInsideRole(File,RoleRoot))return;
    FString Text;
    if(!FFileHelper::LoadFileToString(Text,*File))return;
    TSharedPtr<FJsonObject> J;
    if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),J)||!J.IsValid())return;
    double Version=0,Pid=0,PawnEpoch=0,ReadyEpoch=0;
    FString ProcessRole,Run,Nonce,Connection,Scope,Commit,Build;
    bool LegacyActive=true;
    const TArray<TSharedPtr<FJsonValue>>* Paths=nullptr;
    if(!J->TryGetNumberField(TEXT("version"),Version)||Version!=(bRoleEvidence?2:1) ||
       !J->TryGetNumberField(TEXT("pid"),Pid)||Pid!=FPlatformProcess::GetCurrentProcessId() ||
       !J->TryGetNumberField(TEXT("pawn_epoch"),PawnEpoch)||PawnEpoch!=PS.PawnEpoch ||
       !J->TryGetNumberField(TEXT("ready_epoch"),ReadyEpoch)||ReadyEpoch!=GS.ReadyEpoch ||
       !J->TryGetStringField(TEXT("role"),ProcessRole)||ProcessRole!=Arg(TEXT("PWGv3Role=")) ||
       !J->TryGetStringField(TEXT("run_id"),Run)||Run!=Arg(TEXT("PWGv3Run=")) ||
       !J->TryGetStringField(TEXT("nonce"),Nonce)||Nonce!=Arg(TEXT("PWGv3Nonce=")) ||
       !J->TryGetStringField(TEXT("commit"),Commit)||Commit!=Arg(TEXT("PWGv3Commit=")) ||
       !J->TryGetStringField(TEXT("build_id"),Build)||Build!=Arg(TEXT("PWGv3Build=")) ||
       !J->TryGetStringField(TEXT("connection_id"),Connection)||Connection!=PS.ConnectionId ||
       !J->TryGetStringField(TEXT("scope"),Scope)||Scope!=(bRoleEvidence?TEXT("D2_role_writers_observed"):TEXT("D2_known_writers_observed")) ||
       !J->TryGetBoolField(TEXT("legacy_writers_active"),LegacyActive) ||
       !J->TryGetArrayField(TEXT("writer_paths"),Paths)||!Paths||Paths->Num()<1||Paths->Num()>2)return;
    // Consume this exact observation before applying; stale epoch cannot be reused.
    if(!FM.Delete(*File,false,false,true))return;
    const FString SaveGames=Canonical(Saved/TEXT("SaveGames"));
    TArray<FString> LegacySlots;
    FM.FindFilesRecursive(LegacySlots,*SaveGames,TEXT("*.sav"),true,false);
    if(!LegacySlots.IsEmpty())LegacyActive=true;
    TArray<FString> Observed;
    const FString WorldDir=Canonical(Saved/TEXT("PWGv3Persistence/v1")/GS.WorldId);
    for(const auto& V:*Paths) {
        FString Path;
        if(!V.IsValid()||!V->TryGetString(Path))return;
        Path=Canonical(Path);
        if(!IsInsideRole(Path,RoleRoot))return;
        if(Path.Equals(SaveGames,ESearchCase::IgnoreCase)) {
            if(!FM.DirectoryExists(*Path))return;
        } else {
            // Only a committed D snapshot for the actually active world, never
            // an arbitrary file or a pending generation, and never a client.
            const FString Name=FPaths::GetCleanFilename(Path);
            if(ProcessRole==TEXT("client") || !GS.bPersistenceEnabled ||
                !PWGv3Persistence::ValidId(std::string(TCHAR_TO_UTF8(*GS.WorldId))) ||
                !FPaths::GetPath(Path).Equals(WorldDir,ESearchCase::IgnoreCase) ||
                !Name.StartsWith(TEXT("snapshot-"))||!Name.EndsWith(TEXT(".pwg")) ||
                FM.FileSize(*Path)<=0)return;
            const FString Gen=Name.Mid(9,Name.Len()-13);
            if(Gen.IsEmpty()||!Gen.IsNumeric()||FCString::Atoi(*Gen)<1||FCString::Atoi(*Gen)>9999)return;
        }
        Observed.AddUnique(Path);
    }
    if(!Observed.Contains(SaveGames))return;
    if(ProcessRole==TEXT("client")&&FM.DirectoryExists(*(Saved/TEXT("PWGv3Persistence"))))LegacyActive=true;
    if(bRoleEvidence)
    {
        // V2 retains the independent supervisor contract (actual suppression,
        // protected hashes and verified scope), and additionally requires the
        // live native, current-fixture role witness. No v1 downgrade in opt-in.
        FString Kind,OperationId,World,Session;
        if(LegacyActive||!GS.bPersistenceEnabled||PS.PersistentPlayerId.IsEmpty()||
           !J->TryGetStringField(TEXT("role_evidence_kind"),Kind)||
           !J->TryGetStringField(TEXT("role_operation_id"),OperationId)||
           !J->TryGetStringField(TEXT("world_id"),World)||World!=GS.WorldId||
           !J->TryGetStringField(TEXT("session_id"),Session)||Session!=GS.SessionId)return;
        const FString Key=D2RoleReceiptKey(PS,GS,Kind,OperationId);
        if(Key.IsEmpty())return;
        if(ProcessRole==TEXT("host"))
        {
            if(Kind!=TEXT("host_save")||!HasAuthority()||GetNetMode()!=NM_ListenServer||Observed.Num()!=2)return;
            const FString Snapshot=Observed[0]==SaveGames?Observed[1]:Observed[0];
            auto* GM=GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
            auto* Panel=GM?GM->GetPanelService():nullptr;
            if(!Panel||!Panel->ConsumeRoleSaveEvidence(*this,OperationId,Snapshot))return;
        }
        else if(ProcessRole==TEXT("client"))
        {
            const double* FirstSeen=SeenRoleDenials.Find(Key);
            if(Kind!=TEXT("client_denied")||GetNetMode()!=NM_Client||HasAuthority()||
               Observed.Num()!=1||PS.PersistenceRequestStatus!=TEXT("DENIED")||
               PS.D2RoleDeniedReceipt!=Key||!FirstSeen||
               !PWGv3Persistence::WriterReceiptFresh(*FirstSeen,Now)||ConsumedRoleDenials.Contains(Key)||
               ConsumedRoleDenials.Num()>=64)return;
            ConsumedRoleDenials.Add(Key);
        }
        else return;
    }
    TGuardValue<bool> RoleAdmission(bAcceptingRoleWriterEvidence,bRoleEvidence);
    const bool Accepted=RecordWriterObservation(LegacyActive,Observed);
    if(Accepted) {
        ObservedWriterPawnEpoch=PS.PawnEpoch;ObservedWriterReadyEpoch=GS.ReadyEpoch;
    }
    UE_LOG(LogPWGv3Sandbox,Display,TEXT("D2_WRITER_OBSERVATION accepted=%d legacy_active=%d paths=%d pawn_epoch=%d ready_epoch=%d"),
        Accepted,LegacyActive,Observed.Num(),PS.PawnEpoch,GS.ReadyEpoch);
}

void APWGv3SandboxController::Tick(float DeltaSeconds)
{
    // Repair a direct native write, if any, before PlayerInput for this frame.
    if (IsLocalController() && !GetControlRotation().Equals(FRotator(0,-90,0),0.05f) &&
        !IsLegacyDiagnostic() && CanRunController(GetWorld()))
        SetControlRotation(FRotator(0,-90,0));
    Super::Tick(DeltaSeconds);
    if (!IsLocalController() || IsLegacyDiagnostic()) return;
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32
    static const bool bGP060ManualCave=
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060ManualCave"))&&
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060Guided128"))&&
        FParse::Param(FCommandLine::Get(),TEXT("SirrohDeveloperNoSave"))&&
        (!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseAuto"))||
         FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060ManualReadyOnly")));
    // Same opt-in player test controls for the native paired world. Reuse
    // the existing fixture camera after verified publication, not a new
    // scene, and keep the default network/standalone flows untouched.
    static const bool bGP060PairedManual=[](){
        const auto Recipe=PWGv3J3UE::LocalIntegratedTerrainSeed();
        return Recipe&&*Recipe&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060ManualCave"))&&
            FParse::Param(FCommandLine::Get(),TEXT("SirrohDeveloperNoSave"))&&
            !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseAuto"));
    }();
    if((bGP060ManualCave&&HasAuthority()&&GetNetMode()==NM_Standalone)||
       (bGP060PairedManual&&(GetNetMode()==NM_ListenServer||GetNetMode()==NM_Client))){
        if(WasInputKeyJustPressed(EKeys::Escape)){
            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_MANUAL_EXIT escape=1"));
            FPlatformMisc::RequestExit(false,TEXT("GP060ManualCave"));return;
        }
        const auto* World=APWGv3DynamicPlayground::Find(GetWorld());
        const APawn* ManualPawn=GetPawn();
        auto* Camera=Cast<ACameraActor>(GetViewTarget());
        if(World&&World->J1Interactive()&&ManualPawn&&Camera&&Camera->ActorHasTag(TEXT("PWGv3FixtureCamera"))){
            const auto P=ManualPawn->GetActorLocation();
            const auto C=Camera->GetActorLocation();
            // The test changes camera only, after the canonical viewport gate.
            Camera->SetActorLocation(FVector(P.X,C.Y,P.Z+70.),false);
            if(!Camera->ActorHasTag(TEXT("GP060ManualCameraReady"))){
                Camera->Tags.Add(TEXT("GP060ManualCameraReady"));
                UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_MANUAL_READY x=%.2f z=%.2f player_input_only=1"),P.X,P.Z);
            }
        }
    }
#endif
    if(APWGv3DynamicPlayground::R3PairRequested()&&!HasAuthority()&&GetNetMode()==NM_Client&&
       CanRunController(GetWorld())&&J3PendingR3Offer.IsSet()&&!bJ3R3AdmissionAccepted){
        if(auto* P=APWGv3DynamicPlayground::Find(GetWorld());P&&P->AcceptJ3R3Offer(*this,J3PendingR3Offer.GetValue())){
            bJ3R3AdmissionAccepted=true;ServerJ3R3Ready(J3PendingR3Offer.GetValue());
        }
    }
    if(!APWGv3DynamicPlayground::R3PairRequested()&&APWGv3DynamicPlayground::J3Requested()&&!HasAuthority()&&GetNetMode()==NM_Client&&
       CanRunController(GetWorld())&&J3PendingAdmission.IsSet()&&!bJ3AdmissionAccepted){
        if(auto* P=APWGv3DynamicPlayground::Find(GetWorld());P&&P->AcceptJ3Admission(*this,J3PendingAdmission.GetValue(),J3PendingTraversalProtocol,J3PendingProductOffer.IsSet()?&J3PendingProductOffer.GetValue():nullptr)){
            bJ3AdmissionAccepted=true;
            if(J3PendingProductOffer.IsSet())ServerJ3ProductReady(J3PendingAdmission.GetValue().Epoch,J3PendingTraversalProtocol,J3PendingProductOffer.GetValue());
            else if(J3PendingTraversalProtocol)ServerJ3TraversalReady(J3PendingAdmission.GetValue().Epoch,J3PendingTraversalProtocol);
            else ServerJ3Ready(J3PendingAdmission.GetValue().Epoch);
        }
    }
    if(APWGv3DynamicPlayground::J3AttachedRequested()&&!HasAuthority()&&GetNetMode()==NM_Client&&
       CanRunController(GetWorld())&&J3PendingAttached.IsSet()&&!bJ3AdmissionAccepted){
        if(auto* P=APWGv3DynamicPlayground::Find(GetWorld());P&&P->AcceptJ3AttachedAdmission(*this,J3PendingAttached.GetValue())){
            bJ3AdmissionAccepted=true;
            if(P->J3ResetBlocked())ServerJ3ResetReady(J3PendingAttached.GetValue(),P->J3ResetId);
            else ServerJ3AttachedReady(J3PendingAttached.GetValue());
        }
    }
    // E1: observe every active capture frame; revalidate the isolation gate at each request poll.
    if (PWGv3E::ShouldTick())
    {
        const auto* EGS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
        const auto* EPS=GetPlayerState<APWGv3SandboxPlayerState>();
        const bool bEReady=EGS&&EPS&&EGS->bFixtureReady&&GetPawn()&&GetPawn()->GetController()==this&&
            !GetPawn()->IsActorBeingDestroyed()&&!IsMoveInputIgnored()&&!bPanelOpen&&bWriterObservationValid&&
            !bLegacyWritersActive&&PublishedReadyEpoch==EGS->ReadyEpoch&&ObservedWriterPawnEpoch==EPS->PawnEpoch&&
            ObservedWriterReadyEpoch==EGS->ReadyEpoch;
        PWGv3E::Tick(this,bPanelOpen?TEXT("menu"):(bEReady?TEXT("gameplay"):TEXT("loading")),bEReady,[this](){return CanRunController(GetWorld());});
    }
    const double Now = FPlatformTime::Seconds();
    if (Now < NextSampleTime) return;
    NextSampleTime = FMath::Max(NextSampleTime + 0.075, Now + 0.001);
    if (!CanRunController(GetWorld()))
    {
        InvalidateReadiness(TEXT("gate_closed"), true);
        return;
    }
    RefreshSandboxPanel();
    BridgeDir = Canonical(Arg(TEXT("PWGv3Evidence=")));
    APawn* P = GetPawn();
    auto* PS = GetPlayerState<APWGv3SandboxPlayerState>();
    auto* M = P ? P->FindComponentByClass<UCharacterMoverComponent>() : nullptr;
    auto* C = P ? P->FindComponentByClass<UCapsuleComponent>() : nullptr;
    auto* Sub = GetLocalPlayer() ? GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    const auto* IMC1 = FindObject<UInputMappingContext>(nullptr, TEXT("/Game/Input/IMC_Sandbox.IMC_Sandbox"));
    const auto* IMC2 = FindObject<UInputMappingContext>(nullptr, TEXT("/AST_StateManager/Inputs/IMC_AST.IMC_AST"));
    const bool bMappings = Sub && IMC1 && IMC2 && Sub->HasMappingContext(IMC1) && Sub->HasMappingContext(IMC2);
    // On the client pawn and replicated epoch may arrive in different frames.
    // Do not publish a new pawn as the previous ready epoch.
    if (P && PS && bAwaitingPawnEpoch && PS->PawnEpoch > LastReadyPawnEpoch)
        bAwaitingPawnEpoch = false;
    const bool bPossessed = P && P->GetController() == this && PS &&
        !PS->ConnectionId.IsEmpty() && PS->PawnEpoch > 0 && !bAwaitingPawnEpoch;
    // Pawn input component is not an actor component in all BP lifecycle paths:
    // use actual Pawn InputComponent rather than merely the controller's bindings.
    const auto* EI = P ? Cast<UEnhancedInputComponent>(P->InputComponent) : nullptr;
    TArray<TSharedPtr<FJsonValue>> BoundActions;
    if (EI)
        for (const auto& Binding : EI->GetActionEventBindings())
            if (Binding && Binding->GetAction())
                BoundActions.Add(MakeShared<FJsonValueString>(Binding->GetAction()->GetPathName()));
    const bool bEnabled = bPossessed && bMappings && EI && !BoundActions.IsEmpty() &&
        !IsMoveInputIgnored() && !bPanelOpen && !P->IsActorBeingDestroyed();
    const auto* GS = GetWorld()->GetGameState<APWGv3SandboxGameState>();
    // Real client-originated negative probe; no identity, file, path or slot payload.
    if (GetNetMode()==NM_Client && !bD2SaveProbeSent && bEnabled && GS && GS->bFixtureReady &&
        PS && !PS->PersistentPlayerId.IsEmpty() && FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2DenyPilot")))
    {
        bD2SaveProbeSent=true;
        ServerD2SaveDenialProbe();
    }
    const bool bProbe = GetNetMode() == NM_Client ? bClientProbe :
        (GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>() && GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>()->IsGateOpen());
    if(bWriterObservationValid && GS && PS && FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2WriterPilot")) &&
        (!GS->bFixtureReady||ObservedWriterPawnEpoch!=PS->PawnEpoch||ObservedWriterReadyEpoch!=GS->ReadyEpoch))
    {
        bWriterObservationValid=false;bLegacyWritersActive=true;ObservedWriterPaths.Reset();
        InvalidateReadiness(TEXT("writer_epoch_changed"),false);
    }
    if(bEnabled&&bProbe&&M&&C&&GS&&PS&&GS->bFixtureReady)
    {
        const bool bManualStepCourse=PWGv3ManualR3::StepCourseRequested();
        const bool bIntegratedTerrain=PWGv3ManualR3::IntegratedTerrainRequested();
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ManualR3"))||bManualStepCourse||bIntegratedTerrain)
        {
            // Real same-epoch save/load/delete in the isolated native process.
            // No private command, external assertion or permission modification.
            const FString ManualRole=Arg(TEXT("PWGv3Role="));
            const bool bManualR3=PWGv3ManualR3::Requested()&&GS->PlayerArray.Num()==2&&
                ((ManualRole==TEXT("host")&&HasAuthority()&&GetNetMode()==NM_ListenServer)||
                 (ManualRole==TEXT("client")&&!HasAuthority()&&GetNetMode()==NM_Client));
            const bool bManualSP=bManualStepCourse&&
                ((ManualRole==TEXT("standalone")&&HasAuthority()&&GetNetMode()==NM_Standalone&&GS->PlayerArray.Num()==1)||
                 (APWGv3DynamicPlayground::TraversalNPProtocolRequested()==11&&GS->PlayerArray.Num()==2&&
                  ((ManualRole==TEXT("host")&&HasAuthority()&&GetNetMode()==NM_ListenServer)||
                   (ManualRole==TEXT("client")&&!HasAuthority()&&GetNetMode()==NM_Client))));
            const bool bIntegratedPair=bIntegratedTerrain&&GS->PlayerArray.Num()==2&&
                ((ManualRole==TEXT("host")&&HasAuthority()&&GetNetMode()==NM_ListenServer)||
                 (ManualRole==TEXT("client")&&!HasAuthority()&&GetNetMode()==NM_Client));
            if((bManualR3||bManualSP||bIntegratedPair)&&!bWriterObservationValid&&
               Now>=NextWriterPoll&&PWGv3ManualR3::LegacySuppressionObserved()&&
               !GS->bPersistenceEnabled&&
               GS->EffectiveSeed==847&&GS->EffectiveScenario==TEXT("GP010A_Control")&&
               !GS->WorldId.IsEmpty()&&!GS->SessionId.IsEmpty()&&
               PS->PawnEpoch>0&&GS->ReadyEpoch>=0&&LegacyActors(GetWorld())==0)
            {
                NextWriterPoll=Now+1.;
                const FString Saved=Canonical(FPaths::ProjectSavedDir());
                const FString SaveGames=Saved/TEXT("SaveGames");
                const FString Persist=Saved/TEXT("PWGv3Persistence");
                auto& FM=IFileManager::Get();
                auto Clean=[&](){
                    if(!IsInsideRole(SaveGames,FPaths::GetPath(Saved))||
                       !FM.DirectoryExists(*SaveGames)||FM.DirectoryExists(*Persist))return false;
                    TArray<FString> Slots;
                    FM.FindFilesRecursive(Slots,*SaveGames,TEXT("*.sav"),true,false);
                    return Slots.IsEmpty();
                };
                if(Clean()&&PhysicalProbe()&&Clean())
                {
                    TArray<FString> Paths{SaveGames};
                    if(RecordWriterObservation(false,Paths))
                    {
                        ObservedWriterPawnEpoch=PS->PawnEpoch;
                        ObservedWriterReadyEpoch=GS->ReadyEpoch;
                        if(bIntegratedPair){
                            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_INTEGRATED_NATIVE_WRITER pid=%u role=%s pawn_epoch=%d ready_epoch=%d"),
                                FPlatformProcess::GetCurrentProcessId(),*ManualRole,PS->PawnEpoch,GS->ReadyEpoch);
                        }else if(bManualSP) {
                            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_STEP_COURSE_NATIVE_WRITER pid=%u role=%s pawn_epoch=%d ready_epoch=%d"),
                                FPlatformProcess::GetCurrentProcessId(),*ManualRole,PS->PawnEpoch,GS->ReadyEpoch);
                        } else {
                            UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_MANUAL_R3_NATIVE_WRITER pid=%u role=%s pawn_epoch=%d ready_epoch=%d"),
                                FPlatformProcess::GetCurrentProcessId(),*ManualRole,PS->PawnEpoch,GS->ReadyEpoch);
                        }
                        UE_LOG(LogPWGv3Sandbox,Display,TEXT("D2_WRITER_OBSERVATION accepted=1 legacy_active=0 paths=1 pawn_epoch=%d ready_epoch=%d"),
                            PS->PawnEpoch,GS->ReadyEpoch);
                    }
                }
                else
                {
                    NextWriterPoll=TNumericLimits<double>::Max();
                    if(bManualSP) { UE_LOG(LogPWGv3Sandbox,Error,TEXT("GP050_STEP_COURSE_NATIVE_WRITER_DENIED")); }
                    else { UE_LOG(LogPWGv3Sandbox,Error,TEXT("GP050_MANUAL_R3_NATIVE_WRITER_DENIED")); }
                }
            }
        }
        else PollD2WriterObservation(*PS,*GS);
    }
    if (bEnabled && bProbe && M && C && !bLoggedReady)
    {
        bLoggedReady = true;
        UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_C_INPUT_READY pawn=%s id=%s mode=%s"), *P->GetClass()->GetPathName(), *PS->ConnectionId, *M->GetMovementModeName().ToString());
    }
    if (!PS || PS->ConnectionId.IsEmpty())
    {
        InvalidateReadiness(TEXT("identity_missing"), true);
        return;
    }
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
    J->SetNumberField(TEXT("state_publish_failures"), PublicationFailures);
    J->SetNumberField(TEXT("pawn_epoch"), PS->PawnEpoch);
    J->SetStringField(TEXT("phase"), bPossessed && M && C ? (bPanelOpen ? TEXT("panel") : TEXT("gameplay")) : TEXT("unpossessed"));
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
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepWalk"))&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ManualR3"))&&
           APWGv3DynamicPlayground::R3PairRequested()){
            // Read the displayed bone buffer and actual graph mode. This
            // witness never changes poses, ground contacts or simulation.
            auto WalkIK=MakeShared<FJsonObject>();
            const auto* Mode=IConsoleManager::Get().FindConsoleVariable(TEXT("DDCVar.FootPlacementMode"));
            WalkIK->SetNumberField(TEXT("cvar_mode"),Mode?Mode->GetInt():INDEX_NONE);
            auto* Mesh=M->GetPrimaryVisualComponent<USkeletalMeshComponent>();
            auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
            const auto* Prop=Anim?FindFProperty<FIntProperty>(Anim->GetClass(),TEXT("FootPlacementMode")):nullptr;
            WalkIK->SetNumberField(TEXT("anim_mode"),Prop?Prop->GetPropertyValue_InContainer(Anim):INDEX_NONE);
            WalkIK->SetStringField(TEXT("anim_class"),Anim?Anim->GetClass()->GetPathName():FString());
            if(Mesh){
                WalkIK->SetObjectField(TEXT("mesh_origin"),VectorJson(Mesh->GetComponentLocation()));
                const auto Channel=UEngineTypes::ConvertToCollisionChannel(TraceTypeQuery1);
                for(const FName Bone:{FName(TEXT("pelvis")),FName(TEXT("foot_l")),FName(TEXT("foot_r")),FName(TEXT("ball_l")),FName(TEXT("ball_r"))}){
                    if(Mesh->GetBoneIndex(Bone)==INDEX_NONE)continue;
                    const FVector Position=Mesh->GetBoneLocation(Bone);
                    auto Item=MakeShared<FJsonObject>();
                    Item->SetObjectField(TEXT("position"),VectorJson(Position));
                    if(Bone!=TEXT("pelvis")&&Channel!=ECC_MAX){
                        FCollisionQueryParams Params(SCENE_QUERY_STAT(PWGv3StepFootWitness),true,P);
                        FHitResult Hit;
                        const bool bHit=GetWorld()->LineTraceSingleByChannel(Hit,Position+FVector(0,0,60),
                            Position-FVector(0,0,80),Channel,Params)&&Hit.ImpactNormal.Z>=.7;
                        Item->SetBoolField(TEXT("walkable_hit"),bHit);
                        Item->SetBoolField(TEXT("pwg_surface"),bHit&&Hit.GetComponent()&&Hit.GetComponent()->ComponentHasTag(TEXT("PWGv3AstQuery")));
                        if(bHit){
                            Item->SetObjectField(TEXT("surface"),VectorJson(Hit.ImpactPoint));
                            Item->SetObjectField(TEXT("normal"),VectorJson(Hit.ImpactNormal));
                            Item->SetNumberField(TEXT("bone_above_surface_cm"),Position.Z-Hit.ImpactPoint.Z);
                        }
                    }
                    WalkIK->SetObjectField(Bone.ToString(),Item);
                }
            }
            State->SetObjectField(TEXT("walking_ik"),WalkIK);
        }
        if(APWGv3DynamicPlayground::Requested()){
            if(auto* Playground=APWGv3DynamicPlayground::Find(GetWorld()))Playground->Observe(*State);
            State->SetNumberField(TEXT("dynamic_denied_requests"),GS?GS->PhysicsDeniedRequests:0);
            State->SetNumberField(TEXT("dynamic_frame_ms"),DeltaSeconds*1000.f);
            auto Native=MakeShared<FJsonObject>();Native->SetStringField(TEXT("applied_profile"),Fix001ReadProperty(P,TEXT("AppliedPhysicsProfile")));
            Native->SetStringField(TEXT("default_profile"),Fix001ReadProperty(P,TEXT("DefaultPhysicsProfile")));
            Native->SetStringField(TEXT("ragdoll_state"),Fix001Getter(Fix001StateManager(P),TEXT("GetIsRagdoll")));
            TArray<USkeletalMeshComponent*> NativeMeshes;P->GetComponents(NativeMeshes);
            for(auto* Mesh:NativeMeshes)if(Mesh->GetBoneIndex(TEXT("pelvis"))!=INDEX_NONE){
                int32 SimCount=0;double MaxY=0;double MinZ=1.e9;
                for(int32 I=0;I<Mesh->GetNumBones();++I){
                    const FName Bone=Mesh->GetBoneName(I);
                    if(Mesh->IsSimulatingPhysics(Bone)){
                        ++SimCount;const FVector L=Mesh->GetBoneLocation(Bone);MaxY=FMath::Max(MaxY,FMath::Abs(L.Y));MinZ=FMath::Min(MinZ,L.Z);
                    }
                }
                Native->SetNumberField(TEXT("sim_bones"),SimCount);Native->SetNumberField(TEXT("max_sim_bone_y"),MaxY);
                Native->SetNumberField(TEXT("min_sim_bone_z"),SimCount?MinZ:0);
                Native->SetObjectField(TEXT("pelvis"),VectorJson(Mesh->GetBoneLocation(TEXT("pelvis"))));
                Native->SetObjectField(TEXT("pelvis_velocity"),VectorJson(Mesh->GetPhysicsLinearVelocity(TEXT("pelvis"))));break;
            }
            for(const auto* Component:P->GetComponents())if(Component&&Component->GetClass()->GetName()==TEXT("PhysicsControlComponent"))Native->SetStringField(TEXT("physics_control"),Component->GetClass()->GetPathName());
            TArray<TSharedPtr<FJsonValue>> RagKeys;
            if(Sub&&EI)for(const auto& Binding:EI->GetActionEventBindings())if(Binding&&Binding->GetAction()&&Binding->GetAction()->GetFName()==TEXT("IA_TriggerRagdoll")){
                for(const auto& Key:Sub->QueryKeysMappedToAction(Binding->GetAction()))if(!Key.IsGamepadKey()&&!Key.IsMouseButton())RagKeys.Add(MakeShared<FJsonValueString>(Key.GetFName().ToString()));
                break;
            }
            Native->SetArrayField(TEXT("ragdoll_keys"),RagKeys);
            State->SetObjectField(TEXT("native_ast"),Native);
        }
        if(PWGv3PhysicsRuntime::IsProbeRequested()){
            PWGv3PhysicsRuntime::Observe(P,*M,*State,double(DeltaSeconds)*1000.);
            if(auto* CVar=IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
                State->SetNumberField(TEXT("physics_frame_cap"),CVar->GetFloat());
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("PWGv3F2CollisionProbe")))
        {
            // Read-only sweeps of the real capsule, using its current channel
            // and response container. A 2cm lift avoids resting floor contact;
            // this is a clearance measurement, not a gameplay collision event.
            auto Sweeps = MakeShared<FJsonObject>();
            const FVector Start=C->GetComponentLocation()+FVector(0,0,2);
            const FCollisionShape Shape=FCollisionShape::MakeCapsule(
                C->GetScaledCapsuleRadius(), C->GetScaledCapsuleHalfHeight());
            FCollisionQueryParams Params(SCENE_QUERY_STAT(PWGv3F2Clearance),false,P);
            const FCollisionResponseParams Responses(C->GetCollisionResponseToChannels());
            auto Sweep=[&](const TCHAR* Name,const FVector& Delta)
            {
                FHitResult Hit;
                const bool Blocked=GetWorld()->SweepSingleByChannel(Hit,Start,Start+Delta,
                    C->GetComponentQuat(),C->GetCollisionObjectType(),Shape,Params,Responses);
                auto V=MakeShared<FJsonObject>();
                V->SetBoolField(TEXT("blocked"),Blocked);
                V->SetBoolField(TEXT("start_penetrating"),Hit.bStartPenetrating);
                V->SetNumberField(TEXT("distance_cm"),Blocked?Hit.Distance:Delta.Size());
                if (Blocked)
                {
                    V->SetStringField(TEXT("actor"),GetNameSafe(Hit.GetActor()));
                    V->SetStringField(TEXT("component"),GetNameSafe(Hit.GetComponent()));
                    V->SetObjectField(TEXT("normal"),VectorJson(Hit.ImpactNormal));
                }
                Sweeps->SetObjectField(Name,V);
            };
            Sweep(TEXT("plus_x"),FVector(100,0,0));
            Sweep(TEXT("minus_x"),FVector(-100,0,0));
            Sweep(TEXT("plus_y"),FVector(0,100,0));
            Sweep(TEXT("minus_y"),FVector(0,-100,0));
            State->SetObjectField(TEXT("capsule_clearance_100cm_lift2cm"),Sweeps);
        }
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
    // F2 read-only input chain observation: physical key -> Enhanced Input
    // action values -> actual last consumed Mover input. No bindings/injection.
    auto InputChain = MakeShared<FJsonObject>();
    InputChain->SetBoolField(TEXT("key_a"), IsInputKeyDown(EKeys::A));
    InputChain->SetBoolField(TEXT("key_d"), IsInputKeyDown(EKeys::D));
    InputChain->SetBoolField(TEXT("move_ignored"), IsMoveInputIgnored());
    InputChain->SetBoolField(TEXT("look_ignored"), IsLookInputIgnored());
    InputChain->SetNumberField(TEXT("control_yaw"), GetControlRotation().Yaw);
    if (const auto* EP = Cast<UEnhancedPlayerInput>(PlayerInput))
    {
        auto Values = MakeShared<FJsonObject>();
        if (EI)
            for (const auto& Binding : EI->GetActionEventBindings())
                if (Binding && Binding->GetAction())
                    Values->SetNumberField(Binding->GetAction()->GetPathName(),
                        EP->GetActionValue(Binding->GetAction()).GetMagnitude());
        InputChain->SetObjectField(TEXT("action_magnitudes"), Values);
    }
    if (M)
        if (const auto* Cmd = M->GetLastInputCmd().InputCollection.FindDataByType<FCharacterDefaultInputs>())
        {
            InputChain->SetObjectField(TEXT("mover_input"), VectorJson(Cmd->GetMoveInput()));
            InputChain->SetObjectField(TEXT("mover_world_input"), VectorJson(Cmd->GetMoveInput_WorldSpace()));
            InputChain->SetNumberField(TEXT("mover_input_type"), int32(Cmd->GetMoveInputType()));
        }
    State->SetObjectField(TEXT("input_chain"), InputChain);
    if (Fix001Diagnostic() && P && M)
    {
        auto Diagnostic = MakeShared<FJsonObject>();
        UActorComponent* AST = Fix001StateManager(P);
        Diagnostic->SetBoolField(TEXT("pawn_local"), P->IsLocallyControlled());
        Diagnostic->SetStringField(TEXT("state_class"), AST ? AST->GetClass()->GetPathName() : TEXT("missing"));
        Diagnostic->SetStringField(TEXT("local_cache"), Fix001Getter(AST, TEXT("Get Is Local Controlled")));
        Diagnostic->SetStringField(TEXT("gait"), Fix001Getter(AST, TEXT("Get Gait State")));
        Diagnostic->SetStringField(TEXT("wants_gait"), Fix001ReadProperty(AST, TEXT("WantsGait")));
        UFunction* Refresh = AST ? AST->FindFunction(TEXT("Set Local Controlled")) : nullptr;
        Diagnostic->SetBoolField(TEXT("refresh_signature_ok"), Refresh && Refresh->NumParms == 0 && Refresh->ParmsSize == 0);
        const auto* Mode = M->GetMovementMode();
        Diagnostic->SetStringField(TEXT("mode_class"), Mode ? Mode->GetClass()->GetPathName() : TEXT("missing"));
        for (const TCHAR* Name : {TEXT("WalkSpeed"), TEXT("RunSpeed"), TEXT("SprintSpeed"), TEXT("MaxSpeedOverride")})
            Diagnostic->SetStringField(Name, Fix001ReadProperty(Mode, Name));
        if (const auto* Mesh = P->FindComponentByClass<USkeletalMeshComponent>())
            if (const auto* Anim = Mesh->GetAnimInstance())
                Diagnostic->SetStringField(TEXT("anim_gait"), Fix001ReadProperty(Anim, TEXT("Gait")));
        auto GaitKeys = MakeShared<FJsonObject>();
        if (IMC1)
            for (const auto& Mapping : IMC1->GetMappings())
                if (Mapping.Action && (Mapping.Action->GetFName() == TEXT("IA_Walk") || Mapping.Action->GetFName() == TEXT("IA_Sprint")) && !Mapping.Key.IsGamepadKey() && !Mapping.Key.IsMouseButton())
                    GaitKeys->SetStringField(Mapping.Action->GetName(), Mapping.Key.GetFName().ToString());
        Diagnostic->SetObjectField(TEXT("gait_keys"), GaitKeys);
        State->SetObjectField(TEXT("fix001"), Diagnostic);
    }

    State->SetStringField(TEXT("profile_id"), PS->ProfileId);
    State->SetStringField(TEXT("persistent_player_id"), PS->PersistentPlayerId);
    State->SetNumberField(TEXT("persistence_marker"), PS->PersistenceMarker);
    State->SetStringField(TEXT("persistence_request_status"), PS->PersistenceRequestStatus);
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2RoleEvidence")))
        State->SetStringField(TEXT("d2_role_denied_receipt"),PS->D2RoleDeniedReceipt);
    State->SetBoolField(TEXT("fixture_ready"), GS && GS->bFixtureReady);
    State->SetStringField(TEXT("world_id"), GS ? GS->WorldId : FString());
    State->SetStringField(TEXT("session_id"), GS ? GS->SessionId : FString());
    State->SetBoolField(TEXT("persistence_enabled"), GS && GS->bPersistenceEnabled);
    State->SetBoolField(TEXT("physical_probe"), bProbe);
    State->SetBoolField(TEXT("imc_active"), bMappings);
    // F2: actual local panel input/observations, no persistence writer or B approval.
    State->SetBoolField(TEXT("panel_open"), bPanelOpen);
    State->SetObjectField(TEXT("render_profile"),PWGv3E::Profile(GetWorld()));
    if(auto* HUD=Cast<APWGv3SandboxPanelHUD>(GetHUD()))
    {
        const auto& R=HUD->GetDraftRequest();
        auto Panel=MakeShared<FJsonObject>();
        Panel->SetNumberField(TEXT("seed"),R.Seed);
        Panel->SetStringField(TEXT("scenario"),UTF8_TO_TCHAR(PWGv3Fixture::Name(R.Scene)));
        Panel->SetNumberField(TEXT("start_x"),R.StartX);
        Panel->SetNumberField(TEXT("start_z"),R.StartZ);
        Panel->SetNumberField(TEXT("depth"),R.Depth);
        Panel->SetNumberField(TEXT("profile"),static_cast<int>(R.Biome));
        Panel->SetBoolField(TEXT("desired_persistence"),HUD->WantsPersistence());
        Panel->SetStringField(TEXT("status"),HUD->GetLocalStatus());
        Panel->SetNumberField(TEXT("click_sequence"),HUD->GetClickSequence());
        Panel->SetStringField(TEXT("last_click"),HUD->GetLastClick().ToString());
        State->SetObjectField(TEXT("panel"),Panel);
    }
    TArray<TSharedPtr<FJsonValue>> FixtureBlocks;
    for(TActorIterator<APWGv3FixtureBlock> It(GetWorld());It;++It)
    {
        if(It->IsActorBeingDestroyed()) continue;
        auto B=MakeShared<FJsonObject>();
        B->SetStringField(TEXT("actor"),It->GetName());
        B->SetObjectField(TEXT("position_cm"),VectorJson(It->GetActorLocation()));
        B->SetObjectField(TEXT("scale"),VectorJson(It->GetActorScale3D()));
        B->SetBoolField(TEXT("active"),It->IsFixtureActive());
        B->SetBoolField(TEXT("usable_mesh"),It->HasUsableMesh());
        FixtureBlocks.Add(MakeShared<FJsonValueObject>(B));
    }
    State->SetNumberField(TEXT("fixture_count"),FixtureBlocks.Num());
    State->SetArrayField(TEXT("fixture_blocks"),FixtureBlocks);
    if(HasAuthority()) if(auto* GM=GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>())
        if(auto* Service=GM->GetPanelService())
        {
            // F-owned overlay registers no persistent handlers or timers.
            State->SetNumberField(TEXT("fixture_handler_count"),0);
            State->SetNumberField(TEXT("fixture_timer_count"),0);
            if(Service->LastResetMs().IsSet())
                State->SetNumberField(TEXT("fixture_apply_ms"),Service->LastResetMs().GetValue());
        }
    State->SetStringField(TEXT("game_instance"), GetWorld()->GetGameInstance()->GetClass()->GetPathName());
    State->SetNumberField(TEXT("legacy_actor_count"), LegacyActors(GetWorld()));
    TArray<TSharedPtr<FJsonValue>> Peers;
    for (TActorIterator<APawn> It(GetWorld()); It; ++It)
        if (auto* Peer = It->GetPlayerState<APWGv3SandboxPlayerState>())
        {
            auto V = MakeShared<FJsonObject>();
            V->SetStringField(TEXT("player_id"), Peer->ConnectionId);
            V->SetStringField(TEXT("profile_id"), Peer->ProfileId);
            V->SetStringField(TEXT("persistent_player_id"), Peer->PersistentPlayerId);
            V->SetNumberField(TEXT("persistence_marker"), Peer->PersistenceMarker);
            V->SetStringField(TEXT("persistence_request_status"), Peer->PersistenceRequestStatus);
            V->SetNumberField(TEXT("pawn_epoch"), Peer->PawnEpoch);
            V->SetObjectField(TEXT("position_cm"), VectorJson(It->GetActorLocation()));
            V->SetStringField(TEXT("net_role"), NetRoleName(*It));
            if(Peer!=PS)
            {
                const float Ping=Peer->GetPingInMilliseconds();
                if(FMath::IsFinite(Ping) && Ping>0.f) V->SetNumberField(TEXT("ping_ms"),Ping);
            }
            Peers.Add(MakeShared<FJsonValueObject>(V));
        }
    State->SetArrayField(TEXT("peers"), Peers);
    J->SetObjectField(TEXT("state"), State);
    const FString& Dir = BridgeDir;
    LastState = MakeShared<FJsonObject>(*J);
    const bool bStatePublished = AtomicJson(Dir, TEXT("state.json"), J);
    if (!bStatePublished) ++PublicationFailures;
    const FString Saved = Canonical(FPaths::ProjectSavedDir()), Root = FPaths::GetPath(Saved);
    const FString ActualLog = Canonical(FPlatformOutputDevices::GetAbsoluteLogFilename());
    const bool bLocalReady = bEnabled && bProbe && M && C && LegacyActors(GetWorld()) == 0 &&
        IsInsideRole(ActualLog, Root) && IFileManager::Get().FileExists(*ActualLog);
    if (!bLocalReady)
    {
        InvalidateReadiness(TEXT("not_local_ready"), false);
        return;
    }
    // Remove old full readiness on fixture reset or writer invalidation. Retry
    // on subsequent samples if Windows temporarily denies delete sharing.
    const bool bFullReady = GS && GS->bFixtureReady && bWriterObservationValid && !bLegacyWritersActive;
    if (!bFullReady || (PublishedReadyEpoch != INDEX_NONE && PublishedReadyEpoch != GS->ReadyEpoch))
    {
        if (!RemoveBridgeFile(Dir, TEXT("input-ready.json"))) return;
        PublishedReadyEpoch = INDEX_NONE;
    }
    if (!bStatePublished) return;
    LastReadyPawnEpoch = PS->PawnEpoch;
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
    if (bFullReady)
    {
        // F supplies actual applied scenario; D supplies actual observed writer paths.
        // External B2 approval still belongs solely to the conductor.
        TArray<TSharedPtr<FJsonValue>> Paths;
        for (const FString& Path : ObservedWriterPaths)
            if (IsInsideRole(Path, Root) && (IFileManager::Get().FileExists(*Path) || IFileManager::Get().DirectoryExists(*Path)))
                Paths.Add(MakeShared<FJsonValueString>(Path));
        if (Paths.Num() != ObservedWriterPaths.Num() || Paths.IsEmpty())
        {
            InvalidateReadiness(TEXT("writer_paths_disappeared"), false);
            bWriterObservationValid = false;
            return;
        }
        if (PublishedReadyEpoch == GS->ReadyEpoch) return;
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
    HUDClass = APWGv3SandboxPanelHUD::StaticClass();
    bStartPlayersAsSpectators = false;
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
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
        DefaultPawnClass = nullptr;
        // Initial LoadMap treats a rejected local Login as Fatal. Keep the world
        // inert, skip base InitGame/session registration and request normal exit.
        ErrorMessage.Reset();
        UE_LOG(LogPWGv3Sandbox, Warning, TEXT("PWGv3_GATE_DENIED reason=%s controlled_exit=42"), *Reason);
        RequestControlledDenyExit(GetWorld());
        return;
    }
    Super::InitGame(MapName, Options, ErrorMessage);
    UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_GATE_OPEN saved=%s map=%s pawn=%s"), *Canonical(FPaths::ProjectSavedDir()), *MapName, *GetNameSafe(DefaultPawnClass));
}
// Single ingress for an upstream verified, fresh, same-session provider
// result. The public PreLogin/Login gates below are intentionally unchanged.
bool APWGv3SandboxGameMode::AcceptJ3VerifiedConnection(
        const d32::terrain::j3::VerifiedConnection<PWGv3J3UE::FWeakNativeObject>& Proof){
    auto* W=GetWorld();
    if(!IsInGameThread()||!bGateOpen||!HasAuthority()||GetNetMode()!=NM_ListenServer||
       !W||W->GetAuthGameMode()!=this||!APWGv3DynamicPlayground::J3AttachedRequested())return false;
    auto* P=APWGv3DynamicPlayground::Find(W);
    return P&&P->IsActive()&&P->AcceptJ3VerifiedConnection(*this,Proof);
}
// Independently provisioned server-side R4 supervisor; one owner per world.
bool APWGv3SandboxGameMode::BindR4Supervisor(TSharedPtr<pwg::field::a2::f5::IRotationTrustSupervisor> Provider){
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS && PWGV3_WITH_BOX2D32
    auto* W=GetWorld();
    if(!IsInGameThread()||!bGateOpen||!HasAuthority()||GetNetMode()!=NM_ListenServer||
       !W||W->GetAuthGameMode()!=this||!Provider||R4Supervisor||bR4SupervisorTaken||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050R4")))return false;
    R4Supervisor=MoveTemp(Provider);return true;
#else
    return false;
#endif
}
TSharedPtr<pwg::field::a2::f5::IRotationTrustSupervisor> APWGv3SandboxGameMode::TakeR4Supervisor(){
    auto* W=GetWorld();
    if(!IsInGameThread()||!bGateOpen||!HasAuthority()||GetNetMode()!=NM_ListenServer||
       !W||W->GetAuthGameMode()!=this||bR4SupervisorTaken)return {};
    bR4SupervisorTaken=true;return MoveTemp(R4Supervisor);
}
// Recognize even a malformed attempted Developer option; never fall back
// to the legacy fixed-pair admission when the requested profile is disabled.
static bool GP050DeveloperRequested(){
    return FParse::Param(FCommandLine::Get(),TEXT("PWGv3DeveloperAdmission"));
}
static bool GP050DeveloperAttempt(const FString& Options){
    return GP050DeveloperRequested()||Options.Contains(TEXT("PWGv3GrantId="),ESearchCase::IgnoreCase)||
        Options.Contains(TEXT("PWGv3M1Profile="),ESearchCase::IgnoreCase)||
        UGameplayStatics::HasOption(Options,TEXT("PWGv3GrantId"))||
        UGameplayStatics::HasOption(Options,TEXT("PWGv3M1Profile"));
}
void APWGv3SandboxGameMode::PreLogin(const FString& Options, const FString& Address,
    const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    if (!bGateOpen) { ErrorMessage = TEXT("PWGv3_GATE_DENIED"); return; }
    if(GP050DeveloperAttempt(Options)){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
        const auto* GS=GetGameState<APWGv3SandboxGameState>();
        const auto* P=APWGv3DynamicPlayground::Find(GetWorld());
        if(GS&&GS->PlayerArray.Num()==1&&DeveloperInitialLogin&&
           ((!P||!P->IsActive())?DeveloperInitialLogin->Preflight(Options):P->J2LivePreflight(*DeveloperInitialLogin,Options))){
            Super::PreLogin(Options,Address,UniqueId,ErrorMessage);return;
        }
#endif
        ErrorMessage=TEXT("PWGv3_DEVELOPER_ADMISSION_DENIED");return;
    }
    // J3 fixed pilot can continue with its host after the remote departs,
    // but no new remote generation is admitted without a coherent NP/field
    // join barrier. Reject before controller/pawn creation, not after spawn.
    if(APWGv3DynamicPlayground::J3Requested()){
        const auto* P=APWGv3DynamicPlayground::Find(GetWorld());
        const auto* GS=GetGameState<APWGv3SandboxGameState>();
        if((P&&P->IsActive())||(GS&&GS->PlayerArray.Num()>=2)){
            ErrorMessage=TEXT("PWGv3_J3_JOIN_NOT_ADMITTED");return;
        }
    }
    Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
}
APlayerController* APWGv3SandboxGameMode::Login(UPlayer* NewPlayer, ENetRole InRemoteRole,
    const FString& Portal, const FString& Options, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    if(!Cast<ULocalPlayer>(NewPlayer)&&GP050DeveloperAttempt(Options)){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
        const auto* GS=GetGameState<APWGv3SandboxGameState>();
        auto* P=APWGv3DynamicPlayground::Find(GetWorld());
        auto* Conn=Cast<UNetConnection>(NewPlayer);
        if(bGateOpen&&GS&&P&&P->IsActive()&&Conn&&DeveloperInitialLogin&&
           P->J2LiveReserve(*DeveloperInitialLogin,*Conn,Options)){
            // Same Membership pin is reserved before engine Login.
            auto* Result=Super::Login(NewPlayer,InRemoteRole,Portal,Options,UniqueId,ErrorMessage);
            auto* PC=Cast<APWGv3SandboxController>(Result);
            if(PC&&ErrorMessage.IsEmpty()&&DeveloperInitialLogin->RecordController(*Conn,*PC))return PC;
            P->J2LiveCancel(*DeveloperInitialLogin,PWGv3J3UE::FWeakNativeObject(Conn));
            if(Result)Result->Destroy();
            if(!Conn->IsClosingOrClosed())Conn->Close();
            ErrorMessage=TEXT("PWGv3_DEVELOPER_ADMISSION_DENIED");return nullptr;
        }
        if(bGateOpen&&GS&&GS->PlayerArray.Num()==1&&(!P||!P->IsActive())&&
           Conn&&DeveloperInitialLogin&&DeveloperInitialLogin->TryReserve(*Conn,Options)){
            // Exactly one native reservation exists BEFORE Super::Login.
            auto* Result=Super::Login(NewPlayer,InRemoteRole,Portal,Options,UniqueId,ErrorMessage);
            auto* PC=Cast<APWGv3SandboxController>(Result);
            if(PC&&ErrorMessage.IsEmpty()&&DeveloperInitialLogin->RecordController(*Conn,*PC))return PC;
            DeveloperInitialLogin->Abort(*Conn);
            if(Result)Result->Destroy(); // engine controller only; no pawn was admitted
        }
#endif
        ErrorMessage=TEXT("PWGv3_DEVELOPER_ADMISSION_DENIED");return nullptr;
    }
    if(bGateOpen&&APWGv3DynamicPlayground::J3Requested()&&!Cast<ULocalPlayer>(NewPlayer)){
        const auto* P=APWGv3DynamicPlayground::Find(GetWorld());
        const auto* GS=GetGameState<APWGv3SandboxGameState>();
        if((P&&P->IsActive())||(GS&&GS->PlayerArray.Num()>=2)){
            ErrorMessage=TEXT("PWGv3_J3_JOIN_NOT_ADMITTED");return nullptr;
        }
    }
    if (bGateOpen) return Super::Login(NewPlayer, InRemoteRole, Portal, Options, UniqueId, ErrorMessage);
    if (Cast<ULocalPlayer>(NewPlayer))
    {
        // Satisfy engine startup only; no session, no player registration,
        // no possession, no input-ready, no PostLogin or StartPlay.
        ErrorMessage.Reset();
        return SpawnPlayerController(InRemoteRole, Options);
    }
    ErrorMessage = TEXT("PWGv3_GATE_DENIED");
    return nullptr;
}
void APWGv3SandboxGameMode::RestartPlayer(AController* NewPlayer)
{
    if (bGateOpen && DefaultPawnClass && LegacyActors(GetWorld()) == 0){
        auto* PC=Cast<APWGv3SandboxController>(NewPlayer);
        if(GP050DeveloperRequested()&&(!PC||!PC->IsLocalController())){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
            if(PC&&DeveloperInitialLogin&&DeveloperInitialLogin->SpawnAllowed(*PC)){
                if(DeveloperInitialLogin->ActivePin()){
                    auto* P=APWGv3DynamicPlayground::Find(GetWorld());
                    auto* Conn=PC->GetNetConnection();
                    UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_J2_RESTART_BEGIN serial=%llu"),(unsigned long long)DeveloperInitialLogin->ActivePin()->serial);
                    Super::RestartPlayer(NewPlayer);
                    UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_J2_RESTART_RESULT pawn=%d move_ignored=%d look_ignored=%d"),
                        PC->GetPawn()!=nullptr,PC->IsMoveInputIgnored(),PC->IsLookInputIgnored());
                    if(P&&P->J2LiveBind(*DeveloperInitialLogin,*PC))return;
                    if(P)P->J2LiveCancelController(*DeveloperInitialLogin,*PC);
                    if(Conn&&!Conn->IsClosingOrClosed())Conn->Close();
                    return;
                }
                Super::RestartPlayer(NewPlayer);
                if(DeveloperInitialLogin->Attach(*PC))return;
                DeveloperInitialLogin->RejectController(*PC);
            }
#endif
            return;
        }
        Super::RestartPlayer(NewPlayer);
    }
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
bool APWGv3SandboxGameMode::ResolveIntegratedTerrainSpawn(const AController* Controller,FTransform& SpawnTransform) const
{
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    const auto IntegratedSeed=PWGv3J3UE::LocalIntegratedTerrainSeed();
    if(!IntegratedSeed)return false;
    if(*IntegratedSeed){
        namespace F=pwg::field;namespace G=pwg::gp060;
        const auto* PC=Cast<APWGv3SandboxController>(Controller);
        // The Blueprint installs its SCS capsule on the spawned actor,
        // not on the class default. Use the existing AST admission profile;
        // the authority verifies the actual spawned capsule before activation.
        int32 WorldId=0;
        if(!PC||GetNetMode()!=NM_ListenServer||
           APWGv3DynamicPlayground::TraversalNPProtocolRequested()!=9||
           DefaultPawnClass->GetPathName()!=TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C")||
           !FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1WorldId="),WorldId)||WorldId<=0){
            UE_LOG(LogPWGv3Sandbox,Warning,TEXT("GP060_INTEGRATED_SPAWN_DENY reason=scope_or_profile"));
            return false;
        }
        const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
        const uint64_t Epoch=GS&&GS->ReadyEpoch>=0?uint64_t(GS->ReadyEpoch)+1:1;
        F::Config Config{uint64_t(WorldId),1,0x4a314632,*IntegratedSeed,1,10,1,128};
        const auto Active=PWGv3J3UE::SelectFixture(Config,128);
        const auto Registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        const auto Source=Active&&Registry?G::prepareGuidedTerrainSource(Config,Registry,*Active,Epoch,1):std::nullopt;
        const pwg::traversal::CapsuleProfile Body{1,30.,86.,0.};
        const auto Starts=Source?G::guidedPairSpawns(*Source,Registry,Epoch,Body):std::nullopt;
        if(!Starts){
            UE_LOG(LogPWGv3Sandbox,Warning,TEXT("GP060_INTEGRATED_SPAWN_DENY source=%d"),int32(bool(Source)));
            return false;
        }
        const auto* Cmd=FCommandLine::Get();
        const bool bFrontHost=FParse::Param(Cmd,TEXT("PWGv3GP060ClimbHost"))&&FParse::Param(Cmd,TEXT("PWGv3GP060ClimbSmoke"))&&
            FParse::Param(Cmd,TEXT("SirrohDeveloperNoSave"))&&!FParse::Param(Cmd,TEXT("PWGv3GP060ManualCave"))&&
            !FParse::Param(Cmd,TEXT("PWGv3GP050Product"));
        const auto At=(*Starts)[PC->IsLocalController()!=bFrontHost?0:1];
        SpawnTransform.SetLocation(FVector(At.x,0.,At.z));
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP060_INTEGRATED_SPAWN role=%s x=%.2f z=%.2f"),
            PC->IsLocalController()?TEXT("host"):TEXT("client"),At.x,At.z);
    }
#endif
    return true;
}
APawn* APWGv3SandboxGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& Transform)
{
    if (!bGateOpen || FMath::Abs(Transform.GetLocation().Y) > 0.01 || !DefaultPawnClass) return nullptr;
    FTransform SpawnTransform=Transform;
    if(!ResolveIntegratedTerrainSpawn(NewPlayer,SpawnTransform))return nullptr;
    if(GP050DeveloperRequested()){
        const auto* PC=Cast<APWGv3SandboxController>(NewPlayer);
        if(!PC||!PC->IsLocalController()){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
            auto* Mutable=Cast<APWGv3SandboxController>(NewPlayer);
            if(!Mutable||!DeveloperInitialLogin)return nullptr;
            if(DeveloperInitialLogin->ActivePin()){
                auto* P=APWGv3DynamicPlayground::Find(GetWorld());
                const auto* Default=DefaultPawnClass->GetDefaultObject<APawn>();
                if(!P||!Default){
                    UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_J2_SPAWN_DENY reason=missing_playground_or_default"));return nullptr;
                }
                if(!P->J2LiveSpawnTransform(*DeveloperInitialLogin,*Mutable,*Default,Transform,SpawnTransform))return nullptr;
            }else{
                const auto Approved=DeveloperInitialLogin->InitialSpawnTransform(*Mutable,SpawnTransform);
                if(!Approved)return nullptr;
                SpawnTransform=*Approved;
            }
#else
            return nullptr;
#endif
        }
    }
    APawn* Pawn = Super::SpawnDefaultPawnAtTransform_Implementation(NewPlayer, SpawnTransform);
    ConstrainPawn(Pawn);
    return Pawn;
}
void APWGv3SandboxGameMode::Logout(AController* Exiting)
{
    if (bGateOpen)
    {
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
        if(Exiting&&DeveloperInitialLogin){
            if(auto* PC=Cast<APWGv3SandboxController>(Exiting);PC&&DeveloperInitialLogin->ActivePin()){
                if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J2LiveCancelController(*DeveloperInitialLogin,*PC);
            }
            DeveloperInitialLogin->Logout(*Exiting);
        }
#endif
        if (PersistenceRuntime) PersistenceRuntime->Logout(Exiting);
        Super::Logout(Exiting);
    }
}
void APWGv3SandboxGameMode::PostLogin(APlayerController* NewPlayer)
{
    if (!bGateOpen) return;
    if(GP050DeveloperRequested()&&(!NewPlayer||!NewPlayer->IsLocalController())){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
        auto* PC=Cast<APWGv3SandboxController>(NewPlayer);
        if(!PC||!DeveloperInitialLogin||!DeveloperInitialLogin->SpawnAllowed(*PC)){
            if(PC&&DeveloperInitialLogin){
                if(DeveloperInitialLogin->ActivePin()){
                    UE_LOG(LogPWGv3Sandbox,Display,TEXT("GP050_J2_POSTLOGIN_DENY reason=spawn_reservation"));
                    auto* Conn=PC->GetNetConnection();
                    if(auto* P=APWGv3DynamicPlayground::Find(GetWorld()))P->J2LiveCancelController(*DeveloperInitialLogin,*PC);
                    if(Conn&&!Conn->IsClosingOrClosed())Conn->Close();
                }else DeveloperInitialLogin->RejectController(*PC);
            }
            return;
        }
#else
        return;
#endif
    }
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
        DefaultPawnClass = nullptr;
        UE_LOG(LogPWGv3Sandbox, Warning, TEXT("PWGv3_GATE_DENIED legacy_actor_count=%d controlled_exit=42"), Count);
        RequestControlledDenyExit(GetWorld());
        return;
    }
    Super::StartPlay();
    if (!IsLegacyDiagnostic())
    {
        if(APWGv3DynamicPlayground::Requested())GetWorld()->SpawnActor<APWGv3DynamicPlayground>();
        PersistenceRuntime = MakeShared<FPWGv3D2Runtime>(*this);
        SetActorTickEnabled(true);
    }
    UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_WORLD_READY legacy_actor_count=0 persistence=awaiting_D2"));
}

void APWGv3SandboxGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bGateOpen && PersistenceRuntime) PersistenceRuntime->Tick();
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    if(bGateOpen&&GP050DeveloperRequested()){
        if(!DeveloperInitialLogin)DeveloperInitialLogin=PWGv3J3UE::FDeveloperInitialLoginUE::Open(*this);
        if(DeveloperInitialLogin)DeveloperInitialLogin->Poll();
    }
#endif
}
void APWGv3SandboxGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    SetActorTickEnabled(false);
    if (GetWorld()) for (auto It=GetWorld()->GetPlayerControllerIterator();It;++It)
        if(auto* PC=Cast<APWGv3SandboxController>(It->Get())) PC->CloseSandboxPanel();
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    if(DeveloperInitialLogin){DeveloperInitialLogin->Close();DeveloperInitialLogin.Reset();}
#endif
    if (PersistenceRuntime) { PersistenceRuntime->Shutdown(); PersistenceRuntime.Reset(); }
    Super::EndPlay(EndPlayReason);
}
FPWGv3SandboxPanelService* APWGv3SandboxGameMode::GetPanelService() const
{
    return PersistenceRuntime ? PersistenceRuntime->Panel() : nullptr;
}

void APWGv3SandboxController::ServerD2SaveDenialProbe_Implementation()
{
    if (!HasAuthority() || IsLocalController() || GetNetMode()!=NM_ListenServer ||
        !CanRunController(GetWorld()) || !FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2Pilot"))) return;
    auto* PS=GetPlayerState<APWGv3SandboxPlayerState>();
    auto* GM=GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
    auto* Panel=GM?GM->GetPanelService():nullptr;
    if(!PS || !Panel || !PS->PersistenceRequestStatus.IsEmpty())return;
    // The operator gate rejects this actual server-side remote PC before any IO.
    const auto* GS=GetWorld()->GetGameState<APWGv3SandboxGameState>();
    const bool bRoleEvidence=FParse::Param(FCommandLine::Get(),TEXT("PWGv3D2RoleEvidence"))&&
        GS&&GS->bFixtureReady&&GS->ReadyEpoch>=0&&PS->PawnEpoch>0&&GetPawn()&&
        GetPawn()->GetController()==this&&!PS->ConnectionId.IsEmpty()&&
        !PS->PersistentPlayerId.IsEmpty()&&!GS->WorldId.IsEmpty()&&!GS->SessionId.IsEmpty();
    const int32 EvidencePawn=PS->PawnEpoch, EvidenceReady=GS?GS->ReadyEpoch:INDEX_NONE;
    const FString EvidenceConnection=PS->ConnectionId, EvidenceWorld=GS?GS->WorldId:FString(),
        EvidenceSession=GS?GS->SessionId:FString();
    const auto Result=Panel->Save(*this);
    PS->PersistenceRequestStatus=UTF8_TO_TCHAR(PWGv3Persistence::StatusName(Result.Storage.Code));
    PS->ForceNetUpdate();
    UE_LOG(LogPWGv3Sandbox, Display,TEXT("D2_REMOTE_SAVE_REQUEST status=%s bytes=%llu"),
        *PS->PersistenceRequestStatus,static_cast<unsigned long long>(Result.Storage.Bytes));
    // Server-side witness only. The independent observer must bind the remote
    // connection to the actual client's process and observed replicated denial.
    if(bRoleEvidence&&GS->bFixtureReady&&GS->ReadyEpoch==EvidenceReady&&PS->PawnEpoch==EvidencePawn&&
       PS->ConnectionId==EvidenceConnection&&GS->WorldId==EvidenceWorld&&GS->SessionId==EvidenceSession&&
       Result.Storage.Code==PWGv3Persistence::Status::Denied&&Result.Storage.Bytes==0&&
       Result.Storage.PhysicalFile.empty()&&!Result.bLifecycleComplete)
    {
        const FString OperationId=FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower();
        PS->D2RoleDeniedReceipt=D2RoleReceiptKey(*PS,*GS,TEXT("client_denied"),OperationId);
        PS->ForceNetUpdate();
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("D2_ROLE_WRITE_DENIED observer=host pid=%u subject=remote connection=%s pawn_epoch=%d ready_epoch=%d world=%s session=%s run=%s nonce=%s commit=%s build=%s mono_ms=%.3f operation_id=%s"),
            FPlatformProcess::GetCurrentProcessId(),*EvidenceConnection,EvidencePawn,EvidenceReady,
            *EvidenceWorld,*EvidenceSession,*Arg(TEXT("PWGv3Run=")),*Arg(TEXT("PWGv3Nonce=")),
            *Arg(TEXT("PWGv3Commit=")),*Arg(TEXT("PWGv3Build=")),FPlatformTime::Seconds()*1000.0,
            *OperationId);
    }
}
