#!/usr/bin/env python3
"""Read-only re-pin of CP38 receiver against D13's cb015729 layer.
Write only a small private scratch of touched pre/postimages, no project copy.
"""
from pathlib import Path
import hashlib,json,difflib,shutil,subprocess
r=Path(r'D:\PWGT\RIG-PLANAR-PROFILE-26')
d=Path(r'D:\PWGT\D13-COMPOSE-STARTUP-06')
p=Path(r'D:\PWGT\RIG-CP37-JOINT-NATIVE-25')
s=d/'Stage';old=p/'Stage';cp38=p/'OwnerDisabledProbe'
out=r/'D13Receiver';out.mkdir()
def sha(b):return hashlib.sha256(b).hexdigest()
def blob(b):return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
def pins(b):return {'sha256':sha(b),'gitBlob':blob(b),'bytes':len(b)}
def read(f):return f.read_bytes()
common=d/'CP116-native-common-H03-LOGOUT-RESET-CP16-P3.patch'
proof=d/'integration-proof.json'
assert sha(read(common))=='cb015729963a25b8dcd38889dc5aa6aeb146518cb88c22076c39ab7c67f78732'
assert sha(read(proof))=='c9b1a784055e0d812aa4ef1068c119b5fce694773558d95b992a899a74667cc4'
assert sha(read(cp38/'CP37-disabled-owner-native-readback.patch'))=='34228c53f8c45be76d9b94a5c5a655b34a0c3b83be2876542f81e43dadda0dbb'
integrated=json.loads(read(proof))
oldproof=json.loads(read(cp38/'proof.json'))
base='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/'
world=base+'GP020D32/World32.h'
runtime=base+'GP020D32/Runtime32.inl'
policy=base+'GP020P3/RigPolicy32.h'
prepare=base+'GP020P3/RigPrepareUE.h'
deps=[base+'GP020P3/RigPlan32.h',base+'GP020D32/Coordinator32.h',base+'GP020D32/Session32.h']
def verify_common(path):
    b=read(s/path);expected=integrated['files'][path]['postimage']
    assert pins(b)==expected,(path,pins(b),expected)
    return b
before={world:verify_common(world),runtime:verify_common(runtime),policy:None,prepare:None}
assert not (s/policy).exists() and not (s/prepare).exists()
dep_pins={x:pins(verify_common(x)) for x in deps}
assert sha(before[runtime])=='4a900587d018dd26a1e930a71e05118bc04ebd634f287241281f8a836a8e5cc6'
assert all(b is None or b'\r' not in b for b in before.values())
after={}
for path in (policy,prepare,runtime):
    oldbefore=read(cp38/'Preimage'/path);oldafter=read(cp38/'Postimage'/path)
    pp=oldproof['files'][path]
    assert sha(oldbefore)==pp['beforeSHA256'] and sha(oldafter)==pp['afterSHA256']
    assert blob(oldbefore)==pp['beforeBlob'] and blob(oldafter)==pp['afterBlob']
    if path!=runtime: after[path]=oldafter
def rep(t,a,b):
    assert t.count(a)==1,a[:100]
    return t.replace(a,b,1)
w=before[world].decode()
w=rep(w,'namespace p3 { class RigBoundary; }','namespace p3 { class RigBoundary; class RigPolicyBoundary; }')
w=rep(w,'    friend class p3::RigBoundary; // offline same-world boundary candidate',
          '    friend class p3::RigBoundary; // offline same-world boundary candidate\n    friend class p3::RigPolicyBoundary; // RIG scoped disabled probe and read-only capture')
