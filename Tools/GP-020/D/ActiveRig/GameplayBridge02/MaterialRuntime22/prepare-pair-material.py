from pathlib import Path
import hashlib,json,difflib,subprocess,tempfile,shutil,re,collections,struct,math,itertools
r=Path(r'D:\PWGT\RIG-CP34-MATERIAL-RUNTIME-22')
rel='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigPrepareUE.h'
def sha(b):return hashlib.sha256(b).hexdigest()
def blob(b):return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
txraw=(r/'transaction.json').read_bytes();assert sha(txraw)=='6ebf4836b4016b626816534deee0ace7c50578f4bf6e16eb36b464ad9d5f8eb1'
tx=json.loads(txraw)
assert tx['state']=='RESTORED_SLOT_RELEASED' and (tx['source'],tx['trees'],tx['protected'],tx['saves'],tx['processes'])==(98,12,20,2,0)
rtbytes=(r/'runtime-result.json').read_bytes();assert sha(rtbytes)=='ce63e1ada0db8fd35fbb67150a38ec8bfa0638aed8b3d7286c9d286ca7bd8f27'
rt=json.loads(rtbytes)
assert rt['F9']==1 and rt['exit']==0 and rt['processDrain']['status']=='CLEAR'
assert rt['mesh'].endswith('gap=MESH_GATE_PASS') and 'bodies=23 joints=22' in rt['marker']
assert 'draft=1 internal_suppress=68 internal_pending=185 env_suppress=0 env_pending=13 source_materials=23/23 admission=0' in rt['policy']
assert rt['policy'].endswith('gap=XZ_POLICY_EFFECTIVE_PAIR_MATERIAL_MAPPING_AND_JOINT_LIMITS_REQUIRED')
log=(r/'disposable-run/GP-010-B/roles/standalone/1/UE.log').read_bytes();assert sha(log)=='ec65beb349f7e493b7db54f295b48cb7292110f4c9de9305741e8d3aceb38032'
lines=log.decode('utf-8-sig').splitlines()
keys=('D2_INITIAL_FIXTURE status=0','D2_WRITER_OBSERVATION accepted=1','GP020D32_DOMAIN_ORIGIN','GP020D32_COMMON frame=1 ','GP020_RIG_MESH17 native_frame=','GP020_RIG_PREP02 native_frame=','GP020_RIG_POLICY15 app_frame=','GP020_RIG_PREP02_CAP ','GP020_RIG_PREP02_BODY ','GP020_RIG_PREP02_SHAPE ','GP020_RIG_PREP02_JOINT ','GP020_RIG_PREP02_MASS ')
rows=[dict(line=i+1,text=l) for i,l in enumerate(lines) if any(k in l for k in keys)]
shapes=[x for x in rows if 'GP020_RIG_PREP02_SHAPE ' in x['text']]
assert (len(shapes),sum('GP020_RIG_PREP02_BODY ' in x['text'] for x in rows),sum('GP020_RIG_PREP02_JOINT ' in x['text'] for x in rows))==(23,23,22)
materials={};bones=collections.defaultdict(list);shape_values=[]
for x in shapes:
 l=x['text'];assert 'projected=1 ' in l and 'source_material_gap=SOURCE_MATERIAL_GT_QUERY_MIRROR_ONLY' in l
 m=dict(kv.split('=') for kv in re.search(r'source_material=\{([^}]+)\}',l)[1].split(';'))
 h=int(m['handle']);m={k:float(v) for k,v in m.items() if k!='handle'}
 assert h not in materials or materials[h]==m
 materials[h]=m;bones[h].append(re.search(r'bone=(\S+)',l)[1]);shape_values.append(h)
assert {h:len(v) for h,v in bones.items()}=={1:2,257:21} and set(bones[1])=={'neck_02','head'}
# Independent reference evaluation of actual captured inputs, not a C++ run.
# UE stores the mixed contact values in FRealSingle; Box2D uses float.
def f32(v):return struct.unpack('<f',struct.pack('<f',v))[0]
def mix(a,b,mode):
 return ((a+b)*.5,min(a,b),a*b,max(a,b))[int(mode)]
