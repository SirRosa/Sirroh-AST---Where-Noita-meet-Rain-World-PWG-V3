from pathlib import Path
import hashlib,json,difflib,subprocess,tempfile,shutil,re
r=Path(r'D:\PWGT\RIG-OWNER-DESCRIPTOR-14')
stage=Path(r'D:\PWGT\RIG-SP-RENAME-08\Stage-v2')
rel='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigPrepareUE.h'
def sha(b):return hashlib.sha256(b).hexdigest()
def blob(b):return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
raw=(stage/rel).read_bytes()
assert sha(raw)=='eab1fa20c49224e15c267e315c139a894b97e29ba14387515086c42ff31ff998'
assert blob(raw)=='1c883d29fb013ee0225a0ce10146b654be66afb5'
base=raw.decode();s=base
def rep(a,b):
 global s
 assert s.count(a)==1,a[:140]
 s=s.replace(a,b,1)
rep('#include "Chaos/ImplicitObject.h"','#include "Chaos/ImplicitObject.h"\n#include "Chaos/Sphere.h"\n#include "Chaos/Capsule.h"\n#include "Chaos/ImplicitObjectTransformed.h"\n#include "Chaos/ShapeInstance.h"\n#include "Chaos/Collision/CollisionFilter.h"')
rep('struct FShapeRow{',(r/'descriptor-code.txt').read_text(encoding='utf-8')+'\nstruct FShapeRow{')
rep('    uint64 BlockMask=0,OverlapMask=0;int32 Channel=0;\n};','    uint64 BlockMask=0,OverlapMask=0;int32 Channel=0;\n    int32 NativeIndex=INDEX_NONE;TOptional<FXZShape> Projected;FString ProjectionGap;\n};')
rep('    FName Bone;FTransform BodyWorld,MassWorld,MassLocal;FVector PrincipalInertia,Velocity,Omega;','    FName Bone;int32 AssetIndex=INDEX_NONE;FTransform BodyWorld,MassWorld,MassLocal;FVector PrincipalInertia,Velocity,Omega;')
rep('    FName Name,Child,Parent;FTransform NativeA,NativeB;','    FName Name,Child,Parent;int32 AssetIndex=INDEX_NONE;FTransform NativeA,NativeB;')
rep('    bool bCapsuleObserved=false,bMassProjectionReady=false;\n','    bool bCapsuleObserved=false,bMassProjectionReady=false;\n    TOptional<FXZOwnerDraft> XZDraft;FString XZGap=TEXT("XZ_NOT_CAPTURED");\n')
rep('struct FSlot{\n    FName Bone;FBodyInstance* Instance=nullptr;FPhysicsActorHandle Handle=nullptr;\n};', (r/'build-draft-code.txt').read_text(encoding='utf-8')+'\nstruct FSlot{\n    FName Bone;FBodyInstance* Instance=nullptr;FPhysicsActorHandle Handle=nullptr;int32 AssetIndex=INDEX_NONE;\n};')
rep('auto Stop=[&](const TCHAR* Why){Out.Gap=Why;return MoveTemp(Out);};','auto Stop=[&](const TCHAR* Why){Out.Gap=Why;Out.XZDraft.Reset();Out.XZGap=Why;return MoveTemp(Out);};')
rep('Slots.Add({Key,BI,H});','Slots.Add({Key,BI,H,Index});')
rep('FBodyRow R;R.Bone=S.Bone;','FBodyRow R;R.Bone=S.Bone;R.AssetIndex=S.AssetIndex;')
rep('                // Keep raw bounds/filter values; no guessed shape/material/pair policy.\n                R.Shapes.Add(MoveTemp(G));','''                // Retain original diagnostic rows even if the new candidate
                // is refused. Exact shape access only inside this scene read.
                G.NativeIndex=Shape.Shape->GetShapeIndex();FXZShape X;
                if(ReadShapeXZ(Shape,R.BodyWorld,R.MassWorld,X,G.ProjectionGap))
                    G.Projected=MoveTemp(X);
                R.Shapes.Add(MoveTemp(G));''')
rep('FJointRow R;R.Name=J->JointName;R.Child=J->ConstraintBone1;R.Parent=J->ConstraintBone2;','FJointRow R;R.Name=J->JointName;R.Child=J->ConstraintBone1;R.Parent=J->ConstraintBone2;R.AssetIndex=Asset->FindConstraintIndex(J->JointName);')
rep('            Out.Joints.Add(MoveTemp(R));\n        }\n    });','            Out.Joints.Add(MoveTemp(R));\n        }\n        Out.XZDraft=BuildXZDraft(Out,*Asset,Out.XZGap);\n    });')
# Existing marker is not an admission: expose the narrow draft result to the
# existing caller without changing its GP020_RIG_PREP02 semantics.
rep('    if(Out.Gap.IsEmpty())Out.Gap=TEXT("NO_MEASURED_PLANAR_SHAPE_PAIR_POLICY_AND_SP_OWNER_HANDOFF");','    if(Out.Gap.IsEmpty())Out.Gap=TEXT("NO_MEASURED_PLANAR_SHAPE_PAIR_POLICY_AND_SP_OWNER_HANDOFF");')
new=s.encode();out=r/'RigPrepareUE.h';out.open('xb').write(new)
patch=(f'diff --git a/{rel} b/{rel}\nindex {blob(raw)}..{blob(new)} 100644\n'+''.join(difflib.unified_diff(base.splitlines(keepends=True),s.splitlines(keepends=True),fromfile='a/'+rel,tofile='b/'+rel))).encode()
target=r/'CP21-rig-owner-descriptor.patch';target.open('xb').write(patch)
# Real apply/reverse against exact native staged preimage, scratch only.
git=shutil.which('git');assert git
with tempfile.TemporaryDirectory(prefix='check-',dir=r) as td:
 f=Path(td)/rel;f.parent.mkdir(parents=True);f.write_bytes(raw)
 for args in (['--check'],[],['--reverse','--check']):
  subprocess.run([git,'-c','core.autocrlf=false','apply',*args,str(target)],cwd=td,check=True,timeout=20)
 assert f.read_bytes()==new
 subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse',str(target)],cwd=td,check=True,timeout=20)
 assert f.read_bytes()==raw
