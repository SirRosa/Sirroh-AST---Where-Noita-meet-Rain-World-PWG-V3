#!/usr/bin/env python3
"""Read-only comparison with H4 CP31+CP33 artifacts. No writes to their trees."""
from pathlib import Path
import hashlib,json,subprocess,shutil,difflib
r=Path(r'D:\PWGT\RIG-NATIVE-WITNESS-PREP-27')
rig=Path(r'D:\PWGT\RIG-PLANAR-PROFILE-26\D13Receiver')
h31=Path(r'D:\PWGT\H4-LATEJOIN-COMPOSE-HANDOFF-31')
h33=Path(r'D:\PWGT\H4-LATEJOIN-NATIVE-COMPILE-FIX-33')
def sha(b):return hashlib.sha256(b).hexdigest()
def pin(b):return dict(sha256=sha(b),gitBlob=hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest(),bytes=len(b))
def load(f,s):
    b=f.read_bytes();assert sha(b)==s;return json.loads(b)
m31=load(h31/'CP31-compose-manifest.json','32b4ac577318d2525a65fe3e063a02d6355ff6c763c4ef8ad5e26443cb5cfb61')
m33=load(h33/'CP33-fix-manifest.json','8a64e73eeb790229c83d22fae0df4369427073d73c71e48cb15e4b05480d8317')
assert pin((h31/m31['patch']['name']).read_bytes())=={k:m31['patch'][k] for k in ('sha256','gitBlob','bytes')}
assert pin((h33/m33['patch']['name']).read_bytes())=={k:m33['patch'][k] for k in ('sha256','gitBlob','bytes')}
assert m33['parentManifestSHA256']==sha((h31/'CP31-compose-manifest.json').read_bytes()) and m33['parentPatchSHA256']==m31['patch']['sha256']
assert m31['basePatchSHA256']=='cb015729963a25b8dcd38889dc5aa6aeb146518cb88c22076c39ab7c67f78732'
p31={x['path']:x for x in m31['files']};p33={x['path']:x for x in m33['files']}
rp=json.loads((rig/'proof.json').read_bytes());witness=json.loads((r/'proof.json').read_bytes())
prefix='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/'
runtime=prefix+'GP020D32/Runtime32.inl';world=prefix+'GP020D32/World32.h'
prepare=prefix+'GP020P3/RigPrepareUE.h';policy=prefix+'GP020P3/RigPolicy32.h'
src={}
for p in (world,runtime,prefix+'GP020D32/Coordinator32.h',prefix+'GP020D32/Session32.h',prefix+'GP020P3/RigPlan32.h',prepare,policy):
    if p in p33:
        b=(h33/'Recheck'/p).read_bytes();assert pin(b)==p33[p]['postimage']
        assert p31[p]['postimage']==p33[p]['preimage']
    elif (h31/'Merged'/p).is_file():
        b=(h31/'Merged'/p).read_bytes()
        if p in p31:assert pin(b)==p31[p]['postimage']
        else:assert pin(b)==rp['readOnlyDependencies'][p]
    else:b=None
    src[p]=b
assert src[prepare] is None and src[policy] is None
# Compare original RIG header dependency pins with exact H4 postimages.
comparison={}
for p,b in src.items():
    expected=(rp['files'][p]['before'] if p in rp['files'] else rp['readOnlyDependencies'][p])
    actual='ABSENT' if b is None else pin(b)
    comparison[p]={'rigParentPreimage':expected,'h4CP33Postimage':actual,'equal':expected==actual}
# Do not apply a parent patch to H4 in place; only touched files in private scratch.
scratch=r/'H4Compare';scratch.mkdir()
for p in (world,runtime):
    f=scratch/p;f.parent.mkdir(parents=True,exist_ok=True);f.write_bytes(src[p])
