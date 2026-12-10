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
#if PWGV3_WITH_BOX2D32 && WITH_EDITOR
#include "Physics2D/GP020Terrain/J3ClientDomain32.h"

// CP654: native standalone stance seam. The source dimensions are read
// from the actual original pawn, not from receipt bytes or test defaults.
// Direct commands only in the isolated native automation fixture; never
// delivered to live gameplay, Mover, user input, or Joint owner.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040StanceBoundary,"PWGv3.GP040.C17.StandaloneStanceBoundary",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040StanceBoundary::RunTest(const FString&){
    namespace D=d32;namespace C=d32::terrain::j3;namespace W=d32::wire;
#define SC(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    auto* GIClass=LoadClass<UGameInstance>(nullptr,TEXT("/AST_StateManager/Blueprints/Instance/AST_GameInstance.AST_GameInstance_C"));
    auto* PawnClass=LoadClass<APawn>(nullptr,TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C"));
    SC(GIClass&&PawnClass&&GEngine);
    auto* Scene=UWorld::CreateWorld(EWorldType::Game,false);SC(Scene);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Scene);
    ON_SCOPE_EXIT {Scene->SetGameInstance(nullptr);Scene->DestroyWorld(false);GEngine->DestroyWorldContext(Scene);};
    Scene->SetGameInstance(NewObject<UGameInstance>(GetTransientPackage(),GIClass));
    FActorSpawnParameters spawn;spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const auto* pawn=Scene->SpawnActor<APawn>(PawnClass,FVector::ZeroVector,FRotator::ZeroRotator,spawn);
    SC(pawn&&!pawn->HasActorBegunPlay()&&!pawn->GetController());
    const auto* cap=pawn->FindComponentByClass<UCapsuleComponent>();
    const auto* mover=pawn->FindComponentByClass<UMoverComponent>();
    const auto* stance=mover?mover->FindSharedSettings<UStanceSettings>():nullptr;
    const auto* common=mover?mover->FindSharedSettings<UCommonLegacyMovementSettings>():nullptr;
    SC(cap&&stance&&common);
    const float r=cap->GetScaledCapsuleRadius(),stand=cap->GetScaledCapsuleHalfHeight();
    const float crouch=stance->CrouchHalfHeight*cap->GetShapeScale();
    SC(std::isfinite(r)&&std::isfinite(stand)&&std::isfinite(crouch)&&r<crouch&&crouch<stand);
    // 80kg is the existing J3 native participant mass contract.
    constexpr float mass=80;
    const D::Key floor{9,1},p1{9,2},p2{9,3};
    D::World world(9);
    SC(world.chainSegment(floor,{1100,0},{1000,0},{-1000,0},{-1100,0}));
    SC(world.capsule(p1,{-300,stand+1},r,stand,mass)&&world.capsule(p2,{300,stand+1},r,stand,mass));
    SC(world.setPawn(p1)&&world.setPawn(p2));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,100);
    std::vector<D::Event> events;
    for(unsigned i=0;i<60;++i)SC(clock.advance(clock.nextNative(),events));
    SC(world.ground(p1).support==floor&&world.ground(p2).support==floor);
    auto capture=[&](){
        D::topology::Registry reg;reg.geometryRevision=1;reg.originId=1;reg.terrain={floor};reg.bodies={p1,p2};
        reg.members={{1,1,p1,0,D::Input{p1,0,0,false},0},{2,1,p2,0,D::Input{p2,0,0,false},0}};
        return D::topology::AuthorityReceipt::capture(clock,reg,1);
    };
    const auto old=capture();SC(old);
    const C::Roster standing{{{1,1,p1,r,stand,mass},{2,1,p2,r,stand,mass}}};
    auto crouched=standing;crouched[0].half=crouch;
    SC(C::matchesRoster(*old,standing,1)&&!C::matchesRoster(*old,crouched,1));
    const auto rev=world.rev(),high=world.highWater(),begin=world.tick();
    const auto before=world.pose(p1);
    D::Command shrink{D::Command::ResizePawnCapsule,p1};shrink.half={r,stand};shrink.value=crouch;
    D::Command grow{D::Command::ResizePawnCapsule,p1};grow.half={r,crouch};grow.value=stand;
    SC(clock.advanceWithStance(clock.nextNative(),events,{shrink},nullptr,nullptr));
    const auto low=capture();SC(low&&world.rev()==rev+1&&world.highWater()==high&&world.bindingValid(p1));
    const auto after=world.pose(p1);
    SC(std::abs((after.p.z-crouch)-(before.p.z-stand))<.2f&&std::abs(after.p.x-before.p.x)<.01f);
    SC(std::abs(low->bodies[0].mass-old->bodies[0].mass)<.01f&&
       std::abs(low->bodies[0].half.z-crouch)<.01f&&
       C::matchesRoster(*low,crouched,1)&&!C::matchesRoster(*low,standing,1));
    SC(!W::identityTransition(*low,*old));
    // Both receipts are individually reconstructible, but that is NOT a
    // valid same-session structural transition. Existing wire gate must
    // reject it even with a caller-provided matching trusted packet.
    auto frozen=D::topology::FrozenDomain::fromAuthority(*low);
    SC(frozen&&frozen->binding(p1)&&frozen->receipt().frame==low->frame);
    SC(std::abs(frozen->receipt().bodies[0].half.z-crouch)<.01f);
    // Isolated codec fixture stamp only, not a canonical J1 field proof.
    W::GeometryStamp stamp{17,1,1,1,1};stamp.digest[0]=1;
    const W::Packet first{stamp,*old,{}},second{stamp,*low,{}};
    const auto b0=W::encode(first),b1=W::encode(second);SC(b0&&b1);
    W::Gate gate;
    SC(gate.commit(*b0,first,W::Admission::RequiresReseed));
    SC(gate.inspect(*b1,second)==W::Admission::Rejected&&gate.receipt()->seed.frame==old->frame);
    std::vector<uint64_t> expected{world.stateHash()};
    for(unsigned i=0;i<12;++i){SC(clock.advance(clock.nextNative(),events));expected.push_back(world.stateHash());}
    const auto crouchFeet=world.pose(p1).p.z-crouch;
    SC(clock.advanceWithStance(clock.nextNative(),events,{grow},nullptr,nullptr));
    expected.push_back(world.stateHash());
    const auto raised=capture();SC(raised&&world.rev()==rev+2&&world.highWater()==high);
    SC(C::matchesRoster(*raised,standing,1)&&!C::matchesRoster(*raised,crouched,1)&&!W::identityTransition(*raised,*low));
    SC(std::abs(world.pose(p1).p.z-stand-crouchFeet)<.2f&&std::abs(raised->bodies[0].mass-old->bodies[0].mass)<.01f);
    for(unsigned i=0;i<12;++i){SC(clock.advance(clock.nextNative(),events));expected.push_back(world.stateHash());}
    std::vector<uint64_t> replay;
    SC(session.correct(begin+1,D::Input{p1,0,0,false},&replay)&&replay==expected);
    SC(clock.healthy()&&world.rev()==rev+2&&world.highWater()==high&&world.bindingValid(p1)&&world.bindingValid(p2));
    SC(world.stateHash()==expected.back());
    AddInfo(FString::Printf(TEXT("C17_STANCE_SEAM radius=%.6f stand=%.6f crouch=%.6f speed_stand=%.6f speed_crouch=%.6f feet_shrink_error=%.6f replay=%u revision_delta=2 roster_deny=2 identity_deny=2 wire_deny=1 frozen_low=1 joint_admission=0"),
        r,stand,crouch,common->MaxSpeed,stance->CrouchingMaxSpeed,std::abs((after.p.z-crouch)-(before.p.z-stand)),unsigned(replay.size())));
#undef SC
    return true;
}
#endif
#endif
