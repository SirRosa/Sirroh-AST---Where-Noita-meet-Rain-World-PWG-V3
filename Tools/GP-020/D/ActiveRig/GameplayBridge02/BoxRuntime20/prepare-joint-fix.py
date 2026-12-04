from pathlib import Path
import hashlib,json,difflib,subprocess,tempfile,shutil,re,collections
r=Path(r'D:\PWGT\RIG-CP32-BOX-RUNTIME-20')
rel='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigPrepareUE.h'
def sha(b):return hashlib.sha256(b).hexdigest()
def blob(b):return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
txraw=(r/'transaction.json').read_bytes();assert sha(txraw)=='be11377212e5cfdbf9c52d67c6ac2e8a526f908bc0e587cb5aa5993f56e3c6ef'
tx=json.loads(txraw)
assert tx['state']=='RESTORED_SLOT_RELEASED' and (tx['source'],tx['trees'],tx['protected'],tx['saves'],tx['processes'])==(98,12,20,2,0)
rtbytes=(r/'runtime-result.json').read_bytes();assert sha(rtbytes)=='54cc1f3d741df0af9c2f87bfcee6a8bebdc6b41a396c5630dd3d85c4c5999e3b'
rt=json.loads(rtbytes)
assert rt['F9']==1 and rt['exit']==0 and rt['processDrain']['status']=='CLEAR'
assert rt['mesh'].endswith('gap=MESH_GATE_PASS') and 'bodies=23 joints=22' in rt['marker']
assert rt['policy'].endswith('gap=XZ_JOINT_IDENTITY_OR_FRAME')
log=(r/'disposable-run/GP-010-B/roles/standalone/1/UE.log').read_bytes()
assert sha(log)=='6ea01fe1f171954dbd1aba85a263bce566f514a42ad7a9e77b362d421caf5e70'
lines=log.decode('utf-8-sig').splitlines()
keys=('D2_INITIAL_FIXTURE status=0','D2_WRITER_OBSERVATION accepted=1','GP020D32_DOMAIN_ORIGIN','GP020D32_COMMON frame=1 ','GP020_RIG_MESH17 native_frame=','GP020_RIG_PREP02 native_frame=','GP020_RIG_POLICY15 app_frame=','GP020_RIG_PREP02_CAP ','GP020_RIG_PREP02_BODY ','GP020_RIG_PREP02_SHAPE ','GP020_RIG_PREP02_JOINT ','GP020_RIG_PREP02_MASS ')
rows=[dict(line=i+1,text=l) for i,l in enumerate(lines) if any(k in l for k in keys)]
shapes=[x for x in rows if 'GP020_RIG_PREP02_SHAPE ' in x['text']]
bodies=[x for x in rows if 'GP020_RIG_PREP02_BODY ' in x['text']]
joints=[x for x in rows if 'GP020_RIG_PREP02_JOINT ' in x['text']]
assert (len(shapes),len(bodies),len(joints))==(23,23,22)
types=collections.Counter(re.search(r'type=(\d+) implicit=(\d+)',x['text']).groups() for x in shapes)
assert types=={('3','3'):19,('2','1'):2,('2','4'):2}
names=[re.search(r'joint=(\S+) child=(\S+) parent=(\S+)',x['text']).groups() for x in joints]
bones={re.search(r'bone=(\S+)',x['text'])[1] for x in bodies}
assert len(bones)==23 and len({j[0] for j in names})==22 and all(a in bones and b in bones and a!=b for _,a,b in names)
assert all(x['text'].count('|1.000000,1.000000,1.000000')==2 for x in joints)
raw=(r/'Stage'/rel).read_bytes()
assert sha(raw)=='990667dc7e26b0c3ddef3b129d67eb91519354381b93f3c9176ee9c4ffabc38c'
assert blob(raw)=='436d5d89c0ada5c42d99c2bb0c26b7c58e52f0a5'
s=raw.decode();new=s
def rep(a,b):
 global new
 assert new.count(a)==1,a[:150]
 new=new.replace(a,b,1)
