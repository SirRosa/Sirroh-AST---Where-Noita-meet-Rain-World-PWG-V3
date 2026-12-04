from pathlib import Path as P
import hashlib,json,difflib,subprocess,shutil
r=P(r'D:\PWGT\RIG-CP59-OUTPUT-01')
cp=P(r'D:\PWGT\RIG-CP58-UE-OWNER-02');base=cp/'Stage'
prefix='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/'
p3=prefix+'GP020P3/';d32=prefix+'GP020D32/'
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def pin(b):return dict(sha256=hashlib.sha256(b).hexdigest(),gitBlob=hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest(),bytes=len(b))
def inv(root):return {f.relative_to(root).as_posix():pin(f.read_bytes()) for f in root.rglob('*') if f.is_file()}
assert sha(cp/'proof.json')=='5184eadfbc2574ab47a119f1957964a5b6c64258498b21f01548ec816a40a650'
old=json.loads((cp/'proof.json').read_text(encoding='utf-8'))['inputs'];assert len(old)==114 and inv(base)==old
def rep(s,a,b):
 assert s.count(a)==1,a[:180];return s.replace(a,b,1)
changes={}
rel=p3+'RigDesignedOwner32.h';s=(base/rel).read_bytes().decode()
s=rep(s,'    const std::array<Key,23>& bodies()const{return links;}','''    const std::array<Key,23>& bodies()const{return links;}
    // Read the actual aggregate COM and linear momentum of the occupied
    // rig. The upright UE capsule is a noncolliding presentation carrier,
    // not a second solver or an invented upright physical limb pose.
    std::optional<Pose> outputPose()const{
        if(!occupied||!stable())return {};
        Receipt R;Vec C{};
        if(!massState(R,C))return {};
        auto V=R.momentum*(1/R.mass);
        Pose P{{float(C.x*100),float(C.z*100)},{float(V.x*100),float(V.z*100)},0,0};
        if(!finite(P.p)||!finite(P.v))return {};
        return P;
    }''')
