from pathlib import Path as P
import hashlib,json,difflib,subprocess
r=P(r'D:\PWGT\RIG-CP60-SP-BOUNDARY-01')
cp59=P(r'D:\PWGT\RIG-CP59-OUTPUT-01')
cp58=P(r'D:\PWGT\RIG-CP58-UE-OWNER-02')
rel='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020D32/Runtime32.inl'
def sha(b):return hashlib.sha256(b).hexdigest()
def pin(b):return dict(sha256=sha(b),gitBlob=hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest(),bytes=len(b))
def inv(root):return {f.relative_to(root).as_posix():pin(f.read_bytes()) for f in root.rglob('*') if f.is_file()}
parents=[]
for cp,h in [(cp59,'e4923beabf08980563c141d2c161e9e31dd5cbb370e850252de433c875c5592d'),(cp58,'5184eadfbc2574ab47a119f1957964a5b6c64258498b21f01548ec816a40a650')]:
 proof=(cp/'proof.json').read_bytes();assert sha(proof)==h
 old=json.loads(proof)['inputs'];assert inv(cp/'Stage')==old
 parents.append((cp,old))
assert len(parents[0][1])==115 and len(parents[1][1])==114
def rep(s,a,b):
 assert s.count(a)==1,a[:200]
 return s.replace(a,b,1)
