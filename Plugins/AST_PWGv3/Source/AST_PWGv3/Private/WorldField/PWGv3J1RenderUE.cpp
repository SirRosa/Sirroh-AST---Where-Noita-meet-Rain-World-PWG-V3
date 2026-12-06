#include "WorldField/PWGv3J1RenderUE.h"
#if PWGV3_WITH_BOX2D32
#include "WorldField/RasterA2.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "RenderCommandFence.h"
#include "TextureResource.h"
#include "Tasks/Task.h"
#include "UObject/StrongObjectPtr.h"
#include "EngineGlobals.h"

namespace {
namespace F=pwg::field;
namespace J=pwg::j1;
using R=F::a2::J1RenderOwner;
using Code=J::Code;

struct FJ1Batch final:R::Batch {
    TArray<TStrongObjectPtr<UObject>> Objects;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Components;
    TArray<TWeakObjectPtr<UTexture2D>> Textures;
    FRenderCommandFence Fence;
    bool bRemoved=false;
    int32 ExpectedOwners=0;
    void RemoveComponents(){
        if(bRemoved)return;
        check(IsInGameThread());
        for(const auto& Item:Components){
            if(auto* C=Item.Get()){
                C->SetVisibility(false);C->SetHiddenInGame(true);
                if(auto* A=C->GetOwner())A->RemoveInstanceComponent(C);
                C->DestroyComponent();
            }
        }
        bRemoved=true;
    }
    ~FJ1Batch() override {
        // Normal retirement waits nonblocking for a fence before destruction.
        // On owner teardown, registered component destruction and UObject/RHI
        // deferred cleanup remain UE-owned; never FlushRenderingCommands here.
        RemoveComponents();
    }
    void Hold(UObject* Object){Objects.Emplace(Object);}
};
class FJ1Backend final:public R::Backend {
    TWeakObjectPtr<AActor> Owner;
    TStrongObjectPtr<UStaticMesh> Plane;
    TStrongObjectPtr<UMaterialInterface> Material;
    double VisualY;
    const F::a2::ActiveSet Active;
    static FJ1Batch& As(R::Batch& b){return static_cast<FJ1Batch&>(b);}
    static bool Live(const FJ1Batch& b){
        if(b.bRemoved||b.ExpectedOwners<=0||b.Components.Num()!=b.ExpectedOwners||b.Textures.Num()!=b.ExpectedOwners)return false;
        for(const auto& Item:b.Components){
            const auto* C=Item.Get();
            if(!C||!C->IsRegistered())return false;
        }
        for(const auto& Item:b.Textures)if(!Item.IsValid())return false;
        return true;
    }
public:
    FJ1Backend(AActor& InOwner,UStaticMesh& InPlane,UMaterialInterface& InMaterial,double Y,F::a2::ActiveSet InActive):
        Owner(&InOwner),Plane(&InPlane),Material(&InMaterial),VisualY(Y),Active(std::move(InActive)){}
    J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::ResourcesReady;}
    R::Build buildHidden(const J::ContentLease& content)override{
        if(!IsInGameThread()||!content||!content->unboundPreview||!Owner.IsValid()||!Plane.Get()||!Material.Get())
            return {Code::Invalid,{}};
        auto* A=Owner.Get();
        if(!A->GetWorld()||!A->GetRootComponent()||!FMath::IsFinite(VisualY)||
           Material->GetBlendMode()!=BLEND_Masked||
           !A->GetRootComponent()->GetComponentQuat().IsIdentity()||
           !A->GetRootComponent()->GetComponentScale().Equals(FVector::OneVector))
            return {Code::Invalid,{}};
        const auto Bounds=Plane->GetBounds();
        if(!Bounds.Origin.IsNearlyZero()||Bounds.BoxExtent.X<=0||Bounds.BoxExtent.Y<=0||Bounds.BoxExtent.Z>1.0)
            return {Code::Invalid,{}};
        const auto& Config=content->unboundPreview->config();
        const double CellCm=double(Config.cellCmNumerator)/double(Config.cellCmDenominator);
        const double Span=double(Config.side)*CellCm;
        const size_t Count=size_t(Config.side)*Config.side;
        if(!Active.accepts(Config)||content->render.size()!=Active.owners().size())return {Code::Invalid,{}};
        auto batch=std::make_unique<FJ1Batch>();
        const int32 Owners=static_cast<int32>(content->render.size());
        batch->ExpectedOwners=Owners;
        batch->Objects.Reserve(3*Owners);batch->Components.Reserve(Owners);batch->Textures.Reserve(Owners);
        // Actual hidden resources are charged by bounded batch slots (at most
        // active+staged or active+retired), two 128Â˛ BGRA8 textures per slot,
        // plus two components/MIDs. RHI/driver overhead is not a measured SLA.
        const std::vector<F::a2::Tint> Colors{{7,{48,58,66,255}},{42,{43,91,137,255}}};
        auto reject=[&](Code code)->R::Build{return {code,std::move(batch)};};
        for(const auto& Packet:content->render){
            auto Pixels=F::a2::raster(Packet,Colors,Count);
            if(!Pixels.value)return reject(Code::Invalid);
            static_assert(sizeof(F::a2::Pixel)==4,"BGRA8 texture layout");
            auto* Texture=UTexture2D::CreateTransient(Config.side,Config.side,PF_B8G8R8A8);
            if(!Texture)return reject(Code::Backpressure);
            batch->Hold(Texture);batch->Textures.Add(Texture);
            auto* Platform=Texture->GetPlatformData();
            if(!Platform||Platform->Mips.Num()!=1)return reject(Code::Invalid);
            auto& Bulk=Platform->Mips[0].BulkData;
            const int64 Bytes=int64(Count*sizeof(F::a2::Pixel));
            if(Bulk.GetBulkDataSize()!=Bytes)return reject(Code::Invalid);
            void* Dest=Bulk.Lock(LOCK_READ_WRITE);
            if(!Dest){Bulk.Unlock();return reject(Code::Invalid);}
            FMemory::Memcpy(Dest,Pixels.value->data(),SIZE_T(Bytes));Bulk.Unlock();
            Texture->NeverStream=true;Texture->SRGB=true;Texture->Filter=TF_Nearest;
            Texture->AddressX=TA_Clamp;Texture->AddressY=TA_Clamp;Texture->UpdateResource();
            auto* C=NewObject<UStaticMeshComponent>(A,NAME_None,RF_Transient);
            if(!C)return reject(Code::Backpressure);
            batch->Hold(C);batch->Components.Add(C);A->AddInstanceComponent(C);
            C->SetupAttachment(A->GetRootComponent());
            C->SetMobility(EComponentMobility::Movable);C->SetStaticMesh(Plane.Get());
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetGenerateOverlapEvents(false);C->SetCanEverAffectNavigation(false);C->SetCastShadow(false);
            C->SetVisibility(false);C->SetHiddenInGame(true);
            C->SetRelativeLocation(FVector(double(Packet.localX)*CellCm+Span/2,VisualY,
                                           double(Packet.localZ)*CellCm+Span/2));
            C->SetRelativeRotation(FRotator(0,0,90));
            C->SetRelativeScale3D(FVector(Span/(2*Bounds.BoxExtent.X),Span/(2*Bounds.BoxExtent.Y),1));
            auto* MID=UMaterialInstanceDynamic::Create(Material.Get(),C);
            if(!MID)return reject(Code::Backpressure);
            batch->Hold(MID);MID->SetTextureParameterValue(TEXT("TerrainColor"),Texture);
            C->SetMaterial(0,MID);C->RegisterComponent();
            if(!C->IsRegistered())return reject(Code::Invalid);
        }
        // Render-thread fence for submitted resource initialization, not
        // GPU scanout or proof of actual pixels. Poll on later owner ticks.
        batch->Fence.BeginFence();
        return {Code::Ok,std::move(batch)};
    }
    Code pollUpload(R::Batch& b)override{
        if(!IsInGameThread())return Code::Invalid;
        auto& Batch=As(b);
        if(!Live(Batch))return Code::Stale;
        if(!Batch.Fence.IsFenceComplete())return Code::Pending;
        for(const auto& Item:Batch.Textures){
            auto* Texture=Item.Get();
            if(!Texture||!Texture->GetResource()||!Texture->GetResource()->IsInitialized())return Code::Invalid;
        }
        return Code::Ok;
    }
    Code submitVisibility(R::Batch& next,R::Batch* previous,uint64_t& submittedFrame)override{
        if(!IsInGameThread()||!Owner.IsValid())return Code::Poisoned;
        auto& N=As(next);
        if(!Live(N))return Code::Poisoned;
        if(previous&&!Live(As(*previous)))return Code::Poisoned;
        // Outside CAS, with the coordinator observer gate CLOSED.
        if(previous)for(const auto& Item:As(*previous).Components){
            auto* C=Item.Get();C->SetVisibility(false);C->SetHiddenInGame(true);
        }
        for(const auto& Item:N.Components){
            auto* C=Item.Get();C->SetHiddenInGame(false);C->SetVisibility(true);
        }
        N.Fence.BeginFence();submittedFrame=GFrameCounter;
        return Code::Ok;
    }
    Code pollVisibility(R::Batch& b)override{
        if(!IsInGameThread())return Code::Poisoned;
        auto& Batch=As(b);
        if(!Live(Batch))return Code::Poisoned;
        if(!Batch.Fence.IsFenceComplete())return Code::Pending;
        for(const auto& Item:Batch.Components){
            const auto* C=Item.Get();
            if(!C||!C->IsVisible())return Code::Poisoned;
        }
        // Still not a displayed frame. D4/J2 must establish real presentation.
        return Code::Ok;
    }
    Code beginRetire(R::Batch& b)override{
        if(!IsInGameThread())return Code::Poisoned;
        auto& Batch=As(b);
        // A rejected upload may still be in flight. Don't reuse its fence.
        if(!Batch.Fence.IsFenceComplete())return Code::Pending;
        Batch.RemoveComponents();Batch.Fence.BeginFence();return Code::Ok;
    }
    Code pollRetired(R::Batch& b)override{
        if(!IsInGameThread())return Code::Poisoned;
        return As(b).Fence.IsFenceComplete()?Code::Ok:Code::Pending;
    }
};
}
std::unique_ptr<pwg::field::a2::J1RenderOwner> MakePWGv3J1Renderer(
    AActor& Owner,UStaticMesh& Plane,UMaterialInterface& Material,double VisualY,F::a2::ActiveSet Active)
{
    if(!IsInGameThread()||!Owner.GetWorld())return {};
    return std::make_unique<pwg::field::a2::J1RenderOwner>(
        std::make_unique<FJ1Backend>(Owner,Plane,Material,VisualY,Active),Active);
}
pwg::field::a2::J1FieldOwner::Dispatch MakePWGv3J1TaskDispatcher()
{
    return [](std::function<void()> Job){
        if(!IsInGameThread()||!Job)return false;
        // No actor, UObject, world or mutable field pointer captured. Dropping
        // the task handle does not wait; mailbox carries cancellation/lifetime.
        UE::Tasks::Launch(UE_SOURCE_LOCATION,[Work=std::move(Job)](){Work();});
        return true;
    };
}
namespace PWGv3J1UE {
std::unique_ptr<pwg::field::a2::J1RenderOwner> CreateReplicaRenderer(AActor& Owner,pwg::field::a2::ActiveSet Active)
{
    if(!IsInGameThread()||!Owner.GetWorld()||!Owner.GetRootComponent())return {};
    auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/AST_PWGv3/GP030A3/M_TerrainA3.M_TerrainA3"));
    if(!Plane||!Material)return {};
    return MakePWGv3J1Renderer(Owner,*Plane,*Material,0,Active);
}
std::unique_ptr<pwg::j1::IRenderOwner> CreateRenderer(AActor& Owner,pwg::field::a2::ActiveSet Active){return CreateReplicaRenderer(Owner,Active);}
pwg::field::a2::J1FieldOwner::Dispatch CreateDispatcher(){return MakePWGv3J1TaskDispatcher();}
}
#endif
