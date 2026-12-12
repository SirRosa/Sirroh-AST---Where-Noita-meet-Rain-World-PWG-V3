#pragma once
// Explicit host-only J1 runtime pilot. Observes the existing F5 publication
// and canonical owner-channel encoder. No additional RPC, roster, live
// client installation, grant or gameplay admission. Detached staging runs
// on the thread pool; no UObjects or mutable world are captured by it.
#include "WorldField/GP050/CatchupCheckpoint.h"
#include "Async/Async.h"
namespace PWGv3J3UE {
class FContentCatchupPilot final {
    using C=pwg::gp050::catchup::Capture;
    using Scope=pwg::gp050::catchup::TransferScope;
    using Result=pwg::gp050::catchup::Result;
    using Record=pwg::gp050::catchup::Record;
    using Payload=pwg::gp050::catchup::Payload;
    using Stage=pwg::gp050::catchup::Stage;
    using Budget=pwg::gp050::catchup::Budget;
    using Identity=pwg::field::a2::j3wire::Identity;
    using Kind=pwg::field::a2::j3wire::Kind;
    using Receipt=pwg::field::a2::f5::Receipt;
    using Bound=pwg::j1::BoundLease;
    struct FStaged {bool Ok=false;uint64 Tx=0;uint64 Count=0;double Ms=0.;};
    Identity Id;
    Scope Key;
    const pwg::gp050::ExactIdentity Connection;
    const uint64 Player;
    C Capture;
    TFuture<FStaged> Work;
    bool Done=false;
    double Deadline=0.;
    uint64 LastObserved=0;
    Receipt Current{};
    void Fail(const TCHAR* Why){
        if(Done)return;
        Capture.release(Key);Done=true;
        UE_LOG(LogTemp,Error,TEXT("GP050_J1_PILOT_FAIL reason=%s last=%llu"),Why,(unsigned long long)LastObserved);
    }
public:
    FContentCatchupPilot(Identity I,Scope S,pwg::gp050::ExactIdentity Conn,uint64 NativePlayer,
            std::shared_ptr<pwg::field::a2::f5::RetentionFence> Fence):Id(std::move(I)),Key(std::move(S)),
        Connection(Conn),Player(NativePlayer),Capture(Id,Budget{32*1024*1024,512*1024,3},Fence){
        if(!Connection.valid()||!Player||!Fence)throw std::invalid_argument("J1 pilot native identity/fence");
    }
    bool Matches(const Scope& S,const pwg::gp050::ExactIdentity& Conn,uint64 NativePlayer,
                 const std::shared_ptr<pwg::field::a2::f5::RetentionFence>& Fence)const noexcept{
        return Key==S&&Connection==Conn&&Player==NativePlayer&&Capture.usesRetentionFence(Fence);
    }
    void Cancel(){Fail(TEXT("owner-retired"));}
    void Publication(const Bound& B,const Receipt& R,const std::optional<pwg::j1::FieldAccounting>& Accounting){
        if(Done)return;
        try{
            if(!LastObserved){
                if(!Accounting||Capture.capture(Key,B,R,*Accounting)!=Result::Accepted){Fail(TEXT("capture"));return;}
                LastObserved=R.tx;Current=R;Deadline=FPlatformTime::Seconds()+180.;
                UE_LOG(LogTemp,Display,TEXT("GP050_J1_CAPTURE base=%llu charged=%llu"),(unsigned long long)R.tx,(unsigned long long)Capture.chargedBytes());
            }else if(!Work.IsValid()&&R.tx!=LastObserved){
                if(R.tx!=LastObserved+1||Capture.head()!=Current||!Capture.snapshotBytes()){Fail(TEXT("publication-gap"));return;}
                Current=R;LastObserved=R.tx;
            }else if(R.tx==LastObserved&&R!=Current){Fail(TEXT("receipt-conflict"));return;}
            if(Work.IsValid()&&Work.IsReady()){
                const auto Staged=Work.Get();
                if(!Staged.Ok||Staged.Tx!=Capture.head().tx||Staged.Count!=3){Fail(TEXT("stage"));return;}
                const auto Charge=Capture.chargedBytes();
                if(!Capture.release(Key)||Capture.retainedMinTx()){Fail(TEXT("lease-release"));return;}
                Done=true;
                UE_LOG(LogTemp,Display,TEXT("GP050_J1_STAGE_PASS head=%llu tail=%llu charged=%llu worker_ms=%.3f released=1"),
                    (unsigned long long)Staged.Tx,(unsigned long long)Staged.Count,(unsigned long long)Charge,Staged.Ms);
            }else if(FPlatformTime::Seconds()>=Deadline){Fail(TEXT("deadline"));}
        }catch(...){Fail(TEXT("publication-exception"));}
    }
    void Canonical(const Bound& B,Kind K,const std::vector<uint8_t>& Bytes,const Receipt& R){
        if(Done||Work.IsValid())return;
        try{
            if(R!=Current){Fail(TEXT("receipt-mismatch"));return;}
            const auto Begin=FPlatformTime::Seconds();
            auto P=std::make_shared<const std::vector<uint8_t>>(Bytes);
            if(R.tx==Capture.baseReceipt().tx){
                if(K!=Kind::Snapshot){Fail(TEXT("base-not-snapshot"));return;}
                const auto S=Capture.snapshot(Key,std::move(P));
                if(S!=Result::Accepted&&S!=Result::Duplicate){Fail(TEXT("snapshot"));return;}
                UE_LOG(LogTemp,Display,TEXT("GP050_J1_BASE_BYTES tx=%llu bytes=%llu"),(unsigned long long)R.tx,(unsigned long long)Bytes.size());
                return;
            }
            if(K!=Kind::Delta){Fail(TEXT("tail-not-delta"));return;}
            const auto S=Capture.observe(Key,B,R,std::move(P));
            if(S==Result::Duplicate)return;
            if(S!=Result::Accepted){Fail(TEXT("tail"));return;}
            UE_LOG(LogTemp,Display,TEXT("GP050_J1_TAIL tx=%llu count=%llu charged=%llu owner_ms=%.3f"),
                (unsigned long long)R.tx,(unsigned long long)Capture.tail().size(),
                (unsigned long long)Capture.chargedBytes(),1000.*(FPlatformTime::Seconds()-Begin));
            if(Capture.tail().size()!=3)return;
            // Keep only immutable canonical bytes/receipts in the job. The
            // owner's base lease stays retained until the result is consumed.
            auto Hold=Capture.retentionHold();
            if(!Hold){Fail(TEXT("retention-hold"));return;}
            Work=Async(EAsyncExecution::ThreadPool,[I=Id,S=Key,Base=Capture.baseReceipt(),
                        Head=Capture.head(),Snapshot=Capture.snapshotBytes(),Tail=Capture.tail(),Hold=std::move(Hold)](){
                // Keep the gate-issued hold until this detached consumer exits.
                if(!Hold||Hold->minimum()!=Base.tx)return FStaged{};
                FStaged Out;const auto Begin=FPlatformTime::Seconds();
                try{
                    Stage Staging(I);
                    if(!Snapshot||!Staging.start(S,Base,*Snapshot))return Out;
                    for(const auto& Row:Tail){
                        if(Staging.apply(S,Row)!=Result::Accepted)return Out;
                        ++Out.Count;
                    }
                    Out.Ok=Staging.head()==Head&&Staging.content()&&
                        pwg::field::a2::j3wire::rootHash(*Staging.content())==Head.root;
                    Out.Tx=Staging.head().tx;
                }catch(...){Out.Ok=false;}
                Out.Ms=1000.*(FPlatformTime::Seconds()-Begin);return Out;
            });
        }catch(...){Fail(TEXT("canonical-exception"));}
    }
};
}
