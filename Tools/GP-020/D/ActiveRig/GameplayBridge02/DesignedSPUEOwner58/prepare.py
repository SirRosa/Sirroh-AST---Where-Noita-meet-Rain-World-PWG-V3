from pathlib import Path as P
import hashlib,json,difflib,subprocess,shutil
r=P(r'D:\PWGT\RIG-CP58-UE-OWNER-02')
cp=P(r'D:\PWGT\RIG-CP57-OWNERSHIP-01');base=cp/'Stage'
prefix='Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/'
p3=prefix+'GP020P3/';d32=prefix+'GP020D32/'
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def pin(b):return dict(sha256=hashlib.sha256(b).hexdigest(),gitBlob=hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest(),bytes=len(b))
def inv(root):return {f.relative_to(root).as_posix():pin(f.read_bytes()) for f in root.rglob('*') if f.is_file()}
assert sha(cp/'proof.json')=='8b1c3e02fa9d6a96ecbf7a88db44533e3f61b593b0a9cef87cef583f01177df6'
old=json.loads((cp/'proof.json').read_text(encoding='utf-8'))['inputs'];assert len(old)==113 and inv(base)==old
def rep(s,a,b):
 assert s.count(a)==1,a;return s.replace(a,b,1)
changes={}
rel=p3+'RigDesignedOwner32.h';s=(base/rel).read_bytes().decode()
s=rep(s,'#include "RigPolicy32.h"','#include "RigPolicy32.h"\n#include "RigDesignedTerrain32.h"')
s=rep(s,'    b2Filter originalFilter{},rigFilter{};','    b2Filter originalFilter{},rigFilter{};\n    DesignedTerrainRoute contactRoute{};')
a=s.index('    // Find a representable exact terrain-only pair graph;')
z=s.index('    struct Geometry',a)
s=s[:a]+'''    // Actual captured keys and native shapes, never an assumed terrain bit.
    std::optional<DesignedTerrainRoute> contactGraph(const RigD32PolicySnapshot& source)const{
        for(auto k:terrainKeys)if(!terrain.owns(w,k))return {};
        return designTerrainRoute(source,terrainKeys);
    }
    bool routeReadback(const DesignedTerrainRoute& route,bool after)const{
        for(const auto& row:route.rows){
            const auto* rec=w.find(row.key);
            if(!rec||!b2Shape_IsValid(rec->shape)||!w.bindingValid(row.key)||
               !eq(b2Shape_GetFilter(rec->shape),after?row.after:row.before))return false;
        }
        return true;
    }
    bool applyRoute(const DesignedTerrainRoute& route,bool after){
        if(!routeReadback(route,!after))return false;
        for(const auto& row:route.rows)if(!eq(row.before,row.after)){
            if(!isTerrain(row.key))return false;
            const auto* rec=w.find(row.key);
            b2Shape_SetFilter(rec->shape,after?row.after:row.before);
        }
        return routeReadback(route,after);
    }
'''+s[z:]
s=rep(s,'        for(auto k:joints)if(!w.bindingValid(k))return false;\n        return true;','        for(auto k:joints)if(!w.bindingValid(k))return false;\n        return routeReadback(contactRoute,true);')
s=rep(s,'        b2Filter filter{};if(!contactGraph(*observed,filter))return fail("DESIGNED_CONTACT_GRAPH_UNREPRESENTABLE");',
'''        auto route=contactGraph(*observed);if(!route)return fail("DESIGNED_CONTACT_GRAPH_UNREPRESENTABLE");
        const b2Filter filter=route->rig;''')
s=rep(s,'            if(inject==45)return abort("INJECT_CAPSULE");','''            if(inject==45)return abort("INJECT_CAPSULE");
            // Only changed verified terrain rows are touched. This belongs
            // to the same snapshot as the disabled capsule and new limbs.
            if(!applyRoute(*route,true)||inject==70)return abort("DESIGNED_TERRAIN_ROUTE_READBACK");''')
s=rep(s,'            links=newLinks;joints=newJoints;rigFilter=filter;supported=false;publish(*pub,true,events);',
'''            links=newLinks;joints=newJoints;rigFilter=filter;contactRoute=std::move(*route);supported=false;publish(*pub,true,events);''')
s=rep(s,'            if(!w.intents.empty()||b2Body_IsEnabled(id))return abort("DESIGNED_RECOVERY_OLD_OWNER");',
'''            if(!w.intents.empty()||b2Body_IsEnabled(id))return abort("DESIGNED_RECOVERY_OLD_OWNER");
            if(!applyRoute(contactRoute,false)||inject==47)return abort("DESIGNED_RECOVERY_TERRAIN_RESTORE");''')
