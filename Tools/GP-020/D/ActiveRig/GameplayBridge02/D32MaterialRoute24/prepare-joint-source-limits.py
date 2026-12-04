from pathlib import Path
import hashlib,json,difflib,subprocess,tempfile,shutil,re
r=Path(r'D:\PWGT\RIG-CP36-D32-MATERIAL-ROUTE-24')
rel='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigPrepareUE.h'
def sha(b):return hashlib.sha256(b).hexdigest()
def blob(b):return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
txraw=(r/'transaction.json').read_bytes();assert sha(txraw)=='d81ea0ec97bb96f38d877b838b210abed286225f0a1ee81ad015965faadef7f8'
tx=json.loads(txraw)
assert tx['state']=='RESTORED_SLOT_RELEASED' and (tx['source'],tx['trees'],tx['protected'],tx['saves'],tx['processes'])==(98,12,20,2,0)
assert tx['exit']==0 and tx['runtime']=={'status':'NOT_RUN_PLAN_ONLY','F9':0,'exit':None}
assert tx['candidate']['dllSHA256']=='79ae316a3f31fefd89b98c1bf7e2801a9900ebf2b8458ba1c25e63974581e3c6'
raw=(r/'Stage'/rel).read_bytes()
assert sha(raw)=='596fd17a2e15c61f77304aa5d3ec9489b78aeedd30075209576c0a6ff6dfed1b'
assert blob(raw)=='dddef8beae8ca1cee22ce238229c66f2e6bcbb75'
s=raw.decode();new=s
def rep(a,b):
 global new
 assert new.count(a)==1,a[:150]
 new=new.replace(a,b,1)
rep('#include "Chaos/PBDJointConstraintData.h"','#include "Chaos/PBDJointConstraintData.h"\n#include "Chaos/PBDJointConstraintUtilities.h"')
rep('struct FXZJoint{',r'''// Source-side joint constraints from the actual GT native joint settings.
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
struct FXZJoint{''')
rep('    bool bNativeCollisionEnabled=false;\n};','''    bool bNativeCollisionEnabled=false;
    TOptional<FXZJointSourceLimits> SourceLimits;
    FString SourceLimitGap=TEXT("JOINT_SOURCE_NOT_READ");
    TOptional<FXZRevoluteGeometry> RevoluteGeometry;
    FString RevoluteGap=TEXT("JOINT_REVOLUTE_NOT_MAPPED");
};''')
rep('    FVector AngularLimitsRad;bool bCollisionEnabled=false;\n};','''    FVector AngularLimitsRad;bool bCollisionEnabled=false;
    TOptional<FXZJointSourceLimits> SourceLimits;
    FString SourceLimitGap=TEXT("JOINT_SOURCE_NOT_READ");
};''')
rep('struct FXZPolicyDraft{','''// Exact geometric reduction for the limited cases whose source constraint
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
struct FXZPolicyDraft{''')
rep('    FString DisabledRouteGap=TEXT("D32_DISABLED_ROUTE_NOT_BUILT");','''    FString DisabledRouteGap=TEXT("D32_DISABLED_ROUTE_NOT_BUILT");
    int32 JointSourceRead=0,JointRevoluteMapped=0;
    FString FirstJointLimitGap;''')
rep('''        R.RawAngularLimitsRad=J.AngularLimitsRad;R.bNativeCollisionEnabled=J.bCollisionEnabled;
        // No reduction of twist/swing limits into a guessed planar hinge.
        D.Joints.Add(MoveTemp(R));''','''        R.RawAngularLimitsRad=J.AngularLimitsRad;R.bNativeCollisionEnabled=J.bCollisionEnabled;
        R.SourceLimits=J.SourceLimits;R.SourceLimitGap=J.SourceLimitGap;
        R.RevoluteGeometry=MapRevoluteGeometry(R,R.RevoluteGap);
        // Unknown/oblique/coupled angular policy is not reduced to a guessed
        // hinge; retain the exact measured source settings and explicit gap.
        D.Joints.Add(MoveTemp(R));''')
