from pathlib import Path
import hashlib,json,difflib,subprocess,tempfile,shutil
r=Path(r'D:\PWGT\RIG-ORIGINAL-MESH-FIX-17')
prev=Path(r'D:\PWGT\RIG-CP28-NATIVE-WITNESS-16')
rel='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020P3/RigPrepareUE.h'
def sha(b):return hashlib.sha256(b).hexdigest()
def blob(b):return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
raw=(prev/'Stage'/rel).read_bytes()
assert sha(raw)=='52f68d03ed7ee8ecc520a08453c8b7901e57c422e240d28ea574243afb3cec04'
assert blob(raw)=='36bfda5af0754f632173000ac3e16b1c686af77a'
base=raw.decode()
a=base.index('inline USkeletalMeshComponent* OriginalMesh(APawn& Pawn){')
b=base.index('inline FPrepared Prepare(',a)
s=base[:a]+(r/'mesh-gate.txt').read_text(encoding='utf-8')+base[b:]
old='''    auto* Mesh=OriginalMesh(Pawn);
    if(!Mesh||!Mesh->IsRegistered()||!Mesh->HasBegunPlay()||!Mesh->HasValidPhysicsState())
        return Stop(TEXT("ORIGINAL_MESH_IDENTITY_OR_PHYSICS_STATE"));
'''
new='''    FOriginalMeshWitness MeshWitness;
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
'''
assert s.count(old)==1
s=s.replace(old,new,1)
newbytes=s.encode()
out=r/'RigPrepareUE.h';out.open('xb').write(newbytes)
patch=(f'diff --git a/{rel} b/{rel}\nindex {blob(raw)}..{blob(newbytes)} 100644\n'+''.join(difflib.unified_diff(base.splitlines(keepends=True),s.splitlines(keepends=True),fromfile='a/'+rel,tofile='b/'+rel))).encode()
target=r/'CP28-original-mesh-gate.patch';target.open('xb').write(patch)
git=shutil.which('git');assert git
with tempfile.TemporaryDirectory(prefix='check-',dir=r) as td:
 f=Path(td)/rel;f.parent.mkdir(parents=True);f.write_bytes(raw)
 for args in (['--check'],[],['--reverse','--check']):
  subprocess.run([git,'-c','core.autocrlf=false','apply',*args,str(target)],cwd=td,check=True,timeout=20)
 assert f.read_bytes()==newbytes
 subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse',str(target)],cwd=td,check=True,timeout=20)
 assert f.read_bytes()==raw
# Exact unchanged portions: all capsule, authority, generation and physics
# read/policy logic remain byte-identical; only existing mesh gate split.
assert s[:s.index('// CP30:')]==base[:a]
assert s[s.index('    Out.Mesh=Path(Mesh);'):]==base[base.index('    Out.Mesh=Path(Mesh);'):]
assert s[s.index('inline FPrepared Prepare('):s.index('    FOriginalMeshWitness MeshWitness;')]==base[b:base.index(old)]
assert s.count('GP020_RIG_MESH17')==1
assert s.count('FPhysicsCommand::ExecuteRead(Scene')==1
assert s.count('owner_changed=0 admission=0')==1
assert not any(k in s[s.index('// CP30:'):s.index('    Out.Mesh=Path(Mesh);')] for k in ('SetSkeletalMesh','SetPhysicsAsset','SetSimulatePhysics','RecreatePhysicsState','RegisterComponent(','InitAnim','SetCollisionEnabled','SpawnActor'))
# Actual retained evidence. Earlier authored roster and B039 report are pinned
# separately in the checkpoint; this only reads the local CP29 packet.
log=prev/'disposable-run/GP-010-B/roles/standalone/1/UE.log';rawlog=log.read_bytes()
assert sha(rawlog)=='28bfd1d601741b8b63bcae604845e42a8f6dbd5226431897e8400171c191762f'
lines=rawlog.decode('utf-8-sig').splitlines()
marks=('PWGv3_POSSESS pawn=BP_SirrohCharacter_C_0','PWGv3_UNPOSSESS pawn=BP_SirrohCharacter_C_0','PWGv3_POSSESS pawn=BP_SirrohCharacter_C_1','D2_INITIAL_FIXTURE status=0','D2_WRITER_OBSERVATION accepted=1','GP020_RIG_PREP02 native_frame=')
events=[{'line':i+1,'text':l} for i,l in enumerate(lines) if any(k in l for k in marks)]
assert len(events)==6,len(events)
packet=(prev/'ready.json').read_bytes()
assert sha(packet)=='31749e68d2b6063bf6aa64902159b2a7d8d9c27099450a3069867d79c634ce3b'
st=json.loads(packet)['state'];q=st['state']
assert st['pawn_epoch']==2 and q['anim_instances']==['/Game/Blueprints/SandboxCharacter_Mover_ABP.SandboxCharacter_Mover_ABP_C','/AST_InventorySystem/Acces/BackpackABP.BackpackABP_C']
proof=dict(status='SOURCE_APPLY_REVERSE_PASS',compile='NOT_RUN',runtime='NOT_RUN',target=rel,beforeSHA256=sha(raw),beforeBlob=blob(raw),afterSHA256=sha(newbytes),afterBlob=blob(newbytes),patchSHA256=sha(patch),patchBlob=blob(patch),patchBytes=len(patch),postimageBytes=len(newbytes),CP29=dict(logSHA256=sha(rawlog),readySHA256=sha(packet),events=events,pawnEpoch=st['pawn_epoch'],animInstances=q['anim_instances'],appliedProfile=q['native_ast']['applied_profile'],simBones=q['native_ast']['sim_bones']),scope='one bounded gate witness and explicit equivalent short-circuit denial; no positive predicate relaxed or claimed fixed')
(r/'proof.json').open('x',encoding='utf-8').write(json.dumps(proof,indent=2))
print(json.dumps(proof),flush=True)
