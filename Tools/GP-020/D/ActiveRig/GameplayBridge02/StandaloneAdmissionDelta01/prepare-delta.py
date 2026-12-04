from pathlib import Path as P
import hashlib,json,difflib,subprocess,shutil,itertools
r=P(r'D:\PWGT\RIG-CP44-SP-ADMISSION-DELTA-01')
cp=P(r'D:\PWGT\RIG-CP42-CHAOS-LINK-NATIVE-30')
old=P(r'D:\PWGT\RIG-CP37-JOINT-NATIVE-25\Stage')
path='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/PWGv3DynamicPlayground.cpp'
def sha(b):return hashlib.sha256(b).hexdigest()
def pin(b):return dict(sha256=sha(b),gitBlob=hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest(),bytes=len(b))
def read(p,h):
 b=p.read_bytes();assert sha(b)==h,(str(p),sha(b));return json.loads(b)
cm=read(cp/'candidate-manifest.json','fd8a0132179920d3688b898a26a273d87a443e59ffe216f79bf317fd83b412f6')
cpmap=read(cp/'compose-proof.json','0dc48008621a5c3a37086965c89e94dd9c04265665b7597da0a4103987a7331f')
proof=read(P(r'D:\PWGT\RIG-CP43-SP-01\admission-proof.json'),'43a899c23c12063c1d5d38e4d385ee027bcc25b6fb54b1a6d92e1b1f235efa01')
assert cm['buildExit']==0 and cm['composeProofSHA256']=='0dc48008621a5c3a37086965c89e94dd9c04265665b7597da0a4103987a7331f'
assert proof['candidateManifestSHA256']=='fd8a0132179920d3688b898a26a273d87a443e59ffe216f79bf317fd83b412f6'
stage=cp/'Stage'
def stagepins():return {f.relative_to(stage).as_posix():pin(f.read_bytes()) for f in stage.rglob('*') if f.is_file()}
inputs=stagepins();assert len(inputs)==111 and inputs==cpmap['inputs']
assert all(cm['inputs'][k]==v['sha256'] for k,v in inputs.items())
src=(stage/path).read_bytes();prior=(old/path).read_bytes()
assert sha(prior)=='88dd87851e9b798786184904d808b616d9c0f21ce9e6c4555da82510cc4e1559'
assert sha(src)==proof['source'][path]['sha256']
# Extract existing CP38 gate as bytes, not a reconstruction.
a=b'    // Only the explicit original-pawn standalone RIG preparation pilot.\n'
b=b'    }else if(bJ1?(GS->bPersistenceEnabled||(J3Requested()?'
assert prior.count(a)==1 and prior.count(b)==1
start=prior.index(a);end=prior.index(b,start)
block=prior[start:end]+b'    }else '
gateStart=b'    if(bJ1?(GS->bPersistenceEnabled||(J3Requested()?'
gateEnd=b'(GS->PlayerArray.Num()<2||GS->PlayerArray.Num()>8))return false;\n'
assert src.count(gateStart)==1
i=src.index(gateStart);j=src.index(gateEnd,i)+len(gateEnd)
gate=src[i:j]
assert prior[end:end+len(block[-10:])]==b'    }else '
assert prior[end+len(b'    }else '):end+len(b'    }else ')+len(gate)-4]==gate[4:]
assert src[:i].endswith(b'    if(!GM||!GM->IsGateOpen()||!GS||!GS->bFixtureReady||GS->ReadyEpoch<0||GS->ReadyEpoch<=D32ClosedReadyEpoch)return false;\n')
act=src.index(b'bool APWGv3DynamicPlayground::Activate(){')
assert src[act:i].startswith(b'bool APWGv3DynamicPlayground::Activate(){\n    if(J3ResetBlocked())return false;\n#if PWGV3_WITH_BOX2D32\n')
assert b'PWGv3RigPrepare02' not in src[act:i]
post=src[:i]+block+gate[4:]+src[j:]
# Exact projection: remove newly selected branch and replace else with
# the original if; the entire original file, including reset/MP code,
# must be reconstructed byte-for-byte, not merely a line count.
assert post[:i]==src[:i] and post[i+len(block)+len(gate)-4:]==src[j:]
assert post[:i]+b'    '+post[i+len(block):]==src
assert post[i:i+len(block)]==block
assert post.count(b'    if(J3ResetBlocked())return false;')==src.count(b'    if(J3ResetBlocked())return false;')
# Ensure all original CP38 local/authority/original-pawn conditions retained.
tokens=[b'GetNetMode()==NM_Standalone&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigPrepare02"))',
 b'if(bJ1||GS->bPersistenceEnabled||GS->PlayerArray.Num()!=1||',
 b'PWGv3J3TerrainMP',b'PWGv3J3AttachedPilot',b'PWGv3D32NativePendulum',b'PWGv3Physics2DNativeRef',b'PWGv3H03JumpTrace',
 b'PWGv3Role=',b'ProcessRole!=TEXT("standalone")',
 b'PS->HasAuthority()',b'PS->GetPlayerId()<=0',b'PS->PawnEpoch<=0',b'PS->ConnectionId.IsEmpty()',b'Pawn->HasAuthority()',
 b'Pawn->IsLocallyControlled()',b'/Game/SirrohIntegration/BP_SirrohCharacter.BP_SirrohCharacter_C',
 b'PC->HasAuthority()',b'PC->IsLocalController()',b'PC->GetPawn()!=Pawn',
 b'PC->GetPlayerState<APWGv3SandboxPlayerState>()!=PS',b'PC->GetWorld()!=GetWorld()',
 b'GetPlayerControllerIterator()',b'if(It->Get()!=PC)return false;',b'if(Controllers!=1)return false;']
