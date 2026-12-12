# D active login integration candidate. Exact CP37 adapter preimage.
import pathlib,subprocess,difflib,base64,hashlib
root=pathlib.Path(__file__).resolve().parents[2]
base="ab606905d1c12bafa424f70d3e8220a7bbdfa3a2"
path="Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Physics2D/GP020Terrain/J3DeveloperInitialLoginUE.h"
old=subprocess.check_output(["git","-C",str(root),"show",base+":"+path]).decode("utf-8")
s=old.replace("\r\n","\n")
def edit(a,b):
    global s
    if s.count(a)!=1:raise RuntimeError(a)
    s=s.replace(a,b)
edit('#include "J3DeveloperLoginHandoff32.h"','#include "J3DeveloperLoginHandoff32.h"\n#include "J3ProductJoinPin32.h"')
edit('    bool bIgnoreOwned=false,bEverPublished=false,bAdopted=false,bClosed=false;', '''    bool bIgnoreOwned=false,bEverPublished=false,bAdopted=false,bClosed=false;
    // This is the existing Membership's exact pin, not a second reservation.
    std::optional<J3DevNative::ProductJoinPin> LivePin;
    bool bLiveRetiring=false,bLiveGrantConsumed=false;''')
edit('        if(!Pending||!Pending->exactChannel(Channel)||Pending->stage()==Dev::LoginStage::Cancelled||','''        if(LivePin)return false; // active-domain cancellation must visit existing owner first
        if(!Pending||!Pending->exactChannel(Channel)||Pending->stage()==Dev::LoginStage::Cancelled||''')
edit('        if(!Actual||!Conn||!Grants->AdmissionLive(Pending->ticket(),*Conn)||!Pending->published(Pending->reservation(),*Actual))return false;', '''        if(!Actual||!Conn||!Grants->AdmissionLive(Pending->ticket(),*Conn)||
           !Native.canPublishDeveloper(Pending->reservation(),*Actual)||
           !Pending->published(Pending->reservation(),*Actual)||
           !Native.publishDeveloper(Pending->reservation(),*Actual))return false;''')
edit('        return Context()&&Pending&&Conn&&!PC.IsLocalController()&&Pending->spawnAllowed',
     '        return Context()&&Pending&&Conn&&(!LivePin||Dev::Clock::now()<LivePin->deadline)&&!PC.IsLocalController()&&Pending->spawnAllowed')