changes[rel]=s.encode()
changes[p3+'RigDesignedOutputFrames32.h']=(r/'RigDesignedOutputFrames32.h').read_bytes()
rel=d32+'Runtime32.inl';s=(base/rel).read_bytes().decode()
s=rep(s,'#include "Physics2D/GP020P3/RigPrepareUE.h"','#include "Physics2D/GP020P3/RigPrepareUE.h"\n#include "Physics2D/GP020P3/RigDesignedOutputFrames32.h"')
a='    // These lifetimes precede Clock/Session/World destruction. There is no\n    // active lease installation in CP58: the existing writer still owns\n    // capsule output. Do not introduce a fixture or second solver.'
code='''    // Concrete native SP fence. The common NP model owns the one physics
    // tick; the original PlanarMode owns the one root/sync write. No manual
    // writes to NP ring history. A failed later native receipt is terminal.
    struct FDesignedOutput59 final : FDesignedSPLease58::FOutputFence {
        d32::Coordinator& Clock;
        d32::p3::DesignedOutputFrames Frames;
        FName Mode=NAME_None;
        bool bOriginalCollision=false;
        FVector Position=FVector::ZeroVector,Velocity=FVector::ZeroVector;
        FQuat Rotation=FQuat::Identity;
        TOptional<FMoverSyncState> Written;
        explicit FDesignedOutput59(d32::Coordinator& C):Clock(C){}
        bool Held()const noexcept{return Frames.held();}
        bool Quiet(const FDesignedSPLease58& L)const noexcept{
            if(!L.ExactObjects())return false;
            auto* Scene=L.Pawn->GetWorld()->GetPhysicsScene();auto* S=Scene?Scene->GetSolver():nullptr;
            return S&&PWGv3RigPrepare02::WitnessQuietSolver27(*S)&&
                !L.Mover->OnPostMovement.IsBound()&&L.Mover->GetMovementModeName()==Mode;
        }
        bool CanTransfer(const FDesignedSPLease58& L,const d32::p3::Stamp& Stamp,bool bToRig)const noexcept override{
            if(!Quiet(L)||Stamp.tick!=Clock.tick()||Clock.nextNative()<0||
               L.Controller->IsMoveInputIgnored())return false;
            if(bToRig)return Frames.phase==d32::p3::DesignedOutputFrames::Phase::Idle&&
                bOriginalCollision&&L.Pawn->GetActorEnableCollision()&&L.Mover->GetSimBlackboard_Mutable()&&
                !L.Mover->PersistentSyncStateDataTypes.ContainsByPredicate([](const FMoverDataPersistence& E){
                    return E.RequiredType==FPWGv3D32SyncState::StaticStruct();});
            return Owns(L)&&Frames.canAdvance(Clock.nextNative())&&Frames.request;
        }
        bool Transfer(const FDesignedSPLease58& L,const d32::p3::Stamp& Stamp,bool bToRig)noexcept override{
            if(!CanTransfer(L,Stamp,bToRig))return false;
            if(!bToRig){
                // Box2D capsule is staged but root/sync has not been
                // published yet. Hold UE collision and input until ACK.
                return Frames.startRecovery(Clock.nextNative());
            }
            // No simulation step between this and CP57 publication. Only
            // the actual original pawn's prior collision is disabled.
            // Reentrant writer sees the held phase, not normal drive.
            if(!Frames.begin(Clock.nextNative()))return false;
            L.Pawn->SetActorEnableCollision(false);
            if(!L.ExactObjects()||L.Pawn->GetActorEnableCollision()){
                if(L.Pawn.IsValid())L.Pawn->SetActorEnableCollision(bOriginalCollision);
                Frames={};
                if(!L.ExactObjects()||L.Pawn->GetActorEnableCollision()!=bOriginalCollision)
                    FPlatformMisc::RequestExitWithStatus(false,43,TEXT("GP020_RIG_OUTPUT_ROLLBACK"));
                return false;
            }
            return true;
        }
        bool Owns(const FDesignedSPLease58& L)const noexcept override{
            return Held()&&Quiet(L)&&!L.Pawn->GetActorEnableCollision();
        }
        bool Match(const FDesignedSPLease58& L,const FMoverSyncState& S)const{
            if(!Written.IsSet()||!L.ExactObjects()||!S.HasSameContents(Written.GetValue()))return false;
            const auto* P=S.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
            return P&&S.MovementMode==Mode&&P->GetLocation_WorldSpace().Equals(Position,.1)&&
                P->GetVelocity_WorldSpace().Equals(Velocity,.1)&&P->GetOrientation_WorldSpace().Equals(Rotation.Rotator(),.1)&&
                P->GetAngularVelocityDegrees_WorldSpace().IsNearlyZero(.1)&&P->MoveDirectionIntent.IsNearlyZero(.01)&&
                L.Capsule->GetComponentLocation().Equals(Position,.1)&&L.Capsule->GetComponentRotation().Equals(Rotation.Rotator(),.1)&&
                L.Capsule->ComponentVelocity.Equals(Velocity,.1);
        }
        bool Observe(const FDesignedSPLease58& L,int32 NativeFrame){
            if(!Owns(L)||!Frames.canObserve(NativeFrame))return false;
            FMoverSyncState Pending;
            if(int64(L.Liaison->GetCurrentSimFrame())<int64(NativeFrame)-1||L.Liaison->GetCurrentSimFrame()>NativeFrame||
               !L.Liaison->ReadPendingSyncState(Pending)||!Match(L,Pending))return false;
            return Frames.observe(NativeFrame,true);
        }
        bool Release(const FDesignedSPLease58& L,int32 NativeFrame){
            if(!Owns(L)||L.bOwned||Frames.phase!=d32::p3::DesignedOutputFrames::Phase::Recovery||
               Frames.observed!=Frames.frame||int64(NativeFrame)!=Frames.frame+1)return false;
            // Keep the output fence closed while restoring collision. The
            // normal GenerateMove/Resolve path resumes only after readback.
            L.Pawn->SetActorEnableCollision(bOriginalCollision);
            if(!L.ExactObjects()||L.Pawn->GetActorEnableCollision()!=bOriginalCollision||
               L.Controller->IsMoveInputIgnored()){
                if(L.Pawn.IsValid())L.Pawn->SetActorEnableCollision(false);
                return false;
            }
            return Frames.release(NativeFrame);
        }
    };
    // These lifetimes precede Clock/Session/World destruction.
    std::unique_ptr<FDesignedOutput59> DesignedOutput59;
'''
s=rep(s,a,code)
# Make flag explicit: CP58 read-only remains independent, only CP59 binds a writer.
s=rep(s,'        return FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDesignedSP58"))&&',
'''        return FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDesignedSP58"))&&''')
# Keep previous binder unchanged including PT; output lease installed only after actual receipt.
s=rep(s,'        const bool bGranted=L->prepare(Prepared.Capsule.stamp,V.Key,true);',
'''        auto Writer=std::make_unique<FDesignedOutput59>(*Clock);
        if(L->bNativeReceipt&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDesignedSP59"))){
            Writer->Mode=L->Mover->GetMovementModeName();Writer->bOriginalCollision=L->Pawn->GetActorEnableCollision();
            L->Output=Writer.get();
            L->Gap=TEXT("DESIGNED_UE_OUTPUT_BOUND");
        }
        const bool bGranted=L->prepare(Prepared.Capsule.stamp,V.Key,true);''')
