"""CP111: reconstruct exact R07, then add opt-in observation only.
No input injection, action binding, authority/solver/clock or pose change.
Run in a disposable CI checkout; never in the live project.
"""
from pathlib import Path
import hashlib,json,subprocess,sys
D=Path("Docs/Stages/GP-020/Tasks/GP-020-D")
T=Path("Tools/GP-020/D")
P=Path("Plugins/AST_PWGv3/Source/AST_PWGv3")
MANIFEST=D/"J3-D9-CP105-InitialFieldPackRepairManifest.json"
FLAG='FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace"))'

def blob(b):
    return hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()

def once(s,old,new):
    if s.count(old)!=1:
        raise ValueError("nonunique exact R07 anchor: "+old[:100])
    return s.replace(old,new,1)

def insertion(anchor,extra):
    return (anchor,anchor+extra)

controller=[
('''bool APWGv3SandboxController::InputKey(const FInputKeyEventArgs& Params)
{''','''bool APWGv3SandboxController::InputKey(const FInputKeyEventArgs& Params)
{
    const bool bH03Trace=IsLocalController()&&GetNetMode()==NM_Client&&APWGv3DynamicPlayground::J3Requested()&&
        Params.Key==EKeys::SpaceBar&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace"));
    auto H03Key=[&](const TCHAR* Gate){
        if(!bH03Trace)return;
        const auto* PS=GetPlayerState<APWGv3SandboxPlayerState>();
        UE_LOG(LogPWGv3Sandbox,Display,TEXT("H03J_KEY player=%d generation=%d engine=%llu event=%d gate=%s"),
            PS?PS->GetPlayerId():-1,PS?PS->PawnEpoch:-1,(unsigned long long)GFrameCounter,int32(Params.Event),Gate);
    };
    H03Key(TEXT("received"));'''),
('''        if(!J1||!J1->J1Interactive())return true; // no native interaction while presentation is unobserved''','''        if(!J1||!J1->J1Interactive()){H03Key(TEXT("not_interactive"));return true;} // no native interaction while presentation is unobserved'''),
('''        return true;
    }
    return Super::InputKey(Params);
}
void APWGv3SandboxController::C2RespawnProbe()''','''        H03Key(TEXT("panel"));
        return true;
    }
    H03Key(TEXT("forwarded"));
    return Super::InputKey(Params);
}
void APWGv3SandboxController::PostProcessInput(const float DeltaTime,const bool bGamePaused)
{
    Super::PostProcessInput(DeltaTime,bGamePaused);
    if(!IsLocalController()||GetNetMode()!=NM_Client||!APWGv3DynamicPlayground::J3Requested()||
       !FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace")))return;
    const auto* PS=GetPlayerState<APWGv3SandboxPlayerState>();
    const auto* P=GetPawn();
    const auto* EP=Cast<UEnhancedPlayerInput>(PlayerInput);
    const auto* Sub=GetLocalPlayer()?GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>():nullptr;
    const auto* IA=FindObject<UInputAction>(nullptr,TEXT("/Game/Input/IA_Jump.IA_Jump"));
    const auto* Inst=EP&&IA?EP->FindActionInstanceData(IA):nullptr;
    const auto* Prop=P?FindFProperty<FBoolProperty>(P->GetClass(),FName(TEXT("Jump_JustPressed"))):nullptr;
    UE_LOG(LogPWGv3Sandbox,Display,TEXT("H03J_ACTION player=%d generation=%d engine=%llu space=%d mapping=%d instance=%d event=%d value=%.6f bp_edge=%d paused=%d"),
        PS?PS->GetPlayerId():-1,PS?PS->PawnEpoch:-1,(unsigned long long)GFrameCounter,
        int32(IsInputKeyDown(EKeys::SpaceBar)),Sub&&IA?int32(Sub->QueryKeysMappedToAction(IA).Contains(EKeys::SpaceBar)):-1,
        int32(Inst!=nullptr),Inst?int32(Inst->GetTriggerEvent()):-1,Inst?Inst->GetValue().GetMagnitude():0.,
        Prop?int32(Prop->GetPropertyValue_InContainer(P)):-1,int32(bGamePaused));
}
void APWGv3SandboxController::C2RespawnProbe()''')
]
header=[insertion("    virtual bool InputKey(const FInputKeyEventArgs& Params) override;",
                  "\n    virtual void PostProcessInput(const float DeltaTime,const bool bGamePaused) override;")]