edit('    bool Published()const noexcept{return bEverPublished&&!bClosed;}', '''    bool Published()const noexcept{return bEverPublished&&!bClosed;}
    // MAIN calls this only from its existing HostOnly owner, after actual
    // Membership::finish. A closed network row is not a retired principal.
    bool ConfirmPublishedRetirement(const J3DevNative::PeerConnection& Id,const FWeakNativeObject& Channel){
        if(!Pending||Pending->reservation()!=Id||!Pending->exactChannel(Channel)||
           Pending->stage()!=Dev::LoginStage::Published||
           !Native.confirmDeveloperRetired(Id,Channel))return false;
        Pending.reset();LivePin.reset();bLiveRetiring=false;bLiveGrantConsumed=false;return true;
    }
    const std::optional<J3DevNative::ProductJoinPin>& ActivePin()const noexcept{return LivePin;}
    const Handoff* ActiveHandoff()const noexcept{return Pending.get();}
    // ownerFree is freshly observed from JoinAdmission::productSlotFree,
    // never from player count alone. Existing host and epoch are pinned.
    bool PreflightLive(const FString& Options,bool ownerFree)const{
        if(!ownerFree||!Published()||!Context()||!HostMatches()||Pending||LivePin||bLiveRetiring)return false;
        auto S=ParseDeveloperOptions(Options);return S&&S->profile==Scope.profile;
    }
    template<class Reserve,class Cancel>
    bool TryReserveLive(UNetConnection& Conn,const FString& Options,bool ownerFree,Reserve&& reserve,Cancel&& cancel){
        if(!PreflightLive(Options,ownerFree))return false;
        auto B=Grants->TryBind(Conn,Options,Scope,[&](const J3DevNative::PeerPrincipal& P){
            return Native.developerLifecycle<Dev::Lifecycle>(P,ownerFree);
        });
        if(B.code!=Dev::BindCode::Fresh||!B.ticket)return false;
        auto Id=Grants->ReserveNative(Native,*B.ticket,Conn);
        if(!Id){Grants->Revoke(*B.ticket,B.ticket->channel);return false;}
        auto Pin=reserve(Native,*Id,B.ticket->channel); // actual existing Membership pre-Super::Login
        if(!Pin||Pin->connection!=*Id||!Pin->serial||!Pin->generation){
            if(Pin)cancel(*Pin);
            Native.close(*Id,B.ticket->channel);Grants->Revoke(*B.ticket,B.ticket->channel);return false;
        }
        try{
            Pending=std::make_unique<Handoff>(*B.ticket,*Id,Dev::LoginMode::LiveDomain,
                Pin->serial,Pin->generation,Dev::Clock::now());
        }catch(...){cancel(*Pin);Native.close(*Id,B.ticket->channel);Grants->Revoke(*B.ticket,B.ticket->channel);return false;}
        LivePin=*Pin;bLiveRetiring=false;bLiveGrantConsumed=false;
        UE_LOG(LogTemp,Display,TEXT("GP050_J2_LOGIN_RESERVED serial=%llu generation=%llu connection=%llu kind=%d"),
            (unsigned long long)Pin->serial,(unsigned long long)Pin->generation,(unsigned long long)Id->incarnation,int(B.ticket->kind));
        return true;
    }
    template<class Bind>
    bool AttachLive(APWGv3SandboxController& PC,Bind&& bind){
        if(!LivePin||bLiveRetiring||!SpawnAllowed(PC)||!bIgnoreOwned||!PC.IsMoveInputIgnored()||!PC.IsLookInputIgnored())return false;
        const auto Actual=ObserveNativePossession(PC);auto* Conn=PC.GetNetConnection();
        auto* Pawn=PC.GetPawn().Get();
        if(!Actual||!Conn||!Pawn||!Pawn->GetActorEnableCollision())return false;
        // Transfer the exact quarantine to MAIN's existing Attached-style
        // owner; only it restores collision at the common native boundary.
        Pawn->SetActorEnableCollision(false);
        const auto Proof=Native.attach(Pending->reservation(),*Actual);
        if(!Proof||!Pending->recordAttachment(Pending->reservation(),*Actual,*Proof,Dev::Clock::now())||
           !Grants->AdmissionLive(Pending->ticket(),*Conn)||
           !bind(*LivePin,Native,*Actual,*Proof)||
           !Pending->handToOwner(Pending->reservation(),*Actual))return false;
        return true; // grant still Bound, not consumed, no gameplay rights
    }
    bool LiveExact(const J3DevNative::ProductJoinPin& Pin,const J3DevNative::PeerPossession& Proof)const{
        if(!LivePin||*LivePin!=Pin||bLiveRetiring||!Pending||!Context()||!HostMatches()||
           Dev::Clock::now()>=Pin.deadline)return false;
        const auto Actual=RemoteActual();auto* Conn=Connection();
        return Actual&&Conn&&Pending->pendingActivation(Pin.connection,*Actual)&&
            Native.observe(Pin.connection,*Actual)==Proof&&
            Grants->LiveWithoutReload(Pending->ticket(),*Conn);
    }
    // MAIN first verifies B staged head, exact common roster/body/action/NP
    // output and calls its existing owner activation at this SAME boundary.
    // No RPC READY can invoke this directly. All fallible owner preparation
    // precedes the call; a false commit leaves input quarantined.
    template<class Commit>
    bool ConsumeLiveAtBarrier(const J3DevNative::ProductJoinPin& Pin,const J3DevNative::PeerPossession& Proof,Commit&& commitOwner){
        if(bLiveGrantConsumed||!LiveExact(Pin,Proof))return false;
        const auto Actual=RemoteActual();auto* Conn=Connection();
        if(!Actual||!Conn||!Native.canPublishDeveloper(Pin.connection,*Actual)||
           !Grants->AdmissionLive(Pending->ticket(),*Conn)||
           !Grants->Consume(Pending->ticket(),*Conn))return false;
        bLiveGrantConsumed=true;
        if(!commitOwner(Pin,Proof))return false; // exact retirement/abort by owner
        if(!Native.publishDeveloper(Pin.connection,*Actual)||!Pending->published(Pin.connection,*Actual)){
            bClosed=true;return false; // invariant violation, fail closed
        }
        ReleaseIgnore();
        UE_LOG(LogTemp,Display,TEXT("GP050_J2_LOGIN_PUBLISHED serial=%llu connection=%llu"),(unsigned long long)Pin.serial,(unsigned long long)Pin.connection.incarnation);
        return true;
    }
    // Owner returns true only after exact pre-body cancel or after queueing
    // native retirement. If deferred, keep the same pin until verified finish.
    template<class Cancel>
    bool CancelLive(const J3DevNative::ProductJoinPin& Pin,const FWeakNativeObject& Channel,Cancel&& cancelOwner){
        if(!LivePin||*LivePin!=Pin||!Pending||!Pending->exactChannel(Channel)||
           Pending->stage()==Dev::LoginStage::Published||bLiveRetiring)return false;
        // 0=refused, 1=pre-body cleaned, 2=retirement queued.
        const int Result=cancelOwner(Pin);
        if(Result!=1&&Result!=2)return false;
        Native.close(Pin.connection,Channel);Grants->Revoke(Pending->ticket(),Channel);
        Pending->cancel(Pin.connection,Channel);bIgnoreOwned=false;
        bLiveRetiring=Result==2;
        if(!bLiveRetiring){Pending.reset();LivePin.reset();bLiveGrantConsumed=false;}
        return true;
    }
    bool FinishCancelledLive(const J3DevNative::ProductJoinPin& Pin){
        if(!bLiveRetiring||!LivePin||*LivePin!=Pin||!Pending||Pending->stage()!=Dev::LoginStage::Cancelled)return false;
        Pending.reset();LivePin.reset();bLiveRetiring=false;bLiveGrantConsumed=false;return true;
    }
    bool LiveNeedsCancellation()const{
        if(!LivePin||bLiveRetiring||!Pending||Pending->stage()==Dev::LoginStage::Published)return false;
        auto* Conn=Connection();
        return !Conn||Conn->IsClosingOrClosed()||!Context()||!HostMatches()||
            Dev::Clock::now()>=LivePin->deadline||!Grants->LiveWithoutReload(Pending->ticket(),*Conn);
    }''')
