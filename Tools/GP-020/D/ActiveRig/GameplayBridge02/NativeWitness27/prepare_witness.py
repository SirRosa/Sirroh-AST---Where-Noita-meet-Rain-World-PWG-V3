#!/usr/bin/env python3
"""CP40: prepare exact reversible one-header witness patch in private scratch."""
from pathlib import Path
import hashlib,json,difflib,subprocess,shutil
root=Path(r'D:\PWGT\RIG-NATIVE-WITNESS-PREP-27')
parent=Path(r'D:\PWGT\RIG-PLANAR-PROFILE-26\D13Receiver')
prefix='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/'
path=prefix+'GP020P3/RigPrepareUE.h'
def sha(b):return hashlib.sha256(b).hexdigest()
def pins(b):return dict(sha256=sha(b),gitBlob=hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest(),bytes=len(b))
proof=json.loads((parent/'proof.json').read_bytes())
assert pins((parent/'CP38-owner-receiver-on-cb015729.patch').read_bytes())==proof['patch']
assert proof['patch']['sha256']=='9197de3249c4603d31773c805fed6d3e45dbd103d7c7476e7da54d7f7950b021'
before=(parent/'Postimage'/path).read_bytes()
assert pins(before)==proof['files'][path]['after']
assert sha(before)=='285b85b97b98d1b9846c074cb0b1b2a4a5f327cb8c2a1e74ab5d9e76e90cee74'
s=before.decode()
def rep(a,b):
    global s
    assert s.count(a)==1,a[:120]
    s=s.replace(a,b,1)
rep('#include "PBDRigidsSolver.h"','#include "PBDRigidsSolver.h"\n#include "PhysicsProxy/JointConstraintProxy.h"\n#include "Chaos/PBDJointConstraints.h"\n#include "HAL/IConsoleManager.h"\n#include "Misc/CommandLine.h"\n#include "Misc/Parse.h"')
rep('struct FBodyRow{\n','''// CP40 witness is diagnostic only; no native pointer escapes the scene read.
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
        !Solver.AreAnyTasksPending()&&!Solver.IsResimming();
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
struct FBodyRow{
''')
rep('    TArray<FShapeRow> Shapes;\n};\nstruct FJointRow{','    TArray<FShapeRow> Shapes;\n    FString AssetRest27=TEXT("NA");\n};\nstruct FJointRow{')
rep('    FString SourceLimitGap=TEXT("JOINT_SOURCE_NOT_READ");\n};\n// Value-owned, exact CP27 descriptor','    FString SourceLimitGap=TEXT("JOINT_SOURCE_NOT_READ");\n    FSoftWitness27 Soft27;\n};\n// Value-owned, exact CP27 descriptor')
rep('    const bool bRead=FPhysicsCommand::ExecuteRead(Scene,[&](){','''    const bool bWitness27=FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDisabledOwnerProbe25"));
    const bool bRead=FPhysicsCommand::ExecuteRead(Scene,[&](){
        // All extra reads occur at the existing capture, not a second query.
        const bool bQuiet27=bWitness27&&WitnessQuietSolver27(*NativeSolver);
        const int32 Frame27=bQuiet27?NativeSolver->GetCurrentFrame():INDEX_NONE;
        const auto* Disable27=bQuiet27?IConsoleManager::Get().FindConsoleVariable(TEXT("p.Chaos.Joint.DisableSoftLimits")):nullptr;
        const int32 DisableBefore27=Disable27?Disable27->GetInt():INDEX_NONE;''')
rep('            Out.Bodies.Add(MoveTemp(R));','''            if(bWitness27)R.AssetRest27=WitnessAssetRest27(*Mesh->GetSkeletalMeshAsset(),R.Bone);
            Out.Bodies.Add(MoveTemp(R));''')
