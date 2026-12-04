from pathlib import Path
import hashlib,json,difflib,subprocess,tempfile,shutil,re,collections,math
r=Path(r'D:\PWGT\RIG-CP33-JOINT-RUNTIME-21')
rel='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigPrepareUE.h'
def sha(b):return hashlib.sha256(b).hexdigest()
def blob(b):return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
txraw=(r/'transaction.json').read_bytes();assert sha(txraw)=='543d0a6e0ab29ab2ada38e22b922d285048205f182b3c62dd5f1c9e218223a4d'
tx=json.loads(txraw)
assert tx['state']=='RESTORED_SLOT_RELEASED' and (tx['source'],tx['trees'],tx['protected'],tx['saves'],tx['processes'])==(98,12,20,2,0)
rtbytes=(r/'runtime-result.json').read_bytes();assert sha(rtbytes)=='d1ca36f3ec2135a105a490482c8688fd34948b7b94950f13fac75e7c0574b7c5'
rt=json.loads(rtbytes)
assert rt['F9']==1 and rt['exit']==0 and rt['processDrain']['status']=='CLEAR'
assert rt['mesh'].endswith('gap=MESH_GATE_PASS') and 'bodies=23 joints=22' in rt['marker']
assert 'draft=1 internal_suppress=68 internal_pending=185 env_suppress=0 env_pending=13 admission=0' in rt['policy']
assert rt['policy'].endswith('gap=XZ_POLICY_ACTIVE_MAPPING_MATERIAL_JOINT_LIMITS_AND_EFFECTIVE_PAIR_RECEIPT_REQUIRED')
log=(r/'disposable-run/GP-010-B/roles/standalone/1/UE.log').read_bytes();assert sha(log)=='4f20561552dd24ec6c101ad0c1faa89ea39cda41165afc5b51ad0151308a17cc'
lines=log.decode('utf-8-sig').splitlines()
keys=('D2_INITIAL_FIXTURE status=0','D2_WRITER_OBSERVATION accepted=1','GP020D32_DOMAIN_ORIGIN','GP020D32_COMMON frame=1 ','GP020_RIG_MESH17 native_frame=','GP020_RIG_PREP02 native_frame=','GP020_RIG_POLICY15 app_frame=','GP020_RIG_PREP02_CAP ','GP020_RIG_PREP02_BODY ','GP020_RIG_PREP02_SHAPE ','GP020_RIG_PREP02_JOINT ','GP020_RIG_PREP02_MASS ')
rows=[dict(line=i+1,text=l) for i,l in enumerate(lines) if any(k in l for k in keys)]
shapes=[x for x in rows if 'GP020_RIG_PREP02_SHAPE ' in x['text']]
bodies=[x for x in rows if 'GP020_RIG_PREP02_BODY ' in x['text']]
joints=[x for x in rows if 'GP020_RIG_PREP02_JOINT ' in x['text']]
assert (len(shapes),len(bodies),len(joints))==(23,23,22)
types=collections.Counter(re.search(r'projected=(\d+) native_index=(\d+) leaf=(\d+)',x['text']).groups() for x in shapes)
assert types=={('1','0','3'):19,('1','0','1'):4}
assert all('material_count=1 gap=' in x['text'] for x in shapes)
hand=next(x for x in shapes if 'bone=hand_l index=0 ' in x['text'])
assert len(re.search(r'core_cm=\{([^}]+)\}',hand['text'])[1].split(';'))==6
scales=[re.search(r'raw_scale_a=(\S+) raw_scale_b=(\S+)',x['text']).groups() for x in joints]
assert sum(a!='1,1,1' or b!='1,1,1' for a,b in scales)==20
raw=(r/'Stage'/rel).read_bytes()
assert sha(raw)=='76fcf629937843dcee9c5bbac2019f9258470b12ad8a6b4b8b62e059d0dd744f'
assert blob(raw)=='61735572d3a08ad9b3671664b74a4a556a041655'
s=raw.decode();new=s
def rep(a,b):
 global new
 assert new.count(a)==1,a[:150]
 new=new.replace(a,b,1)