s=rep(s,'            publish(*pub,false,events);links={};joints={};supported=false;',
'''            publish(*pub,false,events);links={};joints={};supported=false;contactRoute={};''')
changes[rel]=s.encode()
changes[p3+'RigDesignedTerrain32.h']=(r/'RigDesignedTerrain32.h').read_bytes()
# Store an explicit read-only native owner binder, not a fictional lease
# commit or disabled collision on an unproven native output path.
rel=d32+'Runtime32.inl';s=(base/rel).read_bytes().decode()
s=rep(s,'    bool bRigPrepare02Attempted=false;', '''    bool bRigPrepare02Attempted=false;
    // Part B only: never share part A's diagnostic flag or owner object.
    bool bDesignedSP58Attempted=false;
    struct FDesignedSPLease58 final : d32::p3::DesignedRigBoundary::Lease {
        TWeakObjectPtr<APawn> Pawn;
        TWeakObjectPtr<UMoverComponent> Mover;
        TWeakObjectPtr<UCapsuleComponent> Capsule;
        TWeakObjectPtr<UMoverNetworkPredictionLiaisonComponent> Liaison;
        TWeakObjectPtr<AController> Controller;
        TWeakObjectPtr<APlayerState> PlayerState;
        d32::p3::Stamp Stamp{};d32::Key Key{};
        // Read-only actual native receipt. It is not a release permit.
        const TCHAR* Gap=TEXT("DESIGNED_UE_CONTEXT");
        bool bNativeReceipt=false,bOwned=false;
        // An actual native writer owner must supply the synchronous output
        // fence. No implementation is installed in this checkpoint.
        struct FOutputFence {
            virtual ~FOutputFence()=default;
            virtual bool CanTransfer(const FDesignedSPLease58&,const d32::p3::Stamp&,bool)const noexcept=0;
            virtual bool Transfer(const FDesignedSPLease58&,const d32::p3::Stamp&,bool)noexcept=0;
            virtual bool Owns(const FDesignedSPLease58&)const noexcept=0;
        };
        FOutputFence* Output=nullptr;
        bool ExactObjects()const noexcept{
            auto* Pn=Pawn.Get();auto* M=Mover.Get();auto* C=Capsule.Get();auto* PC=Controller.Get();
            return IsInGameThread()&&Pn&&M&&C&&PC&&Liaison.IsValid()&&PlayerState.IsValid()&&
                Pn->GetNetMode()==NM_Standalone&&Pn->HasAuthority()&&Pn->IsLocallyControlled()&&
                Pn->GetController()==PC&&PC->GetPawn()==Pn&&Pn->GetPlayerState()==PlayerState.Get()&&
                M->GetOwner()==Pn&&M->GetUpdatedComponent()==C&&!M->IsBackendAsync()&&
                PWGv3PhysicsRuntime::IsInstalled(*M)&&!C->IsSimulatingPhysics();
        }
        bool OwnsActive()const noexcept{
            return bOwned&&Output&&ExactObjects()&&!Pawn->GetActorEnableCollision()&&Output->Owns(*this);
        }
        bool prepare(const d32::p3::Stamp& Expected,d32::Key K,bool bToRig)const noexcept override{
            if(K!=Key||!bNativeReceipt||!Output||!ExactObjects()||bToRig==bOwned)return false;
            if(bToRig){if(Expected!=Stamp||!Pawn->GetActorEnableCollision())return false;}
            else if(Expected.epoch!=Stamp.epoch||Expected.player!=Stamp.player||
                    Expected.pawnGeneration!=Stamp.pawnGeneration||Expected.sequence!=Stamp.sequence+1||
                    !OwnsActive())return false;
            return Output->CanTransfer(*this,Expected,bToRig);
        }
        bool commit(const d32::p3::Stamp& Expected,d32::Key K,bool bToRig)noexcept override{
            // A false Transfer must leave the previous native owner intact.
            if(!prepare(Expected,K,bToRig)||!Output->Transfer(*this,Expected,bToRig))return false;
            bOwned=bToRig;return true;
        }
    };
    // These lifetimes precede Clock/Session/World destruction. There is no
    // active lease installation in CP58: the existing writer still owns
    // capsule output. Do not introduce a fixture or second solver.
    struct FDesignedSPTerrain58 final : d32::p3::TerrainClearance {
        std::vector<d32::Key> Keys;
        explicit FDesignedSPTerrain58(const std::vector<d32::Key>& K):Keys(K){}
        bool owns(const d32::World& W,d32::Key K)const override{
            const auto I=std::find(Keys.begin(),Keys.end(),K);
            const auto Fixture=P::SandboxFixture();
            if(I==Keys.end()||Keys.size()!=Fixture.size()||std::count(Keys.begin(),Keys.end(),K)!=1)return false;
            const auto Id=W.nativeBody(K);b2ShapeId Shape=b2_nullShapeId;
            if(!W.bindingValid(K)||!b2Body_IsValid(Id)||b2Body_GetType(Id)!=b2_staticBody||
               !b2Body_IsEnabled(Id)||b2Body_GetShapes(Id,&Shape,1)!=1||!b2Shape_IsValid(Shape)||
               b2Shape_IsSensor(Shape)||b2Shape_GetType(Shape)!=b2_segmentShape)return false;
            const auto Seg=b2Shape_GetSegment(Shape);
            const auto A=b2Body_GetWorldPoint(Id,Seg.point1),B=b2Body_GetWorldPoint(Id,Seg.point2);
            const auto& S=Fixture[size_t(I-Keys.begin())];
            return A.x==float(S.a.x)*.01f&&A.y==float(S.a.z)*.01f&&
                   B.x==float(S.b.x)*.01f&&B.y==float(S.b.z)*.01f;
        }
        bool clearAabb(const d32::World& W,const d32::p3::Stamp& S,d32::XZ C,d32::XZ H)const override{
            // Only the initial immutable flat runway, no inferred field.
            // CP57 separately tests every actual native shape and segment.
            if(S.tick!=W.tick()||S.revision!=W.rev()||!d32::finite(C)||!d32::finite(H)||
               H.x<=0||H.z<=0||C.x-H.x<=-1600||C.x+H.x>=200||C.z-H.z<-.5f||C.z+H.z>=350)return false;
            return !Keys.empty()&&std::all_of(Keys.begin(),Keys.end(),[&](auto K){return K.epoch==S.epoch&&owns(W,K);});
        }
    };
    std::unique_ptr<FDesignedSPLease58> DesignedLease58;
    std::unique_ptr<FDesignedSPTerrain58> DesignedTerrain58;
    std::unique_ptr<d32::p3::DesignedRigBoundary> DesignedOwner58;''')