rep('''    using namespace d32::p3;
    auto Shape=''','''    for(const auto& J:D.Joints){
        if(J.SourceLimits.IsSet())++Result.JointSourceRead;
        if(J.RevoluteGeometry.IsSet())++Result.JointRevoluteMapped;
        else if(Result.FirstJointLimitGap.IsEmpty())
            Result.FirstJointLimitGap=FString::Printf(TEXT("XZ_JOINT_%s_INDEX_%d:%s"),*J.Name.ToString(),J.AssetIndex,*J.RevoluteGap);
    }
    using namespace d32::p3;
    auto Shape=''')
rep('''        Gap=Result.DisabledRoute.IsSet()?
            TEXT("XZ_POLICY_EFFECTIVE_PT_PAIR_RECEIPT_DEFAULT_MIX_PROVENANCE_ENVIRONMENT_JOINT_LIMITS_AND_TRANSFER_REQUIRED"):
            Result.DisabledRouteGap;''','''        if(!Result.DisabledRoute.IsSet())Gap=Result.DisabledRouteGap;
        else if(!Result.FirstJointLimitGap.IsEmpty())Gap=Result.FirstJointLimitGap;
        else Gap=TEXT("XZ_POLICY_EFFECTIVE_PT_PAIR_RECEIPT_DEFAULT_MIX_PROVENANCE_ENVIRONMENT_JOINT_RESPONSE_AND_TRANSFER_REQUIRED");''')
rep('''            R.AngularLimitsRad=FVector(Settings.AngularLimits);R.bCollisionEnabled=Settings.bCollisionEnabled;
            if(!ValidTransform''','''            R.AngularLimitsRad=FVector(Settings.AngularLimits);R.bCollisionEnabled=Settings.bCollisionEnabled;
            R.SourceLimits=ReadJointSourceLimits(Settings,R.SourceLimitGap);
            if(!ValidTransform''')
rep('''route_env_blocked=%d admission=0 gap=%s"),''','''route_env_blocked=%d joint_source=%d/%d joint_revolute_geometry=%d/%d admission=0 gap=%s"),''')
rep('''        Route?Route->EnvironmentBlocked:0,*P.PolicyGap);''','''        Route?Route->EnvironmentBlocked:0,Policy?Policy->JointSourceRead:0,Policy?Policy->Descriptor.Joints.Num():0,
        Policy?Policy->JointRevoluteMapped:0,Policy?Policy->Descriptor.Joints.Num():0,*P.PolicyGap);''')
rep('''    if(P.bMassProjectionReady)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_PREP02_MASS''',r'''    if(P.XZDraft.IsSet())for(const auto& J:P.XZDraft.GetValue().Joints){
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
    if(P.bMassProjectionReady)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_PREP02_MASS''')
assert new.count('owner_changed=0 admission=0')==1
assert new[new.index('inline TOptional<FXZD32DisabledRoute> BuildDisabledD32Route'):new.index('struct FPrepared{')]==s[s.index('inline TOptional<FXZD32DisabledRoute> BuildDisabledD32Route'):s.index('struct FPrepared{')]
assert new[new.index('inline bool ReadShapeXZ'):new.index('struct FShapeRow')]==s[s.index('inline bool ReadShapeXZ'):s.index('struct FShapeRow')]
assert 'b2World_Set' not in new and 'b2Shape_Set' not in new and 'b2Create' not in new
after=new.encode();out=r/'RigPrepareUE-joint-source-limits.h';out.open('xb').write(after)
patch=(f'diff --git a/{rel} b/{rel}\nindex {blob(raw)}..{blob(after)} 100644\n'+''.join(difflib.unified_diff(s.splitlines(keepends=True),new.splitlines(keepends=True),fromfile='a/'+rel,tofile='b/'+rel))).encode()
target=r/'CP36-native-joint-source-limits.patch';target.open('xb').write(patch)
git=shutil.which('git');assert git
with tempfile.TemporaryDirectory(prefix='check-',dir=r) as td:
 fpath=Path(td)/rel;fpath.parent.mkdir(parents=True);fpath.write_bytes(raw)
 for args in (['--check'],[],['--reverse','--check']):
  subprocess.run([git,'-c','core.autocrlf=false','apply',*args,str(target)],cwd=td,check=True,timeout=20)
 assert fpath.read_bytes()==after
 subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse',str(target)],cwd=td,check=True,timeout=20)
 assert fpath.read_bytes()==raw