s=rep(s,'            DesignedLease58=std::move(L);return true;',
'''            // The unacquired writer dies here; never retain its pointer.
            L->Output=nullptr;DesignedLease58=std::move(L);return true;''')
s=rep(s,'        if(R.committed){DesignedLease58=std::move(L);DesignedTerrain58=std::move(Provider);DesignedOwner58=std::move(Candidate);}',
'''        if(R.committed){
            DesignedOutput59=std::move(Writer);DesignedLease58=std::move(L);
            DesignedTerrain58=std::move(Provider);DesignedOwner58=std::move(Candidate);
        }''')
# Active and recovery dispatch. At recovery, advance the existing capsule clock
# once with neutral input, still holding native collision and ordinary writer.
a=s.index('    // Separate dispatch before AdmitReadyPlayers and the ordinary mode/')
z=s.index('    // Called by the independent authority-only NP model',a)
s=s[:a]+'''    bool DesignedOutputHeld59(const UMoverComponent& M)const{
        return DesignedOutput59&&DesignedOutput59->Held()&&DesignedLease58&&
            DesignedLease58->Mover.Get()==&M&&M.GetWorld()->GetNetMode()==NM_Standalone;
    }
    bool StepDesignedSP58(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        using Phase=d32::p3::DesignedOutputFrames::Phase;
        if(!DesignedSP58Requested(GS)||!DesignedOwner58||!DesignedLease58||!DesignedOutput59||
           !DesignedOutput59->Owns(*DesignedLease58)||!Clock->healthy()||int64_t(NativeFrame)!=Clock->nextNative())return false;
        auto& W=*DesignedOutput59;auto& L=*DesignedLease58;
        const bool bFirst=W.Frames.issued<0;
        if(!bFirst){
            if(!W.Observe(L,NativeFrame))return false;
            if(W.Frames.phase==Phase::Recovery){
                if(DesignedOwner58->active()||!W.Release(L,NativeFrame))return false;
                UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP59_RECOVERY_ACK native=%d app_frame=%llu collision_restored=1 input_released=1"),
                    NativeFrame,(unsigned long long)Session->tick());
                return false; // caller re-enters ordinary branch in this same frame
            }
        }
        if(!DesignedOwner58->active()||!L.OwnsActive())return false;
        std::vector<d32::Event> Events;
        if(!bFirst&&W.Frames.request){
            const auto R=DesignedOwner58->recover(DesignedOwner58->current(),true,Events);
            UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP59_RECOVERY native=%d committed=%d restored=%d fatal=%d gap=%s"),
                NativeFrame,int32(R.committed),int32(R.restored),int32(R.fatal),UTF8_TO_TCHAR(R.gap));
            if(R.fatal)return false;
            if(R.committed){
                // Real recovered capsule, still no native Mover input.
                // Consume the same current NP frame with one neutral
                // coordinator step before publishing its actual result.
                if(W.Frames.phase!=Phase::Recovery||W.Frames.frame!=NativeFrame||DesignedOwner58->active()||
                   !Clock->advance(NativeFrame,Events))return false;
                auto& V=Pawns[0];V.LastApplied={V.Key,0,0,false};V.Input=V.LastApplied;
                V.LastUsedNativeFrame=NativeFrame;V.bMissing=true;V.LastCommandFrame=0;
                return true;
            }
        }
        if(bFirst){if(W.Frames.frame!=NativeFrame)return false;}
        else if(!W.Frames.nextRig(NativeFrame))return false;
        return DesignedOwner58->advance(DesignedOwner58->current(),NativeFrame,true,Events);
    }
    // Actual native writer, called from the original installed PlanarMode.
    // No original GenerateMove, no capsule Resolve, no alternative solver.
    bool PublishDesignedOutput59(UMoverComponent& M,const FSimulationTickParams& Params,FMoverTickEndData& Out,
                                 double MinGroundNormal,bool bWalking,FName WalkMode,FName AirMode){
        using Phase=d32::p3::DesignedOutputFrames::Phase;
        if(!DesignedOutputHeld59(M)||!DesignedOutput59->Owns(*DesignedLease58)||
           !Clock->healthy()||Params.TimeStep.bIsResimulating||Params.TimeStep.StepMs!=16.)return false;
        auto& W=*DesignedOutput59;auto& L=*DesignedLease58;
        const int32 F=Params.TimeStep.ServerFrame;
        if(!W.Frames.canWrite(F)||int64_t(F)+1!=Clock->nextNative()||Pawns.Num()!=1||
           Params.MovingComps.UpdatedComponent.Get()!=L.Capsule.Get()||
           Params.StartState.SyncState.MovementMode!=W.Mode)return false;
        const auto* Start=Params.StartState.SyncState.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        if(!Start||!Start->GetLocation_WorldSpace().Equals(L.Capsule->GetComponentLocation(),.1)||
           !Start->GetOrientation_WorldSpace().Equals(L.Capsule->GetComponentRotation(),.1)||
           !L.Capsule->GetUpVector().Equals(FVector::UpVector,.001))return false;
        if(W.Written.IsSet()&&!W.Match(L,Params.StartState.SyncState))return false;
        const bool bRecovery=W.Frames.phase==Phase::Recovery;
        std::optional<d32::Pose> Pose;
        if(bRecovery){
            if(DesignedOwner58->active()||L.bOwned||Session->members().size()!=1||
               Session->members().front()!=L.Key||!Solver->bindingValid(L.Key)||
               !b2Body_IsEnabled(Solver->nativeBody(L.Key)))return false;
            Pose=Solver->pose(L.Key);
        }else Pose=DesignedOwner58->outputPose();
        if(!Pose||!d32::finite(Pose->p)||!d32::finite(Pose->v)||Pose->angle!=0||Pose->omega!=0)return false;
        A::FResolvedTick R;R.Start=A::ToPlane(Start->GetLocation_WorldSpace());R.Move.valid=true;
        R.Move.center={Pose->p.x,Pose->p.z};R.Move.velocity={Pose->v.x,Pose->v.z};R.Move.displacement=R.Move.center-R.Start;
        R.TargetRotation=Start->GetOrientation_WorldSpace().Quaternion();R.AngularVelocity=FVector::ZeroVector;
        R.Revision=int32(Session->rev());R.Substeps=4;R.bReady=true;
        // Rig root is its measured aggregate COM carrier. While occupied
        // there is deliberately no capsule support claim or mode transition.
        // On recovery, use actual recovered capsule support.
        if(bRecovery){const auto G=Solver->ground(L.Key);
            if(G.support.id&&G.nz>=MinGroundNormal){R.Move.ground.hit=true;R.Move.ground.key={G.support.id,uint32_t(Session->rev())};
                R.Move.ground.normal={G.nx,G.nz};R.Move.ground.point={G.point.x,G.point.z};R.Move.ground.bodyVelocity={G.pointVelocity.x,G.pointVelocity.z};}
        }
        auto& V=Pawns[0];
        FPWGv3D32SyncState Seed;
        if(bRecovery&&!MakeSeed(V,Seed))return false; // real capsule only, never fake rig seed
        // Preserve the actual start sync/aux, then exactly one native root write.
        Out.SyncState=Params.StartState.SyncState;Out.AuxState=Params.StartState.AuxState;
        if(!A::Commit(M,Params,Out,R,bWalking,WalkMode,AirMode))return false;
        auto& Collection=Out.SyncState.SyncStateCollection;
        Collection.FindOrAddMutableDataByType<FMoverDefaultSyncState>().MoveDirectionIntent=FVector::ZeroVector;
        if(bRecovery)Collection.FindOrAddMutableDataByType<FPWGv3D32SyncState>()=Seed;
        else{
            const bool Had=Collection.FindDataByType<FPWGv3D32SyncState>()!=nullptr;
            const bool Removed=Collection.RemoveDataByType(FPWGv3D32SyncState::StaticStruct());
            if((Had&&!Removed)||Collection.FindDataByType<FPWGv3D32SyncState>())return false;
        }
        // Keep the actual installed synchronous mode until ACK. Its normal
        // ground/air transitions resume after the fence releases.
        Out.MovementEndState.NextModeName=W.Mode;Out.MovementEndState.RemainingMs=0;
        Out.SyncState.MovementMode=W.Mode;
        W.Position=Vector32(Pose->p);W.Velocity=Vector32(Pose->v);W.Rotation=R.TargetRotation;
        W.Written=Out.SyncState;
        if(!W.Match(L,Out.SyncState))return false;
        const auto* Cmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FCharacterDefaultInputs>();
        if(!W.Frames.wrote(F,!bRecovery&&Cmd&&Cmd->bIsJumpJustPressed))return false;
        V.LastNativeFrame=F;V.CommittedFrame=int32(Session->tick());V.CommittedPosition=W.Position;
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP59_OUTPUT native=%d app_frame=%llu recovery=%d x=%.6f z=%.6f vx=%.6f vz=%.6f input_held=1 writes=1"),
            F,(unsigned long long)Session->tick(),int32(bRecovery),W.Position.X,W.Position.Z,W.Velocity.X,W.Velocity.Z);
        return true;
    }
'''+s[z:]
# Return from active branch unless recovery ACK has released; then normal
# existing branch advances exactly once, no extra clock step on ACK.
s=rep(s,'        if(DesignedOwner58&&DesignedOwner58->active())return StepDesignedSP58(GS,NativeFrame);\n        using Phase=',
'''        if(DesignedOutput59&&DesignedOutput59->Held()){
            const bool Ok=StepDesignedSP58(GS,NativeFrame);
            if(DesignedOutput59->Held())return Ok;
            if(Ok)return false; // a release ACK cannot have stepped the clock
        }
        using Phase=''')
