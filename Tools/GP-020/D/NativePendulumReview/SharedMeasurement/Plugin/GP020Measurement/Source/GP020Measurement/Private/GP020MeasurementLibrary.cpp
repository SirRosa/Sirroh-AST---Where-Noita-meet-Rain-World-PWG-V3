#include "GP020MeasurementLibrary.h"
#include "CoreGlobals.h"
#include "Containers/StringConv.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Components/PrimitiveComponent.h"
#include "Components/ChildActorComponent.h"
#include "Components/CapsuleComponent.h"
#include "Animation/Skeleton.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "Physics/Experimental/PhysicsUserData_Chaos.h"
#include "PBDRigidsSolver.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/GameInstance.h"
#include "Misc/Paths.h"
#include "Camera/CameraActor.h"
#include "GameplayDebuggerCategoryReplicator.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "Physics/PhysicsInterfaceCore.h"
#include "Chaos/CollisionFilterData.h"
#include "Chaos/ImplicitObject.h"
#include "Chaos/PBDJointConstraintData.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/EngineVersion.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
using J = TSharedRef<FJsonObject>;
using V = TSharedPtr<FJsonValue>;
using A = TArray<V>;
constexpr int32 MaxPrimitiveRows = 64;
constexpr int32 MaxShapesPerBody = 64;
constexpr int32 MaxTotalShapes = 256;
constexpr int32 MaxJsonChars = 512 * 1024;
constexpr const TCHAR* Fixture = TEXT("/Game/__PWGv3_Tester01_B001/");
constexpr const TCHAR* PendulumClass = TEXT("/Game/POIKit/Underground/Actors/BP_Pendulum.BP_Pendulum_C");
constexpr const TCHAR* PayloadClass = TEXT("/Game/POIKit/Underground/Actors/BP_Pushable_U_Crate.BP_Pushable_U_Crate_C");
constexpr const TCHAR* RigClass = TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C");
constexpr const TCHAR* RigMesh = TEXT("/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin.SKM_UEFN_Mannequin");
constexpr const TCHAR* RigAsset = TEXT("/Game/Characters/UEFN_Mannequin/Rigs/PA_UEFN_Mannequin.PA_UEFN_Mannequin");
constexpr const TCHAR* RigSkeleton = TEXT("/Game/Characters/UEFN_Mannequin/Meshes/SK_UEFN_Mannequin.SK_UEFN_Mannequin");
constexpr const TCHAR* RigAnimClass = TEXT("/Game/Blueprints/SandboxCharacter_Mover_ABP.SandboxCharacter_Mover_ABP_C");
constexpr const TCHAR* RigTemplate = TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C:SkeletalMesh_GEN_VARIABLE");
constexpr const TCHAR* InteractionClass = TEXT("/AST_InventorySystem/Blueprints/Actors/ChildItems/PullPushObject/BP_PullpushObject.BP_PullpushObject_C");
constexpr const TCHAR* ParkourClass = TEXT("/AST_ParkourSystem/Blueprints/Actor/ParkourActor.ParkourActor_C");
constexpr const TCHAR* Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
constexpr const TCHAR* Crate = TEXT("/Game/POIKit/Underground/Meshes/SM_Pushable_Crate.SM_Pushable_Crate");

J Obj() { return MakeShared<FJsonObject>(); }
V O(const J& Value) { return MakeShared<FJsonValueObject>(Value); }
V S(const FString& Value) { return MakeShared<FJsonValueString>(Value); }
V N(double Value) { return FMath::IsFinite(Value) ? V(MakeShared<FJsonValueNumber>(Value)) : V(MakeShared<FJsonValueNull>()); }
V B(bool Value) { return MakeShared<FJsonValueBoolean>(Value); }
FString Path(const UObject* Object) { return IsValid(Object) ? Object->GetPathName() : FString(); }
void Number(const J& Out, const TCHAR* Field, double Value) { Out->SetField(Field, N(Value)); }
void Vec(const J& Out, const TCHAR* Field, const FVector& Value)
{
    Out->SetArrayField(Field, {N(Value.X),N(Value.Y),N(Value.Z)});
}
void Quat(const J& Out, const TCHAR* Field, const FQuat& Value)
{
    Out->SetArrayField(Field, {N(Value.X),N(Value.Y),N(Value.Z),N(Value.W)});
}
void Transform(const J& Out, const TCHAR* Field, const FTransform& Value)
{
    J T = Obj(); Vec(T,TEXT("translation_cm"),Value.GetTranslation());
    Quat(T,TEXT("rotation_xyzw"),Value.GetRotation());
    Vec(T,TEXT("scale"),Value.GetScale3D());
    Out->SetObjectField(Field,T);
}
void Bounds(const J& Out,const TCHAR* Field,const FBox& Value)
{
    if (!Value.IsValid) { Out->SetField(Field,MakeShared<FJsonValueNull>()); return; }
    J T=Obj(); Vec(T,TEXT("min_cm"),Value.Min); Vec(T,TEXT("max_cm"),Value.Max);
    Out->SetObjectField(Field,T);
}
FString Hex(uint64 Value) { return FString::Printf(TEXT("%016llx"), static_cast<unsigned long long>(Value)); }

struct Capture
{
    J Root=Obj();
    A Issues, Bodies, Components, Joints;
    int32 ShapeCount=0;
    bool bFailed=false;
    explicit Capture(const TCHAR* Mode)
    {
        Root->SetStringField(TEXT("schema"),TEXT("GP020Measurement.v1"));
        Root->SetStringField(TEXT("mode"),Mode);
        Root->SetNumberField(TEXT("expected_engine_cl"),56057345);
        Root->SetNumberField(TEXT("actual_engine_cl"),FEngineVersion::Current().GetChangelist());
        Root->SetStringField(TEXT("expected_native_baseline"),TEXT("09bf7017698135c756debcf22ecaec7b0eaec26d"));
        Root->SetStringField(TEXT("scope"),TEXT("GT_SCENE_READ_SNAPSHOT_NOT_SOLVER_STEP"));
        Root->SetBoolField(TEXT("solver_time_verified"),false);
        Root->SetBoolField(TEXT("force_free_proven"),false);
        Root->SetBoolField(TEXT("admission"),false);
        Root->SetStringField(TEXT("filter_layout"),TEXT("UE5.8.1-56057345-Chaos.FShapeFilterData.Block64.Overlap64.Channel.Mask.Flags"));
        Root->SetStringField(TEXT("body_phase"),TEXT("GT_EXTERNAL_SCENE_READ"));
        Root->SetStringField(TEXT("joint_phase"),TEXT("SEPARATE_GT_CONSTRAINT_READ"));
        Root->SetStringField(TEXT("pose_phase"),TEXT("GT_PRESENTATION_BEFORE_BODY_READ"));
        Root->SetStringField(TEXT("coherence"),TEXT("NONCOHERENT_GROUPS_NO_SOLVER_STEP"));
        Root->SetStringField(TEXT("velocity_reference"),TEXT("CHAOS_EXTERNAL_V_COM_FOR_RIGID_BODY"));
        Root->SetStringField(TEXT("units"),TEXT("cm;kg;kg_cm2;cm_s;rad_s;raw_joint_force_drive"));
        Root->SetField(TEXT("solver_time_s"),MakeShared<FJsonValueNull>());
        Root->SetField(TEXT("solver_dt_s"),MakeShared<FJsonValueNull>());
    }
    void Gap(const FString& Reason)
    {
        bFailed=true;
        if (Issues.Num()<127) Issues.Add(S(Reason));
        else if(Issues.Num()==127)Issues.Add(S(TEXT("ISSUE_CAP_REACHED")));
    }
    FString Finish()
    {
        Root->SetStringField(TEXT("status"),bFailed?TEXT("PARTIAL_OR_BLOCKED"):TEXT("SNAPSHOT_COLLECTED_REVIEW_REQUIRED"));
        Root->SetArrayField(TEXT("issues"),Issues);
        Root->SetArrayField(TEXT("components"),Components);
        Root->SetArrayField(TEXT("bodies"),Bodies);
        Root->SetArrayField(TEXT("constraints"),Joints);
        FString Text;
        auto Writer=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
        FJsonSerializer::Serialize(Root,Writer);
        if(FTCHARToUTF8(*Text).Length()>MaxJsonChars)
            return TEXT("{\"schema\":\"GP020Measurement.v1\",\"status\":\"BLOCKED_OUTPUT_CAP\",\"admission\":false,\"solver_time_verified\":false}");
        return Text;
    }
};
bool ExactClass(const UObject* Object,const TCHAR* ClassPath)
{
    return IsValid(Object) && Object->GetClass()->GetPathName()==ClassPath;
}
bool Token(const FString& Text)
{
    if(Text.IsEmpty()||Text.Len()>64)return false;
    for(TCHAR Ch:Text)if(!((Ch>=TEXT('A')&&Ch<=TEXT('Z'))||(Ch>=TEXT('a')&&Ch<=TEXT('z'))||(Ch>=TEXT('0')&&Ch<=TEXT('9'))||Ch==TEXT('_')||Ch==TEXT('-')))return false;
    return true;
}
bool RunIdentity(Capture& Out)
{
    FString Run,Nonce;
    if(!FParse::Value(FCommandLine::Get(),TEXT("GP020MeasurementRun="),Run)||
       !FParse::Value(FCommandLine::Get(),TEXT("GP020MeasurementNonce="),Nonce)||
       !Token(Run)||!Token(Nonce)){Out.Gap(TEXT("RUN_IDENTITY_MISSING"));return false;}
    Out.Root->SetStringField(TEXT("run"),Run);Out.Root->SetStringField(TEXT("nonce"),Nonce);
    Out.Root->SetStringField(TEXT("gt_frame"),FString::Printf(TEXT("%llu"),static_cast<unsigned long long>(GFrameCounter)));
    return true;
}
bool FixtureWorld(UWorld* W)
{
    if(!IsInGameThread() || !IsValid(W) || W->WorldType!=EWorldType::PIE ||
       !FParse::Param(FCommandLine::Get(),TEXT("GP020Measurement")) ||
       FEngineVersion::Current().GetChangelist()!=56057345 ||
       !W->GetPhysicsScene() || !W->GetPhysicsScene()->GetSolver() || W->GetNetMode()!=NM_Standalone) return false;
    const FString P=W->GetPathName();
    // Exact fixture directory, bounded numeric PIE prefix, exact map/object.
    const FString Prefix=FString(Fixture)+TEXT("UEDPIE_");
    const FString Suffix=TEXT("_L_NativeReference.L_NativeReference");
    if(!P.StartsWith(Prefix)||!P.EndsWith(Suffix))return false;
    const FString Index=P.Mid(Prefix.Len(),P.Len()-Prefix.Len()-Suffix.Len());
    if(Index.IsEmpty()||Index.Len()>4)return false;
    for(TCHAR Ch:Index)if(Ch<TEXT('0')||Ch>TEXT('9'))return false;
    return ExactClass(W->GetAuthGameMode(),TEXT("/Script/Engine.GameModeBase"));
}
// RIG has its own new, exact temporary map and ordinary pawn startup.
constexpr const TCHAR* RigFixtureDirectory=TEXT("/Game/__PWGv3_Tester02_RIG_M0_R02/");
constexpr const TCHAR* RigFixtureGameMode=TEXT("/Script/GP020Measurement.GP020RigM0GameMode");
bool RigFixtureStartup(UWorld* W)
{
    if(!IsInGameThread()||!IsValid(W)||W->WorldType!=EWorldType::PIE||W->GetNetMode()!=NM_Standalone||
       FEngineVersion::Current().GetChangelist()!=56057345||
       !FParse::Param(FCommandLine::Get(),TEXT("GP020Measurement"))||
       !FParse::Param(FCommandLine::Get(),TEXT("GP020RigFixture"))||
       !ExactClass(W->GetGameInstance(),TEXT("/Script/Engine.GameInstance")))return false;
    Capture Identity(TEXT("RIG"));
    if(!RunIdentity(Identity))return false;
    const FString P=W->GetPathName(),Prefix=FString(RigFixtureDirectory)+TEXT("UEDPIE_"),
                  Suffix=TEXT("_L_RigNativeReference.L_RigNativeReference");
    if(!P.StartsWith(Prefix,ESearchCase::CaseSensitive)||!P.EndsWith(Suffix,ESearchCase::CaseSensitive))return false;
    const FString Index=P.Mid(Prefix.Len(),P.Len()-Prefix.Len()-Suffix.Len());
    if(Index.IsEmpty()||Index.Len()>4)return false;
    for(TCHAR Ch:Index)if(Ch<TEXT('0')||Ch>TEXT('9'))return false;
    FString ExpectedSaved;
    if(!FParse::Value(FCommandLine::Get(),TEXT("GP020RigExpectedSaved="),ExpectedSaved)||ExpectedSaved.IsEmpty())return false;
    auto Canonical=[](FString Value){
        Value=FPaths::ConvertRelativePathToFull(Value);
        FPaths::NormalizeDirectoryName(Value);FPaths::CollapseRelativeDirectories(Value);return Value;
    };
    const FString Actual=Canonical(FPaths::ProjectSavedDir());
    const FString Root=Canonical(FPaths::ProjectDir()/TEXT("Saved/ChatGPT/PWGv3/GP-020"))+TEXT("/");
    // OS reparse / exact protected and temporary-root checks are additionally
    // enforced independently by the Tester before either process is launched.
    return Actual.StartsWith(Root,ESearchCase::IgnoreCase)&&
           Actual.Equals(Canonical(ExpectedSaved),ESearchCase::IgnoreCase);
}
bool RigFixtureWorld(UWorld* W)
{
    return RigFixtureStartup(W)&&W->GetPhysicsScene()&&W->GetPhysicsScene()->GetSolver()&&
           ExactClass(W->GetAuthGameMode(),RigFixtureGameMode);
}
bool InitializedRigPawn(AActor* Owner,USkeletalMeshComponent* Mesh,UWorld* W)
{
    const APawn* Pawn=Cast<APawn>(Owner);
    const APlayerController* PC=Pawn?Cast<APlayerController>(Pawn->GetController()):nullptr;
    return Pawn&&Pawn->IsActorInitialized()&&Pawn->HasActorBegunPlay()&&
           ExactClass(PC,TEXT("/Script/GP020Measurement.GP020RigM0PlayerController"))&&PC->IsLocalController()&&
           PC->GetWorld()==W&&PC->GetPawn()==Pawn&&Mesh->IsRegistered()&&Mesh->HasBegunPlay();
}