rep('''        if(!A||!B||A==B||J.AssetIndex<0||J.AssetIndex>=22||JointIDs.Contains(J.AssetIndex)||
           JointNames.Contains(J.Name)||Asset.FindConstraintIndex(J.Name)!=J.AssetIndex||
           !Rigid(J.NativeA)||!Rigid(J.NativeB)||!Finite(J.AngularLimitsRad))
            return Fail(TEXT("XZ_JOINT_IDENTITY_OR_FRAME"));''',r'''        auto JointFail=[&](const TCHAR* Why)->TOptional<FXZOwnerDraft>{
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
        if(!Rigid(LocalA)||!Rigid(LocalB))return JointFail(TEXT("INVALID_RIGID_CONNECTOR"));''')
rep('''        // Exactly the order used by FChaosEngineInterface::GetGlobalPose.
        R.WorldA=J.NativeA*A->BodyWorld;R.WorldB=J.NativeB*B->BodyWorld;
        if(!Rigid(R.WorldA)||!Rigid(R.WorldB))return Fail(TEXT("XZ_JOINT_WORLD_FRAME"));''','''        // Native connector position/rotation composed with the actual rigid
        // actor frame, preserving native endpoint order.
        R.WorldA=LocalA*A->BodyWorld;R.WorldB=LocalB*B->BodyWorld;
        if(!Rigid(R.WorldA)||!Rigid(R.WorldB))return JointFail(TEXT("WORLD_FRAME"));''')
rep('if(!Finite(DA)||!Finite(DB))return Fail(TEXT("XZ_JOINT_ANCHOR"));','if(!Finite(DA)||!Finite(DB))return JointFail(TEXT("ANCHOR"));')
# Keep existing raw log rows and add measured projected values, so the next
# authorized attempt can witness exact shape parameters without another build.
rep('''        for(int32 I=0;I<B.Shapes.Num();++I){const auto& G=B.Shapes[I];
            UE_LOG''','''        for(int32 I=0;I<B.Shapes.Num();++I){const auto& G=B.Shapes[I];
            const auto* X=G.Projected.IsSet()?&G.Projected.GetValue():nullptr;
            FString Core;
            if(X)for(const auto& V:X->CoreCm){
                if(!Core.IsEmpty())Core+=TEXT(";");
                Core+=FString::Printf(TEXT("%.17g,%.17g"),V.X,V.Y);
            }
            UE_LOG''')
rep('''filter_valid=%d sim_filter_valid=%d channel=%d block=%016llx overlap=%016llx"),''','''filter_valid=%d sim_filter_valid=%d channel=%d block=%016llx overlap=%016llx projected=%d native_index=%d leaf=%d core_cm={%s} radius_cm=%.17g material_count=%d gap=%s"),''')
rep('''int32(G.bSimulation),int32(G.bQuery),int32(G.bFilterValid),int32(G.bSimFilterValid),G.Channel,(unsigned long long)G.BlockMask,(unsigned long long)G.OverlapMask);}''','''int32(G.bSimulation),int32(G.bQuery),int32(G.bFilterValid),int32(G.bSimFilterValid),G.Channel,(unsigned long long)G.BlockMask,(unsigned long long)G.OverlapMask,
                int32(X!=nullptr),G.NativeIndex,X?X->LeafType:INDEX_NONE,*Core,X?X->RadiusCm:0.0,X?X->MaterialCount:INDEX_NONE,*G.ProjectionGap);}''')
rep('''    for(const auto& J:P.Joints)UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_PREP02_JOINT native_frame=%d app_frame=%llu joint=%s child=%s parent=%s native_a=%s native_b=%s limits_raw_rad=%s collision=%d"),
        P.NativeFrame,Frame,*J.Name.ToString(),*J.Child.ToString(),*J.Parent.ToString(),*J.NativeA.ToString(),*J.NativeB.ToString(),*J.AngularLimitsRad.ToString(),int32(J.bCollisionEnabled));''','''    for(const auto& J:P.Joints){
        const auto SA=J.NativeA.GetScale3D(),SB=J.NativeB.GetScale3D();
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_PREP02_JOINT native_frame=%d app_frame=%llu joint=%s child=%s parent=%s native_a=%s native_b=%s limits_raw_rad=%s collision=%d asset_index=%d raw_scale_a=%.17g,%.17g,%.17g raw_scale_b=%.17g,%.17g,%.17g"),
            P.NativeFrame,Frame,*J.Name.ToString(),*J.Child.ToString(),*J.Parent.ToString(),*J.NativeA.ToString(),*J.NativeB.ToString(),*J.AngularLimitsRad.ToString(),int32(J.bCollisionEnabled),J.AssetIndex,SA.X,SA.Y,SA.Z,SB.X,SB.Y,SB.Z);
    }''')