rep('#include "Chaos/ShapeInstance.h"','#include "Chaos/ShapeInstance.h"\n#include "Chaos/PhysicalMaterials.h"\n#include "Chaos/Defines.h"')
rep('struct FXZShape{',r'''// Source-side material value receipt from the actual shape handle's GT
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
struct FXZShape{''')
rep('    int32 MaterialCount=0;\n};','    int32 MaterialCount=0;\n    TOptional<FXZSourceMaterial> SourceMaterial;FString MaterialGap=TEXT("SOURCE_MATERIAL_NOT_READ");\n};')
rep('const FTransform& MassWorld,FXZShape& Out,FString& Gap){','const FTransform& MassWorld,const Chaos::FPBDRigidsSolver& Solver,FXZShape& Out,FString& Gap){')
rep('    Out.bNativeSimEligible=Chaos::DoCollide(Leaf->GetType(),Shape.Shape);\n    return true;','    Out.bNativeSimEligible=Chaos::DoCollide(Leaf->GetType(),Shape.Shape);\n    Out.SourceMaterial=ReadSourceMaterial(Shape,Solver,Out.MaterialGap);\n    return true;')
rep('ReadShapeXZ(Shape,R.BodyWorld,R.MassWorld,X,G.ProjectionGap)','ReadShapeXZ(Shape,R.BodyWorld,R.MassWorld,*NativeSolver,X,G.ProjectionGap)')
rep('    int32 InternalSuppressed=0,InternalPending=0,EnvironmentSuppressed=0,EnvironmentPending=0;','    int32 InternalSuppressed=0,InternalPending=0,EnvironmentSuppressed=0,EnvironmentPending=0;\n    int32 SourceMaterialsRead=0,SourceMaterialShapes=0;\n    FString FirstSourceMaterialGap;')
rep('    using namespace d32::p3;\n    auto Shape=',r'''    // The value-owned descriptor now carries real material source values.
    // Unknown source material stays explicitly unresolved, not zero/default.
    for(const auto& Body:D.Bodies)for(const auto& S:Body.Shapes){
        ++Result.SourceMaterialShapes;
        if(S.SourceMaterial.IsSet())++Result.SourceMaterialsRead;
        else if(Result.FirstSourceMaterialGap.IsEmpty())
            Result.FirstSourceMaterialGap=FString::Printf(TEXT("XZ_MATERIAL_%s_SHAPE_%d:%s"),*Body.Bone.ToString(),S.NativeIndex,*S.MaterialGap);
    }
    using namespace d32::p3;
    auto Shape=''')
rep('    Gap=TEXT("XZ_POLICY_ACTIVE_MAPPING_MATERIAL_JOINT_LIMITS_AND_EFFECTIVE_PAIR_RECEIPT_REQUIRED");','''    // Even complete GT source material values do not prove the actual PT
    // per-particle override, contact mixing, or prospective D32 policy.
    Gap=Result.FirstSourceMaterialGap.IsEmpty()?
        TEXT("XZ_POLICY_EFFECTIVE_PAIR_MATERIAL_MAPPING_AND_JOINT_LIMITS_REQUIRED"):
        Result.FirstSourceMaterialGap;''')
rep('''env_suppress=%d env_pending=%d admission=0 gap=%s"),
        Frame,Rev,int32(Policy!=nullptr),Policy?Policy->InternalSuppressed:0,Policy?Policy->InternalPending:0,
        Policy?Policy->EnvironmentSuppressed:0,Policy?Policy->EnvironmentPending:0,*P.PolicyGap);''','''env_suppress=%d env_pending=%d source_materials=%d/%d admission=0 gap=%s"),
        Frame,Rev,int32(Policy!=nullptr),Policy?Policy->InternalSuppressed:0,Policy?Policy->InternalPending:0,
        Policy?Policy->EnvironmentSuppressed:0,Policy?Policy->EnvironmentPending:0,
        Policy?Policy->SourceMaterialsRead:0,Policy?Policy->SourceMaterialShapes:0,*P.PolicyGap);''')
rep('''            FString Core;
            if(X)for''','''            FString Core,Material;
            const auto* M=X&&X->SourceMaterial.IsSet()?&X->SourceMaterial.GetValue():nullptr;
            if(M)Material=FString::Printf(TEXT("handle=%u;friction=%.17g;static_friction=%.17g;restitution=%.17g;density=%.17g;linear_drag=%.17g;angular_drag=%.17g;base_impulse=%.17g;soft_thickness=%.17g;friction_mode=%d;restitution_mode=%d;soft_mode=%d"),
                M->PackedHandle,M->Friction,M->StaticFriction,M->Restitution,M->Density,M->LinearDrag,M->AngularDrag,M->BaseImpulse,M->SoftThickness,M->FrictionMode,M->RestitutionMode,M->SoftMode);
            if(X)for''')