parentpatch=rig/'CP38-owner-receiver-on-cb015729.patch';git=shutil.which('git');assert git
check=subprocess.run([git,'-c','core.autocrlf=false','apply','--check',str(parentpatch)],cwd=scratch,capture_output=True,text=True,timeout=20)
result={'status':'READ_ONLY_CP33_COMPARED','h4CP31ManifestSHA256':m33['parentManifestSHA256'],'h4CP31PatchSHA256':m33['parentPatchSHA256'],
        'h4CP33ManifestSHA256':sha((h33/'CP33-fix-manifest.json').read_bytes()),'h4CP33PatchSHA256':m33['patch']['sha256'],
        'h4CP31Commit':m33['parentPatchCommit'],'files':comparison,
        'directParentPatchCheck':{'exit':check.returncode,'stdout':check.stdout,'stderr':check.stderr}}
# If direct parent application is clean, prove it preserves actual H4
# additions and the CP33 rename, then check our new header patch only.
# Otherwise supply precise anchors and refuse direct merge. No H4 branch write.
if check.returncode==0:
    subprocess.run([git,'-c','core.autocrlf=false','apply',str(parentpatch)],cwd=scratch,check=True,timeout=20)
    new=(scratch/prepare).read_bytes();assert pin(new)==witness['files'][prepare]['preimage']
    after=(scratch/runtime).read_text(encoding='utf-8')
    base=src[runtime].decode()
    # Parent runtime delta consists solely of 3 insertions.
    canonical=(rig/'Postimage'/runtime).read_text(encoding='utf-8')
    a='        // Separate opt-in RIG preparation only.'
    b='        // Bounded fixture telemetry: ordered pair list, no per-pawn solver step.'
    gate=canonical[canonical.index(a):canonical.index(b)]
    un=after.replace(gate,'',1).replace('\n    bool bRigPrepare02Attempted=false;','',1).replace('\n#include "Physics2D/GP020P3/RigPrepareUE.h"','',1)
    assert un==base
    w=(scratch/world).read_text(encoding='utf-8')
    un=w.replace('namespace p3 { class RigBoundary; class RigPolicyBoundary; }','namespace p3 { class RigBoundary; }',1).replace('\n    friend class p3::RigPolicyBoundary; // RIG scoped disabled probe and read-only capture','',1)
    assert un==src[world].decode()
    subprocess.run([git,'-c','core.autocrlf=false','apply','--check',str(r/'CP39-native-witness-27.patch')],cwd=scratch,check=True,timeout=20)
    result['witnessPatchCheck']='PASS_AFTER_PARENT_IN_SCRATCH_ONLY'
    result['parentPreservesH4BytesAfterRemovingAdditions']=True
    result['scratchCombinedPins']={p:pin((scratch/p).read_bytes()) for p in (runtime,world,prepare,policy)}
    subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse',str(parentpatch)],cwd=scratch,check=True,timeout=20)
    assert (scratch/world).read_bytes()==src[world] and (scratch/runtime).read_bytes()==src[runtime]
    assert not (scratch/prepare).exists() and not (scratch/policy).exists()
else:
    t=src[runtime].decode();w=src[world].decode()
    result['witnessPatchCheck']='WAIT_REBASE_PARENT'
    result['minimalParentMergeAnchors']={
        'runtimeIncludeAnchorCount':t.count('#include "Physics2D/GP020D32/Prediction32.h"'),
        'runtimeMemberAnchorCount':t.count('    uint64_t Epoch=0,NextId=0;bool bReplayDone=false;'),
        'runtimeGateAnchorCount':t.count('        // Bounded fixture telemetry: ordered pair list, no per-pawn solver step.'),
        'worldNamespaceAnchorCount':w.count('namespace p3 { class RigBoundary; }'),
        'worldFriendAnchorCount':w.count('    friend class p3::RigBoundary; // offline same-world boundary candidate'),
        'preserve':'H4 CP33 verify macro fix and all H4 authority gates; reapply only RIG friend, include, one-shot member, SP-only gate and two exact headers.'}
for p,b in src.items():
    if p in p33:assert (h33/'Recheck'/p).read_bytes()==b
    elif b is not None:assert (h31/'Merged'/p).read_bytes()==b
    else:assert not (h31/'Merged'/p).exists()
result['h4ArtifactsChanged']=False
result['nativeBuild']='NOT_RUN';result['runtime']='NOT_RUN'
(r/'h4-readonly-comparison.json').write_bytes((json.dumps(result,indent=2)+'\n').encode())
print(json.dumps(result,indent=2))