engine=Path(r'D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Source\Runtime')
pins={}
for n,terms in [
 ('Experimental/Chaos/Public/Chaos/PBDJointConstraintData.h',('const FPBDJointSettings& GetJointSettings()const { return JointSettings.Read(); }',)),
 ('Experimental/Chaos/Public/Chaos/PBDJointConstraintTypes.h',('enum class EJointMotionType','enum class EJointAngularConstraintIndex','TVector<EJointMotionType, 3> LinearMotionTypes;','TVector<EJointMotionType, 3> AngularMotionTypes;','static inline const FVec3 TwistAxis()','bool bSoftTwistLimitsEnabled;','bool bAngularSLerpPositionDriveEnabled;','FReal ContactTransferScale;')),
 ('Experimental/Chaos/Private/Chaos/Joint/JointSolverConstraints.cpp',('EJointMotionType TwistMotion = JointSettings.AngularMotionTypes[(int32)EJointAngularConstraintIndex::Twist];','RowData.Limit = JointSettings.AngularLimits[(int32)EJointAngularConstraintIndex::Twist];')),
 ('Experimental/Chaos/Private/Chaos/Joint/PBDJointSolverGaussSeidel.cpp',('if (bLinearLocked[0] && bLinearLocked[1] && bLinearLocked[2])','FReal TwistAngleMax = JointSettings.AngularLimits[(int32)EJointAngularConstraintIndex::Twist];','else if (TwistAngle < -TwistAngleMax)')),
 ('Experimental/Chaos/Public/Chaos/PBDJointConstraintUtilities.h',('static CHAOS_API void GetTwistAxisAngle(',)),
 ('Experimental/Chaos/Private/Chaos/PBDJointConstraintUtilities.cpp',('const FRotation3 R01 = R0.Inverse() * R1;','Axis = R1 * FJointConstants::TwistAxis();','Angle = FPBDJointUtilities::GetTwistAngle(R01Twist);')),
 ('Experimental/ChaosCore/Public/Chaos/Rotation.h',('TRotation(const BaseQuat& Quat)',))]:
 b=(engine/n).read_bytes();src=b.decode('utf-8-sig').splitlines();hits={}
 for term in terms:
  hits[term]=[i+1 for i,l in enumerate(src) if term in l];assert hits[term],term
 pins[n]={'sha256':sha(b),'lines':hits}
for n,terms in [('Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/include/box2d/types.h',('typedef struct b2JointDef','The local frames are measured from the body','typedef struct b2RevoluteJointDef','Minimum of -0.99*pi radians.','Maximum of 0.99*pi radians.'))]:
 b=(r/'Stage'/n).read_bytes();src=b.decode('utf-8-sig').splitlines();hits={}
 for term in terms:
  hits[term]=[i+1 for i,l in enumerate(src) if term in l];assert hits[term],term
 pins[n]={'sha256':sha(b),'lines':hits}
proof={'status':'SOURCE_APPLY_REVERSE_PASS','compile':'NOT_RUN','runtime':'NOT_RUN','target':rel,'beforeSHA256':sha(raw),'beforeBlob':blob(raw),'afterSHA256':sha(after),'afterBlob':blob(after),'patchSHA256':sha(patch),'patchBlob':blob(patch),'patchBytes':len(patch),'postimageBytes':len(after),'buildOnlyReceipt':{'transactionSHA256':sha(txraw),'candidateSHA256':tx['candidate']['dllSHA256'],'state':tx['state'],'runtime':tx['runtime']},'sourcePins':pins,'scope':'actual original native joint motion/limit/drive settings read; exact narrow geometric reduction only; no native Box2D creation/readback, no dynamic equivalence, no active transfer, no global callback'}
(r/'joint-source-limits-proof.json').open('x',encoding='utf-8').write(json.dumps(proof,indent=2))
print(json.dumps(proof,ensure_ascii=False),flush=True)
