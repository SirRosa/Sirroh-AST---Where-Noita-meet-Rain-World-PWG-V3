#include "WorldField/PWGv3J1RenderUE.h"
#if PWGV3_WITH_BOX2D32
#include "WorldField/RasterA2.h"
#include "WorldField/Visual/PreparedStyleA.h"
#include "WorldField/Visual/SceneModeUE.h"
#include "Physics2D/GP020Terrain/F6MetricsUE.h"
#include "Physics2D/PWGv3ContinuousStepPresentation.h"
#include "Physics2D/PWGv3DynamicPlayground.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include <atomic>
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "MeshDescription.h"
#include "MeshDescriptionBuilder.h"
#include "StaticMeshAttributes.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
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
    std::shared_ptr<F::visual::PreparedStyle> Style;
    bool bUploadStarted=false,bF6UploadLogged=false;
    double F6UploadStart=0.;uint64_t F6Tx=0;size_t F6Bytes=0;
    TArray<TStrongObjectPtr<UObject>> Objects;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Components;
    TArray<TWeakObjectPtr<UTexture2D>> Textures;
    // Query-only projection of the SAME canonical geometry packet. No new actor,
    // solver body, movement collision, or per-cell components.
    TWeakObjectPtr<UStaticMeshComponent> AstQuery;
    bool bAstQueryExpected=false;
    uint64 AstQueryTx=0,AstQueryRuns=0;
    bool bWorldCookProbe=false;
    FVector AstProbeLocal=FVector::ZeroVector;
    FVector AstProbeNormal=FVector::UpVector;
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
        if(auto* C=AstQuery.Get()){
            const bool Perf=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FieldPerf"));
            const double Start=Perf?FPlatformTime::Seconds():0.;
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            if(auto* A=C->GetOwner())A->RemoveInstanceComponent(C);
            C->DestroyComponent();
            if(Perf)UE_LOG(LogTemp,Display,TEXT("GP040_AST_QUERY_RETIRE tx=%llu runs=%llu registered=%d ms=%.6f"),
                (unsigned long long)AstQueryTx,(unsigned long long)AstQueryRuns,int32(C->IsRegistered()),(FPlatformTime::Seconds()-Start)*1000.);
        }
        AstQuery.Reset();bRemoved=true;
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
    const bool bStyled,bGuidedV2;
    static FJ1Batch& As(R::Batch& b){return static_cast<FJ1Batch&>(b);}
    static bool Live(const FJ1Batch& b){
        if(b.bRemoved||b.ExpectedOwners<=0||b.Components.Num()!=b.ExpectedOwners||b.Textures.Num()!=b.ExpectedOwners)return false;
        for(const auto& Item:b.Components){
            const auto* C=Item.Get();
            if(!C||!C->IsRegistered())return false;
        }
        for(const auto& Item:b.Textures)if(!Item.IsValid())return false;
        if(b.bAstQueryExpected&&(!b.AstQuery.IsValid()||!b.AstQuery->IsRegistered()))return false;
        return true;
    }
public:
    FJ1Backend(AActor& InOwner,UStaticMesh& InPlane,UMaterialInterface& InMaterial,double Y,F::a2::ActiveSet InActive,bool Styled,bool GuidedV2):
        Owner(&InOwner),Plane(&InPlane),Material(&InMaterial),VisualY(Y),Active(std::move(InActive)),bStyled(Styled),bGuidedV2(GuidedV2){}
    J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::ResourcesReady;}
    uint32_t styleVersion()const noexcept override{return !bStyled?0:bGuidedV2?F::visual::GuidedV2StyleVersion:
        (PWGv3Visual::ShowcaseScope()&&Active.side()==256?F::visual::ShowcaseFineStyleVersion:F::visual::StyleVersion);}
    std::optional<J::RenderTexel> sample(const R::Batch& b,double x,double z)const noexcept override{
        if(!IsInGameThread()||!bStyled)return {};
        const auto& Batch=static_cast<const FJ1Batch&>(b);
        return Live(Batch)&&Batch.Style?Batch.Style->sample(x,z):std::nullopt;
    }