bool ActorIdentity(AActor* Actor,UWorld* W,const TCHAR* ClassPath)
{
    return ExactClass(Actor,ClassPath) && Actor->GetWorld()==W && Actor->HasAuthority() &&
           !Actor->IsActorBeingDestroyed() && Actor->GetPathName().StartsWith(W->GetPathName()+TEXT(":PersistentLevel."));
}
template<class T> T* OneComponent(AActor* Owner,const TCHAR* Name)
{
    TArray<T*> Items; Owner->GetComponents<T>(Items);
    T* Found=nullptr;
    for(T* Item:Items)
        if(IsValid(Item)&&Item->GetFName()==FName(Name))
        { if(Found)return nullptr; Found=Item; }
    return Found;
}
struct Slot
{
    FString Id;
    UPrimitiveComponent* Component=nullptr;
    FName Bone=NAME_None;
    FBodyInstance* Original=nullptr;
    FBodyInstance* Root=nullptr;
    FPhysicsActorHandle Handle=nullptr;
    bool bRequired=false;
    FString HandleId, SetupPath, ProfileName, PhysicalGap;
    bool bReadPhysical=true;
};
bool AddSlot(TArray<Slot>& Slots,UPrimitiveComponent* C,FName Bone,const FString& Id,bool bRequired,Capture& Out)
{
    if(!IsValid(C)||Slots.Num()>=MaxPrimitiveRows||Id.IsEmpty()){Out.Gap(TEXT("INVALID_SLOT_OR_CAP"));return false;}
    for(const Slot& E:Slots)if(E.Id==Id||(E.Component==C&&E.Bone==Bone)){Out.Gap(TEXT("DUPLICATE_SLOT"));return false;}
    Slot X; X.Id=Id; X.Component=C; X.Bone=Bone; X.bRequired=bRequired;
    // Resolve only actual original/welded instances in GT, no retained handle.
    X.Original=C->GetBodyInstance(Bone,false);
    X.Root=C->GetBodyInstance(Bone,true);
    if(X.Original && X.Original->WeldParent) X.Root=X.Original->WeldParent;
    if(X.Root) X.Handle=X.Root->GetPhysicsActor();
    // Reject invalid original-to-root resolution; never follow an arbitrary
    // external weld chain or use an unresolved handle as a physical measurement.
    if(X.Root&&X.Root->WeldParent){Out.Gap(TEXT("NESTED_WELD_UNRESOLVED:")+Id);X.bReadPhysical=false;X.PhysicalGap=TEXT("NESTED_WELD_UNRESOLVED");}
    // BodySetup lookup acquires FGCScopeGuard, so do not call it under scene read.
    if(X.Original){X.SetupPath=Path(X.Original->GetBodySetup());X.ProfileName=X.Original->GetCollisionProfileName().ToString();}
    Slots.Add(X);return true;
}
FString OriginalId(const TArray<Slot>& Slots,const FBodyInstance* Original)
{
    if(!Original)return {};
    FString Id;
    for(const Slot& S:Slots)if(S.Original==Original)
    { if(!Id.IsEmpty())return {}; Id=S.Id; }
    return Id;
}
// Call only inside the one scene read scope. No self-locking BI getters here.
void ReadBody(const Slot& X,const TArray<Slot>& Slots,Capture& Out)
{
    J R=Obj();
    R->SetStringField(TEXT("id"),X.Id);
    R->SetStringField(TEXT("component"),Path(X.Component));
    R->SetStringField(TEXT("bone"),X.Bone.ToString());
    const bool bValid=X.Handle && FPhysicsInterface::IsValid(X.Handle);
    R->SetBoolField(TEXT("valid_body"),bValid);
    R->SetBoolField(TEXT("original_instance_present"),X.Original!=nullptr);
    R->SetBoolField(TEXT("original_handle_present"),X.Original&&X.Original->GetPhysicsActor()!=nullptr);
    R->SetStringField(TEXT("body_instance_id"),X.Original?X.Id:FString());
    if(X.Original)R->SetStringField(TEXT("original_body_setup"),X.SetupPath);
    if(X.Original)
    {
        R->SetBoolField(TEXT("welded"),X.Original->WeldParent!=nullptr);
        R->SetStringField(TEXT("weld_root_id"),OriginalId(Slots,X.Root));
        R->SetBoolField(TEXT("original_component_matches"),X.Original->OwnerComponent.Get()==X.Component);
        R->SetNumberField(TEXT("body_object_channel"),int32(X.Original->GetObjectType()));
        A Responses;
        const auto& Container=X.Original->GetResponseToChannels();
        for(int32 I=0;I<64;++I)Responses.Add(N(int32(Container.EnumArray[I])));
        R->SetArrayField(TEXT("component_response64"),Responses);
        Number(R,TEXT("body_config_linear_damping"),X.Original->LinearDamping);
        Number(R,TEXT("body_config_angular_damping"),X.Original->AngularDamping);
        R->SetStringField(TEXT("body_profile"),X.ProfileName);
        R->SetNumberField(TEXT("body_config_dof_mode"),int32(X.Original->DOFMode.GetValue()));
        R->SetArrayField(TEXT("body_config_translation_locks"),{B(X.Original->bLockXTranslation),B(X.Original->bLockYTranslation),B(X.Original->bLockZTranslation)});
        R->SetArrayField(TEXT("body_config_rotation_locks"),{B(X.Original->bLockXRotation),B(X.Original->bLockYRotation),B(X.Original->bLockZRotation)});
        R->SetBoolField(TEXT("body_config_ccd"),X.Original->bUseCCD);
        R->SetBoolField(TEXT("body_config_dof_constraint_present"),X.Original->DOFConstraint!=nullptr);
    }
    if(!bValid)
    {
        // Explicit invalid record, not a zero-mass measurement.
        if(X.bRequired)Out.Gap(TEXT("INVALID_REQUIRED_BODY:")+X.Id);
        Out.Bodies.Add(O(R));return;
    }
    if(!X.Original||!X.Root||X.Original->OwnerComponent.Get()!=X.Component)
        Out.Gap(TEXT("UNPROVEN_ORIGINAL_OWNER:")+X.Id);
    if(X.Original!=X.Root)Out.Gap(TEXT("WELDED_BODY_NOT_INDEPENDENT:")+X.Id);
    if(OriginalId(Slots,X.Root).IsEmpty())Out.Gap(TEXT("UNKNOWN_WELD_ROOT:")+X.Id);
    if(X.Root->GetPhysicsActor()!=X.Handle){Out.Gap(TEXT("HANDLE_DRIFT:")+X.Id);Out.Bodies.Add(O(R));return;}
    R->SetStringField(TEXT("snapshot_handle_id"),X.HandleId);
    if(!X.bReadPhysical||!X.Original||X.Original!=X.Root||X.Original->OwnerComponent.Get()!=X.Component)
    {
        R->SetStringField(TEXT("measurement_gap"),X.PhysicalGap.IsEmpty()?FString(TEXT("ALIASED_OR_WELDED_NOT_INDEPENDENT")):X.PhysicalGap);
        Out.Bodies.Add(O(R));return;
    }
    const auto H=X.Handle;
    const auto& External=H->GetGameThreadAPI();
    const auto State=External.ObjectState();
    R->SetNumberField(TEXT("native_external_object_state"),int32(State));
    const TCHAR* StateName=TEXT("UNKNOWN");
    switch(State)
    {
        case Chaos::EObjectStateType::Dynamic: StateName=TEXT("SIMULATED");break;
        case Chaos::EObjectStateType::Sleeping: StateName=TEXT("SLEEPING");break;
        case Chaos::EObjectStateType::Kinematic: StateName=TEXT("KINEMATIC");break;
        case Chaos::EObjectStateType::Static: StateName=TEXT("STATIC");break;
        default: break;
    }
    R->SetStringField(TEXT("native_external_state"),StateName);
    Number(R,TEXT("native_external_linear_ether_drag"),External.LinearEtherDrag());
    Number(R,TEXT("native_external_angular_ether_drag"),External.AngularEtherDrag());
    const double Mass=FPhysicsInterface::GetMass_AssumesLocked(H);
    const FVector I=FPhysicsInterface::GetLocalInertiaTensor_AssumesLocked(H);
    Number(R,TEXT("mass_kg"),Mass);
    Vec(R,TEXT("principal_inertia_kg_cm2"),I);
    Transform(R,TEXT("body_world"),FPhysicsInterface::GetGlobalPose_AssumesLocked(H));
    Transform(R,TEXT("mass_world"),FPhysicsInterface::GetComTransform_AssumesLocked(H));
    Transform(R,TEXT("mass_local"),FPhysicsInterface::GetComTransformLocal_AssumesLocked(H));
    Vec(R,TEXT("linear_velocity_cm_s"),FPhysicsInterface::GetLinearVelocity_AssumesLocked(H));
    Vec(R,TEXT("angular_velocity_rad_s"),FPhysicsInterface::GetAngularVelocity_AssumesLocked(H));
    Bounds(R,TEXT("body_bounds_world"),FPhysicsInterface::GetBounds_AssumesLocked(H));
    R->SetBoolField(TEXT("kinematic"),FPhysicsInterface::IsKinematic_AssumesLocked(H));
    R->SetBoolField(TEXT("gravity"),FPhysicsInterface::IsGravityEnabled_AssumesLocked(H));
    // GT external proxy values, not internal solver state; no clock inferred.
    if(X.bRequired&&(!FMath::IsFinite(Mass)||Mass<=0||I.ContainsNaN()||I.X<=0||I.Y<=0||I.Z<=0))
        Out.Gap(TEXT("INVALID_REQUIRED_MASS_OR_INERTIA:")+X.Id);
    TArray<FPhysicsShapeHandle> Shapes;
    const int32 Count=X.Root->GetAllShapes_AssumesLocked(Shapes);
    A ShapeRows;
    const int32 Limit=X.Bone.IsNone()?MaxShapesPerBody:8;
    if(Count!=Shapes.Num()||Count<0||Count>Limit||Out.ShapeCount+Count>MaxTotalShapes)
    { Out.Gap(TEXT("SHAPE_CAP_OR_COUNT:")+X.Id);Out.Bodies.Add(O(R));return; }
    Out.ShapeCount+=Count;
    if(X.bRequired&&Count==0)Out.Gap(TEXT("NO_REQUIRED_SHAPES:")+X.Id);
    for(int32 Index=0;Index<Count;++Index)
    {
        const auto& Shape=Shapes[Index];
        J Q=Obj();
        Q->SetNumberField(TEXT("index"),Index);
        Q->SetStringField(TEXT("actual_actor_id"),X.HandleId);
        // Validate native shape before owner lookup can dereference it.
        if(!Shape.IsValid()||Shape.ActorRef!=H)
        {
            Q->SetStringField(TEXT("original_body_id"),TEXT(""));
            Out.Gap(TEXT("NULL_OR_WRONG_SHAPE_ACTOR:")+X.Id);ShapeRows.Add(O(Q));continue;
        }
        const FBodyInstance* Original=X.Root->GetOriginalBodyInstance(Shape);
        const FString Id=OriginalId(Slots,Original);
        Q->SetStringField(TEXT("original_body_id"),Id);
        if(Id.IsEmpty()||!Original)Out.Gap(TEXT("UNKNOWN_SHAPE_OWNER:")+X.Id);
        const auto Combined=FPhysicsInterface::GetCombinedShapeFilterData(Shape);
        const auto& Filter=Combined.GetShapeFilterData();
        Q->SetBoolField(TEXT("filter_valid"),Filter.IsValid());
        Q->SetBoolField(TEXT("sim_filter_valid"),Filter.IsSimValid());
        Q->SetNumberField(TEXT("object_channel"),Filter.GetCollisionChannelIndex());
        Q->SetStringField(TEXT("block_mask64"),Hex(Filter.GetBlockChannels()));
        Q->SetStringField(TEXT("channel_mask64"),Hex(Filter.GetCollisionChannelMask()));
        Q->SetStringField(TEXT("overlap_mask64"),Hex(Filter.GetOverlapChannels()));
        Q->SetNumberField(TEXT("mask_filter"),Filter.GetMaskFilter());
        Q->SetNumberField(TEXT("filter_flags"),static_cast<uint32>(Filter.GetFlags()));
        Q->SetBoolField(TEXT("simulation_shape"),FPhysicsInterface::IsSimulationShape(Shape));
        Q->SetBoolField(TEXT("query_shape"),FPhysicsInterface::IsQueryShape(Shape));
        Q->SetNumberField(TEXT("shape_type"),int32(FPhysicsInterface::GetShapeType(Shape)));
        Q->SetStringField(TEXT("material_status"),TEXT("UNAVAILABLE_NOT_IMPLEMENTED"));
        // Native GetLocalTransform may be identity for geometry with baked offsets.
        Transform(Q,TEXT("native_wrapper_local_transform"),FPhysicsInterface::GetLocalTransform(Shape));
        const auto& Geometry=Shape.GetGeometry();
        Q->SetNumberField(TEXT("implicit_type"),int32(Geometry.GetType()));
        if(Geometry.HasBoundingBox())
        {
            const auto Box=Geometry.BoundingBox();
            J G=Obj();Vec(G,TEXT("min_cm"),FVector(Box.Min()));Vec(G,TEXT("max_cm"),FVector(Box.Max()));
            Q->SetObjectField(TEXT("implicit_geometry_bounds"),G);
        }
        else { Q->SetField(TEXT("implicit_geometry_bounds"),MakeShared<FJsonValueNull>());Out.Gap(TEXT("NO_GEOMETRY_BOUNDS:")+X.Id); }
        // Keep geometry-local bounds and body world bounds distinct: no double-applying baked transforms.
        if(Filter.GetCollisionChannelIndex()>=64||(Filter.GetBlockChannels()&Filter.GetOverlapChannels())!=0) 
            Out.Gap(TEXT("INVALID_SHAPE_FILTER:")+X.Id);
        ShapeRows.Add(O(Q));
    }
    R->SetArrayField(TEXT("shapes"),ShapeRows);
    Out.Bodies.Add(O(R));
}
void ReadComponentsAndBodies(UWorld* W,TArray<Slot>& Slots,Capture& Out)
{
    TSet<UPrimitiveComponent*> Seen;
    for(const Slot& X:Slots)
    {
        if(Seen.Contains(X.Component))continue;
        Seen.Add(X.Component);
        J R=Obj(); R->SetStringField(TEXT("path"),Path(X.Component));
        R->SetStringField(TEXT("owner"),Path(X.Component->GetOwner()));
        R->SetStringField(TEXT("class"),Path(X.Component->GetClass()));
        R->SetStringField(TEXT("attach_parent"),Path(X.Component->GetAttachParent()));
        R->SetNumberField(TEXT("children"),X.Component->GetNumChildrenComponents());
        R->SetNumberField(TEXT("collision_enabled"),int32(X.Component->GetCollisionEnabled()));
        R->SetStringField(TEXT("collision_profile"),X.Component->GetCollisionProfileName().ToString());
        TArray<UPrimitiveComponent*> OverlapComps;TArray<AActor*> OverlapActors;
        X.Component->GetOverlappingComponents(OverlapComps);X.Component->GetOverlappingActors(OverlapActors);
        R->SetNumberField(TEXT("overlap_component_count"),OverlapComps.Num());
        R->SetNumberField(TEXT("overlap_actor_count"),OverlapActors.Num());
        if(auto* Capsule=Cast<UCapsuleComponent>(X.Component))
        {
            Number(R,TEXT("capsule_radius_cm"),Capsule->GetScaledCapsuleRadius());
            Number(R,TEXT("capsule_half_height_cm"),Capsule->GetScaledCapsuleHalfHeight());
        }
        R->SetBoolField(TEXT("valid_physics_state"),X.Component->HasValidPhysicsState());
        R->SetStringField(TEXT("body_setup"),Path(X.Component->GetBodySetup()));
        R->SetBoolField(TEXT("component_tick"),X.Component->IsComponentTickEnabled());
        R->SetBoolField(TEXT("owner_tick"),X.Component->GetOwner()->IsActorTickEnabled());
        R->SetBoolField(TEXT("component_reports_sim"),X.Component->IsSimulatingPhysics());
        R->SetBoolField(TEXT("component_registered"),X.Component->IsRegistered());
        if(auto* Mesh=Cast<UStaticMeshComponent>(X.Component))
            R->SetStringField(TEXT("static_mesh"),Path(Mesh->GetStaticMesh()));
        Transform(R,TEXT("component_world"),X.Component->GetComponentTransform());
        Out.Components.Add(O(R));
    }
    // Same scene required for all valid roots; no nested per-body ExecuteRead.
    for(const Slot& X:Slots)if(X.Handle&&X.Root->GetPhysicsScene()!=W->GetPhysicsScene())
    {Out.Gap(TEXT("DIFFERENT_PHYSICS_SCENE:")+X.Id);return;}
    TMap<FPhysicsActorHandle,FString> HandleIds;
    TMap<FPhysicsActorHandle,const FBodyInstance*> HandleOwners;
    TMap<FPhysicsActorHandle,int32> HandleCount;
    for(Slot& X:Slots)if(X.Handle)
    {
        ++HandleCount.FindOrAdd(X.Handle);
        if(const FString* Existing=HandleIds.Find(X.Handle))
        {
            X.HandleId=*Existing;
            if(HandleOwners.FindRef(X.Handle)!=X.Root){Out.Gap(TEXT("ACTUAL_HANDLE_ALIAS:")+X.Id);X.bReadPhysical=false;}
            // Any two requested independent slots resolving the same actual
            // actor cannot count as two physical bodies.
            if(X.bRequired)Out.Gap(TEXT("REQUIRED_HANDLE_ALIAS:")+X.Id);
        }
        else
        {
            X.HandleId=FString::Printf(TEXT("h%d"),HandleIds.Num());
            HandleIds.Add(X.Handle,X.HandleId);HandleOwners.Add(X.Handle,X.Root);
        }
    }
    // Suppress independent numerical measurements on ALL slots sharing a handle.
    for(Slot& X:Slots)if(X.Handle&&HandleCount.FindRef(X.Handle)>1)
    { X.bReadPhysical=false; X.PhysicalGap=TEXT("ALIASED_OR_WELDED_NOT_INDEPENDENT");Out.Gap(TEXT("SHARED_ACTUAL_HANDLE:")+X.Id); }
    const bool bLocked=FPhysicsCommand::ExecuteRead(W->GetPhysicsScene(),[&]()
    {
        for(const Slot& X:Slots)ReadBody(X,Slots,Out);
    });
    if(!bLocked)Out.Gap(TEXT("SCENE_READ_FAILED"));
}
// B024: IsTerminated()==false proved a present handle. The legacy
// FConstraintInstanceBase::PhysScene field was the failing guard; the
// constraint-specific scene lock itself consults that field. Use the exact
// fixture scene lock instead, and require native proxy/object endpoint proof.
const Slot* IndependentJointEndpoint(const TArray<Slot>& Slots,const FString& Id,
                                     UWorld* W)
{
    const Slot* Found=nullptr;
    for(const Slot& S:Slots)if(S.Id==Id)
    {
        if(Found)return nullptr;
        Found=&S;
    }
    if(!Found||!Found->bReadPhysical||!IsValid(Found->Component)||
       Found->Component->GetWorld()!=W||!Found->Original||
       Found->Original!=Found->Root||Found->Original->OwnerComponent.Get()!=Found->Component||
       Found->Original->WeldParent||!Found->Handle||Found->HandleId.IsEmpty())return nullptr;
    return Found;
}
void ReadJoint(FConstraintInstance* Instance,const FString& Id,const FString& EndpointA,
               const FString& EndpointB,UWorld* W,const TArray<Slot>& Slots,Capture& Out)
{
    J Jt=Obj();Jt->SetStringField(TEXT("id"),Id);
    Jt->SetStringField(TEXT("endpoint_a"),EndpointA);Jt->SetStringField(TEXT("endpoint_b"),EndpointB);
    if(!Instance){Out.Gap(TEXT("MISSING_JOINT:")+Id);Out.Joints.Add(O(Jt));return;}
    Jt->SetStringField(TEXT("joint_name"),Instance->JointName.ToString());
    Jt->SetStringField(TEXT("bone_a"),Instance->ConstraintBone1.ToString());
    Jt->SetStringField(TEXT("bone_b"),Instance->ConstraintBone2.ToString());
    // Configured instance frames, NOT the authored asset and not solver mass-space.
    Transform(Jt,TEXT("instance_frame_a"),Instance->GetRefFrame(EConstraintFrame::Frame1));
    Transform(Jt,TEXT("instance_frame_b"),Instance->GetRefFrame(EConstraintFrame::Frame2));
    const auto& P=Instance->ProfileInstance;
    Jt->SetBoolField(TEXT("profile_disable_collision"),P.bDisableCollision);
    Number(Jt,TEXT("profile_linear_limit_cm"),P.LinearLimit.Limit);
    Number(Jt,TEXT("profile_swing1_deg"),P.ConeLimit.Swing1LimitDegrees);
    Number(Jt,TEXT("profile_swing2_deg"),P.ConeLimit.Swing2LimitDegrees);
    Number(Jt,TEXT("profile_twist_deg"),P.TwistLimit.TwistLimitDegrees);
    Jt->SetBoolField(TEXT("instance_terminated"),Instance->IsTerminated());
    Jt->SetStringField(TEXT("profile_name_status"),TEXT("UNAVAILABLE_ACTIVE_NAME_NOT_PROVEN"));
    Jt->SetBoolField(TEXT("valid_joint_handle"),false);
    Jt->SetBoolField(TEXT("native_handle_present"),Instance->ConstraintHandle.IsValid());
    Jt->SetBoolField(TEXT("native_endpoint_binding_verified"),false);
    Jt->SetBoolField(TEXT("force_step_verified"),false);
    auto* Scene=W->GetPhysicsScene();
    auto* Solver=Scene?Scene->GetSolver():nullptr;
    const auto* Legacy=Instance->GetPhysicsScene();
    Jt->SetStringField(TEXT("legacy_scene_relation"),!Legacy?TEXT("NULL"):Legacy==Scene?TEXT("MATCH"):TEXT("OTHER"));
    if(!Instance->ConstraintHandle.IsValid()||!Solver||(Legacy&&Legacy!=Scene))
    {Out.Gap(TEXT("JOINT_HANDLE_OR_CONTRADICTORY_SCENE:")+Id);Out.Joints.Add(O(Jt));return;}
    const Slot* EA=IndependentJointEndpoint(Slots,EndpointA,W);
    const Slot* EB=IndependentJointEndpoint(Slots,EndpointB,W);
    if(!EA||!EB||EA==EB||EA->Handle==EB->Handle)
    {Out.Gap(TEXT("JOINT_EXPECTED_ENDPOINT_UNAVAILABLE:")+Id);Out.Joints.Add(O(Jt));return;}
    // Separate exact fixture scene lock. The old constraint-specific lock can
    // silently skip locking if the legacy PhysScene is null. Do not call
    // self-locking getters inside this scope. Actual GT state only.
    const bool bRead=FPhysicsCommand::ExecuteRead(Scene,[&]()
    {
        const FPhysicsConstraintHandle& Handle=Instance->ConstraintHandle;
        if(!Handle.IsValid()||!Handle.Constraint->IsType(Chaos::EConstraintType::JointConstraintType))
        {Out.Gap(TEXT("NOT_NATIVE_JOINT:")+Id);return;}
        auto* Joint=static_cast<Chaos::FJointConstraint*>(Handle.Constraint);
        auto* Proxy=Joint->GetProxy();
        const bool bUserData=FPhysicsUserData_Chaos::Get<FConstraintInstanceBase>(Joint->GetUserData())==static_cast<FConstraintInstanceBase*>(Instance);
        const bool bJointSolver=Proxy&&Proxy->GetType()==EPhysicsProxyType::JointConstraintType&&Proxy->GetSolverBase()==Solver&&!Proxy->GetMarkedDeleted();
        Jt->SetBoolField(TEXT("native_instance_userdata_matches"),bUserData);
        Jt->SetBoolField(TEXT("native_joint_solver_matches"),bJointSolver);
        if(!bUserData||!bJointSolver)
        {Out.Gap(TEXT("JOINT_PROXY_IDENTITY:")+Id);return;}
        const auto& Objects=Joint->GetPhysicsBodies();
        const auto& Proxies=Joint->GetParticleProxies();
        auto ValidEndpoint=[&](const Slot& E,int32 Index)
        {
            return E.Original->GetPhysicsActor()==E.Handle&&E.Handle->GetSolverBase()==Solver&&
                !E.Handle->GetMarkedDeleted()&&E.Handle->GetPhysicsObject()!=nullptr&&
                Objects[Index]==E.Handle->GetPhysicsObject()&&Proxies[Index]==E.Handle;
        };
        const bool bA=ValidEndpoint(*EA,0),bB=ValidEndpoint(*EB,1);
        Jt->SetBoolField(TEXT("native_endpoint_a_matches"),bA);
        Jt->SetBoolField(TEXT("native_endpoint_b_matches"),bB);
        if(!bA||!bB)
        {Out.Gap(TEXT("JOINT_ORDERED_NATIVE_ENDPOINT_MISMATCH:")+Id);return;}
        Jt->SetStringField(TEXT("native_endpoint_a_handle_id"),EA->HandleId);
        Jt->SetStringField(TEXT("native_endpoint_b_handle_id"),EB->HandleId);
        Jt->SetBoolField(TEXT("native_endpoint_binding_verified"),true);
        Jt->SetStringField(TEXT("native_joint_read_lock"),TEXT("EXACT_FIXTURE_SCENE_EXTERNAL"));
        const auto& Settings=Joint->GetJointSettings();
        const auto& Output=Joint->GetOutputData();
        Jt->SetBoolField(TEXT("valid_joint_handle"),true);
        Jt->SetBoolField(TEXT("broken"),Output.bIsBroken);
        Jt->SetBoolField(TEXT("breaking"),Output.bIsBreaking);
        Jt->SetBoolField(TEXT("native_proxy_collision_enabled"),Settings.bCollisionEnabled);
        Transform(Jt,TEXT("native_proxy_frame_a"),FPhysicsInterface::GetLocalPose(Handle,EConstraintFrame::Frame1));
        Transform(Jt,TEXT("native_proxy_frame_b"),FPhysicsInterface::GetLocalPose(Handle,EConstraintFrame::Frame2));
        Number(Jt,TEXT("native_proxy_linear_limit_cm"),Settings.LinearLimit);
        Vec(Jt,TEXT("native_proxy_angular_limits_raw_rad"),FVector(Settings.AngularLimits));
        A LM,AM,LP,LV;
        for(int32 I=0;I<3;++I)
        { LM.Add(N(int32(Settings.LinearMotionTypes[I])));AM.Add(N(int32(Settings.AngularMotionTypes[I])));
          LP.Add(B(Settings.bLinearPositionDriveEnabled[I]));LV.Add(B(Settings.bLinearVelocityDriveEnabled[I])); }
        Jt->SetArrayField(TEXT("linear_motion_raw"),LM);Jt->SetArrayField(TEXT("angular_motion_raw"),AM);
        Jt->SetArrayField(TEXT("linear_position_drive_enabled"),LP);Jt->SetArrayField(TEXT("linear_velocity_drive_enabled"),LV);
        Jt->SetBoolField(TEXT("slerp_position_drive"),Settings.bAngularSLerpPositionDriveEnabled);
        Jt->SetBoolField(TEXT("slerp_velocity_drive"),Settings.bAngularSLerpVelocityDriveEnabled);
        Jt->SetBoolField(TEXT("twist_position_drive"),Settings.bAngularTwistPositionDriveEnabled);
        Jt->SetBoolField(TEXT("twist_velocity_drive"),Settings.bAngularTwistVelocityDriveEnabled);
        Jt->SetBoolField(TEXT("swing_position_drive"),Settings.bAngularSwingPositionDriveEnabled);
        Jt->SetBoolField(TEXT("swing_velocity_drive"),Settings.bAngularSwingVelocityDriveEnabled);
        Vec(Jt,TEXT("linear_drive_target_cm"),FVector(Settings.LinearDrivePositionTarget));
        Vec(Jt,TEXT("linear_drive_velocity_target_raw"),FVector(Settings.LinearDriveVelocityTarget));
        Quat(Jt,TEXT("angular_drive_target_xyzw"),FQuat(Settings.AngularDrivePositionTarget));
        Vec(Jt,TEXT("angular_drive_velocity_target_raw"),FVector(Settings.AngularDriveVelocityTarget));
        Vec(Jt,TEXT("linear_drive_stiffness_raw"),FVector(Settings.LinearDriveStiffness));
        Vec(Jt,TEXT("linear_drive_damping_raw"),FVector(Settings.LinearDriveDamping));
        Vec(Jt,TEXT("linear_drive_max_force_raw"),FVector(Settings.LinearDriveMaxForce));
        Vec(Jt,TEXT("angular_drive_stiffness_raw"),FVector(Settings.AngularDriveStiffness));
        Vec(Jt,TEXT("angular_drive_damping_raw"),FVector(Settings.AngularDriveDamping));
        Vec(Jt,TEXT("angular_drive_max_torque_raw"),FVector(Settings.AngularDriveMaxTorque));
        Jt->SetNumberField(TEXT("linear_drive_force_mode"),int32(Settings.LinearDriveForceMode));
        Jt->SetNumberField(TEXT("angular_drive_force_mode"),int32(Settings.AngularDriveForceMode));
        Jt->SetBoolField(TEXT("projection_enabled"),Settings.bProjectionEnabled);
        Jt->SetBoolField(TEXT("mass_conditioning_enabled"),Settings.bMassConditioningEnabled);
        Jt->SetBoolField(TEXT("shock_propagation_enabled"),Settings.bShockPropagationEnabled);
        Jt->SetBoolField(TEXT("linear_joint_solver"),Settings.bUseLinearSolver);
        Number(Jt,TEXT("parent_inverse_mass_scale"),Settings.ParentInvMassScale);
        Vec(Jt,TEXT("last_published_force_raw"),Output.Force);
        Vec(Jt,TEXT("last_published_torque_raw"),Output.Torque);
        Jt->SetBoolField(TEXT("force_step_verified"),false);
    });
    if(!bRead)Out.Gap(TEXT("JOINT_READ_LOCK_FAILED:")+Id);
    Out.Joints.Add(O(Jt));
}
bool AddDebugger(UWorld* W,Capture& Out)
{
    AGameplayDebuggerCategoryReplicator* Debug=nullptr;
    for(TActorIterator<AGameplayDebuggerCategoryReplicator> It(W);It;++It)
    {
        if(Debug||!ExactClass(*It,TEXT("/Script/GameplayDebugger.GameplayDebuggerCategoryReplicator")))
        {Out.Gap(TEXT("UNEXPECTED_DEBUGGER_ROSTER"));return false;}
        Debug=*It;
    }
    if(!Debug){Out.Gap(TEXT("DEBUGGER_MISSING"));return false;}
    if(Debug->GetWorld()!=W||!Debug->HasAuthority()){Out.Gap(TEXT("DEBUGGER_WORLD_ROLE"));return false;}
    J D=Obj();D->SetStringField(TEXT("actor"),Path(Debug));D->SetBoolField(TEXT("enabled"),Debug->IsEnabled());
    D->SetBoolField(TEXT("actor_tick"),Debug->IsActorTickEnabled());
    Out.Root->SetObjectField(TEXT("debugger"),D);
    if(Debug->IsEnabled()||Debug->IsActorTickEnabled())Out.Gap(TEXT("DEBUGGER_ACTIVE"));
    return true;
}
constexpr const TCHAR* Bones[]={TEXT("neck_02"),TEXT("pelvis"),TEXT("spine_01"),TEXT("spine_02"),TEXT("spine_03"),
 TEXT("spine_04"),TEXT("spine_05"),TEXT("clavicle_l"),TEXT("upperarm_l"),TEXT("lowerarm_l"),TEXT("hand_l"),
 TEXT("clavicle_r"),TEXT("upperarm_r"),TEXT("lowerarm_r"),TEXT("hand_r"),TEXT("neck_01"),TEXT("head"),
 TEXT("thigh_l"),TEXT("calf_l"),TEXT("foot_l"),TEXT("thigh_r"),TEXT("calf_r"),TEXT("foot_r")};
