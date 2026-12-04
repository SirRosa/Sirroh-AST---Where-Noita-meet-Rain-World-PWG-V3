from pathlib import Path
import hashlib,json,difflib,subprocess,tempfile,shutil,re,collections,struct,math
r=Path(r'D:\PWGT\RIG-CP35-PAIR-MATERIAL-RUNTIME-23')
rel='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigPrepareUE.h'
def sha(b):return hashlib.sha256(b).hexdigest()
def blob(b):return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
txraw=(r/'transaction.json').read_bytes();assert sha(txraw)=='eb29e812c64dc6f23d6957da2e450ad08310be0436767515844cf094723b3bf4'
tx=json.loads(txraw)
assert tx['state']=='RESTORED_SLOT_RELEASED' and (tx['source'],tx['trees'],tx['protected'],tx['saves'],tx['processes'])==(98,12,20,2,0)
rtbytes=(r/'runtime-result.json').read_bytes();assert sha(rtbytes)=='6ddb030fb2d8859683dcc289ba320526a7222d061956fff1eccdc2a41bea4328'
rt=json.loads(rtbytes)
assert rt['F9']==1 and rt['exit']==0 and rt['processDrain']['status']=='CLEAR'
assert rt['mesh'].endswith('gap=MESH_GATE_PASS') and 'bodies=23 joints=22' in rt['marker']
assert 'draft=1 internal_suppress=68 internal_pending=185 env_suppress=0 env_pending=13 source_materials=23/23 source_pair_mixes=253/253 pending_scalar_targets=185/185 pending_default_mismatch=185 admission=0' in rt['policy']
log=(r/'disposable-run/GP-010-B/roles/standalone/1/UE.log').read_bytes();assert sha(log)=='d4e65b454bb94e92c0f9e691f407c13a0acefe5d3c25180ec2e854bea8793a0a'
lines=log.decode('utf-8-sig').splitlines()
keys=('D2_INITIAL_FIXTURE status=0','D2_WRITER_OBSERVATION accepted=1','GP020D32_DOMAIN_ORIGIN','GP020D32_COMMON frame=1 ','GP020_RIG_MESH17 native_frame=','GP020_RIG_PREP02 native_frame=','GP020_RIG_POLICY15 app_frame=','GP020_RIG_PREP02_CAP ','GP020_RIG_PREP02_BODY ','GP020_RIG_PREP02_SHAPE ','GP020_RIG_PREP02_JOINT ','GP020_RIG_PREP02_MASS ')
rows=[dict(line=i+1,text=l) for i,l in enumerate(lines) if any(k in l for k in keys)]
shapes=[x for x in rows if 'GP020_RIG_PREP02_SHAPE ' in x['text']]
assert (len(shapes),sum('GP020_RIG_PREP02_BODY ' in x['text'] for x in rows),sum('GP020_RIG_PREP02_JOINT ' in x['text'] for x in rows))==(23,23,22)
materials={};bones=collections.defaultdict(list)
for x in shapes:
 l=x['text'];assert 'projected=1 ' in l and 'source_material_gap=SOURCE_MATERIAL_GT_QUERY_MIRROR_ONLY' in l
 m=dict(kv.split('=') for kv in re.search(r'source_material=\{([^}]+)\}',l)[1].split(';'))
 h=int(m.pop('handle'));m={k:float(v) for k,v in m.items()}
 assert h not in materials or materials[h]==m
 materials[h]=m;bones[h].append(re.search(r'bone=(\S+)',l)[1])