runtime=[
insertion('''        const auto Status=Clock->submit(int64_t(F)+1,In);''','''
        if(bJ3&&bAttached&&!Slot->bLocal&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace"))){
            const auto* Cmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FCharacterDefaultInputs>();
            UE_LOG(LogGP020C,Display,TEXT("H03J_AUTH player=%d generation=%d epoch=%llu capsule=%llu common=%llu native=%d target_native=%d resim=%d cmd=%d edge=%d held=%d intent_z=%.6f support=%llu jump=%.6f accepted=%d duplicate=%d"),
                Slot->PlayerId,Slot->PawnEpoch,(unsigned long long)Epoch,(unsigned long long)Slot->Key.id,(unsigned long long)Session->tick(),F,F+1,int32(Params.TimeStep.bIsResimulating),int32(Cmd!=nullptr),
                Cmd?int32(Cmd->bIsJumpJustPressed):-1,Cmd?int32(Cmd->bIsJumpPressed):-1,Intent.Z,(unsigned long long)G.support.id,Jump,
                int32(Status==d32::SubmitResult::Accepted),int32(Status==d32::SubmitResult::Duplicate));
        }'''),
insertion('''            if(!It->missing)V.LastCommandFrame=Next;''','''
            if(bJ3&&bAttached&&!V.bLocal&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace"))){
                bool Held=false,Applied=false;const bool Found=Solver->jumpObservation(V.Key,Held,Applied);
                const auto Pose=Solver->pose(V.Key);
                UE_LOG(LogGP020C,Display,TEXT("H03J_USED player=%d generation=%d epoch=%llu capsule=%llu common=%llu native=%d source_native=%lld missing=%d jump=%.6f witness=%d held=%d applied=%d z=%.6f vz=%.6f"),
                    V.PlayerId,V.PawnEpoch,(unsigned long long)Epoch,(unsigned long long)V.Key.id,(unsigned long long)Next,NativeFrame,(long long)It->nativeFrame,int32(It->missing),It->input.jump,
                    int32(Found),int32(Held),int32(Applied),Pose.p.z,Pose.v.z);
            }'''),
('''        Seed.PendingTarget=Seed.bPendingActive?float(Intent.X):0;Seed.PendingJump=G.support.id&&Intent.Z>50?float(Intent.Z):0;
        return Seed.Valid()?Result::Solved:Result::Rejected;''','''        Seed.PendingTarget=Seed.bPendingActive?float(Intent.X):0;Seed.PendingJump=G.support.id&&Intent.Z>50?float(Intent.Z):0;
        if(AttachedFixture&&FParse::Param(FCommandLine::Get(),TEXT("PWGv3H03JumpTrace"))){
            const auto* Cmd=Params.StartState.InputCmd.InputCollection.FindDataByType<FCharacterDefaultInputs>();
            const auto* Pn=Cast<APawn>(M.GetOwner());const auto* PS=Pn?Pn->GetPlayerState<APWGv3SandboxPlayerState>():nullptr;
            UE_LOG(LogGP020C,Display,TEXT("H03J_CLIENT player=%d generation=%d epoch=%d capsule=%llu common=%d native=%d engine=%llu resim=%d cmd=%d edge=%d held=%d intent_z=%.6f support=%llu prior_jump=%.6f next_jump=%.6f z=%.6f vz=%.6f"),
                PS?PS->GetPlayerId():-1,PS?PS->PawnEpoch:-1,Prior.Epoch,(unsigned long long)Own.id,Seed.Frame,Params.TimeStep.ServerFrame,(unsigned long long)GFrameCounter,int32(Params.TimeStep.bIsResimulating),
                int32(Cmd!=nullptr),Cmd?int32(Cmd->bIsJumpJustPressed):-1,Cmd?int32(Cmd->bIsJumpPressed):-1,Intent.Z,(unsigned long long)G.support.id,Prior.PendingJump,Seed.PendingJump,Pose.p.z,Pose.v.z);
        }
        return Seed.Valid()?Result::Solved:Result::Rejected;''')
]
world=[insertion('''    bool seedJumpHeld(Key k,bool held){auto* i=intentFor(k);if(poisoned||frame!=0||!i)return false;i->jumpHeld=held;return true;}''','''
    // Read-only witness of the existing per-pawn jump state after a world step.
    bool jumpObservation(Key k,bool& held,bool& applied)const{
        for(const auto& i:intents)if(i.pawn==k){held=i.jumpHeld;applied=i.jumpThisFrame;return true;}
        held=false;applied=false;return false;
    }''')]
PATCHES={
    P/"Private/PWGv3SandboxGameMode.cpp":controller,
    P/"Public/PWGv3SandboxGameMode.h":header,
    P/"Private/Physics2D/GP020D32/Runtime32.inl":runtime,
    P/"Private/Physics2D/GP020D32/World32.h":world
}
def patch(s,edits):
    for old,new in edits:s=once(s,old,new)
    return s
def unpatch(s,edits):
    for old,new in reversed(edits):s=once(s,new,old)
    return s
def main():
    if blob(MANIFEST.read_bytes())!="7a5af847762faad77d2b5ac12fb2bda79322c840":
        raise SystemExit("R07 manifest pin mismatch")
    subprocess.check_call([sys.executable,str(T/"J3InitialFieldPackRepair/manifest.py"),*sys.argv[1:]])
    rows=json.loads(MANIFEST.read_text(encoding="utf-8"))["files"]
    if len(rows)!=83 or len({r["path"] for r in rows})!=83:raise SystemExit("R07 row count")
    for row in rows:
        p=Path(row["path"])
        if blob(p.read_bytes())!=row["blob"]:raise SystemExit("R07 pin mismatch "+str(p))
    for p,edits in PATCHES.items():
        before=p.read_bytes()
        new=patch(before.decode("utf-8"),edits)
        if unpatch(new,edits).encode("utf-8")!=before:raise SystemExit("nonreversible "+str(p))
        p.write_bytes(new.encode("utf-8"))
    changed=set()
    for row in rows:
        p=Path(row["path"])
        sha=blob(p.read_bytes())
        if sha!=row["blob"]:changed.add(p)
        print("CP111_ROW "+json.dumps({**row,"r07Blob":row["blob"],"blob":sha},sort_keys=True,separators=(",",":")))
    if changed!=set(PATCHES):raise SystemExit("unexpected native delta")
    print("CP111_MANIFEST_READY files=83 delta=4 unchanged_vs_R07=79")
if __name__=="__main__":main()
