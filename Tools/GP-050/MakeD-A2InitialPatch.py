# Generate exact shared callsite proposal on MAIN CP04. No D:/PWG writes.
import base64, difflib, pathlib, subprocess, hashlib
root=pathlib.Path(__file__).resolve().parents[2]
base="8515389dec3533ac5657a9b92c1182b23358dc14"
prefix="Plugins/AST_PWGv3/Source/AST_PWGv3/"
patch=[]
scratch=root/"Tools/GP-050/D-A2-Generated/InitialBase"
def edit(name,changes):
    path=prefix+name
    old=subprocess.check_output(["git","-C",str(root),"show",base+":"+path]).decode("utf-8")
    s=old.replace("\r\n","\n")
    for a,b,n in changes:
        if s.count(a)!=n:raise RuntimeError(f"{name}: expected {n}, found {s.count(a)}: {a[:90]}")
        s=s.replace(a,b)
    # retain existing mixed line endings exactly
    lines=old.splitlines(keepends=True)
    norm=[x.replace("\r\n","\n") for x in lines]
    desired=s.splitlines(keepends=True);new=[]
    for tag,i,j,k,l in difflib.SequenceMatcher(None,norm,desired,autojunk=False).get_opcodes():
        if tag=="equal":new.extend(lines[i:j])
        else:
            eol="\r\n" if (i<len(lines) and lines[i].endswith("\r\n")) or (i==len(lines) and "\r\n" in old) else "\n"
            new.extend(x.replace("\n",eol) for x in desired[k:l])
    patch.extend(difflib.unified_diff(lines,new,"a/"+path,"b/"+path))
    f=scratch/path;f.parent.mkdir(parents=True,exist_ok=True);f.write_bytes(old.encode("utf-8"))