assert {h:len(v) for h,v in bones.items()}=={1:2,257:21} and set(bones[1])=={'neck_02','head'}
# Independent float reference: actual source values. All 185 pending
# nominal mismatches imply the only default-matching pair (1,1) is excluded.
# Individual pending pair identities were not emitted, so the exact count
# of mixed pending pairs is unknown. Check both potential material groups
# for which a pending contact can exist, not an invented actual edge list.
def f(v):return struct.unpack('<f',struct.pack('<f',v))[0]
a=materials[257];b=materials[1]
hh=f(a['friction']**2);hl=f(a['friction']*b['friction']);ll=f(b['friction'])
lo=f(float(hl)*hl/hh)
def default(x,y):return f(math.sqrt(f(x*y)))
assert default(hh,hh)==hh and default(hh,lo)==hl and default(lo,lo)!=ll
reference={'group257Friction':hh,'group1Friction':lo,'bothRestitution':0,'nominalHighHigh':default(hh,hh),'nominalHighLow':default(hh,lo),'nominalLowLow':default(lo,lo),'sourceLowLow':ll,'lowLowExcludedInference':'only nominal-default match among all 253; actual pending_default_mismatch=185/185','scope':'candidate scalar assignment; assumes mixed edges exist, actual row graph checked in code; not native active contact'}
raw=(r/'Stage'/rel).read_bytes();assert sha(raw)=='9160b41574f31bc2d21e2d406c1cb9b80c2f998bcc962d6dc8356a27b25cc476'
assert blob(raw)=='0087f493f73957e4b12234adeb73e756f253fbdf'
s=raw.decode();new=s
def rep(a,b):
 global new
 assert new.count(a)==1,a[:150]
 new=new.replace(a,b,1)
rep('struct FXZPolicyDraft{',r'''// Native Box2D per-shape coefficient route. Never a completed material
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
struct FXZPolicyDraft{''')
rep('    FString FirstSourceMaterialGap;\n};','    FString FirstSourceMaterialGap;\n    TOptional<FXZD32DisabledRoute> DisabledRoute;\n    FString DisabledRouteGap=TEXT("D32_DISABLED_ROUTE_NOT_BUILT");\n};')
rep('struct FPrepared{',r'''// Limited two-material factorization of the *actual* pending graph.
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
struct FPrepared{''')
rep('''    else Gap=TEXT("XZ_POLICY_EFFECTIVE_PT_PAIR_RECEIPT_D32_MIX_ROUTE_ENVIRONMENT_AND_JOINT_LIMITS_REQUIRED");
    return MoveTemp(Result);''','''    else{
        Result.DisabledRoute=BuildDisabledD32Route(Result,Result.DisabledRouteGap);
        Gap=Result.DisabledRoute.IsSet()?
            TEXT("XZ_POLICY_EFFECTIVE_PT_PAIR_RECEIPT_DEFAULT_MIX_PROVENANCE_ENVIRONMENT_JOINT_LIMITS_AND_TRANSFER_REQUIRED"):
            Result.DisabledRouteGap;
    }
    return MoveTemp(Result);''')
rep('''    const auto* Policy=P.PolicyDraft.IsSet()?&P.PolicyDraft.GetValue():nullptr;
    UE_LOG''','''    const auto* Policy=P.PolicyDraft.IsSet()?&P.PolicyDraft.GetValue():nullptr;
    const auto* Route=Policy&&Policy->DisabledRoute.IsSet()?&Policy->DisabledRoute.GetValue():nullptr;
    UE_LOG''')
rep('''pending_default_mismatch=%d admission=0 gap=%s"),''','''pending_default_mismatch=%d disabled_route=%d route_shapes=%d route_mix_matches=%d route_internal_blocked=%d route_env_blocked=%d admission=0 gap=%s"),''')
rep('''        Policy?Policy->PendingNominalDefaultMismatches:0,*P.PolicyGap);''','''        Policy?Policy->PendingNominalDefaultMismatches:0,int32(Route!=nullptr),Route?Route->Shapes.Num():0,
        Route?Route->PendingMixMatches:0,Route?Route->SuppressedBlocked+Route->PendingBlocked:0,
        Route?Route->EnvironmentBlocked:0,*P.PolicyGap);
    if(Route)for(const auto& S:Route->Shapes)
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_D32_DISABLED23 app_frame=%llu revision=%llu epoch=%llu capsule=%llu high=%llu world_hash=%016llx body=%d shape=%d handle=%u friction=%.17g restitution=%.17g category=%016llx mask=%016llx group=%d applied=0"),
            Frame,Rev,(unsigned long long)Route->Stamp.epoch,(unsigned long long)Route->Capsule.id,
            (unsigned long long)Route->High,(unsigned long long)Route->WorldHash,S.Body,S.Shape,S.SourceHandle,
            double(S.Friction),double(S.Restitution),(unsigned long long)S.Filter.categoryBits,(unsigned long long)S.Filter.maskBits,S.Filter.groupIndex);''')
