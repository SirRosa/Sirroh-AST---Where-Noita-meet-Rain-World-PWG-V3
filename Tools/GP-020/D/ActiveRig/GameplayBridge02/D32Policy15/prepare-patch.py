from pathlib import Path
import hashlib,json,difflib,subprocess,tempfile,shutil
r=Path(r'D:\PWGT\RIG-D32-POLICY-15')
p=Path(r'D:\PWGT\RIG-SP-RENAME-08\Stage-v2\Plugins\AST_PWGv3\Source')
prefix='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/'
wp=prefix+'GP020D32/World32.h';up=prefix+'GP020P3/RigPrepareUE.h';hp=prefix+'GP020P3/RigPolicy32.h'
def sha(b):return hashlib.sha256(b).hexdigest()
def blob(b):return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
world=(p/'AST_PWGv3/Private/Physics2D/GP020D32/World32.h').read_bytes()
ue=(Path(r'D:\PWGT\RIG-OWNER-DESCRIPTOR-14')/'RigPrepareUE.h').read_bytes()
assert sha(world)=='09106c75327b27ee5dfec1f0e3233e0464f38818dcadadc14ab298d8b7902196'
assert sha(ue)=='063c14edf10bd7a5f2a7c62d76af3261cef43414028ea7070541cae964204b41'
assert blob(ue)=='4e54e33c2adcb42c82fa3b6e45a2be2d5f6e697c'
def rep(s,a,b):
 assert s.count(a)==1,a[:140]
 return s.replace(a,b,1)
w=world.decode()
w=rep(w,'namespace p3 { class RigBoundary; }','namespace p3 { class RigBoundary; class RigPolicyBoundary; }')
w=rep(w,'    friend class p3::RigBoundary; // offline same-world boundary candidate','    friend class p3::RigBoundary; // offline same-world boundary candidate\n    friend class p3::RigPolicyBoundary; // RIG read-only policy capture')
s=ue.decode()
s=rep(s,'#include "RigPlan32.h"','#include "RigPlan32.h"\n#include "RigPolicy32.h"')
bridge=(r/'policy-bridge.txt').read_text(encoding='utf-8')
i=bridge.index('inline TOptional<FXZPolicyDraft> ReadActivePolicy(')
s=rep(s,'struct FPrepared{',bridge[:i]+'\nstruct FPrepared{')
s=rep(s,'    TOptional<FXZOwnerDraft> XZDraft;FString XZGap=TEXT("XZ_NOT_CAPTURED");','    TOptional<FXZOwnerDraft> XZDraft;FString XZGap=TEXT("XZ_NOT_CAPTURED");\n    TOptional<FXZPolicyDraft> PolicyDraft;FString PolicyGap=TEXT("XZ_POLICY_NOT_CAPTURED");')
s=rep(s,'struct FSlot{',bridge[i:]+'\nstruct FSlot{')
s=rep(s,'Out.XZDraft.Reset();Out.XZGap=Why;','Out.XZDraft.Reset();Out.XZGap=Why;Out.PolicyDraft.Reset();Out.PolicyGap=Why;')
s=rep(s,'    if(Out.Gap.IsEmpty())Out.Gap=TEXT("NO_MEASURED_PLANAR_SHAPE_PAIR_POLICY_AND_SP_OWNER_HANDOFF");','''    // Same completed common D32 boundary, after the Chaos read and drift gate.
    Out.PolicyDraft=ReadActivePolicy(Out,Solver,Out.PolicyGap);
    if(Out.Gap.IsEmpty())Out.Gap=TEXT("NO_MEASURED_PLANAR_SHAPE_PAIR_POLICY_AND_SP_OWNER_HANDOFF");''')
# One bounded diagnostic, does not alter PREP02 main marker.
s=rep(s,'    if(P.bCapsuleObserved)UE_LOG','''    const auto* Policy=P.PolicyDraft.IsSet()?&P.PolicyDraft.GetValue():nullptr;
    UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_POLICY15 app_frame=%llu revision=%llu draft=%d internal_suppress=%d internal_pending=%d env_suppress=%d env_pending=%d admission=0 gap=%s"),
        Frame,Rev,int32(Policy!=nullptr),Policy?Policy->InternalSuppressed:0,Policy?Policy->InternalPending:0,
        Policy?Policy->EnvironmentSuppressed:0,Policy?Policy->EnvironmentPending:0,*P.PolicyGap);
    if(P.bCapsuleObserved)UE_LOG''')
h=(r/'RigPolicy32.h').read_bytes()
# Actual code diff. Use new file mode for header, existing exact preimages.
changes=[(wp,world,w.encode()),(up,ue,s.encode()),(hp,None,h)]
parts=[]
for path,before,after in changes:
 a=[] if before is None else before.decode().splitlines(keepends=True)
 b=after.decode().splitlines(keepends=True)
 head=f'diff --git a/{path} b/{path}\n'
 if before is None:head+=f'new file mode 100644\nindex 0000000..{blob(after)}\n'
 else:head+=f'index {blob(before)}..{blob(after)} 100644\n'
 parts.append(head+''.join(difflib.unified_diff(a,b,fromfile='/dev/null' if before is None else 'a/'+path,tofile='b/'+path)))