const TCHAR* ExpectedRigSetup(FName Bone)
{
    if(Bone==FName(TEXT("neck_02")))return TEXT("SkeletalBodySetup_0");
    if(Bone==FName(TEXT("pelvis")))return TEXT("SkeletalBodySetup_18");
    if(Bone==FName(TEXT("spine_01")))return TEXT("SkeletalBodySetup_19");
    if(Bone==FName(TEXT("spine_02")))return TEXT("SkeletalBodySetup_20");
    if(Bone==FName(TEXT("spine_03")))return TEXT("SkeletalBodySetup_21");
    if(Bone==FName(TEXT("spine_04")))return TEXT("SkeletalBodySetup_39");
    if(Bone==FName(TEXT("spine_05")))return TEXT("SkeletalBodySetup_40");
    if(Bone==FName(TEXT("clavicle_l")))return TEXT("SkeletalBodySetup_41");
    if(Bone==FName(TEXT("upperarm_l")))return TEXT("SkeletalBodySetup_42");
    if(Bone==FName(TEXT("lowerarm_l")))return TEXT("SkeletalBodySetup_43");
    if(Bone==FName(TEXT("hand_l")))return TEXT("SkeletalBodySetup_44");
    if(Bone==FName(TEXT("clavicle_r")))return TEXT("SkeletalBodySetup_45");
    if(Bone==FName(TEXT("upperarm_r")))return TEXT("SkeletalBodySetup_46");
    if(Bone==FName(TEXT("lowerarm_r")))return TEXT("SkeletalBodySetup_47");
    if(Bone==FName(TEXT("hand_r")))return TEXT("SkeletalBodySetup_48");
    if(Bone==FName(TEXT("neck_01")))return TEXT("SkeletalBodySetup_49");
    if(Bone==FName(TEXT("head")))return TEXT("SkeletalBodySetup_50");
    if(Bone==FName(TEXT("thigh_l")))return TEXT("SkeletalBodySetup_51");
    if(Bone==FName(TEXT("calf_l")))return TEXT("SkeletalBodySetup_52");
    if(Bone==FName(TEXT("foot_l")))return TEXT("SkeletalBodySetup_53");
    if(Bone==FName(TEXT("thigh_r")))return TEXT("SkeletalBodySetup_54");
    if(Bone==FName(TEXT("calf_r")))return TEXT("SkeletalBodySetup_55");
    if(Bone==FName(TEXT("foot_r")))return TEXT("SkeletalBodySetup_56");
    return nullptr;
}
struct JointKey { const TCHAR* Template; const TCHAR* Child; const TCHAR* Parent; const TCHAR* Name; };
constexpr JointKey RigJoints[]={
 {TEXT("PhysicsConstraintTemplate_0"),TEXT("neck_02"),TEXT("neck_01"),TEXT("UserConstraint")},
 {TEXT("PhysicsConstraintTemplate_1"),TEXT("head"),TEXT("neck_02"),TEXT("UserConstraint_10")},
 {TEXT("PhysicsConstraintTemplate_34"),TEXT("spine_01"),TEXT("pelvis"),TEXT("UserConstraint_0")},
 {TEXT("PhysicsConstraintTemplate_35"),TEXT("spine_02"),TEXT("spine_01"),TEXT("UserConstraint_1")},
 {TEXT("PhysicsConstraintTemplate_36"),TEXT("spine_03"),TEXT("spine_02"),TEXT("UserConstraint_2")},
 {TEXT("PhysicsConstraintTemplate_37"),TEXT("spine_04"),TEXT("spine_03"),TEXT("UserConstraint_3")},
 {TEXT("PhysicsConstraintTemplate_38"),TEXT("spine_05"),TEXT("spine_04"),TEXT("UserConstraint_4")},
 {TEXT("PhysicsConstraintTemplate_39"),TEXT("clavicle_l"),TEXT("spine_05"),TEXT("UserConstraint_5")},
 {TEXT("PhysicsConstraintTemplate_40"),TEXT("upperarm_l"),TEXT("clavicle_l"),TEXT("UserConstraint_6")},
 {TEXT("PhysicsConstraintTemplate_41"),TEXT("lowerarm_l"),TEXT("upperarm_l"),TEXT("UserConstraint_7")},
 {TEXT("PhysicsConstraintTemplate_42"),TEXT("hand_l"),TEXT("lowerarm_l"),TEXT("UserConstraint_8")},
 {TEXT("PhysicsConstraintTemplate_43"),TEXT("clavicle_r"),TEXT("spine_05"),TEXT("clavicle_r")},
 {TEXT("PhysicsConstraintTemplate_44"),TEXT("upperarm_r"),TEXT("clavicle_r"),TEXT("upperarm_r")},
 {TEXT("PhysicsConstraintTemplate_45"),TEXT("lowerarm_r"),TEXT("upperarm_r"),TEXT("lowerarm_r")},
 {TEXT("PhysicsConstraintTemplate_46"),TEXT("hand_r"),TEXT("lowerarm_r"),TEXT("hand_r")},
 {TEXT("PhysicsConstraintTemplate_47"),TEXT("neck_01"),TEXT("spine_05"),TEXT("UserConstraint_9")},
 {TEXT("PhysicsConstraintTemplate_49"),TEXT("thigh_l"),TEXT("pelvis"),TEXT("UserConstraint_11")},
 {TEXT("PhysicsConstraintTemplate_50"),TEXT("calf_l"),TEXT("thigh_l"),TEXT("UserConstraint_12")},
 {TEXT("PhysicsConstraintTemplate_51"),TEXT("foot_l"),TEXT("calf_l"),TEXT("UserConstraint_13")},
 {TEXT("PhysicsConstraintTemplate_52"),TEXT("thigh_r"),TEXT("pelvis"),TEXT("thigh_r")},
 {TEXT("PhysicsConstraintTemplate_53"),TEXT("calf_r"),TEXT("thigh_r"),TEXT("calf_r")},
 {TEXT("PhysicsConstraintTemplate_54"),TEXT("foot_r"),TEXT("calf_r"),TEXT("foot_r")}};
}

