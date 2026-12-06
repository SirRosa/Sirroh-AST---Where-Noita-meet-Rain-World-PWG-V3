// GP020-RIG-GAMEPLAY-BRIDGE-02: opt-in real original-pawn preparation,
// called only by existing authority common domain at a completed boundary.
// No new world, step, force, collision/pose setter or ownership mutation.
// The portable three-box RigBoundary::enterRig is deliberately NOT called.
#pragma once
#include "RigPlan32.h"
#include "RigPolicy32.h"
#include "RigDesignedPlanar32.h"
#include "RigDesignedOwner32.h"
#include <box2d/constants.h>
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimInstance.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "Physics/Experimental/PhysicsUserData_Chaos.h"
#include "Physics/PhysicsInterfaceCore.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "Chaos/ImplicitObject.h"
#include "Chaos/Sphere.h"
#include "Chaos/Capsule.h"
#include "Chaos/Box.h"
#include "Chaos/ImplicitObjectTransformed.h"
#include "Chaos/ShapeInstance.h"
#include "Chaos/PhysicalMaterials.h"
#include "Chaos/Defines.h"
#include "Chaos/Collision/CollisionFilter.h"
#include "Chaos/CollisionFilterData.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "Chaos/PBDJointConstraintData.h"
#include "Chaos/PBDJointConstraintUtilities.h"
#include "PBDRigidsSolver.h"
#include "PhysicsProxy/JointConstraintProxy.h"
#include "Chaos/PBDJointConstraints.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Framework/Threading.h"
#include "Containers/Queue.h"

