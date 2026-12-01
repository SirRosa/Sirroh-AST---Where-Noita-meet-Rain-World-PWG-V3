#pragma once
// Inert, opt-in native candidate. No UObject subclass, actor spawn, replication,
// physics, callbacks, Tick, timers, or AST state machine. Owned explicitly by
// the common runtime on the game thread. No automatic activation.
#include "CoreMinimal.h"
#if PWGV3_WITH_BOX2D32
#include "Presentation32.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Actor.h"
namespace PWGv3Hybrid {
class FPresentation final {
    TWeakObjectPtr<AActor> Owner;
    TWeakObjectPtr<UStaticMeshComponent> Rod,Payload;
    TWeakObjectPtr<UBoxComponent> Grips[2];
    FVector RodScale=FVector::OneVector, PayloadScale=FVector::OneVector;
    d32::hybrid::Descriptor Desc;
    bool bReady=false;
    void DisableQueries();
public:
    FPresentation()=default;
    FPresentation(const FPresentation&)=delete;
    FPresentation& operator=(const FPresentation&)=delete;
    // Owner supplies existing validated mesh and already registered root.
    // Caller must invoke Shutdown at teardown before its actor is destroyed.
    bool Prepare(AActor& InOwner,UStaticMesh& Mesh,const d32::hybrid::Descriptor& InDesc,float VisualDepthCm);
    // Exact common-owner receipt projection. Does not grant query/action rights.
    bool Publish(const d32::topology::Seed& Receipt,const d32::hybrid::CommittedIdentity& Expected,d32::topology::Assembly AttachedKind);
    // No enabling API until real AST provider/semantic channel is reviewed.
    // Registered query placeholders remain NoCollision, never overlap or block.
    // GP-040 traversal/AST grip action and dynamic support must use existing owners.
    void Shutdown();
};
}

#endif // PWGV3_WITH_BOX2D32
