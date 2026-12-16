// Included only in opt-in 3.2 build by PWGv3DynamicPlayground.cpp.
// UE-specific integration source. Must be compiled/tested with actual 5.8.1 before acceptance.
#include "Physics2D/GP020D32/Coordinator32.h"
#include "Traversal/NativeAstAirSelection.h"
#include "Traversal/GroundObstacleMeasure.h"
#include "Traversal/GroundLedgeTrace.h"
#include "Traversal/LedgeCapability.h"
#include "Traversal/NativeAstBlueprintBridge.h"
#include "Traversal/NativeAstHopCommand.h"
#include "Traversal/NativeActionAdapter.h"
#include "Physics2D/GP020D32/NativeCatchMotor32.h"
#include "Physics2D/GP020D32/NativeAstBodyQuery32.h"
#include "Misc/ScopeExit.h"
#include "Physics2D/GP020D32/NativeVerticalHopTarget32.h"
#include "Physics2D/GP020D32/NativeVaultRunOwner32.h"
#include "Physics2D/GP020D32/NativeVaultToBracedOwner32.h"
#include "Physics2D/GP020D32/NativeVaultRouteGraph32.h"
#include "Physics2D/GP020D32/NativeVerticalStartOwner32.h"
#include "WorldField/Traversal/NativeTraversalField32.h"
#include "WorldField/Traversal/NativeMovingTraversal32.h"
#include "WorldField/Traversal/NativeObjectInventory32.h"
#include "WorldField/Traversal/NativeCatchGraph32.h"
#include "WorldField/BackHopFixtureA.h"
#include "WorldField/Vault5FixtureA.h"
#include "WorldField/GP050/StepCourse.h"
#include "WorldField/Plan/G6GeneratedCourse.h"
#include "WorldField/Plan/G3BoundedCandidate.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include "WorldField/Plan/G6EntranceSelection.h"
#include "WorldField/Plan/G6GuidedWindow.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimInstance.h"
#include "MotionWarpingComponent.h"
#include "MotionWarpingAdapter.h"
#include "Physics2D/GP020D32/GP040CatchViewportUE.h"
#include "Physics2D/GP020D32/Prediction32.h"
#include "SandboxPanel/PWGv3FixtureCore.h"
#include "SandboxPanel/PWGv3FixtureBlock.h"
#include "DefaultMovementSet/MovementModifiers/StanceModifier.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "EngineUtils.h"
#include "HAL/PlatformMemory.h"
#include "Physics2D/GP020P3/RigPrepareUE.h"
#include "Physics2D/GP020Topology/AuthorityReceipt32.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/GP050/R3StartupSpec.h"
#include "WorldField/GP050/R3ToolClock.h"
#include "WorldField/Traversal/NativeStandingSupport32.h"
#include "Components/SceneComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "InputCoreTypes.h"
#include "UnrealClient.h"
#include "WorldField/PWGv3J1RenderUE.h"
#include "Physics2D/GP020Terrain/JointContentDigest32.h"
#include "Physics2D/GP020Terrain/J2ViewportUE.h"
#include "WorldField/Visual/ShowcaseUE.h"
#include "Physics2D/GP020Terrain/J3AuthorityUE.h"
#include "Physics2D/GP020Terrain/J3ContentCatchupPilotUE.h"
#include "Physics2D/GP020Terrain/J2OwnerBarrier32.h"
#include "Physics2D/GP020Terrain/J3J2HostCapture32.h"
#include "Physics2D/GP020Terrain/J3J2NativeWireUE.h"
#include "Physics2D/GP020Terrain/J2RetiredCallbackFence32.h"
#include "Physics2D/GP020Terrain/J3NativeObjectSpawn32.h"
#include "WorldField/Traversal/AuthoredPOISectionUE.h"
#include "WorldField/Traversal/AuthoredBeamLaneUE.h"
#include "Physics2D/GP020Terrain/J3ScaledFixtureUE.h"
#include "Physics2D/GP020Terrain/F6MetricsUE.h"
#include "WorldField/Persistence/F5NativeAdapterUE.h"
#include "Physics2D/GP020Terrain/F5FreshStart32.h"
#include "Physics2D/GP020Terrain/F5RecoveredStart32.h"
#include "Physics2D/GP020Terrain/J3ReplicaUE.h"
#include "Physics2D/GP020Terrain/R3NativeTransferUE.h"
#include "Physics2D/GP020Terrain/J3PreparedClientUE.h"
#include "Physics2D/GP020Terrain/J3ClientRosterObservation32.h"
#include "Physics2D/GP020Terrain/J3ExactReceipt32.h"
#include "Physics2D/GP020Terrain/J3RemovalAuthority32.h"
#include "Physics2D/GP020Terrain/J3Membership32.h"
#include "Physics2D/GP020Terrain/J3JoinAdmission32.h"
#include "Physics2D/GP020Terrain/J3AttachedFixture32.h"
#include "Physics2D/GP020HybridPendulum/GP020HybridPendulumPresentation.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "UObject/StructOnScope.h"
#include "Components/PrimitiveComponent.h"
namespace {
// The panorama uses the complete generated cell mask, including cells outside
// the gameplay lease. It is hidden until after J2 and has no collision.
bool PrepareGuidedPanorama(AActor& Owner,const pwg::gp060::GuidedWindow128& Shape,int Lift){
    using W=pwg::gp060::GuidedWindow128;
    auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/AST_PWGv3/GP030A3/M_TerrainA3.M_TerrainA3"));
    if(!Plane||!Mat||Shape.voxels.size()!=size_t(W::w)*W::h)return false;
    auto* Texture=UTexture2D::CreateTransient(W::w,W::h,PF_B8G8R8A8);
    auto* Data=Texture?Texture->GetPlatformData():nullptr;
    if(!Data||Data->Mips.Num()!=1)return false;
    auto& Bulk=Data->Mips[0].BulkData;
    if(Bulk.GetBulkDataSize()!=int64(W::w)*W::h*sizeof(FColor))return false;
    auto* Dest=static_cast<FColor*>(Bulk.Lock(LOCK_READ_WRITE));
    if(!Dest){Bulk.Unlock();return false;}
    auto Solid=[&](int32 X,int32 Z){
        return X<0||X>=W::w||Z<0||(Z<W::h&&Shape.voxels[size_t(Z)*W::w+X]!=0);
    };
    for(int32 Row=0;Row<W::h;++Row)for(int32 X=0;X<W::w;++X){
        const int32 Z=W::h-1-Row;
        const bool Stone=Solid(X,Z);
        const bool Lip=Stone&&(!Solid(X,Z+1)||!Solid(X-1,Z)||!Solid(X+1,Z)||!Solid(X,Z-1));
        Dest[Row*W::w+X]=!Stone?FColor(25,34,41):Lip?FColor(181,138,88):FColor(120,87,56);
    }
    Bulk.Unlock();
    Texture->NeverStream=true;Texture->SRGB=true;Texture->Filter=TF_Nearest;
    Texture->AddressX=TA_Clamp;Texture->AddressY=TA_Clamp;Texture->UpdateResource();
    auto* Comp=NewObject<UStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
    auto* MID=Comp?UMaterialInstanceDynamic::Create(Mat,Comp):nullptr;
    if(!MID)return false;
    MID->SetTextureParameterValue(TEXT("TerrainColor"),Texture);
    const auto Bounds=Plane->GetBounds();
    Comp->ComponentTags.Add(TEXT("PWGv3GuidedPanorama"));
    Comp->SetupAttachment(Owner.GetRootComponent());Comp->SetMobility(EComponentMobility::Movable);
    Comp->SetStaticMesh(Plane);Comp->SetMaterial(0,MID);Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Comp->SetGenerateOverlapEvents(false);Comp->SetCanEverAffectNavigation(false);Comp->SetCastShadow(false);
    Comp->SetHiddenInGame(true);Comp->SetVisibility(false);
    Comp->SetRelativeLocation(FVector((W::left*W::side+W::w*.5)*10.,1.,(W::bottom*W::side+W::h*.5+Lift)*10.));
    Comp->SetRelativeRotation(FRotator(0,0,90));
    Comp->SetRelativeScale3D(FVector(W::w*10./(2*Bounds.BoxExtent.X),W::h*10./(2*Bounds.BoxExtent.Y),1.));
    Owner.AddInstanceComponent(Comp);Comp->RegisterComponent();
    return Comp->IsRegistered();
}
// Opt-in evidence from the admitted pawn's actual Mover settings and
// captured catalogue, never from defaults or terrain resolution. No state
// is written, no profile ID is minted here, no persistent graph is retained.
void TraceGP040Capability32(APawn& Pawn,uint64 Player,uint64 Generation,
    const TArray<pwg::traversal::FNativeAstCatchDefinition>& Entries){
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CapabilityMetrics")))return;
    const auto* M=Pawn.FindComponentByClass<UMoverComponent>();
    const auto* Settings=M?M->FindSharedSettings<UCommonLegacyMovementSettings>():nullptr;
    const auto* Cap=Pawn.FindComponentByClass<UCapsuleComponent>();
    const bool Valid=Settings&&Cap&&FMath::IsFinite(Settings->MaxSpeed)&&FMath::IsFinite(Settings->JumpUpwardsSpeed);
    if(!Valid){
        UE_LOG(LogGP020C,Display,TEXT("GP040_CAPABILITY_UNAVAILABLE player=%llu generation=%llu role=%d"),Player,Generation,int32(Pawn.GetLocalRole()));
        return;
    }
    UE_LOG(LogGP020C,Display,TEXT("GP040_CAPABILITY pawn=%s player=%llu generation=%llu role=%d settings=%s radius_cm=%.6f half_cm=%.6f max_speed=%.6f jump=%.6f slope_cos=%.6f step_cm=%.6f floor_cm=%.6f perch_cm=%.6f accel=%.6f decel=%.6f friction=%.6f upright=%d base_rotation_ignored=%d"),
        *Pawn.GetName(),Player,Generation,int32(Pawn.GetLocalRole()),*Settings->GetClass()->GetPathName(),
        Cap->GetScaledCapsuleRadius(),Cap->GetScaledCapsuleHalfHeight(),Settings->MaxSpeed,Settings->JumpUpwardsSpeed,
        Settings->MaxWalkSlopeCosine,Settings->MaxStepHeight,Settings->FloorSweepDistance,Settings->PerchRadiusThreshold,
        Settings->Acceleration,Settings->Deceleration,Settings->GroundFriction,int32(Settings->bShouldRemainVertical),int32(Settings->bIgnoreBaseRotation));
    for(const auto& Row:Entries){
        const auto& D=Row.Definition;
        UE_LOG(LogGP020C,Display,TEXT("GP040_CAPABILITY_ROW player=%llu role=%d id=%llu profile=%llu revision=%llu asset=%llu asset_rev=%llu side=%d style=%u radius_cm=%.6f half_cm=%.6f reach_x=%.6f reach_z=%.6f clip_length=%.6f warp_start=%.6f warp_end=%.6f force=%.6f max_error=%.6f"),
            Player,int32(Pawn.GetLocalRole()),D.id,D.profile,D.revision,D.asset,D.assetRevision,Row.OutwardSide,
            unsigned(Row.Candidate.ClimbStyle),Row.RadiusCm,Row.HalfHeightCm,D.gripOffsets[1].x,D.gripOffsets[1].z,
            D.length,Row.Warp.WindowStart,Row.Warp.WindowEnd,D.limits[1].maxForceKgCmS2,D.limits[1].maxGripErrorCm);
    }
    uint64 Actors=0,Components=0,Primitives=0,Registered=0;
    for(TActorIterator<AActor> It(Pawn.GetWorld());It;++It){
        if(!IsValid(*It)||It->IsActorBeingDestroyed())continue;
        ++Actors;TInlineComponentArray<UActorComponent*> All(*It);
        for(const auto* C:All)if(IsValid(C)){
            ++Components;Registered+=uint64(C->IsRegistered());
            Primitives+=uint64(C->IsA<UPrimitiveComponent>());
        }
    }
    const auto Mem=FPlatformMemory::GetStats();
    UE_LOG(LogGP020C,Display,TEXT("GP040_WORLD_CENSUS player=%llu role=%d actors=%llu components=%llu primitives=%llu registered=%llu used_physical=%llu peak_physical=%llu used_virtual=%llu"),
        Player,int32(Pawn.GetLocalRole()),Actors,Components,Primitives,Registered,
        (unsigned long long)Mem.UsedPhysical,(unsigned long long)Mem.PeakUsedPhysical,(unsigned long long)Mem.UsedVirtual);
}
// Same exact obstacle inventory for authority and restored AP. The caller
// supplies immutable owner records independent of the seed being checked.
// An empty ledger is legal only for the existing two-capsule terrain scope.
template<class Binding>
std::optional<pwg::field::traversal32::NativeMovingFrame> NativeCatchObstacles32(
    const pwg::field::traversal32::FieldFrame& Field,const d32::topology::Seed& Seed,
    d32::Key Pawn,pwg::traversal::FeatureCoverage Coverage,
    const std::vector<d32::topology::NativeObjectOwnerRecord>& Records,Binding&& IsBound){
    namespace F=pwg::field::traversal32;
    if(Seed.members.size()!=2||!Seed.joints.empty()||!Seed.groups.empty()||Seed.objectOwners!=Records)return {};
    if(!Records.empty()){
        const auto Inventory=F::nativeObjectInventory(Seed,Records);
        return Inventory?F::movingFrame(Field,Seed,Pawn,Coverage,*Inventory,true,std::forward<Binding>(IsBound)):std::nullopt;
    }
    if(Seed.bodies.size()!=2)return {};
    for(const auto& Body:Seed.bodies){
        if(Body.shape!=d32::topology::Shape::Capsule||Body.noContacts||
           std::count_if(Seed.members.begin(),Seed.members.end(),[&](const auto& M){
               return M.capsule==Body.key&&!M.rig;
           })!=1)return {};
    }
    return F::movingFrame(Field,Seed,Pawn,Coverage,{},true,std::forward<Binding>(IsBound));
}
d32::XZ Plane32(FVector v){return {float(v.X),float(v.Z)};}
FVector Vector32(d32::XZ v){return {v.x,0,v.z};}
// The actual native F transaction and ordinary D32 must describe the same
// solid overlay. Derive immutable geometry from the replicated effective
// seed/scenario, never from transient per-frame actor samples.
std::optional<d32::PredictionGeometry> PrimitiveGeometry32(const APWGv3SandboxGameState& GS){
    using namespace PWGv3Fixture;
    const auto Scene=ParseScenario(TCHAR_TO_UTF8(*GS.EffectiveScenario));
    if(!GS.bFixtureReady||!Scene)return {};
    Request R;R.Seed=GS.EffectiveSeed;R.Scene=*Scene;
    const bool Pilot=FParse::Param(FCommandLine::Get(),TEXT("PWGv3INTClearancePilot"));
    if(Pilot&&(GS.bPersistenceEnabled||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigMP77"))||
        !FParse::Param(FCommandLine::Get(),TEXT("PWGv3INTStanceTrace"))))return {};
    const auto Plan=Build(R,Pilot);if(!Plan)return {};
    d32::PredictionGeometry G;G.revision=1;uint64_t Id=0;
    for(const auto& S:P::SandboxFixture())G.segments.push_back({++Id,{float(S.a.x),float(S.a.z)},{float(S.b.x),float(S.b.z)}});
    for(const auto& B:Plan->Blocks)G.boxes.push_back({++Id,{float(B.X),float(B.Z)},{float(B.Width)*.5f,float(B.Height)*.5f}});
    return G;
}
bool ObservePrimitiveBoxes32(const APWGv3SandboxGameState& GS,const d32::PredictionGeometry& G){
    const auto* GM=GS.GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
    if(!GM||!GS.HasAuthority())return false;
    TSet<uint64> Seen;
    for(TActorIterator<APWGv3FixtureBlock> It(GS.GetWorld());It;++It){
        const auto* B=*It;
        if(!IsValid(B)||B->IsActorBeingDestroyed()||B->GetOwner()!=GM||!B->HasAuthority()||
           !B->IsFixtureActive()||!B->HasUsableMesh()||!B->GetActorQuat().IsIdentity())return false;
        const auto* C=Cast<UStaticMeshComponent>(B->GetRootComponent());
        if(!C||C->GetCollisionEnabled()!=ECollisionEnabled::QueryAndPhysics||
           C->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Block)return false;
        const auto Match=std::find_if(G.boxes.begin(),G.boxes.end(),[&](const auto& X){
            return B->GetActorLocation().Equals(Vector32(X.center),.01)&&
                C->Bounds.Origin.Equals(Vector32(X.center),.1)&&
                C->Bounds.BoxExtent.Equals(FVector(X.half.x,120,X.half.z),.1);
        });
        if(Match==G.boxes.end()||Seen.Contains(Match->id))return false;
        Seen.Add(Match->id);
        UE_LOG(LogGP020C,Display,TEXT("GP020D32_NATIVE_FIXTURE_MATCH key=%llu actor=%s center=%s extent=%s"),
            (unsigned long long)Match->id,*GetNameSafe(B),*C->Bounds.Origin.ToString(),*C->Bounds.BoxExtent.ToString());
    }
    return Seen.Num()==int32(G.boxes.size());
}
// Same immutable wire hash already used by the J3 part assembler.
template<class Digest> FPWGv3J3PreparedPairTag PreparedDigestTag32(int64 Serial,int32 Frame,const Digest& D){
    FPWGv3J3PreparedPairTag Tag;Tag.Serial=Serial;Tag.Frame=Frame;
    auto U=[&](size_t i){return uint32(D[i])|(uint32(D[i+1])<<8)|(uint32(D[i+2])<<16)|(uint32(D[i+3])<<24);};
    Tag.DigestA=FGuid(U(0),U(4),U(8),U(12));Tag.DigestB=FGuid(U(16),U(20),U(24),U(28));
    return Tag;
}
FPWGv3J3PreparedPairTag PreparedBytesTag32(int64 Serial,int32 Frame,std::span<const uint8_t> Bytes){
    return PreparedDigestTag32(Serial,Frame,d32::terrain::j3::payloadHash(Bytes));
}
FPWGv3J3PreparedPairTag PreparedPairTag32(const FPWGv3J3PreparedPairOffer& O){
    return PreparedBytesTag32(O.Serial,O.Frame,std::span<const uint8_t>(O.Receipt.GetData(),size_t(O.Receipt.Num())));
}
using d32::catchmotor::ContinueCatch32;
using d32::catchmotor::CatchStepDestination32;
using d32::catchmotor::VerticalHopTarget32;
// Same exact historical geometry check on authority and autonomous replay.
bool BackHopTarget32(const pwg::traversal::BoundFieldTraversal& Field,
    const pwg::traversal::TerrainTargetDescriptor& Source,const pwg::traversal::TerrainTargetDescriptor& Target,
    const pwg::traversal::CapsuleProfile& Capsule,const pwg::traversal::FNativeAstCatchDefinition& Def,pwg::traversal::Vec2 Center){
    namespace T=pwg::traversal;
    if(!T::NativeAstBackHopAsset(Def.Definition.asset)||Source.activation!=Target.activation)return false;
    const auto Ref=Field.localRef(Target);const auto A=Field.resolve(Target);
    if(!Ref||A.status!=T::Availability::Valid)return false;
    const auto Interior=Field.geometry().interior({A.anchor.x-Def.OutwardSide,A.anchor.z-Capsule.halfHeightCm},Field.view());
    if(Interior==T::Interior::Unknown||Def.Candidate.ClimbStyle!=uint8(Interior==T::Interior::Air))return false;
    const auto Row=T::ledgeCapabilityForShape(Def.Definition,Capsule,Def.Required,Def.Grips,Def.OutwardSide,Def.Candidate.ClimbStyle,Def.RadiusCm,Def.HalfHeightCm);
    if(!Row)return false;
    const auto Q=Field.backHopLedges(Row->queryProfile(),Source,Center,512,32,65536,Row->style);
    return Q.status==T::LedgeStatus::Ready&&!Q.targets.empty()&&d32::sameRef(Q.targets.front().ref,*Ref);
}
using d32::catchmotor::HopRootWitness32;
// Lower Drop is a fresh Ground action, never a held successor.
// Scoped stationary terrain pilot: exact same top support, authored
// Mantle-depth classification and destination style.
std::optional<pwg::traversal::LocalDropRoute> LowerDropTarget32(const pwg::traversal::BoundFieldTraversal& Field,
    const pwg::traversal::TerrainTargetDescriptor& Target,const pwg::traversal::CapsuleProfile& Capsule,
    const pwg::traversal::FNativeAstCatchDefinition& Def,const d32::Pose& Pose,
    const d32::ContactView& Ground,d32::Key Support){
    namespace T=pwg::traversal;
    const T::Vec2 Center{Pose.p.x,Pose.p.z};
    if(!T::NativeAstLowerDropAsset(Def.Definition.asset)||!Ground.support.id||Ground.support!=Support||
       Ground.nz<.9f||std::hypot(Pose.v.x,Pose.v.z)>20.||!Center.finite())return {};
    const auto Row=T::ledgeCapabilityForShape(Def.Definition,Capsule,Def.Required,Def.Grips,Def.OutwardSide,Def.Candidate.ClimbStyle,Def.RadiusCm,Def.HalfHeightCm);
    return Row?T::localDropRoute(Field,*Row,Target,Center,Ground.point.z):std::nullopt;
}

// Graph-only projection of an actual native standing support; no
// nearest-feature search or synthetic ground contact.
std::optional<pwg::traversal::StandSample> ApproachStandSample32(
    const pwg::traversal::BoundFieldTraversal& Field,
    const pwg::field::traversal32::Result& Ground,pwg::traversal::Vec2 Center){
    namespace T=pwg::traversal;namespace F=pwg::field::traversal32;
    if(Ground.status!=F::Status::Ready||Ground.space!=F::Space::Clear||!Ground.handle||
       Ground.handle->lease.lock()!=Field.lease()||!Center.finite())return {};
    T::TerrainTargetDescriptor Target{Field.lease()->id,Ground.handle->feature,Ground.handle->run,0};
    auto Left=Target;Left.parameter=T::ParameterOne;
    const auto A=Field.resolve(Left),B=Field.resolve(Target);
    if(A.status!=T::Availability::Valid||B.status!=T::Availability::Valid||
       A.anchor.z!=B.anchor.z||B.anchor.x<=A.anchor.x)return {};
    const auto U=T::encodeParameter((B.anchor.x-Center.x)/(B.anchor.x-A.anchor.x));if(!U)return {};
    Target.parameter=*U;
    return T::StandSample{Target,Center};
}
// Exact canonical top corridor and capsule-sized landing. A valid
// terminal target does not authorize a diagonal sweep through the wall.
std::optional<pwg::traversal::Vec2> HangUpLanding32(const pwg::traversal::BoundFieldTraversal& Field,
    const pwg::traversal::TerrainTargetDescriptor& Target,const pwg::traversal::CapsuleProfile& Capsule,
    const pwg::traversal::FNativeAstCatchDefinition& Def,pwg::traversal::Vec2 Center){
    namespace T=pwg::traversal;
    const auto M=T::measureGroundObstacle(Field,Target,Center,Capsule);
    if(M.status!=T::Availability::Valid||M.depthCm<=60||M.depthCm>150)return {};
    const auto End=Def.Definition.gripOffsets[3];
    const double Inward=-Def.OutwardSide*End.x;
    if(Inward<Capsule.radiusCm||Inward+Capsule.radiusCm>M.depthCm||
       std::abs(End.z-Capsule.halfHeightCm)>15.)return {};
    const T::Vec2 Landing{M.front.x+End.x,M.front.z+Capsule.halfHeightCm+.02};
    if(T::sweepCapsulePath(Field.view(),Capsule,{{Landing,0},{Landing,0}},Field.geometry(),1).evidence.status!=T::Availability::Valid)return {};
    return Landing;
}
pwg::traversal::ActionStep ContinueHangUp32(const pwg::traversal::ActionState& Old,
    const pwg::traversal::FNativeAstCatchDefinition& Def,const d32::Pose& Pose,
    const pwg::traversal::View& View,const pwg::traversal::Provider& Provider,
    const FSimulationTickParams& Params,UAnimMontage* Asset,UMoverBlackboard& Scratch,
    pwg::traversal::Vec2 Front,pwg::traversal::Vec2 Landing,const d32::ContactView& Ground,d32::Key Support){
    namespace T=pwg::traversal;
    auto Clip=Old.clip;Clip.simTick=View.tick;
    Clip.position=FMath::Min(Clip.length,Clip.position+Def.Warp.RateScale*Clip.rate/60.);
    auto Phase=Old.ticket.phase;
    if(Phase==T::Phase::Approach&&Clip.position>=Def.Warp.WindowStart)Phase=T::Phase::Attached;
    else if(Phase==T::Phase::Attached&&Clip.position>=Def.Warp.WindowEnd)Phase=T::Phase::Transfer;
    else if(Phase==T::Phase::Transfer&&Clip.position>=Clip.length)Phase=T::Phase::Recovery;
    const T::Vec2 Center{Pose.p.x,Pose.p.z};
    const bool Finish=Old.ticket.phase==T::Phase::Recovery&&Old.clip.position>=Clip.length&&
        Ground.support==Support&&Ground.nz>=.9f&&std::abs(Ground.point.z-Front.z)<2.&&
        std::abs(Center.x-Landing.x)<8.&&std::abs(Center.z-Landing.z)<3.&&
        std::hypot(Pose.v.x,Pose.v.z)<20.;
    if(Finish)Clip.phase=T::ClipPhase::Finished;
    auto Time=Params.TimeStep;Time.ServerFrame+=1;Time.BaseSimTimeMs+=Time.StepMs;
    const T::FHistoricalWarpClock WarpClock{View.tick,Time.ServerFrame,double(Time.BaseSimTimeMs),double(Time.StepMs),1./60};
    FMoverTickStartData Start=Params.StartState;
    auto& Sync=Start.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
    const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Def.OutwardSide,0,0)).ToQuat();
    Sync.SetTransforms_WorldSpace(Vector32(Pose.p),Facing.Rotator(),Vector32(Pose.v),FVector::ZeroVector);
    TArray<T::FWarpBinding> Bindings{{TEXT("FrontLedge"),T::Role::Front,Facing,Def.Warp.FrontWarpOffset}};
    auto Step=T::AdvanceNativeAction(Old,View,Phase,Finish,Clip,Provider,Asset,WarpClock,Start,Time,
        FVector::ZeroVector,Def.Warp.VisualRelative,Bindings,Scratch,false,&Def.Warp).Action;
    if(Step.status==T::ActionStatus::Ready&&Step.drive.status==T::DriveStatus::Ready){
        auto& V=Step.drive.command.relativeVelocity;
        // Only after the last authored interval, settle onto verified top
        // using ordinary bounded motor impulses and actual support contact.
        if(Old.clip.position>=Clip.length){
            V=(Landing-Center)*6.;
            const double Speed=std::hypot(V.x,V.z);if(Speed>100.)V=V*(100./Speed);
        }
        const double Speed=std::hypot(V.x,V.z);
        if(Speed>Step.drive.command.limits.maxSpeedCmS)V=V*(Step.drive.command.limits.maxSpeedCmS/Speed);
    }
    return Step;
}
// C18 frozen authored climb route. Use the same accepted warp evaluator,
// fixed rate, supported velocity cap and verified front-corner projection as
// ContinueHangUp32. This is query evidence, not future native poses/contact.
// Never make this optional graph projection a second gameplay gate.
template<class ClearSegment>
bool HangUpRootWitness32(const pwg::traversal::ActionStep& Start,
    const pwg::traversal::FNativeAstCatchDefinition& Def,const d32::Pose& Pose,
    const pwg::traversal::View& View,const FSimulationTickParams& Params,UAnimMontage* Asset,
    UMoverBlackboard& Scratch,pwg::traversal::Vec2 Front,pwg::traversal::Vec2 Landing,
    const pwg::traversal::ClearanceGeometry& Geometry,ClearSegment&& Clear){
    namespace T=pwg::traversal;
    if(Start.status!=T::ActionStatus::Ready||!T::NativeAstHangUpAsset(Def.Definition.asset)||
       !Def.Warp.bPlanarHangUp||!Asset||Asset!=Def.Candidate.Montage.Get()||
       Start.next.clip.position>=Start.next.clip.length||Start.next.clip.position>=Def.Warp.WindowStart||
       !std::isfinite(Start.next.clip.rate)||Start.next.clip.rate<=0||
       !std::isfinite(Def.Warp.RateScale)||Def.Warp.RateScale<=0||
       View.tick>=Start.next.ticket.plan.expiresTick)return false;
    const auto Side=Def.OutwardSide;
    const T::CapsuleProfile Cap{View.profile,Def.RadiusCm,Def.HalfHeightCm,.01};
    T::Vec2 Pos{Pose.p.x,Pose.p.z};
    if(!Cap.valid()||!Pos.finite()||!Front.finite()||!Landing.finite())return false;
    auto Time=Params.TimeStep;Time.ServerFrame+=1;Time.BaseSimTimeMs+=Time.StepMs;
    const T::FHistoricalWarpClock Clock{View.tick,Time.ServerFrame,double(Time.BaseSimTimeMs),double(Time.StepMs),1./60};
    const FQuat Facing=FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat();
    TArray<T::FWarpBinding> Bindings{{TEXT("FrontLedge"),T::Role::Front,Facing,Def.Warp.FrontWarpOffset}};
    const double MaxSpeed=Def.Definition.limits[0].maxSpeedCmS;
    if(!std::isfinite(MaxSpeed)||MaxSpeed<=0.)return false;
    for(const auto& Limits:Def.Definition.limits)if(Limits.maxSpeedCmS!=MaxSpeed)return false;
    const uint64 Budget=std::min<uint64>(240,Start.next.ticket.plan.expiresTick-View.tick);
    uint64 Intervals=0;
    auto advance=[&](T::Vec2 Velocity){
        if(!Velocity.finite()||++Intervals>Budget)return false;
        const double Speed=std::hypot(Velocity.x,Velocity.z);
        if(Speed>MaxSpeed)Velocity=Velocity*(MaxSpeed/Speed);
        const auto C=T::constrainGroundApproach(View,Cap,Geometry,Pos,Velocity*(1./60.),Front,Side,true,false);
        if(C.status!=T::Availability::Valid||!Clear(Pos,Pos+C.delta))return false;
        Pos=Pos+C.delta;return true;
    };
    for(float From=float(Start.next.clip.position);From<float(Start.next.clip.length);){
        const float To=FMath::Min(float(Start.next.clip.length),From+float(Def.Warp.RateScale*Start.next.clip.rate/60.));
        if(To<=From)return false;
        FMoverTickStartData Input=Params.StartState;
        auto& Sync=Input.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
        Sync.SetTransforms_WorldSpace(FVector(Pos.x,0,Pos.z),Facing.Rotator(),FVector::ZeroVector,FVector::ZeroVector);
        const auto Root=T::EvaluateNativeAstAirRootStep(Asset,From,To,Start.decision,View,Clock,Input,Time,
            FVector::ZeroVector,Def.Warp,Bindings,Scratch);
        if(Root.Status!=T::ERootStep::Evaluated||!Root.HasActorRotation||!advance(Root.Velocity))return false;
        From=To;
    }
    // Same bounded supported feedback as ContinueHangUp32 after clip end.
    // Do not fabricate its actual terminal native ground contact.
    while(std::abs(Pos.x-Landing.x)>=8.||std::abs(Pos.z-Landing.z)>=3.||
          std::hypot(Pos.x-Landing.x,Pos.z-Landing.z)*6.>=20.){
        const auto Error=std::hypot(Pos.x-Landing.x,Pos.z-Landing.z);
        auto V=(Landing-Pos)*6.;const double Speed=std::hypot(V.x,V.z);
        if(Speed>100.)V=V*(100./Speed);
        if(!advance(V)||std::hypot(Pos.x-Landing.x,Pos.z-Landing.z)>=Error)return false;
    }
    return Intervals&&Clear(Pos,Landing);
}
// Shared motor clearance endpoint is defined in NativeCatchMotor32.h.
// Shared authority/AP projection at the actual fixed motor boundary.
bool ConstrainGroundCatchStep32(pwg::traversal::DriveCommand& Drive,
    const pwg::traversal::FNativeAstCatchDefinition& Def,const pwg::traversal::View& View,
    const pwg::traversal::CapsuleProfile& Capsule,const pwg::traversal::BoundFieldTraversal& Field,
    pwg::traversal::Vec2 Center,pwg::traversal::Vec2 Hang,pwg::traversal::Vec2 Front,bool Authority){
    namespace T=pwg::traversal;
    if((!T::NativeAstGroundCatchAsset(Def.Definition.asset)&&!T::NativeAstHangUpAsset(Def.Definition.asset))||Drive.mode!=T::DriveMode::Supported)return true;
    const auto Wanted=Drive.relativeVelocity;
    const auto Delta=CatchStepDestination32(Drive,Hang,Center)-Center;
    const auto Result=T::constrainGroundApproach(View,Capsule,Field.geometry(),Center,Delta,Front,Def.OutwardSide,
        T::NativeAstHangUpAsset(Def.Definition.asset),Def.Definition.asset==3||Def.Definition.asset==4);
    if(Result.status==T::Availability::Valid&&Result.blocked)Drive.relativeVelocity=Result.delta*60.;
    if(Result.blocked||Result.status!=T::Availability::Valid)
        UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_CONTACT_STEP role=%s player=%llu tick=%llu status=%d mask=%u x=%.5f z=%.5f wanted=(%.3f,%.3f) actual=(%.3f,%.3f)"),
            Authority?TEXT("authority"):TEXT("autonomous"),(unsigned long long)View.scope.pawn,(unsigned long long)View.tick,
            int32(Result.status),unsigned(Result.blocked),Center.x,Center.z,Wanted.x,Wanted.z,Drive.relativeVelocity.x,Drive.relativeVelocity.z);
    return Result.status==T::Availability::Valid;
}
bool CatchReleaseDrop32(const pwg::traversal::ActionState& State,const FSimulationTickParams& Params){
    if(pwg::traversal::nativeVerticalStartAsset(State.definition.asset)||pwg::traversal::NativeAstVaultAsset(State.definition.asset)||pwg::traversal::NativeAstHangUpAsset(State.definition.asset)||State.ticket.phase!=pwg::traversal::Phase::Attached||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NativeAstDrop")))return false;
    const auto* Cmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstInputCmd>();
    return Cmd&&Cmd->DropCheck==1;
}
bool CatchReleaseDirection32(const pwg::traversal::ActionState& State,
    const pwg::traversal::FNativeAstCatchDefinition& Def,const FSimulationTickParams& Params){
    const auto* Back=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstBackHopCheckCmd>();
    const bool BackHeld=Back&&Back->Intent>0&&Back->Intent<=2&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BackHop"));
    return !pwg::traversal::nativeVerticalStartAsset(State.definition.asset)&&!pwg::traversal::NativeAstVaultAsset(State.definition.asset)&&!pwg::traversal::NativeAstHangUpAsset(State.definition.asset)&&State.ticket.phase==pwg::traversal::Phase::Attached&&
        pwg::traversal::NativeAstOutwardRelease(Params.ProposedMove.bHasDirIntent,Params.ProposedMove.DirectionIntent.X,Def.OutwardSide,BackHeld);
}
// Resolve the scalar start selection against the actual trusted asset.
// No live animation state or PoseSearch is sampled during correction.
// Same local-origin, canonical corridor as CP193; moving diagnostic only.
pwg::traversal::FeatureCoverage VaultRunCoverage32(){return {{-1250,-300},{1250,650}};}
pwg::traversal::FeatureCoverage CatchCoverage32(const pwg::traversal::FNativeAstCatchDefinition& Def,pwg::traversal::Vec2 Center){
    if(Def.VaultRun)return VaultRunCoverage32();
    const double Reach=(pwg::traversal::NativeAstBackHopAsset(Def.Definition.asset)||Def.VerticalStart||Def.VerticalSuccess)?400.:300.;
    return {{Center.x-Reach,Center.z-Reach},{Center.x+Reach,Center.z+Reach}};
}
// A bounded current query on the exact solo native terrain. Unknown coverage
// still refuses the step; this never edits the underlying full terrain.
pwg::traversal::FeatureCoverage GuidedBasinCatchCoverage32(
    const pwg::traversal::FNativeAstCatchDefinition& Def,pwg::traversal::Vec2 Center){
    const double Reach=pwg::traversal::NativeAstHangUpAsset(Def.Definition.asset)?250.:180.;
    return {{Center.x-Reach,Center.z-Reach},{Center.x+Reach,Center.z+Reach}};
}
// The existing type5 probe remains an independent admission requirement.
// Do not substitute Prove5 for it; the owner is downstream, not a bypass.
template<class Binding>
bool RegisteredVault5Proof32(const d32::vaultbraced::Definition5& Def,
    const d32::terrain::j3::TerrainActionDependency& Offer,
    const d32::terrain::j3::GeometryClosure& Closure,const pwg::field::traversal32::FieldFrame& Field,
    const d32::topology::Seed& Seed,d32::Key Pawn,const d32::ContactView& Ground,
    const pwg::traversal::CapsuleProfile& Cap,pwg::traversal::FeatureCoverage Coverage,Binding&& Bind){
    namespace O=d32::vaultowner;namespace B=d32::vaultbraced;namespace T=pwg::traversal;
    if(!Field.field||!Offer.targets[3])return false;
    const auto Inv=O::Inventory11(Field,Seed,Pawn,Ground,Coverage,Bind);
    if(!Inv)return false;
    const auto Probe=O::Probe11<5>(*Field.field,*Inv,Cap,-Def.side);
    return Probe&&Probe->style==1&&T::exactTerrainTarget(Probe->front,*Offer.targets[3])&&
        bool(B::Prove5(Def,Offer,Closure,Field,Seed,Pawn,Ground,Cap,Coverage,Bind));
}
template<class Binding>
std::optional<d32::vaultowner::PreparedStep11> RegisteredVault5Step32(const d32::vaultbraced::Definition5& Def,
    const d32::terrain::j3::TerrainActionDependency& Offer,
    const d32::terrain::j3::GeometryClosure& Closure,const pwg::field::traversal32::FieldFrame& Field,
    const d32::topology::Seed& Seed,d32::Key Pawn,const d32::ContactView& Ground,
    const pwg::traversal::CapsuleProfile& Cap,pwg::traversal::FeatureCoverage Coverage,
    const pwg::traversal::ActionState* Old,Binding&& Bind){
    if(!Field.field)return {};
    if(Field.field->view().tick+1==Offer.start&&!RegisteredVault5Proof32(Def,Offer,Closure,Field,Seed,Pawn,Ground,Cap,Coverage,Bind))return {};
    const auto P=d32::vaultbraced::Step5(Def,Offer,Closure,Field,Seed,Pawn,Ground,Cap,Coverage,Old,Bind);
    return P?std::optional<d32::vaultowner::PreparedStep11>({P->step,P->support,P->point}):std::nullopt;
}
bool CatchStartSelection32(const d32::terrain::j3::TerrainActionDependency& Offer,
    const pwg::traversal::FNativeAstCatchDefinition& Def,pwg::traversal::FNativeAstAirSelection& Selection){
    if(Def.Vault5){
        Selection=d32::vaultbraced::Received5(*Def.Vault5,Offer);
        return d32::terrain::j3::vault5DependencyShape(Offer)&&d32::vaultbraced::Selection5(*Def.Vault5,Selection);
    }
    if(Def.VaultRun){
        Selection=d32::vaultowner::ReceivedSelection11(Def.VaultRun->captured,Offer);
        return d32::terrain::j3::vaultRunDependencyShape(Offer)&&d32::vaultowner::SelectionRun(*Def.VaultRun,Selection);
    }
    if(Def.Vault11){
        Selection=d32::vaultowner::ReceivedSelection11(*Def.Vault11,Offer);
        return (Offer.asset==6?d32::terrain::j3::vault11DependencyShape<6>(Offer):d32::terrain::j3::vault11DependencyShape(Offer))&&d32::vaultowner::SelectionVault(*Def.Vault11,Selection);
    }
    return Offer.initial&&Offer.initial->valid()&&d32::catchmotor::ResolveCatchStart32(
        Offer.initial->section,Offer.initial->position,Offer.initial->rate,Def,Selection);
}
// Native Front uses the same AST chooser/root evaluator and accepted D5
// command as terrain. The exact current native anchor is restamped only
// as evidence for the upcoming command interval, never a future pose.
// World32 verifies the actual relative sweep on each real microstep.
std::optional<d32::AcceptedTraversalFrame> PrepareNativeFront32(
    const d32::terrain::j3::TerrainActionDependency& Offer,
    const pwg::traversal::FNativeAstCatchDefinition& Def,
    const d32::terrain::j3::GeometryClosure& Closure,const d32::terrain::j3::ObjectAdmission& Contract,
    const d32::wire::Packet& Packet,const d32::terrain::j3::Roster& Roster,uint64 Recipient,d32::Key Pawn,
    const pwg::field::traversal32::FieldFrame& Field,pwg::traversal::FeatureCoverage Coverage,
    const pwg::traversal::ActionState* Old,const FSimulationTickParams& Params,UMoverBlackboard& Scratch,
    const std::function<bool(d32::Key)>& Binding,const d32::ContactView& Ground){
    namespace T=pwg::traversal;namespace W=d32::terrain::j3::traversalwire;
    const char* Failure="prepare";
    const auto Frame=W::NativeFrontStep::prepare(Offer,{Def.Definition,Def.Required,Def.Grips},Closure,Contract,
        Packet,Roster,Recipient,Pawn,Field,Coverage,Old,Binding,&Failure,&Ground);
    auto* Asset=Def.Candidate.Montage.Get();
    const bool Detail=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FieldPerf"));
    if(!Frame||!Asset){
        if(Detail)UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_FRONT_REFUSE player=%llu tick=%llu body=%llu stage=%s clip=%.6f x=%.3f z=%.3f replay=%d"),
            (unsigned long long)Offer.scope.pawn,(unsigned long long)(Packet.seed.frame+1),(unsigned long long)Offer.nativeFront->body.id,
            ANSI_TO_TCHAR(Frame?"missing_asset":Failure),Old?Old->clip.position:-1.,Field.capsuleCenter.x,Field.capsuleCenter.z,int32(Params.TimeStep.bIsResimulating));
        return {};
    }
    T::ActionStep Step;
    if(!Old){
        T::FNativeAstAirSelection Selection;T::ClipSample Clip;
        if(!CatchStartSelection32(Offer,Def,Selection)||
           !T::MakeAcceptedAstAirClip(Selection,Frame->definition(),Asset,Frame->plan(),Frame->view(),Clip))return {};
        Step=T::beginAction(Frame->plan(),Frame->definition(),Clip,Frame->view(),*Frame);
    }else{
        const auto& A=Frame->anchor();
        Step=ContinueCatch32(*Old,Def,Frame->pose(),Frame->hang(),Frame->view(),*Frame,Params,Asset,Scratch,{A.vx,A.vz});
    }
    const auto Accepted=Frame->accept(Step,&Failure);
    if(!Accepted&&Detail){
        const auto P=Frame->pose();const auto H=Frame->hang();const auto A=Frame->anchor();
        UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_FRONT_REFUSE player=%llu tick=%llu body=%llu stage=%s clip=%.6f status=%d drive=%d x=%.3f z=%.3f hang=(%.3f,%.3f) anchor=(%.3f,%.3f) v=(%.3f,%.3f) replay=%d"),
            (unsigned long long)Offer.scope.pawn,(unsigned long long)(Packet.seed.frame+1),(unsigned long long)Offer.nativeFront->body.id,
            ANSI_TO_TCHAR(Failure),Old?Old->clip.position:-1.,int32(Step.status),int32(Step.drive.status),
            P.p.x,P.p.z,H.x,H.z,A.x,A.z,A.vx,A.vz,int32(Params.TimeStep.bIsResimulating));
    }
    return Accepted;
}
// Presentation-only owner, tied to the exact admitted pawn, not an
// additional simulation state/clock. Paused native montage instance only.
struct FCatchMontageConsumer {
    pwg::traversal::FNativeMontagePresentation Montage;
    PWGv3AstBodyQuery32::FLease NativeBodyQuery;
    int32 LastBodyQueryGate=INDEX_NONE;
    uint64 Serial=0,LastFrame=0,LastSequence=0;
    uint64 LastReceipt=0;
    int32 LastReceiptPhase=INDEX_NONE;
    FGP040CatchViewport Capture;
    uint64 LastDiagnosticFrame=0;
    int32 LastDiagnostic=INDEX_NONE;
    TWeakObjectPtr<USkeletalMeshComponent> OrderedMesh;
    TWeakObjectPtr<AActor> TickOwner;
    bool bVisible=false;
    TWeakObjectPtr<APawn> VisualPawn;
    FPWGv3AstVisual NativeVisual;
    std::optional<pwg::j1::ActivationId> VisualActivation;
    std::optional<pwg::traversal::Anchor> VisualAnchor;
    std::optional<pwg::traversal::Ref> VisualTerrainRef;
    std::optional<pwg::traversal::TerrainTargetDescriptor> VisualTerrainDescriptor;
    uint64 VisualSequence=0,CachedReachSequence=0;
    std::optional<pwg::j1::ActivationId> CachedReachActivation;
    double CachedReachDegree=0.;
    void ResetVisualAnchor(){
        VisualAnchor.reset();VisualActivation.reset();VisualSequence=0;
        VisualTerrainRef.reset();VisualTerrainDescriptor.reset();
        CachedReachSequence=0;CachedReachActivation.reset();CachedReachDegree=0.;
    }
    bool MatchesTerrainVisualKey(const pwg::traversal::Ref& Ref,
        const pwg::traversal::TerrainTargetDescriptor& Desc)const{
        return VisualTerrainRef&&VisualTerrainDescriptor&&d32::sameRef(*VisualTerrainRef,Ref)&&
            VisualTerrainDescriptor->activation==Desc.activation&&VisualTerrainDescriptor->feature==Desc.feature&&
            VisualTerrainDescriptor->parameter==Desc.parameter&&pwg::traversal::equalRun(VisualTerrainDescriptor->run,Desc.run);
    }
    void RefreshNativeReach(const d32::terrain::j3::TerrainActionDependency* Preview,const pwg::j1::BoundLease& B,uint64 Tick){
        namespace T=pwg::traversal;
        NativeVisual.ReachSequence=0;NativeVisual.ReachDegree=0.;
        if(!Preview||!B||!NativeVisual.bValid||NativeVisual.ParkourState!=3||
           !VisualActivation||*VisualActivation!=B->id||Preview->predecessor!=VisualSequence||
           Tick<Preview->start||Tick>=Preview->expires||!Preview->targets[0]||Preview->targets[0]->activation!=B->id||
           !Preview->targets[unsigned(T::Role::Support)]||!VisualAnchor){CachedReachSequence=0;CachedReachActivation.reset();return;}
        if(CachedReachSequence==Preview->sequence&&CachedReachActivation&&*CachedReachActivation==B->id){
            NativeVisual.ReachSequence=Preview->sequence;NativeVisual.ReachDegree=CachedReachDegree;
            NativeVisual.ReachDirection=T::nativeDownHopAsset(Preview->asset)?-1:1;return;
        }
        CachedReachSequence=0;CachedReachActivation.reset();
        const T::View View{Preview->scope,Tick,Preview->profile,B->id.content.job,true};
        const auto A=*VisualAnchor;
        auto Field=T::BoundFieldTraversal::build(View,B,B,Tick,{{A.x-300,A.z-300},{A.x+300,A.z+300}},
            [](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;});
        if(!Field)return;
        const auto S=Field->resolve(*Preview->targets[unsigned(T::Role::Support)]),D=Field->resolve(*Preview->targets[0]);
        if(S.status!=T::Availability::Valid||D.status!=T::Availability::Valid||
           std::abs(S.anchor.x-A.x)>.01||std::abs(S.anchor.z-A.z)>.01||std::abs(D.anchor.x-A.x)>.01||
           std::abs(D.anchor.z-A.z)<=110.||std::abs(D.anchor.z-A.z)>146.)return;
        double Degree=0.;if(!T::NativeAstHopDegrees(NativeVisual.ClimbPoint,FVector(D.anchor.x,0,D.anchor.z),Degree))return;
        CachedReachSequence=Preview->sequence;CachedReachActivation=B->id;CachedReachDegree=Degree;
        NativeVisual.ReachSequence=Preview->sequence;NativeVisual.ReachDegree=Degree;
        NativeVisual.ReachDirection=T::nativeDownHopAsset(Preview->asset)?-1:1;
    }
    // The accepted native ticket owns presentation even while its first
    // montage publication is busy/refused. Invalid native data must clear
    // the linked graph, not fall back to the legacy BPC target copy.
    void BindVisualPawn(APawn& Pawn){
        if(VisualPawn.Get()!=&Pawn){
            ResetVisualAnchor();
        }
        VisualPawn=&Pawn;
    }
    void RefreshNativeVisual(APawn& Pawn,const pwg::traversal::ActionState& State,
        const pwg::traversal::FNativeAstCatchDefinition& Def,
        const d32::terrain::j3::TerrainActionDependency* Offer,const pwg::j1::BoundLease& B,d32::XZ Center,
        const std::optional<pwg::traversal::Anchor>& NativeAnchor,bool LocalBasin){
        namespace T=pwg::traversal;
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NativeAstVisual")))return;
        BindVisualPawn(Pawn);NativeVisual={};
        const auto& P=State.ticket.plan;
        if(!Offer||!B||Offer->scope!=P.scope||Offer->sequence!=P.sequence)return;
        if(Offer->nativeFront){
            // Moving target requires a newly validated anchor even when a
            // same-frame correction reuses the visible montage instance.
            ResetVisualAnchor();
            if(Offer->nativeFront->activation!=B->id||!NativeAnchor||!NativeAnchor->valid()||
               !d32::sameRef(Offer->nativeFront->ref,P.targets[0]))return;
            VisualAnchor=*NativeAnchor;VisualActivation=B->id;VisualSequence=P.sequence;
        }else if(!Offer->targets[0]||Offer->targets[0]->activation!=B->id)return;
        // Same clip/sequence can survive a correction while the accepted
        // target or offer descriptor changes. Only the exact previously
        // resolved terrain identity may reuse its cached presentation anchor.
        else if(!VisualAnchor||!VisualActivation||*VisualActivation!=B->id||VisualSequence!=P.sequence||
                !MatchesTerrainVisualKey(P.targets[0],*Offer->targets[0])){
            ResetVisualAnchor();
            const T::View View{P.scope,State.clip.simTick,Def.Definition.profile,B->id.content.job,true};
            const T::FeatureCoverage Coverage=LocalBasin?GuidedBasinCatchCoverage32(Def,{Center.x,Center.z}):CatchCoverage32(Def,{Center.x,Center.z});
            const auto Materials=[](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;};
            auto Field=LocalBasin?T::BoundFieldTraversal::buildGuidedBasinLocal(View,B,B,View.tick,Coverage,Materials):
                T::BoundFieldTraversal::build(View,B,B,View.tick,Coverage,Materials);
            if(!Field)return;
            const auto Ref=Field->localRef(*Offer->targets[0]);const auto Result=Field->resolve(*Offer->targets[0]);
            if(!Ref||!d32::sameRef(*Ref,P.targets[0])||Result.status!=T::Availability::Valid)return;
            VisualAnchor=Result.anchor;VisualActivation=B->id;VisualSequence=P.sequence;
            VisualTerrainRef=*Ref;VisualTerrainDescriptor=*Offer->targets[0];
        }
        // Type5's approach chooser style is not the final style. Only
        // an exact completed rear grip on a still-solid foot probe may
        // enable the original attached AST state and IK. The cached
        // anchor cannot substitute for this current-lease proof.
        const bool Vault5=State.definition.asset==5;
        bool Vault5Braced=false;
        if(Vault5&&State.ticket.phase==T::Phase::Attached){
            const T::View View{P.scope,State.clip.simTick,Def.Definition.profile,B->id.content.job,true};
            const T::CapsuleProfile Cap{Def.Definition.profile,Def.RadiusCm,Def.HalfHeightCm,.01};
            auto Field=T::BoundFieldTraversal::build(View,B,B,View.tick,CatchCoverage32(Def,{Center.x,Center.z}),
                [](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;});
            if(!Field||!Offer->targets[0])return;
            const auto Braced=d32::catchmotor::Vault5TerminalBraced32(State,*Field,*Offer->targets[0],Cap,Def.OutwardSide);
            if(!Braced)return;
            VisualAnchor=*Braced;Vault5Braced=true;
        }
        // Native terrain is extruded along Y: the authored spline's
        // outward right vector maps to the admitted Catch side. Original
        // MakeRotFromX(-Right) faces into that same exact canonical edge.
        const auto& A=*VisualAnchor;
        const FVector Into=Offer->nativeFront?FVector(-Def.OutwardSide*A.nz,0,Def.OutwardSide*A.nx):FVector(-Def.OutwardSide,0,0);
        NativeVisual.ClimbPoint=FTransform(FRotationMatrix::MakeFromX(Into).ToQuat(),FVector(A.x,0,A.z));
        NativeVisual.bAttached=State.ticket.phase==T::Phase::Attached;
        // The original Hop state (NewEnumerator6) copies the held ledge to
        // ClimbStartPoint before assigning the reach destination. Reconstruct
        // both from the same accepted plan/lease, including on correction;
        // never read the last displayed ClimbPoint as the predecessor.
        if(!NativeVisual.bAttached&&T::NativeAstLedgeHopAsset(Def.Definition.asset)&&
           !Offer->nativeFront&&P.predecessor&&Offer->predecessor==P.predecessor){
            const unsigned R=unsigned(T::Role::Support);
            if(Offer->targets[R]&&Offer->targets[R]->activation==B->id){
                const T::View View{P.scope,State.clip.simTick,Def.Definition.profile,B->id.content.job,true};
                auto Field=T::BoundFieldTraversal::build(View,B,B,View.tick,CatchCoverage32(Def,{Center.x,Center.z}),
                    [](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;});
                if(Field){
                    const auto& Source=*Offer->targets[R];
                    // Existing backHopLedges owner requires destination side
                    // == -source side. Same-side vertical Hop preserves facing.
                    const bool BackHop=T::NativeAstBackHopAsset(Def.Definition.asset);
                    const int SourceSide=BackHop?-Def.OutwardSide:Def.OutwardSide;
                    const auto Ref=Field->localRef(Source);const auto S=Field->resolve(Source);
                    const auto DestRef=Field->localRef(*Offer->targets[0]);
                    const auto D=Field->resolve(*Offer->targets[0]);
                    if(Ref&&d32::sameRef(*Ref,P.targets[R])&&!d32::sameRef(*Ref,P.targets[0])&&
                       DestRef&&d32::sameRef(*DestRef,P.targets[0])&&
                       D.status==T::Availability::Valid&&d32::sameAnchor(D.anchor,A)&&
                       S.status==T::Availability::Valid&&S.anchor.valid()&&
                       Field->convexGripCorner(Source,SourceSide)==T::LedgeStatus::Ready&&
                       Field->convexGripCorner(*Offer->targets[0],Def.OutwardSide)==T::LedgeStatus::Ready&&
                       (BackHop||FMath::Abs(S.anchor.x-A.x)<=.01)){
                        NativeVisual.ClimbStartPoint=FTransform(FRotationMatrix::MakeFromX(FVector(-SourceSide,0,0)).ToQuat(),
                            FVector(S.anchor.x,0,S.anchor.z));
                        NativeVisual.bHasClimbStartPoint=true;
                    }
                }
            }
        }
        NativeVisual.ApproachState=Def.Candidate.InState;
        const bool HangUp=!Vault5Braced&&(Vault5||T::NativeAstHangUpAsset(Def.Definition.asset)||T::NativeAstVaultAsset(Def.Definition.asset)||bool(Def.VerticalStart));
        NativeVisual.ParkourState=!HangUp&&State.ticket.phase==T::Phase::Attached?Def.Candidate.OutState:Def.Candidate.InState;
        NativeVisual.ClimbStyle=Vault5Braced?0:Def.Candidate.ClimbStyle;NativeVisual.IKWeight=HangUp?0.f:1.f;
        // Only called after successful Publish or exact IsCurrent. The
        // linked graph must still consume that very instance and sample.
        NativeVisual.MontageInstanceId=Montage.InstanceId();
        NativeVisual.MontagePosition=State.clip.position;
        NativeVisual.WitnessPlayer=P.scope.pawn;NativeVisual.WitnessPawnEpoch=P.scope.pawnEpoch;
        NativeVisual.WitnessSequence=P.sequence;NativeVisual.WitnessTick=State.clip.simTick;
        NativeVisual.WitnessTx=B->id.content.nextTx;
        NativeVisual.WitnessBody=Offer->nativeFront?Offer->nativeFront->body.id:0;
        NativeVisual.bValid=NativeVisual.MontageInstanceId!=INDEX_NONE;
    }
    // A transfer can temporarily close ordinary gameplay while the
    // authoritative native grip is retained. The published visual must
    // independently match the actual current activation and owned clip.
    // A cached pre-CAS anchor or a pending/failed montage publication
    // cannot re-enable the AST IK consumer.
    bool MatchesPublishedNativeGrip(const pwg::j1::ActivationId& Activation,
        const pwg::traversal::ClipSample& Clip,UAnimInstance* Anim,UAnimMontage* Asset)const{
        return bVisible&&NativeVisual.bValid&&VisualAnchor&&VisualAnchor->valid()&&
            VisualActivation&&*VisualActivation==Activation&&VisualSequence==Clip.action&&
            LastSequence==Clip.action&&LastFrame==Clip.simTick&&
            Montage.IsCurrent(Anim,Asset,Clip,1.f);
    }
    void Unorder(){
        if(auto* Mesh=OrderedMesh.Get())if(auto* Owner=TickOwner.Get())Mesh->RemoveTickPrerequisiteActor(Owner);
        OrderedMesh.Reset();TickOwner.Reset();
    }
    ~FCatchMontageConsumer(){Unorder();}
    void Clear(){
        Capture.Pump(nullptr,nullptr,false);
        NativeBodyQuery.Release();LastBodyQueryGate=INDEX_NONE;NativeVisual={};ResetVisualAnchor();
        if(bVisible&&!Montage.Release())return;
        if(bVisible)UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_VISUAL_CLEAR sequence=%llu tick=%llu"),(unsigned long long)LastSequence,(unsigned long long)LastFrame);
        bVisible=false;LastFrame=0;LastSequence=0;
        Unorder();
    }
    void Present(APawn& Pawn,const std::optional<pwg::traversal::ActionState>& State,
        const TArray<pwg::traversal::FNativeAstCatchDefinition>& Catalogue,AActor* Presenter,
        const d32::terrain::j3::TerrainActionDependency* Offer=nullptr,const pwg::j1::BoundLease& Bound={},d32::XZ Center={},
        const std::optional<pwg::traversal::Anchor>& NativeAnchor={},
        const std::optional<PWGv3AstBodyQuery32::FSample>& BodyQuery={},bool LocalBasin=false){
        namespace T=pwg::traversal;
        // Publication is transactional. Busy/owner replacement cannot
        // leave last frame's IK enabled for a corrected or retired action.
        // The owned montage is still retired/retried by its existing policy.
        NativeVisual={};
        ON_SCOPE_EXIT {
            const bool WantsBody=NativeVisual.bValid&&State&&State->ticket.plan.targets[0].source==T::Source::Body;
            const bool Exact=WantsBody&&BodyQuery&&NativeVisual.WitnessBody==BodyQuery->Body.id&&
                NativeVisual.WitnessTx==BodyQuery->Tx&&NativeVisual.WitnessTick==BodyQuery->Tick;
            if(!Exact)NativeBodyQuery.Release();
            const int32 Gate=!WantsBody?INDEX_NONE:!Exact?1:NativeBodyQuery.Publish(Presenter,BodyQuery)?0:2;
            if(Gate!=LastBodyQueryGate&&Gate!=INDEX_NONE)
                UE_LOG(LogGP020C,Display,TEXT("GP040_AST_BODY_QUERY_GATE pawn=%s tick=%llu tx=%llu body=%llu gate=%d"),
                    *GetNameSafe(&Pawn),(unsigned long long)NativeVisual.WitnessTick,(unsigned long long)NativeVisual.WitnessTx,
                    (unsigned long long)NativeVisual.WitnessBody,Gate);
            LastBodyQueryGate=Gate;
        };
        if(State&&State->ticket.active&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NativeAstVisual")))
            BindVisualPawn(Pawn);
        if(!State||!State->ticket.active||State->suspended||!T::visible(State->clip.phase)){Clear();return;}
        if((State->ticket.plan.targets[0].source==T::Source::Body||State->ticket.plan.targets[0].source==T::Source::POI)&&
           (!Offer||!Offer->nativeFront||!NativeAnchor)){Clear();return;}
        const auto& A=*State;const auto& C=A.clip;
        const auto* Def=Catalogue.FindByPredicate([&](const auto& X){
            const auto& Y=X.Definition;return Y.id==A.definition.id&&Y.revision==A.definition.revision&&
                Y.asset==C.asset&&Y.assetRevision==C.assetRevision&&Y.profile==A.definition.profile;
        });
        auto* M=Pawn.FindComponentByClass<UMoverComponent>();
        auto* Warp=Pawn.FindComponentByClass<UMotionWarpingComponent>();
        auto* Adapter=Warp?Warp->GetOwnerAdapter():nullptr;
        // Exact same authored visual owner as the trusted catalogue capture.
        auto* Mesh=Adapter?Adapter->GetMesh():(M?M->GetPrimaryVisualComponent<USkeletalMeshComponent>():nullptr);
        auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
        auto* Asset=Def?Def->Candidate.Montage.Get():nullptr;
        auto Trace=[&](int32 Gate){
            if(Gate==LastDiagnostic&&C.simTick<LastDiagnosticFrame+60)return;
            LastDiagnostic=Gate;LastDiagnosticFrame=C.simTick;
            UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_MONTAGE_GATE pawn=%s role=%d tick=%llu gate=%d mesh=%s anim=%s initialized=%d parallel=%d asset=%s active=%d phase=%d"),
                *GetNameSafe(&Pawn),int32(Pawn.GetLocalRole()),(unsigned long long)C.simTick,Gate,*GetNameSafe(Mesh),*GetNameSafe(Anim),
                int32(Anim&&Anim->IsInitialized()),int32(Mesh&&Mesh->IsRunningParallelEvaluation()),*GetNameSafe(Asset),
                int32(A.ticket.active),int32(C.phase));
        };
        if(!Anim||!Asset){Trace(!Def?1:!Asset?2:!Mesh?3:4);Clear();return;}
        if(!Presenter||Mesh->GetOwner()!=&Pawn){Trace(5);Clear();return;}
        if(OrderedMesh.Get()!=Mesh||TickOwner.Get()!=Presenter){
            if(bVisible&&!Montage.Release()){Trace(6);return;}
            bVisible=false;Unorder();
            // The next actual component tick starts its own animation work.
            // Only this admitted pawn is ordered; do not flush, disable parallel
            // evaluation, change animation settings or wait in the physics step.
            Mesh->AddTickPrerequisiteActor(Presenter);OrderedMesh=Mesh;TickOwner=Presenter;
        }
        // Same frame/action does not imply the same admitted clip after rollback.
        // Validate the actual owner/instance too: AnimInstance can reinitialize
        // without changing the simulation tick, mesh, or action sequence.
        if(bVisible&&Montage.IsCurrent(Anim,Asset,C,1.f)){
            RefreshNativeVisual(Pawn,A,*Def,Offer,Bound,Center,NativeAnchor,LocalBasin);
            Capture.Pump(&Pawn,&A,true,Mesh,NativeVisual.ClimbPoint.GetLocation(),NativeVisual.IKWeight,NativeVisual.bValid);return;
        }
        const auto Kind=!bVisible||LastSequence!=C.action||C.simTick<=LastFrame||
            !Montage.HasLiveInstance(Anim,Asset)?T::SampleKind::Correction:T::SampleKind::Forward;
        T::ClipUpdate Range;
        const auto Result=Montage.Publish(Anim,Asset,++Serial,C,Kind,1.f,Range);
        if(Result==T::EClipPublish::Busy){Trace(7);return;}
        if(Result!=T::EClipPublish::Published){
            Trace(20+int32(Result));
            if(bVisible||LastFrame!=C.simTick)UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_VISUAL_REFUSED pawn=%s tick=%llu result=%u"),
                *GetNameSafe(&Pawn),(unsigned long long)C.simTick,unsigned(Result));
            Clear();LastFrame=C.simTick;return;
        }
        Trace(0);
        RefreshNativeVisual(Pawn,A,*Def,Offer,Bound,Center,NativeAnchor,LocalBasin);
        const bool New=!bVisible||LastSequence!=C.action;
        bVisible=true;LastFrame=C.simTick;LastSequence=C.action;
        // A simulated proxy may skip every multiple of 30. Report actual
        // phase transitions and bounded elapsed-frame milestones instead.
        if(New||LastReceiptPhase!=int32(A.ticket.phase)||C.simTick<LastReceipt||C.simTick>=LastReceipt+30){
            LastReceipt=C.simTick;LastReceiptPhase=int32(A.ticket.phase);
            const auto* Instance=Anim->GetMontageInstanceForID(Montage.InstanceId());
            if(!Instance||Instance->Montage!=Asset||Instance->IsPlaying()||
               !FMath::IsNearlyEqual(double(Instance->GetPosition()),C.position,1.e-5)){
                UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_VISUAL_REFUSED pawn=%s tick=%llu reason=instance_observation"),
                    *GetNameSafe(&Pawn),(unsigned long long)C.simTick);
                Clear();return;
            }
            const auto* PS=Pawn.GetPlayerState<APWGv3SandboxPlayerState>();
            UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_VISUAL pawn=%s role=%d tick=%llu sequence=%llu instance=%d clip=%.6f phase=%u observed=%.6f weight=%.3f player_id=%d pawn_epoch=%d tx=%llu body=%llu ik_valid=%d"),
                *GetNameSafe(&Pawn),int32(Pawn.GetLocalRole()),(unsigned long long)C.simTick,(unsigned long long)C.action,
                Montage.InstanceId(),C.position,unsigned(A.ticket.phase),Instance->GetPosition(),Instance->GetWeight(),
                PS?PS->GetPlayerId():INDEX_NONE,PS?PS->PawnEpoch:INDEX_NONE,
                (unsigned long long)(Bound?Bound->id.content.nextTx:0),
                (unsigned long long)(Offer&&Offer->nativeFront?Offer->nativeFront->body.id:0),
                int32(NativeVisual.bValid&&VisualActivation&&Bound&&*VisualActivation==Bound->id&&VisualSequence==C.action));
        }
        Capture.Pump(&Pawn,&A,true,Mesh,NativeVisual.ClimbPoint.GetLocation(),NativeVisual.IKWeight,NativeVisual.bValid);
    }
};
struct FPawn32{
    // One ingress witness in the existing member; no writer or persistent ledger.
    std::optional<pwg::gp050::ValidatedIntent> GP050LastAccepted;
    uint64 GP050AttemptWindow=0;
    uint64 GP060ObservedGripTx=0;
    uint64 GP060LastBasinAstProbeTick=0;
    uint64 GP060BasinAstAttestedTick=0;
    int32 GP060BasinAstProbes=0;
    bool bGP060BasinLandingProbe=false;
    uint8 GP050Attempts=0;
    TWeakObjectPtr<APawn> Pawn;TWeakObjectPtr<APlayerState> PlayerState;TWeakObjectPtr<AController> Controller;
    std::optional<PWGv3J3UE::FNativeObjects> NativeIdentity;
    bool bLocal=false;d32::Key Key{};int32 PlayerId=INDEX_NONE,PawnEpoch=INDEX_NONE;
    float HX=0,HZ=0;int32 LastNativeFrame=INDEX_NONE;
    int64_t LastUsedNativeFrame=-1;uint64_t LastCommandFrame=0;bool bMissing=true;d32::Input Input{},LastApplied{};
    int32 CommittedFrame=INDEX_NONE;FVector CommittedPosition=FVector::ZeroVector;
    // The local joint path is deliberately seed-free. Record only the
    // exact successful native projection, never a network or save receipt.
    struct FStandaloneStanceProof {
        uint64 Epoch, Frame, Revision;
        int32 NativeFrame;
        float OldHalf, NewHalf;
    };
    std::optional<FStandaloneStanceProof> StandaloneStance;
    TArray<pwg::traversal::FNativeAstCatchDefinition> CatchCatalogue;
    bool CatchCaptureAttempted=false;
    TSharedPtr<FCatchMontageConsumer> CatchVisual;
    // Once-only authority selection retained by the existing pawn owner.
    // No action/physics writes occur in this ingress-only pilot.
    struct FCatchOffer {
        d32::terrain::j3::TerrainActionDependency Dependency;
        pwg::traversal::FNativeAstAirSelection Selection;
        // Exact original jump held until this scheduled ground offer
        // starts or is refused. No new RPC, timer or physics writer.
        float DeferredJump=0;
    };
    std::optional<FCatchOffer> CatchOffer,HangUpOffer,ReachOffer;
    uint64 CatchSequence=0,CatchLastRequest=0;
};
struct FObject32{
    d32::Key Key{};float HX=0,HZ=0;bool bBall=false;
    // Explicit policy belongs to the existing native creation owner.
    // Legacy assembly objects have no independent traversal grant.
    std::optional<pwg::field::traversal32::NativeObjectOwnerRecord> Owner{};
};
// Strict reflected boundary: verify exact parameter count/type/name before invocation.
struct FCall32{
    UFunction* Fn;TUniquePtr<FStructOnScope> Args;
    explicit FCall32(AActor* A,const TCHAR* Name,int32 Count):Fn(A?A->FindFunction(FName(Name)):nullptr){
        if(Fn&&Fn->NumParms==Count&&CastField<FBoolProperty>(Fn->GetReturnProperty()))Args=MakeUnique<FStructOnScope>(Fn);
    }
    template<class P> P* Param(const TCHAR* Name){auto* F=Args?FindFProperty<P>(Fn,FName(Name)):nullptr;return F&&F->HasAnyPropertyFlags(CPF_Parm)&&!F->HasAnyPropertyFlags(CPF_ReturnParm)?F:nullptr;}
    bool Actor(const TCHAR* Name,AActor* V){auto* P=Param<FObjectPropertyBase>(Name);if(!P||!V||!V->IsA(P->PropertyClass))return false;P->SetObjectPropertyValue_InContainer(Args->GetStructMemory(),V);return true;}
    bool Int(const TCHAR* Name,int64 V){auto* P=Param<FInt64Property>(Name);if(!P)return false;P->SetPropertyValue_InContainer(Args->GetStructMemory(),V);return true;}
    bool Transform(const TCHAR* Name,const FTransform& V){auto* P=Param<FStructProperty>(Name);if(!P||P->Struct!=TBaseStructure<FTransform>::Get())return false;*P->ContainerPtrToValuePtr<FTransform>(Args->GetStructMemory())=V;return true;}
    bool Invoke(AActor* A){if(!Args||!IsValid(A))return false;A->ProcessEvent(Fn,Args->GetStructMemory());return CastFieldChecked<FBoolProperty>(Fn->GetReturnProperty())->GetPropertyValue_InContainer(Args->GetStructMemory());}
};
bool PreparedPayload32(AActor* A){
    FCall32 Ready(A,TEXT("IsExternalPlanarPayloadPrepared"),1);if(!Ready.Invoke(A)||A->IsReplicatingMovement()||!A->GetIsReplicated())return false;
    TArray<UPrimitiveComponent*> Parts;A->GetComponents(Parts);
    for(auto* P:Parts)if(P&&(P->IsSimulatingPhysics()||(P->GetCollisionEnabled()!=ECollisionEnabled::QueryOnly&&P->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)||(P->GetCollisionEnabled()==ECollisionEnabled::QueryOnly&&P->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Ignore)))return false;
    return Cast<UPrimitiveComponent>(A->GetRootComponent())!=nullptr;
}
bool Descriptor32(AActor* A,FVector& Extent,float& Mass){
    FCall32 D(A,TEXT("GetExternalPlanarBoxDescriptor"),3);
    auto* E=D.Param<FStructProperty>(TEXT("HalfExtentCm"));auto* M=D.Param<FFloatProperty>(TEXT("MassKg"));
    if(!E||E->Struct!=TBaseStructure<FVector>::Get()||!E->HasAnyPropertyFlags(CPF_OutParm)||!M||!M->HasAnyPropertyFlags(CPF_OutParm)||!D.Invoke(A))return false;
    Extent=*E->ContainerPtrToValuePtr<FVector>(D.Args->GetStructMemory());Mass=M->GetPropertyValue_InContainer(D.Args->GetStructMemory());
    return !Extent.ContainsNaN()&&Extent.X>=1&&Extent.Y>=1&&Extent.Z>=1&&Extent.X<150&&Extent.Z<200&&FMath::IsFinite(Mass)&&Mass>0&&Mass<=500;
}
}
struct FPWGv3DynamicWorld {
    TUniquePtr<d32::World> Solver;TUniquePtr<d32::Session> Session;TUniquePtr<d32::Coordinator> Clock;
    std::unique_ptr<pwg::field::a2::f5::FNativeTerrainDurability> F5; // outlives Joint
    uint64_t F5AckTx=0;
    // R4 compacted restore remains dormant; no R3 map or NP release.
    std::optional<pwg::field::a2::f5::Receipt> R4RestoreHead;
    std::optional<pwg::field::a2::j3wire::Identity> R4RestoreIdentity;
    pwg::j1::BoundLease R4RecoveredBound;
    bool bR4OpenPending=false,bR4StagePrepared=false,bR4InstallQueued=false,bR4InstallConfirmed=false;
    double R4RestoreDeadline=0.;
    // Explicit R3 host dormant preparation; never treated as legacy
    // replay, regular startup or a production admission.
    std::optional<pwg::gp050::fresh::R3StartupSpec> R3Spec;
    std::optional<pwg::gp050::fresh::FrameMap> R3Map;
    std::optional<pwg::field::a2::j3wire::Identity> R3ArchiveIdentity;
    pwg::j1::Root R3RecoveredRoot;
    pwg::j1::BoundLease R3RecoveredBound;
    bool bR3InstallQueued=false,bR3InstallConfirmed=false,bR3NeutralStarted=false;
    bool bR3PermitSent=false,bR3ActivatedSent=false;
    double R3LiveDeadline=0.;
    struct FR3Emission{FPWGv3J3PreparedPairTag Tag;d32::wire::Packet Packet;};
    std::deque<FR3Emission> R3Emissions;
    std::optional<FPWGv3J3PreparedPairTag> R3AlignedAuthority,R3AlignedOutput;
    int32 R3FixtureEpoch=INDEX_NONE;
    double R3Deadline=0.;
    bool bR3OpenPending=false,bR3StagePrepared=false,bR3HostWitness=false;
    std::unique_ptr<PWGv3J3UE::FR3AuthorityTransfer> R3Peer;
    bool FixtureEpochMatches(const APWGv3SandboxGameState& GS)const{
        return GS.ReadyEpoch>=0&&(R3Spec?GS.ReadyEpoch==R3FixtureEpoch:
            uint64_t(GS.ReadyEpoch)+1==Epoch);
    }
    std::unique_ptr<PWGv3J3UE::FContentCatchupPilot> J1CatchupPilot;
    bool bJ1CatchupPilotRejected=false;
    std::optional<pwg::field::a2::f5::FColdReplaySpec> F5Cold;
    uint64_t F5ColdHeadTick=0,F5ColdHighWater=0,F5ColdRequestCount=0;
    double F5ColdDeadline=0.;
    bool bF5ColdComplete=false,bF5ColdResume=false,bF5ColdLive=false,bF5ColdOpenPending=false;
    TArray<FVector> F5ColdSpawnPositions;
    std::unique_ptr<d32::terrain::JointRuntime> Joint; // destroyed before Clock/Session/World
    std::unique_ptr<FJ2ViewportProbe> J2Viewport; // destroyed before Joint
    std::unique_ptr<PWGv3J3UE::FAuthorityPeer> J3Peer;
    std::unique_ptr<d32::terrain::j3::RemovalAuthority> J3RemovalGate;
    std::unique_ptr<pwg::gp050::RequestIdentity<>> GP050Identity;
    pwg::gp050::IntentQueue<> GP050Queue;
    std::optional<pwg::j1::Request> GP050InFlight;
    std::unique_ptr<d32::terrain::j3::Membership> J3Members;
    TWeakObjectPtr<APlayerState> J3DepartedState;
    struct FAttachedLogout {
        PWGv3J3UE::FNativeObjects Host,Remote;
        TWeakObjectPtr<UNetDriver> Net;
        TWeakObjectPtr<APWGv3SandboxGameState> GS;
        std::shared_ptr<const d32::terrain::ActiveBundle> Bundle;
        uint64_t Epoch,Frame,Revision,High;
        int64_t NextNative;
        double Deadline;
    };
    std::optional<FAttachedLogout> AttachedLogout;
    // Private owner-side state, never populated from an RPC or player option.
    struct FAttachedDormant {
        std::shared_ptr<PWGv3J3UE::FNativeRegistry> Registry;
        d32::terrain::j3::PeerPossession Host,Remote;
        PWGv3J3UE::FNativeObjects HostObjects,RemoteObjects;
        TWeakObjectPtr<UNetDriver> Net;
        std::shared_ptr<const d32::terrain::ActiveBundle> Bundle;
        d32::terrain::j3::Participant Fresh;
        uint64_t Before,Revision,High;
        int64_t Native;
        std::chrono::steady_clock::time_point Deadline;
        std::optional<PWGv3J3UE::FPreparedAttachedDormant> Offer;
        std::optional<d32::terrain::j3::AttachedInstallReceipt> Installed;
        std::optional<FPWGv3J3PreparedPairTag> PairTag;
        std::optional<d32::wire::Packet> LiveRemote,LiveHost;
        bool CommitSent=false;
        int32 CommitAuthorityFrame=0;
        // Fixed 30s joining budget at 60Hz, bounded to 2048 exact live
        // writer witnesses. No reconstructed or proposed receipts.
        std::vector<FPWGv3J3PreparedPairTag> AlignedAuthorityWitnesses;
        std::optional<FPWGv3J3PreparedAlignedReceipt> AlignedReceipt;
        bool CancelRequested=false,Retired=false,CloseRequested=false;
        FPawn32 RetiredPawn;
        uint64_t RetiredFrame=0;
        // Exact CP23 offered contract and owned native quarantine, moved
        // from the reservation before destroying its preparation owner.
        std::optional<PWGv3J3UE::FPreparedClientContract> OriginalPreparedOffer;
        bool OwnsQuarantine=false;
        std::optional<d32::terrain::j3::j2owner::ContentPin> J2Cut;
    };
    std::optional<FAttachedDormant> AttachedDormant;
    // The verified registry has a 64-row lifetime budget. Retain only
    // previously cancelled Joining controller incarnations, never raw IDs.
    TArray<PWGv3J3UE::FWeakNativeObject> RetiredJoiningControllers;
    // PREPARED reservation is not Pawns/Session membership. Retain the
    // quarantined actor identity until real UE cleanup, even after expiry.
    struct FAttachedPrepared {
        std::shared_ptr<PWGv3J3UE::FNativeRegistry> Registry;
        d32::terrain::j3::PeerPossession Host,Remote;
        PWGv3J3UE::FNativeObjects HostObjects,RemoteObjects;
        TWeakObjectPtr<UNetDriver> Net;
        FPawn32 Candidate;
        d32::terrain::j3::PreparedAdmission Pin;
        bool Cancelled=false;
        std::optional<d32::terrain::j3::PreparedFieldSender> Transfer;
        std::optional<PWGv3J3UE::FPreparedClientContract> OfferedContract;
        bool ContractReady=false;
        std::optional<d32::terrain::j3::PreparedFieldPin> Presented;
        bool BoundaryConfirmed=false,CloseRequested=false;
        // The common tick owner must supply one genuine authoritative
        // candidate receipt. No producer from field-only or fake topology.
        std::optional<FPWGv3J3PreparedPairOffer> PairOffer;
        bool PairStaged=false,PairOfferSent=false;
        // One increment of this controller's ignore stack and original
        // enabled actor collision, acquired only at verified ingress.
        bool OwnsQuarantine=false;
        std::optional<d32::terrain::j3::j2owner::ContentPin> J2Cut;
    };
    std::optional<FAttachedPrepared> AttachedPrepared;
    // One ledger for this actual domain lifetime, using the existing native
    // registry. No implicit local-player proof, no reset/rebootstrap on denial.
    std::shared_ptr<PWGv3J3UE::FNativeRegistry> VerifiedAttachedRegistry;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
    TSharedPtr<PWGv3J3UE::FDeveloperInitialLoginUE> DeveloperLogin;
    // Exact already-published remote awaiting the existing physics owner
    // retirement. No native principal becomes reusable merely on Logout.
    struct FDeveloperRetirement {
        d32::terrain::j3::PeerConnection Id;
        PWGv3J3UE::FWeakNativeObject Channel;
        d32::Key Capsule;
        uint64_t Player,Generation;
    };
    std::optional<FDeveloperRetirement> DeveloperRetirement;
    // Same existing runtime owns the reservation and transport. Quarantined
    // actors are not Pawns/Session members before native admission.
    struct FJ2Pending {
        d32::terrain::j3::ProductJoinPin Pin;
        PWGv3J3UE::FWeakNativeObject Channel;
        std::optional<d32::terrain::j3::PeerPossession> Proof;
        std::optional<PWGv3J3UE::FNativeObjects> Actual;
        std::optional<FPawn32> Candidate;
        std::optional<d32::PawnAdmission> SpawnShape; // provisional exact reservation, not solver membership
        TWeakObjectPtr<APWGv3SandboxController> RetiredController;
        TWeakObjectPtr<APlayerState> RetiredState;
        std::unique_ptr<d32::terrain::j3::gp050join::HostCapture> Capture;
        PWGv3J3UE::FJ2PacedCursor Cursor;
        std::optional<d32::terrain::j3::gp050join::Ready> Ready;
        std::optional<d32::terrain::j3::j2owner::ContentPin> Cut;
        std::optional<FPWGv3J3J2Offer> Offer;
        double LastOfferTime=-1.;
        std::optional<d32::terrain::j3::gp050join::Barrier> Barrier;
        std::optional<FPWGv3J3J2Control> BarrierControl;
        bool OfferAcknowledged=false,CancelRequested=false;
        bool NativeAdmitted=false,RetirementQueued=false,RetirementFinished=false,BarrierSent=false;
        double BarrierCreditNext[2]={-1.,-1.};
        uint64 BarrierSendFrame=MAX_uint64;
        std::deque<FPWGv3J3PreparedPairTag> NativeOutputs;
        std::optional<FPWGv3J3J2Alignment> Aligned;
        bool GameplayReleased=false,ReleaseSent=false;
    };
    std::optional<FJ2Pending> J2Pending;
    // Passive tombstones for exact native callbacks after a J2 actor's
    // withdrawal. Not an admission owner and no permission to simulate.
    struct FJ2RetiredCallback {
        PWGv3J3UE::FWeakNativeObject Pawn;
        d32::Key Capsule{};
        uint64_t Revision=0,GeometryRevision=0,LastFrame=0;
        int64_t NativeOrigin=-1;
    };
    TArray<FJ2RetiredCallback> J2RetiredCallbacks;
#endif
    std::optional<d32::terrain::j3::PeerConnection> VerifiedAttachedHost,VerifiedAttachedInitialRemote;
    bool bVerifiedAttachedBootstrap=false;
    bool bJ3=false,bAttached=false;
    std::shared_ptr<const d32::terrain::j3::ObjectAdmission> NativeObjectContract;
    TOptional<pwg::field::traversal32::authored::FBeamLane> BeamLane;
    // Before the existing owner-channel bootstrap, preserve the original NP9
    // local selection. After construction every live receipt uses the pinned
    // channel mode rather than re-reading independent command-line booleans.
    d32::wire::TraversalReceipt SelectedTraversalReceipt32()const noexcept{
        if(!bJ3||bAttached)return d32::wire::TraversalReceipt::Disabled;
        if(J3Peer)return J3Peer->ReceiptMode();
        return d32::terrain::j3::npTraversal(APWGv3DynamicPlayground::TraversalNPProtocolRequested());
    }
    std::optional<d32::terrain::j3::AuthoredAttachedFixture> AttachedFixture;
    std::unique_ptr<PWGv3Hybrid::FPresentation> HPresentation;
    bool HSeedPublished=false;
    struct FResetSeedPair {
        FPWGv3J3ResetResumePoint Point;
        FPWGv3D32SyncState Host,Remote;
    };
    TOptional<FResetSeedPair> FrozenResetSeeds;
    struct FResetNativeTarget {
        TWeakObjectPtr<UMoverComponent> Mover;
        TWeakObjectPtr<UMoverNetworkPredictionLiaisonComponent> Liaison;
        TWeakObjectPtr<UCapsuleComponent> Capsule;
        FVector Position=FVector::ZeroVector,Velocity=FVector::ZeroVector;
        FMoverSyncState Before;
        bool bLocal=false,bWritten=false;
        int32 LastObservedFrame=INDEX_NONE;
    };
    TArray<FResetNativeTarget> ResetNativeTargets;
    int32 ResetPublishFrame=INDEX_NONE;
    bool bResetPublishClockArmed=false,bResetPairObserved=false;
    bool bJ2RejectNext=false,bJ2RejectionUsed=false;
    // Opt-in standalone diagnostic: hold the actual pre-removal support lease only until the next observed revision.
    std::shared_ptr<const d32::terrain::ActiveBundle> J2SupportLease;
    std::optional<d32::terrain::FeatureBinding> J2SupportFeature;
    d32::Key J2SupportPawn{};
    uint16_t J1FloorBottom=0,J1FloorThickness=0,J1RemovalHalf=0,J1Scale=1;
    uint64_t F6LastPumpFrame=MAX_uint64;
    pwg::field::a2::ActiveSet J1Active=pwg::field::a2::ActiveSet::legacy();
    std::shared_ptr<const d32::terrain::j3::GeometryClosure> VaultClosure;
    std::shared_ptr<const d32::terrain::j3::GeometryClosure> VaultGeometry(const pwg::j1::BoundLease& B){
        if(!B)return {};
        if(!VaultClosure||VaultClosure->bound()!=B)VaultClosure=d32::terrain::j3::GeometryClosure::deriveVerified(B,J1Active);
        return VaultClosure;
    }
    uint64_t J1RequestId=0;
    TArray<FPawn32> Pawns;std::vector<d32::Key> PendingRetire;TArray<FObject32> Objects;std::vector<d32::Key> Terrain;d32::PredictionGeometry PrimitiveGeometry;
    std::vector<d32::DriveSample> DriveSamples;std::vector<d32::PairSample> PairSamples;
    uint64_t Epoch=0,NextId=0;bool bReplayDone=false;
    bool bRigPrepare02Attempted=false;
    // Part B only: never share part A's diagnostic flag or owner object.
    bool bDesignedSP58Attempted=false;
    TSharedPtr<PWGv3RigPrepare02::FThreadMailbox62,ESPMode::ThreadSafe> ThreadMail62;
    PWGv3RigPrepare02::FThreadRequest62 ThreadRequest62;
    TWeakObjectPtr<APawn> ThreadPawn62;
    d32::Key ThreadKey62{};
    uint64 ThreadApp62=0,ThreadRev62=0;
    int32 ThreadNative62=INDEX_NONE,ThreadPlayer62=INDEX_NONE,ThreadGeneration62=INDEX_NONE;
    UPTRINT ThreadSolver62=0;
    bool bThreadRoster66=false,bTransferAttempt66=false;
    bool bGetupRequested72=false,bRecovered72=false;
    double ArmDirection73=0,StepSum73=0,StepMax73=0;
    uint64 StepCount73=0,ArmCount73=0;
    bool bArmInputReported73=false,bViewportRequested74=false,bRawSpace74=false;
    uint64 GetupFrame72=0;
    int32 RecoveryTries72=0;
    const char* LastRecoveryGap72="NOT_REQUESTED";
    PWGv3RigPrepare02::FThreadRequest62 VerifiedRoster66;
    int32 VerifiedChaosFrame66=INDEX_NONE;
    // A real native writer receipt, not a pending-state inference. The
    // old capsule remains the sole owner until an output fence can commit.
    struct FDesignedNative64 {
        TWeakObjectPtr<UMoverComponent> Mover;
        TWeakObjectPtr<APawn> Pawn;
        TWeakObjectPtr<AController> Controller;
        TWeakObjectPtr<APlayerState> PlayerState;
        d32::Key Key{};
        uint64 Tick=0,Revision=0,Hash=0;
        int32 Native=INDEX_NONE,Player=INDEX_NONE,Generation=INDEX_NONE;
        FMoverSyncState FinalState;
    };
    TOptional<FDesignedNative64> Staged64,Finalized64;
    uint64 FirstNativeAttempt64=0;
    int32 CommitCount64=0,FinalizeCount64=0;
    bool bNativeBoundaryReported64=false;
    const TCHAR* NativeGap64=TEXT("FINALIZE64_NO_COMMITTED_OUTPUT");
    static bool MixedPeer77(const FPawn32& V,const UWorld* W,const UNetConnection* Expected=nullptr,bool bRequireCollision=true){
        auto* P=V.Pawn.Get();auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
        auto* PS=Cast<APWGv3SandboxPlayerState>(V.PlayerState.Get());
        auto* M=P?P->FindComponentByClass<UMoverComponent>():nullptr;
        auto* C=P?P->FindComponentByClass<UCapsuleComponent>():nullptr;
        auto* L=P?P->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
        auto* Net=W?W->GetNetDriver():nullptr;auto* Conn=PC?PC->GetNetConnection():nullptr;
        return IsInGameThread()&&W&&P&&PC&&PS&&M&&C&&L&&Net&&Conn&&
            (!Expected||Conn==Expected)&&Net->ClientConnections.Num()==1&&Net->ClientConnections[0].Get()==Conn&&
            !Net->ServerConnection&&Conn->GetDriver()==Net&&!Conn->IsClosingOrClosed()&&Conn->OwningActor.Get()==PC&&
            P->GetWorld()==W&&PC->GetWorld()==W&&P->HasAuthority()&&!P->IsLocallyControlled()&&!V.bLocal&&
            PC->HasAuthority()&&!PC->IsLocalController()&&P->GetController()==PC&&PC->GetPawn()==P&&
            P->GetPlayerState()==PS&&PC->GetPlayerState<APWGv3SandboxPlayerState>()==PS&&
            PS->GetPlayerId()==V.PlayerId&&PS->PawnEpoch==V.PawnEpoch&&!PS->ConnectionId.IsEmpty()&&
            (!bRequireCollision||P->GetActorEnableCollision())&&!C->IsSimulatingPhysics()&&M->GetUpdatedComponent()==C&&
            !M->IsBackendAsync()&&PWGv3PhysicsRuntime::IsInstalled(*M);
    }
    static bool ClientRigOwnerRequested77(){
        return FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigMPClientOwner77"));
    }
    static bool LocalPeer77(const FPawn32& V,const UWorld* W){
        auto* P=V.Pawn.Get();auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
        auto* PS=Cast<APWGv3SandboxPlayerState>(V.PlayerState.Get());
        auto* M=P?P->FindComponentByClass<UMoverComponent>():nullptr;
        auto* C=P?P->FindComponentByClass<UCapsuleComponent>():nullptr;
        return IsInGameThread()&&W&&P&&PC&&PS&&M&&C&&V.bLocal&&P->GetWorld()==W&&PC->GetWorld()==W&&
            P->HasAuthority()&&P->IsLocallyControlled()&&PC->HasAuthority()&&PC->IsLocalController()&&
            PC->GetPawn()==P&&P->GetController()==PC&&P->GetPlayerState()==PS&&
            PC->GetPlayerState<APWGv3SandboxPlayerState>()==PS&&PS->GetPlayerId()==V.PlayerId&&
            PS->PawnEpoch==V.PawnEpoch&&P->GetActorEnableCollision()&&!C->IsSimulatingPhysics()&&
            M->GetUpdatedComponent()==C&&!M->IsBackendAsync()&&PWGv3PhysicsRuntime::IsInstalled(*M);
    }
    struct FDesignedSPLease58 final : d32::p3::DesignedRigBoundary::Lease {
        TWeakObjectPtr<APawn> Pawn;
        TWeakObjectPtr<UMoverComponent> Mover;
        TWeakObjectPtr<UCapsuleComponent> Capsule;
        TWeakObjectPtr<UMoverNetworkPredictionLiaisonComponent> Liaison;
        TWeakObjectPtr<AController> Controller;
        TWeakObjectPtr<APlayerState> PlayerState;
        d32::p3::Stamp Stamp{};d32::Key Key{};
        // Read-only actual native receipt. It is not a release permit.
        const TCHAR* Gap=TEXT("DESIGNED_UE_CONTEXT");
        bool bNativeReceipt=false,bOwned=false,bAtomicHistoryCut66=false,bRecoveryReceipt72=false,bMixed77=false;
        // Set only at the actual two-writer confirmed boundary. It is not
        // permission to perform the standalone atomic history cut.
        bool bMixedBoundary80=false;
        FPawn32 Peer77,RemoteOwner77;TWeakObjectPtr<UNetConnection> Connection77;
        bool bClientOwner77=false;
        bool ExactMixed77()const noexcept{
            auto* P=Pawn.Get();if(!P||!Connection77.IsValid())return false;
            if(!bClientOwner77)return MixedPeer77(Peer77,P->GetWorld(),Connection77.Get());
            return RemoteOwner77.Pawn.Get()==P&&RemoteOwner77.Key==Key&&
                MixedPeer77(RemoteOwner77,P->GetWorld(),Connection77.Get(),false)&&
                LocalPeer77(Peer77,P->GetWorld());
        }
        bool allowsMixedMembers(const d32::p3::Stamp& S,d32::Key K,const std::vector<d32::Key>& R)const noexcept override{
            return bMixed77&&Connection77.IsValid()&&Pawn.IsValid()&&K==Key&&S.epoch==Stamp.epoch&&
                S.player==Stamp.player&&S.pawnGeneration==Stamp.pawnGeneration&&
                R.size()==2&&R[0].id<R[1].id&&
                std::count(R.begin(),R.end(),Key)==1&&std::count(R.begin(),R.end(),Peer77.Key)==1&&
                ExactMixed77();
        }
        bool allowsAtomicHistoryCut(const d32::p3::Stamp& S,d32::Key K)const noexcept override{
            return bAtomicHistoryCut66&&prepare(S,K,true);
        }
        // An actual native writer owner must supply the synchronous output
        // fence. No implementation is installed in this checkpoint.
        struct FOutputFence {
            virtual ~FOutputFence()=default;
            virtual bool CanTransfer(const FDesignedSPLease58&,const d32::p3::Stamp&,bool)const noexcept=0;
            virtual bool Transfer(const FDesignedSPLease58&,const d32::p3::Stamp&,bool)noexcept=0;
            virtual bool Owns(const FDesignedSPLease58&)const noexcept=0;
        };
        FOutputFence* Output=nullptr;
        bool ExactObjects()const noexcept{
            auto* Pn=Pawn.Get();auto* M=Mover.Get();auto* C=Capsule.Get();auto* PC=Controller.Get();
            return IsInGameThread()&&Pn&&M&&C&&PC&&Liaison.IsValid()&&PlayerState.IsValid()&&
                (Pn->GetNetMode()==NM_Standalone|| (bMixed77&&Pn->GetNetMode()==NM_ListenServer&&
                 ExactMixed77()))&&
                Pn->HasAuthority()&&(bClientOwner77?!Pn->IsLocallyControlled():Pn->IsLocallyControlled())&&
                Pn->GetController()==PC&&PC->GetPawn()==Pn&&Pn->GetPlayerState()==PlayerState.Get()&&
                M->GetOwner()==Pn&&M->GetUpdatedComponent()==C&&!M->IsBackendAsync()&&
                PWGv3PhysicsRuntime::IsInstalled(*M)&&!C->IsSimulatingPhysics();
        }
        bool OwnsActive()const noexcept{
            return bOwned&&Output&&ExactObjects()&&!Pawn->GetActorEnableCollision()&&Output->Owns(*this);
        }
        bool prepare(const d32::p3::Stamp& Expected,d32::Key K,bool bToRig)const noexcept override{
            if(K!=Key||!bNativeReceipt||!Output||!ExactObjects()||bToRig==bOwned)return false;
            if(bToRig){if(Expected!=Stamp||!Pawn->GetActorEnableCollision())return false;}
            else if(Expected.epoch!=Stamp.epoch||Expected.player!=Stamp.player||
                    Expected.pawnGeneration!=Stamp.pawnGeneration||Expected.sequence!=Stamp.sequence+1||
                    !OwnsActive())return false;
            return Output->CanTransfer(*this,Expected,bToRig);
        }
        bool commit(const d32::p3::Stamp& Expected,d32::Key K,bool bToRig)noexcept override{
            // A false Transfer must leave the previous native owner intact.
            if(!prepare(Expected,K,bToRig)||!Output->Transfer(*this,Expected,bToRig))return false;
            bOwned=bToRig;return true;
        }
    };
    // These lifetimes precede Clock/Session/World destruction. There is no
    // active lease installation in CP58: the existing writer still owns
    // capsule output. Do not introduce a fixture or second solver.
    struct FDesignedSPTerrain58 final : d32::p3::TerrainClearance {
        std::vector<d32::Key> Keys;
        d32::PredictionGeometry Geometry;
        explicit FDesignedSPTerrain58(const std::vector<d32::Key>& K,const d32::PredictionGeometry& G):Keys(K),Geometry(G){}
        bool owns(const d32::World& W,d32::Key K)const override{
            const auto I=std::find(Keys.begin(),Keys.end(),K);
            if(I==Keys.end()||Keys.size()!=Geometry.segments.size()+Geometry.boxes.size()||std::count(Keys.begin(),Keys.end(),K)!=1)return false;
            const auto Id=W.nativeBody(K);b2ShapeId Shape=b2_nullShapeId;
            if(!W.bindingValid(K)||!b2Body_IsValid(Id)||b2Body_GetType(Id)!=b2_staticBody||
               !b2Body_IsEnabled(Id)||b2Body_GetShapes(Id,&Shape,1)!=1||!b2Shape_IsValid(Shape)||
               b2Shape_IsSensor(Shape))return false;
            const size_t Index=size_t(I-Keys.begin());
            if(Index<Geometry.segments.size()){
                if(b2Shape_GetType(Shape)!=b2_segmentShape)return false;
                const auto Seg=b2Shape_GetSegment(Shape);
                const auto A=b2Body_GetWorldPoint(Id,Seg.point1),B=b2Body_GetWorldPoint(Id,Seg.point2);
                const auto& S=Geometry.segments[Index];
                return K.id==S.id&&A.x==S.a.x*.01f&&A.y==S.a.z*.01f&&B.x==S.b.x*.01f&&B.y==S.b.z*.01f;
            }
            const auto& X=Geometry.boxes[Index-Geometry.segments.size()];
            if(K.id!=X.id||b2Shape_GetType(Shape)!=b2_polygonShape)return false;
            const auto Pos=b2Body_GetPosition(Id);const auto Poly=b2Shape_GetPolygon(Shape);
            if(Poly.count!=4||Poly.radius!=0.f||!FMath::IsNearlyEqual(Pos.x,X.center.x*.01f,.00001f)||
               !FMath::IsNearlyEqual(Pos.y,X.center.z*.01f,.00001f))return false;
            unsigned Mask=0;
            for(int32 N=0;N<4;++N){
                const auto V=Poly.vertices[N];
                if(!FMath::IsNearlyEqual(FMath::Abs(V.x),X.half.x*.01f,.00001f)||
                   !FMath::IsNearlyEqual(FMath::Abs(V.y),X.half.z*.01f,.00001f))return false;
                Mask|=1u<<((V.x>0?1:0)+(V.y>0?2:0));
            }
            return Mask==15;
        }
        bool clearAabb(const d32::World& W,const d32::p3::Stamp& S,d32::XZ C,d32::XZ H)const override{
            // Only the initial immutable flat runway, no inferred field.
            // CP57 separately tests every actual native shape and segment.
            if(S.tick!=W.tick()||S.revision!=W.rev()||!d32::finite(C)||!d32::finite(H)||
               H.x<=0||H.z<=0||C.x-H.x<=-1600||C.x+H.x>=200||C.z-H.z<-.5f||C.z+H.z>=350)return false;
            for(const auto& B:Geometry.boxes)if(std::abs(C.x-B.center.x)<H.x+B.half.x-.5f&&
                std::abs(C.z-B.center.z)<H.z+B.half.z-.5f)return false;
            return !Keys.empty()&&std::all_of(Keys.begin(),Keys.end(),[&](auto K){return K.epoch==S.epoch&&owns(W,K);});
        }
    };
    struct FDesignedSPFence66 final : FDesignedSPLease58::FOutputFence {
        TWeakObjectPtr<USkeletalMeshComponent> Mesh;
        TArray<TWeakObjectPtr<UPrimitiveComponent>> Parts;
        bool bActive=false;
        bool SameParts(const FDesignedSPLease58& L)const noexcept{
            auto* Pn=L.Pawn.Get();auto* S=Mesh.Get();
            if(!L.ExactObjects()||!Pn||!S||S->GetOwner()!=Pn||!S->IsRegistered()||
               S->IsAnySimulatingPhysics())return false;
            TArray<UPrimitiveComponent*> Current;Pn->GetComponents(Current);
            if(Current.Num()!=Parts.Num())return false;
            for(auto* C:Current){
                if(!IsValid(C)||C->IsSimulatingPhysics()||
                   !Parts.ContainsByPredicate([&](const TWeakObjectPtr<UPrimitiveComponent>& P){return P.Get()==C;}))return false;
                if(auto* Sk=Cast<USkeletalMeshComponent>(C);Sk&&Sk->IsAnySimulatingPhysics())return false;
            }
            return true;
        }
        bool CanTransfer(const FDesignedSPLease58& L,const d32::p3::Stamp& S,bool ToRig)const noexcept override{
            if(!SameParts(L))return false;
            if(ToRig)return !bActive&&S==L.Stamp&&L.bNativeReceipt&&L.Pawn->GetActorEnableCollision()&&
                (L.bMixed77?(L.bMixedBoundary80&&!L.bAtomicHistoryCut66):L.bAtomicHistoryCut66);
            return bActive&&L.bRecoveryReceipt72&&!L.Pawn->GetActorEnableCollision();
        }
        bool Transfer(const FDesignedSPLease58& L,const d32::p3::Stamp& S,bool ToRig)noexcept override{
            if(!CanTransfer(L,S,ToRig))return false;
            auto* Pn=L.Pawn.Get();Pn->SetActorEnableCollision(!ToRig);
            if(Pn->GetActorEnableCollision()!=!ToRig||!SameParts(L)){
                Pn->SetActorEnableCollision(ToRig);return false;
            }
            bActive=ToRig;return true;
        }
        bool Owns(const FDesignedSPLease58& L)const noexcept override{
            return bActive&&SameParts(L)&&!L.Pawn->GetActorEnableCollision();
        }
    };
    // Pure render representation: never a physics owner or part of the pawn
    // primitive roster. Unbound bones keep the captured local pose.
    struct FDesignedPose70 {
        TWeakObjectPtr<USkeletalMeshComponent> Source;
        TWeakObjectPtr<USkeletalMesh> Asset;
        TWeakObjectPtr<UPoseableMeshComponent> View;
        TArray<FTransform> Local;
        TArray<int32> Slot;
        std::array<FTransform,23> Relative{};
        std::array<double,23> Depth{};
        std::array<int32,23> Bones{};
        bool bViewLease=false;
        static FName LeaseTag(){return FName(TEXT("PWGv3.DesignedRigPose71"));}
        uint64 LastFrame=0;
        ~FDesignedPose70(){Release();}
        void Release(){
            if(auto* V=View.Get();V&&bViewLease)V->ComponentTags.Remove(LeaseTag());
            bViewLease=false;View.Reset();
        }
        static bool FinitePose(const FTransform& T){
            return !T.ContainsNaN()&&T.IsRotationNormalized();
        }
        static bool Valid(const FTransform& T){
            return FinitePose(T)&&T.GetScale3D().GetAbs().GetMin()>UE_SMALL_NUMBER;
        }
        bool Capture(USkeletalMeshComponent& S,const PWGv3RigPrepare02::FPrepared& P){
            auto* A=S.GetSkeletalMeshAsset();
            auto Fail=[&](const TCHAR* Why,int32 I=INDEX_NONE){
                UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP70_CAPTURE gap=%s index=%d source_registered=%d source_visible=%d visible_flag=%d bones=%d bodies=%d"),
                    Why,I,int32(S.IsRegistered()),int32(S.IsVisible()),int32(S.GetVisibleFlag()),Local.Num(),P.Bodies.Num());return false;};
            if(!A||!S.IsRegistered()||P.Bodies.Num()!=23||!S.GetOwner())return Fail(TEXT("SOURCE"));
            TArray<UPoseableMeshComponent*> Views;S.GetOwner()->GetComponents(Views);
            UPoseableMeshComponent* V=nullptr;
            for(auto* Item:Views){
                if(!IsValid(Item))return Fail(TEXT("VIEW_INVALID"));
                if(Item->GetFName()==FName(TEXT("Sirroh3DVisualMesh"))){
                    if(V)return Fail(TEXT("VIEW_DUPLICATE"));V=Item;
                }
            }
            if(!V||!V->IsRegistered()||V->GetOwner()!=S.GetOwner()||V->GetSkinnedAsset()!=A||
               V->GetCollisionEnabled()!=ECollisionEnabled::NoCollision||V->IsSimulatingPhysics()||
               V->ComponentHasTag(LeaseTag())||!V->IsVisible()||S.IsVisible()||
               !Valid(V->GetComponentTransform()))return Fail(TEXT("EXISTING_VIEW"));
            Source=&S;Asset=A;View=V;Local=V->BoneSpaceTransforms;
            const auto& Ref=A->GetRefSkeleton();
            if(Local.Num()!=Ref.GetNum()||Local.IsEmpty()||!Valid(S.GetComponentTransform()))return Fail(TEXT("LOCAL_COUNT_OR_COMPONENT"),Ref.GetNum());
            TArray<FTransform> CS;CS.SetNum(Local.Num());Slot.Init(INDEX_NONE,Local.Num());
            for(int32 I=0;I<Local.Num();++I){
                const int32 Parent=Ref.GetParentIndex(I);
                if(!FinitePose(Local[I])||(I==0?Parent!=INDEX_NONE:Parent<0||Parent>=I))return Fail(TEXT("LOCAL_POSE_OR_PARENT"),I);
                CS[I]=Parent==INDEX_NONE?Local[I]:Local[I]*CS[Parent];
                if(!FinitePose(CS[I]))return Fail(TEXT("COMPONENT_POSE"),I);
            }
            Bones.fill(INDEX_NONE);
            for(const auto& B:P.Bodies){
                const int32 I=B.AssetIndex,J=Ref.FindBoneIndex(B.Bone);
                if(I<0||I>=23||J<0||J>=Local.Num()||Bones[I]!=INDEX_NONE||Slot[J]!=INDEX_NONE||
                   !Valid(B.MassWorld))return Fail(TEXT("BODY_BINDING"),I);
                const int32 Parent=Ref.GetParentIndex(J);
                if(!Valid(CS[J])||(Parent!=INDEX_NONE&&!Valid(CS[Parent])))return Fail(TEXT("MAPPED_SCALE"),I);
                const FTransform W=CS[J]*V->GetComponentTransform();
                Relative[I]=W.GetRelativeTransform(FTransform(FQuat::Identity,B.MassWorld.GetTranslation()));
                if(!Valid(Relative[I]))return Fail(TEXT("BODY_OFFSET"),I);
                Bones[I]=J;Slot[J]=I;Depth[I]=B.MassWorld.GetTranslation().Y;
            }
            return std::all_of(Bones.begin(),Bones.end(),[](int32 I){return I>=0;});
        }
        bool Present(APWGv3DynamicPlayground& Owner,const d32::World& W,
                     const d32::p3::DesignedRigBoundary& Rig,uint64 Frame){
            auto* S=Source.Get();auto* A=Asset.Get();
            if(!IsInGameThread()||!S||!A||S->GetSkeletalMeshAsset()!=A||!S->IsRegistered()||
               S->GetWorld()!=Owner.GetWorld()||S->IsAnySimulatingPhysics()||!Rig.active())return false;
            if(LastFrame==Frame&&View.IsValid())return true;
            auto* V=View.Get();
            if(!V||V->GetOwner()!=S->GetOwner()||!V->IsRegistered()||!V->IsVisible()||
               S->IsVisible()||V->GetSkinnedAsset()!=A||V->IsSimulatingPhysics()||
               V->ComponentHasTag(LeaseTag())!=bViewLease||
               V->GetCollisionEnabled()!=ECollisionEnabled::NoCollision||V->BoneSpaceTransforms.Num()!=Local.Num())return false;
            const auto CT=S->GetComponentTransform();if(!Valid(CT))return false;
            V->SetWorldTransform(CT);
            const auto& Ref=A->GetRefSkeleton();const auto& K=Rig.bodies();
            TArray<FTransform> CS;CS.SetNum(Local.Num());
            TArray<FTransform> Next=Local;std::array<FTransform,23> Expected{};
            for(int32 I=0;I<23;++I){
                if(!W.bindingValid(K[I]))return false;
                const auto Q=W.pose(K[I]);
                if(!d32::finite(Q.p)||!FMath::IsFinite(Q.angle))return false;
                const FTransform Body(FQuat(FVector(0,-1,0),double(Q.angle)),FVector(Q.p.x,Depth[I],Q.p.z));
                Expected[I]=Relative[I]*Body;if(!Valid(Expected[I]))return false;
            }
            for(int32 I=0;I<Local.Num();++I){
                const int32 Parent=Ref.GetParentIndex(I),Body=Slot[I];
                if(Body!=INDEX_NONE){
                    if(Parent!=INDEX_NONE&&!Valid(CS[Parent]))return false;
                    const auto Target=Expected[Body].GetRelativeTransform(CT);
                    Next[I]=Parent==INDEX_NONE?Target:Target.GetRelativeTransform(CS[Parent]);
                }
                CS[I]=Parent==INDEX_NONE?Next[I]:Next[I]*CS[Parent];
                if(!FinitePose(Next[I])||!FinitePose(CS[I])||(Body!=INDEX_NONE&&!Valid(CS[I])))return false;
            }
            V->BoneSpaceTransforms=MoveTemp(Next);V->RefreshBoneTransforms(nullptr);
            double Error=0;int32 Count=0;
            for(int32 I=0;I<23;++I){
                const auto Actual=V->GetBoneTransform(Bones[I]);
                if(!Valid(Actual)||!Actual.GetRotation().Equals(Expected[I].GetRotation(),.001)||
                   !Actual.GetScale3D().Equals(Expected[I].GetScale3D(),.001))return false;
                Error=FMath::Max(Error,FVector::Dist(Actual.GetLocation(),Expected[I].GetLocation()));
                ++Count;
            }
            if(Error>.1)return false;
            if(!bViewLease){V->ComponentTags.AddUnique(LeaseTag());bViewLease=true;}
            if(!V->IsVisible()||S->IsVisible())return false;
            if(LastFrame==0||Frame/30!=LastFrame/30)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP70_POSE app=%llu bones=%d max_error_cm=%.9g source_visible=0 view_visible=1 view_collision=0"),
                (unsigned long long)Frame,Count,Error);
            LastFrame=Frame;return true;
        }
    };
    std::unique_ptr<FDesignedPose70> DesignedPose70;
    std::unique_ptr<FDesignedSPFence66> DesignedFence66;
    std::unique_ptr<FDesignedSPLease58> DesignedLease58;
    std::unique_ptr<FDesignedSPTerrain58> DesignedTerrain58;
    std::unique_ptr<d32::p3::DesignedRigBoundary> DesignedOwner58;
    // Native asset activation is conditional on reviewed shared hook/payload capability.
    // No unsafe post-BeginPlay switch. Default scoped fixture uses solver primitives.
    TWeakObjectPtr<AActor> Pendulum,Payload;
    d32::Key Rod{},Bob{},HingeA{},HingeB{},Anchor{};
    bool bNativeRequested=false;uint64_t PoseSequence=0;FVector RodScale=FVector::OneVector,PayloadScale=FVector::OneVector;
    ~FPWGv3DynamicWorld(){if(HPresentation)HPresentation->Shutdown();if(auto* A=Pendulum.Get();IsValid(A)&&A->HasAuthority())A->Destroy();if(auto* A=Payload.Get();IsValid(A)&&A->HasAuthority())A->Destroy();}
    d32::Key NewKey(){return {Epoch,Joint?Solver->highWater()+1:++NextId};}
    bool PrepareJoint(APWGv3DynamicPlayground& Owner,const APWGv3SandboxGameState& GS,int32 ActualNext=INDEX_NONE){
        namespace F=pwg::field;namespace J=pwg::j1;
        bJ3=APWGv3DynamicPlayground::J3Requested();bAttached=APWGv3DynamicPlayground::J3AttachedRequested();
        if(Joint||Solver||!Owner.HasAuthority()||
           (bJ3?(Owner.GetNetMode()!=NM_ListenServer||GS.PlayerArray.Num()!=2):(Owner.GetNetMode()!=NM_Standalone||GS.PlayerArray.Num()!=1))||GS.bPersistenceEnabled||
           !GS.bFixtureReady||GS.ReadyEpoch<0||FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32NativePendulum")))return false;
        auto Scaled=PWGv3J3UE::LocalScaledSide();
        if(!Scaled||(*Scaled&&(!bJ3||bAttached)))return false;
        int32 WorldId=0,Bottom=0,Thickness=0,Half=0;
        if(!FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1WorldId="),WorldId)||WorldId<=0||
           !FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1FloorBottom="),Bottom)||Bottom<=0||
           !FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1FloorThickness="),Thickness)||Thickness<=0||
           Bottom>=128||Thickness>=128||Bottom+Thickness>=128||
           !FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1RemovalHalfCells="),Half)||Half<6||Half>122||(bJ3&&Half*2*Thickness>512))return false;
        if(!Owner.GetRootComponent()){
            auto* Root=NewObject<USceneComponent>(&Owner,NAME_None,RF_Transient);
            if(!Root)return false;Owner.SetRootComponent(Root);Owner.AddInstanceComponent(Root);Root->RegisterComponent();
        }
        if(!Owner.GetRootComponent()->IsRegistered()||!Owner.GetActorLocation().IsNearlyZero(.01)||
           !Owner.GetActorQuat().IsIdentity()||!Owner.GetActorScale3D().Equals(FVector::OneVector))return false;
        const bool bStepCourse=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourse"));
        const bool bStepMP=PWGv3ContinuousStep::NetworkRequested();
        const bool bStepSP=PWGv3ContinuousStep::StandaloneRequested();
        if(bStepCourse&&(bAttached||GS.bPersistenceEnabled||
           !(bStepMP?bJ3&&*Scaled&&Owner.GetNetMode()==NM_ListenServer:
                     bStepSP&&!bJ3&&!*Scaled&&Owner.GetNetMode()==NM_Standalone)))return false;
        const bool bGP060Preview=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060GeneratedCourse"));
        const bool bGP060Fresh=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060FreshSlice"));
        const bool bGP060Wide=bGP060Fresh&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060WidePanorama"));
        const bool bGP060Joined=bGP060Wide&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060JoinedWindow"));
        const bool bGP060Rules=bGP060Fresh&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060GeneratedRegion"));
        const bool bGP060SafeEntrance=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060ValidateEntrance"));
        const bool bGP060Guided=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060Guided128"));
        const auto IntegratedSeed=PWGv3J3UE::LocalIntegratedTerrainSeed();
        if(!IntegratedSeed)return false;
        const bool bGP060Integrated=*IntegratedSeed!=0;
        if(bGP060Integrated&&(!bJ3||bAttached||!*Scaled||bGP060Fresh||bGP060Preview||
           Owner.GetNetMode()!=NM_ListenServer||PWGv3Visual::ShowcaseRequested()||
           APWGv3DynamicPlayground::TraversalNPProtocolRequested()!=9))return false;
        const bool bGP060EastOwners=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060EastOwners"));
        const bool bGP060CompleteBasin=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060CompleteBasin"));
        const bool bGP060Egress=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060GeneratedEgress"));
        if(bGP060Egress&&!bGP060CompleteBasin)return false;
        if((bGP060Rules&&bGP060Wide)||(bGP060SafeEntrance&&!bGP060Rules)||
           (bGP060Guided&&(!bGP060Rules||bGP060SafeEntrance))||
           ((bGP060EastOwners||bGP060CompleteBasin)&&(!bGP060Guided||!bGP060Fresh||bGP060Integrated||bJ3||
             Owner.GetNetMode()!=NM_Standalone))||(bGP060EastOwners&&bGP060CompleteBasin))return false;
        if(bGP060Preview||bGP060Fresh){
#if UE_BUILD_DEVELOPMENT
            if((bGP060Preview&&bGP060Fresh)||
               (bGP060Fresh&&!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP031Style")))||
               !bStepCourse||!bStepSP||bStepMP||bJ3||
               !FParse::Param(FCommandLine::Get(),TEXT("SirrohDeveloperNoSave"))||
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3Persistence"))||
               FString(FCommandLine::Get()).Contains(TEXT("PWGv3GP031F5")))return false;
#else
            return false;
#endif
        }
        if(!FJ2ViewportProbe::PrepareScene(Owner,bStepCourse&&!bStepMP))return false;
        Epoch=uint64_t(GS.ReadyEpoch)+1;
        F::Config C;C.world=uint64_t(WorldId);C.generatorVersion=1;C.generatorHash=0x4a314632;C.seed=uint64_t(uint32(GS.EffectiveSeed));
        int32 RulesSide=128,RecipeSeed=0;
        if(bGP060Rules){
            // Vary only the material recipe in the Developer no-save fixture.
            // The sandbox session's seed, observation and writer contract stay unchanged.
            (void)FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP060RulesSide="),RulesSide);
            if((RulesSide!=128&&RulesSide!=256)||(bGP060Guided&&RulesSide!=128))return false;
            if(FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP060RecipeSeed="),RecipeSeed)){
                if(RecipeSeed<=0)return false;
                C.seed=uint64_t(RecipeSeed);
            }
        }
        if(bGP060Integrated)C.seed=*IntegratedSeed;
        auto Selected=PWGv3J3UE::SelectFixture(C,bGP060Fresh?uint16_t(RulesSide):*Scaled);if(!Selected)return false;
        if(bGP060Fresh)C.generatorHash=bGP060Guided?pwg::gp060::GuidedWorldHash:bGP060Rules?pwg::gp060::RuleGeneratedHash:
            bGP060Wide?pwg::gp060::FreshWideGeneratorHash:pwg::gp060::FreshFixtureGeneratorHash;
        if(bGP060Rules)C.generatorVersion=2;
        if(bGP060Wide){
            Selected=F::a2::ActiveSet::create(C,bGP060Joined?
                std::vector<F::Key>{{-1,0},{0,0},{1,0},{2,0}}:
                std::vector<F::Key>{{-2,0},{-1,0},{0,0},{1,0}},512);
            if(!Selected)return false;
        }
        auto Registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        if(!Registry)return false;
        std::optional<pwg::gp060::BoundedGeometryCandidate> GuidedTerrain;
        if(bGP060Guided||bGP060Integrated){
            namespace G=pwg::gp060;
            int reason=10;
            auto source=G::prepareGuidedTerrainSource(C,Registry,*Selected,Epoch,1,&reason,bGP060EastOwners,bGP060CompleteBasin,bGP060Egress);
            if(!source){
                UE_LOG(LogGP020C,Warning,TEXT("GP060_TERRAIN_SOURCE_REJECTED seed=%llu role=host paired=%d reason=%d"),
                    (unsigned long long)C.seed,int32(bGP060Integrated),reason);
                return false;
            }
            C=source->config;Selected=source->active;
            if(source->egress)UE_LOG(LogGP020C,Display,TEXT("GP060_GENERATED_EGRESS_CERTIFIED seed=%llu up=%d down=%d span=%d runs=%u"),
                (unsigned long long)C.seed,source->egress->up,source->egress->down,source->egress->span,unsigned(source->terrain.contourRuns));
            UE_LOG(LogGP020C,Display,TEXT("GP060_GUIDED_WORLD seed=%llu built=1 field=%016llx entry_choice=%d lift_cells=%d published=1 owners=%u runs=%u reason=0"),
                (unsigned long long)C.seed,(unsigned long long)source->window.fingerprint,
                int32(source->window.entryChoice),source->lift,unsigned(Selected->owners().size()),unsigned(source->terrain.contourRuns));
            if(bGP060Guided&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060Panorama"))&&
               !PrepareGuidedPanorama(Owner,source->window,source->lift))return false;
            GuidedTerrain=std::move(source->terrain);
        }
        J1Active=*Selected;J1Scale=uint16_t(10/C.cellCmNumerator);
        Bottom*=J1Scale;Thickness*=J1Scale;Half*=J1Scale;
        const bool R3Requested=FString(FCommandLine::Get()).Contains(TEXT("PWGv3GP050R3Dormant="));
        if(APWGv3DynamicPlayground::R3PairRequested()&&!R3Requested)return false;
        if(R3Requested){
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
            FString Value,Role;
            if(ActualNext<0||!bJ3||bAttached||!*Scaled||!APWGv3DynamicPlayground::GP050ProductRequested()||
               APWGv3DynamicPlayground::TraversalNPProtocolRequested()!=9||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))||
               !FParse::Value(FCommandLine::Get(),TEXT("PWGv3Role="),Role)||Role!=TEXT("host")||
               !FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP050R3Dormant="),Value,false))return false;
            FGuid SessionGuid;
            if(!FGuid::Parse(GS.SessionId,SessionGuid)||!SessionGuid.IsValid())return false;
            R3Spec=pwg::gp050::fresh::R3StartupSpec::parse(TCHAR_TO_UTF8(*Value),*Registry);
            if(!R3Spec)return false;
            const int32 Lead=APWGv3DynamicPlayground::R3PairRequested()?pwg::gp050::fresh::R3StartupSpec::PairLead:pwg::gp050::fresh::R3StartupSpec::Lead;
            R3Map=R3Spec->map(pwg::gp050::ExactIdentity(TCHAR_TO_UTF8(*GS.SessionId)),ActualNext,Lead);
            if(!R3Map)return false;
            R3FixtureEpoch=GS.ReadyEpoch;
            Epoch=R3Spec->fieldEpoch; // generation/anchor uses preserved field epoch only
            R3Deadline=FPlatformTime::Seconds()+double(Lead)/60.+5.;
#else
            return false;
#endif
        }
        d32::terrain::j3::AttachedFixtureSpec Spec;Spec.floorBottom=uint16_t(Bottom);Spec.floorThickness=uint16_t(Thickness);
        const bool Showcase=PWGv3Visual::ShowcaseRequested();
        if(Showcase&&(!PWGv3Visual::ShowcaseScope()||!F::visual::showcase::admitted(C,J1Active)))return false;
        if(Showcase)C.generatorHash=F::visual::ShowcaseGeneratorHash;
        UE_LOG(LogGP020C,Display,TEXT("GP031_SCENE_SELECTED role=host showcase=%d side=%u"),int32(Showcase),unsigned(C.side));
        auto Chunks=bGP060Integrated?std::move(GuidedTerrain->cells):
            Showcase?F::visual::showcase::chunks(C,*Registry,Epoch,J1Active,uint16_t(Bottom),uint16_t(Thickness),uint16_t(Half)):
            (bAttached?d32::terrain::j3::authoredAttachedChunks(C,*Registry,Epoch,Spec):
             F::a2::j1prep::fixture(C,*Registry,Epoch,uint16_t(Bottom),uint16_t(Thickness),7,42,J1Active));
        if(Chunks.size()!=J1Active.resident().size())return false;
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BeamWalkOn"))){
            if(!bJ3||bAttached||!*Scaled||!Showcase||APWGv3DynamicPlayground::TraversalNPProtocolRequested()!=10||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040AuthoredBeam"))||
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture")))return false;
            using namespace pwg::field::traversal32::authored;
            const auto Lane=AuthoredBeamLane(C.world,Epoch,true);
            if(!Lane||!PrepareBeamWalkOnField(C,*Registry,Epoch,Chunks,*Lane))return false;
            UE_LOG(LogGP020C,Display,TEXT("GP040_BEAM_WALKON_FIELD beam=(300,400) gap=(290,410) floor=30 gap_bottom=-140 profile=%u"),unsigned(C.side));
        }
        // Opt-in non-attached MP mutation fixture only. The removed upper
        // strip is still canonical field terrain. An independent retained
        // lower row catches the actual falling capsule, without changing
        // movement gates, bounds, solver, replication or pixel acceptance.
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3INTTerrainCatchPilot"))){
            if(!bJ3||bAttached||Bottom!=2*J1Scale||Thickness!=J1Scale||Half!=12*J1Scale||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox")))return false;
            for(int32 X=-2;X<=1;++X){
                const F::Key K{X,0};auto It=Chunks.find(K);
                if(It==Chunks.end()||!It->second)return false;
                const auto& Old=*It->second;
                std::vector<F::MaterialId> Cells(size_t(C.side)*C.side);
                for(uint16_t Z=0;Z<C.side;++Z)for(uint16_t I=0;I<C.side;++I)
                    Cells[size_t(Z)*C.side+I]=Old.at(I,Z);
                for(uint16_t Z=0;Z<J1Scale;++Z)for(uint16_t I=0;I<C.side;++I){
                    if(Cells[size_t(Z)*C.side+I]!=0||Cells[size_t(Z+J1Scale)*C.side+I]!=0)return false;
                    Cells[size_t(Z)*C.side+I]=X<0?7:42;
                }
                auto Next=F::Chunk::create(Old.stamp(),C.side,std::move(Cells),*Registry);
                if(!Next)return false;It->second=std::move(Next);
            }
            UE_LOG(LogGP020C,Display,TEXT("INT_TERRAIN_CATCH_AUTHORED world=%d bottom_cm=0 top_cm=10 upper_top_cm=30 half_gap_cm=120"),WorldId);
        }
        // A separate harness-only canonical fixture, not a gameplay teleport.
        // Existing showcase has no reachable elevated corner from its initial
        // floor: after F10 the pawns land ~6m below the strip. Add one real
        // grippable column in the normal initial scene, retaining all legacy
        // baseline spawn/terrain and the original AST movement/physics.
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"))){
            if(!bJ3||bAttached||!Showcase||!*Scaled||
               !APWGv3DynamicPlayground::TraversalNPRequested()||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchIngress"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox")))return false;
            const bool AP=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixtureAP"));
            const bool Shallow=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixtureShallow"));
            if(Shallow&&!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundMotor")))return false;
            const bool Wide=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HangUp"));
            if(Wide&&Shallow)return false;
            const bool Vault11=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault11"));
            const bool Vault6=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault6"));
            const bool VaultRun=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VaultRun"));
            const bool Vault5=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault5"));
            const bool Vault5Fixture=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault5Fixture"));
            if(Vault5!=Vault5Fixture)return false;
            const bool VerticalFixture=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VerticalRunFixture"));
            const bool VerticalNearFixture=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VerticalNearFixture"));
            if(VerticalNearFixture&&!VerticalFixture)return false;
            const bool HostVaultFixture=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HostVaultFixture"));
            if(HostVaultFixture&&(!VaultRun||AP))return false;
            const bool ThinVaultFixture=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040ThinVaultFixture"));
            if(ThinVaultFixture&&!VaultRun)return false;
            // Restore the historical CP508/516/517 actual geometry only
            // in a dedicated harness case. It exercises the now-proved
            // connected source-material seam without altering any owner,
            // selector, default fixture, or real level.
            const bool HostVaultSeamFixture=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HostVaultSeamFixture"));
            if(HostVaultSeamFixture&&(!HostVaultFixture||ThinVaultFixture))return false;
            if(int(Vault11)+int(Vault6)+int(VaultRun)+int(Vault5)+int(VerticalFixture)>1)return false;
            if(VerticalFixture&&(Wide||Shallow||
                !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VerticalRun"))||
                !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundMotor"))||
                !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundWitness"))||
                !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchMotor"))||
                !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchPresentation"))))return false;
            const bool Vault=Vault11||Vault6||VaultRun||Vault5;
            if(Vault&&(Wide||Shallow||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundMotor"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundWitness"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchMotor"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchPresentation"))))return false;
            const int Width=(Vault6||ThinVaultFixture)?20:Wide?120:(Shallow||Vault)?50:80;
            const int FixtureTop=Vault?120:240;
            // CP517: the original host selector succeeded, but predicted
            // entry crossed the x0 source-material seam. In this explicit
            // isolated fixture place the obstacle at [-90,-40], preserving
            // the whole existing source margin and negative run-out.
            // The narrow moving-hurdle rows use the same proven front
            // face (+40 AP / -40 host), not a different run-up or source
            // support. Only the obstacle width changes.
            const int Left=ThinVaultFixture?(AP?40:-40-Width):
                HostVaultSeamFixture?-170:HostVaultFixture?-90:VaultRun?(AP?40:-90):(AP?210:-210-Width),Right=Left+Width;
            // Canonical static ledge with air at authored foot probe.
            // Test-only geometry, never force a chooser style.
const bool Free=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixtureFree"));
            const bool Hop=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Hop"));
            const bool FarHop=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FarHop"));
            if((Hop&&(Free||Shallow||Vault))||(Vault&&Free)||(FarHop&&(!Hop||!Wide)))return false;
            const int HopTop=FarHop?370:340;
            const int FixtureBottom=Free?180:VaultRun?50:30;
            const bool BackFixture=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BackHopFixture"));
            if(BackFixture){
                // Explicit isolated CP230 canonical source and destination
                // columns, translated for the actual host/AP reset spawns.
                // Neither a target nor an action/pose is injected.
                if(Wide||Free||Hop||Shallow||Vault||VerticalFixture||
                    !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BackHop"))||
                    !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchMotor"))||
                    !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchPresentation"))||
                    !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NativeAstInput"))||
                    Bottom!=2*J1Scale||Thickness!=J1Scale||Half!=12*J1Scale)return false;
                const auto Layout=F::backhopfixture::select(AP);
                for(auto& [Key,Old]:Chunks){
                    if(!Old)return false;
                    std::vector<F::MaterialId> Cells(size_t(C.side)*C.side);
                    const int Cell=C.cellCmNumerator;
                    for(uint16_t Z=0;Z<C.side;++Z)for(uint16_t X=0;X<C.side;++X){
                        const int Wx=int(Key.x)*1280+int(X)*Cell,Wz=int(Key.z)*1280+int(Z)*Cell;
                        Cells[size_t(Z)*C.side+X]=F::MaterialId(Layout.material(Wx,Wz));
                    }
                    auto New=F::Chunk::create(Old->stamp(),C.side,std::move(Cells),*Registry);
                    if(!New)return false;Old=std::move(New);
                }
                UE_LOG(LogGP020C,Display,TEXT("GP040_BACKHOP_FIXTURE center=%d source_left=%d source_right=%d target_left=%d target_right=%d top=240 ap=%d"),
                    Layout.center,Layout.sourceLeft(),Layout.sourceRight(),Layout.center-300,Layout.center+300,int32(AP));
            }else if(Vault5Fixture){
                // Actual canonical MP terrain, translated from the CP666 contour.
                // Keep all ordinary admission, chooser, ACK and motor gates intact.
                if(GS.bPersistenceEnabled||Bottom!=2*J1Scale||Thickness!=J1Scale||Half!=12*J1Scale)return false;
                const auto Layout=F::vault5fixture::select(AP);
                const int Cell=C.cellCmNumerator;
                if(!F::vault5fixture::contour(Layout,Cell))return false;
                for(auto& [Key,Old]:Chunks){
                    if(!Old)return false;
                    std::vector<F::MaterialId> Cells(size_t(C.side)*C.side);
                    for(uint16_t Z=0;Z<C.side;++Z)for(uint16_t X=0;X<C.side;++X){
                        const int Wx=int(Key.x)*1280+int(X)*Cell,Wz=int(Key.z)*1280+int(Z)*Cell;
                        Cells[size_t(Z)*C.side+X]=F::MaterialId(Layout.material(Wx,Wz,Cell));
                    }
                    auto New=F::Chunk::create(Old->stamp(),C.side,std::move(Cells),*Registry);
                    if(!New)return false;Old=std::move(New);
                }
                UE_LOG(LogGP020C,Display,TEXT("GP040_VAULT5_FIXTURE front=%d rear=%d top=120 approach=30 rear_floor=-80 recess=20 pit_end=%d ap=%d"),
                    Layout.front,Layout.rear(),Layout.front+Layout.inward*Layout.pitEnd,int32(AP));
            }else if(VerticalFixture){
                // Explicit harness-only translation of CP482 native Far
                // Success fixture (actual canonical contour, no target
                // or action injection). Independent live ingress must
                // still choose the original wall/ledge and prove it.
                if(Hop||Bottom!=2*J1Scale||Thickness!=J1Scale||Half!=12*J1Scale)return false;
                const int Mid=AP?310:-310,WallLeft=Mid-100,WallRight=Mid+100;
                // At the original 260cm top the normal ledge query won at
                // actual authority gap310.595. Raise only the explicit test
                // top by one 10cm cell; the authored successor trace still
                // has to find the real contour (no query/owner change).
                // Near85 successor trace from CP304 is centered at Z266.37;
                // top290 is beyond the ordinary ground capsule (Z285.99),
                // yet inside the authored successor +/-35cm trace. This is
                // an actual contour, not a bypass of either query.
                const int Upper=VerticalNearFixture?290:270,Base=Free?Upper-100:Upper,Inset=Free&&!VerticalNearFixture?20:0;
                for(auto& [Key,Old]:Chunks){
                    if(!Old)return false;
                    std::vector<F::MaterialId> Cells(size_t(C.side)*C.side);
                    const int Cell=C.cellCmNumerator;
                    for(uint16_t Z=0;Z<C.side;++Z)for(uint16_t X=0;X<C.side;++X){
                        const int Wx=int(Key.x)*1280+int(X)*Cell,Wz=int(Key.z)*1280+int(Z)*Cell;
                        const bool Wall=Wx>=WallLeft&&Wx<WallRight&&Wz>=30&&Wz<Base;
                        const bool Lip=Free&&Wx>=WallLeft+Inset&&Wx<WallRight-Inset&&Wz>=Upper-30&&Wz<Upper;
                        Cells[size_t(Z)*C.side+X]=Wz<30?(Key.x<0?7:42):((Wall||Lip)?7:0);
                    }
                    auto New=F::Chunk::create(Old->stamp(),C.side,std::move(Cells),*Registry);
                    if(!New)return false;Old=std::move(New);
                }
                UE_LOG(LogGP020C,Display,TEXT("GP040_VERTICAL_RUN_FIXTURE left=%d right=%d upper=%d base=%d free=%d"),WallLeft,WallRight,Upper,Base,int32(Free));
            }else if(VaultRun){
                // Same CP193 canonical suspended obstacle and long floor.
                // Explicit isolated harness fixture, no live world mutation.
                if(Bottom!=2*J1Scale||Thickness!=J1Scale||Half!=12*J1Scale)return false;
                for(auto& [Key,Old]:Chunks){
                    if(!Old)return false;
                    std::vector<F::MaterialId> Cells(size_t(C.side)*C.side);
                    const int Cell=C.cellCmNumerator;
                    for(uint16_t Z=0;Z<C.side;++Z)for(uint16_t X=0;X<C.side;++X){
                        const int Wx=int(Key.x)*1280+int(X)*Cell,Wz=int(Key.z)*1280+int(Z)*Cell;
                        Cells[size_t(Z)*C.side+X]=Wz<30?(Key.x<0?7:42):((Wx>=Left&&Wx<Right&&Wz>=50&&Wz<120)?7:0);
                    }
                    auto New=F::Chunk::create(Old->stamp(),C.side,std::move(Cells),*Registry);
                    if(!New)return false;Old=std::move(New);
                }
                UE_LOG(LogGP020C,Display,TEXT("GP040_VAULTRUN_FIXTURE left=%d right=%d floor=30 gap=20"),Left,Right);
            }else{
            const F::Key K{AP?0:-1,0};auto It=Chunks.find(K);
            if(It==Chunks.end()||!It->second)return false;
            const auto& Old=*It->second;
            std::vector<F::MaterialId> Cells(size_t(C.side)*C.side);
            const int Cell=C.cellCmNumerator;
            for(uint16_t Z=0;Z<C.side;++Z)for(uint16_t X=0;X<C.side;++X){
                const int Wx=int(K.x)*1280+int(X)*Cell,Wz=int(Z)*Cell;
                auto M=Old.at(X,Z);
                if(Wx>=Left&&Wx<Right&&((Wz>=FixtureBottom&&Wz<FixtureTop)||(Hop&&Wz>=250&&Wz<HopTop))){
                    if(M!=0)return false;M=7;
                }
                Cells[size_t(Z)*C.side+X]=M;
            }
            auto Next=F::Chunk::create(Old.stamp(),C.side,std::move(Cells),*Registry);
            if(!Next)return false;It->second=std::move(Next);
            UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_FIXTURE column_left=%d right=%d top=%d ap=%d bottom=%d free=%d hop_top=%d"),Left,Right,FixtureTop,int32(AP),FixtureBottom,int32(Free),Hop?HopTop:0);
            }
        }
        // C19 comparison only: real canonical terrain, same bounds/spawn,
        // never change the normal fixture or an admitted session.
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040WorldDenseFixture"))){
            if(!bJ3||bAttached||!*Scaled||!Showcase||GS.bPersistenceEnabled||
               !APWGv3DynamicPlayground::TraversalNPRequested()||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040AuthoredPOI"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NP10NativeTest"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040WorldMetrics"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))||
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"))||
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3INTTerrainCatchPilot"))||
               FString(FCommandLine::Get()).Contains(TEXT("PWGv3GP031F5Root=")))return false;
            auto Dense=F::visual::showcase::denseWorldFixture(C,*Registry,Epoch,J1Active,Chunks);
            if(!Dense)return false;
            Chunks=std::move(*Dense);
            UE_LOG(LogGP020C,Display,TEXT("GP040_WORLD_DENSITY_FIXTURE role=host side=%u islands=36 island_cm=20"),unsigned(C.side));
        }
        // Dedicated standalone course, not a restored or networked world.
        // Keep the ordinary canonical field owner, contour build and physics admission.
        if(bStepCourse){
            using namespace pwg::gp050::stepcourse;
            if(!(bStepSP||bStepMP)||Showcase||GS.bPersistenceEnabled||
               (C.side!=128&&C.side!=256)||C.cellCmDenominator!=1||
               Bottom!=2*J1Scale||Thickness!=J1Scale||Half!=12*J1Scale||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox")))return false;
            if(bGP060Fresh){
                namespace G=pwg::gp060;
                const int32_t biomeCenter=bGP060Rules?180:200;
                const uint16_t blend=bGP060Rules?90:40,amplitude=bGP060Rules?120:360;
                const auto relief=G::BiomeConfig::create({1,11,12,100,{7}},
                    {2,21,22,400,{42}},1,biomeCenter,blend,amplitude);
                // Keep the existing sandbox spawn at x=-400 without a teleport.
                // Anchor one sample; retain all the generated slopes elsewhere.
                const auto atSpawn=relief?G::baseSurface(C,*relief,-1,1760):std::nullopt;
                if(!atSpawn)return false;
                const int16_t offset=int16_t(20-(atSpawn->chunkZ*int64_t(G::BiomeSpanQ)+atSpawn->zQ));
                const auto biome=G::BiomeConfig::create({1,11,12,100,{7}},
                    {2,21,22,400,{42}},1,biomeCenter,blend,amplitude,offset);
                const G::GeometryFixtureInput rules{{{1,1,200,300,42},11,12,13,650,
                    G::CaveSurfaceBoundary{0,int64_t(C.seed%2)-1},true},7,42,Epoch,1,180,615,false,false};
                const G::GeometryFixtureInput prototype{{{1,2,200,300,42},11,12,13,900,
                    G::CaveSurfaceBoundary{0,0}},7,42,Epoch,1,96,0,!bGP060Wide,bGP060Wide};
                auto input=bGP060Rules?rules:prototype;
                if(bGP060SafeEntrance){
                    const pwg::traversal::CapsuleProfile standingProfile{1,30.,86.,0.};
                    const auto entry=biome?G::chooseGeneratedEntrance(C,Registry,*biome,input,standingProfile,J1Active.owners(),J1Active.maxRuns()):std::nullopt;
                    if(!entry){
                        UE_LOG(LogGP020C,Warning,TEXT("GP060_ENTRANCE_REJECTED seed=%llu checked_profiles=2"),(unsigned long long)C.seed);
                        return false;
                    }
                    input.regions.entryChoice=entry->variant;
                    const auto arrival=RulesSide==128?entry->coarse:entry->fine;
                    UE_LOG(LogGP020C,Display,TEXT("GP060_ENTRANCE_SELECTED seed=%llu variant=%u profile=%u arrival_x_local=%.2f arrival_z=%.2f"),
                        (unsigned long long)C.seed,unsigned(entry->variant),unsigned(C.side),arrival.capsuleCenter.x,arrival.capsuleCenter.z);
                }
                std::optional<G::BoundedGeometryCandidate> terrain;
                if(bGP060Guided)terrain=std::move(GuidedTerrain);
                else if(biome)terrain=G::prepareBoundedGeometry(C,Registry,*biome,input,J1Active);
                if(!terrain)return false;
                UE_LOG(LogGP020C,Display,TEXT("GP060_FRESH_TERRAIN_READY seed=%llu side=%u chunks=%llu runs=%llu chamber_q=%u no_save=1"),
                    (unsigned long long)C.seed,unsigned(C.side),(unsigned long long)terrain->cells.size(),
                    (unsigned long long)terrain->contourRuns,unsigned(terrain->chamberRadiusQ));
                if(bGP060Wide)UE_LOG(LogGP020C,Display,TEXT("GP060_WIDE_READY width_cm=5120 owners=4 no_save=1"));
                if(bGP060Joined)UE_LOG(LogGP020C,Display,TEXT("GP060_JOINED_WINDOW seam_x=2560 home_region=0 next_region=1"));
                if(bGP060Rules&&!bGP060Guided){
                    const auto west=G::planBiomeRegion(C,*biome,input.regions,{-1,-1});
                    const auto east=G::planBiomeRegion(C,*biome,input.regions,{0,-1});
                    if(!west||!east)return false;
                    UE_LOG(LogGP020C,Display,TEXT("GP060_PROCEDURAL_TERRAIN rooms_w=%llu rooms_e=%llu links_w=%llu links_e=%llu seed=%llu sandbox_seed=%u structure_w=%d structure_e=%d"),
                        (unsigned long long)west->chambers.size(),(unsigned long long)east->chambers.size(),
                        (unsigned long long)west->routes.size(),(unsigned long long)east->routes.size(),(unsigned long long)C.seed,
                        uint32(GS.EffectiveSeed),int32(west->structure),int32(east->structure));
                }
                Chunks=std::move(terrain->cells);
            }else if(!pwg::gp050::stepcourse::Prepare(C,*Registry,Chunks))return false;
            if(bGP060Preview){
                if(!pwg::gp060::addGeneratedCourse(C,*Registry,Epoch,J1Active,Chunks,uint16_t(Bottom),uint16_t(Thickness),uint16_t(Half)))return false;
                UE_LOG(LogGP020C,Display,TEXT("GP060_GENERATED_COURSE_READY seed=%llu side=%u fixture=1 no_save=1"),
                    (unsigned long long)C.seed,unsigned(C.side));
            }
            if(bStepMP&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourseMutation"))){
                if(!pwg::gp050::stepcourse::PrepareMutationLanding(C,*Registry,Chunks))return false;
                UE_LOG(LogGP020C,Display,TEXT("GP050_STEP_MUTATION_LANDING_READY width_cm=480 top_cm=10"));
            }
            if(!bGP060Fresh)UE_LOG(LogGP020C,Display,TEXT("GP050_STEP_COURSE_READY side=%u cell_cm=%u floor=30 plateaus=10,20,30,40 dense=600..1040 mp=%d"),unsigned(C.side),unsigned(C.cellCmNumerator),int32(bStepMP));
        }
        auto Field=F::a2::J1FieldOwner::create(C,Registry,std::move(Chunks),Epoch,PWGv3J1UE::CreateDispatcher(),false,{},10000,J1Active);
        auto Renderer=PWGv3J1UE::CreateRenderer(Owner,J1Active);
        if(!Field||!Renderer)return false;
        auto Initial=Field->diagnosticRoot();
        // Fresh host-only isolated durable pilot. Cold recovery is NOT
        // automatically admitted: actual NP frame/initial-pair composition
        // has a different lifetime than the terrain-only replay harness.
        const bool F5Requested=FString(FCommandLine::Get()).Contains(TEXT("PWGv3GP031F5Root="));
        const bool ColdRequested=FString(FCommandLine::Get()).Contains(TEXT("PWGv3GP031F5Replay="));
        bF5ColdResume=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP031F5Resume"));
        const bool ProductRequested=APWGv3DynamicPlayground::GP050ProductRequested();
        const bool bR4RestoreRequested=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050R4Restore"));
        if(bR4RestoreRequested&&(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050R4"))||
           R3Spec||ColdRequested||bF5ColdResume||!Showcase||ActualNext<0))return false;
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050R4"))&&(!F5Requested||!ProductRequested))return false;
        if(ProductRequested&&(!F5Requested||bF5ColdResume||!APWGv3DynamicPlayground::TraversalNPRequested()||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050Tool"))))return false;
        if(R3Spec&&(!R3Map||!F5Requested||ColdRequested||bF5ColdResume||!Showcase||!ProductRequested))return false;
        // R2 only: clean archived terrain replay with no live NP admission.
        // R3 fresh session mapping and Developer auth remain separate.
        if(ProductRequested&&ColdRequested&&(APWGv3DynamicPlayground::TraversalNPProtocolRequested()!=9||
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3DeveloperAdmission"))))return false;
        if((ColdRequested&&!F5Requested)||(bF5ColdResume&&!ColdRequested))return false;
        if(bStepCourse&&(F5Requested||ColdRequested||ProductRequested))return false;
        if(F5Requested){
            FString Root;
            auto* GM=Owner.GetWorld()?Owner.GetWorld()->GetAuthGameMode():nullptr;
            if(!GM||!bJ3||bAttached||!*Scaled||
               (!Showcase&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP031Style"))&&!bGP060Integrated)||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))||
               !FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP031F5Root="),Root)||Root.IsEmpty())return false;
            namespace Q=F::a2::f5;
            F::a2::j3wire::Identity Identity{C,Registry,Epoch,R3Spec?R3Spec->archivedEpoch:Epoch,{{0,0},1,2},J1Active,ProductRequested};
            std::shared_ptr<const Q::DomainBoundaryPolicy> Transition;
            if(R3Spec){
                Transition=R3Spec->plan(Identity,*R3Map);
                if(!Transition)return false;
                R3ArchiveIdentity=Identity;
            }
            TSharedPtr<Q::IRotationTrustSupervisor> RotationSupervisor;
            if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050R4"))){
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
                auto* Sandbox=Cast<APWGv3SandboxGameMode>(GM);
                if(!Sandbox||!ProductRequested||R3Spec||ColdRequested||bF5ColdResume||
                   APWGv3DynamicPlayground::TraversalNPProtocolRequested()!=9||
                   !FParse::Param(FCommandLine::Get(),TEXT("PWGv3DeveloperAdmission"))){
                    UE_LOG(LogGP020C,Error,TEXT("GP050_R4_OPEN_DENIED reason=independent_supervisor_or_scope"));
                    return false;
                }
                // Explicit isolated R4 opt-in, exact server C++ ingress.
                // No local file provider or fallback when the independent
                // authenticated authority is absent.
                (void)Sandbox->BindR4Supervisor(MakeShared<Q::supervisorwin::PipeRotationTrustSupervisor>());
                if(!(RotationSupervisor=Sandbox->TakeR4Supervisor())){
                    UE_LOG(LogGP020C,Error,TEXT("GP050_R4_OPEN_DENIED reason=independent_supervisor_or_scope"));
                    return false;
                }
#else
                return false;
#endif
            }
            if(bR4RestoreRequested)R4RestoreIdentity=Identity;
            F5=Q::FNativeTerrainDurability::Open(*GM,true,Q::fs::path(*Root),std::move(Identity),Initial,
                uint64_t(d32::terrain::f5start::Lead),std::move(Transition),std::move(RotationSupervisor));
            if(!F5)return false;
            if(bR4RestoreRequested){
                const auto* Trust=F5->RotationTrustObserved();
                if(!Trust||!Trust->pins.active||Trust->pins.prepared)return false;
                R4RestoreHead=Trust->pins.active->head;
                if(!F5->QueueCompactedOpen(*R4RestoreHead))return false;
                bR4OpenPending=true;R4RestoreDeadline=FPlatformTime::Seconds()+120.;
                UE_LOG(LogGP020C,Display,TEXT("GP050_R4_OPEN_QUEUED tx=%llu generation=%llu"),
                    (unsigned long long)R4RestoreHead->tx,(unsigned long long)Trust->generation);
            }else if(R3Spec){
                if(!F5->QueueCheckpoint(R3Spec->head))return false;
                bR3OpenPending=true;Epoch=R3Map->domain().epoch; // independent fresh domain
                UE_LOG(LogGP020C,Display,TEXT("GP050_R3_OPEN_QUEUED field_epoch=%llu archived_epoch=%llu fresh_epoch=%llu tx=%llu field_tick=%llu domain_base=%llu native_now=%d native_base=%d"),
                    (unsigned long long)R3Spec->fieldEpoch,(unsigned long long)R3Spec->archivedEpoch,(unsigned long long)Epoch,
                    (unsigned long long)R3Spec->head.tx,(unsigned long long)R3Spec->archivedTick,
                    (unsigned long long)R3Map->domainBase(),ActualNext,R3Map->nativeBase());
            }else if(ColdRequested){
                FString Value,Role;
                if(!Showcase||!FParse::Value(FCommandLine::Get(),TEXT("PWGv3Role="),Role)||Role!=TEXT("host")||
                   !FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP031F5Replay="),Value,false)){
                    UE_LOG(LogGP020C,Error,TEXT("GP031_F5_OPEN_DENIED reason=cold_scope_or_argument"));
                    return false;
                }
                // Windows UE startup normalizes quotes around non-whitespace
                // arguments; default FParse::Value stops at commas.
                F5Cold=ProductRequested?Q::FColdReplaySpec::ParseProduct(Value,*Registry):Q::FColdReplaySpec::Parse(Value);
                if(!F5Cold){
                    UE_LOG(LogGP020C,Error,TEXT("GP031_F5_OPEN_DENIED reason=cold_receipt_syntax"));
                    return false;
                }
                if(!F5->QueueColdReplay(Initial,*F5Cold)){
                    UE_LOG(LogGP020C,Error,TEXT("GP031_F5_OPEN_DENIED reason=cold_worker_queue"));
                    return false;
                }
                bF5ColdOpenPending=true;F5ColdDeadline=FPlatformTime::Seconds()+120.;
                UE_LOG(LogGP020C,Display,TEXT("GP031_F5_REPLAY_QUEUED role=host side=%u head=%llu"),unsigned(C.side),(unsigned long long)F5Cold->head.tx);
            }else{
                if(F5->StartNew(Initial)!=Q::Status::Ok){
                    UE_LOG(LogGP020C,Error,TEXT("GP031_F5_OPEN_DENIED reason=scope_or_nonempty"));
                    return false;
                }
                UE_LOG(LogGP020C,Display,TEXT("GP031_F5_OPEN role=host side=%u fresh=1 async=1 lead_ticks=%d"),unsigned(C.side),d32::terrain::f5start::Lead);
            }
        }
        Joint=std::make_unique<d32::terrain::JointRuntime>(std::move(Field),std::move(Renderer),Initial,
            [Active=J1Active](const J::ContentView& V){return d32::terrain::digest::validateContent(V,Active);},PWGv3J3UE::FixtureLimits(J1Active),J1Active,F5.get(),F5Cold?F5Cold->budget:3600,bStepCourse&&!bStepMP&&!bGP060Fresh);
        J1FloorBottom=uint16_t(Bottom);J1FloorThickness=uint16_t(Thickness);J1RemovalHalf=uint16_t(Half);
        J2Viewport=std::make_unique<FJ2ViewportProbe>(Owner,J1FloorBottom,J1FloorThickness,J1RemovalHalf,bStepCourse&&!bStepMP);
        if(bStepCourse&&!bStepMP&&!bGP060Fresh){UE_LOG(LogGP020C,Display,TEXT("GP050_STEP_COURSE_DISPLAY async=1 warm_draws=4 initial_timeout_s=60 pixel_gate=retained"));}
        return bR4OpenPending||bR3OpenPending||bF5ColdOpenPending||Joint->begin(Epoch,Epoch,{{0,0},1,bGP060Wide?4:J1Active.isGuidedBasinLocal()?3:2});

    }
    bool PumpJoint(){
        if(!Joint||!J2Viewport)return false;
        if(R4RestoreHead){
            using Q=pwg::field::a2::f5::Status;
            if(!F5||!R4RestoreIdentity||!Joint->healthy()||
               (!bR4InstallConfirmed&&FPlatformTime::Seconds()>=R4RestoreDeadline))return false;
            if(bR4OpenPending){
                auto Recovered=F5->PollCompactedOpen();
                if(!Recovered)return true;
                if(Recovered->status!=Q::Ok||!Recovered->root||!Recovered->compactedBound||
                   Recovered->requests.size()!=R4RestoreHead->tx-1||Recovered->requests.empty()||
                   Recovered->requests.back().receipt!=*R4RestoreHead||
                   Joint->stageCompacted(Recovered->compactedBound,*R4RestoreHead,*R4RestoreIdentity)!=pwg::j1::Code::Pending)return false;
                R4RecoveredBound=Recovered->compactedBound;bR4OpenPending=false;
                UE_LOG(LogGP020C,Display,TEXT("GP050_R4_ARCHIVE_VERIFIED tx=%llu"),(unsigned long long)R4RestoreHead->tx);
            }
            if(!Clock){
                auto C=Joint->compactedStageReady();
                bR4StagePrepared=C==pwg::j1::Code::Ok;
                return bR4StagePrepared||C==pwg::j1::Code::Pending||C==pwg::j1::Code::NotReady;
            }
            Joint->pump();if(Joint->healthy())J2Viewport->Pump(*Joint);
            if(bR4InstallQueued&&!bR4InstallConfirmed){
                if(auto S=F5->PollCompactedInstall()){
                    if(*S!=Q::Ok||!F5->recoveredHead(R4RecoveredBound)||
                       F5->ReceiptForPublished(R4RecoveredBound)!=*R4RestoreHead)return false;
                    bR4InstallConfirmed=true;
                    UE_LOG(LogGP020C,Display,TEXT("GP050_R4_F5_INSTALL_CONFIRMED tx=%llu writes=0 gameplay=0"),
                        (unsigned long long)R4RestoreHead->tx);
                }
            }
            return Joint->healthy()&&!Joint->interactive()&&!Joint->bundle()&&!Clock->tick()&&
                F5->readyForAdmission()==bR4InstallConfirmed&&!F5->Metrics().flushes&&!F5->Metrics().renames;
        }
        if(R3Spec&&!bR3NeutralStarted){
            if(!F5||!R3Map||!R3ArchiveIdentity||!Joint->healthy()||
               (!bR3HostWitness&&FPlatformTime::Seconds()>=R3Deadline))return false;
            if(bR3OpenPending){
                const auto Recovered=F5->PollCheckpoint();
                if(!Recovered)return true;
                using Q=pwg::field::a2::f5::Status;
                if(Recovered->status!=Q::Ok||!Recovered->root||!Recovered->boundaryPrior||
                   Recovered->root->tick()!=R3Spec->archivedTick||Recovered->root->transaction()!=R3Spec->head.tx||
                   Recovered->highestRequest!=R3Spec->requestHighWater||Recovered->ledger!=R3Spec->head.ledger||
                   Recovered->requests.size()!=R3Spec->head.tx-1||Recovered->requests.empty()||
                   Recovered->requests.back().receipt!=R3Spec->head||
                   Joint->stageCheckpoint(Recovered->boundaryPrior,R3Spec->head,*R3ArchiveIdentity,R3Spec->archived(),
                       R3Map->domain(),R3Map->domainBase(),R3Map->nativeBase())!=pwg::j1::Code::Pending){
                    Joint->stop();return false;
                }
                R3RecoveredRoot=Recovered->root;R3RecoveredBound=Recovered->boundaryPrior;bR3OpenPending=false;
                UE_LOG(LogGP020C,Display,TEXT("GP050_R3_ARCHIVE_VERIFIED tx=%llu tick=%llu request_high=%llu"),
                    (unsigned long long)R3Spec->head.tx,(unsigned long long)R3Spec->archivedTick,(unsigned long long)R3Spec->requestHighWater);
            }
            if(!Clock){
                const auto C=Joint->checkpointStageReady();
                if(C!=pwg::j1::Code::Pending&&C!=pwg::j1::Code::NotReady&&C!=pwg::j1::Code::Ok)return false;
                bR3StagePrepared=C==pwg::j1::Code::Ok;return true;
            }
            Joint->pump();if(Joint->healthy())J2Viewport->Pump(*Joint);
            if(bR3InstallQueued&&!bR3InstallConfirmed){
                if(const auto S=F5->PollCheckpointInstall()){
                    if(*S!=pwg::field::a2::f5::Status::Ok||!F5->recoveredHead(R3RecoveredBound)||
                       F5->ReceiptForPublished(R3RecoveredBound)!=R3Spec->head)return false;
                    bR3InstallConfirmed=true;
                    UE_LOG(LogGP020C,Display,TEXT("GP050_R3_F5_INSTALL_CONFIRMED tx=%llu writes=0 gameplay=0"),(unsigned long long)R3Spec->head.tx);
                }
            }
            return Joint->healthy()&&!Joint->interactive()&&!Joint->bundle()&&
                F5->readyForAdmission()==bR3InstallConfirmed&&!F5->Metrics().flushes&&!F5->Metrics().renames;
        }
        if(bF5ColdOpenPending){
            if(!F5||!F5Cold||FPlatformTime::Seconds()>=F5ColdDeadline)return false;
            const auto Recovered=F5->PollColdReplay();
            if(!Recovered)return true;
            if(Recovered->status!=pwg::field::a2::f5::Status::Ok||!Recovered->root||
               !Joint->begin(Epoch,Epoch,{{0,0},1,2})){
                UE_LOG(LogGP020C,Error,TEXT("GP031_F5_OPEN_DENIED reason=cold_worker_receipt_or_journal"));
                Joint->stop();return false;
            }
            F5ColdHeadTick=Recovered->root->tick();F5ColdHighWater=Recovered->highestRequest;
            if(F5->ProductMode()){
                if(!Recovered->ledger.isV2()||Recovered->requests.size()!=F5Cold->head.tx-1||
                   Recovered->requests.empty()||Recovered->requests.back().receipt!=F5Cold->head){
                    Joint->stop();return false;
                }
                F5ColdRequestCount=Recovered->requests.size();
            }
            bF5ColdOpenPending=false;
            UE_LOG(LogGP020C,Display,TEXT("GP031_F5_REPLAY_OPEN role=host side=%u head=%llu tick=%llu first=%llu budget=%llu"),
                unsigned(Recovered->root->config().side),(unsigned long long)F5Cold->head.tx,(unsigned long long)F5ColdHeadTick,
                (unsigned long long)F5Cold->first,(unsigned long long)F5Cold->budget);
        }
        const bool F6=PWGv3F6UE::Enabled()&&GFrameCounter%60==0&&F6LastPumpFrame!=GFrameCounter;
        const double Start=F6?FPlatformTime::Seconds():0.;
        if(F5&&F5->ProductMode()){
            Joint->pump([&](pwg::j1::RequestKey Key){
                const auto* E=GP050Queue.front();
                const bool Allowed=E&&GP050InFlight&&GP050InFlight->key==Key&&E->request==Key&&
                    !GP050Queue.expired(GP050CompletedTick().value_or(UINT64_MAX))&&RecheckGP050Intent(E->intent);
                UE_LOG(LogGP020C,Display,TEXT("GP050_PRESEAL request=%llu allowed=%d"),(unsigned long long)Key.id,int32(Allowed));
                return Allowed;
            });
        }else Joint->pump();
        // Every observed archived publication must be read-only; do not
        // infer absence of writes from the final publication alone.
        if(F5Cold&&F5&&F5->ProductMode()&&(F5->Metrics().flushes||F5->Metrics().renames)){
            Joint->stop();return false;
        }
        if(Joint->healthy())J2Viewport->Pump(*Joint);
        if(F6){F6LastPumpFrame=GFrameCounter;PWGv3F6UE::Timing(TEXT("host"),TEXT("pump"),GFrameCounter,(FPlatformTime::Seconds()-Start)*1000.,false);}
        if(J2SupportFeature&&J2SupportLease&&Joint->interactive()){
            auto Current=Joint->bundle();
            if(Current&&Current!=J2SupportLease){
                const auto Old=*J2SupportFeature;
                const bool OldLeaseRejected=!Joint->support(Old.feature,J2SupportLease);
                const bool OldFeatureRejected=!Joint->support(Old.feature,Current);
                const bool OldKeyRetired=Solver&&!Solver->valid(Old.key);
                const bool NoStaleGround=Solver&&Solver->valid(J2SupportPawn)&&Solver->ground(J2SupportPawn).support!=Old.key;
                const bool Controls=!Current->features.empty()&&std::all_of(Current->features.begin(),Current->features.end(),[&](const auto& F){
                    auto Found=Joint->support(F.feature,Current);return Found&&*Found==F.key&&Solver->bindingValid(F.key);
                });
                const bool NextRevision=Current->bound->id.content.nextTx==J2SupportLease->bound->id.content.nextTx+1;
                UE_LOG(LogGP020C,Display,TEXT("J2_SUPPORT_AFTER old_tx=%llu tx=%llu old_key=%llu old_lease_rejected=%d old_feature_rejected=%d native_key_retired=%d no_stale_ground=%d current_controls=%d next_revision=%d"),
                    (unsigned long long)J2SupportLease->bound->id.content.nextTx,(unsigned long long)Current->bound->id.content.nextTx,
                    (unsigned long long)Old.key.id,int32(OldLeaseRejected),int32(OldFeatureRejected),int32(OldKeyRetired),int32(NoStaleGround),int32(Controls),int32(NextRevision));
                J2SupportFeature.reset();J2SupportLease.reset();J2SupportPawn={};
                if(!OldLeaseRejected||!OldFeatureRejected||!OldKeyRetired||!NoStaleGround||!Controls||!NextRevision){Joint->stop();return false;}
            }
        }
        return Joint->healthy()&&PumpNativeR4()&&PumpGP050Queue();
    }
    bool PumpNativeR4(){
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        using Phase=pwg::field::a2::f5::NativeRotationMaintenance::Phase;
        if(!F5||!F5->RotationEnabled())return true;
        const auto Before=F5->RotationPhase();
        if(Before!=Phase::Idle){
            const auto After=F5->PumpRotation();
            if(After!=Before){
                const auto* Trust=F5->RotationTrustObserved();
                UE_LOG(LogGP020C,Display,TEXT("GP050_R4_NATIVE_PHASE from=%d to=%d generation=%llu pending=%d"),
                    int32(Before),int32(After),(unsigned long long)(Trust?Trust->generation:0),int32(F5->RotationPending()));
            }
            // An uncertain external persistence retains the maintenance
            // fence; ordinary movement can continue while F5 is healthy.
            return true;
        }
        // A single opt-in maintenance cycle, on the actual installed
        // HostOnly owner, between publications and after native retirement.
        if(!Joint||!Clock||!Clock->healthy()||!JointInteractive()||Joint->busy()||!J3Members||
           J3Members->phase()!=d32::terrain::j3::MembershipPhase::HostOnly||
           J3Peer||J2Pending||DeveloperRetirement||J1CatchupPilot||!PendingRetire.empty()||
           GP050InFlight||GP050Queue.front()||F5AckTx<=1)return true;
        auto B=Joint->bundle();
        const auto Receipt=B?F5->ReceiptForPublished(B->bound):std::nullopt;
        if(!Receipt||Receipt->tx!=F5AckTx)return true;
        // Exact shared fence in BeginRotation refuses even detached
        // readers that outlive the native capture object.
        if(F5->BeginRotation(B->bound,*Receipt))
            UE_LOG(LogGP020C,Display,TEXT("GP050_R4_NATIVE_BEGIN tx=%llu"),(unsigned long long)Receipt->tx);
#endif
        return true;
    }
    // A cold terrain-only replay uses the one actual world/renderer and
    // archived logical frame numbers. It never feeds NP or releases gameplay.
    bool PumpColdReplay(const APWGv3SandboxGameState& GS){
        if(!F5Cold||!F5||!Joint||!Clock||!Solver||!Clock->healthy()||!Joint->healthy()||
           GS.bPersistenceEnabled||!GS.bFixtureReady||GS.ReadyEpoch<0||uint64_t(GS.ReadyEpoch)+1!=Epoch||
           !J3KnownPlayers(GS)||Pawns.Num()!=2||J3Peer||F5AckTx)return false;
        for(const auto& P:Pawns)if(!J3NativeMatches(P))return false;
        if(bF5ColdComplete)return true;
        if(FPlatformTime::Seconds()>=F5ColdDeadline)return false;
        const double SliceEnd=FPlatformTime::Seconds()+.001;
        for(int32 I=0;I<32&&F5->replaying()&&FPlatformTime::Seconds()<SliceEnd;++I){
            if(Joint->bundle()||Joint->interactive()||Joint->authorityWorld()||
               Clock->tick()>F5ColdHeadTick)return false;
            if(!Joint->initialStepReady())break;
            std::vector<d32::Event> Events;
            const auto Result=Joint->step(Clock->nextNative(),Events);
            if(!Result.stepped||!Joint->healthy())return false;
            if(Result.committed){
                UE_LOG(LogGP020C,Display,TEXT("GP031_F5_REPLAY_COMMIT tick=%llu archived_native=%lld"),
                    (unsigned long long)Clock->tick(),(long long)Clock->nextNative()-1);
                break; // pump actual renderer/worker on a subsequent actor tick
            }
        }
        if(F5->replaying()||F5->publicationPending()||!Joint->interactive())return true;
        const auto B=Joint->bundle();
        const auto R=B?F5->ReceiptForPublished(B->bound):std::nullopt;
        if(!B||!R||*R!=F5Cold->head||Clock->tick()!=F5ColdHeadTick||
           F5->Metrics().flushes||F5->Metrics().renames||B->features.empty()||
           !std::all_of(B->features.begin(),B->features.end(),[&](const auto& F){
               auto K=Joint->support(F.feature,B);return K&&*K==F.key&&Solver->bindingValid(*K);}))return false;
        std::optional<uint64_t> High;
        if(bF5ColdResume){
            if(J3RemovalGate||bAttached)return false;
            J3RemovalGate=std::make_unique<d32::terrain::j3::RemovalAuthority>(*Joint,J3Roster(),J1FloorBottom,J1FloorThickness,J1RemovalHalf);
            High=J3RemovalGate->requestHighWater();
        }else High=Joint->claimRecoveredRemovalHighWater();
        if(!High||*High!=F5ColdHighWater||Joint->claimRecoveredRemovalHighWater())return false;
        const auto Hex=[](const pwg::j1::Digest& D){FString S;for(auto Byte:D)S+=FString::Printf(TEXT("%02x"),uint32(Byte));return S;};
        if(F5->ProductMode()){
            const auto* Ledger=R->ledger.generalized();
            if(!Ledger||F5ColdRequestCount!=R->tx-1||bF5ColdResume)return false;
            FString Totals;
            for(size_t I=0;I<Ledger->count;++I){
                const auto& Item=Ledger->entries[I];
                if(I)Totals+=TEXT(",");
                Totals+=FString::Printf(TEXT("%u:%llu"),uint32(Item.id),(unsigned long long)Item.removed);
            }
            UE_LOG(LogGP020C,Display,TEXT("GP050_R2_REPLAY_COMPLETE tx=%llu tick=%llu archived_native=%lld high=%llu record=%s root=%s ledger=%s requests=%llu runs=%llu writes=0 gameplay=0"),
                (unsigned long long)R->tx,(unsigned long long)Clock->tick(),(long long)Clock->nextNative()-1,
                (unsigned long long)*High,*Hex(R->record),*Hex(R->root),*Totals,
                (unsigned long long)F5ColdRequestCount,(unsigned long long)B->features.size());
        }else{
            UE_LOG(LogGP020C,Display,TEXT("GP031_F5_REPLAY_COMPLETE tx=%llu tick=%llu archived_native=%lld high=%llu record=%s root=%s ledger7=%llu ledger42=%llu runs=%llu writes=0 gameplay=0"),
                (unsigned long long)R->tx,(unsigned long long)Clock->tick(),(long long)Clock->nextNative()-1,
                (unsigned long long)*High,*Hex(R->record),*Hex(R->root),(unsigned long long)R->ledger[0],
                (unsigned long long)R->ledger[1],(unsigned long long)B->features.size());
        }
        bF5ColdComplete=true;return true;
    }
    // Solo is a different authority disposition, not a paired peer missing
    // an ACK. A complete current native frame must already have been verified.
    bool GuidedBasinAstOwnerMatches32(const FPawn32& V)const{
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinAstLive"))||
           !J1Active.isGuidedBasinLocal()||bJ3||bAttached||J3Peer||F5||NativeObjectContract||
           !Clock||!Solver||!Joint||!Session||!JointInteractive()||Joint->busy()||!Joint->ownsClock(*Clock)||
           Joint->authorityWorld()!=Solver.Get()||!V.GP060BasinAstAttestedTick||
           V.GP060BasinAstAttestedTick!=Clock->tick()||Session->tick()!=Clock->tick()||
           Pawns.Num()!=1||&Pawns[0]!=&V||!V.bLocal||Objects.Num()!=0||V.PlayerId<=0||V.PawnEpoch<=0||
           Session->members().size()!=1||Session->members().front()!=V.Key||!Solver->bindingValid(V.Key))return false;
        const auto* Pawn=V.Pawn.Get();
        const auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
        const auto* PS=PC?PC->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
        const auto* W=Pawn?Pawn->GetWorld():nullptr;
        const auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
        return GS&&GS->bFixtureReady&&!GS->bPersistenceEnabled&&GS->PlayerArray.Num()==1&&PS&&
            PS==V.PlayerState.Get()&&PS->GetPlayerId()==V.PlayerId&&PS->PawnEpoch==V.PawnEpoch&&
            PC->IsLocalController()&&PC->GetPawn()==Pawn&&PS->GetPawn()==Pawn&&
            Pawn->GetLocalRole()==ROLE_Authority&&Pawn->IsLocallyControlled()&&W->GetNetMode()==NM_Standalone;
    }
    bool GuidedBasinAstOfferMatches32(const FPawn32& V,const d32::terrain::j3::TerrainActionDependency& Offer)const{
        namespace T=pwg::traversal;
        if(!GuidedBasinAstOwnerMatches32(V)||!Offer.targets[0]||Offer.nativeFront||
           !(Offer.asset==94||Offer.asset==95||T::NativeAstHangUpAsset(Offer.asset))||
           std::any_of(Offer.targets.begin()+1,Offer.targets.end(),[](const auto& O){return bool(O);}))return false;
        const auto B=Joint->bundle();
        // The local owner has already attested the complete native frame on
        // this bundle. Bind to the current immutable field revision, not the
        // first transaction; stale offers still fail exact activation equality.
        return B&&B->bound&&B->bound->finalRoot&&B->bound->id.content.nextTx!=0&&
            B->bound->finalRoot->transaction()==B->bound->id.content.nextTx&&
            Offer.targets[0]->activation==B->bound->id&&
            Offer.scope.world==B->bound->id.content.request.world&&Offer.scope.domainEpoch==Epoch&&
            Offer.scope.pawn==uint64(V.PlayerId)&&Offer.scope.pawnEpoch==uint64(V.PawnEpoch)&&
            Offer.sequence&&Offer.start<=Clock->tick()+1&&Offer.expires>Clock->tick()+1;
    }
    bool J3NativeMatches(const FPawn32& V)const{
        auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
        if(!PC||!V.NativeIdentity)return false;
        const auto Actual=PWGv3J3UE::ObserveNativePossession(*PC);
        const auto* PS=PC->GetPlayerState<APWGv3SandboxPlayerState>();
        return Actual&&*Actual==*V.NativeIdentity&&PS&&PS==V.PlayerState.Get()&&
            PS->GetPlayerId()==V.PlayerId&&PS->PawnEpoch==V.PawnEpoch&&
            !PS->ConnectionId.IsEmpty()&&PC->IsLocalController()==V.bLocal;
    }
    bool JointInteractive()const{
        if(R3Spec&&!bR3ActivatedSent)return false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(J2Pending&&J2Pending->GameplayReleased)return false; // wait for AP native release observation
#endif
        if(!Joint||!Joint->interactive()||Joint->selectedProfile()!=(bAttached?d32::wire::Profile::Attached:d32::wire::Profile::Legacy))return false;
        if(!bJ3)return true;
        if(!J3Members)return false;
        using Phase=d32::terrain::j3::MembershipPhase;
        if(J3Members->phase()==Phase::HostOnly){
            if(Pawns.Num()!=1||!J3NativeMatches(Pawns[0]))return false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
            if(DeveloperLogin){
                auto* PC=Cast<APWGv3SandboxController>(Pawns[0].Controller.Get());
                if(!PC||!DeveloperLogin->GameplayIdentity(*PC))return false;
            }
#endif
            return true;
        }
        if(J3Members->phase()!=Phase::Pair||Pawns.Num()!=2||!J3NativeMatches(Pawns[0])||!J3NativeMatches(Pawns[1]))return false;
        auto B=Joint->bundle();
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(DeveloperLogin){
            if(!DeveloperLogin->Published())return false;
            for(const auto& V:Pawns){
                auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
                if(!PC||!DeveloperLogin->GameplayIdentity(*PC))return false;
            }
        }
#endif
        return B&&J3Peer&&J3Peer->Installed(B->bound->id.content.nextTx);
    }
    d32::terrain::j3::Roster J3Roster()const{
        d32::terrain::j3::Roster R{};
        if(Pawns.Num()!=2)return R;
        for(int32 I=0;I<2;++I){const auto& V=Pawns[I];R[size_t(I)]={uint64_t(V.PlayerId),uint64_t(V.PawnEpoch),V.Key,V.HX,V.HZ,80};}
        return R;
    }
    bool StandaloneJointStanceReady32()const{
        return Joint&&!bJ3&&!bAttached&&!F5&&!bNativeRequested&&
            FParse::Param(FCommandLine::Get(),TEXT("SirrohDeveloperNoSave"))&&
            Joint->standaloneStanceReady();
    }
    bool StandaloneJointStandFits32(const FPawn32& V,float half,const FVector& expected)const{
        namespace T=pwg::traversal;namespace F=pwg::field::traversal32;
        const auto B=Joint?Joint->bundle():nullptr;
        if(!B||!B->bound||!Clock||!V.bLocal)return false;
        const auto Tick=Clock->tick();
        const T::Scope Scope{B->bound->id.content.request.world,Epoch,uint64(V.PlayerId),uint64(V.PawnEpoch)};
        const T::CapsuleProfile Old{1,V.HX,V.HZ,0.},New{1,V.HX,half,0.};
        // Check the whole larger shape on the same live collision lease.
        // Leave the native feet contact tolerance, not a head clearance gap.
        const T::Vec2 At{expected.X,expected.Z+.2};
        const T::FeatureCoverage Area{{At.x-New.radiusCm-1.,At.z-New.halfHeightCm},
                                     {At.x+New.radiusCm+1.,At.z+New.halfHeightCm+1.}};
        // A complete local basin keeps a larger exact inventory than the
        // small wire view. Reuse its admitted owner/halo/frame projection,
        // then still sweep the full enlarged capsule.
        const auto Field=F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,Scope,Old,Area,
            [](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;},J1Active.isGuidedBasinLocal());
        return Field.field&&T::sweepCapsulePath(Field.field->view(),New,{{At,0.}},Field.field->geometry()).evidence.status==T::Availability::Valid;
    }
    // Observe the actual bound world used by ordinary AST queries, never
    // manufacture an input, motor, contact, or decision for the player.
    void TraceIntegratedGripGeometry(FPawn32& V){
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060IntegratedTerrain"))||
           !V.bLocal||!Joint||!Clock||!J3NativeMatches(V)||
           !pwg::traversal::NativeAstCatchCatalogueValid(V.CatchCatalogue))return;
        namespace T=pwg::traversal;namespace F=pwg::field;namespace Q=pwg::field::traversal32;
        const auto B=Joint->bundle();
        if(!B||!B->bound||!B->bound->source||!B->bound->finalRoot||
           B->bound->finalRoot->config().generatorHash!=pwg::gp060::GuidedWorldHash)return;
        const auto& Lease=B->bound;
        const auto& Id=Lease->id.content;
        if(!Id.nextTx||V.GP060ObservedGripTx==Id.nextTx)return;
        const auto Tick=Clock->tick();
        const T::Scope Scope{Id.request.world,Epoch,uint64(V.PlayerId),uint64(V.PawnEpoch)};
        const T::CapsuleProfile Cap{1,V.HX,V.HZ,0.};
        const auto Field=Q::hostField({Lease,Q::stampOf(Lease),Tick},*Joint,V.Key,Scope,Cap,
            {{1.,-1279.},{1279.,1279.}},[](const F::Material& M){return M.solid?uint64(M.traversal):0;});
        V.GP060ObservedGripTx=Id.nextTx;
        if(!Field.field){
            UE_LOG(LogGP020C,Display,TEXT("GP060_AST_FIELD_GRIPS tx=%llu available=0"),(unsigned long long)Id.nextTx);
            return;
        }
        std::vector<std::pair<int32,int32>> Keys;
        for(const auto& Owner:Lease->source->owners){
            if(Owner.key!=F::Key{0,-1})continue;
            const auto Derived=Lease->finalRoot->derived(Owner.key);
            if(!Derived)continue;
            for(const auto& R:Derived->runs){
                if(R.direction!=2)continue;
                for(uint64 U:{uint64(0),T::ParameterOne}){
                    const T::TerrainTargetDescriptor D{Lease->id,{Id.request.fieldEpoch,Owner.key,
                        Owner.halo,R.a,R.direction,Id.origin.revision},R,U};
                    const int Side=U==0?1:-1;
                    if(Field.field->convexGripCorner(D,Side)!=T::LedgeStatus::Ready||
                       !Q::hostFieldSupport(*Field.field,D,*Joint))continue;
                    const auto GripPoint=Field.field->resolve(D).anchor;
                    if(GripPoint.z< -200.)Keys.emplace_back(int32(GripPoint.x),int32(GripPoint.z));
                }
            }
        }
        std::sort(Keys.begin(),Keys.end());Keys.erase(std::unique(Keys.begin(),Keys.end()),Keys.end());
        const auto Example=Keys.empty()?std::pair<int32,int32>{}:Keys.front();
        UE_LOG(LogGP020C,Display,TEXT("GP060_AST_FIELD_GRIPS tx=%llu tick=%llu available=1 native=%d example_x=%d example_z=%d"),
            (unsigned long long)Id.nextTx,(unsigned long long)Tick,int32(Keys.size()),Example.first,Example.second);
    }
    void CaptureCatchCatalogue(FPawn32& V){
        if(!APWGv3DynamicPlayground::TraversalNPRequested()||V.CatchCaptureAttempted||!J3NativeMatches(V))return;
        auto* Pawn=V.Pawn.Get();if(!Pawn)return;
        const auto Status=pwg::traversal::CaptureNativeAstCatchCatalogue(*Pawn,V.HX,V.HZ,80,V.CatchCatalogue);
        if(Status==pwg::traversal::EAstAirCapture::Busy)return;
        V.CatchCaptureAttempted=true;
        TraceGP040Capability32(*Pawn,uint64(V.PlayerId),uint64(V.PawnEpoch),V.CatchCatalogue);
        UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_CATALOGUE role=authority player=%d generation=%d status=%d count=%d"),
            V.PlayerId,V.PawnEpoch,int32(Status),V.CatchCatalogue.Num());
        for(const auto& X:V.CatchCatalogue)UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_DEFINITION role=authority player=%d id=%llu revision=%llu asset=%llu assetrev=%llu side=%d offset_x=%.4f offset_z=%.4f"),
            V.PlayerId,(unsigned long long)X.Definition.id,(unsigned long long)X.Definition.revision,
            (unsigned long long)X.Definition.asset,(unsigned long long)X.Definition.assetRevision,
            X.OutwardSide,X.Definition.gripOffsets[1].x,X.Definition.gripOffsets[1].z);
    }
    // Called after the complete standalone native frame has been attested.
    // Reuse the authored catalogue, chooser, live geometry and exact support.
    // A selector result is not a request, a held action, or a J3 receipt.
    void TraceGuidedBasinAst(FPawn32& V){
        if((!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinAstWitness"))&&
            !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinAstLive")))||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinAstQuery"))||
           !Joint||!Clock||!Solver||!V.bLocal||V.PlayerId<=0||V.PawnEpoch<=0)return;
        auto* Pawn=V.Pawn.Get();
        if(!Pawn||Pawn->GetLocalRole()!=ROLE_Authority||!Pawn->IsLocallyControlled()||
           Pawn->GetPlayerState()!=V.PlayerState.Get()||Pawn->GetController()!=V.Controller.Get())return;
        namespace T=pwg::traversal;namespace F=pwg::field;namespace Q=pwg::field::traversal32;
        const auto B=Joint->bundle();
        if(!B||!B->bound)return;
        if(!V.CatchCaptureAttempted){
            const auto Status=T::CaptureNativeAstCatchCatalogue(*Pawn,V.HX,V.HZ,80,V.CatchCatalogue);
            if(Status==T::EAstAirCapture::Busy)return;
            V.CatchCaptureAttempted=true;
            const bool Valid=T::NativeAstCatchCatalogueValid(V.CatchCatalogue);
            UE_LOG(LogGP020C,Display,TEXT("GP060_BASIN_AST_CATALOGUE player=%d generation=%d status=%d valid=%d rows=%d"),
                V.PlayerId,V.PawnEpoch,int32(Status),int32(Valid),V.CatchCatalogue.Num());
            if(!Valid)return;
            TraceGP040Capability32(*Pawn,uint64(V.PlayerId),uint64(V.PawnEpoch),V.CatchCatalogue);
        }
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinAstWitness"))||
           !T::NativeAstCatchCatalogueValid(V.CatchCatalogue))return;
        const auto Pose=Solver->pose(V.Key);
        const auto Ground=Solver->ground(V.Key);
        const auto Tick=Clock->tick();
        const T::Vec2 Center{Pose.p.x,Pose.p.z};
        if(!Center.finite()||Center.x<430.||Center.x>1170.||Center.z> -110.||Center.z< -760.)return;
        const bool Landing=Ground.support.id&&Center.z< -620.&&std::hypot(Pose.v.x,Pose.v.z)<20.;
        if(Ground.support.id&&!Landing)return;
        if(Landing?V.bGP060BasinLandingProbe:(V.GP060BasinAstProbes>=24||
             Tick-V.GP060LastBasinAstProbeTick<6))return;
        if(Landing)V.bGP060BasinLandingProbe=true;
        else {++V.GP060BasinAstProbes;V.GP060LastBasinAstProbeTick=Tick;}
        const T::Scope Scope{B->bound->id.content.request.world,Epoch,uint64(V.PlayerId),uint64(V.PawnEpoch)};
        const auto Materials=[](const F::Material& M){return M.solid?uint64(M.traversal):0;};
        for(int Side:{-1,1}){
            const auto* Profile=V.CatchCatalogue.FindByPredicate([&](const auto& X){
                return X.OutwardSide==Side&&X.Candidate.ClimbStyle==0&&X.Candidate.ParkourType>=94;
            });
            if(!Profile)continue;
            const T::CapsuleProfile Cap{Profile->Definition.profile,V.HX,V.HZ,.01};
            const T::LedgeProfile Ledge{{Cap.revision,1,50,0,.99,{0,1}},Cap,
                std::abs(Profile->Definition.gripOffsets[1].x),-Profile->Definition.gripOffsets[1].z,Side};
            const T::Vec2 Hand{Center.x-70*Side,Center.z+20};
            constexpr double Margin=100.;
            const T::FeatureCoverage Area{{std::min(Center.x,Hand.x)-Margin,std::min(Center.z,Hand.z)-Margin},
                {std::max(Center.x,Hand.x)+Margin,std::max(Center.z,Hand.z)+Margin}};
            const auto Field=Q::hostField({B->bound,Q::stampOf(B->bound),Tick},*Joint,V.Key,Scope,Cap,Area,Materials,true);
            if(!Field.field){
                UE_LOG(LogGP020C,Display,TEXT("GP060_BASIN_AST_FIELD tick=%llu side=%d x=%.3f z=%.3f ready=0"),
                    (unsigned long long)Tick,Side,Center.x,Center.z);
                continue;
            }
            const auto Targets=Field.field->ledges(Ledge,Hand,Field.capsuleCenter);
            UE_LOG(LogGP020C,Display,TEXT("GP060_BASIN_AST_FIELD tick=%llu side=%d x=%.3f z=%.3f ready=1 landing=%d status=%d candidates=%d visited=%d edges=%d"),
                (unsigned long long)Tick,Side,Center.x,Center.z,int32(Landing),int32(Targets.status),
                int32(Targets.targets.size()),int32(Targets.visited),int32(Targets.edgeVisits));
            for(const auto& Target:Targets.targets){
                const auto Support=Q::hostFieldSupport(*Field.field,Target.descriptor,*Joint);
                if(!Support||Joint->bundle()!=B||Clock->tick()!=Tick)continue;
                const auto& A=Target.anchor;
                const auto Interior=Field.field->geometry().interior({A.x-Side,A.z-Profile->HalfHeightCm},Field.field->view());
                if(Interior==T::Interior::Unknown)continue;
                const uint8 Style=Interior==T::Interior::Solid?0:1;
                const auto* Def=V.CatchCatalogue.FindByPredicate([&](const auto& X){
                    return X.OutwardSide==Side&&X.Candidate.ClimbStyle==Style&&X.Candidate.ParkourType>=94;
                });
                if(!Def||!d32::sameVec(Def->Definition.gripOffsets[1],Profile->Definition.gripOffsets[1]))continue;
                T::FNativeAstAirSelection Selection;
                const auto Capture=T::CaptureNativeAstCatchSelection(*Pawn,FVector(A.x,0,A.z),FVector(Side,0,0),Style,Selection);
                const bool Matched=Capture==T::EAstAirCapture::Captured&&Selection.Montage==Def->Candidate.Montage&&
                    Selection.ParkourType==Def->Candidate.ParkourType;
                UE_LOG(LogGP020C,Display,TEXT("GP060_BASIN_AST_SELECTION tick=%llu tx=%llu support=%llu side=%d style=%u x=%.3f z=%.3f status=%d match=%d type=%u held=0"),
                    (unsigned long long)Tick,(unsigned long long)B->bound->id.content.nextTx,
                    (unsigned long long)Support->id,Side,unsigned(Style),A.x,A.z,int32(Capture),int32(Matched),
                    unsigned(Selection.ParkourType));
                if(Matched)break;
            }
        }
    }
    // Existing owner retains the original grip until the exact ACKed
    // successor frame. Never replace the active offer during selection.
    void ClearReachOffer(FPawn32& V){
        if(!V.ReachOffer)return;
        if(J3Peer)J3Peer->CancelReachPreview(V.ReachOffer->Dependency);
        V.ReachOffer.reset();
    }
    bool CaptureFarHopConfirmation(FPawn32& V,const FSimulationTickParams& Params,const d32::ContactView& Ground){
        namespace T=pwg::traversal;namespace F=pwg::field::traversal32;
        const auto* Cmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstReachCmd>();
        if(!V.ReachOffer)return Cmd&&Cmd->Confirm;
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FarHop"))||Params.TimeStep.bIsResimulating)return false;
        const auto* Air=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstInputCmd>();
        const auto* GroundCmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstGroundCheckCmd>();
        if(Cmd&&Cmd->Confirm){
            const auto* Up=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstHopCheckCmd>();
            const auto* Down=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstHopDownCheckCmd>();
            const auto* Back=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstBackHopCheckCmd>();
            if(!T::NativeAstReachConfirmValid(Cmd->Direction,Cmd->Confirm,Air!=nullptr,
                Air?Air->AirCheck:0,Air?Air->DropCheck:0,GroundCmd?GroundCmd->GroundCheck:0,
                Up?Up->HopUp:0,Down?Down->HopDown:0,Back?Back->Intent:0)){
                ClearReachOffer(V);return true;
            }
        }
        const auto B=Joint->bundle();const uint64 Tick=Clock->tick();
        const auto Old=Solver->traversalAction(V.Key);
        const auto& P=V.ReachOffer->Dependency;
        const auto Direction=T::nativeDownHopAsset(P.asset)?2:1;
        if(!Cmd||Cmd->Direction!=Direction||!Air||Air->DropCheck||(GroundCmd&&GroundCmd->GroundCheck)||
           !B||!V.CatchOffer||V.HangUpOffer||Ground.support.id||!Old||!Old->ticket.active||Old->suspended||
           Old->ticket.phase!=T::Phase::Attached||Old->ticket.held!=T::bit(T::Role::Front)||
           Old->ticket.plan.sequence!=P.predecessor||V.CatchOffer->Dependency.sequence!=P.predecessor||
           !P.targets[0]||!P.targets[unsigned(T::Role::Support)]||
           P.targets[0]->activation!=B->bound->id||Tick>=P.expires){
            ClearReachOffer(V);return Cmd&&Cmd->Confirm;
        }
        if(!Cmd->Confirm)return false;
        auto Saved=*V.ReachOffer;ClearReachOffer(V);
        if(Cmd->Confirm!=Saved.Dependency.sequence||V.CatchSequence==MAX_uint64||
           Tick+T::NativeAstGroundOfferLeadTicks>=V.CatchOffer->Dependency.expires)return true;
        auto& O=Saved.Dependency;
        const auto* Def=V.CatchCatalogue.FindByPredicate([&](const auto& X){
            return X.Definition.id==O.definition&&X.Definition.revision==O.definitionRevision&&
                X.Definition.asset==O.asset&&X.Definition.assetRevision==O.assetRevision;});
        if(!Def)return true;
        const auto Pose=Solver->pose(V.Key);const T::Vec2 Center{Pose.p.x,Pose.p.z};
        const T::CapsuleProfile Cap{Def->Definition.profile,V.HX,V.HZ,.01};
        const auto Coverage=CatchCoverage32(*Def,Center);
        const auto Field=F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,O.scope,Cap,Coverage,
            [](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;});
        const auto& Source=*O.targets[unsigned(T::Role::Support)];
        const auto& Target=*O.targets[0];
        if(!Field.field||!F::hostFieldSupport(*Field.field,Source,*Joint)||!F::hostFieldSupport(*Field.field,Target,*Joint)||
           !VerticalHopTarget32(*Field.field,Source,Target,Cap,Def->OutwardSide,Center,Def->Candidate.ClimbStyle,Direction==2,true))return true;
        const auto Ref=Field.field->localRef(Source);const auto A=Field.field->resolve(Target);
        if(!Ref||!d32::sameRef(*Ref,Old->ticket.plan.targets[0])||A.status!=T::Availability::Valid)return true;
        const T::Vec2 Hang{A.anchor.x+Def->Definition.gripOffsets[1].x,A.anchor.z+Def->Definition.gripOffsets[1].z};
        auto Registry=AuthorityRegistry();
        const auto Receipt=Registry?Joint->capture(std::move(*Registry),uint64_t(V.PlayerId),SelectedTraversalReceipt32()):std::nullopt;
        const auto Obstacles=Receipt?AuthorityCatchObstacles32(Field,Receipt->seed,V.Key,Coverage,[&](d32::Key K){return Solver->bindingValid(K);}):std::nullopt;
        if(!Obstacles||Obstacles->sweepFrozenCapsulePair(Cap,Center,Hang)!=T::Availability::Valid||
           T::sweepCapsulePath(Field.field->view(),Cap,{{Center,0},{Hang,0}},Field.field->geometry(),1).evidence.status!=T::Availability::Valid)return true;
        O.sequence=V.CatchSequence+1;O.start=Tick+T::NativeAstGroundOfferLeadTicks;O.expires=O.start+300;
        T::FNativeAstAirSelection Checked;
        if(Joint->bundle()!=B||Clock->tick()!=Tick||!CatchStartSelection32(O,*Def,Checked)||!J3Peer->QueueTraversal(O,B->bound,Tick,nullptr,nullptr,&V.CatchOffer->Dependency))return true;
        V.CatchSequence=O.sequence;V.HangUpOffer=std::move(Saved);
        UE_LOG(LogGP020C,Display,TEXT("GP040_FAR_HOP_CONFIRMED player=%d sequence=%llu preview=%llu start=%llu"),V.PlayerId,
            (unsigned long long)V.CatchSequence,(unsigned long long)Cmd->Confirm,(unsigned long long)V.HangUpOffer->Dependency.start);
        return true;
    }
    void CaptureHopIngress(FPawn32& V,const FSimulationTickParams& Params,const d32::ContactView& Ground){
        namespace T=pwg::traversal;
        namespace F=pwg::field::traversal32;
        using D=d32::terrain::j3::TerrainActionDependency;
        const bool UpEnabled=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Hop"));
        const bool FarEnabled=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FarHop"));
        const bool BackEnabled=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BackHop"));
        if((!UpEnabled&&!BackEnabled)||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"))||
           !V.CatchOffer||V.HangUpOffer||Ground.support.id||Params.TimeStep.bIsResimulating)return;
        const auto* Cmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstHopCheckCmd>();
        const auto* BackCmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstBackHopCheckCmd>();
        const bool Back=BackEnabled&&BackCmd&&BackCmd->Intent==1;
        const auto* DownCmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstHopDownCheckCmd>();
        const bool Up=UpEnabled&&Cmd&&Cmd->HopUp==1;
        const bool Down=UpEnabled&&DownCmd&&DownCmd->HopDown==1;
        const auto* Air=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstInputCmd>();
        const auto* GroundCmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstGroundCheckCmd>();
        if(int(Back)+int(Up)+int(Down)!=1||
           !T::NativeAstHopCommandValid(Cmd?Cmd->HopUp:0,DownCmd?DownCmd->HopDown:0,BackCmd?BackCmd->Intent:0,
               Air!=nullptr,Air?Air->AirCheck:0,Air?Air->DropCheck:0,GroundCmd?GroundCmd->GroundCheck:0))return;
        const auto Old=Solver->traversalAction(V.Key);
        const auto& O=V.CatchOffer->Dependency;
        if(!Old||!Old->ticket.active||Old->ticket.phase!=T::Phase::Attached||Old->ticket.held!=T::bit(T::Role::Front)||
           Old->ticket.plan.sequence!=O.sequence||Old->suspended||!O.targets[0])return;
        const auto B=Joint->bundle();const uint64 Tick=Clock->tick();
        if(!B||O.targets[0]->activation!=B->bound->id||Tick+T::NativeAstGroundOfferLeadTicks>=O.expires||
           V.CatchSequence==MAX_uint64)return;
        const auto* OldDef=V.CatchCatalogue.FindByPredicate([&](const auto& X){return X.Definition.id==O.definition&&X.Definition.revision==O.definitionRevision;});
        if(!OldDef||OldDef->Candidate.ClimbStyle>1||T::NativeAstHangUpAsset(O.asset))return;
        const int SourceSide=OldDef->OutwardSide,Side=Back?-SourceSide:SourceSide;
        const auto* Profile=V.CatchCatalogue.FindByPredicate([&](const auto& X){return X.OutwardSide==Side&&X.Definition.asset==(Back?80:36);});
        if(!Profile)return;
        const auto Pose=Solver->pose(V.Key);const T::Vec2 Center{Pose.p.x,Pose.p.z};
        const auto Coverage=CatchCoverage32(*Profile,Center);
        const T::CapsuleProfile Capsule{Profile->Definition.profile,V.HX,V.HZ,.01};
        const auto Materials=[](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;};
        const auto Field=F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,O.scope,Capsule,Coverage,Materials);
        if(!Field.field||!F::hostFieldSupport(*Field.field,*O.targets[0],*Joint))return;
        const auto Source=Field.field->resolve(*O.targets[0]);const auto SourceRef=Field.field->localRef(*O.targets[0]);
        if(Source.status!=T::Availability::Valid||!SourceRef||!d32::sameRef(*SourceRef,Old->ticket.plan.targets[0]))return;
        // The chooser's type5 entry style describes approach, not the
        // completed rear grip. Require the exact current rear foothold.
        const bool Vault5=Old->definition.asset==5;
        if(Vault5&&!d32::catchmotor::Vault5TerminalBraced32(*Old,*Field.field,*O.targets[0],Capsule,SourceSide))return;
        const uint8 HeldStyle=Vault5?0:OldDef->Candidate.ClimbStyle;
        const T::Vec2 Probe{Source.anchor.x,Source.anchor.z+(Down?-90.:90.)};
        const T::LedgeProfile Ledge{{Capsule.revision,1,Back?300.:56.,0,.99,{0,1}},Capsule,
            std::abs(Profile->Definition.gripOffsets[1].x),-Profile->Definition.gripOffsets[1].z,Side};
        std::vector<T::LedgeTarget> Ordered;
        if(Back){
            // Discover a bounded union using all four authored terminal offsets.
            // This is geometry only: the original chooser below still selects
            // the action, and its own exact profile must pass before any offer.
            for(uint64 Asset:{80,81,82,83}){
                const auto* Variant=V.CatchCatalogue.FindByPredicate([&](const auto& X){
                    return X.OutwardSide==Side&&X.Definition.asset==Asset;
                });
                if(!Variant)return;
                auto ProbeProfile=Ledge;
                ProbeProfile.hangOutwardCm=std::abs(Variant->Definition.gripOffsets[1].x);
                ProbeProfile.hangDownCm=-Variant->Definition.gripOffsets[1].z;
                const auto Q=Field.field->backHopLedges(ProbeProfile,*O.targets[0],Center,512,32,65536,int(Variant->Candidate.ClimbStyle));
                if(Q.status==T::LedgeStatus::NoTarget)continue;
                if(Q.status!=T::LedgeStatus::Ready)return;
                for(const auto& Candidate:Q.targets){
                    if(std::none_of(Ordered.begin(),Ordered.end(),[&](const auto& X){return d32::sameRef(X.ref,Candidate.ref);}))
                        Ordered.push_back(Candidate);
                }
            }
        }else{
            // Enumerate actual rows in the requested direction and held style,
            // before the original chooser selects destination and montage.
            for(uint64 Asset:{36,37,38,39,40,41,42,43,56,57,58,59,60,61}){
                if(T::nativeDownHopAsset(Asset)!=Down||T::nativeVerticalHopSourceStyle(Asset)!=HeldStyle)continue;
                const auto* Variant=V.CatchCatalogue.FindByPredicate([&](const auto& X){
                    return X.OutwardSide==Side&&X.Definition.asset==Asset;
                });
                if(!Variant)return;
                auto ProbeProfile=Ledge;
                ProbeProfile.hangOutwardCm=std::abs(Variant->Definition.gripOffsets[1].x);
                ProbeProfile.hangDownCm=-Variant->Definition.gripOffsets[1].z;
                const auto Q=Field.field->ledges(ProbeProfile,Probe,Center);
                if(Q.status==T::LedgeStatus::NoTarget)continue;
                if(Q.status!=T::LedgeStatus::Ready)return;
                for(const auto& Candidate:Q.targets)
                    if(std::none_of(Ordered.begin(),Ordered.end(),[&](const auto& X){return d32::sameRef(X.ref,Candidate.ref);}))
                        Ordered.push_back(Candidate);
            }
        }
        UE_LOG(LogGP020C,Display,TEXT("GP040_HOP_QUERY player=%d tick=%llu count=%d"),V.PlayerId,(unsigned long long)Tick,int32(Ordered.size()));
        if(Ordered.empty())return;
        std::sort(Ordered.begin(),Ordered.end(),[&](const auto& A,const auto& B){
            const auto DA=std::hypot(A.anchor.x-Center.x,A.anchor.z-Center.z);
            const auto DB=std::hypot(B.anchor.x-Center.x,B.anchor.z-Center.z);
            if(DA!=DB)return DA<DB;
            if(T::featureKey(A.ref)!=T::featureKey(B.ref))return T::featureKey(A.ref)<T::featureKey(B.ref);
            return A.descriptor.parameter<B.descriptor.parameter;
        });
        auto Registry=AuthorityRegistry();
        const auto Receipt=Registry?Joint->capture(std::move(*Registry),uint64_t(V.PlayerId),SelectedTraversalReceipt32()):std::nullopt;
        const auto Obstacles=Receipt?AuthorityCatchObstacles32(Field,Receipt->seed,V.Key,Coverage,
            [&](d32::Key K){return Solver->bindingValid(K);}):std::nullopt;
        auto* Pawn=V.Pawn.Get();
        if(!Obstacles||!Pawn)return;
        for(const auto& Target:Ordered){
            const bool Far=!Back&&std::abs(Target.anchor.z-Source.anchor.z)>110.;
            if((Far&&!FarEnabled)||(!Back&&!VerticalHopTarget32(*Field.field,*O.targets[0],Target.descriptor,Capsule,Side,Center,-1,Down,Far))||
               !F::hostFieldSupport(*Field.field,Target.descriptor,*Joint))continue;
            T::FNativeAstAirSelection Selection;T::EAstAirCapture Status;
            if(Back){
                const auto Interior=Field.field->geometry().interior({Target.anchor.x-Side,Target.anchor.z-Capsule.halfHeightCm},Field.field->view());
                if(Interior==T::Interior::Unknown)continue;
                Status=T::CaptureNativeAstBackHopSelection(*Pawn,FVector(Target.anchor.x,0,Target.anchor.z),FVector(Side,0,0),uint8(Interior==T::Interior::Air),Selection);
            }else{
                const FTransform LastClimb(FRotationMatrix::MakeFromX(FVector(-Side,0,0)).ToQuat(),FVector(Source.anchor.x,0,Source.anchor.z));
                T::FNativeAstHopChooserInput H;
                if(!T::NativeAstHopDegrees(LastClimb,FVector(Target.anchor.x,0,Target.anchor.z),H.HopDegrees))continue;
                const auto Interior=Field.field->geometry().interior({Target.anchor.x-Side,Target.anchor.z-Capsule.halfHeightCm},Field.field->view());
                if(Interior==T::Interior::Unknown)continue;
                H.CurrentClimbStyle=HeldStyle;H.NextClimbStyle=uint8(Interior==T::Interior::Air);
                Status=T::CaptureNativeAstHopSelection(*Pawn,H,FVector(Target.anchor.x,0,Target.anchor.z),FVector(Side,0,0),Selection);
            }
            if(Status!=T::EAstAirCapture::Captured)continue;
            const auto* Def=V.CatchCatalogue.FindByPredicate([&](const auto& X){
                return X.OutwardSide==Side&&(Back?T::NativeAstBackHopAsset(X.Definition.asset):T::NativeAstHopAsset(X.Definition.asset))&&
                    X.Candidate.ParkourType==Selection.ParkourType&&X.Candidate.Montage==Selection.Montage;
            });
            if(!Def||(!Back&&T::nativeDownHopAsset(Def->Definition.asset)!=Down)||Selection.InState!=Def->Candidate.InState||Selection.OutState!=Def->Candidate.OutState||
                Selection.StartTime>=Def->Warp.WindowEnd||Selection.Rate!=1.)continue;
            const T::CapsuleProfile SelectedCapsule{Def->Definition.profile,V.HX,V.HZ,.01};
            const auto Selected=F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,O.scope,SelectedCapsule,Coverage,Materials);
            if(!Selected.field||!(Back?BackHopTarget32(*Selected.field,*O.targets[0],Target.descriptor,SelectedCapsule,*Def,Center):
                VerticalHopTarget32(*Selected.field,*O.targets[0],Target.descriptor,SelectedCapsule,Side,Center,Def->Candidate.ClimbStyle,Down,Far)))continue;
            const T::Vec2 SelectedHang{Target.anchor.x+Def->Definition.gripOffsets[1].x,Target.anchor.z+Def->Definition.gripOffsets[1].z};
            const auto SelectedObstacles=AuthorityCatchObstacles32(Selected,Receipt->seed,V.Key,Coverage,
                [&](d32::Key K){return Solver->bindingValid(K);});
            if(!SelectedObstacles)continue;
            if(Back){
                if(SelectedObstacles->sweep(SelectedCapsule,SelectedHang,SelectedHang,{},0.,true)!=T::Availability::Valid)continue;
            }else{
                // instant sweep explicitly refuses nonzero paths. This is
                // only the exact current two-capsule geometric preflight;
                // scheduled start still proves the full authored root path.
                if(SelectedObstacles->sweepFrozenCapsulePair(SelectedCapsule,Center,SelectedHang)!=T::Availability::Valid||
                   T::sweepCapsulePath(Selected.field->view(),SelectedCapsule,{{Center,0},{SelectedHang,0}},Selected.field->geometry(),1).evidence.status!=T::Availability::Valid)continue;
            }
            D Offer;Offer.scope=O.scope;Offer.sequence=V.CatchSequence+1;Offer.predecessor=O.sequence;
            Offer.start=Tick+T::NativeAstGroundOfferLeadTicks;Offer.expires=Offer.start+300;
            Offer.definition=Def->Definition.id;Offer.definitionRevision=Def->Definition.revision;Offer.asset=Def->Definition.asset;
            Offer.assetRevision=Def->Definition.assetRevision;Offer.profile=Def->Definition.profile;
            Offer.targets[unsigned(T::Role::Front)]=Target.descriptor;Offer.targets[unsigned(T::Role::Support)]=O.targets[0];
            Offer.initial=d32::terrain::j3::TerrainStartClip{Selection.Section,Selection.StartTime,Selection.Rate};
            T::FNativeAstAirSelection Checked;
            if(Joint->bundle()!=B||Clock->tick()!=Tick||!CatchStartSelection32(Offer,*Def,Checked))return;
            if(Far){
                // Save Long Parkour Result: capture the real chooser result
                // without scheduling a successor or replacing the held grip.
                Offer.start=Tick;Offer.expires=std::min(Tick+180,O.expires);
                if(!J3Peer->SendReachPreview(Offer,O,B->bound,Tick))return;
                ClearReachOffer(V);
                V.CatchSequence=Offer.sequence;V.ReachOffer=FPawn32::FCatchOffer{Offer,Selection};
                UE_LOG(LogGP020C,Display,TEXT("GP040_FAR_HOP_PREVIEW player=%d sequence=%llu previous=%llu tick=%llu expires=%llu type=%u"),
                    V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)O.sequence,(unsigned long long)Tick,(unsigned long long)Offer.expires,unsigned(Offer.asset));
                return;
            }
            if(!J3Peer->QueueTraversal(Offer,B->bound,Tick,nullptr,nullptr,&O))return;
            ClearReachOffer(V);
            V.CatchSequence=Offer.sequence;V.HangUpOffer=FPawn32::FCatchOffer{Offer,Selection};
            UE_LOG(LogGP020C,Display,TEXT("GP040_HOP_INGRESS player=%d sequence=%llu previous=%llu tick=%llu start=%llu type=%u rise=%.3f"),
                V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)O.sequence,(unsigned long long)Tick,
                (unsigned long long)Offer.start,unsigned(Offer.asset),Target.anchor.z-Source.anchor.z);
            return;
        }
    }
    static bool NativeAstGroundEdge32(const FSimulationTickParams& Params){
        const auto& Input=Params.StartState.InputCmd.InputCollection;
        const auto* G=Input.FindDataByType<FPWGv3AstGroundCheckCmd>();
        if(!G||G->GroundCheck!=1)return false;
        const auto* A=Input.FindDataByType<FPWGv3AstInputCmd>();
        const auto* Up=Input.FindDataByType<FPWGv3AstHopCheckCmd>();
        const auto* Down=Input.FindDataByType<FPWGv3AstHopDownCheckCmd>();
        const auto* Back=Input.FindDataByType<FPWGv3AstBackHopCheckCmd>();
        const auto* Reach=Input.FindDataByType<FPWGv3AstReachCmd>();
        return pwg::traversal::NativeAstGroundCommandValid(
            G->GroundCheck,A!=nullptr,A?A->AirCheck:0,A?A->DropCheck:0,
            Up?Up->HopUp:0,Down?Down->HopDown:0,Back?Back->Intent:0,
            Reach&&Reach->Confirm!=0);
    }
    static bool NativeAstLowerDropEdge32(const FSimulationTickParams& Params){
        const auto& Input=Params.StartState.InputCmd.InputCollection;
        const auto* A=Input.FindDataByType<FPWGv3AstInputCmd>();
        const auto* G=Input.FindDataByType<FPWGv3AstGroundCheckCmd>();
        const auto* Up=Input.FindDataByType<FPWGv3AstHopCheckCmd>();
        const auto* Down=Input.FindDataByType<FPWGv3AstHopDownCheckCmd>();
        const auto* Back=Input.FindDataByType<FPWGv3AstBackHopCheckCmd>();
        const auto* Reach=Input.FindDataByType<FPWGv3AstReachCmd>();
        return pwg::traversal::NativeAstLowerDropCommandValid(
            A!=nullptr,A?A->AirCheck:0,A?A->DropCheck:0,G?G->GroundCheck:0,
            Up?Up->HopUp:0,Down?Down->HopDown:0,Back?Back->Intent:0,
            Reach?Reach->Direction:0,Reach?Reach->Confirm:0);
    }
    void CaptureHangUpIngress(FPawn32& V,const FSimulationTickParams& Params,const d32::ContactView& Ground,bool LocalBasin=false){
        namespace T=pwg::traversal;
        namespace F=pwg::field::traversal32;
        using D=d32::terrain::j3::TerrainActionDependency;
        // On the integrated profile use the same validated, bound field and
        // existing AST hang action, not the old fixed showcase obstacle.
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HangUp"))||
           (!LocalBasin&&!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"))&&
            !PWGv3ManualR3::IntegratedTerrainRequested())||
           !V.CatchOffer||V.HangUpOffer||Ground.support.id||Params.TimeStep.bIsResimulating)return;
        if(!NativeAstGroundEdge32(Params))return;
        const auto Old=Solver->traversalAction(V.Key);
        const auto& O=V.CatchOffer->Dependency;
        if(!Old||!Old->ticket.active||Old->ticket.phase!=T::Phase::Attached||Old->ticket.plan.sequence!=O.sequence||
           Old->suspended||T::NativeAstHangUpAsset(O.asset)||!O.targets[0])return;
        const auto B=Joint->bundle();const uint64 Tick=Clock->tick();
        if(!B||O.targets[0]->activation!=B->bound->id||Tick+T::NativeAstGroundOfferLeadTicks>=O.expires||
           V.CatchSequence==MAX_uint64)return;
        const auto* OldDef=V.CatchCatalogue.FindByPredicate([&](const auto& X){return X.Definition.id==O.definition&&X.Definition.revision==O.definitionRevision;});
        if(!OldDef)return;
        const int Side=OldDef->OutwardSide;
        const bool Vault5=Old->definition.asset==5;
        const uint8 Style=Vault5?0:OldDef->Candidate.ClimbStyle;
        const auto* Def=V.CatchCatalogue.FindByPredicate([&](const auto& X){return X.OutwardSide==Side&&X.Candidate.ParkourType==25+Style;});
        if(!Def)return;
        const auto Pose=Solver->pose(V.Key);const T::Vec2 Center{Pose.p.x,Pose.p.z};
        UE_LOG(LogGP020C,Display,TEXT("GP040_HANG_REQUEST player=%d tick=%llu previous=%llu x=%.3f z=%.3f"),
            V.PlayerId,(unsigned long long)Tick,(unsigned long long)O.sequence,Center.x,Center.z);
        auto Deny=[&](const TCHAR* Why){UE_LOG(LogGP020C,Display,TEXT("GP040_HANG_REFUSE player=%d tick=%llu reason=%s"),V.PlayerId,(unsigned long long)Tick,Why);};
        const T::CapsuleProfile Capsule{Def->Definition.profile,V.HX,V.HZ,.01};
        const T::FeatureCoverage Coverage=LocalBasin?GuidedBasinCatchCoverage32(*Def,Center):
            T::FeatureCoverage{{Center.x-300,Center.z-300},{Center.x+300,Center.z+300}};
        const auto Field=F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,O.scope,Capsule,Coverage,
            [](const pwg::field::Material& M){return M.solid?uint64(M.traversal):0;},LocalBasin);
        if(!Field.field||!F::hostFieldSupport(*Field.field,*O.targets[0],*Joint)){Deny(TEXT("support"));return;}
        const auto Ref=Field.field->localRef(*O.targets[0]);
        if(!Ref||!d32::sameRef(*Ref,Old->ticket.plan.targets[0])){Deny(TEXT("front_identity"));return;}
        if(Vault5&&!d32::catchmotor::Vault5TerminalBraced32(*Old,*Field.field,*O.targets[0],Capsule,Side)){Deny(TEXT("vault5_terminal_braced"));return;}
        const auto Measure=T::measureGroundObstacle(*Field.field,*O.targets[0],Center,Capsule);
        const auto Landing=HangUpLanding32(*Field.field,*O.targets[0],Capsule,*Def,Center);
        if(!Landing||Measure.status!=T::Availability::Valid){Deny(TEXT("landing"));return;}
        if(LocalBasin){
            if(!GuidedBasinAstOfferMatches32(V,O)){Deny(TEXT("local_landing_owner"));return;}
        }else{
            auto Registry=AuthorityRegistry();
            const auto Receipt=Registry?Joint->capture(std::move(*Registry),uint64_t(V.PlayerId),SelectedTraversalReceipt32()):std::nullopt;
            const auto Obstacles=Receipt?AuthorityCatchObstacles32(Field,Receipt->seed,V.Key,Coverage,
                [&](d32::Key K){return Solver->bindingValid(K);}):std::nullopt;
            if(!Obstacles||Obstacles->sweep(Capsule,*Landing,*Landing,{},0.,true)!=T::Availability::Valid){Deny(TEXT("landing_inventory"));return;}
        }
        auto* Pawn=V.Pawn.Get();if(!Pawn)return;
        T::FNativeAstGroundChooserInput G;G.bFromHang=true;G.WallHeight=Measure.heightCm;G.WallDepth=Measure.depthCm;
        G.LedgeType=2;G.NextClimbStyle=Style;G.CharacterMovementSpeed=FMath::Abs(double(Pose.v.x));
        T::FNativeAstAirSelection Selection;
        const auto Status=T::CaptureNativeAstHangUpSelection(*Pawn,G,FVector(Measure.front.x,0,Measure.front.z),FVector(Side,0,0),Selection);
        UE_LOG(LogGP020C,Display,TEXT("GP040_HANG_SELECT player=%d tick=%llu status=%d type=%u height=%.3f depth=%.3f landing=(%.3f,%.3f) pose=%.6f"),
            V.PlayerId,(unsigned long long)Tick,int32(Status),unsigned(Selection.ParkourType),Measure.heightCm,Measure.depthCm,Landing->x,Landing->z,Selection.StartTime);
        if(Status!=T::EAstAirCapture::Captured||Selection.ParkourType!=Def->Candidate.ParkourType||
           Selection.Montage!=Def->Candidate.Montage||Selection.InState!=Def->Candidate.InState||
           Selection.OutState!=Def->Candidate.OutState||Selection.StartTime>=Def->Warp.WindowStart){Deny(TEXT("selection"));return;}
        D Offer;Offer.scope=O.scope;Offer.sequence=V.CatchSequence+1;
        Offer.start=Tick+(LocalBasin?1:T::NativeAstGroundOfferLeadTicks);Offer.expires=Offer.start+300;
        Offer.definition=Def->Definition.id;Offer.definitionRevision=Def->Definition.revision;Offer.asset=Def->Definition.asset;
        Offer.assetRevision=Def->Definition.assetRevision;Offer.profile=Def->Definition.profile;Offer.targets[0]=O.targets[0];
        Offer.initial=d32::terrain::j3::TerrainStartClip{Selection.Section,Selection.StartTime,Selection.Rate};
        T::FNativeAstAirSelection Checked;
        if(Joint->bundle()!=B||Clock->tick()!=Tick||!CatchStartSelection32(Offer,*Def,Checked)||
           (LocalBasin?!GuidedBasinAstOfferMatches32(V,Offer):!J3Peer->QueueTraversal(Offer,B->bound,Tick,nullptr,nullptr,&O))){
            Deny(TEXT("offer"));return;
        }
        V.CatchSequence=Offer.sequence;V.HangUpOffer=FPawn32::FCatchOffer{Offer,Selection};
        UE_LOG(LogGP020C,Display,TEXT("GP040_HANG_INGRESS player=%d sequence=%llu previous=%llu tick=%llu start=%llu type=%u"),
            V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)O.sequence,(unsigned long long)Tick,(unsigned long long)Offer.start,unsigned(Offer.asset));
    }
    // Scoped Vault11 from the original authenticated grounded CheckParkour.
    // No alternative chooser, synthetic request, pose or clip substitution.
    bool CaptureVaultIngress(FPawn32& V,const FSimulationTickParams& Params,d32::Input& In,
                            const d32::ContactView& Ground,int Side){
        namespace T=pwg::traversal;namespace F=pwg::field::traversal32;namespace O=d32::vaultowner;namespace W=d32::terrain::j3::traversalwire;
        const bool Vault11=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault11"));
        const bool Vault6=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault6"));
        const bool VaultRun=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VaultRun"));
        const bool Vault5=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault5"));
        const bool GaitAudit=VaultRun&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VaultRunGaitAudit"));
        if(int(Vault11)+int(Vault6)+int(VaultRun)+int(Vault5)!=1||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundMotor"))||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchMotor"))||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchPresentation"))||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture")))return false;
        const auto Pose=Solver->pose(V.Key);
        const bool Walk=VaultRun&&std::abs(-Side*Pose.v.x-165.)<5.;
        const bool StaticVault=SelectedTraversalReceipt32()==d32::wire::TraversalReceipt::Version2Owners;
        if(StaticVault&&(!VaultRun||!NativeObjectContract))return false;
        const auto VaultRoster=J3Roster();
        const O::VaultInventoryAdmission VaultAdmission=StaticVault?O::VaultInventoryAdmission{NativeObjectContract.get(),&VaultRoster}:O::VaultInventoryAdmission{};
        const auto* Def=V.CatchCatalogue.FindByPredicate([&](const auto& X){return Vault5?
            X.OutwardSide==-Side&&bool(X.Vault5)&&X.Definition.asset==5:
            X.OutwardSide==Side&&(VaultRun?bool(X.VaultRun)&&X.Definition.asset==(Walk?12:14):bool(X.Vault11)&&X.Definition.asset==(Vault6?6:11));});
        if(!Def||V.CatchSequence==MAX_uint64)return false;
        const auto B=Joint->bundle();const uint64 Tick=Clock->tick();
        const T::Vec2 Center{Pose.p.x,Pose.p.z};
        if(!B||(!VaultRun&&std::hypot(Pose.v.x,Pose.v.z)>1.))return false;
        T::CapsuleProfile Cap{Def->Definition.profile,V.HX,V.HZ,.01};
        const T::FeatureCoverage Coverage=VaultRun?VaultRunCoverage32():T::FeatureCoverage{{Center.x-300,Center.z-300},{Center.x+300,Center.z+300}};
        const T::Scope Scope{B->bound->id.content.request.world,Epoch,uint64(V.PlayerId),uint64(V.PawnEpoch)};
        auto Field=F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,Scope,Cap,Coverage,
            [](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;});
        auto Registry=AuthorityRegistry();
        const auto Receipt=Registry?Joint->capture(std::move(*Registry),uint64_t(V.PlayerId),SelectedTraversalReceipt32()):std::nullopt;
        const auto Closure=VaultGeometry(B->bound);
        if(!Field.field||!Receipt||!Closure||!Closure->matches(*Receipt)||(StaticVault&&!NativeObjectReceiptMatches32(*Receipt,uint64(V.PlayerId))))return false;
        auto Binding=[&](d32::Key K){return Solver->bindingValid(K);};
        const auto Inventory=O::Inventory11(Field,Receipt->seed,V.Key,Ground,Coverage,Binding,VaultAdmission);
        if(!Inventory)return false;
        auto Probe=Walk?O::Probe11<12>(*Field.field,*Inventory,Cap,Side):GaitAudit?O::Probe11<14,true>(*Field.field,*Inventory,Cap,Side):
            VaultRun?O::Probe11<14>(*Field.field,*Inventory,Cap,Side):Vault6?O::Probe11<6>(*Field.field,*Inventory,Cap,Side):Vault5?O::Probe11<5>(*Field.field,*Inventory,Cap,Side):O::Probe11(*Field.field,*Inventory,Cap,Side);
        // Width is measured by the same native probe, not guessed from the selected clip.
        if(Walk&&!Probe)Probe=O::Probe11<8>(*Field.field,*Inventory,Cap,Side);
        // Thin moving rows need their own measured 20cm probe for the
        // read-only native gait audit. Never use the observation-only
        // envelope for a motor offer; GaitAudit returns before admission.
        if(GaitAudit&&!Walk&&!Probe)Probe=O::Probe11<9,true>(*Field.field,*Inventory,Cap,Side);
        if(VaultRun&&!Walk&&!Probe)Probe=O::Probe11<9>(*Field.field,*Inventory,Cap,Side);
        if(VaultRun&&!Walk&&!Probe)Probe=O::Probe11<10>(*Field.field,*Inventory,Cap,Side);
        if(!Probe){
            if(GaitAudit)UE_LOG(LogGP020C,Display,TEXT("GP040_VAULTRUN_GAIT_AUDIT player=%d tick=%llu probe=0 x=%.6f z=%.6f vx=%.6f vz=%.6f intent=%.6f"),
                V.PlayerId,(unsigned long long)Tick,Pose.p.x,Pose.p.z,Pose.v.x,Pose.v.z,In.targetX);
            if(Vault5)UE_LOG(LogGP020C,Display,TEXT("GP040_VAULT5_INGRESS_DENY player=%d tick=%llu reason=existing_probe"),V.PlayerId,(unsigned long long)Tick);
            return GaitAudit||Vault5; // original jump remains available; no substitute offer
        }
        // Same lead envelope as full proof; no selector outside it.
        if(Walk&&!GaitAudit&&!O::WalkLeadEntry(Side*(Center.x-Probe->measured.frontPoint.x),
            T::NativeAstGroundOfferLeadTicks))return false;
        auto* Pawn=V.Pawn.Get();if(!Pawn)return true;
        const auto& M=Probe->measured;
        T::FNativeAstGroundChooserInput G;G.WallHeight=M.wallHeightCm;G.WallDepth=M.wallDepthCm;G.VaultHeight=M.vaultHeightCm;
        G.CharacterMovementSpeed=std::abs(double(Pose.v.x));G.LedgeType=1;G.NextClimbStyle=Probe->style;
        T::FNativeAstAirSelection S;
        const auto Status=T::CaptureNativeAstGroundSelection(*Pawn,G,FVector(M.frontPoint.x,0,M.frontPoint.z),FVector(Side,0,0),S);
        UE_LOG(LogGP020C,Display,TEXT("GP040_VAULT11_SELECT player=%d tick=%llu status=%d type=%u style=%u in=%u out=%u pose_start=%.17g speed=%.6f"),
            V.PlayerId,(unsigned long long)Tick,int32(Status),unsigned(S.ParkourType),unsigned(S.ClimbStyle),unsigned(S.InState),unsigned(S.OutState),S.StartTime,G.CharacterMovementSpeed);
        if(GaitAudit){
            // Observation only: this branch cannot enqueue or start any Vault,
            // irrespective of the selected montage or pose-search sample.
            UE_LOG(LogGP020C,Display,TEXT("GP040_VAULTRUN_GAIT_AUDIT player=%d tick=%llu probe=1 status=%d type=%u style=%u in=%u out=%u section=%llu pose=%.17g rate=%.17g x=%.6f z=%.6f vx=%.6f vz=%.6f intent=%.6f reach=%.6f height=%.6f depth=%.6f"),
                V.PlayerId,(unsigned long long)Tick,int32(Status),unsigned(S.ParkourType),unsigned(S.ClimbStyle),unsigned(S.InState),unsigned(S.OutState),
                (unsigned long long)S.Section,S.StartTime,S.Rate,Pose.p.x,Pose.p.z,Pose.v.x,Pose.v.z,In.targetX,
                Side*(Center.x-M.frontPoint.x),M.wallHeightCm,M.wallDepthCm);
            return true;
        }
        if(Status!=T::EAstAirCapture::Captured||(StaticVault&&!d32::terrain::j3::vaultRunAsset(S.ParkourType)))return true;
        if(VaultRun){
            Def=V.CatchCatalogue.FindByPredicate([&](const auto& X){return X.OutwardSide==Side&&X.VaultRun&&X.Definition.asset==S.ParkourType;});
            if(!Def||!O::SelectionRun(*Def->VaultRun,S)){
                UE_LOG(LogGP020C,Display,TEXT("GP040_VAULTRUN_OFFER_DENY player=%d tick=%llu reason=selection pose=%.17g"),
                    V.PlayerId,(unsigned long long)Tick,S.StartTime);
                return true;
            }
            // Geometry used to select the montage is not a trusted profile for a different asset.
            // Rebind on a distinct chosen asset even if the capability revision is equal.
            if(Def->Definition.profile!=Cap.revision||S.ParkourType!=(Walk?12:14)){
                Cap.revision=Def->Definition.profile;
                Field=F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,Scope,Cap,Coverage,
                    [](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;});
                if(!Field.field||Joint->bundle()!=B||Clock->tick()!=Tick)return true;
                const auto SelectedInventory=O::Inventory11(Field,Receipt->seed,V.Key,Ground,Coverage,Binding,VaultAdmission);
                if(!SelectedInventory)return true;
                Probe=S.ParkourType==7?O::Probe11<7>(*Field.field,*SelectedInventory,Cap,Side):S.ParkourType==8?O::Probe11<8>(*Field.field,*SelectedInventory,Cap,Side):S.ParkourType==9?O::Probe11<9>(*Field.field,*SelectedInventory,Cap,Side):S.ParkourType==10?O::Probe11<10>(*Field.field,*SelectedInventory,Cap,Side):S.ParkourType==12?O::Probe11<12>(*Field.field,*SelectedInventory,Cap,Side):S.ParkourType==13?O::Probe11<13>(*Field.field,*SelectedInventory,Cap,Side):S.ParkourType==15?O::Probe11<15>(*Field.field,*SelectedInventory,Cap,Side):O::Probe11<14>(*Field.field,*SelectedInventory,Cap,Side);
                if(!Probe||Probe->style!=S.ClimbStyle)return true;
            }
        }else if(Vault5){
            if(!d32::vaultbraced::Selection5(*Def->Vault5,S)||Probe->style!=S.ClimbStyle){
                UE_LOG(LogGP020C,Display,TEXT("GP040_VAULT5_INGRESS_DENY player=%d tick=%llu reason=selection pose=%.17g"),V.PlayerId,(unsigned long long)Tick,S.StartTime);
                return true;
            }
        }
        else if(!O::SelectionVault(*Def->Vault11,S))return true;
        const auto Start=Tick+T::NativeAstGroundOfferLeadTicks;
        // The selected Vault6/11 and moving Vault rows already use the
        // exact owner proof shared by VaultRouteGraph. Try only that row;
        // never infer an opposite edge or another montage from geometry.
        // No graph is retained across frames. The graph is a candidate,
        // not an additional movement policy: if the local projection is
        // unavailable, only the unchanged proof of the SAME selected
        // action may admit ordinary ingress; no graph edge is claimed.
        const bool GraphContract=!Vault5&&(VaultRun?bool(Def->VaultRun):bool(Def->Vault11));
        std::optional<d32::terrain::j3::TerrainActionDependency> Offer;
        if(Vault5){
            const auto Draft=d32::vaultbraced::Draft5(*Def->Vault5,S,*Field.field,Probe->front,V.CatchSequence+1,Start,Start+300);
            if(Draft&&RegisteredVault5Proof32(*Def->Vault5,*Draft,*Closure,Field,Receipt->seed,V.Key,Ground,Cap,Coverage,Binding))Offer=Draft;
        }
        if(GraphContract){
            const double GraphStart=FPlatformTime::Seconds();
            const auto Graph=VaultRun?
                O::VaultRouteGraph::fromSelection(*Def->VaultRun,S,Probe->front,V.CatchSequence+1,Start,Start+300,*Closure,Field,
                    Receipt->seed,V.Key,Ground,Cap,Coverage,Binding,VaultAdmission):
                O::VaultRouteGraph::fromSelection(*Def->Vault11,S,Probe->front,V.CatchSequence+1,Start,Start+240,*Closure,Field,
                    Receipt->seed,V.Key,Ground,Cap,Coverage,Binding);
            if(Graph&&Graph->terrainFreshness(Field)==T::GraphFreshness::Current)Offer=Graph->offer();
            if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CapabilityMetrics")))
                UE_LOG(LogGP020C,Display,TEXT("GP040_VAULT_GRAPH player=%d tick=%llu asset=%u profile=%llu valid=%d nodes=%u edges=%u deps=%u query_ms=%.6f"),
                    V.PlayerId,(unsigned long long)Tick,unsigned(S.ParkourType),(unsigned long long)Cap.revision,
                    int32(bool(Offer)),Graph?2u:0u,Graph?1u:0u,Graph?unsigned(Graph->edge().dependencies.size()):0u,
                    (FPlatformTime::Seconds()-GraphStart)*1000.);
        }
        if(!Offer&&!Vault5){
            Offer=VaultRun?O::OfferRun(*Def->VaultRun,S,Probe->front,V.CatchSequence+1,Start,Start+300,*Closure,Field,
                Receipt->seed,V.Key,Ground,Cap,Coverage,Binding,VaultAdmission):O::OfferVault(*Def->Vault11,S,Probe->front,V.CatchSequence+1,Start,Start+240,*Closure,Field,
                Receipt->seed,V.Key,Ground,Cap,Coverage,Binding);
        }
        if(VaultRun&&!Offer){
            const auto draft=O::RunDependency(*Def->VaultRun,*Field.field,Probe->front,Field.capsuleCenter,Cap,
                V.CatchSequence+1,Start,Start+300,S.StartTime);
            const TCHAR* Why=TEXT("draft");
            if(draft)O::ProveRun(*Def->VaultRun,*draft,*Closure,Field,Receipt->seed,V.Key,Ground,Cap,Coverage,Binding,&Why,false,VaultAdmission);
            UE_LOG(LogGP020C,Display,TEXT("GP040_VAULTRUN_OFFER_DENY player=%d tick=%llu reason=%s pose=%.17g reach=%.6f"),
                V.PlayerId,(unsigned long long)Tick,Why,S.StartTime,Side*(Center.x-Probe->measured.frontPoint.x));
        }
        std::optional<W::StaticVaultWitness> VaultWitness;
        if(Offer&&StaticVault)VaultWitness=W::StaticVaultWitness::prove(*Offer,*Def->VaultRun,*Closure,*NativeObjectContract,
            *Receipt,VaultRoster,uint64(V.PlayerId),Field,Coverage,Ground,Binding);
        if(!Offer||(StaticVault&&!VaultWitness)||Joint->bundle()!=B||Clock->tick()!=Tick||
           !J3Peer->QueueTraversal(*Offer,B->bound,Tick,nullptr,VaultWitness?&*VaultWitness:nullptr)){
            UE_LOG(LogGP020C,Display,TEXT("GP040_VAULT11_INGRESS_DENY player=%d tick=%llu reason=proof_or_queue"),V.PlayerId,(unsigned long long)Tick);
            return true;
        }
        V.CatchSequence=Offer->sequence;V.CatchOffer=FPawn32::FCatchOffer{*Offer,S,In.jump};V.CatchLastRequest=Tick;
        In.jump=0;if(!VaultRun){In.targetX=0;In.active=false;}
        UE_LOG(LogGP020C,Display,TEXT("GP040_VAULT11_INGRESS player=%d sequence=%llu tick=%llu start=%llu side=%d x=%.3f z=%.3f"),
            V.PlayerId,(unsigned long long)Offer->sequence,(unsigned long long)Tick,(unsigned long long)Start,Side,Center.x,Center.z);
        return true;
    }
    // Original CheckParkour branch 0EFD89FF else -> E4563B9C.
    // Called only for a complete negative ordinary ledge query. No generic
    // fallback after a denied chooser, ACK or an incomplete geometry view.
    void CaptureVerticalStartIngress(FPawn32& V,const FSimulationTickParams& Params,d32::Input& In,
            const d32::ContactView& Ground,int Side){
        namespace T=pwg::traversal;namespace F=pwg::field::traversal32;
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VerticalRun"))||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundMotor"))||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchMotor"))||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchPresentation"))||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"))||
           V.CatchSequence==MAX_uint64)return;
        const auto B=Joint->bundle();const uint64 Tick=Clock->tick();
        const auto Pose=Solver->pose(V.Key);const T::Vec2 Center{Pose.p.x,Pose.p.z};
        const auto* Sync=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        auto Deny=[&](const TCHAR* Gate){
            UE_LOG(LogGP020C,Display,TEXT("GP040_VERTICAL_INGRESS_DENY player=%d tick=%llu gate=%s x=%.5f z=%.5f vx=%.5f facing_x=%.6f side=%d"),
                V.PlayerId,(unsigned long long)Tick,Gate,Center.x,Center.z,double(Pose.v.x),
                Sync?Sync->GetOrientation_WorldSpace().Vector().X:0.,Side);
        };
        if(!B||!Sync||Sync->GetOrientation_WorldSpace().Vector().X*(-Side)<.99){Deny(TEXT("facing_or_bundle"));return;}
        const T::Scope Scope{B->bound->id.content.request.world,Epoch,uint64(V.PlayerId),uint64(V.PawnEpoch)};
        const T::FeatureCoverage Coverage{{Center.x-400,Center.z-400},{Center.x+400,Center.z+400}};
        auto Registry=AuthorityRegistry();
        const auto Receipt=Registry?Joint->capture(std::move(*Registry),uint64_t(V.PlayerId),SelectedTraversalReceipt32()):std::nullopt;
        if(!Receipt){Deny(TEXT("receipt"));return;}
        auto Binding=[&](d32::Key K){return Solver->bindingValid(K);};
        const auto Materials=[](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;};
        const T::FNativeAstCatchDefinition* Def=nullptr;
        std::optional<T::VerticalWallProbe> Wall;
        for(uint64 Type:{uint64(85),uint64(84)}){
            const auto* Candidate=V.CatchCatalogue.FindByPredicate([&](const auto& X){return X.VerticalStart&&X.OutwardSide==Side&&X.Definition.asset==Type;});
            if(!Candidate){Deny(TEXT("catalogue"));return;}
            const T::CapsuleProfile Cap{Candidate->Definition.profile,V.HX,V.HZ,.01};
            const auto Field=F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,Scope,Cap,Coverage,Materials);
            const auto Inventory=AuthorityCatchObstacles32(Field,Receipt->seed,V.Key,Coverage,Binding);
            if(!Inventory){Deny(TEXT("inventory"));return;}
            auto Probe=d32::verticalowner::probe(Field,*Inventory,Receipt->seed,V.Key,Ground,Pose,Cap,Side);
            if(!Probe||!Probe->wall){Deny(TEXT("wall_probe"));return;}
            if(Type!=(Probe->far?84:85))continue;
            if(!F::hostFieldSupport(*Field.field,*Probe->wall,*Joint)){Deny(TEXT("support"));return;}
            Wall=std::move(Probe);Def=Candidate;break;
        }
        if(!Def||!Wall){Deny(TEXT("definition"));return;}
        auto* Pawn=V.Pawn.Get();if(!Pawn){Deny(TEXT("pawn"));return;}
        T::FNativeAstVerticalChooserInput Input;Input.bFar=Wall->far;
        T::FNativeAstAirSelection Selection;
        const auto Status=T::CaptureNativeAstVerticalStartSelection(*Pawn,Input,
            FVector(Wall->frontLocation.x,0,Wall->frontLocation.z),FVector(Side,0,0),Selection);
        UE_LOG(LogGP020C,Display,TEXT("GP040_VERTICAL_SELECT player=%d tick=%llu status=%d type=%u expected=%llu far=%d start=%.9f branch=(%.9f,%.9f) warp_end=%.9f"),
            V.PlayerId,(unsigned long long)Tick,int32(Status),unsigned(Selection.ParkourType),
            (unsigned long long)Def->Definition.asset,int32(Wall->far),Selection.StartTime,
            Def->VerticalStart->BranchStart,Def->VerticalStart->BranchEnd,Def->Warp.WindowEnd);
        if(Status!=T::EAstAirCapture::Captured||Selection.Montage!=Def->Candidate.Montage||
           Selection.ParkourType!=Def->Definition.asset||Selection.StartTime<Def->VerticalStart->BranchStart||
           Selection.StartTime>Def->VerticalStart->BranchEnd||Selection.StartTime>=Def->Warp.WindowEnd){Deny(TEXT("selection"));return;}
        d32::verticalowner::Offer Offer;Offer.scope=Scope;Offer.sequence=V.CatchSequence+1;
        Offer.start=Tick+T::NativeAstGroundOfferLeadTicks;Offer.expires=Offer.start+300;
        Offer.definition=Def->Definition.id;Offer.definitionRevision=Def->Definition.revision;Offer.asset=Def->Definition.asset;
        Offer.assetRevision=Def->Definition.assetRevision;Offer.profile=Def->Definition.profile;Offer.targets[0]=*Wall->wall;
        Offer.initial=d32::terrain::j3::TerrainStartClip{Selection.Section,Selection.StartTime,Selection.Rate};
        T::FNativeAstAirSelection Checked;
        if(!CatchStartSelection32(Offer,*Def,Checked)||Joint->bundle()!=B||Clock->tick()!=Tick||
           !J3Peer->QueueTraversal(Offer,B->bound,Tick)){Deny(TEXT("clip_or_queue"));return;}
        V.CatchSequence=Offer.sequence;V.CatchOffer=FPawn32::FCatchOffer{Offer,Selection,In.jump};V.CatchLastRequest=Tick;
        In.jump=0;
        UE_LOG(LogGP020C,Display,TEXT("GP040_VERTICAL_INGRESS player=%d sequence=%llu tick=%llu type=%llu start=%llu"),
            V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Tick,(unsigned long long)Offer.asset,(unsigned long long)Offer.start);
    }
    // Original wall-run notify seam. Queue one immutable success offer
    // using the completed native frame at the authored CheckLedge crossing.
    // The existing J3 ACK and actual scheduled motor admission remain required.
    void CaptureVerticalSuccessIngress(FPawn32& V,const FSimulationTickParams& Params,const d32::ContactView& Ground){
        namespace T=pwg::traversal;namespace F=pwg::field::traversal32;namespace O=d32::verticalowner;
        if(!V.CatchOffer||V.HangUpOffer||Ground.support.id||Params.TimeStep.bIsResimulating||
           !Joint||!JointInteractive()||Joint->busy()||!J3Peer||!Solver||!Clock||
           V.CatchSequence==MAX_uint64)return;
        const auto Old=Solver->traversalAction(V.Key);
        const auto& Source=V.CatchOffer->Dependency;
        const auto* StartDef=V.CatchCatalogue.FindByPredicate([&](const auto& X){
            return X.VerticalStart&&X.Definition.id==Source.definition&&X.Definition.revision==Source.definitionRevision;
        });
        if(!Old||!StartDef||!Source.targets[0]||Old->ticket.plan.sequence!=Source.sequence||
           !O::checkCrossedNow(*StartDef,*Old))return;
        const auto B=Joint->bundle();const uint64 Tick=Clock->tick();
        const uint64 Start=Tick+O::SuccessLeadTicks;
        const auto& P=*StartDef->VerticalStart;
        if(!B||Source.targets[0]->activation!=B->bound->id||Start>=Source.expires||
           Old->clip.position+double(O::SuccessLeadTicks)*Old->clip.rate/60.>P.BlendEnd)return;
        const int Side=StartDef->OutwardSide;
        const auto Pose=Solver->pose(V.Key);const T::Vec2 Center{Pose.p.x,Pose.p.z};
        const double AttachZ=Center.z+*P.Warp.VerticalCheckAttachZ;
        const T::FeatureCoverage Coverage{{Center.x-400,Center.z-400},{Center.x+400,Center.z+400}};
        auto Registry=AuthorityRegistry();
        const auto Receipt=Registry?Joint->capture(std::move(*Registry),uint64_t(V.PlayerId),SelectedTraversalReceipt32()):std::nullopt;
        if(!Receipt)return;
        auto Binding=[&](d32::Key K){return Solver->bindingValid(K);};
        const auto Materials=[](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;};
        std::optional<T::LedgeTarget> Target;const T::FNativeAstCatchDefinition* Def=nullptr;
        for(uint8 Style:{uint8(0),uint8(1)}){
            const auto* Candidate=V.CatchCatalogue.FindByPredicate([&](const auto& X){
                return X.VerticalSuccess&&X.OutwardSide==Side&&X.Definition.asset==86+Style;
            });
            if(!Candidate)return;
            const T::CapsuleProfile Cap{Candidate->Definition.profile,V.HX,V.HZ,.01};
            const auto Field=F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,Source.scope,Cap,Coverage,Materials);
            const auto Inventory=AuthorityCatchObstacles32(Field,Receipt->seed,V.Key,Coverage,Binding);
            if(!Field.field||!Inventory)return;
            const auto S=Field.field->localRef(*Source.targets[0]);
            const auto Wall=Field.field->resolve(*Source.targets[0]);
            if(!S||!d32::sameRef(*S,Old->ticket.plan.targets[0])||
               Wall.status!=T::Availability::Valid||!F::hostFieldSupport(*Field.field,*Source.targets[0],*Joint))return;
            const T::CapsuleProfile Trace{Cap.revision,25.,35.,.01};
            const T::Vec2 From{Wall.anchor.x+Side*65.,AttachZ+200.},To{Wall.anchor.x-Side*25.,AttachZ+200.};
            if(Inventory->sweepFrozenCapsulePair(Trace,From,To)!=T::Availability::Valid)return;
            const T::LedgeProfile Profile{{Cap.revision,1,1.,0,.99,{0,1}},Cap,
                std::abs(Candidate->Definition.gripOffsets[1].x),-Candidate->Definition.gripOffsets[1].z,Side};
            const auto Q=Field.field->verticalSuccessLedges(Profile,*Source.targets[0],Center,AttachZ,Style);
            if(Q.status==T::LedgeStatus::NoTarget)continue;
            if(Q.status!=T::LedgeStatus::Ready)return;
            for(const auto& X:Q.targets){
                if(!O::successTarget(*Field.field,*Source.targets[0],X.descriptor,Cap,*Candidate)||
                   !F::hostFieldSupport(*Field.field,X.descriptor,*Joint)||
                   Inventory->sweepFrozenCapsulePair(Cap,X.hangCenter,X.hangCenter)!=T::Availability::Valid)continue;
                if(!Target||X.distanceSquared<Target->distanceSquared||
                   (X.distanceSquared==Target->distanceSquared&&T::featureKey(X.ref)<T::featureKey(Target->ref))){
                    Target=X;Def=Candidate;
                }
            }
        }
        UE_LOG(LogGP020C,Display,TEXT("GP040_VERTICAL_CHECK player=%d tick=%llu type=%llu attach_z=%.3f target=%d"),
            V.PlayerId,(unsigned long long)Tick,(unsigned long long)Source.asset,AttachZ,int32(bool(Target)));
        auto* Pawn=V.Pawn.Get();if(!Target||!Def||!Pawn)return;
        T::FNativeAstAirSelection Selection;
        const auto Status=T::CaptureNativeAstVerticalSuccessSelection(*Pawn,FVector(Target->anchor.x,0,Target->anchor.z),
            FVector(Side,0,0),Def->Candidate.ClimbStyle,Selection);
        const auto& Success=*Def->VerticalSuccess;
        if(Status!=T::EAstAirCapture::Captured||Selection.Montage!=Def->Candidate.Montage||
           Selection.ParkourType!=Def->Definition.asset||Selection.StartTime<Success.BranchStart||
           Selection.StartTime>Success.BranchEnd||Selection.StartTime>=Def->Warp.WindowEnd)return;
        O::Offer Offer;Offer.scope=Source.scope;Offer.sequence=V.CatchSequence+1;Offer.predecessor=Source.sequence;
        Offer.start=Start;Offer.expires=Start+300;Offer.definition=Def->Definition.id;
        Offer.definitionRevision=Def->Definition.revision;Offer.asset=Def->Definition.asset;
        Offer.assetRevision=Def->Definition.assetRevision;Offer.profile=Def->Definition.profile;
        Offer.targets[0]=Target->descriptor;Offer.targets[unsigned(T::Role::Support)]=Source.targets[0];
        Offer.initial=d32::terrain::j3::TerrainStartClip{Selection.Section,Selection.StartTime,Selection.Rate};
        T::FNativeAstAirSelection Checked;
        if(Joint->bundle()!=B||Clock->tick()!=Tick||!CatchStartSelection32(Offer,*Def,Checked)||
           !J3Peer->QueueTraversal(Offer,B->bound,Tick))return;
        V.CatchSequence=Offer.sequence;V.HangUpOffer=FPawn32::FCatchOffer{Offer,Selection};
        UE_LOG(LogGP020C,Display,TEXT("GP040_VERTICAL_SUCCESS_INGRESS player=%d sequence=%llu previous=%llu tick=%llu start=%llu type=%llu"),
            V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Source.sequence,
            (unsigned long long)Tick,(unsigned long long)Start,(unsigned long long)Offer.asset);
    }
    // First live request/ACK pilot. Use only actual fixed NP input and the
    // existing authority/native pose. No RPC from a client supplies a target,
    // revision, clip or physical force. The next step will consume the
    // accepted offer in Session, not in this diagnostic ingress.
    void CaptureNativeFrontIngress32(FPawn32& V,const FSimulationTickParams& Params,d32::Input& In,const d32::ContactView& Ground){
        namespace T=pwg::traversal;namespace F=pwg::field::traversal32;namespace C=d32::terrain::j3;namespace W=C::traversalwire;
        if(V.CatchOffer){
            if(T::NativeAstDeferredGroundAsset(V.CatchOffer->Dependency.asset))In.jump=0;
            return;
        }
        if(!NativeObjectContract||Params.TimeStep.bIsResimulating||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchMotor"))||
           !Params.ProposedMove.bHasDirIntent||!FMath::IsFinite(Params.ProposedMove.DirectionIntent.X)||
           FMath::Abs(Params.ProposedMove.DirectionIntent.X)<.01||V.CatchSequence==MAX_uint64)return;
        const auto B=Joint->bundle();const uint64 Tick=Clock->tick();
        if(!B||!Tick)return;
        const bool Grounded=bool(Ground.support.id);
        const auto* Cmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstInputCmd>();
        if(Grounded){
            if(!NativeAstGroundEdge32(Params)||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundWitness"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundMotor")))return;
        }else if(PWGv3PhysicsRuntime::NativeAstInputRequested()&&(!Cmd||Cmd->AirCheck!=1||Cmd->DropCheck))return;
        auto* Pawn=V.Pawn.Get();if(!Pawn)return;
        const int Side=Params.ProposedMove.DirectionIntent.X>0?-1:1;
        // A 6-tick throttle is 16.5 cm at the accepted 165 cm/s gait.
        // The 10 cm walking lead window can fall entirely between probes.
        // Only genuine ground-check commands reach this branch; preserve
        // the throttle for body/POI ingress, not the narrow static Vault.
        if(Grounded&&CaptureVaultIngress(V,Params,In,Ground,Side))return;
        if(V.CatchLastRequest&&Tick-V.CatchLastRequest<6)return;
        V.CatchLastRequest=Tick;
        auto Registry=AuthorityRegistry();const auto Receipt=Registry?Joint->capture(std::move(*Registry),uint64(V.PlayerId),SelectedTraversalReceipt32()):std::nullopt;
        const auto Closure=VaultGeometry(B->bound);
        if(!Receipt||!Closure||!NativeObjectReceiptMatches32(*Receipt,uint64(V.PlayerId)))return;
        const auto Roster=J3Roster();
        const auto Pose=Solver->pose(V.Key);const T::Vec2 Center{Pose.p.x,Pose.p.z};
        const T::Scope Scope{B->bound->id.content.request.world,Epoch,uint64(V.PlayerId),uint64(V.PawnEpoch)};
        auto Binding=[&](d32::Key K){return Solver->bindingValid(K);};
        const bool Metrics=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CapabilityMetrics"));
        auto TraceGraph=[&](const std::optional<W::NativeCatchGraph>& Graph,const T::ActionDefinition& Def,double Start){
            if(!Metrics)return;
            uint64 Nodes=0,Edges=0,Deps=0,VisibleBytes=0;
            if(Graph){
                Nodes=Graph->nodes().size();Edges=Graph->edges().size();
                VisibleBytes=Graph->nodes().capacity()*sizeof(W::NativeCatchGraph::Node)+Graph->edges().capacity()*sizeof(W::NativeCatchGraph::Edge);
                for(const auto& Edge:Graph->edges()){Deps+=Edge.dependencies.size();VisibleBytes+=Edge.dependencies.capacity()*sizeof(pwg::j1::OwnerManifest);}
            }
            UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_GRAPH_COST player=%d tick=%llu profile=%llu asset=%llu segments=%u bodies=%u nodes=%llu edges=%llu deps=%llu graph_visible_bytes=%llu query_ms=%.6f valid=%d"),
                V.PlayerId,Tick,Def.profile,Def.asset,unsigned(Receipt->seed.segments.size()),unsigned(Receipt->seed.bodies.size()),
                Nodes,Edges,Deps,VisibleBytes,(FPlatformTime::Seconds()-Start)*1000.,int32(bool(Graph)));
        };
        if(Grounded){
            for(const auto& Row:V.CatchCatalogue){
                if(Row.OutwardSide!=Side||(Row.Definition.asset!=1&&Row.Definition.asset!=2)||
                   Row.Candidate.ClimbStyle!=0||!FMath::IsNearlyEqual(Row.HalfHeightCm,V.HZ,.01)||
                   !FMath::IsNearlyEqual(Row.RadiusCm,V.HX,.01))continue;
                const T::CapsuleProfile Cap{Row.Definition.profile,V.HX,V.HZ,.01};
                const auto Coverage=CatchCoverage32(Row,Center);
                const auto Field=F::hostField({B->bound,Closure->stamp(),Tick},*Joint,V.Key,Scope,Cap,Coverage,
                    [](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;});
                const double Start=Metrics?FPlatformTime::Seconds():0.;
                const auto Graph=W::NativeCatchGraph::build({Row.Definition,Row.Required,Row.Grips},*Closure,
                    *NativeObjectContract,*Receipt,Roster,uint64(V.PlayerId),Field,Coverage,Binding,Ground.support);
                TraceGraph(Graph,Row.Definition,Start);
                if(!Graph)continue;
                for(size_t I=0;I<Graph->edges().size();++I){
                    const auto& Node=Graph->nodes()[Graph->edges()[I].to];
                    if(!Node.target||!Node.mantle)continue;
                    const auto& Target=*Node.target;
                    const auto& Measure=Node.mantle;
                    const auto& A=Measure->front;
                    T::FNativeAstGroundChooserInput G;
                    G.WallHeight=Measure->heightCm;G.WallDepth=Measure->depthCm;G.LedgeType=2;
                    G.CharacterMovementSpeed=FMath::Abs(double(Pose.v.x));G.NextClimbStyle=0;
                    T::FNativeAstAirSelection Selection;
                    const auto Selected=T::CaptureNativeAstGroundSelection(*Pawn,G,FVector(A.x,0,A.z),
                        FVector(Side,0,0),Selection,true);
                    UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_MANTLE_SELECT player=%d body=%llu status=%d type=%u height=%.3f depth=%.3f"),
                        V.PlayerId,(unsigned long long)Target.body.id,int32(Selected),unsigned(Selection.ParkourType),G.WallHeight,G.WallDepth);
                    if(Selected!=T::EAstAirCapture::Captured||Selection.Montage!=Row.Candidate.Montage||
                       Selection.ParkourType!=Row.Candidate.ParkourType||Selection.StartTime>=Row.Warp.WindowEnd)continue;
                    C::TerrainActionDependency Offer;Offer.scope=Scope;Offer.sequence=V.CatchSequence+1;
                    Offer.start=Tick+T::NativeAstGroundOfferLeadTicks;Offer.expires=Offer.start+300;
                    Offer.definition=Row.Definition.id;Offer.definitionRevision=Row.Definition.revision;
                    Offer.asset=Row.Definition.asset;Offer.assetRevision=Row.Definition.assetRevision;Offer.profile=Row.Definition.profile;
                    Offer.nativeFront=Target;Offer.initial=C::TerrainStartClip{Selection.Section,Selection.StartTime,Selection.Rate};
                    T::FNativeAstAirSelection Checked;
                    if(!CatchStartSelection32(Offer,Row,Checked))continue;
                    const auto Witness=Graph->witness(I,Offer,*Closure,*NativeObjectContract,*Receipt,Roster,
                        uint64(V.PlayerId),Field,Coverage,Binding,Ground.support);
                    if(!Witness||Joint->bundle()!=B||Clock->tick()!=Tick||!J3Peer->QueueTraversal(Offer,B->bound,Tick,&*Witness))continue;
                    V.CatchSequence=Offer.sequence;V.CatchOffer=FPawn32::FCatchOffer{Offer,Selection,In.jump};In.jump=0;
                    UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_MANTLE_OFFER player=%d sequence=%llu body=%llu start=%llu"),
                        V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Target.body.id,(unsigned long long)Offer.start);return;
                }
            }
            return;
        }
        // Candidate graph is built only for the existing live AST profile,
        // never from a guessed style/width or the terrain cell resolution.
        // Each candidate is directed Air -> Hang; no reverse edge exists.
        for(const auto& Row:V.CatchCatalogue){
            if(Row.OutwardSide!=Side||(Row.Definition.asset!=94&&Row.Definition.asset!=95)||
               !FMath::IsNearlyEqual(Row.HalfHeightCm,V.HZ,.01)||!FMath::IsNearlyEqual(Row.RadiusCm,V.HX,.01))continue;
            const auto* Def=&Row;
            const T::CapsuleProfile Cap{Def->Definition.profile,V.HX,V.HZ,.01};
            const auto Coverage=CatchCoverage32(*Def,Center);
            const auto Field=F::hostField({B->bound,Closure->stamp(),Tick},*Joint,V.Key,Scope,Cap,Coverage,
                [](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;});
            const double Start=Metrics?FPlatformTime::Seconds():0.;
            const auto Graph=W::NativeCatchGraph::build({Def->Definition,Def->Required,Def->Grips},*Closure,
                *NativeObjectContract,*Receipt,Roster,uint64(V.PlayerId),Field,Coverage,Binding);
            TraceGraph(Graph,Def->Definition,Start);
            if(!Graph)continue;
            for(size_t I=0;I<Graph->edges().size();++I){
                const auto& Edge=Graph->edges()[I];
                const auto& Node=Graph->nodes()[Edge.to];
                if(!Node.target)continue;
                C::TerrainActionDependency Offer;Offer.scope=Scope;Offer.sequence=V.CatchSequence+1;
                Offer.start=Tick+12;Offer.expires=Offer.start+300;
                Offer.definition=Def->Definition.id;Offer.definitionRevision=Def->Definition.revision;
                Offer.asset=Def->Definition.asset;Offer.assetRevision=Def->Definition.assetRevision;Offer.profile=Def->Definition.profile;
                Offer.nativeFront=*Node.target;
                T::FNativeAstAirSelection Selection;
                if(T::CaptureNativeAstCatchSelection(*Pawn,FVector(Edge.anchor.x,0,Edge.anchor.z),FVector(Side,0,0),
                   Def->Candidate.ClimbStyle,Selection)!=T::EAstAirCapture::Captured||
                   Selection.Montage!=Def->Candidate.Montage||Selection.ParkourType!=Def->Candidate.ParkourType)continue;
                Offer.initial=C::TerrainStartClip{Selection.Section,Selection.StartTime,Selection.Rate};
                T::FNativeAstAirSelection Checked;
                if(!CatchStartSelection32(Offer,*Def,Checked))continue;
                const auto Witness=Graph->witness(I,Offer,*Closure,*NativeObjectContract,*Receipt,Roster,
                    uint64(V.PlayerId),Field,Coverage,Binding);
                if(!Witness||Joint->bundle()!=B||Clock->tick()!=Tick||!J3Peer->QueueTraversal(Offer,B->bound,Tick,&*Witness))continue;
                V.CatchSequence=Offer.sequence;V.CatchOffer=FPawn32::FCatchOffer{Offer,Selection};
                UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_CATCH_OFFER player=%d sequence=%llu body=%llu start=%llu"),V.PlayerId,
                    (unsigned long long)Offer.sequence,(unsigned long long)Node.target->body.id,(unsigned long long)Offer.start);return;
            }
        }
    }
    void CaptureCatchIngress(FPawn32& V,const FSimulationTickParams& Params,d32::Input& In,
                            const d32::ContactView& Ground){
        namespace T=pwg::traversal;
        namespace F=pwg::field::traversal32;
        using D=d32::terrain::j3::TerrainActionDependency;
        if(GuidedBasinAstOwnerMatches32(V)&&T::NativeAstCatchCatalogueValid(V.CatchCatalogue)){
            if(V.CatchOffer)CaptureHangUpIngress(V,Params,Ground,true);
            else CaptureStaticAirIngress32(V,Params,In,Ground,true);
            return;
        }
        // GP060 technical climb: observe authoritative input before the original gates.
        if(!V.bLocal&&!Params.TimeStep.bIsResimulating&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060ClimbSmoke"))){
            const auto* Probe=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstInputCmd>();
            static int32 AirReports=0, SampleReports=0;
            const bool Air=Probe&&Probe->AirCheck==1;
            const bool Near=FMath::Abs(In.targetX)>.01&&!Ground.support.id;
            if((Air&&AirReports<20)||(!Air&&Near&&SampleReports<12&&Params.TimeStep.ServerFrame%17==0)){
                if(Air)++AirReports;else ++SampleReports;
                UE_LOG(LogGP020C,Display,TEXT("GP060_AST_REMOTE_FRAME player=%d frame=%d present=%d air=%d drop=%d dirIntent=%d dir=%.3f target=%.3f grounded=%d offer=%d j3=%d interactive=%d native=%d"),
                    V.PlayerId,Params.TimeStep.ServerFrame,int32(Probe!=nullptr),int32(Air),Probe?int32(Probe->DropCheck):0,
                    int32(Params.ProposedMove.bHasDirIntent),Params.ProposedMove.DirectionIntent.X,In.targetX,
                    int32(bool(Ground.support.id)),int32(bool(V.CatchOffer)),int32(bJ3),int32(JointInteractive()),int32(J3NativeMatches(V)));
            }
        }
        if(!bJ3||bAttached||(F5&&!F5->ProductMode())||!APWGv3DynamicPlayground::TraversalNPRequested()||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchIngress"))||
           !JointInteractive()||!Joint||Joint->busy()||!J3Peer||!Solver||!Clock||
           Pawns.Num()!=2||!T::NativeAstCatchCatalogueValid(V.CatchCatalogue)||!J3NativeMatches(V))return;
        if(SelectedTraversalReceipt32()==d32::wire::TraversalReceipt::Version2Owners){CaptureNativeFrontIngress32(V,Params,In,Ground);return;}
        if(Objects.Num()!=0)return;
        const auto B=Joint->bundle();const uint64 Tick=Clock->tick();
        if(!B||!Tick)return;
        if(!V.CatchOffer&&!Params.TimeStep.bIsResimulating)ClearReachOffer(V);
        if(V.CatchOffer){
            if(T::NativeAstDeferredGroundAsset(V.CatchOffer->Dependency.asset))In.jump=0;
            if(T::nativeVerticalStartAsset(V.CatchOffer->Dependency.asset)){CaptureVerticalSuccessIngress(V,Params,Ground);return;}
            if(T::NativeAstVault5Asset(V.CatchOffer->Dependency.asset)&&Tick<V.CatchOffer->Dependency.start){In.targetX=0;In.active=false;return;}
            if(T::NativeAstVaultAsset(V.CatchOffer->Dependency.asset)){
                if(T::NativeAstStationaryVaultAsset(V.CatchOffer->Dependency.asset)){In.targetX=0;In.active=false;}
                return; // moving Vault retains genuine ground input during the lead
            }
            // Motor mode retains immutable accepted dependencies and original
            // selection until the existing world action ends.
            if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchMotor"))){
                if(CaptureFarHopConfirmation(V,Params,Ground))return;
                CaptureHopIngress(V,Params,Ground);
                CaptureHangUpIngress(V,Params,Ground);return;
            }
            const auto& Offer=V.CatchOffer->Dependency;
            if(Tick>=Offer.start||B->bound->id!=Offer.targets[0]->activation){
                UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_INGRESS_END player=%d sequence=%llu ack=%d tick=%llu"),
                    V.PlayerId,(unsigned long long)Offer.sequence,int32(J3Peer->TraversalReady(Offer,B->bound,Tick)),(unsigned long long)Tick);
                V.CatchOffer.reset();
            }
            return;
        }
        // Observe an authentic CheckParkour through the existing NP ingress.
        // No offer or motor is emitted while grounded selection is incomplete.
        const auto* GroundCmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstGroundCheckCmd>();
        const auto* AirCmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstInputCmd>();
        if(Ground.support.id&&NativeAstLowerDropEdge32(Params)&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040LowerDrop"))&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"))&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchMotor"))&&
           !Params.TimeStep.bIsResimulating){
            // Deliberately stationary first pilot. Do not invent a
            // facing when Mover's admitted orientation is not planar.
            const auto Pose=Solver->pose(V.Key);
            const auto* Sync=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
            auto Deny=[&](const TCHAR* Gate){UE_LOG(LogGP020C,Display,TEXT("GP040_LOWER_DROP_INGRESS_DENY player=%d tick=%llu reason=%s x=%.3f z=%.3f vx=%.3f vz=%.3f"),V.PlayerId,(unsigned long long)Tick,Gate,Pose.p.x,Pose.p.z,Pose.v.x,Pose.v.z);};
            UE_LOG(LogGP020C,Display,TEXT("GP040_LOWER_DROP_REQUEST player=%d tick=%llu support=%llu x=%.3f z=%.3f vx=%.3f vz=%.3f"),V.PlayerId,(unsigned long long)Tick,(unsigned long long)Ground.support.id,Pose.p.x,Pose.p.z,Pose.v.x,Pose.v.z);
            if(!Sync||In.active||In.jump>0||std::hypot(Pose.v.x,Pose.v.z)>20.||V.CatchSequence==MAX_uint64){Deny(TEXT("stationary_contract"));return;}
            const auto Facing=Sync->GetOrientation_WorldSpace().Vector();
            if(!FMath::IsFinite(Facing.X)||FMath::Abs(Facing.X)<.99){Deny(TEXT("facing"));return;}
            const int Side=Facing.X>0?1:-1;
            const T::Vec2 Center{Pose.p.x,Pose.p.z};
            const T::FeatureCoverage Coverage{{Center.x-300,Center.z-300},{Center.x+300,Center.z+300}};
            const T::Scope Scope{B->bound->id.content.request.world,Epoch,uint64(V.PlayerId),uint64(V.PawnEpoch)};
            const auto Materials=[](const pwg::field::Material& M){return M.solid?uint64(M.traversal):0;};
            std::optional<T::LedgeTarget> Choice;
            uint8 Style=0;
            // Each authored Lower Drop profile has its own terminal grip offset.
            // Classify before clearance; never discard Free using Braced clearance.
            for(uint8 CandidateStyle:{uint8(0),uint8(1)}){
                const auto* Profile=V.CatchCatalogue.FindByPredicate([&](const auto& X){
                    return X.OutwardSide==Side&&X.Definition.asset==78+CandidateStyle&&X.Candidate.ClimbStyle==CandidateStyle;
                });
                if(!Profile){Deny(TEXT("style_profile"));return;}
                const T::CapsuleProfile Capsule{Profile->Definition.profile,V.HX,V.HZ,.01};
                const auto Field=F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,Scope,Capsule,Coverage,Materials);
                if(!Field.field)return;
                const auto Row=T::ledgeCapabilityForShape(Profile->Definition,Capsule,Profile->Required,Profile->Grips,Side,CandidateStyle,Profile->RadiusCm,Profile->HalfHeightCm);
                if(!Row){Deny(TEXT("style_capability"));return;}
                const auto Q=Field.field->lowerDropLedges(Row->queryProfile(),Center,75.,512,32,65536,Row->style);
                UE_LOG(LogGP020C,Display,TEXT("GP040_LOWER_DROP_QUERY player=%d side=%d style=%u status=%d count=%d visited=%d edges=%d"),V.PlayerId,Side,unsigned(CandidateStyle),int32(Q.status),int32(Q.targets.size()),int32(Q.visited),int32(Q.edgeVisits));
                if(Q.status==T::LedgeStatus::NoTarget)continue;
                if(Q.status!=T::LedgeStatus::Ready||Q.targets.empty()){Deny(TEXT("target_query"));return;}
                const auto& Candidate=Q.targets.front();
                if(!Choice||Candidate.distanceSquared<Choice->distanceSquared||
                   (Candidate.distanceSquared==Choice->distanceSquared&&
                    (T::featureKey(Candidate.ref)<T::featureKey(Choice->ref)||
                     (T::featureKey(Candidate.ref)==T::featureKey(Choice->ref)&&Candidate.descriptor.parameter<Choice->descriptor.parameter)))){
                    Choice=Candidate;Style=CandidateStyle;
                }
            }
            if(!Choice){Deny(TEXT("target_query"));return;}
            const auto& Target=*Choice;
            auto* Pawn=V.Pawn.Get();
            if(!Pawn)return;
            T::FNativeAstAirSelection Selection;
            const auto Status=T::CaptureNativeAstLowerDropSelection(*Pawn,FVector(Target.anchor.x,0,Target.anchor.z),FVector(Side,0,0),Style,Selection);
            UE_LOG(LogGP020C,Display,TEXT("GP040_LOWER_DROP_SELECT player=%d tick=%llu status=%d type=%u start=%.6f"),
                V.PlayerId,(unsigned long long)Tick,int32(Status),unsigned(Selection.ParkourType),Selection.StartTime);
            if(Status!=T::EAstAirCapture::Captured)return;
            const auto* Def=V.CatchCatalogue.FindByPredicate([&](const auto& X){
                return X.OutwardSide==Side&&X.Candidate.ParkourType==78+Style&&X.Candidate.Montage==Selection.Montage;
            });
            if(!Def||Def->Candidate.InState!=Selection.InState||Def->Candidate.OutState!=Selection.OutState)return;
            const T::CapsuleProfile SelectedCapsule{Def->Definition.profile,V.HX,V.HZ,.01};
            const auto Selected=F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,Scope,SelectedCapsule,Coverage,Materials);
            const auto Support=Selected.field?F::hostFieldSupport(*Selected.field,Target.descriptor,*Joint):std::nullopt;
            const auto Route=Support?LowerDropTarget32(*Selected.field,Target.descriptor,SelectedCapsule,*Def,Pose,Ground,*Support):std::nullopt;
            if(!Route){Deny(TEXT("ground_graph_target"));return;}
            const auto Ref=Selected.field->localRef(Target.descriptor);
            auto Registry=AuthorityRegistry();
            const auto Receipt=Registry?Joint->capture(std::move(*Registry),uint64_t(V.PlayerId),SelectedTraversalReceipt32()):std::nullopt;
            const auto Obstacles=Receipt?AuthorityCatchObstacles32(Selected,Receipt->seed,V.Key,Coverage,
                [&](d32::Key K){return Solver->bindingValid(K);}):std::nullopt;
            auto* Mover=Pawn->FindComponentByClass<UMoverComponent>();
            auto* Scratch=Mover?Mover->GetSimBlackboard_Mutable():nullptr;
            if(!Ref||!Obstacles||!Scratch)return;
            D Offer;Offer.scope=Scope;Offer.sequence=V.CatchSequence+1;
            Offer.start=Tick+T::NativeAstGroundOfferLeadTicks;Offer.expires=Offer.start+300;
            Offer.definition=Def->Definition.id;Offer.definitionRevision=Def->Definition.revision;Offer.asset=Def->Definition.asset;
            Offer.assetRevision=Def->Definition.assetRevision;Offer.profile=Def->Definition.profile;Offer.targets[0]=Target.descriptor;
            Offer.initial=d32::terrain::j3::TerrainStartClip{Selection.Section,Selection.StartTime,Selection.Rate};
            T::FNativeAstAirSelection Checked;
            if(!CatchStartSelection32(Offer,*Def,Checked)){Deny(TEXT("selected_range"));return;}
            // Prove the current exact pose, NOT a fabricated future view;
            // scheduled start repeats the witness against actual restored geometry.
            const auto& View=Selected.field->view();
            auto Clear=[&](T::Vec2 From,T::Vec2 To){
                return Obstacles->sweepFrozenCapsulePair(SelectedCapsule,From,To)==T::Availability::Valid;
            };
            T::IndexedProvider Provider(Selected.field->geometry().features(),[&](const T::Plan&,T::Phase,uint8_t,
                    const std::array<T::Anchor,T::RoleCount>&,const T::View&){
                return T::Clearance{Clear(Center,Center)?T::Availability::Valid:T::Availability::Removed,View.tick,View.receipt};
            });
            T::Plan Plan;Plan.scope=Scope;Plan.sequence=Offer.sequence;Plan.startTick=Tick;Plan.expiresTick=Offer.expires;
            Plan.profile=Offer.profile;Plan.targets[0]=*Ref;Plan.required=Def->Required;Plan.grips=Def->Grips;
            T::ClipSample Clip;auto* Asset=Def->Candidate.Montage.Get();
            if(!T::MakeAcceptedAstAirClip(Checked,Def->Definition,Asset,Plan,View,Clip))return;
            const auto Start=T::beginAction(Plan,Def->Definition,Clip,View,Provider);
            if(Route->revalidate(*Selected.field,[&](const T::LedgeCapability&,const T::StandSample&,const T::LedgeTarget& Edge,const T::BoundFieldTraversal& Frame){
                return d32::catchmotor::LowerDropRootWitness32(Start,*Def,Pose,View,Params,Asset,*Scratch,
                    {Edge.anchor.x,Edge.anchor.z},Frame.geometry(),Clear)?T::Availability::Valid:T::Availability::Removed;
            })!=T::Availability::Valid){
                UE_LOG(LogGP020C,Display,TEXT("GP040_LOWER_DROP_INGRESS_DENY player=%d tick=%llu reason=full_root"),V.PlayerId,(unsigned long long)Tick);return;
            }
            if(Joint->bundle()!=B||Clock->tick()!=Tick||!J3Peer->QueueTraversal(Offer,B->bound,Tick))return;
            V.CatchSequence=Offer.sequence;V.CatchOffer=FPawn32::FCatchOffer{Offer,Selection};V.CatchLastRequest=Tick;
            UE_LOG(LogGP020C,Display,TEXT("GP040_LOWER_DROP_INGRESS player=%d sequence=%llu tick=%llu start=%llu type=%u"),
                V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Tick,(unsigned long long)Offer.start,unsigned(Offer.asset));
            return;
        }
        if(Ground.support.id&&GroundCmd&&GroundCmd->GroundCheck==1&&NativeAstGroundEdge32(Params)&&
           !Params.TimeStep.bIsResimulating&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundWitness"))){
            const auto Pose=Solver->pose(V.Key);
            const T::Vec2 Center{Pose.p.x,Pose.p.z};
            const double Direction=Params.ProposedMove.DirectionIntent.X;
            UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_REQUEST player=%d tick=%llu x=%.3f z=%.3f dir=%.3f"),
                V.PlayerId,(unsigned long long)Tick,Center.x,Center.z,Direction);
            if(!Params.ProposedMove.bHasDirIntent||!FMath::IsFinite(Direction)||FMath::Abs(Direction)<.01)return;
            const int Side=Direction>0?-1:1;
            if(CaptureVaultIngress(V,Params,In,Ground,Side))return;
            const auto* Profile=V.CatchCatalogue.FindByPredicate([&](const auto& X){return X.OutwardSide==Side&&X.Candidate.ParkourType==2;});
            if(!Profile)return;
            const T::CapsuleProfile Capsule{Profile->Definition.profile,V.HX,V.HZ,.01};
            // Conservative witness envelope for original capsule trace (+50 Z,
            // half 120, radius 35). Not a replacement for authored eligibility.
            const double Reach=75.+225.*FMath::Clamp(FMath::Abs(double(Pose.v.x))/375.,0.,1.);
            const T::Vec2 Probe{Center.x-Side*Reach*.5,Center.z+50};
            const double R=FMath::Sqrt(FMath::Square(Reach*.5+35.)+FMath::Square(120.));
            const T::FeatureCoverage Coverage{{Probe.x-R,Probe.z-R},{Probe.x+R,Probe.z+R}};
            const T::Scope Scope{B->bound->id.content.request.world,Epoch,uint64(V.PlayerId),uint64(V.PawnEpoch)};
            const T::LedgeProfile Ledge{{Capsule.revision,1,R,0,.99,{0,1}},Capsule,
                std::abs(Profile->Definition.gripOffsets[1].x),-Profile->Definition.gripOffsets[1].z,Side};
            auto Field=F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,Scope,Capsule,Coverage,
                [](const pwg::field::Material& M){return M.solid?uint64(M.traversal):0;});
            if(!Field.field){UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_REFUSE player=%d reason=field"),V.PlayerId);return;}
            const auto Targets=Field.field->ledges(Ledge,Probe,Center);
            UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_QUERY player=%d status=%d count=%d visited=%d edges=%d"),
                V.PlayerId,int32(Targets.status),int32(Targets.targets.size()),int32(Targets.visited),int32(Targets.edgeVisits));
            if(Joint->bundle()!=B||Clock->tick()!=Tick)return;
            if(Targets.status==T::LedgeStatus::NoTarget){CaptureVerticalStartIngress(V,Params,In,Ground,Side);return;}
            if(Targets.status!=T::LedgeStatus::Ready)return;
            const bool Motor=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundMotor"))&&
                FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"));
            auto* Pawn=V.Pawn.Get();
            if(!Pawn)return;
            // One closest actual canonical candidate (same distance metric
            // as Find Parkour Location). Query remains bounded.
            // The complete enclosing-circle query is a broad phase only.
            // A corner outside the original capsule trace must not suppress
            // the actual Check Vertical Wall fallback. Any invalid or unknown
            // proof remains fail-closed; an in-trace target still follows all
            // existing measurement, chooser, root, and ACK gates.
            if(Targets.targets.empty())return;
            std::vector<T::LedgeTarget> Ordered;
            for(const auto& Target:Targets.targets){
                const auto Hit=T::originalGroundLedgeTrace(Center.x,Center.z,Target.anchor.x,Target.anchor.z,Side,Reach);
                if(!Hit)return;
                if(*Hit)Ordered.push_back(Target);
            }
            if(Ordered.empty()){
                UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_EXACT_TRACE_MISS player=%d tick=%llu broad=%d"),V.PlayerId,(unsigned long long)Tick,int32(Targets.targets.size()));
                CaptureVerticalStartIngress(V,Params,In,Ground,Side);return;
            }
            std::sort(Ordered.begin(),Ordered.end(),[&](const auto& A,const auto& B){
                return std::hypot(A.anchor.x-Center.x,A.anchor.z-Center.z)<std::hypot(B.anchor.x-Center.x,B.anchor.z-Center.z);
            });
            T::GroundLedgeFallbackEvidence Eligibility;
            for(const auto& Target:Ordered){
                if((Target.anchor.x-Center.x)*(-Side)<0||FMath::Abs(Target.anchor.x-Center.x)>Reach+35.||
                   FMath::Abs(Target.anchor.z-Probe.z)>120.){Eligibility.observe({});continue;}
                const auto Measure=T::measureGroundObstacle(*Field.field,Target.descriptor,Center,Capsule);
                UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_MEASURE player=%d tick=%llu status=%d height=%.3f depth=%.3f front=(%.3f,%.3f) back=(%.3f,%.3f) edges=%d"),
                    V.PlayerId,(unsigned long long)Tick,int32(Measure.status),Measure.heightCm,Measure.depthCm,
                    Measure.front.x,Measure.front.z,Measure.back.x,Measure.back.z,int32(Measure.visited));
                if(!Motor||Measure.status!=T::Availability::Valid||Measure.depthCm<=0||
                   Measure.front.z<=Center.z-V.HZ){Eligibility.observe({});continue;}
                // Exact capsule trace candidate envelope: radius35, stem85,
                // +50Z and velocity-dependent forward distance.
                const auto Hit=T::originalGroundLedgeTrace(Center.x,Center.z,Measure.front.x,Measure.front.z,Side,Reach);
                if(!Hit||!*Hit){Eligibility.observe({});continue;}
                // Check Ground Jump Surface Exist and Check Block Path on
                // the admitted contour. Use physical capsule foot as the
                // native root reference; do not query legacy Chaos geometry.
                const T::Vec2 GroundStart{Measure.front.x+Side*60.,Measure.front.z};
                const T::Vec2 GroundEnd{GroundStart.x,Center.z-V.HZ-20.};
                const T::Vec2 PathStart{Center.x+Side*60.,Center.z+50.};
                const auto GroundHit=T::sweepGroundSphere(*Field.field,GroundStart,GroundEnd,25.);
                const auto PathHit=T::sweepGroundSphere(*Field.field,PathStart,Measure.front,15.);
                const auto Eligible=T::originalGroundLedgeEligibility(
                    GroundHit.status==T::Availability::Valid,GroundHit.hit,
                    PathHit.status==T::Availability::Valid,PathHit.hit,
                    std::hypot(PathHit.impact.x-Measure.front.x,PathHit.impact.z-Measure.front.z));
                Eligibility.observe(Eligible);
                if(!Eligible||!*Eligible){
                    UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_REFUSE player=%d reason=authored_traces ground=%d/%d path=%d/%d"),V.PlayerId,
                        int32(GroundHit.status),int32(GroundHit.hit),int32(PathHit.status),int32(PathHit.hit));continue;
                }
                // Width/chooser/root/ACK are later admission gates, not
                // grounds for treating an eligible ordinary ledge as absent.
                if(Measure.depthCm>150)continue;
                const auto Interior=Field.field->geometry().interior({Measure.front.x-Side,Measure.front.z-V.HZ},Field.field->view());
                if(Interior==T::Interior::Unknown)continue;
                const uint8 Style=Interior==T::Interior::Solid?0:1;
                T::FNativeAstGroundChooserInput G;
                G.WallHeight=Measure.heightCm;G.WallDepth=Measure.depthCm;G.LedgeType=Measure.depthCm>60?2:1;
                // Terrain-only equivalent of authored finite ledge/vault
                // classification: CP48 proved both exact convex corners of
                // one continuous top. The graph changes Vault (1) to
                // LedgeType 2 above 60 cm and bypasses back-floor then.
                const T::Vec2 BackFloorStart{Measure.back.x-Side*55.,Measure.back.z};
                const T::Vec2 BackFloorEnd{BackFloorStart.x,BackFloorStart.z-250.};
                if(G.LedgeType==1){
                    const auto Floor=T::sweepGroundSphere(*Field.field,BackFloorStart,BackFloorEnd,35.);
                    if(Floor.status!=T::Availability::Valid||(Floor.hit&&Floor.time<=0.)){
                        UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_REFUSE player=%d reason=back_floor_unknown status=%d"),V.PlayerId,int32(Floor.status));continue;
                    }
                    // 300 is the literal original graph's verified NO-HIT
                    // branch only; incomplete coverage is not a no-hit.
                    G.VaultHeight=Floor.hit?std::abs(Floor.impact.z-Measure.back.z):300.;
                    UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_BACK_FLOOR player=%d tick=%llu ledge=1 hit=%d height=%.3f impact=(%.3f,%.3f)"),
                        V.PlayerId,(unsigned long long)Tick,int32(Floor.hit),G.VaultHeight,Floor.impact.x,Floor.impact.z);
                }
                G.CharacterMovementSpeed=FMath::Abs(double(Pose.v.x));G.NextClimbStyle=Style;
                T::FNativeAstAirSelection Selection;
                const double SelectionStart=FPlatformTime::Seconds();
                const auto Selected=T::CaptureNativeAstGroundSelection(*Pawn,G,FVector(Measure.front.x,0,Measure.front.z),FVector(Side,0,0),Selection);
                UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_SELECT player=%d status=%d type=%u style=%u in=%u out=%u state=%u vault=%.3f speed=%.3f pose_start=%.6f ms=%.3f"),
                    V.PlayerId,int32(Selected),unsigned(Selection.ParkourType),unsigned(Style),unsigned(Selection.InState),unsigned(Selection.OutState),
                    unsigned(G.CurrentState),G.VaultHeight,G.CharacterMovementSpeed,Selection.StartTime,(FPlatformTime::Seconds()-SelectionStart)*1000.);
                if(Selected!=T::EAstAirCapture::Captured)continue;
                const auto* Def=V.CatchCatalogue.FindByPredicate([&](const auto& X){
                    return X.OutwardSide==Side&&X.Candidate.ParkourType==Selection.ParkourType&&X.Candidate.Montage==Selection.Montage&&
                        X.Candidate.ClimbStyle==Style&&X.Candidate.InState==Selection.InState&&X.Candidate.OutState==Selection.OutState;
                });
                auto DenyGround=[&](const TCHAR* Why){
                    UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_REFUSE player=%d reason=%s type=%u"),V.PlayerId,Why,unsigned(Selection.ParkourType));
                };
                if(!Def||!T::NativeAstGroundCatchAsset(Def->Candidate.ParkourType)){DenyGround(TEXT("selected_definition"));continue;}
                if(Selection.StartTime>=Def->Warp.WindowEnd){DenyGround(TEXT("selected_clip_window"));continue;}
                const T::CapsuleProfile SelectedCapsule{Def->Definition.profile,V.HX,V.HZ,.01};
                const auto SelectedField=F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,Scope,SelectedCapsule,Coverage,
                    [](const pwg::field::Material& M){return M.solid?uint64(M.traversal):0;});
                if(!SelectedField.field||!F::hostFieldSupport(*SelectedField.field,Target.descriptor,*Joint)){DenyGround(TEXT("selected_field_support"));continue;}
                const T::Vec2 Hang{Measure.front.x+Def->Definition.gripOffsets[1].x,Measure.front.z+Def->Definition.gripOffsets[1].z};
                if(T::sweepCapsulePath(SelectedField.field->view(),SelectedCapsule,{{Center,0},{Hang,0}},SelectedField.field->geometry(),1).evidence.status!=T::Availability::Valid){DenyGround(TEXT("selected_clearance"));continue;}
                auto Registry=AuthorityRegistry();
                const auto Receipt=Registry?Joint->capture(std::move(*Registry),uint64_t(V.PlayerId),SelectedTraversalReceipt32()):std::nullopt;
                const auto Obstacles=Receipt?AuthorityCatchObstacles32(SelectedField,Receipt->seed,V.Key,Coverage,
                    [&](d32::Key K){return Solver->bindingValid(K);}):std::nullopt;
                if(!Obstacles||Obstacles->sweep(SelectedCapsule,Hang,Hang,{},0.,true)!=T::Availability::Valid||Joint->bundle()!=B||Clock->tick()!=Tick){DenyGround(TEXT("selected_inventory"));continue;}
                bool Blocked=false;
                for(const auto& O:Pawns)if(O.Key!=V.Key){
                    if(!Solver->bindingValid(O.Key)){Blocked=true;break;}
                    const auto P=Solver->pose(O.Key).p;
                    const double Stem=V.HZ-V.HX+O.HZ-O.HX,OtherStem=O.HZ-O.HX;
                    if(T::detail::segmentDistance(Center,Hang,{P.x,P.z-Stem},{P.x,P.z+Stem})<V.HX+O.HX||
                       T::detail::segmentDistance(GroundStart,GroundEnd,{P.x,P.z-OtherStem},{P.x,P.z+OtherStem})<25.+O.HX||
                       T::detail::segmentDistance(PathStart,Measure.front,{P.x,P.z-OtherStem},{P.x,P.z+OtherStem})<15.+O.HX||
                       (G.LedgeType==1&&T::detail::segmentDistance(BackFloorStart,BackFloorEnd,{P.x,P.z-OtherStem},{P.x,P.z+OtherStem})<35.+O.HX)){
                        Blocked=true;break;
                    }
                }
                if(Blocked||V.CatchSequence==MAX_uint64){DenyGround(TEXT("selected_other_or_sequence"));continue;}
                D Offer;Offer.scope=Scope;Offer.sequence=++V.CatchSequence;
                Offer.start=Tick+T::NativeAstGroundOfferLeadTicks;Offer.expires=Offer.start+300;
                Offer.definition=Def->Definition.id;Offer.definitionRevision=Def->Definition.revision;Offer.asset=Def->Definition.asset;
                Offer.assetRevision=Def->Definition.assetRevision;Offer.profile=Def->Definition.profile;Offer.targets[0]=Target.descriptor;
                Offer.initial=d32::terrain::j3::TerrainStartClip{Selection.Section,Selection.StartTime,Selection.Rate};
                T::FNativeAstAirSelection Checked;
                if(!CatchStartSelection32(Offer,*Def,Checked)||!J3Peer->QueueTraversal(Offer,B->bound,Tick)){DenyGround(TEXT("selected_offer"));continue;}
                V.CatchOffer=FPawn32::FCatchOffer{Offer,Selection,In.jump};V.CatchLastRequest=Tick;
                UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_DEFER_JUMP player=%d sequence=%llu tick=%llu jump=%.3f"),
                    V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Tick,In.jump);
                In.jump=0;
                UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_INGRESS player=%d sequence=%llu tick=%llu start=%llu type=%u pose_start=%.6f"),
                    V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Tick,(unsigned long long)Offer.start,unsigned(Selection.ParkourType),Selection.StartTime);
                return;
            }
            // Original Find Parkour Location checks the authored support
            // and block-path predicates before returning LedgeValid.
            // No fallback after incomplete evidence or an eligible ledge
            // rejected by any later selector/owner/ACK gate.
            if(Eligibility.completeMiss()&&Joint->bundle()==B&&Clock->tick()==Tick){
                UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_AUTHORED_TRACE_MISS player=%d tick=%llu candidates=%d"),
                    V.PlayerId,(unsigned long long)Tick,int32(Ordered.size()));
                CaptureVerticalStartIngress(V,Params,In,Ground,Side);
            }
            return;
        }
        CaptureStaticAirIngress32(V,Params,In,Ground,false);
    }
    void CaptureStaticAirIngress32(FPawn32& V,const FSimulationTickParams& Params,
        const d32::Input& In,const d32::ContactView& Ground,bool LocalBasin){
        namespace T=pwg::traversal;namespace F=pwg::field::traversal32;
        using D=d32::terrain::j3::TerrainActionDependency;
        const auto B=Joint->bundle();const uint64 Tick=Clock->tick();
        if(!B||!B->bound||!Tick)return;
        // Original AST attempts air catches during airborne movement, not
        // only on a second jump edge (which Mover may suppress in air).
        // Bounded authority queries, real direction intent even at a wall.
        const auto Direction=Params.ProposedMove.DirectionIntent.X;
        if(!Params.ProposedMove.bHasDirIntent||!FMath::IsFinite(Direction)||
           FMath::Abs(Direction)<.01||Ground.support.id||Params.TimeStep.bIsResimulating||
           (V.CatchLastRequest&&Tick-V.CatchLastRequest<6))return;
        if(LocalBasin||PWGv3PhysicsRuntime::NativeAstInputRequested()){
            const auto* Cmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FPWGv3AstInputCmd>();
            if(!Cmd||Cmd->AirCheck!=1||Cmd->DropCheck)return;
            UE_LOG(LogGP020C,Display,TEXT("GP040_AST_AUTH_INPUT player=%d generation=%d native=%d tick=%llu air=1 local=%d"),
                V.PlayerId,V.PawnEpoch,Params.TimeStep.ServerFrame,(unsigned long long)Tick,int32(V.bLocal));
        }
        V.CatchLastRequest=Tick;
        auto* Pawn=V.Pawn.Get();if(!Pawn)return;
        const auto Actual=Solver->pose(V.Key);
        UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_REQUEST player=%d tick=%llu direction=%.3f target=%.3f x=%.3f z=%.3f"),
            V.PlayerId,(unsigned long long)Tick,Direction,In.targetX,Actual.p.x,Actual.p.z);
        const int Side=Direction>0?-1:1;
        const auto Pose=Solver->pose(V.Key);
        const T::Vec2 Center{Pose.p.x,Pose.p.z};
        // Actual AirPredictPath pins: +20 forward/up, 50cm forward, sphere
        // radius50. Static convex terrain only in this first request pilot.
        const T::Vec2 Probe{Center.x-70*Side,Center.z+20};
        const T::Scope Scope{B->bound->id.content.request.world,Epoch,uint64(V.PlayerId),uint64(V.PawnEpoch)};
        const T::FeatureCoverage Coverage=LocalBasin?
            T::FeatureCoverage{{std::min(Center.x,Probe.x)-100.,std::min(Center.z,Probe.z)-100.},
                               {std::max(Center.x,Probe.x)+100.,std::max(Center.z,Probe.z)+100.}}:
            T::FeatureCoverage{{Probe.x-50,Probe.z-50},{Probe.x+50,Probe.z+50}};
        const auto* Profile=V.CatchCatalogue.FindByPredicate([&](const auto& X){return X.OutwardSide==Side&&X.Candidate.ClimbStyle==0&&X.Candidate.ParkourType>=94;});
        if(!Profile)return;
        const T::CapsuleProfile Capsule{Profile->Definition.profile,V.HX,V.HZ,.01};
        const T::LedgeProfile Ledge{{Capsule.revision,1,50,0,.99,{0,1}},Capsule,
            std::abs(Profile->Definition.gripOffsets[1].x),-Profile->Definition.gripOffsets[1].z,Side};
        auto Field=F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,Scope,Capsule,Coverage,
            [](const pwg::field::Material& M){return M.solid?uint64(M.traversal):0;},LocalBasin);
        if(!Field.field){UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_REFUSE player=%d reason=field"),V.PlayerId);return;}
        const auto Targets=Field.field->ledges(Ledge,Probe,Center);
        UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_QUERY player=%d status=%d count=%d visited=%d edges=%d"),
            V.PlayerId,int32(Targets.status),int32(Targets.targets.size()),int32(Targets.visited),int32(Targets.edgeVisits));
        if(Targets.status!=T::LedgeStatus::Ready||Targets.targets.empty())return;
        // CP43: admission uses the actual complete native inventory at this
        // tick. This is instantaneous evidence only; it is not a certificate
        // of a moving body's future trajectory.
        auto NetObstacles=[&](){
            const double InventoryStart=FPlatformTime::Seconds();
            auto Registry=AuthorityRegistry();
            const auto Receipt=Registry?Joint->capture(std::move(*Registry),uint64_t(V.PlayerId),
                SelectedTraversalReceipt32()):std::nullopt;
            auto Out=Receipt?AuthorityCatchObstacles32(Field,Receipt->seed,V.Key,Coverage,
                [&](d32::Key K){return Solver->bindingValid(K);}):std::nullopt;
            UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_OBSTACLE_FRAME player=%d tick=%llu role=authority valid=%d bodies=%d ms=%.3f"),
                V.PlayerId,(unsigned long long)Tick,int32(bool(Out)),Out?int32(Out->obstacles.size()):0,
                (FPlatformTime::Seconds()-InventoryStart)*1000.);
            return Out;
        };
        // The exact standalone native world seal has one capsule and only
        // canonical static contours; there cannot be another dynamic obstacle.
        const auto Obstacles=LocalBasin?std::optional<F::NativeMovingFrame>{}:NetObstacles();
        if((LocalBasin?!GuidedBasinAstOwnerMatches32(V):!Obstacles)||Joint->bundle()!=B||Clock->tick()!=Tick)return;
        for(const auto& Target:Targets.targets){
            if(Obstacles&&Obstacles->sweep(Capsule,Target.hangCenter,Target.hangCenter,{},0.,true)!=T::Availability::Valid)continue;
            // Exact known two-capsule inventory. Check the other actual
            // capsule along the conservative linear approach envelope;
            // original nonlinear root trajectory still needs per-step proof.
            bool Blocked=false;
            for(const auto& O:Pawns)if(O.Key!=V.Key){
                if(!Solver->bindingValid(O.Key)){Blocked=true;break;}
                const auto P=Solver->pose(O.Key).p;
                const double Stem=V.HZ-V.HX+O.HZ-O.HX;
                if(T::detail::segmentDistance(Center,Target.hangCenter,{P.x,P.z-Stem},{P.x,P.z+Stem})<V.HX+O.HX){
                    Blocked=true;break;
                }
            }
            if(Blocked||!F::hostFieldSupport(*Field.field,Target.descriptor,*Joint)){
                UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_REFUSE player=%d reason=other_or_support"),V.PlayerId);continue;
            }
            const auto& LedgeAnchor=Target.anchor;
            const auto Interior=Field.field->geometry().interior({LedgeAnchor.x-Side,LedgeAnchor.z-Profile->HalfHeightCm},Field.field->view());
            if(Interior==T::Interior::Unknown)continue;
            const uint8 Style=Interior==T::Interior::Solid?0:1;
            const auto* Def=V.CatchCatalogue.FindByPredicate([&](const auto& X){return X.OutwardSide==Side&&X.Candidate.ClimbStyle==Style&&X.Candidate.ParkourType>=94;});
            if(!Def||!d32::sameVec(Def->Definition.gripOffsets[1],Profile->Definition.gripOffsets[1]))continue;
            T::FNativeAstAirSelection Selection;
            const auto Capture=T::CaptureNativeAstCatchSelection(*Pawn,FVector(LedgeAnchor.x,0,LedgeAnchor.z),FVector(Side,0,0),Style,Selection);
            UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_SELECT player=%d status=%d style=%u x=%.3f z=%.3f"),
                V.PlayerId,int32(Capture),unsigned(Style),LedgeAnchor.x,LedgeAnchor.z);
            if(Capture!=T::EAstAirCapture::Captured||Selection.Montage!=Def->Candidate.Montage||
               Selection.ParkourType!=Def->Candidate.ParkourType)continue;
            if(V.CatchSequence==MAX_uint64)return;
            D Offer;Offer.scope=Scope;Offer.sequence=++V.CatchSequence;
            // Compare a shorter presentation lead only in a local,
            // explicitly opted-in no-save test. Exact ACK and all
            // authority/per-step clearance still gate activation.
            const auto* CmdLine=FCommandLine::Get();
            const bool ShortLead=FParse::Param(CmdLine,TEXT("PWGv3GP060CatchLead6"))&&
                FParse::Param(CmdLine,TEXT("PWGv3GP060ClimbSmoke"))&&PWGv3ManualR3::IntegratedTerrainRequested();
            Offer.start=Tick+(LocalBasin?1:FParse::Param(CmdLine,TEXT("PWGv3GP040CatchMotor"))?(ShortLead?6:12):60);
            Offer.expires=Offer.start+300;
            Offer.definition=Def->Definition.id;Offer.definitionRevision=Def->Definition.revision;
            Offer.asset=Def->Definition.asset;Offer.assetRevision=Def->Definition.assetRevision;Offer.profile=Def->Definition.profile;
            Offer.targets[0]=Target.descriptor;
            Offer.initial=d32::terrain::j3::TerrainStartClip{Selection.Section,Selection.StartTime,Selection.Rate};
            T::FNativeAstAirSelection Checked;
            if(!CatchStartSelection32(Offer,*Def,Checked))continue;
            if(LocalBasin?!GuidedBasinAstOfferMatches32(V,Offer):!J3Peer->QueueTraversal(Offer,B->bound,Tick)){
                UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_REFUSE player=%d reason=queue"),V.PlayerId);return;
            }
            V.CatchOffer=FPawn32::FCatchOffer{Offer,Selection};
            if(LocalBasin)UE_LOG(LogGP020C,Display,TEXT("GP060_BASIN_AST_ACTIVE_OFFER tx=%llu sequence=%llu"),
                (unsigned long long)B->bound->id.content.nextTx,(unsigned long long)Offer.sequence);
            UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_INGRESS player=%d sequence=%llu tick=%llu start=%llu style=%u x=%.3f z=%.3f pose_start=%.6f"),
                V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Tick,(unsigned long long)Offer.start,unsigned(Style),LedgeAnchor.x,LedgeAnchor.z,Selection.StartTime);
            return;
        }
    }
    // Existing Resolve submits the next NP output frame, after this frame's
    // authoritative solver step. No separate clock, transform write, or
    // animation-driven physics. Active state is owned by World/Session.
    static bool ExactHeldOffer32(const pwg::traversal::ActionState& State,
            const d32::terrain::j3::TerrainActionDependency& Offer){
        const auto& P=State.ticket.plan;const auto& D=State.definition;
        if(!Offer.targets[0]||P.scope!=Offer.scope||P.sequence!=Offer.sequence||
           P.startTick!=Offer.start||P.expiresTick!=Offer.expires||P.profile!=Offer.profile||
           D.id!=Offer.definition||D.revision!=Offer.definitionRevision||
           D.asset!=Offer.asset||D.assetRevision!=Offer.assetRevision||D.profile!=Offer.profile)return false;
        for(unsigned I=1;I<pwg::traversal::RoleCount;++I)if(Offer.targets[I])return false;
        return true;
    }
    // PREPARE is not a geometry transition. Existing, independently admitted
    // native Front grips may continue on the exact still-visible old lease.
    // No new action, approach, successor, stale activation or hidden field.
    static bool ExactHeldNativeOffer32(const pwg::traversal::ActionState& State,
            const d32::terrain::j3::TerrainActionDependency& Offer,const pwg::j1::BoundLease& B,
            d32::Key Pawn,uint64_t Tick){
        namespace T=pwg::traversal;
        const auto& P=State.ticket.plan;const auto& D=State.definition;
        return B&&Offer.nativeFront&&Offer.nativeFront->valid()&&Offer.nativeFront->activation==B->id&&
            !Offer.predecessor&&!P.predecessor&&
            std::none_of(Offer.targets.begin(),Offer.targets.end(),[](const auto& X){return bool(X);})&&
            d32::validActionState(State,Pawn,Tick)&&State.ticket.active&&!State.suspended&&
            State.ticket.phase==T::Phase::Attached&&State.ticket.held==T::bit(T::Role::Front)&&
            D.modes[unsigned(T::Phase::Attached)]==T::DriveMode::Grip&&
            D.supportRoles[unsigned(T::Phase::Attached)]==T::Role::Front&&
            P.scope==Offer.scope&&P.sequence==Offer.sequence&&P.startTick==Offer.start&&P.expiresTick==Offer.expires&&
            P.profile==Offer.profile&&D.id==Offer.definition&&D.revision==Offer.definitionRevision&&
            D.asset==Offer.asset&&D.assetRevision==Offer.assetRevision&&D.profile==Offer.profile&&
            d32::sameRef(P.targets[0],Offer.nativeFront->ref)&&Tick+1<Offer.expires;
    }
    void PrepareCatchMotor(FPawn32& V,UMoverComponent& M,const FSimulationTickParams& Params,d32::Input& In,
                            const d32::ContactView& Ground){
        namespace T=pwg::traversal;
        namespace F=pwg::field::traversal32;
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchMotor"))||!Solver||!Clock)return;
        const auto Prior=Solver->traversalAction(V.Key);
        const bool Active=Prior&&Prior->ticket.active;
        const uint64 Tick=Clock->tick(),Next=Tick+1;
        if(V.ReachOffer&&!Params.TimeStep.bIsResimulating&&(!Active||Prior->suspended||
           Prior->ticket.phase!=T::Phase::Attached||Prior->ticket.plan.sequence!=V.ReachOffer->Dependency.predecessor||
           !JointInteractive()||(Joint&&Joint->busy())||Tick>=V.ReachOffer->Dependency.expires))ClearReachOffer(V);
        if(V.HangUpOffer&&(!Active||Next>V.HangUpOffer->Dependency.start||!JointInteractive()||(Joint&&Joint->busy())))V.HangUpOffer.reset();
        const bool SuccessorDue=Active&&V.HangUpOffer&&Next==V.HangUpOffer->Dependency.start;
        // Match AP's pending release-before-successor order. The away
        // direction belongs to the currently held grip, never the future
        // successor (whose side can be reversed by BackHop).
        const auto* SourceDef=SuccessorDue?V.CatchCatalogue.FindByPredicate([&](const auto& Row){
            const auto& A=Row.Definition;const auto& P=Prior->definition;
            return A.id==P.id&&A.revision==P.revision&&A.asset==P.asset&&A.assetRevision==P.assetRevision&&A.profile==P.profile;
        }):nullptr;
        const bool Successor=T::NativeAstSuccessorAllowed(SuccessorDue,SourceDef!=nullptr,
            SuccessorDue&&CatchReleaseDrop32(*Prior,Params),
            SourceDef&&CatchReleaseDirection32(*Prior,*SourceDef,Params));
        const bool Starting=!Active||Successor;
        auto Refuse=[&](const TCHAR* Why){
            if(Successor){
                if(T::nativeVerticalSuccessAsset(V.HangUpOffer->Dependency.asset)){
                    UE_LOG(LogGP020C,Display,TEXT("GP040_VERTICAL_SUCCESS_DENY player=%d tick=%llu reason=%s retain_start=1"),V.PlayerId,(unsigned long long)Next,Why);
                }else if(T::NativeAstLedgeHopAsset(V.HangUpOffer->Dependency.asset)){
                    UE_LOG(LogGP020C,Display,TEXT("GP040_HOP_START_DENY player=%d tick=%llu reason=%s retain_grip=1"),V.PlayerId,(unsigned long long)Next,Why);
                }else{
                    UE_LOG(LogGP020C,Display,TEXT("GP040_HANG_START_DENY player=%d tick=%llu reason=%s retain_grip=1"),V.PlayerId,(unsigned long long)Next,Why);
                }
                V.HangUpOffer.reset();
                // Retry the unchanged old action in this same interval.
                PrepareCatchMotor(V,M,Params,In,Ground);return;
            }
            V.HangUpOffer.reset();
            if(Active){
                In={V.Key,0,0,false,d32::abortTraversal(*Prior,Next)};
                UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_ABORT player=%d sequence=%llu tick=%llu reason=%s"),
                    V.PlayerId,(unsigned long long)Prior->ticket.plan.sequence,(unsigned long long)Next,Why);
            }else if(V.CatchOffer){
                const auto& O=V.CatchOffer->Dependency;
                const float Jump=V.CatchOffer->DeferredJump;
                UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_START_DENY player=%d tick=%llu reason=%s"),
                    V.PlayerId,(unsigned long long)Next,Why);
                // Only return a real deferred original jump on the same
                // exact still-admitted ground owner and fixed input frame.
                // No restoration after an action acquired its motor.
                if(T::NativeAstDeferredGroundAsset(O.asset)&&Jump>50.f&&Jump<=700.f&&FMath::IsFinite(Jump)&&
                   Next>=O.start&&Next-O.start<=1&&O.scope.domainEpoch==Epoch&&O.scope.pawn==uint64(V.PlayerId)&&
                   O.scope.pawnEpoch==uint64(V.PawnEpoch)&&Ground.support.id&&Solver->bindingValid(Ground.support)&&
                   Joint&&JointInteractive()&&!Joint->busy()&&J3NativeMatches(V)&&
                   !Params.TimeStep.bIsResimulating&&int64(Params.TimeStep.ServerFrame)+1==Clock->nextNative()){
                    In.jump=Jump;
                    UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_FALLBACK player=%d sequence=%llu tick=%llu jump=%.3f"),
                        V.PlayerId,(unsigned long long)O.sequence,(unsigned long long)Next,Jump);
                }
            }
            V.CatchOffer.reset();
        };
        if(!V.CatchOffer){if(Active)Refuse(TEXT("missing_offer"));return;}
        const auto& Chosen=Successor?*V.HangUpOffer:*V.CatchOffer;
        const auto& Offer=Chosen.Dependency;
        const bool LocalBasin=J1Active.isGuidedBasinLocal();
        if(LocalBasin&&!GuidedBasinAstOfferMatches32(V,Offer)){Refuse(TEXT("local_owner"));return;}
        if(!Active&&Next<Offer.start)return;
        if(!Active&&Next!=Offer.start){
            if(Prior&&Prior->ticket.plan.sequence==Offer.sequence&&!Prior->ticket.active){
                UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_TERMINAL player=%d sequence=%llu tick=%llu grip_lost=%d"),
                    V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Tick,int32(Solver->traversalGripLost(V.Key)));
                V.CatchOffer.reset();V.CatchLastRequest=Tick;return;
            }
            Refuse(TEXT("missed_start"));return;
        }
        if(Offer.nativeFront){
            auto B=Joint?Joint->bundle():nullptr;
            if(!B&&!Starting&&Active&&Joint&&F5&&F5->ProductMode())
                B=Joint->retainedNativeGripBundle(V.Key,*Prior);
            // The immutable action lifetime is not extended by a field cutover.
            // Report the actual expiry separately from lost admission/support.
            if(Active&&Next>=Offer.expires){Refuse(TEXT("native_expired"));return;}
            const bool PrepareHeld=!Starting&&Active&&B&&ExactHeldNativeOffer32(*Prior,Offer,B->bound,V.Key,Tick);
            const bool Migrated=PrepareHeld&&Joint&&J3Peer&&J3Peer->AllowsMigratedGrip(B->bound)&&Joint->retainedNativeGrip(V.Key,*Prior);
            if(Successor||!NativeObjectContract||!B||(!JointInteractive()&&!Migrated)||(Joint->busy()&&!PrepareHeld)||!J3Peer||!J3NativeMatches(V)||
               Params.TimeStep.bIsResimulating||int64(Params.TimeStep.ServerFrame)+1!=Clock->nextNative()||
               Offer.nativeFront->activation!=B->bound->id||
               (Starting&&(bool(Ground.support.id)!=T::NativeAstGroundStartAsset(Offer.asset)||
                   !J3Peer->TraversalReady(Offer,B->bound,Tick)))){
                if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040WorldMetrics"))){
                    // Evidence only on the already rejected gate. Do not
                    // change its conditions, timing, input or ownership.
                    UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_GATE_DETAIL player=%d sequence=%llu tick=%llu start=%llu successor=%d contract=%d bundle=%d interactive=%d migrated=%d busy=%d prepare_held=%d peer=%d owner=%d replay=%d server_frame=%lld next_native=%llu activation=%d starting=%d ground=%d ground_expected=%d ready=%d"),
                        V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Tick,(unsigned long long)Offer.start,
                        int32(Successor),int32(bool(NativeObjectContract)),int32(bool(B)),int32(JointInteractive()),int32(Migrated),
                        int32(Joint&&Joint->busy()),int32(PrepareHeld),int32(bool(J3Peer)),int32(J3NativeMatches(V)),
                        int32(Params.TimeStep.bIsResimulating),(long long)Params.TimeStep.ServerFrame,(unsigned long long)Clock->nextNative(),
                        int32(B&&Offer.nativeFront->activation==B->bound->id),int32(Starting),int32(bool(Ground.support.id)),
                        int32(T::NativeAstGroundStartAsset(Offer.asset)),int32(B&&J3Peer&&J3Peer->TraversalReady(Offer,B->bound,Tick)));
                }
                Refuse(TEXT("native_gate"));return;
            }
            const auto* Def=V.CatchCatalogue.FindByPredicate([&](const auto& X){return X.Definition.id==Offer.definition&&X.Definition.revision==Offer.definitionRevision&&X.Definition.assetRevision==Offer.assetRevision;});
            auto* Scratch=M.GetSimBlackboard_Mutable();
            if(!Def||!Scratch||(Active&&(CatchReleaseDrop32(*Prior,Params)||CatchReleaseDirection32(*Prior,*Def,Params)))){Refuse(TEXT("native_release_or_definition"));return;}
            const bool WorldMetrics=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040WorldMetrics"));
            const double ReceiptBegin=WorldMetrics?FPlatformTime::Seconds():0.;
            auto Registry=AuthorityRegistry();
            const auto Receipt=Registry?(Migrated&&!JointInteractive()?
                Joint->captureRetainedNativeGrip(V.Key,*Prior,std::move(*Registry),uint64(V.PlayerId)):
                Joint->capture(std::move(*Registry),uint64(V.PlayerId),SelectedTraversalReceipt32())):std::nullopt;
            const auto Closure=VaultGeometry(B->bound);
            const double ReceiptEnd=WorldMetrics?FPlatformTime::Seconds():0.;
            if(!Receipt||!Closure){Refuse(TEXT("native_receipt"));return;}
            const auto Pose=Solver->pose(V.Key);const T::Vec2 Center{Pose.p.x,Pose.p.z};
            const T::CapsuleProfile Cap{Def->Definition.profile,V.HX,V.HZ,.01};const auto Coverage=CatchCoverage32(*Def,Center);
            const auto Materials=[](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;};
            const double WorldBegin=WorldMetrics?FPlatformTime::Seconds():0.;
            const auto Field=Migrated&&!JointInteractive()?F::seedField({B->bound,Closure->stamp(),Tick},B->bound,Receipt->seed,
                V.Key,Offer.scope,Cap,Coverage,Materials,[&](d32::Key K){return Solver->bindingValid(K);}):
                F::hostField({B->bound,Closure->stamp(),Tick},*Joint,V.Key,Offer.scope,Cap,Coverage,Materials);
            const double MotorBegin=WorldMetrics?FPlatformTime::Seconds():0.;
            const auto Frame=PrepareNativeFront32(Offer,*Def,*Closure,*NativeObjectContract,*Receipt,J3Roster(),uint64(V.PlayerId),V.Key,Field,Coverage,
                Active?&*Prior:nullptr,Params,*Scratch,[&](d32::Key K){return Solver->bindingValid(K);},Ground);
            if(WorldMetrics){
                const double End=FPlatformTime::Seconds();
                UE_LOG(LogGP020C,Display,TEXT("GP040_WORLD_ACTION_COST role=authority player=%d tick=%llu sequence=%llu asset=%u resim=0 runs=%llu ready=%d ms=%.6f"),
                    V.PlayerId,(unsigned long long)Next,(unsigned long long)Offer.sequence,unsigned(Offer.asset),(unsigned long long)B->bound->source->totalRuns,
                    int32(bool(Frame)),(End-WorldBegin)*1000.);
                // Distinct actual scopes: authority receipt/closure vs AP
                // batch/restore. Do not compare their total as equal work.
                UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_OWNER_COST role=authority player=%d tick=%llu tx=%llu sequence=%llu profile=%llu body=%llu asset=%u side=%u resim=0 runs=%llu ready=%d phase=%d held=%u receipt_ms=%.6f field_ms=%.6f prepare_ms=%.6f field_prepare_ms=%.6f"),
                    V.PlayerId,(unsigned long long)Next,(unsigned long long)B->bound->id.content.nextTx,(unsigned long long)Offer.sequence,
                    (unsigned long long)Def->Definition.profile,(unsigned long long)Offer.nativeFront->body.id,unsigned(Offer.asset),
                    unsigned(B->bound->finalRoot->config().side),(unsigned long long)B->bound->source->totalRuns,int32(bool(Frame)),
                    Frame?int32(Frame->state.ticket.phase):INDEX_NONE,Frame?unsigned(Frame->state.ticket.held):0u,
                    (ReceiptEnd-ReceiptBegin)*1000.,(MotorBegin-WorldBegin)*1000.,(End-MotorBegin)*1000.,(End-WorldBegin)*1000.);
            }
            const auto ConfirmedBundle=Migrated&&!JointInteractive()?Joint->retainedNativeGripBundle(V.Key,*Prior):Joint->bundle();
            if(!Frame||ConfirmedBundle!=B||Clock->tick()!=Tick){Refuse(TEXT("native_motor"));return;}
            In={V.Key,0,0,false,*Frame};
            if(Joint->busy()&&PrepareHeld)UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_GRIP_PREPARE_HOLD player=%d tick=%llu tx=%llu body=%llu"),V.PlayerId,
                (unsigned long long)Next,(unsigned long long)B->bound->id.content.nextTx,(unsigned long long)Offer.nativeFront->body.id);
            if(Starting||Next%15==0)UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_CATCH_MOTOR role=authority player=%d tick=%llu body=%llu"),V.PlayerId,(unsigned long long)Next,(unsigned long long)Offer.nativeFront->body.id);
            return;
        }
        const bool Interactive=JointInteractive();
        auto HeldBundle=Joint?Joint->bundle():nullptr;
        if(!HeldBundle&&!Interactive&&!Starting&&Active&&Joint&&F5&&F5->ProductMode()&&
           Offer.targets[0]&&ExactHeldOffer32(*Prior,Offer))
            HeldBundle=Joint->retainedGripBundle(V.Key,*Prior,*Offer.targets[0]);
        // Only a migrated Front grip can survive the closed viewport/ACK
        // gate, from this actual NP input. No new action or missing input.
        const auto MigratedSupport=!Interactive&&!Starting&&Active&&Joint&&HeldBundle&&
            bJ3&&!bAttached&&(!F5||F5->ProductMode())&&J3Members&&J3Members->phase()==d32::terrain::j3::MembershipPhase::Pair&&
            J3Peer&&J3Peer->AllowsMigratedGrip(HeldBundle->bound)&&Pawns.Num()==2&&Objects.Num()==0&&
            J3NativeMatches(Pawns[0])&&J3NativeMatches(Pawns[1])&&Offer.targets[0]&&ExactHeldOffer32(*Prior,Offer)?
            Joint->retainedGripSupport(V.Key,*Prior,*Offer.targets[0]):std::nullopt;
        if(!Joint||(!Interactive&&!MigratedSupport)||(!LocalBasin&&(!J3Peer||!J3NativeMatches(V)))||
           (Joint->busy()&&(Starting||!Active||!ExactHeldOffer32(*Prior,Offer)))||
           !Offer.targets[0]||Params.TimeStep.bIsResimulating||
           int64(Params.TimeStep.ServerFrame)+1!=Clock->nextNative()||
           (Active&&(Prior->suspended||(!Successor&&Prior->ticket.plan.sequence!=Offer.sequence)))||
           Next>=Offer.expires){Refuse(TEXT("owner_or_expired"));return;}
        const auto B=MigratedSupport?HeldBundle:Joint->bundle();
        if(!B||Offer.targets[0]->activation!=B->bound->id||
           (Starting&&((!LocalBasin&&!J3Peer->TraversalReady(Offer,B->bound,Tick))||
               (bool(Ground.support.id)!=T::NativeAstGroundStartAsset(Offer.asset))))){
            Refuse(TEXT("ack_or_ground_or_geometry"));return;
        }
        const auto* Def=V.CatchCatalogue.FindByPredicate([&](const auto& X){
            const auto& D=X.Definition;return D.id==Offer.definition&&D.revision==Offer.definitionRevision&&
                D.asset==Offer.asset&&D.assetRevision==Offer.assetRevision&&D.profile==Offer.profile;
        });
        const bool StaticVault=Def&&Def->VaultRun&&d32::terrain::j3::vaultRunAsset(Offer.asset)&&SelectedTraversalReceipt32()==d32::wire::TraversalReceipt::Version2Owners;
        if(!Def||(!StaticVault&&Objects.Num()!=0)||Pawns.Num()!=(LocalBasin?1:2)){Refuse(TEXT("catalogue_or_inventory"));return;}
        auto* Asset=Def->Candidate.Montage.Get();
        auto* Blackboard=M.GetSimBlackboard_Mutable();
        if(!Asset||!Blackboard){Refuse(TEXT("asset_or_blackboard"));return;}
        const auto Pose=Solver->pose(V.Key);
        const T::Vec2 Center{Pose.p.x,Pose.p.z};
        // Actual current immutable geometry remains valid for the one
        // upcoming command interval. A cutover clears queued inputs in
        // JointBoundary before advance; no stale support motor survives.
        const T::CapsuleProfile Capsule{Def->Definition.profile,V.HX,V.HZ,.01};
        const T::FeatureCoverage Coverage=LocalBasin?GuidedBasinCatchCoverage32(*Def,Center):CatchCoverage32(*Def,Center);
        const auto Materials=[](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;};
        const bool WorldMetrics=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040WorldMetrics"));
        const bool FieldPerf=WorldMetrics||(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FieldPerf"))&&(!Active||Next%15==0));
        const double FieldStart=FieldPerf?FPlatformTime::Seconds():0.;
        const auto Current=MigratedSupport?
            F::FieldFrame{T::BoundFieldTraversal::build({Offer.scope,Tick,Capsule.revision,B->bound->id.content.job,true},
                B->bound,B->bound,Tick,Coverage,Materials),Center}:
            F::hostField({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,Offer.scope,Capsule,Coverage,Materials,LocalBasin);
        if(Def->VerticalStart||Def->VerticalSuccess){
            if(!Interactive||Joint->busy()||(Def->VerticalStart&&Successor)||!Current.field){Refuse(TEXT("vertical_owner"));return;}
            if(Def->VerticalSuccess&&!Successor&&Active&&(CatchReleaseDrop32(*Prior,Params)||CatchReleaseDirection32(*Prior,*Def,Params))){Refuse(TEXT("vertical_release"));return;}
            auto Registry=AuthorityRegistry();
            const auto Receipt=Registry?Joint->capture(std::move(*Registry),uint64_t(V.PlayerId),SelectedTraversalReceipt32()):std::nullopt;
            auto Binding=[&](d32::Key K){return Solver->bindingValid(K);};
            const auto Inventory=Receipt?AuthorityCatchObstacles32(Current,Receipt->seed,V.Key,Coverage,Binding):std::nullopt;
            if(!Inventory){Refuse(TEXT("vertical_inventory"));return;}
            const auto* Previous=Successor?V.CatchCatalogue.FindByPredicate([&](const auto& X){return Prior&&X.VerticalStart&&X.Definition.revision==Prior->definition.revision;}):nullptr;
            if(Def->VerticalSuccess&&!Active){Refuse(TEXT("vertical_requires_predecessor"));return;}
            const auto Prepared=Def->VerticalSuccess?d32::verticalowner::prepareSuccess(*Def,Offer,Current,*Inventory,Receipt->seed,V.Key,Ground,Capsule,
                *Prior,Previous,Params,*Blackboard,Binding):d32::verticalowner::prepare(*Def,Offer,Current,*Inventory,Receipt->seed,V.Key,Ground,Capsule,
                Active?&*Prior:nullptr,Params,*Blackboard,Binding);
            if(!Prepared||Joint->bundle()!=B||Clock->tick()!=Tick){Refuse(TEXT("vertical_step"));return;}
            d32::AcceptedTraversalFrame Frame{Prepared->step.next,{}};
            if(Prepared->step.status==T::ActionStatus::Ready){
                const auto Body=Solver->nativeBody(Prepared->wall);
                if(!b2Body_IsValid(Body)||b2Body_GetType(Body)!=b2_staticBody){Refuse(TEXT("vertical_wall"));return;}
                const auto Local=d32::cm(b2Body_GetLocalPoint(Body,d32::meters({float(Prepared->anchor.x),float(Prepared->anchor.z)})));
                Frame.drive=d32::NativeTraversalDrive{Prepared->step.drive.command,Prepared->wall,Local};
            }
            if(!d32::validAcceptedTraversal(Frame,V.Key,Next)){Refuse(TEXT("vertical_frame"));return;}
            In={V.Key,0,0,false,Frame};
            if(Starting)V.CatchOffer->DeferredJump=0;
            if(Starting||!Frame.state.ticket.active||Next%15==0)
                UE_LOG(LogGP020C,Display,TEXT("GP040_VERTICAL_MOTOR role=authority player=%d tick=%llu active=%d clip=%.6f x=%.3f z=%.3f grounded=%d"),
                    V.PlayerId,(unsigned long long)Next,int32(Frame.state.ticket.active),Frame.state.clip.position,Center.x,Center.z,int32(bool(Ground.support.id)));
            if(Successor){
                UE_LOG(LogGP020C,Display,TEXT("GP040_VERTICAL_SUCCESS_START player=%d sequence=%llu tick=%llu previous=%llu"),
                    V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Next,(unsigned long long)Prior->ticket.plan.sequence);
                V.CatchOffer=std::move(V.HangUpOffer);V.HangUpOffer.reset();
            }
            return;
        }
        if(Def->Vault11||Def->VaultRun||Def->Vault5){
            if(!Interactive||Joint->busy()||Successor||!Current.field){Refuse(TEXT("vault_owner"));return;}
            if(Def->Vault5&&Active&&(CatchReleaseDrop32(*Prior,Params)||CatchReleaseDirection32(*Prior,*Def,Params))){Refuse(CatchReleaseDrop32(*Prior,Params)?TEXT("release_original_drop"):TEXT("release_direction"));return;}
            auto Registry=AuthorityRegistry();
            const auto Receipt=Registry?Joint->capture(std::move(*Registry),uint64_t(V.PlayerId),SelectedTraversalReceipt32()):std::nullopt;
            const auto Closure=VaultGeometry(B->bound);
            if(!Receipt||!Closure||!Closure->matches(*Receipt)||(StaticVault&&!NativeObjectReceiptMatches32(*Receipt,uint64(V.PlayerId)))){Refuse(TEXT("vault_receipt"));return;}
            auto Binding=[&](d32::Key K){return Solver->bindingValid(K);};
            const auto VaultRoster=J3Roster();
            const d32::vaultowner::VaultInventoryAdmission VaultAdmission=StaticVault?
                d32::vaultowner::VaultInventoryAdmission{NativeObjectContract.get(),&VaultRoster}:d32::vaultowner::VaultInventoryAdmission{};
            const auto P=Def->Vault5?RegisteredVault5Step32(*Def->Vault5,Offer,*Closure,Current,Receipt->seed,V.Key,Ground,Capsule,Coverage,Active?&*Prior:nullptr,Binding):
                Def->VaultRun?d32::vaultowner::StepRun(*Def->VaultRun,Offer,*Closure,Current,Receipt->seed,V.Key,Ground,Capsule,Coverage,
                Active?&*Prior:nullptr,Binding,VaultAdmission):d32::vaultowner::StepVault(*Def->Vault11,Offer,*Closure,Current,Receipt->seed,V.Key,Ground,Capsule,Coverage,
                Active?&*Prior:nullptr,Binding);
            if(WorldMetrics)UE_LOG(LogGP020C,Display,TEXT("GP040_WORLD_ACTION_COST role=authority player=%d tick=%llu sequence=%llu asset=%u resim=0 runs=%llu ready=%d ms=%.6f"),
                V.PlayerId,(unsigned long long)Next,(unsigned long long)Offer.sequence,unsigned(Offer.asset),(unsigned long long)B->bound->source->totalRuns,
                int32(bool(P)),(FPlatformTime::Seconds()-FieldStart)*1000.);
            if(!P||Joint->bundle()!=B||Clock->tick()!=Tick){Refuse(TEXT("vault_step"));return;}
            d32::AcceptedTraversalFrame Frame{P->step.next,{}};
            if(P->step.status==T::ActionStatus::Ready){
                const auto Body=Solver->nativeBody(P->floor);
                if(!b2Body_IsValid(Body)||b2Body_GetType(Body)!=b2_staticBody){Refuse(TEXT("vault_floor"));return;}
                const auto Local=d32::cm(b2Body_GetLocalPoint(Body,d32::meters({float(P->floorPoint.x),float(P->floorPoint.z)})));
                Frame.drive=d32::NativeTraversalDrive{P->step.drive.command,P->floor,Local};
            }
            if(!d32::validAcceptedTraversal(Frame,V.Key,Next)){Refuse(TEXT("vault_frame"));return;}
            In={V.Key,0,0,false,Frame};
            if(Starting)V.CatchOffer->DeferredJump=0;
            if(Starting||!Frame.state.ticket.active||Next%15==0)
                UE_LOG(LogGP020C,Display,TEXT("GP040_VAULT11_MOTOR role=authority player=%d sequence=%llu tick=%llu active=%d clip=%.6f x=%.3f z=%.3f support=%llu"),
                    V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Next,int32(Frame.state.ticket.active),Frame.state.clip.position,Center.x,Center.z,(unsigned long long)Ground.support.id);
            return;
        }
        const auto Support=MigratedSupport?MigratedSupport:
            (Current.field?F::hostFieldSupport(*Current.field,*Offer.targets[0],*Joint):std::nullopt);
        if(!Current.field||!Support){Refuse(TEXT("support"));return;}
        if((Joint->busy()||MigratedSupport)&&(!Active||Starting||!Current.field->retainsStaticGrip(*Prior,*Offer.targets[0]))){
            Refuse(TEXT("prepare_not_exact_grip"));return;
        }
        const T::View View{Offer.scope,Next,Def->Definition.profile,B->bound->id.content.job,true};
        const double FieldCurrent=FieldPerf?FPlatformTime::Seconds():0.;
        auto Field=Current.field->nextSameLease(B->bound,B->bound,Next);
        if(!Field||(MigratedSupport?Joint->retainedGripBundle(V.Key,*Prior,*Offer.targets[0]):Joint->bundle())!=B||Clock->tick()!=Tick||
           ((Joint->busy()||MigratedSupport)&&(!Active||Starting||!Current.field->retainsStaticGrip(*Prior,*Offer.targets[0])))){
            Refuse(TEXT("next_view"));return;
        }
        if(FieldPerf)UE_LOG(LogGP020C,Display,TEXT("GP040_MOTOR_FIELD_PERF role=authority player=%d tick=%llu resim=0 runs=%llu current_ms=%.6f next_ms=%.6f"),
            V.PlayerId,(unsigned long long)Next,(unsigned long long)B->bound->source->totalRuns,
            (FieldCurrent-FieldStart)*1000.,(FPlatformTime::Seconds()-FieldCurrent)*1000.);
        const auto Ref=Field->localRef(*Offer.targets[0]);
        const auto Evidence=Field->resolve(*Offer.targets[0]);
        if(!Ref||Evidence.status!=T::Availability::Valid){Refuse(TEXT("target"));return;}
        const auto& A=Evidence.anchor;
        const bool HangUp=T::NativeAstHangUpAsset(Offer.asset);
        const bool Hop=T::NativeAstLedgeHopAsset(Offer.asset);
        const bool Drop=T::NativeAstLowerDropAsset(Offer.asset);
        const auto DropRoute=Drop&&Starting?LowerDropTarget32(*Current.field,*Offer.targets[0],Capsule,*Def,Pose,Ground,*Support):std::nullopt;
        if(Drop&&Starting&&!DropRoute){Refuse(TEXT("lower_drop_ground_or_graph_target"));return;}
        const auto SourceRole=unsigned(T::Role::Support);
        const auto SourceRef=Hop&&Offer.targets[SourceRole]?Field->localRef(*Offer.targets[SourceRole]):std::nullopt;
        if(Hop&&(!SourceRef||!Offer.targets[SourceRole]||Offer.targets[SourceRole]->activation!=B->bound->id||
            (Starting&&(!Successor||!d32::sameRef(*SourceRef,Prior->ticket.plan.targets[0])))||
            ((Starting||Prior->ticket.phase==T::Phase::Approach)&&!F::hostFieldSupport(*Current.field,*Offer.targets[SourceRole],*Joint)))){
            Refuse(TEXT("hop_source"));return;
        }
        const bool BackHop=T::NativeAstBackHopAsset(Offer.asset);
        if(Hop&&Starting&&!(BackHop?BackHopTarget32(*Current.field,*Offer.targets[SourceRole],*Offer.targets[0],Capsule,*Def,Center):
            (VerticalHopTarget32(*Current.field,*Offer.targets[SourceRole],*Offer.targets[0],Capsule,Def->OutwardSide,Center,Def->Candidate.ClimbStyle,T::nativeDownHopAsset(Offer.asset))||(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FarHop"))&&VerticalHopTarget32(*Current.field,*Offer.targets[SourceRole],*Offer.targets[0],Capsule,Def->OutwardSide,Center,Def->Candidate.ClimbStyle,T::nativeDownHopAsset(Offer.asset),true))))){
            Refuse(TEXT("hop_geometry"));return;
        }
        const T::Vec2 Hang{A.x+Def->Definition.gripOffsets[1].x,A.z+Def->Definition.gripOffsets[1].z};
        const auto Landing=HangUp?HangUpLanding32(*Field,*Offer.targets[0],Capsule,*Def,Center):std::optional<T::Vec2>{};
        if(HangUp&&!Landing){Refuse(TEXT("hang_landing"));return;}
        if(Starting&&!LocalBasin){
            auto Registry=AuthorityRegistry();
            const auto Receipt=Registry?Joint->capture(std::move(*Registry),uint64_t(V.PlayerId),
                SelectedTraversalReceipt32()):std::nullopt;
            const auto Obstacles=Receipt?AuthorityCatchObstacles32(Current,Receipt->seed,V.Key,Coverage,
                [&](d32::Key K){return Solver->bindingValid(K);}):std::nullopt;
            const auto Destination=HangUp?*Landing:Hang;
            if(!Obstacles||Obstacles->sweep(Capsule,Destination,Destination,{},0.,true)!=T::Availability::Valid){
                Refuse(TEXT("obstacle_inventory"));return;
            }
        }
        auto ClearBetween=[&](T::Vec2 From,T::Vec2 Destination){
            const auto Result=T::sweepCapsulePath(View,Capsule,{{From,0},{Destination,0}},Field->geometry(),1);
            if(Result.evidence.status!=T::Availability::Valid)return false;
            for(const auto& O:Pawns)if(O.Key!=V.Key){
                if(!Solver->bindingValid(O.Key))return false;
                const auto P=Solver->pose(O.Key).p;
                const double Stem=V.HZ-V.HX+O.HZ-O.HX;
if(T::detail::segmentDistance(From,Destination,{P.x,P.z-Stem},{P.x,P.z+Stem})<V.HX+O.HX)return false;
            }
            return true;
        };
        auto Clear=[&](T::Vec2 Destination){return ClearBetween(Center,Destination);};
        // Same exact canonical target and capsule inventory at admission and
        // every accepted interval. Intended physical path is linear per fixed
        // motor step, not a continuous root-transform teleport.
        T::IndexedProvider Provider(Field->geometry().features(),[&](const T::Plan&,T::Phase,uint8_t,
                const std::array<T::Anchor,T::RoleCount>&,const T::View&){
            return T::Clearance{Clear((HangUp||Hop||Drop)?Center:Hang)?T::Availability::Valid:T::Availability::Removed,View.tick,View.receipt};
        });
        T::ActionStep Step;
        if(Starting){
            if(!HangUp&&!Drop&&!BackHop&&std::hypot(Center.x-Hang.x,Center.z-Hang.z)>120){Refuse(TEXT("start_range"));return;}
            T::Plan Plan;Plan.scope=Offer.scope;Plan.sequence=Offer.sequence;Plan.startTick=Offer.start;
            Plan.expiresTick=Offer.expires;Plan.profile=Offer.profile;
            Plan.targets[0]=*Ref;Plan.required=Def->Required;Plan.grips=Def->Grips;
            if(Hop){Plan.targets[SourceRole]=*SourceRef;Plan.predecessor=Offer.predecessor;}
            T::ClipSample Clip;
            if((Successor&&!(Hop?d32::permitsBracedHopSuccessor(*Prior,Plan,Def->Definition,Next):d32::permitsHangUpSuccessor(*Prior,Plan,Def->Definition,Next)))||
               !T::MakeAcceptedAstAirClip(Chosen.Selection,Def->Definition,Asset,Plan,View,Clip)){
                Refuse(TEXT("clip"));return;
            }
            Step=T::beginAction(Plan,Def->Definition,Clip,View,Provider);
            if(WorldMetrics&&HangUp&&Successor&&Prior&&Landing){
                // A requested graph query only: the full frozen root
                // walk must not add cost or a gate to default gameplay.
                const double GraphStart=FPlatformTime::Seconds();
                const auto Route=T::witnessLocalClimb(*Current.field,Capsule,*Offer.targets[0],Center,*Landing,
                    {Coverage.min,Coverage.max},Offer.asset,Offer.sequence,Prior->ticket.plan.sequence,[&](){
                        return HangUpRootWitness32(Step,*Def,Pose,View,Params,Asset,*Blackboard,{A.x,A.z},*Landing,Field->geometry(),ClearBetween);
                    });
                UE_LOG(LogGP020C,Display,TEXT("GP040_CLIMB_GRAPH role=authority player=%d tick=%llu sequence=%llu asset=%u valid=%d deps=%u query_ms=%.6f"),
                    V.PlayerId,(unsigned long long)Next,(unsigned long long)Offer.sequence,unsigned(Offer.asset),
                    int32(bool(Route)),Route?unsigned(Route->edge.dependencies.size()):0u,(FPlatformTime::Seconds()-GraphStart)*1000.);
            }
            if(Hop){
                const auto Route=T::witnessLocalHop(*Current.field,Capsule,*Offer.targets[SourceRole],*Offer.targets[0],
                    Center,Hang,{Coverage.min,Coverage.max},Offer.asset,Offer.sequence,Offer.predecessor,[&](){
                        return HopRootWitness32(Step,*Def,Pose,View,Params,Asset,*Blackboard,Hang,ClearBetween);
                    });
                if(!Route.ownerAccepted){Refuse(TEXT("hop_full_root_clearance"));return;}
                if(WorldMetrics)UE_LOG(LogGP020C,Display,TEXT("GP040_HOP_GRAPH role=authority player=%d tick=%llu sequence=%llu asset=%u valid=%d deps=%u"),
                    V.PlayerId,(unsigned long long)Next,(unsigned long long)Offer.sequence,unsigned(Offer.asset),
                    int32(bool(Route.graph)),Route.graph?unsigned(Route.graph->edge.dependencies.size()):0u);
            }
            if(Drop&&(!DropRoute||DropRoute->revalidate(*Current.field,[&](const T::LedgeCapability&,const T::StandSample&,const T::LedgeTarget& Edge,const T::BoundFieldTraversal&){
                return d32::catchmotor::LowerDropRootWitness32(Step,*Def,Pose,View,Params,Asset,*Blackboard,{Edge.anchor.x,Edge.anchor.z},Field->geometry(),ClearBetween)?T::Availability::Valid:T::Availability::Removed;
            })!=T::Availability::Valid)){
                Refuse(TEXT("lower_drop_full_root_clearance"));return;
            }
        }else{
            // Move away to release; normal jump/drop routing will be
            // integrated through the original AST input hook.
            if(CatchReleaseDrop32(*Prior,Params)){
                UE_LOG(LogGP020C,Display,TEXT("GP040_AST_AUTH_DROP player=%d generation=%d native=%d tick=%llu local=%d"),
                    V.PlayerId,V.PawnEpoch,Params.TimeStep.ServerFrame,(unsigned long long)Tick,int32(V.bLocal));
                Refuse(TEXT("release_original_drop"));return;
            }
            if(CatchReleaseDirection32(*Prior,*Def,Params)){
                Refuse(TEXT("release_direction"));return;
            }
            Step=HangUp?ContinueHangUp32(*Prior,*Def,Pose,View,Provider,Params,Asset,*Blackboard,{A.x,A.z},*Landing,Ground,*Support):
                Drop?d32::catchmotor::ContinueLowerDrop32(*Prior,*Def,Pose,{A.x,A.z},View,Provider,Field->geometry(),Params,Asset,*Blackboard):
                ContinueCatch32(*Prior,*Def,Pose,Hang,View,Provider,Params,Asset,*Blackboard);
        }
        if(HangUp&&Step.status==T::ActionStatus::Ended&&Step.decision.outcome==T::Outcome::Complete){
            d32::AcceptedTraversalFrame Frame{Step.next,{}};
            if(!d32::validAcceptedTraversal(Frame,V.Key,Next)){Refuse(TEXT("hang_terminal_frame"));return;}
            In={V.Key,0,0,false,Frame};
            UE_LOG(LogGP020C,Display,TEXT("GP040_HANG_COMPLETE player=%d sequence=%llu tick=%llu x=%.3f z=%.3f support=%llu"),
                V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Next,Center.x,Center.z,(unsigned long long)Ground.support.id);
            return;
        }
        if(Step.status!=T::ActionStatus::Ready||Step.recover||Step.drive.status!=T::DriveStatus::Ready){
            Refuse(TEXT("step_or_clearance"));return;
        }
        auto& Drive=Step.drive.command;
        // Only grounded supported approach can project against an exact
        // wall/floor contact. The full ordinary terrain AND other-body
        // clearance still must pass for the command submitted to Box2D.
        if(!ConstrainGroundCatchStep32(Drive,*Def,View,Capsule,*Field,Center,Hang,{A.x,A.z},true)||
           !Clear(CatchStepDestination32(Drive,Hang,Center))){
            UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_ROOT_REFUSE player=%d tick=%llu x=%.5f z=%.5f vx=%.3f vz=%.3f clip=%.6f"),
                V.PlayerId,(unsigned long long)Next,Center.x,Center.z,Drive.relativeVelocity.x,Drive.relativeVelocity.z,Step.next.clip.position);
            Refuse(TEXT("root_step_clearance"));return;
        }
        const auto NativeBody=Solver->nativeBody(*Support);
        if(!b2Body_IsValid(NativeBody)||b2Body_GetType(NativeBody)!=b2_staticBody){Refuse(TEXT("native_support"));return;}
        const auto Local=d32::cm(b2Body_GetLocalPoint(NativeBody,d32::meters({float(A.x),float(A.z)})));
        d32::AcceptedTraversalFrame Frame{Step.next,d32::NativeTraversalDrive{Drive,*Support,Local}};
        if(!d32::validAcceptedTraversal(Frame,V.Key,Next)){Refuse(TEXT("accepted_frame"));return;}
        if(WorldMetrics&&Starting&&!Successor&&(T::NativeAstGroundCatchAsset(Offer.asset)||Offer.asset==94||Offer.asset==95)){
            const double GraphStart=FPlatformTime::Seconds();
            std::optional<T::StandSample> Stand;
            if(T::NativeAstGroundCatchAsset(Offer.asset)){
                const auto ExactGround=F::hostCurrent({B->bound,F::stampOf(B->bound),Tick},*Joint,V.Key,{Capsule.radiusCm,Capsule.halfHeightCm});
                if(ExactGround.localSupport==Ground.support)Stand=ApproachStandSample32(*Current.field,ExactGround,Center);
            }
            const auto Route=T::witnessLocalApproach(*Current.field,Capsule,Stand,*Offer.targets[0],Center,Hang,
                {Coverage.min,Coverage.max},Def->Definition,Offer.sequence,[&](){
                    return d32::catchmotor::CatchRootWitness32(Step,*Def,Pose,View,Params,Asset,*Blackboard,{A.x,A.z},Hang,Field->geometry(),ClearBetween);
                });
            UE_LOG(LogGP020C,Display,TEXT("GP040_APPROACH_GRAPH role=authority player=%d tick=%llu sequence=%llu asset=%u valid=%d deps=%u query_ms=%.6f"),
                V.PlayerId,(unsigned long long)Next,(unsigned long long)Offer.sequence,unsigned(Offer.asset),int32(bool(Route)),
                Route?unsigned(Route->edge.dependencies.size()):0u,(FPlatformTime::Seconds()-GraphStart)*1000.);
        }
        In={V.Key,0,0,false,Frame};
        if(Starting)V.CatchOffer->DeferredJump=0;
        if(Successor){
            if(Hop){
                UE_LOG(LogGP020C,Display,TEXT("GP040_HOP_START player=%d sequence=%llu tick=%llu previous=%llu"),
                    V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Next,(unsigned long long)Prior->ticket.plan.sequence);
            }else{
                UE_LOG(LogGP020C,Display,TEXT("GP040_HANG_START player=%d sequence=%llu tick=%llu previous=%llu"),
                    V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Next,(unsigned long long)Prior->ticket.plan.sequence);
            }
        }
        if(Starting||Prior->ticket.phase!=Frame.state.ticket.phase||Next%15==0)
            UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_MOTOR player=%d sequence=%llu tick=%llu phase=%u clip=%.6f warp_end=%.6f x=%.3f z=%.3f vx=%.3f vz=%.3f actual_vx=%.3f actual_vz=%.3f error=%.3f"),
                V.PlayerId,(unsigned long long)Offer.sequence,(unsigned long long)Next,unsigned(Frame.state.ticket.phase),
                Frame.state.clip.position,Def->Warp.WindowEnd,Center.x,Center.z,Drive.relativeVelocity.x,Drive.relativeVelocity.z,Pose.v.x,Pose.v.z,
                std::hypot(Center.x-Hang.x,Center.z-Hang.z));
        if(Successor){V.CatchOffer=std::move(V.HangUpOffer);V.HangUpOffer.reset();}
    }
    bool CanPresentRetainedStaticGrip(const FPawn32& V,const pwg::traversal::ActionState& State,
        const pwg::j1::BoundLease& Bound)const{
        return F5&&F5->ProductMode()&&Solver&&Clock&&Joint&&Bound&&bJ3&&!bAttached&&J3Peer&&Objects.Num()==0&&
            J3Members&&J3Members->phase()==d32::terrain::j3::MembershipPhase::Pair&&Pawns.Num()==2&&
            J3NativeMatches(Pawns[0])&&J3NativeMatches(Pawns[1])&&V.CatchOffer&&V.CatchOffer->Dependency.targets[0]&&
            V.CatchVisual&&V.CatchVisual->bVisible&&V.CatchVisual->LastSequence==State.ticket.plan.sequence&&
            ExactHeldOffer32(State,V.CatchOffer->Dependency)&&J3Peer->AllowsMigratedGrip(Bound)&&
            bool(Joint->retainedGripSupport(V.Key,State,*V.CatchOffer->Dependency.targets[0]));
    }
    bool CanPresentRetainedNativeGrip(const FPawn32& V,const pwg::traversal::ActionState& State,
        const pwg::j1::BoundLease& Bound)const{
        return Solver&&Clock&&Joint&&Bound&&bJ3&&!bAttached&&NativeObjectContract&&J3Peer&&
            J3Members&&J3Members->phase()==d32::terrain::j3::MembershipPhase::Pair&&Pawns.Num()==2&&
            J3NativeMatches(Pawns[0])&&J3NativeMatches(Pawns[1])&&V.CatchOffer&&
            V.CatchOffer->Dependency.nativeFront&&V.CatchVisual&&V.CatchVisual->bVisible&&
            V.CatchVisual->LastSequence==State.ticket.plan.sequence&&
            ExactHeldNativeOffer32(State,V.CatchOffer->Dependency,Bound,V.Key,Clock->tick())&&
            J3Peer->AllowsMigratedGrip(Bound)&&Joint->retainedNativeGrip(V.Key,State);
    }
    // Read-only animation hook, not the input/ingress readiness predicate.
    bool RetainedNativeGripVisual(const FPawn32& V)const{
        if(!Solver||!Joint||!V.CatchVisual||!V.Pawn.IsValid())return false;
        const auto State=Solver->traversalAction(V.Key);
        auto B=Joint->bundle();
        if(!B&&State)B=Joint->retainedNativeGripBundle(V.Key,*State);
        if(!B||!State||!CanPresentRetainedNativeGrip(V,*State,B->bound))return false;
        const auto* Def=V.CatchCatalogue.FindByPredicate([&](const auto& X){
            const auto& D=X.Definition;return D.id==State->definition.id&&D.revision==State->definition.revision&&
                D.asset==State->clip.asset&&D.assetRevision==State->clip.assetRevision&&D.profile==State->definition.profile;
        });
        auto* Pawn=V.Pawn.Get();
        auto* M=Pawn->FindComponentByClass<UMoverComponent>();
        auto* Warp=Pawn->FindComponentByClass<UMotionWarpingComponent>();
        auto* Adapter=Warp?Warp->GetOwnerAdapter():nullptr;
        auto* Mesh=Adapter?Adapter->GetMesh():(M?M->GetPrimaryVisualComponent<USkeletalMeshComponent>():nullptr);
        return Def&&Mesh&&Mesh->GetOwner()==Pawn&&V.CatchVisual->OrderedMesh.Get()==Mesh&&
            V.CatchVisual->VisualPawn.Get()==Pawn&&V.CatchVisual->MatchesPublishedNativeGrip(
                B->bound->id,State->clip,Mesh->GetAnimInstance(),Def->Candidate.Montage.Get());
    }
    void PresentCatchMontages(AActor* Presenter){
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchPresentation")))return;
        namespace T=pwg::traversal;
        namespace F=pwg::field::traversal32;
        const bool HasWorld=Solver&&Clock&&Joint;
        const bool Ready=HasWorld&&JointInteractive();
        for(auto& V:Pawns){
            auto* Pawn=V.Pawn.Get();
            const bool LocalBasin=GuidedBasinAstOwnerMatches32(V);
            if(!HasWorld||!Pawn||(!LocalBasin&&!J3NativeMatches(V))){if(V.CatchVisual)V.CatchVisual->Clear();continue;}
            const auto State=Solver->traversalAction(V.Key);
            auto B=Joint->bundle();
            if(!B&&State&&V.CatchOffer){
                if(V.CatchOffer->Dependency.nativeFront)B=Joint->retainedNativeGripBundle(V.Key,*State);
                else if(V.CatchOffer->Dependency.targets[0])
                    B=Joint->retainedGripBundle(V.Key,*State,*V.CatchOffer->Dependency.targets[0]);
            }
            const bool MigratedStatic=!Ready&&State&&B&&CanPresentRetainedStaticGrip(V,*State,B->bound);
            // The exact *already visible* native Front grip may remain on
            // the authoritative new geometry while ACK/presentation is closed.
            // Same retained proof as the motor; no fresh montage or stale anchor.
            const bool Migrated=!Ready&&State&&B&&CanPresentRetainedNativeGrip(V,*State,B->bound);
            if(!Ready&&!Migrated&&!MigratedStatic){if(V.CatchVisual)V.CatchVisual->Clear();continue;}
            if(Joint->busy()&&!MigratedStatic){
                // No montage start or successor admission during PREPARE.
                // Keep presentation only for the already visible exact old
                // action and its still admitted native static support.
                if(!State||!V.CatchOffer||!B||!V.CatchVisual||!V.CatchVisual->bVisible||
                   V.CatchVisual->LastSequence!=State->ticket.plan.sequence||
                   !(V.CatchOffer->Dependency.nativeFront?
                     ExactHeldNativeOffer32(*State,V.CatchOffer->Dependency,B->bound,V.Key,Clock->tick()):
                     ExactHeldOffer32(*State,V.CatchOffer->Dependency))){
                    if(V.CatchVisual)V.CatchVisual->Clear();continue;
                }
                const auto& Offer=V.CatchOffer->Dependency;
                // Native Front uses the exact per-frame nativeFrontVisualAnchor
                // proof below; it must not dereference a nonexistent terrain target.
                if(!Offer.nativeFront){
                const auto Pose=Solver->pose(V.Key).p;
                const T::CapsuleProfile Capsule{Offer.profile,V.HX,V.HZ,.01};
                const T::FeatureCoverage Coverage{{Pose.x-300,Pose.z-300},{Pose.x+300,Pose.z+300}};
                const auto Current=F::hostField({B->bound,F::stampOf(B->bound),Clock->tick()},*Joint,V.Key,
                    Offer.scope,Capsule,Coverage,[](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;});
                if(!Current.field||!Current.field->retainsStaticGrip(*State,*Offer.targets[0])||
                   !F::hostFieldSupport(*Current.field,*Offer.targets[0],*Joint)){
                    V.CatchVisual->Clear();continue;
                }
                }
            }
            if(!State&&!V.CatchVisual)continue;
            std::optional<T::Anchor> NativeAnchor;
            std::optional<PWGv3AstBodyQuery32::FSample> BodyQuery;
            if(State&&State->ticket.active&&V.CatchOffer&&V.CatchOffer->Dependency.nativeFront&&NativeObjectContract&&B){
                const auto& Offer=V.CatchOffer->Dependency;
                const auto* Def=V.CatchCatalogue.FindByPredicate([&](const auto& X){return X.Definition.id==Offer.definition&&X.Definition.revision==Offer.definitionRevision&&X.Definition.assetRevision==Offer.assetRevision;});
                auto Registry=AuthorityRegistry();
                const auto Packet=Registry?(Migrated?
                    Joint->captureRetainedNativeGrip(V.Key,*State,std::move(*Registry),uint64(V.PlayerId)):
                    Joint->capture(std::move(*Registry),uint64(V.PlayerId),SelectedTraversalReceipt32())):std::nullopt;
                const auto Closure=VaultGeometry(B->bound);
                if(Def&&Packet&&Closure)NativeAnchor=d32::terrain::j3::traversalwire::nativeFrontVisualAnchor(Offer,
                    {Def->Definition,Def->Required,Def->Grips},*State,*Closure,*NativeObjectContract,*Packet,J3Roster(),uint64(V.PlayerId),
                    [&](d32::Key K){return Solver->bindingValid(K);});
                if(NativeAnchor&&Packet)BodyQuery=PWGv3AstBodyQuery32::FromAccepted(Offer,*NativeAnchor,*Packet);
            }
            if(Migrated&&!NativeAnchor){V.CatchVisual->Clear();continue;}
            if(!V.CatchVisual)V.CatchVisual=MakeShared<FCatchMontageConsumer>();
            V.CatchVisual->Present(*Pawn,State,V.CatchCatalogue,Presenter,
                V.CatchOffer?&V.CatchOffer->Dependency:nullptr,B?B->bound:pwg::j1::BoundLease{},Solver->pose(V.Key).p,NativeAnchor,BodyQuery,LocalBasin);
            if(Migrated&&V.CatchVisual->bVisible&&Clock->tick()%30==0)
                UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_GRIP_VISUAL_MIGRATED player=%d sequence=%llu tick=%llu tx=%llu ik=%d"),
                    V.PlayerId,(unsigned long long)State->ticket.plan.sequence,(unsigned long long)Clock->tick(),
                    (unsigned long long)B->bound->id.content.nextTx,int32(V.CatchVisual->NativeVisual.bValid));
            V.CatchVisual->RefreshNativeReach(V.ReachOffer?&V.ReachOffer->Dependency:nullptr,
                B?B->bound:pwg::j1::BoundLease{},Clock->tick());
        }
    }
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
    // Existing GameMode adapter can call this only before Super::Login.
    // Product route remains closed until offer/NP callbacks are complete.
    bool J2ReservationAvailable(const APWGv3SandboxGameState& GS)const{
        using namespace d32::terrain::j3;
        if(!IsInGameThread()||!bJ3||bAttached||R3Spec||J2Pending||DeveloperRetirement||J3Peer||
           !DeveloperLogin||!DeveloperLogin->Published()||!Joint||!F5||!F5->ProductMode()||F5->RotationPending()||
           !J3Members||!J3RemovalGate||!Clock||!Session||!Solver||
           !APWGv3DynamicPlayground::GP050ProductRequested()||APWGv3DynamicPlayground::TraversalNPProtocolRequested()!=9||
           !GS.HasAuthority()||GS.GetNetMode()!=NM_ListenServer||GS.bPersistenceEnabled||!GS.bFixtureReady||
           !FixtureEpochMatches(GS)||Pawns.Num()!=1||!Pawns[0].bLocal||!J3NativeMatches(Pawns[0])||
           !PendingRetire.empty()||GS.PlayerArray.Num()!=1||!GS.PlayerArray.Contains(Pawns[0].PlayerState.Get())||
           !JoinAdmission::productSlotFree(*J3Members,*Joint,*Clock))return false;
        auto* Host=Cast<APWGv3SandboxController>(Pawns[0].Controller.Get());
        const auto B=Joint->bundle();
        return Host&&DeveloperLogin->GameplayIdentity(*Host)&&
            B&&F5->ReceiptForPublished(B->bound).has_value();
    }
    std::optional<d32::terrain::j3::ProductJoinPin> ReserveJ2Product(
            const APWGv3SandboxGameState& GS,const PWGv3J3UE::FNativeRegistry& Registry,
            const d32::terrain::j3::PeerConnection& Connection,const PWGv3J3UE::FWeakNativeObject& Channel){
        using namespace d32::terrain::j3;
        if(!J2ReservationAvailable(GS)||&Registry!=&DeveloperLogin->NativeRegistry())return {};
        auto P=JoinAdmission::reserveProductLogin(*J3Members,*Joint,*Clock,Registry,Connection,Channel);
        if(!P)return {};
        J2Pending.emplace();J2Pending->Pin=*P;J2Pending->Channel=Channel;return P;
    }
    // D AttachLive callback, after exact Native.attach and real possession.
    // Actual capsule/Mover observation is deferred to the actor pump.
    bool BindJ2Product(const d32::terrain::j3::ProductJoinPin& Pin,const PWGv3J3UE::FNativeRegistry& Registry,
            const PWGv3J3UE::FNativeObjects& Actual,const d32::terrain::j3::PeerPossession& Proof){
        using namespace d32::terrain::j3;
        if(!J2Pending||J2Pending->Pin!=Pin||J2Pending->Channel!=Actual.connection||J2Pending->Proof||
           !DeveloperLogin||&Registry!=&DeveloperLogin->NativeRegistry()||!J3Members||
           !JoinAdmission::bindProductPossession(*J3Members,Pin,Registry,Actual,Proof))return false;
        J2Pending->Proof=Proof;J2Pending->Actual=Actual;return true;
    }
    // Keep an exact previous actor's seed boundary until the actor is
    // destroyed, even when J2Pending and the network row have been cleared.
    // The existing 64-row developer registry bounds simultaneous history.
    bool PrepareJ2RetiredCallback(const PWGv3J3UE::FWeakNativeObject& Pawn,const FPawn32* Member,
                                  FJ2RetiredCallback& Out){
        J2RetiredCallbacks.RemoveAll([](const FJ2RetiredCallback& X){return !X.Pawn.valid();});
        if(J2RetiredCallbacks.ContainsByPredicate([&](const auto& X){return X.Pawn==Pawn;}))return false;
        if(J2RetiredCallbacks.Num()>=64)return false;
        Out.Pawn=Pawn;
        // A destroyed UObject cannot issue a valid subsequent Mover call.
        if(Member&&Pawn.valid()){
            if(!Member->NativeIdentity||Member->NativeIdentity->pawn!=Pawn||Member->bLocal||
               !Clock||!Session||!Joint||!Member->Key.id||Member->Key.epoch!=Epoch)return false;
            Out.Capsule=Member->Key;Out.Revision=Session->rev();
            Out.LastFrame=Session->tick();Out.NativeOrigin=Clock->origin();
            // The currently published F5 bundle can be temporarily hidden
            // during a native edit. Pin the actual last NP seed if present.
            auto* P=Member->Pawn.Get();auto* L=P?P->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
            FMoverSyncState Pending;
            const auto* S=L&&L->ReadPendingSyncState(Pending)?
                Pending.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>():nullptr;
            if(S&&S->Valid()&&S->ProtocolVersion==9&&S->bAuthorityBundle&&
               uint64_t(S->Epoch)==Epoch&&uint64_t(S->OwnId)==Member->Key.id&&
               S->NativeOrigin==Clock->origin()&&S->Frame==Member->CommittedFrame&&
               uint64_t(S->Frame)<=Session->tick()){
                Out.Revision=uint64_t(S->Revision);Out.GeometryRevision=uint64_t(S->GeometryRevision);
                Out.LastFrame=uint64_t(S->Frame);
            }else if(const auto B=Joint->bundle()){
                Out.GeometryRevision=B->bound->id.content.geometryRevision;
            }
            // No current seed witness means no permission to strip a seed;
            // this must not prevent the exact physical logout itself.
        }
        J2RetiredCallbacks.Reserve(J2RetiredCallbacks.Num()+1);
        return true;
    }
    bool J2PendingNativePawn(UMoverComponent& M,const APWGv3SandboxGameState& GS)const{
        if(!J2Pending||J2Pending->NativeAdmitted||J2Pending->CancelRequested||
           !J2Pending->Actual||!J2Pending->Proof||!DeveloperLogin||!J2ExactHostOnly(GS))return false;
        const auto& D=*J2Pending;
        // An expired or revoked grant cannot activate. Until the existing
        // owner closes its exact reservation, a quarantined pawn still
        // needs inert seed-free native hold, never a solver step.
        if(DeveloperLogin->NativeRegistry().observe(D.Pin.connection,*D.Actual)!=D.Proof)return false;
        auto* P=Cast<APawn>(M.GetOwner());
        auto* PC=Cast<APWGv3SandboxController>(D.Actual->controller.Object.Get());
        auto* C=P?P->FindComponentByClass<UCapsuleComponent>():nullptr;
        const auto Actual=PC?PWGv3J3UE::ObserveNativePossession(*PC):std::nullopt;
        return P&&PC&&C&&Actual&&*Actual==*D.Actual&&D.Actual->pawn==PWGv3J3UE::FWeakNativeObject(P)&&
            P->HasAuthority()&&!P->IsLocallyControlled()&&!P->GetActorEnableCollision()&&!IsMember(P)&&
            PC->IsMoveInputIgnored()&&PC->IsLookInputIgnored()&&!C->IsSimulatingPhysics()&&
            M.GetUpdatedComponent()==C&&!M.IsBackendAsync()&&PWGv3PhysicsRuntime::IsInstalled(M)&&!M.OnPostMovement.IsBound();
    }
    bool J2RetiredNativePawn(UMoverComponent& M,const FPWGv3D32SyncState* Prior)const{
        auto* P=Cast<APawn>(M.GetOwner());
        const auto* GS=M.GetWorld()?M.GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
        if(!IsInGameThread()||!GS||!P||!P->HasAuthority()||P->IsLocallyControlled()||
           !FixtureEpochMatches(*GS)||!Clock||!Session||!Solver||
           M.IsBackendAsync()||!PWGv3PhysicsRuntime::IsInstalled(M)||M.OnPostMovement.IsBound()||
           M.PersistentSyncStateDataTypes.ContainsByPredicate([](const FMoverDataPersistence& E){
               return E.RequiredType==FPWGv3D32SyncState::StaticStruct();}))return false;
        const auto* X=J2RetiredCallbacks.FindByPredicate([&](const auto& T){return T.Pawn==PWGv3J3UE::FWeakNativeObject(P);});
        if(!X)return false;
        // Pending retirement still owns its old solver row until StepDomain.
        // A successor (even a reused address with a different weak serial)
        // cannot enter this hold, and a live member cannot strip its seed.
        const bool Queued=X->Capsule.id&&std::find(PendingRetire.begin(),PendingRetire.end(),X->Capsule)!=PendingRetire.end();
        namespace F=d32::terrain::j3::j2callback;
        const F::Stamp Retired{X->Capsule.epoch,X->Capsule.id,X->Revision,X->GeometryRevision,X->LastFrame,X->NativeOrigin,true,9};
        std::optional<F::Stamp> Actual;
        if(Prior){
            if(!Prior->Valid())return false;
            Actual=F::Stamp{uint64_t(Prior->Epoch),uint64_t(Prior->OwnId),uint64_t(Prior->Revision),
                uint64_t(Prior->GeometryRevision),uint64_t(Prior->Frame),Prior->NativeOrigin,Prior->bAuthorityBundle,Prior->ProtocolVersion};
        }
        return F::allows(true,IsMember(P),Queued,X->Capsule.id&&Solver->valid(X->Capsule),Retired,Actual);
    }
    bool CancelJ2BeforeBody(const d32::terrain::j3::ProductJoinPin& Pin){
        using namespace d32::terrain::j3;
        if(!J2Pending||J2Pending->Pin!=Pin||!J3Members||J2Pending->CancelRequested||J2Pending->NativeAdmitted||
           (J2Pending->Capture&&J2Pending->Capture->ownerCommitted()))return false;
        auto& D=*J2Pending;
        std::optional<FJ2RetiredCallback> Tombstone;
        if(D.Actual){
            Tombstone.emplace();
            if(!PrepareJ2RetiredCallback(D.Actual->pawn,nullptr,*Tombstone))return false;
        }else if(const auto* H=DeveloperLogin?DeveloperLogin->ActiveHandoff():nullptr;
                 H&&H->reservation()==Pin.connection&&H->exactChannel(D.Channel)&&H->objects()){
            Tombstone.emplace();
            if(!PrepareJ2RetiredCallback(H->objects()->pawn,nullptr,*Tombstone))return false;
        }
        if(!JoinAdmission::cancelProductLogin(*J3Members,Pin))return false;
        if(Tombstone)J2RetiredCallbacks.Add(*Tombstone);
        D.Cut.reset();D.Ready.reset();
        if(const auto* H=DeveloperLogin?DeveloperLogin->ActiveHandoff():nullptr;
           H&&H->reservation()==Pin.connection&&H->controller()){
            auto* PC=Cast<APWGv3SandboxController>(H->controller()->Object.Get());
            D.RetiredController=PC;D.RetiredState=PC?PC->GetPlayerState<APlayerState>():nullptr;
        }
        if(D.Capture&&D.Proof)D.Capture->cancel(Pin,*D.Proof);
        D.Capture.reset();D.CancelRequested=true;return true;
    }
    bool J2ExactHostOnly(const APWGv3SandboxGameState& GS,const TCHAR** Reason=nullptr)const{
        using namespace d32::terrain::j3;
        const auto Fail=[&](const TCHAR* Why){if(Reason)*Reason=Why;return false;};
        if(!J2Pending||!DeveloperLogin||!Joint||!Clock||!Session||!Solver||!J3Members||
           J3Members->phase()!=MembershipPhase::HostOnly||Pawns.Num()!=1||!Pawns[0].bLocal||
           !J3NativeMatches(Pawns[0])||!Solver->bindingValid(Pawns[0].Key)||
           !PendingRetire.empty()||Session->members().size()!=1||Session->members().front()!=Pawns[0].Key||
           !FixtureEpochMatches(GS)||!GS.bFixtureReady||GS.bPersistenceEnabled)return Fail(TEXT("host_domain"));
        const auto& D=*J2Pending;
        const auto* H=DeveloperLogin->ActiveHandoff();
        if(!D.CancelRequested&&(!H||H->reservation()!=D.Pin.connection||
           !H->exactChannel(D.Channel)||DeveloperLogin->ActivePin()!=std::optional<ProductJoinPin>(D.Pin)))return Fail(TEXT("handoff"));
        auto* W=GS.GetWorld();auto* Net=W?W->GetNetDriver():nullptr;
        if(!Net||Net->ServerConnection||!GS.PlayerArray.Contains(Pawns[0].PlayerState.Get()))return Fail(TEXT("host_channel"));
        auto* Conn=Cast<UNetConnection>(D.Channel.Object.Get());
        const auto* PC=H&&H->controller()?Cast<APWGv3SandboxController>(H->controller()->Object.Get()):
            D.Actual?Cast<APWGv3SandboxController>(D.Actual->controller.Object.Get()):D.RetiredController.Get();
        const auto* PS=PC?PC->GetPlayerState<APlayerState>():D.RetiredState.Get();
        // Exact candidate only. No ordinary player count relaxation.
        for(const auto& C:Net->ClientConnections)
            if(!C||C.Get()!=Conn||C->GetDriver()!=Net||!C->Children.IsEmpty())return Fail(TEXT("foreign_channel"));
        for(const auto& P:GS.PlayerArray)
            if(!P||(P.Get()!=Pawns[0].PlayerState.Get()&&P.Get()!=PS))return Fail(TEXT("foreign_playerstate"));
        int Hosts=0;
        for(auto It=W->GetPlayerControllerIterator();It;++It){
            if(It->Get()==Pawns[0].Controller.Get())++Hosts;
            else if(It->Get()!=PC)return Fail(TEXT("foreign_controller"));
        }
        if(Hosts!=1)return Fail(TEXT("host_controller_count"));
        if(PC&&PC->GetPawn()){
            if(!PC->IsMoveInputIgnored()||!PC->IsLookInputIgnored()||
               PC->GetPawn()->GetActorEnableCollision())return Fail(TEXT("candidate_quarantine"));
        }
        return true;
    }
    // Exact already-bound actors on the existing native owner. The new
    // capsule is present but is NOT an admitted input writer.
    bool J2ExactNativePair(const APWGv3SandboxGameState& GS,const TCHAR** Reason=nullptr)const{
        using namespace d32::terrain::j3;
        const auto Fail=[&](const TCHAR* Why){if(Reason)*Reason=Why;return false;};
        if(!J2Pending||!DeveloperLogin||!Joint||!Clock||!Session||!Solver||!J3Members||
           !J2Pending->NativeAdmitted||J2Pending->RetirementQueued||!J2Pending->Actual||
           !J2Pending->Proof||!J2Pending->Candidate||!J2Pending->Capture||
           !FixtureEpochMatches(GS)||!GS.bFixtureReady||GS.bPersistenceEnabled||
           Pawns.Num()!=2||!PendingRetire.empty()||GS.PlayerArray.Num()!=2||
           Session->members().size()!=2)return Fail(TEXT("pair_domain"));
        const auto& D=*J2Pending;const auto Phase=J3Members->phase();
        if(!F5||!D.Capture->usesRetentionFence(F5->RetentionFenceForCapture()))return Fail(TEXT("pair_retention_owner"));
        if((Phase!=MembershipPhase::Joining&&Phase!=MembershipPhase::Pair)||
           !Clock->admissionPending(D.Candidate->Key))return Fail(TEXT("pair_phase_or_pending"));
        const auto* Host=Pawns.FindByPredicate([](const FPawn32& V){return V.bLocal;});
        const auto* Remote=Pawns.FindByPredicate([](const FPawn32& V){return !V.bLocal;});
        auto* PC=Remote?Cast<APWGv3SandboxController>(Remote->Controller.Get()):nullptr;
        if(!Host||!Remote||!PC||!J3NativeMatches(*Host)||!J3NativeMatches(*Remote))return Fail(TEXT("pair_native_identity"));
        if(!Remote->NativeIdentity||*Remote->NativeIdentity!=*D.Actual||
           Remote->Key!=D.Candidate->Key||Remote->PlayerId!=D.Candidate->PlayerId||
           Remote->PawnEpoch!=D.Candidate->PawnEpoch)return Fail(TEXT("pair_candidate"));
        if(!OwnedJoiningQuarantine(*Remote)||!PC->IsLookInputIgnored())return Fail(TEXT("pair_quarantine"));
        if(!Solver->bindingValid(Host->Key)||!Solver->bindingValid(Remote->Key)||
           !J3Members->isHost(uint64_t(Host->PlayerId),uint64_t(Host->PawnEpoch),Host->Key)||
           !GS.PlayerArray.Contains(Host->PlayerState.Get())||!GS.PlayerArray.Contains(Remote->PlayerState.Get()))
            return Fail(TEXT("pair_roster"));
        if(!PWGv3J3UE::J2NativeChannel(*PC,GS,DeveloperLogin->NativeRegistry(),D.Capture->pin(),*D.Proof))
            return Fail(TEXT("pair_native_channel"));
        auto* W=GS.GetWorld();auto* Net=W?W->GetNetDriver():nullptr;
        if(!Net||Net->ServerConnection||Net->ClientConnections.Num()!=1||
           Net->ClientConnections[0].Get()!=PC->GetNetConnection())return Fail(TEXT("pair_connection"));
        int Controllers=0;for(auto It=W->GetPlayerControllerIterator();It;++It){
            if(It->Get()!=Host->Controller.Get()&&It->Get()!=Remote->Controller.Get())return Fail(TEXT("pair_controller"));++Controllers;
        }
        if(Controllers!=2)return Fail(TEXT("pair_controller_count"));
        return (Phase==MembershipPhase::Pair?
            D.Capture->ownerCommitted()&&J3Members->isRemote(uint64_t(Remote->PlayerId),uint64_t(Remote->PawnEpoch),Remote->Key):
            DeveloperLogin->LiveExact(D.Pin,*D.Proof))||Fail(TEXT("pair_grant_or_publication"));
    }
    // Observe the actual native output on the liaison, not a byte ACK or
    // the staged field envelope. The remote must still be neutral.
    bool J2NativeOutput(const FPawn32& V,bool bNeutral,const d32::wire::Bytes* Exact=nullptr,const TCHAR** Reason=nullptr)const{
        const auto Fail=[&](const TCHAR* Why){if(Reason)*Reason=Why;return false;};
        auto* P=V.Pawn.Get();auto* M=P?P->FindComponentByClass<UMoverComponent>():nullptr;
        auto* L=P?P->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
        FMoverSyncState Pending;
        if(!Clock||!Session||!Solver||!M||!L||!J3NativeMatches(V)||
           M->IsBackendAsync()||!PWGv3PhysicsRuntime::IsInstalled(*M)||M->OnPostMovement.IsBound())return Fail(TEXT("output_owner"));
        if(!L->ReadPendingSyncState(Pending))return Fail(TEXT("output_readback"));
        if(V.CommittedFrame!=int32(Session->tick())||int64_t(V.LastNativeFrame)+1!=Clock->nextNative()){
            if(Reason)UE_LOG(LogGP020C,Display,TEXT("GP050_J2_OUTPUT_CLOCK player=%d committed=%d tick=%llu last_native=%d next_native=%lld"),
                V.PlayerId,V.CommittedFrame,(unsigned long long)Session->tick(),V.LastNativeFrame,(long long)Clock->nextNative());
            return Fail(TEXT("output_clock"));
        }
        const auto* Pose=Pending.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* Seed=Pending.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        const auto Actual=Solver->pose(V.Key);
        if(!Pose||!Seed||!Seed->Valid()||Seed->ProtocolVersion!=9||!Seed->bAuthorityBundle||
           uint64_t(Seed->Epoch)!=Epoch||uint64_t(Seed->OwnId)!=V.Key.id||
           uint64_t(Seed->Frame)!=Session->tick()||uint64_t(Seed->Revision)!=Session->rev()||
           Seed->NativeOrigin!=Clock->origin()||!M->GetUpdatedComponent()){
            if(Reason)UE_LOG(LogGP020C,Display,TEXT("GP050_J2_OUTPUT_SEED player=%d pose=%d seed=%d valid=%d protocol=%d auth=%d frame=%d revision=%d own=%d origin=%d expected_tick=%llu expected_rev=%llu expected_own=%llu expected_origin=%lld"),
                V.PlayerId,int32(Pose!=nullptr),int32(Seed!=nullptr),int32(Seed&&Seed->Valid()),Seed?int32(Seed->ProtocolVersion):-1,
                Seed?int32(Seed->bAuthorityBundle):-1,Seed?Seed->Frame:-1,Seed?Seed->Revision:-1,Seed?Seed->OwnId:-1,
                Seed?Seed->NativeOrigin:-1,(unsigned long long)Session->tick(),(unsigned long long)Session->rev(),
                (unsigned long long)V.Key.id,(long long)Clock->origin());
            return Fail(TEXT("output_seed"));
        }
        const auto PoseDelta=Pose->GetLocation_WorldSpace()-Vector32(Actual.p);
        const auto VelocityDelta=Pose->GetVelocity_WorldSpace()-Vector32(Actual.v);
        const auto ComponentDelta=Pose->GetLocation_WorldSpace()-M->GetUpdatedComponent()->GetComponentLocation();
        if(!Pose->GetLocation_WorldSpace().Equals(Vector32(Actual.p),.1)||
           !Pose->GetVelocity_WorldSpace().Equals(Vector32(Actual.v),.1)||
           !Pose->GetLocation_WorldSpace().Equals(M->GetUpdatedComponent()->GetComponentLocation(),.1)){
            if(Reason)UE_LOG(LogGP020C,Display,TEXT("GP050_J2_OUTPUT_POSE player=%d solver_delta=%s velocity_delta=%s component_delta=%s"),
                V.PlayerId,*PoseDelta.ToString(),*VelocityDelta.ToString(),*ComponentDelta.ToString());
            return Fail(TEXT("output_pose"));
        }
        if(bNeutral&&(Seed->bPendingActive||Seed->PendingTarget!=0||Seed->PendingJump!=0||
           Seed->PendingAstTransition!=FPWGv3D32SyncState::AstNone||!V.bMissing||V.LastCommandFrame))return Fail(TEXT("output_neutral"));
        return (!Exact||(size_t(Seed->J3Topology.Num())==Exact->size()&&
            std::equal(Exact->begin(),Exact->end(),Seed->J3Topology.GetData())))||Fail(TEXT("output_exact_bytes"));
    }
    // The host retains only tags of real, read-back native output, never
    // tags manufactured by RPC or staged activation bytes.
    std::optional<FPWGv3J3PreparedPairTag> ObserveJ2NativeTag(const FPawn32& V,int64 Serial)const{
        if(!J2NativeOutput(V,true))return {};
        auto* P=V.Pawn.Get();auto* L=P?P->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
        FMoverSyncState Pending;
        if(!L||!L->ReadPendingSyncState(Pending))return {};
        const auto* S=Pending.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        if(!S||S->Frame!=int32(Clock->tick()))return {};
        return PreparedBytesTag32(Serial,S->Frame,std::span<const uint8_t>(S->J3Topology.GetData(),size_t(S->J3Topology.Num())));
    }
    // Return D's exact cleanup disposition: pre-body, queued native
    // retirement, or refusal. A published owner is retired separately.
    int CancelJ2Owner(const d32::terrain::j3::ProductJoinPin& Pin){
        using namespace d32::terrain::j3;
        if(!J2Pending||J2Pending->Pin!=Pin)return 0;
        auto& D=*J2Pending;
        if(!D.NativeAdmitted)return CancelJ2BeforeBody(Pin)?1:0;
        if(D.RetirementQueued||D.CancelRequested||!D.Candidate||!D.Proof||!D.Capture||
           D.Capture->ownerCommitted()||!J3Members||!Joint||!Clock||!J3RemovalGate)return 0;
        const auto* Member=Pawns.FindByPredicate([&](const FPawn32& V){return V.Key==D.Candidate->Key;});
        FJ2RetiredCallback Tombstone;
        if(!Member||!D.Actual||!PrepareJ2RetiredCallback(D.Actual->pawn,Member,Tombstone))return 0;
        PendingRetire.reserve(1);
        if(!JoinAdmission::cancelProductJoining(*J3Members,*Joint,*Clock,*J3RemovalGate,Pin,*D.Proof))return 0;
        J2RetiredCallbacks.Add(Tombstone);
        D.Cut.reset();D.Ready.reset();D.Capture->cancel(Pin,*D.Proof);
        D.RetiredController=Cast<APWGv3SandboxController>(D.Candidate->Controller.Get());
        D.RetiredState=D.Candidate->PlayerState;J3DepartedState=D.Candidate->PlayerState;
        PendingRetire.push_back(D.Candidate->Key);D.CancelRequested=true;D.RetirementQueued=true;
        return 2;
    }
    bool RetireJ2Published(){
        using namespace d32::terrain::j3;
        if(!J2Pending||!J3Members||!Joint||!Clock)return false;
        auto& D=*J2Pending;
        if(D.RetirementQueued)return true;
        if(!D.NativeAdmitted||!D.Candidate||!D.Proof||!D.Capture||!D.Capture->ownerCommitted())return false;
        const auto* Member=Pawns.FindByPredicate([&](const FPawn32& V){return V.Key==D.Candidate->Key;});
        FJ2RetiredCallback Tombstone;
        if(!Member||!D.Actual||!PrepareJ2RetiredCallback(D.Actual->pawn,Member,Tombstone))return false;
        PendingRetire.reserve(1);
        if(!JoinAdmission::retirePublishedProduct(*J3Members,*Joint,*Clock,D.Pin,*D.Proof))return false;
        J2RetiredCallbacks.Add(Tombstone);
        D.Cut.reset();D.Ready.reset();D.Capture->cancel(D.Pin,*D.Proof);
        D.RetiredController=Cast<APWGv3SandboxController>(D.Candidate->Controller.Get());
        D.RetiredState=D.Candidate->PlayerState;J3DepartedState=D.Candidate->PlayerState;
        PendingRetire.push_back(D.Candidate->Key);D.CancelRequested=true;D.RetirementQueued=true;
        return true;
    }
    bool CancelJ2Exact(){
        if(!J2Pending||!DeveloperLogin)return false;
        auto& D=*J2Pending;
        if(D.RetirementQueued||D.CancelRequested)return true;
        if(D.Capture&&D.Capture->ownerCommitted())return RetireJ2Published();
        return DeveloperLogin->CancelLive(D.Pin,D.Channel,[&](const auto& P){return CancelJ2Owner(P);});
    }
    // At StepDomain, after the last actual host output, never in the
    // reliable READY handler. Body creation uses the same D reservation.
    bool AdmitJ2AtBoundary(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        using namespace d32::terrain::j3;namespace X=gp050join;
        if(!J2Pending)return true;
        auto& D=*J2Pending;
        if(D.CancelRequested||D.NativeAdmitted||!D.Ready||!D.Cut||!D.Proof||!D.Actual||!D.Candidate||!D.Capture)return true;
        if(!J2ExactHostOnly(GS)||!DeveloperLogin->LiveExact(D.Pin,*D.Proof))return CancelJ2Exact();
        auto E=JoinAdmission::expect(*Joint);auto Registry=AuthorityRegistry();
        const auto Head=E?F5->ReceiptForPublished(E->bound):std::nullopt;
        if(!E||!Registry||!Head||Joint->busy()||!J2NativeOutput(Pawns[0],false))return true;
        auto& C=*D.Capture;
        if(!C.usesRetentionFence(F5->RetentionFenceForCapture()))return CancelJ2Exact();
        if(!D.Cut->productReady(C.scope(),E->bound,*Head,C.capture(),C.sender(),X::Clock::now())){
            D.Cut.reset();D.Ready.reset();return true;
        }
        FPawn32 V;d32::PawnAdmission Shape;
        if(!DescribePawn(D.Candidate->PlayerState.Get(),V,Shape)||!PreparedPawnQuarantined(V)||
           !V.NativeIdentity||*V.NativeIdentity!=*D.Actual||V.Key!=D.Candidate->Key||
           V.PlayerId!=D.Candidate->PlayerId||V.PawnEpoch!=D.Candidate->PawnEpoch||
           V.HX!=D.Candidate->HX||V.HZ!=D.Candidate->HZ||
           std::hypot(Shape.velocity.x,Shape.velocity.z)>3)return CancelJ2Exact();
        Participant P{uint64_t(V.PlayerId),uint64_t(V.PawnEpoch),V.Key,V.HX,V.HZ,80};
        Pawns.Reserve(2);PendingRetire.reserve(1);
        const auto Staged=JoinAdmission::stageProductPrepared(*J3Members,*Joint,*Clock,D.Pin,*D.Proof,*E,P,Shape);
        if(!Staged)return CancelJ2Exact();
        std::vector<d32::Event> Events;
        const auto R=JoinAdmission::admitProductBoundary(*J3Members,*Joint,*Clock,*J3RemovalGate,
            DeveloperLogin->NativeRegistry(),*D.Actual,D.Pin,*D.Proof,*D.Cut,C.scope(),*Head,C.capture(),
            C.sender(),std::move(*Registry),*E,P,Shape,NativeFrame,Events);
        if(R==JoinResult::Poisoned)return false;
        if(R!=JoinResult::Admitted)return CancelJ2Exact();
        Pawns.Add(std::move(V));D.NativeAdmitted=true;
        UE_LOG(LogGP020C,Display,TEXT("GP050_J2_NATIVE_JOINING serial=%llu capsule=%llu frame=%llu"),
            (unsigned long long)D.Pin.serial,(unsigned long long)P.capsule.id,(unsigned long long)Clock->tick());
        return true;
    }
    // The following tick observes both real pending Mover outputs. All
    // barrier encoding precedes D's grant consumption. No transport send
    // or gameplay release occurs inside this owner boundary.
    bool PublishJ2AtBoundary(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        using namespace d32::terrain::j3;namespace X=gp050join;
        if(!J2Pending||!J2Pending->NativeAdmitted||J2Pending->RetirementQueued)return true;
        auto& D=*J2Pending;
        if(D.Capture->ownerCommitted())return FinishJ2AtBoundary(GS,NativeFrame);
        const auto Cancel=[&](const TCHAR* Why){
            UE_LOG(LogGP020C,Display,TEXT("GP050_J2_BARRIER_DENY reason=%s native=%d tick=%llu"),Why,NativeFrame,(unsigned long long)Clock->tick());
            return CancelJ2Exact();
        };
        const TCHAR* Reason=TEXT("pair");
        if(!J2ExactNativePair(GS,&Reason))return Cancel(Reason);
        if(!D.Cut||!D.Ready)return Cancel(TEXT("content_cut"));
        const auto B=Joint->bundle();const auto Head=B?F5->ReceiptForPublished(B->bound):std::nullopt;
        auto Registry=AuthorityRegistry();auto& C=*D.Capture;
        const auto* H=Pawns.FindByPredicate([](const FPawn32& V){return V.bLocal;});
        const auto* R=Pawns.FindByPredicate([](const FPawn32& V){return !V.bLocal;});
        if(!B||!Head||!Registry||!H||!R)return Cancel(TEXT("content_or_registry"));
        // JoinAdmission::sealProductJoining captures the authority receipt
        // directly, unlike ordinary NP via JointRuntime::captureRaw. Apply
        // the SAME normalization from the actual current published bundle
        // before its independent GeometryClosure and exact byte comparison.
        // Never obtain registry geometry/profile from peer READY or offer.
        Registry->terrain=B->keys;
        Registry->geometryRevision=B->bound->id.content.geometryRevision;
        Registry->originId=B->bound->id.content.origin.revision;
        Registry->transportProfile=Joint->transportProfile();
        if(!D.Cut->productReady(C.scope(),B->bound,*Head,C.capture(),C.sender(),X::Clock::now()))return Cancel(TEXT("content_ready"));
        Reason=TEXT("host_output");
        if(!J2NativeOutput(*H,false,nullptr,&Reason))return Cancel(Reason);
        Reason=TEXT("remote_output");
        if(!J2NativeOutput(*R,true,nullptr,&Reason))return Cancel(Reason);
        auto Seal=JoinAdmission::prepareProductPublication(*J3Members,*Joint,*Clock,*J3RemovalGate,
            DeveloperLogin->NativeRegistry(),*D.Actual,D.Pin,*D.Proof,*D.Cut,C.scope(),*Head,C.capture(),
            C.sender(),C.pin(),J1Active,*Registry,NativeFrame,SelectedTraversalReceipt32());
        if(!Seal)return Cancel(TEXT("prepare_publication"));
        if(!J2NativeOutput(*R,true,&Seal->checkpoint.authority,&Reason))return Cancel(Reason);
        auto Control=PWGv3J3UE::J2Control(X::control::encodeCompactBarrier(Seal->barrier,C.identity()));
        if(!Control)return Cancel(TEXT("barrier_control"));
        D.Barrier=Seal->barrier;D.BarrierControl=std::move(*Control);
        const auto Tag=ObserveJ2NativeTag(*R,int64(D.Pin.serial));
        if(!Tag||*Tag!=PreparedDigestTag32(int64(D.Pin.serial),int32(Seal->barrier.domainTick),Seal->barrier.nativeDigest))return Cancel(TEXT("native_digest"));
        D.NativeOutputs.push_back(*Tag);
        const auto Result=DeveloperLogin->ConsumeLiveAtBarrier(D.Pin,*D.Proof,[&](const auto& Pin,const auto& Proof){
            return JoinAdmission::publishProductJoining(*J3Members,*Joint,*Clock,*J3RemovalGate,
                DeveloperLogin->NativeRegistry(),*D.Actual,Pin,Proof,*D.Cut,C.scope(),*Head,C.capture(),
                C.sender(),C.pin(),*Seal,J1Active,*Registry,NativeFrame,SelectedTraversalReceipt32());
        });
        if(Result==ProductPublishResult::Rejected)return Cancel(TEXT("consume_publication"));
        if(Result==ProductPublishResult::PublishedRetire)return RetireJ2Published();
        UE_LOG(LogGP020C,Display,TEXT("GP050_J2_NATIVE_BARRIER serial=%llu tick=%llu native=%lld quarantined=1"),
            (unsigned long long)D.Pin.serial,(unsigned long long)D.Barrier->domainTick,(long long)D.Barrier->nativeOutputFrame);
        return true;
    }
    // Cooperative alignment report on the exact native owner channel.
    // The peer's output digest is a report, never a server authority seed.
    bool J2HostAligned(const APWGv3SandboxGameState& GS,APWGv3SandboxController& PC,const FPWGv3J3J2Alignment& Msg){
        if(!J2Pending||!Msg.Valid()||!J2Pending->Actual||!J2Pending->Proof||!J2Pending->Capture||
           !J2Pending->Barrier||!DeveloperLogin||J2Pending->RetirementQueued||
           J2Pending->Actual->controller!=PWGv3J3UE::FWeakNativeObject(&PC))return false;
        auto& D=*J2Pending;auto& C=*D.Capture;
        if(!F5||!C.usesRetentionFence(F5->RetentionFenceForCapture())||
           !PWGv3J3UE::J2NativeChannel(PC,GS,DeveloperLogin->NativeRegistry(),C.pin(),*D.Proof)||
           std::chrono::steady_clock::now()>=D.Pin.deadline)return false;
        if(D.GameplayReleased){
            const auto* V=Pawns.FindByPredicate([&](const FPawn32& P){return P.Controller.Get()==&PC;});
            if(!D.ReleaseSent||!D.Aligned||Msg!=*D.Aligned||!V||
               V->LastCommandFrame<uint64_t(Msg.ReleaseFrame)||!DeveloperLogin->GameplayIdentity(PC)||!J3Peer)return false;
            UE_LOG(LogGP020C,Display,TEXT("GP050_J2_AP_RELEASE_OBSERVED serial=%lld release=%d"),Msg.Receipt.Offer.Serial,Msg.ReleaseFrame);
            J2Pending.reset();return true;
        }
        if(Msg.ReleaseFrame||!D.BarrierSent||!C.ownerCommitted()||!J2ExactNativePair(GS)||!D.Candidate)return false;
        const auto& R=Msg.Receipt;const auto& B=*D.Barrier;
        if(R.Offer!=PreparedDigestTag32(int64(D.Pin.serial),int32(B.domainTick),B.nativeDigest)||
           R.Epoch!=int32(Epoch)||R.Generation!=D.Candidate->PawnEpoch||R.Capsule!=int64(D.Candidate->Key.id)||
           R.Revision!=int32(B.rosterRevision)||R.NativeOrigin!=Clock->origin()||
           R.Transaction!=int64(B.ready.head.tx)||
           std::find(D.NativeOutputs.begin(),D.NativeOutputs.end(),R.Authority)==D.NativeOutputs.end()||
           (!R.Output.DigestA.IsValid()&&!R.Output.DigestB.IsValid()))return false;
        if(D.Aligned)return *D.Aligned==Msg;
        D.Aligned=Msg;return true;
    }
    bool FinishJ2AtBoundary(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        using namespace d32::terrain::j3;
        auto& D=*J2Pending;auto& C=*D.Capture;
        const auto* R=Pawns.FindByPredicate([](const FPawn32& V){return !V.bLocal;});
        const auto* H=Pawns.FindByPredicate([](const FPawn32& V){return V.bLocal;});
        if(!R||!H||!D.Barrier||!D.Offer||!J2ExactNativePair(GS))return RetireJ2Published();
        auto Tag=ObserveJ2NativeTag(*R,int64(D.Pin.serial));
        if(!Tag||!J2NativeOutput(*H,false))return RetireJ2Published();
        if(D.NativeOutputs.empty()||D.NativeOutputs.back()!=*Tag){
            if(D.NativeOutputs.size()>=256)D.NativeOutputs.pop_front();
            D.NativeOutputs.push_back(*Tag);
        }
        if(!D.Aligned)return true;
        auto* PC=Cast<APWGv3SandboxController>(R->Controller.Get());
        const auto B=Joint->bundle();
        if(!PC||!B||!F5||F5->ReceiptForPublished(B->bound)!=D.Barrier->ready.head||
           B->bound->id!=D.Barrier->ready.content||Clock->tick()>=uint64_t(MAX_int32-1))return RetireJ2Published();
        namespace M=gp050profile;namespace F=pwg::field;
        const auto Product=M::make(C.identity(),9,F::a2::f5::format(C.identity()));
        if(!Product||!DeveloperLogin->MatchesProfile(*Product)||J3Peer)return RetireJ2Published();
        auto Candidate=std::make_unique<PWGv3J3UE::FAuthorityPeer>(*PC,D.Offer->Admission,d32::wire::Profile::Legacy,
            std::nullopt,J1Active,d32::wire::TraversalReceipt::Version1,nullptr,Product);
        bool OwnerFinished=false;
        const bool Released=DeveloperLogin->ReleaseLiveAtAlignment(D.Pin,*D.Proof,[&](const auto& Pin,const auto& Proof){
            OwnerFinished=JoinAdmission::finishProductLogin(*J3Members,*Joint,*Clock,*J3RemovalGate,Pin,Proof,
                C.sender(),C.pin(),*D.Barrier,NativeFrame,[&](const auto& Barrier,const auto& Member,int64_t Frame){
                    return Barrier==*D.Barrier&&Member.capsule==R->Key&&Frame==Clock->nextNative()&&
                        J2NativeOutput(*R,true)&&D.Aligned&&
                        std::find(D.NativeOutputs.begin(),D.NativeOutputs.end(),D.Aligned->Receipt.Authority)!=D.NativeOutputs.end();
                });
            if(!OwnerFinished)return false;
            const auto& Done=C.sender().completed();
            if(!Done||!Candidate->AdoptJ2Completed(*PC,DeveloperLogin->NativeRegistry(),Proof,*Done,C.pin(),*D.Barrier,C.identity(),B->bound))return false;
            J3Peer=std::move(Candidate);F5AckTx=D.Barrier->ready.head.tx;return true;
        });
        if(!Released){
            if(!OwnerFinished)return RetireJ2Published();
            // The common owner has already finished: normal Pair retirement,
            // not a second product cancellation or rollback of the ledger.
            J2Pending.reset();QueueLogout(PC);
            if(auto* Conn=PC->GetNetConnection();Conn&&!Conn->IsClosingOrClosed())Conn->Close();
            return J3Members->phase()==MembershipPhase::Departing;
        }
        D.GameplayReleased=true;D.Aligned->ReleaseFrame=int32(Clock->tick()+1);
        UE_LOG(LogGP020C,Display,TEXT("GP050_J2_NATIVE_RELEASE serial=%llu next=%d tx=%llu"),
            (unsigned long long)D.Pin.serial,D.Aligned->ReleaseFrame,(unsigned long long)F5AckTx);
        return true;
    }
    bool PumpJ2Released(const APWGv3SandboxGameState& GS){
        auto& D=*J2Pending;
        auto* PC=D.Actual?Cast<APWGv3SandboxController>(D.Actual->controller.Object.Get()):nullptr;
        if(!PC||!D.Aligned||!D.Proof||!D.Capture||!J3Peer||!DeveloperLogin)return false;
        auto* Conn=PC->GetNetConnection();
        if(!F5||!D.Capture->usesRetentionFence(F5->RetentionFenceForCapture())||
           std::chrono::steady_clock::now()>=D.Pin.deadline||
           !PWGv3J3UE::J2NativeChannel(*PC,GS,DeveloperLogin->NativeRegistry(),D.Capture->pin(),*D.Proof)){
            J2Pending.reset();QueueLogout(PC);
            if(Conn&&!Conn->IsClosingOrClosed())Conn->Close();return true;
        }
        int64 Measured=0;
        if(!D.ReleaseSent&&Conn&&PWGv3J3UE::J2PostPublicationCredit(*Conn,*D.Aligned,Measured)){
            D.ReleaseSent=true;PC->ClientJ3J2Released(*D.Aligned);
            UE_LOG(LogGP020C,Display,TEXT("GP050_J2_HOST_RELEASE_SENT serial=%llu bits=%lld"),
                (unsigned long long)D.Pin.serial,(long long)Measured);
        }
        return true; // no ordinary transport or tool grant until exact AP echo
    }
    // F5's independently observed current published bundle. Called from
    // existing PumpJ3, including HostOnly, before any early return.
    bool PumpJ2HostOnly(const APWGv3SandboxGameState& GS){
        using namespace d32::terrain::j3;namespace X=gp050join;
        if(!J2Pending)return true;
        auto& D=*J2Pending;
        if(!J2ExactHostOnly(GS))return false;
        if(D.CancelRequested){
            if(auto* Conn=Cast<UNetConnection>(D.Channel.Object.Get());Conn&&!Conn->IsClosingOrClosed())Conn->Close();
            if(GS.PlayerArray.Num()==1&&GS.GetWorld()->GetNetDriver()->ClientConnections.IsEmpty()){
                if(D.NativeAdmitted&&!D.RetirementFinished)return false;
                if(D.Capture&&D.Capture->ownerCommitted()&&
                   !DeveloperLogin->ConfirmPublishedRetirement(D.Pin.connection,D.Channel))return true;
                J2Pending.reset();
            }
            return true;
        }
        auto Cancel=[&](){
            auto* Conn=Cast<UNetConnection>(D.Channel.Object.Get());
            const bool Ok=DeveloperLogin->CancelLive(D.Pin,D.Channel,[&](const ProductJoinPin& P){return CancelJ2BeforeBody(P)?1:0;});
            if(Ok&&Conn&&!Conn->IsClosingOrClosed())Conn->Close();
            return Ok;
        };
        if(DeveloperLogin->LiveNeedsCancellation()||X::Clock::now()>=D.Pin.deadline)return Cancel();
        if(!D.Proof||!D.Actual)return true; // Login, no body or field transfer
        const auto* H=DeveloperLogin->ActiveHandoff();
        auto* PC=Cast<APWGv3SandboxController>(D.Actual->controller.Object.Get());
        if(!H||!PC||!DeveloperLogin->LiveExact(D.Pin,*D.Proof))return Cancel();
        const auto B=Joint->bundle();const auto Published=B?F5->ReceiptForPublished(B->bound):std::nullopt;
        if(!Published)return true; // native commit/F5 worker not yet published
        if(!D.Capture){
            FPawn32 Candidate;d32::PawnAdmission Shape;
            if(!DescribePawn(PC->GetPlayerState<APWGv3SandboxPlayerState>(),Candidate,Shape)||
               !PreparedPawnQuarantined(Candidate))return true;
            if(Candidate.bLocal||!Candidate.NativeIdentity||*Candidate.NativeIdentity!=*D.Actual||
               uint64_t(Candidate.PawnEpoch)!=D.Pin.generation||std::hypot(Shape.velocity.x,Shape.velocity.z)>3||
               !D.SpawnShape||Shape.key!=D.SpawnShape->key||Shape.radius!=D.SpawnShape->radius||
               Shape.halfHeight!=D.SpawnShape->halfHeight||!JoinAdmission::clearProductSpawn(B->bound,Shape))return Cancel();
            const auto Accounting=Joint->accounting();const auto Root=B->bound->finalRoot;
            if(!Accounting||!Root)return Cancel();
            namespace F=pwg::field;
            std::vector<F::Material> Materials;
            for(const auto& M:Root->registry().materials())Materials.push_back(M.second);
            auto Registry=F::Registry::create(std::move(Materials));if(!Registry)return Cancel();
            const auto& Id=B->bound->id.content;
            const F::a2::j3wire::Identity Identity{Root->config(),Registry,Id.request.fieldEpoch,Id.request.domainEpoch,Id.origin,J1Active,true};
            const X::C::TransferScope S{pwg::gp050::ExactIdentity(TCHAR_TO_UTF8(*GS.SessionId)),
                Identity.domainEpoch,Identity.fieldEpoch,D.Pin.serial,D.Pin.serial};
            const X::Pin P{S,D.Pin.connection,Identity.config.world,uint64_t(Candidate.PlayerId),D.Pin.generation,1};
            const j2owner::Scope Scope{S,*D.Proof,uint64_t(Candidate.PlayerId),Candidate.Key.id,D.Pin};
            D.Capture=X::HostCapture::open(Scope,P,Identity,B->bound,*Published,*Accounting,F5->RetentionFenceForCapture());
            if(!D.Capture)return Cancel();
            D.Candidate=std::move(Candidate);
            FPWGv3J3J2Offer Offer;auto& A=Offer.Admission;
            if(!FGuid::Parse(GS.SessionId,Offer.Session)||Identity.domainEpoch>uint64_t(MAX_int32)||
               Identity.fieldEpoch!=Identity.domainEpoch||Identity.config.world>uint64_t(MAX_int32))return Cancel();
            A.World=int32(Identity.config.world);A.Epoch=int32(Identity.domainEpoch);A.Seed=GS.EffectiveSeed;
            A.Bottom=J1FloorBottom/J1Scale;A.Thickness=J1FloorThickness/J1Scale;A.Half=J1RemovalHalf/J1Scale;
            const auto& Host=Pawns[0];const auto& Remote=*D.Candidate;
            auto Fill=[](FPWGv3J3Member& M,const FPawn32& V){
                M.Player=V.PlayerId;M.Generation=V.PawnEpoch;M.Capsule=int64(V.Key.id);M.Radius=V.HX;M.Half=V.HZ;M.Mass=80;
            };
            if(Host.Key.id>uint64_t(MAX_int64)||Remote.Key.id>uint64_t(MAX_int64))return Cancel();
            Fill(A.First,Host.PlayerId<Remote.PlayerId?Host:Remote);Fill(A.Second,Host.PlayerId<Remote.PlayerId?Remote:Host);
            A.Recipient=Remote.PlayerId;Offer.FieldEpoch=int32(Identity.fieldEpoch);
            Offer.Generation=int64(S.generation);Offer.Serial=int64(S.serial);Offer.FirstWireSerial=int64(P.firstWireSerial);
            Offer.BaseTx=int64(Published->tx);
            auto Profile=gp050profile::make(Identity,9,F::a2::f5::format(Identity));
            auto Digest=PWGv3J3UE::J2BaseDigest(*Published,Identity);
            if(!Profile||!Digest||!DeveloperLogin->MatchesProfile(*Profile))return Cancel();
            Offer.Profile=PWGv3J3UE::EncodeGP050Offer(*Profile);
            Offer.D0=(*Digest)[0];Offer.D1=(*Digest)[1];Offer.D2=(*Digest)[2];Offer.D3=(*Digest)[3];
            if(!Offer.Valid())return Cancel();
            D.Offer=Offer;
            UE_LOG(LogGP020C,Display,TEXT("GP050_J2_CAPTURE_OWNER serial=%llu base=%llu"),
                (unsigned long long)D.Pin.serial,(unsigned long long)Published->tx);
        }else{
            if(!D.Capture->usesRetentionFence(F5->RetentionFenceForCapture())){
                UE_LOG(LogGP020C,Display,TEXT("GP050_J2_CAPTURE_DENY reason=retention_owner"));return Cancel();
            }
            const bool Changed=D.Capture->latest()!=B->bound;
            if(!D.Capture->publication(D.Pin,*D.Proof,B->bound,*Published))return Cancel();
            if(Changed){D.Ready.reset();D.Cut.reset();}
        }
        // A reliable offer may arrive before the client's replicated actors.
        // Retry only the same immutable offer within original Login deadline.
        if(!D.OfferAcknowledged){
            if(!D.Offer||!PWGv3J3UE::J2NativeChannel(*PC,GS,DeveloperLogin->NativeRegistry(),D.Capture->pin(),*D.Proof))return Cancel();
            auto* Conn=PC->GetNetConnection();const double Now=FPlatformTime::Seconds();
            if((D.LastOfferTime<0.||Now-D.LastOfferTime>=.5)&&Conn&&PWGv3J3UE::J2Credit(*Conn,*D.Offer)){
                D.LastOfferTime=Now;PC->ClientJ3J2Offer(*D.Offer);
            }
            return true;
        }
        if(D.Capture->pump(D.Pin,*D.Proof)==X::Result::Abort)return Cancel();
        if(!D.Cursor.Pump(*PC,GS,DeveloperLogin->NativeRegistry(),D.Capture->pin(),*D.Proof,
                          D.Capture->sender(),[&](const FPWGv3J3J2Fragment& F){PC->ClientJ3J2Fragment(F);}))return Cancel();
        return true;
    }
    // Post-publication transport remains on the exact retained B sender.
    // Send Barrier on the reliable owner channel before the first activation
    // fragment; AP has no gameplay/NP alignment grant from this message.
    bool PumpJ2NativePair(const APWGv3SandboxGameState& GS,bool bAfterFlush=false){
        using namespace d32::terrain::j3;namespace X=gp050join;
        const TCHAR* Reason=TEXT("pair");
        if(!J2ExactNativePair(GS,&Reason)){
            UE_LOG(LogGP020C,Display,TEXT("GP050_J2_PAIR_PUMP_DENY reason=%s"),Reason);return CancelJ2Exact();
        }
        auto& D=*J2Pending;auto& C=*D.Capture;
        if(X::Clock::now()>=D.Pin.deadline)return CancelJ2Exact();
        if(!C.ownerCommitted())return true; // wait for actual next native boundary
        auto* PC=Cast<APWGv3SandboxController>(D.Actual->controller.Object.Get());
        const auto B=Joint->bundle();const auto Head=B?F5->ReceiptForPublished(B->bound):std::nullopt;
        if(!PC||!D.Barrier||!D.BarrierControl||!Head||!C.publication(D.Pin,*D.Proof,B->bound,*Head))return RetireJ2Published();
        auto* Conn=PC->GetNetConnection();
        if(!D.BarrierSent){
            int64 Measured=0;
            const bool Credit=Conn&&PWGv3J3UE::J2PostPublicationCredit(*Conn,*D.BarrierControl,Measured);
            const double Now=FPlatformTime::Seconds();
            auto& Next=D.BarrierCreditNext[bAfterFlush?1:0];
            if(Conn&&(Now>=Next||Credit)){
                Next=Now+1.;
                UE_LOG(LogGP020C,Display,TEXT("GP050_J2_HOST_BARRIER_CREDIT phase=%s sent=%d ready=%d queued=%d buffered=%lld measured=%lld bunch=%lld packet=%d overhead=%d speed=%d"),
                    bAfterFlush?TEXT("post"):TEXT("actor"),int32(Credit),Conn->IsNetReady(),Conn->QueuedBits,(long long)Conn->SendBuffer.GetNumBits(),
                    (long long)Measured,(long long)Conn->GetMaxSingleBunchSizeBits(),Conn->MaxPacket,Conn->PacketOverhead,Conn->CurrentNetSpeed);
            }
            if(Credit){
                D.BarrierSent=true;D.BarrierSendFrame=GFrameCounter;PC->ClientJ3J2Barrier(*D.BarrierControl);
            }
            return true;
        }
        if(D.BarrierSendFrame==GFrameCounter)return true;
        if(!D.Cursor.Pump(*PC,GS,DeveloperLogin->NativeRegistry(),C.pin(),*D.Proof,
                          C.sender(),[&](const FPWGv3J3J2Fragment& F){PC->ClientJ3J2Fragment(F);},true))return RetireJ2Published();
        return true;
    }
    bool J2HostOfferAck(const APWGv3SandboxGameState& GS,APWGv3SandboxController& PC,const FPWGv3J3J2Offer& Offer){
        const auto Fail=[](const TCHAR* Why){UE_LOG(LogGP020C,Display,TEXT("GP050_J2_ACK_DENY reason=%s"),Why);return false;};
        if(!J2Pending||!J2Pending->Offer||!(*J2Pending->Offer==Offer)||J2Pending->CancelRequested||
           !J2Pending->Capture||!J2Pending->Proof||!J2Pending->Actual||!DeveloperLogin||
           J2Pending->Actual->controller!=PWGv3J3UE::FWeakNativeObject(&PC))return Fail(TEXT("offer_or_owner"));
        const TCHAR* Reason=TEXT("hostonly");
        if(!J2ExactHostOnly(GS,&Reason))return Fail(Reason);
        if(!DeveloperLogin->LiveExact(J2Pending->Pin,*J2Pending->Proof))return Fail(TEXT("grant_liveness"));
        if(!F5||!J2Pending->Capture->usesRetentionFence(F5->RetentionFenceForCapture()))return Fail(TEXT("retention_owner"));
        if(!PWGv3J3UE::J2NativeChannel(PC,GS,DeveloperLogin->NativeRegistry(),J2Pending->Capture->pin(),*J2Pending->Proof))return Fail(TEXT("native_channel"));
        if(!J2Pending->OfferAcknowledged)UE_LOG(LogGP020C,Display,TEXT("GP050_J2_AP_OFFER_ACK serial=%lld base=%lld"),Offer.Serial,Offer.BaseTx);
        J2Pending->OfferAcknowledged=true;return true;
    }
    // Actual server controller RPC dispatch. READY is only a detached
    // content witness and never consumes the native grant.
    bool J2HostControl(const APWGv3SandboxGameState& GS,APWGv3SandboxController& PC,const FPWGv3J3J2Control& Msg){
        namespace X=d32::terrain::j3::gp050join;
        if(!J2Pending||!J2Pending->OfferAcknowledged||J2Pending->CancelRequested||
           !J2Pending->Capture||!J2Pending->Proof||!J2Pending->Actual||!DeveloperLogin||
           J2Pending->Actual->controller!=PWGv3J3UE::FWeakNativeObject(&PC))return false;
        auto& D=*J2Pending;auto& C=*D.Capture;
        if(!F5||!C.usesRetentionFence(F5->RetentionFenceForCapture())||
           (D.NativeAdmitted?!J2ExactNativePair(GS):
           (!J2ExactHostOnly(GS)||!DeveloperLogin->LiveExact(D.Pin,*D.Proof))))return false;
        // Byte ACK is independent of head advancement; READY is not.
        const std::span<const uint8_t> Bytes(Msg.Payload.GetData(),size_t(Msg.Payload.Num()));
        if(!PWGv3J3UE::J2NativeChannel(PC,GS,DeveloperLogin->NativeRegistry(),C.pin(),*D.Proof)||!Msg.Valid())return false;
        if(auto Ack=X::control::decodePartAck(Bytes,C.pin(),D.Proof->connection))
            return C.sender().ack(C.pin(),Ack->serial,Ack->index,X::Clock::now())!=d32::terrain::j3::AckProgress::Invalid;
        if(D.NativeAdmitted)return false; // no new READY or cut after native admission
        const auto B=Joint->bundle();const auto Head=B?F5->ReceiptForPublished(B->bound):std::nullopt;
        if(!Head||C.latest()!=B->bound)return false;
        if(!PWGv3J3UE::J2HostControl(PC,GS,DeveloperLogin->NativeRegistry(),C.pin(),*D.Proof,
                                   C.sender(),C.identity(),*Head,Msg))return false;
        const auto Ready=X::control::decodeReady(std::span<const uint8_t>(Msg.Payload.GetData(),size_t(Msg.Payload.Num())),
                                                C.pin(),D.Proof->connection,C.identity());
        if(Ready){
            auto Cut=C.ready(*Ready,B->bound,*Head);
            if(!Cut)return false;
            D.Ready=*Ready;D.Cut=std::move(*Cut);
        }
        return true;
    }
#endif
    bool PumpJ3(const APWGv3SandboxGameState& GS,bool bResetProof=false){
        if(!bJ3)return true;
        // Never reconstruct/pump a peer in the cleanup interval. Actor Tick
        // only checks the completed cleanup; only StepDomain may retire.
        if(AttachedLogout){
            // A reset snapshot transfer may not report a retirement as successful.
            if(bResetProof)return false;
            if(!AttachedCleanupConfirmed(GS))return AbortAttachedLogout(TEXT("cleanup_pump"));
            return true;
        }
        if(bResetProof&&(AttachedPrepared||AttachedDormant))return false;
        if(AttachedPrepared&&!PollAttachedPrepared(GS))return false;
        if(!PollJoiningCancellation(GS))return false;
        CloseCancelledJoiningConnection(GS);
        CloseCancelledPreparedConnection(GS); // actor pump, never NP callback
        PumpPreparedTransfer(GS);
        PumpPreparedPairOffer(GS);
        if(!Joint||!Clock||!J3Members)return false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(J2Pending&&J2Pending->GameplayReleased)return !bResetProof&&PumpJ2Released(GS);
        if(J2Pending&&J2Pending->NativeAdmitted&&!J2Pending->RetirementQueued){
            return !bResetProof&&PumpJ2NativePair(GS);
        }
#endif
        if(!J3KnownPlayers(GS))return false;
        if(R3Spec&&bR3NeutralStarted&&!bR3ActivatedSent)return PumpR3Live(GS);
        using Phase=d32::terrain::j3::MembershipPhase;
        if(J3Members->phase()==Phase::Departing||J3Members->phase()==Phase::HostOnly){
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
            if(J2Pending&&(bResetProof||(J3Members->phase()==Phase::HostOnly&&!PumpJ2HostOnly(GS))))return false;
#endif
            if(J1CatchupPilot){J1CatchupPilot->Cancel();J1CatchupPilot.reset();bJ1CatchupPilotRejected=true;}
            return !bResetProof;
        }
        // Never reconstruct the initial fixed-pair FAuthorityPeer while
        // a fresh participant is dormant. No transfer or ACK dispatch yet.
        if(bAttached&&J3Members->phase()==Phase::Joining){
            if(bResetProof)return false;
            if(AttachedDormant&&AttachedDormant->CancelRequested)return JoiningCancellationContext(GS);
            if(!AttachedDormantMatches(GS))return false;
            if(AttachedDormant->PairTag)PumpLivePreparedCommit(GS);
            return true;
        }
        if(J3Members->phase()!=Phase::Pair||Pawns.Num()!=2||GS.PlayerArray.Num()!=2)return false;
        auto Active=Joint->bundle();if(!Active)return true; // first NP step pending
        FPWGv3J3Admission A;
        A.World=int32(Active->bound->id.content.request.world);A.Epoch=int32(Epoch);A.Seed=GS.EffectiveSeed;
        A.Bottom=J1FloorBottom/J1Scale;A.Thickness=J1FloorThickness/J1Scale;A.Half=J1RemovalHalf/J1Scale;
        APWGv3SandboxController* Remote=nullptr;
        for(int32 I=0;I<2;++I){
            const auto& V=Pawns[I];auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
            auto* PS=PC?PC->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
            if(!J3NativeMatches(V)||!PC||!PS||PS!=V.PlayerState.Get()||PS->PawnEpoch!=V.PawnEpoch||PS->ConnectionId.IsEmpty()||
               PS->GetPawn()!=V.Pawn.Get()||PC->GetPawn()!=V.Pawn.Get()||PC->IsLocalController()!=V.bLocal||
               V.Key.id>uint64_t(MAX_int64))return false;
            FPWGv3J3Member& M=I?A.Second:A.First;
            M.Player=V.PlayerId;M.Generation=V.PawnEpoch;M.Capsule=int64(V.Key.id);M.Radius=V.HX;M.Half=V.HZ;M.Mass=80;
            if(!V.bLocal){if(Remote)return false;Remote=PC;A.Recipient=V.PlayerId;}
        }
        if(!Remote||!A.Valid())return false;
        if(!J3Peer){
            if(bAttached){
                const auto* Expected=Joint->selectedAttached();if(!Expected||!Expected->fixedContent)return false;
                const auto& M=A.Recipient==A.First.Player?A.First:A.Second;
                d32::terrain::j3::TransferId Channel{uint64_t(A.World),Epoch,Epoch,uint64_t(M.Player),uint64_t(M.Generation),0,0};
                auto G=d32::terrain::j3::attachedAgreement(Channel,*Expected,J3Roster(),Active->bound->source);
                if(!G)return false;
                J3Peer=std::make_unique<PWGv3J3UE::FAuthorityPeer>(*Remote,A,d32::wire::Profile::Attached,PWGv3J3UE::MakeAttachedOffer(A,*G));
            }else{
                const auto Mode=SelectedTraversalReceipt32();
                if(bool(NativeObjectContract)!=(Mode==d32::wire::TraversalReceipt::Version2Owners))return false;
                std::optional<d32::terrain::j3::gp050profile::Offer> Product;
                if(APWGv3DynamicPlayground::GP050ProductRequested()){
                    if(!F5||!F5->ProductMode()||!Active->bound||!Active->bound->finalRoot)return false;
                    namespace F=pwg::field;namespace M=d32::terrain::j3::gp050profile;
                    const auto Root=Active->bound->finalRoot;
                    std::vector<F::Material> Materials;
                    for(const auto& Entry:Root->registry().materials())Materials.push_back(Entry.second);
                    auto Registry=F::Registry::create(std::move(Materials));
                    const F::a2::j3wire::Identity Identity{Root->config(),Registry,Epoch,Epoch,Active->bound->id.content.origin,J1Active,true};
                    Product=M::make(Identity,APWGv3DynamicPlayground::TraversalNPProtocolRequested(),F::a2::f5::format(Identity));
                    if(!Product)return false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
                    if(DeveloperLogin&&!DeveloperLogin->MatchesProfile(*Product))return false;
#endif
                }
                J3Peer=std::make_unique<PWGv3J3UE::FAuthorityPeer>(*Remote,A,d32::wire::Profile::Legacy,std::nullopt,J1Active,
                    Mode,NativeObjectContract,std::move(Product));
            }
        }
        if(!J3Peer->Matches(*Remote,A))return false;
        if(!bAttached&&JointInteractive())for(auto& V:Pawns){
            CaptureCatchCatalogue(V);TraceIntegratedGripGeometry(V);
        }
        if(!bAttached&&!J3RemovalGate)J3RemovalGate=std::make_unique<d32::terrain::j3::RemovalAuthority>(*Joint,J3Roster(),J1FloorBottom,J1FloorThickness,J1RemovalHalf,NativeObjectContract);
        if(bAttached&&Clock->attachedPending()&&J3Peer->AttachedReady()&&Joint->attachedDisplayReady()){
            auto R=AuthorityRegistry();std::vector<d32::Event> Events;
            if(!R||!Joint->finalizeAttached(std::move(*R),uint64_t(A.Recipient),J3Roster(),Events))return false;
            UE_LOG(LogGP020C,Display,TEXT("J3H_FINALIZED frame=%llu epoch=%llu"),(unsigned long long)Clock->tick(),(unsigned long long)Epoch);
        }
        // The WAL receipt is never obtained from a client. No transfer or
        // external ACK for a root not durably and canonically published.
        const auto Durable=F5?F5->ReceiptForPublished(Active->bound):std::nullopt;
        if(F5&&!Durable){Joint->stop();return false;}
        // Explicit existing-pair runtime witness only. J2 membership,
        // grants and client input barriers remain unchanged. Observe the
        // exact durable publication BEFORE the existing encoder sends it.
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050J1CatchupPilot"))&&!bJ1CatchupPilotRejected){
            namespace F=pwg::field;namespace G=pwg::gp050;
            auto* PS=Remote->GetPlayerState<APWGv3SandboxPlayerState>();
            const auto Root=Active->bound->finalRoot;
            const auto& C=Active->bound->id.content;
            const G::catchup::TransferScope Scope{G::ExactIdentity(TCHAR_TO_UTF8(*GS.SessionId)),
                C.request.domainEpoch,C.request.fieldEpoch,uint64_t(PS?PS->PawnEpoch:0),1};
            const G::ExactIdentity Conn(PS?TCHAR_TO_UTF8(*PS->ConnectionId):"");
            if(bAttached||!F5||!F5->ProductMode()||!Durable||!Root||!PS||!Scope.valid()||!Conn.valid()||
               APWGv3DynamicPlayground::TraversalNPProtocolRequested()!=9){
                if(J1CatchupPilot)J1CatchupPilot->Cancel();
                J1CatchupPilot.reset();bJ1CatchupPilotRejected=true;
                UE_LOG(LogGP020C,Error,TEXT("GP050_J1_PILOT_FAIL reason=scope"));
            }else try{
                if(!J1CatchupPilot){
                    std::vector<F::Material> Materials;
                    for(const auto& Entry:Root->registry().materials())Materials.push_back(Entry.second);
                    auto Registry=F::Registry::create(std::move(Materials));
                    F::a2::j3wire::Identity Identity{Root->config(),Registry,C.request.fieldEpoch,C.request.domainEpoch,C.origin,J1Active,true};
                    J1CatchupPilot=std::make_unique<PWGv3J3UE::FContentCatchupPilot>(std::move(Identity),Scope,Conn,uint64_t(PS->GetPlayerId()),F5->RetentionFenceForCapture());
                }
                if(!J1CatchupPilot->Matches(Scope,Conn,uint64_t(PS->GetPlayerId()),F5->RetentionFenceForCapture())){
                    J1CatchupPilot->Cancel();J1CatchupPilot.reset();bJ1CatchupPilotRejected=true;
                }else J1CatchupPilot->Publication(Active->bound,*Durable,Joint->accounting());
            }catch(...){
                J1CatchupPilot.reset();bJ1CatchupPilotRejected=true;
                UE_LOG(LogGP020C,Error,TEXT("GP050_J1_PILOT_FAIL reason=owner-exception"));
            }
        }
        if(!J3Peer->Pump(Active->bound,[&](uint64_t Recipient)->std::optional<d32::wire::Packet>{
            auto R=AuthorityRegistry();return R?(bAttached?Joint->captureSelected(std::move(*R),Recipient,J3Roster()):Joint->capture(std::move(*R),Recipient,SelectedTraversalReceipt32())):std::nullopt;
        },!bAttached||!Clock->attachedPending(),bResetProof,[&](const pwg::j1::BoundLease& B,pwg::field::a2::j3wire::Kind K,const std::vector<uint8_t>& Bytes){
            if(J1CatchupPilot&&Durable)J1CatchupPilot->Canonical(B,K,Bytes,*Durable);
        }))return false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(DeveloperLogin&&!DeveloperLogin->Published()&&Joint->interactive()&&
           J3Peer->Installed(Active->bound->id.content.nextTx)&&!DeveloperLogin->PublishInitial())return false;
#endif
        if(Durable&&Durable->tx!=F5AckTx&&JointInteractive()){
            if(Durable->tx<=F5AckTx){Joint->stop();return false;}
            const auto Hex=[](const pwg::j1::Digest& D){FString S;for(auto Byte:D)S+=FString::Printf(TEXT("%02x"),uint32(Byte));return S;};
            if(Durable->ledger.isV2()){
                UE_LOG(LogGP020C,Display,TEXT("GP050_F5_PUBLISHED tx=%llu record=%s root=%s materials=%llu"),
                    (unsigned long long)Durable->tx,*Hex(Durable->record),*Hex(Durable->root),
                    (unsigned long long)Durable->ledger.generalized()->count);
            }else UE_LOG(LogGP020C,Display,TEXT("GP031_F5_ACK tx=%llu record=%s root=%s ledger7=%llu ledger42=%llu"),
                (unsigned long long)Durable->tx,*Hex(Durable->record),*Hex(Durable->root),
                (unsigned long long)Durable->ledger[0],(unsigned long long)Durable->ledger[1]);
            const auto Metrics=F5->Metrics();
            UE_LOG(LogGP020C,Display,TEXT("GP031_F5_IO tx=%llu worker_us=%llu flush_us=%llu rename_us=%llu flushes=%llu renames=%llu"),
                (unsigned long long)Durable->tx,(unsigned long long)F5->IoMicros(),
                (unsigned long long)Metrics.flushMicros,(unsigned long long)Metrics.renameMicros,
                (unsigned long long)Metrics.flushes,(unsigned long long)Metrics.renames);
            F5AckTx=Durable->tx;
        }
        return true;
    }
    std::optional<uint64_t> GP050CompletedTick()const noexcept{
        if(!Solver||!Clock||!Clock->healthy()||Solver->tick()!=Clock->tick())return {};
        const auto Local=Clock->tick();
        if(!R3Spec)return Local?std::optional<uint64_t>(Local):std::nullopt;
        if(!R3Map||R3Map->domain().epoch!=Epoch)return {};
        return pwg::gp050::fresh::toolCompletedTick(Local,Clock->nextNative(),R3Map->domain(),&*R3Map);
    }
    std::optional<uint64_t> GP050ToolDomainEpoch(const pwg::j1::BoundLease& B)const noexcept{
        namespace R=pwg::gp050::fresh;
        if(!R3Spec){
            auto E=R::toolDomainEpoch(B);return E&&*E==Epoch?E:std::nullopt;
        }
        if(!R3Map||!R3RecoveredBound||!R3RecoveredRoot||!bR3ActivatedSent||
           R3Map->domain().epoch!=Epoch||!B)return {};
        const R::CheckpointPin Pin{R3RecoveredRoot,R3RecoveredBound->id,R3Spec->head,*R3Map};
        auto E=R::toolDomainEpoch(B,&Pin);
        return E&&*E==Epoch?E:std::nullopt;
    }
    void GP050Notify(const pwg::gp050::ValidatedIntent& I,const pwg::gp050::RequestOutcome& Result){
        if(!F5||!F5->ProductMode())return;
        auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return uint64(X.PlayerId)==I.key.principal&&uint64(X.PawnEpoch)==I.key.pawnGeneration;});
        auto* PC=V?Cast<APWGv3SandboxController>(V->Controller.Get()):nullptr;
        if(!PC||!J3NativeMatches(*V)||PC->GetPawn()!=V->Pawn.Get())return;
        const auto* PS=PC->GetPlayerState<APWGv3SandboxPlayerState>();
        const auto* GS=PC->GetWorld()->GetGameState<APWGv3SandboxGameState>();
        if(!PS||!GS||I.key.connectionIncarnation!=TCHAR_TO_UTF8(*PS->ConnectionId)||
           I.key.sessionEpoch!=TCHAR_TO_UTF8(*GS->SessionId))return;
        FPWGv3GP050ToolOutcome O;
        if(!FGuid::Parse(GS->SessionId,O.Session))return;
        O.PawnGeneration=V->PawnEpoch;O.DomainEpoch=int64(I.key.domainEpoch);O.Sequence=int64(I.key.sequence);
        O.RequestId=Result.j1.id;O.AcceptedTick=Result.acceptedTick;O.Status=uint8(Result.status);
        if(Result.status==pwg::gp050::RequestStatus::Success){
            if(!Result.receipt||!Result.activation)return;
            O.Tx=Result.receipt->tx;O.ActivationTick=Result.activation->activationTick;
            for(auto Byte:Result.receipt->root)O.Root+=FString::Printf(TEXT("%02x"),uint32(Byte));
            for(auto Byte:Result.receipt->record)O.Record+=FString::Printf(TEXT("%02x"),uint32(Byte));
        }
        PC->ClientGP050ToolOutcome(O);
    }
    void GP050NotifyRetained(const pwg::gp050::ValidatedIntent& I){
        if(GP050Identity)if(auto Result=GP050Identity->classifySeenValidated(I,I.key))GP050Notify(I,Result->outcome);
    }
    bool ValidateGP050Tool(APWGv3SandboxController& Controller,const FPWGv3GP050ToolRequest& Q,
                           const pwg::gp050::ValidatedIntent* Recheck=nullptr){
        namespace G=pwg::gp050;namespace F=pwg::field;
        const auto* PS=Controller.GetPlayerState<APWGv3SandboxPlayerState>();
        const auto* GS=Controller.GetWorld()->GetGameState<APWGv3SandboxGameState>();
        auto B=Joint?Joint->bundle():nullptr;
        const uint64 Before=B&&B->bound?B->bound->id.content.nextTx:0;
        bool OutcomeSent=false;
        auto Reject=[&](G::IntakeCode Code){
            UE_LOG(LogGP020C,Display,TEXT("GP050_D1_REJECT player=%d seq=%lld reason=%d tx=%llu"),PS?PS->GetPlayerId():-1,Q.Sequence,int32(Code),(unsigned long long)Before);
            if(!Recheck&&!OutcomeSent&&F5&&F5->ProductMode()&&PS&&GS&&Q.Sequence>0&&Q.PawnGeneration==PS->PawnEpoch&&uint64(Q.DomainEpoch)==Epoch){
                FGuid Session;
                auto* Native=Pawns.FindByPredicate([&](const FPawn32& X){return X.Controller.Get()==&Controller;});
                if(Native&&J3NativeMatches(*Native)&&FGuid::Parse(GS->SessionId,Session)&&Session==Q.Session){
                    FPWGv3GP050ToolOutcome O;O.Session=Session;O.PawnGeneration=PS->PawnEpoch;O.DomainEpoch=Q.DomainEpoch;O.Sequence=Q.Sequence;
                    O.Status=uint8(G::RequestStatus::Reject);Controller.ClientGP050ToolOutcome(O);
                }
            }
            return false;
        };
        if(!bJ3||bAttached||!Controller.HasAuthority()||!Solver||!Clock)
            return Reject(G::IntakeCode::NotReady);
        auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Controller.Get()==&Controller;});
        if(!V||!PS||!J3NativeMatches(*V)||V->PlayerId<=0||V->PawnEpoch<=0||Q.PawnGeneration!=V->PawnEpoch||
           Controller.GetPawn()!=V->Pawn.Get()||PS->GetPawn()!=V->Pawn.Get())
            return Reject(G::IntakeCode::WrongOwner);
        if(!V->Pawn.IsValid()||V->Pawn->IsActorBeingDestroyed()||!Solver->bindingValid(V->Key)||
           !b2Body_IsValid(Solver->nativeBody(V->Key))||!b2Body_IsEnabled(Solver->nativeBody(V->Key)))
            return Reject(G::IntakeCode::NotAlive);
        FGuid IntakeSession;
        if(!GS||!FGuid::Parse(GS->SessionId,IntakeSession)||!IntakeSession.IsValid()||Q.Session!=IntakeSession||
           Q.World<=0||Q.FieldEpoch<=0||Q.DomainEpoch<=0||uint64(Q.DomainEpoch)!=Epoch)
            return Reject(G::IntakeCode::WrongEpoch);
        const auto& Tool=G::SandboxRemovalV1;
        if(Q.ToolId!=int32(Tool.id)||Q.ToolRevision!=int32(Tool.revision))return Reject(G::IntakeCode::WrongTool);
        if(!GS->bFixtureReady||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050Tool")))return Reject(G::IntakeCode::NoPermission);
        const auto LocalNow=Solver->tick();
        const auto AcceptedNow=GP050CompletedTick();
        if(!AcceptedNow||(R3Spec&&(!R3Map||R3Map->domain().session!=G::ExactIdentity(TCHAR_TO_UTF8(*GS->SessionId)))))
            return Reject(G::IntakeCode::NotReady);
        const auto Now=*AcceptedNow;
        if(Q.Sequence<=0)return Reject(G::IntakeCode::DuplicateOrOld);
        if(Q.CellX<0||Q.CellZ<0||Q.CellX>=J1Active.side()||Q.CellZ>=J1Active.side()||
           Q.OffsetXmm<0||Q.OffsetZmm<0||Q.OffsetXmm>=int32(J1Active.side()==128?100:50)||
           Q.OffsetZmm>=int32(J1Active.side()==128?100:50))return Reject(G::IntakeCode::InvalidTarget);
        G::ValidatedIntent I;
        I.key.principal=uint64(V->PlayerId);I.key.connectionIncarnation=TCHAR_TO_UTF8(*PS->ConnectionId);
        I.key.pawnGeneration=uint64(V->PawnEpoch);I.key.sequence=uint64(Q.Sequence);
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(DeveloperLogin){
            const auto Native=DeveloperLogin->GameplayIdentity(Controller);
            if(!Native)return Reject(G::IntakeCode::WrongOwner);
            I.key.principal=Native->connection.principal.subject;
            I.key.connectionIncarnation=std::to_string(Native->connection.incarnation);
            I.key.pawnGeneration=Native->pawn;
        }
#endif
        I.key.sessionEpoch=TCHAR_TO_UTF8(*GS->SessionId);I.key.domainEpoch=Epoch;
        I.world=uint64(Q.World);I.fieldEpoch=uint64(Q.FieldEpoch);I.baseTx=Before;
        I.intentTick=Q.Tick>0?uint64(Q.Tick):0;I.acceptedTick=Now;
        I.target={{{Q.ChunkX,Q.ChunkZ},uint16(Q.CellX),uint16(Q.CellZ)},uint16(Q.OffsetXmm),uint16(Q.OffsetZmm)};
        I.tool=Tool;
        if(Recheck){
            if(I.key!=Recheck->key||I.world!=Recheck->world||I.fieldEpoch!=Recheck->fieldEpoch||
               G::canonicalPayload(I)!=G::canonicalPayload(*Recheck))return Reject(G::IntakeCode::WrongOwner);
        }else if(GP050Identity){
            // Exact current native identity, no client-supplied principal.
            // Classify retained retries even when Tx/tick/cooldown moved on.
            if(!GP050Identity->bind(G::scopeOf(I.key)))return Reject(G::IntakeCode::WrongOwner);
            if(auto Seen=GP050Identity->classifySeenValidated(I,I.key)){
                UE_LOG(LogGP020C,Display,TEXT("GP050_D3_SEEN player=%d seq=%lld status=%d request=%llu execute=0"),
                    V->PlayerId,Q.Sequence,int32(Seen->outcome.status),(unsigned long long)Seen->outcome.j1.id);
                GP050Notify(I,Seen->outcome);return false;
            }
        }
        if(F5&&F5->RotationPending())return Reject(G::IntakeCode::NotReady);
        if(!B||!B->bound||!B->bound->finalRoot||!JointInteractive())return Reject(G::IntakeCode::NotReady);
        const auto& Id=B->bound->id.content;
        const auto Domain=GP050ToolDomainEpoch(B->bound);
        if(!Domain||I.world!=Id.request.world||I.fieldEpoch!=Id.request.fieldEpoch||I.key.domainEpoch!=*Domain||
           Q.Tx<=0||uint64(Q.Tx)!=Before)return Reject(G::IntakeCode::WrongEpoch);
        // Keep the on-wire NP age check local; the authority acceptance,
        // queue expiry, cooldown and WAL metadata all use mapped time.
        if(!Recheck&&(Q.Tick<=0||!G::fresh::recentToolIntent(uint64(Q.Tick),LocalNow)))return Reject(G::IntakeCode::StaleTick);
        if(!Recheck){
        // Bound expensive LOS work even for rejected fresh packets; at most
        // eight checks per member per 15-tick window. No change to Tx.
        if(Now<V->GP050AttemptWindow||Now-V->GP050AttemptWindow>=Tool.cooldownTicks){
            V->GP050AttemptWindow=Now;V->GP050Attempts=0;
        }
        if(V->GP050Attempts>=8)return Reject(G::IntakeCode::Cooldown);
        ++V->GP050Attempts;
        if(V->GP050LastAccepted){
            const auto& Last=*V->GP050LastAccepted;
            if(uint64(Q.Sequence)<=Last.key.sequence)return Reject(G::IntakeCode::DuplicateOrOld);
            if(Now<Last.acceptedTick||Now-Last.acceptedTick<Tool.cooldownTicks)return Reject(G::IntakeCode::Cooldown);
        }
        }
        const auto Root=B->bound->finalRoot;
        const auto& Cfg=Root->config();
        if(Cfg.cellCmDenominator!=1||!((Cfg.side==128&&Cfg.cellCmNumerator==10)||(Cfg.side==256&&Cfg.cellCmNumerator==5)))
            return Reject(G::IntakeCode::NoPermission);
        const int32 CellMm=int32(Cfg.cellCmNumerator)*10;
        if(Q.CellX<0||Q.CellZ<0||Q.CellX>=Cfg.side||Q.CellZ>=Cfg.side||
           Q.OffsetXmm<0||Q.OffsetZmm<0||Q.OffsetXmm>=CellMm||Q.OffsetZmm>=CellMm)
            return Reject(G::IntakeCode::InvalidTarget);
        F::Address Target{{Q.ChunkX,Q.ChunkZ},uint16(Q.CellX),uint16(Q.CellZ)};
        const auto TX=F::relativeAxis(Target.chunk.x,Id.origin.chunk.x,Target.x,Cfg.side,Id.origin.radius);
        const auto TZ=F::relativeAxis(Target.chunk.z,Id.origin.chunk.z,Target.z,Cfg.side,Id.origin.radius);
        if(!TX||!TZ)return Reject(G::IntakeCode::OutOfRange);
        const auto Pose=Solver->pose(V->Key);
        if(!d32::finite(Pose.p))return Reject(G::IntakeCode::NotAlive);
        const double SX=Pose.p.x*10.,SZ=Pose.p.z*10.;
        const double EX=double(*TX)*CellMm+Q.OffsetXmm,EZ=double(*TZ)*CellMm+Q.OffsetZmm;
        const double DX=EX-SX,DZ=EZ-SZ;
        if(DX*DX+DZ*DZ>double(Tool.rangeMm)*Tool.rangeMm)return Reject(G::IntakeCode::OutOfRange);
        const auto Start=F::a2::addressFromLocalCm(Cfg,Id.origin,Pose.p.x,Pose.p.z);
        if(!Start)return Reject(G::IntakeCode::NotReady);
        const auto AX=F::relativeAxis(Start->chunk.x,Id.origin.chunk.x,Start->x,Cfg.side,Id.origin.radius);
        const auto AZ=F::relativeAxis(Start->chunk.z,Id.origin.chunk.z,Start->z,Cfg.side,Id.origin.radius);
        if(!AX||!AZ||std::abs(*TX-*AX)>41||std::abs(*TZ-*AZ)>41)return Reject(G::IntakeCode::OutOfRange);
        // Bounded closed-cell slab test: any touched solid except the target blocks.
        // Missing canonical owners are not implicit air. No lag compensation.
        // Include adjacent boundary cells in the bounded supercover. Slabs
        // reject all cells the actual closed segment does not touch.
        for(int64 Z=std::min(*AZ,*TZ)-1;Z<=std::max(*AZ,*TZ)+1;++Z){
            for(int64 X=std::min(*AX,*TX)-1;X<=std::max(*AX,*TX)+1;++X){
                double Lo=0.,Hi=1.;
                auto Slab=[&](double StartAxis,double Delta,int64 Cell){
                    const double Min=double(Cell)*CellMm,Max=Min+CellMm;
                    if(std::abs(Delta)<1.e-9)return StartAxis>=Min&&StartAxis<=Max;
                    double A=(Min-StartAxis)/Delta,C=(Max-StartAxis)/Delta;
                    if(A>C)std::swap(A,C);
                    Lo=std::max(Lo,A);Hi=std::min(Hi,C);return Lo<=Hi;
                };
                if(!Slab(SX,DX,X)||!Slab(SZ,DZ,Z))continue;
                auto A=F::offset(*Start,int32(X-*AX),int32(Z-*AZ),Cfg.side);
                if(!A)return Reject(G::IntakeCode::NotReady);
                auto It=Root->chunks().find(A->chunk);
                if(It==Root->chunks().end()||!Root->derivedReady(A->chunk))return Reject(G::IntakeCode::NotReady);
                const auto* Mat=Root->registry().find(It->second->at(A->x,A->z));
                if(!Mat)return Reject(G::IntakeCode::NotReady);
                if(Mat->solid&&(X!=*TX||Z!=*TZ))return Reject(G::IntakeCode::Occluded);
            }
        }
        // Query the same native Box2D world for non-field blockers (other bodies).
        struct Ray {b2BodyId pawn;std::vector<b2BodyId> terrain;bool blocked=false;b2Vec2 start{};};
        Ray R{Solver->nativeBody(V->Key)};
        R.start=d32::meters(Pose.p);
        for(const auto& Feature:B->features)R.terrain.push_back(Solver->nativeBody(Feature.key));
        const auto W=b2Body_GetWorld(R.pawn);
        // Box2D ray casting ignores initial overlap; test the current start
        // against other actual blocking bodies, as in the native beam query.
        b2World_OverlapAABB(W,R.start,{{-.000001f,-.000001f},{.000001f,.000001f}},b2DefaultQueryFilter(),
            [](b2ShapeId Shape,void* Context)->bool{
                auto& R=*static_cast<Ray*>(Context);
                if(!b2Shape_IsValid(Shape)){R.blocked=true;return false;}
                const auto Body=b2Shape_GetBody(Shape);
                if(B2_ID_EQUALS(Body,R.pawn)||b2Shape_IsSensor(Shape))return true;
                for(auto T:R.terrain)if(B2_ID_EQUALS(Body,T))return true;
                if(b2Shape_TestPoint(Shape,R.start)){R.blocked=true;return false;}
                return true;
            },&R);
        if(R.blocked)return Reject(G::IntakeCode::Occluded);
        b2World_CastRay(W,R.start,d32::meters({float(DX*.1),float(DZ*.1)}),b2DefaultQueryFilter(),
            [](b2ShapeId Shape,b2Pos,b2Vec2,float,void* Context)->float{
                auto& R=*static_cast<Ray*>(Context);
                if(!b2Shape_IsValid(Shape)){R.blocked=true;return 0.f;}
                auto Body=b2Shape_GetBody(Shape);
                if(B2_ID_EQUALS(Body,R.pawn)||b2Shape_IsSensor(Shape))return 1.f;
                for(auto T:R.terrain)if(B2_ID_EQUALS(Body,T))return 1.f;
                R.blocked=true;return 0.f;
            },&R);
        if(R.blocked)return Reject(G::IntakeCode::Occluded);
        if(Recheck)return true;
        if(!GP050Identity){
            if(R3Spec&&(!R3RecoveredBound||Id.request.id!=R3Spec->requestHighWater||
               B->bound!=R3RecoveredBound))return Reject(G::IntakeCode::NotReady);
            const auto High=R3Spec?R3Spec->requestHighWater:Id.request.id;
            GP050Identity=std::make_unique<G::RequestIdentity<>>(I.world,I.fieldEpoch,G::ExactIdentity(I.key.sessionEpoch),I.key.domainEpoch,High);
            if(!GP050Identity->bind(G::scopeOf(I.key)))return Reject(G::IntakeCode::WrongOwner);
        }
        const bool Product=F5&&F5->ProductMode();
        const bool QueuePilot=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050QueuePilot"));
        if((Product||QueuePilot)&&!GP050Queue.room(I)){
            G::RequestOutcome Backpressure;Backpressure.status=G::RequestStatus::Backpressure;
            GP050Notify(I,Backpressure);OutcomeSent=true;return Reject(G::IntakeCode::NotReady);
        }
        auto Admission=GP050Identity->admitValidated(I,I.key);
        if(!Admission.execute){GP050Notify(I,Admission.outcome);OutcomeSent=true;return Reject(G::IntakeCode::DuplicateOrOld);}
        if((Product||QueuePilot)&&!GP050Queue.push(I,Admission)){
            GP050Identity->reject(G::keyOf(I.key),Admission.outcome.j1);GP050NotifyRetained(I);OutcomeSent=true;return Reject(G::IntakeCode::NotReady);
        }
        UE_LOG(LogGP020C,Display,TEXT("GP050_D3_PENDING player=%d seq=%lld request=%llu queued=%d"),V->PlayerId,Q.Sequence,
            (unsigned long long)Admission.outcome.j1.id,int32(Product||QueuePilot));
        GP050Notify(I,Admission.outcome);
        V->GP050LastAccepted=std::move(I);
        UE_LOG(LogGP020C,Display,TEXT("GP050_D1_ACCEPT player=%d local=%d seq=%lld tick=%llu tx=%llu chunk=%lld,%lld cell=%d,%d"),V->PlayerId,int32(V->bLocal),Q.Sequence,(unsigned long long)Now,(unsigned long long)Before,Q.ChunkX,Q.ChunkZ,Q.CellX,Q.CellZ);
        if(R3Spec)UE_LOG(LogGP020C,Display,TEXT("GP050_R3_TOOL_CLOCK np=%llu accepted=%llu epoch=%llu field=%llu request=%llu"),
            (unsigned long long)LocalNow,(unsigned long long)Now,(unsigned long long)*Domain,
            (unsigned long long)Id.request.fieldEpoch,(unsigned long long)Admission.outcome.j1.id);
        return true;
    }
    bool RecheckGP050Intent(const pwg::gp050::ValidatedIntent& I){
        if(!Joint||!Solver)return false;
        auto B=Joint->bundle();if(!B||!B->bound)return false;
        auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return uint64(X.PlayerId)==I.key.principal&&uint64(X.PawnEpoch)==I.key.pawnGeneration;});
        auto* C=V?Cast<APWGv3SandboxController>(V->Controller.Get()):nullptr;
        FPWGv3GP050ToolRequest Q;
        if(!C||!FGuid::Parse(UTF8_TO_TCHAR(I.key.sessionEpoch.c_str()),Q.Session))return false;
        Q.World=int64(I.world);Q.FieldEpoch=int64(I.fieldEpoch);Q.DomainEpoch=int64(I.key.domainEpoch);
        Q.Tx=int64(B->bound->id.content.nextTx);Q.Tick=int64(Solver->tick());Q.Sequence=int64(I.key.sequence);
        Q.PawnGeneration=int32(I.key.pawnGeneration);Q.ToolId=int32(I.tool.id);Q.ToolRevision=int32(I.tool.revision);
        Q.ChunkX=I.target.cell.chunk.x;Q.ChunkZ=I.target.cell.chunk.z;Q.CellX=I.target.cell.x;Q.CellZ=I.target.cell.z;
        Q.OffsetXmm=I.target.offsetXmm;Q.OffsetZmm=I.target.offsetZmm;
        return ValidateGP050Tool(*C,Q,&I);
    }
    // Called after the existing Joint pump, never from the fixed-step
    // callback. Only a v2 F5 domain may submit real product work. M1 owns
    // selection of that policy; a queue pilot merely witnesses preparation.
    bool PumpGP050Queue(){
        // The maintenance fence does not invalidate the current published
        // root. It prevents new durable jobs until exact ACTIVE readback.
        if(F5&&F5->RotationPending())return !GP050InFlight&&!GP050Queue.front();
        namespace G=pwg::gp050;namespace J=pwg::j1;
        const auto* E=GP050Queue.front();
        if(!E)return !GP050InFlight;
        if(!GP050Identity||!Joint||!Solver||!Clock||!Joint->healthy())return false;
        const bool Product=F5&&F5->ProductMode();
        auto Finish=[&](bool NoChange){
            const auto Id=E->request;
            const bool Done=NoChange?GP050Identity->noChange(E->key,Id):GP050Identity->reject(E->key,Id);
            if(Done)GP050NotifyRetained(E->intent);
            return Done&&GP050Queue.pop(Id);
        };
        if(GP050InFlight){
            if(!Product)return false;
            if(Joint->busy())return true;
            auto Active=Joint->bundle();
            if(!Active||!Active->bound)return false;
            const auto Id=E->request;
            if(Active->bound->id.content.request==Id){
                // Query actual retained J1 outcome using the identical request.
                // No next writer may start before exact durable publication.
                if(!JointInteractive())return true;
                const auto Retained=Joint->submit(*GP050InFlight);
                if(!GP050Identity->publish(E->key,Id,Retained,Active->bound,*F5,E->intent.tool.cost))return false;
                UE_LOG(LogGP020C,Display,TEXT("GP050_D5_SUCCESS request=%llu tx=%llu"),(unsigned long long)Id.id,
                    (unsigned long long)Active->bound->id.content.nextTx);
            }else{
                // Staged metadata can be cleared only if F5 proves no job
                // started; otherwise stop the domain, never cancel after durable.
                if(!F5->DiscardRequestMetadata(Id)||!GP050Identity->confirmPreDurableAbort(E->key,Id))return false;
            }
            GP050NotifyRetained(E->intent);
            GP050InFlight.reset();return GP050Queue.pop(Id);
        }
        const auto AcceptedNow=GP050CompletedTick();if(!AcceptedNow)return false;
        const auto Now=*AcceptedNow;
        if(GP050Queue.expired(Now))return Finish(false);
        if(Joint->busy()||!JointInteractive())return true;
        auto B=Joint->bundle();if(!B||!B->bound)return false;
        if(!RecheckGP050Intent(E->intent))return Finish(false);
        auto Prepared=GP050Queue.prepare(B->bound->finalRoot,J1Active);
        if(Prepared.code==G::RasterCode::NoChange)return Finish(true);
        if(Prepared.code==G::RasterCode::MissingHalo||Prepared.code==G::RasterCode::Stale){
            if(GP050Queue.retry(Now))return true;
            return Finish(false);
        }
        if(Prepared.code!=G::RasterCode::Ready||!Prepared.request)return Finish(false);
        UE_LOG(LogGP020C,Display,TEXT("GP050_D4_PREPARED request=%llu base=%llu cells=%llu materials=%llu product=%d"),
            (unsigned long long)E->request.id,(unsigned long long)Prepared.request->baseTransaction,
            (unsigned long long)Prepared.request->cells.size(),(unsigned long long)Prepared.sink.size(),int32(Product));
        if(!Product)return Finish(false); // explicit diagnostic only; no false Success
        if(!GP050Identity->beginDurable(E->key,E->request))return false;
        const auto Metadata=GP050Identity->durableMetadata(E->key,E->request);
        if(!Metadata||!F5->SetRequestMetadata(*Metadata))return false;
        auto Result=Joint->submit(*Prepared.request);
        if(Result.code!=J::Code::Pending){
            if(!F5->DiscardRequestMetadata(E->request)||!GP050Identity->confirmPreDurableAbort(E->key,E->request))return false;
            GP050NotifyRetained(E->intent);
            return GP050Queue.pop(E->request);
        }
        GP050InFlight=std::move(*Prepared.request);return true;
    }
    bool RequestJ3Removal(APWGv3SandboxController& Controller,int64 Tx,int64 Tick,int64 Nonce){
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050Tool"))||!bJ3||!JointInteractive()||(!bAttached&&!J3RemovalGate)||!Controller.HasAuthority()||
           Tx<=0||Tick<=0||Nonce<=0)return false;
        const auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Controller.Get()==&Controller;});
        const auto* PS=Controller.GetPlayerState<APWGv3SandboxPlayerState>();
        if(!V||!J3NativeMatches(*V)||!PS||PS!=V->PlayerState.Get()||PS->PawnEpoch!=V->PawnEpoch||
           PS->GetPlayerId()!=V->PlayerId||PS->ConnectionId.IsEmpty()||
           Controller.GetPawn()!=V->Pawn.Get()||PS->GetPawn()!=V->Pawn.Get())return false;
        auto B=Joint->bundle();auto R=AuthorityRegistry();if(!B||!R)return false;
        const auto& id=B->bound->id.content.request;
        if(bAttached){
            // Authenticated local listen-server owner only; this fixture
            // operation derives its exact mount cells from canonical terrain.
            if(!V->bLocal||!Controller.IsLocalController()||!J3Members||
               !J3Members->isHost(uint64_t(V->PlayerId),uint64_t(V->PawnEpoch),V->Key)||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3AttachedPilot")))return false;
            const auto Reply=Joint->submitAnchorLoss(uint64_t(V->PlayerId),uint64_t(Tx),uint64_t(Tick));
            UE_LOG(LogGP020C,Display,TEXT("J3H_ANCHOR_LOSS_REQUEST player=%d tx=%lld tick=%lld nonce=%lld status=%d"),
                V->PlayerId,Tx,Tick,Nonce,int32(Reply.code));
            return Reply.code==pwg::j1::Code::Pending;
        }
        // Reuse the accepted J2 native support audit, but arm it only for
        // the actual authenticated J3 member and accepted server request.
        std::optional<d32::terrain::FeatureBinding> AuditFeature;
        const auto Ground=Solver->ground(V->Key);
        const auto I=std::find_if(B->features.begin(),B->features.end(),[&](const auto& F){return F.key==Ground.support;});
        if(I!=B->features.end()&&Joint->support(I->feature,B)==std::optional<d32::Key>(Ground.support)&&Solver->bindingValid(Ground.support))AuditFeature=*I;
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP031SupportAudit"))){
            namespace S=pwg::field::traversal32;
            const auto Audit=S::hostCurrent({B->bound,S::stampOf(B->bound),Solver->tick()},*Joint,V->Key,{V->HX,V->HZ});
            UE_LOG(LogGP020C,Display,TEXT("GP031_SUPPORT_HOST tx=%llu frame=%llu player=%d status=%d space=%d support=%llu"),
                (unsigned long long)B->bound->id.content.nextTx,(unsigned long long)Solver->tick(),V->PlayerId,int32(Audit.status),int32(Audit.space),(unsigned long long)Audit.localSupport.id);
        }
        auto Reply=J3RemovalGate->submit({uint64_t(V->PlayerId),uint64_t(V->PawnEpoch),V->Key},
            {id.world,id.fieldEpoch,id.domainEpoch,uint64_t(Tx),uint64_t(Tick),uint64_t(Nonce)},std::move(*R));
        UE_LOG(LogGP020C,Display,TEXT("J3_SERVER_REMOVAL player=%d local=%d tx=%lld tick=%lld nonce=%lld status=%d request=%llu"),
            V->PlayerId,int32(V->bLocal),Tx,Tick,Nonce,int32(Reply.status),(unsigned long long)Reply.request);
        using Status=d32::terrain::j3::RemovalStatus;
        if(Reply.status==Status::Pending&&!J2SupportLease){
            if(!AuditFeature){Joint->stop();return false;}
            J2SupportLease=B;J2SupportFeature=*AuditFeature;J2SupportPawn=V->Key;
            UE_LOG(LogGP020C,Display,TEXT("J3_SUPPORT_BEFORE player=%d tx=%llu key=%llu resolved=1"),V->PlayerId,
                (unsigned long long)B->bound->id.content.nextTx,(unsigned long long)Ground.support.id);
        }
        return Reply.status==Status::Pending||Reply.status==Status::Committed;
    }
    double GP060BasinMutationBeforeZ=0.;
    d32::Key GP060BasinMutationBeforeKey{};
    bool bGP060BasinMutationLanded=false;
    bool RequestJointRemoval(AController* Controller){
        if(bJ3||!Joint||!Joint->interactive()||!Controller||!Clock||!Clock->healthy()||Joint->busy()||J1RequestId==UINT64_MAX)return false;
        const auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Controller.Get()==Controller&&X.bLocal;});
        auto Active=Joint->bundle();if(!V||V->PlayerId<=0||!Active)return false;
        auto Root=Active->bound->finalRoot;
        auto Pose=Solver->pose(V->Key);auto Ground=Solver->ground(V->Key);
        if(J1Active.isGuidedBasinLocal()){
            // Same existing F10, owner submission, dirty closure and game
            // collision. Choose the cells directly below the real native
            // support; the historic authored seam is not this terrain.
            namespace F=pwg::field;
            const auto* W=Controller->GetWorld();
            const auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
            if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP060BasinMutationTrial"))||
               !FParse::Param(FCommandLine::Get(),TEXT("SirrohDeveloperNoSave"))||!GS||GS->bPersistenceEnabled||
               W->GetNetMode()!=NM_Standalone||Pawns.Num()!=1||!Solver->bindingValid(V->Key)||
               Root->transaction()!=1||!Ground.support.id||Ground.nz<.95f||
               !F::traversal32::groundContact(Ground)||std::hypot(Pose.v.x,Pose.v.z)>3.||V->CatchOffer)return false;
            const auto Found=std::find_if(Active->features.begin(),Active->features.end(),
                [&](const auto& Binding){return Binding.key==Ground.support;});
            if(Found==Active->features.end()||Found->descriptor.direction!=2||
               Joint->support(Found->feature,Active)!=std::optional<d32::Key>{Ground.support})return false;
            const auto origin=Active->bound->id.content.origin;
            const auto cell=double(Root->config().cellCmNumerator)/Root->config().cellCmDenominator;
            if(cell!=10.)return false;
            const auto ownerX=F::relativeAxis(Found->feature.owner.x,origin.chunk.x,0,Root->config().side,origin.radius);
            const auto ownerZ=F::relativeAxis(Found->feature.owner.z,origin.chunk.z,0,Root->config().side,origin.radius);
            if(!ownerX||!ownerZ)return false;
            const double Top=double(*ownerZ+Found->descriptor.a.z)*cell;
            const double X0=double(*ownerX+Found->descriptor.b.x)*cell;
            const double X1=double(*ownerX+Found->descriptor.a.x)*cell;
            if(X1-X0<90.||std::abs(Ground.point.z-Top)>1.8)return false;
            const double Desired=(std::floor(Pose.p.x/cell)+.5)*cell;
            const double Mid=FMath::Clamp(Desired,X0+45.,X1-45.);
            // Center on the verified flat run without excluding the real
            // capsule that owns this request.
            if(std::abs(Mid-Pose.p.x)+V->HX>45.1)return false;
            pwg::j1::Request Req;Req.key=Active->bound->id.content.request;Req.key.id=J1RequestId+1;
            Req.authorityPlayer=uint64_t(V->PlayerId);Req.intentTick=Clock->tick();Req.baseTransaction=Root->transaction();
            for(int Z=1;Z>=0;--Z)for(int X=-4;X<=4;++X){
                const auto At=F::a2::addressFromLocalCm(Root->config(),origin,Mid+X*cell,Top-(Z+.5)*cell);
                if(!At||At->chunk.x!=Found->feature.owner.x||!J1Active.owns(At->chunk))return false;
                const auto I=Root->chunks().find(At->chunk);
                if(I==Root->chunks().end()||!I->second)return false;
                const auto M=I->second->at(At->x,At->z);
                const auto* Mat=Root->registry().find(M);if(!Mat||!Mat->solid)return false;
                Req.cells.push_back({*At,I->second->stamp(),M});
            }
            const auto Reply=Joint->submit(Req);
            UE_LOG(LogGP020C,Display,TEXT("GP060_BASIN_MUTATION_ADMISSION code=%d x=%.3f x0=%.3f x1=%.3f mid=%.3f"),
                int32(Reply.code),Pose.p.x,X0,X1,Mid);
            if(Reply.code!=pwg::j1::Code::Pending)return false;
            J1RequestId=Req.key.id;
            GP060BasinMutationBeforeZ=Pose.p.z;
            GP060BasinMutationBeforeKey=Ground.support;
            UE_LOG(LogGP020C,Display,TEXT("GP060_BASIN_MUTATION_REQUEST tx=1 count=%d support=%llu x=%.3f z=%.3f top=%.3f"),
                int32(Req.cells.size()),(unsigned long long)Ground.support.id,Pose.p.x,Pose.p.z,Top);
            return true;
        }
        // Test removal only from actual support centered inside declared gap.
        if(!Ground.support.id||std::abs(Pose.p.x)+V->HX+1.>=double(J1RemovalHalf)*10.||std::abs(Pose.v.x)>3.)return false;
        pwg::j1::Request Req;Req.key=Active->bound->id.content.request;Req.key.id=J1RequestId+1;
        Req.authorityPlayer=uint64_t(V->PlayerId);Req.intentTick=Clock->tick();Req.baseTransaction=Root->transaction();
        for(int X=-1;X<=0;++X){
            pwg::field::Key K{X,0};auto It=Root->chunks().find(K);if(It==Root->chunks().end())return false;
            auto Ch=It->second;const uint16_t Begin=X<0?uint16_t(128-J1RemovalHalf):0,End=X<0?128:J1RemovalHalf;
            for(uint16_t Z=J1FloorBottom;Z<J1FloorBottom+J1FloorThickness;++Z)for(uint16_t I=Begin;I<End;++I){
                auto M=Ch->at(I,Z);auto* Mat=Root->registry().find(M);if(!Mat||!Mat->solid)return false;
                Req.cells.push_back({{K,I,Z},Ch->stamp(),M});
            }
        }
        std::optional<d32::terrain::FeatureBinding> AuditFeature;
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3J2SupportAudit"))){
            const auto I=std::find_if(Active->features.begin(),Active->features.end(),[&](const auto& F){return F.key==Ground.support;});
            if(I==Active->features.end())return false;
            const auto Resolved=Joint->support(I->feature,Active);
            const bool Valid=Resolved&&*Resolved==Ground.support&&Solver->bindingValid(Ground.support);
            UE_LOG(LogGP020C,Display,TEXT("J2_SUPPORT_BEFORE tx=%llu key=%llu resolved=%d"),(unsigned long long)Root->transaction(),(unsigned long long)Ground.support.id,int32(Valid));
            if(!Valid)return false;
            AuditFeature=*I;
        }
        auto Result=Joint->submit(Req);
        if(Result.code!=pwg::j1::Code::Pending)return false;
        if(AuditFeature){J2SupportLease=Active;J2SupportFeature=std::move(AuditFeature);J2SupportPawn=V->Key;}
        J1RequestId=Req.key.id;
        bJ2RejectNext=!bJ2RejectionUsed&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3J2RejectFirstRemoval"));
        return true;
    }
    bool RegisterObject32(d32::Key K,float HX,float HZ,d32::topology::Shape Shape,
                          uint64_t ShapeRevision,uint64_t LedgeCapabilities){
        using ShapeType=d32::topology::Shape;
        if(!Solver||!K.id||K.epoch!=Epoch||!Solver->bindingValid(K)||!ShapeRevision||
           !FMath::IsFinite(HX)||!FMath::IsFinite(HZ)||HX<=0||HZ<=0||
           (Shape!=ShapeType::Box&&Shape!=ShapeType::StaticBox&&Shape!=ShapeType::Circle&&Shape!=ShapeType::RidePlatform)||
           (Shape==ShapeType::Circle&&(HX!=HZ||LedgeCapabilities))||
           Objects.ContainsByPredicate([&](const FObject32& O){return O.Key==K;}))return false;
        const auto Half=d32::cm(d32::meters({HX,HZ}));
        FObject32 O{K,HX,HZ,Shape==ShapeType::Circle};
        O.Owner=pwg::field::traversal32::NativeObjectOwnerRecord{K,Shape,Half,ShapeRevision,LedgeCapabilities};
        Objects.Add(std::move(O));return true;
    }
    // Authority uses the actual spawn ledger, never a capability inferred
    // from a receipt's shape or an incomplete catalogue.
    template<class Binding>
    std::optional<pwg::field::traversal32::NativeMovingFrame> AuthorityCatchObstacles32(
        const pwg::field::traversal32::FieldFrame& Field,const d32::topology::Seed& Seed,
        d32::Key Pawn,pwg::traversal::FeatureCoverage Coverage,Binding&& IsBound)const{
        namespace F=pwg::field::traversal32;
        if(Seed.members.size()!=2||Seed.epoch!=Epoch||Objects.Num()>64)return {};
        std::vector<F::NativeObjectOwnerRecord> Records;Records.reserve(Objects.Num());
        for(const auto& O:Objects){
            if(!O.Owner||O.Owner->key!=O.Key)return {};
            Records.push_back(*O.Owner);
        }
        std::sort(Records.begin(),Records.end(),[](const auto& A,const auto& B){return A.key.id<B.key.id;});
        return NativeCatchObstacles32(Field,Seed,Pawn,Coverage,Records,std::forward<Binding>(IsBound));
    }
    bool SpawnBox(float X,float Z,float HX,float HZ,float Mass,uint64_t LedgeCapabilities,bool Lock=true){
        auto K=NewKey();if(!Solver->box(K,{X,Z},{HX,HZ},Mass,Lock,.25f))return false;
        // NewKey is non-reused within the domain epoch. This immutable
        // creation descriptor has revision 1; shape changes require a new key.
        return RegisterObject32(K,HX,HZ,Mass==0?d32::topology::Shape::StaticBox:d32::topology::Shape::Box,1,LedgeCapabilities);
    }
    bool DescribePawn(APlayerState* PS,FPawn32& V,d32::PawnAdmission& Admission){
        auto* Pn=PS?PS->GetPawn():nullptr;auto* M=Pn?Pn->FindComponentByClass<UMoverComponent>():nullptr;auto* C=Pn?Pn->FindComponentByClass<UCapsuleComponent>():nullptr;
        const auto* SandboxPS=Cast<APWGv3SandboxPlayerState>(PS);
        if(!Pn||!M||!C||!SandboxPS||SandboxPS->PawnEpoch<=0||SandboxPS->ConnectionId.IsEmpty()||!Pn->HasAuthority()||!Pn->GetController()||M->IsBackendAsync()||C->IsSimulatingPhysics()||FMath::Abs(Pn->GetActorLocation().Y)>.1||!C->GetUpVector().Equals(FVector::UpVector,.001)||!PWGv3PhysicsRuntime::IsInstalled(*M))return false;
        const auto Mode=M->GetMovementModeName();if(Mode!=TEXT("Walking")&&Mode!=TEXT("Falling")&&Mode!=TEXT("Sliding"))return false;
        const auto* Native=M->GetSyncState().SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        if(!Native||Native->GetLocation_WorldSpace().ContainsNaN()||Native->GetVelocity_WorldSpace().ContainsNaN()||
            !Native->GetLocation_WorldSpace().Equals(C->GetComponentLocation(),.1)||!Native->GetVelocity_WorldSpace().Equals(M->GetVelocity(),.1)||FMath::Abs(Native->GetVelocity_WorldSpace().Y)>.1){
            UE_LOG(LogGP020C,Warning,TEXT("GP020D32_ACTIVATION_DENIED native_pose_or_identity pawn=%s epoch=%d sync_z=%.6f root_z=%.6f"),*GetNameSafe(Pn),SandboxPS->PawnEpoch,Native?Native->GetLocation_WorldSpace().Z:0.,C->GetComponentLocation().Z);return false;
        }
        V.Pawn=Pn;V.PlayerState=PS;V.Controller=Pn->GetController();V.bLocal=Pn->IsLocallyControlled();V.PlayerId=PS->GetPlayerId();V.PawnEpoch=SandboxPS->PawnEpoch;
        if(bJ3){
            auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
            if(!PC)return false;
            V.NativeIdentity=PWGv3J3UE::ObserveNativePossession(*PC);
            if(!J3NativeMatches(V))return false;
        }
        V.HX=C->GetScaledCapsuleRadius();V.HZ=C->GetScaledCapsuleHalfHeight();V.Key={Epoch,(Joint?Solver->highWater():NextId)+1};V.Input.pawn=V.LastApplied.pawn=V.Key;
        Admission={V.Key,Plane32(C->GetComponentLocation()),Plane32(Native->GetVelocity_WorldSpace()),V.HX,V.HZ,80};
        return true;
    }
    bool Init(APWGv3DynamicPlayground& Owner,const APWGv3SandboxGameState& GS,int32 FirstNative){
        if(R3Spec){
            if(!R3Map||!FixtureEpochMatches(GS)||FirstNative!=R3Map->nativeBase()||
               Epoch!=R3Map->domain().epoch||!bR3StagePrepared||!R3RecoveredRoot)return false;
        }else Epoch=uint64_t(GS.ReadyEpoch)+1;
        // A distinct independently agreed NP11 owns the MP step state.
        const bool bStepMP=PWGv3ContinuousStep::NetworkRequested();
        const bool bContinuous=PWGv3ContinuousStep::StandaloneRequested()||bStepMP;
        if(bContinuous&&(bAttached||!Joint||F5||R3Spec||R4RestoreHead||
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32NativePendulum"))||
           (bStepMP?(!bJ3||Owner.GetNetMode()!=NM_ListenServer):
                    (bJ3||Owner.GetNetMode()!=NM_Standalone))))return false;
        // Only the admitted 10-owner Developer/no-save scene needs more
        // physical records (2512 exact contours plus its local pawn).
        // Keep legacy/gameplay/prediction wire and the history caps intact.
        const auto Records=J1Active.isGuidedBasinLocal()?d32::World::RecordProfile::GuidedBasinStandalone:
            d32::World::RecordProfile::Existing;
        Solver=MakeUnique<d32::World>(Epoch,4,16*1024*1024,121,bContinuous,Records);
        if(Joint){
            if((R4RestoreHead?!bR4StagePrepared:(R3Spec?!bR3StagePrepared:!Joint->initialReady()))||GS.bPersistenceEnabled||
               (bJ3?(Owner.GetNetMode()!=NM_ListenServer||GS.PlayerArray.Num()!=2):(Owner.GetNetMode()!=NM_Standalone||GS.PlayerArray.Num()!=1)))return false;
            // No legacy segments, startup ball, boxes or duplicate floor.
        }else{
            const auto G=PrimitiveGeometry32(GS);
            if(!G||!ObservePrimitiveBoxes32(GS,*G))return false;
            PrimitiveGeometry=*G;
            for(const auto& S:G->segments){auto K=NewKey();if(K.id!=S.id||!Solver->segment(K,S.a,S.b))return false;Terrain.push_back(K);}
            for(const auto& B:G->boxes){auto K=NewKey();if(K.id!=B.id||!Solver->box(K,B.center,B.half,0,true,.7f))return false;Terrain.push_back(K);}
            // Legacy sandbox props are obstacles, not implicitly authored grips.
            if(!SpawnBox(-680,100,45,100,35,0)||!SpawnBox(-430,100,45,100,100,0)||!SpawnBox(-1555,100,45,100,100,0))return false;
            auto K=NewKey();if(!Solver->circle(K,{-1450,45},45,120)||!Solver->initialMotion(K,{500,0}))return false;
            if(!RegisterObject32(K,45,45,d32::topology::Shape::Circle,1,0))return false;
        }
        TArray<APlayerState*> Players;for(const auto& PS:GS.PlayerArray)if(PS)Players.Add(PS.Get());
        Players.Sort([](const APlayerState& L,const APlayerState& R){return L.GetPlayerId()<R.GetPlayerId();});
        std::vector<d32::Key> Keys;
        for(auto* PS:Players){
            FPawn32 V;d32::PawnAdmission Admission;
            if(!DescribePawn(PS,V,Admission)||std::hypot(Admission.velocity.x,Admission.velocity.z)>3||
               Pawns.ContainsByPredicate([&](const FPawn32& X){return X.PlayerId==V.PlayerId;}))return false;
            if(!Solver->capsule(V.Key,Admission.position,V.HX,V.HZ,Admission.mass)||!Solver->setPawn(V.Key)||!Solver->initialMotion(V.Key,Admission.velocity))return false;
            if(Joint){
                const double Top=double(J1FloorBottom+J1FloorThickness)*10./J1Scale;
                if(double(J1RemovalHalf)*10./J1Scale<=V.HX+1.||Admission.position.z-V.HZ<Top||Admission.position.z-V.HZ>Top+100||
                   std::abs(Admission.position.x)+V.HX>=1280)return false; // actual spawn must fit declared floor
                if(const auto Content=Joint->initialContent();Content&&Content->unboundPreview&&
                   pwg::gp060::isGeneratedWitnessHash(Content->unboundPreview->config().generatorHash)){
                    namespace F=pwg::field;namespace T=pwg::traversal;
                    const auto& Root=Content->unboundPreview;const auto& O=Content->id.origin;
                    const F::a1::Origin LocalOrigin{{O.chunk.x,O.chunk.z},O.revision,O.radius};
                    const T::View View{{Root->config().world,Epoch,uint64_t(V.PlayerId),uint64_t(V.PawnEpoch)},
                        Root->tick(),1,Content->id.job,true};
                    std::vector<T::FieldOwnerBinding> Bindings;
                    for(const auto Key:J1Active.owners()){
                        const auto Shape=Root->derived(Key);
                        if(!Shape)return false;
                        Bindings.push_back({Key,Bindings.size()+1,Shape->owner.revision,Content->id.job,0});
                    }
                    const T::Vec2 Start{Admission.position.x,Admission.position.z};
                    const auto Attest=[&](const auto& R,const auto& Origin,const auto& Seen){
                        return R==Root&&Origin.chunk==LocalOrigin.chunk&&Origin.revision==LocalOrigin.revision&&
                            Seen.receipt==View.receipt&&Seen.tick==View.tick?T::Availability::Valid:T::Availability::Invalid;
                    };
                    const auto Hash=Root->config().generatorHash;
                    const bool bGuidedSurfaceOnlyAtSpawn=Hash==pwg::gp060::GuidedWorldHash&&
                        LocalOrigin.chunk.x==0&&LocalOrigin.chunk.z==0&&Start.x-160.>=-1280.&&Start.x+160.<0.&&
                        std::none_of(Bindings.begin(),Bindings.end(),[](const auto& B){return B.key.x==-1&&B.key.z==-1;});
                    // Advertise only owned chunks. The capsule clearance
                    // and its sweep still test their entire bounds, including
                    // across the seam; no admission through unowned space.
                    const double QueryBottom=Hash==pwg::gp060::FreshWideGeneratorHash?0.:
                        bGuidedSurfaceOnlyAtSpawn?std::max(0.,Start.z-240.):Start.z-240.;
                    const auto Geometry=T::FieldTraversalView::build(Root,View,LocalOrigin,Epoch,std::move(Bindings),
                        {{Start.x-160.,QueryBottom},{Start.x+160.,Start.z+160.}},Attest,
                        [](const F::Material&){return uint64_t(0);},64,16384,1048576);
                    const T::CapsuleProfile Body{1,V.HX,V.HZ,0.};
                    const auto Spawn=Geometry?pwg::gp060::findStandingSpawn(View,Body,*Geometry,Start,140.):std::nullopt;
                    const auto Sweep=Spawn?T::sweepCapsulePath(View,Body,{{Start,0.},{Spawn->capsuleCenter,0.}},*Geometry).evidence.status:T::Availability::Unavailable;
                    if(!Spawn||std::abs(Spawn->capsuleCenter.x-Start.x)>1.||Spawn->capsuleCenter.z>Start.z||Sweep!=T::Availability::Valid){
                        UE_LOG(LogGP020C,Warning,TEXT("GP060_STANDING_REJECTED geometry=%d candidate=%d start_x=%.2f start_z=%.2f candidate_x=%.2f candidate_z=%.2f sweep=%d"),
                            int32(bool(Geometry)),int32(bool(Spawn)),Start.x,Start.z,Spawn?Spawn->capsuleCenter.x:0.,Spawn?Spawn->capsuleCenter.z:0.,int32(Sweep));
                        return false;
                    }
                    UE_LOG(LogGP020C,Display,TEXT("GP060_STANDING_SUPPORT floor=%.3f spawn_x=%.3f headroom_verified=1"),
                        Spawn->floor.a.z,Start.x);
                }
                UE_LOG(LogGP020C,Display,TEXT("J1_ACTUAL_ADMISSION radius_cm=%.3f half_cm=%.3f x=%.3f z=%.3f floor_top_cm=%.3f"),V.HX,V.HZ,Admission.position.x,Admission.position.z,Top);
            }else ++NextId;
            if(bF5ColdResume||R3Spec||R4RestoreHead){
                // Fresh spawn on intact terrain, not a restored player save.
                if(std::abs(Admission.position.x)<=double(J1RemovalHalf)*10./J1Scale+V.HX+1.)return false;
                F5ColdSpawnPositions.Add(Vector32(Admission.position));
            }
            Pawns.Add(V);Keys.push_back(V.Key);
        }
        // The narrow authored NP10 body scope uses the real existing spawn
        // owner. Derive the client contract independently from the same
        // authored scope, never from a received body/owner list.
        if(SelectedTraversalReceipt32()==d32::wire::TraversalReceipt::Version2Owners){
            namespace C=d32::terrain::j3;
            const auto Content=Joint?Joint->initialContent():nullptr;
            if(!Content||!bJ3||bAttached||(F5&&(!F5->ProductMode()||F5Cold||bF5ColdResume))||J1Active.isLegacy()||!PWGv3Visual::ShowcaseScope()||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))||
               J1FloorBottom!=2*J1Scale||J1FloorThickness!=J1Scale||J1RemovalHalf!=12*J1Scale||
               !Objects.IsEmpty())return false;
            const bool AuthoredPOI=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040AuthoredPOI"));
            const bool AuthoredBeam=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040AuthoredBeam"));
            const bool AuthoredPlatform=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040MovingPlatform"));
            const bool VaultFixture=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault12NP10Fixture"));
            const bool ExtendedRunFixture=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VaultRunNP10Fixture"));
            if((AuthoredPlatform&&(AuthoredPOI||AuthoredBeam||VaultFixture||ExtendedRunFixture))||(AuthoredPOI&&AuthoredBeam)||(VaultFixture&&ExtendedRunFixture)||((VaultFixture||ExtendedRunFixture)&&(AuthoredPOI||AuthoredBeam||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VaultRun"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture")))))return false;
            auto Contract=AuthoredPlatform?C::authoredMovingPlatformAdmission32(Content->id.request.world,Epoch,J3Roster()):AuthoredBeam?
                pwg::field::traversal32::authored::AuthoredBeamContract(Content->id.request.world,Epoch,J3Roster(),&BeamLane,FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BeamWalkOn"))):
                AuthoredPOI?pwg::field::traversal32::authored::AuthoredCrateContract(Content->id.request.world,Epoch,J3Roster()):
                C::authoredNativeBodyAdmission32(Content->id.request.world,Epoch,J3Roster(),VaultFixture,ExtendedRunFixture);
            if(!Contract){UE_LOG(LogGP020C,Error,TEXT("GP040_POI_INIT_DENY contract"));return false;}
            // Validate every independent descriptor before allocating any
            // native object. Keep the existing sole spawn/registry owner.
            for(const auto& Entry:Contract->objects){
                const auto& Body=Entry.body;
                const bool ExactShape=AuthoredPlatform?(Body.shape==d32::topology::Shape::RidePlatform&&Body.lock&&Body.mass==0&&Entry.owner.ledgeCapabilities==0):AuthoredBeam?
                    (Body.shape==d32::topology::Shape::StaticBox&&Body.lock&&Body.mass==0&&Entry.owner.ledgeCapabilities==0):
                    (Body.shape==d32::topology::Shape::Box&&!Body.lock&&Body.mass>0);
                if(!ExactShape||Body.friction!=.25f){
                    UE_LOG(LogGP020C,Error,TEXT("GP040_POI_INIT_DENY descriptor key=%llu"),(unsigned long long)Body.key.id);return false;
                }
                for(const auto& V:Pawns){const auto Pos=Solver->pose(V.Key).p;
                    if(std::abs(Pos.x-Body.pose.p.x)<V.HX+Body.half.x&&
                       std::abs(Pos.z-Body.pose.p.z)<V.HZ+Body.half.z){
                        UE_LOG(LogGP020C,Error,TEXT("GP040_POI_INIT_DENY overlap key=%llu pawn=%llu pos=(%.6f,%.6f)"),
                            (unsigned long long)Body.key.id,(unsigned long long)V.Key.id,Pos.x,Pos.z);return false;
                    }
                }
            }
            for(const auto& Entry:Contract->objects){
                const auto& Body=Entry.body;
                const auto Next=NewKey();
                if(Next!=Entry.owner.key){
                    UE_LOG(LogGP020C,Error,TEXT("GP040_POI_INIT_DENY key expected=%llu actual=%llu"),(unsigned long long)Entry.owner.key.id,(unsigned long long)Next.id);return false;
                }
                if(!(AuthoredPlatform?(Solver->movingPlatform(Next,Body.pose.p,Body.pose.v)&&RegisterObject32(Next,Body.half.x,Body.half.z,Body.shape,1,0)):SpawnBox(Body.pose.p.x,Body.pose.p.z,Body.half.x,Body.half.z,Body.mass,Entry.owner.ledgeCapabilities,Body.lock))){
                    UE_LOG(LogGP020C,Error,TEXT("GP040_POI_INIT_DENY spawn key=%llu"),(unsigned long long)Next.id);return false;
                }
                if(!Objects.Last().Owner||!(*Objects.Last().Owner==Entry.owner)){
                    const auto Actual=Objects.Last().Owner;
                    UE_LOG(LogGP020C,Error,TEXT("GP040_POI_INIT_DENY binding key=%llu expected=(%.9f,%.9f) actual=(%.9f,%.9f)"),
                        (unsigned long long)Next.id,Entry.owner.half.x,Entry.owner.half.z,Actual?Actual->half.x:0.,Actual?Actual->half.z:0.);return false;
                }
                if(AuthoredPOI)UE_LOG(LogGP020C,Display,TEXT("GP040_POI_INIT_BODY key=%llu half=(%.9f,%.9f) mass=%.6f"),
                    (unsigned long long)Next.id,Body.half.x,Body.half.z,Body.mass);
            }
            if(AuthoredPOI)UE_LOG(LogGP020C,Display,TEXT("GP040_AUTHORED_POI role=authority body=5 points=%d"),
                int32(Contract->poiFeatures.size()));
            NativeObjectContract=std::make_shared<const C::ObjectAdmission>(std::move(*Contract));
            UE_LOG(LogGP020C,Display,TEXT("GP040_NP10_NATIVE_OBJECTS role=authority epoch=%llu objects=%d"),
                (unsigned long long)Epoch,Objects.Num());
        }
        // Gate real native asset until approved bridge is present; never silently
        // substitute a derivative in a native acceptance run.
        bNativeRequested=FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32NativePendulum"));
        if(bNativeRequested&&(Joint||!PrepareNative(Owner)))return false;
        if(bAttached){
            d32::terrain::j3::AttachedFixtureSpec Spec;Spec.floorBottom=J1FloorBottom;Spec.floorThickness=J1FloorThickness;
            AttachedFixture=d32::terrain::j3::authoredAttachedFixture(Joint->initialContent(),Spec,J3Roster());
            if(!AttachedFixture||!d32::terrain::j3::stageAuthoredAttached(*Solver,*AttachedFixture,J3Roster()))return false;
            auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
            if(!Mesh)return false;
            HPresentation=std::make_unique<PWGv3Hybrid::FPresentation>();
            if(!HPresentation->Prepare(Owner,*Mesh,AttachedFixture->descriptor,20.f))return false;
        }
        Session=MakeUnique<d32::Session>(*Solver,Epoch,std::move(Keys));
        Clock=MakeUnique<d32::Coordinator>(*Session,Epoch,FirstNative);
        if(Joint){
            if(R4RestoreHead){
                if(Joint->installCompacted(*Clock)!=pwg::j1::Code::Ok)return false;
                UE_LOG(LogGP020C,Display,TEXT("GP050_R4_DORMANT_INSTALLED tx=%llu epoch=%llu"),
                    (unsigned long long)R4RestoreHead->tx,(unsigned long long)Epoch);
            }else if(R3Spec){
                if(Joint->installCheckpoint(*Clock)!=pwg::j1::Code::Ok)return false;
                UE_LOG(LogGP020C,Display,TEXT("GP050_R3_NATIVE_DORMANT_INSTALLED epoch=%llu tx=%llu native_base=%d"),
                    (unsigned long long)Epoch,(unsigned long long)R3Spec->head.tx,FirstNative);
            }else if(!Joint->attach(*Clock))return false;
        }
        if(bAttached&&(!AttachedFixture||!Joint->reserveAttached(AttachedFixture->unbound,J3Roster(),
               d32::wire::Profile::Attached,d32::wire::Profile::Attached)))return false;
        if(bJ3){
            if(Pawns.Num()!=2||Pawns[0].bLocal==Pawns[1].bLocal||
               !Cast<APWGv3SandboxController>(Pawns[0].Controller.Get())||!Cast<APWGv3SandboxController>(Pawns[1].Controller.Get()))return false;
            const auto roster=J3Roster();const int host=Pawns[0].bLocal?0:1;
            J3Members=std::make_unique<d32::terrain::j3::Membership>(roster[host],roster[1-host]);
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
            if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3DeveloperAdmission"))){
                auto* GM=Owner.GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
                DeveloperLogin=GM?GM->GetDeveloperInitialLogin():nullptr;
                if(!DeveloperLogin||!DeveloperLogin->AdoptInitial())return false;
            }
#endif
        }
        UE_LOG(LogGP020C,Display,TEXT("GP020D32_DOMAIN_ORIGIN epoch=%llu first_native=%d rate_num=60 rate_den=1"),(unsigned long long)Epoch,FirstNative);
        return true;
    }
    // Exact real pair, solver keys and observed native viewport. R4 is
    // terrain-only, with the original domain stamp; never publish an AP
    // install, gameplay grant or new mutation here.
    bool PumpR4Dormant(const APWGv3SandboxGameState& GS){
        if(!R4RestoreHead||!R4RecoveredBound||!F5||!Joint||!Clock||!Solver||
           !Joint->healthy()||!Clock->healthy()||Clock->tick()||Solver->tick()||
           !FixtureEpochMatches(GS)||GS.bPersistenceEnabled||!GS.bFixtureReady||
           !bJ3||bAttached||Pawns.Num()!=2||!J3Members||!J3KnownPlayers(GS)||
           J3Peer||F5AckTx||Joint->interactive()||Joint->bundle()||
           F5->readyForAdmission()!=bR4InstallConfirmed)return false;
        auto Bound=Joint->compactedDisplayedBound();
        if(!Bound)return !bR4InstallConfirmed;
        if(Bound!=R4RecoveredBound)return false;
        const auto* Keys=Joint->nativeCommittedKeys();
        if(!Keys||Keys->empty()||!std::all_of(Keys->begin(),Keys->end(),[&](auto K){return K.epoch==Epoch&&Solver->bindingValid(K);}))return false;
        for(const auto& P:Pawns){
            FPawn32 Now;d32::PawnAdmission A;
            if(!DescribePawn(P.PlayerState.Get(),Now,A)||Now.Pawn!=P.Pawn||
               Now.PlayerState!=P.PlayerState||Now.Controller!=P.Controller||Now.bLocal!=P.bLocal||
               Now.PlayerId!=P.PlayerId||Now.PawnEpoch!=P.PawnEpoch||
               !P.NativeIdentity||Now.NativeIdentity!=P.NativeIdentity||
               !FMath::IsNearlyEqual(Now.HX,P.HX,.01f)||!FMath::IsNearlyEqual(Now.HZ,P.HZ,.01f)||
               !Solver->bindingValid(P.Key))return false;
            const auto Pose=Solver->pose(P.Key);
            if(!Vector32(Pose.p).Equals(Vector32(A.position),.1)||
               !Vector32(Pose.v).Equals(Vector32(A.velocity),.1))return false;
        }
        if(!bR4InstallQueued){
            if(!F5->QueueCompactedInstall(*R4RestoreHead,Bound))return false;
            bR4InstallQueued=true;
            UE_LOG(LogGP020C,Display,TEXT("GP050_R4_HOST_DORMANT_WITNESS tx=%llu epoch=%llu colliders=%llu viewport=1 steps=0 gameplay=0"),
                (unsigned long long)R4RestoreHead->tx,(unsigned long long)Epoch,(unsigned long long)Keys->size());
        }
        return true;
    }
    // Existing native fixed pair stays dormant. Revalidate real engine
    // possession/shape and native identity on every transfer/ACK pump.
    APWGv3SandboxController* R3Remote(const APWGv3SandboxGameState& GS)const{
        if(!R3Spec||!R3Map||!R3RecoveredRoot||!R3ArchiveIdentity||!F5||!Joint||!Clock||!Solver||
           !Joint->healthy()||!Clock->healthy()||Clock->tick()||Solver->tick()||!bJ3||bAttached||
           !FixtureEpochMatches(GS)||GS.bPersistenceEnabled||!GS.bFixtureReady||!J3KnownPlayers(GS)||Pawns.Num()!=2||
           J3Peer||F5AckTx||F5->readyForAdmission()!=bR3InstallConfirmed||Joint->interactive()||Joint->bundle()||
           pwg::gp050::ExactIdentity(TCHAR_TO_UTF8(*GS.SessionId))!=R3Map->domain().session)return nullptr;
        APWGv3SandboxController* Remote=nullptr;
        for(const auto& V:Pawns){
            auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
            auto* PS=PC?PC->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
            if(!J3NativeMatches(V)||!PC||!PS||PS!=V.PlayerState.Get()||
               PS->PawnEpoch!=V.PawnEpoch||PS->GetPlayerId()!=V.PlayerId||PS->ConnectionId.IsEmpty()||
               PS->GetPawn()!=V.Pawn.Get()||PC->GetPawn()!=V.Pawn.Get()||
               PC->IsLocalController()!=V.bLocal||!Solver->bindingValid(V.Key))return nullptr;
            if(!V.bLocal){if(Remote)return nullptr;Remote=PC;}
        }
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(DeveloperLogin&&(!Remote||!DeveloperLogin->OwnsController(*Remote)||!DeveloperLogin->PairReady()||DeveloperLogin->Published()))return nullptr;
#endif
        return Remote;
    }
    bool PumpR3Pair(const APWGv3SandboxGameState& GS,int32 Next){
        if(!APWGv3DynamicPlayground::R3PairRequested())return true;
        auto* Remote=R3Remote(GS);if(!Remote||!R3Map){
            UE_LOG(LogGP020C,Error,TEXT("GP050_R3_PAIR_DENY reason=remote_or_map"));
            return false;
        }
        // Once the real AP presentation is reported, F5 owns an asynchronous
        // checkpoint-install job. checkpointDisplayedBound() intentionally
        // hides the lease until its exact worker confirmation is consumed.
        // Keep the existing dormant pair (no bundle, steps or input grant)
        // while PumpJoint polls that one job; an empty lease here is pending,
        // not an absent or changed checkpoint.
        if(bR3InstallQueued&&!bR3InstallConfirmed){
            if(!R3Peer||!R3Peer->IsPresented()||bR3HostWitness||
               Next>=R3Map->nativeBase()||F5->readyForAdmission()){
                UE_LOG(LogGP020C,Error,TEXT("GP050_R3_PAIR_DENY reason=pending_install_context native=%d base=%d"),Next,R3Map->nativeBase());
                return false;
            }
            return R3Peer->Pump(*Remote,GS);
        }
        auto Bound=Joint->checkpointDisplayedBound();
        if(!Bound)return !R3Peer&&Next<R3Map->nativeBase();
        if(Bound->finalRoot!=R3RecoveredRoot)return false;
        if(!R3Peer){
            if(Next>=R3Map->nativeBase()||bR3HostWitness)return false;
            FPWGv3J3R3Offer Offer;auto& A=Offer.Admission;
            if(!FGuid::Parse(GS.SessionId,Offer.Session))return false;
            Offer.FixtureEpoch=GS.ReadyEpoch;Offer.FieldEpoch=int32(R3Spec->fieldEpoch);Offer.ArchiveEpoch=int32(R3Spec->archivedEpoch);
            Offer.ArchiveTick=int64(R3Spec->archivedTick);Offer.Transaction=int64(R3Spec->head.tx);Offer.NativeBase=R3Map->nativeBase();
            A.World=int32(R3ArchiveIdentity->config.world);A.Epoch=int32(Epoch);A.Seed=GS.EffectiveSeed;
            A.Bottom=J1FloorBottom/J1Scale;A.Thickness=J1FloorThickness/J1Scale;A.Half=J1RemovalHalf/J1Scale;
            for(int32 I=0;I<2;++I){
                const auto& V=Pawns[I];auto& Member=I?A.Second:A.First;
                if(V.Key.id>uint64_t(MAX_int64))return false;
                Member.Player=V.PlayerId;Member.Generation=V.PawnEpoch;Member.Capsule=int64(V.Key.id);
                Member.Radius=V.HX;Member.Half=V.HZ;Member.Mass=80;
                if(!V.bLocal)A.Recipient=V.PlayerId;
            }
            if(!Offer.Valid())return false;
            R3Peer=PWGv3J3UE::FR3AuthorityTransfer::Begin(*Remote,Offer,GS,Bound,*R3ArchiveIdentity,*R3Spec,*R3Map);
            if(!R3Peer)return false;
        }
        if(!R3Peer->Pump(*Remote,GS))return false;
        if(APWGv3DynamicPlayground::R3PairLiveRequested()&&R3Peer->IsPresented()&&!bR3InstallQueued){
            if(!F5->QueueCheckpointInstall(R3Spec->head,Bound->finalRoot)){
                UE_LOG(LogGP020C,Error,TEXT("GP050_R3_PAIR_DENY reason=install_queue"));
                return false;
            }
            bR3InstallQueued=true;
            UE_LOG(LogGP020C,Display,TEXT("GP050_R3_F5_INSTALL_QUEUED tx=%llu native=%d"),(unsigned long long)R3Spec->head.tx,Next);
        }
        return true;
    }
    bool R3OfferReady(APWGv3SandboxController& PC,const APWGv3SandboxGameState& GS,const FPWGv3J3R3Offer& Offer){
        return R3Peer&&R3Remote(GS)==&PC&&R3Peer->Ready(PC,GS,Offer);
    }
    bool R3PartAck(APWGv3SandboxController& PC,const APWGv3SandboxGameState& GS,int64 Serial,uint16 Index){
        return R3Peer&&R3Remote(GS)==&PC&&R3Peer->Ack(PC,GS,Serial,Index);
    }
    bool R3Presented(APWGv3SandboxController& PC,const APWGv3SandboxGameState& GS,const FPWGv3J3R3Offer& Offer){
        return R3Peer&&R3Remote(GS)==&PC&&R3Peer->Presented(PC,GS,Offer);
    }
    // No domain frame has been consumed while the initial WAL is in flight.
    // Revalidate the exact originally described real pair and actual pose
    // at the reserved NP callback. Never adopt a different pawn or retime.
    // Actual fixed NP callback at the reserved anchor, real host pair
    // and real viewport, but NO local solver step or AP install claim.
    bool R3DormantContext(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        if(!R3Spec||!R3Map||!R3RecoveredRoot||!F5||!Joint||!Clock||!Session||!Solver||
           bR3HostWitness||!Clock->healthy()||!Joint->healthy()||Clock->tick()||Solver->tick()||
           !FixtureEpochMatches(GS)||GS.bPersistenceEnabled||!GS.bFixtureReady||!bJ3||bAttached||
           Pawns.Num()!=2||!J3Members||!J3KnownPlayers(GS)||J3Peer||F5AckTx||
           pwg::gp050::ExactIdentity(TCHAR_TO_UTF8(*GS.SessionId))!=R3Map->domain().session||
           R3Map->localCompleted(R3Map->domain(),Clock->tick(),NativeFrame)!=std::optional<uint64_t>(R3Map->domainBase())||
           Clock->nextNative()!=NativeFrame||Joint->checkpointDisplayedRoot()!=R3RecoveredRoot||
           Joint->interactive()||Joint->bundle()||
           F5->readyForAdmission()!=APWGv3DynamicPlayground::R3PairLiveRequested()||
           (APWGv3DynamicPlayground::R3PairLiveRequested()&&(!bR3InstallConfirmed||!F5->recoveredHead(R3RecoveredBound)))||
           F5->Metrics().flushes||F5->Metrics().renames)return false;
        const auto* Keys=Joint->nativeCommittedKeys();
        if(!Keys||Keys->empty()||!std::all_of(Keys->begin(),Keys->end(),[&](auto K){return K.epoch==Epoch&&Solver->bindingValid(K);}))return false;
        for(const auto& P:Pawns){
            FPawn32 Now;d32::PawnAdmission A;
            if(!DescribePawn(P.PlayerState.Get(),Now,A)||Now.Pawn!=P.Pawn||
               Now.PlayerState!=P.PlayerState||Now.Controller!=P.Controller||Now.bLocal!=P.bLocal||
               Now.PlayerId!=P.PlayerId||Now.PawnEpoch!=P.PawnEpoch||
               !P.NativeIdentity||Now.NativeIdentity!=P.NativeIdentity||
               !FMath::IsNearlyEqual(Now.HX,P.HX,.01f)||!FMath::IsNearlyEqual(Now.HZ,P.HZ,.01f)||
               !Solver->bindingValid(P.Key))return false;
            const auto Pose=Solver->pose(P.Key);
            if(!Vector32(Pose.p).Equals(Vector32(A.position),.1)||
               !Vector32(Pose.v).Equals(Vector32(A.velocity),.1))return false;
        }
        if(APWGv3DynamicPlayground::R3PairRequested()&&(!R3Peer||!R3Peer->IsPresented()||!R3Remote(GS)))return false;
        bR3HostWitness=true;
        if(R3Peer)UE_LOG(LogGP020C,Display,TEXT("GP050_R3_PAIR_DORMANT_WITNESS tx=%llu native=%d fresh_epoch=%llu ap_report=1 steps=0 gameplay=0"),
            (unsigned long long)R3Spec->head.tx,NativeFrame,(unsigned long long)Epoch);
        UE_LOG(LogGP020C,Display,TEXT("GP050_R3_HOST_DORMANT_WITNESS tx=%llu archived_tick=%llu domain_base=%llu native=%d fresh_epoch=%llu roster=2 colliders=%llu viewport=1 steps=0 ap_install=0 gameplay=0"),
            (unsigned long long)R3Spec->head.tx,(unsigned long long)R3Spec->archivedTick,(unsigned long long)R3Map->domainBase(),
            NativeFrame,(unsigned long long)Epoch,(unsigned long long)Keys->size());
        return true;
    }
    // Actual fresh-domain neutral bootstrap. Only TickD32Domain may
    // release this checkpoint after exact dormant viewport/roster evidence.
    bool BeginR3Neutral(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        if(!APWGv3DynamicPlayground::R3PairLiveRequested()||!bR3HostWitness||bR3NeutralStarted||
           !bR3InstallConfirmed||!R3Map||!R3Peer||!R3Peer->IsPresented()||!R3Remote(GS)||
           !Joint->releaseCheckpointNeutral(R3Map->domain(),R3RecoveredBound,NativeFrame))return false;
        bR3NeutralStarted=true;R3LiveDeadline=FPlatformTime::Seconds()+15.;return true;
    }
    APWGv3SandboxController* R3LiveRemote(const APWGv3SandboxGameState& GS)const{
        if(!R3Spec||!R3Map||!R3Peer||!bR3NeutralStarted||!F5||!Clock||!Joint||
           !Clock->healthy()||!Joint->healthy()||!FixtureEpochMatches(GS)||
           !GS.bFixtureReady||GS.bPersistenceEnabled||!J3KnownPlayers(GS)||Pawns.Num()!=2||
           !F5->recoveredHead(R3RecoveredBound)||F5->ReceiptForPublished(R3RecoveredBound)!=R3Spec->head||
           pwg::gp050::ExactIdentity(TCHAR_TO_UTF8(*GS.SessionId))!=R3Map->domain().session)return nullptr;
        APWGv3SandboxController* Remote=nullptr;
        for(const auto& V:Pawns){
            auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
            if(!PC||!J3NativeMatches(V)||!Solver->bindingValid(V.Key))return nullptr;
            if(!V.bLocal){if(Remote)return nullptr;Remote=PC;}
        }
        return Remote&&R3Peer->Matches(*Remote,GS)?Remote:nullptr;
    }
    bool R3Aligned(const APWGv3SandboxGameState& GS,APWGv3SandboxController& PC,const FPWGv3J3R3Offer& Offer,
                   const FPWGv3J3PreparedPairTag& Authority,const FPWGv3J3PreparedPairTag& Output){
        if(R3LiveRemote(GS)!=&PC||!bR3PermitSent||bR3ActivatedSent||!Joint->checkpointPairPending()||
           !(R3Peer->GetOffer()==Offer)||!Authority.Valid()||!Output.Valid()||
           Authority.Serial!=Offer.Serial||Output.Serial!=Offer.Serial||Authority.Frame>=MAX_int32||
           Output.Frame!=Authority.Frame+1||FPlatformTime::Seconds()>=R3LiveDeadline)return false;
        if(R3AlignedAuthority)return *R3AlignedAuthority==Authority&&R3AlignedOutput&&*R3AlignedOutput==Output;
        const auto It=std::find_if(R3Emissions.begin(),R3Emissions.end(),[&](const auto& E){return E.Tag==Authority;});
        if(It==R3Emissions.end()||It->Packet.seed.ownPlayer!=uint64_t(Offer.Admission.Recipient))return false;
        R3AlignedAuthority=Authority;R3AlignedOutput=Output;return true;
    }
    // Final host transition is at the next actual common native callback,
    // never from the client RPC. The retained authority packet is ours.
    bool FinishR3Pair(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        if(!R3AlignedAuthority)return true;
        auto* Remote=R3LiveRemote(GS);
        if(!Remote||!R3AlignedOutput||J3Peer||!Joint->checkpointPairPending()||
           NativeFrame!=Clock->nextNative()||FPlatformTime::Seconds()>=R3LiveDeadline)return false;
        const auto It=std::find_if(R3Emissions.begin(),R3Emissions.end(),[&](const auto& E){return E.Tag==*R3AlignedAuthority;});
        const auto Completed=R3Peer->Completed();
        if(It==R3Emissions.end()||!Completed||!R3ArchiveIdentity)return false;
        namespace F=pwg::field;namespace M=d32::terrain::j3::gp050profile;
        auto Identity=*R3ArchiveIdentity;Identity.domainEpoch=Epoch;
        const auto Product=M::make(Identity,9,F::a2::f5::format(Identity));
        if(!Product)return false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(DeveloperLogin&&!DeveloperLogin->MatchesProfile(*Product))return false;
#endif
        const auto& A=R3Peer->GetOffer().Admission;
        auto Candidate=std::make_unique<PWGv3J3UE::FAuthorityPeer>(*Remote,A,d32::wire::Profile::Legacy,
            std::nullopt,J1Active,d32::wire::TraversalReceipt::Version1,nullptr,Product);
        if(!Candidate->AdoptR3Checkpoint(*Remote,*Completed,Completed->pin(),R3RecoveredBound)||
           !Joint->completeCheckpointPair(R3Map->domain(),R3RecoveredBound,It->Packet,J3Roster(),d32::wire::TraversalReceipt::Version1))return false;
        J3Peer=std::move(Candidate);F5AckTx=R3Spec->head.tx;
        UE_LOG(LogGP020C,Display,TEXT("GP050_R3_PAIR_NATIVE_COMMITTED native=%d authority_frame=%d tx=%llu"),NativeFrame,R3AlignedAuthority->Frame,(unsigned long long)F5AckTx);
        return true;
    }
    bool PumpR3Live(const APWGv3SandboxGameState& GS){
        auto* Remote=R3LiveRemote(GS);
        if(!Remote||FPlatformTime::Seconds()>=R3LiveDeadline||!Clock->tick()||
           F5->Metrics().flushes||F5->Metrics().renames)return false;
        if(!bR3PermitSent){
            if(!Joint->checkpointPairPending()||J3Peer)return false;
            bR3PermitSent=true;Remote->ClientJ3R3PermitNeutral(R3Peer->GetOffer());
            UE_LOG(LogGP020C,Display,TEXT("GP050_R3_NEUTRAL_PERMIT_SENT tx=%llu frame=%llu"),(unsigned long long)R3Spec->head.tx,(unsigned long long)Clock->tick());
            return true;
        }
        if(Joint->checkpointPairPending())return !J3Peer;
        if(!J3Peer||!R3AlignedAuthority||!R3AlignedOutput||!Joint->interactive()||
           !J3Peer->Installed(R3Spec->head.tx))return false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(DeveloperLogin&&!DeveloperLogin->Published()&&!DeveloperLogin->PublishInitial())return false;
#endif
        bR3ActivatedSent=true;
        Remote->ClientJ3R3Activated(R3Peer->GetOffer(),*R3AlignedAuthority,*R3AlignedOutput);
        R3Emissions.clear();
        UE_LOG(LogGP020C,Display,TEXT("GP050_R3_PAIR_ACTIVE epoch=%llu tx=%llu native=%lld"),(unsigned long long)Epoch,(unsigned long long)F5AckTx,(long long)Clock->nextNative()-1);
        return true;
    }
    bool F5FreshContext(const APWGv3SandboxGameState& GS){
        if(!F5||!Joint||!Clock||!Session||!Solver||!Clock->healthy()||!Joint->healthy()||
           Session->tick()!=0||!bJ3||bAttached||!PendingRetire.empty()||Pawns.Num()!=2||
           GS.bPersistenceEnabled||!GS.bFixtureReady||GS.ReadyEpoch<0||uint64_t(GS.ReadyEpoch)+1!=Epoch||
           !J3Members||!J3KnownPlayers(GS)||F5->replaying())return false;
        for(const auto& P:Pawns){
            FPawn32 Now;d32::PawnAdmission A;
            if(!DescribePawn(P.PlayerState.Get(),Now,A)||Now.Pawn!=P.Pawn||
               Now.PlayerState!=P.PlayerState||Now.Controller!=P.Controller||Now.bLocal!=P.bLocal||
               Now.PlayerId!=P.PlayerId||Now.PawnEpoch!=P.PawnEpoch||
               !P.NativeIdentity||Now.NativeIdentity!=P.NativeIdentity||
               !FMath::IsNearlyEqual(Now.HX,P.HX,.01f)||!FMath::IsNearlyEqual(Now.HZ,P.HZ,.01f)||
               !Solver->bindingValid(P.Key))return false;
            const auto Pose=Solver->pose(P.Key);
            if(!Vector32(Pose.p).Equals(Vector32(A.position),.1)||
               !Vector32(Pose.v).Equals(Vector32(A.velocity),.1))return false;
        }
        return true;
    }
    // Real fresh fixed pair, immutable archived clock. No rebase or synthetic NP output.
    bool F5RecoveredContext(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        using namespace d32::terrain::f5recovered;
        if(!bF5ColdResume||!bF5ColdComplete||bF5ColdLive||!F5Cold||!F5||!Joint||!Clock||!Session||!Solver||
           !Clock->healthy()||!Joint->healthy()||!Joint->interactive()||Joint->busy()||F5->replaying()||
           F5->publicationPending()||!bJ3||bAttached||!PendingRetire.empty()||Pawns.Num()!=2||
           F5ColdSpawnPositions.Num()!=2||GS.bPersistenceEnabled||!GS.bFixtureReady||GS.ReadyEpoch<0||
           uint64_t(GS.ReadyEpoch)+1!=Epoch||!J3Members||!J3KnownPlayers(GS)||J3Peer||F5AckTx||
           !J3RemovalGate||J3RemovalGate->requestHighWater()!=std::optional<uint64_t>(F5ColdHighWater)||
           Clock->tick()!=F5ColdHeadTick||Clock->origin()!=int64_t(F5Cold->first)||
           Clock->nextNative()!=NativeFrame||decision(NativeFrame,F5Cold->first,F5ColdHeadTick,true)!=Decision::Release)return false;
        const auto B=Joint->bundle();
        const auto Receipt=B?F5->ReceiptForPublished(B->bound):std::nullopt;
        if(!B||!Receipt||*Receipt!=F5Cold->head||F5->Metrics().flushes||F5->Metrics().renames)return false;
        const auto& Used=Clock->lastUsed();
        if(Used.size()!=2||!std::all_of(Used.begin(),Used.end(),[](const auto& U){return U.missing&&!U.input.active&&U.input.targetX==0&&U.input.jump==0;}))return false;
        for(int32 I=0;I<Pawns.Num();++I){
            const auto& P=Pawns[I];FPawn32 Now;d32::PawnAdmission A;
            if(!DescribePawn(P.PlayerState.Get(),Now,A)||Now.Pawn!=P.Pawn||
               Now.PlayerState!=P.PlayerState||Now.Controller!=P.Controller||Now.bLocal!=P.bLocal||
               Now.PlayerId!=P.PlayerId||Now.PawnEpoch!=P.PawnEpoch||!P.NativeIdentity||Now.NativeIdentity!=P.NativeIdentity||
               !FMath::IsNearlyEqual(Now.HX,P.HX,.01f)||!FMath::IsNearlyEqual(Now.HZ,P.HZ,.01f)||
               !Solver->bindingValid(P.Key)||!Vector32(A.position).Equals(F5ColdSpawnPositions[I],.1))return false;
            const auto Pose=Solver->pose(P.Key);const auto G=Solver->ground(P.Key);
            const auto Feature=std::find_if(B->features.begin(),B->features.end(),[&](const auto& F){return F.key==G.support;});
            const bool Supported=Feature!=B->features.end()&&Joint->support(Feature->feature,B)==std::optional<d32::Key>(G.support)&&Solver->bindingValid(G.support);
            if(!settledSpawn(A.position.x,A.position.z,A.velocity.x,A.velocity.z,Pose.p.x,Pose.p.z,Pose.v.x,Pose.v.z,
                P.HZ,double(J1FloorBottom+J1FloorThickness)*10./J1Scale,Supported,G.nz)){
                UE_LOG(LogGP020C,Error,TEXT("GP031_F5_RESUME_POSE_DENIED player=%d actual=%s solver=%s support=%d nz=%.3f"),P.PlayerId,*Vector32(A.position).ToString(),*Vector32(Pose.p).ToString(),int32(Supported),G.nz);
                return false;
            }
        }
        Terrain=B->keys;
        return true;
    }
    bool AbortAttachedLogout(const TCHAR* Why){
        AttachedLogout.reset();
        if(J3Peer){J3Peer->Close();J3Peer.reset();}
        if(J3Members)J3Members->close();
        if(HPresentation)HPresentation->Shutdown();
        if(Joint)Joint->stop();
        UE_LOG(LogGP020C,Error,TEXT("J3H_LOGOUT_DENY reason=%s epoch=%llu"),Why,(unsigned long long)Epoch);
        return false;
    }
    const FPawn32* AttachedHost()const{
        const auto* Host=Pawns.FindByPredicate([](const FPawn32& X){return X.bLocal;});
        return Host&&J3Members&&J3NativeMatches(*Host)&&
            J3Members->isHost(uint64_t(Host->PlayerId),uint64_t(Host->PawnEpoch),Host->Key)?Host:nullptr;
    }
    // Called outside the Logout stack. Zero network connections, exactly the
    // original native host, and no other controller/state are admissible.
    bool AttachedHostAlone(const APWGv3SandboxGameState& GS)const{
        auto* W=GS.GetWorld();const auto* Net=W?W->GetNetDriver():nullptr;
        const auto* Host=AttachedHost();
        if(!IsInGameThread()||!W||GS.GetNetMode()!=NM_ListenServer||!GS.HasAuthority()||
           !GS.bFixtureReady||uint64_t(GS.ReadyEpoch)+1!=Epoch||!Net||Net->ServerConnection||!Net->ClientConnections.IsEmpty()||
           !Host||GS.PlayerArray.Num()!=1||GS.PlayerArray[0].Get()!=Host->PlayerState.Get()||J3Peer)return false;
        int32 Controllers=0;
        for(FConstPlayerControllerIterator It=W->GetPlayerControllerIterator();It;++It){
            if(It->Get()!=Host->Controller.Get())return false;
            ++Controllers;
        }
        return Controllers==1;
    }
    bool CaptureAttachedLogout(AController* Exiting,const FPawn32& Remote){
        using Phase=d32::terrain::j3::MembershipPhase;
        if(!IsInGameThread()||AttachedLogout||FrozenResetSeeds.IsSet()||!bJ3||!J3Members||J3Members->phase()!=Phase::Pair||Pawns.Num()!=2||
           !PendingRetire.empty()||Remote.bLocal||!Remote.NativeIdentity||!Clock||!Clock->healthy()||!Session||!Solver||
           !Joint||!Joint->healthy()||!Joint->interactive()||Joint->busy()||!Clock->attachedOccupied()||Clock->attachedPending()||
           Clock->admissionPending()||!HSeedPublished||!J3Peer||!J3Members->isRemote(uint64_t(Remote.PlayerId),uint64_t(Remote.PawnEpoch),Remote.Key))return false;
        const auto* Host=AttachedHost();auto* PC=Cast<APWGv3SandboxController>(Exiting);
        auto* W=PC?PC->GetWorld():nullptr;auto* Net=W?W->GetNetDriver():nullptr;
        auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
        auto* PS=PC?PC->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
        auto* Conn=Cast<UNetConnection>(Remote.NativeIdentity->connection.Object.Get());
        auto Bundle=Joint->bundle();
        // UE 5.8.1 removes the connection before destroying its owning PC,
        // then clears PC->Player/NetConnection before broadcasting Logout.
        // The actual captured channel must still be closing and own this PC.
        if(!Host||!Host->NativeIdentity||!PC||!PC->HasAuthority()||PC->GetLocalPlayer()||!PS||PS!=Remote.PlayerState.Get()||
           PS->GetPlayerId()!=Remote.PlayerId||PS->PawnEpoch!=Remote.PawnEpoch||PS->ConnectionId.IsEmpty()||
           Remote.NativeIdentity->playerState!=PWGv3J3UE::FWeakNativeObject(PS)||
           !Net||Net->ServerConnection||!Net->ClientConnections.IsEmpty()||!Conn||Conn->GetDriver()!=Net||!Conn->IsClosingOrClosed()||
           Conn->OwningActor.Get()!=PC||!Conn->Children.IsEmpty()||(Conn->PlayerController&&Conn->PlayerController.Get()!=PC)||
           (PC->GetNetConnection()&&PC->GetNetConnection()!=Conn)||!GS||!GS->HasAuthority()||GS->GetNetMode()!=NM_ListenServer||
           !GS->bFixtureReady||uint64_t(GS->ReadyEpoch)+1!=Epoch||GS->PlayerArray.Num()!=2||
           !GS->PlayerArray.Contains(PS)||!GS->PlayerArray.Contains(Host->PlayerState.Get())||
           !Bundle||!J3Peer->MatchesDeparture(*PC,*Remote.NativeIdentity,Epoch,uint64_t(Remote.PlayerId),uint64_t(Remote.PawnEpoch),Remote.Key,Bundle->bound->id.content.nextTx))return false;
        // No physics mutation, no new membership, no waits in Logout. Store
        // exact epoch/incarnation and frame; close the J3 RPC owner immediately.
        AttachedLogout=FAttachedLogout{*Host->NativeIdentity,*Remote.NativeIdentity,Net,GS,std::move(Bundle),
            Epoch,Clock->tick(),Session->rev(),Solver->highWater(),Clock->nextNative(),FPlatformTime::Seconds()+.250};
        // Preserve the verified initial remote tombstone on the exact
        // successful CP07 logout path. A missing/mixed ledger disables
        // future rejoin only; never change accepted logout physics.
        if(VerifiedAttachedInitialRemote){
            const auto Id=*VerifiedAttachedInitialRemote;
            if(!VerifiedAttachedRegistry||
               VerifiedAttachedRegistry->connectionForController(Remote.NativeIdentity->controller)!=Id||
               !VerifiedAttachedRegistry->closePossession(Id,Remote.NativeIdentity->controller))
                bVerifiedAttachedBootstrap=false;
            VerifiedAttachedInitialRemote.reset();
        }
        J3DepartedState=Remote.PlayerState;J3Peer->Close();J3Peer.reset();
        UE_LOG(LogGP020C,Display,TEXT("J3H_LOGOUT_CAPTURED epoch=%llu frame=%llu player=%d generation=%d"),
            (unsigned long long)Epoch,(unsigned long long)Clock->tick(),Remote.PlayerId,Remote.PawnEpoch);
        return true;
    }
    bool AttachedCleanupConfirmed(const APWGv3SandboxGameState& GS)const{
        using Phase=d32::terrain::j3::MembershipPhase;
        if(!AttachedLogout||!Clock||!Session||!Solver||!Joint||!J3Members||J3Members->phase()!=Phase::Pair||
           !Clock->healthy()||!Joint->healthy()||!Joint->interactive()||Joint->busy()||!PendingRetire.empty()||Pawns.Num()!=2||
           !AttachedHostAlone(GS))return false;
        const auto& D=*AttachedLogout;const auto* Host=AttachedHost();
        const auto* Remote=Pawns.FindByPredicate([](const FPawn32& X){return !X.bLocal;});
        if(FPlatformTime::Seconds()>=D.Deadline||D.GS.Get()!=&GS||D.Net.Get()!=GS.GetWorld()->GetNetDriver()||
           D.Epoch!=Epoch||D.Frame!=Clock->tick()||D.NextNative!=Clock->nextNative()||D.Revision!=Session->rev()||
           D.High!=Solver->highWater()||D.Bundle!=Joint->bundle()||!Host||!Host->NativeIdentity||*Host->NativeIdentity!=D.Host||
           !Remote||!Remote->NativeIdentity||*Remote->NativeIdentity!=D.Remote||
           !J3Members->isRemote(uint64_t(Remote->PlayerId),uint64_t(Remote->PawnEpoch),Remote->Key)||
           !Solver->bindingValid(Host->Key)||!Solver->bindingValid(Remote->Key))return false;
        // Neither the saved PC nor PS may still be a live world member.
        // Weak identity is retained even after UE invalidates the objects.
        if(D.Remote.controller.Object.IsValid()||D.Remote.playerState.Object.IsValid()||D.Remote.pawn.Object.IsValid())return false;
        if(const auto* Old=Cast<UNetConnection>(D.Remote.connection.Object.Get());Old&&
           (Old->GetDriver()||Old->OwningActor||Old->PlayerController||!Old->IsClosingOrClosed()))return false;
        return true;
    }
    // Read the actual NP pending state, not the last diagnostic receipt. On
    // the transition frame it must be the exact preceding pair; later it must
    // contain only native motion state, never a resurrected pair seed.
    bool AttachedMoverBoundary(bool bBeforeRetirement)const{
        const auto* Host=AttachedHost();auto* Pawn=Host?Host->Pawn.Get():nullptr;
        auto* M=Pawn?Pawn->FindComponentByClass<UMoverComponent>():nullptr;
        auto* L=Pawn?Pawn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
        FMoverSyncState Pending;
        if(!Host||!M||!L||M->IsBackendAsync()||!PWGv3PhysicsRuntime::IsInstalled(*M)||M->OnPostMovement.IsBound()||
           M->PersistentSyncStateDataTypes.ContainsByPredicate([](const FMoverDataPersistence& E){return E.RequiredType==FPWGv3D32SyncState::StaticStruct();})||
           !L->ReadPendingSyncState(Pending)||Host->CommittedFrame!=int32(Session->tick())||
           int64_t(Host->LastNativeFrame)+1!=Clock->nextNative())return false;
        const auto* Pose=Pending.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* Seed=Pending.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        const auto Actual=Solver->pose(Host->Key);
        if(!Pose||!Pose->GetLocation_WorldSpace().Equals(Vector32(Actual.p),.1)||!Pose->GetVelocity_WorldSpace().Equals(Vector32(Actual.v),.1)||
           !Pawn->GetActorLocation().Equals(Vector32(Actual.p),.1))return false;
        if(!bBeforeRetirement)return !Seed;
        return Seed&&Seed->Valid()&&Seed->ProtocolVersion==5&&Seed->bAuthorityBundle&&uint64_t(Seed->Epoch)==Epoch&&
            uint64_t(Seed->OwnId)==Host->Key.id&&Seed->NativeOrigin==Clock->origin()&&uint64_t(Seed->Frame)==Session->tick()&&uint64_t(Seed->Revision)==Session->rev();
    }
    bool BeginAttachedRetirement(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        if(!AttachedCleanupConfirmed(GS)||int64_t(NativeFrame)!=AttachedLogout->NextNative||!AttachedMoverBoundary(true))return AbortAttachedLogout(TEXT("cleanup_boundary"));
        const auto& Remote=J3Members->remote();
        if(!J3Members->beginAttached(*Clock,*Joint,Remote.player,Remote.generation,Remote.capsule))return AbortAttachedLogout(TEXT("retirement_admission"));
        PendingRetire.push_back(Remote.capsule);AttachedLogout.reset();
        UE_LOG(LogGP020C,Display,TEXT("J3H_LOGOUT_CLEANUP_CONFIRMED epoch=%llu native=%d retired=%llu"),
            (unsigned long long)Epoch,NativeFrame,(unsigned long long)Remote.capsule.id);
        return true;
    }
    // Authority logout only enqueues; the next domain-owned NP frame commits.
    void QueueLogout(AController* Exiting){
        if(!Exiting||!Clock)return;
        if(Joint){
            if(!bJ3){Joint->stop();return;}
            // APlayerController::Destroyed may already have destroyed its
            // pawn before AController::Destroyed broadcasts Logout. Compare
            // the original UObject index+serial, not a dereferenced weak
            // pointer or a self-asserted player ID from the departing actor.
            const TWeakObjectPtr<AController> Identity(Exiting);
            const auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Controller.HasSameIndexAndSerialNumber(Identity);});
            if(bAttached){
                if(AttachedPrepared&&AttachedPrepared->Candidate.Controller.HasSameIndexAndSerialNumber(Identity)){
                    CancelAttachedPrepared(); // no physical retirement
                    return;
                }
                const PWGv3J3UE::FWeakNativeObject ExitingObject(Exiting);
                if(!V&&RetiredJoiningControllers.Contains(ExitingObject))return;
                if(AttachedDormant&&AttachedDormant->PairTag&&
                   ExitingObject==AttachedDormant->RemoteObjects.controller){
                    // Exact previously bound controller, not an RPC or PS
                    // field. Duplicate callbacks cannot queue another body.
                    if(AttachedDormant->CancelRequested||AttachedDormant->Retired)return;
                    auto* GS=Exiting->GetWorld()?Exiting->GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
                    if(GS&&RequestJoiningCancellation(*GS))return;
                    // Do not infer departure from this callback alone; the
                    // next owner poll must observe actual channel closure.
                    return;
                }
                // During Joining a foreign/stale nonmember event grants no
                // permission at all. The exact live roster is checked on
                // the next tick. Host logout and normal Pair keep old path.
                if(!V&&J3Members&&J3Members->phase()==d32::terrain::j3::MembershipPhase::Joining)return;
                if(!V||!CaptureAttachedLogout(Exiting,*V))AbortAttachedLogout(TEXT("logout_identity"));
                return;
            }
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
            if(J2Pending&&J2Pending->Actual&&
               J2Pending->Actual->controller==PWGv3J3UE::FWeakNativeObject(Exiting)){
                if(J2Pending->GameplayReleased)J2Pending.reset(); // normal Pair retirement below
                else{
                    if(!J2Pending->RetirementQueued&&!J2Pending->CancelRequested&&!CancelJ2Exact()){
                        if(J3Members)J3Members->close();Joint->stop();
                    }
                    return;
                }
            }
#endif
            if(!V)return; // unrelated controller, no authority to alter membership
            if(!J3Members||V->bLocal){if(J3Members)J3Members->close();Joint->stop();return;}
            using Phase=d32::terrain::j3::MembershipPhase;
            if(J3Members->phase()==Phase::Departing)return; // duplicate event
            const bool hadPendingEdit=Joint->busy();
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
            std::optional<FJ2RetiredCallback> J2Tombstone;
            if(DeveloperLogin&&DeveloperLogin->ActivePin()&&V->NativeIdentity){
                const auto* H=DeveloperLogin->ActiveHandoff();
                if(H&&H->objects()&&*H->objects()==*V->NativeIdentity&&H->controller()&&
                   *H->controller()==PWGv3J3UE::FWeakNativeObject(Exiting)){
                    J2Tombstone.emplace();
                    if(!PrepareJ2RetiredCallback(V->NativeIdentity->pawn,V,*J2Tombstone)){
                        J3Members->close();Joint->stop();return;
                    }
                }
            }
#endif
            if(!J3Members->begin(*Clock,*Joint,uint64_t(V->PlayerId),uint64_t(V->PawnEpoch),V->Key)){
                J3Members->close();Joint->stop();return;
            }
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
            if(J2Tombstone)J2RetiredCallbacks.Add(*J2Tombstone);
            if(DeveloperLogin){
                const auto* Handoff=DeveloperLogin->ActiveHandoff();
                if(Handoff&&Handoff->stage()==d32::terrain::j3::developer::LoginStage::Published&&
                   Handoff->controller()&&*Handoff->controller()==PWGv3J3UE::FWeakNativeObject(Exiting)&&
                   Handoff->objects()&&V->NativeIdentity&&*Handoff->objects()==*V->NativeIdentity&&
                   Handoff->possession()&&Handoff->possession()->connection==Handoff->reservation()&&
                   Handoff->ticket().channel==V->NativeIdentity->connection)
                    DeveloperRetirement.emplace(FDeveloperRetirement{Handoff->reservation(),Handoff->ticket().channel,
                        V->Key,uint64_t(V->PlayerId),uint64_t(V->PawnEpoch)});
            }
#endif
            J3DepartedState=V->PlayerState;
            if(J3Peer){J3Peer->Close();J3Peer.reset();}
            PendingRetire.push_back(V->Key);
            // Any uncommitted edit was explicitly cancelled before retirement.
            // A committed edit remains canonical; its departed-pawn diagnostic
            // cannot be completed, and must not stop the remaining player.
            if(hadPendingEdit||J2SupportPawn==V->Key){
                UE_LOG(LogGP020C,Display,TEXT("J3_MEMBERSHIP_SUPPORT_AUDIT_RETIRED pending_edit=%d"),int32(hadPendingEdit));
                J2SupportFeature.reset();J2SupportLease.reset();J2SupportPawn={};
            }
            UE_LOG(LogGP020C,Display,TEXT("J3_MEMBERSHIP_DEPARTING player=%d generation=%d frame=%llu cancelled_edit=%d"),
                V->PlayerId,V->PawnEpoch,(unsigned long long)Session->tick(),int32(hadPendingEdit));
            return;
        }
        auto* PS=Exiting->GetPlayerState<APlayerState>();
        auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Controller.Get()==Exiting&&(!PS||X.PlayerState.Get()==PS);});
        if(!V||std::find(PendingRetire.begin(),PendingRetire.end(),V->Key)!=PendingRetire.end())return;
        if(!Clock->queueRetire(V->Key)){UE_LOG(LogGP020C,Warning,TEXT("GP020D32_LOGOUT_REFUSED final_member_or_closed"));return;}
        PendingRetire.push_back(V->Key);
        UE_LOG(LogGP020C,Display,TEXT("GP020D32_LOGOUT_QUEUED player_id=%d frame=%llu"),V->PlayerId,(unsigned long long)Session->tick());
    }
    bool SealForFixtureReset(){
        if(AttachedLogout||FrozenResetSeeds.IsSet()||!Clock||!Session||!Clock->healthy())return false;
        const auto At=Session->tick();std::vector<d32::Event> Events;
        if(Joint){
            // The public J1/J3 reset gate remains closed until the client
            // epoch/NP/field barrier is implemented. This is the owner-side
            // terminal half, not permission to respawn or reopen gameplay.
            using Phase=d32::terrain::j3::MembershipPhase;
            if(!bJ3||!bAttached||!J3Members||J3Members->phase()!=Phase::Pair||
               !J3Peer||!Joint->ownsClock(*Clock)||!PendingRetire.empty()||!JointInteractive())return false;
            // Once the admitted pair starts closing, no old peer can ACK or
            // submit field work. Any seal failure is terminal, not a retry.
            J3Peer->Close();J3Members->close();
            const bool Sealed=Joint->sealAttachedForFixtureReset(Events);
            if(!Sealed)Joint->stop();
            if(HPresentation)HPresentation->Shutdown();
            if(!Sealed)return false;
        }else if(!Clock->seal(Events))return false;
        UE_LOG(LogGP020C,Display,TEXT("GP020D32_RESET_SEAL epoch=%llu app_frame=%llu players=%d confirmed_events=%d"),(unsigned long long)Epoch,(unsigned long long)At,Pawns.Num(),int32(Events.size()));
        return true;
    }
    bool IsMember(APawn* Pawn)const{return Pawns.ContainsByPredicate([&](const FPawn32& V){return V.Pawn.Get()==Pawn;});}
    // Only run on the domain NP clock before Mover. A late arrival is held
    // unowned until its actual native pose and identity are valid; no guessed
    // spawn and no K or Chaos substitute. A departing member is never reused.
    bool AbortAttachedDormant(const TCHAR* Why){
        AttachedDormant.reset();
        if(J3Peer){J3Peer->Close();J3Peer.reset();}
        if(J3Members)J3Members->close();
        if(HPresentation)HPresentation->Shutdown();
        if(Joint)Joint->stop();
        UE_LOG(LogGP020C,Error,TEXT("J3H_DORMANT_DENY reason=%s epoch=%llu"),Why,(unsigned long long)Epoch);
        return false;
    }
    // Before owning a native quarantine, the actual trusted spawn/
    // possession callback must supply a pristine native writer. No auth
    // inference from a fresh pawn or from collision/input flags.
    static bool PreparedPawnNativeReady(const FPawn32& V){
        auto* P=V.Pawn.Get();auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
        auto* M=P?P->FindComponentByClass<UMoverComponent>():nullptr;
        auto* L=P?P->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
        if(!P||!PC||!M||!L||M->IsBackendAsync()||
           !PWGv3PhysicsRuntime::IsInstalled(*M)||M->OnPostMovement.IsBound())return false;
        TArray<UPrimitiveComponent*> Parts;P->GetComponents(Parts);
        for(auto* Part:Parts)if(!Part||Part->IsSimulatingPhysics())return false;
        if(M->PersistentSyncStateDataTypes.ContainsByPredicate([](const FMoverDataPersistence& E){
                return E.RequiredType==FPWGv3D32SyncState::StaticStruct();})||
           M->GetSyncState().SyncStateCollection.FindDataByType<FPWGv3D32SyncState>())return false;
        FMoverSyncState Pending;
        return L->ReadPendingSyncState(Pending)&&
            Pending.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>()&&
            !Pending.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
    }
    static bool PreparedPawnQuarantined(const FPawn32& V){
        auto* P=V.Pawn.Get();auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
        return P&&PC&&!P->GetActorEnableCollision()&&PC->IsMoveInputIgnored()&&PreparedPawnNativeReady(V);
    }
    // Joining already has real NP5, so do not require the PREPARED
    // seed-free test here. Physical UE quarantine must still be owned.
    static bool OwnedJoiningQuarantine(const FPawn32& V){
        auto* P=V.Pawn.Get();auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
        auto* M=P?P->FindComponentByClass<UMoverComponent>():nullptr;
        if(!P||!PC||!M||P->GetActorEnableCollision()||!PC->IsMoveInputIgnored()||
           M->IsBackendAsync()||!PWGv3PhysicsRuntime::IsInstalled(*M)||M->OnPostMovement.IsBound())return false;
        TArray<UPrimitiveComponent*> Parts;P->GetComponents(Parts);
        for(auto* Part:Parts)if(!Part||Part->IsSimulatingPhysics())return false;
        return true;
    }
    bool AttachedPreparedMatches(const APWGv3SandboxGameState& GS)const{
        using Phase=d32::terrain::j3::MembershipPhase;
        if(!IsInGameThread()||!AttachedPrepared||AttachedDormant||AttachedLogout||J3Peer||
           !J3Members||J3Members->phase()!=Phase::HostOnly||!Clock||!Clock->healthy()||!Session||!Solver||
           !Joint||!Joint->healthy()||!Joint->interactive()||Joint->busy()||Clock->admissionPending()||
           Pawns.Num()!=1||!PendingRetire.empty()||!GS.HasAuthority()||GS.GetNetMode()!=NM_ListenServer||
           !GS.bFixtureReady||uint64_t(GS.ReadyEpoch)+1!=Epoch)return false;
        const auto& D=*AttachedPrepared;const auto* H=AttachedHost();const auto& R=D.Candidate;
        auto* HPC=H?Cast<APWGv3SandboxController>(H->Controller.Get()):nullptr;
        auto* RPC=Cast<APWGv3SandboxController>(R.Controller.Get());
        auto* W=GS.GetWorld();auto* Net=W?W->GetNetDriver():nullptr;auto* Conn=RPC?RPC->GetNetConnection():nullptr;
        if(!D.Registry||!H||!HPC||!RPC||!H->NativeIdentity||!R.NativeIdentity||!J3NativeMatches(*H)||!J3NativeMatches(R)||
           *H->NativeIdentity!=D.HostObjects||*R.NativeIdentity!=D.RemoteObjects||
           !D.OwnsQuarantine||!PreparedPawnQuarantined(R)||HPC->GetWorld()!=W||RPC->GetWorld()!=W||
           !Net||Net!=D.Net.Get()||Net->ServerConnection||!Conn||Conn->GetDriver()!=Net||
           Conn->IsClosingOrClosed()||Net->ClientConnections.Num()!=1||Net->ClientConnections[0].Get()!=Conn||
           GS.PlayerArray.Num()!=2||!GS.PlayerArray.Contains(H->PlayerState.Get())||!GS.PlayerArray.Contains(R.PlayerState.Get())||
           D.Pin.participant.capsule!=R.Key||D.Pin.participant.capsule.epoch!=Epoch||
           D.Pin.participant.player!=uint64_t(R.PlayerId)||D.Pin.participant.generation!=uint64_t(R.PawnEpoch)||
           Session->members().size()!=1||Session->members().front()!=H->Key||!Solver->bindingValid(H->Key)||
           Solver->valid(R.Key)||Solver->valid(J3Members->remote().capsule)||
           Solver->rev()!=D.Pin.revision||Solver->highWater()!=D.Pin.high||
           !Joint->bundle()||Joint->bundle()->bound!=D.Pin.bound)return false;
        int32 Controllers=0;
        for(FConstPlayerControllerIterator It=W->GetPlayerControllerIterator();It;++It){
            if(It->Get()!=HPC&&It->Get()!=RPC)return false;
            ++Controllers;
        }
        if(Controllers!=2)return false;
        auto HP=D.Registry->observe(D.Host.connection,D.HostObjects);
        if(!HP||*HP!=D.Host)return false;
        // A cancelled row cannot provide authorization. The retained exact
        // quarantined object is tolerated only for native cleanup.
        if(D.Cancelled)return true;
        auto RP=D.Registry->observe(D.Remote.connection,D.RemoteObjects);
        const auto& A=D.Pin.bound->id;
        const d32::terrain::j3::j2owner::Scope Scope{
            {pwg::gp050::ExactIdentity(TCHAR_TO_UTF8(*GS.SessionId)),Epoch,A.content.request.fieldEpoch,
             D.Pin.participant.generation,D.Pin.serial},D.Remote,D.Pin.participant.player,D.Pin.participant.capsule.id};
        // Legacy fixture uses the exact existing Tx1 pin. Product capture
        // is supplied by the B/D J1/J2 handoff, not invented here.
        if(!D.J2Cut||!D.J2Cut->matchesIdentity(Scope,Joint->bundle()->bound,{}))return false;
        // Expiry is handled by PollAttachedPrepared; the host must not fail
        // merely because the deadline elapses between domain and Mover ticks.
        return RP&&*RP==D.Remote;
    }
    // Cancelled reservation still has no solver body. Tolerate only the
    // exact previously quarantined actor/connection during normal cleanup.
    bool CancelledPreparedContext(const APWGv3SandboxGameState& GS)const{
        using Phase=d32::terrain::j3::MembershipPhase;
        if(!IsInGameThread()||!AttachedPrepared||!AttachedPrepared->Cancelled||AttachedDormant||AttachedLogout||J3Peer||
           !J3Members||J3Members->phase()!=Phase::HostOnly||!Clock||!Clock->healthy()||!Session||!Solver||
           !Joint||!Joint->healthy()||Clock->admissionPending()||Pawns.Num()!=1||!PendingRetire.empty()||
           !GS.HasAuthority()||GS.GetNetMode()!=NM_ListenServer||!GS.bFixtureReady||uint64_t(GS.ReadyEpoch)+1!=Epoch)return false;
        const auto& D=*AttachedPrepared;const auto* H=AttachedHost();auto* W=GS.GetWorld();auto* N=W?W->GetNetDriver():nullptr;
        if(!H||!H->NativeIdentity||*H->NativeIdentity!=D.HostObjects||!J3NativeMatches(*H)||
           !N||N!=D.Net.Get()||N->ServerConnection||!D.Registry||
           !GS.PlayerArray.Contains(H->PlayerState.Get())||Session->members().size()!=1||Session->members().front()!=H->Key||
           !Solver->bindingValid(H->Key)||Solver->valid(D.Pin.participant.capsule)||Solver->valid(J3Members->remote().capsule)||
           Solver->rev()!=D.Pin.revision||Solver->highWater()!=D.Pin.high||!Joint->bundle()||Joint->bundle()->bound!=D.Pin.bound)return false;
        const auto HP=D.Registry->observe(D.Host.connection,D.HostObjects);if(!HP||*HP!=D.Host)return false;
        for(const auto& C:N->ClientConnections){
            if(!C||PWGv3J3UE::FWeakNativeObject(C.Get())!=D.RemoteObjects.connection||C->GetDriver()!=N||!C->Children.IsEmpty())return false;
        }
        for(const auto& PS:GS.PlayerArray)
            if(!PS||(PS.Get()!=H->PlayerState.Get()&&PS.Get()!=D.Candidate.PlayerState.Get()))return false;
        int Hosts=0;
        for(FConstPlayerControllerIterator It=W->GetPlayerControllerIterator();It;++It){
            if(It->Get()==H->Controller.Get())++Hosts;
            else if(It->Get()!=D.Candidate.Controller.Get())return false;
        }
        if(Hosts!=1)return false;
        if(auto* P=D.Candidate.Pawn.Get()){
            if(P->GetWorld()!=W||P->GetActorEnableCollision())return false;
            TArray<UPrimitiveComponent*> Parts;P->GetComponents(Parts);
            for(auto* Part:Parts)if(!Part||Part->IsSimulatingPhysics())return false;
            if(P->GetController()&&(P->GetController()!=D.Candidate.Controller.Get()||!PreparedPawnQuarantined(D.Candidate)))return false;
        }
        return true;
    }
    bool AttachedHostContext(const APWGv3SandboxGameState& GS)const{
        if(AttachedDormant&&AttachedDormant->Retired)return JoiningCancellationContext(GS);
        if(AttachedPrepared)
            return AttachedPrepared->Cancelled?CancelledPreparedContext(GS):AttachedPreparedMatches(GS);
        return AttachedHostAlone(GS);
    }
    void CancelAttachedPrepared(){
        if(!AttachedPrepared||AttachedPrepared->Cancelled)return;
        auto& D=*AttachedPrepared;
        if(J3Members)d32::terrain::j3::JoinAdmission::cancelPrepared(*J3Members,D.Pin.serial);
        D.Registry->close(D.Remote.connection,D.RemoteObjects.connection);
        D.J2Cut.reset();D.Transfer.reset();D.OfferedContract.reset();D.ContractReady=false;
        D.Presented.reset();D.BoundaryConfirmed=false;D.PairOffer.reset();D.PairStaged=false;D.PairOfferSent=false;
        D.Cancelled=true; // no body to destroy, no host clock reset
    }
    bool PollAttachedPrepared(const APWGv3SandboxGameState& GS){
        if(!AttachedPrepared)return true;
        if(AttachedHostAlone(GS)&&!AttachedPrepared->Candidate.Pawn.IsValid()){
            CancelAttachedPrepared();AttachedPrepared.reset();return true;
        }
        if(std::chrono::steady_clock::now()>=AttachedPrepared->Pin.deadline||
           (AttachedPrepared->Transfer&&!AttachedPrepared->Transfer->complete()&&AttachedPrepared->Transfer->expired()))
            CancelAttachedPrepared();
        if(!AttachedPrepared->Cancelled&&!AttachedPreparedMatches(GS))CancelAttachedPrepared();
        return AttachedHostContext(GS);
    }
    void CloseCancelledPreparedConnection(const APWGv3SandboxGameState& GS){
        if(!AttachedPrepared||!AttachedPrepared->Cancelled||AttachedPrepared->CloseRequested||!CancelledPreparedContext(GS))return;
        auto& D=*AttachedPrepared;
        auto* Conn=Cast<UNetConnection>(D.RemoteObjects.connection.Object.Get());
        auto* PC=Cast<APWGv3SandboxController>(D.Candidate.Controller.Get());
        auto* Net=D.Net.Get();
        if(!Conn||!Net||Conn->GetDriver()!=Net||!Net->ClientConnections.Contains(Conn)||
           Conn->IsClosingOrClosed()||!PC||PC->GetNetConnection()!=Conn||
           Conn->OwningActor.Get()!=PC||!Conn->Children.IsEmpty())return;
        // Exact canceled native incarnation only. UE owns ordinary cleanup;
        // no manual Logout, destroy, forced process termination or host close.
        D.CloseRequested=true;
        Conn->Close();
    }
    // Called only by a future verified native possession callback at the
    // completed common boundary before the next domain-owned NP frame.
    // The registry belongs to that authenticated owner; never create proof
    // from PlayerId, ConnectionId, PawnEpoch, or the incoming snapshot.
    bool BindVerifiedAttachedPossession(const APWGv3SandboxGameState& GS,int32 NativeFrame,
            std::shared_ptr<PWGv3J3UE::FNativeRegistry> Registry,
            const d32::terrain::j3::PeerConnection& HostConnection,
            const d32::terrain::j3::PeerConnection& RemoteConnection,
            APWGv3SandboxController& RemotePC){
        using namespace d32::terrain::j3;
        if(!IsInGameThread()||!Registry||!bJ3||!bAttached||AttachedPrepared||AttachedDormant||AttachedLogout||J3Peer||
           !Joint||!Session||!Clock||!Solver||!J3Members||J3Members->phase()!=MembershipPhase::HostOnly||
           !Joint->healthy()||!Clock->healthy()||NativeFrame<0||int64_t(NativeFrame)!=Clock->nextNative()||
           !GS.HasAuthority()||GS.GetNetMode()!=NM_ListenServer||!GS.bFixtureReady||uint64_t(GS.ReadyEpoch)+1!=Epoch||
           !PendingRetire.empty()||Pawns.Num()!=1||!AttachedMoverBoundary(false)||
           !HostConnection.valid()||!RemoteConnection.valid()||HostConnection.epoch!=Epoch||RemoteConnection.epoch!=Epoch||
           HostConnection.principal==RemoteConnection.principal||HostConnection.incarnation==RemoteConnection.incarnation)return false;
        const auto* Host=AttachedHost();auto* HostPC=Host?Cast<APWGv3SandboxController>(Host->Controller.Get()):nullptr;
        auto* PS=RemotePC.GetPlayerState<APWGv3SandboxPlayerState>();
        auto* Net=GS.GetWorld()?GS.GetWorld()->GetNetDriver():nullptr;
        auto* Conn=RemotePC.GetNetConnection();
        if(!Host||!HostPC||!Host->NativeIdentity||!PS||RemotePC.GetWorld()!=GS.GetWorld()||HostPC->GetWorld()!=GS.GetWorld()||
           RemotePC.IsLocalController()||RemotePC.IsMoveInputIgnored()||!Net||Net->ServerConnection||!Conn||Conn->GetDriver()!=Net||
           Conn->IsClosingOrClosed()||Net->ClientConnections.Num()!=1||Net->ClientConnections[0].Get()!=Conn||
           GS.PlayerArray.Num()!=2||!GS.PlayerArray.Contains(PS)||!GS.PlayerArray.Contains(Host->PlayerState.Get())||
           PS==Host->PlayerState.Get()||J3DepartedState.HasSameIndexAndSerialNumber(TWeakObjectPtr<APlayerState>(PS)))return false;
        auto H=PWGv3J3UE::ObserveNativePossession(*HostPC),R=PWGv3J3UE::ObserveNativePossession(RemotePC);
        if(!H||!R||*H!=*Host->NativeIdentity||*H==*R)return false;
        auto HP=Registry->observe(HostConnection,*H);
        auto Row=Registry->attachment(RemoteConnection,R->connection);
        if(!HP||!HP->valid()||HP->connection!=HostConnection||!Row)return false;
        // Existing DescribePawn reads the actual authority capsule/Mover pose,
        // not an RPC transform. CP11 chooses the fresh epoch-local key.
        FPawn32 V;d32::PawnAdmission A;
        if(!DescribePawn(PS,V,A)||V.bLocal||V.Controller.Get()!=&RemotePC||!V.NativeIdentity||*V.NativeIdentity!=*R||
           V.Pawn.Get()!=RemotePC.GetPawn()||!V.Pawn->GetActorEnableCollision()||
           std::hypot(A.velocity.x,A.velocity.z)>3||!PreparedPawnNativeReady(V))return false;
        // Do not appropriate a quarantine already owned by another
        // subsystem. The trusted spawn owner must deliver this fresh
        // possession synchronously, before any unquarantined game tick.
        auto Expected=JoinAdmission::expect(*Joint);auto Topology=AuthorityRegistry();
        const auto Bundle=Joint->bundle();
        if(!Expected||!Topology||!Bundle||Expected->bound!=Bundle->bound)return false;
        auto Fresh=JoinAdmission::prepareAttachedIdentity(*J3Members,*Joint,*Clock,*Topology,*Expected,uint64_t(V.PlayerId),A);
        if(!Fresh||Fresh->capsule!=V.Key||Fresh->generation>uint64_t(MAX_int32)||
           Fresh->generation<uint64_t(V.PawnEpoch))return false;
        const auto Now=std::chrono::steady_clock::now();
        auto RP=PWGv3J3UE::AttachReservedPossession(*Registry,RemoteConnection,RemotePC,*R);
        if(!RP||!RP->valid()||RP->connection!=RemoteConnection)return false;
        auto Pin=JoinAdmission::reserveAttached(*J3Members,*Joint,*Clock,std::move(*Topology),*Expected,uint64_t(V.PlayerId),A,Now);
        if(!Pin||Pin->participant.generation!=Fresh->generation||Pin->participant.capsule!=V.Key){
            if(Pin)JoinAdmission::cancelPrepared(*J3Members,Pin->serial);
            Registry->close(RemoteConnection,R->connection);return false;
        }
        const auto& C=Pin->bound->id.content;
        const j2owner::Scope Scope{{pwg::gp050::ExactIdentity(TCHAR_TO_UTF8(*GS.SessionId)),Epoch,
            C.request.fieldEpoch,Pin->participant.generation,Pin->serial},*RP,Pin->participant.player,Pin->participant.capsule.id};
        auto Cut=j2owner::ContentPin::legacy(Scope,Pin->bound,J1Active,Pin->deadline,Now);
        if(!Cut||(F5&&F5->ProductMode())){
            JoinAdmission::cancelPrepared(*J3Members,Pin->serial);
            Registry->close(RemoteConnection,R->connection);return false;
        }
        // Server-owned reserved generation only. No Pawns.Add, World::join,
        // native membership, final ACK or input authorization at this stage.
        PS->PawnEpoch=int32(Pin->participant.generation);V.PawnEpoch=PS->PawnEpoch;
        AttachedPrepared.emplace(FAttachedPrepared{std::move(Registry),*HP,*RP,*H,*R,Net,V,*Pin,false});
        AttachedPrepared->J2Cut.emplace(std::move(*Cut));
        // Existing verified registry and exact reserved actor, never a
        // client request. We own exactly this single ignore increment and
        // this originally enabled collision flag until commit or teardown.
        AttachedPrepared->OwnsQuarantine=true;
        RemotePC.SetIgnoreMoveInput(true);
        V.Pawn->SetActorEnableCollision(false);
        if(!AttachedPreparedMatches(GS)){CancelAttachedPrepared();return false;}
        PS->ForceNetUpdate();
        UE_LOG(LogGP020C,Display,TEXT("J3H_PREPARED_RESERVED epoch=%llu player=%d generation=%d capsule=%llu serial=%llu"),
            (unsigned long long)Epoch,V.PlayerId,V.PawnEpoch,(unsigned long long)V.Key.id,(unsigned long long)Pin->serial);
        return true;
    }
    // Accept an existing provider result, NOT a fabricated proof. This
    // scoped seam requires actual complete possession already observed by
    // the trusted provider and the completed domain boundary. It does not
    // authorize creating that possession or opening the pre-spawn gate.
    bool ReceiveAttachedVerifiedConnection(const APWGv3SandboxGameState& GS,
            const d32::terrain::j3::VerifiedConnection<PWGv3J3UE::FWeakNativeObject>& Proof){
        using namespace d32::terrain::j3;
        if(!IsInGameThread()||!bAttached||!bJ3||!J3Members||!Joint||!Joint->healthy()||
           !Clock||!Clock->healthy()||!Session||!Solver||AttachedLogout||AttachedDormant||
           !GS.HasAuthority()||GS.GetNetMode()!=NM_ListenServer||!GS.bFixtureReady||
           uint64_t(GS.ReadyEpoch)+1!=Epoch||Proof.epoch!=Epoch||
           !Proof.principal.valid()||!Proof.proofSequence||!Proof.connection.valid())return false;
        auto* W=GS.GetWorld();auto* Net=W?W->GetNetDriver():nullptr;
        auto* Channel=Cast<UPlayer>(Proof.connection.Object.Get());
        auto* PC=Channel?Cast<APWGv3SandboxController>(Channel->PlayerController.Get()):nullptr;
        auto Actual=PC?PWGv3J3UE::ObserveNativePossession(*PC):std::nullopt;
        if(!PC||PC->GetWorld()!=W||!Actual||Actual->connection!=Proof.connection||
           !Net||Net->ServerConnection||Net->ClientConnections.Num()!=1)return false;
        if(!PC->IsLocalController()){
            auto* Conn=Cast<UNetConnection>(Channel);
            if(!Conn||Conn->GetDriver()!=Net||Conn->IsClosingOrClosed()||!Conn->Children.IsEmpty()||
               Net->ClientConnections[0].Get()!=Conn)return false;
        }
        const auto Phase=J3Members->phase();
        if(Phase==MembershipPhase::Pair){
            // Bootstrap only against the existing actually installed pair.
            // BOTH initial owner proofs must come from the upstream provider.
            if(bVerifiedAttachedBootstrap||!JointInteractive()||Pawns.Num()!=2||GS.PlayerArray.Num()!=2)return false;
            const auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Controller.Get()==PC;});
            if(!V||!V->NativeIdentity||*V->NativeIdentity!=*Actual||!J3NativeMatches(*V)||
               !(V->bLocal?J3Members->isHost(uint64_t(V->PlayerId),uint64_t(V->PawnEpoch),V->Key):
                           J3Members->isRemote(uint64_t(V->PlayerId),uint64_t(V->PawnEpoch),V->Key)))return false;
            auto& Slot=V->bLocal?VerifiedAttachedHost:VerifiedAttachedInitialRemote;
            if(Slot)return false;
            // Bounded pilot history; no evictions or recreation of the ledger.
            if(!VerifiedAttachedRegistry)VerifiedAttachedRegistry=std::make_shared<PWGv3J3UE::FNativeRegistry>(Epoch,64);
            auto Id=VerifiedAttachedRegistry->reserve(Proof);
            if(!Id)return false;
            if(!PWGv3J3UE::AttachReservedPossession(*VerifiedAttachedRegistry,*Id,*PC,*Actual)){
                VerifiedAttachedRegistry->close(*Id,Proof.connection);return false;
            }
            Slot=*Id;bVerifiedAttachedBootstrap=bool(VerifiedAttachedHost)&&bool(VerifiedAttachedInitialRemote);
            return true;
        }
        // The reset continuation uses a different physical frame mapping.
        // CP29 aligned output requires the original affine clock; do not
        // admit a fresh reservation on an incompatible resumed epoch.
        if(Clock->nextNative()!=Clock->origin()+int64_t(Clock->tick()))return false;
        if(Phase!=MembershipPhase::HostOnly||!bVerifiedAttachedBootstrap||!VerifiedAttachedRegistry||
           !VerifiedAttachedHost||VerifiedAttachedInitialRemote||AttachedPrepared||PC->IsLocalController()||
           Clock->nextNative()<0||Clock->nextNative()>MAX_int32)return false;
        const auto* H=AttachedHost();auto* HPC=H?Cast<APWGv3SandboxController>(H->Controller.Get()):nullptr;
        auto HostActual=HPC?PWGv3J3UE::ObserveNativePossession(*HPC):std::nullopt;
        if(!H||!H->NativeIdentity||!HostActual||*HostActual!=*H->NativeIdentity||!J3NativeMatches(*H)||
           !VerifiedAttachedRegistry->observe(*VerifiedAttachedHost,*HostActual))return false;
        // Reserve only this exact verified connection. The binder acquires
        // its own quarantine from the pristine possession synchronously,
        // with the same live field and prior actual host Mover frame.
        auto Id=VerifiedAttachedRegistry->reserve(Proof);
        if(!Id)return false;
        if(!BindVerifiedAttachedPossession(GS,int32(Clock->nextNative()),VerifiedAttachedRegistry,*VerifiedAttachedHost,*Id,*PC)){
            VerifiedAttachedRegistry->close(*Id,Proof.connection);return false;
        }
        return true; // PREPARED reservation only, no field install/NP5/ACK.
    }
    // Only the verified owner can request the field-only offer for this
    // exact remote. No caller/transport is opened and no install ACK is
    // inferred from obtaining bytes or staging assets.
    std::optional<std::vector<uint8_t>> PreparedAttachedField(const APWGv3SandboxGameState& GS,
            APWGv3SandboxController& RemotePC,uint64_t Serial){
        if(!AttachedPrepared||AttachedPrepared->Cancelled||std::chrono::steady_clock::now()>=AttachedPrepared->Pin.deadline||!AttachedPreparedMatches(GS)||
           AttachedPrepared->Candidate.Controller.Get()!=&RemotePC||Serial!=AttachedPrepared->Pin.serial)return {};
        return d32::terrain::j3::JoinAdmission::preparedField(*J3Members,*Joint,*Clock,Serial);
    }
    bool DescribePreparedClient(const APWGv3SandboxGameState& GS,APWGv3SandboxController& PC,uint64_t Serial,
                                PWGv3J3UE::FPreparedClientContract& Out)const{
        if(!AttachedPrepared||AttachedPrepared->Cancelled||!AttachedPreparedMatches(GS)||
           std::chrono::steady_clock::now()>=AttachedPrepared->Pin.deadline||
           AttachedPrepared->Candidate.Controller.Get()!=&PC||Serial!=AttachedPrepared->Pin.serial)return false;
        const auto& D=*AttachedPrepared;const auto& P=D.Pin;const auto& A=P.bound->id;const auto& C=A.content;
        const auto* H=AttachedHost();const auto& R=D.Candidate;
        const auto* Original=Joint->selectedAttached();auto Bundle=Joint->bundle();
        if(!H||!Original||!Bundle||Bundle->bound!=P.bound||C.request.world>MAX_int32||
           C.request.domainEpoch>MAX_int32||Epoch!=C.request.domainEpoch||C.request.fieldEpoch!=Epoch||
           Joint->support(Original->feature,Bundle)!=Original->binding.anchorFeature||
           !Solver->bindingValid(Original->binding.anchorFeature))return false;
        for(auto K:Original->group.bodies)if(!Solver->bindingValid(K))return false;
        for(auto K:Original->group.joints)if(!Solver->bindingValid(K))return false;
        PWGv3J3UE::FPreparedClientContract V;
        V.Actors.World=int32(C.request.world);V.Actors.Epoch=int32(Epoch);V.Actors.Seed=GS.EffectiveSeed;
        V.Actors.Bottom=J1FloorBottom;V.Actors.Thickness=J1FloorThickness;V.Actors.Half=J1RemovalHalf;V.Actors.Recipient=R.PlayerId;
        auto Member=[](const FPawn32& X){FPWGv3J3Member M;M.Player=X.PlayerId;M.Generation=X.PawnEpoch;
            M.Capsule=int64(X.Key.id);M.Radius=X.HX;M.Half=X.HZ;M.Mass=80;return M;};
        if(H->Key.id>MAX_int64||R.Key.id>MAX_int64)return false;
        V.Actors.First=Member(*H);V.Actors.Second=Member(R);
        V.Field={{C.request.world,C.request.fieldEpoch,C.request.domainEpoch,P.participant.player,
            P.participant.generation,P.serial,C.nextTx},P.participant.capsule.id,P.revision,A};
        V.Original=*Original;
        if(!V.Valid())return false;
        Out=std::move(V);return true;
    }
    bool BeginPreparedTransfer(const APWGv3SandboxGameState& GS,APWGv3SandboxController& PC,uint64_t Serial){
        using namespace d32::terrain::j3;
        auto Field=PreparedAttachedField(GS,PC,Serial);
        if(!Field||AttachedPrepared->Transfer||!AttachedPrepared->ContractReady||!AttachedPrepared->OfferedContract)return false;
        PWGv3J3UE::FPreparedClientContract V;
        if(!DescribePreparedClient(GS,PC,Serial,V))return false;
        auto& D=*AttachedPrepared;
        // Reobserve the exact authoritative contract before the first byte.
        auto Current=PWGv3J3UE::EncodePreparedContract(V);
        auto Offered=PWGv3J3UE::EncodePreparedContract(*D.OfferedContract);
        if(!Current||!Offered||*Current!=*Offered)return false;
        auto Transfer=PreparedFieldSender::start(V.Field,*Field,D.Pin.deadline);
        if(!Transfer)return false;
        D.Transfer.emplace(std::move(*Transfer));return true;
    }
    bool AckPreparedContract(const APWGv3SandboxGameState& GS,APWGv3SandboxController& PC,uint64_t Serial){
        if(!AttachedPrepared||AttachedPrepared->Cancelled||!AttachedPrepared->OfferedContract||
           AttachedPrepared->ContractReady||AttachedPrepared->Candidate.Controller.Get()!=&PC||
           !AttachedPreparedMatches(GS)||Serial!=AttachedPrepared->Pin.serial||
           std::chrono::steady_clock::now()>=AttachedPrepared->Pin.deadline)return false;
        auto& D=*AttachedPrepared;
        if(D.OfferedContract->Field.id.serial!=Serial)return false;
        D.ContractReady=true;
        if(!BeginPreparedTransfer(GS,PC,Serial)){CancelAttachedPrepared();return false;}
        return true; // receiver armed only, no prepared field confirmation
    }
    void PumpPreparedTransfer(const APWGv3SandboxGameState& GS){
        if(!AttachedPrepared||AttachedPrepared->Cancelled)return;
        if(!AttachedPreparedMatches(GS)){CancelAttachedPrepared();return;}
        auto& Pending=*AttachedPrepared;
        if(!Pending.OfferedContract){
            auto* PC=Cast<APWGv3SandboxController>(Pending.Candidate.Controller.Get());
            PWGv3J3UE::FPreparedClientContract V;
            if(!PC||!DescribePreparedClient(GS,*PC,Pending.Pin.serial,V)){CancelAttachedPrepared();return;}
            auto Bytes=PWGv3J3UE::EncodePreparedContract(V);
            const auto Ms=std::chrono::duration_cast<std::chrono::milliseconds>(
                Pending.Pin.deadline-std::chrono::steady_clock::now()).count();
            if(!Bytes||Ms<=0||Ms>30000){CancelAttachedPrepared();return;}
            FPWGv3J3PreparedContractOffer Offer;
            Offer.ExpiresAt=GS.GetServerWorldTimeSeconds()+double(Ms)/1000.;
            Offer.Contract.Append(Bytes->data(),int32(Bytes->size()));
            if(!Offer.Valid()){CancelAttachedPrepared();return;}
            Pending.OfferedContract=std::move(V);
            // Exact registry-checked remote controller on its own connection.
            PC->ClientJ3PreparedContract(Offer);return;
        }
        if(!Pending.ContractReady||!Pending.Transfer||Pending.Transfer->complete())return;
        if(!AttachedPreparedMatches(GS)){CancelAttachedPrepared();return;}
        auto& D=*AttachedPrepared;auto* PC=Cast<APWGv3SandboxController>(D.Candidate.Controller.Get());
        if(!PC){CancelAttachedPrepared();return;}
        const auto& Pin=D.Transfer->pin();
        if(!D.Transfer->pump([&](const d32::terrain::j3::PartHeader& H,std::span<const uint8_t> Bytes){
            FPWGv3J3PreparedPart P;P.World=int32(H.id.world);P.FieldEpoch=int32(H.id.fieldEpoch);
            P.DomainEpoch=int32(H.id.domainEpoch);P.Recipient=int32(H.id.player);P.Generation=int32(H.id.pawnGeneration);
            P.Serial=int64(H.id.serial);P.Transaction=int64(H.id.transaction);P.Capsule=int64(Pin.capsule);
            P.Revision=int64(Pin.revision);P.Total=int32(H.total);P.Index=H.index;P.Count=H.count;
            P.Digest.Append(H.digest.data(),32);P.Payload.Append(Bytes.data(),int32(Bytes.size()));
            if(!P.HeaderValid(P.Payload.Num()))return false;
            PC->ClientJ3PreparedPart(P);return true;
        }))CancelAttachedPrepared();
    }
    bool AckPreparedPart(const APWGv3SandboxGameState& GS,APWGv3SandboxController& PC,uint64_t Serial,uint16 Index){
        using namespace d32::terrain::j3;
        if(!AttachedPrepared||AttachedPrepared->Cancelled||!AttachedPrepared->Transfer||
           AttachedPrepared->Candidate.Controller.Get()!=&PC||!AttachedPreparedMatches(GS))return false;
        auto& D=*AttachedPrepared;
        if(Serial!=D.Pin.serial||std::chrono::steady_clock::now()>=D.Pin.deadline)return false;
        const auto A=D.Transfer->ack(Serial,Index);
        if(A==AckProgress::Complete)
            UE_LOG(LogGP020C,Display,TEXT("J3H_PREPARED_BYTES_ACK serial=%llu"),(unsigned long long)Serial);
        // Pacing only. Never call confirmPrepared or admitAttachedBoundary.
        return A==AckProgress::Progress||A==AckProgress::Complete||A==AckProgress::Ignored;
    }
    bool AckPreparedPresented(const APWGv3SandboxGameState& GS,APWGv3SandboxController& PC,uint64_t Serial){
        if(!AttachedPrepared||AttachedPrepared->Cancelled||!AttachedPrepared->ContractReady||
           !AttachedPrepared->OfferedContract||!AttachedPrepared->Transfer||!AttachedPrepared->Transfer->complete()||
           AttachedPrepared->Presented||AttachedPrepared->Candidate.Controller.Get()!=&PC||
           !AttachedPreparedMatches(GS)||Serial!=AttachedPrepared->Pin.serial||
           std::chrono::steady_clock::now()>=AttachedPrepared->Pin.deadline)return false;
        auto& D=*AttachedPrepared;const auto& P=D.Pin;const auto& F=D.OfferedContract->Field;
        if(F!=D.Transfer->pin()||F.id.serial!=P.serial||F.id.domainEpoch!=Epoch||
           F.id.player!=P.participant.player||F.id.pawnGeneration!=P.participant.generation||
           F.capsule!=P.participant.capsule.id||F.revision!=P.revision||
           !P.bound||!(F.activation==P.bound->id)||D.Remote.connection.epoch!=Epoch)return false;
        // Server maps the peer report to its own immutable pin. This RPC
        // is not independent proof of remote execution or authorization.
        D.Presented=F;
        UE_LOG(LogGP020C,Display,TEXT("J3H_PREPARED_PRESENT_ACK epoch=%llu serial=%llu capsule=%llu revision=%llu"),
            (unsigned long long)Epoch,(unsigned long long)Serial,(unsigned long long)F.capsule,(unsigned long long)F.revision);
        return true;
    }
    // A real, current owner-side boundary witness. No snapshot from the
    // earlier RPC is used as the current spawn pose or common frame.
    bool CheckPresentedBoundary(const APWGv3SandboxGameState& GS,int32 NativeFrame,
            FPawn32& V,d32::PawnAdmission& A){
        using namespace d32::terrain::j3;
        if(!AttachedPrepared||AttachedPrepared->Cancelled||!AttachedPrepared->Presented||
           !AttachedPreparedMatches(GS)||!AttachedMoverBoundary(false)||
           NativeFrame<0||int64_t(NativeFrame)!=Clock->nextNative()||
           std::chrono::steady_clock::now()>=AttachedPrepared->Pin.deadline)return false;
        const auto& D=*AttachedPrepared;const auto& P=D.Pin;
        if(!DescribePawn(D.Candidate.PlayerState.Get(),V,A)||!V.NativeIdentity||*V.NativeIdentity!=D.RemoteObjects||
           V.Controller!=D.Candidate.Controller||V.Pawn!=D.Candidate.Pawn||V.PlayerId!=D.Candidate.PlayerId||
           V.PawnEpoch!=D.Candidate.PawnEpoch||V.Key!=P.participant.capsule||
           !PreparedPawnQuarantined(V)||std::hypot(A.velocity.x,A.velocity.z)>3)return false;
        auto Expected=JoinAdmission::expect(*Joint);auto Topology=AuthorityRegistry();
        if(!Expected||!Topology||Expected->bound!=P.bound||Expected->revision!=P.revision||Expected->high!=P.high)return false;
        auto Fresh=JoinAdmission::prepareAttachedIdentity(*J3Members,*Joint,*Clock,std::move(*Topology),*Expected,uint64_t(V.PlayerId),A);
        return Fresh&&Fresh->player==P.participant.player&&Fresh->generation==P.participant.generation&&
            Fresh->capsule==P.participant.capsule&&Fresh->radius==P.participant.radius&&
            Fresh->half==P.participant.half&&Fresh->mass==P.participant.mass;
    }
    // StepDomain invokes this exactly once after a presented report. It
    // only consumes the confirmation gate, not the physical reservation.
    bool ConfirmPresentedBoundary(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        using namespace d32::terrain::j3;
        if(!AttachedPrepared||AttachedPrepared->Cancelled||!AttachedPrepared->Presented||AttachedPrepared->BoundaryConfirmed)return true;
        FPawn32 V;d32::PawnAdmission A;
        if(!CheckPresentedBoundary(GS,NativeFrame,V,A)){CancelAttachedPrepared();return true;}
        auto& D=*AttachedPrepared;const auto& P=D.Pin;
        if(!JoinAdmission::confirmPrepared(*J3Members,{P.participant.player,P.participant.generation,P.participant.capsule},
                P.serial,D.Presented->activation)){CancelAttachedPrepared();return true;}
        D.BoundaryConfirmed=true;
        // Exact completed common tick and independently observed pawn.
        // Prepare only; actor pump delivers immutable bytes to this owner.
        auto Expected=JoinAdmission::expect(*Joint);auto Registry=AuthorityRegistry();
        if(!Expected||!Registry){CancelAttachedPrepared();return true;}
        auto Pair=JoinAdmission::prepareAttachedPairOffer(*J3Members,*Joint,*Clock,std::move(*Registry),*Expected,A);
        auto Bytes=Pair?d32::wire::encode(*Pair,d32::wire::Profile::Attached):std::nullopt;
        if(!Pair||!Bytes||Pair->seed.frame>uint64_t(MAX_int32)||
           !npSyntax(*Pair,{int32(Epoch),int32(Pair->seed.frame),int32(Pair->seed.revision),
              int32(Pair->seed.geometryRevision),int32(Pair->seed.nativeOrigin),int32(P.participant.capsule.id),true},
              d32::wire::Profile::Attached)){CancelAttachedPrepared();return true;}
        FPWGv3J3PreparedPairOffer Offer;
        Offer.Serial=int64(P.serial);Offer.Frame=int32(Pair->seed.frame);
        Offer.Receipt.Append(Bytes->data(),int32(Bytes->size()));
        if(!Offer.Valid()){CancelAttachedPrepared();return true;}
        D.PairOffer=std::move(Offer);
        UE_LOG(LogGP020C,Display,TEXT("J3H_PREPARED_BOUNDARY_CONFIRMED serial=%llu native=%d"),
            (unsigned long long)P.serial,NativeFrame);
        return true;
    }
    // One directed dispatch after the completed owner boundary. Never
    // send from the Mover/NP callback, never regenerate on missing ACK.
    void PumpPreparedPairOffer(const APWGv3SandboxGameState& GS){
        if(!AttachedPrepared||AttachedPrepared->Cancelled||!AttachedPrepared->BoundaryConfirmed||
           !AttachedPrepared->PairOffer||AttachedPrepared->PairOfferSent)return;
        auto& D=*AttachedPrepared;
        if(!AttachedPreparedMatches(GS)||!D.Presented||!D.Transfer||!D.Transfer->complete()||
           std::chrono::steady_clock::now()>=D.Pin.deadline){CancelAttachedPrepared();return;}
        auto* PC=Cast<APWGv3SandboxController>(D.Candidate.Controller.Get());
        if(!PC||!D.PairOffer->Valid()){CancelAttachedPrepared();return;}
        D.PairOfferSent=true;
        PC->ClientJ3PreparedPair(*D.PairOffer);
    }
    // Exact staged ACK only for the immutable offer retained by the
    // authoritative common-tick producer.
    bool AckPreparedPairStaged(const APWGv3SandboxGameState& GS,APWGv3SandboxController& PC,const FPWGv3J3PreparedPairTag& Tag){
        if(!AttachedPrepared||AttachedPrepared->Cancelled||!AttachedPrepared->BoundaryConfirmed||
           !AttachedPrepared->Presented||!AttachedPrepared->OfferedContract||!AttachedPrepared->PairOffer||
           !AttachedPrepared->PairOfferSent||AttachedPrepared->PairStaged||
           AttachedPrepared->Candidate.Controller.Get()!=&PC||!AttachedPreparedMatches(GS)||
           std::chrono::steady_clock::now()>=AttachedPrepared->Pin.deadline)return false;
        auto& D=*AttachedPrepared;const auto& O=*D.PairOffer;
        if(!Tag.Valid()||!O.Valid()||uint64_t(Tag.Serial)!=D.Pin.serial||!(Tag==PreparedPairTag32(O)))return false;
        // Recheck retained full descriptor and exact canonical geometry; a
        // hash echo cannot bless an invalid or foreign candidate receipt.
        try{
            namespace C=d32::terrain::j3;
            const auto& V=*D.OfferedContract;const auto& F=V.Field;
            C::Roster R{J3Members->host(),D.Pin.participant};
            C::FixedProfile Profile(F.id,std::make_shared<const C::AttachedAdmission>(V.Original),
                d32::wire::Profile::Attached,d32::wire::Profile::Attached);
            auto P=Profile.decode(std::span<const uint8_t>(O.Receipt.GetData(),size_t(O.Receipt.Num())),R);
            auto Closure=C::GeometryClosure::deriveVerified(D.Pin.bound);
            if(!P||!Closure||!Closure->matches(*P)||!V.Original.geometry(*P,*Closure)||
               P->seed.frame!=uint64_t(Tag.Frame)||P->seed.revision!=D.Pin.revision+1||
               P->seed.high!=D.Pin.participant.capsule.id||P->seed.nativeOrigin!=Clock->origin())return false;
        }catch(...){return false;}
        D.PairStaged=true;return true; // peer report, never a native commit
    }
    // Single verified native admission boundary; CP28 owns cancellation,
    // CP29 owns final aligned receipt, CP30 owns final adoption. No call
    // may bypass the original registry or owned quarantine.
    d32::terrain::j3::JoinResult AdmitPresentedAtBoundary(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        using namespace d32::terrain::j3;
        if(!AttachedPrepared||!AttachedPrepared->BoundaryConfirmed||!AttachedPrepared->PairStaged||
           !AttachedPrepared->PairOffer||!AttachedPrepared->OfferedContract||!AttachedPrepared->OwnsQuarantine||!AttachedPrepared->J2Cut)return JoinResult::Rejected;
        FPawn32 V;d32::PawnAdmission A;
        if(!CheckPresentedBoundary(GS,NativeFrame,V,A)){CancelAttachedPrepared();return JoinResult::Rejected;}
        auto Expected=JoinAdmission::expect(*Joint);auto Topology=AuthorityRegistry();auto Bundle=Joint->bundle();
        if(!Expected||!Topology||!Bundle){CancelAttachedPrepared();return JoinResult::Rejected;}
        auto& D=*AttachedPrepared;
        // A staged packet is not the current live frame. Re-run precisely
        // the same native/canonical preflight at the real commit boundary
        // BEFORE mutation; require the unchanged structural identity.
        auto Current=JoinAdmission::prepareAttachedPairOffer(*J3Members,*Joint,*Clock,*Topology,*Expected,A);
        auto Prior=d32::wire::decode(std::span<const uint8_t>(D.PairOffer->Receipt.GetData(),size_t(D.PairOffer->Receipt.Num())),
            d32::wire::Profile::Attached);
        if(!Current||!Prior||Current->geometry!=Prior->geometry||Current->assembly!=Prior->assembly||
           Current->seed.epoch!=Prior->seed.epoch||Current->seed.revision!=Prior->seed.revision||
           Current->seed.high!=Prior->seed.high||Current->seed.nativeOrigin!=Prior->seed.nativeOrigin||
           Current->seed.frame<Prior->seed.frame){CancelAttachedPrepared();return JoinResult::Rejected;}
        // All allocation and identity checks precede the one actual native
        // join. CP17 consumes the exact reservation before native mutation.
        // Retain genuine originally sent contract and tag before native
        // mutation; allocation failure is still a reservation-only denial.
        std::optional<PWGv3J3UE::FPreparedClientContract> SavedOffer;
        FPWGv3J3PreparedPairTag SavedTag;
        try{
            SavedOffer=D.OfferedContract;SavedTag=PreparedPairTag32(*D.PairOffer);
            Pawns.Reserve(2);
        }catch(...){CancelAttachedPrepared();return JoinResult::Rejected;}
        std::vector<d32::Event> Events;
        const auto Result=JoinAdmission::admitAttachedBoundary(*J3Members,*Joint,*Clock,std::move(*Topology),
            *Expected,D.Pin.participant,A,Events);
        if(Result!=JoinResult::Admitted){CancelAttachedPrepared();return Result;}
        Pawns.Add(V);
        AttachedDormant.emplace(FAttachedDormant{D.Registry,D.Host,D.Remote,D.HostObjects,D.RemoteObjects,D.Net,
            Bundle,D.Pin.participant,Expected->frame,Expected->revision+1,D.Pin.participant.capsule.id,NativeFrame,D.Pin.deadline,{},{}});
        AttachedDormant->PairTag=SavedTag;
        AttachedDormant->OriginalPreparedOffer=std::move(SavedOffer);
        AttachedDormant->OwnsQuarantine=D.OwnsQuarantine;
        AttachedDormant->J2Cut.emplace(std::move(*D.J2Cut));
        AttachedPrepared.reset();
        return JoinResult::Admitted; // still Joining, never Pair/NP activation
    }
    // Quarantine may retain the exact old UE actors after native solver
    // retirement. No other actor/channel is tolerated, no seed authorizes
    // an input or a replacement reservation.
    bool JoiningCancellationContext(const APWGv3SandboxGameState& GS)const{
        using namespace d32::terrain::j3;
        if(!IsInGameThread()||!AttachedDormant||!AttachedDormant->PairTag||!J3Members||!Joint||!Clock||
           !Session||!Solver||J3Peer||AttachedLogout||AttachedPrepared||!Clock->healthy()||!Joint->healthy()||
           !Joint->interactive()||Joint->busy()||!Clock->attachedOccupied()||Clock->attachedPending()||
           !GS.HasAuthority()||GS.GetNetMode()!=NM_ListenServer||!GS.bFixtureReady||uint64_t(GS.ReadyEpoch)+1!=Epoch)return false;
        const auto& D=*AttachedDormant;const auto* H=AttachedHost();auto* W=GS.GetWorld();auto* Net=W?W->GetNetDriver():nullptr;
        if(!H||!H->NativeIdentity||*H->NativeIdentity!=D.HostObjects||!Net||Net!=D.Net.Get()||Net->ServerConnection||
           !D.Registry||!D.PairTag->Valid()||D.Fresh.capsule.epoch!=Epoch||D.Host.connection.epoch!=Epoch||
           D.Remote.connection.epoch!=Epoch||D.Host.connection==D.Remote.connection||
           !D.Bundle||Joint->bundle()!=D.Bundle||!GS.PlayerArray.Contains(H->PlayerState.Get())||
           !Solver->bindingValid(H->Key)||Solver->highWater()!=D.High||Session->tick()!=Clock->tick())return false;
        const auto HP=D.Registry->observe(D.Host.connection,D.HostObjects);
        if(!HP||*HP!=D.Host)return false;
        const FPawn32* R=D.Retired?&D.RetiredPawn:Pawns.FindByPredicate([](const FPawn32& X){return !X.bLocal;});
        if(!R||!R->NativeIdentity||*R->NativeIdentity!=D.RemoteObjects||R->bLocal||R->Key!=D.Fresh.capsule||
           uint64_t(R->PlayerId)!=D.Fresh.player||uint64_t(R->PawnEpoch)!=D.Fresh.generation)return false;
        if(D.Retired){
            if(!D.CancelRequested||J3Members->phase()!=MembershipPhase::HostOnly||Pawns.Num()!=1||
               !PendingRetire.empty()||Clock->admissionPending()||Session->members().size()!=1||
               Session->members().front()!=H->Key||Solver->valid(R->Key)||Session->rev()!=D.Revision+1||
               !J3Members->isRemote(D.Fresh.player,D.Fresh.generation,R->Key))return false;
        }else{
            if(Pawns.Num()!=2||Session->members().size()!=2||Session->members()[0]!=H->Key||
               Session->members()[1]!=R->Key||Session->rev()!=D.Revision||!Solver->bindingValid(R->Key)||
               !Clock->admissionPending(R->Key))return false;
            if(J3Members->phase()==MembershipPhase::Joining){
                if(!PendingRetire.empty()||!JoinAdmission::matchesAttachedJoiningReservation(*J3Members,
                   {D.Fresh.player,D.Fresh.generation,R->Key},uint64_t(D.PairTag->Serial),D.Bundle->bound,D.Revision,D.High))return false;
            }else if(J3Members->phase()!=MembershipPhase::Departing||!D.CancelRequested||
                     PendingRetire.size()!=1||PendingRetire.front()!=R->Key||
                     !J3Members->isRemote(D.Fresh.player,D.Fresh.generation,R->Key))return false;
        }
        // Native cleanup may be asynchronous. Only this incarnation may
        // linger; any still live actor remains collision-disabled/no input.
        for(const auto& Conn:Net->ClientConnections)
            if(!Conn||PWGv3J3UE::FWeakNativeObject(Conn.Get())!=D.RemoteObjects.connection||
               Conn->GetDriver()!=Net||!Conn->Children.IsEmpty())return false;
        for(const auto& PS:GS.PlayerArray)
            if(!PS||(PS.Get()!=H->PlayerState.Get()&&PWGv3J3UE::FWeakNativeObject(PS.Get())!=D.RemoteObjects.playerState))return false;
        int Hosts=0;
        for(FConstPlayerControllerIterator It=W->GetPlayerControllerIterator();It;++It){
            if(It->Get()==H->Controller.Get())++Hosts;
            else if(PWGv3J3UE::FWeakNativeObject(It->Get())!=D.RemoteObjects.controller)return false;
        }
        if(Hosts!=1)return false;
        if(auto* PC=Cast<APWGv3SandboxController>(D.RemoteObjects.controller.Object.Get())){
            if(PC->GetWorld()!=W||!PC->HasAuthority()||PC->IsLocalController()||
               (PC->GetNetConnection()&&PWGv3J3UE::FWeakNativeObject(PC->GetNetConnection())!=D.RemoteObjects.connection)||
               (PC->GetPawn()&&(!PC->IsMoveInputIgnored()||
                PWGv3J3UE::FWeakNativeObject(PC->GetPawn().Get())!=D.RemoteObjects.pawn)))return false;
        }
        if(auto* P=Cast<APawn>(D.RemoteObjects.pawn.Object.Get())){
            if(P->GetWorld()!=W||!P->HasAuthority()||P->GetActorEnableCollision()||
               (P->GetController()&&PWGv3J3UE::FWeakNativeObject(P->GetController())!=D.RemoteObjects.controller))return false;
            TArray<UPrimitiveComponent*> Parts;P->GetComponents(Parts);
            for(auto* Part:Parts)if(!Part||Part->IsSimulatingPhysics())return false;
        }
        return true;
    }
    bool JoiningChannelDeparted()const{
        if(!AttachedDormant||!AttachedDormant->PairTag)return false;
        const auto& D=*AttachedDormant;auto* Net=D.Net.Get();
        if(!Net||Net->ServerConnection)return false;
        auto* Conn=Cast<UNetConnection>(D.RemoteObjects.connection.Object.Get());
        if(!Conn)return Net->ClientConnections.IsEmpty();
        // A live connection on another driver is NOT proof of logout.
        if(Conn->GetDriver()&&Conn->GetDriver()!=Net)return false;
        return Conn->IsClosingOrClosed()&&
            (Net->ClientConnections.IsEmpty()||Net->ClientConnections.Contains(Conn));
    }
    bool RequestJoiningCancellation(const APWGv3SandboxGameState& GS){
        if(!AttachedDormant||!AttachedDormant->PairTag||!JoiningCancellationContext(GS))return false;
        auto& D=*AttachedDormant;
        if(D.CancelRequested)return true;
        if(!JoiningChannelDeparted()&&std::chrono::steady_clock::now()<D.Deadline)return false;
        // Exact registry row was retained at admission; revoke just this
        // incarnation once. Reject all subsequent stage/commit/ACK use.
        if(!D.Registry->close(D.Remote.connection,D.RemoteObjects.connection))return false;
        D.CancelRequested=true;D.J2Cut.reset();D.LiveRemote.reset();D.Offer.reset();D.Installed.reset();
        D.AlignedReceipt.reset();D.AlignedAuthorityWitnesses.clear();
        // Keep only the already captured HOST receipt for the current
        // completed frame, if Logout arrived before its Mover writer.
        UE_LOG(LogGP020C,Display,TEXT("J3H_JOINING_CANCEL_REQUEST serial=%lld epoch=%llu capsule=%llu"),
            D.PairTag->Serial,(unsigned long long)Epoch,(unsigned long long)D.Fresh.capsule.id);
        return true;
    }
    bool PollJoiningCancellation(const APWGv3SandboxGameState& GS){
        if(!AttachedDormant||!AttachedDormant->PairTag)return true;
        auto& D=*AttachedDormant;
        if(D.Retired){
            if(!JoiningCancellationContext(GS))return false;
            if(AttachedHostAlone(GS)&&!D.RemoteObjects.controller.Object.IsValid()&&
               !D.RemoteObjects.playerState.Object.IsValid()&&!D.RemoteObjects.pawn.Object.IsValid()){
                auto* Conn=Cast<UNetConnection>(D.RemoteObjects.connection.Object.Get());
                if(!Conn||(!Conn->GetDriver()&&!Conn->OwningActor&&!Conn->PlayerController&&Conn->IsClosingOrClosed()))
                    AttachedDormant.reset();
            }
            return true;
        }
        if(D.CancelRequested)return JoiningCancellationContext(GS);
        if(JoiningChannelDeparted()||std::chrono::steady_clock::now()>=D.Deadline)
            return RequestJoiningCancellation(GS);
        return true;
    }
    void CloseCancelledJoiningConnection(const APWGv3SandboxGameState& GS){
        if(!AttachedDormant||!AttachedDormant->CancelRequested||AttachedDormant->CloseRequested||
           !JoiningCancellationContext(GS))return;
        auto& D=*AttachedDormant;
        auto* Conn=Cast<UNetConnection>(D.RemoteObjects.connection.Object.Get());
        auto* PC=Cast<APWGv3SandboxController>(D.RemoteObjects.controller.Object.Get());
        auto* Net=D.Net.Get();
        if(!Conn||!PC||!Net||Conn->GetDriver()!=Net||!Net->ClientConnections.Contains(Conn)||
           Conn->IsClosingOrClosed()||PC->GetNetConnection()!=Conn||Conn->OwningActor.Get()!=PC||
           !Conn->Children.IsEmpty())return;
        D.CloseRequested=true;Conn->Close(); // actor pump only; exact remote
    }
    bool BeginJoiningRetirement(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        using namespace d32::terrain::j3;
        if(!AttachedDormant||!AttachedDormant->CancelRequested||AttachedDormant->Retired||
           !JoiningCancellationContext(GS)||!PendingRetire.empty()||int64_t(NativeFrame)!=Clock->nextNative())return false;
        auto& D=*AttachedDormant;
        // Host's real preceding output must be coherent. The initial
        // admission boundary may still have the seed-free host output.
        if(!(Session->tick()==D.Before?AttachedMoverBoundary(false):AttachedMoverBoundary(true)))return false;
        const auto* R=Pawns.FindByPredicate([](const FPawn32& X){return !X.bLocal;});
        if(!R||RetiredJoiningControllers.Num()>=64)return false;
        // Allocate before queuing the one structural departure.
        PendingRetire.reserve(1);RetiredJoiningControllers.Reserve(64);
        D.RetiredPawn=*R;
        if(!JoinAdmission::cancelAttachedJoining(*J3Members,*Joint,*Clock,
             {D.Fresh.player,D.Fresh.generation,D.Fresh.capsule},uint64_t(D.PairTag->Serial)))return false;
        PendingRetire.push_back(D.Fresh.capsule);RetiredJoiningControllers.AddUnique(D.RemoteObjects.controller);
        return true;
    }
    bool IsRetiredJoiningPawn(UMoverComponent& M,const FPWGv3D32SyncState* Prior)const{
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(J2RetiredNativePawn(M,Prior))return true;
#endif
        if(!AttachedDormant||!AttachedDormant->PairTag)return false;
        const auto& D=*AttachedDormant;auto* P=Cast<APawn>(M.GetOwner());
        auto* GS=M.GetWorld()?M.GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
        if(!D.CancelRequested&&!JoiningChannelDeparted()&&std::chrono::steady_clock::now()<D.Deadline)return false;
        if(!GS||!P||PWGv3J3UE::FWeakNativeObject(P)!=D.RemoteObjects.pawn||!P->HasAuthority()||
           P->IsLocallyControlled()||IsMember(P)==D.Retired||M.IsBackendAsync()||
           !PWGv3PhysicsRuntime::IsInstalled(M)||M.OnPostMovement.IsBound()||
           M.PersistentSyncStateDataTypes.ContainsByPredicate([](const FMoverDataPersistence& E){
               return E.RequiredType==FPWGv3D32SyncState::StaticStruct();})||
           !JoiningCancellationContext(*GS))return false;
        // Only this cancelled member's exact previous authority seed may
        // be stripped; never consume host/foreign/new-generation authority.
        return !Prior||(Prior->Valid()&&Prior->ProtocolVersion==5&&Prior->bAuthorityBundle&&
            uint64_t(Prior->Epoch)==Epoch&&uint64_t(Prior->OwnId)==D.Fresh.capsule.id&&
            uint64_t(Prior->Revision)==D.Revision&&Prior->NativeOrigin==Clock->origin()&&
            uint64_t(Prior->GeometryRevision)==D.Bundle->bound->id.content.geometryRevision&&
            uint64_t(Prior->Frame)>D.Before&&uint64_t(Prior->Frame)<=Session->tick()&&
            (!D.Retired||uint64_t(Prior->Frame)<D.RetiredFrame));
    }
    bool AttachedDormantMatches(const APWGv3SandboxGameState& GS,bool checkDeadline=true)const{
        using namespace d32::terrain::j3;
        if(!IsInGameThread()||!AttachedDormant||!Joint||!Clock||!Session||!Solver||!J3Members||J3Peer||AttachedLogout||
           J3Members->phase()!=MembershipPhase::Joining||!Clock->healthy()||!Joint->healthy()||
           Pawns.Num()!=2||!PendingRetire.empty()||!GS.HasAuthority()||!GS.bFixtureReady||
           uint64_t(GS.ReadyEpoch)+1!=Epoch||GS.GetNetMode()!=NM_ListenServer)return false;
        const auto& D=*AttachedDormant;
        if(D.CancelRequested||D.Retired)return false;
        const auto* H=AttachedHost();const auto* R=Pawns.FindByPredicate([](const FPawn32& X){return !X.bLocal;});
        auto* HPC=H?Cast<APWGv3SandboxController>(H->Controller.Get()):nullptr;
        auto* RPC=R?Cast<APWGv3SandboxController>(R->Controller.Get()):nullptr;
        auto* Net=GS.GetWorld()?GS.GetWorld()->GetNetDriver():nullptr;
        auto* Conn=RPC?RPC->GetNetConnection():nullptr;
        if(!D.Registry||!H||!R||!HPC||!RPC||!R->NativeIdentity||!H->NativeIdentity||!J3NativeMatches(*R)||
           *H->NativeIdentity!=D.HostObjects||*R->NativeIdentity!=D.RemoteObjects||!RPC->IsMoveInputIgnored()||
           HPC->GetWorld()!=GS.GetWorld()||RPC->GetWorld()!=GS.GetWorld()||
           !Net||Net!=D.Net.Get()||Net->ServerConnection||!Conn||Conn->IsClosingOrClosed()||Conn->GetDriver()!=Net||
           Net->ClientConnections.Num()!=1||Net->ClientConnections[0].Get()!=Conn||
           GS.PlayerArray.Num()!=2||!GS.PlayerArray.Contains(H->PlayerState.Get())||!GS.PlayerArray.Contains(R->PlayerState.Get())||
           R->Key!=D.Fresh.capsule||uint64_t(R->PlayerId)!=D.Fresh.player||uint64_t(R->PawnEpoch)!=D.Fresh.generation||
           D.Fresh.capsule.epoch!=Epoch||!Clock->admissionPending(R->Key)||Solver->valid(J3Members->remote().capsule)||
           !Solver->bindingValid(H->Key)||!Solver->bindingValid(R->Key)||
           Session->members().size()!=2||Session->members()[0]!=H->Key||Session->members()[1]!=R->Key||
           Session->rev()!=D.Revision||Solver->highWater()!=D.High||Joint->bundle()!=D.Bundle||
           Session->tick()!=Clock->tick()||Session->tick()<D.Before||
           (!D.PairTag&&Session->tick()>D.Before+1)||
           (checkDeadline&&std::chrono::steady_clock::now()>=D.Deadline))return false;
        if(D.PairTag&&(!D.OwnsQuarantine||!D.OriginalPreparedOffer||!OwnedJoiningQuarantine(*R)||
           !JoinAdmission::matchesAttachedJoiningReservation(*J3Members,
            {D.Fresh.player,D.Fresh.generation,D.Fresh.capsule},uint64_t(D.PairTag->Serial),
            D.Bundle->bound,D.Revision,D.High)))return false;
        auto HP=D.Registry->observe(D.Host.connection,*H->NativeIdentity),RP=D.Registry->observe(D.Remote.connection,*R->NativeIdentity);
        return HP&&RP&&*HP==D.Host&&*RP==D.Remote&&(!D.Offer||D.Offer->MatchesOwners(*D.Registry,*HPC,*RPC));
    }
    // CP26 staged tag is not live authority. Obtain exact completed
    // receipts independently from the original live world each tick.
    bool PublishLivePreparedJoining(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        using namespace d32::terrain::j3;
        // A deadline crossed DURING this synchronous tick does not
        // invalidate its actual physical receipt. The next boundary cancels.
        if(!AttachedDormantMatches(GS,false)||!AttachedDormant->PairTag||
           int64_t(NativeFrame)+1!=Clock->nextNative())return false;
        auto& D=*AttachedDormant;const auto* H=AttachedHost();auto Registry=AuthorityRegistry();
        const auto* C=Joint->selectedAttached();
        if(!H||!Registry||!C||!HPresentation)return false;
        auto Remote=JoinAdmission::captureAttachedJoining(*J3Members,*Joint,*Clock,*Registry,D.Fresh.player);
        auto Host=JoinAdmission::captureAttachedJoining(*J3Members,*Joint,*Clock,std::move(*Registry),uint64_t(H->PlayerId));
        if(!Remote||!Host||Remote->seed.frame!=Session->tick()||Host->seed.frame!=Remote->seed.frame||
           Remote->seed.frame<uint64_t(D.PairTag->Frame)||Remote->geometry!=Host->geometry||
           Remote->assembly!=Host->assembly)return false;
        const auto& S=Host->seed;
        if(!HPresentation->Publish(S,{S.epoch,S.frame,S.revision,S.geometryRevision,S.originId,C->group.id,
            C->binding.generation,C->semanticFeature,S.ownPlayer,S.nativeOrigin},d32::topology::Assembly::HybridPendulum))return false;
        D.LiveHost=std::move(Host);D.LiveRemote=std::move(Remote);return true;
    }
    // Actual pending NP outputs of both writers. Observe on actor pump
    // and at the next common boundary before replacing the live receipt.
    // No RPC dispatch from a native simulation callback.
    std::optional<FPWGv3J3PreparedPairTag> ObserveLivePreparedOutput(const APWGv3SandboxGameState& GS){
        if(!AttachedDormantMatches(GS))return {};
        auto& D=*AttachedDormant;
        if(!D.PairTag||!D.LiveRemote||Session->tick()>uint64_t(MAX_int32)||
           std::chrono::steady_clock::now()>=D.Deadline||!AttachedMoverBoundary(true))return {};
        const auto* R=Pawns.FindByPredicate([](const FPawn32& X){return !X.bLocal;});
        auto* P=R?R->Pawn.Get():nullptr;
        auto* PC=R?Cast<APWGv3SandboxController>(R->Controller.Get()):nullptr;
        auto* M=P?P->FindComponentByClass<UMoverComponent>():nullptr;
        auto* L=P?P->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
        FMoverSyncState Pending;
        if(!R||!P||!PC||!M||!L||M->IsBackendAsync()||!PWGv3PhysicsRuntime::IsInstalled(*M)||
           R->Key!=D.Fresh.capsule||R->CommittedFrame!=int32(Session->tick())||
           int64_t(R->LastNativeFrame)+1!=Clock->nextNative()||!L->ReadPendingSyncState(Pending))return {};
        const auto* Pose=Pending.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* Seed=Pending.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        const auto Actual=Solver->pose(R->Key);
        const auto Bytes=d32::wire::encode(*D.LiveRemote,d32::wire::Profile::Attached);
        if(!Pose||!Seed||!Bytes||!Seed->Valid()||Seed->ProtocolVersion!=5||!Seed->bAuthorityBundle||
           uint64_t(Seed->Epoch)!=Epoch||uint64_t(Seed->Frame)!=Session->tick()||
           uint64_t(Seed->Revision)!=D.Revision||Seed->NativeOrigin!=Clock->origin()||
           uint64_t(Seed->OwnId)!=R->Key.id||Seed->PendingTarget!=0||Seed->PendingJump!=0||Seed->bPendingActive||
           Seed->J3Topology.Num()!=int32(Bytes->size())||
           !std::equal(Bytes->begin(),Bytes->end(),Seed->J3Topology.GetData())||
           !Pose->GetLocation_WorldSpace().Equals(Vector32(Actual.p),.1)||
           !Pose->GetVelocity_WorldSpace().Equals(Vector32(Actual.v),.1)||
           !P->GetActorLocation().Equals(Vector32(Actual.p),.1))return {};
        const auto Tag=PreparedBytesTag32(D.PairTag->Serial,Seed->Frame,*Bytes);
        auto& H=D.AlignedAuthorityWitnesses;
        if(!H.empty()&&H.back().Frame>=Tag.Frame)
            return H.back()==Tag?std::optional<FPWGv3J3PreparedPairTag>(Tag):std::nullopt;
        if(H.size()>=2048)return {}; // never evict a valid outstanding witness
        try{H.push_back(Tag);}catch(...){return {};}
        return Tag;
    }
    void PumpLivePreparedCommit(const APWGv3SandboxGameState& GS){
        const auto Witness=ObserveLivePreparedOutput(GS);
        if(!Witness||!AttachedDormant||AttachedDormant->CommitSent)return;
        auto& D=*AttachedDormant;
        auto* PC=Cast<APWGv3SandboxController>(D.RemoteObjects.controller.Object.Get());
        if(!PC)return;
        D.CommitAuthorityFrame=Witness->Frame;D.CommitSent=true;
        PC->ClientJ3PreparedPairCommit(*D.PairTag,D.CommitAuthorityFrame);
        UE_LOG(LogGP020C,Display,TEXT("J3H_PREPARED_LIVE_COMMIT serial=%lld offer=%d actual=%d"),
            D.PairTag->Serial,D.PairTag->Frame,D.CommitAuthorityFrame);
    }
    // Final client report is NOT an independent remote attestation.
    // The source is this exact authenticated channel and a retained actual
    // server-writer witness, never client-supplied identity or topology.
    bool AckPreparedAligned(const APWGv3SandboxGameState& GS,APWGv3SandboxController& PC,
                            const FPWGv3J3PreparedAlignedReceipt& Receipt){
        if(!AttachedDormant||!AttachedDormant->PairTag||
           PWGv3J3UE::FWeakNativeObject(&PC)!=AttachedDormant->RemoteObjects.controller){
            UE_LOG(LogGP020C,Display,TEXT("J3H_ALIGNED_ACK_REJECT no_matching_owner"));return false;
        }
        auto& D=*AttachedDormant;
        if(D.CancelRequested||D.Retired||JoiningChannelDeparted()||std::chrono::steady_clock::now()>=D.Deadline){
            UE_LOG(LogGP020C,Display,TEXT("J3H_ALIGNED_ACK_REJECT disconnected_or_expired"));
            return false; // CP28 cancellation owns all physics
        }
        if(!Receipt.Valid()||!D.CommitSent||!AttachedDormantMatches(GS)||
           !(Receipt.Offer==*D.PairTag)||uint64_t(Receipt.Epoch)!=Epoch||
           uint64_t(Receipt.Generation)!=D.Fresh.generation||uint64_t(Receipt.Capsule)!=D.Fresh.capsule.id||
           uint64_t(Receipt.Revision)!=D.Revision||Receipt.NativeOrigin!=Clock->origin()||
           uint64_t(Receipt.Transaction)!=D.Bundle->bound->id.content.nextTx||
           Receipt.Authority.Frame<D.CommitAuthorityFrame||uint64_t(Receipt.Authority.Frame)>Session->tick()){
            UE_LOG(LogGP020C,Display,TEXT("J3H_ALIGNED_ACK_REJECT stale_or_foreign"));
            return false;
        }
        if(D.AlignedReceipt){
            const bool Same=*D.AlignedReceipt==Receipt;
            UE_LOG(LogGP020C,Display,TEXT("J3H_ALIGNED_ACK_REPEAT same=%d"),int32(Same));
            return Same;
        }
        const auto& H=D.AlignedAuthorityWitnesses;
        if(std::find(H.begin(),H.end(),Receipt.Authority)==H.end()){
            UE_LOG(LogGP020C,Display,TEXT("J3H_ALIGNED_ACK_REJECT no_live_writer_witness"));
            return false;
        }
        D.AlignedReceipt=Receipt;
        UE_LOG(LogGP020C,Display,TEXT("J3H_ALIGNED_ACK serial=%lld authority=%d output=%d"),
            D.PairTag->Serial,Receipt.Authority.Frame,Receipt.Output.Frame);
        // Keep Joining, remote neutral, no peer creation or activation.
        return true;
    }
    // A retained valid ACK still needs fresh server ownership and
    // actual common boundary output before any adoption.
    bool PreparedAlignedForAdoption(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        if(!AttachedDormant||!AttachedDormant->AlignedReceipt||!AttachedDormantMatches(GS)||
           int64_t(NativeFrame)!=Clock->nextNative())return false;
        const auto& D=*AttachedDormant;const auto& Ack=*D.AlignedReceipt;
        return D.CommitSent&&D.PairTag&&Ack.Offer==*D.PairTag&&
            std::find(D.AlignedAuthorityWitnesses.begin(),D.AlignedAuthorityWitnesses.end(),Ack.Authority)!=D.AlignedAuthorityWitnesses.end()&&
            bool(ObserveLivePreparedOutput(GS));
    }
    // All operations that can reject or allocate precede the single
    // membership commit. Missing/stale evidence leaves Joining intact;
    // CP28 retains exclusive ownership of disconnect/timeout retirement.
    bool TryAdoptPreparedAtBoundary(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        using namespace d32::terrain::j3;
        if(!PreparedAlignedForAdoption(GS,NativeFrame))return false;
        auto& D=*AttachedDormant;
        if(!D.OriginalPreparedOffer||!D.OwnsQuarantine||!D.LiveRemote||!D.J2Cut||
           !VerifiedAttachedRegistry||D.Registry!=VerifiedAttachedRegistry||!VerifiedAttachedHost||
           *VerifiedAttachedHost!=D.Host.connection||VerifiedAttachedInitialRemote)return false;
        const auto* H=AttachedHost();const auto* R=Pawns.FindByPredicate([](const FPawn32& V){return !V.bLocal;});
        auto* HPC=H?Cast<APWGv3SandboxController>(H->Controller.Get()):nullptr;
        auto* RPC=R?Cast<APWGv3SandboxController>(R->Controller.Get()):nullptr;
        auto* Pawn=R?R->Pawn.Get():nullptr;
        if(!HPC||!RPC||!Pawn||!R||!OwnedJoiningQuarantine(*R))return false;
        std::optional<d32::topology::Registry> Registry;
        try{Registry=AuthorityRegistry();}catch(...){return false;}
        if(!Registry)return false;
        auto Peer=PWGv3J3UE::FAuthorityPeer::AdoptPrepared(*HPC,*RPC,D.Registry,D.Host,D.Remote,D.HostObjects,D.RemoteObjects,
            *D.OriginalPreparedOffer,*D.AlignedReceipt,*D.PairTag,D.Bundle->bound,*D.LiveRemote,J3Roster(),
            Session->tick(),Clock->origin(),D.Deadline);
        if(!Peer||!PreparedAlignedForAdoption(GS,NativeFrame)||!OwnedJoiningQuarantine(*R))return false;
        const auto RP=D.Registry->observe(D.Remote.connection,D.RemoteObjects);
        const auto& A=D.Bundle->bound->id;
        if(!RP||*RP!=D.Remote)return false;
        const j2owner::Scope Scope{{pwg::gp050::ExactIdentity(TCHAR_TO_UTF8(*GS.SessionId)),Epoch,
            A.content.request.fieldEpoch,D.Fresh.generation,uint64_t(D.PairTag->Serial)},*RP,D.Fresh.player,D.Fresh.capsule.id};
        const auto Checkpoint=D.J2Cut->seal(Scope,Joint->bundle()->bound,{},D.OriginalPreparedOffer->Field.activation,
            J1Active,*Clock,*Solver,NativeFrame,J3Roster(),*D.LiveRemote,d32::wire::Profile::Attached);
        if(!Checkpoint||!PreparedAlignedForAdoption(GS,NativeFrame))return false;
        // Exact owner, immutable offer, genuine ACK, fresh LIVE packet.
        // Consume pending membership only on the real common boundary.
        if(!JoinAdmission::finalizeAttachedPrepared(*J3Members,*Joint,*Clock,std::move(*Registry),
            {D.Fresh.player,D.Fresh.generation,D.Fresh.capsule},uint64_t(D.PairTag->Serial),
            D.Bundle->bound,D.Revision,D.High,*D.LiveRemote,NativeFrame))return false;
        const auto Serial=D.PairTag->Serial;
        UE_LOG(LogGP020C,Display,TEXT("GP050_J2_OWNER_CHECKPOINT serial=%lld tx=%llu frame=%llu output_native=%lld barrier_native=%lld bytes=%llu"),
            Serial,(unsigned long long)Checkpoint->field.content.nextTx,(unsigned long long)Checkpoint->frame,
            (long long)Checkpoint->nativeOutput,(long long)Checkpoint->nextNative,(unsigned long long)Checkpoint->authority.size());
        VerifiedAttachedInitialRemote=D.Remote.connection; // existing Pair logout ledger owner
        J3Peer=std::move(Peer);
        // Membership and peer are published before native callbacks. Only
        // release our own increment, never ResetIgnoreMoveInput or another
        // owner's quarantine. Collision was observed enabled at acquisition.
        D.OwnsQuarantine=false;AttachedDormant.reset();
        // Releasing this one input-stack increment does not clear other
        // ignore reasons. Both setters apply to the pinned actor only.
        RPC->SetIgnoreMoveInput(false);
        if(IsValid(Pawn))Pawn->SetActorEnableCollision(true);
        UE_LOG(LogGP020C,Display,TEXT("J3H_PREPARED_ADOPTED serial=%lld epoch=%llu frame=%llu"),
            Serial,(unsigned long long)Epoch,(unsigned long long)Session->tick());
        return true;
    }
    bool PrepareVerifiedAttachedOffer(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        if(!AttachedDormantMatches(GS))return AbortAttachedDormant(TEXT("offer_owner"));
        auto& D=*AttachedDormant;
        if(D.Offer||int64_t(NativeFrame)!=D.Native||Clock->nextNative()!=D.Native+1||Session->tick()!=D.Before+1)
            return AbortAttachedDormant(TEXT("offer_boundary"));
        const auto* H=AttachedHost();const auto* R=Pawns.FindByPredicate([](const FPawn32& X){return !X.bLocal;});
        auto* HPC=Cast<APWGv3SandboxController>(H->Controller.Get());auto* RPC=Cast<APWGv3SandboxController>(R->Controller.Get());
        auto Topology=AuthorityRegistry();
        if(!Topology||!R->bMissing||R->LastApplied!=d32::Input{R->Key,0,0,false})return AbortAttachedDormant(TEXT("offer_neutral"));
        auto Offer=PWGv3J3UE::FAuthorityPeer::PrepareAttachedDormant(*D.Registry,D.Host.connection,D.Remote.connection,
            *HPC,*RPC,*J3Members,*Joint,*Clock,std::move(*Topology));
        if(!Offer||!Offer->MatchesOwners(*D.Registry,*HPC,*RPC))return AbortAttachedDormant(TEXT("offer_prepare"));
        D.Offer.emplace(std::move(*Offer));
        UE_LOG(LogGP020C,Display,TEXT("J3H_DORMANT_OFFER_PREPARED epoch=%llu frame=%llu serial=1"),
            (unsigned long long)Epoch,(unsigned long long)Session->tick());
        return true; // prepared only; NOT sent/installed/ACKed/activated
    }
    // Existing owned RPC carries serial/tx only. Resolve the actor and all
    // identity/revision pins from the server's one retained dormant offer.
    // A transfer ACK is NOT gameplay or independent proof of client NP.
    bool AckAttachedDormantInstalled(APWGv3SandboxController& Controller,int64 Serial,int64 Transaction){
        if(!IsInGameThread()||!Controller.HasAuthority()||Controller.IsLocalController()||
           !AttachedDormant||Serial<=0||Transaction<=0)return false;
        const auto* GS=Controller.GetWorld()?Controller.GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
        if(!GS||!AttachedDormantMatches(*GS))return false;
        auto& D=*AttachedDormant;
        const auto* R=Pawns.FindByPredicate([](const FPawn32& X){return !X.bLocal;});
        if(!R||R->Controller.Get()!=&Controller||!D.Offer||!D.Offer->Transfer.complete()||
           !D.Offer->Transfer.attachedSnapshot()||D.Installed)return false;
        const auto& P=*D.Offer->Transfer.attachedSnapshot();
        const auto Ack=P.installPin();
        if(Ack.transfer!=D.Offer->Transfer.id()||Ack.transfer.serial!=uint64_t(Serial)||
           Ack.transfer.transaction!=uint64_t(Transaction)||Ack.transfer.domainEpoch!=Epoch||
           Ack.transfer.player!=D.Fresh.player||Ack.transfer.pawnGeneration!=D.Fresh.generation||
           Ack.capsule!=D.Fresh.capsule||Ack.revision!=D.Revision||Ack.frame!=D.Before+1||
           !(P.activation()==D.Bundle->bound->id))return false;
        D.Installed=Ack; // no activateJoined, no opening Pair or NP
        UE_LOG(LogGP020C,Display,TEXT("J3H_DORMANT_INSTALL_ACK epoch=%llu capsule=%llu revision=%llu frame=%llu"),
            (unsigned long long)Epoch,(unsigned long long)Ack.capsule.id,(unsigned long long)Ack.revision,(unsigned long long)Ack.frame);
        return true;
    }
    bool J3KnownPlayers(const APWGv3SandboxGameState& GS)const{
        if(!J3Members)return false;
        using Phase=d32::terrain::j3::MembershipPhase;
        const auto phase=J3Members->phase();
        if(phase==Phase::Closed)return false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(J2Pending&&phase==Phase::HostOnly)return J2ExactHostOnly(GS);
        if(J2Pending&&J2Pending->NativeAdmitted&&!J2Pending->GameplayReleased&&!J2Pending->RetirementQueued&&
           (phase==Phase::Joining||phase==Phase::Pair))return J2ExactNativePair(GS);
#endif
        if(bAttached&&phase==Phase::HostOnly)return Pawns.Num()==1&&PendingRetire.empty()&&AttachedHostContext(GS);
        if(bAttached&&phase==Phase::Joining)
            return AttachedDormant&&AttachedDormant->CancelRequested?JoiningCancellationContext(GS):AttachedDormantMatches(GS);
        if(bAttached&&phase==Phase::Departing&&AttachedDormant&&AttachedDormant->CancelRequested)
            return JoiningCancellationContext(GS);
        // Logout notification may precede PlayerArray removal. Only the exact
        // old PlayerState can linger; a different connection is not admitted.
        int host=0,remote=0;
        for(const auto& PS:GS.PlayerArray){
            if(!PS)return false;
            const auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.PlayerState.Get()==PS.Get();});
            if(V&&V->bLocal){++host;continue;}
            if((V&&!V->bLocal)||(phase!=Phase::Pair&&J3DepartedState.IsValid()&&J3DepartedState.Get()==PS.Get())){++remote;continue;}
            return false;
        }
        if(host!=1||remote>1)return false;
        return phase==Phase::Pair?(Pawns.Num()==2&&remote==1&&PendingRetire.empty()):
            phase==Phase::Departing?(Pawns.Num()==2&&PendingRetire.size()==1):(Pawns.Num()==1&&PendingRetire.empty());
    }
    bool AdmitReadyPlayers(const APWGv3SandboxGameState& GS){
        if(Joint)return bJ3?J3KnownPlayers(GS):PendingRetire.empty()&&GS.PlayerArray.Num()==Pawns.Num();
        if(!PendingRetire.empty())return true; // retirement barrier first
        TArray<APlayerState*> Players;for(const auto& PS:GS.PlayerArray)if(PS)Players.Add(PS.Get());
        Players.Sort([](const APlayerState& L,const APlayerState& R){return L.GetPlayerId()<R.GetPlayerId();});
        for(auto* PS:Players){
            if(Pawns.ContainsByPredicate([&](const FPawn32& V){return V.PlayerState.Get()==PS;}))continue;
            if(Pawns.Num()>=8||bNativeRequested)continue;
            FPawn32 V;d32::PawnAdmission Admission;
            if(!DescribePawn(PS,V,Admission)||Pawns.ContainsByPredicate([&](const FPawn32& X){return X.PlayerId==V.PlayerId;}))continue;
            std::vector<d32::Event> Events;
            if(!Clock->join(Admission,Events)){if(!Clock->healthy())return false;continue;}
            ++NextId;Pawns.Add(V);
            UE_LOG(LogGP020C,Display,TEXT("GP020D32_JOIN_BOUNDARY frame=%llu player_id=%d pawn_epoch=%d revision=%llu confirmed_events=%d"),(unsigned long long)Session->tick(),V.PlayerId,V.PawnEpoch,(unsigned long long)Session->rev(),int32(Events.size()));
        }
        return true;
    }
    // Existing primitive transport unchanged. Prepare real authority closure
    // before introducing a new wire version.
    std::optional<d32::topology::Registry> AuthorityRegistry(){
        d32::topology::Registry R;R.geometryRevision=1;R.originId=1;
        if(Joint)R.terrain=Terrain;
        else{
            if(Terrain.size()!=PrimitiveGeometry.segments.size()+PrimitiveGeometry.boxes.size())return {};
            R.terrain.assign(Terrain.begin(),Terrain.begin()+PrimitiveGeometry.segments.size());
            R.bodies.insert(R.bodies.end(),Terrain.begin()+PrimitiveGeometry.segments.size(),Terrain.end());
        }
        for(const auto& O:Objects){
            R.bodies.push_back(O.Key);
            // Only the traversal domain has the complete owner contract.
            // Legacy primitives and attached assemblies keep their original protocol.
            if(Joint&&!bAttached&&APWGv3DynamicPlayground::TraversalNPRequested()){
                if(!O.Owner||O.Owner->key!=O.Key)return {};
                R.objectOwners.push_back(*O.Owner);
            }
        }
        for(const auto& V:Pawns){
            if(V.PlayerId<=0||V.PawnEpoch<=0||(bJ3&&!J3NativeMatches(V)))return {};
            R.bodies.push_back(V.Key);
            R.members.push_back({uint64_t(V.PlayerId),uint64_t(V.PawnEpoch),V.Key,0,V.LastApplied,V.LastCommandFrame});
        }
        if(bNativeRequested){
            R.bodies.push_back(Anchor);R.joints={HingeA,HingeB};
            R.groups.push_back({Anchor.id,d32::topology::Assembly::NativePendulum,{Anchor,Rod,Bob},{HingeA,HingeB}});
        }
        return R;
    }
    bool NativeObjectReceiptMatches32(const d32::wire::Packet& Packet,uint64_t Recipient)const{
        const auto Mode=SelectedTraversalReceipt32();
        return Mode==d32::wire::TraversalReceipt::Version2Owners?
            NativeObjectContract&&NativeObjectContract->descriptor(Packet,J3Roster(),Recipient):
            !NativeObjectContract;
    }
    std::optional<d32::topology::Seed> CaptureAuthorityReceipt(const FPawn32& Own){
        auto R=AuthorityRegistry();if(!Clock||Own.PlayerId<=0||!R)return {};
        if(Joint){auto Packet=bAttached?Joint->captureSelected(std::move(*R),uint64_t(Own.PlayerId),J3Roster()):
            (F5?Joint->captureForNativeFrame(*Clock,Clock->nextNative()-1,std::move(*R),uint64_t(Own.PlayerId),SelectedTraversalReceipt32()):Joint->capture(std::move(*R),uint64_t(Own.PlayerId),SelectedTraversalReceipt32()));if(!Packet||!NativeObjectReceiptMatches32(*Packet,uint64_t(Own.PlayerId)))return {};return std::move(Packet->seed);}
        return d32::topology::AuthorityReceipt::capture(*Clock,*R,uint64_t(Own.PlayerId));
    }
    bool MakeSeed(const FPawn32& Own,FPWGv3D32SyncState& Seed){
        // Never encode or publish a one-member Attached receipt, even when
        // the authority receipt diagnostic flag is enabled.
        if(bAttached&&J3Members&&J3Members->phase()==d32::terrain::j3::MembershipPhase::HostOnly)return false;
        if(bAttached&&J3Members&&J3Members->phase()==d32::terrain::j3::MembershipPhase::Joining){
            if(!AttachedDormant||!AttachedDormant->PairTag)return false;
            const auto& D=*AttachedDormant;
            const auto& P=Own.bLocal?D.LiveHost:D.LiveRemote;
            // Captured once from the actual completed common tick, before
            // any native teardown. Only host may use its retained receipt
            // after cancellation; no remote transport/NP grant.
            if(!P||(!Own.bLocal&&D.CancelRequested)||P->seed.ownPlayer!=uint64_t(Own.PlayerId)||
               P->seed.epoch!=Epoch||P->seed.frame!=Session->tick()||P->seed.revision!=Session->rev()||
               P->seed.high!=Solver->highWater()||P->seed.nativeOrigin!=Clock->origin())return false;
            auto Bytes=d32::wire::encode(*P,d32::wire::Profile::Attached);
            if(!Bytes||Own.Key.id>uint64_t(MAX_int32))return false;
            Seed.ProtocolVersion=5;Seed.Epoch=int32(P->seed.epoch);Seed.Frame=int32(P->seed.frame);
            Seed.NativeOrigin=int32(P->seed.nativeOrigin);Seed.Revision=int32(P->seed.revision);
            Seed.GeometryRevision=int32(P->seed.geometryRevision);Seed.OwnId=int32(Own.Key.id);
            Seed.bAuthorityBundle=true;Seed.PendingTarget=Own.Input.targetX;Seed.PendingJump=Own.Input.jump;
            Seed.bPendingActive=Own.Input.active;
            if(!Own.bLocal&&(Seed.PendingTarget!=0||Seed.PendingJump!=0||Seed.bPendingActive))return false;
            Seed.J3Topology.Append(Bytes->data(),int32(Bytes->size()));return Seed.Valid();
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3D4AuthorityReceiptProbe"))){
            auto Receipt=CaptureAuthorityReceipt(Own);
            if(!Receipt){UE_LOG(LogGP020C,Error,TEXT("GP020D4_AUTHORITY_RECEIPT_REJECTED"));return false;}
            UE_LOG(LogGP020C,Display,TEXT("GP020D4_AUTHORITY_RECEIPT frame=%llu revision=%llu player=%llu terrain=%d bodies=%d joints=%d members=%d"),Receipt->frame,Receipt->revision,Receipt->ownPlayer,int32(Receipt->segments.size()),int32(Receipt->bodies.size()),int32(Receipt->joints.size()),int32(Receipt->members.size()));
        }
        if(Joint&&bJ3){
            const auto Profile=Joint->selectedProfile();
            if(Profile!=(bAttached?d32::wire::Profile::Attached:d32::wire::Profile::Legacy)||(bAttached&&(!J3Peer||!J3Peer->AttachedReady()||Clock->attachedPending())))return false;
            auto R=AuthorityRegistry();if(!R)return false;
            const auto Traversal=SelectedTraversalReceipt32();
            auto p=bAttached?Joint->captureSelected(std::move(*R),uint64_t(Own.PlayerId),J3Roster()):
                (F5?Joint->captureForNativeFrame(*Clock,Clock->nextNative()-1,std::move(*R),uint64_t(Own.PlayerId),Traversal):Joint->capture(std::move(*R),uint64_t(Own.PlayerId),Traversal));
            auto bytes=p&&NativeObjectReceiptMatches32(*p,uint64_t(Own.PlayerId))?d32::wire::encode(*p,Profile,Joint->transportProfile(),Traversal):std::nullopt;
            if(!bytes||p->seed.frame>uint64_t(MAX_int32)||p->seed.revision>uint64_t(MAX_int32)||
               p->seed.geometryRevision>uint64_t(MAX_int32)||Own.Key.id>uint64_t(MAX_int32))return false;
            Seed.ProtocolVersion=d32::terrain::j3::npProtocol(Profile,Joint->transportProfile(),Traversal);Seed.Epoch=int32(p->seed.epoch);Seed.Frame=int32(p->seed.frame);Seed.NativeOrigin=int32(p->seed.nativeOrigin);
            Seed.Revision=int32(p->seed.revision);Seed.GeometryRevision=int32(p->seed.geometryRevision);Seed.OwnId=int32(Own.Key.id);
            Seed.bAuthorityBundle=true;Seed.PendingTarget=Own.Input.targetX;Seed.PendingJump=Own.Input.jump;Seed.bPendingActive=Own.Input.active;
            if(d32::wire::hasActions(Traversal)&&Own.Input.traversal){
                const auto& A=Own.Input.traversal->state;
                Seed.PendingAstTransition=!A.ticket.active?FPWGv3D32SyncState::AstRelease:
                    A.ticket.lastTick==A.ticket.plan.startTick?FPWGv3D32SyncState::AstStart:FPWGv3D32SyncState::AstContinue;
            }
            Seed.J3Topology.Append(bytes->data(),int32(bytes->size()));
            if(!Seed.Valid())return false;
            if(R3Spec&&bR3NeutralStarted&&Joint->checkpointPairPending()&&!Own.bLocal){
                if(Seed.bPendingActive||Seed.PendingTarget!=0||Seed.PendingJump!=0||Seed.PendingAstTransition!=FPWGv3D32SyncState::AstNone)return false;
                const auto Tag=PreparedBytesTag32(1,Seed.Frame,*bytes);
                if(R3Emissions.empty()||R3Emissions.back().Tag!=Tag){
                    if(R3Emissions.size()>=256)R3Emissions.pop_front();
                    R3Emissions.push_back({Tag,*p});
                }
            }
            return true;
        }
        if(Joint||bNativeRequested||Objects.Num()!=4||Pawns.Num()<1)return false; // primitive closure only; never cut native joints
        Seed.Epoch=int32(Epoch);Seed.Frame=int32(Session->tick());Seed.NativeOrigin=int32(Clock->origin());Seed.Revision=int32(Session->rev());Seed.OwnId=int32(Own.Key.id);Seed.GeometryRevision=1;Seed.bAuthorityBundle=true;
        Seed.PendingTarget=Own.Input.targetX;Seed.PendingJump=Own.Input.jump;Seed.bPendingActive=Own.Input.active;
        auto Fill=[&](d32::Key K,FPWGv3D32BodySeed& B){auto V=Solver->pose(K);B.Id=int32(K.id);B.Position=Vector32(V.p);B.Velocity=Vector32(V.v);B.Mass=b2Body_GetMass(Solver->nativeBody(K));B.Angle=V.angle;B.Omega=V.omega;};
        for(const auto& O:Objects){FPWGv3D32BodySeed B;Fill(O.Key,B);B.Kind=O.bBall?1:0;B.HX=O.HX;B.HZ=O.HZ;Seed.Bodies.Add(B);}
        for(const auto& V:Pawns){
            // The authored rig collides ONLY with terrain. The peer's
            // primitive prediction must not reconstruct the disabled capsule.
            if(DesignedOwner58&&DesignedOwner58->active()&&DesignedLease58&&V.Key==DesignedLease58->Key)continue;
            FPWGv3D32BodySeed B;Fill(V.Key,B);B.Kind=2;B.HX=V.HX;B.HZ=V.HZ;B.Target=V.LastApplied.targetX;B.Jump=V.LastApplied.jump;B.bActive=V.LastApplied.active;B.LastCommandFrame=int32(V.LastCommandFrame);Seed.Bodies.Add(B);}
        Seed.Bodies.Sort([](const auto& L,const auto& R){return L.Id<R.Id;});return Seed.Valid();
    }
    bool FreezeResetSeeds(const FPWGv3J3ResetResumePoint& Point){
        if(AttachedLogout||FrozenResetSeeds.IsSet()||!Point.Valid()||!Clock||Clock->tick()!=1||Clock->origin()!=Point.SnapshotOrigin||
           Epoch!=uint64_t(Point.Offer.Admission.Epoch)||!bAttached||!JointInteractive()||Pawns.Num()!=2)return false;
        FResetSeedPair Pair;Pair.Point=Point;
        const auto& A=Point.Offer.Admission;
        const auto& Remote=A.Recipient==A.First.Player?A.First:A.Second;
        const auto& Host=A.Recipient==A.First.Player?A.Second:A.First;
        int32 Locals=0,Remotes=0;
        for(const auto& V:Pawns){
            const auto& Member=V.bLocal?Host:Remote;
            if(!J3NativeMatches(V)||V.PlayerId!=Member.Player||V.PawnEpoch!=Member.Generation||
               V.Key.id!=uint64_t(Member.Capsule)||!V.bMissing||V.LastCommandFrame||V.Input.active||
               V.Input.targetX!=0||V.Input.jump!=0)return false;
            auto& Seed=V.bLocal?Pair.Host:Pair.Remote;
            if(!MakeSeed(V,Seed)||Seed.ProtocolVersion!=5||!Seed.bAuthorityBundle||Seed.Frame!=1||
               Seed.Epoch!=A.Epoch||Seed.NativeOrigin!=Point.SnapshotOrigin||Seed.OwnId!=Member.Capsule||
               Seed.PendingTarget!=0||Seed.PendingJump!=0||Seed.bPendingActive)return false;
            if(V.bLocal)++Locals;else ++Remotes;
        }
        if(Locals!=1||Remotes!=1)return false;
        const auto RemoteBytes=std::span<const uint8_t>(Pair.Remote.J3Topology.GetData(),size_t(Pair.Remote.J3Topology.Num()));
        const auto Hash=d32::terrain::j3::payloadHash(RemoteBytes);
        if(!std::equal(Hash.begin(),Hash.end(),Point.Receipt.GetData()))return false;
        const auto HostBytes=std::span<const uint8_t>(Pair.Host.J3Topology.GetData(),size_t(Pair.Host.J3Topology.Num()));
        auto Packet=d32::wire::decode(HostBytes,d32::wire::Profile::Attached);
        if(!Packet||Packet->seed.ownPlayer!=uint64_t(Host.Player)||Packet->geometry.transaction!=1)return false;
        // Both views must encode the exact same common snapshot, modulo recipient.
        Packet->seed.ownPlayer=uint64_t(Remote.Player);
        const auto Encoded=d32::wire::encode(*Packet,d32::wire::Profile::Attached);
        if(!Encoded||Encoded->size()!=RemoteBytes.size()||!std::equal(Encoded->begin(),Encoded->end(),RemoteBytes.begin()))return false;
        FrozenResetSeeds=MoveTemp(Pair); // no native NP output is written here
        return true;
    }
    // No direct writes into private NP history. Preflight both exact native
    // output targets before either callback may commit the frozen pose/seed.
    bool ArmResetPublication(int32 Frame){
        if(!FrozenResetSeeds.IsSet()||ResetPublishFrame!=INDEX_NONE||!ResetNativeTargets.IsEmpty()||
           !Solver||!Session||!Clock||!Clock->healthy()||Clock->tick()!=1||!JointInteractive()||Pawns.Num()!=2)return false;
        const auto& Pair=FrozenResetSeeds.GetValue();
        if(Frame<=Pair.Point.SnapshotOrigin||int64(Pair.Point.FirstServerFrame)-Frame<32)return false;
        TArray<FResetNativeTarget> Targets;
        for(const auto& V:Pawns){
            auto* Pn=V.Pawn.Get();auto* M=Pn?Pn->FindComponentByClass<UMoverComponent>():nullptr;
            auto* L=Pn?Pn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
            auto* C=Pn?Pn->FindComponentByClass<UCapsuleComponent>():nullptr;
            if(!J3NativeMatches(V)||!Pn||!Pn->HasAuthority()||!M||!L||!C||M->GetUpdatedComponent()!=C||
               C->IsSimulatingPhysics()||!C->GetUpVector().Equals(FVector::UpVector,.001)||!M->GetSimBlackboard_Mutable()||
               Targets.ContainsByPredicate([&](const FResetNativeTarget& T){return T.Mover.Get()==M||T.Liaison.Get()==L||T.Capsule.Get()==C||T.bLocal==V.bLocal;}))return false;
            const auto& Seed=V.bLocal?Pair.Host:Pair.Remote;
            if(!Seed.Valid()||Seed.OwnId!=int32(V.Key.id)||Seed.Epoch!=int32(Epoch)||Seed.Frame!=1)return false;
            const auto Packet=d32::wire::decode(std::span<const uint8_t>(Seed.J3Topology.GetData(),size_t(Seed.J3Topology.Num())),d32::wire::Profile::Attached);
            if(!Packet||Packet->seed.ownPlayer!=uint64_t(V.PlayerId))return false;
            const auto Body=std::find_if(Packet->seed.bodies.begin(),Packet->seed.bodies.end(),[&](const auto& B){return B.key==V.Key;});
            if(Body==Packet->seed.bodies.end())return false;
            FResetNativeTarget T;T.Mover=M;T.Liaison=L;T.Capsule=C;T.bLocal=V.bLocal;
            T.Position=Vector32(Body->pose.p);T.Velocity=Vector32(Body->pose.v);
            const auto Actual=Solver->pose(V.Key);
            if(T.Position.ContainsNaN()||T.Velocity.ContainsNaN()||!T.Position.Equals(Vector32(Actual.p),.1)||!T.Velocity.Equals(Vector32(Actual.v),.1)||
               int64(L->GetCurrentSimFrame())<int64(Frame)-1||L->GetCurrentSimFrame()>Frame||
               !L->ReadPendingSyncState(T.Before)||T.Before.MovementMode.IsNone()||
               T.Before.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>())return false;
            const auto* S=T.Before.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
            if(!S||S->GetLocation_WorldSpace().ContainsNaN()||S->GetVelocity_WorldSpace().ContainsNaN()||
               !S->GetLocation_WorldSpace().Equals(C->GetComponentLocation(),.1)||
               !S->GetOrientation_WorldSpace().Equals(C->GetComponentRotation(),.1))return false;
            Targets.Add(MoveTemp(T));
        }
        if(Targets.Num()!=2)return false;
        ResetNativeTargets=MoveTemp(Targets);ResetPublishFrame=Frame;return true;
    }
    bool ResetPublishedState(const FResetNativeTarget& T,const FMoverSyncState& State)const{
        if(!FrozenResetSeeds.IsSet()||!T.Capsule.IsValid())return false;
        const auto& Pair=FrozenResetSeeds.GetValue();const auto& Expected=T.bLocal?Pair.Host:Pair.Remote;
        const auto* S=State.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* D=State.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        return S&&D&&D->Valid()&&D->bAuthorityBundle&&D->ProtocolVersion==5&&D->LocalResyncTicks==0&&
            D->Epoch==Expected.Epoch&&D->Frame==Expected.Frame&&D->NativeOrigin==Expected.NativeOrigin&&
            D->Revision==Expected.Revision&&D->GeometryRevision==Expected.GeometryRevision&&D->OwnId==Expected.OwnId&&
            D->PendingTarget==0&&D->PendingJump==0&&!D->bPendingActive&&D->J3Topology==Expected.J3Topology&&
            S->GetLocation_WorldSpace().Equals(T.Position,.1)&&S->GetVelocity_WorldSpace().Equals(T.Velocity,.1)&&
            S->GetLocation_WorldSpace().Equals(T.Capsule->GetComponentLocation(),.1)&&
            S->GetOrientation_WorldSpace().Equals(T.Capsule->GetComponentRotation(),.1)&&
            S->GetAngularVelocityDegrees_WorldSpace().IsNearlyZero(.1)&&S->MoveDirectionIntent.IsNearlyZero(.01);
    }
    bool PublishResetMover(UMoverComponent& M,const FSimulationTickParams& Params,FMoverTickEndData& Out,
                           double MinGroundNormal,bool bWalking,FName WalkMode,FName AirMode){
        if(!FrozenResetSeeds.IsSet()||ResetPublishFrame==INDEX_NONE||!bResetPublishClockArmed||!Solver||!Session||!Clock||!Clock->healthy()||Clock->tick()!=1||
           !JointInteractive()||Params.TimeStep.bIsResimulating||Params.TimeStep.StepMs!=16.)return false;
        auto* T=ResetNativeTargets.FindByPredicate([&](const FResetNativeTarget& X){return X.Mover.Get()==&M;});
        auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Pawn.Get()==M.GetOwner();});
        if(!T||!V||!V->Pawn.IsValid()||!V->Pawn->HasAuthority()||!J3NativeMatches(*V)||T->bLocal!=V->bLocal||M.GetUpdatedComponent()!=T->Capsule.Get()||
           Params.MovingComps.UpdatedComponent.Get()!=T->Capsule.Get()||!T->Liaison.IsValid()||
           V->Pawn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>()!=T->Liaison.Get())return false;
        const int32 F=Params.TimeStep.ServerFrame;
        if(F==ResetPublishFrame){
            if(T->bWritten||Params.StartState.SyncState.MovementMode!=T->Before.MovementMode||
               Params.StartState.SyncState.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>())return false;
            const auto* S=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
            const auto* Before=T->Before.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
            // Native GenerateMove may edit its unrelated walking spring state.
            // Do not admit a different pose, velocity, mode or old D32 history.
            if(!S||!Before||!S->GetLocation_WorldSpace().Equals(Before->GetLocation_WorldSpace(),.1)||
               !S->GetLocation_WorldSpace().Equals(T->Capsule->GetComponentLocation(),.1)||
               !S->GetOrientation_WorldSpace().Equals(Before->GetOrientation_WorldSpace(),.1)||
               !S->GetOrientation_WorldSpace().Equals(T->Capsule->GetComponentRotation(),.1)||
               !S->GetVelocity_WorldSpace().Equals(Before->GetVelocity_WorldSpace(),.1)||
               !S->GetAngularVelocityDegrees_WorldSpace().Equals(Before->GetAngularVelocityDegrees_WorldSpace(),.1))return false;
            A::FResolvedTick R;R.Start=A::ToPlane(S->GetLocation_WorldSpace());R.Move.valid=true;
            R.Move.center=A::ToPlane(T->Position);R.Move.velocity=A::ToPlane(T->Velocity);R.Move.displacement=R.Move.center-R.Start;
            const auto G=Solver->ground(V->Key);
            if(G.support.id&&G.nz>=MinGroundNormal){R.Move.ground.hit=true;R.Move.ground.key={G.support.id,uint32_t(Session->rev())};
                R.Move.ground.normal={G.nx,G.nz};R.Move.ground.point={G.point.x,G.point.z};R.Move.ground.bodyVelocity={G.pointVelocity.x,G.pointVelocity.z};}
            R.TargetRotation=S->GetOrientation_WorldSpace().Quaternion();R.AngularVelocity=FVector::ZeroVector;
            R.Revision=int32(Session->rev());R.bReady=true;
            // Same native output path as ordinary authority, but frozen pose,
            // no new input or solver step. Any partial write is terminal.
            if(!A::Commit(M,Params,Out,R,bWalking,WalkMode,AirMode))return false;
            Out.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>().MoveDirectionIntent=FVector::ZeroVector;
            Out.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FPWGv3D32SyncState>()=T->bLocal?FrozenResetSeeds.GetValue().Host:FrozenResetSeeds.GetValue().Remote;
            if(!ResetPublishedState(*T,Out.SyncState))return false;
            T->bWritten=true;return true;
        }
        // Observe native StartState, not our own output buffer. Require both
        // actual next-frame states and continuously preserve the frozen pair.
        if(F<=ResetPublishFrame||!T->bWritten||!ResetPublishedState(*T,Params.StartState.SyncState))return false;
        const int32 Previous=T->LastObservedFrame==INDEX_NONE?ResetPublishFrame:T->LastObservedFrame;
        if(int64(F)!=int64(Previous)+1)return false;
        T->LastObservedFrame=F;
        return true;
    }
    bool CheckResetPublication(int32 Frame){
        if(ResetPublishFrame==INDEX_NONE||ResetNativeTargets.Num()!=2||Frame<ResetPublishFrame)return false;
        for(const auto& T:ResetNativeTargets){
            if(!T.Mover.IsValid()||!T.Liaison.IsValid()||!T.Capsule.IsValid())return false;
            if(Frame==ResetPublishFrame){if(T.bWritten||bResetPublishClockArmed)return false;continue;}
            if(!bResetPublishClockArmed||!T.bWritten)return false;
            if(int64(Frame)>int64(ResetPublishFrame)+1&&int64(T.LastObservedFrame)!=int64(Frame)-1)return false;
        }
        if(Frame==ResetPublishFrame)bResetPublishClockArmed=true;
        if(int64(Frame)>int64(ResetPublishFrame)+1)bResetPairObserved=true;
        return true;
    }
    bool ReleaseResetAuthority(const FPWGv3J3ResetResumePoint& Point,int32 Frame){
        if(!FrozenResetSeeds.IsSet()||!(FrozenResetSeeds.GetValue().Point==Point)||!bResetPairObserved||
           Frame!=Point.FirstServerFrame||!Joint||!Clock||!CheckResetPublication(Frame)||
           !Joint->resumeAttachedReset(uint64_t(Point.Offer.Admission.Epoch),Point.SnapshotOrigin,Frame))return false;
        FrozenResetSeeds.Reset();ResetNativeTargets.Reset();return true;
    }
    bool Resolve(UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,A::FResolvedTick& R,FPWGv3D32SyncState& Seed,bool* HostOnlyLocal=nullptr,const FMoverSyncState* NativeOutput=nullptr){
        if(HostOnlyLocal)*HostOnlyLocal=false;
        // Held native publication does not grant a normal continuation.
        // Never submit input or publish a different seed during the hold.
        if(FrozenResetSeeds.IsSet())return false;
        // An occupied designed rig must never fall back to capsule input.
        if(DesignedOwner58&&DesignedOwner58->active()&&(!DesignedLease58||DesignedLease58->Mover.Get()==&M))return false;
        auto* Pn=Cast<APawn>(M.GetOwner());auto* C=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
        const auto* S=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const int32 F=Params.TimeStep.ServerFrame;
        auto Reject=[&](const TCHAR* Why){UE_LOG(LogGP020C,Error,TEXT("GP020D32_RESOLVE_DENY reason=%s pawn=%s native_frame=%d step_ms=%.3f app_frame=%llu resim=%d"),Why,*GetNameSafe(Pn),F,Params.TimeStep.StepMs,(unsigned long long)(Session?Session->tick():0),int32(Params.TimeStep.bIsResimulating));return false;};
        const auto* CurrentGS=M.GetWorld()->GetGameState<APWGv3SandboxGameState>();
        if(!CurrentGS||!CurrentGS->bFixtureReady||!FixtureEpochMatches(*CurrentGS))return Reject(TEXT("stale_fixture_epoch"));
        auto* Slot=Pawns.FindByPredicate([&](const FPawn32& V){return V.Pawn.Get()==Pn;});
        if(!Slot||!C||!S||!Clock||!Clock->healthy()||!Pn||!Pn->HasAuthority()||Params.TimeStep.bIsResimulating||F<0||int64_t(F)+1!=Clock->nextNative()||Session->tick()==0)return Reject(TEXT("context_or_native_clock"));
        const auto* PS=Pn->GetPlayerState<APWGv3SandboxPlayerState>();
        if(!PS||Slot->PlayerState.Get()!=PS||Slot->PawnEpoch!=PS->PawnEpoch)return Reject(TEXT("owner_identity"));
        // Native AST stance is evaluated in the Mover callback, AFTER this
        // frame's common solver step. Project only this admitted pawn's
        // feet-preserving pose for one publication. The solver seed remains
        // the actual completed old-geometry state; the next common frame
        // applies the journaled resize before stepping. No second solve.
        float StanceOffset=0.f;
        if(!FMath::IsNearlyEqual(Slot->HX,C->GetScaledCapsuleRadius(),.01f))return Reject(TEXT("owner_identity_or_shape"));
        if(!FMath::IsNearlyEqual(Slot->HZ,C->GetScaledCapsuleHalfHeight(),.01f)){
            const float NativeHalf=C->GetScaledCapsuleHalfHeight();
            StanceOffset=NativeHalf-Slot->HZ;
            const FVector Expected=Slot->CommittedPosition+FVector(0,0,StanceOffset);
            const FVector Actual=C->GetComponentLocation();
            if((Joint&&!StandaloneJointStanceReady32())||bNativeRequested||Clock->structuralOccupied()||!PendingRetire.empty()||
               !IsNativeStancePair(Slot->HX,Slot->HZ,NativeHalf)||C->IsSimulatingPhysics()||
               !Solver->bindingValid(Slot->Key)||Slot->CommittedFrame+1!=int32(Session->tick())||
               Slot->LastNativeFrame+1!=F||Slot->Controller.Get()!=Pn->GetController()||
               M.GetUpdatedComponent()!=C||Actual.ContainsNaN()||
               !S->GetLocation_WorldSpace().Equals(Actual,.1)){
                UE_LOG(LogGP020C,Error,TEXT("GP020D32_STANCE_UNALIGNED old=%.3f new=%.3f previous_frame=%d app=%llu expected=%s actual=%s start=%s"),
                    Slot->HZ,NativeHalf,Slot->CommittedFrame,(unsigned long long)Session->tick(),*Expected.ToString(),
                    *C->GetComponentLocation().ToString(),*S->GetLocation_WorldSpace().ToString());
                return Reject(TEXT("owner_identity_or_shape"));
            }
            if(Joint&&StanceOffset>0&&!StandaloneJointStandFits32(*Slot,NativeHalf,Expected)){
                UE_LOG(LogGP020C,Warning,TEXT("GP060_STANCE_CLEARANCE_DENY pawn=%s"),*GetNameSafe(Pn));
                return Reject(TEXT("terrain_stance_clearance"));
            }
            if(!Actual.Equals(Expected,.2)){
                // Native FStanceModifier resizes first, then queues FTeleportEffect.
                // TeleportTo can depenetrate against native Chaos geometry (which
                // is not the D32 authority). For a real grounded shrink only,
                // the feet-preserving smaller capsule is wholly inside the
                // previously solved larger capsule. Retain the solver's pose;
                // do not treat native depenetration as a gameplay teleport.
                // Current OutputState owns this tick's newly active modifiers;
                // StartState's modifier group can still describe the old stance.
                bool Crouch=false;
                if(NativeOutput){
                    for(auto It=NativeOutput->MovementModifiers.GetActiveModifiersIterator();It;++It){
                        const auto& Mod=*It;
                        if(Mod&&Mod->GetScriptStruct()==FStanceModifier::StaticStruct()&&
                           static_cast<const FStanceModifier*>(Mod.Get())->ActiveStance==EStanceMode::Crouch){
                            Crouch=true;break;
                        }
                    }
                }
                const auto Ground=Solver->ground(Slot->Key);
                const FVector Correction=Actual-Expected;
                if(StanceOffset>=0||!Crouch||!Ground.support.id||Ground.nz<MinGroundNormal||
                   !M.GetUpDirection().Equals(FVector::UpVector,.01)||
                   FMath::Abs(Correction.X)>.2||FMath::Abs(Correction.Y)>.1||
                   Correction.Z<-.2||Correction.Z>2.*FMath::Abs(StanceOffset)+.2){
                    UE_LOG(LogGP020C,Error,TEXT("GP020D32_STANCE_NATIVE_DENY pawn=%s crouch=%d support=%llu expected=%s actual=%s"),
                        *GetNameSafe(Pn),int32(Crouch),(unsigned long long)Ground.support.id,*Expected.ToString(),*Actual.ToString());
                    return Reject(TEXT("owner_identity_or_shape"));
                }
                UE_LOG(LogGP020C,Display,TEXT("GP020D32_STANCE_NATIVE_CORRECTION pawn=%s correction_z=%.6f support=%llu app=%llu native=%d"),
                    *GetNameSafe(Pn),Correction.Z,(unsigned long long)Ground.support.id,(unsigned long long)Session->tick(),F);
            }
            UE_LOG(LogGP020C,Display,TEXT("GP020D32_STANCE_PROJECT pawn=%s old=%.3f new=%.3f app=%llu native=%d"),
                *GetNameSafe(Pn),Slot->HZ,NativeHalf,(unsigned long long)Session->tick(),F);
        }
        if(bJ3&&!J3NativeMatches(*Slot))return Reject(TEXT("native_owner_incarnation"));
        const bool bJoining=bAttached&&J3Members&&J3Members->phase()==d32::terrain::j3::MembershipPhase::Joining;
        bool bProductNeutral=false,bProductReleaseWait=false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        bProductReleaseWait=J2Pending&&J2Pending->GameplayReleased;
        if(J2Pending&&J2Pending->NativeAdmitted&&!J2Pending->GameplayReleased&&!J2Pending->RetirementQueued){
            if(!J2ExactNativePair(*CurrentGS))return Reject(TEXT("j2_native_pair"));
            bProductNeutral=true;
        }
#endif
        if(bJoining){
            const auto* D=AttachedDormant?&*AttachedDormant:nullptr;
            const bool bCancelledHost=D&&Slot->bLocal&&Slot==AttachedHost()&&
                (D->CancelRequested||JoiningChannelDeparted()||std::chrono::steady_clock::now()>=D->Deadline)&&
                JoiningCancellationContext(*CurrentGS);
            const auto* P=D?(Slot->bLocal?(D->LiveHost?&*D->LiveHost:nullptr):(D->LiveRemote?&*D->LiveRemote:nullptr)):nullptr;
            if(!D||!D->PairTag||!P||P->seed.frame!=Session->tick()||
               (!bCancelledHost&&!AttachedDormantMatches(*CurrentGS))||
               (Slot->bLocal?Slot!=AttachedHost():Slot->Key!=D->Fresh.capsule))
                return Reject(TEXT("attached_dormant_mover_not_admitted"));
        }
        const bool bHostOnly=bAttached&&J3Members&&J3Members->phase()==d32::terrain::j3::MembershipPhase::HostOnly;
        if(bHostOnly){
            // Explicit local authority disposition, never infer from a missing seed.
            const auto* Net=M.GetWorld()->GetNetDriver();
            if(!HostOnlyLocal||!bJ3||!HSeedPublished||!Slot->bLocal||!Pn->IsLocallyControlled()||
               Pn->GetLocalRole()!=ROLE_Authority||M.GetWorld()->GetNetMode()!=NM_ListenServer||!Net||!AttachedHostContext(*CurrentGS)||
               J3Peer||!PendingRetire.empty()||Pawns.Num()!=1||!CurrentGS->PlayerArray.Contains(PS)||
               !J3Members->isHost(uint64_t(Slot->PlayerId),uint64_t(Slot->PawnEpoch),Slot->Key)||Slot->Key.epoch!=Epoch||
               !Joint||!Joint->healthy()||!Joint->ownsClock(*Clock)||Joint->authorityWorld()!=Solver.Get()||
               !JointInteractive()||Joint->busy()||!Clock->attachedOccupied()||Clock->attachedPending()||Clock->admissionPending()||
               Session->members().size()!=1||Session->members().front()!=Slot->Key||!Solver->bindingValid(Slot->Key)||
               Solver->valid(J3Members->remote().capsule)||Clock->lastUsed().size()!=1||Clock->lastUsed().front().input.pawn!=Slot->Key)
                return Reject(TEXT("hostonly_local_owner"));
            // No persistent NP5 type may reintroduce a seed before a later mode tick.
            if(M.PersistentSyncStateDataTypes.ContainsByPredicate([](const FMoverDataPersistence& Entry){return Entry.RequiredType==FPWGv3D32SyncState::StaticStruct();}))
                return Reject(TEXT("hostonly_seed_persistent"));
            const auto* Prior=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
            // If a pair receipt is still present, accept only the immediate
            // pre-retirement authoritative frame of this same host/domain.
            if(Prior&&(!Prior->Valid()||Prior->ProtocolVersion!=5||!Prior->bAuthorityBundle||uint64_t(Prior->Epoch)!=Epoch||
               uint64_t(Prior->OwnId)!=Slot->Key.id||Prior->NativeOrigin!=Clock->origin()||
               uint64_t(Prior->Frame)+1!=Session->tick()||uint64_t(Prior->Revision)+1!=Session->rev()))
                return Reject(TEXT("hostonly_prior_seed_identity"));
        }
        // NP fixed tick floors 1000/60 to 16 integer ms for its Mover command.
        // Its real clock accumulates 16.6667 ms. No variable-dt tolerance.
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32FixedNP"))||Params.TimeStep.StepMs!=16.)return Reject(TEXT("not_fixed_np_60"));
        const FVector Pos=S->GetLocation_WorldSpace(),Intent=Params.ProposedMove.LinearVelocity;
        if(Pos.ContainsNaN()||Intent.ContainsNaN()||FMath::Abs(Pos.Y)>.1||!Pos.Equals(C->GetComponentLocation(),.1))return Reject(TEXT("pose_or_intent"));
        auto G=Solver->ground(Slot->Key);
        // Original GenerateMove owns proposed velocity. The adapter receives
        // support-relative intent; do not add support carry a second time.
        float Target=float(Intent.X);bool bActive=Params.ProposedMove.bHasDirIntent&&FMath::Abs(Params.ProposedMove.DirectionIntent.X)>.01;
        if(!bActive)Target=0;
        float Jump=G.support.id&&Intent.Z>50?float(Intent.Z):0;
        if(((bProductNeutral||bProductReleaseWait)&&!Slot->bLocal)||
           (Joint&&!JointInteractive()&&!((bJoining||bProductNeutral||bProductReleaseWait)&&Slot->bLocal))){Target=0;Jump=0;bActive=false;}
        if(Slot->bLocal&&F%15==0&&FMath::Abs(Target)<5.f&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourse"))){
            const auto* Cmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FCharacterDefaultInputs>();
            const auto Raw=Cmd?Cmd->GetMoveInput_WorldSpace():FVector::ZeroVector;
            UE_LOG(LogGP020C,Display,TEXT("GP050_STEP_DRIVE_INTENT native=%d active=%d proposed=%.6f target=%.6f direction=%.6f raw_x=%.6f input_type=%d support=%llu"),
                F,int32(bActive),Intent.X,Target,Params.ProposedMove.DirectionIntent.X,Raw.X,Cmd?int32(Cmd->GetMoveInputType()):-1,(unsigned long long)G.support.id);
        }
        if(PWGv3ContinuousStep::NetworkRequested()&&F%15==0){
            const auto State=Solver->continuousStep(Slot->Key);
            const auto Pose=Solver->pose(Slot->Key);
            UE_LOG(LogGP020C,Display,TEXT("GP050_STEP_GAIT_INTENT player=%d local=%d native=%d active=%d requested=%.4f target=%.4f vx=%.4f x=%.4f plan=%d cap_cm=%.4f"),
                Slot->PlayerId,int32(Slot->bLocal),F,int32(bActive),Intent.X,Target,Pose.v.x,Pose.p.x,int32(State.phase),State.speedLimit*100.f);
        }
        d32::Input In{Slot->Key,Target,Jump,bActive};
        if(!(bProductNeutral||bProductReleaseWait)||Slot->bLocal)CaptureCatchIngress(*Slot,Params,In,G);
        // Snapshot the exact current dependency before preparing NEXT tick.
        // On release the existing owner retires CatchOffer immediately, while
        // the committed current action (and its last orientation) is still live.
        const auto Vault5OrientationOffer=Slot->CatchOffer&&Slot->CatchOffer->Dependency.asset==5?
            std::optional(Slot->CatchOffer->Dependency):std::nullopt;
        if(!(bProductNeutral||bProductReleaseWait)||Slot->bLocal)PrepareCatchMotor(*Slot,M,Params,In,G);
        // Mover sees the already committed current domain tick. Its AST
        // intent is for the next NP output frame, regardless of pawn order.
        // A dormant remote is NOT a command producer. Do not call submit
        // or claim a synthetic accepted command. Its live intent remains
        // missing+neutral in the real Coordinator ledger.
        if((bJoining||bProductNeutral)&&!Slot->bLocal){
            if(In!=d32::Input{Slot->Key,0,0,false}||!Clock->admissionPending(Slot->Key))
                return Reject(TEXT("joining_remote_input_fence"));
        }else{
        const auto Status=Clock->submit(int64_t(F)+1,In);
        if(bJ3&&bAttached&&!Slot->bLocal&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace"))){
            const auto* Cmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FCharacterDefaultInputs>();
            UE_LOG(LogGP020C,Display,TEXT("H03J_AUTH player=%d generation=%d epoch=%llu capsule=%llu common=%llu native=%d target_native=%d resim=%d cmd=%d edge=%d held=%d intent_z=%.6f support=%llu jump=%.6f accepted=%d duplicate=%d"),
                Slot->PlayerId,Slot->PawnEpoch,(unsigned long long)Epoch,(unsigned long long)Slot->Key.id,(unsigned long long)Session->tick(),F,F+1,int32(Params.TimeStep.bIsResimulating),int32(Cmd!=nullptr),
                Cmd?int32(Cmd->bIsJumpJustPressed):-1,Cmd?int32(Cmd->bIsJumpPressed):-1,Intent.Z,(unsigned long long)G.support.id,Jump,
                int32(Status==d32::SubmitResult::Accepted),int32(Status==d32::SubmitResult::Duplicate));
        }
        if(Status!=d32::SubmitResult::Accepted&&Status!=d32::SubmitResult::Duplicate)return Reject(TEXT("input_rejected"));
        }
        Slot->LastNativeFrame=F;Slot->Input=In;
        const auto Pose=Solver->pose(Slot->Key);
        if(bRecovered72&&Session->tick()%15==0)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP72_CAPSULE app=%llu native=%d collision=%d enabled=%d x=%.6f z=%.6f input=%.6f"),
            (unsigned long long)Session->tick(),F,int32(Pn->GetActorEnableCollision()),int32(b2Body_IsEnabled(Solver->nativeBody(Slot->Key))),Pose.p.x,Pose.p.z,Target);
        Slot->CommittedFrame=int32(Session->tick());Slot->CommittedPosition=Vector32(Pose.p)+FVector(0,0,StanceOffset);
        R.Start=A::ToPlane(Pos);R.Move.valid=true;R.Move.center={Pose.p.x,Pose.p.z+StanceOffset};R.Move.velocity={Pose.v.x,Pose.v.z};R.Move.displacement=R.Move.center-R.Start;
        if(G.support.id&&G.nz>=MinGroundNormal){R.Move.ground.hit=true;R.Move.ground.key={G.support.id,uint32_t(Session->rev())};R.Move.ground.normal={G.nx,G.nz};R.Move.ground.point={G.point.x,G.point.z};R.Move.ground.bodyVelocity={G.pointVelocity.x,G.pointVelocity.z};}
        R.AngularVelocity=Params.ProposedMove.AngularVelocityDegrees;
        R.TargetRotation=UMovementUtils::ApplyAngularVelocityToRotator(S->GetOrientation_WorldSpace(),R.AngularVelocity,Params.TimeStep.StepMs*.001).Quaternion();
        R.TargetRotation=FRotationMatrix::MakeFromZX(FVector::UpVector,R.TargetRotation.GetForwardVector()).ToQuat();
        // A validated step motor is continuous locomotion even during the
        // short interval without capsule contact. Preserve real floor results.
        if(((!bJ3&&Slot->bLocal)||PWGv3ContinuousStep::NetworkRequested())&&StanceOffset==0.&&In.active&&In.jump<=0&&!In.traversal&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ContinuousStepMode"))&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourse")))
        {
            const auto* Cmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FCharacterDefaultInputs>();
            const auto Plan=Solver->continuousFootPlan(Slot->Key);
            const auto State=Solver->continuousStep(Slot->Key);
            R.bPlannedContinuousSupport=Plan&&State.phase&&In.targetX*State.dir>0&&
                !(Cmd&&(Cmd->bIsJumpJustPressed||Cmd->bIsJumpPressed));
            if(R.bPlannedContinuousSupport&&!R.Move.ground.hit)
                UE_LOG(LogGP020C,Display,TEXT("GP050_STEP_LOCOMOTION_MODE native=%d app=%llu contact=0 stance=%llu phase=%d old=%s"),
                    F,(unsigned long long)Session->tick(),(unsigned long long)Plan->stance.id,int32(State.phase),*Params.StartState.SyncState.MovementMode.ToString());
        }
        // Vault5 owns rotation only while its exact committed action is live.
        // Translation/contact, command ownership and the ordinary Mover commit stay unchanged.
        if(const auto Action=Solver->traversalAction(Slot->Key);Action&&Action->ticket.active&&Action->definition.asset==5){
            const auto* Def=Slot->CatchCatalogue.FindByPredicate([&](const auto& X){return X.Definition.id==Action->definition.id&&X.Definition.revision==Action->definition.revision&&X.Vault5;});
            const auto Facing=Def&&Vault5OrientationOffer?d32::vaultbraced::Facing5(*Def->Vault5,*Action,*Vault5OrientationOffer):std::nullopt;
            if(!Facing)return Reject(TEXT("vault5_orientation_contract"));
            R.TargetRotation=*Facing;
            R.AngularVelocity=FVector(0,0,FMath::FindDeltaAngleDegrees(S->GetOrientation_WorldSpace().Yaw,Facing->Rotator().Yaw)/(Params.TimeStep.StepMs*.001));
        }
        R.Substeps=4;R.Revision=int32(Session->rev());R.bReady=true;
        if(bHostOnly){
            // Use the ordinary committed pose and submitted next-frame input;
            // never construct a one-member packet or retain the caller's seed.
            Seed=FPWGv3D32SyncState{};*HostOnlyLocal=true;return true;
        }
        // Pending attached uses the actual committed common pose and neutral
        // input, but no synthetic or legacy D32 receipt before agreement.
        if(bAttached&&Clock->attachedPending())return !HSeedPublished;
        if((!Joint||bJ3)&&!MakeSeed(*Slot,Seed))return Reject(TEXT("seed"));
        if(bAttached)HSeedPublished=true; // J2 standalone remains seed-free
        Slot->StandaloneStance.reset();
        if(StanceOffset!=0.f&&StandaloneJointStanceReady32())
            Slot->StandaloneStance=FPawn32::FStandaloneStanceProof{Epoch,Session->tick(),Session->rev(),
                F,Slot->HZ,C->GetScaledCapsuleHalfHeight()};
        return true;
    }
    // Local-only post-tick readout. A real removed body, actual surviving
    // native host and retired peer are mandatory; no J3Peer Pump/NP5 encoding.
    bool PresentAttachedHostOnly(){
        using Phase=d32::terrain::j3::MembershipPhase;
        if(!bJ3||!bAttached||!Joint||!Clock||!J3Members||J3Peer||!HPresentation||
           J3Members->phase()!=Phase::HostOnly||Pawns.Num()!=1||!PendingRetire.empty())return false;
        const auto& V=Pawns[0];const auto& Host=J3Members->host();
        if(!V.bLocal||!J3NativeMatches(V)||!J3Members->isHost(uint64_t(V.PlayerId),uint64_t(V.PawnEpoch),V.Key))return false;
        auto Registry=AuthorityRegistry();const auto* C=Joint->selectedAttached();
        if(!Registry||!C)return false;
        auto Local=Joint->captureHostOnlyLocal(std::move(*Registry),Host,J3Members->remote().capsule);
        if(!Local||Local->epoch!=Epoch||Local->frame!=Session->tick())return false;
        const auto& S=*Local;
        return HPresentation->Publish(S,{S.epoch,S.frame,S.revision,S.geometryRevision,S.originId,C->group.id,C->binding.generation,C->semanticFeature,S.ownPlayer,S.nativeOrigin},d32::topology::Assembly::HybridPendulum);
    }
    FPawn32* DesignedHost77(){const bool Remote=ClientRigOwnerRequested77();return Pawns.FindByPredicate([Remote](const FPawn32& V){return V.bLocal!=Remote;});}
    const FPawn32* DesignedHost77()const{const bool Remote=ClientRigOwnerRequested77();return Pawns.FindByPredicate([Remote](const FPawn32& V){return V.bLocal!=Remote;});}
    bool TargetRole77(const FPawn32& V,const UWorld* W)const{
        if(!ClientRigOwnerRequested77())return V.bLocal&&V.Pawn.IsValid()&&V.Pawn->IsLocallyControlled();
        return W&&W->GetNetMode()==NM_ListenServer&&DesignedHost77()==&V&&MixedPeer77(V,W);
    }
    bool DesignedMP77(const APWGv3SandboxGameState& GS)const{
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigMP77"))||
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigMPPose78"))||
           GS.GetNetMode()!=NM_ListenServer||!GS.HasAuthority()||!GS.bFixtureReady||
           GS.bPersistenceEnabled||GS.PlayerArray.Num()!=2||Pawns.Num()!=2||!PendingRetire.empty()||
           Joint||bJ3||bAttached||bNativeRequested||!Solver||!Clock||!Session||!Clock->healthy()||
           uint64(GS.ReadyEpoch)+1!=Epoch||Pawns[0].bLocal==Pawns[1].bLocal)return false;
        auto* H=Pawns.FindByPredicate([](const FPawn32& V){return V.bLocal;});auto* R=Pawns.FindByPredicate([](const FPawn32& V){return !V.bLocal;});
        auto* P=H?H->Pawn.Get():nullptr;auto* PC=H?Cast<APWGv3SandboxController>(H->Controller.Get()):nullptr;
        auto* PS=H?Cast<APWGv3SandboxPlayerState>(H->PlayerState.Get()):nullptr;
        if(!H||!R||!P||!PC||!PS||!PC->IsLocalController()||!P->HasAuthority()||!P->IsLocallyControlled()||
           PC->GetPawn()!=P||P->GetController()!=PC||P->GetPlayerState()!=PS||
           PS->GetPlayerId()!=H->PlayerId||PS->PawnEpoch!=H->PawnEpoch||
           !GS.PlayerArray.Contains(PS)||!GS.PlayerArray.Contains(R->PlayerState.Get())||
           !MixedPeer77(*R,GS.GetWorld(),nullptr,!ClientRigOwnerRequested77())||
           (ClientRigOwnerRequested77()&&R->Pawn->GetActorEnableCollision()==(DesignedOwner58&&DesignedOwner58->active()))||!Solver->bindingValid(H->Key)||!Solver->bindingValid(R->Key))return false;
        int32 Controllers=0;for(auto I=GS.GetWorld()->GetPlayerControllerIterator();I;++I){
            if(I->Get()!=PC&&I->Get()!=R->Controller.Get())return false;++Controllers;
        }
        return Controllers==2;
    }
    const std::vector<d32::Key>* MixedRoster77(const APWGv3SandboxGameState& GS)const{
        return DesignedMP77(GS)&&Clock->topologyStable()&&Session->members().size()==2?&Session->members():nullptr;
    }
    bool DesignedSP58Requested(const APWGv3SandboxGameState& GS)const{
        return FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDesignedSP58"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDesignedSPPlan01"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigPrepare02"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigHandLQuad49"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDisabledOwnerProbe25"))&&
            !FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace"))&&
            ((GS.GetNetMode()==NM_Standalone&&GS.HasAuthority()&&GS.PlayerArray.Num()==1&&Pawns.Num()==1&&DesignedHost77())||
             (DesignedMP77(GS)&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPBoundary60"))&&
              FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPThreadSnapshot62"))&&
              FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPFinalize64"))&&
              FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPTransfer66"))&&
              FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPPose70"))&&
              !FParse::Param(FCommandLine::Get(),TEXT("PWGv3D4AuthorityReceiptProbe"))))&&
            !GS.bPersistenceEnabled&&!Joint&&!bJ3&&!bAttached&&!bNativeRequested&&
            PendingRetire.empty()&&Solver&&Session&&Clock;
    }
    bool DesignedFinalize64Requested(const APWGv3SandboxGameState& GS)const{
        return FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPFinalize64"))&&
            DesignedSP58Requested(GS)&&Session->tick()>0&&!Session->rigOccupied()&&
            !FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32ReplayProbe"));
    }
    bool NativeObjects64(const APWGv3SandboxGameState& GS,const FPawn32& V,const UMoverComponent& M)const{
        auto* Pn=V.Pawn.Get();auto* PC=V.Controller.Get();
        const auto* PS=Pn?Pn->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
        const auto* C=Pn?Pn->FindComponentByClass<UCapsuleComponent>():nullptr;
        return IsInGameThread()&&DesignedFinalize64Requested(GS)&&Pn&&PC&&PS&&C&&TargetRole77(V,GS.GetWorld())&&
            Pn->HasAuthority()&&Pn->GetController()==PC&&PC->GetPawn()==Pn&&
            PS==V.PlayerState.Get()&&PS->PawnEpoch==V.PawnEpoch&&GS.PlayerArray.Contains(PS)&&
            V.PlayerId==PS->GetPlayerId()&&M.GetOwner()==Pn&&M.GetUpdatedComponent()==C&&!M.IsBackendAsync()&&
            PWGv3PhysicsRuntime::IsInstalled(M)&&!M.OnPostMovement.IsBound()&&!C->IsSimulatingPhysics()&&
            Pn->GetActorEnableCollision()&&!PC->IsMoveInputIgnored()&&
            Clock->topologyStable()&&((Session->members().size()==1&&Session->members().front()==V.Key)||
                (MixedRoster77(GS)&&std::count(Session->members().begin(),Session->members().end(),V.Key)==1))&&
            Solver->bindingValid(V.Key)&&V.Key.epoch==Epoch&&uint64(GS.ReadyEpoch)+1==Epoch;
    }
    bool NativeOutput64(const FPawn32& V,const UMoverComponent& M,const FMoverSyncState& State)const{
        const auto* Seed=State.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        const auto* Pose=State.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto Actual=Solver->pose(V.Key);
        return Seed&&Pose&&Seed->Valid()&&Seed->ProtocolVersion==2&&Seed->bAuthorityBundle&&
            uint64(Seed->Epoch)==Epoch&&uint64(Seed->OwnId)==V.Key.id&&
            uint64(Seed->Frame)==Session->tick()&&uint64(Seed->Revision)==Session->rev()&&
            Seed->NativeOrigin==Clock->origin()&&M.GetUpdatedComponent()&&
            Pose->GetLocation_WorldSpace().Equals(Vector32(Actual.p),.1)&&
            Pose->GetLocation_WorldSpace().Equals(M.GetUpdatedComponent()->GetComponentLocation(),.1)&&
            Pose->GetVelocity_WorldSpace().Equals(Vector32(Actual.v),.1);
    }
    // UE HasSameContents compares only data struct types, not their values.
    // Compare the actual reflected protocol-2 payload and the relevant
    // authoritative pose fields, not just the presence of their types.
    bool SameNativeOutput64(const FMoverSyncState& A,const FMoverSyncState& B,bool bFinalSchema=true)const{
        const auto* SA=A.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        const auto* SB=B.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        const auto* PA=A.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* PB=B.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        return SA&&SB&&PA&&PB&&(!bFinalSchema||A.HasSameContents(B))&&
            FPWGv3D32SyncState::StaticStruct()->CompareScriptStruct(SA,SB,0)&&
            SA->LocalResyncTicks==SB->LocalResyncTicks&&SA->bColdReseed==SB->bColdReseed&&
            PA->GetLocation_WorldSpace().Equals(PB->GetLocation_WorldSpace(),.001)&&
            PA->GetVelocity_WorldSpace().Equals(PB->GetVelocity_WorldSpace(),.001)&&
            PA->GetOrientation_WorldSpace().Equals(PB->GetOrientation_WorldSpace(),.001)&&
            PA->GetAngularVelocityDegrees_WorldSpace().Equals(PB->GetAngularVelocityDegrees_WorldSpace(),.001)&&
            PA->GetMovementBase()==PB->GetMovementBase();
    }
    bool NativeStamp64(const FDesignedNative64& R,const FPawn32& V,const UMoverComponent& M)const{
        return R.Mover.Get()==&M&&R.Pawn==V.Pawn&&R.Controller==V.Controller&&R.PlayerState==V.PlayerState&&
            R.Key==V.Key&&R.Player==V.PlayerId&&R.Generation==V.PawnEpoch&&R.Tick==Session->tick()&&
            R.Revision==Session->rev()&&R.Hash==Session->hash()&&R.Native==V.LastNativeFrame&&
            V.CommittedFrame==int32(R.Tick)&&int64(R.Native)+1==Clock->nextNative();
    }
    // Called after A::Commit and the real D32 output insertion, not Resolve.
    bool StageNativeCommit64(const APWGv3SandboxGameState& GS,UMoverComponent& M,const FMoverSyncState& Actual,int32 Native){
        if(!DesignedFinalize64Requested(GS)||!DesignedHost77()||DesignedHost77()->Pawn.Get()!=M.GetOwner())return false;
        Staged64.Reset();Finalized64.Reset();
        auto& V=(*DesignedHost77());
        if(!NativeObjects64(GS,V,M)||V.LastNativeFrame!=Native||
           V.CommittedFrame!=int32(Session->tick())||int64(Native)+1!=Clock->nextNative()||
           !NativeOutput64(V,M,Actual)){NativeGap64=TEXT("FINALIZE64_COMMIT_MISMATCH");return false;}
        FDesignedNative64 R;
        R.Mover=&M;R.Pawn=V.Pawn;R.Controller=V.Controller;R.PlayerState=V.PlayerState;R.Key=V.Key;
        R.Tick=Session->tick();R.Revision=Session->rev();R.Hash=Session->hash();
        R.Native=Native;R.Player=V.PlayerId;R.Generation=V.PawnEpoch;
        R.FinalState=Actual;
        Staged64=MoveTemp(R);++CommitCount64;
        NativeGap64=TEXT("FINALIZE64_CALLBACK_NOT_OBSERVED");return true;
    }
    // UMoverComponent::OnPostFinalize runs after cache/transform publication,
    // also on unchanged frames. Demand an exact fresh real mode commit,
    // reject resimulation and never reinterpret an unchanged/stale callback.
    void ObserveNativeFinalize64(const APWGv3SandboxGameState& GS,UMoverComponent& M,const FMoverSyncState& Actual){
        if(!DesignedFinalize64Requested(GS)||!Staged64.IsSet())return;
        auto& V=(*DesignedHost77());const auto& R=Staged64.GetValue();
        const auto& T=M.GetLastTimeStep();
        ++FinalizeCount64;
        const bool ObjectsOk=NativeObjects64(GS,V,M),StampOk=NativeStamp64(R,V,M);
        const bool FrameOk=T.ServerFrame==R.Native;
        const bool OutputOk=ObjectsOk&&NativeOutput64(V,M,Actual);
        const bool ModeValuesOk=SameNativeOutput64(R.FinalState,Actual,false);
        const bool FinalValuesOk=SameNativeOutput64(M.GetSyncState(),Actual);
        const bool ModeSchemaOk=R.FinalState.HasSameContents(Actual);
        if(!ObjectsOk||!StampOk||T.bIsResimulating||!FrameOk||!OutputOk||!ModeValuesOk||!FinalValuesOk){
            NativeGap64=!ObjectsOk?TEXT("FINALIZE65_OBJECTS"):!StampOk?TEXT("FINALIZE65_STAMP"):
                T.bIsResimulating?TEXT("FINALIZE65_RESIM"):!FrameOk?TEXT("FINALIZE65_FRAME"):
                !OutputOk?TEXT("FINALIZE65_PHYSICAL_OUTPUT"):!ModeValuesOk?TEXT("FINALIZE65_MODE_VALUES"):
                TEXT("FINALIZE65_FINAL_VALUES");
            if(FinalizeCount64<=4||FinalizeCount64%60==0){
                const auto* D=Actual.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
                const auto* A=R.FinalState.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
                const auto* P=Actual.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
                const auto* Q=R.FinalState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
                UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP65_CALLBACK native=%d staged=%d app=%llu seed=%d objects=%d stamp=%d resim=%d frame=%d output=%d mode_values=%d final_values=%d mode_schema=%d seed_exact=%d loc=%d vel=%d rot=%d ang=%d base=%d gap=%s"),
                    T.ServerFrame,R.Native,(unsigned long long)R.Tick,D?D->Frame:INDEX_NONE,int32(ObjectsOk),int32(StampOk),
                    int32(T.bIsResimulating),int32(FrameOk),int32(OutputOk),int32(ModeValuesOk),int32(FinalValuesOk),int32(ModeSchemaOk),
                    int32(A&&D&&FPWGv3D32SyncState::StaticStruct()->CompareScriptStruct(A,D,0)),
                    int32(P&&Q&&P->GetLocation_WorldSpace().Equals(Q->GetLocation_WorldSpace(),.001)),
                    int32(P&&Q&&P->GetVelocity_WorldSpace().Equals(Q->GetVelocity_WorldSpace(),.001)),
                    int32(P&&Q&&P->GetOrientation_WorldSpace().Equals(Q->GetOrientation_WorldSpace(),.001)),
                    int32(P&&Q&&P->GetAngularVelocityDegrees_WorldSpace().Equals(Q->GetAngularVelocityDegrees_WorldSpace(),.001)),
                    int32(P&&Q&&P->GetMovementBase()==Q->GetMovementBase()),NativeGap64);
            }
            return;
        }
        if(FinalizeCount64<=4)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP65_CALLBACK native=%d staged=%d app=%llu mode_schema=%d exact_values=1 gap=NONE"),
            T.ServerFrame,R.Native,(unsigned long long)R.Tick,int32(ModeSchemaOk));
        const auto* Pose=Actual.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        if(!Pose||!Pose->GetVelocity_WorldSpace().Equals(M.GetVelocity(),.1)){
            NativeGap64=TEXT("FINALIZE64_CACHED_VELOCITY");return;}
        Finalized64=R;Finalized64.GetValue().FinalState=Actual;
        NativeGap64=TEXT("FINALIZE64_PENDING_OR_NEXT_BOUNDARY");
    }
    // Consumable only at the immediately next authority domain step. This
    // receipt establishes native finalization; it does not confirm D32's
    // correction history or turn the separate asynchronous PT sample into
    // a same-clock lease.
    bool MatchNativeBoundary64(const APWGv3SandboxGameState& GS,int32 NativeFrame)const{
        if(!DesignedFinalize64Requested(GS)||!Finalized64.IsSet())return false;
        const auto& R=Finalized64.GetValue();const auto& V=(*DesignedHost77());auto* M=R.Mover.Get();
        auto* Pn=V.Pawn.Get();auto* L=Pn?Pn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
        FMoverSyncState Pending;
        return M&&L&&NativeObjects64(GS,V,*M)&&NativeStamp64(R,V,*M)&&
            int64(R.Native)+1==NativeFrame&&int64(NativeFrame)==Clock->nextNative()&&
            L->GetCurrentSimFrame()==R.Native&&M->GetLastTimeStep().ServerFrame==R.Native&&
            !M->GetLastTimeStep().bIsResimulating&&L->ReadPendingSyncState(Pending)&&
            NativeOutput64(V,*M,Pending)&&SameNativeOutput64(R.FinalState,Pending)&&
            SameNativeOutput64(R.FinalState,M->GetSyncState());
    }
    void ObserveNativeBoundary64(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        if(bNativeBoundaryReported64||!DesignedFinalize64Requested(GS))return;
        if(!FirstNativeAttempt64)FirstNativeAttempt64=Session->tick();
        const bool Ok=MatchNativeBoundary64(GS,NativeFrame);
        if(!Ok&&Finalized64.IsSet()){
            const auto& R=Finalized64.GetValue();const auto& V=(*DesignedHost77());auto* M=R.Mover.Get();
            auto* Pn=V.Pawn.Get();auto* L=Pn?Pn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
            FMoverSyncState Pending;
            const bool ObjectsOk=M&&L&&NativeObjects64(GS,V,*M),Stamp=ObjectsOk&&NativeStamp64(R,V,*M);
            const bool Read=L&&L->ReadPendingSyncState(Pending);
            NativeGap64=!ObjectsOk?TEXT("FINALIZE65_NEXT_OBJECTS"):!Stamp?TEXT("FINALIZE65_NEXT_STAMP"):
                int64(R.Native)+1!=NativeFrame||int64(NativeFrame)!=Clock->nextNative()?TEXT("FINALIZE65_NEXT_NATIVE"):
                L->GetCurrentSimFrame()!=R.Native?TEXT("FINALIZE65_NEXT_LIAISON"):
                M->GetLastTimeStep().ServerFrame!=R.Native||M->GetLastTimeStep().bIsResimulating?TEXT("FINALIZE65_NEXT_MOVER"):
                !Read?TEXT("FINALIZE65_NEXT_PENDING_READ"):!NativeOutput64(V,*M,Pending)?TEXT("FINALIZE65_NEXT_PHYSICAL_OUTPUT"):
                !SameNativeOutput64(R.FinalState,Pending)?TEXT("FINALIZE65_NEXT_PENDING_VALUES"):
                TEXT("FINALIZE65_NEXT_CACHE_VALUES");
        }
        if(!Ok&&Session->tick()-FirstNativeAttempt64<120)return;
        bNativeBoundaryReported64=true;
        const auto& V=(*DesignedHost77());const auto& R=Finalized64.IsSet()?&Finalized64.GetValue():nullptr;
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP64_BOUNDARY native=%d app=%llu epoch=%llu revision=%llu writer_native=%d finalized_native=%d finalized_app=%llu commits=%d callbacks=%d native_receipt=%d session_confirmed=%llu world_confirmed=%llu first_gap=%s admission=0 owner_changed=0"),
            NativeFrame,(unsigned long long)Session->tick(),(unsigned long long)Epoch,(unsigned long long)Session->rev(),
            V.LastNativeFrame,R?R->Native:INDEX_NONE,(unsigned long long)(R?R->Tick:0),
            CommitCount64,FinalizeCount64,int32(Ok),(unsigned long long)Session->confirmedTick(),
            (unsigned long long)Solver->confirmedFrame(),Ok?TEXT("NONE"):NativeGap64);
    }
    // Real old-owner binding at the immediately preceding native output.
    // No collision or Mover state is modified on a refused lease.
    const TCHAR* BindDesignedLease58(const APWGv3SandboxGameState& GS,int32 NativeFrame,
                                     const PWGv3RigPrepare02::FPrepared& P,FDesignedSPLease58& L){
        auto& V=(*DesignedHost77());auto* Pawn=V.Pawn.Get();
        auto* M=Pawn?Pawn->FindComponentByClass<UMoverComponent>():nullptr;
        auto* C=Pawn?Pawn->FindComponentByClass<UCapsuleComponent>():nullptr;
        auto* Liaison=Pawn?Pawn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
        auto* PC=V.Controller.Get();const auto* PS=Pawn?Pawn->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
        if(!IsInGameThread()||!DesignedSP58Requested(GS)||!Pawn||!TargetRole77(V,GS.GetWorld())||
           !Pawn->HasAuthority()||!M||!C||!Liaison||!PC||!PS||
           Pawn->GetController()!=PC||PC->GetPawn()!=Pawn||PS!=V.PlayerState.Get()||
           PS->PawnEpoch!=V.PawnEpoch||!GS.PlayerArray.Contains(PS)||
           M->GetOwner()!=Pawn||M->GetUpdatedComponent()!=C||M->IsBackendAsync()||
           !PWGv3PhysicsRuntime::IsInstalled(*M)||M->OnPostMovement.IsBound()||
           C->IsSimulatingPhysics()||!Pawn->GetActorEnableCollision()||PC->IsMoveInputIgnored()||
           !Clock->topologyStable()||(!MixedRoster77(GS)&&(Session->members().size()!=1||Session->members().front()!=V.Key))||
           !Solver->bindingValid(V.Key)||P.Capsule.capsule!=V.Key||P.NativeFrame!=NativeFrame||
           P.Capsule.stamp.tick!=Session->tick()||P.Capsule.stamp.revision!=Session->rev()||
           P.Capsule.stamp.player!=uint64_t(V.PlayerId)||P.Capsule.stamp.pawnGeneration!=uint64_t(V.PawnEpoch))
            return TEXT("DESIGNED_UE_ORIGINAL_OWNER_BINDING");
        const auto Mode=M->GetMovementModeName();
        if(Mode!=TEXT("Walking")&&Mode!=TEXT("Falling")&&Mode!=TEXT("Sliding"))return TEXT("DESIGNED_UE_NATIVE_MODE");
        if(P.Bodies.Num()!=23||P.Joints.Num()!=22)return TEXT("DESIGNED_UE_CAPTURE_ROSTER");
        auto* Scene=Pawn->GetWorld()->GetPhysicsScene();auto* ChaosSolver=Scene?Scene->GetSolver():nullptr;
        // A finalization receipt alone does not grant PT or output transfer.
        // Keep the existing CP58 guard until the separate PT ownership
        // contract and actual native output fence have been implemented.
        // Exact existing guard; no alternate PT accessor or wait.
        if(!ChaosSolver||!PWGv3RigPrepare02::WitnessQuietSolver27(*ChaosSolver))
            return TEXT("PT_NO_QUIESCENT_SINGLE_THREAD_BOUNDARY");
        const int32 ChaosFrame=ChaosSolver->GetCurrentFrame();
        for(const auto& J:P.Joints)if(!J.Soft27.bPT||J.Soft27.ChaosFrame!=ChaosFrame)return TEXT("DESIGNED_UE_PT_CAPTURE_NOT_CURRENT");
        for(const auto& B:P.Bodies)if(!B.bKinematic)return TEXT("DESIGNED_UE_OLD_CHAOS_NOT_KINEMATIC");
        FMoverSyncState Pending;
        if(!Liaison->ReadPendingSyncState(Pending)||V.CommittedFrame!=int32(Session->tick())||
           int64_t(V.LastNativeFrame)+1!=NativeFrame||int64_t(NativeFrame)!=Clock->nextNative())
            return TEXT("DESIGNED_UE_PREVIOUS_NATIVE_OUTPUT");
        const auto* Pose=Pending.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* Seed=Pending.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        const auto Actual=Solver->pose(V.Key);
        if(!Pose||!Seed||!Seed->Valid()||!Seed->bAuthorityBundle||
           uint64_t(Seed->Epoch)!=Epoch||uint64_t(Seed->OwnId)!=V.Key.id||
           uint64_t(Seed->Frame)!=Session->tick()||uint64_t(Seed->Revision)!=Session->rev()||
           Seed->NativeOrigin!=Clock->origin()||
           !Pose->GetLocation_WorldSpace().Equals(Vector32(Actual.p),.1)||
           !Pose->GetLocation_WorldSpace().Equals(C->GetComponentLocation(),.1)||
           !Pose->GetVelocity_WorldSpace().Equals(Vector32(Actual.v),.1)||
           !Pose->GetVelocity_WorldSpace().Equals(M->GetVelocity(),.1))
            return TEXT("DESIGNED_UE_PENDING_OUTPUT_MISMATCH");
        L.Pawn=Pawn;L.Mover=M;L.Capsule=C;L.Liaison=Liaison;L.Controller=PC;L.PlayerState=V.PlayerState;
        L.Stamp=P.Capsule.stamp;L.Key=V.Key;L.bNativeReceipt=true;
        return TEXT("DESIGNED_UE_RIG_OUTPUT_AND_RECOVERY_FENCE_UNBOUND");
    }
    // CP60: one real SP boundary observation, never a confirmation,
    // PT fence, owner permit, new step or output writer. The existing
    // quiet-solver guard controls all actual PT reads in Prepare.
    void ProbeDesignedSPBoundary60(const APWGv3SandboxGameState& GS,int32 NativeFrame,FPawn32& V,APawn& Pawn){
        const auto Tick=Session->tick(),Rev=Session->rev();
        const auto Confirmed=Session->confirmedTick(),WorldConfirmed=Solver->confirmedFrame();
        const auto Hash=Session->hash();
        auto* M=Pawn.FindComponentByClass<UMoverComponent>();
        auto* C=Pawn.FindComponentByClass<UCapsuleComponent>();
        auto* Liaison=Pawn.FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>();
        auto* Scene=Pawn.GetWorld()->GetPhysicsScene();auto* S=Scene?Scene->GetSolver():nullptr;
        // Never consult a PT handle outside the original safe condition.
        const bool bGT=IsInGameThread();
        const int32 ThreadMode=S?int32(S->GetThreadingMode()):-1;
        const bool bSingle=S&&S->GetThreadingMode()==Chaos::EThreadingModeTemp::SingleThread;
        const int32 Frozen=S&&bGT?int32(S->IsGameThreadFrozen()):-1;
        const int32 Shutting=S&&bGT?int32(S->IsShuttingDown()):-1;
        const bool bInspectTasks=S&&bGT&&bSingle&&Frozen==0&&Shutting==0;
        const int32 TasksComplete=bInspectTasks?int32(S->IsPendingTasksComplete()):-1;
        const int32 TasksPending=bInspectTasks?int32(S->AreAnyTasksPending()):-1;
        const int32 Resim=bInspectTasks&&TasksComplete==1&&TasksPending==0?
            int32(static_cast<const Chaos::FPhysicsSolverBase&>(*S).IsResimming()):-1;
        const bool QuietBefore=S&&PWGv3RigPrepare02::WitnessQuietSolver27(*S);
        const int32 ChaosBefore=QuietBefore?S->GetCurrentFrame():INDEX_NONE;
        const auto Prepared=PWGv3RigPrepare02::Prepare(Pawn,*Solver,V.Key,uint64_t(V.PlayerId),uint64_t(V.PawnEpoch),
            V.HX,V.HZ,Tick,Rev,NativeFrame);
        const bool QuietAfter=S&&PWGv3RigPrepare02::WitnessQuietSolver27(*S);
        const int32 ChaosAfter=QuietAfter?S->GetCurrentFrame():INDEX_NONE;
        int32 PT=0,SameFramePT=0;const TCHAR* FirstPTGap=TEXT("NONE");
        for(const auto& J:Prepared.Joints){
            if(J.Soft27.bPT){++PT;if(QuietAfter&&J.Soft27.ChaosFrame==ChaosAfter)++SameFramePT;}
            else if(FCString::Strcmp(FirstPTGap,TEXT("NONE"))==0)FirstPTGap=*J.Soft27.Gap;
        }
        // Pending NP simulation state is NOT proof of FinalizeFrame.
        // Read actual Mover cache separately; log its own last native frame.
        FMoverSyncState Pending;
        const bool bPending=Liaison&&Liaison->ReadPendingSyncState(Pending);
        const auto* PendingSeed=bPending?Pending.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>():nullptr;
        const auto* CachedSeed=M?M->GetSyncState().SyncStateCollection.FindDataByType<FPWGv3D32SyncState>():nullptr;
        const auto* PendingPose=bPending?Pending.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>():nullptr;
        const auto* CachedPose=M?M->GetSyncState().SyncStateCollection.FindDataByType<FMoverDefaultSyncState>():nullptr;
        const bool bSameSync=M&&bPending&&M->GetSyncState().HasSameContents(Pending);
        const int32 PendingNative=Liaison?Liaison->GetCurrentSimFrame():INDEX_NONE;
        const int32 CachedNative=M?M->GetLastTimeStep().ServerFrame:INDEX_NONE;
        const int32 CachedResim=M?int32(M->GetLastTimeStep().bIsResimulating):-1;
        const auto Actual=Solver->pose(V.Key);
        const auto MatchSeed=[&](const FPWGv3D32SyncState* Seed){
            return Seed&&Seed->Valid()&&Seed->bAuthorityBundle&&uint64_t(Seed->Epoch)==Epoch&&
                uint64_t(Seed->OwnId)==V.Key.id&&uint64_t(Seed->Frame)==Tick&&
                uint64_t(Seed->Revision)==Rev&&Seed->NativeOrigin==Clock->origin();
        };
        const auto MatchPose=[&](const FMoverDefaultSyncState* Pose){
            return C&&M&&Pose&&Pose->GetLocation_WorldSpace().Equals(Vector32(Actual.p),.1)&&
                Pose->GetLocation_WorldSpace().Equals(C->GetComponentLocation(),.1)&&
                Pose->GetVelocity_WorldSpace().Equals(Vector32(Actual.v),.1)&&
                Pose->GetVelocity_WorldSpace().Equals(M->GetVelocity(),.1);
        };
        FDesignedSPLease58 Receipt;
        const TCHAR* BindGap=BindDesignedLease58(GS,NativeFrame,Prepared,Receipt);
        const bool bUnchanged=Session->tick()==Tick&&Session->rev()==Rev&&Session->hash()==Hash&&
            Session->confirmedTick()==Confirmed&&Solver->confirmedFrame()==WorldConfirmed;
        const bool bPT=QuietBefore&&QuietAfter&&ChaosBefore>=0&&ChaosBefore==ChaosAfter&&
            Prepared.Joints.Num()==22&&PT==22&&SameFramePT==22;
        const bool bOutput=Receipt.bNativeReceipt&&MatchSeed(PendingSeed)&&MatchSeed(CachedSeed)&&
            MatchPose(PendingPose)&&MatchPose(CachedPose)&&bSameSync&&CachedResim==0&&
            int64_t(V.LastNativeFrame)+1==NativeFrame&&V.CommittedFrame==int32(Tick)&&
            int64_t(NativeFrame)==Clock->nextNative();
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP60_PT native=%d app=%llu gt=%d threading=%d single=%d frozen=%d shutting=%d tasks_complete=%d tasks_pending=%d resim=%d quiet_before=%d quiet_after=%d chaos_before=%d chaos_after=%d pt=%d/22 same_frame=%d first_gap=%s"),
            NativeFrame,(unsigned long long)Tick,int32(bGT),ThreadMode,int32(bSingle),Frozen,Shutting,TasksComplete,TasksPending,Resim,
            int32(QuietBefore),int32(QuietAfter),ChaosBefore,ChaosAfter,PT,SameFramePT,FirstPTGap);
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP60_BOUNDARY native=%d app=%llu rev=%llu session_confirmed=%llu world_confirmed=%llu pending_native=%d cached_native=%d cached_resim=%d previous_writer=%d committed_app=%d pending_seed_app=%d cached_seed_app=%d pending_seed_match=%d cached_seed_match=%d pending_pose_match=%d cached_pose_match=%d same_sync=%d native_receipt=%d bind_gap=%s pt_ready=%d output_candidate=%d current_confirmed=%d unchanged=%d admission=0 owner_changed=0"),
            NativeFrame,(unsigned long long)Tick,(unsigned long long)Rev,(unsigned long long)Confirmed,(unsigned long long)WorldConfirmed,
            PendingNative,CachedNative,CachedResim,V.LastNativeFrame,V.CommittedFrame,PendingSeed?PendingSeed->Frame:-1,CachedSeed?CachedSeed->Frame:-1,
            int32(MatchSeed(PendingSeed)),int32(MatchSeed(CachedSeed)),int32(MatchPose(PendingPose)),int32(MatchPose(CachedPose)),int32(bSameSync),
            int32(Receipt.bNativeReceipt),BindGap,int32(bPT),int32(bOutput),int32(Confirmed==Tick&&WorldConfirmed==Tick),int32(bUnchanged));
    }

    // CP62 samples actual marshalled Chaos PT settings. The request's D32
    // boundary and the eventual GT receipt are distinct clocks; never use
    // this asynchronous diagnostic as the current-frame owner lease.
    void FinishThread62(int32 NativeFrame,const PWGv3RigPrepare02::FThreadSnapshot62& R,const TCHAR* Gap){
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP62_PT request_native=%d request_app=%llu receipt_native=%d receipt_app=%llu chaos_frame=%d physics_context=%d pt=%d/22 same_frame=%d first_gap=%s admission=0 owner_changed=0"),
            ThreadNative62,(unsigned long long)ThreadApp62,NativeFrame,(unsigned long long)(Session?Session->tick():0),
            R.Frame,int32(R.bPhysicsContext),R.Rows.Num(),R.SameFrame,Gap);
        for(const auto& Row:R.Rows)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP62_ROW %s"),*Row);
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP62_BOUNDARY request_native=%d receipt_native=%d request_app=%llu receipt_app=%llu epoch=%llu revision=%llu pt_frame=%d first_gap=%s native_receipt=0 output_candidate=0 admission=0 owner_changed=0"),
            ThreadNative62,NativeFrame,(unsigned long long)ThreadApp62,(unsigned long long)(Session?Session->tick():0),
            (unsigned long long)ThreadKey62.epoch,(unsigned long long)ThreadRev62,R.Frame,Gap);
        ThreadMail62.Reset();ThreadRequest62=PWGv3RigPrepare02::FThreadRequest62{};
    }
    void StartThread62(const APWGv3SandboxGameState& GS,int32 NativeFrame,FPawn32& V,APawn& Pawn){
        ThreadApp62=Session->tick();ThreadRev62=Session->rev();ThreadNative62=NativeFrame;
        ThreadKey62=V.Key;ThreadPlayer62=V.PlayerId;ThreadGeneration62=V.PawnEpoch;ThreadPawn62=&Pawn;
        auto* Scene=Pawn.GetWorld()->GetPhysicsScene();auto* S=Scene?Scene->GetSolver():nullptr;
        ThreadSolver62=reinterpret_cast<UPTRINT>(S);
        const auto P=PWGv3RigPrepare02::Prepare(Pawn,*Solver,V.Key,uint64_t(V.PlayerId),uint64_t(V.PawnEpoch),
            V.HX,V.HZ,ThreadApp62,ThreadRev62,NativeFrame,&ThreadRequest62,MixedRoster77(GS));
        if(!S||!P.bCapsuleObserved||P.Joints.Num()!=22||ThreadRequest62.Keys.Num()!=22){
            FinishThread62(NativeFrame,{},TEXT("PT62_REQUEST_ROSTER_REFUSED"));return;}
        ThreadMail62=PWGv3RigPrepare02::QueueThreadSnapshot62(*S,ThreadRequest62);
        if(!ThreadMail62.IsValid()){FinishThread62(NativeFrame,{},TEXT("PT62_QUEUE_REFUSED"));return;}
    }
    void PollThread62(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        if(!ThreadMail62.IsValid())return;
        if(!DesignedSP58Requested(GS)||!Session||Session->rev()!=ThreadRev62||
           (*DesignedHost77()).Key!=ThreadKey62||(*DesignedHost77()).PlayerId!=ThreadPlayer62||(*DesignedHost77()).PawnEpoch!=ThreadGeneration62||
           !ThreadPawn62.IsValid()||(*DesignedHost77()).Pawn.Get()!=ThreadPawn62.Get()){
            FinishThread62(NativeFrame,{},TEXT("PT62_REQUEST_IDENTITY_DRIFT"));return;}
        auto* Pawn=ThreadPawn62.Get();auto* Scene=Pawn->GetWorld()->GetPhysicsScene();
        if(!Scene||reinterpret_cast<UPTRINT>(Scene->GetSolver())!=ThreadSolver62){
            FinishThread62(NativeFrame,{},TEXT("PT62_SOLVER_DRIFT"));return;}
        PWGv3RigPrepare02::FThreadSnapshot62 Snapshot;
        if(ThreadMail62->Output.Dequeue(Snapshot)){
            if(!PWGv3RigPrepare02::VerifyThreadRequest62(*Pawn,ThreadRequest62,DesignedMP77(GS))){
                FinishThread62(NativeFrame,{},TEXT("PT62_RECEIPT_ROSTER_DRIFT"));return;}
            if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPTransfer66"))&&Snapshot.bPhysicsContext&&
               Snapshot.Gap==TEXT("NONE")&&Snapshot.Rows.Num()==22&&Snapshot.SameFrame==22&&Snapshot.Frame>=0){
                VerifiedRoster66=ThreadRequest62;VerifiedChaosFrame66=Snapshot.Frame;bThreadRoster66=true;
            }
            FinishThread62(NativeFrame,Snapshot,*Snapshot.Gap);return;
        }
        if(Session->tick()<ThreadApp62||Session->tick()-ThreadApp62>120)
            FinishThread62(NativeFrame,{},TEXT("PT62_RECEIPT_TIMEOUT"));
    }

    // DEC001/B: authored planar joints are not a claim of Chaos parity.
    // The PT snapshot authenticates the roster; recheck it at the current
    // GT capture. Do not equate its asynchronous frame with the D32 tick.
    bool TryDesignedTransfer66(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPTransfer66"))||
           bTransferAttempt66||!bThreadRoster66||!MatchNativeBoundary64(GS,NativeFrame))return true;
        const bool bMixed=DesignedMP77(GS);
        const auto* Roster=MixedRoster77(GS);
        if(bMixed){
            // Both real authority writers must have published the same
            // completed native frame, including the remote AP's host writer.
            if(!Roster)return true;
            for(const auto& X:Pawns){
                auto* P=X.Pawn.Get();auto* M=P?P->FindComponentByClass<UMoverComponent>():nullptr;
                auto* L=P?P->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
                FMoverSyncState Pending;
                if(!M||!L||X.LastNativeFrame+1!=NativeFrame||X.CommittedFrame!=int32(Session->tick())||
                   M->GetLastTimeStep().ServerFrame!=X.LastNativeFrame||M->GetLastTimeStep().bIsResimulating||
                   L->GetCurrentSimFrame()!=X.LastNativeFrame||!L->ReadPendingSyncState(Pending)||
                   !NativeOutput64(X,*M,Pending)||!SameNativeOutput64(Pending,M->GetSyncState()))return true;
            }
        }
        bTransferAttempt66=true;
        auto& V=(*DesignedHost77());auto* Pn=V.Pawn.Get();
        auto Fail=[&](const TCHAR* Why){
            UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP66_ENTRY committed=0 restored=0 fatal=0 bodies=0 joints=0 gap=%s admission=0"),Why);return true;};
        if(!Pn||!PWGv3RigPrepare02::VerifyThreadRequest62(*Pn,VerifiedRoster66,DesignedMP77(GS)))
            return Fail(TEXT("TRANSFER66_ROSTER_DRIFT"));
        const auto Prepared=PWGv3RigPrepare02::Prepare(*Pn,*Solver,V.Key,uint64_t(V.PlayerId),uint64_t(V.PawnEpoch),
            V.HX,V.HZ,Session->tick(),Session->rev(),NativeFrame,nullptr,Roster);
        if(Prepared.Bodies.Num()!=23||Prepared.Joints.Num()!=22||
           Prepared.Bodies.ContainsByPredicate([](const PWGv3RigPrepare02::FBodyRow& B){return !B.bKinematic;}))
            return Fail(TEXT("TRANSFER66_CURRENT_KINEMATIC_ROSTER"));
        const auto In=PWGv3RigPrepare02::BuildDesignedSPNativeInput01(Prepared,*Solver,Roster);
        if(!In.IsSet()){
            PWGv3RigPrepare02::EmitDesignedSPPlan01(Prepared);
            return Fail(TEXT("TRANSFER66_DESIGNED_INPUT"));
        }
        auto Provider=std::make_unique<FDesignedSPTerrain58>(Terrain,PrimitiveGeometry);
        if(Terrain.empty()||!std::all_of(Terrain.begin(),Terrain.end(),[&](auto K){return Provider->owns(*Solver,K);})||
           !d32::p3::designTerrainRoute(In.GetValue().Domain,Terrain))return Fail(TEXT("TRANSFER66_TERRAIN"));
        auto L=std::make_unique<FDesignedSPLease58>();
        L->Pawn=Pn;L->Mover=Finalized64.GetValue().Mover;L->Capsule=Pn->FindComponentByClass<UCapsuleComponent>();
        L->Liaison=Pn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>();
        L->Controller=V.Controller;L->PlayerState=V.PlayerState;L->Stamp=Prepared.Capsule.stamp;L->Key=V.Key;
        L->bNativeReceipt=true;L->bAtomicHistoryCut66=!bMixed;
        if(bMixed){
            const auto* Peer=Pawns.FindByPredicate([&](const FPawn32& X){return X.Key!=V.Key;});
            const bool Remote=ClientRigOwnerRequested77();
            if(!Peer||(Remote?(!MixedPeer77(V,GS.GetWorld())||!LocalPeer77(*Peer,GS.GetWorld())):!MixedPeer77(*Peer,GS.GetWorld())))
                return Fail(TEXT("TRANSFER77_PEER"));
            L->bMixed77=true;L->Peer77=*Peer;L->bClientOwner77=Remote;
            if(Remote)L->RemoteOwner77=V;
            L->Connection77=CastChecked<APWGv3SandboxController>((Remote?V:*Peer).Controller.Get())->GetNetConnection();
            UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_INT17_OWNER player=%d generation=%d local=%d peer=%d"),V.PlayerId,V.PawnEpoch,int32(V.bLocal),Peer->PlayerId);
        }
        auto Fence=std::make_unique<FDesignedSPFence66>();Fence->Mesh=VerifiedRoster66.Mesh;
        TArray<UPrimitiveComponent*> Parts;Pn->GetComponents(Parts);
        for(auto* Part:Parts)Fence->Parts.Add(Part);
        L->Output=Fence.get();
        std::unique_ptr<FDesignedPose70> PoseView;
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPPose70"))){
            PoseView=std::make_unique<FDesignedPose70>();auto* Source=Fence->Mesh.Get();
            if(!Source||!PoseView->Capture(*Source,Prepared))return Fail(TEXT("TRANSFER70_POSE_CAPTURE"));
        }
        if(bMixed){
            // Real closed authoritative boundary: the two pending/cache
            // receipts were validated above. No cross-member SP history cut.
            const auto Old=Session->confirmedTick();
            const auto Confirmed=Session->confirm(Session->tick());
            if(Session->confirmedTick()!=Session->tick()||Solver->confirmedFrame()!=Session->tick())return false;
            L->bMixedBoundary80=true;
            UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_MP77_BARRIER native=%d app=%llu prior=%llu events=%d"),
                NativeFrame,(unsigned long long)Session->tick(),(unsigned long long)Old,int32(Confirmed.size()));
        }
        if(!L->prepare(Prepared.Capsule.stamp,V.Key,true))return Fail(TEXT("TRANSFER66_OUTPUT_FENCE"));
        const auto BeforeConfirmed=Session->confirmedTick();const auto BeforeHash=Session->hash();
        auto Candidate=std::make_unique<d32::p3::DesignedRigBoundary>(*Clock,Prepared.Capsule,*L,*Provider,Terrain);
        std::vector<d32::Event> Events;const auto& X=In.GetValue();
        const auto Receipt=Candidate->enter(Prepared.Capsule.stamp,true,X.Domain,X.Capsule,X.Bodies,X.Joints,X.Shapes,Events);
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP66_ENTRY committed=%d restored=%d fatal=%d bodies=%d joints=%d gap=%s index=%d prior_confirmed=%llu confirmed=%llu app=%llu chaos_roster_frame=%d mass=%.6f admission=%d"),
            int32(Receipt.committed),int32(Receipt.restored),int32(Receipt.fatal),Receipt.bodies,Receipt.joints,
            UTF8_TO_TCHAR(Receipt.gap),Receipt.index,(unsigned long long)BeforeConfirmed,(unsigned long long)Session->confirmedTick(),
            (unsigned long long)Session->tick(),VerifiedChaosFrame66,Receipt.mass,int32(Receipt.committed));
        if(Receipt.fatal)return false;
        if(!Receipt.committed)return Session->hash()==BeforeHash&&Session->confirmedTick()==BeforeConfirmed&&Pn->GetActorEnableCollision();
        NextId=Solver->highWater(); // structural IDs never reused after recovery
        DesignedPose70=std::move(PoseView);
        DesignedFence66=std::move(Fence);DesignedLease58=std::move(L);DesignedTerrain58=std::move(Provider);DesignedOwner58=std::move(Candidate);
        return DesignedLease58->OwnsActive()&&Session->confirmedTick()==Session->tick();
    }
    // Part B opt-in is consumed once, not repeated each tick. The old
    // capsule remains fully operational on any read-only refusal.
    bool PrepareDesignedSP58(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        PollThread62(GS,NativeFrame);
        ObserveNativeBoundary64(GS,NativeFrame);
        if(!TryDesignedTransfer66(GS,NativeFrame))return false;
        if(DesignedOwner58&&DesignedOwner58->active())return true;
        if(bDesignedSP58Attempted||!DesignedSP58Requested(GS)||!Session->tick())return true;
        bDesignedSP58Attempted=true;
        auto& V=(*DesignedHost77());auto* Pawn=V.Pawn.Get();
        if(!Pawn)return true;
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPBoundary60"))){
            if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPThreadSnapshot62")))StartThread62(GS,NativeFrame,V,*Pawn);
            else ProbeDesignedSPBoundary60(GS,NativeFrame,V,*Pawn);
            return true; // diagnostic only; never construct or enter the owner
        }
        const auto Prepared=PWGv3RigPrepare02::Prepare(*Pawn,*Solver,V.Key,uint64_t(V.PlayerId),uint64_t(V.PawnEpoch),
            V.HX,V.HZ,Session->tick(),Session->rev(),NativeFrame);
        auto L=std::make_unique<FDesignedSPLease58>();
        L->Gap=BindDesignedLease58(GS,NativeFrame,Prepared,*L);
        const auto Input=PWGv3RigPrepare02::BuildDesignedSPNativeInput01(Prepared,*Solver);
        // Verify the exact source terrain keys against native readback.
        // This scope is the immutable nine-segment Sandbox, not J1/J3.
        auto Provider=std::make_unique<FDesignedSPTerrain58>(Terrain,PrimitiveGeometry);
        bool bTerrain=Input.IsSet()&&!Terrain.empty();int32 TerrainCount=0;bool bRoute=false,bRecode=false;
        if(Input.IsSet()){
            for(auto K:Terrain){if(!Provider->owns(*Solver,K)){bTerrain=false;break;}++TerrainCount;}
            if(bTerrain){const auto Route=d32::p3::designTerrainRoute(Input.GetValue().Domain,Terrain);
                bRoute=bool(Route);bRecode=Route&&Route->recoded;}
        }
        const bool bGranted=L->prepare(Prepared.Capsule.stamp,V.Key,true);
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP58_OWNER native_frame=%d app_frame=%llu native_receipt=%d input=%d terrain=%d/%d route=%d recode=%d lease=%d gap=%s owner_changed=0 admission=0"),
            NativeFrame,(unsigned long long)Session->tick(),int32(L->bNativeReceipt),int32(Input.IsSet()),TerrainCount,int32(Terrain.size()),
            int32(bRoute),int32(bRecode),int32(bGranted),L->Gap);
        // Do not install an owner when the native release/output lease is
        // missing. In particular don't confirm history or relabel an old
        // Mover output as a rig output just to pass CP57's entry gate.
        if(!bGranted||!bRoute||!Input.IsSet()){
            DesignedLease58=std::move(L);return true;
        }
        // Real CP57 entry wiring, guarded by the unbound native output
        // fence. No confirmation watermark is advanced by this bridge.
        auto Candidate=std::make_unique<d32::p3::DesignedRigBoundary>(*Clock,Prepared.Capsule,*L,*Provider,Terrain);
        const auto& In=Input.GetValue();std::vector<d32::Event> Events;
        const auto R=Candidate->enter(Prepared.Capsule.stamp,true,In.Domain,In.Capsule,In.Bodies,In.Joints,In.Shapes,Events);
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP58_ENTRY committed=%d restored=%d fatal=%d gap=%s"),
            int32(R.committed),int32(R.restored),int32(R.fatal),UTF8_TO_TCHAR(R.gap));
        if(R.fatal)return false;
        if(R.committed){DesignedLease58=std::move(L);DesignedTerrain58=std::move(Provider);DesignedOwner58=std::move(Candidate);}
        return true;
    }
    // Separate dispatch before AdmitReadyPlayers and the ordinary mode/
    // input gate. Until the real output fence is installed, no live
    // DesignedOwner58 can be created or stepped.
    bool StepDesignedSP58(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        if(!DesignedSP58Requested(GS)||!DesignedOwner58||!DesignedOwner58->active()||
           !DesignedLease58||!DesignedLease58->OwnsActive())return false;
        // The CP57 same-world step is the only allowed solver advance.
        std::vector<d32::Event> Events;
        if(!DesignedHost77())return false;
        for(const auto& V:Pawns)if(V.LastNativeFrame+1!=NativeFrame||V.CommittedFrame!=int32(Session->tick()))return false;
        const double Start72=FPlatformTime::Seconds();
        d32::p3::DesignedRigBoundary::Action73 Arm;
        if(!DesignedOwner58->advance(DesignedOwner58->current(),NativeFrame,true,Events,bGetupRequested72,ArmDirection73,&Arm))return false;
        if(DesignedLease58->bMixed77){
            for(auto& V:Pawns)if(V.Key!=DesignedLease58->Key){
                const auto& Used=Clock->lastUsed();
                const auto I=std::find_if(Used.begin(),Used.end(),[&](const auto& X){return X.input.pawn==V.Key;});
                if(I==Used.end())return false;
                V.LastApplied=I->input;V.LastUsedNativeFrame=I->nativeFrame;V.bMissing=I->missing;
                if(!I->missing)V.LastCommandFrame=Session->tick();
                if(Session->tick()%15==0)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_MP77_PEER app=%llu native=%d player=%d missing=%d input=%.6f x=%.6f z=%.6f"),
                    (unsigned long long)Session->tick(),NativeFrame,V.PlayerId,int32(V.bMissing),V.LastApplied.targetX,Solver->pose(V.Key).p.x,Solver->pose(V.Key).p.z);
            }
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPArm73"))){
            const double Us=(FPlatformTime::Seconds()-Start72)*1e6;
            ++StepCount73;StepSum73+=Us;StepMax73=FMath::Max(StepMax73,Us);
            if(Arm.applied){
                ++ArmCount73;
                UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP73_ARM app=%llu native=%d action=%llu impulse=%.9g work_j=%.9g residual=%.9g angle_before=%.9g angle_after=%.9g relative_speed=%.9g"),
                    (unsigned long long)Session->tick(),NativeFrame,(unsigned long long)ArmCount73,Arm.impulse,Arm.work,Arm.residual,Arm.beforeAngle,Arm.afterAngle,Arm.relativeSpeed);
            }
            if(StepCount73%30==0)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP73_COST app=%llu samples=%llu mean_us=%.6f max_us=%.6f active_actions=%llu"),
                (unsigned long long)Session->tick(),(unsigned long long)StepCount73,StepSum73/StepCount73,StepMax73,(unsigned long long)ArmCount73);
        }
        if(bGetupRequested72&&Session->tick()%30==0)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP72_ASSIST app=%llu step_us=%.3f support=%d gap=%s"),
            (unsigned long long)Session->tick(),(FPlatformTime::Seconds()-Start72)*1e6,int32(DesignedOwner58->hasTerrainSupport()),UTF8_TO_TCHAR(LastRecoveryGap72));
        const auto& K=DesignedOwner58->bodies();const auto Pose=Solver->pose(K[0]);
        if(Session->tick()%15==0)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP66_STEP app=%llu native=%d bodies=23 joints=22 supported=%d pelvis_x=%.6f pelvis_z=%.6f capsule_enabled=0"),
            (unsigned long long)Session->tick(),NativeFrame,int32(DesignedOwner58->hasTerrainSupport()),Pose.p.x,Pose.p.z);
        return true;
    }
    // Root remains a non-colliding presentation of the actual rig COM.
    // No old capsule drive, no legacy D32 seed, no extra world step.
    bool PublishDesignedOutput66(UMoverComponent& M,const FSimulationTickParams& Params,FMoverTickEndData& Out){
        if(!DesignedOwner58||!DesignedOwner58->active()||!DesignedLease58||!DesignedLease58->OwnsActive()||
           DesignedLease58->Mover.Get()!=&M||!DesignedHost77()||Params.TimeStep.bIsResimulating||
           Params.TimeStep.StepMs!=16.||int64(Params.TimeStep.ServerFrame)+1!=Clock->nextNative())return false;
        auto& V=(*DesignedHost77());auto* C=DesignedLease58->Capsule.Get();
        const auto* Start=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        if(!C||!Start||Params.MovingComps.UpdatedComponent.Get()!=C||
           V.LastNativeFrame+1!=Params.TimeStep.ServerFrame||uint64(V.CommittedFrame)+1!=Session->tick())return false;
        FVector Pos=FVector::ZeroVector,Vel=FVector::ZeroVector;double Mass=0;
        for(auto K:DesignedOwner58->bodies()){
            auto Id=Solver->nativeBody(K);if(!Solver->bindingValid(K)||!b2Body_IsEnabled(Id))return false;
            const auto Q=Solver->pose(K);const double W=b2Body_GetMass(Id);
            if(!FMath::IsFinite(W)||W<=0||!d32::finite(Q.p)||!d32::finite(Q.v))return false;
            Pos+=Vector32(Q.p)*W;Vel+=Vector32(Q.v)*W;Mass+=W;
        }
        if(!FMath::IsFinite(Mass)||Mass<=0)return false;Pos/=Mass;Vel/=Mass;
        A::FResolvedTick R;R.Start=A::ToPlane(Start->GetLocation_WorldSpace());
        R.Move.valid=true;R.Move.center=A::ToPlane(Pos);R.Move.velocity=A::ToPlane(Vel);
        R.Move.displacement=R.Move.center-R.Start;R.TargetRotation=Start->GetOrientation_WorldSpace().Quaternion();
        R.AngularVelocity=FVector::ZeroVector;R.bReady=true;R.Revision=int32(Session->rev());
        const FName Mode=Params.StartState.SyncState.MovementMode;
        if(!A::Commit(M,Params,Out,R,false,Mode,Mode))return false;
        auto& Ctl=Out.SyncState.SyncStateCollection;
        Ctl.RemoveDataByType(FPWGv3D32SyncState::StaticStruct());
        if(Ctl.FindDataByType<FPWGv3D32SyncState>())return false;
        Ctl.FindOrAddMutableDataByType<FMoverDefaultSyncState>().MoveDirectionIntent=FVector::ZeroVector;
        V.LastNativeFrame=Params.TimeStep.ServerFrame;V.CommittedFrame=int32(Session->tick());V.CommittedPosition=Pos;
        const auto* Cmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FCharacterDefaultInputs>();
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPViewport74"))){
            const auto* PC=Cast<APlayerController>(V.Controller.Get());
            const bool Raw=PC&&PC->IsLocalController()&&PC->IsInputKeyDown(EKeys::SpaceBar);
            if(Raw&&!bRawSpace74)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP74_INPUT app=%llu native=%d raw_space=1 cmd=%d jump_edge=%d jump_held=%d"),
                (unsigned long long)Session->tick(),V.LastNativeFrame,int32(Cmd!=nullptr),
                Cmd?int32(Cmd->bIsJumpJustPressed):-1,Cmd?int32(Cmd->bIsJumpPressed):-1);
            bRawSpace74=Raw;
        }
        ArmDirection73=0;
        if(!bGetupRequested72&&Session->tick()>=30&&Cmd&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPArm73"))){
            const FVector Input=Cmd->GetMoveInput_WorldSpace();
            if(!Input.ContainsNaN()&&FMath::Abs(Input.X)>.01){
                ArmDirection73=Input.X>0?1.:-1.;
                if(!bArmInputReported73){
                    bArmInputReported73=true;
                    UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP73_COMMAND app=%llu native=%d input_x=%.6f direction=%.0f"),
                        (unsigned long long)Session->tick(),V.LastNativeFrame,Input.X,ArmDirection73);
                }
            }
        }
        if(!bGetupRequested72&&Session->tick()>=30&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPRecovery72"))&&
           Cmd&&(Cmd->bIsJumpJustPressed||Cmd->bIsJumpPressed)){
            bGetupRequested72=true;GetupFrame72=Session->tick();
            UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP72_COMMAND app=%llu native=%d edge=%d held=%d"),
                (unsigned long long)GetupFrame72,V.LastNativeFrame,int32(Cmd->bIsJumpJustPressed),int32(Cmd->bIsJumpPressed));
        }
        if(Session->tick()%15==0)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP66_OUTPUT app=%llu native=%d root_x=%.6f root_z=%.6f capsule_collision=0 old_seed=0"),
            (unsigned long long)Session->tick(),V.LastNativeFrame,Pos.X,Pos.Z);
        return true;
    }
    bool TryRecover72(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        if(!bGetupRequested72||!DesignedOwner58||!DesignedOwner58->active()||!DesignedLease58||
           Session->tick()<GetupFrame72+30||!DesignedOwner58->hasTerrainSupport())return true;
        if(!DesignedHost77())return false;
        auto& L=*DesignedLease58;auto& V=(*DesignedHost77());auto* M=L.Mover.Get();auto* Liaison=L.Liaison.Get();
        auto* Pn=L.Pawn.Get();auto* C=L.Capsule.Get();
        if(!L.OwnsActive()||!M||!Liaison||!Pn||!C||!GS.bFixtureReady||uint64(GS.ReadyEpoch)+1!=Epoch||
           V.LastNativeFrame+1!=NativeFrame||V.CommittedFrame!=int32(Session->tick())||
           V.Key!=L.Key||V.Pawn.Get()!=Pn||V.PlayerId!=int32(L.Stamp.player)||V.PawnEpoch!=int32(L.Stamp.pawnGeneration))return false;
        if(M->GetLastTimeStep().ServerFrame!=V.LastNativeFrame||M->GetLastTimeStep().bIsResimulating||
           Liaison->GetCurrentSimFrame()!=V.LastNativeFrame)return true;
        FMoverSyncState Pending;if(!Liaison->ReadPendingSyncState(Pending))return true;
        const auto& Cached=M->GetSyncState();
        const auto* P=Pending.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* Q=Cached.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        if(!P||!Q||!Pending.HasSameContents(Cached)||Pending.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>()||
           !P->GetLocation_WorldSpace().Equals(V.CommittedPosition,.1)||
           !P->GetLocation_WorldSpace().Equals(C->GetComponentLocation(),.1)||
           !P->GetLocation_WorldSpace().Equals(Q->GetLocation_WorldSpace(),.001)||
           !P->GetVelocity_WorldSpace().Equals(Q->GetVelocity_WorldSpace(),.001))return true;
        if(L.bMixed77){
            if(!DesignedMP77(GS))return false;
            const auto* Peer=Pawns.FindByPredicate([&](const FPawn32& X){return X.Key!=V.Key;});
            auto* PnPeer=Peer?Peer->Pawn.Get():nullptr;
            auto* PM=PnPeer?PnPeer->FindComponentByClass<UMoverComponent>():nullptr;
            auto* PL=PnPeer?PnPeer->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
            FMoverSyncState PeerPending;
            if(!Peer||!PM||!PL||Peer->LastNativeFrame+1!=NativeFrame||Peer->CommittedFrame!=int32(Session->tick())||
               PM->GetLastTimeStep().ServerFrame!=Peer->LastNativeFrame||PM->GetLastTimeStep().bIsResimulating||
               PL->GetCurrentSimFrame()!=Peer->LastNativeFrame||!PL->ReadPendingSyncState(PeerPending)||
               !NativeOutput64(*Peer,*PM,PeerPending)||!SameNativeOutput64(PeerPending,PM->GetSyncState()))return true;
        }
        L.bRecoveryReceipt72=true;std::vector<d32::Event> Events;
        const auto Before=DesignedOwner58->current();const auto R=DesignedOwner58->recover(Before,true,Events);
        L.bRecoveryReceipt72=false;++RecoveryTries72;LastRecoveryGap72=R.gap;
        if(RecoveryTries72==1||RecoveryTries72%30==0||R.committed||R.fatal)
            UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP72_RECOVER app=%llu native=%d committed=%d restored=%d fatal=%d gap=%s mass=%.6f angular=%.6f momentum_x=%.6f momentum_z=%.6f"),
                (unsigned long long)Before.tick,NativeFrame,int32(R.committed),int32(R.restored),int32(R.fatal),UTF8_TO_TCHAR(R.gap),R.mass,R.angular,R.momentum.x,R.momentum.z);
        if(R.fatal)return false;
        if(!R.committed)return L.OwnsActive();
        bRecovered72=true;bGetupRequested72=false;
        if(DesignedPose70)DesignedPose70.reset();
        return !DesignedOwner58->active()&&Pn->GetActorEnableCollision()&&Solver->bindingValid(V.Key)&&b2Body_IsEnabled(Solver->nativeBody(V.Key))&&Session->members().size()==size_t(Pawns.Num());
    }
    bool PublishRigPose78(FPWGv3RigPose78& Out)const{
        if(!DesignedLease58||!DesignedLease58->bMixed77||!Session)return true;
        const auto* H=DesignedHost77();
        if(!H||Session->tick()>MAX_int32||Session->rev()>MAX_int32||Epoch>MAX_int32)return false;
        const bool Active=DesignedOwner58&&DesignedOwner58->active();
        if(!Active&&!Out.bActive)return true;
        // Update at most 10 Hz (60 Hz domain). First active and final
        // inactive transitions are immediate, with the new revision.
        if(Active&&Out.bActive&&Out.Epoch==int32(Epoch)&&Out.Revision==int32(Session->rev())&&
           int64(Session->tick())-Out.Frame<6)return true;
        FPWGv3RigPose78 Next;Next.Epoch=int32(Epoch);Next.Frame=int32(Session->tick());
        Next.Revision=int32(Session->rev());Next.Player=H->PlayerId;Next.Generation=H->PawnEpoch;Next.bActive=Active;
        if(Active){
            if(!DesignedPose70||DesignedPose70->LastFrame!=Session->tick()||!DesignedPose70->View.IsValid())return false;
            const auto* V=DesignedPose70->View.Get();Next.Packed.Reserve(207);
            auto Q=[&](double X,double Scale){
                if(!FMath::IsFinite(X)||FMath::Abs(X*Scale)>32760.)return false;
                Next.Packed.Add(int16(FMath::RoundToInt(X*Scale)));return true;};
            for(int32 I=0;I<23;++I){
                const auto T=V->GetBoneTransform(DesignedPose70->Bones[I]);
                if(!FDesignedPose70::Valid(T))return false;
                const auto P=T.GetLocation(),S=T.GetScale3D();const auto R=T.Rotator();
                if(!Q(P.X,2)||!Q(P.Y,2)||!Q(P.Z,2))return false;
                Next.Packed.Add(int16(FRotator::CompressAxisToShort(R.Pitch)));
                Next.Packed.Add(int16(FRotator::CompressAxisToShort(R.Yaw)));
                Next.Packed.Add(int16(FRotator::CompressAxisToShort(R.Roll)));
                if(!Q(S.X,1000)||!Q(S.Y,1000)||!Q(S.Z,1000))return false;
            }
        }
        if(!Next.Valid())return false;Out=MoveTemp(Next);
        if(Out.Frame%60<6||!Out.bActive)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_MP78_TX app=%d rev=%d player=%d generation=%d active=%d values=%d payload_bytes=%d"),
            Out.Frame,Out.Revision,Out.Player,Out.Generation,int32(Out.bActive),Out.Packed.Num(),Out.Packed.Num()*2+21);
        return true;
    }
    bool PresentDesigned70(APWGv3DynamicPlayground& Owner){
        if(!DesignedPose70)return true;
        if(!DesignedOwner58||!DesignedOwner58->active()){DesignedPose70.reset();return true;}
        if(!DesignedLease58||!DesignedLease58->OwnsActive())return false;
        if(!DesignedPose70->Present(Owner,*Solver,*DesignedOwner58,Session->tick()))return false;
        // Exact native game viewport only. The screenshot is a one-shot
        // witness after confirmed presentation; never part of physics cost.
        if(!bViewportRequested74&&ArmCount73>=10&&Owner.GetNetMode()==NM_Standalone&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPViewport74"))&&
           GEngine&&GEngine->GameViewport&&GEngine->GameViewport->GetWorld()==Owner.GetWorld()&&
           !FScreenshotRequest::IsScreenshotRequested()){
            const FString File=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("ChatGPT/Rig74Viewport.png"));
            if(!IFileManager::Get().FileExists(*File)){
                bViewportRequested74=true;
                UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP74_VIEWPORT app=%llu engine_frame=%llu path=%s"),
                    (unsigned long long)Session->tick(),(unsigned long long)GFrameCounter,*File);
                FScreenshotRequest::RequestScreenshot(File,false,false,false,FIntRect(),true);
            }
        }
        return true;
    }
    void DrawDesigned66(UWorld* W)const{
        if(!W||!DesignedOwner58||!DesignedOwner58->active()||DesignedPose70)return;
        const auto& K=DesignedOwner58->bodies();
        for(const auto& Rule:d32::p3::designedSP::rules){
            auto P=Vector32(Solver->pose(K[Rule.child]).p),Q=Vector32(Solver->pose(K[Rule.parent]).p);
            P.Y=Q.Y=-70;DrawDebugLine(W,P,Q,FColor::Green,false,.05f,0,3.f);
        }
        for(auto Key:K){auto P=Vector32(Solver->pose(Key).p);P.Y=-70;DrawDebugPoint(W,P,6,FColor::Green,false,.05f);}
    }
    // Called by the independent authority-only NP model, before any Mover
    // Exact original AST standing/crouching geometry, not an arbitrary
    // collision relaxation. The portable stance command owns the solver edit.
    static bool IsNativeStancePair(float Radius,float OldHalf,float NewHalf){
        return FMath::IsNearlyEqual(Radius,30.f,.01f)&&
            ((FMath::IsNearlyEqual(OldHalf,86.f,.01f)&&FMath::IsNearlyEqual(NewHalf,60.f,.01f))||
             (FMath::IsNearlyEqual(OldHalf,60.f,.01f)&&FMath::IsNearlyEqual(NewHalf,86.f,.01f)));
    }
    // model at the same fixed output frame. Actor Tick never advances physics.
    bool StepDomain(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        // A prepared pair is not an armed continuation of the native clock.
        if(FrozenResetSeeds.IsSet())return false;
        if(DesignedOwner58&&DesignedOwner58->active()){
            if(!TryRecover72(GS,NativeFrame))return false;
            if(DesignedOwner58->active())return StepDesignedSP58(GS,NativeFrame);
        }
        using Phase=d32::terrain::j3::MembershipPhase;
        // No skipped/catch-up ticks: either cleanup is proven at the very next
        // native frame, or the original domain is terminally closed.
        if(AttachedLogout&&!BeginAttachedRetirement(GS,NativeFrame))return false;
        if(!PollJoiningCancellation(GS))return false;
        if(AttachedDormant&&AttachedDormant->CancelRequested&&!AttachedDormant->Retired&&
           J3Members&&J3Members->phase()==Phase::Joining){
            if(!BeginJoiningRetirement(GS,NativeFrame))return false;
        }
        if(bAttached&&J3Members&&J3Members->phase()==Phase::Joining){
            // Joining retains its exact neutral remote writer and live
            // host; only the full aligned adoption gate can change phase.
            if(!AttachedDormantMatches(GS))return AbortAttachedDormant(TEXT("joining_owner"));
            if(AttachedDormant->PairTag){
                if(!AttachedDormant->LiveRemote||AttachedDormant->LiveRemote->seed.frame!=Session->tick()||
                   !AttachedMoverBoundary(true))return AbortAttachedDormant(TEXT("joining_previous_native_output"));
                (void)ObserveLivePreparedOutput(GS); // witness only, never blocks host
                if(AttachedDormant->AlignedReceipt)
                    (void)TryAdoptPreparedAtBoundary(GS,NativeFrame); // denied: keep Joining/CP28
            }else if(AttachedDormant->Offer||int64_t(NativeFrame)!=AttachedDormant->Native||Session->tick()!=AttachedDormant->Before)
                return AbortAttachedDormant(TEXT("awaiting_install_owner"));
        }
        if(AttachedPrepared&&!PollAttachedPrepared(GS))return false;
        if(bAttached&&J3Members&&J3Members->phase()==Phase::HostOnly&&
           (!AttachedHostContext(GS)||!AttachedMoverBoundary(false)))return AbortAttachedLogout(TEXT("hostonly_previous_output"));
        if(!Clock||!Clock->healthy()||int64_t(NativeFrame)!=Clock->nextNative()||!GS.bFixtureReady||!FixtureEpochMatches(GS))return false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(J2Pending&&J2Pending->NativeAdmitted&&!J2Pending->GameplayReleased&&!J2Pending->RetirementQueued){
            const TCHAR* Reason=TEXT("deadline");
            if(!J2ExactNativePair(GS,&Reason)||std::chrono::steady_clock::now()>=J2Pending->Pin.deadline){
                UE_LOG(LogGP020C,Display,TEXT("GP050_J2_BARRIER_DENY reason=%s native=%d tick=%llu"),Reason,NativeFrame,(unsigned long long)Clock->tick());
                if(!CancelJ2Exact())return false;
            }else if(!PublishJ2AtBoundary(GS,NativeFrame))return false;
        }
#endif
        if(!AdmitReadyPlayers(GS))return false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(J2Pending&&!J2Pending->NativeAdmitted&&J3Members&&J3Members->phase()==Phase::HostOnly&&
           !AdmitJ2AtBoundary(GS,NativeFrame))return false;
#endif
        if(R3Spec&&bR3NeutralStarted&&!bR3ActivatedSent&&Joint->checkpointPairPending()&&!FinishR3Pair(GS,NativeFrame))return false;
        if(!ConfirmPresentedBoundary(GS,NativeFrame))return false;
        // Fail closed before advancing if a departing/HostOnly Attached
        // roster still has a live transport owner or lacks the original host.
        if(bAttached&&J3Members&&(J3Members->phase()==Phase::Departing||J3Members->phase()==Phase::HostOnly)){
            const auto* Host=Pawns.FindByPredicate([&](const FPawn32& V){return V.bLocal;});
            if(J3Peer||!Host||!J3NativeMatches(*Host)||!J3Members->isHost(uint64_t(Host->PlayerId),uint64_t(Host->PawnEpoch),Host->Key)||
               !(J3Members->phase()==Phase::HostOnly?AttachedHostContext(GS):
                 (AttachedDormant&&AttachedDormant->CancelRequested?JoiningCancellationContext(GS):AttachedHostAlone(GS))))
                return AbortAttachedLogout(TEXT("hostonly_boundary_owner"));
        }
        // Only a genuine verified ingress can create this owned pending
        // reservation. Public login remains closed; no synthetic provider.
        if(bAttached&&J3Members&&J3Members->phase()==Phase::HostOnly&&AttachedPrepared&&
           !AttachedPrepared->Cancelled&&AttachedPrepared->PairStaged&&AttachedPrepared->OwnsQuarantine){
            const auto Result=AdmitPresentedAtBoundary(GS,NativeFrame);
            if(Result==d32::terrain::j3::JoinResult::Poisoned)return false;
        }
        const uint64_t Next=Session->tick()+1;
        std::vector<d32::Command> StanceChanges;
        for(auto& V:Pawns){
            if(std::find(PendingRetire.begin(),PendingRetire.end(),V.Key)!=PendingRetire.end())continue;
            auto* Pn=V.Pawn.Get();auto* M=Pn?Pn->FindComponentByClass<UMoverComponent>():nullptr;
            const auto* PS=Pn?Pn->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
            if(!Pn||!Pn->HasAuthority()||!Pn->GetController()||!M||!PS||PS!=V.PlayerState.Get()||PS->PawnEpoch!=V.PawnEpoch)return false;
            if(bJ3&&!J3NativeMatches(V))return false;
            const auto Mode=M->GetMovementModeName();
            if(Mode!=TEXT("Walking")&&Mode!=TEXT("Falling")&&Mode!=TEXT("Sliding"))return false; // explicit ownership gate; no dual solver
            if((!Joint||StandaloneJointStanceReady32())&&!bNativeRequested&&!Clock->structuralOccupied()&&PendingRetire.empty()){
                const auto* C=Cast<UCapsuleComponent>(M->GetUpdatedComponent());
                if(!C||!FMath::IsNearlyEqual(V.HX,C->GetScaledCapsuleRadius(),.01f))return false;
                const float NewHalf=C->GetScaledCapsuleHalfHeight();
                if(!FMath::IsNearlyEqual(V.HZ,NewHalf,.01f)){
                    // Several fixed NP ticks may execute in a single engine
                    // frame. Mover's cached final presentation can still be
                    // the earlier standing output. The actual NP pending
                    // state owns the last completed native output.
                    auto* L=Pn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>();
                    FMoverSyncState Pending;
                    const bool Read=L&&L->ReadPendingSyncState(Pending);
                    const auto* Native=Read?Pending.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>():nullptr;
                    const auto* Prior=Read?Pending.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>():nullptr;
                    const auto Old=Solver->pose(V.Key);
                    const auto Expected=Vector32(Old.p)+FVector(0,0,NewHalf-V.HZ);
                    const auto Actual=C->GetComponentLocation();
                    const bool NetworkProof=Prior&&Prior->Valid()&&Prior->bAuthorityBundle&&
                        uint64_t(Prior->Epoch)==Epoch&&uint64_t(Prior->OwnId)==V.Key.id&&
                        uint64_t(Prior->Frame)==Session->tick()&&uint64_t(Prior->Revision)==Session->rev()&&
                        Prior->NativeOrigin==Clock->origin();
                    const auto& Local=V.StandaloneStance;
                    const bool LocalProof=!Prior&&StandaloneJointStanceReady32()&&V.bLocal&&
                        Pn->IsLocallyControlled()&&Local&&Local->Epoch==Epoch&&Local->Frame==Session->tick()&&
                        Local->Revision==Session->rev()&&Local->NativeFrame==V.LastNativeFrame&&
                        FMath::IsNearlyEqual(Local->OldHalf,V.HZ,.01f)&&FMath::IsNearlyEqual(Local->NewHalf,NewHalf,.01f);
                    if(!IsNativeStancePair(V.HX,V.HZ,NewHalf)||!Native||(!NetworkProof&&!LocalProof)||
                       V.LastNativeFrame+1!=NativeFrame||
                       V.CommittedFrame!=int32(Session->tick())||!V.CommittedPosition.Equals(Expected,.2)||
                       V.Controller.Get()!=Pn->GetController()||C->IsSimulatingPhysics()||
                       !Native->GetLocation_WorldSpace().Equals(Actual,.1)||
                       !Actual.Equals(Expected,.2)||!Solver->bindingValid(V.Key)){
                        const auto* Cached=M->GetSyncState().SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
                        UE_LOG(LogGP020C,Error,TEXT("GP020D32_STANCE_BOUNDARY_DENY pawn=%s read=%d prior=%d prior_frame=%d prior_rev=%d app=%llu rev=%llu native=%d last=%d committed=%d expected=%s actual=%s pending=%s cached=%s"),
                            *GetNameSafe(Pn),int32(Read),int32(Prior!=nullptr),Prior?Prior->Frame:-1,Prior?Prior->Revision:-1,
                            (unsigned long long)Session->tick(),(unsigned long long)Session->rev(),NativeFrame,V.LastNativeFrame,V.CommittedFrame,
                            *Expected.ToString(),*Actual.ToString(),Native?*Native->GetLocation_WorldSpace().ToString():TEXT("none"),
                            Cached?*Cached->GetLocation_WorldSpace().ToString():TEXT("none"));
                        return false;
                    }
                    d32::Command Change{d32::Command::ResizePawnCapsule,V.Key};
                    Change.value=NewHalf;Change.half={V.HX,V.HZ};StanceChanges.push_back(Change);
                    V.StandaloneStance.reset();
                }
            }
        }
        // Part B lease preflight has no state writes and cannot consume
        // the independent CP55 part A diagnostic attempt.
        if(!PrepareDesignedSP58(GS,NativeFrame))return false;
        if(DesignedOwner58&&DesignedOwner58->active())return StepDesignedSP58(GS,NativeFrame);
        // Separate opt-in RIG preparation only. No command, world step,
        // ownership change or change to the original mode gate. Never MP,
        // terrain joint runtime, native pendulum, or H03 diagnostic scope.
        if(!(FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPBoundary60"))&&DesignedSP58Requested(GS))&&
           !bRigPrepare02Attempted&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigPrepare02"))&&
           !FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace"))&&
           !Joint&&!bJ3&&!bAttached&&!bNativeRequested&&PendingRetire.empty()&&Pawns.Num()==1&&
           GS.GetNetMode()==NM_Standalone&&GS.HasAuthority()&&Session->tick()>0&&
           Solver&&Clock->topologyStable()&&Session->members().size()==1){
            auto& V=Pawns[0];auto* Pn=V.Pawn.Get();
            if(Pn&&V.bLocal&&Session->members()[0]==V.Key&&V.PlayerId>0&&V.PawnEpoch>0&&
               V.Controller.Get()==Pn->GetController()&&V.PlayerState.Get()==Pn->GetPlayerState()){
                bRigPrepare02Attempted=true;
                const auto Prepared=PWGv3RigPrepare02::Prepare(*Pn,*Solver,V.Key,uint64_t(V.PlayerId),uint64_t(V.PawnEpoch),
                    V.HX,V.HZ,Session->tick(),Session->rev(),NativeFrame);
                PWGv3RigPrepare02::Emit(Prepared);
                // Separate opt-in diagnostic. Same owner, same completed
                // frame, no additional physics step or fixture admission.
                if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDisabledOwnerProbe25"))){
                    const auto Receipt=PWGv3RigPrepare02::ProbeDisabledAtOwner(Prepared,*Solver);
                    PWGv3RigPrepare02::EmitDisabledOwnerProbe(Prepared,Receipt);
                    if(Receipt.fatal)return false; // never advance a failed restore
                }
            }
        }
        // Bounded fixture telemetry: ordered pair list, no per-pawn solver step.
        PairSamples.clear();
        for(auto& Pn:Pawns){
            if(bAttached&&AttachedFixture){const auto& G=AttachedFixture->unbound.group;PairSamples.push_back({Pn.Key,G.bodies[1]});PairSamples.push_back({Pn.Key,G.bodies[2]});}
            for(auto& O:Objects)if(O.Key!=Rod)PairSamples.push_back({Pn.Key,O.Key});
            // The broad contact diagnostics are not input to the solver.
            // In the complete local basin, keep the actual support witness
            // rather than probing every static contour on each microstep.
            if(J1Active.isGuidedBasinLocal()){
                const auto Ground=Solver->ground(Pn.Key);
                if(Ground.support.id)PairSamples.push_back({Pn.Key,Ground.support});
            }else for(auto T:Terrain)PairSamples.push_back({Pn.Key,T});
        }
        for(int32 I=0;I<Pawns.Num();++I)for(int32 J=I+1;J<Pawns.Num();++J)PairSamples.push_back({Pawns[I].Key,Pawns[J].Key});
        for(auto& O:Objects)if(O.Key!=Rod)for(auto T:Terrain)PairSamples.push_back({O.Key,T});
        std::vector<d32::Event> MembershipEvents;
        bool bJointChanged=false;
        namespace GC=d32::terrain::j3::gripcutover;
        namespace TW=d32::terrain::j3::traversalwire;
        std::vector<GC::Witness> GripWitnesses;
        pwg::j1::BoundLease GripCutoverBound;
        std::optional<d32::wire::Packet> NativeGripCompleted;
        pwg::j1::BoundLease NativeGripCutoverBound;
        bool NativeGripCarried=false;
        if(Joint){
            const bool Inject=bJ2RejectNext&&Joint->readyForCommit();
            const bool F6=PWGv3F6UE::Enabled();
            const double Start=F6?FPlatformTime::Seconds():0.;
            // The existing owner supplies the exact old immutable offer and
            // real old capsule witnesses from inside native pre-CAS proof.
            struct FGripBefore {
                d32::Key Pawn;
                d32::terrain::j3::TerrainActionDependency Offer;
                d32::wire::ActionStamp Stamp;
                d32::XZ Center,OtherCenter;
            };
            std::array<std::optional<FGripBefore>,2> Before{};
            d32::terrain::StaticGripProfile Policy;
            d32::terrain::NativeGripPolicy NativePolicy;
            if(Joint->readyForCommit()&&JointInteractive()&&bJ3&&!bAttached&&(!F5||F5->ProductMode())&&NativeObjectContract&&
               SelectedTraversalReceipt32()==d32::wire::TraversalReceipt::Version2Owners&&J3Peer&&Pawns.Num()==2&&
               J3Members&&J3Members->phase()==d32::terrain::j3::MembershipPhase::Pair&&
               J3NativeMatches(Pawns[0])&&J3NativeMatches(Pawns[1])){
                const auto Old=Joint->bundle();const auto Closure=Old?VaultGeometry(Old->bound):nullptr;
                const auto* Remote=Pawns.FindByPredicate([](const FPawn32& V){return !V.bLocal;});
                if(Closure&&Remote&&J3Peer->Installed(Old->bound->id.content.nextTx)){
                    auto Registry=AuthorityRegistry();
                    if(Registry)NativeGripCompleted=Joint->capture(std::move(*Registry),uint64(Remote->PlayerId),SelectedTraversalReceipt32());
                    if(NativeGripCompleted){
                        // No oversized attachment can authorize an untransmittable hold.
                        const auto OldBytes=d32::wire::encode(*NativeGripCompleted,d32::wire::Profile::Legacy,Joint->transportProfile(),SelectedTraversalReceipt32());
                        if(OldBytes&&OldBytes->size()+d32::wire::HeaderBytes<d32::wire::transport::cutover(Joint->transportProfile())){
                            NativePolicy=[&,Closure](d32::Key Key,const pwg::traversal::ActionState& Action,const pwg::j1::BoundLease& NextBound)->std::optional<d32::terrain::NativeGripProof>{
                                const auto* V=Pawns.FindByPredicate([&](const FPawn32& P){return P.Key==Key;});
                                if(!V||!V->CatchOffer||!ExactHeldNativeOffer32(Action,V->CatchOffer->Dependency,Closure->bound(),Key,Clock->tick()))return {};
                                const auto& O=V->CatchOffer->Dependency;
                                const auto* Def=V->CatchCatalogue.FindByPredicate([&](const auto& X){return X.Definition.id==O.definition&&X.Definition.revision==O.definitionRevision&&X.Definition.assetRevision==O.assetRevision;});
                                const auto Candidate=d32::terrain::j3::GeometryClosure::deriveVerified(NextBound,J1Active);
                                if(!Def||!Candidate)return {};
                                const auto OldSize=d32::wire::encode(*NativeGripCompleted,d32::wire::Profile::Legacy,Joint->transportProfile(),SelectedTraversalReceipt32());
                                // Upper bound actual new topology with two action stamps; no transfer past cap.
                                const size_t NewSize=d32::wire::bytesFor(NextBound->source->totalRuns,NativeGripCompleted->seed.bodies.size(),0,0,2)+2*(1+d32::wire::ActionStampBytes)+1+NativeGripCompleted->seed.objectOwners.size()*d32::wire::ObjectOwnerBytes;
                                if(!OldSize||GC::NativeHeader+OldSize->size()+NewSize>d32::wire::transport::cutover(Joint->transportProfile()))return {};
                                return TW::NativeGripCutoverProof::prove(O,{Def->Definition,Def->Required,Def->Grips},*Closure,*Candidate,*NativeObjectContract,
                                    *NativeGripCompleted,J3Roster(),NativeGripCompleted->seed.ownPlayer,Key,[&](d32::Key K){return Solver->bindingValid(K);});
                            };
                        }
                    }
                }
            }
            if(Joint->readyForCommit()&&JointInteractive()&&bJ3&&!bAttached&&(!F5||F5->ProductMode())&&
               J3Members&&J3Members->phase()==d32::terrain::j3::MembershipPhase::Pair&&
               J3Peer&&Pawns.Num()==2&&Objects.Num()==0&&APWGv3DynamicPlayground::TraversalNPRequested()&&
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchMotor"))){
                namespace T=pwg::traversal;
                const auto Old=Joint->bundle();
                if(Old&&J3Peer->Installed(Old->bound->id.content.nextTx)){
                    GripWitnesses.reserve(2);
                    Policy=[&,Old](d32::Key Key,const T::ActionState& Action)->std::optional<T::LedgeProfile>{
                        if(!J3NativeMatches(Pawns[0])||!J3NativeMatches(Pawns[1]))return {};
                        const int32 I=Pawns.IndexOfByPredicate([&](const FPawn32& V){return V.Key==Key;});
                        if(I<0||I>=2||Before[size_t(I)])return {};
                        const auto& V=Pawns[I];
                        if(!V.CatchOffer||!ExactHeldOffer32(Action,V.CatchOffer->Dependency))return {};
                        const auto& O=V.CatchOffer->Dependency;
                        if(O.targets[0]->activation!=Old->bound->id||O.scope.pawn!=uint64(V.PlayerId)||
                           O.scope.pawnEpoch!=uint64(V.PawnEpoch)||T::NativeAstHangUpAsset(O.asset))return {};
                        const auto* Def=V.CatchCatalogue.FindByPredicate([&](const auto& X){
                            const auto& D=X.Definition;return D.id==O.definition&&D.revision==O.definitionRevision&&
                                D.asset==O.asset&&D.assetRevision==O.assetRevision&&D.profile==O.profile;});
                        T::FNativeAstAirSelection Checked;
                        if(!Def||!CatchStartSelection32(O,*Def,Checked))return {};
                        const T::CapsuleProfile Cap{Def->Definition.profile,V.HX,V.HZ,.01};
                        const auto Offset=Def->Definition.gripOffsets[unsigned(T::Phase::Attached)];
                        T::LedgeProfile Profile{{Cap.revision,1,50,0,.99,{0,1}},Cap,std::abs(Offset.x),-Offset.z,Def->OutwardSide};
                        if(!Profile.valid())return {};
                        Before[size_t(I)]=FGripBefore{Key,O,d32::wire::actionStamp(Action),
                            Solver->pose(Key).p,Solver->pose(Pawns[1-I].Key).p};
                        return Profile;
                    };
                }
            }
            auto Step=Joint->step(NativeFrame,MembershipEvents,&DriveSamples,&PairSamples,Inject,Policy,NativePolicy,
                StanceChanges.empty()?nullptr:&StanceChanges);
            // Exact pre-CAS owner evidence. This witness has no authority
            // and cannot generate/release an action or mutate terrain.
            if(Step.committed&&F5&&F5->ProductMode()){
                for(const auto& Old:Before)if(Old){
                    const auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Key==Old->Pawn;});
                    const auto State=Solver->traversalAction(Old->Pawn);
                    const bool Retained=State&&State->ticket.active&&State->ticket.plan.sequence==Old->Offer.sequence&&
                        State->ticket.phase==pwg::traversal::Phase::Attached&&State->ticket.held==pwg::traversal::bit(pwg::traversal::Role::Front);
                    if(V)UE_LOG(LogGP020C,Display,TEXT("GP050_D6_GRIP_DISPOSITION player=%d sequence=%llu tick=%llu base=%llu retained=%d lost=%d active=%d"),
                        V->PlayerId,(unsigned long long)Old->Offer.sequence,(unsigned long long)Next,
                        (unsigned long long)Old->Offer.targets[0]->activation.content.nextTx,int32(Retained),
                        int32(Solver->traversalGripLost(Old->Pawn)),int32(State&&State->ticket.active));
                }
            }
            if(!Step.nativeGrips.empty()){
                if(!Step.committed||Step.nativeGrips.size()>2||!NativeGripCompleted||!Step.grips.empty()){Joint->stop();return false;}
                for(const auto& G:Step.nativeGrips){
                    auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Key==G.pawn();});
                    const auto State=Solver->traversalAction(G.pawn());
                    const auto B=State?Joint->retainedNativeGripBundle(G.pawn(),*State):nullptr;
                    if(!V||!V->CatchOffer||!State||!B||G.next().nativeFront->activation!=B->bound->id||
                       (NativeGripCutoverBound&&NativeGripCutoverBound!=B->bound)||
                       !d32::continuesTraversal(G.held(),*State)||State->ticket.plan.sequence!=G.next().sequence){
                        Joint->stop();return false;
                    }
                    NativeGripCutoverBound=B->bound;
                    V->CatchOffer->Dependency=G.next();V->HangUpOffer.reset();
                    UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_GRIP_CUTOVER player=%d sequence=%llu tick=%llu tx=%llu active=%d"),
                        V->PlayerId,(unsigned long long)G.next().sequence,(unsigned long long)Next,
                        (unsigned long long)B->bound->id.content.nextTx,int32(State->ticket.active));
                }
                NativeGripCarried=true;
            }
            if(!Step.grips.empty()){
                if(!Step.committed||Step.grips.size()>2){Joint->stop();return false;}
                for(const auto& G:Step.grips){
                    const auto Old=std::find_if(Before.begin(),Before.end(),[&](const auto& W){return W&&W->Pawn==G.pawn;});
                    auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Key==G.pawn;});
                    const auto State=Solver->traversalAction(G.pawn);
                    const auto& Proof=G.proof;
                    if(Old==Before.end()||!V||!V->CatchOffer||!State||
                       !ExactHeldOffer32(*State,(*Old)->Offer)||
                       !d32::sameRef(State->ticket.plan.targets[0],Proof.next)||
                       (*Old)->Offer.targets[0]->activation!=Proof.before.activation||
                       (*Old)->Offer.targets[0]->feature!=Proof.before.feature||
                       !pwg::traversal::equalRun((*Old)->Offer.targets[0]->run,Proof.before.run)||
                       (*Old)->Offer.targets[0]->parameter!=Proof.before.parameter){
                        Joint->stop();return false;
                    }
                    auto Rebound=(*Old)->Offer;Rebound.targets[0]=Proof.after;
                    TW::StaticGripTransfer Transfer{(*Old)->Offer,Rebound};
                    if(!TW::transferSyntax(Transfer)){Joint->stop();return false;}
                    V->CatchOffer->Dependency=Rebound;V->HangUpOffer.reset();
                    const auto Exact=F5&&F5->ProductMode()?Joint->retainedGripBundle(G.pawn,*State,Proof.after):Joint->bundle();
                    if(!Exact||Exact->bound->id!=Proof.after.activation||(GripCutoverBound&&GripCutoverBound!=Exact->bound)){
                        Joint->stop();return false;
                    }
                    GripCutoverBound=Exact->bound;
                    GripWitnesses.push_back({std::move(Transfer),(*Old)->Stamp,(*Old)->Center,(*Old)->OtherCenter});
                    UE_LOG(LogGP020C,Display,TEXT("GP040_GRIP_CUTOVER player=%d sequence=%llu tick=%llu tx=%llu active=%d"),
                        V->PlayerId,(unsigned long long)Rebound.sequence,(unsigned long long)Next,
                        (unsigned long long)Proof.after.activation.content.nextTx,int32(State->ticket.active));
                }
            }
            if(F6&&(Step.committed||Next%30==0)){
                PWGv3F6UE::Timing(TEXT("host"),TEXT("step"),Next,(FPlatformTime::Seconds()-Start)*1000.,Step.committed);
                if(auto B=Joint->bundle();B&&Solver)PWGv3F6UE::Accounting(TEXT("host"),B->bound,Joint->accounting(),Solver->historyBytes(),0,Next);
            }
            if(Inject){bJ2RejectNext=false;bJ2RejectionUsed=true;
                UE_LOG(LogGP020C,Display,TEXT("J2_NEGATIVE_REMOVAL frame=%llu code=%d committed=%d stepped=%d"),(unsigned long long)Next,int32(Step.code),int32(Step.committed),int32(Step.stepped));
                if(Step.committed||Step.code!=pwg::j1::Code::Invalid)return false;
            }
            if(!Step.stepped||!Joint->healthy())return false;
            for(const auto& Change:StanceChanges){
                auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Key==Change.key;});
                if(!V)return false;
                UE_LOG(LogGP020C,Display,TEXT("GP060_JOINT_STANCE_APPLIED pawn=%s old=%.3f new=%.3f frame=%llu revision=%llu"),
                    *GetNameSafe(V->Pawn.Get()),V->HZ,Change.value,(unsigned long long)Session->tick(),(unsigned long long)Session->rev());
                V->HZ=Change.value;
            }
            auto Active=Joint->bundle();
            if(F5){
                const auto* Keys=Joint->nativeCommittedKeys();if(!Keys||Keys->empty()||bAttached)return false;
                Terrain=*Keys;
            }else{
                if(!Active)return false;
                Terrain=Active->keys;
            }
            bJointChanged=Step.committed;
            if(bAttached&&Step.committed&&Joint->detached()){
                const auto* C=Joint->selectedAttached();if(!C)return false;
                const auto& G=C->group;
                if(Solver->valid(C->binding.anchorFeature)||Solver->valid(G.bodies[0])||Solver->valid(G.joints[0])||
                   !Solver->bindingValid(G.bodies[1])||!Solver->bindingValid(G.bodies[2])||!Solver->bindingValid(G.joints[1]))return false;
                UE_LOG(LogGP020C,Display,TEXT("J3H_ANCHOR_LOSS_COMMITTED frame=%llu tx=%llu revision=%llu anchor_retired=1 mount_retired=1 upper_retired=1 lower_retained=1"),
                    (unsigned long long)Next,(unsigned long long)Active->bound->id.content.nextTx,(unsigned long long)Session->rev());
            }
        }else if(StanceChanges.empty()){
            if(!Clock->advance(NativeFrame,MembershipEvents,&DriveSamples,&PairSamples))return false;
        }else{
            if(!Clock->advanceWithStance(NativeFrame,MembershipEvents,StanceChanges,&DriveSamples,&PairSamples))return false;
            for(const auto& Change:StanceChanges){
                auto* V=Pawns.FindByPredicate([&](const FPawn32& X){return X.Key==Change.key;});
                if(!V)return false;
                UE_LOG(LogGP020C,Display,TEXT("GP020D32_STANCE_APPLIED pawn=%s old=%.3f new=%.3f frame=%llu revision=%llu"),
                    *GetNameSafe(V->Pawn.Get()),V->HZ,Change.value,(unsigned long long)Session->tick(),(unsigned long long)Session->rev());
                V->HZ=Change.value;
            }
        }
        const bool bJ3Retiring=bJ3&&!PendingRetire.empty();
        if(bJ3Retiring&&(!J3Members||!J3Members->finish(*Clock,*Joint)))return false;
        if(!PendingRetire.empty()){
            if(bJ3Retiring&&AttachedDormant&&AttachedDormant->CancelRequested&&!AttachedDormant->Retired){
                auto& D=*AttachedDormant;
                if(PendingRetire.size()!=1||PendingRetire.front()!=D.Fresh.capsule||
                   J3Members->phase()!=Phase::HostOnly||Solver->valid(D.Fresh.capsule)||
                   Session->rev()!=D.Revision+1||Solver->highWater()!=D.High||Clock->admissionPending())return false;
                D.Retired=true;D.RetiredFrame=Next;D.LiveHost.reset();
                UE_LOG(LogGP020C,Display,TEXT("J3H_JOINING_RETIRED serial=%lld epoch=%llu frame=%llu capsule=%llu"),
                    D.PairTag->Serial,(unsigned long long)Epoch,(unsigned long long)Next,(unsigned long long)D.Fresh.capsule.id);
            }
            Pawns.RemoveAll([&](const FPawn32& V){return std::find(PendingRetire.begin(),PendingRetire.end(),V.Key)!=PendingRetire.end();});
            PendingRetire.clear();
            UE_LOG(LogGP020C,Display,TEXT("GP020D32_LOGOUT_BOUNDARY frame=%llu revision=%llu players=%d confirmed_events=%d"),(unsigned long long)(Next-1),(unsigned long long)Session->rev(),Pawns.Num(),int32(MembershipEvents.size()));
        }
        int32 Missing=0;
        for(auto& V:Pawns){
            const auto& Used=Clock->lastUsed();auto It=std::find_if(Used.begin(),Used.end(),[&](const auto& U){return U.input.pawn==V.Key;});
            if(It==Used.end())return false;
            V.LastApplied=It->input;V.LastUsedNativeFrame=It->nativeFrame;V.bMissing=It->missing;Missing+=It->missing;
            if(!It->missing)V.LastCommandFrame=Next;
            if(bJ3&&bAttached&&!V.bLocal&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace"))){
                bool Held=false,Applied=false;const bool Found=Solver->jumpObservation(V.Key,Held,Applied);
                const auto Pose=Solver->pose(V.Key);
                UE_LOG(LogGP020C,Display,TEXT("H03J_USED player=%d generation=%d epoch=%llu capsule=%llu common=%llu native=%d source_native=%lld missing=%d jump=%.6f witness=%d held=%d applied=%d z=%.6f vz=%.6f"),
                    V.PlayerId,V.PawnEpoch,(unsigned long long)Epoch,(unsigned long long)V.Key.id,(unsigned long long)Next,NativeFrame,(long long)It->nativeFrame,int32(It->missing),It->input.jump,
                    int32(Found),int32(Held),int32(Applied),Pose.p.z,Pose.v.z);
            }
        }
        if(bAttached&&J3Members&&J3Members->phase()==Phase::Joining){
            if(AttachedDormant&&AttachedDormant->PairTag)
                return PublishLivePreparedJoining(GS,NativeFrame);
            return PrepareVerifiedAttachedOffer(GS,NativeFrame);
        }
        if(bJ3Retiring){
            if((F5&&!Joint->bundle())||Pawns.Num()!=1||!Pawns[0].bLocal)return false;
            const auto& Remote=J3Members->remote();
            if(!bAttached){
                if(!J3RemovalGate)J3RemovalGate=std::make_unique<d32::terrain::j3::RemovalAuthority>(*Joint,
                    d32::terrain::j3::Roster{J3Members->host(),J3Members->remote()},J1FloorBottom,J1FloorThickness,J1RemovalHalf);
                auto Registry=AuthorityRegistry();
                if(!Registry)return false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
                if(J2Pending&&J2Pending->RetirementQueued){
                    using namespace d32::terrain::j3;
                    auto& D=*J2Pending;
                    if(!D.Candidate||D.Candidate->Key!=Remote.capsule||uint64_t(D.Candidate->PlayerId)!=Remote.player||
                       uint64_t(D.Candidate->PawnEpoch)!=Remote.generation||!D.Capture||!DeveloperLogin||
                       Solver->valid(Remote.capsule)||Session->members().size()!=1||Clock->admissionPending())return false;
                    const bool Published=D.Capture->ownerCommitted();
                    const bool Finished=Published?
                        JoinAdmission::finishPublishedProductRetirement(*J3Members,*Joint,*Clock,*J3RemovalGate,D.Pin,std::move(*Registry)):
                        JoinAdmission::finishCancelledProductJoining(*J3Members,*Joint,*Clock,*J3RemovalGate,D.Pin,std::move(*Registry));
                    if(!Finished||(!Published&&!DeveloperLogin->FinishCancelledLive(D.Pin)))return false;
                    D.RetirementFinished=true;
                    UE_LOG(LogGP020C,Display,TEXT("GP050_J2_NATIVE_RETIRED serial=%llu published=%d frame=%llu"),
                        (unsigned long long)D.Pin.serial,int32(Published),(unsigned long long)Clock->tick());
                }else
#endif
                if(!J3RemovalGate->retire({Remote.player,Remote.generation,Remote.capsule},std::move(*Registry)))return false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
                if(DeveloperLogin&&DeveloperRetirement){
                    const auto& D=*DeveloperRetirement;
                    const bool Exact=J3Members->phase()==Phase::HostOnly&&D.Capsule==Remote.capsule&&
                        D.Player==Remote.player&&D.Generation==Remote.generation&&!Solver->valid(D.Capsule)&&
                        Session->members().size()==1&&!Clock->admissionPending();
                    const bool Retired=Exact&&DeveloperLogin->ConfirmPublishedRetirement(D.Id,D.Channel);
                    // A missing/stale lifecycle witness must not reopen Login
                    // or destroy the healthy host; keep registry occupied.
                    UE_LOG(LogGP020C,Display,TEXT("GP050_J2_DEVELOPER_RETIREMENT confirmed=%d connection=%llu frame=%llu"),
                        int32(Retired),(unsigned long long)D.Id.incarnation,(unsigned long long)Session->tick());
                    DeveloperRetirement.reset();
                }
#endif
            }
            UE_LOG(LogGP020C,Display,TEXT("J3_MEMBERSHIP_HOST_ONLY frame=%llu revision=%llu tx=%llu retired=%llu"),
                (unsigned long long)Next,(unsigned long long)Session->rev(),
                (unsigned long long)Joint->bundle()->bound->id.content.nextTx,(unsigned long long)Remote.capsule.id);
        }
        if(bAttached&&J3Members&&J3Members->phase()==Phase::HostOnly){
            // Same Joint->step above, same Session/Coordinator/world. Do not
            // use the two-member Attached wire encoder on the local roster.
            if(!PresentAttachedHostOnly()){Joint->stop();return false;}
        }else if(Joint&&J1Active.isGuidedBasinLocal()){
            if(bJ3||bAttached||F5||J3Peer||GS.GetNetMode()!=NM_Standalone||GS.bPersistenceEnabled||
               Pawns.Num()!=1||!Pawns[0].bLocal||!Joint->verifyGuidedBasinFrame(*Clock,NativeFrame,Pawns[0].Key)){
                UE_LOG(LogGP020C,Error,TEXT("GP060_BASIN_LOCAL_FRAME_DENIED native=%d"),NativeFrame);
                return false;
            }
            Pawns[0].GP060BasinAstAttestedTick=Clock->tick();
            TraceGuidedBasinAst(Pawns[0]);
            if(GP060BasinMutationBeforeKey.id&&!bGP060BasinMutationLanded){
                const auto B=Joint->bundle();
                const auto P=Solver->pose(Pawns[0].Key);
                const auto G=Solver->ground(Pawns[0].Key);
                if(B&&B->bound->id.content.nextTx==2&&!Solver->bindingValid(GP060BasinMutationBeforeKey)&&
                   G.support.id&&G.support!=GP060BasinMutationBeforeKey&&Solver->bindingValid(G.support)&&
                   std::abs(P.p.z-(GP060BasinMutationBeforeZ-20.))<1.5&&std::hypot(P.v.x,P.v.z)<3.){
                    bGP060BasinMutationLanded=true;
                    UE_LOG(LogGP020C,Display,TEXT("GP060_BASIN_MUTATION_LANDED tx=2 old_support=%llu new_support=%llu before=%.3f after=%.3f"),
                        (unsigned long long)GP060BasinMutationBeforeKey.id,(unsigned long long)G.support.id,
                        GP060BasinMutationBeforeZ,P.p.z);
                }
            }
            if(Next==1||Next%60==0){
                const auto Current=Joint->bundle();
                if(Current&&Current->bound&&Current->bound->source)UE_LOG(LogGP020C,Display,
                    TEXT("GP060_BASIN_LOCAL_FRAME logical=%llu native=%d owners=10 contours=%d network_packet=0"),
                    (unsigned long long)Next,NativeFrame,int32(Current->bound->source->totalRuns));
            }
        }else if(Joint&&(!bAttached||!Clock->attachedPending())){
            bool bTwo=bJ3&&J3Members&&J3Members->phase()==d32::terrain::j3::MembershipPhase::Pair;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
            bTwo|=J2Pending&&J2Pending->NativeAdmitted&&!J2Pending->RetirementQueued&&
                J3Members&&J3Members->phase()==d32::terrain::j3::MembershipPhase::Joining;
#endif
            const int32 Expected=bTwo?2:1;
            if(Pawns.Num()!=Expected)return false;
            for(const auto& V:Pawns){
                auto Registry=AuthorityRegistry();if(!Registry||V.PlayerId<=0)return false;
                const auto Traversal=SelectedTraversalReceipt32();
                auto Receipt=bAttached?Joint->captureSelected(std::move(*Registry),uint64_t(V.PlayerId),J3Roster()):
                    (F5?Joint->captureForNativeFrame(*Clock,NativeFrame,std::move(*Registry),uint64_t(V.PlayerId),Traversal):Joint->capture(std::move(*Registry),uint64_t(V.PlayerId),Traversal));
                auto Bytes=Receipt&&NativeObjectReceiptMatches32(*Receipt,uint64_t(V.PlayerId))?d32::wire::encode(*Receipt,Joint->selectedProfile(),Joint->transportProfile(),Traversal):std::nullopt;
                if(!Bytes)return false;
                if(NativeGripCarried&&!V.bLocal){
                    // Pin the exact already committed cutover, even while
                    // F5 publication observation hides the ordinary bundle.
                    // PumpJ3 still waits for publication before dispatch.
                    if(!NativeGripCutoverBound||!J3Peer||!J3Peer->PinNativeGripCutover(NativeGripCutoverBound,*NativeGripCompleted,*Receipt,J3Roster())){
                        Joint->stop();return false;
                    }
                    UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_GRIP_CUTOVER_PIN frame=%llu tx=%llu"),
                        (unsigned long long)Next,(unsigned long long)NativeGripCutoverBound->id.content.nextTx);
                }
                if(!GripWitnesses.empty()&&!V.bLocal){
                    // Store the exact cutover envelope now; PumpJ3 still
                    // waits for F5 published admission before transferring it.
                    if(!GripCutoverBound||!J3Peer||!J3Peer->PinGripCutover(GripCutoverBound,*Receipt,GripWitnesses,J3Roster())){
                        Joint->stop();return false;
                    }
                    UE_LOG(LogGP020C,Display,TEXT("GP040_GRIP_CUTOVER_PIN frame=%llu tx=%llu grips=%d"),
                        (unsigned long long)Next,(unsigned long long)GripCutoverBound->id.content.nextTx,int32(GripWitnesses.size()));
                }
                if(bAttached&&V.bLocal){
                    const auto& S=Receipt->seed;const auto* C=Joint->selectedAttached();
                    if(!C||!HPresentation||!HPresentation->Publish(S,{S.epoch,S.frame,S.revision,S.geometryRevision,S.originId,C->group.id,C->binding.generation,C->semanticFeature,S.ownPlayer,S.nativeOrigin},d32::topology::Assembly::HybridPendulum))return false;
                    if(Next%15==0){
                        const auto RodPose=Solver->pose(C->group.bodies[1]),BobPose=Solver->pose(C->group.bodies[2]);
                        UE_LOG(LogGP020C,Display,TEXT("J3H_HOST_SOLVER epoch=%llu frame=%llu rod_x=%.6f rod_z=%.6f rod_a=%.6f bob_x=%.6f bob_z=%.6f bob_a=%.6f hinge_a_cm=%.6f hinge_b_cm=%.6f"),
                            (unsigned long long)S.epoch,(unsigned long long)S.frame,RodPose.p.x,RodPose.p.z,RodPose.angle,BobPose.p.x,BobPose.p.z,BobPose.angle,
                            Joint->detached()?-1.f:Solver->jointErrorCm(C->group.joints[0]),Solver->jointErrorCm(C->group.joints[1]));
                        UE_LOG(LogGP020C,Display,TEXT("J3H_HOST_PRESENT frame=%llu group=%llu"),(unsigned long long)S.frame,(unsigned long long)C->group.id);
                    }
                }
                if(bJointChanged||Next%15==0){
                    if(bJ3){UE_LOG(LogGP020C,Display,TEXT("J3_AUTHORITY_RECEIPT player=%d frame=%llu geometry=%llu tx=%llu activation=%llu interactive=%d"),V.PlayerId,(unsigned long long)Next,(unsigned long long)Receipt->seed.geometryRevision,(unsigned long long)Receipt->geometry.transaction,(unsigned long long)Receipt->geometry.activationTick,int32(JointInteractive()));}
                    else {UE_LOG(LogGP020C,Display,TEXT("J1_AUTHORITY_RECEIPT frame=%llu geometry=%llu tx=%llu activation=%llu colliders=%d bytes=%d interactive=%d"),(unsigned long long)Next,(unsigned long long)Receipt->seed.geometryRevision,(unsigned long long)Receipt->geometry.transaction,(unsigned long long)Receipt->geometry.activationTick,int32(Terrain.size()),int32(Bytes->size()),int32(Joint->interactive()));}
                }
            }
        }
        UE_LOG(LogGP020C,Display,TEXT("GP020D32_COMMON frame=%llu native_frame=%d players=%d missing=%d total_missing=%llu"),(unsigned long long)Next,NativeFrame,Pawns.Num(),Missing,(unsigned long long)Clock->missing());
        for(auto& P:PairSamples)if(P.contact.points||P.contact.minSepCm<0)UE_LOG(LogGP020C,Display,TEXT("GP020D32_PAIR epoch=%llu frame=%llu a=%llu b=%llu points=%d impulse_ns=%.6f min_sep_cm=%.6f peak_b_cmps=%.6f"),(unsigned long long)Epoch,(unsigned long long)Next,(unsigned long long)P.a.id,(unsigned long long)P.b.id,P.contact.points,P.contact.impulse,P.contact.minSepCm,P.peakSpeedB);
        // Real owner journal replay probe, same inputs, no client-controlled correction.
        if(!Joint&&!bReplayDone&&Next==120&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32ReplayProbe"))){
            if(Session->confirmedTick()>=91){bReplayDone=true;UE_LOG(LogGP020C,Warning,TEXT("GP020D32_REPLAY_NOT_RUN membership_boundary"));}else{
            d32::Input Input;auto Before=Session->hash();std::vector<uint64_t> Hashes;
            if(!Session->recordedInput(91,Pawns[0].Key,Input)||!Session->correct(91,Input,&Hashes)||Hashes.size()!=30||Session->hash()!=Before)return false;
            bReplayDone=true;UE_LOG(LogGP020C,Display,TEXT("GP020D32_REPLAY frames=30 match=1 epoch=%llu frame=%llu"),(unsigned long long)Epoch,(unsigned long long)Next);
            }
        }
        if(Next>60&&Next-60>=Session->confirmedTick()){auto Events=Session->confirm(Next-60);if(!Events.empty())UE_LOG(LogGP020C,Display,TEXT("GP020D32_CONFIRMED events=%d through=%llu"),int32(Events.size()),(unsigned long long)(Next-60));}
        if(bNativeRequested&&(!Pendulum.IsValid()||!Payload.IsValid()||!PresentNative()))return false;
        return true;
    }
    void Publish(int32& Seq,int32& Bodies,int32& Contacts,TArray<FPWGv3DynamicSample>& Samples){
        Seq=int32(Session->tick());Samples.Reset();Contacts=0;
        auto Fill=[&](d32::Key Key,FPWGv3DynamicSample& S){auto P=Solver->pose(Key);S.Id=int32(Key.id);S.Position=Vector32(P.p);S.Velocity=Vector32(P.v);S.Angle=P.angle;S.AngularVelocity=P.omega;S.SnapshotSequence=Seq;S.WorldFrame=Seq;S.WorldRevision=int32(Session->rev());S.WorldEpoch=int32(Epoch);S.Mass=b2Body_GetMass(Solver->nativeBody(Key));if(Key==Rod)S.JointErrorCm=Solver->jointErrorCm(HingeA);if(Key==Bob)S.JointErrorCm=Solver->jointErrorCm(HingeB);auto G=Solver->ground(Key);S.SupportId=int32(G.support.id);
            for(auto& D:DriveSamples)if(D.pawn==Key){S.PeakForceN=FMath::Max(S.PeakForceN,FMath::Abs(D.impulse)*240.f);S.PeakBudgetN=FMath::Max(S.PeakBudgetN,D.budget);S.DriveApplied+=D.impulse;S.DriveBudget+=D.budget/240.f;}
            for(auto& Pair:PairSamples)if(Pair.a==Key||Pair.b==Key){S.Contacts+=Pair.contact.points;S.Impulse+=Pair.contact.impulse;S.MinSeparation=FMath::Min(S.MinSeparation,Pair.contact.minSepCm*.01f);if(Pair.b==Key)S.PeakSpeedCm=FMath::Max(S.PeakSpeedCm,Pair.peakSpeedB);}
        };
        for(auto& V:Objects){FPWGv3DynamicSample S;Fill(V.Key,S);S.HalfX=V.HX;S.HalfZ=V.HZ;S.bBall=V.bBall;Samples.Add(S);}
        const bool ActiveRig=DesignedOwner58&&DesignedOwner58->active()&&DesignedLease58;
        if(ActiveRig&&!DesignedLease58->bMixed77){
            const auto* H=DesignedHost77();
            for(auto K:DesignedOwner58->bodies()){FPWGv3DynamicSample S;Fill(K,S);S.bPawn=true;S.PlayerId=H->PlayerId;
                S.CommittedWorldFrame=H->CommittedFrame;S.NativeFrame=H->LastNativeFrame;
                S.CommittedPosition=H->CommittedPosition;Samples.Add(S);}
        }
        for(auto& V:Pawns){if(ActiveRig&&V.Key==DesignedLease58->Key)continue;FPWGv3DynamicSample S;Fill(V.Key,S);S.bPawn=true;S.PlayerId=V.PlayerId;S.bDriveIntent=V.LastApplied.active;S.TargetX=V.LastApplied.targetX*.01f;S.CommittedWorldFrame=V.CommittedFrame;S.NativeFrame=V.LastNativeFrame;S.CommittedPosition=V.CommittedPosition;Samples.Add(S);}
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040MovingPlatform"))&&Seq%15==0){for(const auto& V:Pawns){const auto P=Solver->pose(V.Key);const auto G=Solver->ground(V.Key);const auto B=Solver->pose({Epoch,3});UE_LOG(LogGP020C,Display,TEXT("GP040_PLATFORM_RIDE tick=%d player=%d support=%llu pawn_x=%.4f pawn_z=%.4f vx=%.4f platform_x=%.4f platform_vx=%.4f intent=%d target=%.4f"),Seq,V.PlayerId,(unsigned long long)G.support.id,P.p.x,P.p.z,P.v.x,B.p.x,B.v.x,int32(V.LastApplied.active),V.LastApplied.targetX);}}
        Bodies=Samples.Num()+int32(Terrain.size())+(bNativeRequested?1:0)+(ActiveRig&&DesignedLease58->bMixed77?23:0);for(auto& P:PairSamples)Contacts+=P.contact.points;
    }
    // Conditional factory. The parent asset hook is NOT currently available/proven.
    // The following branch is deliberately unreachable without the reviewed exact
    // payload contract; no native default actor is spawned as a substitute.
    bool PrepareNative(APWGv3DynamicPlayground& Owner){
        if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3D32NativePayloadApproved"))){UE_LOG(LogGP020C,Error,TEXT("GP020D32_NATIVE_PAYLOAD_APPROVAL_REQUIRED"));return false;}
        auto* Cls=LoadClass<AActor>(nullptr,TEXT("/Game/POIKit/Underground/Actors/BP_Pendulum.BP_Pendulum_C"));
        if(!Cls||!Cls->FindFunctionByName(TEXT("ConfigureExternalPlanarPrepared"))||!Cls->FindFunctionByName(TEXT("PublishExternalPlanarPose"))){UE_LOG(LogGP020C,Error,TEXT("GP020D32_NATIVE_HOOK_NOT_APPLIED"));return false;}
        auto* Def=Cls->GetDefaultObject<AActor>();auto* PayloadProp=FindFProperty<FClassProperty>(Cls,TEXT("PayloadClass"));
        auto* LengthProp=FindFProperty<FFloatProperty>(Cls,TEXT("Length"));auto* SpeedProp=FindFProperty<FFloatProperty>(Cls,TEXT("InitialSpeed"));
        auto* MotorProp=FindFProperty<FBoolProperty>(Cls,TEXT("bTestMotor"));
        auto* PayloadClass=PayloadProp?Cast<UClass>(PayloadProp->GetObjectPropertyValue_InContainer(Def)):nullptr;
        if(!PayloadClass||!PayloadClass->FindFunctionByName(TEXT("PrepareExternalPlanarPayload"))||!PayloadClass->FindFunctionByName(TEXT("IsExternalPlanarPayloadPrepared"))||!PayloadClass->FindFunctionByName(TEXT("GetExternalPlanarBoxDescriptor"))){UE_LOG(LogGP020C,Error,TEXT("GP020D32_PAYLOAD_PREACTIVATION_MISSING"));return false;}
        if(!LengthProp||!SpeedProp||!MotorProp||MotorProp->GetPropertyValue_InContainer(Def))return false;
        float L=LengthProp->GetPropertyValue_InContainer(Def),Speed=SpeedProp->GetPropertyValue_InContainer(Def);
        if(!FMath::IsFinite(L)||L<100||L>1000||!FMath::IsFinite(Speed)||Speed<0||Speed>200)return false;
        const float X=-1050.f,Clearance=50.f;
        FTransform Initial(FQuat::Identity,FVector(X,0,500));
        auto* NativePayload=Owner.GetWorld()->SpawnActorDeferred<AActor>(PayloadClass,Initial,&Owner,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if(!NativePayload)return false;Payload=NativePayload;
        FCall32 Prepare(NativePayload,TEXT("PrepareExternalPlanarPayload"),1);
        FVector Extent;float Mass=0;
        if(!Prepare.Invoke(NativePayload)||!Descriptor32(NativePayload,Extent,Mass))return false;
        const float HX=float(Extent.X),HZ=float(Extent.Z),AnchorZ=L+2*HZ+Clearance;
        FTransform BobT(FQuat::Identity,FVector(X,0,HZ+Clearance));NativePayload->FinishSpawning(BobT);
        if(!IsValid(NativePayload)||!PreparedPayload32(NativePayload))return false;
        FVector AfterExtent;float AfterMass=0;auto* Body=Cast<UPrimitiveComponent>(NativePayload->GetRootComponent());
        if(!Body||!Descriptor32(NativePayload,AfterExtent,AfterMass)||!AfterExtent.Equals(Extent,.1)||!FMath::IsNearlyEqual(Mass,AfterMass,.01f)||
           !Body->Bounds.Origin.Equals(NativePayload->GetActorLocation(),1.)||!Body->Bounds.BoxExtent.Equals(Extent,1.)||
           !NativePayload->GetActorLocation().Equals(BobT.GetLocation(),.1))return false;
        PayloadScale=NativePayload->GetActorScale3D();
        // Atomic registration on the not-yet-active world. A failure destroys
        // the entire new solver/actors, never leaves an orphan body in live world.
        Anchor=NewKey();Rod=NewKey();Bob=NewKey();HingeA=NewKey();HingeB=NewKey();
        if(!Solver->box(Anchor,{X,AnchorZ},{5,5},0,true,0,true)||
           !Solver->box(Rod,{X,AnchorZ-L*.5f},{4,L*.5f},3,false,0,true)||
           !Solver->box(Bob,{X,HZ+Clearance},{HX,HZ},Mass,false,.25f)||
           !Solver->hinge(HingeA,Anchor,Rod,{0,0},{0,L*.5f})||
           !Solver->hinge(HingeB,Rod,Bob,{0,-L*.5f},{0,HZ})||
           !Solver->initialMotion(Rod,{Speed,0})||!Solver->initialMotion(Bob,{Speed,0}))return false;
        for(auto& Pn:Pawns)if(Solver->freshPair(Pn.Key,Bob)<-.1f)return false;
        for(auto& O:Objects)if(Solver->freshPair(O.Key,Bob)<-.1f)return false;
        for(auto T:Terrain)if(Solver->freshPair(Bob,T)<-.1f)return false;
        FTransform AnchorT(FQuat::Identity,FVector(X,0,AnchorZ));
        auto* Native=Owner.GetWorld()->SpawnActorDeferred<AActor>(Cls,AnchorT,&Owner,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if(!Native)return false;Pendulum=Native;
        FCall32 Configure(Native,TEXT("ConfigureExternalPlanarPrepared"),3);
        if(!Configure.Actor(TEXT("PreparedPayload"),NativePayload)||!Configure.Actor(TEXT("SolverOwner"),&Owner)||!Configure.Invoke(Native))return false;
        Native->FinishSpawning(AnchorT);
        if(!IsValid(Native)||!PreparedPayload32(NativePayload))return false;
        TArray<UStaticMeshComponent*> Meshes;Native->GetComponents(Meshes);bool Found=false;
        for(auto* M:Meshes)if(M&&M->GetFName()==TEXT("PhysicsRod")){if(M->IsSimulatingPhysics()||M->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)return false;RodScale=M->GetComponentTransform().GetScale3D();Found=true;}
        if(!Found)return false;
        Objects.Add({Rod,4,L*.5f,false});Objects.Add({Bob,HX,HZ,false});
        UE_LOG(LogGP020C,Display,TEXT("GP020D32_NATIVE_REGISTER rod=%llu bob=%llu mass=%.3f hx=%.3f hz=%.3f clearance=%.3f length=%.3f"),(unsigned long long)Rod.id,(unsigned long long)Bob.id,Mass,HX,HZ,Clearance,L);
        return true;
    }
    bool PresentNative(){
        auto* A=Pendulum.Get();auto* B=Payload.Get();
        if(!IsValid(A)||!IsValid(B)||!PreparedPayload32(B))return false;
        auto R=Solver->pose(Rod),P=Solver->pose(Bob);
        // Positive Box2D X/Z rotation maps to negative UE rotation about world Y.
        FTransform RT(FQuat(FVector(0,1,0),-R.angle),Vector32(R.p),RodScale);
        FTransform PT(FQuat(FVector(0,1,0),-P.angle),Vector32(P.p),PayloadScale);
        FCall32 Call(A,TEXT("PublishExternalPlanarPose"),7);
        return Call.Int(TEXT("Epoch"),int64(Epoch))&&Call.Int(TEXT("PairSequence"),int64(++PoseSequence))&&Call.Int(TEXT("SimFrame"),int64(Session->tick()))&&Call.Int(TEXT("Revision"),int64(Session->rev()))&&Call.Transform(TEXT("RodTransform"),RT)&&Call.Transform(TEXT("PayloadTransform"),PT)&&Call.Invoke(A);
    }
};

namespace {
// Frame-bound cold client reconstruction. No async actor sample is read,
// no authority mutation, no teleport, no extra substep, no shared cache.
// Only the local player's new command is known; remote intent is held from
// last completed frame, remote jumps are not invented. Full native snapshot
// transport/cache replay is still outside this scoped pilot.
EPWGv3D32PredictResult PredictPersistent32(d32::PredictionDomain& Domain,UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,const FPWGv3D32SyncState& Prior,A::FResolvedTick& R,FPWGv3D32SyncState& Seed){
    auto* C=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
    const auto* Sync=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
    using Result=EPWGv3D32PredictResult;
    if(!Prior.Valid()||!C||!Sync||!IsInGameThread()||M.GetOwner()->HasAuthority()||Params.TimeStep.StepMs!=16.)return Result::Rejected;
    if(int64(Prior.NativeOrigin)+Prior.Frame!=Params.TimeStep.ServerFrame)return Result::AwaitAuthority;
    const FVector Pos=Sync->GetLocation_WorldSpace(),Vel=Sync->GetVelocity_WorldSpace(),Intent=Params.ProposedMove.LinearVelocity;
    if(Pos.ContainsNaN()||Vel.ContainsNaN()||Intent.ContainsNaN()||FMath::Abs(Pos.Y)>.1)return Result::Rejected;
    if(!Pos.Equals(C->GetComponentLocation(),.1))return Result::Rejected; // cannot freeze an inconsistent native root
    const auto* GS=M.GetWorld()->GetGameState<APWGv3SandboxGameState>();
    if(!GS||int64(GS->ReadyEpoch)+1!=Prior.Epoch)return Result::AwaitAuthority;
    const auto G0=PrimitiveGeometry32(*GS);
    if(!G0||G0->revision!=uint64_t(Prior.GeometryRevision))return Result::AwaitAuthority;
    const auto& Geometry=*G0;
    const uint64_t Id=Geometry.segments.size()+Geometry.boxes.size();
    const d32::Key Own{uint64_t(Prior.Epoch),uint64_t(Prior.OwnId)};
    d32::PredictionSeed Input{uint64_t(Prior.Epoch),uint64_t(Prior.Frame),uint64_t(Prior.Revision),uint64_t(Prior.GeometryRevision),int64_t(Prior.NativeOrigin),Own};
    Input.pending={Own,Prior.PendingTarget,Prior.PendingJump,Prior.bPendingActive};
    Input.bodies.reserve(Prior.Bodies.Num());
    // Four stable fixture props precede all Pawns. Both peers must use the
    // exact pinned SandboxFixture. Reject partial closure or unknown native joints.
    if(Prior.Bodies.Num()<5)return Result::Rejected;
    for(int32 I=0;I<Prior.Bodies.Num();++I){
        const auto& B=Prior.Bodies[I];const d32::Key K{uint64_t(Prior.Epoch),uint64_t(B.Id)};const bool Local=K==Own;
        if(I<4){
            if(K.id!=Id+uint64_t(I)+1||B.Kind!=(I==3?1:0))return Result::Rejected;
        }else if(B.Kind!=2)return Result::Rejected;
        if(Local){
            if(!FMath::IsNearlyEqual(B.HX,C->GetScaledCapsuleRadius(),.01f))return Result::Rejected;
            if(!FMath::IsNearlyEqual(B.HZ,C->GetScaledCapsuleHalfHeight(),.01f)){
                const float NewHalf=C->GetScaledCapsuleHalfHeight();
                // Wait for the real authority revision for the known AST
                // stance change. Never reinterpret the old solver geometry.
                if(FMath::IsNearlyEqual(B.HX,30.f,.01f)&&
                   ((FMath::IsNearlyEqual(B.HZ,86.f,.01f)&&FMath::IsNearlyEqual(NewHalf,60.f,.01f))||
                    (FMath::IsNearlyEqual(B.HZ,60.f,.01f)&&FMath::IsNearlyEqual(NewHalf,86.f,.01f))))
                    return Result::AwaitAuthority;
                return Result::Rejected;
            }
            if(!B.Position.Equals(Pos,.1)||!B.Velocity.Equals(Vel,.1))return Result::AwaitAuthority;
        }
        d32::PredictionBody Body{K,static_cast<d32::PredictionBody::Kind>(B.Kind),B.HX,B.HZ,B.Mass,{Plane32(B.Position),Plane32(B.Velocity),B.Angle,B.Omega}};
        if(B.Kind==2){Body.applied={K,B.Target,B.Jump,B.bActive};Body.lastCommand=uint64_t(B.LastCommandFrame);}
        Input.bodies.push_back(Body);
    }
    // Only the server-produced sync payload is marked authoritative; client
    // outputs clear it. Resimulation alone does not authorize an arbitrary seed.
    const double AlignStart=FPlatformTime::Seconds();
    const auto Alignment=Domain.align(Input,Geometry,Prior.bAuthorityBundle?d32::SeedOrigin::AuthorityCorrection:d32::SeedOrigin::LocalHistory);
    const double AlignUs=(FPlatformTime::Seconds()-AlignStart)*1e6;
    if(Alignment==d32::PredictionAlign::Rejected){
        UE_LOG(LogGP020C,Warning,TEXT("GP020D32_PREDICT_RESYNC_REQUIRED epoch=%d frame=%d revision=%d authority_bundle=%d"),Prior.Epoch,Prior.Frame,Prior.Revision,int32(Prior.bAuthorityBundle));return Result::AwaitAuthority;
    }
    d32::PredictionSeed Next;d32::ContactView G;
    const double StepStart=FPlatformTime::Seconds();
    if(!Domain.step(Input,Next,G))return Result::AwaitAuthority;
    const double StepUs=(FPlatformTime::Seconds()-StepStart)*1e6;
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3D4CostProbe")))
        UE_LOG(LogGP020C,Display,TEXT("GP020D4_COST phase=predict epoch=%d frame=%d native=%d resim=%d align=%d align_us=%.3f step_us=%.3f"),Prior.Epoch,int32(Next.frame),Params.TimeStep.ServerFrame,int32(Params.TimeStep.bIsResimulating),int32(Alignment),AlignUs,StepUs);
    const auto It=std::find_if(Next.bodies.begin(),Next.bodies.end(),[&](const auto& B){return B.key==Own;});
    if(It==Next.bodies.end())return Result::Rejected;
    const auto Pose=It->pose;
    R.Start=A::ToPlane(Pos);R.Move.valid=true;R.Move.center={Pose.p.x,Pose.p.z};R.Move.velocity={Pose.v.x,Pose.v.z};R.Move.displacement=R.Move.center-R.Start;
    if(G.support.id&&G.nz>=MinGroundNormal){R.Move.ground.hit=true;R.Move.ground.key={G.support.id,uint32_t(Prior.Revision)};R.Move.ground.normal={G.nx,G.nz};R.Move.ground.point={G.point.x,G.point.z};R.Move.ground.bodyVelocity={G.pointVelocity.x,G.pointVelocity.z};}
    R.AngularVelocity=Params.ProposedMove.AngularVelocityDegrees;
    R.TargetRotation=UMovementUtils::ApplyAngularVelocityToRotator(Sync->GetOrientation_WorldSpace(),R.AngularVelocity,Params.TimeStep.StepMs*.001).Quaternion();
    R.TargetRotation=FRotationMatrix::MakeFromZX(FVector::UpVector,R.TargetRotation.GetForwardVector()).ToQuat();R.Substeps=4;R.Revision=Prior.Revision;R.bReady=true;
    Seed=Prior;Seed.Frame=int32(Next.frame);Seed.bAuthorityBundle=false;Seed.LocalResyncTicks=0;Seed.bColdReseed=Alignment==d32::PredictionAlign::Reseeded;
    if(size_t(Seed.Bodies.Num())!=Next.bodies.size())return Result::Rejected;
    for(int32 I=0;I<Seed.Bodies.Num();++I){
        auto& B=Seed.Bodies[I];const auto& V=Next.bodies[size_t(I)];
        if(uint64_t(B.Id)!=V.key.id)return Result::Rejected;
        B.Position=Vector32(V.pose.p);B.Velocity=Vector32(V.pose.v);B.Angle=V.pose.angle;B.Omega=V.pose.omega;
        if(B.Kind==2){B.Target=V.applied.targetX;B.Jump=V.applied.jump;B.bActive=V.applied.active;B.LastCommandFrame=int32(V.lastCommand);}
    }
    Seed.bPendingActive=Params.ProposedMove.bHasDirIntent&&FMath::Abs(Params.ProposedMove.DirectionIntent.X)>.01;
    Seed.PendingTarget=Seed.bPendingActive?float(Intent.X):0;
    Seed.PendingJump=G.support.id&&Intent.Z>50?float(Intent.Z):0;
    const auto& Stats=Domain.metrics();
    if(Alignment!=d32::PredictionAlign::Reused||Params.TimeStep.ServerFrame%15==0)
        UE_LOG(LogGP020C,Display,TEXT("GP020D32_PREDICT_CACHE epoch=%d frame=%d native=%d align=%d steps=%llu rebuilds=%llu restores=%llu history_frames=%llu snapshot_bytes=%llu application_bytes=%llu native_bytes=%llu"),Seed.Epoch,Seed.Frame,Params.TimeStep.ServerFrame,int32(Alignment),(unsigned long long)Stats.steps,(unsigned long long)Stats.rebuilds,(unsigned long long)Stats.restores,(unsigned long long)Stats.historyFrames,(unsigned long long)Stats.snapshotBytes,(unsigned long long)Stats.applicationBytes,(unsigned long long)Stats.nativeBytes);
    return Seed.Valid()?Result::Solved:Result::Rejected;
}
}
// The only local J3 predicted world belongs to the actual autonomous pawn.
// Server membership is admitted independently of the NP physics payload and
// checked against real replicated PlayerStates and capsule descriptors.
struct FPWGv3J3Client {
    using Result=EPWGv3D32PredictResult;
    using Roster=d32::terrain::j3::Roster;
    using NativeRoster=d32::terrain::j3::ClientRosterObservation<PWGv3J3UE::FWeakNativeObject>;
    struct FObservedRoster { Roster Members{};NativeRoster Native{}; };
    const FPWGv3J3Admission Admission;
    const uint8 TraversalProtocol;
    std::optional<d32::terrain::j3::gp050profile::Offer> ProductOffer;
    bool MatchesProduct(const FPWGv3J3ProductOffer* Offer)const{return bool(ProductOffer)==bool(Offer)&&(!Offer||PWGv3J3UE::DecodeGP050Offer(*Offer)==*ProductOffer);}
    TOptional<pwg::field::traversal32::authored::FBeamLane> BeamLane;
    std::shared_ptr<d32::terrain::j3::gripcutover::IndexOwner> TraversalDependencies=std::make_shared<d32::terrain::j3::gripcutover::IndexOwner>();
    // Only the actual local AST catalogue builder may populate these trusted
    // definitions. No network payload provides a physical profile or masks.
    struct FCatchCatalogueMember {
        uint64 Player=0,Generation=0;
        TArray<pwg::traversal::FNativeAstCatchDefinition> Entries;
        bool Attempted=false;
        TSharedPtr<FCatchMontageConsumer> CatchVisual;
        std::optional<d32::terrain::j3::TerrainActionDependency> ReachPreview;
        uint64 ReachPreviewHigh=0;
        int32 LastVisualGate=INDEX_NONE,LastVisualLogFrame=INDEX_NONE;
        int32 LastVisualBytes=INDEX_NONE;
    };
    std::array<FCatchCatalogueMember,2> TraversalCatalogue;
    void CaptureCatchCatalogue(const Roster& R){
        if((TraversalProtocol!=9&&TraversalProtocol!=10)||!Interactive())return;
        auto* PC=Owner.Get();const auto* GS=PC?PC->GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
        if(!GS)return;
        for(size_t I=0;I<R.size();++I){
            const auto& M=R[I];auto& Out=TraversalCatalogue[I];
            if(Out.Attempted)continue;
            APawn* Pawn=nullptr;
            for(const auto& PS:GS->PlayerArray)if(PS&&uint64(PS->GetPlayerId())==M.player){Pawn=PS->GetPawn();break;}
            if(!Pawn)continue;
            const auto Status=pwg::traversal::CaptureNativeAstCatchCatalogue(*Pawn,M.radius,M.half,M.mass,Out.Entries);
            if(Status==pwg::traversal::EAstAirCapture::Busy)continue;
            Out.Attempted=true;Out.Player=M.player;Out.Generation=M.generation;
            TraceGP040Capability32(*Pawn,M.player,M.generation,Out.Entries);
            UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_CATALOGUE role=client player=%llu generation=%llu status=%d count=%d"),
                (unsigned long long)M.player,(unsigned long long)M.generation,int32(Status),Out.Entries.Num());
            for(const auto& X:Out.Entries)UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_DEFINITION role=client player=%llu id=%llu revision=%llu asset=%llu assetrev=%llu side=%d offset_x=%.4f offset_z=%.4f"),
                (unsigned long long)M.player,(unsigned long long)X.Definition.id,(unsigned long long)X.Definition.revision,
                (unsigned long long)X.Definition.asset,(unsigned long long)X.Definition.assetRevision,
                X.OutwardSide,X.Definition.gripOffsets[1].x,X.Definition.gripOffsets[1].z);
        }
    }
    void PresentCatchMontages(AActor* Presenter){
        if((TraversalProtocol!=9&&TraversalProtocol!=10)||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchPresentation")))return;
        const auto Mode=d32::terrain::j3::npTraversal(TraversalProtocol);
        const auto R=CurrentRoster();
        auto* PC=Owner.Get();const auto* GS=PC?PC->GetWorld()->GetGameState<APWGv3SandboxGameState>():nullptr;
        const auto Closure=R&&GS&&Replica&&Interactive()?Replica->TraversalClosure():nullptr;
        for(auto& Entry:TraversalCatalogue){
            if(!Entry.Attempted)continue;
            APawn* Pawn=nullptr;
            if(Closure)for(const auto& PS:GS->PlayerArray)
                if(PS&&uint64(PS->GetPlayerId())==Entry.Player){Pawn=PS->GetPawn();break;}
            auto* L=Pawn?Pawn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
            FMoverSyncState Presentation;
            const bool HasPresentation=L&&L->ReadPresentationSyncState(Presentation);
            const auto* NP=HasPresentation?Presentation.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>():nullptr;
            std::optional<pwg::traversal::ActionState> Action;
            std::optional<d32::terrain::j3::TerrainActionDependency> VisualOffer;
            d32::XZ VisualCenter{};std::optional<pwg::traversal::Anchor> NativeAnchor;
            std::optional<PWGv3AstBodyQuery32::FSample> BodyQuery;
            // Each gate remains fail-closed. Bounded receipts distinguish missing
            // source, hydration, geometry, roster, syntax and member rejection.
            int32 Gate=!Closure?1:!Pawn?2:!L?3:!HasPresentation?4:!NP?5:
                NP->ProtocolVersion!=TraversalProtocol||NP->Epoch!=Admission.Epoch?6:!NP->Valid()?7:8;
            int32 ResolveCalls=0,ResolveOK=0;
            uint64 PacketOwner=0;
            if(Gate==8){
                auto Packet=d32::wire::decode(std::span<const uint8_t>(NP->J3Topology.GetData(),size_t(NP->J3Topology.Num())),
                    d32::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled,Mode,
                    [this,&ResolveCalls,&ResolveOK](const d32::wire::GeometryStamp& G,const d32::topology::Member& Member,uint64_t Tick,const d32::wire::ActionStamp& A){
                        ++ResolveCalls;auto D=TraversalDependencies->current->resolve(G,Member,Tick,A);if(D)++ResolveOK;return D;
                    });
                if(Packet)PacketOwner=Packet->seed.ownPlayer;
                const auto& Objects=Replica->ProfileContract().objects();
                Gate=!Packet?9:!Closure->matches(*Packet)?10:
                    !(TraversalProtocol==10?(Objects&&Objects->descriptor(*Packet,*R,Entry.Player)):d32::terrain::j3::matchesRoster(Packet->seed,*R,Entry.Player))?11:
                    !d32::terrain::j3::npSyntax(*Packet,{NP->Epoch,NP->Frame,NP->Revision,NP->GeometryRevision,NP->NativeOrigin,NP->OwnId,NP->bAuthorityBundle},
                    d32::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled,Mode)?12:PacketOwner!=Entry.Player?13:14;
                if(Gate==14){
                    const auto Member=std::find_if(Packet->seed.members.begin(),Packet->seed.members.end(),[&](const auto& X){
                        return X.player==Entry.Player&&X.generation==Entry.Generation;});
                    if(Member==Packet->seed.members.end())Gate=15;
                    else {
                        Action=Member->action;Gate=Action?16:17;
                        if(Action&&(TraversalProtocol==10||FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040NativeAstVisual")))){
                            VisualOffer=TraversalDependencies->current->canonicalTerrain(Packet->geometry,*Member,Packet->seed.frame,d32::wire::actionStamp(*Action));
                            const auto Body=std::find_if(Packet->seed.bodies.begin(),Packet->seed.bodies.end(),[&](const auto& X){return X.key==Member->capsule;});
                            if(Body==Packet->seed.bodies.end())VisualOffer.reset();else VisualCenter=Body->pose.p;
                            if(VisualOffer&&VisualOffer->nativeFront&&Objects){
                                const auto* Def=Entry.Entries.FindByPredicate([&](const auto& X){return X.Definition.id==VisualOffer->definition&&X.Definition.revision==VisualOffer->definitionRevision&&X.Definition.assetRevision==VisualOffer->assetRevision;});
                                if(Def)NativeAnchor=d32::terrain::j3::traversalwire::nativeFrontVisualAnchor(*VisualOffer,
                                    {Def->Definition,Def->Required,Def->Grips},*Action,*Closure,*Objects,*Packet,*R,Entry.Player,
                                    [&](d32::Key K){return Replica->SupportBinding(K,*R);});
                                if(NativeAnchor)BodyQuery=PWGv3AstBodyQuery32::FromAccepted(*VisualOffer,*NativeAnchor,*Packet);
                            }
                        }
                    }
                }
            }
            const int32 Frame=NP?NP->Frame:INDEX_NONE,Bytes=NP?NP->J3Topology.Num():INDEX_NONE;
            if(Gate!=Entry.LastVisualGate||Bytes!=Entry.LastVisualBytes||
               (Frame>=0&&(Entry.LastVisualLogFrame<0||Frame>=Entry.LastVisualLogFrame+60))){
                Entry.LastVisualGate=Gate;Entry.LastVisualLogFrame=Frame;Entry.LastVisualBytes=Bytes;
                UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_CLIENT_GATE player=%llu role=%d frame=%d gate=%d bytes=%d packet_owner=%llu resolve_calls=%d resolve_ok=%d deps=%d"),
                    (unsigned long long)Entry.Player,Pawn?int32(Pawn->GetLocalRole()):INDEX_NONE,Frame,Gate,Bytes,
                    (unsigned long long)PacketOwner,ResolveCalls,ResolveOK,int32(TraversalDependencies->current->size()));
            }
            if(!Pawn){if(Entry.CatchVisual)Entry.CatchVisual->Clear();continue;}
            if(!Action&&!Entry.CatchVisual)continue;
            if(!Entry.CatchVisual)Entry.CatchVisual=MakeShared<FCatchMontageConsumer>();
            Entry.CatchVisual->Present(*Pawn,Action,Entry.Entries,Presenter,
                VisualOffer?&*VisualOffer:nullptr,Closure?Closure->bound():pwg::j1::BoundLease{},VisualCenter,NativeAnchor,BodyQuery);
            Entry.CatchVisual->RefreshNativeReach(Entry.ReachPreview?&*Entry.ReachPreview:nullptr,
                Closure?Closure->bound():pwg::j1::BoundLease{},Replica?Replica->ConfirmedFrame():0);
        }
    }
    std::optional<PWGv3J3UE::FPreparedClientContract> PreparedContract;
    std::optional<FPWGv3J3J2Offer> J2Offer;
    std::optional<d32::terrain::j3::gp050join::Pin> J2Pin;
    TWeakObjectPtr<UNetConnection> J2Server;
    TArray<FPWGv3J3J2Control> J2ControlQueue;
    uint64_t J2ReadySerial=0;
    std::optional<d32::terrain::j3::gp050join::Ready> J2SentReady;
    bool bJ2OfferAckSent=false,bJ2AlignedSent=false,bJ2ReleaseObserved=false;
    double J2AckDiagnosticTime=-1.;
    uint32 J2PredictTraceMask=0;
    std::chrono::steady_clock::time_point J2LocalDeadline{};
    struct FJ2Readback {FPWGv3J3J2Alignment Message;FVector Position,Velocity;bool MoverCommitted=false;bool ReplayCandidate=false;};
    std::optional<FJ2Readback> J2Readback;
    std::optional<FPWGv3J3J2Alignment> J2Release;
    std::optional<FPWGv3J3R3Offer> R3Offer;
    std::optional<PWGv3J3UE::R3X::Pin> R3Pin;
    TWeakObjectPtr<UNetConnection> R3Server;
    bool bR3PresentedSent=false,bR3NeutralPermit=false,bR3Committed=false,bR3AlignedSent=false,bR3Activated=false;
    double R3ClientDeadline=0.;
    int32 R3LastWaitFrame=INDEX_NONE;
    struct FR3AlignedReadback{
        FPWGv3J3PreparedPairTag Authority,Output;FVector Position,Velocity;
        bool MoverCommitted=false,ReplayCandidate=false,ReadbackConfirmed=false;
    };
    std::optional<FR3AlignedReadback> R3Readback;
    TWeakObjectPtr<UNetConnection> PreparedServer;
    std::chrono::steady_clock::time_point PreparedDeadline{};
    TWeakObjectPtr<APWGv3SandboxController> Owner;
    TWeakObjectPtr<APawn> LocalPawn;
    NativeRoster NativePins;
    std::unique_ptr<PWGv3J3UE::FReplica> Replica;
    TSharedPtr<d32::terrain::j3::ExactReceiptInbox> ExactInbox;
    uint64_t ExactConfirmed=0;
    uint64_t GP031SupportTx=0;d32::Key GP031SupportKey{};uint32_t GP031SupportSamples=0;
    uint64_t F6LastPumpFrame=MAX_uint64,F6LastPredFrame=0,F6LastTx=0;
    uint64_t AckedSerial=0,RequestedResyncSerial=0;
    FGuid ResetId;
    pwg::j3pace::Assembly InitialParts;
    uint16 InitialNextPart=0;
    uint64 InitialPartSerial=0;
#if !UE_BUILD_SHIPPING
    uint64 GP050FaultPartialSerial=0;
    bool bGP050FaultDuplicateObserved=false;
    TOptional<FPWGv3J3Part> GP050FaultRetiredFragment;
#endif
    TOptional<FPWGv3J3ResetResumePoint> ResetContinuation;
    TArray<uint8> ResetFieldDigest,ResetCutoverDigest;
    int32 ResetSnapshotOrigin=INDEX_NONE;
    bool bClosed=false,bPreparedPresentedSent=false,bPreparedPairCommitted=false;
    std::optional<FPWGv3J3PreparedPairTag> PreparedPairTag;
    int32 PreparedMinLiveFrame=0;
    struct FPendingAlignedOutput {
        FPWGv3J3PreparedAlignedReceipt Receipt;
        FVector Position,Velocity;
        bool MoverCommitted=false;
    };
    std::optional<FPendingAlignedOutput> PendingAlignedOutput;
    bool bPreparedAlignedSent=false,bPreparedPairActivated=false;
    std::optional<d32::hybrid::Descriptor> PreparedVisualDescriptor;
    uint64_t PreparedVisualFrame=0;
    std::optional<FPWGv3J3AttachedOffer> AttachedOffer;
    std::optional<d32::terrain::j3::AuthoredAttachedFixture> AttachedFixture;
    TWeakObjectPtr<AActor> PresentationOwner;
    uint64_t HLastPresented=0,HLastPredicted=0;
    std::unique_ptr<PWGv3Hybrid::FPresentation> HPresentation;
    ~FPWGv3J3Client(){if(HPresentation)HPresentation->Shutdown();}
    // Recover the existing presentation-only v1 descriptor from the
    // immutable originally offered Attached layout. Require exact roundtrip
    // of every body/joint value; never derive an initial roster for rejoin.
    static std::optional<d32::hybrid::Descriptor> PreparedVisual(const PWGv3J3UE::FPreparedClientContract& P){
        using namespace d32;
        const auto& O=P.Original;const auto& B=O.bodies;
        if(!P.Valid()||B.size()!=3||O.joints.size()!=2)return {};
        hybrid::Descriptor D;
        D.epoch=O.domainEpoch;D.first=B[0].key.id;D.group=O.group.id;
        D.generation=O.binding.generation;D.feature=O.semanticFeature;D.geometryRevision=P.Field.activation.content.geometryRevision;
        D.anchor=B[0].pose.p;D.rodHalf=B[1].half;D.payloadHalf=B[2].half;
        D.rodMass=B[1].mass;D.payloadMass=B[2].mass;D.friction=B[1].friction;D.angle=B[1].pose.angle;D.rodContact=!B[1].noContacts;
        auto L=hybrid::describe(D);
        if(!L||L->group.bodies!=O.group.bodies||L->group.joints!=O.group.joints)return {};
        auto Same=[](XZ a,XZ b){return a.x==b.x&&a.z==b.z;};
        for(size_t i=0;i<3;++i){
            const auto& a=L->bodies[i];const auto& b=B[i];
            if(a.key!=b.key||a.shape!=b.shape||!Same(a.half,b.half)||a.mass!=b.mass||a.friction!=b.friction||
               a.lock!=b.lock||a.noContacts!=b.noContacts||!Same(a.pose.p,b.pose.p)||!Same(a.pose.v,b.pose.v)||
               a.pose.angle!=b.pose.angle||a.pose.omega!=b.pose.omega)return {};
        }
        for(size_t i=0;i<2;++i){
            const auto& a=L->joints[i];const auto& b=O.joints[i];
            if(a.key!=b.key||a.a!=b.a||a.b!=b.b||!Same(a.localA,b.localA)||!Same(a.localB,b.localB))return {};
        }
        return D;
    }
    static std::optional<FObservedRoster> Describe(APWGv3SandboxController& PC,const FPWGv3J3Admission& A,int32 R3Fixture=INDEX_NONE){
        if(!IsInGameThread()||!IsValid(&PC)||!IsValid(PC.GetWorld()))return {};
        const auto* GS=PC.GetWorld()->GetGameState<APWGv3SandboxGameState>();
        const auto* PS=PC.GetPlayerState<APWGv3SandboxPlayerState>();
        if(!A.Valid()||PC.GetNetMode()!=NM_Client||!PC.IsLocalController()||
           !GS||!GS->bFixtureReady||GS->bPersistenceEnabled||GS->PlayerArray.Num()!=2||
           (R3Fixture==INDEX_NONE?int64(GS->ReadyEpoch)+1!=A.Epoch:GS->ReadyEpoch!=R3Fixture)||GS->EffectiveSeed!=A.Seed||
           !PS||PS->GetPlayerId()!=A.Recipient||PS->ConnectionId.IsEmpty()||!PC.GetPawn()||
           PC.GetPawn()!=PS->GetPawn()||PC.GetPawn()->GetController()!=&PC||
           PC.GetPawn()->GetLocalRole()!=ROLE_AutonomousProxy)return {};
        int32 WorldId=0,B=0,T=0,H=0;
        if(!FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1WorldId="),WorldId)||WorldId!=A.World||
           !FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1FloorBottom="),B)||B!=A.Bottom||
           !FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1FloorThickness="),T)||T!=A.Thickness||
           !FParse::Value(FCommandLine::Get(),TEXT("PWGv3J1RemovalHalfCells="),H)||H!=A.Half)return {};
        FObservedRoster R{};
        for(int32 I=0;I<2;++I){
            const auto& X=I?A.Second:A.First;
            APWGv3SandboxPlayerState* Member=nullptr;
            for(const auto& P:GS->PlayerArray)if(P&&P->GetPlayerId()==X.Player){if(Member)return {};Member=Cast<APWGv3SandboxPlayerState>(P.Get());}
            auto* Pawn=Member?Member->GetPawn():nullptr;
            const auto* Capsule=Pawn?Pawn->FindComponentByClass<UCapsuleComponent>():nullptr;
            const auto* Mover=Pawn?Pawn->FindComponentByClass<UMoverComponent>():nullptr;
            if(!IsValid(Member)||Member->PawnEpoch!=X.Generation||Member->ConnectionId.IsEmpty()||!IsValid(Pawn)||
               Member->GetWorld()!=PC.GetWorld()||Pawn->GetWorld()!=PC.GetWorld()||Pawn->GetPlayerState()!=Member||!Capsule||!Mover||
               Capsule->IsSimulatingPhysics()||!FMath::IsNearlyEqual(Capsule->GetScaledCapsuleRadius(),X.Radius,.01f)||
               !FMath::IsNearlyEqual(Capsule->GetScaledCapsuleHalfHeight(),X.Half,.01f)||X.Mass!=80.f||
               (X.Player==A.Recipient?(Pawn!=PC.GetPawn()||!PWGv3PhysicsRuntime::IsInstalled(*Mover)):Pawn==PC.GetPawn()))return {};
            R.Members[size_t(I)]={uint64_t(X.Player),uint64_t(X.Generation),{uint64_t(A.Epoch),uint64_t(X.Capsule)},X.Radius,X.Half,X.Mass};
            R.Native.members[size_t(I)]={uint64_t(Member->GetPlayerId()),uint64_t(Member->PawnEpoch),
                PWGv3J3UE::FWeakNativeObject(Member),PWGv3J3UE::FWeakNativeObject(Pawn),
                Pawn==PC.GetPawn()};
        }
        if(!R.Native.valid(uint64_t(A.Recipient)))return {};
        return R;
    }
    FPWGv3J3Client(APWGv3DynamicPlayground& World,APWGv3SandboxController& PC,FPWGv3J3Admission A,
                  std::shared_ptr<const d32::terrain::j3::AttachedAdmission> Attached={},
                  d32::wire::Profile Selected=d32::wire::Profile::Legacy,d32::wire::Profile Peer=d32::wire::Profile::Legacy,
                  std::optional<FPWGv3J3AttachedOffer> Offer={},
                  std::optional<PWGv3J3UE::FPreparedClientContract> Prepared={},
                  UNetConnection* VerifiedServer=nullptr,
                  std::chrono::steady_clock::time_point Limit={},uint8 InTraversalProtocol=0,const FPWGv3J3ProductOffer* Product=nullptr,
                  const FPWGv3J3R3Offer* R3=nullptr,const FPWGv3J3J2Offer* J2=nullptr):
        Admission(std::move(A)),TraversalProtocol(InTraversalProtocol),PreparedContract(std::move(Prepared)),PreparedServer(VerifiedServer),PreparedDeadline(Limit),
        Owner(&PC),LocalPawn(PC.GetPawn()){
        const auto Observed=Describe(PC,Admission,R3?R3->FixtureEpoch:INDEX_NONE);
        if(!Observed)throw std::invalid_argument("J3 actual client roster");
        if(FString(FCommandLine::Get()).Contains(TEXT("PWGv3GP031F5Root=")))
            UE_LOG(LogGP020C,Display,TEXT("GP031_F5_CLIENT_DENIED writer=0 role=client"));
        NativePins=Observed->Native;
        namespace F=pwg::field;namespace C=d32::terrain::j3;
        F::Config Config;Config.world=uint64_t(Admission.World);Config.generatorVersion=1;Config.generatorHash=0x4a314632;
        Config.seed=uint64_t(uint32(Admission.Seed));
        auto Side=PWGv3J3UE::LocalScaledSide();
        if(!Side||(*Side&&(PreparedContract||Offer||Attached))||
           (TraversalProtocol&&(!*Side||(TraversalProtocol!=9&&TraversalProtocol!=10&&TraversalProtocol!=11)||
                TraversalProtocol!=APWGv3DynamicPlayground::TraversalNPProtocolRequested())))
            throw std::invalid_argument("J3 local scaled admission");
        auto Active=PWGv3J3UE::SelectFixture(Config,*Side);if(!Active)throw std::invalid_argument("J3 active profile");
        if(PWGv3Visual::ShowcaseRequested()){
            if(!PWGv3Visual::ShowcaseScope()||!F::visual::showcase::admitted(Config,*Active)||
               Admission.Bottom!=2||Admission.Thickness!=1||Admission.Half!=12)
                throw std::invalid_argument("GP031 showcase client scope");
            Config.generatorHash=F::visual::ShowcaseGeneratorHash;
        }
        UE_LOG(LogGP020C,Display,TEXT("GP031_SCENE_SELECTED role=client showcase=%d side=%u"),int32(PWGv3Visual::ShowcaseScope()),unsigned(Config.side));
        const uint16_t Factor=uint16_t(10/Config.cellCmNumerator);
        auto Registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        const auto IntegratedSeed=PWGv3J3UE::LocalIntegratedTerrainSeed();
        if(!IntegratedSeed)throw std::invalid_argument("GP060 local terrain recipe");
        if(*IntegratedSeed){
            if(TraversalProtocol!=9||PreparedContract||Offer||Attached||R3||J2||
               bool(Product)!=APWGv3DynamicPlayground::GP050ProductRequested()||PWGv3Visual::ShowcaseRequested())
                throw std::invalid_argument("GP060 paired terrain source scope");
            Config.seed=*IntegratedSeed;
            auto source=pwg::gp060::prepareGuidedTerrainSource(Config,Registry,*Active,uint64_t(Admission.Epoch),1);
            if(!source)throw std::invalid_argument("GP060 paired terrain source rejected");
            Config=source->config;Active=source->active;
            UE_LOG(LogGP020C,Display,TEXT("GP060_INTEGRATED_SOURCE role=client seed=%llu field=%016llx owners=%u runs=%u"),
                (unsigned long long)Config.seed,(unsigned long long)source->window.fingerprint,
                unsigned(Active->owners().size()),unsigned(source->terrain.contourRuns));
        }
        const auto& M=Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;
        C::TransferId Channel{uint64_t(Admission.World),uint64_t(Admission.Epoch),uint64_t(Admission.Epoch),uint64_t(M.Player),uint64_t(M.Generation),0,0};
        if(PreparedContract){
            const auto& P=*PreparedContract;auto* N=PC.GetWorld()->GetNetDriver();
            const auto Now=std::chrono::steady_clock::now();
            if(Offer||Attached||!APWGv3DynamicPlayground::J3AttachedRequested()||
               !P.Valid()||!(P.Actors==Admission)||!PC.J3LocalWriterReady()||
               !VerifiedServer||!N||N->ServerConnection!=VerifiedServer||VerifiedServer->GetDriver()!=N||
               VerifiedServer->IsClosingOrClosed()||Limit<=Now||Limit-Now>std::chrono::seconds(30))
                throw std::invalid_argument("J3 prepared authenticated owner");
            // Actor descriptors are independently observed, not an admitted
            // roster in the solver. Use original assembly, never deriveInitial.
            Attached=std::make_shared<const C::AttachedAdmission>(P.Original);
            PreparedVisualDescriptor=PreparedVisual(P);
            if(!PreparedVisualDescriptor)throw std::invalid_argument("J3 prepared original visual descriptor");
            Selected=Peer=d32::wire::Profile::Attached;
        }else if(Offer){
            if(!APWGv3DynamicPlayground::J3AttachedRequested()||!Offer->Valid()||!(Offer->Admission==Admission)||Attached)throw std::invalid_argument("J3H offer");
            C::AttachedFixtureSpec Spec;Spec.floorBottom=uint16_t(Admission.Bottom);Spec.floorThickness=uint16_t(Admission.Thickness);
            auto Local=C::previewAttachedFixture(Config,Registry,uint64_t(Admission.Epoch),uint64_t(Admission.Epoch),Spec);
            AttachedFixture=C::authoredAttachedFixture(Local,Spec,Observed->Members);
            auto Expected=AttachedFixture?C::deriveInitialAttached(AttachedFixture->unbound,Local,Observed->Members):std::nullopt;
            auto G=Expected?C::attachedAgreement(Channel,*Expected,Observed->Members,Local):std::nullopt;
            if(!G||!(PWGv3J3UE::MakeAttachedOffer(Admission,*G)==*Offer)||
               !C::acceptAttachedAgreement(*G,*G,Observed->Members,Observed->Native))
                throw std::invalid_argument("J3H independent agreement mismatch");
            Attached=std::make_shared<const C::AttachedAdmission>(*Expected);Selected=Peer=d32::wire::Profile::Attached;AttachedOffer=Offer;
        }else if(APWGv3DynamicPlayground::J3AttachedRequested()||Selected!=d32::wire::Profile::Legacy||Attached)
            throw std::invalid_argument("J3H profile not independently agreed");
        const bool ProductRequested=APWGv3DynamicPlayground::GP050ProductRequested();
        if((!R3&&ProductRequested!=bool(Product))||(R3&&(!ProductRequested||Product)))throw std::invalid_argument("GP050 product offer missing or unexpected");
        F::a2::j3wire::Identity Identity{Config,Registry,R3?uint64_t(R3->FieldEpoch):uint64_t(Admission.Epoch),uint64_t(Admission.Epoch),{{0,0},1,2},*Active,ProductRequested};
        std::optional<pwg::gp050::fresh::R3StartupSpec> R3Spec;
        std::optional<pwg::gp050::fresh::FrameMap> R3Map;
        std::optional<F::a2::j3wire::Identity> R3Archive;
        if(R3){
            namespace R=pwg::gp050::fresh;
            FString Value,Role;
            auto* W=PC.GetWorld();auto* Net=W?W->GetNetDriver():nullptr;
            const auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
            if(!APWGv3DynamicPlayground::R3PairRequested()||!GS||!Net||!VerifiedServer||
               Net->ServerConnection!=VerifiedServer||VerifiedServer->GetDriver()!=Net||VerifiedServer->IsClosingOrClosed()||
               !R3->Valid()||!(R3->Admission==Admission)||PreparedContract||Offer||Attached||!*Side||TraversalProtocol!=9||
               !PWGv3Visual::ShowcaseScope()||!Registry||!PC.J3LocalWriterReady()||
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP031F5Resume"))||
               FString(FCommandLine::Get()).Contains(TEXT("PWGv3GP031F5Root="))||
               !FParse::Value(FCommandLine::Get(),TEXT("PWGv3Role="),Role)||Role!=TEXT("client")||
               !FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP050R3Client="),Value,false))
                throw std::invalid_argument("R3 client independent scope");
            R3Spec=R::R3StartupSpec::parse(TCHAR_TO_UTF8(*Value),*Registry);
            R3Pin=PWGv3J3UE::R3Pin(*R3,*GS);
            if(!R3Spec||!R3Pin||R3Spec->fieldEpoch!=uint64_t(R3->FieldEpoch)||
               R3Spec->archivedEpoch!=uint64_t(R3->ArchiveEpoch)||R3Spec->archivedTick!=uint64_t(R3->ArchiveTick)||
               R3Spec->head.tx!=uint64_t(R3->Transaction))throw std::invalid_argument("R3 local archive pins");
            const auto Live=R3Spec->live(R3Pin->scope.session);
            if(!Live||Live->epoch!=uint64_t(Admission.Epoch))throw std::invalid_argument("R3 fresh scope");
            R3Map=R::FrameMap::create(R3Spec->archived(),*Live,R3Spec->archivedTick,R3Spec->archivedTick+1,R3->NativeBase);
            R3Archive=Identity;R3Archive->domainEpoch=R3Spec->archivedEpoch;
            if(!R3Map||!R3Spec->plan(*R3Archive,*R3Map))throw std::invalid_argument("R3 client map");
            Channel.fieldEpoch=R3Spec->fieldEpoch;R3Offer=*R3;R3Server=VerifiedServer;
        }else if(APWGv3DynamicPlayground::R3PairRequested())throw std::invalid_argument("R3 client offer required");
        if(Product){
            namespace M=d32::terrain::j3::gp050profile;
            const auto Bytes=PWGv3J3UE::DecodeGP050Offer(*Product);
            if(M::match(Identity,TraversalProtocol,F::a2::f5::format(Identity),Bytes)!=M::Result::Accepted)
                throw std::invalid_argument("GP050 product profile mismatch");
            ProductOffer=Bytes;
        }
        std::optional<C::gp050join::F::Receipt> J2Base;
        if(J2){
            namespace X=C::gp050join;
            auto* W=PC.GetWorld();auto* Net=W?W->GetNetDriver():nullptr;
            const auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
            FString Role;
            FGuid Session;
            if(R3||PreparedContract||Offer||Attached||!*Side||TraversalProtocol!=9||!Product||
               !J2->Valid()||!(J2->Admission==Admission)||!(J2->Profile==*Product)||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050J2Client"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))||
               !FParse::Value(FCommandLine::Get(),TEXT("PWGv3Role="),Role)||Role!=TEXT("client")||
               FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP031F5Resume"))||
               FString(FCommandLine::Get()).Contains(TEXT("PWGv3GP031F5Root="))||
               !GS||!Net||!VerifiedServer||Net->ServerConnection!=VerifiedServer||VerifiedServer->GetDriver()!=Net||
               VerifiedServer->IsClosingOrClosed()||!PC.J3LocalWriterReady()||
               !FGuid::Parse(GS->SessionId,Session)||Session!=J2->Session||
               uint64_t(J2->FieldEpoch)!=Identity.fieldEpoch)
                throw std::invalid_argument("J2 actual AP scope");
            J2Base=PWGv3J3UE::J2TrustedBase(Identity);
            if(!J2Base||!PWGv3J3UE::J2BaseMatches(*J2,*J2Base,Identity))
                throw std::invalid_argument("J2 independent durable base mismatch");
            // Correlation allocated only for this actual observed AP channel.
            // Not a server PeerConnection and not an admission credential.
            static uint64_t LocalSerial=0;
            if(LocalSerial==MAX_uint64)throw std::invalid_argument("J2 local endpoint exhausted");
            X::Pin P{{pwg::gp050::ExactIdentity(TCHAR_TO_UTF8(*GS->SessionId)),Identity.domainEpoch,
                Identity.fieldEpoch,uint64_t(J2->Generation),uint64_t(J2->Serial)}, {},
                Channel.world,Channel.player,Channel.pawnGeneration,uint64_t(J2->FirstWireSerial),{++LocalSerial}};
            if(!P.matches(Identity)||!P.clientEndpoint())throw std::invalid_argument("J2 AP pin");
            J2Offer=*J2;J2Pin=P;J2Server=VerifiedServer;
            J2LocalDeadline=X::Clock::now()+X::Lifetime;
        }else if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050J2Client")))
            throw std::invalid_argument("J2 AP requires exact offer");
        std::optional<C::RecoveredInitialPin> RecoveredPin;
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP031F5Resume"))){
            FString Role,Value;
            if(PreparedContract||Offer||Attached||!*Side||!PWGv3Visual::ShowcaseScope()||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))||
               !FParse::Value(FCommandLine::Get(),TEXT("PWGv3Role="),Role)||Role!=TEXT("client")||
               !FParse::Value(FCommandLine::Get(),TEXT("PWGv3GP031F5Replay="),Value,false))
                throw std::invalid_argument("J3 recovered startup scope");
            const auto Spec=F::a2::f5::FColdReplaySpec::Parse(Value);
            if(!Spec)throw std::invalid_argument("J3 recovered startup receipt");
            RecoveredPin=C::RecoveredInitialPin{Spec->first,Spec->budget,Spec->head.root};
        }
        const auto ReceiptMode=d32::terrain::j3::npTraversal(TraversalProtocol);
        TraversalDependencies=std::make_shared<C::gripcutover::IndexOwner>(ReceiptMode);
        std::shared_ptr<const C::ObjectAdmission> ObjectContract;
        if(ReceiptMode==d32::wire::TraversalReceipt::Version2Owners){
            if(RecoveredPin||PreparedContract||Offer||Attached||!*Side||!PWGv3Visual::ShowcaseScope()||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))||
               Admission.Bottom!=2||Admission.Thickness!=1||Admission.Half!=12)
                throw std::invalid_argument("J3 NP10 authored native object scope");
            const bool AuthoredPOI=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040AuthoredPOI"));
            const bool AuthoredBeam=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040AuthoredBeam"));
            const bool AuthoredPlatform=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040MovingPlatform"));
            const bool VaultFixture=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Vault12NP10Fixture"));
            const bool ExtendedRunFixture=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VaultRunNP10Fixture"));
            if((AuthoredPlatform&&(AuthoredPOI||AuthoredBeam||VaultFixture||ExtendedRunFixture))||(AuthoredPOI&&AuthoredBeam)||(VaultFixture&&ExtendedRunFixture)||((VaultFixture||ExtendedRunFixture)&&(AuthoredPOI||AuthoredBeam||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VaultRun"))||
               !FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture")))))
                throw std::invalid_argument("J3 mutually exclusive authored source");
            auto Contract=AuthoredPlatform?C::authoredMovingPlatformAdmission32(Config.world,uint64_t(Admission.Epoch),Observed->Members):AuthoredBeam?
                pwg::field::traversal32::authored::AuthoredBeamContract(Config.world,uint64_t(Admission.Epoch),Observed->Members,&BeamLane,FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040BeamWalkOn"))):
                AuthoredPOI?pwg::field::traversal32::authored::AuthoredCrateContract(Config.world,uint64_t(Admission.Epoch),Observed->Members):
                C::authoredNativeBodyAdmission32(Config.world,uint64_t(Admission.Epoch),Observed->Members,VaultFixture,ExtendedRunFixture);
            if(!Contract)throw std::invalid_argument("J3 NP10 authored native object roster");
            if(AuthoredPOI)UE_LOG(LogGP020C,Display,TEXT("GP040_AUTHORED_POI role=autonomous body=5 points=%d"),
                int32(Contract->poiFeatures.size()));
            ObjectContract=std::make_shared<const C::ObjectAdmission>(std::move(*Contract));
        }
        Replica=std::make_unique<PWGv3J3UE::FReplica>(World,Channel,std::move(Identity),uint16_t(Admission.Bottom*Factor),uint16_t(Admission.Thickness*Factor),uint16_t(Admission.Half*Factor),
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3FaultInitialPart")),
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3FaultDeltaPart")),std::move(Attached),Selected,Peer,RecoveredPin,
            ReceiptMode,
            [this](const d32::wire::GeometryStamp& G,const d32::topology::Member& M,uint64_t Tick,const d32::wire::ActionStamp& A){
                return TraversalDependencies->current->resolve(G,M,Tick,A);
            },TraversalDependencies,[this](const C::TerrainActionDependency& D,const C::Participant& M)->std::optional<pwg::traversal::LedgeProfile>{
                namespace T=pwg::traversal;
                const auto Member=std::find_if(TraversalCatalogue.begin(),TraversalCatalogue.end(),[&](const auto& X){
                    return X.Attempted&&X.Player==M.player&&X.Generation==M.generation;});
                if(Member==TraversalCatalogue.end())return {};
                const auto* Def=Member->Entries.FindByPredicate([&](const auto& X){
                    const auto& A=X.Definition;return A.id==D.definition&&A.revision==D.definitionRevision&&
                        A.asset==D.asset&&A.assetRevision==D.assetRevision&&A.profile==D.profile;});
                T::FNativeAstAirSelection Checked;
                if(!Def||!CatchStartSelection32(D,*Def,Checked))return {};
                const T::CapsuleProfile Cap{Def->Definition.profile,M.radius,M.half,.01};
                const auto Offset=Def->Definition.gripOffsets[unsigned(T::Phase::Attached)];
                return T::LedgeProfile{{Cap.revision,1,50,0,.99,{0,1}},Cap,std::abs(Offset.x),-Offset.z,Def->OutwardSide};
            },ObjectContract,std::optional<d32::wire::TraversalReceipt>{ReceiptMode});
        if(J2&&(!J2Pin||!J2Base||!Replica->ArmJ2Product(*J2Pin,*J2Base)))
            throw std::invalid_argument("J2 receiver arm");
        if(J2)UE_LOG(LogGP020C,Display,TEXT("GP050_J2_AP_ARMED serial=%lld base=%lld"),J2->Serial,J2->BaseTx);
        if(PreparedContract&&!Replica->ArmPreparedField(PreparedContract->Field,PreparedDeadline))
            throw std::invalid_argument("J3 prepared receiver arm");
        if(R3&&(!R3Pin||!R3Spec||!R3Map||!R3Archive||
           !Replica->ArmR3Checkpoint(*R3Pin,*R3Archive,R3Spec->head,R3Spec->archived(),*R3Map,Limit)))
            throw std::invalid_argument("R3 checkpoint receiver arm");
        if(R3)UE_LOG(LogGP020C,Display,TEXT("GP050_R3_CLIENT_ARMED tx=%lld fresh_epoch=%d field_epoch=%d native_base=%d"),
            R3->Transaction,Admission.Epoch,R3->FieldEpoch,R3->NativeBase);
        ExactInbox=MakeShared<d32::terrain::j3::ExactReceiptInbox>(Selected,Peer,Active->isLegacy()?pwg::j3transport::Profile::Legacy:pwg::j3transport::Profile::Scaled,ReceiptMode,Replica->ProfileContract().objects());
        PresentationOwner=&World;
    }
    std::optional<Roster> CurrentRoster()const{
        auto* PC=Owner.Get();
        if(bClosed||!PC||!PC->J3LocalWriterReady()||!LocalPawn.IsValid()||PC->GetPawn()!=LocalPawn.Get())return {};
        if(J2Offer){
            auto* W=PC->GetWorld();auto* N=W?W->GetNetDriver():nullptr;auto* S=J2Server.Get();
            const auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
            FGuid Session;
            if(!J2Pin||!J2Pin->clientEndpoint()||!S||!N||N->ServerConnection!=S||S->GetDriver()!=N||
               S->IsClosingOrClosed()||std::chrono::steady_clock::now()>=J2LocalDeadline||
               !GS||!FGuid::Parse(GS->SessionId,Session)||Session!=J2Offer->Session||
               pwg::gp050::ExactIdentity(TCHAR_TO_UTF8(*GS->SessionId))!=J2Pin->scope.session)return {};
        }
        if(PreparedContract||bPreparedPairCommitted){
            auto* W=PC->GetWorld();auto* N=W?W->GetNetDriver():nullptr;auto* S=PreparedServer.Get();
            if(!S||!N||N->ServerConnection!=S||S->GetDriver()!=N||S->IsClosingOrClosed()||
               (!bPreparedPairActivated&&std::chrono::steady_clock::now()>=PreparedDeadline))return {};
        }
        if(R3Offer){
            auto* W=PC->GetWorld();auto* Net=W?W->GetNetDriver():nullptr;auto* Conn=R3Server.Get();
            const auto* GS=W?W->GetGameState<APWGv3SandboxGameState>():nullptr;
            const auto Pin=GS?PWGv3J3UE::R3Pin(*R3Offer,*GS):std::nullopt;
            if(!R3Pin||!Pin||*Pin!=*R3Pin||!Conn||!Net||Net->ServerConnection!=Conn||Conn->GetDriver()!=Net||
               Conn->IsClosingOrClosed())return {};
        }
        auto Observed=Describe(*PC,Admission,R3Offer?R3Offer->FixtureEpoch:INDEX_NONE);
        if(!Observed||!NativePins.matches(Observed->Native,uint64_t(Admission.Recipient)))return {};
        return Observed->Members;
    }
    // A prepared native commit authorizes the replica alignment only.
    // Server final activation/owned quarantine release is a separate gate.
    bool Interactive()const{return !J2Offer&&(!R3Offer||bR3Activated)&&!PreparedContract&&(!bPreparedPairCommitted||bPreparedPairActivated)&&
        Replica&&Replica->Interactive()&&bool(CurrentRoster());}
    // Cache only successful reads for this render frame and exact installed
    // bound lease. Revalidate the actual pawn and root before each reuse.
    mutable uint64 RemoteStepRender=MAX_uint64;
    mutable TWeakObjectPtr<APawn> RemoteStepPawn;
    mutable std::weak_ptr<pwg::j1::BoundLease::element_type> RemoteStepBound;
    mutable std::optional<d32::terrain::j3::ClientDomain::RemoteStepVisual> RemoteStepRead;
    std::optional<d32::terrain::j3::ClientDomain::RemoteStepVisual> RemoteStepVisual(const APawn& Pawn)const{
        if(!IsInGameThread()||TraversalProtocol!=11||!Interactive()||Pawn.GetLocalRole()!=ROLE_SimulatedProxy||
           Pawn.IsLocallyControlled()||Pawn.GetWorld()!=LocalPawn->GetWorld())return {};
        const auto R=CurrentRoster();const auto* PS=Pawn.GetPlayerState<APWGv3SandboxPlayerState>();
        if(!R||!PS||PS->GetPawn()!=&Pawn||PS->PawnEpoch<=0||PS->GetPlayerId()<=0)return {};
        const auto Bound=Replica->Bound();const auto Center=Pawn.GetActorLocation();
        if(!Bound||Center.ContainsNaN()||FMath::Abs(Center.Y)>.1)return {};
        if(RemoteStepRender==GFrameCounter&&RemoteStepPawn.Get()==&Pawn&&RemoteStepBound.lock()==Bound&&RemoteStepRead&&
           RemoteStepRead->player==uint64(PS->GetPlayerId())&&RemoteStepRead->generation==uint64(PS->PawnEpoch)&&
           Center.Equals(Vector32(RemoteStepRead->center),.05))return RemoteStepRead;
        auto* L=Pawn.FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>();
        FMoverSyncState Presentation;
        if(!L||!L->ReadPresentationSyncState(Presentation))return {};
        const auto* NP=Presentation.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        const auto* Root=Presentation.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        if(!NP||!Root||NP->ProtocolVersion!=11||NP->Epoch!=Admission.Epoch||!NP->bAuthorityBundle||
           !NP->Valid()||NP->LocalResyncTicks||!Center.Equals(Root->GetLocation_WorldSpace(),.5))return {};
        auto View=Replica->RemoteStepVisual(std::span<const uint8_t>(NP->J3Topology.GetData(),size_t(NP->J3Topology.Num())),
           {NP->Epoch,NP->Frame,NP->Revision,NP->GeometryRevision,NP->NativeOrigin,NP->OwnId,true},
           uint64(PS->GetPlayerId()),uint64(PS->PawnEpoch),Plane32(Center),*R,
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050FloorPose")));
        if(View){
            RemoteStepRender=GFrameCounter;RemoteStepPawn=const_cast<APawn*>(&Pawn);RemoteStepBound=Bound;RemoteStepRead=View;
            UE_LOG(LogGP020C,Display,TEXT("GP050_STEP_REMOTE_PRESENT player=%d generation=%d frame=%llu render=%llu x=%.3f z=%.3f floor_only=%d"),
                PS->GetPlayerId(),PS->PawnEpoch,(unsigned long long)View->frame,(unsigned long long)GFrameCounter,Center.X,Center.Z,int32(View->floorOnly));
        }
        return View;
    }
    bool J2MatchesOffer(APWGv3SandboxController& PC,const FPWGv3J3J2Offer& Offer)const{
        return J2Offer&&*J2Offer==Offer&&Owner.Get()==&PC&&CurrentRoster()&&Replica&&Replica->Healthy();
    }
    bool J2Part(APWGv3SandboxController& PC,const FPWGv3J3J2Fragment& Part){
        namespace X=d32::terrain::j3::gp050join;
        const auto R=CurrentRoster();
        if(!J2Offer||!J2Pin||!bJ2OfferAckSent||Owner.Get()!=&PC||!R||!Replica||!Replica->Healthy())return false;
        const auto H=PWGv3J3UE::J2FragmentHeader(*J2Pin,Part);
        if(!H)return false;
        const auto Out=Replica->ReceiveJ2Fragment(*J2Pin,*H,Part.Offset,
            std::span<const uint8_t>(Part.Payload.GetData(),size_t(Part.Payload.Num())),*R);
        if(Out.result==X::Result::Abort||Out.result==X::Result::Rejected)return false;
        if(Out.ack){
            auto Msg=PWGv3J3UE::J2Control(X::control::encodePartAck(*J2Pin,*Out.ack));
            if(!Msg||J2ControlQueue.Num()>=16){Replica->CloseMembership();return false;}
            J2ControlQueue.Add(MoveTemp(*Msg));
        }
        return true;
    }
    bool J2ReceiveBarrier(APWGv3SandboxController& PC,const FPWGv3J3J2Control& Msg){
        namespace X=d32::terrain::j3::gp050join;
        if(!J2Offer||!J2Pin||!J2SentReady||!bJ2OfferAckSent||Owner.Get()!=&PC||!CurrentRoster()||!Replica||!Msg.Valid())return false;
        const auto B=X::control::decodeCompactBarrier(std::span<const uint8_t>(Msg.Payload.GetData(),size_t(Msg.Payload.Num())),
            *J2Pin,J2Pin->client,Replica->J2Identity(),*J2SentReady);
        const bool Ok=B&&B->ready.wireSerial==J2ReadySerial&&Replica->ExpectJ2Barrier(*J2Pin,*B);
        UE_LOG(LogGP020C,Display,TEXT("GP050_J2_AP_COMPACT_BARRIER accepted=%d bytes=%d"),int32(Ok),Msg.Payload.Num());
        return Ok;
    }
    bool J2MatchesOutput(UMoverComponent& M,const FMoverSyncState& Actual)const{
        if(!J2Offer||!J2Pin||!J2Readback||!CurrentRoster()||!Replica||!Replica->J2Presented(*J2Pin))return false;
        auto* P=LocalPawn.Get();
        if(!P||M.GetOwner()!=P||!P->IsLocallyControlled()||P->GetLocalRole()!=ROLE_AutonomousProxy||
           M.IsBackendAsync()||!PWGv3PhysicsRuntime::IsInstalled(M)||M.OnPostMovement.IsBound())return false;
        const auto* Pose=Actual.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* S=Actual.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        const auto& W=*J2Readback;const auto& R=W.Message.Receipt;
        return Pose&&S&&S->Valid()&&S->ProtocolVersion==9&&!S->bAuthorityBundle&&!S->bColdReseed&&
            !S->LocalResyncTicks&&S->Epoch==R.Epoch&&S->OwnId==R.Capsule&&S->Revision==R.Revision&&
            S->NativeOrigin==R.NativeOrigin&&S->Frame==R.Output.Frame&&S->J3LastAuthorityFrame==R.Authority.Frame&&
            !S->bPendingActive&&S->PendingTarget==0&&S->PendingJump==0&&S->PendingAstTransition==FPWGv3D32SyncState::AstNone&&
            PreparedBytesTag32(R.Offer.Serial,S->Frame,std::span<const uint8_t>(S->J3Topology.GetData(),size_t(S->J3Topology.Num())))==R.Output&&
            Pose->GetLocation_WorldSpace().Equals(W.Position,.1)&&Pose->GetVelocity_WorldSpace().Equals(W.Velocity,.1)&&
            P->GetActorLocation().Equals(W.Position,.1);
    }
    // The next actual NP callback may run before Actor Tick. Observe
    // both the real StartState (when supplied) and liaison pending output
    // before either can be replaced; keep the exact local finish witness.
    // Sending remains exclusively in the paced actor pump.
    bool TryFinishJ2LocalReadback(UMoverComponent& M,const FMoverSyncState* Start=nullptr){
        if(!J2Pin||!J2Readback||!J2Readback->MoverCommitted||!Replica||!Replica->Healthy())return false;
        if(Replica->J2LocalFinished())return true;
        if(Start&&!J2MatchesOutput(M,*Start))return false;
        // Exact next actual NP StartState is the replay consumption witness.
        // For ordinary ticks retain the independent pending liaison check.
        const bool bReplayConsumed=Start&&J2Readback->ReplayCandidate;
        auto* P=LocalPawn.Get();auto* L=P?P->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
        FMoverSyncState Pending;
        if(!L||(!bReplayConsumed&&(!L->ReadPendingSyncState(Pending)||!J2MatchesOutput(M,Pending))))return false;
        const auto Msg=J2Readback->Message;
        const bool Ok=Replica->FinishJ2LocalAlignment(*J2Pin,[&](const auto& B,uint64_t Frame,const auto& Bytes){
            const auto& R=Msg.Receipt;
            return R.Offer==PreparedDigestTag32(R.Offer.Serial,int32(B.domainTick),B.nativeDigest)&&
                Frame==uint64_t(R.Authority.Frame)&&PreparedBytesTag32(R.Offer.Serial,int32(Frame),Bytes)==R.Authority&&
                (bReplayConsumed?J2MatchesOutput(M,*Start):J2MatchesOutput(M,Pending))&&
                (!Start||J2MatchesOutput(M,*Start));
        });
        if(Ok&&bReplayConsumed)UE_LOG(LogGP020C,Display,TEXT("GP050_J2_AP_REPLAY_CONSUMED authority=%d output=%d"),
            Msg.Receipt.Authority.Frame,Msg.Receipt.Output.Frame);
        return Ok;
    }
    bool J2Released(APWGv3SandboxController& PC,const FPWGv3J3J2Alignment& Msg){
        if(!J2Offer||!J2Pin||!bJ2AlignedSent||!J2Readback||Owner.Get()!=&PC||!CurrentRoster()||
           !Msg.Valid()||!Msg.ReleaseFrame||Msg.Receipt!=J2Readback->Message.Receipt||!Replica->J2LocalFinished())return false;
        if(J2Release)return *J2Release==Msg;
        J2Release=Msg;return true; // only permit; real newer NP still required
    }
    bool PumpJ2(APWGv3SandboxController& PC){
        namespace X=d32::terrain::j3::gp050join;
        auto* Conn=J2Server.Get();
        if(!J2Offer||!J2Pin||!Conn||!Replica||!Replica->Healthy())return false;
        if(!bJ2OfferAckSent){
            if(PWGv3J3UE::J2APCredit(*Conn,*J2Offer)){
                bJ2OfferAckSent=true;
                UE_LOG(LogGP020C,Display,TEXT("GP050_J2_AP_ACK_SENT serial=%lld queued=%d buffered=%lld"),J2Offer->Serial,Conn->QueuedBits,(long long)Conn->SendBuffer.GetNumBits());
                PC.ServerJ3J2OfferAck(*J2Offer);
            }else if(J2AckDiagnosticTime<0.||FPlatformTime::Seconds()-J2AckDiagnosticTime>=1.){
                J2AckDiagnosticTime=FPlatformTime::Seconds();
                FBitWriter Measure(0,true);bool Ok=false;auto Copy=*J2Offer;
                const bool Encoded=Copy.NetSerialize(Measure,nullptr,Ok)&&Ok&&!Measure.IsError();
                UE_LOG(LogGP020C,Display,TEXT("GP050_J2_AP_ACK_WAIT serial=%lld ready=%d queued=%d buffered=%lld encoded=%d bits=%lld bunch=%lld packet=%d overhead=%d"),
                    J2Offer->Serial,Conn->IsNetReady(),Conn->QueuedBits,(long long)Conn->SendBuffer.GetNumBits(),Encoded,
                    (long long)Measure.GetNumBits(),(long long)Conn->GetMaxSingleBunchSizeBits(),Conn->MaxPacket,Conn->PacketOverhead);
            }
            return true;
        }
        if(!J2ControlQueue.IsEmpty()){
            if(PWGv3J3UE::J2APCredit(*Conn,J2ControlQueue[0])){
                PC.ServerJ3J2Control(J2ControlQueue[0]);J2ControlQueue.RemoveAt(0);
            }
            return true; // ACK always precedes READY
        }
        if(bJ2ReleaseObserved){
            if(!J2Release||!Replica->Interactive())return false;
            if(PWGv3J3UE::J2APCredit(*Conn,*J2Release)){
                PC.ServerJ3J2Aligned(*J2Release);
                AckedSerial=Replica->InstalledSerial();InitialPartSerial=AckedSerial;
                UE_LOG(LogGP020C,Display,TEXT("GP050_J2_AP_ACTIVE serial=%lld release=%d tx=%lld"),
                    J2Release->Receipt.Offer.Serial,J2Release->ReleaseFrame,J2Release->Receipt.Transaction);
                J2Offer.reset();J2Pin.reset();J2Readback.reset();J2Release.reset();J2SentReady.reset();J2Server.Reset();
            }
            return true;
        }
        // Replay proposals are not completion. The normal actor pump must
        // see the exact real pending Mover seed and actual pawn pose before
        // the same local alignment/readback and paced ACK path can proceed.
        if(!bJ2AlignedSent&&J2Readback&&J2Readback->ReplayCandidate&&!J2Readback->MoverCommitted){
            auto* P=LocalPawn.Get();auto* M=P?P->FindComponentByClass<UMoverComponent>():nullptr;
            auto* L=P?P->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
            FMoverSyncState Pending;
            if(M&&L&&L->ReadPendingSyncState(Pending)&&J2MatchesOutput(*M,Pending)){
                J2Readback->MoverCommitted=true;
                UE_LOG(LogGP020C,Display,TEXT("GP050_J2_AP_REPLAY_PENDING_MATCH authority=%d output=%d"),
                    J2Readback->Message.Receipt.Authority.Frame,J2Readback->Message.Receipt.Output.Frame);
            }
        }
        if(!bJ2AlignedSent&&J2Readback&&J2Readback->MoverCommitted){
            auto* P=LocalPawn.Get();auto* M=P?P->FindComponentByClass<UMoverComponent>():nullptr;
            if(M&&!Replica->J2LocalFinished())(void)TryFinishJ2LocalReadback(*M);
            if(!Replica->Healthy())return false;
            if(Replica->J2LocalFinished()&&PWGv3J3UE::J2APCredit(*Conn,J2Readback->Message)){
                const auto Msg=J2Readback->Message;
                bJ2AlignedSent=true;PC.ServerJ3J2Aligned(Msg);
                UE_LOG(LogGP020C,Display,TEXT("GP050_J2_AP_NATIVE_ALIGNED serial=%lld authority=%d output=%d"),
                    Msg.Receipt.Offer.Serial,Msg.Receipt.Authority.Frame,Msg.Receipt.Output.Frame);
            }
            return true;
        }
        if(bJ2AlignedSent)return true;
        const auto Ready=Replica->J2Ready(*J2Pin);
        if(Ready&&Ready->wireSerial>J2ReadySerial){
            auto Msg=PWGv3J3UE::J2Control(X::control::encodeReady(*Ready,Replica->J2Identity()));
            if(!Msg)return false;
            if(PWGv3J3UE::J2APCredit(*Conn,*Msg)){
                J2SentReady=*Ready;J2ReadySerial=Ready->wireSerial;PC.ServerJ3J2Control(*Msg);
            }
        }
        return true;
    }
    bool R3PermitNeutral(APWGv3SandboxController& PC,const FPWGv3J3R3Offer& Offer){
        if(!R3Offer||!R3Pin||Owner.Get()!=&PC||!CurrentRoster()||!Replica||!(Offer==*R3Offer)||
           !bR3PresentedSent||bR3Committed||!Replica->R3CheckpointPresented(*R3Pin))return false;
        if(!bR3NeutralPermit){
            if(!Replica->BeginR3NeutralWindow(*R3Pin))return false;
            bR3NeutralPermit=true;R3ClientDeadline=FPlatformTime::Seconds()+15.;
            UE_LOG(LogGP020C,Display,TEXT("GP050_R3_NEUTRAL_PERMIT_RECEIVED tx=%lld"),Offer.Transaction);
        }
        return true;
    }
    bool R3MatchesOutput(UMoverComponent& M,const FMoverSyncState& Actual)const{
        if(!R3Offer||!bR3Committed||bR3AlignedSent||!R3Readback||!CurrentRoster()||!Replica||!Replica->Interactive())return false;
        auto* P=LocalPawn.Get();
        if(!P||M.GetOwner()!=P||!P->IsLocallyControlled()||P->GetLocalRole()!=ROLE_AutonomousProxy||
           M.IsBackendAsync()||!PWGv3PhysicsRuntime::IsInstalled(M)||M.OnPostMovement.IsBound())return false;
        const auto* Pose=Actual.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* Seed=Actual.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        const auto& A=*R3Readback;const auto& Member=Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;
        if(!Pose||!Seed||!Seed->Valid()||Seed->ProtocolVersion!=9||Seed->bAuthorityBundle||Seed->bColdReseed||
           Seed->LocalResyncTicks||Seed->Epoch!=Admission.Epoch||Seed->OwnId!=Member.Capsule||
           Seed->NativeOrigin!=R3Offer->NativeBase||Seed->Frame!=A.Output.Frame||Seed->J3LastAuthorityFrame!=A.Authority.Frame||
           Seed->PendingTarget!=0||Seed->PendingJump!=0||Seed->bPendingActive||
           Seed->PendingAstTransition!=FPWGv3D32SyncState::AstNone||
           !(PreparedBytesTag32(R3Offer->Serial,Seed->Frame,std::span<const uint8_t>(Seed->J3Topology.GetData(),size_t(Seed->J3Topology.Num())))==A.Output)||
           !Pose->GetLocation_WorldSpace().Equals(A.Position,.1)||!Pose->GetVelocity_WorldSpace().Equals(A.Velocity,.1)||
           !P->GetActorLocation().Equals(A.Position,.1))return false;
        return true;
    }
    void PumpR3Aligned(APWGv3SandboxController& PC){
        if(!R3Readback||!R3Readback->MoverCommitted||bR3AlignedSent||!R3Offer||Owner.Get()!=&PC||
           !CurrentRoster()||!Replica||!Replica->Interactive()||FPlatformTime::Seconds()>=R3ClientDeadline)return;
        auto* P=LocalPawn.Get();auto* M=P?P->FindComponentByClass<UMoverComponent>():nullptr;
        auto* L=P?P->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
        if(!M||!L)return;
        if(!R3Readback->ReadbackConfirmed){
            FMoverSyncState Pending;
            if(!L->ReadPendingSyncState(Pending)||!R3MatchesOutput(*M,Pending))return;
            R3Readback->ReadbackConfirmed=true;
        }
        bR3AlignedSent=true;
        PC.ServerJ3R3Aligned(*R3Offer,R3Readback->Authority,R3Readback->Output);
        UE_LOG(LogGP020C,Display,TEXT("GP050_R3_AP_NATIVE_ALIGNED authority=%d output=%d tx=%lld"),R3Readback->Authority.Frame,R3Readback->Output.Frame,R3Offer->Transaction);
    }
    bool R3Activated(APWGv3SandboxController& PC,const FPWGv3J3R3Offer& Offer,const FPWGv3J3PreparedPairTag& Authority,const FPWGv3J3PreparedPairTag& Output){
        if(!R3Offer||!R3Readback||!bR3Committed||!bR3AlignedSent||Owner.Get()!=&PC||!CurrentRoster()||
           !(Offer==*R3Offer)||!(Authority==R3Readback->Authority)||!(Output==R3Readback->Output)||
           !Replica||!Replica->Interactive()||FPlatformTime::Seconds()>=R3ClientDeadline)return false;
        if(!bR3Activated){bR3Activated=true;UE_LOG(LogGP020C,Display,TEXT("GP050_R3_AP_ACTIVE tx=%lld epoch=%d"),Offer.Transaction,Admission.Epoch);}
        return true;
    }
    bool PreparedResourcesReady(APWGv3SandboxController& PC,uint64_t Serial)const{
        return PreparedContract&&Owner.Get()==&PC&&Serial==PreparedContract->Field.id.serial&&
            bool(CurrentRoster())&&Replica&&Replica->PreparedResourcesReady(PreparedContract->Field);
    }
    bool PreparedFieldPresented(APWGv3SandboxController& PC,uint64_t Serial)const{
        return PreparedContract&&Owner.Get()==&PC&&Serial==PreparedContract->Field.id.serial&&
            bool(CurrentRoster())&&Replica&&Replica->PreparedFieldPresented(PreparedContract->Field);
    }
    bool TraversalDependency(APWGv3SandboxController& PC,const FPWGv3J3TraversalDependencyOffer& Offer){
        namespace W=d32::terrain::j3::traversalwire;
        const auto R=CurrentRoster();
        if(!IsInGameThread()||(TraversalProtocol!=9&&TraversalProtocol!=10)||Owner.Get()!=&PC||!R||!Replica||!Offer.Valid())return false;
        const auto Mode=TraversalDependencies->current->receiptMode();
        if(Mode!=d32::terrain::j3::npTraversal(TraversalProtocol))return false;
        const auto Bytes=std::span<const uint8_t>(Offer.Payload.GetData(),size_t(Offer.Payload.Num()));
        if(const auto Cancel=W::decodeReachCancel(Bytes)){
            if(TraversalProtocol!=9)return false;
            if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FarHop"))||
               Cancel->scope.world!=uint64_t(Admission.World)||Cancel->scope.domainEpoch!=uint64_t(Admission.Epoch))return false;
            const auto Member=std::find_if(TraversalCatalogue.begin(),TraversalCatalogue.end(),[&](const auto& X){
                return X.Attempted&&X.Player==Cancel->scope.pawn&&X.Generation==Cancel->scope.pawnEpoch;
            });
            if(Member==TraversalCatalogue.end())return false;
            if(Member->ReachPreview&&Member->ReachPreview->scope==Cancel->scope&&Member->ReachPreview->sequence==Cancel->sequence){
                Member->ReachPreview.reset();return true;
            }
            return false;
        }
        auto Closure=Replica->TraversalClosure();
        if(!Closure)return false;
        const auto Preview=W::decodeReachPreview(Bytes);
        if(Preview&&TraversalProtocol!=9)return false;
        const auto D=Preview?Preview:W::decode(Bytes,Mode);
        const bool StaticVault=D&&TraversalProtocol==10&&!D->nativeFront&&d32::terrain::j3::vaultRunAsset(D->asset);
        if(D&&!StaticVault&&bool(D->nativeFront)!=(TraversalProtocol==10))return false;
        if(!D||D->scope.world!=uint64_t(Admission.World)||D->scope.domainEpoch!=uint64_t(Admission.Epoch)||
           D->expires<=Replica->ConfirmedFrame())return false;
        const auto Member=std::find_if(TraversalCatalogue.begin(),TraversalCatalogue.end(),[&](const auto& X){
            return X.Attempted&&X.Player==D->scope.pawn&&X.Generation==D->scope.pawnEpoch;
        });
        if(Member==TraversalCatalogue.end())return false;
        const auto* Def=Member->Entries.FindByPredicate([&](const auto& X){
            const auto& A=X.Definition;return A.id==D->definition&&A.revision==D->definitionRevision&&
                A.asset==D->asset&&A.assetRevision==D->assetRevision&&A.profile==D->profile;
        });
        pwg::traversal::FNativeAstAirSelection Checked;
        if(!Def||!CatchStartSelection32(*D,*Def,Checked))return false;
        if(Preview){
            if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FarHop"))||
               !TraversalDependencies->current->validateReachPreview(*D,*R,*Closure,W::Definition{Def->Definition,Def->Required,Def->Grips})||
               Member->ReachPreviewHigh>=D->sequence)return false;
            Member->ReachPreview=*D;Member->ReachPreviewHigh=D->sequence;
            return true; // never admitted or ACKed as an action
        }
        std::optional<W::NativeFrontWitness> NativeWitness;
        std::optional<W::StaticVaultWitness> VaultWitness;
        if(D->nativeFront){
            namespace T=pwg::traversal;namespace F=pwg::field::traversal32;
            const auto* Seed=Replica->Gameplay(*R);
            const auto Bound=Replica->Bound();
            const auto& Contract=Replica->ProfileContract().objects();
            if(!Contract||!Seed||!Bound||Closure->bound()!=Bound||Seed->frame>=D->start)return false;
            const auto Pawn=std::find_if(Seed->members.begin(),Seed->members.end(),[&](const auto& X){
                return X.player==D->scope.pawn&&X.generation==D->scope.pawnEpoch&&!X.rig;});
            if(Pawn==Seed->members.end())return false;
            const auto Body=std::find_if(Seed->bodies.begin(),Seed->bodies.end(),[&](const auto& X){return X.key==Pawn->capsule;});
            if(Body==Seed->bodies.end())return false;
            const T::Vec2 Center{Body->pose.p.x,Body->pose.p.z};
            const T::CapsuleProfile Cap{Def->Definition.profile,Def->RadiusCm,Def->HalfHeightCm,.01};
            const auto Coverage=CatchCoverage32(*Def,Center);
            auto Binding=[&](d32::Key K){return Replica->SupportBinding(K,*R);};
            const auto Field=F::seedField({Bound,Closure->stamp(),Seed->frame},Bound,*Seed,Pawn->capsule,D->scope,Cap,Coverage,
                [](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;},Binding);
            // Local completed solver seed and installed lease, never target identities from RPC.
            const d32::wire::Packet Historical{Closure->stamp(),*Seed,{}};
            NativeWitness=W::NativeFrontWitness::prove(*D,{Def->Definition,Def->Required,Def->Grips},
                *Closure,*Contract,Historical,*R,uint64(Admission.Recipient),Field,Coverage,Binding);
            if(!NativeWitness)return false;
        }else if(Def->Vault11||Def->VaultRun||Def->Vault5){
            namespace T=pwg::traversal;namespace F=pwg::field::traversal32;
            const bool RemoteRun=Def->VaultRun&&D->scope.pawn!=uint64(Admission.Recipient);
            const auto Remote=RemoteRun?Replica->RemoteGroundFrame(D->scope.pawn,D->scope.pawnEpoch,D->start,*R):std::nullopt;
            if(RemoteRun&&!Remote)return false;
            const auto* Seed=Remote?Remote->seed:Replica->Gameplay(*R);
            const auto Bound=Replica->Bound();
            if(!Seed||!Bound||Closure->bound()!=Bound)return false;
            const auto MemberSeed=std::find_if(Seed->members.begin(),Seed->members.end(),[&](const auto& X){
                return X.player==D->scope.pawn&&X.generation==D->scope.pawnEpoch&&!X.rig;});
            if(MemberSeed==Seed->members.end())return false;
            const auto Body=std::find_if(Seed->bodies.begin(),Seed->bodies.end(),[&](const auto& X){return X.key==MemberSeed->capsule;});
            if(Body==Seed->bodies.end())return false;
            const T::Vec2 Center{Body->pose.p.x,Body->pose.p.z};
            const T::CapsuleProfile Cap{Def->Definition.profile,Def->RadiusCm,Def->HalfHeightCm,.01};
            const T::FeatureCoverage Coverage=CatchCoverage32(*Def,Center);
            auto Binding=[&](d32::Key K){return Replica->SupportBinding(K,*R);};
            const auto Field=F::seedField({Bound,F::stampOf(Bound),Seed->frame},Bound,*Seed,MemberSeed->capsule,D->scope,Cap,Coverage,
                [](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;},Binding);
            const auto Ground=Remote?Remote->ground:Replica->Ground(MemberSeed->capsule,*R);
            const TCHAR* Why=TEXT("stationary");
            if(StaticVault){
                const auto& Contract=Replica->ProfileContract().objects();
                if(!Contract||!Def->VaultRun)return false;
                const d32::wire::Packet Historical{Closure->stamp(),*Seed,{}};
                VaultWitness=W::StaticVaultWitness::prove(*D,*Def->VaultRun,*Closure,*Contract,Historical,*R,
                    uint64(Admission.Recipient),Field,Coverage,Ground,Binding,true);
                Why=VaultWitness?TEXT("pass"):TEXT("static_vault_witness");
            }
            const bool Proven=StaticVault?bool(VaultWitness):Def->Vault5?RegisteredVault5Proof32(*Def->Vault5,*D,*Closure,Field,*Seed,MemberSeed->capsule,Ground,Cap,Coverage,Binding):Def->VaultRun?bool(d32::vaultowner::ProveRun(*Def->VaultRun,*D,*Closure,Field,*Seed,MemberSeed->capsule,Ground,Cap,Coverage,Binding,&Why,true)):
                bool(d32::vaultowner::ProveVault(*Def->Vault11,*D,*Closure,Field,*Seed,MemberSeed->capsule,Ground,Cap,Coverage,Binding));
            if(Proven&&Remote)UE_LOG(LogGP020C,Display,TEXT("GP040_VAULTRUN_REMOTE_ACK_PROOF player=%llu confirmed=%llu frame=%llu start=%llu vx=%.6f support=%llu"),
                (unsigned long long)D->scope.pawn,(unsigned long long)Replica->ConfirmedFrame(),(unsigned long long)Seed->frame,(unsigned long long)D->start,Body->pose.v.x,(unsigned long long)Ground.support.id);
            if(!Proven){
                UE_LOG(LogGP020C,Display,TEXT("GP040_VAULT11_ACK_DENY player=%llu frame=%llu start=%llu reason=%s x=%.6f z=%.6f vx=%.6f vz=%.6f"),
                    (unsigned long long)D->scope.pawn,(unsigned long long)Seed->frame,(unsigned long long)D->start,Why,Center.x,Center.z,Body->pose.v.x,Body->pose.v.z);
                return false;
            }
        }
        // Native history keeps at most 121 frames. A confirmed floor can
        // retire old expired values, never a speculative future frame.
        const auto Frame=Replica->ConfirmedFrame();
        if(Frame>121&&!TraversalDependencies->current->retireBefore(Frame-121))return false;
        const auto Accepted=TraversalDependencies->current->admit(Bytes,*R,*Closure,W::Definition{Def->Definition,Def->Required,Def->Grips},
            NativeWitness?&*NativeWitness:nullptr,VaultWitness?&*VaultWitness:nullptr);
        if(Accepted!=W::Admission::Accepted&&Accepted!=W::Admission::Duplicate)return false;
        const auto Ack=PWGv3J3UE::TraversalAck(*D,Bytes);if(!Ack.Valid())return false;
        // Fault injection is fenced to an explicitly opted-in test-only
        // standalone harness fixture. The real dependency is admitted
        // and validated as usual; only its acknowledgement is withheld.
        const bool WithholdGroundAck=pwg::traversal::NativeAstGroundCatchAsset(D->asset)&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundMotor"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040GroundTestWithholdAck"));
        const bool WithholdHangAck=pwg::traversal::NativeAstHangUpAsset(D->asset)&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HangUp"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HangTestWithholdAck"));
        const bool WithholdHopAck=pwg::traversal::NativeAstLedgeHopAsset(D->asset)&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3Sandbox"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040CatchFixture"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040Hop"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040HopTestWithholdAck"));
        if(WithholdHopAck){UE_LOG(LogGP020C,Display,TEXT("GP040_HOP_TEST_ACK_WITHHELD player=%llu sequence=%llu start=%llu"),
            (unsigned long long)D->scope.pawn,(unsigned long long)D->sequence,(unsigned long long)D->start);}
        else if(!WithholdGroundAck&&!WithholdHangAck)PC.ServerJ3TraversalDependencyAck(Ack);
        else if(WithholdHangAck){UE_LOG(LogGP020C,Display,TEXT("GP040_HANG_TEST_ACK_WITHHELD player=%llu sequence=%llu start=%llu"),
            (unsigned long long)D->scope.pawn,(unsigned long long)D->sequence,(unsigned long long)D->start);}
        else UE_LOG(LogGP020C,Display,TEXT("GP040_GROUND_TEST_ACK_WITHHELD player=%llu sequence=%llu start=%llu"),
            (unsigned long long)D->scope.pawn,(unsigned long long)D->sequence,(unsigned long long)D->start);
        UE_LOG(LogGP020C,Display,TEXT("GP040_AST_DEPENDENCY_AP player=%llu sequence=%llu start=%llu confirmed=%llu asset=%llu admission=%d"),
            (unsigned long long)D->scope.pawn,(unsigned long long)D->sequence,(unsigned long long)D->start,
            (unsigned long long)Frame,(unsigned long long)D->asset,int32(Accepted));
        return true;
    }
    bool RequestResync(){
        if(ResetId.IsValid())return false; // one frozen initial transfer, no recovery/delta
        auto* PC=Owner.Get();const auto S=Replica->RecoverySerial();
        if(!PC||!S||S==RequestedResyncSerial||S>uint64_t(MAX_int64))return false;
        if(!Replica->PermitSnapshot())return false;
        RequestedResyncSerial=S;PC->ServerJ3Resync(int64(S));return true;
    }
    // Client owner must already exist with independent fresh roster pins
    // and ArmPreparedField. Never construct it from received headers.
    bool PreparedPart(APWGv3SandboxController& PC,const FPWGv3J3PreparedPart& P){
        namespace C=d32::terrain::j3;
        auto R=CurrentRoster();
        if(!PreparedContract||Owner.Get()!=&PC||!R||!Replica||!Replica->Healthy()||!P.HeaderValid(P.Payload.Num())||P.Digest.Num()!=32||
           P.World!=Admission.World||P.DomainEpoch!=Admission.Epoch||P.Recipient!=Admission.Recipient)return false;
        const auto& M=Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;
        if(P.Generation!=M.Generation||P.Capsule!=M.Capsule)return false;
        C::PartHeader H{{uint64_t(P.World),uint64_t(P.FieldEpoch),uint64_t(P.DomainEpoch),uint64_t(P.Recipient),
            uint64_t(P.Generation),uint64_t(P.Serial),uint64_t(P.Transaction)},uint32_t(P.Total),P.Index,P.Count,{},C::transport::Profile::Legacy}; // PREPARED v1 uses fixed legacy framing.
        std::copy_n(P.Digest.GetData(),32,H.digest.begin());
        const auto S=Replica->ReceivePreparedField(H,uint64_t(P.Capsule),uint64_t(P.Revision),
            std::span<const uint8_t>(P.Payload.GetData(),size_t(P.Payload.Num())));
        if(S!=C::PartStatus::Pending&&S!=C::PartStatus::Complete&&S!=C::PartStatus::Duplicate)return false;
        PC.ServerJ3PreparedPartAck(P.Serial,P.Index);return true; // bytes only
    }
    bool PreparedPair(APWGv3SandboxController& PC,const FPWGv3J3PreparedPairOffer& Offer){
        auto R=CurrentRoster();
        if(!PreparedContract||PreparedPairTag||!bPreparedPresentedSent||Owner.Get()!=&PC||!R||!Replica||!Offer.Valid()||
           uint64_t(Offer.Serial)!=PreparedContract->Field.id.serial)return false;
        if(!Replica->StagePreparedPair(PreparedContract->Field,uint64_t(Offer.Frame),
            std::span<const uint8_t>(Offer.Receipt.GetData(),size_t(Offer.Receipt.Num())),*R))return false;
        PreparedPairTag=PreparedPairTag32(Offer);
        PC.ServerJ3PreparedPairStaged(*PreparedPairTag);return true;
    }
    bool PermitPreparedPairCommit(APWGv3SandboxController& PC,const FPWGv3J3PreparedPairTag& Tag,int32 LiveFrame){
        if(!PreparedContract||!PreparedPairTag||!Tag.Valid()||!(*PreparedPairTag==Tag)||
           LiveFrame<Tag.Frame||PreparedMinLiveFrame||Owner.Get()!=&PC||uint64_t(Tag.Serial)!=PreparedContract->Field.id.serial||
           !CurrentRoster()||!Replica||!Replica->PermitPreparedPairCommit(PreparedContract->Field,uint64_t(Tag.Frame)))return false;
        PreparedMinLiveFrame=LiveFrame;return true;
    }
    bool MatchesPreparedAlignedOutput(UMoverComponent& M,const FMoverSyncState& Actual){
        if(!bPreparedPairCommitted||bPreparedAlignedSent||!PendingAlignedOutput||!PreparedPairTag||
           !CurrentRoster()||!Replica||!Replica->Interactive())return false;
        const auto& C=*PendingAlignedOutput;const auto& Ack=C.Receipt;
        auto* P=LocalPawn.Get();
        if(!P||M.GetOwner()!=P||!P->IsLocallyControlled()||P->GetLocalRole()!=ROLE_AutonomousProxy||
           M.IsBackendAsync()||!PWGv3PhysicsRuntime::IsInstalled(M)||M.OnPostMovement.IsBound())return false;
        const auto* Pose=Actual.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* Seed=Actual.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        auto Bound=Replica->Bound();
        if(!Ack.Valid()||!(Ack.Offer==*PreparedPairTag)||!Bound||
           Bound->id.content.nextTx!=uint64_t(Ack.Transaction)||
           !Pose||!Seed||!Seed->Valid()||Seed->ProtocolVersion!=5||Seed->bAuthorityBundle||Seed->bColdReseed||
           Seed->LocalResyncTicks||Seed->Epoch!=Ack.Epoch||Seed->Frame!=Ack.Output.Frame||
           Seed->Revision!=Ack.Revision||Seed->NativeOrigin!=Ack.NativeOrigin||
           Seed->OwnId!=Ack.Capsule||Seed->J3LastAuthorityFrame!=Ack.Authority.Frame||
           Seed->PendingTarget!=0||Seed->PendingJump!=0||Seed->bPendingActive||
           !(PreparedBytesTag32(Ack.Offer.Serial,Seed->Frame,std::span<const uint8_t>(Seed->J3Topology.GetData(),size_t(Seed->J3Topology.Num())))==Ack.Output)||
           !Pose->GetLocation_WorldSpace().Equals(C.Position,.1)||!Pose->GetVelocity_WorldSpace().Equals(C.Velocity,.1)||
           !P->GetActorLocation().Equals(C.Position,.1))return false;
        return true;
    }
    // Called only after real A::Commit and insertion of the actual NP5
    // into the output collection. A proposed Predict result is not enough.
    void ObservePreparedAlignedMoverOutput(UMoverComponent& M,const FMoverSyncState& Actual,int32 NativeFrame,bool bResim){
        if(J2Offer&&J2Readback&&!bJ2AlignedSent&&Replica&&!Replica->J2LocalFinished()&&
           J2Readback->ReplayCandidate==bResim&&
           int64(NativeFrame)==int64(J2Readback->Message.Receipt.NativeOrigin)+J2Readback->Message.Receipt.Authority.Frame&&
           J2MatchesOutput(M,Actual)){
            J2Readback->MoverCommitted=true;
        }
        // R3 also consumes only an actual committed native replay output.
        // No callback sends an ACK or opens the pair. The subsequent exact
        // StartState or independently read pending state is required.
        if(R3Offer&&R3Readback&&R3Readback->ReplayCandidate==bResim&&
           int64(NativeFrame)==int64(R3Offer->NativeBase)+R3Readback->Authority.Frame&&
           R3MatchesOutput(M,Actual))R3Readback->MoverCommitted=true;
        if(bResim)return;
        if(!PendingAlignedOutput)return;
        const auto& Ack=PendingAlignedOutput->Receipt;
        if(int64(NativeFrame)!=int64(Ack.NativeOrigin)+Ack.Authority.Frame||
           !MatchesPreparedAlignedOutput(M,Actual))return;
        PendingAlignedOutput->MoverCommitted=true;
    }
    // Actor pump independently reads the real pending NP output, not the
    // simulation callback's proposed value. Never send from that callback.
    void PumpPreparedAligned(APWGv3SandboxController& PC){
        if(Owner.Get()!=&PC||!PendingAlignedOutput||!PendingAlignedOutput->MoverCommitted||
           !HPresentation||PreparedVisualFrame<uint64_t(PendingAlignedOutput->Receipt.Authority.Frame))return;
        auto* P=LocalPawn.Get();auto* M=P?P->FindComponentByClass<UMoverComponent>():nullptr;
        auto* L=P?P->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
        FMoverSyncState Pending;
        if(!M||!L||!L->ReadPendingSyncState(Pending)||!MatchesPreparedAlignedOutput(*M,Pending))return;
        const auto Ack=PendingAlignedOutput->Receipt;
        // Local transfer is genuinely installed and aligned. No generic
        // Installed RPC, no local input activation, no repeated send.
        if(!Replica->MarkInstalled())return;
        AckedSerial=Replica->Serial();
        bPreparedAlignedSent=true;
        PC.ServerJ3PreparedAligned(Ack);
        UE_LOG(LogGP020C,Display,TEXT("J3H_CLIENT_ALIGNED_ACK serial=%lld authority=%d output=%d"),
            Ack.Offer.Serial,Ack.Authority.Frame,Ack.Output.Frame);
    }
    bool AcceptPreparedActivated(APWGv3SandboxController& PC,const FPWGv3J3PreparedAlignedReceipt& Ack){
        if(!bPreparedPairCommitted||!bPreparedAlignedSent||!PendingAlignedOutput||!PreparedPairTag||
           Owner.Get()!=&PC||!Ack.Valid()||!(Ack==PendingAlignedOutput->Receipt)||
           !(Ack.Offer==*PreparedPairTag)||!CurrentRoster()||!Replica||!Replica->Interactive()||
           !HPresentation||PreparedVisualFrame<uint64_t(Ack.Authority.Frame))return false;
        auto Bound=Replica->Bound();
        if(!Bound||Bound->id.content.nextTx!=uint64_t(Ack.Transaction))return false;
        if(bPreparedPairActivated)return true; // exact repeat only
        bPreparedPairActivated=true;
        UE_LOG(LogGP020C,Display,TEXT("J3H_CLIENT_PREPARED_ACTIVE serial=%lld epoch=%d"),Ack.Offer.Serial,Ack.Epoch);
        return true;
    }
    bool Part(APWGv3SandboxController& PC,const FPWGv3J3Part& P){
        if(J2Offer)return false; // J2 owns the only content lane until terminal echo
        if(P.bR3Checkpoint||(R3Offer&&!bR3Activated))return R3Offer&&!bR3Committed&&P.bR3Checkpoint&&R3Part(PC,P);
        using namespace pwg::j3pace;
        const bool Eligible=bool(AttachedOffer)||(Replica&&Replica->ProfileContract().profile()==d32::wire::Profile::Legacy);
        if(!Replica||P.TransportProfile()!=Replica->TransportProfile())return false;
        const bool Scaled=P.FieldProtocol==2;
        const bool Initial=Scaled||scope(Eligible,bool(PreparedContract)||bPreparedPairCommitted,ResetId.IsValid(),P.Serial,P.Transaction);
        if(!P.IsInitialFragment())return !Initial&&!InitialParts.active()&&PartWhole(PC,P);
        const auto& M=Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;
        if(!Initial||Owner.Get()!=&PC||!CurrentRoster()||!Replica||!Replica->Healthy()||
           P.World!=Admission.World||P.Epoch!=Admission.Epoch||P.Recipient!=M.Player||P.Generation!=M.Generation||
           P.Digest.Num()!=32||!P.Cutover.IsEmpty()||!P.FragmentValid(P.Payload.Num()))return false;
        if(uint64(P.Serial)<=RequestedResyncSerial)return true; // retired fragments drain, no ACK
        const auto K=P.FragmentKey();
        if(Scaled){
            using Admit=d32::terrain::j3::TransferRecovery::Admit;
            const auto A=Replica->ScaledFragmentAdmission(K);
            if(A==Admit::Stale)return true; // no allocation, no clock progress
            if(A==Admit::Rejected)return false;
        }
        if(Scaled&&uint64(P.Serial)!=InitialPartSerial){
            if(uint64(P.Serial)<InitialPartSerial)return true;
            if(P.Index||P.FragmentOffset||(InitialPartSerial>RequestedResyncSerial&&InitialParts.active()))return false;
            InitialParts=pwg::j3pace::Assembly{};InitialNextPart=0;InitialPartSerial=uint64(P.Serial);
        }
#if !UE_BUILD_SHIPPING
        // Explicit developer harness only. Acknowledge neither missing bytes
        // nor the partial logical part. Exercise the SAME ordinary idle
        // recovery path; this is controlled client refusal, not packet loss.
        const bool ProductFault=Scaled&&APWGv3DynamicPlayground::GP050ProductRequested()&&P.Transaction>1;
        if(ProductFault&&GP050FaultPartialSerial==uint64(P.Serial))return true;
        if(ProductFault&&!GP050FaultPartialSerial&&P.Index==0&&P.FragmentOffset>0&&InitialParts.active()&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050FaultPartial"))){
            GP050FaultPartialSerial=uint64(P.Serial);GP050FaultRetiredFragment=P;
            UE_LOG(LogGP020C,Display,TEXT("GP050_M3_PARTIAL_DROP serial=%lld tx=%lld offset=%d"),P.Serial,P.Transaction,P.FragmentOffset);
            return true;
        }
#endif
        if(P.Index!=InitialNextPart)return false;
        const auto Status=InitialParts.push(K,P.FragmentTotal,P.FragmentOffset,
            std::span<const uint8_t>(P.Payload.GetData(),size_t(P.Payload.Num())));
        if(Status==pwg::j3pace::Status::Reject)return false;
        if(Status==pwg::j3pace::Status::Duplicate)return true; // identical in-flight fragment, no deadline refresh
#if !UE_BUILD_SHIPPING
        if(ProductFault&&!bGP050FaultDuplicateObserved&&Status==pwg::j3pace::Status::Pending&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050FaultDuplicateFragment"))){
            const auto Duplicate=InitialParts.push(K,P.FragmentTotal,P.FragmentOffset,
                std::span<const uint8_t>(P.Payload.GetData(),size_t(P.Payload.Num())));
            if(Duplicate!=pwg::j3pace::Status::Duplicate)return false;
            bGP050FaultDuplicateObserved=true;
            UE_LOG(LogGP020C,Display,TEXT("GP050_M3_DUPLICATE_FRAGMENT serial=%lld tx=%lld"),P.Serial,P.Transaction);
        }
#endif
        if(Scaled&&!Replica->NoteScaledFragment(K,P.FragmentTotal,P.FragmentOffset,P.Payload.Num())){
            UE_LOG(LogGP020C,Error,TEXT("GP031_SCALED_PROGRESS_DENIED serial=%lld tx=%lld part=%d offset=%d"),
                P.Serial,P.Transaction,int32(P.Index),P.FragmentOffset);
            return false;
        }
#if !UE_BUILD_SHIPPING
        if(ProductFault&&GP050FaultRetiredFragment.IsSet()&&uint64(P.Serial)>GP050FaultPartialSerial){
            // Deliberately replay one bounded retired fragment through
            // the actual receive path after the replacement has progress.
            auto Old=MoveTemp(GP050FaultRetiredFragment.GetValue());GP050FaultRetiredFragment.Reset();
            const auto Capacity=InitialParts.bufferCapacity();const auto Index=InitialNextPart;
            if(!Part(PC,Old)||InitialPartSerial!=uint64(P.Serial)||InitialNextPart!=Index||InitialParts.bufferCapacity()!=Capacity)return false;
            UE_LOG(LogGP020C,Display,TEXT("GP050_M3_RETIRED_FRAGMENT old=%lld new=%lld tx=%lld"),Old.Serial,P.Serial,P.Transaction);
        }
#endif
        if(Scaled&&(P.FragmentOffset==0||Status==pwg::j3pace::Status::Complete||P.FragmentOffset/2048!=(P.FragmentOffset+P.Payload.Num())/2048))
            UE_LOG(LogGP020C,Display,TEXT("GP031_SCALED_PROGRESS serial=%lld tx=%lld part=%d offset=%d bytes=%d total=%d"),
                P.Serial,P.Transaction,int32(P.Index),P.FragmentOffset,P.Payload.Num(),P.FragmentTotal);
        if(Status==pwg::j3pace::Status::Pending)return true;
        if(PWGv3F6UE::Enabled()&&P.Index==0)UE_LOG(LogTemp,Display,TEXT("GP031_F6_WIRE role=client tx=%lld serial=%lld phase=fragment fragment_capacity=%llu"),
            P.Transaction,P.Serial,(unsigned long long)InitialParts.bufferCapacity());
        auto Whole=InitialParts.take();if(!Whole)return false;
        TArray<uint8> Wire;Wire.Append(Whole->data(),int32(Whole->size()));
        FMemoryReader Reader(Wire);FPWGv3J3Part Logical;bool Ok=false;
        if(!Logical.NetSerialize(Reader,nullptr,Ok)||!Ok||Reader.IsError()||
           Reader.Tell()!=Wire.Num()||Logical.IsInitialFragment()||Logical.FragmentKey()!=K)return false;
        UE_LOG(LogTemp,Display,TEXT("J3_INITIAL_PACE_REASSEMBLED serial=%lld part=%d bytes=%d payload=%d cutover=%d"),
            Logical.Serial,int32(Logical.Index),Wire.Num(),Logical.Payload.Num(),Logical.Cutover.Num());
        ++InitialNextPart;
        return PartWhole(PC,Logical); // existing digest, exact Cutover, ACK, install gates
    }
    bool R3Part(APWGv3SandboxController& PC,const FPWGv3J3Part& P){
        namespace C=d32::terrain::j3;
        if(!R3Offer||!R3Pin||Owner.Get()!=&PC||!CurrentRoster()||!Replica||!Replica->Healthy()||
           bR3PresentedSent||!P.bR3Checkpoint||!P.IsInitialFragment()||P.FieldProtocol!=2||
           P.Digest.Num()!=32||!P.Cutover.IsEmpty()||!P.FragmentValid(P.Payload.Num())||
           P.World!=Admission.World||P.Epoch!=Admission.Epoch||P.Recipient!=Admission.Recipient||
           uint64_t(P.Generation)!=R3Pin->id.pawnGeneration||P.Serial!=R3Offer->Serial||P.Transaction!=R3Offer->Transaction||
           P.Index!=InitialNextPart)return false;
        const auto K=P.FragmentKey();
        const auto Status=InitialParts.push(K,P.FragmentTotal,P.FragmentOffset,
            std::span<const uint8_t>(P.Payload.GetData(),size_t(P.Payload.Num())));
        if(Status==pwg::j3pace::Status::Reject)return false;
        if(Status==pwg::j3pace::Status::Duplicate||Status==pwg::j3pace::Status::Pending)return true;
        auto Whole=InitialParts.take();if(!Whole)return false;
        TArray<uint8> Wire;Wire.Append(Whole->data(),int32(Whole->size()));
        FMemoryReader Reader(Wire);FPWGv3J3Part Logical;bool Ok=false;
        if(!Logical.NetSerialize(Reader,nullptr,Ok)||!Ok||Reader.IsError()||Reader.Tell()!=Wire.Num()||
           !Logical.bR3Checkpoint||Logical.IsInitialFragment()||Logical.FragmentKey()!=K||!Logical.Cutover.IsEmpty())return false;
        C::PartHeader H{R3Pin->id,uint32_t(Logical.Total),Logical.Index,Logical.Count,{},C::transport::Profile::Scaled};
        std::copy_n(Logical.Digest.GetData(),32,H.digest.begin());
        const auto S=Replica->ReceiveR3Checkpoint(*R3Pin,H,std::span<const uint8_t>(Logical.Payload.GetData(),size_t(Logical.Payload.Num())));
        if(S!=C::PartStatus::Pending&&S!=C::PartStatus::Complete)return false;
        ++InitialNextPart;PC.ServerJ3PartAck(Logical.Serial,Logical.Index);
        UE_LOG(LogGP020C,Display,TEXT("GP050_R3_PART_RECEIVED tx=%lld part=%d wire=%d"),Logical.Transaction,int32(Logical.Index),Wire.Num());
        return true;
    }
    bool PartWhole(APWGv3SandboxController& PC,const FPWGv3J3Part& P){
        namespace C=d32::terrain::j3;
        const auto& M=Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;
        auto R=CurrentRoster();
        if((R3Offer&&!bR3Activated)||P.bR3Checkpoint||Owner.Get()!=&PC||!R||!Replica->Healthy()||P.TransportProfile()!=Replica->TransportProfile()||!P.HeaderValid(P.Payload.Num())||P.Digest.Num()!=32||!P.CutoverValid(P.Cutover.Num())||
           P.World!=Admission.World||P.Epoch!=Admission.Epoch||P.Recipient!=M.Player||P.Generation!=M.Generation)return false;
        if(ResetId.IsValid()&&(P.Serial!=1||P.Transaction!=1))return false;
        C::PartHeader H{{uint64_t(P.World),R3Offer?uint64_t(R3Offer->FieldEpoch):uint64_t(P.Epoch),uint64_t(P.Epoch),uint64_t(P.Recipient),uint64_t(P.Generation),uint64_t(P.Serial),uint64_t(P.Transaction)},
            uint32_t(P.Total),P.Index,P.Count,{},P.TransportProfile()};
        std::copy_n(P.Digest.GetData(),32,H.digest.begin());
        const auto S=Replica->Part(H,std::span<const uint8_t>(P.Payload.GetData(),size_t(P.Payload.Num())),
            std::span<const uint8_t>(P.Cutover.GetData(),size_t(P.Cutover.Num())),*R);
        if(S==C::PartStatus::Pending||S==C::PartStatus::Complete||S==C::PartStatus::Duplicate){
            if(ResetId.IsValid()){
                if(P.Index==0){
                    const auto Bytes=std::span<const uint8_t>(P.Cutover.GetData(),size_t(P.Cutover.Num()));
                    // Part() has already checked the installed-channel cutover.
                    // Pin the original logical origin from the same exact receipt.
                    const auto Packet=Replica->ProfileContract().decode(Bytes,*R);
                    if(!Packet||Packet->seed.frame!=1||Packet->seed.epoch!=uint64_t(Admission.Epoch)||
                       Packet->seed.nativeOrigin<0||Packet->seed.nativeOrigin>=MAX_int32)return false;
                    if(ResetSnapshotOrigin!=INDEX_NONE&&ResetSnapshotOrigin!=Packet->seed.nativeOrigin)return false;
                    ResetSnapshotOrigin=int32(Packet->seed.nativeOrigin);
                    const auto Hash=C::payloadHash(Bytes);
                    TArray<uint8> Receipt;Receipt.Append(Hash.data(),int32(Hash.size()));
                    if(!ResetFieldDigest.IsEmpty()&&(ResetFieldDigest!=P.Digest||ResetCutoverDigest!=Receipt))return false;
                    ResetFieldDigest=P.Digest;ResetCutoverDigest=MoveTemp(Receipt);
                }
                PC.ServerJ3ResetPartAck(ResetId,Admission.Epoch,P.Serial,P.Index);
            }else PC.ServerJ3PartAck(P.Serial,P.Index);
            return true;
        }
        if(S==C::PartStatus::Stale)return true; // retired reliable parts drain without ACK or new allocation
        return RequestResync();
    }
    bool Pump(){
        auto R=CurrentRoster();auto* PC=Owner.Get();
        if(!R||!PC||!Replica->Healthy()){
            bClosed=true;if(HPresentation)HPresentation->Shutdown();Replica->CloseMembership();ExactInbox.Reset();return false;
        }
        using J=pwg::j1::Code;
        const bool F6=PWGv3F6UE::Enabled()&&GFrameCounter%60==0&&F6LastPumpFrame!=GFrameCounter;
        const double Start=F6?FPlatformTime::Seconds():0.;
        const auto C=Replica->Pump(*R);
        if(F6){F6LastPumpFrame=GFrameCounter;PWGv3F6UE::Timing(TEXT("client"),TEXT("pump"),GFrameCounter,(FPlatformTime::Seconds()-Start)*1000.,false);}
        if(C==J::Poisoned){bClosed=true;if(HPresentation)HPresentation->Shutdown();Replica->CloseMembership();ExactInbox.Reset();return false;}
        if(J2Offer){
            if(C!=J::Pending&&C!=J::NotReady&&C!=J::Ok)return false;
            return PumpJ2(*PC); // no ordinary Installed, resync, or NP acceptance
        }
        if(R3Offer&&!bR3Committed){
            if(bR3NeutralPermit&&FPlatformTime::Seconds()>=R3ClientDeadline)return false;
            if(C!=J::Pending&&C!=J::NotReady)return false;
            if(!bR3PresentedSent&&R3Pin&&Replica->R3CheckpointPresented(*R3Pin)){
                bR3PresentedSent=true;
                UE_LOG(LogGP020C,Display,TEXT("GP050_R3_AP_DORMANT_WITNESS tx=%lld fresh_epoch=%d native_base=%d viewport=1 gameplay=0"),
                    R3Offer->Transaction,Admission.Epoch,R3Offer->NativeBase);
                PC->ServerJ3R3Presented(*R3Offer);
            }
            return true;
        }
        // PREPARED has no admitted pair, final Installed, resync or NP ACK.
        if(PreparedContract){
            if(C!=J::Pending&&C!=J::NotReady)return false;
            const auto Serial=PreparedContract->Field.id.serial;
            // CP22 only: actual committed root + coherent viewport witness
            // + native static geometry/J1 feature proof, no NP authorization.
            if(!bPreparedPresentedSent&&PreparedFieldPresented(*PC,Serial)){
                bPreparedPresentedSent=true;
                PC->ServerJ3PreparedPresented(int64(Serial));
            }
            return true;
        }
        if(C!=J::Ok&&C!=J::Pending&&C!=J::NotReady)return bPreparedPairCommitted&&!bPreparedPairActivated?false:RequestResync();
        const auto S=Replica->InstalledSerial();auto Bound=Replica->Bound();
        if(S&&S>AckedSerial&&Bound&&(!bPreparedPairCommitted||bPreparedPairActivated)){
            FString Digest;for(auto Byte:Bound->id.content.digest)Digest+=FString::Printf(TEXT("%02x"),uint32(Byte));
            UE_LOG(LogGP020C,Display,TEXT("J3_CLIENT_CONTENT tx=%llu digest=%s"),(unsigned long long)Bound->id.content.nextTx,*Digest);
            if(ResetId.IsValid()){
                if(!AttachedOffer||S!=1||Bound->id.content.nextTx!=1||ResetSnapshotOrigin<0||ResetFieldDigest.Num()!=32||ResetCutoverDigest.Num()!=32)return false;
                if(!Replica->MarkInstalled())return false;AckedSerial=S;
                PC->ServerJ3ResetInstalled(*AttachedOffer,ResetId,int64(S),1,ResetFieldDigest,ResetCutoverDigest);
            }else{if(!Replica->MarkInstalled())return false;AckedSerial=S;PC->ServerJ3Installed(int64(S),int64(Bound->id.content.nextTx));}
            UE_LOG(LogGP020C,Display,TEXT("J3_CLIENT_INSTALLED tx=%llu geometry=%llu activation=%llu serial=%llu"),
                (unsigned long long)Bound->id.content.nextTx,(unsigned long long)Bound->id.content.geometryRevision,
                (unsigned long long)Bound->id.activationTick,(unsigned long long)S);
        }
        if((AttachedFixture||PreparedVisualDescriptor)&&!Replica->Interactive()&&HPresentation){
            HPresentation->Shutdown();HPresentation.reset();HLastPresented=0;PreparedVisualFrame=0;
        }
        if((AttachedFixture||PreparedVisualDescriptor)&&Replica->Interactive()){
            if(!HPresentation){
                auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));auto* Actor=PresentationOwner.Get();
                if(!Mesh||!Actor)return false;
                HPresentation=std::make_unique<PWGv3Hybrid::FPresentation>();
                const auto& Desc=PreparedVisualDescriptor?*PreparedVisualDescriptor:AttachedFixture->descriptor;
                if(!HPresentation->Prepare(*Actor,*Mesh,Desc,20.f))return false;
            }
            auto Packet=Replica->VisualAuthority(*R);
            if(!Packet)return false;
            const auto& ReceiptSeed=Packet->seed;const auto& A=Replica->ProfileContract().attached();
            if(!A||!HPresentation->Publish(ReceiptSeed,{ReceiptSeed.epoch,ReceiptSeed.frame,ReceiptSeed.revision,ReceiptSeed.geometryRevision,ReceiptSeed.originId,A->group.id,A->binding.generation,A->semanticFeature,ReceiptSeed.ownPlayer,ReceiptSeed.nativeOrigin},d32::topology::Assembly::HybridPendulum))return false;
            if(PreparedVisualDescriptor)PreparedVisualFrame=ReceiptSeed.frame;
            if(!HLastPresented||ReceiptSeed.frame>=HLastPresented+15){
                HLastPresented=ReceiptSeed.frame;
                UE_LOG(LogGP020C,Display,TEXT("J3H_CLIENT_PRESENT frame=%llu group=%llu geometry=%llu detached=%d"),(unsigned long long)ReceiptSeed.frame,(unsigned long long)A->group.id,(unsigned long long)ReceiptSeed.geometryRevision,
                    int32(ReceiptSeed.groups.front().kind==d32::topology::Assembly::DetachedHybridPendulum));
            }
        }
        if(TraversalProtocol==9||TraversalProtocol==10)CaptureCatchCatalogue(*R);
        if(bPreparedPairCommitted&&!bPreparedPairActivated)PumpPreparedAligned(*PC);
        if(R3Offer&&bR3Committed&&!bR3Activated){
            if(FPlatformTime::Seconds()>=R3ClientDeadline)return false;
            PumpR3Aligned(*PC);
        }
        return true;
    }
    bool ObserveFrozenResetAP(UMoverComponent& M,const FSimulationTickParams& Params,const FPWGv3J3ResetResumePoint& Point)const{
        const auto R=CurrentRoster();const auto* C=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
        const auto* Sync=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* Prior=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        if(!Point.Valid()||Point.ResetId!=ResetId||!AttachedOffer||!(*AttachedOffer==Point.Offer)||
           !R||!Replica||!Replica->PresentationReady()||!C||!Sync||!Prior||!Prior->Valid()||
           M.GetOwner()!=LocalPawn.Get()||Params.TimeStep.bIsResimulating||Params.TimeStep.StepMs!=16.||
           Params.TimeStep.ServerFrame<Point.SnapshotOrigin||int64(Point.FirstServerFrame)-Params.TimeStep.ServerFrame<30||
           Prior->ProtocolVersion!=5||!Prior->bAuthorityBundle||Prior->Epoch!=Admission.Epoch||Prior->Frame!=1||
           Prior->NativeOrigin!=Point.SnapshotOrigin||Prior->LocalResyncTicks||Prior->PendingTarget!=0||
           Prior->PendingJump!=0||Prior->bPendingActive)return false;
        const auto Bytes=std::span<const uint8_t>(Prior->J3Topology.GetData(),size_t(Prior->J3Topology.Num()));
        const auto Hash=d32::terrain::j3::payloadHash(Bytes);
        if(!std::equal(Hash.begin(),Hash.end(),Point.Receipt.GetData()))return false;
        const auto Packet=Replica->ProfileContract().decodeNP(Bytes,Prior->ProtocolVersion,
            {Prior->Epoch,Prior->Frame,Prior->Revision,Prior->GeometryRevision,Prior->NativeOrigin,Prior->OwnId,true},*R);
        if(!Packet||Packet->geometry.transaction!=1)return false;
        const auto& Member=Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;
        if(Prior->OwnId!=Member.Capsule)return false;
        const d32::Key Own{uint64_t(Prior->Epoch),uint64_t(Prior->OwnId)};
        const auto Body=std::find_if(Packet->seed.bodies.begin(),Packet->seed.bodies.end(),[&](const auto& B){return B.key==Own;});
        const auto Pos=Sync->GetLocation_WorldSpace(),Vel=Sync->GetVelocity_WorldSpace();
        return Body!=Packet->seed.bodies.end()&&!Pos.ContainsNaN()&&!Vel.ContainsNaN()&&Pos.Equals(C->GetComponentLocation(),.1)&&
            Vector32(Body->pose.p).Equals(Pos,.1)&&Vector32(Body->pose.v).Equals(Vel,.1);
    }
    // Do not open AP on a control RPC. Observe the actual new authority output
    // in native StartState (including legitimate NP reconciliation).
    bool ReleaseResetAP(UMoverComponent& M,const FSimulationTickParams& Params,const FPWGv3J3ResetResumePoint& Point){
        const auto R=CurrentRoster();const auto* C=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
        const auto* Sync=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* Prior=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        if(ResetContinuation.IsSet()||ResetId!=Point.ResetId||!Point.Valid()||!R||!Replica||!Replica->PresentationReady()||
           !AttachedOffer||!(*AttachedOffer==Point.Offer)||M.GetOwner()!=LocalPawn.Get()||!C||!Sync||!Prior||!Prior->Valid()||
           !Prior->bAuthorityBundle||Prior->ProtocolVersion!=5||Prior->Epoch!=Admission.Epoch||Prior->NativeOrigin!=Point.SnapshotOrigin||
           Prior->Frame<2||Prior->LocalResyncTicks||Params.TimeStep.StepMs!=16.||
           int64(Point.FirstServerFrame)+Prior->Frame-1!=Params.TimeStep.ServerFrame)return false;
        const auto& Member=Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;
        if(Prior->OwnId!=Member.Capsule)return false;
        const auto Bytes=std::span<const uint8_t>(Prior->J3Topology.GetData(),size_t(Prior->J3Topology.Num()));
        const auto P=Replica->ProfileContract().decodeNP(Bytes,Prior->ProtocolVersion,
            {Prior->Epoch,Prior->Frame,Prior->Revision,Prior->GeometryRevision,Prior->NativeOrigin,Prior->OwnId,true},*R);
        if(!P||P->geometry.transaction!=1)return false;
        const d32::Key Own{uint64_t(Prior->Epoch),uint64_t(Prior->OwnId)};
        const auto B=std::find_if(P->seed.bodies.begin(),P->seed.bodies.end(),[&](const auto& X){return X.key==Own;});
        const auto Pos=Sync->GetLocation_WorldSpace(),Vel=Sync->GetVelocity_WorldSpace();
        if(B==P->seed.bodies.end()||Pos.ContainsNaN()||Vel.ContainsNaN()||!Pos.Equals(C->GetComponentLocation(),.1)||
           !Vector32(B->pose.p).Equals(Pos,.1)||!Vector32(B->pose.v).Equals(Vel,.1)||!Replica->Authority(Bytes,*R))return false;
        ResetContinuation=Point;ResetId.Invalidate();return true;
    }
    const pwg::traversal::FNativeAstCatchDefinition* CatchDefinition(const d32::topology::Member& Member,
        const d32::terrain::j3::TerrainActionDependency* Offer=nullptr)const{
        if(!Member.action&&!Offer)return nullptr;
        for(const auto& E:TraversalCatalogue)if(E.Attempted&&E.Player==Member.player&&E.Generation==Member.generation)
            return E.Entries.FindByPredicate([&](const auto& X){
                const auto& Y=X.Definition;
                if(Offer)return Y.id==Offer->definition&&Y.revision==Offer->definitionRevision&&
                    Y.asset==Offer->asset&&Y.assetRevision==Offer->assetRevision&&Y.profile==Offer->profile;
                const auto& D=Member.action->definition;
                return Y.id==D.id&&Y.revision==D.revision&&Y.asset==D.asset&&Y.assetRevision==D.assetRevision&&Y.profile==D.profile;
            });
        return nullptr;
    }
    bool PrepareLocalCatch(UMoverComponent& M,const FSimulationTickParams& Params,
        const FPWGv3D32SyncState& Prior,const d32::wire::Packet& Packet,const Roster& Roster,
        d32::Input& In){
        namespace T=pwg::traversal;
        namespace F=pwg::field::traversal32;
        using S=FPWGv3D32SyncState;
        const auto* Restored=Replica->Gameplay(Roster);
        if(!Restored||Restored->frame!=Packet.seed.frame||Restored->frame!=uint64(Prior.Frame))return false;
        // NP10 must not bypass action preparation and fall through to ordinary
        // input when a native action is active. Validate the pinned object
        // inventory against the actual restored seed, not the incoming receipt.
        if(TraversalProtocol==10){
            const auto& Contract=Replica->ProfileContract().objects();
            if(!Contract)return false;
            auto Historical=Packet;Historical.seed=*Restored;
            if(!Contract->descriptor(Historical,Roster,uint64(Admission.Recipient)))return false;
        }
        const auto Member=std::find_if(Restored->members.begin(),Restored->members.end(),[&](const auto& X){
            return X.capsule==In.pawn&&X.player==uint64(Admission.Recipient)&&!X.rig;
        });
        if(Member==Restored->members.end())return false;
        const bool Active=Member->action&&Member->action->ticket.active;
        const auto Successor=Active&&Prior.PendingAstTransition!=S::AstRelease?
            TraversalDependencies->current->canonicalSuccessorStart(Packet.geometry,*Member,uint64(Prior.Frame)+1):std::nullopt;
        const bool Start=bool(Successor)||(!Active&&Prior.PendingAstTransition==S::AstStart);
        if(!Active&&!Start){
            if(Prior.PendingAstTransition!=S::AstNone)return false;
            // Authority has already suppressed the original ground jump
            // while this exact authenticated offer is pending. Replayed
            // speculative input must not reintroduce it. Never suppress
            // an unoffered jump, start/deny frame, or an airborne command.
            if(Replica->Ground(In.pawn,Roster).support.id){
                const auto Pending=TraversalDependencies->current->canonicalPending(Packet.geometry,*Member,uint64(Prior.Frame)+1,
                    T::NativeAstGroundOfferLeadTicks,T::NativeAstDeferredGroundAsset);
                if(Pending&&CatchDefinition(*Member,&*Pending)&&(In.jump>0||T::NativeAstVaultAsset(Pending->asset)||T::NativeAstVault5Asset(Pending->asset))){
                    UE_LOG(LogGP020C,Display,TEXT("GP040_AST_AP_DEFER_JUMP player=%llu frame=%d sequence=%llu jump=%.3f resim=%d"),
                        (unsigned long long)Member->player,Prior.Frame+1,(unsigned long long)Pending->sequence,In.jump,int32(Params.TimeStep.bIsResimulating));
                    In.jump=0;
                    if(T::NativeAstStationaryVaultAsset(Pending->asset)||T::NativeAstVault5Asset(Pending->asset)){In.targetX=0;In.active=false;}
                }
            }
            return true;
        }
        if((TraversalProtocol!=9&&TraversalProtocol!=10)||(Active&&((!Successor&&Prior.PendingAstTransition<S::AstContinue)||Member->action->suspended))||
           Restored->members.size()!=2||(TraversalProtocol==9&&Restored->bodies.size()!=2)||!Restored->groups.empty()||
           !Restored->joints.empty())return false;
        const auto* Old=Active?&*Member->action:nullptr;
        const uint64 Tick=Restored->frame,Next=Tick+1;
        const auto Closure=Replica->TraversalClosure();
        const auto Bound=Replica->Bound();
        if(!Closure||!Bound||Closure->bound()!=Bound||Closure->stamp()!=Packet.geometry||!Closure->matches(Packet))return false;
        const auto Offer=Successor?Successor:Start?TraversalDependencies->current->canonicalStart(Packet.geometry,*Member,Next):
            TraversalDependencies->current->canonicalTerrain(Packet.geometry,*Member,Tick,d32::wire::actionStamp(*Old));
        const auto* Def=Offer?CatchDefinition(*Member,&*Offer):nullptr;
        const bool StaticVault=Offer&&Def&&TraversalProtocol==10&&!Offer->nativeFront&&d32::terrain::j3::vaultRunAsset(Offer->asset)&&Def->VaultRun;
        if(!Offer||!Def||(!StaticVault&&bool(Offer->nativeFront)!=(TraversalProtocol==10))||
           (Offer->nativeFront?Offer->nativeFront->activation!=Bound->id:(!Offer->targets[0]||Offer->targets[0]->activation!=Bound->id))||
           (Old&&(Offer->scope!=Old->ticket.plan.scope||(!Successor&&Offer->sequence!=Old->ticket.plan.sequence))))return false;
        if(Start&&(bool(Replica->Ground(In.pawn,Roster).support.id)!=T::NativeAstGroundStartAsset(Offer->asset)))return false;
        // A terminal command is explicit, never inferred from ordinary
        // motion fields or a future Blueprint state. Local release is
        // speculative only; authoritative state still owns acceptance.
        if(Prior.PendingAstTransition==S::AstRelease){
            auto Frame=d32::abortTraversal(*Old,Next);
            if(!d32::validAcceptedTraversal(Frame,In.pawn,Next))return false;
            In={In.pawn,0,0,false,Frame};
            return true;
        }
        if(Next>=Offer->expires)return false;
        const auto Body=std::find_if(Restored->bodies.begin(),Restored->bodies.end(),[&](const auto& X){return X.key==In.pawn;});
        const auto Peer=std::find_if(Restored->members.begin(),Restored->members.end(),[&](const auto& X){return X.capsule!=In.pawn&&!X.rig;});
        if(Peer==Restored->members.end())return false;
        const auto Other=std::find_if(Restored->bodies.begin(),Restored->bodies.end(),[&](const auto& X){return X.key==Peer->capsule;});
        if(Body==Restored->bodies.end()||Other==Restored->bodies.end()||Body->shape!=d32::topology::Shape::Capsule||
           Other->shape!=d32::topology::Shape::Capsule||!Replica->SupportBinding(Other->key,Roster))return false;
        const auto Pose=Body->pose;
        const T::Vec2 Center{Pose.p.x,Pose.p.z};
        const T::CapsuleProfile Capsule{Def->Definition.profile,Def->RadiusCm,Def->HalfHeightCm,.01};
        const T::FeatureCoverage Coverage=CatchCoverage32(*Def,Center);
        const auto Materials=[](const pwg::field::Material& X){return X.solid?uint64(X.traversal):0;};
        const bool WorldMetrics=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040WorldMetrics"));
        const bool FieldPerf=WorldMetrics||(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FieldPerf"))&&(Start||Next%15==0));
        static const bool VaultDetailEnabled=(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FieldPerf"))||
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040WorldMetrics")))&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"));
        const bool VaultDetail=(Def->Vault11||Def->VaultRun||Def->Vault5)&&VaultDetailEnabled&&(WorldMetrics||Start||Next%15==0||(Old&&Old->clip.position>=1.55));
        // CP158: the admitted restored seed is immutable during this synchronous
        // preparation. Validate native identity for each key once, never across ticks.
        const double VaultBatchBegin=VaultDetail?FPlatformTime::Seconds():0.;
        const bool NativeDetail=Offer->nativeFront&&FieldPerf;
        const double NativeBegin=NativeDetail?FPlatformTime::Seconds():0.;
        const auto VaultKeys=(Offer->nativeFront||StaticVault)?Replica->NativeObjectBindings(*Restored,Packet.geometry,Roster):
            (Def->Vault11||Def->VaultRun||Def->Vault5)?Replica->TerrainPairBindings(*Restored,Packet.geometry,Roster):std::nullopt;
        const double NativeBatchMs=NativeDetail?(FPlatformTime::Seconds()-NativeBegin)*1000.:0.;
        const double VaultBatchMs=VaultDetail?(FPlatformTime::Seconds()-VaultBatchBegin)*1000.:0.;
        if((Offer->nativeFront||Def->Vault11||Def->VaultRun||Def->Vault5)&&!VaultKeys)return false;
        uint32 VaultBindings=0;double VaultBindingMs=0.;
        auto Binding=[&](d32::Key K){
            const double Begin=VaultDetail?FPlatformTime::Seconds():0.;
            const bool Valid=VaultKeys?std::find(VaultKeys->begin(),VaultKeys->end(),K)!=VaultKeys->end():Replica->SupportBinding(K,Roster);
            if(VaultDetail){++VaultBindings;VaultBindingMs+=(FPlatformTime::Seconds()-Begin)*1000.;}
            return Valid;
        };
        const double FieldStart=(FieldPerf||VaultDetail)?FPlatformTime::Seconds():0.;
        const auto Current=F::seedField({Bound,F::stampOf(Bound),Tick},Bound,*Restored,In.pawn,Offer->scope,Capsule,Coverage,Materials,Binding);
        const double NativeFieldEnd=WorldMetrics&&Offer->nativeFront?FPlatformTime::Seconds():0.;
        // The restored seed is local solver history after the existing NP align.
        // Never reconstruct the admitted contract from the seed's own suffix.
        std::vector<d32::topology::NativeObjectOwnerRecord> Records;
        if(const auto& Admitted=Replica->ProfileContract().objects()){
            Records.reserve(Admitted->objects.size());
            for(const auto& Entry:Admitted->objects)Records.push_back(Entry.owner);
        }
        if(Records!=Restored->objectOwners)return false;
        if(Offer->nativeFront){
            const auto& Contract=Replica->ProfileContract().objects();auto* Scratch=M.GetSimBlackboard_Mutable();
            if(!Contract||!Scratch||Successor)return false;
            const d32::wire::Packet Historical{Packet.geometry,*Restored,{}};
            const double NativePrepareBegin=WorldMetrics?FPlatformTime::Seconds():0.;
            const auto Frame=PrepareNativeFront32(*Offer,*Def,*Closure,*Contract,Historical,Roster,uint64(Admission.Recipient),In.pawn,Current,Coverage,Old,Params,*Scratch,Binding,Replica->Ground(In.pawn,Roster));
            const double NativeEnd=NativeDetail?FPlatformTime::Seconds():0.;
            const double NativeTotalMs=NativeDetail?(NativeEnd-NativeBegin)*1000.:0.;
            if(NativeDetail){
                // Diagnostic only: a prepared terminal release is NOT an
                // active grip. Bind the witness to the exact admitted owner,
                // action and new revision; actual commit is observed separately.
                const bool Grip=Frame&&Frame->drive&&Frame->drive->command.mode==T::DriveMode::Grip;
                UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_AP_PREPARE player=%llu tick=%llu keys=%u batch_ms=%.3f total_ms=%.3f accepted=%d replay=%d sequence=%llu generation=%llu tx=%llu body=%llu active=%d phase=%d held=%u grip=%d expires=%llu"),
                    (unsigned long long)Member->player,(unsigned long long)Next,unsigned(VaultKeys->size()),NativeBatchMs,
                    NativeTotalMs,int32(bool(Frame)),int32(Params.TimeStep.bIsResimulating),
                    (unsigned long long)Offer->sequence,(unsigned long long)Member->generation,
                    (unsigned long long)Bound->id.content.nextTx,(unsigned long long)Offer->nativeFront->body.id,
                    int32(Frame&&Frame->state.ticket.active&&!Frame->state.suspended),
                    Frame?int32(Frame->state.ticket.phase):INDEX_NONE,Frame?unsigned(Frame->state.ticket.held):0u,
                    int32(Grip),(unsigned long long)Offer->expires);
            }
            if(WorldMetrics){
                UE_LOG(LogGP020C,Display,TEXT("GP040_WORLD_ACTION_COST role=autonomous player=%llu tick=%llu sequence=%llu asset=%u resim=%d runs=%llu ready=%d ms=%.6f"),
                    (unsigned long long)Member->player,(unsigned long long)Next,(unsigned long long)Offer->sequence,unsigned(Offer->asset),int32(Params.TimeStep.bIsResimulating),
                    (unsigned long long)Bound->source->totalRuns,int32(bool(Frame)),NativeTotalMs);
                UE_LOG(LogGP020C,Display,TEXT("GP040_NATIVE_OWNER_COST role=autonomous player=%llu tick=%llu tx=%llu sequence=%llu profile=%llu body=%llu asset=%u side=%u resim=%d runs=%llu ready=%d phase=%d held=%u batch_ms=%.6f field_ms=%.6f prepare_ms=%.6f field_prepare_ms=%.6f"),
                    (unsigned long long)Member->player,(unsigned long long)Next,(unsigned long long)Bound->id.content.nextTx,
                    (unsigned long long)Offer->sequence,(unsigned long long)Def->Definition.profile,(unsigned long long)Offer->nativeFront->body.id,unsigned(Offer->asset),
                    unsigned(Bound->finalRoot->config().side),int32(Params.TimeStep.bIsResimulating),(unsigned long long)Bound->source->totalRuns,
                    int32(bool(Frame)),Frame?int32(Frame->state.ticket.phase):INDEX_NONE,Frame?unsigned(Frame->state.ticket.held):0u,
                    NativeBatchMs,(NativeFieldEnd-FieldStart)*1000.,(NativeEnd-NativePrepareBegin)*1000.,(NativeFieldEnd-FieldStart+NativeEnd-NativePrepareBegin)*1000.);
            }
            if(!Frame)return false;
            In={In.pawn,0,0,false,*Frame};return true;
        }
        if(Def->VerticalStart||Def->VerticalSuccess){
            if((Def->VerticalStart&&Successor)||!Current.field||(Def->VerticalSuccess&&!Old))return false;
            const auto Ground=Replica->Ground(In.pawn,Roster);
            const auto Inventory=NativeCatchObstacles32(Current,*Restored,In.pawn,Coverage,Records,Binding);
            auto* Scratch=M.GetSimBlackboard_Mutable();
            if(!Inventory||!Scratch)return false;
            const auto P=Def->VerticalSuccess?d32::verticalowner::prepareSuccess(*Def,*Offer,Current,*Inventory,*Restored,In.pawn,Ground,Capsule,
                *Old,Successor?CatchDefinition(*Member):nullptr,Params,*Scratch,Binding):d32::verticalowner::prepare(*Def,*Offer,Current,*Inventory,*Restored,In.pawn,Ground,Capsule,
                Old,Params,*Scratch,Binding);
            if(!P||Replica->Bound()!=Bound)return false;
            d32::AcceptedTraversalFrame Frame{P->step.next,{}};
            if(P->step.status==T::ActionStatus::Ready){
                const auto Local=Replica->TerrainLocalAnchor(P->wall,{float(P->anchor.x),float(P->anchor.z)},Tick,Packet.geometry,Roster);
                if(!Local)return false;
                Frame.drive=d32::NativeTraversalDrive{P->step.drive.command,P->wall,*Local};
            }
            if(!d32::validAcceptedTraversal(Frame,In.pawn,Next))return false;
            In={In.pawn,0,0,false,Frame};return true;
        }
        if(Def->Vault11||Def->VaultRun||Def->Vault5){
            const double FieldEnd=VaultDetail?FPlatformTime::Seconds():0.;
            double GroundMs=0.,StepMs=0.,AnchorMs=0.;
            auto Detail=[&](const TCHAR* Stage,bool Ok){
                if(VaultDetail)UE_LOG(LogGP020C,Display,TEXT("GP040_VAULT11_AP_DETAIL player=%llu tick=%llu sequence=%llu resim=%d start=%d stage=%s ok=%d field_ms=%.6f ground_ms=%.6f step_ms=%.6f anchor_ms=%.6f binding_count=%u binding_ms=%.6f runs=%llu batch_ms=%.6f batch_keys=%llu"),
                    (unsigned long long)Member->player,(unsigned long long)Next,(unsigned long long)Offer->sequence,
                    int32(Params.TimeStep.bIsResimulating),int32(Start),Stage,int32(Ok),
                    (FieldEnd-FieldStart)*1000.,GroundMs,StepMs,AnchorMs,VaultBindings,VaultBindingMs,
                    (unsigned long long)Bound->source->totalRuns,VaultBatchMs,(unsigned long long)VaultKeys->size());
            };
            if(Successor||!Current.field){Detail(TEXT("field"),false);return false;}
            const auto Ground=Replica->Ground(In.pawn,Roster);
            const double GroundEnd=VaultDetail?FPlatformTime::Seconds():0.;
            if(VaultDetail)GroundMs=(GroundEnd-FieldEnd)*1000.;
            const d32::vaultowner::VaultInventoryAdmission VaultAdmission=StaticVault?
                d32::vaultowner::VaultInventoryAdmission{Replica->ProfileContract().objects().get(),&Roster}:d32::vaultowner::VaultInventoryAdmission{};
            const auto P=Def->Vault5?RegisteredVault5Step32(*Def->Vault5,*Offer,*Closure,Current,*Restored,In.pawn,Ground,Capsule,Coverage,Old,Binding):
                Def->VaultRun?d32::vaultowner::StepRun(*Def->VaultRun,*Offer,*Closure,Current,*Restored,In.pawn,
                Ground,Capsule,Coverage,Old,Binding,VaultAdmission):d32::vaultowner::StepVault(*Def->Vault11,*Offer,*Closure,Current,*Restored,In.pawn,
                Ground,Capsule,Coverage,Old,Binding);
            if(VaultDetail)StepMs=(FPlatformTime::Seconds()-GroundEnd)*1000.;
            if(!P||Replica->Bound()!=Bound){Detail(TEXT("step"),false);return false;}
            d32::AcceptedTraversalFrame Frame{P->step.next,{}};
            if(P->step.status==T::ActionStatus::Ready){
                const double AnchorBegin=VaultDetail?FPlatformTime::Seconds():0.;
                const auto Local=Replica->TerrainLocalAnchor(P->floor,{float(P->floorPoint.x),float(P->floorPoint.z)},Tick,Packet.geometry,Roster);
                if(VaultDetail)AnchorMs=(FPlatformTime::Seconds()-AnchorBegin)*1000.;
                if(!Local){Detail(TEXT("anchor"),false);return false;}
                Frame.drive=d32::NativeTraversalDrive{P->step.drive.command,P->floor,*Local};
            }
            if(!d32::validAcceptedTraversal(Frame,In.pawn,Next)){Detail(TEXT("frame"),false);return false;}
            Detail(TEXT("prepared"),true);
            In={In.pawn,0,0,false,Frame};return true;
        }
        const auto Support=Current.field?F::seedFieldSupport(*Current.field,*Offer->targets[0],*Restored,Binding):std::nullopt;
        if(!Current.field||!Support)return false;
        const T::View View{Offer->scope,Next,Def->Definition.profile,Bound->id.content.job,true};
        const double FieldCurrent=FieldPerf?FPlatformTime::Seconds():0.;
        auto Field=Current.field->nextSameLease(Bound,Bound,Next);
        if(!Field||Replica->Bound()!=Bound)return false;
        if(FieldPerf)UE_LOG(LogGP020C,Display,TEXT("GP040_MOTOR_FIELD_PERF role=autonomous player=%llu tick=%llu resim=%d runs=%llu current_ms=%.6f next_ms=%.6f"),
            (unsigned long long)Member->player,(unsigned long long)Next,int32(Params.TimeStep.bIsResimulating),
            (unsigned long long)Bound->source->totalRuns,(FieldCurrent-FieldStart)*1000.,(FPlatformTime::Seconds()-FieldCurrent)*1000.);
        const auto Ref=Field->localRef(*Offer->targets[0]);
        const auto Evidence=Field->resolve(*Offer->targets[0]);
        if(!Ref||Evidence.status!=T::Availability::Valid||(Old&&!(Successor&&T::NativeAstLedgeHopAsset(Offer->asset))&&!d32::sameRef(*Ref,Old->ticket.plan.targets[0])))return false;
        const auto& Anchor=Evidence.anchor;
        const bool HangUp=T::NativeAstHangUpAsset(Offer->asset);
        const bool Hop=T::NativeAstLedgeHopAsset(Offer->asset);
        const bool Drop=T::NativeAstLowerDropAsset(Offer->asset);
        const auto DropRoute=Drop&&Start?LowerDropTarget32(*Current.field,*Offer->targets[0],Capsule,*Def,Pose,Replica->Ground(In.pawn,Roster),*Support):std::nullopt;
        if(Drop&&Start&&!DropRoute)return false;
        const auto SourceRole=unsigned(T::Role::Support);
        const auto SourceRef=Hop&&Offer->targets[SourceRole]?Field->localRef(*Offer->targets[SourceRole]):std::nullopt;
        if(Hop&&(!SourceRef||!Offer->targets[SourceRole]||Offer->targets[SourceRole]->activation!=Bound->id||
            (Start&&(!Successor||!Old||!d32::sameRef(*SourceRef,Old->ticket.plan.targets[0])))||
            ((Start||Old->ticket.phase==T::Phase::Approach)&&!F::seedFieldSupport(*Current.field,*Offer->targets[SourceRole],*Restored,Binding))))return false;
        const bool BackHop=T::NativeAstBackHopAsset(Offer->asset);
        if(Hop&&Start&&!(BackHop?BackHopTarget32(*Current.field,*Offer->targets[SourceRole],*Offer->targets[0],Capsule,*Def,Center):
            (VerticalHopTarget32(*Current.field,*Offer->targets[SourceRole],*Offer->targets[0],Capsule,Def->OutwardSide,Center,Def->Candidate.ClimbStyle,T::nativeDownHopAsset(Offer->asset))||(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040FarHop"))&&VerticalHopTarget32(*Current.field,*Offer->targets[SourceRole],*Offer->targets[0],Capsule,Def->OutwardSide,Center,Def->Candidate.ClimbStyle,T::nativeDownHopAsset(Offer->asset),true)))))return false;
        const T::Vec2 Hang{Anchor.x+Def->Definition.gripOffsets[1].x,Anchor.z+Def->Definition.gripOffsets[1].z};
        const auto Landing=HangUp?HangUpLanding32(*Field,*Offer->targets[0],Capsule,*Def,Center):std::optional<T::Vec2>{};
        if(HangUp&&!Landing)return false;
        if(Start){
            const double InventoryStart=FPlatformTime::Seconds();
            const auto Obstacles=NativeCatchObstacles32(Current,*Restored,In.pawn,Coverage,Records,Binding);
            if(!Params.TimeStep.bIsResimulating)
                UE_LOG(LogGP020C,Display,TEXT("GP040_CATCH_OBSTACLE_FRAME player=%llu tick=%llu role=autonomous valid=%d bodies=%d ms=%.3f"),
                    (unsigned long long)Member->player,(unsigned long long)Tick,int32(bool(Obstacles)),
                    Obstacles?int32(Obstacles->obstacles.size()):0,(FPlatformTime::Seconds()-InventoryStart)*1000.);
            const auto Destination=HangUp?*Landing:Hang;
            if(!Obstacles||Obstacles->sweep(Capsule,Destination,Destination,{},0.,true)!=T::Availability::Valid)return false;
        }
        auto ClearBetween=[&](T::Vec2 From,T::Vec2 Destination){
            const auto Result=T::sweepCapsulePath(View,Capsule,{{From,0},{Destination,0}},Field->geometry(),1);
            if(Result.evidence.status!=T::Availability::Valid)return false;
            const auto P=Other->pose.p;
            const double Stem=Body->half.z-Body->half.x+Other->half.z-Other->half.x;
return T::detail::segmentDistance(From,Destination,{P.x,P.z-Stem},{P.x,P.z+Stem})>=Body->half.x+Other->half.x;
        };
        auto Clear=[&](T::Vec2 Destination){return ClearBetween(Center,Destination);};
        T::IndexedProvider Provider(Field->geometry().features(),[&](const T::Plan&,T::Phase,uint8_t,
                const std::array<T::Anchor,T::RoleCount>&,const T::View&){
            return T::Clearance{Clear((HangUp||Hop||Drop)?Center:Hang)?T::Availability::Valid:T::Availability::Removed,View.tick,View.receipt};
        });
        auto* Asset=Def->Candidate.Montage.Get();auto* Blackboard=M.GetSimBlackboard_Mutable();
        if(!Asset||!Blackboard)return false;
        T::ActionStep Step;
        if(Start){
            if(!HangUp&&!Drop&&!BackHop&&std::hypot(Center.x-Hang.x,Center.z-Hang.z)>120)return false;
            T::Plan Plan;Plan.scope=Offer->scope;Plan.sequence=Offer->sequence;Plan.startTick=Offer->start;
            Plan.expiresTick=Offer->expires;Plan.profile=Offer->profile;
            Plan.targets[0]=*Ref;Plan.required=Def->Required;Plan.grips=Def->Grips;
            if(Hop){Plan.targets[SourceRole]=*SourceRef;Plan.predecessor=Offer->predecessor;}
            T::FNativeAstAirSelection Selection;T::ClipSample Clip;
            if((Successor&&!(Hop?d32::permitsBracedHopSuccessor(*Old,Plan,Def->Definition,Next):d32::permitsHangUpSuccessor(*Old,Plan,Def->Definition,Next)))||
               !CatchStartSelection32(*Offer,*Def,Selection)||
               !T::MakeAcceptedAstAirClip(Selection,Def->Definition,Asset,Plan,View,Clip))return false;
            Step=T::beginAction(Plan,Def->Definition,Clip,View,Provider);
            if(WorldMetrics&&HangUp&&Successor&&Old&&Landing){
                const double GraphStart=FPlatformTime::Seconds();
                const auto Route=T::witnessLocalClimb(*Current.field,Capsule,*Offer->targets[0],Center,*Landing,
                    {Coverage.min,Coverage.max},Offer->asset,Offer->sequence,Old->ticket.plan.sequence,[&](){
                        return HangUpRootWitness32(Step,*Def,Pose,View,Params,Asset,*Blackboard,{Anchor.x,Anchor.z},*Landing,Field->geometry(),ClearBetween);
                    });
                UE_LOG(LogGP020C,Display,TEXT("GP040_CLIMB_GRAPH role=autonomous player=%llu tick=%llu sequence=%llu asset=%u valid=%d deps=%u resim=%d query_ms=%.6f"),
                    (unsigned long long)Member->player,(unsigned long long)Next,(unsigned long long)Offer->sequence,unsigned(Offer->asset),
                    int32(bool(Route)),Route?unsigned(Route->edge.dependencies.size()):0u,int32(Params.TimeStep.bIsResimulating),(FPlatformTime::Seconds()-GraphStart)*1000.);
            }
            if(Hop){
                const auto Route=T::witnessLocalHop(*Current.field,Capsule,*Offer->targets[SourceRole],*Offer->targets[0],
                    Center,Hang,{Coverage.min,Coverage.max},Offer->asset,Offer->sequence,Offer->predecessor,[&](){
                        return HopRootWitness32(Step,*Def,Pose,View,Params,Asset,*Blackboard,Hang,ClearBetween);
                    });
                if(!Route.ownerAccepted)return false;
                if(WorldMetrics)UE_LOG(LogGP020C,Display,TEXT("GP040_HOP_GRAPH role=autonomous player=%llu tick=%llu sequence=%llu asset=%u valid=%d deps=%u resim=%d"),
                    (unsigned long long)Member->player,(unsigned long long)Next,(unsigned long long)Offer->sequence,unsigned(Offer->asset),
                    int32(bool(Route.graph)),Route.graph?unsigned(Route.graph->edge.dependencies.size()):0u,int32(Params.TimeStep.bIsResimulating));
            }
            if(Drop&&(!DropRoute||DropRoute->revalidate(*Current.field,[&](const T::LedgeCapability&,const T::StandSample&,const T::LedgeTarget& Edge,const T::BoundFieldTraversal&){
                return d32::catchmotor::LowerDropRootWitness32(Step,*Def,Pose,View,Params,Asset,*Blackboard,{Edge.anchor.x,Edge.anchor.z},Field->geometry(),ClearBetween)?T::Availability::Valid:T::Availability::Removed;
            })!=T::Availability::Valid))return false;
        }else Step=HangUp?ContinueHangUp32(*Old,*Def,Pose,View,Provider,Params,Asset,*Blackboard,{Anchor.x,Anchor.z},*Landing,
            Replica->Ground(In.pawn,Roster),*Support):Drop?d32::catchmotor::ContinueLowerDrop32(*Old,*Def,Pose,{Anchor.x,Anchor.z},View,Provider,Field->geometry(),Params,Asset,*Blackboard):ContinueCatch32(*Old,*Def,Pose,Hang,View,Provider,Params,Asset,*Blackboard);
        if(HangUp&&Step.status==T::ActionStatus::Ended&&Step.decision.outcome==T::Outcome::Complete){
            d32::AcceptedTraversalFrame Frame{Step.next,{}};
            if(!d32::validAcceptedTraversal(Frame,In.pawn,Next))return false;
            In={In.pawn,0,0,false,Frame};return true;
        }
        if(Step.status!=T::ActionStatus::Ready||Step.recover||Step.drive.status!=T::DriveStatus::Ready||
           !ConstrainGroundCatchStep32(Step.drive.command,*Def,View,Capsule,*Field,Center,Hang,{Anchor.x,Anchor.z},false)||
           !Clear(CatchStepDestination32(Step.drive.command,Hang,Center)))return false;
        const auto Local=Replica->TerrainLocalAnchor(*Support,{float(Anchor.x),float(Anchor.z)},Tick,Packet.geometry,Roster);
        if(!Local)return false;
        d32::AcceptedTraversalFrame Frame{Step.next,d32::NativeTraversalDrive{Step.drive.command,*Support,*Local}};
        if(!d32::validAcceptedTraversal(Frame,In.pawn,Next))return false;
        if(WorldMetrics&&Start&&!Successor&&(T::NativeAstGroundCatchAsset(Offer->asset)||Offer->asset==94||Offer->asset==95)){
            const double GraphStart=FPlatformTime::Seconds();
            std::optional<T::StandSample> Stand;
            if(T::NativeAstGroundCatchAsset(Offer->asset)){
                const auto Ground=Replica->Ground(In.pawn,Roster);
                const auto ExactGround=F::clientView({Bound,F::stampOf(Bound),Tick},Bound,*Restored,Ground,In.pawn,
                    {Capsule.radiusCm,Capsule.halfHeightCm},Binding);
                if(ExactGround.localSupport==Ground.support)Stand=ApproachStandSample32(*Current.field,ExactGround,Center);
            }
            const auto Route=T::witnessLocalApproach(*Current.field,Capsule,Stand,*Offer->targets[0],Center,Hang,
                {Coverage.min,Coverage.max},Def->Definition,Offer->sequence,[&](){
                    return d32::catchmotor::CatchRootWitness32(Step,*Def,Pose,View,Params,Asset,*Blackboard,{Anchor.x,Anchor.z},Hang,Field->geometry(),ClearBetween);
                });
            UE_LOG(LogGP020C,Display,TEXT("GP040_APPROACH_GRAPH role=autonomous player=%llu tick=%llu sequence=%llu asset=%u valid=%d deps=%u resim=%d query_ms=%.6f"),
                (unsigned long long)Member->player,(unsigned long long)Next,(unsigned long long)Offer->sequence,unsigned(Offer->asset),int32(bool(Route)),
                Route?unsigned(Route->edge.dependencies.size()):0u,int32(Params.TimeStep.bIsResimulating),(FPlatformTime::Seconds()-GraphStart)*1000.);
        }
        In={In.pawn,0,0,false,Frame};
        return true;
    }
    // Real Mover autonomous prediction callback. A reliable barrier alone
    // cannot enter this path; native StartState must match the canonical
    // receipt and actual capsule. No second solver or ordinary input.
    Result PredictJ2(UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,
            const FPWGv3D32SyncState& Prior,A::FResolvedTick& R,FPWGv3D32SyncState& Seed){
        // CP64: bounded per-client diagnostic only; all native gates unchanged.
        const auto Trace=[&](uint32 Bit,const TCHAR* Why,Result Out){
            if(!(J2PredictTraceMask&Bit)){
                J2PredictTraceMask|=Bit;
                UE_LOG(LogGP020C,Display,TEXT("GP050_J2_AP_PREDICT reason=%s frame=%d origin=%d native=%d auth=%d resim=%d held=%d own=%d rev=%d presented=%d barrier=%d finished=%d"),
                    Why,Prior.Frame,Prior.NativeOrigin,Params.TimeStep.ServerFrame,int32(Prior.bAuthorityBundle),
                    int32(Params.TimeStep.bIsResimulating),int32(Prior.LocalResyncTicks),Prior.OwnId,Prior.Revision,
                    int32(J2Pin&&Replica&&Replica->J2Presented(*J2Pin)),int32(Replica&&bool(Replica->J2BarrierWitness())),
                    int32(Replica&&Replica->J2LocalFinished()));
            }
            return Out;
        };
        const auto Roster=CurrentRoster();auto* P=LocalPawn.Get();
        auto* C=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
        const auto* Sync=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        if(!J2Pin||!J2Offer||!Roster||!Replica||!P||!C||!Sync||M.GetOwner()!=P||
           P->GetLocalRole()!=ROLE_AutonomousProxy||!P->IsLocallyControlled()||
           Prior.ProtocolVersion!=9||Prior.Epoch!=Admission.Epoch||Params.TimeStep.StepMs!=16.)return Trace(1u,TEXT("identity"),Result::Rejected);
        if(Prior.LocalResyncTicks)return Trace(2u,TEXT("held"),Result::AwaitAuthority);
        if(int64(Prior.NativeOrigin)+Prior.Frame!=Params.TimeStep.ServerFrame)return Trace(4u,TEXT("clock"),Result::AwaitAuthority);
        if(Prior.bPendingActive||Prior.PendingTarget!=0||Prior.PendingJump!=0||
           Prior.PendingAstTransition!=FPWGv3D32SyncState::AstNone)return Trace(16u,TEXT("pending_input"),Result::AwaitAuthority);
        // Replay can consume the actual preceding committed output before
        // the liaison's pending slot has advanced. The next NP StartState
        // is independently matched against that exact output and pawn pose.
        if(!bJ2ReleaseObserved&&!Replica->J2LocalFinished()&&J2Readback&&J2Readback->MoverCommitted){
            if(!Params.TimeStep.bIsResimulating||J2Readback->ReplayCandidate)
                (void)TryFinishJ2LocalReadback(M,&Params.StartState.SyncState);
        }
        if(Params.TimeStep.bIsResimulating&&!bJ2ReleaseObserved&&!Replica->J2LocalFinished()){
            if(!Prior.bAuthorityBundle||!Replica->J2Presented(*J2Pin))
                return Trace(8u,TEXT("resim_not_presented_authority"),Result::AwaitAuthority);
            (void)Trace(16384u,TEXT("resim_presented_authority"),Result::Solved);
        }
        if(!Replica->Healthy())return Result::Rejected;
        const auto Bytes=std::span<const uint8_t>(Prior.J3Topology.GetData(),size_t(Prior.J3Topology.Num()));
        const d32::terrain::j3::NPStamp Stamp{Prior.Epoch,Prior.Frame,Prior.Revision,Prior.GeometryRevision,Prior.NativeOrigin,Prior.OwnId,Prior.bAuthorityBundle};
        const auto Packet=Replica->ProfileContract().decodeNP(Bytes,Prior.ProtocolVersion,Stamp,*Roster);
        if(!Packet)return Trace(32u,TEXT("decode"),Result::AwaitAuthority);
        const auto& Member=Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;
        const d32::Key Own{uint64_t(Prior.Epoch),uint64_t(Prior.OwnId)};
        if(Own.id!=uint64_t(Member.Capsule))return Trace(64u,TEXT("capsule"),Result::Rejected);
        const auto Pos=Sync->GetLocation_WorldSpace(),Vel=Sync->GetVelocity_WorldSpace();
        const auto Body=std::find_if(Packet->seed.bodies.begin(),Packet->seed.bodies.end(),[&](const auto& B){return B.key==Own;});
        const auto Mbr=std::find_if(Packet->seed.members.begin(),Packet->seed.members.end(),[&](const auto& B){return B.capsule==Own&&B.player==uint64_t(Member.Player)&&B.generation==uint64_t(Member.Generation);});
        if(Pos.ContainsNaN()||Vel.ContainsNaN()||FMath::Abs(Pos.Y)>.1||!Pos.Equals(C->GetComponentLocation(),.1))
            return Trace(128u,TEXT("native_pose"),Result::AwaitAuthority);
        if(Body==Packet->seed.bodies.end()||Mbr==Packet->seed.members.end())
            return Trace(256u,TEXT("roster_body"),Result::AwaitAuthority);
        if(!Vector32(Body->pose.p).Equals(Pos,.1)||!Vector32(Body->pose.v).Equals(Vel,.1))
            return Trace(512u,TEXT("packet_pose"),Result::AwaitAuthority);
        if(Mbr->action||Mbr->last!=d32::Input{Own,0,0,false})
            return Trace(1024u,TEXT("neutral_ledger"),Result::AwaitAuthority);
        // A release RPC is not native evidence. The real server packet
        // must independently contain the new actual consumed command
        // ledger entry from after the existing Coordinator activation.
        if(!bJ2ReleaseObserved&&J2Release&&Prior.bAuthorityBundle&&
           Prior.Frame>=J2Release->ReleaseFrame&&Mbr->lastCommand>=uint64_t(J2Release->ReleaseFrame)){
            if(!Replica->ReleaseJ2Product(*J2Pin,Bytes,*Roster,[&](const auto& B,uint64_t Aligned,std::span<const uint8_t> Actual){
                return Prior.Frame>int32(Aligned)&&uint64_t(Prior.Frame)>=B.domainTick&&
                    Prior.Revision==int32(B.rosterRevision)&&Packet->geometry.transaction==B.ready.head.tx&&
                    Actual.data()==Bytes.data()&&Actual.size()==Bytes.size()&&
                    J2Release->Receipt.Offer==PreparedDigestTag32(J2Release->Receipt.Offer.Serial,int32(B.domainTick),B.nativeDigest);
            }))return Result::AwaitAuthority;
            bJ2ReleaseObserved=true;
        }
        std::optional<d32::terrain::j3::ClientReplica::ProductNeutralOutput> Next;
        if(bJ2ReleaseObserved){
            if(!Replica->Align(Bytes,*Roster,Prior.bAuthorityBundle)||!Replica->Advance(d32::Input{Own,0,0,false},*Roster))return Result::AwaitAuthority;
            const auto* S=Replica->Gameplay(*Roster);if(!S)return Result::Rejected;
            Next.emplace(d32::terrain::j3::ClientReplica::ProductNeutralOutput{*S,Replica->Ground(Own,*Roster)});
        }else{
            if(!Replica->J2LocalFinished()&&(!Prior.bAuthorityBundle||Mbr->lastCommand))return Trace(2048u,TEXT("first_authority_or_ledger"),Result::AwaitAuthority);
            Next=Replica->J2NeutralStep(*J2Pin,Bytes,*Roster,Prior.bAuthorityBundle);
        }
        if(!Next||Next->seed.frame!=uint64_t(Prior.Frame)+1)return Trace(4096u,TEXT("neutral_step"),Result::AwaitAuthority);
        const auto& S=Next->seed;const auto& G=Next->ground;
        const auto Out=std::find_if(S.bodies.begin(),S.bodies.end(),[&](const auto& B){return B.key==Own;});
        if(Out==S.bodies.end())return Result::Rejected;
        const auto Pose=Out->pose;
        R.Start=A::ToPlane(Pos);R.Move.valid=true;R.Move.center={Pose.p.x,Pose.p.z};R.Move.velocity={Pose.v.x,Pose.v.z};R.Move.displacement=R.Move.center-R.Start;
        if(G.support.id&&G.nz>=MinGroundNormal){R.Move.ground.hit=true;R.Move.ground.key={G.support.id,uint32_t(S.revision)};R.Move.ground.normal={G.nx,G.nz};R.Move.ground.point={G.point.x,G.point.z};R.Move.ground.bodyVelocity={G.pointVelocity.x,G.pointVelocity.z};}
        R.AngularVelocity=FVector::ZeroVector;R.TargetRotation=Sync->GetOrientation_WorldSpace().Quaternion();
        R.Substeps=4;R.Revision=int32(S.revision);R.bReady=true;
        const auto Encoded=Replica->ProfileContract().prediction(*Packet,S,*Roster);if(!Encoded)return Result::Rejected;
        Seed=Prior;Seed.Frame=int32(S.frame);Seed.bAuthorityBundle=false;Seed.LocalResyncTicks=0;Seed.bColdReseed=false;
        Seed.J3LastAuthorityFrame=int32(Replica->ConfirmedFrame());Seed.J3ExactInbox=ExactInbox;
        Seed.J3Topology.Reset();Seed.J3Topology.Append(Encoded->data(),int32(Encoded->size()));
        Seed.bPendingActive=false;Seed.PendingTarget=0;Seed.PendingJump=0;Seed.PendingAstTransition=FPWGv3D32SyncState::AstNone;
        if(!Seed.Valid())return Result::Rejected;
        if(!bJ2ReleaseObserved&&!Replica->J2LocalFinished()&&Prior.bAuthorityBundle&&Seed.J3LastAuthorityFrame==Prior.Frame){
            const auto& B=Replica->J2BarrierWitness();if(!B)return Result::Rejected;
            FPWGv3J3J2Alignment Msg;auto& Ack=Msg.Receipt;
            Ack.Offer=PreparedDigestTag32(J2Offer->Serial,int32(B->domainTick),B->nativeDigest);
            Ack.Authority=PreparedBytesTag32(J2Offer->Serial,Prior.Frame,Bytes);
            Ack.Output=PreparedBytesTag32(J2Offer->Serial,Seed.Frame,*Encoded);
            Ack.Epoch=Prior.Epoch;Ack.Generation=Member.Generation;Ack.Revision=Prior.Revision;
            Ack.NativeOrigin=Prior.NativeOrigin;Ack.Capsule=Member.Capsule;Ack.Transaction=int64(Packet->geometry.transaction);
            if(!Msg.Valid())return Result::Rejected;
            J2Readback=FJ2Readback{Msg,Vector32(Pose.p),Vector32(Pose.v),false,Params.TimeStep.bIsResimulating!=0};
            (void)Trace(8192u,TEXT("readback_proposed"),Result::Solved);
        }
        return Result::Solved;
    }
    Result Predict(UMoverComponent& M,const FSimulationTickParams& Params,double MinGroundNormal,const FPWGv3D32SyncState& Prior,A::FResolvedTick& R,FPWGv3D32SyncState& Seed){
        if(J2Offer)return PredictJ2(M,Params,MinGroundNormal,Prior,R,Seed);
        if(ResetId.IsValid())return Result::AwaitAuthority;
        // A replay output may already have been consumed by the next real
        // NP simulation before the actor pump runs. Preserve that exact
        // witness, not a proposed result or an interpolated pose.
        if(R3Offer&&R3Readback&&R3Readback->ReplayCandidate&&R3Readback->MoverCommitted&&
           !R3Readback->ReadbackConfirmed&&!bR3AlignedSent&&
           int64(Params.TimeStep.ServerFrame)==int64(R3Offer->NativeBase)+R3Readback->Output.Frame&&
           R3MatchesOutput(M,Params.StartState.SyncState)){
            R3Readback->ReadbackConfirmed=true;
            UE_LOG(LogGP020C,Display,TEXT("GP050_R3_AP_REPLAY_CONSUMED authority=%d output=%d"),R3Readback->Authority.Frame,R3Readback->Output.Frame);
        }
        if(ResetContinuation.IsSet()){
            const auto& Point=ResetContinuation.GetValue();
            if(Prior.Epoch!=Point.Offer.Admission.Epoch||Prior.NativeOrigin!=Point.SnapshotOrigin||Prior.Frame<2||
               int64(Point.FirstServerFrame)+Prior.Frame-1!=Params.TimeStep.ServerFrame)return Result::AwaitAuthority;
        }
        auto R3Wait=[&](const TCHAR* Why,Result Outcome=Result::AwaitAuthority){
            if(R3Offer&&!bR3Activated&&Prior.bAuthorityBundle&&R3LastWaitFrame!=Prior.Frame){
                R3LastWaitFrame=Prior.Frame;
                UE_LOG(LogGP020C,Display,TEXT("GP050_R3_AP_WAIT reason=%s authority=%d native=%d origin=%d resim=%d permit=%d committed=%d"),Why,Prior.Frame,Params.TimeStep.ServerFrame,Prior.NativeOrigin,int32(Params.TimeStep.bIsResimulating),int32(bR3NeutralPermit),int32(bR3Committed));
            }
            return Outcome;
        };
        auto roster=CurrentRoster();
        auto* C=Cast<UCapsuleComponent>(Params.MovingComps.UpdatedComponent.Get());
        const auto* Sync=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        if(!roster||!C||!Sync||M.GetOwner()!=LocalPawn.Get()||Prior.ProtocolVersion!=Replica->ProfileContract().protocol()||
           Prior.Epoch!=Admission.Epoch||Params.TimeStep.StepMs!=16.)return R3Wait(TEXT("native_context"),Result::Rejected);
        const auto bytes=std::span<const uint8_t>(Prior.J3Topology.GetData(),size_t(Prior.J3Topology.Num()));
        // Feed authentic NP receipts while waiting for the field, before any
        // frame/pose checks for speculative motion. Never trust local history.
        const d32::terrain::j3::NPStamp Stamp{Prior.Epoch,Prior.Frame,Prior.Revision,Prior.GeometryRevision,Prior.NativeOrigin,Prior.OwnId,Prior.bAuthorityBundle};
        const auto Packet=Replica->ProfileContract().decodeNP(bytes,Prior.ProtocolVersion,Stamp,*roster);
        if(!Packet)return !PreparedContract&&Replica->AwaitGripDependency(bytes,Prior.ProtocolVersion,Stamp,*roster)?
            Result::AwaitAuthority:Result::Rejected;
        // CP150: opt-in observation of exact restored Vault11 input.
        // No changes to the prediction gate, authority, motor or time.
        static const bool VaultAuditEnabled=FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040VaultTimeline"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3Harness"));
        const pwg::traversal::ActionState* VaultAudit=nullptr;
        if(VaultAuditEnabled&&TraversalProtocol==9){
            const auto I=std::find_if(Packet->seed.members.begin(),Packet->seed.members.end(),[&](const auto& X){
                return X.player==uint64(Admission.Recipient)&&X.capsule.id==uint64(Prior.OwnId);});
            if(I!=Packet->seed.members.end()&&I->action&&I->action->ticket.active&&pwg::traversal::NativeAstVaultAsset(I->action->definition.asset))
                VaultAudit=&*I->action;
        }
        const double AuditBegin=VaultAudit?FPlatformTime::Seconds():0.;
        auto VaultTrace=[&](const TCHAR* Stage,bool Ok,double PrepareMs=0.,double AdvanceMs=0.){
            if(VaultAudit&&(!Ok||VaultAudit->clip.position>=1.55||
                           (!Params.TimeStep.bIsResimulating&&Prior.Frame%15==0)))
                UE_LOG(LogGP020C,Display,TEXT("GP040_VAULT11_AP_AUDIT player=%d prior=%d sequence=%llu clip=%.6f phase=%u stage=%s ok=%d authority_seed=%d resim=%d held=%d server_frame=%d prepare_ms=%.3f advance_ms=%.3f total_ms=%.3f confirmed=%llu"),
                    Admission.Recipient,Prior.Frame,(unsigned long long)VaultAudit->ticket.plan.sequence,
                    VaultAudit->clip.position,unsigned(VaultAudit->ticket.phase),Stage,int32(Ok),
                    int32(Prior.bAuthorityBundle),int32(Params.TimeStep.bIsResimulating),int32(Prior.LocalResyncTicks),
                    Params.TimeStep.ServerFrame,PrepareMs,AdvanceMs,(FPlatformTime::Seconds()-AuditBegin)*1000.,(unsigned long long)Replica->ConfirmedFrame());
        };
        // A prepared replica may observe a real authority packet ONLY
        // through its separate exact commit path below. Ordinary Authority
        // remains closed until the atomic pointer transition succeeds.
        const bool R3Pending=R3Offer&&!bR3Activated;
        const bool R3Initial=R3Pending&&!bR3Committed;
        if(R3Pending&&(!bR3NeutralPermit||FPlatformTime::Seconds()>=R3ClientDeadline))return R3Wait(TEXT("neutral_permit"));
        if(!R3Initial&&!PreparedContract&&Prior.bAuthorityBundle&&!Replica->Authority(bytes,*roster)){VaultTrace(TEXT("authority"),false);return Result::AwaitAuthority;}
        if((!R3Initial&&!PreparedContract&&!Replica->PresentationReady())||(!ResetContinuation.IsSet()&&int64(Prior.NativeOrigin)+Prior.Frame!=Params.TimeStep.ServerFrame)||
           Prior.LocalResyncTicks>0){VaultTrace(TEXT("readiness"),false);return R3Wait(TEXT("frame_or_readiness"));}
        if(PreparedContract&&(!Prior.bAuthorityBundle||Params.TimeStep.bIsResimulating||
           !PreparedMinLiveFrame||Prior.Frame<PreparedMinLiveFrame||
           Prior.bPendingActive||Prior.PendingTarget!=0||Prior.PendingJump!=0))return Result::AwaitAuthority;
        if(bPreparedPairCommitted&&!bPreparedPairActivated&&(Prior.bPendingActive||Prior.PendingTarget!=0||Prior.PendingJump!=0))
            return Result::AwaitAuthority;
        const d32::Key Own{uint64_t(Prior.Epoch),uint64_t(Prior.OwnId)};
        const auto& ownMember=Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;
        if(Own.id!=uint64_t(ownMember.Capsule))return Result::Rejected;
        const auto Pos=Sync->GetLocation_WorldSpace(),Vel=Sync->GetVelocity_WorldSpace(),Intent=Params.ProposedMove.LinearVelocity;
        if(Pos.ContainsNaN()||Vel.ContainsNaN()||Intent.ContainsNaN()||FMath::Abs(Pos.Y)>.1||
           !Pos.Equals(C->GetComponentLocation(),.1)){VaultTrace(TEXT("native_pose"),false);return Result::Rejected;}
        const auto body=std::find_if(Packet->seed.bodies.begin(),Packet->seed.bodies.end(),[&](const auto& B){return B.key==Own;});
        if(body==Packet->seed.bodies.end()||!Vector32(body->pose.p).Equals(Pos,.1)||!Vector32(body->pose.v).Equals(Vel,.1)){VaultTrace(TEXT("packet_pose"),false);return R3Wait(TEXT("packet_pose"));}
        if(R3Initial){
            // The first real server correction is ordinarily consumed in
            // NP rollback/replay, not an ordinary forward tick. It still
            // carries the exact authenticated authority bundle and pose.
            if(!Prior.bAuthorityBundle||Prior.NativeOrigin!=R3Offer->NativeBase||
               Prior.bPendingActive||Prior.PendingTarget!=0||Prior.PendingJump!=0||
               Prior.PendingAstTransition!=FPWGv3D32SyncState::AstNone||!R3Pin)return R3Wait(TEXT("initial_authority_context"));
            if(!Replica->CommitR3Checkpoint(*R3Pin,bytes,*roster))return R3Wait(TEXT("checkpoint_commit"));
            bR3Committed=true;AckedSerial=1;InitialPartSerial=1;
            UE_LOG(LogGP020C,Display,TEXT("GP050_R3_AP_CHECKPOINT_COMMITTED authority=%d resim=%d"),Prior.Frame,int32(Params.TimeStep.bIsResimulating));
        }
        if(PreparedContract){
            // All existing actual NP/native pose and frame checks above
            // succeeded. RPC alone never reaches here or steps physics.
            if(!Replica->CommitPreparedPair(PreparedContract->Field,bytes,*roster))return Result::AwaitAuthority;
            bPreparedPairCommitted=true;PreparedContract.reset(); // keep exact tag, channel and original deadline
        }
        if(!Replica->Align(bytes,*roster,Prior.bAuthorityBundle)){VaultTrace(TEXT("align"),false);return R3Wait(TEXT("align"));}
        // Never advance the watermark during resimulation: a later observed
        // match must not invalidate earlier history the NP rollback is using.
        if(!Params.TimeStep.bIsResimulating&&!Prior.bAuthorityBundle){
            if(auto Observed=ExactInbox->takeThrough(uint64_t(Prior.Frame))){
                if(Replica->ConfirmExact(*Observed,*roster)){
                    ++ExactConfirmed;
                    if(ExactConfirmed==1||ExactConfirmed%60==0)
                        UE_LOG(LogGP020C,Display,TEXT("J3_EXACT_CONFIRMED count=%llu authority=%llu predicted=%d"),
                            (unsigned long long)ExactConfirmed,(unsigned long long)Replica->ConfirmedFrame(),Prior.Frame);
                }
            }
        }
        const bool F6=PWGv3F6UE::Enabled()&&!Params.TimeStep.bIsResimulating;
        const double F6Start=F6?FPlatformTime::Seconds():0.;
        d32::Input Input{Own,R3Pending?0.f:Prior.PendingTarget,R3Pending?0.f:Prior.PendingJump,!R3Pending&&Prior.bPendingActive};
        const double PrepareBegin=VaultAudit?FPlatformTime::Seconds():0.;
        if(!R3Pending&&(TraversalProtocol==9||TraversalProtocol==10)&&!PrepareLocalCatch(M,Params,Prior,*Packet,*roster,Input)){VaultTrace(TEXT("prepare"),false);return Result::AwaitAuthority;}
        const double AdvanceBegin=VaultAudit?FPlatformTime::Seconds():0.;
        const double PrepareMs=(AdvanceBegin-PrepareBegin)*1000.;
        if(!Replica->Advance(Input,*roster)){VaultTrace(TEXT("advance"),false,PrepareMs);return R3Wait(TEXT("advance"));}
        if(VaultAudit)VaultTrace(TEXT("advanced"),true,PrepareMs,(FPlatformTime::Seconds()-AdvanceBegin)*1000.);
        // A terminal can occur on a forward tick outside the sampling
        // cadence. Always record it; never count a presentation clear as
        // proof of a predicted native command.
        if(Input.traversal&&Input.traversal->state.ticket.plan.startTick==uint64(Prior.Frame)+1)
            UE_LOG(LogGP020C,Display,TEXT("GP040_AST_AP_START player=%d frame=%d sequence=%llu authority_seed=%d resim=%d clip=%.6f section=%llu"),
                Admission.Recipient,Prior.Frame+1,(unsigned long long)Input.traversal->state.ticket.plan.sequence,
                int32(Prior.bAuthorityBundle),int32(Params.TimeStep.bIsResimulating),
                Input.traversal->state.clip.position,(unsigned long long)Input.traversal->state.clip.section);
        if(Input.traversal&&(!Input.traversal->state.ticket.active||Prior.bAuthorityBundle||
                            Params.TimeStep.bIsResimulating||Prior.Frame%15==0))
            UE_LOG(LogGP020C,Display,TEXT("GP040_AST_AP_STEP player=%d frame=%d sequence=%llu phase=%u active=%d authority_seed=%d resim=%d"),
                Admission.Recipient,Prior.Frame+1,(unsigned long long)Input.traversal->state.ticket.plan.sequence,
                unsigned(Input.traversal->state.ticket.phase),int32(Input.traversal->state.ticket.active),
                int32(Prior.bAuthorityBundle),int32(Params.TimeStep.bIsResimulating));
        const auto* Next=Replica->Gameplay(*roster);
        if(!Next||Next->frame!=uint64_t(Prior.Frame)+1)return Result::Rejected;
        if(F6&&Next->frame>F6LastPredFrame){
            auto Bound=Replica->Bound();
            if(Bound&&(F6LastTx!=Bound->id.content.nextTx||Next->frame%30==0)){
                const bool New=F6LastTx!=Bound->id.content.nextTx;
                F6LastTx=Bound->id.content.nextTx;F6LastPredFrame=Next->frame;
                PWGv3F6UE::Timing(TEXT("client"),TEXT("step"),Next->frame,(FPlatformTime::Seconds()-F6Start)*1000.,New);
                PWGv3F6UE::Accounting(TEXT("client"),Bound,Replica->Accounting(),Replica->HistoryBytes(),Replica->ExactWireBytes(),Next->frame);
            }
        }
        if(AttachedFixture&&!Params.TimeStep.bIsResimulating&&Next->frame%15==0&&Next->frame>HLastPredicted){
            const auto& G=AttachedFixture->unbound.group;
            auto Rod=std::find_if(Next->bodies.begin(),Next->bodies.end(),[&](const auto& B){return B.key==G.bodies[1];});
            auto Bob=std::find_if(Next->bodies.begin(),Next->bodies.end(),[&](const auto& B){return B.key==G.bodies[2];});
            if(Rod==Next->bodies.end()||Bob==Next->bodies.end())return Result::Rejected;
            HLastPredicted=Next->frame;
            UE_LOG(LogGP020C,Display,TEXT("J3H_CLIENT_PREDICT epoch=%llu frame=%llu rod_x=%.6f rod_z=%.6f rod_a=%.6f bob_x=%.6f bob_z=%.6f bob_a=%.6f"),
                (unsigned long long)Next->epoch,(unsigned long long)Next->frame,Rod->pose.p.x,Rod->pose.p.z,Rod->pose.angle,Bob->pose.p.x,Bob->pose.p.z,Bob->pose.angle);
        }
        const auto own=std::find_if(Next->bodies.begin(),Next->bodies.end(),[&](const auto& B){return B.key==Own;});
        if(own==Next->bodies.end())return Result::Rejected;
        const auto G=Replica->Ground(Own,*roster);const auto Pose=own->pose;
        // Opt-in diagnostic only, never gates or alters the actual Mover output.
        // Query on support/transaction transition, not every prediction frame.
        if(!Params.TimeStep.bIsResimulating&&GP031SupportSamples<32&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP031SupportAudit"))){
            if(auto Bound=Replica->Bound();Bound&&(GP031SupportTx!=Bound->id.content.nextTx||GP031SupportKey!=G.support)){
                namespace S=pwg::field::traversal32;
                const auto Audit=S::clientCurrent({Bound,S::stampOf(Bound),Next->frame},*Replica,*roster,Own,
                    {C->GetScaledCapsuleRadius(),C->GetScaledCapsuleHalfHeight()},
                    [&](d32::Key K){return Replica->SupportBinding(K,*roster);});
                GP031SupportTx=Bound->id.content.nextTx;GP031SupportKey=G.support;++GP031SupportSamples;
                UE_LOG(LogGP020C,Display,TEXT("GP031_SUPPORT_CLIENT tx=%llu frame=%llu player=%d status=%d space=%d support=%llu"),
                    (unsigned long long)GP031SupportTx,(unsigned long long)Next->frame,Admission.Recipient,int32(Audit.status),int32(Audit.space),(unsigned long long)Audit.localSupport.id);
            }
        }
        R.Start=A::ToPlane(Pos);R.Move.valid=true;R.Move.center={Pose.p.x,Pose.p.z};R.Move.velocity={Pose.v.x,Pose.v.z};R.Move.displacement=R.Move.center-R.Start;
        if(G.support.id&&G.nz>=MinGroundNormal){R.Move.ground.hit=true;R.Move.ground.key={G.support.id,uint32_t(Next->revision)};R.Move.ground.normal={G.nx,G.nz};R.Move.ground.point={G.point.x,G.point.z};R.Move.ground.bodyVelocity={G.pointVelocity.x,G.pointVelocity.z};}
        R.AngularVelocity=Params.ProposedMove.AngularVelocityDegrees;
        R.TargetRotation=UMovementUtils::ApplyAngularVelocityToRotator(Sync->GetOrientation_WorldSpace(),R.AngularVelocity,Params.TimeStep.StepMs*.001).Quaternion();
        R.TargetRotation=FRotationMatrix::MakeFromZX(FVector::UpVector,R.TargetRotation.GetForwardVector()).ToQuat();
        R.Substeps=4;R.Revision=int32(Next->revision);R.bReady=true;
        const auto Steps=TraversalProtocol==d32::terrain::j3::TraversalStepsScaledNP?
            Replica->CurrentSteps(*Next,*roster):std::nullopt;
        if(Steps&&Input.active&&Input.jump<=0&&!Input.traversal&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ContinuousStepMode"))){
            const auto I=std::find_if(Steps->plans.begin(),Steps->plans.end(),[&](const auto& X){return X.first==Own;});
            const auto* Cmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FCharacterDefaultInputs>();
            R.bPlannedContinuousSupport=I!=Steps->plans.end()&&I->second.phase&&Input.targetX*I->second.dir>0&&
                bool(Replica->CurrentFootPlan(*Next,Own,*roster))&&!(Cmd&&(Cmd->bIsJumpJustPressed||Cmd->bIsJumpPressed));
            if(R.bPlannedContinuousSupport&&!R.Move.ground.hit)
                UE_LOG(LogGP020C,Display,TEXT("GP050_STEP_MP_AP_SUPPORT frame=%llu player=%d"),(unsigned long long)Next->frame,Admission.Recipient);
        }
        const auto Encoded=Replica->ProfileContract().prediction(*Packet,*Next,*roster,Steps?&*Steps:nullptr);if(!Encoded)return Result::Rejected;
        Seed=Prior;Seed.Frame=int32(Next->frame);Seed.bAuthorityBundle=false;Seed.LocalResyncTicks=0;Seed.bColdReseed=false;
        Seed.J3LastAuthorityFrame=int32(Replica->ConfirmedFrame());Seed.J3ExactInbox=ExactInbox;
        Seed.J3Topology.Reset();Seed.J3Topology.Append(Encoded->data(),int32(Encoded->size()));
        Seed.bPendingActive=Params.ProposedMove.bHasDirIntent&&FMath::Abs(Params.ProposedMove.DirectionIntent.X)>.01;
        Seed.PendingTarget=Seed.bPendingActive?float(Intent.X):0;Seed.PendingJump=G.support.id&&Intent.Z>50?float(Intent.Z):0;
        Seed.PendingAstTransition=FPWGv3D32SyncState::AstNone;
        if(TraversalProtocol==9||TraversalProtocol==10){
            const auto Member=std::find_if(Next->members.begin(),Next->members.end(),[&](const auto& X){return X.capsule==Own;});
            if(Member==Next->members.end())return Result::Rejected;
            if(Member->action&&Member->action->ticket.active){
                const auto* Def=CatchDefinition(*Member);if(!Def)return Result::AwaitAuthority;
                if(Member->action->definition.asset==5){
                    const auto Offer=TraversalDependencies->current->canonicalTerrain(Packet->geometry,*Member,Next->frame,d32::wire::actionStamp(*Member->action));
                    const auto Facing=Def->Vault5&&Offer?d32::vaultbraced::Facing5(*Def->Vault5,*Member->action,*Offer):std::nullopt;
                    if(!Facing)return Result::AwaitAuthority;
                    R.TargetRotation=*Facing;
                    R.AngularVelocity=FVector(0,0,FMath::FindDeltaAngleDegrees(Sync->GetOrientation_WorldSpace().Yaw,Facing->Rotator().Yaw)/(Params.TimeStep.StepMs*.001));
                }
                const bool Drop=CatchReleaseDrop32(*Member->action,Params);
                if(Drop)UE_LOG(LogGP020C,Display,TEXT("GP040_AST_AP_DROP player=%d frame=%d resim=%d"),Admission.Recipient,int32(Next->frame),int32(Params.TimeStep.bIsResimulating));
                Seed.PendingAstTransition=Drop||CatchReleaseDirection32(*Member->action,*Def,Params)||
                    Next->frame+1>=Member->action->ticket.plan.expiresTick?
                    FPWGv3D32SyncState::AstRelease:FPWGv3D32SyncState::AstContinue;
                if(Seed.PendingAstTransition==FPWGv3D32SyncState::AstContinue&&
                   TraversalDependencies->current->canonicalSuccessorStart(Packet->geometry,*Member,Next->frame+1))
                    Seed.PendingAstTransition=FPWGv3D32SyncState::AstStart;
                if(Seed.PendingAstTransition==FPWGv3D32SyncState::AstRelease)
                    UE_LOG(LogGP020C,Display,TEXT("GP040_AST_AP_RELEASE_INTENT player=%d frame=%d dir=%.4f resim=%d"),
                        Admission.Recipient,int32(Next->frame),Params.ProposedMove.DirectionIntent.X,int32(Params.TimeStep.bIsResimulating));
                Seed.bPendingActive=false;Seed.PendingTarget=0;Seed.PendingJump=0;
            }else if(const auto StartOffer=TraversalDependencies->current->canonicalStart(Packet->geometry,*Member,Next->frame+1);
                     StartOffer&&bool(G.support.id)==pwg::traversal::NativeAstGroundStartAsset(StartOffer->asset)){
                // Local speculation only from an already authenticated
                // scheduled selection. Authority can still deny clearance,
                // ACK or ground at its actual start. Its next correction
                // supersedes this pending marker and all predicted state.
                Seed.PendingAstTransition=FPWGv3D32SyncState::AstStart;
                Seed.bPendingActive=false;Seed.PendingTarget=0;Seed.PendingJump=0;
            }else if(G.support.id){
                const auto Pending=TraversalDependencies->current->canonicalPending(Packet->geometry,*Member,Next->frame+1,
                    pwg::traversal::NativeAstGroundOfferLeadTicks,pwg::traversal::NativeAstDeferredGroundAsset);
                if(Pending&&CatchDefinition(*Member,&*Pending)&&(Seed.PendingJump>0||pwg::traversal::NativeAstVaultAsset(Pending->asset)||pwg::traversal::NativeAstVault5Asset(Pending->asset))){
                    UE_LOG(LogGP020C,Display,TEXT("GP040_AST_AP_DEFER_JUMP player=%d frame=%d sequence=%llu jump=%.3f resim=%d"),
                        Admission.Recipient,int32(Next->frame+1),(unsigned long long)Pending->sequence,Seed.PendingJump,int32(Params.TimeStep.bIsResimulating));
                    Seed.PendingJump=0;
                    if(pwg::traversal::NativeAstStationaryVaultAsset(Pending->asset)||pwg::traversal::NativeAstVault5Asset(Pending->asset)){Seed.PendingTarget=0;Seed.bPendingActive=false;}
                }
            }
        }
        if(R3Pending){
            Seed.bPendingActive=false;Seed.PendingTarget=0;Seed.PendingJump=0;Seed.PendingAstTransition=FPWGv3D32SyncState::AstNone;
            if(!bR3AlignedSent&&(!R3Readback||!R3Readback->ReadbackConfirmed)&&Prior.bAuthorityBundle&&
               Prior.Frame<MAX_int32&&Seed.Valid()&&Seed.J3LastAuthorityFrame==Prior.Frame&&Seed.Frame==Prior.Frame+1){
                R3Readback=FR3AlignedReadback{PreparedBytesTag32(R3Offer->Serial,Prior.Frame,bytes),
                    PreparedBytesTag32(R3Offer->Serial,Seed.Frame,*Encoded),Vector32(Pose.p),Vector32(Pose.v),false,Params.TimeStep.bIsResimulating!=0,false};
                UE_LOG(LogGP020C,Display,TEXT("GP050_R3_AP_READBACK_PROPOSED authority=%d output=%d resim=%d"),Prior.Frame,Seed.Frame,int32(Params.TimeStep.bIsResimulating));
            }
        }
        // No remote input just because the local staged replica aligned.
        // Do not reopen until the server's distinct final activation gate.
        if(bPreparedPairCommitted&&!bPreparedPairActivated){
            Seed.bPendingActive=false;Seed.PendingTarget=0;Seed.PendingJump=0;
            // A proposed result is not a committed Mover output. Retain
            // this candidate ONLY after real authoritative Align and
            // successful neutral Advance; Pump independently reads it back.
            if(!bPreparedAlignedSent&&PreparedPairTag&&Prior.bAuthorityBundle&&!Params.TimeStep.bIsResimulating&&
               Prior.Frame>=PreparedMinLiveFrame&&Prior.Frame<MAX_int32&&Seed.Valid()&&
               Seed.J3LastAuthorityFrame==Prior.Frame&&Seed.Frame==Prior.Frame+1&&Replica->Interactive()){
                FPWGv3J3PreparedAlignedReceipt Ack;
                Ack.Offer=*PreparedPairTag;
                Ack.Authority=PreparedBytesTag32(Ack.Offer.Serial,Prior.Frame,bytes);
                Ack.Output=PreparedBytesTag32(Ack.Offer.Serial,Seed.Frame,*Encoded);
                Ack.Epoch=Prior.Epoch;Ack.Generation=ownMember.Generation;Ack.Revision=Prior.Revision;
                Ack.NativeOrigin=Prior.NativeOrigin;Ack.Capsule=ownMember.Capsule;Ack.Transaction=int64(Packet->geometry.transaction);
                if(Ack.Valid())PendingAlignedOutput=FPendingAlignedOutput{Ack,Vector32(Pose.p),Vector32(Pose.v)};
            }
        }
        if(AttachedFixture&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace"))){
            const auto* Cmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FCharacterDefaultInputs>();
            const auto* Pn=Cast<APawn>(M.GetOwner());const auto* PS=Pn?Pn->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
            UE_LOG(LogGP020C,Display,TEXT("H03J_CLIENT player=%d generation=%d epoch=%d capsule=%llu common=%d native=%d engine=%llu resim=%d cmd=%d edge=%d held=%d intent_z=%.6f support=%llu prior_jump=%.6f next_jump=%.6f z=%.6f vz=%.6f"),
                PS?PS->GetPlayerId():-1,PS?PS->PawnEpoch:-1,Prior.Epoch,(unsigned long long)Own.id,Seed.Frame,Params.TimeStep.ServerFrame,(unsigned long long)GFrameCounter,int32(Params.TimeStep.bIsResimulating),
                int32(Cmd!=nullptr),Cmd?int32(Cmd->bIsJumpJustPressed):-1,Cmd?int32(Cmd->bIsJumpPressed):-1,Intent.Z,(unsigned long long)G.support.id,Prior.PendingJump,Seed.PendingJump,Pose.p.z,Pose.v.z);
        }
        if(!Seed.Valid())return Result::Rejected;
        if(!Params.TimeStep.bIsResimulating)Replica->FinishScaledWait(Packet->geometry.transaction);
        return Result::Solved;
    }
};
struct FPWGv3D32Prediction{
    d32::PredictionDomain Domain;
    TWeakObjectPtr<APawn> LocalPawn;
    int32 Epoch=INDEX_NONE;
};