after[world]=w.encode()
# Extract exactly the owner gate from already pinned CP38, not D13's older
# whole runtime. Preserve reset, logout, attached, startup and all other code.
ref=read(cp38/'Postimage'/runtime).decode()
a='        // Separate opt-in RIG preparation only.'
b='        // Bounded fixture telemetry: ordered pair list, no per-pawn solver step.'
assert ref.count(a)==1 and ref.count(b)==1
gate=ref[ref.index(a):ref.index(b)]
assert gate.count('PWGv3RigDisabledOwnerProbe25')==1 and gate.count('Receipt.fatal')==1
assert gate.count('!Joint&&!bJ3&&!bAttached&&!bNativeRequested')==1
assert gate.count('bRigPrepare02Attempted=true')==1 and gate.count('Clock->topologyStable()')==1
assert gate.count('Pawns.Num()==1')==1 and gate.count('NM_Standalone')==1
t=before[runtime].decode()
assert 'PWGv3RigPrepare02' not in t and 'bRigPrepare02Attempted' not in t
t=rep(t,'#include "Physics2D/GP020D32/Prediction32.h"','#include "Physics2D/GP020D32/Prediction32.h"\n#include "Physics2D/GP020P3/RigPrepareUE.h"')
t=rep(t,'    uint64_t Epoch=0,NextId=0;bool bReplayDone=false;','    uint64_t Epoch=0,NextId=0;bool bReplayDone=false;\n    bool bRigPrepare02Attempted=false;')
t=rep(t,b,gate+b)
after[runtime]=t.encode()
# Verify actual D13 Runtime delta consists exclusively of those three
# insertions, and the original source is recovered byte for byte.
un=t.replace(gate,'',1).replace('\n    bool bRigPrepare02Attempted=false;','',1).replace('\n#include "Physics2D/GP020P3/RigPrepareUE.h"','',1)
assert un.encode()==before[runtime]
assert after[policy]==read(cp38/'Postimage'/policy) and after[prepare]==read(cp38/'Postimage'/prepare)
paths=(world,runtime,policy,prepare)
patch='';rows={}
for path in paths:
    x=before[path];y=after[path]
    patch+=''.join(difflib.unified_diff([] if x is None else x.decode().splitlines(keepends=True),
                y.decode().splitlines(keepends=True),'/dev/null' if x is None else 'a/'+path,'b/'+path))
    if x is not None:
        dst=out/'Preimage'/path;dst.parent.mkdir(parents=True,exist_ok=True);dst.write_bytes(x)
    dst=out/'Postimage'/path;dst.parent.mkdir(parents=True,exist_ok=True);dst.write_bytes(y)
    rows[path]={'before':'ABSENT' if x is None else pins(x),'after':pins(y)}
patchpath=out/'CP38-owner-receiver-on-cb015729.patch';patchpath.write_bytes(patch.encode())
scratch=out/'ApplyCheck';shutil.copytree(out/'Preimage',scratch)
git=shutil.which('git');assert git
for args in (['--check'],[],['--reverse','--check']):
    subprocess.run([git,'-c','core.autocrlf=false','apply',*args,str(patchpath)],cwd=scratch,check=True,timeout=20)
for path in paths:assert read(scratch/path)==after[path]
subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse',str(patchpath)],cwd=scratch,check=True,timeout=20)
for path in paths:
    if before[path] is None:assert not (scratch/path).exists()
    else:assert read(scratch/path)==before[path]
    # re-read D13, not mutate it
    if before[path] is None:assert not (s/path).exists()
    else:assert read(s/path)==before[path]
for path in deps:assert pins(read(s/path))==dep_pins[path]
assert sha(read(common))=='cb015729963a25b8dcd38889dc5aa6aeb146518cb88c22076c39ab7c67f78732'
assert sha(read(proof))=='c9b1a784055e0d812aa4ef1068c119b5fce694773558d95b992a899a74667cc4'
result={'status':'REPIN_APPLY_REVERSE_PASS_NOT_COMPILED','commonPatchSHA256':sha(read(common)),
        'commonProofSHA256':sha(read(proof)),'cp38PatchSHA256':oldproof['patchSHA256'],
        'patch':pins(read(patchpath)),'files':rows,'readOnlyDependencies':dep_pins,
        'commonStageChanged':False,'liveTreeTouched':False,'nativeBuild':'NOT_RUN','runtime':'NOT_RUN',
        'activation':'NOT_RUN','getUp':'NOT_RUN','mappedJointAdmissionChanged':False}
(out/'proof.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
print(json.dumps(result,indent=2))
