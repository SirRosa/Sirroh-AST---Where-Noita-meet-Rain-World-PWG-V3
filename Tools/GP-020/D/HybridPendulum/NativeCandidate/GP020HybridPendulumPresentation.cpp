#include "CoreMinimal.h"
#if PWGV3_WITH_BOX2D32
#include "GP020HybridPendulumPresentation.h"
#include "Engine/StaticMesh.h"
namespace PWGv3Hybrid {
namespace {
FTransform PoseTransform(const d32::Pose& P,const FVector& Scale){
    return FTransform(FQuat(FVector(0,1,0),-P.angle),FVector(P.p.x,0,P.p.z),Scale);
}
bool Inert(const UPrimitiveComponent* C){
    return IsValid(C)&&C->IsRegistered()&&!C->IsSimulatingPhysics()&&
           C->GetCollisionEnabled()==ECollisionEnabled::NoCollision&&
           !C->GetGenerateOverlapEvents()&&!C->GetIsReplicated()&&
           !C->IsComponentTickEnabled();
}
void ConfigureInert(UPrimitiveComponent& C){
    // Configure BEFORE RegisterComponent. No collision or replication writers.
    C.SetMobility(EComponentMobility::Movable);
    C.SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C.SetCollisionResponseToAllChannels(ECR_Ignore);
    C.SetGenerateOverlapEvents(false);
    C.SetSimulatePhysics(false);
    C.SetEnableGravity(false);
    C.SetIsReplicated(false);
    C.PrimaryComponentTick.bCanEverTick=false;
    C.SetComponentTickEnabled(false);
    C.SetAbsolute(true,true,true);
}
template<class T> T* NewPart(AActor& A){
    auto* C=NewObject<T>(&A,NAME_None,RF_Transient);
    if(!C)return nullptr;
    ConfigureInert(*C);
    C->SetupAttachment(A.GetRootComponent());
    return C;
}
}
void FPresentation::DisableQueries(){
    for(auto& P:Grips)if(auto* C=P.Get()){
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCollisionResponseToAllChannels(ECR_Ignore);
        C->SetGenerateOverlapEvents(false);
    }
}
bool FPresentation::Prepare(AActor& A,UStaticMesh& Mesh,const d32::hybrid::Descriptor& D,float Depth){
    if(!IsInGameThread()||bReady||Owner.IsValid()||!IsValid(&A)||!IsValid(&Mesh)||
       !A.GetRootComponent()||!A.GetRootComponent()->IsRegistered()||!D.rodContact||
       !d32::hybrid::validDescriptor(D)||!FMath::IsFinite(Depth)||Depth<=0||Depth>1000)return false;
    const auto Bounds=Mesh.GetBounds();
    if(Bounds.Origin.ContainsNaN()||Bounds.BoxExtent.ContainsNaN()||
       !Bounds.Origin.IsNearlyZero(.01)||Bounds.BoxExtent.GetMin()<=.01)return false;
    auto Layout=d32::hybrid::describe(D);if(!Layout)return false;
    Owner=&A;Desc=D;
    RodScale=FVector(D.rodHalf.x/Bounds.BoxExtent.X,Depth*.5/Bounds.BoxExtent.Y,D.rodHalf.z/Bounds.BoxExtent.Z);
    PayloadScale=FVector(D.payloadHalf.x/Bounds.BoxExtent.X,Depth*.5/Bounds.BoxExtent.Y,D.payloadHalf.z/Bounds.BoxExtent.Z);
    auto* R=NewPart<UStaticMeshComponent>(A);Rod=R;
    auto* P=NewPart<UStaticMeshComponent>(A);Payload=P;
    if(!R||!P){Shutdown();return false;}
    R->SetStaticMesh(&Mesh);P->SetStaticMesh(&Mesh);
    R->SetWorldTransform(PoseTransform(Layout->bodies[1].pose,RodScale));
    P->SetWorldTransform(PoseTransform(Layout->bodies[2].pose,PayloadScale));
    // Hidden until common receipt publication; do not expose a failed candidate.
    R->SetVisibility(false);P->SetVisibility(false);
    for(auto& C:Grips){
        auto* Box=NewPart<UBoxComponent>(A);C=Box;
        if(!Box){Shutdown();return false;}
        Box->InitBoxExtent(FVector(5,Depth*.5,5));
        Box->SetHiddenInGame(true);
    }
    for(UPrimitiveComponent* C:{static_cast<UPrimitiveComponent*>(R),static_cast<UPrimitiveComponent*>(P),
            static_cast<UPrimitiveComponent*>(Grips[0].Get()),static_cast<UPrimitiveComponent*>(Grips[1].Get())}){
        ConfigureInert(*C); // also after mesh assignment, before registration
        A.AddInstanceComponent(C);C->RegisterComponent();
        if(!Inert(C)){Shutdown();return false;}
    }
    bReady=true;return true;
}
bool FPresentation::Publish(const d32::topology::Seed& Receipt,const d32::hybrid::CommittedIdentity& Expected,d32::topology::Assembly AttachedKind){
    if(!IsInGameThread()||!bReady)return false;
    auto* R=Rod.Get();auto* P=Payload.Get();
    auto Pair=d32::hybrid::projectCommitted(Desc,Receipt,Expected,AttachedKind);
    if(!Owner.IsValid()||!Inert(R)||!Inert(P)||!Inert(Grips[0].Get())||!Inert(Grips[1].Get())){
        Shutdown();return false; // remove only our own invalidated components
    }
    if(!Pair){
        DisableQueries();if(IsValid(R))R->SetVisibility(false);if(IsValid(P))P->SetVisibility(false);return false;
    }
    // Both transforms from a single committed owner receipt. Visual only;
    // no collision motion, no RepMovement or write back to a solver.
    R->SetWorldTransform(PoseTransform(Pair->rod,RodScale));
    P->SetWorldTransform(PoseTransform(Pair->payload,PayloadScale));
    const auto Local=d32::hybrid::gripLocal(Desc);
    for(int I=0;I<2;++I){
        // Use the canonical received angle, not a second solver approximation.
        const FQuat Q(FVector(0,1,0),-Pair->payload.angle);
        const FVector Center(Pair->payload.p.x,0,Pair->payload.p.z);
        Grips[I]->SetWorldTransform(FTransform(Q,Center+Q.RotateVector(FVector(Local[I].x,0,Local[I].z))));
    }
    R->SetVisibility(true);P->SetVisibility(true);return true;
}
void FPresentation::Shutdown(){
    if(!IsInGameThread())return;
    DisableQueries();bReady=false;
    for(auto& C:Grips){if(auto* X=C.Get())X->DestroyComponent();C.Reset();}
    if(auto* X=Payload.Get())X->DestroyComponent();Payload.Reset();
    if(auto* X=Rod.Get())X->DestroyComponent();Rod.Reset();
    Owner.Reset();
}
}

#endif // PWGV3_WITH_BOX2D32