probe='''    // CP60: one real SP boundary observation, never a confirmation,
    // PT fence, owner permit, new step or output writer. The existing
    // quiet-solver guard controls all actual PT reads in Prepare.
    void ProbeDesignedSPBoundary60(const APWGv3SandboxGameState& GS,int32 NativeFrame,FPawn32& V,APawn& Pawn){
        const auto Tick=Session->tick(),Rev=Session->rev();
        const auto Confirmed=Session->confirmedTick(),WorldConfirmed=Solver->confirmedFrame();
        const auto Hash=Session->hash();
        auto* M=Pawn.FindComponentByClass<UMoverComponent>();
        auto* C=Pawn.FindComponentByClass<UCapsuleComponent>();
        auto* Liaison=Pawn.FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>();
        auto* Scene=Pawn.GetWorld()->GetPhysicsScene();auto* S=Scene?Scene->GetSolver():nullptr;
        // Never consult a PT handle outside the original safe condition.
        const bool bGT=IsInGameThread();
        const int32 ThreadMode=S?int32(S->GetThreadingMode()):-1;
        const bool bSingle=S&&S->GetThreadingMode()==Chaos::EThreadingModeTemp::SingleThread;
        const int32 Frozen=S&&bGT?int32(S->IsGameThreadFrozen()):-1;
        const int32 Shutting=S&&bGT?int32(S->IsShuttingDown()):-1;
        const bool bInspectTasks=S&&bGT&&bSingle&&Frozen==0&&Shutting==0;
        const int32 TasksComplete=bInspectTasks?int32(S->IsPendingTasksComplete()):-1;
        const int32 TasksPending=bInspectTasks?int32(S->AreAnyTasksPending()):-1;
        const int32 Resim=bInspectTasks&&TasksComplete==1&&TasksPending==0?
            int32(static_cast<const Chaos::FPhysicsSolverBase&>(*S).IsResimming()):-1;
        const bool QuietBefore=S&&PWGv3RigPrepare02::WitnessQuietSolver27(*S);
        const int32 ChaosBefore=QuietBefore?S->GetCurrentFrame():INDEX_NONE;
        const auto Prepared=PWGv3RigPrepare02::Prepare(Pawn,*Solver,V.Key,uint64_t(V.PlayerId),uint64_t(V.PawnEpoch),
            V.HX,V.HZ,Tick,Rev,NativeFrame);
        const bool QuietAfter=S&&PWGv3RigPrepare02::WitnessQuietSolver27(*S);
        const int32 ChaosAfter=QuietAfter?S->GetCurrentFrame():INDEX_NONE;
        int32 PT=0,SameFramePT=0;const TCHAR* FirstPTGap=TEXT("NONE");
        for(const auto& J:Prepared.Joints){
            if(J.Soft27.bPT){++PT;if(QuietAfter&&J.Soft27.ChaosFrame==ChaosAfter)++SameFramePT;}
            else if(FCString::Strcmp(FirstPTGap,TEXT("NONE"))==0)FirstPTGap=*J.Soft27.Gap;
        }
        // Pending NP simulation state is NOT proof of FinalizeFrame.
        // Read actual Mover cache separately; log its own last native frame.
        FMoverSyncState Pending;
        const bool bPending=Liaison&&Liaison->ReadPendingSyncState(Pending);
        const auto* PendingSeed=bPending?Pending.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>():nullptr;
        const auto* CachedSeed=M?M->GetSyncState().SyncStateCollection.FindDataByType<FPWGv3D32SyncState>():nullptr;
        const auto* PendingPose=bPending?Pending.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>():nullptr;
        const auto* CachedPose=M?M->GetSyncState().SyncStateCollection.FindDataByType<FMoverDefaultSyncState>():nullptr;
        const bool bSameSync=M&&bPending&&M->GetSyncState().HasSameContents(Pending);
        const int32 PendingNative=Liaison?Liaison->GetCurrentSimFrame():INDEX_NONE;
        const int32 CachedNative=M?M->GetLastTimeStep().ServerFrame:INDEX_NONE;
        const int32 CachedResim=M?int32(M->GetLastTimeStep().bIsResimulating):-1;
        const auto Actual=Solver->pose(V.Key);
        const auto MatchSeed=[&](const FPWGv3D32SyncState* Seed){
            return Seed&&Seed->Valid()&&Seed->bAuthorityBundle&&uint64_t(Seed->Epoch)==Epoch&&
                uint64_t(Seed->OwnId)==V.Key.id&&uint64_t(Seed->Frame)==Tick&&
                uint64_t(Seed->Revision)==Rev&&Seed->NativeOrigin==Clock->origin();
        };
        const auto MatchPose=[&](const FMoverDefaultSyncState* Pose){
            return C&&M&&Pose&&Pose->GetLocation_WorldSpace().Equals(Vector32(Actual.p),.1)&&
                Pose->GetLocation_WorldSpace().Equals(C->GetComponentLocation(),.1)&&
                Pose->GetVelocity_WorldSpace().Equals(Vector32(Actual.v),.1)&&
                Pose->GetVelocity_WorldSpace().Equals(M->GetVelocity(),.1);
        };
        FDesignedSPLease58 Receipt;
        const TCHAR* BindGap=BindDesignedLease58(GS,NativeFrame,Prepared,Receipt);
        const bool bUnchanged=Session->tick()==Tick&&Session->rev()==Rev&&Session->hash()==Hash&&
            Session->confirmedTick()==Confirmed&&Solver->confirmedFrame()==WorldConfirmed;
        const bool bPT=QuietBefore&&QuietAfter&&ChaosBefore>=0&&ChaosBefore==ChaosAfter&&
            Prepared.Joints.Num()==22&&PT==22&&SameFramePT==22;
        const bool bOutput=Receipt.bNativeReceipt&&MatchSeed(PendingSeed)&&MatchSeed(CachedSeed)&&
            MatchPose(PendingPose)&&MatchPose(CachedPose)&&bSameSync&&CachedResim==0&&
            int64_t(V.LastNativeFrame)+1==NativeFrame&&V.CommittedFrame==int32(Tick)&&
            int64_t(NativeFrame)==Clock->nextNative();
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP60_PT native=%d app=%llu gt=%d threading=%d single=%d frozen=%d shutting=%d tasks_complete=%d tasks_pending=%d resim=%d quiet_before=%d quiet_after=%d chaos_before=%d chaos_after=%d pt=%d/22 same_frame=%d first_gap=%s"),
            NativeFrame,(unsigned long long)Tick,int32(bGT),ThreadMode,int32(bSingle),Frozen,Shutting,TasksComplete,TasksPending,Resim,
            int32(QuietBefore),int32(QuietAfter),ChaosBefore,ChaosAfter,PT,SameFramePT,FirstPTGap);
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP60_BOUNDARY native=%d app=%llu rev=%llu session_confirmed=%llu world_confirmed=%llu pending_native=%d cached_native=%d cached_resim=%d previous_writer=%d committed_app=%d pending_seed_app=%d cached_seed_app=%d pending_seed_match=%d cached_seed_match=%d pending_pose_match=%d cached_pose_match=%d same_sync=%d native_receipt=%d bind_gap=%s pt_ready=%d output_candidate=%d current_confirmed=%d unchanged=%d admission=0 owner_changed=0"),
            NativeFrame,(unsigned long long)Tick,(unsigned long long)Rev,(unsigned long long)Confirmed,(unsigned long long)WorldConfirmed,
            PendingNative,CachedNative,CachedResim,V.LastNativeFrame,V.CommittedFrame,PendingSeed?PendingSeed->Frame:-1,CachedSeed?CachedSeed->Frame:-1,
            int32(MatchSeed(PendingSeed)),int32(MatchSeed(CachedSeed)),int32(MatchPose(PendingPose)),int32(MatchPose(CachedPose)),int32(bSameSync),
            int32(Receipt.bNativeReceipt),BindGap,int32(bPT),int32(bOutput),int32(Confirmed==Tick&&WorldConfirmed==Tick),int32(bUnchanged));
    }
'''
def transform(s):
 a='    // Part B opt-in is consumed once, not repeated each tick. The old\n'
 s=rep(s,a,probe+a)
 a='''        bDesignedSP58Attempted=true;
        auto& V=Pawns[0];auto* Pawn=V.Pawn.Get();
        if(!Pawn)return true;
        const auto Prepared=PWGv3RigPrepare02::Prepare'''
 b='''        bDesignedSP58Attempted=true;
        auto& V=Pawns[0];auto* Pawn=V.Pawn.Get();
        if(!Pawn)return true;
        if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPBoundary60"))){
            ProbeDesignedSPBoundary60(GS,NativeFrame,V,*Pawn);
            return true; // diagnostic only; never construct or enter the owner
        }
        const auto Prepared=PWGv3RigPrepare02::Prepare'''
 s=rep(s,a,b)
 a='        if(!bRigPrepare02Attempted&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigPrepare02"))&&'
 b='''        if(!(FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigSPBoundary60"))&&DesignedSP58Requested(GS))&&
           !bRigPrepare02Attempted&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigPrepare02"))&&'''
 s=rep(s,a,b)
 return s
