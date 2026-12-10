#include "CoreMinimal.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "Components/CapsuleComponent.h"
#include "MoverComponent.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "DefaultMovementSet/Settings/StanceSettings.h"

// CP653: read authored physical capability sources from actual pawn assets
// before BeginPlay. No possession, input, stance change, save, new profile,
// solver admission or gameplay claim. The sandbox still admits one class.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040CapabilitySources,"PWGv3.GP040.C17.AuthoredCapabilitySources",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040CapabilitySources::RunTest(const FString&){
    const TCHAR* Paths[]={
        TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C"),
        TEXT("/AST_StateManager/Blueprints/Pawn/SandboxCharacter_MoverPlayer.SandboxCharacter_MoverPlayer_C"),
        TEXT("/AST_StateManager/Blueprints/Pawn/SandboxCharacter_MoverPlayer_Ragdoll.SandboxCharacter_MoverPlayer_Ragdoll_C"),
        TEXT("/AST_StateManager/Blueprints/Pawn/SandboxCharacter_MoverNPC.SandboxCharacter_MoverNPC_C"),
        TEXT("/AST_StateManager/Blueprints/Pawn/SandboxCharacter_MoverNPC_Ragdoll.SandboxCharacter_MoverNPC_Ragdoll_C"),
        TEXT("/Game/Blueprints/SandboxCharacter_Mover_Ragdoll.SandboxCharacter_Mover_Ragdoll_C")
    };
    auto* GIClass=LoadClass<UGameInstance>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    if(!TestTrue(TEXT("actual game instance"),GIClass&&GEngine))return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("isolated world"),World))return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT {World->SetGameInstance(nullptr);World->DestroyWorld(false);GEngine->DestroyWorldContext(World);};
    World->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    TSet<FString> standing,stances;
    unsigned complete=0,stanceComplete=0;
    for(unsigned i=0;i<UE_ARRAY_COUNT(Paths);++i){
        auto* Class=LoadClass<APawn>(nullptr,Paths[i]);
        if(!TestTrue(FString::Printf(TEXT("authored pawn class %u"),i),Class&&!Class->HasAnyClassFlags(CLASS_Abstract)))continue;
        FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Pawn=World->SpawnActor<APawn>(Class,FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
        if(!TestTrue(FString::Printf(TEXT("unpossessed pre-BeginPlay pawn %u"),i),Pawn&&!Pawn->HasActorBegunPlay()&&!Pawn->GetController()))continue;
        auto* Cap=Pawn->FindComponentByClass<UCapsuleComponent>();
        auto* Mover=Pawn->FindComponentByClass<UMoverComponent>();
        auto* Common=Mover?Mover->FindSharedSettings<UCommonLegacyMovementSettings>():nullptr;
        auto* Stance=Mover?Mover->FindSharedSettings<UStanceSettings>():nullptr;
        AddInfo(FString::Printf(TEXT("C17_SOURCE class=%s parent=%s capsule=%d mover=%d common=%d stance=%d admitted=0"),
            *Class->GetPathName(),*Class->GetSuperClass()->GetPathName(),int(bool(Cap)),int(bool(Mover)),int(bool(Common)),int(bool(Stance))));
        if(!TestTrue(FString::Printf(TEXT("actual physical settings %u"),i),Cap&&Mover&&Common))continue;
        const double radius=Cap->GetScaledCapsuleRadius(),half=Cap->GetScaledCapsuleHalfHeight();
        const bool valid=FMath::IsFinite(radius)&&FMath::IsFinite(half)&&radius>0&&half>=radius&&
            FMath::IsFinite(Common->MaxSpeed)&&FMath::IsFinite(Common->JumpUpwardsSpeed)&&
            FMath::IsFinite(Common->Acceleration)&&FMath::IsFinite(Common->MaxWalkSlopeCosine)&&
            FMath::IsFinite(Common->MaxStepHeight)&&FMath::IsFinite(Common->FloorSweepDistance)&&
            FMath::IsFinite(Common->PerchRadiusThreshold)&&FMath::IsFinite(Common->Deceleration)&&FMath::IsFinite(Common->GroundFriction);
        if(!TestTrue(TEXT("finite authored standing settings"),valid))continue;
        const FString physical=FString::Printf(TEXT("radius=%.6f half=%.6f speed=%.6f jump=%.6f accel=%.6f slope=%.6f step=%.6f floor=%.6f perch=%.6f decel=%.6f friction=%.6f upright=%d base_rotation_ignored=%d"),
            radius,half,Common->MaxSpeed,Common->JumpUpwardsSpeed,Common->Acceleration,Common->MaxWalkSlopeCosine,
            Common->MaxStepHeight,Common->FloorSweepDistance,Common->PerchRadiusThreshold,Common->Deceleration,Common->GroundFriction,
            int(Common->bShouldRemainVertical),int(Common->bIgnoreBaseRotation));
        standing.Add(physical);++complete;
        AddInfo(FString::Printf(TEXT("C17_STANDING index=%u %s"),i,*physical));
        if(Stance){
            const double crouch=Stance->CrouchHalfHeight*Cap->GetShapeScale();
            if(TestTrue(TEXT("finite authored crouch settings"),FMath::IsFinite(crouch)&&crouch>=radius&&crouch<=half&&
                FMath::IsFinite(Stance->CrouchingMaxSpeed)&&FMath::IsFinite(Stance->CrouchingMaxAcceleration))){
                const FString value=FString::Printf(TEXT("radius=%.6f half=%.6f speed=%.6f accel=%.6f"),
                    radius,crouch,Stance->CrouchingMaxSpeed,Stance->CrouchingMaxAcceleration);
                stances.Add(value);++stanceComplete;
                AddInfo(FString::Printf(TEXT("C17_CROUCH_SOURCE index=%u %s active=0"),i,*value));
            }
        }
        // No actor or component writes, no movement initialization on demand.
    }
    AddInfo(FString::Printf(TEXT("C17_SOURCE_TOTAL classes=%u complete=%u distinct_standing=%d crouch_sources=%u distinct_crouch=%d admitted_profiles=0"),
        unsigned(UE_ARRAY_COUNT(Paths)),complete,standing.Num(),stanceComplete,stances.Num()));
    return TestEqual(TEXT("actual physical source rows inspected"),complete,unsigned(UE_ARRAY_COUNT(Paths)));
}
#endif