rep('            R.SourceLimits=ReadJointSourceLimits(Settings,R.SourceLimitGap);','''            R.SourceLimits=ReadJointSourceLimits(Settings,R.SourceLimitGap);
            if(bWitness27){
                // If the initial fence failed, still record the actual GT
                // source; never attempt a late opportunistic PT read.
                if(bQuiet27)R.Soft27=ReadSoftWitness27(Settings,*Native,*NativeSolver);
                else{R.Soft27.GT=WitnessSoftSource27(Settings);
                    ClearPTWitness27(R.Soft27,TEXT("PT_NO_QUIESCENT_SINGLE_THREAD_BOUNDARY"));}
            }''')
rep('        Out.XZDraft=BuildXZDraft(Out,*Asset,Out.XZGap);','''        if(bWitness27&&bQuiet27){
            if(!WitnessQuietSolver27(*NativeSolver)||Frame27!=NativeSolver->GetCurrentFrame()||
               !Disable27||Disable27->GetInt()!=DisableBefore27)
                for(auto& J:Out.Joints)ClearPTWitness27(J.Soft27,TEXT("PT_CAPTURE_BOUNDARY_DRIFT"));
            else for(auto& J:Out.Joints)if(J.Soft27.bPT&&J.Soft27.ChaosFrame!=Frame27)
                ClearPTWitness27(J.Soft27,TEXT("PT_CAPTURE_FRAME_MISMATCH"));
        }
        Out.XZDraft=BuildXZDraft(Out,*Asset,Out.XZGap);''')
rep('inline void EmitDisabledOwnerProbe(const FPrepared& P,const d32::p3::DisabledRigReceipt& R){','''// Exactly one bounded packet following the existing owner receipt, sharing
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
inline void EmitDisabledOwnerProbe(const FPrepared& P,const d32::p3::DisabledRigReceipt& R){''')
rep('        int32(R.started),int32(R.restored),int32(R.fatal),(unsigned long long)R.beforeHash,(unsigned long long)R.afterHash,R.firstIndex,UTF8_TO_TCHAR(R.gap));\n}', '''        int32(R.started),int32(R.restored),int32(R.fatal),(unsigned long long)R.beforeHash,(unsigned long long)R.afterHash,R.firstIndex,UTF8_TO_TCHAR(R.gap));
    EmitNativeWitness27(P,R);
}''')
after=s.encode()
# Only insertions (except header/anchor lines re-emitted unchanged).
delta=list(difflib.unified_diff(before.decode().splitlines(keepends=True),s.splitlines(keepends=True),'a/'+path,'b/'+path))
assert not any(x.startswith('-') and not x.startswith('---') for x in delta),"unexpected deletion/replacement"
patch=''.join(delta).encode();out=root/'CP39-native-witness-27.patch';out.write_bytes(patch)
for folder,data in [('Preimage',before),('Postimage',after)]:
    f=root/folder/path;f.parent.mkdir(parents=True,exist_ok=True);f.write_bytes(data)
scratch=root/'ApplyCheck';shutil.copytree(root/'Preimage',scratch)
git=shutil.which('git');assert git
for args in (['--check'],[],['--reverse','--check']):
    subprocess.run([git,'-c','core.autocrlf=false','apply',*args,str(out)],cwd=scratch,check=True,timeout=20)
assert (scratch/path).read_bytes()==after
subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse',str(out)],cwd=scratch,check=True,timeout=20)
assert (scratch/path).read_bytes()==before and (parent/'Postimage'/path).read_bytes()==before
result=dict(status='APPLY_REVERSE_PASS_NOT_COMPILED',parentCommit='5c57282d82f346d833c55f363d5eba24152f8188',
 parentPatch=proof['patch'],patch=pins(patch),files={path:dict(preimage=pins(before),postimage=pins(after))},
 addedLines=sum(x.startswith('+') and not x.startswith('+++') for x in delta),deletedLines=0,
 source='existing FPrepared, same GT scene read and disabled owner receipt; quiescent inline PT container only; no completed step claim',
 compile='NOT_RUN',runtime='NOT_RUN',activation='NOT_RUN',getUp='NOT_RUN',admissionChanged=False)
(root/'proof.json').write_bytes((json.dumps(result,indent=2)+'\n').encode())
print(json.dumps(result,indent=2))