namespace PWGv3RigPrepare02 {
constexpr const TCHAR* PawnClass=TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C");
constexpr const TCHAR* MeshPath=TEXT("/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin.SKM_UEFN_Mannequin");
constexpr const TCHAR* AssetPath=TEXT("/Game/Characters/UEFN_Mannequin/Rigs/PA_UEFN_Mannequin.PA_UEFN_Mannequin");
constexpr const TCHAR* SkeletonPath=TEXT("/Game/Characters/UEFN_Mannequin/Meshes/SK_UEFN_Mannequin.SK_UEFN_Mannequin");
constexpr const TCHAR* AnimPath=TEXT("/Game/Blueprints/SandboxCharacter_Mover_ABP.SandboxCharacter_Mover_ABP_C");
constexpr const TCHAR* TemplatePath=TEXT("/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C:SkeletalMesh_GEN_VARIABLE");
// Exact identity roster from linked GP020Measurement source, not a stand-in.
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
static_assert(UE_ARRAY_COUNT(Bones)==23&&UE_ARRAY_COUNT(RigJoints)==22);
inline FString Path(const UObject* O){return IsValid(O)?O->GetPathName():FString();}
inline bool Finite(const FVector& V){return FMath::IsFinite(V.X)&&FMath::IsFinite(V.Y)&&FMath::IsFinite(V.Z);}
inline bool ValidTransform(const FTransform& T){
    return !T.ContainsNaN()&&T.GetRotation().IsNormalized()&&Finite(T.GetScale3D())&&
        T.GetScale3D().X>0&&T.GetScale3D().Y>0&&T.GetScale3D().Z>0;
}
// Value-only X/Z descriptor candidate; never a collision admission.
// World-X/Z aligned reference axes at this capture: local offsets are relative
// to the actual measured COM, before any 2D motion. A future owner must choose
// the exact realization and verify material/effective pair/limit contracts.
// Source-side material value receipt from the actual shape handle's GT
// query mirror, not a proof of the prospective PT effective material.
// Never persist the native pointer or silently use fallback defaults.
struct FXZSourceMaterial{
    uint32 PackedHandle=0;
    double Friction=0,StaticFriction=0,Restitution=0,Density=0;
    double LinearDrag=0,AngularDrag=0,BaseImpulse=0,SoftThickness=0;
    int32 FrictionMode=INDEX_NONE,RestitutionMode=INDEX_NONE,SoftMode=INDEX_NONE;
};
inline TOptional<FXZSourceMaterial> ReadSourceMaterial(const FPhysicsShapeHandle& Shape,
                      const Chaos::FPBDRigidsSolver& Solver,FString& Gap){
    auto Fail=[&](const TCHAR* Why)->TOptional<FXZSourceMaterial>{Gap=Why;return {};};
    if(!IsInGameThread()||!Shape.IsValid())return Fail(TEXT("SOURCE_MATERIAL_WRONG_CONTEXT"));
    const auto& Handles=Shape.Shape->GetMaterials();
    if(Handles.Num()!=1||!Shape.Shape->GetMaterialMasks().IsEmpty()||
       !Shape.Shape->GetMaterialMaskMaps().IsEmpty()||!Shape.Shape->GetMaterialMaskMapMaterials().IsEmpty())
        return Fail(TEXT("SOURCE_MATERIAL_AMBIGUOUS_OR_MASKED"));
    const auto& H=Handles[0].InnerHandle;
    if(!H.IsValid())return Fail(TEXT("SOURCE_MATERIAL_HANDLE_INVALID"));
    // Same solver query mirror used by UE's GetMaterialFromInternalFaceIndex.
    const auto* M=Solver.GetQueryMaterials_External().Get(H);
    if(!M)return Fail(TEXT("SOURCE_MATERIAL_QUERY_MIRROR_MISSING"));
    using E=Chaos::FChaosPhysicsMaterial::ECombineMode;
    auto Known=[](E Mode){return Mode==E::Avg||Mode==E::Min||Mode==E::Multiply||Mode==E::Max;};
    using S=Chaos::EChaosPhysicsMaterialSoftCollisionMode;
    if(!Known(M->FrictionCombineMode)||!Known(M->RestitutionCombineMode)||
       (M->SoftCollisionMode!=S::None&&M->SoftCollisionMode!=S::RelativeThickness&&M->SoftCollisionMode!=S::AbsoluteThickness))
        return Fail(TEXT("SOURCE_MATERIAL_UNKNOWN_MODE"));
    for(double V:{double(M->Friction),double(M->StaticFriction),double(M->Restitution),double(M->Density),
                  double(M->LinearEtherDrag),double(M->AngularEtherDrag),double(M->BaseFrictionImpulse),double(M->SoftCollisionThickness)})
        if(!FMath::IsFinite(V)||V<0)return Fail(TEXT("SOURCE_MATERIAL_INVALID_VALUE"));
    FXZSourceMaterial R;R.PackedHandle=H.AsUint();
    R.Friction=M->Friction;R.StaticFriction=M->StaticFriction;R.Restitution=M->Restitution;R.Density=M->Density;
    R.LinearDrag=M->LinearEtherDrag;R.AngularDrag=M->AngularEtherDrag;R.BaseImpulse=M->BaseFrictionImpulse;
    R.SoftThickness=M->SoftCollisionThickness;R.FrictionMode=int32(M->FrictionCombineMode);
    R.RestitutionMode=int32(M->RestitutionCombineMode);R.SoftMode=int32(M->SoftCollisionMode);
    Gap=TEXT("SOURCE_MATERIAL_GT_QUERY_MIRROR_ONLY");return R;
}
struct FXZShape{
    int32 NativeIndex=INDEX_NONE,LeafType=INDEX_NONE;
    TArray<FTransform> Wrappers; // outer -> inner, rigid only
    TArray<FVector2D> CoreCm; // projected point/segment/CCW convex core, relative to COM
    TArray<FVector> HandLLocalCore49; // authored four native Box core corners, actor-local; opt-in original hand_l only
    TArray<FVector> HandRLocalCore67; // actual hand_r leaf support corners in actor-local frame
    double RadiusCm=0;
    Chaos::Filter::FShapeFilterData Filter;
    bool bSimulation=false,bQuery=false,bProbe=false,bNativeSimEligible=false;
    int32 MaterialCount=0;
    TOptional<FXZSourceMaterial> SourceMaterial;FString MaterialGap=TEXT("SOURCE_MATERIAL_NOT_READ");
};
struct FXZBody{
    FName Bone;int32 AssetIndex=INDEX_NONE;
    FTransform BodyWorld,MassWorld,MassLocal;
    FVector2D CenterCm,VelocityCmS;
    double MassKg=0,InertiaKgM2=0,OmegaRadS=0;
    bool bKinematicAtCapture=false;
    TArray<FXZShape> Shapes;
};
// Source-side joint constraints from the actual GT native joint settings.
// Keep named angular axes, not a guessed mapping of vector indices.
// This receipt is not a prospective PT constraint/solver equivalence.
struct FXZJointSourceLimits{
    int32 Linear[3]{INDEX_NONE,INDEX_NONE,INDEX_NONE};
    int32 Twist=INDEX_NONE,Swing1=INDEX_NONE,Swing2=INDEX_NONE;
    double LinearLimitNative=0,TwistRad=0,Swing1Rad=0,Swing2Rad=0;
    uint32 LinearDriveMask=0,AngularDriveMask=0;
    bool bSoftLinear=false,bSoftTwist=false,bSoftSwing=false;
    bool bProjection=false,bShock=false,bMassConditioning=false,bLinearSolver=false;
    double Stiffness=0,ParentInvMassScale=0,LinearBreakForce=0,AngularBreakTorque=0;
    double LinearPlasticityLimit=0,AngularPlasticityLimit=0,ContactTransferScale=0;
    FVector SoftStiffness=FVector::ZeroVector,SoftDamping=FVector::ZeroVector;
    FVector Restitution=FVector::ZeroVector,ContactDistance=FVector::ZeroVector;
};
inline TOptional<FXZJointSourceLimits> ReadJointSourceLimits(const Chaos::FPBDJointSettings& S,FString& Gap){
    auto Fail=[&](const TCHAR* Why)->TOptional<FXZJointSourceLimits>{Gap=Why;return {};};
    using E=Chaos::EJointMotionType;using I=Chaos::EJointAngularConstraintIndex;
    auto Known=[](E M){return M==E::Free||M==E::Limited||M==E::Locked;};
    FXZJointSourceLimits R;
    for(int32 Axis=0;Axis<3;++Axis){
        if(!Known(S.LinearMotionTypes[Axis]))return Fail(TEXT("JOINT_SOURCE_UNKNOWN_LINEAR_MODE"));
        R.Linear[Axis]=int32(S.LinearMotionTypes[Axis]);
        if(S.bLinearPositionDriveEnabled[Axis])R.LinearDriveMask|=1u<<Axis;
        if(S.bLinearVelocityDriveEnabled[Axis])R.LinearDriveMask|=1u<<(Axis+3);
    }
    const auto T=S.AngularMotionTypes[int32(I::Twist)],A=S.AngularMotionTypes[int32(I::Swing1)],
        B=S.AngularMotionTypes[int32(I::Swing2)];
    if(!Known(T)||!Known(A)||!Known(B))return Fail(TEXT("JOINT_SOURCE_UNKNOWN_ANGULAR_MODE"));
    R.Twist=int32(T);R.Swing1=int32(A);R.Swing2=int32(B);
    R.LinearLimitNative=S.LinearLimit;R.TwistRad=S.AngularLimits[int32(I::Twist)];
    R.Swing1Rad=S.AngularLimits[int32(I::Swing1)];R.Swing2Rad=S.AngularLimits[int32(I::Swing2)];
    if(!FMath::IsFinite(R.LinearLimitNative)||!FMath::IsFinite(R.TwistRad)||
       !FMath::IsFinite(R.Swing1Rad)||!FMath::IsFinite(R.Swing2Rad))
        return Fail(TEXT("JOINT_SOURCE_NONFINITE_LIMIT"));
    for(int32 Axis=0;Axis<3;++Axis)
        if(R.Linear[Axis]==int32(E::Limited)&&R.LinearLimitNative<0)
            return Fail(TEXT("JOINT_SOURCE_NEGATIVE_ACTIVE_LINEAR_LIMIT"));
    if((T==E::Limited&&R.TwistRad<0)||(A==E::Limited&&R.Swing1Rad<0)||(B==E::Limited&&R.Swing2Rad<0))
        return Fail(TEXT("JOINT_SOURCE_NEGATIVE_ACTIVE_ANGULAR_LIMIT"));
    R.AngularDriveMask=(S.bAngularSLerpPositionDriveEnabled?1u:0u)|(S.bAngularSLerpVelocityDriveEnabled?2u:0u)|
        (S.bAngularTwistPositionDriveEnabled?4u:0u)|(S.bAngularTwistVelocityDriveEnabled?8u:0u)|
        (S.bAngularSwingPositionDriveEnabled?16u:0u)|(S.bAngularSwingVelocityDriveEnabled?32u:0u);
    R.bSoftLinear=S.bSoftLinearLimitsEnabled;R.bSoftTwist=S.bSoftTwistLimitsEnabled;R.bSoftSwing=S.bSoftSwingLimitsEnabled;
    R.bProjection=S.bProjectionEnabled;R.bShock=S.bShockPropagationEnabled;
    R.bMassConditioning=S.bMassConditioningEnabled;R.bLinearSolver=S.bUseLinearSolver;
    R.Stiffness=S.Stiffness;R.ParentInvMassScale=S.ParentInvMassScale;
    R.LinearBreakForce=S.LinearBreakForce;R.AngularBreakTorque=S.AngularBreakTorque;
    R.LinearPlasticityLimit=S.LinearPlasticityLimit;R.AngularPlasticityLimit=S.AngularPlasticityLimit;
    R.ContactTransferScale=S.ContactTransferScale;
    R.SoftStiffness=FVector(S.SoftLinearStiffness,S.SoftTwistStiffness,S.SoftSwingStiffness);
    R.SoftDamping=FVector(S.SoftLinearDamping,S.SoftTwistDamping,S.SoftSwingDamping);
    R.Restitution=FVector(S.LinearRestitution,S.TwistRestitution,S.SwingRestitution);
    R.ContactDistance=FVector(S.LinearContactDistance,S.TwistContactDistance,S.SwingContactDistance);
    // Keep break/plasticity sentinel values exactly as supplied; no
    // interpretation of disabled sentinels or solver-wide override settings.
    if(!FMath::IsFinite(R.Stiffness)||!FMath::IsFinite(R.ParentInvMassScale)||
       !FMath::IsFinite(R.ContactTransferScale)||!Finite(R.SoftStiffness)||!Finite(R.SoftDamping)||
       !Finite(R.Restitution)||!Finite(R.ContactDistance))
        return Fail(TEXT("JOINT_SOURCE_NONFINITE_RESPONSE"));
    Gap=TEXT("JOINT_SOURCE_GT_SETTINGS_ONLY");return R;
}
// Geometric revolute fields only. Valid for the documented owner convention
// (body origin at measured COM and angle zero in captured world X/Z axes).
// Not a complete b2JointDef, material permit, or dynamic equivalence.
struct FXZRevoluteGeometry{
    b2Transform LocalA{},LocalB{};
    bool bEnableLimit=false;
    float Lower=0,Upper=0;
    double NativeTwistRad=0;
};
struct FXZJoint{
    FName Name,Child,Parent;int32 AssetIndex=INDEX_NONE;
    FTransform NativeA,NativeB,WorldA,WorldB;
    FVector2D LocalAnchorA,LocalAnchorB; // COM relative, captured world X/Z axes
    FVector RawAngularLimitsRad;
    bool bNativeCollisionEnabled=false;
    TOptional<FXZJointSourceLimits> SourceLimits;
    FString SourceLimitGap=TEXT("JOINT_SOURCE_NOT_READ");
    TOptional<FXZRevoluteGeometry> RevoluteGeometry;
    FString RevoluteGap=TEXT("JOINT_REVOLUTE_NOT_MAPPED");
};
struct FXZPair{
    int32 BodyA=INDEX_NONE,BodyB=INDEX_NONE,ShapeA=INDEX_NONE,ShapeB=INDEX_NONE;
    bool bAssetAllows=false,bNativeJointAllows=false,bNativeShapeEligible=false;
    Chaos::Filter::ENarrowFilterResult NativeNarrow=Chaos::Filter::ENarrowFilterResult::None;
    // Intentionally NOT a solver collision decision. Runtime ignore manager,
    // groups, probes/modifiers and post-handoff shape state are not certified.
};
struct FXZOwnerDraft{
    d32::p3::Stamp Stamp{};d32::Key Capsule{};
    FString Pawn,Mesh,World;
    int32 NativeFrame=INDEX_NONE;
    TArray<FXZBody> Bodies;TArray<FXZJoint> Joints;TArray<FXZPair> Pairs;
    double MassKg=0;FVector2D CenterCm,LinearMomentumKgCmS;
    // No ready/admission boolean. This is measured geometry + policy inputs,
    // not effective active-rig pair policy, material or projected joint limits.
};
inline FVector2D XZ(const FVector& V){return FVector2D(V.X,V.Z);}
inline bool Rigid(const FTransform& T){
    return ValidTransform(T)&&T.GetScale3D().Equals(FVector::OneVector,0.0);
}
// Exact convex hull of projected native box core vertices. No invented
// extents or radius; reject degenerate/numerically unresolved polygons.
inline bool BoxCoreHull(TArray<FVector2D>& P){
    if(P.Num()!=8)return false;
    P.Sort([](const FVector2D& A,const FVector2D& B){return A.X<B.X||(A.X==B.X&&A.Y<B.Y);});
    TArray<FVector2D> Unique;
    for(const auto& V:P)if(Unique.IsEmpty()||Unique.Last()!=V)Unique.Add(V);
    if(Unique.Num()<3)return false;
    auto Cross=[](const FVector2D& A,const FVector2D& B,const FVector2D& C){
        return (B.X-A.X)*(C.Y-A.Y)-(B.Y-A.Y)*(C.X-A.X);
    };
    TArray<FVector2D> Lower,Upper;
    auto Push=[&](TArray<FVector2D>& H,const FVector2D& V){
        while(H.Num()>=2){
            const double Turn=Cross(H[H.Num()-2],H.Last(),V);
            if(!FMath::IsFinite(Turn))return false;
            if(Turn>0)break;
            H.Pop(EAllowShrinking::No);
        }
        H.Add(V);return true;
    };
    for(const auto& V:Unique)if(!Push(Lower,V))return false;
    for(int32 I=Unique.Num()-1;I>=0;--I)if(!Push(Upper,Unique[I]))return false;
    if(Lower.Num()<2||Upper.Num()<2)return false;
    Lower.Pop(EAllowShrinking::No);Upper.Pop(EAllowShrinking::No);
    Lower.Append(Upper);
    if(Lower.Num()<3||Lower.Num()>8)return false;
    for(int32 I=0;I<Lower.Num();++I){
        const double Turn=Cross(Lower[I],Lower[(I+1)%Lower.Num()],Lower[(I+2)%Lower.Num()]);
        if(!FMath::IsFinite(Turn)||Turn<=0)return false;
    }
    P=MoveTemp(Lower);return true;
}
// Native geometry is already in actor-local space including wrappers.
// PhysicsInterface::GetLocalTransform returns the outer wrapper itself;
// applying it again would double-transform the shape.
inline bool ReadShapeXZ(const FPhysicsShapeHandle& Shape,const FTransform& BodyWorld,
                        const FTransform& MassWorld,const Chaos::FPBDRigidsSolver& Solver,FXZShape& Out,FString& Gap,bool bHandLQuad49Source,bool bHandRQuad67Source){
    auto Fail=[&](const TCHAR* Why){Gap=Why;return false;};
    if(!Shape.IsValid()||!Rigid(BodyWorld)||!Rigid(MassWorld))
        return Fail(TEXT("XZ_SHAPE_OR_BODY_FRAME"));
    Out.NativeIndex=Shape.Shape->GetShapeIndex();
    Out.Filter=FPhysicsInterface::GetShapeFilterData(Shape);
    Out.bSimulation=Shape.Shape->GetSimEnabled();Out.bQuery=Shape.Shape->GetQueryEnabled();
    Out.bProbe=Shape.Shape->GetIsProbe();Out.MaterialCount=Shape.Shape->GetMaterials().Num();
    if(Out.NativeIndex<0||!Out.Filter.IsValid()||!Out.Filter.IsSimValid()||
       Out.Filter.GetCollisionChannelIndex()>=64)
        return Fail(TEXT("XZ_UNKNOWN_SHAPE_FILTER_OR_INDEX"));
    const Chaos::FImplicitObject* Leaf=&Shape.GetGeometry();
    for(int32 Depth=0;Leaf&&Leaf->GetType()==Chaos::ImplicitObjectType::Transformed;++Depth){
        if(Depth>=4)return Fail(TEXT("XZ_WRAPPER_DEPTH"));
        const auto* Wrapper=Leaf->GetObject<Chaos::FImplicitObjectTransformed>();
        if(!Wrapper)return Fail(TEXT("XZ_WRAPPER_TYPE"));
        const FTransform T=Wrapper->GetTransform();
        if(!Rigid(T))return Fail(TEXT("XZ_NONRIGID_WRAPPER"));
        Out.Wrappers.Add(T);Leaf=Wrapper->GetTransformedObject();
    }
    if(!Leaf)return Fail(TEXT("XZ_MISSING_LEAF"));
    Out.LeafType=int32(Leaf->GetType());
    // Exact orthogonal projection of sphere / spherocylinder. Never use
    // generic bounds as geometry, never flatten before applying 3D transforms.
    TArray<FVector> Points;bool bBox=false;
    if(const auto* S=Leaf->GetObject<Chaos::FSphere>()){
        Points.Add(FVector(S->GetCenterf()));Out.RadiusCm=S->GetRadiusf();
    }else if(const auto* C=Leaf->GetObject<Chaos::FCapsule>()){
        Points.Add(FVector(C->GetX1f()));Points.Add(FVector(C->GetX2f()));Out.RadiusCm=C->GetRadiusf();
    }else if(const auto* B=Leaf->GetObject<Chaos::TBox<Chaos::FReal,3>>()){
        // CP32 hand_l: actual Chaos Box, not a generic bounding box.
        // TBox::SupportCore uses the actual inward margin on each face.
        // Orthogonal projection commutes with the spherical margin:
        // hull of projected core corners, swept by the native margin.
        bBox=true;Out.RadiusCm=B->GetMarginf();
        const FVector Min(B->Min()),Max(B->Max());
        if(!Finite(Min)||!Finite(Max)||!FMath::IsFinite(Out.RadiusCm)||Out.RadiusCm<0||
           Max.X-Min.X<=2*Out.RadiusCm||Max.Y-Min.Y<=2*Out.RadiusCm||Max.Z-Min.Z<=2*Out.RadiusCm)
            return Fail(TEXT("XZ_INVALID_OR_DEGENERATE_BOX_CORE"));
        for(int32 X=-1;X<=1;X+=2)for(int32 Y=-1;Y<=1;Y+=2)for(int32 Z=-1;Z<=1;Z+=2){
            int32 Vertex=INDEX_NONE;
            const auto Point=B->SupportCore(Chaos::FVec3(X,Y,Z),Out.RadiusCm,nullptr,Vertex);
            if(Vertex<0||Vertex>=8)return Fail(TEXT("XZ_BOX_CORE_VERTEX"));
            Points.Add(FVector(Point));
        }
    }else return Fail(TEXT("XZ_UNSUPPORTED_NATIVE_LEAF_OR_SCALE"));
    if(!FMath::IsFinite(Out.RadiusCm)||Out.RadiusCm<0||(!bBox&&Out.RadiusCm==0))
        return Fail(TEXT("XZ_INVALID_NATIVE_RADIUS"));
    // DEC001: explicitly authored diagonal section of the original bare hand_l Box.
    // SupportCore iteration above is (-/+X,-/+Y,-/+Z); these fixed sign
    // corners are CP49's [0,1,3,4] in local geometry, not an arbitrary hull decimator.
    // Capture only under the verified original asset/body/shape binding in Prepare.
    if(bHandLQuad49Source&&bBox&&Out.NativeIndex==0&&Out.Wrappers.IsEmpty()&&Points.Num()==8){
        for(int32 I:{1,5,6,2})Out.HandLLocalCore49.Add(Points[I]);
    }
    if(bHandRQuad67Source&&bBox&&Out.NativeIndex==0&&Points.Num()==8){
        // Identical rigid wrapper order as the full source projection below.
        // Store actor-local corners, not leaf-space coordinates.
        for(FVector P:Points){
            for(int32 I=Out.Wrappers.Num()-1;I>=0;--I)P=Out.Wrappers[I].TransformPositionNoScale(P);
            if(!Finite(P))return Fail(TEXT("HAND_R67_WRAPPED_POINT"));
            Out.HandRLocalCore67.Add(P);
        }
    }
    for(FVector P:Points){
        if(!Finite(P))return Fail(TEXT("XZ_INVALID_NATIVE_POINT"));
        for(int32 I=Out.Wrappers.Num()-1;I>=0;--I)P=Out.Wrappers[I].TransformPositionNoScale(P);
        P=BodyWorld.TransformPositionNoScale(P)-MassWorld.GetTranslation();
        if(!Finite(P))return Fail(TEXT("XZ_INVALID_PROJECTED_POINT"));
        Out.CoreCm.Add(XZ(P));
    }
    // A projected capsule parallel to Y is exactly a disk, not a box.
    if(bBox){if(!BoxCoreHull(Out.CoreCm))return Fail(TEXT("XZ_BOX_PROJECTED_CORE_DEGENERATE"));}
    else if(Out.CoreCm.Num()==2&&Out.CoreCm[0]==Out.CoreCm[1])Out.CoreCm.SetNum(1);
    Out.bNativeSimEligible=Chaos::DoCollide(Leaf->GetType(),Shape.Shape);
    Out.SourceMaterial=ReadSourceMaterial(Shape,Solver,Out.MaterialGap);
    return true;
}

struct FShapeRow{
    int32 Type=0,ImplicitType=0;FTransform WrapperLocal;FVector Min,Max;
    bool bSimulation=false,bQuery=false,bFilterValid=false,bSimFilterValid=false;
    uint64 BlockMask=0,OverlapMask=0;int32 Channel=0;
    int32 NativeIndex=INDEX_NONE;TOptional<FXZShape> Projected;FString ProjectionGap;
};
// CP40 witness is diagnostic only; no native pointer escapes the scene read.
inline FString WitnessTransform27(const FTransform& T){
    if(!ValidTransform(T))return TEXT("NA");
    const auto P=T.GetTranslation(),S=T.GetScale3D();const auto Q=T.GetRotation();
    return FString::Printf(TEXT("%.17g,%.17g,%.17g;%.17g,%.17g,%.17g,%.17g;%.17g,%.17g,%.17g"),
        double(P.X),double(P.Y),double(P.Z),double(Q.X),double(Q.Y),double(Q.Z),double(Q.W),
        double(S.X),double(S.Y),double(S.Z));
}
// Skeleton asset rest pose is separate from the actual captured COM-world
// reference. Never substitute it for the native body/connector transform.
inline FString WitnessAssetRest27(const USkeletalMesh& Mesh,FName Bone){
    const auto& Sk=Mesh.GetRefSkeleton();const auto& Ref=Sk.GetRefBonePose();
    int32 I=Sk.FindBoneIndex(Bone);if(!Ref.IsValidIndex(I))return TEXT("NA");
    FTransform T=Ref[I];
    for(int32 N=0;N<Ref.Num();++N){
        const int32 Parent=Sk.GetParentIndex(I);
        if(Parent==INDEX_NONE)return WitnessTransform27(T);
        if(!Ref.IsValidIndex(Parent)||Parent>=I)return TEXT("NA");
        T=T*Ref[Parent];I=Parent;
    }
    return TEXT("NA");
}
inline bool WitnessQuietSolver27(const Chaos::FPBDRigidsSolver& Solver){
    // Engine single-thread dispatch is inline; never use a GT scene read
    // as a PT fence for TaskGraph/DedicatedThread. No wait or mode setter.
    return IsInGameThread()&&Solver.GetThreadingMode()==Chaos::EThreadingModeTemp::SingleThread&&
        !Solver.IsGameThreadFrozen()&&!Solver.IsShuttingDown()&&Solver.IsPendingTasksComplete()&&
        !Solver.AreAnyTasksPending()&&!static_cast<const Chaos::FPhysicsSolverBase&>(Solver).IsResimming();
}
inline FString WitnessSoftSource27(const Chaos::FPBDJointSettings& J){
    using E=Chaos::EJointForceMode;using I=Chaos::EJointAngularConstraintIndex;
    const double TS=J.SoftTwistStiffness,TD=J.SoftTwistDamping,SS=J.SoftSwingStiffness,SD=J.SoftSwingDamping;
    const double T=J.AngularLimits[int32(I::Twist)],A=J.AngularLimits[int32(I::Swing1)],B=J.AngularLimits[int32(I::Swing2)];
    if((J.AngularSoftForceMode!=E::Force&&J.AngularSoftForceMode!=E::Acceleration)||
       !FMath::IsFinite(TS)||!FMath::IsFinite(TD)||!FMath::IsFinite(SS)||!FMath::IsFinite(SD)||
       TS<0||TD<0||SS<0||SD<0||!FMath::IsFinite(T)||!FMath::IsFinite(A)||!FMath::IsFinite(B))
        return TEXT("NA");
    return FString::Printf(TEXT("%d,%d;%d;%.17g,%.17g,%.17g,%.17g;%d,%d,%d;%.17g,%.17g,%.17g"),
        int32(J.bSoftTwistLimitsEnabled),int32(J.bSoftSwingLimitsEnabled),int32(J.AngularSoftForceMode),
        TS,TD,SS,SD,int32(J.AngularMotionTypes[int32(I::Twist)]),
        int32(J.AngularMotionTypes[int32(I::Swing1)]),int32(J.AngularMotionTypes[int32(I::Swing2)]),T,A,B);
}
struct FSoftWitness27{
    FString GT=TEXT("NA"),PT=TEXT("NA"),Overrides=TEXT("NA"),Effective=TEXT("NA"),
        Flags=TEXT("NA"),Tolerances=TEXT("NA"),Container=TEXT("NA"),Gap=TEXT("PT_NOT_READ");
    int32 ChaosFrame=INDEX_NONE;bool bPT=false;
};
inline void ClearPTWitness27(FSoftWitness27& W,const TCHAR* Gap){
    W.PT=W.Overrides=W.Effective=W.Flags=W.Tolerances=W.Container=TEXT("NA");
    W.ChaosFrame=INDEX_NONE;W.bPT=false;W.Gap=Gap;
}
inline FSoftWitness27 ReadSoftWitness27(const Chaos::FPBDJointSettings& GT,
        Chaos::FJointConstraint& Native,Chaos::FPBDRigidsSolver& Solver){
    FSoftWitness27 W;W.GT=WitnessSoftSource27(GT);
    auto Fail=[&](const TCHAR* Why){ClearPTWitness27(W,Why);return W;};
    if(W.GT==TEXT("NA"))return Fail(TEXT("GT_SOFT_INVALID"));
    if(!WitnessQuietSolver27(Solver))return Fail(TEXT("PT_NO_QUIESCENT_SINGLE_THREAD_BOUNDARY"));
    const int32 Frame=Solver.GetCurrentFrame();
    const auto* Disable=IConsoleManager::Get().FindConsoleVariable(TEXT("p.Chaos.Joint.DisableSoftLimits"));
    if(!Disable)return Fail(TEXT("PT_SOFT_DISABLE_CVAR_ABSENT"));
    const int32 Disabled=Disable->GetInt();
    if(Disabled!=0&&Disabled!=1)return Fail(TEXT("PT_SOFT_DISABLE_CVAR_INVALID"));
    // Original proxy/type/ordered endpoint already checked by the caller.
    // Read the real handle's container only in the quiescent inline mode.
    // Do NOT call GetPhysicsThreadAPI from GT or synthesize solver settings.
    const auto* Proxy=Native.GetProxy<Chaos::FJointConstraintPhysicsProxy>();
    if(!Proxy||Proxy->GetConstraint()!=&Native)return Fail(TEXT("PT_PROXY_BINDING"));
    const auto* H=Proxy->GetHandle();
    if(!H||!H->IsValid()||H->IsConstraintBroken())return Fail(TEXT("PT_HANDLE_ABSENT_OR_BROKEN"));
    const auto& Combined=Solver.GetJointCombinedConstraints();
    const auto* C=H->GetContainer()==&Combined.LinearConstraints?&Combined.LinearConstraints:
        H->GetContainer()==&Combined.NonLinearConstraints?&Combined.NonLinearConstraints:nullptr;
    const int32 I=H->GetConstraintIndex();
    if(!C||I<0||I>=C->NumConstraints()||C->GetConstraintHandle(I)!=H)
        return Fail(TEXT("PT_CONTAINER_IDENTITY"));
    const auto& J=H->GetSettings();const auto& S=C->GetSettings();
    W.PT=WitnessSoftSource27(J);if(W.PT==TEXT("NA"))return Fail(TEXT("PT_SOFT_INVALID"));
    const double O[]={S.SoftTwistStiffnessOverride,S.SoftTwistDampingOverride,
                      S.SoftSwingStiffnessOverride,S.SoftSwingDampingOverride};
    const double Base[]={J.SoftTwistStiffness,J.SoftTwistDamping,J.SoftSwingStiffness,J.SoftSwingDamping};
    double E[4];
    // Exact selection in FPBDJointUtilities::GetSoft* (not exported):
    // override >=0 wins, otherwise use actual PT joint coefficient.
    for(int32 K=0;K<4;++K){
        if(!FMath::IsFinite(O[K]))return Fail(TEXT("PT_OVERRIDE_NONFINITE"));
        E[K]=O[K]>=0?O[K]:Base[K];
    }
    if(!FMath::IsFinite(S.SwingTwistAngleTolerance)||!FMath::IsFinite(S.PositionTolerance)||
       !FMath::IsFinite(S.AngleTolerance)||S.SwingTwistAngleTolerance<0||
       S.PositionTolerance<0||S.AngleTolerance<0)return Fail(TEXT("PT_TOLERANCE_INVALID"));
    if(Frame<0||!WitnessQuietSolver27(Solver)||Frame!=Solver.GetCurrentFrame()||Disable->GetInt()!=Disabled)
        return Fail(TEXT("PT_BOUNDARY_DRIFT"));
    W.Overrides=FString::Printf(TEXT("%.17g,%.17g,%.17g,%.17g"),O[0],O[1],O[2],O[3]);
    W.Effective=FString::Printf(TEXT("%.17g,%.17g,%.17g,%.17g"),E[0],E[1],E[2],E[3]);
    // Limits enabled, global disable, effective softness, constraint enabled.
    W.Flags=FString::Printf(TEXT("%d,%d,%d,%d,%d,%d"),int32(S.bEnableTwistLimits),int32(S.bEnableSwingLimits),
        Disabled,int32(S.bEnableTwistLimits&&J.bSoftTwistLimitsEnabled&&!Disabled),
        int32(S.bEnableSwingLimits&&J.bSoftSwingLimitsEnabled&&!Disabled),int32(H->IsConstraintEnabled()));
    W.Tolerances=FString::Printf(TEXT("%.17g,%.17g,%.17g"),double(S.SwingTwistAngleTolerance),
        double(S.PositionTolerance),double(S.AngleTolerance));
    W.Container=C==&Combined.LinearConstraints?TEXT("LINEAR"):TEXT("NONLINEAR");
    W.ChaosFrame=Frame;W.bPT=true;W.Gap=TEXT("PT_CONTAINER_SNAPSHOT_NOT_SOLVED_FORCE");
    return W;
}

// CP62 diagnostic: exact proxy generation tokens are retained, never PT
// handles or GT UObject pointers. The timestamp object is only an identity
// token on PT (no reads of its GT-written bDeleted or timestamp fields).
using FProxyToken62=TSharedPtr<FProxyTimestampBase,ESPMode::ThreadSafe>;
struct FThreadJointKey62{
    FProxyToken62 Joint,A,B;int32 AId=INDEX_NONE,BId=INDEX_NONE,AssetIndex=INDEX_NONE;
};
struct FThreadRequest62{
    TWeakObjectPtr<USkeletalMeshComponent> Mesh;
    TArray<FThreadJointKey62> Keys; // GT-owned immutable request after capture
};
struct FThreadSnapshot62{
    int32 Frame=INDEX_NONE,SameFrame=0;bool bPhysicsContext=false;
    FString Gap=TEXT("PT62_NOT_CAPTURED");
    TArray<FString> Rows; // value-only PT joint/container coefficients; no pointers
};
struct FThreadMailbox62{TQueue<FThreadSnapshot62,EQueueMode::Spsc> Output;};
inline bool ActualThread62(){
#if PHYSICS_THREAD_CONTEXT
    return !IsInGameThread()&&Chaos::IsInPhysicsThreadContext();
#else
    return false; // diagnostic requires a verifiable PT context
#endif
}
inline FThreadSnapshot62 ReadThreadSnapshot62(Chaos::FPBDRigidsSolver& S,const TArray<FThreadJointKey62>& Keys){
    FThreadSnapshot62 R;
    auto Fail=[&](const TCHAR* Why){R.Gap=Why;return MoveTemp(R);};
    R.bPhysicsContext=ActualThread62();
    if(!R.bPhysicsContext)return Fail(TEXT("PT62_NOT_PHYSICS_THREAD"));
    if(static_cast<const Chaos::FPhysicsSolverBase&>(S).IsResimming())return Fail(TEXT("PT62_RESIM"));
    R.Frame=S.GetCurrentFrame();
    if(R.Frame<0||Keys.Num()!=22)return Fail(TEXT("PT62_FRAME_OR_ROSTER"));
    const auto& Registry=S.GetJointConstraintPhysicsProxies_Internal();
    const auto& Combined=S.GetJointCombinedConstraints();
    TSet<const Chaos::FPBDJointConstraintHandle*> Seen;
    for(const auto& K:Keys){
        if(!K.Joint.IsValid()||!K.A.IsValid()||!K.B.IsValid())return Fail(TEXT("PT62_TOKEN_MISSING"));
        const Chaos::FJointConstraintPhysicsProxy* Proxy=nullptr;
        for(const auto* P:Registry)if(P&&P->GetSyncTimestamp().Get()==K.Joint.Get()){
            if(Proxy)return Fail(TEXT("PT62_PROXY_AMBIGUOUS"));
            Proxy=P;
        }
        // Only a live proxy from the internal solver registry is dereferenced.
        if(!Proxy)return Fail(TEXT("PT62_PROXY_NOT_REGISTERED"));
        const auto* H=Proxy->GetHandle();
        if(!H||!H->IsValid()||H->IsConstraintBroken()||Seen.Contains(H))
            return Fail(TEXT("PT62_HANDLE_ABSENT_BROKEN_OR_ALIAS"));
        Seen.Add(H);
        const auto Pair=H->GetConstrainedParticles();
        if(!Pair[0]||!Pair[1]||Pair[0]==Pair[1]||!Pair[0]->PhysicsProxy()||!Pair[1]->PhysicsProxy()||
           Pair[0]->UniqueIdx().Idx!=K.AId||Pair[1]->UniqueIdx().Idx!=K.BId||
           Pair[0]->PhysicsProxy()->GetSyncTimestamp().Get()!=K.A.Get()||
           Pair[1]->PhysicsProxy()->GetSyncTimestamp().Get()!=K.B.Get())
            return Fail(TEXT("PT62_ORDERED_ENDPOINT_IDENTITY"));
        const auto* C=H->GetContainer()==&Combined.LinearConstraints?&Combined.LinearConstraints:
            H->GetContainer()==&Combined.NonLinearConstraints?&Combined.NonLinearConstraints:nullptr;
        const int32 I=H->GetConstraintIndex();
        if(!C||I<0||I>=C->NumConstraints()||C->GetConstraintHandle(I)!=H)
            return Fail(TEXT("PT62_CONTAINER_IDENTITY"));
        const auto& J=H->GetSettings();const auto& V=C->GetSettings();
        const FString Soft=WitnessSoftSource27(J);
        if(Soft==TEXT("NA"))return Fail(TEXT("PT62_SOFT_INVALID"));
        const double O[]={V.SoftTwistStiffnessOverride,V.SoftTwistDampingOverride,V.SoftSwingStiffnessOverride,V.SoftSwingDampingOverride};
        const double T[]={V.SwingTwistAngleTolerance,V.PositionTolerance,V.AngleTolerance};
        for(double X:O)if(!FMath::IsFinite(X))return Fail(TEXT("PT62_OVERRIDE_INVALID"));
        for(double X:T)if(!FMath::IsFinite(X)||X<0)return Fail(TEXT("PT62_TOLERANCE_INVALID"));
        if(!ActualThread62()||S.GetCurrentFrame()!=R.Frame||static_cast<const Chaos::FPhysicsSolverBase&>(S).IsResimming())
            return Fail(TEXT("PT62_FRAME_DRIFT"));
        // Actual PT source and container values. The global soft-disable
        // CVar and native finalization are NOT certified by this snapshot.
        R.Rows.Add(FString::Printf(TEXT("asset=%d frame=%d soft=%s overrides=%.17g,%.17g,%.17g,%.17g tolerances=%.17g,%.17g,%.17g twist=%d swing=%d enabled=%d container=%s"),
            K.AssetIndex,R.Frame,*Soft,O[0],O[1],O[2],O[3],T[0],T[1],T[2],
            int32(V.bEnableTwistLimits),int32(V.bEnableSwingLimits),int32(H->IsConstraintEnabled()),
            C==&Combined.LinearConstraints?TEXT("LINEAR"):TEXT("NONLINEAR")));
        ++R.SameFrame;
    }
    if(!ActualThread62()||S.GetCurrentFrame()!=R.Frame||static_cast<const Chaos::FPhysicsSolverBase&>(S).IsResimming()){
        R.SameFrame=0;return Fail(TEXT("PT62_FINAL_FRAME_DRIFT"));}
    R.Gap=TEXT("NONE");return R;
}
inline TSharedPtr<FThreadMailbox62,ESPMode::ThreadSafe> QueueThreadSnapshot62(
        Chaos::FPBDRigidsSolver& S,const FThreadRequest62& Request){
    if(!IsInGameThread()||S.IsShuttingDown()||S.IsGameThreadFrozen()||Request.Keys.Num()!=22)return {};
    auto Mail=MakeShared<FThreadMailbox62,ESPMode::ThreadSafe>();
    // Engine-owned one-shot command, marshalled after dirty data; S belongs
    // to the solver executing this command. No capture of world/pawn/runtime.
    S.EnqueueCommandImmediate([Native=&S,Keys=Request.Keys,Mail](){
        Mail->Output.Enqueue(ReadThreadSnapshot62(*Native,Keys));
    });
    return Mail;
}

struct FBodyRow{
    FName Bone;int32 AssetIndex=INDEX_NONE;FTransform BodyWorld,MassWorld,MassLocal;FVector PrincipalInertia,Velocity,Omega;
    double MassKg=0,InertiaAboutWorldYKgM2=0;bool bKinematic=false;
    TArray<FShapeRow> Shapes;
    FString AssetRest27=TEXT("NA");
};
struct FJointRow{
    FName Name,Child,Parent;int32 AssetIndex=INDEX_NONE;FTransform NativeA,NativeB;
    FVector AngularLimitsRad;bool bCollisionEnabled=false;
    TOptional<FXZJointSourceLimits> SourceLimits;
    FString SourceLimitGap=TEXT("JOINT_SOURCE_NOT_READ");
    FSoftWitness27 Soft27;
};
// Value-owned, exact CP27 descriptor and the current D32 policy readback.
// Never an admission permit. PendingActivePolicy is not Allow.
// Source-law coefficients for one exact cross-body shape pair. This is
// the Chaos two-material branch BEFORE overrides/solver/contact modifiers.
// It is not a PT effective contact witness and never grants collision.
struct FXZSourcePairMix{
    uint32 HandleA=0,HandleB=0;
    float DynamicFriction=0,StaticFriction=0,Restitution=0,BaseImpulse=0;
    int32 FrictionMode=INDEX_NONE,RestitutionMode=INDEX_NONE;
    // A scalar contact target is representable only when the two friction
    // coefficients coincide and no soft/adhesive material response is needed.
    // These are prospective per-contact values, not b2SurfaceMaterial values.
    bool bScalarContactTarget=false;
    float NominalDefaultB2Friction=0,NominalDefaultB2Restitution=0;
    bool bNominalDefaultB2Matches=false;
};
inline TOptional<FXZSourcePairMix> MixSourcePair(const FXZSourceMaterial& A,const FXZSourceMaterial& B){
    using M=Chaos::FChaosPhysicsMaterial;
    using E=M::ECombineMode;
    auto Known=[](int32 V){return V==int32(E::Avg)||V==int32(E::Min)||V==int32(E::Multiply)||V==int32(E::Max);};
    if(!A.PackedHandle||!B.PackedHandle||!Known(A.FrictionMode)||!Known(B.FrictionMode)||
       !Known(A.RestitutionMode)||!Known(B.RestitutionMode))return {};
    for(double V:{A.Friction,A.StaticFriction,A.Restitution,A.BaseImpulse,A.SoftThickness,
                  B.Friction,B.StaticFriction,B.Restitution,B.BaseImpulse,B.SoftThickness})
        if(!FMath::IsFinite(V)||V<0)return {};
    const E FM=M::ChooseCombineMode(E(A.FrictionMode),E(B.FrictionMode));
    const E RM=M::ChooseCombineMode(E(A.RestitutionMode),E(B.RestitutionMode));
    FXZSourcePairMix R;R.HandleA=A.PackedHandle;R.HandleB=B.PackedHandle;
    R.FrictionMode=int32(FM);R.RestitutionMode=int32(RM);
    // Exact native combine law and native float contact representation.
    R.DynamicFriction=float(M::CombineHelper(A.Friction,B.Friction,FM));
    R.StaticFriction=float(M::CombineHelper(FMath::Max(A.Friction,A.StaticFriction),FMath::Max(B.Friction,B.StaticFriction),FM));
    R.Restitution=float(M::CombineHelper(A.Restitution,B.Restitution,RM));
    R.BaseImpulse=float(M::CombineHelper(A.BaseImpulse,B.BaseImpulse,FM));
    for(float V:{R.DynamicFriction,R.StaticFriction,R.Restitution,R.BaseImpulse})
        if(!FMath::IsFinite(V)||V<0)return {};
    R.bScalarContactTarget=R.DynamicFriction==R.StaticFriction&&R.Restitution<=1.0f&&
        A.SoftMode==int32(Chaos::EChaosPhysicsMaterialSoftCollisionMode::None)&&
        B.SoftMode==int32(Chaos::EChaosPhysicsMaterialSoftCollisionMode::None)&&
        A.SoftThickness==0&&B.SoftThickness==0&&A.BaseImpulse==0&&B.BaseImpulse==0&&
        A.LinearDrag==0&&B.LinearDrag==0&&A.AngularDrag==0&&B.AngularDrag==0;
    // Compare the nominal Box2D 3.2 defaults if the raw shape coefficients
    // were copied unchanged. Do NOT assert actual world callback identity.
    R.NominalDefaultB2Friction=FMath::Sqrt(float(A.Friction)*float(B.Friction));
    R.NominalDefaultB2Restitution=FMath::Max(float(A.Restitution),float(B.Restitution));
    if(!FMath::IsFinite(R.NominalDefaultB2Friction)||!FMath::IsFinite(R.NominalDefaultB2Restitution))return {};
    R.bNominalDefaultB2Matches=R.bScalarContactTarget&&
        R.NominalDefaultB2Friction==R.DynamicFriction&&R.NominalDefaultB2Restitution==R.Restitution;
    return R;
}
struct FXZInternalRule{
    int32 BodyA=INDEX_NONE,BodyB=INDEX_NONE,ShapeA=INDEX_NONE,ShapeB=INDEX_NONE;
    d32::p3::RigPairDecision Decision;
    TOptional<FXZSourcePairMix> SourceMix;
};
// Native Box2D per-shape coefficient route. Never a completed material
// or shape definition: only the two fields needed by its default mixer.
// All filters are disabled, including every pending pair. No native object
// creation and no use of global callbacks. The current D32 readback stamp,
// capsule and hash bind these fields to one prospective transaction.
struct FXZD32DisabledShape{
    int32 Body=INDEX_NONE,Shape=INDEX_NONE;
    uint32 SourceHandle=0;
    float Friction=0,Restitution=0;
    b2Filter Filter{};
};
struct FXZD32DisabledRoute{
    d32::p3::Stamp Stamp{};d32::Key Capsule{};
    uint64 High=0,WorldHash=0;
    TArray<FXZD32DisabledShape> Shapes;
    int32 PendingMixMatches=0,SuppressedBlocked=0,PendingBlocked=0,EnvironmentBlocked=0;
};
// Exact geometric reduction for the limited cases whose source constraint
// has three locked translation axes and either all angular axes free, or
// a pure twist about the world plane normal with both swing axes locked.
// Nonaligned axes, cone limits, drives and soft twist remain unresolved.
inline TOptional<FXZRevoluteGeometry> MapRevoluteGeometry(const FXZJoint& J,FString& Gap){
    auto Fail=[&](const TCHAR* Why)->TOptional<FXZRevoluteGeometry>{Gap=Why;return {};};
    using E=Chaos::EJointMotionType;
    if(!J.SourceLimits.IsSet()){Gap=J.SourceLimitGap;return {};}
    const auto& S=J.SourceLimits.GetValue();
    for(int32 M:S.Linear)if(M!=int32(E::Locked))
        return Fail(TEXT("JOINT_REVOLUTE_NONLOCKED_TRANSLATION"));
    if(S.LinearDriveMask||S.AngularDriveMask)return Fail(TEXT("JOINT_REVOLUTE_NATIVE_DRIVE"));
    FXZRevoluteGeometry R;
    R.LocalA.p={float(J.LocalAnchorA.X*.01),float(J.LocalAnchorA.Y*.01)};
    R.LocalB.p={float(J.LocalAnchorB.X*.01),float(J.LocalAnchorB.Y*.01)};
    if(!std::isfinite(R.LocalA.p.x)||!std::isfinite(R.LocalA.p.y)||
       !std::isfinite(R.LocalB.p.x)||!std::isfinite(R.LocalB.p.y))
        return Fail(TEXT("JOINT_REVOLUTE_FLOAT_ANCHOR"));
    R.LocalA.q=b2MakeRot(0);R.LocalB.q=b2MakeRot(0);
    if(S.Twist==int32(E::Free)&&S.Swing1==int32(E::Free)&&S.Swing2==int32(E::Free)){
        Gap=TEXT("JOINT_REVOLUTE_FREE_GEOMETRY_ONLY");return R;
    }
    if(S.Swing1!=int32(E::Locked)||S.Swing2!=int32(E::Locked)||
       (S.Twist!=int32(E::Limited)&&S.Twist!=int32(E::Free)&&S.Twist!=int32(E::Locked)))
        return Fail(TEXT("JOINT_REVOLUTE_COUPLED_SWING_TWIST"));
    if(S.Twist==int32(E::Limited)&&S.bSoftTwist)return Fail(TEXT("JOINT_REVOLUTE_SOFT_TWIST"));
    const auto QA=J.WorldA.GetRotation(),QB=J.WorldB.GetRotation();
    const FVector A=QA.RotateVector(FVector(1,0,0)),B=QB.RotateVector(FVector(1,0,0));
    // No invented angular tolerance: exact common plane-normal alignment
    // is required by this narrow pure-twist path. Oblique axes need the
    // actual projected cone/lock semantics, not an approximated hinge.
    if(A.X!=0||A.Z!=0||FMath::Abs(A.Y)!=1||B.X!=0||B.Z!=0||B.Y!=A.Y)
        return Fail(TEXT("JOINT_REVOLUTE_TWIST_NOT_EXACT_PLANE_NORMAL"));
    Chaos::FVec3 NativeAxis;Chaos::FReal NativeAngle=0;
    Chaos::FPBDJointUtilities::GetTwistAxisAngle(Chaos::FRotation3(QA),Chaos::FRotation3(QB),NativeAxis,NativeAngle);
    if(!FMath::IsFinite(NativeAngle)||!Finite(FVector(NativeAxis)))
        return Fail(TEXT("JOINT_REVOLUTE_NATIVE_TWIST_INVALID"));
    R.NativeTwistRad=NativeAngle;
    // The projected +angle rotates +X toward +Z (world -Y). Native
    // relative twist is R_A^-1 R_B around the aligned native X axis.
    const float Relative=float(-A.Y*NativeAngle);
    if(!std::isfinite(Relative))return Fail(TEXT("JOINT_REVOLUTE_FLOAT_TWIST"));
    R.LocalB.q=b2MakeRot(Relative);
    if(S.Twist!=int32(E::Free)){
        const double L=S.Twist==int32(E::Locked)?0:S.TwistRad;
        if(L<0||L>.99*UE_PI||!FMath::IsFinite(L))
            return Fail(TEXT("JOINT_REVOLUTE_NATIVE_LIMIT_OUTSIDE_B2_RANGE"));
        R.bEnableLimit=true;R.Lower=-float(L);R.Upper=float(L);
    }
    Gap=TEXT("JOINT_REVOLUTE_TWIST_GEOMETRY_ONLY");return R;
}
struct FXZPolicyDraft{
    FXZOwnerDraft Descriptor;
    d32::p3::RigD32PolicySnapshot Domain;
    TArray<FXZInternalRule> Internal;
    int32 InternalSuppressed=0,InternalPending=0,EnvironmentSuppressed=0,EnvironmentPending=0;
    int32 SourceMaterialsRead=0,SourceMaterialShapes=0;
    int32 SourcePairMixes=0,PendingScalarTargets=0,PendingNominalDefaultMismatches=0;
    FString FirstSourceMaterialGap;
    TOptional<FXZD32DisabledRoute> DisabledRoute;
    FString DisabledRouteGap=TEXT("D32_DISABLED_ROUTE_NOT_BUILT");
    int32 JointSourceRead=0,JointRevoluteMapped=0;
    FString FirstJointLimitGap;
};

// Limited two-material factorization of the *actual* pending graph.
// Solve sqrt(f_i*f_j)=target and max(r_i,r_j)=target. Only nominal
// default mixing is represented; PT overrides and world mixer provenance
// are still mandatory before any contact can be admitted.
inline TOptional<FXZD32DisabledRoute> BuildDisabledD32Route(const FXZPolicyDraft& P,FString& Gap){
    auto Fail=[&](const TCHAR* Why)->TOptional<FXZD32DisabledRoute>{Gap=Why;return {};};
    const auto& D=P.Descriptor;const auto& W=P.Domain;
    if(D.Stamp!=W.stamp||D.Capsule!=W.capsule||D.Bodies.Num()!=23||D.Joints.Num()!=22||
       P.Internal.Num()!=253||P.InternalSuppressed+P.InternalPending!=P.Internal.Num())
        return Fail(TEXT("D32_DISABLED_ROUTE_BOUNDARY_OR_ROSTER"));
    FXZD32DisabledRoute R;R.Stamp=D.Stamp;R.Capsule=D.Capsule;R.High=W.highWater;R.WorldHash=W.worldStateHash;
    TArray<uint32> Handles;
    uint64 Used=0;for(const auto& B:W.bodies)Used|=B.filter.categoryBits;
    for(int32 I=0;I<D.Bodies.Num();++I){
        const auto& B=D.Bodies[I];
        if(B.AssetIndex!=I||B.Shapes.Num()!=1||!B.Shapes[0].SourceMaterial.IsSet())
            return Fail(TEXT("D32_DISABLED_ROUTE_SHAPE_ROSTER"));
        const auto& S=B.Shapes[0];const uint32 H=S.SourceMaterial.GetValue().PackedHandle;
        if(!H)return Fail(TEXT("D32_DISABLED_ROUTE_SOURCE_HANDLE"));
        Handles.AddUnique(H);
        uint64 Bit=0;
        for(int32 K=0;K<64;++K)if(!(Used&(uint64(1)<<K))){Bit=uint64(1)<<K;break;}
        if(!Bit)return Fail(TEXT("D32_DISABLED_ROUTE_NO_PRIVATE_CATEGORY"));
        Used|=Bit;
        FXZD32DisabledShape Row;Row.Body=I;Row.Shape=S.NativeIndex;Row.SourceHandle=H;
        Row.Filter.categoryBits=Bit;Row.Filter.maskBits=0;Row.Filter.groupIndex=0;
        R.Shapes.Add(Row);
    }
    Handles.Sort();if(Handles.Num()!=2)return Fail(TEXT("D32_DISABLED_ROUTE_TWO_MATERIAL_SCOPE"));
    struct FTarget{bool Set=false;float F=0,R=0;};
    FTarget Targets[2][2]{};
    for(const auto& Pair:P.Internal){
        if(!R.Shapes.IsValidIndex(Pair.BodyA)||!R.Shapes.IsValidIndex(Pair.BodyB)||Pair.BodyA>=Pair.BodyB)
            return Fail(TEXT("D32_DISABLED_ROUTE_PAIR_IDENTITY"));
        const auto& A=R.Shapes[Pair.BodyA];const auto& B=R.Shapes[Pair.BodyB];
        if(A.Shape!=Pair.ShapeA||B.Shape!=Pair.ShapeB||!Pair.SourceMix.IsSet())
            return Fail(TEXT("D32_DISABLED_ROUTE_PAIR_BINDING"));
        const auto& M=Pair.SourceMix.GetValue();
        if(M.HandleA!=A.SourceHandle||M.HandleB!=B.SourceHandle||
           d32::p3::nativeMasksPermit(A.Filter,B.Filter))
            return Fail(TEXT("D32_DISABLED_ROUTE_HANDLE_OR_FILTER"));
        if(Pair.Decision.rule==d32::p3::RigPairRule::RequireSuppression){++R.SuppressedBlocked;continue;}
        if(Pair.Decision.rule!=d32::p3::RigPairRule::PendingActivePolicy||!M.bScalarContactTarget)
            return Fail(TEXT("D32_DISABLED_ROUTE_NONSCALAR_OR_UNKNOWN_RULE"));
        ++R.PendingBlocked;
        const int32 IA=Handles.IndexOfByKey(A.SourceHandle),IB=Handles.IndexOfByKey(B.SourceHandle);
        if(IA<0||IB<0||!FMath::IsFinite(M.DynamicFriction)||M.DynamicFriction<0||
           !FMath::IsFinite(M.Restitution)||M.Restitution<0||M.Restitution>1)
            return Fail(TEXT("D32_DISABLED_ROUTE_INVALID_TARGET"));
        auto& T=Targets[FMath::Min(IA,IB)][FMath::Max(IA,IB)];
        if(T.Set&&(T.F!=M.DynamicFriction||T.R!=M.Restitution))
            return Fail(TEXT("D32_DISABLED_ROUTE_INCONSISTENT_GROUP_TARGET"));
        T={true,M.DynamicFriction,M.Restitution};
    }
    // A positive same-material target fixes one group's coefficient.
    // The mixed target then fixes the other. Exact float verification below
    // also rejects a contradictory pending same-material pair in that group.
    const int32 Anchor=Targets[0][0].Set&&Targets[0][0].F>0?0:
        (Targets[1][1].Set&&Targets[1][1].F>0?1:INDEX_NONE);
    if(Anchor==INDEX_NONE||!Targets[0][1].Set)return Fail(TEXT("D32_DISABLED_ROUTE_UNDERDETERMINED_FRICTION"));
    float Fr[2]{},Re[2]{1,1};bool Seen[2]{};
    Fr[Anchor]=Targets[Anchor][Anchor].F;
    Fr[1-Anchor]=float(double(Targets[0][1].F)*double(Targets[0][1].F)/Fr[Anchor]);
    for(int32 I=0;I<2;++I)for(int32 J=I;J<2;++J)if(Targets[I][J].Set){
        const auto& T=Targets[I][J];
        Re[I]=FMath::Min(Re[I],T.R);Re[J]=FMath::Min(Re[J],T.R);Seen[I]=Seen[J]=true;
    }
    for(int32 I=0;I<2;++I)if(!Seen[I]||!FMath::IsFinite(Fr[I])||Fr[I]<0)
        return Fail(TEXT("D32_DISABLED_ROUTE_INVALID_FACTORIZATION"));
    for(auto& S:R.Shapes){
        const int32 I=Handles.IndexOfByKey(S.SourceHandle);if(I<0)return Fail(TEXT("D32_DISABLED_ROUTE_GROUP_BINDING"));
        S.Friction=Fr[I];S.Restitution=Re[I];
        // Check the actual live-world filter readback, not a presumed
        // environment category or ignored non-rig player. No pair enabled.
        for(const auto& B:W.bodies){
            if(B.key==D.Capsule)continue;
            if(d32::p3::nativeMasksPermit(S.Filter,B.filter))return Fail(TEXT("D32_DISABLED_ROUTE_ENV_CONTACT"));
            ++R.EnvironmentBlocked;
        }
    }
    for(const auto& Pair:P.Internal){
        if(Pair.Decision.rule==d32::p3::RigPairRule::RequireSuppression)continue;
        const auto& A=R.Shapes[Pair.BodyA];const auto& B=R.Shapes[Pair.BodyB];const auto& M=Pair.SourceMix.GetValue();
        const float F=FMath::Sqrt(A.Friction*B.Friction),Rebound=FMath::Max(A.Restitution,B.Restitution);
        if(!FMath::IsFinite(F)||F!=M.DynamicFriction||Rebound!=M.Restitution)
            return Fail(TEXT("D32_DISABLED_ROUTE_EXACT_DEFAULT_MIX_MISMATCH"));
        ++R.PendingMixMatches;
    }
    if(R.SuppressedBlocked!=P.InternalSuppressed||R.PendingBlocked!=P.InternalPending||
       R.PendingMixMatches!=P.InternalPending||R.EnvironmentBlocked!=R.Shapes.Num()*(P.EnvironmentPending+P.EnvironmentSuppressed))
        return Fail(TEXT("D32_DISABLED_ROUTE_CLOSURE"));
    Gap=TEXT("D32_DISABLED_ROUTE_NOMINAL_DEFAULT_ONLY");return R;
}
struct FPrepared{
    d32::p3::State Capsule{};
    d32::Pose CapsulePose{};
    d32::ContactView CapsuleSupport{};
    FString Pawn,Mesh,World,Gap;
    int32 NativeFrame=INDEX_NONE;
    uint64 BoundaryTick=0,BoundaryRevision=0,BoundaryEpoch=0;
    TArray<FBodyRow> Bodies;TArray<FJointRow> Joints;
    // Projection of measured COM/linear momentum only; no AABB-as-shape.
    double MassKg=0;FVector COM=FVector::ZeroVector,LinearMomentumKgCmS=FVector::ZeroVector;
    bool bCapsuleObserved=false,bMassProjectionReady=false;
    TOptional<FXZOwnerDraft> XZDraft;FString XZGap=TEXT("XZ_NOT_CAPTURED");
    TOptional<FXZPolicyDraft> PolicyDraft;FString PolicyGap=TEXT("XZ_POLICY_NOT_CAPTURED");
    // No action/sole-owner native handoff or exact planar shape/pair contract
    // exists yet. Never turn descriptor readiness into admission.
};
// Called inside the same read as the measured rows. No physics object or
// solver ID allocation escapes. Unknown or partial input yields no draft.
inline TOptional<FXZOwnerDraft> BuildXZDraft(const FPrepared& P,const UPhysicsAsset& Asset,FString& Gap){
    auto Fail=[&](const TCHAR* Why)->TOptional<FXZOwnerDraft>{Gap=Why;return {};};
    if(!P.bCapsuleObserved||!P.bMassProjectionReady||P.Bodies.Num()!=23||P.Joints.Num()!=22||
       !P.Gap.IsEmpty()||P.Capsule.owner!=d32::p3::Owner::Capsule||
       !d32::p3::canTransition(P.Capsule,P.Capsule.stamp,true,45)||
       P.Capsule.stamp.epoch!=P.BoundaryEpoch||P.Capsule.stamp.tick!=P.BoundaryTick||
       P.Capsule.stamp.revision!=P.BoundaryRevision||P.NativeFrame<0||
       P.Pawn.IsEmpty()||P.Mesh.IsEmpty()||P.World.IsEmpty())
        return Fail(TEXT("XZ_CAPTURE_IDENTITY_OR_ROSTER"));
    FXZOwnerDraft D;D.Stamp=P.Capsule.stamp;D.Capsule=P.Capsule.capsule;
    D.Pawn=P.Pawn;D.Mesh=P.Mesh;D.World=P.World;D.NativeFrame=P.NativeFrame;
    D.MassKg=P.MassKg;D.CenterCm=XZ(P.COM);D.LinearMomentumKgCmS=XZ(P.LinearMomentumKgCmS);
    TSet<int32> BodyIDs;TSet<FName> BoneIDs;
    for(const auto& B:P.Bodies){
        if(B.AssetIndex<0||B.AssetIndex>=23||BodyIDs.Contains(B.AssetIndex)||BoneIDs.Contains(B.Bone)||
           Asset.FindBodyIndex(B.Bone)!=B.AssetIndex||!Rigid(B.BodyWorld)||!Rigid(B.MassWorld)||
           !Rigid(B.MassLocal)||B.Shapes.IsEmpty()||B.Shapes.Num()>8)
            return Fail(TEXT("XZ_BODY_IDENTITY_OR_FRAME"));
        BodyIDs.Add(B.AssetIndex);BoneIDs.Add(B.Bone);
        FXZBody R;R.Bone=B.Bone;R.AssetIndex=B.AssetIndex;R.BodyWorld=B.BodyWorld;
        R.MassWorld=B.MassWorld;R.MassLocal=B.MassLocal;R.CenterCm=XZ(B.MassWorld.GetTranslation());
        R.VelocityCmS=XZ(B.Velocity);R.MassKg=B.MassKg;R.InertiaKgM2=B.InertiaAboutWorldYKgM2;
        // X/Z positive planar rotation takes +X toward +Z: physical -Y.
        R.OmegaRadS=-B.Omega.Y;R.bKinematicAtCapture=B.bKinematic;
        TSet<int32> ShapeIDs;
        for(const auto& S:B.Shapes){
            if(!S.Projected.IsSet()){
                Gap=FString::Printf(TEXT("XZ_BODY_%s_SHAPE_%d:%s"),*B.Bone.ToString(),S.NativeIndex,*S.ProjectionGap);
                return {};
            }
            const auto& X=S.Projected.GetValue();
            if(X.NativeIndex!=S.NativeIndex||ShapeIDs.Contains(X.NativeIndex))
                return Fail(TEXT("XZ_DUPLICATE_NATIVE_SHAPE_ID"));
            ShapeIDs.Add(X.NativeIndex);R.Shapes.Add(X);
        }
        R.Shapes.Sort([](const FXZShape& A,const FXZShape& B){return A.NativeIndex<B.NativeIndex;});
        D.Bodies.Add(MoveTemp(R));
    }
    D.Bodies.Sort([](const FXZBody& A,const FXZBody& B){return A.AssetIndex<B.AssetIndex;});
    auto Find=[&](FName Name)->const FXZBody*{
        return D.Bodies.FindByPredicate([&](const FXZBody& B){return B.Bone==Name;});
    };
    TSet<int32> JointIDs;TSet<FName> JointNames;
    for(const auto& J:P.Joints){
        const auto* A=Find(J.Child);const auto* B=Find(J.Parent);
        auto JointFail=[&](const TCHAR* Why)->TOptional<FXZOwnerDraft>{
            Gap=FString::Printf(TEXT("XZ_JOINT_%s_INDEX_%d:%s"),*J.Name.ToString(),J.AssetIndex,Why);
            return {};
        };
        if(!A||!B||A==B)return JointFail(TEXT("ENDPOINT_IDENTITY"));
        if(J.AssetIndex<0||J.AssetIndex>=22||JointIDs.Contains(J.AssetIndex))
            return JointFail(TEXT("ASSET_INDEX"));
        if(JointNames.Contains(J.Name)||Asset.FindConstraintIndex(J.Name)!=J.AssetIndex)
            return JointFail(TEXT("ASSET_NAME_BINDING"));
        if(!ValidTransform(J.NativeA)||!ValidTransform(J.NativeB)||!Finite(J.AngularLimitsRad))
            return JointFail(TEXT("INVALID_RAW_FRAME_OR_LIMIT"));
        // Chaos's dynamic joint solver consumes connector translation and
        // rotation in GetComRelativeTransform; scale is not a joint DOF.
        // Preserve the actual positive, finite raw transforms in the draft.
        // Construct the rigid connector pose from exactly those native
        // position/rotation values, not from an inferred planar hinge.
        // Shape/body/mass/wrapper scale requirements are NOT changed.
        const FTransform LocalA(J.NativeA.GetRotation(),J.NativeA.GetTranslation(),FVector::OneVector);
        const FTransform LocalB(J.NativeB.GetRotation(),J.NativeB.GetTranslation(),FVector::OneVector);
        if(!Rigid(LocalA)||!Rigid(LocalB))return JointFail(TEXT("INVALID_RIGID_CONNECTOR"));
        JointIDs.Add(J.AssetIndex);JointNames.Add(J.Name);
        FXZJoint R;R.Name=J.Name;R.Child=J.Child;R.Parent=J.Parent;R.AssetIndex=J.AssetIndex;
        R.NativeA=J.NativeA;R.NativeB=J.NativeB;
        // Native connector position/rotation composed with the actual rigid
        // actor frame, preserving native endpoint order.
        R.WorldA=LocalA*A->BodyWorld;R.WorldB=LocalB*B->BodyWorld;
        if(!Rigid(R.WorldA)||!Rigid(R.WorldB))return JointFail(TEXT("WORLD_FRAME"));
        const FVector DA=R.WorldA.GetTranslation()-A->MassWorld.GetTranslation();
        const FVector DB=R.WorldB.GetTranslation()-B->MassWorld.GetTranslation();
        if(!Finite(DA)||!Finite(DB))return JointFail(TEXT("ANCHOR"));
        R.LocalAnchorA=XZ(DA);R.LocalAnchorB=XZ(DB);
        R.RawAngularLimitsRad=J.AngularLimitsRad;R.bNativeCollisionEnabled=J.bCollisionEnabled;
        R.SourceLimits=J.SourceLimits;R.SourceLimitGap=J.SourceLimitGap;
        R.RevoluteGeometry=MapRevoluteGeometry(R,R.RevoluteGap);
        // Unknown/oblique/coupled angular policy is not reduced to a guessed
        // hinge; retain the exact measured source settings and explicit gap.
        D.Joints.Add(MoveTemp(R));
    }
    D.Joints.Sort([](const FXZJoint& A,const FXZJoint& B){return A.AssetIndex<B.AssetIndex;});
    for(int32 I=0;I<D.Bodies.Num();++I)for(int32 J=I+1;J<D.Bodies.Num();++J){
        const auto& A=D.Bodies[I];const auto& B=D.Bodies[J];
        const bool bAsset=Asset.IsCollisionEnabled(A.AssetIndex,B.AssetIndex);
        bool bJoint=true;int32 Matches=0;
        for(const auto& Link:D.Joints)
            if((Link.Child==A.Bone&&Link.Parent==B.Bone)||(Link.Child==B.Bone&&Link.Parent==A.Bone)){
                ++Matches;bJoint&=Link.bNativeCollisionEnabled;
            }
        if(Matches>1)return Fail(TEXT("XZ_AMBIGUOUS_NATIVE_JOINT_PAIR"));
        for(const auto& SA:A.Shapes)for(const auto& SB:B.Shapes){
            if(!SA.Filter.IsValid()||!SB.Filter.IsValid()||!SA.Filter.IsSimValid()||!SB.Filter.IsSimValid())
                return Fail(TEXT("XZ_UNKNOWN_PAIR_FILTER"));
            FXZPair Pair;Pair.BodyA=A.AssetIndex;Pair.BodyB=B.AssetIndex;
            Pair.ShapeA=SA.NativeIndex;Pair.ShapeB=SB.NativeIndex;
            Pair.bAssetAllows=bAsset;Pair.bNativeJointAllows=bJoint;
            Pair.bNativeShapeEligible=SA.bNativeSimEligible&&SB.bNativeSimEligible;
            Pair.NativeNarrow=SA.Filter.NarrowFilter(SB.Filter);
            using E=Chaos::Filter::ENarrowFilterResult;
            if(Pair.NativeNarrow!=E::None&&Pair.NativeNarrow!=E::Block)
                return Fail(TEXT("XZ_UNKNOWN_NATIVE_NARROW_RESULT"));
            D.Pairs.Add(Pair);
        }
    }
    // A verified policy for the prospective dynamic rig is still missing.
    // The owner must bind effective native pair suppression and material /
    // planar joint semantics to this exact stamp before D32 may consume it.
    Gap=TEXT("XZ_EFFECTIVE_ACTIVE_PAIR_MATERIAL_AND_PLANAR_JOINT_POLICY_UNRESOLVED");
    return MoveTemp(D);
}

inline TOptional<FXZPolicyDraft> ReadActivePolicy(const FPrepared& P,const d32::World& Solver,FString& Gap,const std::vector<d32::Key>* Mixed=nullptr){
    auto Fail=[&](const TCHAR* Why)->TOptional<FXZPolicyDraft>{Gap=Why;return {};};
    if(!P.XZDraft.IsSet()) {Gap=P.XZGap;return {};}
    const auto& D=P.XZDraft.GetValue();
    if(D.Stamp!=P.Capsule.stamp||D.Capsule!=P.Capsule.capsule||
       D.Pawn!=P.Pawn||D.Mesh!=P.Mesh||D.World!=P.World||D.NativeFrame!=P.NativeFrame||
       D.Bodies.Num()!=23||D.Joints.Num()!=22)
        return Fail(TEXT("XZ_POLICY_DESCRIPTOR_BINDING"));
    auto Readback=d32::p3::RigPolicyBoundary::read(Solver,P.Capsule,Mixed);
    if(!Readback)return Fail(TEXT("XZ_POLICY_D32_BOUNDARY_OR_RECORD_CLOSURE"));
    FXZPolicyDraft Result;Result.Descriptor=D;Result.Domain=MoveTemp(*Readback);
    // The value-owned descriptor now carries real material source values.
    // Unknown source material stays explicitly unresolved, not zero/default.
    for(const auto& Body:D.Bodies)for(const auto& S:Body.Shapes){
        ++Result.SourceMaterialShapes;
        if(S.SourceMaterial.IsSet())++Result.SourceMaterialsRead;
        else if(Result.FirstSourceMaterialGap.IsEmpty())
            Result.FirstSourceMaterialGap=FString::Printf(TEXT("XZ_MATERIAL_%s_SHAPE_%d:%s"),*Body.Bone.ToString(),S.NativeIndex,*S.MaterialGap);
    }
    for(const auto& J:D.Joints){
        if(J.SourceLimits.IsSet())++Result.JointSourceRead;
        if(J.RevoluteGeometry.IsSet())++Result.JointRevoluteMapped;
        else if(Result.FirstJointLimitGap.IsEmpty())
            Result.FirstJointLimitGap=FString::Printf(TEXT("XZ_JOINT_%s_INDEX_%d:%s"),*J.Name.ToString(),J.AssetIndex,*J.RevoluteGap);
    }
    using namespace d32::p3;
    auto Shape=[&](int32 BodyID,int32 ShapeID)->const FXZShape*{
        if(!D.Bodies.IsValidIndex(BodyID)||D.Bodies[BodyID].AssetIndex!=BodyID)return nullptr;
        return D.Bodies[BodyID].Shapes.FindByPredicate([&](const FXZShape& S){return S.NativeIndex==ShapeID;});
    };
    // CP27 produces lexicographically ordered complete cross-body pairs.
    // Revisit exactly that sequence; no missing, reordered or duplicate pair.
    int32 At=0;
    for(int32 I=0;I<D.Bodies.Num();++I)for(int32 J=I+1;J<D.Bodies.Num();++J){
        const auto& A=D.Bodies[I];const auto& B=D.Bodies[J];
        if(A.AssetIndex!=I||B.AssetIndex!=J||A.Shapes.IsEmpty()||B.Shapes.IsEmpty())
            return Fail(TEXT("XZ_POLICY_BODY_ROSTER"));
        for(const auto& SA:A.Shapes)for(const auto& SB:B.Shapes){
            if(!D.Pairs.IsValidIndex(At))return Fail(TEXT("XZ_POLICY_PAIR_MISSING"));
            const auto& Pair=D.Pairs[At++];
            if(Pair.BodyA!=I||Pair.BodyB!=J||Pair.ShapeA!=SA.NativeIndex||Pair.ShapeB!=SB.NativeIndex||
               Shape(I,Pair.ShapeA)!=&SA||Shape(J,Pair.ShapeB)!=&SB)
                return Fail(TEXT("XZ_POLICY_PAIR_IDENTITY"));
            if(!SA.Filter.IsValid()||!SB.Filter.IsValid()||!SA.Filter.IsSimValid()||!SB.Filter.IsSimValid())
                return Fail(TEXT("XZ_POLICY_UNKNOWN_FILTER"));
            using E=Chaos::Filter::ENarrowFilterResult;
            const auto Narrow=SA.Filter.NarrowFilter(SB.Filter);
            if((Narrow!=E::None&&Narrow!=E::Block)||Narrow!=Pair.NativeNarrow||
               Pair.bNativeShapeEligible!=(SA.bNativeSimEligible&&SB.bNativeSimEligible))
                return Fail(TEXT("XZ_POLICY_SHAPE_RULE_DRIFT"));
            // These asset/joint rules came from the single original native
            // scene capture, not a received packet or guessed material.
            FXZInternalRule Row;Row.BodyA=I;Row.BodyB=J;Row.ShapeA=SA.NativeIndex;Row.ShapeB=SB.NativeIndex;
            Row.Decision=originalRigRule(Pair.bAssetAllows,Pair.bNativeJointAllows,Narrow==E::Block,
                                         Pair.bNativeShapeEligible,SA.bProbe||SB.bProbe);
            // The result is tied to this exact verified row, descriptor stamp,
            // native shape indices and source material handles, not just a
            // material class name. It survives the scene read by value.
            if(SA.SourceMaterial.IsSet()&&SB.SourceMaterial.IsSet()){
                Row.SourceMix=MixSourcePair(SA.SourceMaterial.GetValue(),SB.SourceMaterial.GetValue());
                if(Row.SourceMix.IsSet())++Result.SourcePairMixes;
            }
            if(Row.Decision.rule==RigPairRule::RequireSuppression)++Result.InternalSuppressed;
            else{
                ++Result.InternalPending;
                if(Row.SourceMix.IsSet()&&Row.SourceMix.GetValue().bScalarContactTarget){
                    ++Result.PendingScalarTargets;
                    if(!Row.SourceMix.GetValue().bNominalDefaultB2Matches)++Result.PendingNominalDefaultMismatches;
                }
            }
            Result.Internal.Add(MoveTemp(Row));
        }
    }
    if(At!=D.Pairs.Num())return Fail(TEXT("XZ_POLICY_EXTRA_PAIR"));
    // Each environment record has a rule for every prospective rig shape:
    // zero mask + group zero forbids any category, otherwise pending mapping.
    // The old capsule is not an environment target after handoff.
    for(const auto& B:Result.Domain.bodies){
        if(B.key==D.Capsule)continue;
        if(B.everyProspectiveRigShape.rule==RigPairRule::RequireSuppression)++Result.EnvironmentSuppressed;
        else ++Result.EnvironmentPending;
    }
    // Readback of existing D32 materials/joint suppression is authoritative
    // for the existing bodies only. No material assignment or hinge limits
    // are derivable for a new rig from those values.
    // Even complete GT source material values do not prove the actual PT
    // per-particle override, contact mixing, or prospective D32 policy.
    if(!Result.FirstSourceMaterialGap.IsEmpty())Gap=Result.FirstSourceMaterialGap;
    else if(Result.SourcePairMixes!=Result.Internal.Num())Gap=TEXT("XZ_POLICY_SOURCE_PAIR_MIX_INCOMPLETE");
    else if(Result.PendingScalarTargets!=Result.InternalPending)Gap=TEXT("XZ_POLICY_NONSCALAR_SOURCE_CONTACT_TARGET_REQUIRED");
    else{
        Result.DisabledRoute=BuildDisabledD32Route(Result,Result.DisabledRouteGap);
        if(!Result.DisabledRoute.IsSet())Gap=Result.DisabledRouteGap;
        else if(!Result.FirstJointLimitGap.IsEmpty())Gap=Result.FirstJointLimitGap;
        else Gap=TEXT("XZ_POLICY_EFFECTIVE_PT_PAIR_RECEIPT_DEFAULT_MIX_PROVENANCE_ENVIRONMENT_JOINT_RESPONSE_AND_TRANSFER_REQUIRED");
    }
    return MoveTemp(Result);
}

struct FSlot{
    FName Bone;FBodyInstance* Instance=nullptr;FPhysicsActorHandle Handle=nullptr;int32 AssetIndex=INDEX_NONE;
};
// CP30: keep the exact original selection contract, but return the
// first failing predicate and a bounded witness of the possessed pawn's
// real components. No cached mesh pointer, initialization or physics setter.
struct FOriginalMeshWitness{
    int32 Count=INDEX_NONE;
    FString Gap=TEXT("MESH_NOT_INSPECTED"),Selected,Lineage;
    TArray<FString> Rows;
};
inline FString MeshObservation(const USkeletalMeshComponent* M){
    if(!IsValid(M))return TEXT("invalid_component");
    const auto* SM=M->GetSkeletalMeshAsset();
    const auto* Anim=M->GetAnimInstance();
    return FString::Printf(TEXT("component=%s;owner=%s;world=%s;class=%s;asset=%s;skeleton=%s;physics_asset=%s;anim=%s;registered=%d;begun=%d;physics_valid=%d"),
        *Path(M),*Path(M->GetOwner()),*Path(M->GetWorld()),*Path(M->GetClass()),*Path(SM),
        *Path(IsValid(SM)?SM->GetSkeleton():nullptr),*Path(M->GetPhysicsAsset()),
        *Path(IsValid(Anim)?Anim->GetClass():nullptr),
        int32(M->IsRegistered()),int32(M->HasBegunPlay()),int32(M->HasValidPhysicsState()));
}
inline USkeletalMeshComponent* OriginalMesh(APawn& Pawn,FOriginalMeshWitness& W){
    auto Fail=[&](const TCHAR* Why)->USkeletalMeshComponent*{W.Gap=Why;return nullptr;};
    TArray<USkeletalMeshComponent*> Meshes;Pawn.GetComponents(Meshes);
    W.Count=Meshes.Num();
    if(Meshes.Num()<1||Meshes.Num()>2)return Fail(TEXT("MESH_ROSTER_COUNT"));
    for(auto* M:Meshes)W.Rows.Add(MeshObservation(M));
    USkeletalMeshComponent* Original=nullptr;
    for(auto* M:Meshes){
        if(!IsValid(M))return Fail(TEXT("MESH_COMPONENT_INVALID"));
        if(M->GetOwner()!=&Pawn)return Fail(TEXT("MESH_COMPONENT_OWNER"));
        if(M->GetWorld()!=Pawn.GetWorld())return Fail(TEXT("MESH_COMPONENT_WORLD"));
        if(Path(M->GetClass())!=TEXT("/Script/Engine.SkeletalMeshComponent"))return Fail(TEXT("MESH_COMPONENT_CLASS"));
        if(M->GetFName()==FName(TEXT("SkeletalMesh"))){
            W.Selected=Path(M);
            if(Original)return Fail(TEXT("MESH_ORIGINAL_DUPLICATE"));
            if(Path(M)!=Path(&Pawn)+TEXT(".SkeletalMesh"))return Fail(TEXT("MESH_ORIGINAL_PATH"));
            auto* SM=M->GetSkeletalMeshAsset();
            if(Path(SM)!=MeshPath)return Fail(TEXT("MESH_ORIGINAL_ASSET"));
            if(Path(M->GetPhysicsAsset())!=AssetPath)return Fail(TEXT("MESH_ORIGINAL_PHYSICS_ASSET"));
            if(Path(SM->GetSkeleton())!=SkeletonPath)return Fail(TEXT("MESH_ORIGINAL_SKELETON"));
            if(!M->GetAnimInstance())return Fail(TEXT("MESH_ORIGINAL_ANIM_MISSING"));
            if(Path(M->GetAnimInstance()->GetClass())!=AnimPath)return Fail(TEXT("MESH_ORIGINAL_ANIM_CLASS"));
            const UObject* A=M;bool bTemplate=false;
            for(int32 I=0;I<8&&IsValid(A);++I){
                if(!W.Lineage.IsEmpty())W.Lineage+=TEXT(">");
                W.Lineage+=Path(A);
                if(Path(A)==TemplatePath){bTemplate=true;break;}
                const auto* Next=A->GetArchetype();if(Next==A)break;A=Next;
            }
            if(!bTemplate){
                // CP31 actual MESH17: the possessed original component is
                // instanced from the inherited Ragdoll template, whose own
                // archetype is the MoverBase template. UE resolves SCS/ICH
                // templates through generated superclasses. Do not equate
                // a matching asset or arbitrary parent template with lineage.
                const UObject* Ragdoll=M->GetArchetype();
                const UObject* Base=IsValid(Ragdoll)?Ragdoll->GetArchetype():nullptr;
                const auto* RagdollClass=IsValid(Ragdoll)?Cast<UClass>(Ragdoll->GetOuter()):nullptr;
                const auto* BaseClass=IsValid(Base)?Cast<UClass>(Base->GetOuter()):nullptr;
                bTemplate=IsValid(Ragdoll)&&IsValid(Base)&&Ragdoll!=M&&Base!=Ragdoll&&
                    Ragdoll->GetClass()==M->GetClass()&&Base->GetClass()==M->GetClass()&&
                    Path(Ragdoll)==TEXT("/AST_StateManager/Blueprints/Pawn/SandboxCharacter_MoverPlayer_Ragdoll.SandboxCharacter_MoverPlayer_Ragdoll_C:SkeletalMesh_GEN_VARIABLE")&&
                    Path(Base)==TEXT("/AST_StateManager/Blueprints/Pawn/SandboxCharacter_MoverBase.SandboxCharacter_MoverBase_C:SkeletalMesh_GEN_VARIABLE")&&
                    IsValid(RagdollClass)&&IsValid(BaseClass)&&
                    Path(RagdollClass)==TEXT("/AST_StateManager/Blueprints/Pawn/SandboxCharacter_MoverPlayer_Ragdoll.SandboxCharacter_MoverPlayer_Ragdoll_C")&&
                    Path(BaseClass)==TEXT("/AST_StateManager/Blueprints/Pawn/SandboxCharacter_MoverBase.SandboxCharacter_MoverBase_C")&&
                    Pawn.GetClass()!=RagdollClass&&Pawn.GetClass()->IsChildOf(RagdollClass)&&
                    RagdollClass!=BaseClass&&RagdollClass->IsChildOf(BaseClass);
            }
            if(!bTemplate)return Fail(TEXT("MESH_ORIGINAL_TEMPLATE_LINEAGE"));
            Original=M;
        }else{
            // Same explicit accessory whitelist as CP28; never select it.
            const FString Prefix=TEXT("SkeletalMeshComponent_"),Name=M->GetName();
            const FString Suffix=Name.StartsWith(Prefix,ESearchCase::CaseSensitive)?Name.RightChop(Prefix.Len()):FString();
            bool bNumeric=!Suffix.IsEmpty()&&Suffix.Len()<=10;
            for(TCHAR Ch:Suffix)bNumeric&=Ch>=TEXT('0')&&Ch<=TEXT('9');
            auto* SM=M->GetSkeletalMeshAsset();
            if(!bNumeric)return Fail(TEXT("MESH_ACCESSORY_NAME"));
            if(!IsValid(SM)||Path(SM)!=TEXT("/AST_InventorySystem/Acces/SKM_Backpack.SKM_Backpack"))
                return Fail(TEXT("MESH_ACCESSORY_ASSET"));
            if(!IsValid(SM->GetSkeleton())||SM->GetSkeleton()->GetFName()!=FName(TEXT("SKM_Backpack_Skeleton")))
                return Fail(TEXT("MESH_ACCESSORY_SKELETON"));
            if(!IsValid(SM->GetPhysicsAsset())||SM->GetPhysicsAsset()->GetFName()!=FName(TEXT("SKM_Backpack_PhysicsAsset")))
                return Fail(TEXT("MESH_ACCESSORY_PHYSICS_ASSET"));
            if(M->GetPhysicsAsset()!=SM->GetPhysicsAsset())return Fail(TEXT("MESH_ACCESSORY_PHYSICS_OVERRIDE"));
            if(!M->GetAnimInstance())return Fail(TEXT("MESH_ACCESSORY_ANIM_MISSING"));
            if(Path(M->GetAnimInstance()->GetClass())!=TEXT("/AST_InventorySystem/Acces/BackpackABP.BackpackABP_C"))
                return Fail(TEXT("MESH_ACCESSORY_ANIM_CLASS"));
        }
    }
    if(!Original)return Fail(TEXT("MESH_ORIGINAL_MISSING"));
    W.Gap=TEXT("MESH_IDENTITY_PASS");
    return Original;
}
// Only the server-selected remote member of the already validated two-member
// pilot may supply the original native roster. No client mutation admission.
inline bool OriginalAuthorityRole77(APawn& Pawn,bool Mixed){
    if(Pawn.IsLocallyControlled())return true;
    const auto* PC=Cast<APlayerController>(Pawn.GetController());
    return Mixed&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigMPClientOwner77"))&&
        Pawn.GetNetMode()==NM_ListenServer&&Pawn.HasAuthority()&&PC&&PC->HasAuthority()&&
        !PC->IsLocalController()&&PC->GetPawn()==&Pawn&&PC->GetNetConnection()!=nullptr&&
        Pawn.GetRemoteRole()==ROLE_AutonomousProxy;
}
inline FPrepared Prepare(APawn& Pawn,d32::World& Solver,d32::Key Capsule,uint64 Player,uint64 Generation,
                         float Radius,float Half,uint64 Tick,uint64 Revision,int32 NativeFrame,FThreadRequest62* ThreadRequest=nullptr,const std::vector<d32::Key>* Mixed=nullptr){
    if(ThreadRequest)*ThreadRequest=FThreadRequest62{};
    FPrepared Out;Out.Pawn=Path(&Pawn);Out.World=Path(Pawn.GetWorld());Out.NativeFrame=NativeFrame;
    Out.BoundaryTick=Tick;Out.BoundaryRevision=Revision;Out.BoundaryEpoch=Capsule.epoch;
    auto Stop=[&](const TCHAR* Why){Out.Gap=Why;Out.XZDraft.Reset();Out.XZGap=Why;Out.PolicyDraft.Reset();Out.PolicyGap=Why;return MoveTemp(Out);};
    if(!IsInGameThread()||!Pawn.HasAuthority()||!OriginalAuthorityRole77(Pawn,Mixed&&Mixed->size()==2)||
       (Pawn.GetNetMode()!=NM_Standalone&&!(Mixed&&Mixed->size()==2&&Pawn.GetNetMode()==NM_ListenServer&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigMP77"))))||Path(Pawn.GetClass())!=PawnClass||
       !Pawn.GetController()||Pawn.GetController()->GetPawn()!=&Pawn||
       !Pawn.HasActorBegunPlay()||!Pawn.IsActorInitialized()||Pawn.IsActorBeingDestroyed()||
       !Solver.healthy()||Solver.tick()!=Tick||!Tick||Solver.rev()!=Revision||
       !Solver.valid(Capsule))return Stop(TEXT("AUTHORITY_OR_BOUNDARY_IDENTITY"));
    const auto NativeCapsule=Solver.nativeBody(Capsule);
    if(!b2Body_IsValid(NativeCapsule)||!Solver.bindingValid(Capsule)||
       b2Body_GetType(NativeCapsule)!=b2_dynamicBody||!b2Body_GetMotionLocks(NativeCapsule).angularZ)
        return Stop(TEXT("ACTUAL_SOLVER_CAPSULE_BINDING"));
    TArray<UCapsuleComponent*> Caps;Pawn.GetComponents(Caps);
    if(Caps.Num()!=1||!IsValid(Caps[0])||Caps[0]->GetOwner()!=&Pawn||Caps[0]->IsSimulatingPhysics()||
       !FMath::IsNearlyEqual(Caps[0]->GetScaledCapsuleRadius(),Radius,.01f)||
       !FMath::IsNearlyEqual(Caps[0]->GetScaledCapsuleHalfHeight(),Half,.01f))
        return Stop(TEXT("ORIGINAL_CAPSULE_IDENTITY_OR_SHAPE"));
    Out.Capsule={{Capsule.epoch,Tick,Revision,Player,Generation,0},d32::p3::Owner::Capsule,
        Capsule,{},{},Solver.highWater(),Radius,Half,b2Body_GetMass(NativeCapsule)};
    Out.CapsulePose=Solver.pose(Capsule);Out.CapsuleSupport=Solver.ground(Capsule);
    if(!d32::p3::canTransition(Out.Capsule,Out.Capsule.stamp,true,45)||
       !d32::p3::validPose(Out.CapsulePose))return Stop(TEXT("CAPSULE_STATE_OR_PLAN_ID_SPACE"));
    Out.bCapsuleObserved=true;
    FOriginalMeshWitness MeshWitness;
    auto* Mesh=OriginalMesh(Pawn,MeshWitness);
    // Keep the previous short-circuit order and all admission predicates.
    if(Mesh){
        if(!Mesh->IsRegistered())MeshWitness.Gap=TEXT("MESH_ORIGINAL_NOT_REGISTERED");
        else if(!Mesh->HasBegunPlay())MeshWitness.Gap=TEXT("MESH_ORIGINAL_NOT_BEGUN_PLAY");
        else if(!Mesh->HasValidPhysicsState())MeshWitness.Gap=TEXT("MESH_ORIGINAL_INVALID_PHYSICS_STATE");
        else MeshWitness.Gap=TEXT("MESH_GATE_PASS");
    }
    // One bounded witness (at most two component rows and eight archetypes),
    // tied to the exact already-validated current pawn/capsule incarnation.
    UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_MESH17 native_frame=%d app_frame=%llu epoch=%llu revision=%llu player=%llu generation=%llu capsule=%llu pawn=%s count=%d selected=%s lineage=%s rows={%s} gap=%s"),
        NativeFrame,(unsigned long long)Tick,(unsigned long long)Capsule.epoch,(unsigned long long)Revision,
        (unsigned long long)Player,(unsigned long long)Generation,(unsigned long long)Capsule.id,*Out.Pawn,
        MeshWitness.Count,*MeshWitness.Selected,*MeshWitness.Lineage,*FString::Join(MeshWitness.Rows,TEXT("|")),*MeshWitness.Gap);
    if(!Mesh||MeshWitness.Gap!=TEXT("MESH_GATE_PASS"))return Stop(*MeshWitness.Gap);
    Out.Mesh=Path(Mesh);if(ThreadRequest)ThreadRequest->Mesh=Mesh;auto* Asset=Mesh->GetPhysicsAsset();
    if(!Asset||Asset->SkeletalBodySetups.Num()!=23||Asset->ConstraintSetup.Num()!=22)
        return Stop(TEXT("ORIGINAL_ASSET_ROSTER"));
    TArray<FSlot> Slots;TSet<int32> BodyIndices;TSet<FPhysicsActorHandle> Handles;
    // Resolve instances/GC-sensitive setup pointers outside scene read.
    for(const TCHAR* Bone:Bones){
        const FName Key(Bone);const int32 Index=Asset->FindBodyIndex(Key);
        if(Index<0||Index>=23||BodyIndices.Contains(Index)||Mesh->GetBoneIndex(Key)<0)
            return Stop(TEXT("BODY_BONE_ROSTER"));
        USkeletalBodySetup* Setup=Asset->SkeletalBodySetups[Index];
        auto* BI=Mesh->GetBodyInstance(Key,false);
        if(!IsValid(Setup)||Setup->GetFName()!=FName(ExpectedRigSetup(Key))||!BI||
           BI->OwnerComponent.Get()!=Mesh||BI->WeldParent||Mesh->GetBodyInstance(Key,true)!=BI||
           BI->GetBodySetup()!=Setup||!BI->GetPhysicsActor()||Handles.Contains(BI->GetPhysicsActor()))
            return Stop(TEXT("MISSING_OR_ALIASED_ORIGINAL_BODY"));
        const auto H=BI->GetPhysicsActor();Slots.Add({Key,BI,H,Index});Handles.Add(H);BodyIndices.Add(Index);
    }
    auto* Scene=Pawn.GetWorld()->GetPhysicsScene();
    auto* NativeSolver=Scene?Scene->GetSolver():nullptr;
    if(!Scene||!NativeSolver)return Stop(TEXT("NATIVE_SCENE_UNAVAILABLE"));
    TArray<FConstraintInstance*> Joints;TSet<int32> JointIndices;
    for(const auto& K:RigJoints){
        const int32 Index=Asset->FindConstraintIndex(FName(K.Name));
        if(Index<0||Index>=22||JointIndices.Contains(Index)||!IsValid(Asset->ConstraintSetup[Index])||
           Asset->ConstraintSetup[Index]->GetFName()!=FName(K.Template))
            return Stop(TEXT("ORIGINAL_JOINT_TEMPLATE_ROSTER"));
        auto* J=Mesh->GetConstraintInstanceByIndex(uint32(Index));
        if(!J||J->JointName!=FName(K.Name)||J->ConstraintBone1!=FName(K.Child)||J->ConstraintBone2!=FName(K.Parent))
            return Stop(TEXT("ORIGINAL_JOINT_INSTANCE_ROSTER"));
        const auto* Legacy=J->GetPhysicsScene();
        if(Legacy&&Legacy!=Scene)return Stop(TEXT("JOINT_SCENE_MISMATCH"));
        Joints.Add(J);JointIndices.Add(Index);
    }
    auto SlotFor=[&](FName Bone)->const FSlot*{
        return Slots.FindByPredicate([&](const FSlot& S){return S.Bone==Bone;});
    };
    // Single GT external-scene read at the existing common boundary. This
    // is not a Chaos completed solver step or proof of CP13 actuation.
    const bool bWitness27=FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDisabledOwnerProbe25"));
    const bool bHandLQuad49Capture=bWitness27&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigHandLQuad49"));
    const bool bRead=FPhysicsCommand::ExecuteRead(Scene,[&](){
        // All extra reads occur at the existing capture, not a second query.
        const bool bQuiet27=bWitness27&&WitnessQuietSolver27(*NativeSolver);
        const int32 Frame27=bQuiet27?NativeSolver->GetCurrentFrame():INDEX_NONE;
        const auto* Disable27=bQuiet27?IConsoleManager::Get().FindConsoleVariable(TEXT("p.Chaos.Joint.DisableSoftLimits")):nullptr;
        const int32 DisableBefore27=Disable27?Disable27->GetInt():INDEX_NONE;
        for(const auto& S:Slots){
            auto H=S.Handle;
            if(S.Instance->GetPhysicsActor()!=H||!FPhysicsInterface::IsValid(H)||
               H->GetSolverBase()!=NativeSolver||H->GetMarkedDeleted()){
                Out.Gap=TEXT("ACTUAL_BODY_HANDLE_OR_SCENE");return;
            }
            FBodyRow R;R.Bone=S.Bone;R.AssetIndex=S.AssetIndex;
            R.MassKg=FPhysicsInterface::GetMass_AssumesLocked(H);
            R.PrincipalInertia=FPhysicsInterface::GetLocalInertiaTensor_AssumesLocked(H);
            R.BodyWorld=FPhysicsInterface::GetGlobalPose_AssumesLocked(H);
            R.MassWorld=FPhysicsInterface::GetComTransform_AssumesLocked(H);
            R.MassLocal=FPhysicsInterface::GetComTransformLocal_AssumesLocked(H);
            R.Velocity=FPhysicsInterface::GetLinearVelocity_AssumesLocked(H);
            R.Omega=FPhysicsInterface::GetAngularVelocity_AssumesLocked(H);
            R.bKinematic=FPhysicsInterface::IsKinematic_AssumesLocked(H);
            if(!FMath::IsFinite(R.MassKg)||R.MassKg<=0||!Finite(R.PrincipalInertia)||
               R.PrincipalInertia.X<=0||R.PrincipalInertia.Y<=0||R.PrincipalInertia.Z<=0||
               !ValidTransform(R.BodyWorld)||!ValidTransform(R.MassWorld)||!ValidTransform(R.MassLocal)||
               !Finite(R.Velocity)||!Finite(R.Omega)){
                Out.Gap=TEXT("INVALID_ACTUAL_MASS_POSE_OR_VELOCITY");return;
            }
            // Actual principal tensor rotated onto world Y; kg cm2 -> kg m2.
            const FVector Axis=R.MassWorld.GetRotation().UnrotateVector(FVector(0,1,0));
            R.InertiaAboutWorldYKgM2=.0001*(R.PrincipalInertia.X*Axis.X*Axis.X+
                R.PrincipalInertia.Y*Axis.Y*Axis.Y+R.PrincipalInertia.Z*Axis.Z*Axis.Z);
            if(!FMath::IsFinite(R.InertiaAboutWorldYKgM2)||R.InertiaAboutWorldYKgM2<=0){
                Out.Gap=TEXT("INVALID_PROJECTED_INERTIA");return;
            }
            TArray<FPhysicsShapeHandle> Shapes;const int32 Count=S.Instance->GetAllShapes_AssumesLocked(Shapes);
            if(Count!=Shapes.Num()||Count<1||Count>8){Out.Gap=TEXT("SHAPE_COUNT_OR_ABSENT");return;}
            for(const auto& Shape:Shapes){
                if(!Shape.IsValid()||Shape.ActorRef!=H||S.Instance->GetOriginalBodyInstance(Shape)!=S.Instance){
                    Out.Gap=TEXT("ACTUAL_SHAPE_OWNER_UNPROVEN");return;
                }
                FShapeRow G;G.Type=int32(FPhysicsInterface::GetShapeType(Shape));
                G.WrapperLocal=FPhysicsInterface::GetLocalTransform(Shape);
                const auto& Geometry=Shape.GetGeometry();G.ImplicitType=int32(Geometry.GetType());
                if(!Geometry.HasBoundingBox()||!ValidTransform(G.WrapperLocal)){Out.Gap=TEXT("SHAPE_GEOMETRY_UNAVAILABLE");return;}
                const auto Box=Geometry.BoundingBox();G.Min=FVector(Box.Min());G.Max=FVector(Box.Max());
                if(!Finite(G.Min)||!Finite(G.Max)||G.Min.X>G.Max.X||G.Min.Y>G.Max.Y||G.Min.Z>G.Max.Z){
                    Out.Gap=TEXT("INVALID_ACTUAL_SHAPE_BOUNDS");return;
                }
                const auto Combined=FPhysicsInterface::GetCombinedShapeFilterData(Shape);
                const auto& Filter=Combined.GetShapeFilterData();
                G.bFilterValid=Filter.IsValid();G.bSimFilterValid=Filter.IsSimValid();
                G.Channel=int32(Filter.GetCollisionChannelIndex());G.BlockMask=Filter.GetBlockChannels();G.OverlapMask=Filter.GetOverlapChannels();
                G.bSimulation=FPhysicsInterface::IsSimulationShape(Shape);G.bQuery=FPhysicsInterface::IsQueryShape(Shape);
                // Retain original diagnostic rows even if the new candidate
                // is refused. Exact shape access only inside this scene read.
                G.NativeIndex=Shape.Shape->GetShapeIndex();FXZShape X;
                // OriginalMesh verified asset path and template; Slots verified setup44,
                // unique instance/actor; the checks above verified native shape owner.
                const bool bHandLSource=bHandLQuad49Capture&&S.Bone==FName(TEXT("hand_l"))&&S.AssetIndex==9&&Count==1;
                const bool bHandRSource=bHandLQuad49Capture&&Count==1&&
                    ((S.Bone==FName(TEXT("hand_r"))&&S.AssetIndex==13)||
                     (S.Bone==FName(TEXT("foot_l"))&&S.AssetIndex==18)||
                     (S.Bone==FName(TEXT("foot_r"))&&S.AssetIndex==21))&&
                    FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPTransfer66"))&&
                    FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPHandRQuad67"));
                if(ReadShapeXZ(Shape,R.BodyWorld,R.MassWorld,*NativeSolver,X,G.ProjectionGap,bHandLSource,bHandRSource))
                    G.Projected=MoveTemp(X);
                R.Shapes.Add(MoveTemp(G));
            }
            if(bWitness27)R.AssetRest27=WitnessAssetRest27(*Mesh->GetSkeletalMeshAsset(),R.Bone);
            Out.Bodies.Add(MoveTemp(R));
        }
        for(const auto& R:Out.Bodies){
            Out.MassKg+=R.MassKg;Out.COM+=R.MassWorld.GetTranslation()*R.MassKg;
            Out.LinearMomentumKgCmS+=R.Velocity*R.MassKg;
        }
        if(!FMath::IsFinite(Out.MassKg)||Out.MassKg<=0||!Finite(Out.COM)||!Finite(Out.LinearMomentumKgCmS)){
            Out.Gap=TEXT("INVALID_PROJECTED_AGGREGATE");return;
        }
        Out.COM/=Out.MassKg;Out.bMassProjectionReady=true;
        for(auto* J:Joints){
            const auto* A=SlotFor(J->ConstraintBone1);const auto* B=SlotFor(J->ConstraintBone2);
            const auto& H=J->ConstraintHandle;
            if(!A||!B||A==B||!H.IsValid()||!H.Constraint->IsType(Chaos::EConstraintType::JointConstraintType)){
                Out.Gap=TEXT("ACTUAL_JOINT_HANDLE_OR_ENDPOINT");return;
            }
            auto* Native=static_cast<Chaos::FJointConstraint*>(H.Constraint);
            auto* Proxy=Native->GetProxy();
            if(!Proxy||Proxy->GetType()!=EPhysicsProxyType::JointConstraintType||
               Proxy->GetSolverBase()!=NativeSolver||Proxy->GetMarkedDeleted()||
               FPhysicsUserData_Chaos::Get<FConstraintInstanceBase>(Native->GetUserData())!=static_cast<FConstraintInstanceBase*>(J)){
                Out.Gap=TEXT("ACTUAL_JOINT_PROXY_IDENTITY");return;
            }
            const auto& Objects=Native->GetPhysicsBodies();const auto& Proxies=Native->GetParticleProxies();
            if(A->Instance->GetPhysicsActor()!=A->Handle||B->Instance->GetPhysicsActor()!=B->Handle||
               !A->Handle->GetPhysicsObject()||!B->Handle->GetPhysicsObject()||
               Objects[0]!=A->Handle->GetPhysicsObject()||Objects[1]!=B->Handle->GetPhysicsObject()||
               Proxies[0]!=A->Handle||Proxies[1]!=B->Handle||Native->GetOutputData().bIsBroken){
                Out.Gap=TEXT("ACTUAL_JOINT_ORDERED_ENDPOINT_OR_BROKEN");return;
            }
            FJointRow R;R.Name=J->JointName;R.Child=J->ConstraintBone1;R.Parent=J->ConstraintBone2;R.AssetIndex=Asset->FindConstraintIndex(J->JointName);
            R.NativeA=FPhysicsInterface::GetLocalPose(H,EConstraintFrame::Frame1);
            R.NativeB=FPhysicsInterface::GetLocalPose(H,EConstraintFrame::Frame2);
            const auto& Settings=Native->GetJointSettings();
            R.AngularLimitsRad=FVector(Settings.AngularLimits);R.bCollisionEnabled=Settings.bCollisionEnabled;
            R.SourceLimits=ReadJointSourceLimits(Settings,R.SourceLimitGap);
            if(bWitness27){
                // If the initial fence failed, still record the actual GT
                // source; never attempt a late opportunistic PT read.
                if(bQuiet27)R.Soft27=ReadSoftWitness27(Settings,*Native,*NativeSolver);
                else{R.Soft27.GT=WitnessSoftSource27(Settings);
                    ClearPTWitness27(R.Soft27,TEXT("PT_NO_QUIESCENT_SINGLE_THREAD_BOUNDARY"));}
            }
            if(!ValidTransform(R.NativeA)||!ValidTransform(R.NativeB)||!Finite(R.AngularLimitsRad)){
                Out.Gap=TEXT("INVALID_ACTUAL_JOINT_FRAME_OR_LIMIT");return;
            }
            if(ThreadRequest){
                FThreadJointKey62 K;K.Joint=Proxy->GetSyncTimestamp();
                K.A=A->Handle->GetSyncTimestamp();K.B=B->Handle->GetSyncTimestamp();
                K.AId=A->Handle->GetGameThreadAPI().UniqueIdx().Idx;K.BId=B->Handle->GetGameThreadAPI().UniqueIdx().Idx;
                K.AssetIndex=R.AssetIndex;
                if(!K.Joint.IsValid()||!K.A.IsValid()||!K.B.IsValid()||K.AId<0||K.BId<0||K.AId==K.BId||
                   ThreadRequest->Keys.ContainsByPredicate([&](const FThreadJointKey62& Old){return Old.Joint.Get()==K.Joint.Get();})){
                    Out.Gap=TEXT("PT62_GT_ROSTER_TOKEN");return;
                }
                ThreadRequest->Keys.Add(MoveTemp(K));
            }
            Out.Joints.Add(MoveTemp(R));
        }
        if(bWitness27&&bQuiet27){
            if(!WitnessQuietSolver27(*NativeSolver)||Frame27!=NativeSolver->GetCurrentFrame()||
               !Disable27||Disable27->GetInt()!=DisableBefore27)
                for(auto& J:Out.Joints)ClearPTWitness27(J.Soft27,TEXT("PT_CAPTURE_BOUNDARY_DRIFT"));
            else for(auto& J:Out.Joints)if(J.Soft27.bPT&&J.Soft27.ChaosFrame!=Frame27)
                ClearPTWitness27(J.Soft27,TEXT("PT_CAPTURE_FRAME_MISMATCH"));
        }
        Out.XZDraft=BuildXZDraft(Out,*Asset,Out.XZGap);
    });
    if(!bRead)return Stop(TEXT("SCENE_READ_FAILED"));
    if(Solver.tick()!=Tick||Solver.rev()!=Revision||!Solver.bindingValid(Capsule))
        return Stop(TEXT("COMMON_BOUNDARY_DRIFT"));
    // Same completed common D32 boundary, after the Chaos read and drift gate.
    Out.PolicyDraft=ReadActivePolicy(Out,Solver,Out.PolicyGap,Mixed);
    if(Out.Gap.IsEmpty())Out.Gap=TEXT("NO_MEASURED_PLANAR_SHAPE_PAIR_POLICY_AND_SP_OWNER_HANDOFF");
    return Out;
}

// Recheck the current original mesh and every external joint generation
// after delivery; no PT handle access here, no replay of geometry capture.
inline bool VerifyThreadRequest62(APawn& Pawn,const FThreadRequest62& Q,bool bMixed=false){
    if(!IsInGameThread()||!Pawn.HasAuthority()||!OriginalAuthorityRole77(Pawn,bMixed)||
       (Pawn.GetNetMode()!=NM_Standalone&&!(bMixed&&Pawn.GetNetMode()==NM_ListenServer&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigMP77"))))||Q.Keys.Num()!=22)return false;
    FOriginalMeshWitness W;auto* Mesh=OriginalMesh(Pawn,W);
    if(!Mesh||Mesh!=Q.Mesh.Get()||!Mesh->IsRegistered()||!Mesh->HasValidPhysicsState())return false;
    auto* A=Mesh->GetPhysicsAsset();auto* Scene=Pawn.GetWorld()->GetPhysicsScene();
    if(!A||A->ConstraintSetup.Num()!=22||!Scene)return false;
    bool Valid=true;
    const bool Read=FPhysicsCommand::ExecuteRead(Scene,[&](){
        for(int32 I=0;I<22;++I){
            const auto& K=Q.Keys[I];const auto& Expected=RigJoints[I];
            const int32 Index=A->FindConstraintIndex(FName(Expected.Name));
            if(Index!=K.AssetIndex||Index<0||Index>=22||!IsValid(A->ConstraintSetup[Index])||
               A->ConstraintSetup[Index]->GetFName()!=FName(Expected.Template)){Valid=false;return;}
            auto* J=Mesh->GetConstraintInstanceByIndex(uint32(Index));
            auto* BA=Mesh->GetBodyInstance(FName(Expected.Child),false);
            auto* BB=Mesh->GetBodyInstance(FName(Expected.Parent),false);
            if(!J||J->JointName!=FName(Expected.Name)||J->ConstraintBone1!=FName(Expected.Child)||J->ConstraintBone2!=FName(Expected.Parent)||
               !BA||!BB||BA->WeldParent||BB->WeldParent||!BA->GetPhysicsActor()||!BB->GetPhysicsActor()||
               !J->ConstraintHandle.IsValid()||!J->ConstraintHandle.Constraint->IsType(Chaos::EConstraintType::JointConstraintType)){Valid=false;return;}
            auto* N=static_cast<Chaos::FJointConstraint*>(J->ConstraintHandle.Constraint);
            const auto* P=N->GetProxy();const auto HA=BA->GetPhysicsActor(),HB=BB->GetPhysicsActor();
            if(!P||P->GetMarkedDeleted()||P->GetSyncTimestamp().Get()!=K.Joint.Get()||
               HA->GetMarkedDeleted()||HB->GetMarkedDeleted()||HA->GetSyncTimestamp().Get()!=K.A.Get()||
               HB->GetSyncTimestamp().Get()!=K.B.Get()||HA->GetGameThreadAPI().UniqueIdx().Idx!=K.AId||
               HB->GetGameThreadAPI().UniqueIdx().Idx!=K.BId||
               N->GetParticleProxies()[0]!=HA||N->GetParticleProxies()[1]!=HB){Valid=false;return;}
        }
    });
    return Read&&Valid;
}

// DEC001: authored local four-corner section; pose-independent source binding.
// Project in the current COM/world-XZ zero-angle frame, like the other cores.
// The native policy still checks exact identity of the selected four points.
inline bool SelectHandLQuad49(bool bOptIn,const FXZBody& B,const FXZShape& S,
                            d32::p3::DisabledRigBodyProbe& X){
    if(!bOptIn||B.Bone!=FName(TEXT("hand_l"))||B.AssetIndex!=9||B.Shapes.Num()!=1||
       X.body!=9||X.shape!=0||S.NativeIndex!=0||!S.Wrappers.IsEmpty()||
       S.LeafType!=int32(Chaos::ImplicitObjectType::Box)||S.HandLLocalCore49.Num()!=4||
       X.radius!=float(0.27500000596046448*.01)||!Rigid(B.BodyWorld)||!Rigid(B.MassWorld))return false;
    std::array<b2Vec2,8> Core{};
    for(int32 K=0;K<4;++K){
        const auto& Local=S.HandLLocalCore49[K];
        if(!Finite(Local))return false;
        const FVector P=B.BodyWorld.TransformPositionNoScale(Local)-B.MassWorld.GetTranslation();
        if(!Finite(P))return false;
        Core[K]={float(P.X*.01),float(P.Z*.01)};
        if(!FMath::IsFinite(Core[K].x)||!FMath::IsFinite(Core[K].y))return false;
    }
    X.core=Core;X.count=4;
    return true;
}
// Exact native hull validity, not a tolerance adjustment. Only a geometrically
// unrepresentable source core may use an explicitly authored hand section.
inline bool ExactHandHull67(const d32::p3::DisabledRigBodyProbe& X,int32& Count){
    Count=0;if(X.count<3||X.count>8||!FMath::IsFinite(X.radius)||X.radius<0)return false;
    for(int32 I=0;I<X.count;++I)
        if(!FMath::IsFinite(X.core[I].x)||!FMath::IsFinite(X.core[I].y))return false;
    const auto H=b2ComputeHull(X.core.data(),X.count);Count=H.count;
    if(H.count!=X.count)return false;
    const auto P=b2MakePolygon(&H,X.radius);
    if(P.count!=X.count||P.radius!=X.radius)return false;
    for(int32 I=0;I<X.count;++I){
        int32 InHull=0,InPolygon=0;
        for(int32 J=0;J<X.count;++J){
            InHull+=int32(X.core[I].x==H.points[J].x&&X.core[I].y==H.points[J].y);
            InPolygon+=int32(X.core[I].x==P.vertices[J].x&&X.core[I].y==P.vertices[J].y);
        }
        if(InHull!=1||InPolygon!=1)return false;
    }
    return true;
}
inline bool SelectHandRQuad67(const FXZBody& B,const FXZShape& S,d32::p3::DisabledRigBodyProbe& X){
    const bool Identity=(B.Bone==FName(TEXT("hand_r"))&&B.AssetIndex==13)||
        (B.Bone==FName(TEXT("foot_l"))&&B.AssetIndex==18)||
        (B.Bone==FName(TEXT("foot_r"))&&B.AssetIndex==21);
    if(!Identity||B.Shapes.Num()!=1||
       X.body!=B.AssetIndex||X.shape!=0||S.NativeIndex!=0||
       S.LeafType!=int32(Chaos::ImplicitObjectType::Box)||S.HandRLocalCore67.Num()!=8||
       !Rigid(B.BodyWorld)||!Rigid(B.MassWorld)||!FMath::IsFinite(X.radius)||X.radius<0){
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_HAND_R_QUAD67 source_core=%d source_hull=-1 selected=0 source_valid=0 leaf=%d wrappers=%d local_points=%d body=%d gap=SOURCE_BINDING"),
            X.count,S.LeafType,S.Wrappers.Num(),S.HandRLocalCore67.Num(),B.AssetIndex);
        return false;
    }
    const int32 SourceCount=X.count;int32 SourceHull=0;
    if(ExactHandHull67(X,SourceHull)){
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_HAND_R_QUAD67 source_core=%d source_hull=%d selected=0 source_valid=1 radius_m=%.9g body=%d"),SourceCount,SourceHull,X.radius,B.AssetIndex);
        return true;
    }
    // Two fixed local diagonal sections (the left-hand section and its
    // mirrored diagonal). Both consist solely of actual native support
    // corners, so cannot expand the source projected convex geometry.
    // Choose the largest exact representable section; tie -> first.
    constexpr int32 Sections[12][4]={{1,5,6,2},{0,4,7,3},
        {0,1,6,7},{2,3,4,5},{0,2,5,7},{1,3,4,6},
        {0,1,2,3},{4,5,6,7},{0,1,4,5},{2,3,6,7},{0,2,4,6},{1,3,5,7}};
    auto Best=X;int32 Chosen=INDEX_NONE;double BestArea=0;
    const int32 SectionCount=B.AssetIndex==13?2:12;
    for(int32 I=0;I<SectionCount;++I){
        auto Candidate=X;Candidate.count=4;Candidate.core={};
        bool Valid=true;
        for(int32 K=0;K<4;++K){
            const auto& Local=S.HandRLocalCore67[Sections[I][K]];
            const auto P=B.BodyWorld.TransformPositionNoScale(Local)-B.MassWorld.GetTranslation();
            if(!Finite(Local)||!Finite(P)){Valid=false;break;}
            Candidate.core[K]={float(P.X*.01),float(P.Z*.01)};
        }
        int32 Hull=0;
        if(!Valid||!ExactHandHull67(Candidate,Hull))continue;
        const auto H=b2ComputeHull(Candidate.core.data(),4);
        double Area=0;for(int32 K=0;K<4;++K){const auto A=H.points[K],C=H.points[(K+1)%4];Area+=double(A.x)*C.y-double(A.y)*C.x;}
        Area=FMath::Abs(Area)*.5;
        if(Area>BestArea){BestArea=Area;Best=Candidate;Chosen=I;}
    }
    UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_HAND_R_QUAD67 source_core=%d source_hull=%d selected=%d source_valid=0 radius_m=%.9g section=%d area_m2=%.9g parity=0 body=%d"),
        SourceCount,SourceHull,Chosen==INDEX_NONE?0:4,X.radius,Chosen,BestArea,B.AssetIndex);
    if(Chosen==INDEX_NONE)return false;
    X=Best;return true;
}
// Only the common owner can supply a mutable World. This adapter does not
// change Prepare's read-only contract or enable a normal gameplay path.
inline d32::p3::DisabledRigReceipt ProbeDisabledAtOwner(const FPrepared& P,d32::World& Solver){
    using namespace d32::p3;
    DisabledRigReceipt Reject;Reject.gap="D32_DISABLED_OWNER_INPUT";
    if(!IsInGameThread()||!P.bCapsuleObserved||!P.PolicyDraft.IsSet())return Reject;
    const auto& Policy=P.PolicyDraft.GetValue();
    if(!Policy.DisabledRoute.IsSet()||Policy.JointSourceRead!=22||Policy.SourceMaterialsRead!=23)return Reject;
    const auto& D=Policy.Descriptor;const auto& R=Policy.DisabledRoute.GetValue();const auto& W=Policy.Domain;
    if(D.Stamp!=P.Capsule.stamp||D.Capsule!=P.Capsule.capsule||
       R.Stamp!=D.Stamp||R.Capsule!=D.Capsule||R.High!=W.highWater||R.WorldHash!=W.worldStateHash||
       D.Bodies.Num()!=23||D.Joints.Num()!=22||R.Shapes.Num()!=23||
       D.NativeFrame!=P.NativeFrame||D.Pawn!=P.Pawn||D.Mesh!=P.Mesh||D.World!=P.World)return Reject;
    std::array<DisabledRigBodyProbe,23> Bodies{};
    std::array<DisabledRigJointProbe,22> Joints{};
    const bool bHandLQuad49=FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigHandLQuad49"));
    int32 SelectedHandLQuad49=0;
    for(int32 I=0;I<23;++I){
        const auto& B=D.Bodies[I];const auto& Route=R.Shapes[I];
        if(B.AssetIndex!=I||B.Shapes.Num()!=1||Route.Body!=I)return Reject;
        const auto& S=B.Shapes[0];
        if(!S.SourceMaterial.IsSet()||Route.Shape!=S.NativeIndex||
           Route.SourceHandle!=S.SourceMaterial.GetValue().PackedHandle||S.CoreCm.Num()<1||S.CoreCm.Num()>8)return Reject;
        auto& X=Bodies[I];X.body=I;X.shape=S.NativeIndex;X.sourceHandle=Route.SourceHandle;
        X.center={float(B.CenterCm.X*.01),float(B.CenterCm.Y*.01)};
        X.count=S.CoreCm.Num();X.radius=float(S.RadiusCm*.01);
        X.mass=float(B.MassKg);X.inertia=float(B.InertiaKgM2);
        X.friction=Route.Friction;X.restitution=Route.Restitution;X.filter=Route.Filter;
        for(int32 K=0;K<X.count;++K)X.core[K]={float(S.CoreCm[K].X*.01),float(S.CoreCm[K].Y*.01)};
        SelectedHandLQuad49+=int32(SelectHandLQuad49(bHandLQuad49,B,S,X));
    }
    int32 Mapped=0;
    for(int32 I=0;I<22;++I){
        const auto& J=D.Joints[I];auto& X=Joints[I];
        if(J.AssetIndex!=I||!J.SourceLimits.IsSet())return Reject;
        X.index=I;X.source=true;
        X.a=D.Bodies.IndexOfByPredicate([&](const FXZBody& B){return B.Bone==J.Child;});
        X.b=D.Bodies.IndexOfByPredicate([&](const FXZBody& B){return B.Bone==J.Parent;});
        if(X.a<0||X.b<0||X.a==X.b)return Reject;
        X.mapped=J.RevoluteGeometry.IsSet();
        if(X.mapped){const auto& G=J.RevoluteGeometry.GetValue();++Mapped;
            X.localA=G.LocalA;X.localB=G.LocalB;X.limit=G.bEnableLimit;X.lower=G.Lower;X.upper=G.Upper;}
    }
    if(Mapped!=Policy.JointRevoluteMapped)return Reject;
    if(bHandLQuad49&&SelectedHandLQuad49!=1){
        Reject.gap="D32_DISABLED_HAND_L_QUAD49_SOURCE_BINDING";return Reject;
    }
    if(SelectedHandLQuad49==1){
        const auto& Q=Bodies[9];
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_HAND_L_QUAD49 body=9 shape=0 source_core=%d authored_core=4 radius_m=%.9g local_section=DEC001 pose_projected=1 core_m={%.9g,%.9g;%.9g,%.9g;%.9g,%.9g;%.9g,%.9g} parity=0 disabled_probe=1 admission=0"),
            D.Bodies[9].Shapes[0].CoreCm.Num(),Q.radius,Q.core[0].x,Q.core[0].y,Q.core[1].x,Q.core[1].y,Q.core[2].x,Q.core[2].y,Q.core[3].x,Q.core[3].y);
    }
    return RigPolicyBoundary::probeDisabled(Solver,P.Capsule,W,Bodies,Joints);
}
// Exactly one bounded packet following the existing owner receipt, sharing
// its value-owned FPrepared stamp. No additional read or physics operation.
inline void EmitNativeWitness27(const FPrepared& P,const d32::p3::DisabledRigReceipt& R){
    const auto& S=P.Capsule.stamp;
    const FString Stamp=FString::Printf(TEXT("%d,%llu,%llu,%llu,%llu,%llu,%llu"),P.NativeFrame,
        (unsigned long long)P.BoundaryTick,(unsigned long long)P.BoundaryEpoch,
        (unsigned long long)P.BoundaryRevision,(unsigned long long)S.player,
        (unsigned long long)S.pawnGeneration,(unsigned long long)P.Capsule.capsule.id);
    for(const auto& B:P.Bodies)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_WITNESS27_BODY stamp=%s index=%d bone=%s body_world=%s mass_world=%s mass_local=%s asset_rest_component=%s"),
        *Stamp,B.AssetIndex,*B.Bone.ToString(),*WitnessTransform27(B.BodyWorld),*WitnessTransform27(B.MassWorld),
        *WitnessTransform27(B.MassLocal),*B.AssetRest27);
    int32 GT=0,PT=0,Priority=0;
    for(const auto& J:P.Joints){
        const auto& W=J.Soft27;
        const bool bPriority=J.Name==FName(TEXT("foot_r"))||J.Name==FName(TEXT("UserConstraint_4"))||
            J.Name==FName(TEXT("UserConstraint_9"));
        GT+=W.GT!=TEXT("NA");PT+=W.bPT;Priority+=bPriority;
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_WITNESS27_JOINT stamp=%s index=%d joint=%s child=%s parent=%s priority=%d local_a=%s local_b=%s gt=%s pt=%s overrides=%s effective=%s flags=%s tolerances=%s container=%s chaos_frame=%d pt_read=%d gap=%s admission=0"),
            *Stamp,J.AssetIndex,*J.Name.ToString(),*J.Child.ToString(),*J.Parent.ToString(),int32(bPriority),
            *WitnessTransform27(J.NativeA),*WitnessTransform27(J.NativeB),*W.GT,*W.PT,*W.Overrides,*W.Effective,
            *W.Flags,*W.Tolerances,*W.Container,W.ChaosFrame,int32(W.bPT),*W.Gap);
    }
    UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_WITNESS27_END stamp=%s pawn=%s mesh=%s world=%s ref=CAPTURED_COM_WORLD_XZ_ZERO asset_ref=COMPONENT_REST_NOT_PHYSICS_BIND bodies=%d joints=%d gt=%d pt=%d priority=%d started=%d rollback=%d fatal=%d before_hash=%016llx after_hash=%016llx admission=0 get_up=NOT_RUN"),
        *Stamp,*P.Pawn,*P.Mesh,*P.World,P.Bodies.Num(),P.Joints.Num(),GT,PT,Priority,
        int32(R.started),int32(R.restored),int32(R.fatal),(unsigned long long)R.beforeHash,(unsigned long long)R.afterHash);
}
inline void EmitDisabledOwnerProbe(const FPrepared& P,const d32::p3::DisabledRigReceipt& R){
    const auto Frame=(unsigned long long)P.BoundaryTick,Rev=(unsigned long long)P.BoundaryRevision;
    // Do not emit a successful native row if snapshot restoration failed.
    if(R.restored)for(int32 I=0;I<23;++I){
        const auto& S=R.shapeRows[I];if(!S.read)continue;
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_D32_NATIVE25 app_frame=%llu revision=%llu body=%d type=%d friction=%.17g restitution=%.17g category=%016llx mask=%016llx group=%d mass=%.17g inertia=%.17g disabled=1 retained=0"),
            Frame,Rev,I,int32(S.type),double(S.material.friction),double(S.material.restitution),
            (unsigned long long)S.filter.categoryBits,(unsigned long long)S.filter.maskBits,S.filter.groupIndex,
            double(S.mass.mass),double(S.mass.rotationalInertia));
    }
    if(R.restored)for(int32 I=0;I<22;++I){
        const auto& J=R.jointRows[I];if(!J.read)continue;
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_D32_NATIVE_JOINT25 app_frame=%llu revision=%llu joint=%d limit=%d lower=%.17g upper=%.17g disabled=1 retained=0"),
            Frame,Rev,I,int32(J.limit),double(J.lower),double(J.upper));
    }
    UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_D32_OWNER25 app_frame=%llu revision=%llu epoch=%llu generation=%llu capsule=%llu shapes=%d/23 source_joints=%d/22 mapped=%d/22 native_joints=%d/22 started=%d rollback=%d fatal=%d before_hash=%016llx after_hash=%016llx first_index=%d gap=%s admission=0"),
        Frame,Rev,(unsigned long long)P.BoundaryEpoch,(unsigned long long)P.Capsule.stamp.pawnGeneration,
        (unsigned long long)P.Capsule.capsule.id,R.shapes,R.jointSources,R.mapped,R.joints,
        int32(R.started),int32(R.restored),int32(R.fatal),(unsigned long long)R.beforeHash,(unsigned long long)R.afterHash,R.firstIndex,UTF8_TO_TCHAR(R.gap));
    EmitNativeWitness27(P,R);
}
// DEC001/B: separate explicit designed profile preflight. Existing capture
// has already validated original asset/instance/constraint identities.
// Never turn this value plan into a PT witness, active permit or owner change.
inline d32::p3::designedSP::Result BuildDesignedSPPlan01(const FPrepared& P){
    using namespace d32::p3::designedSP;
    Result Reject;Reject.gap="DESIGNED_CAPTURE_BINDING";
    if(!IsInGameThread()||!P.bCapsuleObserved||!P.bMassProjectionReady||
       P.Capsule.owner!=d32::p3::Owner::Capsule||!P.PolicyDraft.IsSet())return Reject;
    const auto& D=P.PolicyDraft.GetValue().Descriptor;
    if(D.Stamp!=P.Capsule.stamp||D.Capsule!=P.Capsule.capsule||
       D.Pawn!=P.Pawn||D.Mesh!=P.Mesh||D.World!=P.World||
       D.NativeFrame!=P.NativeFrame||D.Bodies.Num()!=23||D.Joints.Num()!=22)return Reject;
    std::array<BodyInput,23> Bodies{};
    std::array<JointInput,22> Joints{};
    for(int32 I=0;I<23;++I){
        const auto& B=D.Bodies[I];
        Bodies[I]={B.AssetIndex,TCHAR_TO_UTF8(*B.Bone.ToString()),{B.CenterCm.X*.01,B.CenterCm.Y*.01},
            B.MassKg,B.InertiaKgM2,B.bKinematicAtCapture};
    }
    for(int32 I=0;I<22;++I){
        const auto& J=D.Joints[I];
        const int32 A=D.Bodies.IndexOfByPredicate([&](const FXZBody& B){return B.Bone==J.Child;});
        const int32 B=D.Bodies.IndexOfByPredicate([&](const FXZBody& V){return V.Bone==J.Parent;});
        Joints[I]={J.AssetIndex,TCHAR_TO_UTF8(*J.Name.ToString()),A,B,
            {J.LocalAnchorA.X*.01,J.LocalAnchorA.Y*.01},{J.LocalAnchorB.X*.01,J.LocalAnchorB.Y*.01},J.SourceLimits.IsSet()};
    }
    const auto& C=P.CapsulePose;
    return build({{double(C.p.x)*.01,double(C.p.z)*.01},{double(C.v.x)*.01,double(C.v.z)*.01},
                  P.Capsule.mass,C.angle,C.omega},Bodies,Joints);
}
// Only a future verified SP owner lease can consume this input. No UE
// call to enter/recover here; old mapper, part A, and PT remain unchanged.
struct FDesignedSPNativeInput01{
    d32::p3::designedSP::CapsuleInput Capsule;
    std::array<d32::p3::designedSP::BodyInput,23> Bodies{};
    std::array<d32::p3::designedSP::JointInput,22> Joints{};
    std::array<d32::p3::DisabledRigBodyProbe,23> Shapes{};
    d32::p3::RigD32PolicySnapshot Domain;
};
inline TOptional<FDesignedSPNativeInput01> BuildDesignedSPNativeInput01(const FPrepared& P,const d32::World& Solver,const std::vector<d32::Key>* Mixed=nullptr){
    using namespace d32::p3;
    if(!IsInGameThread()||!FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDesignedSPPlan01"))||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigHandLQuad49"))||!BuildDesignedSPPlan01(P).ok)return {};
    const auto& Policy=P.PolicyDraft.GetValue();const auto& D=Policy.Descriptor;
    if(Policy.SourceMaterialsRead!=23||Policy.JointSourceRead!=22)return {};
    auto Actual=RigPolicyBoundary::read(Solver,P.Capsule,Mixed);
    if(!Actual||Actual->stamp!=Policy.Domain.stamp||Actual->capsule!=Policy.Domain.capsule||
       Actual->highWater!=Policy.Domain.highWater||Actual->worldStateHash!=Policy.Domain.worldStateHash)return {};
    const auto id=Solver.nativeBody(P.Capsule.capsule);if(!b2Body_IsValid(id))return {};
    const auto c=b2Body_GetPosition(id),v=b2Body_GetLinearVelocity(id);
    FDesignedSPNativeInput01 Out;
    Out.Capsule={{c.x,c.y},{v.x,v.y},b2Body_GetMass(id),P.CapsulePose.angle,P.CapsulePose.omega};Out.Domain=*Actual;
    int32 Selected=0;
    for(int32 I=0;I<23;++I){
        const auto& B=D.Bodies[I];if(B.AssetIndex!=I||B.Shapes.Num()!=1)return {};
        const auto& S=B.Shapes[0];
        if(S.NativeIndex!=0||!S.SourceMaterial.IsSet()||S.CoreCm.Num()<1||S.CoreCm.Num()>8)return {};
        Out.Bodies[I]={B.AssetIndex,TCHAR_TO_UTF8(*B.Bone.ToString()),{B.CenterCm.X*.01,B.CenterCm.Y*.01},
            B.MassKg,B.InertiaKgM2,B.bKinematicAtCapture};
        auto& X=Out.Shapes[I];X.body=I;X.shape=S.NativeIndex;X.sourceHandle=S.SourceMaterial.GetValue().PackedHandle;
        X.center={float(B.CenterCm.X*.01),float(B.CenterCm.Y*.01)};X.count=S.CoreCm.Num();X.radius=float(S.RadiusCm*.01);
        for(int32 K=0;K<X.count;++K)X.core[K]={float(S.CoreCm[K].X*.01),float(S.CoreCm[K].Y*.01)};
        // Native b2CreateCapsuleShape rejects a core at/below LINEAR_SLOP.
        // Authored SP profile: the midpoint disk is contained in the
        // original swept segment; mass, inertia and joint frames unchanged.
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPTransfer66"))&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPShortCapsule69"))&&X.count==2){
            const float Slop=B2_LINEAR_SLOP;
            const float L2=b2DistanceSquared(X.core[0],X.core[1]);
            if(!FMath::IsFinite(Slop)||Slop<=0||b2_lengthUnitsPerMeter!=1.f||
               !FMath::IsFinite(L2)||!FMath::IsFinite(X.radius)||X.radius<=0)return {};
            if(L2<=Slop*Slop){
                if(S.LeafType!=int32(Chaos::ImplicitObjectType::Capsule))return {};
                const b2Vec2 Mid{.5f*(X.core[0].x+X.core[1].x),.5f*(X.core[0].y+X.core[1].y)};
                if(!FMath::IsFinite(Mid.x)||!FMath::IsFinite(Mid.y))return {};
                X.core={};X.core[0]=Mid;X.count=1;
                UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SHORT_CAPSULE69 body=%d length_m=%.9g slop_m=%.9g units=%.9g radius_m=%.9g midpoint_x=%.9g midpoint_z=%.9g selected=circle parity=0"),
                    I,FMath::Sqrt(L2),Slop,b2_lengthUnitsPerMeter,X.radius,Mid.x,Mid.y);
            }
        }
        Selected+=int32(SelectHandLQuad49(true,B,S,X));
        if((I==13||I==18||I==21)&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPTransfer66"))&&
           FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPHandRQuad67"))&&!SelectHandRQuad67(B,S,X))return {};
    }
    if(Selected!=1)return {};
    for(int32 I=0;I<22;++I){
        const auto& J=D.Joints[I];
        const int32 A=D.Bodies.IndexOfByPredicate([&](const FXZBody& B){return B.Bone==J.Child;});
        const int32 B=D.Bodies.IndexOfByPredicate([&](const FXZBody& V){return V.Bone==J.Parent;});
        Out.Joints[I]={J.AssetIndex,TCHAR_TO_UTF8(*J.Name.ToString()),A,B,
            {J.LocalAnchorA.X*.01,J.LocalAnchorA.Y*.01},{J.LocalAnchorB.X*.01,J.LocalAnchorB.Y*.01},J.SourceLimits.IsSet()};
    }
    if(!designedSP::build(Out.Capsule,Out.Bodies,Out.Joints).ok)return {};
    return Out;
}
inline void EmitDesignedSPPlan01(const FPrepared& P){
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDesignedSPPlan01")))return;
    const auto R=BuildDesignedSPPlan01(P);
    UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_DESIGNED_SP01 app_frame=%llu revision=%llu valid=%d first_index=%d gap=%s bodies=%d joints=%d mass_kg=%.17g mass_scale=%.17g max_anchor_m=%.17g momentum_x=%.17g momentum_z=%.17g angular_about_capsule=%.17g self_collision=0 terrain_only_design=1 drives=0 admission=0 owner_changed=0"),
        (unsigned long long)P.BoundaryTick,(unsigned long long)P.BoundaryRevision,int32(R.ok),R.index,UTF8_TO_TCHAR(R.gap),
        R.ok?23:0,R.ok?22:0,R.plan.mass,R.plan.scale,R.plan.maxResidual,R.plan.momentum.x,R.plan.momentum.z,R.plan.angularMomentum);
}
inline void Emit(const FPrepared& P){
    const auto Frame=(unsigned long long)P.BoundaryTick;
    const auto Rev=(unsigned long long)P.BoundaryRevision;
    UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_PREP02 native_frame=%d app_frame=%llu epoch=%llu revision=%llu pawn=%s mesh=%s world=%s capsule_observed=%d bodies=%d joints=%d source=GT_EXTERNAL_NOT_SOLVER_STEP owner_changed=0 admission=0 gap=%s"),
        P.NativeFrame,Frame,(unsigned long long)P.BoundaryEpoch,Rev,*P.Pawn,*P.Mesh,*P.World,int32(P.bCapsuleObserved),P.Bodies.Num(),P.Joints.Num(),*P.Gap);
    const auto* Policy=P.PolicyDraft.IsSet()?&P.PolicyDraft.GetValue():nullptr;
    const auto* Route=Policy&&Policy->DisabledRoute.IsSet()?&Policy->DisabledRoute.GetValue():nullptr;
    UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_POLICY15 app_frame=%llu revision=%llu draft=%d internal_suppress=%d internal_pending=%d env_suppress=%d env_pending=%d source_materials=%d/%d source_pair_mixes=%d/%d pending_scalar_targets=%d/%d pending_default_mismatch=%d disabled_route=%d route_shapes=%d route_mix_matches=%d route_internal_blocked=%d route_env_blocked=%d joint_source=%d/%d joint_revolute_geometry=%d/%d admission=0 gap=%s"),
        Frame,Rev,int32(Policy!=nullptr),Policy?Policy->InternalSuppressed:0,Policy?Policy->InternalPending:0,
        Policy?Policy->EnvironmentSuppressed:0,Policy?Policy->EnvironmentPending:0,
        Policy?Policy->SourceMaterialsRead:0,Policy?Policy->SourceMaterialShapes:0,
        Policy?Policy->SourcePairMixes:0,Policy?Policy->Internal.Num():0,
        Policy?Policy->PendingScalarTargets:0,Policy?Policy->InternalPending:0,
        Policy?Policy->PendingNominalDefaultMismatches:0,int32(Route!=nullptr),Route?Route->Shapes.Num():0,
        Route?Route->PendingMixMatches:0,Route?Route->SuppressedBlocked+Route->PendingBlocked:0,
        Route?Route->EnvironmentBlocked:0,Policy?Policy->JointSourceRead:0,Policy?Policy->Descriptor.Joints.Num():0,
        Policy?Policy->JointRevoluteMapped:0,Policy?Policy->Descriptor.Joints.Num():0,*P.PolicyGap);
    if(Route)for(const auto& S:Route->Shapes)
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_D32_DISABLED23 app_frame=%llu revision=%llu epoch=%llu capsule=%llu high=%llu world_hash=%016llx body=%d shape=%d handle=%u friction=%.17g restitution=%.17g category=%016llx mask=%016llx group=%d applied=0"),
            Frame,Rev,(unsigned long long)Route->Stamp.epoch,(unsigned long long)Route->Capsule.id,
            (unsigned long long)Route->High,(unsigned long long)Route->WorldHash,S.Body,S.Shape,S.SourceHandle,
            double(S.Friction),double(S.Restitution),(unsigned long long)S.Filter.categoryBits,(unsigned long long)S.Filter.maskBits,S.Filter.groupIndex);
    if(P.bCapsuleObserved)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_PREP02_CAP native_frame=%d app_frame=%llu key=%llu mass_kg=%.9g x_cm=%.9g z_cm=%.9g vx_cm_s=%.9g vz_cm_s=%.9g support=%llu normal_impulse_ns=%.9g"),
        P.NativeFrame,Frame,(unsigned long long)P.Capsule.capsule.id,P.Capsule.mass,P.CapsulePose.p.x,P.CapsulePose.p.z,
        P.CapsulePose.v.x,P.CapsulePose.v.z,(unsigned long long)P.CapsuleSupport.support.id,P.CapsuleSupport.normalImpulse);
    for(const auto& B:P.Bodies){
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_PREP02_BODY native_frame=%d app_frame=%llu bone=%s mass_kg=%.9g inertia_y_kgm2=%.9g kinematic=%d body_world=%s mass_world=%s mass_local=%s v_cm_s=%s omega_rad_s=%s inertia_principal_kgcm2=%s shapes=%d"),
            P.NativeFrame,Frame,*B.Bone.ToString(),B.MassKg,B.InertiaAboutWorldYKgM2,int32(B.bKinematic),*B.BodyWorld.ToString(),*B.MassWorld.ToString(),
            *B.MassLocal.ToString(),*B.Velocity.ToString(),*B.Omega.ToString(),*B.PrincipalInertia.ToString(),B.Shapes.Num());
        for(int32 I=0;I<B.Shapes.Num();++I){const auto& G=B.Shapes[I];
            const auto* X=G.Projected.IsSet()?&G.Projected.GetValue():nullptr;
            FString Core,Material;
            const auto* M=X&&X->SourceMaterial.IsSet()?&X->SourceMaterial.GetValue():nullptr;
            if(M)Material=FString::Printf(TEXT("handle=%u;friction=%.17g;static_friction=%.17g;restitution=%.17g;density=%.17g;linear_drag=%.17g;angular_drag=%.17g;base_impulse=%.17g;soft_thickness=%.17g;friction_mode=%d;restitution_mode=%d;soft_mode=%d"),
                M->PackedHandle,M->Friction,M->StaticFriction,M->Restitution,M->Density,M->LinearDrag,M->AngularDrag,M->BaseImpulse,M->SoftThickness,M->FrictionMode,M->RestitutionMode,M->SoftMode);
            if(X)for(const auto& V:X->CoreCm){
                if(!Core.IsEmpty())Core+=TEXT(";");
                Core+=FString::Printf(TEXT("%.17g,%.17g"),V.X,V.Y);
            }
            UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_PREP02_SHAPE native_frame=%d app_frame=%llu bone=%s index=%d type=%d implicit=%d wrapper=%s raw_min=%s raw_max=%s simulation=%d query=%d filter_valid=%d sim_filter_valid=%d channel=%d block=%016llx overlap=%016llx projected=%d native_index=%d leaf=%d core_cm={%s} radius_cm=%.17g material_count=%d source_material={%s} source_material_gap=%s gap=%s"),
                P.NativeFrame,Frame,*B.Bone.ToString(),I,G.Type,G.ImplicitType,*G.WrapperLocal.ToString(),*G.Min.ToString(),*G.Max.ToString(),
                int32(G.bSimulation),int32(G.bQuery),int32(G.bFilterValid),int32(G.bSimFilterValid),G.Channel,(unsigned long long)G.BlockMask,(unsigned long long)G.OverlapMask,
                int32(X!=nullptr),G.NativeIndex,X?X->LeafType:INDEX_NONE,*Core,X?X->RadiusCm:0.0,X?X->MaterialCount:INDEX_NONE,*Material,X?*X->MaterialGap:TEXT("SOURCE_MATERIAL_NOT_READ"),*G.ProjectionGap);}
    }
    for(const auto& J:P.Joints){
        const auto SA=J.NativeA.GetScale3D(),SB=J.NativeB.GetScale3D();
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_PREP02_JOINT native_frame=%d app_frame=%llu joint=%s child=%s parent=%s native_a=%s native_b=%s limits_raw_rad=%s collision=%d asset_index=%d raw_scale_a=%.17g,%.17g,%.17g raw_scale_b=%.17g,%.17g,%.17g"),
            P.NativeFrame,Frame,*J.Name.ToString(),*J.Child.ToString(),*J.Parent.ToString(),*J.NativeA.ToString(),*J.NativeB.ToString(),*J.AngularLimitsRad.ToString(),int32(J.bCollisionEnabled),J.AssetIndex,SA.X,SA.Y,SA.Z,SB.X,SB.Y,SB.Z);
    }
    if(P.XZDraft.IsSet())for(const auto& J:P.XZDraft.GetValue().Joints){
        const auto* S=J.SourceLimits.IsSet()?&J.SourceLimits.GetValue():nullptr;
        const auto* H=J.RevoluteGeometry.IsSet()?&J.RevoluteGeometry.GetValue():nullptr;
        const FVector A=J.WorldA.GetRotation().RotateVector(FVector(1,0,0)),
            B=J.WorldB.GetRotation().RotateVector(FVector(1,0,0));
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_JOINT_LIMIT24 app_frame=%llu revision=%llu epoch=%llu generation=%llu joint=%s index=%d source=%d linear_modes=%d,%d,%d twist=%d swing1=%d swing2=%d linear_limit_native=%.17g angular_limits_named_rad=%.17g,%.17g,%.17g linear_drives=%u angular_drives=%u soft=%d,%d,%d stiffness=%.17g parent_inv_mass=%.17g projection=%d shock=%d mass_condition=%d linear_solver=%d break_force=%.17g break_torque=%.17g linear_plasticity=%.17g angular_plasticity=%.17g transfer_scale=%.17g twist_axis_a=%.17g,%.17g,%.17g twist_axis_b=%.17g,%.17g,%.17g mapped=%d limit=%d lower=%.9g upper=%.9g native_twist=%.17g source_gap=%s geometry_gap=%s applied=0"),
            Frame,Rev,(unsigned long long)P.BoundaryEpoch,(unsigned long long)P.Capsule.stamp.pawnGeneration,
            *J.Name.ToString(),J.AssetIndex,int32(S!=nullptr),S?S->Linear[0]:INDEX_NONE,S?S->Linear[1]:INDEX_NONE,S?S->Linear[2]:INDEX_NONE,
            S?S->Twist:INDEX_NONE,S?S->Swing1:INDEX_NONE,S?S->Swing2:INDEX_NONE,
            S?S->LinearLimitNative:0.0,S?S->TwistRad:0.0,S?S->Swing1Rad:0.0,S?S->Swing2Rad:0.0,
            S?S->LinearDriveMask:0u,S?S->AngularDriveMask:0u,int32(S&&S->bSoftLinear),int32(S&&S->bSoftTwist),int32(S&&S->bSoftSwing),
            S?S->Stiffness:0.0,S?S->ParentInvMassScale:0.0,int32(S&&S->bProjection),int32(S&&S->bShock),
            int32(S&&S->bMassConditioning),int32(S&&S->bLinearSolver),S?S->LinearBreakForce:0.0,S?S->AngularBreakTorque:0.0,
            S?S->LinearPlasticityLimit:0.0,S?S->AngularPlasticityLimit:0.0,S?S->ContactTransferScale:0.0,
            A.X,A.Y,A.Z,B.X,B.Y,B.Z,int32(H!=nullptr),int32(H&&H->bEnableLimit),H?double(H->Lower):0.0,H?double(H->Upper):0.0,
            H?H->NativeTwistRad:0.0,*J.SourceLimitGap,*J.RevoluteGap);
    }
    if(P.bMassProjectionReady)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_PREP02_MASS native_frame=%d app_frame=%llu mass_kg=%.9g com_cm=%s momentum_kgcm_s=%s scope=MEASURED_ORIGINAL_ONLY"),
        P.NativeFrame,Frame,P.MassKg,*P.COM.ToString(),*P.LinearMomentumKgCmS.ToString());
    EmitDesignedSPPlan01(P);
}
}