FString UGP020MeasurementLibrary::CapturePendulum(AActor* Pendulum,AActor* Payload)
{
    Capture Out(TEXT("PENDULUM"));
    if(!IsInGameThread()||!IsValid(Pendulum)||!IsValid(Payload)){Out.Gap(TEXT("GT_OR_ACTOR"));return Out.Finish();}
    if(!RunIdentity(Out))return Out.Finish();
    UWorld* W=Pendulum->GetWorld();
    if(!FixtureWorld(W)||!ActorIdentity(Pendulum,W,PendulumClass)||!ActorIdentity(Payload,W,PayloadClass)||Pendulum==Payload)
    {Out.Gap(TEXT("FIXTURE_OR_ACTOR_IDENTITY"));return Out.Finish();}
    // Exact one instance of each class in this world, no arbitrary class traversal.
    int32 Pc=0,Bc=0;
    for(TActorIterator<AActor> It(W);It;++It){Pc+=ExactClass(*It,PendulumClass)?1:0;Bc+=ExactClass(*It,PayloadClass)?1:0;}
    if(Pc!=1||Bc!=1){Out.Gap(TEXT("AMBIGUOUS_PENDULUM_PAIR"));return Out.Finish();}
    auto* Rod=OneComponent<UStaticMeshComponent>(Pendulum,TEXT("PhysicsRod"));
    auto* Bob=OneComponent<UStaticMeshComponent>(Payload,TEXT("PullPushObject"));
    auto* Anchor=OneComponent<UPrimitiveComponent>(Pendulum,TEXT("Anchor"));
    auto* AJoint=OneComponent<UPhysicsConstraintComponent>(Pendulum,TEXT("AnchorJoint"));
    auto* PJoint=OneComponent<UPhysicsConstraintComponent>(Pendulum,TEXT("PayloadJoint"));
    if(!Rod||!Bob||!Anchor||!AJoint||!PJoint||!ExactClass(Rod,TEXT("/Script/Engine.StaticMeshComponent"))||!ExactClass(Bob,TEXT("/Script/Engine.StaticMeshComponent"))||Payload->GetRootComponent()!=Bob||
       Path(Rod->GetStaticMesh())!=Cube||Path(Bob->GetStaticMesh())!=Crate)
    {Out.Gap(TEXT("ORIGINAL_COMPONENT_OR_MESH_IDENTITY"));return Out.Finish();}
    // Native configured endpoint identities, even if a joint has subsequently been broken.
    auto Endpoints=[&](UPhysicsConstraintComponent* Jc,UPrimitiveComponent* First,UPrimitiveComponent* Second)
    {
        UPrimitiveComponent *C1=nullptr,*C2=nullptr;FName B1,B2;
        Jc->GetConstrainedComponents(C1,B1,C2,B2);
        return C1==First&&C2==Second&&B1.IsNone()&&B2.IsNone();
    };
    if(!Endpoints(AJoint,Rod,Anchor)||!Endpoints(PJoint,Rod,Bob))
    {Out.Gap(TEXT("PAIR_ENDPOINT_IDENTITY"));return Out.Finish();}
    // Exact child actor component roster, not just child count/class.
    const TCHAR* ChildSlots[]={TEXT("BackActor"),TEXT("FrontActor"),TEXT("RightActor"),TEXT("LeftActor"),
        TEXT("ParkourActor2"),TEXT("ParkourActor"),TEXT("ParkourActor3"),TEXT("ParkourActor4")};
    TSet<AActor*> ExactChildren;
    for(int32 I=0;I<8;++I)
    {
        auto* CAC=OneComponent<UChildActorComponent>(Payload,ChildSlots[I]);
        AActor* Child=CAC?CAC->GetChildActor():nullptr;
        if(!CAC||!ActorIdentity(Child,W,I<4?InteractionClass:ParkourClass)||Child->GetParentComponent()!=CAC||
           Child->GetParentActor()!=Payload||ExactChildren.Contains(Child))
        {Out.Gap(TEXT("EXACT_CHILD_SLOT_OR_CLASS"));return Out.Finish();}
        ExactChildren.Add(Child);
    }
    TArray<AActor*> Actors={Pendulum,Payload},Children;
    Pendulum->GetAllChildActors(Children,true);Actors.Append(Children);Children.Reset();
    Payload->GetAllChildActors(Children,true);Actors.Append(Children);
    TSet<AActor*> Unique;
    for(AActor* A0:Actors)
    {
        if(!IsValid(A0)||A0->GetWorld()!=W||!A0->HasAuthority()||A0->IsActorBeingDestroyed())
        {Out.Gap(TEXT("OWNED_CLOSURE_INVALID"));return Out.Finish();}
        Unique.Add(A0);
    }
    if(Unique.Num()!=10){Out.Gap(TEXT("OWNED_CLOSURE_COUNT"));return Out.Finish();}
    for(AActor* Candidate:Unique)
        if(Candidate!=Pendulum&&Candidate!=Payload&&!ExactChildren.Contains(Candidate))
        {Out.Gap(TEXT("UNEXPECTED_CHILD_ACTOR"));return Out.Finish();}
    TArray<Slot> Slots;
    if(!AddSlot(Slots,Rod,NAME_None,TEXT("rod"),true,Out)||!AddSlot(Slots,Bob,NAME_None,TEXT("payload"),true,Out))return Out.Finish();
    // Only primitives of exact owned closure, no arbitrary actor capture.
    for(AActor* Owner:Unique)
    {
        TArray<UPrimitiveComponent*> Primitives;Owner->GetComponents<UPrimitiveComponent>(Primitives);
        for(auto* C:Primitives)if(C!=Rod&&C!=Bob)
        {
            if(!IsValid(C)||C->GetOwner()!=Owner||C->GetWorld()!=W)
            {Out.Gap(TEXT("PRIMITIVE_OWNER_INVALID"));return Out.Finish();}
            const FString Name=C->GetName();
            const FString Cl=Path(C->GetClass());
            bool bAllowed=false;
            if(Owner==Pendulum)
            {
                bAllowed=(Name==TEXT("Anchor")&&Cl==TEXT("/Script/Engine.BoxComponent"));
                for(int32 I=0;I<6;++I)bAllowed|=(Name==FString::Printf(TEXT("Link%d"),I)&&Cl==TEXT("/Script/Engine.StaticMeshComponent"));
            }
            else if(Owner==Payload)
            {
                bAllowed=(Cl==TEXT("/Script/Engine.BoxComponent")&&
                    (Name==TEXT("ObjeBackTrigger")||Name==TEXT("ObjeFrontTrigger")||Name==TEXT("ObjeRightTrigger")||Name==TEXT("ObjeLeftTrigger")));
            }
            else if(ExactClass(Owner,InteractionClass))
            {
                bAllowed=(Name==TEXT("Sphere")&&Cl==TEXT("/Script/Engine.SphereComponent"))||
                    (Name==TEXT("SkeletalMesh")&&Cl==TEXT("/Script/Engine.SkeletalMeshComponent"))||
                    (Name==TEXT("StaticMesh")&&Cl==TEXT("/Script/Engine.StaticMeshComponent"))||
                    (Name==TEXT("InteractionWidget")&&Cl==TEXT("/Script/UMG.WidgetComponent"));
            }
            else if(ExactClass(Owner,ParkourClass))
            {
                bAllowed=(Name==TEXT("Spline")&&Cl==TEXT("/Script/Engine.SplineComponent"))||
                    ((Name==TEXT("NODE_AddSplineMeshComponent-0")||Name==TEXT("NODE_AddSplineMeshComponent-0_0"))&&Cl==TEXT("/Script/Engine.SplineMeshComponent"))||
                    (Name==TEXT("POIMovableGrip")&&Cl==TEXT("/Script/Engine.BoxComponent"));
            }
            if(!bAllowed){Out.Gap(TEXT("UNEXPECTED_PRIMITIVE_SLOT"));return Out.Finish();}
            if(!AddSlot(Slots,C,NAME_None,Path(C),false,Out))return Out.Finish();
        }
    }
    if(Slots.Num()!=45){Out.Gap(TEXT("PRIMITIVE_CLOSURE_COUNT"));return Out.Finish();}
    Out.Root->SetStringField(TEXT("world"),Path(W));Out.Root->SetStringField(TEXT("role"),TEXT("authority_sp"));
    Out.Root->SetStringField(TEXT("pendulum"),Path(Pendulum));Out.Root->SetStringField(TEXT("payload"),Path(Payload));
    AddDebugger(W,Out);
    ReadComponentsAndBodies(W,Slots,Out);
    // Independent existing self-locking getters, separate phase.
    J Control=Obj();Number(Control,TEXT("rod_get_mass_kg"),Rod->GetMass());Number(Control,TEXT("payload_get_mass_kg"),Bob->GetMass());
    Out.Root->SetObjectField(TEXT("positive_control_separate_read"),Control);
    ReadJoint(&AJoint->ConstraintInstance,TEXT("AnchorJoint"),TEXT("rod"),Path(Anchor),W,Slots,Out);
    ReadJoint(&PJoint->ConstraintInstance,TEXT("PayloadJoint"),TEXT("rod"),TEXT("payload"),W,Slots,Out);
    Out.Gap(TEXT("CONTACT_FORCE_WRITER_AND_SOLVER_CLOCK_UNVERIFIED"));
    return Out.Finish();
}