patch=''.join(parts).encode()
target=r/'CP27-rig-d32-policy.patch';target.open('xb').write(patch)
# Apply the new patch over CP27 preimage; no shared branch or project mutation.
git=shutil.which('git');assert git
with tempfile.TemporaryDirectory(prefix='check-',dir=r) as td:
 for path,before,after in changes:
  f=Path(td)/path;f.parent.mkdir(parents=True,exist_ok=True)
  if before is not None:f.write_bytes(before)
  else:assert not f.exists()
 for args in (['--check'],[],['--reverse','--check']):
  subprocess.run([git,'-c','core.autocrlf=false','apply',*args,str(target)],cwd=td,check=True,timeout=20)
 for path,before,after in changes:assert (Path(td)/path).read_bytes()==after,path
 subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse',str(target)],cwd=td,check=True,timeout=20)
 for path,before,after in changes:
  f=Path(td)/path
  assert (not f.exists()) if before is None else f.read_bytes()==before,path
# Verify one native boundary call and no unrelated edits.
assert w.replace(' class RigPolicyBoundary;','').replace('\n    friend class p3::RigPolicyBoundary; // RIG read-only policy capture','')==world.decode()
assert s.count('Out.PolicyDraft=ReadActivePolicy(Out,Solver,Out.PolicyGap);')==1
assert s.count('FPhysicsCommand::ExecuteRead(Scene')==1
assert s.count('owner_changed=0 admission=0')==1
assert s.count('GP020_RIG_POLICY15')==1
assert 'PendingActivePolicy' in h.decode() and 'b2Shape_GetSurfaceMaterial' in h.decode()
assert not any(x in h.decode() for x in ('b2Create','b2Destroy','b2World_Step','b2Shape_Set','b2Joint_Set','b2Body_Set'))
# Actual pinned Box2D header source contracts; no native compilation.
header=p/'ThirdParty/Box2D-3.2.0/include/box2d'
pins={}
for name,expected,terms in [
 ('box2d.h','a4533fbfc021aa607d8e9abb7ad040a30ad9532566356f6b15e568496b59cf28',('b2Shape_GetFilter','b2Shape_GetSurfaceMaterial','b2Joint_GetCollideConnected','b2Body_GetShapeCount','b2World_GetCounters')),
 ('types.h','053ff4e5f110d851e4a2ac6b788893d0bb127febd26bf28892bebfd083695d15',('Non-zero group filtering always','wins against the mask bits','int bodyCount','int shapeCount','int jointCount','typedef struct b2SurfaceMaterial'))]:
 raw=(header/name).read_bytes();assert sha(raw)==expected
 lines=raw.decode('utf-8-sig').splitlines();hits={}
 for term in terms:
  hits[term]=[i+1 for i,l in enumerate(lines) if term in l];assert hits[term],term
 pins[name]={'sha256':sha(raw),'lines':hits}
# Read-only audit of all pinned common native source for custom filtering and mixing hooks.
terms=('b2World_SetCustomFilterCallback','b2World_SetFrictionCallback','b2World_SetRestitutionCallback','b2Shape_SetFilter','b2Joint_SetCollideConnected','enableCustomFiltering')
observed=[];auditCount=0
for f in (p/'AST_PWGv3').rglob('*'):
 if f.suffix not in ('.h','.cpp','.inl'):continue
 auditCount+=1
 for i,line in enumerate(f.read_text(encoding='utf-8-sig',errors='strict').splitlines()):
  if any(t in line for t in terms):observed.append({'path':str(f.relative_to(p)),'line':i+1,'text':line.strip()})
assert not observed,observed
for path,before,after in changes:
 if path!=hp:(r/Path(path).name).open('xb').write(after)
proof={'status':'SOURCE_APPLY_REVERSE_PASS','compile':'NOT_RUN','runtime':'NOT_RUN','patchSHA256':sha(patch),'patchBlob':blob(patch),'patchBytes':len(patch),'files':[{'path':path,'beforeSHA256':sha(before) if before else None,'beforeBlob':blob(before) if before else None,'afterSHA256':sha(after),'afterBlob':blob(after),'bytes':len(after)} for path,before,after in changes],'box2dHeaders':pins,'stagedSourceAudit':{'files':auditCount,'callbackOrFilterMutationHits':observed,'scope':'pinned CP21 AST_PWGv3 only; not a native callback proof'},'unresolved':'authoritative prospective rig filter mapping, runtime ignore/modifier rules, material and planar joint semantics; no admission'}
(r/'proof.json').write_text(json.dumps(proof,indent=2),encoding='utf-8')
print(json.dumps(proof),flush=True)
