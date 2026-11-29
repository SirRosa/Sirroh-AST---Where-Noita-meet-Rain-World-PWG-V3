#include "PWGv3SandboxGameMode.h"
#include "Camera/CameraActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"

DEFINE_LOG_CATEGORY_STATIC(LogPWGv3Sandbox, Log, All);

static FString Canonical(FString Path)
{
    Path = FPaths::ConvertRelativePathToFull(Path);
    FPaths::NormalizeDirectoryName(Path);
    FPaths::CollapseRelativeDirectories(Path);
    return Path;
}

bool APWGv3SandboxGameMode::IsIsolatedSandbox(const UWorld* World, FString& Reason)
{
    if (!World || !World->IsGameWorld()) { Reason = TEXT("not_game_world"); return false; }
    const FString Package = World->GetOutermost()->GetName();
    const FString Name = UWorld::RemovePIEPrefix(FPackageName::GetShortName(Package));
    if (Name != TEXT("L_PWGv3_Sandbox") || !Package.StartsWith(TEXT("/AST_PWGv3/Maps/")))
    { Reason = TEXT("wrong_map"); return false; }
    const TCHAR* Cmd = FCommandLine::Get();
    if (!FParse::Param(Cmd, TEXT("PWGv3Sandbox"))) { Reason = TEXT("missing_opt_in"); return false; }
    if (World->WorldType == EWorldType::PIE && !FParse::Param(Cmd, TEXT("PWGv3AllowPIE")))
    { Reason = TEXT("PIE_not_authorized"); return false; }
    FString Expected, Run, Role;
    if (!FParse::Value(Cmd, TEXT("PWGv3ExpectedSavedDir="), Expected) ||
        !FParse::Value(Cmd, TEXT("PWGv3Run="), Run) || !FParse::Value(Cmd, TEXT("PWGv3Role="), Role))
    { Reason = TEXT("missing_run_root_role"); return false; }
    auto SafeToken = [](const FString& S) {
        if (S.IsEmpty() || S.Len() > 80) return false;
        for (TCHAR C : S) if (!FChar::IsAlnum(C) && C != TEXT('-') && C != TEXT('_')) return false;
        return true;
    };
    if (!SafeToken(Run) || !SafeToken(Role)) { Reason = TEXT("invalid_run_role"); return false; }
    const FString Allowed = Canonical(FPaths::ProjectDir() / TEXT("Saved/ChatGPT/PWGv3/GP-010") / Run / TEXT("GP-010-A/isolated") / Role / TEXT("Saved"));
    const FString Actual = Canonical(FPaths::ProjectSavedDir());
    if (!Actual.Equals(Allowed, ESearchCase::IgnoreCase) || !Actual.Equals(Canonical(Expected), ESearchCase::IgnoreCase))
    { Reason = TEXT("save_root_mismatch"); return false; }
    Reason = TEXT("ok");
    return true;
}

APWGv3SandboxController::APWGv3SandboxController()
{
    bAutoManageActiveCameraTarget = false;
}
void APWGv3SandboxController::BeginPlay()
{
    Super::BeginPlay();
    AttachFixtureCamera();
}
void APWGv3SandboxController::AttachFixtureCamera()
{
    FString Reason;
    if (!IsLocalController() || !APWGv3SandboxGameMode::IsIsolatedSandbox(GetWorld(), Reason)) return;
    for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
        if (It->ActorHasTag(TEXT("PWGv3FixtureCamera")))
        {
            SetViewTarget(*It);
            UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_CAMERA_READY diagnostic=1 camera=%s"), *It->GetName());
            return;
        }
    UE_LOG(LogPWGv3Sandbox, Error, TEXT("PWGv3_CAMERA_MISSING"));
}

APWGv3SandboxGameMode::APWGv3SandboxGameMode()
{
    DefaultPawnClass = nullptr;
    SpectatorClass = nullptr;
    PlayerControllerClass = APWGv3SandboxController::StaticClass();
    bStartPlayersAsSpectators = true;
}
void APWGv3SandboxGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    FString Reason;
    bGateOpen = IsIsolatedSandbox(GetWorld(), Reason);
    if (!bGateOpen)
    {
        ErrorMessage = FString::Printf(TEXT("PWGv3 denied: %s"), *Reason);
        UE_LOG(LogPWGv3Sandbox, Error, TEXT("PWGv3_GATE_DENIED reason=%s"), *Reason);
        return;
    }
    Super::InitGame(MapName, Options, ErrorMessage);
    UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_GATE_OPEN saved=%s map=%s"), *Canonical(FPaths::ProjectSavedDir()), *MapName);
}
void APWGv3SandboxGameMode::RestartPlayer(AController* NewPlayer)
{
    if (bGateOpen && DefaultPawnClass) Super::RestartPlayer(NewPlayer);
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
    int32 LegacyGenerators = 0;
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
        for (UClass* C = It->GetClass(); C; C = C->GetSuperClass())
            if (C->GetName() == TEXT("PWGv2Generator") || C->GetName() == TEXT("POIGenerator") ||
                C->GetName() == TEXT("PWGGameMode")) { ++LegacyGenerators; break; }
    if (LegacyGenerators != 0)
    {
        bGateOpen = false;
        UE_LOG(LogPWGv3Sandbox, Error, TEXT("PWGv3_GATE_DENIED legacy_actor_count=%d"), LegacyGenerators);
        return;
    }
    Super::StartPlay();
    UE_LOG(LogPWGv3Sandbox, Display, TEXT("PWGv3_DIAGNOSTIC_READY legacy_actor_count=0 input_ready=0 persistence=ephemeral gm=%s"), *GetClass()->GetName());
}