assert new[:new.index('inline TOptional<FXZOwnerDraft> BuildXZDraft')]==s[:s.index('inline TOptional<FXZOwnerDraft> BuildXZDraft')]
assert new[new.index('inline TOptional<FXZPolicyDraft> ReadActivePolicy'):new.index('inline void Emit(')]==s[s.index('inline TOptional<FXZPolicyDraft> ReadActivePolicy'):s.index('inline void Emit(')]
assert new.count('owner_changed=0 admission=0')==1
after=new.encode();out=r/'RigPrepareUE-joint-connector.h';out.open('xb').write(after)
patch=(f'diff --git a/{rel} b/{rel}\nindex {blob(raw)}..{blob(after)} 100644\n'+''.join(difflib.unified_diff(s.splitlines(keepends=True),new.splitlines(keepends=True),fromfile='a/'+rel,tofile='b/'+rel))).encode()
target=r/'CP32-native-joint-connector.patch';target.open('xb').write(patch)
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
 ('PhysicsCore/Private/ChaosEngineInterface.cpp',('const Chaos::FTransformPair& M = Constraint->GetJointTransforms();','return M[0];','return M[1];')),
 ('Experimental/ChaosCore/Public/Chaos/Core.h',('using FTransformPair = TVector<FRigidTransform3, 2>; ',)),
 ('Experimental/Chaos/Public/Chaos/Particle/ParticleUtilities.h',('return FRigidTransform3(ParticleLocalToCoMLocal(Particle, T.GetTranslation()), ParticleLocalToCoMLocal(Particle, T.GetRotation()));',)),
 ('Experimental/Chaos/Private/Chaos/PBDJointConstraints.cpp',('FParticleUtilities::ParticleLocalToCoMLocal(Particle0, ConstraintSettings[ConstraintIndex].ConnectorTransforms[Index0]);','OutX0 = P0 + Q0 * XL0.GetTranslation();','OutR0 = FRotation3(Q0 * XL0.GetRotation()).ToMatrix();')),
 ('Experimental/Chaos/Private/Chaos/Joint/PBDJointContainerSolver.cpp',('GetComRelativeTransform(Frame0), Particle1->GetComRelativeTransform(Frame1)',)),
 ('Experimental/Chaos/Public/Chaos/ParticleHandle.h',('FRigidTransform3 GetComRelativeTransform(const FRigidTransform3& T)','return FRigidTransform3(GetComRelativePosition(T.GetLocation()), GetComRelativeRotation(T.GetRotation()));'))]:
 b=(engine/n).read_bytes();src=b.decode('utf-8-sig').splitlines();hits={}
 for term in terms:
  hits[term.strip()]=[i+1 for i,l in enumerate(src) if term.strip() in l];assert hits[term.strip()],term
 pins[n]={'sha256':sha(b),'lines':hits}
proof={'status':'SOURCE_APPLY_REVERSE_PASS','compile':'NOT_RUN','runtime':'NOT_RUN','target':rel,'beforeSHA256':sha(raw),'beforeBlob':blob(raw),'afterSHA256':sha(after),'afterBlob':blob(after),'patchSHA256':sha(patch),'patchBlob':blob(patch),'patchBytes':len(patch),'postimageBytes':len(after),'runtimeWitness':{'logSHA256':sha(log),'transactionSHA256':sha(txraw),'runtimeSHA256':sha(rtbytes),'counts':{'bodies':len(bodies),'joints':len(joints),'shapes':len(shapes)},'types':[{'shapeType':k[0],'implicitType':k[1],'count':v} for k,v in types.items()],'firstGap':rt['policy'].split('gap=',1)[1],'rawJointScaleDisplay':'all 22 pairs 1.000000, six decimals only; exact false subpredicate not established','shapeProjection':'all projected rows accepted by source control flow before joint gate; exact vertices not emitted in CP32'},'engineSources':pins,'scope':'dynamic solver connector pose from actual position/rotation, preserve raw scale and identity, more precise existing rows; no material/active pair or transfer admission'}
(r/'joint-fix-proof.json').open('x',encoding='utf-8').write(json.dumps(proof,indent=2))
(r/'native-witness.json').open('x',encoding='utf-8').write(json.dumps({'logSHA256':sha(log),'lineCount':len(lines),'rows':rows},indent=2))
print(json.dumps(proof),flush=True)