old59=(cp59/'Stage'/rel).read_bytes();new59=transform(old59.decode()).encode()
patch=r/'CP59-SP60-boundary-witness.patch'
assert not patch.exists()
patch.write_bytes(('diff --git a/'+rel+' b/'+rel+'\n'+''.join(difflib.unified_diff(old59.decode().splitlines(True),new59.decode().splitlines(True),fromfile='a/'+rel,tofile='b/'+rel,n=3))).encode())
rows=[]
for cp,old in parents:
 data=(cp/'Stage'/rel).read_bytes();after=transform(data.decode()).encode()
 target=r/('ApplyCheck59' if cp==cp59 else 'ApplyCheck58')/rel;target.parent.mkdir(parents=True,exist_ok=False);target.write_bytes(data)
 def apply(*args):
  z=subprocess.run(['git','-c','core.autocrlf=false','apply',*args,str(patch)],cwd=target.parents[len(P(rel).parts)-1],capture_output=True,timeout=10)
  assert z.returncode==0,(args,z.stderr.decode(errors='replace'))
 apply('--check');apply();assert target.read_bytes()==after
 apply('--reverse','--check');apply('--reverse');assert target.read_bytes()==data
 apply();assert target.read_bytes()==after and inv(cp/'Stage')==old
 rows.append(dict(parent=str(cp),pre=pin(data),post=pin(after),sourceFiles=len(old),parentUnchanged=True,applyReversePass=True))
proof=dict(parent='12c110b759b73d72bd01d35631ae3543554a4cde',patch=pin(patch.read_bytes()),file=rel,parents=rows,status='BOUNDARY_WITNESS_SOURCE_READY_ONLY',actualUEBuild=False,actualPTWitness=False,confirmedWatermarkChanged=False,slotReserved=False)
(r/'proof.json').write_bytes((json.dumps(proof,indent=2)+'\n').encode())
print(json.dumps(proof,indent=2));print('PROOF_SHA',sha((r/'proof.json').read_bytes()))