private:
    // The authored CR_ParkourIK uses complex sphere sweeps on TraceTypeQuery1.
    // J1 render quads have no collision: expose the exact already-admitted
    // contour runs, extruded only in presentation Y. Preserve original rig,
    // native physical owner and all other channels. Built once per J1 batch.
    static bool BuildAstQuery(FJ1Batch& Batch,AActor& A,const J::ContentLease& Content,const F::a2::ActiveSet& Active){
        const bool ExplicitNative=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NativeAstVisual"));
        // NP11 already has a closed development/role/profile admission policy.
        // Auto-enable only its two verified field sizes, not NP9 product,
        // unrelated GP040 traversal hooks, arbitrary worlds or other solvers.
        bool VerifiedProfile=false;
        if(Content&&Content->unboundPreview){
            const auto& Cfg=Content->unboundPreview->config();
            const double CellCm=Cfg.cellCmDenominator?double(Cfg.cellCmNumerator)/double(Cfg.cellCmDenominator):0.;
            VerifiedProfile=(Cfg.side==128&&CellCm==10.)||(Cfg.side==256&&CellCm==5.);
        }
        const bool DefaultNP11=VerifiedProfile&&PWGv3ContinuousStep::NetworkRequested();
        // Product NP9 already requests this bridge explicitly. Correct only
        // its cooking, without adding any admission or traversal capability.
        const bool DefaultProductCook=VerifiedProfile&&ExplicitNative&&
            APWGv3DynamicPlayground::GP050ProductRequested()&&APWGv3DynamicPlayground::TraversalNPProtocolRequested()==9;
        if(!ExplicitNative&&!DefaultNP11)return true;
        const bool BasinAst=Active.isGuidedBasinLocal()&&ExplicitNative&&A.GetNetMode()==NM_Standalone&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinAstQuery"))&&
            FParse::Param(FCommandLine::Get(),TEXT("SirrohDeveloperNoSave"));
        const bool BasinAfterCut=BasinAst&&Content&&Content->id.baseTx==1&&Content->id.nextTx==2&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinMutationTrial"));
        if(!Content||Content->geometry.size()!=Content->owners.size()||
           (Active.isGuidedBasinLocal()?(!BasinAst||Content->owners.size()!=Active.owners().size()||!Content->totalRuns||
                Content->totalRuns>Active.maxRuns()||(!BasinAfterCut&&
                    (Content->id.nextTx!=1||Content->totalRuns!=Active.guidedInitialRuns()))):Content->totalRuns>512))return false;
        if(!Content->totalRuns)return true;
        const double Start=FPlatformTime::Seconds();
        constexpr double HalfDepth=128.; // presentation-only extrusion; hand width fits within this slab
        FMeshDescription Desc;FStaticMeshAttributes Attrs(Desc);Attrs.Register();
        FMeshDescriptionBuilder Builder;Builder.SetMeshDescription(&Desc);Builder.SetNumUVLayers(1);
        const auto Group=Builder.AppendPolygonGroup(TEXT("PWGAstQuery"));
        const bool WorldCook=DefaultNP11||DefaultProductCook||BasinAst||FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ContourWorldCook"));
        if(DefaultNP11||DefaultProductCook)UE_LOG(LogTemp,Display,TEXT("GP050_CONTOUR_DEFAULT tx=%llu np=%d explicit_native=%d explicit_cook=%d"),
            (unsigned long long)Content->id.nextTx,DefaultNP11?11:9,int32(ExplicitNative),int32(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ContourWorldCook"))));
        size_t Count=0;
        for(const auto& Packet:Content->geometry)for(const auto& Run:Packet.runs){
            if(++Count>Content->totalRuns||Run.direction>3)return false;
            const FVector P(Run.a.x*100.,0,Run.a.z*100.),Q(Run.b.x*100.,0,Run.b.z*100.);
            if(P.ContainsNaN()||Q.ContainsNaN()||P.Equals(Q))return false;
            const FVector N=FVector::CrossProduct(FVector::YAxisVector,Q-P).GetSafeNormal();
            if(WorldCook&&!Batch.bWorldCookProbe&&FMath::Abs(P.Z-Q.Z)<.001&&FMath::Abs(Q.X-P.X)>4.){
                Batch.bWorldCookProbe=true;Batch.AstProbeLocal=(P+Q)*.5;Batch.AstProbeNormal=N;
            }
            const auto V0=Builder.AppendVertex(P-FVector(0,HalfDepth,0));
            const auto V1=Builder.AppendVertex(P+FVector(0,HalfDepth,0));
            const auto V2=Builder.AppendVertex(Q+FVector(0,HalfDepth,0));
            const auto V3=Builder.AppendVertex(Q-FVector(0,HalfDepth,0));
            auto Inst=[&](FVertexID V,FVector2D UV){
                const auto I=Builder.AppendInstance(V);Builder.SetInstanceUV(I,UV);
                Builder.SetInstanceTangentSpace(I,N,FVector::YAxisVector,1.);
                Builder.SetInstanceColor(I,FVector4f(1,1,1,1));return I;
            };
            // UE triangle convention; two-sided complex query covers both approach directions.
            Builder.AppendTriangle(Inst(V0,{0,0}),Inst(V1,{1,0}),Inst(V2,{1,1}),Group);
            Builder.AppendTriangle(Inst(V0,{0,0}),Inst(V2,{1,1}),Inst(V3,{0,1}),Group);
        }
        if(Count!=Content->totalRuns)return false;
        // In packaged Game, BodySetup runtime cooking is conditional on
        // its owning mesh resolving a game UWorld. A transient-package
        // outer has no world: registration alone can hide an empty body.
        auto* Mesh=NewObject<UStaticMesh>(WorldCook?static_cast<UObject*>(&A):static_cast<UObject*>(GetTransientPackage()),NAME_None,RF_Transient);
        if(WorldCook&&Mesh&&Mesh->GetWorld()!=A.GetWorld())return false;
        if(!Mesh)return false;
        Batch.Hold(Mesh);Mesh->bAllowCPUAccess=true;
        Mesh->GetStaticMaterials().Add(FStaticMaterial(nullptr,TEXT("PWGAstQuery")));
        UStaticMesh::FBuildMeshDescriptionsParams Params;Params.bMarkPackageDirty=false;
        Params.bBuildSimpleCollision=false;Params.bFastBuild=true;Params.bAllowCpuAccess=true;
        TArray<const FMeshDescription*> Descriptions;Descriptions.Add(&Desc);
        if(!Mesh->BuildFromMeshDescriptions(Descriptions,Params)||!Mesh->GetBodySetup())return false;
        auto* Body=Mesh->GetBodySetup();Body->CollisionTraceFlag=CTF_UseComplexAsSimple;
        Body->bDoubleSidedGeometry=true;
        if(WorldCook)Body->InvalidatePhysicsData();
        Body->CreatePhysicsMeshes();
        if(WorldCook){
            UE_LOG(LogTemp,Display,TEXT("GP050_CONTOUR_COOK tx=%llu gameworld=%d trimeshes=%d"),
                (unsigned long long)Content->id.nextTx,int32(Mesh->GetWorld()&&Mesh->GetWorld()->IsGameWorld()),Body->TriMeshGeometries.Num());
            if(Body->TriMeshGeometries.IsEmpty())return false;
        }
        auto* C=NewObject<UStaticMeshComponent>(&A,NAME_None,RF_Transient);
        if(!C)return false;
        Batch.Hold(C);Batch.AstQuery=C;Batch.bAstQueryExpected=true;
        Batch.AstQueryTx=Content->id.nextTx;Batch.AstQueryRuns=Count;
        C->ComponentTags.Add(TEXT("PWGv3AstQuery"));
        A.AddInstanceComponent(C);
        C->SetupAttachment(A.GetRootComponent());C->SetMobility(EComponentMobility::Movable);
        C->SetStaticMesh(Mesh);C->SetIsReplicated(false);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCollisionObjectType(ECC_WorldStatic);
        const auto Channel=UEngineTypes::ConvertToCollisionChannel(TraceTypeQuery1);
        if(Channel==ECC_MAX||Channel==ECC_Pawn)return false;
        C->SetCollisionResponseToAllChannels(ECR_Ignore);C->SetCollisionResponseToChannel(Channel,ECR_Block);
        C->SetGenerateOverlapEvents(false);C->SetCanEverAffectNavigation(false);C->SetCastShadow(false);
        C->SetHiddenInGame(true);C->SetVisibility(false);C->RegisterComponent();
        UE_LOG(LogTemp,Display,TEXT("GP040_AST_QUERY_BUILD tx=%llu runs=%llu channel=%d ms=%.3f registered=%d"),
            (unsigned long long)Content->id.nextTx,(unsigned long long)Count,int32(Channel),
            (FPlatformTime::Seconds()-Start)*1000.,int32(C->IsRegistered()));
        return C->IsRegistered();
    }
    Code upload(FJ1Batch& batch,const J::ContentLease& content){
        if(!IsInGameThread()||!content||!content->unboundPreview||!Owner.IsValid()||!Plane.Get()||!Material.Get())
            return Code::Invalid;
        auto* A=Owner.Get();
        if(!A->GetWorld()||!A->GetRootComponent()||!FMath::IsFinite(VisualY)||
           Material->GetBlendMode()!=BLEND_Masked||
           !A->GetRootComponent()->GetComponentQuat().IsIdentity()||
           !A->GetRootComponent()->GetComponentScale().Equals(FVector::OneVector))
            return Code::Invalid;
        const auto Bounds=Plane->GetBounds();
        if(!Bounds.Origin.IsNearlyZero()||Bounds.BoxExtent.X<=0||Bounds.BoxExtent.Y<=0||Bounds.BoxExtent.Z>1.0)
            return Code::Invalid;
        const auto& Config=content->unboundPreview->config();
        const double CellCm=double(Config.cellCmNumerator)/double(Config.cellCmDenominator);
        const double Span=double(Config.side)*CellCm;
        const size_t Count=size_t(Config.side)*Config.side;
        if(!Active.accepts(Config)||content->render.size()!=Active.owners().size())return Code::Invalid;
        const int32 Owners=static_cast<int32>(content->render.size());
        batch.ExpectedOwners=Owners;
        batch.Objects.Reserve(3*Owners);batch.Components.Reserve(Owners);batch.Textures.Reserve(Owners);
        // Actual hidden resources are charged by bounded batch slots (at most
        // active+staged or active+retired), two 128Â˛ BGRA8 textures per slot,
        // plus two components/MIDs. RHI/driver overhead is not a measured SLA.
        const std::vector<F::a2::Tint> Colors{{7,{48,58,66,255}},{42,{43,91,137,255}}};
        auto reject=[&](Code code){
            // Partial resource creation is still a render-thread submission.
            // Retire through the fence, never destroy in-flight textures.
            batch.Fence.BeginFence();return code;
        };
        batch.bUploadStarted=true;
        if(PWGv3F6UE::Enabled()){batch.F6UploadStart=FPlatformTime::Seconds();batch.F6Tx=content->id.nextTx;}
        const auto* styled=batch.Style?batch.Style->pixels():nullptr;
        if(bStyled&&(!styled||styled->size()!=content->render.size()))return reject(Code::Invalid);
        size_t PacketIndex=0;
        for(const auto& Packet:content->render){
            std::optional<std::vector<F::a2::Pixel>> LegacyPixels;
            if(!styled){
                auto Pixels=F::a2::raster(Packet,Colors,Count);
                if(!Pixels.value)return reject(Code::Invalid);
                LegacyPixels=std::move(Pixels.value);
            }
            const auto& Pixels=styled?(*styled)[PacketIndex]:*LegacyPixels;
            ++PacketIndex;
            if(Pixels.size()!=Count)return reject(Code::Invalid);
            static_assert(sizeof(F::a2::Pixel)==4,"BGRA8 texture layout");
            auto* Texture=UTexture2D::CreateTransient(Config.side,Config.side,PF_B8G8R8A8);
            if(!Texture)return reject(Code::Backpressure);
            batch.Hold(Texture);batch.Textures.Add(Texture);
            auto* Platform=Texture->GetPlatformData();
            if(!Platform||Platform->Mips.Num()!=1)return reject(Code::Invalid);
            auto& Bulk=Platform->Mips[0].BulkData;
            const int64 Bytes=int64(Count*sizeof(F::a2::Pixel));
            if(Bulk.GetBulkDataSize()!=Bytes)return reject(Code::Invalid);
            void* Dest=Bulk.Lock(LOCK_READ_WRITE);
            if(!Dest){Bulk.Unlock();return reject(Code::Invalid);}
            FMemory::Memcpy(Dest,Pixels.data(),SIZE_T(Bytes));Bulk.Unlock();
            batch.F6Bytes+=size_t(Bytes);
            Texture->NeverStream=true;Texture->SRGB=true;Texture->Filter=TF_Nearest;
            Texture->AddressX=TA_Clamp;Texture->AddressY=TA_Clamp;Texture->UpdateResource();
            auto* C=NewObject<UStaticMeshComponent>(A,NAME_None,RF_Transient);
            if(!C)return reject(Code::Backpressure);
            batch.Hold(C);batch.Components.Add(C);A->AddInstanceComponent(C);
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
            batch.Hold(MID);MID->SetTextureParameterValue(TEXT("TerrainColor"),Texture);
            C->SetMaterial(0,MID);C->RegisterComponent();
            if(!C->IsRegistered())return reject(Code::Invalid);
        }
        if(!BuildAstQuery(batch,*A,content,Active))return reject(Code::Invalid);
        // Render-thread fence for submitted resource initialization, not
        // GPU scanout or proof of actual pixels. Poll on later owner ticks.
        batch.Fence.BeginFence();
        if(PWGv3F6UE::Enabled())UE_LOG(LogTemp,Display,TEXT("GP031_F6_UPLOAD tx=%llu style=%d bytes=%llu objects=%d gt_ms=%.6f"),
            (unsigned long long)batch.F6Tx,int32(bStyled),(unsigned long long)batch.F6Bytes,batch.Objects.Num(),
            (FPlatformTime::Seconds()-batch.F6UploadStart)*1000.);
        return Code::Ok;
    }
public:
    R::Build buildHidden(const J::ContentLease& content)override{
        if(!IsInGameThread()||!content||!content->unboundPreview)return {Code::Invalid,{}};
        auto batch=std::make_unique<FJ1Batch>();
        if(!bStyled){
            const auto result=upload(*batch,content);
            return {result,std::move(batch)};
        }
        const auto& Config=content->unboundPreview->config();
        const size_t count=size_t(Config.side)*Config.side;
        const bool Basin=Active.isGuidedBasinLocal();
        if(!Active.accepts(Config)||content->render.size()!=Active.owners().size()||
            !count||count>256*256||content->render.size()>(4u*256u*256u)/count||
            (Basin?(count!=128u*128u):content->render.size()>4))
            return {Code::Invalid,{}};
        auto prep=std::make_shared<F::visual::PreparedStyle>(content);
        batch->Style=prep;
        // Maximum CPU upload evidence is 1 MiB per batch, 2 MiB over the
        // existing two occupied slots. Scratch is bounded by styledBatch.
        UE::Tasks::Launch(UE_SOURCE_LOCATION,[prep,V2=bGuidedV2,Basin](){prep->compute(V2,Basin);});
        return {Code::Ok,std::move(batch)};
    }
    Code pollUpload(R::Batch& b)override{
        if(!IsInGameThread())return Code::Invalid;
        auto& Batch=As(b);
        if(Batch.Style&&!Batch.bUploadStarted){
            if(!Batch.Style->done())return Code::Pending;
            if(!Batch.Style->pixels())return Code::Invalid;
            UE_LOG(LogTemp,Display,TEXT("GP031_STYLE_UPLOAD_CPU bytes=%llu tx=%llu"),
                (unsigned long long)Batch.Style->cpuBytes(),(unsigned long long)Batch.Style->content()->id.nextTx);
            const auto result=upload(Batch,Batch.Style->content());
            if(result!=Code::Ok)return result;
        }
        if(!Live(Batch))return Code::Stale;
        if(!Batch.Fence.IsFenceComplete())return Code::Pending;
        for(const auto& Item:Batch.Textures){
            auto* Texture=Item.Get();
            if(!Texture||!Texture->GetResource()||!Texture->GetResource()->IsInitialized())return Code::Invalid;
        }
        if(PWGv3F6UE::Enabled()&&!Batch.bF6UploadLogged){
            Batch.bF6UploadLogged=true;
            UE_LOG(LogTemp,Display,TEXT("GP031_F6_UPLOAD_READY tx=%llu fence_ms=%.6f"),
                (unsigned long long)Batch.F6Tx,(FPlatformTime::Seconds()-Batch.F6UploadStart)*1000.);
        }
        return Code::Ok;
    }
    Code submitVisibility(R::Batch& next,R::Batch* previous,uint64_t& submittedFrame)override{
        if(!IsInGameThread()||!Owner.IsValid())return Code::Poisoned;
        auto& N=As(next);
        if(!Live(N))return Code::Poisoned;
        if(previous&&!Live(As(*previous)))return Code::Poisoned;
        // Outside CAS, with the coordinator observer gate CLOSED.
        const bool QueryPerf=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FieldPerf"));
        const double QueryStart=QueryPerf?FPlatformTime::Seconds():0.;
        if(previous)if(auto* C=As(*previous).AstQuery.Get())C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if(previous)for(const auto& Item:As(*previous).Components){
            auto* C=Item.Get();C->SetVisibility(false);C->SetHiddenInGame(true);
        }
        for(const auto& Item:N.Components){
            auto* C=Item.Get();C->SetHiddenInGame(false);C->SetVisibility(true);
        }
        if(auto* C=N.AstQuery.Get()){
            C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            if(N.bWorldCookProbe){
                // Inspect one canonical horizontal segment, in component
                // world space. A component registration is not a trace hit.
                const FVector P=C->GetComponentTransform().TransformPosition(N.AstProbeLocal);
                const FVector Normal=C->GetComponentTransform().TransformVectorNoScale(N.AstProbeNormal);
                FCollisionQueryParams Params(SCENE_QUERY_STAT(PWGv3AstContourProbe),true);
                FHitResult Hit,WorldHit;
                const auto Channel=UEngineTypes::ConvertToCollisionChannel(TraceTypeQuery1);
                const bool Local=C->LineTraceComponent(Hit,P+Normal*2.,P-Normal*2.,Params);
                const bool Scene=C->GetWorld()->LineTraceSingleByChannel(WorldHit,P+Normal*2.,P-Normal*2.,Channel,Params);
                UE_LOG(LogTemp,Display,TEXT("GP050_CONTOUR_PROBE tx=%llu component_hit=%d world_hit=%d exact_component=%d point_error=%.6f world_point_error=%.6f"),
                    (unsigned long long)N.AstQueryTx,int32(Local),int32(Scene),int32(Scene&&WorldHit.GetComponent()==C),
                    Local?FVector::Distance(Hit.ImpactPoint,P):-1.,Scene?FVector::Distance(WorldHit.ImpactPoint,P):-1.);
            }
        }
        if(QueryPerf&&(N.bAstQueryExpected||(previous&&As(*previous).bAstQueryExpected))){
            TInlineComponentArray<UStaticMeshComponent*> Components(Owner.Get());
            int32 Registered=0,Enabled=0,WrongMode=0,WrongResponse=0,FirstWrongResponse=-1;
            // EngineTypes.h: 64 serialized response entries; the deprecated
            // OverlapAll enum follows them and is NOT an array index.
            constexpr int32 ResponseCount=int32(ECC_GameTraceChannel50)+1;
            static_assert(ResponseCount==sizeof(FCollisionResponseContainer::EnumArray));
            const auto Channel=UEngineTypes::ConvertToCollisionChannel(TraceTypeQuery1);
            for(const auto* C:Components)if(C&&C->ComponentHasTag(TEXT("PWGv3AstQuery"))&&C->IsRegistered()){
                ++Registered;
                if(C->GetCollisionEnabled()!=ECollisionEnabled::NoCollision){
                    ++Enabled;
                    if(C->GetCollisionEnabled()!=ECollisionEnabled::QueryOnly)++WrongMode;
                    for(int32 I=0;I<ResponseCount;++I){
                        const auto Expected=I==int32(Channel)?ECR_Block:ECR_Ignore;
                        if(C->GetCollisionResponseToChannel(ECollisionChannel(I))!=Expected){
                            ++WrongResponse;if(FirstWrongResponse<0)FirstWrongResponse=I;
                        }
                    }
                }
            }
            UE_LOG(LogTemp,Display,TEXT("GP040_AST_QUERY_ACTIVATE tx=%llu runs=%llu registered=%d enabled=%d wrong_channel=%d checked_channels=%d wrong_mode=%d wrong_response=%d first_wrong_response=%d ms=%.6f"),
                (unsigned long long)N.AstQueryTx,(unsigned long long)N.AstQueryRuns,Registered,Enabled,WrongMode+WrongResponse,ResponseCount,WrongMode,WrongResponse,FirstWrongResponse,(FPlatformTime::Seconds()-QueryStart)*1000.);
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
        if(Batch.bAstQueryExpected&&Batch.AstQuery->GetCollisionEnabled()!=ECollisionEnabled::QueryOnly)return Code::Poisoned;
        // Still not a displayed frame. D4/J2 must establish real presentation.
        return Code::Ok;
    }
    Code beginRetire(R::Batch& b)override{
        if(!IsInGameThread())return Code::Poisoned;
        auto& Batch=As(b);
        // A cancelled styled worker is retained until its immutable result
        // arrives. Never wait on GT or reuse a still-running batch.
        if(Batch.Style&&!Batch.Style->done())return Code::Pending;
        if(Batch.bUploadStarted&&!Batch.Fence.IsFenceComplete())return Code::Pending;
        Batch.RemoveComponents();Batch.Style.reset();Batch.Fence.BeginFence();return Code::Ok;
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
    // Explicit isolated terrain-art option; legacy debug pixels unchanged.
    // Attached anchor fixtures and decorative backgrounds are excluded from
    // this first exact styled pixel gate.
    const bool Styled=PWGv3Visual::StyledSceneRequested();
    const bool GuidedV2=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060V2Surface"));
    if(GuidedV2&&(!Styled||Active.side()!=128||Owner.GetNetMode()!=NM_Standalone||
        !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060Guided128"))||
        !FParse::Param(FCommandLine::Get(),TEXT("SirrohDeveloperNoSave"))||
        FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060Panorama"))))return {};
    if(Styled&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3AttachedPilot")))return {};
    return std::make_unique<pwg::field::a2::J1RenderOwner>(
        std::make_unique<FJ1Backend>(Owner,Plane,Material,VisualY,Active,Styled,GuidedV2),Active);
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