assert new.count('owner_changed=0 admission=0')==1
assert new[new.index('inline TOptional<FXZOwnerDraft> BuildXZDraft'):new.index('inline TOptional<FXZPolicyDraft> ReadActivePolicy')]==s[s.index('inline TOptional<FXZOwnerDraft> BuildXZDraft'):s.index('inline TOptional<FXZPolicyDraft> ReadActivePolicy')]
assert new[new.index('struct FSlot{'):new.index('inline void Emit(')]==s[s.index('struct FSlot{'):s.index('inline void Emit(')]
assert 'b2World_Set' not in new and 'b2Shape_Set' not in new and 'b2Create' not in new
after=new.encode();out=r/'RigPrepareUE-d32-disabled-route.h';out.open('xb').write(after)
patch=(f'diff --git a/{rel} b/{rel}\nindex {blob(raw)}..{blob(after)} 100644\n'+''.join(difflib.unified_diff(s.splitlines(keepends=True),new.splitlines(keepends=True),fromfile='a/'+rel,tofile='b/'+rel))).encode()
target=r/'CP35-d32-disabled-material-route.patch';target.open('xb').write(patch)
git=shutil.which('git');assert git
with tempfile.TemporaryDirectory(prefix='check-',dir=r) as td:
 fpath=Path(td)/rel;fpath.parent.mkdir(parents=True);fpath.write_bytes(raw)
 for args in (['--check'],[],['--reverse','--check']):
  subprocess.run([git,'-c','core.autocrlf=false','apply',*args,str(target)],cwd=td,check=True,timeout=20)
 assert fpath.read_bytes()==after
 subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse',str(target)],cwd=td,check=True,timeout=20)
 assert fpath.read_bytes()==raw
pins={}
for n,terms in [
 ('Plugins/AST_PWGv3/Source/ThirdParty/Box2D-3.2.0/include/box2d/types.h',('The default uses sqrt(frictionA * frictionB).','The default uses max(restitutionA, restitutionB).','uint64_t categoryBits;','uint64_t maskBits;','int groupIndex;')),
 ('Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/World32.h',('auto d=b2DefaultWorldDef();d.gravity={0,-9.81f};d.workerCount=1;w=b2CreateWorld(&d);',)),
 ('Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigPolicy32.h',('if(a.groupIndex!=0&&a.groupIndex==b.groupIndex)return a.groupIndex>0;','return (a.categoryBits&b.maskBits)!=0&&(b.categoryBits&a.maskBits)!=0;','out.highWater=world.high;out.worldStateHash=world.stateHash();'))]:
 b=(r/'Stage'/n).read_bytes();src=b.decode('utf-8-sig').splitlines();hits={}
 for term in terms:
  hits[term]=[i+1 for i,l in enumerate(src) if term in l];assert hits[term],term
 pins[n]={'sha256':sha(b),'lines':hits}
proof={'status':'SOURCE_APPLY_REVERSE_PASS','compile':'NOT_RUN','runtime':'NOT_RUN','target':rel,'beforeSHA256':sha(raw),'beforeBlob':blob(raw),'afterSHA256':sha(after),'afterBlob':blob(after),'patchSHA256':sha(patch),'patchBlob':blob(patch),'patchBytes':len(patch),'postimageBytes':len(after),'runtimeWitness':{'logSHA256':sha(log),'transactionSHA256':sha(txraw),'runtimeSHA256':sha(rtbytes),'counts':{'bodies':23,'shapes':23,'joints':22,'sourceMaterials':23,'sourcePairMixes':253,'pendingScalarTargets':185,'pendingDefaultMismatch':185},'materialValues':materials,'bonesPerHandle':dict(bones),'policy':rt['policy']},'referenceEvaluation':reference,'sourcePins':pins,'scope':'native b2Filter and per-shape scalar coefficient values bound to actual D32 boundary; all masks zero, no native object creation, no active transfer, no global callback, no claim of actual default callback identity'}
(r/'disabled-route-proof.json').open('x',encoding='utf-8').write(json.dumps(proof,indent=2))
(r/'native-witness.json').open('x',encoding='utf-8').write(json.dumps({'logSHA256':sha(log),'lineCount':len(lines),'rows':rows},indent=2))
print(json.dumps(proof,ensure_ascii=False),flush=True)