AGP020RigM0PlayerController::AGP020RigM0PlayerController()
{
    bAutoManageActiveCameraTarget=false;
}
void AGP020RigM0PlayerController::BeginPlay()
{
    Super::BeginPlay();
    AttachFixtureCamera();
}
void AGP020RigM0PlayerController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    AttachFixtureCamera();
}
void AGP020RigM0PlayerController::AttachFixtureCamera()
{
    UWorld* W=GetWorld();
    if(!RigFixtureStartup(W)||!IsLocalController()||!ExactClass(GetPawn(),RigClass))return;
    ACameraActor* Found=nullptr;
    for(TActorIterator<ACameraActor> It(W);It;++It)
    {
        if(!ExactClass(*It,TEXT("/Script/Engine.CameraActor"))||!It->ActorHasTag(TEXT("GP020RigM0Camera")))continue;
        if(Found)return; // ambiguous, do not pick first
        Found=*It;
    }
    if(Found)SetViewTarget(Found); // presentation only; no input, pose or physics writes
}

AGP020RigM0GameMode::AGP020RigM0GameMode()
{
    DefaultPawnClass=nullptr;
    SpectatorClass=nullptr;
    PlayerControllerClass=AGP020RigM0PlayerController::StaticClass();
    bStartPlayersAsSpectators=false;
}
void AGP020RigM0GameMode::InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage)
{
    DefaultPawnClass=nullptr;
    if(!RigFixtureStartup(GetWorld()))
    {
        ErrorMessage=TEXT("GP020_RIG_FIXTURE_STARTUP_DENIED");
        return;
    }
    UClass* PawnClass=LoadClass<APawn>(nullptr,RigClass);
    if(!PawnClass||Path(PawnClass)!=RigClass)
    {
        ErrorMessage=TEXT("GP020_RIG_FIXTURE_ORIGINAL_PAWN_CLASS_MISSING");
        return;
    }
    DefaultPawnClass=PawnClass;
    // Inherited StartPlay/HandleStartingNewPlayer/RestartPlayer chooses the
    // authored PlayerStart and creates/possesses the exact original pawn.
    // No explicit SpawnActor, RestartPlayer call, mode change or input.
    Super::InitGame(MapName,Options,ErrorMessage);
    if(!ErrorMessage.IsEmpty())DefaultPawnClass=nullptr;
}