def pair(a,b):
 fm=max(a['friction_mode'],b['friction_mode']);rm=max(a['restitution_mode'],b['restitution_mode'])
 f=f32(mix(a['friction'],b['friction'],fm))
 st=f32(mix(max(a['friction'],a['static_friction']),max(b['friction'],b['static_friction']),fm))
 re=f32(mix(a['restitution'],b['restitution'],rm))
 df=f32(math.sqrt(f32(f32(a['friction'])*f32(b['friction']))))
 dr=max(f32(a['restitution']),f32(b['restitution']))
 return {'sourceDynamic':f,'sourceStatic':st,'sourceRestitution':re,'defaultB2Friction':df,'defaultB2Restitution':dr,'nominalDefaultMatches':f==st==df and re==dr}
groups=collections.Counter(tuple(sorted(x)) for x in itertools.combinations(shape_values,2))
assert groups=={(257,257):210,(1,257):42,(1,1):1}
reference=[dict(handles=list(k),pairs=v,**pair(materials[k[0]],materials[k[1]])) for k,v in sorted(groups.items())]
assert sum(x['pairs'] for x in reference)==253
assert next(x for x in reference if x['handles']==[257,257])['sourceDynamic']==3.0625
assert next(x for x in reference if x['handles']==[1,257])['sourceRestitution']==0
assert sum(x['pairs'] for x in reference if not x['nominalDefaultMatches'])==252
raw=(r/'Stage'/rel).read_bytes();assert sha(raw)=='596dabff24185d510a7ad3d1725e1412f19fd83f1d15308d1cd9852abaa140a9'
assert blob(raw)=='0eb48f60a775ffee685e9d31ff1ad24e7be3b1c0'
s=raw.decode();new=s
def rep(a,b):
 global new
 assert new.count(a)==1,a[:150]
 new=new.replace(a,b,1)
rep('struct FXZInternalRule{',r'''// Source-law coefficients for one exact cross-body shape pair. This is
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
struct FXZInternalRule{''')
rep('    d32::p3::RigPairDecision Decision;\n};','    d32::p3::RigPairDecision Decision;\n    TOptional<FXZSourcePairMix> SourceMix;\n};')
rep('    int32 SourceMaterialsRead=0,SourceMaterialShapes=0;','    int32 SourceMaterialsRead=0,SourceMaterialShapes=0;\n    int32 SourcePairMixes=0,PendingScalarTargets=0,PendingNominalDefaultMismatches=0;')
rep('''            if(Row.Decision.rule==RigPairRule::RequireSuppression)++Result.InternalSuppressed;
            else ++Result.InternalPending;
            Result.Internal.Add(Row);''','''            // The result is tied to this exact verified row, descriptor stamp,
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
            Result.Internal.Add(MoveTemp(Row));''')
rep('''    Gap=Result.FirstSourceMaterialGap.IsEmpty()?
        TEXT("XZ_POLICY_EFFECTIVE_PAIR_MATERIAL_MAPPING_AND_JOINT_LIMITS_REQUIRED"):
        Result.FirstSourceMaterialGap;''','''    if(!Result.FirstSourceMaterialGap.IsEmpty())Gap=Result.FirstSourceMaterialGap;
    else if(Result.SourcePairMixes!=Result.Internal.Num())Gap=TEXT("XZ_POLICY_SOURCE_PAIR_MIX_INCOMPLETE");
    else if(Result.PendingScalarTargets!=Result.InternalPending)Gap=TEXT("XZ_POLICY_NONSCALAR_SOURCE_CONTACT_TARGET_REQUIRED");
    else Gap=TEXT("XZ_POLICY_EFFECTIVE_PT_PAIR_RECEIPT_D32_MIX_ROUTE_ENVIRONMENT_AND_JOINT_LIMITS_REQUIRED");''')
rep('''source_materials=%d/%d admission=0 gap=%s"),''','''source_materials=%d/%d source_pair_mixes=%d/%d pending_scalar_targets=%d/%d pending_default_mismatch=%d admission=0 gap=%s"),''')
rep('''Policy?Policy->SourceMaterialsRead:0,Policy?Policy->SourceMaterialShapes:0,*P.PolicyGap);''','''Policy?Policy->SourceMaterialsRead:0,Policy?Policy->SourceMaterialShapes:0,
        Policy?Policy->SourcePairMixes:0,Policy?Policy->Internal.Num():0,
        Policy?Policy->PendingScalarTargets:0,Policy?Policy->InternalPending:0,
        Policy?Policy->PendingNominalDefaultMismatches:0,*P.PolicyGap);''')
