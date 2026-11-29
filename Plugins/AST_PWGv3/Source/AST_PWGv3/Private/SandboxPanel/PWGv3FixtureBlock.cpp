#include "SandboxPanel/PWGv3FixtureBlock.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "PWGv3SandboxGameMode.h"
#include "Engine/World.h"

APWGv3FixtureBlock::APWGv3FixtureBlock()
{
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicateMovement(true);
    bAlwaysRelevant = true;
    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FixtureCube"));
    SetRootComponent(Mesh);
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetCollisionProfileName(TEXT("BlockAll"));
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetVisibility(false);
}
void APWGv3FixtureBlock::BeginPlay()
{
    Super::BeginPlay();
    FString Reason;
    bContextAllowed=APWGv3SandboxGameMode::IsIsolatedSandbox(GetWorld(),Reason);
    if (!bContextAllowed) return;
    // Load only on an actual opted-in fixture instance, not during v2 module/CDO startup.
    Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    if(auto* Rock=LoadObject<UMaterialInterface>(nullptr,TEXT("/AST_PWGv3/Materials/M_Rock.M_Rock")))
        Mesh->SetMaterial(0,Rock);
    OnRep_Active();
}
void APWGv3FixtureBlock::SetFixtureActive(bool bValue)
{
    if (!HasAuthority() || !bContextAllowed) return;
    bActive = bValue;
    OnRep_Active();
    ForceNetUpdate();
}
void APWGv3FixtureBlock::OnRep_Active()
{
    Mesh->SetVisibility(bActive && bContextAllowed);
    Mesh->SetCollisionEnabled(bActive && bContextAllowed ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}
bool APWGv3FixtureBlock::IsFixtureActive() const
{
    return bContextAllowed && bActive && Mesh && Mesh->IsVisible() &&
        Mesh->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics;
}
bool APWGv3FixtureBlock::HasUsableMesh() const
{
    return Mesh && Mesh->IsRegistered() && Mesh->GetStaticMesh() &&
        Mesh->GetStaticMesh()->GetBodySetup() != nullptr;
}
void APWGv3FixtureBlock::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(APWGv3FixtureBlock, bActive);
}