anchor='    // Called by the independent authority-only NP model, before any Mover'
code='''    bool DesignedSP58Requested(const APWGv3SandboxGameState& GS)const{
        return FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDesignedSP58"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDesignedSPPlan01"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigPrepare02"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigHandLQuad49"))&&
            FParse::Param(FCommandLine::Get(),TEXT("PWGv3RigDisabledOwnerProbe25"))&&
            !FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace"))&&
            GS.GetNetMode()==NM_Standalone&&GS.HasAuthority()&&GS.PlayerArray.Num()==1&&
            !GS.bPersistenceEnabled&&!Joint&&!bJ3&&!bAttached&&!bNativeRequested&&
            PendingRetire.empty()&&Pawns.Num()==1&&Solver&&Session&&Clock;
    }
    // Real old-owner binding at the immediately preceding native output.
    // No collision or Mover state is modified on a refused lease.
    const TCHAR* BindDesignedLease58(const APWGv3SandboxGameState& GS,int32 NativeFrame,
                                     const PWGv3RigPrepare02::FPrepared& P,FDesignedSPLease58& L){
        auto& V=Pawns[0];auto* Pawn=V.Pawn.Get();
        auto* M=Pawn?Pawn->FindComponentByClass<UMoverComponent>():nullptr;
        auto* C=Pawn?Pawn->FindComponentByClass<UCapsuleComponent>():nullptr;
        auto* Liaison=Pawn?Pawn->FindComponentByClass<UMoverNetworkPredictionLiaisonComponent>():nullptr;
        auto* PC=V.Controller.Get();const auto* PS=Pawn?Pawn->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
        if(!IsInGameThread()||!DesignedSP58Requested(GS)||!Pawn||!V.bLocal||
           !Pawn->HasAuthority()||!Pawn->IsLocallyControlled()||!M||!C||!Liaison||!PC||!PS||
           Pawn->GetController()!=PC||PC->GetPawn()!=Pawn||PS!=V.PlayerState.Get()||
           PS->PawnEpoch!=V.PawnEpoch||!GS.PlayerArray.Contains(PS)||
           M->GetOwner()!=Pawn||M->GetUpdatedComponent()!=C||M->IsBackendAsync()||
           !PWGv3PhysicsRuntime::IsInstalled(*M)||M->OnPostMovement.IsBound()||
           C->IsSimulatingPhysics()||!Pawn->GetActorEnableCollision()||PC->IsMoveInputIgnored()||
           !Clock->topologyStable()||Session->members().size()!=1||Session->members().front()!=V.Key||
           !Solver->bindingValid(V.Key)||P.Capsule.capsule!=V.Key||P.NativeFrame!=NativeFrame||
           P.Capsule.stamp.tick!=Session->tick()||P.Capsule.stamp.revision!=Session->rev()||
           P.Capsule.stamp.player!=uint64_t(V.PlayerId)||P.Capsule.stamp.pawnGeneration!=uint64_t(V.PawnEpoch))
            return TEXT("DESIGNED_UE_ORIGINAL_OWNER_BINDING");
        const auto Mode=M->GetMovementModeName();
        if(Mode!=TEXT("Walking")&&Mode!=TEXT("Falling")&&Mode!=TEXT("Sliding"))return TEXT("DESIGNED_UE_NATIVE_MODE");
        if(P.Bodies.Num()!=23||P.Joints.Num()!=22)return TEXT("DESIGNED_UE_CAPTURE_ROSTER");
        auto* Scene=Pawn->GetWorld()->GetPhysicsScene();auto* ChaosSolver=Scene?Scene->GetSolver():nullptr;
        // Exact existing guard; no alternate PT accessor or wait.
        if(!ChaosSolver||!PWGv3RigPrepare02::WitnessQuietSolver27(*ChaosSolver))
            return TEXT("PT_NO_QUIESCENT_SINGLE_THREAD_BOUNDARY");
        const int32 ChaosFrame=ChaosSolver->GetCurrentFrame();
        for(const auto& J:P.Joints)if(!J.Soft27.bPT||J.Soft27.ChaosFrame!=ChaosFrame)return TEXT("DESIGNED_UE_PT_CAPTURE_NOT_CURRENT");
        for(const auto& B:P.Bodies)if(!B.bKinematic)return TEXT("DESIGNED_UE_OLD_CHAOS_NOT_KINEMATIC");
        FMoverSyncState Pending;
        if(!Liaison->ReadPendingSyncState(Pending)||V.CommittedFrame!=int32(Session->tick())||
           int64_t(V.LastNativeFrame)+1!=NativeFrame||int64_t(NativeFrame)!=Clock->nextNative())
            return TEXT("DESIGNED_UE_PREVIOUS_NATIVE_OUTPUT");
        const auto* Pose=Pending.SyncStateCollection.FindDataByType<FMoverDefaultSyncState>();
        const auto* Seed=Pending.SyncStateCollection.FindDataByType<FPWGv3D32SyncState>();
        const auto Actual=Solver->pose(V.Key);
        if(!Pose||!Seed||!Seed->Valid()||!Seed->bAuthorityBundle||
           uint64_t(Seed->Epoch)!=Epoch||uint64_t(Seed->OwnId)!=V.Key.id||
           uint64_t(Seed->Frame)!=Session->tick()||uint64_t(Seed->Revision)!=Session->rev()||
           Seed->NativeOrigin!=Clock->origin()||
           !Pose->GetLocation_WorldSpace().Equals(Vector32(Actual.p),.1)||
           !Pose->GetLocation_WorldSpace().Equals(C->GetComponentLocation(),.1)||
           !Pose->GetVelocity_WorldSpace().Equals(Vector32(Actual.v),.1)||
           !Pose->GetVelocity_WorldSpace().Equals(M->GetVelocity(),.1))
            return TEXT("DESIGNED_UE_PENDING_OUTPUT_MISMATCH");
        L.Pawn=Pawn;L.Mover=M;L.Capsule=C;L.Liaison=Liaison;L.Controller=PC;L.PlayerState=V.PlayerState;
        L.Stamp=P.Capsule.stamp;L.Key=V.Key;L.bNativeReceipt=true;
        return TEXT("DESIGNED_UE_RIG_OUTPUT_AND_RECOVERY_FENCE_UNBOUND");
    }
    // Part B opt-in is consumed once, not repeated each tick. The old
    // capsule remains fully operational on any read-only refusal.
    bool PrepareDesignedSP58(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        if(bDesignedSP58Attempted||!DesignedSP58Requested(GS)||!Session->tick())return true;
        bDesignedSP58Attempted=true;
        auto& V=Pawns[0];auto* Pawn=V.Pawn.Get();
        if(!Pawn)return true;
        const auto P=PWGv3RigPrepare02::Prepare(*Pawn,*Solver,V.Key,uint64_t(V.PlayerId),uint64_t(V.PawnEpoch),
            V.HX,V.HZ,Session->tick(),Session->rev(),NativeFrame);
        auto L=std::make_unique<FDesignedSPLease58>();
        L->Gap=BindDesignedLease58(GS,NativeFrame,P,*L);
        const auto Input=PWGv3RigPrepare02::BuildDesignedSPNativeInput01(P,*Solver);
        // Verify the exact source terrain keys against native readback.
        // This scope is the immutable nine-segment Sandbox, not J1/J3.
        auto Provider=std::make_unique<FDesignedSPTerrain58>(Terrain);
        bool bTerrain=Input.IsSet()&&!Terrain.empty();int32 TerrainCount=0;bool bRoute=false,bRecode=false;
        if(Input.IsSet()){
            for(auto K:Terrain){if(!Provider->owns(*Solver,K)){bTerrain=false;break;}++TerrainCount;}
            if(bTerrain){const auto Route=d32::p3::designTerrainRoute(Input.GetValue().Domain,Terrain);
                bRoute=bool(Route);bRecode=Route&&Route->recoded;}
        }
        const bool bGranted=L->prepare(P.Capsule.stamp,V.Key,true);
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP58_OWNER native_frame=%d app_frame=%llu native_receipt=%d input=%d terrain=%d/%d route=%d recode=%d lease=%d gap=%s owner_changed=0 admission=0"),
            NativeFrame,(unsigned long long)Session->tick(),int32(L->bNativeReceipt),int32(Input.IsSet()),TerrainCount,int32(Terrain.size()),
            int32(bRoute),int32(bRecode),int32(bGranted),L->Gap);
        // Do not install an owner when the native release/output lease is
        // missing. In particular don't confirm history or relabel an old
        // Mover output as a rig output just to pass CP57's entry gate.
        if(!bGranted||!bRoute||!Input.IsSet()){
            DesignedLease58=std::move(L);return true;
        }
        // Real CP57 entry wiring, guarded by the unbound native output
        // fence. No confirmation watermark is advanced by this bridge.
        auto Candidate=std::make_unique<d32::p3::DesignedRigBoundary>(*Clock,P.Capsule,*L,*Provider,Terrain);
        const auto& In=Input.GetValue();std::vector<d32::Event> Events;
        const auto R=Candidate->enter(P.Capsule.stamp,true,In.Domain,In.Capsule,In.Bodies,In.Joints,In.Shapes,Events);
        UE_LOG(LogGP020C,Display,TEXT("GP020_RIG_SP58_ENTRY committed=%d restored=%d fatal=%d gap=%s"),
            int32(R.committed),int32(R.restored),int32(R.fatal),UTF8_TO_TCHAR(R.gap));
        if(R.fatal)return false;
        if(R.committed){DesignedLease58=std::move(L);DesignedTerrain58=std::move(Provider);DesignedOwner58=std::move(Candidate);}
        return true;
    }
    // Separate dispatch before AdmitReadyPlayers and the ordinary mode/
    // input gate. Until the real output fence is installed, no live
    // DesignedOwner58 can be created or stepped.
    bool StepDesignedSP58(const APWGv3SandboxGameState& GS,int32 NativeFrame){
        if(!DesignedSP58Requested(GS)||!DesignedOwner58||!DesignedOwner58->active()||
           !DesignedLease58||!DesignedLease58->OwnsActive())return false;
        // The CP57 same-world step is the only allowed solver advance.
        std::vector<d32::Event> Events;
        return DesignedOwner58->advance(DesignedOwner58->current(),NativeFrame,true,Events);
    }
'''
# avoid local P shadowing namespace alias used by P::SandboxFixture.
code=code.replace('const auto P=PWGv3RigPrepare02::Prepare','const auto Prepared=PWGv3RigPrepare02::Prepare').replace('NativeFrame,P,*L','NativeFrame,Prepared,*L').replace('BuildDesignedSPNativeInput01(P,*Solver)','BuildDesignedSPNativeInput01(Prepared,*Solver)').replace('L->prepare(P.Capsule.stamp','L->prepare(Prepared.Capsule.stamp').replace('*Clock,P.Capsule,*L','*Clock,Prepared.Capsule,*L').replace('Candidate->enter(P.Capsule.stamp','Candidate->enter(Prepared.Capsule.stamp')
s=rep(s,anchor,code+anchor)
s=rep(s,'        if(FrozenResetSeeds.IsSet())return false;\n        using Phase=d32::terrain::j3::MembershipPhase;',
'''        if(FrozenResetSeeds.IsSet())return false;
        if(DesignedOwner58&&DesignedOwner58->active())return StepDesignedSP58(GS,NativeFrame);
        using Phase=d32::terrain::j3::MembershipPhase;''')