assert all(x in block for x in tokens)
# Existing CP43 resim/pending-frame/owner guards preserved in actual files.
runtimePath=path.replace('PWGv3DynamicPlayground.cpp','GP020D32/Runtime32.inl')
rigPath=path.replace('PWGv3DynamicPlayground.cpp','GP020P3/RigPrepareUE.h')
runtime=(stage/runtimePath).read_bytes();rig=(stage/rigPath).read_bytes()
assert b'Params.TimeStep.bIsResimulating||F<0' in runtime
assert b'!Joint&&!bJ3&&!bAttached&&!bNativeRequested&&PendingRetire.empty()&&Pawns.Num()==1' in runtime
assert b'GS.GetNetMode()==NM_Standalone&&GS.HasAuthority()&&Session->tick()>0' in runtime
assert b'!Solver.AreAnyTasksPending()&&!static_cast<const Chaos::FPhysicsSolverBase&>(Solver).IsResimming()' in rig
assert b'Solver.GetThreadingMode()==Chaos::EThreadingModeTemp::SingleThread' in rig
assert b'NP->GetFixedTickState().PendingFrame==NativeFrame' in src and b'NP->GetFixedTickState().PendingFrame==NativeFrame' in post
# Scope proof: literal preserved original expression plus branch selector.
# Enumerate projected roster predicate only (not simulated native runtime);
# old and new identical whenever branch selector false. The exact copied
# CP38 branch may additionally deny malformed flagged standalone contexts.
ordinary=0;selected=0;strict=0;newly=0
for stand,listen,flag,j1,j3,persist,n in itertools.product((False,True),(False,True),(False,True),(False,True),(False,True),(False,True),range(11)):
 if stand and listen or j3 and not j1:continue
 old_allowed=not (persist or ((not listen or n!=2) if j3 else (not stand or n!=1))) if j1 else 2<=n<=8
 for all_extra in (False,True):
  choose=stand and flag
  new_allowed=(not j1 and not persist and n==1 and all_extra) if choose else old_allowed
  if not choose:
   assert new_allowed==old_allowed;ordinary+=1
  else:
   selected+=1
   if new_allowed and not old_allowed:
    assert stand and flag and not j1 and not j3 and not persist and n==1 and all_extra;newly+=1
   if not new_allowed and old_allowed:strict+=1
# Exact apply/reverse in isolated one-file scratch. Never write Stage.
pre=r/'Preimage'/path;dst=r/'Postimage'/path;check=r/'ApplyCheck'/path
for f,data in ((pre,src),(dst,post),(check,src)):
 f.parent.mkdir(parents=True,exist_ok=False);f.write_bytes(data)
patch=''.join(difflib.unified_diff(src.decode('utf-8').splitlines(keepends=True),post.decode('utf-8').splitlines(keepends=True),'a/'+path,'b/'+path,n=3)).encode()
pf=r/'CP43-restore-CP38-rig-sp-admission.patch';pf.write_bytes(patch)
assert patch.count(b'--- a/')==patch.count(b'+++ b/')==1
git=shutil.which('git');assert git
cwd=r/'ApplyCheck'
for args in (['--check'],[],['--reverse','--check']):
 subprocess.run([git,'-c','core.autocrlf=false','apply',*args,str(pf)],cwd=cwd,check=True,timeout=10)
assert check.read_bytes()==post
subprocess.run([git,'-c','core.autocrlf=false','apply','--reverse',str(pf)],cwd=cwd,check=True,timeout=10)
assert check.read_bytes()==src and stagepins()==inputs and (old/path).read_bytes()==prior
lines=patch.decode().splitlines();added=sum(x.startswith('+') and not x.startswith('+++') for x in lines);removed=sum(x.startswith('-') and not x.startswith('---') for x in lines)
assert removed==1 and added<=33,(added,removed)
proofout=dict(status='EXACT_CP38_OPTIN_REPIN_PASS_OFFLINE',parentCP43='7a6fdda0b58511872c0d04db413a5ff8235ed228',parentCandidateManifestSHA256='fd8a0132179920d3688b898a26a273d87a443e59ffe216f79bf317fd83b412f6',cp44Evidence='14aceb7ddf0265d573e30456c10f68d2e644539b',cp38Source=pin(prior),cp38Gate=pin(block),patch=pin(patch),files={path:dict(preimage=pin(src),postimage=pin(post))},counts=dict(added=added,removed=removed,stageVerifiedBeforeAfter=111,filesChanged=1,otherFilesUnchanged=110,unchangedOutsideSelector=ordinary,selectedBranchCases=selected,newlyAllowedProjectedCases=newly,flaggedInvalidStricterCases=strict),checks=dict(exactCP38Block=True,byteExactProjection=True,originalMPExpressionByteExact=True,resetGuardBeforeBranch=True,allCP38GuardTokens=True,applyCheck=True,apply=True,reverseCheck=True,reverse=True,originalStageUnchanged=True,cp38StageUnchanged=True),unchangedRuntime32=inputs[runtimePath],unchangedRigPrepareUE=inputs[rigPath],guardScope=dict(selector='NM_Standalone && PWGv3RigPrepare02',unchanged='Every non-standalone or no-flag path uses exact original CP43 roster condition; all preceding and following guards unchanged.',selected='CP38 exact fail-closed one-member check; malformed flagged standalone may be more restrictive than CP43. No relaxation in MP.',resim='Existing NP/Resolve and witness quiet solver gates unmodified. No new claim of runtime proof.',test='Projected boolean truth table only; no compile or execution of native C++.'),build='NOT_RUN',runtime='NOT_RUN')
(r/'proof.json').write_bytes((json.dumps(proofout,indent=2)+'\n').encode())
print(json.dumps(proofout,indent=2));print('proofSHA',sha((r/'proof.json').read_bytes()))
