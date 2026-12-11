#pragma once
#include "Physics2D/PWGv3PlanarMode.h"
#include "Traversal/NativeAstBlueprintBridge.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/ActorComponent.h"
#include "CoreGlobals.h"
#include "Components/PrimitiveComponent.h"
#include "DefaultMovementSet/LayeredMoves/AnimRootMotionWarpingTypes.h"
#include "MoveLibrary/MoverBlackboard.h"
#include "MoveLibrary/BasedMovementUtils.h"
#include "MoverComponent.h"
#include "DefaultMovementSet/CharacterMoverComponent.h"
#include "DefaultMovementSet/Settings/CommonLegacyMovementSettings.h"
#include "DefaultMovementSet/Settings/StanceSettings.h"
#include "Components/CapsuleComponent.h"
#include "MotionWarpingAdapter.h"
#include "Misc/Parse.h"
#include "Misc/CommandLine.h"
#include "InputCoreTypes.h"
#include "MoverDataModelTypes.h"
#include "MotionWarpingComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "UObject/UnrealType.h"
#include "HAL/PlatformTime.h"

// C20 read-only witness of *actual possessed* original gameplay. No
// synthetic input, teleport, component write, montage playback or extra
// movement owner. Explicit non-sandbox flag only; bounded local samples.
namespace pwg::traversal {
#if WITH_DEV_AUTOMATION_TESTS && PWGV3_WITH_BOX2D32 && WITH_EDITOR
bool ObserveNativeCompactDropGraph(APawn& Source);
#endif
class FLegacyGameplayWitness {
    TWeakObjectPtr<APawn> Pawn;
    TWeakObjectPtr<UPrimitiveComponent> PreviousBase;
    FName PreviousBone,PreviousMode;
    bool PreviousBaseValid=false,PreviousSync=false;
    bool PreviousInputValid=false,PreviousMove=false,PreviousJump=false,PreviousJumpEdge=false;
    uint8 PreviousInputType=0;
    double Last=-1.;
    int32 PreviousDoing=-1;
    unsigned Samples=0;
    bool bListedCandidates=false;
    bool bCompactGraphAttempted=false;
    unsigned CompactStableSamples=0;
    TArray<TWeakObjectPtr<UPrimitiveComponent>> MovingParts;
    static FString Path(const UObject* Object){return IsValid(Object)?Object->GetPathName():TEXT("none");}
    static bool ExactClass(const UObject* Object,const TCHAR* Name){
        if(!IsValid(Object))return false;
        for(const auto* C=Object->GetClass();C;C=C->GetSuperClass())if(C->GetPathName()==Name)return true;
        return false;
    }
    // One bounded, actual placed-actor inventory for the operator. A
    // referenced asset or a map filename is not a valid dynamic support.
    void ListCandidates(UWorld& World,const APawn& P){
        MovingParts.Reset();
        unsigned Actors=0,Primitives=0;
        for(TActorIterator<AActor> It(&World);It&&Actors<16&&Primitives<64;++It){
            const auto* A=*It;
            if(!ExactClass(A,TEXT("/Game/Levels/LevelPrototyping/Obstacles/BP_PhysicsObstacle_MovingPlatform.BP_PhysicsObstacle_MovingPlatform_C"))&&
               !ExactClass(A,TEXT("/Game/POIKit/BP_ClimbPlatform.BP_ClimbPlatform_C"))&&
               !ExactClass(A,TEXT("/Game/POIKit/Underground/Actors/BP_Pushable_U_Crate.BP_Pushable_U_Crate_C")))continue;
            ++Actors;
            TInlineComponentArray<UPrimitiveComponent*> Parts(A);
            for(const auto* Part:Parts){
                if(Primitives>=64)break;
                if(!IsValid(Part)||!Part->IsRegistered()||Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision)continue;
                ++Primitives;
                if(Part->IsSimulatingPhysics() && ExactClass(A,TEXT("/Game/Levels/LevelPrototyping/Obstacles/BP_PhysicsObstacle_MovingPlatform.BP_PhysicsObstacle_MovingPlatform_C")))
                    MovingParts.Add(const_cast<UPrimitiveComponent*>(Part));
                UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_CANDIDATE pawn_id=%s actor=%s class=%s component=%s begun=%d pos=%s bounds_center=%s bounds_extent=%s distance_cm=%.3f physics=%d"),
                    *Path(&P),*Path(A),*A->GetClass()->GetPathName(),*Path(Part),int32(A->HasActorBegunPlay()),
                    *Part->GetComponentLocation().ToString(),*Part->Bounds.Origin.ToString(),*Part->Bounds.BoxExtent.ToString(),
                    double(FVector::Dist(P.GetActorLocation(),Part->GetComponentLocation())),int32(Part->IsSimulatingPhysics()));
            }
        }
        UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_CANDIDATES pawn_id=%s actors=%u colliding_primitives=%u capped=%d"),
            *Path(&P),Actors,Primitives,int32(Actors>=16||Primitives>=64));
    }
    static void Montage(const TCHAR* Role,const UAnimInstance* Anim,unsigned Sample){
        const auto* M=IsValid(Anim)?Anim->GetCurrentActiveMontage():nullptr;
        UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_ANIM sample=%u role=%s class=%s montage=%s position=%.6f"),
            Sample,Role,IsValid(Anim)?*Anim->GetClass()->GetPathName():TEXT("none"),*Path(M),M?double(Anim->Montage_GetPosition(M)):-1.);
    }