rep('''radius_cm=%.17g material_count=%d gap=%s"),''','''radius_cm=%.17g material_count=%d source_material={%s} source_material_gap=%s gap=%s"),''')
rep('''X?X->MaterialCount:INDEX_NONE,*G.ProjectionGap);}''','''X?X->MaterialCount:INDEX_NONE,*Material,X?*X->MaterialGap:TEXT("SOURCE_MATERIAL_NOT_READ"),*G.ProjectionGap);}''')
assert new.count('owner_changed=0 admission=0')==1
assert new[new.index('inline TOptional<FXZOwnerDraft> BuildXZDraft'):new.index('inline TOptional<FXZPolicyDraft> ReadActivePolicy')]==s[s.index('inline TOptional<FXZOwnerDraft> BuildXZDraft'):s.index('inline TOptional<FXZPolicyDraft> ReadActivePolicy')]
assert 'RigPairRule::RequireSuppression' in new and 'GetSimMaterials()' not in new
after=new.encode();out=r/'RigPrepareUE-source-material.h';out.open('xb').write(after)
patch=(f'diff --git a/{rel} b/{rel}\nindex {blob(raw)}..{blob(after)} 100644\n'+''.join(difflib.unified_diff(s.splitlines(keepends=True),new.splitlines(keepends=True),fromfile='a/'+rel,tofile='b/'+rel))).encode()
target=r/'CP33-native-source-material.patch';target.open('xb').write(patch)
git=shutil.which('git');assert git
with tempfile.TemporaryDirectory(prefix='check-',dir=r) as td:
 f=Path(td)/rel;f.parent.mkdir(parents=True);f.write_bytes(raw)
 for args in (['--check'],[],['--reverse','--check']):
  subprocess.run([git,'-c','core.autocrlf=false','apply',*args,str(target)],cwd=td,check=True,timeout=20)
 assert f.read_bytes()==after
 subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse',str(target)],cwd=td,check=True,timeout=20)
 assert f.read_bytes()==raw
engine=Path(r'D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Source\Runtime')
pins={}
for n,terms in [
 ('Engine/Private/PhysicsEngine/Experimental/PhysInterface_Chaos.cpp',('return Solver->GetQueryMaterials_External().Get(Materials[0].InnerHandle);',)),
 ('Experimental/Chaos/Public/PBDRigidsSolver.h',('GetQueryMaterials_External() const','SyncQueryMaterials_External();')),
 ('Experimental/Chaos/Public/Chaos/ShapeInstance.h',('const TArray<FMaterialHandle>& GetMaterials() const;','const TArray<FMaterialMaskHandle>& GetMaterialMasks() const;')),
 ('Experimental/Chaos/Public/Chaos/Defines.h',('class FChaosPhysicsMaterial','FReal StaticFriction;','ECombineMode FrictionCombineMode;','FRealSingle BaseFrictionImpulse;','EChaosPhysicsMaterialSoftCollisionMode SoftCollisionMode;')),
 ('Experimental/ChaosCore/Public/Chaos/HandleArray.h',('uint32 AsUint() const','bool IsValid() const')),
 ('Experimental/Chaos/Private/Chaos/PhysicsMaterialUtilities.cpp',('Use the per-particle material if it exists','Particle->AuxilaryValue(*PerParticlePhysicsMaterials).Get()','SimMaterials->Get(Shape->GetMaterialInternal')),
 ('PhysicsCore/Public/Chaos/ChaosScene.h',('Chaos::FPhysicsSolver* GetSolver() const',)),
 ('Experimental/Chaos/Public/Chaos/Declares.h',('typedef FPBDRigidsSolver FPhysicsSolver;',))]:
 b=(engine/n).read_bytes();src=b.decode('utf-8-sig').splitlines();hits={}
 for term in terms:
  hits[term]=[i+1 for i,l in enumerate(src) if term in l];assert hits[term],term
 pins[n]={'sha256':sha(b),'lines':hits}
proof={'status':'SOURCE_APPLY_REVERSE_PASS','compile':'NOT_RUN','runtime':'NOT_RUN','target':rel,'beforeSHA256':sha(raw),'beforeBlob':blob(raw),'afterSHA256':sha(after),'afterBlob':blob(after),'patchSHA256':sha(patch),'patchBlob':blob(patch),'patchBytes':len(patch),'postimageBytes':len(after),'runtimeWitness':{'logSHA256':sha(log),'transactionSHA256':sha(txraw),'runtimeSHA256':sha(rtbytes),'counts':{'bodies':len(bodies),'joints':len(joints),'shapes':len(shapes),'projected':23,'oneShapeMaterialHandle':23,'nonExactUnitScaleJointRows':20},'types':[{'projected':k[0],'nativeIndex':k[1],'leaf':k[2],'count':v} for k,v in types.items()],'hand_l':hand,'policy':rt['policy']},'engineSources':pins,'scope':'GT query mirror source material value receipt only, not active pair permission or effective PT material. No solver mutation or transfer.'}
(r/'material-read-proof.json').open('x',encoding='utf-8').write(json.dumps(proof,indent=2))
(r/'native-witness.json').open('x',encoding='utf-8').write(json.dumps({'logSHA256':sha(log),'lineCount':len(lines),'rows':rows},indent=2))
print(json.dumps(proof,ensure_ascii=False),flush=True)
