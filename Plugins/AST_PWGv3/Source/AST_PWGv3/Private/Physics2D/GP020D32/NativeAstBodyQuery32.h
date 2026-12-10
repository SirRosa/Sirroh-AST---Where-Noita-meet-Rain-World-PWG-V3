#pragma once
// AST presentation queries only. One local shape per accepted native box,
// derived from the exact already-admitted packet, never a second solver,
// replicated object, physical collider or IK target writer.
#include "CoreMinimal.h"
#include "Physics2D/GP020Terrain/J3ClientDomain32.h"
#include "UObject/UObjectGlobals.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/EngineTypes.h"
#include "GameFramework/Actor.h"

namespace PWGv3AstBodyQuery32 {
constexpr double HalfDepth=128.; // same presentation-only Y extrusion as J1
struct FSample {
    d32::Key Body{};
    uint64 ShapeRevision=0,Tx=0,Tick=0;
    FVector Center=FVector::ZeroVector,Half=FVector::ZeroVector;
    FQuat Rotation=FQuat::Identity;
    bool Valid()const{
        return Body.id&&Body.epoch&&ShapeRevision&&Tx&&Tick&&
            !Center.ContainsNaN()&&!Half.ContainsNaN()&&!Rotation.ContainsNaN()&&Rotation.IsNormalized()&&
            Center.Y==0.&&Half.Y==HalfDepth&&Half.X>0.&&Half.Z>0.;
    }
    bool SameGeometry(const FSample& O)const{
        return Body==O.Body&&ShapeRevision==O.ShapeRevision&&Tx==O.Tx&&Half==O.Half&&
            Center.Equals(O.Center,.001)&&Rotation.Equals(O.Rotation,1.e-6);
    }
    FTransform Transform(const FBoxSphereBounds& Bounds)const{
        const FVector Scale=Half/Bounds.BoxExtent;
        return FTransform(Rotation,Center-Rotation.RotateVector(Bounds.Origin*Scale),Scale);
    }
};
// Call only AFTER nativeFrontVisualAnchor has proved this exact packet,
// action, closure, roster, native target and live binding. Additional shape
// checks are presentation checks, not a way to admit a gameplay action.
inline std::optional<FSample> FromAccepted(const d32::terrain::j3::TerrainActionDependency& Offer,
    const pwg::traversal::Anchor& Anchor,const d32::wire::Packet& Packet){
    namespace T=pwg::traversal;
    using Shape=d32::topology::Shape;
    if(!Offer.nativeFront||!Anchor.valid())return {};
    const auto& Target=*Offer.nativeFront;
    if(!Target.valid()||Target.ref.source!=T::Source::Body||Target.ref.feature!=1||
       Target.body.epoch!=Packet.seed.epoch)return {};
    const auto Owner=std::find_if(Packet.seed.objectOwners.begin(),Packet.seed.objectOwners.end(),
        [&](const auto& O){return O.key==Target.body;});
    const auto Body=std::find_if(Packet.seed.bodies.begin(),Packet.seed.bodies.end(),
        [&](const auto& O){return O.key==Target.body;});
    if(Owner==Packet.seed.objectOwners.end()||Body==Packet.seed.bodies.end()||
       Owner->shapeRevision!=Target.shapeRevision||Owner->ledgeCapabilities!=Target.capabilities||
       (Owner->shape!=Shape::Box&&Owner->shape!=Shape::StaticBox)||Body->shape!=Owner->shape||Body->noContacts||
       Body->half.x!=Owner->half.x||Body->half.z!=Owner->half.z||
       std::abs(Target.localAnchor.x)>Owner->half.x+.001||std::abs(Target.localAnchor.z-Owner->half.z)>.001||
       !FMath::IsFinite(Body->pose.angle))return {};
    FSample S;
    S.Body=Target.body;S.ShapeRevision=Target.shapeRevision;S.Tx=Target.activation.content.nextTx;S.Tick=Packet.seed.frame;
    S.Center=FVector(Body->pose.p.x,0,Body->pose.p.z);
    S.Half=FVector(Owner->half.x,HalfDepth,Owner->half.z);
    // Box2D X/Z rotation: x'=cos*x-sin*z, z'=sin*x+cos*z.
    S.Rotation=FQuat(FVector(0,-1,0),double(Body->pose.angle));
    if(!S.Valid())return {};
    const FVector P=S.Center+S.Rotation.RotateVector(FVector(Target.localAnchor.x,0,Target.localAnchor.z));
    const FVector N=S.Rotation.RotateVector(FVector::UpVector);
    if(!P.Equals(FVector(Anchor.x,0,Anchor.z),.01)||!N.Equals(FVector(Anchor.nx,0,Anchor.nz),.0001))return {};
    return S;
}
struct FRecord {
    TWeakObjectPtr<AActor> Presenter;
    d32::Key Body{};
    TWeakObjectPtr<UStaticMeshComponent> Component;
    TMap<const void*,FSample> Consumers;
    bool bConflict=false;
    void Disable(){
        if(auto* C=Component.Get())if(C->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    ~FRecord(){
        if(auto* C=Component.Get();IsInGameThread()&&IsValid(C)){
            Disable();
            if(auto* A=Presenter.Get())A->RemoveInstanceComponent(C);
            C->DestroyComponent();
        }
    }
    bool Reconcile(){
        if(!IsInGameThread())return false;
        auto* A=Presenter.Get();
        if(!IsValid(A)||A->IsActorBeingDestroyed()||!Consumers.Num()){Disable();return false;}
        const FSample* S=nullptr;
        for(const auto& P:Consumers){
            if(!P.Value.Valid()||P.Value.Body!=Body||(S&&!S->SameGeometry(P.Value))){
                Disable();
                if(!bConflict)UE_LOG(LogTemp,Warning,TEXT("GP040_AST_BODY_QUERY_CONFLICT body=%llu consumers=%d"),
                    (unsigned long long)Body.id,Consumers.Num());
                bConflict=true;return false;
            }
            if(!S||P.Value.Tick>S->Tick)S=&P.Value;
        }
        bConflict=false;
        const auto Channel=UEngineTypes::ConvertToCollisionChannel(TraceTypeQuery1);
        // Same original rig channel as the existing J1 contour bridge.
        if(Channel==ECC_MAX||Channel==ECC_Pawn||Channel==ECC_WorldStatic||Channel==ECC_WorldDynamic){
            Disable();return false;
        }
        auto* C=Component.Get();
        auto* Asset=C?C->GetStaticMesh().Get():LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
        if(!Asset||!Asset->GetBodySetup()){Disable();return false;}
        const auto Bounds=Asset->GetBounds();
        // This is the known 100cm engine cube, not arbitrary authored
        // geometry inferred from a bounding box. Never modify its asset.
        if(!Bounds.Origin.Equals(FVector::ZeroVector,.001)||
           !Bounds.BoxExtent.Equals(FVector(50,50,50),.001)){Disable();return false;}
        const auto Desired=S->Transform(Bounds);
        if(!IsValid(C)){
            const FName BaseName(*FString::Printf(TEXT("PWGv3AstNativeBodyQuery_%llu_%llu"),
                (unsigned long long)Body.epoch,(unsigned long long)Body.id));
            C=NewObject<UStaticMeshComponent>(A,MakeUniqueObjectName(A,UStaticMeshComponent::StaticClass(),BaseName),RF_Transient);
            if(!C)return false;
            C->ComponentTags.Add(TEXT("PWGv3AstNativeBodyQuery"));
            C->SetMobility(EComponentMobility::Movable);C->SetStaticMesh(Asset);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetCollisionObjectType(ECC_WorldDynamic);
            C->SetCollisionResponseToAllChannels(ECR_Ignore);C->SetCollisionResponseToChannel(Channel,ECR_Block);
            C->SetGenerateOverlapEvents(false);C->SetCanEverAffectNavigation(false);C->SetIsReplicated(false);
            C->SetCastShadow(false);C->SetHiddenInGame(true);C->SetVisibility(false);
            C->SetWorldTransform(Desired);
            A->AddInstanceComponent(C);C->RegisterComponent();
            Component=C;
            UE_LOG(LogTemp,Display,TEXT("GP040_AST_BODY_QUERY_CREATE body=%llu revision=%llu tx=%llu tick=%llu channel=%d component=%s center=%s half=%s registered=%d"),
                (unsigned long long)Body.id,(unsigned long long)S->ShapeRevision,(unsigned long long)S->Tx,
                (unsigned long long)S->Tick,int32(Channel),*GetNameSafe(C),*S->Center.ToString(),*S->Half.ToString(),int32(C->IsRegistered()));
        }
        if(!C->IsRegistered()||C->IsSimulatingPhysics()){Disable();return false;}
        if(!C->GetComponentTransform().Equals(Desired,.000001))C->SetWorldTransform(Desired,false,nullptr,ETeleportType::TeleportPhysics);
        if(C->GetCollisionEnabled()!=ECollisionEnabled::QueryOnly)C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        return C->IsRegistered()&&C->GetCollisionEnabled()==ECollisionEnabled::QueryOnly;
    }
};
inline TSharedPtr<FRecord> Acquire(AActor& Presenter,d32::Key Body){
    // Weak registry: lifetime is the existing accepted presentation lease.
    // No persistent actor or object for each world cell/edge.
    static TArray<TWeakPtr<FRecord>> Registry;
    for(int32 I=Registry.Num()-1;I>=0;--I){
        auto R=Registry[I].Pin();
        if(!R){Registry.RemoveAtSwap(I);continue;}
        if(R->Presenter.Get()==&Presenter&&R->Body==Body)return R;
    }
    auto R=MakeShared<FRecord>();R->Presenter=&Presenter;R->Body=Body;Registry.Add(R);return R;
}
struct FLease {
    TSharedPtr<FRecord> Record;
    FLease()=default;
    FLease(const FLease&)=delete;
    FLease& operator=(const FLease&)=delete;
    ~FLease(){Release();}
    void Release(){
        if(!Record)return;
        Record->Consumers.Remove(this);
        if(Record->Consumers.Num())Record->Reconcile();
        else Record->Disable();
        Record.Reset();
    }
    bool Publish(AActor* Presenter,const std::optional<FSample>& S){
        if(!IsInGameThread())return false;
        if(!IsValid(Presenter)||!S||!S->Valid()){Release();return false;}
        if(Record&&(Record->Presenter.Get()!=Presenter||Record->Body!=S->Body))Release();
        if(!Record)Record=Acquire(*Presenter,S->Body);
        Record->Consumers.Add(this,*S);
        return Record->Reconcile();
    }
};
}