public:
    void Tick(UWorld* World,ELevelTick,float Delta){
        if(!IsInGameThread()||!World||!World->IsGameWorld()||!World->HasBegunPlay()||Samples>=2400)return;
        auto* PC=World->GetFirstPlayerController();
        APawn* P=IsValid(PC)?PC->GetPawn().Get():nullptr;
        if(!IsValid(P)||!PC->IsLocalController()||!P->IsLocallyControlled()||!P->HasActorBegunPlay())return;
        if(Pawn.Get()!=P){Pawn=P;Last=-1.;PreviousDoing=-1;PreviousBase.Reset();
            PreviousBone=NAME_None;PreviousMode=NAME_None;PreviousBaseValid=false;PreviousSync=false;
            PreviousInputValid=false;PreviousMove=false;PreviousJump=false;PreviousJumpEdge=false;PreviousInputType=0;bListedCandidates=false;bCompactGraphAttempted=false;CompactStableSamples=0;}
        TInlineComponentArray<UActorComponent*> Components(P);
        UActorComponent* Parkour=nullptr;
        for(auto* C:Components)if(ExactClass(C,TEXT("/AST_ParkourSystem/Blueprints/ActorComponent/BPC_ParkourSystem.BPC_ParkourSystem_C"))){
            if(Parkour)return;Parkour=C;
        }
        auto* Mover=P->FindComponentByClass<UMoverComponent>();
        if(!Parkour||!Mover||!Parkour->HasBegunPlay())return;
        if(!bListedCandidates){bListedCandidates=true;ListCandidates(*World,*P);}
        const auto* Doing=FindFProperty<FBoolProperty>(Parkour->GetClass(),TEXT("DoingTraversalAction"));
        const auto* Can=FindFProperty<FBoolProperty>(Parkour->GetClass(),TEXT("CanAirClimb"));
        if(!Doing||!Can)return;
        const int32 Active=int32(Doing->GetPropertyValue_InContainer(Parkour));
        const auto* Sync=Mover->GetSyncState().SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        auto* Base=Sync?Sync->GetMovementBase():nullptr;
        const bool BaseValid=IsValid(Base);
        const FName Bone=Sync?Sync->GetMovementBaseBoneName():NAME_None;
        const FName Mode=Mover->GetMovementModeName();
        const auto* Input=Mover->GetLastInputCmd().InputCollection.FindDataByType<FCharacterDefaultInputs>();
        const bool Move=Input&&!Input->GetMoveInput().IsNearlyZero();
        const bool Jump=Input&&Input->bIsJumpPressed,JumpEdge=Input&&Input->bIsJumpJustPressed;
        const uint8 InputType=Input?uint8(Input->GetMoveInputType()):0;
        const bool Transition=PreviousSync!=bool(Sync)||PreviousBaseValid!=BaseValid||
            PreviousBase.Get()!=Base||PreviousBone!=Bone||PreviousMode!=Mode||PreviousDoing!=Active||
            PreviousInputValid!=bool(Input)||PreviousMove!=Move||PreviousJump!=Jump||
            PreviousJumpEdge!=JumpEdge||PreviousInputType!=InputType;
        const double Now=FPlatformTime::Seconds();
        // Catch short attach/release or mode transitions even between 10Hz
        // samples. Still no extra tick or state write; same sample cap.
        if(!Transition&&Last>=0.&&Now-Last<.10)return;
        const double Interval=Last<0.?0.:Now-Last;Last=Now;PreviousDoing=Active;const unsigned Sample=++Samples;
        PreviousSync=bool(Sync);PreviousBaseValid=BaseValid;PreviousBase=BaseValid?Base:nullptr;
        PreviousBone=Bone;PreviousMode=Mode;
        PreviousInputValid=bool(Input);PreviousMove=Move;PreviousJump=Jump;PreviousJumpEdge=JumpEdge;PreviousInputType=InputType;
        if(Sample==2400)UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_WITNESS_LIMIT sample=%u frame=%llu"),Sample,(unsigned long long)GFrameCounter);
        // Diagnostic read-only live bounds of the authored moving platform.
        // Sample on existing witness clock; never alters actor or base.
        for(const auto& Weak:MovingParts){
            const auto* Part=Weak.Get();
            if(!IsValid(Part)||!Part->IsRegistered())continue;
            UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_CANDIDATE_MOTION sample=%u frame=%llu component=%s center=%s extent=%s pos=%s rot=%s velocity=%s"),
                Sample,(unsigned long long)GFrameCounter,*Path(Part),*Part->Bounds.Origin.ToString(),*Part->Bounds.BoxExtent.ToString(),
                *Part->GetComponentLocation().ToString(),*Part->GetComponentQuat().ToString(),*Part->GetPhysicsLinearVelocity().ToString());
        }
        if(Input){
            // Most recently-used Mover command, NOT a new physical input or
            // claim that it belongs to the current component-transform clock.
            const auto& Time=Mover->GetLastTimeStep();
            UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_INPUT sample=%u sim_frame=%lld sim_ms=%.6f resim=%d type=%u move=%s orientation=%s jump=%d jump_edge=%d using_base=%d input_base=%s input_bone=%s suggested_mode=%s"),
                Sample,(long long)Time.ServerFrame,double(Time.BaseSimTimeMs),int32(Time.bIsResimulating),unsigned(InputType),
                *Input->GetMoveInput().ToString(),*Input->OrientationIntent.ToString(),int32(Jump),int32(JumpEdge),
                int32(Input->bUsingMovementBase),*Path(Input->MovementBase.Get()),*Input->MovementBaseBoneName.ToString(),*Input->SuggestedMovementMode.ToString());
        }else UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_INPUT sample=%u unavailable=1"),Sample);
        if(!Sync){
            UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_SAMPLE sample=%u frame=%llu wall=%.6f map=%s pawn_id=%s possessed=1 begun=1 sync=0"),Sample,(unsigned long long)GFrameCounter,Now,*World->GetPathName(),*Path(P));return;
        }
        const auto Position=P->GetActorLocation(),SyncPosition=Sync->GetLocation_WorldSpace();
        const auto Local=Sync->GetLocation_BaseSpace(),Vel=Sync->GetVelocity_WorldSpace();
        FVector BaseLocation=FVector::ZeroVector,PointVelocity=FVector::ZeroVector;
        FQuat BaseRotation=FQuat::Identity;
        const bool TransformValid=BaseValid&&UBasedMovementUtils::GetMovementBaseTransform(Base,Sync->GetMovementBaseBoneName(),BaseLocation,BaseRotation);
        const bool VelocityValid=BaseValid&&UBasedMovementUtils::GetMovementBaseVelocityAtPoint(Base,SyncPosition,PointVelocity);
        const bool Physics=BaseValid&&Base->IsSimulatingPhysics();
        const auto Linear=BaseValid?Base->GetComponentVelocity():FVector::ZeroVector;
        const auto PhysicsLinear=Physics?Base->GetPhysicsLinearVelocity(Sync->GetMovementBaseBoneName()):FVector::ZeroVector;
        const auto Angular=Physics?Base->GetPhysicsAngularVelocityInRadians(Sync->GetMovementBaseBoneName()):FVector::ZeroVector;
        const bool Owned=UPWGv3AstBlueprintBridge::IsNativeAstOwned(Parkour);
        // Opt-in source witness only: the original possessed pawn owns all stance changes.
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040LegacyCompactSource"))&&!Owned&&!PWGv3PhysicsRuntime::IsInstalled(*Mover)&&P->HasAuthority()){
            const auto* CharacterMover=Cast<UCharacterMoverComponent>(Mover);
            const auto* Capsule=P->FindComponentByClass<UCapsuleComponent>();
            const auto* Common=Mover->FindSharedSettings<UCommonLegacyMovementSettings>();
            const auto* Stance=Mover->FindSharedSettings<UStanceSettings>();
            auto* OriginalWarp=P->FindComponentByClass<UMotionWarpingComponent>();
            auto* Adapter=OriginalWarp?OriginalWarp->GetOwnerAdapter():nullptr;
            const auto* OriginalMesh=Adapter?Adapter->GetMesh():nullptr;
            const auto* OriginalAnim=OriginalMesh&&!OriginalMesh->IsRunningParallelEvaluation()?OriginalMesh->GetAnimInstance():nullptr;
            const bool Valid=CharacterMover&&Capsule&&Common&&Stance&&Adapter&&OriginalMesh&&OriginalAnim;
            UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_COMPACT_SOURCE sample=%u frame=%llu pawn=%s class=%s valid=%d key_c=%d mode=%s doing=%d want=%d crouching=%d handling=%d radius=%.6f half=%.6f speed=%.6f accel=%.6f authored_half=%.6f authored_speed=%.6f authored_accel=%.6f root=%s sync_pos=%s sync_vel=%s feet_z=%.6f adapter=%s adapter_offset=%s adapter_rotation=%s mesh=%s anim=%s"),
                Sample,(unsigned long long)GFrameCounter,*Path(P),*Path(P->GetClass()),int32(Valid),int32(PC->IsInputKeyDown(EKeys::C)),*Mode.ToString(),Active,
                CharacterMover?int32(CharacterMover->GetCrouchIntent()):-1,CharacterMover?int32(CharacterMover->IsCrouching()):-1,CharacterMover?int32(CharacterMover->GetHandleStanceChanges()):-1,
                Capsule?double(Capsule->GetScaledCapsuleRadius()):-1.,Capsule?double(Capsule->GetScaledCapsuleHalfHeight()):-1.,
                Common?double(Common->MaxSpeed):-1.,Common?double(Common->Acceleration):-1.,
                Stance?double(Stance->CrouchHalfHeight):-1.,Stance?double(Stance->CrouchingMaxSpeed):-1.,Stance?double(Stance->CrouchingMaxAcceleration):-1.,
                *Position.ToString(),*SyncPosition.ToString(),*Vel.ToString(),Capsule?double(Position.Z-Capsule->GetScaledCapsuleHalfHeight()):0.,
                *Path(Adapter),Adapter?*Adapter->GetBaseVisualTranslationOffset().ToString():TEXT("none"),Adapter?*Adapter->GetBaseVisualRotationOffset().ToString():TEXT("none"),*Path(OriginalMesh),*Path(OriginalAnim));