s=rep(s,'        if(DesignedOwner58&&DesignedOwner58->active())return false;\n        auto* Pn=',
'''        if(DesignedOutput59&&DesignedOutput59->Held())return false;
        auto* Pn=''')
# Avoid changing unrelated reset. Refuse reset while held.
# Publish actual rig root in pawn observational row, not disabled capsule.
s=rep(s,'for(auto& V:Pawns){FPWGv3DynamicSample S;Fill(V.Key,S);S.bPawn=true;',
'''for(auto& V:Pawns){FPWGv3DynamicSample S;Fill(V.Key,S);
            if(DesignedOwner58&&DesignedOwner58->active()){
                const auto P=DesignedOwner58->outputPose();if(!P)throw std::runtime_error("designed output pose");
                S.Position=Vector32(P->p);S.Velocity=Vector32(P->v);S.Angle=P->angle;S.AngularVelocity=P->omega;
            }
            S.bPawn=true;''')
changes[rel]=s.encode()
rel=prefix+'PWGv3DynamicPlayground.h';s=(base/rel).read_bytes().decode()
s=rep(s,'    bool ResolveD32(UMoverComponent& M,','''    // SP-only designed native output; true means ordinary writer must not run.
    bool IsDesignedRigOutputHeld(UMoverComponent& M)const;
    bool PublishDesignedRigOutput(UMoverComponent& M,const FSimulationTickParams& Params,FMoverTickEndData& Out,
                                  double MinGroundNormal,bool bWalking,FName WalkMode,FName AirMode);
    bool ResolveD32(UMoverComponent& M,''')