def one(a,b):return (a,b,1)
edit("AST_PWGv3.Build.cs",[one('"Json", "InputCore"','"Json", "Sockets", "InputCore"')])
edit("Public/PWGv3SandboxGameMode.h",[
one("UCLASS()\nclass AST_PWGV3_API APWGv3SandboxGameMode", "namespace PWGv3J3UE { class FDeveloperInitialLoginUE; }\nUCLASS()\nclass AST_PWGV3_API APWGv3SandboxGameMode"),
one("    bool IsGateOpen() const { return bGateOpen; }","    bool IsGateOpen() const { return bGateOpen; }\n    TSharedPtr<PWGv3J3UE::FDeveloperInitialLoginUE> GetDeveloperInitialLogin() const {return DeveloperInitialLogin;}"),
one("    TSharedPtr<FPWGv3D2Runtime> PersistenceRuntime;","    TSharedPtr<FPWGv3D2Runtime> PersistenceRuntime;\n    TSharedPtr<PWGv3J3UE::FDeveloperInitialLoginUE> DeveloperInitialLogin;")])
edit("Private/PWGv3SandboxGameMode.cpp",[
one('#include "Physics2D/PWGv3DynamicPlayground.h"','#include "Physics2D/PWGv3DynamicPlayground.h"\n#include "Physics2D/GP020Terrain/J3DeveloperInitialLoginUE.h"'),
one("void APWGv3SandboxGameMode::PreLogin(", """// Recognize even a malformed attempted Developer option; never fall back
// to the legacy fixed-pair admission when the requested profile is disabled.
static bool GP050DeveloperRequested(){
    return FParse::Param(FCommandLine::Get(),TEXT("PWGv3DeveloperAdmission"));
}
static bool GP050DeveloperAttempt(const FString& Options){
    return GP050DeveloperRequested()||Options.Contains(TEXT("PWGv3GrantId="),ESearchCase::IgnoreCase)||
        Options.Contains(TEXT("PWGv3M1Profile="),ESearchCase::IgnoreCase)||
        UGameplayStatics::HasOption(Options,TEXT("PWGv3GrantId"))||
        UGameplayStatics::HasOption(Options,TEXT("PWGv3M1Profile"));
}
void APWGv3SandboxGameMode::PreLogin("""),
one('    if (!bGateOpen) { ErrorMessage = TEXT("PWGv3_GATE_DENIED"); return; }','''    if (!bGateOpen) { ErrorMessage = TEXT("PWGv3_GATE_DENIED"); return; }
    if(GP050DeveloperAttempt(Options)){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
        const auto* GS=GetGameState<APWGv3SandboxGameState>();
        const auto* P=APWGv3DynamicPlayground::Find(GetWorld());
        if(GS&&GS->PlayerArray.Num()==1&&(!P||!P->IsActive())&&DeveloperInitialLogin&&DeveloperInitialLogin->Preflight(Options)){
            Super::PreLogin(Options,Address,UniqueId,ErrorMessage);return;
        }
#endif
        ErrorMessage=TEXT("PWGv3_DEVELOPER_ADMISSION_DENIED");return;
    }'''),
one("    if(bGateOpen&&APWGv3DynamicPlayground::J3Requested()&&!Cast<ULocalPlayer>(NewPlayer)){",'''    if(!Cast<ULocalPlayer>(NewPlayer)&&GP050DeveloperAttempt(Options)){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
        const auto* GS=GetGameState<APWGv3SandboxGameState>();
        const auto* P=APWGv3DynamicPlayground::Find(GetWorld());
        auto* Conn=Cast<UNetConnection>(NewPlayer);
        if(bGateOpen&&GS&&GS->PlayerArray.Num()==1&&(!P||!P->IsActive())&&
           Conn&&DeveloperInitialLogin&&DeveloperInitialLogin->TryReserve(*Conn,Options)){
            // Exactly one native reservation exists BEFORE Super::Login.
            auto* Result=Super::Login(NewPlayer,InRemoteRole,Portal,Options,UniqueId,ErrorMessage);
            auto* PC=Cast<APWGv3SandboxController>(Result);
            if(PC&&ErrorMessage.IsEmpty()&&DeveloperInitialLogin->RecordController(*Conn,*PC))return PC;
            DeveloperInitialLogin->Abort(*Conn);
            if(Result)Result->Destroy(); // engine controller only; no pawn was admitted
        }
#endif
        ErrorMessage=TEXT("PWGv3_DEVELOPER_ADMISSION_DENIED");return nullptr;
    }
    if(bGateOpen&&APWGv3DynamicPlayground::J3Requested()&&!Cast<ULocalPlayer>(NewPlayer)){'''),
one("    if (bGateOpen && DefaultPawnClass && LegacyActors(GetWorld()) == 0) Super::RestartPlayer(NewPlayer);",'''    if (bGateOpen && DefaultPawnClass && LegacyActors(GetWorld()) == 0){
        auto* PC=Cast<APWGv3SandboxController>(NewPlayer);
        if(GP050DeveloperRequested()&&(!PC||!PC->IsLocalController())){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
            if(PC&&DeveloperInitialLogin&&DeveloperInitialLogin->SpawnAllowed(*PC)){
                Super::RestartPlayer(NewPlayer);
                if(DeveloperInitialLogin->Attach(*PC))return;
                DeveloperInitialLogin->RejectController(*PC);
            }
#endif
            return;
        }
        Super::RestartPlayer(NewPlayer);
    }'''),
one("    APawn* Pawn = Super::SpawnDefaultPawnAtTransform_Implementation(NewPlayer, Transform);",'''    if(GP050DeveloperRequested()){
        const auto* PC=Cast<APWGv3SandboxController>(NewPlayer);
        if(!PC||!PC->IsLocalController()){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
            auto* Mutable=Cast<APWGv3SandboxController>(NewPlayer);
            if(!Mutable||Mutable->GetPawn()||!DeveloperInitialLogin||!DeveloperInitialLogin->SpawnAllowed(*Mutable))return nullptr;
#else
            return nullptr;
#endif
        }
    }
    APawn* Pawn = Super::SpawnDefaultPawnAtTransform_Implementation(NewPlayer, Transform);'''),
one("        if (PersistenceRuntime) PersistenceRuntime->Logout(Exiting);",'''#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
        if(Exiting&&DeveloperInitialLogin)DeveloperInitialLogin->Logout(*Exiting);
#endif
        if (PersistenceRuntime) PersistenceRuntime->Logout(Exiting);'''),
one("    Super::PostLogin(NewPlayer);",'''    if(GP050DeveloperRequested()&&(!NewPlayer||!NewPlayer->IsLocalController())){
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
        auto* PC=Cast<APWGv3SandboxController>(NewPlayer);
        if(!PC||!DeveloperInitialLogin||!DeveloperInitialLogin->SpawnAllowed(*PC)){
            if(PC&&DeveloperInitialLogin)DeveloperInitialLogin->RejectController(*PC);
            return;
        }
#else
        return;
#endif
    }
    Super::PostLogin(NewPlayer);'''),
one("    if (bGateOpen && PersistenceRuntime) PersistenceRuntime->Tick();",'''    if (bGateOpen && PersistenceRuntime) PersistenceRuntime->Tick();
#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    if(bGateOpen&&GP050DeveloperRequested()){
        if(!DeveloperInitialLogin)DeveloperInitialLogin=PWGv3J3UE::FDeveloperInitialLoginUE::Open(*this);
        if(DeveloperInitialLogin)DeveloperInitialLogin->Poll();
    }
#endif'''),
one("    if (PersistenceRuntime) { PersistenceRuntime->Shutdown(); PersistenceRuntime.Reset(); }",'''#if UE_BUILD_DEVELOPMENT && PWGV3_WITH_BOX2D32 && PLATFORM_WINDOWS
    if(DeveloperInitialLogin){DeveloperInitialLogin->Close();DeveloperInitialLogin.Reset();}
#endif
    if (PersistenceRuntime) { PersistenceRuntime->Shutdown(); PersistenceRuntime.Reset(); }''')])