s=rep(s,'        // Separate opt-in RIG preparation only. No command, world step,','''        // Part B lease preflight has no state writes and cannot consume
        // the independent CP55 part A diagnostic attempt.
        if(!PrepareDesignedSP58(GS,NativeFrame))return false;
        if(DesignedOwner58&&DesignedOwner58->active())return StepDesignedSP58(GS,NativeFrame);
        // Separate opt-in RIG preparation only. No command, world step,''')
s=rep(s,'        if(FrozenResetSeeds.IsSet())return false;\n        auto* Pn=Cast<APawn>(M.GetOwner());','''        if(FrozenResetSeeds.IsSet())return false;
        // An occupied designed rig must never fall back to capsule input.
        if(DesignedOwner58&&DesignedOwner58->active())return false;
        auto* Pn=Cast<APawn>(M.GetOwner());''')
changes[rel]=s.encode()
def diff(path,pre,after):
 return 'diff --git a/'+path+' b/'+path+'\n'+('new file mode 100644\n' if pre is None else '')+''.join(difflib.unified_diff([] if pre is None else pre.decode().splitlines(True),after.decode().splitlines(True),fromfile='/dev/null' if pre is None else 'a/'+path,tofile='b/'+path,n=3))
patch=r/'CP57-SP58-owner-fence-terrain.patch';patch.write_bytes(''.join(diff(k,(base/k).read_bytes() if k in old else None,v) for k,v in changes.items()).encode())
stage=r/'Stage';assert not stage.exists()
shutil.copytree(base,stage)
def apply(*args):
 z=subprocess.run(['git','-c','core.autocrlf=false','apply',*args,str(patch)],cwd=stage,capture_output=True,timeout=10)
 assert z.returncode==0,(args,z.stderr.decode(errors='replace'))
