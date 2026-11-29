#include "SandboxPanel/PWGv3FixtureBlock.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

APWGv3FixtureBlock::APWGv3FixtureBlock()
{
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicateMovement(true);
    bAlwaysRelevant = true;
    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FixtureCube"));
    SetRootComponent(Mesh);
    Mesh->SetMobility(EComponentMobility::Movable);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded()) Mesh->SetStaticMesh(Cube.Object);
    // Existing A material, no changes to A assets. Mesh default is a visible fallback.
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Rock(TEXT("/AST_PWGv3/Materials/M_Rock.M_Rock"));
    if (Rock.Succeeded()) Mesh->SetMaterial(0, Rock.Object);
    Mesh->SetCollisionProfileName(TEXT("BlockAll"));
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetVisibility(false);
}
void APWGv3FixtureBlock::SetFixtureActive(bool bValue)
{
    if (!HasAuthority()) return;
    bActive = bValue;
    OnRep_Active();
    ForceNetUpdate();
}
void APWGv3FixtureBlock::OnRep_Active()
{
    Mesh->SetVisibility(bActive);
    Mesh->SetCollisionEnabled(bActive ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}
bool APWGv3FixtureBlock::IsFixtureActive() const
{
    return bActive && Mesh && Mesh->IsVisible() &&
        Mesh->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics;
}
bool APWGv3FixtureBlock::HasUsableMesh() const
{
    return Mesh && Mesh->IsRegistered() && Mesh->GetStaticMesh() &&
        Mesh->GetStaticMesh()->GetBodySetup() != nullptr;
}
void APWGv3FixtureBlock::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const
{
    Super::GetLifetimeReplicatedProps(Out);
    DOREPLIFETIME(APWGv3FixtureBlock, bActive);
}