# generic initial paths must not bypass live owner
edit('        if(!Pending||Pending->stage()==Dev::LoginStage::Published)return;\n        auto* Conn=Connection();','''        if(LivePin||!Pending||Pending->stage()==Dev::LoginStage::Published)return;
        auto* Conn=Connection();''')
edit('            }else CancelExact(Ch);','''            }else if(!LivePin)CancelExact(Ch); // live owner handles exact cancel/retirement''')
edit('        if(!SpawnAllowed(PC)||PC.GetPawn()||!HostMatches())return {};','        if(LivePin||!SpawnAllowed(PC)||PC.GetPawn()||!HostMatches())return {};')
edit('        if(!SpawnAllowed(PC)||!bIgnoreOwned||!PC.IsMoveInputIgnored()||!PC.IsLookInputIgnored())return false;','        if(LivePin||!SpawnAllowed(PC)||!bIgnoreOwned||!PC.IsMoveInputIgnored()||!PC.IsLookInputIgnored())return false;')
lines=old.splitlines(keepends=True)
norm=[x.replace("\r\n","\n") for x in lines]
desired=s.splitlines(keepends=True);new=[]
for tag,i,j,k,l in difflib.SequenceMatcher(None,norm,desired,autojunk=False).get_opcodes():
    if tag=="equal":new.extend(lines[i:j])
    else:new.extend(x.replace("\n","\r\n") if i<len(lines) and lines[i].endswith("\r\n") else x for x in desired[k:l])
data="".join(difflib.unified_diff(lines,new,"a/"+path,"b/"+path)).encode("utf-8")
out=root/"Tools/GP-050/D-J2-Generated";out.mkdir(exist_ok=True)
(out/"Adapter.patch").write_bytes(data)
p=out/"Base"/path;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(old.encode("utf-8"))
(root/"Tools/GP-050/D-J2-Adapter.patch.b64").write_bytes(base64.encodebytes(data))
print("PATCH_SHA256",hashlib.sha256(data).hexdigest())