apply('--check');apply()
new=inv(stage);assert len(new)==114 and {k for k in old if old[k]!=new[k]}==set(changes)-{p3+'RigDesignedTerrain32.h'}
assert all(new[k]==pin(v) for k,v in changes.items())
apply('--reverse','--check');apply('--reverse');assert inv(stage)==old
apply();assert inv(stage)==new and inv(base)==old
portable=r/'portable'
names=[d32+x for x in ('World32.h','Session32.h','Coordinator32.h')]+[p3+x for x in ('RigPlan32.h','RigPolicy32.h','RigBoundary32.h','ActiveRig32.h','RigDesignedPlanar32.h','RigDesignedOwner32.h','RigDesignedTerrain32.h')]
for n in names:
 f=portable/n[len(prefix):];f.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(stage/n,f);assert pin(f.read_bytes())==new[n]
proof=dict(parent='4b15f03c57596721da84a0cc362daf7d2d5a1972',patch=pin(patch.read_bytes()),changes={k:dict(pre=old.get(k),post=new[k]) for k in changes},inputs=new,baseInputs=old,portable=inv(portable),stage=str(stage),stageFiles=len(new),stageBytes=sum(x['bytes'] for x in new.values()),applyReversePass=True,partAAndCP57Unchanged=True,UEStarted=False,slotReserved=False,liveLeaseInstalled=False)
(r/'proof.json').write_bytes((json.dumps(proof,indent=2)+'\n').encode())
print('PATCH',json.dumps(proof['patch']),'PROOF',sha(r/'proof.json'),'STAGE',len(new),proof['stageBytes'])
print('CHANGES',json.dumps(proof['changes']))
