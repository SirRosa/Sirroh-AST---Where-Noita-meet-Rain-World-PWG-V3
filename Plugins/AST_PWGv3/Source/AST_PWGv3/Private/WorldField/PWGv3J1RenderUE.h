#pragma once
#include "CoreMinimal.h"
#if PWGV3_WITH_BOX2D32
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
class AActor;
class UStaticMesh;
class UMaterialInterface;

// Isolated opt-in J1/J2 composition only; game thread owns all UObject work.
// D4 supplies fixture actor/mesh/material and calls renderer pump while gate closed.
std::unique_ptr<pwg::field::a2::J1RenderOwner> MakePWGv3J1Renderer(
    AActor& Owner,UStaticMesh& Plane,UMaterialInterface& Material,double VisualY,
    pwg::field::a2::ActiveSet Active=pwg::field::a2::ActiveSet::legacy());
pwg::field::a2::J1FieldOwner::Dispatch MakePWGv3J1TaskDispatcher();
namespace PWGv3J1UE {
    // Loads the accepted A3 isolated material and engine plane before staging.
    // Missing asset or anchor => null; no mock/fallback material.
    std::unique_ptr<pwg::j1::IRenderOwner> CreateRenderer(AActor& Owner,pwg::field::a2::ActiveSet Active=pwg::field::a2::ActiveSet::legacy());
    std::unique_ptr<pwg::field::a2::J1RenderOwner> CreateReplicaRenderer(AActor& Owner,pwg::field::a2::ActiveSet Active=pwg::field::a2::ActiveSet::legacy());
    pwg::field::a2::J1FieldOwner::Dispatch CreateDispatcher();
}
#endif