FString UGP020MeasurementLibrary::CaptureRig(USkeletalMeshComponent* Mesh)
{
    Capture Out(TEXT("RIG"));
    if(!IsInGameThread()||!IsValid(Mesh)){Out.Gap(TEXT("GT_OR_MESH"));return Out.Finish();}
    if(!RunIdentity(Out)||!FParse::Param(FCommandLine::Get(),TEXT("GP020MeasurementRig"))){Out.Gap(TEXT("RIG_SCOPE_NOT_ENABLED"));return Out.Finish();}
    UWorld* W=Mesh->GetWorld();AActor* Owner=Mesh->GetOwner();
    if(!RigFixtureWorld(W)||!ActorIdentity(Owner,W,RigClass)||!ExactClass(Mesh,TEXT("/Script/Engine.SkeletalMeshComponent"))||Path(Mesh->GetSkeletalMeshAsset())!=RigMesh||!InitializedRigPawn(Owner,Mesh,W))
    {Out.Gap(TEXT("RIG_FIXTURE_OR_IDENTITY"));return Out.Finish();}
    if(Path(Mesh->GetSkeletalMeshAsset()->GetSkeleton())!=RigSkeleton)
    {Out.Gap(TEXT("RIG_SKELETON_IDENTITY"));return Out.Finish();}
    bool bArchetype=false;
    const UObject* Current=Mesh;
    for(int32 I=0;I<8&&IsValid(Current);++I)
    {
        if(Path(Current)==RigTemplate){bArchetype=true;break;}
        const UObject* Next=Current->GetArchetype();if(Next==Current)break;Current=Next;
    }
    if(!bArchetype){Out.Gap(TEXT("RIG_TEMPLATE_LINEAGE_UNPROVEN"));return Out.Finish();}
    if(!Mesh->GetAnimInstance()||Path(Mesh->GetAnimInstance()->GetClass())!=RigAnimClass)
    {Out.Gap(TEXT("RIG_ANIM_CLASS_IDENTITY"));return Out.Finish();}
    TArray<USkeletalMeshComponent*> Meshes;Owner->GetComponents<USkeletalMeshComponent>(Meshes);
    // R03 only: B039 observed exactly one original and one runtime
    // backpack component. The earlier R02 strict single-component
    // behavior remains unchanged without this explicit new scope.
    const bool bRosterR03=FParse::Param(FCommandLine::Get(),TEXT("GP020RigRosterR03"));
    A RigRoster;
    if(bRosterR03)
    {
        if(Meshes.Num()!=2||Mesh->GetFName()!=FName(TEXT("SkeletalMesh"))||
           Path(Mesh)!=Path(Owner)+TEXT(".SkeletalMesh"))
        {Out.Gap(TEXT("RIG_R03_ROSTER_OR_ORIGINAL_PATH"));return Out.Finish();}
        int32 OriginalCount=0,AccessoryCount=0;
        for(USkeletalMeshComponent* Candidate:Meshes)
        {
            if(!ExactClass(Candidate,TEXT("/Script/Engine.SkeletalMeshComponent"))||
               Candidate->GetOwner()!=Owner||Candidate->GetWorld()!=W)
            {Out.Gap(TEXT("RIG_R03_ROSTER_OWNER_CLASS_WORLD"));return Out.Finish();}
            const bool bOriginal=Candidate==Mesh;
            if(bOriginal)++OriginalCount;
            else
            {
                ++AccessoryCount;
                // This is the exact observed backpack mesh and animation
                // class, not an arbitrary non-original component. Runtime
                // object suffix is a bounded numeric instance identity.
                const FString Name=Candidate->GetName(),Prefix=TEXT("SkeletalMeshComponent_");
                const FString Suffix=Name.StartsWith(Prefix,ESearchCase::CaseSensitive)?Name.RightChop(Prefix.Len()):FString();
                bool bNumeric=!Suffix.IsEmpty()&&Suffix.Len()<=10;
                for(TCHAR Ch:Suffix)bNumeric&=Ch>=TEXT('0')&&Ch<=TEXT('9');
                USkeletalMesh* AccessoryMesh=Candidate->GetSkeletalMeshAsset();
                if(!bNumeric||Path(Candidate)!=Path(Owner)+TEXT(".")+Name||
                   Path(AccessoryMesh)!=TEXT("/AST_InventorySystem/Acces/SKM_Backpack.SKM_Backpack")||
                   !IsValid(AccessoryMesh)||!IsValid(AccessoryMesh->GetSkeleton())||
                   AccessoryMesh->GetSkeleton()->GetFName()!=FName(TEXT("SKM_Backpack_Skeleton"))||
                   !IsValid(AccessoryMesh->GetPhysicsAsset())||
                   AccessoryMesh->GetPhysicsAsset()->GetFName()!=FName(TEXT("SKM_Backpack_PhysicsAsset"))||
                   Candidate->GetPhysicsAsset()!=AccessoryMesh->GetPhysicsAsset()||
                   !Candidate->GetAnimInstance()||
                   Path(Candidate->GetAnimInstance()->GetClass())!=TEXT("/AST_InventorySystem/Acces/BackpackABP.BackpackABP_C"))
                {Out.Gap(TEXT("RIG_R03_UNREVIEWED_ACCESSORY"));return Out.Finish();}
            }
            J Entry=Obj();
            Entry->SetStringField(TEXT("role"),bOriginal?TEXT("ORIGINAL"):TEXT("OBSERVED_BACKPACK_EXCLUDED"));
            Entry->SetStringField(TEXT("path"),Path(Candidate));
            Entry->SetStringField(TEXT("owner"),Path(Candidate->GetOwner()));
            Entry->SetStringField(TEXT("class"),Path(Candidate->GetClass()));
            Entry->SetStringField(TEXT("mesh"),Path(Candidate->GetSkeletalMeshAsset()));
            Entry->SetStringField(TEXT("skeleton"),Path(Candidate->GetSkeletalMeshAsset()->GetSkeleton()));
            Entry->SetStringField(TEXT("physicsAsset"),Path(Candidate->GetPhysicsAsset()));
            Entry->SetStringField(TEXT("animClass"),Path(Candidate->GetAnimInstance()->GetClass()));
            Entry->SetBoolField(TEXT("registered"),Candidate->IsRegistered());
            Entry->SetBoolField(TEXT("begunPlay"),Candidate->HasBegunPlay());
            Entry->SetBoolField(TEXT("physicalReadSelected"),bOriginal);
            RigRoster.Add(O(Entry));
        }
        if(OriginalCount!=1||AccessoryCount!=1){Out.Gap(TEXT("RIG_R03_ROSTER_CARDINALITY"));return Out.Finish();}
    }
    else if(Meshes.Num()!=1||Meshes[0]!=Mesh){Out.Gap(TEXT("AMBIGUOUS_SKELETAL_COMPONENT"));return Out.Finish();}
    int32 Count=0;for(TActorIterator<AActor> It(W);It;++It)Count+=ExactClass(*It,RigClass)?1:0;
    if(Count!=1){Out.Gap(TEXT("AMBIGUOUS_RIG_ACTOR"));return Out.Finish();}
    UPhysicsAsset* Asset=Mesh->GetPhysicsAsset();
    if(Path(Asset)!=RigAsset||Asset->SkeletalBodySetups.Num()!=23||Asset->ConstraintSetup.Num()!=22)
    {Out.Gap(TEXT("RIG_EFFECTIVE_ASSET_OR_COUNTS"));return Out.Finish();}
    Out.Root->SetStringField(TEXT("world"),Path(W));Out.Root->SetStringField(TEXT("role"),TEXT("authority_sp"));
    Out.Root->SetStringField(TEXT("pawn"),Path(Owner));Out.Root->SetStringField(TEXT("mesh_component"),Path(Mesh));
    Out.Root->SetStringField(TEXT("physics_asset"),Path(Asset));
    Out.Root->SetStringField(TEXT("mesh"),Path(Mesh->GetSkeletalMeshAsset()));Out.Root->SetStringField(TEXT("skeleton"),RigSkeleton);
    Out.Root->SetStringField(TEXT("mesh_template_verified"),RigTemplate);Out.Root->SetStringField(TEXT("animation_class"),RigAnimClass);
    if(bRosterR03)
    {
        Out.Root->SetStringField(TEXT("rig_roster_scope"),TEXT("R03_ORIGINAL_PLUS_ONE_KNOWN_ACCESSORY"));
        Out.Root->SetArrayField(TEXT("rig_component_roster"),RigRoster);
        // No accessory actor/shape/contact or effective weld/suppression
        // admission. Keep the existing 23 original bodies and separate capsule.
        Out.Root->SetBoolField(TEXT("rig_accessory_measurement_excluded"),true);
        Out.Root->SetBoolField(TEXT("rig_accessory_physical_independence_proven"),false);
    }
    TArray<Slot> Slots;A Pose;TArray<int32> Indices;
    for(const TCHAR* Bone:Bones)
    {
        const FName Key(Bone);const int32 Index=Asset->FindBodyIndex(Key);
        const int32 RenderIndex=Mesh->GetBoneIndex(Key);
        if(Index<0||Index>=23||Indices.Contains(Index)||RenderIndex<0||!AddSlot(Slots,Mesh,Key,Bone,true,Out))
        {Out.Gap(TEXT("RIG_BONE_IDENTITY"));return Out.Finish();}
        Indices.Add(Index);
        const TCHAR* ExpectedSetup=ExpectedRigSetup(Key);
        if(!ExpectedSetup||!IsValid(Asset->SkeletalBodySetups[Index])||
           Asset->SkeletalBodySetups[Index]->GetFName()!=FName(ExpectedSetup)||
           Slots.Last().SetupPath!=Path(Asset->SkeletalBodySetups[Index])||
           Slots.Last().SetupPath!=Path(Asset)+TEXT(":")+ExpectedSetup)
        {
            Out.Gap(FString(TEXT("RIG_BODY_SETUP_IDENTITY:"))+Bone);
            Slots.Last().bReadPhysical=false;Slots.Last().PhysicalGap=TEXT("RIG_BODY_SETUP_IDENTITY");
        }
        J R=Obj();R->SetStringField(TEXT("bone"),Bone);Transform(R,TEXT("rendered_world"),Mesh->GetBoneTransform(RenderIndex));Pose.Add(O(R));
    }
    Out.Root->SetArrayField(TEXT("rendered_pose"),Pose);
    // Capsule is separately identified, never counted in 23 skeletal bodies.
    TArray<UCapsuleComponent*> Capsules;Owner->GetComponents<UCapsuleComponent>(Capsules);
    auto* Capsule=Capsules.Num()==1?Capsules[0]:nullptr;
    if(!Capsule||!ExactClass(Capsule,TEXT("/Script/Engine.CapsuleComponent")))Out.Gap(TEXT("RIG_CAPSULE_UNRESOLVED"));
    else AddSlot(Slots,Capsule,NAME_None,TEXT("capsule"),false,Out);
    ReadComponentsAndBodies(W,Slots,Out);
    J Control=Obj();Number(Control,TEXT("pelvis_get_bone_mass_unscaled_kg"),Mesh->GetBoneMass(FName(TEXT("pelvis")),false));
    Out.Root->SetObjectField(TEXT("positive_control_separate_read"),Control);
    TSet<int32> JIndices;
    for(const JointKey& Key:RigJoints)
    {
        const int32 Index=Asset->FindConstraintIndex(FName(Key.Name));
        if(Index<0||Index>=22||JIndices.Contains(Index)||!IsValid(Asset->ConstraintSetup[Index])||
           Asset->ConstraintSetup[Index]->GetFName()!=FName(Key.Template))
        {Out.Gap(FString(TEXT("RIG_TEMPLATE_IDENTITY:"))+Key.Template);continue;}
        JIndices.Add(Index);
        auto* Instance=Mesh->GetConstraintInstanceByIndex(uint32(Index));
        if(!Instance||Instance->JointName!=FName(Key.Name)||Instance->ConstraintBone1!=FName(Key.Child)||Instance->ConstraintBone2!=FName(Key.Parent))
        {Out.Gap(FString(TEXT("RIG_LIVE_CONSTRAINT_IDENTITY:"))+Key.Template);continue;}
        ReadJoint(Instance,Key.Template,Key.Child,Key.Parent,W,Slots,Out);
    }
    // PhysicsAsset table is asset policy, not the live solver pair-ignore table.
    A PairRows;
    for(int32 A0=0;A0<23;++A0)for(int32 B0=A0+1;B0<23;++B0)
    {
        J Q=Obj();Q->SetStringField(TEXT("a"),Bones[A0]);Q->SetStringField(TEXT("b"),Bones[B0]);
        const bool* Disabled=Asset->CollisionDisableTable.Find(FRigidBodyIndexPair(Indices[A0],Indices[B0]));
        Q->SetBoolField(TEXT("asset_disable_entry_present"),Disabled!=nullptr);
        if(Disabled)Q->SetBoolField(TEXT("asset_disable_entry"),*Disabled);
        PairRows.Add(O(Q));
    }
    Out.Root->SetArrayField(TEXT("authored_pair_policy_not_solver"),PairRows);
    if(UAnimInstance* Anim=Mesh->GetAnimInstance())
    {
        J Q=Obj();Q->SetStringField(TEXT("anim_instance_class"),Path(Anim->GetClass()));
        if(UAnimMontage* Montage=Anim->GetCurrentActiveMontage())
        {
            // No arbitrary montage paths/actions: exact chooser row and
            // asset mapping not yet reviewed for live capture.
            Q->SetBoolField(TEXT("some_active_montage"),true);
            Q->SetStringField(TEXT("action_status"),TEXT("UNAVAILABLE_NOT_WHITELISTED"));
        }
        Q->SetBoolField(TEXT("unique_action_or_root_motion_proven"),false);
        Out.Root->SetObjectField(TEXT("presentation_metadata"),Q);
    }
    Out.Gap(TEXT("LIVE_PAIR_SUPPRESSION_ACTION_AND_SOLVER_CLOCK_UNVERIFIED"));
    Out.Gap(TEXT("SHAPE_MATERIAL_EXACT_DIMENSIONS_AND_ACTIVE_PROFILE_NAME_UNAVAILABLE"));
    return Out.Finish();
}
