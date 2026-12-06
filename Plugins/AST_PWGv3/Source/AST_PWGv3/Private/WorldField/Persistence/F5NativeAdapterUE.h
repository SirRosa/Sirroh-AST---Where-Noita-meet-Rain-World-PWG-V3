#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Engine/World.h"
#include "Misc/Paths.h"
#include "WorldField/Persistence/F5CommitHooks.h"

namespace pwg::field::a2::f5 {
// Test-only isolated native adapter, not an RPC endpoint. The actual
// authoritative GameMode and its existing CommitPermit must call this.
// No save path is accepted from a player, packet, or client command.
class FNativeTerrainDurability final : public ICommitGate {
    TWeakObjectPtr<AGameModeBase> Owner;
    DurableOwner Durable;
    CommitGate Gate;
    static bool IsHost(const AGameModeBase& gm) noexcept {
        if(!IsInGameThread()||!gm.HasAuthority())return false;
        const auto* world=gm.GetWorld();
        return world&&world->GetAuthGameMode()==&gm&&world->GetNetMode()==NM_ListenServer;
    }
    bool Host()const noexcept {
        if(!IsInGameThread())return false;
        const auto* gm=Owner.Get();
        return gm&&IsHost(*gm);
    }
    static bool Physical(const fs::path& p) {
#if PLATFORM_WINDOWS
        if(::GetDriveTypeW(p.root_path().c_str())!=DRIVE_FIXED)return false;
        const auto attr=::GetFileAttributesW(p.c_str());
        if(attr==INVALID_FILE_ATTRIBUTES){
            const auto err=::GetLastError();
            return err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND;
        }
        return !(attr&FILE_ATTRIBUTE_REPARSE_POINT);
#else
        // Native path policy must be explicitly implemented for another platform.
        (void)p;return false;
#endif
    }
    static bool IsSeparate(const fs::path& p,const fs::path& protectedRoot) {
        std::error_code ec;
        if(!fs::is_directory(protectedRoot,ec)||ec)return false;
        for(auto q=p;;q=q.parent_path()){
            const bool same=fs::equivalent(q,protectedRoot,ec);
            if(ec||same)return false;
            if(q==q.parent_path())break;
        }
        return true;
    }
    static bool IsTesterRoot(const fs::path& p) {
        std::error_code ec;
        const fs::path allowed(L"D:/PWGT");
        if(!p.is_absolute()||!fs::is_directory(allowed,ec)||ec)return false;
        // Every component was already checked by SafePhysical, including
        // ancestors. No arbitrary path inside the project, even in a pilot.
        for(auto q=p;;q=q.parent_path()){
            if(fs::equivalent(q,allowed,ec)&&!ec)return q!=p;
            if(ec||q==q.parent_path())return false;
        }
    }
    FNativeTerrainDurability(AGameModeBase& gm,fs::path dir,W::Identity identity,J::Root anchor):
        Owner(&gm),Durable(std::move(dir),Physical,std::move(identity),std::move(anchor),true),Gate(Durable){}
public:
    FNativeTerrainDurability(const FNativeTerrainDurability&)=delete;
    FNativeTerrainDurability& operator=(const FNativeTerrainDurability&)=delete;
    static std::unique_ptr<FNativeTerrainDurability> Open(AGameModeBase& gm,bool explicitlyEnabled,
            const fs::path& isolatedRoot,W::Identity identity,J::Root anchor){
        if(!explicitlyEnabled||!IsHost(gm)||!anchor||!identity.valid()||
           isolatedRoot.filename()!=fs::path("F5-Isolated"))return {};
        try {
            const auto dir=isolatedRoot/"TerrainJournal";
            std::error_code ec;
            if(!P::SafePhysical(dir,Physical)||!fs::is_directory(dir,ec)||ec||!IsTesterRoot(dir))return {};
            // The tester provisions the directory OUTSIDE the project and actual Saved.
            // No creation in or fallback to an existing real user-save namespace.
            const FString project=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
            const FString saved=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
            if(!IsSeparate(dir,fs::path(*project))||!IsSeparate(dir,fs::path(*saved)))return {};
            return std::unique_ptr<FNativeTerrainDurability>(new FNativeTerrainDurability(gm,dir,std::move(identity),std::move(anchor)));
        } catch (...) { return {}; }
    }
    Recovery Inspect(const Receipt* witness=nullptr)const{
        if(!Host())return {Status::Denied};
        return Durable.inspect(P::Access::ServerInternal,witness);
    }
    Status StartNew(const J::Root& actualAnchor){
        return Host()?Durable.startNew(P::Access::ServerInternal,actualAnchor):Status::Denied;
    }
    Status RepairEmpty(const J::Root& actualAnchor){
        return Host()?Durable.repairEmpty(P::Access::ServerInternal,actualAnchor):Status::Denied;
    }
    Status Repair(const Receipt& witness){
        return Host()?Durable.repair(P::Access::ServerInternal,witness):Status::Denied;
    }
    Status ConfirmRecovered(const Receipt& witness,const J::Root& actualRoot){
        return Host()?Durable.confirmRecovered(P::Access::ServerInternal,witness,actualRoot):Status::Denied;
    }
    Status BeginReplay(const J::Root& actualAnchor,const Receipt* witness,bool knownNoAck=false){
        return Host()?Durable.beginReplay(P::Access::ServerInternal,actualAnchor,witness,knownNoAck):Status::Denied;
    }
    std::optional<ReplayRecord> NextReplay()const{
        return Host()?Durable.nextReplay(P::Access::ServerInternal):std::nullopt;
    }
    bool Replaying()const noexcept{return Host()&&Durable.replaying();}
    bool replaying()const noexcept override{return Replaying();}
    bool readyForAdmission()const noexcept override{return ReadyForAdmission();}
    std::optional<ReplayRecord> nextReplay()const override{return NextReplay();}
    J::Code before(const J::CommitPermit& p,const J::BoundLease& b)noexcept override{return Host()?Gate.before(p,b):J::Code::Poisoned;}
    bool published(const J::BoundLease& b,const J::Root& r)noexcept override{return Host()&&Gate.published(b,r);}
    void abandoned()noexcept override{if(Host())Gate.abandoned();}
    bool ReadyForAdmission()const noexcept{return Host()&&Durable.readyForAdmission();}
    std::optional<Receipt> ReceiptForPublished(const J::BoundLease& b)const noexcept{
        return Host()?Gate.publishedReceipt(b):std::nullopt;
    }
    Status PersistBeforeCAS(const J::CommitPermit& permit,const J::BoundLease& bound,Receipt& receipt){
        receipt={};
        return Host()?Durable.persist(P::Access::ServerInternal,permit,bound,receipt):Status::Denied;
    }
    Status ObservePublished(const J::BoundLease& actual,const J::Root& actualRoot,const Receipt& receipt){
        return Host()?Durable.observePublished(P::Access::ServerInternal,actual,actualRoot,receipt):Status::Denied;
    }
    void PoisonAfterDurableFailure()noexcept{if(Host())Durable.poison();}
    bool NeedsColdRecovery()const noexcept{return !Host()||Durable.needsColdRecovery();}
};
} // namespace pwg::field::a2::f5