changes[rel]=s.encode()
rel=prefix+'PWGv3DynamicPlayground.cpp';s=(base/rel).read_bytes().decode()
s=rep(s,'bool APWGv3DynamicPlayground::ResolveD32(','''bool APWGv3DynamicPlayground::IsDesignedRigOutputHeld(UMoverComponent& M)const{
#if PWGV3_WITH_BOX2D32
    return bActive&&Physics&&HasAuthority()&&GetNetMode()==NM_Standalone&&Physics->DesignedOutputHeld59(M);
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::PublishDesignedRigOutput(UMoverComponent& M,const FSimulationTickParams& Params,FMoverTickEndData& Out,
    double MinGroundNormal,bool bWalking,FName WalkMode,FName AirMode){
#if PWGV3_WITH_BOX2D32
    if(!IsInGameThread()||!IsDesignedRigOutputHeld(M))return false;
    try{return Physics->PublishDesignedOutput59(M,Params,Out,MinGroundNormal,bWalking,WalkMode,AirMode);}
    catch(...){return false;}
#else
    return false;
#endif
}
bool APWGv3DynamicPlayground::ResolveD32(''')
changes[rel]=s.encode()
rel=prefix+'PWGv3PlanarMode.cpp';s=(base/rel).read_bytes().decode()
s=rep(s,'''    if(!Original)return;
#if PWGV3_WITH_BOX2D32
    if(auto* M=GetMoverComponent())D32ResetProbe''','''    if(!Original)return;
#if PWGV3_WITH_BOX2D32
    if(auto* M=GetMoverComponent();M&&M->GetWorld()->GetNetMode()==NM_Standalone)
        if(auto* W=APWGv3DynamicPlayground::Find(M->GetWorld());W&&W->IsDesignedRigOutputHeld(*M)){
            Out=FProposedMove{};return; // suppress only this acquired old drive
        }
    if(auto* M=GetMoverComponent())D32ResetProbe''')