edit("Private/Physics2D/PWGv3DynamicPlayground.cpp",[
one('#include "PWGv3SandboxGameMode.h"','#include "PWGv3SandboxGameMode.h"\n#include "Physics2D/GP020Terrain/J3DeveloperInitialLoginUE.h"'),
one("    const bool bJ1=J1Requested();\n    if(!GM||!GM->IsGateOpen()||!GS||!GS->bFixtureReady||GS->ReadyEpoch<0||GS->ReadyEpoch<=D32ClosedReadyEpoch)return false;",'''    const bool bJ1=J1Requested();
    if(!GM||!GM->IsGateOpen()||!GS||!GS->bFixtureReady||GS->ReadyEpoch<0||GS->ReadyEpoch<=D32ClosedReadyEpoch)return false;
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3DeveloperAdmission"))){
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        const auto Login=GM->GetDeveloperInitialLogin();
        if(!Login||!Login->PairReady())return false;
#else
        return false;
#endif
    }''')])
edit("Private/Physics2D/GP020D32/Runtime32.inl",[
one("    std::shared_ptr<PWGv3J3UE::FNativeRegistry> VerifiedAttachedRegistry;",'''    std::shared_ptr<PWGv3J3UE::FNativeRegistry> VerifiedAttachedRegistry;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
    TSharedPtr<PWGv3J3UE::FDeveloperInitialLoginUE> DeveloperLogin;
#endif'''),
one("        if(J3Members->phase()==Phase::HostOnly)return Pawns.Num()==1&&J3NativeMatches(Pawns[0]);",'''        if(J3Members->phase()==Phase::HostOnly){
            if(Pawns.Num()!=1||!J3NativeMatches(Pawns[0]))return false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
            if(DeveloperLogin){
                auto* PC=Cast<APWGv3SandboxController>(Pawns[0].Controller.Get());
                if(!PC||!DeveloperLogin->GameplayIdentity(*PC))return false;
            }
#endif
            return true;
        }'''),
one("        return B&&J3Peer&&J3Peer->Installed(B->bound->id.content.nextTx);",'''#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(DeveloperLogin){
            if(!DeveloperLogin->Published())return false;
            for(const auto& V:Pawns){
                auto* PC=Cast<APWGv3SandboxController>(V.Controller.Get());
                if(!PC||!DeveloperLogin->GameplayIdentity(*PC))return false;
            }
        }
#endif
        return B&&J3Peer&&J3Peer->Installed(B->bound->id.content.nextTx);'''),
one("                    if(!Product)return false;",'''                    if(!Product)return false;
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
                    if(DeveloperLogin&&!DeveloperLogin->MatchesProfile(*Product))return false;
#endif'''),
one("        if(Durable&&Durable->tx!=F5AckTx&&JointInteractive()){",'''#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(DeveloperLogin&&!DeveloperLogin->Published()&&Joint->interactive()&&
           J3Peer->Installed(Active->bound->id.content.nextTx)&&!DeveloperLogin->PublishInitial())return false;
#endif
        if(Durable&&Durable->tx!=F5AckTx&&JointInteractive()){'''),
one("        I.key.pawnGeneration=uint64(V->PawnEpoch);I.key.sequence=uint64(Q.Sequence);",'''        I.key.pawnGeneration=uint64(V->PawnEpoch);I.key.sequence=uint64(Q.Sequence);
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
        if(DeveloperLogin){
            const auto Native=DeveloperLogin->GameplayIdentity(Controller);
            if(!Native)return Reject(G::IntakeCode::WrongOwner);
            I.key.principal=Native->connection.principal.subject;
            I.key.connectionIncarnation=std::to_string(Native->connection.incarnation);
            I.key.pawnGeneration=Native->pawn;
        }
#endif'''),
one("            J3Members=std::make_unique<d32::terrain::j3::Membership>(roster[host],roster[1-host]);",'''            J3Members=std::make_unique<d32::terrain::j3::Membership>(roster[host],roster[1-host]);
#if UE_BUILD_DEVELOPMENT && PLATFORM_WINDOWS
            if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3DeveloperAdmission"))){
                auto* GM=Owner.GetWorld()->GetAuthGameMode<APWGv3SandboxGameMode>();
                DeveloperLogin=GM?GM->GetDeveloperInitialLogin():nullptr;
                if(!DeveloperLogin||!DeveloperLogin->AdoptInitial())return false;
            }
#endif''')])
data="".join(patch).encode("utf-8")
out=root/"Tools/GP-050/D-A2-Generated/Initial.patch"
out.write_bytes(data)
(root/"Tools/GP-050/D-A2-Initial.patch.b64").write_bytes(base64.encodebytes(data))
print("PATCH_SHA256",hashlib.sha256(data).hexdigest())