# Source scope checks, explicitly NOT compile/tests of native geometry.
assert patch.count(b'diff --git ')==1
assert s[s.index('inline void Emit('):]==base[base.index('inline void Emit('):]
assert s.count('FPhysicsCommand::ExecuteRead(Scene')==1
assert s.count('Out.XZDraft=BuildXZDraft(Out,*Asset,Out.XZGap);')==1
assert s.count('Out.XZDraft.Reset()')==1
assert s.count('owner_changed=0 admission=0')==1
assert 'Solver.ground(Capsule)' in s and 'Solver.step(' not in s
assert 'b2Create' not in s and 'SetSimulatePhysics(' not in s and 'SetCollisionEnabled(' not in s
assert 'GetObject<Chaos::FSphere>()' in s and 'GetObject<Chaos::FCapsule>()' in s
assert 'NarrowFilter(SB.Filter)' in s and 'Asset.IsCollisionEnabled(A.AssetIndex,B.AssetIndex)' in s
assert 'XZ_EFFECTIVE_ACTIVE_PAIR_MATERIAL_AND_PLANAR_JOINT_POLICY_UNRESOLVED' in s
engine=Path(r'D:\0 Sirro\UE 5.8.1\UE_5.8\Engine\Source\Runtime')
sources={}
for name,patterns in {
'PhysicsCore/Private/ChaosEngineInterface.cpp':['GetLocalTransform(const FPhysicsShapeReference_Chaos&','return M[0] * FTransform(Particle->R(), Particle->X());','return M[1] * FTransform(Particle->R(), Particle->X());','return *Shape->GetGeometry();'],
'PhysicsCore/Public/Chaos/ChaosEngineInterface.h':['GetShapeFilterData(const FPhysicsShapeHandle& InShape)','Chaos::FPerShapeData* Shape;'],
'Experimental/Chaos/Public/Chaos/Sphere.h':['GetCenterf() const','GetRadiusf() const override'],
'Experimental/Chaos/Public/Chaos/Capsule.h':['GetX1f() const','GetX2f() const','GetRadiusf() const override'],
'Experimental/Chaos/Public/Chaos/ImplicitObjectTransformed.h':['GetTransformedObject() const','GetTransform() const','using FImplicitObjectTransformed'],
'Experimental/Chaos/Public/Chaos/ShapeInstance.h':['int32 GetShapeIndex() const;','bool GetIsProbe() const;','GetMaterials() const;','bool GetQueryEnabled() const;'],
'Experimental/Chaos/Public/Chaos/CollisionFilterData.h':['ENarrowFilterResult NarrowFilter(const FShapeFilterData& OtherShape) const','bool IsSimValid() const'],
'Experimental/Chaos/Private/Chaos/CollisionFilterData.cpp':['return bBlocking ? ENarrowFilterResult::Block : ENarrowFilterResult::None;'],
'Experimental/Chaos/Public/Chaos/Collision/CollisionFilter.h':['inline bool DoCollide(EImplicitObjectType ImplicitType, const FPerShapeData* Shape)','IgnoreCollisionManager->IgnoresCollision(Particle1, Particle2)'],
'Engine/Classes/PhysicsEngine/PhysicsAsset.h':['bool IsCollisionEnabled(int32 BodyIndexA, int32 BodyIndexB) const'],
'Engine/Private/PhysicsEngine/PhysicsAsset.cpp':['bool UPhysicsAsset::IsCollisionEnabled(int32 BodyIndexA, int32 BodyIndexB) const','CollisionDisableTable.Find(FRigidBodyIndexPair(BodyIndexA, BodyIndexB))']
}.items():
 b=(engine/name).read_bytes();lines=b.decode('utf-8-sig').splitlines()
 matches={}
 for pattern in patterns:
  m=[i+1 for i,l in enumerate(lines) if pattern in l];assert m,(name,pattern);matches[pattern]=m
 sources[name]={'sha256':sha(b),'lines':matches}
proof={'status':'SOURCE_PATCH_APPLY_REVERSE_PASS','nativeCompile':'NOT_RUN','nativeRuntime':'NOT_RUN','path':rel,'beforeSHA256':sha(raw),'beforeBlob':blob(raw),'afterSHA256':sha(new),'afterBlob':blob(new),'patchSHA256':sha(patch),'patchBlob':blob(patch),'patchBytes':len(patch),'postimageBytes':len(new),'changedFiles':1,'engineSources':sources,'scope':'measurement draft only, effective pair policy unresolved; original marker unchanged'}
(r/'proof.json').write_text(json.dumps(proof,indent=2),encoding='utf-8')
print(json.dumps({k:v for k,v in proof.items() if k!='engineSources'}),flush=True)