assert new.count('owner_changed=0 admission=0')==1
assert new[new.index('inline TOptional<FXZOwnerDraft> BuildXZDraft'):new.index('inline TOptional<FXZPolicyDraft> ReadActivePolicy')]==s[s.index('inline TOptional<FXZOwnerDraft> BuildXZDraft'):s.index('inline TOptional<FXZPolicyDraft> ReadActivePolicy')]
assert new[new.index('struct FSlot{'):new.index('inline void Emit(')]==s[s.index('struct FSlot{'):s.index('inline void Emit(')]
assert 'b2World_Set' not in new and 'GetSimMaterials()' not in new
after=new.encode();out=r/'RigPrepareUE-pair-material.h';out.open('xb').write(after)
patch=(f'diff --git a/{rel} b/{rel}\nindex {blob(raw)}..{blob(after)} 100644\n'+''.join(difflib.unified_diff(s.splitlines(keepends=True),new.splitlines(keepends=True),fromfile='a/'+rel,tofile='b/'+rel))).encode()
target=r/'CP34-source-pair-material-law.patch';target.open('xb').write(patch)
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
 ('Experimental/Chaos/Public/Chaos/Defines.h',('static FReal CombineHelper','static ECombineMode ChooseCombineMode','case ECombineMode::Multiply: return A*B;')),
 ('Experimental/Chaos/Private/Chaos/PBDCollisionConstraints.cpp',('void FPBDCollisionConstraints::UpdateConstraintMaterialProperties','MaterialDynamicFriction = FChaosPhysicsMaterial::CombineHelper','const FReal StaticFriction0 = FMath::Max','MaterialStaticFriction = FChaosPhysicsMaterial::CombineHelper','Constraint.Material.DynamicFriction = FRealSingle','CollisionFrictionOverride >= 0','CollisionRestitutionOverride >= 0')),
 ('Experimental/Chaos/Private/Chaos/PhysicsMaterialUtilities.cpp',('Use the per-particle material if it exists','Particle->AuxilaryValue(*PerParticlePhysicsMaterials).Get()'))]:
 b=(engine/n).read_bytes();src=b.decode('utf-8-sig').splitlines();hits={}
 for term in terms:
  hits[term]=[i+1 for i,l in enumerate(src) if term in l];assert hits[term],term
 pins[n]={'sha256':sha(b),'lines':hits}
for n,terms in [('Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/include/box2d/types.h',('The default uses sqrt(frictionA * frictionB).','The default uses max(restitutionA, restitutionB).')),('Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/World32.h',('auto d=b2DefaultWorldDef();d.gravity={0,-9.81f};d.workerCount=1;w=b2CreateWorld(&d);',))]:
 b=(r/'Stage'/n).read_bytes();src=b.decode('utf-8-sig').splitlines();hits={}
 for term in terms:
  hits[term]=[i+1 for i,l in enumerate(src) if term in l];assert hits[term],term
 pins[n]={'sha256':sha(b),'lines':hits}
proof={'status':'SOURCE_APPLY_REVERSE_PASS','compile':'NOT_RUN','runtime':'NOT_RUN','target':rel,'beforeSHA256':sha(raw),'beforeBlob':blob(raw),'afterSHA256':sha(after),'afterBlob':blob(after),'patchSHA256':sha(patch),'patchBlob':blob(patch),'patchBytes':len(patch),'postimageBytes':len(after),'runtimeWitness':{'logSHA256':sha(log),'transactionSHA256':sha(txraw),'runtimeSHA256':sha(rtbytes),'counts':{'bodies':23,'shapes':23,'joints':22,'sourceMaterials':23},'materialValues':materials,'bonesPerHandle':dict(bones),'policy':rt['policy']},'referenceEvaluation':{'scope':'independent calculation from actual captured GT source values for all cross-body pairs, including suppressed; not native C++ execution or effective PT policy','pairs':reference,'nominalMismatchAllPairs':252,'pendingMismatchLowerBound':184},'engineSources':pins,'scope':'value-owned pair material target derivation; no active pair approval, PT override/readback, environment equivalence, callback installation or ownership transfer'}
(r/'pair-material-proof.json').open('x',encoding='utf-8').write(json.dumps(proof,indent=2))
(r/'native-witness.json').open('x',encoding='utf-8').write(json.dumps({'logSHA256':sha(log),'lineCount':len(lines),'rows':rows},indent=2))
print(json.dumps(proof,ensure_ascii=False),flush=True)