s=rep(s,'''    if(!Settings){Deny(TEXT("missing_native_settings"));return;}
    const auto* Backend=SelectBackend();''','''    if(!Settings){Deny(TEXT("missing_native_settings"));return;}
#if PWGV3_WITH_BOX2D32
    if(M->GetWorld()->GetNetMode()==NM_Standalone)
        if(auto* W=APWGv3DynamicPlayground::Find(M->GetWorld());W&&W->IsDesignedRigOutputHeld(*M)){
            if(!W->PublishDesignedRigOutput(*M,Params,Out,Settings->MaxWalkSlopeCosine,bWalking,
                   Settings->GroundMovementModeName,Settings->AirMovementModeName))Deny(TEXT("designed_rig_native_output_failed"));
            return; // never fall through to ordinary Resolve/A::Commit
        }
#endif
    const auto* Backend=SelectBackend();''')
changes[rel]=s.encode()
def diff(path,pre,after):
 return 'diff --git a/'+path+' b/'+path+'\n'+('new file mode 100644\n' if pre is None else '')+''.join(difflib.unified_diff([] if pre is None else pre.decode().splitlines(True),after.decode().splitlines(True),fromfile='/dev/null' if pre is None else 'a/'+path,tofile='b/'+path,n=3))
patch=r/'CP58-SP59-output.patch';patch.write_bytes(''.join(diff(k,(base/k).read_bytes() if k in old else None,v) for k,v in changes.items()).encode())
stage=r/'Stage';assert not stage.exists()
shutil.copytree(base,stage)
def apply(*args):
 z=subprocess.run(['git','-c','core.autocrlf=false','apply',*args,str(patch)],cwd=stage,capture_output=True,timeout=10)
 assert z.returncode==0,(args,z.stderr.decode(errors='replace'))
apply('--check');apply()
new=inv(stage);assert len(new)==115 and {k for k in old if old[k]!=new[k]}==set(changes)-{p3+'RigDesignedOutputFrames32.h'}
assert all(new[k]==pin(v) for k,v in changes.items())
apply('--reverse','--check');apply('--reverse');assert inv(stage)==old
apply();assert inv(stage)==new and inv(base)==old
# Protected CP58 terrain/old mapper/PT/legacy transaction and prior part A
# untouched; no edits to World/Session/Coordinator or MP/auth.
for n in ('GP020P3/RigDesignedTerrain32.h','GP020P3/RigPrepareUE.h','GP020P3/RigBoundary32.h','GP020D32/World32.h','GP020D32/Session32.h','GP020D32/Coordinator32.h'):
 assert old[prefix+n]==new[prefix+n]
proof=dict(parent='50b8e410667a7de0bb128f58f61e8d4ecd3c5adb',patch=pin(patch.read_bytes()),changes={k:dict(pre=old.get(k),post=new[k]) for k in changes},inputs=new,baseInputs=old,stage=str(stage),stageFiles=len(new),stageBytes=sum(x['bytes'] for x in new.values()),applyReversePass=True,PTAndTerrainUnchanged=True,UEStarted=False,slotReserved=False,UEBuildVerified=False)
(r/'proof.json').write_bytes((json.dumps(proof,indent=2)+'\n').encode())
print('PATCH',json.dumps(proof['patch']),'PROOF',sha(r/'proof.json'),'STAGE',len(new),proof['stageBytes'])
print('CHANGES',json.dumps(proof['changes']))