#if WITH_DEV_AUTOMATION_TESTS && PWGV3_WITH_BOX2D32 && WITH_EDITOR
            if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP040LegacyCompactGraph"))&&!bCompactGraphAttempted){
                if(Valid&&CharacterMover->IsCrouching()&&CharacterMover->GetCrouchIntent()&&
                   Active==0&&Mode==FName(TEXT("Walking"))&&Vel.IsNearlyZero(1.)&&PC->IsInputKeyDown(EKeys::C))
                    ++CompactStableSamples;
                else CompactStableSamples=0;
                if(CompactStableSamples>=3){
                    bCompactGraphAttempted=true;
                    const bool complete=ObserveNativeCompactDropGraph(*P);
                    UE_LOG(LogTemp,Display,TEXT("GP040_COMPACT_GRAPH_DONE sample=%u complete=%d"),Sample,int32(complete));
                }
            }
#endif
        }
        UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_SAMPLE sample=%u frame=%llu wall=%.6f interval=%.6f delta=%.6f map=%s pawn_class=%s pawn_id=%s transition=%d possessed=1 begun=1 native_owned=%d native_installed=%d doing=%d air=%d mode=%s sync=1 pawn=%s sync_pos=%s sync_vel=%s base=%s base_owner_class=%s base_bone=%s base_local=%s base_transform_valid=%d base_pos=%s base_rot=%s physics=%d component_vel=%s physics_linear=%s omega=%s root_point_velocity_valid=%d root_point_velocity=%s"),
            Sample,(unsigned long long)GFrameCounter,Now,Interval,double(Delta),*World->GetPathName(),*P->GetClass()->GetPathName(),*Path(P),int32(Transition),
            int32(Owned),int32(PWGv3PhysicsRuntime::IsInstalled(*Mover)),Active,int32(Can->GetPropertyValue_InContainer(Parkour)),*Mode.ToString(),
            *Position.ToString(),*SyncPosition.ToString(),*Vel.ToString(),*Path(Base),
            BaseValid&&Base->GetOwner()?*Base->GetOwner()->GetClass()->GetPathName():TEXT("none"),*Sync->GetMovementBaseBoneName().ToString(),
            *Local.ToString(),int32(TransformValid),*BaseLocation.ToString(),*BaseRotation.ToString(),int32(Physics),*Linear.ToString(),*PhysicsLinear.ToString(),*Angular.ToString(),
            int32(VelocityValid),*PointVelocity.ToString());
        // Sync world position uses the *captured* movement-base transform,
        // not the current component transform (UE MoverDataModelTypes.cpp).
        // Keep both clocks separate; a moving base can legitimately differ.
        if(BaseValid){
            const auto CapturedPosition=Sync->GetCapturedMovementBasePos();
            const auto CapturedRotation=Sync->GetCapturedMovementBaseQuat();
            const auto Intent=Sync->GetIntent_WorldSpace();
            const auto LocalVelocity=Sync->GetVelocity_BaseSpace();
            const auto CurrentRoot=TransformValid?BaseRotation.RotateVector(Local)+BaseLocation:FVector::ZeroVector;
            const bool RigidValid=Base->IsSimulatingPhysics(Bone);
            // The component helper above samples the default body; for a
            // skeletal base the selected bone must be sampled independently.
            const auto COM=RigidValid?Base->GetCenterOfMass(Bone):FVector::ZeroVector;
            const auto BoneLinear=RigidValid?Base->GetPhysicsLinearVelocity(Bone):FVector::ZeroVector;
            const auto BoneOmega=RigidValid?Base->GetPhysicsAngularVelocityInRadians(Bone):FVector::ZeroVector;
            const auto BonePoint=RigidValid?Base->GetPhysicsLinearVelocityAtPoint(SyncPosition,Bone):FVector::ZeroVector;
            UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_BASE_FRAME sample=%u pawn_id=%s captured_pos=%s captured_rot=%s intent=%s local_vel=%s current_valid=%d current_root=%s rigid_valid=%d com=%s bone_linear=%s bone_omega=%s bone_point_velocity=%s"),
                Sample,*Path(P),*CapturedPosition.ToString(),*CapturedRotation.ToString(),*Intent.ToString(),*LocalVelocity.ToString(),
                int32(TransformValid),*CurrentRoot.ToString(),int32(RigidValid),*COM.ToString(),*BoneLinear.ToString(),
                *BoneOmega.ToString(),*BonePoint.ToString());
        }
        // Actual linked instance from BPC and actual evaluated mesh, not
        // a separately spawned preview or manufactured clip.
        const auto* LayerProp=FindFProperty<FObjectPropertyBase>(Parkour->GetClass(),TEXT("ParkourAnimInstance"));
        auto* Layer=LayerProp?Cast<UAnimInstance>(LayerProp->GetObjectPropertyValue_InContainer(Parkour)):nullptr;
        const auto* Mesh=IsValid(Layer)?Layer->GetSkelMeshComponent():P->FindComponentByClass<USkeletalMeshComponent>();
        if(Mesh&&!Mesh->IsRunningParallelEvaluation()){
            Montage(TEXT("main"),Mesh->GetAnimInstance(),Sample);
            Montage(TEXT("parkour_layer"),Layer,Sample);
            for(const auto* Linked:Mesh->GetLinkedAnimInstances()){
                if(!ExactClass(Linked,TEXT("/AST_ParkourSystem/Character/Animation/AnimationGraphs/ABP_ParkourIK.ABP_ParkourIK_C")))continue;
                const auto* Point=FindFProperty<FStructProperty>(Linked->GetClass(),TEXT("Climb Point Transform"));
                const auto* Transform=Point&&Point->Struct==TBaseStructure<FTransform>::Get()?Point->ContainerPtrToValuePtr<FTransform>(Linked):nullptr;
                UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_IK sample=%u class=%s point_valid=%d point=%s socket_mask=%u lh=%s rh=%s lf=%s rf=%s"),
                    Sample,*Linked->GetClass()->GetPathName(),int32(Transform&&!Transform->ContainsNaN()),Transform?*Transform->ToString():TEXT("none"),
                    unsigned(Mesh->DoesSocketExist(TEXT("hand_l")))|(unsigned(Mesh->DoesSocketExist(TEXT("hand_r")))<<1)|
                    (unsigned(Mesh->DoesSocketExist(TEXT("foot_l")))<<2)|(unsigned(Mesh->DoesSocketExist(TEXT("foot_r")))<<3),
                    *Mesh->GetSocketLocation(TEXT("hand_l")).ToString(),*Mesh->GetSocketLocation(TEXT("hand_r")).ToString(),
                    *Mesh->GetSocketLocation(TEXT("foot_l")).ToString(),*Mesh->GetSocketLocation(TEXT("foot_r")).ToString());
            }
        }else UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_ANIM sample=%u unavailable=mesh_or_parallel"),Sample);
        // Original GT target and actual native resolved snapshot are
        // logged separately; either may be absent and is not invented.
        const auto* Warp=P->FindComponentByClass<UMotionWarpingComponent>();
        const auto* BB=Mover->GetSimBlackboard();
        TArray<FMoverResolvedWarpTarget> Resolved;
        const bool HasResolved=BB&&BB->TryGet(AnimRootMotionBlackboard::LastResolvedMotionWarpTargets,Resolved);
        UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_WARP_COUNT sample=%u component=%d targets=%d snapshot=%d resolved=%d"),
            Sample,int32(IsValid(Warp)),IsValid(Warp)?Warp->GetWarpTargets().Num():0,int32(HasResolved),Resolved.Num());
        if(IsValid(Warp))for(const auto& Target:Warp->GetWarpTargets()){
            const auto T=Target.GetTargetTrasform();
            UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_WARP sample=%u source=component name=%s transform=%s follow=%d"),
                Sample,*Target.Name.ToString(),*T.ToString(),int32(Target.bFollowComponent));
        }
        for(const auto& Target:Resolved)UE_LOG(LogTemp,Display,TEXT("GP040_LEGACY_WARP sample=%u source=mover_snapshot name=%s pos=%s rot=%s"),
            Sample,*Target.Name.ToString(),*Target.Location.ToString(),*Target.Rotation.ToString());
    }
};
}
